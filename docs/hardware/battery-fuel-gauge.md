# Battery fuel gauge (MAX17048): spec

Status: **working on hardware since 2026-12-11** (4 % shown with a red icon on a nearly empty battery; the high end and the charging icon are not yet confirmed). Final I2C cables (2× Adafruit 4528) ordered 2026-12-21, not yet fitted.

## Why

The MaTouch V3.1 charges the 1S 3.7 V LiPo on-board but exposes no state of charge. The old FSD plan (GPIO6 "Sensor AD" ÷3 divider, CS8501) was for the retired Waveshare board. On the MaTouch, GPIO6 is RGB display line G1. See the superseded notes in the FSD and commit `9bdddb9`.

## Parts

| Part | Role |
|---|---|
| Adafruit #5580 MAX17048 breakout | Fuel gauge: 2× JST-PH battery pass-through, 2× STEMMA QT (JST SH, same as Qwiic), pins VIN/GND/SCL/SDA/INT/QSTRT. Replaced a Newfame clone that never answered at 0x36 (returned 2026-11-28). |
| **[Adafruit #4528](https://www.adafruit.com/product/4528) Grove ↔ JST SH cable, 100 mm, ×2** (buy: <https://www.adafruit.com/product/4528>) | PN532 → gauge, and gauge → MaTouch I2C port. SparkFun PRT-15109 is an equivalent. |
| **JST-PH 2.0 2-pin plug leads ×2** (or a plug-to-plug cable), plus the power switch | Gauge BAT B → MaTouch battery socket. Adafruit #4714 PH jumper ordered 2026-11-28, to be cut in half for the switch lead. The battery's own plug is PH 2.0 (clicks into the gauge, 2026-11-27). |

**Don't buy Adafruit #4424 (JST PH ↔ JST SH).** Its SH end fits the gauge, but its PH end does not fit the PN532 socket (tried 2026-12-21). JST PH and Grove (HY2.0) share a 2 mm pitch but have different housings.

On arrival, check the chip marking reads **17048**, not 17043. The 17043 has no CRATE register, so it can't report a charge rate.

## Wiring

I2C is a chain, PN532 → gauge → MaTouch, using two Adafruit #4528 cables. The gauge's two STEMMA QT sockets are wired in parallel, so it passes the bus through and either socket works. The MaTouch has 1 Mabee I2C + 1 Mabee GPIO port (Makerfabs spec): use the **I2C** port, since the GPIO one takes the same plug.

```
Battery ──PH 2.0──▶ gauge BAT A
gauge BAT B ─PH pigtail─ red ─[SPST switch, both wires in series]─ red ─PH pigtail─▶ MaTouch battery socket
                         black ──────────────────────────────────── black

PN532 [Grove] ──4528── [JST SH] gauge [JST SH] ──4528── [Grove] MaTouch I2C port
```

| Signal | #4528 wire | Old harness, Grove side | MaTouch |
|---|---|---|---|
| GND | black | black | GND |
| 3.3 V | red | red | +3V3 |
| SDA | blue | white | GPIO17 |
| SCL | yellow | yellow | GPIO18 |

- Fit the cables with the power off, and check each wire against the PN532 silkscreen before powering up.
- Each run must be under 100 mm, with some slack.
- **Until the #4528 cables are fitted:** the fallback is the hand-made Y harness of 2026-11-27 (Grove → MaTouch, Grove → PN532, Qwiic → gauge, all in parallel; Grove white spliced to Qwiic blue).
- The panel switch is a plain 2-wire SPST (beeps only when ON). Its red/black wire colours mean nothing: both go in the battery **+** line. Never land its black on battery −.
- The MaTouch has its own charge LED (green seen on USB with no battery attached; states not yet mapped).

- The gauge stays on the battery side of the switch, so it keeps its state of charge (SoC) model while the device is off. The switch still stops charging when it is off; that is accepted.
- Check that red lines up with **+** at every JST. Cheap LiPo leads don't follow one polarity convention.
- When shortening battery leads, cut **one wire at a time**, stagger the splices, and heat-shrink each one.
- Don't trust wire colours: match each wire to the silkscreen at both ends.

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
