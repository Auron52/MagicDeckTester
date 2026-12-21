#!/usr/bin/env python3
"""One-applier step 3: compare MTG_POST_APPLY_ORACLE findings of a lever-OFF and a lever-ON run.

usage: pa_compare.py <off.jsonl> <on.jsonl> [--examples N]

Each line is one audited TakeTurn with at least one finding (AIEngine.cpp postapply::AuditScope): job, gi, turn, phase,
path ("exec" = the executor's inline applier, "apply" = TurnSolver::ApplyPlan under MTG_ONE_APPLIER), findings.
Prints finding counts per kind for each run, and the findings the lever-ON run's APPLIER phases have that the
lever-OFF run does not have on the same (job, gi, turn, phase) -- the payment differences the one applier introduced.
"""
import json
import sys
from collections import Counter, defaultdict


def load(path):
    recs = defaultdict(list)
    for line in open(path):
        line = line.strip()
        if not line.startswith('{'):
            continue
        try:
            r = json.loads(line)
        except ValueError:
            continue
        # keyed on the game SEED (escstats::t_gi is not set on every lever path; the seed always is)
        recs[(r['job'], r['seed'], r['turn'], r['phase'])].append(r)
    return recs


def kind(f):
    return f.split(' ', 1)[0]


def strip(f):
    # the finding without the END-FLOAT pool detail and the oracle's suggested taps (they vary with the board)
    # the bill's {X} marker: the applier's bill keeps has_x after X was folded into generic, the executor's does not
    return f.split(' better[')[0].replace('{X}', '')


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    nex = 5
    if '--examples' in sys.argv:
        nex = int(sys.argv[sys.argv.index('--examples') + 1])
    off, on = load(args[0]), load(args[1])
    for name, recs in (('OFF', off), ('ON', on)):
        c = Counter()
        cp = Counter()
        for rs in recs.values():
            for r in rs:
                for f in r['findings']:
                    c[kind(f)] += 1
                    cp[(r['path'], kind(f))] += 1
        print(f'{name}: ' + ', '.join(f'{k}={v}' for k, v in sorted(c.items()))
              + '   by path: ' + ', '.join(f'{p}/{k}={v}' for (p, k), v in sorted(cp.items())))
    new = Counter()
    ex = defaultdict(list)
    gone = Counter()
    for key, rs in on.items():
        on_f = Counter(strip(f) for r in rs if r['path'] == 'apply' for f in r['findings'])
        if not on_f:
            continue
        off_f = Counter(strip(f) for r in off.get(key, []) for f in r['findings'])
        for f, n in (on_f - off_f).items():
            new[kind(f)] += n
            if len(ex[kind(f)]) < nex:
                ex[kind(f)].append(f'{key[0]} seed={key[1]} T{key[2]} {key[3]}: {f}')
    for key, rs in off.items():
        off_f = Counter(strip(f) for r in rs for f in r['findings'])
        on_f = Counter(strip(f) for r in on.get(key, []) for f in r['findings'])
        if any(r['path'] == 'apply' for r in on.get(key, [])) or key not in on:
            for f, n in (off_f - on_f).items():
                gone[kind(f)] += n
    print('\nlever-ON applier findings NOT in the lever-OFF run at the same phase (introduced by the applier):')
    if not new:
        print('  none')
    for k, n in sorted(new.items()):
        print(f'  {k}: {n}')
        for e in ex[k]:
            print(f'      {e}')
    print('\nlever-OFF findings absent with the lever ON (same phase): '
          + (', '.join(f'{k}={v}' for k, v in sorted(gone.items())) or 'none'))


if __name__ == '__main__':
    main()
