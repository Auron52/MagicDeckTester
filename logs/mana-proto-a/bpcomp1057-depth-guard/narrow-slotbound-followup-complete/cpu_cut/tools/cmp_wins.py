# usage: cmp_wins.py <dirA> <dirB> [names-from-manifest.json]
import sys, os, json, filecmp
a, b = sys.argv[1], sys.argv[2]
names = sorted(f for f in os.listdir(a) if f.endswith('.wins') or f.endswith('.units'))
if len(sys.argv) > 3:
    want = {j['name'] for j in json.load(open(sys.argv[3]))['jobs']}
    names = [n for n in names if n.rsplit('.', 1)[0] in want]
same = diff = missing = 0
for n in names:
    pb = os.path.join(b, n)
    if not os.path.exists(pb): missing += 1; print('MISSING', n); continue
    if filecmp.cmp(os.path.join(a, n), pb, shallow=False): same += 1
    else: diff += 1; print('DIFF', n)
print(f'identical={same} differ={diff} missing={missing} of {len(names)}')
