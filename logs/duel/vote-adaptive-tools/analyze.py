#!/usr/bin/env python3
"""Trigger rates of the vote-adaptive levers, measured on parsed NC-K decisions (votes.py output).

Usage: analyze.py <set_name> [...]   reads build/scratch/vote-adaptive/<set>.json (votes.py) and
       build/scratch/duel/<set>/batch.err (per-decision extra_units, joined in order per job/side/turn).
"""
import json, re, sys, collections

NW = 99
SCR = '/workspaces/MagicDeckTester/build/scratch/'

def agg(v):
    return (sum(1 for t in v if t != NW), -sum(16 if t == NW else t for t in v))

def norm(k):
    return re.sub(r' dig$', '', k.replace(' #sweep1', ''))

def load_units(setname):
    """(job, seed) -> list of summary dicts in order (last attempt of each job wins: a later T1 restarts the list)."""
    seeds = {}
    per = collections.defaultdict(list)
    for l in open(SCR + 'duel/' + setname + '/batch.err', errors='replace'):
        if l.startswith('[duel] job='):
            d = dict(re.findall(r'(\w+)=(\S+)', l))
            seeds[(d['job'], d['a_seed'])] = 'A'; seeds[(d['job'], d['b_seed'])] = 'B'
        elif l.startswith('[nc-k] seed='):
            d = dict(re.findall(r'(\w+)=(\S+)', l)); d['T'] = int(re.search(r' T(\d+) ', l).group(1))
            per[(d['job'], d['seed'])].append(d)
    out = {}
    for (job, seed), lst in per.items():
        side = seeds.get((job, seed))
        if side is None: continue
        # keep the last attempt: cut at the last place the turn number goes DOWN
        cut = 0
        for i in range(1, len(lst)):
            if lst[i]['T'] < lst[i - 1]['T']: cut = i
        out[(job, side)] = lst[cut:]
    return out

def classify(sets):
    D = []
    for s in sets:
        recs = json.load(open(SCR + 'vote-adaptive/' + s + '.json'))
        units = load_units(s)
        # join: per (job, side), decisions in order
        idx = collections.defaultdict(int)
        for r in recs:
            r['set'] = s
            key = (r['job'], r['side'])
            lst = units.get(key, [])
            i = idx[key]
            # advance to the first summary with the same turn
            while i < len(lst) and lst[i]['T'] != r['turn']: i += 1
            if i < len(lst):
                u = lst[i]; idx[key] = i + 1
                ok = (not r['voted']) or (int(u['cands']) == r['ncand'] and int(u['rounds']) == r['rounds'])
                r['units'] = int(u['extra_units']) if ok else None
                r['agree0'] = int(u['agree0']); r['proposed'] = int(u['proposed']); r['lone'] = int(u['lone'])
            else:
                r['units'] = None
            D.append(r)
    return D

def stage2_view(r):
    """complete stage-2 candidates' PRE-rescore values (a re-scored cell was a no-win before), and final values."""
    K = r['K']; pre = {}; fin = {}
    for c_s, (key, vals, dropped, rs) in r['rows'].items():
        c = int(c_s)
        if dropped or len(vals) != K or any(v is None for v in vals): continue
        fin[c] = vals
        pv = list(vals)
        for k in rs: pv[k] = NW
        pre[c] = pv
    return pre, fin

def main(sets):
    D = classify(sets)
    votes = [r for r in D if r['voted'] and r['rows']]
    print('decisions', len(D), 'votes', len(votes), 'votes with rounds', sum(r['rounds'] > 0 for r in votes))
    # ---------------- task 1: super-majority ----------------
    sm = collections.Counter(); smlist = []
    for r in D:
        K = r['K']; ow = {int(k): v for k, v in r['own_win'].items()}
        if len(ow) != K: sm['own_unparsed'] += 1; continue
        nw = [k for k in range(K) if not ow[k]]
        nwc = len(nw)
        if not r['voted']:
            sm['agree_shortcut'] += 1
            if nwc: sm['agree_shortcut_with_nowin_abstainers'] += 1
            if nwc == K: sm['agree_all_nowin'] += 1
            continue
        # leader of stage 2 = the most-proposed (when the bound ran): its own worlds = not scored on in stage 2
        L = r['leader']
        if L is None: sm['vote_noleader'] += 1; continue
        maj = K - len(r['scored2'].get(str(L), []))
        diss_win = K - maj - nwc
        if maj >= K - 1 and diss_win == 0:
            sm['A_maj>=K-1_dissenter_nowin'] += 1
            played_L = (r['played'] == L)
            sm['A_vote_played_majority' if played_L else 'A_vote_played_OTHER'] += 1
            dws = None
            if not played_L:
                pre, fin = stage2_view(r)
                if r['played'] in fin and L in fin: dws = agg(fin[r['played']])[0] - agg(fin[L])[0]
                sm['A_other_dwins=%s' % dws] += 1
            smlist.append((r['set'], r['job'], r['seq'], r['side'], r['turn'], maj, nwc, r['played'], L, dws,
                           r['rows'].get(str(r['played']), r['rows'].get(r['played'], ('?',)))[0][:70], r.get('units')))
        elif maj >= K - 1 and diss_win == 1:
            sm['B_7v1_dissenter_WON'] += 1
            sm['B_vote_played_majority' if r['played'] == L else 'B_vote_played_other'] += 1
            if r['played'] != L:
                pre, fin = stage2_view(r)
                dws = agg(fin[r['played']])[0] - agg(fin[L])[0] if (r['played'] in fin and L in fin) else None
                sm['B_other_dwins=%s' % dws] += 1
        elif maj + nwc == K:
            sm['lone_vote_smaller_majority'] += 1
    print('\n== task 1: super-majority ==')
    for k, v in sorted(sm.items()): print(f'  {k}: {v}')
    for x in smlist: print('   A', x)
    # ---------------- task 2: completeness gate ----------------
    gains = []
    defs = {
        'C_all  (consensus = stage-2 leader wins every world)': lambda l, ru, K: l[0] == K,
        'C_m2   (consensus = leader wins >= 2 more worlds than the runner-up)': lambda l, ru, K: l[0] - ru[0] >= 2,
        'C_m1   (consensus = leader wins >= 1 more world than the runner-up)': lambda l, ru, K: l[0] - ru[0] >= 1,
        'C_maj  (consensus = leader wins a strict majority of worlds)': lambda l, ru, K: 2 * l[0] > K,
        'C_allm1 (consensus = leader wins every world, or K-1 with margin >= 1)': lambda l, ru, K: l[0] == K or (l[0] == K - 1 and l[0] - ru[0] >= 1),
    }
    st = {n: collections.Counter() for n in defs}
    cls = collections.Counter()
    tot_units_round = 0; tot_units = 0
    rows_out = []
    for r in votes:
        K = r['K']
        if r['stage2_n'] is None: continue
        pre, fin = stage2_view(r)
        s2 = {c: v for c, v in pre.items() if c < r['stage2_n']}
        if not s2: cls['no_complete_stage2'] += 1; continue
        r['_lead'] = None
        order = sorted(s2, key=lambda c: agg(s2[c]), reverse=True)
        lead = agg(s2[order[0]]); run = agg(s2[order[1]]) if len(order) > 1 else (0, -16 * K)
        # the played candidate's class (final values)
        p = r['played']; comp = p >= r['stage2_n']
        c_cls = 'stage2_pick'
        if comp:
            keys = {int(c): row[0] for c, row in r['rows'].items()}
            if any(norm(keys.get(p, '')) == norm(keys[c]) for c in keys if c < p): c_cls = 'comp_twin'
            else:
                s2f = {c: v for c, v in fin.items() if c < r['stage2_n']}
                if p not in fin or not s2f: c_cls = 'comp_unparsed'
                else:
                    bf = max(s2f, key=lambda c: agg(s2f[c]))
                    dw = agg(fin[p])[0] - agg(s2f[bf])[0]
                    c_cls = 'comp_+%dworld' % dw if dw > 0 else ('comp_same_wins' if dw == 0 else 'comp_fewer_wins(%d)' % dw)
                    if dw > 0: gains.append((r['set'], r['job'], r['seq'], r['side'], r['turn'], fin[p], s2f[bf], lead, run))
        cls[c_cls] += 1
        n_all = r['n_s2cells'] + r['n_comp_search'] + r['n_comp_cells'] + 4 * r['n_rescore']
        rshare = (r['n_comp_search'] + r['n_comp_cells']) / n_all if n_all else 0
        u = r.get('units')
        if u is not None:
            tot_units += u; tot_units_round += u * rshare
        for n, f in defs.items():
            cons = f(lead, run, K)
            c = st[n]
            if r['rounds'] > 0:
                c['votes_with_rounds'] += 1
                if cons:
                    c['skipped'] += 1
                    c['skip_' + c_cls] += 1
                    if u is not None: c['units_saved'] += u * rshare
                    c['searches_saved'] += r['n_comp_search'] + r['n_comp_cells']
            c['searches_rounds'] += r['n_comp_search'] + r['n_comp_cells']
            c['votes'] += 1
            c['consensus'] += 1 if cons else 0
    print('\n== task 2: played-candidate classes over votes ==')
    for k, v in sorted(cls.items()): print(f'  {k}: {v}')
    print(f'  vote units (joined) {tot_units/1e6:.1f} M; estimated in rounds {tot_units_round/1e6:.1f} M ({100*tot_units_round/max(1,tot_units):.0f}%)')
    for n, c in st.items():
        print(f'\n  {n}')
        print(f"    consensus in {c['consensus']}/{c['votes']} votes; rounds skipped in {c['skipped']}/{c['votes_with_rounds']} votes with rounds; "
              f"round searches saved {c['searches_saved']}/{c['searches_rounds']} ({100*c['searches_saved']/max(1,c['searches_rounds']):.0f}%); "
              f"units saved ~{c['units_saved']/1e6:.1f} M ({100*c['units_saved']/max(1,tot_units):.0f}% of vote units)")
        lost = {k: v for k, v in c.items() if k.startswith('skip_')}
        print('    skipped votes by played class:', dict(sorted(lost.items())))
    print('\n  gains (+world) list: set job seq side T | played-final | best-stage2-final | stage2 pre-rescore leader/runner (wins,-sum)')
    for g in gains: print('   ', g)
    # ---------------- task 3: escalation trigger (final values, after rounds + rescore) -------------
    print('\n== task 3: escalation trigger rate (per decision; agreement-shortcut decisions never escalate) ==')
    nd = len(D)
    def contender(fin, m):
        if len(fin) < 2: return False
        order = sorted(fin, key=lambda c: agg(fin[c]), reverse=True)
        L = order[0]; lw = set(k for k, v in enumerate(fin[L]) if v != NW)
        for c in order[1:]:
            cw = set(k for k, v in enumerate(fin[c]) if v != NW)
            if len(lw) - len(cw) <= m and cw != lw: return True
        return False
    E = collections.Counter(); EU = collections.Counter()
    for r in votes:
        pre, fin = stage2_view(r)
        if r['stage2_n'] is None: continue
        # the escalation reads the STAGE-2 values (before completeness rounds and re-scores): stage-2 candidates, pre-rescore
        fin = {c: v for c, v in pre.items() if c < r['stage2_n']}
        u = r.get('units') or 0
        EU['all'] += u; E['votes'] += 1
        for m in (0, 1):
            if contender(fin, m): E['E%d' % m] += 1; EU['E%d' % m] += u
        order = sorted(fin, key=lambda c: agg(fin[c]), reverse=True) if fin else []
        if order and agg(fin[order[0]])[0] < r['K']: E['Call'] += 1; EU['Call'] += u
    for k, lab in (('E0', 'E0 (a rival with the SAME worlds won but a different win set)'),
                   ('E1', 'E1 (a rival within 1 world won with a different win set)'),
                   ('Call', 'C_all (the pick does not win every world)')):
        print(f"  {lab}: {E[k]} votes = {100*E[k]/max(1,nd):.1f}% of {nd} decisions ({100*E[k]/max(1,E['votes']):.0f}% of votes); "
              f"their stage-2 units = {100*EU[k]/max(1,EU['all']):.0f}% of all vote units")

if __name__ == '__main__':
    main(sys.argv[1:])
