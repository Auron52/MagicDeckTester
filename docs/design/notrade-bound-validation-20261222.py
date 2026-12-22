#!/usr/bin/env python3
"""Reproducible pooled census/A-B for the no-trade payment bound; prepare or report."""
import argparse
from collections import defaultdict
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts"))
import suite_gate as suite
from analyze_deck import LoadDeckCounts

OUT = ROOT / "build/scratch/notrade-cantrips-20261222"
FLAG = "MTG_PAY_REFINE_NOTRADE_BOUND"
DIAG = FLAG + "_DIAG"
PARAMS = ("etb_untap_lands", "untap_x_mana_sources", "mana_requires_land_subtype",
          "untap_creature_cost", "untap_target_creature_cost",
          "soulbond_grants_untap_self_cost", "untap_pump_cost")


def prepare(seed_shift=0):
    cards = {c["name"]: c for c in json.loads((ROOT / "src/cards/data/cards.json").read_text())["cards"]}
    files, profiles = suite._read_map("DECK_FILE"), suite._read_map("DECK_PROF")
    decks = []
    for key, path in files.items():
        names = set(LoadDeckCounts(ROOT / path)) | set(LoadDeckCounts(ROOT / path, "side"))
        hits = sorted(n for n in names if any(cards.get(n, {}).get("parameters", {}).get(p) for p in PARAMS))
        if hits:
            decks.append(dict(key=key, deck=path, profile=profiles[key], untappers=hits))
    jobs = []
    for deck in decks:
        common = dict(deck=deck["deck"], profile=deck["profile"], max_turns=8)
        for row, depth, budget, seed, count in (
            ("d0", 0, 0, 96300001, 64), ("d3", 3, 10, 96301001, 64),
            ("play", None, None, 96302001, 64), ("2hg", None, None, 96303001, 32)):
            job = dict(common, name=f"diag__{deck['key']}_{row}", seed=seed, games=count,
                       flags={FLAG: False, DIAG: True})
            if depth is not None:
                job.update(depth=depth, budget_ms=budget, ignore_play_profile=True)
            if row == "2hg":
                job.update(starting_life=30, opponent_heads=2)
            jobs.append(job)
        for row, base, count in (("std", 96400001, 512), ("2hg", 96410001, 128)):
            for offset in range(0, count, 16):
                # Same physical seeds/indices; rotate first arm by chunk. Allow
                # paired arms to run together so the second cannot inherit a quiet tail.
                order = ("off", "on") if (offset // 16) % 2 == 0 else ("on", "off")
                for arm in order:
                    job = dict(common, name=f"{arm}__{deck['key']}_{row}_{offset}",
                               seed=base + offset, game_index=offset, games=16,
                               same_seed_inflight=0, flags={FLAG: arm == "on", DIAG: False})
                    if row == "2hg":
                        job.update(starting_life=30, opponent_heads=2)
                    jobs.append(job)
    # Verify independence within each deck/format/arm and exact pairing.
    for job in jobs:
        job["seed"] += seed_shift
    identities = defaultdict(set)
    for job in jobs:
        arm, rest = job["name"].split("__", 1)
        if arm == "diag":
            continue
        key, fmt, _ = rest.rsplit("_", 2)
        for i in range(job["games"]):
            identity = (job["seed"] + i, job["game_index"] + i)
            assert identity not in identities[key, fmt, arm]
            identities[key, fmt, arm].add(identity)
    for key, fmt, arm in identities:
        assert identities[key, fmt, "off"] == identities[key, fmt, "on"]
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "manifest.json").write_text(json.dumps({"jobs": jobs}, indent=1) + "\n")
    inputs = [ROOT / "src/cards/data/cards.json", ROOT / "src/ai/data/heuristic_defaults.env",
              ROOT / "test/regression_cases.sh"]
    for deck in decks:
        inputs += sorted((ROOT / deck["deck"]).parent.glob("*"))
    pins = {str(p.relative_to(ROOT)): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in inputs if p.is_file()}
    receipt = dict(commit=subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                   source=subprocess.check_output(["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True).strip(),
                   manifest_sha256=hashlib.sha256((OUT / "manifest.json").read_bytes()).hexdigest(),
                   decks=decks, jobs=len(jobs), games=sum(j["games"] for j in jobs), inputs=pins)
    (OUT / "inputs.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps({k: v for k, v in receipt.items() if k != "inputs"}, indent=2))


def report():
    manifest = json.loads((OUT / "manifest.json").read_text())["jobs"]
    receipt = json.loads((OUT / "inputs.json").read_text())
    assert hashlib.sha256((OUT / "manifest.json").read_bytes()).hexdigest() == receipt["manifest_sha256"]
    for path, digest in receipt["inputs"].items():
        assert hashlib.sha256((ROOT / path).read_bytes()).hexdigest() == digest, path
    staged = json.loads((OUT / "STAGED.json").read_text())
    assert not staged["src_dirty"]
    assert staged["src_tree"] == staged["bin_src_tree"] == receipt["source"]
    run = (OUT / "STAGED.json").resolve().parent
    assert hashlib.sha256((run / "bin/mtg").read_bytes()).hexdigest() == staged["bin_sha256"]
    assert json.loads((run / "manifest.json").read_text())["jobs"] == manifest
    for path, digest in receipt["inputs"].items():
        if path.startswith(("src/", "decks/")):
            assert hashlib.sha256((run / path).read_bytes()).hexdigest() == digest, path
    text = (OUT / "batch.stdout").read_text()
    err = (OUT / "batch.stderr").read_text()
    outcomes = {}
    for job, gi, turn in re.findall(r"\[win\] job=(\S+) gi=(\d+) wt=(-?\d+)", err):
        identity = (job, int(gi))
        assert identity not in outcomes, identity
        outcomes[identity] = int(turn)
    expected = {(j["name"], j.get("game_index", 0) + i)
                for j in manifest for i in range(j["games"])}
    assert set(outcomes) == expected, (expected - outcomes.keys(), outcomes.keys() - expected)
    assert "=== BATCH done " in text
    assert text.rstrip().endswith("rc=0"), "staged run did not exit normally"
    per_game = {}
    for job, gi, turn, digest, units in re.findall(
            r"\[gdg\] job=(\S+) gi=(\d+) wt=(-?\d+) dg=([0-9a-f]+) u=(\d+)", err):
        identity = (job, int(gi))
        assert identity not in per_game, identity
        assert outcomes[identity] == int(turn), identity
        per_game[identity] = dict(digest=digest, units=int(units))
    assert len(per_game) == len(outcomes), "run with MTG_ESC_SKIP_LOG=1"
    stats = {m[0]: dict(played=int(m[1]), avg=float(m[2]), digest=m[3], ms=int(m[4]), units=int(m[5]))
             for m in re.findall(r"^(\S+): played=(\d+) avg=(\S+) digest=(\S+) ms=(\d+) units=(\d+)", text, re.M)}
    assert len(stats) == len(manifest)
    groups = defaultdict(lambda: dict(off=[], on=[], slower=[], faster=[], changed=[], stats=defaultdict(int)))
    for job in manifest:
        arm, rest = job["name"].split("__", 1)
        assert stats[job["name"]]["played"] == job["games"]
        ids = [(job["name"], job.get("game_index", 0) + i) for i in range(job["games"])]
        mean = sum(outcomes[k] if outcomes[k] > 0 else job["max_turns"] + 1 for k in ids) / len(ids)
        assert abs(mean - stats[job["name"]]["avg"]) <= 0.000051, job["name"]
        assert sum(per_game[k]["units"] for k in ids) == stats[job["name"]]["units"], job["name"]
        if arm == "diag":
            continue
        key, fmt, _ = rest.rsplit("_", 2)
        group = groups[key, fmt]
        for k in ("ms", "units"):
            group["stats"][f"{arm}_{k}"] += stats[job["name"]][k]
        if arm != "off":
            continue
        for i in range(job["games"]):
            gi = job["game_index"] + i
            old = outcomes[job["name"], gi]
            new = outcomes["on__" + rest, gi]
            old_score, new_score = old if old > 0 else 9, new if new > 0 else 9
            group["off"].append(old_score)
            group["on"].append(new_score)
            old_game = per_game[job["name"], gi]
            new_game = per_game["on__" + rest, gi]
            if old_game["digest"] != new_game["digest"]:
                group["changed"].append(dict(seed=job["seed"] + i, game_index=gi,
                    off=old, on=new, off_detail=old_game, on_detail=new_game))
            if old_score != new_score:
                group["slower" if new_score > old_score else "faster"].append(
                    dict(seed=job["seed"] + i, game_index=gi, off=old, on=new))
    result = {}
    for (key, fmt), group in groups.items():
        result[f"{key}_{fmt}"] = dict(games=len(group["off"]),
            off_avg=sum(group["off"]) / len(group["off"]), on_avg=sum(group["on"]) / len(group["on"]),
            delta=sum(n-o for o, n in zip(group["off"], group["on"])) / len(group["off"]),
            slower=group["slower"], faster=group["faster"],
            changed_games=group["changed"], totals=dict(group["stats"]))
    diagnostics = re.findall(r"no-trade bound\): eligible=(\d+) found_among_eligible=(\d+)", err)
    assert len(diagnostics) == 1, diagnostics
    result["diagnostic"] = dict(eligible=int(diagnostics[0][0]), found=int(diagnostics[0][1]))
    resource_guard = re.findall(r"no-trade resource guard\): vetoed=(\d+)", err)
    if resource_guard:
        assert len(resource_guard) == 1, resource_guard
        result["diagnostic"]["resource_vetoed"] = int(resource_guard[0])
    zero_net_guard = re.findall(r"no-trade zero-net guard\): vetoed=(\d+)", err)
    if zero_net_guard:
        assert len(zero_net_guard) == 1, zero_net_guard
        result["diagnostic"]["zero_net_vetoed"] = int(zero_net_guard[0])
    (OUT / "report.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("prepare", "report"))
    parser.add_argument("--out", type=Path, default=OUT,
                        help="separate evidence directory; preserves the original frozen run")
    parser.add_argument("--seed-shift", type=int, default=0,
                        help="offset every prepared seed for an independent held-out validation")
    args = parser.parse_args()
    OUT = args.out if args.out.is_absolute() else ROOT / args.out
    if args.action == "prepare":
        prepare(args.seed_shift)
    else:
        report()
