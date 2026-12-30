"""List the functions of CHRWALL.DLL whose instructions differ from the original (jump targets ignored)."""
import difflib, re, sys
from pathlib import Path
sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / 'tools'))
import disasm


def functions(path, starts):
    out = {s: [] for s in starts}
    for addr, raw, text, refs in disasm.listing(path):
        owner = [s for s in starts if s <= addr]
        if not owner:
            continue
        text = re.sub(r'\s+', ' ', text)
        if re.match(r'(j\w+|call) 0x[0-9a-f]+$', text):
            text = text.split()[0]
        refs = [r if r.startswith(('seg INT 2', '_', 'seg _', 'off _')) else 'INT' for r in refs]
        out[owner[-1]].append((addr, f'{text} {" ".join(refs)}'))
    return out


def map_starts(path):
    lines = Path(path).read_text('cp437').split('Publics by Value')[1].splitlines()
    rows = [re.match(r'\s*0001:([0-9A-F]{4})\s+(?:idle\s+)?(_\w+|\w+)', l, re.I) for l in lines]
    return [(int(m[1], 16), m[2]) for m in rows if m and int(m[1], 16) >= 0x1a8]


if __name__ == '__main__':
    new = map_starts(HERE / 'obj/CHRWALL.MAP')
    source = (HERE / 'SRC/CHRWALL.C').read_text()
    ref = [int(x, 16) for x in re.findall(r'Original address: 0001:([0-9A-F]{4})', source)]
    a = functions(HERE / 'ref/CHRWALL.DLL', ref)
    b = functions(HERE / 'CHRWALL.DLL', [n for n, _ in new])
    for r, (n, name) in zip(ref, new, strict=True):
        x, y = a[r], b[n]
        same = [t for _, t in x] == [t for _, t in y]
        print(f'{r:04X} {n:04X} {name:24} {"same" if same else "DIFFERS"}')
        if not same and '-v' in sys.argv:
            tx, ty = [t for _, t in x], [t for _, t in y]
            for op, i, j, k, l in difflib.SequenceMatcher(None, tx, ty, autojunk=False).get_opcodes():
                if op != 'equal':
                    for q in x[i:j]: print('   - %04x %s' % q)
                    for q in y[k:l]: print('   + %04x %s' % q)
                    print('   ..')
