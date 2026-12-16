# Hydras 1541284: A's widened turn-six walk displaces the Nissa wave

2026-12-16. Same PGO+LTO binary as the [fresh all-deck population](../full-alpha-bloom-1541000-complete/report.md): source `6385e446b`, `src` tree `db5b06c86ba40786de0cadf1bd2b15f2a6492774`, binary SHA-256 `83a3cfa12ac0b1be0d77e1e06829033dd8d0be4a0a9e4e253de229f8f1343e39`. Both arms retain the population's comparison flags and seed 1541284. The 20 ms manifests are the exact prior [decision-host replay](../hydras1541284-decision-host-complete/report.md); 40 and 80 ms pin depth 5 and override only the budget. Each arm ran separately, one thread, under `box_lane`. `MTG_BP_WAVE_PROBE=1` and `MTG_TURN_CENSUS=<file>` are print-only diagnostics; the per-game win turn, digest, and deterministic units at 20 ms match the uninstrumented population.

| Budget | Original | A | A wave phase stopped? |
|---|---|---|---|
| Shipped 20 ms | T6, `9b50e3cf1d1c2bdc`, 69,279 units | T7, `5fd39a5667e61cd5`, 77,389 units | Yes, one (original also one) |
| 40 ms | T6, original digest | T6, original digest | No in either arm |
| 80 ms | T6, original digest | T6, original digest | No in either arm; wave counters identical |

The single-thread per-decision census shows identical units in turns 1–5. In the turn-six first-main decision, original spends 10,167 units and A 18,276 (+8,109). The breakdown is **enumeration charge 2,785 → 11,109 (+8,324)**, while scored breakpoint-wave units fall 417 → 208 (−209) and mode-two wave units fall 1,608 → 1,602 (−6); the other unit buckets match. A visits 25,202 odometer positions versus original's 4,010, but emits fewer plans before the budget stops it (2,439 versus 2,692). The full-game +8,110 includes one unit on A's turn seven. Ten identical units per arm fall outside the decision-root census.

Together with the [search trace](../hydras1541284-decision-host-complete/report.md)—4,568 identical turn-six scored lines, then only original's winning Nissa breakpoint wave—this is a **finite-budget displacement** of a reachable continuation. A can find the same Nissa line by 40 ms, so the line is present in its search space. The 20 ms evidence does not show whether the particular wave slot was handed out just before the stop; it does identify A's extra charged enumeration as the reason less wave work fits. Raising the shipped Hydras budget would hide this one failure while spending more work; it is not a source repair or a CPU-cost path. Hydras remains a failed held-out deck and adoption remains **HOLD**.

An existing print-only `MTG_AUGMENT_WALK_CHECK=1` replay preserves A's T7 digest and 77,389 units. It checks 28,436 selections above the original scalar bound; the model refuses 14,931, and **none of those refused selections emits a plan**. This names a potential exact cut to investigate, but does not yet establish a lower CPU cost or a safe global source change. The other 13,505 widened selections need their own coverage and usefulness check.

Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` here. The verifier checks the six exact result rows, budget/wave counters, and the per-decision census deltas.
