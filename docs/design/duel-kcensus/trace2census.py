#!/usr/bin/env python3
"""Rebuild [nck-census]-shaped lines from an older MTG_NCK_TRACE batch.err (no census flag in that binary).

usage: trace2census.py <batch.err> <maxt> > census.err

The trace prints, per scored decision, "[nc-k]   cand c {key} wt: v v ..." for c = 0..n-1 right before the "[nc-k] seed=..."
summary, on the deciding thread. Other threads' lines interleave, so a block is accepted only if the n cand lines that
precede the summary (other line kinds skipped) carry exactly the indices 0..n-1 in order. Not printed by the trace, so
APPROXIMATED: in= (no absent sample, and the candidate is a sample's own proposal [index < proposed] or wins somewhere:
an all-no-win candidate that no sample proposed has no playable line and is dropped); tie keys (all 0; when the summary
says landtie=1 the actual pick gets -1, so the recomputed Pick reproduces it). Output lines are tagged src=trace.
"""
import re, sys
err, maxt = sys.argv[1], int(sys.argv[2])
cand_re = re.compile(r'^\[nc-k\]   cand (\d+) \{(.*)\} wt:(.*)$')
sum_re = re.compile(r'^\[nc-k\] seed=(\d+) T(\d+) pre=(\d) K=(\d+) agree0=(\d+) proposed=(\d+) cands=(\d+) .*pick=(\d+) '
                    r'changed=(\d) .*landtie=(\d) lone=(\d)')
recent = []   # recent cand lines (idx, key, vals)
ok = bad = 0
for line in open(err, errors='replace'):
    line = line.rstrip('\n')
    m = cand_re.match(line)
    if m:
        recent.append((int(m.group(1)), m.group(2), m.group(3).split()))
        if len(recent) > 400: recent = recent[-200:]
        continue
    m = sum_re.match(line)
    if not m: continue
    seed, T, pre, K, agree0, prop, n, pick, changed, landtie, lone = (int(x) for x in m.groups())
    if not (prop > 1 or lone): continue
    blk = recent[-n:] if len(recent) >= n else []
    if [b[0] for b in blk] != list(range(n)) or any(len(b[2]) != K for b in blk):
        bad += 1; continue
    recent = recent[:-n]
    ok += 1
    parts = []
    for idx, key, vs in blk:
        vals = [-1 if v == '-1' else maxt + 1 if v == 'nw' else int(v) for v in vs]
        inn = all(v >= 0 for v in vals) and (idx < prop or any(v <= maxt for v in vals))
        tie = -1 if (landtie and idx == pick) else 0
        parts.append(f"c{idx} in={1 if inn else 0} tie={tie} wt=" + ','.join('x' if v < 0 else 'nw' if v > maxt else str(v)
                                                                            for v in vals) + f" {{{key}}}")
    print(f"[nck-census] seed={seed} T{T} pre={pre} K={K} maxt={maxt} pick={pick} landtie={landtie} own=-1 | " + ' | '.join(parts))
    print(line)
print(f'trace2census: blocks accepted {ok}, rejected (interleaved/incomplete) {bad}', file=sys.stderr)
