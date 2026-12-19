#!/usr/bin/env python3
"""Rollouts-split screen S (both split components on, p100, mtg.inner4) over seven held-out blocks, against each block's
original arm O, and against A-in-both RS (rollouts with A, the inner3 runs) where RS exists:

  per-block and pooled per-deck nets S-O; pooled S-O vs RS-O over the six blocks RS covers (everything but 1542000);
  later / earlier games; A-only forecast divergences; the 34 fresh A-earlier gains of 1542000; units per block; same-batch
  CPU and units on 1542000 (both arms ran in this batch); the drift check of the original arm (the 1542000 original arm of
  this batch against the archive, incl. the six AccomplishedAlchemist games the identity arm differed on).

argv[1]: destination (default psplit_p100_pooled). CHECK_OUT overrides the run directory.

v2 (December 19), after the cross-job latch (`augview::Split()`, fixed in d949dcdaa) was found:
  * 1542000 is ALWAYS scored against the ARCHIVED original (the same-batch original arm is contaminated by the latch);
    the same-batch drift is still reported.
  * CLEAN_ORIG=<run dir of run-clean-orig.py> replaces the contaminated inner3_paired_full originals of 1550000/1551000
    (rows and fd set) with clean A-off-only ones.
  * PREV=<all-games.json.gz of an earlier screen> adds a per-deck pooled trial-vs-PREV column (Q vs S); LABEL names the arm.
  * Same-batch CPU/units on 1542000 compare against a contaminated original arm (90 of 69,000 games differ), so read them
    as approximate."""

import gzip
import json
import os
import re
import sys
from collections import Counter, defaultdict
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
RUN = Path(os.environ.get('CHECK_OUT', '/workspaces/MagicDeckTester/build/scratch/mana-proto-a/psplit-p100-pooled'))
FD = re.compile(r'^\[fd-diverge\] seed=(\d+) job=(\S+)')
ROW = re.compile(r'^([^:]+): played=(\d+) avg=\S+ digest=\S+ ms=\d+ units=(\d+) cpu=(\d+)(?: .*)?$')
CLEAN = os.environ.get('CLEAN_ORIG')
PREV = os.environ.get('PREV')
LABEL = os.environ.get('LABEL', 'S')
BLOCKS = ('1541000', '1542000', '1543000', '1544000', '1545000', '1550000', '1551000')


def load(path):
    return json.load(gzip.open(path, 'rt'))


def score(turn):
    return turn if turn > 0 else 9


def fdset(path):
    return {(d, int(s)) for d, s in json.loads(Path(path).read_text())['fd']['old']}


def references():
    """block -> (original rows {deck: {seed: row}}, original fd set, RS rows or None)."""
    rs4 = load(HERE / 'inner3_p100_pooled/all-games.json.gz')
    pub = load(ROOT / 'full-alpha-bloom-1541000-complete/all-games.json.gz')
    refs = {'1541000': ({d: pub[d]['old'] for d in pub}, fdset(ROOT / 'full-alpha-bloom-1541000-complete/result.json'),
                        rs4['1541000'])}
    arc = load(ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/all-games.json.gz')
    refs['1542000'] = ({d: arc[d]['old'] for d in arc},
                       fdset(ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/result.json'), None)
    blk = load(HERE / 'fresh1543000_slim_sidecar/block/all-games.json.gz')
    refs['1543000'] = ({d: blk[d]['old'] for d in blk}, fdset(HERE / 'fresh1543000_slim_sidecar/block/result.json'),
                       rs4['1543000'])
    for b in ('1544000', '1545000'):
        rows = load(HERE / f'block{b}_allowance_p50/all-games.json.gz')
        refs[b] = ({d: rows[d]['old'] for d in rows}, fdset(HERE / f'block{b}_allowance_p50/result.json'), rs4[b])
    pf = load(HERE / 'inner3_paired_full/all-games.json.gz')
    pf_fd = fdset(HERE / 'inner3_paired_full/result.json')
    for b in ('1550000', '1551000'):
        lo, hi = int(b), int(b) + 1000
        refs[b] = ({d: pf[b][d]['old'] for d in pf[b]}, {(d, s) for d, s in pf_fd if lo <= s < hi},
                   {d: pf[b][d]['trial'] for d in pf[b]})
    if CLEAN:
        run = Path(CLEAN)
        assert json.loads((run / 'meta.json').read_text()).get('engine_exit') == 0
        rows = defaultdict(lambda: defaultdict(dict))
        for wins in sorted((run / 'wins').glob('k*__old__*.wins')):
            name = wins.name[:-5]
            block, _, rest = name.split('__', 2)
            deck = rest.rsplit('_alpha_bloom_c', 1)[0]
            units = dict(l.split() for l in (run / 'wins' / (name + '.units')).read_text().splitlines())
            for line in wins.read_text().splitlines():
                seed, wt, digest = line.split()
                rows[block[1:]][deck][seed] = {'wt': int(wt), 'digest': digest, 'units': int(units[seed])}
        cfd = set()
        for line in (run / 'batch.err').read_text().splitlines():
            m = FD.match(line)
            if m:
                cfd.add((m.group(2).split('__', 2)[2].rsplit('_alpha_bloom_c', 1)[0], int(m.group(1))))
        for b in ('1550000', '1551000'):
            lo, hi = int(b), int(b) + 1000
            assert len(rows[b]) == 69 and all(len(v) == 1000 for v in rows[b].values()), b
            refs[b] = (rows[b], {(d, s) for d, s in cfd if lo <= s < hi}, refs[b][2])
    return refs


def main():
    dest = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE / 'psplit_p100_pooled'
    meta = json.loads((RUN / 'meta.json').read_text())
    assert meta.get('engine_exit') == 0, meta.get('status')
    batch = (RUN / 'batch.out').read_text()
    assert '=== BATCH done (55200 jobs, 552000 games) ===' in batch
    cost = defaultdict(lambda: defaultdict(int))   # (block, arm) -> cpu / units
    for line in batch.splitlines():
        m = ROW.fullmatch(line)
        if m:
            block, arm, _ = m.group(1).split('__', 2)
            cost[(block[1:], arm)]['cpu'] += int(m.group(4))
            cost[(block[1:], arm)]['units'] += int(m.group(3))
    games = {'trial': defaultdict(lambda: defaultdict(dict)), 'old': defaultdict(lambda: defaultdict(dict))}
    for wins in sorted((RUN / 'wins').glob('k*__*.wins')):
        name = wins.name[:-5]
        block, arm, rest = name.split('__', 2)
        deck = rest.rsplit('_alpha_bloom_c', 1)[0]
        units = dict(l.split() for l in (RUN / 'wins' / (name + '.units')).read_text().splitlines())
        for line in wins.read_text().splitlines():
            seed, wt, digest = line.split()
            games[arm][block[1:]][deck][seed] = {'wt': int(wt), 'digest': digest, 'units': int(units[seed])}
    fd = set()
    for line in (RUN / 'batch.err').read_text().splitlines():
        m = FD.match(line)
        if m:
            seed, name = m.groups()
            block, arm, rest = name.split('__', 2)
            if arm == 'trial':
                fd.add((block[1:], rest.rsplit('_alpha_bloom_c', 1)[0], int(seed)))
    refs = references()
    # Drift check: this batch's original arm of 1542000 against the archive.
    arc_old = refs['1542000'][0]
    new_old = games['old']['1542000']
    drift = [(d, s, arc_old[d][s]['wt'], new_old[d][s]['wt']) for d in new_old for s in new_old[d]
             if arc_old[d][s]['digest'] != new_old[d][s]['digest']]
    identity = json.loads((HERE / 'identity_pct0/result.json').read_text())['differences']
    identity_vs_batch_old = [(r['deck'], r['seed'], r['new_digest'] == new_old[r['deck']][str(r['seed'])]['digest'])
                             for r in identity]
    net, net_rs = defaultdict(dict), defaultdict(dict)
    later, earlier, fd_only, units = [], [], [], {}
    for b in BLOCKS:
        old, old_fd, rs = refs[b]
        new = games['trial'][b]
        assert set(new) == set(old) and len(new) == 69, b
        fd_only += [(c, d, s) for c, d, s in fd if c == b and (d, s) not in old_fd]
        u_old = u_new = 0
        for deck in sorted(new):
            assert set(new[deck]) == set(old[deck]) and len(new[deck]) == 1000, (b, deck)
            tot = tot_rs = 0
            for seed in sorted(new[deck]):
                o, n = old[deck][seed], new[deck][seed]
                shift = score(n['wt']) - score(o['wt'])
                tot += shift
                if rs is not None:
                    tot_rs += score(rs[deck][seed]['wt']) - score(o['wt'])
                u_old += o['units']; u_new += n['units']
                if shift > 0:
                    later.append((b, deck, int(seed), o['wt'], n['wt']))
                elif shift < 0:
                    earlier.append((b, deck, int(seed), o['wt'], n['wt']))
            net[deck][b] = tot
            if rs is not None:
                net_rs[deck][b] = tot_rs
        units[b] = {'old': u_old, 'S': u_new, 'pct': round(100.0 * (u_new - u_old) / u_old, 3)}
    # The 34 fresh A-earlier gains of 1542000 (archived A arm earlier than the original).
    fresh = json.loads((ROOT / 'bp-wave-balanced-positive-fresh1542000-complete/result.json').read_text())
    gains = [(r['deck'], r['seed'], r['old_wt'], r['trial_wt']) for r in fresh['changes'] if r['delta'] < 0]
    assert len(gains) == 34
    kept = [(d, s, o, a, games['trial']['1542000'][d][str(s)]['wt']) for d, s, o, a in gains]
    lost = [k for k in kept if score(k[4]) >= score(k[2])]
    pooled = {d: sum(v.values()) for d, v in net.items()}
    six = [b for b in BLOCKS if b != '1542000']
    s6 = {d: sum(net[d][b] for b in six) for d in net}
    rs6 = {d: sum(net_rs[d][b] for b in six) for d in net_rs}
    cls = Counter('better' if v < 0 else 'worse' if v > 0 else 'tie' for v in pooled.values())
    c42 = {arm: dict(cost[('1542000', arm)]) for arm in ('old', 'trial')}
    cpu_pct = 100.0 * (c42['trial']['cpu'] - c42['old']['cpu']) / c42['old']['cpu']
    units_pct = 100.0 * (c42['trial']['units'] - c42['old']['units']) / c42['old']['units']
    vs_prev = {}
    if PREV:
        prev = load(PREV)['trial']
        for deck in net:
            vs_prev[deck] = sum(score(games['trial'][b][deck][s]['wt']) - score(prev[b][deck][s]['wt'])
                                for b in BLOCKS for s in games['trial'][b][deck])
    lines = [f'# Pooled screen {LABEL} vs original (v2 checker: archived 1542000 original'
             + (', clean 1550000/1551000 originals' if CLEAN else ', CONTAMINATED 1550000/1551000 originals') + ')', '',
             '| Deck | ' + ' | '.join(BLOCKS) + ' | Pooled S−O | S−O (6 blocks) | RS−O (6 blocks) | S−RS |',
             '|---|' + '---:|' * (len(BLOCKS) + 4)]
    for deck in sorted(net):
        if any(net[deck].values()) or rs6.get(deck):
            lines.append(f'| {deck} | ' + ' | '.join(f'{net[deck][b]:+d}' for b in BLOCKS)
                         + f' | {pooled[deck]:+d} | {s6[deck]:+d} | {rs6[deck]:+d} | {s6[deck] - rs6[deck]:+d} |')
    if PREV:
        lines += ['', f'{LABEL} vs PREV (pooled over 7 blocks, per deck, nonzero): '
                  + str({d: v for d, v in sorted(vs_prev.items()) if v}) + f'; total {sum(vs_prev.values()):+d}']
    lines += ['', f'Pooled classification: {dict(cls)}; pooled worse: { {d: v for d, v in pooled.items() if v > 0} or "none"}',
              f'S worse than RS by deck (6 blocks): { {d: s6[d] - rs6[d] for d in s6 if s6[d] > rs6[d]} or "none"}',
              f'Totals over 6 blocks: S−O {sum(s6.values()):+d}, RS−O {sum(rs6.values()):+d}',
              f'Earlier games: {len(earlier)}; later games: {len(later)}',
              'Later: ' + ', '.join(f'{d} {s} T{o}->T{n}' for b, d, s, o, n in later),
              f'A-only fd: {sorted(fd_only) or "none"}',
              f'34 gains of 1542000: kept {34 - len(lost)}, lost {len(lost)}: '
              + ', '.join(f'{d} {s} old T{o} A T{a} S T{n}' for d, s, o, a, n in lost),
              f'Same-batch 1542000: CPU {c42["old"]["cpu"]} -> {c42["trial"]["cpu"]} ({cpu_pct:+.2f}%), '
              f'units {c42["old"]["units"]} -> {c42["trial"]["units"]} ({units_pct:+.2f}%)',
              f'Units vs original by block: {units}',
              f'Original-arm drift (this batch vs archive, 1542000): {len(drift)} digests differ: {drift[:20]}',
              f'Identity-arm differences reproduced by this batch\'s original arm (True = drift, not leak): '
              f'{identity_vs_batch_old}']
    dest.mkdir(parents=True, exist_ok=True)
    (dest / 'table.md').write_text('\n'.join(lines) + '\n')
    result = {'pooled': pooled, 'per_block': net, 'rs_per_block': net_rs, 's6': s6, 'rs6': rs6, 'later': later,
              'earlier': earlier, 'fd_only_trial': sorted(fd_only), 'gains34_lost': lost, 'units': units,
              'cost_1542000': c42, 'drift_1542000': drift, 'identity_vs_batch_old': identity_vs_batch_old,
              'classification': dict(cls), 'meta': meta, 'vs_prev': vs_prev, 'clean_orig': CLEAN, 'prev': PREV}
    (dest / 'result.json').write_text(json.dumps(result, indent=1, default=list) + '\n')
    with gzip.open(dest / 'all-games.json.gz', 'wt') as stream:
        json.dump(games, stream, sort_keys=True)
    print('\n'.join(lines))


if __name__ == '__main__':
    main()
