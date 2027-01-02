# Scan duel.json traces: steps whose why holds >1 NC-K vote blocks, and how many are byte-identical repeats.
import json,sys,glob,collections,os
tot=collections.Counter()
for f in sorted(glob.glob(sys.argv[1]+'/*_duel.json')):
    job=os.path.basename(f).split('_gi')[0]
    if job.startswith('AB'): continue
    try: d=json.load(open(f))
    except Exception as e: continue
    for s in d['steps']:
        w=s.get('why')
        if not w: continue
        L=w if isinstance(w,list) else w.split('\n')
        starts=[i for i,l in enumerate(L) if "(the side's own view)" in l]
        if len(starts)<2: continue
        blocks=[tuple(L[a:b]) for a,b in zip(starts,starts[1:]+[len(L)])]
        # identical consecutive repeats
        rep=sum(1 for a,b in zip(blocks,blocks[1:]) if a==b)
        distinct=len(set(blocks))
        if rep>=1:
            actor=s.get('actor'); print('%-34s seq=%3s r%s actor=%s kind=%s phase=%s votes=%d distinct=%d identical_repeats=%d text=%s'%(job,s.get('seq'),s.get('round'),actor,s.get('kind'),s.get('phase'),len(blocks),distinct,rep,(s.get('text') or '')[:60]))
            tot[job]+=rep
print(tot)
