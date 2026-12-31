# Mana redesign handoff to Claude — 2026-12-31

## Start here

The user asked Codex to document the current work and stop. Continue from this
document; no Codex follow-up is scheduled. Read the repository-root `CLAUDE.md`
and applicable `.claude/skills/*.md` before running the workflows. The original
design handoff is
`/workspaces/MagicDeckTester/.claude/worktrees/attack-pay-cut/docs/design/handoff-mana-redesign-to-codex-2026-12-28.md`.

**Current worktree:**
`/workspaces/MagicDeckTester/.claude/worktrees/firebreathing-reviewed-order-codex-20261231`

**Branch:** `wip/firebreathing-reviewed-order-codex-20261231`, pushed to origin;
last code/results commit before this handoff: `06baa658b`.

**Active goal:** finish mana-redesign batch 11 validation/landing, the faster
primary-only reference check, and remaining mana-redesign verdicts. Batch 11,
the reference check, and the odometer/Hinata orchard stream have already landed
on the shared `phase-1-2-deck-analyzer` branch. Firebreathing validation and
other streams below remain open. Do not mark the goal complete merely because
Codex handed it over.

## User's decision rule

The priority is a fully user-reviewed and validated preferred action order for
each goldfish deck. Work through reviewed but unapplied orders, then draft full
orders where absent. Avoid small tuning of a deck before its full order is
reviewed. Leave decks under substantial work by other agents for later:
Shrines, Panglacial Ramp, Cipher, Recursion, Last Stand, Flicker, Grozoth,
Triple Triad, Planeswalkers, Curses, Coin Flip; Donate is paused. Leave new
1v1-branch decks until the goldfish-deck work is complete.

The user said: “Naturally the mana analyzer can try other orders, but it
shouldn't find anything better. That is the assertion we are making with the
cast order.” A better alternate ordering of the *same selected actions* needs
investigation and a specifically named exception for review. Do not add a
generic “move casts earlier when needed” escape. The analyzer may still choose
different cards, lands, and payments; separate those effects from cast-order
counterexamples. Avoid clairvoyant amendments; use `MTG_NC_SEARCH=1` when a
loss may depend on future knowledge.

The core mana design remains one applier, one line payer, and an independent
oracle, without introducing extra payment search branches. The user accepts
life-aware payment as a 1v1-only default if its CPU cost stays reasonable.

## Firebreathing: approved order, trial not yet adopted

The user approved the full order in
`docs/design/firebreathing-order-review-2026-12-31.md`:
land; Extraplanar Lens; Braid of Fire; Wayfarer's Bauble; selected Pyroclasm;
Akroma face down; Skyship Stalker; Moltensteel Dragon; Inferno Titan; Inferno
of the Star Mounts; Akroma hard cast; Temur Battle Rage; Lightning Bolt;
Comet Storm. Akroma's two cast modes have separate ranks. The document also
locates Bauble, Landscape, Lens imprint, upkeep Braid spends, haste, face-up,
and pump decisions.

The implementation is behind `MTG_FIREBREATHING_FULL_ORDER`, **default OFF**,
in `DecisionProviders.cpp/.h` and `HeuristicArm.h`; no shared landing. It ranks
casts and modes without a funding exception. `test_firebreathing_order.cpp`
passes one case / 35 assertions. The current commits are `5d1aca98b`,
`3c079bc6f`, `3ca836cf1`, and `06baa658b`. Build using `MTG_PGO=0 ./build.sh
release -- --target mtg mtg-test-firebreathing-order`; never invoke bare CMake.

Pilot, same binary at shipped depth 5 / budget 20, 300 standard + 150 2HG:

| Format | Faster / slower | Old → reviewed average win turn | Search work | CPU |
|---|---:|---:|---:|---:|
| Standard | 29 / 2 | 5.8800 → 5.7733 | −3.8% | +3.0% |
| 2HG | 14 / 3 | 6.5667 → 6.4800 | −3.0% | −9.2% |

Slower indices: standard 137, 281; 2HG 2, 121, 126. Standard 137 ties
at turn 6 in an exact depth-8/budget-0 replay. Bounded depth-8/budget-1000
replays tie for standard 281, 2HG 2, and 2HG 121; 2HG 126 is still running.
Bounded results do **not** satisfy the unlimited-depth adoption gate. Shipped
traces for standard 281 and 2HG 2 choose different actions/lands, not just a
different order of identical casts. The remaining exact replays and a disjoint
1000-standard/500-2HG holdout are running. A ten-game NC check made no game
progress in twelve minutes on two workers and was stopped; do not blindly
repeat it.

The independent mana oracle originally threw an “invalid owned/continuation
main preparation” exception while trying alternate payment scripts even with
this order OFF. An oracle-only guard now marks these invalid scripts UNMODELED
and preserves play identity. In matching 20-game checks, order OFF had 33
APPLY-DROP-ORDER misses; order ON had zero misses and zero ORACLE-GAP, with
oracle-on/off identity. There were 772 UNMODELED plans in the ON arm, so this
does not prove complete oracle coverage. The 33 misses show the old order
placing Lens after a cast that Lens-first could still pay for. Details and
links to oracle reports are in the Firebreathing review document.

**No default-on switch, regression acceptance, or shared landing yet.** Before
adoption, complete the holdout comparison, classify every slower with exact
depth-8/budget-0 replay or a clear nonclairvoyant explanation, inspect the
oracle guard, and run the relevant smoke/regression/ground-truth gates. Follow
`.claude/skills/regression-testing.md`; use `scripts/push_queue.py` for a
shared-branch push and run `python3 scripts/check_references_safe.py` before
landing. Do not edit or delete reference games.

## Live jobs at handoff (12:19 UTC)

All artifacts are under
`/workspaces/MagicDeckTester/build/scratch/reviewed-firebreathing-20261231/`.
These shell processes continue independently; their completion will not wake
an agent after this handoff. Poll the exact PIDs (`ps -p PID`) and their logs.
Do not start conflicting big runs without checking the locks and memory.

| PID | Job | Log | State at 12:19 UTC |
|---:|---|---|---|
| 149633 | Unlimited depth-8/budget-0 slower replays, 2 threads | `deep-slowers.log` | Running 37 min; only standard 137 pair finished (both T6). Holds `build/scratch/line-payer/bigrun.lock`. |
| 154986 | Remaining bounded depth-8/budget-1000 replays, 2 threads | `bounded-rest.log` | Running 13 min; standard 137 and 2HG 121 pairs finished (both tied). |
| 156222 | Disjoint 1000-standard/500-2HG paired holdout, 24 threads | `holdout.log` | Running 7 min. Standard old avg 5.9480 and reviewed avg 5.8710 finished; 2HG jobs pending. Uses `build/scratch/line-payer/bigrun-overlap.lock`. |

The holdout input is `holdout.json`; exact-replay inputs are
`deep-slowers.json` and `bounded-rest.json`. Corresponding `*-games/` contain
game traces; `*.wins` files provide paired win turns. Do not infer completion
from partial logs. The exact unlimited jobs do not use `--resume`, so killing
them discards the currently active game. The old binary used by existing
replays was saved as `build/Release/mtg-pre-oracle-guard-20261231`; the live
processes retain their executable image. The new oracle guard does not change
ordinary play.

## Other open mana/order streams

- **Payer life:** `.claude/worktrees/payer-life`, head `1bbb2399e`.
  1v1-only default; full 1v1 CPU gate awaits branch integration. The user
  explicitly does not want excessive 1v1 CPU cost.
- **PHANTOM guarded folds:** `.claude/worktrees/phantom-folds-isolated-20261231`,
  head `ed24ca172`; failed 918-job ground truth, not landed. Read its design
  document before retrying.
- **Buyback:** User approved the complete order, including Exploration and
  Utopia Sprawl before Birds, with only those first two permitted to switch.
  Trial is default OFF after held-out slower games. Two persistent budget-320
  losses changed selected cards/land, not the order of the same selected casts.
- **Elves:** `.claude/worktrees/elves-order-oracle-20261231`, pushed head
  `140859249`; reviewed order default OFF, Wellwisher ON. Its design report is
  `docs/design/elves-reviewed-order-mana-gate-2026-12-31.md`. A 40-game oracle
  showed 17 APPLY-DROP-ORDER misses OFF and zero ON; 7 ENUM-GAP both arms.
  Five gi6 Wave X3–5 gaps come from the Elves scaling-count prune, not the
  payment gate. No engine change was adopted. Earlier exact slower-game
  replays still require classification.
- **Beasts:** `.claude/worktrees/beasts-reviewed-order-final-20261231`, pushed
  head `6c2ec8b02`, default OFF. Its baseline trial is superseded by the
  user's later approval of two Herald/Kaheera exceptions on
  `.claude/worktrees/beasts-kaheera-reviewed-20261231`; coordinate with that
  agent/branch before editing.

Other orders approved or amended by the user are recorded in their respective
review documents/branches. Of particular note: Burn uses the user-approved
landfall-based Searing Blood/Blaze condition; Walls has a specific
defender-before-Zenith funding exception; Minotaur puts Sethron first when the
full line remains payable; Treefolk was explicitly deferred and should remain
as-is. Avoid repeating settled review questions. When asking for a new order
review, show the full order inline and provide its exact absolute file path.

## Immediate continuation

1. Inspect the three live jobs above and update the Firebreathing review with
   complete paired results. Measure the holdout's per-game faster/slower counts
   from its `.wins` files, not just average win turns.
2. Finish the required exact slower-game classification. Check whether any
   true same-selected-action order counterexample exists; propose only a
   specific exception if one does.
3. Decide Firebreathing adoption from the required performance, correctness,
   oracle, and regression gates. Keep the flag OFF if unresolved.
4. Return to the broader user-reviewed goldfish-order inventory, respecting
   active agents and deferred decks above.

This handoff is a state transfer, not a claim that the remaining gates passed.
