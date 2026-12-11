# Connections on the Settings screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: superpowers:executing-plans. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Edit and test the Spoolman URL and printer address from the device's Settings screen.
**Architecture:** a pure header (`include/address_text.h`) tidies input and turns test replies into text
(host-tested); a background test task + editor screen + Settings rows wire it to the board.
**Tech Stack:** ESP32-S3 Arduino, LVGL 9 (textarea + keyboard, already used by screen_custom_entry), HTTPClient, ArduinoJson 7, PlatformIO native + Unity.
**Spec:** `docs/superpowers/specs/2026-12-11-connections-settings-design.md`

## Global Constraints
- Exact texts as in the spec. ASCII only, plus `°`/`•` if ever needed (font limits).
- UI thread never blocks on the network: tests run on their own FreeRTOS task; results polled by an lv_timer.

## Review Focus
1. Input with spaces, trailing slashes, upper-case `HTTP://`, an explicit port, an IP, `https://` → tidied or refused as spec says (Task 1 tests).
2. Spoolman reply 200 with non-JSON or JSON without `version` → "isn't Spoolman" (Task 1 tests).
3. Printer reply 200 vs 206 vs 404 vs -1 → found / found / no database / can't reach (Task 1 tests).
4. Leaving the editor (Cancel/Save) while a test is still running → no crash, late result ignored (Task 2, on device).
5. Upgrading a board whose config.json already holds a printer address → address kept (Task 2: default only applies when the key is missing).

---

### Task 1: Tidy addresses and word test results

**Files:** Create `include/address_text.h`, `test/test_address_text/test_address_text.cpp`; Modify `platformio.ini` (native `test_filter` += `test_address_text`).

**Interfaces — Produces:**
- `enum class AddrError { Ok, Empty, Https, TooLong };`
- `AddrError tidySpoolmanUrl(const char* in, char* out, size_t n)` — trim, drop trailing `/`, scheme case-insensitive, add `http://`, add `:7912` when the host has no port.
- `AddrError tidyPrinterHost(const char* in, char* out, size_t n)` — trim, drop `http://`, drop from first `/`.
- `enum class TestOutcome { Ok, Unreachable, WrongServer };`
- `TestOutcome classifySpoolman(int httpCode, const char* body, char* version, size_t vn)` — Ok only for 200 + JSON with string `version`.
- `TestOutcome classifyPrinter(int httpCode)` — 200/206 Ok; < 0 Unreachable; else WrongServer.
- `void testResultText(bool spoolman, TestOutcome o, const char* version, char* out, size_t n)` — the spec's texts.

- [ ] Tests: `spoolman.lan`→`http://spoolman.lan:7912`; ` HTTP://Spoolman.lan:8000/ `→`HTTP://Spoolman.lan:8000`; `10.0.0.5`→`http://10.0.0.5:7912`; `https://x`→Https; `"  "`→Empty; tiny buffer→TooLong. Printer: `http://k2plus01.lan/`→`k2plus01.lan`; `10.0.0.5:4408/x`→`10.0.0.5:4408`. classifySpoolman: (200,`{"version":"0.27.1"}`)→Ok+`0.27.1`; (200,`<html>`)→WrongServer; (200,`{}`)→WrongServer; (404,..)→WrongServer; (-1,"")→Unreachable. classifyPrinter: 200,206→Ok; 404→WrongServer; -1→Unreachable. Each testResultText string.
- [ ] Run `pio test -e native -f test_address_text` → fails (header missing).
- [ ] Implement; `pio test -e native` → all pass. Commit `feat(settings): tidy addresses and word connection tests`.

### Task 2: Editor screen, test task, Settings rows

**Files:** Create `include/ui/screens/screen_address_edit.h`, `src/ui/screens/screen_address_edit.cpp`, `include/connection_test.h`, `src/connection_test.cpp`; Modify `src/ui/screens/screen_settings.cpp` (+ header), `src/ui/ui_manager.cpp` (+ header: screen instance, refresh of the rows when sync state changes), `src/config_manager.cpp` (printer default `""`), `src/network_manager.cpp` (Update DB guard).

**Interfaces — Consumes:** Task 1's functions. `spoolmanSync.setBaseUrl/kick/state`, `UIManager::syncStatusText`, `AppNetwork::buildDBURL`.
**Produces:** `connTest.start(bool spoolman, const char* addr)`, `bool connTest.poll(TestOutcome&, char* version, size_t)`, generation counter so a result for an abandoned test is dropped.

- [ ] Background test task (stack sized like the Spoolman worker; HTTP connect timeout 2 s, read 3 s; printer request sends `Range: bytes=0-99`).
- [ ] Editor screen per spec; Save tidies, stores, applies (Spoolman: `setBaseUrl` + `kick`), shows result line, returns to Settings.
- [ ] Settings rows + dot colour; refresh on screen show and when `spoolmanSync.changeCounter()`/state changes.
- [ ] Printer default `""`; Update DB with empty address → status `Set the printer address in Settings first`.
- [ ] `pio run` SUCCESS; `pio test -e native` all pass. Flash; serial boot clean; on-device: edit both, Test good/bad address, Save, Cancel mid-test (Review Focus 4). Commit `feat(settings): edit and test Spoolman and printer addresses on the device`.

### Task 3: Docs

**Files:** Modify `docs/setup.md` (steps "Connect the printer", "Connect Spoolman (optional)"), `CLAUDE.md` (Settings screen line in module map; serial console note that the screen does the same).
- [ ] Write; commit `docs: connect printer and Spoolman from the Settings screen`.
