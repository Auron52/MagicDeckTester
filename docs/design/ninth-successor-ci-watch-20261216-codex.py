"""Observe three already-pushed Windows runs; never cancel a GitHub job."""
import concurrent.futures, datetime, json, os
from pathlib import Path
import subprocess

P = Path('/workspaces/MagicDeckTester')
W = P / '.claude/worktrees/triple-triad-codex'
O = P / 'build/scratch/claude-orchard/current-recovery-20261216/ninth-successor-ci'
assert not O.exists(), 'Preserve the existing observer and its receipts'
O.mkdir()
now = lambda: datetime.datetime.now(datetime.timezone.utc).isoformat()
runs = {
    49852334860: 'ae57f73e751d5613462f3ecaf36e808e394f9ae6',
    49859231694: '264de9a235afe447203f573a677b8e2134386031',
    49860163930: '3da347f1becc99a2ebafaf437cd79303a9c6f3db',
}
(O / 'receipt.json').write_text(json.dumps(dict(pid=os.getpid(), started=now(),
    runs=runs, stage='OBSERVING_EXISTING_CI_ONLY', no_cancel=True), indent=2) + '\n')

def watch(item):
    rid, head = item
    with (O / (str(rid) + '.log')).open('w') as log:
        rc = subprocess.run(['gh', 'run', 'watch', str(rid), '--interval', '60', '--exit-status'],
            cwd=W, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT).returncode
    data = json.loads(subprocess.check_output(['gh', 'run', 'view', str(rid), '--json',
        'databaseId,headSha,status,conclusion,url,jobs,updatedAt'], cwd=W, text=True))
    assert data['headSha'] == head
    data.update(observer_watch_rc=rc, observed=now())
    (O / (str(rid) + '.terminal.json')).write_text(json.dumps(data, indent=2) + '\n')
    print(json.dumps({k: data[k] for k in ('databaseId', 'headSha', 'status', 'conclusion', 'url')}), flush=True)
    return data

with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
    results = list(pool.map(watch, runs.items()))
assert all(r['status'] == 'completed' for r in results), 'Watch ended without actual terminal verdict'
result = dict(pid=os.getpid(), finished=now(), stage='ACTUAL_CI_TERMINAL_REQUIRES_REVIEW',
    conclusions={r['databaseId']: r['conclusion'] for r in results}, no_cancel=True)
(O / 'terminal.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result), flush=True)
