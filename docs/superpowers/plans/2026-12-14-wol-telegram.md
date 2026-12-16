# Wake-on-LAN qua Telegram — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Thêm vào firmware AirPrint (profile `canon`, LBP2900) khả năng bật máy tính ở nhà bằng Wake-on-LAN, ra lệnh qua bot Telegram từ bất kỳ đâu, cùng nút trên Web UI và GPIO5; build có IP tĩnh 192.168.1.8 và không tự OTA về bản gốc.

**Architecture:** Phần thuần C (parse MAC, dựng magic packet, tách lệnh Telegram) nằm trong component portable `components/wol_core` để test trên host. Phần ESP (`src/wol.c` gửi UDP + ping, `src/wol_settings.c` NVS + `/api/wol`, `src/telegram_bot.c` long-poll HTTPS) gắn vào chuỗi `http_handler` có sẵn trong `src/airprint_esp.c` và `on_user_button()` trong `src/main.c`. Web UI thêm tab `wol` trong `SystemView.svelte`.

**Tech Stack:** ESP-IDF 5.x qua PlatformIO (`espressif32@6.12.0`, env `canon`), lwIP sockets, `esp_ping`, `esp_http_client` + `esp_crt_bundle`, cJSON, NVS; Svelte 5 + TS; host test bằng `python -m ziglang cc` (máy không có gcc).

**Spec:** `docs/superpowers/specs/2026-12-14-wol-telegram-design.md`

## Global Constraints
- Repo: `C:\Users\ADMIN\Desktop\tmp\ESP32s3_N16R8-AirPrint`, build env `canon` (`pio run -e canon`).
- **Không commit / push** trừ khi người dùng yêu cầu (quy tắc phiên). Bỏ các bước commit của template.
- **Không bao giờ in / log / trả về bot token** (API chỉ trả `token_set`). Không đọc giá trị bí mật trong `.env` (`WIFI_PASSWORD`).
- Không làm chậm hay làm lỗi in CAPT: task bot ưu tiên thấp (≤ 3), pin core 0, không chạy getUpdates khi `usb_printer_job_active()` (chờ 2 s rồi thử lại).
- Magic packet: 6×`0xFF` + 16×MAC = **102 byte**, UDP cổng **9**, gửi tới broadcast subnet hiện tại và `255.255.255.255`, **3 lần** cách 100 ms.
- Ping sau `/bat`: tối đa **120 s**, 1 lần/2 s; báo ngay khi có phản hồi.
- Lệnh bot: `/bat`, `/trangthai`, `/start`, `/help` (tin tiếng Việt). Chỉ thực thi từ `chat_id` đã lưu; chat khác: bỏ qua im lặng (riêng `/start` khi chưa ghép đôi → ghi "pending").
- getUpdates long-poll `timeout=50`; lần đầu sau boot gọi `offset=-1` để bỏ tin cũ; lỗi mạng backoff 5 s → ×2 → tối đa 300 s.
- NVS namespace `wol`: `mac` (str "AA:BB:CC:DD:EE:FF"), `pc_ip` (str, có thể rỗng), `token` (str), `chat_id` (i64, 0 = chưa ghép), `bot_on` (u8).
- IP tĩnh mặc định khi NVS `print_net` chưa có: **192.168.1.8 / 255.255.255.0 / gw 192.168.1.1 / dns 192.168.1.1** (key `.env`: `STATIC_IP`, `STATIC_MASK`, `STATIC_GW`, `STATIC_DNS`).
- Auto-OTA mặc định **tắt**, `FIRMWARE_UPDATE_BASE_URL` để trống trong bản build; version có hậu tố `-wol`.
- Nạp qua COM4 (hoặc cổng COM duy nhất tìm thấy) — người dùng đã đồng ý.

## Review Focus
- MAC người dùng gõ có khoảng trắng / chữ thường / dấu `-` / thiếu số → phải chấp nhận các dạng hợp lệ, từ chối rõ ràng dạng sai (test trong Task 2).
- Lệnh có hậu tố tên bot (`/bat@MyBot`) hoặc chữ hoa (`/BAT`) trong nhóm → vẫn nhận (test Task 2).
- Board khởi động lại khi còn `/bat` cũ trong hàng đợi Telegram → không được bật máy lại (Task 4, kiểm tra `offset=-1` bằng log trên board).
- Mất Internet / Telegram chặn tạm thời → bot không treo, không chiếm RAM tăng dần, in vẫn chạy (Task 4: kiểm tra heap trong `/info` trước/sau 10 phút rút WAN).
- `pc_ip` để trống → `/bat` vẫn gửi gói, trả lời "đã gửi, không kiểm tra được vì chưa nhập IP" thay vì báo lỗi (Task 4).

---

### Task 1: Môi trường build + baseline

**Files:** không sửa mã. Tạo `.env` (từ `.env.example`, do build tự tạo).

- [ ] **Step 1:** Cài PlatformIO bằng Python 3.12 riêng (Python 3.15 trên máy có lỗi thư viện native): `uv tool install platformio --python 3.12` (nếu chưa có `uv`: `pip install uv` trước). Kiểm tra: `pio --version` in ra `PlatformIO Core, version 6.x`.
- [ ] **Step 2:** Cài `ziglang` cho host test: `uv tool run --from ziglang python-zig cc --version` hoặc `py -3.12 -m pip install ziglang` → `python -m ziglang cc --version` in ra clang version.
- [ ] **Step 3:** `pio run -e canon` trên mã gốc. Expected: `SUCCESS`, tạo `.pio/build/canon/firmware.bin`. Ghi lại kích thước app (để so sánh sau).

### Task 2: `wol_core` portable + host test

**Files:**
- Create: `components/wol_core/CMakeLists.txt`, `components/wol_core/wol_core.c`, `components/wol_core/include/wol_core.h`
- Test: `host/wol_host.c` (+ target `wol_host` trong `host/Makefile`, thêm vào `all`)

**Interfaces — Produces:**
- `bool wol_parse_mac(const char *s, uint8_t mac[6]);` — nhận `AA:BB:CC:DD:EE:FF`, `aa-bb-cc-dd-ee-ff`, `AABBCCDDEEFF`, bỏ khoảng trắng đầu/cuối; sai → false.
- `void wol_format_mac(const uint8_t mac[6], char out[18]);` — chữ hoa, dấu `:`.
- `size_t wol_build_packet(const uint8_t mac[6], uint8_t out[102]);` — trả 102.
- `typedef enum { TG_CMD_NONE, TG_CMD_START, TG_CMD_HELP, TG_CMD_WAKE, TG_CMD_STATUS } tg_cmd_t;`
- `tg_cmd_t tg_parse_command(const char *text);` — token đầu, bỏ `@botname`, không phân biệt hoa thường; `/bat`→WAKE, `/trangthai`→STATUS.

- [ ] **Step 1: Viết test** `host/wol_host.c` với `assert`:
  - `wol_parse_mac("aa-bb-cc-dd-ee-ff")` → `{0xAA,0xBB,0xCC,0xDD,0xEE,0xFF}`; `" AA:BB:CC:DD:EE:FF "` → true; `"AABBCCDDEEFF"` → true; `"AA:BB:CC:DD:EE"`, `"GG:BB:CC:DD:EE:FF"`, `""`, `NULL`, `"AA:BB:CC:DD:EE:FF:00"` → false.
  - `wol_format_mac` của mảng trên → `"AA:BB:CC:DD:EE:FF"`.
  - `wol_build_packet` → trả 102; `out[0..5]==0xFF`; `out[6+16*k+i]==mac[i]` với k<16.
  - `tg_parse_command`: `"/bat"`, `"/BAT"`, `"/bat@MyHomeBot"`, `"/bat ngay"` → WAKE; `"/trangthai"` → STATUS; `"/start"` → START; `"/help"` → HELP; `"bat"`, `"/batx"`, `""`, `NULL` → NONE.
  - In `wol_host: all tests passed` khi xong.
- [ ] **Step 2:** `python -m ziglang cc -std=c11 -Wall -Wextra -Icomponents/wol_core/include host/wol_host.c components/wol_core/wol_core.c -o host/wol_host.exe` → lỗi link (chưa có hàm).
- [ ] **Step 3:** Viết `wol_core.c` (không phụ thuộc ESP). `CMakeLists.txt`: `idf_component_register(SRCS "wol_core.c" INCLUDE_DIRS "include")`.
- [ ] **Step 4:** Biên dịch lại và chạy `host/wol_host.exe` → `wol_host: all tests passed`, exit 0.

### Task 3: Gửi WoL, ping, cấu hình NVS, `/api/wol`, GPIO5

**Files:**
- Create: `src/wol.c`, `src/wol.h`, `src/wol_settings.c`, `src/wol_settings.h`
- Modify: `src/CMakeLists.txt` (SRCS thêm 3 file — `telegram_bot.c` ở Task 4; REQUIRES thêm `wol_core`, `lwip`), `src/airprint_esp.c:433-437` (`web_http` thêm `|| wol_settings_http(h, method, path)`), `src/main.c:144-147` (`on_user_button` gọi `wol_send_configured()`).

**Interfaces — Consumes:** Task 2. **Produces:**
- `typedef struct { char mac[18]; char pc_ip[16]; char token[64]; int64_t chat_id; int64_t pending_chat; bool bot_on; } wol_config_t;`
- `void wol_settings_load(wol_config_t *c);` / `esp_err_t wol_settings_save(const wol_config_t *c);` (`pending_chat` chỉ trong RAM).
- `void wol_settings_set_pending_chat(int64_t id);`
- `esp_err_t wol_send(const uint8_t mac[6]);` — socket UDP `SO_BROADCAST`, broadcast = `ip | ~mask` từ `esp_netif_get_ip_info` của STA + `255.255.255.255`, 3 lần.
- `esp_err_t wol_send_configured(void);` — đọc NVS, `ESP_ERR_INVALID_STATE` nếu chưa có MAC.
- `bool wol_ping(const char *ip, int timeout_ms);` — `esp_ping` 1 gói, đồng bộ (semaphore trong callback).
- `bool wol_pc_online(void);` — ping `pc_ip` 1 s; false nếu rỗng.
- `bool wol_settings_http(airprint_http_t *h, const char *method, const char *path);` — xử lý `/api/wol`:
  - GET → `{"mac","pc_ip","token_set":bool,"chat_id":"<số>"|"","pending_chat":"<số>"|"","bot_on":bool,"bot_state":"off|connecting|ok|error","bot_error":"...","pc_online":bool|null}`. `chat_id` trả dạng chuỗi (int64).
  - POST JSON `{"action":"save","mac","pc_ip","token"?,"bot_on"}` — `token` vắng/rỗng = giữ nguyên; MAC sai → 400 `{"error":"MAC không hợp lệ"}`; IP sai → 400.
  - `{"action":"wake"}` → 200 `{"ok":true}` hoặc 409 `{"error":"Chưa nhập MAC"}`.
  - `{"action":"pair"}` → lưu `pending_chat` thành `chat_id`; 409 nếu không có pending.
  - `{"action":"unpair"}` → `chat_id=0`.
  - `{"action":"test"}` → `telegram_bot_send_text(chat_id, "✅ Tin thử từ ESP32")` (Task 4; ở Task 3 trả 501).
  Dùng cùng kiểu đọc body / trả JSON như `network_settings_http` (`src/network_settings.c:114-140`).

- [ ] **Step 1:** Viết các file trên. `bot_state`/`bot_error` lấy từ getter của Task 4 — ở Task 3 trả `"off"`.
- [ ] **Step 2:** `pio run -e canon` → SUCCESS, không warning mới trong file mới.
- [ ] **Step 3 (trên board, gộp với Task 7):** `curl -X POST http://192.168.1.8/api/wol -d '{"action":"save","mac":"zz"}'` → 400; GET không có trường `token`.

### Task 4: Bot Telegram

**Files:**
- Create: `src/telegram_bot.c`, `src/telegram_bot.h`
- Modify: `src/CMakeLists.txt` (SRCS), chỗ khởi động sau khi có IP trong `src/airprint_esp.c` (cùng nơi khởi mDNS) gọi `telegram_bot_start()`; `wol_settings.c` nối action `test` và `bot_state`.

**Interfaces — Consumes:** Task 2 (`tg_parse_command`), Task 3 (`wol_settings_*`, `wol_send`, `wol_ping`, `wol_pc_online`). **Produces:**
- `void telegram_bot_start(void);` — tạo task `tg_bot` (stack 8192, prio 3, core 0) một lần.
- `void telegram_bot_reload(void);` — gọi sau `save`; task đọc lại cấu hình ở vòng sau.
- `esp_err_t telegram_bot_send_text(int64_t chat_id, const char *text);`
- `const char *telegram_bot_state(void);` / `const char *telegram_bot_error(void);`

Hành vi:
- URL `https://api.telegram.org/bot<token>/getUpdates?timeout=50&offset=<n>&allowed_updates=["message"]`, `esp_http_client` timeout 60 s, `crt_bundle_attach`; **URL chứa token không được log** (đặt log level `HTTP_CLIENT` ≤ WARN, và lỗi chỉ ghi status/err code).
- Body đọc vào buffer PSRAM tối đa 16 KB; parse cJSON `result[].update_id`, `.message.chat.id`, `.message.text`; `offset = update_id+1`.
- `/start`: chat đã ghép → trả lời giới thiệu lệnh; chưa ghép → `wol_settings_set_pending_chat(id)`, trả lời "Mở http://<ip-esp>/#/wol trong mạng nhà và bấm Xác nhận để ghép đôi. Chat ID: <id>".
- `/bat` (chat đã ghép): `wol_send` → trả "⏳ Đã gửi lệnh bật máy (MAC …), đang chờ máy lên mạng…"; nếu `pc_ip` rỗng → "✅ Đã gửi lệnh bật. Chưa nhập IP máy tính nên không kiểm tra được." ; ngược lại ping 2 s/lần ≤ 120 s → "✅ Máy tính đã lên mạng sau N giây" hoặc "❌ Sau 2 phút chưa thấy máy tính trả lời ping…" (kèm gợi ý BIOS/Fast Startup/firewall ICMP). Ping chạy trong cùng task (bot chậm phản hồi lệnh khác trong lúc chờ là chấp nhận được).
- `/trangthai`: "💻 Máy tính: đang bật / đang tắt / chưa nhập IP\n🖨️ Máy in: đã kết nối / chưa\n📶 ESP32: <ip>, RSSI <x> dBm, chạy <uptime>".
- `sendMessage` = POST JSON `{"chat_id":<id>,"text":"..."}`.

- [ ] **Step 1:** Viết mã. **Step 2:** `pio run -e canon` → SUCCESS. **Step 3:** kiểm tra trên board ở Task 7.

### Task 5: Tab Web UI "Bật PC"

**Files:**
- Modify: `web/src/views/SystemView.svelte` (`SystemTab` thêm `'wol'`, khối giao diện + state + `fetch('/api/wol')`), `web/src/App.svelte:23-47` (ROUTES + `isSystemTab` + tiêu đề), `web/src/components/Sidebar.svelte:51-53` (mục `{ id: 'wol', label: t('tabWol') }`), `web/src/lib/i18n.svelte.ts` (khóa VI/EN mới, tiền tố `wol`).

Giao diện (theo style thẻ sẵn có của tab `network`): trạng thái "Máy tính: đang bật/tắt" + trạng thái bot; ô MAC, ô IP máy tính, ô token `type=password` placeholder "Đã lưu — để trống để giữ" khi `token_set`; công tắc bật bot; nút **Lưu**, **Bật máy tính ngay**, **Gửi tin thử**; khối ghép đôi: "Chat đang chờ: <id> [Xác nhận]" / "Đã ghép: <id> [Huỷ ghép]"; hướng dẫn ngắn 3 bước tạo bot với @BotFather. Lỗi 400/409 hiển thị bằng `toast`. Poll GET mỗi 5 s khi tab mở (dùng `timer` sẵn có).

- [ ] **Step 1:** Sửa mã. **Step 2:** `cd web && npm ci && npm run build` → không lỗi TS/Svelte. **Step 3:** `pio run -e canon` (gen_web.py đóng gói) → SUCCESS.

### Task 6: IP tĩnh mặc định, tắt auto-OTA, version `-wol`

**Files:**
- Modify: `.env.example` (thêm `STATIC_IP=`, `STATIC_MASK=`, `STATIC_GW=`, `STATIC_DNS=` rỗng + chú thích), `.env` (đặt 4 key theo Global Constraints, `FIRMWARE_UPDATE_BASE_URL=` rỗng), `src/network_settings.c:20-26` (`network_settings_load`: khi `nvs_get_blob` trả `ESP_ERR_NVS_NOT_FOUND`/namespace chưa có **và** `STATIC_IP` không rỗng → `network_config_parse(c, STATIC_IP, STATIC_MASK, STATIC_GW, STATIC_DNS)`; blob đã lưu — kể cả DHCP — luôn thắng), `src/cloud_update.c:73-82` (mặc định `val = 0`; nếu `APP_CLOUD_BASE` rỗng thì `auto_ota_task` không chạy và trang `/update` báo "Đã tắt cập nhật từ GitHub trong bản build này"), `CMakeLists.txt` (`PROJECT_VER` thêm hậu tố `-wol`).

- [ ] **Step 1:** Sửa mã. Kiểm tra `src/local_config.h` sinh ra có `#define STATIC_IP "192.168.1.8"` (chỉ đọc key không bí mật).
- [ ] **Step 2:** `pio run -e canon` → SUCCESS; `strings .pio/build/canon/firmware.bin | grep -c "\-wol"` ≥ 1.

### Task 7: Nạp và kiểm tra trên board

- [ ] **Step 1:** Tìm cổng: `[System.IO.Ports.SerialPort]::GetPortNames()` → COM4 (hoặc cổng duy nhất có CH343 `1A86:55D3`).
- [ ] **Step 2:** `pio run -e canon -t erase --upload-port COM4` rồi `pio run -e canon -t upload --upload-port COM4` (xoá sạch NVS cũ của firmware `vietphuong_canon`). Expected: `Hash of data verified`.
- [ ] **Step 3:** Mở serial 115200 → thấy boot, version `…-wol`; nếu WiFi chưa có: người dùng cấu hình qua portal/Improv; sau đó log `sta ip: 192.168.1.8`.
- [ ] **Step 4:** `GET http://192.168.1.8/api/wol` → JSON không có `token`; trang `http://192.168.1.8/#/wol` hiển thị.
- [ ] **Step 5:** `GET /update` (hoặc `/api/update`) → auto tắt.
- [ ] **Step 6 (cần người dùng):** nhập MAC/IP máy tính + token bot → `/start` → Xác nhận → `/trangthai` (máy đang bật → "đang bật") → tắt máy → `/bat` → nhận "✅ đã lên mạng".
- [ ] **Step 7:** In thử 1 trang LBP2900 qua AirPrint/Web UI để chắc chắn in không bị ảnh hưởng.
