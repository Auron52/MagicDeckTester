#!/usr/bin/env python3
"""Validate and archive the guarded profiled Alchemist d8/b0 retry after exit."""

import gzip
import hashlib
import json
import re
import shutil
import subprocess
import tarfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[4]
S8 = Path("/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8")
SOURCE = S8 / "recover1019-f1059b-profile36-1523401"
PRIOR = S8 / "recover1019-f1059b-trial30"
DEST = Path(__file__).resolve().parent / "f1059b-profile36-1523401"
FRESH = ROOT / "logs/mana-proto-a/fresh1059-complete"
BINARY_SHA = "9a0abbc0105df56ab488eb4e40040bee9ce5bb2b28570db5a1057d8f760379af"
SOURCE_TREE = "af72a96edba169359c4d9b0ca5653be1109c6c9a"
JOB_NAME = "trial__AccomplishedAlchemist_1523401_d8b0"
MALLOC_CONF = "prof:true,prof_active:true,prof_final:true,prof_gdump:false,lg_prof_interval:36"


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def sampled_live_bytes(profile):
    with profile.open("rb") as f:
        header = f.readline().decode("ascii").strip()
        total = f.readline().decode("ascii").strip()
    assert header.startswith("heap_v2/"), (profile, header)
    m = re.fullmatch(r"t\*: (\d+): (\d+) \[\d+: \d+\]", total)
    assert m, (profile, total)
    return int(m[2])


def estimated_live_mb(profile):
    proc = subprocess.run(["jeprof", "--text", str(S8 / "mtg-i137-fd"), str(profile)],
                          capture_output=True, text=True, check=True)
    m = re.search(r"^Total: ([0-9]+(?:\.[0-9]+)?) MB$", proc.stdout, re.MULTILINE)
    assert m, (profile, proc.stdout[:200])
    return float(m[1]), proc.stdout, proc.stderr


def main():
    meta = json.loads((SOURCE / "meta.json").read_text())
    if meta["status"] == "RUNNING":
        raise SystemExit("RUNNING: preserve the live profiled process; no receipt archived")
    assert meta["status"] in {"COMPLETE", "FAILED"}
    assert meta["binary_sha256"] == BINARY_SHA and meta["source_tree"] == SOURCE_TREE
    assert meta["binary"] == str(S8 / "mtg-i137-fd")
    assert meta["job"] == JOB_NAME and meta["rss_cap_gb"] == 36
    assert meta["malloc_conf"] == MALLOC_CONF
    assert meta["previous_status"] in {"COMPLETE", "FAILED"}
    assert digest(Path(meta["binary"])) == BINARY_SHA
    assert subprocess.check_output(["git", "rev-parse", "HEAD:src"], cwd=ROOT, text=True).strip() == SOURCE_TREE

    prior = json.loads((PRIOR / "meta.json").read_text())
    assert prior["status"] in {"COMPLETE", "FAILED"}
    assert prior["binary_sha256"] == BINARY_SHA
    assert JOB_NAME not in prior["results"], "the predecessor already completed this seed"
    job = json.loads((SOURCE / "manifest.json").read_text())["jobs"]
    old_jobs = json.loads((PRIOR / "manifest.json").read_text())["jobs"]
    assert len(job) == 1 and job[0] == next(x for x in old_jobs if x["name"] == JOB_NAME)
    assert job[0]["depth"] == 8 and job[0]["budget_ms"] == 0 and job[0]["ignore_play_profile"] is True
    with gzip.open(FRESH / "all-games.json.gz", "rt") as f:
        play = json.load(f)["AccomplishedAlchemist"]
    original_wt = int(play["old"]["1523401"]["wt"])
    a_wt = int(play["trial"]["1523401"]["wt"])
    assert (original_wt, a_wt) == (4, 5)

    wins = SOURCE / "wins" / (JOB_NAME + ".wins")
    units = SOURCE / "wins" / (JOB_NAME + ".units")
    assert wins.exists() == units.exists(), "partial win/unit pair"
    result = None
    if wins.exists():
        w, u = wins.read_text().split(), units.read_text().split()
        assert len(w) == 3 and len(u) == 2 and int(w[0]) == int(u[0]) == 1523401
        assert re.fullmatch(r"[0-9a-f]{16}", w[2])
        result = {"wt": int(w[1]), "digest": w[2], "units": int(u[1])}
    assert meta["result"] == result
    if meta["status"] == "COMPLETE":
        assert meta["engine_own_exit"] == 0 and result is not None
    else:
        assert meta["engine_own_exit"] != 0

    err = (SOURCE / "batch.err").read_text()
    banners = re.findall(r"\[play\] (\S+) depth=8 budget=0ms source=cli\(--ignore-play-profile\)", err)
    assert banners == [JOB_NAME] and meta["cli_banners"] == 1, banners
    fd = [line for line in err.splitlines() if "[fd-diverge]" in line]
    profiles = sorted(SOURCE.glob("heap.*.heap"))
    assert len(profiles) == meta["profile_count"]
    # jemalloc's raw t* sample bytes are not proportional to its estimated
    # live allocation size across snapshots. Select by the symbolizer's
    # weighted total instead (e.g. interval 14 has 12.3M sampled bytes / 2.76
    # GiB estimated, while interval 48 has <1M sampled / 3.21 GiB estimated).
    profile_index = {}
    peak = None
    peak_text = peak_stderr = ""
    peak_mb = -1.0
    for p in profiles:
        mb, symbolized, errors = estimated_live_mb(p)
        profile_index[p.name] = {"sha256": digest(p), "sampled_live_bytes": sampled_live_bytes(p),
                                 "estimated_live_mb": mb}
        if mb > peak_mb:
            peak, peak_mb, peak_text, peak_stderr = p, mb, symbolized, errors

    stage = DEST.with_name(DEST.name + "-staging")
    if DEST.exists() or stage.exists():
        raise SystemExit(f"archive or staging already exists: {DEST}")
    stage.mkdir()
    for name in ("manifest.json", "meta.json", "batch.out", "batch.err"):
        shutil.copy2(SOURCE / name, stage / name)
    for sub in ("wins", "traces"):
        if (SOURCE / sub).exists():
            shutil.copytree(SOURCE / sub, stage / sub)
    if profiles:
        with tarfile.open(stage / "profiles.tar.gz", "w:gz") as archive:
            for p in profiles:
                archive.add(p, arcname=p.name)
        (stage / "peak-profile.txt").write_text(peak_text)
        (stage / "peak-profile-stderr.txt").write_text(peak_stderr)
        (stage / "profile-index.json").write_text(json.dumps(profile_index, indent=2) + "\n")

    verdict = "inconclusive (no completed game)" if result is None else (
        "recovers" if 0 < result["wt"] <= original_wt else "does not recover")
    lines = ["# Profiled Alchemist 1523401 depth-8 recovery", "",
             f"Frozen i137 binary SHA-256 `{BINARY_SHA}`; source tree `{SOURCE_TREE}`.",
             "Job template matches the 30 GiB attempt byte-for-byte; one A-arm game at depth 8/unlimited.",
             f"Engine exit `{meta['engine_own_exit']}`; {len(banners)} CLI banner; {len(fd)} forecast divergences.",
             f"Published play: original T{original_wt}, A T{a_wt}. Depth-8 A: "
             + ("—" if result is None else f"T{result['wt']} / {result['units']} units") + f"; **{verdict}**.",
             "A cap exit without a completed win/unit pair is inconclusive, not an A loss.", "",
             f"Jemalloc profiles: {len(profiles)}; largest estimated live heap: "
             + ("none" if peak is None else f"`{peak.name}` ({peak_mb:,.1f} MB estimated; "
                f"{sampled_live_bytes(peak):,} raw sampled bytes)") + ".",
             "`peak-profile.txt` is the symbolized in-use allocation sample for that interval; "
             "it does not itself establish a recovery verdict or prove a leak."]
    if fd:
        lines += ["", "## Forecast divergences", "", "```text", *fd, "```"]
    (stage / "report.md").write_text("\n".join(lines) + "\n")
    receipt = {str(p.relative_to(stage)): digest(p) for p in sorted(stage.rglob("*")) if p.is_file()}
    (stage / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    stage.rename(DEST)
    print(DEST / "report.md")


if __name__ == "__main__":
    main()
