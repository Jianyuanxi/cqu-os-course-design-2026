"""Run from WSL/Linux after A and B have delivered and stopped testing."""
import fcntl
import hashlib
import json
import os
import platform
import re
import select
import shutil
import subprocess as sp
import sys
import tempfile
import time
from datetime import datetime, timezone
from pathlib import Path

from recompute import matrix, compute

ROOT = Path(__file__).resolve().parents[1]
EVIDENCE = ROOT.parents[1]/'evidence'/'s11-opt'


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def capture(elf, prefix):
    end = time.monotonic()+10
    raw = bytearray()
    with prefix.with_suffix('.err').open('wb') as err:
        p = sp.Popen(['bash','tools/qemu.sh',str(elf)], stdin=sp.DEVNULL,
                     stdout=sp.PIPE, stderr=err)
        try:
            while True:
                left = end-time.monotonic()
                if left <= 0 or not select.select([p.stdout], [], [], left)[0]:
                    return 'timeout'
                chunk = os.read(p.stdout.fileno(), 8192)
                if not chunk:
                    return 'early exit'
                raw.extend(chunk)
                if re.search(rb'(?m)^s11 mode=[^\n]*\n', raw.replace(b'\r', b'')):
                    return 'ok'
        finally:
            p.terminate()
            try:
                p.wait(3)
            except sp.TimeoutExpired:
                p.kill()
                p.wait()
            prefix.with_suffix('.uart').write_bytes(raw)


def record(build, lab, dest, expected):
    dest.mkdir()
    cache = (build/'CMakeCache.txt').read_text().splitlines()
    src = Path(lab,'src').resolve()
    if 'CMAKE_HOME_DIRECTORY:INTERNAL='+str(src) not in cache:
        raise RuntimeError(f'wrong source: {build}')
    for name, val in expected.items():
        if f'{name}:BOOL={val}' not in cache:
            raise RuntimeError(f'wrong {name} in {build}')
    elf = build/'miniEuler.elf'
    (dest/'build.json').write_text(json.dumps(dict(src=str(src), flags=expected,
        elf_sha256=digest(elf), elf_bytes=elf.stat().st_size), indent=2))
    for name in ('build.txt','serial.uart','input.txt','qemu.txt'):
        if (build/name).exists():
            shutil.copy2(build/name, dest/name)
    return elf


def run(dest):
    os.environ.update(LC_ALL='C', PYTHONDONTWRITEBYTECODE='1')
    versions = {exe: sp.check_output([exe,'--version'], text=True).splitlines()[0]
                for exe in ['cmake','aarch64-linux-gnu-gcc','qemu-system-aarch64','python3']}
    sources = {str(p):digest(p) for d in ('lab5','lab10','tools')
               for p in sorted(Path(d).rglob('*')) if p.is_file()}
    (dest/'manifest.json').write_text(json.dumps(dict(origin=str(ROOT), working=str(Path.cwd()),
        system=platform.platform(), tools=versions, sources=sources), indent=2))
    shutil.copy2('tools/recompute.py', dest)
    with (dest/'regression.txt').open('w') as log:
        try:
            sp.run([sys.executable,'tools/check.py','5','5c','10','10c'],
                   stdout=log, stderr=sp.STDOUT, check=True)
        except sp.CalledProcessError:
            if Path('out').exists():
                for f in Path('out').glob('lab*/*'):
                    if f.name in ('serial.uart','build.txt','qemu.txt','input.txt'):
                        shutil.copy2(f, dest/(f.parent.name+'-'+f.name))
            raise
    for case in ('5','5c','10','10c'):
        flags = dict(CONTROL='ON' if case.endswith('c') else 'OFF')
        if case.startswith('5'):
            flags.update(S11_CVAL='ON', S11_DELAY='OFF')
        record(Path('out/lab'+case), 'lab'+case.rstrip('c'), dest/('lab'+case), flags)
    with (dest/'shell-tstat.uart').open('wb') as out, (dest/'shell-test.txt').open('wb') as err:
        sp.run([sys.executable,'tools/test_shell.py','out/lab10/miniEuler.elf'],
               check=True, stdout=out, stderr=err, timeout=60)
    if not (dest/'shell-tstat.uart').stat().st_size:
        raise RuntimeError('empty Shell capture')
    images = {}
    for key in dict.fromkeys(k for k,_ in matrix()):
        mode, hz, delay = key.split('-')
        b = Path('out')/key
        b.mkdir()
        flags = dict(CONTROL=hz=='500', S11_DELAY=delay=='1', S11_CVAL=mode=='CVAL')
        flags = {k:'ON' if v else 'OFF' for k,v in flags.items()}
        with (b/'build.txt').open('w') as log:
            try:
                for cmd in (['cmake','-S','lab5/src','-B',str(b)]+
                            [f'-D{k}={v}' for k,v in flags.items()],
                            ['cmake','--build',str(b),'--parallel','6']):
                    print(*cmd, file=log, flush=True)
                    sp.run(cmd, stdout=log, stderr=sp.STDOUT, check=True)
            except sp.CalledProcessError:
                shutil.copy2(b/'build.txt', dest/(key+'-failure.txt'))
                raise
        images[key] = record(b, 'lab5', dest/key, flags)
    for order,(key,i) in enumerate(matrix(),1):
        prefix = dest/f'{key}-{i:02d}'
        print(order, prefix.name, flush=True)
        status = capture(images[key], prefix)
        prefix.with_suffix('.status').write_text(status+'\n')
    result = compute(dest)
    with (dest/'results.json').open('w') as out:
        replay = sp.run([sys.executable,str(dest/'recompute.py'),str(dest)], stdout=out)
    if result != json.loads((dest/'results.json').read_text()) or replay.returncode:
        raise RuntimeError('see failures in results.json or replay mismatch')


def main():
    required = ['tools/test_shell.py','lab10/src/include/s11_tick.h']
    missing = [f for f in required if not (ROOT/f).is_file()]
    for flag in ('S11_CVAL','S11_DELAY'):
        if flag not in (ROOT/'lab5/src/CMakeLists.txt').read_text():
            missing.append(flag)
    if missing:
        sys.exit('Waiting for A/B: '+', '.join(missing))
    if sys.argv[1:] != ['--frozen']:
        sys.exit('Confirm A/B handoff and idle host before using --frozen')
    EVIDENCE.mkdir(parents=True, exist_ok=True)
    with Path(__file__).open() as lock, tempfile.TemporaryDirectory(prefix='s11-c-') as temp:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        dest = EVIDENCE/datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ')
        dest.mkdir()
        print(dest, flush=True)
        for d in ('lab5','lab10','tools'):
            shutil.copytree(ROOT/d,Path(temp)/d,ignore=shutil.ignore_patterns('__pycache__','*.pyc'))
        os.chdir(temp)
        try:
            run(dest)
        finally:
            os.chdir(ROOT)


if __name__ == '__main__':
    main()
