# Odometer stream: handoff (2026-12-28 ~11:10 UTC)

**Evening update (Codex, 21:25 UTC):** The first identity break was a Coin Route trial memo that omitted the oracle's
forced-loss flip mode from its key. Its cached refutation suppressed a live winning Combo Off. The key now includes
the mode; the Release build, four focused unit cases (416 assertions), and exact seed 7310009 gi8 under both T4-only
and full oracle audit passed: T4, original digest and 44,844 units. The 40-game Coin Flip screen then matched all
win turns, aggregate digest and work units with the oracle on or off. The fixed-binary oracle census remains.
See `report.md`'s final section. Branch
`wip/odometer-no-coin-20261228` points to `895f9f0fe`, before the offending `a7812482c`, so the measured
odometer/fresh-hold path can be integrated without claiming the invalid Coin Flip census reduction.

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/odometer`, branch `wip/odometer-20261228`, rebased onto
origin/phase-1-2-deck-analyzer `1c03cf1c4`. Push ONLY this wip branch (force-push is fine, it is ours). Never push
phase-1-2-deck-analyzer. Full findings: `logs/odometer/report.md`.

## Done (commits on the rebased branch)

| hash | what |
|---|---|
| `a7e1fba0a` | step-2 attribution diagnostic (`MTG_GATE_ATTRIB`, `MTG_EF_ADMIT_ANY`, default OFF) |
| `5d6c665a0` | `MTG_ODO_PAYER_SUPPLY` (default ON): payer-derived odometer supply + `MTG_GATE_ATTRIB=2` detail |
| `344224eb1` | land-Aura fold in the supply bound |
| `007b9b9be` | surge relief (Storage Lands) |
| `486f5d835` | report |
| `895f9f0fe` | oracle fresh-hold (`OracleFreshHeld`, oracle Realize only) + deferred design doc `docs/design/odometer-audited-gain-keys.md` |
| `a7812482c` | oracle worst-case coin flips (`g_coin_flip_worst_case` in SpellEffects.h, set by AuditDecision/AuditLine) |
| (this commit) | report update + this handoff |

Measured so far (details in the report):
* Pre-rebase A/B 51 x 40 @ 8700001: 50/51 identical, averages identical, units +0.01%, no slower game; Beasts x 300
  equal average; Storage Lands x 300 with surge 6.1233 -> 6.1200, no slower game. Thread invariance (Beasts, AA): equal.
* Census (a): Mirrorwing ENUM-GAP 61 -> 1 with the fresh-hold, identity byte-identical. Coin Flip 18 -> 18 with the
  fresh-hold alone (its Treasures are exempt); the worst-case-flip fix `a7812482c` is not yet measured.
* Census (c) light, origin10 vs rebased: ENUM-GAP 145 -> 74, PHANTOM +16, no new class, ORACLE-GAP 62 = 62.
* Goblins Skirk: not a gate defect (report section).

## Running (mine)

`/workspaces/MagicDeckTester/build/scratch/odometer/ch/chain.sh`, PID 2441389, status in `ch/status`, DONE marker
`ch/DONE`. It is waiting on `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`. Under the lock it:
1. builds the head (`./build.sh release -- -j12`, log `build6.log`, rc `build6.rc`) -> copies to `mtg.new5`
   (status line "built");
2. heavy census base: `mtg.origin10`, 28 heavy decks x 20 @ 7310001, `--threads 12`, `MTG_RSS_CAP_GB=26`,
   name `odo-h-base-heavy` (report in `logs/mana_oracle/odo-h-base-heavy/report.md`);
3. heavy census new: `mtg.new5`, name `odo-h-new-heavy`;
4. identity + A/B screen 51 x 40 @ 8700001, 10 threads per arm: `ch/base.out` (origin10), `ch/off.out` (new5 with
   `MTG_ODO_PAYER_SUPPLY=0`), `ch/on.out` (new5 default).

Wait with a PID / DONE-marker waiter (`while kill -0 2441389; do sleep 30; done`), never `pgrep -f`.

## Remaining, in order

1. When "built" appears: check `build6.rc` = 0.
2. Heavy census: confirm neither arm hit the RSS cap (`grep -c rss-cap build/scratch/mana_oracle/odo-h-*-heavy/on.err`
   in the worktree; `on.out` must list all 28 decks). Compare ENUM-GAP per deck/class, PHANTOM, no new class. Coin Flip's
   ENUM-GAP in the new arm is census (a)'s "after" for the worst-case-flip fix (before = 18, from
   `logs/mana_oracle/odo-a-before-coin_flip`). If a heavy arm still aborts, rerun that arm alone with fewer threads.
3. Identity: every digest in `ch/off.out` must equal `ch/base.out` (flag off == origin). Then `ch/on.out` vs `ch/base.out`
   with `python3 build/scratch/odometer/cmpab.py ch/base.out ch/base.err ch/on.out ch/on.err`; any SLOWER game needs a
   `--depth 8 --budget-ms 0` recovery check (small, through `scripts/box_lane.sh --slots 2`).
4. Fill the report's heavy/identity sections, commit (`git add -f logs/odometer/report.md`), push the wip branch, and
   report the head hash for batch 11 to the coordinator.

## USER rulings (verbatim, from the brief)

- "The mana system NEVER adds branches."
- "best way to pay turn with plan X is not something that should add branches."
- "the search informs the mana system."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our
  actual future first." "Even if we are looking at possible futures ahead to do so." "Most cases we want to be solved
  without any extra search."
- COMPLETENESS (CLAUDE.md): "everything should be findable at unlimited or large budgets."

## Coordinator decisions (2026-12-28, parent, not USER)

1. Admit Alchemist lifegain / Raggadragga untap at the root; `MTG_ODO_PAYER_SUPPLY` stays default ON; it goes into
   batch 11 with GT.
2. The oracle learns the fresh-hold rule (independently of the payer's code) and stops reading the real flip tape
   (count no Treasure from an unresolved flip, or the worst case). Oracle-only; play byte-identical with the oracle off.
3. The audited card-parameter design: deferred doc only (done).
4. Leave the walk-whitelist gaps (Boars, AA) alone.

## Box rules

One big run at a time under the bigrun flock (it is NOT first-come-first-served; expect waits). Small jobs go through
`scripts/box_lane.sh --slots 2`. Check `free -g`. `./build.sh` only (`MTG_PGO=0`). No `timeout`, no `pkill -f`/`pgrep -f`.
Never touch `references/`. Wait ~200 s after a source edit before building (9p lag). Scratch is
`/workspaces/MagicDeckTester/build/scratch/odometer/`.
