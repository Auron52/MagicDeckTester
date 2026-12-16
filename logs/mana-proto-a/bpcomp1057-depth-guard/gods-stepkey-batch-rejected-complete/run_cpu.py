import datetime as dt
import hashlib
import json
import os
import re
import subprocess
from pathlib import Path

review=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
base_root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-candidate-combined')
test_root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-keybatch-20261216')
archive=review/'logs/mana-proto-a/bpcomp1057-depth-guard/gods-current-cpu-profile-complete'
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/keybatch-20261216')
manifest=archive/'manifest-trial.json'
full=review/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/batch.out'
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_FD_ORACLE':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'28'}
pat=re.compile(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)')
def rows(p):
 result={}
 for line in p.read_text().splitlines():
  m=pat.match(line)
  if m:result[m[1]]=(int(m[2]),float(m[3]),m[4],int(m[6]),int(m[7]))
 return result
published=rows(full)
assert len(json.loads(manifest.read_text())['jobs'])==20
binaries={'base':base_root/'build/PGO/mtg','test':test_root/'build/PGO/mtg'}
source_trees={k:subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=root,text=True).strip() for k,root in [('base',base_root),('test',test_root)]}
assert source_trees['base']=='8b8debb67739aa68da565f1373a0bb8537c32a28'
assert (base_root/'build/PGO/SRC_TREE').read_text().strip()==source_trees['base']
assert (test_root/'build/PGO/SRC_TREE').read_text().strip()==source_trees['test']
meta={'flags':flags,'manifest_sha256':hashlib.sha256(manifest.read_bytes()).hexdigest(),
      'source_trees':source_trees,
      'binary_sha256':{k:hashlib.sha256(v.read_bytes()).hexdigest() for k,v in binaries.items()},
      'workers':32,'passes':[]}
for label in ('base1','test1','test2','base2'):
 kind=label[:4];binary=binaries[kind]
 env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
 cmd=[str(binary),'--batch',str(manifest),'--threads','32']
 with (out/f'{label}.out').open('w') as so,(out/f'{label}.err').open('w') as se:
  rc=subprocess.call(cmd,cwd=base_root if kind=='base' else test_root,env=env,stdout=so,stderr=se)
 actual=rows(out/f'{label}.out')
 bad={name:(row,published.get(name)) for name,row in actual.items() if name not in published or row[:4]!=published[name][:4]}
 entry={'label':label,'exit':rc,'completed_utc':dt.datetime.now(dt.timezone.utc).isoformat(),
        'jobs':len(actual),'games':sum(row[0] for row in actual.values()),
        'cpu_ms':sum(row[4] for row in actual.values()),'units':sum(row[3] for row in actual.values()),
        'fd_count':(out/f'{label}.err').read_text().count('[fd-diverge]'),'mismatches':bad}
 meta['passes'].append(entry)
 (out/'cpu.json').write_text(json.dumps(meta,indent=2)+'\n')
 print(label,entry,flush=True)
 assert rc==0 and entry['jobs']==20 and entry['games']==200 and not bad
bases=[r['cpu_ms'] for r in meta['passes'] if r['label'].startswith('base')]
tests=[r['cpu_ms'] for r in meta['passes'] if r['label'].startswith('test')]
meta['mean_test_base_ratio']=(sum(tests)/len(tests))/(sum(bases)/len(bases))
(out/'cpu.json').write_text(json.dumps(meta,indent=2)+'\n')
print('mean test/base CPU',meta['mean_test_base_ratio'],flush=True)
