# Spoolman and printer addresses on the Settings screen — Design

**Status:** Approved 2026-12-11 (approach A; printer address included). **Size:** small project, 3 tasks.

**Why:** the project is for builders following the published guide (GitHub repo, parts list, assembly
instructions, print files on Creality Cloud and Printables). Today the Spoolman URL and printer address are
only on the Wi-Fi hotspot page behind "Setup WiFi", which nobody will guess; there is no check that an
address works, and a failing sync is only visible on the serial log. Spoolman is optional.

**Approaches:** A (chosen) — a section on the device's Settings screen with an on-screen editor and Test.
B — rename "Setup WiFi" and add a status line: still a hotspot trip, no test. C — a web page on the home
network: the owner must find the device's address first; `.local` doesn't work on every network.

**Design**
- Settings screen gets a "Connections" block with two rows, each `[Edit]`:
  - **Spoolman (optional):** status dot + the existing sync line (`Live - synced 17:42`, `Offline - ...`,
    `Never synced`, `Syncing...`); URL underneath. No URL → `Off - tap Edit to connect (optional)`.
    Dot: green Live, red Offline, grey otherwise.
  - **Printer:** the address, or `Not set - needed for Update Database`.
- **Edit** opens one shared editor screen: title, one-line text box, keyboard, hint line, result line,
  buttons **Test**, **Save**, **Clear**, **Cancel**.
  - Spoolman input is tidied on save: spaces and trailing `/` dropped, `http://` added, `:7912` added when no
    port is given (`spoolman.lan` → `http://spoolman.lan:7912`). `https://` is refused with a message
    (the client has no TLS).
  - Printer input is tidied to a bare host (`http://` and any path dropped; `k2plus01.lan`, `10.0.0.5` kept).
  - **Test** runs on a background task (the screen never freezes; connect timeout 2 s):
    Spoolman `GET <url>/api/v1/info` → `Connected - Spoolman 0.27.1` / `Can't reach this address` /
    `Answered, but it isn't Spoolman`.
    Printer: the same file Update DB downloads, first 100 bytes only (`Range`) →
    `Connected - material database found` / `Can't reach this address` / `Reached, but no material database there`.
  - **Save** stores it (config.json), applies it at once (Spoolman: set URL + sync now). Saving without a
    passing Test is allowed; the result line shows `Saved (not tested)` / `Saved - test failed` so the
    owner knows. **Clear** empties the field (Spoolman off; printer not set). **Cancel** discards.
- Printer default becomes empty (was a made-up `192.168.1.100`); Update DB with no printer address shows
  `Set the printer address in Settings first` instead of trying. Existing saved addresses are kept.
- Unchanged: the hotspot page keeps both fields (same settings); serial `url` / `printer` commands stay.
- Docs: `docs/setup.md` gets "Connect the printer" and "Connect Spoolman (optional)" steps.

**Non-goals:** discovering Spoolman or the printer automatically; https or logins; editing Wi-Fi here.
**Anti-goal:** the screen freezing while a test runs, or a typo silently breaking sync with no sign.
