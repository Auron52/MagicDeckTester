from pathlib import Path
import datetime,json,re
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8');d=s/'whole651';m=json.loads((d/'meta.json').read_text());info={g['name']:g for g in m['groups']}
jobs={j['name']:j for j in json.loads((d/'manifest.json').read_text())['jobs']};old=Path(m['historical_reference'])/'wins';refs={};changes=[];pending=[];count=0;chunks=0
def parse(p,n):return {int(a[0]):tuple(a[1:]) for l in p.read_text().splitlines() if len(a:=l.split())==n}
for line in (d/'batch.out').open():
 if not line.endswith('\n') or not line.startswith('old__'):continue
 name=line.split(':',1)[0];group=name.split('__',1)[1].rsplit('_c',1)[0];g=info[group]
 if not g['reused']:continue
 j=jobs[name];expected=set(range(j['game_index'],j['game_index']+j['games']))
 wp=d/'wins'/(name+'.wins');up=d/'wins'/(name+'.units')
 if not wp.exists() or not up.exists():pending.append(name);continue
 w=parse(wp,3);u=parse(up,2)
 if set(w)!=expected or set(u)!=expected:pending.append(name);continue
 ref=g['reference_old_job']
 if ref not in refs:refs[ref]=(parse(old/(ref+'.wins'),3),parse(old/(ref+'.units'),2))
 rw,ru=refs[ref]
 for gi in expected:
  count+=1
  if w[gi]!=rw[gi] or u[gi]!=ru[gi]:changes.append(dict(job=name,gi=gi,old_wins=rw[gi],new_wins=w[gi],old_units=ru[gi],new_units=u[gi]))
 chunks+=1
out=dict(status='SNAPSHOT_ONLY',utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),completed_old_chunks_checked=chunks,games_checked=count,changes=changes,pending_flush=pending,scope='Early check of fully finished and flushed original controls only. No partial population quality result.')
(d/'preflight657.json').write_text(json.dumps(out,indent=2)+'\n');print('preflight657 checked',count,'original games, changes',len(changes),'pendingflush',len(pending),flush=True)
