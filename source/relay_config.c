#include "relay_config.h"
#include "net.h"
#include "settings.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void trim_line(char *s) {
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' ||
	                   s[len - 1] == ' ' || s[len - 1] == '\t')) {
		s[--len] = '\0';
	}
}

const char *relay_get_url(void) {
	return net_relay_url();
}

bool relay_config_load(BiliRelayConfig *cfg) {
	if (!cfg) return false;
	memset(cfg, 0, sizeof(*cfg));
	cfg->auto_next_fav = settings_get("auto_next_fav", 1) != 0;
	cfg->first_run_done = false;

	FILE *fp = fopen(RELAY_CONFIG_PATH, "r");
	if (!fp) fp = fopen("sdmc:/3ds/BiliCTR/config.cfg", "r");
	if (fp) {
		char line[384];
		while (fgets(line, sizeof(line), fp)) {
			trim_line(line);
			if (line[0] == '\0' || line[0] == '#' || line[0] == ';') continue;
			if (strncmp(line, "relay_url=", 10) == 0) {
				snprintf(cfg->relay_url, sizeof(cfg->relay_url), "%s", line + 10);
			} else if (strncmp(line, "auto_next_fav=", 14) == 0) {
				cfg->auto_next_fav = (atoi(line + 14) != 0);
			} else if (strncmp(line, "first_run_done=", 15) == 0) {
				cfg->first_run_done = (atoi(line + 15) != 0);
			}
		}
		fclose(fp);
	}
	if (cfg->relay_url[0] == '\0' && net_has_relay()) {
		snprintf(cfg->relay_url, sizeof(cfg->relay_url), "%s", net_relay_url());
	}
	return (cfg->relay_url[0] != '\0');
}

bool relay_config_save(const BiliRelayConfig *cfg) {
	if (!cfg) return false;
	mkdir("sdmc:/3ds", 0777);
	mkdir(RELAY_CONFIG_DIR, 0777);

	net_set_relay_url(cfg->relay_url, NULL, 0);
	settings_set("auto_next_fav", cfg->auto_next_fav ? 1 : 0);
	settings_set_str("first_run_done", cfg->first_run_done ? "1" : "0");
	return true;
}

bool relay_config_edit_url_swkbd(BiliRelayConfig *cfg) {
	if (!cfg) return false;

	SwkbdState swkbd;
	char input_buf[RELAY_URL_MAX_LEN];
	memset(input_buf, 0, sizeof(input_buf));

	swkbdInit(&swkbd, SWKBD_TYPE_NORMAL, 2, RELAY_URL_MAX_LEN - 1);
	swkbdSetHintText(&swkbd, "http://192.168.1.100:18080");
	if (cfg->relay_url[0] != '\0') {
		swkbdSetInitialText(&swkbd, cfg->relay_url);
	} else if (net_has_relay()) {
		swkbdSetInitialText(&swkbd, net_relay_url());
	} else {
		swkbdSetInitialText(&swkbd, "http://");
	}
	swkbdSetButton(&swkbd, SWKBD_BUTTON_LEFT, "取消", false);
	swkbdSetButton(&swkbd, SWKBD_BUTTON_RIGHT, "确认保存", true);
	swkbdSetValidation(&swkbd, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);

	SwkbdButton btn = swkbdInputText(&swkbd, input_buf, sizeof(input_buf));
	if (btn == SWKBD_BUTTON_RIGHT && input_buf[0] != '\0') {
		trim_line(input_buf);
		char norm[RELAY_URL_MAX_LEN] = "";
		net_set_relay_url(input_buf, norm, sizeof(norm));
		if (norm[0] != '\0') {
			snprintf(cfg->relay_url, sizeof(cfg->relay_url), "%s", norm);
			cfg->first_run_done = true;
			relay_config_save(cfg);
			return true;
		}
	}
	return false;
}

bool relay_config_udp_discover(BiliRelayConfig *cfg, int timeout_ms) {
	(void)timeout_ms;
	if (!cfg) return false;
	char found_url[RELAY_URL_MAX_LEN] = "";
	if (net_discover_relay(found_url, sizeof(found_url)) == 0 && found_url[0] != '\0') {
		snprintf(cfg->relay_url, sizeof(cfg->relay_url), "%s", found_url);
		cfg->first_run_done = true;
		relay_config_save(cfg);
		return true;
	}
	return false;
}
