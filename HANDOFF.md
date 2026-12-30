# Graffiti Wall 1.3 for The Major BBS (DOS): HANDOFF (2026-12-23)

**Status: byte-identical.** `CHRWALL.DLL` is TLINK's own output, 12,437 bytes, `cmp -s` exit 0.
SHA-256, built and released: `aaa0fcdea0fa8126e0ccbfaa167c7b51770c254d6ea70f556d71c5da4ee9aed7`.

    python3 -I build.py         # deletes ref/, obj/ and the DLL, rebuilds, compares; exit 0 = identical
    python3 -I compare.py       # cmp -s against a fresh extraction from both archives, then NE segments
    python3 -I tools/fdiff.py   # function by function (13 of 13 the same, at the same addresses)

## Reference

Both archives, `CHRWALL 1.3 DOS [b4f455]` and `[62acf4]`, hold the same `CHRWALL.DLL` (1995-10-09 12:50).
They differ in `CHRWALL.MSG` and `CHRWALL.RLN`, which `[62acf4]` has in versions of 1996-05-06. The message names and their
order are the same in both, so either gives the same DLL. The build uses `[b4f455]`'s. The archives are only read.

## Toolchain

A Major BBS 6.2x module, older than the sibling Cheersoft Fileviewer (Worldgroup 2, Borland C++ 4.52, linker version 6.1);
that toolchain does not apply. The linker version in this NE header is 5.10. `build.py` checks the hash of every tool.

- Borland C++ 3.1 `BCC`, `TLINK` 5.1, under headless DOSBox Staging; kits in `research/mbbs-62-td/toolchain`.
- The Major BBS 6.2x developer kit: headers, `BBSMSX` (makes `CHRWALL.H`), `GALIMP`, `GSBLIMP`, `NODEF.DEF`.
- Phar Lap 286: the stock `BC3\LIB\C0PHDLL.OBJ` and `PHAPI.LIB`. No reconstructed start-up object is needed.
- Flags, the kit's unchanged `MAKDLL.CFG`: `-2 -P-c -d -mh! -h -Tt -O -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g255`
  and its warning switches. No compiler warnings.
- Link: `C0PHDLL CHRWALL`, libraries `PHAPI GALIMP GSBLIMP`, `/m /Twd /s /n`, `NODEF.DEF`.

No inline assembly, no raw hex data, no post-link step.

## Source

`SRC/CHRWALL.C`: 13 functions, three structs. Names come from the export table, message file and SDK where they exist there;
the others are descriptive. Identical bytes do not prove identical source.

Forms the match depends on:

- the uninitialised globals are in the reverse of their order in memory;
- `walstt`: no `break` after the last case (with one, 3 bytes too many);
- `walglo`: `atoi`, which Borland defines as `((int) atol(s))`.

## Found in the original, and kept

- `;wall <number>` is read as an `int`, so numbers above 32767 do not work.
- `walfin` closes `CHRWALL.DAT` but not `CHRWALLU.DAT`.
- `CHRWALLU.DAT` counts are written but never used to resume reading.
- `usrpage` ends its loop with 24, not 20, so that is what the count then says.
- `walhup` selects the reader file twice and restores once.
- `regtab` has three values at the end that nothing uses.

## Before sharing

`gencode` and `regtab` are the vendor's activation check. `obj/` holds the vendor's message file and `ref/` the vendor's DLL.
Keep this folder out of the clean-room repositories.

Not done: the DLL was not run on a BBS. Nothing outside this directory was changed, and nothing was committed.
