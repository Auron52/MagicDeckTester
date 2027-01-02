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
import contextlib, copy, io, json, os, sys, tempfile, threading
from types import SimpleNamespace
from unittest.mock import patch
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

# 9. A small replay cap can hide a recorded action without changing game state.
#    Exercise the real intent walker: observe the truncation before its early
#    enum-gap return, and preserve it when the name-pin attempt is also missing.
with tempfile.TemporaryDirectory() as scratch:
    refpath = os.path.join(scratch, "claude_s1_gi0.json")
    chosen_plan = plan(3, ["Lightning Bolt"], "land=none; cast: Lightning Bolt → opponent")
    decision = {"decision_index": 0, "type": "main_phase", "turn": 3,
                "phase": "pre_main", "main_ordinal": 2,
                "me": {"life": 20, "battlefield": [], "hand": [{"num": 1, "name": "Lightning Bolt"}]},
                "opponent": {"life": 3, "battlefield": []}, "plans": [chosen_plan]}
    ref = {"seed": 1, "game_index": 0, "won": True, "win_turn": 3,
           "decisions": [{"chosen": 3, "decision": decision}]}
    with open(refpath, "w") as f:
        json.dump(ref, f)
    narrow = dict(decision, plans=[], plans_truncated={"dropped_names": "Lightning Bolt"})
    pinned = dict(decision, plans=[])

    class Session:
        def __init__(self, dec):
            self.dec = dec
        def replay(self, *a, **kw):
            return 70, "<<<CLAUDE_DECISION>>>\n" + json.dumps(self.dec) + "\n<<<END_DECISION>>>"
        def close(self):
            pass

    deckkey = os.path.dirname(os.path.relpath(refpath, "references"))
    with patch.dict(v.DECKS, {deckkey: ("unused.cod", "unused.profile.json")}), \
            patch.object(v, "_ReplaySession", side_effect=[Session(narrow), Session(pinned)]):
        evidence = {}
        missing_result = v.check_reference(refpath, metadata=evidence)
    chk(missing_result[:2] == (True, "unresolvable") and evidence.get("truncated"),
        "a missing recorded action retains observed truncation across the failed name-pin retry")
    chk("not the plan-space bound" not in missing_result[2],
        "a failed name pin does not falsely certify an enumeration gap")

    stream = {"valve": "65536", "resolved": [17, 0], "frames": [{"prefix_len": 0}],
              "deck": "fixture.cod", "prof": "fixture.profile.json", "seed": 1, "gi": 0}
    v.DECKS[deckkey] = ("fixture.cod", "fixture.profile.json")
    def payload(path=refpath):
        return {"path": path, "valve": "65536", "result": [True, "ok", "replay won=True win_turn=3"],
                "terminal": {"won": True, "win_turn": 3}, "collect": copy.deepcopy(stream),
                "stats": {"steps": 4, "fallbacks": 1}, "returncode": 0}

    for kind in ("unresolvable", "play", "board-diverged"):
        resolved = {"valve": "8192", "resolved": [3]}
        with patch.object(v, "_normal_cap_retry", return_value=payload()) as retry:
            r = v._retry_truncated_failure(refpath, (True, kind, "reduced failure"),
                                           {"truncated": True}, resolved)
        chk(r[:2] == (True, "repaired") and retry.call_count == 1 and resolved == stream,
            f"truncated {kind} reproduces the exact outcome and returns the actual65536 stream")

    for result, meta in [((True, "play", "real drift"), {}),
                         ((False, "engine", "error"), {"truncated": True}),
                         ((True, "shuffle-dead", "different draw"), {"truncated": True}),
                         ((True, "ok", "already reproduced"), {"truncated": True})]:
        with patch.object(v, "_normal_cap_retry") as retry:
            r = v._retry_truncated_failure(refpath, result, meta)
        chk(r == result and not retry.called, f"{result[1]} without eligible truncated failure is not retried")

    for bad in (dict(payload(), terminal={"won": True, "win_turn": 4}),
                dict(payload(), result=[True, "play", "later win"]),
                dict(payload(), collect={"valve": "8192", "resolved": [3]}),
                dict(payload(), path="different-reference.json")):
        original = (True, "play", "must remain red")
        with patch.object(v, "_normal_cap_retry", return_value=bad):
            r = v._retry_truncated_failure(refpath, original, {"truncated": True})
        chk(r[:2] == original[:2] and "still gating" in r[2],
            "a changed outcome, drift, wrong stream cap or reference cannot be promoted")
    for key, wrong in (("seed", 2), ("gi", 1), ("deck", "other.cod"), ("prof", "other.profile.json")):
        bad = payload(); bad["collect"][key] = wrong
        with patch.object(v, "_normal_cap_retry", return_value=bad):
            r = v._retry_truncated_failure(refpath, (True, "play", "must remain red"), {"truncated": True})
        chk(r[:2] == (True, "play"), f"a retry for a different {key} cannot be promoted")
    with patch.object(v, "VALVE_POSITIONS", "8192.0"), \
            patch.object(v, "_normal_cap_retry", return_value=payload()):
        r = v._retry_truncated_failure(refpath, (True, "play", "reduced failure"), {"truncated": True})
    chk(r[:2] == (True, "repaired"), "a decimal replay position bound remains supported")
    before_stats = {key: v._replay_stats[key] for key in ("steps", "fallbacks")}
    bad = dict(payload(), result=[True, "play", "later win"], returncode=1)
    with patch.object(v, "_normal_cap_retry", return_value=bad):
        r = v._retry_truncated_failure(refpath, (True, "play", "must remain red"), {"truncated": True})
    chk(r[:2] == (True, "play") and all(v._replay_stats[key] == before_stats[key] + bad['stats'][key]
                                      for key in before_stats),
        "a failed retry remains red while its attempted steps and fallbacks are counted")
    def completed_child(path, collect=None, metadata=None):
        collect.update(stream); metadata['terminal'] = {'won': True, 'win_turn': 3}
        return True, 'ok', 'same recorded line/outcome'
    child_output = io.StringIO()
    with patch.object(v, 'VALVE_POSITIONS', '65536'), patch.object(v, 'AS_CAP_MB', 4096), \
            patch.object(v, 'check_reference', side_effect=completed_child), \
            patch.object(v, '_replay_stats', v.collections.Counter(steps=4)), \
            contextlib.redirect_stdout(child_output):
        child_rc = v._emit_normal_cap_retry(refpath)
    envelope = json.loads(child_output.getvalue())
    chk(child_rc == 0 and envelope['stats'] == {'steps': 4, 'fallbacks': 0},
        'the real child envelope publishes a zero fallback counter even when Counter omitted its key')
    envelope['returncode'] = child_rc
    with patch.object(v, '_normal_cap_retry', return_value=envelope):
        r = v._retry_truncated_failure(refpath, (True, 'play', 'reduced failure'), {'truncated': True})
    chk(r[:2] == (True, 'repaired'), 'an actual child envelope with zero fallbacks passes the parent boundary')
    for process in (SimpleNamespace(returncode=-9, stdout="", stderr="memory limit"),
                    SimpleNamespace(returncode=0, stdout="not json", stderr=""),
                    SimpleNamespace(returncode=0, stdout="[]", stderr="")):
        with patch.object(v.subprocess, "run", return_value=process), patch.object(v, "_jobserver_fd", return_value=None):
            r = v._retry_truncated_failure(refpath, (True, "play", "must remain red"), {"truncated": True})
        chk(r[:2] == (True, "play") and "still gating" in r[2],
            "a killed, malformed or incomplete isolated parser remains a strict failure")

    # The resolved-stream consumer must take the same successful fallback as
    # strict CLI output, or /api/validate would replay indices at the wrong cap.
    def reduced(path, collect=None, metadata=None):
        collect.update(valve="8192", resolved=[3]); metadata["truncated"] = True
        return True, "play", "reduced failure"
    output = io.StringIO()
    with patch.object(v, "check_reference", side_effect=reduced), \
            patch.object(v, "_normal_cap_retry", return_value=payload()), contextlib.redirect_stdout(output):
        v.emit_resolved([refpath])
    emitted = json.loads(output.getvalue())
    chk(emitted["kind"] == "repaired" and emitted["valve"] == "65536" and emitted["resolved"] == [17, 0],
        "--emit-resolved shares the retry and publishes its successful stream/cap")

    # Real pool scheduling, synthetic verdicts: no larger parser may start while
    # even one ordinary worker is still active; fallbacks run one at a time.
    paths = [refpath, os.path.join(scratch, "claude_s2_gi1.json")]
    with open(paths[1], "w") as f:
        json.dump(ref, f)
    completed, retry_events, guard = set(), [], threading.Lock()
    def timed(path):
        with guard:
            completed.add(path)
        return (True, "play", "reduced failure"), .01, {"truncated": True}
    def normal(path):
        chk(completed == set(paths), "normal-cap retry begins after the whole ordinary pool drains")
        retry_events.append(path)
        return payload(path)
    with patch.object(v.glob, "glob", return_value=paths), \
            patch.object(v, "_superseded_suboptimal", return_value=False), \
            patch.object(v, "_timed_check", side_effect=timed), \
            patch.object(v, "_normal_cap_retry", side_effect=normal), \
            patch.object(v, "_load_ref_times", return_value={}), patch.object(v, "_save_ref_times"), \
            patch.object(sys, "argv", ["viewer_protocol_check.py", "--strict", "--threads", "2"]), \
            contextlib.redirect_stdout(io.StringIO()):
        rc = v.main()
    chk(rc == 0 and retry_events == paths, "two truncated failures retry serially after pool completion")

# A multikicked pick keeps its recorded COUNT when the menu also offers another count and the unkicked twin.
def _mk(count):
    act = {"card": "Joraga Warcaller"}
    label = "Joraga Warcaller"
    if count:
        act.update(kicked=True, verb="kick", kick_count=count)
        label += f" (kicked x{count})"
    return {"summary": f"land=none; cast: Llanowar Elves, {label}", "land": None,
            "casts": ["Llanowar Elves", "Joraga Warcaller"],
            "actions": [{"card": "Llanowar Elves"}, act]}
# Every cast states its kicked bit in menus that offer a kick, so the unkicked twin differs by that bit.
_menu = [_mk(7), _mk(6), _mk(0), _mk(5)]
_menu[2]["actions"][1]["kicked"] = False
chk(v.find_plan(_mk(6), _menu) == 1, "a recorded kick x6 is not re-anchored to x7")
chk(v.find_plan(_mk(5), _menu) == 3, "a recorded kick x5 is found behind larger kicks")
_old = _mk(6); del _old["actions"][1]["kick_count"]
chk(v.find_plan(_old, _menu) is not None, "a recording from before kick_count still matches")

print("FAIL (%d)" % len(fails) if fails else "PASS")
sys.exit(1 if fails else 0)
