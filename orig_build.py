"""Build CHRWALL.DLL (Cheersoft Graffiti Wall v1.3, Major BBS DOS) from SRC/ and compare it with the original.

    python3 -I build.py     exit 0 only if every tool succeeded and the DLL is byte-identical

Deletes ref/, obj/ and CHRWALL.DLL first.  Borland C++ 3.1 BCC and TLINK 5.1 and the developer kit's BBSMSX run under
headless DOSBox Staging with the kits mounted read-only.  TLINK's output is the DLL; nothing changes it afterwards.
"""
import hashlib, io, os, re, shutil, subprocess, sys, zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC, OBJ, REF, DLL = HERE / 'SRC', HERE / 'obj', HERE / 'ref', HERE / 'CHRWALL.DLL'
KITS = Path(os.environ.get('RETRO_WORKSPACE', '.')) / 'research/mbbs-62-td/toolchain'
MOUNTS = {
    'b': KITS / 'BC31',     # Borland C++ 3.1: BCC, TLINK 5.1
    'p': KITS / 'RUN286',   # Phar Lap 286|DOS-Extender SDK
    's': KITS / 'kit',      # The Major BBS 6.2x developer kit
}
TOOLS = {
    'BC31/BIN/BCC.EXE': '87c6dfbad817eeca31c069043f08063f7122663e51932ad089e6d1c563450d3b',
    'BC31/BIN/TLINK.EXE': 'ab8b8b96c1bde5ff6f56c8be2c3b928d21ead7430e72b01e3b22f1fa179ad006',
    'RUN286/BC3/LIB/C0PHDLL.OBJ': '6a22aed8ab9307d0263e6b9bcf8e42afc1505c6c0e9d7c04192f6e5bf95c4141',
    'RUN286/BC3/LIB/PHAPI.LIB': '9a3858381611d55bbdcafa8e3fdb797a759badfca3e0e367dc41cfa618c0ff1c',
    'kit/DLIB/GALIMP.LIB': 'f2dbdf67b221abf554a60ee40af86c8bb641edf60a808f9ecf0ab9ef79690e28',
    'kit/DLIB/GSBLIMP.LIB': 'b2d1d7eba42bd060915081db0b826319768f5d003ae807fa6f7b3bd3b3d42701',
    'kit/DLIB/NODEF.DEF': 'a72550954da30018cc25e8d02c589e8dd2236e0c65fd8ee44bc63e59e26797eb',
    'kit/BBSMSX.EXE': 'dec916da1c16a9a57257e068870604518af8cfaa58c7b2611ac7da32d880474f',
    'kit/SRC/MAKDLL.CFG': '2015ef81620e2844a6579e6bb5040f6142fef2e36e1ab0c5c2eeb4e1952cfb24',
}
VENDOR = Path.home().joinpath('Claude/ibw/bbs/software/MAJORBBS-WORLDGROUP/2 Modules/Fun & Information/Graffiti Wall')
ARCHIVES = [f'Graffiti Wall - CHRWALL 1.3 DOS [{tag}].zip' for tag in ('b4f455', '62acf4')]
REFSHA = 'aaa0fcdea0fa8126e0ccbfaa167c7b51770c254d6ea70f556d71c5da4ee9aed7'
CONF = ('[sdl]\noutput=surface\n[dosbox]\nmemsize=32\n[cpu]\ncore=normal\ncpu_cycles=max\n'
        '[mixer]\nnosound=true\n')


def digest(data):
    return hashlib.sha256(data).hexdigest()


def crlf(path, lines):
    path.write_bytes(('\r\n'.join(lines) + '\r\n').encode('ascii'))


def check_inputs():
    """The toolchain is the expected one; SRC/ has no assembler and no code or data written as raw bytes."""
    for name, sha in TOOLS.items():
        assert digest((KITS / name).read_bytes()) == sha, f'{name} is not the expected file'
    for path in sorted(SRC.iterdir()):
        text = path.read_text('ascii')
        assert not re.search(r'\b(asm|_asm|__asm|__emit__|_[ABCD][XHL]|_[SD]I)\b', text), f'{path.name}: assembler'
        assert not re.search(r'(\\x[0-9a-fA-F]{2}){3}', text), f'{path.name}: raw bytes in a string'
        assert not re.search(r'(0x[0-9a-fA-F]+[uUlL]*\s*,\s*){2}0x', text), f'{path.name}: raw bytes in a table'
        assert not re.search(r'\b(unk|bss|loc|sub|pad|byte|word|dword)_', text), f'{path.name}: placeholder name'


def references():
    """Fresh DLL from both archives (they must agree); the message file of the archive the DLL was released with."""
    REF.mkdir()
    for archive in ARCHIVES:
        with zipfile.ZipFile(VENDOR / archive) as outer, \
             zipfile.ZipFile(io.BytesIO(outer.read('CHRWALL.ZIP'))) as inner:
            data, msg = inner.read('CHRWALL.DLL'), inner.read('CHRWALL.MSG')
        assert digest(data) == REFSHA, f'{archive}: another CHRWALL.DLL'
        if archive == ARCHIVES[0]:
            (REF / 'CHRWALL.DLL').write_bytes(data)
            (OBJ / 'CHRWALL.MSG').write_bytes(msg)


def dosbox(batch, timeout=300):
    """Run a batch file in obj/ (drive C:); no window, no sound."""
    home = OBJ / 'home'
    home.mkdir()
    (home / 'dosbox.conf').write_text(CONF)
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    env.pop('DISPLAY', None)
    env.pop('WAYLAND_DISPLAY', None)
    for kind in ('CONFIG', 'STATE', 'CACHE', 'DATA'):
        env[f'XDG_{kind}_HOME'] = str(home / kind.lower())
        (home / kind.lower()).mkdir()
    command = ['timeout', str(timeout), 'dosbox-staging', '-conf', str(home / 'dosbox.conf'), '-noprimaryconf']
    for drive, path in MOUNTS.items():
        command += ['-c', f'mount {drive} "{path}" -ro']
    command += ['-c', f'mount c "{OBJ}"', '-c', 'c:', '-c', batch, '-c', 'exit']
    with (OBJ / 'DOSBOX.LOG').open('w') as log:
        code = subprocess.run(command, env=env, stdin=subprocess.DEVNULL, stdout=log,
                              stderr=subprocess.STDOUT).returncode
    shutil.rmtree(home)
    return code


def build():
    for folder in (OBJ, REF):
        shutil.rmtree(folder, ignore_errors=True)
    DLL.unlink(missing_ok=True)
    OBJ.mkdir()
    references()
    crlf(OBJ / 'CHRWALL.C', (SRC / 'CHRWALL.C').read_text('ascii').splitlines())
    crlf(OBJ / 'INC.CFG', [r'-IC:\;S:\SRC;P:\INC;B:\INCLUDE', '-nC:\\'])
    crlf(OBJ / 'BUILD.LNK', [r'P:\BC3\LIB\C0PHDLL +', 'CHRWALL', 'CHRWALL.DLL', 'CHRWALL.MAP /m',
                             r'P:\BC3\LIB\PHAPI S:\DLIB\GALIMP S:\DLIB\GSBLIMP /Twd /s /n', r'S:\DLIB\NODEF'])
    crlf(OBJ / 'RUN.BAT', ['@echo off', r'path B:\BIN;S:\ '.strip(),
                           r'S:\BBSMSX CHRWALL -o. > MSX.LOG', 'if not exist CHRWALL.H goto end',
                           r'B:\BIN\BCC @S:\SRC\MAKDLL.CFG @INC.CFG CHRWALL.C > BCC.LOG', 'if errorlevel 1 goto end',
                           r'B:\BIN\TLINK @BUILD.LNK > TLINK.LOG', 'if errorlevel 1 goto end',
                           'echo ok > DONE', ':end'])
    code = dosbox('call RUN.BAT')
    for name in ('BCC.LOG', 'TLINK.LOG'):
        if (OBJ / name).exists():
            for line in (OBJ / name).read_text('cp437').splitlines():
                if re.match(r'(Error|Fatal|Warning|Undefined)', line):
                    print(line)
    if code or not (OBJ / 'DONE').exists():
        raise SystemExit(f'build failed (dosbox exit {code}); see {OBJ}')
    shutil.copyfile(OBJ / 'CHRWALL.DLL', DLL)


if __name__ == '__main__':
    check_inputs()
    build()
    sys.exit(subprocess.run([sys.executable, '-I', str(HERE / 'compare.py')]).returncode)
