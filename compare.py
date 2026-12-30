"""Compare the built CHRWALL.DLL with the original, whole file and NE segment by segment.

    python3 -I compare.py       exit 0 only if `cmp -s` finds the files identical

The original is extracted again from both vendor archives.  "blanked" counts differing bytes with every relocated
field zeroed in both files, because the stored bytes of such a field are only links in a relocation chain.
"""
import hashlib, io, subprocess, sys, tempfile, zipfile
from pathlib import Path

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / 'tools'))
from ne import NE

BUILT = HERE / 'CHRWALL.DLL'
VENDOR = Path.home().joinpath('Claude/ibw/bbs/software/MAJORBBS-WORLDGROUP/2 Modules/Fun & Information/Graffiti Wall')
SHA = 'aaa0fcdea0fa8126e0ccbfaa167c7b51770c254d6ea70f556d71c5da4ee9aed7'


def blank(image, seg):
    data = bytearray(seg['data'])
    for r in image.rels:
        if r['seg'] == seg['n']:
            data[r['off']:r['off'] + NE.WIDTH[r['type']]] = bytes(NE.WIDTH[r['type']])
    return data


def differing(a, b):
    return sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))


def relocations(image, number):
    return {(r['off'], r['type'], r['add'], r['target']) for r in image.rels if r['seg'] == number}


def segments(ref, new):
    first = ref.segs[0]['start']
    print(f'header and NE tables: {differing(ref.b[:first], new.b[:first])} of {first} bytes differ; names '
          f'{ref.names == new.names}, modules {ref.mods == new.mods}, entries {ref.entries == new.entries}')
    print('seg kind  size(ref/new)  raw  blanked  relocs(ref/new)  sites-and-targets')
    for a, b in zip(ref.segs, new.segs, strict=True):
        x, y = relocations(ref, a['n']), relocations(new, b['n'])
        print(f"{a['n']:3} {'code' if a['code'] else 'data'} {a['size']:6}/{b['size']:<6} "
              f"{differing(a['data'], b['data']):4} {differing(blank(ref, a), blank(new, b)):8}  "
              f"{a['nrel']:6}/{b['nrel']:<6}  {'equal' if x == y else f'-{len(x - y)} +{len(y - x)}'} ({len(x)})")


def main():
    status = 0
    built = BUILT.read_bytes()
    print(f'built      {len(built)} bytes  sha256 {hashlib.sha256(built).hexdigest()}')
    with tempfile.TemporaryDirectory(prefix='chrwall-') as folder:
        for tag in ('b4f455', '62acf4'):
            with zipfile.ZipFile(VENDOR / f'Graffiti Wall - CHRWALL 1.3 DOS [{tag}].zip') as outer, \
                 zipfile.ZipFile(io.BytesIO(outer.read('CHRWALL.ZIP'))) as inner:
                data = inner.read('CHRWALL.DLL')
            assert hashlib.sha256(data).hexdigest() == SHA, 'reference DLL changed'
            ref = Path(folder) / f'{tag}.DLL'
            ref.write_bytes(data)
            code = subprocess.run(['cmp', '-s', str(BUILT), str(ref)]).returncode
            print(f'ref {tag} {len(data)} bytes  sha256 {SHA}  cmp -s exit {code}')
            status |= code
        segments(NE(ref), NE(BUILT))
    return status


if __name__ == '__main__':
    sys.exit(main())
