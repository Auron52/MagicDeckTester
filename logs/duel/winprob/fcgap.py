import re,sys,collections
# Per game: the loser's LAST forecast of the winner before the kill: did sample 0 predict the kill (turns < develop) and when?
f=sys.argv[1]; dev=int(sys.argv[2]) if len(sys.argv)>2 else 3
fc=collections.defaultdict(list); res={}
for l in open(f,errors='replace'):
    m=re.match(r'\[duel-dev\] job=(\S+) gi=\d+ round=(\d+) by=(\w) life=(-?\d+) turns=(\d+)(.*)',l)
    if m:
        job,r,by,life,t,rest=m.groups(); fc[job].append((int(r),by,int(life),int(t),re.findall(r'atk=(\d+)',rest)))
    m=re.match(r'\[duel\] job=(\S+) .*winner=(\w+) round=(\d+) a_life=(-?\d+) b_life=(-?\d+)',l)
    if m: res[m.group(1)]=(m.group(2),int(m.group(3)))
cnt=collections.Counter()
for job,(w,R) in sorted(res.items()):
    if w not in 'AB': continue
    L='B' if w=='A' else 'A'
    mine=[x for x in fc[job] if x[1]==L]
    if not mine: continue
    last=mine[-1]
    r,by,life,t,atk=last
    pred = 'kill@k=%d'%t if t<dev else 'no kill in %d'%dev
    # actual: the winner's next turn after the loser's forecast at round r: if loser is A, winner B acts in the same round r
    k_act = R - r + 1
    print(f"{job:34s} loser={L} lastfc round={r} life={life} {pred:14s} actual k={k_act}  atk/turn={atk}")
    cnt[(pred.startswith('kill'), t==k_act if t<dev else False)]+=1
print(cnt)
