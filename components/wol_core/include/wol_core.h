// Wake-on-LAN and Telegram command helpers. Portable C (no ESP-IDF), tested on the host (host/wol_host.c).
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define WOL_PACKET_LEN 102

// "AA:BB:CC:DD:EE:FF", "aa-bb-cc-dd-ee-ff" or "AABBCCDDEEFF", spaces around allowed
bool wol_parse_mac(const char *s, uint8_t mac[6]);
// upper case, ':' separated; out has room for 18 bytes
void wol_format_mac(const uint8_t mac[6], char out[18]);
// magic packet: 6 x 0xFF then the MAC 16 times; returns WOL_PACKET_LEN
size_t wol_build_packet(const uint8_t mac[6], uint8_t out[WOL_PACKET_LEN]);

#define WOL_NAME_MAX 48     // bytes of a computer's name with its final 0 (UTF-8)
// trims the name into out; false when it is empty, too long or has control characters
bool wol_clean_name(const char *s, char out[WOL_NAME_MAX]);

typedef enum { TG_CMD_NONE, TG_CMD_START, TG_CMD_HELP, TG_CMD_WAKE, TG_CMD_STATUS, TG_CMD_LIST, TG_CMD_MENU } tg_cmd_t;
// first word of a message: "/bat", "/BAT", "/bat@SomeBot", "/bat now" -> TG_CMD_WAKE
tg_cmd_t tg_parse_command(const char *text);

#define TG_WAKE_DATA_LEN 15
// data of a "wake this computer" button: "w:AABBCCDDEEFF". By MAC, not by position,
// so a button of an old message never wakes another computer after the list changed.
void tg_format_wake_data(const uint8_t mac[6], char out[TG_WAKE_DATA_LEN]);
bool tg_parse_wake_data(const char *data, uint8_t mac[6]);

// Inline-keyboard callback_data -> action. mac is filled only for TG_ACT_WAKE.
// Tokens: "w:<MAC>"=WAKE, "wall"=WAKE_ALL, "r"=REFRESH, "m:list"=LIST, "m:status"=STATUS.
typedef enum { TG_ACT_NONE, TG_ACT_WAKE, TG_ACT_WAKE_ALL, TG_ACT_REFRESH, TG_ACT_LIST, TG_ACT_STATUS } tg_act_t;
tg_act_t tg_parse_action(const char *data, uint8_t mac[6]);

#ifdef __cplusplus
}
#endif
