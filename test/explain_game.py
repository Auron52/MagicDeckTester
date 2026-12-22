#!/usr/bin/env python3
"""Explain ONE changed regression game by diffing its old vs new line, turn by turn.

The audit gate (audit_changed_games.py) reports *that* a searched-depth game changed
(e.g. `gi87: 5->4`, `gi206: 4->5`); this tool shows *why*. It re-runs the single game
deterministically under the baseline binary AND the current binary, then prints an
aligned per-turn diff (lands / spells+targets / attacks / opponent life) plus:

  * whether the DRAWS DIVERGE  -> the change is a different PHYSICAL game (a fetch/shuffle
    resolved differently): variance, not a like-for-like quality change; and
  * a classification hint for a slower line (churn vs real -- run classify_turn_later.sh).

The baseline ("old") binary is the code that produced the committed ground truth. It is
saved by `regression.sh --accept` as logs/snapshots/<mode>-baseline; if that snapshot is
absent (e.g. a fresh clone) the NEW line is still shown, with instructions to obtain a
baseline. Point --old-bin at any snapshot (see test/snapshot_bin.sh) to force a diff.

Usage:
    python3 test/explain_game.py <mode> <key> <gi> [--old-bin P] [--new-bin P] [--budget-ms B]
    # e.g. python3 test/explain_game.py regression antilife_regression_d3_s2002 206

It is also imported by audit_changed_games.py, which calls diff_game(...) inline for every
searched-depth SLOWER game so the diff is in the audit output by default.
"""
import sys, os, re, json, glob, tempfile, shutil, subprocess
from snapshot_replay_env import baseline_environment

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
CASES = os.path.join(HERE, "regression_cases.sh")


# ---- resolve deck/profile/depth/seed/budget from a <deck>_<mode>_d<depth>_s<seed> key -------
def load_cases(path=CASES):
    txt = open(path).read()

    def amap(name):
        m = re.search(r"declare -A " + name + r"=\((.*?)\n\)", txt, re.S)
        if not m:
            return {}
        # Values are shell-quoted and may contain SPACES ("decks/Mirrorwing Dragon/..."); a bare
        # \S+ truncated those at the first space and every mirrorwing explain failed with
        # "could not run the current binary". Prefer the quoted form; fall back to unquoted.
        out = dict(re.findall(r'\[(\w+)\]="([^"]+)"', m.group(1)))
        for k, v in re.findall(r"\[(\w+)\]=([^\s\"]+)", m.group(1)):
            out.setdefault(k, v)
        return out

    def arr(name):
        m = re.search(name + r"=\((.*?)\n\)", txt, re.S)
        return re.findall(r'"([^"]+)"', m.group(1)) if m else []

    return dict(
        DECK_FILE=amap("DECK_FILE"), DECK_PROF=amap("DECK_PROF"),
        cases={"smoke": arr("SMOKE_CASES"), "regression": arr("REGRESSION_CASES"),
               "overnight": arr("OVERNIGHT_CASES")})


def resolve(mode, key, cfg):
    m = re.match(r"^(.*)_(smoke|regression|overnight)_d(\d+)_s(\d+)$", key)
    if not m:
        raise ValueError(f"cannot parse key '{key}'")
    deck, kmode, depth, seed = m.group(1), m.group(2), int(m.group(3)), int(m.group(4))
    if kmode != mode:
        raise ValueError(f"key mode '{kmode}' != '{mode}'")
    # The completed run's job owns its actual play settings. In particular a matrix d5 row
    # omits depth so value_play supplies it (FiveColour is d7); pinning d5 + ignore-play-profile
    # reproduced a different game and falsely looked like budget recovery at seed3146/GI143.
    manifest = os.path.join(ROOT, "test", "logs", mode, "manifest.json")
    if os.path.exists(manifest):
        with open(manifest) as f:
            matches = [j for j in json.load(f).get("jobs", []) if j.get("name") == key]
        if len(matches) > 1:
            raise ValueError(f"duplicate saved manifest job '{key}'")
        if matches:
            j = matches[0]
            return dict(deck=deck, deckfile=j["deck"], profile=j["profile"],
                        depth=j.get("depth"), seed=j["seed"], budget=j["budget_ms"],
                        twohg=deck.endswith("2hg"), job=j)
    budget = None
    games = None
    game_index = 0
    for line in cfg["cases"].get(mode, []):
        f = line.split()
        if f[0] == deck and int(f[1]) == depth and int(f[2]) == seed:
            budget = int(f[4]); games = int(f[3]); game_index = int(f[5]) if len(f) > 5 else 0; break
    if budget is None:
        raise ValueError(f"no {mode} case for {deck} d{depth} s{seed}")
    # "<deck>2hg" 2HG variant cases (see regression_cases.sh): the deck file/profile are the
    # BASE deck's; the game setup (starting_life 30 + opponent_heads 2) rides as env on the
    # re-run so the reproduction plays the same game the manifest did.
    base = deck[:-3] if deck.endswith("2hg") else deck
    j = dict(name=key, deck=cfg["DECK_FILE"][base], profile=cfg["DECK_PROF"][base],
             games=games, seed=seed, budget_ms=budget if depth > 0 else 0)
    if game_index:
        j["game_index"] = game_index
    if depth != 5:
        j.update(depth=depth, ignore_play_profile=True)
    if deck.endswith("2hg"):
        j.update(starting_life=30, opponent_heads=2)
    if depth > 0 and budget == 0:
        j["abandon_units"] = 2000000
    return dict(deck=deck, deckfile=j["deck"], profile=j["profile"],
                depth=j.get("depth"), seed=seed, budget=j["budget_ms"],
                twohg=deck.endswith("2hg"), job=j)


def single_game_job(r, gi):
    """Retain all semantic job fields; only select one actual seed/global index."""
    j = dict(r["job"])
    offset = gi - j.get("game_index", 0)
    if offset < 0 or offset >= j["games"]:
        raise ValueError(f"GI {gi} outside saved job's range")
    j.update(games=1, seed=j["seed"] + offset, game_index=gi, budget_ms=r["budget"])
    j.pop("weight", None)   # scheduling has no meaning in a one-game process
    return j


# ---- run one game under a binary, parse its per-turn line ------------------------------------
def run_game(binary, r, gi, baseline=False):
    tmp = tempfile.mkdtemp(prefix="explain_")
    try:
        manifest = os.path.join(tmp, "manifest.json")
        traces = os.path.join(tmp, "traces")
        with open(manifest, "w") as f:
            json.dump({"jobs": [single_game_job(r, gi)]}, f)
        cmd = [binary, "--batch", manifest, "--threads", "1",
               "--game-log-dir", os.path.join(tmp, "wins"), "--game-trace-dir", traces]
        # A saved baseline binary can predate additions to cards.json. Feeding it the
        # current file makes its parser fail before the old game can be explained
        # (e.g. the pre-Merfolk binary rejects today's Islandwalk keyword). The
        # snapshot's commit and dirty diff identify the card data it was built
        # against. New decks commonly add definitions before their first commit;
        # feeding only git-show HEAD cards makes the old replay silently play a
        # different game (or fail to load a card) while claiming a line diff.
        if baseline:
            meta = binary + ".meta"
            if os.path.isfile(meta):
                with open(meta) as f:
                    match = re.search(r"^git_hash=([0-9a-f]+)$", f.read(), re.M)
                if match:
                    cards = subprocess.run(
                        ["git", "show", f"{match.group(1)}:src/cards/data/cards.json"],
                        cwd=ROOT, capture_output=True)
                    if cards.returncode == 0:
                        old_cards = os.path.join(tmp, "src", "cards", "data", "cards.json")
                        os.makedirs(os.path.dirname(old_cards), exist_ok=True)
                        with open(old_cards, "wb") as f:
                            f.write(cards.stdout)
                        diff_path = binary + ".diff"
                        if os.path.isfile(diff_path):
                            with open(diff_path) as f:
                                diff = f.read()
                            marker = "diff --git a/src/cards/data/cards.json b/src/cards/data/cards.json"
                            start = diff.find(marker)
                            if start >= 0:
                                end = diff.find("\ndiff --git ", start + len(marker))
                                section = diff[start:] if end < 0 else diff[start:end + 1]
                                applied = subprocess.run(["patch", "-p1", "-d", tmp], input=section,
                                                         text=True, capture_output=True)
                                if applied.returncode != 0:
                                    raise RuntimeError(f"could not restore snapshot cards.json: {applied.stderr.strip()}")
                        cmd.extend(["--cards-json", old_cards])
        env = baseline_environment(binary, os.environ) if baseline else os.environ.copy()
        # This replay is explanatory, after the batch has already recorded the
        # score. A pathological single game must not hold the entire tier's
        # audit indefinitely (Merfolk overnight s4028/gi24 did so in 2026-11).
        timeout = int(os.environ.get("MTG_EXPLAIN_TIMEOUT_SECONDS", "90"))
        try:
            result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True,
                                    env=env, timeout=timeout)
        except subprocess.TimeoutExpired as ex:
            raise RuntimeError(f"single-game trace exceeded {timeout}s: {ex.cmd[0]}") from ex
        if result.returncode != 0:
            raise RuntimeError(f"replay exited {result.returncode}: {result.stderr.strip()}")
        logs = glob.glob(os.path.join(traces, "*.json"))
        if not logs:
            return None
        if len(logs) != 1:
            raise RuntimeError(f"replay produced {len(logs)} traces for one game")
        return parse_log(logs[0])
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def parse_log(path):
    with open(path) as f:
        d = json.load(f)
    res = d.get("result") or {}
    win = res.get("turn") if res.get("winner") not in (None, "none") else None
    turns = {}
    for t in d.get("turns", []):
        tn = t.get("turn")
        e = turns.setdefault(tn, dict(lands=[], casts=[], attacked=False, draws=[], opp=None))
        for a in t.get("actions", []):
            ty, nm = a.get("type"), a.get("cardName", "?")
            if ty == "DRAW":
                e["draws"].append(nm)
            elif ty == "PLAY_LAND":
                e["lands"].append(nm)
            elif ty == "CAST_SPELL":
                tg = a.get("targets")
                tgt = " -> " + ",".join(x.get("cardName", "?") for x in tg) if tg else ""
                mp = a.get("manaPaid", "")
                alt = " " + mp if mp.startswith("(alt") else ""
                e["casts"].append(nm + alt + tgt)
            elif ty == "ATTACK":
                e["attacked"] = True
        ba = t.get("boardAfter") or {}
        if "opponentLife" in ba:
            e["opp"] = ba["opponentLife"]
    opening = [c.get("cardName", "?") for c in d.get("openingHand", [])]
    draws = [(tn, c) for tn in sorted(turns) for c in turns[tn]["draws"]]  # ordered post-keep draws
    return dict(win=win, turns=turns, opening=opening, draws=draws)


# ---- format one turn + diff two parsed games ------------------------------------------------
def turn_str(e):
    parts = []
    if e["lands"]:
        parts.append("land " + "/".join(e["lands"]))
    parts += e["casts"]
    if e["attacked"]:
        parts.append("ATTACK")
    s = "; ".join(parts) if parts else "(nothing)"
    if e["opp"] is not None:
        s += f"   [opp {e['opp']}]"
    return s


def wt(w):
    return "loss" if not w else f"T{w}"


def diff_game(mode, key, gi, old_bin=None, new_bin=None, budget_ms=None):
    """Return a formatted old-vs-new per-turn diff string for one game. Never raises."""
    try:
        cfg = load_cases()
        r = resolve(mode, key, cfg)
    except Exception as ex:
        return f"    [explain: cannot resolve {key} gi{gi}: {ex}]"
    if budget_ms is not None:
        r["budget"] = budget_ms
    if new_bin is None:
        new_bin = (os.path.join(ROOT, f"test/logs/{mode}/mtg.run")
                   if os.path.exists(os.path.join(ROOT, f"test/logs/{mode}/mtg.run"))
                   else os.path.join(ROOT, "build/Release/mtg"))
    if old_bin is None:
        cand = os.path.join(ROOT, f"logs/snapshots/{mode}-baseline")
        old_bin = cand if os.path.exists(cand) else None

    actual_seed = r["seed"] + gi - r["job"].get("game_index", 0)
    depth_label = f"d{r['depth']}" if r["depth"] is not None else "depth from play profile"
    seedline = f"    explain {key} gi{gi}  (seed {actual_seed}, {depth_label}, {r['budget']}ms)"
    new = run_game(new_bin, r, gi) if new_bin and os.path.exists(new_bin) else None
    old = run_game(old_bin, r, gi, baseline=True) if old_bin and os.path.exists(old_bin) else None

    out = [seedline]
    if new is None:
        return "\n".join(out + ["    [explain: could not run the current binary]"])

    if old is None:
        out.append(f"      NEW line (baseline binary unavailable -- win {wt(new['win'])}):")
        out += _one_sided(new)
        out.append("      >> for an old-vs-new diff, save a baseline once with "
                   "`regression.sh <mode> --accept` (snapshots logs/snapshots/<mode>-baseline),")
        out.append("         or pass --old-bin <snapshot> (see test/snapshot_bin.sh).")
        return "\n".join(out)

    out.append(f"      win turn:  old {wt(old['win'])}  ->  new {wt(new['win'])}")

    # Physical-game divergence, in two forms. The kept hand ignores order (a hand is a set); a
    # mid-game draw sequence is ordered (you draw one per turn). Either means the two lines are
    # not a clean like-for-like -- a decision changed which cards were kept or shuffled up.
    kept_diverge = sorted(old["opening"]) != sorted(new["opening"])
    draw_div = None
    if not kept_diverge:
        for (ot, oc), (nt, nc) in zip(old["draws"], new["draws"]):
            if oc != nc:
                draw_div = (ot, oc, nc); break
    if kept_diverge:
        out.append(f"      KEPT HANDS DIFFER -> the mulligan/bottom decision diverged (a downstream")
        out.append(f"        effect of the change); these are DIFFERENT PHYSICAL GAMES, not like-for-like.")
        out.append(f"          old kept: {', '.join(sorted(old['opening']))}")
        out.append(f"          new kept: {', '.join(sorted(new['opening']))}")
    elif draw_div is not None:
        out.append(f"      DRAWS DIVERGE from T{draw_div[0]} (old drew '{draw_div[1]}' vs new '{draw_div[2]}')")
        out.append(f"        -> a fetch/shuffle resolved differently; physically different from there on.")
    else:
        out.append("      kept hand + draws IDENTICAL -> a clean like-for-like LINE change.")

    for tn in sorted(set(old["turns"]) | set(new["turns"])):
        oe, ne = old["turns"].get(tn), new["turns"].get(tn)
        os_ = turn_str(oe) if oe else "(no turn)"
        ns_ = turn_str(ne) if ne else "(no turn)"
        if os_ == ns_:
            out.append(f"      T{tn}=  {os_}")
        else:
            out.append(f"      T{tn}   old: {os_}")
            out.append(f"      T{tn}   new: {ns_}")

    # Verdict hint under the loss-penalized metric (a game unwon by the horizon scores max_turns+1).
    # A game going from a win to unwon is NOT a special category -- it is just the MAXIMAL slowdown, so
    # it folds into SLOWER; a win from a prior loss folds into FASTER. For any SLOWER game the budget
    # test (classify_turn_later) is authoritative -- always point to it, with the divergence as context.
    old_win, new_win = bool(old["win"]), bool(new["win"])
    slower = (old_win and not new_win) or (old_win and new_win and (new["win"] > old["win"]))
    faster = (new_win and not old_win) or (old_win and new_win and (new["win"] < old["win"]))
    if slower:
        out.append(f"      >> SLOWER -> classify: bash test/classify_turn_later.sh {mode}")
        out.append("         recovers at higher budget = churn (benign search truncation);")
        out.append("         persists + divergence above = variance (different physical game);")
        out.append("         persists + identical draws = a REAL slowdown (inspect the first differing turn).")
        if not new_win:
            out.append("         (now unwon by the horizon = the maximal slowdown under the loss=max_turns+1 metric.)")
    elif faster:
        out.append("      >> FASTER -> improvement.")
    return "\n".join(out)


def _one_sided(g):
    return [f"      T{tn}: {turn_str(g['turns'][tn])}" for tn in sorted(g["turns"])]


# ---- CLI ------------------------------------------------------------------------------------
def main():
    args = [a for a in sys.argv[1:]]
    def opt(name):
        if name in args:
            i = args.index(name); v = args[i + 1]; del args[i:i + 2]; return v
        return None
    old_bin = opt("--old-bin")
    new_bin = opt("--new-bin")
    budget = opt("--budget-ms")
    pos = [a for a in args if not a.startswith("--")]
    if len(pos) < 3:
        print(__doc__); sys.exit(2)
    mode, key, gi = pos[0], pos[1], int(pos[2])
    print(diff_game(mode, key, gi, old_bin=old_bin, new_bin=new_bin,
                    budget_ms=int(budget) if budget else None))


if __name__ == "__main__":
    main()
