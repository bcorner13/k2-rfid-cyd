# Filament temperatures display Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Show each filament's nozzle range, nozzle and bed temperature on the dashboard and Library tiles.
**Architecture:** a pure header (`include/temp_text.h`) parses DB temperature values and formats both text forms;
FilamentDB stores four numbers per profile; two screens render the text.
**Tech Stack:** ESP32-S3 Arduino, LVGL 9, ArduinoJson 7, PlatformIO native + Unity.
**Spec:** `docs/superpowers/specs/2026-12-11-temps-display-design.md`

## Global Constraints
- Text only uses ASCII plus `°` and `•`. Exact forms: `Nozzle 230-260°C (250) • Bed 70°C`, `230-260° • bed 70°`, `no temps`.
- A value of 0 means unknown and is left out of the text.

## Review Focus
1. DB value as string `"250"`, as number `250`, missing, or non-numeric `"abc"` → 250, 250, 0, 0 (Task 1 tests).
2. Range known but nozzle unknown, nozzle known but no range, bed unknown → only the known parts shown (Task 1 tests).
3. Range low == high → shown once (`250°C`, not `250-250°C`) (Task 1 test).
4. Read-back of a tag whose id isn't in the DB → dashboard line shows `no temps`, no crash (Task 2, on device).
5. Long tile text on a 70 px tile → stays on one line, clipped with dots (Task 2, on device).

---

### Task 1: Parse and format temperatures

**Files:** Create `include/temp_text.h`, `test/test_temp_text/test_temp_text.cpp`; Modify `platformio.ini` (native `test_filter` += `test_temp_text`).

**Interfaces — Produces:**
- `struct FilamentTemps { uint16_t nozzleMin = 0, nozzleMax = 0, nozzle = 0, bed = 0; };`
- `uint16_t parseTemp(JsonVariantConst v)` — number or all-digit string → value (0 if > 999); else 0.
- `void formatTempsLong(const FilamentTemps& t, char* out, size_t n)`, `void formatTempsShort(const FilamentTemps& t, char* out, size_t n)`.

- [ ] Write tests: parse (string, number, missing, "abc", "", "1500"); long/short for {230,260,250,70}; no range {0,0,250,70} → `Nozzle 250°C • Bed 70°C` / `250° • bed 70°`; no nozzle {230,260,0,70} → `Nozzle 230-260°C • Bed 70°C`; no bed {230,260,250,0} → `Nozzle 230-260°C (250)` / `230-260°`; equal range {250,250,250,70} → `Nozzle 250°C • Bed 70°C`; all zero → `no temps` both; bed only {0,0,0,70} → `Bed 70°C` / `bed 70°`.
- [ ] Run `pio test -e native -f test_temp_text` → fails to compile (header missing).
- [ ] Implement the header.
- [ ] Run `pio test -e native` → all pass.
- [ ] Commit `feat(ui): parse and format filament temperatures`.

### Task 2: Load and show

**Files:** Modify `include/filament_profile.h` (`uint16_t nozzle_min = 0, nozzle_max = 0;`), `src/filament_db.cpp` (filter + `parseTemp` for all four), `src/ui/screens/screen_main.cpp` (+ its header: `labelTemps` under `ddProduct`), `src/ui/screens/screen_library.cpp` (third tile line), `data/local_materials.json` + regenerate header, test for the Hatchbox kvParam in `test_local_materials`.

- [ ] Extend `test_bundled_hatchbox_entry`: kvParam `nozzle_temperature_range_low` "230", `_high` "260", `nozzle_temperature` "250", `hot_plate_temp` "70". Run → FAIL.
- [ ] Update `data/local_materials.json`, run `python3 scripts/gen_local_materials.py`, run tests → PASS.
- [ ] Wire loader, dashboard (font 14, light grey, updated wherever `labelHexColor` is), tile line (font 12, `LV_LABEL_LONG_DOT`).
- [ ] `pio run` → SUCCESS; `pio test -e native` → all pass.
- [ ] Flash; serial shows `Loaded 102 filaments`; Bradley checks dashboard + tiles (Review Focus 4–5).
- [ ] Commit `feat(ui): show filament temperatures on the dashboard and Library tiles`.
