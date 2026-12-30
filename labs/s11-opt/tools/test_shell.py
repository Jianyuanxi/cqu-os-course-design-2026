#!/usr/bin/env python3
"""Run against lab10 (CONTROL=OFF). stdout is the unmodified UART stream."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import select
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
PROMPT = b"miniEuler # "
STATS = re.compile(
    r"mode=CVAL CNTFRQ=(\d+) target_hz=(\d+) cycles=(\d+) ticks=(\d+) "
    r"hz=(\d+\.\d{2}) error_pct=([+-]\d+\.\d{2}) "
    r"missed=(\d+) events=(\d+) dropped=(\d+)"
)


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def read_prompt(proc):
    data = bytearray()
    deadline = time.monotonic() + 6
    while not data.endswith(PROMPT):
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([proc.stdout], [], [], remaining)[0]:
            raise TimeoutError(f"waiting for prompt after {data[-160:]!r}")
        chunk = os.read(proc.stdout.fileno(), 4096)
        if not chunk:
            raise EOFError("QEMU exited before prompt")
        sys.stdout.buffer.write(chunk)
        sys.stdout.buffer.flush()
        data.extend(chunk)
    require(data.count(PROMPT) == 1, "extra prompt")
    return data[:-len(PROMPT)].decode("ascii").replace("\r", "")


def command(proc, name):
    proc.stdin.write(name.encode("ascii") + b"\r")
    proc.stdin.flush()
    reply = read_prompt(proc)
    echo, separator, body = reply.partition("\n")
    require(separator and echo == name, f"{name!r}: unexpected echo {reply!r}")
    return body.rstrip("\n")


def fixed(numerator, denominator):
    rounded = (numerator * 100 + denominator // 2) // denominator
    return f"{rounded // 100}.{rounded % 100:02d}"


def check_stats(line):
    match = STATS.fullmatch(line)
    require(match, f"bad tstat format or unavailable window: {line!r}")
    freq, target, cycles, ticks = map(int, match.groups()[:4])
    missed, events, dropped = map(int, match.groups()[6:])
    require(freq > 0 and target == 1000 and cycles > 0 and ticks > 0, line)
    require(events <= missed and events <= ticks and bool(missed) == bool(events), line)
    require(dropped == 0, line)
    measured = ticks * freq
    expected = cycles * target
    sign = "-" if measured < expected else "+"
    require(match[5] == fixed(measured, cycles), f"incorrect Hz: {line}")
    error = sign + fixed(abs(measured - expected) * 100, expected)
    require(match[6] == error, f"incorrect error_pct: {line}")
    return freq, cycles, ticks, missed, events


def exercise(proc):
    read_prompt(proc)
    help_text = command(proc, "help")
    for name in ("top", "tick", "help", "tstat"):
        require(re.search(rf"^{name} - \S.+$", help_text, re.M), help_text)
    require(command(proc, "") == "", "empty line produced output")
    for invalid in ("helpx", "tstatx", "topxxx", "tickx", "hel", "tsta"):
        require(command(proc, invalid) == "unknown command", invalid)
    top = command(proc, "top")
    require("Priority" in top and "Total 2 tasks" in top, top)
    for priority in (9, 63):
        require(re.search(rf"^\d+\s+{priority}\s+4096$", top, re.M), top)
    tick = command(proc, "tick")
    require(re.fullmatch(r"Current Tick: \d+", tick), tick)
    time.sleep(0.15)
    first = check_stats(command(proc, "tstat"))
    time.sleep(0.20)
    second = check_stats(command(proc, "tstat"))
    require(first[0] == second[0] and second[1] > first[1] and second[2] > first[2],
            f"clock did not advance consistently: {first}, {second}")
    require(second[3] >= first[3] and second[4] >= first[4], "counter regression")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("elf", type=Path)
    elf = parser.parse_args().elf.resolve(strict=True)
    digest = hashlib.sha256(elf.read_bytes()).hexdigest()
    print(f"source={ROOT / 'lab10/src'} elf={elf} sha256={digest}", file=sys.stderr)
    with subprocess.Popen(["bash", "tools/qemu.sh", str(elf)], cwd=ROOT,
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE) as proc:
        try:
            exercise(proc)
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
    print("PASS S11-B Shell", file=sys.stderr)


if __name__ == "__main__":
    try:
        main()
    except (OSError, EOFError, ValueError) as exc:
        sys.exit(f"FAIL S11-B: {exc}")
