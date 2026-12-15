# Hướng dẫn tra cứu và tự tích hợp thêm máy in USB mới

Tài liệu này tổng hợp các kho driver mã nguồn mở uy tín trên mạng theo từng dòng máy in, đồng thời hướng dẫn từng bước để bạn tự khảo sát một máy in USB bất kỳ và tích hợp driver mới vào **AirPrint ESP** trên ESP32-S3 N16R8.

---

## 1. Danh mục nguồn driver mã nguồn mở theo hãng máy in

Trước khi tự viết driver từ đầu, hãy kiểm tra xem máy in của bạn đã có driver Linux/CUPS mã nguồn mở chưa. Các dự án dưới đây có mã C/C++ rõ ràng, phù hợp để nghiên cứu hoặc port sang ESP32-S3:

| Hãng / Nhóm máy in | Giao thức in | Kho mã nguồn mở tham khảo | Model tiêu biểu | Mức độ phù hợp với ESP32-S3 |
|---|---|---|---|---|
| **Canon Laser đời cũ** | CAPT / Hi-SCoA (2 chiều) | [ValdikSS/captdriver](https://github.com/ValdikSS/captdriver) · [agalakhov/captdriver](https://github.com/agalakhov/captdriver) · [mounaiban/captdriver](https://github.com/mounaiban/captdriver) | LBP1120, LBP1210, **LBP2900**, LBP3000, LBP3010/3018/3050, LBP3250, LBP3300, LBP6000/6018, LBP6200 | **Cao** — đã có nền `components/capt/` trong repo |
| **HP LaserJet đời cũ** | XQX / ZjStream + JBIG (một số cần nạp firmware `.dl`) | [OpenPrinting/foo2zjs](https://github.com/OpenPrinting/foo2zjs) | HP 1000, 1005, 1018, 1020, P1005, **P1006**, P1007, P1008, P1505, **P1102/P1102w**, P1566, P1606dn, M1132, M1212nf, M12a | **Đã tích hợp XQX & ZjStream `-z2`** — xem `components/printers/hp_p1006.c` |
| **Brother Laser đơn sắc** | PJL + nén dòng RLE/PackBits | [Owl-Maintain/brlaser](https://github.com/Owl-Maintain/brlaser) | HL-1110/1111, HL-1200/1201/1211, HL-2030, HL-2140, HL-2240D, HL-L2320D/L2321D, DCP-1510/1600/1610/L2520D, MFC-7360N/L2700D | **Rất cao** — giao thức 1 chiều gọn nhẹ, ít RAM, không cần nạp firmware máy in |
| **Samsung / Xerox / HP Laser 10x** | SPL2 / SPLc / QPDL | [OpenPrinting/splix](https://github.com/OpenPrinting/splix) · `foo2qpdl` trong `foo2zjs` | Samsung ML-1640, ML-1660/1666, ML-1670, ML-1860/1865, ML-2010, ML-2160, ML-2525, SCX-3200/4300, Xerox Phaser 3117/3120 | **Trung bình – Cao** — mã C++ gọn, cần port phần nén JBIG/RLE |
| **Epson phun màu** | ESC/P-R (nhận JPEG/raster) | [OpenPrinting/epson-inkjet-printer-escpr](https://github.com/OpenPrinting/epson-inkjet-printer-escpr) · [Gutenprint](https://gimp-print.sourceforge.io/) | Epson EcoTank L-series, Stylus, WorkForce cổng USB | **Cao** — ESC/P-R có thể gửi JPEG (dùng sẵn `components/scanner/jpeg_enc.c`) hoặc raster đơn giản |
| **Canon PIXMA phun màu** | BJL / BJRaster3 / IVEC | [Gutenprint](https://gimp-print.sourceforge.io/) (`print-canon.c`) | MG2400/2500/2900/3000, MP230/250/270/280, iP2700/2800, E460/470… | **Có sẵn** — xem `components/printers/canon_pixma.c` |
| **Máy in doanh nghiệp chuẩn** | PCL5 / PCL5e / PostScript | Chuẩn mở PCL5 / PS (tài liệu HP / Adobe) | HP LaserJet 1320, P2015, P2055, M401, nhiều máy Kyocera / Ricoh / Brother có PCL5 | **Có sẵn** — thử trực tiếp profile `standard` (`standard_mono.c`) |
| **Máy in nhiệt / hóa đơn / vận đơn** | ESC/POS, TSPL, CPCL, ZPL | Tài liệu chuẩn hãng (Epson ESC/POS, TSC TSPL, Zebra ZPL) | Xprinter, Rongta, HPRT, Zebra, máy in đơn TMĐT 80 mm / A6 | **Rất cao** — chỉ cần đẩy raster 1-bit theo từng dòng |
| **Nguồn tổng hợp thêm** | Nhiều giao thức đời cũ | [OpenPrinting/legacy-drivers](https://github.com/OpenPrinting) · [OpenPrinting Database](https://www.openprinting.org/printers) | Ricoh SP (`foo2ddst`), Konica Minolta (`foo2lava`), Oki (`foo2hiperc`), Canon LBP6030 (`juliusneu/lbp6030-printer-app`) | Tùy từng model |

### Những dòng máy khó hoặc chưa khuyến nghị tự tích hợp trên ESP32-S3
- **Máy chỉ có UFR II / UFR II LT** (ví dụ Canon LBP6030, LBP6230dn, LBP121dn/122dw): giao thức USB đóng, chưa có đặc tả đầy đủ (xem ghi chú thực tế tại [docs/LBP6030.md](LBP6030.md)).
- **Máy chỉ có PCL6 / PCL XL** hoặc **GDI đóng hoàn toàn** không có driver Linux mở: cần phân tích gói USB (reverse-engineering) thủ công rất tốn thời gian.
- **Máy đã có sẵn Wi-Fi / LAN hoạt động tốt:** không cần thêm ESP32-S3.
- **Mẹo nhanh nếu có sẵn Armbian / Raspberry Pi / PC Linux:** Thay vì phải port driver C vào RAM hạn chế của ESP32-S3, bạn có thể dùng trực tiếp **[AirPrint-Linux-Server](https://github.com/marion001/AirPrint-Linux-Server)** (cài sẵn CUPS + `captdriver`, `foo2zjs`, `brlaser`, `SpliX`, `Gutenprint`, `ESC/P-R` + Web UI Obsidian).

### Canon PIXMA G1010 (USB `04a9:183c`)

Firmware PIXMA hiện chưa có driver AirPrint cho G1010. Việc đăng ký VID/PID với profile iP2700, MG2500 hoặc E3100 làm giao diện báo sẵn sàng, nhưng bản thử trong issue vẫn không kéo giấy và không nhận được phản hồi cho `StartJob`, `ModeShift` hay `EndJob`. Dòng `ESP_OK` trong ảnh xác nhận phía ESP đã gửi xong dữ liệu USB. [Issue #1](https://github.com/marion001/ESP32s3_N16R8-AirPrint/issues/1)

Trên Linux, đã có báo cáo in được bằng CUPS với model **Canon PIXMA G1000** của Gutenprint, nối máy in trực tiếp qua USB. Profile G1000 đó dùng bảng cấu hình mực riêng và lệnh `ESC (t` mở rộng ở cả 300 và 600 dpi cho giấy thường. Đây là dữ liệu tham chiếu để triển khai bộ mã hóa và đối chiếu đầu ra. [Báo cáo in qua CUPS](https://askubuntu.com/questions/1261887/canon-g1010-driver-installation-on-ubuntu-20-04/1294113) · [Bảng chế độ G1000 trong Gutenprint](https://github.com/echiu64/gutenprint/blob/master/src/main/canon-modes.h)

Để xác nhận luồng dữ liệu cho đúng G1010, có thể đối chiếu với bản ghi USBPcap/Wireshark từ một lệnh in A4 giấy thường thành công qua USB. Bản ghi cần có descriptor USB và cả hai chiều bulk IN/OUT từ trước khi gửi lệnh tới khi máy nhả giấy. Nên dùng trang thử không chứa thông tin riêng tư.

---

## 2. Quy trình 6 bước tự khảo sát và tích hợp máy in mới

### Bước 1 — Lấy thông tin USB và IEEE 1284 Device ID của máy in

Bạn cần biết 4 thông số gốc của máy in:
1. **USB `VID:PID`** (ví dụ Canon LBP2900 là `04a9:2676`, Brother thường có VID `04f9`, HP `03f0`, Epson `04b8`, Samsung `04e8`).
2. **Interface & Endpoint:** giao diện lớp máy in (`bInterfaceClass = 0x07`, `SubClass = 0x01`), địa chỉ Bulk OUT (và Bulk IN nếu cần giao tiếp 2 chiều).
3. **Chuỗi IEEE 1284 Device ID:** chứa các trường cực kỳ quan trọng:
   - `MFG:` (hãng sản xuất)
   - `MDL:` (tên model chính xác)
   - `CMD:` (tập lệnh máy in hiểu được, ví dụ `PCL5E`, `POSTSCRIPT`, `CAPT`, `ZJS`, `SPL`, `ESCPR`, `HBP`…).

**Cách đọc nhanh các thông số này:**
- **Cách 1 (dùng ngay ESP32-S3):** nạp bản `esp32s3` hoặc `standard`, cắm máy in vào cổng **USB OTG**, mở `http://<IP-ESP>/diagnostics.txt` — log USB của ESP sẽ tự in ra `VID:PID`, danh sách endpoint và chuỗi IEEE 1284 ID.
- **Cách 2 (trên Linux):**
  ```bash
  lsusb -v -d <VID>:<PID>
  lpinfo -l -v
  ```
- **Cách 3 (trên Windows):** mở **Device Manager → Universal Serial Bus controllers / Print queues → Properties → Details → Hardware Ids** để lấy `VID_xxxx&PID_xxxx`.

---

### Bước 2 — Đối chiếu tập lệnh (`CMD:`) để chọn hướng tích hợp

- Nếu `CMD:` có **`PCL` / `PCL5` / `PCL5E` / `POSTSCRIPT` / `PS`**: bạn **chưa cần viết code mới** — hãy biên dịch và thử ngay profile `standard` (`pio run -e standard`).
- Nếu máy thuộc **23 dòng PIXMA** hoặc cùng họ BJL của Gutenprint: chỉ cần thêm 1 dòng khai báo model vào `components/printers/canon_pixma.c` và `printers.c`.
- Nếu máy thuộc họ **HP XQX** (như P1005/P1007/P1008/P1505): có thể tái sử dụng bộ nén JBIG trong `components/xqx/` và cấu trúc của `components/printers/hp_p1006.c` (kiểm tra kỹ bảng thông số PPD và file khởi động `.dl` tương ứng).
- Nếu máy thuộc họ **Brother (brlaser)**, **Samsung (SpliX)**, **HP 1018/1020 (ZjStream)**, **Epson ESC/P-R**, hoặc **nhiệt ESC/POS / TSPL**: viết một driver mới triển khai giao diện `printer_driver_t` (xem Bước 5).

---

### Bước 3 — Kiểm tra các yêu cầu phần cứng đặc thù

Trước khi code, hãy trả lời 5 câu hỏi sau (tra trong file PPD và mã nguồn driver Linux upstream):
1. **Có cần nạp firmware khởi động không?** (Ví dụ HP 1018/1020/P1005/P1006 cần gửi file `.dl` qua Bulk OUT mỗi khi máy in bật nguồn nguội).
2. **Giao tiếp 1 chiều hay 2 chiều?**
   - 1 chiều (như `brlaser`, `PCL5`, `PostScript`, `ESC/POS`, `foo2xqx`): chỉ cần gọi `io->write()` và `io->flush()`.
   - 2 chiều (như `CAPT`): cần đọc phản hồi qua `io->read()` và xử lý timeout, tránh treo USB.
3. **Độ phân giải gốc và định dạng pixel?** (Đen trắng 1-bit 300/600 dpi, 2-bit 1200×600, hay màu RGB/CMYK).
4. **Lề không in được (margins) và kích thước vùng ảnh (`line_size`, `num_lines`)?**
   - Kiểm tra xem `line_size` có phải là bội số của 8 bit / 32 bit / 64 pixel hay không.
5. **Bộ nhớ RAM trên ESP32-S3:**
   - **Luôn cấp phát buffer lớn (> 4 KB) trong PSRAM** (`heap_caps_malloc_prefer(..., MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_DEFAULT)`) để chừa RAM nội cho Wi-Fi, lwIP và stack FreeRTOS.
   - Ưu tiên xử lý cuốn chiếu theo **dòng (line)** hoặc **dải (band 64–128 dòng)** thay vì giữ cả trang không nén trong RAM.

---

### Bước 4 — Thu mẫu dữ liệu in chuẩn để kiểm chứng

Để chắc chắn code C của bạn phát ra **đúng từng byte** như máy in mong đợi, luôn tạo một file tham chiếu trên PC trước khi thử trên ESP32:

- **Từ driver Linux mở (khuyên dùng):** biên dịch driver gốc (`brlaser`, `foo2zjs`, `splix`, `captdriver`…) trên Linux/WSL, in 1 trang mẫu A4 thành file `.prn`, rồi viết script so sánh đầu ra của driver bạn viết với file `.prn` đó.
- **Từ driver Windows gốc (khi không rõ lệnh khởi tạo):** cài **Wireshark + USBPcap** trên Windows, chọn cổng USB máy in, in 1 trang đơn giản (ví dụ 1 hình chữ nhật đen trên nền trắng), lọc các gói `USB_BULK` OUT/IN để xem chuỗi header bắt đầu job, header trang và footer kết thúc job.

---

### Bước 5 — Cách thêm driver mới vào mã nguồn AirPrint ESP

Kiến trúc dự án tách hoàn toàn máy chủ AirPrint/IPP (`components/airprint/`) khỏi từng dòng máy in thông qua giao diện `printer_driver_t` trong [components/airprint/include/printer_driver.h](../components/airprint/include/printer_driver.h).

#### 5.1. Tạo file driver mới `components/printers/<ten_may>.c`

Nếu máy in là **laser đơn sắc 1-bit**, bạn có thể tái sử dụng ngay hàm dither/đóng gói bit tối ưu sẵn trong `components/printers/mono_raster.h` (`mono_pack`). Bộ khung tối thiểu của một driver:

```c
#include "printer_driver.h"
#include "mono_raster.h"
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

typedef struct {
    printer_io_t io;
    int dpi;
    int paper;
    int width, height, bpp;
    uint8_t *line_buf;
} my_job_t;

static void *bulk_alloc(size_t n) {
#ifdef ESP_PLATFORM
    return heap_caps_malloc_prefer(n, 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT, MALLOC_CAP_DEFAULT);
#else
    return malloc(n);
#endif
}

static void *job_begin(const printer_driver_t *d, const printer_io_t *io, int dpi, int paper) {
    my_job_t *j = calloc(1, sizeof(*j));
    if (!j) return NULL;
    j->io = *io; j->dpi = dpi; j->paper = paper;
    // TODO: Gửi header bắt đầu job (ví dụ PJL / ESC) qua j->io.write(...)
    return j;
}

static int page_begin(void *ctx, int src_w, int src_h, int bytes_pp) {
    my_job_t *j = ctx;
    j->width = src_w; j->height = src_h; j->bpp = bytes_pp;
    // TODO: Cấp phát buffer dòng/band bằng bulk_alloc() và gửi header đầu trang
    return 0;
}

static int page_line(void *ctx, int y, const uint8_t *px) {
    my_job_t *j = ctx;
    // px == NULL nghĩa là dòng trắng hoàn toàn
    // TODO: Dùng mono_pack() chuyển px -> 1-bit, nén (RLE/PackBits/JBIG) rồi gửi qua j->io.write()
    return 0;
}

static int page_end(void *ctx) {
    my_job_t *j = ctx;
    // TODO: Gửi lệnh kết thúc trang / đẩy giấy và gọi j->io.flush(j->io.ctx)
    return 0;
}

static int job_end(void *ctx) {
    my_job_t *j = ctx;
    // TODO: Gửi footer kết thúc job, flush, giải phóng bộ nhớ
    free(j->line_buf);
    free(j);
    return 0;
}

static const printer_paper_t papers[] = {
    {"A4",     "iso_a4_210x297mm", 21000, 29700},
    {"Letter", "na_letter_8.5x11in", 21590, 27940},
};

const printer_driver_t my_printer_driver = {
    .id = "my-printer",
    .make_model = "Brand Model",
    .usb_mfg = "Brand",
    .usb_mdl = "Model",
    .usb_vid = 0x04f9,              // Thay bằng VID thực tế (0 nếu khớp theo tên MDL)
    .usb_pid = 0x0000,              // Thay bằng PID thực tế
    .color = false,
    .scanner = false,
    .resolutions = {300, 600},      // Phần tử cuối là độ phân giải mặc định
    .nresolutions = 2,
    .papers = papers,               // Phần tử đầu là khổ giấy mặc định
    .npapers = 2,
    .margin_left = 420, .margin_right = 420,
    .margin_top = 420,  .margin_bottom = 420,
    .job_begin = job_begin,
    .page_begin = page_begin,
    .page_line = page_line,
    .page_end = page_end,
    .job_end = job_end,
};
```

#### 5.2. Danh sách các file cần đăng ký khi thêm driver mới

1. **`components/printers/printers.c`**: khai báo `extern const printer_driver_t my_printer_driver;` và thêm `&my_printer_driver` vào mảng `printer_drivers[]`.
2. **`components/printers/CMakeLists.txt`**: thêm file `.c` mới vào `SRCS` (và `REQUIRES` nếu tạo thêm component codec riêng trong `components/`).
3. **`host/Makefile`**: thêm file `.c` vào danh sách `PRINTERS` để biên dịch và kiểm thử nhanh ngay trên máy tính mà chưa cần nạp ESP.
4. *(Tùy chọn — nếu muốn tách thành một profile build riêng như `canon` / `hp`):*
   - `CMakeLists.txt`: thêm nhánh `elseif(PRINTSERVER_PROFILE STREQUAL "ten_profile")` cùng `add_compile_definitions(...)` và `project(airprint_ten_profile)`.
   - `platformio.ini`: thêm mục `[env:ten_profile]`.
   - `src/brand.h`, `src/print_job.c`, `src/airprint_esp.c`: thêm nhánh chọn `APP_PROFILE`, driver mặc định và UUID mDNS.
   - `tools/package_firmware.py`: thêm tên hiển thị vào `PROFILE_NAMES`.

---

### Bước 6 — Kiểm thử an toàn theo 3 tầng

1. **Tầng 1 — Kiểm thử trên máy tính (Host / Native):**
   - Viết bài test nhỏ tương tự `host/capt_host.c` hoặc `host/hp_host.c` để xuất luồng byte của 2 trang A4/Letter, đối chiếu với công cụ giải mã hoặc file `.prn` từ driver Linux gốc.
   - Chạy với AddressSanitizer / UBSan (`ASAN_OPTIONS=detect_leaks=0`) và kiểm đếm `malloc`/`free` sau nhiều trang để chắc chắn không rò rỉ bộ nhớ.
   - Chạy thử `PRINTER_DRIVER=my-printer host/airprint_host` và gửi bản in từ điện thoại/trình duyệt vào máy tính để kiểm tra toàn luồng IPP → URF → `.prn`.
2. **Tầng 2 — Biên dịch cho ESP32-S3:**
   ```bash
   pio run -e <profile>
   python tools/package_firmware.py --env <profile> --out firmware/<profile>
   ```
   Kiểm tra không có cảnh báo biên dịch và RAM tĩnh vẫn ở mức an toàn.
3. **Tầng 3 — Thử trên máy in thật (theo đúng trình tự):**
   - Cắm máy in vào USB OTG, mở `/diagnostics.txt` xác nhận nhận đúng `VID:PID` và chọn đúng driver.
   - Nhấn nút **BOOT** 1 lần để in trang kiểm tra; kiểm tra hướng giấy, lề, độ đậm và máy có đẩy giấy ra sạch không.
   - In PDF 1 trang → 2 trang liên tiếp → 5–10 trang; theo dõi `Internal RAM lowest` và `PSRAM lowest` trong `/diagnostics.txt`.
   - Thử tắt/bật nguồn máy in, rút/cắm cáp USB, hủy lệnh giữa chừng và tình huống hết giấy.

---

## 3. Lưu ý về giấy phép khi tích hợp mã nguồn mở

- Nhiều driver Linux (như `captdriver`, `brlaser`, `foo2zjs`, `splix`, `Gutenprint`) phát hành theo **GPL-2.0 / GPL-3.0**.
- Khi sao chép hoặc chuyển thể mã từ dự án nào, hãy đặt mã bên thứ ba vào thư mục riêng (ví dụ `components/<codec>/vendor/`), **giữ nguyên header bản quyền tác giả gốc**, ghi rõ nguồn repo + mã commit trong `UPSTREAM.md`, và đảm bảo giấy phép tổng hợp tương thích (**GPL-3.0-or-later**).
- Không nhúng file firmware độc quyền của hãng sản xuất vào kho mã nguồn công khai nếu giấy phép của hãng không cho phép phân phối lại.
