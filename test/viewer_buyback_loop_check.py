#!/usr/bin/env python3
"""BUYBACK LOOP: a looped Sprout Swarm with buyback runs with ZERO dialogs.

USER, hand-playing the Buyback deck (2026-12-15):
  "Sprout Swarm has 2 weird dialogs. 0 green 0 other or 1 green 0 other and then "this line doesn't do
   that" "pay buyback". We should have the buyback option on the card like for kicker and such. ...
   we don't really need it especially in goldfishing when the creatures are summoning sick, you just pay
   the convoke cost."
  "I probably shouldn't be asked to choose creatures to tap from a dialog."
  "We probably should have a way to loop it as well."
  "I guess the loop kind of works, but it pops up a lot of dialogs."

Three dialogs could appear per Sprout cast, and this check counts all three over a whole loop:
  * the BUYBACK variant dialog ("pay buyback" / "this line doesn't do that") -- a `choose` verdict on the
    line, because the line could not say whether buyback was paid. The viewer's badge now writes
    `buyback=<name>`, the engine compares it unconditionally, so the line ACCEPTS.
  * the CONVOKE COUNT dialog ("0 green, 0 other" / "1 green, 0 other") -- another `choose` sub. Gone: the
    representative is the free-bodies-first arm, so the line ACCEPTS.
  * the per-creature "choose a creature to tap" prompt (a `dig` decision at the cast). Gone: the bodies are
    tapped free-first, no prompt.

WHAT IT DRIVES. The REAL client queue logic (tools/play/linebuild.js, shelled out to node): the buyback
badge's toggleBuyback queues the bought-back cast, that one line is committed, and LB.loopBlock loops the
committed segment -- exactly the viewer's LOOP gesture. The resulting lines are committed one per frame by
the scenario harness on a Buyback board: Semblance Anvil cast first and imprinting Spell Burst (an
instant: instants cost {2} less) beside a Memory Crystal (buyback costs {2} less), so a bought-back Sprout
costs {G}. The first Sprout pays {G} from a Forest; every later one convokes the Saproling the previous
one made (summoning sick, so FREE). With `expect_human_accept` every line must verdict ACCEPT (no variant
dialog), the dig chooser is installed so any body prompt is printed (and counted here), and the history
must show one convoke tap per iteration after the first, each of a DIFFERENT Saproling (the one the previous
iteration made).

Also checks the PLAIN line: `cast=Sprout Swarm` (the card's own click) accepts too, and does not buy back.

Usage: MTG_BIN=./build/Release/mtg python3 test/viewer_buyback_loop_check.py
Exit 0 = pass, 1 = a dialog appeared / the loop broke, 2 = setup error.
"""
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
BIN = os.environ.get('MTG_BIN') or os.path.join(ROOT, 'build', 'Release', 'mtg')
N = 6   # loop iterations (the first played by hand, then looped)

def lines_from_client(n):
    js = r"""
const LB = require(process.argv[1]);
const n = +process.argv[2];
const r = LB.toggleBuyback([], 'Sprout Swarm', 'nonpermanent');   // the badge, from an empty queue
const first = LB.encodeSegments(r.plan);
const looped = LB.loopBlock([r.plan], n - 1);                      // LOOP the committed line n-1 more times
process.stdout.write(JSON.stringify(first.concat(LB.encodeSegments(looped))));
"""
    out = subprocess.run(['node', '-e', js, os.path.join(ROOT, 'tools', 'play', 'linebuild.js'), str(n)],
                         capture_output=True, text=True, check=True)
    return json.loads(out.stdout)

def run_scenario(fx):
    with tempfile.NamedTemporaryFile('w', suffix='.json', delete=False) as f:
        json.dump(fx, f)
        path = f.name
    try:
        p = subprocess.run([BIN, '--scenario', path], capture_output=True, text=True, cwd=ROOT)
        return p.returncode, p.stdout + p.stderr
    finally:
        os.unlink(path)

def board():
    return [{"name": "Forest"}, {"name": "Forest"}, {"name": "Forest"}, {"name": "Forest"},
            {"name": "Memory Crystal"}]

def main():
    if not os.path.isfile(BIN):
        print(f'SETUP: binary {BIN} missing'); return 2
    fails = []
    lines = lines_from_client(N)
    want = ['cast=Sprout Swarm;buyback=Sprout Swarm'] * N
    if lines != want:
        fails.append(f'client loop encoded {lines}, expected {N} x "{want[0]}"')
    fx = {
        "deck": "decks/Buyback/Buyback.cod",
        "env": {"MTG_HUMAN_PLAY": "1"},
        "turn": 6, "resume_at": "main1", "on_the_play": True, "opponent_life": 20,
        "legacy_passive_opponent_lands": True,
        "battlefield": board(), "lands_played_this_turn": 1,
        "hand": ["Semblance Anvil", "Spell Burst", "Sprout Swarm"],
        "library_filler": "Island", "library_size": 30,
        "depth": 0, "budget_ms": 20, "max_turns": 6,
        "human_lines": ["cast=Semblance Anvil"] + lines,
        "human_free_cast_picks": ["Spell Burst"],
        "human_dig_picks": [],
        "expect_human_accept": True,
        "expect_dropped": [],
    }
    rc, out = run_scenario(fx)
    prompts = [l for l in out.splitlines() if ' prompt "' in l and 'Semblance Anvil' not in l]
    hist = [l for l in out.splitlines() if l.startswith('scenario:   hist ')]
    import re
    tapped = {m for l in hist if '[convoke]' in l for m in re.findall(r'Saproling Token #(\d+)', l)}
    convokes = sum(1 for l in hist if '[convoke]' in l)
    plays = [l for l in out.splitlines() if ' plays [' in l and 'Sprout Swarm' in l]
    if rc != 0:
        fails.append(f'loop scenario exited {rc}')
    if prompts:
        fails.append(f'{len(prompts)} prompt(s) raised over the loop: {prompts[:3]}')
    if len(plays) != N:
        fails.append(f'{len(plays)} of {N} looped Sprout lines were played')
    if convokes != N - 1:
        fails.append(f'{convokes} convoke taps, expected {N - 1} (every iteration after the first convokes '
                     'the previous Saproling)')
    if len(tapped) != N - 1:
        fails.append(f'{len(tapped)} distinct Saprolings convoked, expected {N - 1} (each iteration taps the token '
                     'the one before it made)')
    if fails:
        print('\n'.join(l for l in out.splitlines() if 'hist' in l or 'FAIL' in l or 'prompt' in l
                        or 'plays' in l or 'ACCEPT' in l or 'variant' in l)[-6000:])
    # The plain line (the card's own click) accepts and does not buy back.
    fx2 = dict(fx)
    fx2.update({"hand": ["Sprout Swarm"], "human_lines": ["cast=Sprout Swarm"],
                "human_free_cast_picks": [], "expect_human_summary_contains": "Sprout Swarm"})
    rc2, out2 = run_scenario(fx2)
    if rc2 != 0:
        fails.append(f'plain-cast scenario exited {rc2}: '
                     + ' | '.join(l for l in out2.splitlines() if 'FAIL' in l or 'ACCEPT' in l or 'variant' in l))
    if any('buyback' in l.lower() for l in out2.splitlines() if ' plays [' in l):
        fails.append('the plain cast line committed a bought-back plan')
    for f in fails:
        print('FAIL ' + f)
    if not fails:
        print(f'PASS buyback loop: {N} looped bought-back Sprout Swarm lines, every one ACCEPTED, 0 prompts, '
              f'{convokes} free-body convoke taps; the plain line accepts without buyback')
    return 1 if fails else 0

if __name__ == '__main__':
    sys.exit(main())
