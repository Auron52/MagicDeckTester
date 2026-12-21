import sys,collections,runpy
# setdelta.py <dir>: for the cast-set first-difference turns of turndiff.py, tally per card: cast by draft only / generic only.
sys.argv=[sys.argv[0],sys.argv[1]]
import io,contextlib
buf=io.StringIO()
with contextlib.redirect_stdout(buf): g=runpy.run_path(__file__.replace('setdelta.py','turndiff.py'),run_name='__main__')
ex=g['ex']; tally=collections.Counter(); idle=collections.Counter()
for opp,i,r,dw,gw,a,b in ex['cast-set']+ex['land/fetch-only']:
    ca=collections.Counter(x[1] if x[0]!='ABILITY' else x[1]+':'+x[2][:8] for x in a if x[0] in('CAST_SPELL','ABILITY') and 'search for l' not in x[2])
    cb=collections.Counter(x[1] if x[0]!='ABILITY' else x[1]+':'+x[2][:8] for x in b if x[0] in('CAST_SPELL','ABILITY') and 'search for l' not in x[2])
    for k,v in (ca-cb).items(): tally[k,'draft-only']+=v
    for k,v in (cb-ca).items(): tally[k,'generic-only']+=v
    if not ca: idle['draft idle']+=1
    if not cb: idle['generic idle']+=1
cards=sorted({k for k,_ in tally})
for c in cards: print(f'{c:40s} draft-only {tally[c,"draft-only"]:3d}  generic-only {tally[c,"generic-only"]:3d}')
print(dict(idle))
