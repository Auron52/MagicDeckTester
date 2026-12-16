import collections,gzip,json,re
from pathlib import Path
root=Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/la-bloom-seven")
review=Path("/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a")
old_archive=review/"logs/mana-proto-a/bpcomp1057-depth-guard/dragonstorm-bloom-pgo-seven-complete/all-games.json.gz"
manifest=json.loads((root/"manifest.json").read_text())["jobs"]
prior=json.load(gzip.open(old_archive,"rt"))
allrows={}
for alpha in ("110","126"):
 out={}
 for j in manifest:
  name=j["name"];wins=(root/alpha/"wins"/(name+".wins")).read_text().splitlines();units=(root/alpha/"wins"/(name+".units")).read_text().splitlines()
  assert len(wins)==len(units)==1000
  rows={}
  for w,u in zip(wins,units):
   wi=w.split();un=u.split();assert wi[0]==un[0]
   rows[wi[0]]={"wt":int(wi[1]),"digest":wi[2],"units":int(un[1])}
  out[name]=rows
 allrows[alpha]=out
 with gzip.open(root/alpha/"all-games.json.gz","wt") as f:json.dump(out,f,sort_keys=True)
base=allrows["110"]
base_changes=[]
for name in prior:
 for gi,v in prior[name].items():
  if base[name][gi]!=v:base_changes.append((name,gi,v,base[name][gi]))
print("alpha110_vs_prior_bloom",len(base_changes),base_changes[:8])

def compare(x,arm):
 old={};a={}
 for name,rows in x.items():
  target=old if name.startswith("old_bloom") else a
  target.update({int(k):v for k,v in rows.items()})
 seeds=sorted(old)
 def score(w):return 9 if w<0 else w
 groups={}
 for label,subset in (("published",[s for s in seeds if s<1535000]),("fresh",[s for s in seeds if s>=1535000]),("all",seeds)):
  delta={s:score(a[s]["wt"])-score(old[s]["wt"]) for s in subset}
  groups[label]={"earlier":sum(v<0 for v in delta.values()),"later":sum(v>0 for v in delta.values()),"sum":sum(delta.values()),"changed":{str(s):v for s,v in delta.items() if v}}
 return groups
for alpha in ("110","126"):
 print("matched",alpha,json.dumps(compare(allrows[alpha],alpha),sort_keys=True))
for alpha in ("110","126"):
 cpu={"old":0,"a":0};units={"old":0,"a":0}
 for line in (root/alpha/"batch.out").read_text().splitlines():
  m=re.match(r"^([^:]+): played=1000 .*? units=(\d+) cpu=(\d+)",line)
  if not m:continue
  arm="old" if m[1].startswith("old_bloom") else "a"
  units[arm]+=int(m[2]);cpu[arm]+=int(m[3])
 print("cost",alpha,"cpu",cpu,"units",units,"A/orig cpu",cpu["a"]/cpu["old"])
changes={}
for name in base:
 a=base[name];b=allrows["126"][name]
 for gi in a:
  if a[gi]!=b[gi]:changes[f"{name}:{gi}"]={"old":a[gi],"new":b[gi]}
print("alpha_changes",len(changes))
for k,v in changes.items():
 if v["old"]["wt"]!=v["new"]["wt"] or v["old"]["digest"]!=v["new"]["digest"]:print(k,v)
(root/"analysis.json").write_text(json.dumps({"baseline_differences":base_changes,"matched_110":compare(allrows["110"],"110"),"matched_126":compare(allrows["126"],"126"),"alpha_changes":changes},indent=2)+"\n")
