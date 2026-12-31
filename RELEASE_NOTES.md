# Release Notes — Graffiti Wall (`CHRWALL.DLL`) — Worldgroup 3.x NT Port

## What's Fixed / New in This Release

- **New Worldgroup 3.x NT Port:** Added native 32-bit Worldgroup 3.x NT build (`CHRWALL.DLL`, 16,384 bytes) compiled with Borland C++ 5.0 (`BCC32` + `TLINK32`) and freshly compiled `CHRWALL.MCV` message catalog.
- **256-Channel Safety:** Uses `usroff(usrnum)->pfnacc` under `#ifdef GCWINNT` instead of direct `user[usrnum]` indexing.
- **Btrieve / DFA Record Compatibility:** Preserves exact packed Btrieve record layouts (`struct wallrec` = 252 bytes, `struct reader` = 128 bytes) via `#pragma pack(push, 1)` under `#ifdef GCWINNT`, with compile-time size assertions and `nt/wg3_compat.c` mapping legacy DOS Btrieve calls (`opnbtv`/`setbtv`/`rstbtv`/`acqbtv`/`agebtv`/`agtbtv`/`alebtv`/`qeqbtv`/`insbtv`/`updbtv`/`delbtv`/`clsbtv`) to Worldgroup 3.x DFA APIs.
- **Unified Single-Source Tree:** All NT changes are guarded by `#ifdef GCWINNT` in `SRC/CHRWALL.C`; the DOS build remains 100% byte-identical (`cmp -s` exit 0 against original `CHRWALL.DLL`, 12,437 bytes).

## Built-vs-Copied Asset Manifest (`graffiti-wall-nt-port-nt.zip`)

| File | Source | Description |
|---|---|---|
| `CHRWALL.DLL` | **Built from source** | Worldgroup 3.x NT 32-bit PE DLL (`BCC32` 5.0 + `TLINK32`, exports `_init__chrwall`) |
| `CHRWALL.MCV` | **Built from `CHRWALL.MSG`** | Compiled Worldgroup 3.x NT message catalog (via `WGSMSX.EXE`) |
| `CHRWALL.MSG` | Copied from original v1.3 archive (`b4f455`) | Editable message & configuration definition source |
| `CHRWALL.MDF` | Copied from original v1.3 archive (`b4f455`) | Module Definition File |
| `CHRWALL.VIR` | Copied from original v1.3 archive (`b4f455`) | Virgin Btrieve template for `CHRWALL.DAT` (252-byte records) |
| `CHRWALLU.VIR` | Copied from original v1.3 archive (`b4f455`) | Virgin Btrieve template for `CHRWALLU.DAT` (128-byte records) |
| `CHRWALL.RLN` | Copied from original v1.3 archive (`b4f455`) | Original Cheersoft v1.3 release notes |
| `RELEASE_NOTES.md` | **Authored for this release** | Port changelog, manifest, and sysop installation instructions |

## Sysop Installation

1. Back up your existing `CHRWALL.DLL`, `CHRWALL.MSG`/`CHRWALL.MCV`, `CHRWALL.DAT`, and `CHRWALLU.DAT` files (if upgrading).
2. Unzip `graffiti-wall-nt-port-nt.zip` into your Worldgroup 3.x NT server directory (e.g., `C:\WGSERV`).
3. If installing fresh, ensure `CHRWALL.DAT` and `CHRWALLU.DAT` are initialized from `CHRWALL.VIR` and `CHRWALLU.VIR` (or let Worldgroup's module installer copy them).
4. Run Worldgroup Configuration (`CNF`) to review `CHRWALL` options (`ACTCDE`, `CLNKEY`, `PROFANE`), add the module to your menu tree if desired, and restart the BBS.
5. To reproduce the original unmodified DOS shipping binary, run `python3 build.py --target dos` or check out the frozen `byte-exact` tag in this Git repository.
