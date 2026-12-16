import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tarfile

ROOT = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
OLD = Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a/logs/mana-proto-a/diagnostics885-901/evidence.tar.gz')
OUT = ROOT / 'build/scratch/mana-proto-a/candidate-combined/conv-current-20261216'
BIN = ROOT / 'build/PGO/mtg'
with tarfile.open(OLD, 'r:gz') as tf:
    old = json.load(tf.extractfile('conv896/manifest.json'))
for job in old['jobs']:
    if '@augideal__' in job['name']:
        job['flags'].update(MTG_AUGMENT_NONBINDING_BOUND=True, MTG_AUGMENT_NO_PLAN_PRICE=True,
                            MTG_AUGMENT_LAZY_CAND_RESET=True)
    else:
        job['flags'].update(MTG_AUGMENT_NONBINDING_BOUND=False, MTG_AUGMENT_NO_PLAN_PRICE=False,
                            MTG_AUGMENT_LAZY_CAND_RESET=False)
old['same_seed_inflight'] = 0
(OUT / 'manifest.json').write_text(json.dumps(old, indent=2) + '\n')
meta = {'started_utc': dt.datetime.now(dt.timezone.utc).isoformat(),
        'source': subprocess.check_output(['git','rev-parse','HEAD'], cwd=ROOT, text=True).strip(),
        'source_tree': subprocess.check_output(['git','rev-parse','HEAD:src'], cwd=ROOT, text=True).strip(),
        'binary_sha256': hashlib.sha256(BIN.read_bytes()).hexdigest(),
        'old_archive': str(OLD), 'workers': 32, 'rss_cap_gb': 28,
        'jobs': len(old['jobs']), 'games': sum(j['games'] for j in old['jobs']),
        'env': {'MTG_BP_DEV_SEQ_ALL':'1', 'MTG_DVS_DEFER_DEPTH_GUARD':'1',
                'MTG_AUGMENT_HASTE_SPLIT':'1','MTG_EDF_EMPTY_M2_MIRROR':'1',
                'MTG_MANA_ORACLE':'2','MTG_RESOURCE_BOARD_CHECK':'1','MTG_RSS_CAP_GB':'28'}}
(OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
env = dict(os.environ, **meta['env'])
pat = re.compile(r'^\[mana-oracle\] (?P<cls>[A-Z-]+) seed=\d+ job=(?P<job>\S+)')
selected = {'ENUM-GAP','APPLY-DROP','ORACLE-GAP','CAPPED','CAPPED-DECISION','UNMODELED',
            'APPLY-DROP-ORDER','DOMINATED-CREATURE','DOMINATED-HASTE','HIDDEN-INFO'}
counts = {}
with (OUT / 'run.out').open('w') as so, (OUT / 'run.err').open('w') as se:
    p = subprocess.Popen([str(BIN), '--batch', str(OUT/'manifest.json'), '--threads', '32'],
                         stdout=so, stderr=subprocess.PIPE, cwd=ROOT, env=env, text=True,
                         errors='replace', bufsize=1)
    meta['engine_pid'] = p.pid
    (OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
    for line in p.stderr:
        m = pat.match(line)
        if not m:
            se.write(line)
            continue
        if m['cls'] == 'DECISION':
            continue
        key = (m['job'].split('__')[0], m['cls'])
        counts[key] = counts.get(key,0) + 1
        if m['cls'] in selected and counts[key] <= 3000:
            se.write(line)
        else:
            se.write(f'[mana-oracle] {m["cls"]} seed=0 job={m["job"]}\n')
    rc = p.wait()
meta['engine_exit'] = rc
meta['completed_utc'] = dt.datetime.now(dt.timezone.utc).isoformat()
(OUT / 'meta.json').write_text(json.dumps(meta, indent=2) + '\n')
(OUT / 'DONE').write_text(f'rc={rc}\n')
print(json.dumps({'rc':rc,'out':str(OUT)}, indent=2), flush=True)
