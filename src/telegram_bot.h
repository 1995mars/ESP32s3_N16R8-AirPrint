// Telegram bot on the ESP32: long-polls getUpdates over HTTPS (no open port needed),
// lists the computers with a wake button each (/list, /bat) and /trangthai, for the paired
// chat only. Tells that chat once per boot that the board has started.
#pragma once
#include <stdint.h>

#include "esp_err.h"

void telegram_bot_start(void);
// settings changed: the bot picks them up at its next round
void telegram_bot_reload(void);
esp_err_t telegram_bot_send_text(int64_t chat_id, const char *text);
// "off", "connecting", "ok", "error"
const char *telegram_bot_state(void);
// last error as text, "" when none
const char *telegram_bot_error(void);
// "@name" of the bot once known, else ""
const char *telegram_bot_username(void);
