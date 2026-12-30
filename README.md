# Graffiti Wall (`CHRWALL.DLL`)

Unified MajorBBS / Worldgroup source repository (DOS + NT + support utilities).

## Status Summary

| Field | Value |
|---|---|
| **Module / Game** | Graffiti Wall |
| **DLL / Binary ID(s)** | `CHRWALL.DLL` |
| **Version(s)** | 1.3 |
| **DOS Platform** | Yes (BC++ 3.1/4.52 NE16) |
| **NT Platform** | No |
| **DOS Byte-Exact** | Whole-DLL Exact |
| **NT Byte-Exact** | N/A |
| **Humanization** | Full |
| **Source Unification** | Single-platform clean repository |
| **Support Utilities** | None |

## Build & Verification

```bash
python3 build.py                 # build & verify all targets (DOS, NT, utils)
python3 build.py --target dos    # DOS only (or BUILD_TARGET=dos)
python3 build.py --target nt     # NT only  (or BUILD_TARGET=nt)
python3 build.py --target utils  # support utilities only
```

Original per-target handoff and recovery notes are preserved in `dos/`, `nt/`, `utils/`, or `docs/`.

## Known Original Bugs & DOS/NT Divergences (For Future Light-Patch Pass)

> Kept verbatim in this repository to preserve byte-exactness (`cmp -s` exit 0). Planned for cleanup in a future light-patch branch.

- **Preserved original bugs / `(sic)` quirks:**
  - `CHRWALL.C`: /* (sic) any value past the end */
  - `CHRWALL.C`: /* (sic) set twice, restored once */
  - `CHRWALL.C`: /* (sic) rdrbb is left open */
- **Documented match-only forms, quirks & divergences (from original handoff/recovery docs):**
  - *Reference:*
    - the uninitialised globals are in the reverse of their order in memory;
    - `walstt`: no `break` after the last case (with one, 3 bytes too many);
    - `walglo`: `atoi`, which Borland defines as `((int) atol(s))`.

