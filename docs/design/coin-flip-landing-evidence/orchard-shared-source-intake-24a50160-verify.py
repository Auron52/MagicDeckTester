from pathlib import Path
import hashlib,json,subprocess,sys,xml.etree.ElementTree as ET
p=Path(__file__).resolve().parent
w=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-soulfire-final')
base='dd89a4a10';new='350a4e245'
def git(*a):return subprocess.check_output(['git',*a],cwd=w)
def show(ref,path):return git('show',ref+':'+path)
def sha(b):return hashlib.sha256(b).hexdigest()
assert git('rev-parse','HEAD:src').decode().strip()=='24a50160031bf80ac78a1d76aec496159cbafc8e'
assert not git('status','--porcelain','--untracked-files=no','--','src','decks').strip()
subprocess.run(['python3',str(p.parent/'hinata-nonhinata-equivalence-d98ed1f3/verify.py')],check=True,stdout=subprocess.DEVNULL)
hinata=json.loads((p.parent/'hinata-shared-source-intake-24a50160/receipt.json').read_text())
assert hinata['new_source']=='24a50160031bf80ac78a1d76aec496159cbafc8e'
assert hinata['status'].startswith('PASS')
# Hinata's exact patch reconstruction plus these same current files pins every shared change.
for name,item in hinata['audited_source_anchors'].items():assert sha((w/name).read_bytes())==item['sha256'],name
unchanged={}
for name in ['src/ai/DecisionProvider.h','src/ai/DecisionProviders.h','src/ai/ExhaustiveKeepPolicy.h','src/ai/KeepTable.h','src/runner/BatchRunner.cpp']:
 assert show(base,name)==show(new,name)==(w/name).read_bytes(),name
 unchanged[name]=sha((w/name).read_bytes())
def function(text,signature):
 s=text.index(signature);e=text.index('\n}',s)+2;return text[s:e]
functions={}
for name,signature in [('src/ai/AIEngine.cpp','bool AIEngine::KeepHand('),('src/ai/AIEngine.cpp','void AIEngine::BottomCards('),('src/ai/MulliganProfileIO.h','inline void AttachExhaustiveSidecar(')]:
 a=function(show(base,name).decode(),signature);b=function((w/name).read_text(),signature)
 assert a==b;functions[signature]=sha(a.encode())
manifest=json.loads((p.parent/'hinata-red-quality-v8/manifest.json').read_text())['jobs']
capture=json.loads((p.parent/'hinata-shared-source-intake-24a50160/baseline-runtime-environment.json').read_text())
assert not {'MTG_EXHAUSTIVE_PROFILE','MTG_EXHAUSTIVE_BOTTOM','MTG_BP_SCRATCH_KEEP','MTG_VALUE_PROFILE'} & set(capture['environment'])
rows=[]
for deck,count in [('Creature Giving',445044),('Stuffy Doll',202082),("Maze's End",471964)]:
 prefix=f'decks/{deck}/{deck}'
 inputs={}
 for name in git('ls-tree','-r','--name-only',base,'--',f'decks/{deck}').decode().splitlines():
  assert show(base,name)==show(new,name)==(w/name).read_bytes(),name
  inputs[name]=sha((w/name).read_bytes())
 profile=json.loads((w/(prefix+'.profile.json')).read_text());value=json.loads((w/(prefix+'.value.json')).read_text())
 assert not profile.get('keep_table_alias') and not profile.get('mulligan',{}).get('keep_table_alias') and 'sparse_aspiration' not in profile.get('value_play',{}) and 'sparse_aspiration' not in value['value_play']
 assert '_pbc' not in prefix+'.profile.json'
 names={e.attrib['name'] for e in ET.parse(w/(prefix+'.cod')).findall('.//card')}
 assert 'Walk the Aeons' not in names and not {'Ponder','Brainstorm'}.issubset(names)
 jobs=[j for j in manifest if j['deck']==prefix+'.cod']
 assert jobs
 for j in jobs:
  assert j['profile']==prefix+'.profile.json'
  assert not {'value_profile','exhaustive_profile','exhaustive_bottom','forced_mulligan','forced_hand'} & set(j)
  assert j.get('flags',{}).get('MTG_HINATA_ORCHARD_JOINT_EVAL',capture['environment']['MTG_HINATA_ORCHARD_JOINT_EVAL']) in (False,0,'0')
 finite=json.loads(subprocess.check_output(['python3',str(p/'table.py'),deck,str(count)],text=True))
 rows.append(dict(**finite,job_count=len(jobs),jobs_sha256=sha(json.dumps(jobs,sort_keys=True).encode()),inputs=inputs,ladder=value['value_play']['ladder']))
report=dict(status='PASS narrowly conditioned normal complete-table Orchard deck source/input equivalence; not new runtime',baseline_source='f66eeff4c60ce409358aa0d96ffb418ef6df233b',new_source='24a50160031bf80ac78a1d76aec496159cbafc8e',decks=rows,unchanged_files=unchanged,unchanged_functions=functions,environment=capture,reasoning=['All three providers inherit pure default Undecided KeepFloor. Complete tables return from BottomCards before trial rollouts, so added postclear sees empty caches; generation stamps scope caches, not ordering/keys, scratchkeep OFF.','Sparse aspiration new field defaults true in struct/loader; no override. Maze sparse gate4 previously hard-enabled aspiration; other ladders not sparse. Reinit comparison true-to-true cannot change path.','value_source is actual base profile path, contains no _pbc; the opt-in sparse cache-price diagnostic cannot execute.','Provider delta is confined to Hinata; legacy-only signature mirror changes are closed-card-pool unreachable.'],allowed='Only complete actual f66 normal autonomous same-job CGDotH/Stuffy/Maze outcome/digest/unit streams, preserving actual old source/binary metadata. Every carried output still requires physical-ID and summary/FNV checks. Timing remains historical.',limits='No Coin carry, no candidate1 quality carry, no external chooser carry, no profile path/override changes, no CPU/wall equivalence, no detector/global/GT/guard-waiver/adoption claim.',dependency_sha256={str(f):sha(f.read_bytes()) for f in [p/'verify.py',p/'table.py',p.parent/'hinata-shared-source-intake-24a50160/receipt.json',p.parent/'hinata-nonhinata-equivalence-d98ed1f3/receipt.json',p.parent/'hinata-red-quality-v8/manifest.json']})
(p/'receipt.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k not in ['decks','environment','dependency_sha256']},indent=2));print(json.dumps([{k:v for k,v in r.items() if k!='inputs'} for r in rows],indent=2))
