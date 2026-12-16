#include "network_settings.h"
#include "cloud_update.h"
#include "wifi.h"
#include "debug.h"
#include "hp_firmware.h"
#include "airprint_esp.h"
#include "wol_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "airprint.h"
#include "cJSON.h"
#include "canon_bjl.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "events.h"
#include "fake_scanner.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "local_config.h"
#include "mdns.h"
#include "nvs.h"
#include "print_job.h"
#include "printer_driver.h"
#include "scan_service.h"
#include "shared_buf.h"
#include "status_led.h"
#include "usb_printer.h"
#include "webui.h"

static const char *TAG = "airprint_esp";

#define IPP_PORT 631
#define RAW_PORT 9100           // JetDirect / AppSocket raw TCP printing
#define WEB_PORT 80             // the web UI for browsers (also on 631)
#define CANCEL_FORCE_MS 8000    // graceful cancel didn't finish: abort the USB transfer

static airprint_config_t s_cfg;
static char s_uuid[40];
static char s_hostname[64];
static char s_printer_name[2][64];
static int s_printer_name_cur;
static SemaphoreHandle_t s_identity_lock;   // the announced model (airprint_esp_driver_changed)
static char s_device_id[2][128];            // the current one and the one before (still being read)
static int s_device_id_cur;
static void (*s_on_job_state)(bool);
static esp_timer_handle_t s_cancel_timer;
static volatile bool s_job_running;
// The shared buffer takes all the PSRAM but this much, left for everything
// else (encoder strips, raster buffers, ...)
#define PSRAM_RESERVE (512 * 1024)
#define SHARED_BUF_MIN (1024 * 1024)

// MODE=dev: no printer; jobs are converted, checksummed and kept in the
// shared buffer. Scans come from the emulated scanner.
#define DEV_SCANNER_RATE (800 * 1024)   // about what full-speed USB gives
static uint8_t *s_cap;
static size_t s_cap_size, s_cap_len;
static bool s_cap_truncated;
static volatile bool s_dev_scanning;
static fake_scanner_t s_fake_scanner;
static scan_config_t s_scan_cfg;
static uint32_t s_dev_crc;
static int64_t s_dev_t0;

// ---------------------------------------------------------------------------
// printer status

static void add_reason(airprint_status_t *st, const char *reason)
{
    if (st->nreasons < (int)(sizeof(st->reasons) / sizeof(st->reasons[0])))
        st->reasons[st->nreasons++] = reason;
}

static void get_status(void *ctx, airprint_status_t *st)
{
    if (usb_printer_recovering()) {
        add_reason(st, "other-error");
        snprintf(st->message, sizeof(st->message), "Đang tự kết nối lại máy in Canon.");
        return;
    }
    if (usb_printer_needs_reconnect()) {
        add_reason(st, "other-error");
        snprintf(st->message, sizeof(st->message), "Rút và cắm lại cáp USB giữa ESP và máy in.");
        return;
    }
    st->connected = usb_printer_connected() && print_job_supported();
    if (!st->connected)
        return;
    st->busy = (usb_printer_job_active() && !s_job_running) || cloud_update_busy() || wifi_setup_pending();     // local test page or scan
    bool scanning = usb_scanner_active();
    if (scanning)
        snprintf(st->message, sizeof(st->message), "Scanning");

    // the printer's own status (reasons, message, ink) as its driver reads it
    usb_printer_status_t cs;
    bool have = usb_printer_get_status(&cs);
    const printer_driver_t *drv = print_job_driver();
    if (drv->status)
        drv->status(have ? cs.state : NULL, have ? cs.detail : NULL, have ? cs.data : NULL, st);
    const char *d = have ? cs.detail : "";
    // USB printer class port status: paper empty
    uint8_t port = 0;
    if (!s_job_running && !scanning && usb_printer_port_status(&port) == ESP_OK && (port & 0x20) &&
        !strstr(d, "MediaEmpty")) {
        add_reason(st, "media-empty-error");
        snprintf(st->message, sizeof(st->message), "Out of paper");
    }
}

// ---------------------------------------------------------------------------
// job hooks

static int job_open(void *ctx)
{
    // A queued document can become active while the USB client reconnects.
    TickType_t start = xTaskGetTickCount();
    while (usb_printer_recovering() && xTaskGetTickCount() - start < pdMS_TO_TICKS(7500))
        vTaskDelay(pdMS_TO_TICKS(50));
    debug_memory("IPP job begin");
    if (!print_job_supported()) { ESP_LOGE(TAG,"no supported USB printer attached"); return -1; }
    esp_err_t err = usb_printer_job_begin();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "printer not available: %s", esp_err_to_name(err));
        return -1;
    }
    s_job_running = true;
    return 0;
}

static int job_write(void *ctx, const uint8_t *data, size_t len)
{
    return usb_printer_write(data, len) == ESP_OK ? 0 : -1;
}

static int job_read(void *ctx, uint8_t *data, size_t len, unsigned timeout_ms)
{
    return usb_printer_read(data, len, timeout_ms);
}
static int job_flush(void *ctx)
{
    return usb_printer_flush() == ESP_OK ? 0 : -1;
}

static int job_sync(void *ctx, const char *what)
{
    return print_job_sync(what);
}

static void job_close(void *ctx, bool link_ok)
{
    usb_printer_job_end(link_ok); // sends the job's last bytes while the cancel timer is active
    esp_timer_stop(s_cancel_timer);
    s_job_running = false;
    ESP_LOGI(TAG, "IPP printer link closed: %s", link_ok ? "released" : "USB reset attempted");
    debug_memory("IPP job end");
}

static void cancel_timeout(void *arg)
{
    if (s_job_running) {
        ESP_LOGW(TAG, "job did not stop, aborting the transfer");
        usb_printer_cancel();
    }
}

// The pipeline stops at the next raster line and ejects the sheet. If the
// printer is stuck (no paper), writes block: force-abort after a while.
static void job_cancel(void *ctx)
{
    esp_timer_stop(s_cancel_timer);
    esp_timer_start_once(s_cancel_timer, CANCEL_FORCE_MS * 1000ULL);
}

static void job_state(void *ctx, bool printing)
{
    if (s_on_job_state)
        s_on_job_state(printing);
}

static void identify(void *ctx)
{
    ESP_LOGI(TAG, "Identify-Printer");
    status_led_identify();
}

// ---------------------------------------------------------------------------
// MODE=dev backend: a printer that accepts everything and prints nothing

static void dev_get_status(void *ctx, airprint_status_t *st)
{
    st->connected = true;
    snprintf(st->message, sizeof(st->message), "Dev mode: jobs are not printed");
    st->nsupplies = 2;
    st->supply[0].name = "Black";
    st->supply[0].color = "#000000";
    st->supply[0].level = 80;
    st->supply[1].name = "Color";
    st->supply[1].color = "#00FFFF#FF00FF#FFFF00";
    st->supply[1].level = 30;
}

static int dev_job_open(void *ctx)
{
    if (s_job_running || s_dev_scanning)
        return -1;
    s_cap = sbuf_acquire(SBUF_PRINT, &s_cap_size);     // NULL: CRC only
    s_cap_len = 0;
    s_cap_truncated = false;
    s_dev_crc = 0;
    s_dev_t0 = esp_timer_get_time();
    s_job_running = true;
    if (s_cap)
        ESP_LOGI(TAG, "dev job started (capture buffer %u KB)", (unsigned)(s_cap_size / 1024));
    else
        ESP_LOGI(TAG, "dev job started (capture buffer in use or missing: CRC only)");
    return 0;
}

static int dev_job_write(void *ctx, const uint8_t *data, size_t len)
{
    s_dev_crc = bjl_crc32(s_dev_crc, data, len);
    if (s_cap && s_cap_len + len <= s_cap_size) {
        memcpy(s_cap + s_cap_len, data, len);
        s_cap_len += len;
    } else {
        s_cap_truncated = true;
        s_cap_len += s_cap ? 0 : len;
    }
    return 0;
}

static int dev_job_sync(void *ctx, const char *what)
{
    ESP_LOGI(TAG, "dev: %s (would wait for the printer here)", what);
    return 0;
}

static void dev_job_close(void *ctx, bool ok)
{
    if (s_cap)
        sbuf_release(SBUF_PRINT, s_cap_truncated ? 0 : s_cap_len);
    s_job_running = false;
    ESP_LOGI(TAG, "DEV job done: %u bytes of printer data, crc32 %08lx, %lld ms%s%s", (unsigned)s_cap_len,
             (unsigned long)s_dev_crc, (long long)((esp_timer_get_time() - s_dev_t0) / 1000),
             s_cap_truncated ? ", capture truncated" : "", ok ? "" : ", job failed");
    if (s_cap && !s_cap_truncated)
        ESP_LOGI(TAG, "download: curl -o last-job.prn http://<this IP>/dev/last-job.prn");
    ESP_LOGI(TAG, "internal RAM free %u (min %u), PSRAM free %u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

static esp_err_t announce(const char *hostname);

static void set_printer_name_buf(const char *name)
{
    int next = s_printer_name_cur ^ 1;
    snprintf(s_printer_name[next], sizeof(s_printer_name[next]), "%s", (name && name[0]) ? name : PRINTER_NAME);
    s_printer_name_cur = next;
    s_cfg.name = s_printer_name[next];
}

static void load_printer_name(void)
{
    char saved[64] = "";
    nvs_handle_t h;
    if (nvs_open("printer_cfg", NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(saved);
        if (nvs_get_str(h, "name", saved, &len) != ESP_OK)
            saved[0] = '\0';
        nvs_close(h);
    }
    set_printer_name_buf(saved[0] ? saved : PRINTER_NAME);
}

static esp_err_t save_printer_name(const char *name)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("printer_cfg", NVS_READWRITE, &h);
    if (err != ESP_OK)
        return err;
    if (name && name[0]) {
        err = nvs_set_str(h, "name", name);
    } else {
        err = nvs_erase_key(h, "name");
        if (err == ESP_ERR_NVS_NOT_FOUND)
            err = ESP_OK;
    }
    if (err == ESP_OK)
        err = nvs_commit(h);
    nvs_close(h);
    return err;
}

static void reply_name_json(airprint_http_t *h, const char *status, const char *message)
{
    cJSON *j = cJSON_CreateObject();
    if (!j) {
        airprint_http_send(h, "500 Internal Server Error", "text/plain", "No memory", 9);
        return;
    }
    cJSON_AddStringToObject(j, "name", s_cfg.name ? s_cfg.name : PRINTER_NAME);
    cJSON_AddStringToObject(j, "default", PRINTER_NAME);
    if (message)
        cJSON_AddStringToObject(j, "message", message);
    char *s = cJSON_PrintUnformatted(j);
    if (s)
        airprint_http_send_ex(h, status, "application/json", "Cache-Control: no-store\r\n", s, strlen(s));
    else
        airprint_http_send(h, "500 Internal Server Error", "text/plain", "No memory", 9);
    free(s);
    cJSON_Delete(j);
}

static bool printer_name_http(airprint_http_t *h, const char *method, const char *path)
{
    if (strcmp(path, "/api/printer-name") != 0)
        return false;
    if (strcmp(method, "GET") == 0) {
        reply_name_json(h, "200 OK", NULL);
        return true;
    }
    if (strcmp(method, "POST") != 0) {
        reply_name_json(h, "405 Method Not Allowed", "Chỉ hỗ trợ GET/POST.");
        return true;
    }
    char body[256];
    int n = airprint_http_read_body(h, body, sizeof(body) - 1);
    if (n <= 0 || (size_t)n >= sizeof(body) - 1) {
        reply_name_json(h, "400 Bad Request", "Dữ liệu không hợp lệ.");
        return true;
    }
    body[n] = '\0';
    cJSON *j = cJSON_ParseWithLength(body, n);
    cJSON *item = j ? cJSON_GetObjectItemCaseSensitive(j, "name") : NULL;
    if (!cJSON_IsString(item)) {
        cJSON_Delete(j);
        reply_name_json(h, "400 Bad Request", "Thiếu trường tên máy in.");
        return true;
    }
    const char *raw = item->valuestring;
    while (*raw == ' ' || *raw == '\t' || *raw == '\r' || *raw == '\n')
        raw++;
    size_t len = strlen(raw);
    while (len > 0 && (raw[len - 1] == ' ' || raw[len - 1] == '\t' || raw[len - 1] == '\r' || raw[len - 1] == '\n'))
        len--;
    if (len > 48) {
        cJSON_Delete(j);
        reply_name_json(h, "400 Bad Request", "Tên máy in tối đa 48 ký tự (byte).");
        return true;
    }
    char clean[52];
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (c < 0x20 || c == 0x7f) {
            cJSON_Delete(j);
            reply_name_json(h, "400 Bad Request", "Tên máy in không được chứa ký tự điều khiển.");
            return true;
        }
        clean[i] = (char)c;
    }
    clean[len] = '\0';
    cJSON_Delete(j);

    if (save_printer_name(clean) != ESP_OK) {
        reply_name_json(h, "500 Internal Server Error", "Không lưu được tên máy in vào bộ nhớ NVS.");
        return true;
    }
    if (s_identity_lock)
        xSemaphoreTake(s_identity_lock, portMAX_DELAY);
    set_printer_name_buf(clean);
    mdns_instance_name_set(s_cfg.name);
    mdns_service_remove_all();
    announce(s_hostname);
    if (s_identity_lock)
        xSemaphoreGive(s_identity_lock);
    events_poke();
    ESP_LOGI(TAG, "printer name updated: \"%s\"", s_cfg.name);
    reply_name_json(h, "200 OK",
                    clean[0] ? "Đã lưu tên máy in và cập nhật trên mạng LAN."
                             : "Đã khôi phục tên máy in mặc định.");
    return true;
}

static void reboot_task(void *arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP_LOGW(TAG, "restarting ESP32-S3 by Web UI request");
    esp_restart();
}

static bool reboot_http(airprint_http_t *h, const char *method, const char *path)
{
    if (strcmp(path, "/api/reboot") != 0)
        return false;
    if (strcmp(method, "POST") != 0) {
        const char *msg = "{\"ok\":false,\"message\":\"Chỉ hỗ trợ POST.\"}";
        airprint_http_send_ex(h, "405 Method Not Allowed", "application/json",
                              "Cache-Control: no-store\r\n", msg, strlen(msg));
        return true;
    }
    if (cloud_update_busy()) {
        const char *msg = "{\"ok\":false,\"message\":\"Đang cập nhật OTA, vui lòng đợi hoàn tất.\"}";
        airprint_http_send_ex(h, "409 Conflict", "application/json",
                              "Cache-Control: no-store\r\n", msg, strlen(msg));
        return true;
    }
    static bool s_rebooting = false;
    if (!s_rebooting) {
        s_rebooting = true;
        if (xTaskCreate(reboot_task, "web_reboot", 2048, NULL, 5, NULL) != pdPASS) {
            s_rebooting = false;
            const char *msg = "{\"ok\":false,\"message\":\"Không thể khởi tạo tác vụ khởi động lại.\"}";
            airprint_http_send_ex(h, "500 Internal Server Error", "application/json",
                                  "Cache-Control: no-store\r\n", msg, strlen(msg));
            return true;
        }
    }
    const char *ok = "{\"ok\":true,\"message\":\"Đang khởi động lại mạch ESP32-S3…\"}";
    airprint_http_send_ex(h, "200 OK", "application/json",
                          "Cache-Control: no-store\r\n", ok, strlen(ok));
    return true;
}

static bool web_http(airprint_http_t *h, const char *method, const char *path)
{
    return printer_name_http(h, method, path) || reboot_http(h, method, path) || wol_settings_http(h, method, path) ||
           scan_service_http(h, method, path) || events_http(h, method, path) ||
           webui_http(h, method, path);
}

static bool dev_http(void *ctx, airprint_http_t *h, const char *method, const char *path)
{
    if (strcmp(path, "/dev/last-job.prn") != 0)
        return wifi_setup_http(h,method,path) || cloud_update_http(h,method,path) || network_settings_http(h,method,path) || debug_http(h, method, path) || hp_firmware_http(h, method, path) || web_http(h, method, path);
    size_t len;
    const uint8_t *data = sbuf_read_begin(SBUF_PRINT, &len);
    if (!data)
        return false;
    airprint_http_send(h, "200 OK", "application/octet-stream", data, len);
    sbuf_read_end();
    return true;
}

static bool dev_scan_available(void *ctx)
{
    return true;
}

static int dev_scan_open(void *ctx)
{
    if (s_job_running)
        return -1;
    s_dev_scanning = true;
    return 0;
}

static void dev_scan_close(void *ctx)
{
    if (s_fake_scanner.errors)
        ESP_LOGW(TAG, "emulated scanner: %d protocol violations, first: %s", s_fake_scanner.errors,
                 s_fake_scanner.error);
    s_dev_scanning = false;
}

// ---------------------------------------------------------------------------
// scanner

static bool scan_available(void *ctx)
{
    return print_job_driver()->scanner && usb_scanner_present();
}

static int scan_open(void *ctx)
{
    esp_err_t err = usb_scanner_begin();
    if (err != ESP_OK)
        ESP_LOGW(TAG, "scanner not available: %s", esp_err_to_name(err));
    return err == ESP_OK ? 0 : -1;
}

static void scan_close(void *ctx)
{
    usb_scanner_end();
}

static int scan_io_result(int r)
{
    return r >= 0 ? r : r == USB_SCAN_TIMEOUT ? PIXMA_ETIMEDOUT : PIXMA_EIO;
}

static int scan_write(void *ctx, const uint8_t *data, size_t len, int timeout_ms)
{
    return scan_io_result(usb_scanner_write(data, len, (uint32_t)timeout_ms));
}

static int scan_read(void *ctx, uint8_t *buf, size_t len, int timeout_ms)
{
    return scan_io_result(usb_scanner_read(buf, len, (uint32_t)timeout_ms));
}

static void scan_sleep(void *ctx, int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static bool http_handler(void *ctx, airprint_http_t *h, const char *method, const char *path)
{
    return wifi_setup_http(h,method,path) || cloud_update_http(h,method,path) || network_settings_http(h,method,path) || debug_http(h, method, path) || hp_firmware_http(h, method, path) || web_http(h, method, path);
}

// Most of the PSRAM, for scans (and the dev mode print capture)
static void alloc_shared_buf(void)
{
    if (!print_job_driver()->scanner && strcmp(MODE, "dev") != 0) { sbuf_init(NULL, 0); return; }
    size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    size_t size = largest > PSRAM_RESERVE + SHARED_BUF_MIN ? largest - PSRAM_RESERVE : 0;
    uint8_t *buf = size ? heap_caps_malloc(size, MALLOC_CAP_SPIRAM) : NULL;
    sbuf_init(buf, buf ? size : 0);
    if (buf)
        ESP_LOGI(TAG, "shared buffer: %u KB of PSRAM (%u KB PSRAM left)", (unsigned)(size / 1024),
                 (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
    else
        ESP_LOGW(TAG, "no PSRAM for the shared buffer: scanning disabled");
}

// ---------------------------------------------------------------------------

// The printer and scanner services of the current driver
static esp_err_t announce(const char *hostname)
{
    esp_err_t err;
    const printer_driver_t *drv = s_cfg.driver;
    char adminurl[96], product[64], urf[64];
    snprintf(adminurl, sizeof(adminurl), "http://%s.local/", hostname);
    snprintf(product, sizeof(product), "(%s)", drv->usb_mdl);
    printer_driver_urf(drv, urf, sizeof(urf));
    // Bonjour Printing / AirPrint TXT record
    mdns_txt_item_t txt[] = {
        {"txtvers", "1"},
        {"qtotal", "1"},
        {"rp", "ipp/print"},
        {"ty", s_cfg.make_model},
        {"product", product},
        {"note", ""},
        {"adminurl", adminurl},
        {"priority", "50"},
        {"pdl", AIRPRINT_PDL},
        {"URF", urf},
        {"UUID", s_uuid},
        {"Color", drv->color ? "T" : "F"},
        {"Duplex", "F"},
        {"Copies", "F"},
        {"kind", "document"},
        {"PaperMax", "<legal-A4"},     // up to A4
        {"usb_MFG", drv->usb_mfg},
        {"usb_MDL", drv->usb_mdl},
        {"air", "none"},
        {"Transparent", "T"},
        {"Binary", "T"},
        {"TBCP", "F"},
        {"Scan", drv->scanner ? "T" : "F"},    // the eSCL scanner below, same UUID
        {"Fax", "F"},
    };
    const char *inst = (s_cfg.name && s_cfg.name[0]) ? s_cfg.name : PRINTER_NAME;
    err = mdns_service_add(inst, "_ipp", "_tcp", IPP_PORT, txt, sizeof(txt) / sizeof(txt[0]));
    if (err != ESP_OK)
        return err;
    // "_universal" is what iOS looks for; "_print" is IPP Everywhere
    mdns_service_subtype_add_for_host(inst, "_ipp", "_tcp", NULL, "_universal");
    mdns_service_subtype_add_for_host(inst, "_ipp", "_tcp", NULL, "_print");

    // JetDirect / AppSocket RAW TCP 9100 discovery (all non-CAPT printers)
    if (strncmp(drv->id, "canon-lbp", 9) != 0) {
        mdns_txt_item_t pdl_txt[] = {
            {"txtvers", "1"},
            {"qtotal", "1"},
            {"ty", s_cfg.make_model},
            {"product", product},
            {"note", ""},
            {"adminurl", adminurl},
            {"priority", "60"},
            {"pdl", "application/octet-stream"},
            {"usb_MFG", drv->usb_mfg},
            {"usb_MDL", drv->usb_mdl},
            {"Transparent", "T"},
            {"Binary", "T"},
            {"TBCP", "F"},
        };
        if (mdns_service_add(inst, "_pdl-datastream", "_tcp", RAW_PORT, pdl_txt,
                             sizeof(pdl_txt) / sizeof(pdl_txt[0])) != ESP_OK)
            ESP_LOGW(TAG, "cannot announce _pdl-datastream on port %d", RAW_PORT);
    }

    if (!drv->scanner) {
        ESP_LOGI(TAG, "announced \"%s\" as %s.local:%d", inst, hostname, IPP_PORT);
        return ESP_OK;
    }
    // eSCL scanner (AirScan): macOS Image Capture / Preview, sane-airscan, Windows
    char icon[96];
    snprintf(icon, sizeof(icon), "http://%s.local/icon.png", hostname);
    mdns_txt_item_t scan_txt[] = {
        {"txtvers", "1"},
        {"vers", "2.0"},
        {"rs", "eSCL"},
        {"ty", s_cfg.make_model},
        {"note", ""},
        {"pdl", "image/jpeg"},
        {"cs", "color"},
        {"is", "platen"},
        {"duplex", "F"},
        {"UUID", s_uuid},
        {"adminurl", adminurl},
        {"representation", icon},
    };
    err = mdns_service_add(inst, "_uscan", "_tcp", WEB_PORT, scan_txt, sizeof(scan_txt) / sizeof(scan_txt[0]));
    if (err != ESP_OK)
        ESP_LOGW(TAG, "cannot announce the scanner: %s", esp_err_to_name(err));
    ESP_LOGI(TAG, "announced \"%s\" as %s.local:%d", inst, hostname, IPP_PORT);
    return ESP_OK;
}

static esp_err_t start_mdns(const char *hostname)
{
    esp_err_t err = mdns_init();
    if (err != ESP_OK)
        return err;
    mdns_hostname_set(hostname);
    mdns_instance_name_set((s_cfg.name && s_cfg.name[0]) ? s_cfg.name : PRINTER_NAME);
    return announce(hostname);
}

// What IPP, eSCL and mDNS say the printer is. Other tasks read these while
// they change: each pointer is written whole, and the device id that was
// replaced stays valid until the next change.
static void set_identity(const printer_driver_t *drv)
{
    int i = s_device_id_cur ^ 1;
    snprintf(s_device_id[i], sizeof(s_device_id[i]), "MFG:%s;MDL:%s;CMD:URF,PWG;CLS:PRINTER;", drv->usb_mfg,
             drv->usb_mdl);
    s_device_id_cur = i;
    s_cfg.device_id = s_device_id[i];
    s_cfg.make_model = drv->make_model;
    s_scan_cfg.make_model = drv->make_model;
    s_cfg.driver = drv;
}

void airprint_esp_driver_changed(void)
{
    if (!s_identity_lock)
        return;     // not started: airprint_esp_start takes the driver as it is then
    xSemaphoreTake(s_identity_lock, portMAX_DELAY);
    const printer_driver_t *drv = print_job_driver();
    if (s_cfg.driver && drv != s_cfg.driver) {
        ESP_LOGI(TAG, "printer model changed: %s -> %s", s_cfg.driver->make_model, drv->make_model);
        set_identity(drv);
        mdns_service_remove_all();
        announce(s_hostname);
    }
    xSemaphoreGive(s_identity_lock);
}

esp_err_t airprint_esp_start(const char *hostname, void (*on_job_state)(bool printing))
{
    s_on_job_state = on_job_state;
    // stable per-board UUID from the MAC address
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
#if defined(PRINTSERVER_PROFILE_PIXMA)
    snprintf(s_uuid, sizeof(s_uuid), "a4d1e9b4-0b6f-4c3e-9d2a-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2],mac[3],mac[4],mac[5]);
#elif defined(PRINTSERVER_PROFILE_STANDARD)
    snprintf(s_uuid, sizeof(s_uuid), "a4d1e9b5-0b6f-4c3e-9d2a-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2],mac[3],mac[4],mac[5]);
#elif defined(PRINTSERVER_PROFILE_CANON)
    snprintf(s_uuid, sizeof(s_uuid), "a4d1e9b3-0b6f-4c3e-9d2a-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2],
             mac[3], mac[4], mac[5]);
#else
    snprintf(s_uuid, sizeof(s_uuid), "a4d1e9b2-0b6f-4c3e-9d2a-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2],
             mac[3], mac[4], mac[5]);
#endif

    const esp_timer_create_args_t targs = {.callback = cancel_timeout, .name = "ipp_cancel"};
    esp_timer_create(&targs, &s_cancel_timer);

    const printer_driver_t *drv = print_job_driver();
    ESP_LOGI(TAG, "printer driver: %s (%s)", drv->id, drv->make_model);
    snprintf(s_hostname, sizeof(s_hostname), "%s", hostname);
    s_cfg = (airprint_config_t){
        .name = PRINTER_NAME,
        .uuid = s_uuid,
        .port = IPP_PORT,
        .web_port = WEB_PORT,
        .get_status = get_status,
        .job_open = job_open,
        .job_write = job_write,
        .job_read = job_read,
        .job_flush = job_flush,
        .job_sync = job_sync,
        .job_close = job_close,
        .job_cancel = job_cancel,
        .job_state = job_state,
        .identify = identify,
    };
    load_printer_name();
    alloc_shared_buf();
    s_scan_cfg = (scan_config_t){
        .available = scan_available,
        .open = scan_open,
        .close = scan_close,
        .io = {.write = scan_write, .read = scan_read, .sleep_ms = scan_sleep},
        .state = job_state,
        .uuid = s_uuid,
    };
    set_identity(drv);
    s_cfg.http_handler = http_handler;
    s_cfg.home_html = SCAN_HOME_HTML;
    if (strcmp(MODE, "dev") == 0) {
        ESP_LOGW(TAG, "MODE=dev: AirPrint jobs are converted but NOT printed, scans come from an emulated scanner");
        s_cfg.get_status = dev_get_status;
        s_cfg.job_open = dev_job_open;
        s_cfg.job_write = dev_job_write;
        s_cfg.job_sync = dev_job_sync;
        s_cfg.job_close = dev_job_close;
        s_cfg.job_cancel = NULL;
        s_cfg.http_handler = dev_http;
        if (fake_scanner_init(&s_fake_scanner, DEV_SCANNER_RATE) == 0) {
            s_scan_cfg.available = dev_scan_available;
            s_scan_cfg.open = dev_scan_open;
            s_scan_cfg.close = dev_scan_close;
            s_scan_cfg.io = fake_scanner_io(&s_fake_scanner);
        }
    }
    scan_service_init(&s_scan_cfg);
    // live state for the web UI (GET /events)
    events_add_source("printer", airprint_status_json, NULL);
    events_add_source("scan", scan_service_status_json, NULL);
    if (airprint_start(&s_cfg) != 0 || events_start() != 0)
        return ESP_FAIL;
    esp_err_t err = start_mdns(hostname);
    // from now on a printer of another model changes what is announced; one
    // plugged in while this started is caught up here
    s_identity_lock = xSemaphoreCreateMutex();
    airprint_esp_driver_changed();
    return err;
}
