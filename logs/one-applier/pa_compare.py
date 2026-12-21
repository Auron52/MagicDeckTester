#!/usr/bin/env python3
"""One-applier step 3: compare MTG_POST_APPLY_ORACLE findings of a lever-OFF and a lever-ON run.

usage: pa_compare.py <off.jsonl> <on.jsonl> [--examples N] [--moved <on wins dir> <gt wins dir>]

--examples 0 lists every finding. --moved splits the applier-introduced findings into games the lever-ON run did NOT
move (the bar: none) and games it moved (their play differs, so a different payment is expected), using the wins
dirs (a game is keyed on the config name and seed = the config's s<base> + gi).

Each line is one audited TakeTurn with at least one finding (AIEngine.cpp postapply::AuditScope): job, gi, turn, phase,
path ("exec" = the executor's inline applier, "apply" = TurnSolver::ApplyPlan under MTG_ONE_APPLIER), findings.
Prints finding counts per kind for each run, and the findings the lever-ON run's APPLIER phases have that the
lever-OFF run does not have on the same (job, gi, turn, phase) -- the payment differences the one applier introduced.
"""
import json
import os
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


def read_wins(d):
    out = {}
    for f in os.listdir(d):
        if f.endswith('.wins'):
            base = int(f[:-5].rsplit('_s', 1)[1])
            for line in open(os.path.join(d, f)):
                p = line.split()
                if len(p) >= 2:
                    out[(f[:-5], base + int(p[0]))] = tuple(p[1:])
    return out


def main():
    argv = list(sys.argv[1:])
    nex = 5
    moved = None
    if '--examples' in argv:
        i = argv.index('--examples')
        nex = int(argv[i + 1])
        del argv[i:i + 2]
    if '--moved' in argv:
        i = argv.index('--moved')
        rw, gw = read_wins(argv[i + 1]), read_wins(argv[i + 2])
        moved = {k for k in rw if k in gw and rw[k] != gw[k]}
        del argv[i:i + 3]
    args = [a for a in argv if not a.startswith('--')]
    if nex == 0:
        nex = 10 ** 9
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
    new_um = Counter()
    ex_um = defaultdict(list)
    gone = Counter()
    for key, rs in on.items():
        on_f = Counter(strip(f) for r in rs if r['path'] == 'apply' for f in r['findings'])
        if not on_f:
            continue
        off_f = Counter(strip(f) for r in off.get(key, []) for f in r['findings'])
        is_moved = moved is None or (key[0], key[1]) in moved
        for f, n in (on_f - off_f).items():
            tgt, tex = (new, ex) if is_moved else (new_um, ex_um)
            tgt[kind(f)] += n
            if len(tex[kind(f)]) < nex:
                tex[kind(f)].append(f'{key[0]} seed={key[1]} T{key[2]} {key[3]}: {f}' + (f'  x{n}' if n > 1 else ''))
    for key, rs in off.items():
        off_f = Counter(strip(f) for r in rs for f in r['findings'])
        on_f = Counter(strip(f) for r in on.get(key, []) for f in r['findings'])
        if any(r['path'] == 'apply' for r in on.get(key, [])) or key not in on:
            for f, n in (off_f - on_f).items():
                gone[kind(f)] += n
    if moved is not None:
        print('\nIN GAMES THE LEVER DID NOT MOVE -- lever-ON applier findings NOT in the lever-OFF run (the bar: none):')
        if not new_um:
            print('  none')
        for k, n in sorted(new_um.items()):
            print(f'  {k}: {n}')
            for e in ex_um[k]:
                print(f'      {e}')
    print('\nlever-ON applier findings NOT in the lever-OFF run at the same phase (introduced by the applier)'
          + (', in MOVED games:' if moved is not None else ':'))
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
