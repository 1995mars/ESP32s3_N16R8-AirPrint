#include "telegram_bot.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "usb_printer.h"
#include "wifi.h"
#include "wol.h"
#include "wol_core.h"
#include "wol_settings.h"

static const char *TAG = "tg_bot";

#define API "https://api.telegram.org/bot"
#define RESP_MAX (16 * 1024)
#define IP_INFO_URL "https://ipinfo.io/json"     // the network's public IP, provider and city
#define POLL_TIMEOUT_S 50
#define WAKE_WAIT_S 120
#define BOOT_MSG_TRIES 5

static TaskHandle_t s_task;
static SemaphoreHandle_t s_http_lock;       // one HTTPS request at a time (bot task + web "test")
static char *s_resp;                        // RESP_MAX bytes in PSRAM
static const char *volatile s_state = "off";
static char s_error[96];
static char s_username[48];

// Computers that were sent a magic packet and have not answered a ping yet (bot task only).
// The bot keeps answering meanwhile: it polls Telegram in short rounds and pings between them.
static struct {
    bool active, resent;
    wol_pc_t pc;
    int64_t t0;
} s_wait[WOL_PC_MAX];
static wol_pc_t s_list[WOL_PC_MAX];         // bot task only
static char s_text[1400];                   // bot task only

const char *telegram_bot_state(void) { return s_state; }
const char *telegram_bot_error(void) { return s_error; }
const char *telegram_bot_username(void) { return s_username; }

static void set_error(const char *msg)
{
    snprintf(s_error, sizeof(s_error), "%s", msg ? msg : "");
}

void telegram_bot_reload(void)
{
    if (s_task)
        xTaskNotifyGive(s_task);
}

// One HTTPS request. The URL may hold the bot token: it is never logged.
// Returns the HTTP status, or -1 on a network error. The body goes to s_resp only with
// keep, which is for the bot task: another task must not overwrite what it is reading.
static int https_request(const char *url, const char *json, int timeout_ms, bool keep)
{
    if (!s_resp || !s_http_lock)
        return -1;
    xSemaphoreTake(s_http_lock, portMAX_DELAY);
    esp_http_client_config_t cfg = {
        .url = url,
        .method = json ? HTTP_METHOD_POST : HTTP_METHOD_GET,
        .timeout_ms = timeout_ms,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = 2048,
        .buffer_size_tx = 1024,
        .disable_auto_redirect = true,
    };
    int status = -1, total = 0;
    esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c)
        goto out;
    int len = json ? (int)strlen(json) : 0;
    if (json)
        esp_http_client_set_header(c, "Content-Type", "application/json");
    if (esp_http_client_open(c, len) != ESP_OK)
        goto done;
    if (len && esp_http_client_write(c, json, len) != len)
        goto done;
    if (esp_http_client_fetch_headers(c) < 0)
        goto done;
    status = esp_http_client_get_status_code(c);
    int got;
    while (keep && total < RESP_MAX - 1 && (got = esp_http_client_read(c, s_resp + total, RESP_MAX - 1 - total)) > 0)
        total += got;
done:
    esp_http_client_cleanup(c);
out:
    if (keep)
        s_resp[status < 0 ? 0 : total] = 0;
    xSemaphoreGive(s_http_lock);
    return status;
}

// One request to the Bot API
static int tg_request(const char *token, const char *method_and_query, const char *json, int timeout_ms, bool keep)
{
    char url[256];
    int status = -1;
    if (snprintf(url, sizeof(url), API "%s/%s", token, method_and_query) < (int)sizeof(url))
        status = https_request(url, json, timeout_ms, keep);
    memset(url, 0, sizeof(url));
    return status;
}

// markup (may be NULL) is taken over: the buttons under the message
static esp_err_t send_message(const char *token, int64_t chat_id, const char *text, cJSON *markup)
{
    cJSON *j = cJSON_CreateObject();
    if (!j) {
        cJSON_Delete(markup);
        return ESP_ERR_NO_MEM;
    }
    if (markup)
        cJSON_AddItemToObject(j, "reply_markup", markup);
    cJSON_AddNumberToObject(j, "chat_id", (double)chat_id);
    cJSON_AddStringToObject(j, "text", text);
    char *body = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    if (!body)
        return ESP_ERR_NO_MEM;
    int st = tg_request(token, "sendMessage", body, 15000, false);
    free(body);
    if (st != 200)
        ESP_LOGW(TAG, "sendMessage failed: HTTP %d", st);
    return st == 200 ? ESP_OK : ESP_FAIL;
}

static esp_err_t send_text_with(const char *token, int64_t chat_id, const char *text)
{
    return send_message(token, chat_id, text, NULL);
}

esp_err_t telegram_bot_send_text(int64_t chat_id, const char *text)
{
    wol_config_t c;
    wol_settings_load(&c);
    if (!c.token[0] || !chat_id)
        return ESP_ERR_INVALID_STATE;
    return send_text_with(c.token, chat_id, text);
}

static const char HELP[] =
    "Lệnh:\n/menu — bảng điều khiển (nút bấm)\n/list — danh sách máy tính\n/bat — bật máy tính\n"
    "/trangthai — trạng thái máy in và ESP32\n/help — trợ giúp";
static const char NO_PC[] = "⚠️ Chưa có máy tính nào. Mở trang web của ESP32, tab Bật PC để thêm tên và MAC.";

static bool waiting(void)
{
    for (int i = 0; i < WOL_PC_MAX; i++)
        if (s_wait[i].active)
            return true;
    return false;
}

static void wait_for(const wol_pc_t *pc)
{
    int slot = -1;
    for (int i = 0; i < WOL_PC_MAX; i++) {
        if (s_wait[i].active && !strcmp(s_wait[i].pc.mac, pc->mac)) {
            slot = i;       // asked again: start over
            break;
        }
        if (!s_wait[i].active && slot < 0)
            slot = i;
    }
    if (slot < 0)
        return;
    s_wait[slot].active = true;
    s_wait[slot].resent = false;
    s_wait[slot].pc = *pc;
    s_wait[slot].t0 = esp_timer_get_time();
}

static void check_waits(const wol_config_t *c)
{
    char msg[400];
    for (int i = 0; i < WOL_PC_MAX; i++) {
        if (!s_wait[i].active)
            continue;
        const wol_pc_t *pc = &s_wait[i].pc;
        bool up = wol_ping(pc->ip, 1000);
        int waited = (int)((esp_timer_get_time() - s_wait[i].t0) / 1000000);
        if (up) {
            snprintf(msg, sizeof(msg), "✅ %s đã lên mạng sau %d giây.", pc->name, waited);
        } else if (waited >= WAKE_WAIT_S) {
            snprintf(msg, sizeof(msg),
                     "❌ Sau %d giây chưa thấy %s (%s) trả lời ping.\nKiểm tra: cắm dây LAN, bật Wake-on-LAN trong BIOS và card mạng, "
                     "tắt Fast Startup, tường lửa Windows cho phép ping.", waited, pc->name, pc->ip);
        } else {
            // a second magic packet, in case the first one was missed
            uint8_t mac[6];
            if (waited >= 30 && !s_wait[i].resent && wol_parse_mac(pc->mac, mac)) {
                s_wait[i].resent = true;
                wol_send(mac);
            }
            continue;
        }
        s_wait[i].active = false;
        send_text_with(c->token, c->chat_id, msg);
    }
}

static void do_wake(const wol_config_t *c, const wol_pc_t *pc)
{
    uint8_t mac[6];
    char msg[320];
    if (pc->ip[0] && wol_ping(pc->ip, 1000)) {
        snprintf(msg, sizeof(msg), "💻 %s đang bật sẵn rồi.", pc->name);
    } else if (!wol_parse_mac(pc->mac, mac) || wol_send(mac) != ESP_OK) {
        snprintf(msg, sizeof(msg), "❌ Không gửi được gói Wake-on-LAN cho %s (ESP32 mất WiFi?).", pc->name);
    } else if (!pc->ip[0]) {
        snprintf(msg, sizeof(msg), "✅ Đã gửi lệnh bật %s. Máy này chưa nhập IP nên không kiểm tra được đã lên chưa.", pc->name);
    } else {
        wait_for(pc);
        snprintf(msg, sizeof(msg), "⏳ Đã gửi lệnh bật %s, đang chờ máy lên mạng…", pc->name);
    }
    send_text_with(c->token, c->chat_id, msg);
}

// Adds one inline button {text, callback_data} to an existing row array.
static void add_button(cJSON *row, const char *text, const char *data)
{
    cJSON *b = cJSON_CreateObject();
    if (!b)
        return;
    cJSON_AddStringToObject(b, "text", text);
    cJSON_AddStringToObject(b, "callback_data", data);
    cJSON_AddItemToArray(row, b);
}

// Appends "🟢 name" status lines for s_list[0..n) to s_text. When rows != NULL, a "⚡ name"
// wake button (2 per row) is added for each computer not known to be on, then a control row
// [⚡ Bật tất cả][🔄 Làm mới] ("Bật tất cả" only when at least one computer is off).
static void list_pcs(int n, cJSON *rows)
{
    size_t len = strlen(s_text);
    cJSON *pending = NULL;      // first button of a not-yet-full two-button row
    bool any_off = false;
    for (int i = 0; i < n; i++) {
        const wol_pc_t *pc = &s_list[i];
        bool up = pc->ip[0] && wol_ping(pc->ip, 1000);
        if (len < sizeof(s_text))
            len += snprintf(s_text + len, sizeof(s_text) - len, "\n%s %s%s", !pc->ip[0] ? "❔" : up ? "🟢" : "⚫", pc->name,
                            !pc->ip[0] ? " (chưa nhập IP)" : up ? " — đang bật" : " — đang tắt");
        uint8_t mac[6];
        if (!rows || up || !wol_parse_mac(pc->mac, mac))
            continue;
        any_off = true;
        char label[WOL_NAME_MAX + 16], data[TG_WAKE_DATA_LEN];
        snprintf(label, sizeof(label), "⚡ %.*s", WOL_NAME_MAX - 1, pc->name);
        tg_format_wake_data(mac, data);
        if (pending) {
            cJSON *rrow = cJSON_CreateArray();
            cJSON_AddItemToArray(rrow, pending);
            add_button(rrow, label, data);
            cJSON_AddItemToArray(rows, rrow);
            pending = NULL;
        } else {
            cJSON *rrow = cJSON_CreateArray();
            add_button(rrow, label, data);
            pending = rrow;         // hold this one-button row; a second button may join it
        }
    }
    if (!rows)
        return;
    if (pending)
        cJSON_AddItemToArray(rows, pending);
    cJSON *ctrl = cJSON_CreateArray();
    if (any_off)
        add_button(ctrl, "⚡ Bật tất cả", "wall");
    add_button(ctrl, "🔄 Làm mới", "r");
    cJSON_AddItemToArray(rows, ctrl);
}

static void do_list(const wol_config_t *c)
{
    int n = wol_pcs_load(s_list);
    if (!n) {
        send_text_with(c->token, c->chat_id, NO_PC);
        return;
    }
    snprintf(s_text, sizeof(s_text), "💻 Danh sách máy tính");
    cJSON *markup = cJSON_CreateObject();
    list_pcs(n, cJSON_AddArrayToObject(markup, "inline_keyboard"));
    send_message(c->token, c->chat_id, s_text, markup);
}

// A string of the IP lookup's answer; "" when missing or implausibly long
static const char *info_str(const cJSON *j, const char *key)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(j, key);
    return cJSON_IsString(v) && strlen(v->valuestring) <= 80 ? v->valuestring : "";
}

// The public side of the network, as speed test sites show it (bot task only: uses s_resp)
static void public_ip_text(char *out, size_t size)
{
    int st = https_request(IP_INFO_URL, NULL, 8000, true);
    cJSON *j = st == 200 ? cJSON_Parse(s_resp) : NULL;
    const char *ip = info_str(j, "ip"), *isp = info_str(j, "org");
    const char *city = info_str(j, "city"), *country = info_str(j, "country");
    if (!strncmp(isp, "AS", 2)) {       // "AS7552 Viettel Group": without the network number
        const char *name = isp + 2 + strspn(isp + 2, "0123456789");
        if (name > isp + 2 && *name == ' ')
            isp = name + 1;
    }
    if (!ip[0]) {
        ESP_LOGW(TAG, "public IP lookup failed: HTTP %d", st);
        snprintf(out, size, "🌐 IP mạng: không lấy được");
    } else {
        snprintf(out, size, "🌐 IP mạng: %s%s%s%s%s%s%s", ip, isp[0] ? "\n🏢 Nhà mạng: " : "", isp,
                 city[0] || country[0] ? "\n📍 Khu vực: " : "", city, city[0] && country[0] ? ", " : "", country);
    }
    cJSON_Delete(j);
}

static void do_status(const wol_config_t *c)
{
    char ip[20] = "", net[420];
    public_ip_text(net, sizeof(net));
    wifi_get_ip(ip, sizeof(ip));
    int64_t up = esp_timer_get_time() / 1000000;
    snprintf(s_text, sizeof(s_text),
             "🖨️ Máy in: %s\n📶 ESP32: %s, WiFi %d dBm, chạy %" PRId64 " giờ %" PRId64 " phút\n\n%s\n\n💻 Máy tính:",
             usb_printer_connected() ? (usb_printer_job_active() ? "đang in" : "đã kết nối") : "chưa cắm",
             ip, wifi_rssi(), up / 3600, up / 60 % 60, net);
    int n = wol_pcs_load(s_list);
    if (n)
        list_pcs(n, NULL);
    else
        strlcat(s_text, " chưa có máy nào", sizeof(s_text));
    send_text_with(c->token, c->chat_id, s_text);
}

// Main control panel: a message with the top-level buttons.
static void do_menu(const wol_config_t *c)
{
    cJSON *markup = cJSON_CreateObject();
    cJSON *kb = cJSON_AddArrayToObject(markup, "inline_keyboard");
    cJSON *r1 = cJSON_CreateArray();
    add_button(r1, "💻 Danh sách", "m:list");
    add_button(r1, "📊 Trạng thái", "m:status");
    cJSON_AddItemToArray(kb, r1);
    cJSON *r2 = cJSON_CreateArray();
    add_button(r2, "⚡ Bật tất cả", "wall");
    cJSON_AddItemToArray(kb, r2);
    cJSON *r3 = cJSON_CreateArray();
    add_button(r3, "🔄 Làm mới", "r");
    cJSON_AddItemToArray(kb, r3);
    send_message(c->token, c->chat_id, "🏠 Điều khiển ESP32\nChọn một mục bên dưới:", markup);
}

// Sends a magic packet to every computer not already known to be on.
static void do_wake_all(const wol_config_t *c)
{
    int n = wol_pcs_load(s_list);
    int sent = 0;
    for (int i = 0; i < n; i++) {
        const wol_pc_t *pc = &s_list[i];
        if (pc->ip[0] && wol_ping(pc->ip, 1000))
            continue;       // already on
        uint8_t mac[6];
        if (!wol_parse_mac(pc->mac, mac) || wol_send(mac) != ESP_OK)
            continue;
        sent++;
        if (pc->ip[0])
            wait_for(pc);
    }
    char msg[160];
    if (!n)
        snprintf(msg, sizeof(msg), "%s", NO_PC);
    else if (!sent)
        snprintf(msg, sizeof(msg), "💻 Các máy đang bật sẵn (hoặc không gửi được lệnh).");
    else
        snprintf(msg, sizeof(msg), "⚡ Đã gửi lệnh bật %d máy đang tắt, đang chờ máy lên mạng…", sent);
    send_text_with(c->token, c->chat_id, msg);
}

// Refresh: rebuild the computer list and edit the message the button is attached to, in place.
static void edit_list(const wol_config_t *c, int64_t chat_id, int64_t message_id)
{
    int n = wol_pcs_load(s_list);
    cJSON *markup = NULL;
    if (!n) {
        snprintf(s_text, sizeof(s_text), "%s", NO_PC);
    } else {
        snprintf(s_text, sizeof(s_text), "💻 Danh sách máy tính");
        markup = cJSON_CreateObject();
        list_pcs(n, cJSON_AddArrayToObject(markup, "inline_keyboard"));
    }
    cJSON *j = cJSON_CreateObject();
    if (!j) {
        cJSON_Delete(markup);
        return;
    }
    if (markup)
        cJSON_AddItemToObject(j, "reply_markup", markup);
    cJSON_AddNumberToObject(j, "chat_id", (double)chat_id);
    cJSON_AddNumberToObject(j, "message_id", (double)message_id);
    cJSON_AddStringToObject(j, "text", s_text);
    char *body = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    if (body) {
        tg_request(c->token, "editMessageText", body, 15000, false);
        free(body);
    }
}

static const char *reset_text(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return "mới cấp điện";
    case ESP_RST_SW:
        return "khởi động lại (cập nhật hoặc đổi cài đặt)";
    case ESP_RST_PANIC:
        return "lỗi phần mềm, tự khởi động lại";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "bị treo, tự khởi động lại";
    case ESP_RST_BROWNOUT:
        return "nguồn điện yếu (sụt áp)";
    case ESP_RST_EXT:
    case ESP_RST_USB:
        return "nút reset hoặc cổng USB";
    default:
        return "không rõ";
    }
}

static esp_err_t send_boot_message(const wol_config_t *c)
{
    char ip[20] = "", net[420], msg[720];
    wifi_get_ip(ip, sizeof(ip));
    public_ip_text(net, sizeof(net));
    snprintf(msg, sizeof(msg), "🔌 ESP32 đã khởi động\n📶 IP ESP32: %s\nℹ️ Lý do: %s\n\n%s\n\nGõ /menu để điều khiển.",
             ip, reset_text(), net);
    return send_text_with(c->token, c->chat_id, msg);
}

// a button under a message was pressed
static void handle_callback(const wol_config_t *c, cJSON *q)
{
    cJSON *id = cJSON_GetObjectItemCaseSensitive(q, "id"), *data = cJSON_GetObjectItemCaseSensitive(q, "data");
    cJSON *m = cJSON_GetObjectItemCaseSensitive(q, "message");
    cJSON *chat = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(m, "chat"), "id");
    cJSON *mid = cJSON_GetObjectItemCaseSensitive(m, "message_id");
    if (!c->chat_id || !cJSON_IsNumber(chat) || (int64_t)chat->valuedouble != c->chat_id || !cJSON_IsString(id))
        return;     // not the paired chat: ignore silently
    uint8_t mac[6];
    wol_pc_t pc;
    tg_act_t act = cJSON_IsString(data) ? tg_parse_action(data->valuestring, mac) : TG_ACT_NONE;
    bool found = act == TG_ACT_WAKE && wol_pc_find(mac, &pc);
    // always answered, else the button keeps spinning
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "callback_query_id", id->valuestring);
    if (act == TG_ACT_WAKE && !found)
        cJSON_AddStringToObject(j, "text", "Máy này không còn trong danh sách. Gõ /list để xem lại.");
    char *body = cJSON_PrintUnformatted(j);
    cJSON_Delete(j);
    if (body)
        tg_request(c->token, "answerCallbackQuery", body, 15000, false);
    free(body);
    switch (act) {
    case TG_ACT_WAKE:
        if (found) {
            ESP_LOGI(TAG, "button: wake %s", pc.mac);
            do_wake(c, &pc);
        }
        break;
    case TG_ACT_WAKE_ALL:
        do_wake_all(c);
        break;
    case TG_ACT_LIST:
        do_list(c);
        break;
    case TG_ACT_STATUS:
        do_status(c);
        break;
    case TG_ACT_REFRESH:
        if (cJSON_IsNumber(mid))
            edit_list(c, c->chat_id, (int64_t)mid->valuedouble);
        break;
    default:
        break;
    }
}

static void handle_message(const wol_config_t *c, int64_t chat, const char *text)
{
    tg_cmd_t cmd = tg_parse_command(text);
    if (chat != c->chat_id) {
        if (!c->chat_id && cmd == TG_CMD_START) {
            wol_settings_set_pending_chat(chat);
            char ip[20] = "", msg[300];
            wifi_get_ip(ip, sizeof(ip));
            snprintf(msg, sizeof(msg),
                     "👋 Chat ID của bạn: %" PRId64 "\nĐể ghép đôi: mở http://%s/#/wol trong mạng nhà và bấm \"Xác nhận\".",
                     chat, ip);
            send_text_with(c->token, chat, msg);
            ESP_LOGI(TAG, "pairing request from chat %" PRId64, chat);
        }
        return;     // not the paired chat: ignore silently
    }
    switch (cmd) {
    case TG_CMD_WAKE:
        ESP_LOGI(TAG, "/bat");
        if (wol_pcs_load(s_list) == 1)
            do_wake(c, &s_list[0]);
        else
            do_list(c);
        break;
    case TG_CMD_LIST:
        do_list(c);
        break;
    case TG_CMD_STATUS:
        do_status(c);
        break;
    case TG_CMD_MENU:
    case TG_CMD_START:
        do_menu(c);
        break;
    case TG_CMD_HELP:
        send_text_with(c->token, c->chat_id, HELP);
        break;
    default:
        break;
    }
}

static void fetch_username(const char *token)
{
    if (tg_request(token, "getMe", NULL, 15000, true) != 200)
        return;
    cJSON *j = cJSON_Parse(s_resp);
    cJSON *u = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(j, "result"), "username");
    if (cJSON_IsString(u))
        snprintf(s_username, sizeof(s_username), "@%s", u->valuestring);
    cJSON_Delete(j);
}

// Registers the slash-command menu (the ☰ button) once per connection. Idempotent.
static void register_commands(const char *token)
{
    const char *body =
        "{\"commands\":["
        "{\"command\":\"menu\",\"description\":\"Bảng điều khiển\"},"
        "{\"command\":\"list\",\"description\":\"Danh sách máy tính\"},"
        "{\"command\":\"bat\",\"description\":\"Bật máy tính\"},"
        "{\"command\":\"trangthai\",\"description\":\"Trạng thái máy in và ESP32\"},"
        "{\"command\":\"help\",\"description\":\"Trợ giúp\"}"
        "]}";
    tg_request(token, "setMyCommands", body, 15000, false);
}

static void bot_task(void *arg)
{
    int64_t offset = 0;
    bool synced = false;        // old updates skipped since boot / token change
    bool cmds_set = false;      // setMyCommands sent for the current token
    char last_token[96] = "";
    int backoff_s = 5;
    int boot_tries = BOOT_MSG_TRIES;    // the "ESP32 started" message; 0 once sent or given up
    wol_config_t *c = malloc(sizeof(*c));
    while (!c)
        vTaskDelay(pdMS_TO_TICKS(1000));
    for (;;) {
        wol_settings_load(c);
        if (!c->bot_on || !c->token[0]) {
            s_state = "off";
            set_error(NULL);
            boot_tries = 0;             // turned on later: that is no news of a start
            cmds_set = false;
            memset(s_wait, 0, sizeof(s_wait));
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(10000));
            continue;
        }
        if (strcmp(c->token, last_token)) {
            snprintf(last_token, sizeof(last_token), "%s", c->token);
            synced = false;
            cmds_set = false;
            s_username[0] = 0;
            memset(s_wait, 0, sizeof(s_wait));
        }
        if (!wifi_connected()) {
            s_state = "connecting";
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }
        if (usb_printer_job_active()) {     // printing comes first
            vTaskDelay(pdMS_TO_TICKS(2000));
            continue;
        }
        if (!s_username[0])
            fetch_username(c->token);
        if (c->chat_id)
            check_waits(c);
        char q[160];
        if (!synced)
            snprintf(q, sizeof(q), "getUpdates?offset=-1&timeout=0");
        else
            snprintf(q, sizeof(q), "getUpdates?offset=%" PRId64 "&timeout=%d&allowed_updates=%%5B%%22message%%22%%2C%%22callback_query%%22%%5D",
                     offset, waiting() ? 2 : POLL_TIMEOUT_S);
        int st = tg_request(c->token, q, NULL, (POLL_TIMEOUT_S + 15) * 1000, true);
        if (st != 200) {
            s_state = "error";
            if (st == 401 || st == 404)
                set_error("Token bot sai (Telegram trả về 401/404)");
            else if (st == 409)
                set_error("Bot đang được dùng ở nơi khác (webhook hoặc chương trình khác, 409)");
            else if (st < 0)
                set_error("Không kết nối được api.telegram.org");
            else {
                char e[48];
                snprintf(e, sizeof(e), "Telegram trả về HTTP %d", st);
                set_error(e);
            }
            ESP_LOGW(TAG, "getUpdates: HTTP %d, retry in %d s", st, backoff_s);
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(backoff_s * 1000));
            backoff_s = backoff_s * 2 > 300 ? 300 : backoff_s * 2;
            continue;
        }
        backoff_s = 5;
        s_state = "ok";
        set_error(NULL);
        cJSON *root = cJSON_Parse(s_resp);
        cJSON *result = cJSON_GetObjectItemCaseSensitive(root, "result");
        cJSON *u;
        cJSON_ArrayForEach(u, result) {
            cJSON *id = cJSON_GetObjectItemCaseSensitive(u, "update_id");
            if (cJSON_IsNumber(id) && (int64_t)id->valuedouble >= offset)
                offset = (int64_t)id->valuedouble + 1;
            if (!synced)
                continue;   // left over from before the boot: never act on it
            cJSON *cb = cJSON_GetObjectItemCaseSensitive(u, "callback_query");
            if (cb) {
                handle_callback(c, cb);
                continue;
            }
            cJSON *m = cJSON_GetObjectItemCaseSensitive(u, "message");
            cJSON *chat = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(m, "chat"), "id");
            cJSON *text = cJSON_GetObjectItemCaseSensitive(m, "text");
            if (cJSON_IsNumber(chat) && cJSON_IsString(text))
                handle_message(c, (int64_t)chat->valuedouble, text->valuestring);
        }
        cJSON_Delete(root);
        if (!synced) {
            synced = true;
            ESP_LOGI(TAG, "connected%s%s, old messages skipped", s_username[0] ? " as " : "", s_username);
        }
        if (!cmds_set) {
            register_commands(c->token);
            cmds_set = true;
        }
        if (boot_tries > 0) {
            if (!c->chat_id || send_boot_message(c) == ESP_OK)
                boot_tries = 0;
            else
                boot_tries--;
        }
    }
}

void telegram_bot_start(void)
{
    if (s_task)
        return;
    esp_log_level_set("HTTP_CLIENT", ESP_LOG_WARN);     // its debug lines would show the URL with the token
    s_http_lock = xSemaphoreCreateMutex();
    s_resp = heap_caps_malloc(RESP_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!s_resp)
        s_resp = malloc(RESP_MAX);
    if (!s_http_lock || !s_resp) {
        ESP_LOGE(TAG, "no memory for the Telegram bot");
        return;
    }
    if (xTaskCreatePinnedToCore(bot_task, "tg_bot", 8192, NULL, 3, &s_task, 0) != pdPASS)
        ESP_LOGE(TAG, "cannot start the Telegram bot task");
}
