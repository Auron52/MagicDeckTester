#!/usr/bin/env python3
"""Per-MOVE CPU (and estimated wall) of duel games, from a duel batch's logs. Pure log parsing: reads, never runs.

USER (2026-12-31): "Ideally the median would be closer to 5 seconds, but we can make do with 10 if needed. I also agree
that we don't want it taking longer than a minute to make its plays."  The cost ledger (logs/duel/cost-ledger.md) is per
GAME; this script is per MOVE.

Usage:
  python3 scripts/duel_move_cost.py <run dir or batch.err> [more ...] [--top N] [--csv FILE] [--min-s S] [--by KEY]

  <run dir> holds batch.err (required) and batch.out (optional: per-game wall/CPU, for the batch wall estimate).
  Several runs are pooled (e.g. set10 + set11).

WHAT A "MOVE" IS HERE (the finest CPU granularity these logs carry, plus one estimate):
  turn      the AI side's whole half-turn: the time from the human passing the turn to the AI handing it back (its
            main-phase decisions, the forecasts of the opponent its searches read, counterfactual forecast games,
            execution-time choosers). Exact: [duel-turn] cpu_ms.
  decision  one NC-K main-phase decision ([nc-k] line; a mid-turn re-solve or main 2 is another one). ESTIMATED: the
            half-turn's own-search CPU (cpu_ms - dev_ms) is split into stage 2 (the decision's [nc-k] + [wp-k]
            extra_units x the side's CPU per unit, [duel-cost] fresh cpu / fresh units) and stage 1 (the rest, split
            equally over the half-turn's decisions); the main forecasts go to the half-turn's first decision, the
            counterfactual games pro rata to each decision's own CPU. Exact per-decision figures need MTG_DUEL_DCOST=1
            ([duel-dcost] lines); when present they are tabulated too (type "dcost").
  response  the responder's CPU during the OTHER side's half-turn ([duel-turn] opp_cpu_ms): its response windows
            (exchange leaves = forecast games), Force of Vigor pitch windows, block decisions. One number per half-turn;
            windows = the searched "[duel-resp] ... window <kind>: ... [options=.. leaves=..]" lines of that half-turn.
  mulligan  [duel-cost] setup_cpu_ms.

CAUSES of a turn move (CPU components, exact except the stage-1 / stage-2 split):
  worlds    stage 1: the K world searches (own search minus the estimated stage 2)
  stage2    the vote's extra work (cells, completeness rounds, re-scores, death rank, the win-prob vote)
  fc_main   the K main forecast games of the opponent ([duel-dev] cpu_ms)
  cf        counterfactual forecast games (dev_ms - fc_main)
  Flags: K>8 (adaptive worlds), rounds (completeness rounds), rescored cells, cands (vote candidates), dec (decisions).
  The lookahead block search and the FIT calibration live INSIDE worlds / stage2 / the forecast games: these logs cannot
  separate them ([duel-cost] la=calls/declarations per side is printed per game; MTG_DUEL_DCOST / MTG_P16_TRACE can).

WALL: in a batch one game runs serially (the K worlds and every forecast game on the side's thread or a scratch thread
joined at once), so a move's wall is its CPU times the box's contention; batch.out's per-game ms/cpu gives that factor
("bwall"). The viewer route runs the worlds on parallel lanes (MTG_DUEL_PAR_WORLDS): its wall is NOT in these logs.
"""
import argparse
import collections
import csv
import math
import os
import re
import statistics
import sys

KV = re.compile(r'(\w+)=(\S+)')
WINDOW = re.compile(r'\bwindow ([\w-]+): .*\[options=(\d+) leaves=(\d+)')


def kv(line):
    return dict(KV.findall(line))


def _idx_pos(p):
    for i, t in enumerate(p):
        if i >= 3 and t.isdigit():
            return i
    return len(p) - 1


def decks_of(job):
    """A / B deck of a job name: <prefix>[__<arm>]__<A>__<B>__<nn>[__<variant>]."""
    p = job.split('__')
    i = _idx_pos(p)
    if i >= 2:
        return p[i - 2], p[i - 1]
    return '?', '?'


def arm_of(job):
    """AB jobs: the arm tag; others: the prefix, plus '/<variant>' for a suffixed job (P__..__01__manacf0)."""
    p = job.split('__')
    if p[0] == 'AB' and len(p) >= 5:
        return p[1]
    i = _idx_pos(p)
    return p[0] + ('/' + '__'.join(p[i + 1:]) if i + 1 < len(p) else '')


def pct(xs, q):
    if not xs:
        return float('nan')
    s = sorted(xs)
    i = (len(s) - 1) * q
    lo, hi = int(math.floor(i)), int(math.ceil(i))
    return s[lo] + (s[hi] - s[lo]) * (i - lo)


class Half:
    __slots__ = ('run', 'job', 'gi', 'round', 'side', 'cpu', 'dev', 'opp', 'fc_main', 'decs', 'wins', 'leaves', 'fov',
                 'extra_turn', 'idx')

    def __init__(self, run, job, d, idx):
        self.run, self.job, self.idx = run, job, idx
        self.gi = int(d.get('gi', -1))
        self.round = int(d['round'])
        self.side = d['side']
        self.cpu = int(d['cpu_ms']) / 1000.0
        self.dev = int(d['dev_ms']) / 1000.0
        self.opp = int(d['opp_cpu_ms']) / 1000.0
        self.fc_main = 0.0
        self.decs = []        # [(kind, dict)] nc-k / wp-k lines of this half-turn (active side)
        self.wins = []        # responder windows: (kind, options, leaves)
        self.leaves = 0
        self.fov = 0
        self.extra_turn = False


def load(path):
    """One run: returns (halves, games, dcost, anomalies)."""
    run_dir = path if os.path.isdir(path) else os.path.dirname(path)
    err = os.path.join(path, 'batch.err') if os.path.isdir(path) else path
    run = os.path.basename(os.path.normpath(run_dir))
    jobs = collections.OrderedDict()   # job -> list[Half] of the latest attempt
    pend_dec = collections.defaultdict(list)   # job -> decisions since the job's last [duel-turn]
    pend_dev = {}                               # (job, side, round) -> fc_main s
    games = {}                                  # job -> dict (from [duel] / [duel-cost] / batch.out)
    dcost = []
    anomalies = collections.Counter()
    idx = 0
    with open(err, errors='replace') as f:
        for line in f:
            if line.startswith('=== start'):
                # a (re)start: the killed attempt's trailing decisions / forecast lines belong to no half-turn
                pend_dec.clear()
                pend_dev.clear()
                continue
            if line.startswith('[duel-turn]'):
                if 'cpu_ms=' not in line:
                    if 'extra turn' in line:
                        d = kv(line)
                        hs = jobs.get(d.get('job'))
                        if hs:
                            hs[-1].extra_turn = True
                    continue
                d = kv(line)
                job = d['job']
                idx += 1
                h = Half(run, job, d, idx)
                hs = jobs.setdefault(job, [])
                if hs and (hs[0].round, hs[0].side) == (h.round, h.side):
                    anomalies['restarted job (earlier attempt dropped)'] += 1
                    hs.clear()
                h.fc_main = pend_dev.pop((job, h.side, h.round), 0.0)
                h.decs = pend_dec.pop(job, [])
                seeds = {x[1].get('seed') for x in h.decs}
                if len(seeds) > 1:
                    anomalies['half-turn with decisions of two seeds'] += 1
                hs.append(h)
            elif line.startswith('[nc-k]') or line.startswith('[wp-k] seed='):
                d = kv(line)
                t = re.search(r' T(\d+) ', line)
                d['T'] = t.group(1) if t else '?'
                if 'job' in d:
                    pend_dec[d['job']].append(('nck' if line.startswith('[nc-k]') else 'wpk', d))
            elif line.startswith('[duel-dev]'):
                d = kv(line)
                if 'job' in d and 'cpu_ms' in d:
                    pend_dev[(d['job'], d.get('by'), int(d.get('round', -1)))] = int(d['cpu_ms']) / 1000.0
            elif line.startswith('[duel-resp]'):
                d = kv(line)
                job = d.get('job')
                hs = jobs.get(job)
                if not hs:
                    continue
                h = hs[-1]   # printed right after the active side's [duel-turn], by the responder
                m = WINDOW.search(line)
                if m and 'exchange' not in m.group(1):
                    h.wins.append((m.group(1), int(m.group(2)), int(m.group(3))))
                    h.leaves += int(m.group(3))
                elif 'force of vigor' in line:
                    h.fov += 1
            elif line.startswith('[duel] job='):
                d = kv(line)
                g = games.setdefault(d['job'], {})
                g.update(winner=d.get('winner'), rounds=int(d.get('round', 0)),
                         a_cpu=int(d.get('a_cpu_ms', 0)) / 1000.0, b_cpu=int(d.get('b_cpu_ms', 0)) / 1000.0)
            elif line.startswith('[duel-cost]'):
                d = kv(line)
                g = games.setdefault(d['job'], {})
                fr = d.get('fresh', '0/0/0').split('/')
                la = d.get('la', '0/0').split('/')
                g['fresh_' + d['side']] = (int(fr[0]), int(fr[1]), int(fr[2]) / 1000.0)
                g['setup_' + d['side']] = int(d.get('setup_cpu_ms', 0)) / 1000.0
                g['la_' + d['side']] = (int(la[0]), int(la[1]))
            elif line.startswith('[duel-dcost]'):
                d = kv(line)
                t = re.search(r' T(\d+) ', line)
                d['T'] = t.group(1) if t else '?'
                dcost.append(d)
    out = os.path.join(run_dir, 'batch.out')
    if os.path.isdir(path) and os.path.exists(out):
        rx = re.compile(r'^(\S+): played=\d+ .* ms=(\d+) .* cpu=(\d+)')
        with open(out, errors='replace') as f:
            for line in f:
                m = rx.match(line)
                if m:
                    g = games.setdefault(m.group(1), {})
                    g['wall'] = int(m.group(2)) / 1000.0
                    g['gcpu'] = int(m.group(3)) / 1000.0
    halves = [h for hs in jobs.values() for h in hs]
    return run, halves, games, dcost, anomalies


def build_moves(runs):
    """Flatten every run into move rows."""
    # CPU per own-search unit, per (run, job, side); fallback: the deck's median over the runs.
    rate = {}
    deck_rates = collections.defaultdict(list)
    for run, halves, games, _, _ in runs:
        for job, g in games.items():
            a, b = decks_of(job)
            for side, deck in (('A', a), ('B', b)):
                fr = g.get('fresh_' + side)
                if fr and fr[1] > 0 and fr[2] > 0:
                    rate[(run, job, side)] = fr[2] / fr[1]
                    deck_rates[deck].append(fr[2] / fr[1])
    deck_rate = {k: statistics.median(v) for k, v in deck_rates.items()}
    moves = []
    for run, halves, games, dcost, _ in runs:
        for h in halves:
            a, b = decks_of(h.job)
            deck, opp = (a, b) if h.side == 'A' else (b, a)
            g = games.get(h.job, {})
            wf = (g['wall'] / g['gcpu']) if g.get('gcpu') else float('nan')
            pairing = '-'.join(sorted((a, b)))
            base = dict(run=run, job=h.job, arm=arm_of(h.job), pairing=pairing, round=h.round, wall_factor=wf,
                        finished='winner' in g)
            own = max(0.0, h.cpu - h.dev)
            cf = max(0.0, h.dev - h.fc_main)
            r = rate.get((run, h.job, h.side), deck_rate.get(deck, 0.0))
            ncks = [d for k, d in h.decs if k == 'nck']
            extra = [int(d.get('extra_units', 0)) for k, d in h.decs]
            s2 = min(own, sum(extra) * r)
            kmax = max([int(d.get('K', 8)) for _, d in h.decs] or [8])
            rounds = sum(int(d.get('rounds', 0)) for d in ncks)
            resc = sum(int(d.get('rescored', 0)) for d in ncks)
            cands = max([int(d.get('cands', 0)) for d in ncks] or [0])
            comp = dict(worlds=own - s2, stage2=s2, fc_main=h.fc_main, cf=cf)
            cause = max(comp, key=comp.get) if h.cpu > 0 else '-'
            moves.append(dict(base, type='turn', deck=deck, opp=opp, side=h.side, cpu=h.cpu, own=own, dev=h.dev,
                              cause=cause, ndec=len(ncks), kmax=kmax, rounds=rounds, rescored=resc, cands=cands,
                              windows=0, leaves=0, **comp))
            # per-decision estimates (stage 1 equal split; stage 2 by extra units; fc_main to the first; cf pro rata).
            # An [nc-k] line and the [wp-k] lines after it (the same decision's win-prob vote) share one row.
            groups = []
            for k, d in h.decs:
                if k == 'nck' or not groups:
                    groups.append([d, 0])
                groups[-1][1] += int(d.get('extra_units', 0))
            if not groups:
                groups = [[{}, 0]]
            s1_each = (own - s2) / len(groups)
            scale = s2 / (sum(extra) * r) if sum(extra) * r > 0 else 0.0
            owns = [s1_each + ex * r * scale for _, ex in groups]
            tot_own = sum(owns) or 1.0
            for i, (d, ex) in enumerate(groups):
                c = dict(worlds=s1_each, stage2=owns[i] - s1_each, fc_main=h.fc_main if i == 0 else 0.0,
                         cf=cf * owns[i] / tot_own if own > 0 else (cf if i == 0 else 0.0))
                cpu = sum(c.values())
                moves.append(dict(base, type='decision', deck=deck, opp=opp, side=h.side, cpu=cpu, own=owns[i],
                                  dev=c['fc_main'] + c['cf'], cause=max(c, key=c.get) if cpu > 0 else '-',
                                  ndec=1, kmax=int(d.get('K', 8)) if d else 8, rounds=int(d.get('rounds', 0)) if d else 0,
                                  rescored=int(d.get('rescored', 0)) if d else 0,
                                  cands=int(d.get('cands', 0)) if d else 0, windows=0, leaves=0, pre=d.get('pre', '?'),
                                  **c))
            # the responder's CPU in this half-turn
            if h.opp > 0 or h.wins:
                moves.append(dict(base, type='response', deck=opp, opp=deck, side='B' if h.side == 'A' else 'A',
                                  cpu=h.opp, own=h.opp, dev=0.0, cause='windows' if h.wins else ('fov' if h.fov else 'other'),
                                  ndec=len(h.wins), kmax=0, rounds=0, rescored=0, cands=0, windows=len(h.wins),
                                  leaves=h.leaves, worlds=0.0, stage2=0.0, fc_main=0.0, cf=0.0))
        for job, g in games.items():
            a, b = decks_of(job)
            for side, deck, opp in (('A', a, b), ('B', b, a)):
                if 'setup_' + side in g:
                    moves.append(dict(run=run, job=job, arm=arm_of(job), pairing='-'.join(sorted((a, b))), round=0,
                                      wall_factor=float('nan'), finished=True, type='mulligan', deck=deck, opp=opp,
                                      side=side, cpu=g['setup_' + side], own=g['setup_' + side], dev=0.0, cause='-',
                                      ndec=0, kmax=0, rounds=0, rescored=0, cands=0, windows=0, leaves=0, worlds=0.0,
                                      stage2=0.0, fc_main=0.0, cf=0.0))
        for d in dcost:
            job = d.get('job', '?')
            a, b = decks_of(job)
            own = int(d.get('own_cpu_ms', 0)) / 1000.0
            fc = int(d.get('fc_cpu_ms', 0)) / 1000.0
            if own + fc <= 0:
                continue
            fcm = int(re.match(r'(\d+)', d.get('fc_main', '0')).group(1)) / 1000.0
            moves.append(dict(run=run, job=job, arm=arm_of(job), pairing='-'.join(sorted((a, b))), round=int(d['T'])
                              if d['T'].isdigit() else 0, wall_factor=float('nan'), finished=True, type='dcost',
                              deck='?', opp='?', side='?', cpu=own + fc, own=own, dev=fc,
                              cause='fc_main' if fcm >= max(own, fc - fcm) else ('cf' if fc - fcm >= own else 'own'),
                              ndec=1, kmax=8, rounds=int(d.get('rounds', 0)), rescored=0, cands=int(d.get('cells', 0)),
                              windows=0, leaves=0, worlds=own, stage2=0.0, fc_main=fcm, cf=fc - fcm,
                              wall=int(d.get('wall_ms', 0)) / 1000.0))
    return moves


def dist_row(name, xs, wf=None):
    n = len(xs)
    if n == 0:
        return None
    over10 = sum(1 for x in xs if x > 10)
    over60 = sum(1 for x in xs if x > 60)
    return [name, n, f'{pct(xs, 0.5):.1f}', f'{pct(xs, 0.75):.1f}', f'{pct(xs, 0.9):.1f}', f'{pct(xs, 0.95):.1f}',
            f'{max(xs):.0f}', f'{100.0 * over10 / n:.0f}%', f'{100.0 * over60 / n:.0f}%', f'{sum(xs) / 3600:.1f}']


def md_table(header, rows):
    out = ['| ' + ' | '.join(header) + ' |', '|' + '---|' * len(header)]
    for r in rows:
        out.append('| ' + ' | '.join(str(x) for x in r) + ' |')
    return '\n'.join(out)


HDR = ['group', 'n', 'p50 s', 'p75', 'p90', 'p95', 'max', '>10 s', '>60 s', 'CPU-h']


def report(moves, args):
    types = ['turn', 'decision', 'response', 'mulligan', 'dcost']
    print('## Per-move CPU distribution (seconds; CPU of one game thread, batch = serial)\n')
    rows = []
    for t in types:
        xs = [m['cpu'] for m in moves if m['type'] == t and m['cpu'] >= args.min_s]
        r = dist_row(t, xs)
        if r:
            rows.append(r)
    print(md_table(HDR, rows))
    wf = [m['cpu'] * m['wall_factor'] for m in moves if m['type'] == 'turn' and not math.isnan(m['wall_factor'])]
    if wf:
        print('\nBatch wall estimate (turn CPU x the game\'s batch.out ms/cpu):')
        print(md_table(HDR, [dist_row('turn (bwall)', wf)]))
        fs = sorted({(m['run'], m['job']): m['wall_factor'] for m in moves
                     if m['type'] == 'turn' and not math.isnan(m['wall_factor'])}.values())
        print(f'\nbatch wall/CPU per game: p10 {pct(fs, .1):.2f}  p50 {pct(fs, .5):.2f}  p90 {pct(fs, .9):.2f} (box contention)')
    for key in args.by:
        for t in ('turn', 'decision', 'response'):
            groups = collections.defaultdict(list)
            for m in moves:
                if m['type'] == t:
                    groups[m[key]].append(m['cpu'])
            rows = [dist_row(k, v) for k, v in sorted(groups.items(), key=lambda kv_: -pct(kv_[1], 0.5))]
            print(f'\n### {t} moves by {key}\n')
            print(md_table([key] + HDR[1:], [r for r in rows if r]))
    # causes of the slow moves
    for t in ('turn', 'decision'):
        for thr in (60, 10):
            sel = [m for m in moves if m['type'] == t and m['cpu'] > thr]
            if not sel:
                continue
            c = collections.Counter(m['cause'] for m in sel)
            tot = sum(m['cpu'] for m in sel)
            comp = {k: sum(m[k] for m in sel) for k in ('worlds', 'stage2', 'fc_main', 'cf')}
            flags = dict(kgt8=sum(1 for m in sel if m['kmax'] > 8), rounds=sum(1 for m in sel if m['rounds'] > 0),
                         rescored=sum(1 for m in sel if m['rescored'] > 0))
            print(f'\n### {t} moves over {thr} s: {len(sel)} ({tot / 3600:.1f} CPU-h)\n')
            print('dominant cause: ' + ', '.join(f'{k} {v}' for k, v in c.most_common()))
            print('CPU share: ' + ', '.join(f'{k} {100 * v / tot:.0f}%' for k, v in comp.items()))
            print(f'flags: K>8 {flags["kgt8"]}, completeness rounds {flags["rounds"]}, re-scored cells {flags["rescored"]}')
    rs = [m for m in moves if m['type'] == 'response' and m['cpu'] > 10]
    if rs:
        print(f'\n### response moves over 10 s: {len(rs)}; with searched windows {sum(1 for m in rs if m["windows"])}, '
              f'leaves per window p50 {pct([m["leaves"] / m["windows"] for m in rs if m["windows"]] or [0], .5):.0f}; '
              f'over 60 s: {sum(1 for m in rs if m["cpu"] > 60)}')
    if args.caps:
        # OFFLINE SHADOW of a per-move ceiling: how often a cap of C CPU-s per AI turn would bind, how much CPU lies above
        # it, and in how many bound turns the uncuttable main forecasts alone (USER: never fewer or shorter forecasts)
        # or own search + main forecasts (i.e. with every counterfactual game free) already exceed it.
        print('\n### shadow ceiling per AI turn (CPU-s; a cap C = 60 s wall x lanes x parallel efficiency)\n')
        rows = []
        turn = [m for m in moves if m['type'] == 'turn']
        tot = sum(m['cpu'] for m in turn) or 1.0
        for cap in args.caps:
            over = [m for m in turn if m['cpu'] > cap]
            for deck in [None] + sorted({m['deck'] for m in turn}):
                sel = [m for m in over if deck is None or m['deck'] == deck]
                base_ = [m for m in turn if deck is None or m['deck'] == deck]
                if not base_:
                    continue
                dt = sum(m['cpu'] for m in base_) or 1.0
                rows.append([cap, deck or 'all', f'{len(sel)}/{len(base_)} ({100 * len(sel) / len(base_):.0f}%)',
                             f'{100 * sum(m["cpu"] - cap for m in sel) / dt:.0f}%',
                             sum(1 for m in sel if m['fc_main'] > cap),
                             sum(1 for m in sel if m['own'] + m['fc_main'] > cap)])
        print(md_table(['cap s', 'deck', 'turns over', 'CPU above cap', 'fc_main alone > cap',
                        'own + fc_main > cap'], rows))
    if args.top:
        print(f'\n### top {args.top} turn moves\n')
        top = sorted((m for m in moves if m['type'] == 'turn'), key=lambda m: -m['cpu'])[:args.top]
        print(md_table(['job', 'rnd', 'side', 'deck', 'CPU s', 'worlds', 'stage2', 'fc_main', 'cf', 'dec', 'K', 'rounds',
                        'cands', 'cause'],
                       [[m['job'], m['round'], m['side'], m['deck'], f'{m["cpu"]:.0f}', f'{m["worlds"]:.0f}',
                         f'{m["stage2"]:.0f}', f'{m["fc_main"]:.0f}', f'{m["cf"]:.0f}', m['ndec'], m['kmax'],
                         m['rounds'], m['cands'], m['cause']] for m in top]))
        print(f'\n### top {args.top} response moves\n')
        top = sorted((m for m in moves if m['type'] == 'response'), key=lambda m: -m['cpu'])[:args.top]
        print(md_table(['job', 'rnd', 'responder', 'CPU s', 'windows', 'leaves'],
                       [[m['job'], m['round'], m['deck'], f'{m["cpu"]:.0f}', m['windows'], m['leaves']] for m in top]))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('runs', nargs='+')
    ap.add_argument('--top', type=int, default=15)
    ap.add_argument('--csv')
    ap.add_argument('--caps', default='', help='comma list of per-turn CPU-s ceilings for the offline shadow table')
    ap.add_argument('--min-s', type=float, default=0.0, help='ignore moves below this CPU in the distribution')
    ap.add_argument('--by', default='deck,pairing', help='comma list of: deck, pairing, arm, run')
    ap.add_argument('--arm', help='only jobs of these arms, comma list (AB jobs: the arm tag, e.g. ctl; other jobs: their '
                    'prefix, e.g. S11,S10r). The AB arms replay the SAME deals, so pooling them repeats half-turns.')
    args = ap.parse_args()
    args.by = [x for x in args.by.split(',') if x]
    args.caps = [float(x) for x in args.caps.split(',') if x]
    runs = []
    for p in args.runs:
        run, halves, games, dcost, anom = load(p)
        fin = sum(1 for g in games.values() if 'winner' in g)
        print(f'- {run}: {len(halves)} half-turns, {fin} finished games, {len(dcost)} [duel-dcost] lines'
              + (f'; anomalies: {dict(anom)}' if anom else ''))
        runs.append((run, halves, games, dcost, anom))
    moves = build_moves(runs)
    if args.arm:
        keep = set(args.arm.split(','))
        moves = [m for m in moves if m['arm'] in keep]
    print()
    report(moves, args)
    if args.csv:
        keys = ['run', 'job', 'arm', 'pairing', 'type', 'deck', 'opp', 'side', 'round', 'cpu', 'own', 'dev', 'worlds',
                'stage2', 'fc_main', 'cf', 'cause', 'ndec', 'kmax', 'rounds', 'rescored', 'cands', 'windows', 'leaves',
                'wall_factor', 'finished']
        with open(args.csv, 'w', newline='') as f:
            w = csv.DictWriter(f, fieldnames=keys, extrasaction='ignore')
            w.writeheader()
            for m in moves:
                w.writerow(m)


if __name__ == '__main__':
    sys.exit(main())
