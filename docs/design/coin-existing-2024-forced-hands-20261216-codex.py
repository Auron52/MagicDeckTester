"""Same existing2024 games: isolate bottom choice from subsequent b20 play."""
import datetime, hashlib, json, os, subprocess
from pathlib import Path
P=Path('/workspaces/MagicDeckTester')
R=P/'build/scratch/claude-orchard/current-recovery-20261216'
O=R/'coin-existing-2024-forced-hands-07517454902c'
W=P/'.claude/worktrees/triple-native-spectacle-fix-20261216-codex'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
now=lambda:datetime.datetime.now(datetime.timezone.utc).isoformat()
pg=R/'plan-owned-build-07517454902c-spectacle-main2-contract/pgo/receipt.json'
b=json.loads(pg.read_text());assert b['source']=='07517454902c77932a6e17e1bad31b72e413ded3'
image=Path(b['binaries']['mtg']['path']);assert sha(image)==b['binaries']['mtg']['sha256']
raw=R/'final-regression-ordinary-idle-repair/raw-per-game-deltas.json'
rows=[x for x in json.loads(raw.read_text())['searched_slower']
      if x['key'] in ('coinflip_regression_d5_s2002','coinflip2hg_regression_d5_s2002') and x['gi']==22]
assert len(rows)==2 and not O.exists();O.mkdir()
pins={str(p):sha(p) for p in (Path(__file__),pg,image,raw,W/'src/cards/data/cards.json',W/'src/ai/data/heuristic_defaults.env')}
jobs=[];cases=[]
for row in rows:
    for label,forced in (('current_hand_control','2:50,40'),('old_hand_counterfactual','2:40,47')):
        j=dict(row['job']);j.pop('weight',None)
        j.update(name=row['key']+'__gi22__'+label,games=1,seed=2024,game_index=22,
                 budget_ms=20,force_mulligan=forced)
        for k in ('deck','profile'):
            j[k]=str(W/j[k]);pins[j[k]]=sha(Path(j[k]))
        jobs.append(j);cases.append(dict(name=j['name'],label=label,original=row))
manifest=O/'manifest.json';manifest.write_text(json.dumps(dict(jobs=jobs),indent=2)+'\n');pins[str(manifest)]=sha(manifest)
env={k:v for k,v in os.environ.items() if not k.startswith(('MTG_','PGO_','KM_','MULLGEN_','H_')) and k not in ('LD_PRELOAD','MALLOC_CONF','THREADS')}
env.update(MTG_TRACE='search',MTG_HEURISTIC_DEFAULTS_FILE=str(W/'src/ai/data/heuristic_defaults.env'))
command=['bash',str(P/'scripts/box_lane.sh'),'--slots','1','--cap-gb','2','--',str(image),
         '--batch',str(manifest),'--threads','1','--game-log-dir',str(O/'wins'),'--game-trace-dir',str(O/'traces')]
r=dict(owner='continuity_backup/replacement_standby',driver_pid=os.getpid(),started=now(),
       stage='PREPARED',source=b['source'],new_seeds=False,adopted=False,pins=pins,cases=cases,
       concurrency_exception='Four counterfactual/control jobs over the same existing two2024 games, one pooled small-job slot2GiB beside protected baseline.')
def save():
    t=O/'receipt.tmp';t.write_text(json.dumps(r,indent=2)+'\n');t.replace(O/'receipt.json')
save()
assert all(sha(Path(p))==v for p,v in pins.items())
with (O/'stdout').open('w') as out,(O/'stderr').open('w') as err:
    c=subprocess.Popen(command,cwd=W,env=env,stdout=out,stderr=err,start_new_session=True)
    r.update(stage='RUNNING',child_pid=c.pid,child_start=Path('/proc/'+str(c.pid)+'/stat').read_text().split(') ',1)[1].split()[19],command=command);save();print(json.dumps({k:v for k,v in r.items() if k not in ('pins','cases')}),flush=True)
    r.update(returncode=c.wait(),finished=now());save()
assert r['returncode']==0 and all(sha(Path(p))==v for p,v in pins.items())
assert len(list((O/'wins').glob('*.wins')))==4 and len(list((O/'traces').glob('*.json')))==4
r['stage']='COMPLETE_REQUIRES_RESULT_REVIEW';save();print(json.dumps({k:v for k,v in r.items() if k not in ('pins','cases')}),flush=True)
