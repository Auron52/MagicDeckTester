#!/usr/bin/env python3
"""Control-scoring mode, stage 2: the PREFIX-REPLAY driver (docs/design/control-mode-stage2-report.md sections 3-7;
harness grammar docs/design/control-inject-harness.md section 4; scoring library scripts/control_score.py).

The pipeline, one deck at a time for the control games and ONE pooled batch for every replay cell:

  games make <dir> --deck decks/<Name> [--games 200] [--seed-base 8200001] [--with-incidental]
                   [--depth D --budget-ms B]
        the CONTROL deck's own goldfish games, max_turns 15, with "ctrl_log_cards" (every classified card of the
        deck, primary and incidental) so the executor writes one [ctrl-sched] line per event (section 3).
  schedule <dir> | --log <stderr file> --deck decks/<Name> [--wins <file>]  [--out f] [--with-incidental]
        [ctrl-sched] lines + the control job's .wins -> per-game effect schedules (T_k credited, injection turn,
        kind, harness spec), the deck-context lock rules, the drop at T_k >= W, and the canonical prefix keys
        `<gauntlet parity>|<spec;spec;...>` (also the "without kind X" filtered keys).
  baseline make <dir> [--games 40] [--settings play|d3b10] [--decks ..]
  baseline ingest <dir> [--out logs/control-mode/baseline40] [--compare logs/control-mode/baseline]
        the gauntlet baseline at 40 seeds (8100001 + i, game_index i): control_gauntlet.py's route; ingest also
        writes the V10 determinism check against the stored 20-seed tables (per-game digests of the shared gis).
  plan --schedule f [f ..] [--baseline-dir D] [--threads T]
        the needed cells (screening rule 1, the S2 unwon-base rule, the cache, the early-stop cap), the projected
        core-hours at the shipped play settings (S5 default) and at d3 b10 beside it, and the baseline extension.
  make <dir> --schedule f [f ..] [--baseline-dir D]
        ONE pooled `mtg --batch` manifest over every needed cell of every key of every gauntlet deck.
  ingest <dir>
        .wins + [ctrl-inject] lines -> the mapping cache logs/control-mode/mapping/<deck>.jsonl, every cell keyed
        strictly on the baseline stamp (incl. HEAD:src; S8).
  assemble --schedule f [--baseline-dir D] --out results.json
        cache + the control games -> the results document scripts/control_score.py score reads.
  report <results.json> [--horizon H]
        section 7's layout: E beside raw W in both forms, E_d per gauntlet deck, race-win share with and without
        control, the "without kind X" rows, the unwon share at 12, and the census.

Runs (CLAUDE.md): the control games are a small job (scripts/box_lane.sh --slots 2 -- ...); the replay batch is a
BIG run, alone on the box, at full concurrency:
  build/Release/mtg --batch <dir>/manifest.json --threads $(nproc) --game-log-dir <dir> [--resume] \\
      > <dir>/batch.out 2> <dir>/batch.err
Scratch goes on the build volume (build/scratch/control-mode/replay/), caches and summaries under logs/control-mode/.
"""
import argparse
import datetime
import hashlib
import json
import math
import os
import re
import sys
from collections import Counter, defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import control_score as cs  # noqa: E402
import control_gauntlet as cg  # noqa: E402
import control_card_class as ccc  # noqa: E402

SCHED_FORMAT = "ctrl-schedule-v1"
RESULTS_FORMAT = "ctrl-results-v1"
CELL_FORMAT = "ctrl-cell-v1"
MAP_H = cs.MAP_HORIZON                 # 15: every control game, baseline and replay is built at 15 (Q5)
W_UNWON = MAP_H + 1                    # an unwon control game for the drop rule and the cap (covers any H <= 15)
SEED_BASE = cg.SEED_BASE               # 8100001: the gauntlet's fixed held-out seeds (section 4)
GAUNTLET_SEEDS = 40                    # per deck: gi = 0..39, 20 per parity (section 4)
CTRL_SEED_BASE = 8200001               # the control games' own seeds: held out from the tiers, the probe (7900001)
#                                        and the gauntlet (8100001..8100040)
NEVER = 99                             # an exile_until return round no game reaches (source never left)
# Parallax Wave alone (S9, USER 11-28: "even Parallax Wave on its own can exile at instant speed"): the engine's
# `wave` kind keeps the Wave's own 5 fade counters and spends them at the gauntlet's turn start and beginning of
# combat. How to spend them is a value judgement (USER 11-28: "the decision to exile or not is not completely
# obvious"), so a Wave-alone game is replayed once per policy (an ARM). The HEADLINE arm is reserve2 (USER 11-29:
# "I definitely don't think greedy is a good idea. As a player of the deck reserve2 is probably the closest to how I
# play, because that is the only way to get Opalescence online."); the first policy listed is the headline and wins
# ties. `greedy` is the ENGINE's default policy, so its spec carries no policy= field.
WAVE_POLICIES = ("reserve2", "greedy", "reserve1", "biggest")
ENGINE_WAVE_DEFAULT = "greedy"
HEADLINE_WAVE = "reserve2"
# Force of Vigor under our Enchanted Evening (S12, USER 11-29: "Unfortunately this kind of depends on what you are
# playing against. For creature decks you are probably better off hitting two creatures that do the most damage. ...
# Lands make sense for decks that are spell-based."): three target ARMS, chosen PER MATCHUP. `lands` is the spec the
# driver wrote before 11-29 (so its cells are reused). `big` ranks creatures by power and everything else by mana
# value: a lord's or an ability's value is not seen (the searched design closes that gap).
FOV_EE_ARMS = ("lands", "creatures", "nonland")
FOV_EE_CLASS = {"lands": "land:0", "creatures": "creature:big", "nonland": "nonland:big"}
NO_DIM = "-"                           # an arm id's placeholder for a dimension the game does not have
ARM_FACTOR = 2.5                       # a disrupted game over a baseline game (stage-1 pilot, cost-weighted)
HORIZON_FACTOR = 1.2                   # the baseline at max_turns 15 over the suite shape (stage-1 driver)
MAPPING_DIR = os.path.join(ROOT, "logs/control-mode/mapping")
BASELINE40 = os.path.join(ROOT, "logs/control-mode/baseline40")
BASELINE20 = os.path.join(ROOT, "logs/control-mode/baseline")
# The baseline-stamp fields a replay cell depends on (S8: strict). `n`, `play_digest` and the census are left out:
# they describe the baseline JOB (how many games it ran, the inert census), not the game a cell replays.
CELL_STAMP_KEYS = ("decklist_sha256", "artifacts", "src_tree", "src_dirty", "harness", "seed_base", "max_turns",
                   "depth", "budget_ms")

# -------------------------------------------------------------------------------------------------------------------
# The [ctrl-sched] line (section 3)
#   [ctrl-sched] job=<name> gi=<i> seed=<s> otp=<0|1> round=<turn_number> side=<own|opp> card=<name>
#                num=<m_number> event=<resolve|enter|leave|activate> target=<self|opp|none> detail=<...>
# Values may hold spaces (card names), so a value runs to the next ` key=`. Unknown keys are kept.
# -------------------------------------------------------------------------------------------------------------------
SCHED_PREFIX = "[ctrl-sched]"
_KEY_RE = re.compile(r"(?:^|\s)([a-z_]+)=")
EVENTS = ("resolve", "enter", "leave", "activate")
INT_KEYS = ("gi", "seed", "otp", "round", "num")


def parse_sched_line(line):
    """-> the event dict, or None for any other line. `detail` (free text) is always the LAST key."""
    s = line.strip()
    if not s.startswith(SCHED_PREFIX):
        return None
    body = s[len(SCHED_PREFIX):].strip()
    if body.startswith("{"):                       # tolerate a JSON payload, like [ctrl-inject]
        ev = json.loads(body)
    else:
        ev = {}
        dpos = re.search(r"(?:^|\s)detail=", body)
        head, detail = (body[:dpos.start()], body[dpos.end():]) if dpos else (body, None)
        ms = list(_KEY_RE.finditer(head))
        for i, m in enumerate(ms):
            end = ms[i + 1].start() if i + 1 < len(ms) else len(head)
            ev[m.group(1)] = head[m.end():end].strip()
        if detail is not None:
            ev["detail"] = detail.strip()
    for k in INT_KEYS:
        if k in ev and ev[k] is not None and not isinstance(ev[k], int):
            ev[k] = int(ev[k])
    for k in ("job", "card", "event"):
        if k not in ev:
            raise ValueError("[ctrl-sched] line without %s: %r" % (k, line))
    if ev["event"] not in EVENTS:
        raise ValueError("[ctrl-sched] unknown event %r: %r" % (ev["event"], line))
    ev.setdefault("target", "none")
    ev.setdefault("side", "own")
    ev["kv"] = detail_kv(ev.get("detail"))
    return ev


def detail_kv(detail):
    """The engine's detail field: comma-separated `key:value` pairs (src/core/ControlSched.cpp; values never hold
    spaces or commas), e.g. `ctrl:own,why:left,to:graveyard`. -> dict (a bare token maps to "")."""
    out = {}
    for part in (detail or "").split(","):
        part = part.strip()
        if part:
            k, _, v = part.partition(":")
            out[k] = v
    return out


def is_game_end(ev):
    """`leave ... detail=why:game_end`: FinishGame closing an interval that was still open, not a real leave."""
    return ev["event"] == "leave" and (ev.get("kv") or {}).get("why") == "game_end"


def is_theirs(ev):
    """A listed permanent the PASSIVE OPPONENT controls (detail ctrl:opp): not one of our effects or roles."""
    return ev["event"] in ("enter", "leave") and (ev.get("kv") or {}).get("ctrl") == "opp"


def parse_sched(lines):
    """-> {(job, gi): [event, ...]} in log order."""
    out = defaultdict(list)
    for line in lines:
        ev = parse_sched_line(line)
        if ev is not None:
            out[(ev["job"], ev.get("gi", 0))].append(ev)
    return dict(out)


# -------------------------------------------------------------------------------------------------------------------
# Timing (section 3): credited round T = our turn_number; the gauntlet injection turn = T + (0 play / 1 draw)
# -------------------------------------------------------------------------------------------------------------------

def inject_turn(t, otp):
    return t + (0 if otp else 1)


def gauntlet_parity(otp):
    """The gauntlet's parity is the OPPOSITE of the control game's (section 4, opposite parity)."""
    return "draw" if otp else "play"


def gauntlet_otp(parity):
    return parity == "play"


# -------------------------------------------------------------------------------------------------------------------
# Card roles and the event -> effect mapping (section 3 step 1; every choice is listed in the stage-2 doc)
# -------------------------------------------------------------------------------------------------------------------
ROLE_PARAMS = {                         # deck-context roles, keyed on PARAMETERS (never names), as the classifier
    "ee": "static_all_permanents_enchantments",
    "opal": "static_animate_other_nonaura_enchantments_mv",
    "wave": "fade_exile_target_creature",
    "grove": "grants_other_enchantments_shroud",
}
EXILE_UNTIL_ENTER = {                   # enter-triggered exile-until-this-leaves -> the class it takes
    "etb_exile_nonland_until_leaves": "nonland",
    "etb_exile_opp_nonland_nontoken_max_mv": "nonland",
    "etb_or_transform_exile_opp_creature_until_leaves": "creature",
}
TAX_PARAMS = {"noncreature_spell_tax": "noncreature"}

# One spec template per finding kind, for a resolving spell (and an ETB / enter finding on a permanent). {T} is the
# injection turn. State-dependent kinds (EE on the battlefield) are resolved in effect_for_finding.
GENERIC = {
    "removal": "destroy:{T}:creature:big",
    "removal/bounce": "bounce:{T}:creature:big",
    "removal/exile_until": "exile_until:{T}:nonland:big:ret=%d" % NEVER,
    "sweeper": "destroy:{T}:creature:all",
    "sweeper/all_permanents": "destroy:{T}:perm:all",
    "counter_hard": "counter:{T}:mv>=1",
    "counter_to_hand": "counter_to_hand:{T}:mv>=1",
    "counter_to_top": "counter_to_top:{T}:mv>=1",
    "discard": "discard:{T}:nonland:big",
    "land_destruction": "destroy:{T}:land:0",
    "land_destruction/all": "destroy:{T}:land:all",
    "fog/tapdown": "tap:{T}:creature:big",
    "tax": "tax:{T}-%d:1" % MAP_H,
}
# Which finding decides when a card has several (one effect per event). The state-dependent ones come first.
PRIORITY = ["sweeper/all_permanents", "sweeper/enchantments", "land_destruction/all", "sweeper", "removal/art_ench",
            "land_destruction", "removal/exile_until", "removal", "removal/bounce", "counter_hard",
            "counter_to_hand", "counter_to_top", "discard", "fog/tapdown", "tax", "life_gain"]
UNMAPPED = ("fog", "blocker", "lock_piece", "lock_piece/wave_opal")   # no harness kind / deck rules only


def kind_key(f):
    return f["kind"] + ("/" + f["variant"] if f.get("variant") else "")


def deck_card_info(deck_path, cards):
    """-> {card: {"params", "findings": [finding]}} over the control deck's main board, deck context applied."""
    rep = ccc.classify_deck(deck_path, cards)
    return {r["card"]: {"params": cards[r["card"]].get("parameters") or {}, "findings": r["findings"],
                        "types": cards[r["card"]].get("types") or []} for r in rep["rows"]}


def log_cards(info):
    """The job's ctrl_log_cards: every card with a finding (primary and incidental), its kinds (section 3)."""
    out = {}
    for n, i in sorted(info.items()):
        ks = []
        for f in i["findings"]:
            k = kind_key(f)
            if k not in ks:
                ks.append(k)
        if ks:
            out[n] = ks
    return out


def roles_of(info_card):
    p = info_card.get("params") or {}
    return {r for r, key in ROLE_PARAMS.items() if p.get(key)}


def event_findings(info_card, with_incidental):
    """The card's OWN findings (deck-sourced ones are replaced by the battlefield-state rules), by priority."""
    fs = [f for f in info_card.get("findings") or [] if not f["source"].startswith("deck:")
          and not f.get("goldfish_credited")
          and (f["role"] == "primary" or with_incidental)]
    order = {k: i for i, k in enumerate(PRIORITY)}
    return sorted(fs, key=lambda f: order.get(kind_key(f), len(order)))


def _int_param(p, key, default):
    v = p.get(key)
    return v if isinstance(v, int) and not isinstance(v, bool) and v > 0 else default


def _detail_amount(ev):
    m = re.search(r"(?:amount|gain|life|n)=(\d+)", ev.get("detail") or "")
    return int(m.group(1)) if m else None


def effect_for_finding(f, card, info_card, ev, tin, ee_on):
    """-> (kind label, spec) or None (unmapped) for one finding of a resolving / entering card at injection turn tin."""
    k = kind_key(f)
    p = info_card.get("params") or {}
    if k == "sweeper/enchantments":
        # Calming Verse: every opposing enchantment; under Enchanted Evening every opposing permanent is one.
        return ("sweeper", "destroy:%d:%s:all" % (tin, "perm" if ee_on else "enchantment"))
    if k == "removal/art_ench":
        # Force of Vigor "destroy up to N target artifacts and/or enchantments" (N = the parameter's value, else 2).
        # Under EE the lands are enchantments: the policy takes N lands (mana denial); without EE the best artifact
        # and the best enchantment. Grammar has no "artifact or enchantment" class, so N > 2 repeats the pair.
        n = _int_param(p, "destroy_up_to_artifacts_enchantments", 2)
        if ee_on:
            return ("land_destruction", ";".join("destroy:%d:land:0" % tin for _ in range(n)))
        parts = []
        for i in range(n):
            parts.append("destroy:%d:%s:big" % (tin, "artifact" if i % 2 == 0 else "enchantment"))
        return ("removal", ";".join(parts))
    if k == "life_gain":
        amt = _detail_amount(ev)
        if amt is None:
            for key, v in p.items():
                if ccc.LIFEGAIN_KEY.search(key) and isinstance(v, int) and not isinstance(v, bool) and v > 0:
                    amt = v
                    break
        return ("life_gain", "life:%d:%d" % (tin, amt)) if amt else None
    if k in GENERIC:
        return (f["kind"], GENERIC[k].replace("{T}", str(tin)))
    return None


def presence_intervals(events):
    """Per card num: merged [enter_round, end_round or None] intervals. A leave and a re-enter of the same num in the
    same round (Parallax Wave's self-exile loop under Opalescence) is one continuous interval."""
    ivs = defaultdict(list)
    for ev in events:
        if is_theirs(ev) or is_game_end(ev):
            continue                                    # a game-end close leaves the interval open (to 15)
        num = ev.get("num")
        if ev["event"] == "enter":
            cur = ivs[num]
            if cur and cur[-1][1] == ev["round"]:
                cur[-1][1] = None                       # re-entered the round it left: continuous
            elif not cur or cur[-1][1] is not None:
                cur.append([ev["round"], None, ev["card"]])
        elif ev["event"] == "leave":
            cur = ivs.get(num)
            if cur and cur[-1][1] is None:
                cur[-1][1] = ev["round"]
    return ivs


def role_rounds(ivs, info, last_round):
    """-> {role: {round: count of our permanents with the role present at the END of that round}}."""
    out = {r: defaultdict(int) for r in ROLE_PARAMS}
    for num, lst in ivs.items():
        for a, b, card in lst:
            roles = roles_of(info.get(card, {}))
            end = (b - 1) if b is not None else last_round
            for r in roles:
                for t in range(a, end + 1):
                    out[r][t] += 1
    return out


def runs(rounds_true):
    """Sorted rounds -> contiguous [a, b] runs."""
    out = []
    for t in sorted(rounds_true):
        if out and t == out[-1][1] + 1:
            out[-1][1] = t
        else:
            out.append([t, t])
    return out


def build_effects(events, otp, w, info, with_incidental=False):
    """One control game's events -> (effects, census). An effect is {"round": T credited, "inject": injection turn,
    "kind", "card", "spec", "source"}. Effects with T >= W are dropped (W unwon = 16); census counts the rest."""
    wd = w if w is not None else W_UNWON
    last_round = max([ev["round"] for ev in events] + [w if w is not None else MAP_H])
    census = {"events": len(events), "self_ignored": 0, "activate": 0, "unmapped": defaultdict(int),
              "dropped_at_or_after_w": 0, "opp_permanent": 0, "game_end": 0}
    ivs = presence_intervals(events)
    rr = role_rounds(ivs, info, last_round)
    eff = []
    seq = 0

    def add(t, kind, card, spec, source):
        nonlocal seq
        eff.append({"round": t, "inject": inject_turn(t, otp), "kind": kind, "card": card, "spec": spec,
                    "source": source, "_seq": seq})
        seq += 1

    # --- the deck-context lock rules over presence intervals (section 3 step 1)
    loop_rounds = [t for t in range(1, last_round + 1)
                   if rr["wave"].get(t, 0) >= 1 and rr["opal"].get(t, 0) >= 1 and rr["grove"].get(t, 0) <= 1]
    loop_starts = set()
    for a, b in runs(loop_rounds):
        hi = MAP_H if b >= last_round else inject_turn(b, otp)
        # S10 (USER 11-28: "Technically for S10 we should be able to exile the haste creatures as well."): the loop
        # exiles at instant speed, so again at the gauntlet's beginning of combat (a haste creature never attacks).
        add(a, "lock_piece", "Parallax Wave + Opalescence",
            "exile:%d-%d:creature:all:at=start+combat" % (inject_turn(a, otp), max(hi, inject_turn(a, otp))),
            "deck:wave_loop")
        loop_starts.add(a)
    land_rounds = [t for t in range(1, last_round + 1)
                   if rr["ee"].get(t, 0) >= 1 and rr["opal"].get(t, 0) >= 1]
    for a, b in runs(land_rounds):
        hi = MAP_H if b >= last_round else inject_turn(b, otp)
        # S11 (USER 11-28: "S11 Yes, the lands should not be able to tap."): a land is a 0/0 creature and dies to the
        # toughness SBA as it enters (not destroy: indestructible does not save it; landfall still triggers).
        add(a, "land_destruction", "Enchanted Evening + Opalescence",
            "zero_toughness:%d-%d:land" % (inject_turn(a, otp), max(hi, inject_turn(a, otp))), "deck:ee_opal_lands")

    # --- per-event effects
    ee_now = 0
    for ev in events:
        card = ev["card"]
        ic = info.get(card, {})
        t = ev["round"]
        tin = inject_turn(t, otp)
        if ev["event"] == "activate":
            census["activate"] += 1
            continue
        if is_game_end(ev):
            census["game_end"] += 1
            continue
        if is_theirs(ev):
            census["opp_permanent"] += 1
            continue
        if ev.get("target") == "self":
            census["self_ignored"] += 1
            if ev["event"] == "enter" and "ee" in roles_of(ic):
                ee_now += 1
            elif ev["event"] == "leave" and "ee" in roles_of(ic):
                ee_now = max(0, ee_now - 1)
            continue
        roles = roles_of(ic)
        if ev["event"] == "leave":
            if "ee" in roles:
                ee_now = max(0, ee_now - 1)
            continue
        if ev["event"] == "enter":
            if "ee" in roles:
                ee_now += 1
            starts = [b for a, b, _c in ivs.get(ev.get("num"), []) if a == t]
            if not starts:
                continue                                # a same-round re-entry: the interval continues
            iv_end = starts[0]
            p = ic.get("params") or {}
            if "wave" in roles:
                if t in loop_starts:
                    continue                            # the loop exiles for good from this round: it subsumes it
                # its own fade counters decide when it leaves; the real game's Wave leaving first ends it (ret=)
                ret = inject_turn(iv_end, otp) if iv_end is not None else None
                if ret is None:
                    add(t, "removal", card, "wave:%d" % tin, "enter:wave")
                elif ret > tin:
                    add(t, "removal", card, "wave:%d:ret=%d" % (tin, ret), "enter:wave")
                continue
            xu = [c for k, c in EXILE_UNTIL_ENTER.items() if p.get(k)]
            if xu:
                ret = inject_turn(iv_end, otp) if iv_end is not None else NEVER
                if ret > tin:
                    add(t, "removal", card, "exile_until:%d:%s:big:ret=%d" % (tin, xu[0], ret), "enter:exile_until")
                continue
            tx = [(k, c) for k, c in TAX_PARAMS.items() if p.get(k)]
            if tx:
                hi = MAP_H if iv_end is None else inject_turn(iv_end, otp) - 1
                if hi >= tin:
                    add(t, "tax", card, "tax:%d-%d:%d:%s" % (tin, hi, _int_param(p, tx[0][0], 1), tx[0][1]),
                        "enter:tax")
                continue
            if not set(ic.get("types") or []) & {"Instant", "Sorcery"}:
                # other permanents: an ETB / static finding of their own maps once at entry; roles only feed rules
                fs_all = event_findings(ic, with_incidental)
                fs = [f for f in fs_all if kind_key(f) not in UNMAPPED]
                m = effect_for_finding(fs[0], card, ic, ev, tin, ee_now > 0) if fs else None
                if m:
                    add(t, m[0], card, m[1], "enter:" + kind_key(fs[0]))
                elif fs_all:
                    census["unmapped"][kind_key((fs or fs_all)[0])] += 1
                continue
        if ev["event"] == "resolve":
            fs = event_findings(ic, with_incidental)
            mapped = None
            for f in fs:
                if kind_key(f) in UNMAPPED:
                    continue
                mapped = effect_for_finding(f, card, ic, ev, tin, ee_now > 0)
                if mapped:
                    add(t, mapped[0], card, mapped[1], "resolve:" + kind_key(f))
                    break
            if not mapped:
                census["unmapped"][kind_key(fs[0]) if fs else "no-finding"] += 1
    eff.sort(key=lambda e: (e["round"], e["_seq"]))
    kept = []
    for e in eff:
        if e["round"] >= wd:
            census["dropped_at_or_after_w"] += 1
            continue
        e.pop("_seq", None)
        kept.append(e)
    census["unmapped"] = dict(census["unmapped"])
    return kept, census


# -------------------------------------------------------------------------------------------------------------------
# Keys (section 3 step 3) and the filtered "without kind X" schedules (section 1)
# -------------------------------------------------------------------------------------------------------------------

def prefix_keys(parity, effects):
    """-> one canonical key per prefix k = 1..n: `<gauntlet parity>|<spec;spec;...>` (injection turns)."""
    out, acc = [], []
    for e in effects:
        acc.append(e["spec"])
        out.append("%s|%s" % (parity, ";".join(acc)))
    return out


def key_spec(key):
    return key.split("|", 1)[1]


def key_parity(key):
    return key.split("|", 1)[0]


def is_wave_alone(spec):
    return any(x.strip().startswith("wave:") for x in spec.split(";"))


def is_fov_ee(e):
    """Force of Vigor (any `destroy up to N artifacts and/or enchantments` card) resolving under our Enchanted
    Evening: the effect whose targets are an S12 arm."""
    return e.get("source") == "resolve:removal/art_ench" and e.get("kind") == "land_destruction"


def arm_policies(effects):
    """The Wave policy arms a schedule needs: every policy when it holds a Wave-alone effect, else none (NO_DIM)."""
    return WAVE_POLICIES if any(is_wave_alone(e["spec"]) for e in effects) else (NO_DIM,)


def fov_arms(effects):
    return FOV_EE_ARMS if any(is_fov_ee(e) for e in effects) else (NO_DIM,)


def arm_ids(effects):
    """Every arm a schedule needs: `<wave policy>/<Force of Vigor target>`, NO_DIM for an absent dimension. The first
    id is the headline order's first (reserve2, lands)."""
    return ["%s/%s" % (w, f) for w in arm_policies(effects) for f in fov_arms(effects)]


def arm_spec(spec, policy):
    """A spec under a Wave policy arm (`greedy` is the engine default: its spec is unchanged)."""
    if policy in (ENGINE_WAVE_DEFAULT, NO_DIM):
        return spec
    return ";".join(x + ":policy=" + policy if x.strip().startswith("wave:") else x for x in spec.split(";"))


def fov_spec(spec, arm):
    """Force of Vigor under EE: each `destroy:T:land:0` part retargeted to the arm's class (`lands` unchanged)."""
    if arm in ("lands", NO_DIM):
        return spec
    out = []
    for x in spec.split(";"):
        p = x.strip().split(":")
        if len(p) == 4 and p[0] == "destroy" and p[2] == "land":
            x = "destroy:%s:%s" % (p[1], FOV_EE_CLASS[arm])
        out.append(x)
    return ";".join(out)


def arm_effects(effects, arm):
    """The schedule under arm `<wave>/<fov>` (a bare Wave policy name is accepted: `<policy>/-`)."""
    w, _, f = arm.partition("/")
    f = f or NO_DIM
    return [dict(e, spec=fov_spec(arm_spec(e["spec"], w), f) if is_fov_ee(e) else arm_spec(e["spec"], w))
            for e in effects]


def project_arm(arm, avail):
    """A full arm id onto the ids a record holds (a game without a Wave or without Force of Vigor under EE)."""
    w, _, f = arm.partition("/")
    for c in (arm, "%s/%s" % (w, NO_DIM), "%s/%s" % (NO_DIM, f), "%s/%s" % (NO_DIM, NO_DIM)):
        if c in avail:
            return c
    raise KeyError(arm)


def candidate_arms(wave=None):
    """The full arm ids a reading chooses among: every Wave policy (wave=None) or one, times every FoV arm."""
    return ["%s/%s" % (w, f) for w in (WAVE_POLICIES if wave is None else (wave,)) for f in FOV_EE_ARMS]


def game_keys(game, without=True):
    """-> {"full": [keys], "without": {kind: [keys]}, "arms": {policy: {"full", "without"}}} for a schedule game.
    "full" / "without" are the default arm's; "arms" holds every Wave policy arm the game needs (the default too)."""
    p = gauntlet_parity(game["otp"])
    arms = {}
    for arm in arm_ids(game["effects"]):
        effs = arm_effects(game["effects"], arm)
        a = {"full": prefix_keys(p, effs), "without": {}}
        if without:
            for k in sorted({e["kind"] for e in effs}):
                a["without"][k] = prefix_keys(p, [e for e in effs if e["kind"] != k])
        arms[arm] = a
    d = arms[next(iter(arms))]
    return {"full": d["full"], "without": d["without"], "arms": arms}


def key_infos(schedules, without=True):
    """Every key any game needs -> {"parity", "inject_first", "inject_last", "t_first", "t_last", "maxw", "parent",
    "consumers"}; maxw = the largest consumer W (unwon = 16), which with T sets the early-stop cap."""
    infos = {}

    def note(keys, effects, w):
        for i, k in enumerate(keys):
            e1, ek = effects[0], effects[i]
            inf = infos.get(k)
            if inf is None:
                inf = infos[k] = {"parity": key_parity(k), "inject_first": e1["inject"], "inject_last": ek["inject"],
                                  "t_first": e1["round"], "t_last": ek["round"], "maxw": 0,
                                  "parent": keys[i - 1] if i else None, "consumers": 0}
            inf["maxw"] = max(inf["maxw"], w if w is not None else W_UNWON)
            inf["consumers"] += 1

    for sch in schedules:
        for g in sch["games"]:
            ks = game_keys(g, without)
            for arm, a in ks["arms"].items():
                effs = arm_effects(g["effects"], arm)
                note(a["full"], effs, g["w"])
                for kind, kk in a["without"].items():
                    note(kk, [e for e in effs if e["kind"] != kind], g["w"])
    return infos


def cell_cap(k_base, info, cap="chain"):
    """The early-stop max_turns of a cell (section 5): min(15, K_s + max over consumers of (W - T)). T = the first
    effect's round ("chain", the default: the chain form's term floor is >= T_1, so the cap is exact for BOTH forms
    S1 prints) or the key's last effect ("prefix": exact for the prefix form only, as the stage-2 doc wrote it)."""
    t = info["t_first"] if cap == "chain" else info["t_last"]
    return min(MAP_H, k_base + info["maxw"] - t)


# -------------------------------------------------------------------------------------------------------------------
# The mapping cache (section 5): logs/control-mode/mapping/<deck>.jsonl, one line per measured cell
# -------------------------------------------------------------------------------------------------------------------

def cell_stamp(table):
    st = table.get("stamp") or {}
    return {k: st.get(k) for k in CELL_STAMP_KEYS}


def stamp_id(stamp):
    return hashlib.sha256(json.dumps(stamp, sort_keys=True).encode()).hexdigest()[:16]


def load_cache(deck, mapping_dir=MAPPING_DIR):
    """-> {(stamp_id, key, gi): best record}. Best = a kill (exact at any cap), else the highest censor_at."""
    path = os.path.join(mapping_dir, deck + ".jsonl")
    out = {}
    if not os.path.exists(path):
        return out
    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            r = json.loads(line)
            k = (stamp_id(r["stamp"]), r["key"], r["gi"])
            old = out.get(k)
            if old is None or better(r, old):
                out[k] = r
    return out


def better(a, b):
    if (a["k_ctrl"] is not None) != (b["k_ctrl"] is not None):
        return a["k_ctrl"] is not None
    return a["censor_at"] > b["censor_at"]


def adequate(rec, cap):
    """A cached cell serves a consumer needing `cap` iff it killed (any cap) or ran at least that far unwon."""
    return rec is not None and (rec["k_ctrl"] is not None or rec["censor_at"] >= cap)


# -------------------------------------------------------------------------------------------------------------------
# Cell classification (section 5 "Which cells are needed")
# -------------------------------------------------------------------------------------------------------------------

def opposite_seeds(table, parity, n=GAUNTLET_SEEDS):
    """The gauntlet games of one parity among gi < n."""
    want = gauntlet_otp(parity)
    return [g for g in table["games"] if g["gi"] < n and bool(g["otp"]) == want]


def classify_cell(key, info, g, cache, sid, infos, cap_mode="chain"):
    """-> (status, value, cap). status: 'screened' (rule 1: the gauntlet killed before the first effect; D = 0),
    'base_unwon' (S2: the undisrupted game never kills; D = 0), 'cached', 'implied' (the parent prefix killed
    before this key's last effect starts, so the game is the parent's), or 'needed'."""
    k = g["k"]
    if k is None:
        return "base_unwon", None, None
    if info["inject_first"] > k:
        return "screened", k, None
    cap = cell_cap(k, info, cap_mode)
    rec = cache.get((sid, key, g["gi"]))
    if adequate(rec, cap):
        return "cached", rec["k_ctrl"], cap
    par = info.get("parent")
    if par is not None:
        st, v, _ = classify_cell(par, infos[par], g, cache, sid, infos, cap_mode)
        if st in ("cached", "implied") and v is not None and v < info["inject_last"]:
            return "implied", v, cap
    return "needed", None, cap


# -------------------------------------------------------------------------------------------------------------------
# Cost (section 6): measured baseline cpu per game when the table has it, else test/suite_cost.json (worst shape)
# -------------------------------------------------------------------------------------------------------------------

def deck_costs(gauntlet, tables):
    """-> {deck: (ms/game at play settings, ms/game at d3 b10, source)}."""
    sc, units = cg.load_cost()
    seeds = cg.regression_seeds()
    out = {}
    for d, e in gauntlet.items():
        hi, _est = cg.play_cost_ms(d, e["budget"], sc, units, seeds)
        t = tables.get(d)
        meas = cg.summary_baseline(t)["ms_per_game"] if t and t.get("cpu_ms") else None
        play = meas or hi or 0.0
        src = "measured" if meas else "suite-max"

        def mu(depth, budget):
            xs = [units.get("%s_regression_d%d_s%d" % (d, depth, s)) for s in seeds.get((d, depth, budget), [])]
            xs = [x for x in xs if x]
            return sum(xs) / len(xs) if xs else None
        u5, u3 = mu(5, e["budget"]), mu(3, 10)
        d3 = play * min(1.0, u3 / u5) if (u5 and u3) else play
        out[d] = (play, d3, src + ("" if (u5 and u3) else ",d3=play"))
    return out


# -------------------------------------------------------------------------------------------------------------------
# Files
# -------------------------------------------------------------------------------------------------------------------

def load_schedules(paths):
    out = []
    for p in paths:
        with open(p) as f:
            s = json.load(f)
        if s.get("format") != SCHED_FORMAT:
            raise SystemExit("%s is not a %s file" % (p, SCHED_FORMAT))
        out.append(s)
    return out


def load_gauntlet_tables(baseline_dir, decks=None, gauntlet=None):
    """The stored baseline tables, restricted to the current gauntlet (a deck that left it has no entry to replay)."""
    tables = cg.load_tables(baseline_dir, decks)
    if gauntlet is not None:
        tables = {d: t for d, t in tables.items() if d in gauntlet}
    if not tables:
        raise SystemExit("no ctrl-baseline-v1 tables in %s" % baseline_dir)
    return tables


def check_stale(tables, gauntlet, allow_stale, mapping_dir=MAPPING_DIR):
    """Refuse a stale baseline (S8). --allow-stale is for VALIDATION runs only and needs its own mapping dir: a
    cell measured against a stale baseline carries a stamp that does not describe the binary that ran it, so it
    must never land in the shared cache."""
    if allow_stale and os.path.abspath(mapping_dir) == os.path.abspath(MAPPING_DIR):
        raise SystemExit("--allow-stale needs a scratch --mapping-dir (never the shared cache %s)" % MAPPING_DIR)
    tree, _dirty = cg.src_tree()
    stale = {}
    for d, t in tables.items():
        why = cg.stale_reasons(t, gauntlet[d], tree) if d in gauntlet else ["not in the gauntlet"]
        if why:
            stale[d] = why
    if stale and not allow_stale:
        raise SystemExit("stale baseline (S8: every cell is keyed on it): %s\n  rebuild it (baseline make/ingest) or "
                         "pass --allow-stale for a validation run" % "; ".join(
                             "%s: %s" % (d, ",".join(w)) for d, w in sorted(stale.items())))
    return stale


# -------------------------------------------------------------------------------------------------------------------
# games make: the control deck's own games (section 3)
# -------------------------------------------------------------------------------------------------------------------

def cmd_games_make(a):
    cards = ccc.load_cards()
    deck_path, name = ccc.deck_file(a.deck)
    info = deck_card_info(a.deck, cards)
    slug = "".join(c.lower() if c.isalnum() else "_" for c in name)
    job = {"name": "%s__ctrl" % slug, "deck": os.path.relpath(str(deck_path), ROOT), "games": a.games,
           "seed": a.seed_base, "game_index": 0, "max_turns": MAP_H}
    prof = os.path.join(os.path.dirname(str(deck_path)), name + ".profile.json")
    if os.path.exists(prof):
        job["profile"] = os.path.relpath(prof, ROOT)
    suite = {v["deck"]: v for v in cg.load_suite().values()}
    row = suite.get(job["deck"])
    if a.budget_ms is not None:
        job["budget_ms"] = a.budget_ms
    elif row:
        job["budget_ms"] = row["budget"]          # its shipped play setting (the regression d5 row's budget)
    if a.depth is not None:
        job["depth"] = a.depth
    lc = log_cards(info)
    if lc:
        job["ctrl_log_cards"] = lc
    os.makedirs(a.dir, exist_ok=True)
    with open(os.path.join(a.dir, "manifest.json"), "w") as f:
        json.dump({"jobs": [job]}, f, indent=1)
    tree, dirty = cg.src_tree()
    with open(os.path.join(a.dir, "meta.json"), "w") as f:
        json.dump({"format": "ctrl-games-run-v1", "deck": os.path.relpath(str(deck_path), ROOT), "name": name,
                   "job": job["name"], "seed_base": a.seed_base, "games": a.games, "src_tree": tree,
                   "src_dirty": dirty, "ctrl_log_cards": lc}, f, indent=1)
    print("%s: %d games, seeds %d + gi, max_turns %d, %d logged cards%s -> %s/manifest.json"
          % (name, a.games, a.seed_base, MAP_H, len(lc), "" if "profile" in job else " (NO play profile)", a.dir))
    print("run: scripts/box_lane.sh --slots 2 -- build/Release/mtg --batch %s/manifest.json --threads 2 "
          "--game-log-dir %s > %s/batch.out 2> %s/batch.err" % (a.dir, a.dir, a.dir, a.dir))


# -------------------------------------------------------------------------------------------------------------------
# schedule
# -------------------------------------------------------------------------------------------------------------------

def build_schedule(deck_path, name, events_by_game, wins, seed_base, with_incidental, cards, job=None, source=""):
    """-> the ctrl-schedule-v1 document. `wins` = {gi: (wt, digest)} of the control job (None: W unknown)."""
    info = deck_card_info(deck_path, cards)
    gis = sorted(set(wins or {}) | {gi for (j, gi) in events_by_game if job is None or j == job})
    games, mism = [], []
    tot = defaultdict(int)
    for gi in gis:
        evs = []
        for (j, g), lst in events_by_game.items():
            if g == gi and (job is None or j == job):
                evs.extend(lst)
        seed = seed_base + gi
        otp = seed % 2 == 0
        line_otp = {bool(ev["otp"]) for ev in evs if "otp" in ev}
        if line_otp and line_otp != {otp}:
            mism.append(gi)
            otp = line_otp.pop() if len(line_otp) == 1 else otp
        wt = (wins or {}).get(gi, (None, ""))[0]
        w = cg.kill_round(wt) if wt is not None else None
        eff, cen = build_effects(evs, otp, w, info, with_incidental)
        for k in ("events", "self_ignored", "activate", "dropped_at_or_after_w", "opp_permanent", "game_end"):
            tot[k] += cen[k]
        for k, v in cen["unmapped"].items():
            tot["unmapped:" + k] += v
        g = {"gi": gi, "seed": seed, "otp": otp, "w": w, "wt": wt,
             "digest": (wins or {}).get(gi, (None, ""))[1], "effects": eff, "census": cen}
        g["keys"] = game_keys(g)["full"]
        games.append(g)
    return {"format": SCHED_FORMAT, "deck": name, "deck_file": os.path.relpath(str(deck_path), ROOT),
            "source": source, "seed_base": seed_base, "with_incidental": with_incidental, "wave_policies": list(WAVE_POLICIES),
            "fov_ee_arms": list(FOV_EE_ARMS),
            "w_known": wins is not None, "otp_mismatch": mism, "census": dict(tot), "games": games}


def cmd_schedule(a):
    cards = ccc.load_cards()
    if a.dir:
        with open(os.path.join(a.dir, "meta.json")) as f:
            meta = json.load(f)
        deck, seed_base, job = meta["deck"], meta["seed_base"], meta["job"]
        log = a.log or os.path.join(a.dir, "batch.err")
        wpath = a.wins or os.path.join(a.dir, job + ".wins")
    else:
        if not (a.log and a.deck):
            raise SystemExit("schedule: give a run dir, or --log and --deck")
        deck, seed_base, job, log, wpath = a.deck, a.seed_base, a.job, a.log, a.wins
    deck_path, name = ccc.deck_file(deck)
    with open(log, errors="replace") as f:
        events = parse_sched(f.read().splitlines())
    wins = cg.read_wins(wpath) if wpath and os.path.exists(wpath) else None
    if wins is None:
        print("WARNING: no .wins for the control games: W unknown, every game treated as unwon (W = %d) for the drop"
              % W_UNWON)
    sch = build_schedule(str(deck_path), name, events, wins, seed_base, a.with_incidental, cards, job,
                         os.path.relpath(log, ROOT) if os.path.isabs(log) else log)
    out = a.out or os.path.join(ROOT, "logs/control-mode/schedule", name.replace(" ", "_") + ".json")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as f:
        json.dump(sch, f, indent=1)
    print(format_schedule(sch))
    print("-> %s" % out)


def format_schedule(sch):
    gs = sch["games"]
    n = len(gs)
    neff = sum(len(g["effects"]) for g in gs)
    keys = {k for g in gs for k in g["keys"]}
    lines = ["schedule: %s, %d control games (%s), %d effects (%.2f / game), %d distinct prefix keys"
             % (sch["deck"], n, "W from .wins" if sch["w_known"] else "W UNKNOWN", neff, neff / n if n else 0,
                len(keys))]
    c = sch["census"]
    lines.append("  events %d: activate %d (census only), target=self %d (ignored), dropped at/after W %d, %s"
                 % (c.get("events", 0), c.get("activate", 0), c.get("self_ignored", 0),
                    c.get("dropped_at_or_after_w", 0),
                    ", ".join("%s %d" % (k, v) for k, v in sorted(c.items()) if k.startswith("unmapped:"))
                    or "unmapped 0"))
    byk = defaultdict(lambda: defaultdict(int))
    for g in gs:
        for e in g["effects"]:
            byk[e["kind"]][e["round"]] += 1
    for k in sorted(byk):
        lines.append("  %-18s by round: %s" % (k, " ".join("r%d=%d" % kv for kv in sorted(byk[k].items()))))
    empty = sum(1 for g in gs if not g["effects"])
    lines.append("  empty schedules: %d / %d" % (empty, n))
    if sch.get("otp_mismatch"):
        lines.append("  V8 WARNING: [ctrl-sched] otp disagrees with seed parity in games %s" % sch["otp_mismatch"])
    for g in gs[:5]:
        lines.append("  gi %d otp=%d W=%s: %s" % (g["gi"], g["otp"], g["w"], "; ".join(
            "T%d(inj %d) %s [%s] %s" % (e["round"], e["inject"], e["kind"], e["card"], e["spec"])
            for e in g["effects"]) or "-"))
    return "\n".join(lines)


# -------------------------------------------------------------------------------------------------------------------
# plan / make
# -------------------------------------------------------------------------------------------------------------------

def key_depth(key, infos):
    n, k = 0, key
    while k is not None:
        n, k = n + 1, infos[k]["parent"]
    return n


def enumerate_cells(schedules, tables, without=True, cap_mode="chain", mapping_dir=MAPPING_DIR, n=GAUNTLET_SEEDS,
                    defer=False):
    """-> (infos, cells {deck: [(key, gi, cap)]}, counts {deck: {status: n}}, implied_bound {deck: n}).

    defer (PARENTS FIRST, opt-in): a needed cell whose parent cell is not measured yet and whose baseline kill is
    before the cell's last injection turn is DEFERRED: once its parent is measured, the cell is either implied
    (the parent killed before the last effect starts, so the game IS the parent's) or needed. Re-running make after
    ingest gives the next pass. A genuine data dependency, so each pass is a barrier; one pass per prefix level."""
    infos = key_infos(schedules, without)
    order = sorted(infos, key=lambda k: (key_depth(k, infos), k))
    cells, counts, bound = defaultdict(list), defaultdict(lambda: defaultdict(int)), defaultdict(int)
    for d, t in sorted(tables.items()):
        cache = load_cache(d, mapping_dir)
        sid = stamp_id(cell_stamp(t))
        by_par = {p: opposite_seeds(t, p, n) for p in ("play", "draw")}
        st_of = {}
        for key in order:
            info = infos[key]
            for g in by_par[info["parity"]]:
                st, _v, cap = classify_cell(key, info, g, cache, sid, infos, cap_mode)
                late = info["parent"] is not None and g["k"] is not None and g["k"] < info["inject_last"]
                if st == "needed" and defer and late and st_of.get((info["parent"], g["gi"])) in ("needed",
                                                                                               "deferred"):
                    st = "deferred"
                st_of[(key, g["gi"])] = st
                counts[d][st] += 1
                if st == "needed":
                    cells[d].append((key, g["gi"], cap))
                    if late:
                        bound[d] += 1       # a parents-first pass could find it implied (K' >= K usually)
    return infos, dict(cells), {d: dict(v) for d, v in counts.items()}, dict(bound)


def cmd_plan(a):
    schedules = load_schedules(a.schedule)
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    tree, _ = cg.src_tree()
    stale = {d: cg.stale_reasons(t, gauntlet[d], tree) for d, t in tables.items() if d in gauntlet}
    stale = {d: w for d, w in stale.items() if w}
    costs = deck_costs(gauntlet, tables)
    # A table with fewer than 20 seeds of a parity (the stage-1 20-seed baseline) is projected to 20 per parity.
    scale = {d: (GAUNTLET_SEEDS // 2) / max(1, min(len(opposite_seeds(t, "play")), len(opposite_seeds(t, "draw"))))
             for d, t in tables.items()}
    rows = []
    for wo, defer in ((False, False), (True, False), (True, True)):
        infos, cells, counts, bound = enumerate_cells(schedules, tables, wo, a.cap, a.mapping_dir, defer=defer)
        play = sum(costs[d][0] * ARM_FACTOR * len(v) * scale[d] for d, v in cells.items()) / 3.6e6
        d3 = sum(costs[d][1] * ARM_FACTOR * len(v) * scale[d] for d, v in cells.items()) / 3.6e6
        counts = {d: {k: v * scale[d] for k, v in c.items()} for d, c in counts.items()}
        cells = {d: [None] * int(round(len(v) * scale[d])) for d, v in cells.items()}
        bound = {d: v * scale[d] for d, v in bound.items()}
        tot = defaultdict(int)
        for c in counts.values():
            for k, v in c.items():
                tot[k] += v
        rows.append((wo, infos, cells, tot, play, d3, bound, counts, defer))
    ng = sum(len(s["games"]) for s in schedules)
    print("plan: %d schedule file(s) (%s), %d control games, gauntlet %d decks (baseline %s)"
          % (len(schedules), ", ".join(s["deck"] for s in schedules), ng, len(tables), a.baseline_dir))
    short = {d: t for d, t in tables.items() if len(opposite_seeds(t, "play")) < GAUNTLET_SEEDS // 2
             or len(opposite_seeds(t, "draw")) < GAUNTLET_SEEDS // 2}
    if short:
        print("  NOTE: %d decks have fewer than %d seeds per parity (the stage-1 20-seed baseline): their cell counts "
              "below are PROJECTED to %d per parity; extend the baseline to %d first"
              % (len(short), GAUNTLET_SEEDS // 2, GAUNTLET_SEEDS // 2, GAUNTLET_SEEDS))
    if stale:
        print("  NOTE: %d baseline tables are STALE (%s): make refuses them; rebuild at HEAD:src first"
              % (len(stale), ", ".join(sorted({w for ws in stale.values() for w in ws}))))
    for wo, infos, cells, tot, play, d3, bound, _, defer in rows:
        n = sum(len(v) for v in cells.values())
        label = ("PASS 1 of a parents-first make (--defer), full + 'without'" if defer else
                 "full schedules + 'without kind X'" if wo else "full schedules only")
        print("\n  %s: %d distinct keys; cells: needed %d, screened %.0f (rule 1), base unwon %.0f (S2), cached %.0f, "
              "implied %.0f%s"
              % (label, len(infos), n, tot.get("screened", 0), tot.get("base_unwon", 0), tot.get("cached", 0),
                 tot.get("implied", 0),
                 ("; deferred %.0f (each later pass replays only those still needed once their parents are in)"
                  % tot.get("deferred", 0)) if defer else
                 "; a parents-first pass could save at most %.0f of them" % sum(bound.values())))
        print("    projected (x%.1f disrupted-game factor): %.2f core-hours at the SHIPPED play settings (S5 default) "
              "= %.2f h wall at %d threads;  d3 b10: %.2f core-hours = %.2f h" % (
                  ARM_FACTOR, play, play / a.threads, a.threads, d3, d3 / a.threads))
    wo, infos, cells, tot, play, d3, bound, counts, _ = rows[1]
    top = sorted(cells.items(), key=lambda kv: -costs[kv[0]][0] * len(kv[1]))[:12]
    print("\n  largest decks (with 'without'): " + ", ".join(
        "%s %d cells %.2f ch" % (d, len(v), costs[d][0] * ARM_FACTOR * len(v) / 3.6e6) for d, v in top))
    # The control games themselves (N_ctrl x c_own, section 6): measured cpu of the control run when it exists.
    for s_ in schedules:
        print("  control games: %s %d games (their own cost is the games-make run's cpu, printed in its batch.out)"
              % (s_["deck"], len(s_["games"])))
    need = [d for d in gauntlet if d not in tables or d in stale or d in short]
    bl_play = sum(costs[d][0] * GAUNTLET_SEEDS * HORIZON_FACTOR for d in need) / 3.6e6
    bl_d3 = sum(costs[d][1] * GAUNTLET_SEEDS * HORIZON_FACTOR for d in need) / 3.6e6
    print("  baseline at %d seeds (to build: %d of %d decks): %.2f core-hours at play settings, %.2f at d3 b10"
          % (GAUNTLET_SEEDS, len(need), len(gauntlet), bl_play, bl_d3))
    print("  cost source per deck: %s" % ", ".join(sorted({c[2] for c in costs.values()})))


def build_manifest(cells, tables, entries, costs, settings="play"):
    """-> (jobs, meta_jobs). ONE job per (gauntlet deck, key, cap) holding every needed gi of that key: the pairing
    contract of the harness (seed = seed_base + lo, game_index = lo, games = hi - lo + 1, skip_games = the gaps), so
    game gi plays seed seed_base + gi exactly as in the baseline. Every deck and key goes into the SAME manifest."""
    jobs, meta_jobs = [], {}
    for d, lst in sorted(cells.items()):
        t = tables[d]
        groups = defaultdict(list)
        for key, gi, cap in lst:
            groups[(key, cap)].append(gi)
        for (key, cap), gis in sorted(groups.items()):
            gis = sorted(gis)
            lo, hi = gis[0], gis[-1]
            name = "%s__%s__c%d" % (d, hashlib.sha1(key.encode()).hexdigest()[:10], cap)
            j = {"name": name, "deck": entries[d]["deck"], "profile": entries[d]["profile"],
                 "games": hi - lo + 1, "seed": t["stamp"]["seed_base"] + lo, "game_index": lo,
                 "budget_ms": t["stamp"]["budget_ms"], "max_turns": cap, "ctrl_inject": key_spec(key),
                 "weight": int(costs.get(d, (0,))[0] * ARM_FACTOR * len(gis))}
            if settings == "d3b10":
                j["depth"], j["budget_ms"] = 3, 10
            skip = sorted(set(range(lo, hi + 1)) - set(gis))
            if skip:
                j["skip_games"] = skip
            jobs.append(j)
            meta_jobs[name] = {"deck": d, "key": key, "cap": cap, "gis": gis, "stamp": cell_stamp(t)}
    return jobs, meta_jobs


def cmd_make(a):
    schedules = load_schedules(a.schedule)
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    check_stale(tables, gauntlet, a.allow_stale, a.mapping_dir)
    # D = K' - K pairs a replay with ITS baseline game, so both must be played at the same settings (S5).
    off = [d for d, t in tables.items()
           if (a.settings == "d3b10") != (t["stamp"].get("depth") == 3 and t["stamp"].get("budget_ms") == 10)]
    if off:
        raise SystemExit("--settings %s does not match the baseline settings of %s: build the baseline with "
                         "`baseline make --settings %s`" % (a.settings, ", ".join(sorted(off)), a.settings))
    infos, cells, counts, _ = enumerate_cells(schedules, tables, not a.no_without, a.cap, a.mapping_dir,
                                              defer=a.defer)
    costs = deck_costs(gauntlet, tables)
    jobs, meta_jobs = build_manifest(cells, tables, gauntlet, costs, a.settings)
    os.makedirs(a.dir, exist_ok=True)
    with open(os.path.join(a.dir, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
    tree, dirty = cg.src_tree()
    with open(os.path.join(a.dir, "meta.json"), "w") as f:
        json.dump({"format": "ctrl-replay-run-v1", "src_tree": tree, "src_dirty": dirty, "settings": a.settings,
                   "baseline_dir": os.path.abspath(a.baseline_dir), "cap": a.cap, "jobs": meta_jobs}, f)
    n = sum(len(v["gis"]) for v in meta_jobs.values())
    nd = sum(c.get("deferred", 0) for c in counts.values())
    print("%d jobs, %d cells, %d gauntlet decks, %d keys -> %s/manifest.json (ONE pooled batch)%s"
          % (len(jobs), n, len(cells), len(infos), a.dir, ("; %d cells deferred to the next pass" % nd) if nd else ""))
    print("run (a BIG run: alone on the box, full concurrency):\n  build/Release/mtg --batch %s/manifest.json "
          "--threads $(nproc) --game-log-dir %s > %s/batch.out 2> %s/batch.err" % (a.dir, a.dir, a.dir, a.dir))


# -------------------------------------------------------------------------------------------------------------------
# ingest / assemble
# -------------------------------------------------------------------------------------------------------------------

def ingest_records(meta, wins_by_job, injects):
    """-> {deck: [cell record]} from a replay run. A cell missing from .wins is left out (an unfinished run)."""
    out = defaultdict(list)
    for name, m in meta["jobs"].items():
        wins = wins_by_job.get(name)
        if wins is None:
            continue
        nparts = len(key_spec(m["key"]).split(";"))
        applied = defaultdict(lambda: defaultdict(int))
        for r in injects.get(name, []):
            if r.get("phase") == "return":
                continue
            applied[r["gi"]][r.get("n", 0)] += int(r.get("applied") or 0)
        for gi in m["gis"]:
            if gi not in wins:
                continue
            wt = wins[gi][0]
            out[m["deck"]].append({"format": CELL_FORMAT, "key": m["key"], "gi": gi,
                                   "seed": m["stamp"]["seed_base"] + gi, "k_ctrl": cg.kill_round(wt, m["cap"]),
                                   "wt": wt, "digest": wins[gi][1], "censor_at": m["cap"],
                                   "applied": [applied[gi][i] for i in range(nparts)], "stamp": m["stamp"]})
    return dict(out)


def cmd_ingest(a):
    with open(os.path.join(a.dir, "meta.json")) as f:
        meta = json.load(f)
    bad = sorted({m["deck"] for m in meta["jobs"].values() if m["stamp"]["src_tree"] != meta["src_tree"]})
    if a.allow_stale and os.path.abspath(a.mapping_dir) == os.path.abspath(MAPPING_DIR):
        raise SystemExit("--allow-stale needs a scratch --mapping-dir (never the shared cache %s)" % MAPPING_DIR)
    if bad and not a.allow_stale:
        raise SystemExit("run src %s differs from the baseline stamp of %s (S8): refusing"
                         % (meta["src_tree"][:12], ", ".join(bad)))
    with open(os.path.join(a.dir, "batch.err"), errors="replace") as f:
        _games, injects, _play = cg.parse_stderr(f.read().splitlines())
    wins = {fn[:-5]: cg.read_wins(os.path.join(a.dir, fn)) for fn in os.listdir(a.dir) if fn.endswith(".wins")}
    recs = ingest_records(meta, wins, injects)
    os.makedirs(a.mapping_dir, exist_ok=True)
    for d, rs in sorted(recs.items()):
        with open(os.path.join(a.mapping_dir, d + ".jsonl"), "a") as f:
            for r in rs:
                f.write(json.dumps(r, sort_keys=True) + "\n")
    n = sum(len(v) for v in recs.values())
    want = sum(len(m["gis"]) for m in meta["jobs"].values())
    print("ingested %d / %d cells into %s (%d decks)%s" % (n, want, a.mapping_dir, len(recs),
                                                         "" if n == want else "  INCOMPLETE run"))


def lookup(key, info, g, cache, sid, infos, cap_mode):
    st, v, _cap = classify_cell(key, info, g, cache, sid, infos, cap_mode)
    if st == "needed":
        raise KeyError(key)
    return st, v


def _kill_rank(v):
    return W_UNWON + 1 if v is None else v      # an unkilled (censored) game is the largest delay


def merge_arms(by_arm):
    """{arm: {deck: [rec]}} -> {deck: [rec]}. With one arm the records are returned as they are; otherwise each
    record carries "arms" {arm: prefix_k} and its prefix_k is the first arm's until select_arms chooses."""
    arms = list(by_arm)
    if len(arms) == 1:
        return by_arm[arms[0]]
    out = {}
    for d in by_arm[arms[0]]:
        out[d] = [dict(r0, arms={a: by_arm[a][d][i]["prefix_k"] for a in arms})
                  for i, r0 in enumerate(by_arm[arms[0]][d])]
    return out


def best_arm(by_policy):
    """Per pair the arm whose full schedule kills latest (ties: the first arm given). Kept for the per-pair reading;
    -> {deck: [rec]} with "arm" set."""
    m = merge_arms(by_policy)
    return {d: [_pick_pair(r, list(by_policy)) for r in recs] for d, recs in m.items()}


def _pick_pair(r, cands):
    if "arms" not in r:
        return r
    av = r["arms"]
    proj = [project_arm(c, av) if "/" in c or c in av else c for c in cands]
    best = max(range(len(proj)), key=lambda i: (_kill_rank(av[proj[i]][-1] if av[proj[i]] else None), -i))
    return dict(r, prefix_k=av[proj[best]], arm=proj[best])


def _datasets(g):
    """-> [(label, {deck: [rec]}, rounds)] of one assembled game: the full schedule and each "without" filter."""
    effs = g.get("effects") or []
    out = [("full", g["gauntlet"], [int(e["round"]) for e in effs])]
    for kind, bd in sorted((g.get("without") or {}).items()):
        out.append(("without:" + kind, bd, [int(e["round"]) for e in effs if e.get("kind") != kind]))
    return out


def select_arms(res, wave=None, scope="matchup", h=None, form=None):
    """The results with every armed record scored on one arm.
    * scope "pair": per (control game, gauntlet seed) pair the arm with the lowest pair score (clairvoyant: an
      UPPER reading; ties go to the first candidate).
    * scope "matchup": per gauntlet deck ONE arm, the one with the lowest mean pair score over that deck's pairs
      (a player who knows the opposing deck picks a plan; chosen on the same 40 seeds, so mildly optimistic).
      Chosen separately for the full schedule and for each "without" filter.
    `wave` fixes the Wave policy (None = choose it too); the Force of Vigor arm is always chosen.
    -> (results, {dataset: {deck: arm}}) (the choice map is empty for scope "pair")."""
    h = cs.check_horizon(h if h is not None else res.get("horizon", cs.DEFAULT_HORIZON))
    form = form or LEAD_FORM
    cands = candidate_arms(wave)
    choice = {}
    if scope == "matchup":
        tot = defaultdict(lambda: defaultdict(float))
        for g in res["games"]:
            w = cs.censor_w(g.get("w"), h)
            for lab, bd, rounds in _datasets(g):
                for d, recs in bd.items():
                    for r in recs:
                        if "arms" not in r:
                            continue
                        memo = {}
                        for c in cands:
                            a = project_arm(c, r["arms"])
                            if a not in memo:
                                memo[a] = cs.pair_score(w, rounds, [cs.delay(r.get("k"), x) for x in r["arms"][a]],
                                                        form)
                            tot[(lab, d)][c] += memo[a]
        for (lab, d), by in tot.items():
            choice.setdefault(lab, {})[d] = min(cands, key=lambda c: (by[c], cands.index(c)))

    def pick(lab, d, r, w, rounds):
        if "arms" not in r:
            return r
        if scope == "pair":
            proj = [project_arm(c, r["arms"]) for c in cands]
            sc = [cs.pair_score(w, rounds, [cs.delay(r.get("k"), x) for x in r["arms"][a]], form) for a in proj]
            a = proj[min(range(len(proj)), key=lambda i: (sc[i], i))]
        else:
            a = project_arm(choice.get(lab, {}).get(d, cands[0]), r["arms"])
        return dict(r, prefix_k=r["arms"][a], arm=a)

    out = dict(res, games=[])
    for g in res["games"]:
        w = cs.censor_w(g.get("w"), h)
        ds = {lab: rounds for lab, _bd, rounds in _datasets(g)}
        ng = dict(g, gauntlet={d: [pick("full", d, r, w, ds["full"]) for r in rs] for d, rs in g["gauntlet"].items()},
                  without={k: {d: [pick("without:" + k, d, r, w, ds["without:" + k]) for r in rs]
                               for d, rs in bd.items()}
                           for k, bd in (g.get("without") or {}).items()})
        out["games"].append(ng)
    return out, choice


def default_arm(res, h=None):
    """The HEADLINE reading: the Wave on reserve2 (USER S9 11-29), Force of Vigor's target arm per matchup."""
    return select_arms(res, HEADLINE_WAVE, "matchup", h)[0]


def assemble(schedules, tables, horizon=None, without=True, cap_mode="chain", mapping_dir=MAPPING_DIR,
             partial=False, n=GAUNTLET_SEEDS):
    """-> the results document control_score.py reads (+ "census"). One results doc per control deck."""
    if len(schedules) != 1:
        raise ValueError("assemble scores one control deck at a time")
    sch = schedules[0]
    infos = key_infos(schedules, without)
    caches = {d: load_cache(d, mapping_dir) for d in tables}
    sids = {d: stamp_id(cell_stamp(t)) for d, t in tables.items()}
    by_par = {d: {p: opposite_seeds(t, p, n) for p in ("play", "draw")} for d, t in tables.items()}
    status = defaultdict(int)
    locks = {"cap": 0, "15": 0}
    missing = 0
    games = []

    def recs_for(keys, par):
        """-> {deck: [{"seed", "gi", "k", "prefix_k"}]} over the opposite-parity seeds, or None (unmeasured)."""
        out = {}
        for d in sorted(tables):
            lst = []
            for gg in by_par[d][par]:
                pk = []
                for key in keys:
                    try:
                        st, v = lookup(key, infos[key], gg, caches[d], sids[d], infos, cap_mode)
                    except KeyError:
                        if not partial:
                            raise SystemExit("cell not measured: %s %s gi %d (run plan / make / ingest)"
                                             % (d, key, gg["gi"]))
                        return None
                    status[st] += 1
                    if st == "cached" and v is None:
                        rec = caches[d][(sids[d], key, gg["gi"])]
                        locks["cap" if rec["censor_at"] < MAP_H else "15"] += 1
                    pk.append(v)
                lst.append({"seed": gg["seed"], "gi": gg["gi"], "k": gg["k"], "prefix_k": pk})
            out[d] = lst
        return out

    for g in sch["games"]:
        par = gauntlet_parity(g["otp"])
        ks = game_keys(g, without)
        per_arm = {}
        for pol, a in ks["arms"].items():
            gl = recs_for(a["full"], par)
            wo = {}
            for kind, kk in a["without"].items():
                if gl is None:
                    break
                r = recs_for(kk, par)
                if r is None:
                    gl = None
                    break
                wo[kind] = r
            if gl is None:
                break
            per_arm[pol] = (gl, wo)
        gl = None if len(per_arm) != len(ks["arms"]) else merge_arms({p: v[0] for p, v in per_arm.items()})
        if gl is not None:
            first = next(iter(per_arm.values()))
            wo = {kind: merge_arms({p: v[1][kind] for p, v in per_arm.items()}) for kind in first[1]}
        if gl is None:
            missing += 1
            continue
        games.append({"game": g["gi"], "seed": g["seed"], "on_the_play": bool(g["otp"]), "w": g["w"],
                      "effects": [{"round": e["round"], "kind": e["kind"], "card": e["card"], "inject": e["inject"],
                                   "spec": e["spec"]} for e in g["effects"]],
                      "gauntlet": gl, "without": wo})
    measured = status.get("cached", 0)
    nd = len(sch["games"])
    stamps = sorted({(t["stamp"].get("src_tree") or "")[:12] for t in tables.values()})
    doc = {"format": RESULTS_FORMAT, "deck": sch["deck"], "horizon": horizon or cs.DEFAULT_HORIZON,
            "games": games,
            "census": {"control_games": nd, "scored_games": len(games), "missing_games": missing,
                       "gauntlet_decks": len(tables),
                       "seeds_per_deck": {p: sorted({len(by_par[d][p]) for d in tables}) for p in ("play", "draw")},
                       "baseline_src": stamps, "cells": dict(status),
                       "locks_at_cap": locks["cap"], "locks_at_15": locks["15"], "measured": measured,
                       "effects_per_game": (sum(len(g["effects"]) for g in sch["games"]) / nd) if nd else 0,
                       "dropped_at_or_after_w": sch["census"].get("dropped_at_or_after_w", 0),
                       "schedule_census": sch["census"], "cap_mode": cap_mode}}
    # Every armed record keeps "arms"; prefix_k is the HEADLINE reading (reserve2, FoV per matchup) so that
    # control_score.py score reads the headline; the report re-selects every reading at its own horizon.
    return default_arm(doc) if games else doc


def cmd_assemble(a):
    schedules = load_schedules(a.schedule)
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    check_stale(tables, gauntlet, a.allow_stale, a.mapping_dir)
    res = assemble(schedules, tables, a.horizon, not a.no_without, a.cap, a.mapping_dir, a.partial)
    with open(a.out, "w") as f:
        json.dump(res, f, indent=1)
    print("%d of %d control games assembled -> %s" % (len(res["games"]), res["census"]["control_games"], a.out))


# -------------------------------------------------------------------------------------------------------------------
# report (section 7)
# -------------------------------------------------------------------------------------------------------------------

# S1 (USER 11-29, via the coordinator): the report LEADS with the chain form and prints the prefix form beside it as
# the conservative reading. S1 itself stays the USER's call.
LEAD_FORM = "chain"


def report_numbers(res, h):
    per = [cs.score_game(g, h, "prefix") for g in res["games"]]
    chain = [cs.score_game(g, h, "chain") for g in res["games"]]
    es = [p["e"] for p in per]
    m, se, _ = cg.mean_se(es)
    rep = cs.score_report(res, h, "prefix")
    rep_c = cs.score_report(res, h, "chain")
    base_k = {}
    for d in rep["per_deck"]:
        ks = [r["k"] if r["k"] is not None else cs.MAP_HORIZON + 1 for g in res["games"] for r in g["gauntlet"][d]]
        base_k[d] = sum(ks) / len(ks) if ks else float("nan")
    ws = [g.get("w") for g in res["games"]]
    se_c = cg.mean_se([c["e"] for c in chain])[1]
    return {"prefix": rep, "chain": rep_c, "se": se, "se_chain": se_c, "base_k": base_k,
            "unwon_15": sum(1 for w in ws if w is None) / len(ws) if ws else 0.0,
            "chain_per_game": [c["e"] for c in chain]}


def truncated(res, upto):
    """The results with each game's schedule cut after its first effect matching `upto(effect)` (games without one
    keep k = 0 only, E = W). Uses the measured prefix cells as they are: a prefix's kill does not depend on later
    effects. V12: how much of E the first Parallax Wave alone buys."""
    out = {"horizon": res.get("horizon"), "games": []}
    for g in res["games"]:
        m = next((i + 1 for i, e in enumerate(g["effects"]) if upto(e)), 0)
        out["games"].append({"game": g["game"], "on_the_play": g["on_the_play"], "w": g["w"],
                             "effects": g["effects"][:m],
                             "gauntlet": {d: [dict(r, prefix_k=r["prefix_k"][:m]) for r in recs]
                                          for d, recs in g["gauntlet"].items()}})
    return out


def format_full_report(res, h, form=LEAD_FORM):
    R = report_numbers(res, h)
    oth = "prefix" if form == "chain" else "chain"
    rep, ro = R[form], R[oth]
    sef = R["se_chain"] if form == "chain" else R["se"]
    seo = R["se"] if form == "chain" else R["se_chain"]

    def f_se(x):
        return "%.3f" % x if x is not None else "n/a"
    c = res.get("census") or {}
    sp = c.get("seeds_per_deck") or {}
    lines = ["control score: %s  (LEAD form=%s, %s beside it; horizon %d, unwon = %d), %d control games"
             % (res.get("deck", "?"), form, oth, h, h + 1, rep["games"]),
             "  gauntlet: %d goldfish decks x %s opposite-parity seeds, baseline stamp %s"
             % (len(rep["per_deck"]), "/".join(str(x) for x in sorted(set(sp.get("play", []) + sp.get("draw", []))))
                or "?", ",".join(c.get("baseline_src") or []) or "?"),
             "  E %.3f +- %s   beside raw W %.3f   (E - W %+.3f)        [form=%s: E %.3f +- %s]"
             % (rep["E"], f_se(sef), rep["W"], rep["E"] - rep["W"], oth, ro["E"], f_se(seo)),
             "  unwon share: %.1f%% at 12, %.1f%% at H=%d, %.1f%% at 15"
             % (100 * rep["unwon_share_12"], 100 * rep["unwon_share_h"], h, 100 * R["unwon_15"]),
             "",
             "  %-28s %7s %7s %8s %9s %9s" % ("gauntlet deck", "E_d", oth[:6], "base K", "race win", "no ctrl")]
    for d in sorted(rep["per_deck"]):
        lines.append("  %-28s %7.3f %7.3f %8.2f %8.1f%% %8.1f%%" % (
            d, rep["per_deck"][d], ro["per_deck"][d], R["base_k"][d], 100 * rep["race"][d], 100 * rep["race_none"][d]))
    allr = cs.mean(rep["race"].values())
    alln = cs.mean(rep["race_none"].values())
    lines.append("  %-28s %7.3f %7.3f %8s %8.1f%% %8.1f%%" % ("(equal-weight mean)", rep["E"], ro["E"], "",
                                                              100 * allr, 100 * alln))
    if rep["e_without"]:
        lines += ["", "  without one effect kind (measured replays of the filtered schedule):"]
        for k in sorted(rep["e_without"]):
            rw = rep["race_without"].get(k) or {}
            share = cs.mean(rw.values()) if rw else float("nan")
            lines.append("    -%-16s E %.3f (%+.3f)   race win %.1f%% (all-deck mean)   [%s: E %.3f (%+.3f)]"
                         % (k, rep["e_without"][k], rep["e_without"][k] - rep["E"], 100 * share, oth,
                            ro["e_without"][k], ro["e_without"][k] - ro["E"]))
    if any(g["effects"] for g in res["games"]):
        t1 = truncated(res, lambda e: True)
        lines += ["", "  E from the FIRST effect alone (terms k <= 1): %.3f   [%s %.3f]"
                  % (cs.score_report(t1, h, form)["E"], oth, cs.score_report(t1, h, oth)["E"])]
        if any("Parallax Wave" in e["card"] for g in res["games"] for e in g["effects"]):
            tw = truncated(res, lambda e: "Parallax Wave" in e["card"])
            lines.append("  E with the terms up to the first Parallax Wave effect (V12): %.3f   [%s %.3f]"
                         % (cs.score_report(tw, h, form)["E"], oth, cs.score_report(tw, h, oth)["E"]))
    byk = defaultdict(lambda: defaultdict(int))
    for g in res["games"]:
        for e in g["effects"]:
            byk[e["kind"]][e["round"]] += 1
    cells = c.get("cells") or {}
    tot = sum(cells.values())
    lines += ["", "  census: %.2f effects / game; dropped at or after W: %d; scored %d of %d control games"
              % (c.get("effects_per_game", 0), c.get("dropped_at_or_after_w", 0), c.get("scored_games", 0),
                 c.get("control_games", 0))]
    for k in sorted(byk):
        lines.append("    %-18s by round: %s" % (k, " ".join("r%d=%d" % kv for kv in sorted(byk[k].items()))))
    if tot:
        lines.append("    cell lookups %d: measured %d, screened %d (rule 1), base unwon %d (S2), implied %d; "
                     "locks among measured: %d at an early-stop cap, %d at 15"
                     % (tot, cells.get("cached", 0), cells.get("screened", 0), cells.get("base_unwon", 0),
                        cells.get("implied", 0), c.get("locks_at_cap", 0), c.get("locks_at_15", 0)))
    return "\n".join(lines)


def arm_readings(res, h):
    """S9 / S12 readings (USER 11-29): (a) reserve2, FoV per matchup (the headline); (b) per matchup, both chosen;
    (c) per pair, clairvoyant (an upper reading); (d) greedy, FoV per matchup (reference). -> dict."""
    out = {}
    for lab, wave, scope in (("a_reserve2", HEADLINE_WAVE, "matchup"), ("b_matchup", None, "matchup"),
                             ("c_pair", None, "pair"), ("d_greedy", ENGINE_WAVE_DEFAULT, "matchup")):
        r, choice = select_arms(res, wave, scope, h)
        rep_p = cs.score_report(r, h, LEAD_FORM)
        rep_c = cs.score_report(r, h, "prefix" if LEAD_FORM == "chain" else "chain")
        es = [cs.score_game(g, h, LEAD_FORM)["e"] for g in r["games"]]
        wave_n, fov_n = defaultdict(int), defaultdict(int)
        npair = nfov = 0
        for g in r["games"]:
            for recs in g["gauntlet"].values():
                for x in recs:
                    if "arm" not in x:
                        continue
                    wpol, _, f = x["arm"].partition("/")
                    if wpol != NO_DIM:
                        wave_n[wpol] += 1
                        npair += 1
                    if f != NO_DIM:
                        fov_n[f] += 1
                        nfov += 1
        full = choice.get("full", {})
        out[lab] = {"E": rep_p["E"], "se": cg.mean_se(es)[1], "E_other": rep_c["E"], "W": rep_p["W"],
                    "per_deck": rep_p["per_deck"], "e_without": rep_p["e_without"],
                    "wave_pairs": dict(wave_n), "wave_pairs_n": npair, "fov_pairs": dict(fov_n), "fov_pairs_n": nfov,
                    "choice_full": full,
                    "decks_by_wave": dict(Counter(c.split("/")[0] for c in full.values())),
                    "decks_by_fov": dict(Counter(c.split("/")[1] for c in full.values()))}
    return out


def format_arm_readings(rd):
    lab = {"a_reserve2": "(a) reserve2 Wave, FoV target per matchup  [HEADLINE]",
           "b_matchup": "(b) per matchup: Wave policy AND FoV target chosen per gauntlet deck (mild selection "
                        "optimism: chosen on the same 40 seeds)",
           "c_pair": "(c) per pair, clairvoyant best arm (an UPPER reading, not a plan a player can follow)",
           "d_greedy": "(d) greedy Wave, FoV target per matchup (reference)"}
    lines = ["", "  Wave policy and Force of Vigor target readings (S9 / S12; USER 11-29):",
             "    CAVEAT: the Wave + Opalescence loop starts at the round both are ours in OUR game, whatever the replay's",
             "    own Wave has spent, so a policy that empties the Wave before Opalescence (greedy, biggest) still gets the",
             "    loop for free. That inflates greedy and the best-of readings (b) and (c) against reserve2 (engine fix owed)."]
    for k in ("a_reserve2", "b_matchup", "c_pair", "d_greedy"):
        x = rd[k]
        lines.append("    %s" % lab[k])
        lines.append("        E %.3f +- %s   [%s %.3f]   (E - W %+.3f)"
                     % (x["E"], "%.3f" % x["se"] if x["se"] is not None else "n/a",
                        "prefix" if LEAD_FORM == "chain" else "chain", x["E_other"], x["E"] - x["W"]))
        if x["wave_pairs_n"]:
            lines.append("        Wave-alone pairs by policy: " + ", ".join(
                "%s %.0f%%" % (p, 100.0 * x["wave_pairs"].get(p, 0) / x["wave_pairs_n"]) for p in WAVE_POLICIES)
                + " (%d pairs)" % x["wave_pairs_n"])
        if x["fov_pairs_n"]:
            lines.append("        FoV-under-EE pairs by target: " + ", ".join(
                "%s %.0f%%" % (p, 100.0 * x["fov_pairs"].get(p, 0) / x["fov_pairs_n"]) for p in FOV_EE_ARMS)
                + " (%d pairs)" % x["fov_pairs_n"])
        if x["choice_full"] and k == "b_matchup":
            lines.append("        decks choosing each Wave policy: " + ", ".join(
                "%s %d" % (p, x["decks_by_wave"].get(p, 0)) for p in WAVE_POLICIES + (NO_DIM,)
                if x["decks_by_wave"].get(p)))
        if x["choice_full"]:
            lines.append("        decks choosing each FoV target: " + ", ".join(
                "%s %d" % (p, x["decks_by_fov"].get(p, 0)) for p in FOV_EE_ARMS + (NO_DIM,)
                if x["decks_by_fov"].get(p)))
    return lines


def cmd_report(a):
    with open(a.results) as f:
        res = json.load(f)
    h = cs.check_horizon(a.horizon if a.horizon is not None else res.get("horizon", cs.DEFAULT_HORIZON))
    head = default_arm(res, h)
    txt = format_full_report(head, h)
    armed = any("arms" in r for g in res["games"] for recs in g["gauntlet"].values() for r in recs)
    rd = arm_readings(res, h) if armed else {}
    if rd:
        txt += "\n" + "\n".join(format_arm_readings(rd))
    print(txt)
    if a.out:
        with open(a.out, "w") as f:
            f.write(txt + "\n")
    if a.json:
        R = report_numbers(head, h)
        with open(a.json, "w") as f:
            json.dump({"deck": res.get("deck"), "horizon": h, "headline": "reserve2 Wave, FoV target per matchup",
                       "lead_form": LEAD_FORM, "E_lead": R[LEAD_FORM]["E"],
                       "E_prefix": R["prefix"]["E"], "se_prefix": R["se"], "W": R["prefix"]["W"],
                       "E_chain": R["chain"]["E"], "se_chain": R["se_chain"],
                       "e_without_chain": R["chain"]["e_without"],
                       "unwon_share_12": R["prefix"]["unwon_share_12"], "unwon_share_15": R["unwon_15"],
                       "per_deck": R["prefix"]["per_deck"], "per_deck_chain": R["chain"]["per_deck"],
                       "base_k": R["base_k"], "race": R["prefix"]["race"], "race_none": R["prefix"]["race_none"],
                       "e_without": R["prefix"]["e_without"], "readings": rd, "census": res.get("census")},
                      f, indent=1)


# -------------------------------------------------------------------------------------------------------------------
# baseline (40 seeds; control_gauntlet.py's route) and the V10 determinism check
# -------------------------------------------------------------------------------------------------------------------

def cmd_baseline_make(a):
    ns = argparse.Namespace(dir=a.dir, games=a.games, games_for="", decks=a.decks, exclude=a.exclude, identity="",
                            max_wall_hours=0.0, threads=a.threads, horizon_factor=HORIZON_FACTOR)
    cg.cmd_baseline_make(ns)
    if a.settings == "d3b10":
        p = os.path.join(a.dir, "manifest.json")
        with open(p) as f:
            man = json.load(f)
        for j in man["jobs"]:
            j["depth"], j["budget_ms"] = 3, 10
        with open(p, "w") as f:
            json.dump(man, f, indent=1)
        print("settings d3 b10 (S5 lever): every job pinned to depth 3, budget 10 ms")
    print("run (a BIG run: alone on the box): build/Release/mtg --batch %s/manifest.json --threads $(nproc) "
          "--game-log-dir %s > %s/batch.out 2> %s/batch.err" % (a.dir, a.dir, a.dir, a.dir))


def determinism_check(new_tables, old_tables):
    """V10: per deck, the gis both tables hold -> (same, compared, [changed gi])."""
    out = {}
    for d, t in sorted(new_tables.items()):
        o = old_tables.get(d)
        if not o:
            continue
        od = {g["gi"]: g["digest"] for g in o["games"]}
        same, n, changed = 0, 0, []
        for g in t["games"]:
            if g["gi"] in od:
                n += 1
                if od[g["gi"]] == g["digest"]:
                    same += 1
                else:
                    changed.append(g["gi"])
        out[d] = (same, n, changed)
    return out


def cmd_baseline_ingest(a):
    ns = argparse.Namespace(dir=a.dir, out=a.out)
    cg.cmd_baseline_ingest(ns)
    if a.compare and os.path.isdir(a.compare):
        new, old = cg.load_tables(a.out), cg.load_tables(a.compare)
        res = determinism_check(new, old)
        same = sum(v[0] for v in res.values())
        n = sum(v[1] for v in res.values())
        lines = ["V10 determinism: %s vs %s: %d / %d shared per-game digests identical (%d decks)"
                 % (a.out, a.compare, same, n, len(res))]
        for d, (s, k, ch) in sorted(res.items()):
            if ch:
                lines.append("  %s: %d / %d, changed gi %s" % (d, s, k, ch))
        txt = "\n".join(lines) + "\n"
        with open(os.path.join(a.out, "v10-determinism.txt"), "w") as f:
            f.write(txt)
        print(txt, end="")


# -------------------------------------------------------------------------------------------------------------------

def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = p.add_subparsers(dest="cmd", required=True)

    gm = sp.add_parser("games")
    gms = gm.add_subparsers(dest="sub", required=True)
    g1 = gms.add_parser("make")
    g1.add_argument("dir")
    g1.add_argument("--deck", required=True)
    g1.add_argument("--games", type=int, default=200)
    g1.add_argument("--seed-base", type=int, default=CTRL_SEED_BASE)
    g1.add_argument("--depth", type=int, default=None)
    g1.add_argument("--budget-ms", type=int, default=None)

    s = sp.add_parser("schedule")
    s.add_argument("dir", nargs="?", default="")
    s.add_argument("--log", default="")
    s.add_argument("--deck", default="")
    s.add_argument("--wins", default="")
    s.add_argument("--job", default=None)
    s.add_argument("--seed-base", type=int, default=CTRL_SEED_BASE)
    s.add_argument("--out", default="")
    s.add_argument("--with-incidental", action="store_true")

    def common(x):
        x.add_argument("--schedule", nargs="+", required=True)
        x.add_argument("--baseline-dir", default=BASELINE40)
        x.add_argument("--decks", default="")
        x.add_argument("--mapping-dir", default=MAPPING_DIR)
        x.add_argument("--cap", choices=("chain", "prefix"), default="chain")

    pl = sp.add_parser("plan")
    common(pl)
    pl.add_argument("--threads", type=int, default=len(os.sched_getaffinity(0)))
    mk = sp.add_parser("make")
    mk.add_argument("dir")
    common(mk)
    mk.add_argument("--settings", choices=("play", "d3b10"), default="play")
    mk.add_argument("--no-without", action="store_true")
    mk.add_argument("--allow-stale", action="store_true")
    mk.add_argument("--defer", action="store_true", help="parents first: leave out cells a measured parent may imply; "
                    "re-run make after ingest for the next pass")
    ig = sp.add_parser("ingest")
    ig.add_argument("dir")
    ig.add_argument("--mapping-dir", default=MAPPING_DIR)
    ig.add_argument("--allow-stale", action="store_true")
    asm = sp.add_parser("assemble")
    common(asm)
    asm.add_argument("--out", required=True)
    asm.add_argument("--horizon", type=int, default=None)
    asm.add_argument("--no-without", action="store_true")
    asm.add_argument("--allow-stale", action="store_true")
    asm.add_argument("--partial", action="store_true", help="skip control games with unmeasured cells")
    rp = sp.add_parser("report")
    rp.add_argument("results")
    rp.add_argument("--horizon", type=int, default=None)
    rp.add_argument("--out", default="")
    rp.add_argument("--json", default="", help="also write the numbers (headline + the S9/S12 readings) as JSON")

    b = sp.add_parser("baseline")
    bs = b.add_subparsers(dest="sub", required=True)
    bm = bs.add_parser("make")
    bm.add_argument("dir")
    bm.add_argument("--games", type=int, default=GAUNTLET_SEEDS)
    bm.add_argument("--decks", default="")
    bm.add_argument("--exclude", default="")
    bm.add_argument("--threads", type=int, default=len(os.sched_getaffinity(0)))
    bm.add_argument("--settings", choices=("play", "d3b10"), default="play")
    bi = bs.add_parser("ingest")
    bi.add_argument("dir")
    bi.add_argument("--out", default=BASELINE40)
    bi.add_argument("--compare", default=BASELINE20)

    a = p.parse_args(argv)
    if a.cmd == "games":
        return cmd_games_make(a)
    if a.cmd == "schedule":
        return cmd_schedule(a)
    if a.cmd == "plan":
        return cmd_plan(a)
    if a.cmd == "make":
        return cmd_make(a)
    if a.cmd == "ingest":
        return cmd_ingest(a)
    if a.cmd == "assemble":
        return cmd_assemble(a)
    if a.cmd == "report":
        return cmd_report(a)
    if a.cmd == "baseline":
        return {"make": cmd_baseline_make, "ingest": cmd_baseline_ingest}[a.sub](a)


if __name__ == "__main__":
    sys.exit(main())
