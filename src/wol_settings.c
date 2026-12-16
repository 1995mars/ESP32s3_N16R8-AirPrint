#include "wol_settings.h"

#include <inttypes.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/lock.h>

#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "lwip/inet.h"
#include "nvs.h"
#include "telegram_bot.h"
#include "wol.h"
#include "wol_core.h"

#define NS "wol"

static volatile int64_t s_pending_chat;

// The computers: one NVS blob, kept in RAM once read.
#define PCS_KEY "pcs"
#define PCS_VERSION 1
typedef struct {
    uint8_t version, count;
    wol_pc_t pc[WOL_PC_MAX];
} pcs_blob_t;

static _lock_t s_pcs_lock;
static pcs_blob_t s_pcs;        // under s_pcs_lock
static bool s_pcs_loaded;

static void get_str(nvs_handle_t h, const char *key, char *out, size_t n)
{
    size_t len = n;
    if (nvs_get_str(h, key, out, &len) != ESP_OK)
        out[0] = 0;
}

// with s_pcs_lock held
static void pcs_read(void)
{
    if (s_pcs_loaded)
        return;
    memset(&s_pcs, 0, sizeof(s_pcs));
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READONLY, &h);
    if (e == ESP_ERR_NVS_NOT_FOUND) {
        s_pcs_loaded = true;        // nothing saved yet
        return;
    }
    if (e != ESP_OK)
        return;                     // NVS not ready: try again next time
    size_t len = sizeof(s_pcs);
    e = nvs_get_blob(h, PCS_KEY, &s_pcs, &len);
    if (e != ESP_OK || len < offsetof(pcs_blob_t, pc) || s_pcs.version != PCS_VERSION || s_pcs.count > WOL_PC_MAX ||
        len != offsetof(pcs_blob_t, pc) + s_pcs.count * sizeof(wol_pc_t)) {
        memset(&s_pcs, 0, sizeof(s_pcs));
        // the single computer of the first version becomes the first of the list
        uint8_t mac[6];
        wol_pc_t *p = &s_pcs.pc[0];
        get_str(h, "mac", p->mac, sizeof(p->mac));
        if (e == ESP_ERR_NVS_NOT_FOUND && wol_parse_mac(p->mac, mac)) {
            get_str(h, "pc_ip", p->ip, sizeof(p->ip));
            snprintf(p->name, sizeof(p->name), "Máy tính");
            s_pcs.count = 1;
        }
    }
    for (int i = 0; i < s_pcs.count; i++) {
        wol_pc_t *p = &s_pcs.pc[i];
        p->name[sizeof(p->name) - 1] = p->mac[sizeof(p->mac) - 1] = p->ip[sizeof(p->ip) - 1] = 0;
    }
    nvs_close(h);
    s_pcs_loaded = true;
}

// with s_pcs_lock held: saves next, then makes it the current list
static esp_err_t pcs_write(pcs_blob_t *next)
{
    next->version = PCS_VERSION;
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK)
        return e;
    e = nvs_set_blob(h, PCS_KEY, next, offsetof(pcs_blob_t, pc) + next->count * sizeof(wol_pc_t));
    if (e == ESP_OK)
        e = nvs_commit(h);
    nvs_close(h);
    if (e == ESP_OK)
        s_pcs = *next;
    return e;
}

// with s_pcs_lock held
static int pcs_index(const uint8_t mac[6])
{
    char m[18];
    wol_format_mac(mac, m);
    for (int i = 0; i < s_pcs.count; i++)
        if (!strcasecmp(s_pcs.pc[i].mac, m))
            return i;
    return -1;
}

int wol_pcs_load(wol_pc_t *out)
{
    _lock_acquire(&s_pcs_lock);
    pcs_read();
    int n = s_pcs.count;
    memcpy(out, s_pcs.pc, n * sizeof(*out));
    _lock_release(&s_pcs_lock);
    return n;
}

bool wol_pc_find(const uint8_t mac[6], wol_pc_t *out)
{
    _lock_acquire(&s_pcs_lock);
    pcs_read();
    int i = pcs_index(mac);
    if (i >= 0)
        *out = s_pcs.pc[i];
    _lock_release(&s_pcs_lock);
    return i >= 0;
}

void wol_settings_load(wol_config_t *c)
{
    memset(c, 0, sizeof(*c));
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK)
        return;
    get_str(h, "token", c->token, sizeof(c->token));
    int64_t id = 0;
    if (nvs_get_i64(h, "chat_id", &id) == ESP_OK)
        c->chat_id = id;
    uint8_t on = 0;
    if (nvs_get_u8(h, "bot_on", &on) == ESP_OK)
        c->bot_on = on != 0;
    nvs_close(h);
}

esp_err_t wol_settings_save(const wol_config_t *c)
{
    nvs_handle_t h;
    esp_err_t e = nvs_open(NS, NVS_READWRITE, &h);
    if (e != ESP_OK)
        return e;
    if ((e = nvs_set_str(h, "token", c->token)) == ESP_OK && (e = nvs_set_i64(h, "chat_id", c->chat_id)) == ESP_OK &&
        (e = nvs_set_u8(h, "bot_on", c->bot_on ? 1 : 0)) == ESP_OK)
        e = nvs_commit(h);
    nvs_close(h);
    return e;
}

void wol_settings_set_pending_chat(int64_t id)
{
    s_pending_chat = id;
}

int64_t wol_settings_pending_chat(void)
{
    return s_pending_chat;
}

static void send_json(airprint_http_t *h, const char *status, cJSON *j)
{
    char *s = j ? cJSON_PrintUnformatted(j) : NULL;
    if (s)
        airprint_http_send_ex(h, status, "application/json", "Cache-Control: no-store\r\n", s, strlen(s));
    else
        airprint_http_send(h, "500 Internal Server Error", "text/plain", "No memory", 9);
    free(s);
    cJSON_Delete(j);
}

static void reply(airprint_http_t *h, const char *status, bool ok, const char *message)
{
    cJSON *j = cJSON_CreateObject();
    if (j) {
        cJSON_AddBoolToObject(j, "ok", ok);
        cJSON_AddStringToObject(j, ok ? "message" : "error", message);
    }
    send_json(h, status, j);
}

static void id_text(int64_t id, char out[24])
{
    if (id)
        snprintf(out, 24, "%" PRId64, id);
    else
        out[0] = 0;
}

static void send_state(airprint_http_t *h)
{
    wol_config_t c;
    wol_settings_load(&c);
    char chat[24], pend[24];
    id_text(c.chat_id, chat);
    id_text(c.chat_id ? 0 : s_pending_chat, pend);
    cJSON *j = cJSON_CreateObject();
    if (j) {
        wol_pc_t *pcs = malloc(WOL_PC_MAX * sizeof(*pcs));
        int n = pcs ? wol_pcs_load(pcs) : 0;
        cJSON *a = cJSON_AddArrayToObject(j, "pcs");
        for (int i = 0; i < n; i++) {
            cJSON *o = cJSON_CreateObject();
            if (!o)
                break;
            cJSON_AddStringToObject(o, "name", pcs[i].name);
            cJSON_AddStringToObject(o, "mac", pcs[i].mac);
            cJSON_AddStringToObject(o, "ip", pcs[i].ip);
            int st = pcs[i].ip[0] ? wol_pc_state(pcs[i].mac) : -1;
            if (st < 0)
                cJSON_AddNullToObject(o, "online");
            else
                cJSON_AddBoolToObject(o, "online", st == 1);
            cJSON_AddItemToArray(a, o);
        }
        free(pcs);
        cJSON_AddNumberToObject(j, "pc_max", WOL_PC_MAX);
        cJSON_AddBoolToObject(j, "token_set", c.token[0] != 0);
        cJSON_AddStringToObject(j, "chat_id", chat);
        cJSON_AddStringToObject(j, "pending_chat", pend);
        cJSON_AddBoolToObject(j, "bot_on", c.bot_on);
        cJSON_AddStringToObject(j, "bot_state", telegram_bot_state());
        cJSON_AddStringToObject(j, "bot_error", telegram_bot_error());
        cJSON_AddStringToObject(j, "bot_name", telegram_bot_username());
    }
    send_json(h, "200 OK", j);
}

static const char *jstr(cJSON *j, const char *key)
{
    cJSON *v = cJSON_GetObjectItemCaseSensitive(j, key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

static void handle_save(airprint_http_t *h, cJSON *j)
{
    wol_config_t c;
    wol_settings_load(&c);
    const char *token = jstr(j, "token");
    if (token && token[0]) {
        if (strlen(token) >= sizeof(c.token) || !strchr(token, ':')) {
            reply(h, "400 Bad Request", false, "Token bot không hợp lệ (dạng 123456789:AA...)");
            return;
        }
        if (strcmp(token, c.token)) {
            snprintf(c.token, sizeof(c.token), "%s", token);
            c.chat_id = 0;      // another bot: pair again
            s_pending_chat = 0;
        }
    }
    cJSON *on = cJSON_GetObjectItemCaseSensitive(j, "bot_on");
    if (cJSON_IsBool(on))
        c.bot_on = cJSON_IsTrue(on);
    if (wol_settings_save(&c) != ESP_OK) {
        reply(h, "500 Internal Server Error", false, "Không lưu được cấu hình");
        return;
    }
    telegram_bot_reload();
    reply(h, "200 OK", true, "Đã lưu");
}

// {"action":"pc_save","old_mac":"" (new) or the edited one,"name","mac","ip"}
static void handle_pc_save(airprint_http_t *h, cJSON *j)
{
    const char *old = jstr(j, "old_mac"), *ip = jstr(j, "ip");
    uint8_t mac[6], old_mac[6];
    wol_pc_t pc = {0};
    struct in_addr a;
    if (!wol_clean_name(jstr(j, "name"), pc.name)) {
        reply(h, "400 Bad Request", false, "Tên máy trống hoặc quá dài");
        return;
    }
    if (!wol_parse_mac(jstr(j, "mac"), mac)) {
        reply(h, "400 Bad Request", false, "MAC không hợp lệ (ví dụ: AA:BB:CC:DD:EE:FF)");
        return;
    }
    wol_format_mac(mac, pc.mac);
    if (ip && ip[0]) {
        if (strlen(ip) >= sizeof(pc.ip) || inet_aton(ip, &a) == 0) {
            reply(h, "400 Bad Request", false, "IP máy tính không hợp lệ (ví dụ: 192.168.1.10)");
            return;
        }
        snprintf(pc.ip, sizeof(pc.ip), "%s", ip);
    }
    bool edit = old && old[0];
    if (edit && !wol_parse_mac(old, old_mac)) {
        reply(h, "400 Bad Request", false, "old_mac không hợp lệ");
        return;
    }
    pcs_blob_t *next = malloc(sizeof(*next));
    if (!next) {
        reply(h, "500 Internal Server Error", false, "Hết bộ nhớ");
        return;
    }
    const char *status = "200 OK", *msg = "Đã lưu máy tính";
    _lock_acquire(&s_pcs_lock);
    pcs_read();
    *next = s_pcs;
    int at = edit ? pcs_index(old_mac) : s_pcs.count, same = pcs_index(mac);
    if (at < 0) {
        status = "404 Not Found", msg = "Máy này không còn trong danh sách";
    } else if (same >= 0 && same != at) {
        status = "409 Conflict", msg = "MAC này đã có trong danh sách";
    } else if (at >= WOL_PC_MAX) {
        status = "409 Conflict", msg = "Danh sách đã đủ 10 máy";
    } else {
        next->pc[at] = pc;
        if (!edit)
            next->count++;
        if (pcs_write(next) != ESP_OK)
            status = "500 Internal Server Error", msg = "Không lưu được cấu hình";
    }
    _lock_release(&s_pcs_lock);
    free(next);
    bool ok = !strncmp(status, "200", 3);
    if (ok)
        wol_monitor_refresh();
    reply(h, status, ok, msg);
}

static void handle_pc_delete(airprint_http_t *h, cJSON *j)
{
    uint8_t mac[6];
    pcs_blob_t *next = malloc(sizeof(*next));
    if (!next || !wol_parse_mac(jstr(j, "mac"), mac)) {
        free(next);
        reply(h, "400 Bad Request", false, "MAC không hợp lệ");
        return;
    }
    const char *status = "200 OK", *msg = "Đã xoá máy tính";
    _lock_acquire(&s_pcs_lock);
    pcs_read();
    *next = s_pcs;
    int at = pcs_index(mac);
    if (at < 0) {
        status = "404 Not Found", msg = "Máy này không còn trong danh sách";
    } else {
        next->count--;
        memmove(&next->pc[at], &next->pc[at + 1], (next->count - at) * sizeof(wol_pc_t));
        memset(&next->pc[next->count], 0, sizeof(wol_pc_t));
        if (pcs_write(next) != ESP_OK)
            status = "500 Internal Server Error", msg = "Không lưu được cấu hình";
    }
    _lock_release(&s_pcs_lock);
    free(next);
    reply(h, status, !strncmp(status, "200", 3), msg);
}

static void handle_wake(airprint_http_t *h, cJSON *j)
{
    uint8_t mac[6];
    wol_pc_t pc;
    if (!wol_parse_mac(jstr(j, "mac"), mac) || !wol_pc_find(mac, &pc)) {
        reply(h, "404 Not Found", false, "Máy này không có trong danh sách");
    } else if (wol_send(mac) != ESP_OK) {
        reply(h, "500 Internal Server Error", false, "Không gửi được gói Wake-on-LAN");
    } else {
        char msg[WOL_NAME_MAX + 40];
        snprintf(msg, sizeof(msg), "Đã gửi lệnh bật %s", pc.name);
        reply(h, "200 OK", true, msg);
    }
}

bool wol_settings_http(airprint_http_t *h, const char *method, const char *path)
{
    if (strcmp(path, "/api/wol"))
        return false;
    if (!strcmp(method, "GET")) {
        send_state(h);
        return true;
    }
    if (strcmp(method, "POST")) {
        reply(h, "405 Method Not Allowed", false, "Chỉ hỗ trợ GET/POST");
        return true;
    }
    char body[1025];
    int n = airprint_http_read_body(h, body, sizeof(body) - 1);
    if (n <= 0 || n >= (int)sizeof(body) - 1) {
        reply(h, "400 Bad Request", false, "Dữ liệu trống hoặc quá dài");
        return true;
    }
    body[n] = 0;
    cJSON *j = cJSON_ParseWithLength(body, n);
    const char *action = jstr(j, "action");
    if (!action) {
        reply(h, "400 Bad Request", false, "Thiếu action");
    } else if (!strcmp(action, "save")) {
        handle_save(h, j);
    } else if (!strcmp(action, "wake")) {
        handle_wake(h, j);
    } else if (!strcmp(action, "pc_save")) {
        handle_pc_save(h, j);
    } else if (!strcmp(action, "pc_delete")) {
        handle_pc_delete(h, j);
    } else if (!strcmp(action, "pair") || !strcmp(action, "unpair")) {
        wol_config_t c;
        wol_settings_load(&c);
        bool pair = !strcmp(action, "pair");
        int64_t id = s_pending_chat;
        if (pair && !id) {
            reply(h, "409 Conflict", false, "Chưa có chat nào nhắn /start cho bot");
        } else {
            c.chat_id = pair ? id : 0;
            s_pending_chat = 0;
            if (wol_settings_save(&c) != ESP_OK) {
                reply(h, "500 Internal Server Error", false, "Không lưu được cấu hình");
            } else {
                telegram_bot_reload();
                if (pair)
                    telegram_bot_send_text(id, "✅ Đã ghép đôi với ESP32. Gõ /list để xem danh sách và bật máy tính.");
                reply(h, "200 OK", true, pair ? "Đã ghép đôi" : "Đã huỷ ghép đôi");
            }
        }
    } else if (!strcmp(action, "test")) {
        wol_config_t c;
        wol_settings_load(&c);
        if (!c.token[0] || !c.chat_id)
            reply(h, "409 Conflict", false, "Chưa có token hoặc chưa ghép đôi chat");
        else if (telegram_bot_send_text(c.chat_id, "✅ Tin thử từ ESP32 — bot đang hoạt động.") != ESP_OK)
            reply(h, "502 Bad Gateway", false, "Gửi tin tới Telegram thất bại");
        else
            reply(h, "200 OK", true, "Đã gửi tin thử");
    } else {
        reply(h, "400 Bad Request", false, "action không hợp lệ");
    }
    cJSON_Delete(j);
    return true;
}
