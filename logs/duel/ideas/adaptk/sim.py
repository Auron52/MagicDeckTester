#!/usr/bin/env python3
"""spd-adaptk: offline simulation of SCALING FUTURES (adaptive world count) on recorded NC-K decisions.

USER 2027-01-02: "if we test some number of futures (4? 6?) and they generally agree maybe we don't need to do more
futures. But if they disagree then we scale it up to ensure that we aren't led astray by an outlier."

Input: duel replay traces (build/scratch/duel/set{9,10,11}/trace/*_duel.json; the [fd] NC-K labels in each step's `why`,
parsed by logs/duel/vote-adaptive-tools/votes.py) and the same sets' batch.err ([duel-turn] cpu_ms per half-turn).

Per NC-K decision (K = 8 in every recorded game) we know:
  * each world's own proposal (stage 1): the candidate row whose cell on world k was NOT a stage-2 score label and whose
    value there equals world k's own win turn (the own proposal's value is copied from its own search, no cell);
  * for a VOTE, every candidate's final per-world win turn (the "per-world win:" table; re-scores included).
Rules simulated (world order is fixed: world k depends on k alone, so worlds 0..K0-1 are a prefix of 0..7):
  S1 (stage-1 stop): the first K0 worlds' own searches agree -> play the agreed plan, no vote, no more worlds.
     strict : every prefix world found a win and all propose the same plan.
     abstain: world 0 found a win and every prefix world that found a win proposes world 0's plan (no-win worlds
              abstain, as today's K = 8 shortcut lets them when their top adds no new key; the trace does not print the
              top, so this OVER-states the stops slightly).
  S2 (stage-2 stop, only when S1 did not stop and the decision voted at K = 8): the vote restricted to the prefix
     worlds (candidates: those a prefix world proposed + every non-proposal candidate -- pass, land twins, no-win tops,
     completeness finds; a candidate only worlds >= K0 proposed is left out) -> stop when the paired test says the
     leader's lead is reliable (nck::HasContenderPaired at alpha_stop), optionally also requiring a discordant edge.
  Else: the decision escalates to K = 8 (lossless: the prefix work is reused) and plays today's K = 8 pick.
Outputs: stop rate, agreement of the early pick with the K = 8 pick (by the same simplified Pick: worlds won, then summed
win turn, then candidate index; and vs the PLAYED candidate), the size of every disagreement on all 8 worlds (worlds won
gap, turn gap, material or land-only variant), and the cost skipped (searches; and the half-turn CPU apportioned to its
decisions by searches).
usage: sim.py <set_dir> [<set_dir> ...]   (set_dir holds trace/ and batch.err)
"""
import json, glob, os, re, sys, math, collections
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'vote-adaptive-tools'))
import votes  # noqa: E402
# The adaptive futures label their added worlds "NC-K world k (adaptive futures): ..."; votes.py's regex predates that.
votes.RE_OWN = re.compile(r"NC-K world (\d+)(?: \((?:the side's own view|adaptive futures)\))?: its own search's proposal -- .*?found (.*)$")

NW = votes.NW
MAXT = 15
# The early stop's reading of a rival that wins the SAME prefix worlds as the leader (b = c = 0): True = no evidence
# either way, so NOT a reliable lead (escalate). The K = 8 escalation test ignores such rivals (turn-only at 8 worlds).
SAME_SET_BLOCKS = os.environ.get('ADAPTK_SAMESET', '1') == '1'
# THE IDLE GUARD (MTG_NCK_EARLY_IDLE_GUARD): a stage-1 agreement on the idle pass or a land-only plan does not stop.
IDLE_GUARD = os.environ.get('ADAPTK_IDLEGUARD', '0') == '1'


def is_idle_key(key):
    if key is None:
        return False
    k = re.sub(r'\s*#\S+', '', key).replace(' dig', '').strip()
    return k.startswith('<pass>') or re.fullmatch(r'land=[^+]*', k) is not None


def p_rival(b, c):
    n = b + c + 1
    return sum(math.comb(n, i) for i in range(c + 1)) / 2 ** n


def agg(v, ks):
    w = sum(1 for k in ks if v[k] is not None and v[k] != NW)
    s = sum((v[k] if v[k] is not None else NW) for k in ks)
    return (w, s)


def pick(rows, ks):
    """Simplified nck::Pick over candidate dict {c: values}: most worlds won, lowest summed turn, lowest index."""
    best = None
    for c in sorted(rows):
        v = rows[c]
        if any(v[k] is None for k in ks):
            continue
        a = agg(v, ks)
        key = (-a[0], a[1], c)
        if best is None or key < best[0]:
            best = (key, c)
    return None if best is None else best[1]


def contender(rows, ks, lead, alpha, same_set_is_contender=False):
    lv = rows[lead]
    for c, v in rows.items():
        if c == lead or any(v[k] is None for k in ks):
            continue
        b = sum(1 for k in ks if lv[k] != NW and v[k] == NW)
        d = sum(1 for k in ks if v[k] != NW and lv[k] == NW)
        if b == 0 and d == 0:
            if same_set_is_contender:
                return True
            continue
        if p_rival(b, d) + 1e-12 >= alpha:
            return True
    return False


def land_only(key):
    return key == '<pass>' or re.fullmatch(r'land=[^+]*', key.strip()) is not None


def material(key):
    """The non-land part of a root key (land choice, fetch, order annotations ignored)."""
    if key == '<pass>':
        return ()
    parts = [p.strip() for p in key.split(' + ')]
    out = []
    for p in parts:
        if p.startswith('land='):
            continue
        p = re.sub(r'^\d+:', '', p)
        p = re.sub(r'\s*#\S+', '', p)
        p = re.sub(r'\(x\d+\)', '', p)
        p = re.sub(r'@\S*', '', p)
        p = re.sub(r'>.*$', '', p)
        out.append(p.strip())
    return tuple(sorted(out))


def load(set_dir):
    recs = []
    for f in sorted(glob.glob(os.path.join(set_dir, 'trace', '*_duel.json'))):
        try:
            g = json.load(open(f))
        except Exception:
            continue
        job = g.get('job', os.path.basename(f))
        if job.startswith('AB__') and not (os.environ.get('ADAPTK_AB') and job.startswith(os.environ['ADAPTK_AB'])):
            continue
        for s in g.get('steps', []):
            w = s.get('why') or []
            if not any('NC-K' in x for x in w):
                continue
            for b in votes.blocks(w):
                r = votes.parse_block(b, job, s)
                r['round'] = s.get('round')
                r['set'] = os.path.basename(set_dir.rstrip('/'))
                note = [x for x in b if 'NC-K: ' in x]
                r['kind'] = 'vote' if r['voted'] else ('agree' if note and 'NC-K: all ' in note[0] else
                                                      ('nowin' if note else 'other'))
                mk = re.search(r'PLAYED \{(.*)\}', note[0]) if note else None
                r['akey'] = mk.group(1) if mk else None
                recs.append(r)
    cpu = {}
    err = os.path.join(set_dir, 'batch.err')
    if os.path.exists(err):
        rx = re.compile(r'^\[duel-turn\] job=(\S+) gi=\d+ round=(\d+) side=([AB]) .*?cpu_ms=(\d+) dev_ms=(\d+)')
        for line in open(err, errors='replace'):
            m = rx.match(line)
            if m:
                cpu[(m.group(1), int(m.group(2)), m.group(3))] = (int(m.group(4)), int(m.group(5)))
    return recs, cpu


def own_map(r):
    """world -> candidate index proposed (None = no win / unmapped)."""
    K = r['K']
    om = {}
    for k in range(K):
        if not r['own_win'].get(k):
            om[k] = None
            continue
        hit = None
        for c, (key, vals, dropped, rs) in sorted(r['rows'].items()):
            if k < len(vals) and vals[k] is not None and vals[k] == r['own_turn'][k] \
               and k not in set(r['scored2'].get(c, [])):
                hit = c
                break
        om[k] = hit
    return om


def searches(r):
    return r['n_own'] + r['n_s2cells'] + r['n_comp_search'] + r['n_comp_cells'] + r['n_rescore']


def main(dirs):
    allrecs = []
    cpu = {}
    for d in dirs:
        rr, cc = load(d)
        allrecs += rr
        cpu.update(cc)
    # apportion each half-turn's CPU to its NC-K decisions by searches
    turn_s = collections.Counter()
    for r in allrecs:
        turn_s[(r['job'], r['round'], r['side'])] += searches(r)
    for r in allrecs:
        t = (r['job'], r['round'], r['side'])
        c = cpu.get(t)
        r['cpu'] = (c[0] * searches(r) / turn_s[t]) if (c and turn_s[t]) else None
    recs = [r for r in allrecs if r['K'] == 8 and r['kind'] in ('vote', 'agree', 'nowin')]
    n = len(recs)
    kinds = collections.Counter(r['kind'] for r in recs)
    tot_s = sum(searches(r) for r in recs)
    tot_cpu = sum(r['cpu'] for r in recs if r['cpu'] is not None)
    n_cpu = sum(1 for r in recs if r['cpu'] is not None)
    print(f"decisions (K=8, non-AB): {n}  kinds {dict(kinds)}  searches {tot_s}  cpu-attributed {n_cpu} "
          f"({tot_cpu/1000/3600:.1f} core-h)")
    # mapping quality
    unm = sum(1 for r in recs if r['kind'] == 'vote' for k, c in own_map(r).items()
              if c is None and r['own_win'].get(k))
    wv = sum(1 for r in recs if r['kind'] == 'vote' for k in range(8) if r['own_win'].get(k))
    print(f"vote decisions: winning worlds mapped to a candidate {wv-unm}/{wv}")
    # reproduction of the played candidate by the simplified Pick on 8 worlds
    rep = 0; nv = 0
    for r in recs:
        if r['kind'] != 'vote':
            continue
        rows = {c: v for c, (key, v, dr, rs) in r['rows'].items() if not dr and len(v) >= 8}
        p = pick(rows, range(8))
        nv += 1
        rep += (p == r['played'])
    print(f"simplified Pick reproduces the played candidate on {rep}/{nv} votes "
          f"(the rest: later keys -- idle yields, land tie, death rank, dropping filter)")
    print()

    # cheap K census of the escalation side at K = 8 (paired test, alpha .2/.1)
    esc = collections.Counter()
    for r in recs:
        if r['kind'] != 'vote':
            continue
        rows = {c: v for c, (key, v, dr, rs) in r['rows'].items() if not dr and len(v) >= 8
                and all(x is not None for x in v[:8])}
        if len(rows) < 2:
            continue
        L = pick(rows, range(8))
        for a in (0.10, 0.20, 0.30):
            if contender(rows, range(8), L, a):
                esc[a] += 1
    print("ESCALATION side at K=8 (paired test on the final cells): " +
          ", ".join(f"alpha {a}: {esc[a]} decisions = {esc[a]/n:.1%}" for a in (0.10, 0.20, 0.30)))
    print()

    for K0 in (4, 6):
        for s1mode in ('strict', 'abstain'):
            for alpha in (None, 0.05, 0.10, 0.125, 0.20):
                res = simulate(recs, K0, s1mode, alpha)
                report(res, K0, s1mode, alpha, n, tot_s, tot_cpu)
        print()


def simulate(recs, K0, s1mode, alpha):
    out = []
    for r in recs:
        K = r['K']
        ks = list(range(K0))
        om = own_map(r) if r['kind'] == 'vote' else None
        stop = None   # ('s1', cand) / ('s2', cand)
        # ---- S1
        w = [bool(r['own_win'].get(k)) for k in ks]
        if r['kind'] == 'agree':
            if s1mode == 'strict':
                ok = all(w)
            else:
                ok = w[0]
            if ok and IDLE_GUARD and is_idle_key(r.get('akey')):
                ok = False
            if ok:
                stop = ('s1', 'same')
        elif r['kind'] == 'vote':
            props = [om[k] for k in ks if w[k - 0]]
            if s1mode == 'strict':
                ok = all(w) and None not in props and len(set(props)) == 1
            else:
                ok = w[0] and om[0] is not None and all(om[k] == om[0] for k in ks if w[k])
            if ok and IDLE_GUARD and is_idle_key(r['rows'][om[0]][0]):
                ok = False
            if ok:
                stop = ('s1', om[0])
        # ---- S2 (vote at the prefix)
        if stop is None and alpha is not None and r['kind'] == 'vote':
            later_only = set(om[k] for k in range(K0, K) if om[k] is not None) - set(om[k] for k in ks if om[k] is not None)
            n_prop_approx = set(c for c in om.values() if c is not None)
            rows = {}
            for c, (key, v, dr, rs) in r['rows'].items():
                if dr or len(v) < K or c in later_only:
                    continue
                if any(v[k] is None for k in ks):
                    continue
                rows[c] = v
            if len(rows) >= 1:
                L = pick(rows, ks)
                if L is not None and not contender(rows, ks, L, alpha, SAME_SET_BLOCKS):
                    stop = ('s2', L)
        out.append((r, stop))
    return out


def report(res, K0, s1mode, alpha, n, tot_s, tot_cpu):
    st = collections.Counter(); agree_s = collections.Counter(); agree_p = collections.Counter()
    gaps = collections.Counter(); saved_s = 0.0; saved_cpu = 0.0; saved_wcpu = 0.0; ex = []
    for r, stop in res:
        if stop is None:
            continue
        st[stop[0]] += 1
        s_full = searches(r)
        if stop[0] == 's1':
            used = K0
        else:
            # prefix own searches + the stage-2 cells on prefix worlds + completeness scaled by K0/K
            cells = sum(1 for c, ks in r['scored2'].items() for k in ks if k < K0)
            used = K0 + cells + (r['n_comp_search'] + r['n_comp_cells']) * K0 / r['K']
        used = min(used, s_full)
        saved_s += s_full - used
        if r['cpu'] is not None and s_full > 0:
            saved_cpu += r['cpu'] * (s_full - used) / s_full
            saved_wcpu += r['cpu'] * (r['K'] - K0) / r['K']   # the WORLD proxy: cost per world constant (forecast-dominated)
        if r['kind'] == 'agree':
            agree_s[stop[0]] += 1; agree_p[stop[0]] += 1
            gaps['same'] += 1
            continue
        rows = {c: v for c, (key, v, dr, rs) in r['rows'].items() if not dr and len(v) >= 8}
        full = pick(rows, range(8))
        e = stop[1]
        if e == full:
            agree_s[stop[0]] += 1
        if e == r['played']:
            agree_p[stop[0]] += 1
        if e == full:
            gaps['same'] += 1
            continue
        if e not in rows or full not in rows or any(x is None for x in rows[e][:8]):
            gaps['unscored'] += 1
            continue
        fw, fs = agg(rows[full], range(8)); ew, es = agg(rows[e], range(8))
        ke = r['rows'][e][0]; kf = r['rows'][full][0]
        mat = material(ke) == material(kf)
        if fw == ew:
            gaps['turn-only' + (' (land variant)' if mat else '')] += 1
        elif fw - ew == 1:
            gaps['1 world' + (' (land variant)' if mat else '')] += 1
        else:
            gaps['>=2 worlds' + (' (land variant)' if mat else '')] += 1
            if len(ex) < 6:
                ex.append(f"{r['job']} seq {r['seq']} {r['side']} T{r['turn']}: early {{{ke}}} {rows[e][:8]} vs K8 "
                          f"{{{kf}}} {rows[full][:8]}")
    ns = sum(st.values())
    a = 'S1 only' if alpha is None else f'S1+S2 a={alpha}'
    print(f"K0={K0} {s1mode:7s} {a:16s}: stop {ns}/{n} = {ns/n:.1%} (s1 {st['s1']}, s2 {st['s2']}); "
          f"same as K8 Pick {sum(agree_s.values())}/{ns} = {sum(agree_s.values())/max(1,ns):.1%}; "
          f"same as played {sum(agree_p.values())}/{ns}; "
          f"searches saved {saved_s/tot_s:.1%}; cpu saved {saved_cpu/max(1,tot_cpu):.1%} (world proxy {saved_wcpu/max(1,tot_cpu):.1%})")
    print("      disagreements: " + ", ".join(f"{k} {v}" for k, v in sorted(gaps.items()) if k != 'same'))
    for x in ex:
        print("        " + x)


if __name__ == '__main__' and sys.argv[1:]:
    main(sys.argv[1:])


# ============================== HELD-OUT CHECK on K = 16 traces (the KAB16 arm) ==============================
# With 16 worlds recorded, worlds 8..15 are independent draws the K = 8 decision never saw: evaluating the early pick and
# the K = 8 pick on them is an unbiased comparison of the two picks' win rates (common random numbers, paired).
def prefix_pick(r, om, ks, K, s1mode, alpha):
    """What a vote over worlds `ks` (a prefix) plays: ('s1', c) stage-1 agreement, ('s2', c) a reliable prefix vote,
    ('vote', c) the prefix vote without the reliability test, or None (no candidate)."""
    w = [bool(r['own_win'].get(k)) for k in ks]
    if r['kind'] == 'agree':
        ok = (all(w) if s1mode == 'strict' else w[0]) and not (IDLE_GUARD and is_idle_key(r.get('akey')))
        return ('s1', 'same') if ok else ('vote', 'same')
    if r['kind'] != 'vote':
        return None
    props = [om[k] for k in ks if w[k]]
    if s1mode == 'strict':
        ok = all(w) and None not in props and len(set(props)) == 1
    else:
        ok = w[0] and om[0] is not None and all(om[k] == om[0] for k in ks if w[k])
    if ok and IDLE_GUARD and is_idle_key(r['rows'][om[0]][0]):
        ok = False
    if ok:
        return ('s1', om[0])
    later_only = set(om[k] for k in range(len(ks), K) if om[k] is not None) - set(om[k] for k in ks if om[k] is not None)
    rows = {c: v for c, (key, v, dr, rs) in r['rows'].items()
            if not dr and len(v) >= K and c not in later_only and all(v[k] is not None for k in ks)}
    if not rows:
        return None
    L = pick(rows, ks)
    if alpha is not None and not contender(rows, ks, L, alpha, SAME_SET_BLOCKS):
        return ('s2', L)
    return ('vote', L)


def heldout(dirs):
    recs = []
    for d in dirs:
        rr, _ = load(d)
        recs += [r for r in rr if r['K'] > 8 and r['kind'] in ('vote', 'agree', 'nowin')]
    print(f"\nHELD-OUT CHECK: K>8 decisions {len(recs)} kinds {dict(collections.Counter(r['kind'] for r in recs))} "
          f"K {dict(collections.Counter(r['K'] for r in recs))}")
    for K0 in (4, 6):
        for s1mode in ('strict', 'abstain'):
            for alpha in (None, 0.10, 0.20):
                n_stop = 0; same = 0; diff = 0; better = worse = tie = 0; dsum = 0; unk = 0; ex = []
                for r in recs:
                    om = own_map(r) if r['kind'] == 'vote' else None
                    HO = list(range(8, r['K']))
                    e = prefix_pick(r, om, list(range(K0)), r['K'], s1mode, alpha)
                    if e is None or e[0] == 'vote':
                        continue
                    n_stop += 1
                    if r['kind'] == 'agree':
                        same += 1
                        continue
                    # what K = 8 plays: the same routine over worlds 0..7 (no reliability stop: K = 8 always votes)
                    p8 = prefix_pick(r, om, list(range(8)), r['K'], s1mode, None)
                    if p8 is None:
                        unk += 1
                        continue
                    if e[1] == p8[1]:
                        same += 1
                        continue
                    diff += 1
                    rows = {c: v for c, (key, v, dr, rs) in r['rows'].items() if len(v) >= r['K']}
                    ve, v8 = rows.get(e[1]), rows.get(p8[1])
                    if ve is None or v8 is None or any(ve[k] is None for k in HO) or any(v8[k] is None for k in HO):
                        unk += 1
                        continue
                    we = sum(1 for k in HO if ve[k] != NW); w8 = sum(1 for k in HO if v8[k] != NW)
                    dsum += we - w8
                    if we > w8: better += 1
                    elif we < w8: worse += 1
                    else: tie += 1
                    if we != w8 and len(ex) < 4:
                        ex.append(f"{r['job']} seq {r['seq']} T{r['turn']}: early {{{r['rows'][e[1]][0]}}} {ve} | K8 "
                                  f"{{{r['rows'][p8[1]][0]}}} {v8}")
                a = 'S1 only' if alpha is None else f'S1+S2 a={alpha}'
                print(f"  K0={K0} {s1mode:7s} {a:14s}: stops {n_stop}/{len(recs)}; same pick as K8 {same}; differ {diff} "
                      f"(unscored {unk}); on held-out worlds 8-15 the early pick wins more {better}, fewer {worse}, "
                      f"equal {tie}; net {dsum:+d} held-out worlds")
                for x in ex:
                    print("      " + x)
    # the ESCALATION side: K = 8 pick vs the pick over worlds 0..11, judged on worlds 12..15, split by the K = 8 test
    print("\n  ESCALATION (K=8 -> 12), judged on held-out worlds 12-15:")
    HO2 = list(range(12, 16))
    for a in (0.10, 0.20, None):
        cnt = collections.Counter(); net = 0
        for r in recs:
            if r['kind'] != 'vote' or r['K'] != 16:
                continue
            om = own_map(r)
            later_only = set(om[k] for k in range(8, 16) if om[k] is not None) - set(om[k] for k in range(8) if om[k] is not None)
            rows8 = {c: v for c, (key, v, dr, rs) in r['rows'].items()
                     if not dr and len(v) >= 16 and c not in later_only and all(v[k] is not None for k in range(8))}
            if len(rows8) < 2:
                continue
            L8 = pick(rows8, range(8))
            fires = True if a is None else contender(rows8, range(8), L8, a)
            if not fires:
                continue
            lo12 = set(om[k] for k in range(12, 16) if om[k] is not None) - set(om[k] for k in range(12) if om[k] is not None)
            rows12 = {c: v for c, (key, v, dr, rs) in r['rows'].items()
                      if not dr and len(v) >= 16 and c not in lo12 and all(v[k] is not None for k in range(12))}
            L12 = pick(rows12, range(12)) if rows12 else None
            cnt['fires'] += 1
            if L12 is None or L12 == L8:
                cnt['same'] += 1
                continue
            v8, v12 = r['rows'][L8][1], r['rows'][L12][1]
            if any(v8[k] is None for k in HO2) or any(v12[k] is None for k in HO2):
                cnt['unscored'] += 1
                continue
            d = sum(1 for k in HO2 if v12[k] != NW) - sum(1 for k in HO2 if v8[k] != NW)
            net += d
            cnt['12 better' if d > 0 else '12 worse' if d < 0 else 'equal'] += 1
        lab = 'every vote' if a is None else f'paired a={a} fires'
        print(f"    {lab}: {dict(cnt)}; net {net:+d} held-out worlds (of 4 per changed decision)")


if __name__ == '__main__' and os.environ.get('ADAPTK_HELDOUT'):
    heldout(os.environ['ADAPTK_HELDOUT'].split(':'))


# ============================== SPLIT-SAMPLE CHECK on K = 8 traces (unbiased, every recorded decision) ==============================
# The early pick (worlds 0..K0-1, with its stop rule) against what K1 > K0 worlds would play (worlds 0..K1-1, no stop),
# both judged on worlds K1..7, which neither pick saw. Measures the value of the worlds the early stop skips, on exactly
# the decisions where the rule stops.
def xval(dirs, K0, K1, s2_sameset_modes=(True,)):
    global SAME_SET_BLOCKS
    recs = []
    for d in dirs:
        rr, _ = load(d)
        recs += [r for r in rr if r['K'] == 8 and r['kind'] in ('vote', 'agree')]
    HO = list(range(K1, 8))
    print(f"\nSPLIT-SAMPLE: early pick at K0={K0} vs the pick at K1={K1}, judged on held-out worlds {HO[0]}..{HO[-1]} "
          f"({len(recs)} decisions)")
    for sameset in s2_sameset_modes:
        SAME_SET_BLOCKS = sameset
        for s1mode in ('strict', 'abstain'):
            for alpha in (None, 0.20):
                if alpha is None and not sameset and len(s2_sameset_modes) > 1:
                    continue
                cnt = collections.Counter(); net = 0; netw = collections.Counter()
                for r in recs:
                    om = own_map(r) if r['kind'] == 'vote' else None
                    e = prefix_pick(r, om, list(range(K0)), 8, s1mode, alpha)
                    if e is None or e[0] == 'vote':
                        continue
                    cnt['stop'] += 1
                    cnt['stop_' + e[0]] += 1
                    if r['kind'] == 'agree':
                        cnt['same'] += 1
                        continue
                    p1 = prefix_pick(r, om, list(range(K1)), 8, s1mode, None)
                    if p1 is None or p1[1] == e[1]:
                        cnt['same'] += 1
                        continue
                    ve, v1 = r['rows'][e[1]][1], r['rows'][p1[1]][1]
                    if len(ve) < 8 or len(v1) < 8 or any(ve[k] is None for k in HO) or any(v1[k] is None for k in HO):
                        cnt['unscored'] += 1
                        continue
                    d = sum(1 for k in HO if ve[k] != NW) - sum(1 for k in HO if v1[k] != NW)
                    net += d
                    cnt['differ'] += 1
                    cnt['early better' if d > 0 else 'early worse' if d < 0 else 'equal on held-out'] += 1
                a = 'S1 only' if alpha is None else f'S1+S2 a={alpha} sameset_blocks={int(sameset)}'
                print(f"  {s1mode:7s} {a:34s}: {dict(cnt)}; net {net:+d} held-out worlds over {cnt['stop']} stops "
                      f"({net/max(1,cnt['stop'])/len(HO):+.2%} win rate per stopped decision)")
    SAME_SET_BLOCKS = os.environ.get('ADAPTK_SAMESET', '1') == '1'


if __name__ == '__main__' and os.environ.get('ADAPTK_XVAL'):
    _d = os.environ['ADAPTK_XVAL'].split(':')
    xval(_d, 4, 6, (True, False))
    xval(_d, 3, 5, (True, False))
    xval(_d, 2, 4, (True, False))


def xval2(dirs, pairs):
    """Discrimination check: the same split-sample comparison on the decisions the rule STOPS vs the decisions it
    ESCALATES (for the latter, 'early' = the plain prefix vote it would have played without the reliability test)."""
    recs = []
    for d in dirs:
        rr, _ = load(d)
        recs += [r for r in rr if r['K'] == 8 and r['kind'] in ('vote', 'agree')]
    for (K0, K1, s1mode, alpha, sameset) in pairs:
        global SAME_SET_BLOCKS
        SAME_SET_BLOCKS = sameset
        HO = list(range(K1, 8))
        grp = {'stop': [0, 0, 0], 'escalate': [0, 0, 0]}   # decisions, differ, net held-out worlds
        for r in recs:
            om = own_map(r) if r['kind'] == 'vote' else None
            e = prefix_pick(r, om, list(range(K0)), 8, s1mode, alpha)
            if e is None:
                continue
            g = 'escalate' if e[0] == 'vote' else 'stop'
            grp[g][0] += 1
            if r['kind'] == 'agree':
                continue
            p1 = prefix_pick(r, om, list(range(K1)), 8, s1mode, None)
            if p1 is None or p1[1] == e[1]:
                continue
            ve, v1 = r['rows'][e[1]][1], r['rows'][p1[1]][1]
            if len(ve) < 8 or len(v1) < 8 or any(ve[k] is None for k in HO) or any(v1[k] is None for k in HO):
                continue
            grp[g][1] += 1
            grp[g][2] += sum(1 for k in HO if ve[k] != NW) - sum(1 for k in HO if v1[k] != NW)
        a = 'S1' if alpha is None else f'S1+S2 a={alpha} ss={int(sameset)}'
        print(f"  K0={K0} vs K1={K1} (held-out {HO[0]}..7) {s1mode:7s} {a:22s}: " + "; ".join(
            f"{g}: {v[0]} dec, {v[1]} differ, net {v[2]:+d} worlds = {v[2]/max(1,v[0])/len(HO):+.2%}/dec" for g, v in grp.items()))
    SAME_SET_BLOCKS = os.environ.get('ADAPTK_SAMESET', '1') == '1'


if __name__ == '__main__' and os.environ.get('ADAPTK_XVAL2'):
    _d = os.environ['ADAPTK_XVAL2'].split(':')
    print("\nDISCRIMINATION (stop group vs escalate group; negative = the early pick loses held-out worlds):")
    P = []
    for (K0, K1) in ((4, 5), (4, 6), (4, 7), (5, 7), (6, 7), (3, 5), (3, 6)):
        P.append((K0, K1, 'strict', None, True))
        P.append((K0, K1, 'strict', 0.20, True))
        P.append((K0, K1, 'strict', 0.20, False))
        P.append((K0, K1, 'abstain', 0.20, True))
    xval2(_d, P)
