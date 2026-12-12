#ifndef UI_THEME_H
#define UI_THEME_H

#include <citro2d.h>
#include <stdint.h>
#include <stdbool.h>

/* BiliCTR Dark Slate + Bilibili Pink Theme Palette */
#define UI_COL_BG           C2D_Color32(0x18, 0x18, 0x20, 0xFF) /* #181820 主背景 */
#define UI_COL_HEADER       C2D_Color32(0x1E, 0x1E, 0x28, 0xFF) /* #1E1E28 顶栏/底栏 */
#define UI_COL_CARD         C2D_Color32(0x22, 0x22, 0x2E, 0xFF) /* #22222E 卡片默认底色 */
#define UI_COL_CARD_ACTIVE  C2D_Color32(0x2C, 0x2C, 0x3A, 0xFF) /* #2C2C3A 卡片选中底色 */
#define UI_COL_CARD_BORDER  C2D_Color32(0x36, 0x36, 0x46, 0xFF) /* #363646 卡片描边 */
#define UI_COL_PINK         C2D_Color32(0xFB, 0x72, 0x99, 0xFF) /* #FB7299 B站粉主强调色 */
#define UI_COL_PINK_DIM     C2D_Color32(0xFB, 0x72, 0x99, 0x44) /* 半透明粉色遮罩 */
#define UI_COL_BLUE         C2D_Color32(0x00, 0xA1, 0xD6, 0xFF) /* #00A1D6 状态蓝 */
#define UI_COL_TEXT_MAIN    C2D_Color32(0xF2, 0xF3, 0xF5, 0xFF) /* #F2F3F5 主文字 */
#define UI_COL_TEXT_SUB     C2D_Color32(0x94, 0x99, 0xA0, 0xFF) /* #9499A0 次要说明文字 */
#define UI_COL_TEXT_MUTED   C2D_Color32(0x61, 0x66, 0x6D, 0xFF) /* #61666D 弱化提示文字 */
#define UI_COL_OVERLAY      C2D_Color32(0x0C, 0x0C, 0x12, 0xCC) /* 模态弹窗遮罩 */

/* 3DS Screen Dimensions */
#define TOP_SCREEN_W        400.0f
#define TOP_SCREEN_H        240.0f
#define BOT_SCREEN_W        320.0f
#define BOT_SCREEN_H        240.0f

/* Unified Card & Bar Layout Constants */
#define UI_TOP_BAR_H        24.0f
#define UI_BOT_BAR_H        22.0f
#define UI_CARD_MARGIN_X    10.0f
#define UI_CARD_RADIUS      6.0f

/* Helper: Draw rounded rectangle using citro2d primitives */
static inline void ui_draw_round_rect(float x, float y, float w, float h, float r, float depth, u32 color) {
	x = (float)(int)(x + (x >= 0.0f ? 0.5f : -0.5f));
	y = (float)(int)(y + (y >= 0.0f ? 0.5f : -0.5f));
	w = (float)(int)(w + 0.5f);
	h = (float)(int)(h + 0.5f);
	r = (float)(int)(r + 0.5f);
	if (r * 2.0f > w) r = w * 0.5f;
	if (r * 2.0f > h) r = h * 0.5f;
	if (r <= 0.5f) {
		C2D_DrawRectSolid(x, y, depth, w, h, color);
		return;
	}
	C2D_DrawRectSolid(x + r, y, depth, w - 2.0f * r, h, color);
	C2D_DrawRectSolid(x, y + r, depth, w, h - 2.0f * r, color);
	C2D_DrawCircleSolid(x + r, y + r, depth, r, color);
	C2D_DrawCircleSolid(x + w - r, y + r, depth, r, color);
	C2D_DrawCircleSolid(x + r, y + h - r, depth, r, color);
	C2D_DrawCircleSolid(x + w - r, y + h - r, depth, r, color);
}

/* Helper: Draw a BiliCTR styled card with optional pink left accent bar */
static inline void ui_theme_draw_card(float x, float y, float w, float h, float depth, bool selected) {
	u32 bg = selected ? UI_COL_CARD_ACTIVE : UI_COL_CARD;
	u32 border = selected ? UI_COL_PINK : UI_COL_CARD_BORDER;
	ui_draw_round_rect(x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, UI_CARD_RADIUS + 1.0f, depth, border);
	ui_draw_round_rect(x, y, w, h, UI_CARD_RADIUS, depth + 0.01f, bg);
	if (selected) {
		C2D_DrawRectSolid(x + 2.0f, y + 5.0f, depth + 0.02f, 3.0f, h - 10.0f, UI_COL_PINK);
	}
}

#endif /* UI_THEME_H */
