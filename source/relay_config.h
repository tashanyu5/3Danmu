#ifndef RELAY_CONFIG_H
#define RELAY_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#define RELAY_CONFIG_DIR   "sdmc:/3ds/BiliCTR"
#define RELAY_CONFIG_PATH  "sdmc:/3ds/BiliCTR/config.ini"
#define RELAY_DEFAULT_PORT 18080
#define RELAY_URL_MAX_LEN  256

typedef struct {
	char relay_url[RELAY_URL_MAX_LEN];
	bool auto_next_fav;
	bool first_run_done;
} BiliRelayConfig;

const char *relay_get_url(void);
bool relay_config_load(BiliRelayConfig *cfg);
bool relay_config_save(const BiliRelayConfig *cfg);
bool relay_config_edit_url_swkbd(BiliRelayConfig *cfg);
bool relay_config_udp_discover(BiliRelayConfig *cfg, int timeout_ms);

#endif /* RELAY_CONFIG_H */
