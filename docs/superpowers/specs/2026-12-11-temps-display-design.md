# Filament temperatures on the dashboard and Library tiles — Design

**Status:** Approved (2026-12-11). **Size:** small change. Branch `feat/local-brands`.

**Why:** Bradley wants to see each filament's print temperatures on the device: on the dashboard for the selected
filament and on every Library tile, to check a spool and to compare products.

**Approaches:** one sensible way (show what the material DB already holds). Rejected: pulling temps from Spoolman
(its Hatchbox entry has none, and it's offline-optional).

**Design**
- Load `kvParam.nozzle_temperature_range_low/high`, `nozzle_temperature`, `hot_plate_temp` for every entry.
  The DB stores them as strings (`"250"`); accept a number or a numeric string. (The old `is<uint16_t>()` check
  rejected strings, so every entry loaded 0.)
- One host-tested formatter, two forms:
  dashboard `Nozzle 230-260°C (250) • Bed 70°C`; tile `230-260° • bed 70°`; nothing known → `no temps`.
  Parts with no value are left out. Fonts have `°` (U+00B0) and `•` (U+2022), no en dash or middle dot.
- Dashboard: a new line under the product dropdown, from the selected profile (`getProfileId()`), so a
  Hatchbox pick shows Hatchbox's numbers and a Hatchbox tag read back shows Generic PETG's.
- Library tile: a third 12 pt line under the brand.
- Hatchbox entry: range 230–260, nozzle 250, bed 70 (Hatchbox spec 230–260 °C; bed from the Creality Print preset).

**Non-goals:** editing temperatures on the device; chamber temperature.
