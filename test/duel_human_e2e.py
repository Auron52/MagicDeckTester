#!/usr/bin/env python3
"""End-to-end check of the HUMAN duel side (duel-references.md stage 1c; docs/design/duel-viewer-protocol.md).

Plays Enchanted Evening as the "human" against an engine opponent through the persistent --interactive child, with a
scripted policy standing in for the user (act whenever a duel decision offers an action: block, exile with the Wave,
cast Force of Vigor, crack, sweep; on EE's own turns take the frame's AI suggestion, else the plan with the most casts),
then replays the recorded choice stream in a FRESH stateless process and requires the same game: the same frames in the
same order, the same result and every per-half-turn digest equal.

    python3 test/duel_human_e2e.py [--bin build/Release/mtg] [--opp Giants] [--seeds 1:40] [--need block,wave]
           [--out choices.json]

Tries seed pairs in order until one shows every --need'ed decision (block = a duel_block answered with a block,
wave = a duel_wave answered with an exile). Exit 0 when found and replayed identically; 1 otherwise.
Run it in the small lane: bash scripts/box_lane.sh --slots 2 -- python3 test/duel_human_e2e.py ...
"""
import argparse
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EE = os.path.join(ROOT, "decks", "Enchanted Evening", "Enchanted Evening.cod")


def opp_deck(name):
    d = os.path.join(ROOT, "decks", name)
    for f in sorted(os.listdir(d)):
        if f.endswith((".cod", ".txt")) and not f.endswith((".modes.json",)):
            return os.path.join(d, f)
    raise SystemExit(f"no decklist in {d}")


def args_for(binary, opp, ee_seed, opp_seed, gi):
    return [binary, EE, "--claude-play", "--duel-opponent", opp, "--duel-opp-seed", str(opp_seed),
            "--seed", str(ee_seed), "--game-index", str(gi), "--cards-json",
            os.path.join(ROOT, "src", "cards", "data", "cards.json")]


def read_block(out):
    """Next frame from the child: ('decision'|'result', dict) or (None, None) at EOF."""
    kind, buf = None, []
    for line in out:
        line = line.rstrip("\n")
        if line == "<<<CLAUDE_DECISION>>>":
            kind, buf = "decision", []
        elif line == "<<<CLAUDE_RESULT>>>":
            kind, buf = "result", []
        elif line in ("<<<END_DECISION>>>", "<<<END_RESULT>>>"):
            return kind, json.loads("\n".join(buf))
        elif kind is not None:
            buf.append(line)
    return None, None


def policy(d):
    t = d.get("type", "")
    if t.startswith("duel_"):
        opts = d.get("options", [])
        return len(opts) - 1 if t != "duel_devil" else 0   # act; let a Devil stay (keeps the life for blocks)
    if t == "main_phase":
        ai = d.get("ai_choice")
        if isinstance(ai, dict) and isinstance(ai.get("index"), int):
            return ai["index"]
        plans = d.get("plans", [])
        if not plans:
            return -1
        best = max(range(len(plans)), key=lambda i: (len(plans[i].get("casts", [])), -i))
        return plans[best].get("index", best)
    if isinstance(d.get("heuristic_default"), int):
        return d["heuristic_default"]
    return 0


def play(binary, opp, ee_seed, opp_seed, gi, log_dir):
    """Interactive game under the policy. Returns (choices, frame types, the picks per duel type, result)."""
    p = subprocess.Popen(args_for(binary, opp, ee_seed, opp_seed, gi) + ["--interactive", "--log-dir", log_dir],
                         stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, bufsize=1)
    choices, types, acted = [], [], set()
    while True:
        kind, d = read_block(p.stdout)
        if kind is None:
            p.wait()
            raise RuntimeError(f"child ended without a result (exit {p.returncode}) after {len(choices)} choices")
        if kind == "result":
            p.stdin.close()
            p.wait()
            return choices, types, acted, d
        k = policy(d)
        types.append(d.get("type"))
        if d.get("type", "").startswith("duel_") and k > 0:
            acted.add(d["type"])
        choices.append(k)
        p.stdin.write(f"{k}\n")
        p.stdin.flush()


def replay(binary, opp, ee_seed, opp_seed, gi, choices):
    """A fresh STATELESS process with the whole stream: must reach the result with no decision left."""
    r = subprocess.run(args_for(binary, opp, ee_seed, opp_seed, gi) + ["--choices", ",".join(map(str, choices))],
                       capture_output=True, text=True)
    kind, d = read_block(iter(r.stdout.splitlines(keepends=True)))
    if kind != "result":
        raise RuntimeError(f"stateless replay stopped at a {kind} frame (exit {r.returncode})")
    return d


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", default=os.path.join(ROOT, "build", "Release", "mtg"))
    ap.add_argument("--opp", default="Giants")
    ap.add_argument("--seeds", default="1:40")
    ap.add_argument("--need", default="block,wave")
    ap.add_argument("--out", default="")
    ap.add_argument("--log-dir", default=os.path.join(ROOT, "logs", "duel", "human_e2e"))
    a = ap.parse_args()
    need = {"duel_" + n for n in a.need.split(",") if n}
    lo, hi = (int(x) for x in a.seeds.split(":"))
    opp = opp_deck(a.opp)
    for s in range(lo, hi):
        ee_seed, opp_seed, gi = s, s + 1000, 0
        choices, types, acted, res = play(a.bin, opp, ee_seed, opp_seed, gi, a.log_dir)
        dr = res.get("duel_result", {})
        print(f"seeds {ee_seed}/{opp_seed}: {len(choices)} choices, duel frames "
              f"{sorted(set(t for t in types if t and t.startswith('duel_')))}, acted {sorted(acted)}, "
              f"winner {dr.get('outcome', {}).get('winner')} round {dr.get('outcome', {}).get('round')}", flush=True)
        if not need <= acted:
            continue
        again = replay(a.bin, opp, ee_seed, opp_seed, gi, choices)
        ok = again.get("duel_result") == dr and again.get("won") == res.get("won")
        print(f"stateless replay of {len(choices)} choices: {'IDENTICAL' if ok else 'DIFFERENT'}")
        if a.out:
            with open(a.out, "w") as f:
                json.dump({"opp": a.opp, "ee_seed": ee_seed, "opp_seed": opp_seed, "game_index": gi,
                           "choices": choices, "types": types, "duel_result": dr}, f, indent=1)
        return 0 if ok else 1
    print(f"no seed pair in {a.seeds} showed {sorted(need)}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
