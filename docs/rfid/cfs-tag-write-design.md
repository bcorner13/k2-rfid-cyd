# CFS Tag Write — Design

**Status:** Draft for review (2026-10-28)
**Branch:** `feat/cfs-tag-write`
**Replaces:** the `RFIDDriver::writeCFSTag()` stub (unimplemented since `cfbe802`)

---

## 1. Ground truth

Measured on hardware (MaTouch V3.1 + PN532), 2026-10-28:

| Tag | UID | Sector 1 key | Blocks 4–6 |
|---|---|---|---|
| Creality Hyper PLA spool | `1B:D9:8E:FB` | derived Key A works | AES-encrypted; decrypts to `2C5250276A210100100A29890165000001000000` + `05 00…` |
| Blank MIFARE Classic 1K | `61:E0:CF:E4` | derived fails, `FF×6` works | all `00` |

Reference implementation: `bcorner13/K2-RFID_newer` (fork of `donduce/K2-RFID_newer`),
`src/CFSTag.cpp` → `CFSTag::writeSpoolData()`.

What the K2 actually uses is **sector 1 only**:

- Blocks 4–6: 48 bytes of ASCII spool data, AES-128-ECB encrypted with `D_KEY`
  (`RFIDDriver::encryptBlock()` already exists and is the inverse of the working `decryptBlock()`).
- Block 7 (sector trailer): Key A = Key B = the key derived from the UID (`generateKeyA()`, already verified on a real spool).

> `creality-k2plus-rfid-spec.md` (the "K2PF" magic and binary sectors 1–15) does **not** match real tags.
> Do not use it for the CFS write path.

## 1a. Still valid on current firmware? (checked 2026-10-29)

- **DnG-Crafts/K2-RFID** is the original reference and is actively maintained (v57, 2026-04-13). Its `U_KEY` and `D_KEY` are byte-identical to ours. Its sector-1 write is the same as §3: encrypt blocks 4–6, and on a blank tag copy the derived key into trailer bytes 0–5 and 10–15.
- **v37 (2026-01-03) added sector 2:** the payload is space-padded to 96 chars. Bytes 48–95 are written **plaintext** to blocks 8–10 under `FF×6` and contain the printer type (`k2`/`k1`/`hi`, lowercase). The sector-2 trailer is never touched. The commit message is "Add support for more creality printers". Nothing shows whether K2 firmware *requires* sector 2. → Read sector 2 of the real Hyper PLA spool before deciding (§7 Q4).
- **Encryption was introduced by a K2 update around Feb 2025.** Tags written before then had to be rewritten. Both references post-date that change.
- **Apr 2026 forum reports:** after a firmware update, the printer misidentified *genuine Creality* spools (Hyper PLA shown as PETG-CF). No cause has been found. This points at the printer's material database rather than the tag format. It matters to us because material IDs we write must exist in the *printer's* DB. Keep `material_database.json` synced from the printer (FW 1.1.5.5+ per-model path, PR #13).
- The `donduce/K2-RFID_newer` fork (our `bcorner13` fork's parent) has had no updates since May 2025. Prefer DnG-Crafts as the reference.

### 1b. `mitchsurp/K2-RFID-Flipper` (reviewed 2026-12-11)

A Flipper Zero app ported from DnG-Crafts. It has one commit, was last pushed 2026-09-30, and has no license, so read it for reference only and don't copy its code. It is a second, independent implementation of the same format, and it confirms our crypto and sector-1 layout. It is not ground truth: nothing in it was measured against a printer.

- **Agrees with us:** `U_KEY`, `D_KEY` and the key derivation are byte-identical (4-byte UID ×4 → AES-128-ECB with `U_KEY` → first 6 bytes). The sector-1 layout matches §2, including the ASCII `0` reserve padding. Its built-in self-test gives a derivation vector: UID `12 34 56 78` → key `F6 A0 67 16 FD 3C` (worth adding to our host tests). All 66 of its material IDs exist in our `material_database.json`, including letter-prefixed ones (`E1001` eSUN, `P1001`–`P1003` Polymaker). It also says to use two tags per spool (§6a).
- **Sector 2 casing differs:** it writes the printer model as uppercase `K2` / `K1` / `HI`, space-padded, in blocks 8–10. DnG v37 writes lowercase. Neither shows the printer needs sector 2, so §7 Q4 is still open; reading blocks 8–10 of a genuine spool settles both the question and the casing.
- **Extra weight step:** 600 g = length code `0198`. It's the same `330 × g / 1000` formula. We only write 250/500/750/1000 g (§7 Q5).
- **Emulation:** the Flipper can present a spool to the CFS reader without a physical tag. That's a cheap way to answer §7 Q1 (padding) and Q5 (2 kg `0660`) without burning tags, if a Flipper is available.
- **Don't copy its write path:** on a blank tag it writes access bits `FF 07 80 69` to block 7 without first checking the existing trailer, and it doesn't read the payload back to verify. Our §3 checks the access bits first and verifies by reading back.
- **Its "Format" overwrites the trailer key without our check:** it zeroes blocks 4–6 and rewrites the sector-1 trailer back to `FF×6`. That's useful for reusing a tag, but our §3 rule (never write a trailer without confirming its access bits) would have to apply if we add something similar.

## 2. Payload

These fields are already produced by `SpoolData::_generateSpooldataString()`:

| Pos | Len | Field | Value written |
|---|---|---|---|
| 0–4 | 5 | Date code | `AB124` (default; same as reference) |
| 5–8 | 4 | Vendor | `0276` (Creality) |
| 9–10 | 2 | Batch | `A2` |
| 11 | 1 | Separator | `1` |
| 12–16 | 5 | **Material ID** | **`FilamentProfile.id`** (e.g. `01001`) — see bug B below |
| 17 | 1 | Color prefix | `0` |
| 18–23 | 6 | Color RGB hex | from profile / picker |
| 24–27 | 4 | Length | `330 * weight_g / 1000`, zero-padded |
| 28–33 | 6 | Serial | random 6 digits |
| 34–47 | 14 | Reserve | ASCII `0` ×14 (DnG v57: `reserve = "00000000000000"`) |

The real Creality tag has `000000` at 34–39, then `05 00 …`. The reference pads with ASCII `0`.
The reference project's users report the K2 accepts its tags. That is a claim we have not verified ourselves (open question 1).

**Clear / translucent colours (unverified).** `material_database.json` gives these as `#RRGGBBAA`:
`AA=00` = Transparent (`#FFFFFF00` on CR-PETG 06001, Hyper PETG 06002, Hyper PC 07002), `AA=80` =
translucent (e.g. `#2125AB80` CR-PETG Transparent Blue). The tag has 6 RGB digits, so we write the
RGB only and drop the alpha: Transparent goes on the tag as `FFFFFF`, the same as White. It may be that
Creality encodes transparency somewhere (perhaps the pos-17 prefix), but we have no reference: as of
2026-11-25 we hadn't seen a factory tag on a clear spool (Hyper PC Transparent ships on a cardboard
spool, untagged). On read-back an opaque name wins over a clear one with the same RGB
(`FilamentDB::productColorName`). If a tagged clear spool turns up, read `box.Tn.color_value` and
the raw payload from Moonraker and update this.

## 3. Write sequence

```
1. Select tag: readPassiveTargetID. Require a 4-byte UID (MIFARE Classic 1K); refuse others.
2. Determine key state:
     a. auth block 7 with derived key  → state = PROVISIONED (re-write)
     b. else re-select tag; auth block 7 with FF×6 → state = BLANK
     c. else → fail "Unknown tag keys" (no writes performed)
3. plaintext[48] = payload, '0'-padded; encrypt as 3 × 16-byte ECB blocks
4. write blocks 4, 5, 6
5. if BLANK:
     read block 7 → trailer
     SAFETY CHECK: trailer[6..8] must equal FF 07 80 (factory transport access bits);
                   otherwise abort — never write a trailer with unknown access conditions
     trailer[0..5]   = derived key  (Key A)
     trailer[10..15] = derived key  (Key B)
     trailer[6..9]   unchanged      (access bits + GPB)
     write block 7
5b. (pending Q4) sector 2: auth FF×6 → write blocks 8–10 plaintext = printer type, space-padded; skip if auth fails
6. verify: re-select, auth block 4 with derived key, read 4–6, decrypt, compare to plaintext
7. return a result enum, not a bool:
     OK | NO_TAG | UNSUPPORTED_TAG | UNKNOWN_KEYS | WRITE_FAILED | TRAILER_UNSAFE | TRAILER_FAILED | VERIFY_FAILED
```

**Why this can't brick a tag:**
- Access bits are never changed. Only the two key fields change, and only when the factory access bits (`FF 07 80`, under which Key A may rewrite the keys) are confirmed.
- **Interrupted after step 4:** the keys are still `FF×6`. The next attempt takes path 2b and finishes the job.
- **Interrupted during step 5:** a MIFARE block write is atomic, so the trailer is either the old one or the new one. Either path 2a or 2b recovers.

## 4. Explicitly out of scope

- Sectors 2–15. The existing `writeTag()` path (the project's v1/v2 format with mirrors, CRC and extended sectors) writes a `TagFormatBlock` with the "K2PF" magic to **block 4**. That would destroy the CFS payload. It must not run against a CFS tag. Moving the project's extension data to other sectors is a separate decision.
- Changing the CFS write-back behaviour of the K2 printer itself.

## 5. Bugs fixed in this branch

| ID | Bug | Fix |
|---|---|---|
| A | `writeCFSTag()` is a stub that returns `true` without writing | Implement §3 |
| B | `SpoolData(FilamentProfile)` writes `meterialType` (`"PLA  "`) into the material-ID field | Use `profile.id` (`"01001"`) |
| C | After a failed auto-read of a blank tag, the next poll reports "Tag removed" while the tag is still on the reader. Write's presence check then fails → long beep | Reproduce with logging first, then re-select or release the PN532 target after a failed read. The reference resets and wakes the PN532 before retrying |
| D | Failure locks the UI for 10 s (`enterError("Tag write failed", 10000)`) with no cause shown | Show the specific result enum on `labelWriteStatus`; keep tap-to-dismiss |
| E | A blank tag shows "Reading..." forever | When sector 1 is all zeros under `FF×6`, report "Blank tag — ready to write" |

## 6. Test plan

1. Spare blank tag → Write → expect `OK`. The serial log shows the BLANK path and the trailer check passing.
2. Lift and replace the tag → auto-read decodes the written payload: material, color, weight.
3. Write again to the same tag → PROVISIONED path, `OK`.
4. Cut power mid-write if practical → the next write recovers (§3).
5. Load the tag in the K2 Plus CFS → the printer shows the correct material, color and weight. **This is the acceptance test.**

## 6a. Tag placement in the CFS (observed 2026-11-09)

The CFS RFID readers sit on the **inner dividers**, one per slot. A tag only reads in a slot when it is
on the spool side that faces that slot's divider, e.g. slot 1 needs the tag on the inside face. Genuine
Creality spools carry **two tags, one per side**, so they read in any slot and either way round. A
single device-written tag on the wrong side looks exactly like a bad tag: Moonraker shows
`vender: unknown` and an empty or `0`-prefixed `material_type` for that slot. **Write two tags per
spool** (one per side), or note which side faces the reader.

The `material_type` prefix in Moonraker looks like a source flag: `1` = read from a tag, `0` = set by
hand or left over (inferred from 4 slots, not confirmed).

## 7. Open questions

1. Padding: ASCII `0` (reference) vs. the `000000` + `05 00…` seen on a real tag. Start with the reference. If the K2 rejects the tag, try matching the real tag byte-for-byte.
2. Date, batch and serial defaults: keep `AB124` / `A2` / random serial, or derive the date from the RTC?
3. Should Write require a confirmation before overwriting a tag that already decodes as a valid CFS spool?
4. Sector 2: does a genuine Creality spool carry data in blocks 8–10? If yes, match it. If it's empty, writing DnG's printer-type string is still harmless (plaintext, default key, trailer untouched).
5. Weight steps (resolved 2026-11-09): the device writes 250/500/750/1000 g only (`include/cfs_weight.h`),
   always the original spool size. Open: does the K2 accept a 2 kg value (`0660`)? Untested.