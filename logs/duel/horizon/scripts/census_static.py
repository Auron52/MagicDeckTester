#!/usr/bin/env python3
"""Static horizon census over traced duel losses (no engine run).

For every decided game in inv.jsonl: the loser L, its life trajectory, where its life went (opponent combat, opponent
non-combat on its own turn, opponent instants on L's turn, L's own-turn damage: pain/shock/fetch or punisher
triggers), the death round, the killing permanents and when they became visible on the opponent's board, and the
forecast (sample 0, [duel-dev] by=L) against what really happened.

Output: per-loss JSONL + aggregate tables (stdout). Usage: census_static.py inv.jsonl out.jsonl
"""
import json, sys, re, os, collections, glob

def load_dev(dataset):
    """[duel-dev] by=X lines -> {(job, gi, round, by): [(burn, atk, perms), ...]}"""
    out = {}
    for f in glob.glob(os.path.join(dataset, "**", "*.err"), recursive=True):
        try:
            fh = open(f, errors="replace")
        except Exception:
            continue
        for l in fh:
            if not l.startswith("[duel-dev]"):
                continue
            m = re.match(r"\[duel-dev\] job=(\S+) gi=(\d+) round=(\d+) by=(\w) life=(-?\d+) turns=(\d+) (.*)", l)
            if not m:
                continue
            turns = [tuple(int(x) for x in t) for t in re.findall(r"\[burn=(\d+) atk=(\d+) perms=(\d+)\]", m.group(7))]
            out[(m.group(1), int(m.group(2)), int(m.group(3)), m.group(4))] = turns
    return out

def analyse(row, dev):
    g = json.load(open(row["file"]))
    W = res_w = g["result"]["winner"]
    L = "A" if W == "B" else "B"
    O = W
    steps = g["steps"]
    prev = None
    events = []          # (round, active, actor, kind, amount)
    first_seen = {}      # O's battlefield card number -> (round, active) first seen
    names = {}
    for s in steps:
        b = s.get("boards", {})
        if O in b:
            for p in b[O].get("battlefield", []):
                if p["card"] not in first_seen:
                    first_seen[p["card"]] = (s.get("round", 0), s.get("active", ""), s.get("seq"))
                    names[p["card"]] = p["cardName"]
        if L in b:
            life = b[L].get("life")
            if prev is not None and life is not None and life < prev:
                events.append((s.get("round", 0), s.get("active", ""), s.get("actor", ""), s.get("kind", ""), prev - life,
                               s.get("text", "")))
            if life is not None:
                prev = life
    # classify damage
    cls = collections.Counter()
    by_round = collections.defaultdict(collections.Counter)
    for (r, act, actor, kind, amt, txt) in events:
        if kind == "SYNC":
            continue   # mirrored application of damage already seen on the dealing side
        if act == O and kind in ("ATTACK", "BLOCK", "DECLARE_ATTACK"):
            k = "opp_combat"
        elif act == O:
            k = "opp_noncombat"
        elif act == L and actor == O:
            k = "opp_instant_on_our_turn"
        elif act == L:
            k = "own_turn"
        else:
            k = "other:" + kind
        cls[k] += amt
        by_round[r][k] += amt
    death_round = g["result"]["round"]
    # the final opponent turn's damage (the killing turn) and the one before
    rounds = sorted(by_round)
    last = by_round.get(death_round, collections.Counter())
    # killing attackers: DECLARE_ATTACK text of O in the death round
    killers = []
    for s in steps:
        if s.get("round") == death_round and s.get("actor") == O and s.get("kind") == "DECLARE_ATTACK":
            killers.append(s.get("text", ""))
    # the kill turn: attackers' first-seen round vs L's last turn start; O's casts in the death round
    last_L_turn_seq = max([s.get("seq", 0) for s in steps if s.get("kind") == "TURN" and s.get("actor") == L] or [0])
    k_att_new, k_att_old, k_casts = [], [], []
    for s in steps:
        if s.get("round") != death_round or s.get("actor") != O:
            continue
        a = s.get("action") or {}
        if s.get("kind") == "DECLARE_ATTACK":
            for at in a.get("attackers", []):
                fs = first_seen.get(at["card"])
                (k_att_new if (fs is None or fs[2] > last_L_turn_seq) else k_att_old).append(at["cardName"])
        if s.get("kind") in ("CAST_SPELL", "ABILITY") and s.get("seq", 0) > last_L_turn_seq:
            k_casts.append(a.get("cardName", "?"))
    # L's life at the start of each of L's turns
    life_at = {}
    for s in steps:
        if s.get("kind") == "TURN" and s.get("actor") == L:
            life_at[s.get("round")] = s["boards"][L]["life"]
    # the forecast by L at each of its rounds vs actual damage in the next 3 opponent turns
    fc = []
    for r in sorted(life_at):
        turns = dev.get((row["job"], row["gi"], r, L))
        if turns is None:
            continue
        fb = sum(t[0] for t in turns)
        # actual: opponent turns after L's turn in round r. If O moves first in a round, O's next turn is round r+1.
        o_first = (g["sides"][O].get("onPlay") is True)
        nxt = [r + 1 + i for i in range(len(turns))] if o_first else [r + i for i in range(len(turns))]
        act_burn = sum(by_round[x]["opp_noncombat"] for x in nxt)
        act_inst = sum(by_round[x]["opp_instant_on_our_turn"] for x in nxt + [r])
        act_cmb = sum(by_round[x]["opp_combat"] for x in nxt)
        fc.append(dict(r=r, life=life_at[r], fc_burn=fb, fc_len=len(turns), fc_atk=[t[1] for t in turns], act_burn=act_burn,
                       act_instant=act_inst, act_combat=act_cmb, dist=death_round - r))
    return dict(job=row["job"], gi=row["gi"], A=row["A"], B=row["B"], loser=L, loser_deck=row[L], opp_deck=row[O],
                death_round=death_round, k_att_new=k_att_new, k_att_old=k_att_old, k_casts=k_casts, final_life=g["result"]["aLife" if L == "A" else "bLife"],
                dmg=dict(cls), last_round=dict(last), killers=killers, life_at=life_at, fc=fc,
                loser_on_play=g["sides"][L].get("onPlay"), dataset=row["dataset"])

def main():
    rows = [json.loads(l) for l in open(sys.argv[1])]
    out = open(sys.argv[2], "w")
    devs = {}
    n = 0
    for row in rows:
        if row["winner"] not in ("A", "B") or row["A"] == "?":
            continue
        ds = row["dataset"]
        if ds not in devs:
            devs[ds] = load_dev(ds)
        try:
            rec = analyse(row, devs[ds])
        except Exception as e:
            print("skip", row["file"], e, file=sys.stderr)
            continue
        out.write(json.dumps(rec) + "\n")
        n += 1
    print("losses", n)

main()
