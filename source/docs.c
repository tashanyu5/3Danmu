#include "docs.h"
#include "ui.h"
#include "coin3d.h"
#include "net.h"
#include "relay_config.h"
#include <3ds.h>
#include <stdio.h>
#include <string.h>

static const char *const s_tab_names[3] = {
	"1. 服务端部署",
	"2. 扫码登录",
	"3. 按键与播放"
};

static const char *const s_doc_server[] = {
	"【中转服务端部署与地址配置】",
	"1. 在电脑、安卓或 Linux VPS 运行中转服务",
	"   （默认监听 TCP/UDP 18080 / 18081 端口）。",
	"2. 确保 3DS 与服务端处于同一局域网（路由器",
	"   勿开 AP 隔离），或填写公网 VPS 地址。",
	"3. 本页按 [X] 可局域网 UDP 自动搜索服务端，",
	"   按 [A] 可调用系统软键盘手动输入地址。",
	"4. 配置自动保存至 sdmc:/3ds/BiliCTR/config.ini",
	"   （兼容读取旧版 config.cfg 配置）。",
	"",
	"• Windows/Linux 需在防火墙放行 18080/18081",
	"• 安卓手机开启热点给 3DS 直连也可本地中转",
};

static const char *const s_doc_login[] = {
	"【网络同步与 B 站扫码登录】",
	"1. 返回主界面点击顶栏「未登录(点此扫码)」",
	"   或按 [X] 即可打开扫码登录页。",
	"2. 服务端向 /passport/ 接口申请登录二维码，",
	"   上屏直接展示二维码并自动轮询扫码状态。",
	"3. 使用手机哔哩哔哩 App 扫描上屏二维码并确认，",
	"   登录凭证由服务端与本地安全托管。",
	"4. 登录后即可加载「历史」「稍后再看」及",
	"   「多收藏夹」列表，并解锁 480P 清晰度。",
};

static const char *const s_doc_play[] = {
	"【老 3DS 专属按键与流畅播放说明】",
	"• 列表页：[A] 播放  [B] 返回  [X] 扫码登录",
	"          [Y] 搜索  [L/R] 翻页  [SELECT] 切频道",
	"          [十字键左右] 切换频道  [触摸] 选卡片",
	"• 收藏夹：[B] 切换收藏夹列表  [Y] 开关 5 秒连播",
	"• 播放页：[A] 暂停/继续  [B] 返回列表",
	"          [十字键左右] 快进/快退 10 秒",
	"          [X] 音画同步  拖动下屏小电视进度条",
	"          通过 &start= 秒级重连跳转（非 Range）",
	"• 显存保护：进入播放前自动释放上屏 3D 银币",
	"            显存，保障 320x180 30fps 流畅播放；",
	"            退出播放返回菜单时自动恢复 3D 银币。",
};

static const char *const *const s_doc_lines[3] = {
	s_doc_server, s_doc_login, s_doc_play
};
static const int s_doc_counts[3] = {
	(int)(sizeof(s_doc_server) / sizeof(s_doc_server[0])),
	(int)(sizeof(s_doc_login) / sizeof(s_doc_login[0])),
	(int)(sizeof(s_doc_play) / sizeof(s_doc_play[0]))
};

void docs_run(void) {
	int tab = 0;
	float scroll = 0.0f;
	bool dragging = false;
	float drag_last_y = 0.0f;
	char status_msg[128] = "";

	while (aptMainLoop()) {
		hidScanInput();
		u32 kd = hidKeysDown();
		u32 held = hidKeysHeld();
		if ((kd & KEY_B) || net_is_shutting_down() || aptShouldClose())
			break;

		touchPosition tp = { 0, 0 };
		bool touched = (kd & KEY_TOUCH) != 0;
		bool holding = (held & KEY_TOUCH) != 0;
		if (touched || holding) hidTouchRead(&tp);

		if (kd & (KEY_L | KEY_DLEFT))  { tab = (tab + 2) % 3; scroll = 0.0f; }
		if (kd & (KEY_R | KEY_DRIGHT)) { tab = (tab + 1) % 3; scroll = 0.0f; }

		if (kd & KEY_A) {
			BiliRelayConfig cfg;
			relay_config_load(&cfg);
			if (relay_config_edit_url_swkbd(&cfg)) {
				snprintf(status_msg, sizeof(status_msg), "已保存: %s", cfg.relay_url);
			}
		} else if (kd & KEY_X) {
			BiliRelayConfig cfg;
			relay_config_load(&cfg);
			if (relay_config_udp_discover(&cfg, 1500)) {
				snprintf(status_msg, sizeof(status_msg), "已发现: %s", cfg.relay_url);
			} else {
				snprintf(status_msg, sizeof(status_msg), "局域网未探测到服务端，可按 A 手动输入");
			}
		}

		float line_h = ui_text_height(UI_SHARP) + 3.0f;
		const float body_y = 54.0f;
		const float body_h = 152.0f;
		float content_h = (float)s_doc_counts[tab] * line_h + 10.0f;
		float max_scroll = content_h - body_h;
		if (max_scroll < 0.0f) max_scroll = 0.0f;

		if (held & KEY_DOWN) scroll += 3.0f;
		if (held & KEY_UP)   scroll -= 3.0f;

		if (touched) {
			for (int i = 0; i < 3; i++) {
				float tx0 = 10.0f + i * 101.0f;
				if (tp.px >= tx0 && tp.px < tx0 + 98.0f &&
				    tp.py >= 26.0f && tp.py < 50.0f) {
					if (tab != i) { tab = i; scroll = 0.0f; }
				}
			}
			if (tp.py >= body_y && tp.py <= body_y + body_h) {
				dragging = true;
				drag_last_y = tp.py;
			}
		} else if (holding && dragging) {
			float dy = tp.py - drag_last_y;
			drag_last_y = tp.py;
			scroll -= dy;
		} else {
			dragging = false;
		}

		if (scroll < 0.0f) scroll = 0.0f;
		if (scroll > max_scroll) scroll = max_scroll;

		coin3d_update(1.0f / 60.0f);
		ui_begin();
		coin3d_draw();
		ui_rect_z(0, 0, 0.6f, 400, 26, UI_COL_HEADER);
		ui_rect_z(0, 25, 0.61f, 400, 1, UI_COL_ACCENT);
		ui_text_z(12, 4, 0.7f, UI_SHARP, UI_COL_ACCENT, "BiliCTR 三步配置引导");
		{
			const char *tip = net_has_relay() ? net_relay_url() : "未配置中转地址";
			ui_text_clipped_z(190.0f, 4, 0.7f, UI_SHARP,
			                  net_has_relay() ? UI_COL_BLUE : UI_COL_DIM, tip, 200.0f);
		}
		ui_text_z(20, 210, 0.7f, UI_SHARP, UI_COL_DIM,
		          "下屏 [L/R] 或触摸切换标签，[B] 返回主界面。");

		ui_begin_bottom();
		/* 顶栏 */
		ui_rect_z(0.0f, 0.0f, 0.50f, BOT_SCREEN_W, 22.0f, UI_COL_HEADER);
		ui_text_z(10.0f, 3.0f, 0.55f, UI_SHARP, UI_COL_ACCENT, "配置引导 (L/R 切换标签)");

		/* 顶部三端标签页 */
		for (int i = 0; i < 3; i++) {
			float tx0 = 10.0f + i * 101.0f;
			bool act = (tab == i);
			ui_draw_round_rect(tx0, 26.0f, 98.0f, 24.0f, 5.0f, 0.40f,
			                   act ? UI_COL_ACCENT : UI_COL_CARD);
			float nw = ui_text_width(s_tab_names[i], UI_SHARP);
			ui_text_z(tx0 + (98.0f - nw) * 0.5f, 30.0f, 0.55f, UI_SHARP,
			          act ? UI_COL_BG : UI_COL_TEXT, s_tab_names[i]);
		}

		/* 正文圆角卡片区 */
		ui_theme_draw_card(10.0f, body_y, 300.0f, body_h, 0.36f, false);
		if (tab == 0 && status_msg[0]) {
			ui_text_clipped_z(18.0f, body_y + 4.0f, 0.54f, UI_SHARP, UI_COL_BLUE, status_msg, 282.0f);
		}
		float text_top = (tab == 0 && status_msg[0]) ? body_y + 22.0f : body_y + 4.0f;
		float text_h = (body_y + body_h - 4.0f) - text_top;
		ui_clip(14.0f, text_top, 286.0f, text_h);
		const char *const *lines = s_doc_lines[tab];
		int nlines = s_doc_counts[tab];
		for (int i = 0; i < nlines; i++) {
			float ly = text_top + 2.0f + (float)i * line_h - scroll;
			if (ly + line_h < text_top || ly > text_top + text_h) continue;
			uint32_t col = (i == 0) ? UI_COL_ACCENT : UI_COL_TEXT;
			ui_text_z(18.0f, ly, 0.52f, UI_SHARP, col, lines[i]);
		}
		ui_unclip();

		/* 滚动条指示 */
		if (max_scroll > 0.0f) {
			float bh = (body_h - 12.0f) * (body_h / content_h);
			if (bh < 16.0f) bh = 16.0f;
			float pos = scroll / max_scroll;
			ui_rect_z(305.0f, body_y + 6.0f, 0.5f, 3.0f, body_h - 12.0f, UI_COL_BG);
			ui_rect_z(305.0f, body_y + 6.0f + (body_h - 12.0f - bh) * pos,
			          0.52f, 3.0f, bh, UI_COL_ACCENT);
		}

		/* 底栏（老 3DS 专属按键） */
		ui_rect_z(0.0f, BOT_SCREEN_H - UI_BOT_BAR_H, 0.50f, BOT_SCREEN_W, UI_BOT_BAR_H, UI_COL_HEADER);
		ui_text_z(10.0f, BOT_SCREEN_H - 19.0f, 0.55f, UI_SHARP, UI_COL_DIM,
		          "[L/R] 切页  [A] 改地址  [X] 搜局域网  [B] 返回");
		ui_end();
	}
}
