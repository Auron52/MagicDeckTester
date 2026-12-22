#!/usr/bin/env python3
"""DIVERGENCE-POINT EVALUATION (DPE) of a paired duel A/B (docs/design/duel-dpe.md; src/duel/DuelDpe.h). Measurement only.

A paired duel A/B plays the same deal under two lever arms X (control) and Y (treatment). Whole-game pairs are noisy:
once one decision differs, every later draw and decision differs too. DPE finds, per pair, the FIRST half-turn whose end
differs, replays each arm's game to the start of that half-turn, re-draws there what the deciding side cannot know (its
unknown library order, the other side's unknown hand and library) with one seed per continuation shared by both arms,
lets each arm play that half-turn, and plays both on ONE continuation config (default: X's levers) to the end.
M continuations per divergence give that decision's value; the mean over pairs (with a CI over pairs) is the effect.

Stages (each writes a pooled `mtg --batch` manifest; `run` executes one under both box locks):
  locate  <ab_manifest.json> <dir> --arms X,Y [--only REGEX] [--seat-swap] [--max-pairs N]
          -> <dir>/locate/manifest.json : both arms of every pair with duel "dpe": {"trace": true}
  plan    <dir> --m M [--decider a|b] [--noop] [--noncrn] [--cont-arm x|y] [--only REGEX]
          -> <dir>/divergences.json, <dir>/<stage>/manifest.json (stage = cont, or noop / noncrn)
  run     <dir> <stage> --bin <mtg> --tree <checkout> [--threads N]   (holds BOTH box locks; writes <stage>/batch.DONE)
  report  <dir> [--stage cont] [--worst K]  -> <dir>/report.md (and prints it)
  recovery <dir> --pairs REST[,REST..] --m M [--dec-depth 8] [--dec-budget-ms 0] [--worse x|y]
          -> <dir>/recovery/manifest.json : the worse arm from the same snapshots with its decider at d8 b0 for the
             divergent half-turn (the adoption bar's recovery check), continuing on the continuation's levers.

The decider (the side whose hidden information is NOT re-drawn) defaults to the side whose levers differ between the
arms (flags vs b_flags, a_* vs b_* duel keys); seat-swapped pairs swap it.
"""
import argparse, copy, json, math, os, random, re, subprocess, sys
from collections import defaultdict

ROOT = '/workspaces/MagicDeckTester'
LOCKS = [f'{ROOT}/build/scratch/claude_box.lock', f'{ROOT}/build/scratch/control-mode/BOX.lock']
# The duel diagnostics that must not leak in from the caller's environment (the cast-order A/B's list).
UNSET = ('MTG_DUEL_CENSUS MTG_DUEL_NC_K MTG_DUEL_NC MTG_DUEL_AGREE MTG_DUEL_VIEWER_PROC MTG_DUEL_VIEWER_CPU '
         'MTG_DUEL_DELUGE_RANKS MTG_DUEL_DELUGE_LTP MTG_DUEL_DELUGE_FETCH MTG_DUEL_DELUGE_CYCLE MTG_NC_REDRAW_SEEN '
         'MTG_DUEL_STOMPY_ST3 MTG_DUEL_STOMPY_ST3_TRACE MTG_DUEL_TERA_PRUNE MTG_DUEL_TERA_TRACE MTG_DUEL_ALT_SETS '
         'MTG_DUEL_ALT_LAZY MTG_DUEL_ROUND_SEARCH MTG_DUEL_FD_ALL MTG_DUEL_FC_REMOVAL MTG_TURN_CENSUS MTG_DUEL_SET_TRACE '
         'MTG_DUEL_SET_LAZY_VERIFY MTG_DUEL_WAVE_MODEL MTG_DUEL_HEX_TAX_ORDER MTG_DUEL_WAVE_LOOP_HOLD '
         'MTG_DUEL_WAVE_LOOP_REFUND MTG_DUEL_LIVE_XAI MTG_DUEL_OWN_END_SWEEP_TIES MTG_DUEL_REAL_HIDDEN '
         'MTG_DUEL_SWEEP_KEYS_DIAG MTG_DUEL_THREAD_POOL MTG_DUEL_WINDOW_DIAG MTG_DUEL_WINDOW_PROBE '
         'MTG_DUEL_WIRE_LOOPBACK MTG_NCK_VALUE_TIE MTG_NCK_LAND_TIE MTG_NCK_LONE_PROPOSAL MTG_EE_DRAFT_PLAYOUT_GENERIC '
         'MTG_EE_DRAFT_PG_RANGED_LAST MTG_DUEL_STOP_AFTER_ROUND').split()

# ---- seat swap -------------------------------------------------------------------------------------------------------
# Top-level keys that describe side A, and the duel key that holds the same thing for side B.
A_TO_B = {'deck': 'deck', 'profile': 'profile', 'seed': 'seed', 'game_index': 'game_index', 'flags': 'b_flags',
          'depth': 'depth', 'budget_ms': 'budget_ms', 'exh_profile': 'exh_profile'}
SHARED_TOP = {'name', 'games', 'max_turns', 'weight', 'same_seed_inflight', 'duel', 'starting_life', 'abandon_units'}


def swap_seats(job):
    """The same deal with the decks' seats exchanged: A's deck / profile / seed / game index / levers become B's."""
    unknown = set(job) - SHARED_TOP - set(A_TO_B)
    if unknown:
        raise SystemExit(f'seat swap: job {job["name"]} has side-A keys this tool does not map: {sorted(unknown)}')
    d = job['duel']
    s = {k: job[k] for k in job if k in SHARED_TOP and k != 'duel'}
    nd = {}
    for k, v in d.items():
        if k in A_TO_B.values() or k in ('dpe',):
            continue
        if k.startswith('a_'):
            nd['b_' + k[2:]] = v
        elif k.startswith('b_') and k != 'b_flags':
            nd['a_' + k[2:]] = v
        else:
            nd[k] = v   # symmetric keys (race, respond, nc, log, ...)
    for top, dk in A_TO_B.items():
        if dk in d:
            s[top] = d[dk]
        if top in job:
            nd[dk] = job[top]
    if 'game_index' in d and d.get('game_index', -1) >= 0 and 'game_index' not in job:
        raise SystemExit(f'seat swap: job {job["name"]}: side B has its own game index but side A does not')
    s['duel'] = nd
    s['name'] = job['name'] + '__sw'
    return s


def lever_side(x, y):
    """Which side's levers differ between the two arm jobs: 'a', 'b', or 'both'/'none'."""
    a = x.get('flags') != y.get('flags')
    b = x['duel'].get('b_flags') != y['duel'].get('b_flags')
    for k in set(x['duel']) | set(y['duel']):
        if k == 'dpe' or x['duel'].get(k) == y['duel'].get(k):
            continue
        if k.startswith('a_'):
            a = True
        elif k.startswith('b_'):
            b = True
        else:
            a = b = True
    for k in set(x) | set(y):
        if k in ('name', 'duel', 'flags', 'weight') or x.get(k) == y.get(k):
            continue
        a = True
    return 'both' if a and b else 'a' if a else 'b' if b else 'none'


# ---- manifests -------------------------------------------------------------------------------------------------------
def load(p):
    with open(p) as f:
        return json.load(f)


def dump(obj, p):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'w') as f:
        json.dump(obj, f, indent=1)


def strip(job):
    j = copy.deepcopy(job)
    j['duel'].pop('dpe', None)
    j['games'] = 1
    return j


def cmd_locate(a):
    man = load(a.ab_manifest)
    X, Y = a.arms.split(',')
    jobs = {j['name']: j for j in man['jobs']}
    rests = sorted({n[len(X) + 2:] for n in jobs if n.startswith(X + '__')} &
                   {n[len(Y) + 2:] for n in jobs if n.startswith(Y + '__')})
    if a.only:
        rests = [r for r in rests if re.search(a.only, r)]
    if a.max_pairs:
        rests = rests[:a.max_pairs]
    pairs, out = [], []
    for r in rests:
        jx, jy = strip(jobs[f'{X}__{r}']), strip(jobs[f'{Y}__{r}'])
        if jx.get('games', 1) != 1:
            raise SystemExit('locate: one game per job expected')
        variants = [(r, jx, jy)]
        if a.seat_swap:
            variants.append((r + '__sw', swap_seats(jx), swap_seats(jy)))
        for rr, vx, vy in variants:
            side = lever_side(vx, vy)
            for arm, v in (('x', vx), ('y', vy)):
                v = copy.deepcopy(v)
                v['name'] = f'{X if arm == "x" else Y}__{rr}'
                v['duel']['dpe'] = {'trace': True}
                out.append(v)
            pairs.append({'rest': rr, 'x': f'{X}__{rr}', 'y': f'{Y}__{rr}', 'lever_side': side})
    dump({'jobs': out}, f'{a.dir}/locate/manifest.json')
    dump({'arms': [X, Y], 'source': os.path.abspath(a.ab_manifest), 'pairs': pairs}, f'{a.dir}/pairs.json')
    print(f'{a.dir}/locate/manifest.json: {len(out)} jobs, {len(pairs)} pairs')


def parse_err(path):
    """[dpe-ht], [duel] and [dpe] lines of a batch's stderr."""
    ht, duel, dpe = defaultdict(list), {}, []
    if not os.path.exists(path):
        return ht, duel, dpe
    kv = re.compile(r'(\w+)=(\S+)')
    with open(path, errors='replace') as f:
        for line in f:
            if line.startswith('[dpe-ht] '):
                d = dict(kv.findall(line))
                ht[d['job']].append(d)
            elif line.startswith('[duel] '):
                d = dict(kv.findall(line))
                duel[d['job']] = d
            elif line.startswith('[dpe] '):
                dpe.append(dict(kv.findall(line)))
    return ht, duel, dpe


def divergence(sx, sy):
    """(index of the divergent half-turn, its [dpe-ht] line) or ('same', None) / ('setup', None)."""
    n = min(len(sx), len(sy))
    for i in range(max(len(sx), len(sy))):
        if i >= n or sx[i]['ht'] != sy[i]['ht'] or sx[i]['pos'] != sy[i]['pos']:
            if i == 0:
                return 'setup', None
            return i - 1, sx[i - 1]
    return 'same', None


def won(winner, side):
    return 1 if winner == side.upper() else 0


def cmd_plan(a):
    P = load(f'{a.dir}/pairs.json')
    ht, duel, _ = parse_err(f'{a.dir}/locate/batch.err')
    lj = {j['name']: j for j in load(f'{a.dir}/locate/manifest.json')['jobs']}
    divs, out = [], []
    for p in P['pairs']:
        if a.only and not re.search(a.only, p['rest']):
            continue
        if p['x'] not in ht or p['y'] not in ht or p['x'] not in duel or p['y'] not in duel:
            divs.append({**p, 'status': 'missing'})
            continue
        h, line = divergence(ht[p['x']], ht[p['y']])
        dec = a.decider or ('a' if p['lever_side'] in ('a', 'both', 'none') else 'b')
        rec = {**p, 'decider': dec, 'x_winner': duel[p['x']]['winner'], 'y_winner': duel[p['y']]['winner'],
               'x_cpu_ms': int(duel[p['x']]['a_cpu_ms']) + int(duel[p['x']]['b_cpu_ms']),
               'y_cpu_ms': int(duel[p['y']]['a_cpu_ms']) + int(duel[p['y']]['b_cpu_ms'])}
        if not isinstance(h, int):
            divs.append({**rec, 'status': h})
            continue
        a_play = duel[p['x']]['a_play'] == '1'
        dec_on_play = a_play if dec == 'a' else not a_play
        mover = line['mover'].lower()
        keep = 0 if mover != dec or (line['round'] == '1' and dec_on_play) else 1
        rec.update(status='div', half=h, round=int(line['round']), mover=line['mover'], keep_top=keep)
        divs.append(rec)
        jx, jy = strip(lj[p['x']]), strip(lj[p['y']])
        cont = strip(lj[p['y'] if a.cont_arm == 'y' else p['x']])
        for m in range(1, a.m + 1):
            j = copy.deepcopy(jx)
            j['name'] = f'DPE__{p["rest"]}__m{m:02d}'
            dpe = {'half': h, 'redraw': m, 'decider': dec, 'keep_top': keep}
            if a.noop:
                dpe['arm'] = copy.deepcopy(jx)          # X against X: exactly zero by construction
            else:
                dpe['arm'] = jy
            if a.noncrn:
                dpe['arm_redraw'] = 1000 + m            # X against X on ANOTHER re-draw: the noise floor
            if a.cont_arm == 'y':
                dpe['cont'] = cont
            j['duel']['dpe'] = dpe
            out.append(j)
    stage = 'noncrn' if a.noncrn else 'noop' if a.noop else 'cont'
    dump(divs, f'{a.dir}/divergences.json')
    dump({'jobs': out}, f'{a.dir}/{stage}/manifest.json')
    c = defaultdict(int)
    for d in divs:
        c[d['status']] += 1
    print(f'{a.dir}/{stage}/manifest.json: {len(out)} jobs; pairs {dict(c)}')


def cmd_recovery(a):
    divs = {d['rest']: d for d in load(f'{a.dir}/divergences.json') if d.get('status') == 'div'}
    lj = {j['name']: j for j in load(f'{a.dir}/locate/manifest.json')['jobs']}
    out = []
    for r in a.pairs.split(','):
        d = divs[r]
        worse = strip(lj[d['y'] if a.worse == 'y' else d['x']])
        other = strip(lj[d['x'] if a.worse == 'y' else d['y']])
        for m in range(1, a.m + 1):
            j = copy.deepcopy(worse)
            j['name'] = f'REC__{r}__m{m:02d}'
            j['duel']['dpe'] = {'half': d['half'], 'redraw': m, 'decider': d['decider'], 'keep_top': d['keep_top'],
                                'dec_depth': a.dec_depth, 'dec_budget_ms': a.dec_budget_ms, 'cont': other,
                                'shortcut': False}
            out.append(j)
    dump({'jobs': out}, f'{a.dir}/recovery/manifest.json')
    print(f'{a.dir}/recovery/manifest.json: {len(out)} jobs')


def cmd_run(a):
    st = f'{a.dir}/{a.stage}'
    nt = a.threads or os.cpu_count()
    unset = ' '.join(f'-u {v}' for v in UNSET)
    inner = (f'env {unset} env -C {a.tree} MTG_PGO=0 MTG_RSS_CAP_GB={a.rss_cap_gb} {a.bin} --batch {st}/manifest.json '
             f'--threads {nt} --cards-json {a.tree}/src/cards/data/cards.json --game-log-dir {st}/logs --resume '
             f'>> {st}/batch.out 2>> {st}/batch.err; echo rc=$? > {st}/batch.DONE')
    os.makedirs(f'{st}/logs', exist_ok=True)
    cmd = inner if a.no_lock else f'flock {LOCKS[0]} flock {LOCKS[1]} bash -c "{inner}"'
    print(cmd, flush=True)
    sys.exit(subprocess.call(cmd, shell=True))


# ---- report ----------------------------------------------------------------------------------------------------------
def mean_ci(v):
    n = len(v)
    if n == 0:
        return 0.0, 0.0, 0.0
    m = sum(v) / n
    if n < 2:
        return m, float('nan'), float('nan')
    sd = math.sqrt(sum((x - m) ** 2 for x in v) / (n - 1))
    return m, m - 1.96 * sd / math.sqrt(n), m + 1.96 * sd / math.sqrt(n)


def cmd_report(a):
    divs = load(f'{a.dir}/divergences.json')
    _, _, rows = parse_err(f'{a.dir}/{a.stage}/batch.err')
    _, duel_l, _ = parse_err(f'{a.dir}/locate/batch.err')
    by = defaultdict(list)
    bad = []
    for r in rows:
        rest = re.sub(r'^DPE__|__m\d+$', '', r['job'])
        by[rest].append(r)
        if r.get('reached', '1/1') != '1/1' or r['pre'].split('/')[0] != r['pre'].split('/')[1]:
            bad.append(r)
    lines = [f'# DPE report: {a.dir} (stage {a.stage})', '']
    # Whole-game A/B on the same deals (the locate run).
    wg, wg_cpu, n_pairs = [], 0, 0
    for d in divs:
        if d.get('status') == 'missing':
            continue
        n_pairs += 1
        dec = d['decider'].upper()
        wg.append(won(d['y_winner'], dec) - won(d['x_winner'], dec))
        wg_cpu += d['x_cpu_ms'] + d['y_cpu_ms']
    m_wg, lo_wg, hi_wg = mean_ci(wg)
    flips = sum(1 for v in wg if v != 0)
    lines += ['## Whole-game paired A/B (the locate run, same binary, same deals)', '',
              f'- pairs {n_pairs}; flips {flips} (+{sum(1 for v in wg if v > 0)} / -{sum(1 for v in wg if v < 0)}); '
              f'effect {100 * m_wg:+.2f} pp, 95% CI [{100 * lo_wg:+.2f}, {100 * hi_wg:+.2f}]',
              f'- CPU {wg_cpu / 3.6e6:.1f} core-h ({wg_cpu / 1000 / max(1, 2 * n_pairs):.0f} s per game)', '']
    st = defaultdict(int)
    for d in divs:
        st[d.get('status')] += 1
    lines += [f'- pair status: {dict(st)} (setup = the arms differ before the first half-turn: not evaluated)', '']
    # DPE.
    per, cpu, detail, same_n, tot_n = [], 0, [], 0, 0
    dmap = {d['rest']: d for d in divs}
    for rest, rs in sorted(by.items()):
        d = dmap.get(rest)
        if d is None:
            continue
        dec = d['decider'].upper()
        diffs = [won(r['y'], dec) - won(r['x'], dec) for r in rs]
        same_n += sum(int(r['same']) for r in rs)
        tot_n += len(rs)
        c = sum(int(r['x_cpu_ms']) + int(r['y_cpu_ms']) for r in rs)
        cpu += c
        xw = sum(won(r['x'], dec) for r in rs) / len(rs)
        yw = sum(won(r['y'], dec) for r in rs) / len(rs)
        per.append(sum(diffs) / len(diffs))
        detail.append((sum(diffs) / len(diffs), rest, d, len(rs), xw, yw, c))
    m, lo, hi = mean_ci(per)
    frac = len(per) / max(1, n_pairs)
    lines += ['## DPE', '',
              f'- divergent pairs evaluated {len(per)} of {n_pairs}; continuations {tot_n} '
              f'({tot_n / max(1, len(per)):.1f} per pair); arm reached the same position after the half-turn in '
              f'{same_n} ({100 * same_n / max(1, tot_n):.0f}%: rest of the game shared)',
              f'- per DIVERGENT decision: {100 * m:+.2f} pp, 95% CI [{100 * lo:+.2f}, {100 * hi:+.2f}] (over pairs)',
              f'- per GAME (x {frac:.3f} divergent): {100 * m * frac:+.2f} pp, CI [{100 * lo * frac:+.2f}, '
              f'{100 * hi * frac:+.2f}]',
              f'- CPU {cpu / 3.6e6:.1f} core-h (prefix replays included)', '']
    if per and len(wg) > 1 and len(per) > 1:
        var_wg = ((hi_wg - lo_wg) / 3.92) ** 2
        var_dpe = ((hi - lo) * frac / 3.92) ** 2
        lines += [f'- per-game CI half-width: whole-game {100 * (hi_wg - lo_wg) / 2:.2f} pp, DPE '
                  f'{100 * (hi - lo) * frac / 2:.2f} pp; variance x CPU (lower = more efficient): whole-game '
                  f'{var_wg * wg_cpu / 3.6e6:.4g}, DPE {var_dpe * (cpu + wg_cpu) / 3.6e6:.4g} (DPE includes the locate run)', '']
    if bad:
        lines += [f'- WARNING: {len(bad)} continuation(s) did not reproduce the snapshot (pre digests differ or not '
                  f'reached): {[r["job"] for r in bad[:8]]}', '']
    detail.sort(key=lambda t: (t[0], t[1]))
    lines += [f'## Decisions, worst first (value = treatment win rate - control win rate from the snapshot, for the '
              f'decider\'s deck)', '',
              '| pair | value | ctl / trt win | M | half (round, mover) | whole game ctl/trt | CPU core-h | repro |',
              '|---|---|---|---|---|---|---|---|']
    for v, rest, d, n, xw, yw, c in detail[:a.worst] if a.worst else detail:
        lines.append(f'| {rest} | {100 * v:+.0f} pp | {100 * xw:.0f}% / {100 * yw:.0f}% | {n} | {d["half"]} '
                     f'(r{d["round"]}, {d["mover"]}) | {d["x_winner"]}/{d["y_winner"]} | {c / 3.6e6:.2f} | '
                     f'`DPE__{rest}__m01` in {a.stage}/manifest.json |')
    lines += ['', 'Repro: take one DPE__<pair>__mNN job from the stage manifest into a one-job manifest and run `mtg '
              '--batch <it> --threads 1 --cards-json src/cards/data/cards.json --game-trace-dir <dir>` from the '
              'checkout; the [dpe] line\'s pre digests must equal the divergences.json run\'s.']
    txt = '\n'.join(lines) + '\n'
    with open(f'{a.dir}/report-{a.stage}.md', 'w') as f:
        f.write(txt)
    print(txt)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest='cmd', required=True)
    p = sp.add_parser('locate'); p.add_argument('ab_manifest'); p.add_argument('dir'); p.add_argument('--arms', required=True)
    p.add_argument('--only'); p.add_argument('--seat-swap', action='store_true'); p.add_argument('--max-pairs', type=int)
    p = sp.add_parser('plan'); p.add_argument('dir'); p.add_argument('--m', type=int, default=16)
    p.add_argument('--decider', choices=['a', 'b']); p.add_argument('--noop', action='store_true')
    p.add_argument('--noncrn', action='store_true'); p.add_argument('--cont-arm', choices=['x', 'y'], default='x')
    p.add_argument('--only')
    p = sp.add_parser('run'); p.add_argument('dir'); p.add_argument('stage'); p.add_argument('--bin', required=True)
    p.add_argument('--tree', required=True); p.add_argument('--threads', type=int); p.add_argument('--rss-cap-gb', type=int, default=20)
    p.add_argument('--no-lock', action='store_true', help='lane / small runs only (the caller holds what it needs)')
    p = sp.add_parser('report'); p.add_argument('dir'); p.add_argument('--stage', default='cont'); p.add_argument('--worst', type=int, default=0)
    p = sp.add_parser('recovery'); p.add_argument('dir'); p.add_argument('--pairs', required=True)
    p.add_argument('--m', type=int, default=4); p.add_argument('--dec-depth', type=int, default=8)
    p.add_argument('--dec-budget-ms', type=int, default=0); p.add_argument('--worse', choices=['x', 'y'], default='y')
    a = ap.parse_args()
    {'locate': cmd_locate, 'plan': cmd_plan, 'run': cmd_run, 'report': cmd_report, 'recovery': cmd_recovery}[a.cmd](a)


if __name__ == '__main__':
    main()
