#include "wol.h"

#include <stdlib.h>
#include <string.h>
#include <sys/lock.h>

#include "esp_log.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/ip_addr.h"
#include "lwip/sockets.h"
#include "ping/ping_sock.h"
#include "wifi.h"
#include "wol_core.h"
#include "wol_settings.h"

static const char *TAG = "wol";

// last ping of each computer
static struct {
    char mac[18];
    int8_t state;
} s_seen[WOL_PC_MAX];
static _lock_t s_seen_lock;
static TaskHandle_t s_monitor;

esp_err_t wol_send(const uint8_t mac[6])
{
    uint8_t pkt[WOL_PACKET_LEN];
    wol_build_packet(mac, pkt);
    int s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0)
        return ESP_FAIL;
    int yes = 1;
    setsockopt(s, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));

    uint32_t targets[2];
    int nt = 0;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t info;
    if (netif && esp_netif_get_ip_info(netif, &info) == ESP_OK && info.ip.addr)
        targets[nt++] = info.ip.addr | ~info.netmask.addr;     // network byte order
    targets[nt++] = htonl(INADDR_BROADCAST);

    int sent = 0;
    for (int round = 0; round < 3; round++) {
        for (int i = 0; i < nt; i++) {
            struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(9)};
            a.sin_addr.s_addr = targets[i];
            if (sendto(s, pkt, sizeof(pkt), 0, (struct sockaddr *)&a, sizeof(a)) == (int)sizeof(pkt))
                sent++;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    close(s);
    char m[18];
    wol_format_mac(mac, m);
    ESP_LOGI(TAG, "magic packet for %s: %d/%d sent", m, sent, 3 * nt);
    return sent ? ESP_OK : ESP_FAIL;
}

esp_err_t wol_send_first(void)
{
    wol_pc_t *pcs = malloc(WOL_PC_MAX * sizeof(*pcs));
    if (!pcs)
        return ESP_ERR_NO_MEM;
    uint8_t mac[6];
    bool found = wol_pcs_load(pcs) > 0 && wol_parse_mac(pcs[0].mac, mac);
    free(pcs);
    if (!found) {
        ESP_LOGW(TAG, "no computer saved: open the web page, tab Wake-on-LAN");
        return ESP_ERR_INVALID_STATE;
    }
    return wol_send(mac);
}

typedef struct {
    SemaphoreHandle_t done;
    volatile bool ok;
} ping_ctx_t;

static void on_ping_success(esp_ping_handle_t h, void *arg)
{
    ((ping_ctx_t *)arg)->ok = true;
}

static void on_ping_end(esp_ping_handle_t h, void *arg)
{
    xSemaphoreGive(((ping_ctx_t *)arg)->done);
}

bool wol_ping(const char *ip, int timeout_ms)
{
    ip_addr_t target;
    if (!ip || !ip[0] || !ipaddr_aton(ip, &target))
        return false;
    ping_ctx_t *ctx = calloc(1, sizeof(*ctx));
    if (!ctx)
        return false;
    ctx->done = xSemaphoreCreateBinary();
    if (!ctx->done) {
        free(ctx);
        return false;
    }
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    cfg.target_addr = target;
    cfg.count = 1;
    cfg.timeout_ms = timeout_ms;
    cfg.interval_ms = 100;
    cfg.task_stack_size = 3072;
    esp_ping_callbacks_t cbs = {.cb_args = ctx, .on_ping_success = on_ping_success, .on_ping_end = on_ping_end};
    esp_ping_handle_t h;
    if (esp_ping_new_session(&cfg, &cbs, &h) != ESP_OK) {
        vSemaphoreDelete(ctx->done);
        free(ctx);
        return false;
    }
    esp_ping_start(h);
    bool ended = xSemaphoreTake(ctx->done, pdMS_TO_TICKS(timeout_ms + 2000)) == pdTRUE;
    esp_ping_stop(h);
    esp_ping_delete_session(h);
    bool ok = ctx->ok;
    vSemaphoreDelete(ctx->done);
    if (ended)
        free(ctx);      // else the ping task may still call back: leak the few bytes rather than crash
    return ok;
}

int wol_pc_state(const char *mac)
{
    int st = -1;
    _lock_acquire(&s_seen_lock);
    for (int i = 0; i < WOL_PC_MAX; i++)
        if (s_seen[i].mac[0] && !strcmp(s_seen[i].mac, mac))
            st = s_seen[i].state;
    _lock_release(&s_seen_lock);
    return st;
}

static void monitor_task(void *arg)
{
    static wol_pc_t pcs[WOL_PC_MAX];
    static int8_t state[WOL_PC_MAX];
    for (;;) {
        int n = wol_pcs_load(pcs);
        if (wifi_connected()) {
            for (int i = 0; i < n; i++)
                state[i] = !pcs[i].ip[0] ? -1 : wol_ping(pcs[i].ip, 1000) ? 1 : 0;
            _lock_acquire(&s_seen_lock);
            memset(s_seen, 0, sizeof(s_seen));
            for (int i = 0; i < n; i++) {
                memcpy(s_seen[i].mac, pcs[i].mac, sizeof(s_seen[i].mac));
                s_seen[i].state = state[i];
            }
            _lock_release(&s_seen_lock);
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(15000));
    }
}

void wol_monitor_refresh(void)
{
    if (s_monitor)
        xTaskNotifyGive(s_monitor);
}

void wol_monitor_start(void)
{
    if (!s_monitor)
        xTaskCreatePinnedToCore(monitor_task, "wol_mon", 3072, NULL, 2, &s_monitor, 0);
}
