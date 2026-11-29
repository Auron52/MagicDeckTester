#!/usr/bin/env python3
"""Per-decision oracle flag comparison of two arms (cmpdec.py <tagA> <tagB>).

Each arm's .err carries, per job, the flag lines of a decision followed by its DECISION-COST line. Lines of one job
stay in order (one worker plays a job), so a decision is (job, its ordinal among the job's DECISION-COST lines).
A decision FINISHED when its DECISION-COST line has no BUDGET-SPENT. Report:
  * decisions finished on both arms whose flag multisets differ (must be none);
  * per arm: finished / capped decisions, games with CAPPED-DECISION;
  * play digests per job.
"""
import re, sys, collections
S = '/workspaces/MagicDeckTester/build/scratch/bs-oracle/'
FL = re.compile(r'\[mana-oracle\] ([A-Z][A-Z-]+) seed=\d+ job=(\S+) gi=\d+ (T\d+ m\d)')
DC = re.compile(r'\[mana-oracle\] DECISION-COST seed=\d+ job=(\S+) gi=\d+ (T\d+ m\d) plans=(\d+).*?applies=(\d+).*?priced_ms=(\d+) ms=(\d+)(.*?)\|')

def load(tag):
    dec = collections.defaultdict(list)          # job -> [(ctx, plans, applies, priced, ms, capped, wallcap, flags)]
    pend = collections.defaultdict(collections.Counter)
    for l in open(S + tag + '.err', errors='replace'):
        m = DC.match(l)
        if m:
            job, ctx = m.group(1), m.group(2)
            tail = m.group(7)
            dec[job].append(dict(ctx=ctx, plans=int(m.group(3)), applies=int(m.group(4)), priced=int(m.group(5)),
                                 ms=int(m.group(6)), capped='BUDGET-SPENT' in tail, wall='WALL-BP-CAP' in tail,
                                 flags=pend.pop(job, collections.Counter())))
            continue
        m = FL.match(l)
        if m and m.group(1) not in ('DECISION', 'PLAN-COST', 'GATE-COST'):
            pend[m.group(2)][m.group(1)] += 1
    dig = {}
    for l in open(S + tag + '.out', errors='replace'):
        m = re.match(r'(\S+): played=\d+ .*digest=(\S+) ', l)
        if m: dig[m.group(1)] = m.group(2)
    return dec, dig

def main(a, b):
    da, ga = load(a); db, gb = load(b)
    both = bad = only_a = only_b = cap_both = 0
    for job in sorted(set(da) | set(db)):
        la, lb = da.get(job, []), db.get(job, [])
        if len(la) != len(lb): print('%s: decision count %d vs %d' % (job, len(la), len(lb)))
        for i, (x, y) in enumerate(zip(la, lb)):
            if x['ctx'] != y['ctx'] or x['plans'] != y['plans']:
                print('%s #%d: decision mismatch %s/%d vs %s/%d' % (job, i, x['ctx'], x['plans'], y['ctx'], y['plans'])); continue
            if not x['capped'] and not y['capped']:
                both += 1
                if x['flags'] != y['flags']:
                    bad += 1
                    print('%s #%d %s FLAG-DIFF %s vs %s' % (job, i, x['ctx'], dict(x['flags']), dict(y['flags'])))
            elif x['capped'] and y['capped']: cap_both += 1
            else:
                fin, arm = (y, b) if x['capped'] else (x, a)
                if x['capped']: only_b += 1
                else: only_a += 1
                print('%s #%d %s plans=%d finishes only on %s (%s: applies %d priced %d s ms %d s)' % (
                    job, i, x['ctx'], x['plans'], arm, arm, fin['applies'], fin['priced'] // 1000, fin['ms'] // 1000))
    print('finished on both: %d, flag diffs among them: %d; capped on both: %d; finished only on %s: %d, only on %s: %d'
          % (both, bad, cap_both, a, only_a, b, only_b))
    for tag, d in ((a, da), (b, db)):
        capg = sorted(j for j, l in d.items() if any(x['capped'] for x in l))
        nc = sum(x['capped'] for l in d.values() for x in l)
        nw = sum(x['wall'] for l in d.values() for x in l)
        fl = collections.Counter()
        for l in d.values():
            for x in l: fl.update(x['flags'])
        print('%s: decisions=%d capped=%d (wall-backstop %d), games with a capped decision %d: %s' % (
            tag, sum(len(l) for l in d.values()), nc, nw, len(capg), ' '.join(j.split('__')[1] for j in capg)))
        print('%s flags: %s' % (tag, dict(sorted(fl.items()))))
    dd = [j for j in ga if j in gb and ga[j] != gb[j]]
    print('play digests: %d jobs compared, %d differ %s' % (len([j for j in ga if j in gb]), len(dd), dd))

if __name__ == '__main__':
    main(sys.argv[1], sys.argv[2])
