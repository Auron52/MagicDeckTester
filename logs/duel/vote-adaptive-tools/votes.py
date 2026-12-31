#!/usr/bin/env python3
"""Parse NC-K decisions out of duel trace JSONs (the [fd] replay labels in each step's `why`).

One record per NC-K decision block (world 0's own proposal ... the vote note / agreement note):
  own_win[k]    : world k's own search found a winning line (False = "found no winning line")
  own_turn[k]   : its win turn (None = no win)
  voted         : a vote note was written (else the agreement shortcut or no-win note)
  K, ncand, rounds, played
  rows[c]       : (key, values[8] with None='-' absent, 99=nw, dropped flag, rescored-worlds set)
  stage2_n      : number of candidates before the first completeness round (cands with index < stage2_n)
  leader        : the first candidate scored in stage 2 (the bound's leader L when the bound ran)
  scored2[c]    : worlds candidate c was scored on in stage 2 (labels before the first completeness label)
  n_own, n_s2cells, n_comp_search, n_comp_cells, n_rescore  : search counts (cost proxy)
Usage: votes.py <trace_dir> [...]   (prints a JSON list to stdout)
"""
import json, re, sys, glob, os

NW = 99

def parse_vals(v):
    out = []
    for t in v.split():
        if t.startswith('T') and t[1:].isdigit(): out.append(int(t[1:]))
        elif t == 'nw': out.append(NW)
        elif t == '-': out.append(None)
        else: break
    return out

RE_OWN = re.compile(r'NC-K world (\d+)(?: \(the side\'s own view\))?: its own search\'s proposal -- .*?found (.*)$')
RE_SCORE = re.compile(r'NC-K score: candidate (\d+) \{(.*?)\} on world (\d+) \(root restricted to it\)( -- deciding-cell re-score)?')
RE_COMP = re.compile(r'NC-K completeness round (\d+), world (\d+):.*?found (.*)$')
RE_VOTE = re.compile(r'NC-K vote over (\d+) worlds, (\d+) candidates \((\d+) completeness rounds?\): PLAYED candidate (\d+)')
RE_ROW = re.compile(r'\s*cand (\d+) \{(.*?)\} per-world win:(.*)$')
RE_HDR = re.compile(r'\[fd\] ([AB]) T(\d+) ')

def win_of(found):
    if 'no winning line' in found: return None
    m = re.search(r'\(win T(\d+)\)', found)
    return int(m.group(1)) if m else None

def blocks(why):
    cur = None
    for i, x in enumerate(why):
        if 'NC-K world 0 (the side' in x:
            if cur is not None: yield cur
            cur = [x]
            continue
        if cur is None: continue
        cur.append(x)
        if 'NC-K vote over' in x or 'NC-K: all ' in x or 'NC-K: no world' in x:
            # the vote table rows follow the vote line
            if 'NC-K vote over' in x:
                for y in why[i + 1:]:
                    if RE_ROW.match(y): cur.append(y)
                    else: break
            yield cur
            cur = None

def parse_block(b, job, step):
    r = dict(job=job, seq=step.get('seq'), side=None, turn=None, own_win={}, own_turn={}, voted=False, K=None,
             ncand=None, rounds=0, played=None, rows={}, scored2={}, leader=None, stage2_n=None,
             n_own=0, n_s2cells=0, n_comp_search=0, n_comp_cells=0, n_rescore=0, comp_found={}, round_first={})
    m = RE_HDR.search(b[0])
    if m: r['side'], r['turn'] = m.group(1), int(m.group(2))
    in_comp = 0
    comp_seen_cands = set()
    for x in b:
        mo = RE_OWN.search(x)
        if mo and in_comp == 0:
            k = int(mo.group(1)); w = win_of(mo.group(2))
            r['own_win'][k] = w is not None; r['own_turn'][k] = w; r['n_own'] += 1
            continue
        mc = RE_COMP.search(x)
        if mc:
            rr = int(mc.group(1)); in_comp = rr; r['n_comp_search'] += 1
            r['comp_found'].setdefault(rr, []).append(win_of(mc.group(3)))
            continue
        ms = RE_SCORE.search(x)
        if ms:
            c, k, resc = int(ms.group(1)), int(ms.group(3)), ms.group(4) is not None
            if resc: r['n_rescore'] += 1; continue
            if in_comp == 0:
                r['n_s2cells'] += 1
                if r['leader'] is None: r['leader'] = c
                r['scored2'].setdefault(c, set()).add(k)
            else:
                # a round scores only candidates >= its first new index; track the first index per round
                if in_comp not in r['round_first']: r['round_first'][in_comp] = c
                if c >= r['round_first'][in_comp]: r['n_comp_cells'] += 1
            continue
        mv = RE_VOTE.search(x)
        if mv:
            r['voted'] = True; r['K'] = int(mv.group(1)); r['ncand'] = int(mv.group(2))
            r['rounds'] = int(mv.group(3)); r['played'] = int(mv.group(4))
            continue
        mr = RE_ROW.match(x)
        if mr:
            c = int(mr.group(1)); tail = mr.group(3)
            vals = parse_vals(tail)
            m2 = re.search(r're-scored at a larger budget on world ([\d,]+)', tail)
            rs = set(int(z) for z in m2.group(1).split(',')) if m2 else set()
            r['rows'][c] = (mr.group(2), vals, 'dropped' in tail, sorted(rs))
            continue
        if 'NC-K: all ' in x:
            m3 = re.search(r'all (\d+) worlds', x); r['K'] = int(m3.group(1))
    if r['K'] is None: r['K'] = len(r['own_win'])
    if r['round_first']:
        r['stage2_n'] = min(r['round_first'].values())
    elif r['voted']:
        r['stage2_n'] = r['ncand']
    for k in list(r['scored2']): r['scored2'][k] = sorted(r['scored2'][k])
    return r

def main(dirs):
    out = []
    for d in dirs:
        for f in sorted(glob.glob(os.path.join(d, '*_duel.json'))):
            try: g = json.load(open(f))
            except Exception: continue
            job = g.get('job', os.path.basename(f))
            for s in g.get('steps', []):
                w = s.get('why') or []
                if not any('NC-K' in x for x in w): continue
                for b in blocks(w):
                    rec = parse_block(b, job, s); rec['set'] = os.path.basename(os.path.dirname(os.path.abspath(d))) if os.path.basename(d) == 'trace' else d
                    out.append(rec)
    json.dump(out, sys.stdout)

if __name__ == '__main__':
    main(sys.argv[1:])
