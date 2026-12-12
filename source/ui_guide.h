#ifndef UI_GUIDE_H
#define UI_GUIDE_H

#include "relay_config.h"
#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>

typedef enum {
	GUIDE_TAB_SERVER = 0,
	GUIDE_TAB_LOGIN  = 1,
	GUIDE_TAB_PLAY   = 2,
	GUIDE_TAB_COUNT  = 3
} GuideTabId;

typedef struct {
	bool show_first_launch_modal;
	bool show_three_tab_guide;
	GuideTabId active_tab;
	char status_banner[128];
} UIGuideState;

void ui_guide_init(UIGuideState *state, bool has_valid_relay);
bool ui_guide_handle_input(UIGuideState *state, BiliRelayConfig *cfg, u32 kDown, touchPosition touch);
void ui_guide_draw_bottom(const UIGuideState *state, const BiliRelayConfig *cfg, C2D_TextBuf text_buf, C2D_Font font);

#endif /* UI_GUIDE_H */
