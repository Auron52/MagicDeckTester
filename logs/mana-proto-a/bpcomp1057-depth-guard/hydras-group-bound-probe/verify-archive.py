#!/usr/bin/env python3
"""Verify the focused group-aware walk-bound control."""
import csv
import gzip
import json
from pathlib import Path

p=Path(__file__).resolve().parent
m=json.loads((p/'manifest.json').read_text())
assert len(m['jobs'])==1
j=m['jobs'][0]
assert j['seed']==j['game_index']==1541284 and j['games']==1
rows={}
for arm in ('0','1'):
    out=(p/f'{arm}.out').read_text()
    with gzip.open(p/f'{arm}.err.gz','rt') as f:err=f.read()
    assert 'avg=7.0000 digest=5fd39a5667e61cd5' in out and 'units=77389' in out
    assert '[play]' in err and 'depth=5 budget=20ms' in err
    with (p/f'{arm}-census.tsv').open() as f:
        rr=list(csv.DictReader((x for x in f if not x.startswith('#')),delimiter='\t'))
    assert len(rr)==7 and all(r['contended']=='0' for r in rr)
    rows[arm]=[{k:v for k,v in r.items() if k!='wall_us'} for r in rr]
    t6=next(r for r in rr if r['turn']=='6')
    assert (t6['units'],t6['u_enum_charge'],t6['u_fs_bp_wave'],t6['w_odo'],t6['enum_emitted'])==('18276','11109','208','25202','2439')
assert rows['0']==rows['1']
ex=json.loads((p/'bound-excerpt.json').read_text())
assert all(v['row_index']==9255 for v in ex.values())
assert 'bound=12' in ex['original']['row'] and 'bound=21' in ex['A']['row']
assert ex['A']['row']==ex['group_bound_on']['row']
print('Hydras group-bound probe: OK')
