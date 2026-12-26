"""Stage two bounded development games only after prototype qualification."""
import datetime,hashlib,json,shutil,subprocess
from pathlib import Path
p=Path('/workspaces/MagicDeckTester');o=Path(__file__).resolve().parent;r=o/'lethal-response-fixture-tree'
s=p/'build/runs/cantrips-pure-prefix-dev-20261223-codex'
def sha(q):return hashlib.sha256(q.read_bytes()).hexdigest()
def git(*a):return subprocess.check_output(['git','-C',str(r),*a],text=True).strip()
v=json.loads((o/'verification-pure-prefix-v5.json').read_text());t=json.loads((o/'pure-prefix-v5.STAGED.json').read_text())
assert v['all_checks_passed'] and len(v['checks'])==11 and all(x['expected_result_observed'] for x in v['checks'])
assert v['source_tree']==t['source_tree']==git('rev-parse','HEAD:src') and v['test_tree']==t['test_tree']==git('rev-parse','HEAD:test')
assert not git('status','--porcelain','--untracked-files=no')
for rel,h in t['source_pins'].items():assert sha(r/rel)==h,rel
assert (o/'pure-prefix-v5-build.wrapper.rc').read_text().strip()=='0'
assert sha(r/'build/Release/mtg')==v['binary_pins']['mtg']
assert not s.exists();s.mkdir(parents=True)
for rel in ('src/cards/data/cards.json','src/ai/data/heuristic_defaults.env','decks/Cantrips/Cantrips.cod','build/Release/mtg'):
 dest=s/('bin/mtg' if rel=='build/Release/mtg' else rel);dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(r/rel,dest)
ref=p/'build/runs/cantrips-repairs-dev-census-20261222-codex'
j=json.loads((ref/'manifest.json').read_text())['jobs'][-1];jobs=[]
for index,(name,copy,trigger) in enumerate((('base',False,False),('copy',True,False),('trigger',False,True),('both',True,True))*2):
 row=dict(j);row['name']='cantrips_pure_prefix_dev_'+name+'_'+str(index);row['flags']=dict(j['flags'],MTG_CANTRIPS_LETHAL_RESPONSE_PRUNE=False,MTG_CANTRIPS_MAIN1_PRUNE=False,MTG_CANTRIPS_PRIORITY_COPY_PRUNE=copy,MTG_CANTRIPS_TRIGGER_FIRST_PRUNE=trigger);jobs.append(row)
(s/'manifest.json').write_text(json.dumps({'jobs':jobs},indent=2)+'\n')
e=json.loads((ref/'STAGED.json').read_text())['env'];e['MTG_HEURISTIC_DEFAULTS_FILE']=str(s/'src/ai/data/heuristic_defaults.env')
e.update(MTG_TURN_CENSUS=str(s/'turn-census.tsv'),MTG_TURN_CENSUS_JOB='1')
receipt={'status':'STAGED_NOT_STARTED','utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'source_tree':v['source_tree'],'test_tree':v['test_tree'],'verification_sha256':sha(o/'verification-pure-prefix-v5.json'),'pins':{str(q.relative_to(s)):sha(q) for q in s.rglob('*') if q.is_file()},'env':e,'argv':['bin/mtg','--batch','manifest.json','--threads','1','--gate-probe','--game-log-dir','wins','--game-trace-dir','trace'],'scope':'Eight outcomes, base/copy/trigger/both repeated twice, of one seed7006/gi5/d5b20 game with actual aggregate provider opportunity counts. Release bounded development, no wall-time or aggregate/adoption claim. Compare both OFF controls against exact a162 reorder control units324355/T5/DG9fcae128b500cfb5; inspect ON per-game work and any win-turn difference. This is a provider first-copy heuristic, not lossless symmetry; future hand order and keyed shuffle can change.'}
(s/'STAGED.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
