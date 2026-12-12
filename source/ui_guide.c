#include "ui_guide.h"
#include "ui_theme.h"
#include <stdio.h>
#include <string.h>

static void draw_text_utf8(C2D_TextBuf buf, C2D_Font font, float x, float y, float depth,
                           float scale, u32 color, const char *str) {
	if (!str || !str[0]) return;
	C2D_Text txt;
	C2D_TextFontParse(&txt, font, buf, str);
	C2D_TextOptimize(&txt);
	C2D_DrawText(&txt, C2D_WithColor, x, y, depth, scale, scale, color);
}

void ui_guide_init(UIGuideState *state, bool has_valid_relay) {
	if (!state) return;
	memset(state, 0, sizeof(*state));
	state->active_tab = GUIDE_TAB_SERVER;
	if (!has_valid_relay) {
		state->show_first_launch_modal = true;
		snprintf(state->status_banner, sizeof(state->status_banner), "尚未配置中转服务地址");
	}
}

bool ui_guide_handle_input(UIGuideState *state, BiliRelayConfig *cfg, u32 kDown, touchPosition touch) {
	if (!state || !cfg) return false;

	if (state->show_first_launch_modal) {
		bool do_discover = (kDown & KEY_X) != 0;
		bool do_manual   = (kDown & KEY_A) != 0;
		bool do_guide    = (kDown & KEY_Y) != 0;
		bool do_close    = (kDown & KEY_B) != 0;

		if (kDown & KEY_TOUCH) {
			if (touch.px >= 24 && touch.px <= 296) {
				if (touch.py >= 78 && touch.py <= 112) do_discover = true;
				else if (touch.py >= 120 && touch.py <= 154) do_manual = true;
				else if (touch.py >= 162 && touch.py <= 196) do_guide = true;
			}
		}

		if (do_discover) {
			if (relay_config_udp_discover(cfg, 1200)) {
				state->show_first_launch_modal = false;
				snprintf(state->status_banner, sizeof(state->status_banner), "已自动发现: %s", cfg->relay_url);
			} else {
				snprintf(state->status_banner, sizeof(state->status_banner), "局域网未探测到服务端，请手动输入");
			}
		} else if (do_manual) {
			if (relay_config_edit_url_swkbd(cfg)) {
				state->show_first_launch_modal = false;
				snprintf(state->status_banner, sizeof(state->status_banner), "已保存: %s", cfg->relay_url);
			}
		} else if (do_guide) {
			state->show_first_launch_modal = false;
			state->show_three_tab_guide = true;
			state->active_tab = GUIDE_TAB_SERVER;
		} else if (do_close) {
			state->show_first_launch_modal = false;
		}
		return true;
	}

	if (state->show_three_tab_guide) {
		if (kDown & KEY_L) {
			state->active_tab = (GuideTabId)((state->active_tab + GUIDE_TAB_COUNT - 1) % GUIDE_TAB_COUNT);
		} else if (kDown & KEY_R) {
			state->active_tab = (GuideTabId)((state->active_tab + 1) % GUIDE_TAB_COUNT);
		} else if (kDown & KEY_A) {
			relay_config_edit_url_swkbd(cfg);
		} else if (kDown & KEY_X) {
			if (relay_config_udp_discover(cfg, 1200)) {
				snprintf(state->status_banner, sizeof(state->status_banner), "发现服务: %s", cfg->relay_url);
			}
		} else if (kDown & KEY_B) {
			state->show_three_tab_guide = false;
		} else if (kDown & KEY_TOUCH) {
			if (touch.py >= 28 && touch.py <= 54) {
				if (touch.px >= 10 && touch.px < 110) state->active_tab = GUIDE_TAB_SERVER;
				else if (touch.px >= 110 && touch.px < 210) state->active_tab = GUIDE_TAB_LOGIN;
				else if (touch.px >= 210 && touch.px <= 310) state->active_tab = GUIDE_TAB_PLAY;
			}
		}
		return true;
	}

	return false;
}

void ui_guide_draw_bottom(const UIGuideState *state, const BiliRelayConfig *cfg, C2D_TextBuf text_buf, C2D_Font font) {
	if (!state || !cfg) return;

	if (state->show_first_launch_modal) {
		C2D_DrawRectSolid(0.0f, 0.0f, 0.70f, BOT_SCREEN_W, BOT_SCREEN_H, UI_COL_OVERLAY);
		ui_theme_draw_card(16.0f, 22.0f, 288.0f, 196.0f, 0.72f, true);

		draw_text_utf8(text_buf, font, 28.0f, 30.0f, 0.75f, 0.52f, UI_COL_PINK, "欢迎使用 BiliCTR · 首次配置");
		draw_text_utf8(text_buf, font, 28.0f, 52.0f, 0.75f, 0.40f, UI_COL_TEXT_SUB, state->status_banner);

		ui_theme_draw_card(24.0f, 78.0f, 272.0f, 34.0f, 0.74f, false);
		draw_text_utf8(text_buf, font, 34.0f, 87.0f, 0.76f, 0.44f, UI_COL_TEXT_MAIN, "[X] 局域网 UDP 自动发现 (端口 18080)");

		ui_theme_draw_card(24.0f, 120.0f, 272.0f, 34.0f, 0.74f, true);
		draw_text_utf8(text_buf, font, 34.0f, 129.0f, 0.76f, 0.44f, UI_COL_TEXT_MAIN, "[A] 手动输入中转地址 (http://IP:18080)");

		ui_theme_draw_card(24.0f, 162.0f, 272.0f, 34.0f, 0.74f, false);
		draw_text_utf8(text_buf, font, 34.0f, 171.0f, 0.76f, 0.44f, UI_COL_BLUE, "[Y] 打开三步配置引导说明");
		return;
	}

	if (state->show_three_tab_guide) {
		C2D_DrawRectSolid(0.0f, 0.0f, 0.70f, BOT_SCREEN_W, BOT_SCREEN_H, UI_COL_BG);
		C2D_DrawRectSolid(0.0f, 0.0f, 0.72f, BOT_SCREEN_W, UI_TOP_BAR_H, UI_COL_HEADER);
		draw_text_utf8(text_buf, font, 10.0f, 4.0f, 0.74f, 0.46f, UI_COL_PINK, "BiliCTR 配置引导 (L/R 切换标签)");

		const char *tab_titles[GUIDE_TAB_COUNT] = {"1. 服务端", "2. 扫码登录", "3. 播放按键"};
		for (int i = 0; i < GUIDE_TAB_COUNT; i++) {
			float tx = 10.0f + i * 101.0f;
			bool active = ((int)state->active_tab == i);
			ui_draw_round_rect(tx, 28.0f, 98.0f, 24.0f, 4.0f, 0.73f, active ? UI_COL_PINK : UI_COL_CARD);
			draw_text_utf8(text_buf, font, tx + 14.0f, 33.0f, 0.75f, 0.42f,
			               active ? UI_COL_BG : UI_COL_TEXT_MAIN, tab_titles[i]);
		}

		ui_theme_draw_card(10.0f, 58.0f, 300.0f, 152.0f, 0.73f, false);
		if (state->active_tab == GUIDE_TAB_SERVER) {
			char cur_line[160];
			snprintf(cur_line, sizeof(cur_line), "当前地址: %s",
			         cfg->relay_url[0] ? cfg->relay_url : "(未设置)");
			draw_text_utf8(text_buf, font, 20.0f, 68.0f, 0.75f, 0.42f, UI_COL_BLUE, cur_line);
			draw_text_utf8(text_buf, font, 20.0f, 92.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "1. 在电脑或 Linux VPS 启动 Python 中转服务");
			draw_text_utf8(text_buf, font, 20.0f, 114.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "2. 默认监听 TCP/UDP 18080 端口");
			draw_text_utf8(text_buf, font, 20.0f, 136.0f, 0.75f, 0.40f, UI_COL_TEXT_SUB,
			               "3. 配置自动保存至 sdmc:/3ds/BiliCTR/config.ini");
			draw_text_utf8(text_buf, font, 20.0f, 162.0f, 0.75f, 0.42f, UI_COL_PINK,
			               "按 [A] 输入地址  |  按 [X] 局域网自动搜索");
		} else if (state->active_tab == GUIDE_TAB_LOGIN) {
			draw_text_utf8(text_buf, font, 20.0f, 68.0f, 0.75f, 0.42f, UI_COL_PINK,
			               "B 站账号扫码登录说明:");
			draw_text_utf8(text_buf, font, 20.0f, 92.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "1. 打开登录页后，服务端自动向 /passport/ 申请二维码");
			draw_text_utf8(text_buf, font, 20.0f, 114.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "2. 使用手机哔哩哔哩 App 扫描上屏二维码并确认");
			draw_text_utf8(text_buf, font, 20.0f, 136.0f, 0.75f, 0.40f, UI_COL_TEXT_SUB,
			               "3. Cookie 加密托管于服务端，即可拉取多夹收藏");
		} else {
			draw_text_utf8(text_buf, font, 20.0f, 68.0f, 0.75f, 0.42f, UI_COL_PINK,
			               "老 3DS 专属操作与播放提示:");
			draw_text_utf8(text_buf, font, 20.0f, 92.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "• [A] 播放选中视频  [B] 返回  [X] 扫码登录");
			draw_text_utf8(text_buf, font, 20.0f, 114.0f, 0.75f, 0.40f, UI_COL_TEXT_MAIN,
			               "• [Y] 搜索视频  [L/R] 翻页  [SELECT] 切频道");
			draw_text_utf8(text_buf, font, 20.0f, 136.0f, 0.75f, 0.40f, UI_COL_TEXT_SUB,
			               "• 拖动下屏小电视进度条通过 &start= 秒级重连跳转");
			draw_text_utf8(text_buf, font, 20.0f, 158.0f, 0.75f, 0.40f, UI_COL_BLUE,
			               "• 播放时自动释放上屏 3D 银币显存保障流畅度");
		}

		C2D_DrawRectSolid(0.0f, BOT_SCREEN_H - UI_BOT_BAR_H, 0.72f, BOT_SCREEN_W, UI_BOT_BAR_H, UI_COL_HEADER);
		draw_text_utf8(text_buf, font, 10.0f, BOT_SCREEN_H - 18.0f, 0.74f, 0.40f, UI_COL_TEXT_SUB,
		               "[L/R] 切换标签   [A] 编辑地址   [B] 关闭引导");
	}
}
