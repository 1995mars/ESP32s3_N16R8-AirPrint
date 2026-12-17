# Menu nút bấm Telegram đẹp hơn — Design (small change)

Date: 2026-12-17
Status: approved by user (mockup duyệt trong hội thoại)

## Intent / why
Bot Telegram hiện chỉ có nút "⚡ Bật <tên>" (mỗi nút 1 hàng) khi gõ /list. Người dùng muốn menu bấm gọn, đẹp hơn: menu chính bằng nút, nút "Bật tất cả", nút "🔄 Làm mới" (sửa tin tại chỗ), xếp 2 cột, và menu lệnh ☰ của Telegram.

## Goals
- Menu chính (/start, /menu): nút Danh sách, Trạng thái, Bật tất cả, Làm mới.
- /list: trạng thái + nút bật mỗi máy đang tắt, xếp 2 cột; thêm "⚡ Bật tất cả" và "🔄 Làm mới".
- Nút 🔄 Làm mới: dùng editMessageText sửa lại chính tin nhắn đó (không gửi tin mới).
- Đăng ký setMyCommands: /menu /list /bat /trangthai /help có mô tả tiếng Việt.

## Non-goals
- Không đụng tới WoL core logic, web UI, auto-unlock/IR (các project khác).
- Không đổi cơ chế ghép đôi chat.

## Constraints
- callback_data Telegram tối đa 64 byte.
- Chỉ chat đã ghép đôi mới được điều khiển (giữ nguyên kiểm tra hiện có).
- Phần parsing phải host-test được (đặt ở wol_core); phần HTTP/keyboard ở telegram_bot.c.

## Approaches considered
1. Nhồi hết logic mới vào telegram_bot.c. — Nhanh nhưng không test được, trùng pattern cũ đã tách parsing ra wol_core. Loại.
2. (Chọn) Tách: thêm enum lệnh /menu và một bộ parse callback-data (tg_parse_action) vào wol_core (có host test); telegram_bot.c chỉ dựng keyboard + gọi editMessageText/setMyCommands.

## How (decided)
- wol_core: thêm TG_CMD_MENU; thêm tg_act_t { NONE, WAKE, WAKE_ALL, REFRESH, LIST, STATUS } và tg_parse_action(data, mac). Token: "w:MAC"(WAKE), "wall"(WAKE_ALL), "r"(REFRESH), "m:list"(LIST), "m:status"(STATUS). Giữ tg_format_wake_data.
- telegram_bot.c: hàm dựng inline_keyboard 2 cột cho danh sách; menu chính; handle_callback gọi tg_parse_action; refresh = editMessageText; setMyCommands gọi 1 lần khi kết nối.

## Left to builder
- Văn phong emoji/nhãn nút theo mockup đã duyệt.
