# Walk a claude-play CSV: print every decision frame (type/turn/phase), and optionally hand each main_phase
# frame to the shipped search (--choices-then-auto) to read "what the search does from here".
import json, subprocess, sys, os, re
BIN, SEED, CSV = sys.argv[1], sys.argv[2], sys.argv[3]
MODE = sys.argv[4] if len(sys.argv) > 4 else 'frames'
EXTRA = sys.argv[5:]
ROOT = '/workspaces/MagicDeckTester2/.claude/worktrees/keepmana'
DECK = 'decks/Keep Mana/Keep Mana.cod'; PROF = 'decks/Keep Mana/Keep Mana.profile.json'
picks = [int(x) for x in open(CSV).read().strip().split(',') if x != '']
def run(prefix, auto=False):
    argv = ['taskset', '-c', '3', BIN, DECK, '--profile', PROF, '--claude-play', '--seed', SEED, '--max-turns', '10',
            '--reveal', '6', '--choices', ','.join(map(str, prefix))] + (['--choices-then-auto'] if auto else []) + EXTRA
    return subprocess.run(argv, capture_output=True, text=True, cwd=ROOT)
def frame(out):
    i = out.find('{')
    if i < 0: return None
    try: return json.loads(out[i:])
    except Exception:
        try: return json.JSONDecoder().raw_decode(out[i:])[0]
        except Exception: return None
frames = []
for k in range(len(picks) + 1):
    p = run(picks[:k])
    d = frame(p.stdout)
    if d is None:
        print(k, 'rc', p.returncode, p.stdout[-300:].replace('\n', ' ')); break
    t = d.get('type'); turn = d.get('turn'); ph = d.get('phase')
    me = d.get('me') or {}
    hand = [x.get('name') if isinstance(x, dict) else x for x in me.get('hand', [])]
    bf = [(x.get('name') + ('(T)' if x.get('tapped') else '')) for x in me.get('battlefield', [])]
    pick = picks[k] if k < len(picks) else None
    chosen = ''
    if t == 'main_phase' and pick is not None and pick >= 0:
        for pl in d.get('plans', []):
            if pl.get('index') == pick: chosen = pl.get('summary') or pl.get('label') or json.dumps(pl)[:200]
    print('k=%d type=%s turn=%s phase=%s pick=%s ai_choice=%s pool=%s\n   hand=%s\n   bf=%s\n   chosen=%s' % (
        k, t, turn, ph, pick, d.get('ai_choice'), me.get('floating_mana'), hand, bf, chosen[:300]))
    if t == 'mulligan' or t == 'bottom':
        print('   frame:', json.dumps({kk: d[kk] for kk in d if kk not in ('note',)})[:1500])
    frames.append((k, t, turn, ph))
    sys.stdout.flush()
if MODE == 'auto':
    for (k, t, turn, ph) in frames:
        if t != 'main_phase': continue
        p = run(picks[:k], auto=True)
        m = re.search(r'"win_turn"\s*:\s*(-?\d+)', p.stdout)
        print('HANDOFF k=%d T%s %s -> search win_turn=%s rc=%d %s' % (k, turn, ph, m.group(1) if m else None, p.returncode,
              ' | '.join(l for l in p.stderr.splitlines() if l.startswith('[then-auto]'))))
        sys.stdout.flush()
