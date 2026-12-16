import hashlib,json,os,subprocess
from pathlib import Path
root=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-alpha")
out=Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/dragonstorm-la-alpha-20261216")
binary=root/"build/Release/mtg"
meta={"source_tree":subprocess.check_output(["git","rev-parse","HEAD:src"],cwd=root,text=True).strip(),"binary_sha256":hashlib.sha256(binary.read_bytes()).hexdigest(),"controls":{}}
for label in ("a110","o110","a130","o130"):
 d=out/label;d.mkdir(exist_ok=True)
 env={k:v for k,v in os.environ.items() if not k.startswith("MTG_")}
 env.update(MTG_BP_DEV_SEQ_ALL="1",MTG_DVS_DEFER_DEPTH_GUARD="1",MTG_AUGMENT_HASTE_SPLIT="1",MTG_EDF_EMPTY_M2_MIRROR="1",MTG_DUMP_UNITS="1",MTG_FD_ORACLE="1",MTG_LA_START_ALPHA_PCT=label[1:])
 cmd=["bash","scripts/box_lane.sh","--slots","1","--cap-gb","4","--",str(binary),"--batch",str(out/(label+".json")),"--threads","1","--game-log-dir",str(d/"wins")]
 with (d/"batch.out").open("w") as so,(d/"batch.err").open("w") as se: rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
 jobs=json.loads((out/(label+".json")).read_text())["jobs"]
 rows={}
 for job in jobs:
  name=job["name"];w=(d/"wins"/(name+".wins")).read_text().split();u=(d/"wins"/(name+".units")).read_text().split()
  rows[str(job["seed"])]=[int(w[1]),w[2],int(u[1])]
 meta["controls"][label]={"exit":rc,"flags":{k:v for k,v in env.items() if k.startswith("MTG_")},"rows":rows,"fd_count":(d/"batch.err").read_text().count("[fd-diverge]")}
 (out/"meta.json").write_text(json.dumps(meta,indent=2)+"\n")
 print(label,rows,"FD",meta["controls"][label]["fd_count"],flush=True)
 if rc:raise SystemExit(rc)
