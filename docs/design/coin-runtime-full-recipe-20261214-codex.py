#!/usr/bin/env python3
"""Reviewable, not automatically launched, source-pinned Coin mismatch recipe.

Default only PREPARES a single pooled manifest (360 games, including d0 sanity).
--run requires matching PGO provenance and the common BIG lock; no builds or GT writes.
"""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[2]
SOURCE = 'c9aec00fb0c0af967049a904d9ab6256edc08f6b'
TESTS = '0d3eef11ffbac83c515f868f3af1ec8789eb1d2a'
INPUTS = {
    'decks/Coin Flip/Coin Flip.cod': 'b30f14df929fe24dda725410437b7b50103449f2ed6f3158144b5d42b51b1241',
    'decks/Coin Flip/Coin Flip.profile.json': 'a2e51a95edd0909bc67901cac7f78baf5794974e235315f9c680630dbf69d18f',
    'src/cards/data/cards.json': '3f4052bb8d0354098b833cc1e23d4694405b4b47179dd99d6889992a02034748',
}
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def git(*args):
    return subprocess.check_output(['git', '-C', str(ROOT), *args], text=True).strip()

def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--binary', required=True, type=Path)
    ap.add_argument('--sha256', required=True)
    ap.add_argument('--scratch', required=True, type=Path)
    ap.add_argument('--pgo-stamp', type=Path)
    ap.add_argument('--rss-cap-gb', type=int, default=16)
    ap.add_argument('--run', action='store_true')
    args = ap.parse_args()
    binary = args.binary.resolve()
    assert git('rev-parse', 'HEAD:src') == SOURCE, 'Source changed: review pins and evidence first'
    assert git('rev-parse', 'HEAD:test') == TESTS, 'Test tree changed: review first'
    assert not git('status', '--porcelain', '--', 'src', 'test'), 'Dirty src/test'
    assert sha(binary) == args.sha256, 'Executable hash mismatch'
    for path, digest in INPUTS.items():
        assert sha(ROOT / path) == digest, f'Input changed: {path}'
    apparatus = ROOT/'decks/Coin Flip'
    assert {p.name for p in apparatus.iterdir() if p.is_file()} == {'Coin Flip.cod','Coin Flip.profile.json'}, 'Deck apparatus changed: review before baseline verification'
    common = Path(git('rev-parse', '--path-format=absolute', '--git-common-dir')).parent
    volume = (common / 'build').resolve()
    scratch = args.scratch.resolve()
    assert scratch.is_relative_to(volume), 'Scratch must be on the build volume'
    scratch.mkdir(parents=True, exist_ok=False)  # preserve every prior run
    jobs = [dict(name=f's{seed}d{depth}', deck=str(ROOT/'decks/Coin Flip/Coin Flip.cod'),
                 profile=str(ROOT/'decks/Coin Flip/Coin Flip.profile.json'), games=60,
                 seed=seed, depth=depth, budget_ms=0 if depth == 0 else 20,
                 ignore_play_profile=True, max_turns=8)
            for seed in [7001, 8001] for depth in [0, 3, 5]]
    manifest = scratch/'manifest.json'
    manifest.write_text(json.dumps({'jobs':jobs}, indent=2)+'\n')
    receipt = dict(stage='PREPARED_ONLY', source=SOURCE, tests=TESTS,
                   binary=str(binary), binary_sha256=args.sha256, inputs=INPUTS,
                   manifest_sha256=sha(manifest), expected_games=360,
                   threads=len(os.sched_getaffinity(0)))
    report = scratch/'receipt.json'
    def save(): report.write_text(json.dumps(receipt, indent=2)+'\n')
    save()
    if not args.run:
        print(json.dumps(receipt, indent=2))
        return 0
    assert args.pgo_stamp and args.pgo_stamp.read_text().strip() == SOURCE, 'Matching PGO stamp required'
    assert binary.parent == args.pgo_stamp.resolve().parent and binary.parent.name == 'PGO', 'Use the stamped PGO executable'
    assert args.rss_cap_gb > 0
    receipt['pgo_stamp'] = str(args.pgo_stamp.resolve())
    env = dict(os.environ, MTG_FLAG_NONCONV='1', MTG_FD_ORACLE='1', MTG_DUMP_WINS='1',
               MTG_RSS_CAP_GB=str(args.rss_cap_gb))
    with (volume/'scratch/claude_box.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        need = (args.rss_cap_gb + 2) * 1024**2
        while True:
            mem = dict((k.rstrip(':'), int(v.split()[0])) for k,v in
                       (line.split(':',1) for line in Path('/proc/meminfo').read_text().splitlines()))
            assert need <= mem['MemTotal'], 'Requested memory admission can never fit'
            if mem['MemAvailable'] >= need:
                break
            print('Waiting for memory admission before Coin runtime batch', flush=True)
            time.sleep(30)
        assert sha(binary) == args.sha256, 'Executable changed while waiting'
        assert git('rev-parse', 'HEAD:src') == SOURCE
        assert not git('status', '--porcelain', '--', 'src', 'test')
        for path, digest in INPUTS.items():
            assert sha(ROOT/path) == digest, f'Input changed while waiting: {path}'
        assert {p.name for p in apparatus.iterdir() if p.is_file()} == {'Coin Flip.cod','Coin Flip.profile.json'}
        receipt.update(stage='RUNNING', pid=os.getpid(), started=time.time(), rss_cap_gb=args.rss_cap_gb); save()
        with (scratch/'stdout.log').open('w') as out, (scratch/'stderr.log').open('w') as err:
            child = subprocess.Popen([str(binary), '--batch', str(manifest), '--threads', str(receipt['threads'])],
                                     cwd=ROOT, env=env, stdout=out, stderr=err)
            receipt['engine_pid'] = child.pid; save()
            receipt['rc'] = child.wait()
    log = (scratch/'stdout.log').read_text()+'\n'+(scratch/'stderr.log').read_text()
    ids = re.findall(r'\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)', log)
    expected = {(job['name'], str(gi)) for job in jobs for gi in range(60)}
    receipt.update(finished=time.time(), flags=[line for line in log.splitlines()
                   if '[nonconv]' in line or '[fd-diverge]' in line],
                   complete_ids=len(ids)==360 and {(name,gi) for name,gi,_ in ids}==expected,
                   provenance_unchanged=(sha(binary)==args.sha256 and
                       git('rev-parse','HEAD:src')==SOURCE and git('rev-parse','HEAD:test')==TESTS and
                       not git('status','--porcelain','--','src','test') and
                       all(sha(ROOT/path)==digest for path,digest in INPUTS.items()) and
                       {p.name for p in apparatus.iterdir() if p.is_file()} == {'Coin Flip.cod','Coin Flip.profile.json'}))
    receipt['stage'] = ('COMPLETE_CLEAN' if receipt['rc']==0 and receipt['complete_ids']
                        and not receipt['flags'] and receipt['provenance_unchanged'] else 'FAILED_REVIEW_REQUIRED')
    save(); print(json.dumps(receipt, indent=2))
    return 0 if receipt['stage']=='COMPLETE_CLEAN' else 1
if __name__ == '__main__':
    sys.exit(main())
