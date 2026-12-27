#!/usr/bin/env python3
"""NC rung-retirement A/B (logs/partial-line/nc-retire-report.md): ONE pooled manifest over the regression suite's decks
(test/regression_cases.sh DECK_FILE/DECK_PROF), arms base and ret (MTG_NC_RETIRE_RUNGS) on the same seeds.
Run the batch with MTG_NC_SEARCH=1. Job names: <suitekey>__<arm>_s<seed>.
usage: nc_retire_manifest.py OUT GAMES SEED [exclude,keys]"""
import json, os, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
out, games, seed = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
excl = set(sys.argv[4].split(",")) if len(sys.argv) > 4 and sys.argv[4] else set()
tsv = subprocess.run(["bash", "-c", 'source test/regression_cases.sh >/dev/null 2>&1; for k in "${!DECK_FILE[@]}"; do '
                      'printf "%s\\t%s\\t%s\\n" "$k" "${DECK_FILE[$k]}" "${DECK_PROF[$k]:-}"; done'],
                     cwd=ROOT, capture_output=True, text=True).stdout
jobs = []
for line in sorted(tsv.splitlines()):
    k, deck, prof = (line.split("\t") + ["", ""])[:3]
    if k in excl:
        continue
    for arm, flags in (("base", None), ("ret", {"MTG_NC_RETIRE_RUNGS": True})):
        j = {"name": "%s__%s_s%d" % (k, arm, seed), "deck": deck, "games": games, "seed": seed, "game_index": 0}
        if prof and os.path.exists(os.path.join(ROOT, prof)):
            j["profile"] = prof
        if flags:
            j["flags"] = flags
        jobs.append(j)
json.dump({"jobs": jobs}, open(out, "w"), indent=1)
print(len(jobs), "jobs,", sum(j["games"] for j in jobs), "games")
