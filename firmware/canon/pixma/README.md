# AirPrint ESP (ESP32-S3 N16R8)

**Ngôn ngữ / Language:** **Tiếng Việt** | [English](README.en.md)

Biến máy in USB truyền thống (trọng tâm **Canon LBP2900** cùng nhiều dòng máy in USB khác) thành máy in không dây hỗ trợ **AirPrint / IPP**, **giao diện Web Obsidian Cyber Glass hiện đại**, **13 khổ giấy**, **đặt tên máy in tùy chỉnh lưu NVS** và **tự động cập nhật OTA từ GitHub** — chạy hoàn toàn độc lập trên board **ESP32-S3 N16R8**.

- **Phát triển & tùy biến:** [Vũ Tuyển](https://www.facebook.com/TWFyaW9uMDAx)
- **Mã nguồn & bản phát hành:** https://github.com/marion001/ESP32s3_N16R8-AirPrint
- **⚡ Nạp trực tiếp trên trình duyệt (1-Click Web Flasher, không cần cài phần mềm):** https://marion001.github.io/ESP32s3_N16R8-AirPrint/
- **Phiên bản chạy trên Linux / Armbian / Raspberry Pi / Docker (đa máy in, hàng nghìn driver CUPS, hỗ trợ cầu USB OTG):** https://github.com/marion001/AirPrint-Linux-Server
- **Quy ước phiên bản:** Theo ngày phát hành (`DD/MM/YYYY`, kèm hậu tố `.rev` khi phát hành nhiều bản trong ngày). Phiên bản hiện tại là **`15/12/2026`**.

```text
  iOS / macOS / Windows / Android / Trình duyệt / Phần mềm POS
                │  Wi-Fi 2.4 GHz (mDNS + IPP :631 + RAW TCP :9100 + Web :80)
                ▼
     ┌─────────────────────────────┐
     │     ESP32-S3 N16R8          │  • 8 MB PSRAM: đệm IPP 2 MiB + hàng đợi nén + cache trang
     │     Core 0/1 Song Song      │  • URF/PWG → Dither → CAPT / JBIG1 / brlaser / PCL → USB
     │     GitHub Auto-OTA         │  • Tự kiểm tra firmware/<hãng>/<model>/version.json
     └─────────────────────────────┘
                │  USB OTG (Full-Speed + 5 V VBUS)
                ▼
         Canon LBP2900 / HP / Brother / Thermal (USB)
```

---

## Điểm nổi bật của bản phát hành

### 1. Giao diện **Obsidian Cyber Glass** hiện đại, song ngữ **VI | EN** & thanh điều hướng cố định
- Thiết kế tối sâu hiện đại (`#070B14`), thẻ kính mờ viền ánh sáng xanh ngọc–chàm; **thanh điều hướng `.nav-glass` luôn hiển thị cố định** khi chuyển giữa mọi tab (`Máy in`, `Kho tệp`, `Biên tập`, `Wi-Fi`, `IP`, `OTA`, `Nhật ký`) trên cả máy tính lẫn điện thoại.
- **Chuyển đổi song ngữ tức thì `VI | EN`** (lưu trình duyệt) ngay trên thanh điều hướng.
- **Tự ẩn mục Quét tài liệu (Scanner)** trên các dòng máy chỉ in như **Canon LBP2900** (tách chunk tải lười trên trình duyệt và không cấp phát bộ đệm PSRAM quét trên ESP32).
- **Đặt tên riêng cho máy in ngay trên Web UI (`Đổi tên`):** lưu vĩnh viễn vào phân vùng NVS và lập tức cập nhật lên **AirPrint / mDNS / IPP** trong mạng LAN mà không cần khởi động lại — dễ dàng phân biệt khi dùng nhiều máy in cùng mạng.

### 2. Tính năng in ấn nâng cao & cổng **RAW TCP `9100` (JetDirect / AppSocket)**
- **Cổng RAW TCP `9100` đa năng trên mọi profile** (quảng bá mDNS `_pdl-datastream._tcp`): cho phép máy tính Windows (**Standard TCP/IP Port 9100** dùng trực tiếp driver gốc hãng) hoặc phần mềm bán hàng **KiotViet / Sapo / Bartender / POS** đẩy thẳng dữ liệu in ra máy in USB (PCL5, Brother, HP, máy in tem/hóa đơn nhiệt...). *(An toàn: tự từ chối trên Canon CAPT hai chiều để tránh treo máy — Canon CAPT dùng IPP `:631`.)*
- **Kéo thả tệp (Drag & Drop)** PDF hoặc ảnh trực tiếp lên Máy in để mở ngay xem trước.
- **In trang thử không dây (`In trang thử`):** tự tạo trang hiệu chuẩn (khung canh lề, thang 8 mức xám, cỡ chữ 7–18 pt) và gửi thẳng tới máy in mà không cần bấm nút BOOT.
- **In 2 mặt thủ công tiện lợi:** lọc **Tất cả / Trang lẻ / Trang chẵn** kết hợp tùy chọn **Đảo ngược thứ tự** (in mặt lẻ → lật xấp giấy → in mặt chẵn đảo ngược).
- **Ghép nhiều trang trên 1 tờ (N-up):** `1 trang/tờ`, `2 trang/tờ`, `4 trang/tờ` kèm tùy chọn **Kẻ khung viền** xem trước trực tiếp.
- **Tùy chỉnh lề giấy** (*Chuẩn / Sát lề / Rộng +8 mm đóng gáy*) và thanh trượt **Độ đậm mực & Tương phản (`-30` → `+30`)** (giữ nền trắng sạch cho hóa đơn/bản scan mờ).
- **Sao chép nhanh địa chỉ IPP** (`http://<IP>:631/ipp/print`) & **TCP RAW `9100`** (`<IP>:9100`), nút **Khởi động lại ESP** ngay trên Web UI (`POST /api/reboot`), thống kê phiên in, lọc lịch sử lệnh và tự chia lô tối đa **4 tờ/lô** kèm giải phóng bộ nhớ `pdf.js` cho tài liệu dài.

### 3. Hỗ trợ **13 khổ giấy** cho Canon LBP2900 (Driver CAPT + AirPrint + Web UI)
- **8 khổ văn phòng:** `A4`, `A5`, `A6`, `B5 (JIS)`, `Letter`, `Legal`, `Executive`, `16K (PRC16K)`.
- **5 khổ phong bì & thẻ:** `Phong bì DL`, `Phong bì C5`, `Phong bì #10`, `Monarch`, `Thẻ 3×5"` *(các khổ `Env*` tự bật chế độ sấy phong bì `media_type = 0x05` trong CAPT)*.
- Khớp khổ giấy theo **cả chiều rộng lẫn chiều cao** trong tầng IPP để không nhầm giữa các khổ có chiều dài gần nhau.

### 4. Tối ưu phần cứng ESP32-S3 cho Canon LBP2900 (`04a9:2676`)
- **Đệm đọc trước IPP 2 MiB trong PSRAM** giúp nhận dữ liệu qua Wi-Fi mượt mà ngay cả khi máy in đang kéo giấy hoặc nhận gói lớn từ Windows.
- **Xử lý song song 2 nhân:** nén band Hi-SCoA vào hàng đợi PSRAM 16 slot song song với luồng gửi CAPT qua USB (tự chuyển tuần tự an toàn khi RAM nội thấp).
- **Tái sử dụng `BufLevel`** giữa các band để giảm số lượt hỏi trạng thái USB dư thừa.
- **Tự xử lý hết giấy & chống báo kẹt giấy giả:** giữ bản nén của trang hiện tại trong PSRAM, chờ tối đa **10 phút** để nạp giấy rồi in tiếp đúng trang bị ngắt (tối đa 3 lần thử); xác nhận 2 lần liên tiếp qua `GetExtendedStatus` khi kẹt giấy / mở nắp.

### 5. Tự động cập nhật OTA trực tiếp từ GitHub
- Đọc trực tiếp từ repo GitHub nhánh `main` theo cấu trúc `firmware/<hãng>/<mã-máy>/`:
  - Canon LBP2900: `firmware/canon/lbp2900/version.json` + `firmware/canon/lbp2900/firmware.bin`
- Sau khi kết nối Wi-Fi (trễ 35 giây) và định kỳ mỗi **6 giờ** khi máy rảnh, ESP32 tự so sánh `version.json` theo ngày `DD/MM/YYYY` (hỗ trợ hậu tố `.2`, `.3` nếu phát hành nhiều bản trong ngày).
- Khi có bản mới hơn, mạch tự tải `.bin` qua HTTPS, kiểm tra đúng `profile`, `model`, `project_name`, `version` và **SHA-256**, ghi vào phân vùng dự phòng (`ota_0`/`ota_1`) rồi khởi động lại (giữ nguyên Wi-Fi, IP và tên máy in; tự **Rollback** nếu bản mới lỗi).
- Có thể bật/tắt tự động cập nhật hoặc kiểm tra thủ công tại trang `/update`.

---

## Danh sách máy in được hỗ trợ & Tải nhanh Firmware

Dự án hiện tích hợp **66 driver** (bao phủ hơn **145 dòng máy in USB**) chia thành **6 profile firmware** riêng biệt. Bạn chỉ cần **bấm trực tiếp vào thư mục firmware tương ứng với dòng máy của mình** bên dưới để tải sẵn bộ 4 file `.bin` (`bootloader.bin`, `partitions.bin`, `ota_data_initial.bin`, `firmware.bin`) + `version.json` và nạp ngay (không cần tự cài môi trường build):

| Profile (`-e`) | Dòng máy in áp dụng | Số driver | Giao thức chính | Thư mục Firmware & OTA |
|---|---|---:|---|---|
| **`canon`** *(mặc định)* | Canon Laser Shot / i-SENSYS CAPT (`LBP2900`, `3000`, `3300`, `3010–3150`, `6000/6018`, `6020`) | **8** *(14 mã)* | CAPT / Hi-SCoA (13 khổ giấy) | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) |
| **`hp`** | **HP LaserJet Pro ZjStream** (`P1102`, `P1102w`, `P1566`, `P1606dn`, `M1132`, `M1212nf`, `M12a`) & **HP XQX** (`P1006`, `P1005`, `P1007`, `P1008`, `P1505`, `M1005`, `M1120`) | **14** *(20+ mã)* | ZjStream 1bpp *(không cần `.dl`)*, XQX / JBIG1 & RAW TCP `9100` | [firmware/hp/p1006/](firmware/hp/p1006/) |
| **`hp_p1008`** | HP LaserJet `P1008` *(bản chuyên biệt riêng)* | **1** | XQX / JBIG1 & RAW TCP `9100` | [firmware/hp/p1008/](firmware/hp/p1008/) |
| **`pixma`** | Canon PIXMA phun màu & đa năng (`MG`, `MP`, `MX`, `E`, `TS`, `iP`, `P200`) | **23** | BJL / BJRaster3 + Scanner eSCL | [firmware/canon/pixma/](firmware/canon/pixma/) |
| **`standard`** | **Brother Laser GDI (`brlaser`: HL-1110/1200/2130/L2300D/L2321D, DCP-1510/L2520D, MFC-L2700DW...)**, máy in văn phòng đa hãng (HP, Kyocera, Ricoh, Lexmark, Pantum...) & máy in kim Epson `LQ` | **13** *(35+ mã)* | **Brother `brlaser`**, PCL 5, PostScript / BR-Script / KPDL, PCL 3/4, PWG-Raster, Epson ESC/P 24-pin & RAW TCP `9100` | [firmware/standard/generic/](firmware/standard/generic/) |
| **`thermal`** | Máy in tem nhãn vận đơn, công nghiệp & hóa đơn nhiệt (Xprinter, Zebra, Brother QL, Godex, TSC, HPRT, Epson TM...) | **8** | TSPL/TSPL2, ZPL II, EPL2, CPCL, Godex EZPL, Brother QL, ESC/POS 80/58 mm & RAW TCP `9100` | [firmware/thermal/tspl-escpos/](firmware/thermal/tspl-escpos/) |

> **Cách chọn nhanh bản nạp:**
> 1. Xác định dòng máy in của bạn trong bảng trên và mở đúng thư mục `firmware/<hãng>/<mã-máy>/`.
> 2. Tải 4 file `bootloader.bin`, `partitions.bin`, `ota_data_initial.bin`, `firmware.bin` trong thư mục đó.
> 3. Nạp vào ESP32-S3 theo **Bước 2** bên dưới (dùng `tools/flash.py` hoặc **Espressif `flash_download_tool`** — cả 6 bản đều dùng **chung 4 địa chỉ offset `0x0000`, `0x8000`, `0xf000`, `0x20000`**).
> 4. Các lần cập nhật về sau, ESP32 tự đối chiếu `version.json` đúng thư mục đó trên GitHub để cập nhật qua Wi-Fi OTA.

### 1. Máy in Laser đơn sắc Canon CAPT (`pio run -e canon` — 8 driver / 14 mã máy, 13 khổ giấy)

| Driver ID | Model máy in | USB VID:PID | Engine CAPT | Thư mục Firmware / OTA | Trạng thái |
|---|---|---|---|---|---|
| `canon-lbp2900` | **Canon LBP2900 / LBP2900B** | `04a9:2676` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Trọng tâm *(đã nhận USB thật `04a9:2676`; các khổ mới cần thử giấy thật)* |
| `canon-lbp3000` | **Canon LBP3000** | `04a9:266a` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp3300` | **Canon LBP3300** | `04a9:267e` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp3010` | **Canon LBP3010 / LBP3018 / LBP3050** | `04a9:26da` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp3100` | **Canon LBP3100 / LBP3108 / LBP3150** | `04a9:26db` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp3310` | **Canon LBP3310** | `04a9:26b9` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp6000` | **Canon LBP6000 / LBP6018** | `04a9:271a` | `lbp6000_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `canon-lbp6020` | **Canon LBP6020 / LBP6020B** | `04a9:2771` | `lbp6000_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |

### 2. Máy in Laser đơn sắc HP ZjStream & HP XQX (`pio run -e hp` hoặc `hp_p1008` — 14 driver / 20+ mã máy)

- **Tải firmware dựng sẵn:** [firmware/hp/p1006/](firmware/hp/p1006/) *(dùng chung cho cả 14 driver HP: 7 mã ZjStream + 7 mã XQX)* hoặc [firmware/hp/p1008/](firmware/hp/p1008/) *(bản riêng cho P1008)*.

#### 2A. Nhóm HP LaserJet Pro **ZjStream** (`foo2zjs -z2`, 600 dpi 1bpp — **KHÔNG cần nạp `.dl`**)
- Firmware nằm sẵn trong bộ nhớ flash của máy in; hỗ trợ **11 khổ giấy**: `A4`, `Letter`, `Legal`, `B5 (JIS)`, `Executive`, `A5`, `A6`, `Phong bì DL`, `C5`, `#10`, `Monarch`.
- **Lưu ý quan trọng (HP Smart Install):** Một số máy HP P1102 / P1102w / P1566 / M1132 mới xuất xưởng mặc định giả lập ổ đĩa CD ảo (*HP Smart Install*) thay vì hiện cổng USB Printer (`07/01/02`). Nếu ESP32 không nhận máy in khi cắm cáp USB, hãy cắm máy in vào máy tính Windows **1 lần duy nhất** và chạy công cụ chính hãng **`SIUtility.exe`** (HP Smart Install Utility) để chọn **Disable Smart Install**. Sau khi tắt 1 lần, máy in sẽ nhớ vĩnh viễn và luôn nhận ngay trên ESP32.

| Driver ID | Model máy in & biến thể vùng | USB VID:PID | Giao thức | Profile (`-e`) | Trạng thái |
|---|---|---|---|---|---|
| `hp-p1102` | **HP LaserJet Pro P1102** *(khớp cả `P1106`, `P1108`, `P1109`)* | `03f0:002a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-p1102w` | **HP LaserJet Pro P1102w** | `03f0:092a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-p1566` | **HP LaserJet Pro P1566** *(khớp cả `P1560`)* | `03f0:022a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-p1606dn` | **HP LaserJet Pro P1606dn** *(in 1 mặt)* | `03f0:032a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-m1132` | **HP LaserJet Pro M1132 MFP** *(khớp cả `M1136`, chỉ in)* | `03f0:042a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-m1212nf` | **HP LaserJet Pro M1212nf MFP** *(khớp cả `M1214`, `M1217`, chỉ in)* | `03f0:052a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |
| `hp-m12a` | **HP LaserJet Pro M12a / M12w** | `03f0:7d2a` | ZjStream (`-z2`) | `hp` | Mới tích hợp *(thử nghiệm — chưa thử giấy thật)* |

#### 2B. Nhóm HP LaserJet **XQX** (`foo2xqx`, 600 dpi 2bpp — cần tải file `.dl` 1 lần tại `/hp-firmware`)
- Hỗ trợ khổ giấy **A4, Letter, A5, A6** (600 dpi đen trắng, 1 mặt, nén JBIG1). Bản phát hành công khai **không nhúng tệp nhị phân độc quyền của HP** — sau khi nạp firmware ESP, bạn chỉ cần mở `http://<IP-ESP>/hp-firmware` để tải đúng file `.dl` của máy lên 1 lần (ESP tự lưu vào flash):

| Driver ID | Model máy in | USB VID:PID | File `.dl` cần nạp | Profile (`-e`) | Trạng thái |
|---|---|---|---|---|---|
| `hp-p1006` | **HP LaserJet P1006** | `03f0:3e17` | `sihpP1006.dl` | `hp` | Hỗ trợ đầy đủ *(A5/A6 cần thử giấy thật)* |
| `hp-p1005` | **HP LaserJet P1005** | `03f0:3d17` | `sihpP1005.dl` | `hp` | Mới tích hợp *(thử nghiệm)* |
| `hp-p1007` | **HP LaserJet P1007** | `03f0:4817` | `sihpP1007.dl` | `hp` | Mới tích hợp *(thử nghiệm)* |
| `hp-p1008` | **HP LaserJet P1008** | `03f0:4917` | `sihpP1008.dl` | `hp` / `hp_p1008` | Thử nghiệm *(cần xác nhận máy thật)* |
| `hp-p1505` | **HP LaserJet P1505 / P1505n** | `03f0:3f17` | `sihpP1505.dl` | `hp` | Mới tích hợp *(thử nghiệm)* |
| `hp-m1005` | **HP LaserJet M1005 MFP** | `03f0:3b17` | `sihpM1005.dl` | `hp` | Mới tích hợp *(thử nghiệm)* |
| `hp-m1120` | **HP LaserJet M1120 / M1120n MFP** | `03f0:5617` | `sihpM1120.dl` | `hp` | Mới tích hợp *(thử nghiệm)* |

### 3. Máy in phun màu Canon PIXMA USB (`pio run -e pixma` — 23 dòng)

- **Tải firmware dựng sẵn:** [firmware/canon/pixma/](firmware/canon/pixma/).
- Driver BJL / BJRaster3 hỗ trợ in màu/đen trắng (300 & 600 dpi, A4 / Letter); các model đa năng hỗ trợ thêm quét eSCL / Web Scan:

| Nhóm dòng | Các model trong mã nguồn (`components/printers/canon_pixma.c`) | USB PID (`VID 04a9`) | Quét (Scanner) |
|---|---|---|---|
| **MG series** | `MG2400`, `MG2500`, `MG2900`, `MG3000` | `176c`, `176d`, `1780`, `180b` | Có |
| **MP series** | `MP230`, `MP250`, `MP270`, `MP280`, `MP490`, `MP493`, `MP495` | `175f`, `173a`, `173b`, `1746`, `173c`, `1757`, `1747` | Có |
| **MX series** | `MX340`, `MX350`, `MX360`, `MX410`, `MX420` | `1741`, `1742`, `174d`, `174e`, `174f` | Có |
| **E / TS series** | `E460`, `E470`, `E3100`, `TS3100` | `1788`, `180c`, `1828`, `1827` | Có |
| **Chỉ in (không scan)** | `iP2700`, `iP2800`, `P200` | Khớp theo tên IEEE 1284 `MDL` | Không |

### 4. Brother Laser GDI (`brlaser`), máy in văn phòng chuẩn & máy in kim (`pio run -e standard` — 13 driver)

- **Tải firmware dựng sẵn:** [firmware/standard/generic/](firmware/standard/generic/).
- Tất cả hỗ trợ **7 khổ giấy**: `A4`, `Letter`, `Legal`, `B5 (JIS)`, `Executive`, `A5`, `A6` (đen trắng, 1 mặt):

| Driver ID | Giao thức / chuẩn tự nhận diện (`CMD:` / `MDL:`) | Dòng máy tương thích tiêu biểu |
|---|---|---|
| `brother-hl-1110` | **Brother `brlaser`** (600 dpi 1bpp, `1030m` RLE) *(thử nghiệm — chưa thử giấy thật)* | **Brother** `HL-1110`, `HL-1111`, `HL-1112`, `HL-1118` |
| `brother-hl-1200` | **Brother `brlaser`** (600 dpi 1bpp) *(thử nghiệm)* | **Brother** `HL-1200`, `HL-1201`, `HL-1210W`, `HL-1211W` |
| `brother-hl-2130` | **Brother `brlaser`** (600 dpi 1bpp) *(thử nghiệm)* | **Brother** `HL-2030`, `HL-2130`, `HL-2140`, `HL-2240`, `HL-2240D`, `HL-2270DW` |
| `brother-hl-l2300d` | **Brother `brlaser`** (600 dpi 1bpp) *(thử nghiệm)* | **Brother** `HL-L2300D`, `HL-L2320D`, `HL-L2321D`, `HL-L2340DW`, `HL-L2360D` |
| `brother-dcp-1510` | **Brother `brlaser`** (600 dpi 1bpp, chỉ in) *(thử nghiệm)* | **Brother** `DCP-1510`, `DCP-1600`, `DCP-1601`, `DCP-1610W`, `DCP-7055`, `DCP-7065DN` |
| `brother-dcp-l2520d` | **Brother `brlaser`** (600 dpi 1bpp, chỉ in) *(thử nghiệm)* | **Brother** `DCP-L2500D`, `DCP-L2520D`, `DCP-L2520DW`, `DCP-L2540DW` |
| `brother-mfc-l2700d` | **Brother `brlaser`** (600 dpi 1bpp, chỉ in) *(thử nghiệm)* | **Brother** `MFC-7360N`, `MFC-7860DW`, `MFC-L2700D`, `MFC-L2700DN`, `MFC-L2700DW` |
| `brother-brlaser` | **Brother `brlaser` Generic** (`VID 04f9`, `HL-/DCP-/MFC-/FAX-`) *(thử nghiệm)* | Các dòng Brother laser đơn sắc GDI khác (không xung đột Brother `QL-` nhãn nhiệt & Brother PCL5/BR-Script) |
| `generic-pcl5` | **PCL 5 / PCL 5e / PCL 5c** (300/600 dpi) | HP LaserJet (`1320`, `P2015`, `P2055`, `M401`, `M402`, `M404`...), Brother, Canon, Ricoh, Lexmark, Xerox, Oki, Samsung, Pantum có PCL5 |
| `generic-postscript` | **PostScript Level 2 / BR-Script / KPDL** (300/600 dpi) | Brother doanh nghiệp (`BR-SCRIPT`: `HL-L5000D/5100DN/5200DW`, `MFC-L5900`), Kyocera (`KPDL`: `ECOSYS P2040/P2235`, `FS-1040/1370`), HP/Xerox/Ricoh PS |
| `generic-pcl3` | **PCL 3 / PCL 4** (300 dpi) | HP DeskJet / OfficeJet / Photosmart / LaserJet `III, 4, 5, 6, 1100, 1200, 1300, 2100, 2200` (`CMD:PCL3/PCL4`) |
| `generic-pwg` | **IEEE PWG-Raster (`RaS2`) Driverless** (300/600 dpi) | Máy in USB đời mới khai báo `CMD:PWG`, `PWG-Raster`, `URF` (HP, Canon, Epson, Brother, Pantum, Ricoh, Lexmark, Xerox) |
| `epson-escp24` | **Epson ESC/P 24-pin** (180×180 dpi, `ESC * 39`) | Máy in kim hóa đơn **Epson `LQ-310`, `LQ-300+II`, `LQ-300`, `LQ-350`, `LQ-590`, `LQ-630`, `LQ-680`, `LQ-2190`**, Oki Microline chế độ ESC/P |

### 5. Máy in nhiệt tem vận đơn, công nghiệp & hóa đơn USB (`pio run -e thermal` — 8 giao thức)

- **Tải firmware dựng sẵn:** [firmware/thermal/tspl-escpos/](firmware/thermal/tspl-escpos/).

| Driver ID | Giao thức & độ phân giải | Dòng máy tương thích tiêu biểu | Khổ giấy / tem |
|---|---|---|---|
| `thermal-tspl` | **TSPL / TSPL2** (203 dpi, `BITMAP`) | **Xprinter** `XP-420B/470B/490B/350B/365B/DT425B`, **Gprinter** `GP-1324D/1924D`, **HPRT** `N41/D45`, **TSC** `TTP-244/TE200/TE244/DA210`, **Rongta** `RP400/410/420`, Birch, Gainscha | `100×150` (A6 vận đơn), `100×100`, `75×100`, `80×80`, `50×30 mm` |
| `thermal-zpl` | **Zebra ZPL / ZPL II** (203 dpi, `^GFA`) | **Zebra** `ZD220/230/410/420/421/620`, `GK420d/t`, `GX420d/t`, `GC420d`, `ZT230/ZT410`, **Honeywell** `PC42d/t`, **Bixolon** `XD3-40d` (`VID 0a5f`) | 5 khổ tem (`100×150` → `50×30 mm`) |
| `thermal-epl2` | **Zebra / Eltron EPL2** (203 dpi, `GW`) | **Zebra / Eltron** `LP2844`, `TLP2844`, `LP2824`, `GC420d/GK420d` (chế độ EPL2) | 5 khổ tem (`100×150` → `50×30 mm`) |
| `thermal-cpcl` | **CPCL** (203 dpi, `EG`) | **Zebra** `QLn/ZQ/RW420`, **HPRT** `HM-A300/E300`, **Bixolon** `SPP-R/L`, **Rongta** `RPP`, Xprinter di động | 5 khổ tem (`100×150` → `50×30 mm`) |
| `thermal-ezpl` | **Godex EZPL** (203 dpi, `Q`) | **Godex** `G500`, `G300`, `EZ1100+`, `EZ120`, `RT200`, `RT700`, `DT2x/DT4x` (`VID 195f`) | 5 khổ tem (`100×150` → `50×30 mm`) |
| `thermal-brother-ql` | **Brother QL Raster** (300 dpi, đầu in 720 chấm) | **Brother** `QL-500`, `QL-570`, `QL-580N`, `QL-600`, `QL-700`, `QL-710W`, `QL-720NW`, `QL-800`, `QL-810W`, `QL-820NWB` (`VID 04f9`) | Cuộn/tem `62×100`, `62×150`, `62×29`, `38×90 mm` + tự cắt |
| `thermal-escpos-80` | **ESC/POS 80 mm** (203 dpi, 576 chấm + cắt giấy) | **Xprinter** `XP-80C/Q800/N160II/K200`, **Epson** `TM-T82/TM-T88`, **Rongta** `RP80`, **Bixolon** `SRP-330/350`, `POS-80` | K80 (`80×200`, `80×100`, tự co A4) |
| `thermal-escpos-58` | **ESC/POS 58 mm** (203 dpi, 384 chấm) | **Xprinter** `XP-58IIH`, **Rongta** `RP58`, `POS-58` | K58 (`58×200`, `58×100`, tự co A4) |

*(Ghi chú: Toàn bộ các driver mới bổ sung đều đã biên dịch sạch `-Wall -Wextra -Werror` trên cả 7 profile, ở trạng thái **thử nghiệm — chưa kiểm chứng in thực tế trên giấy**. Riêng board thật đã xác nhận kết nối Wi-Fi và nhận USB **Canon LBP2900** `04a9:2676`.)*

### 6. Các dòng máy CHƯA hỗ trợ trên ESP32-S3 & giải pháp thay thế bằng Linux

- Máy chỉ dùng **UFR II / UFR II LT** (Canon LBP6030, LBP6230dn, LBP121dn/122dw, LBP151dw).
- Máy chỉ có **PCL6 / PCL XL**, **Brother HBP GDI** (HL-1111/L2321D chưa có bộ giải mã HBP) hoặc **Samsung SPL/QPDL** (xem [docs/ADD-PRINTER.md](docs/ADD-PRINTER.md) để tự tích hợp thêm).
- **Cần cắm nhiều máy in cùng lúc, cần các dòng máy trên (Brother `brlaser`, Samsung `SpliX`, Epson `ESC/P-R`, HP `foo2zjs`...) hoặc muốn dùng TV Box Armbian / Raspberry Pi / Mini PC / Docker làm Print Server?** Hãy dùng dự án chị em cùng tác giả: **[AirPrint-Linux-Server](https://github.com/marion001/AirPrint-Linux-Server)** (CUPS + Avahi AirPrint + Web UI Obsidian + gói `.deb` / Docker + cầu nối USB Gadget vừa in Wi-Fi vừa in USB trực tiếp từ PC).

---

## Phần cứng tối thiểu

| Thành phần | Yêu cầu |
|---|---|
| Vi điều khiển | **ESP32-S3 N16R8** (16 MB Flash QIO, 8 MB Octal PSRAM), tách riêng cổng UART và USB OTG |
| Nguồn điện | Nguồn **5 V ổn định** (khuyến nghị cấp nguồn 5 V riêng nếu cổng USB máy tính yếu gây sụt áp khi bật Wi-Fi) |
| Cáp kết nối | Cáp dữ liệu nối từ cổng **USB OTG** của ESP sang USB-B máy in (đảm bảo có 5 V VBUS trên cổng OTG) |
| Mạng LAN | Wi-Fi **2.4 GHz**, cùng lớp mạng với thiết bị in, không bật AP Isolation |

---

## Bắt đầu nhanh trong 3 bước

### Bước 1 — Build & đóng gói firmware + `version.json` cho OTA

Yêu cầu: Python 3, Node.js 24 LTS và PlatformIO Core `6.2.0`.

```bash
# Biên dịch bản dành riêng cho Canon LBP2900
pio run -e canon

# Tự động đóng gói ra firmware/canon/lbp2900/ (gồm firmware.bin, version.json, SHA256SUMS...)
python tools/package_firmware.py --env canon
```

*(Thay `canon` bằng `hp`, `hp_p1008`, `pixma`, `standard` hoặc `thermal` tùy dòng máy; dùng `-e esp32s3` cho bản gộp khi phát triển.)*

> **Lưu ý bảo mật:** Mặc định firmware build ra **không chứa Wi-Fi**. Không bao giờ commit `.env`, `src/local_config.h` hoặc phân phối file `.bin` đã nhúng mật khẩu Wi-Fi.

### Bước 2 — Nạp firmware lần đầu qua cổng UART/COM

#### ⚡ Cách 1 (Khuyên dùng) — Nạp trực tiếp trên trình duyệt (1-Click Web Flasher)

- Mở **[AirPrint ESP Web Flasher](https://marion001.github.io/ESP32s3_N16R8-AirPrint/)** bằng **Google Chrome** hoặc **Microsoft Edge** trên máy tính.
- Chọn 1 trong 6 profile tương ứng với dòng máy in USB của bạn → cắm cáp USB ESP32-S3 → bấm **Nạp Firmware ngay** (tự nạp đủ 4 phân vùng `0x0 / 0x8000 / 0xf000 / 0x20000` và mở luôn hộp thoại cài Wi-Fi qua **Improv Serial**).
- *(Chủ repo: bật GitHub Pages tại `Settings → Pages → Source: Deploy from a branch → Branch: main / Folder: /docs` để kích hoạt trang flasher này.)*

#### Cách 2 — Nạp nhanh bằng Python (`tools/flash.py`)

```bash
python -m pip install esptool pyserial
python tools/flash.py --port COM20 --build-dir firmware/canon/lbp2900
```

*(Thay `COM20` bằng cổng COM thực tế và thay `firmware/canon/lbp2900` bằng thư mục máy tương ứng: `firmware/hp/p1006`, `firmware/hp/p1008`, `firmware/canon/pixma`, `firmware/standard/generic`, `firmware/thermal/tspl-escpos`. Sau khi nạp lần đầu, các bản cập nhật sau cùng profile tự tải qua Wi-Fi OTA từ GitHub.)*

#### Cách B — Nạp thủ công bằng phần mềm Espressif `flash_download_tool` (Windows, không cần cài Python)

1. Tải **Espressif Flash Download Tool** chính hãng từ Espressif:
   - **Tải trực tiếp (ZIP):** [flash_download_tool.zip](https://dl.espressif.com/public/flash_download_tool.zip)
   - **Trang chủ Espressif (Other Tools):** [espressif.com/en/support/download/other-tools](https://www.espressif.com/en/support/download/other-tools)
   - Giải nén và mở tệp `flash_download_tool_*.exe`.
2. Ở cửa sổ khởi đầu chọn:
   - **ChipType:** `ESP32-S3`
   - **WorkMode:** `Develop`
   - **LoadMode:** `UART` → bấm **OK**.
3. Trong tab **SPIDownload**, chọn đủ **4 tệp `.bin`** trong thư mục `firmware/canon/lbp2900/` và điền đúng địa chỉ nạp (nhớ **tích ✅ ô bên trái** cả 4 dòng):

| Tích chọn | Tệp tin (trong `firmware/canon/lbp2900/`) | Địa chỉ (Offset) |
|---|---|---|
| ✅ | `bootloader.bin` | `0x0000` *(hoặc `0x0`)* |
| ✅ | `partitions.bin` | `0x8000` |
| ✅ | `ota_data_initial.bin` | `0xf000` |
| ✅ | `firmware.bin` | `0x20000` |

4. Cấu hình thông số Flash ở phía dưới:
   - **SPI SPEED:** `80MHz`
   - **SPI MODE:** `DIO` *(khớp đúng header `bootloader.bin`; firmware tự chuyển sang QIO 16 MB ở giai đoạn 2)*
   - Tích chọn **`DoNotChgBin`**
   - **COM:** chọn đúng cổng COM của board (ví dụ `COM20`)
   - **BAUD:** `921600` *(nếu bị lỗi mất đồng bộ / dây dài, hạ xuống **`115200`**)*
5. Nhấn **START** để bắt đầu nạp:
   - Nếu công cụ đứng ở trạng thái `SYNC`, hãy **giữ nút `BOOT`**, bấm nhả nút **`RST`** 1 lần rồi thả **`BOOT`** để đưa ESP32-S3 vào Download Mode, sau đó bấm **START**.
   - Nếu muốn xóa sạch toàn bộ cài đặt Wi-Fi / NVS cũ trước khi nạp, bấm **ERASE** một lần rồi mới bấm **START**.
6. Khi hiện **`FINISH`**, bấm nút **`RST`** trên mạch (hoặc rút cắm lại nguồn) để khởi động vào firmware mới.

### Bước 3 — Cài Wi-Fi, đặt tên máy in & in thử

1. Cấp nguồn ESP32-S3, kết nối điện thoại vào Wi-Fi **`AirPrint-ESP-XXXX`** (mạng mở, không mật khẩu).
2. Mở trình duyệt tới **`http://192.168.4.1/setup`**, chọn mạng Wi-Fi 2.4 GHz nhà bạn và bấm **Lưu và kết nối Wi-Fi**.
3. Mở địa chỉ IP của ESP trên trình duyệt:
   - Bấm **`Đổi tên`** để đặt tên riêng cho máy in trong mạng LAN / AirPrint.
   - Bấm **`In trang thử`** hoặc kéo thả PDF/ảnh vào Máy in để in ngay.
   - Trên **iOS / macOS:** Chia sẻ → In → chọn tên máy in AirPrint vừa đặt.
   - Trên **Windows:** bấm **Chép** địa chỉ IPP `http://<IP-ESP>:631/ipp/print` rồi thêm máy in với **Microsoft IPP Class Driver** (nên cố định IP tĩnh tại `/network`).

---

## Bảng điều khiển trên board & trang quản trị

### Cách sử dụng nút nhấn (`BOOT` / `GPIO0` hoặc nút ngoài `GPIO4`)

Mạch hỗ trợ thao tác trực tiếp bằng nút **`BOOT` (`GPIO0`)** có sẵn trên board hoặc nối thêm 1 nút nhấn ngoài giữa **`GPIO4` và `GND`** (kích mức thấp, tiện khi đóng vỏ hộp).

| Thao tác nút nhấn | Điều kiện | Tác dụng |
|---|---|---|
| **Nhấn nhanh 1 lần** | Máy đang rảnh | **In trang kiểm tra** (trên Canon LBP2900 và các máy chỉ in). *Nếu gắn máy đa năng PIXMA có scan: bấm 1 lần sẽ quét tài liệu đẩy lên trình duyệt. Nếu có màn hình OLED đang ngủ: lần bấm đầu chỉ đánh thức màn hình.* |
| **Nhấn đúp 2 lần nhanh** | Máy đang rảnh | **In trang kiểm tra** (áp dụng cho mọi dòng máy; nếu chưa cắm máy in thì chạy mô phỏng dry-run và ghi CRC vào log). |
| **Giữ 2 giây** | Khi đang in / quét | **Hủy lệnh in hoặc lệnh quét đang chạy** ngay lập tức. |
| **Giữ 5 giây** | Bất kỳ lúc nào | Mở Wi-Fi thiết lập **`AirPrint-ESP-XXXX`** (`http://192.168.4.1/setup`) và mở khóa quyền **Xóa Wi-Fi bàn giao thiết bị** (hiệu lực **2 phút**). |
| **Giữ 10 giây** | Khi máy đang rảnh | **Khôi phục chế độ IP động (DHCP)** và khởi động lại *(hữu ích khi đặt nhầm IP tĩnh không truy cập được; vẫn giữ nguyên Wi-Fi đã lưu)*. |
| **Giữ `BOOT` + bấm `RST`** | Khi nạp firmware | Đưa ESP32-S3 vào chế độ **Download Mode** thủ công nếu nạp qua cổng COM không tự đồng bộ được. |

*(Ngoài ra chân **`GPIO5`** là nút phụ dự phòng để người dùng tự lập trình thêm trong `on_user_button()` của `src/main.c`; màn hình OLED I2C tùy chọn nối `SDA GPIO42 / SCL GPIO41`.)*

### Bảng màu đèn LED RGB trạng thái (WS2812 trên `GPIO48`)

| Màu & nhịp đèn | Trạng thái | Ý nghĩa |
|---|---|---|
| **Vàng sáng đứng** *(R=255, G=180)* | `LED_WAITING` | Đang chờ — chưa cắm máy in hỗ trợ vào cổng USB OTG |
| **Xanh lá sáng đứng** *(G=255)* | `LED_READY` | Đã nhận máy in (Canon LBP2900) và sẵn sàng nhận lệnh in |
| **Xanh lá nhấp nháy đều** *(250 ms/nhịp)* | `LED_BUSY` | Đang in tài liệu hoặc đang in trang kiểm tra |
| **Xanh dương nháy 5 lần** *(150 ms/nhịp)* | `Identify` | Phản hồi khi bấm nút **Nháy LED** trên Web UI để nhận diện đúng mạch |
| **Đỏ nháy rất nhanh** *(100 ms/nhịp, vài giây)* | `LED_ERROR` | Lỗi tạm thời khi in trang kiểm tra từ nút BOOT |
| **Đỏ nháy 5 lần → nghỉ 2 giây (lặp lại)** *(150 ms/nhịp)* | `LED_RECOVERY_REQUIRED` | **Lỗi giao thức USB / CAPT treo cần khôi phục** *(ưu tiên cao nhất)* — tắt rồi bật lại máy in Canon hoặc rút cắm lại cáp USB |

*(Lưu ý: nếu trên board ESP32-S3 thực tế thấy màu **xanh lá** và **đỏ** đổi chỗ cho nhau thì do chip LED WS2812 hàn trên board dùng thứ tự kênh `RGB` thay vì `GRB`; nhịp nháy và ý nghĩa vẫn giữ nguyên như bảng trên.)*

### Các trang quản trị tích hợp trên ESP

| Đường dẫn | Chức năng |
|---|---|
| `/` | Giao diện chính: trạng thái máy in, đổi tên máy in, kéo thả in nhanh, kho tệp & biên tập trang |
| `/setup` | Kết nối / đổi mạng Wi-Fi 2.4 GHz, đặt lại Wi-Fi bàn giao thiết bị |
| `/network` | Chuyển đổi IP động (DHCP) và IP tĩnh |
| `/update` | Kiểm tra `version.json` trên GitHub, bật/tắt tự động cập nhật OTA và cài đặt qua Wi-Fi |
| `/diagnostics` | Xem trực tiếp và tải nhật ký hệ thống (`/diagnostics.txt`) / core dump |

---

## Mở rộng thêm máy in USB khác

Kiến trúc driver được tách riêng tại `components/printers/` theo giao diện `printer_driver_t`. Xem hướng dẫn chi tiết từng bước và danh mục nguồn driver mã nguồn mở cho các giao thức chưa tích hợp (Brother `brlaser`, HP `foo2zjs`, Samsung `SpliX`, Epson `ESC/P-R`, Canon `UFR II LT`) tại:

- **[Hướng dẫn tra cứu và tự tích hợp máy in mới (docs/ADD-PRINTER.md)](docs/ADD-PRINTER.md)**
- [Ghi chú các dòng máy đời cũ (docs/LEGACY-PRINTER-REFERENCES.md)](docs/LEGACY-PRINTER-REFERENCES.md)

---

## Kiểm thử & phạm vi xác nhận

```bash
# Kiểm tra giao diện nhúng của thiết bị (/setup, /network, /update, /diagnostics)
node tools/test_device_pages.mjs

# Kiểm tra TypeScript, Svelte và 29 unit test Web UI
npm --prefix web run check
node --test web/tests/*.test.ts

# Kiểm tra bộ driver C native (trên môi trường có gcc & make)
make -C host all
ASAN_OPTIONS=detect_leaks=0 host/capt_host
python tools/test_capt_ipp.py
```

**Phạm vi kiểm chứng:** Mạch **ESP32-S3 N16R8** thực tế đã được kiểm chứng khởi động ổn định, kết nối Wi-Fi, Web UI Obsidian Cyber Glass, lưu tên máy in NVS, nguồn GitHub OTA và **nhận diện USB máy in thật Canon LBP2900 (`04a9:2676`, `CMD:CAPT`)**. Các khổ giấy mở rộng (A6, B5, Legal, phong bì, thẻ 3×5"), cổng **RAW TCP `9100`** đa năng và các driver mới bổ sung (`LBP3000/3010/3100/3300/6000/6020`, HP ZjStream `P1102/P1102w/P1566/P1606dn/M1132/M1212nf/M12a`, **Brother `brlaser` (`HL-1110/1200/2130/L2300D`, `DCP-1510/L2520D`, `MFC-L2700D`)**, HP XQX mở rộng, PCL3/PWG/ESC-P 24-pin, máy in nhiệt TSPL/ZPL/EPL2/CPCL/EZPL/Brother QL/ESC-POS) đã qua kiểm tra biên dịch tĩnh (`-Wall -Wextra -Werror`) và build firmware thành công nhưng vẫn cần thử in giấy vật lý trên máy thật. Nếu gặp sự cố, hãy tải `/diagnostics.txt` trước khi rút nguồn.

---

## Bản quyền & nguồn tham khảo

- Firmware tổng hợp phân phối theo giấy phép **GNU GPL-3.0-or-later** ([LICENSE](LICENSE)).
- Giữ nguyên thông báo bản quyền MIT của dự án nền tảng [ngxson/esp32-usb-to-airprint](https://github.com/ngxson/esp32-usb-to-airprint) ([LICENSE.upstream-MIT](LICENSE.upstream-MIT)).
- Phần CAPT/Hi-SCoA kế thừa từ [ValdikSS/captdriver](https://github.com/ValdikSS/captdriver/tree/val) (xem `components/capt/UPSTREAM.md`); phần JBIG/XQX/ZjStream tham chiếu `components/xqx/UPSTREAM.md` và `OpenPrinting/foo2zjs` (GPL-2.0-or-later); phần Brother Laser GDI (`components/brlaser/`) tham chiếu [pdewacht/brlaser](https://github.com/pdewacht/brlaser) / [Owl-Maintain/brlaser](https://github.com/Owl-Maintain/brlaser) (GPL-2.0-or-later, xem `components/brlaser/UPSTREAM.md`).
- Dự án độc lập, không liên kết hay được chứng nhận bởi Canon, HP, Brother hoặc Epson.
