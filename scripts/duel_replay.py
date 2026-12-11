#!/usr/bin/env python3
"""Duel replay sets for the duel replay viewer (tools/replay/duel.html, served at /duel-replay by tools/play/server.js).

A replay is the merged timeline RunDuel writes as <job>_gi<n>_duel.json whenever --game-trace-dir is set (one step per
action of either side, both boards, the engine's [duel-*] lines as the "why"). Replays are regenerable engine output, so
a set lives on the build volume: <root>/build/scratch/duel/replays/<set>/ with trace/, manifest.json and index.json.

  pick   --out DIR [--manifest M] [--results F ...] [--per-deck 2] [--max-cpu-s 150]
         Breadth first over the opponent decks of a duel manifest: per deck one EE win and one EE loss (from earlier
         results, which the replaying engine need not reproduce), the round nearest the category's median, cheapest
         first among ties. Writes DIR/manifest.json (each job with "log": true) and DIR/picks.json.
  sample --out DIR [--manifest M] [--per-deck 5] [--rng-seed 20261210]
         A REPRESENTATIVE set (USER 2026-12-10: "a representative sample (maybe 5 games each) of Enchanted Evening vs
         each matchup"): per opponent deck (Breaching excluded), a uniform random sample of the manifest's seed pairs
         with a fixed, recorded RNG seed. No result filter: the outcome is whatever the replaying binary plays.
  index  DIR [--commit C] [--binary B] [--label L] [--order N]
         Writes DIR/index.json from DIR/trace/*_duel.json (the list the viewer's picker reads). --label names the set
         in the viewer's set picker (e.g. "set2: non-clairvoyant (NC, 996f4817c)"); the set with the LOWEST --order
         is the one the viewer shows first (default 100; the on-demand set sorts last). Both are copied into every
         replay entry (setLabel / setOrder), so the server passes them through unchanged. The replay's KEY (which names
         its feedback file, references/duel/review/replay_feedback/vs-<Opp>/<key>.json) is <set>__<job>_gi<n>, because
         two sets replay the same seed pairs as DIFFERENT games; --key-prefix '' keeps set1's original keys.

Run the set's manifest as ONE pooled batch, e.g.
  mtg --batch DIR/manifest.json --threads N --cards-json <cards> --game-trace-dir DIR/trace --game-log-dir DIR/logs
from the tree the manifest's deck paths are relative to. docs/design/duel-references.md, "Duel replay viewer".
"""
import argparse
import json
import re
import statistics
import sys
from pathlib import Path

EE = 'Enchanted Evening'
ROOT = Path(__file__).resolve().parent.parent
SCR = Path('/workspaces/MagicDeckTester/build/scratch/duel')
DEFAULT_MANIFEST = SCR / 'gauntlet_v2' / 'full_manifest.json'
DEFAULT_RESULTS = [SCR / 'base9' / 'batch.err', SCR / 'gauntlet_v2' / 'base9' / 'batch.err',
                   SCR / 'gauntlet_v2' / 'cand10' / 'batch.err']   # later files win (cand10 over base9)
DUEL_RE = re.compile(r'^\[duel\] job=(\S+) gi=(\d+) .* winner=(\S+) round=(\d+) .* a_cpu_ms=(\d+) b_cpu_ms=(\d+)')


def deck_name(path):
    return Path(path).parent.name


def read_results(files):
    res = {}
    for f in files:
        f = Path(f)
        if not f.exists():
            print(f'(no results file {f})', file=sys.stderr)
            continue
        for line in f.open(errors='replace'):
            m = DUEL_RE.match(line)
            if m:
                res[m.group(1)] = {'winner': m.group(3), 'round': int(m.group(4)),
                                   'cpu_s': (int(m.group(5)) + int(m.group(6))) / 1000.0, 'src': str(f)}
    return res


def choose(cands):
    """The round nearest the median, then the cheapest."""
    med = statistics.median(c['round'] for c in cands)
    return sorted(cands, key=lambda c: (abs(c['round'] - med), c['cpu_s'], c['job']['name']))[0]


def cmd_pick(a):
    man = json.load(open(a.manifest))
    res = read_results(a.results)
    by_deck = {}
    for j in man['jobs']:
        if 'duel' not in j:
            continue
        r = res.get(j['name'])
        if r is None or r['winner'] not in ('A', 'B') or r['cpu_s'] > a.max_cpu_s:
            continue
        opp = deck_name(j['duel']['deck'])
        if opp.lower().startswith('breaching'):
            continue
        by_deck.setdefault(opp, []).append(dict(r, job=j))
    jobs, picks = [], []
    for opp in sorted(by_deck):
        cands = by_deck[opp]
        chosen = []
        for want in ('A', 'B'):
            pool = [c for c in cands if c['winner'] == want]
            if pool:
                chosen.append(choose(pool))
        rest = [c for c in cands if c not in chosen]
        while len(chosen) < a.per_deck and rest:
            c = choose(rest)
            chosen.append(c)
            rest.remove(c)
        for c in chosen[:a.per_deck]:
            j = json.loads(json.dumps(c['job']))
            j['duel']['log'] = True
            jobs.append(j)
            picks.append({'job': j['name'], 'opp': opp, 'was': c['winner'], 'round': c['round'],
                          'cpu_s': c['cpu_s'], 'from': c['src']})
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'manifest.json').write_text(json.dumps({'jobs': jobs}, indent=1))
    (out / 'picks.json').write_text(json.dumps(picks, indent=1))
    print(f'{len(jobs)} duels over {len(by_deck)} opponent decks -> {out}/manifest.json '
          f'(est. {sum(p["cpu_s"] for p in picks) / 60:.0f} CPU-min at the old engine)')


def cmd_sample(a):
    import random
    man = json.load(open(a.manifest))
    by_deck = {}
    for j in man['jobs']:
        if 'duel' not in j:
            continue
        opp = deck_name(j['duel']['deck'])
        if opp.lower().startswith('breaching'):
            continue
        by_deck.setdefault(opp, []).append(j)
    rng = random.Random(a.rng_seed)
    jobs, picks = [], []
    for opp in sorted(by_deck):
        pool = sorted(by_deck[opp], key=lambda j: j['name'])
        for j in rng.sample(pool, min(a.per_deck, len(pool))):
            j = json.loads(json.dumps(j))
            j['duel']['log'] = True
            jobs.append(j)
            picks.append({'job': j['name'], 'opp': opp, 'seed': j['seed'], 'oppSeed': j['duel']['seed'],
                          'pool': len(pool)})
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    (out / 'manifest.json').write_text(json.dumps({'jobs': jobs}, indent=1))
    (out / 'picks.json').write_text(json.dumps({'method': 'uniform random per opponent deck', 'rng_seed': a.rng_seed,
                                                'per_deck': a.per_deck, 'manifest': str(a.manifest), 'picks': picks},
                                               indent=1))
    print(f'{len(jobs)} duels over {len(by_deck)} opponent decks (rng seed {a.rng_seed}) -> {out}/manifest.json')


def cmd_index(a):
    d = Path(a.dir)
    man = {j['name']: j for j in json.load(open(d / 'manifest.json'))['jobs']}
    prefix = f'{d.name}__' if a.key_prefix is None else a.key_prefix
    reps = []
    for f in sorted((d / 'trace').glob('*_duel.json')):
        try:   # a set still being generated: a replay being written is picked up by the next index
            r = json.load(open(f))
        except (OSError, ValueError):
            continue
        j = man.get(r['job'], {})
        du = j.get('duel', {})
        reps.append({
            'key': f'{prefix}{r["job"]}_gi{r["gi"]}', 'job': r['job'], 'gi': r['gi'],
            'opp': deck_name(du['deck']) if du else 'B', 'ee': deck_name(j['deck']) if j else EE,
            'file': str(f.relative_to(d)), 'seed': r['sides']['A']['seed'], 'oppSeed': r['sides']['B']['seed'],
            'gameIndex': r['sides']['A']['gameIndex'], 'oppGameIndex': r['sides']['B']['gameIndex'],
            'winner': r['result']['winner'], 'round': r['result']['round'], 'steps': len(r['steps']),
            'setLabel': a.label or d.name, 'setOrder': a.order,
        })
    idx = {'set': d.name, 'label': a.label or d.name, 'order': a.order, 'commit': a.commit, 'binary': a.binary,
           'replays': reps}
    (d / 'index.json').write_text(json.dumps(idx, indent=1))
    print(f'{len(reps)} replays indexed -> {d}/index.json')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest='cmd', required=True)
    pk = sub.add_parser('pick')
    pk.add_argument('--out', required=True)
    pk.add_argument('--manifest', default=str(DEFAULT_MANIFEST))
    pk.add_argument('--results', nargs='+', default=[str(x) for x in DEFAULT_RESULTS])
    pk.add_argument('--per-deck', type=int, default=2)
    pk.add_argument('--max-cpu-s', type=float, default=150.0)
    sm = sub.add_parser('sample')
    sm.add_argument('--out', required=True)
    sm.add_argument('--manifest', default=str(DEFAULT_MANIFEST))
    sm.add_argument('--per-deck', type=int, default=5)
    sm.add_argument('--rng-seed', type=int, default=20261210)
    ix = sub.add_parser('index')
    ix.add_argument('dir')
    ix.add_argument('--commit', default=None)
    ix.add_argument('--binary', default=None)
    ix.add_argument('--label', default=None)
    ix.add_argument('--order', type=int, default=100)
    ix.add_argument('--key-prefix', default=None)
    a = p.parse_args()
    {'pick': cmd_pick, 'sample': cmd_sample, 'index': cmd_index}[a.cmd](a)


if __name__ == '__main__':
    main()
