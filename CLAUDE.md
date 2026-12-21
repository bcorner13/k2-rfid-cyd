# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

Standalone RFID programmer for Creality K2 Plus CFS (Creality Filament System). ESP32-S3 firmware using Arduino framework, LVGL 9 UI, LovyanGFX display driver, and PN532 RFID reader/writer for MIFARE Classic 1K tags.

**Target board:** Makerfabs MaTouch ESP32-S3 Parallel TFT 4.3" (SKU: E32S3RGB43) — 800×480 IPS RGB LCD, GT911 capacitive touch, PCF8563 RTC onboard, Mabee I2C + GPIO connectors (Grove HY2.0-4P compatible). No CH422G expander. [Product page](https://www.makerfabs.com/esp32-s3-parallel-tft-with-touch-4-3-inch.html) | [GitHub](https://github.com/Makerfabs/ESP32-S3-Parallel-TFT-with-Touch-4.3inch)

> **Previous board (retired):** Waveshare ESP32-S3 Touch LCD 4.3" — abandoned due to CH422G I2C address collision (occupies 0x20–0x27/0x30–0x3F, including PN532's hardwired 0x24). No usable I2C path to PN532 without board surgery. See `docs/CHECKPOINT.md` for full diagnosis.

## Build Commands

```bash
pio run                          # Build (default env: matouch_s3_43)
pio run -t upload                # Build and flash via UART USB-C port
pio run -t uploadfs              # Upload LittleFS filesystem image
pio run -e matouch_s3_43         # Build for explicit environment
pio device monitor               # Serial monitor (115200 baud)
pio test -e native               # Host unit tests for pure logic (Spoolman parsing)
```

Build requires C++17. Full builds may take 2+ minutes due to linking. The board has two USB-C ports — use the **UART** port for upload/monitor.

## Git workflow

**Gitflow, enforced by CI.** Feature branches start from `develop` and return to `develop` by PR. `main` takes PRs from `develop` only (`.github/workflows/restrict-main-source.yml` plus branch protection, check `check-source-branch`). `develop` and `main` don't allow force-pushes. Never stack a feature on another feature branch, never push to `main`, and run the secrets / LAN-details scan as its own step before any push.

## Environment / access

**This repo is public. Never commit IPs, hostnames, MAC addresses, serial-port paths or login details.** This install's specifics live in **`CLAUDE.local.md`** (gitignored, loaded automatically). Read it before touching the printer, Spoolman or the board. Setup steps for a new install, plus a template for that file: **`docs/setup.md`**.

- **Spoolman:** tested against v0.27.1, SQLite, no auth, plain HTTP on `:7912`. The SpoolmanDB external catalog is at `GET /external/filament` (~9.4k entries). If the Spoolman host is also the LAN's DNS server, `.lan` names stop resolving while it is down: test by IP before concluding anything else is wrong.
- **K2 Plus:** Wi-Fi. Use a router DHCP reservation, which only takes effect after the printer reconnects. If it's unreachable, scan the subnet for port 7125 (`docs/setup.md`).
  - **Moonraker** on `:7125`, no auth. `GET /printer/objects/query?box&filament_rack&print_stats` returns the CFS state per box `T1..T4` (`material_type[]`, `color_value[]`, `vender[]`, `remain_len[]`, `sn`, `uuid`) and the external rack (`filament_rack.vender` = the raw 40-char tag payload string). Read-only queries are safe during a print; don't send gcode while `print_stats.state == printing`.
  - `box.Tn.measuring_wheel` = per-box filament odometer (~mm, negative = feed). Moonraker file API (read-only GET) serves `config/box.cfg` and `logs/klippy.log*`. The daily logs are ~115 MB, so stream them through `grep`.
  - Creality web UI on `:4408`. SSH on `:22` (login details: `CLAUDE.local.md`).

## Architecture

### Boot sequence (main.cpp)
`setup()`: Serial → `lvgl_display_init()` (splash) → `sdStorage.mount()` → `filamentDB.init()` (SD, else LittleFS JSON) → `network.init()` → `sysState.init()` → `config.init()` → `ui.init()` → `loop()`: `lv_tick_inc()` + `lv_timer_handler()` + `network.process()` + `rfid_task()`.

WiFi, RFID (Auto-Read), and sound (GPIO19) are fully active and integrated into the boot sequence and main loop.

### Module map

| Module | Files | Role |
|--------|-------|------|
| **Display** | `src/lvgl_display.cpp`, `include/LGFX_Config.h` | LovyanGFX + LVGL 9 display/touch driver init |
| **FilamentDB** | `src/filament_db.cpp`, `include/filament_db.h` | Loads `material_database.json` (SD card copy if present, else LittleFS; `include/material_db_store.h`) into `std::vector<FilamentProfile>` cache, plus compiled-in local brands (`data/local_materials.json` → `include/bundled_local_materials.h`, `include/local_materials.h`); provides dropdown option strings |
| **SpoolData** | `include/spool_data.h` | CFS tag payload model; constructs from `FilamentProfile` (write path) or raw tag string (read path); 5-char material ID on-tag (e.g. `01001`, `E1001`); maps material codes to marketing names (e.g., Hyper PLA) |
| **RFID** | `src/rfid_driver.cpp`, `include/rfid_driver.h` | PN532 driver; Key A derivation from UID; `readCFSTag()`/`writeCFSTag()` |
| **UIManager** | `src/ui/ui_manager.cpp` | Screen management, event handling, `currentSpool`, color picker, `updateDashboardFromSpool()` |
| **Screens** | `src/ui/screens/screen_*.cpp` | Main (Inventory button), Library (4-column grid), Settings (Raw Log), Inventory, Spool Detail |
| **Config** | `src/config_manager.cpp` | Persistent config (beep, WiFi, Spoolman URL, printer address) via LittleFS `config.json` |
| **Connections** | `src/ui/screens/screen_address_edit.cpp`, `src/connection_test.cpp`, `include/address_text.h` | Settings → Connections: edit + Test the Spoolman URL / printer address on the device. Test runs on its own task. Tidying and result wording are host-tested |
| **Network** | `src/network_manager.cpp` | WiFiManager portal, filament DB updates |
| **State** | `src/system_state.cpp` | SystemState/SystemEvent enums with StateMachine transitions |
| **Battery** | `src/battery_gauge.cpp`, `include/battery_gauge.h`, `include/battery_logic.h` | Optional MAX17048 fuel gauge (I2C 0x36), polled every 5 s from `loop()`, shown in the main status bar. Direct register reads (no reset). Classification is host-testable. Spec: `docs/hardware/battery-fuel-gauge.md` |
| **Spoolman** | `src/spoolman_client.cpp`, `include/spoolman_client.h`, `include/spoolman_parse.h` | Read-only lookup by tag UID on its own FreeRTOS task; results polled from `loop()`. Parsing is host-testable |

### Data flow
1. **Startup:** SD (else LittleFS) → FilamentDB parses JSON → cache of `FilamentProfile`
2. **Library pick:** Grid tap → `FilamentProfile` → `SpoolData(profile)` → `ui.currentSpool` → `updateDashboardFromSpool()`
3. **Auto-Read tag:** Background `rfid_task()` detects tag → `rfid.readCFSTag(spool)` → `updateDashboardFromSpool()` → status "Tag Read OK"
4. **Write tag:** Write button → `rfid.writeCFSTag(ui.currentSpool)` → status feedback
5. **Inventory:** Scan Tag button performs manual read and reconciliation with inventory JSON.

### Global instances
`filamentDB`, `rfid`, `ui`, `config`, `sysState`, `network` — declared as extern globals, instantiated in their respective .cpp files.

## Data Formats

### Material database (`data/material_database.json` → LittleFS `/material_database.json`; Update DB → SD `/material_database.json`)
Update DB writes the merged DB to the SD card when one is mounted (the RGB panel slid diagonally during the 430 KB LittleFS write, inferred to be a PSRAM stall; SD write 0.6 s vs 5.8 s, 2026-11-25), and the SD copy then wins at boot. **So after an `uploadfs` of a new `data/material_database.json`, the SD copy still shadows it**: delete `/material_database.json` from the card, or press Update DB (which merges into the SD copy). The repo's product colours also reach the board through `include/bundled_colors.h` (`scripts/gen_bundled_colors.py`).
JSON with `result.list[]` array. Each entry has `base.{id, brand, name, meterialType, colors[]}` and `kvParam.{nozzle_temperature, hot_plate_temp}`. Note: upstream field is `meterialType` (typo). Parsed by `FilamentDB` with ArduinoJson v7 into `std::vector<FilamentProfile>` cache.

### Local materials (`data/local_materials.json` → `include/bundled_local_materials.h`)
Brands Creality doesn't catalogue (Hatchbox, SUNLU, GEEETECH). The printer has no ID for them: with a Hatchbox preset in a CFS slot it stores the Generic ID (`000003`, measured 2026-12-11). Each entry has its own `base.id` (e.g. `HB001`, used for device-side lookups such as the colour picker) and a `base.tagId` (a main-DB id, e.g. `00003`), which is what `SpoolData` writes to the tag (`getMaterialId()` = tag, `getProfileId()` = DB entry). Appended to the in-memory DB on every load; Update DB never sees them. Compiled in rather than a LittleFS file because `uploadfs` wipes `config.json`. How-to for builders: `docs/adding-filaments.md`. After editing the JSON run `python3 scripts/gen_local_materials.py` (it refuses an id clash or a tagId that isn't a main-DB id). Design: `docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md`.

### CFS tag payload (SpoolData string)
Fixed-length ASCII string (34+ chars) written to MIFARE Classic 1K via PN532:

| Pos | Len | Field |
|-----|-----|-------|
| 0-4 | 5 | Date code |
| 5-8 | 4 | Vendor ID (`0276` = Creality) |
| 9-10 | 2 | Batch |
| 11 | 1 | Separator (`1`) |
| 12-16 | 5 | Material ID from `material_database.json` `base.id` (e.g. `01001` Hyper PLA; can be alphanumeric, `E1001`) |
| 17 | 1 | Color prefix (`0`) |
| 18-23 | 6 | Color hex RGB |
| 24-27 | 4 | Length in mm (weight conversion: `len = 330 * weight_g / 1000`) |
| 28-33 | 6 | Serial number |

Entire string uppercased. Brand and filament name are **not stored** on tag. `SpoolData` in `include/spool_data.h` handles both construction paths (from `FilamentProfile` for writes, from raw string for reads).

### RFID sector layout (MIFARE Classic 1K)
Sectors 0-15, 4 blocks/sector, 16 bytes/block. **The K2 uses sector 1 only** (verified on a real spool 2026-10-28): blocks 4-6 = the CFS payload string, AES-128-ECB encrypted with `D_KEY`; block 7 trailer Key A = Key B = key derived from the UID. Blank tags use `FF×6` with factory access bits `FF 07 80`. Write design: `docs/rfid/cfs-tag-write-design.md`.

The project's own extension (sector 5 init weight, 6-8 mirrors, 15 CRC, v2 sectors 10-13 via `readTag`/`writeTag`) is **not** part of the Creality format. `docs/rfid/creality-k2plus-rfid-spec.md` ("K2PF" magic) does not match real tags. `writeTag()` writes block 4 and would destroy a CFS payload.

### App config (`config.json` on LittleFS)
JSON with `beep_enabled`, WiFi SSID. Managed by `ConfigManager`.

## Key Conventions

- Headers in `include/`, implementations in `src/` (mirrored directory structure including `ui/screens/` and `ui/widgets/`)
- Doxygen `@file`/`@brief` doc blocks in key headers and `main.cpp`
- LVGL 9 API (not v8) — use `lv_obj_*` functions, flex/grid layouts
- LovyanGFX configured in `include/LGFX_Config.h` — pin assignments target MaTouch; no CH422G expander
- LVGL configuration in `include/lv_conf.h`
- Custom board definition in `boards/matouch_s3_43.json`
- ArduinoJson v7 used for JSON parsing (uses PSRAM when available)
- The tag carries the 5-char material **ID** (`base.id`), not the type name. The display name/type is resolved against the material DB
- CFS tag format: `docs/rfid/cfs-tag-write-design.md` (measured). `creality-k2plus-rfid-spec.md` is historical and inaccurate.

## Hardware Notes (MaTouch ESP32-S3 4.3")

> **Board in use: V3.1** (confirmed from PCB front silkscreen, 2026-03-10). Version number is printed near the Makerfabs logo. V3.1 adds an onboard SPK connector for a small speaker. GPIO pin assignments for I2C, GPIO, and display are the same as V1.3/V2.0. Audio/backlight behaviour for V3.1 TBD — treat as V2.0 (`-DBOARD_MATOUCH_V2`) until confirmed.

- **I2C bus:** GPIO17 (SDA) / GPIO18 (SCL) — shared between GT911 touch, PCF8563 RTC, Mabee I2C port, and PN532. No address conflicts: GT911=0x5D, PCF8563=0x51, PN532=0x24, MAX17048 fuel gauge=0x36 (optional). Wired as a chain through the gauge: PN532 → Grove↔JST SH cable → gauge (pass-through between its two STEMMA QT sockets) → Grove↔JST SH cable → Mabee I2C port. The cables are 2× [Adafruit 4528](https://www.adafruit.com/product/4528) (ordered 2026-12-21; until fitted, the fallback is the Y harness), not the PH↔SH 4424, which does not fit the PN532. With no gauge, the PN532 plugs straight into the Mabee port. The second Mabee port is GPIO, not I2C.
- **Mabee I2C port** (HY2.0-4P, Grove-compatible) — pinout confirmed from V3.1 PCB silkscreen:
  - Pin 1 (bottom): GND
  - Pin 2: +3V3
  - Pin 3: SDA → GPIO17
  - Pin 4 (top): SCL → GPIO18
  - PN532 DIP switch: S1=ON, S2=OFF for I2C mode. IRQ/RST not wired through 4-pin connector; library uses polling mode (IRQ=0xFF).
- **Mabee GPIO port** (HY2.0-4P) — GPIO19 / GPIO20. Available on V1.3 and V3.1; used for I2S audio on V2.0.
- **Touch reset:** GPIO38 (V1.3+). Touch INT: not connected (-1).
- **Backlight:** GPIO2 PWM on V1.3. On V2.0: hardware always-on (solder R59 to restore PWM; remove R29 if screen flickers). V3.1: TBD.
- **Audio:**
  - V1.3: no audio hardware. Passive buzzer on Mabee GPIO1 (GPIO19) via LEDC `tone()`.
  - V2.0: I2S on GPIO2 (LRCLK) / GPIO19 (DIN) / GPIO20 (BCLK). Build with `-DBOARD_MATOUCH_V2`.
  - V3.1: onboard SPK connector (+ / -). Likely same I2S as V2.0; use `-DBOARD_MATOUCH_V2` until confirmed.
- **RTC:** PCF8563 onboard — use for timestamps, no NTP dependency.
- **SD card:** SPI on GPIO11 (MOSI) / GPIO12 (SCK) / GPIO13 (MISO), CS = GPIO10. Board ships with 32GB MicroSD.
  - **SQLite on SD works** (`siara-cc/Sqlite3Esp32 @ 2.5.0`, measured 2026-11-09, `pio run -e sdtest` sketch in `test/sd_sqlite/`): `SPIClass(FSPI)` on those pins, `SD.begin(10, spi, 20000000, "/sd")`, open `/sd/<file>.db`. Use `page_size=4096` + `cache_size=-256` (the library defaults to a 1 KB cache, and bulk writes crawl), `journal_mode=TRUNCATE` (no WAL), `synchronous=FULL`. `PRAGMA integrity_check` is compiled out of the library. Survived 3/3 USB power cuts with no lost rows.
  - **Parser stack is 20 deep** (`YYSTACKDEPTH 20` in the library's `config_ext.h`, SQLite default 100). An `INSERT … SELECT` with a join and several `coalesce()` failed on the board with "parser stack overflow" but passed on the Mac. Keep statements flat, and run `pio test -e boardtest --upload-port <port> --test-port <port>` after any SQL change (port: `pio device list`, or `CLAUDE.local.md`): it runs `test_local_store` on the board itself.
  - **Serial console** (main firmware, 115200): `url` prints the Spoolman URL, `url <value>` sets and saves it (same as the portal field), `printer` / `printer <ip>` does the same for the printer address used by Update DB, `sync` syncs now, `state` prints the sync state, `battery` prints the fuel-gauge reading. Settings → Connections on the device edits the same two addresses. `docker pause spoolman-test` reproduces a hung Spoolman (TCP accepts, no HTTP), like the real Spoolman host did on 2026-11-09.
- **Display:** ESP32-S3 native RGB peripheral → LCD module QT4300H40R10-V03 (panel IC: HX8664/HX8264). Driven in **16-bit RGB565** mode. Pin map: DE=40, VSYNC=41, HSYNC=39, PCLK=42; R0-R4=45,48,47,21,14; G0-G5=5,6,7,15,16,4; B0-B4=8,3,46,9,1. Clock: 16 MHz. Note: "ST7262" label in older docs was incorrect — no such controller chip on this board.
- **PSRAM:** 8MB OPI (`board_build.arduino.memory_type = qio_opi`)
- **Flash:** 16MB
