# Hatchbox (and other uncatalogued brands) on the device — Design

**Status:** Draft for approval (2026-12-11)
**Size:** small change

## Why

Bradley wants to tag Hatchbox spools so the K2 CFS picks up the right material and colour, and wants the device
to show the Hatchbox name. The first spool is Hatchbox PETG "Standard", Copper `#B87333`, 1 kg (Spoolman spool #3).

## What the printer can hold (measured 2026-12-11)

- The tag carries only a 5-char material ID, an RGB colour and a length. The printer resolves the ID against its
  own list (`/downloads/defData/material/F008_material_database.json`: 75 entries, Creality / Generic / eSUN /
  Polymaker, no Hatchbox).
- Creality Print 7.3.3's catalogue (`system/Creality/materialList.json`, 110 entries; 1,571 system filament
  profiles) has no Hatchbox. Every catalogue ID is 5 chars.
- The Create Filament vendor list (incl. HATCHBOX) only labels a user preset. That preset gets
  `filament_id = "P" + md5("HATCHBOX PETG STANDARD")[:7]` = `P015c24e` (8 chars, `CreatePresetsDialog.cpp:596`),
  which does not fit the tag.
- With that preset assigned by hand to CFS slot 1A, Moonraker reports `material_type: 000003` (Generic PETG,
  `0` = manual), `vender: unknown`, `color_value: 0ba552a`. Neither the preset name nor its ID reaches Moonraker.

So the printer itself stores Hatchbox PETG as Generic PETG + colour. A tag with `00003` + the real colour gives
the printer exactly the same information.

## Approaches

| | Approach | Verdict |
|---|---|---|
| **A** | Hatchbox entries on the device that write the matching Generic ID; brand shown on read-back via Spoolman | **Chosen** |
| B | A, plus a brand marker in the tag's reserve bytes or sector 2 | Rejected: unknown whether the K2 tolerates non-zero reserve bytes (write-design §7 Q1); little gain |
| C | Invent Hatchbox IDs (e.g. `H0001`) | Rejected: the printer has no such ID; Creality's own tool falls back to Generic |

## Design

- **Data:** a new `data/local_materials.json`, same entry shape as `material_database.json`, for brands Creality
  does not catalogue. It is compiled into the firmware (`scripts/gen_local_materials.py` →
  `include/bundled_local_materials.h`, like `bundled_colors.h`) and appended to the in-memory DB on every load.
  Update DB never reads or writes it. (Changed from "read from SD/LittleFS" while planning: `uploadfs` wipes
  `config.json`, so a filesystem file would cost the Wi-Fi, printer and Spoolman settings on every update.)
- **Each local entry** has its own unique internal `base.id` (e.g. `HB001`) plus a new `base.tagId` (e.g. `00003`).
  The separate id is needed because `FilamentDB` drops duplicate ids (`src/filament_db.cpp:131`).
- **Write path:** `SpoolData(FilamentProfile)` puts `tagId` on the tag when set, else `id`.
- **First entry:** Hatchbox / Standard / PETG, `tagId 00003`, colour Copper `#B87333`, 1000 g.
- **Read-back:** the tag decodes as Generic PETG. When the Spoolman lookup by UID finds the spool, the existing
  vendor display shows "Hatchbox Standard". Offline it shows Generic PETG; the brand is not on the tag.
- **Print settings** stay in the Creality Print user preset (HATCHBOX PETG STANDARD). Temperatures come from the
  sliced G-code, not the tag.

## Non-goals

- The other 47 Hatchbox SpoolmanDB products (each is one more entry in the file later).
- The 9 IDs new in Creality Print 7.3.3 (`00028`, `00030`, `00036`–`00039`, `00042`, `01007`, `E1007`).

## Left to the builder

- Host tests for the `tagId`-over-`id` choice and for loading a missing, empty or malformed `local_materials.json`
  (must not stop the main DB from loading).
- How the Library groups the new brand (follow the existing brand grouping).
