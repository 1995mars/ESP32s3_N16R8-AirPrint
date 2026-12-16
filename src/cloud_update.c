#include "cloud_update.h"
#include "brand.h"
#include "cJSON.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_image_format.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "usb_printer.h"
#include "wifi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUTO_OTA_FIRST_DELAY_S 35
#define AUTO_OTA_INTERVAL_S (6 * 3600)

enum {
  OTA_MODE_CHECK = 0,
  OTA_MODE_INSTALL = 1,
  OTA_MODE_AUTO = 2,
};

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static bool busy;
static bool auto_enabled = true;
static bool scheduler_started;
static int progress;
static int64_t allowed_until;
static char state[24] = "idle",
            message[320] = "Bấm kiểm tra hoặc để máy tự kiểm tra bản mới từ GitHub.",
            latest[32] = "", notes[640] = "";

static void status(const char *s, const char *m, int pct) {
  taskENTER_CRITICAL(&lock);
  snprintf(state, sizeof(state), "%s", s);
  snprintf(message, sizeof(message), "%s", m);
  progress = pct;
  taskEXIT_CRITICAL(&lock);
  ESP_LOGI("cloud_update", "%s: %s", s, m);
}

bool cloud_update_busy(void) {
  taskENTER_CRITICAL(&lock);
  bool b = busy;
  taskEXIT_CRITICAL(&lock);
  return b;
}

bool cloud_update_allowed(void) {
  taskENTER_CRITICAL(&lock);
  bool b = esp_timer_get_time() < allowed_until;
  taskEXIT_CRITICAL(&lock);
  return b;
}

void cloud_update_arm(void) {
  taskENTER_CRITICAL(&lock);
  allowed_until = esp_timer_get_time() + 120000000;
  taskEXIT_CRITICAL(&lock);
  wifi_request_setup();
  ESP_LOGI("cloud_update",
           "Physical BOOT confirmation: maintenance allowed for 120 seconds");
}

static bool load_auto_setting(void) {
  nvs_handle_t h;
  uint8_t val = 0;   // -wol build: off unless turned on in /update
  if (nvs_open("ota_cfg", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_u8(h, "auto", &val) != ESP_OK)
      val = 0;
    nvs_close(h);
  }
  return val != 0;
}

static esp_err_t save_auto_setting(bool en) {
  nvs_handle_t h;
  esp_err_t err = nvs_open("ota_cfg", NVS_READWRITE, &h);
  if (err != ESP_OK)
    return err;
  err = nvs_set_u8(h, "auto", en ? 1 : 0);
  if (err == ESP_OK)
    err = nvs_commit(h);
  nvs_close(h);
  return err;
}

// Compares DD/MM/YYYY (with optional .rev suffix, e.g. 11/12/2026.2).
// Falls back to string inequality for non-date version strings.
static bool parse_date_ver(const char *s, int *y, int *m, int *d, int *rev) {
  int dd = 0, mm = 0, yy = 0, rr = 0;
  char tail = 0;
  int n = sscanf(s, "%d/%d/%d.%d%c", &dd, &mm, &yy, &rr, &tail);
  if (n == 4 && yy >= 2020 && mm >= 1 && mm <= 12 && dd >= 1 && dd <= 31 && rr >= 0) {
    *y = yy; *m = mm; *d = dd; *rev = rr;
    return true;
  }
  n = sscanf(s, "%d/%d/%d%c", &dd, &mm, &yy, &tail);
  if (n == 3 && yy >= 2020 && mm >= 1 && mm <= 12 && dd >= 1 && dd <= 31) {
    *y = yy; *m = mm; *d = dd; *rev = 0;
    return true;
  }
  return false;
}

static bool version_is_newer(const char *remote, const char *current) {
  if (!remote || !remote[0] || !current)
    return false;
  int ry, rm, rd, rr, cy, cm, cd, cr;
  if (parse_date_ver(remote, &ry, &rm, &rd, &rr) &&
      parse_date_ver(current, &cy, &cm, &cd, &cr)) {
    if (ry != cy) return ry > cy;
    if (rm != cm) return rm > cm;
    if (rd != cd) return rd > cd;
    return rr > cr;
  }
  return strcmp(remote, current) != 0;
}

static bool safe_bin_filename(const char *name) {
  if (!name || !name[0])
    return false;
  size_t len = strlen(name);
  if (len < 5 || len >= 64)
    return false;
  if (strcmp(name + len - 4, ".bin") != 0)
    return false;
  if (strstr(name, ".."))
    return false;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = (unsigned char)name[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_'))
      return false;
  }
  return true;
}

static const char page[] =
    "<!doctype html><html lang=vi><meta charset=utf-8><meta name=viewport "
    "content='width=device-width,initial-scale=1'><title>AirPrint ESP · Cập "
    "nhật OTA</title>"
    "<style>*{box-sizing:border-box}html{color-scheme:dark}body{font:14.5px/"
    "1.6 -apple-system,BlinkMacSystemFont,'Segoe UI Variable','Segoe UI',"
    "Inter,Roboto,sans-serif;margin:0;min-height:100vh;background:radial-"
    "gradient(ellipse 70% 48% at 18% -6%,rgba(56,189,248,.16),transparent "
    "60%),radial-gradient(ellipse 58% 44% at 88% 4%,rgba(129,140,248,.15),"
    "transparent 55%),#070b14;color:#f1f5f9}.bar{padding:14px 16px 4px}"
    ".bar-in{max-width:700px;margin:0 auto;display:flex;align-items:center;"
    "justify-content:space-between;gap:12px;flex-wrap:wrap;padding:10px 14px;"
    "border-radius:16px;background:rgba(15,23,42,.78);border:1px solid "
    "rgba(148,163,184,.18);backdrop-filter:blur(16px)}.brand{font:800 14px/1 "
    "inherit;background:linear-gradient(135deg,#38bdf8,#818cf8);-webkit-"
    "background-clip:text;color:transparent}.nav{display:flex;gap:6px;flex-"
    "wrap:wrap}.nav a{padding:6px 12px;border-radius:9px;background:rgba(30,"
    "41,59,.72);border:1px solid rgba(148,163,184,.16);color:#cbd5e1;text-"
    "decoration:none;font-size:12.5px;font-weight:600}.nav a:hover{border-"
    "color:rgba(56,189,248,.48);color:#fff}.wrap{max-width:700px;margin:0 "
    "auto;padding:22px 16px 36px}.badge{display:inline-block;padding:4px 10px;"
    "border-radius:999px;background:rgba(56,189,248,.14);border:1px solid "
    "rgba(56,189,248,.28);color:#38bdf8;font-size:11px;font-weight:700;letter-"
    "spacing:.06em}h1{font-size:28px;letter-spacing:-.03em;margin:10px 0 12px;"
    "background:linear-gradient(90deg,#fff,#bae6fd);-webkit-background-clip:"
    "text;color:transparent}p{color:#94a3b8;margin:8px 0 12px}.card{"
    "background:rgba(15,23,42,.74);border:1px solid rgba(148,163,184,.16);"
    "border-radius:18px;padding:22px;box-shadow:0 12px 34px -10px rgba(0,0,0,"
    ".55);backdrop-filter:blur(16px)}#version{font-weight:700;color:#f8fafc}"
    "#source{font:12.5px/1.5 ui-monospace,Consolas,monospace;padding:9px 12px;"
    "border-radius:10px;background:rgba(2,6,23,.72);border:1px solid rgba("
    "148,163,184,.14);color:#7dd3fc;overflow-wrap:anywhere}.actions{display:"
    "flex;gap:10px;flex-wrap:wrap;margin:14px 0}button{font:inherit;min-"
    "height:42px;padding:9px 16px;border-radius:11px;border:1px solid rgba("
    "148,163,184,.2);background:rgba(30,41,59,.75);color:#f1f5f9;font-weight:"
    "600;cursor:pointer}button:hover:not(:disabled){border-color:rgba(56,189,"
    "248,.48)}#install{background:linear-gradient(135deg,#06b6d4,#6366f1);"
    "border-color:rgba(56,189,248,.35);color:#fff;box-shadow:0 8px 24px -6px "
    "rgba(6,182,212,.5)}#install:hover:not(:disabled){filter:brightness(1.08)}"
    "button:disabled{opacity:.42;cursor:not-allowed;box-shadow:none}progress{"
    "width:100%;height:10px;border-radius:999px;overflow:hidden;accent-color:"
    "#38bdf8}#status{padding:12px 14px;border-radius:12px;background:rgba(56,"
    "189,248,.12);border:1px solid rgba(56,189,248,.35);color:#bae6fd;font-"
    "weight:600}.auto-opt{display:flex;align-items:center;gap:9px;margin:12px "
    "0;padding:10px 12px;border-radius:11px;background:rgba(2,6,23,.55);"
    "border:1px solid rgba(148,163,184,.16);font-weight:600;color:#e2e8f0;"
    "cursor:pointer}</style>"
    "<div class=bar><div class=bar-in><span class=brand>AIRPRINT ESP</span>"
    "<nav class=nav><a href='/'>← Máy in</a><a href='/setup'>Wi-Fi</a><a "
    "href='/network'>Địa chỉ IP</a><a href='/diagnostics'>Nhật ký</a></nav>"
    "</div></div><div class=wrap><span class=badge>GITHUB OTA · TỰ ĐỘNG CẬP "
    "NHẬT</span><h1>Cập nhật firmware qua Wi-Fi</h1>"
    "<div class=card><p id=version></p><p id=source></p><p id=latest></p>"
    "<p id=notes></p><label class=auto-opt><input type=checkbox id=auto "
    "checked> Tự động kiểm tra và tải bản cập nhật mới từ GitHub khi máy rảnh"
    "</label><div class=actions><button id=check>Kiểm tra bản mới trên "
    "GitHub</button><button id=install disabled>Tải &amp; cài đặt ngay</button>"
    "</div><progress id=progress max=100 value=0></progress><p id=status "
    "role=status></p><p>Firmware được đọc từ <strong>version.json</strong> và "
    "tệp <strong>.bin</strong> đúng mã máy in trên GitHub. ESP32 tự xác thực "
    "model, phiên bản và SHA-256 trước khi ghi sang phân vùng dự phòng; Wi-Fi "
    "và tên máy in được giữ nguyên.</p></div></div>"
    "<script>const $=id=>document.getElementById(id);let sending=false;async "
    "function poll(){try{const r=await "
    "fetch('/api/update',{cache:'no-store'}),s=await "
    "r.json();$('version').textContent='Đang dùng: '+s.current+' · '+"
    "(s.model?s.profile+'/'+s.model:s.profile);$('source').textContent="
    "s.source?'Nguồn Git: '+s.source:'';$('latest').textContent=s.latest?"
    "'Phiên bản trên GitHub: '+s.latest:'';$('notes').textContent=s.notes||'';"
    "$('status').textContent=s.message;$('progress').value=s.progress;"
    "if(typeof s.auto==='boolean'&&!sending)$('auto').checked=s.auto;"
    "$('check').disabled=s.busy||sending;$('install').disabled=s.busy||"
    "sending||!s.available;if(s.state==='rebooting')$('status').textContent="
    "'Đã xác thực SHA-256 và ghi xong. ESP đang khởi động lại; đợi khoảng 25 "
    "giây rồi tải lại trang.'}catch(e){$('status').textContent='Đang chờ ESP "
    "kết nối lại…'}}async function send(action,extra){sending=true;try{const "
    "body=extra?Object.assign({action},extra):{action};const r=await "
    "fetch('/api/update',{method:'POST',headers:{'Content-Type':'application/"
    "json'},body:JSON.stringify(body)}),j=await "
    "r.json();$('status').textContent=j.message;if(!r.ok)alert(j.message)}"
    "catch(e){$('status').textContent=e.message}finally{sending=false;poll()}}$"
    "('check').onclick=()=>send('check');$('install').onclick=()=>{if(confirm('"
    "Tải và cài đặt bản firmware mới từ GitHub rồi khởi động lại ESP?'))"
    "send('install')};$('auto').onchange=()=>send('auto',{enabled:$('auto')."
    "checked});setInterval(poll,1500);poll();</script></html>";

static void reply(airprint_http_t *h, const char *code, const char *text) {
  cJSON *j = cJSON_CreateObject();
  cJSON_AddStringToObject(j, "message", text);
  char *s = cJSON_PrintUnformatted(j);
  if (s)
    airprint_http_send_ex(h, code, "application/json",
                          "Cache-Control: no-store\r\n", s, strlen(s));
  else
    airprint_http_send(h, "500 Internal Server Error", "text/plain", "Memory",
                       6);
  free(s);
  cJSON_Delete(j);
}

static const char *str(cJSON *j, const char *k) {
  cJSON *x = cJSON_GetObjectItemCaseSensitive(j, k);
  return cJSON_IsString(x) ? x->valuestring : NULL;
}

static esp_http_client_handle_t open_https(const char *url) {
  esp_http_client_config_t cfg = {.url = url,
                                  .crt_bundle_attach = esp_crt_bundle_attach,
                                  .timeout_ms = 20000,
                                  .buffer_size = 2048,
                                  .disable_auto_redirect = true};
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c)
    return NULL;
  if (esp_http_client_open(c, 0) != ESP_OK ||
      esp_http_client_fetch_headers(c) < 0 ||
      esp_http_client_get_status_code(c) != 200) {
    esp_http_client_cleanup(c);
    return NULL;
  }
  return c;
}

static bool fetch_version_json(char version[32], char filename[64],
                               uint8_t hash[32], size_t *size) {
  esp_http_client_handle_t c =
      open_https(APP_CLOUD_BASE APP_OTA_PATH "version.json");
  if (!c)
    return false;
  char b[2049];
  size_t n = 0;
  int got;
  while (n < sizeof(b) - 1 &&
         (got = esp_http_client_read(c, b + n, sizeof(b) - 1 - n)) > 0)
    n += got;
  bool complete = esp_http_client_is_complete_data_received(c);
  esp_http_client_cleanup(c);
  if (!complete || n == sizeof(b) - 1)
    return false;
  b[n] = 0;
  cJSON *j = cJSON_ParseWithLength(b, n);
  const char *p = str(j, "profile"), *m = str(j, "model"),
             *v = str(j, "version"), *file = str(j, "file"),
             *sha = str(j, "sha256");
  cJSON *bytes = cJSON_GetObjectItemCaseSensitive(j, "size");
  bool model_ok = !m || !m[0] || !strcmp(m, APP_MODEL);
  bool valid = p && v && v[0] && strlen(v) < 32 && safe_bin_filename(file) &&
               sha && strlen(sha) == 64 && cJSON_IsNumber(bytes) &&
               bytes->valuedouble > 0 && bytes->valuedouble <= 4194304 &&
               !strcmp(p, APP_PROFILE) && model_ok;
  if (valid) {
    for (int i = 0; i < 32; i++) {
      char pair[3] = {sha[i * 2], sha[i * 2 + 1], 0}, *end;
      unsigned long h = strtoul(pair, &end, 16);
      if (*end || strspn(pair, "0123456789abcdefABCDEF") != 2) {
        valid = false;
        break;
      }
      hash[i] = (uint8_t)h;
    }
    if (valid) {
      snprintf(version, 32, "%s", v);
      snprintf(filename, 64, "%s", file);
      *size = (size_t)bytes->valuedouble;
    }
  }
  if (valid) {
    const char *text = str(j, "notes");
    taskENTER_CRITICAL(&lock);
    snprintf(notes, sizeof(notes), "%s", text ? text : "");
    taskEXIT_CRITICAL(&lock);
  }
  cJSON_Delete(j);
  return valid;
}

static void worker(void *arg) {
  int mode = (int)(intptr_t)arg;
  uint8_t expected[32];
  char version[32];
  char filename[64];
  size_t size = 0;
  const char *running_ver = esp_app_get_description()->version;

  status("checking",
         mode == OTA_MODE_AUTO ? "Đang tự động kiểm tra bản mới trên GitHub…"
                               : "Đang kiểm tra version.json trên GitHub…",
         0);
  if (!wifi_connected() ||
      !fetch_version_json(version, filename, expected, &size)) {
    status("error",
           "Không đọc được version.json trên GitHub. Kiểm tra kết nối Internet "
           "hoặc đảm bảo đã đẩy thư mục " APP_OTA_PATH " lên Git.",
           0);
    goto done;
  }
  taskENTER_CRITICAL(&lock);
  snprintf(latest, sizeof(latest), "%s", version);
  taskEXIT_CRITICAL(&lock);

  bool newer = version_is_newer(version, running_ver);
  if (mode == OTA_MODE_CHECK) {
    status("checked",
           newer ? "Đã phát hiện phiên bản mới trên GitHub! Bạn có thể bấm Tải "
                   "& cài đặt ngay."
                 : "Bạn đang dùng phiên bản mới nhất.",
           0);
    goto done;
  }
  if (!newer) {
    status("checked", "Thiết bị đang chạy phiên bản mới nhất trên GitHub.", 0);
    goto done;
  }
  if (usb_printer_job_active() || wifi_setup_pending()) {
    status("checked",
           "Có bản mới trên GitHub nhưng máy đang bận; sẽ thử lại khi rảnh.",
           0);
    goto done;
  }
  const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
  if (!part || size > part->size) {
    status("error", "Bản cập nhật vượt quá dung lượng phân vùng OTA.", 0);
    goto done;
  }

  char bin_url[256];
  snprintf(bin_url, sizeof(bin_url), "%s%s%s", APP_CLOUD_BASE, APP_OTA_PATH,
           filename);
  esp_http_client_handle_t c = open_https(bin_url);
  if (!c) {
    status("error", "Không tải được tệp .bin từ GitHub qua HTTPS.", 0);
    goto done;
  }

  uint8_t *buf = malloc(4096);
  esp_ota_handle_t ota = 0;
  bool ota_open = false, ok = false;
  size_t count = 0;
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  if (!buf || mbedtls_sha256_starts(&sha, 0))
    goto cleanup;

  // Validate ESP app descriptor before erasing the inactive OTA slot.
  size_t first = sizeof(esp_image_header_t) +
                 sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t);
  while (count < first) {
    int got = esp_http_client_read(c, (char *)buf + count, first - count);
    if (got <= 0)
      goto cleanup;
    count += got;
  }
  esp_app_desc_t desc;
  memcpy(&desc,
         buf + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t),
         sizeof(desc));
  const esp_app_desc_t *running = esp_app_get_description();
  if (buf[0] != ESP_IMAGE_HEADER_MAGIC ||
      desc.magic_word != ESP_APP_DESC_MAGIC_WORD ||
      memcmp(desc.project_name, running->project_name,
             sizeof(desc.project_name)) ||
      strncmp(desc.version, version, sizeof(desc.version)))
    goto cleanup;

  if (esp_ota_begin(part, size, &ota) != ESP_OK)
    goto cleanup;
  ota_open = true;
  if (mbedtls_sha256_update(&sha, buf, count) ||
      esp_ota_write(ota, buf, count) != ESP_OK)
    goto cleanup;

  status("downloading", "Đang tải và ghi firmware mới từ GitHub…",
         (int)(count * 100 / size));
  while (count < size) {
    size_t need = size - count;
    if (need > 4096)
      need = 4096;
    int got = esp_http_client_read(c, (char *)buf, need);
    if (got <= 0)
      goto cleanup;
    if (mbedtls_sha256_update(&sha, buf, got) ||
        esp_ota_write(ota, buf, got) != ESP_OK)
      goto cleanup;
    count += got;
    taskENTER_CRITICAL(&lock);
    progress = (int)(count * 100 / size);
    taskEXIT_CRITICAL(&lock);
    vTaskDelay(1);
  }

  uint8_t extra;
  int tail = esp_http_client_read(c, (char *)&extra, 1);
  uint8_t digest[32];
  if (tail != 0 || !esp_http_client_is_complete_data_received(c) ||
      mbedtls_sha256_finish(&sha, digest) || memcmp(digest, expected, 32))
    goto cleanup;
  {
    esp_err_t e = esp_ota_end(ota);
    ota_open = false;
    if (e != ESP_OK || esp_ota_set_boot_partition(part) != ESP_OK)
      goto cleanup;
  }
  ok = true;

cleanup:
  if (ota_open)
    esp_ota_abort(ota);
  mbedtls_sha256_free(&sha);
  free(buf);
  esp_http_client_cleanup(c);
  if (ok) {
    status("rebooting", "Đã xác thực SHA-256 và ghi xong. Đang khởi động lại…",
           100);
    vTaskDelay(pdMS_TO_TICKS(3000));
    esp_restart();
  }
  status("error",
         "Cập nhật thất bại hoặc sai mã máy/SHA-256. Thiết bị tiếp tục dùng "
         "firmware hiện tại.",
         0);

done:
  taskENTER_CRITICAL(&lock);
  busy = false;
  taskEXIT_CRITICAL(&lock);
  vTaskDelete(NULL);
}

static bool launch_worker(int mode) {
  taskENTER_CRITICAL(&lock);
  if (busy) {
    taskEXIT_CRITICAL(&lock);
    return false;
  }
  busy = true;
  taskEXIT_CRITICAL(&lock);
  if (xTaskCreate(worker, "cloud_ota", 8192, (void *)(intptr_t)mode, 3, NULL) !=
      pdPASS) {
    taskENTER_CRITICAL(&lock);
    busy = false;
    taskEXIT_CRITICAL(&lock);
    return false;
  }
  return true;
}

static void auto_ota_task(void *arg) {
  (void)arg;
  // Wait for Wi-Fi connection after boot, then pause so initial services stay responsive.
  while (!wifi_connected())
    vTaskDelay(pdMS_TO_TICKS(2000));
  vTaskDelay(pdMS_TO_TICKS(AUTO_OTA_FIRST_DELAY_S * 1000));

  for (;;) {
    taskENTER_CRITICAL(&lock);
    bool en = auto_enabled;
    taskEXIT_CRITICAL(&lock);
    if (en && wifi_connected() && !usb_printer_job_active() &&
        !wifi_setup_pending() && !cloud_update_busy()) {
      ESP_LOGI("cloud_update", "Auto-OTA: checking %s%sversion.json",
               APP_CLOUD_BASE, APP_OTA_PATH);
      launch_worker(OTA_MODE_AUTO);
    }
    for (int waited = 0; waited < AUTO_OTA_INTERVAL_S; waited += 60)
      vTaskDelay(pdMS_TO_TICKS(60000));
  }
}

void cloud_update_start(void) {
  if (scheduler_started)
    return;
  scheduler_started = true;
  bool en = load_auto_setting();
  taskENTER_CRITICAL(&lock);
  auto_enabled = en;
  taskEXIT_CRITICAL(&lock);
  ESP_LOGI("cloud_update", "Git OTA source: %s%sversion.json (auto=%s)",
           APP_CLOUD_BASE, APP_OTA_PATH, en ? "on" : "off");
  if (!APP_CLOUD_BASE[0]) {   // no update source in this build: never check GitHub
    ESP_LOGI("cloud_update", "no FIRMWARE_UPDATE_BASE_URL: automatic updates disabled");
    return;
  }
  xTaskCreate(auto_ota_task, "ota_auto", 3072, NULL, 2, NULL);
}

bool cloud_update_http(airprint_http_t *h, const char *method,
                       const char *path) {
  if (!strcmp(path, "/update") && !strcmp(method, "GET")) {
    airprint_http_send(h, "200 OK", "text/html; charset=utf-8", page,
                       sizeof(page) - 1);
    return true;
  }
  if (strcmp(path, "/api/update"))
    return false;
  if (!strcmp(method, "GET")) {
    char st[sizeof(state)], msg[sizeof(message)], ver[sizeof(latest)],
        note[sizeof(notes)];
    bool b, au;
    int pct;
    taskENTER_CRITICAL(&lock);
    memcpy(st, state, sizeof(st));
    memcpy(msg, message, sizeof(msg));
    memcpy(ver, latest, sizeof(ver));
    memcpy(note, notes, sizeof(note));
    b = busy;
    au = auto_enabled;
    pct = progress;
    taskEXIT_CRITICAL(&lock);
    const char *cur = esp_app_get_description()->version;
    cJSON *j = cJSON_CreateObject();
    cJSON_AddStringToObject(j, "current", cur);
    cJSON_AddStringToObject(j, "profile", APP_PROFILE);
    cJSON_AddStringToObject(j, "model", APP_MODEL);
    cJSON_AddStringToObject(j, "source", APP_CLOUD_BASE APP_OTA_PATH "version.json");
    cJSON_AddBoolToObject(j, "auto", au);
    cJSON_AddStringToObject(j, "state", st);
    cJSON_AddStringToObject(j, "message", msg);
    cJSON_AddStringToObject(j, "latest", ver);
    cJSON_AddStringToObject(j, "notes", note);
    cJSON_AddBoolToObject(j, "busy", b);
    cJSON_AddNumberToObject(j, "progress", pct);
    cJSON_AddBoolToObject(j, "available",
                          ver[0] && version_is_newer(ver, cur));
    char *s = cJSON_PrintUnformatted(j);
    if (s)
      airprint_http_send_ex(h, "200 OK", "application/json",
                            "Cache-Control: no-store\r\n", s, strlen(s));
    free(s);
    cJSON_Delete(j);
    return true;
  }
  if (strcmp(method, "POST")) {
    reply(h, "405 Method Not Allowed", "Chỉ hỗ trợ GET/POST.");
    return true;
  }
  char b[128];
  int n = airprint_http_read_body(h, b, sizeof(b) - 1);
  if (n <= 0 || (size_t)n >= sizeof(b) - 1) {
    reply(h, "400 Bad Request", "Dữ liệu không hợp lệ.");
    return true;
  }
  b[n] = 0;
  cJSON *j = cJSON_ParseWithLength(b, n);
  const char *action = str(j, "action");
  cJSON *en_item = j ? cJSON_GetObjectItemCaseSensitive(j, "enabled") : NULL;
  bool has_en = cJSON_IsBool(en_item);
  bool en_val = has_en && cJSON_IsTrue(en_item);
  bool check = action && !strcmp(action, "check"),
       install = action && !strcmp(action, "install"),
       set_auto = action && !strcmp(action, "auto");
  cJSON_Delete(j);

  if (set_auto) {
    if (!has_en) {
      reply(h, "400 Bad Request", "Thiếu trạng thái enabled.");
      return true;
    }
    if (save_auto_setting(en_val) != ESP_OK) {
      reply(h, "500 Internal Server Error", "Không lưu được cài đặt tự động OTA.");
      return true;
    }
    taskENTER_CRITICAL(&lock);
    auto_enabled = en_val;
    taskEXIT_CRITICAL(&lock);
    reply(h, "200 OK",
          en_val ? "Đã bật tự động kiểm tra và cập nhật OTA từ GitHub."
                 : "Đã tắt tự động cập nhật OTA (chỉ cập nhật khi bấm tay).");
    return true;
  }
  if (!check && !install) {
    reply(h, "400 Bad Request", "Chọn check, install hoặc auto.");
    return true;
  }
  if (usb_printer_job_active() || wifi_setup_pending() || !wifi_connected()) {
    reply(h, "409 Conflict", "Cần Wi-Fi có Internet và máy in đang rảnh.");
    return true;
  }
  if (!launch_worker(install ? OTA_MODE_INSTALL : OTA_MODE_CHECK)) {
    reply(h, "409 Conflict", "Đang xử lý một yêu cầu cập nhật hoặc thiếu RAM.");
    return true;
  }
  reply(h, "202 Accepted",
        install ? "Đang kiểm tra version.json và tải firmware từ GitHub…"
                : "Đang kiểm tra version.json trên GitHub…");
  return true;
}
