#!/usr/bin/env python3
"""Start the prepared sixth heldout block after the fifth chain exits cleanly."""

import argparse
import datetime
import hashlib
import json
import os
import subprocess
import time
from pathlib import Path


MAIN = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
S8 = Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
BASE = MAIN / 'logs/mana-proto-a/bpcomp1057-depth-guard'
FIFTH = S8 / 'bpcomp1057dg-full-shipped-1533000'
FIFTH_LOG = S8 / 'bpcomp1057dg-full-shipped-1533000.log'
SIXTH = S8 / 'bpcomp1057dg-full-shipped-1534000'
SIXTH_LOG = S8 / 'bpcomp1057dg-full-shipped-1534000.log'
SIXTH_SCRIPT = BASE / 'run-full-shipped-1534000.sh'
FIFTH_PID = 1011071
FIFTH_ENGINE_PID = 1011141
FIFTH_MANIFEST_SHA = '65162ad4b234715505e707282b0de6a0f6de2d5e6f75afcc2c027e4a6ac58103'
SIXTH_MANIFEST_SHA = '801a97342e74300e8e1b65a87356e497d870686af7f11d564ec0abccabc74048'
MIN_AVAILABLE_GIB = 18


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def sha256(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def process_state(pid):
    proc = Path(f'/proc/{pid}')
    try:
        state = (proc / 'stat').read_text().split(') ', 1)[1][0]
        cmd = (proc / 'cmdline').read_bytes().replace(b'\0', b' ').decode()
    except FileNotFoundError:
        return None, ''
    return state, cmd


def fifth_live():
    state, cmd = process_state(FIFTH_PID)
    if state in (None, 'Z'):
        return False
    assert 'run-full-shipped-1533000.sh' in cmd, (FIFTH_PID, cmd)
    return True


def available_gib():
    row = next(line.split() for line in Path('/proc/meminfo').read_text().splitlines()
               if line.startswith('MemAvailable:'))
    assert row[2] == 'kB'
    return int(row[1]) / (1024 ** 2)


def check_ready():
    assert not fifth_live(), 'fifth launcher is still live'
    engine_state, engine_cmd = process_state(FIFTH_ENGINE_PID)
    assert engine_state in (None, 'Z'), (FIFTH_ENGINE_PID, engine_state, engine_cmd)
    assert FIFTH_LOG.read_text().splitlines()[-1] == 'final rc=0 (engine 0)'
    meta = json.loads((FIFTH / 'meta.json').read_text())
    result = json.loads((FIFTH / 'result.json').read_text())
    assert meta['status'] == result['status'] == 'COMPLETE'
    assert meta['engine_own_exit'] == 0
    assert meta['jobs'] == 13800 and meta['games'] == 138000
    assert result['games_per_arm'] == 1000 and len(result['decks']) == 69
    assert sha256(FIFTH / 'manifest.json') == FIFTH_MANIFEST_SHA
    assert not SIXTH.exists() and not SIXTH_LOG.exists()
    assert SIXTH_MANIFEST_SHA in SIXTH_SCRIPT.read_text()
    available = available_gib()
    assert available >= MIN_AVAILABLE_GIB, f'only {available:.1f} GiB available'
    return available


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true', help='report current readiness without launching')
    args = parser.parse_args()
    assert os.getuid() == os.stat(SIXTH_SCRIPT).st_uid
    if args.check:
        state, cmd = process_state(FIFTH_PID)
        print(json.dumps({'fifth_pid': FIFTH_PID, 'state': state, 'cmd': cmd,
                          'fifth_live': fifth_live(), 'available_gib': available_gib(),
                          'sixth_output_exists': SIXTH.exists() or SIXTH_LOG.exists()}))
        return
    print(f'{now()} waiting on fifth launcher PID {FIFTH_PID}', flush=True)
    while fifth_live():
        time.sleep(30)
    available = check_ready()
    print(f'{now()} fifth COMPLETE; {available:.1f} GiB available; launching sixth', flush=True)
    rc = subprocess.call(['bash', str(SIXTH_SCRIPT)], cwd=MAIN)
    print(f'{now()} sixth chain exited {rc}', flush=True)
    raise SystemExit(rc)


if __name__ == '__main__':
    main()
