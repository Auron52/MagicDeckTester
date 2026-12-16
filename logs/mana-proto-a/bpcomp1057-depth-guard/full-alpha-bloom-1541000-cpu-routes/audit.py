#!/usr/bin/env python3
"""Recompute A gate and prefilter totals from the verified fresh block."""

from collections import Counter, defaultdict
import gzip
import json
from pathlib import Path
import re

source = Path(__file__).resolve().parent.parent / "full-alpha-bloom-1541000-complete"
result = json.loads((source / "result.json").read_text())
routes = defaultdict(Counter)
for line in gzip.open(source / "batch.err.gz", "rt"):
    if not line.startswith("[mana-play] job=trial__"):
        continue
    fields = dict(re.findall(r"([a-z_]+)=([^ ]+)", line))
    deck = fields["job"][len("trial__"):].split("_alpha_bloom_c")[0]
    row = routes[deck]
    row["games"] += 1
    for name in ("gate", "pf", "walk_price"):
        for index, value in enumerate(fields[name].split("/")):
            row[f"{name}{index}"] += int(value)

assert set(routes) == set(result["deck_summary"])
assert len(routes) == 69 and all(row["games"] == 1000 for row in routes.values())
old = result["cost_totals"]["old"]["cpu_ms"]
trial = result["cost_totals"]["trial"]["cpu_ms"]
gate_ms = sum(row["gate5"] for row in routes.values()) / 1_000_000
print(f"all: old={old} trial={trial} premium={trial - old} gate_ms={gate_ms:.3f} "
      f"zero_gate_ratio={(trial - gate_ms) / old:.6f}")
for deck in ("EldraziDisplacerFlicker", "UnpredictableCyclone", "Gods", "Snow",
             "AccomplishedAlchemist", "BloodSun", "Hydras", "Goblins"):
    row = routes[deck]
    cost = result["deck_summary"][deck]
    premium = cost["trial_cost"]["cpu_ms"] - cost["old_cost"]["cpu_ms"]
    print(f"{deck}: premium_ms={premium} gate_ms={row['gate5'] / 1_000_000:.3f} "
          f"gate_asks={row['gate0']} gate_pays={row['gate1']} "
          f"pf_rebuilds={row['pf2']} walk_price_probes={row['walk_price0']}")
