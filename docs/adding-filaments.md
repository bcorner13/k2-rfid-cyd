# Adding a filament brand

Creality's material database only knows Creality, Generic, eSUN and Polymaker products. To tag a spool from
any other brand (Hatchbox, SUNLU, GEEETECH, ...), add it to **`data/local_materials.json`**. It is compiled into
the firmware, shows in the Library and the brand/type dropdowns like any other product, and *Update Database*
never touches it.

## What the printer sees

The K2 has no ID for brands it doesn't catalogue. A tag carries a 5-character material ID, and the printer looks
it up in its own database, so a local brand's tag carries the closest **Generic** ID instead (measured: with a
Hatchbox PETG preset in a CFS slot, the printer stores Generic PETG `00003`). On the printer the spool shows as
"Generic PETG" plus the colour from the tag. The device shows the real brand and name when you pick it.

## 1. Add an entry

Each product is one entry in `result.list`:

```json
{"base":{"id":"SL003","tagId":"00002","brand":"SUNLU","name":"Silk PLA+","meterialType":"PLA",
         "colors":["#804003"],"mixColorInfoList":[{"colorEn":"Bronze","hexValue":"#804003"}]},
 "kvParam":{"nozzle_temperature_range_low":"190","nozzle_temperature_range_high":"240",
            "nozzle_temperature":"225","hot_plate_temp":"50"}}
```

| Field | What to put |
|---|---|
| `base.id` | Your own unique ID, used only on the device. Convention: 2-letter brand + 3 digits (`HB001`, `SL001`, `GT001`). Must not clash with a main-database ID. |
| `base.tagId` | The **Generic** ID written to the tag (table below). Must be an ID in `data/material_database.json`. |
| `base.brand` / `base.name` | What the device shows. `name` is the product, without the brand. |
| `base.meterialType` | The material type for the Type dropdown (`PLA`, `PETG`, ...). Note the upstream spelling `meterialType`. |
| `base.colors` | Optional. The colours this product comes in, as `#RRGGBB`. Without it, you pick a colour from the general palette when writing a tag. |
| `base.mixColorInfoList` | Optional. Names for those colours (`colorEn`), shown in the colour picker. Same order as `colors`. |
| `kvParam` | Optional. Temperatures shown on the dashboard and Library tiles, as strings: `nozzle_temperature_range_low`, `nozzle_temperature_range_high`, `nozzle_temperature`, `hot_plate_temp`. Copy them from your slicer preset or the spool's label. |

### Picking `tagId`

Use the Generic material that matches best. These are in the K2 Plus's own database (`F008`, checked 2026-12-11):

| Material | `tagId` |
|---|---|
| PLA (incl. PLA+, wood, matte) | `00001` Generic PLA |
| Silk PLA | `00002` Generic PLA-Silk |
| PETG | `00003` Generic PETG |
| PLA-CF | `00006` Generic PLA-CF |

For other materials, find the `Generic ...` entry in `data/material_database.json`. To check your printer knows
it, open `http://<printer>/downloads/defData/material/F008_material_database.json` (K2 Pro: `F012`) and search
for the ID. If the printer doesn't know an ID, it shows the spool as unknown.

## 2. Regenerate the header

```bash
python3 scripts/gen_local_materials.py
```

This writes `include/bundled_local_materials.h`. It refuses (exit 1) when an `id` is empty, repeated or already
a main-database ID, or when a `tagId` isn't a 5-character main-database ID.

## 3. Test, build, flash

```bash
pio test -e native                 # host tests
pio run -t upload                  # build and flash (UART USB-C port)
```

The boot log shows `Local materials: N added, 0 id clashes, 0 bad tagId skipped`. The new product appears in
the Library and under its brand on the dashboard. Commit both `data/local_materials.json` and the regenerated
header.

## Why compiled in, not a file on the board

`pio run -t uploadfs` rewrites the whole LittleFS image, including the saved settings (`config.json`). A local
file there would be lost or would wipe settings with every update. Design:
`docs/superpowers/specs/2026-12-11-hatchbox-brand-design.md`.
