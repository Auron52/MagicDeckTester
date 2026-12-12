from pathlib import Path
import datetime, hashlib, json, os, shutil, subprocess
root=Path('/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a');os.chdir(root)
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
assert not subprocess.check_output(['git','status','--porcelain','--','src'],text=True).strip()
tree=subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()
workers=len(os.sched_getaffinity(0));assert workers==int(subprocess.check_output(['nproc'],text=True))
meta=dict(status='RUNNING',started_utc=datetime.datetime.now(datetime.timezone.utc).isoformat(),source_commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),source_tree=tree,workers=workers,compile_workers=workers,rss_cap_gb=28,route='./build.sh pgo, canonical whole-suite training; no training scope/seed/profile changes',co_runner='EDF565 actuald8/b0 two small slots; optional existing-flag diagnostic650 takes other two small slots',inputs={f:hashlib.sha256((root/f).read_bytes()).hexdigest() for f in ['src/cards/data/cards.json','src/ai/data/heuristic_defaults.env']})
def save():(s/'pgo648-meta.json').write_text(json.dumps(meta,indent=2)+'\n')
save();env=dict(os.environ,MTG_RSS_CAP_GB='28',PGO_THREADS=str(workers),PGO_COMPILE_JOBS=str(workers))
for k in ['MTG_MANA_SOLVER_PLAY','MTG_MANA_SOLVER_AUGMENT','MTG_MANA_PLAN_CERT','MTG_MANA_IDEAL_ORDER','MTG_MANA_NATIVE_TAIL','MTG_AUGMENT_LAZY_CAND_RESET','MTG_AUGMENT_NO_PLAN_PRICE','MTG_AUGMENT_NONBINDING_BOUND','MTG_AUGMENT_WALK_CHECK','MTG_RESOURCE_BOARD_CHECK','MTG_P16_TRACE','MTG_P17_LEDGER','MTG_P17_ISOLATE','MTG_TRACE','MTG_MANA_SOLVER_PLAY_STATS','MTG_DUMP_UNITS','MTG_PGO']:env.pop(k,None)
try:
 with (s/'pgo648.log').open('w') as out:
  r=subprocess.run(['flock','/workspaces/MagicDeckTester/build/.heavy.lock','./build.sh','pgo'],stdout=out,stderr=subprocess.STDOUT,env=env)
 meta['build_script_own_exit']=r.returncode;save();assert r.returncode==0,r.returncode
 assert (root/'build/PGO/SRC_TREE').read_text().strip()==tree
 assert subprocess.check_output(['git','rev-parse','HEAD:src'],text=True).strip()==tree
 assert not subprocess.check_output(['git','status','--porcelain','--','src'],text=True).strip()
 for f,h in meta['inputs'].items():assert hashlib.sha256((root/f).read_bytes()).hexdigest()==h,f
 binary=s/'mtg-i91-pgo';assert not binary.exists();shutil.copy2(root/'build/PGO/mtg',binary)
 meta.update(status='COMPLETE',binary=str(binary),binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest(),completed_utc=datetime.datetime.now(datetime.timezone.utc).isoformat());save();print('pgo648 own0; source frozen, compiler parity649 remains owed',flush=True)
except BaseException as e:
 meta.update(status='FAILED',error=repr(e));save();raise
