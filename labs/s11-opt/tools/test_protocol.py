"""Synthetic protocol checks only. Never write course evidence."""
import json
import subprocess
import sys
import tempfile
from pathlib import Path
from recompute import compute, matrix, parse


def fixture(key):
    mode, rate, delay = key.split('-')
    n = int(rate)//20
    rows = ''.join(f'sample={i} cycles={i*50000} ticks={i*n}\n\r' for i in range(1,11))
    return (f'rate={rate} freq=1000000\n\r'+rows+
            f's11 mode={mode} delay={delay} missed=0 events=0 injected={n*10//50*int(delay)}\n\r').encode()


with tempfile.TemporaryDirectory(prefix='s11-protocol-') as tmp:
    folder = Path(tmp)
    assert len(set(matrix())) == 80
    for key,i in matrix():
        base = folder/f'{key}-{i:02d}'
        base.with_suffix('.uart').write_bytes(fixture(key))
        base.with_suffix('.status').write_text('ok')
    result = compute(folder)
    assert len(result['rounds']) == 80
    assert all(g['success']==10 and g['sd_hz']==g['drift_ms']==g['error_pct']==0
               for g in result['summary'].values())
    assert json.loads(subprocess.check_output([sys.executable,'-B',
        str(Path(__file__).with_name('recompute.py')),tmp])) == result
    base.with_suffix('.status').write_text('timeout')
    assert compute(folder)['summary'][key]['failed']==1
    sample = fixture('CVAL-1000-1')
    for bad in (sample[:-5], sample.replace(b'CVAL', b'TVAL'),
                sample.replace(b'injected=10',b'injected=0'),
                sample.replace(b'events=0', b'events=1'),
                sample.replace(b'sample=2', b'sample=1')):
        try:
            parse('CVAL-1000-1',bad)
        except ValueError:
            continue
        raise AssertionError(bad)
    print('80 synthetic rounds, replay, timeout and malformed data checks passed')
