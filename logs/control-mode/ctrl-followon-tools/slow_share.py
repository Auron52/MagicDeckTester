import sys,re,collections,json
# usage: slow_share.py <cost.json label> <prefix> <batch.err>...   -> per deck: cpu, slow share, top-3 gi share
pat=re.compile(r"SLOW-GAME (\d+)ms\s+job=(\S+) gi=(\d+) wt=(-?\d+) units=(\d+)")
cost=json.load(open("/workspaces/MagicDeckTester/build/scratch/ctrl-followon/cost1.json"))[sys.argv[1]]
pre=sys.argv[2]
by=collections.defaultdict(lambda: collections.defaultdict(float))
late=collections.defaultdict(float)
for p in sys.argv[3:]:
    for l in open(p,errors="replace"):
        if "SLOW-GAME" not in l: continue
        m=pat.search(l)
        if not m or not m.group(2).startswith(pre): continue
        d=m.group(2)[len(pre):].split("__")[0]
        by[d][int(m.group(3))]+=int(m.group(1))
        wt=int(m.group(4))
        if wt<=0 or wt>=11: late[d]+=int(m.group(1))
rows=[]
for d,c in cost.items():
    if d=="(all)": continue
    tot=c["cpu_ch"]*3.6e6
    s=sum(by[d].values()); top=sorted(by[d].items(), key=lambda kv:-kv[1])[:3]
    rows.append((c["cpu_ch"], d, s/tot if tot else 0, sum(v for _,v in top)/tot if tot else 0, [g for g,_ in top], late[d]/tot if tot else 0, c["s_per_game"]))
print("%-14s %7s %6s %6s %6s %-12s" % ("deck","cpu_ch","slow%","top3%","late%","top3 gi"))
for r in sorted(rows, reverse=True)[:16]:
    print("%-14s %7.2f %5.0f%% %5.0f%% %5.0f%% %s" % (r[1], r[0], 100*r[2], 100*r[3], 100*r[5], r[4]))
