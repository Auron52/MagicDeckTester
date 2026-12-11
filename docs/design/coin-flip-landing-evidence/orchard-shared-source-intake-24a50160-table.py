from pathlib import Path
import gzip,hashlib,json,sys,xml.etree.ElementTree as ET
w=Path('/workspaces/MagicDeckTester/.claude/worktrees/coin-soulfire-final')
deck,expected=sys.argv[1],int(sys.argv[2])
path=w/f'decks/{deck}/{deck}.keepmodel.exhaustive.profile.json.gz'
table=json.load(gzip.open(path,'rt'))['exhaustive_keep'];buckets=table['buckets']
names={n:i for i,b in enumerate(buckets) for n in b};assert len(names)==sum(map(len,buckets))
capacity=[0]*len(buckets)
for c in ET.parse(w/f'decks/{deck}/{deck}.cod').find("zone[@name='main']"):capacity[names[c.attrib['name']]]+=int(c.attrib['number'])
assert sum(capacity)==60
seen=set()
for e in table['entries']:
 c=tuple(e['comp']);assert len(c)==len(buckets) and sum(c)==7 and c not in seen
 assert all(0<=n<=capacity[i] for i,n in enumerate(c))
 assert len(e['keep'])==14 and all(v in (0,1) for v in e['keep'])
 assert len(e['bottom_keep'])==14
 assert all(len(r)==len(buckets) and sum(r)==7-i//2 and all(0<=n<=c[j] for j,n in enumerate(r)) for i,r in enumerate(e['bottom_keep']))
 seen.add(c)
c=[0]*len(buckets);count=0
def walk(i,left):
 global count
 if i==len(buckets)-1:
  if left<=capacity[i]:
   c[i]=left;count+=1;assert tuple(c) in seen
  return
 for n in range(min(left,capacity[i])+1):c[i]=n;walk(i+1,left-n)
walk(0,7)
assert count==len(seen)==expected
assert table['max_mull']==6 and table['bottoming_enabled'] is True
print(json.dumps(dict(deck=deck,possible_compositions=count,valid_bottom_rows=count*14,table_sha256=hashlib.sha256(path.read_bytes()).hexdigest())))
