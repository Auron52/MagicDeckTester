# payer-life handoff 3 (2026-12-28 ~03:25 UTC)

Branch `wip/payer-life-20261227` (worktree `.claude/worktrees/payer-life`), rebased onto `4df8cc9d7` (batch 9).
Push ONLY the wip branch; subagents never push `phase-1-2-deck-analyzer`.

## Done (commits)
* `c80ecf682` 1v1-only arm `MTG_LINE_PAYER_LIFE_1V1_ONLY` (DEFAULT OFF); `c09b068b6` its 1v1 unit case.
  Gate on (goldfish) == release off: digests + units identical on 5 decks.
* `0d403719b` EDF fixes A (`MTG_PAINLESS_AURA_WILD_SPARE`) + T (`MTG_TAPAHEAD_PAIN_COVER`), DEFAULT ON;
  `89f0ed8ce` tap-ahead tests; `eeaef45bc` hold wild cover (A part 2b). Lever-off identity vs origin: 5 decks identical.
* `f45dab5d6` manifest generator; `e2956d2f5`, `8522da149` report (section 10) + data + census dirs.
* Measurements (report 10.3): A/B round 1 and 2: 0 moved in 600/arm EDF; screen round 1 (edf1) 0 moved of 2000;
  census DOMINATED-LIFE 228 -> 98 (-57%), decisions 17 -> 11, 0 opened; DOMINATED-LAND +17 on audited decisions;
  CPU within noise (lane sbs: +3.1%, noise floor ~6%). Melira census unchanged 1375 (residuals not tractable).
* Unit: full mtg-test 5463/5464 (edf2, premise test since fixed); EDF+life+Aura 89/89 on mtg-test.edf4 (final tree).

## Running (all my own; DONE markers in build/scratch/payer-life3/)
* `chain4.sh` (PID 2296730): waits on the big-run lock (held by step2-walks ab15 chain, 6 suite censuses, hours),
  then screen2 (50 decks x 40, base vs new on mtg.edf2; `screen2.{out,err,status}`, `screen2.DONE`), then the noT
  census (`logs/mana_oracle/edffix-after2-noT`, `noT.DONE`).
* `finish.sh` (PID 2298098): after those, writes `logs/payer-life/data/edffix-screen2-compare.txt`,
  `edffix-census-cmp2-noT.txt`, `edffix-census-noT-vs-after2.txt`; touches `finish.DONE`.
* Full `mtg-test.edf4` via box_lane (PID 2294316, queued behind 3 lane jobs): `ut_all4.out` (last line rc=), `ut_all4.DONE`.

## Remaining, in order
1. When `finish.DONE`: replace `SCREEN2_PLACEHOLDER` (moved games / digests / units from the screen compare) and
   `NOT_T_PLACEHOLDER` (T's share: noT vs after2) in `logs/payer-life/report.md` 10.3. Any slower game in screen2 ->
   d8 b0 check (`--depth 8 --budget-ms 0`, MTG_NC_SEARCH=1 for clairvoyance).
2. When `ut_all4.DONE`: record the full-binary result in 10.3 / section 6.
3. `git add -f` report + data + `logs/mana_oracle/edffix-after2-noT`, commit, push `wip/payer-life-20261227`.

## USER rulings (verbatim)
* "The mana system NEVER adds branches."  * "best way to pay turn with plan X is not something that should add branches."
* "the search informs the mana system."
* NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so."
* CPU: "Remember that we still need to be careful about the non-clairvoyant case... I do expect to pay some cost for
  this no matter what we do and 15% is not totally out of the realm of expectation."
* Release: "Yes, this is not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some
  point we'll need to clean it up."

## Open USER decision
Release ON everywhere vs 1v1-only (`MTG_LINE_PAYER_LIFE_1V1_ONLY`). Default stays OFF (= ON everywhere); recommendation (b) 1v1-only.
