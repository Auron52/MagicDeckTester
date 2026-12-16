import hashlib, json, os, re, subprocess
from pathlib import Path
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-keybatch-20261216')
review=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a')
archive=review/'logs/mana-proto-a/bpcomp1057-depth-guard/gods-current-cpu-profile-complete'
out=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/keybatch-20261216')
binary=root/'build/Release/mtg'
manifest=archive/'manifest-trial.json'
flags={'MTG_BP_DEV_SEQ_ALL':'1','MTG_DVS_DEFER_DEPTH_GUARD':'1','MTG_AUGMENT_HASTE_SPLIT':'1',
       'MTG_EDF_EMPTY_M2_MIRROR':'1','MTG_FD_ORACLE':'1','MTG_DUMP_UNITS':'1','MTG_RSS_CAP_GB':'28'}
env={k:v for k,v in os.environ.items() if not k.startswith('MTG_')};env.update(flags)
cmd=[str(binary),'--batch',str(manifest),'--threads','32']
with (out/'identity.out').open('w') as so,(out/'identity.err').open('w') as se:
 rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
assert rc==0,rc
pat=re.compile(r'^(\S+): played=(\d+) avg=([\d.]+) digest=([0-9a-f]+) ms=(\d+) units=(\d+) cpu=(\d+)')
def rows(p):
 result={}
 for line in p.read_text().splitlines():
  m=pat.match(line)
  if m:result[m[1]]=(int(m[2]),float(m[3]),m[4],int(m[6]),int(m[7]))
 return result
published=rows(review/'logs/mana-proto-a/bpcomp1057-depth-guard/full-candidate-combined-1536000-complete/batch.out')
actual=rows(out/'identity.out')
assert len(actual)==20 and sum(row[0] for row in actual.values())==200
bad={name:(row,published.get(name)) for name,row in actual.items() if row[:4]!=published[name][:4]}
result={'binary_sha256':hashlib.sha256(binary.read_bytes()).hexdigest(),
        'source_tree':subprocess.check_output(['git','rev-parse','HEAD:src'],cwd=root,text=True).strip(),
        'manifest_sha256':hashlib.sha256(manifest.read_bytes()).hexdigest(),
        'flags':flags,'exit':rc,'jobs':len(actual),'games':200,'mismatches':bad,
        'cpu_ms':sum(row[4] for row in actual.values()),
        'units':sum(row[3] for row in actual.values()),
        'fd_count':(out/'identity.err').read_text().count('[fd-diverge]')}
(out/'identity.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(result,indent=2))
assert not bad
