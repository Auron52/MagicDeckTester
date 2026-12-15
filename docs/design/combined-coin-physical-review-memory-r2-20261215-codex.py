"""Terminal physical audit for Coin tie-break16-worker recovery; no engine or GT write."""
import argparse
import datetime
import hashlib
import json
from pathlib import Path
import re
import subprocess

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('phase', choices=('smoke', 'regression', 'overnight', 'tiebreak'))
ap.add_argument('--review', action='store_true')
args = ap.parse_args()
if not args.review:
    print('PREPARED_NOT_RUN: terminal-only physical review; no launch, approval or GT write')
    raise SystemExit(0)

P = Path('/workspaces/MagicDeckTester')
R = P/'.claude/worktrees/triple-viewer-readiness-codex'
canonical_phase='both' if args.phase in ('smoke', 'regression') else args.phase
is_tier=args.phase!='tiebreak'
assert args.phase=='tiebreak'
O = P/'logs/Coin_Flip_generation/combined-tiebreak-memory-r2-20261215'
sha = lambda p: hashlib.file_digest(p.open('rb'), 'sha256').hexdigest()
read = lambda p: json.loads(p.read_text())
git = lambda *a: subprocess.check_output(['git', *a], cwd=R, text=True).strip()
r = read(O/'receipt.json')
assert r['phase']==canonical_phase
assert r['worker_count']==16 and r['actual_nproc']>=16
assert r['environment']['THREADS']=='16'
assert r['command']==['python3','scripts/leaf_tiebreak_check.py','decks/Coin Flip/Coin Flip.cod',
                      '--blocks','12','--games','1000','--tag','coinflip-combined-memory-r2-20261215',
                      '--threads','16']
prior_review=P/'logs/Coin_Flip_generation/combined-reviews-20261215/tiebreak-memory-stop/terminal-reviewed.json'
assert r['pins'][str(prior_review)]=='9f7d15d3991747a90af7cecc0099a8177944d01c1c6dd555294d67ac9d37c765'
assert r['stage']=='CANONICAL_VERIFICATION_TERMINATED_REQUIRES_COMPLETE_PHYSICAL_AND_FLAG_REVIEW'
assert r['returncode'] in ((0, 1) if is_tier else (0,))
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
reference_evidence=None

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
def expected_tier(mode):
    block=(R/'test/regression_cases.sh').read_text().split(mode.upper()+'_CASES=(', 1)[1].split('\n)', 1)[0]
    result={}
    for spec in re.findall(r'^\s*"(coinflip(?:2hg)?\s+[^"\n]+)"', block, re.M):
        deck, depth, seed, games, budget=spec.split()
        key=f'{deck}_{mode}_d{depth}_s{seed}'
        assert key not in result
        result[key]=(int(depth), int(seed), int(games), int(budget))
    count,total={'smoke':(4,1070),'regression':(9,1177),'overnight':(13,9237)}[mode]
    assert len(result)==count and sum(x[2] for x in result.values())==total
    return result

if is_tier:
    assert r['environment']['MTG_FLAG_NONCONV']==r['environment']['MTG_FD_ORACLE']=='1'
    D=Path(r['tier_logs'][args.phase] if canonical_phase=='both' else r['tier_logs'])
    assert D.resolve()==(O/'tier-logs'/args.phase if canonical_phase=='both' else O/'tier-logs').resolve()
    assert sha(D/'mtg.run')==sha(image)
    metadata=(D/'mtg.run.meta').read_text().splitlines()
    assert metadata.count('git_state=clean')==1
    assert sum(line.startswith('git_hash=') for line in metadata)==1
    assert sum(line.startswith('replay_env=') for line in metadata)==1
    assert not list((D/'wins').glob('*.partial')), 'Incomplete/output-unhealthy partials remain'
    consumed.update((D/'manifest.json',D/'mtg.run',D/'mtg.run.meta',O/f'regression_result_{args.phase}.txt',O/f'{args.phase}.env'))
    jobs=read(D/'manifest.json')['jobs']
    expected=expected_tier(args.phase)
    pooled_expected=({**expected_tier('smoke'),**expected_tier('regression')}
                     if canonical_phase=='both' else expected)
    bodies={name:(D/name).read_text() for name in ('batch.log', 'batch.err')}
    log=bodies['batch.log']
    footer=f'=== BATCH done ({len(pooled_expected)} jobs, {sum(x[2] for x in pooled_expected.values())} games) ==='
    assert log.count(footer)==1
    if canonical_phase=='both':
        C=Path(r['tier_logs']['combined'])
        assert C.resolve()==(O/'tier-logs/combined').resolve()
        pooled_jobs=read(C/'manifest.json')['jobs']
        assert len(pooled_jobs)==13 and len({j['name'] for j in pooled_jobs})==13
        assert {j['name'] for j in pooled_jobs}==set(pooled_expected)
        assert [j for j in pooled_jobs if j['name'] in expected]==jobs
        pooled_log=(C/'batch.log').read_text()
        assert pooled_log.count(footer)==1
        pooled_rows=rows_re.findall(pooled_log)
        assert len(pooled_rows)==13 and {x[0] for x in pooled_rows}==set(pooled_expected)
        assert {x[0]:x for x in pooled_rows if x[0] in expected}=={x[0]:x for x in rows_re.findall(log)}
        assert (C/'batch.err').read_bytes()==(D/'batch.err').read_bytes()
        assert not list((C/'wins').glob('*')), 'Completed pooled wins must have moved to their tiers'
        consumed.update((C/'manifest.json',C/'batch.log',C/'batch.err'))
        if args.phase=='regression':
            side=C/'side'
            for name in ('vpc','subopt'):
                assert (side/f'{name}.rc').read_text().strip()=='0',name
                consumed.add(side/f'{name}.rc')
                bodies[str(side/f'{name}.out')]=(side/f'{name}.out').read_text()
            vpc=bodies[str(side/'vpc.out')]
            tallies=re.findall(r'Viewer protocol: (\d+) ok, (\d+) repaired, (\d+) beaten, '
                               r'(\d+) play-drift, (\d+) shuffle-dead, (\d+) board-diverged, '
                               r'(\d+) enum-gap, (\d+) mull-drift, (\d+) contract-fail\s+\((\d+) refs\)',vpc)
            assert len(tallies)==1
            tally=list(map(int,tallies[0]))
            # Retain this task's stronger zero-drift bar, including the two classes
            # the ordinary harness accepts (shuffle-dead and mull-drift).
            assert sum(tally[:9])==tally[9]==1102 and not any(tally[3:9]),tally
            replay=re.findall(r'Interactive replay: (\d+) stateless fallbacks in (\d+) steps',vpc)
            assert len(replay)==1 and int(replay[0][0])==0 and int(replay[0][1])>0,replay
            retries=re.findall(r'included (\d+) isolated viewer-bound retry attempt\(s\); '
                               r'(\d+) lacked complete step telemetry',vpc)
            assert len(retries)==vpc.count('isolated viewer-bound retry attempt(s)')
            assert all(int(missing)==0 for _,missing in retries), 'Incomplete retry telemetry'
            assert not re.search(r'\b(?:INCOMPLETE|CONTRACT-FAIL|BOARD-DIVERGED|ENUM-GAP)\b',vpc)
            subopt=bodies[str(side/'subopt.out')]
            beaten=re.findall(r'REQUIRE-BEAT: all (\d+) game\(s\) strictly beaten by the search',subopt)
            assert len(beaten)==1 and int(beaten[0])>0
            reference_evidence=dict(tally=tally,stateless_fallbacks=0,steps=int(replay[0][1]),
                                    isolated_retries=sum(int(count) for count,_ in retries),incomplete_retry_telemetry=0,
                                    suboptimal_strictly_beaten=int(beaten[0]),zero_shuffle_and_mull_drift_required=True)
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
play=play_re.findall((bodies['batch.log']+'\n'+bodies['batch.err']) if is_tier
                    else '\n'.join(bodies.values()))
if is_tier:
    assert len(play)==len(pooled_expected) and {x[0] for x in play}==set(pooled_expected)
    play=[x for x in play if x[0] in expected]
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
    if is_tier:
        if name.startswith('coinflip2hg_'):
            semantic.update(('starting_life','opponent_heads'))
            assert job['starting_life']==30 and job['opponent_heads']==2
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
    if is_tier:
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
            reference_evidence=reference_evidence,
            physical_complete=True,gt_accepted=False,generation_ready=False)
if is_tier:
    env_lines=(O/f'{args.phase}.env').read_text().splitlines()
    env={}
    for line in env_lines:
        m=re.fullmatch(r'([^=]+)=([0-9.]+)/([0-9a-f]{16})',line)
        assert m and m[1] not in env,line
        env[m[1]]=(float(m[2]),m[3])
    assert set(env)==set(expected)
    for case in cases:
        assert abs(env[case['key']][0]-case['average'])<=5e-5
        assert env[case['key']][1]==rowmap[case['key']][3]
    report=(O/f'regression_result_{args.phase}.txt').read_text()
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
    target_built=re.compile(r'Built target mtg-regression-test|Linking CXX executable (?:[^\s]*/)?mtg-regression-test|ninja: no work to do')
    unit_build_provenance='current target build or no-work log'
    if not target_built.search(build_log):
        # Ninja may run only generated metadata, without printing "no work".
        # This exception is confined to the frozen overnight run, and bridges
        # its identical image to the archived, freshly linked BOTH target.
        assert args.phase=='overnight'
        assert r['returncode']==0
        assert build_log.count('>>> build: Release on 1 jobs -> build/Release/')==1
        assert build_log.splitlines()[-1]=='>>> done: build/Release/  (config=Release, optimized)'
        assert re.search(r'^\[\d+/\d+\] Computing engine fingerprint \(MTG_ENGINE_FP\)$',build_log,re.M)
        assert re.search(r'^\[\d+/\d+\] Generating MTG_\* flag registry$',build_log,re.M)
        prior_dir=P/'logs/Coin_Flip_generation/combined-reviews-20261215/both'
        terminal_path=prior_dir/'terminal-reviewed.json'
        prior_path=prior_dir/'receipt.json'
        assert sha(terminal_path)=='6f1b309611296ffd27a0e97a67e71f03e1eafe1a4fed6b408405c6ac90535097'
        assert sha(prior_path)=='6cefe8bb9cd4a460eb18694a2c0ef51f4a98a732164e63374a23e912d21ea80c'
        terminal,prior=read(terminal_path),read(prior_path)
        assert terminal['review_passed'] and terminal['physical_review_passed']
        assert terminal['receipt_sha256']==sha(prior_path)
        assert prior['phase']=='both' and prior['returncode']==0 and not prior.get('guard_fired')
        assert prior['trees']==r['trees']
        # BOTH additionally pins the full reference corpus. All current shared
        # apparatus/Coin input pins must match that prior receipt.
        assert all(prior['pins'].get(path)==digest for path,digest in r['pins'].items())
        assert prior['scoped_unit_evidence']['unit-image']==r['scoped_unit_evidence']['unit-image']
        prior_build=prior_dir/'unit-build.log'
        prior_inventory=prior_dir/'scoped-unit-inventory.json'
        assert sha(prior_build)==prior['scoped_unit_evidence']['unit-build.log']
        assert re.search(r'Linking CXX executable (?:[^\s]*/)?mtg-regression-test',prior_build.read_text())
        assert sha(prior_inventory)==sha(inventory_path)
        prior_image=P/'logs/Coin_Flip_generation/combined-both-20261215/unit-image'
        assert sha(prior_image)==prior['scoped_unit_evidence']['unit-image']==sha(O/'unit-image')
        consumed.update((terminal_path,prior_path,prior_build,prior_inventory,prior_image))
        unit_build_provenance='official incremental metadata build; image identical to pinned fresh BOTH target build'
    unit=(O/'unit-run.log').read_text()
    summaries=re.findall(r'test cases:\s+(\d+) \|\s+(\d+) passed \| 0 failed\s*\|\s*0 skipped',unit)
    assert len(summaries)==1 and tuple(map(int,summaries[0]))==(911,911)
    result.update(scenarios=n,scoped_unit_cases=int(summaries[0][0]),
                  unit_build_provenance=unit_build_provenance,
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
