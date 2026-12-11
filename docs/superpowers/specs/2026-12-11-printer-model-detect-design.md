# Detect the printer model for Update Database — Design

**Status:** Approved 2026-12-11. **Size:** small change.

**Why:** K2 Plus and K2 Pro share the CFS and the tag format, but each serves its own material database file
(`/downloads/defData/material/<code>_material_database.json`). The device asked for `F008` (K2 Plus) only, and
`printer_model` can't be set from the screen, the hotspot page or the serial console. A K2 Pro owner would get
"no material database there" with no way out.

**Codes** (Creality Print 7.3 `machineList.json`, `printerIntName`): F008 K2 Plus, F012 K2 Pro, F021 K2, F016 K2 SE.

**Approaches:** auto-detect (chosen; no setting for owners to get wrong). Rejected: a model picker on the
Settings screen (one more thing to get wrong, and the printer already tells us by which file it serves).

**Design**
- Try in order: the saved code, the other K2 codes, then the generic `material_database.json` (code "").
- Per attempt: 200/206 = found, stop; no connection (negative code) = stop (the printer isn't there, trying
  more files won't help); anything else (404, ...) = try the next.
- Printer **Test** reports the model: `Connected - material database found (K2 Pro)`. Save stores the found code.
- **Update Database** does the same search and stores the code it found, so later runs go straight to it.
- README: "K2 Plus (tested). K2 Pro, K2, K2 SE: same CFS and tags; untested."

**Non-goals:** K1/K3 families; reading the model from Moonraker.
