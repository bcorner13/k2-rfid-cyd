# Battery fuel gauge (MAX17048): spec

Status: **working on hardware since 2026-12-11** (Adafruit 5580; read 4 %, red icon, on a near-empty cell). Driver on `feat/battery-gauge`.

## Why

The MaTouch V3.1 charges the 1S 3.7 V LiPo on-board but exposes no state of charge. The old FSD plan (GPIO6 "Sensor AD" ÷3 divider, CS8501) was for the retired Waveshare board. On the MaTouch, GPIO6 is RGB display line G1. See the superseded notes in the FSD and commit `9bdddb9`.

## Parts

| Part | Role |
|---|---|
| **Adafruit MAX17048 breakout (#5580)** | Fuel gauge: 2× JST-PH battery pass-through, 2× STEMMA QT (JST SH 4-pin), pins VIN/GND/SCL/SDA/INT/QSTRT. Buy the genuine part: a Newfame clone never answered on I2C and was returned (2026-11-28). |
| **4-pin JST PH to JST SH cable** (Adafruit: "STEMMA to STEMMA QT") | I2C PN532 → gauge: PH end at the PN532, SH end in one of the gauge's STEMMA QT sockets. |
| **SparkFun Qwiic ↔ Grove adapter, 100 mm** | I2C gauge → MaTouch: Qwiic end in the gauge's other STEMMA QT socket, Grove end in the Mabee I2C port. |
| **JST-PH 2.0 2-pin plug leads ×2** (or a plug-to-plug cable), plus the power switch | Gauge BAT B → MaTouch battery socket. **Not ordered with the first batch.** The battery's own plug is PH 2.0 (clicks into the gauge, 2026-11-27). |

On arrival, check the chip marking reads **17048**, not 17043. The 17043 has no CRATE register, so it can't report a charge rate.

## Wiring

I2C is a straight chain through the gauge, which passes the bus between its two STEMMA QT sockets (2026-12-11): **PN532 → gauge → MaTouch**. No splicing. The first build (2026-11-27) used a hand-made Y harness; it is no longer needed. The MaTouch has 1 Mabee I2C + 1 Mabee GPIO port (Makerfabs spec), so the second socket is GPIO and can't take the gauge.

```
Battery ──PH 2.0──▶ gauge BAT A
gauge BAT B ─PH pigtail─ red ─[SPST switch, both wires in series]─ red ─PH pigtail─▶ MaTouch battery socket
                         black ──────────────────────────────────── black
                         ▲ STILL MISSING: 2× JST-PH 2.0 2-pin pigtails

I2C chain: PN532 ──JST PH → JST SH──▶ gauge STEMMA QT #1
           gauge STEMMA QT #2 ──Qwiic → Grove──▶ MaTouch Mabee I2C port (GPIO17 SDA / GPIO18 SCL)
```

- The panel switch is a plain 2-wire SPST (beeps only when ON). Its red/black wire colours mean nothing: both go in the battery **+** line. Never land its black on battery −.
- The MaTouch has its own charge LED (green seen on USB with no battery attached; states not yet mapped).

- The gauge stays on the battery side of the switch, so it keeps its state of charge (SoC) model while the device is off. The switch still stops charging when it is off; that is accepted.
- Check that red lines up with **+** at every JST. Cheap LiPo leads don't follow one polarity convention.
- When shortening battery leads, cut **one wire at a time**, stagger the splices, and heat-shrink each one.
- Don't trust the kit's wire colours: match each wire to the silkscreen at both ends.

## I2C bus after the change

| Device | Addr |
|---|---|
| PCF8563 RTC | 0x51 |
| GT911 touch | 0x5D |
| PN532 | 0x24 |
| **MAX17048** | **0x36** |

The bus is `Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL)` = GPIO17/18 in `src/main.cpp:60`. The boot I2C scan in `src/main.cpp` (~line 67) should list 0x36. Use that as the first hardware check.

The gauge board adds its own pull-ups to the bus. If I2C becomes flaky (PN532 auth or reads failing), suspect the combined pull-up resistance before the code. On Adafruit-style boards those pull-ups can be cut off with a solder jumper.

## Firmware

### Driver: direct register reads, no library
`include/battery_gauge.h` / `src/battery_gauge.cpp`, global `batteryGauge`. **Not** `Adafruit_MAX1704X`: its `begin()` sends a soft reset (CMD 0x5400, checked in v1.0.3 source), which would discard the gauge's state of charge on every boot. The driver reads four registers with `Wire`:

| Reg | Meaning | Scale |
|---|---|---|
| 0x02 VCELL | cell voltage | 78.125 µV/LSB |
| 0x04 SOC | state of charge | 1/256 %/LSB |
| 0x08 VERSION | presence check | `0x001x` (0xFFFF = chip present, no battery) |
| 0x16 CRATE | charge rate | signed, 0.208 %/hr/LSB |

- `init()` runs right after the boot I2C scan, before `rfid.init()`. With no gauge, `status().present == false` and the status bar shows a ghosted empty battery. The device works normally without one.
- `tick(now)` runs from `loop()` and polls every **5 s**. It shares the loop task with PN532 auto-read and GT911 touch, so there's no cross-task I2C contention. A gauge missing at boot is re-probed, so hot-plugging works.
- No library dependency, no reset, and chip defaults (hibernate thresholds, alerts) are left alone.

### Classification: `include/battery_logic.h` (pure, `test/test_battery_logic`, 15 cases)
- `Charging`: rate > +0.5 %/hr; stays charging until rate ≤ +0.2.
- `Full`: SoC ≥ 98, |rate| < 0.5, V ≥ 4.15. Overrides charging.
- Level `Low` < 15 %, `Critical` < 5 %, each clearing only 2 % above its threshold.
- Displayed % is clamped to 0–100 and moves at most 1 % per poll. The first reading is shown as-is.
- Icon: `LV_SYMBOL_BATTERY_EMPTY/_1/_2/_3/_FULL` at <10/<35/<60/<85/≥85 %, plus `LV_SYMBOL_CHARGE` while charging. Text: `72%`, `72%+`, or `Full`.
- Style (`battery::iconStyle()`): **ghosted** (empty battery, grey, 40 % opacity) with no gauge or at 0 % displayed; otherwise the fill level in **green**, amber when Low, red when Critical. Charging/Full stays green. (Bradley's spec, 2026-11-27.)
- The thresholds are first guesses. Tune them with the serial `battery` command.

There's no USB-present signal. The gauge only sees the cell, so "plugged in" is inferred from CHARGING/FULL.

### UI wiring
- `ScreenMain::updateBattery(const battery::Status&)` drives `labelBattStatus`. It is called from the 2 s status-bar refresh in `loop()` via `UIManager::updateBatteryStatus()`. With no gauge it shows the ghosted icon with no text.
- **Not wired, on purpose:** `SystemEvent::BATTERY_CRITICAL` → `SystemState::LOW_BATTERY`. That state only exits on `WAKE_UP`, which nothing sends, so firing it would strand the UI. A low-battery state needs its own design (what's blocked, how to leave) before it's connected.
- The old `UIManager::updateBattery(float)` + `labelBattery` overlay (hidden, Waveshare-era "<1 V = USB") is untouched and unused.

### Serial console
`battery` prints `present / V / % / rate / charge state / level`.

## Verification on hardware
1. The boot scan lists 0x36 together with 0x24, 0x51, and 0x5D.
2. PN532 auto-read and write still work with the gauge on the bus.
3. `battery` shows a sane voltage (3.0–4.2 V) and an SoC that tracks over about 30 min.
4. On USB: rate goes positive and the charging icon shows. On unplug: within about 1 min it flips to discharging.
5. Unplug the gauge: firmware boots normally with the battery icon ghosted.
