// Wake-on-LAN / Telegram settings in NVS (namespace "wol") and the /api/wol endpoint.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "airprint.h"
#include "esp_err.h"
#include "wol_core.h"

#define WOL_PC_MAX 10

typedef struct {
    char name[WOL_NAME_MAX];
    char mac[18];       // "AA:BB:CC:DD:EE:FF"
    char ip[16];        // IPv4 for ping, may be ""
} wol_pc_t;

typedef struct {
    char token[96];     // Telegram bot token: never sent back over HTTP or logged
    int64_t chat_id;    // paired chat, 0 = none
    bool bot_on;
} wol_config_t;

void wol_settings_load(wol_config_t *c);
esp_err_t wol_settings_save(const wol_config_t *c);
// the saved computers, in order; copies up to WOL_PC_MAX and returns how many
int wol_pcs_load(wol_pc_t *out);
// false when no saved computer has this MAC
bool wol_pc_find(const uint8_t mac[6], wol_pc_t *out);
// a chat that sent /start while no chat is paired (RAM only, 0 = none)
void wol_settings_set_pending_chat(int64_t id);
int64_t wol_settings_pending_chat(void);
bool wol_settings_http(airprint_http_t *h, const char *method, const char *path);
