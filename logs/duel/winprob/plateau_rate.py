import re,collections,sys
# P(side wins | a main-phase K decision where no sample proposed a win), per batch.err (last attempt segments mixed: dedupe by (job,seed,T,pre))
tot=collections.Counter(); wins=collections.Counter(); games=collections.defaultdict(set)
for f in sys.argv[1:]:
    win={}; side={}
    lines=open(f,errors='replace').read().split('\n')
    for l in lines:
        m=re.match(r'\[duel\] job=(\S+) .*a_seed=(\d+) b_seed=(\d+).*winner=(\S+)',l)
        if m: win[m.group(1)]=m.group(4); side[(m.group(1),m.group(2))]='A'; side[(m.group(1),m.group(3))]='B'
    seen=set()
    for l in lines:
        m=re.match(r'\[nc-k\] seed=(\d+) T(\d+) pre=(\d) .*proposed=(\d+) .*job=(\S+)',l)
        if not m: continue
        sd,T,pre,prop,job=m.groups()
        if job not in win or (job,sd) not in side: continue
        k=(f,job,sd,T,pre)
        if k in seen: continue
        seen.add(k)
        w = win[job]==side[(job,sd)]
        key='plateau' if prop=='0' else 'proposal'
        tot[key]+=1; wins[key]+=w
        if prop=='0': games[(f,job,sd)].add(w)
for k in tot: print(k, tot[k], 'win rate %.3f'%(wins[k]/tot[k]))
g=list(games.values()); print('games with >=1 plateau decision', len(g), 'won', sum(1 for x in g if True in x))
