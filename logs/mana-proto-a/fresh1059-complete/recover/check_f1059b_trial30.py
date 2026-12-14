#!/usr/bin/env python3
"""Validate and archive the frozen-i137, A-only fresh1059 AA backstop.

Run after recover1019-f1059b-trial30/meta.json becomes terminal. A cap exit is
inconclusive for every seed without a completed win/unit pair.
"""

import gzip
import hashlib
import json
import re
import shutil
import subprocess
from pathlib import Path


ROOT = Path(__file__).resolve().parents[4]
S8 = Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8")
SOURCE = S8 / "recover1019-f1059b-trial30"
DEST = Path(__file__).resolve().parent / "f1059b-trial30"
FRESH = ROOT / "logs/mana-proto-a/fresh1059-complete"
BINARY_SHA = "9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af"
SOURCE_TREE = "af72a96edba169359c4d9b0ca5653be1109c6c9a"
SEEDS = (1523401, 1523453, 1523669, 1523850, 1523885, 1523948)


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def check_templates(jobs):
    original = json.loads((FRESH / "manifest.json").read_text())["jobs"]
    allowed = {"name", "games", "seed", "game_index", "depth", "budget_ms", "ignore_play_profile"}
    for j, seed in zip(jobs, SEEDS):
        assert j["name"] == f"trial__AccomplishedAlchemist_{seed}_d8b0"
        assert j["games"] == 1 and j["seed"] == seed and j["game_index"] == seed
        assert j["depth"] == 8 and j["budget_ms"] == 0 and j["ignore_play_profile"] is True
        matches = [x for x in original if x["name"].startswith("trial__AccomplishedAlchemist_")
                   and x["seed"] <= seed < x["seed"] + x["games"]]
        assert len(matches) == 1, (seed, matches)
        old = matches[0]
        assert {k: v for k, v in j.items() if k not in allowed} == {
            k: v for k, v in old.items() if k not in allowed
        }, seed


def read_game(j):
    base = SOURCE / "wins" / j["name"]
    win, units = base.with_suffix(".wins"), base.with_suffix(".units")
    if not win.exists() and not units.exists():
        return None
    assert win.is_file() and units.is_file(), f"partial win/unit pair: {j['name']}"
    wm = re.fullmatch(r"(\d+) (-?\d+) ([0-9a-f]{16})\n?", win.read_text())
    um = re.fullmatch(r"(\d+) (\d+)\n?", units.read_text())
    assert wm and um, f"malformed win/unit pair: {j['name']}"
    assert int(wm[1]) == j["seed"] == int(um[1])
    return {"wt": int(wm[2]), "digest": wm[3], "units": int(um[2])}


def main():
    meta = json.loads((SOURCE / "meta.json").read_text())
    if meta["status"] == "RUNNING":
        raise SystemExit("RUNNING: preserve the live process; no receipt is archived yet")
    assert meta["status"] in {"COMPLETE", "FAILED"}, meta["status"]
    assert meta["source_tree"] == SOURCE_TREE
    assert meta["binary_sha256"] == BINARY_SHA
    assert meta["binary"] == str(S8 / "mtg-i137-fd")
    assert digest(Path(meta["binary"])) == BINARY_SHA
    actual_tree = subprocess.check_output(["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True).strip()
    assert actual_tree == SOURCE_TREE, actual_tree

    manifest = json.loads((SOURCE / "manifest.json").read_text())
    jobs = manifest["jobs"]
    assert len(jobs) == len(SEEDS)
    assert meta["jobs"] == [j["name"] for j in jobs]
    check_templates(jobs)
    with gzip.open(FRESH / "all-games.json.gz", "rt") as f:
        play = json.load(f)["AccomplishedAlchemist"]

    err = (SOURCE / "batch.err").read_text()
    out = (SOURCE / "batch.out").read_text()
    banners = re.findall(r"\[play\] (\S+) depth=8 budget=0ms source=cli\(--ignore-play-profile\)", err)
    assert banners == [j["name"] for j in jobs], banners
    assert meta["cli_banners"] == len(jobs)
    fd = [line for line in err.splitlines() if "[fd-diverge]" in line]

    rows = []
    completed = set()
    for j, seed in zip(jobs, SEEDS):
        old_wt = int(play["old"][str(seed)]["wt"])
        a_wt = int(play["trial"][str(seed)]["wt"])
        assert old_wt > 0 and a_wt > old_wt, (seed, old_wt, a_wt)
        got = read_game(j)
        if got is not None:
            completed.add(j["name"])
            assert meta["results"][j["name"]] == {k: got[k] for k in ("wt", "digest")}
            assert len(re.findall(re.escape(j["name"]) + r": played=1\b", out)) == 1
        rows.append((seed, old_wt, a_wt, got))
    assert set(meta["results"]) == completed
    assert len(re.findall(r"^trial__AccomplishedAlchemist_\d+_d8b0: played=1\b", out, re.M)) == len(completed)
    if meta["status"] == "COMPLETE":
        assert meta["engine_own_exit"] == 0 and len(completed) == len(jobs)
        assert "=== BATCH done (6 jobs, 6 games) ===" in out
    else:
        assert meta["engine_own_exit"] != 0

    stage = DEST.with_name(DEST.name + "-staging")
    if DEST.exists() or stage.exists():
        raise SystemExit(f"archive or staging directory already exists: {DEST}")
    stage.mkdir()
    for name in ("manifest.json", "meta.json", "batch.out", "batch.err"):
        shutil.copy2(SOURCE / name, stage / name)
    for sub in ("wins", "traces"):
        if (SOURCE / sub).exists():
            shutil.copytree(SOURCE / sub, stage / sub)

    lines = ["# Fresh1059 Alchemist A-only depth-8 recovery", "",
             "Frozen i137 binary SHA-256 `" + BINARY_SHA + "`; source tree `" + SOURCE_TREE + "`.",
             "All six templates match fresh1059 apart from the documented one-game/depth/budget fields.",
             f"Engine exit `{meta['engine_own_exit']}`; {len(completed)}/6 completed win/unit pairs; "
             f"{len(banners)} depth-8/unlimited CLI banners; {len(fd)} forecast divergences.", "",
             "| Seed | Original play | A play | A depth-8 | Verdict |", "|---:|---:|---:|---:|---|"]
    for seed, old_wt, a_wt, got in rows:
        if got is None:
            depth, verdict = "—", "inconclusive (no completed game)"
        else:
            depth = str(got["wt"])
            verdict = "recovers" if got["wt"] > 0 and got["wt"] <= old_wt else "does not recover"
        lines.append(f"| {seed} | T{old_wt} | T{a_wt} | {depth} | {verdict} |")
    lines += ["", "A missing verdict after a memory-cap exit is inconclusive, not a loss."]
    if fd:
        lines += ["", "## Forecast divergences", "", "```text", *fd, "```"]
    (stage / "report.md").write_text("\n".join(lines) + "\n")
    receipt = {str(p.relative_to(stage)): digest(p) for p in sorted(stage.rglob("*")) if p.is_file()}
    (stage / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    stage.rename(DEST)
    print(DEST / "report.md")


if __name__ == "__main__":
    main()
