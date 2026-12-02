import gzip, json, glob, os, sys
rows=[]
for f in sorted(glob.glob('decks/*/*.keepmodel.exhaustive.raw.json.gz')):
    if os.path.getsize(f) > 150e6: continue
    with gzip.open(f,'rt') as fh: d=json.load(fh)
    m=d['meta']; R=m.get('R'); 
    tot_cells=0; tot_cnt=0; c7=0; n7=0; per={}
    for s in d['sizes']:
        H=s['H']; nc=0; cnt=0
        for e in s['entries']:
            for c in e['count']: nc+=1; cnt+=c
        per[H]=(nc,cnt); tot_cells+=nc; tot_cnt+=cnt
    nc7,cnt7=per.get(7,(0,0))
    sub_cells=tot_cells-nc7; sub_cnt=tot_cnt-cnt7
    rows.append((os.path.basename(os.path.dirname(f)),R,str(m.get("r_batch"))+"/fe"+str(m.get("flip_eps")),m.get('depth'),m.get('budget_ms'),tot_cells,cnt7/max(1,nc7),sub_cnt/max(1,sub_cells),tot_cnt/tot_cells, tot_cnt/(tot_cells*R)))
    print("%-28s R=%s rb=%s d%s b%s cells=%8d meanR7=%5.2f meanRsub=%5.2f meanR=%5.2f frac_of_cap=%.3f"%rows[-1], flush=True)
