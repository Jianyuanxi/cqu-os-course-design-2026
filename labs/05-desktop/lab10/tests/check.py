"""Run the normal shell and a separate scheduler test image, without replacing course logs."""
from services import check_services
from pathlib import Path
import os
import re
import select
import subprocess as sp
import time

os.chdir(Path(__file__).resolve().parents[2])
if not __debug__:
    raise SystemExit("Assertions must be enabled")


def run(probe):
    name = "scheduler" if probe else "shell"
    folder = Path("out/kernel") / name
    folder.mkdir(parents=True, exist_ok=True)
    with (folder / "build.txt").open("w") as log:
        for args in (["-S", "lab10/src", "-B", str(folder), "-DCONTROL=OFF",
                      "-DKERNEL_TESTS=" + ("ON" if probe else "OFF")],
                     ["--build", str(folder), "--parallel", "6"]):
            sp.run(["cmake", *args], stdout=log, stderr=sp.STDOUT, check=True)
    raw = bytearray()
    prompt = b"miniEuler # "
    with (folder / "qemu.txt").open("w") as err:
        proc = sp.Popen(["bash", "tools/qemu.sh", str(folder / "miniEuler.elf")],
                        stdin=sp.PIPE, stdout=sp.PIPE, stderr=err)

        def read_until(token, count=1):
            deadline = time.monotonic() + 8
            while raw.count(token) < count:
                if time.monotonic() > deadline or proc.poll() is not None or b"FAIL" in raw:
                    raise RuntimeError((name, token, raw[-400:]))
                if select.select([proc.stdout], [], [], 0.1)[0]:
                    raw.extend(os.read(proc.stdout.fileno(), 4096))

        def command(text, prompts=1):
            start = len(raw)
            target = raw.count(prompt) + prompts
            proc.stdin.write(text.encode() + b"\r")
            proc.stdin.flush()
            read_until(prompt, target)
            return bytes(raw[start:]).replace(b"\r", b"")

        try:
            read_until(prompt)
            if probe:
                read_until(b"KERNEL TESTS OK")
                assert b"FAIL" not in raw
                print(raw[raw.index(b"PASS"):].decode().replace("\r", "").strip())
            else:
                assert b"sleep N" in command("help")
                for bad in ("helpfoo", "sleepx", "statsx"):
                    assert b"unknown command" in command(bad)
                for bad in ("sleep", "sleep ", "sleep -1", "sleep 12x", "sleep 10001", "sleep 4294967296"):
                    assert b"usage: sleep" in command(bad)
                for ticks in (0, 1, 20, 100):
                    reply = command(f"sleep {ticks}\rtick", 2)
                    match = re.search(rb"requested=(\d+) elapsed=(\d+) ticks.*Current Tick:", reply, re.S)
                    assert match and int(match[1]) == ticks and int(match[2]) >= ticks, reply
                stats = command("stats")
                samples = int(re.search(rb"Samples: (\d+)", stats)[1])
                rows = re.findall(rb"(\d+)\t(RUN|READY)\t(\d+)\t(\d+\.\d)%", stats)
                assert len(rows) == 2 and sum(int(r[2]) for r in rows) == samples, stats
                assert sum(int(r[2]) for r in rows if r[1] == b"READY") >= 121, stats
                assert abs(sum(float(r[3]) for r in rows) - 100) < 0.11
                assert b"Total 2 tasks" in command("top")
                print("PASS shell, argument validation, queued input, delay and CPU samples")
                check_services(command)
        finally:
            proc.terminate()
            proc.wait(timeout=5)
            (folder / "serial.uart").write_bytes(raw)


run(False)
run(True)
