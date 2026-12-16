import gzip,hashlib,json,os,re,shutil,subprocess
from pathlib import Path
root=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-alpha")
review=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a")
source=review/"logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-bloom-pgo-seven-complete"
out=Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/la-bloom-seven")
binary=root/"build/PGO/mtg"
tree=subprocess.check_output(["git","rev-parse","HEAD:src"],cwd=root,text=True).strip()
assert (root/"build/PGO/SRC_TREE").read_text().strip()==tree
shutil.copyfile(source/"manifest.json",out/"manifest.json")
jobs=json.loads((out/"manifest.json").read_text())["jobs"]
assert len(jobs)==14 and all(j["games"]==1000 for j in jobs)
workers=int(subprocess.check_output(["nproc"],text=True).strip())
meta={"source_commit":subprocess.check_output(["git","rev-parse","HEAD"],cwd=root,text=True).strip(),"source_tree":tree,"binary_sha256":hashlib.sha256(binary.read_bytes()).hexdigest(),"workers":workers,"controls":{}}
for alpha in (110,126):
 d=out/str(alpha);d.mkdir(exist_ok=True)
 env={k:v for k,v in os.environ.items() if not k.startswith("MTG_")}
 env.update(MTG_BP_DEV_SEQ_ALL="1",MTG_DVS_DEFER_DEPTH_GUARD="1",MTG_AUGMENT_HASTE_SPLIT="1",MTG_EDF_EMPTY_M2_MIRROR="1",MTG_DRAGONSTORM_T1_BLOOM_FRONT="1",MTG_LA_START_ALPHA_PCT=str(alpha),MTG_DUMP_UNITS="1",MTG_FD_ORACLE="1",MTG_RSS_CAP_GB="30")
 cmd=["flock","/workspaces/MagicDeckTester/build/scratch/claude_box.lock",str(binary),"--batch",str(out/"manifest.json"),"--threads",str(workers),"--game-log-dir",str(d/"wins")]
 with (d/"batch.out").open("w") as so,(d/"batch.err").open("w") as se:rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
 count=sum(": played=" in line for line in (d/"batch.out").read_text().splitlines())
 fd=(d/"batch.err").read_text().count("[fd-diverge]")
 meta["controls"][str(alpha)]={"exit":rc,"job_rows":count,"fd_count":fd,"flags":{k:v for k,v in env.items() if k.startswith("MTG_")}}
 (out/"meta.json").write_text(json.dumps(meta,indent=2)+"\n")
 print(alpha,"rc",rc,"jobs",count,"FD",fd,flush=True)
 if rc:raise SystemExit(rc)
