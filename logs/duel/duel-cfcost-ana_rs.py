#!/usr/bin/env python3
"""Task 2 (duel-cfcost): how many set-counterfactual games a READ-SET memo could at most reuse.

Reads a batch.err with MTG_DUEL_CF_TRACE=1 (duel-cfcost's [duel-cf] made lines: fc=, units=, adds=, sig= = a full output
signature) and segments it by the vote lines ([nc-k-wall], MTG_DUEL_DCOST=1). Per vote: games made, addition games, and
how many repeat an EARLIER game of the same forecast object with
  (a) the same full output signature AND the same game units  -> the game did provably the same work and produced the
      same output: the upper bound for an EXACT read-set memo (a complete read-set memo reproduces the game byte for
      byte, units included);
  (b) the same output signature only (units differ)           -> same answer by different work: only a LOSSY memo
      ("same answer, trust it") would hit these.
usage: ana_rs.py <batch.err>
"""
import re
import sys
from collections import defaultdict

made_re = re.compile(r"\[duel-cf\] made set=(\S*) line_turn=(\d+) units=(\d+) fc=(\S+) base_units=(\d+) pf=(\d) dry=\d adds=(\S*) sig=(\w+) touched=(\S*)")
main_re = re.compile(r"\[duel-cf\] main fc=(\S+) units=(\d+) sig=(\w+) touched=(\S*)")
wall_re = re.compile(r"\[nc-k-wall\] job=(\S+) T(\d+) pre=(\d).* total=(\d+)")
votes = []
cur = []
mains = {}
for ln in open(sys.argv[1], errors="replace"):
    m = made_re.search(ln)
    if m:
        st, lt, units, fc, bu, pf, adds, sig, tch = m.groups()
        cur.append(dict(set=st, lt=int(lt), units=int(units), fc=fc, base=int(bu), pf=int(pf),
                        adds=[a for a in adds.split("|") if a], sig=sig,
                        touched={int(x) for x in tch.split(",") if x},
                        rem=tuple(e for e in st.split(",") if e and e.split(":")[1] != "8")))
        continue
    mm = main_re.search(ln)
    if mm:
        fc, units, sig, tch = mm.groups()
        mains[fc] = dict(set="", units=int(units), fc=fc, pf=0, adds=[], sig=sig,
                         touched={int(x) for x in tch.split(",") if x}, rem=())
        continue
    w = wall_re.search(ln)
    if w:
        votes.append((f"{w.group(1)} T{w.group(2)} pre={w.group(3)} wall={int(w.group(4))/1000:.0f}s", cur))
        cur = []
if cur:
    votes.append(("(after the last vote line)", cur))

def num_of(tok):
    return int(re.search(r"#(\d+)@", tok).group(1))

tot = defaultdict(int)
for name, games in votes:
    if not games:
        continue
    by = defaultdict(list)
    for g in games:
        by[g["fc"]].append(g)
    n_add = sum(1 for g in games if g["adds"])
    exact = exact_u = sig_only = add_units = 0
    rule_hit = rule_ok = rule_bad = rule_units = 0
    rb_hit = [0]; rb_ok = [0]; rc_hit = [0]; rc_ok = [0]; rd_hit = [0]; rd_ok = [0]
    pf = sum(g["pf"] for g in games)
    for fc, gs in by.items():
        prior = [mains[fc]] if fc in mains else []
        for g in gs:
            if g["adds"]:
                add_units += g["units"]
                if any((p["sig"], p["units"]) == (g["sig"], g["units"]) for p in prior):
                    exact += 1
                    exact_u += g["units"]
                elif any(p["sig"] == g["sig"] for p in prior):
                    sig_only += 1
                # The LOSSY "unmentioned addition" rule, decided without playing g: an earlier game of the forecast with the
                # same removal / hand part whose additions differ from g's only in additions it never hit.
                # (only a SUPERSET game can witness that an addition went unmentioned: g's additions must be a subset of
                # p's, and every addition p has beyond g's was never hit in p)
                src = None
                for p in prior:
                    if p["rem"] != g["rem"]:
                        continue
                    if not set(g["adds"]) <= set(p["adds"]):
                        continue
                    extra = set(p["adds"]) - set(g["adds"])
                    if all(num_of(t) not in p["touched"] for t in extra):
                        src = p
                        break
                # Rule C (LOSSY): an earlier game with the same removal part and the same additions by card (name#owner),
                # whatever their entry round / tapped / fade / charge state.
                def cards(x):
                    return sorted(re.sub(r"@.*", "", t) for t in x["adds"])
                srcc = [p for p in prior if p["rem"] == g["rem"] and p["adds"] and cards(p) == cards(g)]
                if srcc:
                    rc_hit[0] += 1
                    rc_ok[0] += 1 if srcc[0]["sig"] == g["sig"] else 0
                # Rule D (LOSSY): as C but the entry round must match too (only tapped / fade / charge state may differ).
                def cards_at(x):
                    return sorted(re.sub(r"(@\d+).*", r"\1", t) for t in x["adds"])
                srcd = [p for p in prior if p["rem"] == g["rem"] and p["adds"] and cards_at(p) == cards_at(g)]
                if srcd:
                    rd_hit[0] += 1
                    rd_ok[0] += 1 if srcd[0]["sig"] == g["sig"] else 0
                # Rule B (LOSSY, the blind fold assumed for a deck that is NOT blind): every addition of g is a vanilla
                # projection (no kept definition: no "D" flag) -> read the game of the same removal part without additions.
                if all(not t.endswith("D") for t in g["adds"]):
                    base = [p for p in prior if p["rem"] == g["rem"] and not p["adds"]]
                    if base:
                        rb_hit[0] += 1
                        rb_ok[0] += 1 if base[0]["sig"] == g["sig"] else 0
                if src is not None:
                    rule_hit += 1
                    rule_units += g["units"]
                    if src["sig"] == g["sig"]:
                        rule_ok += 1
                    else:
                        rule_bad += 1
            prior.append(g)
    print(f"{name}: games={len(games)} add_games={n_add} forecasts={len(by)} from_prefetch={pf}")
    if n_add:
        print(f"    exact repeat (same output + same units) of an earlier game of its forecast (main included): {exact} "
              f"({100.0*exact/n_add:.0f}% of add games, {100.0*exact_u/max(1,add_units):.0f}% of add units)")
        print(f"    same output, different units: {sig_only} ({100.0*sig_only/n_add:.0f}%)")
        print(f"    lossy 'unmentioned addition' rule: would reuse {rule_hit} ({100.0*rule_hit/n_add:.0f}%), "
              f"output equal {rule_ok}, MISMATCH {rule_bad}")
        print(f"    lossy rule B (vanilla additions -> the no-addition game): would reuse {rb_hit[0]}, output equal {rb_ok[0]}, "
              f"MISMATCH {rb_hit[0]-rb_ok[0]}")
        print(f"    lossy rule C (same additions by card, any round/state): would reuse {rc_hit[0]}, output equal {rc_ok[0]}, "
              f"MISMATCH {rc_hit[0]-rc_ok[0]}")
        print(f"    lossy rule D (same additions by card and round, any tapped/fade/charge): would reuse {rd_hit[0]}, output equal "
              f"{rd_ok[0]}, MISMATCH {rd_hit[0]-rd_ok[0]}")
    for k, v in (("games", len(games)), ("add", n_add), ("exact", exact), ("sig_only", sig_only), ("pf", pf),
                 ("add_units", add_units), ("exact_units", exact_u), ("rule_hit", rule_hit), ("rule_ok", rule_ok),
                 ("rule_bad", rule_bad)):
        tot[k] += v
print("TOTAL", dict(tot))
