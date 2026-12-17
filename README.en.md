# AirPrint ESP (ESP32-S3 N16R8)

**Language / Ngôn ngữ:** [Tiếng Việt](README.md) | **English**

Turn legacy USB printers (focused on **Canon LBP2900** plus 65 additional USB printer drivers) into a standalone wireless **AirPrint / IPP + RAW TCP `9100`** printer with a bilingual **EN | VI Obsidian Cyber Glass Web UI**, **13 paper sizes**, **custom NVS printer naming**, and **automatic GitHub OTA firmware updates** — running directly on an **ESP32-S3 N16R8** board with zero PC or Raspberry Pi required.

- **Author & Maintainer:** [Vũ Tuyển](https://www.facebook.com/TWFyaW9uMDAx)
- **Source & Releases:** https://github.com/marion001/ESP32s3_N16R8-AirPrint
- **⚡ 1-Click Browser Web Flasher (no software required):** https://marion001.github.io/ESP32s3_N16R8-AirPrint/
- **Linux / Armbian / Raspberry Pi / Docker Companion Edition** *(multi-printer CUPS + SANE/eSCL Scanner + USB OTG bridge)*: https://github.com/marion001/AirPrint-Linux-Server
- **Versioning Convention:** Release date (`DD/MM/YYYY`, with an optional `.rev` for same-day revisions). The current version is **`16/12/2026`**.

```text
  iOS / macOS / Windows / Android / Browser / POS
                │  Wi-Fi 2.4 GHz (mDNS + IPP :631 + RAW TCP :9100 + Web :80)
                ▼
     ┌─────────────────────────────┐
     │     ESP32-S3 N16R8          │  • 8 MB PSRAM: 2 MiB IPP read-ahead + band queue + page cache
     │     Dual-Core 0/1 Pipeline  │  • URF/PWG → Dither → CAPT / JBIG1 / brlaser / PCL → USB OTG
     │     GitHub Auto-OTA         │  • Auto-checks firmware/<brand>/<model>/version.json
     └─────────────────────────────┘
                │  USB OTG (Full-Speed + 5 V VBUS)
                ▼
         Canon LBP2900 / HP / Brother / Thermal (USB)
```

---

## Highlights

### 1. Bilingual **EN | VI Obsidian Cyber Glass** Web UI with Persistent Navigation
- Deep dark modern interface (`#070B14`) with frosted cyan–indigo glass cards; the **`.nav-glass` top navigation bar stays persistently visible** across every tab (`Printer`, `Files`, `Process`, `Wi-Fi`, `IP`, `OTA`, `Logs`) on both desktop and mobile.
- **Instant `EN | VI` language switcher** right in the navigation bar (saved in browser `localStorage`).
- **Automatic Scanner UI hiding** on print-only models such as **Canon LBP2900** (lazy-loaded browser chunk + zero scanner PSRAM allocation on ESP32).
- **Custom Printer Name saved in NVS (`Rename`):** persists across reboots and immediately updates **AirPrint / mDNS / IPP** names on the LAN without restarting — ideal when running multiple printers on the same network.

### 2. Browser Printing Tools & Universal **RAW TCP `9100` (JetDirect / AppSocket)**
- **Universal RAW TCP `9100` Print Server across all profiles** (with mDNS `_pdl-datastream._tcp` discovery): print directly from Windows **Standard TCP/IP Port 9100** using native vendor drivers or POS/label software (PCL5, Brother, HP, thermal printers). *(Safety guard: automatically rejected on bidirectional Canon CAPT printers — use IPP `:631` for CAPT.)*
- **Drag & Drop** PDF or images directly onto the Printer view for instant preview and printing.
- **Wireless Test Page:** generates a calibration sheet (margins, 8-step grayscale ramp, 7–18 pt font test) straight from the browser without pressing the physical BOOT button.
- **Manual Duplex Helper:** filter **All / Odd / Even** pages combined with **Reverse order** (print odd pages → flip stack → print reversed even pages).
- **N-up Multi-Page Layout:** `1`, `2`, or `4` pages per sheet with optional cut/frame borders and live preview.
- **Margin Presets** (*Standard / Narrow / Binding +8 mm*) and **Density & Contrast slider (`-30` → `+30`)** (keeps white backgrounds clean for faded scans/invoices).
- **One-Click Copy for IPP & RAW TCP `9100`** (`http://<IP>:631/ipp/print` & `<IP>:9100`), one-click **Restart ESP** button (`POST /api/reboot`), job stats, history filter, and automatic **4-sheet batching** with `pdf.js` memory cleanup for long documents.

### 3. **13 Paper Sizes** for Canon LBP2900 (CAPT Driver + AirPrint + Web UI)
- **8 Office Sizes:** `A4`, `A5`, `A6`, `B5 (JIS)`, `Letter`, `Legal`, `Executive`, `16K (PRC16K)`.
- **5 Envelopes & Index Cards:** `Envelope DL`, `Envelope C5`, `Envelope #10`, `Monarch`, `3×5" Index Card` *(`Env*` media automatically enables CAPT envelope fusing `media_type = 0x05`)*.
- Matches paper size by **both width and height** in the IPP layer so similar-length formats are never confused.

### 4. ESP32-S3 Hardware Optimizations for Canon LBP2900 (`04a9:2676`)
- **2 MiB IPP read-ahead buffer in PSRAM** absorbs Wi-Fi bursts smoothly while the printer feeds paper or receives large Windows packets.
- **Dual-core pipeline:** compresses Hi-SCoA bands into a 16-slot PSRAM queue in parallel with USB CAPT transmission (automatically falls back to sequential mode if internal RAM runs low).
- **Cached `BufLevel` tracking** across bands reduces unnecessary USB status polls.
- **Paper-out recovery & false paper-jam protection:** retains the compressed current page in PSRAM, waits up to **10 minutes** for paper reload, and resumes the exact interrupted page (up to 3 retries); requires two consecutive `GetExtendedStatus` confirmations before flagging a jam or open cover.

### 5. Automatic Over-the-Air (OTA) Updates from GitHub
- Pulls directly from GitHub `main` under `firmware/<brand>/<model>/`:
  - Canon LBP2900: `firmware/canon/lbp2900/version.json` + `firmware/canon/lbp2900/firmware.bin`
- Checks 35 seconds after Wi-Fi connect and every **6 hours** while idle, comparing `DD/MM/YYYY` dates (supports `.2`, `.3` same-day revisions).
- Verifies `profile`, `model`, `project_name`, `version`, and **SHA-256** before flashing the inactive OTA slot (`ota_0`/`ota_1`) and rebooting — preserves Wi-Fi, static IP, and printer name, with automatic **Bootloader Rollback** on failure.
- Manual check and auto-update toggle available at `/update`.

---

## Supported Printers & Prebuilt Firmware Downloads

This project currently bundles **66 drivers** (covering **145+ USB printer models**) organized into **6 firmware profiles**. Click any folder below to download the ready-to-flash 4-file set (`bootloader.bin`, `partitions.bin`, `ota_data_initial.bin`, `firmware.bin`) + `version.json` (no build toolchain required):

| Profile (`-e`) | Supported Printer Families | Drivers | Primary Protocol | Prebuilt Firmware & OTA Folder |
|---|---|---:|---|---|
| **`canon`** *(default)* | Canon Laser Shot / i-SENSYS CAPT (`LBP2900`, `3000`, `3300`, `3010–3150`, `6000/6018`, `6020`) | **8** *(14 models)* | CAPT / Hi-SCoA (13 paper sizes) | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) |
| **`hp`** | **HP LaserJet Pro ZjStream** (`P1102`, `P1102w`, `P1566`, `P1606dn`, `M1132`, `M1212nf`, `M12a`) & **HP XQX** (`P1006`, `P1005`, `P1007`, `P1008`, `P1505`, `M1005`, `M1120`) | **14** *(20+ models)* | ZjStream 1bpp *(no `.dl` needed)*, XQX / JBIG1 & RAW TCP `9100` | [firmware/hp/p1006/](firmware/hp/p1006/) |
| **`hp_p1008`** | HP LaserJet `P1008` *(dedicated experimental build)* | **1** | XQX / JBIG1 & RAW TCP `9100` | [firmware/hp/p1008/](firmware/hp/p1008/) |
| **`pixma`** | Canon PIXMA Color Inkjet & AIO (`MG`, `MP`, `MX`, `E`, `TS`, `iP`, `P200`) | **23** | BJL / BJRaster3 + eSCL Scanner | [firmware/canon/pixma/](firmware/canon/pixma/) |
| **`standard`** | **Brother Laser GDI (`brlaser`: HL-1110/1200/2130/L2300D/L2321D, DCP-1510/L2520D, MFC-L2700DW...)**, Standard Office Printers (HP, Kyocera, Ricoh, Lexmark, Pantum...) & Epson `LQ` dot-matrix | **13** *(35+ models)* | **Brother `brlaser`**, PCL 5, PostScript / BR-Script / KPDL, PCL 3/4, PWG-Raster, Epson ESC/P 24-pin & RAW TCP `9100` | [firmware/standard/generic/](firmware/standard/generic/) |
| **`thermal`** | Shipping Label, Industrial & Receipt Thermal Printers (Xprinter, Zebra, Brother QL, Godex, TSC, HPRT, Epson TM...) | **8** | TSPL/TSPL2, ZPL II, EPL2, CPCL, Godex EZPL, Brother QL, ESC/POS 80/58 mm & RAW TCP `9100` | [firmware/thermal/tspl-escpos/](firmware/thermal/tspl-escpos/) |

> **Quick-Flash Note:** All 6 profiles use the **exact same 4 flash offsets**: `0x0000` (`bootloader.bin`), `0x8000` (`partitions.bin`), `0xf000` (`ota_data_initial.bin`), and `0x20000` (`firmware.bin`). After the initial USB flash, future updates for that profile are delivered automatically over Wi-Fi OTA from GitHub.

### 1. Canon CAPT Monochrome Laser (`pio run -e canon` — 8 drivers / 14 models, 13 paper sizes)

| Driver ID | Printer Model | USB VID:PID | CAPT Engine | Firmware / OTA | Status |
|---|---|---|---|---|---|
| `canon-lbp2900` | **Canon LBP2900 / LBP2900B** | `04a9:2676` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Primary *(USB `04a9:2676` verified on hardware; extra paper sizes need physical feed tests)* |
| `canon-lbp3000` | **Canon LBP3000** | `04a9:266a` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp3300` | **Canon LBP3300** | `04a9:267e` | `lbp2900_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp3010` | **Canon LBP3010 / LBP3018 / LBP3050** | `04a9:26da` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp3100` | **Canon LBP3100 / LBP3108 / LBP3150** | `04a9:26db` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp3310` | **Canon LBP3310** | `04a9:26b9` | `lbp3010_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp6000` | **Canon LBP6000 / LBP6018** | `04a9:271a` | `lbp6000_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |
| `canon-lbp6020` | **Canon LBP6020 / LBP6020B** | `04a9:2771` | `lbp6000_ops` | [firmware/canon/lbp2900/](firmware/canon/lbp2900/) | Experimental *(compile-verified)* |

### 2. HP LaserJet ZjStream & XQX (`pio run -e hp` or `hp_p1008` — 14 drivers / 20+ models)

- **Prebuilt firmware:** [firmware/hp/p1006/](firmware/hp/p1006/) *(covers all 14 HP drivers: 7 ZjStream + 7 XQX)* or [firmware/hp/p1008/](firmware/hp/p1008/) *(dedicated P1008 build)*.

#### 2A. HP LaserJet Pro **ZjStream** (`foo2zjs -z2`, 600 dpi 1bpp — **NO `.dl` firmware upload required**)
- Firmware lives in onboard printer flash; supports **11 paper sizes**: `A4`, `Letter`, `Legal`, `B5 (JIS)`, `Executive`, `A5`, `A6`, `EnvDL`, `EnvC5`, `Env10`, `EnvMonarch`.
- **Important (HP Smart Install):** Out of the box, some P1102 / P1102w / P1566 / M1132 printers present a virtual CD-ROM drive (*HP Smart Install*) instead of USB Printer Class `07/01/02`. If ESP32 does not detect the printer over USB, plug it into a Windows PC **once** and run HP's official **`SIUtility.exe`** to **Disable Smart Install**. The setting persists permanently in the printer.

| Driver ID | Model & Regional Aliases | USB VID:PID | Protocol | Profile (`-e`) | Status |
|---|---|---|---|---|---|
| `hp-p1102` | **HP LaserJet Pro P1102** *(also `P1106`, `P1108`, `P1109`)* | `03f0:002a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-p1102w` | **HP LaserJet Pro P1102w** | `03f0:092a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-p1566` | **HP LaserJet Pro P1566** *(also `P1560`)* | `03f0:022a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-p1606dn` | **HP LaserJet Pro P1606dn** *(simplex)* | `03f0:032a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-m1132` | **HP LaserJet Pro M1132 MFP** *(also `M1136`, print only)* | `03f0:042a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-m1212nf` | **HP LaserJet Pro M1212nf MFP** *(also `M1214`, `M1217`, print only)* | `03f0:052a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |
| `hp-m12a` | **HP LaserJet Pro M12a / M12w** | `03f0:7d2a` | ZjStream (`-z2`) | `hp` | Experimental *(compile-verified)* |

#### 2B. HP LaserJet **XQX** (`foo2xqx`, 600 dpi 2bpp — upload `.dl` once at `/hp-firmware`)
- Supports **A4, Letter, A5, A6**. Public builds **never embed proprietary HP binary blobs** — simply open `http://<ESP-IP>/hp-firmware` once after flashing to upload your model's `.dl` file (cached in ESP flash):

| Driver ID | Model | USB VID:PID | Required `.dl` File | Profile (`-e`) | Status |
|---|---|---|---|---|---|
| `hp-p1006` | **HP LaserJet P1006** | `03f0:3e17` | `sihpP1006.dl` | `hp` | Supported *(A5/A6 need physical feed tests)* |
| `hp-p1005` | **HP LaserJet P1005** | `03f0:3d17` | `sihpP1005.dl` | `hp` | Experimental |
| `hp-p1007` | **HP LaserJet P1007** | `03f0:4817` | `sihpP1007.dl` | `hp` | Experimental |
| `hp-p1008` | **HP LaserJet P1008** | `03f0:4917` | `sihpP1008.dl` | `hp` / `hp_p1008` | Experimental |
| `hp-p1505` | **HP LaserJet P1505 / P1505n** | `03f0:3f17` | `sihpP1505.dl` | `hp` | Experimental |
| `hp-m1005` | **HP LaserJet M1005 MFP** | `03f0:3b17` | `sihpM1005.dl` | `hp` | Experimental |
| `hp-m1120` | **HP LaserJet M1120 / M1120n MFP** | `03f0:5617` | `sihpM1120.dl` | `hp` | Experimental |

### 3. Canon PIXMA Color Inkjet & AIO (`pio run -e pixma` — 23 models)

- **Prebuilt firmware:** [firmware/canon/pixma/](firmware/canon/pixma/)
- Color/mono BJL/BJRaster3 printing (300 & 600 dpi, A4 / Letter) + eSCL / Web Scan on multifunction models:
  - **MG series:** `MG2400`, `MG2500`, `MG2900`, `MG3000` (`04a9:176c/176d/1780/180b`, with scanner)
  - **MP series:** `MP230`, `MP250`, `MP270`, `MP280`, `MP490`, `MP493`, `MP495` (`175f/173a/173b/1746/173c/1757/1747`, with scanner)
  - **MX series:** `MX340`, `MX350`, `MX360`, `MX410`, `MX420` (`1741/1742/174d/174e/174f`, with scanner)
  - **E / TS series:** `E460`, `E470`, `E3100`, `TS3100` (`1788/180c/1828/1827`, with scanner)
  - **Print-only:** `iP2700`, `iP2800`, `P200` (matched via IEEE 1284 `MDL`)

### 4. Brother Laser GDI (`brlaser`), Standard Office & Dot-Matrix Printers (`pio run -e standard` — 13 drivers)

- **Prebuilt firmware:** [firmware/standard/generic/](firmware/standard/generic/) (7 paper sizes: `A4`, `Letter`, `Legal`, `B5`, `Executive`, `A5`, `A6`):
  - **Brother Laser GDI (`brlaser`, 600 dpi 1bpp, `1030m` RLE — experimental / compile-verified):**
    - `brother-hl-1110`: `HL-1110`, `HL-1111`, `HL-1112`, `HL-1118`
    - `brother-hl-1200`: `HL-1200`, `HL-1201`, `HL-1210W`, `HL-1211W`
    - `brother-hl-2130`: `HL-2030`, `HL-2130`, `HL-2140`, `HL-2240`, `HL-2240D`, `HL-2270DW`
    - `brother-hl-l2300d`: `HL-L2300D`, `HL-L2320D`, `HL-L2321D`, `HL-L2340DW`, `HL-L2360D`
    - `brother-dcp-1510`: `DCP-1510`, `DCP-1600`, `DCP-1601`, `DCP-1610W`, `DCP-7055`, `DCP-7065DN` *(print only)*
    - `brother-dcp-l2520d`: `DCP-L2500D`, `DCP-L2520D`, `DCP-L2520DW`, `DCP-L2540DW` *(print only)*
    - `brother-mfc-l2700d`: `MFC-7360N`, `MFC-7860DW`, `MFC-L2700D`, `MFC-L2700DN`, `MFC-L2700DW` *(print only)*
    - `brother-brlaser`: Generic fallback for other Brother GDI `HL-/DCP-/MFC-/FAX-` laser printers (does not conflict with Brother `QL-` label printers or Brother PCL5/BR-Script)
  - `generic-pcl5`: **PCL 5 / 5e / 5c** (300/600 dpi) — HP LaserJet `1320/P2015/P2055/M401/M402`, Brother, Ricoh, Kyocera, Lexmark, Pantum
  - `generic-postscript`: **PostScript Level 2 / BR-Script / KPDL** (300/600 dpi) — Brother `HL-L5000D/5100DN`, Kyocera `ECOSYS P2040/P2235`, HP/Xerox PS
  - `generic-pcl3`: **PCL 3 / PCL 4** (300 dpi) — Legacy HP DeskJet / LaserJet `III–2200`
  - `generic-pwg`: **IEEE PWG-Raster (`RaS2`) Driverless** (300/600 dpi) — modern USB printers advertising `CMD:PWG` / `URF`
  - `epson-escp24`: **Epson ESC/P 24-pin** (180×180 dpi) — **Epson `LQ-310`, `LQ-300+II`, `LQ-350`, `LQ-590`, `LQ-630`, `LQ-680`, `LQ-2190`**

### 5. Thermal Label & Receipt Printers (`pio run -e thermal` — 8 protocols)

- **Prebuilt firmware:** [firmware/thermal/tspl-escpos/](firmware/thermal/tspl-escpos/)
  - `thermal-tspl` (203 dpi): **Xprinter** `XP-420B/470B/490B/350B`, **Gprinter**, **HPRT** `N41/D45`, **TSC** `TTP-244/TE200`, **Rongta**
  - `thermal-zpl` (203 dpi): **Zebra** `ZD220/410/420/620`, `GK420/GX420/GC420`, **Honeywell** `PC42`
  - `thermal-epl2` (203 dpi): **Zebra / Eltron** `LP2844`, `TLP2844`, `LP2824`
  - `thermal-cpcl` (203 dpi): **Zebra** `QLn/ZQ/RW420`, **HPRT** `HM-A300`, **Bixolon** `SPP-R`
  - `thermal-ezpl` (203 dpi): **Godex** `G500/G300/EZ1100+/RT200/RT700`
  - `thermal-brother-ql` (300 dpi): **Brother** `QL-500/570/600/700/710W/800/810W/820NWB`
  - `thermal-escpos-80` & `thermal-escpos-58` (203 dpi): **Xprinter** `XP-80C/58IIH`, **Epson** `TM-T82/T88`, **Rongta** `RP80/RP58`, **Bixolon** `SRP-330/350`

### 6. Unsupported on ESP32-S3 & Linux Alternative

- Printers using proprietary **Canon UFR II / UFR II LT** (`LBP6030`, `LBP6230dn`, `MF4122`, `LBP121dn/151dw`), **PCL6 / PCL XL only**, or **Samsung SPL/QPDL** are not supported natively on ESP32-S3.
- **Need multi-printer support, USB scanning, or those drivers (Samsung `SpliX`, Canon `CARPS`/`UFR II`, Epson `ESC/P-R`, simultaneous USB + Wi-Fi)?** Use our companion project **[AirPrint-Linux-Server](https://github.com/marion001/AirPrint-Linux-Server)** on any Armbian TV Box, Raspberry Pi, Debian/Ubuntu PC, or Docker host.

---

## Hardware Requirements

| Component | Requirement |
|---|---|
| MCU Board | **ESP32-S3 N16R8** (16 MB QIO Flash, 8 MB Octal PSRAM) with separate UART and USB OTG ports |
| Power | Stable **5 V power supply** (use an external 5 V supply if PC USB power droops and triggers brownout during Wi-Fi init) |
| USB Cable | Data cable from ESP **USB OTG** port to printer USB-B (ensure 5 V VBUS is supplied on the OTG port / IN-OUT solder pad bridged) |
| Network | **2.4 GHz Wi-Fi** on the same LAN subnet (disable AP Isolation) |

---

## Quick Start in 3 Steps

### Step 1 — Build & Package (Optional — skip if using prebuilt `firmware/`)

Requirements: Python 3, Node.js 24 LTS, PlatformIO Core `6.2.0`.

```bash
# Build Canon LBP2900 profile
pio run -e canon

# Package firmware.bin, version.json, manifest.json & SHA256SUMS into firmware/canon/lbp2900/
python tools/package_firmware.py --env canon
```

*(Replace `canon` with `hp`, `hp_p1008`, `pixma`, `standard`, or `thermal`. Never commit `.env`, `src/local_config.h`, or `.bin` files containing Wi-Fi credentials.)*

### Step 2 — Initial Flash over UART / COM

#### ⚡ Option 1 (Recommended) — 1-Click Browser Web Flasher

- Open **[AirPrint ESP Web Flasher](https://marion001.github.io/ESP32s3_N16R8-AirPrint/)** in **Google Chrome** or **Microsoft Edge** on desktop.
- Select the firmware profile for your USB printer → connect ESP32-S3 over USB → click **Install Firmware** (flashes all 4 partitions automatically and launches **Improv Serial** Wi-Fi setup right in the browser).
- *(Repo maintainers: enable GitHub Pages under `Settings → Pages → Branch: main / Folder: /docs`.)*

#### Option 2 — Python Flasher (`tools/flash.py`)
```bash
python -m pip install esptool pyserial
python tools/flash.py --port COM20 --build-dir firmware/canon/lbp2900
```

#### Option B — Espressif `flash_download_tool` (Windows GUI, No Python Required)
1. Download the official **Espressif Flash Download Tool** (Windows):
   - **Direct download (ZIP):** [flash_download_tool.zip](https://dl.espressif.com/public/flash_download_tool.zip)
   - **Official Espressif page:** [espressif.com/en/support/download/other-tools](https://www.espressif.com/en/support/download/other-tools)
   - Extract the archive, run `flash_download_tool_*.exe`, and select **ChipType: `ESP32-S3`**, **WorkMode: `Develop`**, **LoadMode: `UART`**.
2. In **SPIDownload**, select and check ✅ all **4 `.bin` files** from your chosen `firmware/<brand>/<model>/` folder:

| Check | File | Flash Offset |
|---|---|---|
| ✅ | `bootloader.bin` | `0x0000` |
| ✅ | `partitions.bin` | `0x8000` |
| ✅ | `ota_data_initial.bin` | `0xf000` |
| ✅ | `firmware.bin` | `0x20000` |

3. Set **SPI SPEED:** `80MHz`, **SPI MODE:** `DIO`, check **`DoNotChgBin`**, select your **COM** port, **BAUD:** `921600` (or `115200` if sync fails), then click **START** *(hold `BOOT`, tap `RST`, release `BOOT` if stuck on `SYNC`)*. Press **`RST`** after `FINISH`.

### Step 3 — Wi-Fi Setup, Rename & Print

1. Power on ESP32-S3 and connect your phone/PC to open Wi-Fi **`AirPrint-ESP-XXXX`**.
2. Open **`http://192.168.4.1/setup`**, choose your 2.4 GHz Wi-Fi network, and save.
3. Open `http://<ESP-IP>/` in your browser:
   - Click **Rename** to assign a custom AirPrint/LAN name.
   - Click **Test Page** or drag & drop a PDF/image to print immediately.
   - **iOS / macOS:** Share → Print → select your AirPrint printer.
   - **Windows:** Copy `http://<ESP-IP>:631/ipp/print` and add via **Microsoft IPP Class Driver** (set a static IP at `/network` for reliability).

---

## On-Board Controls, Status LED & Admin Pages

### Button Controls (`BOOT` / `GPIO0` or external button on `GPIO4` to `GND`)

| Action | Condition | Function |
|---|---|---|
| **Single short press** | Idle | **Print test page** on mono/print-only models *(triggers scan on PIXMA AIO; wakes sleeping OLED first)* |
| **Double press** | Idle | **Print test page** on all models *(dry-run with CRC log if no printer attached)* |
| **Hold 2 seconds** | Printing / Scanning | **Cancel active job** immediately |
| **Hold 5 seconds** | Anytime | Open **`AirPrint-ESP-XXXX`** Wi-Fi setup portal (`http://192.168.4.1/setup`) & unlock **Reset Wi-Fi** for 2 minutes |
| **Hold 10 seconds** | Idle | **Reset IP config to DHCP** and reboot *(keeps saved Wi-Fi credentials)* |
| **Hold `BOOT` + tap `RST`** | Flashing | Enter manual **USB Download Mode** |

### WS2812 RGB Status LED (`GPIO48`)

| Color & Pattern | State | Meaning |
|---|---|---|
| **Solid Yellow** *(R=255, G=180)* | `LED_WAITING` | Waiting — no supported USB printer connected |
| **Solid Green** *(G=255)* | `LED_READY` | Printer detected and ready |
| **Steady Green Blink** *(250 ms)* | `LED_BUSY` | Printing document or test page |
| **5× Blue Flashes** *(150 ms)* | `Identify` | Response to **Blink LED** button on Web UI |
| **Rapid Red Blink** *(100 ms)* | `LED_ERROR` | Temporary test-page error |
| **5× Red Flashes → 2 s pause (loop)** | `LED_RECOVERY_REQUIRED` | **USB/CAPT protocol stall** — power-cycle the printer or replug the USB cable |

### Built-in Device Pages

| Path | Purpose |
|---|---|
| `/` | Main Obsidian Web UI (status, rename, drag-and-drop print, files & page processor) |
| `/setup` | Connect / change 2.4 GHz Wi-Fi, factory-reset Wi-Fi |
| `/network` | Switch between DHCP and Static IP |
| `/update` | Check GitHub `version.json`, toggle auto-OTA, install firmware over Wi-Fi |
| `/diagnostics` | Live logs, download `/diagnostics.txt` and crash core dumps |
| `/hp-firmware` | *(HP XQX profile only)* Upload model `.dl` bootstrap file once into flash |

---

## Extending to New Printers & Verification Scope

- See [docs/ADD-PRINTER.md](docs/ADD-PRINTER.md) for the full step-by-step guide to adding new USB printer drivers under `components/printers/`.
- **Verification Scope:** Real **ESP32-S3 N16R8** hardware has been verified for stable boot, Wi-Fi station/portal, Obsidian Cyber Glass Web UI, NVS custom naming, GitHub OTA metadata, and **USB enumeration of a physical Canon LBP2900 (`04a9:2676`, `CMD:CAPT`)**. Extended paper sizes, universal **RAW TCP `9100`**, and newly added drivers (`LBP3000–6020`, HP ZjStream `P1102–M12a`, **Brother `brlaser` (`HL-1110/1200/2130/L2300D`, `DCP-1510/L2520D`, `MFC-L2700D`)**, extended HP XQX, PCL3/PWG/ESC-P 24-pin, thermal printers) are compile-verified (`-Wall -Wextra -Werror`) across all profiles and remain experimental until validated on physical paper.

---

## License & Upstream Attribution

- Distributed under **GNU GPL-3.0-or-later** ([LICENSE](LICENSE)).
- Preserves MIT attribution of upstream [ngxson/esp32-usb-to-airprint](https://github.com/ngxson/esp32-usb-to-airprint) ([LICENSE.upstream-MIT](LICENSE.upstream-MIT)).
- CAPT / Hi-SCoA derives from [ValdikSS/captdriver](https://github.com/ValdikSS/captdriver/tree/val) (`components/capt/UPSTREAM.md`); JBIG / XQX / ZjStream references `components/xqx/UPSTREAM.md` and `OpenPrinting/foo2zjs` (GPL-2.0-or-later); Brother Laser GDI (`components/brlaser/`) derives from [pdewacht/brlaser](https://github.com/pdewacht/brlaser) / [Owl-Maintain/brlaser](https://github.com/Owl-Maintain/brlaser) (GPL-2.0-or-later, see `components/brlaser/UPSTREAM.md`).
- Independent open-source project — not affiliated with or endorsed by Canon, HP, Epson, Brother, or Apple.
