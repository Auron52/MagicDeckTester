#!/usr/bin/env python3
"""Unit checks for test/viewer_protocol_check.py's side-channel reconstruction (no engine needed).

1. CAST-AND-TAPPED (Angels/claude_s5_gi4): a mana rock the line cast from hand and then tapped is a
   payment tap and must be pinned with the lands; a land that arrives tapped from the LIBRARY (a
   fetch -- an ETB state, not a payment) must not be.
2. ORDINAL REMAP (StompySurprise/v1-arborelf-worldspine4/claude_s11_gi10): ordinal-keyed pins
   (--tap-pref, --cast-order) follow the REPLAY's numbering once a recorded frame comes back without
   an ordinal, instead of addressing frames by the recording's stale numbers.
Run: python3 test/viewer_protocol_check_unit.py   (exit 1 on failure)
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import viewer_protocol_check as v

fails = []


def chk(ok, msg):
    print(("  ok: " if ok else "  FAIL: ") + msg)
    if not ok:
        fails.append(msg)


def bf(*cards):
    return [{"name": n, "idx": i, "num": num, **({"tapped": True} if t else {})}
            for i, (n, num, t) in enumerate(cards)]


def frame(turn, ordinal, battlefield, hand=(), phase="pre_main", chosen=-1, cast_order=None):
    d = {"chosen": chosen, "decision": {"type": "main_phase", "turn": turn, "phase": phase,
                                        "main_ordinal": ordinal,
                                        "me": {"battlefield": battlefield,
                                               "hand": [{"num": n, "name": nm} for nm, n in hand]}}}
    if cast_order:
        d["cast_order"] = cast_order
    return d


# 1. cast-and-tapped
before = bf(("Plains", 22, False), ("Plains", 34, False), ("Seraph Sanctuary", 50, False))
after = bf(("Plains", 22, True), ("Plains", 34, True), ("Seraph Sanctuary", 50, True),
           ("Sol Ring", 54, True), ("Evolving Wilds land", 77, True))
decs = [frame(4, 5, before, hand=[("Sol Ring", 54), ("Youthful Valkyrie", 60)], chosen=3),
        frame(4, 6, after)]
tp = v.recorded_tap_prefs(decs)
chk(tp == {(4, "pre_main", 5): [22, 34, 50, 54]},
    f"the cast-and-tapped rock is pinned with the lands; the library arrival is not ({tp})")

# 2. ordinal remap: recorded ordinals 7 (now ordinal-less), 8 and 11 with pins
b0 = bf(("Forest", 25, False), ("Wirewood Lodge", 52, False))
b1 = bf(("Forest", 25, True), ("Wirewood Lodge", 52, False))
decs = [frame(5, 8, b0, chosen=1, cast_order=["A", "B"]), frame(5, 9, b1),
        frame(6, 11, b0, chosen=2), frame(6, 12, b1)]
plain = v.side_channel_args(decs)
chk("--tap-pref" in plain and "5:pre:8:25" in plain[plain.index("--tap-pref") + 1]
    and "--cast-order" in plain and plain[plain.index("--cast-order") + 1] == "8:A|B",
    f"without a map the keys are the recorded ordinals ({plain})")
om = v.OrdinalMap()
om.learn(6, 6)
om.learn(7, None)                 # a recorded frame the engine now shows WITHOUT an ordinal
chk(om(8) == 7 and om(11) == 10, f"later ordinals shift down by one ({om(8)}, {om(11)})")
moved = om.learn(8, 7)
chk(moved, "learning a non-identity mapping asks for a rebuild")
side = v.side_channel_args(decs, ordmap=om)
tps = side[side.index("--tap-pref") + 1]
chk("5:pre:7:25" in tps and "6:pre:10:25" in tps and ":8:" not in tps and ":11:" not in tps,
    f"--tap-pref keys follow the replay's numbering ({tps})")
chk(side[side.index("--cast-order") + 1] == "7:A|B", f"--cast-order keys too ({side})")
idm = v.OrdinalMap()
chk(not idm.learn(3, 3) and idm(9) == 9, "an identity alignment changes nothing")

# 3. find_plan: a per-copy target label (" #1") added after the recording must not drop the match
#    to the order-insensitive tier, and that tier must keep the recorded CAST ORDER
#    (Mirrorwing_Dragon/v1-twinflame-anger/claude_s29_gi28 T4).
def plan(i, casts, summary):
    return {"index": i, "summary": summary, "land": None, "casts": casts,
            "actions": [{"card": c} for c in casts]}
rec = plan(11, ["Ignoble Hierarch", "Expedite"],
           "land=none; cast: Ignoble Hierarch, Expedite → Zada, Hedron Grinder")
now = [plan(17, ["Expedite", "Ignoble Hierarch"],
            "land=none; cast: Expedite → Zada, Hedron Grinder #1, Ignoble Hierarch"),
       plan(18, ["Ignoble Hierarch", "Expedite"],
            "land=none; cast: Ignoble Hierarch, Expedite → Zada, Hedron Grinder #1")]
chk(v.find_plan(rec, now, recorded_index=11) == 1, "the copy-labelled summary matches in the recorded order")
now2 = [dict(now[0], summary="land=none; cast: X"), dict(now[1], summary="land=none; cast: Y")]
chk(v.find_plan(rec, now2, recorded_index=11) == 1, "the (land, casts) tier keeps the recorded cast order")
chk(v._strip_copy_labels("land=none; cast: blink #0") == "land=none; cast: blink #0",
    "a legacy 'blink #0' spawn reference is not a copy label")

# 4. engine_default on a FLAGS frame answers flag by flag, never the index as every flag.
sf = {"type": "target", "random_damage": True, "heuristic_default": 1,
      "legal_targets": [{"kind": "player", "index": -1}, {"kind": "permanent", "index": 3},
                        {"kind": "permanent", "index": 5}],
      "options": [{"targets": [{"kind": "player", "index": -1}]},
                  {"targets": [{"kind": "player", "index": -1}, {"kind": "permanent", "index": 5}]}]}
chk([v.engine_default(sf, i)[0] for i in range(3)] == [1, 0, 1], "Soulfire's default = options[hd] as flags")
dr = {"type": "sac_tutor", "max_puts": 2, "ai_set": [1], "candidates": [{"name": "A"}, {"name": "B"}]}
chk([v.engine_default(dr, i)[0] for i in range(2)] == [0, 1], "a put-any-subset default = ai_set as flags")
chk(v.engine_flags({"type": "target", "heuristic_default": 2}) is None, "an ordinary target is an index")

# 5. A recorded Jitte answer rides --jitte, never --choices; -1 ("spend as they arrive") survives.
jd = [{"decision": {"type": "jitte", "turn": 6, "max_count": 2, "mid_step": True}, "chosen": -1},
      {"decision": {"type": "jitte", "turn": 7, "max_count": 4, "mid_step": True}, "chosen": 1}]
chk(v.side_channel_args(jd) == ["--jitte", "6:-1,7:1"], "jitte frames rebuild --jitte, -1 kept")
chk(v.flatten_choices(jd) == [], "a jitte answer takes no --choices slot")

# 6. Grim Lavamancer's graveyard-cost prompt publishes indices 1..N; 0 is decline.
#    The replay must not turn a recorded index 1 into list position 0, which declines the
#    activation and moves Midrange Burn seed 1 from a turn-4 win to turn 5.
recorded = [{"index": 1, "name": "Chain Lightning"}, {"index": 2, "name": "Rift Bolt"}]
chk(v.remap_candidate_index(1, recorded, recorded) == 1,
    "a one-based candidate keeps index 1 when its name is still there")
reordered = [{"index": 1, "name": "Rift Bolt"}, {"index": 2, "name": "Chain Lightning"}]
chk(v.remap_candidate_index(1, recorded, reordered) == 2,
    "a reordered candidate maps to its published index, not its list position")
chk(v.remap_candidate_index(0, recorded, reordered) == 0,
    "the reserved decline index remains 0")

# 7. LEGACY BUYBACK PINS (Buyback s1_gi0 / s2_gi1, recorded before aaf229673). A `cast=<card>` step from a
#    pin whose committed plan BOUGHT BACK that cast gains `+buyback` (the current engine refuses the bare step
#    for a bought-back cast); the k-th token pairs with the k-th action of the card; a pin that already says
#    `+buyback`, or whose plan bought nothing back, is untouched.
wp = {"index": 6, "actions": [{"card": "Birds of Paradise"},
                              {"card": "Whispers of the Muse", "tutor_target": "buyback:mana"}]}
chk(v.legacy_buyback_cast_order(["**", "cast=Birds of Paradise", "cast=Whispers of the Muse"], wp)
    == ["**", "cast=Birds of Paradise", "cast=Whispers of the Muse+buyback"],
    "a legacy bought-back step gains +buyback; the plain cast beside it does not")
two = {"actions": [{"card": "Whispers of the Muse"}, {"card": "Whispers of the Muse", "tutor_target": "buyback:mana"}]}
chk(v.legacy_buyback_cast_order(["**", "cast=Whispers of the Muse", "cast=Whispers of the Muse"], two)
    == ["**", "cast=Whispers of the Muse", "cast=Whispers of the Muse+buyback"],
    "two casts of one card pair with the plan's actions in order")
new = ["**", "cast=Sprout Swarm+buyback", "need=G"]
chk(v.legacy_buyback_cast_order(new, {"actions": [{"card": "Sprout Swarm", "tutor_target": "buyback:mana"}]}) == new,
    "a post-aaf229673 pin (already +buyback) is untouched")
plain = ["**", "cast=Sprout Swarm", "need=G"]
chk(v.legacy_buyback_cast_order(plain, {"actions": [{"card": "Sprout Swarm"}]}) == plain,
    "a pin whose plan bought nothing back is untouched")
sd = [{"chosen": 6, "cast_order": ["**", "cast=Birds of Paradise", "cast=Whispers of the Muse"],
       "decision": {"type": "main_phase", "turn": 6, "main_ordinal": 10, "plans": [wp], "me": {}}}]
sca = v.side_channel_args(sd)
chk(sca[sca.index("--cast-order") + 1] == "10:**|cast=Birds of Paradise|cast=Whispers of the Muse+buyback",
    f"side_channel_args rebuilds the legacy pin with +buyback ({sca})")

# 8. CONVOKE COUNT (aaf229673 renamed the convoke arm's summary). A recorded 1-body arm re-anchors to the
#    current 1-body arm, not the 0-body twin the (land, casts) tier also returns.
rec = {"summary": "land=none; cast: Sprout Swarm (convoke: choose exact creature at cast) → buyback:mana",
       "land": None, "casts": ["Sprout Swarm"],
       "actions": [{"card": "Sprout Swarm", "convoke": {"pip": 1, "other": 0}, "tutor_target": "buyback:mana"}]}
cur = [{"summary": "land=none; cast: Sprout Swarm → buyback:mana", "land": None, "casts": ["Sprout Swarm"],
        "actions": [{"card": "Sprout Swarm", "tutor_target": "buyback:mana"}]},
       {"summary": "land=none; cast: Sprout Swarm (convoke: 1/1 Saproling Token) → buyback:mana", "land": None,
        "casts": ["Sprout Swarm"],
        "actions": [{"card": "Sprout Swarm", "convoke": {"pip": 1, "other": 0}, "tutor_target": "buyback:mana"}]}]
chk(v.find_plan(rec, cur, recorded_index=0) == 1, "the recorded convoke count picks the 1-body arm")
chk(v.find_plan(cur[0], cur, recorded_index=1) == 0, "a recorded 0-body cast keeps the 0-body arm")
chk(bool(v._CONVOKE_BODY_SRC.search("Sprout Swarm (convoke green #1)"))
    and not v._CONVOKE_BODY_SRC.search("Brainstorm (put back: top)"), "the dead convoke-body frame is recognised")

print("FAIL (%d)" % len(fails) if fails else "PASS")
sys.exit(1 if fails else 0)
