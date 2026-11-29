#!/usr/bin/env python3
"""Per-decision oracle flag comparison of two arms: cmpdec.py <dir> <tagA> <tagB>.

Each arm is one pooled batch of one-game jobs (arm.sh), its .err holding the flag lines (cut to class, ctx, plan,
detail) and one DECISION-COST line per decision (MTG_MANA_ORACLE_HEAVY=1). Lines of one job stay in order, so a decision
is (job, ordinal among the job's DECISION-COST lines). A decision FINISHED when its DECISION-COST has no BUDGET-SPENT;
it is TABLE-CAPPED when a flag says the payment search was cut (CAPPED, or UNMODELED "payment enumeration capped").
Reports: flag (class, plan) multisets on decisions finished and uncapped on both arms (must be identical); the classes
on decisions capped in one arm only; per arm totals; play digests per job."""
import re, sys, collections
FL = re.compile(r'\[mana-oracle\] ([A-Z][A-Z-]+) seed=\d+ job=(\S+) gi=\d+ (T\d+ m\d) plan=\{(.*?)\}(?: \| (.*))?$')
DC = re.compile(r'\[mana-oracle\] DECISION-COST seed=\d+ job=(\S+) gi=\d+ (T\d+ m\d) plans=(\d+).*?applies=(\d+).*?priced_ms=(\d+) ms=(\d+)(.*?)\|')

def tablecap(cls, detail):
    return cls == 'CAPPED' or (cls == 'UNMODELED' and 'enumeration capped' in (detail or ''))

def load(d, tag):
    dec = collections.defaultdict(list)
    pend = collections.defaultdict(list)
    for l in open(d + '/' + tag + '.err', errors='replace'):
        l = l.rstrip('\n')
        m = DC.match(l)
        if m:
            job, ctx = m.group(1), m.group(2)
            fl = pend.pop(job, [])
            dec[job].append(dict(ctx=ctx, plans=int(m.group(3)), applies=int(m.group(4)), priced=int(m.group(5)),
                                 ms=int(m.group(6)), capped='BUDGET-SPENT' in m.group(7),
                                 tcap=any(tablecap(c, x) for c, p, x in fl),
                                 flags=collections.Counter((c, p) for c, p, x in fl)))
            continue
        m = FL.match(l)
        if m and m.group(1) not in ('DECISION', 'PLAN-COST', 'GATE-COST'):
            pend[m.group(2)].append((m.group(1), m.group(4), m.group(5)))
    dig = {}
    for l in open(d + '/' + tag + '.out', errors='replace'):
        m = re.match(r'(\S+): played=\d+ .*digest=(\S+) ', l)
        if m: dig[m.group(1)] = m.group(2)
    return dec, dig

def main(d, a, b):
    da, ga = load(d, a); db, gb = load(d, b)
    n_clean = n_bad = 0
    cap_diff = collections.Counter()
    moved = collections.defaultdict(collections.Counter)
    states = collections.Counter()
    for job in sorted(set(da) | set(db)):
        la, lb = da.get(job, []), db.get(job, [])
        if len(la) != len(lb): print('%s: decision count %d vs %d' % (job, len(la), len(lb)))
        for i, (x, y) in enumerate(zip(la, lb)):
            if x['ctx'] != y['ctx'] or x['plans'] != y['plans']:
                print('%s #%d: decision mismatch %s/%d vs %s/%d' % (job, i, x['ctx'], x['plans'], y['ctx'], y['plans'])); continue
            sa = 'capped' if x['capped'] else ('tablecap' if x['tcap'] else 'clean')
            sb = 'capped' if y['capped'] else ('tablecap' if y['tcap'] else 'clean')
            states[(sa, sb)] += 1
            if sa == 'clean' and sb == 'clean':
                n_clean += 1
                if x['flags'] != y['flags']:
                    n_bad += 1
                    print('%s #%d %s FLAG-DIFF only-%s %s only-%s %s' % (job, i, x['ctx'], a, dict(x['flags'] - y['flags']),
                                                                       b, dict(y['flags'] - x['flags'])))
            else:
                ca = collections.Counter(c for (c, p), k in x['flags'].items() for _ in range(k))
                cb = collections.Counter(c for (c, p), k in y['flags'].items() for _ in range(k))
                for c in set(ca) | set(cb): moved[(sa, sb)][c] += cb[c] - ca[c]
    print('decision states (%s, %s): %s' % (a, b, dict(states)))
    print('finished and uncapped on both: %d decisions, flag (class, plan) diffs among them: %d' % (n_clean, n_bad))
    for k, v in sorted(moved.items()):
        print('  class change %s -> %s on those decisions (%s minus %s): %s' % (k[0], k[1], b, a, dict(v)))
    for tag, dd in ((a, da), (b, db)):
        fl = collections.Counter()
        for l in dd.values():
            for x in l:
                for (c, p), k in x['flags'].items(): fl[c] += k
        nc = sum(x['capped'] for l in dd.values() for x in l)
        nt = sum(x['tcap'] and not x['capped'] for l in dd.values() for x in l)
        ms = sum(x['ms'] for l in dd.values() for x in l)
        pr = sum(x['priced'] for l in dd.values() for x in l)
        print('%s: decisions=%d capped(CAPPED-DECISION)=%d table-capped=%d oracle_ms=%d priced_ms=%d' % (
            tag, sum(len(l) for l in dd.values()), nc, nt, ms, pr))
        print('%s flags: %s' % (tag, dict(sorted(fl.items()))))
    common = [j for j in ga if j in gb]
    diff = [j for j in common if ga[j] != gb[j]]
    print('play digests: %d jobs compared, %d differ %s' % (len(common), len(diff), diff))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2], sys.argv[3])
