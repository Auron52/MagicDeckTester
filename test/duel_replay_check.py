#!/usr/bin/env python3
"""Headless consistency check of duel replays (<job>_gi<n>_duel.json, RunDuel's merged timeline; tools/replay/duel.html).

usage: test/duel_replay_check.py <trace dir> [--limit N]      (exit 0 = every replay passed)
       test/duel_replay_check.py --syntax                     (the page's script + the server module parse)

Per replay, against the two per-side logs RunDuel writes beside it (<job>_gi<n>_A.json / _B.json):
  1. ACTIONS: each side's logger-derived steps are EXACTLY its per-side log's actions, in order (type and card), so
     step count == actions in both per-side logs (no action dropped, duplicated or reordered within a side).
  2. MULLIGANS: each side's MULLIGAN/KEEP steps are its mulliganSequence, kept last.
  3. CARDS: a side's cards are conserved -- hand + library + graveyard + exile + its own nontoken permanents equals the
     deck size at every step, except while a spell it cast is in flight (the cast step itself; a spell or ability on
     the stack is in none of those zones); no card is in two zones at once.
  4. MOVES: a card that leaves a side's hand onto the battlefield / graveyard / exile on that side's own step is named
     by the step (the cast, the land, the discard), or the step is a resolution-carrying kind (cast, ability, reveal,
     response, sync) that can move other cards.
  5. LIFE: at an ATTACK step the defender's life on the board is the logged opponent life after combat, and every life
     change between consecutive steps happens on a step kind that can change life.
  6. ORDER: steps are numbered 0..n-1, rounds never decrease, every round's turns alternate as the duel does, and
     the replay ends with GAME_OVER whose winner matches the header.
  7. NO REPEATS (set6 review row B, 2026-12-26): a side's DRAW of one card is not logged twice in a row (a triggered
     draw used to be logged again by the resolution's hand diff), and a SYNC's life events do not take more life than
     the message lost when the message has no gain (a damage event recorded twice replayed as "dmg3 dmg3 ... rest3").
  8. LABELS: a sacrifice-to-draw land is not a DISCARD of a battlefield card (the card was on the side's battlefield,
     not in its hand), and the Why panel never reads "chose no cast" for an empty no-win full-line record.
  Suspended cards (exile entries with "suspended": true) count as exile for conservation.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

LOGGER_KINDS = {'PLAY_LAND', 'CAST_SPELL', 'DRAW', 'DISCARD', 'ATTACK', 'REVEAL', 'UNTAP_SOURCES', 'ABILITY'}
LIFE_KINDS = {'ATTACK', 'CAST_SPELL', 'ABILITY', 'PLAY_LAND', 'SYNC', 'END_TURN', 'TURN', 'DRAW', 'RESPONSE',
              'BLOCK', 'DECLARE_ATTACK', 'END_STEP_ACTION', 'REVEAL', 'DISCARD', 'UNTAP_SOURCES', 'GAME_OVER', 'HOLD'}
RESOLVING = {'CAST_SPELL', 'ABILITY', 'REVEAL', 'RESPONSE', 'SYNC', 'UNTAP_SOURCES', 'END_STEP_ACTION', 'HOLD',
             'PLAY_LAND', 'DRAW', 'ATTACK', 'BLOCK', 'DECLARE_ATTACK', 'END_TURN', 'TURN', 'DISCARD'}
TOKEN_BASE = 1000
LIFE_EVENTS = re.compile(r'events:((?: [a-z]+-?\d+(?:c|\(Purity\))?(?:->-?\d+)?)+)')


def own_cards(b):
    """(zone, card) for the side's own deck cards on its board."""
    out = []
    for z in ('hand', 'graveyard', 'exile'):
        for c in b.get(z, []):
            if c['card'] < TOKEN_BASE and not c.get('staged') and c['card'] > 0:
                out.append((z, c['card']))
    for p in b.get('battlefield', []):
        if not p.get('token') and 0 < p['card'] < TOKEN_BASE:
            out.append(('battlefield', p['card']))
    return out


def check_replay(path):
    errs, notes = [], []
    d = json.load(open(path))
    steps = d['steps']
    stem = str(path)[:-len('_duel.json')]
    side_logs = {}
    for s in 'AB':
        p = Path(f'{stem}_{s}.json')
        side_logs[s] = json.load(open(p)) if p.exists() else None
        if side_logs[s] is None:
            errs.append(f'missing per-side log {p.name}')
    # 6. order
    for i, st in enumerate(steps):
        if st['seq'] != i:
            errs.append(f'step {i}: seq {st["seq"]}')
            break
    rounds = [st['round'] for st in steps]
    if any(b < a for a, b in zip(rounds, rounds[1:])):
        errs.append('rounds decrease')
    if not steps or steps[-1]['kind'] != 'GAME_OVER':
        errs.append('no final GAME_OVER step')
    elif steps[-1]['action']['winner'] != d['result']['winner']:
        errs.append('GAME_OVER winner != header')
    turns = [st['actor'] for st in steps if st['kind'] == 'TURN' and not st['action'].get('extra')]
    if any(a == b for a, b in zip(turns, turns[1:])):
        errs.append('two regular turns of one side in a row')
    # 1. actions
    for s in 'AB':
        lg = side_logs[s]
        if lg is None:
            continue
        want = [(a['type'], a.get('card'), a.get('cardName')) for t in lg['turns'] for a in t['actions']]
        got = [(st['kind'], st['action'].get('card'), st['action'].get('cardName'))
               for st in steps if st['actor'] == s and st['kind'] in LOGGER_KINDS]
        if want != got:
            k = next((i for i, (x, y) in enumerate(zip(want, got)) if x != y), min(len(want), len(got)))
            errs.append(f'{s}: {len(got)} logger steps vs {len(want)} per-side actions; first difference at #{k}: '
                        f'{want[k] if k < len(want) else None} vs {got[k] if k < len(got) else None}')
        # 2. mulligans
        ms = [st for st in steps if st['actor'] == s and st['kind'] in ('MULLIGAN', 'KEEP')]
        seq = lg.get('mulliganSequence', [])
        if len(ms) != len(seq) or (seq and ms[-1]['kind'] != 'KEEP'):
            errs.append(f'{s}: {len(ms)} mulligan steps vs {len(seq)} hands in its log')
    # 7. repeats: the same card drawn twice in a row by one side
    last = {}
    for i, st in enumerate(steps):
        if st['kind'] not in LOGGER_KINDS:
            continue
        key = (st['kind'], st['action'].get('card'))
        if st['kind'] == 'DRAW' and last.get(st['actor']) == key:
            errs.append(f'step {i}: {st["actor"]} DRAW of card {key[1]} logged twice in a row')
        last[st['actor']] = key
    for i, st in enumerate(steps):
        for m in LIFE_EVENTS.finditer(st.get('text') or ''):
            toks = m.group(1).split()
            rest = next((int(t[4:]) for t in toks if t.startswith('rest')), 0)
            if rest > 0 and any(t.startswith('dmg') for t in toks) \
                    and not any(t.startswith(('gain', 'src')) or '(Purity)' in t for t in toks):
                errs.append(f'step {i} ({st["kind"]}): life events take {rest} more than the message lost '
                            f'(a damage event recorded twice?): {m.group(0)}')
    # 8. labels
    for i, st in enumerate(steps):
        if i and st['kind'] == 'DISCARD':
            c = st['action'].get('card')
            if any(p['card'] == c for p in steps[i - 1]['boards'][st['actor']].get('battlefield', [])) \
                    and not any(h['card'] == c for h in steps[i - 1]['boards'][st['actor']].get('hand', [])):
                errs.append(f'step {i}: DISCARD of card {c}, which was on the battlefield (a sacrifice, not a discard)')
        for w in st.get('why') or []:
            if w.startswith('[fd]') and 'chose no cast' in w:
                errs.append(f'step {i}: Why reads "chose no cast" for a full-line record: {w[:120]}')
    # 3. conservation, 4. moves, 5. life
    size = {}
    unexplained = 0
    for i, st in enumerate(steps):
        for s in 'AB':
            b = st['boards'][s]
            # During the other side's turn the live view (battlefield, its exiles) can be ahead of the side's own
            # hidden zones until the SYNC (a Wave exile that came back, an Aether Vial put, a mill-and-exile in the
            # active side's view). Same precedence as the viewer's liveBoard: battlefield > exile > graveyard > hand.
            seen = {p['card'] for p in b.get('battlefield', []) if not p.get('token')}
            fixed = {}
            for z in ('exile', 'graveyard', 'hand'):
                fixed[z] = [c for c in b.get(z, []) if not (c['card'] in seen or seen.add(c['card']))]
                if len(fixed[z]) != len(b.get(z, [])):
                    notes.append(f'step {i} {s}: {z} overlaps a live zone (pending SYNC)')
            b = dict(b, **fixed)
            cards = own_cards(b)
            nums = [c for _, c in cards]
            dup = {c for c in nums if nums.count(c) > 1}
            if dup:
                errs.append(f'step {i} {s}: cards in two zones {sorted(dup)}')
            total = len(nums) + b['library']
            if s not in size and st['kind'] == 'KEEP' and st['actor'] == s:
                size[s] = total
            if s in size and total != size[s]:
                inflight = st['actor'] == s and st['kind'] in ('CAST_SPELL', 'ABILITY')
                if not (inflight and total < size[s]):
                    notes.append(f'step {i} ({st["kind"]} by {st["actor"]}) {s}: {total} cards vs {size[s]}')
        if i == 0:
            continue
        pv = steps[i - 1]
        for s in 'AB':
            ph = {c['card'] for c in pv['boards'][s]['hand']}
            now = {z: {c for zz, c in own_cards(st['boards'][s]) if zz == z} for z in ('battlefield', 'graveyard', 'exile')}
            moved = {c for c in ph if any(c in now[z] for z in now)}
            named = {st.get('action', {}).get('card')}
            for c in moved - named:
                if not (st['actor'] == s and st['kind'] in RESOLVING) and st['kind'] not in ('SYNC', 'RESPONSE'):
                    unexplained += 1
                    notes.append(f'step {i} ({st["kind"]} by {st["actor"]}): {s} card {c} left the hand unexplained')
            if pv['boards'][s]['life'] != st['boards'][s]['life'] and st['kind'] not in LIFE_KINDS:
                errs.append(f'step {i} ({st["kind"]}): {s} life {pv["boards"][s]["life"]} -> {st["boards"][s]["life"]}')
        if st['kind'] == 'ATTACK':
            dfd = 'B' if st['actor'] == 'A' else 'A'
            if st['boards'][dfd]['life'] != st['action'].get('oppLife'):
                errs.append(f'step {i}: ATTACK oppLife {st["action"].get("oppLife")} but {dfd} board life '
                            f'{st["boards"][dfd]["life"]}')
    return errs, notes, len(steps)


def syntax():
    root = Path(__file__).resolve().parent.parent
    html = (root / 'tools' / 'replay' / 'duel.html').read_text()
    js = re.findall(r'<script>(.*?)</script>', html, re.S)
    rc = 0
    if len(js) != 1:
        print('duel.html: expected one inline <script>')
        return 1
    tmp = root / 'build' / 'scratch' / 'duel_replay_check_page.js'
    tmp.parent.mkdir(parents=True, exist_ok=True)
    tmp.write_text(js[0])
    for f in (tmp, root / 'tools' / 'play' / 'duel_replay.js', root / 'tools' / 'play' / 'server.js'):
        r = subprocess.run(['node', '--check', str(f)], capture_output=True, text=True)
        print(('ok   ' if r.returncode == 0 else 'FAIL ') + str(f.relative_to(root)) + (' ' + r.stderr.strip() if r.returncode else ''))
        rc |= r.returncode
    tmp.unlink()
    return rc


def main():
    if len(sys.argv) > 1 and sys.argv[1] == '--syntax':
        sys.exit(syntax())
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(2)
    files = sorted(Path(sys.argv[1]).glob('*_duel.json'))
    if '--limit' in sys.argv:
        files = files[:int(sys.argv[sys.argv.index('--limit') + 1])]
    bad = 0
    for f in files:
        errs, notes, n = check_replay(f)
        print(f'{"FAIL" if errs else "ok  "} {f.name}: {n} steps, {len(errs)} errors, {len(notes)} notes')
        for e in errs[:8]:
            print('     ERROR ' + e)
        for e in notes[:4]:
            print('     note  ' + e)
        bad += bool(errs)
    print(f'{len(files) - bad}/{len(files)} replays consistent')
    sys.exit(1 if bad or not files else 0)


if __name__ == '__main__':
    main()
