from pathlib import Path
import collections, json, re
s=Path('/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8')
lines=(s/'quality632.err').read_text().splitlines();decisions=collections.defaultdict(list)
for i,line in enumerate(lines):
 if not line.startswith('[p17] '):continue
 p16=lines[i-1];assert p16.startswith('[p16] '),(i,p16)
 h=re.search(r'j=(\S+) s=(\d+) T(\d+) sm=(\d+) h=(\S+)',line);assert h
 passes=[]
 for kind,depth,values in re.findall(r'([A-Z])(\d+):([0-9,-]+)',line):
  v=list(map(int,values.split(',')));assert len(v)==42
  passes.append(dict(kind=kind,depth=int(depth),enum_charge=v[34],cache_hit_units=v[38],counters=v))
 decisions[h[1]].append(dict(seed=int(h[2]),turn=int(h[3]),second_main=int(h[4]),state_hash=h[5],p16=p16,passes=passes,enum_charge=sum(p['enum_charge'] for p in passes)))
assert sum(map(len,decisions.values()))==197 and len(decisions)==51
summary={}
for name,ds in decisions.items():
 if not name.endswith('-old'):continue
 base=name[:-4];native=decisions[base+'-A'];full=decisions[base+'-A_full_tail']
 first=[]
 for a,b in zip(ds,native):
  if a['p16']!=b['p16']:
   first=[dict(arm='old',decision=a),dict(arm='A',decision=b)];break
 summary[base.replace('quality632-','')]=dict(enum_charge_totals=dict(old=sum(d['enum_charge'] for d in ds),A_native=sum(d['enum_charge'] for d in native),A_full=sum(d['enum_charge'] for d in full)),first_difference=first)
out=dict(status='COMPLETE',engine632_exit=0,driver632_exit=0,analysis_only=True,games=51,decisions=197,unit_site_offset=18,enum_charge_site_ordinal=16,scope='Attributable print-only per-pass ledger; each P16/P17 pair emitted in one fwrite. Counters are charged units, not raw visits. These observations do not establish that a specific charge is A-added and nonemitting; the proposed credit needs its own exact emission observer.',summary=summary)
(s/'quality634-result.json').write_text(json.dumps(out,indent=2)+'\n');(s/'quality634-decisions.json').write_text(json.dumps(decisions,indent=2)+'\n')
print('analysis634 complete197 tagged decisions /51exact games')
