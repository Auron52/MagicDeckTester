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
        on the baseline stamp, whose src tree must be the cache's FREEZE (freeze.json; never HEAD; S8 as ruled).
  freeze --binary B --src-tree T | refresh --version vN --binary B --src-tree T
        name the cache's frozen binary (+ data copies) / start a new cache version (section 13.6).
  cache-stats --schedule f ..
        cells stored, this plan's reuse (own vs another consumer's cells), keys shared across control games.
  --cap none (default) | chain | prefix
        none: every cell at max_turns 15, a cell independent of any W (USER 11-29: no early stop); chain / prefix:
        the early-stop caps (S14).
  assemble --schedule f [--baseline-dir D] --out results.json
        cache + the control games -> the results document scripts/control_score.py score reads.
  report <results.json> [--horizon H]
        section 7's layout: E beside raw W in both forms, E_d per gauntlet deck, race-win share with and without
        control, the "without kind X" rows, the unwon share at 12, and the census.

Runs (CLAUDE.md): the control games are a small job (scripts/box_lane.sh --slots 2 -- ...); the replay batch is a
BIG run, alone on the box, at full concurrency, with the FROZEN binary (make prints the exact command):
  <frozen mtg> --batch <dir>/manifest.json --cards-json <frozen cards.json> --threads $(nproc) --game-log-dir <dir> \\
      > <dir>/batch.out 2> <dir>/batch.err      (and a <dir>/launch.txt "binary <path>" line, which ingest checks)
Scratch goes on the build volume (build/scratch/control-mode/replay/), caches and summaries under logs/control-mode/.
"""
import argparse
import datetime
import hashlib
import json
import math
import os
import re
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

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
# The early-stop cap (section 5, S14). "none" (the DEFAULT since 2026-11-29, USER: "I would rather avoid the early
# stop for now if the cost isn't huge to do so. The reason being that it can apply to any game following that
# pattern and does not need a recache."): every cell runs at max_turns 15, so a stored cell is the gauntlet's kill
# round or "no kill by 15", independent of any control game's W. "chain" / "prefix" are the early-stop caps; a cell
# they stored unwon below 15 is NEEDED again (re-run at a higher cap) by any consumer that needs more.
CAP_MODES = ("none", "chain", "prefix")
DEFAULT_CAP = "none"

# -------------------------------------------------------------------------------------------------------------------
# The FREEZE (USER 2026-11-29, replacing S8's strict HEAD:src keying: "I would rather pre-cache with one version or
# incrementally cache with one binary and only update occasionally. The alternative is too expensive.")
#   A mapping cache dir holds freeze.json: the frozen src tree, the binary (path + sha256) and the frozen copies of
#   the two data files the binary reads at run time (cards.json, given as --cards-json; heuristic_defaults.env, found
#   by walking up from the binary's own directory). Staleness keys on the FREEZE, never on HEAD: HEAD moving on the
#   branch does not make the cache stale. The deck-side stamps (decklist, profile and the artifacts beside it) are
#   still checked against the files the run reads. A deliberate new version is `refresh`: a NEW versioned mapping dir
#   with its own freeze (and a baseline rebuilt with the new binary); the old dir stays untouched.
# -------------------------------------------------------------------------------------------------------------------
FREEZE_FORMAT = "ctrl-freeze-v1"
FREEZE_FILE = "freeze.json"
MAPPING_CURRENT = os.path.join(ROOT, "logs/control-mode/mapping.current")   # names the current version's dir
FREEZE_DATA = {"cards": ("cards/data/cards.json", "cards.json"),
               "heuristic_defaults": ("ai/data/heuristic_defaults.env", "src/ai/data/heuristic_defaults.env")}


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def default_mapping_dir():
    """The current cache version's dir: mapping.current (a path relative to the repo root) when it exists, else the
    version-1 dir logs/control-mode/mapping."""
    if os.path.exists(MAPPING_CURRENT):
        with open(MAPPING_CURRENT) as f:
            rel = f.read().strip()
        if rel:
            return os.path.join(ROOT, rel)
    return MAPPING_DIR


def is_shared_cache(mapping_dir):
    """A shared (non-scratch) cache dir: the default one, or any versioned dir under logs/control-mode/mapping*."""
    p = os.path.abspath(mapping_dir)
    base = os.path.abspath(os.path.join(ROOT, "logs/control-mode"))
    return p in (os.path.abspath(MAPPING_DIR), os.path.abspath(default_mapping_dir())) or (
        os.path.dirname(p) == base and os.path.basename(p).startswith("mapping"))


def load_freeze(mapping_dir):
    path = os.path.join(mapping_dir, FREEZE_FILE)
    if not os.path.exists(path):
        return None
    with open(path) as f:
        fz = json.load(f)
    if fz.get("format") != FREEZE_FORMAT:
        raise SystemExit("%s is not a %s file" % (path, FREEZE_FORMAT))
    return fz


def make_freeze(mapping_dir, binary, src_tree, version, root=ROOT, note=""):
    """Write <mapping_dir>/freeze.json for `binary` built from `src_tree`, after copying the run-time data files of
    that tree beside the binary (never overwriting a different copy). Refuses a mapping dir frozen differently."""
    binary = os.path.abspath(binary)
    bdir = os.path.dirname(binary)
    stamp_tree = os.path.join(bdir, "SRC_TREE")
    if os.path.exists(stamp_tree):
        with open(stamp_tree) as f:
            if f.read().strip() != src_tree:
                raise SystemExit("%s names another src tree than %s" % (stamp_tree, src_tree))
    data = {}
    for name, (in_tree, beside) in FREEZE_DATA.items():
        blob = subprocess.run(["git", "-C", root, "show", "%s:%s" % (src_tree, in_tree)], capture_output=True)
        if blob.returncode != 0:
            raise SystemExit("git show %s:%s failed: %s" % (src_tree[:12], in_tree, blob.stderr.decode()[:200]))
        dst = os.path.join(bdir, beside)
        want = hashlib.sha256(blob.stdout).hexdigest()
        if os.path.exists(dst):
            if sha256_file(dst) != want:
                raise SystemExit("%s exists and differs from %s:%s" % (dst, src_tree[:12], in_tree))
        else:
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, "wb") as f:
                f.write(blob.stdout)
        data[name] = {"path": dst, "sha256": want}
    fz = {"format": FREEZE_FORMAT, "version": version, "src_tree": src_tree, "binary": binary,
          "binary_sha256": sha256_file(binary), "data": data, "note": note,
          "created": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
    old = load_freeze(mapping_dir)
    if old is not None:
        same = all(old.get(k) == fz[k] for k in ("src_tree", "binary_sha256"))
        if not same:
            raise SystemExit("%s is already frozen on src %s / binary %s: a new version is `refresh` into a NEW dir"
                             % (mapping_dir, old["src_tree"][:12], old["binary_sha256"][:12]))
        return old
    os.makedirs(mapping_dir, exist_ok=True)
    with open(os.path.join(mapping_dir, FREEZE_FILE), "w") as f:
        json.dump(fz, f, indent=1)
    return fz


def verify_freeze(fz):
    """-> [reasons] the frozen binary or its data copies no longer match the freeze (empty = usable)."""
    why = []
    if not os.path.exists(fz["binary"]) or sha256_file(fz["binary"]) != fz["binary_sha256"]:
        why.append("binary %s missing or changed" % fz["binary"])
    for name, d in fz.get("data", {}).items():
        if not os.path.exists(d["path"]) or sha256_file(d["path"]) != d["sha256"]:
            why.append("%s copy %s missing or changed" % (name, d["path"]))
    return why


def freeze_tree(mapping_dir):
    """The src tree a cache is keyed on: its freeze's, or HEAD:src for an unfrozen (scratch / legacy) dir."""
    fz = load_freeze(mapping_dir)
    if fz is not None:
        return fz["src_tree"], fz
    return cg.src_tree()[0], None


def run_command(d, fz):
    """The command that runs a replay pass with the frozen binary (what $S/ee_replay/launch_pass.sh does)."""
    if fz is None:
        return ("build/Release/mtg --batch %s/manifest.json --threads $(nproc) --game-log-dir %s > %s/batch.out "
                "2> %s/batch.err   (UNFROZEN cache dir: freeze it first for a real run)" % (d, d, d, d))
    return ("%s --batch %s/manifest.json --cards-json %s --threads $(nproc) --game-log-dir %s > %s/batch.out "
            "2> %s/batch.err" % (fz["binary"], d, fz["data"]["cards"]["path"], d, d, d))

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
                        "types": cards[r["card"]].get("types") or [],
                        "subtypes": cards[r["card"]].get("subtypes") or [],
                        "mv": mana_value(cards[r["card"]].get("mana_cost") or "")} for r in rep["rows"]}


def mana_value(cost):
    """`{3}{W/U}{W/U}` -> 5 (X counts 0; a hybrid or Phyrexian symbol counts 1)."""
    mv = 0
    for sym in re.findall(r"\{([^}]*)\}", cost):
        if sym.isdigit():
            mv += int(sym)
        elif sym not in ("X", "Y", "Z"):
            mv += 1
    return mv


def body_card(info_card):
    """A card of ours that Opalescence animates: a non-Aura enchantment (USER 2026-11-27 / design 5.6.1 step 2)."""
    return "Enchantment" in (info_card.get("types") or []) and "Aura" not in (info_card.get("subtypes") or [])


def log_cards(info):
    """The job's ctrl_log_cards: every card with a finding (primary and incidental), its kinds (section 3)."""
    out = {}
    opal = any("opal" in roles_of(i) for i in info.values())
    for n, i in sorted(info.items()):
        ks = []
        for f in i["findings"]:
            k = kind_key(f)
            if k not in ks:
                ks.append(k)
        # Under an Opalescence of ours every other non-Aura enchantment is a creature (a blocker, design 5.6.1 step 2):
        # log its presence too, so the schedule can emit its `body` (Enchantress's Presence and Exploration have no
        # control finding of their own).
        if opal and body_card(i) and "blocker" not in ks:
            ks.append("blocker")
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


LOOP_SPEC = "exile:%d-%d:creature:loop:at=start+combat"
OLD_LOOP_RE = re.compile(r"exile:\d+-\d+:creature:all:at=start\+combat")   # the pre-2026-12-02 loop mapping


def loop_wave_is_older(ivs, info, a):
    """Is the Wave present when the loop starts (round a) one that entered EARLIER (so the replay's own `wave` effect
    models it), with no fresh Wave entering at a?"""
    older = fresh = False
    for lst in ivs.values():
        for s, b, card in lst:
            if "wave" not in roles_of(info.get(card, {})):
                continue
            end = (b - 1) if b is not None else a       # present at the END of rounds s..end (role_rounds)
            if not (s <= a <= end):
                continue
            if s == a:
                fresh = True
            elif s < a:
                older = True
    return older and not fresh


def body_effects(ivs, info, last_round, otp, add, with_ids=False):
    """Design 5.6.1 step 2: under an Opalescence of ours each OTHER non-Aura enchantment of ours is an MV/MV creature,
    a blocker in the gauntlet's replay: one `body` effect per (permanent, contiguous run of rounds) in which it and
    another Opalescence are on our battlefield at the end of our turn (the role_rounds convention). Sterling Grove
    gives the others shroud: written as `hexproof` (vs the goldfisher the two are the same -- only its own spells
    target). A permanent of mana value 0 would be a 0/0 and is never a body. Bodies the [ctrl-sched] log does not
    list (a card without a logged role) are missed: the games-make job logs them since `log_cards` adds `blocker`."""
    present = defaultdict(set)                          # round -> {num}
    card_of = {}
    body_rounds = defaultdict(set)                      # num -> rounds it is a body (v5 Q5: no `perm` then)
    for num, lst in ivs.items():
        for a, b, card in lst:
            end = (b - 1) if b is not None else last_round
            for t in range(a, end + 1):
                present[t].add(num)
            card_of[num] = card
    for num, card in sorted(card_of.items(), key=lambda kv: (str(kv[0]), kv[1])):
        ic = info.get(card, {})
        mv = ic.get("mv", 0)
        if not body_card(ic) or mv < 1:
            continue
        state = {}
        for t in range(1, last_round + 1):
            if num not in present[t]:
                continue
            others = [n for n in present[t] if n != num]
            if not any("opal" in roles_of(info.get(card_of[n], {})) for n in others):
                continue
            state[t] = any("grove" in roles_of(info.get(card_of[n], {})) for n in others)
        for a, b in runs(list(state)):
            # split a run where the Grove's shroud changes
            seg = [a]
            for t in range(a + 1, b + 1):
                if state[t] != state[t - 1]:
                    seg.append(t)
            seg.append(b + 1)
            for x, y in zip(seg, seg[1:]):
                hi = MAP_H if y - 1 >= last_round else inject_turn(y - 1, otp)
                lo = inject_turn(x, otp)
                if lo > MAP_H:
                    continue
                body_rounds[num].update(range(x, y))
                extra = ""
                if with_ids:
                    # v5 Q5: the permanent it stands for (id=), the Grove it is (grove), and the Opalescence(s) that
                    # animate it (src=): with every one of them removed it is a plain enchantment again.
                    opals = sorted({n for t in range(x, y) for n in present[t]
                                    if n != num and "opal" in roles_of(info.get(card_of[n], {}))}, key=str)
                    extra = ("%s:id=%s" % (":grove" if "grove" in roles_of(ic) else "", num)) + src_field(opals)
                spec = "body:%d-%d:%d/%d%s%s:name=%s" % (lo, max(hi, lo), mv, mv, ":hexproof" if state[x] else "",
                                                         extra, card)
                add(x, "blocker", card, spec, "deck:opal_body")
    return body_rounds


# -------------------------------------------------------------------------------------------------------------------
# OUR PERMANENTS AS OBJECTS (control-mode v5 Q5, USER default 2026-12-04: "Artifact/enchantment removal never targets
# EE's enchantments -> Model it"; harness doc section 13). Each of our enchantments that MAKES a harness effect (the
# Parallax Wave, Opalescence, Enchanted Evening, an "until it leaves" exiler such as Oblivion Ring, a tax piece) and
# the Sterling Grove that shields them is a `perm` (a non-creature enchantment) in the rounds it is not an Opalescence
# `body`, with id=<its control-game card number>; the effects it makes carry src=<those numbers>, so the goldfisher's
# artifact / enchantment removal can hit it and end what it does. Inert enchantments (Exploration, Enchantress's
# Presence) and Auras are NOT materialised unless animated (a body): they make no effect, so a removal hitting one
# changes nothing the replay models beyond the removal being spent (disclosed). Each perm part joins the first other
# effect of its credited round (perm_merge), so it adds a prefix level only in a round with nothing else.
# -------------------------------------------------------------------------------------------------------------------
PERM_SOURCE = "deck:ee_perm"
PERM_KIND = "permanent"
DEFAULT_EE_PERMS = True


# A permanent of ours the schedule materialises as a `perm`: a non-Aura enchantment of mana value >= 1 that makes an
# effect (a role, an "until it leaves" exile, a tax) or is the Grove.
def perm_card(ic):
    p = ic.get("params") or {}
    if not body_card(ic) or ic.get("mv", 0) < 1:
        return False
    return bool(roles_of(ic)) or any(p.get(k) for k in EXILE_UNTIL_ENTER) or any(p.get(k) for k in TAX_PARAMS)


def perm_effects(ivs, info, last_round, otp, add, body_rounds):
    present = defaultdict(set)
    card_of = {}
    for num, lst in ivs.items():
        for a, b, card in lst:
            end = (b - 1) if b is not None else last_round
            for t in range(a, end + 1):
                present[t].add(num)
            card_of[num] = card
    for num, card in sorted(card_of.items(), key=lambda kv: (str(kv[0]), kv[1])):
        ic = info.get(card, {})
        if not perm_card(ic):
            continue
        grove = "grove" in roles_of(ic)
        rounds = {t: any(n != num and "grove" in roles_of(info.get(card_of[n], {})) for n in present[t])
                  for t in range(1, last_round + 1) if num in present[t] and t not in body_rounds.get(num, ())}
        for a, b in runs(list(rounds)):
            seg = [a] + [t for t in range(a + 1, b + 1) if rounds[t] != rounds[t - 1]] + [b + 1]
            for x, y in zip(seg, seg[1:]):
                hi = MAP_H if y - 1 >= last_round else inject_turn(y - 1, otp)
                lo = inject_turn(x, otp)
                if lo > MAP_H:
                    continue
                spec = "perm:%d-%d:%d%s%s:id=%s:name=%s" % (lo, max(hi, lo), ic["mv"], ":hexproof" if rounds[x] else "",
                                                           ":grove" if grove else "", num, card)
                add(x, PERM_KIND, card, spec, PERM_SOURCE)


# Our permanents with `role` present at the end of some round in a..b (role_rounds' convention).
def role_nums(ivs, info, role, a, b, last_round):
    out = []
    for num, lst in ivs.items():
        for s_, e_, card in lst:
            end = (e_ - 1) if e_ is not None else last_round
            if role in roles_of(info.get(card, {})) and s_ <= b and end >= a and num not in out:
                out.append(num)
    return sorted(out, key=str)


def src_field(*groups):
    groups = [g for g in groups if g]
    return (":src=" + "|".join(",".join(str(n) for n in g) for g in groups)) if groups else ""


# Every perm-only effect joins the FIRST other effect of its credited round (its parts after that effect's own); a
# round with nothing else keeps its perms as one effect. Applied after merge_bodies.
def perm_merge(effects):
    out, i = [], 0
    while i < len(effects):
        t = effects[i]["round"]
        j = i
        while j < len(effects) and effects[j]["round"] == t:
            j += 1
        rnd = effects[i:j]
        only = [all(p.get("source") == PERM_SOURCE for p in effect_parts(e)) for e in rnd]
        perms = [e for e, o in zip(rnd, only) if o]
        rest = [e for e, o in zip(rnd, only) if not o]
        if perms and rest:
            host = rest[0]
            m = combine_parts(t, host["inject"], effect_parts(host) + [p for e in perms for p in effect_parts(e)])
            out.extend([m] + rest[1:])
        elif len(perms) >= 2:
            out.append(combine_parts(t, perms[0]["inject"], [p for e in perms for p in effect_parts(e)]))
        else:
            out.extend(rnd)
        i = j
    return out


# -------------------------------------------------------------------------------------------------------------------
# Merging SAME-ROUND body effects (v2 prep, 2026-12-02; argument in logs/control-mode/v2-prep.md "Body merges")
#
# Every effect of credited round T is injected at the same gauntlet turn, at the same harness points, so from the
# gauntlet's side the effects of one round are simultaneous. As separate effects they are separate PREFIX LEVELS: the
# score gets a term for "body 1 out, body 2 not yet", a state neither game ever had, and the replay pays a cell for
# each such level. A merged effect is ONE prefix level whose spec is its parts' specs joined in their original order,
# so its key is exactly the key the LAST part had before the merge (the merged schedule's keys are a subset of the
# unmerged ones). Each part keeps its own kind: "without kind X" removes exactly the parts of kind X, as before.
#   none       one effect per body (the pre-merge schedule);
#   bodies     every body that starts in the same round is one effect;
#   animating  (DEFAULT) also folds them into that round's Opalescence deck-rule effects (the Wave + Opalescence loop
#              and the Enchanted Evening + Opalescence land lock: Opalescence's arrival starts them and animates the
#              bodies at the same moment).
# Only `deck:opal_body` effects and the two deck-rule sources ever merge; a round with a single such effect is left
# as it is, so a schedule without bodies is unchanged by every mode.
# -------------------------------------------------------------------------------------------------------------------
BODY_MERGES = ("none", "bodies", "animating")
DEFAULT_BODY_MERGE = "animating"
BODY_SOURCE = "deck:opal_body"
ANIMATING_SOURCES = ("deck:wave_loop", "deck:ee_opal_lands")


def effect_parts(e):
    """The parts of an effect: a merged effect's "parts", else the effect itself."""
    return e.get("parts") or [e]


def effect_kinds(e):
    """The distinct kinds of an effect's parts, in part order (a plain effect: [its kind])."""
    out = []
    for p in effect_parts(e):
        if p["kind"] not in out:
            out.append(p["kind"])
    return out


def combine_parts(t, inject, parts):
    """One effect from same-round parts (in order). A single part is returned as a plain effect, so dropping a kind
    from a merged effect that leaves one part gives back exactly the unmerged effect (same fields, same key)."""
    parts = [{k: p[k] for k in ("kind", "card", "spec", "source")} for p in parts]
    if len(parts) == 1:
        return dict(parts[0], round=t, inject=inject)
    srcs = []
    for p in parts:
        if p["source"] not in srcs:
            srcs.append(p["source"])
    kinds = []
    for p in parts:
        if p["kind"] not in kinds:
            kinds.append(p["kind"])
    return {"round": t, "inject": inject, "kind": kinds[0], "kinds": kinds,
            "card": "+".join(p["card"] for p in parts), "spec": ";".join(p["spec"] for p in parts),
            "source": "+".join(srcs), "parts": parts}


def merge_bodies(effects, mode=DEFAULT_BODY_MERGE):
    """Merge the same-round body effects (and, `animating`, the round's Opalescence deck-rule effects) into one
    effect per round. The merged effect sits at the first merged effect's position; build_effects orders a round as
    loop, land lock, bodies, then events, so the merged run is contiguous and the parts keep their order."""
    if mode not in BODY_MERGES:
        raise ValueError("body merge must be one of %s, got %r" % (BODY_MERGES, mode))
    if mode == "none":
        return list(effects)
    want = (BODY_SOURCE,) + (ANIMATING_SOURCES if mode == "animating" else ())
    out, i = [], 0
    while i < len(effects):
        t = effects[i]["round"]
        j = i
        while j < len(effects) and effects[j]["round"] == t:
            j += 1
        rnd = effects[i:j]
        idx = [x for x, e in enumerate(rnd) if e.get("source") in want and "parts" not in e]
        has_body = any(rnd[x].get("source") == BODY_SOURCE for x in idx)
        if len(idx) >= 2 and has_body:
            if idx != list(range(idx[0], idx[-1] + 1)):
                raise ValueError("merge_bodies: round %d's merged effects are not contiguous: %r"
                                 % (t, [e["spec"] for e in rnd]))
            m = combine_parts(t, rnd[idx[0]]["inject"], [p for x in idx for p in effect_parts(rnd[x])])
            rnd = rnd[:idx[0]] + [m] + rnd[idx[-1] + 1:]
        out.extend(rnd)
        i = j
    return out


def drop_kind(effects, kind):
    """The schedule without kind X: every PART of that kind removed (a merged effect keeps its other parts, as one
    effect); an effect left with no part is gone. For unmerged effects this is the old `kind != X` filter. A FOLDED
    effect (fold_body_levels) keeps its credited round, and its injection turn becomes its kept parts' earliest."""
    out = []
    for e in effects:
        parts = effect_parts(e)
        keep = [p for p in parts if p["kind"] != kind]
        if len(keep) == len(parts):
            out.append(e)
        elif keep:
            inj = min(part_inject(p) for p in keep) if e.get("folded") else e["inject"]
            m = combine_parts(e["round"], inj, keep)
            if e.get("folded") and "parts" in m:
                m["folded"] = True
            out.append(m)
    return out


def part_inject(p):
    """A part's injection turn, read off its spec (`<kind>:<turn>[-<to>]:...`; the first spec of a multi-spec part)."""
    return int(re.match(r"\d+", p["spec"].split(";")[0].split(":")[1]).group())


# -------------------------------------------------------------------------------------------------------------------
# BODY SCREENS (v2 screen agent, 2026-12-02; logs/control-mode/v2-screen.md). The bodies arms pay a cell for every
# prefix level a body adds. Two ways to pay less:
#   * COPY (per gauntlet deck, `--body-copy`): for a deck in the class, every cell is the cell of the same key with
#     its `body:` parts removed (the "-blocker" row's key; the empty key is the baseline game, rule 1's identity).
#     `exact` = the decks that can never have an attacking creature: no creature or Vehicle card in the
#     main or side board, and no card that makes, animates, steals or reanimates one (deck_attack_class). A body only
#     ever acts as a blocker (it is a synthetic vanilla creature, ControlInject.cpp BodyEnter), the defender declares
#     blocks only against a declared attacker (Combat.cpp InitBlocks) and the hold-back rule is asked per attacker
#     (DecisionProviders.cpp), so with no attacker there is no point in the game -- the search's lookahead included --
#     where a body is read. `evasion` (DEFAULT, both classes) adds the decks whose every creature, token included,
#     flies (our bodies have neither flying nor reach; Blocking.cpp CanBlock), so no block is legal and no attacker is
#     held back. Validated on the frozen v2 binary (v2-screen.md section 5): th 240 / 240, mazesend 383 / 383,
#     dragonstorm 253 / 253 body cells with the body-free cell's kill round (digests: 240, 338, 253).
#   * FOLD (approximation, `--body-fold`, default OFF; MEASURED TOO LOSSY: chain-form E +0.085 on the headline): a
#     body-only effect is not a prefix level of its own; its
#     parts join the next effect that has a non-body part (credited at that effect's round, injected at the body's
#     own turn), and trailing body-only effects become one last level. The kept levels' keys are unchanged (keys are
#     the cumulative spec), so no new cell; the dropped levels' terms leave E.
# -------------------------------------------------------------------------------------------------------------------
BODY_COPY_MODES = ("off", "exact", "evasion")
DEFAULT_BODY_COPY = "evasion"      # measured 2026-12-02: dragonstorm 253 / 253 body cells kill AND digest identical
COPY_SIDS = set()          # stamp ids of the gauntlet decks resolved by copy (set by set_body_screens)
BODY_SCREEN = {"copy": "off", "fold": False, "decks": {}}
# Only what the engine's CanBlock refuses to a vanilla body in EVERY binary since blocking landed (Blocking.cpp: flying
# without flying / reach; protection from everything). Shadow, fear, intimidate and horsemanship are NOT modelled there,
# so a body may block them; landwalk depends on the passive side's lands. Extend only with the binary that models it.
EVASION_KWS = ("Flying",)
# A card that can put a creature on the goldfisher's side, by oracle text or parameter name (conservative: any match
# takes the deck out of the `exact` class unless the card is reviewed below).
CREATURE_SOURCE_RE = re.compile(
    r"creature tokens?|\bbecomes? (?:a|an)\b[^.]*\bcreature|\b(?:is|are) (?:still |also )?(?:a|an)\b[^.]{0,30}"
    r"\bcreature\b|\bare\b[^.]{0,30}\bcreatures\b|\bgains? control|exchange control|\bcrew\b|"
    r"onto the battlefield under your control|(?:creature|permanent) cards? [^.]*onto the battlefield|"
    r"\bcopy\b[^.]*\bcreature", re.I)
CREATURE_SOURCE_PARAM_RE = re.compile(r"token|animat|becomes?_(?:a_)?creature|gain_control|steal|reanimat|crew|"
                                      r"manland|creature_land|to_battlefield", re.I)
# Cards the regexes flag that were reviewed against cards.json and cannot give the goldfisher a creature, or (for the
# evasion class) give it only evasive ones. Each holds the reason. Keyed by name, so a NEW card in a list is never
# covered by an old review.
SOURCE_REVIEWED = {
    "Heap Gate": "its token is a Treasure (an artifact, never a creature)",
    "Archdruid's Charm": "mode 1 puts a LAND onto the battlefield (a creature card goes to hand, and Maze's End holds "
                         "none); modes 2-3 make no creature",
    "Karrthus, Tyrant of Jund": "evasion class: 'gain control of all Dragons' -- our bodies have no creature type",
    "Utvara Hellkite": "evasion class: its tokens are 6/6 Dragons WITH flying (attack_per_token_keywords)",
    "Lathliss, Dragon Queen": "evasion class: its tokens are 5/5 Dragons WITH flying (etb_created_token_keywords)",
    "Dragonstorm": "evasion class: puts a Dragon permanent card from the library; every Dragon in the list flies",
}


def card_creature_source(c):
    """-> the reason a cards.json entry may put a creature on its controller's side, or '' (none found)."""
    if "Creature" in (c.get("types") or []) or "Vehicle" in (c.get("subtypes") or []):
        return "creature" if "Creature" in (c.get("types") or []) else "vehicle"
    txt = re.sub(r"\[[^\]]*\]", "", c.get("oracle_text") or "")      # the engine's bracketed notes are not oracle
    m = CREATURE_SOURCE_RE.search(txt)
    if m:
        return "oracle: " + m.group(0)
    keys = [k for k, v in (c.get("parameters") or {}).items() if v and CREATURE_SOURCE_PARAM_RE.search(k)]
    return ("param: " + ",".join(keys)) if keys else ""


def card_evasive(c):
    """A creature (or a token it makes) our bodies can never block: an evasion keyword, or an unblockable param."""
    p = c.get("parameters") or {}
    return any(k in EVASION_KWS for k in (c.get("keywords") or [])) or bool(p.get("protection_from_everything"))


def deck_attack_class(deck_file, cards):
    """-> (class, notes): "no_attacker" (no card can ever give the goldfisher an attacking creature), "evasive" (every
    creature it can have flies or is unblockable to our bodies), or "ground". Main AND side board (a wish deck reaches
    its side board); a card missing from cards.json makes the deck "ground" (unknown)."""
    from analyze_deck import LoadDeckCounts
    names = []
    for board in ("main", "side"):
        try:
            names += [n for n in LoadDeckCounts(Path(deck_file), board=board) if n not in names]
        except Exception:                                   # no side board section
            pass
    notes, cls = [], "no_attacker"
    for n in names:
        c = cards.get(n)
        if c is None:
            return "ground", ["%s: not in cards.json" % n]
        why = card_creature_source(c)
        if not why:
            continue
        if why == "creature":
            maker = CREATURE_SOURCE_RE.search(re.sub(r"\[[^\]]*\]", "", c.get("oracle_text") or "")) or any(
                v and CREATURE_SOURCE_PARAM_RE.search(k) for k, v in (c.get("parameters") or {}).items())
            if maker and n not in SOURCE_REVIEWED:
                return "ground", notes + ["%s: a creature that also makes or takes creatures (not reviewed)" % n]
            if card_evasive(c):
                notes.append("%s: evasive creature (%s)" % (n, ",".join(k for k in c.get("keywords") or []
                                                                          if k in EVASION_KWS) or "unblockable"))
                cls = "evasive"
                continue
            return "ground", notes + ["%s: creature without evasion" % n]
        rev = SOURCE_REVIEWED.get(n)
        if rev is None:
            return "ground", notes + ["%s: %s (not reviewed)" % (n, why)]
        notes.append("%s: %s -- reviewed: %s" % (n, why, rev))
        if rev.startswith("evasion class"):
            cls = "evasive"
    return cls, notes


def body_free_key(key):
    """The key with every `body:` part removed; None when nothing else is left (the undisrupted game)."""
    rest = [x for x in key_spec(key).split(";") if not x.strip().startswith("body:")]
    return ("%s|%s" % (key_parity(key), ";".join(rest))) if rest else None


def has_body(key):
    return any(x.strip().startswith("body:") for x in key_spec(key).split(";"))


def fold_body_levels(effects):
    """FOLD (approximation): every effect whose parts are all bodies joins the next effect that has a non-body part
    (credited at THAT effect's round, injected at the earliest part's turn); trailing body-only effects become ONE
    last effect at the last one's round. A merged effect is marked "folded"."""
    out, pend = [], []

    def fold(group, t):
        parts = [p for x in group for p in effect_parts(x)]
        m = combine_parts(t, min(x["inject"] for x in group), parts)
        if "parts" in m:
            m["folded"] = True
        return m

    for e in effects:
        if all(p["kind"] == "blocker" for p in effect_parts(e)):
            pend.append(e)
            continue
        out.append(fold(pend + [e], e["round"]) if pend else e)
        pend = []
    if len(pend) == 1:
        out.append(pend[0])
    elif pend:
        out.append(fold(pend, pend[-1]["round"]))
    return out


def apply_body_fold(schedules):
    return [dict(s_, games=[dict(g, effects=fold_body_levels(g["effects"])) for g in s_["games"]], body_fold=True)
            for s_ in schedules]


def set_body_screens(copy_mode, fold, tables, cards_path):
    """Arm the screens for one command: COPY_SIDS = the stamp ids of the decks in the copy class."""
    COPY_SIDS.clear()
    BODY_SCREEN.update({"copy": copy_mode, "fold": bool(fold), "decks": {}})
    if copy_mode == "off":
        return
    with open(cards_path) as f:
        cards = {c["name"]: c for c in json.load(f)["cards"]}
    want = ("no_attacker",) if copy_mode == "exact" else ("no_attacker", "evasive")
    for d, t in sorted(tables.items()):
        cls, _notes = deck_attack_class(os.path.join(ROOT, t["deck_file"]), cards)
        if cls in want:
            COPY_SIDS.add(stamp_id(cell_stamp(t)))
            BODY_SCREEN["decks"][d] = cls


def schedule_kinds(effects):
    """Every kind with a "without" row: the kinds of every part."""
    return sorted({k for e in effects for k in effect_kinds(e)})


def build_effects(events, otp, w, info, with_incidental=False, with_bodies=False, body_merge=DEFAULT_BODY_MERGE,
                  with_perms=DEFAULT_EE_PERMS):
    """One control game's events -> (effects, census). An effect is {"round": T credited, "inject": injection turn,
    "kind", "card", "spec", "source"}. Effects with T >= W are dropped (W unwon = 16); census counts the rest.
    With bodies, same-round body effects are merged by `body_merge` (merge_bodies; a no-op without bodies); a merged
    effect also carries "kinds" and "parts"."""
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
        # `loop` = every creature the Wave can legally TARGET (hexproof / shroud / protection from everything stay),
        # whatever its power or whether it can attack. `via=wave` when the loop's Wave entered BEFORE the loop (and no
        # fresh one entered with it): the replay's own Wave effect is that Wave, so the loop runs only if the replay's
        # policy left it alive with a counter (harness doc section 12; the stage-2 S9 caveat).
        add(a, "lock_piece", "Parallax Wave + Opalescence",
            LOOP_SPEC % (inject_turn(a, otp), max(hi, inject_turn(a, otp)))
            + (":via=wave" if loop_wave_is_older(ivs, info, a) else "")
            + (src_field(role_nums(ivs, info, "wave", a, b, last_round), role_nums(ivs, info, "opal", a, b, last_round))
               if with_perms else ""),
            "deck:wave_loop")
        loop_starts.add(a)
    land_rounds = [t for t in range(1, last_round + 1)
                   if rr["ee"].get(t, 0) >= 1 and rr["opal"].get(t, 0) >= 1]
    for a, b in runs(land_rounds):
        hi = MAP_H if b >= last_round else inject_turn(b, otp)
        # S11 (USER 11-28: "S11 Yes, the lands should not be able to tap."): a land is a 0/0 creature and dies to the
        # toughness SBA as it enters (not destroy: indestructible does not save it; landfall still triggers).
        add(a, "land_destruction", "Enchanted Evening + Opalescence",
            "zero_toughness:%d-%d:land" % (inject_turn(a, otp), max(hi, inject_turn(a, otp)))
            + (src_field(role_nums(ivs, info, "ee", a, b, last_round), role_nums(ivs, info, "opal", a, b, last_round))
               if with_perms else ""),
            "deck:ee_opal_lands")
    body_rounds = {}
    if with_bodies:
        body_rounds = body_effects(ivs, info, last_round, otp, add, with_ids=with_perms)
    if with_perms:
        perm_effects(ivs, info, last_round, otp, add, body_rounds)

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
                own = src_field([ev.get("num")]) if with_perms and perm_card(ic) else ""
                if ret is None:
                    add(t, "removal", card, "wave:%d%s" % (tin, own), "enter:wave")
                elif ret > tin:
                    add(t, "removal", card, "wave:%d:ret=%d%s" % (tin, ret, own), "enter:wave")
                continue
            xu = [c for k, c in EXILE_UNTIL_ENTER.items() if p.get(k)]
            if xu:
                ret = inject_turn(iv_end, otp) if iv_end is not None else NEVER
                if ret > tin:
                    own = src_field([ev.get("num")]) if with_perms and perm_card(ic) else ""
                    add(t, "removal", card, "exile_until:%d:%s:big:ret=%d%s" % (tin, xu[0], ret, own),
                        "enter:exile_until")
                continue
            tx = [(k, c) for k, c in TAX_PARAMS.items() if p.get(k)]
            if tx:
                hi = MAP_H if iv_end is None else inject_turn(iv_end, otp) - 1
                if hi >= tin:
                    own = src_field([ev.get("num")]) if with_perms and perm_card(ic) else ""
                    add(t, "tax", card, "tax:%d-%d:%d:%s%s" % (tin, hi, _int_param(p, tx[0][0], 1), tx[0][1], own),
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
    if with_bodies:
        kept = merge_bodies(kept, body_merge)
    if with_perms:
        kept = perm_merge(kept)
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


def _is_fov_part(p):
    return p.get("source") == "resolve:removal/art_ench" and p.get("kind") == "land_destruction"


def is_fov_ee(e):
    """Force of Vigor (any `destroy up to N artifacts and/or enchantments` card) resolving under our Enchanted
    Evening: the effect whose targets are an S12 arm (any part of a merged effect)."""
    return any(_is_fov_part(p) for p in effect_parts(e))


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

    def part_spec(p):
        return fov_spec(arm_spec(p["spec"], w), f) if _is_fov_part(p) else arm_spec(p["spec"], w)
    out = []
    for e in effects:
        if "parts" in e:
            parts = [dict(p, spec=part_spec(p)) for p in e["parts"]]
            out.append(dict(e, parts=parts, spec=";".join(p["spec"] for p in parts)))
        else:
            out.append(dict(e, spec=part_spec(e)))
    return out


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
            for k in schedule_kinds(effs):
                a["without"][k] = prefix_keys(p, drop_kind(effs, k))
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
                    note(kk, drop_kind(effs, kind), g["w"])
    if COPY_SIDS:
        # BODY COPY: a copy-class deck reads every body key off its body-free key (body_free_key). Those are the
        # "-blocker" row's keys; without the "without" rows (or for a row that drops another kind) they may be new
        # keys, noted here as VIRTUAL: only the copy-class decks enumerate them (enumerate_cells / cache_stats).
        real = set(infos)
        for sch in schedules:
            for g in sch["games"]:
                for arm in arm_ids(g["effects"]):
                    effs = arm_effects(g["effects"], arm)
                    rows = [effs] + ([drop_kind(effs, k) for k in schedule_kinds(effs)] if without else [])
                    for row in rows:
                        bf = drop_kind(row, "blocker")
                        if bf:
                            note(prefix_keys(gauntlet_parity(g["otp"]), bf), bf, g["w"])
        for k in set(infos) - real:
            infos[k]["virtual"] = True
    return infos


def cell_cap(k_base, info, cap=DEFAULT_CAP):
    """The max_turns of a cell. "none" (the default): 15, whatever the consumers' W. Otherwise the early-stop cap
    (section 5): min(15, K_s + max over consumers of (W - T)). T = the first effect's round ("chain": the chain
    form's term floor is >= T_1, so the cap is exact for BOTH forms S1 prints) or the key's last effect ("prefix":
    exact for the prefix form only, as the stage-2 doc wrote it)."""
    if cap == "none":
        return MAP_H
    t = info["t_first"] if cap == "chain" else info["t_last"]
    return min(MAP_H, k_base + info["maxw"] - t)


# -------------------------------------------------------------------------------------------------------------------
# The mapping cache (section 5): logs/control-mode/mapping/<deck>.jsonl, one line per measured cell
# -------------------------------------------------------------------------------------------------------------------

# BLOCKING (design 5.6.1 step 5): the replay's job fields when blocking is on, set by --ctrl-block / --ctrl-attack.
# They are part of every cell's stamp (so a blocking cell never stands for an unblocked one) and of every job.
# Empty when off, so every stamp id cached before blocking existed is unchanged.
BLOCK = {}


def cell_stamp(table):
    st = table.get("stamp") or {}
    out = {k: st.get(k) for k in CELL_STAMP_KEYS}
    out.update(BLOCK)
    return out


def stamp_id(stamp):
    return hashlib.sha256(json.dumps(stamp, sort_keys=True).encode()).hexdigest()[:16]


def load_cache(deck, mapping_dir=MAPPING_DIR):
    """-> {(stamp_id, key, gi): best record}. Best = the highest censor_at, then a kill (better())."""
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
    """The record that stands for a cell: the one run at the HIGHER max_turns (V9: max_turns enters the mulligan /
    bottoming rollouts and the lookahead, so the run nearest 15 is the faithful one; a 15 run supersedes any capped
    run of the same cell), then a kill over no kill."""
    if a["censor_at"] != b["censor_at"]:
        return a["censor_at"] > b["censor_at"]
    return (a["k_ctrl"] is not None) and (b["k_ctrl"] is None)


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


def classify_cell(key, info, g, cache, sid, infos, cap_mode=DEFAULT_CAP):
    """-> (status, value, cap). status: 'screened' (rule 1: the gauntlet killed before the first effect; D = 0),
    'base_unwon' (S2: the undisrupted game never kills; D = 0), 'cached', 'implied' (the parent prefix killed
    before this key's last effect starts, so the game is the parent's), or 'needed'."""
    k = g["k"]
    if k is None:
        return "base_unwon", None, None
    if info["inject_first"] > k:
        return "screened", k, None
    if sid in COPY_SIDS and has_body(key):
        # BODY COPY (exact class / measured evasion class): the cell IS its body-free key's cell; with no other part
        # left it is the undisrupted game (the baseline kill, rule 1's identity). 'copy_wait': that cell is needed.
        bf = body_free_key(key)
        if bf is None:
            return "copied", k, None
        st, v, cap = classify_cell(bf, infos[bf], g, cache, sid, infos, cap_mode)
        if st in ("needed", "deferred", "copy_wait"):
            return "copy_wait", None, cap
        return "copied", v, cap
    cap = cell_cap(k, info, cap_mode)
    rec = cache.get((sid, key, g["gi"]))
    if adequate(rec, cap):
        return "cached", rec["k_ctrl"], cap
    par = info.get("parent")
    if par is not None:
        st, v, _ = classify_cell(par, infos[par], g, cache, sid, infos, cap_mode)
        if st in ("cached", "implied", "copied") and v is not None and v < info["inject_last"]:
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


# -------------------------------------------------------------------------------------------------------------------
# Subsamples (v2 prep, 2026-12-02): a FIXED subset of the control games (by game index) and fewer gauntlet seeds per
# deck. Both keep the score's equal-weight means unbiased: E is the mean over control games of E(g), so a subset
# drawn without regard to outcome (a seeded random sample, stratified by parity with proportional allocation) is an
# unbiased estimate of the all-games mean; and every gauntlet deck keeps the SAME number of seeds (the first N game
# indices, N/2 of each parity; the seeds 8100001 + gi are random draws, so the first N are as random as any N), so the
# equal weight per deck is unchanged and each deck's mean stays unbiased. Cells are keyed (stamp, key, gi) exactly as
# in a full run, so a later full run reuses every subsample cell. The standard-error cost of each is `se-cost`.
# -------------------------------------------------------------------------------------------------------------------
SUBSET_FORMAT = "ctrl-games-subset-v1"


def read_games_subset(spec):
    """`--games-subset`: a JSON file (a list of gis, or {"gis": [...]}) or a comma list of gis. -> sorted [gi] or
    None (no subset)."""
    if not spec:
        return None
    if os.path.exists(spec):
        with open(spec) as f:
            v = json.load(f)
        gis = v.get("gis") if isinstance(v, dict) else v
    else:
        gis = [int(x) for x in spec.split(",") if x.strip()]
    if not gis or not all(isinstance(x, int) for x in gis):
        raise SystemExit("--games-subset %s: no game indices" % spec)
    return sorted(set(gis))


def apply_games_subset(schedules, gis):
    """The schedules restricted to the control games in `gis` (None: unchanged). Refuses a gi a schedule lacks."""
    if gis is None:
        return schedules
    out = []
    for s_ in schedules:
        have = {g["gi"] for g in s_["games"]}
        miss = sorted(set(gis) - have)
        if miss:
            raise SystemExit("--games-subset: %s has no control games %s" % (s_["deck"], miss[:10]))
        out.append(dict(s_, games=[g for g in s_["games"] if g["gi"] in set(gis)], games_subset=list(gis)))
    return out


def make_games_subset(schedule, n, seed):
    """A fixed subset of n control games: a seeded random sample, stratified by parity (otp) in proportion, sorted.
    Proportional allocation keeps it self-weighting, so the plain mean over the subset is unbiased."""
    import random
    rnd = random.Random(seed)
    by = defaultdict(list)
    for g in schedule["games"]:
        by[bool(g["otp"])].append(g["gi"])
    tot = sum(len(v) for v in by.values())
    out = []
    keys = sorted(by)
    for i, k in enumerate(keys):
        m = n - len(out) if i == len(keys) - 1 else int(round(n * len(by[k]) / tot))
        out += rnd.sample(sorted(by[k]), m)
    return sorted(out)


def check_gauntlet_seeds(n):
    if n < 2 or n > GAUNTLET_SEEDS or n % 2:
        raise SystemExit("--gauntlet-seeds must be even, 2..%d (the first N game indices: N/2 per parity), got %d"
                         % (GAUNTLET_SEEDS, n))
    return n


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
    if allow_stale and is_shared_cache(mapping_dir):
        raise SystemExit("--allow-stale needs a scratch --mapping-dir (never a shared cache, %s)" % mapping_dir)
    tree, fz = freeze_tree(mapping_dir)       # the FREEZE's tree, not HEAD's (USER 11-29); HEAD for an unfrozen dir
    if fz is not None:
        bad = verify_freeze(fz)
        if bad:
            raise SystemExit("the freeze of %s no longer holds: %s" % (mapping_dir, "; ".join(bad)))
    stale = {}
    for d, t in tables.items():
        why = cg.stale_reasons(t, gauntlet[d], tree) if d in gauntlet else ["not in the gauntlet"]
        if why:
            stale[d] = why
    if stale and not allow_stale:
        raise SystemExit("stale baseline (every cell is keyed on it; src checked against %s): %s\n  rebuild it "
                         "(baseline make/ingest) or "
                         "pass --allow-stale for a validation run" % (
                             "the freeze " + tree[:12] if fz else "HEAD:src", "; ".join(
                                 "%s: %s" % (d, ",".join(w)) for d, w in sorted(stale.items()))))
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

def build_schedule(deck_path, name, events_by_game, wins, seed_base, with_incidental, cards, job=None, source="",
                   with_bodies=False, body_merge=DEFAULT_BODY_MERGE, with_perms=DEFAULT_EE_PERMS):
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
        eff, cen = build_effects(evs, otp, w, info, with_incidental, with_bodies, body_merge, with_perms)
        for k in ("events", "self_ignored", "activate", "dropped_at_or_after_w", "opp_permanent", "game_end"):
            tot[k] += cen[k]
        for k, v in cen["unmapped"].items():
            tot["unmapped:" + k] += v
        g = {"gi": gi, "seed": seed, "otp": otp, "w": w, "wt": wt,
             "digest": (wins or {}).get(gi, (None, ""))[1], "effects": eff, "census": cen}
        g["keys"] = game_keys(g)["full"]
        games.append(g)
    return {"format": SCHED_FORMAT, "deck": name, "deck_file": os.path.relpath(str(deck_path), ROOT),
            "source": source, "seed_base": seed_base, "with_incidental": with_incidental, "with_bodies": with_bodies,
            "body_merge": body_merge if with_bodies else None, "ee_perms": with_perms,
            "wave_policies": list(WAVE_POLICIES),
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
                         os.path.relpath(log, ROOT) if os.path.isabs(log) else log, getattr(a, "bodies", False),
                         getattr(a, "body_merge", DEFAULT_BODY_MERGE), not getattr(a, "no_ee_perms", False))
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
    nparts = sum(len(effect_parts(e)) for g in gs for e in g["effects"])
    nmerged = sum(1 for g in gs for e in g["effects"] if "parts" in e)
    keys = {k for g in gs for k in g["keys"]}
    lines = ["schedule: %s, %d control games (%s), %d effects (%.2f / game), %d distinct prefix keys"
             % (sch["deck"], n, "W from .wins" if sch["w_known"] else "W UNKNOWN", neff, neff / n if n else 0,
                len(keys))]
    if sch.get("with_bodies"):
        lines.append("  bodies on, body merge %s: %d parts in %d effects (%d merged effects)"
                     % (sch.get("body_merge") or "none", nparts, neff, nmerged))
    c = sch["census"]
    lines.append("  events %d: activate %d (census only), target=self %d (ignored), dropped at/after W %d, %s"
                 % (c.get("events", 0), c.get("activate", 0), c.get("self_ignored", 0),
                    c.get("dropped_at_or_after_w", 0),
                    ", ".join("%s %d" % (k, v) for k, v in sorted(c.items()) if k.startswith("unmapped:"))
                    or "unmapped 0"))
    byk = defaultdict(lambda: defaultdict(int))
    for g in gs:
        for e in g["effects"]:
            for p in effect_parts(e):
                byk[p["kind"]][e["round"]] += 1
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


def enumerate_cells(schedules, tables, without=True, cap_mode=DEFAULT_CAP, mapping_dir=MAPPING_DIR, n=GAUNTLET_SEEDS,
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
            if info.get("virtual") and sid not in COPY_SIDS:
                continue
            for g in by_par[info["parity"]]:
                st, _v, cap = classify_cell(key, info, g, cache, sid, infos, cap_mode)
                late = info["parent"] is not None and g["k"] is not None and g["k"] < info["inject_last"]
                if st == "needed" and defer and late and st_of.get((info["parent"], g["gi"])) in ("needed",
                                                                                               "deferred"):
                    st = "deferred"
                st_of[(key, g["gi"])] = st
                counts[d][st] += 1
                if st in ("needed", "deferred") and (sid, key, g["gi"]) in cache:
                    counts[d][st + "_rerun"] += 1     # stored, but below the cap this plan needs (re-run higher)
                if st == "needed":
                    cells[d].append((key, g["gi"], cap))
                    if late:
                        bound[d] += 1       # a parents-first pass could find it implied (K' >= K usually)
    return infos, dict(cells), {d: dict(v) for d, v in counts.items()}, dict(bound)


def measured_costs(pass_dirs):
    """Fit each gauntlet deck's replay cost on FINISHED replay passes: cpu_ms(job) = a * games + b * rounds played
    (rounds = the kill round, or the cap when unkilled), least squares over the deck's jobs (a single per-round
    rate when the fit goes negative), plus the deck's pooled kill-round sample (an unkilled cell counts as 15, so a
    projection at a higher cap is an upper estimate). -> {deck: {"a", "b", "x": [rounds], "cpu", "games"}}."""
    acc = defaultdict(lambda: {"rows": [], "x": []})
    for pd in pass_dirs:
        with open(os.path.join(pd, "meta.json")) as f:
            meta = json.load(f)
        with open(os.path.join(pd, "batch.out"), errors="replace") as f:
            res = cg.parse_stdout(f.read())
        for name, m in meta["jobs"].items():
            r = res.get(name)
            wp = os.path.join(pd, name + ".wins")
            if r is None or not os.path.exists(wp):
                continue
            wins = cg.read_wins(wp)
            rounds = n = 0
            for gi in m["gis"]:
                if gi not in wins:
                    continue
                k = cg.kill_round(wins[gi][0], m["cap"])
                rounds += k if k is not None else m["cap"]
                n += 1
                acc[m["deck"]]["x"].append(k if k is not None else MAP_H)
            if n:
                acc[m["deck"]]["rows"].append((n, rounds, float(r["cpu"])))
    out = {}
    for d, v in acc.items():
        rows = v["rows"]
        snn = sum(n * n for n, _, _ in rows)
        snr = sum(n * r for n, r, _ in rows)
        srr = sum(r * r for _, r, _ in rows)
        snc = sum(n * c for n, _, c in rows)
        src = sum(r * c for _, r, c in rows)
        det = snn * srr - snr * snr
        a_, b_ = ((snc * srr - src * snr) / det, (src * snn - snc * snr) / det) if det > 0 else (-1, -1)
        if a_ < 0 or b_ < 0:
            a_, b_ = 0.0, sum(c for _, _, c in rows) / max(1, sum(r for _, r, _ in rows))
        out[d] = {"a": a_, "b": b_, "x": v["x"], "cpu": sum(c for _, _, c in rows),
                  "games": sum(n for n, _, _ in rows)}
    return out


def measured_cell_ms(mc, d, cap, fallback):
    """Projected cpu ms of one cell of deck d at max_turns `cap` from measured_costs (fallback when unmeasured)."""
    m = mc.get(d)
    if not m or not m["x"]:
        return fallback
    # Memoised per cap: the pooled sample has thousands of entries per deck and a plan asks once per CELL (millions
    # with bodies), so re-summing it each time made a v2 plan run for hours. Same value, computed once per (deck, cap).
    memo = m.setdefault("_mean_rounds", {})
    if cap not in memo:
        memo[cap] = sum(min(x, cap) for x in m["x"]) / len(m["x"])
    return m["a"] + m["b"] * memo[cap]


def cache_stats(schedules, tables, mapping_dir, without=True, cap_mode=DEFAULT_CAP, n=GAUNTLET_SEEDS):
    """How well the cache is used (USER 11-29: "it depends on us making good use of the cache"): cells stored (at 15
    vs below it), and for these control games' plan: lookups served from the cache, split by who the cells were
    measured for (this deck's own runs vs another consumer's), and keys shared across control games."""
    names = {s["deck"] for s in schedules}
    stored = Counter()
    for d in tables:
        for r in load_cache(d, mapping_dir).values():
            stored["cells"] += 1
            stored["at_15" if r["censor_at"] >= MAP_H else "below_15"] += 1
            stored["killed" if r["k_ctrl"] is not None else "unkilled"] += 1
    infos = key_infos(schedules, without)
    games_of = defaultdict(set)
    for sch in schedules:
        for g in sch["games"]:
            ks = game_keys(g, without)
            for a in ks["arms"].values():
                for k in a["full"] + [x for kk in a["without"].values() for x in kk]:
                    games_of[k].add((sch["deck"], g["gi"]))
    use = Counter()
    for d, t in sorted(tables.items()):
        cache = load_cache(d, mapping_dir)
        sid = stamp_id(cell_stamp(t))
        by_par = {p: opposite_seeds(t, p, n) for p in ("play", "draw")}
        for key, info in infos.items():
            if info.get("virtual") and sid not in COPY_SIDS:
                continue
            for g in by_par[info["parity"]]:
                st, _v, _c = classify_cell(key, info, g, cache, sid, infos, cap_mode)
                use[st] += 1
                if st == "cached":
                    rec = cache[(sid, key, g["gi"])]
                    mine = set(rec.get("for") or []) & names
                    use["cached_own" if mine else "cached_other"] += 1
    shared = [k for k, v in games_of.items() if len(v) > 1]
    return {"stored": dict(stored), "lookups": dict(use), "keys": len(games_of), "keys_shared": len(shared),
            "key_uses": sum(len(v) for v in games_of.values())}


def format_cache_stats(cs_):
    st, u = cs_["stored"], cs_["lookups"]
    return ("cache: %d cells stored (%d at 15, %d below 15; %d killed, %d unkilled); this plan's lookups: cached %d "
            "(%d measured for these control games, %d reused from another consumer), implied %d, needed %d, "
            "deferred %d, screened %d, base unwon %d; keys %d, %d shared by >= 2 control games (%d key uses)"
            % (st.get("cells", 0), st.get("at_15", 0), st.get("below_15", 0), st.get("killed", 0),
               st.get("unkilled", 0), u.get("cached", 0), u.get("cached_own", 0), u.get("cached_other", 0),
               u.get("implied", 0), u.get("needed", 0), u.get("deferred", 0), u.get("screened", 0),
               u.get("base_unwon", 0), cs_["keys"], cs_["keys_shared"], cs_["key_uses"]))


def cmd_cache_stats(a):
    schedules = apply_games_subset(load_schedules(a.schedule), read_games_subset(a.games_subset))
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    schedules = screens_for(a, schedules, tables)
    r = cache_stats(schedules, tables, a.mapping_dir, True, a.cap, a.gauntlet_seeds)
    fz = load_freeze(a.mapping_dir)
    print("mapping dir %s (%s)" % (a.mapping_dir, "freeze %s, src %s, binary %s" % (
        fz["version"], fz["src_tree"][:12], fz["binary_sha256"][:12]) if fz else "UNFROZEN"))
    print(format_cache_stats(r))
    if a.json:
        with open(a.json, "w") as f:
            json.dump(r, f, indent=1)


def screens_for(a, schedules, tables):
    """--body-copy / --body-fold for one command -> the (possibly folded) schedules. The deck classes read the
    FROZEN cards.json when the cache dir is frozen (what the replay plays with), else the checkout's."""
    fz = load_freeze(a.mapping_dir)
    cards_path = fz["data"]["cards"]["path"] if fz else os.path.join(ROOT, "src/cards/data/cards.json")
    set_body_screens(a.body_copy, a.body_fold, tables, cards_path)
    return apply_body_fold(schedules) if a.body_fold else schedules


def format_screens():
    b = BODY_SCREEN
    by = defaultdict(list)
    for d, c in sorted(b["decks"].items()):
        by[c].append(d)
    return ("body screens: copy %s (%s), fold %s" % (
        b["copy"], "; ".join("%s: %s" % (c, ", ".join(v)) for c, v in sorted(by.items())) or "no deck",
        "ON (approximation)" if b["fold"] else "off"))


def cmd_plan(a):
    schedules = apply_games_subset(load_schedules(a.schedule), read_games_subset(a.games_subset))
    ns = a.gauntlet_seeds
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    schedules = screens_for(a, schedules, tables)
    tree, fz = freeze_tree(a.mapping_dir)
    stale = {d: cg.stale_reasons(t, gauntlet[d], tree) for d, t in tables.items() if d in gauntlet}
    stale = {d: w for d, w in stale.items() if w}
    costs = deck_costs(gauntlet, tables)
    # A table with fewer than 20 seeds of a parity (the stage-1 20-seed baseline) is projected to 20 per parity.
    scale = {d: (ns // 2) / max(1, min(len(opposite_seeds(t, "play", ns)), len(opposite_seeds(t, "draw", ns))))
             for d, t in tables.items()}
    mc = measured_costs(a.cost_from) if a.cost_from else {}
    rows = []
    for wo, defer in ((False, False), (True, False), (True, True)):
        infos, cells, counts, bound = enumerate_cells(schedules, tables, wo, a.cap, a.mapping_dir, n=ns, defer=defer)
        play = sum(costs[d][0] * ARM_FACTOR * len(v) * scale[d] for d, v in cells.items()) / 3.6e6
        d3 = sum(costs[d][1] * ARM_FACTOR * len(v) * scale[d] for d, v in cells.items()) / 3.6e6
        if mc:
            caches = {d: load_cache(d, a.mapping_dir) for d in cells}
            sids = {d: stamp_id(cell_stamp(tables[d])) for d in cells}
            meas = {"new": 0.0, "rerun": 0.0}
            for d, v in cells.items():
                for key, gi, cap in v:
                    c = measured_cell_ms(mc, d, cap, costs[d][0] * ARM_FACTOR)
                    meas["rerun" if (sids[d], key, gi) in caches[d] else "new"] += c * scale[d] / 3.6e6
        else:
            meas = None
        counts = {d: {k: v * scale[d] for k, v in c.items()} for d, c in counts.items()}
        cells = {d: [None] * int(round(len(v) * scale[d])) for d, v in cells.items()}
        bound = {d: v * scale[d] for d, v in bound.items()}
        tot = defaultdict(int)
        for c in counts.values():
            for k, v in c.items():
                tot[k] += v
        rows.append((wo, infos, cells, tot, play, d3, bound, counts, defer, meas))
    ng = sum(len(s["games"]) for s in schedules)
    print("plan: %d schedule file(s) (%s), %d control games%s, gauntlet %d decks x %d seeds%s (baseline %s)"
          % (len(schedules), ", ".join(s["deck"] for s in schedules), ng,
             " (SUBSET %s)" % a.games_subset if a.games_subset else "", len(tables), ns,
             " (SUBSAMPLE: the first %d game indices)" % ns if ns != GAUNTLET_SEEDS else "", a.baseline_dir))
    short = {d: t for d, t in tables.items() if len(opposite_seeds(t, "play", ns)) < ns // 2
             or len(opposite_seeds(t, "draw", ns)) < ns // 2}
    if short:
        print("  NOTE: %d decks have fewer than %d seeds per parity (the stage-1 20-seed baseline): their cell counts "
              "below are PROJECTED to %d per parity; extend the baseline to %d first"
              % (len(short), GAUNTLET_SEEDS // 2, GAUNTLET_SEEDS // 2, GAUNTLET_SEEDS))
    if stale:
        print("  NOTE: %d baseline tables are STALE (%s) against %s: make refuses them"
              % (len(stale), ", ".join(sorted({w for ws in stale.values() for w in ws})),
                 "the freeze %s" % tree[:12] if fz else "HEAD:src (unfrozen cache dir)"))
    print("  cap mode: %s%s" % (a.cap, " (every cell at max_turns 15; a cell is independent of W)" if a.cap == "none"
                                 else " (early stop; a cell stored unwon below 15 is re-run by a later consumer)"))
    print("  " + format_screens())
    if mc:
        fit = sum(m["cpu"] for m in mc.values()) / 3.6e6
        print("  MEASURED cost model from %s: %d decks, %d games, %.1f core-hours of cpu (cpu = a + b * rounds per "
              "game, per deck; an unkilled cell counts as 15 at a higher cap)"
              % (", ".join(a.cost_from), len(mc), sum(m["games"] for m in mc.values()), fit))
    for wo, infos, cells, tot, play, d3, bound, _, defer, meas in rows:
        n = sum(len(v) for v in cells.values())
        label = ("PASS 1 of a parents-first make (--defer), full + 'without'" if defer else
                 "full schedules + 'without kind X'" if wo else "full schedules only")
        print("\n  %s: %d distinct keys; cells: needed %d, screened %.0f (rule 1), base unwon %.0f (S2), cached %.0f, "
              "implied %.0f, body copy %.0f (+ %.0f waiting on a needed body-free cell)%s"
              % (label, len(infos), n, tot.get("screened", 0), tot.get("base_unwon", 0), tot.get("cached", 0),
                 tot.get("implied", 0), tot.get("copied", 0), tot.get("copy_wait", 0),
                 ("; deferred %.0f (each later pass replays only those still needed once their parents are in)"
                  % tot.get("deferred", 0)) if defer else
                 "; a parents-first pass could save at most %.0f of them" % sum(bound.values())))
        print("    projected (x%.1f disrupted-game factor): %.2f core-hours at the SHIPPED play settings (S5 default) "
              "= %.2f h wall at %d threads;  d3 b10: %.2f core-hours = %.2f h" % (
                  ARM_FACTOR, play, play / a.threads, a.threads, d3, d3 / a.threads))
        nre = tot.get("needed_rerun", 0)
        if nre or tot.get("deferred_rerun", 0):
            print("    of them RE-RUNS of stored cells below this plan's cap: needed %.0f, deferred %.0f"
                  % (nre, tot.get("deferred_rerun", 0)))
        if meas is not None:
            m = meas["new"] + meas["rerun"]
            print("    MEASURED-cost projection: %.2f core-hours = %.2f h wall at %d threads (new cells %.2f, re-runs "
                  "%.2f)" % (m, m / a.threads, a.threads, meas["new"], meas["rerun"]))
    print("  " + format_cache_stats(cache_stats(schedules, tables, a.mapping_dir, True, a.cap, ns)))
    wo, infos, cells, tot, play, d3, bound, counts, _, _ = rows[1]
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
            j.update(BLOCK)
            if settings == "d3b10":
                j["depth"], j["budget_ms"] = 3, 10
            skip = sorted(set(range(lo, hi + 1)) - set(gis))
            if skip:
                j["skip_games"] = skip
            jobs.append(j)
            meta_jobs[name] = {"deck": d, "key": key, "cap": cap, "gis": gis, "stamp": cell_stamp(t)}
    return jobs, meta_jobs


def merge_extra_cells(cells, extra, decks):
    """Pool validation cells [{deck, key, gi}] into cells {deck: [(key, gi, cap)]} at max_turns 15 (V7). A cell the
    plan already needs below 15 (an early-stop cap) is RAISED to 15, never skipped: a validation cell must be played
    at 15 whatever the plan's cap (driver 2026-12-01, the chain cap kept by the cost rule). Decks not in `decks` are
    ignored. -> the number of cells added or raised."""
    have = {(d, k, gi): (d, i) for d, v in cells.items() for i, (k, gi, _c) in enumerate(v)}
    n = 0
    for e in extra:
        if e["deck"] not in decks:
            continue
        ck = (e["deck"], e["key"], e["gi"])
        if ck not in have:
            cells.setdefault(e["deck"], []).append((e["key"], e["gi"], MAP_H))
            have[ck] = (e["deck"], len(cells[e["deck"]]) - 1)
            n += 1
        else:
            d, i = have[ck]
            if cells[d][i][2] < MAP_H:
                cells[d][i] = (e["key"], e["gi"], MAP_H)
                n += 1
    return n


def cmd_make(a):
    gsub = read_games_subset(a.games_subset)
    schedules = apply_games_subset(load_schedules(a.schedule), gsub)
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    check_stale(tables, gauntlet, a.allow_stale, a.mapping_dir)
    schedules = screens_for(a, schedules, tables)
    # D = K' - K pairs a replay with ITS baseline game, so both must be played at the same settings (S5).
    off = [d for d, t in tables.items()
           if (a.settings == "d3b10") != (t["stamp"].get("depth") == 3 and t["stamp"].get("budget_ms") == 10)]
    if off:
        raise SystemExit("--settings %s does not match the baseline settings of %s: build the baseline with "
                         "`baseline make --settings %s`" % (a.settings, ", ".join(sorted(off)), a.settings))
    infos, cells, counts, _ = enumerate_cells(schedules, tables, not a.no_without, a.cap, a.mapping_dir,
                                              n=a.gauntlet_seeds, defer=a.defer)
    n_extra = 0
    if a.extra_cells:
        # Validation cells pooled into the same batch (V7: stored capped cells re-run at 15). Each is a normal cell at
        # max_turns 15, so ingest stores it and it supersedes the capped record (better()).
        with open(a.extra_cells) as f:
            extra = json.load(f)
        n_extra = merge_extra_cells(cells, extra, tables)
        infos = dict(infos)
    costs = deck_costs(gauntlet, tables)
    jobs, meta_jobs = build_manifest(cells, tables, gauntlet, costs, a.settings)
    os.makedirs(a.dir, exist_ok=True)
    with open(os.path.join(a.dir, "manifest.json"), "w") as f:
        json.dump({"jobs": jobs}, f, indent=1)
    head, dirty = cg.src_tree()
    tree, fz = freeze_tree(a.mapping_dir)
    with open(os.path.join(a.dir, "meta.json"), "w") as f:
        json.dump({"format": "ctrl-replay-run-v1", "src_tree": tree, "head_src_tree": head,
                   "src_dirty": dirty if fz is None else False, "settings": a.settings,
                   "baseline_dir": os.path.abspath(a.baseline_dir), "cap": a.cap,
                   "mapping_dir": os.path.abspath(a.mapping_dir), "freeze": fz,
                   "consumers": sorted({s_["deck"] for s_ in schedules}), "games_subset": gsub,
                   "gauntlet_seeds": a.gauntlet_seeds, "body_screen": dict(BODY_SCREEN), "jobs": meta_jobs}, f)
    n = sum(len(v["gis"]) for v in meta_jobs.values())
    nd = sum(c.get("deferred", 0) for c in counts.values())
    print("%d jobs, %d cells, %d gauntlet decks, %d keys -> %s/manifest.json (ONE pooled batch)%s%s"
          % (len(jobs), n, len(cells), len(infos), a.dir, ("; %d cells deferred to the next pass" % nd) if nd else "",
             ("; %d extra validation cells at 15" % n_extra) if n_extra else ""))
    print(format_screens())
    print("run (a BIG run: alone on the box, full concurrency), from the repo root:\n  " + run_command(a.dir, fz))


# -------------------------------------------------------------------------------------------------------------------
# ingest / assemble
# -------------------------------------------------------------------------------------------------------------------

def ingest_records(meta, wins_by_job, injects, consumers=None):
    """-> {deck: [cell record]} from a replay run. A cell missing from .wins is left out (an unfinished run).
    Provenance fields (not part of the cell key): "for" = the control decks the run was made for, "freeze" = the
    cache version and binary sha that played it."""
    out = defaultdict(list)
    fz = meta.get("freeze") or {}
    prov = {"for": sorted(consumers if consumers is not None else meta.get("consumers") or []),
            "freeze": {"version": fz.get("version"), "binary_sha256": fz.get("binary_sha256")} if fz else None}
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
                                   "applied": [applied[gi][i] for i in range(nparts)], "stamp": m["stamp"],
                                   **prov})
    return dict(out)


def launched_binary(d):
    """The binary a pass was launched with, from <dir>/launch.txt ("binary <path> ..."), or None."""
    p = os.path.join(d, "launch.txt")
    if not os.path.exists(p):
        return None
    with open(p) as f:
        for line in f:
            if line.startswith("binary "):
                b = line.split()[1]
                return b if os.path.isabs(b) else os.path.join(ROOT, b)
    return None


def check_run_freeze(meta, d, mapping_dir):
    """-> [reasons] a finished run may not go into this (frozen) cache: the run's tree, the binary that ran it."""
    fz = load_freeze(mapping_dir)
    if fz is None:
        return []
    why = []
    if meta.get("src_tree") != fz["src_tree"]:
        why.append("run src %s != freeze src %s" % (str(meta.get("src_tree"))[:12], fz["src_tree"][:12]))
    mfz = meta.get("freeze")
    if mfz and mfz.get("binary_sha256") != fz["binary_sha256"]:
        why.append("run made for binary %s, freeze is %s" % (mfz["binary_sha256"][:12], fz["binary_sha256"][:12]))
    b = launched_binary(d)
    if b is None:
        why.append("no launch.txt naming the binary that ran (launch with the frozen binary)")
    elif not os.path.exists(b) or sha256_file(b) != fz["binary_sha256"]:
        why.append("launched binary %s is not the frozen one (sha %s)" % (b, fz["binary_sha256"][:12]))
    return why


def cmd_ingest(a):
    with open(os.path.join(a.dir, "meta.json")) as f:
        meta = json.load(f)
    bad = sorted({m["deck"] for m in meta["jobs"].values() if m["stamp"]["src_tree"] != meta["src_tree"]})
    if a.allow_stale and is_shared_cache(a.mapping_dir):
        raise SystemExit("--allow-stale needs a scratch --mapping-dir (never a shared cache, %s)" % a.mapping_dir)
    if bad and not a.allow_stale:
        raise SystemExit("run src %s differs from the baseline stamp of %s: refusing"
                         % (meta["src_tree"][:12], ", ".join(bad)))
    why = check_run_freeze(meta, a.dir, a.mapping_dir)
    if why and not a.allow_stale:
        raise SystemExit("the run does not match the freeze of %s: %s" % (a.mapping_dir, "; ".join(why)))
    if not meta.get("freeze"):
        meta["freeze"] = load_freeze(a.mapping_dir)
    with open(os.path.join(a.dir, "batch.err"), errors="replace") as f:
        _games, injects, _play = cg.parse_stderr(f.read().splitlines())
    wins = {fn[:-5]: cg.read_wins(os.path.join(a.dir, fn)) for fn in os.listdir(a.dir) if fn.endswith(".wins")}
    recs = ingest_records(meta, wins, injects, cg._csv(a.consumers) if a.consumers else None)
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
    if st in ("needed", "copy_wait"):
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
        out.append(("without:" + kind, bd, [int(e["round"]) for e in effs
                                            if any(k != kind for k in (e.get("kinds") or [e.get("kind")]))]))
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


def assemble(schedules, tables, horizon=None, without=True, cap_mode=DEFAULT_CAP, mapping_dir=MAPPING_DIR,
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
                      "effects": [dict({"round": e["round"], "kind": e["kind"], "card": e["card"],
                                        "inject": e["inject"], "spec": e["spec"]},
                                       **({"kinds": e["kinds"], "parts": e["parts"]} if "parts" in e else {}))
                                  for e in g["effects"]],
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
                       "schedule_census": sch["census"], "cap_mode": cap_mode,
                       "games_subset": sch.get("games_subset"), "gauntlet_seeds": n}}
    # Every armed record keeps "arms"; prefix_k is the HEADLINE reading (reserve2, FoV per matchup) so that
    # control_score.py score reads the headline; the report re-selects every reading at its own horizon.
    return default_arm(doc) if games else doc


def cmd_assemble(a):
    schedules = apply_games_subset(load_schedules(a.schedule), read_games_subset(a.games_subset))
    gauntlet = cg.gauntlet()
    tables = load_gauntlet_tables(a.baseline_dir, cg._csv(a.decks), gauntlet)
    check_stale(tables, gauntlet, a.allow_stale, a.mapping_dir)
    schedules = screens_for(a, schedules, tables)
    res = assemble(schedules, tables, a.horizon, not a.no_without, a.cap, a.mapping_dir, a.partial,
                   a.gauntlet_seeds)
    res["census"]["body_screen"] = dict(BODY_SCREEN)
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


def is_wave_effect(e):
    """V12's "first Parallax Wave effect": a part played by the Wave (alone, or the loop), never a Wave BODY (under
    Opalescence the Wave is also a 4/4 blocker, which is not what V12 asks about)."""
    return any("Parallax Wave" in p.get("card", "") and p.get("kind") != "blocker" for p in effect_parts(e))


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
        if any(is_wave_effect(e) for g in res["games"] for e in g["effects"]):
            tw = truncated(res, is_wave_effect)
            lines.append("  E with the terms up to the first Parallax Wave effect (V12): %.3f   [%s %.3f]"
                         % (cs.score_report(tw, h, form)["E"], oth, cs.score_report(tw, h, oth)["E"]))
    byk = defaultdict(lambda: defaultdict(int))
    for g in res["games"]:
        for e in g["effects"]:
            for p in effect_parts(e):
                byk[p["kind"]][e["round"]] += 1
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


def loop_uncoupled(res):
    """The S9 caveat holds only for results built on the pre-2026-12-02 loop (`creature:all`: untargeted, not
    coupled to the replay's Wave); the `creature:loop...:via=wave` form closes it (harness doc section 12)."""
    return any(OLD_LOOP_RE.search(e.get("spec", "")) for g in res.get("games", []) for e in g.get("effects", []))


def format_arm_readings(rd, uncoupled=True):
    lab = {"a_reserve2": "(a) reserve2 Wave, FoV target per matchup  [HEADLINE]",
           "b_matchup": "(b) per matchup: Wave policy AND FoV target chosen per gauntlet deck (mild selection "
                        "optimism: chosen on the same 40 seeds)",
           "c_pair": "(c) per pair, clairvoyant best arm (an UPPER reading, not a plan a player can follow)",
           "d_greedy": "(d) greedy Wave, FoV target per matchup (reference)"}
    lines = ["", "  Wave policy and Force of Vigor target readings (S9 / S12; USER 11-29):"]
    if uncoupled:
        lines += [
             "    CAVEAT: the Wave + Opalescence loop starts at the round both are ours in OUR game, whatever the replay's",
             "    own Wave has spent, so a policy that empties the Wave before Opalescence (greedy, biggest) still gets the",
             "    loop for free. That inflates greedy and the best-of readings (b) and (c) against reserve2 (these results",
             "    use the old untargeted `creature:all` loop; the `creature:loop:via=wave` form closes it)."]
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
        txt += "\n" + "\n".join(format_arm_readings(rd, loop_uncoupled(res)))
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
# se-cost: the standard-error price of a subsample, from a finished run's per-pair values (v1: ee-stage2-results.json)
# -------------------------------------------------------------------------------------------------------------------

def subsample_results(res, gis=None, n=GAUNTLET_SEEDS):
    """A results document restricted to the control games `gis` (None: all) and the gauntlet seeds gi < n."""
    keep = None if gis is None else set(gis)

    def cut(bd):
        return {d: [r for r in recs if r["gi"] < n] for d, recs in bd.items()}
    games = [dict(g, gauntlet=cut(g["gauntlet"]), without={k: cut(bd) for k, bd in (g.get("without") or {}).items()})
             for g in res["games"] if keep is None or g["game"] in keep]
    return dict(res, games=games)


def crossed_boot_se(res, h, form, reps, seed):
    """Bootstrap se of E resampling BOTH the control games (within parity) and, independently, each gauntlet deck's
    seeds (within parity): the gauntlet seeds are shared by every control game, so their noise does not average out
    over games (a seed-fixed se ignores it). The two-way ("pigeonhole") bootstrap slightly over-states the variance
    (it counts the pair residual more than once), so this is a conservative figure."""
    import random
    rnd = random.Random(seed)
    blocks = defaultdict(list)                  # parity -> [(game, {deck: {gi: e}})]
    for g in res["games"]:
        w = cs.censor_w(g.get("w"), h)
        rounds = [int(e["round"]) for e in g["effects"]]
        per = {}
        for d, recs in g["gauntlet"].items():
            per[d] = {r["gi"]: cs.pair_score(w, rounds, [cs.delay(r.get("k"), x) for x in r["prefix_k"]], form)
                      for r in recs}
        blocks[bool(g["on_the_play"])].append(per)
    G = sum(len(v) for v in blocks.values())
    ests, per_deck = [], defaultdict(list)
    for _ in range(reps):
        tot = 0.0
        dk = defaultdict(float)
        for par, games in blocks.items():
            decks = sorted(games[0])
            gw = Counter(rnd.randrange(len(games)) for _ in games)
            for d in decks:
                gis = sorted(games[0][d])
                sw = Counter(rnd.choice(gis) for _ in gis)
                acc = 0.0
                for gi_, c in sw.items():
                    acc += c * sum(m * games[x][d][gi_] for x, m in gw.items())
                tot += acc / (len(gis) * len(decks))
                dk[d] += acc / len(gis)
        ests.append(tot / G)
        for d, v in dk.items():
            per_deck[d].append(v / G)

    def sd(xs):
        m = sum(xs) / len(xs)
        return math.sqrt(sum((x - m) ** 2 for x in xs) / (len(xs) - 1))
    pd = sorted(sd(v) for v in per_deck.values())
    return sd(ests), pd[len(pd) // 2]


def se_cost(res, h, form=None, designs=(), reps=200, seed=1):
    """-> [row] per design (label, gis, n): E, the report's seed-fixed se (between control games), the crossed se,
    the realised difference from the full design, and the seed-fixed se of each "without kind X" paired delta."""
    form = form or LEAD_FORM
    rows = []
    full = None
    for lab, gis, n in designs:
        r = subsample_results(res, gis, n)
        sg = [cs.score_game(g, h, form) for g in r["games"]]
        es = [x["e"] for x in sg]
        m, se, k = cg.mean_se(es)
        kinds = sorted({kk for x in sg for kk in x["e_without"]})
        dse = {kk: cg.mean_se([x["e_without"].get(kk, x["e"]) - x["e"] for x in sg]) for kk in kinds}
        sec, sed = crossed_boot_se(r, h, form, reps, seed) if reps else (None, None)
        row = {"label": lab, "games": k, "seeds": n, "E": m, "se_games": se, "se_crossed": sec,
               "se_deck_median": sed,
               "without_delta": {kk: {"delta": v[0], "se": v[1]} for kk, v in dse.items()}}
        if full is None:
            full = row
        row["diff_from_first"] = m - full["E"]
        rows.append(row)
    return rows


def format_se_cost(rows, form):
    lines = ["se cost of subsamples (form=%s; per-pair values of the results given; se_games = the report's "
             "convention, gauntlet seeds fixed; se_crossed = games AND gauntlet seeds resampled, conservative)" % form,
             "  (se E_d: the median over gauntlet decks of one deck's E_d se, crossed; the per-deck table's noise)",
             "  %-34s %6s %6s %8s %9s %10s %11s %10s %9s" % ("design", "games", "seeds", "E", "se_games",
                                                            "se_crossed", "se ratio", "E - first", "se E_d")]
    f0 = rows[0]
    for r in rows:
        lines.append("  %-34s %6d %6d %8.3f %9.4f %10s %11s %+10.4f %9s" % (
            r["label"], r["games"], r["seeds"], r["E"], r["se_games"],
            "%.4f" % r["se_crossed"] if r["se_crossed"] is not None else "-",
            "%.2fx/%s" % (r["se_games"] / f0["se_games"],
                          "%.2fx" % (r["se_crossed"] / f0["se_crossed"]) if r["se_crossed"] else "-"),
            r["diff_from_first"], "%.4f" % r["se_deck_median"] if r["se_deck_median"] is not None else "-"))
    kinds = sorted({k for r in rows for k in r["without_delta"]})
    if kinds:
        lines.append("  paired 'without kind X' deltas (E_without - E, per control game; se_games):")
        for r in rows:
            lines.append("    %-32s %s" % (r["label"], "  ".join(
                "-%s %+.3f +- %.4f" % (k, r["without_delta"][k]["delta"], r["without_delta"][k]["se"])
                for k in kinds if k in r["without_delta"])))
    return "\n".join(lines)


def cmd_se_cost(a):
    with open(a.results) as f:
        res = json.load(f)
    h = cs.check_horizon(a.horizon if a.horizon is not None else res.get("horizon", cs.DEFAULT_HORIZON))
    res = default_arm(res, h)                    # the headline reading (as `report`)
    gis = read_games_subset(a.games_subset)
    designs = [("all games x %d seeds" % GAUNTLET_SEEDS, None, GAUNTLET_SEEDS)]
    if gis:
        designs.append(("subset (%d games) x %d seeds" % (len(gis), GAUNTLET_SEEDS), gis, GAUNTLET_SEEDS))
    for n in a.gauntlet_seeds:
        check_gauntlet_seeds(n)
        designs.append(("all games x %d seeds" % n, None, n))
        if gis:
            designs.append(("subset (%d games) x %d seeds" % (len(gis), n), gis, n))
    rows = se_cost(res, h, a.form, designs, a.boot, a.seed)
    txt = format_se_cost(rows, a.form or LEAD_FORM)
    print(txt)
    if a.out:
        with open(a.out, "w") as f:
            f.write(txt + "\n")
        with open(a.out + ".json", "w") as f:
            json.dump({"results": a.results, "horizon": h, "form": a.form or LEAD_FORM, "boot": a.boot,
                       "rows": rows}, f, indent=1)


def cmd_games_subset(a):
    sch = load_schedules([a.schedule])[0]
    gis = make_games_subset(sch, a.n, a.seed)
    doc = {"format": SUBSET_FORMAT, "deck": sch["deck"], "schedule": a.schedule, "n": len(gis), "seed": a.seed,
           "how": "random.Random(%d): a sample of each parity (otp) in proportion to its games, sorted "
                  "(control_replay.make_games_subset)" % a.seed,
           "otp": {"play": sum(1 for g in sch["games"] if g["gi"] in set(gis) and g["otp"]),
                   "draw": sum(1 for g in sch["games"] if g["gi"] in set(gis) and not g["otp"])},
           "gis": gis}
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    with open(a.out, "w") as f:
        json.dump(doc, f, indent=1)
    print("%d of %d control games (%d on the play, %d on the draw) -> %s"
          % (len(gis), len(sch["games"]), doc["otp"]["play"], doc["otp"]["draw"], a.out))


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

def cmd_freeze(a):
    fz = make_freeze(a.mapping_dir, a.binary, a.src_tree, a.version, note=a.note)
    print("freeze %s: src %s, binary %s (sha %s); data copies: %s -> %s"
          % (fz["version"], fz["src_tree"][:12], fz["binary"], fz["binary_sha256"][:12],
             ", ".join("%s %s" % (k, v["sha256"][:12]) for k, v in fz["data"].items()),
             os.path.join(a.mapping_dir, FREEZE_FILE)))


def cmd_refresh(a):
    """The occasional UPDATE: a new cache version in its own dir, made current. The old dir is left as it is."""
    rel = os.path.join("logs/control-mode", "mapping-" + a.version)
    d = os.path.join(ROOT, rel)
    if os.path.exists(os.path.join(d, FREEZE_FILE)):
        raise SystemExit("%s already holds a freeze: pick a new --version" % d)
    fz = make_freeze(d, a.binary, a.src_tree, a.version, note=a.note)
    with open(MAPPING_CURRENT, "w") as f:
        f.write(rel + "\n")
    print("new cache version %s at %s (src %s, binary sha %s), now current (%s). Next: rebuild the baseline with the "
          "frozen binary (baseline make/ingest into a new --out), then plan / make / ingest as usual."
          % (a.version, rel, fz["src_tree"][:12], fz["binary_sha256"][:12], MAPPING_CURRENT))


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
    s.add_argument("--no-ee-perms", action="store_true",
                   help="v5 Q5 off: do not materialise our enchantments as `perm` objects (no src= / id= fields); "
                        "the pre-Q5 schedule, for an A/B")
    s.add_argument("--bodies", action="store_true",
                   help="emit `body` effects (our Opalescence-animated enchantments; design 5.6.1 step 2). Only "
                        "meaningful with a blocking replay (--ctrl-block); the key changes, so it is opt-in")
    s.add_argument("--body-merge", choices=BODY_MERGES, default=DEFAULT_BODY_MERGE,
                   help="with --bodies: one effect per same-round group of bodies (`bodies`), also folded into the "
                        "round's Opalescence deck-rule effect (`animating`, default), or none (one prefix per body)")

    def common(x):
        x.add_argument("--schedule", nargs="+", required=True)
        x.add_argument("--baseline-dir", default=BASELINE40)
        x.add_argument("--decks", default="")
        x.add_argument("--mapping-dir", default=None, help="default: the current cache version (mapping.current)")
        x.add_argument("--cap", choices=CAP_MODES, default=DEFAULT_CAP,
                       help="none (default): every cell at max_turns 15; chain / prefix: the early-stop caps")
        x.add_argument("--ctrl-block", choices=("none", "rule"), default=None,
                       help="blocking replays (design 5.6.1): our creatures (`body` effects) block with this policy; "
                            "part of the cell stamp")
        x.add_argument("--ctrl-attack", choices=("hold", "all"), default="hold",
                       help="with --ctrl-block: the gauntlet's attack policy (Q10 (b) hold, default; (a) all)")
        x.add_argument("--games-subset", default="",
                       help="a FIXED subset of the control games: a JSON file (list of gis or {\"gis\": [...]}, e.g. "
                            "logs/control-mode/subsets/ee50.json) or a comma list. Equal-weight means stay unbiased")
        x.add_argument("--body-copy", choices=BODY_COPY_MODES, default=DEFAULT_BODY_COPY,
                       help="resolve a gauntlet deck's body keys by copy of the body-free key: `exact` for decks that "
                            "can never attack, `evasion` (default) also for all-flying decks (measured exact; "
                            "logs/control-mode/v2-screen.md), `off`")
        x.add_argument("--body-fold", action="store_true",
                       help="APPROXIMATION (default off): no body-only prefix levels; a body-only effect is credited "
                            "with the next non-body effect (or as one last level)")
        x.add_argument("--gauntlet-seeds", type=int, default=GAUNTLET_SEEDS,
                       help="gauntlet games per deck: the first N game indices (N/2 per parity; default %d)"
                            % GAUNTLET_SEEDS)

    pl = sp.add_parser("plan")
    common(pl)
    pl.add_argument("--threads", type=int, default=len(os.sched_getaffinity(0)))
    pl.add_argument("--cost-from", nargs="+", default=[], help="finished replay pass dirs: project on their MEASURED "
                    "cpu (a + b * rounds per game, per deck) beside the x%.1f factor" % ARM_FACTOR)
    cst = sp.add_parser("cache-stats")
    common(cst)
    cst.add_argument("--json", default="")
    fr = sp.add_parser("freeze", help="name the freeze of a cache dir (binary + src tree + data copies)")
    fr.add_argument("--binary", required=True)
    fr.add_argument("--src-tree", required=True)
    fr.add_argument("--version", default="v1")
    fr.add_argument("--mapping-dir", default=None)
    fr.add_argument("--note", default="")
    rf = sp.add_parser("refresh", help="start a NEW cache version (new dir, new freeze) and make it current")
    rf.add_argument("--version", required=True)
    rf.add_argument("--binary", required=True)
    rf.add_argument("--src-tree", required=True)
    rf.add_argument("--note", default="")
    mk = sp.add_parser("make")
    mk.add_argument("dir")
    common(mk)
    mk.add_argument("--settings", choices=("play", "d3b10"), default="play")
    mk.add_argument("--no-without", action="store_true")
    mk.add_argument("--allow-stale", action="store_true")
    mk.add_argument("--extra-cells", default="", help="JSON [{deck, key, gi}]: also run these cells at max_turns 15 "
                    "in the same batch (validation, e.g. V7)")
    mk.add_argument("--defer", action="store_true", help="parents first: leave out cells a measured parent may imply; "
                    "re-run make after ingest for the next pass")
    ig = sp.add_parser("ingest")
    ig.add_argument("dir")
    ig.add_argument("--mapping-dir", default=None)
    ig.add_argument("--allow-stale", action="store_true")
    ig.add_argument("--consumers", default="", help="comma list of control decks the run was made for (provenance; "
                    "default: the run's meta)")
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

    sc_ = sp.add_parser("se-cost", help="the se price of a games subset / fewer gauntlet seeds, from a finished "
                        "run's per-pair values")
    sc_.add_argument("results")
    sc_.add_argument("--games-subset", default="")
    sc_.add_argument("--gauntlet-seeds", type=int, nargs="*", default=[])
    sc_.add_argument("--horizon", type=int, default=None)
    sc_.add_argument("--form", choices=cs.FORMS, default=None)
    sc_.add_argument("--boot", type=int, default=200, help="crossed bootstrap replicates (0: skip)")
    sc_.add_argument("--seed", type=int, default=1)
    sc_.add_argument("--out", default="")
    gs_ = sp.add_parser("games-subset", help="write a fixed, parity-stratified random subset of a schedule's games")
    gs_.add_argument("--schedule", required=True)
    gs_.add_argument("--n", type=int, required=True)
    gs_.add_argument("--seed", type=int, default=20261202)
    gs_.add_argument("--out", required=True)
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
    BLOCK.clear()
    if getattr(a, "ctrl_block", None):
        BLOCK.update({"ctrl_block": a.ctrl_block, "ctrl_attack": a.ctrl_attack})
    if getattr(a, "mapping_dir", "unset") is None:
        a.mapping_dir = default_mapping_dir()
    if a.cmd in ("plan", "make", "assemble", "cache-stats"):
        check_gauntlet_seeds(a.gauntlet_seeds)
    if a.cmd == "se-cost":
        return cmd_se_cost(a)
    if a.cmd == "games-subset":
        return cmd_games_subset(a)
    if a.cmd == "cache-stats":
        return cmd_cache_stats(a)
    if a.cmd == "freeze":
        return cmd_freeze(a)
    if a.cmd == "refresh":
        return cmd_refresh(a)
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
