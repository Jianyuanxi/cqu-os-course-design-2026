"""Recompute S11 results using only the archived UART captures and run records."""
import json
import re
import statistics
import sys
from pathlib import Path


def matrix():
    for i in range(1, 11):
        for hz in (1000, 500):
            for delay in (0, 1):
                for mode in (('TVAL', 'CVAL') if i % 2 else ('CVAL', 'TVAL')):
                    yield f'{mode}-{hz}-{delay}', i


def parse(key, raw):
    mode, rate, flag = key.split('-')
    hz, delay = int(rate), int(flag)
    s = raw.decode().replace('\r', '')
    headers = re.findall(r'^rate=(\d+) freq=(\d+)$', s, re.M)
    rows = [tuple(map(int, r)) for r in re.findall(
        r'^sample=(\d+) cycles=(\d+) ticks=(\d+)$', s, re.M)]
    stats = re.findall(r'^s11 mode=(TVAL|CVAL) delay=([01]) missed=(\d+) events=(\d+) injected=(\d+)\n', s, re.M)
    if len(headers) != 1 or headers[0][0] != rate or int(headers[0][1]) <= 0:
        raise ValueError('bad rate or CNTFRQ')
    freq = int(headers[0][1])
    if [r[0] for r in rows] != list(range(1, 11)) or any(
            a[1] >= b[1] or a[2] > b[2] for a, b in zip(rows, rows[1:])):
        raise ValueError('invalid samples')
    _, cycles, ticks = rows[-1]
    if cycles * 2 < freq or ticks <= rows[0][2]:
        raise ValueError('invalid window')
    if len(stats) != 1 or stats[0][:2] != (mode, flag):
        raise ValueError('missing or mismatched s11 trailer')
    missed, events, injected = map(int, stats[0][2:])
    if (not delay and injected) or (delay and (not injected or abs(injected*50-ticks) >= 50)):
        raise ValueError('invalid injection count')
    if events > ticks or events > missed or bool(events) != bool(missed):
        raise ValueError('inconsistent counters')
    if mode == 'TVAL' and missed:
        raise ValueError('unexpected TVAL skip')
    measured = ticks * freq / cycles
    return dict(hz=measured, error_pct=100*(measured-hz)/hz,
                drift_ms=1000*(cycles/freq-ticks/hz), injected=injected,
                missed=missed if mode == 'CVAL' else None,
                events=events if mode == 'CVAL' else None)


def compute(folder):
    groups, rounds = {}, {}
    for key, i in matrix():
        name = f'{key}-{i:02d}'
        values = groups.setdefault(key, [])
        try:
            status = (folder/(name+'.status')).read_text().strip()
            if status != 'ok':
                raise ValueError(status or 'missing status')
            row = parse(key, (folder/(name+'.uart')).read_bytes())
            values.append(row)
            rounds[name] = row
        except (OSError, ValueError) as exc:
            rounds[name] = {'failure': str(exc)}
    summary = {}
    for key, rows in groups.items():
        n = len(rows)
        stats = summary[key] = dict(success=n, failed=10-n)
        if n:
            stats.update({k: statistics.mean(r[k] for r in rows) for k in ('hz','error_pct','drift_ms')})
            stats['sd_hz'] = statistics.stdev(r['hz'] for r in rows) if n > 1 else None
            stats['max_abs_error_pct'] = max(abs(r['error_pct']) for r in rows)
            for k in ('missed','events','injected'):
                stats[k] = sum(r[k] for r in rows) if rows[0][k] is not None else None
    return dict(summary=summary, rounds=rounds)


if __name__ == '__main__':
    result = compute(Path(sys.argv[1]))
    print(json.dumps(result, indent=2, sort_keys=True))
    sys.exit(any(g['failed'] for g in result['summary'].values()))
