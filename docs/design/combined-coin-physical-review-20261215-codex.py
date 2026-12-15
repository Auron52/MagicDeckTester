"""Terminal physical audit for final6b Coin gates; no engine, approval or GT write."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('phase', choices=('overnight', 'tiebreak'))
ap.add_argument('--review', action='store_true')
args = ap.parse_args()
if not args.review:
    print('PREPARED_NOT_RUN: terminal-only physical review; no launch, approval or GT write')
    raise SystemExit(0)

P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/triple-viewer-readiness-codex'
O = P/f'logs/Coin_Flip_generation/combined-{args.phase}-20261215'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
read = lambda p: json.loads(p.read_text())
git = lambda *a: subprocess.check_output(['git', *a], cwd=R, text=True).strip()
r = read(O/'receipt.json')
assert r['phase']==args.phase
assert r['stage']=='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW'
assert r['returncode'] in ((0, 1) if args.phase=='overnight' else (0,))
assert not r.get('guard_fired') and not r['gt_accepted'] and not r['generation_ready']
for k in ('pid', 'child_pid'):
    assert not Path('/proc/'+str(r[k])).exists(), k
for proc in Path('/proc').iterdir():
    if not proc.name.isdigit():
        continue
    try:
        fields=(proc/'stat').read_text().split(') ', 1)[1].split()
    except (FileNotFoundError, ProcessLookupError):
        continue
    assert fields[0]=='Z' or int(fields[3])!=r['child_pid'], proc
assert r['trees']==dict(src='6b63bd916d387fd7efb42ac3a848d19021efab8b',
                        test='692dfb8df0f672d9c9ef5bc83499fa8b813c4826',
                        scripts='f7346342062bc4fc5d530ab0f7f9f4934c4eda46')
assert {k:git('rev-parse', 'HEAD:'+k) for k in r['trees']}==r['trees']
assert not git('status', '--porcelain', '--', 'src', 'test', 'scripts')
for path, digest in r['pins'].items():
    assert sha(Path(path))==digest, path
for name in ('build.sh', 'CMakeLists.txt'):
    assert str(R/name) in r['pins'], 'Fresh scoped-unit apparatus must be pinned'
image = P/'logs/Triple_Triad_viewer/current-source-pgo-r2-20261215/mtg'
assert sha(image)==r['pins'][str(image)]
assert r['environment']['MTG_PGO_REQUIRE']=='1'
profile_path='decks/Coin Flip/Coin Flip.profile.json'
profile=read(R/profile_path)
assert not profile.get('value_play', {}).get('enabled', False), 'Re-review production resolver'

rows_re=re.compile(r'^(.+?): played=(\d+) avg=([0-9.]+) digest=([0-9a-f]{16}) .*? units=(\d+)', re.M)
play_re=re.compile(r'^\[play\] (.+?) depth=(\d+) budget=(\d+)ms source=(\S+) provider=(.+)$', re.M)
win_re=re.compile(r'\[win\] job=(.+?) gi=(\d+) wt=(-?\d+)(?=\s|\[|$)')
consumed={O/'receipt.json', O/'run.log', image, Path(__file__)}

def physical(body):
    result={}
    for line in body.splitlines():
        if not line.strip():
            continue
        m=re.fullmatch(r'(\d+)\s+(-?\d+)\s+([0-9a-f]{16})', line)
        assert m, line
        gi, wt=int(m[1]), int(m[2])
        assert gi not in result and (wt==-1 or 1<=wt<=8), line
        result[gi]=(wt, m[3])
    return result

def fold(values):
    h=1469598103934665603
    for value in values:
        for b in range(8):
            h=((h ^ ((value>>(8*b)) & 255))*1099511628211) & ((1<<64)-1)
    return f'{h:016x}'

score=lambda wt: wt if wt>0 else 9
if args.phase=='overnight':
    assert r['environment']['MTG_FLAG_NONCONV']==r['environment']['MTG_FD_ORACLE']=='1'
    D=Path(r['tier_logs'])
    assert D.resolve()==(O/'tier-logs').resolve()
    assert sha(D/'mtg.run')==sha(image)
    assert not list((D/'wins').glob('*.partial')), 'Incomplete/output-unhealthy partials remain'
    consumed.update((D/'manifest.json',D/'mtg.run',O/'regression_result_overnight.txt',O/'overnight.env'))
    jobs=read(D/'manifest.json')['jobs']
    block=(R/'test/regression_cases.sh').read_text().split('OVERNIGHT_CASES=(', 1)[1].split('\n)', 1)[0]
    expected={}
    for spec in re.findall(r'^\s*"(coinflip(?:2hg)?\s+[^"\n]+)"', block, re.M):
        deck, depth, seed, games, budget=spec.split()
        key=f'{deck}_overnight_d{depth}_s{seed}'
        assert key not in expected
        expected[key]=(int(depth), int(seed), int(games), int(budget))
    assert len(expected)==13 and sum(x[2] for x in expected.values())==9237
    bodies={name:(D/name).read_text() for name in ('batch.log', 'batch.err')}
    log=bodies['batch.log']
    assert log.count('=== BATCH done (13 jobs, 9237 games) ===')==1
else:
    jobs=read(O/'batch.json')['jobs']
    consumed.add(O/'batch.json')
    bodies={'batch.out':(O/'batch.out').read_text()}
    log=bodies['batch.out']
    expected={}
    for arm in ('base', 'leaf'):
        for seed in range(1000000, 2200000, 100000):
            expected[f'Coin Flip~{arm}~play~s{seed}']=(5, seed, 1000, 20)
    assert len(expected)==24 and log.count('=== BATCH done (24 jobs, 24000 games) ===')==1

assert len(jobs)==len(expected) and len({j['name'] for j in jobs})==len(jobs)
assert {j['name'] for j in jobs}==set(expected)
rows=rows_re.findall(log)
assert len(rows)==len(expected) and {x[0] for x in rows}==set(expected)
rowmap={x[0]:x for x in rows}
play=play_re.findall('\n'.join(bodies.values()))
assert len(play)==len(expected) and {x[0] for x in play}==set(expected)
playmap={x[0]:x for x in play}
all_wins={}
if args.phase=='tiebreak':
    for line in log.splitlines():
        matches=list(win_re.finditer(line))
        assert line.count('[win]')==len(matches), ('Malformed win record',line)
        for match in matches:
            tail=line[match.end():].lstrip()
            assert not tail or tail.startswith('['), ('Trailing win-record garbage',line)
    for name, gi_text, wt_text in win_re.findall(log):
        assert name in expected
        gi, wt=int(gi_text), int(wt_text)
        assert gi not in all_wins.setdefault(name, {}) and (wt==-1 or 1<=wt<=8)
        all_wins[name][gi]=(wt, None)
    assert len(all_wins)==24
changes=[]
cases=[]
new_rows=[]
for job in jobs:
    name=job['name']; depth, seed, games, budget=expected[name]
    assert job['deck']=='decks/Coin Flip/Coin Flip.cod' and job['profile']==profile_path
    assert type(job['seed']) is int and job['seed']==seed
    assert type(job['games']) is int and job['games']==games
    semantic={'name','deck','profile','games','seed','weight'}
    if args.phase=='overnight':
        semantic.add('budget_ms')
        assert job['budget_ms']==budget
        if depth!=5:
            semantic.update(('depth','ignore_play_profile'))
            assert job['depth']==depth and job['ignore_play_profile'] is True
        if depth>0 and budget==0:
            semantic.add('abandon_units'); assert job['abandon_units']==2000000
        current=physical((D/'wins'/f'{name}.wins').read_text())
        consumed.add(D/'wins'/f'{name}.wins')
    else:
        semantic.add('flags')
        assert job['flags']=={'MTG_LEAF_GRADE_NOWIN': '~leaf~' in name}
        assert type(job['flags']['MTG_LEAF_GRADE_NOWIN']) is bool
        current=all_wins[name]
    assert set(job)==semantic, (name, set(job)-semantic, semantic-set(job))
    assert set(current)==set(range(games)), name
    effective=playmap[name]
    assert (int(effective[1]),int(effective[2]))==(depth,budget), effective
    assert effective[4]=='CoinFlip', effective
    row=rowmap[name]
    avg=sum(score(v[0]) for v in current.values())/games
    assert int(row[1])==games and abs(float(row[2])-avg)<=5e-5
    if args.phase=='overnight':
        assert fold(int(current[gi][1],16) for gi in range(games))==row[3]
        oldpath=R/'test/gt_logs'/f'{name}.wins'
        old=physical(oldpath.read_text()) if oldpath.exists() else None
        if old is None:
            new_rows.append(name)
        else:
            consumed.add(oldpath)
            assert set(old)==set(current)
            for gi in range(games):
                if old[gi]!=current[gi]:
                    changes.append(dict(key=name,gi=gi,old=old[gi],new=current[gi],
                                        delta=score(current[gi][0])-score(old[gi][0])))
    cases.append(dict(key=name,games=games,average=avg,footer_units_reported=int(row[4]),
                      actual_depth=depth,actual_budget_ms=budget))
flags=[dict(file=f,line=n,text=line) for f,body in bodies.items()
       for n,line in enumerate(body.splitlines(),1)
       if re.search(r'\[(?:nonconv|fd-diverge)\]',line)]
health_re=re.compile(r'\b(?:OVERFLOW|ABANDONED(?:-WALL|-PREDICT)?|invariant|assertion failed|'
                     r'segmentation fault|core dumped|SIGSEGV|SIGABRT|SIGBUS|SIGKILL|bad_alloc|'
                     r'out of memory|RSS[^\n]*(?:cap|limit)|could not (?:append|write|persist)|'
                     r'output.health|WARNING|ERROR|fatal)\b',re.I)
health=[dict(file=f,line=n,text=line) for f,body in bodies.items()
        for n,line in enumerate(body.splitlines(),1) if health_re.search(line)]
consumed.update((O/k if args.phase=='tiebreak' else D/k) for k in bodies)
result=dict(reviewed=datetime.datetime.now(datetime.timezone.utc).isoformat(),phase=args.phase,
            source=r['trees']['src'],receipt_sha256=sha(O/'receipt.json'),
            physical_games=sum(j['games'] for j in jobs),jobs=len(jobs),cases=cases,
            changed_games=changes,new_baseline_rows=new_rows,detector_flags=flags,
            output_health_findings=health,per_game_units_verified=False,
            physical_complete=True,gt_accepted=False,generation_ready=False)
if args.phase=='overnight':
    report=(O/'regression_result_overnight.txt').read_text()
    scenario=re.findall(r'Scenarios: (\d+) passed, (\d+) failed, (\d+) error\s+\((\d+) total\)', report)
    n=len(list((R/'test/scenarios').glob('*.json')))
    assert scenario==[(str(n),'0','0',str(n))] and n==787
    assert '[stage] unit mtg-regression-test' in report
    inventory_path=Path(__file__).with_name('combined-coin-scoped-unit-inventory-20261215-codex.json')
    inventory=read(inventory_path)
    assert inventory['source_tree']==r['trees']['src'] and inventory['test_tree']==r['trees']['test']
    assert sha(R/'CMakeLists.txt')==inventory['cmake_sha256']
    block=(R/'CMakeLists.txt').read_text().split('add_executable(mtg-regression-test EXCLUDE_FROM_ALL',1)[1].split('\n)',1)[0]
    assert hashlib.sha256(block.encode()).hexdigest()==inventory['target_block_sha256']
    assert set(re.findall(r'test/unit/[^\s)]+',block))==set(inventory['files'])
    assert len(inventory['files'])==inventory['target_sources']==30
    assert sum(x['lexically_real_test_cases'] for x in inventory['files'].values())==inventory['source_derived_test_cases']==911
    for name,entry in inventory['files'].items():
        assert sha(R/name)==entry['sha256']
    consumed.add(inventory_path)
    assert set(r['scoped_unit_evidence'])=={'unit-build.log','unit-run.log','unit-image'}
    for name,digest in r['scoped_unit_evidence'].items():
        assert sha(O/name)==digest
        consumed.add(O/name)
    build_log=(O/'unit-build.log').read_text()
    assert re.search(r'Built target mtg-regression-test|Linking CXX executable (?:[^\s]*/)?mtg-regression-test|ninja: no work to do',build_log)
    unit=(O/'unit-run.log').read_text()
    summaries=re.findall(r'test cases:\s+(\d+) \|\s+(\d+) passed \| 0 failed\s*\|\s*0 skipped',unit)
    assert len(summaries)==1 and tuple(map(int,summaries[0]))==(911,911)
    result.update(scenarios=n,scoped_unit_cases=int(summaries[0][0]),
                  searched_slower=[x for x in changes if x['delta']>0 and '_d0_' not in x['key']],
                  interpretation='NEW rows, changed games and detector flags need root verdict; no GT promotion or readiness approval.')
else:
    pairs=[]
    worse=[]
    for seed in range(1000000,2200000,100000):
        a=all_wins[f'Coin Flip~base~play~s{seed}']; b=all_wins[f'Coin Flip~leaf~play~s{seed}']
        deltas=[score(b[gi][0])-score(a[gi][0]) for gi in range(1000)]
        worse.extend(dict(seed=seed,gi=gi,base_win_turn=a[gi][0],leaf_win_turn=b[gi][0],delta=d)
                     for gi,d in enumerate(deltas) if d>0)
        pairs.append(dict(seed=seed,games=1000,net_turns=sum(deltas),
                          worse=sum(d>0 for d in deltas),better=sum(d<0 for d in deltas)))
    result.update(paired_games=12000,blocks=pairs,
                  net_turns=sum(x['net_turns'] for x in pairs),
                  half_net_turns=[sum(x['net_turns'] for x in pairs[i:i+6]) for i in (0,6)],
                  changed_pairs=sum(x['worse']+x['better'] for x in pairs),
                  worse_pairs=worse,
                  interpretation='Complete physical paired sample only. Root must apply the production quality/sign bar; no readiness approval.')
result['evidence_hashes']={str(p):sha(p) for p in sorted(consumed)}
print(json.dumps(result,indent=2))
