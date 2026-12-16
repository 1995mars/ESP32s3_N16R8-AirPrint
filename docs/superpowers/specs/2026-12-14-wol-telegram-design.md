# Wake-on-LAN qua Telegram cho ESP32-S3 AirPrint — thiết kế

Ngày: 2026-12-14 · Nền: fork `marion001/ESP32s3_N16R8-AirPrint` (profile `canon`, máy in Canon LBP2900)

## Mục đích
Người dùng ở ngoài nhà muốn bật máy tính ở nhà từ xa. ESP32-S3 (đang làm máy chủ in AirPrint, luôn bật, nằm trong LAN) sẽ gửi gói Wake-on-LAN khi nhận lệnh qua bot Telegram.

## Mục tiêu
- Nhắn `/bat` cho bot Telegram → ESP32 gửi magic packet → ping máy tính → trả lời "đã lên mạng" / "chưa thấy máy sau 2 phút".
- `/trangthai` → báo máy tính đang bật hay tắt (ping), IP ESP32, trạng thái máy in.
- Trong LAN: nút "Bật máy tính" trên Web UI, và nút cứng GPIO5.
- Cấu hình hoàn toàn trên Web UI, lưu NVS (không cần build lại khi đổi MAC/token).

## Không làm (non-goals)
- Mở cổng router / truy cập Web UI từ Internet.
- Tắt / khởi động lại máy tính từ xa (có thể làm sau).
- Nhiều máy tính (chỉ 1 máy).

## Anti-goals (coi là thất bại dù "chạy được")
- In ấn LBP2900 chạy kém đi hoặc bị lỗi do bot.
- Lộ bot token (qua API, log, Web UI).
- Người lạ nhắn bot mà bật được máy.
- Board tự OTA về bản gốc và mất tính năng.

## Ràng buộc
- Nhà mạng VN thường CGNAT → chỉ dùng kết nối ra ngoài (ESP32 tự long-poll Telegram), không cần IP công khai.
- RAM: TLS dùng PSRAM (`MBEDTLS_EXTERNAL_MEM_ALLOC=y` đã bật), cert bundle đã có sẵn.
- Máy tính phải cắm dây LAN, bật WoL trong BIOS + card mạng, tắt Fast Startup (hướng dẫn trong README).

## Các cách đã cân nhắc
1. **Bot Telegram chạy trên ESP32 (đã chọn)** — không cần mở cổng, chạy qua CGNAT, có phản hồi về điện thoại.
2. Port forward vào Web UI — hỏng với CGNAT, lộ trang quản trị (OTA, reboot) ra Internet.
3. MQTT cloud — cần app + tài khoản broker, không hơn Telegram.

## Thiết kế
**Mã mới (ESP-only, `src/`):**
- `wol.c/.h`: dựng magic packet (6×0xFF + 16×MAC), gửi UDP cổng 9 tới broadcast của subnet hiện tại và 255.255.255.255, lặp 3 lần; `wol_ping(ip, timeout)` dùng `esp_ping`. Phần dựng gói / parse MAC tách thành hàm thuần để test trên host.
- `telegram_bot.c/.h`: task ưu tiên thấp, `getUpdates` long-poll 50 s qua HTTPS (`esp_http_client` + `esp_crt_bundle_attach`), parse bằng cJSON. Lần poll đầu sau khi khởi động bỏ qua tin cũ (không chạy lại `/bat` cũ). Lỗi mạng → chờ lùi dần (5 s → 5 phút).
- `wol_settings.c`: NVS namespace `wol`: `mac`, `pc_ip` (để ping, tuỳ chọn), `token`, `chat_id`, `bot_on`. HTTP `/api/wol`:
  - GET: cấu hình **không có token** (chỉ `token_set: true/false`), chat đang chờ ghép đôi, trạng thái bot, PC on/off.
  - POST `{action:"save", ...}` / `{action:"wake"}` / `{action:"pair"}` / `{action:"test"}` (gửi tin thử).
- Gắn handler vào chuỗi `http_handler`/`web_http` trong `airprint_esp.c`; khởi động bot sau khi WiFi có IP; GPIO5 → `wol_send()` trong `on_user_button()` (`main.c`).

**Ghép đôi an toàn:** bot chỉ thực thi lệnh từ `chat_id` đã lưu. Khi chưa có, ai nhắn `/start` thì chat ID đó hiện ở Web UI dạng "đang chờ"; người dùng (đang ở trong LAN) bấm "Xác nhận" mới lưu. Tin từ chat khác: bỏ qua, không trả lời.

**Web UI (Svelte):** thêm tab "Bật PC" trong `SystemView`: ô MAC, IP máy tính, token (ô password, để trống = giữ nguyên), bật/tắt bot, khu ghép đôi, nút "Bật máy tính ngay", "Gửi tin thử", hiển thị PC đang bật/tắt. Song ngữ VI/EN theo `i18n` sẵn có.

**OTA tự động:** bản build này mặc định **tắt** auto-OTA và để trống `FIRMWARE_UPDATE_BASE_URL`, version có hậu tố `-wol`, để không bị ghi đè bằng bản gốc.

## Kiểm thử
- Host test (`host/`): dựng magic packet, parse MAC (các dạng `AA:BB..`, `aa-bb..`), parse JSON getUpdates (lọc chat_id, lệnh).
- Build `pio run -e canon` thành công; host test sẵn có của repo vẫn qua.
- Trên board (chỉ khi người dùng đồng ý nạp qua COM4): gửi `/bat`, `/trangthai`, in thử 1 trang để chắc in không bị ảnh hưởng.

## Quyết định thêm của người dùng (2026-12-14)
- Đồng ý các lựa chọn: 1 máy tính, lệnh `/bat` `/trangthai`, ping chờ 2 phút, không tắt máy từ xa.
- Chấp nhận xoá firmware `vietphuong_canon` hiện tại; WiFi nhập lại qua trang cài đặt.
- Cài PlatformIO để build. Nạp qua COM4 (hoặc cổng COM tìm thấy).
- IP tĩnh mặc định của bản build: **192.168.1.8**, mask 255.255.255.0, gateway 192.168.1.1, DNS 192.168.1.1.

## Để builder tự quyết
Tên lệnh phụ, câu chữ tin nhắn, bố cục tab, thời gian chờ ping (mặc định 120 s), backoff cụ thể.
