import sys,re,collections
# usage: slow_by_gi.py <deckprefix-regex> <batch.err>...
pat=re.compile(r"SLOW-GAME (\d+)ms\s+job=(\S+) gi=(\d+) wt=(-?\d+) units=(\d+)")
rx=re.compile(sys.argv[1])
by=collections.defaultdict(lambda:[0,0,0]); tot=0
for p in sys.argv[2:]:
    for l in open(p,errors="replace"):
        if "SLOW-GAME" not in l: continue
        m=pat.search(l)
        if not m or not rx.search(m.group(2)): continue
        ms,gi,u=int(m.group(1)),int(m.group(3)),int(m.group(5))
        b=by[gi]; b[0]+=1; b[1]+=ms; b[2]+=u; tot+=ms
print("slow core-h %.1f"%(tot/3.6e6))
for gi,b in sorted(by.items(), key=lambda kv:-kv[1][1])[:10]:
    print(" gi",gi,"n",b[0],"core-h %.1f"%(b[1]/3.6e6),"mean s %.0f"%(b[1]/b[0]/1e3),"mean units %.0f"%(b[2]/b[0]), "ms/unit %.4f"%(b[1]/b[2]))
