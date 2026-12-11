#include "docs.h"
#include "ui.h"
#include "coin3d.h"
#include "net.h"
#include <3ds.h>
#include <stdio.h>
#include <string.h>

static const char *const s_tab_names[3] = {
	"Android 安卓",
	"Windows 电脑",
	"云端服务器"
};

static const char *const s_doc_android[] = {
	"【安卓手机本地中转（免电脑/免公网）】",
	"状态：安卓端一键安装包制作中，后续发布",
	"后即可使用。",
	"",
	"预计使用步骤：",
	"1. 在安卓手机安装 BiliCTR-Relay.apk",
	"   （内置 FFmpeg，无需配置环境）。",
	"2. 打开 App 点击「启动中转服务」，建议",
	"   关闭电池优化防止锁屏杀后台。",
	"3. 确保 3DS 与手机连接同一 Wi-Fi，或",
	"   直接让 3DS 连接手机个人热点。",
	"4. 回到本程序，在服务器设置中点击「局域网",
	"   自动搜索」，或手动填入手机端显示的局域",
	"   网地址（例如 http://192.168.43.1:18080）。",
};

static const char *const s_doc_windows[] = {
	"【Windows 电脑本地中转（局域网直连）】",
	"状态：Windows 绿色整合包制作中，后续发布",
	"后即可使用。",
	"",
	"预计使用步骤：",
	"1. 下载解压 BiliCTR-Relay-Win64.zip",
	"   （已打包整合转码程序与 FFmpeg）。",
	"2. 双击运行 BiliCTR-Relay.exe；首次弹出",
	"   Windows 防火墙提示时，请务必勾选并点击",
	"   「允许访问」，否则 3DS 无法连接。",
	"3. 确保电脑与 3DS 在同一局域网（路由器",
	"   请勿开启 AP/无线隔离）。",
	"4. 在本程序点击「局域网自动搜索」，或手动",
	"   输入程序窗口显示的本机局域网地址",
	"   （例如 http://192.168.1.100:18080）。",
};

static const char *const s_doc_linux[] = {
	"【云端 Linux 服务器中转（随时随地观看）】",
	"状态：当前已支持，适合拥有公网 Linux",
	"服务器的用户。",
	"",
	"部署与连接步骤：",
	"1. 在 Ubuntu / Debian 服务器安装",
	"   python3 与 ffmpeg。",
	"2. 上传并运行配套中转服务端脚本（默认监听",
	"   18080 端口），并在服务器安全组/防火墙中",
	"   放行 TCP 18080 端口。",
	"3. 在本程序的「中转服务器设置」中手动输入",
	"   公网地址：http://你的服务器IP:18080",
	"   并保存。",
	"4. 返回主界面按 Y 扫码登录 B 站账号，即可",
	"   正常加载与播放视频。",
};

static const char *const *const s_doc_lines[3] = {
	s_doc_android, s_doc_windows, s_doc_linux
};
static const int s_doc_counts[3] = {
	(int)(sizeof(s_doc_android) / sizeof(s_doc_android[0])),
	(int)(sizeof(s_doc_windows) / sizeof(s_doc_windows[0])),
	(int)(sizeof(s_doc_linux) / sizeof(s_doc_linux[0]))
};

void docs_run(void) {
	int tab = 0;
	float scroll = 0.0f;
	bool dragging = false;
	float drag_last_y = 0.0f;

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

		if (kd & KEY_DLEFT) { tab = (tab + 2) % 3; scroll = 0.0f; }
		if (kd & KEY_DRIGHT) { tab = (tab + 1) % 3; scroll = 0.0f; }

		float line_h = ui_text_height(UI_SHARP) + 3.0f;
		const float body_y = 36.0f;
		const float body_h = 172.0f;
		float content_h = (float)s_doc_counts[tab] * line_h + 10.0f;
		float max_scroll = content_h - body_h;
		if (max_scroll < 0.0f) max_scroll = 0.0f;

		if (held & KEY_DOWN) scroll += 3.0f;
		if (held & KEY_UP)   scroll -= 3.0f;

		if (touched) {
			for (int i = 0; i < 3; i++) {
				float tx0 = 8.0f + i * 104.0f;
				if (tp.px >= tx0 && tp.px < tx0 + 96.0f &&
				    tp.py >= 6.0f && tp.py < 30.0f) {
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

		ui_begin();
		coin3d_draw();
		ui_rect_z(0, 0, 0.6f, 400, 26, UI_COL_ACCENT);
		ui_text_z(12, 3, 0.7f, UI_SHARP, UI_COL_WHITE, "BiliCTR 部署与配置教学文档");
		{
			const char *tip = "三端中转配置说明";
			float tw = ui_text_width(tip, UI_SHARP);
			ui_text_z(390.0f - tw, 3, 0.7f, UI_SHARP, UI_COL_WHITE, tip);
		}
		ui_text_z(20, 206, 0.7f, UI_SHARP, UI_COL_DIM,
		          "在下屏切换标签并查看对应端配置步骤，按 B 返回。");

		ui_begin_bottom();
		/* 顶部三端标签页 */
		for (int i = 0; i < 3; i++) {
			float tx0 = 8.0f + i * 104.0f;
			bool act = (tab == i);
			ui_draw_card(tx0, 6.0f, 96.0f, 24.0f,
			             act ? UI_COL_ACCENT : UI_COL_CARD,
			             act ? 0 : UI_COL_BORDER,
			             act ? UI_COL_ACCENT_D : 0, 0.40f);
			float nw = ui_text_width(s_tab_names[i], UI_SHARP);
			ui_text_z(tx0 + (96.0f - nw) * 0.5f, 9.0f, 0.55f, UI_SHARP,
			          act ? UI_COL_WHITE : UI_COL_TEXT, s_tab_names[i]);
		}

		/* 正文卡片区 */
		ui_draw_card(8.0f, body_y, 304.0f, body_h, UI_COL_CARD, UI_COL_BORDER, 0, 0.36f);
		ui_clip(12.0f, body_y + 4.0f, 290.0f, body_h - 8.0f);
		const char *const *lines = s_doc_lines[tab];
		int nlines = s_doc_counts[tab];
		for (int i = 0; i < nlines; i++) {
			float ly = body_y + 6.0f + (float)i * line_h - scroll;
			if (ly + line_h < body_y || ly > body_y + body_h) continue;
			uint32_t col = (i == 0) ? UI_COL_ACCENT : UI_COL_TEXT;
			ui_text_z(16.0f, ly, 0.52f, UI_SHARP, col, lines[i]);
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

		ui_text(10.0f, 214.0f, UI_SHARP, UI_COL_DIM,
		        "点标签切换   上下滑动/方向键滚动   B 返回");
		ui_end();
	}
}
