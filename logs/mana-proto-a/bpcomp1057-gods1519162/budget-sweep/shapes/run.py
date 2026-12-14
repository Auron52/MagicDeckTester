import concurrent.futures, hashlib, json, os, pathlib, subprocess, time
root = pathlib.Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-fd')
scratch = pathlib.Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/bpcomp1057')
out = scratch / 'gods-shapes'
binary = scratch / 'mtg-bpc1'
base = json.loads((scratch / 'gods-dump/manifest.json').read_text())['jobs'][0]
assert hashlib.sha256(binary.read_bytes()).hexdigest() == '7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0'
assert subprocess.check_output(['git', 'rev-parse', 'HEAD:src'], cwd=root, text=True).strip() == '52a5f8bed028212baecd3a60f60c2d49c474fca4'

def run(mode):
    d = out / mode
    d.mkdir(parents=True, exist_ok=True)
    job = dict(base)
    job['name'] = f'{mode}__Gods_1519162_b20'
    (d / 'manifest.json').write_text(json.dumps({'same_seed_inflight': 0, 'jobs': [job]}, indent=2) + '\n')
    env = os.environ.copy()
    env.update({'MTG_BP_DEV_SEQ_ALL': '1' if mode == 'on' else '0',
                'MTG_BP_WAVE_SHAPES': '1', 'MTG_P16_TRACE': '1',
                'MTG_P17_LEDGER': '1', 'MTG_DUMP_UNITS': '1', 'MTG_FD_ORACLE': '1'})
    with (d / 'batch.out').open('w') as stdout, (d / 'batch.err').open('w') as stderr:
        rc = subprocess.run(['bash', 'scripts/box_lane.sh', '--slots', '1', '--cap-gb', '8', '--', str(binary), '--batch', str(d / 'manifest.json'), '--threads', '1', '--game-log-dir', str(d / 'wins')], cwd=root, env=env, stdout=stdout, stderr=stderr).returncode
    (d / 'meta.json').write_text(json.dumps({'status': 'COMPLETE' if rc == 0 else 'FAILED', 'engine_exit': rc,
         'binary_sha256': '7b9a54c5571f1154517ce05ada0b71111dcadb6e6f4ee8af71eaf4459f356cc0',
         'source_tree': '52a5f8bed028212baecd3a60f60c2d49c474fca4', 'mode': mode,
         'scope': 'Gods 1519162 b20 breakpoint wave shape diagnostics, print-only'}, indent=2) + '\n')
    return mode, rc

with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
    for result in pool.map(run, ('off', 'on')):
        print(result, flush=True)
