import re, sys
def load(p):
    d = {}
    for l in open(p):
        m = re.match(r"(\S+): played=(\d+) avg=(\S+) digest=(\S+)", l)
        if m: d[m.group(1)] = (m.group(2), m.group(3), m.group(4))
    return d
a, b = load(sys.argv[1]), load(sys.argv[2])
same = [k for k in b if k in a and a[k] == b[k]]
diff = [k for k in b if k in a and a[k] != b[k]]
print(f"phaseA jobs={len(a)} new jobs={len(b)} identical={len(same)} moved={len(diff)} missing={len(set(a)-set(b))}")
for k in sorted(diff): print(" ", k, a[k], "->", b[k])
