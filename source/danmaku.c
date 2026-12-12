#include <3ds.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "danmaku.h"
#include "net.h"
#include "ui.h"

/* 容量上限按机型给:New 3DS 内存与 GPU 都宽裕,老机型保守些 */
#define DM_MAX_N3       3000
#define DM_MAX_OLD      1500
#define DM_ACTIVE_MAX     32      /* 静态在屏弹幕槽位上限(老 3DS 零堆分配) */
#define DM_MAX_TRACKS     16      /* 轨道池上限 */
#define DM_TEXTBUF_GLYPHS 2048    /* 专用字形缓冲容量(32 * 40 字 <= 1280) */
#define DM_LIFE           8.0f    /* 一条弹幕横穿屏幕的秒数 */
#define DM_GAP_PX        16.0f    /* 同轨道入场最小横向间距(px) */
#define DM_CATCHUP_GAP    8.0f    /* 前一条离屏时后一条的最小安全距离(px) */
#define DM_MAX_CHARS      40      /* 单条弹幕最多保留 UTF-8 字符数 */
#define DM_TEXTLEN       160      /* 40 个 4 字节 UTF-8 字符 + NUL */
#define DM_ROW_UNSET    0xFF
#define DM_ROW_SKIP     0xFE

typedef struct {
	float t;                  /* 出现时间(秒) */
	uint32_t rgb;             /* C2D RGB 颜色(alpha 由全局透明度统一控制) */
	uint8_t row;              /* DM_ROW_UNSET / DM_ROW_SKIP / 轨道号 */
	char text[DM_TEXTLEN];
} DmItem;

/* 在屏弹幕静态槽位:入场时仅解析与优化一次 C2D_Text,每帧只改 x */
typedef struct {
	bool active;
	bool parsed;
	bool is_local;
	uint8_t row;
	int16_t src_idx;          /* >=0 对应 s_items[src_idx], <0 对应 s_local[-1-src_idx] */
	float t;
	float w;
	float x;
	uint32_t rgb;
	C2D_Text text_obj;
} DmActive;

static DmItem *s_items = NULL;
static volatile int s_count = 0;      /* 发布后才 >0(渲染线程只读) */
static volatile int s_loading = 0;    /* 后台加载中 */
static Thread s_thread = NULL;
static int64_t s_pending_cid = 0;

static float s_scale = UI_SHARP;      /* 字号(0.52 = 清晰档 1:1) */
static float s_row_h = 20.0f;         /* 固定轨道高度(中号 20px) */
static int   s_rows  = 6;             /* 默认 1/2 屏 = 6 条轨道 */
/* 覆盖范围档位:0=全屏(~11轨) 1=1/2(6轨,默认) 2=1/4(3轨) 3=1/8(1轨) */
static int   s_area  = 1;
static int   s_opacity = 85;          /* 弹幕透明度百分比(默认 85%) */

static int s_cursor = 0;
static double s_last_clock = -1.0;
static double s_last_drawn_clock = -1e9;
static volatile int s_fresh = 0;
static bool s_just_reset = false;

static DmActive s_active[DM_ACTIVE_MAX];
static int s_active_count = 0;
static C2D_TextBuf s_dm_buf = NULL;

static int s_max = 0;
static void limits_init(void) {
	if (s_max) return;
	bool n3 = false;
	APT_CheckNew3DS(&n3);
	s_max = n3 ? DM_MAX_N3 : DM_MAX_OLD;
}

/* 自己发的弹幕(本地即时显示,高亮色) */
#define LOCAL_MAX 8
typedef struct { float t; uint8_t row; char text[DM_TEXTLEN]; } LocalDm;
static LocalDm s_local[LOCAL_MAX];
static int s_nlocal = 0;

/* 按 UTF-8 字符边界安全截断到最多 max_chars 个字符,绝不截断半个汉字 */
static void utf8_truncate_chars(char *s, int max_chars) {
	if (!s || max_chars <= 0) { if (s) s[0] = 0; return; }
	int chars = 0;
	unsigned char *p = (unsigned char *)s;
	while (*p) {
		if ((*p & 0xC0) != 0x80) {
			if (chars >= max_chars) {
				*p = 0;
				return;
			}
			chars++;
		}
		p++;
	}
}

static bool ensure_dm_buf(void) {
	if (!s_dm_buf)
		s_dm_buf = C2D_TextBufNew(DM_TEXTBUF_GLYPHS);
	return s_dm_buf != NULL;
}

static void pool_clear(void) {
	memset(s_active, 0, sizeof(s_active));
	s_active_count = 0;
	s_last_drawn_clock = -1e9;
	if (s_dm_buf) C2D_TextBufClear(s_dm_buf);
}

static const char *slot_text(const DmActive *sl) {
	if (sl->is_local) {
		int li = -1 - (int)sl->src_idx;
		if (li >= 0 && li < s_nlocal) return s_local[li].text;
		return NULL;
	}
	if (sl->src_idx >= 0 && sl->src_idx < s_count && s_items)
		return s_items[sl->src_idx].text;
	return NULL;
}

/* 将单个在屏槽位解析并优化进专用 C2D_TextBuf(仅入场调用一次) */
static bool slot_parse(DmActive *sl) {
	if (sl->parsed) return true;
	if (!ensure_dm_buf()) return false;
	const char *txt = slot_text(sl);
	if (!txt || !txt[0]) return false;

	C2D_Font font = ui_font();
	float eff = ui_eff_scale(s_scale);
	if (!C2D_TextFontParse(&sl->text_obj, font, s_dm_buf, txt)) {
		/* 专用 arena 满时:清空并仅重建当前仍存活的 <=32 条在屏槽位 */
		C2D_TextBufClear(s_dm_buf);
		for (int i = 0; i < DM_ACTIVE_MAX; i++) {
			if (&s_active[i] != sl) s_active[i].parsed = false;
		}
		if (!C2D_TextFontParse(&sl->text_obj, font, s_dm_buf, txt))
			return false;
		for (int i = 0; i < DM_ACTIVE_MAX; i++) {
			DmActive *other = &s_active[i];
			if (!other->active || other == sl) continue;
			const char *ot = slot_text(other);
			if (!ot || !ot[0] ||
			    !C2D_TextFontParse(&other->text_obj, font, s_dm_buf, ot)) {
				other->active = false;
				if (s_active_count > 0) s_active_count--;
				continue;
			}
			C2D_TextOptimize(&other->text_obj);
			other->parsed = true;
		}
	}
	C2D_TextOptimize(&sl->text_obj);
	float h = 0.0f;
	C2D_TextGetDimensions(&sl->text_obj, eff, eff, &sl->w, &h);
	sl->parsed = true;
	return true;
}

static void rows_recalc(void) {
	/* 全屏留出底部约 20px 给字幕,半屏/1/4/1/8 严格按 240px 比例切分 */
	static const float AREA_H[4] = { 220.0f, 120.0f, 60.0f, 30.0f };
	float avail = AREA_H[s_area];
	int n = (s_row_h > 1.0f) ? (int)(avail / s_row_h) : 1;
	if (n < 1) n = 1;
	if (n > DM_MAX_TRACKS) n = DM_MAX_TRACKS;
	s_rows = n;
}

static void rows_reassign(void) {
	for (int i = 0; i < s_count; i++) s_items[i].row = DM_ROW_UNSET;
	for (int i = 0; i < s_nlocal; i++) s_local[i].row = DM_ROW_UNSET;
	pool_clear();
	s_just_reset = true;
}

static void layout_apply(void) {
	int old = s_rows;
	rows_recalc();
	if (old != s_rows) rows_reassign();
}

int dm_rows(void) { return s_rows; }
int dm_count(void) { return s_count; }
bool dm_loading(void) { return s_loading != 0; }

void dm_set_opacity(int pct) {
	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;
	s_opacity = pct;
}

int dm_opacity(void) { return s_opacity; }

/* ---------- 解压 ---------- */

static uint8_t *dm_inflate(const uint8_t *in, size_t inlen, size_t *outlen) {
	limits_init();
	size_t hard = (s_max > DM_MAX_OLD ? 10u : 6u) * 1024 * 1024;
	size_t cap = inlen * 8 + 65536;
	if (cap > hard) cap = hard;
	uint8_t *buf = (uint8_t *)malloc(cap);
	if (!buf) return NULL;

	for (int mode = 0; mode < 2; mode++) {
		z_stream zs;
		memset(&zs, 0, sizeof(zs));
		if (inflateInit2(&zs, mode == 0 ? -MAX_WBITS : 15 + 32) != Z_OK)
			continue;
		zs.next_in = (Bytef *)in;
		zs.avail_in = (uInt)inlen;
		zs.next_out = buf;
		zs.avail_out = (uInt)(cap - 1);
		int r = inflate(&zs, Z_FINISH);
		size_t got = zs.total_out;
		inflateEnd(&zs);
		if ((r == Z_STREAM_END || r == Z_BUF_ERROR) && got > 0) {
			buf[got] = 0;
			*outlen = got;
			return buf;
		}
	}
	free(buf);
	return NULL;
}

/* ---------- 解析 ---------- */

static void xml_unescape(char *s) {
	char *r = s, *w = s;
	while (*r) {
		if (*r == '&') {
			if (!strncmp(r, "&amp;", 5))  { *w++ = '&'; r += 5; continue; }
			if (!strncmp(r, "&lt;", 4))   { *w++ = '<'; r += 4; continue; }
			if (!strncmp(r, "&gt;", 4))   { *w++ = '>'; r += 4; continue; }
			if (!strncmp(r, "&quot;", 6)) { *w++ = '"'; r += 6; continue; }
			if (!strncmp(r, "&#39;", 5))  { *w++ = '\''; r += 5; continue; }
		}
		*w++ = *r++;
	}
	*w = 0;
}

static int dm_cmp(const void *a, const void *b) {
	float d = ((const DmItem *)a)->t - ((const DmItem *)b)->t;
	return (d > 0) - (d < 0);
}

static int dm_parse(const char *xml) {
	limits_init();
	int total = 0;
	for (const char *p = xml; (p = strstr(p, "<d p=\"")); p += 6)
		total++;
	if (total == 0) return 0;
	int step = (total + s_max - 1) / s_max;
	if (step < 1) step = 1;

	DmItem *items = (DmItem *)calloc((size_t)s_max, sizeof(DmItem));
	if (!items) return -1;

	int idx = 0, n = 0;
	const char *p = xml;
	while ((p = strstr(p, "<d p=\"")) && n < s_max) {
		p += 6;
		if ((idx++ % step) != 0) continue;

		/* p="time,mode,size,color,..." */
		float t = strtof(p, NULL);
		const char *c1 = strchr(p, ',');
		if (!c1) continue;
		int mode = atoi(c1 + 1);
		const char *c2 = strchr(c1 + 1, ',');
		const char *c3 = c2 ? strchr(c2 + 1, ',') : NULL;
		uint32_t rgb = 0xFFFFFF;
		if (c3) rgb = (uint32_t)strtoul(c3 + 1, NULL, 10);
		if (mode >= 7) continue;   /* 跳过高级/代码弹幕 */

		const char *end_attr = strstr(p, "\">");
		if (!end_attr) break;
		const char *txt = end_attr + 2;
		const char *end = strstr(txt, "</d>");
		if (!end) break;
		size_t len = (size_t)(end - txt);
		if (len == 0) { p = end; continue; }
		if (len >= DM_TEXTLEN) len = DM_TEXTLEN - 1;

		DmItem *it = &items[n];
		it->t = t;
		memcpy(it->text, txt, len);
		it->text[len] = 0;
		xml_unescape(it->text);
		utf8_truncate_chars(it->text, DM_MAX_CHARS);
		if (!it->text[0]) { p = end; continue; }
		it->rgb = C2D_Color32((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF,
		                      rgb & 0xFF, 0xFF);
		it->row = DM_ROW_UNSET;
		n++;
		p = end;
	}
	if (step > 1)
		printf("danmaku: %d total, sampled 1/%d\n", total, step);
	qsort(items, (size_t)n, sizeof(DmItem), dm_cmp);
	s_items = items;
	s_cursor = 0;
	s_last_clock = -1.0;
	s_fresh = 1;
	__dmb();
	s_count = n;
	return n;
}

/* ---------- 对外 ---------- */

static void dm_clear_items(void) {
	s_count = 0;
	__dmb();
	free(s_items);
	s_items = NULL;
	s_cursor = 0;
	pool_clear();
}

int dm_load(int64_t cid) {
	dm_clear_items();
	if (!net_has_relay()) return -1;
	char url[320], cidstr[24];
	{
		char tmp[24]; int i = 0, o = 0;
		uint64_t u = (uint64_t)cid;
		do { tmp[i++] = (char)('0' + u % 10); u /= 10; } while (u);
		while (i) cidstr[o++] = tmp[--i];
		cidstr[o] = 0;
	}
	snprintf(url, sizeof(url),
	         "%s/api/x/v1/dm/list.so?oid=%s", net_relay_url(), cidstr);

	HttpResponse res;
	if (net_get(url, &res) != 0) return -1;
	if (res.status != 200 || !res.data || res.len == 0) {
		net_response_free(&res);
		return -1;
	}

	int n;
	if (res.data[0] == '<') {
		n = dm_parse(res.data);
	} else {
		size_t xlen = 0;
		uint8_t *xml = dm_inflate((const uint8_t *)res.data, res.len, &xlen);
		if (!xml) { net_response_free(&res); return -1; }
		n = dm_parse((const char *)xml);
		free(xml);
	}
	net_response_free(&res);
	printf("danmaku: %d items\n", n);
	return n;
}

void dm_free(void) {
	if (s_thread) {
		u64 ns = net_is_shutting_down() ? 500000000ULL : 10000000000ULL;
		if (R_FAILED(threadJoin(s_thread, ns))) {
			printf("danmaku thread join timeout\n");
			threadDetach(s_thread);
		} else {
			threadFree(s_thread);
		}
		s_thread = NULL;
	}
	s_loading = 0;
	dm_clear_items();
	if (s_dm_buf) {
		C2D_TextBufDelete(s_dm_buf);
		s_dm_buf = NULL;
	}
}

/* ---------- 异步加载 ---------- */

static void dm_thread_main(void *arg) {
	(void)arg;
	for (int try_ = 0; try_ < 7; try_++) {
		if (dm_load(s_pending_cid) >= 0) break;
		if (try_ == 6) { printf("danmaku gave up\n"); break; }
		printf("danmaku load failed, retry %d\n", try_ + 1);
		s64 ms = 500 * (try_ + 1);
		if (ms > 3000) ms = 3000;
		svcSleepThread(ms * 1000 * 1000LL);
	}
	__dmb();
	s_loading = 0;
}

void dm_load_async(int64_t cid) {
	s_nlocal = 0;
	dm_free();
	s_pending_cid = cid;
	s_loading = 1;
	static const int cores[] = { 3, 2, -2 };
	for (int i = 0; i < 3 && !s_thread; i++)
		s_thread = threadCreate(dm_thread_main, NULL, 32 * 1024, 0x38, cores[i], false);
	if (!s_thread) {
		dm_load(cid);
		s_loading = 0;
	}
}

void dm_add_local(const char *text, double t) {
	if (!text || !text[0]) return;
	int idx = s_nlocal % LOCAL_MAX;
	LocalDm *d = &s_local[idx];
	if (s_nlocal < LOCAL_MAX) s_nlocal++;
	d->t = (float)t;
	d->row = DM_ROW_UNSET;
	snprintf(d->text, sizeof(d->text), "%s", text);
	utf8_truncate_chars(d->text, DM_MAX_CHARS);
}

void dm_set_size(int level) {
	float sc = (level <= 0) ? 0.39f : (level >= 2) ? 0.78f : UI_SHARP;
	if (sc != s_scale) {
		s_scale = sc;
		s_row_h = 20.0f * (sc / UI_SHARP);
		rows_recalc();
		rows_reassign();
		return;
	}
	layout_apply();
}

void dm_set_area(int level) {
	if (level < 0) level = 0;
	if (level > 3) level = 3;
	s_area = level;
	layout_apply();
}

void dm_reset(void) {
	s_cursor = 0;
	s_last_clock = -1.0;
	s_just_reset = true;
	pool_clear();
	for (int i = 0; i < s_count; i++) s_items[i].row = DM_ROW_UNSET;
}

/* 碰撞检测:在 [0, s_rows) 中挑选不会发生入场或中途追尾的轨道。
 * force_fallback = true 时(仅用于本地自发弹幕)退化为选最空轨道;
 * 普通弹幕返回 -1 表示全轨道均会碰撞,直接丢弃。 */
static int pick_track(double clock, float spawn_t, float new_w, bool force_fallback) {
	int best = -1;
	float best_tail = 1e9f;
	int fb_best = 0;
	float fb_tail = 1e9f;

	for (int r = 0; r < s_rows; r++) {
		float max_tail = -1e9f;
		float latest_t = -1e9f;
		bool has_active = false;
		for (int i = 0; i < DM_ACTIVE_MAX; i++) {
			const DmActive *sl = &s_active[i];
			if (!sl->active || sl->row != r) continue;
			float tail = sl->x + sl->w;
			if (!has_active || tail > max_tail) {
				max_tail = tail;
				latest_t = sl->t;
				has_active = true;
			}
		}
		if (!has_active) return r;   /* 空轨道立即可用 */

		if (max_tail < fb_tail) {
			fb_tail = max_tail;
			fb_best = r;
		}
		/* 1. 入场安全间距检测 */
		if (max_tail > 400.0f - DM_GAP_PX) continue;
		/* 2. 追尾检测:前一条尾部离开屏幕左缘(x=0)时,新弹幕头部不得追上 */
		double prev_leave = (double)latest_t + (double)DM_LIFE;
		if (prev_leave > (double)spawn_t) {
			double prog_at_leave = (prev_leave - (double)spawn_t) / (double)DM_LIFE;
			float new_x_at_leave = 400.0f - (float)prog_at_leave * (400.0f + new_w);
			if (new_x_at_leave < DM_CATCHUP_GAP) continue;
		}
		if (max_tail < best_tail) {
			best_tail = max_tail;
			best = r;
		}
	}
	(void)clock;
	if (best >= 0) return best;
	return force_fallback ? fb_best : -1;
}

static int alloc_slot(void) {
	for (int i = 0; i < DM_ACTIVE_MAX; i++) {
		if (!s_active[i].active) return i;
	}
	return -1;
}

static void spawn_item(double clock, int16_t src_idx, bool is_local, float t, uint32_t rgb) {
	int idx = alloc_slot();
	if (idx < 0) return;

	DmActive *sl = &s_active[idx];
	memset(sl, 0, sizeof(*sl));
	sl->active = true;
	sl->is_local = is_local;
	sl->src_idx = src_idx;
	sl->t = t;
	sl->rgb = rgb;

	if (!slot_parse(sl)) {
		sl->active = false;
		return;
	}

	int r = pick_track(clock, t, sl->w, is_local);
	if (r < 0) {
		sl->active = false;
		return;
	}

	sl->row = (uint8_t)r;
	float prog = (float)((clock - (double)t) / (double)DM_LIFE);
	sl->x = 400.0f - prog * (400.0f + sl->w);
	if (sl->x + sl->w < 0.0f) {
		sl->active = false;
		return;
	}
	if (is_local) s_local[-1 - src_idx].row = (uint8_t)r;
	else          s_items[src_idx].row = (uint8_t)r;
	s_active_count++;
}

static void update_pool(double clock) {
	/* 1. 刷新已有槽位坐标并即时回收离开屏幕的槽位 */
	for (int i = 0; i < DM_ACTIVE_MAX; i++) {
		DmActive *sl = &s_active[i];
		if (!sl->active) continue;
		float prog = (float)((clock - (double)sl->t) / (double)DM_LIFE);
		sl->x = 400.0f - prog * (400.0f + sl->w);
		if (sl->x + sl->w < 0.0f || clock < (double)sl->t - 0.5) {
			sl->active = false;
			if (s_active_count > 0) s_active_count--;
		}
	}
	if (s_active_count == 0 && s_dm_buf) {
		C2D_TextBufClear(s_dm_buf);
	}

	/* 2. 本地自发弹幕入场 */
	for (int i = 0; i < s_nlocal; i++) {
		LocalDm *d = &s_local[i];
		if (d->row != DM_ROW_UNSET) continue;
		if (clock < (double)d->t || clock > (double)d->t + (double)DM_LIFE) continue;
		spawn_item(clock, (int16_t)(-1 - i), true, d->t, UI_COL_ACCENT);
	}

	if (!s_items || s_count == 0) return;

	if (s_fresh) {
		s_cursor = 0;
		s_fresh = 0;
		s_just_reset = true;
	}
	if (s_last_clock >= 0.0 && fabs(clock - s_last_clock) > 1.5) {
		/* 跳转或时钟大幅跳变:清空屏幕弹幕池并重新对齐 */
		dm_reset();
	}
	s_last_clock = clock;

	if (s_just_reset) {
		/* 跳转后仅跳过旧弹幕,从新时间点附近平滑入场 */
		while (s_cursor < s_count && (double)s_items[s_cursor].t < clock - 1.0)
			s_cursor++;
		s_just_reset = false;
	} else {
		while (s_cursor < s_count &&
		       (double)s_items[s_cursor].t + (double)DM_LIFE < clock)
			s_cursor++;
	}

	/* 3. 新弹幕入场(槽位上限内按时间顺序尝试入场) */
	for (int i = s_cursor; i < s_count && s_active_count < DM_ACTIVE_MAX; i++) {
		DmItem *it = &s_items[i];
		if ((double)it->t > clock) break;
		if (it->row != DM_ROW_UNSET) continue;
		if (clock > (double)it->t + (double)DM_LIFE) {
			it->row = DM_ROW_SKIP;
			continue;
		}
		spawn_item(clock, (int16_t)i, false, it->t, it->rgb);
		if (it->row == DM_ROW_UNSET)
			it->row = DM_ROW_SKIP;   /* 轨道满/碰撞:丢弃该条防重叠 */
	}
}

void dm_draw(double clock, float xoff) {
	if (s_opacity <= 0) return;

	/* 3D 模式下同一帧左右眼会以相同的 clock 调两次 dm_draw,仅首眼更新池 */
	if (clock != s_last_drawn_clock) {
		update_pool(clock);
		s_last_drawn_clock = clock;
	}
	if (s_active_count == 0) return;

	float eff = ui_eff_scale(s_scale);
	uint8_t alpha = (uint8_t)((s_opacity * 255 + 50) / 100);
	uint8_t sh_alpha = (uint8_t)((alpha * 192) / 255);
	uint32_t sh_col = C2D_Color32(0, 0, 0, sh_alpha);
	uint32_t a_mask = ((uint32_t)alpha) << 24;

	for (int i = 0; i < DM_ACTIVE_MAX; i++) {
		const DmActive *sl = &s_active[i];
		if (!sl->active || !sl->parsed) continue;
		if (sl->x > 400.0f || sl->x + sl->w < 0.0f) continue;

		float px = floorf(sl->x + xoff + 0.5f);
		float py = floorf(2.0f + (float)sl->row * s_row_h + 0.5f);
		uint32_t fg_col = (sl->rgb & 0x00FFFFFFu) | a_mask;

		/* 轻量黑色投影 + 彩色正文(z > 视频帧,不调用 ui_text_boost) */
		C2D_DrawText(&sl->text_obj, C2D_WithColor,
		             px + 1.0f, py + 1.0f, 0.50f, eff, eff, sh_col);
		C2D_DrawText(&sl->text_obj, C2D_WithColor,
		             px, py, 0.51f, eff, eff, fg_col);
	}
}
