import sys,collections,runpy,io,contextlib
# setcases.py <dir>: list cast-set first-difference turns where draft idles, or draft-only Wave / Grove activations.
sys.argv=[sys.argv[0],sys.argv[1]]
buf=io.StringIO()
with contextlib.redirect_stdout(buf): g=runpy.run_path(__file__.replace('setcases.py','turndiff.py'),run_name='__main__')
ex=g['ex']
def sp(L): return [x[1]+(':'+x[2][:6] if x[0]=='ABILITY' else '') for x in L if x[0] in('CAST_SPELL','ABILITY','PLAY_LAND','REVEAL') ]
for tag in ('idle','wave','grove'):
    print('=====',tag); dw=gw=0
    for opp,i,r,d,gn,a,b in ex['cast-set']+ex['land/fetch-only']:
        ca=[x for x in a if x[0] in('CAST_SPELL','ABILITY') and 'search for l' not in x[2]]
        cb=[x for x in b if x[0] in('CAST_SPELL','ABILITY') and 'search for l' not in x[2]]
        hit={'idle':not ca and cb,'wave':any(x[1]=='Parallax Wave' and x[0]=='ABILITY' for x in ca) and not any(x[1]=='Parallax Wave' and x[0]=='ABILITY' for x in cb),
             'grove':any(x[1]=='Sterling Grove' and x[0]=='ABILITY' for x in ca) and not any(x[1]=='Sterling Grove' and x[0]=='ABILITY' for x in cb)}[tag]
        if hit:
            dw+=d; gw+=gn
            print(f'  {opp} {i} r{r} draft {"WIN" if d else "loss"} generic {"WIN" if gn else "loss"}\n     D {sp(a)}\n     G {sp(b)}')
    print('  draft wins',dw,'generic wins',gw)
