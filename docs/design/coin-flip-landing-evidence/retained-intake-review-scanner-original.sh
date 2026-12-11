python3 - <<'PY'
import gzip,json,xml.etree.ElementTree as E,time,hashlib,sys
from pathlib import Path
w=Path('.claude/worktrees/coin-soulfire-final');old=Path('.claude/worktrees/coin-final-verify');jobs=sum([json.loads((old/'test/logs'/m/'manifest.json').read_text())['jobs'] for m in ['smoke','regression']],[]);start=time.time();tot=0;fails=[]
for d in sorted({j['deck'] for j in jobs}):
 p=w/next(j['profile'] for j in jobs if j['deck']==d);profile=json.loads(p.read_text());p=Path(str(p)[:-13]+'.keepmodel.exhaustive.profile.json.gz')
 if not p.exists():continue
 try:
  with gzip.open(p,'rt') as f:
   buf=f.read(65536);mark=buf.index('"entries":[');head=json.loads(buf[:mark]+'"entries":[]}}')['exhaustive_keep'];buf=buf[mark+len('"entries":['):]
   buckets=head['buckets'];n2b={n:i for i,b in enumerate(buckets) for n in b};assert len(n2b)==sum(map(len,buckets));cap=[0]*len(buckets)
   for a in profile.get('mulligan',{}).get('keep_table_alias',[]):
    if a['name'] not in n2b and a['as'] in n2b:n2b[a['name']]=n2b[a['as']]
   if d.endswith('.cod'):cards={c.attrib['name']:int(c.attrib['number']) for c in E.parse(w/d).find("zone[@name='main']")}
   else:
    cards={}
    for line in (w/d).read_text().splitlines():
     try:num,name=line.split(' ',1);cards[name]=int(num)
     except:pass
   for name,num in cards.items():cap[n2b[name]]+=num
   assert sum(cap)==60
   ways=[1]+[0]*7
   for c in cap:ways=[sum(ways[i-j] for j in range(min(c,i)+1)) for i in range(8)]
   dec=json.JSONDecoder();pos=0;n=0;prev=None
   while True:
    while pos<len(buf) and buf[pos] in ' ,\r\n\t':pos+=1
    if pos<len(buf) and buf[pos]==']':break
    try:e,end=dec.raw_decode(buf,pos)
    except json.JSONDecodeError:
     more=f.read(1024*1024)
     if not more:raise
     buf=buf[pos:]+more;pos=0;continue
    pos=end;c=tuple(e['comp']);assert len(c)==len(cap) and sum(c)==7 and all(0<=x<=cap[i] for i,x in enumerate(c));assert prev is None or prev<c;prev=c
    assert len(e['keep'])==14 and all(x in (0,1) for x in e['keep']);rows=e['bottom_keep'];assert len(rows)==14
    assert all(len(r)==len(cap) and sum(r)==7-i//2 and all(0<=x<=c[j] for j,x in enumerate(r)) for i,r in enumerate(rows));n+=1
   assert n==ways[7],(n,ways[7]);assert head['max_mull']==6 and head['bottoming_enabled'] is True
  tot+=n;print(json.dumps(dict(deck=Path(d).stem,status='PASS',entries=n,sha256=hashlib.sha256(p.read_bytes()).hexdigest())),flush=True)
 except Exception as e:
  fails.append((d,str(e)));print(json.dumps(dict(deck=Path(d).stem,status='FAIL',reason=str(e))),flush=True)
print(json.dumps(dict(summary=True,entries=tot,failures=fails,seconds=round(time.time()-start,2))),flush=True)
PY