# Telegram Menu Buttons Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Nâng cấp menu nút bấm của bot Telegram (menu chính, 2 cột, Bật tất cả, Làm mới tại chỗ, menu ☰).

**Architecture:** Logic parse lệnh/callback đặt ở `components/wol_core` (host-test được); dựng inline keyboard + gọi Bot API (editMessageText, setMyCommands) ở `src/telegram_bot.c`.

**Tech Stack:** ESP-IDF, cJSON, esp_http_client, Telegram Bot API.

**Spec:** docs/superpowers/specs/2026-12-17-telegram-menu-design.md

## Global Constraints
- callback_data ≤ 64 byte.
- Chỉ chat đã ghép đôi (c->chat_id) mới được điều khiển — giữ kiểm tra hiện có.
- Không đổi WoL core, web UI.

## Review Focus
- callback_data lạ / rỗng / NULL → tg_parse_action trả TG_ACT_NONE, bot không crash (test ở Task 1).
- "Bật tất cả" khi không có máy nào đang tắt → không gửi gói thừa, báo gọn (Task 2, kiểm tra trên máy).
- 🔄 Làm mới khi danh sách rỗng hoặc máy bị xoá giữa chừng → editMessageText vẫn ra nội dung hợp lệ (Task 2).

---

### Task 1: Parse lệnh /menu và callback actions (wol_core)

**Files:**
- Modify: `components/wol_core/include/wol_core.h`
- Modify: `components/wol_core/wol_core.c`
- Test: `host/wol_host.c`

**Interfaces:**
- Produces: `tg_cmd_t` thêm `TG_CMD_MENU`; `typedef enum { TG_ACT_NONE, TG_ACT_WAKE, TG_ACT_WAKE_ALL, TG_ACT_REFRESH, TG_ACT_LIST, TG_ACT_STATUS } tg_act_t;` và `tg_act_t tg_parse_action(const char *data, uint8_t mac[6]);` (mac chỉ điền khi TG_ACT_WAKE). Giữ `tg_format_wake_data`, `tg_parse_wake_data`.

- [ ] **Step 1: Thêm test (host/wol_host.c)** — asserts:
  - `tg_parse_command("/menu") == TG_CMD_MENU`, `"/Menu@Bot" == TG_CMD_MENU`.
  - `tg_parse_action("wall", m) == TG_ACT_WAKE_ALL`, `"r" == TG_ACT_REFRESH`, `"m:list" == TG_ACT_LIST`, `"m:status" == TG_ACT_STATUS`.
  - `tg_parse_action(d, m) == TG_ACT_WAKE` với d từ tg_format_wake_data, và `!memcmp(m,M,6)`.
  - `tg_parse_action("", m)==TG_ACT_NONE`, `tg_parse_action(NULL,m)==TG_ACT_NONE`, `tg_parse_action("w:zz", m)==TG_ACT_NONE`.
- [ ] **Step 2:** Build host test, xác nhận FAIL (chưa có TG_CMD_MENU/tg_parse_action). Run: `make -C host all`
- [ ] **Step 3:** Thêm TG_CMD_MENU vào enum + nhánh `"menu"` trong tg_parse_command; thêm tg_act_t + tg_parse_action trong wol_core.c (token như Interfaces).
- [ ] **Step 4:** Run `make -C host all && host/bjl_host selftest` (hoặc wol host test target) — PASS.
- [ ] **Step 5:** Commit.

### Task 2: Menu nút bấm (telegram_bot.c)

**Files:**
- Modify: `src/telegram_bot.c`

**Interfaces:**
- Consumes: TG_CMD_MENU, tg_parse_action/tg_act_t (Task 1).

- [ ] **Step 1:** Thêm `build_pc_keyboard(n, rows)` xếp 2 nút/hàng; thêm hàng cuối `[⚡ Bật tất cả][🔄 Làm mới]` (chỉ có "Bật tất cả" khi ≥1 máy tắt).
- [ ] **Step 2:** Thêm `do_menu(c)` gửi "🏠 Điều khiển ESP32" với inline keyboard: [💻 Danh sách][📊 Trạng thái] / [⚡ Bật tất cả] / [🔄 Làm mới]. Nối TG_CMD_MENU (và TG_CMD_START) → do_menu; /start khi đã ghép đôi cũng mở menu.
- [ ] **Step 3:** handle_callback dùng tg_parse_action: WAKE→do_wake; WAKE_ALL→wake mọi máy đang tắt; LIST→do_list; STATUS→do_status; REFRESH→`edit_list(c, chat_id, message_id)` dùng editMessageText.
- [ ] **Step 4:** Thêm `register_commands(token)` gọi setMyCommands 1 lần sau khi synced (menu /menu /list /bat /trangthai /help mô tả tiếng Việt). Cập nhật HELP text.
- [ ] **Step 5:** Build firmware: `pio run -e esp32s3` — PASS.
- [ ] **Step 6:** Commit.
