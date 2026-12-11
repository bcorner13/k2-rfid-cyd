# Hatchbox (uncatalogued brands) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the Library offer Hatchbox PETG Standard (Copper) and write tags the K2 reads as Generic PETG + Copper.

**Architecture:** Brands Creality doesn't catalogue live in `data/local_materials.json`, compiled into the firmware
as a header (like `bundled_colors.h`) and appended to the in-memory material DB at every load. Each local entry has a
unique internal `base.id` (`HB001`) and a `base.tagId` (`00003`) that goes on the tag. `SpoolData` carries both: the
tag ID for the payload, the profile ID for device-side lookups (colour picker, colour names).

**Tech Stack:** ESP32-S3 Arduino, ArduinoJson 7, PlatformIO native + Unity host tests, Python 3 generator.

**Spec:** `docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md`

**Branch:** create `feat/local-brands` from the current `feat/battery-gauge` HEAD before Task 1.

## Global Constraints

- Tag material field is exactly 5 chars; a local entry's `tagId` must be a 5-char `base.id` that exists in the main DB.
- Never write a local entry's internal `id` (e.g. `HB001`) to a tag.
- Local entries must not replace or shadow a main-DB entry with the same `id`; the main DB wins.
- Update DB must never read or write local entries; they are re-appended on every `loadDatabase()`.
- First entry: id `HB001`, tagId `00003`, brand `Hatchbox`, name `PETG Standard`, meterialType `PETG`,
  colour `#B87333` named `Copper`. No temperatures (Spoolman has none; print settings live in the Creality Print preset).
- Repo is public: no IPs, hostnames, serial ports or credentials in code, tests, docs or commit messages.

**Deviation from the spec, decided here:** the spec says `local_materials.json` is read from SD/LittleFS. `uploadfs`
wipes `config.json` (Wi-Fi, printer IP, Spoolman URL), so the file is compiled in instead. Same entry shape, same
"Update DB never touches it" property, no filesystem deployment.

## Review Focus

1. A local entry whose `id` equals a main-DB id → skipped, main entry unchanged (Task 1 test).
2. A local entry with no `tagId`, a `tagId` not 5 chars, or a `tagId` absent from the main DB → skipped, so it can never reach a tag (Task 1 tests; also refused at generation time, Task 2).
3. Malformed bundled JSON → `appendLocalMaterials` returns false and the main DB loads untouched (Task 1 test).
4. Picking Hatchbox then opening the colour picker → shows Copper, not Generic PETG's colours (Task 3, on-device check).
5. Update DB → Hatchbox still in the Library afterwards (Task 3, on-device check: `network_manager.cpp:373` re-runs `filamentDB.init()`).

---

### Task 1: Pure helpers for local entries

**Files:**
- Create: `include/local_materials.h`
- Create: `test/test_local_materials/test_local_materials.cpp`
- Modify: `platformio.ini` (`[env:native]` `test_filter`: append `test_local_materials`)
- Also commit (already written, uncommitted): `docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md`,
  `docs/rfid/cfs-tag-write-design.md` (§1b), `CLAUDE.md` (material ID wording), this plan.

**Interfaces:**
- Produces:
  - `inline std::string tagMaterialId(const std::string& id, const std::string& tagId)` — `tagId` if non-empty, else `id`.
  - `struct LocalMergeStats { unsigned added = 0; unsigned skippedIdClash = 0; unsigned skippedBadTagId = 0; };`
  - `inline bool appendLocalMaterials(JsonDocument& db, const char* localJson, LocalMergeStats& st)` — parses
    `localJson`; returns false (db untouched) if it doesn't parse or has no `result.list`. Otherwise appends each
    valid local entry (deep copy) to `db["result"]["list"]`. Validity is checked against the ids present in `db`
    **before** any append: skip if `base.id` is empty or already present (`skippedIdClash`); skip if `base.tagId`
    is not exactly 5 chars or not present (`skippedBadTagId`).

- [ ] **Step 1: Commit the docs on the new branch**

```bash
git switch -c feat/local-brands
git add CLAUDE.md docs/rfid/cfs-tag-write-design.md docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md docs/superpowers/plans/2026-12-11-hatchbox-brand.md
git commit -m "docs: Flipper repo review, material ID wording, Hatchbox design and plan"
```

- [ ] **Step 2: Write the failing tests**

Main DB fixture: `{"result":{"list":[{"base":{"id":"00003","brand":"Generic","name":"Generic PETG","meterialType":"PETG"}}]}}`.

```cpp
void test_tag_id_prefers_tagId()      { TEST_ASSERT_EQUAL_STRING("00003", tagMaterialId("HB001", "00003").c_str()); }
void test_tag_id_falls_back_to_id()   { TEST_ASSERT_EQUAL_STRING("01001", tagMaterialId("01001", "").c_str()); }
void test_valid_entry_appended()      // HB001/tagId 00003 → st.added==1, list size 2, list[1].base.id=="HB001", colors[0]=="#B87333"
void test_id_clash_skipped()          // local id "00003" → st.skippedIdClash==1, size 1, list[0].base.name still "Generic PETG"
void test_missing_tagId_skipped()     // no tagId → st.skippedBadTagId==1, size 1
void test_short_tagId_skipped()       // tagId "0003" → skippedBadTagId==1
void test_unknown_tagId_skipped()     // tagId "99999" → skippedBadTagId==1
void test_tagId_pointing_at_local_entry_skipped() // two local entries, second has tagId "HB001" → only first added
void test_malformed_local_returns_false()         // "{not json" and "{}" → false, size 1, st all zero
```

- [ ] **Step 3: Run to verify they fail**

Run: `pio test -e native -f test_local_materials`
Expected: FAIL to compile (`local_materials.h` not found).

- [ ] **Step 4: Implement `include/local_materials.h`**

Header-only, `#include <ArduinoJson.h>`, `<string>`, `<vector>`, `<cstring>`. Collect existing ids into a
`std::vector<std::string>` first, then walk the local list. Parse `localJson` into a local `JsonDocument`.
Doxygen `@file`/`@brief` block naming the spec.

- [ ] **Step 5: Run to verify they pass, plus the whole native suite**

Run: `pio test -e native`
Expected: all suites PASS, including `test_local_materials` (9 tests).

- [ ] **Step 6: Commit**

```bash
git add include/local_materials.h test/test_local_materials platformio.ini
git commit -m "feat(db): pure helpers to append local-brand materials with a separate tag ID"
```

---

### Task 2: Hatchbox data, compiled in

**Files:**
- Create: `data/local_materials.json`
- Create: `scripts/gen_local_materials.py`
- Create (generated): `include/bundled_local_materials.h`
- Modify: `test/test_local_materials/test_local_materials.cpp` (one more test)

**Interfaces:**
- Consumes: `appendLocalMaterials` (Task 1).
- Produces: `constexpr const char* BUNDLED_LOCAL_MATERIALS` in `include/bundled_local_materials.h` — the minified
  JSON of `data/local_materials.json` as a raw string literal (`R"json(...)json"`).

- [ ] **Step 1: Write the failing test**

```cpp
#include <bundled_local_materials.h>
void test_bundled_hatchbox_entry() {
    // main fixture above; then:
    TEST_ASSERT_TRUE(appendLocalMaterials(db, BUNDLED_LOCAL_MATERIALS, st));
    TEST_ASSERT_EQUAL(1u, st.added);
    // find HB001: brand "Hatchbox", name "PETG Standard", meterialType "PETG", tagId "00003",
    // colors[0] "#B87333", mixColorInfoList[0].colorEn "Copper"
}
```

- [ ] **Step 2: Run to verify it fails**

Run: `pio test -e native -f test_local_materials`
Expected: FAIL to compile (`bundled_local_materials.h` not found).

- [ ] **Step 3: Write `data/local_materials.json`**

```json
{"result":{"list":[
  {"base":{"id":"HB001","tagId":"00003","brand":"Hatchbox","name":"PETG Standard","meterialType":"PETG",
           "colors":["#B87333"],"mixColorInfoList":[{"colorEn":"Copper","hexValue":"#B87333"}]},
   "kvParam":{}}
]}}
```

- [ ] **Step 4: Write `scripts/gen_local_materials.py`**

Same shape and docstring style as `scripts/gen_bundled_colors.py`. Reads `data/local_materials.json` and
`data/material_database.json`; exits non-zero with a message naming the entry if any `id` clashes with a main id,
or any `tagId` isn't 5 chars or isn't a main id. Writes the header with a "generated — do not edit; re-run
`python3 scripts/gen_local_materials.py`" comment. Run it.

- [ ] **Step 5: Run to verify it passes**

Run: `python3 scripts/gen_local_materials.py && pio test -e native -f test_local_materials`
Expected: script prints `1 local material(s) -> include/bundled_local_materials.h`; 10 tests PASS.

- [ ] **Step 6: Commit**

```bash
git add data/local_materials.json scripts/gen_local_materials.py include/bundled_local_materials.h test/test_local_materials
git commit -m "feat(db): Hatchbox PETG Standard (Copper) as a compiled-in local material"
```

---

### Task 3: Load local entries and keep the profile ID separate from the tag ID

**Files:**
- Modify: `include/filament_profile.h` (add `String tag_id;`)
- Modify: `src/filament_db.cpp:47-160` (`loadDatabase`)
- Modify: `include/spool_data.h:40-60, 60-80, 121, 137` (profile ID)
- Modify: `src/ui/ui_manager.cpp:785-786` (colour picker), `src/ui/screens/screen_main.cpp:308` (colour name)
- Modify: `CLAUDE.md` (Module map FilamentDB row; Data Formats: a "Local materials" paragraph)

**Interfaces:**
- Consumes: `appendLocalMaterials`, `LocalMergeStats`, `tagMaterialId` (Task 1); `BUNDLED_LOCAL_MATERIALS` (Task 2).
- Produces: `FilamentProfile::tag_id` (`String`, empty for Creality entries); `std::string SpoolData::getProfileId() const`.

- [ ] **Step 1: `FilamentDB::loadDatabase()` appends local entries**

After the `result.list` null check and before `cache.clear()`: call
`appendLocalMaterials(doc, BUNDLED_LOCAL_MATERIALS, st)` and log
`Local materials: %u added, %u id clashes, %u bad tagId skipped` (or `Local materials: bundled JSON invalid, skipped`
on false). In the entry loop set `profile.tag_id = base["tagId"] | "";` (local entries are appended unfiltered, so
the filter needs no change).

- [ ] **Step 2: `SpoolData` carries the profile ID**

Add `std::string _profileId;` and `getProfileId()`. Profile constructor: `_profileId = trim_copy(profile.id)`,
`_materialId = tagMaterialId(trim_copy(profile.id), trim_copy(profile.tag_id))`. Raw-tag constructor:
`_profileId = _materialId`. `setMaterialId()` sets both. Fix the stale header comment ("Material type is 5 chars
on-tag") to say material ID.

- [ ] **Step 3: Device lookups use the profile ID**

`ui_manager.cpp:785-786` and `screen_main.cpp:308` call `getProfileId()` instead of `getMaterialId()`. Leave
`armWrite`'s length check, `rfid_driver.cpp:1024/1090` and the overwrite dialog (`ui_manager.cpp:113-114`, a tag read)
on `getMaterialId()`.

- [ ] **Step 4: Build and run host tests**

Run: `pio run && pio test -e native`
Expected: build succeeds; all native suites PASS.

- [ ] **Step 5: Update `CLAUDE.md`**

FilamentDB row: "... plus compiled-in local brands (`data/local_materials.json` → `include/bundled_local_materials.h`)".
Data Formats: local entries have their own `base.id` and a `base.tagId` (the Generic ID written to the tag);
re-run `scripts/gen_local_materials.py` after editing the JSON; Update DB never touches them.

- [ ] **Step 6: On-device check (needs Bradley at the board; port per `CLAUDE.local.md`)**

Flash with `pio run -t upload --upload-port <port>`. Expect on serial: `Local materials: 1 added, 0 id clashes, 0 bad tagId skipped`.
1. Library → Hatchbox / PETG / PETG Standard. Dashboard shows Hatchbox PETG Standard, colour label "Copper #B87333".
2. Open the colour picker: product row is "PETG Standard colors" with one Copper swatch (Review Focus 4).
3. Write a blank tag. Serial shows payload with `100003` at positions 11–16 and `0B87333` at 17–23.
4. Lift and replace: read-back shows Generic PETG + `#B87333`; with Spoolman reachable and the tag linked to
   spool #3, the Spoolman line shows Hatchbox Standard.
5. Update DB, then Library still lists Hatchbox (Review Focus 5).
6. Put the tag on the spool side facing a CFS reader; Moonraker `box.Tn.material_type` for that slot = `100003`,
   `color_value` = `0b87333` (or `0B87333`).

- [ ] **Step 7: Commit**

```bash
git add include/filament_profile.h src/filament_db.cpp include/spool_data.h src/ui/ui_manager.cpp src/ui/screens/screen_main.cpp CLAUDE.md
git commit -m "feat(db): load local brands; write their tag ID, look them up by profile ID"
```
