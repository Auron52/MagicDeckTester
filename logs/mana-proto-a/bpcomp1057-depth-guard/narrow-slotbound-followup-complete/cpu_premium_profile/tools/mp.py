import gzip,re,sys,collections,json
src=sys.argv[1]
f=gzip.open(src,'rt') if src.endswith('.gz') else open(src)
T=collections.defaultdict(lambda: collections.Counter())
for l in f:
    if not l.startswith('[mana-play]'): continue
    kv=dict(x.split('=',1) for x in l.split()[1:] if '=' in x)
    job=kv['job'].split('__',1)[1]; deck=job.rsplit('_alpha',1)[0]
    c=T[deck]
    c['games']+=1; c['game_ns']+=int(kv['game_ns'])
    for site in ('gate','consider'):
        v=list(map(int,kv[site].split('/'))); c[site+'_asks']+=v[0]; c[site+'_ns']+=v[5]
        t=list(map(int,kv['t'+site].split('/')))
        for i,x in enumerate(t): c[f'{site}_t{i}']+=x
        r=list(map(int,kv['r'+site].split('/')))
        for i,x in enumerate(r): c[f'{site}_r{i}']+=x
    pc=list(map(int,kv['pc'].split('/'))); c['pc_asks']+=pc[0]; c['pc_ns']+=pc[5]
    rp=list(map(int,kv['repair'].split('/'))); c['repair_ns']+=rp[2]
    po=list(map(int,kv['policy'].split('/'))); c['policy_ns']+=po[2]
    rt=list(map(int,kv['retire'].split('/'))); c['retire_ns']+=rt[2]
    pr=list(map(int,kv['priority'].split('/'))); c['priority_ns']+=pr[2]
    srm=list(map(int,kv['srm'].split('/'))); c['srm_hits']+=srm[0]
    pf=list(map(int,kv['pf'].split('/'))); c['pf_asks']+=pf[0]; c['pf_ref']+=pf[1]; c['pf_rebuild']+=pf[2]; c['pf_cb']+=pf[3]
json.dump(T,open(sys.argv[2],'w'))
