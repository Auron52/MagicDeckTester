#!/usr/bin/env python3
"""Per-decision trace of the viewer route: drive `mtg --claude-play --duel-opponent ... --interactive` answering
every decision with heuristic_default, and write EVERY frame as it arrives to OUT/frames.jsonl (one line per frame:
index, t_wait = seconds from our answer to the frame's end marker, bytes, type, source, turn, n_options, pick,
sha1 of the frame body) plus the full body of the first 400 frames and every 1000th to OUT/bodies/.
Also logs stdout lines that are NOT inside a decision frame (counted per prefix) to OUT/other.txt (first 2000).

usage: trace_e2e_gi.py BIN OUT EE_DECK OPP_DECK SEED OPP_SEED ROUTE CARDS
       [--game-index N] [--max-frames N] [--act]
"""
import hashlib, json, os, subprocess, sys, time
FALLBACK_AI = os.environ.get('TRACE_FALLBACK_AI', '1') == '1'

def main():
    a = sys.argv[1:]
    maxf = None
    game_index = 0
    act = '--act' in a
    if act: a.remove('--act')
    if '--game-index' in a:
        i = a.index('--game-index'); game_index = int(a[i + 1]); del a[i:i + 2]
    if '--max-frames' in a:
        i = a.index('--max-frames'); maxf = int(a[i + 1]); del a[i:i + 2]
    binp, out, ee, opp, seed, opp_seed, route, cards = a[:8]
    extra = a[8:]
    os.makedirs(os.path.join(out, 'bodies'), exist_ok=True)
    env = dict(os.environ, MTG_DUEL_VIEWER_PROC=route)
    args = [binp, ee, '--cards-json', cards, '--claude-play', '--seed', str(seed), '--game-index', str(game_index),
            '--max-turns', '15', '--duel-opponent', opp, '--duel-opp-seed', str(opp_seed), '--depth', '0',
            '--log-dir', out, '--choices', '', '--interactive'] + extra
    t0 = time.time()
    p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=open(os.path.join(out, 'stderr.txt'), 'w'), text=True, env=env, bufsize=1)
    fj = open(os.path.join(out, 'frames.jsonl'), 'w')
    oth = open(os.path.join(out, 'other.txt'), 'w')
    picks = open(os.path.join(out, 'picks.txt'), 'w')
    n_other = 0
    buf, in_dec, in_res, result = [], False, False, []
    last = time.time()
    idx = 0
    for line in p.stdout:
        if line.startswith('<<<CLAUDE_DECISION>>>'):
            in_dec, buf = True, []
            continue
        if line.startswith('<<<END_DECISION>>>'):
            in_dec = False
            now = time.time()
            txt = ''.join(buf)
            try:
                fr = json.loads(txt)
            except Exception:
                fr = {}
            n = len(fr.get('options', []) or [])
            nodef = 'heuristic_default' not in fr
            if not nodef:
                k = int(fr['heuristic_default'])
            elif 'ai_choice' in fr and FALLBACK_AI:
                ac = fr['ai_choice']; k = int(ac['index'] if isinstance(ac, dict) else ac)
            else:
                k = 0
            if act and (fr.get('type') or '').startswith('duel_') and n > 0:
                k = n - 1
            rec = {'i': idx, 't': round(now - t0, 3), 'wait': round(now - last, 4), 'bytes': len(txt),
                   'type': fr.get('type'), 'source': fr.get('source'), 'turn': fr.get('turn'),
                   'di': fr.get('decision_index'), 'nopt': n, 'pick': k, 'nodef': nodef,
                   'sha': hashlib.sha1(txt.encode()).hexdigest()[:12]}
            fj.write(json.dumps(rec) + '\n'); fj.flush()
            if idx < 400 or idx % 1000 == 0:
                with open(os.path.join(out, 'bodies', f'{idx:07d}.json'), 'w') as f:
                    f.write(txt)
            picks.write(f'{k}\n'); picks.flush()
            p.stdin.write(f'{k}\n'); p.stdin.flush()
            last = time.time()
            idx += 1
            if maxf is not None and idx >= maxf:
                p.kill(); break
            continue
        if line.startswith('<<<CLAUDE_RESULT>>>'):
            in_res = True; continue
        if line.startswith('<<<END_RESULT>>>'):
            in_res = False; continue
        if in_dec:
            buf.append(line)
        elif in_res:
            result.append(line)
        else:
            if n_other < 2000:
                oth.write(f'{time.time() - t0:.3f} {line}'); oth.flush()
            n_other += 1
    rc = p.wait()
    with open(os.path.join(out, 'result.json'), 'w') as f:
        f.write(''.join(result))
    with open(os.path.join(out, 'DONE'), 'w') as f:
        f.write(f'rc={rc} frames={idx} other_lines={n_other} wall={time.time() - t0:.1f}\n')

if __name__ == '__main__':
    main()
