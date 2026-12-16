import gzip,hashlib,json,os,re,shutil,subprocess
from pathlib import Path
root=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-la-alpha")
review=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a")
source=review/"logs/mana-proto-a/bpcomp1057-depth-guard/once-price-changed210"
out=Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/la-alpha-changed210")
binary=root/"build/PGO/mtg"
tree=subprocess.check_output(["git","rev-parse","HEAD:src"],cwd=root,text=True).strip()
assert (root/"build/PGO/SRC_TREE").read_text().strip()==tree
shutil.copyfile(source/"manifest.json",out/"manifest.json")
jobs=json.loads((out/"manifest.json").read_text())["jobs"]
assert len(jobs)==210 and all(j["games"]==1 for j in jobs)
workers=int(subprocess.check_output(["nproc"],text=True).strip())
meta={"source_tree":tree,"binary_sha256":hashlib.sha256(binary.read_bytes()).hexdigest(),"workers":workers,"controls":{}}
for alpha in (110,126):
 d=out/str(alpha);d.mkdir(exist_ok=True)
 env={k:v for k,v in os.environ.items() if not k.startswith("MTG_")}
 env.update(MTG_BP_DEV_SEQ_ALL="1",MTG_DVS_DEFER_DEPTH_GUARD="1",MTG_AUGMENT_HASTE_SPLIT="1",MTG_EDF_EMPTY_M2_MIRROR="1",MTG_DUMP_UNITS="1",MTG_FD_ORACLE="1",MTG_RSS_CAP_GB="30",MTG_LA_START_ALPHA_PCT=str(alpha))
 cmd=["flock","/workspaces/MagicDeckTester/build/scratch/claude_box.lock",str(binary),"--batch",str(out/"manifest.json"),"--threads",str(workers),"--game-log-dir",str(d/"wins")]
 with (d/"batch.out").open("w") as so,(d/"batch.err").open("w") as se: rc=subprocess.call(cmd,cwd=root,env=env,stdout=so,stderr=se)
 rows={}
 for j in jobs:
  name=j["name"];w=(d/"wins"/(name+".wins")).read_text().split();u=(d/"wins"/(name+".units")).read_text().split()
  rows[name]=[int(w[1]),w[2],int(u[1])]
 meta["controls"][str(alpha)]={"exit":rc,"flags":{k:v for k,v in env.items() if k.startswith("MTG_")},"rows":rows,"fd_count":(d/"batch.err").read_text().count("[fd-diverge]")}
 (out/"meta.json").write_text(json.dumps(meta,indent=2)+"\n")
 print(alpha,"rc",rc,"rows",len(rows),"FD",meta["controls"][str(alpha)]["fd_count"],flush=True)
 if rc:raise SystemExit(rc)
a=meta["controls"]["110"]["rows"];b=meta["controls"]["126"]["rows"]
earlier=[n for n in a if b[n][0]>=0 and (a[n][0]<0 or b[n][0]<a[n][0])]
later=[n for n in a if a[n][0]>=0 and (b[n][0]<0 or b[n][0]>a[n][0])]
same_digest=[n for n in a if b[n][0]==a[n][0] and b[n][1]!=a[n][1]]
print(json.dumps({"earlier":earlier,"later":later,"same_turn_digest_changes":same_digest},indent=2),flush=True)
