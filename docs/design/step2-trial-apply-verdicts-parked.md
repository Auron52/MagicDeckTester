# Step 2.0 of the line payer: trial-apply verdicts in place of the walks (PARKED 2026-12-28)

**Status: parked, not landed.** Code on `wip/step2-walks-20261227` (head `a43d201fa`); report and handoff in
`logs/step2/` on that branch (`step2-walks-handoff6.md`). The one piece that was a plain correctness fix, the batch
pause-sink fix in `GameLogger.h`, was split out to `wip/pause-sink-20261228` (`5b66ef7aa`) and lands on its own.

## What step 2 was

The line payer (`src/ai/LinePayProbe.{h,cpp}`) is the one payer. Before an enumerated plan is offered to the search,
several sites still judge "is this line payable?" with the older sequential walks (`SubsetPayableSequential` and
friends). Step 2.0 replaced those verdicts with a trial apply of the line through the one applier, so the menu and the
apply could not disagree. Selector `MTG_LINEPAYS_WALKS`: 0 off (walks), 1 FULL (trial apply decides), 2 native-first,
3 shadow (both, count disagreements), 4 CONFIRM (walk first, trial apply only confirms a yes). `MTG_LINEPAYS_ACT_DROP_OK`
lets FULL accept a line whose activation is dropped.

## Why it is parked

* **Census (mana oracle, partial: 84 of 153 jobs before the RSS cap; two resumes also died on memory):**

  | class | off | CONFIRM | FULL |
  |---|---:|---:|---:|
  | ENUM-GAP | 261 | 262 | 260 |
  | PHANTOM | 9,788 | 9,710 | 11,035 |
  | APPLY-DROP | 139 | 139 | 134 |
  | ORACLE-GAP | 84 | 69 | 124 |

  Neither mode removes a defect class. FULL adds activation-drop phantoms (Beasts Contested Cliffs, Keep Mana) through
  `ACT_DROP_OK`.
* **Play A/B (v19):** CONFIRM +1.5% CPU, 0 of 1 moved game better; FULL +8.8% CPU, 1 of 3.
* Identity: off / CONFIRM / FULL are deterministic (nondeterminism fixed in `cdd1e1c0a`); mode 0 passes the unit suite.

So the trial apply costs CPU and buys nothing measurable while the walks and the applier already agree on nearly every
line. The disagreements that remain are better attacked at their source (the census classes above, each owned by its
own fix stream: order decider, odometer bound, oracle reveal rules).

## How to resume

1. Rebase `wip/step2-walks-20261227` onto the shared branch; rebuild; confirm mode 0 is byte-identical to origin.
2. Finish the census with chunked, memory-light manifests (Blood Sun games reach ~16 GB each; run at <= 8 threads with
   `MTG_RSS_CAP_GB` set, under the big-run lock).
3. Re-open only if a census class appears that the walks cause and the trial apply fixes, or if the walks become the
   last disagreeing payability judge after the order decider migration.
