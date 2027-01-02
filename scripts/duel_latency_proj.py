#!/usr/bin/env python3
"""Projected per-move WALL for human play (viewer) from a duel batch's per-move CPU, under a simple critical-path model.

Pure arithmetic over the CSV that scripts/duel_move_cost.py writes (--csv). Reads, never runs. docs/design/duel-spd-latency.md
section 5 explains the model and its calibration; every constant below is named there.

usage: python3 scripts/duel_latency_proj.py <moves.csv> [--threads 8,24] [--arm S11,S10r,ctl] [--cf-scale 1.0]

A turn row carries its CPU split (worlds = stage 1 own search, stage2, fc_main = main forecasts, cf = counterfactual games).
Model of one AI turn on N threads (the viewer's lanes L = min(N, K) + the CF prefetch pool + the main-forecast prefetch):

  phase 1 (stage 1, overlapped)  = max( (worlds + CF_SERIAL*cf) * IMB / L ,      the slowest world's chain
                                        (1-CF_SERIAL)*cf*CF_INFL / (POOL_EFF*N),  the CF prefetch pool's throughput
                                        fc_main / min(N, K) )                      the main-forecast prefetch
  stage 2                        = s2 * ( CELLS/(PAR_EFF*L) + COMP_SEARCH + COMP_SCORE/(PAR_EFF*L) + POST )
                                   with s2 = stage2 * (1 - WLC_HIT) under R1 (the world line cache), and
                                   COMP_SEARCH/(PAR_EFF*L) instead of COMP_SEARCH under MTG_NCK_PAR_COMPLETENESS (a USER call)
  response half-turn             = cpu (today: the window's K samples run one after another) or
                                   cpu * W_IMB / min(N, FOV_K) under P2 (the per-sample window parallelism)
N = 1 is the batch (sequential): wall = CPU.
"""
import argparse
import csv
import statistics

# --- model constants (duel-spd-latency.md section 5.1) ---
IMB = 2.0          # slowest world / mean world on the lanes (measured 2.9 on a fully loaded box, EE T2; 2.0 assumed quiet)
CF_SERIAL = 0.15   # share of CF game CPU still read on the searching threads with the prefetch on (duel-cfcost: 669 -> 102 s)
CF_INFL = 1.27     # CPU inflation of the prefetch (twins + unread games; duel-cfcost +27%)
POOL_EFF = 0.7     # usable share of N threads for the CF pool while the lanes search
PAR_EFF = 0.5      # parallel efficiency of stage-2 cells / completeness scoring on the lanes (EE T1/T2 measured 0.4-0.7)
CELLS, COMP_SEARCH, COMP_SCORE, POST = 0.20, 0.45, 0.25, 0.10   # stage-2 CPU split (EE T1/T2 sequential [nc-k-wall])
FOV_K = 8          # response window samples (fov_k)
W_IMB = 1.5        # slowest sample / mean sample of a window


def pct(v, q):
    if not v:
        return float('nan')
    v = sorted(v)
    i = min(len(v) - 1, max(0, int(round(q * (len(v) - 1)))))
    return v[i]


def turn_wall(r, n, wlc_hit=0.0, par_comp=False, cf_scale=1.0):
    W, S2, F, C = r['worlds'], r['stage2'], r['fc_main'], r['cf'] * cf_scale
    if n <= 1:
        return W + S2 * (1 - wlc_hit) + F + C
    k = max(1, int(r['kmax'] or 8))
    L = min(n, k)
    p1 = max((W + CF_SERIAL * C) * IMB / L, (1 - CF_SERIAL) * C * CF_INFL / (POOL_EFF * n), F / min(n, k))
    s2 = S2 * (1 - wlc_hit)
    comp = COMP_SEARCH / (PAR_EFF * L) if par_comp else COMP_SEARCH
    p2 = s2 * (CELLS / (PAR_EFF * L) + comp + COMP_SCORE / (PAR_EFF * L) + POST)
    return p1 + p2


def resp_wall(r, n, par_window=False):
    c = r['cpu']
    if n <= 1 or not par_window:
        return c
    return c * W_IMB / min(n, FOV_K)


def row(label, v):
    over10 = 100.0 * sum(1 for x in v if x > 10) / max(1, len(v))
    over60 = 100.0 * sum(1 for x in v if x > 60) / max(1, len(v))
    return (f"| {label} | {len(v)} | {pct(v, .5):.1f} | {pct(v, .75):.1f} | {pct(v, .9):.1f} | {pct(v, .95):.1f} | "
            f"{max(v) if v else float('nan'):.0f} | {over10:.0f}% | {over60:.0f}% |")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('csv')
    ap.add_argument('--threads', default='8,24')
    ap.add_argument('--arm', default='S11,S10r,ctl')
    ap.add_argument('--cf-scale', type=float, default=1.0, help='multiply CF CPU (sensitivity for identity levers)')
    ap.add_argument('--wlc-hit', default='0.2,0.4,0.6', help='R1 hit shares of stage-2 CPU to tabulate')
    a = ap.parse_args()
    arms = set(a.arm.split(',')) if a.arm else None
    f = lambda x: float(x) if x not in ('', 'nan', None) else 0.0
    turns, resps = [], []
    for r in csv.DictReader(open(a.csv)):
        if arms and r['arm'] not in arms:
            continue
        d = {k: f(r.get(k)) for k in ('cpu', 'worlds', 'stage2', 'fc_main', 'cf', 'kmax')}
        d['deck'] = r['deck']
        (turns if r['type'] == 'turn' else resps if r['type'] == 'response' else []).append(d)
    hdr = "| config | n | p50 s | p75 | p90 | p95 | max | >10 s | >60 s |\n|---|---|---|---|---|---|---|---|---|"
    print(f"## AI turn (one human wait), cf_scale={a.cf_scale}\n\n{hdr}")
    print(row('batch / 1 thread (CPU)', [turn_wall(t, 1, cf_scale=a.cf_scale) for t in turns]))
    for n in [int(x) for x in a.threads.split(',')]:
        print(row(f'{n} threads, today (lanes+spec+CF/fc prefetch)', [turn_wall(t, n, cf_scale=a.cf_scale) for t in turns]))
        for h in [float(x) for x in a.wlc_hit.split(',')]:
            print(row(f'{n} threads + R1 (stage-2 hit {h:.0%})', [turn_wall(t, n, h, cf_scale=a.cf_scale) for t in turns]))
        print(row(f'{n} threads + R1 40% + par completeness (USER call)',
                  [turn_wall(t, n, 0.4, True, cf_scale=a.cf_scale) for t in turns]))
    print(f"\n## Response half-turn (the AI's windows during the human's turn)\n\n{hdr}")
    print(row('today (samples sequential, any N)', [resp_wall(r, 1) for r in resps]))
    for n in [int(x) for x in a.threads.split(',')]:
        print(row(f'{n} threads + P2 (per-sample window lanes)', [resp_wall(r, n, True) for r in resps]))
    # Which component dominates the 8-thread wall (today)
    n = 8
    dom = {'stage1 chain': 0, 'CF pool': 0, 'fc prefetch': 0, 'stage 2': 0}
    for t in turns:
        k = max(1, int(t['kmax'] or 8)); L = min(n, k); C = t['cf'] * a.cf_scale
        parts = {'stage1 chain': (t['worlds'] + CF_SERIAL * C) * IMB / L,
                 'CF pool': (1 - CF_SERIAL) * C * CF_INFL / (POOL_EFF * n), 'fc prefetch': t['fc_main'] / min(n, k)}
        p1 = max(parts.values())
        p2 = t['stage2'] * (CELLS / (PAR_EFF * L) + COMP_SEARCH + COMP_SCORE / (PAR_EFF * L) + POST)
        key = 'stage 2' if p2 > p1 else max(parts, key=parts.get)
        dom[key] += 1
    print(f"\nDominant phase of the 8-thread AI-turn wall (today): {dom}")


if __name__ == '__main__':
    main()
