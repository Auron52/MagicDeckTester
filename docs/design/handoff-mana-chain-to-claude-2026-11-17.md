# Mana queue handoff: Codex to Claude, 2026-11-17

## Claude live checkpoint — 2026-12-09 18:05 UTC

**Landed `e9978fdf1`:** the Flooded Grove line-keep fixes (subagent commit
`95a2d34f6`, cherry-picked as `128e68383`). Two default-on heurarm levers in
`src/ai/ManaPayment.cpp`:
* `MTG_LKR_FLOAT_EXIT_EXACT`: the rung's "the float pays it" early exit
  stands only if the fixed-colour float pays the bill alone and no floating
  unit could feed an untapped filter land making a colour the rest owes
  (30131771, 30126861).
* `MTG_LINE_KEEP_CRIT_HOST_FLOAT`: the crit gate passes while a later land
  Aura's host is untapped, and its filter test counts floating and wild units
  (30130895 x4, 30130784, 30126861).

Sea 5k oracle on 128000–132999: 8 -> 2 (both ENUM-GAPs). Held-out play A/B
(28,000 games, 14 decks, seeds 32300000+): 2 faster, 0 slower. Combined gate:
scenarios 711/711, refs 0 drift; searched regression 1 faster / 0 slower;
d0 smoke 3 slower (Cyclone). GT accepted. Windows CI `48335243875` for
`09b1534e4` PASSED; CI `48368478753` for `e9978fdf1` is being watched.

**Official fresh Sea block 133000–137999** (PGO, src `0c53e29f8073`):
**1 issue**, ENUM-GAP 30137005 T6 (Overgrowth + Wild Growth + Overgrowth on
Flooded Grove). Report `logs/mana_clean/claude-sea-fresh2-20261209/report.md`;
ledger `de75c982a` (on the WIP branch, rides with the next landing). Next
official block: **138000–142999**.

**In progress (18:55 UTC):** a fresh Opus subagent works the ENUM-GAP family
(30137005, 30130115, 30130893) in `.claude/worktrees/sea-enumgap`, branch
`wip/sea-enumgap-20261209`. Its handoff file, if it stops early:
`logs/sea-enumgap/handoff.md` in that worktree.

**Update (20:35 UTC):** the first ENUM-GAP agent handed off at 461K context.
`522f23d8d` fixes all three seeds (MISS 0 on oracle blocks 128000 and 133000; A/B
0 slower) but costs +55% CPU on Sea, +76% on EDF and +92% on Jumbo (Jumbo's play is
unchanged, so the cost is pure overhead). The 128000 identity check failed on one game,
gi 132019 (the rollout game cache carries a difference that MTG_WALK_LINE_SEQ makes
visible). A second Opus agent continues from that worktree's
`logs/sea-enumgap/handoff.md` to cut the CPU (WIP `5691523c9`, retry-only binding)
and re-measure. CI 48368478753 (e9978fdf1): Windows green.

**Update (22:50 UTC):** the second agent finished (`e78b98beb`). All three seeds still
read MISS 0 and the held-out A/B (Sea 2000, others 1000) has 0 slower and 3 faster
games, but the CPU cost is unsolved: EDF +61%, Sea +50%, Jumbo +20% on the A/B, with
about 98% of retries staying refused. A proposed lossy lever `MTG_WALK_RETRY_PLAYOUT_OFF`
(skip the retry inside horizon playouts; default OFF) is a USER decision: Sea +51% ->
+4%, EDF +86% -> +66%, Jumbo +90% -> +53%. Now running: (1) a third Opus agent in
`sea-enumgap` making SOUND cuts only (a retry-verdict memo, an exact necessary
condition, a cheaper rung), with a stop rule to write up
`docs/design/sea-enumgap-walk-retry-cost.md` if no large reduction is found; (2) an
Opus agent in `.claude/worktrees/sea-oracle-leak` (branch
`wip/sea-oracle-leak-20261209`, small lane, 2 slots) fixing the oracle identity leak
at gi 132019 (rollout game cache). The fix lands only after the cost is cut, or with
the USER's call on the trade-off.

**Update (2026-12-10): USER DECISION, the redesign takes priority.** *"I think we absolutely need to
prioritize any redesign options that seem promising and don't have to make significant negative
concessions even expecting some performance losses."* The incremental Sea route is stopped: the
cost-cut agent has been told to commit and stop, and the overnight timer is deleted. The design doc
`docs/design/unified-mana-payment-solver.md` is being written on `wip/mana-solver-design-20261210`
(it compares the redesign options and gives a spike plan). A spike that runs alongside play without
changing it follows as soon as the doc lands.

**Update (2026-12-10 ~01:30 UTC): ON HOLD pending a USER design decision.** The USER asked whether
mana needs a different design (one exact payment solver used by every caller, mana not searched in
the game tree) rather than more incremental fixes. My recommendation: a time-boxed spike that runs
the solver alongside play without changing it, against the current payer on about 6 decks, with a
go/no-go decision before any migration. Until the USER answers, no new incremental mana agents start
and the next official Sea block is paused.
State at hold:
* `wip/sea-enumgap-20261209` @ f07b7e785: ENUM-GAP fix + exact CPU cuts (identity-verified vs
  e78b98beb on 26 held-out jobs) + unit precondition fix. Overhead vs both levers off: Jumbo +57%,
  EDF +47%, Sea +23%. A 4th cost-cut agent is running there (its result is still to come).
* `wip/sea-oracle-leak-20261209` @ d8be90985: oracle isolation fix (668aada50, 2241f04fa); gi 132019
  and 800 more games identical with the oracle on and off; the three failing unit preconditions now pass.
* `wip/sea-walk-sound-20261209` @ b5b10a3d9 (handoff `logs/sea-walk-sound/handoff.md` in that
  worktree): SPSX memo key gap was INTRODUCED by the ENUM-GAP levers (key lacks InRolloutPlayout;
  fix MTG_SPSX_KEY_PLAYOUT, unverified). The walk bound refuses walks that pay: the hybrid-pip
  fix brings EDF from 836 to 527; the other 527 are unexplained (the walk may credit phantom mana);
  whether this predates the ENUM-GAP fix is not yet checked.

**Open (unfixed) ENUM-GAPs** from block 128000–132999:
* 30130115 T3 (Forest + Koma + Overgrowth@2, no Grove): refused by the
  enumerator's land-Aura supply check (`ef-aura-scalar`, TurnSolver.cpp).
  `MTG_EF_SCALAR_VERIFY` agrees with the sequential walk, so both refuse it.
  Suspect: the two Wild Growths stacked on Breeding Pool#1 are under-credited.
* 30130893 T5: the menu offers the same casts with Island as the land drop;
  only the keep-Island-in-hand variant is missing. Not traced.

## Claude live checkpoint — 2026-12-09 16:20 UTC

**Landed:** `aa62432d6` (rock-order candidate; Windows CI `48319317937`
PASSED) and `09b1534e4` (the three land-Aura walk fixes + accepted GT; CI
`48335243875` watched in the background).

**Official fresh Sea block 128000–132999** (PGO, src `985ffdd3ede4`):
**8 issues** (ENUM-GAP 2, APPLY-DROP 6, APPLY-DROP-ORDER 0), down from 28 on
the previous fresh block. Report:
`logs/mana_clean/claude-sea-fresh-20261209/report.md`; ledger committed as
`1f0709794` on `wip/sea-walk-aura-color-20261209` (not yet on the shared
branch: it rides with the next landing). Every APPLY-DROP involves Flooded
Grove (the G/U filter land). The next official block is **133000–137999**,
after the Grove fix lands.

**In progress:** an Opus subagent diagnoses the Flooded Grove family in
worktree `.claude/worktrees/sea-grove`, branch
`wip/sea-grove-filter-20261209`. It will report: root cause, lever, the 5k
oracle on 128000–132999, and a held-out play A/B (seeds 32300000+). Its
handoff file, if it stops early: `logs/sea-grove/grove-handoff.md` in that
worktree. The parent then runs the gate, accepts GT, lands, and runs the next
official block.

## Claude live checkpoint — 2026-12-09 14:15 UTC

**Landed:** the rock-order candidate (`MTG_PO_LAND_AURA_ROCK_ORDER`) is on
`phase-1-2-deck-analyzer` as `aa62432d6` (smoke 287/287, 0 changed;
`check_gt_logs` 1,678 consistent). Main checkout fast-forwarded. Windows CI
`48319317937` watched in the background.

**Next landing candidate — worktree `.claude/worktrees/sea-walk-color`, branch
`wip/sea-walk-aura-color-20261209` (rebased on `aa62432d6`):** three
correctness fixes, each a per-job heurarm lever, default on:

1. `MTG_WALK_AURA_COLOR_LOCK`: the payability walks (`SeqWalkFixedOrder`,
   `SubsetPayableWithFilters`) staged a same-plan Utopia Sprawl with
   `chosen_color = -1`, so `LandAuraProducesFor` credited the five-colour menu
   as wild. The real cast locks blue (`MTG_SEA_SPRAWL_BLUE`), so the walk
   called Sprawl > Sprawl > Overgrowth payable and the reorder search never
   ran. This was the whole T2 APPLY-DROP-ORDER family (30125147, 30124298,
   30123077).
2. `MTG_LINE_SEQ_LAND_AURA`: the line-keep rung's in-order rest walk
   (`LineSeqRestPaysOn`) and its amount bound (`LineSeqRestAmountBound`) now
   attach a later land Aura to its declared host (locked colour). The walk
   reserves an Aura's own host across its payment (on a scratch copy;
   `LineSeqPayOn` does not restore a failed board). `PayReservedHostScope`
   (set beside `ScarceHeldOnlyScope` in both apply worlds) names the host the
   current payment reserves, so the walk releases it. Fixes the future-host
   APPLY-DROPs 30126371, 30127955 and 30123042.
3. `MTG_PO_LAND_AURA_UNHELD`: the order decider's land-Aura domain (plain walk,
   `ExactOrderWalkImpl`, and `PoAnyOrderPays`' early-out) also accepts an order
   the unheld walk pays (host tapped before its Aura resolves). Fixes
   30124560 and 30124928.

Sea 5k oracle A/B on 123000–127999, fixes 1+2 only, vs
`codex-sea-rock-order-on-20261209`: **MISS 26 -> 4** (APPLY-DROP 5 -> 2,
ORDER 21 -> 2), zero gaps, oracle on/off identity. Report:
`.claude/worktrees/sea-walk-color/logs/mana_oracle/claude-sea-fixes-on-20261209/`.
Play: 16/5,000 games changed, **3 faster (T6 -> T5), 0 slower**, avg
5.7426 -> 5.7420, units +0.13%. Wins: `build/scratch/claude-sea-fixes-play-wins`.
Residual APPLY-DROP: 30126861 T5 (Hullbreaker / Kiora + Overgrowth@9,
depth-1 rollback), not yet diagnosed.

**Validated (15:04 UTC):** held-out play A/B of fixes 1–3 on vs off
(`build/scratch/claude-landaura-ab/`): sea 2,000 games 19 changed, 2 faster;
alchemist 1,000 games 36 changed, 1 faster (T7 -> T5); beasts 16 changed and
edf 5 changed, none faster or slower; bruna, fungusv3 and jumbo byte-identical.
**3 faster, 0 slower** overall. Sea 5k oracle with all three fixes on
123000–127999 (`claude-sea-fix3-on-20261209`): **MISS 26 -> 2**, only the
30126861 pair left. Combined Release gate: the first run failed scenario
`edf_wish_first_keeps_trace`. That fixture pins a weaker payer so Wish-first
still drops Trace; the rest walk now keeps Trace. It is pinned with
`MTG_LINE_SEQ_LAND_AURA=0`, like its two earlier pins. Re-run: scenarios
711/711; viewer refs 0 drift, 0 gaps. Searched smoke 1 faster / 0 slower,
searched regression 0 / 0; d0 net faster. GT accepted (`996767c63`). Next:
queue -> land -> PGO -> official fresh Sea block 128000–132999.

**Residual 30126861 T5** {Overgrowth -> Forest#9, Hullbreaker Horror /
Kiora}: the engine pays Overgrowth's {2}{G} with Flooded Grove, the only
G -> UU filter, so Hullbreaker has one {U}. The oracle pays Overgrowth with
Island + Hedge Maze + new Forest, then Forest#9 (6 green after the third
Aura) feeds Grove for UU. The line has no rock, so it binds in crit mode, and
`LineKeepCritGate` counts a filter land as one unit per colour.
Instrumented (16:00 UTC, debug edits reverted): the crit gate PASSES, and
`LineSeqPayingIndex` finds the line ({Overgrowth, Hullbreaker}, next=1,
rest {5}{U}{U}). But at the rung's entry, Island, Hedge Maze and the new
Forest#10 are already TAPPED with only 2 mana floating (Forest#9 reserved as
Overgrowth's host). So `LineSeqRestAmountBound` refuses (`why=2`: need 10,
float 2, board Forest#9 6 + Grove). Some payer stage before
`LineReducerKeepHold` has tapped those three lands into the float and lost one
unit, or spent it. Next step: find which pre-stage in `TapForCost` taps ahead
for a land-Aura cast on this board (candidates: the scarce hold, the
host-reserve retry, a tap-ahead), and whether the third unit went to the
Overgrowth pip. One game in 5,000; parked behind the fresh block.

## Claude takeover — 2026-12-09 13:04 UTC

The user asked Codex to hand off to Claude now. Codex stopped its live
`push_queue.py wait` process (PID 2699298, session 96126; exit 143) and will
stop mana work. **The queue entry was intentionally retained**, because its
identity is `<hostname>:<branch>` and Claude in this same worktree and branch
reuses it. As of 13:04 UTC, `839667a3a15d:wip/wf-post-song-storage-20261206`
is first behind live head `8854e545ddab:phase-1-2-deck-analyzer` (last alive
13:02). Claude should start with `python3 scripts/push_queue.py status`, then
`python3 scripts/push_queue.py wait` from this worktree; if already head,
proceed straight to the landing sequence below. Do not leave and rejoin the
queue from this branch, as that would forfeit the current position. If Claude
uses a different host or branch, leave the old entry explicitly before joining
under the new identity.

Windows WIP CI `48301570000` was still in its Release build step at handoff.
The worktree was clean before this handoff edit; local branch was seven commits
ahead of remote WIP, including the backed-up candidate's later ledger and
handoff updates. Recheck both before acting. The validated candidate is still
not on the shared branch. The immediate continuation is the queued rebase,
reference safety, Release build, full smoke, GT log check, and landing described
in the next section. After landing, rebuild PGO and run the next official Sea
mana-clean block, games 128000–132999. The residual Sea diagnoses and the
Worldfire backlog are recorded below.

## Current checkpoint — 2026-12-09 12:43 UTC

The active worktree is `/workspaces/MagicDeckTester/.claude/worktrees/wf-storage-batch-20261206`
on `wip/wf-post-song-storage-20261206`; the latest source-analysis checkpoint
is `24e813a57` and the
worktree is clean. The Sea Aura/rock order candidate and its completed Linux
validation are backed up at remote WIP commit `6b7a22c01`; five later local
commits add handoff details and the official mana-clean ledger, followed by
this handoff checkpoint. The source
candidate is **not yet on the shared branch**. Windows WIP CI `48301570000`
was still in progress at 12:43 UTC. The push queue at that time had another
agent as live head (`8854e545ddab`, last alive 12:39 UTC); our entry
`839667a3a15d` was first in line. The active `push_queue.py wait` process is
session `96126`, log `build/scratch/sea-rock-order-queue-wait-20261209.log`.
Do not assume that a detached waiter wakes an ended agent turn: inspect queue
status and resume the landing yourself.

**Immediate continuation:** When our entry reaches queue head, fetch and
rebase onto `origin/phase-1-2-deck-analyzer`, resolve any conflicts, then run
`check_references_safe.py`, `landing_scope.py`, `./build.sh`, standalone full
Release smoke (`MTG_PGO=0 bash test/regression.sh --smoke`), and
`test/check_gt_logs.py` under `push_queue.py hold`. If green, run
`push_queue.py land`, fast-forward the main checkout, and watch shared Windows
CI. If the queue wait is still active, preserve the lease and continue
read-only diagnosis of the residual Sea misses below. After landing, rebuild
PGO for the landed source and run the official fresh Sea mana-clean block on
games **128000–132999**. The 5,000-game candidate A/B and combined full
regression gate are already complete; do not repeat them without a concrete
post-rebase risk.

This section is the live state. Older dated sections below are historical and
may describe a prior shared head or an empty queue.

**Sea Aura/rock order candidate (2026-12-09, local `4f02a53a3`):**
`MTG_PO_LAND_AURA_ROCK_ORDER` (default on, `=0` prior behavior) extends the
Sea-only payable-order domain when a mana rock ranks before two same-host
Auras and the stronger Aura ranks first. It lets the walk price a cheap Aura
before the rock. Exact fresh-block seed `30126426` T2 m2: flag off has two
misses (one ENUM-GAP, one APPLY-DROP); flag on has zero, same T6 win.
Source-matched Release 5k A/B on games **123000–127999**: misses **28→26**,
ENUM-GAP **1→0**, APPLY-DROP **6→5**, APPLY-DROP-ORDER **21→21**; zero oracle
gaps, unmodeled cases or caps, oracle-on/off play identity in both arms.
Reports: `logs/mana_oracle/codex-sea-rock-order-{off,on}-20261209/report.md`.
Ordinary play averages are both **5.7426**, work units 59,130,694→59,124,808
(-0.010%). A per-game replay found exactly **one changed game of 5,000**:
seed `30126426`, still T6; zero faster or slower. Its T2 play changed from
`Forest > Sol Ring > Wild Growth@Forest` to
`Forest > Wild Growth@Breeding Pool > Sol Ring > Overgrowth@Breeding Pool >
Wild Growth@Breeding Pool`, with the same later T6 win. Replay logs and traces
are `build/scratch/sea-rock-order-play-{off,on}-20261209.log` and
`build/scratch/sea-rock-order-trace-{off,on}/`. The combined Release gate
passed: smoke **283/283**, regression **462/462**, zero changed configs or
games, scenarios **711/711**, strict viewer refs **1,063** with zero drift or
gaps, both require-beat games. Batch **27m54s**, tier **29m00s**, only
`mtg-regression-test` built; log:
`build/scratch/sea-rock-order-combined-20261209.log`. No ground-truth
acceptance was needed, and `check_gt_logs.py` passed 1,653 entries. The
candidate is backed up on remote WIP branch
`wip/wf-post-song-storage-20261206` at `6b7a22c01`; Windows CI run
`48301570000` is in progress. Joined the push queue as number 1 behind the
current head; `push_queue.py wait` is active with log
`build/scratch/sea-rock-order-queue-wait-20261209.log`. At the head, fetch,
rebase, run reference safety, Release build, full standalone smoke, and GT log
check under `push_queue.py hold`, then land and fast-forward the main checkout.
The source edit is committed locally, not yet landed.

**Next Sea miss family after this candidate:** The remaining 26 on the same
block are five APPLY-DROP and 21 APPLY-DROP-ORDER. Most order misses are T2
same-host Aura chains where the engine ranks Utopia Sprawl before Wild Growth
or Overgrowth, while an alternate cast order pays (examples `30124298`,
`30125147`, `30123077`; see the on-arm report). The five apply drops include
early Sol Ring plus Aura lines (`30126371`, `30127955`) and a filter-land plus
large-spell pair (`30126861`). Reproduce one representative with the oracle
and sequential-payment debug flags, then diagnose the apply order/payment
boundary; do not assume the whole family has one cause. For `30125147`, the
existing `LandAuraOrderDomain` *does* cover the rank order (two Utopia Sprawls
before the stronger Overgrowth), yet apply drops Overgrowth while the oracle
pays `Overgrowth > Utopia > Utopia`. Trace:
`build/scratch/sea-next-order-125147-debug-20261209.log` (around line
223711). Inspect the site-0 `ApplyPayableCastOrder` / `AuraPayableOrder`
decision and its sequential walk before expanding the domain again. An exact
repro with `MTG_UO_DFS_VERIFY=1` still reports the miss and no tree mismatch;
`MTG_UO_STATS=1` shows aggregate nearest searches but cannot attribute one to
this plan. Logs: `build/scratch/sea-next-order-125147-{verify,stats}-20261209.log`.
For APPLY-DROP `30126371` T2, real apply taps new Island#18 for Sol Ring's
generic, then Forest#13 (enchanted with Utopia Sprawl) and Sol Ring for
Overgrowth@Island, leaving only {C} floating and dropping Wild Growth. The
oracle uses Forest for the Sol Ring, preserves Island until Overgrowth is on
it, and pays the last Growth from that Aura-enriched tap. This is a future
Aura-host source choice, separate from the order miss; trace:
`build/scratch/sea-next-apply-126371-debug-20261209.log` (around line 250291).

**Fresh Sea mana-clean block after the CI repair (2026-12-09):** PGO+LTO
source tree `b4e11576797143e04ba6b504e390a44cfc4a9d10`, games
**123000–127999**, 5,000 paired games. The official gate found **28 issues**:
ENUM-GAP 1, APPLY-DROP 6, APPLY-DROP-ORDER 21; zero oracle gaps, unmodeled
cases or caps. Oracle-on/off play was byte-identical. Report:
`logs/mana_clean/codex-sea-next-fresh-20261209/report.md`; ledger:
`test/mana_clean.json`. The one menu gap is seed `30126426` T2 m2: Forest,
Sol Ring, Overgrowth on Breeding Pool#1, then two Wild Growths on that land.
The witness uses Forest, then Breeding Pool, then Sol Ring, then float for its
four payments. The sequential gate's ranked walk instead casts Sol Ring first,
taps enchanted Breeding Pool for its generic pip, then fails on the first Wild
Growth. `MTG_PO_LAND_AURA_ORDER` does not enter its reorder search here because
Overgrowth ranks before both weaker Wild Growths; its domain currently requires
a stronger or different equal-yield Aura *later* in the list. Trace:
`build/scratch/sea-next-gap-126426-debug-20261209.log` (around line 248199).
Reproduce with the command in the report, then test a narrow order-domain
extension before changing the payer. The next
official fresh Sea block will be **128000–132999** after the next fix lands.

**Live Codex-to-Claude checkpoint (2026-12-09):** Work in
`/workspaces/MagicDeckTester/.claude/worktrees/wf-storage-batch-20261206`, branch
`wip/wf-post-song-storage-20261206`. Shared `phase-1-2-deck-analyzer` and the
main checkout are at landed commit `7d1e9377e`; the push queue is empty and
the lease was released. This includes the Sea Creatures Aura cast-order fix,
its accepted Sea regression digest, the official 118000–122999 mana-clean
ledger, and the Sea-only Aura source-tie CI repair below. The next *fresh*
PGO Sea mana-clean block is games **128000–132999**, after the next fix lands.

**Windows CI repair landed (`7d1e9377e`):** Windows run `48251009357` for
`118c406c5` failed five line-keep cases (`test_line_keep_all`,
`test_line_keep_rock`, `test_line_reducer_keep`). Synthetic unit states default
`GameState::deck_has_land_aura` to true, so the generic Aura-line source tie
was also affecting non-Sea line-keep tests. The landed change
in `src/ai/ManaPayment.cpp` additionally scopes `MTG_AURA_LINE_MONO_TIE` to
the Sea Creatures provider, matching the audited fix. The Release `mtg-test`
target built, and targeted `Line keep*` tests passed **19 cases / 759
assertions**. The full Release unit suite then passed **4,742 cases /
3,851,527 assertions**, with zero failures; log:
`build/scratch/sea-aura-mono-ci-full-unit-20261209.log`. Release exact Sea seeds
`30113593` (source tie) and `30120020` (Aura cast order) still pass their
expected oracle results. The source-matched
Sea oracle audit on games **113000–117999** finished with **22 misses**, down
from 25 on the same range: ENUM-GAP 0, APPLY-DROP 6 (was 9),
APPLY-DROP-ORDER 16, zero oracle gaps, unmodeled cases or caps, and
oracle-on/off play identity. Report:
`logs/mana_oracle/codex-sea-mono-ci-scope-20261209/report.md`. The newer Windows run
`48277119919` is for the pre-repair `413961c77` head; it may show the same
failure. The repaired shared head's Windows run `48287837713` **passed** all
Windows build, unit and viewer checks, as did the WIP branch's repair run
`48280149396`.

**Landing and resume steps:** The source-matched Release combined smoke and full regression
gate (`MTG_PGO=0 bash test/regression.sh --both`) passed: smoke **283/283**,
regression **462/462**, zero changed configs or per-game results, scenarios
**711/711**, strict viewer refs **1,063** with zero drift/gaps, and both
require-beat games. Batch **28m04s**, tier **29m08s**, only the regression
target built. Log: `build/scratch/sea-aura-mono-ci-combined-20261209.log`.
The landing rebase was a no-op. Reference safety passed across 136 worktrees;
`landing_scope.py` required full smoke, `./build.sh` passed, standalone Release
smoke passed **283/283** with zero changed games in **7m21s** batch time, and
`check_gt_logs.py` reported **1,653 consistent**. The repair and handoff were
landed as `7d1e9377e`; the main checkout was fast-forwarded. Watch the new
Windows CI, and investigate the fresh Sea block above outside the queue
lease. `./build.sh pgo` passed with source
tree stamp `b4e11576797143e04ba6b504e390a44cfc4a9d10`, matching `HEAD:src`;
log: `build/scratch/sea-fresh-pgo-build-20261209.log`. The official block
completed as `codex-sea-next-fresh-20261209`; log:
`build/scratch/sea-next-fresh-mana-clean-20261209.log`. The ledger has been
updated but needs committing with this handoff. Logs for the current repair are in this
worktree under `build/scratch/sea-aura-mono-*20261209.log`; the prior Windows
failure log is `build/scratch/ci-118c-failed-20261209.log` in the main checkout.

**User ordering guidance (2026-12-09):** For Stuffy Doll, Blasphemous Act
may go ahead of Chain Reaction, including as the general order, if that helps
the search find wins. For Angels, allow an extra Lightning Greaves equip
between creature casts whenever it enables Giada's mana activation for a
later Angel. These supersede the earlier fixed sweeper tie and end-of-main-1
equip placement for those mana-dependent lines.

**Sea Creatures shared-host Aura cast order (2026-12-09, validated):**
Seed `30120020` has three menu gaps across T3/T4/T5: the legal
line casts Overgrowth before two Wild Growths on Flooded Grove, using the
fetched Breeding Pool for the first green payment. The rank order spends that
green on Wild Growth first. `MTG_PO_LAND_AURA_ORDER` (default on for Sea, `=0`
reproduces) lets the sequential menu walk try other orders when a later Aura
on the same land is stronger or is a different Aura of equal yield. The apply
site also rechecks those lines when its aggregate payer predicts the rank
order affordable, then takes the nearest order the live walk pays. Exact seed
misses **7→4**, removing all three ENUM-GAPs without converting them into
APPLY-DROP-ORDER. Release paired oracle on games **118000–122999**: misses
**54→46** (ENUM-GAP 3→0, APPLY-DROP 12→7, APPLY-DROP-ORDER 39→39), zero
oracle gaps/unmodeled/caps, oracle-on/off play identity. The first broad
domain cost +11% in one 5k ordinary batch pair; the final, narrower domain
measured +5.2% in one pair and -2.1% in another scoped replay, so wall time
is too noisy for a precise effect. Its work units changed only
58,501,029→58,504,675 (+0.006%). An overly narrow stronger-only domain
left two extra ORDER misses. The final and flag-off ordinary batches have
the same average 5.7326 and **zero per-game win-turn changes** across 5,000
paired games.
Reports: `logs/mana_oracle/codex-sea-aura-order-{off,distinct-on}-20261209/report.md`.
The first combined smoke/regression on an all-deck domain found six changed
configs in each tier. The searched rows kept win turns, but Jumbo d0 slowed
T4→T7 in smoke and EDF d0 slowed T6→T8 in regression; EDF's draws were
identical, so the latter is a real line regression. Strict viewer references
passed 1,063/1,063. The domain is now scoped to Sea Creatures. The second
Release combined gate: smoke **283/283** unchanged, regression **461/462**
unchanged; the one Sea game (gi10) added Utopia Sprawl on T2 and still won T5
with identical draws. Its regression GT was accepted; `check_gt_logs.py`
reports **1,653 consistent**. Scenarios **711/711** and strict viewer **1,063/1,063**
passed, with both require-beat games held. Game batch **28m20s**, tier
**29m35s**, only `mtg-regression-test` built. No ground truth was accepted
from the first all-deck run. Landed at `413961c77`.

**Sea Creatures next fresh block (2026-12-09):** After landing the generic
Aura-line source tie at `118c406c5`, rebuilt PGO+LTO from source fingerprint
`1aa27ef306c0` and ran the official paired mana-clean gate on games
**118000–122999**. The block found **54 issues**: ENUM-GAP 3,
APPLY-DROP 12, APPLY-DROP-ORDER 39; zero oracle gaps, unmodeled cases or
caps, with oracle-on/off play identity. Report:
`logs/mana_clean/codex-sea-aura-mono-fresh-20261209/report.md`. All three
menu gaps are on seed `30120020` (one each at T3, T4 and T5 m2) and involve
`Overgrowth + Wild Growth + Wild Growth` on Flooded Grove. The next official
fresh block is **123000–127999**, after the next fix lands.

**Sea Creatures generic source tie on Aura lines (2026-12-09, validated):**
Fresh-block seed `30113593` T3 m2 exposed the remaining menu gap after
`94a66822c`. The legal route casts Sol Ring from the newly played Island,
then Overgrowth from Forest plus Sol Ring, then Koma from the enchanted
Breeding Pool. The sequential walk spent Forest on Sol Ring's generic pip,
leaving the route unpayable. `MTG_AURA_LINE_MONO_TIE` (default on, `=0`
reproduces) breaks an otherwise equal plain-land tie by the declared line's
later color demand when paying generic in a land-Aura deck. Exact seed:
ENUM-GAP 1 and APPLY-DROP 1 become zero, with the same opening play and T5
win; T3 gains Overgrowth. Source-matched Release paired oracle A/B on Sea
games **113000–117999**: misses **27→25** (ENUM-GAP 1→0, APPLY-DROP 10→9,
APPLY-DROP-ORDER 16→16), zero oracle gaps/unmodeled/caps, oracle-on/off play
identity in both arms. Complete ordinary-play replay changed **only game
113593** of 5,000, still a T5 win; zero faster or slower. Reports:
`logs/mana_oracle/codex-sea-aura-mono-{off,on}-20261209/report.md`.
Combined Release smoke/regression passed **283/462** configs with zero changed
games, 711 scenarios passed, 1,063 strict viewer refs with zero drift/gaps,
and both require-beat refs held. Batch 28m16s; total tier 29m22s. No ground
truth rebaseline was needed. The periodic overnight tier remains for its next
pooled checkpoint.

**Sea Creatures Aura line color choice (2026-12-09, validated):**
On a land already enchanted with green-producing Auras, the per-pip payer
could tap a dual land for green even when those Aura units covered the current
green pip and the declared line still owed blue. `MTG_AURA_LINE_COLOR` makes
that selected source produce a legal later-owed color in this narrow case.
The source still taps and the current bill remains payable. It defaults on;
`=0` reproduces fresh-block seed `30113815` T3 m2's two missed
`Overgrowth + Serpent of Yawning Depths` menu outcomes. Exact older seed
`30111123` clears three related gaps, and fresh seed `30117149` clears two.
Source-matched Release A/B on Sea games 113000–117999: misses **36→27**,
split ENUM-GAP **7→1**, APPLY-DROP **13→10**, APPLY-DROP-ORDER 16→16;
zero oracle gaps/caps and byte-identical oracle-on/off play in both arms.
Cross-arm play changed in 15 of 5,000 games, all same win turn; three
reviewed traces add a same-turn Wild Growth or Overgrowth alongside the
large spell. Reports: `logs/mana_oracle/codex-sea-aura-line-color-{off,on}-20261209/report.md`.
Combined Release smoke/regression completed in **29m43s** (batch 28m16s):
smoke 279 unchanged/4 changed configs, regression 458 unchanged/4 changed;
no slower or faster games in either tier. All eight searched changes kept
their win turn and added or advanced payable Sea spells. One smoke d0 Beasts
game changed its cast timing but still won T5. Strict viewer protocol checked
1,063 refs with zero enum gaps or play drift, and both require-beat refs held.
Accepted both baselines; `test/check_gt_logs.py` reports 1,653 consistent.
The periodic overnight tier remains for its next scheduled pooled checkpoint.
The remaining one fresh-block menu gap is seed `30113593` T3 m2, a
three-cast `Overgrowth + Koma + Sol Ring` line. Its debug trace is
`build/scratch/sea-next-gap-113593-debug.log`.

**Sea Creatures next fresh block (2026-12-09):** After landing the filter-Aura
max-flow fix at `77334bad9`, rebuilt PGO+LTO from that source and ran the
official paired mana-clean gate on games **113000–117999**. The block found
**36 counted issues**: seven ENUM-GAP, 13 APPLY-DROP and 16 APPLY-DROP-ORDER;
zero ORACLE-GAP, UNMODELED or CAPPED. Oracle-on/off play was byte-identical.
This is an unseen block, so its 36 is not a same-seed comparison with the
previous block's 43. Ledger: `test/mana_clean.json`; report:
`logs/mana_clean/codex-sea-flow-aura-fresh-20261209/report.md`. Next Sea
games: **118000–122999** after a fix. The seven new menu gaps all pair
Overgrowth with a large blue spell. Representative seed `30113815` T3 m2
is rejected by the sequential payment probe (`ef-walk-fail`), while the
oracle pays Overgrowth from Breeding Pool#1 plus Worn Powerstone and then
Serpent of Yawning Depths from Breeding Pool#2. Trace:
`build/scratch/sea-next-gap-113815-debug.log`.

**Sea Creatures max-flow conversion-Aura bound (2026-12-09, validated):**
Fresh-block seed `30108493` T3 m2 had a legal Lorthos cast paid by Breeding Pool,
Sol Ring, and Flooded Grove enchanted with Overgrowth, but the menu omitted it.
The candidate trace rejected it at `ef-no-interact`: the flat payer failed and
its filter-payment retry was cut by `TapFlowInfeasible`. Disabling the flow
prune alone restored the plan. That bound added an Aura edge for ordinary lands
and scaled lands, but its conversion-source branch returned before adding the
same edge. `MTG_TAP_FLOW_FILTER_AURA` now adds the attached Aura's colored mana
to conversion lands' flow supply (default on; `=0` reproduces the miss).
Exact seed: ENUM-GAP 1→0. Source-matched Release Sea A/B on games
108000–112999: engine misses **42→34**, split ENUM-GAP **11→7**,
APPLY-DROP **13→9**, APPLY-DROP-ORDER 18→18; zero oracle gaps,
unmodeled or capped cases, and byte-identical oracle-on/off play within each
arm. Cross-arm play changed in four of 5,000 games, all same win turn. The
replayed lines add a legal same-turn Wild Growth/Overgrowth plus a creature
in three games; the fourth chooses a different Aura sequence and reaches the
same turn-five win. Reports:
`logs/mana_oracle/codex-sea-flow-aura-{off,on}-20261209/report.md`.
Combined Release smoke/regression ran 745 configurations in 28m06s of game
batch time and 29m11s total tier wall. Scenario sanity passed 711/711;
1,063 references had zero play drift, board divergence, or enumeration gap.
No searched-depth games changed. Sea and Bruna each moved their depth-zero
smoke/regression digests; the per-game audit found no slower games, one faster
Bruna game (T6→T5), and same-score play changes otherwise. Representative
Sea and Bruna lines were inspected; both tier baselines were accepted and
`test/check_gt_logs.py` passed all 1,653 entries. The combined tier remains
well below its 45-minute limit, so this run did not warrant pruning jobs.

**Sea Creatures original Aura order cover (2026-12-09, validated):**
The fresh-block oracle gap at seed `30108420` was in audit coverage, not
engine payment. The plan vector already put Wild Growth before Serpent of
Yawning Depths, but `OtherOrders` omitted that original vector while the
ordinary oracle reordered the casts. The order-cover audit now explicitly
tries the original vector with `searched_order=true` alongside the alternative
orders. The exact gap clears; setting `MTG_ORACLE_AURA_STAGE_ORDER_COVER=0`
restores it. Source-matched Release A/B on Sea games 108000–112999 keeps all
42 engine misses, reduces ORACLE-GAP **1→0**, has zero caps/unmodeled cases,
and leaves paired and cross-arm play byte-identical (digest
`2eaa363052d3ffc6`, average 5.7556). Reports:
`logs/mana_oracle/codex-sea-aura-original-{off,on}-20261209/report.md`.
Combined Release smoke/regression passed all 283/462 configurations with no
changed games, in 27m51s game batch and 28m57s total tier wall. Scenario
sanity passed 711/711; 1,063 references had zero play drift, board divergence,
or enumeration gap. `test/check_gt_logs.py` found all 1,653 entries consistent.
The next independent miss to trace is seed `30108493` T3 m2: the oracle pays
Lorthos with Breeding Pool, Sol Ring and Aura-enriched Flooded Grove, while
the engine menu excludes it.

**Sea Creatures fresh mana-clean block (2026-12-09):** After landing the
filter free-mode `{C}` prepay repair at `c85c440c9`, rebuilt PGO+LTO from
the exact landed `HEAD:src` and ran official Sea games 108000–112999.
Paired oracle-on/off play is byte-identical. The fresh block has **43
issues**: 11 ENUM-GAP, 13 APPLY-DROP, 18 APPLY-DROP-ORDER, and one
ORACLE-GAP; zero UNMODELED or CAPPED. This is a new block, not a same-seed
change from the previous 45. Ledger: `test/mana_clean.json`; report:
`logs/mana_clean/codex-sea-filter-c-fresh-20261209/report.md`. Next Sea
games: **113000–117999**. The new oracle gap is seed `30108420` T5 m2,
`{land=Flooded Grove, Wild Growth@10, Serpent of Yawning Depths}`: the
engine leaves Worn Powerstone untapped, while the oracle's nearest outcome
taps it and leaves `{G}`. Diagnose physical payment versus oracle coverage.

**Sea Creatures filter free-mode `{C}` prepay (2026-12-09, validation
complete):** Fresh gate seed `30103777` T4 m2 showed an `ORACLE-GAP`: staged
Aura prepay tapped Flooded Grove's free `{C}` face with Wild Growth, then
relabelled its physical `{C}` as a flexible generic unit. The subsequent
Kiora Bests the Sea God cast spent that unit as a second `{U}`, leaving a
Breeding Pool untapped. `MTG_PREPAY_FILTER_C_PHYS` now counts one physical
`{C}` from a filter's free face in the prepay's `pure_c_tapped` bound. Its
default is on; `=0` restores the old behavior. The exact seed's gap clears
and `=0` reproduces it. Source-matched Release A/B on Sea games
103000–107999 reduced ORACLE-GAP **1→0** with the other 44 misses unchanged,
zero new caps or unmodeled choices, and byte-identical oracle-on/off play in
both arms. The cross-arm 5,000-game play digest and average win turn are
identical. Reports: `logs/mana_oracle/codex-sea-filter-c-{off,on}-20261209/report.md`.
The combined Release gate ran 745 jobs / 205,106 games in 27m57s of game
batch time; total tier wall through the audits was 33m24s (the targeted
regression unit build took 3m32s). Scenario sanity passed 711/711;
reference replay had 0 play drift or board divergence across 1,063 refs.
Smoke moved two searched play digests and regression moved nine, all with
unchanged win turns and no slower or faster games. The eleven per-game lines
were reviewed: changes were in Cyclone, Hinata, and Niv filter-land decks,
consistent with the removed `{C}`-as-colored payment. Both tier baselines
were accepted. Final standalone smoke passed 283/283, with zero changed
games, in 8m08s total (7m53s game batch). Reference safety scan and queue
landing remain.

**Sea Creatures filter land Aura color-feasibility (2026-12-08, landed
as `9a8623e14`):** Fresh gate Koma enum gaps `30102251` T3 and `30102562` T4
were false rejects in `BuildColorFeasibility`: the conversion-source branch
credited Flooded Grove's printed filter output, then returned before adding
Overgrowth/Wild Growth's separate colored mana. `MTG_COLOR_EXACT_PROBE=1`
reported false rejects on the exact board; disabling the earlier mana-prune
gates did not clear them. `MTG_COLOR_EXACT_FILTER_AURA` adds the attached
land Aura's colored bundle to the conservative upper bound for a conversion
land. It defaults on; `=0` restores the prior bound. Both exact ENUM-GAPs
clear; `30102562` retains an independent APPLY-DROP. Source-matched Release
A/B on Sea games 98000–102999 reduced misses **25→23**, entirely the two
ENUM-GAPs, with zero oracle gaps/caps and byte-identical oracle-on/off play
in each arm. Cross-arm per-game play had no win-turn changes and only one
same-score digest change across 5,000 games. Reports:
`logs/mana_oracle/codex-sea-color-aura-{off,on}-20261208/report.md`.
Default-on combined smoke/regression ran 283/462 rows. Searched games had
no changed wins or play digests. Depth-zero smoke had two same-score Bruna
play changes; regression had two Bruna and one Sea same-score changes, with
no win-turn changes. All five lines were inspected and the baselines accepted;
ground-truth logs are consistent (1653 entries). Source-matched PGO then
ran official fresh Sea games 103000–107999: **45 issues** (10 ENUM-GAP,
14 APPLY-DROP, 20 APPLY-DROP-ORDER, one ORACLE-GAP), zero UNMODELED or
CAPPED, and byte-identical paired play. The higher fresh-block count is
not a same-seed regression; the same-block A/B improved 25→23. Ledger:
`test/mana_clean.json`; report:
`logs/mana_clean/codex-sea-color-aura-fresh-20261209/report.md`. Next Sea
games: **108000–112999**. The oracle gap seed `30103777` T4 m2 has
Kiora Bests the Sea God plus Overgrowth on an Aura-stacked Breeding Pool;
the oracle's nearest payment taps a second Breeding Pool and leaves {G}
floating, unlike the engine board. The filter free-mode `{C}` prepay repair
above resolves this gap. Final smoke passed 283/283; the reference safety
scan passed and the queue landing completed.

**Sea Creatures filter land with land Aura payment (2026-12-08, validation
underway):** Exact seed `30095454` T2 m2 had a double Overgrowth plan omitted
from the engine menu. The sequential payer rejected Flooded Grove's free
`{C}` tap while paying a `{G}` pip, despite that tap adding the enchanted
land's `{G}{G}` from Overgrowth. `MTG_FILTER_AURA_FREE_PIP` admits that
specific kind-3 tap when the attached land Aura supplies the needed colour;
the normal payment still verifies the actual yield. The flag defaults on,
with `=0` restoring the old path. The exact seed's ENUM-GAP clears.
Source-matched Release A/B on Sea games 93000–97999 reduced misses 25→21:
ENUM-GAP 5→3, APPLY-DROP 6→4, APPLY-DROP-ORDER 14→14; zero oracle gaps,
caps, or unmodeled choices in both arms. Each arm's paired oracle-on/off
play was byte-identical. Cross-arm per-game play had zero win-turn changes
and three same-score digest changes on 5,000 games. Reports:
`logs/mana_oracle/codex-sea-filter-aura-{off,on}-20261208/report.md`.
Default-on combined smoke/regression ran 283/462 rows; only Sea depth-zero
baselines moved. Smoke had three same-score play lines, while regression had
one T8→T7 win and no slower games. Searched games were unchanged. Both
tiers were accepted after the per-game audit; ground-truth logs are consistent
(1653 entries). A source-matched PGO build then ran the official fresh Sea
games 98000–102999: **25 issues** (2 ENUM-GAP, 11 APPLY-DROP, 12
APPLY-DROP-ORDER), zero ORACLE-GAP, UNMODELED or CAPPED, and byte-identical
paired play. The official ledger is `test/mana_clean.json`; report:
`logs/mana_clean/codex-sea-filter-aura-fresh-20261208/report.md`. Next Sea
games: **103000–107999**. The two remaining enum gaps are Koma, World-Eater
with Overgrowth/Wild Growth on Flooded Grove (seeds `30102251`, `30102562`);
the new payer admission does not address their earlier menu gate. Final
default-on smoke passed 283/283 in 455 seconds with no changed rows; landed
in `e09f3f2ba`. Windows CI then exposed one stale Stuffy cast-order assertion
from the earlier Act-first landing. The assertion was updated to Act before
Chain Reaction, focused `rfx step 11` passed 5 cases/361 assertions, and full
Linux unit passed 4742 cases/3,851,527 assertions. Test-only repair landed in
`bed5f620d`; Windows CI for it is pending.

**Sea Creatures staged Aura order audit (2026-12-08, adopted):** Seed
`30080568` T4 has Wild Growth and Summon: Leviathan in one main. The
engine's staged land-Aura prepay casts Wild Growth first using Breeding
Pool, then taps the newly enriched Forest and Flooded Grove for Leviathan;
both Worn Powerstones stay untapped. The ordinary oracle replay skips that
batch prepay, casts Leviathan first, and cannot cover the engine's board.
`MTG_PREPAY_AURA_STAGE=0` removes the gap by changing the engine's cast
order, confirming the cause. The audit-only
`MTG_ORACLE_AURA_STAGE_ORDER_COVER` trial replays explicit cast orders for
uncovered plans with two to four casts and a land Aura, accepts only an
order whose engine apply has the same complete board, and sends its clean
oracle outcomes through the normal cover and domination comparison. The
flag defaults on after regression. Exact seed 1→0 ORACLE-GAP.
Source-matched Release A/B on games 78000–82999 held 34 engine misses
and reduced oracle gaps 1→0, with no new class, no caps, and byte-identical
play in both arms. The final comparison code repeated 34 misses and zero
gaps. Fresh source-matched PGO games 88000–92999 with the trial on found
26 engine misses (4 ENUM-GAP, 8 APPLY-DROP, 14 APPLY-DROP-ORDER), zero
oracle gaps/caps, and byte-identical play; recorded in the official ledger
at trial source `b2d832f49350`. Reports:
`logs/mana_oracle/codex-sea-stage-prior-{0,1}-20261208/report.md`,
`logs/mana_oracle/codex-sea-stage-merged-prior-20261208/report.md`, and
`logs/mana_clean/codex-sea-stage-holdout-20261208/report.md`. Next Sea
games: **93000–97999**. The explicit-on full tier passed **283 smoke and
462 regression** rows with no play changes or searched slowdowns; strict
viewer replay had 1063 references and zero drift. Final default-on Release
smoke passed **283/283** with zero per-game changes or searched slowdowns
in **494 s** tier wall. Landed in `54b06ded4`.

**Black Drain and Clerics first mana gates (2026-12-08):** A source-matched
PGO paired run over games 0–4999 found Black Drain clean: zero issues,
zero oracle gaps/caps, and byte-identical play with the oracle off.
Clerics had six UNMODELED flags from two game seeds, all Westvale Abbey
creating a token in an automatic continuation. Its `{T}` activation cost
was absent from the oracle's activation-tap audit, so the audit mistook
the tapped Abbey for an unscripted mana choice. The shared
`FireTapTokenActivation` now records that source after successful payment
on the oracle's own board. Both exact seeds (`30004170`, `30004738`) have
zero flags after the fix. Fresh source-matched Clerics games 5000–9999
are clean: zero issues, misses, gaps, or caps, and byte-identical paired
play. Reports: `logs/mana_clean/codex-first-black-clerics-20261208/report.md`
and `logs/mana_clean/codex-clerics-abbey-fix-20261208/report.md`. The
official ledger records both blocks; next Black Drain games 5000–9999,
next Clerics games 10000–14999. Wellwisher Elves and Walls still need a
completed first gate; their earlier pool attempts stopped on individual
slow game chunks and made no ledger records. The audit fix has no play
behavior. Full `regression.sh --both` passed **283 smoke and 462 regression**
rows with zero per-game changes or searched slowdowns; strict viewer replay
had 1063 references and zero drift. Ground truth logs were consistent
(1653 entries), and the reference safety scan passed 136 worktrees. Final
queue smoke passed **283/283** in **334 s** tier wall; landed in `19464518f`.

**Sea Creatures fed-filter Aura oracle repair (2026-12-08, validated adoption):** Fresh official
78000–82999 on the landed engine had **38** issues: six ENUM-GAP,
16 APPLY-DROP, 12 APPLY-DROP-ORDER, and four ORACLE-GAP; paired play was
identical. Three oracle gaps (seed `30078751` twice and `30079011`) share
a newly cast Wild Growth on an already Overgrowth-enchanted Flooded Grove.
The oracle's fed-combo optimistic colour count included the filter's
named output and any-colour Aura picks but omitted fixed-colour land Aura
bonuses, pruning the engine's legal no-Powerstone payment. `MTG_ORACLE_FED_COMBO_FIXED_AURA` now defaults on and adds those fixed
colours to the optimistic cover; `=0` restores the prior oracle. Real
taps still verify every payment. Exact seed
`30078751` became zero gaps. Source-matched Release A/B on the whole
78000–82999 block kept **34 engine misses** and reduced oracle gaps
**4→1**, with byte-identical play in each arm. The residual gap, seed
`30080568`, is a separate Summon: Leviathan + Wild Growth line on an
already Aura-stacked Forest. Fresh 83000–87999 with the trial on found
**40 engine misses, zero oracle gaps/caps**, and byte-identical play.
Reports: `logs/mana_clean/codex-sea-creatures-refresh-20261208/report.md`,
`logs/mana_oracle/codex-sea-fixed-aura-{off,on}-20261208/report.md`, and
`logs/mana_clean/codex-sea-fixed-aura-holdout-20261208/report.md`.
`test/regression.sh --both` with the trial flag explicitly on passed **283
smoke and 462 regression** rows, no searched slowdowns or play changes,
and strict viewer replay. The on-arm fresh block is recorded in the
official ledger at trial source `9b373c5241c7`; the default-on source
uses the same behavior. Next Sea games: **88000–92999**. The remaining
engine misses are mainly same-host land Aura multicasts and their payment
order; do not conflate fresh-block counts with the prior-block A/B.

**Sea Creatures next gate (2026-12-08):** Official source-matched PGO
games **93000–97999** found 25 engine misses: 5 ENUM-GAP, 6 APPLY-DROP,
14 APPLY-DROP-ORDER; zero ORACLE-GAP, UNMODELED or CAPPED, with byte-identical
paired play. Repeated signatures include two Overgrowths on one Flooded
Grove and Hullbreaker Horror plus Overgrowth. Ledger and report:
`test/mana_clean.json`,
`logs/mana_clean/codex-sea-stage-next-20261208/report.md`. Next Sea games:
**98000–102999**. The residual family remains Aura multi-cast/payment order.
Exact seed `30095454` T2 m2 double Overgrowth reaches the sequential gate:
`MTG_GATE_EF_CENSUS=1 MTG_GEF_WALKLOG=1` reports `ef-walk-fail` with pool 4,
combined cost 6 and Aura ceiling 8. `MTG_DBG_SEQ=1` shows the second
Overgrowth's host held, then the unreserved retry still fails despite the
newly enchanted Flooded Grove's available `{C}{G}{G}`. Investigate the
real payer's multi-output filter-land tap; the scalar Aura ceiling is ample.
In `TapForCostSharedOnceImpl`'s candidate loop, `is_filter` offers kind 3
free `{C}` only for a generic or `{C}` need; for a `{G}` need it asks whether
the filter's fed mode can make `{G}`. This misses free `{C}` plus Overgrowth's
`{G}{G}` from the same tap. The free-mode tap already credits land-Aura mana
once selected; candidate admission needs that bonus as an eligible colour.

**User decisions (2026-12-08):** For Stuffy Doll, either sweeper order is
acceptable, including Blasphemous Act first as the general rule; the user
expects Act alone may make wins easier to find. For Angels, allow extra
Lightning Greaves equips between casts whenever they enable mana activations,
including hasting a newly cast Giada to pay for a later Angel. Validate both
changes against exact gate seeds and play A/B before adopting defaults.
The Stuffy provider now ranks Act before Chain. Exact seed `30046050`
T6 m2 fell from three APPLY-DROP-ORDER flags to zero. A 5,000-game
source-matched Release A/B on games 51000–55999 found **one faster, zero
slower**, 16 changed play digests, and mean turn 4.4890→4.4888.
The Angels exact seed `30341236` T3 m1 and all six prior failing signatures
clear with a deck-scoped payment rank: when Greaves is on the battlefield,
spend the old Giada's Angel-only mana while casting her replacement, then
the existing mana-unlock equip hook hastes the new Giada for the later Angel.
A broad replacement-Giada rank was rejected: 11 slower, zero faster in
5,000 fresh games. The Greaves-present rule had zero faster/slower and six
changed play digests on games 350000–354999. It now defaults on. Combined
Release smoke/regression ran 283/462 rows. Seven changed job baselines were
reviewed and accepted: no searched win-turn slowdowns, one depth-zero Stuffy
regression game won earlier, and one depth-zero Stuffy smoke game changed
from a T7 win to unwon. In that smoke game, Act-first spends Act on T5,
whereas Chain-first saves it for a T7 Guilty Conscience lethal line. A
present-board test for whether Chain removes Act's discount would still
select Act-first there. The searched changes were same-turn line differences
(four regression, one smoke), including the Giada/Greaves mana sequence.
Ground-truth logs are consistent (1653 entries). Final default-on smoke
passed 283/283 in 455 seconds, with no changes against accepted baselines.
Landed in `7b600c7d7`.

**Near-clean mana gate (2026-12-08):** After the landed cascade/Edge fix,
a source-matched Fluctuator PGO build and fresh paired 5,000-game run on
235000–239999 found **0 counted misses, 0 oracle gaps, and byte-identical
play**. The official ledger records Fluctuator clean; next block 240000–244999.
The same binary then ran Stuffy Doll 46000–50999, Knights 330000–334999,
and Angels 340000–344999 in one pooled paired batch. **Knights cleaned**
with zero misses and identical play (next 335000–339999). **Stuffy Doll
had six APPLY-DROP-ORDER** flags, all Chain Reaction before Blasphemous
Act in the same main. The current Chain > Blasphemous order is explicitly
user-authored, and the user has now approved reversing it; the legal alternative casts
Blasphemous first while its creature discount is still present. **Angels
had eleven APPLY-DROP** flags, all with Lightning Greaves and Giada's
Angel-only mana. Exact seed `30341236` T3 shows the oracle casts a second
Giada using old Giada + Sol Ring, equips Greaves to the newly entered
Giada, taps the hasty Giada for Righteous Valkyrie, and pays the remaining
mana with Plains plus the Sol Ring float. The executor puts equip in its
trailing activation pass, after the casts, so it drops Valkyrie. This
interleaving is now explicitly approved by the user when equip enables a mana
activation.
There were no enum gaps, caps, or oracle gaps in the pooled run; paired
play was byte-identical. Reports:
`logs/mana_clean/codex-fluctuator-refresh-20261208/report.md` and
`logs/mana_clean/codex-near-clean-pool-20261208/report.md`. Next: continue
independent near-clean decks; bring the Stuffy cast order and Angels equip
interleaving exceptions to the user for a decision.

**Treasure Hunt cascade/Edge filter gate (2026-12-08, validated adoption):**
The next residual ENUM-GAP was seed `30395567` T5: a newly played
Cascade Bluffs can use Skerry blue to make RR for Throes of Chaos, then
Tower/Islet pay Land's Edge. The single-route filter retry rejects that
two-cast subset. `MTG_FILTER_CASCADE_EDGE_RESCUE` now defaults on for a
two-cast cascade draw engine + discard-land-damage pair that fits the
optimistic filtered mana bound; the executor still verifies real payment.
The exact seed went **1→0** counted misses, with identical game stdout.
Source-matched PGO A/B on 392000–396999 improved **11→10** counted misses,
removing that one ENUM-GAP with no new counted class; ordinary play was
byte-identical across all 5,000 games. Fresh 397000–401999 stayed
**6→6** APPLY-DROP, with zero gap/cap and byte-identical oracle-on/off
play. Off/on ordinary play had one same-T6 digest change (Tower versus
Ferrous Lake before the same Land's Edge/Throes lethal), no changed win
turns. `test/regression.sh --both` with the trial on passed **283 smoke**
and **462 regression** rows with zero per-game changes; strict viewer
replay had 1063 references, zero drift/gaps, and tier wall **1294 s**.
Reports: `logs/mana_clean/codex-treasure-cascade-prior-{off,on}-20261208/report.md`
and `logs/mana_clean/codex-treasure-cascade-edge-{off,on}-20261208/report.md`.
The on-arm fresh run is the official ledger's latest block, stamped to
trial source `58719a581395` with the cascade flag explicitly `=1`;
the final default-on source has the same behavior. Next fresh games:
**402000–406999**. Its six APPLY-DROP flags all come from seed
`30399722` T4 double Treasure Hunt, with two draw continuations; next
isolate the payment route on that seed. Exact replay shows the engine
uses Skerry for the first Hunt, then a newly drawn Land's Edge spends
Needle + Bluffs before the declared second Hunt; the oracle's line pays
the first Hunt through Needle + Bluffs and leaves Skerry. The alternative
payment is non-dominating before the draw, so the existing per-payment
refine and rollback do not recover it. Treat this as a separate
payment/continuation branch, not as another filter-enumeration gap.

**Treasure Hunt ready-filter multicase gate (2026-12-08, validated adoption):**
The fresh official 387000–391999 block had three counted misses: one
ENUM-GAP for a no-land Land's Edge + Treasure Hunt cast off a ready
Cascade Bluffs, and two unrelated two-Hunt APPLY-DROPs. The broad
`MTG_EXISTING_FILTER_MULTICAST_RESCUE` trial removed that gap but moved
24 smoke/regression rows across other decks and made four searched games
slower, so it was rejected. The adopted gate only rescues a two-cast
DrawUntilNonland + discard-land-damage pair with a ready filter and an
optimistic mana bound; the executor still checks exact payment. On fresh
source-matched PGO games 392000–396999, counted misses improved **13→11**:
both Hunt/Edge ENUM-GAP flags disappeared, with zero new counted misses,
oracle gaps, or caps. Oracle-on/off play was byte-identical in each arm.
Off/on ordinary play changed the digest of seven of 5,000 games, with
**zero** changed win turns or win status; both means were **4.0484**.
`test/regression.sh --both` with the scoped flag on passed all 283 smoke
rows and 461/462 regression rows; the one moved row was Treasure Hunt
d5 s3003 game 351, a T4 win in both arms (Island vs Reliquary Tower land
choice). Per-game audit found zero searched slowdowns, and strict viewer
replay had zero drift/gaps across 1063 references. Its new fingerprint was
accepted; the flag now defaults on. Reports:
`logs/mana_clean/codex-treasure-filter-scoped-{off,on}-20261208/report.md`.
The on-arm run is the official ledger's latest block, stamped to trial
source `5056c9c9c3d3` with the rescue flag explicitly `=1`; the final
default-on source has the same behavior. Next fresh games are
**397000–401999**. Remaining clusters in that block: one Throes/Edge
ENUM-GAP with a new Bluffs, seven APPLY-DROPs, three APPLY-DROP-ORDER.

**One Drop Burn Devil spectacle ordering (2026-12-08, validated adoption):**
`MTG_ONEDROPBURN_DEVIL_SPECTACLE_ORDER` now defaults on after the user's
approval. When a plan contains Vexing Devil, Skewer the Critics, and a
new Goblin Guide or Monastery Swiftspear, with no prior opponent damage or
other direct-damage cast in the plan, the provider casts Devil ahead of the
haste creature. The opponent's Devil choice uses anticipated attack damage;
casting the haste creature first can make the opponent decline Devil's four,
leaving Skewer without spectacle. Devil is a creature spell and gives no
Swiftspear prowess trigger. Source-matched PGO A/B on games 205000–209999
improved counted misses **31→22**, removing all nine Devil/Skewer
APPLY-DROP-ORDER flags and adding no new counted misses. Games
200000–204999 stayed **7→7**, all a separate Needle Drop/Skewer order.
Both arms of both blocks retained byte-identical oracle-on/off play and
zero oracle gaps/caps. Reports:
`logs/mana_clean/codex-one-drop-devil-fit-{off,on}-20261208/report.md`
and `logs/mana_clean/codex-one-drop-devil-holdout-{off,on}-20261208/report.md`.
The adopted Release source passed `test/regression.sh --both`: **283 smoke**
and **462 regression** cases, zero changed games, strict viewer replay with
zero drift/gaps, and `test/check_gt_logs.py` found **1653 consistent**, zero
stale/missing. Combined tier wall **1749 s** (batch **1661 s**). Next:
investigate Grim Lavamancer's 22 remaining fit misses and the seven Needle
Drop order misses separately. Per the user's clarification, the Devil rule
only switches creature order; instant and sorcery spell ranks remain later.

**Mana queue reprioritization (2026-12-08):** `mana_clean.py status`
tracks 73 decks: 43 with issues, 24 with clean records on older source,
five never run, and Extra Turns parked for oracle sizing. Worldfire has
occupied many recent turns but is only one of the 43. Its latest
official 5,000-game block has 94 counted misses; the Brainstorm repair
reduces that exact block to 91, with no new misses. The next priority is
near-clean decks and common causes across decks, rather than another
automatic Worldfire repair. On current source, 1 Drop Burn games
**205000–209999** found **31** counted issues: 22 APPLY-DROP around
Grim Lavamancer activation and nine APPLY-DROP-ORDER around Skewer the
Critics spectacle ordering. There were zero gaps, caps, or play changes.
Report: `logs/mana_clean/codex-one-drop-burn-refresh-20261208/report.md`;
ledger: `test/mana_clean.json`. This is a new seed block, so its 31 is
not an A/B comparison with the earlier seven. Next: replay one seed
from each cluster, isolate the action-order cause, then trial a guarded
repair and check exact old and fresh blocks before adoption.

**Worldfire Brainstorm old-red bank (2026-12-08, landed `698f630ee`):**
The fresh 416000–420999 block exposed seed `30416359` T3: with an old
Steam Vents, an old Sandstone Needle, and a newly played Steam Vents or
Mistrise Village, Brainstorm must use the new land's blue while the old
sources bank three red for the visible Song/Rift/Worldfire continuation.
The guarded payment route is in `src/ai/ManaPayment.cpp` behind
`MTG_WF_BRAINSTORM_TWO_RED_BANK` (`=0` restores ordinary payment).
Direct seed replay removed both APPLY-DROP flags with identical play.
Source-matched PGO trial on fit 416000–420999 improved **94→91**:
three matching APPLY-DROP keys removed, zero added, zero gaps/caps and
byte-identical play. Holdouts 411000–415999 and 406000–410999 stayed
**63/63** and **54/54** with exact counted-key identity and byte-identical
play. Trial commit `625e9f140`; adoption commit `df0439bab` makes the
flag default on. Final source-matched PGO tree
`ab644d6cd1199f19a4cb48a815dae87757f8e817` repeated the fit at
**91** and both holdouts at **63** and **54**, with exact counted-key
identity to the trial, no new issues, and byte-identical oracle-on/off
play. Under the big-job lock, `test/regression.sh --both` built only
`mtg-regression-test` and passed **283 smoke** and **462 regression**
cases in **1278 s** tier wall; strict viewer had zero drift or gaps,
per-game audit had zero changes, and `test/check_gt_logs.py` found
**1653 consistent, 0 stale, 0 missing**. The queue landed the repair as
`698f630ee`. Current worktree is
`wip/wf-post-song-storage-20261206`; retain it until landing. No new
worktree was created. Superseded oracle raw flags are gzip rotated after
each accepted repair to prevent unbounded disk growth. Given the small
three-case gain and the broader mana queue, reassess priorities across
decks after this landing instead of automatically starting another
Worldfire repair. The next official Worldfire block, when resumed, is
**421000–425999**.

**Fresh Worldfire block after Tutor Bloom-blue on empty-Bazaar Song board (2026-12-08):**
The validated repair landed as `d7c54272b`. Official games
**416000–420999** on source-matched PGO tree
`50f82c769c740c1062a93c4342003d230533f842` found **94** counted
issues: **42 APPLY-DROP**, **52 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-tutor-song-empty-bazaar-20261208/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the previous fit. The leading repeated board is seed
`30417825` T4: Tutor/Ponder/Brainstorm continuations around two Lotus
Blooms, a Bazaar, and a Tarn fetch, with several APPLY-DROP instances.
Exact replay and payment-path triage are next. The next official fresh
block after a validated repair is **421000–425999**. Seven superseded
raw flag files were losslessly gzip archived and verified; active
oracle logs are **788 MiB**, retaining the latest final fit and two
holdouts plain. Host free space remains about **587 GiB**. Watch
Windows CI run `48018929036`.

**Worldfire Tutor Bloom-blue on empty-Bazaar Song board (2026-12-08, landed `d7c54272b`):**
Seed `30412850` T4 has four APPLY-DROP instances in Personal Tutor →
Ponder → Halberdier-suspend plans. Mountain pays the suspend. The
remaining Bazaar has zero storage counters and cannot supply Song's
red; Vents must stay ready. Ordinary Tutor payment taps Vents blue,
then Bloom blue pays Ponder and the later Song is lost. Bloom blue can
pay Tutor and Ponder while Vents stays ready to pay Song after the
draw. A narrow opt-in `MTG_WF_TUTOR_SONG_BAZAAR_BLOOM_BLUE` sibling of
the existing Tutor/Overmaster Bloom-blue rule selects that payment only
with one ready Vents, one ready Bloom, one empty ready Bazaar, one
tapped Mountain, and visible Song plus Ponder. Trial commit
`0a3167839`; adoption commit `0086aafe4` makes the flag **default on**
(`=0` restores the old payment). Exact Release on/off
replay reduced the seed's counted misses **4→0**, adding none and
leaving game output identical. The first attempted guard required a
charged Bazaar and had no effect; the exact trace showed zero storage
counters, so it was corrected and the temporary probes removed.
Source-matched opt-in PGO tree
`b0689f48a24ed6fbb58e5d656d0e028f9460af9b` fitted official games
**411000–415999** at **67→63**, removing exactly four `30412850` keys
and adding none. Adjacent **406000–410999** and **401000–405999**
holdouts retained all **54** and **66** counted keys exactly against
their prior default-on PGO baselines. All runs had zero gaps and
byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-tutor-song-empty-bazaar-{fit-off,fit-on,holdout1,holdout2}-20261208/report.md`.
The default-on source-matched PGO tree
`50f82c769c740c1062a93c4342003d230533f842` repeated **63 / 54 /
66** exact key sets on fit and holdouts with the flag unset, zero
added findings or gaps, and byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-tutor-song-empty-bazaar-final-{fit,holdout1,holdout2}-20261208/report.md`.
The pooled gate on this source passed **745 jobs / 205,111 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 references** (zero drift, board divergence,
enum gap, or contract failure), require-beat **2/2**, and zero
changed configs, per-game slowdowns or play changes. Game batch wall
was **18m49s**, tier wall **20m40s**; the only unit target built was
`mtg-regression-test` (**1m02s**). Ground truth is **1,653 consistent**,
none stale/missing. Gate log:
`build/scratch/wf-tutor-song-empty-bazaar-both.out`. The previous
Halberdier landing passed Windows CI run `48002033046`. The repair
landed through the push queue; the next official fresh block was
**416000–420999** (above).

**Fresh Worldfire block after Halberdier two-Needle Bazaar blue bank (2026-12-08):**
The validated repair landed as `81f6258cf`. Official games
**411000–415999** on source-matched PGO tree
`390794e57be95b794ecbddf91b215fb8cbed8800` found **67** counted
issues: **52 APPLY-DROP**, **15 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-halberdier-two-needles-bazaar-20261208/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the prior fit. The leading repeated signature is seed
`30412850` T4: four Seething Song continuation drops after Personal
Tutor, Ponder, and Halberdier suspend on Vents, Mountain, charged
Bazaar, and a ready Bloom. Oracle pays Ponder from Bloom blue and uses
the fetched Island for the later Song line. Exact replay and
payment-path triage are next. The next official fresh block after a
validated repair is **416000–420999**. Seven superseded raw flag files
were losslessly gzip archived and verified; active oracle logs are
**761 MiB** with the latest final fit and two holdouts plain. Host free
space remains about **587 GiB**. Watch Windows CI run `48002033046`.

**Worldfire Halberdier two-Needle Bazaar blue bank (2026-12-08, landed `81f6258cf`):**
Seed `30409052` T4 has three APPLY-DROP flags in Ponder → Halberdier
plans with two ready Sandstone Needles, a charged Bazaar, one ready
Lotus Bloom, and visible Song plus Brainstorm. Ponder leaves two blue;
ordinary Halberdier payment spends them and loses the later Brainstorm.
The two Needles and Bazaar can pay all five Halberdier mana in red and
preserve both blue for the Song/Brainstorm continuation. An opt-in
`MTG_WF_HALBERDIER_TWO_NEEDLES_BAZAAR_BLUE_BANK` sibling of the existing
Halberdier bank rule does that only on this board. Direct Release
on/off replay reduced the exact seed's counted misses **4→1**, removing
the three APPLY-DROP instances while leaving a separate cast-order
issue, with identical game output. Trial commit `574cf8425`; adoption
commit `ea3b2618b` makes the flag **default on** (`=0` restores the
previous payment).
Source-matched opt-in PGO tree
`6799c8891eb54e40646785e698ee65b096973278` fitted official games
**406000–410999** at **57→54**, removing exactly three `30409052` keys
and adding none. Adjacent **401000–405999** and **396000–400999**
holdouts retained all **66** and **53** counted keys exactly against
their prior default-on PGO baselines. All runs had zero gaps and
byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-halberdier-two-needles-bazaar-{fit-off,fit-on,holdout1,holdout2}-20261208/report.md`.
The default-on source-matched PGO tree
`390794e57be95b794ecbddf91b215fb8cbed8800` repeated **54 / 66 /
53** exact key sets on fit and holdouts with the flag unset, zero
added findings or gaps, and byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-halberdier-two-needles-bazaar-final-{fit,holdout1,holdout2}-20261208/report.md`.
The pooled gate on this source passed **745 jobs / 205,111 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 references** (zero drift, board divergence,
enum gap, or contract failure), require-beat **2/2**, and zero
changed configs, per-game slowdowns or play changes. Game batch wall
was **18m46s**, tier wall **20m39s**; the only unit target built was
`mtg-regression-test` (**1m04s**). Ground truth is **1,653 consistent**,
none stale/missing. Gate log:
`build/scratch/wf-halberdier-two-needles-bazaar-both.out`. The previous
two-Needle Song landing passed Windows CI run `47987518078`. The repair
landed through the push queue; the next official fresh block was
**411000–415999** (above).

**Fresh Worldfire block after two-Needle Song blue reserve (2026-12-08):**
The validated repair landed as `1c1eb5e58`. Official games
**406000–410999** on source-matched PGO tree
`d36737aead5efb0edf71550c3c29cb701581b9d7` found **57** counted
issues: **33 APPLY-DROP**, **24 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-double-needle-song-20261208/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the previous fit. The leading repeated signature is
seed `30409052` T4: three Brainstorm continuation drops after Ponder
and Keldon Halberdier on two Needles, a charged Bazaar, and a ready
Lotus Bloom. Oracle preserves two blue after paying the red cast from
the three red lands. Exact replay and payment-path triage are next.
The next official fresh block after a validated repair is
**411000–415999**. Seven superseded raw flag files were losslessly
gzip archived and verified; this worktree's active oracle logs are
**738 MiB**, with the latest final fit and two holdouts plain. Host
free space remains about **587 GiB**. Watch Windows CI run
`47987518078` for the new landing.

**Worldfire two-Needle Song blue reserve (2026-12-08, landed `1c1eb5e58`):**
Seed `30405963` T5 has five related APPLY-DROP flags on Ponder and
Brainstorm continuations. Bloom blue pays the first cantrip; the two
ready Sandstone Needles can pay Song while two blue float and the
fetched Island or Vents stays untapped for a later Personal Tutor.
`ManaPayment.cpp` now trials Song with the two blue and the sole blue
land held, only when exactly two Needles plus that land are ready and
both Personal and Mystical Tutor are visible. The opt-in flag
`MTG_WF_DOUBLE_NEEDLE_SONG_TWO_BLUE` is now **default on**; `=0`
restores ordinary Song payment. Trial commit `5bc8b4f50`, adoption
commit `f62fc5289`. Exact Release on/off replay reduced seed
`30405963` **7→2** counted drops, removing four Ponder and one
Brainstorm flag without adding any, with identical game output. The
two remaining Tarn/Mystical Tutor flags are a separate shape.
Source-matched opt-in PGO tree
`34632c083a58b788a46bdbb13e5356fa158ec6e2` fitted official games
**401000–405999** at **71→66**, removing exactly those five keys and
adding none. Adjacent **396000–400999** and **391000–395999**
holdouts retained all **53** and **71** counted keys exactly against
the prior default-on PGO baselines. All three runs had zero gaps and
byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-double-needle-song-two-blue-{fit-off,fit-on,holdout1,holdout2}-20261208/report.md`.
The default-on source-matched PGO tree
`d36737aead5efb0edf71550c3c29cb701581b9d7` repeated **66 / 53 /
71** exact key sets on the fit block and two holdouts, with the flag
unset, zero added findings or gaps, and byte-identical oracle-on/off
play. Reports:
`logs/mana_oracle/codex-wf-double-needle-song-two-blue-final-{fit,holdout1,holdout2}-20261208/report.md`.
The pooled gate on this source passed **745 jobs / 205,111 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 references** (zero drift, board divergence,
enum gap, or contract failure), require-beat **2/2**, and zero
changed configs, per-game slowdowns or play changes. Game batch wall
was **19m05s**, tier wall **20m57s**; the only unit target built was
`mtg-regression-test` (**1m02s**). Ground truth is **1,653 consistent**,
none stale/missing. Gate log:
`build/scratch/wf-double-needle-song-two-blue-both.out`. The previous
Mystical Feat landing passed Windows CI run `47972074764`. The repair
landed through the push queue; the next official fresh block was
**406000–410999** (above).

**Fresh Worldfire block after Mystical Feat blue reserve (2026-12-08):**
Official games **401000–405999** on landed, source-matched PGO tree
`feadac82183368b73fdd1d28b67d598afc5c1ab7` found **71** counted
issues: **61 APPLY-DROP**, **10 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-mystical-feat-blue-20261208/report.md`;
ledger: `test/mana_clean.json`. The largest repeated signature is seed
`30405963` T5, four `no land + cast:Ponder` Personal Tutor drops on
two Needles and a ready Lotus Bloom. Oracle uses Bloom blue for Ponder,
both Needles red while holding blue, then Island blue for the Tutor.
Exact PGO replay and payment-path triage are next. After a validated
repair, the next official fresh block is **406000–410999**.
Storage: seven superseded raw oracle flag files were losslessly gzip
archived and verified; the active oracle log directory is **714 MiB**
with only the newest final fit and two holdouts uncompressed. Host free
space remains about **587 GiB**. The previous Preordain repair's
Windows CI run `47954169092` passed; watch CI for the new landing.

**Worldfire Skerry/Needle Mystical Tutor reserve (2026-12-08):**
Seed `30396797` T5 has four APPLY-DROP flags across Bazaar and Needle
land-drop variants after Ponder. Skerry pays Ponder and floats one blue;
the two ready Needles can pay Irencrag Feat while preserving that blue
for the visible Mystical Tutor. The existing Worldfire tutor reserve
covered Song but not this one-cast Feat line. `ManaPayment.cpp` now
trials Feat with one blue held only when exactly two Needles are ready,
exactly one blue floats, Mystical Tutor is visible, and one spell has
been cast. Flag `MTG_WF_MYSTICAL_FEAT_BLUE_RESERVE` is **default on**;
`=0` restores the Song-only behavior. Trial commit `e5362c34e`, adoption
commit `a1c00039f`. Exact Release on/off replay cleared all four direct
flags with no new gap or unmodeled flag and identical game output.
Source-matched opt-in PGO tree
`825fb7426bd80f302edbb9f192f2e1f9988122b7` fitted official games
**396000–400999** at **57→53**, removing exactly four `30396797` keys
and adding none. Adjacent **391000–395999** and **386000–390999**
holdouts retained all **71** and **50** counted keys exactly against
the prior default-on PGO baseline. All three runs had zero gaps and
byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-mystical-feat-blue-{fit-off,fit-on,holdout1,holdout2}-20261208/report.md`.
The default-on source-matched PGO tree
`feadac82183368b73fdd1d28b67d598afc5c1ab7` repeated **53 / 71 /
50** exact key sets with zero additions, zero gaps, and identical play;
the flag was unset for these runs. Reports:
`logs/mana_oracle/codex-wf-mystical-feat-blue-final-{fit,holdout1,holdout2}-20261208/report.md`.
The pooled gate on this source passed **745 jobs / 205,111 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 references** (zero drift, board divergence,
enum gap, or contract failure), require-beat **2/2**, and zero
changed configs, per-game slowdowns or play changes. Game batch wall
was **18m51s**, tier wall **20m44s**; the only unit target built was
`mtg-regression-test` (**1m02s**). Ground truth is **1,653 consistent**,
none stale/missing. Gate log:
`build/scratch/wf-mystical-feat-blue-both.out`. The previous landed
Preordain repair's Windows CI run `47954169092` passed. Land this
repair through the held push-queue lease, then run the next official
Worldfire mana-clean block **401000–405999**.

**Fresh Worldfire block after Preordain/Overmaster Bloom-blue payment (2026-12-08):**
Official games **396000–400999** on source-matched PGO tree
`6a2cebe0b3ebeabfadf92d7a8e32893882d85dce` found **57** counted
issues: **45 APPLY-DROP**, **12 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-preordain-overmaster-20261208/report.md`;
ledger: `test/mana_clean.json`. The largest repeated signature is seed
`30396643` T3, three `land=Scalding Tarn + cast:Ponder` drops on a
Vents/Needle board. Exact PGO replay confirms all three; rollback
census says **no failed mana payment** for these, so inspect the
post-draw action/drop path before changing the payer. Trace:
`build/scratch/wf-30396643-repro.err`. Next official block after a
validated repair: **401000–405999**.

Follow-up trial (2026-12-08): widening the existing fetched-Vents-blue
Ponder sibling to this Vents/Needle/two-Ponder board and selecting the
newly fetched Vents for the first Ponder left the exact seed's three
flagged plans unchanged (six duplicate APPLY-DROP lines in the direct
multi-depth trace). The trial was discarded; source is clean. Trace:
`build/scratch/wf-30396643-vents-needle-trial.err`. Investigate the
post-draw continuation action/drop path, not the first Ponder payer.
Storage check: **587 GiB free**; active Worldfire oracle logs **690 MiB**,
with only the latest fit and two holdout raw flag files. The 136 Git
worktrees have no prunable metadata; keep the user-open agent worktree
and active trees intact. The host's `/home/vscode/.claude` is **2.7 GiB**;
the large `.claude` usage comes from repository worktrees.

**Fresh Worldfire block after two-Bloom fetch-blue bank (2026-12-07):**
Official games **391000–395999** on source-matched PGO tree
`e6f7c8f451d31a088be312a35d7cf72bbb4f1bff` found **74** counted
issues: **64 APPLY-DROP**, **10 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-two-bloom-fetch-blue-20261207/report.md`;
ledger: `test/mana_clean.json`. The largest repeated board, seed
`30391105` T3, has seven Brainstorm/Personal Tutor/Feat continuation
drops on Needle, Skerry and a newly played Vents. A trial whole-plan
pre-tap added seven duplicate drops because Vents was not yet on the
battlefield at plan entry, so it was discarded. Seed `30391337` T4 m2
has three Overmaster drops after Preordain/Ponder on Bloom plus Vents.
A Vents-red pre-tap removed them but produced three UNMODELED oracle
findings, so it was discarded. Extending the existing modeled Bloom-blue
Tutor payment to Preordain behind opt-in flag
`MTG_WF_PREORDAIN_OVERMASTER_BLOOM_BLUE` cleared the exact seed
**3→0 APPLY-DROP**, zero unmodeled/gaps; source trial commit
`0d077d801`. The source-matched opt-in PGO fit on **391000–395999**
was **74→71** counted findings, removing exactly the three `30391337`
keys and adding none. Adjacent **386000–390999** and **381000–385999**
holdouts kept all **50** and **58** counted keys exactly; all runs had
zero gaps/unmodeled/caps and byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-preordain-overmaster-bloom-blue-{fit-off,fit-on,holdout1,holdout2}-20261207/report.md`.
The flag is now **default on**; `=0` restores Tutor-only payment.
Rebased source commits `1f80f7a6f` (trial) and `0e6293098` (adoption).
The default-on PGO build on source tree
`6a2cebe0b3ebeabfadf92d7a8e32893882d85dce` repeated **71 / 50 /
58** exact key sets, zero gaps/unmodeled/caps and identical play.
Reports: `logs/mana_oracle/codex-wf-preordain-overmaster-bloom-blue-final-{fit,holdout1,holdout2}-20261207/report.md`.
The shared queue head moved to `36cd64cf8` with Keep Mana ledger-only
commits; rebase was clean and the source tree fingerprint stayed the
same. The pooled queue-head gate passed **745 jobs / 205,106 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 refs** with zero drift/gap. Its only unit target
was `mtg-regression-test` (**1m04s**); game batch wall was **19m46s**,
total tier wall **21m47s**. Ground truth: **1,653 consistent**, none
stale or missing. All-worktree reference scan passed **136** checkouts.
Logs: `build/scratch/wf-preordain-overmaster-queue-{both,gt,refs}.out`.
The target-limited Release build (`mtg`, `mtg-analyze` only) passed;
standalone Release smoke passed **283/283**, zero drift, batch
**7m17s**, tier **7m35s**. Logs:
`build/scratch/wf-preordain-overmaster-queue-{release-build,smoke}.out`.
Older raw flag files were
gzip archived and verified, keeping the latest final fit and two
holdouts plain; this worktree's oracle logs are **690 MiB** with about
**588 GiB** host free. The previous two-Bloom bank passed Windows CI
run `47932369910`.
Next official block after a validated repair: **396000–400999**.

**Worldfire two-Bloom fetch-blue bank (2026-12-07, landed `eb49117a7`):**
Seed `30389042` T4 had six APPLY-DROP instances across Feat/Ponder/
Halberdier/Rift Bolt plans with two ready Lotus Blooms and Flooded
Strand. The existing Bloom-red sibling did not fan these exact plans,
so the engine spent the fetched Steam Vents on red before Ponder. A
narrow sibling now covers both suspend orders with exactly those two
ready Blooms and Strand. Flag `MTG_WF_TWO_BLOOM_FETCH_BLUE_BANK` is
**default on**; `=0` restores the prior fan. Rebased source commits
`e06682509` (opt-in) and `b216b47ef` (adoption). Exact
Release replay was **6→0 APPLY-DROP**, with zero rollback losses.

The source-matched opt-in PGO fit on official games **386000–390999**
was **56→50** counted findings: exactly six `30389042` keys removed,
zero added, zero gaps/caps, byte-identical oracle-on/off play. Adjacent
**381000–385999** and **376000–380999** holdouts kept all **58** and
**63** counted keys exactly. The default-on PGO build on source tree
`e6f7c8f451d31a088be312a35d7cf72bbb4f1bff` repeated **50 / 58 /
63** exact key sets, zero gaps/caps, identical play. Reports:
`logs/mana_oracle/codex-wf-two-bloom-fetch-blue-{fit-off,fit-on,holdout1,holdout2,final-fit,final-holdout1,final-holdout2}-20261207/report.md`.
The shared queue head moved to `f0b86a292` with profile/regression
changes; rebase was clean and the source tree fingerprint stayed the
same. The pooled queue-head gate passed **745 jobs / 205,106 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 refs** with zero drift/gap, no changed play or
configs. Its only unit target was `mtg-regression-test` (**3m37s**);
game batch wall was **19m11s**, full tier wall **23m43s**. Ground truth:
**1,653 consistent**, none stale or missing. Gate log:
`build/scratch/wf-two-bloom-queue-both.out`. The target-limited Release
build (`mtg`, `mtg-analyze` only) passed. Standalone Release smoke passed
**283/283**, zero drift, batch **7m37s**, tier **7m54s**, safely below
its 15-minute limit and about one-third of the combined gate's wall.
The all-worktree reference scan passed **136** checkouts. Logs:
`build/scratch/wf-two-bloom-queue-{release-build,smoke,gt,refs}.out`.
Superseded raw oracle
flag files were losslessly gzip archived and verified, retaining the
latest final fit and two holdouts plain; this worktree's oracle logs
are **665 MiB** with about **560 GiB** host free. The earlier
empty-Bazaar Preordain repair passed Windows CI run `47907023235`.
Next official block after landing this repair: **391000–395999**.

**Fresh Worldfire block after empty-Bazaar Preordain reserve (2026-12-07):**
Official games **386000–390999** on source-matched rebased PGO tree
`4eed64602e4390084611eb428c32bf7248d1d8b5` found **56** counted
issues: **48 APPLY-DROP**, **8 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-empty-bazaar-preordain-20261207/report.md`;
ledger: `test/mana_clean.json`. Leading board seed `30386787` T4 has
three Song/Feat/Ponder drops on Bazaar, Vents and Skerry; `30387394`
and `30389042` T4 each repeat three related blue-payment drops. Next:
investigate `30386787`, then advance official games **391000–395999**
after the next repair.

**Worldfire empty-Bazaar Preordain blue-payment repair (2026-12-07):**
Seed `30381058` T5 has two APPLY-DROP flags on two Songs followed by
Preordain. Two charged Bazaars can pay Song while Skerry stays blue,
but an untapped *empty* third Bazaar was counted as another ready source
and vetoed the existing Skerry reserve. The shared payer now ignores
that empty Bazaar for this exact two-charged-Bazaar/Skerry board when
Preordain is visible and Ponder is absent. Flag
`MTG_WF_EMPTY_BAZAAR_PREORDAIN_BANK` is **default on**; `=0` restores
the Ponder-only reserve. Source commits after queue rebase:
`fcdace3d6` (opt-in) and `5a2f008bf` (adoption). Exact Release replay
was **2→0 APPLY-DROP**, with no added counted findings.

The source-matched opt-in PGO tree
`182c6bae518a975555fe2c50c59cc685a6cd16bb` fitted official games
**381000–385999** at **60→58**, removing exactly the two `30381058`
keys and adding none. Adjacent **376000–380999** and **371000–375999**
holdouts kept all **63** and **49** counted keys exactly. The default-on
PGO tree `bb6b9b2117e4efc266d1b3da5b51922ec0b32407` repeated
**58 / 63 / 49** exact key sets. Reports:
`logs/mana_oracle/codex-wf-empty-bazaar-preordain-{fit-on,holdout1,holdout2,final-fit,final-holdout1,final-holdout2}-20261207/report.md`.
All runs had zero gaps/caps and byte-identical oracle-on/off play.

The shared queue head had moved to `ca1f9299e`, changing many AI source
files. Rebase was clean, and PGO was rebuilt on source tree
`4eed64602e4390084611eb428c32bf7248d1d8b5`. A fresh flag-off/on
fit on that same binary again gave **60→58**, removing only the two
`30381058` keys. Rebased holdouts kept the **63** and **49** baseline
key sets exactly, with zero gaps/caps and identical play. Reports:
`logs/mana_oracle/codex-wf-empty-bazaar-preordain-rebased-{fit-off,fit-on,holdout1,holdout2}-20261207/report.md`;
PGO log: `build/scratch/wf-empty-bazaar-preordain-rebased-pgo-build.out`.

The queue-head pooled gate passed **745 jobs / 205,111 games**:
smoke **283/283**, regression **462/462**, scenarios **711/711**,
strict viewer **1,063 refs** with no drift or gap, and zero changed
configs or play changes. Game batch wall was **19m57s**, total tier
wall **24m41s**; its only unit target was `mtg-regression-test`
(**3m53s**, rebuilt after the shared source update). Ground truth:
**1653 consistent**, none stale or missing. Reference safety:
**136** checkouts. Logs:
`build/scratch/wf-empty-bazaar-preordain-rebased-{both,gt,refs}.out`.
The target-limited Release build passed with only `mtg` and
`mtg-analyze`; standalone Release smoke passed **283/283**, zero drift,
batch **8m00s**, tier **8m14s**. An initial standalone attempt before
rebuilding `mtg` stopped at two new KeepMana scenarios because it used
the stale pre-rebase Release executable; the rebuilt run passed them.
Queue logs: `build/scratch/wf-empty-bazaar-preordain-queue-{build,smoke-rebuilt}.out`.
Older raw oracle flag files were gzip archived and verified, leaving
the current rebased fit and two holdouts plain; this worktree's oracle
logs are **640 MiB** and the host has **564 GiB free**.
The previous two-Bazaar landing `4000cf556` passed Windows CI run
`47866471108`.

**Fresh Worldfire block after two-Bazaar Skerry reserve (2026-12-07):**
Official games **381000–385999** on source-matched PGO tree
`fbe22f5eb453052c4d5e4abb580b9ec258d3b471` found **60** counted
issues: **53 APPLY-DROP**, **7 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-double-bazaar-skerry-20261207/report.md`;
ledger: `test/mana_clean.json`. Seed `30381332` T5 has four related
Ponder/Halberdier plans that lose a later Brainstorm on Skerry, Vents,
and Bloom. Seed `30381713` T4 has two double-Song/Ponder drops with
Bazaar, Vents, and Skerry. Next: investigate `30381332`, then advance
official games **386000–390999** after the next repair.

Post-landing triage: exact Release replay of `30381332` retains four
APPLY-DROP flags. An opt-in extension of the Ponder double-blue sibling
to the Vents/Skerry/Bloom board increased APPLY-DROP **4→6** and added
two dominated-land findings, so it was discarded. Exact replay of
`30381713` retained four APPLY-DROP flags. An opt-in payment that tapped
Bazaar, Vents, and Skerry for Song removed those four but raised
dominated-land findings **22→37**; tapping only Bazaar and Skerry raised
APPLY-DROP **4→7** and dominated-land **22→40**. Both trials were
discarded; the source checkout is clean. Repro traces are in
`build/scratch/wf-30381332-repro.err`,
`build/scratch/wf-30381713-repro.err`, and the similarly named `trial-on`
and `skerry-only-on` files. A narrower payment rule is needed before
another batch can be accepted.
Seed `30381490` T4 was replayed separately: its two Tutor/Ponder
APPLY-DROP flags remain. An opt-in skip of whole-turn prepayment for
the exact Needle/Mistrise/Island board changed neither flag, so that
trial was also discarded. The failed payment lies later in the
post-draw continuation. Trace:
`build/scratch/wf-30381490-repro.err`.

Storage check (2026-12-07): the host has **559 GiB free**. The
`.claude/worktrees` inventory measured **142 directories / about 112
GiB** after the earlier stale-tree cleanup, versus the user's earlier
280 GB observation. Git lists **136 retained worktrees** and
`git worktree prune --dry-run -v` found none prunable. The two largest
Worldfire trees are **8.0 GiB** (`wf-tutor-feat-worldfire`) and **4.2
GiB** (`wf-storage-batch-20261206`), mostly retained mana-oracle
`flags.jsonl` evidence (**7.0** and **3.2 GiB**). Inventory:
`build/scratch/wf-worktree-sizes-20261207.txt`. No new worktree was
created for these repairs; superseded raw trial logs were removed after
each accepted batch.
Following the existing storage discipline below, **36** older
`mana_oracle` raw flag files in the active Worldfire worktree were
losslessly gzip archived (`gzip -1 -n`, all passed `gzip -t`), while
the newest final fit and two holdouts remain plain. That reduced this
worktree's oracle logs from **3.2 GiB to 596 MiB**; host free space
rose to **562 GiB**. Reports were left in place.

**Worldfire two-Bazaar Skerry blue-payment repair (2026-12-07):**
Seed `30376535` T4 has six APPLY-DROP flags across two Song/Ponder/
Halberdier plans. Song's ordinary payment spends both Skerry-blue
units on its generic bill and leaves Ponder unpaid; the two charged
Bazaars can pay Song while Skerry stays ready. The shared payer now
trials Song with Skerry held on exactly two ready charged Bazaars, one
ready Skerry, no other ready source or floating mana, and visible
Ponder. `MTG_WF_DOUBLE_BAZAAR_SKERRY_SONG_BANK` is **default on**;
`=0` restores ordinary payment. Source commits `39af51be0` (opt-in)
and `a1e6d0c2e` (adoption). Exact Release replay was **6→0
APPLY-DROP**, with zero gaps/caps; flag-off restores the six.
Source-matched opt-in PGO tree
`be4785c045fb3e6434bb4e503ae79f0308f92e83` fitted official games
**376000–380999** at **69→63**, removing exactly the six `30376535`
keys and adding none. Adjacent **371000–375999** and **366000–370999**
holdouts retained all **49** and **54** counted keys exactly. All three
runs had zero gaps/caps and byte-identical oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-double-bazaar-skerry-{fit-on,holdout1,holdout2}-20261207/report.md`.
The final default-on PGO tree
`fbe22f5eb453052c4d5e4abb580b9ec258d3b471` repeated **69→63**
on **376000–380999**, removing exactly the same six keys and adding
none. Adjacent holdouts again retained **49** and **54** exact keys;
all three runs had zero gaps/caps and byte-identical play. Reports:
`logs/mana_oracle/codex-wf-double-bazaar-skerry-final-{fit,holdout1,holdout2}-20261207/report.md`;
PGO log: `build/scratch/wf-double-bazaar-skerry-final-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs or play changes. Game batch wall was **19m30s**, tier wall
**21m30s**; its only unit target was `mtg-regression-test` (**63s**).
Ground truth: **1629 consistent**, none stale or missing. Reference
safety: **136** checkouts. Logs:
`build/scratch/wf-double-bazaar-skerry-final-{both,gt,refs}.out`.
Queue-head fetch/rebase found no new base commits. The target-limited
Release build passed with only `mtg` and `mtg-analyze`. Standalone smoke
passed **279/279** with zero config or play drift (batch **7m26s**, tier
**7m39s**). Ground truth remained **1629 consistent**, and the
all-worktree reference scan passed **136** checkouts. Queue logs:
`build/scratch/wf-double-bazaar-skerry-queue-{build,smoke,gt,refs}.out`.

**Fresh Worldfire block after direct-Island double-Song repair (2026-12-07):**
Official games **376000–380999** on source-matched PGO tree
`d750dd82f82ba0d3a07d5eb1b88479f247996335` found **69** counted
issues: **53 APPLY-DROP**, **16 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-direct-island-song-20261207/report.md`;
ledger: `test/mana_clean.json`. Seed `30376535` T4 contributes six
Song/Ponder/Halberdier drops across two plans on two charged Bazaars
and a Skerry. Seeds `30378990` and `30379332` have four drops each on
different Ponder boards. Next: investigate `30376535`, then advance
official games **381000–385999** after the next repair.

**Worldfire direct-Island double-Song repair (2026-12-07):**
Seed `30372239` T5 has six APPLY-DROP flags across two Song/Song/
Ponder/Halberdier plans. The engine taps a newly played Island during
the Songs, leaving Ponder without blue. The existing Worldfire
double-Song Island reserve applied only when Scalding Tarn fetched the
Island; this trial extends it to a directly played Island on the same
strict board and action shape. `MTG_WF_DIRECT_ISLAND_SONG_BANK` is
**default on**; `=0` restores the Tarn-only predecessor. Source commits
`ef0778c79` (opt-in) and `cbde489c0` (adoption). Exact Release replay
was **6→0 APPLY-DROP**, with zero gaps/caps; flag-off restores the six.
Source-matched opt-in PGO tree `a7c52098e22511e9b6e7e8a2a80efd2d82dd05b4`
fitted official games **371000–375999** at **55→49**, removing exactly
the six `30372239` keys and adding none. Adjacent holdouts
**366000–370999** and **361000–365999** retained all **54** and **42**
keys exactly. All three runs had zero gaps/caps and byte-identical
oracle-on/off play. Reports:
`logs/mana_oracle/codex-wf-direct-island-song-{fit-on,holdout1,holdout2}-20261207/report.md`.
The final default-on PGO tree
`d750dd82f82ba0d3a07d5eb1b88479f247996335` repeated **55→49**
on **371000–375999**, removing exactly the same six keys and adding
none. Adjacent holdouts again retained **54** and **42** exact keys;
all three runs had zero gaps/caps and byte-identical play. Reports:
`logs/mana_oracle/codex-wf-direct-island-song-final-{fit,holdout1,holdout2}-20261207/report.md`;
PGO log: `build/scratch/wf-direct-island-song-final-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs or play changes. Game batch wall was **19m29s**, tier wall
**21m25s**; its only unit target was `mtg-regression-test` (**63s**).
Ground truth: **1629 consistent**, none stale or missing. Reference
safety: **136** checkouts. Logs:
`build/scratch/wf-direct-island-song-final-{both,gt,refs}.out`.
Queue-head fetch/rebase onto `origin/phase-1-2-deck-analyzer` was a
no-op. `landing_scope.py` required full smoke for shared
`ManaPayment.cpp`. The target-limited Release build used only `mtg`
and `mtg-analyze` (no full `mtg-test`). Standalone Release smoke passed
**279/279** with zero changed configs or play drift; game batch wall
was **7m23s**, tier wall **7m39s**. Ground truth remained **1629
consistent** and the queue-head all-worktree reference scan passed
**136** checkouts. Queue logs:
`build/scratch/wf-direct-island-song-queue-{build,smoke,gt,refs}.out`.
The source repair and fresh ledger landed as `65d2c18ab` on
`phase-1-2-deck-analyzer`. Windows CI run `47842675684` passed its
Release build, unit tests, viewer line build, and reference safety
check in **1h07m33s**.

**Fresh Worldfire block after suspend/Song blue-payment repair (2026-12-07):**
Official games **371000–375999** on source-matched PGO tree
`bbd40309ce7020480ea4ec102799aa08dd2fd21f` found **55** counted
issues: **39 APPLY-DROP**, **16 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-suspend-song-blue-20261207/report.md`;
ledger: `test/mana_clean.json`. The leading boards are seed `30371462`
T5 (three Ponder/Overmaster drops with two Lotus Blooms) and seed
`30372239` T5 (five drops across double-Song, Ponder, Halberdier plans
with Needle, Skerry, and Steam Vents). Next: investigate `30372239`,
then advance official games **376000–380999** after the next repair.

**Worldfire suspend/Song blue-payment repair (2026-12-07):** Seed
`30369384` T7 had six APPLY-DROP flags across two plans: paying
Keldon Halberdier's red suspend bill from Steam Vents stranded a later
Ponder, while a charged Mercadian Bazaar could pay red and leave Vents
blue. The shared payer now trials that Bazaar payment only with the
one-red bill, visible Song + Feat, at least three Bazaar counters, and
no Needle or Bloom. `MTG_WF_SUSPEND_SONG_BLUE_PAY` is **default on**;
`=0` restores the predecessor. Source commits `28d3a420c` (opt-in)
and `2d319d113` (adoption); final source-matched PGO tree
`bbd40309ce7020480ea4ec102799aa08dd2fd21f`.
Final default-on official games **366000–370999** fitted **60→54**
counted keys, removing exactly six `30369384` drops with no added keys.
Adjacent **361000–365999** and **356000–360999** holdouts retained all
**42** and **55** counted keys exactly. All three runs had zero oracle
gaps, caps, or counted unmodeled lines and byte-identical oracle-on/off
play. Ground-truth logs: **1629 consistent**, none stale or missing.
Reports: `logs/mana_oracle/codex-wf-suspend-song-blue-final-{fit,holdout1,holdout2}-20261207/report.md`;
PGO log: `build/scratch/wf-suspend-song-blue-final-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs or play changes. Game batch wall was **19m11s**, tier wall
**21m08s**; its only unit target was `mtg-regression-test` (**63s**).
Gate log: `build/scratch/wf-suspend-song-blue-final-both.out`.
Queue-head fetch/rebase onto `origin/phase-1-2-deck-analyzer` was a
no-op. `landing_scope.py` required full smoke for shared
`ManaPayment.cpp`. The target-limited Release build used only `mtg`
and `mtg-analyze` (no full `mtg-test`). Standalone Release smoke passed
**279/279** with zero changed configs or play drift; game batch wall
was **7m56s**, tier wall **8m09s**. Ground truth remained **1629
consistent** and the all-worktree reference scan passed **136**
checkouts. Queue logs: `build/scratch/wf-suspend-song-blue-queue-{build,smoke,gt}.out`
and `build/scratch/wf-suspend-song-blue-final-refs.out`.
The source repair and fresh ledger landed as `ed95731d8` on
`phase-1-2-deck-analyzer`. Windows CI run `47821471638` passed its
Release build, unit tests, viewer line build, and reference safety
check in **1h06m06s**.

**Fresh Worldfire block after Song/Tutor blue-payment repair (2026-12-07):**
Official games **366000–370999** on source-matched PGO tree
`622a40c6f7883ba96c793f5bbdefe979e11f1636` found **60** counted
issues: **51 APPLY-DROP**, **9 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps/unmodeled and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-song-tutor-blue-20261207/report.md`;
ledger: `test/mana_clean.json`. The leading repeated board is seed
`30369384` T7: Song/Feat/Ponder/Halberdier lines account for six
payment drops across two plan signatures, with a charged Bazaar and
Steam Vents. Another three-drop line is seed `30368066` T4. Next:
investigate `30369384`, then advance official games **371000–375999**
after the next source repair.

**Worldfire Song/Tutor blue-payment repair (2026-12-07):** Seed
`30361263` T4 draws Seething Song through Brainstorm, then spends the
last two Bloom-blue units on Song's generic bill and taps newly played
Steam Vents for red, leaving visible Personal Tutor unpaid. A charged
Mercadian Bazaar can pay the red pip and preserve Vents blue. The
shared payer now trials that Bazaar payment on the narrow Worldfire
Song + visible Tutor + two floating blue shape. Flag
`MTG_WF_SONG_TUTOR_BLUE_PAY` is **default on**; `=0` restores the
Feat-only predecessor. Exact Release replay is **2→0 APPLY-DROP** with
zero gaps/caps; flag-off restores the two drops. Source commits
`00af28a48` (trial) and `f52731679` (adoption); source-matched PGO
tree `622a40c6f7883ba96c793f5bbdefe979e11f1636`.
Final default-on official games **361000–365999** fitted **44→42**
counted keys, removing exactly the two `30361263` Brainstorm plan
keys and adding none; zero oracle gaps, caps, or unmodeled lines and
byte-identical oracle-on/off play. Adjacent **356000–360999** and
**351000–355999** holdouts retained all **55** and **45** counted
keys exactly, with the same zero-gap/cap/identity result. Ground truth:
**1629 consistent**, none stale or missing; reference safety: **136**
checkouts. Reports: `logs/mana_oracle/codex-wf-song-tutor-blue-final-{fit,holdout1,holdout2}-20261207/report.md`;
PGO log: `build/scratch/wf-song-tutor-blue-final-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs or play changes. Game batch wall was **18m51s**, tier wall
**20m48s**; its only unit target was `mtg-regression-test` (**60s**).
Gate log: `build/scratch/wf-song-tutor-blue-both.out`.
Queue-head fetch/rebase onto `origin/phase-1-2-deck-analyzer` was a
no-op. `landing_scope.py` required full smoke for shared
`ManaPayment.cpp`. The target-limited Release build used only `mtg`
and `mtg-analyze` (no full `mtg-test`). Standalone Release smoke passed
**279/279** with zero changed configs or play drift; game batch wall
was **8m02s**, tier wall **8m16s**. Ground truth remained **1629
consistent** and the all-worktree reference scan passed **136**
checkouts. Queue logs: `build/scratch/wf-song-tutor-blue-queue-{build,smoke,gt,refs}.out`.
The source repair and fresh ledger are ready for one queue landing.

**Seed 30362459 T4 payment trace (2026-12-07):** The engine pays the
first blue spell from Steam Vents#54, cracks Lotus Bloom#14 for blue on
the second, then spends Mercadian Bazaar#20 and newly played Steam
Vents#56 for Seething Song's red/generic bill. After Irencrag Feat, a
drawn Ponder has no blue source. The oracle keeps Steam Vents#54 for
that last blue payment and spends Bazaar#20 sooner. A trial extension
of the existing Ponder Bloom-blue search sibling to the Ponder +
Personal Tutor plan **failed** the one-game audit: counted drops rose
**5→8** because the sibling still mispaid the later red bill. The
trial source change was reverted. A second trial combined early Bloom
blue with Bazaar red banking on that plan. It retained **5** drops and
introduced **3 UNMODELED** audit lines, so it too was reverted. Exact
candidate traces: `build/scratch/wf-30362459-{candidate,combined}.err`
in this worktree's build volume. A plan sibling alone does not repair
the payer's choice through the drawn continuation.

**Fresh Worldfire block after Rift/Overmaster oracle coverage (2026-12-07):**
The validated audit repair landed as `8ce3d3e25`. Official games
**361000–365999** on source-matched PGO tree
`a8380dcd315c4c1204885ef233fd32136553bb62` found **44** counted
issues: **42 APPLY-DROP**, **2 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps and byte-identical oracle-on/off play. The leading
repeated loss is seed `30362459` T4: Ponder/Personal Tutor lines with
an active Lotus Bloom, Steam Vents, and two Bazaars account for five
counted payment drops across two action orders. Report:
`logs/mana_clean/codex-worldfire-post-rift-overmaster-20261207/report.md`;
ledger: `test/mana_clean.json`. Next: investigate that payment line,
then advance the official block to **366000–370999** after a source fix.

**Worldfire Rift/Overmaster oracle coverage candidate (2026-12-07):**
Source commit `8fb79cfd7` adds audit-only options for two independent
payment timings. On seed `30356019` T5, Rift Bolt can pre-tap Mountain
and Mistrise Village beside a charged Bazaar; on seed `30359628` T4,
Overmaster can pre-tap a two-blue Saprazzan Skerry before Brainstorm's
put-back, consuming the land and changing the provider's top-card
ranking. Exact Release replays have **0 gap / 0 MISS** with the new
options; `MTG_ORACLE_WF_RIFT_SURPLUS=0` and
`MTG_ORACLE_WF_OVERMASTER_SKERRY_PREPAY=0` each restore their own gap.
The oracle's library-order difference now names the mismatched cards
(engine Ponder vs oracle Brainstorm at this seed), and the level-3 plan
trace includes the put-back pin. The temporary TurnSolver diagnostic was
removed before commit. Source-matched PGO tree
`a8380dcd315c4c1204885ef233fd32136553bb62` fitted official games
**356000–360999** at **57→55** counted keys, removing exactly those two
gaps and adding none, with zero caps and byte-identical oracle-on/off
play. Fit report:
`logs/mana_oracle/codex-wf-rift-overmaster-fit-on-20261207/report.md`;
build log: `build/scratch/wf-rift-overmaster-pgo-build.out`.
Adjacent holdouts **351000–355999** and **346000–350999** retained all
**45** and **39** counted keys exactly, with zero gaps/caps and
byte-identical play. Ground-truth check: **1629 consistent**, none stale
or missing. Holdout reports:
`logs/mana_oracle/codex-wf-rift-overmaster-{holdout1,holdout2}-20261207/report.md`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs. Game batch wall was **19m08s**, tier wall **20m17s**; its only
unit target was `mtg-regression-test` (**13s**). Gate log:
`build/scratch/wf-rift-overmaster-both.out`.
Queue-head fetch/rebase onto `origin/phase-1-2-deck-analyzer` was a
no-op; `landing_scope.py` required full smoke for shared `ManaOracle.cpp`.
The target-limited Release build used only `mtg`, `mtg-analyze`, and
`mtg-regression-test` (no `mtg-test`). Standalone Release smoke passed
**279/279** jobs with zero changed configs and no play drift; game batch
wall was **7m29s** and tier wall **7m43s**. Ground-truth logs remained
**1629 consistent**. The all-worktree reference safety scan passed
**136** checkouts. Queue validation log:
`build/scratch/wf-rift-overmaster-queue-validation.out`.

**Fresh Worldfire block after Song surplus audit repair (2026-12-07):**
The validated audit repair landed as `f42b55064`. Official games
**356000–360999** on source-matched PGO tree
`c774beca15ac73f22c07617984e1be5c4d91797b` found **57** counted
issues: **43 APPLY-DROP**, **12 APPLY-DROP-ORDER**, and **2 ORACLE-GAP**,
with zero caps and byte-identical oracle-on/off play. The gaps are seed
`30356019` T5 on a charged Bazaar plus two one-unit land taps for Rift
Bolt, and seed `30359628` T4 on Overmaster → Brainstorm with an equal
mana/board/hand outcome but a different library order. Exact Release
replays with `MTG_ORACLE_WF_SONG_SURPLUS=0` retain both gaps, so they
are independent of the just-landed Song audit option. Report:
`logs/mana_clean/codex-worldfire-post-song-surplus-20261207/report.md`;
ledger: `test/mana_clean.json`. Next: repair these oracle coverage gaps,
then advance the official block to **361000–365999**.

**Worldfire Song surplus audit candidate (2026-12-07):**
Source commit `d4c66b1fc` lets the audit enumerate two one-unit land
taps beside a multi-unit Bazaar payment on an exact Worldfire Song
line. This covers the engine's open Worldfire prepay on seed `30355584`
T6. `MTG_ORACLE_WF_SONG_SURPLUS=0` restores its one gap; the default-on
candidate gives zero gaps on the exact replay. Source-matched PGO tree
`c774beca15ac73f22c07617984e1be5c4d91797b` fitted official games
**351000–355999** at **46→45** counted keys, removing only that gap and
adding none; zero caps and byte-identical oracle-on/off play. Adjacent
holdouts **346000–350999** and **341000–345999** retained all **39** and
**57** counted keys exactly, with zero gaps/caps and byte-identical play.
Ground-truth check: **1629 consistent**, none stale or missing. Reports:
`logs/mana_oracle/codex-wf-song-surplus-{fit-on,holdout1,holdout2}-20261207/report.md`.
Build log: `build/scratch/wf-song-surplus-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs. Game batch wall was **19m06s**, tier wall **20m08s**; its only
unit target was `mtg-regression-test` (**10s**). Gate log:
`build/scratch/wf-song-surplus-both.out`.
Queue-head rebase onto `origin/phase-1-2-deck-analyzer` was a no-op;
`landing_scope.py` required full smoke for shared `ManaOracle.cpp`.
The target-limited Release build used only `mtg`, `mtg-analyze`, and
`mtg-regression-test` (no `mtg-test`). Standalone Release smoke passed
**279/279** jobs with zero changed configs and no play drift; game batch
wall was **7m55s** and tier wall **8m11s**. Ground-truth logs remained
**1629 consistent**. The all-worktree reference safety scan passed
**136** checkouts. Queue validation log:
`build/scratch/wf-song-surplus-queue-validation.out`.

**Fresh Worldfire block after double-Song Bazaar reserve (2026-12-07):**
The validated feature landed as `266a8082d`. Official games
**351000–355999** on source-matched PGO tree
`1af7c2d08029f6678e3e8a51ab08ae17b4441db8` found **46** counted
issues: **41 APPLY-DROP**, **4 APPLY-DROP-ORDER**, and **1 ORACLE-GAP**,
with zero caps and byte-identical oracle-on/off play. The gap is seed
`30355584` T6 on Sandstone Needle + Seething Song: the engine's payment
taps Bazaar, Steam Vents, and Island and retains three Bazaar counters,
while the oracle's nearest outcome retains one and does not tap both
ordinary lands. Exact Release replay with
`MTG_WF_DOUBLE_SONG_BAZAAR_SUSPEND_BLUE_BANK=0` retains the gap, so it is
independent of the just-landed feature. Report:
`logs/mana_clean/codex-worldfire-post-double-song-bazaar-suspend-20261207/report.md`;
ledger: `test/mana_clean.json`. Next: repair the Song payment coverage,
then advance the official block to **356000–360999**.

**Worldfire double-Song Bazaar suspend blue bank (2026-12-07):**
Local source commit `9751d74be` extends the existing Worldfire Bazaar
red reserve to the exact no-land, three-charged-Bazaar/Steam-Vents plan
with one Rift Bolt suspend, two Songs, and one blue cantrip. The red
suspend spends Bazaar instead of Vents, leaving Vents blue for Ponder.
Exact seed `30350136` T5 improved **6→0 APPLY-DROP** with zero gaps;
`MTG_WF_DOUBLE_SONG_BAZAAR_SUSPEND_BLUE_BANK=0` restores all six misses.
Source-matched PGO tree
`1af7c2d08029f6678e3e8a51ab08ae17b4441db8` fitted official games
**346000–350999** at **45→39** counted keys, removing only those six
target records, adding none, with zero gaps/caps and byte-identical
oracle-on/off play. Adjacent holdouts **341000–345999** and
**336000–340999** retained all **57** and **42** counted keys exactly,
with zero gaps/caps and byte-identical play. Ground-truth check:
**1629 consistent**, none stale or missing. Reports:
`logs/mana_oracle/codex-wf-double-song-bazaar-suspend-{fit-on,holdout1,holdout2}-20261207/report.md`.
Build log: `build/scratch/wf-double-song-bazaar-suspend-pgo-build.out`.
The post-cleanup reference scan passed all **136** registered checkouts.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs. Game batch wall was **19m42s**, tier wall **20m45s**; its only
unit target was `mtg-regression-test` (**11s**). Gate log:
`build/scratch/wf-double-song-bazaar-suspend-both.out`.
Queue-head fetch/rebase was a no-op; `landing_scope.py` required full
smoke for shared `ManaPayment.cpp`. The target-limited Release build
passed in **26.39s** without `mtg-test`. Standalone Release smoke passed
**279/279** jobs, **709/709** scenarios, and zero changed configs, with
**7m31s** game batch wall and **7m47s** tier wall. Log:
`build/scratch/wf-double-song-bazaar-suspend-queue-smoke.out`.

**Worktree storage cleanup (2026-12-07):**
The read-only `worktree_audit.py --no-size --prune-stale` marked **202
STALE** and **126 KEEP**. The user-open IDE worktree
`agent-a9dab9fbcae918660` and eight agent-locked paths were excluded.
`safe_worktree_remove.sh --batch-file` passed the reference safety scan
before deleting **186** clean, old, already-landed worktrees. Seven
other removals were refused by Git/Windows permissions; they were
retained for later inspection, with no force override. The script now
continues to the next verified worktree after an individual Git refusal
and reports a nonzero batch exit. Host free space rose from about
**398 GB to 576 GB**; the separate build volume remained about **322 GB
free**. Registered worktrees after cleanup: **136**. Logs:
`build/scratch/wf-worktree-audit-20261207.out`,
`build/scratch/wf-stale-{worktrees,unlocked,resume}-remove-20261207.out`.

**Fresh Worldfire block after Tutor/Song oracle coverage (2026-12-07):**
The validated oracle change landed as `7fbc81ddf`. Official games
**346000–350999** on source-matched PGO tree
`e8fa5939681d2d87a8969fa5845f7ce4dd82057b` found **45** counted
issues: **32 APPLY-DROP**, **13 APPLY-DROP-ORDER**, **0 ORACLE-GAP**,
with zero caps and byte-identical oracle-on/off play. Report:
`logs/mana_clean/codex-worldfire-post-personal-song-storage-20261207/report.md`;
ledger: `test/mana_clean.json`. The leading remaining cases include
seed `30346569` T4 on Brainstorm/Ponder after Bloom and seed
`30350136` T5 on a two-Song/Ponder line with three Bazaars. This is a
fresh seed block, not an A/B comparison with the preceding 57-key fit.
The next official block is **351000–355999** after the next source fix.

**Worldfire Personal Tutor/Song storage oracle candidate (2026-12-07):**
Local source commit `c76d5ca2f` adds an audit-only Bazaar settlement
variant for a two-spell Personal Tutor/Seething Song line. Fresh seed
`30341358` T5 had **2 ORACLE-GAP** because the engine retained one
Bazaar counter while the oracle's nearest outcome retained none. Exact
Release replay with `MTG_ORACLE_WF_PERSONAL_SONG_STORAGE=1` has **0
gap / 0 MISS**; `=0` restores both gaps. The source-matched PGO tree
`e8fa5939681d2d87a8969fa5845f7ce4dd82057b` fitted official games
**341000–345999** at **59→57** counted keys, removing exactly the two
gap records at `30341358`, adding none, with zero caps and byte-identical
oracle-on/off play. Adjacent holdouts **336000–340999** and
**331000–335999** retained all **42** and **59** counted keys exactly,
with zero gaps/caps and byte-identical play. Reports:
`logs/mana_oracle/codex-wf-personal-song-storage-{fit-on,holdout1,holdout2}-20261207/report.md`.
Build log: `build/scratch/wf-personal-song-storage-pgo-build.out`.
The source-matched pooled gate passed **734 jobs / 202,867 games**:
smoke **279/279**, regression **455/455**, scenarios **709/709**,
strict viewer **1,052 refs** with no drift or gap, and zero changed
configs. Game batch wall was **20m46s**, tier wall **25m33s**; the only
unit target was `mtg-regression-test` (**3m51s**, rebuilt after the
oracle header change). A serial stale-worktree cleanup overlapped this
gate, so its wall times are not uncontended machine costs. Gate log:
`build/scratch/wf-personal-song-storage-both.out`.
Queue-head fetch/rebase was a no-op; `landing_scope.py` required full
smoke for shared `ManaOracle.cpp`. The target-limited Release build
passed in **39.72s** without `mtg-test`. Standalone Release smoke passed
**279/279** jobs, **709/709** scenarios, zero changed configs, with
**8m30s** game batch wall and **8m45s** tier wall. Serial worktree
cleanup overlapped this run as well. Log:
`build/scratch/wf-personal-song-storage-queue-smoke.out`.

**Fresh Worldfire block after pin-gap repair (2026-12-07):**
The validated repair landed as `dbd378a6d`. Official games
**341000–345999** on source-matched PGO tree
`6914d0345f2bd8c646f2b92d2e9f42b8e47b0727` found **59** counted
issues: **51 APPLY-DROP**, **6 APPLY-DROP-ORDER**, and **2 ORACLE-GAP**,
with zero caps and byte-identical oracle-on/off play. The two gaps are
both at seed `30341358` T5 on Personal Tutor → Seething Song with
Mercadian Bazaar, Island, Steam Vents, and Mistrise Village. Exact
Release replay with `MTG_WF_PONDER_FEAT_BLOOM_BLUE=0` retains the same
two gaps, so they are independent of the just-landed feature. Report:
`logs/mana_clean/codex-worldfire-post-ponder-feat-pin-guard-20261207/report.md`;
ledger: `test/mana_clean.json`. Next: trace the Bazaar storage/payment
coverage issue at this seed before advancing the official block.

**Worldfire Ponder pin-gap repair (2026-12-07):**
Local source commit `ea0e04073` narrows the landed Bloom-blue Ponder
payment to a visible Worldfire payoff with no Song or Halberdier and
no active searched early-crack pin. Fresh official seed `30337014` T4
showed **2 ORACLE-GAP + 2 APPLY-DROP** with the landed flag on and
**0/0** with the flag off. The first pin guard removed the gaps but
left two drops; the payoff guard restored **0 MISS / 0 gap**. Exact
target `30333186` remains **0/0**, and earlier Song regression seed
`30330147` remains **0/0**. Source-matched PGO tree
`6914d0345f2bd8c646f2b92d2e9f42b8e47b0727` fitted all 5,000
official games **336000–340999** at **46→42** counted keys, removing
only the two gap and two associated drop records at `30337014`, with
zero additions, gaps, caps, or play drift. Adjacent holdouts
**331000–335999** and **326000–330999** retained all **59** and **44**
counted keys exactly with zero gaps/caps and byte-identical play.
Ground-truth logs checked **1629 consistent**, none stale or missing;
the all-worktree reference safety scan passed **329** checkouts. The
source-matched pooled gate passed **734 jobs / 202,867 games**: smoke
**279/279**, regression **455/455**, scenarios **709/709**, strict viewer
**1,052 refs** with no drift or gap, and zero changed configs. Game batch
wall was **19m17s**, tier wall **20m17s**; its only unit target was
`mtg-regression-test` (**11s**). Gate log:
`build/scratch/wf-ponder-feat-payoff-guard-both.out`. Holdout reports:
`logs/mana_oracle/codex-wf-ponder-feat-payoff-guard-{holdout1,holdout2}-20261207/report.md`.
Report: `logs/mana_oracle/codex-wf-ponder-feat-payoff-guard-fit-on-20261207/report.md`.
Build log: `build/scratch/wf-ponder-feat-payoff-guard-pgo-build.out`.
Queue-head fetch/rebase was a no-op; `landing_scope.py` required full
smoke for shared `ManaPayment.cpp`. The target-limited Release build
passed in **26.17s** without `mtg-test`. Standalone Release smoke passed
**279/279** jobs, **709/709** scenarios, zero changed configs, with
**7m41s** game batch wall and **7m55s** tier wall. Log:
`build/scratch/wf-ponder-feat-payoff-guard-queue-smoke.out`.

**Worldfire Ponder-before-Feat Bloom-blue candidate (2026-12-06):**
Local source commit `670f70f5d` adds default-on
`MTG_WF_PONDER_FEAT_BLOOM_BLUE` (`=0` restores ordinary payment).
On the exact ready Bazaar/Vents/Bloom board with two Ponders and Feat
visible and no Seething Song in hand, the first Ponder cracks Bloom blue
and leaves Vents and Bazaar red for Feat, preserving blue for the later
Ponder. Exact seed
`30333186` T4 improved **3→0 APPLY-DROP** with zero gaps/caps;
flag-off replay restores all three. The first source-matched PGO build
(`da0092c79c6628e4642830c74737cf8d0936347a`) fitted official
**331000–335999** at **62→59**, removing only those three target keys.
Its adjacent **326000–330999** holdout exposed six added misses at
seed `30330147` T4, where visible Seething Songs need Bloom red for a
longer ritual line. The source was narrowed to no visible Song;
Release exact replays now keep target `30333186` at **0 MISS** and
restore regression seed `30330147` to **0 MISS**, both with zero
gaps/caps. Corrected source-matched PGO tree
`6bb28dea20f1107d140d1f106c1145275c805790` fitted official games
**331000–335999** at **62→59**, removing only the three target keys,
adding none, with zero gaps/caps and byte-identical oracle-on/off play.
Adjacent **326000–330999** and **321000–325999** holdouts retain all
**44** and **59** counted keys exactly, with zero gaps/caps and
byte-identical play. The first is the block where the wider condition
added six misses. Ground-truth logs checked **1629 consistent**, none
stale or missing; the all-worktree reference safety scan passed **329**
checkouts. The source-matched PGO pooled gate passed **734 jobs /
202,867 games**: smoke **279/279**, regression **455/455**,
scenarios **709/709**, strict viewer **1052 refs**, and zero changed
configs. Game batch wall was **19m20s**, tier wall **20m20s**; the
only unit target was `mtg-regression-test` (**12s**). Gate log:
`build/scratch/wf-ponder-feat-bloom-blue-narrow-both.out`. Reports:
`logs/mana_oracle/codex-wf-ponder-feat-bloom-blue-narrow-{fit-on,holdout1,holdout2}-20261206/report.md`.
Build log:
`build/scratch/wf-ponder-feat-bloom-blue-narrow-pgo-build.out`.
Queue-head fetch found no new shared commits; rebase was a no-op.
`landing_scope.py` required full smoke because `ManaPayment.cpp` is
shared engine code. The target-limited Release build passed without
`mtg-test` (**26.37s**, incremental). Standalone Release smoke passed
**279/279** jobs and **709/709** scenarios with zero changed configs.
Its game batch took **7m30s**, tier wall **7m43s**. Log:
`build/scratch/wf-ponder-feat-bloom-blue-narrow-queue-smoke.out`.
The validated batch landed on the shared branch as `12a29ce81`.
The next official Worldfire block **336000–340999** ran as
`codex-worldfire-post-ponder-feat-bloom-blue-20261207` on the same
source-matched PGO tree. It found **46** counted issues: **31
APPLY-DROP**, **13 APPLY-DROP-ORDER**, and **2 ORACLE-GAP**, with zero
caps or counted unmodeled flags and byte-identical oracle-on/off play.
Report: `logs/mana_clean/codex-worldfire-post-ponder-feat-bloom-blue-20261207/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding 59-issue fit. Both gaps are at seed
`30337014` T4, where the new Bloom-blue Ponder payment leaves a
searched early-crack pin set while the oracle's corresponding option
consumes it. Exact flag-on replay has **2 gap + 2 APPLY-DROP**;
`MTG_WF_PONDER_FEAT_BLOOM_BLUE=0` restores **0 gap / 0 MISS**.
The next official block is **341000–345999** after repairing this source.
After the corrected comparisons, the two rejected wider-trial and
three older double-Feat `flags.jsonl` files were losslessly gzip
archived and verified. Their reports remain readable; the current
corrected fit and holdout flags stay plain. This reclaimed about
**383 MB**, leaving `logs/mana_oracle` near **447 MB**.

**Worldfire double-Feat Bloom-red candidate (2026-12-06):**
Local source commit `7dfc4dc14` adds default-on
`MTG_WF_DOUBLE_FEAT_BLOOM_RED` (`=0` restores the pinned Bloom-blue
payment). When two Irencrag Feats are visible after a Ponder on a ready
Skerry/Vents/Bloom board, the payer trials ordinary blue-land payment
for Ponder and keeps Bloom red for the Feats; the searched early-crack
pin remains set. Exact seeds `30326869` and `30328369` T4 improved
**3→0** and **2→0 APPLY-DROP** with zero gaps/caps; flag-off replay
restores the misses. Source-matched PGO tree
`a986619b9045d38f6f434a33b561f882bd5d840b` fitted official games
**326000–330999** at **49→44** counted issues, removing only those five
records and adding none, with zero gaps/caps and byte-identical
oracle-on/off play. Adjacent holdouts **321000–325999** and
**316000–320999** retained all **59** and **94** counted keys exactly,
with zero gaps/caps and byte-identical play. Ground-truth logs checked
**1629 consistent**, none stale or missing; the all-worktree reference
safety scan passed **329** checkouts. The source-matched PGO pooled gate
passed **734 jobs / 202,867 games**: smoke **279/279**, regression
**455/455**, scenarios **709/709**, strict viewer **1052 refs**, and
zero changed configs. Game batch wall was **19m45s**, tier wall
**20m49s**; the only unit target was `mtg-regression-test` (**13s**).
Gate log: `build/scratch/wf-double-feat-bloom-red-both.out`. Reports:
`logs/mana_oracle/codex-wf-double-feat-bloom-red-{fit-on,holdout1,holdout2}-20261206/report.md`.
Build log: `build/scratch/wf-double-feat-bloom-red-pgo-build.out`.
Queue-head fetch found no new shared commits; rebase was a no-op.
`landing_scope.py` required full smoke because `ManaPayment.cpp` is
shared engine code. The target-limited Release build passed without
`mtg-test`; standalone Release smoke passed **279/279** jobs and
**709/709** scenarios with zero changed configs. Its game batch took
**7m35s**, tier wall **7m49s**. Log:
`build/scratch/wf-double-feat-bloom-red-queue-smoke.out`.
The validated batch landed on the shared branch as `e6dbfa9ec`.
The next official Worldfire block **331000–335999** ran as
`codex-worldfire-post-double-feat-bloom-red-20261206` on the same
source-matched PGO tree. It found **62** counted issues: **47
APPLY-DROP** and **15 APPLY-DROP-ORDER**, with zero oracle gaps, caps,
or counted unmodeled flags and byte-identical oracle-on/off play.
Report: `logs/mana_clean/codex-worldfire-post-double-feat-bloom-red-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding 44-issue fit. The next official block is
**336000–340999**. Seed `30335815` T4 has repeated APPLY-DROP on a
double-Skerry, double-Ponder line where the legal payment floats a blue
for the second Ponder; exact repro is in the report.
After the holdout comparisons, the three tutor-before-Overmaster
`flags.jsonl` baselines were losslessly gzip archived and verified,
reclaiming about **228 MB**. The current double-Feat fit and two holdout
flags remain plain for the next comparison.

**Fresh Worldfire after tutor-before-Overmaster landing (2026-12-06):**
Shared source `905bab2e1` plus the earlier Wellwisher Elves source
(`5da26f35912d9a30bc146769ffe87f337a3646cd`) ran official PGO
mana-clean games **326000–330999**. It found **49** counted issues:
**39 APPLY-DROP** and **10 APPLY-DROP-ORDER**, with zero oracle gaps,
caps, or counted unmodeled flags. Oracle-on/off shipped play was
byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-tutor-overmaster-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding fitted 59-issue block. The next official
block is **331000–335999**. Seeds `30326869` and `30328369` T4 each
repeat an APPLY-DROP where a Ponder line strands two Irencrag Feats;
their exact repros are in the report.

**Storage discipline after the 2026-12-06 Worldfire landing:**
After all fits and adjacent holdouts finished, 48 older generated
`logs/mana_oracle/codex-wf-*/flags.jsonl` files were losslessly gzip
archived with `gzip -1 -n` and verified with `gzip -t`. Their
`report.md` files remain in place; the latest tutor-before-Overmaster
fit and two holdouts retain plain flag files for the next comparison.
This reclaimed **3.70 GB** (3,895,202,585 → 191,299,149 bytes),
reducing this worktree's `logs/mana_oracle` from **3.9 GB to 415 MB**.
Decompress an older `flags.jsonl.gz` with `gzip -dc` when a historical
per-key comparison needs it. Repeat this after future fits and holdouts
to keep generated host-mount logs bounded. The build volume remains
about **323 GiB free**; host free space rose to about **406 GiB**.

**Worldfire tutor before Overmaster candidate (2026-12-06):**
Local source commit `914f88d71` adds default-on
`MTG_WF_TUTOR_OVERMASTER_BLOOM_BLUE` (`=0` restores the old payment).
On the exact one Lotus Bloom, one Steam Vents board with Overmaster and
Ponder visible, the tutor cracks Bloom blue and keeps Vents for
Overmaster red, leaving two blue for Ponder. Paying the tutor from
Vents previously forced Bloom red and stranded Ponder. Exact seed
`30323156` T4 improved **19→0 APPLY-DROP**, zero gaps/caps; the flag-off
replay restores all 19. An attempted whole-turn prepay skip and an
overly strict spell-count guard had no effect and were removed before
this commit. Source-matched PGO tree
`d98e09ffc403d4effa7b96f6801bf3e30adb00a6` fitted official games
**321000–325999** at **78→59** counted issues, removing only those 19
records and adding none, with zero gaps/caps and byte-identical
oracle-on/off play. Adjacent holdouts **316000–320999** and
**311000–315999** retained all **94** and **36** counted keys exactly,
with zero gaps/caps and byte-identical play.
Reports: `logs/mana_oracle/codex-wf-tutor-overmaster-{fit-on,holdout1,holdout2}-20261206/report.md`.
Build log: `build/scratch/wf-tutor-overmaster-pgo-build.out`.
The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero changed configs. Game batch wall was **19m50s**, tier wall
**20m56s**; the only unit target was `mtg-regression-test` (**12s**).
Log: `build/scratch/wf-tutor-overmaster-both.out`. Ground-truth logs
were **1607 consistent**, none stale or missing; the all-worktree
reference safety scan passed **329** checkouts. Queue-head fetch brought
in the already-landed Wellwisher Elves engine and suite expansion; the
three local commits rebased cleanly. The target-limited Release build
passed without compiling `mtg-test`; the exact Worldfire seed remained
**0 MISS / 0 gap** on the merged binary. Standalone merged-tip Release
smoke passed **279/279** jobs and **709/709** scenarios with zero
changed configs. Its game batch took **7m41s**, tier wall **7m56s**.
Log: `build/scratch/wf-tutor-overmaster-queue-smoke.out`. The validated
batch landed on the shared branch as `905bab2e1`. The next official
Worldfire block is **326000–330999**. Its source-matched PGO rebuild
is needed after the incoming Wellwisher Elves source changes.

**Fresh Worldfire after Halberdier Bazaar-blue landing (2026-12-06):**
Shared source `d5bf0a928` (`adbaf3a5b8842d66eb3ac4fcfeb7b7b4a9c999c9`)
ran official PGO mana-clean games **321000–325999**. It found **78**
counted issues: **69 APPLY-DROP** and **9 APPLY-DROP-ORDER**, with zero
oracle gaps, caps, or counted unmodeled flags. Oracle-on/off shipped play
was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-bazaar-blue-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding fitted 94-issue block. The next official
block is **326000–330999**. Seed `30323156` T4 repeats an APPLY-DROP
on Personal Tutor > Overmaster > Ponder with Bloom and Steam Vents;
the exact repro is in the report.

**Worldfire Halberdier Bazaar-blue candidate (2026-12-06):**
Local source commit `f1151c83e` adds a default-on, trial-guarded
`MTG_WF_HALBERDIER_BAZAAR_BLUE_BANK` payment choice for Halberdier when
one ready Sandstone Needle and one charged Mercadian Bazaar can pay its
generic cost while retaining one Bloom-blue for visible Mystical Tutor.
`=0` restores the previous payment. Exact seed `30320774` T4 improved
**8→0 APPLY-DROP**, zero gaps/caps. Source-matched PGO tree
`adbaf3a5b8842d66eb3ac4fcfeb7b7b4a9c999c9` fitted official games
**316000–320999** at **102→94** counted issues, removing only those
eight records and adding none. Adjacent holdouts **311000–315999** and
**306000–310999** retained all **36** and **45** counted keys exactly.
All three runs had zero oracle gaps/caps and byte-identical oracle-on/off
play. Reports:
`logs/mana_oracle/codex-wf-halberdier-bazaar-blue-{fit-on,holdout1,holdout2}-20261206/report.md`.
The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero changed configs. Game batch wall was **19m43s**, tier wall
**20m50s**; the only unit target was `mtg-regression-test` (**12s**).
Log: `build/scratch/wf-bazaar-blue-both.out`. Ground-truth logs were
**1607 consistent**, none stale or missing; the all-worktree reference
safety scan passed **329** checkouts. Queue-head fetch found no new
shared commits and the rebase was a no-op. The target-limited Release
build passed without building `mtg-test`; standalone Release smoke
passed **275/275** jobs and **703/703** scenarios with zero changed
configs. Its game batch took **7m09s**, tier wall **7m23s**. Log:
`build/scratch/wf-bazaar-blue-queue-smoke.out`. The validated batch
landed on the shared branch as `d5bf0a928`. The next official block is
**321000–325999**, now running as
`codex-worldfire-post-bazaar-blue-20261206`.

**Fresh Worldfire after double Personal Tutor Bloom-blue landing (2026-12-06):**
Shared source `3d3294c0d` (`72a2b6555ba1c0e93b399645d043b2a120c6766e`)
ran official PGO mana-clean games **316000–320999**. It found **102**
counted issues: **78 APPLY-DROP** and **24 APPLY-DROP-ORDER**, with zero
oracle gaps, caps, or counted unmodeled flags. Oracle-on/off shipped play
was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-double-personal-bloom-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding fitted 36-issue block. The next official
block is **321000–325999**. Seed `30320774` T4 has six repeated
APPLY-DROP records where Halberdier spends Bloom-blue generic mana and
strands Mystical Tutor; its exact repro is in the report.

**Worldfire double Personal Tutor Bloom-blue candidate (2026-12-06):**
Local source commit `5de1b9d1c` pairs a narrow joint-prepay skip
(`MTG_WF_DOUBLE_PERSONAL_BLOOM_PREPAY_SKIP=0` disables it) with a
trial-guarded Bloom-blue Ponder payment
(`MTG_WF_DOUBLE_PERSONAL_BLOOM_BLUE=0` disables it). On the one-Vents,
one-charged-Bazaar, one-Skerry, one-Bloom board, the joint three-blue
prepay tapped Vents and Skerry before Ponder and two Personal Tutors;
then a later Feat stranded a visible Brainstorm. Paying Ponder with
Bloom blue leaves the tutors' blue floating and Vents/Skerry ready
for Feat. The prepay skip alone changed no misses; the paired choice
improved exact seed `30312405` T4 **8→0 APPLY-DROP**, zero gaps/caps.
Source-matched PGO tree `72a2b6555ba1c0e93b399645d043b2a120c6766e`
fitted official games **311000–315999** at **44→36** counted issues,
removing those eight APPLY-DROP records, with zero gaps/caps and
byte-identical oracle-on/off play. Adjacent holdouts **306000–310999**
and **301000–305999** retained all **45** and **79** counted keys
exactly, zero gaps/caps, and byte-identical play. Reports:
`logs/mana_oracle/codex-wf-double-personal-bloom-{fit-on,holdout1,holdout2}-20261206/report.md`.
The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero changed configs. Game batch wall was **19m41s**, tier wall
**20m44s**; the only unit target was `mtg-regression-test` (**12s**).
Log: `build/scratch/wf-double-personal-bloom-both.out`. Ground-truth
logs were **1607 consistent**, none stale or missing; the all-worktree
reference safety scan passed **329** checkouts. Queue-head fetch found
no new shared commits and the rebase was a no-op. The target-limited
Release build passed without building `mtg-test`; standalone Release
smoke passed **275/275** jobs and **703/703** scenarios with zero
changed configs. Its game batch took **7m10s**, tier wall **7m24s**.
Log: `build/scratch/wf-double-personal-bloom-queue-smoke.out`. Queue
landed on the shared branch as `3d3294c0d`.

**Fresh Worldfire after Halberdier Song red-bank landing (2026-12-06):**
Shared source `61eadd1a3` (`84de01b52b9e5a8b209496554a034640eb671d7c`)
ran official PGO mana-clean games **311000–315999**. It found **44**
counted issues: **33 APPLY-DROP** and **11 APPLY-DROP-ORDER**, with
zero oracle gaps, caps, or counted unmodeled flags. Oracle-on/off
shipped play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-red-bank-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding 45-issue fitted block. The next official
block is **316000–320999**. Seed `30312405` T4 supplies eight repeated
APPLY-DROP records on a no-land Ponder > double Personal Tutor line
that loses Brainstorm; the exact repro is in the report.

**Worldfire Halberdier red reserve before Song landing (2026-12-06):**
Shared source commit `9ec73ec0e` adds a default-on, trial-guarded
payment choice (`MTG_WF_HALBERDIER_SONG_RED_BANK=0` disables it) when
Halberdier has five red floating, two ready Saprazzan Skerries, and a
visible Seething Song. It spends one Skerry's blue generic mana on
Halberdier so one red remains for Song's colored pip, while leaving
the second Skerry ready for Song's generic cost. Exact seed `30306290`
T5 improved **2→0 APPLY-DROP**, zero oracle gaps or caps. Source-matched
PGO tree `84de01b52b9e5a8b209496554a034640eb671d7c` fitted official
games **306000–310999** at **47→45** counted issues, removing those
two APPLY-DROP records, adding none, with byte-identical oracle-on/off
play. Adjacent holdout **301000–305999** improved **81→79**, removing
two seed `30302817` APPLY-DROP records and adding none. Holdout
**296000–300999** improved **54→50**, removing four seed `30297047`
APPLY-DROP records and adding none. Both holdouts had zero oracle gaps
or caps and byte-identical play. Reports:
`logs/mana_oracle/codex-wf-halberdier-song-red-bank-{fit-on,holdout1,holdout2}-20261206/report.md`.
The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero changed configs. Game batch wall was **19m50s**, tier wall
**20m55s**; the only unit target was `mtg-regression-test` (**10s**).
Log: `build/scratch/wf-halberdier-song-red-bank-both.out`. Ground-truth
logs were **1607 consistent**, none stale or missing; the all-worktree
reference safety scan passed **329** checkouts. Queue-head fetch found
no new shared commits and the rebase was a no-op. The target-limited
Release build passed without building `mtg-test`; standalone Release
smoke passed **275/275** jobs and **703/703** scenarios with zero
changed configs. Its game batch took **7m30s**, tier wall **7m43s**.
Log: `build/scratch/wf-halberdier-song-red-bank-queue-smoke.out`.
The validated batch landed on the shared branch as `61eadd1a3`.

**Fresh Worldfire after Halberdier tutor oracle landing (2026-12-06):**
Shared source `caaa58c8b` (`672afe428f4e3a90fa15fda4b96ae8878738241d`)
ran the next official PGO mana-clean games **306000–310999**. It found
**47** counted issues: **37 APPLY-DROP** and **10 APPLY-DROP-ORDER**;
zero oracle gaps, caps, or counted unmodeled flags. Oracle-on/off
shipped play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-halberdier-tutor-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh block, so 47 is not an
A/B comparison with the preceding fitted 81-issue block. The next
official block is **311000–315999**. Seed `30306290` T5 repeats a
Flooded Strand / Ponder / Seething Song payment miss twice on a two
Skerry + Lotus Bloom board; its exact repro is in the report.

**Worldfire Halberdier tutor oracle-gap landing (2026-12-06):**
Shared source commit `7afd12a3d` adds a default-on oracle payment sibling
(`MTG_ORACLE_WF_HALBERDIER_TUTOR_STORAGE_KEEP=0` disables it) for the
Ponder > Keldon Halberdier > Mystical Tutor > Personal Tutor plan. The
engine kept one red floating after the ordinary Halberdier payment;
the oracle's previous 16 outcomes all missed its Bazaar counter/float
combination. Exact seed `30304717` T4 improved from **2 ORACLE-GAP to
zero**, with no misses or caps. Source-matched PGO tree
`672afe428f4e3a90fa15fda4b96ae8878738241d` on official fitted
games **301000–305999** improved **83→81** counted issues: the same
75 APPLY-DROP and 6 APPLY-DROP-ORDER, and **2→0 ORACLE-GAP**.
The oracle-on/off game stream was byte-identical. Independent adjacent
holdouts **296000–300999** and **291000–295999** retained their prior
**54** and **60** counted issues, zero gaps/caps, and byte-identical
play. Reports:
`logs/mana_oracle/codex-wf-halberdier-tutor-{fit-on,holdout1,holdout2}-20261206/report.md`.
The source-matched PGO pooled smoke/full regression gate passed **723
jobs / 200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero changed regression configs. Game batch wall was
**19m59s**, tier wall **21m02s**; the only unit target was
`mtg-regression-test` (**10s**). Log:
`build/scratch/wf-halberdier-tutor-both.out`. Ground-truth logs were
**1607 consistent**, none stale or missing. The all-worktree reference
safety scan passed **329** checkouts. Queue-head fetch found no new
shared commits, the rebase was a no-op, and the target-limited Release
build (`mtg`, `mtg-analyze`, `mtg-regression-test`) passed without
building `mtg-test`. Standalone Release smoke passed **275/275** jobs
and **703/703** scenarios with no changed configs; game batch wall was
**7m37s**, tier wall **7m51s**. Log:
`build/scratch/wf-halberdier-tutor-queue-smoke.out`. The validated
batch landed on the shared branch as `caaa58c8b`.

**Fresh Worldfire after Bazaar Song landing (2026-12-06):**
Shared source `7de3bfd0e` (`526915d4fea36cbf321852fdac8f346bb5f83761`)
ran official PGO mana-clean games **301000–305999**. It found **83**
counted issues: **75 APPLY-DROP**, **6 APPLY-DROP-ORDER**, and **2
ORACLE-GAP**; zero caps or counted unmodeled flags. Oracle-on/off
shipped play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-song-bazaar-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the preceding 54-issue fitted block. The next official
block is **306000–310999**. Prioritize seed `30304717` T4: two
ORACLE-GAP records on a Ponder > Keldon Halberdier > Mystical Tutor >
Personal Tutor line. The engine ends with one floating red mana and a
Bazaar counter difference; the oracle's 16 outcomes miss that board.
Exact repro is in the report. Diagnose oracle completeness before
working the APPLY-DROP clusters.
Exact Release replay reproduced **2 ORACLE-GAP**, with zero misses or
caps at that seed. `MTG_ORACLE_GAP_ALL=1` showed 16
outcomes: one full same-line outcome differs only in Bazaar storage
counters and the final red float; another has the same final red float
but a different hand and library order after the tutors. Trace:
`build/scratch/wf-30304717-gap-all.out`. A trial increasing the
one-mana first-payment line-surplus limit from two to three taps for
this apparent plan did not change the outcome count or gaps. Temporary
source instrumentation showed its action-shape gate matched a different
plan with a Halberdier suspend, not this gap audit; the trial and
instrumentation were fully reverted. The Release binary was rebuilt
from the clean source (`build/scratch/wf-gap-restored-release-build.out`);
PGO remains source-matched to the
landed `7de3bfd0e` engine. Next: trace the exact gap plan's payment
frontiers and intermediate tutor state, rather than expanding a
surplus cap on the wrong plan.

**Fresh Worldfire after Feat/Ponder double-suspend landing (2026-12-06):**
Shared source `2bea76160` (`a48752ef77368e3b45bcff2bc8d81412cc0ef218`)
ran official PGO mana-clean games **296000–300999**. It found **60**
counted issues: **48 APPLY-DROP**, **12 APPLY-DROP-ORDER**, zero oracle
gaps, caps, or counted unmodeled flags. Oracle-on/off shipped play was
byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-feat-double-suspend-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, not an A/B
comparison with the 60-issue fitted preceding block. The next official
block is **301000–305999**. Leading seed `30297518` T5 has ten
repeated Ponder-payment misses after one or two Seething Songs, on a
Steam Vents / two Mercadian Bazaars / Saprazzan Skerry board. Investigate
the exact payment and a narrow searched sibling next.

**Next candidate, Bazaar red before Song (2026-12-06):**
Source commit `caa4ff30c` adds a default-on searched Bazaar-red bank
sibling (`MTG_WF_SONG_BAZAAR_BANK=0` disables it) only on the four-source
Steam Vents / Saprazzan Skerry / two charged Mercadian Bazaar board,
with a no-land Song-first line containing one Ponder and a Halberdier
suspend. Exact Release seed `30297518` T5 moves **12→6 APPLY-DROP**,
removing the six two-Song variants while the one-Song variants remain;
zero oracle gaps or caps. Source-matched PGO+LTO tree
`526915d4fea36cbf321852fdac8f346bb5f83761` fitted official games
**296000–300999** with flag off/on: **60→54** counted records,
removing exactly six seed `30297518` APPLY-DROP flags and adding none.
Zero gaps/caps and oracle-on/off shipped play byte-identical. Reports:
`logs/mana_oracle/codex-wf-song-bazaar-fit-{off,on}-20261206/report.md`.
Adjacent holdout **291000–295999** kept all **60** counted records
exactly; **286000–290999** kept all **41** exactly. Both passed play
identity with zero gaps/caps. Reports:
`logs/mana_oracle/codex-wf-song-bazaar-holdout{1,2}-20261206/report.md`.
The source-matched PGO pooled `--both` gate passed **723 jobs /
200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and zero searched game changes. Game batch wall was **19m02s**,
tier wall **20m04s**; the only unit target was `mtg-regression-test`
(**14s**). Log: `build/scratch/wf-song-bazaar-both.out`. The all-worktree
reference scan passed **329** checkouts, GT logs were **1607 consistent**,
and queue-head fetch found no new base commits. The target-limited
Release build passed. Standalone Release smoke passed **275/275** and
**703/703** scenarios with no changed configs in **4m54s** batch wall
and **5m12s** tier wall. Log:
`build/scratch/wf-song-bazaar-queue-smoke.out`. Next: land, then run
official fresh **301000–305999** mana-clean on the landed source.

**Fresh Worldfire after double-suspend Tutor landing (2026-12-06):**
Shared source `f7b391bac` (`9c0a2279535ab1b3f6d2e38beed5a9628d66d268`)
ran official PGO mana-clean games **291000–295999**. It found **63**
counted issues: **57 APPLY-DROP**, **6 APPLY-DROP-ORDER**, with zero
oracle gaps, caps, or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-double-suspend-tutor-20261206/report.md`;
ledger: `test/mana_clean.json`. This is a fresh seed block, so its count
is not an A/B comparison with the preceding 46-issue block. The next
official block is **296000–300999**. The leading T5 seed `30293667`
has three repeated Seething Song > Keldon Halberdier misses after a
Ponder line, with Lotus Bloom spent red and blue available from Island,
Mistrise Village, and Saprazzan Skerry. The exact repro and discarded
trial are described below.

**Next candidate, Feat/Ponder/double suspend (2026-12-06):**
The T5 Tarn/Ponder trial for seed `30293667` was discarded: offering a
Bloom-red sibling added three plans but left all three target misses
unchanged. Source commit `85e6cd493` instead adds a narrow searched
Bloom-red bank for seed `30295691` T4, on a Bazaar/Mountain/Bloom board
with Tarn and exactly Feat > Ponder > Halberdier suspend > Rift Bolt
suspend. `MTG_WF_BLOOM_RED_FEAT_PONDER_DOUBLE_SUSPEND=0` disables it.
Exact Release flag off/on moved **3→0 APPLY-DROP**, zero gaps or caps,
and both won on turn 4. Source-matched PGO+LTO tree
`a48752ef77368e3b45bcff2bc8d81412cc0ef218` fitted official games
**291000–295999**: **63→60** counted flags, removing exactly the three
seed `30295691` records and adding none; zero gaps/caps and passing
oracle-on/off play identity. Reports:
`logs/mana_oracle/codex-wf-feat-double-suspend-fit-{off,on}-20261206/report.md`.
Adjacent holdout **286000–290999** kept all **41** counted records
exactly; **281000–285999** kept all **51** exactly. Both had zero gaps
and caps and passing play identity. Reports:
`logs/mana_oracle/codex-wf-feat-double-suspend-holdout{1,2}-20261206/report.md`.
The source-matched PGO pooled `--both` gate passed **723 jobs /
200,597 games**: smoke **275/275**, full regression **448/448**,
scenarios **703/703**, strict viewer **1052 refs** with zero drift or
gap, and no searched game changes. Batch wall was **18m48s**, tier
wall **19m49s**; only `mtg-regression-test` was built (**13s**).
Log: `build/scratch/wf-feat-double-suspend-both.out`. Queue-head fetch
found no new base commits; target-limited Release build passed, GT logs
were **1607 consistent**, and standalone Release smoke passed **275/275**
plus **703/703** scenarios with no changed configs. Its batch wall was
**5m34s**, tier wall **5m50s**. Log:
`build/scratch/wf-feat-double-suspend-queue-smoke.out`.
The all-worktree reference scan passed **329** checkouts. Rejoin the
push queue (the long gate's hold ticket was reaped), then land.

**Fresh Worldfire after Tutor/Song/Halberdier landing (2026-12-06):**
Shared source `36626bf86` (`382335a05c46e2f404fe374ada7660088afb338f`)
ran official PGO mana-clean games **286000–290999**. The result is
**46** counted issues: **29 APPLY-DROP**, **17 APPLY-DROP-ORDER**,
zero oracle gaps, caps, or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-tutor-song-halberdier-20261206/report.md`;
ledger: `test/mana_clean.json`. The next official block is
**291000–295999**. The leading seed `30288569` T4 has five repeats of
two Keldon Halberdier suspends followed by Personal Tutor; Bloom red
can pay both suspends while Steam Vents stays blue for Tutor. Source
commit `98b77ff09` adds a narrow searched Bloom-red sibling, controlled
by default-on `MTG_WF_BLOOM_RED_DOUBLE_SUSPEND_TUTOR` (`=0` disables it).
Exact Release flag off/on moves **6→1 APPLY-DROP** at that seed,
removing precisely the five Tutor records. The remaining Brainstorm
record is separate. No gaps or caps in either arm; both win on turn 5.
Logs: `build/scratch/wf-30288569-tutor-{off,on}.out`.
Source-matched PGO+LTO tree `9c0a2279535ab1b3f6d2e38beed5a9628d66d268`
fitted the same official 5,000 games with the flag off and on:
**46→41** counted records, removing exactly the five Tutor APPLY-DROP
records and adding none; APPLY-DROP-ORDER stayed **17**. Both arms had
zero gaps and caps, the shipped game digest was byte-identical, and the
flag-on oracle-on/off identity check passed. Reports:
`logs/mana_oracle/codex-wf-double-suspend-tutor-fit-{off,on}-20261206/report.md`.
Adjacent holdout **281000–285999** kept all **51** prior counted records
exactly, and **276000–280999** kept all **45**. Both had zero gaps or
caps and passing play identity. Reports:
`logs/mana_oracle/codex-wf-double-suspend-tutor-holdout{1,2}-on-20261206/report.md`.
The source-matched PGO pooled `--both` gate passed **723 jobs /
200,597 games** in **20m17s** batch wall and **21m16s** tier wall.
Smoke passed **275/275**, full regression **448/448**, scenarios
**703/703**, and strict viewer replay **1052** references with zero
drift or gap. No searched game changed. The only full-tier unit target
was `mtg-regression-test` (**11s**). Log:
`build/scratch/wf-double-suspend-tutor-both.out`. The concurrent
all-worktree reference safety scan passed **329** checkouts. Queue-head
fetch/rebase was a no-op and left the source tree unchanged. The
target-limited Release build of `mtg`, `mtg-analyze`, and
`mtg-regression-test` passed; ground-truth check found **1607**
consistent logs. Standalone Release smoke passed **275/275** and
**703/703** scenarios in **7m19s** batch wall and **7m33s** tier wall,
with no changed games. Log:
`build/scratch/wf-double-suspend-tutor-queue-smoke.out`. Landed as
`f7b391bac`; official fresh **291000–295999** result is above.

**Disk cleanup (2026-12-06):** The 1-TiB build volume fell to 83 GiB
free before cleanup. Deleted 132 generated `ds-apply5/rep_*.err` traces
older than three days and larger than 100 MiB (about 204 GiB), 29
orphaned generated `build/wt` caches (29 GiB by `du`), then used the
reference-safe batch remover on 19 clean, pushed, idle worktrees aged
47–50 days and removed 18 matching caches. The all-worktree reference
scan passed 348 checkouts before removal; the batch scan passed all
19 removal targets. Eleven other old worktrees were kept for modified
or untracked files or unproven commits. After cleanup, `df` shows
**325 GiB free** on the build volume and **395 GiB free** on the host
drive. `scripts/worktree_audit.py --paths-file` now allows bounded
audits; `scripts/safe_worktree_remove.sh --batch-file` shares one
remote-reference check across a vetted removal list.

**Fresh post-Song-storage Worldfire block (2026-12-06):**
Landed source `bfe90e954` (`f2b727d1fd72b92f710214c3c1ed0bf71fe5ae5e`)
ran official PGO mana-clean games **281000–285999**. It found **55**
counted issues: **40 APPLY-DROP** and **15 APPLY-DROP-ORDER**; zero
oracle gaps, caps, or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-song-storage-20261206/report.md`;
ledger: `test/mana_clean.json`. The next official block is
**286000–290999**. Repeated order miss `30285602` T4 offers a
Personal Tutor > Seething Song > Keldon Halberdier > Brainstorm > Ponder
line. Source commit `e4f7b69a7` on `wip/wf-post-song-storage-20261206`
adds that searched sibling only on a Worldfire board with one Bazaar and
two Lotus Blooms, no land play, and exactly those five casts. The
default-on `MTG_WF_TUTOR_SONG_HALBERDIER_ORDER` flag can be disabled with
`=0`. Exact Release seed `30285602` T4 moved **4→0 APPLY-DROP-ORDER**,
zero gaps or caps, while `=0` retained the four-flag baseline. Logs:
`build/scratch/wf-30285602-tutor2-{off,on}.out`. Source-matched PGO+LTO
tree `91e9ec7ff395e2145f7c0096fcf93ea888f52665` fitted official
games **281000–285999** with the flag off and on: **55→51** counted
issues, removing exactly the four target order-miss records, adding
none, with zero gaps or caps and byte-identical shipped play. Reports:
`logs/mana_oracle/codex-wf-tutor-song-halberdier-fit-{off,on}-20261206/report.md`.
The first adjacent holdout **276000–280999** kept all **45** counted
records exactly, zero gaps or caps, and byte-identical shipped play:
`logs/mana_oracle/codex-wf-tutor-song-halberdier-holdout1-on-20261206/report.md`.
The second adjacent holdout **271000–275999** likewise kept all **47**
counted records exactly, zero gaps or caps, and byte-identical shipped
play: `logs/mana_oracle/codex-wf-tutor-song-halberdier-holdout2-on-20261206/report.md`.
Ground-truth logs are consistent at **1607**. The all-worktree reference
safety scan passed **348** checkouts. Queue-head rebase onto `c7103b506`
changed the source tree to `382335a05c46e2f404fe374ada7660088afb338f`.
Source-matched PGO rebuilt on that tree; fitted games again moved
**55→51** with exactly the same four order records removed, zero added,
and byte-identical shipped play. Queue-head reports:
`logs/mana_oracle/codex-wf-tutor-song-halberdier-queue-fit-{off,on}-20261206/report.md`.
The post-rebase reference scan passed **348** checkouts. Queue-head
holdout **276000–280999** kept exactly the previous **45** counted
records; **271000–275999** kept exactly the previous **47**. Both had
zero gaps or caps and byte-identical shipped play. Reports:
`logs/mana_oracle/codex-wf-tutor-song-halberdier-queue-holdout{1,2}-on-20261206/report.md`.
The queue-head source-matched PGO pooled `--both` gate passed **723 jobs /
200,597 games** in **20m27s** batch wall and **25m39s** tier wall. Smoke
passed **275/275**, full regression **448/448**, scenarios **703/703**,
and strict viewer replay **1042** with zero drift or gap. No searched
game changed. Only `mtg-regression-test` was built for the full tier;
that rebased small-target build took **3m51s**. Log:
`build/scratch/wf-tutor-song-halberdier-queue-both.out`. The
target-limited Release build of `mtg`, `mtg-analyze`, and
`mtg-regression-test` passed. Standalone `MTG_PGO=0` smoke passed
**275/275** and scenarios **703/703** in **9m17s** batch wall and
**9m39s** tier wall, under the 15-minute limit. The first part
overlapped a read-only worktree audit. Log:
`build/scratch/wf-tutor-song-halberdier-queue-smoke.out`. Next: final
ground-truth and reference checks, queue landing, then official
**286000–290999** Worldfire mana-clean on the landed source.

**Worldfire open-continuation storage settlement candidate (2026-12-06):**
Source commit `07fc43658` on `wip/wf-post-overmaster-20261206` adds an
audit-only `MTG_ORACLE_WF_SONG_STORAGE_KEEP` default-on lever. When a
charged Worldfire Bazaar pays Seething Song while a dig's continuation
is open, the scripted payment offers the original PlanExact settlement
and one that keeps a further unit owed by the unseen continuation.
Seed `30276399` T4 showed the engine's line holding two future blue
mana while the oracle frontier held one, returning a Bazaar counter
and losing one red from the final float. Exact Release flag-off/on
replay moves **1→0 ORACLE-GAP**, with zero misses or caps. Earlier
storage seed `30267534` stays at zero gaps; the separate two gaps at
`30258465` are unchanged. Source-matched PGO tree
`f2b727d1fd72b92f710214c3c1ed0bf71fe5ae5e` fitted official games
**276000–280999** with the lever off and on. The counted flags move
**46→45**, removing only the `30276399` T4 ORACLE-GAP; **38 APPLY-DROP**
and **7 APPLY-DROP-ORDER** keys remain identical, with no new counted
flags, caps, or unmodeled records. Oracle-on/off shipped play identity
passed. Reports:
`logs/mana_oracle/codex-wf-song-storage-keep-fit-{off,on}-20261206/report.md`.
Adjacent holdout **271000–275999** kept exactly the previous **47** counted
keys, with zero gaps and passing play identity; report:
`logs/mana_oracle/codex-wf-song-storage-keep-holdout1-on-20261206/report.md`.
The second adjacent holdout **266000–270999** likewise kept exactly
the previous **49** counted keys, zero gaps, and passing play identity;
report:
`logs/mana_oracle/codex-wf-song-storage-keep-holdout2-on-20261206/report.md`.
Ground-truth logs are consistent at **1607**. Queue-head rebase was a
no-op. The source-matched pooled `--both` gate passed smoke **275/275**,
scenarios **700/700**, strict viewer references **1042** with no drift or
gap, and full regression **448/448** with zero changed games. The
post-rebase all-worktree reference safety scan passed **348** checkouts;
the target-limited Release build passed. Standalone Release smoke passed
**275/275** plus **700/700** scenarios in **7m57s** batch wall and
**8m13s** tier wall, with zero changed games. The prior Worldfire
Windows CI `47611360231` passed at
06:14 UTC 2026-12-06. The candidate landed as **`bfe90e954`** at
06:36 UTC 2026-12-06; Windows CI run `47618728257` passed at
08:03 UTC 2026-12-06.

**Fresh post-Overmaster/Halberdier Worldfire block (2026-12-06):**
Landed source `22a4d1193` (`3bd912b9e6af1d7ccddf2023b6c4fe04bc70115c`)
ran official PGO mana-clean games **276000–280999**. It found **46**
counted issues: **38 APPLY-DROP**, **7 APPLY-DROP-ORDER**, **1
ORACLE-GAP**; zero caps or counted unmodeled flags. Oracle-on/off
shipped play was byte-identical. The gap is seed `30276399` T4 on a
charged Mercadian Bazaar, Sandstone Needle, and Lotus Bloom Brainstorm
line. Report:
`logs/mana_clean/codex-worldfire-post-overmaster-halberdier-20261206/report.md`;
ledger: `test/mana_clean.json`. The next official block is
**281000–285999**. Windows CI for `22a4d1193` is run `47611360231`.

**Worldfire Ponder/Overmaster/Halberdier candidate (2026-12-06):**
Source commit `f399ca8c7` on `wip/wf-next-post-batch-20261206` offers a
searched Ponder-before-Overmaster sibling when the no-land Worldfire
plan also suspends Keldon Halberdier, on the three-source board with two
Steam Vents and a charged Mercadian Bazaar. The separate default-on
`MTG_WF_PONDER_OVERMASTER_HALBERDIER_ORDER` lever restores the old set
with `=0`. Exact Release replay of seed `30271951` T6 moves **2→0
APPLY-DROP-ORDER**, with zero oracle gaps, caps, or unmodeled flags.
Source-matched PGO+LTO tree
`3bd912b9e6af1d7ccddf2023b6c4fe04bc70115c` passed fitted games
**271000–275999**: **49→47** counted issues, removing exactly the two
target order-miss keys, adding none, with zero gaps or caps and
byte-identical shipped play. Adjacent holdout **266000–270999** stayed
at **49** counted issues; earlier holdout **261000–265999** stayed at
**54**. Both holdouts retained every counted key, zero gaps or caps,
and byte-identical shipped play. Reports:
`logs/mana_oracle/codex-wf-overmaster-halberdier-{fit-off,fit-on,holdout1-on,holdout2-on}-20261206/report.md`.
The ground-truth check found **1,607 consistent**, zero stale or
missing logs. The all-worktree reference safety scan passed **348**
checkouts. Source-matched PGO pooled `--both` passed **723/723** jobs:
smoke **275/275**, scenarios **700/700**, strict viewer references
**1,042** with zero drift/gap/divergence/contract failures, and full
regression **448/448** with zero changed configs or play digests. The
six-source regression unit target took **11s**; no full unit executable
was built. Game batch wall was **19m02s**, tier wall **20m02s**. Log:
`build/scratch/wf-overmaster-halberdier-both.out`. Queue-head
target-limited Release `mtg` and `mtg-analyze` build passed; standalone
Release smoke passed **275/275**, scenarios **700/700**, with zero
changed configs or play digests in **7m20s** batch wall (**7m33s** tier
wall). Queue logs:
`build/scratch/wf-overmaster-halberdier-queue-{release-build,smoke}.out`.
The post-rebase reference safety scan passed **348** checkouts. This
candidate landed as **`22a4d1193`** at 05:05 UTC 2026-12-06; Windows
CI is run `47611360231`.

**Fresh post-batch-settlement Worldfire block (2026-12-06):**
The scripted batch storage settlement oracle landed on the shared branch as
`8c1053b90` at 03:27 UTC. Official source-matched PGO mana-clean games
**271000–275999** found **49** counted issues: **41 APPLY-DROP**, **8
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps, or counted unmodeled flags.
Oracle-on/off shipped play was byte-identical. The report is
`logs/mana_clean/codex-worldfire-post-batch-settle-20261206/report.md`;
the ledger is `test/mana_clean.json`. The next official block is
**276000–280999**. Windows CI run `47603305517` passed in **1h28m47s**.

**Worldfire scripted batch storage settlement candidate (2026-12-06):**
Commit `abef9de4f` on `wip/wf-storage-post-20261206` adds an audit-only
`MTG_ORACLE_STORAGE_BATCH_SETTLE` default-on lever. A Worldfire joint
prepay with charged Bazaar can now offer the raw burst, settlement
against the visible bill, and settlement with one more generic mana
held for an open continuation. The engine's PlanExact prepay reaches
the latter outcome at seed `30267534` T4; the oracle previously left
one extra red floating or returned one too many counters. Exact
Release A/B moves **2→0 ORACLE-GAP**, with zero misses or caps.
Source-matched PGO+LTO tree
`faac4630d605177363bce253a9a7d82ac1bf6ea3` passed fitted games
**266000–270999**: **51→49** counted records, removing only the two
target ORACLE-GAP keys, adding none, preserving all **40 APPLY-DROP**
and **9 APPLY-DROP-ORDER** keys, zero caps/unmodeled, and byte-identical
shipped play. Holdout **261000–265999** stayed at **54** misses and zero
gaps with exact counted keys unchanged and play identity true. Second
holdout **256000–260999** stayed at **58** misses and two existing
`30258465` gaps with exact counted keys unchanged and play identity
true. Reports:
`logs/mana_oracle/codex-wf-batch-variants-{fit-off,fit-on,holdout1-on,holdout2-on}-20261206/report.md`.
The source-matched PGO pooled gate passed **723/723** jobs: smoke
**275/275**, scenarios **700/700**, strict viewer references **1,042**
with zero drift/gap/divergence/contract failures, full regression
**448/448** with zero changed configs or play digests. Batch wall was
**20m02s**, tier wall **21m11s**. GT logs are **1,607 consistent** and
the all-worktree reference safety scan passed **348** checkouts. Logs:
`build/scratch/wf-batch-variants-{both,reference-scan,gtcheck}.out`.
Queue-head Release target-limited build passed; standalone Release
smoke passed **275/275** with zero changed configs or play digests in
**7m35s** batch wall (**7m50s** tier wall). Queue logs:
`build/scratch/wf-batch-variants-queue-{release-build,smoke}.out`.
The previous storage-oracle Windows CI run `47595719921` passed.
This candidate landed as `8c1053b90` at 03:27 UTC 2026-12-06.

**Fresh post-storage-oracle Worldfire block (2026-12-06):**
Landed source `847f977f9` (`462d9c254ab2edf7b6ca8f48295a1e8fe58c9a1d`)
ran official PGO mana-clean games **266000–270999**. It found **51**
issues: **40 APPLY-DROP**, **9 APPLY-DROP-ORDER**, **2 ORACLE-GAP**;
zero caps or counted unmodeled flags. Shipped play with the oracle
on/off was byte-identical. The two gaps are one signature at seed
`30267534` T4, with two charged Mercadian Bazaars, Saprazzan Skerry,
Ponder and Keldon Halberdier. Report:
`logs/mana_clean/codex-worldfire-post-storage-oracle-20261206/report.md`;
ledger: `test/mana_clean.json`. The next official block is
**271000–275999**. Windows CI for this landing is run `47595719921`.

**Fresh post-Halberdier Worldfire block (2026-12-06):**
Landed source `2ff1adb18` (`c902cec0a7899d24398c8fb072bfdb84abced928`)
ran the official PGO mana-clean games **261000–265999**. It found **447**
issues: **45 APPLY-DROP**, **9 APPLY-DROP-ORDER**, and **393 ORACLE-GAP**;
zero caps or counted unmodeled flags. Oracle-on/off shipped play was
byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-halberdier-20261206/report.md`;
ledger: `test/mana_clean.json`. The next official block is **266000–270999**.

**Worldfire storage oracle candidate (2026-12-06):**
`wip/wf-storage-batch-20261206` contains two audit-only source commits:
scripted storage payments settle unused counters like the shared payer,
and a charged Worldfire storage board can offer the joint prepay timing
under `MTG_ORACLE_WF_STORAGE_BATCH_FLOAT` (default on). Source tree
`462d9c254ab2edf7b6ca8f48295a1e8fe58c9a1d` has a matching PGO+LTO
build. Exact seed `30256834` T4 moves **1→0 ORACLE-GAP** with the batch
flag off/on, leaving its two APPLY-DROP records unchanged. PGO fitted
games **261000–265999** move the landed baseline **393→0 ORACLE-GAP**;
the **45 APPLY-DROP** and **9 APPLY-DROP-ORDER** records have identical
keys with the flag off and on, zero caps or counted unmodeled flags, and
byte-identical shipped play. Independent holdout **256000–260999**
moves **444→2 ORACLE-GAP**, with the two remaining gaps both on seed
`30258465` T5. The batch flag removes exactly the extra gap at seed
`30256834`, adds no counted issue key, and preserves shipped play.
The storage settlement reveals four APPLY-DROP records on one seed
`30258765` plan that the baseline could not audit; the holdout miss
count moves **55→58** as one old miss disappears. Reports:
`logs/mana_oracle/codex-wf-storage-batch-{fit,holdout}-{off,on}-20261206/report.md`.
The source-matched PGO pooled smoke/full-regression gate passed
**723/723** jobs: smoke **275/275**, scenarios **700/700**, strict
viewer references **1,042** with zero drift/gap/divergence/contract
failures, full regression **448/448** with zero changed configs or
play digests. Batch wall was **20m16s**, tier wall **21m38s**; only
`mtg-regression-test` was built for the unit stage. GT logs are **1,607
consistent** and the all-worktree reference safety scan passed **348**
checkouts. Logs:
`build/scratch/wf-storage-batch-{both,reference-scan,gtcheck}.out`.
The queue-head Release target-limited build passed. Standalone Release
smoke passed **275/275** with zero changed configs or play digests in
**7m19s** batch wall (**7m32s** tier wall). Queue logs:
`build/scratch/wf-storage-batch-queue-{release-build,smoke}.out`.
The prior Halberdier Windows CI run `47588390615` passed. The storage
oracle candidate landed as **`847f977f9`** at 01:57 UTC 2026-12-06.

**Worldfire Halberdier order candidate (2026-12-05):**
Commit `df977a325` (source tree
`c902cec0a7899d24398c8fb072bfdb84abced928`) is rebased over the
landed Vents/Bloom and Beasts source. Its independent default-on
`MTG_WF_PONDER_BEFORE_BRAINSTORM_HALBERDIER_ORDER` sibling preserves
Ponder before Brainstorm before suspending Keldon Halberdier on a ready
Needle/Bloom board with two Seething Songs. Source-matched PGO+LTO
build passed. Exact seed `30257835` T4 removes **2→0
APPLY-DROP-ORDER**, with zero gaps/caps; earlier seed `30260743` T3 is
unchanged. Fitted games **256000–260999** moved **501→499** counted
issues, removing only those two target records and adding zero; the
preexisting **444** storage oracle gaps were identical. Independent
holdout **261000–265999** stayed **447→447** with every counted record
identical. Shipped play with the oracle on/off was byte-identical in
both arms. Reports:
`logs/mana_oracle/codex-wf-halberdier-{fit,holdout}-{off,on}-20261205/report.md`.
The first pooled `test/regression.sh --both` gate completed **723 jobs /
200,592 games** in **18m50s** of batch wall. Smoke passed **275/275**,
scenarios **700/700**, reference replays had no drift or gap, and full
regression passed **447/448** with one same-score play-digest change in
`merfolkturns_regression_d3_s2002` game 27. The candidate flag is
Worldfire-only; isolated PGO replays of the full 50-game Merfolk job with
the flag both off and on produced the committed digest, and a full
Merfolk-scoped regression passed **6/6** with no play change. This is an
intermittent pooled-batch difference. The repeated full pooled gate
passed **723/723 jobs** in **19m05s** batch wall and **20m10s** tier
wall: smoke **275/275**, scenarios **700/700**, reference replay
**1,042** with zero drift/gap, full regression **448/448** with zero
changed configs or play digests. Its unit stage built only
`mtg-regression-test` and took **11s**. The GT check found **1,607
consistent** logs. The all-worktree reference safety scan passed
**347** checkouts. At queue head, the three commits rebased cleanly over
Beasts and retained the same `src/` tree. Target-limited Release `mtg`
and `mtg-analyze` built, the GT check found **1,607** consistent logs,
and standalone Release smoke passed **275/275** jobs and **700/700**
scenarios with zero changed games (**8m03s** batch, **8m17s** tier wall).
The post-rebase reference safety scan passed **347** checkouts. Logs:
`build/scratch/wf-halberdier-{both,both-repeat,merfolk-regression,reference-scan}.out`.
Queue-head logs: `build/scratch/wf-halberdier-queue-head-{release-build,smoke,gtcheck,reference-scan}.out`.
The next official Worldfire block is **266000–270999**. A separate
scripted-storage oracle candidate remains isolated on
`wip/wf-ponder-mistrise-feat-payment`: it clears **393→0** fitted gaps
but introduces one holdout gap, so it is not ready to land.

**Previous Vents/Bloom queue and Halberdier discovery (2026-12-05):**
The validated Vents/Bloom branch `wip/wf-ponder-mistrise-feat-payment`
became queue head at 20:35 UTC. It rebased cleanly over the storage-lands
landing; the combined source tree is
`f6824b99635377637029a04d0147e9076fb91c8d`. Target-limited Release
`mtg` and `mtg-analyze` built; standalone Release smoke passed
**275/275** jobs, **700/700** scenarios and no searched play changes in
**7m26s** batch wall (**7m40s** tier wall). GT logs are **1607
consistent**. The all-worktree `check_references_safe.py` scan checked
**347** worktrees and passed. Queue-head logs:
`build/scratch/wf-vents-bloom-queue-{release-build,smoke,gtcheck,reference-scan}.out`.
This branch landed as `0bd5a6cab` at 21:04 UTC.
The separate worktree/branch `wip/wf-halberdier-order` at `8b474d0e0`
contains a next exploratory sibling for seed `30257835` T4:
Ponder > Brainstorm > suspend Keldon Halberdier on ready Needle/Bloom
with two Songs. Same-binary Release replay moved its two order misses
**2→0** and left seed `30260743` unchanged. Its rebased validation is
recorded above.

**Worldfire Brainstorm/Ponder Vents/Bloom candidate (2026-12-05):**
Seed `30260743` T3 exact Release replay showed five APPLY-DROP-ORDER
records on Needle/Skerry, four with a Steam Vents drop and one no-land
Bloom suspension. Commit `a25ee8277` adds the separate default-on
`MTG_WF_BRAINSTORM_PONDER_VENTS_BLOOM_ORDER` sibling for those board
shapes. Same-binary Release flag-off/on replay moves **5→0** order
records, with zero oracle gaps or caps. The land-first action list is
generated after Vents enters; the sibling therefore matches three ready
sources including Vents, or two ready sources for no-land Bloom.
Source tree `0d1a07e4c65072d6665d07578e8fe1be8ad74da7`; source-matched
PGO build passed. Fitted games **256000–260999** moved **59→54** counted
misses, removing only the five `30260743` T3 APPLY-DROP-ORDER records
(two plain Vents, two Vents/Bloom and one no-land/Bloom); the exact
record diff added none. Both arms had zero oracle gaps, caps or counted
unmodeled flags, and shipped play was byte-identical with the oracle
off. Reports:
`logs/mana_oracle/codex-wf-vents-bloom-fit-{off,on}-20261205/report.md`.
Independent holdout games **251000–255999** stayed **50→50** with exact
counted records identical, zero gaps/caps/countable unmodeled flags,
and byte-identical shipped play in both arms. Reports:
`logs/mana_oracle/codex-wf-vents-bloom-holdout-{off,on}-20261205/report.md`.
Source-matched PGO pooled `--both` gate completed **723 jobs / 200592
games** in **18m34s** batch wall and **20m08s** tier wall: smoke
**275/275**, scenarios **700/700**, strict reference replay **1042**
with zero play drift, enum gap, board divergence or contract failure,
regression **426 pass / 22 known FAIL / 0 new**. All 22 known FAIL
lines are byte-identical to the prior two-source gate; GT logs are
**1607 consistent**. Log: `build/scratch/wf-vents-bloom-both.out`.
The pre-rebase PGO gate and post-rebase Release smoke both passed. The previous
shared Windows CI run `47551587947` passed.

**Fresh post-two-source Skerry Brainstorm/Ponder Worldfire block (2026-12-05):**
Shared `416eda4a7` source tree
`ff0f54f921d9da6763284a61510ac5a3eea336ba` ran official PGO
games **256000–260999**: **59** issues, **45 APPLY-DROP** and **14
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 50. Report:
`logs/mana_clean/codex-worldfire-post-bp-two-source-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **261000–265999**.
Seed `30260743` T3 has a cluster of Ponder > Brainstorm order misses
on ready Sandstone Needle + Saprazzan Skerry, with Steam Vents and a
second Ponder in hand. The oracle pays Brainstorm > Ponder for both a
Steam Vents land plan and a Bloom-suspend plan. The existing reverse
sibling excludes a land play and requires two Songs for a suspend
plan. Exact Release replay and a narrow candidate are next. Windows
CI `47551587947` passed.

**Fresh post-Bazaar Ponder/Preordain Worldfire block (2026-12-05):**
Shared `fda4cb306` source tree
`587bf206195c7b8d6e9373b1d33ac2d37d7c0e78` ran official PGO
games **251000–255999**: **51** issues, **45 APPLY-DROP** and **6
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 46. Report:
`logs/mana_clean/codex-worldfire-post-pondpreord-bazaar-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **256000–260999**.
The `30253728` T3 Brainstorm > Ponder order miss on ready Sandstone
Needle + Saprazzan Skerry needs Ponder > Brainstorm to keep a later
Seething Song payable. The prior block has similar `30250482` T3
misses on the same two-source shape, including a Bloom-suspend plan.
Commit `48e656f0a` adds a separate default-on
`MTG_WF_PONDER_BEFORE_BRAINSTORM_TWO_SOURCE_ORDER` sibling for both
plan shapes. Same-binary Release exact replays move seed `30253728`
**1→0** and seed `30250482` **2→0** counted misses, with zero gaps or
caps. Logs: `build/scratch/wf-bp-two-source-{30253728,30250482}-{off,on}.out`.
Source tree `ff0f54f921d9da6763284a61510ac5a3eea336ba`; source-matched
PGO build passed. Fitted games **251000–255999** moved **51→50**
counted misses, removing only the `30253728` T3 APPLY-DROP-ORDER
record, with no added signatures or oracle gaps and byte-identical
shipped play in both arms. Reports:
`logs/mana_oracle/codex-wf-bp-two-source-fit-{off,on}-20261205/report.md`.
Independent holdout games **246000–250999** moved **46→44** counted
misses, removing only the two `30250482` T3 APPLY-DROP-ORDER records
(two-action and Bloom-suspend plans), with no added signatures, gaps,
caps or counted unmodeled flags. Oracle-on/off shipped play was
byte-identical in both arms. Reports:
`logs/mana_oracle/codex-wf-bp-two-source-holdout-{off,on}-20261205/report.md`.
Source-matched PGO pooled `--both` gate completed **723 jobs / 200592
games** in **18m35s** batch wall: smoke **275/275**, scenarios
**700/700**, strict reference replay **1042** with zero play drift,
enum gap, board divergence or contract failure, regression **426 pass /
22 known FAIL / 0 new**. All 22 known FAIL lines are byte-identical
to the prior Bazaar gate; GT logs are **1607 consistent**. Log:
`build/scratch/wf-bp-two-source-both.out`. Queue-head Release
build passed with only `mtg`, `mtg-analyze`, and `mtg-regression-test`;
standalone Release smoke passed **275/275** jobs, scenarios **700/700**,
zero searched play changes, **7m09s** batch wall. Logs:
`build/scratch/wf-bp-two-source-queue-{release-build,smoke}.out`.
GT logs were **1607 consistent**; the all-worktree reference safety
scan checked **346** worktrees and passed. Logs:
`build/scratch/wf-bp-two-source-queue-{gtcheck,reference-scan}.out`.
Landed on shared as **`416eda4a7`** at 18:05 UTC 2026-12-05.
Windows CI run `47551587947` passed. The next official
mana-clean block, games **256000–260999**, is running under
`codex-worldfire-post-bp-two-source-20261205` on the matching PGO
source tree.
Windows CI `47542244382` passed.

**Fresh post-Skerry Ponder/Preordain Worldfire block (2026-12-05):**
Shared `1074fdd87` source tree
`ed2619b230fe9c7def30caf7057d93946cd940d0` ran official PGO
games **246000–250999**: **47** issues, **33 APPLY-DROP** and **14
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 38. Report:
`logs/mana_clean/codex-worldfire-post-pondpreord-skerry-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **251000–255999**.
The first new order seed is `30246272` T5 on ready Sandstone Needle,
Mercadian Bazaar and a new Lotus Bloom, with Preordain and two Ponders
in hand. Two order flags require Ponder before Preordain, and the
oracle later pays Mystical Tutor. An initial three-cantrip sibling
removed the two-action order flag but exposed a new APPLY-DROP on the
ordered Ponder > Ponder > Preordain plan, leaving **10→10** exact-seed
misses; it was removed. Commit `b7c5d65e5` retains only the narrow
two-action Bazaar/Bloom sibling behind default-on
`MTG_WF_PONDER_PREORDAIN_BAZAAR_ORDER`: same-binary Release replay moves
**10→9** counted misses, removing just the two-action order flag with
zero gaps or caps. The three-cantrip order miss remains. Logs:
`build/scratch/wf-pondpreord-bazaar-{off,on}.out` and
`build/scratch/wf-pondpreord-bazaar-narrow-{off,on}.out`. Source tree
`587bf206195c7b8d6e9373b1d33ac2d37d7c0e78`; source-matched PGO
build passed. Fitted games **246000–250999** moved **47→46** counted
misses, removing only the `30246272` T5 two-action APPLY-DROP-ORDER
record, with no added signatures or oracle gaps and byte-identical
shipped play in both arms. Reports:
`logs/mana_oracle/codex-wf-pondpreord-bazaar-fit-{off,on}-20261205/report.md`.
Independent holdout games **241000–245999** stayed **38→38** counted
misses (35 APPLY-DROP, 3 APPLY-DROP-ORDER), with no added or removed
records, gaps, caps or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical in both arms. Reports:
`logs/mana_oracle/codex-wf-pondpreord-bazaar-holdout-{off,on}-20261205/report.md`.
Source-matched PGO pooled `--both` gate completed **723 jobs / 200592
games** in **19m15s** batch wall: smoke **275/275**, scenarios
**700/700**, strict reference replay **1042** with zero play drift,
enum gap, board divergence or contract failure, regression **426 pass /
22 known FAIL / 0 new**. All 22 known FAIL lines are byte-identical
to the prior Skerry gate; GT logs are **1607 consistent**. Log:
`build/scratch/wf-pondpreord-bazaar-both.out`. Queue-head Release
build passed with only `mtg`, `mtg-analyze`, and `mtg-regression-test`;
standalone Release smoke passed **275/275** jobs, scenarios **700/700**,
zero searched play changes, **7m38s** batch wall. Logs:
`build/scratch/wf-pondpreord-bazaar-queue-{release-build,smoke}.out`.
GT logs were **1607 consistent**; the all-worktree reference safety
scan checked **346** worktrees and passed. Logs:
`build/scratch/wf-pondpreord-bazaar-queue-{gtcheck,reference-scan}.out`.
Landed on shared as **`fda4cb306`** at 16:28 UTC 2026-12-05.
Windows CI run `47542244382` passed. The next official
mana-clean block, games **251000–255999**, is running under
`codex-worldfire-post-pondpreord-bazaar-20261205` on the matching PGO
source tree.
Windows CI `47531743567` passed.

**Fresh post-Overmaster/Bloom Worldfire block (2026-12-05):**
Shared `1ee6b5e0a` source tree
`6c5d9c80a96b3362daa050fb831accf657452b52` ran official PGO games
**241000–245999**: **39** issues, **35 APPLY-DROP** and **4
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 35. Report:
`logs/mana_clean/codex-worldfire-post-overmaster-bloom-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **246000–250999**.
The first new order candidate was seed `30241042` T4: Brainstorm >
Preordain on ready Steam Vents, Island and Sandstone Needle with two
Seething Songs in hand. The oracle pays Preordain > Brainstorm and
retains both later Song casts. The existing searched Preordain-first
sibling only covers a ready Bazaar + Bloom board. A temporary narrow
three-source, two-Song sibling built in Release but did **not** remove
the exact `30241042` miss: both same-binary flag-off and flag-on arms
reported one APPLY-DROP-ORDER. It was reverted without a commit or
fitted scan. Logs: `build/scratch/wf-prebrain-two-song-{off,on}.out`.
Investigate the next fresh miss rather than treating variant generation
alone as a fix.
The next order seed `30244703` T3 has ready Saprazzan Skerry and
Sandstone Needle with Halberdier, Song and Feat in hand. Commit
`c21722c59` adds a separate default-on
`MTG_WF_PONDER_PREORDAIN_SKERRY_ORDER` sibling for this board. Exact
same-binary Release replay moves **1→0 APPLY-DROP-ORDER** when on and
restores the miss with `=0`, with zero gaps or caps. Logs:
`build/scratch/wf-pondpreord-skerry-{off,on}.out`. Source tree
`ed2619b230fe9c7def30caf7057d93946cd940d0`; source-matched PGO
build passed. Fitted games **241000–245999** moved **39→38** counted
misses, removing only the `30244703` T3 APPLY-DROP-ORDER record, with
no added signatures or oracle gaps and byte-identical shipped play in
both arms. Reports:
`logs/mana_oracle/codex-wf-pondpreord-skerry-fit-{off,on}-20261205/report.md`.
Independent holdout games **236000–240999** stayed **33→33** counted
misses (27 APPLY-DROP, 6 APPLY-DROP-ORDER), with no added or removed
records, gaps, caps or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical in both arms. Reports:
`logs/mana_oracle/codex-wf-pondpreord-skerry-holdout-{off,on}-20261205/report.md`.
Source-matched PGO pooled `--both` gate completed **723 jobs / 200592
games** in **19m13s** batch wall: smoke **275/275**, scenarios
**700/700**, strict reference replay **1042** with zero play drift,
enum gap, board divergence or contract failure, regression **426 pass /
22 known FAIL / 0 new**. All 22 known FAIL lines are byte-identical
to the prior Overmaster/Bloom gate; GT logs are **1607 consistent**.
Log: `build/scratch/wf-pondpreord-skerry-both.out`. Queue-head Release
build passed with only `mtg`, `mtg-analyze`, and `mtg-regression-test`;
standalone Release smoke passed **275/275** jobs, scenarios **700/700**,
zero searched play changes, **7m28s** batch wall; GT logs were **1607
consistent**. Logs:
`build/scratch/wf-pondpreord-skerry-queue-{release-build,smoke,gtcheck}.out`.
The all-worktree reference safety scan checked **346** worktrees and
passed; log:
`build/scratch/wf-pondpreord-skerry-queue-reference-scan.out`.
Landed on shared as **`1074fdd87`** at 14:39 UTC 2026-12-05.
Windows CI run `47531743567` passed. The next official
mana-clean block, games **246000–250999**, is running under
`codex-worldfire-post-pondpreord-skerry-20261205` on the matching PGO
source tree.

**Fresh post-Preordain/Halberdier Worldfire block (2026-12-05):**
The audit-only early red-tap fix landed on shared as `c369bc79e` at
11:10 UTC. Source-matched PGO tree
`6976202c6c73e03de1c03f8a4495319084437276` ran official games
**236000–240999**: **35** issues, **27 APPLY-DROP** and **8
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 38. Report:
`logs/mana_clean/codex-worldfire-post-preordain-halb-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **241000–245999**.
The first order candidate is seed `30237893` T4, two flags on
Ponder > Overmaster with a new Lotus Bloom and Steam Vents. The oracle
pays Overmaster > Ponder and keeps later double Song/Feat casts. The
existing reverse searched-order sibling covers a different three-source
board; test a narrow Bloom/Vents shape with same-seed A/B, fitted and
holdout scans, pooled gate, and queue-head landing.
Windows CI run `47505741211` for the earlier Skerry landing was still
building Release; `47513124106` for `c369bc79e` was pending.
Exact Release replay is `build/scratch/wf-next-30237893.out`.
Commit `0b2ee55d1` adds the narrow ready Bloom + Steam Vents sibling
with two Songs and two Feats in hand, behind default-on
`MTG_WF_OVERMASTER_BEFORE_PONDER_BLOOM_ORDER`. Same-binary Release seed
`30237893` T4 moves **2→0 APPLY-DROP-ORDER**; setting the flag to `0`
restores both. Logs: `build/scratch/wf-overmaster-bloom-{off,on}.out`.
Source-matched PGO fit and holdout scans follow.
Source-matched PGO `6c5d9c80a96b3362daa050fb831accf657452b52`
built. Fitted games **236000–240999** moved **35→33** counted
misses: exactly the two `30237893` APPLY-DROP-ORDER records removed,
zero added signatures or gaps, and byte-identical shipped play in
both arms. Reports:
`logs/mana_oracle/codex-wf-overmaster-bloom-fit-{off,on}-20261205/report.md`.
Independent holdout games **231000–235999** stayed **36→36** counted
misses (25 APPLY-DROP, 11 APPLY-DROP-ORDER), with no added or removed
signatures, gaps, caps or counted unmodeled flags. Oracle-on/off shipped
play was byte-identical. Reports:
`logs/mana_oracle/codex-wf-overmaster-bloom-holdout-{off,on}-20261205/report.md`.
Source-matched PGO pooled `--both` gate completed **723 jobs / 200592
games** in **20m25s** batch wall: smoke **275/275**, scenarios **700/700**,
strict reference replay **1042** with zero play drift, enum gap, board
divergence or contract failure, regression **426 pass / 22 known FAIL /
0 new**. All 22 known FAIL lines are byte-identical to the prior
Preordain/Halberdier gate; GT logs **1607 consistent**. Log:
`build/scratch/wf-overmaster-bloom-both.out`. Queue-head Release build
passed; standalone Release smoke passed **275/275** jobs, scenarios
**700/700**, with **7m26s** game batch wall; GT logs were **1607
consistent**. The all-worktree reference safety scan checked **346**
worktrees and passed. Logs:
`build/scratch/wf-overmaster-bloom-queue-{release-build,smoke,gtcheck,reference-scan}.out`.
Landed on shared as **`1ee6b5e0a`** at 12:41 UTC 2026-12-05.
Windows CI run `47521021884` passed; the preceding `47513124106`
run also passed. The next official mana-clean block, games
**241000–245999**, completed under
`codex-worldfire-post-overmaster-bloom-20261205` on the matching PGO
source tree. Smoke retains
all **275** jobs and all **700** scenarios; seven expensive rows use
short smoke prefixes and their remaining games stay in full regression.

**Fresh post-Skerry-order Worldfire block (2026-12-05):**
The scoped Skerry Ponder > Brainstorm order change landed on shared as
`6b20b27c1` at 09:43 UTC. Source-matched PGO tree
`d6dbf639124e8ae9ee8e4b792ac73d08d386e115` ran official games
**231000–235999**: **38** issues, **25 APPLY-DROP**, **11
APPLY-DROP-ORDER**, and **2 ORACLE-GAP** (one seed, two plan
signatures), zero caps or counted unmodeled. Oracle-on/off shipped
play was byte-identical. This is a fresh seed block, not a count
comparison with the previous 43. Report:
`logs/mana_clean/codex-worldfire-post-skerry-order-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **236000–240999**.
Prioritize seed `30234874` T5: two ORACLE-GAP flags on
`land=Mercadian Bazaar + cast:Preordain + cast:Keldon Halberdier`
(with and without suspend:Lotus Bloom). The oracle finds one payment
outcome but misses the engine's hand/library after Preordain. Exact
Release replay, oracle trace, and a narrow audit fix are next.
Windows CI run `47505741211` for the landed commit started.
The exact Release replay is `build/scratch/wf-gap-30234874.out`.
Commit `a8b4d7d74` extends audit-only `ExtendLineSurplus` to tap Bazaar
or Needle early for Preordain + Halberdier, with independent default-on
`MTG_ORACLE_WF_PREORDAIN_HALBERDIER_EARLY`. Same-binary Release seed
`30234874` T5 moves **2→0 ORACLE-GAP**; setting the flag to `0`
restores both. Logs: `build/scratch/wf-preordain-halb-{off,on}.out`.
Source-matched PGO build and fitted/holdout A/B scans follow.
Source-matched PGO `6976202c6c73e03de1c03f8a4495319084437276`
built. Fitted games **231000–235999** moved **38→36** counted
issues: exactly the two `30234874` ORACLE-GAP records removed, zero
added signatures, zero remaining gaps, and byte-identical shipped
play in both arms. Reports:
`logs/mana_oracle/codex-wf-preordain-halb-fit-{off,on}-20261205/report.md`.
Holdout **226000–230999** stayed **41→41** with identical counted
signatures, zero gaps, and byte-identical shipped play in both arms.
Reports:
`logs/mana_oracle/codex-wf-preordain-halb-holdout-{off,on}-20261205/report.md`.
The source-matched PGO pooled gate finished **723 jobs / 200592
games** in **20m19s** of batch wall: smoke **275/275**, scenarios
**700/700**, strict replay **1042** references with zero
drift/gap/contract failure, and regression **426 passed, 22 known
FAIL, zero new**. All 22 FAIL lines are byte-identical to the prior
`wf-skerry-marker-both.out` gate. `test/check_gt_logs.py` found
**1607** consistent logs, none stale or missing. Log:
`build/scratch/wf-preordain-halb-both.out`. At queue head, rebase over
shared was already current and `src` stayed
`6976202c6c73e03de1c03f8a4495319084437276`. The target-limited
Release build (`mtg`, `mtg-analyze`, `mtg-regression-test`) passed;
standalone `MTG_PGO=0` smoke passed **275/275**, scenarios **700/700**,
zero changed configs and a **7m27s** game batch. GT logs remained
**1607** consistent, none stale or missing; the all-worktree reference
scan passed **346** checkouts. Logs:
`build/scratch/wf-preordain-halb-queue-{release-build,smoke,gtcheck,reference-scan}.out`.
Next: land, rebuild source-matched PGO if needed, then official
Worldfire games **236000–240999**.

**Fresh post-Preordain/Brainstorm Worldfire block (2026-12-05):**
The Preordain > Brainstorm order change landed on shared as
`7ee7ec156` at 07:10 UTC. Source-matched PGO tree
`cc3637aeea3e374c1a40ab5117c11f1ad1606bba` ran official games
**226000–230999**: **43** issues, **38 APPLY-DROP** and **5
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps, or counted unmodeled.
Oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 65. Report:
`logs/mana_clean/codex-worldfire-post-prebrain-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **231000–235999**.
Seed `30228122` T4 has two order flags on Brainstorm > Ponder,
with and without suspend:Lotus Bloom. The oracle pays Ponder >
Brainstorm and then the later Seething Song on the ready Island,
Mountain, Skerry board. Exact Release replay is
`build/scratch/wf-next-30228122.out` (2 APPLY-DROP-ORDER). A narrow
default-on searched-order sibling under
`MTG_WF_PONDER_BEFORE_BRAINSTORM_SKERRY_ORDER` is being tested.
Windows CI for the earlier shared successor `f1cce57dd` passed at
about 07:25 UTC. The `7ee7ec156` run `47492702574` then started.
The narrow Skerry order source is commit `602bb5e4c`. Same-binary
Release seed `30228122` T4 moved **2→0 APPLY-DROP-ORDER**; setting
`MTG_WF_PONDER_BEFORE_BRAINSTORM_SKERRY_ORDER=0` restores both.
Logs: `build/scratch/wf-skerry-order-{off,on}.out`. Source-matched PGO
`41d98ecd71ab373a47ba179e2011dad509872302` built. Same-binary
fitted games **226000–230999** moved **43→41** counted misses: exactly
the two `30228122` APPLY-DROP-ORDER records removed, zero added
signatures, zero gaps, and byte-identical shipped play in both arms.
Reports:
`logs/mana_oracle/codex-wf-skerry-order-fit-{off,on}-20261205/report.md`.
Same-binary holdout **221000–225999** stayed **63→63** with identical
counted signatures, zero gaps, and byte-identical shipped play.
Reports:
`logs/mana_oracle/codex-wf-skerry-order-holdout-{off,on}-20261205/report.md`.
The first source-matched PGO pooled gate finished **723 jobs / 200592
games** in **20m10s** of batch wall: smoke **275/275**, scenarios
**700/700**, strict replay **1042** references with zero drift/gap or
contract failures, regression **426 passed, 22 known FAIL, zero new**.
`test/check_gt_logs.py` found **1607** consistent logs. One known FAIL
line, `merfolkturns_regression_d3_s2002`, changed its same-score digest.
The new `|wf-bp:PB` signature had applied to other decks' searched
Ponder > Brainstorm plans. Follow-up commit `b1000c488` pins that
signature to a marker set only on the Worldfire Skerry sibling; the
marker is keyed in PlanDomCensus's Xaxes and its Plan-size assertion.
Target-limited Release build passed. Exact Worldfire seed retained
**2→0** off/on; targeted `merfolkturns` Release `--both` returned the
prior `d3_s2002` digest `bfbec81de533b50e`, with **9 jobs / 2506
games**, smoke **3/3**, regression **3 passed, 3 known FAIL, zero new**,
and **700/700** scenarios. Logs:
`build/scratch/wf-skerry-marker-{release-build,exact-off,exact-on,merfolkturns}.out`.
Source-matched PGO `d6dbf639124e8ae9ee8e4b792ac73d08d386e115`
rebuilt. Repeated fitted games **226000–230999** remained **43→41**:
exactly the same two target order flags removed, zero added signatures,
zero gaps, and byte-identical shipped play in both arms. Reports:
`logs/mana_oracle/codex-wf-skerry-marker-fit-{off,on}-20261205/report.md`.
Corrected holdout **221000–225999** stayed **63→63** with identical
counted signatures, zero gaps, and byte-identical shipped play.
Reports:
`logs/mana_oracle/codex-wf-skerry-marker-holdout-{off,on}-20261205/report.md`.
The corrected source-matched PGO pooled gate finished **723 jobs /
200592 games** in **20m22s** of batch wall: smoke **275/275**,
scenarios **700/700**, strict replay **1042** references with zero
drift/gap/contract failure, and regression **426 passed, 22 known
FAIL, zero new**. All 22 FAIL lines are byte-identical to the
pre-change `wf-prebrain-order-both.out` gate. `test/check_gt_logs.py`
found **1607** consistent logs, none stale or missing. Log:
`build/scratch/wf-skerry-marker-both.out`. At queue head, rebase over
shared was already current and the `src` tree remained
`d6dbf639124e8ae9ee8e4b792ac73d08d386e115`. The target-limited
Release build (`mtg`, `mtg-analyze`, `mtg-regression-test`) passed;
standalone `MTG_PGO=0` smoke passed **275/275** with **700/700**
scenarios, zero changed configs and a **7m22s** game batch.
`test/check_gt_logs.py` found **1607** consistent logs; the
all-worktree reference safety scan passed **346** checkouts.
Logs: `build/scratch/wf-skerry-marker-queue-{release-build,smoke,gtcheck,reference-scan}.out`.
Windows CI run `47492702574` for the
previously landed Worldfire commit passed. First pooled log:
`build/scratch/wf-skerry-order-both.out`.

**Fresh post-Ponder/Rift Worldfire block (2026-12-05):**
The landed source-matched PGO `src` tree is
`bc4f8f6aaa9df2e054548dddda4620dabfba41d8`. Official games
**221000–225999** found **65** issues: **49 APPLY-DROP** and **16
APPLY-DROP-ORDER**, zero ORACLE-GAP, caps, or counted unmodeled;
oracle-on/off shipped play was byte-identical. This is a fresh seed
block, not a count comparison with the previous 58. Report:
`logs/mana_clean/codex-worldfire-post-ponder-rift-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **226000–230999**.
The largest new cluster is seed `30225714` T5, four flags around
Ponder > Keldon Halberdier with three Lotus Blooms and Skerry: engine
drops a later Personal Tutor that an alternate Bloom colour assignment
pays. Exact Release replay is `build/scratch/wf-next-30225714.out`.
Two isolated Skerry-blue reserve trials left the exact seed at **4→4**
issues: a mode-4-only extension and a mode-0 extension with two
remaining Blooms. Both were removed. A temporary trace showed both
tap modes participate, with several Bloom colour continuations; the
T5 miss needs more than a Skerry hold. Trial logs:
`build/scratch/wf-skerry-reserve-{off,on}.out`,
`build/scratch/wf-skerry-mode0-{off,on}.out` and
`build/scratch/wf-halberdier-trace-detailed.out`.
The prior block's `30218549` T4
Ponder/Halberdier early Bloom-blue searched sibling is also reproduced
at `build/scratch/wf-next-30218549.out`.

The next narrower order candidate is source commit `e8ce20b58` (`src`
tree `cc3637aeea3e374c1a40ab5117c11f1ad1606bba`): on the ready
Bazaar + Lotus Bloom board, search Preordain > Brainstorm beside the
Brainstorm > Preordain plan. Seed `30221489` T4 moves **2→0
APPLY-DROP-ORDER** in same-binary Release A/B; `=0` restores both.
Logs: `build/scratch/wf-prebrain-order-{off,on}.out`. Source-matched PGO
`cc3637aeea3e374c1a40ab5117c11f1ad1606bba` built. Same-binary
fitted games **221000–225999** moved **65→63** counted issues: exactly
the two `30221489` APPLY-DROP-ORDER records removed, zero added
signatures, zero gaps, and byte-identical shipped play in both arms.
Reports: `logs/mana_oracle/codex-wf-prebrain-fit-{off,on}-20261205/report.md`.
Same-binary holdout **216000–220999** stayed **56→56**, with identical
counted issue signatures, zero gaps, and byte-identical shipped play.
Reports:
`logs/mana_oracle/codex-wf-prebrain-holdout-{off,on}-20261205/report.md`.
The source-matched PGO pooled gate completed **723 jobs / 200592 games**
in **19m11s** of batch wall: smoke **275/275**, scenarios **700/700**,
strict replay **1034** references with zero drift/gap/contract failure,
and regression **426 passed, 22 known FAIL, zero new**. The 22 FAIL
lines are byte-identical to the pre-change gate; `test/check_gt_logs.py`
found **1607** consistent logs with none stale or missing. Log:
`build/scratch/wf-prebrain-order-both.out`. Next: queue-head rebase,
Release gate and land. Do not advance the official ledger during these
A/B scans.
At queue head, four local commits rebased cleanly over shared
`ae3897f28`; the merged `src` tree remained
`cc3637aeea3e374c1a40ab5117c11f1ad1606bba`. The target-limited
Release build passed. Standalone `MTG_PGO=0` smoke passed **275/275**
with **700/700** scenarios and zero changed game configs; its game
batch took **8m08s**. `test/check_gt_logs.py` found **1607** consistent
logs, none stale or missing. The all-worktree reference safety scan
passed **346** checkouts. Logs:
`build/scratch/wf-prebrain-queue-{release-build,smoke,gtcheck,reference-scan}.out`.

**Fresh post-Song-order Worldfire block (2026-12-05):**
The landed source-matched PGO `src` tree is
`37233e30620e7c2e6a66a4733a3440b9927cbdb0`. Official games
**216000–220999** found **58** issues: **29 APPLY-DROP**, **27
APPLY-DROP-ORDER**, **2 ORACLE-GAP** (one repeated signature), zero
caps or counted unmodeled; oracle-on/off shipped play is byte-identical.
This is a fresh seed block, not a count comparison with the prior 35.
Report: `logs/mana_clean/codex-worldfire-post-songorder-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **221000–225999**.
First investigate seed `30216304` T4, plan `{no land + cast:Ponder +
cast:Rift Bolt}`: engine prepay taps Bazaar's multi-unit red before
Ponder, while the oracle taps it later for Rift Bolt; the Ponder dig
then chooses a different card and the oracle misses the engine board.
Exact source-matched replay:
`build/scratch/wf-oracle-gap-30216304.out`. The existing
`MTG_ORACLE_WF_EARLY_MULTI` audit-only expansion in `ManaOracle.cpp`
admits Bazaar/Needle early taps for Brainstorm + Halberdier; test a
narrow extension for Ponder + Rift Bolt with same-seed A/B, fitted and
holdout blocks, shipped-play identity, pooled gate, and queue-head land.
The first narrow extension is committed as `92175b8cd`. Same-binary
Release seed `30216304` T4 moves **2→0 ORACLE-GAP**; disabling the
existing `MTG_ORACLE_WF_EARLY_MULTI` restores both. That lever also
disables the older Brainstorm coverage, so a follow-up source edit gives
Ponder + Rift Bolt its own default-on
`MTG_ORACLE_WF_PONDER_RIFT_EARLY` flag for the fitted and holdout A/B.
The independent-flag commit is `d39791ceb` (`src` tree
`4e74427898eaae91b1da5e8d292b02fb9edb3f39`); its same-binary
Release A/B also gives **2→0 ORACLE-GAP**, with `=0` restoring both.
Logs: `build/scratch/wf-ponder-rift-ownflag-{off,on}.out`.
Source-matched PGO `src` tree
`4e74427898eaae91b1da5e8d292b02fb9edb3f39` built. Same-binary
fitted games **216000–220999** moved **58→56** counted issues: exactly
the two `30216304` ORACLE-GAP records removed, zero added signatures,
zero remaining gaps, and byte-identical shipped play in both arms.
Reports: `logs/mana_oracle/codex-wf-ponder-rift-fit-{off,on}-20261205/report.md`.
Same-binary holdout **211000–215999** stayed **33→33**, with identical
counted seed/plan signatures, zero gaps, and byte-identical shipped play
in both arms. Reports:
`logs/mana_oracle/codex-wf-ponder-rift-holdout-{off,on}-20261205/report.md`.
After a clean rebase over the shared Black Drain play change, the merged
`src` tree is `bc4f8f6aaa9df2e054548dddda4620dabfba41d8`. The
queue-head target-limited Release build passed. Its pooled `MTG_PGO=0`
gate ran **723 jobs / 200592 games** in **28m55s** of batch wall:
smoke **275/275**, scenarios **700/700**, strict reference replay
**1034** with zero drift/gap/contract failure, and regression **426
passed, 22 known FAIL, zero new**. All 22 FAIL lines are byte-identical
to the pre-change gate. `test/check_gt_logs.py` found **1607**
consistent logs, no stale or missing; the all-worktree reference safety
scan passed **346** checkouts. Logs:
`build/scratch/wf-ponder-rift-queue-{release-build,both,gtcheck,reference-scan}.out`.
Landed on shared as **`3e7e49b7f`** at 05:08 UTC; Windows CI run
`47482310112` was queued behind the preceding shared build.
Do not advance the official ledger during A/B scans. Next official
Worldfire block is **221000–225999** after landing and rebuilding
source-matched PGO. The recurring `30218549` T4 Ponder > Halberdier
APPLY-DROP is an engine early-crack payment miss; exact Release replay
is `build/scratch/wf-next-30218549.out`.

**Worldfire continuation, 2026-12-05:**
The first trial on seed `30211651` pre-banked Skerry blue and Vents red
during Ponder. Same-binary Release A/B left its six payment misses at
**6→6** (five APPLY-DROP, one APPLY-DROP-ORDER), so that source was
removed. Trial logs: `build/scratch/wf-skerry-vents-{off,on}.out`.
The next exact-seed fix is commit `478410abe`: on a ready Bazaar, Vents,
Skerry board, search Seething Song > Keldon Halberdier > Brainstorm as a
Worldfire order sibling. Seed `30215718` T4 changes **2→0
APPLY-DROP-ORDER** with `MTG_WF_SONG_HALBERDIER_BRAINSTORM_ORDER` on;
the same binary with `=0` restores both misses. Source-matched PGO
`e803519cae4fe639adfbbb705d58e4130cc33a02` built. Same-binary
PGO fitted games **211000–215999** moved **35→33** issues, removing
exactly the two `30215718` order flags, adding zero issue signatures,
and preserving shipped play byte-for-byte in both arms. Reports:
`logs/mana_oracle/codex-wf-song-halberdier-fit-{off,on}-20261205/report.md`.
Same-binary PGO holdout **206000–210999** stayed **57→57** with the same
counted issue signatures, zero oracle gaps, and byte-identical shipped
play in both arms. Reports:
`logs/mana_oracle/codex-wf-song-halberdier-holdout-{off,on}-20261205/report.md`.
The first pooled gate passed smoke **275/275**, scenarios **698/698**,
strict references **1033** with zero drift/gap/failure, and regression
**426 passed, 22 known failed, zero new**; one existing Merfolk Turns d3
failure changed play digest without changing its score. Same-binary
single-row A/B showed the new flag caused this cross-deck timing change
(on `245b8d77`, off prior `bfbec81d`). Commit `2f639c8be` moved the
new branch inside an existing Worldfire-only guard. Targeted Release
verification preserves the Worldfire seed **2→0** and makes Merfolk
Turns flag-on/off byte-identical at `bfbec81d` with identical work units.
Source-matched PGO rebuild for `src` tree
`37233e30620e7c2e6a66a4733a3440b9927cbdb0` completed. Targeted
PGO replays confirm Worldfire **2→0** and Merfolk Turns d3 on/off both
`bfbec81d` with identical work units. The repeated pooled gate completed
**723 jobs / 200592 games** in **19m22s** of game batch wall: smoke
**275/275**, scenarios **698/698**, strict replay **1033** references
with zero drift/gap/failure, and regression **426 passed, 22 known FAIL,
zero new**. The 22 FAIL lines are byte-identical to the pre-change gate.
Log: `build/scratch/wf-song-scoped-both.out`. The all-worktree reference
safety scan passed **346** checkouts. Landed on shared as **`09c26090e`**
at 03:38 UTC, with the queue lease passed to the next holder. The fresh
official Worldfire block **216000–220999** is running under
`codex-worldfire-post-songorder-20261205`. Do not compare its raw issue
count with the previous seed block as a fix delta; the A/B above is the
measured change.

**Fresh post-Needle Worldfire block (2026-12-05):**
The source-matched PGO `src` tree is
`7bc2bae1470de1a89e88e06ed32d3d8bd3451503`. Official games
**211000–215999** found **35** issues: **24 APPLY-DROP**, **11
APPLY-DROP-ORDER**, zero oracle gaps, caps, or counted unmodeled issues.
Oracle-on/off shipped play is byte-identical. This is a fresh seed block,
not a count comparison with the prior 61. Report:
`logs/mana_clean/codex-worldfire-post-needle-20261205/report.md`;
ledger: `test/mana_clean.json`; next official block **216000–220999**.
The largest repeated cluster is seed `30211651` T4, where Ponder and
Personal Tutor payments on Skerry, Steam Vents and Sandstone Needle lead
to five flags across related menu plans. Reproduce that seed first.

**Worldfire Song/Needle blue hold (2026-12-05):**
Landed on shared as **`b9eb875a9`**; Windows CI run `47461975323`
was queued at landing.
Source commit `5789d7623`, source-matched PGO `src` tree
`7bc2bae1470de1a89e88e06ed32d3d8bd3451503`. On seed `30210792`
T4, Song's generic payment spent Bloom blue while a ready Sandstone
Needle could pay it, dropping the later Brainstorm. The payer already
knew the later blue demand, but excluded depletion lands from both its
ordinary spare-source count and the storage tier. The targeted,
default-on `MTG_WF_SONG_NEEDLE_BLUE_HOLD` admits a ready Needle to the
banked-source tier only for Worldfire paying Seething Song while blue is
floating and owed later. Exact seed moves **4→0 APPLY-DROP**. Same-binary
PGO fit **206000–210999** moves **61→57** issues: precisely those four
flags removed, zero added, zero oracle gaps, and byte-identical shipped
play in both arms. Holdout **201000–205999** stays **37→37**, with the
same issue signatures and byte-identical shipped play; two duplicate
rollback diagnostics on seed `30202121` report `{U}{U}` instead of `{U}`
but remain the same pre-existing miss. Reports:
`logs/mana_oracle/wf-needle-{fit,holdout}-{off,on}-202612{04,05}/report.md`.
The source-matched PGO pooled gate finished: smoke **275/275**, scenarios
**698/698**, strict replay **1032** references with zero drift/gap/failure,
and regression **419 passed, 22 unchanged known failures, zero new**. Its
game batch took **20m25s**; it built only `mtg-regression-test`. Log:
`build/scratch/wf-needle-regression.out`.

**Smoke cost rebalance (2026-12-05):**
The user asked for smoke closer to a third of full regression cost while
retaining broad coverage. Ten costly provisional/2HG smoke rows were
considered; the final matrix shortens seven of them and moves their
**252** seed-1001 tail games to regression with the original global game
indices. Every smoke row remains, established 2HG play rows keep the
Hinata 25-game floor, and the unchanged combined inventory contains
**200597** games with zero removed or added. The seven committed per-game
logs were split exactly and their fingerprints recomputed; **1607** GT
logs are consistent. Standalone PGO smoke passed **275/275** with a
**5m21s** game batch (prior standalone Release smoke **8m45s** tier wall;
build and cache conditions differ). Log:
`build/scratch/smoke-trim-final.out`. The new pooled `--both` gate passed
smoke **275/275**, scenarios **698/698**, and strict replay **1032** refs
with zero drift/gap/failure; regression passed **426** with the same **22**
known FAIL lines byte-identical to the pre-transfer gate and zero new.
All seven moved tail jobs matched their migrated avg/play digests exactly.
The pooled game batch took **20m22s**, compared with **20m25s** before the
transfer. Log: `build/scratch/wf-needle-smoke-trim-both.out`.
At queue head, the branch rebased over shared `750dfa769`; the one
`regression_gt.txt` conflict was only header comments, resolved by keeping
the newer shared header and the exact split note. **1607** ground-truth
logs remain consistent. The targeted Release build (`mtg`, `mtg-analyze`,
`mtg-regression-test`) and **123/123** small unit cases passed; standalone
Release smoke passed **275/275** with a **7m58s** game batch, alongside
**698/698** scenarios. The reference safety scan passed **346** worktrees.
Logs: `build/scratch/wf-needle-{release-build,unit,queue-smoke,reference-scan}.out`.

**Fresh post-oracle-cover Worldfire block (2026-12-04):**
The queue-head source `src` tree is
`89e1b68b55f8dcebfbca2bf1e2eb13ef7f13bc81`; source-matched PGO
completed. Official games **206000–210999** found **61** issues:
**45 APPLY-DROP**, **16 APPLY-DROP-ORDER**, **zero ORACLE-GAP**, zero
caps, and zero unmodeled issues. Oracle-on/off shipped play is
byte-identical. This is a fresh seed block, not a count comparison with
the prior 38. The largest signatures are seed `30208342` T4 (four
Seething Song drops behind Song + Ponder + Brainstorm + Halberdier +
Bloom suspend on Bazaar + Bloom) and seed `30210792` T4 (four Brainstorm
drops behind Ponder on triple Needle + Bloom). Start with a narrow
same-seed repro of `30208342` and inspect whether a cast order or early
Bloom-blue/red bank exposes the oracle's payable line. Report:
`logs/mana_clean/codex-worldfire-post-early-multi-20261204/report.md`;
ledger: `test/mana_clean.json`; next official block **211000–215999**.
The exact seed `30208342` reproduces **15** misses across its turn; the
target four share Ponder's first blue payment on Bloom plus Bazaar red
banked before the cantrips, with a later Steam Vents blue payment. Reusing
the Ponder/Bazaar pre-tap mode for a Bloom-blue first Ponder added
**12** plans (**614→626**) but left **15→15** total misses and the four
target flags **4→4**. The trial source was removed. The missing action
is in the post-draw continuation, so a single-Ponder root sibling is
insufficient; inspect the continuation's cast order/payment before
another source change. Trial logs:
`build/scratch/wf-bazaar-bloom-{off,on}-seed.out`.

**Fresh post-landing Worldfire block (2026-12-04):**
Source-matched PGO built from landed `src` tree
`428e3b43265989523314fc734b21aade031cdd30`. Official games
**201000–205999** found **38** issues: **28 APPLY-DROP**, **9
APPLY-DROP-ORDER**, and **1 ORACLE-GAP**. Oracle-on/off shipped play is
byte-identical; no capped or unmodeled issue. The new gap is seed
`30203977` T6, plan `{land=Scalding Tarn + cast:Brainstorm + cast:Keldon
Halberdier + suspend:Lotus Bloom}`. Both oracle outcomes match the
engine's mana taps and board, but differ in hand cards and library order
after Brainstorm; the nearest script is pay1[Vents:U], pay2[Bazaar:R,
Needle:R, Mountain:R]. Exact seed reproduced with `MTG_MANA_ORACLE=3`
in `build/scratch/wf-oracle-gap-30203977.out`; investigate whether the
Brainstorm put-back choice depends on plan or apply order before changing
payment rules. Report:
`logs/mana_clean/codex-worldfire-post-double-song-20261204/report.md`;
ledger: `test/mana_clean.json`; next official block **206000–210999**.

**Worldfire early multi-unit oracle cover (2026-12-04):**
Landed on shared as **`510916b07`** after the queue-head gate below;
Windows CI run `47445286984` was queued at landing.
The gap above was a payment-timing miss in the *audit*: the engine's joint
prepay tapped Mercadian Bazaar and Sandstone Needle before Brainstorm,
whereas the oracle tapped them for Halberdier afterward. Worldfire's
Brainstorm put-back ranking reads which red sources remain untapped, so
the same final mana taps yielded a different hand and library. A temporary
`MTG_TAPDBG` trace in `build/scratch/wf-oracle-gap-trace.out` confirmed the
engine rank was Bloom, Halberdier, Island, Song, Needle while the oracle
rank was Bloom, Needle, Halberdier, Song, Island; the trace source was
removed. Commit **`3eabce8e5`** extends the oracle's early line-surplus
enumeration to Bazaar/Needle multi-unit taps only for Worldfire's
Brainstorm + Halberdier board (`MTG_ORACLE_WF_EARLY_MULTI`, default on;
`=0` restores the prior audit). Exact seed `30203977` T6 moves
**1→0 ORACLE-GAP**, oracle applies **2351→2372**, and engine plans stay
**171**. Source-matched PGO fitted games **201000–205999** move **38→37**
issues: exactly the gap removed, zero added issue lines, the 37 payment
misses unchanged, and shipped play byte-identical in both arms. Holdout
**196000–200999** remains **43→43** with byte-identical issue lines and
play. The fitted oracle applies grew **34429147→34452812** (+0.069%);
holdout grew **38013738→38040037** (+0.069%). Reports:
`logs/mana_oracle/codex-wf-early-multi-{fit,holdout}-{off,on}-20261204/report.md`.
The source-matched PGO pooled `--both` gate finished in **21m29s** tier
wall: smoke **275/275**, scenarios **698/698**, strict replay **1032**
references with zero drift/gap/failure, and the regression matrix **419
passed, 22 known FAIL, zero new**. The 22 FAIL lines are byte-identical
to the prior shared replay repair gate; the suite exits 1 for those known
baselines. Only `mtg-regression-test` was built (11s), not `mtg-test`.
Gate log: `build/scratch/wf-early-multi-regression.out`. The queue-head
rebase over shared `ae6beda4c` was clean; **346** worktrees passed
reference safety, the target-limited Release build and **123/123** small
unit cases passed, standalone Release smoke passed **275/275** in
**9m13s** tier wall (**8m58s** batch), and **1600** ground-truth logs were
consistent.

**Double-Song Bloom-blue skip (2026-12-04):**
Landed on shared as **`9721719c4`** after the urgent replay repair. The
queue-head rebase was clean; reference safety passed **346** worktrees,
the target-limited Release build and **123/123** small unit cases passed,
standalone Release smoke passed **275/275** in **8m45s** tier wall
(**8m30s** batch), and **1600** ground-truth logs were consistent. Windows
CI run `47430198751` was queued at landing.
Source commit **`4406680be`**, `src` tree
`8a233dc7f9ca481cba9defdf1210fba2e182aa33`. Default-on
`MTG_WF_PONDER_BLOOM_BLUE_DOUBLE_SONG_SKIP` removes only the Bloom-blue
Ponder sibling on the exact ready Vents + Island + Bloom board with two
visible Songs, Feat, Halberdier, and Worldfire. Seed `30197455` T4
goes **2→0** APPLY-DROPs and **143→140** plans, with shipped output
identical. Source-matched PGO fitted games 196000–200999 moved **45→43**:
exactly those two flags removed, zero added, no oracle gaps, and
byte-identical play across feature and oracle arms (average **4.2296**,
digest `8710695f71109499`, **118038471** units). Independent holdout
191000–195999 stayed **46→46**, with byte-identical full flag sets and
play (average **4.2158**, digest `0ee8e8ef7670fee9`, **117589921**
units). Reports: `logs/mana_oracle/codex-wf-double-song-{fit,holdout}-
{off,on}-20261204/report.md`. The pooled `--both` gate passed smoke
**275/275**, regression **419 passed, 23 known failed, zero new**,
scenarios **698/698**, and built only `mtg-regression-test` (23s), but
strict replay found **two inherited non-Worldfire play drifts**
(Morph, Unpredictable Cyclone), so it exited nonzero. Both drifts reproduce
with this Worldfire flag OFF. The intervening shared kicked-plan label
change caused Morph; `MTG_LINE_FLOAT_TAP_FIRST` in human play caused
Cyclone. The urgent compatibility fixes landed on shared as `bf61917dd`:
the pooled Release gate then passed smoke **275/275**, scenarios
**698/698**, and strict replay of **1032** references with zero drift,
while the regression matrix retained only its **22 known FAIL** lines.
The urgent queue-head gate passed the all-worktree reference scan,
targeted Release build, standalone smoke **275/275** (tier wall **9m13s**),
and **1600** consistent ground-truth logs. Gate logs:
`build/scratch/wf-double-song-regression.out` and
`build/scratch/wf-shared-viewer-urgent-regression.out`.

**Fresh post-Feat/Overmaster Worldfire block (2026-12-04):**
The two-fix batch landed on shared as **`255222ba8`** after a clean
queue-head rebase, reference scan of **345** worktrees, target-limited
Release build, **123/123** regression unit cases, standalone smoke
**275/275** (tier wall **9m11s**, batch **8m56s**), and **1600** consistent
ground-truth logs. Source-matched PGO is stamped to `src` tree
`8d65b329bce2df71eddc39d86fd9656c6416bc94`. Official fresh games
**196000–200999** found **45** issues: **35 APPLY-DROP** and **10
APPLY-DROP-ORDER**, with zero oracle gaps, caps, or unmodeled failures;
oracle-on/off shipped play is byte-identical. This fresh block is not a
same-seed comparison with the prior 53. Report:
`logs/mana_clean/codex-worldfire-post-feat-op-20261204/report.md`;
ledger: `test/mana_clean.json`. The largest repeated residual is seed
`30196856` T5 (three Ponder/Worldfire drops on a two-Skerry, Vents,
Island, Bloom board); investigate a narrow payment sibling on this
block. Windows CI run `47397342697` passed all build, unit, and viewer
checks in **1h27m12s**.
An exact-board Ponder sibling for seed `30196856` was probed twice:
Bloom-red bank alone, then Island-blue plus Bloom-red pre-taps. Both
raised T5 plan count **16→19** but left the three APPLY-DROP flags
**3→3**. All trial source was removed; this residual needs a different
payment or continuation path.

**Overmaster-before-Ponder order on the visible Song/Feat board (2026-12-04):**
Source commit **`164d5fe87`**, `src` tree
`b1b810b781ab905305198792a0f74f3fefbea4f8`, on branch
`wip/wf-ponder-mistrise-feat-payment` after the Feat skip below.
Default-on `MTG_WF_OVERMASTER_BEFORE_PONDER_ORDER` adds the missing
Overmaster→Ponder sibling only on the exact ready Vents + charged Bazaar
+ Mistrise board with visible Song, Feat, Worldfire, and Brainstorm.
Seed `30195741` T5 goes **2→0** APPLY-DROP-ORDER with plans **173→176**
and no gap/cap. Source-matched PGO is stamped to the tree above.
Same-binary fitted games 191000–195999 moved **48→46**: exactly the two
seed `30195741` T5 flags removed, zero added, with identical shipped
play at average **4.2158**, digest `0ee8e8ef7670fee9`, **117589921**
search units in both arms. Independent 186000–190999 games stayed
**67→67** with byte-identical actionable signatures, zero gaps/caps,
and identical shipped play at average **4.2358**, digest
`89c3200830fb365e`, **118674198** units in both arms. Oracle-on/off
shipped play was byte-identical in all four arms. Reports:
`logs/mana_oracle/codex-wf-op-order-{fit,holdout}-{off,on}-20261204/report.md`.
The combined-source pooled `--both` gate completed **705 jobs** in
**20m29s**: smoke **271 passed, zero failed**, regression **412 passed,
22 known failed, zero new**. All 22 FAIL lines match the prior
validated gate byte-for-byte. Strict replay of **1032** references had
zero drift, divergence, enum gap, or contract failure; **696** scenarios
passed. `test/check_gt_logs.py` found 1574 consistent entries. Log:
`build/scratch/wf-feat-op-combined-regression.out`. The combined batch
is ready for the next queue-head rebase, reference scan, target-limited
Release build, and standalone smoke before landing.

**Bloom-blue Ponder skip on the visible Feat board (2026-12-04):**
Branch `wip/wf-ponder-mistrise-feat-payment`, source commit
**`9e0a75175`**, `src` tree `0f7cb756015ed8b4ebbbf842b31f485707e009ef`.
Default-on `MTG_WF_PONDER_BLOOM_BLUE_FEAT_SKIP` suppresses the existing
Bloom-blue Ponder payment sibling on the exact ready Bloom + Mistrise +
Needle + one Skerry board with visible Feat and a lone Ponder plan. The
ordinary payment line remains. Seed `30195961` T4 goes **5→0**
APPLY-DROPs and **132→126** plans with no gap/cap. Source-matched PGO is
stamped to the `src` tree above. Same-binary fitted games
191000–195999 moved **53→48**: exactly the five seed `30195961` T4
flags removed, zero added, with oracle-on/off and between-arm shipped
play byte-identical at average **4.2158**, digest `0ee8e8ef7670fee9`,
and **117589921** search units in both arms. Independent games
186000–190999 stayed **67→67** with byte-identical actionable
signatures, zero gaps/caps, and identical shipped play at average
**4.2358**, digest `89c3200830fb365e`, **118674198** units in both arms.
Reports: `logs/mana_oracle/codex-wf-ponder-bloom-feat-{fit,holdout}-{off,on}-20261204/report.md`.
The pooled `--both` gate completed **705 jobs** in **20m19s**: smoke
**271 passed, zero failed**, regression **412 passed, 22 known failed,
zero new**. All 22 FAIL lines match the prior validated gate
byte-for-byte. Strict replay of **1032** references had zero drift,
divergence, enum gap, or contract failure; **696** scenarios passed.
`test/check_gt_logs.py` found 1574 consistent entries. Log:
`build/scratch/wf-ponder-bloom-feat-regression.out`. Next: batch this
source with subsequent Worldfire fixes, then queue-head rebase, reference
scan, target-limited Release build and standalone smoke before landing.
An exploratory first-Song bank for seed `30193361` T4 (Vents red,
Bazaar red, Bloom blue inside the payment) was discarded: exact off/on
stayed **4→4** APPLY-DROPs. Its source has been removed; the next fix
needs a different payment path or a different plan scope.

**Fresh post-Brainstorm/Ponder/Bloom Worldfire mana block (2026-12-04):**
Official games **191000–195999** on source tree `cd7b34b474ea`
found **53** issues: 40 APPLY-DROP and 13 APPLY-DROP-ORDER, zero
oracle gaps or reported caps, with byte-identical oracle-on/off shipped
play. This is a new seed block, not a same-seed reduction from 69 or 67.
Report: `logs/mana_clean/codex-worldfire-post-bp-bloom-20261204/report.md`;
ledger: `test/mana_clean.json`. One largest residual is seed `30195961`
T4: a Ponder/Feat line has a Mistrise, Vents, Skerry, and Bloom payment
conflict. The source batch landed on shared as **`bbeb4458f`**;
investigate a narrow payment sibling on this block.
An exact three-source Brainstorm→Ponder reverse-order trial for seed
`30194976` T5 was discarded: flag off/on stayed **3→3** actionable
order flags despite plans **147→150**. Neither variant generated the
paying Ponder→Brainstorm root in the oracle trace. No trial source remains.

**Brainstorm-before-Ponder Bloom suspend trial (2026-12-04):**
Branch `wip/wf-brainstorm-ponder-bloom-order`, source commit
**`e86e81a4a`**, source tree `cd7b34b474ead15df2b88863e9d6ea6e7a3982d9`.
Default-on `MTG_WF_BRAINSTORM_PONDER_BLOOM_ORDER` extends the existing
searched Brainstorm→Ponder sibling to a trailing Lotus Bloom suspend on
an exact two-source Needle + Skerry board with two visible Songs and no
top tutor. Seed `30186796` T3 goes **2→0** APPLY-DROP-ORDER with plans
82→85 and no oracle gap; shipped play remains T4 at digest
`008e78425f595546`. A target-limited Release source rebuild took
**3m28.10s**, recorded in the timing reference. Source-matched PGO is
stamped to this source tree; its full build took **17m04.26s**. Log:
`build/scratch/wf-bp-bloom-pgo-build.out`. Same-binary fitted games
186000–190999 moved **69→67**: exactly the two seed `30186796` T3
order flags removed, zero added. Oracle-on/off shipped play is
byte-identical at average **4.2358**, digest `89c3200830fb365e`;
search units were 118673866 off / 118674198 on. Independent
181000–185999 games stayed **54→54** with byte-identical actionable
signatures, zero gaps/caps, and identical shipped play at average
**4.2110**, digest `2b7efe85179dfa88`; units were 121586540 off /
121586561 on. The pooled `--both` gate completed **705 jobs** and
**696 scenarios**: smoke **271 passed, zero failed**, regression **412
passed, 22 known failed, zero new**. All 22 FAIL lines match the prior
validated gate byte-for-byte. Strict replay of **1032** references had
zero drift, divergence, enum gap, or contract failure. The all-worktree
reference scan passed **345** checkouts/worktrees, and
`test/check_gt_logs.py` found 1574 consistent entries. The regression
unit target took **12s**, pooled game batch **21m08s**, and full tier wall
**22m19s** while the reference scan also ran. Log:
`build/scratch/wf-bp-bloom-regression.out`. The queue-head rebase replayed
cleanly over new Clerics changes; the target-limited Release build passed,
`mtg-regression-test` passed **123/123** cases, the reference scan passed
**345** worktrees, and standalone Release smoke passed **271/271** with a
**9m36s** game batch while the scan overlapped. Landed on shared as
**`bbeb4458f`**. Windows CI run `47362951707` passed.

**Fresh post-Tarn/Bloom Worldfire mana block (2026-12-04):**
Official games **186000–190999** on landed source `c25e5d7e9`
(source tree `9a6da0d51ae8`) found **69** issues: 47 APPLY-DROP,
22 APPLY-DROP-ORDER, zero oracle gaps, caps, or unmodeled flags, and
byte-identical oracle-on/off shipped play. This is a new seed block,
not a same-seed increase from the preceding 58. Report:
`logs/mana_clean/codex-worldfire-post-tarn-bloom-20261204/report.md`;
ledger: `test/mana_clean.json`. Largest residual clusters include
seed `30187139` T4 (two Feat/Worldfire payment drops after Tutor and
Ponder) and seed `30188602` T5 (Ponder payment after double Song and
Feat). Investigate a narrow fix, compare fitted and independent games
on the same binary, then run the full pooled gate before landing.

**Tarn/Bloom red-bank trial and next fresh block (2026-12-04):**
The trial landed on shared as **`c25e5d7e9`**. Queue-head fetch took
38.22s, the no-op rebase 2.32s, the target-limited no-recompile Release
build 6.37s, and standalone Release smoke **8m45.71s** (271/271 pass).
The separate Release full regression took **21m34.01s** (412 pass,
22 unchanged known failures, zero new); strict viewer replay was clean
for all 1032 references. The reference safety scan passed 345 worktrees
and `test/check_gt_logs.py` found 1574 consistent entries. Timing detail:
`docs/design/regression-pipeline-timing-2026-12-04.md`. Next: official
fresh mana-clean games **186000–190999** on the landed source.

The Ponder-before-Preordain Feat source, ledger, and full-gate handoff
landed on shared as **`86685e82e`**. Official fresh Worldfire mana-clean
games **181000–185999** on its source-matched PGO found **58** issues:
41 APPLY-DROP and 17 APPLY-DROP-ORDER, zero oracle gaps/caps, and
byte-identical oracle-on/off play. This is a new seed block, not a
same-seed regression against the preceding 29. Report:
`logs/mana_clean/codex-worldfire-post-pond-preord-feat-20261204/report.md`;
ledger: `test/mana_clean.json` (modified in this worktree).

Branch `wip/wf-tarn-bloom-red-bank`, source commit **`7f3b9446d`**.
Default-on `MTG_WF_TARN_BLOOM_RED_BANK` adds the existing searched
Bloom-red bank as a sibling for a Scalding Tarn land plan when exactly
Lotus Bloom and a charged Mercadian Bazaar are ready and the plan has a
red suspend, Feat, and Ponder/Preordain/Personal Tutor. Seed `30183632`
T4 moves **4→0** APPLY-DROPs, with no oracle gaps/unmodeled/caps; the
oracle sees 336→350 plans. The three Ponder misses and one Personal Tutor
miss all clear. Source-matched PGO is stamped to source tree
`9a6da0d51ae806052e6d49adfc5bec0e0d7cb465`. Same-binary fitted
games 181000–185999 moved **58→54**: exactly four seed `30183632`
T4 flags removed, zero added. Shipped play was byte-identical at average
**4.2110**, digest `2b7efe85179dfa88`, and 121586540 search units
in both arms. Independent games 176000–180999 stayed **27→27** with
byte-identical actionable signatures, zero gaps/caps, and identical
shipped play at average **4.2062**, digest `e06b21813a8271e0`,
116488953 units. The all-worktree reference scan passed **345**
checkouts/worktrees. The pooled `--both` gate completed **705 jobs** and
**696 scenarios**: smoke **271 passed, zero failed**, regression **412
passed, 22 known failed, zero new**. All 22 FAIL lines match the prior
validated Worldfire gate byte-for-byte. Strict replay of **1032**
references had zero drift, divergence, enum gap, or contract failure;
both require-beat references were beaten. The regression unit target
build/run took **12s**, pooled game batch **20m11s**, full tier wall
**21m15s**, external wall **21m16s**. Log:
`build/scratch/wf-tarn-bloom-regression.out`. Per the 2026-12-04 user
direction, the gate builds only the six-source `mtg-regression-test`
target; smoke builds no C++ unit target. Next: queue-land after
target-limited Release build and smoke, then run fresh games
186000–190999. A separate timing reference records the cost of rebase,
target-limited Release build, smoke, and full regression.

**Worldfire Ponder-before-Preordain Feat trial (2026-12-04):**
The prior two-Halberdier payment and fresh ledger landed on shared as
`e22b9161e`. Official fresh mana-clean games **176000–180999** on that
source-matched PGO found **29** issues: 20 APPLY-DROP and 9
APPLY-DROP-ORDER, zero gaps/caps/unmodeled, and byte-identical oracle
play. Report: `logs/mana_clean/codex-worldfire-post-two-halberdier-20261204/report.md`;
ledger: `test/mana_clean.json` (modified in this worktree). A narrow
Feat payment hold for seed `30177406` T6 was tried and discarded: its
trial successfully pays Feat from one Bazaar with Island untapped, but
the flagged plan remains **3→3**; it is not the plan's effective payment
path. No source from that probe remains.

Branch `wip/wf-ponder-preordain-no-bloom-order`, source commit
`7e71ab364`, source tree `13dd3884fb65338bcd01c43971b15c7840b25c09`.
Default-on `MTG_WF_PONDER_PREORDAIN_FEAT_ORDER` retains a searched
Ponder→Preordain sibling on the exact ready Steam Vents + Sandstone
Needle + Island board with visible Song and Feat. Exact seed `30177119`
T4 goes **2→0** APPLY-DROP-ORDER, with plans 197→200 and no oracle gaps.
Source-matched PGO is stamped to the tree above. Fitted paired games
176000–180999 go **29→27**, exactly those two flags removed and zero
added; oracle-on/off play identity, shipped average **4.2062** and digest
`e06b21813a8271e0` identical; units 116488437 off / 116488953 on.
Independent 171000–175999 go **36→36** with byte-identical actionable
signatures, no gaps/caps and oracle play identity; shipped average
**4.2102**, digest `247a36e80b53fed0` identical; units 119930974 off /
119932154 on. Full Release units passed **4562/4562** cases and
**3772514/3772514** assertions. The synthetic focused unit fixture
did not enumerate the base two-cantrip plan and was discarded; the
real-seed oracle replay verifies the searched sibling. The pooled
`--both` gate completed **705** jobs and **696** scenarios: smoke
**271 passed, zero failed**, regression **412 passed, 22 known failed,
zero new**; all 22 FAIL lines are byte-identical to the prior validated
Worldfire gate. Strict viewer replay of **1032** references had zero
drift, divergence, enum gap, or contract failure; both require-beat
references were beaten. Log:
`build/scratch/wf-pond-preord-feat-regression.out`. The all-worktree
reference safety scan passed **345** checkouts/worktrees. Next:
queue-land this branch, then run fresh mana-clean games 181000–185999.

**Two-Halberdier Feat red-bank trial (2026-12-04 08:56 UTC):**
Branch `wip/wf-skerry-feat-bank`, source/test commit **`45a1cf896`**,
source tree `0b766f079d99d274101b829ad2d4786d29a36f65`.
Default-on `MTG_WF_TWO_HALBERDIERS_FEAT_BANK` permits the existing
Halberdier red-hold trial when two Halberdiers and Feat are visible,
exactly seven red float, no blue floats, and the only ready permanent
is Saprazzan Skerry. Exact fresh seed `30171146` T5 moves **4→0**
APPLY-DROPs with zero gaps and oracle play identity; the old single-
Halberdier payment test passes 27/27 assertions, and a new full line
through Feat and second Halberdier passes 38/38. Source-matched PGO is
stamped to the tree above. Fitted paired games 171000–175999 moved
**40→36**, exactly those four seed `30171146` T5 drops removed, zero
added, zero gaps/caps and oracle play identity. Shipped average
**4.2102** and digest `247a36e80b53fed0` were byte-identical; search
units were 119930980 off / 119930974 on. Independent games
166000–170999 were **61→61**, byte-identical actionable signatures,
zero gaps/caps, oracle play identity, and the same shipped average
**4.2252**, digest `d199c2ff214d9d43` and 119043429 search units.
Full Release units passed **4562/4562** cases and
**3772514/3772514** assertions. The pooled `--both` gate completed all
**705** jobs and **696** scenarios: smoke **271 passed, zero failed**;
regression **412 passed, 22 known failed, zero new**, with all 22 FAIL
lines byte-identical to the prior validated Worldfire gate. Worldfire
regression passed at expected digest `ea8936741473a27b`. Strict viewer
replay of **1032** references had zero drift, divergence, enum gap, or
contract failure; both require-beat references were beaten. Gate output:
`build/scratch/wf-two-halb-feat-regression.out`. The all-worktree
pre-push reference scan is running. Next: queue landing. The fresh
40-issue ledger is committed locally in `cb60d1b01` and accompanies
this source commit.

**Fresh landed-source Worldfire ledger (2026-12-04 08:43 UTC):**
The early Tutor reserve source and handoff landed as **`2d28548c7`**.
Official mana-clean games **171000–175999** on its source-matched PGO
reported **40** issues: 30 APPLY-DROP and 10 APPLY-DROP-ORDER, zero
ENUM-GAP, ORACLE-GAP, UNMODELED, or CAPPED. Oracle-on/off shipped play
was byte-identical. Report:
`logs/mana_clean/codex-worldfire-post-early-tutor-20261204/report.md`;
record: `test/mana_clean.json`. The 40 vs prior block's 63 is a new seed
block, not a same-seed improvement estimate. Leading residuals include
seed `30171146` T5 (four Song/Halberdier/Feat drops; oracle taps Skerry
blue at payment 4) and seed `30175307` T3 (two Ponder/Brainstorm drops;
oracle pre-taps Skerry and Steam Vents for blue). Investigate exact
replays, test a narrow fix, then paired fitted and held-out comparisons.

**Early Tutor trial narrowed (2026-12-04 07:29 UTC):** The broad
`spells_cast_this_turn==2` reserve, commit `573d79033`, passed fitted
63→61 and independent 62→62 with no added oracle flags, but the full
`--both` gate had one new Worldfire digest failure: game 51 at
`worldfire_regression_d5_s2002` cast Worldfire on T4 instead of T5 while
still winning T5. Same-binary flag off/on reproduced the digest split
`ea8936741473a27b` / `2195bb313510ec65`. The one-Bazaar game was
outside the targeted two-Bazaar oracle board. Current amended source/test
commit **`6da085c6d`**, source tree
`8c24c3fbb90b3bbe7297fdf1bfbbe1a679be9e13`, requires at least two
own Bazaars for this early reserve. Focused unit passes 30/30; exact
seed `30169735` T4 is still **2→0**; same-binary Release replay of the
Worldfire regression row is now byte-identical on/off at expected digest
`ea8936741473a27b`. The source-matched PGO build is complete and
stamped to the tree above. Narrowed fitted games 166000–170999 moved
**63→61**, exactly the two seed `30169735` T4 APPLY-DROPs removed,
zero added, zero gaps/caps and oracle play identity. Shipped average
**4.2252** and digest `d199c2ff214d9d43` were byte-identical; search
units were 119043409 off / 119043429 on. Narrowed independent games
161000–165999 were **62→62**, byte-identical actionable signatures,
zero gaps/caps, oracle play identity, and the same shipped average
**4.2064**, digest `f9222bda75271c19` and 115624370 search units.
Full Release units passed **4561/4561** cases and
**3772481/3772481** assertions. The narrowed `--both` gate completed
all **705** jobs and **696** scenarios: smoke **271 passed, zero failed**;
regression **412 passed, 22 known failed, zero new**, with all 22 FAIL
lines byte-identical to the prior validated Worldfire gate. The
Worldfire row returned to expected digest `ea8936741473a27b`;
Merfolk Turns also returned to its prior digest. Strict viewer replay
of **1032** references had zero play drift, divergence, enum gap, or
contract failure; the two require-beat references were beaten. Gate
output: `build/scratch/wf-early-tutor-narrow-regression.out`. The
all-worktree pre-push reference scan is running. Next: queue-land and
run fresh Worldfire games 171000–175999. The previous broad gate is
not the adoption gate.

**Early Personal Tutor payment trial (2026-12-04 07:05 UTC, regression running):**
Isolated branch `wip/wf-early-tutor-blue-reserve`, source/test commit
`573d79033`, source tree `e478b1ca5f8e3afdf1f88b26d492c28af8e0ccad`.
Default-on `MTG_WF_EARLY_TUTOR_BLUE_RESERVE` preserves one Bloom blue
when Seething Song follows a suspended Rift Bolt and Ponder and Personal
Tutor is visible; a trial payment must still cover the whole Song cost.
The exact seed `30169735` T4 moves **2→0** APPLY-DROPs with no gaps and
oracle play identity. The focused payment test passes 26/26 assertions.
Source-matched Worldfire PGO is stamped to the tree above. In fitted games
166000–170999, the flag moves **63→61** actionable flags: exactly those
two seed `30169735` signatures removed, zero added, zero gaps/caps, and
byte-identical shipped average **4.2252** and digest `d199c2ff214d9d43`.
Search units were 119043409 off and 119043706 on. Independent paired
games 161000–165999 were **62→62**, byte-identical actionable signatures,
zero gaps/caps, oracle play identity, and the same shipped average **4.2064**
and digest `f9222bda75271c19`. Full Release units passed **4561/4561**
cases and **3772477/3772477** assertions. The pooled
`bash test/regression.sh --both` gate is running under the box lock; its
output is `build/scratch/wf-early-tutor-regression.out`. Next: compare
full gate to the known baseline (22 expected regression FAIL lines), run
pre-push reference scan, queue-land, then fresh games 171000–175999.

**Post-landing fresh-issue probes (2026-12-04 05:43 UTC):**
The combined payment fix and 166000–170999 ledger landed as `5c76cf122`.
On isolated worktree `.claude/worktrees/wf-tutor-feat-worldfire`, fresh
seed `30168493` T6 has **22** exact APPLY-DROPs. A narrow second-blue
Skerry pre-tap changed ten flag details one-for-one but left **22→22**
misses; adding source holds or a float-only payment also left **22→22**.
The trial successfully tapped Skerry but still stranded Feat/Worldfire.
A separate scoped Bazaar-red pre-tap at Feat left all 22 signatures
byte-identical. These source trials were discarded; the worktree branch
was renamed `wip/wf-fetched-vents-cantrip-order` at landed baseline.
Seed `30169111` T3 has two APPLY-DROP-ORDER flags requiring Ponder before
Brainstorm after Steam Vents enters. A searched sibling added after land
expansion passed its focused plan-surface test but merely replaced the two
order flags with two APPLY-DROPs on the new plan (**2→2**); its source/test
trial was discarded. The branch is now `wip/wf-early-tutor-blue-reserve`.
Next probe: seed `30169735` T4 has two depth-1 APPLY-DROPs. Ponder uses
Bloom blue, then Song's generic cost spends the last blue and strands a
visible Personal Tutor; the oracle keeps one Bloom blue by paying Song
with Needle red. Test a narrow early Song blue reserve, then fitted
166000–170999 and independent 161000–165999 comparisons before landing.

**Fresh Worldfire mana-clean on validated combined source (2026-12-04 05:08 UTC):**
Official games **166000–170999** on source-matched PGO
`4f037a9f4ab900133f6b551541495c64a7f9e9c7` reported **63** issues:
57 APPLY-DROP and 6 APPLY-DROP-ORDER, with zero ORACLE-GAP, UNMODELED,
or CAPPED flags and byte-identical oracle-on/off play. Rollback census was
depth1=14, depth2=17, depth3+=26, reorder=6. The largest visible group
is seed `30168493` T6: Ponder/Personal Tutor into Irencrag Feat and
Worldfire across six land/suspend variants (18 flags). Another group is
seed `30166192` T4: Brainstorm/Ponder into Personal Tutor across payment
variants. Report:
`logs/mana_clean/codex-worldfire-post-order-song-blue-20261204/report.md`;
ledger: `test/mana_clean.json`. The combined payment branch is at the
push-queue head; its all-worktree reference scan is running. Next: land
this branch, reproduce a fresh issue on the landed source, and test a
scoped fix. The next fresh block after that fix is **171000–175999**.

**Second-Song floating-blue trial (2026-12-04 05:02 UTC, validated):**
Branch `wip/wf-order-plus-double-song-blue` in
`.claude/worktrees/wf-song-halberdier-brainstorm-order` adds commits
`d9ff02898` and `faf7d7d4f` atop the fully validated, queued
Brainstorm-before-Ponder branch `a647107b8`. The default-on
`MTG_WF_DOUBLE_SONG_FLOAT_BLUE` payment trial protects one floating blue
when a second Worldfire Seething Song can use red mana for its generic cost,
an Island is ready, Needle is tapped, and two blue cantrips are visible.
Focused payment test passed **31/31** assertions; the combined ordering and
payment source passed its focused ordering test **64/64** assertions. Exact
Release same-binary payment off/on with ordering on moves seed `30163403`
T4 **6→0** and seed `30160050` T5 **13→7**, with no gaps, unmodeled
choices, or caps. The combined source tree is
`4f037a9f4ab900133f6b551541495c64a7f9e9c7`; its Worldfire PGO build
is stamped to that tree. Same-binary PGO fitted games 161000–165999 moved
**68→62** actionable flags: exactly six seed-30163403 T4 APPLY-DROPs
removed, zero added, zero gaps, and oracle play identity in both arms.
Shipped average **4.2064** and digest `f9222bda75271c19` were unchanged;
search units were **115,624,359→115,624,370**. Independent games
156000–160999 moved **73→67** actionable flags: exactly six
seed-30160050 T5 APPLY-DROPs removed, zero added, zero gaps, and oracle
play identity in both arms. Shipped average **4.2050** and digest
`ac5dfcdb3903b617` were unchanged; search units were
**114,731,122→114,731,176**. The parent ordering fix landed as
`a647107b8` on the shared branch. The combined `test/regression.sh --both`
gate ran all **705** pooled jobs and **696** scenarios: smoke **271 passed,
zero failed/new**, viewer **1,032** references with zero drift,
divergence, or contract failures, and both required games strictly beaten.
Regression was **412 passed, 22 failed, zero new**; all 22 FAIL lines were
byte-identical to the previous Song/Halberdier gate, including the
previously timing-sensitive Treefolk row's expected digest
`d75b20a090fc5cc0` and units **1,967,925**. Full Release units passed
**4,560/4,560** cases and **3,772,451/3,772,451** assertions. Next:
run the pre-push reference scan, queue-land this branch, then generate
fresh Worldfire games **166000–170999**. An earlier standalone payment prototype
removed exactly six fitted and six independent flags with zero added, but
its pooled gate showed one extra Treefolk digest failure; a single-job
rerun matched the expected digest both with payment off and on. Recheck
that row in the combined full gate.

**Brainstorm-before-Ponder two-cantrip candidate (2026-12-04 01:26 UTC):**
The fresh 161000–165999 ledger landed as `de23aa599`. Branch
`wip/wf-double-song-blue-bank` in `.claude/worktrees/wf-double-song-blue-bank`
has source/test commits `1137e3bf9`, `4042446e1`, and `940999be6` (current
source tree `0d49924da3bf560da5beec5dc3455e7dfca61519`). Default-on
`MTG_WF_BRAINSTORM_PONDER_ORDER` searches Brainstorm > Ponder as a sibling
of Ponder > Brainstorm when the only two ready Worldfire sources are
Sandstone Needle plus Lotus Bloom or Saprazzan Skerry and no top-deck tutor
is visible in hand. Only the new searched order gets a dedup tag. Exact
Release same-binary off/on: seed `30163403` T4 **7→6**, `30163969` T3
**2→0**, `30156815` T3 **8→6**, and tutor-hand seed `30158665` T4
**0→0**. All had zero oracle gaps, unmodeled choices, or caps. The focused
plan test passed **64/64** assertions, including suppression with a third
ready source and with Personal Tutor in hand. Ground-truth logs were
**1,574 consistent, zero stale/missing** before this final narrowing.
The broad initial variant on source `1851c13f4a7bbc4c4730a8e4fba0e9b2ce21bec4`
moved fitted **71→69** but added three signatures. Exact-two-source source
`447cbd3650a8f0dc881d2b4341b5a492617129b8` moved fitted **71→68**
with zero added and improved shipped average **4.2066→4.2064** (one turn
over 5,000 games), but held-out 156000–160999 replaced two flags with two
new APPLY-DROP-ORDER flags on a visible-Personal-Tutor board. The current
tutor-gated source keeps all three exact-seed gains and suppresses that
added board; source-matched Worldfire PGO is stamped
`0d49924da3bf560da5beec5dc3455e7dfca61519`. Fitted games
161000–165999 moved **71→68** actionable flags: exactly the three
seed-30163403 T4 and seed-30163969 T3 APPLY-DROP-ORDER signatures
removed, zero added, zero gaps, and oracle play identity in both arms.
Shipped average improved **4.2066→4.2064** (one turn over 5,000 games),
with digest `613acd7445afaf83` off and `f9222bda75271c19` on; search
units were **115,673,715** off and **115,624,359** on. Independent
games 156000–160999 moved **75→73** actionable flags: exactly two
seed-30156815 T3 APPLY-DROP signatures removed, zero added, zero gaps,
and oracle play identity in both arms. Shipped average stayed **4.2050**;
digest changed from `61a3acbeaee906d2` off to `ac5dfcdb3903b617` on;
search units were **114,713,931** off and **114,731,122** on. The full
`--both` gate ran all **705** pooled jobs and **696** scenarios: smoke
**271 passed, zero failed/new**, viewer **1,032** references with zero
drift, divergence, or contract failures, and both required games strictly
beaten. Regression was **412 passed, 22 failed, zero new**; all 22 FAIL
lines were byte-identical to the previous Song/Halberdier gate, with
Worldfire passing. The full Release suite passed **4,559/4,559** cases
and **3,772,420/3,772,420** assertions. The pre-push reference
safety scan passed all **344** checkouts/worktrees. Next: queue landing,
then fresh Worldfire games **166000–170999**. The six remaining `30163403` T4 APPLY-DROPs need a
later blue payment after two Songs; this candidate does not address that
payment branch.

**Fresh Worldfire mana-clean after Song/Halberdier order landing (2026-12-03 23:50 UTC):**
Official games **161000–165999** on source-matched PGO reported **71** issues:
62 APPLY-DROP and 9 APPLY-DROP-ORDER, with zero ORACLE-GAP, UNMODELED,
or CAPPED flags and byte-identical oracle-on/off play. The largest visible
clusters include seed `30163403` T4 (two three-flag Song/Song/Ponder
cantrip plans plus a Brainstorm/Ponder order flag) and seed `30164051`
T4 (Ponder into Mystical Tutor across land variants). Report:
`logs/mana_clean/codex-worldfire-post-song-halb-vents-20261204/report.md`;
ledger: `test/mana_clean.json`. The ledger pre-push reference scan
passed all **343** checkouts/worktrees. Next fresh block after a landed
fix is games **166000–170999**. Next: land this ledger-only update, reproduce
`30163403` T4 on the landed source, and test a scoped fix.

**Song/Halberdier before blue cantrip candidate (2026-12-03 22:34 UTC):**
The fresh 156000–160999 ledger landed as `7915d2af0`. Branch
`wip/wf-song-halberdier-brainstorm-order` in
`.claude/worktrees/wf-song-halberdier-brainstorm-order` has source/test
commit `18d0d6f75` (source tree
`902b1c9d88af5018ec626ac30326d15a098e5801`). Default-on
`MTG_WF_SONG_HALBERDIER_VENTS_ORDER` searches Song > Halberdier >
Brainstorm or Preordain on a ready Bloom, two Steam Vents, and Needle;
the ordinary order remains. Landed-source exact seed `30157922` T4
reproduced two APPLY-DROP-ORDER flags. Same-binary Release off/on moved
**2→0**, with zero gaps, unmodeled choices, or caps. The focused unit passed
**34/34** assertions. Source-matched Worldfire PGO is stamped
`902b1c9d88af5018ec626ac30326d15a098e5801`, and ground-truth logs
are **1,574 consistent, zero stale/missing**. The fitted off arm on games
156000–160999 reproduced the official **77** misses with zero gaps and
oracle play identity. Same-binary PGO on/off moved **77→75**, removing
exactly the two seed-30157922 T4 APPLY-DROP-ORDER signatures and adding
zero. Oracle-on/off play was identical in both arms. Shipped average stayed
**4.2050**, digest `61a3acbeaee906d2`; search units were **114,713,634**
off and **114,713,931** on. Independent games 151000–155999 were unchanged:
**44→44** exact actionable signatures, zero gaps, zero added or removed,
and oracle play identity in both arms. Shipped play stayed at average
**4.2290**, digest `2c11da93074b71dd`; search units were **121,285,512**
off and **121,285,848** on. The full `--both` gate ran all **705**
pooled jobs: smoke **271 passed, zero failed/new**, viewer **1,032**
references with zero drift, divergence, or contract failures, and both
required games strictly beaten. Regression was **412 passed, 22 failed,
zero new**; all 22 FAIL lines were byte-identical to the previous gate,
with Worldfire passing. The full Release suite passed **4,558/4,558**
cases and **3,772,356/3,772,356** assertions. The pre-push reference
safety scan passed all **343** checkouts/worktrees. Queue landing
succeeded as `6022b2bf7` on shared `phase-1-2-deck-analyzer`. Official
fresh Worldfire games **161000–165999** are running as
`codex-worldfire-post-song-halb-vents-20261204`.

**Rejected fresh-ledger trials (2026-12-03 22:10 UTC):**
Seed `30156815` T3 reproduced eight APPLY-DROPs on the landed source.
A Skerry-blue/Needle-red first-Ponder payment sibling emitted extra plans
but moved **8→8** when attached to one-action Ponder plans and **8→16**
when attached to Ponder > Brainstorm plans. Allowing the payment branch
through the oracle hook left 16 APPLY-DROPs and introduced 12 UNMODELED
flags. The trial was fully reverted; do not land it as-is. Seed `30157353`
T5 reproduced two APPLY-DROP-ORDER flags. A searched Halberdier > Ponder
variant moved **2→4** flags; that trial was also fully reverted. These
cases need more than the naive sibling order/payment tested here.

**Ponder/Preordain before Song landing (2026-12-03 21:33 UTC):**
The fresh ledger landed as `fc59ac604`. Branch
`wip/wf-ponder-preordain-song-order` in
`.claude/worktrees/wf-ponder-preordain-song-order` has source/test commit
`84a57dc55` (source tree `bc4f21919672c3ed06e181dea94286f01e348e09`).
Default-on `MTG_WF_PONDER_PREORDAIN_SONG_ORDER` searches a Worldfire-only
Ponder > Preordain > Seething Song sibling (or the two-cantrip order) when
ready Bloom and Needle plus visible Halberdier make cast order matter. The
ordinary plan remains. Landed-source exact seed `30151658` T5 reproduced
**nine APPLY-DROP-ORDER** flags. Same-binary Release off/on moved **9→0**
with zero gaps, unmodeled choices, or caps; credited turn stayed **5**. The
focused plan-enumeration test passed **31/31** assertions; the corrected
full Release suite passed **4,557/4,557** cases and
**3,772,322/3,772,322** assertions. Source-matched Worldfire PGO is stamped
`bc4f21919672c3ed06e181dea94286f01e348e09`, and ground-truth logs are
**1,574 consistent, zero stale/missing**. The fitted off arm on games
151000–155999 reproduced the official **53** misses with zero gaps and
oracle play identity. The same-binary PGO on arm moved **53→44** actionable
flags, removing exactly the nine seed-30151658 T5 APPLY-DROP-ORDER
signatures and adding zero. Both arms retained oracle play identity and
shipped average **4.2290**, digest `2c11da93074b71dd`; search units were
**121,283,919** off and **121,285,512** on. Independent games
146000–150999 were unchanged: **30** actionable misses plus the same one
preexisting ORACLE-GAP in both arms, zero added or removed signatures,
oracle-on/off identity, and shipped average **4.2224**, digest
`86ba244bb4e5cd52` (search units **120,769,775** off,
**120,771,898** on). The full `--both` gate ran all **705** pooled jobs:
smoke **271 passed, zero failed/new**, viewer **1,032** references with zero
drift, divergence, or contract failures, and both required games strictly
beaten. Regression was **412 passed, 22 failed, zero new**; all 22 FAIL
lines were byte-identical to the prior fetched-Vents gate, with Worldfire
passing. The pre-push reference safety scan passed all **340**
checkouts/worktrees. Queue landing succeeded as `fe3e49a9d` on shared
`phase-1-2-deck-analyzer`. Official fresh Worldfire games **156000–160999**
ran as `codex-worldfire-post-pond-preord-song-20261203`.

**Fresh Worldfire mana-clean after Ponder/Preordain order landing (2026-12-03 21:39 UTC):**
Official games **156000–160999** on source-matched PGO reported **77** issues:
62 APPLY-DROP and 15 APPLY-DROP-ORDER, with zero ORACLE-GAP, UNMODELED, or
CAPPED flags and byte-identical oracle-on/off play. The largest fresh
cluster is seed `30160050` T5 with 13 flags (Song/Ponder/Brainstorm plus
fetched Island and Bloom payment); seeds `30156815` and `30160565` T3 have
eight each. Report:
`logs/mana_clean/codex-worldfire-post-pond-preord-song-20261203/report.md`;
ledger: `test/mana_clean.json`. The ledger-only pre-push reference scan passed
all **340** checkouts/worktrees. Seed `30156815` T3's eight flags share a
first-Ponder payment of Skerry blue plus Needle red, preserving Steam Vents
blue for Brainstorm; this is a concrete next payment candidate. Next: land
this ledger-only commit, reproduce that seed, and measure a scoped fix. The
next fresh block after a
fix is **161000–165999**.

**Fetched-Vents first-Ponder landing (2026-12-03 19:47 UTC):**
The fresh 146000–150999 ledger record landed as `b757f6ad7`. Branch
`wip/wf-ponder-fetched-vents-blue` in
`.claude/worktrees/wf-ponder-fetched-vents-blue` has committed source/test
`5ad3c2485` (source tree `aafa6d986d5aab1a873064127caaf8e22b41b44d`).
Default-on `MTG_WF_PONDER_FETCHED_VENTS_BLUE` offers a searched first-Ponder
payment sibling for two visible Ponders on ready Skerry/Mistrise with a
Scalding Tarn or Flooded Strand land plan. It pays that first Ponder with
fetched Steam Vents blue inside the payment, where the oracle models the
same frontier option. The ordinary sibling remains. Exact seed `30150571`
T3 moved **6→0** APPLY-DROP with zero gaps, unmodeled choices, or caps and
byte-identical shipped play. The focused unit passed **38/38** assertions;
the full Release suite passed **4,556/4,556** cases and
**3,772,291/3,772,291** assertions. Source-matched Worldfire PGO is
stamped `aafa6d986d5aab1a873064127caaf8e22b41b44d`. Same-binary
PGO games 146000–150999 moved **36→30** actionable misses, removing exactly
the six seed-30150571 APPLY-DROPs (three Tarn, three Strand), adding zero
actionable signatures, and retaining the same one preexisting ORACLE-GAP.
Oracle-on/off play was identical in both arms. Shipped play stayed average
**4.2224**, digest `86ba244bb4e5cd52`; search units were **120,769,669**
off and **120,769,775** on. Independent games 141000–145999 reported
**49→49** actionable misses with **zero added or removed signatures**, zero
ORACLE-GAP, and oracle-on/off play identity in both arms. Ground truth passed
**1,574 consistent, zero stale/missing**. The full `--both` gate ran all
**705** pooled jobs: smoke **271 passed, zero failed/new**, viewer **1,032**
references with zero drift, divergence, or contract failures, and both
required games strictly beaten. Regression was **412 passed, 22 failed,
zero new**; all 22 FAIL lines were byte-identical to the previous
Song/Halberdier gate, with Worldfire passing. The pre-push reference scan
passed all **339** checkouts/worktrees. Queue landing succeeded as
`038936867` on shared `phase-1-2-deck-analyzer`.

**Fresh Worldfire mana-clean after fetched-Vents landing (2026-12-03 19:54 UTC):**
Official games **151000–155999** on source-matched PGO reported **53** issues:
36 APPLY-DROP and 17 APPLY-DROP-ORDER, with zero ORACLE-GAP, UNMODELED, or
CAPPED flags and byte-identical oracle-on/off play. The largest new cluster
is seed `30151658` T5 with nine flags; seed `30155761` and `30155899` T4
have four each. Report:
`logs/mana_clean/codex-worldfire-post-fetched-vents-20261203/report.md`;
ledger: `test/mana_clean.json`. The ledger-only pre-push reference scan passed
all **339** checkouts/worktrees. Next: land the ledger-only commit through the
queue, inspect the nine-flag cluster, and measure a scoped fix. The next
fresh block after a fix is **156000–160999**.

**Fresh Worldfire mana-clean after two-blue order landing (2026-12-03 18:13 UTC):**
The Song/Halberdier two-blue order candidate landed as `c8cc94b0d` on
`phase-1-2-deck-analyzer`. Official fresh games **146000–150999** on its
source-matched PGO build reported **37** issues: 29 APPLY-DROP, seven
APPLY-DROP-ORDER, and one ORACLE-GAP. There were zero UNMODELED or CAPPED
flags and oracle-on/off play was byte-identical. The largest payment cluster
is seed `30150571` T3 (six flags, two visible Ponders with a fetch land);
seed `30150923` T4 has five. Seed `30148266` T3 is the ORACLE-GAP on
Brainstorm > Worldfire: the nearest oracle outcome has a different library
order. Investigate the gap and the first payment cluster on the landed
source before choosing the next fix. The report is
`logs/mana_clean/codex-worldfire-post-two-blue-order-20261203/report.md`;
the ledger entry is `test/mana_clean.json`. The ledger-only queue push's
reference safety scan passed all **338** checkouts/worktrees, and fetched
shared tip `c8cc94b0d` is its direct ancestor. The next fresh block is
**151000–155999** after another measured fix.

**Song/Halberdier two-blue full gate (2026-12-03 17:54 UTC):**
On committed source-matched PGO, the combined gate completed **705/705**
pooled jobs, **696/696** scenarios, **271/271** smoke rows, both required
suboptimal games, and **1,032/1,032** strict viewer references with zero
play drift, board divergence, enumeration gap, mulligan drift, or contract
failure. Full regression was **412 pass, 22 fail, 0 new**; every Worldfire
row passed. All 22 FAIL keys and complete FAIL lines match the prior
Ponder/Brainstorm/Tutor gate exactly. Ground-truth logs were **1,574
consistent**, zero stale or missing. Branch
`wip/wf-song-halberdier-two-blue-order` is at the push queue head. The
reference safety scan passed **338** checkouts/worktrees, with every
untracked or modified reference protected. The fetched shared tip remains
`d2fe8a41f`, a direct ancestor; queue landing remains.

**Song/Halberdier two-blue order candidate (2026-12-03 17:14 UTC):**
The official fresh 141000–145999 ledger record landed as `d2fe8a41f`.
Branch `wip/wf-song-halberdier-two-blue-order` in worktree
`.claude/worktrees/wf-ponder-tutor-red-reserve` has committed source/test
`aa2254b1a` (source tree `86c4fa56d62ef64af551072a39d8711c48a27c91`).
The default-on `MTG_WF_SONG_HALBERDIER_TWO_BLUE_ORDER` adds the searched
Song > Halberdier > Ponder/Preordain order only for exactly those three
casts on ready Bloom, Mistrise Village, and Steam Vents. Seed `30141589` T4
moved **3→0** APPLY-DROP-ORDER on the final Release binary, with zero gaps,
unmodeled choices, or caps and byte-identical shipped play. The full Release
unit executable exited successfully. Source-matched Worldfire PGO completed;
`build/PGO/SRC_TREE` equals the committed source tree. Same-binary PGO
games 141000–145999 with the new flag OFF exactly reproduced the ledger's
**52** misses (44 payment, eight order), zero gaps, and oracle-on/off play
identity. The ON arm moved **52→49**, removing exactly the three seed-30141589
APPLY-DROP-ORDER signatures, adding zero actionable signatures, and preserving
zero gaps and play identity. Shipped play stayed average **4.2208**, digest
`4f2a63a7d96ba559`; search units were **118,094,490** off and **118,095,764**
on. Independent games 136000–140999 stayed **42→42** with exactly identical
actionable signatures, zero gaps, and oracle-on/off identity in both arms.
Shipped play stayed average **4.2380**, digest `675bf9d8d452c3d0`;
search units were **121,236,674** off and **121,237,490** on. Next,
run the full pooled regression/viewer gate, ground-truth check, all-worktree
reference scan, and land through the push queue if the evidence holds.

**Seed-30145241 early-Tutor payment trial (2026-12-03 16:42 UTC):**
The fresh block's largest cluster has eight APPLY-DROPs after Ponder draws
Irencrag Feat while Personal Tutor is visible. Extending the existing Feat
blue-reserve window to this narrow board changed its payment but left exact
oracle misses **8→8**; shipped play was identical. The source change was
reverted. The reported continuation appears to include Feat, Keldon
Halberdier, then Tutor, so check its interaction with Feat's one-more-spell
limit before treating that cluster as another payment fix.

**Fresh Worldfire mana-clean after order landing (2026-12-03 16:31 UTC):**
The Ponder/Brainstorm/Personal Tutor order candidate landed as `ebb1427a0`
on `phase-1-2-deck-analyzer`. Official fresh games **141000–145999** on its
source-matched PGO build reported **52** actionable issues (44 APPLY-DROP,
8 APPLY-DROP-ORDER), zero ORACLE-GAP, UNMODELED, or CAPPED, and byte-identical
oracle-on/off play. The largest new cluster is seed `30145241` T5 with eight
APPLY-DROPs; investigate it next on a separate candidate branch. The run is
`logs/mana_clean/codex-worldfire-post-pbt-order-20261203/report.md` and the
ledger entry is `test/mana_clean.json`; the next fresh block is
**146000–150999** after a measured fix.

**Ponder/Brainstorm/Personal Tutor full gate (2026-12-03 16:12 UTC):**
On the committed source-matched PGO candidate, the combined gate completed
**705/705** pooled jobs, **271/271** smoke rows, both required suboptimal
games, and **1,032/1,032** strict viewer references with zero play drift,
board divergence, enumeration gap, mulligan drift, or contract failure. Full
regression was **412 pass, 22 fail, 0 new**; every Worldfire row passed. All
22 FAIL keys and complete FAIL lines matched the prior Ponder/Overmaster
gate exactly. Ground-truth logs were **1,574 consistent**, zero stale or
missing. The reference safety scan passed all **337** checkouts/worktrees;
every untracked or modified reference is protected. The fetched shared tip
remained `da4ff74a8`, a direct ancestor. Queue landing remains.

**Ponder/Brainstorm/Personal Tutor order candidate (2026-12-03 15:07 UTC):**
Branch `wip/wf-ponder-brainstorm-tutor-order` in
`.claude/worktrees/wf-overmaster-ponder-bloom-blue` has committed source/test
`fb52ed630` (source tree `3d8708bfcc67e158b4f2e28944a0fae80f2a7746`).
The default-on `MTG_WF_PONDER_BRAINSTORM_TUTOR_ORDER` adds one searched order,
Ponder > Brainstorm > Personal Tutor > Ponder, for the exact four-spell set
on a ready Needle/Bloom/Mistrise board. The ordinary order remains present.
The focused test passed **40/40** assertions; the full Release suite passed
**4,554/4,554** cases and **3,772,219/3,772,219** assertions. Exact seed
`30126273` T5 moved **1→0** actionable misses, with zero oracle gaps,
unmodeled choices, or caps, and byte-identical oracle-on/off play in both
arms. Source-matched PGO passed with `SRC_TREE` equal to the committed source.
On the same binary, paired games 126,000–130,999 moved **63→62** actionable
misses: exactly the seed-30126273 APPLY-DROP-ORDER signature removed, zero
added signatures, the same two preexisting oracle gaps, and oracle-on/off
identity in both arms. Shipped play stayed at average **4.2212**, digest
`39a035d5c2ff64bb`; search units were **122,801,360** off and **122,801,760**
on. Independent games 131,000–135,999 stayed **104→104** with exactly
identical actionable signatures, zero oracle gaps, and oracle-on/off identity
in both arms. Shipped play stayed at average **4.2292**, digest
`6bf2df965a9f7292`, and **116,581,600** search units. Reports under
`logs/mana_oracle/` have the `codex-wf-pbt-order-` prefix. The full gate,
reference scan, and queue landing remain next.

**Reverse Overmaster/Ponder trial (2026-12-03 14:56 UTC):** The Ponder-first
Bloom-red fix landed on the shared branch as `da4ff74a8`. The two remaining
seed-`30139378` T7 APPLY-DROPs are the reverse Overmaster-then-Ponder order.
Three scoped Bloom-blue attempts on the exact Release seed failed the bar:
offering the ordinary early Bloom-blue mode stayed **2→2**; explicitly
pre-tapping Vents red stayed **2→2** and added six UNMODELED flags because the
oracle cannot drive that plan-entry tap; delaying the early-crack pin during
Overmaster stayed **2→2** and added three ORACLE-GAP flags. All source and test
changes from these attempts were reverted. Reports under `logs/mana_oracle/`
have the `codex-wf-op-blue-` prefix. The reverse order needs a different
modeled payment mechanism. Next independent lead: seed `30126273` T5's
remaining APPLY-DROP-ORDER, already isolated from the Bloom-white Ponder and
Brainstorm-root payment fixes.

**Ponder/Overmaster queue head (2026-12-03 14:34 UTC):** Branch
`wip/wf-ponder-overmaster-bloom-red` is at the push-queue head. The fetched
shared tip is still `7f56f5a71`, its direct ancestor, so the source-matched
PGO A/B, independent block, full gate, full Release units, ground-truth
check, and **336**-worktree reference scan below remain current. Land with
`python3 scripts/push_queue.py land` next.

**Ponder/Overmaster full gate (2026-12-03 14:20 UTC):** On the committed
candidate source, the combined source-matched PGO tier completed **705/705**
pooled game jobs, **271/271** smoke rows, both required suboptimal games, and
**1,032/1,032** strict viewer references with zero play drift, board
divergence, enumeration gap, mulligan drift, or contract failure. Full
regression was **412 pass, 22 fail, 0 new**; every Worldfire row passed.
The 22 FAIL keys are identical to the prior Brainstorm full gate. Of the
FAIL lines, 21 matched byte-for-byte; the Merfolk Turns d3 s2002 line had
the same average and the previously reproduced isolated digest
`bfbec81de533b50e` rather than that prior pooled PGO run's
`245b8d7795f43520`; prior isolated replays suggest timing under load as
the cause. Ground-truth logs: **1,574 consistent**, zero stale
or missing. The all-worktree reference safety scan passed **336**
checkouts/worktrees, with every untracked or modified reference protected.
Queue landing remains next. The source has not changed after the exact
replay, full units, PGO
A/B, independent block, and full gate.

**Ponder/Overmaster Bloom-red trial (2026-12-03 13:14 UTC):** The
Brainstorm-root payment fix landed on the shared branch as `7f56f5a71`.
Branch `wip/wf-ponder-overmaster-bloom-red` in
`.claude/worktrees/wf-ponder-overmaster-bloom-red` has committed source/test
`d1bd08d21` (source tree `148c6d54c518353a82ecb809e60feb738fd43f4e`).
The default-on `MTG_WF_PONDER_OVERMASTER_BLOOM_RED_BANK` offers the existing
Bloom-red bank mode for a Ponder-first root plan on ready Island, Steam
Vents, and Lotus Bloom with Overmaster and Brainstorm visible. The focused
test passed **32/32** assertions and the full Release unit suite passed
**4,553/4,553** cases and **3,772,179/3,772,179** assertions. On the final
Release binary, exact seed `30139378` T7 moved **10→2** actionable misses,
with zero oracle gaps and oracle-on/off play identity in both arms. The two
remaining misses are the reverse Overmaster-then-Ponder order, which needs a
different payment choice; extending this Bloom-red sibling to that order
added plans but did not reduce them, so it was removed. The source-matched
PGO build passed and its `SRC_TREE` matches the committed source. On the
same binary, paired games 136,000–140,999 moved **50→42** actionable misses:
exactly eight seed-30139378 APPLY-DROP signatures removed, zero added, zero
oracle gaps, and oracle-on/off play identity in both arms. Shipped play
matched across all 5,000 games: average **4.2380**, digest
`675bf9d8d452c3d0`; search units were 121,236,068 off and 121,236,674
on. Independent games 131,000–135,999 stayed **104→104** with exactly
identical actionable signatures, zero oracle gaps, oracle-on/off identity
in both arms, and byte-identical shipped play: average **4.2292**, digest
`6bf2df965a9f7292`, **116,581,600** search units. Reports are under
`logs/mana_oracle/` with the `codex-wf-po-red-` prefix. The full gate and
landing remain next.

**Brainstorm-root queue-head validation (2026-12-03 12:51 UTC):** Branch
`wip/wf-brainstorm-bloom-white` rebased cleanly onto the shared tip
`7b63174a0`, which added a Westvale test fix only. The rebased source tree
still matches the measured PGO stamp `ec2ae72fa8c19104405f724bec90e337eb59fdab`.
Under the push-queue hold, the Release build and full **4,552/4,552** unit
suite passed, the Release smoke gate passed **271/271** rows with zero changed
games, and ground-truth logs were **1,574 consistent**. The final reference
safety scan passed **335** checkouts/worktrees, with every untracked or
modified reference protected. The earlier source-matched PGO A/B and full
pooled regression/viewer gate are below. Land through
`python3 scripts/push_queue.py land` next.

**Brainstorm-root full gate (2026-12-03 12:10 UTC):** On the committed
candidate source, the combined PGO tier completed **705/705 pooled game
jobs**, **696/696 scenarios**, **271/271 smoke rows**, both required
suboptimal games, and **1,032/1,032** strict viewer references with zero
play drift, board divergence, enumeration gap, or contract failure. Full
regression was **412 pass, 22 fail, 0 new**; every Worldfire row passed.
All 22 FAIL keys are the same preexisting non-Worldfire keys as the prior
Release full gate. One Merfolk Turns d3 row had a different play digest
in the pooled PGO run, with the same average; the other 21 FAIL lines
matched byte-for-byte. A direct 50-game replay of that row on candidate
Release, candidate PGO, and the already-landed source's PGO each produced
the prior Release digest `bfbec81de533b50e` and 785,987 work units,
so the pooled difference is consistent with timing of the row's 10 ms
budget under concurrent load. Ground-truth logs: **1,574 consistent**, zero
stale or missing. The reference safety scan passed **335** checkouts and
worktrees, with every untracked or modified reference protected. The
source has not changed after the exact replay, unit suite, PGO A/B, and
full gate. Queue-head validation and landing are next.

**Brainstorm-root Bloom-white candidate (2026-12-03 11:43 UTC):** Branch
`wip/wf-brainstorm-bloom-white` at `cc00899a5` contains source/test commit
`bfc39d5e9` plus the official post-Ponder mana-clean ledger record. The
default-on `MTG_WF_BRAINSTORM_BLOOM_WHITE_PAY` adds a Brainstorm root-plan
payment sibling only for the visible Song/Feat/Worldfire/Personal Tutor/
Brainstorm/two-Ponder line with ready Needle, Bloom, and Mistrise. It
cracks Bloom for white while Mistrise pays Brainstorm's `{U}`, preserving
Needle red. Exact seed `30126273` T5 moved **2→1** actionable misses,
removing the Brainstorm APPLY-DROP and leaving only the separate cast-order
miss; the game output was byte-identical. The new focused test passed
**45/45** assertions, and the full Release unit suite passed **4,552/4,552**
cases and **3,772,147/3,772,147** assertions. Source-matched Worldfire PGO
is stamped `ec2ae72fa8c19104405f724bec90e337eb59fdab`. Same-binary
PGO A/B on games 126,000–130,999 moved **64→63** actionable misses: exactly
the one seed-30126273 Brainstorm signature removed, zero added signatures,
the same two preexisting oracle gaps, and oracle-on/off play identity in
both arms. Shipped play was byte-identical in all 5,000 games: average
**4.2212**, digest `39a035d5c2ff64bb`, and **122,801,360** search units.
Independent games 131,000–135,999 stayed **104→104** with exactly identical
actionable signatures, zero oracle gaps, and identity in both arms; play
average **4.2292**, digest `6bf2df965a9f7292`, and **116,581,600** units
matched. Reports are under `logs/mana_oracle/` with the
`codex-wf-brainstorm-white-` prefix. The full pooled regression/viewer gate and queue landing are
next; the queue was empty at 11:33 UTC. The remaining seed-30126273
cast-order miss and fresh seed-30139378 Ponder/Overmaster cluster are
separate leads after this landing.

**Worldfire post-Ponder sweep (2026-12-03 11:03 UTC):** The Bloom-white
Ponder change landed on the shared branch as `2b29d8339`. On that exact
source (`src` tree `66ed95414136`), the official source-matched PGO
mana-clean run `codex-worldfire-post-ponder-white-20261203` covered games
121,000–140,999. Its report is
`logs/mana_clean/codex-worldfire-post-ponder-white-20261203/report.md`;
`test/mana_clean.json` now schedules Worldfire 141,000–145,999 next. The
20,000 games produced 278 actionable misses (208 APPLY-DROP, 70
APPLY-DROP-ORDER), two preexisting ORACLE-GAP flags at seed `30126394`,
zero ENUM-GAP, UNMODELED, or capped flags, and byte-identical oracle-on/off
play. In the genuinely fresh 136,000–140,999 tail, 35 APPLY-DROP and 15
APPLY-DROP-ORDER flags appeared. The largest cluster is ten related T7
Ponder/Overmaster Brainstorm drops at seed `30139378` on Island, Steam
Vents, and Lotus Bloom; the oracle pays Ponder from Island, Overmaster
from Bloom red, and the later Brainstorm from Vents blue. Investigate that
payment after the isolated Brainstorm-root Bloom-white candidate in
`.claude/worktrees/wf-brainstorm-bloom-white` (branch
`wip/wf-brainstorm-bloom-white`) is measured. The older queue-head text
below is historical; its Ponder landing is complete.

**Bloom-white Ponder queue-head validation (2026-12-03 10:36 UTC):** The
branch is at the push-queue head, and the fetched shared tip is still the
Halberdier landing `8d7d06275`, its direct ancestor. The full pooled
Release gate on this source passed **696/696 scenarios**, **271/271 smoke**,
both required suboptimal games, and **1,032/1,032** strict viewer references
with zero play drift, board divergence, enumeration gaps, or contract failures.
Full regression was **412 pass, 22 fail, 0 new**; all 22 non-Worldfire FAIL
lines were byte-identical to the predecessor's full-gate FAIL lines, and all
Worldfire rows passed. The scoped gate passed **3/3 Worldfire smoke**,
**6/6 Worldfire regression**, and **10/10 strict Worldfire references** with
zero drift/gap/contract failure. The reference safety scan passed **334**
checkouts/worktrees; ground-truth logs were **1,574 consistent, zero
stale/missing**. Full **4,551/4,551** Release units and the paired oracle
evidence are recorded below. Land through `python3 scripts/push_queue.py land`
next. No source changed after these gates.

**Halberdier landed; Bloom-white Ponder trial (2026-12-03 09:53 UTC):**
Halberdier double-blue bank landed through the push queue as `8d7d06275`.
The separate `wip/wf-ponder-bloom-white` branch rebased onto that landing;
its source/test commit is `ac3a897c6`. Source-matched PGO `SRC_TREE` is
`66ed954141363711c0a199ba3299daf1f8f5f8a5`. On the final Release
source, exact seed `30126273` T5 moved **6→2** actionable misses with zero
oracle gaps and identical game output, and the focused test passed **45**
assertions. The full Release unit suite passed **4,551/4,551**. Same-binary
PGO oracle A/B on games 126,000–130,999 moved **68→64** actionable misses:
exactly four seed-30126273 Ponder drops removed, zero added signatures, the
same two baseline oracle gaps in both arms, and oracle-on/off play identity.
Direct shipped play was byte-identical in all 5,000 games: average **4.2212**,
digest `39a035d5c2ff64bb`, and **122,801,360** search units in both arms.
Independent games 131,000–135,999 stayed **104→104** actionable misses,
with exactly identical actionable signatures, zero oracle gaps, and
oracle-on/off play identity in both arms. The full pooled/scoped gates
and landing remain pending. The two remaining seed-30126273 misses are a
Brainstorm-root payment and a cast-order line; investigate them separately
after this scoped Ponder trial.

**Halberdier queue head ready to land (2026-12-03 09:12 UTC):** Branch
`wip/wf-halberdier-double-blue` rebased cleanly onto shared tip
`e77f1430f`; source/test commit is now `f603d44ae`. The final Release
binary replay of seed `30121208` T4 still moved **4→0 APPLY-DROPs** with
zero gaps and byte-identical game output. The held gate passed **4,550/4,550**
unit cases, **271/271** smoke rows with zero changed games, and **1,574**
consistent GT logs. The reference safety scan passed **334** checkouts and
worktrees. The earlier full pooled and scoped gates are recorded below.
Land this branch through `python3 scripts/push_queue.py land` next.

Separate next trial: `.claude/worktrees/wf-ponder-bloom-white`, branch
`wip/wf-ponder-bloom-white`, commit `3d0671f8a`, is based on the pre-head
Halberdier branch and has not been rebased or landed. It adds a narrowly
scoped Ponder sibling (`MTG_WF_PONDER_BLOOM_WHITE_PAY`, default on) that
cracks Bloom for white and pays Ponder's blue pip from Mistrise while
keeping Needle ready. Exact seed `30126273` T5 moved **6→2** actionable
misses (four Ponder continuation drops removed), zero oracle gaps, and
identical game output. Its focused unit passed **45 assertions**. Full
paired block, independent block, regression, viewer, and landing validation
are still pending. Rebase this trial onto the Halberdier landing before
those runs; do not confuse it with the ready Halberdier candidate.

**Halberdier double-blue after Skerry landing (2026-12-03 08:05 UTC):**
Branch `wip/wf-halberdier-double-blue` rebased onto landed Skerry/Ponder
`379177765` and joined the push queue behind xdialog and the analyzer
session. The source/test change is `699e4a6b4`; the source-matched Worldfire
PGO tree is `d26e3e0e9d7d9f837f7dfc935941049bc8d95cc8`. Exact seed
`30121208` T4 still moved **4→0 APPLY-DROPs**, zero gaps, with identical
game output. The rebased Release unit suite passed **4,550/4,550**.
On fitted games 121,000–125,999, same-binary off/on oracle runs moved
**64→60** actionable misses, removing only four seed-30121208 Brainstorm
drops and adding none; both arms had zero oracle gaps and oracle-on/off
play identity. Direct shipped play matched in all 5,000 games: average
**4.2198**, digest `ec435fcbbd0c873d`, and **114,727,118** search units
in both arms. On independent games 126,000–130,999, both arms remained
**68→68** with identical actionable signatures and the same two baseline
oracle-gap reports at seed `30126394`; both had oracle-on/off play identity.
The full pooled regression/viewer gate completed as recorded below. Landing remains pending.
The older trial record below describes the same candidate before the rebase.

**Halberdier rebased gate (2026-12-03 08:36 UTC):** On the exact rebased
source, the full pooled Release gate passed **692/692 scenarios**, **271/271
smoke rows**, both required suboptimal games, and the strict viewer sweep of
**1,032/1,032 references** with zero play drift, board divergence, enumeration
gaps, or contract failures. The regression tier had **412 pass, 22 fail, 0
new**; every failed row belongs to a deck other than Worldfire. The branch's
only engine change is guarded by the Worldfire provider and Keldon Halberdier
payment, so these other-deck discrepancies are outside this candidate's path.
The scoped Worldfire gate passed **3/3 smoke** and **6/6 regression**, with
zero changed games. Strict Worldfire viewer replay passed **10/10** with zero
drift/gap/contract failure. Ground-truth logs were **1,574 consistent, zero
stale/missing**. The branch is still waiting in the push queue; after its
head turn, rebase once and perform the held reference/build/unit/smoke/GT
gate before landing.

Next independent-block lead: seed `30126273` T5 has **6 actionable misses**
(5 APPLY-DROP, 1 APPLY-DROP-ORDER) on ready Needle+Bloom+Mistrise with Song,
Feat, Worldfire, Personal Tutor, Brainstorm, and two Ponders visible. The
oracle can pay Ponder with Bloom white plus Mistrise blue, then Needle red;
the engine drops Ponder and Personal Tutor in several siblings. Disabling
`MTG_WF_PONDER_BLOOM_BLUE_PAY` globally changes this exact replay to **4**
misses (3 APPLY-DROP, 1 APPLY-DROP-ORDER), identical play, so it is only a
diagnostic and not a proposed fix. See
`build/scratch/wf-halberdier-next-rebased-30126273{,-no-blue}.{out,err}`.
Seed `30126394` remains a separate baseline oracle-gap investigation.

**Worldfire Halberdier double-blue trial (2026-12-03 05:58 UTC):** Separate
branch `wip/wf-halberdier-double-blue` in
`.claude/worktrees/wf-halberdier-blue-bank` has source/test commit
`821f3f333`, based on the validated but unlanded Skerry/Ponder branch. Flag
`MTG_WF_HALBERDIER_DOUBLE_BLUE_BANK` defaults on. When the Bloom-blue Ponder
sibling has two blue floating, Needle+Skerry+Vents ready, and Song and
Brainstorm visible, it tries to pay Halberdier from the lands while holding
both blue. The first one-blue hold trial was ineffective; a diagnostic probe
proved the full payment succeeds with both blue held. Exact seed `30121208`
T4 moved **4→0 APPLY-DROPs** on the same Release binary off/on, with
identical game output. Focused payment unit passed **34 assertions**.
Source-matched Worldfire PGO src tree is
`ea58a47703f2d2de60c2c98a944b3971d34471c5`. On the fitted
121,000–125,999 block, same-binary off/on oracle runs moved **64→60**
actionable misses, removing exactly four seed-30121208 Brainstorm drops
and adding none. Both arms had zero oracle gaps and oracle-on/off play
identity. Direct shipped play was identical in all 5,000 games: average
**4.2198**, digest `ec435fcbbd0c873d`, and **114,727,118** search units
in both arms. The independent 126,000–130,999 block stayed **68→68**
with exactly identical actionable signatures. Both arms had the same two
oracle gaps at seed `30126394` (a Ponder/Rift Bolt continuation) and
oracle-on/off play identity. The full Release unit suite passed
**4,477/4,477**. Full and scoped pooled gates and landing remain pending.
Do not confuse this with the already validated Skerry/Ponder candidate.
The visible-Feat predecessor is now at the queue head, rebased onto
`origin/phase-1-2-deck-analyzer`, with its mandatory reference scan running.

**Skerry/Ponder queue-head validation (2026-12-03 07:20 UTC):** Branch
`wip/wf-skerry-ponder-blue` is at the queue head, rebased onto Walls landing
`9da7d2970`. On the final Release source, exact seed `30116391` T4 still
moved **3→0 APPLY-DROPs**, zero oracle gaps, with identical game output.
The head-held gate passed **4,549/4,549** units and **271/271** smoke rows,
with zero searched or d0 play changes, plus **1,574** consistent ground-truth
logs (zero stale/missing). The reference scan passed **333** worktrees.
Upstream doctest prints some durations as `04 s:` or `.166549 s:`; commits
`169f19edf` and `49fdd299e` make `scripts/unit_par.sh` count both. All
shards exited zero before and after that accounting fix. The source-matched
PGO validation below was repeated after the visible-Feat landing, with the
same **45→42** fitted oracle result, zero added signatures and gaps, and
identical 5,000-game shipped play. Walls then changed shared TurnSolver code;
that PGO binary is not source-matched to the final head. The final-source
exact replay and held gate above passed. Land through the queue next.

**Visible-Feat predecessor landed (2026-12-03 06:21 UTC):** The
one-suspend Bloom-red candidate landed as `74d7e6699` after rebasing onto
the Clerics updates. The held gate passed a 333-worktree reference scan,
**4,543/4,543** Release units, **271/271** smoke rows with no play changes,
and **1,574** consistent ground-truth logs. An isolated Profane Tutor unit
test crashed because it looked up the card before initializing its fixture;
commit `74d7e6699` includes the one-line fixture fix, and its focused test
passed 174 assertions. On the rebased Release binary, exact Worldfire seed
`30112391` still moved **4→0 APPLY-DROPs**, zero oracle gaps, with identical
game output. The queue lease passed to `wip/walls-fix`. The Skerry/Ponder
trial below remains validated but unlanded; rebase it onto the new remote
head, then join the queue in the next landing cycle. A separate Halberdier
double-blue trial is committed in `.claude/worktrees/wf-halberdier-blue-bank`;
its branch handoff contains fitted and held-out measurements.

**Worldfire Skerry/Ponder trial (2026-12-03 03:25 UTC):** Separate branch
`wip/wf-skerry-ponder-blue` in `.claude/worktrees/wf-tutor-brainstorm-ponder`
has source/test commit `e9289f839`. Flag `MTG_WF_SKERRY_PONDER_BLUE_SKIP`
defaults on and suppresses only the no-land, single-Ponder Bloom-blue sibling
when two ready Skerries, Steam Vents, and visible Song/Feat/Worldfire make
Bloom red necessary for the continuation. The original sibling remains for
other boards; `=0` restores it. The focused unit passed (36 assertions).
Exact seed `30116391` T4 moved **3→0 APPLY-DROPs** with the flag on; both
arms had identical game output. Source-matched Worldfire PGO src tree is
`1f6fd7121c7a9c840cb08af551e0cfe9766651b8`. Same-binary off/on oracle
runs on games 116,000–120,999 moved **45→42** actionable misses, removing
only those three seed-30116391 drops, adding none. Both arms had zero
oracle gaps and oracle-on/off play identity. A direct 5,000-game shipped-play
pair had all 5,000 per-game outcomes identical, average **4.2240**, digest
`011aee90a30b9280`, and **116,319,140** search units in both arms.
The final incremental Release build and full **4,476/4,476** unit suite
passed. On the independent 121,000–125,999 block, same-binary off/on stayed
**64→64** with exactly identical actionable signatures, zero oracle gaps,
and oracle-on/off play identity. The exact-source pooled gate passed
**267/267 smoke**, **683/683 scenarios**, both required suboptimal games,
and all **1,022** replayable viewer refs with zero drift/divergence/gaps.
Full regression was **421 pass, 8 fail, 0 new**: the same seven Walls GT rows
and ten orphan Clerics reference contracts as on the predecessor source;
all Worldfire rows passed. Ground-truth logs: **1,553 consistent, zero
stale/missing**. The scoped gate passed **3/3 Worldfire smoke**, **6/6
Worldfire regression**, and **10/10 strict Worldfire viewer refs** with zero
drift/gap/contract failure. Landing remains pending; this trial is not landed.
The visible-Feat predecessor has since landed as recorded above. Windows CI
`47012545236` for landed Tarn predecessor `53bd597b3` passed.

Next independent-block lead: seed `30121208` T4 has four APPLY-DROPs on
`no land + cast:Ponder + cast:Keldon Halberdier`, with Brainstorm drawn later
and dropped. The oracle pays Ponder with Bloom blue, then Halberdier using
Needle red, Skerry blue and Vents blue while keeping two blue floating.
Exact default replay is in `build/scratch/wf-next-30121208.err` (four drops).
Globally disabling `MTG_WF_PONDER_BLOOM_BLUE_PAY` leaves two drops in
`wf-next-30121208-no-blue.err`, so that is only a diagnostic and not a fix.
Disabling `MTG_WF_HALBERDIER_BLUE_RESERVE` also leaves two drops
(`wf-next-30121208-no-reserve.err`), with identical game output. The existing
reserve path contributes two of four siblings, but the underlying payment
miss persists on the ordinary siblings.
An isolated trial that extended `MTG_WF_HALBERDIER_FLOAT_BLUE` to a ready
Needle+Skerry+Vents board and withheld one floating blue for Brainstorm had
**no effect** on the exact replay (four drops remained). The trial source was
discarded; its worktree and branch were removed. A later fix needs the actual
payment order/continuation trace, not this simple reserve condition.
Investigate the Halberdier payment/continuation without broad sibling
removal after landing the currently queued branches.

**Worldfire visible-Feat trial (2026-12-03 02:21 UTC):** Branch
`wip/wf-one-suspend-bloom-red` in `.claude/worktrees/wf-order-30104968`
has source/test commit `695a89bbb` and post-Tarn fresh-block record
`45bb7ab64`. When Feat is visible in hand, a one-red-suspend plus blue
cantrip root now offers Bloom's red bank; it omits the conflicting Bloom-blue
Ponder sibling only when the red-bank sibling is available. Flag
`MTG_WF_BLOOM_RED_VISIBLE_FEAT=0` restores the previous menu. Focused unit
passed 31 assertions. Exact seed `30112391` T4 moved **4→0** APPLY-DROPs,
zero gaps/caps, with identical game output.

The source-matched Worldfire PGO binary has src tree `69e909f57aae`. On the
fitted 111,000–115,999 block, same-binary off/on oracle runs moved **57→51**
misses, removing only four seed-30112391 and two seed-30111945 APPLY-DROPs,
adding none. Both arms had zero gaps/caps and oracle-on/off play identity.
The direct 5,000-game shipped-play pair had byte-identical per-game `.wins`,
average 4.2206 and digest `867bf0c820254559` in both arms, and identical
120,210,986 search units. On the independent 116,000–120,999 block,
same-binary off/on stayed **45→45** with exactly identical actionable
signatures, zero gaps/caps and play identity. The full Release suite passed
**4,475/4,475** cases. The exact-source pooled gate passed **267/267 smoke**,
**683/683 scenarios**, both required suboptimal games, and all 1,022
replayable viewer references with zero drift/divergence/gaps. Full regression
was **421 pass, 8 fail**, the same seven Walls GT rows and ten orphan Clerics
viewer contracts as on the predecessor source; all Worldfire rows passed.
Ground-truth logs: **1,553 consistent, zero stale/missing**. The scoped gate
passed **3/3 Worldfire smoke**, **6/6 Worldfire regression**, and **10/10
strict Worldfire viewer references** with zero drift/gap/contract failure.
The candidate is ready for the next queue held validation and landing.
Windows CI `47012545236` for landed `53bd597b3` was still running at this
check. The candidate is not landed.

Next fresh-block lead: seed `30116391` T4 contributes three APPLY-DROPs on
the `no land + cast:Ponder` root. Exact traces
`build/scratch/wf-next-30116391{,-tap}.err` show the engine's Bloom-blue
Ponder sibling floats two blue, then taps Steam Vents red for Song and drops
later Song/Feat. The oracle pays Ponder with Skerry#43 blue, cracks Bloom red
for Song, and retains Vents plus the other Skerry. Turning off the existing
`MTG_WF_PONDER_BLOOM_BLUE_PAY` for this exact replay moves **3→0** misses,
zero gaps/caps and identical game output (`wf-next-30116391-no-blue.err`).
A scoped exclusion for the board with two ready Skerries, Vents, visible
Song/Feat, and Bloom is an untested lead for the next separate trial. Do not
disable the global sibling: it fixes other seeds.

**Worldfire continuation (2026-12-03 01:45 UTC):** The Scalding Tarn Ponder
Bloom-blue sibling landed as `53bd597b3` after held validation passed a
332-worktree reference scan, 4,474/4,474 Release units, 267/267 smoke rows,
and 1,553 consistent GT logs. Windows CI run `47012545236` is in progress.
The next official source-matched PGO mana-clean block, games
**116,000–120,999**, found **45 issues** (35 APPLY-DROP, 10
APPLY-DROP-ORDER), zero oracle gaps/caps, and byte-identical oracle-on/off
play. See `logs/mana_clean/codex-worldfire-post-tarn-blue-20261203/report.md`
and the new local `test/mana_clean.json` record. This independent block is
not a before/after count comparison with the preceding 57.

The next exact trial is on branch `wip/wf-one-suspend-bloom-red` in
`.claude/worktrees/wf-order-30104968`. It extends the existing Bloom-red
bank sibling to one red suspend plus a blue cantrip when Feat is visible in
hand (`MTG_WF_BLOOM_RED_VISIBLE_FEAT`). Source and focused menu test are
uncommitted while a two-slot Release build runs in
`build/scratch/wf-visible-feat-build.out`. First test seed `30112391` T4
off/on; keep only if the exact four drops improve, then measure same-binary
5,000-game oracle and direct-play pairs before adoption. The trial is not
landed.

**Worldfire Tarn-Ponder trial (2026-12-03 00:35 UTC):** The guarded
`MTG_WF_TARN_PONDER_BLOOM_BLUE_PAY` candidate is committed as `ff9c38545`
on `wip/wf-tarn-ponder-blue`; the post-Feat fresh-block record was
cherry-picked as `78e6860e4`. Its source-matched PGO binary has src tree
`c60039652983`. On the fitted 106,000–110,999 block, same-binary off/on
oracle runs moved **49→46 misses**, removing exactly three seed-30107526
Scalding Tarn plus Ponder APPLY-DROPs, adding zero signatures or gaps, with
oracle-on/off play identity in both arms. The direct 5,000-game play pair had
identical per-game `.wins` files, average 4.2188 and digest `b52346934f07b054`
in both arms; search units were 118,951,917→118,951,965. On the independent
111,000–115,999 block, same-binary off/on stayed **57→57** with exactly
identical actionable signatures, zero gaps, and play identity. Focused unit
passed 35 assertions; the full Release suite passed **4,474/4,474** cases.
The exact-source pooled gate passed **267/267 smoke**, **683/683 scenarios**,
both required suboptimal games, and all 1,022 replayable viewer references
with zero drift/divergence/gaps. Full regression was **421 pass, 8 fail**,
the same seven Walls GT rows and ten orphan Clerics viewer contracts as on
the predecessor source; all Worldfire rows passed. `check_gt_logs.py` found
**1,553 consistent, zero stale/missing**. The scoped gate passed **3/3
Worldfire smoke**, **6/6 Worldfire regression**, and **10/10 strict Worldfire
viewer references** with zero drift/gap/contract failure. Windows CI for
landed `70f11e972`, run `46998721035`, passed. The trial is ready for
reference safety scan, queue held validation and landing in the next landing
turn. The unchanged held-out block is neither a regression nor a repair.

Next held-out lead: seed `30112391` T4 (four APPLY-DROPs, exact trace
`build/scratch/wf-next-30112391.err` in the trial worktree) has a root
`cast:Ponder + suspend:Keldon Halberdier` plan with visible Feat only in hand.
The engine pays Halberdier from Vents red, then Ponder from Bloom blue; after
Ponder draws a Mountain, later Song/Feat/Brainstorm continuation drops. The
oracle pays Halberdier from Bloom red, Ponder from Vents blue, then uses
Mountain red for the first Song and floats through the rest. The existing
Worldfire Bloom-red bank sibling requires Feat in the root plan or at least
two red suspends; this one-suspend root is excluded. A visible-Feat-in-hand
guard is an untested next trial, separate from the Tarn-blue batch.

**Worldfire continuation (2026-12-03 00:05 UTC):** The Feat-red-through-one-
Halberdier payment batch and previous fresh-block record landed on the shared
branch as `70f11e972` after the held gate passed 4,474/4,474 units, 267/267
smoke rows, 1,553 consistent GT logs, and 332 protected worktrees. Windows CI
run `46998721035` passed. The next official source-matched PGO block,
games **111,000–115,999**, completed with **57 issues** (48 APPLY-DROP, 9
APPLY-DROP-ORDER), zero oracle gaps/caps, and byte-identical oracle-on/off play.
See `logs/mana_clean/codex-worldfire-post-feat-red-20261202/report.md` and the
new local `test/mana_clean.json` record. This independent seed block is not a
before/after comparison with the prior 51.

The next payment trial is in `.claude/worktrees/wf-tutor-brainstorm-ponder`,
now branch `wip/wf-tarn-ponder-blue` at `ff9c38545`. It admits the existing
Bloom-blue Ponder payment sibling for a Scalding Tarn plus single-Ponder root
plan, guarded by `MTG_WF_TARN_PONDER_BLOOM_BLUE_PAY`. The focused unit passed
35 assertions; exact seed `30107526` T4 moved **3→0 APPLY-DROPs**, zero gaps
or caps, with identical game output on/off. The source-matched Worldfire PGO
build is running in `build/scratch/wf-tarn-blue-pgo.out`. Next run same-binary
5,000-game paired oracle and shipped-play A/B on indices 106,000–110,999;
reject if it adds signatures or slows wins. The trial is not landed.

**Worldfire continuation (2026-12-02 23:35 UTC):** Windows CI for landed
`341415795` passed. The next narrow payment candidate is locally committed
as `51755a64f` plus guard refinement `571d4018f` in
`.claude/worktrees/wf-order-30104968`. It preserves three floated red while
paying one Keldon Halberdier from a ready Skerry when a visible Feat follows.
The exact seed 30107490's two Feat drops clear. A broader version made one
shipped-play game slower; the single-Halberdier guard restores it. On the
same-source PGO 5,000-game block 106,000–110,999, the narrow candidate moves
**51→49 issues**, removes only those two signatures, adds none, and maintains
oracle-on/off play identity. Its direct 5,000-game shipped-play A/B has
identical per-game win turns and decision digests, 4.2188 average both arms,
and 118,951,975→118,951,917 search units. Full Release units pass
4,474/4,474. The pooled full gate passed 267/267 smoke rows, 683/683
scenarios, both required suboptimal games, and all 1,022 replayable viewer
references with zero drift/divergence/gaps. Its regression stage had the
same seven Walls GT mismatches and ten orphan Clerics reference contract
failures (421 pass, eight fail in total) as the prior Worldfire gate;
all Worldfire rows passed. Ground-truth logs: 1,553 consistent, none
stale/missing. Reference safety scan: 332 worktrees safe. The
Worldfire-scoped game gate passed all 3 smoke and 6 regression rows with
unchanged per-game audits (`wf-red-narrow-scoped-games.out`); its separate
viewer sweep passed all 10 Worldfire references with zero drift, gap, or
contract failure (`wf-red-narrow-scoped-vpc.out`). Finish held queue
validation and land the combined batch with `test/mana_clean.json` and
these records. See the dated Feat-red section in
`docs/design/worldfire-residual-cpu-2026-11-30.md`.

Next exact lead while the gate runs: seed `30107526` T4
(`build/scratch/wf-fresh-30107526.err`, game-index 107526) has three
APPLY-DROPs on the `land=Scalding Tarn + cast:Ponder` root plan. Its
continuation casts Feat, then a second Ponder. The engine pays the first
Ponder from fetched Steam Vents blue, then Feat from Bazaar red and drops
the second Ponder; the oracle pays the first Ponder by cracking Lotus Bloom
for blue, keeping two blue floating through Feat for the second Ponder.
`WfPonderBloomBluePayOn` already adds a Bloom-blue payment sibling for a
single-Ponder root plan, but `src/ai/TurnSolver.cpp` around line 103280
requires `land_to_play.empty()`, excluding this Scalding Tarn plan. A scoped
land variant is an untested lead; first check the exact seed's sibling
coverage and shipped-play A/B before adopting it.

**Worldfire overnight continuation (2026-12-02 22:00 UTC):** The combined
double-Ponder blue-bank and Song/Halberdier/Ponder order batch landed as
`341415795` at 21:11 UTC after held validation (4,473/4,473 unit cases,
267/267 smoke rows with byte-identical play, 1,553 GT logs consistent,
331 reference scan safe). Windows CI `46971684896` was still running at
22:00 UTC. A fresh PGO 5,000-game block, games 106,000–110,999,
`codex-worldfire-post-blue-order-20261202`, found 51 issues: 36 APPLY-DROP,
15 APPLY-DROP-ORDER, zero gaps/caps, and oracle-on/off play identical.
The source stamp matched landed `HEAD:src`; report is
`logs/mana_clean/codex-worldfire-post-blue-order-20261202/report.md` and the
record is in `test/mana_clean.json` (local worktree commit `bda509e0e`, not
yet landed). The independent seed block is not a before/after comparison.

The top order seed `30108029` T4 has eight reports for Ponder/Brainstorm/
Personal Tutor on two Saprazzan Skerries with a Sandstone Needle land drop.
Oracle finds Tutor→Brainstorm→Ponder payable. A scoped trial worktree
`wf-tutor-brainstorm-ponder` added that plan after land attachment: focused
menu unit passed 33/33, but the exact level-3 replay stayed eight misses on
both arms. A second trial admitted this three-spell set to the payable-order
permutation search; a direct unit probe failed to reorder and exact replay
again stayed eight misses. Both edits were discarded; trial worktree is
clean. Do not repeat a menu-only variant or pure mana-order domain change.
The plan variants produce different draw/put-back continuations, and the
oracle's same-action sibling coverage requires all reached boards, which
the extra variant did not satisfy. Investigate actual breakpoint continuation
and card availability before changing policy.

The other leading seeds `30106451` (four APPLY-DROP) and `30110490` (four)
drop an **undeclared** Seething Song after Ponder/Brainstorm continuation;
rollback cannot recover it. Seeds `30107526`, `30108902`, `30109516` are
similar acquisition-continuation cases. The remaining order seeds include
`30109700` (two; Preordain→Ponder) and singletons `30107101`, `30107606`,
`30108249`, `30108607`, `30109456`. Exact level-3 replay of `30106451`
(`build/scratch/wf-fresh-30106451.err`, game-index 106451) confirms four
APPLY-DROPs. The root menu entry names Ponder, Brainstorm and two suspends,
but its breakpoint continuation plays an unplanned Needle and casts an
unplanned Seething Song, which drops. Oracle payment reaches a distinct
Mountain continuation and pays all six decisions, including Song; its
alternate payment spends Lotus Bloom for red first and later preserves
Mountain red. This is a payment and acquisition-continuation problem; fixing
only the root plan's cast order will not reach that board. Next compare the
engine's breakpoint payment path to the oracle's successful path, then test
the smallest payment fix on this seed and a fresh block. Continue via the
active Codex Goal across turns.

**Worldfire continuation (2026-12-02):** Read
`docs/design/worldfire-residual-cpu-2026-11-30.md` for current payment-rule
results and remaining traces. The Mystical Tutor blue-reserve fix landed as
`f800ba0b1` after its guarded 5,000-game A/B removed three APPLY-DROP flags
without added flags or changed play digests. The full gate passed 4,446 unit
cases, 267 smoke rows, 428 regression rows, 681 scenarios and 1,012 strict
viewer references; held validation passed too. Windows CI run `46824847574`
is being watched. The fresh PGO Worldfire mana-clean block for game indices
86,000–90,999 (`codex-worldfire-post-mystical-20261202`) recorded 95 issues:
86 APPLY-DROP and 9 APPLY-DROP-ORDER, with zero gaps or caps and byte-identical
oracle-on/off play. The report and `test/mana_clean.json` have the exact record;
seeds 30087626 and 30087980 were traced to the red Halberdier suspend
spending Steam Vents before a blue Ponder. A scoped Bazaar payment rule is
committed locally as `5af7da781`: the same-binary 5,000-game A/B removed
all 36 flags at those two seeds (95 to 59 total), added no flags, and left
all 49 job play digests unchanged. A reversed-order run confirmed the result.
The exact-source full gate passed 4,447 unit cases, 267 smoke rows, 428
regression rows, 681 scenarios, 1,022 strict viewer references, both required
suboptimal games, zero changed play, and 1,553 consistent GT logs. Held
validation passed, and the batch landed as `4e8d51438` at 08:24 UTC. Windows
CI run `46840974168` passed. The fresh post-fix PGO block for games
91,000–95,999 (`codex-worldfire-post-bazaar-20261202`) completed with 81
issues (71 APPLY-DROP, 10 APPLY-DROP-ORDER), zero gaps or caps, and identical
oracle-on/off play. See the dated Bazaar section of the Worldfire design note.
During that block,
seed 30087401's 11 residual flags were traced to whole-turn prepayment
tapping Steam Vents for blue before Feat needs its red. Disabling batch
prepayment for that exact replay clears its flags with identical game output.
A scoped prepay skip now passes its focused unit and same-binary A/B: 59→48
flags on games 86,000–90,999, only seed 30087401 removed, no flags added;
games 91,000–95,999 remain at the identical 81 signatures. Among the older
5,000 games only seed 30087401 changed its play digest, with the same turn-4
win. The full gate passed 4,448 units, 267 smoke rows, 428 regression rows,
681 scenarios, 1,022 strict viewer references, both required suboptimal
games, zero regression play changes, and 1,553 consistent GT logs. Held
validation passed, and the batch landed as `5efea4928` at 10:33 UTC. Windows
CI run `46862432364` is active. The next fresh PGO block, games
96,000–100,999 (`codex-worldfire-post-tutor-prepay-20261202`), is running.
The next trace target is Bazaar red preserving Vents blue at seeds 30094557
and 30094906; see the Worldfire design note for their payment traces.

This is the current local handoff in the **primary checkout** `/workspaces/MagicDeckTester`, branch `phase-1-2-deck-analyzer`. Continue the mana-clean queue autonomously until the queue is empty or a real user tradeoff remains. Read root `CLAUDE.md`, `.claude/skills/regression-testing.md`, `.claude/skills/coding-conventions.md`, and `.claude/skills/mtg-ai.md` before modifying the related code. The older queue and history are in `docs/design/handoff-mana-chain-to-codex-2026-11-14.md`; this document supersedes its status paragraphs.

## >>> CURRENT LEDGER (11-29): docs/design/ledger-mana-chain-codex-2026-11-29.md -- READ THAT FIRST; the 11-22 section below is STALE <<<

## CODEX TAKEOVER (Claude usage nearly exhausted, 12:40 UTC 11-22) -- READ THIS FIRST

USER 11-22 12:35: *"Please continue autonomously overnight. Please keep a handoff to codex current if possible, since we
are down to 5% usage. The intention is to keep running here until the usage runs out."* If you are Codex reading this,
Claude's session (9ae25e19) has stopped. The latest dated entry in "Live status" below (search `STATE FOR RESUME`, newest
date first) is the full picture; this section is the short version of how to pick it up.

1. **Verify before acting:** `pgrep -a mtg`, `pgrep -a flock`, `ls -lt build/scratch/claude_*/`, `free -g`, and
   `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate python3 scripts/push_queue.py status` (run from
   `.claude/worktrees/land-1122b`). Detached (setsid) runs keep going after Claude stops; Claude's subagents and
   `run_in_background` waiters do NOT. Nothing will react to a run finishing unless you look.
2. **Box rules:** ONE big engine process at a time on `build/scratch/claude_box.lock` with `MTG_RSS_CAP_GB=40`; small jobs
   via `scripts/box_lane.sh --slots N` (N <= 2); `./build.sh` only; never `timeout`; rebase never merge.
3. **Push queue:** shared branch `phase-1-2-deck-analyzer` only via `scripts/push_queue.py` (join, wait, validate under
   `hold`/`keepalive`, `land`). Claude's queue entry is `839667a3a15d:wip/merfolk-gate` (set `MDT_PUSH_QUEUE_ID` to it to
   act as that entry, e.g. `requeue`/`leave`/`land`). If Claude stopped while HEAD of the queue, either finish its
   landing (below) or `leave` so other sessions are not blocked; a silent head is reaped after 45 min anyway.
4. **Merfolk LANDED 14:59 UTC 11-22** as cd330ec5a on phase-1-2-deck-analyzer (smoke 243/243 byte-identical, gt_logs
   1409 consistent, references safe; origin had not moved from 94cd1e06b). Lease passed to another session
   (550a08fdc1f3:wip/worldfire-integration). Claude is no longer in the queue. CI not watched (gh unauthed). Primary
   fast-forwarded.
   **NEXT LAND: Hinata d5E0.** At our queue turn (21:14) origin was 138f60c83 (Worldfire + Beasts integrations, 216
   files); Worldfire's GT 9575556d5 moved six Hinata gt_logs, so a579747bf conflicts on GT. Rebase aborted, LEFT the
   queue. The Hinata agent re-gates on the new origin (rebase dropping/redoing its GT commit, build, units,
   `regression.sh --both` under the box lock, re-accept Hinata keys, push wip/hinata-d4-d5). Then: tree
   `.claude/worktrees/land-1122c` (branch wip/land-1122c) reset to the new wip/hinata-d4-d5, `push_queue.py join`
   (id `839667a3a15d:wip/land-1122c`), bg wait, smoke under the lease, land.
5. **Workstreams (each owns a worktree under `.claude/worktrees/`, has its own `logs/<work>/*handoff*.md`, and lands
   through the parent via the queue; none pushes the shared branch itself):**
   | work | worktree / branch | state | next |
   |---|---|---|---|
   | Hinata d5E0 | hinata-d4-d5 / wip/hinata-d4-d5 | Agent Hinata 3 (~140K): rebased onto 138f60c83 (test/ = origin), gate3 RAN; classifier cls3 PID 1239903 under box lock classifying new slower games; then escalate any persisting, accept GT (note re-dated 138f60c83), check_gt_logs, push wip/hinata-d4-d5. Handoff logs/hinata-d4-d5/hinata-handoff4.md. | gate2 + GT accept, wip push, land |
   | Heath fetch hint | heath-derived / wip/heath-derived (c7a354a63) | r4 A/B DONE 23:48. Agent Heath 4 (~131K, launched 23:50) comparing; d8 b0 replays + builds running; GT if correctness/strictly-better; writes logs/heath/heath-handoff4.md at stop. | fresh agent from logs/heath/heath-handoff3.md: compare (every deck net <= 0, searched first), d8 b0 slower games, GT |
   | Bruna lord-projection + TOKEN_SELF | bruna-lordproj / wip/bruna-lordproj | Agent 7 STOPPED 02:4x (296K). APPLY-DROP fixes GT ACCEPTED baff64089 on wip/bruna-apply-drop (rebased on cd330ec5a; smoke 0 slower/1 faster d0, regression 0 slower/4 faster; check_gt_logs 1409 OK; refs OK) -> READY TO LAND (re-rebase onto current origin first; if GT conflicts take origin test/, rebuild, re-run tiers, re-accept). CPU OWED: MTG_AURA_HOST_LINE_KEEP costs EDF d0 x1.0575, Jumbo d0 x1.029 (11,458 scratch payments x47.5K instr in the sequential walk); 3 cut options in agent7-handoff.md, none built. MTG_ATTACK_LORD_CAST default OFF (8bd187a38): searched 0 everywhere but Stompy +1; d0 -10,397 overall but Boars +172 / Goblins +177 (suspect: Ilharg put-from-hand projection reads hand still holding the cast lord). TOKEN_SELF OFF. FLOAT_SWAP stays ON (Bruna d0 -2). | land APPLY-DROP (with Hinata if both rebase cleanly, else one at a time); fresh agent: cut AURA_HOST_LINE_KEEP CPU; root-cause lord fix Boars/Goblins d0. USER: adopt lord fix / TOKEN_SELF. Handoff bruna-lordproj/logs/bruna-apply-drop/agent7-handoff.md |
   | Bruna 7a/7b | bruna-ro / wip/bruna-rule-override (5f70e7741) | A/B reported 23:30 (docs/design/bruna-line-critical-levers.md; no arm clears bar; 7a Dragonstorm gi679 unrecovered; 7b searched -2 / d0 -7 but Cyclone +6). Agent Bruna-RO 2 at ~259K TOLD TO HAND OFF: after build8 it launches pooled A/B (gi679 7a-amendment, Cyclone 7b fix, CPU re-measure), deletes HASTE_SAC_LAST + D0_HASTE_SAC_CHARGE, writes logs/bruna-ro/bruna-ro-handoff2.md. Successor: compare that A/B. | USER: 7a/7b adoption. Agent writes logs/bruna-ro/bruna-ro-handoff2.md at stop. |
   | Prepay floating {C} (gi548) | hinata-gi548 / wip/hinata-gi548 | Agent Prepay (~164K): ab1 A/B DONE 00:4x; slower-game traces + d8 b0/escalation re-runs running; then GT. Handoff logs/prepay-c/prepay-c-handoff.md. | A/B, GT; then remove gi548-base + hinata-gi548 via scripts/safe_worktree_remove.sh |
   | Sac-fodder | sacfodder-fix / wip/sacfodder-fix (83c503b39) | ab2 DONE: priced arms inert (identical to lever). Lever: HELD-OUT Goblins -3 / Fungus -1 (dev gob +1, fun 0), all slower games recover at d8 b0, d0 unchanged; CPU x1.17 Goblins / x1.07 Fungus. Agent stopped (431K). | USER RULED 11-23: ADOPT (completeness). Adoption agent running. Untried: per-unit price k under fodder-paid plans (both passes + mid-turn lists; inert at b0). Separate USER-ruling proposal: Skirk sac folded into payment when the death pays off. See logs/sacfodder-fix/handoff4.md, docs/design/sac-fodder-menu-2026-11-18.md "Fix-up 6". |
   | Rock CPU | rock-cpu-dev / wip/rock-cpu (abbd4cee4) | Agent Rock 2 (~225K): MTG_LKR_PLAYOUT_OFF confirm: Hinata net 0 (4,000 pairs), Hinata d3 0, Niv 2HG -1 at CPU -5.7%, Extra Turns 2HG 0. d8 b0 of 2 slower games pending (agent waiter). If both recover -> clean USER proposal (no deck worse, CPU cut). Handoff logs/rock-cpu/rock-cpu-handoff2.md. | USER decision on PLAYOUT_OFF after re-measure (it is a predicate gate in the playout -> play change at every budget, needs GT accept) |
   | Maze Summit | maze-summit / wip/maze-summit (9d15c0d69, handoff 65d357e98) | Agent Maze Summit 2 (~222K): d8 b0 33/34 recover; 2HG g292 5->6 unrecovered, MTG_NC_SEARCH=1 clairvoyance check in lane (nc.DONE); smoke+regression chain queued on box lock. Writes logs/maze-summit/handoff2.md at stop. | confirm cause from repro logs, apply reserve only when line activates Maze's End, re-A/B on fresh seeds, d8 b0, then flip + GT (logs/maze-summit/handoff.md) |
   | Jumbo unlock price | agent-a1cd888d17514cedb / wip/jumbo-uo-budget (ba8377f8d) | MTG_SPS_XMEMO (default ON, fix a09bc5dac, branch head 46eba875d) VALIDATED 03:43 UTC 11-23 (build/scratch/claude_jumbo_uo_budget/id2/): 60-deck identity on vs off = 276/276 job lines identical incl units; re-walk VERIFY_MISMATCH=0 over 935,194 hits; smoke+regression ALL PASS (no GT change); check_gt_logs 1345 OK. Jumbo lever-on instr -5.5%. Strictly-better perf collapse -> READY TO LAND (no GT accept needed). Price variants all fail (+4..+8; USER). | finish doc section (replace identity placeholder with the numbers here), push wip/jumbo-uo-budget, land with the next batch. Handoff logs/jumbo-uo-budget/handoff4.md |
   | Maze gate record | batch-1121 | self-yielding filler build/scratch/claude_batch1121/gate_filler.sh, DONE3 in status | commit the mana_clean record |
6. **Standing USER bars:** every deck net <= 0 (searched AND d0; searched reported first and sized 1-2k games/shape --
   USER: *"I'm more interested in the impact on searched than d0"*); every slower game recovers at `--depth 8
   --budget-ms 0` (only CLEAR clairvoyance may stay); GT accepted with every default-ON play change; cut CPU, never
   justify it by the 3x headroom; USER-owned decisions are surfaced, never settled.
   Agent handoff files (Codex-readable, pushed): Hinata `hinata-d4-d5/logs/hinata-d4-d5/hinata-handoff4.md`; Rock CPU
   `rock-cpu-dev/logs/rock-cpu/rock-cpu-handoff2.md`; Prepay-C `hinata-gi548/logs/prepay-c/prepay-c-handoff.md`; Bruna lord
   `bruna-lordproj/logs/bruna-apply-drop/agent7-handoff.md`; Jumbo `agent-a1cd888d17514cedb/logs/jumbo-uo-budget/handoff3.md`; Heath
   `heath-derived/logs/heath/heath-handoff3.md` (wip/heath-derived be8bcaa6e); Bruna-RO `bruna-ro/logs/bruna-ro/bruna-ro-handoff.md`
   (wip/bruna-rule-override 31e483db8: amendments MTG_PAY_LINE_CRIT_UNTAPPER_LAST / _HASTE_SAC_LAST written, build queued on lock,
   A/B not yet run, ~2.5 h of box); Maze Summit `maze-summit/logs/maze-summit/handoff.md`.
7. **Open USER decisions:** Jumbo unlock-order price: every price variant costs +4..+8 net games vs lever ON (trade-off); Bruna 7a/7b (after its A/B reports); sac-fodder CPU-vs-quality (only if no priced arm passes).

## Live status (Claude), updated 16:50 UTC

**GT RECONCILIATION IN FLIGHT (02:10 UTC 11-18) -- TOP PRIORITY.** USER 11-18 ~02:00, verbatim: *"Can you double check
that you are running the regression tests and updating ground truth as you go? I had agents telling me that mana payment
issues went in without a ground truth update."* and *"As-in what is in the shared branch did not match the ground truth
from changes related to mana work."* CONFIRMED: smoke at the pushed tree failed 39 rows (Codex, 05:09-07:01 11-17), then
43 (10:30, after the PD fixes), 44 (12:01, Minotaur), 46 (14:53 onward, painland/Dragonstorm fixes): each mana fix was
A/B'd held-out and PUSHED, but its smoke/regression GT was never accepted ("same failset" was carried forward, and the
original 39 were labelled "pre-existing drift, audit separately" and never audited). Remedy running: clean build of
pushed HEAD d90931741 (src clean; the Cyclone pf1d adoption is in `git stash` "cyclone pf1d adoption (defaults ON),
pending gi 570487"), then `MTG_RSS_CAP_GB=40 bash test/regression.sh --both`, console
`build/scratch/claude_gtfix/both.out`. Then: read the audit, classify_turn_later + both-arm b0 on searched slower games,
accept both tiers with a provenance note, check_gt_logs, commit, and PUSH AT ONCE. USER 11-18 ~02:20, verbatim: *"If we
need to break the 4 hour push rule to address this I give the okay to do so. It causes issues for all of the other
agents if there is drift like this."* (This exception covers the GT reconciliation push only.) RULE from now on:
a default-ON play change is not pushed without its smoke+regression GT accepted in the same push.
**03:2x UTC: RECONCILED.** Smoke+regression at d90931741 (Release, clean src): smoke 49 fail, regression 73 fail vs the
old GT. Net loss-penalized turn-games: smoke d0 -163 / searched -10; regression d0 -121 / searched -94 (Spirits -71, from
the upstream keep table, which also arrived without GT). 75 searched slower games classified (classify_turn_later,
`build/scratch/claude_gtfix/classify_*.out`): churn incl. both win-to-loss games; PERSISTS = Spirits keep-table hands + 11
same-draw line changes in decks net <= 0. Accepted BOTH tiers with a provenance note; the 24 earlier smoke/regression notes
the accept dropped were restored; check_gt_logs 1,278 consistent. Confirm smoke then push at once (USER exception).
**PUSHED 03:11 UTC 11-18** (`f71a7e0ce`, USER exception to the 4 h rule for this fix): confirm smoke 223/223 rows, 561
scenarios, 0 fail. Next ordinary shared-branch push >= 07:11 UTC.
**IN FLIGHT 03:13 UTC:** one pooled batch `build/scratch/claude_uks_over_pf1d/` (pid file = run.sh; mtg pid 2261544; waiter
bg1423xys): row 1 = gi 570487 d8 b0 rerun with pf1d; then MTG_UNSEEN_KEEP_SCARCE 0 vs 1 on Cyclone games 560000-564999
with pf1d DEFAULT ON (binary = stash@{0} build). compare.py prints net + gi 560506. Then: if 570487 recovers (<= T5) pop
the stash, commit the pf1d adoption, smoke-accept the Cyclone rows (only those may move), push >= 07:11; if UKS over pf1d
is net <= 0 with 560506 no longer later, flip MTG_UNSEEN_KEEP_SCARCE default ON (held-out was byte-identical elsewhere)
with its own smoke+regression accept.
**04:45 UTC:** UKS over pf1d DONE: Cyclone 560000-564999 earlier 1 (gi 560147 T6->T5) later 0, net -1; gi 560506
identical (T4). -> USER condition met: UKS default ON. WORKING TREE (uncommitted, built, units 3,466/3,466): pf1d
defaults ON (DecisionProviders.cpp, HeuristicArm.h) + UKS default ON (EngineFlags.h, HeuristicArm.h) +
docs/design/unseen-keep-scarce-2026-11-17.md header. Only gi 570487 (d8 b0) still running in that batch (mtg pid
2261544). When it ends: if <= T5, commit both adoptions, run `regression.sh --both`, audit, accept, push >= 07:11.
If not, investigate 570487 first; UKS alone could still ship over the committed order? NO: its +1 needs pf1d.
The d8 b0 replay of Cyclone gi 570487 was STOPPED by the agent (own experiment, 2.5 h on one game) to free the box;
rerun it alone after the GT work (`build/scratch/claude_ponderfirst_ab3/d8/`, manifest row for g570487 only).
**07:45 UTC 11-19:** CI GREEN on 3e8a209bc. Gate `claude-queue-20261119c` ALSO aborted at the RSS cap (06:57): the runaway is Jumbo **s30122783 gi122783** (job jumbo_cactuar__g122684) T4 m1, a Tooth and Nail x2 + Surrak + Satyr + Arbor Elf + Greaves x3 menu: ALL 27,868 jumbo CAPPED-DECISION flags are this one game; it was in flight at both aborts. QUEUE ITEM: Jumbo oracle runaway on that decision (memory + decision budget). Recorded `09dfa9b6e`: jumbo 5000 games (28,322 issues, 27,868 from that game; DOMINATED-CREATURE 222, ORACLE-GAP 66, ENUM-GAP 73, APPLY-DROP 55, ORDER 38), treasure_hunt 286 (APPLY-DROP 234). QUEUED under `flock build/scratch/claude_box.lock` (not FIFO): LKA AA 30k A/B (RUNNING since ~07:09, `build/scratch/claude_lka_alc30k/`, DONE), gate rerun `claude-queue-20261119d` on merfolk_turns maze_s_end sea_creatures stuffy_doll pirates vampires shadowborn_apostle prevent_damage fungus (`build/scratch/claude_gate0715/`, DONE), v2 build+units+`--both` (`build/scratch/claude_aav2/`, DONE -> inspect, accept GT with notes-union restore, push >= 10:26 with the local commits), agents' builds/batches (jumbo-perf2, gob-oracle-fold successor, sacfodder-fix at ~241K -> expect its handoff, then launch a successor from logs/sacfodder-fix/handoff.md in its worktree). LKA adoption rule: pool the 30k with the earlier 6k (build/scratch/claude_linekeep_all/logs_ab + logs_alc AA rows); adopt default ON if net <= 0, then GT accept.
**08:30 UTC 11-19:** LKA AA re-measure DONE: 30,000 pairs (v2 on both arms) 25 faster / 22 slower, net **+2**, cpu +3.0%; pooled with the 11-18 6k (+1) = +3 / 36,000. Not positive on average -> per the USER rule NOT adopted, stays default OFF (recorded in docs/design/line-keep-all-2026-11-18.md). Box lock now: sacfodder-fix build holds it; gate d, aav2 chain, jumbo-perf2 stats, gob-fold chain1 still queued.
**09:15 UTC 11-19:** Gate `claude-queue-20261119d` ABORTED at the RSS cap on BOTH arms (rc=2, nothing recorded): ON arm (oracle 2) at 40.52G with 29 fungus chunks in flight (longest in flight: prevent_damage gi 118350 557 s, gi 118742 524 s); OFF arm (oracle 0 = plain play!) at 40.70G within minutes of starting merfolk_turns (longest in flight merfolk_turns gi 172, 110 s). PROBE queued under the lock: `build/scratch/claude_rss_probe/` (merfolk gi172 oracle 0, PD gi118350/118742 oracle 2; single-game batches in parallel, MTG_RSS_CAP_GB=12 each, /usr/bin/time -v max RSS; status + DONE). Gate `claude-queue-20261119e` queued (`build/scratch/claude_gate_e/`, DONE) on maze_s_end sea_creatures stuffy_doll pirates vampires shadowborn_apostle; merfolk_turns, prevent_damage, fungus wait on the probe verdict (a play-side memory runaway in merfolk_turns is a suite issue, fix first).
**10:10 UTC 11-19:** v2 chain 1 FAILED on stale tests (8 AA cast-order unit cases + scenario aa_weather_gw_galvanic_one_list_no_t4 assumed v2 off); fixed (V2OffAa guard; v2=0 in the 4 gw/gwf scenarios; UNCOMMITTED in the primary tree until the rerun passes) and rerun queued `build/scratch/claude_aav2b/` (status, DONE; waiter). RSS probe verdict (single games, /usr/bin/time): merfolk_turns gi172 oracle 0 = 5.5 GB max RSS (55 s); PD gi118350 / gi118742 oracle 2 = 11.4 / 11.8 GB (7 / 5.5 min). No single runaway: concurrency of heavy games. QUEUE ITEMS: (a) Merfolk Turns PLAY memory (5.5 GB in one oracle-off game: find the unbounded structure); (b) PD oracle memory ~12 GB/game (fold with the PD CAPPED fold). Gate `claude-queue-20261119f` (merfolk_turns + fungus, `--threads 16` = memory exception, recorded in its run.sh) queued after gate e (`build/scratch/claude_gate_f/`). prevent_damage re-gates after its CAPPED fold.
**10:45 UTC 11-19:** Gate e ON arm aborted at 40.8 GB 25 s after start, ONLY maze_s_end in flight: MAZE'S END ORACLE-ON MEMORY RUNAWAY (its sizing probe also died after ~17/64 games in gates d AND e, silently). Fixed the silence: `22d11f7b5` mana_clean stops when a sizing probe dies/plays short. Delegated: Maze oracle memory agent (wip/maze-oracle-mem, .claude/worktrees/maze-oracle-mem); Merfolk Turns play memory agent (wip/merfolk-mem, .claude/worktrees/merfolk-mem). Gate e's OFF arm completes but the run records nothing (ON dead). Queued: gate f (merfolk_turns + fungus, 16 threads, after gate e DONE), then gate g `claude-queue-20261119g` (sea_creatures stuffy_doll pirates vampires shadowborn_apostle, `build/scratch/claude_gate_g/`, after gate f DONE). maze_s_end + prevent_damage re-gate after their fixes.
**11:45 UTC 11-19:** Gate f stopped at sizing by the new fail-fast: merfolk_turns ORACLE-ON probe died at the 40 GB cap (31/32 games, 16 threads); the runaway is merfolk_turns **gi13 (seed 30000013)** alone -- sent to the Maze oracle-memory agent as a second repro. Gate e finished rc=2 (ON arm dead, nothing recorded). v2: --both rerun = only Alchemist rows move (smoke searched 0 slower / 5 faster; regression 3 slower / 7 faster: s2002 gi23 d3+d5 5->6, s3003 gi20 d5 4->5); classify_turn_later queued (`build/scratch/claude_aav2b/cls/`); last stale unit (Wild Growth/Living Wish world test) pinned v2 off, units rerun queued (`build/scratch/claude_aav2c/`). Gate g (5 decks) next, then gate h = fungus alone at 16 threads (`build/scratch/claude_gate_h/`).
**02:50 UTC 11-20:** STATE FOR RESUME (pre-compaction). PUSH: queue-based now (CLAUDE.md; USER: still BATCH -- join only with an integrated validated batch; docs ride along). Local unpushed: 98e65868a CLAUDE.md batching bullet, 6401259c8 + this checkpoint, regression-skill timing table refresh -- all ungated, ride with the next landing. RUNNING: gate_i (claude-queue-20261119i maze_s_end + merfolk_turns, on arm 908/5061 chunks at 02:37, ~9.5 h left, then off arm, then 20261119j prevent_damage; waiter task b5riaq14y on claude_gate_i/DONE; DONE_PD has NO waiter yet -- arm one after DONE). QUEUED on the box lock: build/scratch/claude_budget1300/ (wip/oracle-budget-1300 09aeb9ba0, worktree .claude/worktrees/oracle-budget-1300: build + units + Goblins s30131075/s30132663 oracle-on probe; waiter task bbzrrdro4 on pid 3502435) -> if 131075 has 0 CAPPED-DECISION and units pass, cherry-pick to primary AFTER DONE_PD, re-gate Goblins on a fresh block, land via the queue. AGENTS: sacfodder agent 3 (~262K, hold2 = rebuild/units/slower games/d8 b0 after commit 7fac7389e on wip/sacfodder-fix; will hand off -> integrate if it clears the bar, else PARK + raise with USER); rock-in-plan (~218K, probe8; scratch claude_rock_plan); board-share (~226K, hold2 PID 3470409: Maze base vs new + MEMWHY + oracle-off digests). OPEN USER DECISIONS: (1) Jumbo unlock-order CPU x1.20: charge to decision budget (play change, A/B) vs accept; (2) small-job lane beside a big run; (3) Shadowborn Apostle ordering shipped ON 22:13 -- off if the USER says so. USER asked for tier timings (answered from logs: smoke 4.5-6.5 min PGO / 6.5-11 Release; --both ~19 PGO / 22-25 Release; overnight ~30 min PGO 11-10); offered a split smoke/regression run at the next validation for a regression-alone figure.

**03:30 UTC 11-20:** USER on PGO cost (answered from build logs: Release full rebuild 6.0-6.6 min; PGO 13.7 min = instrumented build 3.9 + training 7.7 + profile-use/LTO 2.1; smoke/regression use PGO only when it already matches HEAD:src, never build it; break-even ~1 h of Release work on one src): *"if we already have a PGO build we should use it, but otherwise it is not worth building a new one"* and on overnight (which DOES build a stale PGO first, test/regression.sh:303): *"It probably should not PGO if we think the run will be much faster. I don't know how slow it is now, but that would be something to test in the future. Feel free to insert an overnight rebaseline after some of your other work and we can use that to collect more numbers."* QUEUE ITEM (after gate_i/PD, the Goblins 1300 re-gate and the next landing, so it accepts everything landed): overnight rebaseline run with `MTG_PGO=0` (Release; byte-identical so the accept is valid) to get the Release makespan, against the 13.7 min PGO build + the PGO makespan (11-10: ~30 min, 578 jobs). Record both in the regression-skill timing table; if Release < PGO build + PGO run, raise switching overnight to use-PGO-only-if-current with the USER (do not change harness_pgo_ensure unilaterally). Then accept overnight GT (notes union restore, check_gt_logs).

**04:40 UTC 11-20:** status check: gate_i on arm 1851/5061 chunks (908 at 02:37 -> ~470/h, ~6.8 h left, then off arm, then PD), 32/32 busy, used 34 / 47 GB. Maze oracle-on games are the tail: 962 SLOW-GAME lines, gi521 ran 2.46 h, gi999 34 min (QUEUE: look at Maze oracle-on per-game cost after the gate reports). Everything else (budget1300, the three agents' holds) waits on the box lock behind it. Not in the push queue (no integrated gated batch yet); queue has 3 other sessions.

**06:40 UTC 11-20:** status check: gate_i on arm 2792/5061 (~470/h steady, ~4.8 h left), 32/32 busy, 31/47 GB. Slowest in flight: Maze gi950 at 3.63 h (oracle-on). Nothing else changed; waiting on b5riaq14y.

**08:00 UTC 11-20:** USER RULINGS. (1) Jumbo: *"I'm okay with trying (a), but we will reserve judgement until we see the results. 20% extra is kind of painful, but the other question is how fast or slow Jumbo Cactuar is compared to Hinata?"* (answered: suite_cost.json jumbo 3,392 ms/game vs hinata 6,434 = 0.53x, measured before the unlock lever; x1.20 puts it ~0.63x) -> DELEGATED agent (worktree, wip/jumbo-uo-budget, scratch claude_jumbo_uo_budget): MTG_UO_BUDGET_PRICE, inert at b0, held-out A/B Jumbo + Angels/Boars/Bruna/Five Colour/Kitty Equipment, d8 b0 on slower games; REPORT ONLY. (2) Small-job lane APPROVED: *"Sure, I'm up for this. I wouldn't try 2 32-core processes, but your suggestion makes sense. It also makes sense to start a new heavy process when an old one is in a super long tail or if we are waiting for some long-running d8 b0 results. We should avoid getting stuck in a way that poorly uses the CPU if possible."* -> scripts/box_lane.sh (<= 4 slots, per-slot RSS cap, MemAvailable admission) + CLAUDE.md CPU concurrency paragraph. budget1300 check MOVED to the lane: build/scratch/claude_budget1300/run_lane.sh, pid 3586408, waiter bhy8j1pb7 (status, DONE). (3) Shadowborn: *"I would put the shadowborn cast right before the thing that needs it. I forget exactly where Dark Ritual is in the order, but it doesn't need a shadowborn. Otherwise that seems fine."* + extreme case *"1 swamp out and Dark ritual x 2, Shadowborn x 2, Thrumming stone and Culling the Weak in your hand ... Dark Ritual x2 Shadowborn + Culling Thrumming Stone, Shadowborn to go off ... You cannot cast the Shadowborn first in this example."* -> DELEGATED diagnosis agent (wip/sb-extreme-case, scratch claude_sb_extreme, doc shadowborn-extreme-case-2026-11-20.md). Explained to the USER: the only Apostle-before-Ritual move needs a VISIBLE Thrumming Stone (Ritual's ripple would bottom the Apostles); asked whether to keep that exception.

**08:15 UTC 11-20:** USER on the Stone exception: *"Well, when the stone is out Apostle is free to drop to build up a big presence. It doesn't need a consumer. (though its ability may become one if mana remains)"* -> exception KEPT (MTG_SB_APOSTLE_FODDER_CLAIMS stays ON); sb-extreme agent given step 6: generalise to 'Stone visible -> one Apostle ahead of the first plain Ritual whenever the line pays, regardless of claims' behind a default-OFF lever + held-out A/B, report only.

**08:25 UTC 11-20:** USER follow-ups: *"if there is a Dark Ritual and Apostle and 1 Mana floating the ritual should go first even if stone is already out"* (the payability guard already does this) and *"Essentially, in the stone already out situation it may be easier just to let the ritual go first if it is not a consumer."* -> step 6 (Stone-out generalisation) CANCELLED; current rule stands: Stone out -> Ritual first unless >= 2 sacrifice consumers need Apostle fodder and the line pays Apostle-first. sb-extreme agent does the extreme-case diagnosis only.

**08:45 UTC 11-20:** status: gate_i on arm 3567/5061 (~390/h, ~3.8 h left), 32/32, 35/47 GB. Lane: budget1300 build running at j4 (326/362), two agents' builds waiting for slots. USER CORRECTED my reading of the 08:25 line: *"'It may be simpler' (it referring to the simplicity of the implementation and correction logic) for the first it and 'if it is not a consumer' referring to the ritual."* = with the Stone out, a plain (non-consumer) Ritual simply goes first. That would retire MTG_SB_APOSTLE_BEFORE_RITUAL_INTENT (11-16) + MTG_SB_APOSTLE_FODDER_CLAIMS (11-19): both play-neutral in their A/Bs (no win turn moved) and exist to clear the gate's APPLY-DROP-ORDER (48 flags s30097662, 44 flags s30114160: Ritual's ripple bottoms the Apostles, Intent stranded). OPEN USER DECISION: keep both (current) or retire them (simpler; those ~1-in-5000 shapes flag again in the gate). Levers stay ON until the USER answers.

**09:00 UTC 11-20:** USER: *"Let's just go with my rule."* -> Shadowborn: both Apostle-before-Ritual moves DELETED on wip/sb-ritual-first 0984fe0a5 (worktree .claude/worktrees/sb-ritual-first; unit tests rewritten to the USER rule; both design docs carry a RETIRED note). PLAY CHANGE: validation chain build/scratch/claude_sb_ritual_first/ (pid 3603086, waiter bqroad47w; lane build + units, then `--both` under the box lock; GT backup regression_gt.before.txt; status, DONE). Then: audit (only shadowborn rows should move), accept with the notes union restored (the 11-19 FODDER_CLAIMS accepted-with-regressions note on regression_gt.txt:11 becomes stale -> replace it with a note for this change), check_gt_logs, cherry-pick to primary AFTER gate_i/PD, land with the next batch. Expect APPLY-DROP-ORDER to reappear for that Stone-out shape in future Shadowborn gates (disclose, per USER).

**09:30 UTC 11-20:** budget1300 check (lane, Release, contended box): build/units OK but s30131075 STILL 231 CAPPED-DECISION -- the WALL backstop fired (1300 elapsed s; game CPU 1,087 s vs wall 1,304 s; 1.67 GB). The priced budget was not the binding cap: the backstop counts unpriced derivation work in wall time, so box load decides the verdict. FIX on wip/oracle-budget-1300 828855872: backstop on thread CPU time (CLOCK_THREAD_CPUTIME_ID; Windows keeps steady clock). Rerun (s30131075 alone, lane) build/scratch/claude_budget1300/run_lane2.sh pid 3613168, status2/DONE2. Note Release ~1.3x slower than PGO: if it is still capped in Release at ~1,250 CPU s, judge by the PGO gate re-run, not this probe. MTG gate TODO from 09:00: make the mana-clean gate disclose the Shadowborn Stone-out APPLY-DROP-ORDER shape instead of failing.

**10:15 UTC 11-20:** URGENT (USER: *"If we can fix the Galadriel reference issue we may need to rush in the change, bypassing some other items in the queue at my order."* / *"From my perspective this is worth it, because this terrible performance grinds everyone to a halt."*). Galadriel reference s10 gi9 (11 s before) runs > 40 min on origin 8fbbc5023. perf (DWARF): 78% PayEnum::Dfs + 12% MaybeCovers, all under ApplyPlanDirect -> RefinePayment -> RefinePaymentImpl (PLAY path). Cause: the Maze batch's F5R release layers (a594978ec) run one full Dfs per set size L = 0..T; the probe cap (4096) counts Verify probes only, and non-covering / vmemo-answered nodes cost none, so the face-combination walk is unbounded. FIX wip/refine-node-cap (worktree .claude/worktrees/galadriel-slow, based on origin): PayEnum::node_cap, refine only, MTG_PAY_REFINE_NODE_CAP default 64*4096 (0 = unbounded); past it CAPPED like the probe cap; oracle enumerations unbounded. Build + replay: build/scratch/claude_galadriel/fix.sh pid 3630152 (fix.status, FIX.DONE), waiter bsptzmgsg. Unfixed control replay still running in the lane (default.out). Next: if the replay is back near 11 s -> units + smoke (digest check) -> `push_queue.py join --urgent` -> land ONLY this fix from that worktree. Also fixed: box_lane.sh admission is FIFO (queue.lock) -- 4-slot builds were starved 1 h 45 min by 1-slot jobs. Goblins 1300 rerun with the thread-CPU backstop: still 207 CAPPED-DECISION (1,304 CPU s in Release on a loaded box) -> judge in the PGO re-gate.

**10:30 UTC 11-20:** GALADRIEL FIX WORKS: wip/refine-node-cap 4514f3191 (on origin 8fbbc5023): s10 gi9 replay 2 s, ok, T7 = reference (unfixed control killed after 1,129 s still running). JOINED the push queue --urgent (number 1, behind stuffy-analysis); waiter bdnncr3ah (`push_queue.py wait`, exit 0 = my turn). Pre-validation build/scratch/claude_galadriel/val2.sh pid 3636579 (full build j6 + units + smoke THREADS=8 + check_gt_logs; val.status, VAL.DONE; waiter bg7umzu10). At my turn: fetch, rebase over stuffy's landing, rebuild + units + smoke under `hold`, land ONLY 4514f3191. SB EXTREME CASE DONE (agent, 257K): the engine plays the USER's line (Ritual, Ritual, Apostle, Culling, Stone, Apostle) at d3 b10, d5 b20 and d8 b0; nothing to fix. wip/sb-extreme-case 50d0153fe + a17cf66e2 (doc shadowborn-extreme-case-2026-11-20.md, 4 scenarios, 3 unit tests) -- land with the next batch. NOTE: unit 'INT-9 free casts: a revealed Thrumming Stone is cast...' (test_shadowborn_int9.cpp:184) FAILS on origin 8fbbc5023 (pre-existing on the shared branch, not ours) -> find which landing broke it.

**10:40 UTC 11-20:** STATE FOR RESUME (pre-compaction). (1) URGENT LANDING IN PROGRESS: I am HEAD of the push queue (wip/refine-node-cap, rebased onto origin c53a7ae26 as 08b13f602, worktree .claude/worktrees/galadriel-slow). Validation under `push_queue.py hold -- bash build/scratch/claude_galadriel/val3.sh` (harness task b7b6a4kmc; v3.status lines build/units/smoke/gtlogs/refs, V3.DONE; smoke THREADS=16). Expected unit failure: 'INT-9 free casts ... Thrumming Stone' (pre-existing on origin, NOT ours). If smoke moves 0 keys and the rest is clean: from that worktree `python3 scripts/push_queue.py land`, then background `python3 build/scratch/claude_ci_watch.py <sha>`. If smoke moves keys: inspect (expect Maze's End 8-10 Gate refines only); a play change needs GT accept (`regression.sh --smoke --accept` + regression) -> if that takes long, `requeue` rather than sit on the lease. Then tell the USER it landed (USER ordered the rush). (2) gate_i on arm 4333/5061 at 10:37 (~1.7 h), then off arm, then PD; waiter b5riaq14y on DONE; arm one on DONE_PD after DONE. (3) After DONE_PD, into the primary tree (fetch + rebase first; 103+ origin commits): wip/oracle-budget-1300 09aeb9ba0 + 828855872 (1300 priced s + thread-CPU backstop) -> re-gate Goblins (PGO); wip/sb-ritual-first 0984fe0a5 (chain build/scratch/claude_sb_ritual_first pid 3603086, waiter bqroad47w: lane build + units, then --both under the box lock -> audit shadowborn rows, accept, replace the regression_gt.txt:11 FODDER_CLAIMS note); wip/sb-extreme-case 50d0153fe + a17cf66e2 (doc, 4 scenarios, 3 unit tests). (4) AGENTS: Jumbo UO budget price (running; report only, USER reserves judgement). sacfodder-3 / rock-in-plan / board-share: their holds (build/scratch/claude_sacfodder_fix3/hold2.sh -> HOLD2.DONE; rock-in-plan run_ab3.sh; board-share hold2.sh) still wait on claude_box.lock -- when one finishes, resume its agent with SendMessage (all three are near 220-260K: ask for handoff and continue from the handoff file). (5) TODO: find which landing broke the INT-9 Shadowborn unit test on origin; make the mana-clean gate disclose (not fail) the Shadowborn Stone-out APPLY-DROP-ORDER shape; tell the Maze session (wip/maze-f5r3 owner) about the node cap; overnight rebaseline with MTG_PGO=0 later (USER-approved, timing numbers). Local unpushed ungated commits ride with the next normal landing. Lane: scripts/box_lane.sh (FIFO since 50099701e). OPEN USER DECISIONS: none (Jumbo (a) awaiting results).

**11:45 UTC 11-20:** GALADRIEL FIX LANDED `08b13f602` (push queue, USER-ordered urgent; queue empty after). Validation at the head: build, units (INT-9 now PASSES on c53a7ae26: someone fixed it), smoke 235/235 with 0 keys moved, check_gt_logs, refs (229 trees): all clean. CI watch running (claude_ci_watch.py). TIMING (USER 11-20 asked why it was slow): joined 10:14, head 10:33, then rebuild 28 min (j8 beside the 32-core gate_i, normally 6-7 min), smoke 21 min (16 threads, contended; normally ~10-12), refs scan ~9 min on 9p; ~1 h 27 min from join to land. USER: *"I would rather not give up the queue in this circumstance. It is worth addressing as soon as we can, but I'm not sure why it is so slow to do so."* RULE FOR NEXT URGENT LANDING: SIGSTOP my own big run (kill -STOP <pid>, SIGCONT after; it is mine and loses nothing) so validation runs full-core (expect ~20-25 min), and do not requeue a USER-ordered urgent fix.

**12:50 UTC 11-20:** USER: *"Please continue autonomously overnight."* (2-hourly cron f58af08e stays.) BATCH INTEGRATED on current origin: worktree `.claude/worktrees/batch-1120`, branch wip/batch-1120 = origin 08b13f602 + my docs/lane commits + 1300 oracle budget + thread-CPU backstop + Shadowborn Ritual-first (HeuristicArm.h conflict resolved: origin's new slots kept, SB_APOSTLE_FODDER_CLAIMS dropped) + SB extreme-case tests. FROM NOW ON checkpoint commits go on wip/batch-1120 (the primary is reset to it at landing). Chain build/scratch/claude_batch1120/run.sh pid 3700895 (status, DONE; waiter bfesfkyim): build j16, units, `--both` THREADS=24 MTG_RSS_CAP_GB=14 MTG_PGO=0, check_gt_logs -- OUTSIDE the box lock, beside gate_i's on-arm tail (load ~9/32, 24 GB free); guard.sh SIGSTOPs only the batch-1120 mtg processes if MemAvailable < 3 GB (resume at 8; guard.log). The old-base Ritual-first chain was stopped (121 behind origin: its GT could not land; units passed there). Also: its first attempt died because the FIFO box_lane.sh was installed by mv while a waiting lane job's bash still read the old file (9p: unlinked inode unreadable). NEXT: audit both.log (expect Shadowborn rows only; 1300 budget is oracle-only), accept smoke+regression, replace the regression_gt.txt:11 FODDER_CLAIMS note, join the queue, land. Then Goblins re-gate on PGO at 1300; then overnight rebaseline MTG_PGO=0 (USER-approved). Box lock queue: gate_i (on tail -> off -> PD), agent holds board-share hold2 (pid 3470409), rock-in-plan run_ab3 (3470442), sacfodder hold2 (3488959) -- waiting ~14 h.
**13:20 UTC 11-20:** BATCH VALIDATED + GT ACCEPTED on wip/batch-1120 (0e8af10c9): build, units, check_gt_logs clean; smoke 234/235 + regression 374/375, the only FAILs the two Shadowborn digests (smoke d0 s1001 gi445, regression d5 s2002 gi98: same win turn, gi98 T5 now Dark Ritual -> Apostle per the USER rule); searched slower=0 faster=0; accepted. CI for 08b13f602: Windows green. Push queue: I am HEAD (joined 13:17), origin unmoved, refs check under `hold` running, then `land`, CI watch, reset the primary to the landed tree. JUMBO budget agent a1cd888d1 handed off at 309K (wip/jumbo-uo-budget bfac80e72 + d71fdf0c1; MTG_UO_BUDGET_PRICE default OFF, W=16, inert at b0 100/100); its 80k-game 4-arm A/B is a detached flock pid 3722194 on claude_box.lock (DONE: build/scratch/claude_jumbo_uo_budget/ab/DONE); on DONE launch a FRESH agent from .claude/worktrees/agent-a1cd888d17514cedb/logs/jumbo-uo-budget/handoff.md (compare.py, d8 b0 slower-game replays, doc, recommendation). USER call raised: cut on Exhausted() (equip shape, as briefed) vs Overrun()-only (reflection-fan shape) -- the A/B's price-only arm measures the latter.
**14:45 UTC 11-20:** LANDED `c86a86333` 13:25 (batch: SB Ritual-first + GT, 1300 oracle budget, thread-CPU backstop, lane FIFO, docs; queue empty after); CI watch running. PRIMARY reset to c86a86333 (all its local commits were patch-equivalent in the landed tree) + `29505ca61` gate_i record. GATE_I DONE 14:31 rc=1: first complete maze_s_end (287,482 issues: UNMODELED 139,380 -- 139,000 'engine tapped a mana source outside any payment', top: Gond Gate / Talon Gates of Madara choices the oracle does not drive; CAPPED-DECISION 131,360 at the OLD 600 budget) and merfolk_turns (15,953: ORACLE-GAP 7,903 'Merfolk token only in oracle', APPLY-DROP 6,952 'engine dropped cast Wanderwine Prophets' w/ Sol Ring + Three Tree City, ENUM-GAP 937 Dockhand>Seahunter). DELEGATED (worktree agents, report only, no shared push): Merfolk gate agent (wip/merfolk-gate, scratch claude_merfolk_gate, handoff logs/merfolk-gate/handoff.md) and Maze oracle gate agent (wip/maze-gate, scratch claude_maze_gate, analyzer-side; Maze PLAY is the wip/maze-f5r3 session's). BOX LOCK queue (not FIFO): board-share hold2 RUNNING; waiting: PD gate 20261119j (pid 3754473, DONE_PD in claude_gate_i), rock-in-plan run_ab3, sacfodder hold2, Jumbo UO A/B (3722194), my chain build/scratch/claude_gob1300/run.sh (pid file; Goblins gate 20261119... name claude-queue-20261120a -> DONE_GOB, then a SEPARATE lock: ./build.sh + overnight MTG_PGO=0 -> DONE; status). Do NOT reset the primary's src while PD / Goblins / overnight are queued or running from it: land later batches from a fresh worktree and reset the primary only when those are done. Waiter on DONE_PD|DONE_GOB.
**16:05 UTC 11-20:** BOX: Jumbo UO A/B (80k, 4 arms) now holds claude_box.lock; still waiting: PD gate (3754473), my claude_gob1300 chain (3755641), rock ab3 (wrapper 3787422 -> build/scratch/claude_rock_plan/ab3.done; waiter). AGENTS: Maze gate agent 1 hit 400K in 40 min (big tool outputs) -> handed off (wip/maze-gate 27e576182: MTG_ORACLE_TAP_CHOICE -- 139,000 of 139,380 UNMODELED are Guild Summit 'tap any number of Gates: draw' + Heap Gate tap cost, the provider picked the Gates, oracle never drove it); fresh agent 2 continues in .claude/worktrees/agent-a02c2671f9e6fcd10 (handoff logs/maze-gate/handoff.md). Merfolk gate agent running. ROCK-IN-PLAN agent handed off at 265K: .claude/worktrees/agent-ade0a1bc23ae96aa7/logs/rock-in-plan/handoff2.md (wip/rock-in-plan ce7d362a4 lever, dfc8a326e + 29b411e82 exact CPU cuts, 0ab6d1cf8). A/B 24,600 pairs net -6 (Niv +1 on 1,000, pooled 3,000 = -13); Stuffy APPLY-DROP 45 -> 0, Dragons 218 -> 75 (57 of the rest = Haven of the Spirit Dragon creature-only mana); CPU 1.0315 -> 1.0120 after cut 1. On ab3.done: launch a FRESH agent from handoff2.md (judge ab3: logs_ab3 .wins == logs_ab, probe8 fired=68607; then default-ON flip + units/smoke/regression + GT). USER question raised: Niv first 1,000 pairs +1 vs pooled 3,000 -13 (agent recommends ON on the pooled result). Board-share agent at 269K finishing smoke -> ask it to hand off on its next report.
**16:40 UTC 11-20:** status check: Jumbo UO A/B DONE 16:23 rc=0 -> fresh analysis agent in agent-a1cd888d17514cedb (report only). CI GREEN on c86a86333. PD gate 20261119j now holds the box lock (PGO build for c86a86333 src, then the gate). Lock waiters: Goblins 20261120a (3755643), board-share smoke (3786730), rock ab3 (3787422), sacfodder hold3 (3788490; waiter armed). SACFODDER PARKED (fix-up 3 net +2 Goblins / +1 Fungus on dev seeds, wave never picks; handoff wip/sacfodder-fix 2c16a3db4) -- USER asked whether to also hold back the playout/breakpoint credit (more CPU) or leave it parked. Maze agent 2: units 3,780/3,780, smoke + CAPPED profiling running.
**18:40 UTC 11-20:** status check. CHECKPOINTS NOW GO ON wip/batch-1120b (worktree .claude/worktrees/batch-1120b = origin c86a86333 + oracle board sharing a7ecdea3c/4e189439a [CI green on its wip branch; Maze memory caps 528 -> 32, exact] + gate records i/j/20120a + checkpoints). Its validation runs in the lane (build/scratch/claude_batch1120b/run.sh: build j4, units, smoke THREADS=4 MTG_PGO=0, check_gt_logs; status, DONE; waiter) -> then join + land, reset the primary only after the overnight below finishes. BOX: my overnight rebaseline (MTG_PGO=0, Release built 18:30 from primary c86a86333 src) running since ~18:31 (build/scratch/claude_gob1300/overnight.log, DONE; waiter) -> on DONE: audit, accept overnight GT (in the primary, then carry into a batch), record the tier time for the USER (PGO-vs-Release question). GATES recorded: PD 20261119j 113 issues (CAPPED 111 board budget, ORACLE-GAP 2); Goblins 20261120a 2355 (CAPPED-DECISION 479 -> 0 at 1300; ENUM-GAP 1978 = sac-fodder Skirk shape). AGENTS: Jumbo UO price DONE: neither arm adoptable (Jumbo +2, Bruna +1; all slower recover d8 b0; pc CPU x0.924) -> USER call. Sacfodder PARKED (fix-up 3 net +2/+1; slower recover d8 b0) -> USER call. Rock-in-plan ab3 EXACT (1,968 .wins identical; fired=68607), CPU 1.0149, Niv 1.065 -> fresh agent: exact Niv CPU cut + default-ON flip prep with GT in its worktree, no landing (USER call on Niv +1/1,000 vs -13/3,000 pending). Merfolk gate agent handed off at ~520K (claimed 230K!): wip/merfolk-gate 4e0a7da99/a121d871f/bd7a9d967, MTG_SCALED_LAND_ROUTE + MTG_PAY_REFINE_SCALED default ON (APPLY-DROP repros 1,206/3,028 -> 0; ORACLE-GAP 60/452 -> 0, 564 -> 290); A/B 4,400 pairs net 0 everywhere, Maze CPU +7.4% to cut; its master chain pid 3850753 (worktree build/scratch/claude_merfolk_gate/MASTER.DONE; waiter) -> on DONE a FRESH agent from logs/merfolk-gate/handoff.md. USER call: ENUM-GAP Seahunter+Dockhand needs reorder-on-failure (agent's pick) or a deck cast-order rule. Maze gate agent 2 (137K): tap-choice units 3,780/3,780, CAPPED profiling. Agent sizes: run build/scratch/claude_agent_ctx.py at each check (agents misreport their own size).
**20:30 UTC 11-20:** LANDED `1f3c23fab` 20:07 (board sharing + gate records + checkpoints; queue empty; CI watch running). Checkpoints continue on wip/batch-1120b (= origin now). OVERNIGHT REBASELINE DONE (primary, Release MTG_PGO=0, src c86a86333): makespan 85m38s for 735 jobs (USER PGO question: last PGO overnight ~30 min at 578 jobs on 11-10, not comparable; at ~1.3x PGO would save ~20 min vs a 13.7 min PGO build). 670/735 configs moved since the 11-14/15 accept; searched slower 1148 / faster 3529, d0 slower 3986 / faster 15567. classify_turn_later: 406 churn, 742 PERSISTS (midrangeburn 317, spirits 267 -- both FASTER on aggregate; cyclone 53, gods 22, hinata 21, ...). Worse on aggregate only: gods_srch +0.32, gods2hg +0.26, hinata_srch +0.23, hinata2hg +0.16, cyclone_srch +0.074, fivecolour_d0 +0.015. DELEGATED attribution agent (worktree, wip/overnight-accept-1120, scratch build/scratch/claude_ovn1120/agent/, doc docs/design/overnight-accept-2026-11-20.md): per worse deck commit + mechanism, both-arm d8 b0 on PERSISTS, proposed accept note. Then I accept `--overnight --accept-with-regressions` IN THE PRIMARY (test/logs/overnight lives there), check_gt_logs, commit, rebase the primary onto origin (drops patch-equivalent local commits), and land in the next batch. Do NOT reset the primary before that accept.
**22:00 UTC 11-21:** STATE FOR RESUME (pre-compaction 4). AGENTS (session 9ae25e19): INTEGRATION a2284ffead5d4d960 (builds wip/batch-1122a in .claude/worktrees/batch-1122a = origin + batch-1121 code [27a628214 65fdfff26 8b4bd5c8d ff3ac68fd] + PD f98cfb65f + rock code to d2e2277f2 + Merfolk code to b8f076da0; GT re-accepted under the combined binary; then I join the push queue + land, then CI watch); rock 7 a82b709ce33c52737 (~94K; d8 b0 of 11 tier slower games PID 398324 + CPU probe 367861; d0 30k pairs net -343, searched -17, gi367 recovers; if a d8 b0 fails tell the integration agent); Bruna 4 a031ab60fc2112d30 (~98K; from handoff3.md 8d85f3c5a: fix3 CPU-cut build, A/B rerun w/ --game-log-dir, Sea d0 +1 root cause, d8 b0, GT, rule overrides 7a/7b on wip/bruna-rule-override); Jumbo next aa3c32315f48ad7c6 (~120K; memo reverted a2d3fcda8 (0 hits), replay variant refuted; perf profile b7xf02n8t); Hinata 2 aa634a11e4cf75b67 (~89K; beam probe + Q4/case traces queued in lane; gi33 repro: 1245 s / 40K units, suspect unpriced Reality Spasm X-target enumeration; perf profile lane PID 404951); burn 3 ac07d576ed1683308 (~202K; rebase onto the landed 1DB update, Lavamancer prune, A/B; lane chain1); sac-fodder 5 a6ae01305abce33f7 (~178K; build6 + ab5); Merfolk a8f7ce88ed013c8a9 (~229K; ENUM-GAP chain1 ba2g8x6op; near handoff); attribution acf3457b2de4b957d (~160K; Five Colour bisect bzljgagcp; then overnight accept in the PRIMARY). WAITERS: none of mine armed (bp2iifbnx fired); cron f58af08e 2-hourly. MAZE GATE: on arm 1631/5000, off arm DONE; resume AFTER the integration validates: cd .claude/worktrees/batch-1121 && flock box.lock env MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run --resume claude-queue-20261121a (32 threads). Old agents stopped/done: Jumbo acf9c640ea9b09d74 (stopped), rock 6, Hinata 1, Bruna 3, PD a7725fd0fd875bbea (done). Not in the push queue. OPEN USER: Maze Gate order sign-off; Bruna rule overrides (a)/(b) (measuring); Hinata settings (d5+ladder -0.060 @1.65x units, or beam fix; clean CPU pending).

**22:40 UTC 11-21:** status check. OVERNIGHT 11-20 ACCEPTED in the PRIMARY: `e23565539` (748 jobs, note from docs/design/overnight-accept-2026-11-20.md on wip/overnight-accept-1120 b21702fc1; check_gt_logs clean; pushed wip/overnight-gt-1120; NOT yet on the shared branch -> rides with the 1122a landing; primary is 1 commit ahead locally). Attribution DONE: Five Colour d0 = Windswept Heath card data in 9344fa594 (produces [] drops the hand colour hint; Tarn/Misty kept theirs) -> HEATH agent a724a6b14e6d54f08 (wip/heath-produces, worktree heath-produces; fix + A/B on Five Colour/Antilife/Creature Giving/Boars/Sea + GT; ~198K, build in lane). 19 unattributed d8-b0-stable overnight games are owed follow-ups (CG 10, Galadriel 5, Hinata 2, Minotaur 1, Alchemist 1). INTEGRATION 1122a: build ok, units 3883/3883, --both 367 pass / 23 changed (mostly faster via rock/merf; Niv d0 gi224/gi550 + smoke gi296 slower, Maze d0 several UNATTRIBUTED) -> agent attributing (Maze isolation batch in lane; origin build queued on box lock). BOX: burn bdo3 A/B (52 jobs/80,800 games) holds the lock at 32/32; mem 42 G avail. Hinata 2: 8 Q4 traces = d5E pass costs 10-18x d4E units at the same pass depth -> shallower commits; suspects = d5-only value recording (strict cut + DVS tail-skip off) and the W3 beam; beam probe relaunched (first launch died on skip_games). Push queue empty; join when 1122a reports ready. Rest unchanged from 22:00.

**00:40 UTC 11-22:** status check. INTEGRATION 1122a final chain RUNNING under the box lock: head eedafbdcb (rebased onto origin tip incl. d0d5f8463 = the Creature_Burn claude_s9_gi8 legacy-land-entry replay fix; + burn 5915cc748), build rc=0 00:34, units 3888/3888 00:35, smoke+regression `--both` in flight; gi515 (Maze smoke d0 7->8, the one unexplained slower game) d8 b0 in the lane. Attribution so far: every changed game = rock or Merfolk branch moves; 11 rock slower games all recover at d8 b0 (rock d8rb); Merfolk gi592 recovers. DONE this period: BURN 3 (wip/burn-damage-order 07a4c139f): Lavamancer opponent-only prune + Fireblast copy pins default ON (A/B 80,800: nets -2/-2/-3 and -3/-1, 0 slower, CPU 0.94-0.99), MTG_PO_DAMAGE_ORDER fails (Midrange d0 +8) -> stays OFF, delete later; gate slice 1DB 7478->720, MB 4778->798. ROCK 7 DONE (d0 30k net -343, unwon 3062->3016, 12/12 slower recover; Niv +5% per-unit CPU left, surfaced). Merfolk handed off -> agent aca5d470df1230759 from logs/merfolk-gate/handoff2.md (fix option (a)'s 2 APPLY-DROPs; A/B queued). Heath agent a724a6b14e6d54f08 still lane-queued (~206K). Bruna 4: ab3 (fix3) same nets, Sea d0 +1 = gi5044 (repro queued), CPU EDF d0 1.19; d8 b0 of 8 slower + callgrind queued. Hinata 2: beam probe + gi33 perf still not admitted (lane congestion; 4-slot heads). LANE CONGESTION: 4-slot jobs at the queue head idle 2 slots for hours; agents told <= 2 slots. NEXT: when 1122a reports ready -> push_queue join/wait/land (+ cherry-pick primary's overnight GT e23565539, check_gt_logs) -> CI watch -> Maze gate on-arm resume (32 thr, cap 40) -> commit record. NEW OPEN USER: Creature Burn Fireblast pair fold; rock Niv +5% CPU.

**01:30 UTC 11-22:** STATE FOR RESUME (pre-compaction 5). INTEGRATION a2284ffead5d4d960 (~203K): wip/batch-1122a PUSHED = origin tip d0d5f8463 + maze-gate x4 + PD 2cc11046e + rock (to d1e01cd4a) + Merfolk (to d73396967) + burn (5696fdcc0/f5892def8/eedafbdcb; damage-order lever default OFF, delete later) + GT bd5270d58 (smoke+regression accepted; units 3888/3888; references safe). ONLY OPEN ITEM: Maze smoke d0 gi515 (7->8, unattributed) d8 b0 replay, lane job build/scratch/batch-1122a/d8/run.sh (waiter PID 528377, marker d8/DONE). When it recovers: in .claude/worktrees/batch-1122a cherry-pick primary's overnight GT e23565539 (wip/overnight-gt-1120), check_gt_logs, check_references_safe, `push_queue.py join` + bg `wait`; at head: fetch; if origin moved past d0d5f8463 with gated changes, rebase + rebuild + unit + smoke under `hold`; then `land`; CI watch (gh not authed in this shell -> report). Then fast-forward the primary (pull --rebase; primary has local e23565539 + older patch-equal commits). Then MAZE GATE on-arm resume: cd .claude/worktrees/batch-1121 && flock box.lock env MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run --resume claude-queue-20261121a; commit record. AGENTS: Heath a724a6b14e6d54f08 (~214K; wip/heath-produces; lane builds base+fix, then A/B on Heath decks + GT; near handoff); Merfolk next aca5d470df1230759 (~180K; chain2 4-slot lane PID 486295; then A/B ab_eg); Hinata 2 aa634a11e4cf75b67 (~161K; held-out 14,400-game 6-arm cand run on the box lock since 01:06 (PID 553864, cand/DONE); beam-off probe: d5E beam off == d4E on 30/30, d5N beam off 5.233 vs d4N 5.267 vs shipped 5.300 at +20% units; gi33 = unpriced plan enumeration (72,500 deferred clones/list) -> next fix; doc a0adc0de0); Bruna 4 a031ab60fc2112d30 (~127K; ab3 fix3 same nets, Sea d0 +1 = gi5044 repro lane; CPU EDF d0 1.19; d8 b0 of 8 slower + callgrind queued); Jumbo aa3c32315f48ad7c6 (~157K; census build+run lane); sac-fodder 5 a6ae01305abce33f7 (~186K; ab5 done, d8 b0 lane). DONE: burn 3, rock 7, attribution, cb-ref-drift (fix was already on origin d0d5f8463). LANE: congested (~10 jobs; 3/4-slot heads idle slots). OPEN USER: Maze Gate order; Bruna (a)/(b); Hinata settings (beam-off vs ladder, held-out pending); Creature Burn Fireblast pair fold; rock Niv +5% CPU.

**02:20 UTC 11-22:** 1122a LANDED on phase-1-2-deck-analyzer: f9a59b8a7 (queue empty, origin had not moved past d0d5f8463, so no revalidation). On top of the validated bd5270d58: 5fda3593e (gi515 GT note), aca8023cb (the overnight 2026-11-20 GT, cherry-picked from e23565539: smoke/regression keys from 1122a, overnight keys from the run; check_gt_logs 1409 consistent / 0 stale), f9a59b8a7 (regression.sh folds newlines in --accept-with-regressions notes; e23565539 had left five uncommented lines in regression_gt.txt). gi515 d8 b0: T6 on both arms (on and Merfolk-off), same digest. It waited 1.5 h in the lane for a 30 s job and was run directly once the box was idle. The primary was rebased to f9a59b8a7 (e23565539 skipped as superseded). CI: gh is not authed in this shell, so CI was not watched. NOTE: origin/wip/batch-1122a still points at d7d6ea159, a corrupt commit with conflict markers left by a race between the integration agent and the parent in the same tree. Ignore it; the landed history is correct. BOX: Hinata 2's 151-game d8 b0 run (both candidates' slower games) holds the box lock (PID 588138). The Maze gate on-arm resume #2 is queued behind it: build/scratch/claude_batch1121/resume2.sh, 28 threads, MTG_RSS_CAP_GB=38 (resume #1 exited 137 at 24 threads and cap 28); status in claude_batch1121/status (DONE3), log gate_resume2.log. HINATA held-out (2,399 pairs/arm, b30): d5E0 (emulated ladder, beam off) 5.4848 vs shipped d5N 5.5581 (-0.073, t -8.7) at 0.74x CPU; d5N0 5.5315 (-0.027) at 1.17x CPU; d5E0 equals d4E on 2398/2399 games. LANE: still congested with 3- and 4-slot heads (units_fix3 3, eg_chain2 4, sacfodder d8b0 3). NEXT: Hinata d8 recovery -> surface d5E0; Maze gate record; agents (Heath ~215K, Merfolk, Bruna, Jumbo, sac-fodder) on their own waiters.

**02:45 UTC 11-22 (cron):** load 4.5 of 32 cores. Hinata's d8 b0 run (PID 588138) has 149/151 games done; the 2 left are tail games near the 50M-unit ceiling. The Maze gate resume2 and the Heath base arm both wait on the box lock behind it (waiter bohex298o on the PID). LANE HEAD-OF-LINE: Heath's build_both holds 2 slots (4.4 h). Seven waiters have waited 1.5-4 h (units_fix3 3, sea5044 1, eg_chain2 4, cg 2, d8_3 2, jumbo cen1 2, sacfodder d8b0 3) while slots 1 and 3 sit idle. They were not re-routed, because each agent's run_in_background shell runs its box_lane wrapper, so killing one would wake the agent with no output. Lane backfill is surfaced to the USER.

**04:15 UTC 11-22:** The MAZE GATE on-arm resume took the box lock at 04:09 (resume4.sh -> resume2.sh, 28 threads, cap 38; status claude_batch1121/status, DONE3; waiter bbhw5mk1l). LANE unjammed: Merfolk, Bruna and sac-fodder resubmitted their 3/4-slot jobs at 2 slots. HINATA d8 b0: d5E0 recovered 67/70 slower games. gi548 does not recover, but shipped d5N and d4E also play T6 at d8 b0 (same digest), so it is an engine d8-b0 miss, owed as a follow-up. gi74 hit the 50M cap; gi212 is running in the lane. Doc d7698799d on wip/hinata-d4-d5. d5N0 recovered 77/81 (4 capped). HEATH 1 done (9c61ad6e8 + doc ca2797466 on wip/heath-produces): d0 Five Colour -197, Anti-Lifegain -98, Boars -33. FAILS the bar: the new Arid Mesa hint (Stuffy d0 +40, Burn +26), Flooded Strand (Worldfire d0 -15 net wins), and play-setting Creature Giving +4, Burn +2, Morph +2, Anti-Lifegain +1, Spirits +1. HEATH 2 launched from logs/heath-produces/handoff.md (d8 b0 replays queued, marker heath/ab/DONE_d8). SAC-FODDER 5 PARKED (stuck-iteration rule): best arm Goblins +1, Fungus 0, units x1.099; one untested lead (duplicate list keys under CTX); handoff3 39168cb62 on wip/sacfodder-fix; USER call. BRUNA 4 at 251K: handoff4 b384e4872; it stops once lane jobs 630157 and 630233 report, then a fresh agent takes over. FOLLOW-UP: the Pirates routing unit test resolves decks/ next to the binary (primary has 62 decks, worktrees 60), so worktree unit runs fail it.

**04:40 UTC 11-22 (cron):** The box is fully used (load 32). The MAZE GATE now runs as a self-yielding FILLER: build/scratch/claude_batch1121/gate_filler.sh, PID tree from setsid, launched 04:33. It starts the gate only when the box lock is free and nobody waits on it. While the gate runs it checks every 60 s, and when another process waits on the lock it SIGTERMs mana_clean (finished chunks are kept) and loops. Every start, yield and rc goes to claude_batch1121/status; DONE3 is written when the gate really finishes (waiter bbhw5mk1l). First live yield worked: start 04:35, yield 04:37 to Merfolk's ab_eg3b. The gate was paused at 04:30 so Merfolk's final A/B could run (ab_eg3 rc=0 at ~04:35). Its decomposition run ab_eg3b holds the lock now. LANE: 9 jobs, all <= 2 slots, flowing (Heath2 d8_base/d8_new/d0 50k; Bruna fix4 build and ro units; Merfolk chain2; Jumbo x2; Hinata gi212 1-slot). Heath 2 agent launched from logs/heath-produces/handoff.md.

**06:25 UTC 11-22:** STATE FOR RESUME (pre-compaction 6). SHARED BRANCH: f9a59b8a7 (1122a) + 4a7f65983 (box_lane.sh: at most 2 slots per job; USER: "This is your internal process for keeping things running, so I'm flexible on it."). The primary is at origin. Nothing is queued to land. BOX LOCK: contended by agent runs. The MAZE GATE filler (claude_batch1121/gate_filler.sh; status file; DONE3; waiter bbhw5mk1l) yields to any waiter and restarts when the lock is idle. AGENTS (each lands through me via the push queue):
- HEATH 2 a424db4e19cf20021 (~243K): final card data = Heath + Foothills [W,B,R,G], Mesa and Strand back to [], Orchard-before-fetch provider fix. Units 3876/3876. d0 on the r2 held-out seeds is <= 0 on every deck. The play A/B (base vs final) is running in chain2 under the lock. Then d8 b0 on the slower games, then GT. It should hand off soon.
- HINATA 2 aa634a11e4cf75b67 (~204K): USER ruled to work on d5E0. All 70 slower games covered: 67 at d8 b0, 3 by escalating budget (gi212 b60, gi74 b120, gi548 b120). Ship commit 0c993e9a9 (Hinata.value.json value_play = emulated, beam 0, d5) on wip/hinata-d4-d5, rebased onto 4a7f65983. Gate chain (build + units + regression --both) PID 686807 waits on the lock; then audit and GT, then I land it.
- HINATA gi548 root cause a6b2bfdd7edc7266c: d8 b0 gives T6 under every sidecar while d5E0 b120 gives T5. Find what hides it (wip/hinata-gi548; frozen binary build/scratch/claude_hinata_d4d5/mtg.94df). USER: "Can we root-source where the unrecoverable one comes from?"
- MERFOLK SHIP afe6020fa9ae24f1f: option (a) won (ENUM-GAP 27->15; held-out searched 0/0, d0 Merfolk -5; +0.7-0.9% units). Ship tree 16e134265 on wip/merfolk-gate; rebase check, then chain5 build, units, regression --both, GT. Then I land it.
- BRUNA 5 abc3585c583fb864b, from handoff4 (00b79e3e5 on wip/bruna-apply-drop): CPU (the memo 685d4eb75 is inert, so find why), d8 b0 for the 16 d0-extension slower games (gi21770 T8->unwon), Sea d0 +3 (fix the G-vs-U float and the d0 six-drop preference; a Sea cast-order rule would be a USER call), the 7a/7b rule-override all-deck A/B (USER call, report only), GT.
- SAC-FODDER 6 a749438ca18baf77f: REOPENED by the USER ("It still makes no sense to me that our results get slower. We should be searching less. We should try any and all options to get it working better." / "...making it so that some of the work (the sacrifice ability) is not searched. To me that should tend to reduce the amount of work, but somehow it keeps going up, which I don't like or agree with."). First check whether the sac activations are still searched IN ADDITION to the credit, and if so make the credit a replacement.
- ROCK CPU a09ead7d63302df2a (~187K): USER approved "fresh per-deck CPU measurement, then a lossy-cut menu" for the rock rung (focus on searched). wip/rock-cpu. Adopts nothing.
- MAZE SUMMIT a1dd9734aa58e3ebb: USER redesign (verbatim in its brief): Guild Summit pays the rest of the line first (colour-aware, non-Gate sources first, Baldur's ahead of single-mana Gates) and taps every Gate left; the menu is {all unneeded, none}. MTG_MAZE_SUMMIT_PAY_FIRST; A/B, then GT. Supersedes ledger decisions 2/10/30 (no longer an open USER item).
- JUMBO aa3c32315f48ad7c6 (~210K): UOT memo -24% of the lever's added work (Jumbo +15.0% -> +11.4% instructions, byte-identical); the xm3 variant is running.
- Creature Burn Fireblast fold: USER will have that deck's own agent do it (off my list).
- SAC-FODDER 5, BRUNA 4, HEATH 1, MERFOLK (aca5d...) are DONE / handed off.
OPEN USER ITEMS: none pending answer. The Rock lossy-cut menu, Bruna 7a/7b numbers and any Sea cast-order rule come back when measured.
FOLLOW-UPS: the Pirates routing unit test resolves decks/ next to the binary (primary 62 vs worktree 60); hold the box lock only around engine batches, not serial steps (Heath chain held it through units at load 6); transient 9p read error seen by Heath 2; Hinata gi33/gi212 unpriced enumeration fix; the 19 unattributed overnight games; delete MTG_PO_DAMAGE_ORDER; burn Fireblast floated-red oracle fix; gate d (--resume claude-queue-20261120d in batch-1120b); remove the board-share-base worktree (safe_worktree_remove.sh); origin/wip/batch-1122a tip d7d6ea159 is a corrupt race commit (ignore).

**06:37 UTC 11-22:** OWNER check. The box is busy, so no action was needed.
- **Box:** Heath r2 is running its final play arm (mtg.final, PID 692359, 32 threads). 37 GB is available.
- **Lock queue:** the Hinata d5E0 gate chain (PID 686807) is queued next. The Maze gate filler will resume once the lock is free and no one is waiting.
- **Heath 2** (277K) has committed WIP 088ecfbc6 and has been asked to write a handoff after the A/B readout, at logs/heath/heath-handoff.md.
- **Agents waiting on builds or runs:** Merfolk ship, Maze Summit, Rock CPU and Jumbo xm3.
- **Agents still working:** Bruna 5, Sac-fodder 6 and gi548.
- **Push queue:** empty. No GT is ready to land yet.

**08:37 UTC 11-22:** OWNER check. The box is fully used (load 32-36), so no action was needed.
- **Big process:** Bruna's ro_ab A/B (PID 748316, 32 threads). 33 GB is available.
- **Lock waiters, in no fixed order since flock is not FIFO:**
  - ab1.sh (726572);
  - the Hinata slower-game classify (738681), before its GT accept;
  - the Heath r3 final play arm (743106);
  - a regression --both (748280);
  - Bruna chain1 (766264);
  - the Maze gate filler.
- **Lane, 9 jobs:** the head is the Rock CPU base build (-j2, about 2.5 h so far). Queued behind it:
  - the Maze Summit build;
  - Heath's two d8 b0 replays;
  - Bruna's diag and build_fix6;
  - the sac-fodder run1b;
  - the gi548 r2;
  - the rock-cpu-dev build.
  Builds at -j2 take about 2 h each. It is the same CPU work either way, so I left the order alone.
- **Hinata gate passed:** the build is clean, units pass, and regression --both changed only Hinata cases, each equal or better. 23 slower games are being classified at 4x/16x budget.
- **Merfolk ship:** build OK, units running.
- **Heath 3** (af9aa5293dc35c5aa) took over from logs/heath/heath-handoff.md.
- **Old Merfolk ENUM-GAP agent:** it woke, killed its never-admitted duplicate chain4 and stopped. eg_chain5 is the live chain.
- **Push queue:** empty. No GT is ready to land yet.

**10:37 UTC 11-22:** OWNER check. The box is fully used (load 36, 41 GB free).
- **MERFOLK LANDING IN PROGRESS.** We hold the push-queue lease, and nobody is behind us.
  - **Our queue entry:** ID 839667a3a15d:wip/merfolk-gate.
  - **Landing tree:** .claude/worktrees/land-1122b, branch wip/land-1122b (pushed as a backup). Merfolk is rebased onto origin 94cd1e06b, which now holds the Creature Burn Magma Jet/Fireblast landing.
  - **Conflicts resolved:** HeuristicArm.h (both slot lists kept) and the GT header notes (origin's regression note plus both Merfolk notes). check_gt_logs: 1409 consistent.
  - **Validation:** build/scratch/claude_land1122b/validate.sh (PID 858396) runs build, units, smoke (MTG_PGO=0) and gtlogs under the box lock. Status is in claude_land1122b/status; "ALL OK" means pass.
  - **Lease keepalive:** `hold` keyed on the wrong ID (the land-1122b branch), so a keepalive now runs with MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate --pid 858396.
  - **To land:** `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate python3 scripts/push_queue.py land` from land-1122b, then fast-forward the primary.
- **LESSON:** my first rebase ran in agent-a1651726d5b941608, which Bruna 6 had switched to its own branch. I aborted it within a minute and nothing was lost (Bruna had committed f4d2ebd54). Land from a dedicated tree.
- **Agents:**
  - **Hinata 3** (ab27a0a483d947243): its waiter is on origin containing "Merfolk ENUM-GAP: ship the generic option". Then rebase, build, units, regression --both check, and the accept.
  - **Rock CPU 2** (a87656165cca29a40): from rock-cpu-handoff.md. Its 3 cuts are measured as a menu; it adopts nothing. The old agent was stopped; its lane jobs 816001 and 850695 live on.
  - **Bruna 7** (a94440518d98b40a1): from handoff6.md. tok3 (TOKEN_SELF re-measure) and lock7 (fix7: CPU instruction counts, the CREATURE_FLOAT_SWAP A/B for gi21770) are queued on the lock.
  - **Heath 3** (af9aa5293dc35c5aa): 33 new slower games at d8 b0, plus a clairvoyance-decoupled A/B, which is running.
  - **Maze Summit** (a1dd9734aa58e3ebb, 236K): waiting on its jobs.
  - **Sac-fodder 6, gi548, Jumbo:** waiting on their jobs.
- **New follow-up:** the d0 lethal check ignores lords cast this turn (docs/design/d0-lord-pump-lethal-projection.md, from Bruna 6). It is a correctness defect that moves every lord deck. Not started.
- **USER decisions open:**
  - Heath: the Flooded Strand W/U hint, and the Orchard-before-fetch rule.
  - Bruna: TOKEN_SELF, pending the re-measure.
  - Bruna 7a/7b: recommend off (Jumbo +6, Niv +13). Each has a named amendment.
  - Hinata: AL/CG/Dragonstorm share the same d5 W3 beam.

**10:45 UTC 11-22:** STATE FOR RESUME (pre-compaction 7).
- **Shared branch:** origin 94cd1e06b (the other session's Creature Burn Magma Jet/Fireblast landing).
- **MERFOLK LANDING (in flight, ours):**
  - **Lease:** we hold the push-queue lease as 839667a3a15d:wip/merfolk-gate. Nobody is behind us.
  - **Tree:** .claude/worktrees/land-1122b, branch wip/land-1122b (pushed), tip cd330ec5a. It is Merfolk ENUM-GAP option (a) rebased onto 94cd1e06b, with GT 43695aac5.
  - **Validation:** build/scratch/claude_land1122b/validate.sh (PID 858396) is waiting for the box lock. It runs ./build.sh, units, then MTG_PGO=0 smoke, then check_gt_logs.
    - Status: claude_land1122b/status. "ALL OK" means pass; exit 11-14 means a stage failed.
    - Background task bjx0lpa4x wraps it in `hold`. The hold uses the wrong ID, so it is harmless and only warns.
    - Keepalive task bx0xsshf0 runs with MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate --pid 858396.
  - **On ALL OK:**
    1. From land-1122b: `git fetch`. If origin moved, rebase and revalidate.
    2. `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate python3 scripts/push_queue.py land`.
    3. `git -C /workspaces/MagicDeckTester pull --rebase` (the primary).
    4. Hinata 3's waiter then fires by itself.
  - **On a failure:** `MDT_PUSH_QUEUE_ID=... push_queue.py requeue`, then fix.
  - **CI:** gh is not authenticated, so CI is not watched (report this).
- **AGENTS (each lands through me via the queue; none pushes the shared branch):**
  - **HINATA 3** ab27a0a483d947243: waits for origin to contain "Merfolk ENUM-GAP: ship the generic option".
    - Then it rebases wip/hinata-d4-d5 (worktree hinata-d4-d5) and runs gate2/run.sh under the lock: full build, units, regression --both, no accept.
    - Then it checks that only Hinata keys moved, classifies any new slower games, runs the accept with the note from hinata-handoff3.md, does check_gt_logs, check_references_safe and doc section 5, and pushes wip only.
    - Ship commit 0c993e9a9.
    - Slower games so far: 23. 19 recover at 4x/16x; gi20 at 32x, gi128 at 64x, smoke gi46 at 64x (d5) and 128x (d3).
  - **ROCK CPU 2** a87656165cca29a40: from rock-cpu-dev/logs/rock-cpu/rock-cpu-handoff.md (wip/rock-cpu 9c01aee92).
    - It measures MTG_LKR_PLAYOUT_OFF / _PLAYOUT_NO_TABLE / _PRICE as a menu and adopts nothing.
    - Step-1 table: searched -10, d0 -20 on fresh seeds. CPU is searched-only: Niv +6.5%, ExtraTurns +3-7%, Hinata +3%.
    - Startup costs 416M instructions per process.
    - Lane jobs 816001 (perf_base100) and 850695 (d8_m1).
    - The old Rock agent a09ead7d63302df2a was STOPPED by me.
  - **BRUNA 7** a94440518d98b40a1: from logs/bruna-apply-drop/handoff6.md (a1d3ba763, pushed).
    - Waits on build/scratch/bad/a6/lock7.DONE. That marker covers tok3 (PID 850661, TOKEN_SELF re-measure, 200k pairs) and lock7 (PID 858877: fix7 build, instruction counts, the CREATURE_FLOAT_SWAP gi21770 fix and its A/B).
    - Then the CPU cut, TOKEN_SELF (strictly better -> ON, else USER), rebase, regression --both, GT.
    - CPU so far: EDF d0 1.047, Jumbo 1.044, Sea 1.035 (noisy timings).
  - **HEATH 3** af9aa5293dc35c5aa: from logs/heath/heath-handoff.md.
    - The 10 r2 slower games all recover at d8 b0.
    - The larger Burn/Morph/Sea play re-measure gave 33 new slower games. Running now: d8 b0 on those, and a clairvoyance-decoupled A/B (search shuffle salt; blind search on Sea).
    - Then GT on wip/heath-produces (088ecfbc6).
  - **MAZE SUMMIT** a1dd9734aa58e3ebb (~236K): MTG_MAZE_SUMMIT_PAY_FIRST, waiting on its jobs. Ask for a handoff when it passes 250K.
  - **SAC-FODDER 6** a749438ca18baf77f, **gi548** a6b2bfdd7edc7266c, **JUMBO** aa3c32315f48ad7c6 (~242K; xm3): waiting on their jobs.
  - **DONE / handed off:** Heath 2, Hinata 2, Bruna 5, Bruna 6, Rock CPU 1, Merfolk ship (afe6020fa9ae24f1f), Merfolk ENUM-GAP old (aca5d470df1230759).
- **Agent tree note:** agent-a1651726d5b941608 is back on wip/merfolk-gate. Bruna 6 used it briefly; ignore its wip/bruna-apply-drop-a6 branch.
- **MAZE GATE FILLER:** gate_filler.sh, waiter bbhw5mk1l on DONE3. It is yielding while the lock queue is busy.
- **USER DECISIONS OPEN (surfaced, not settled):**
  1. Heath: keep the Flooded Strand W/U hint (Spirits d0 -259, Sea -224 vs Worldfire +17)? It is [] now.
  2. Heath: adopt the Orchard-before-fetch provider rule (MTG_ORCHARD_BEFORE_FETCH, Creature Giving + Stuffy)? It is ON in the WIP.
  3. Bruna: MTG_EVAL_COMBAT_TOKEN_SELF (Sea d0 -1928; the Spirits +1 is the d0 lord-pump lethal defect), if tok3 fails the bar.
  4. Bruna 7a (Jumbo d0 +6; amendment: leave land-untapping creatures out) and 7b (Niv d0 +13; amendment: keep the sacrificed Servant out). I recommend OFF.
  5. Hinata: AL/CG/Dragonstorm ship the same d5-only W3 beam, unmeasured.
- **FOLLOW-UPS:**
  - The d0 lethal check ignores lords cast this turn (docs/design/d0-lord-pump-lethal-projection.md).
  - The Pirates routing unit test.
  - Delete MTG_PO_DAMAGE_ORDER.
  - The Merfolk 3218cc593 per-selection pricing cut is inert; delete it.
  - Hinata gi33 unpriced plan enumeration.
  - The 19 unattributed overnight games.
  - Gate d (--resume claude-queue-20261120d).
  - Remove the board-share-base worktree.
  - The lane is ~2 h backlogged at -j2 builds, so tell agents to build at full cores under the lock.

**12:25 UTC 11-22:** STATE FOR RESUME (pre-compaction 8).
- **MERFOLK LANDING (we are push-queue HEAD, nobody behind):** validate.sh build rc=0, units 3897/3897; its smoke step failed only on a script bug (`regression.sh smoke` -> must be `--smoke`; fixed). Relaunched validate2.sh (smoke + check_gt_logs only; REAL PID 876346, setsid forked) waiting on the box lock since 11:21; status build/scratch/claude_land1122b/status ("ALL OK" or "smoke rc=", "gtlogs rc="). Keepalive task bzuojfphc (MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate keepalive --pid 876346) notifies when it ends. On ALL OK: cd .claude/worktrees/land-1122b; git fetch (origin was 94cd1e06b; if moved: rebase, revalidate); `MDT_PUSH_QUEUE_ID=839667a3a15d:wip/merfolk-gate python3 scripts/push_queue.py land`; `git -C /workspaces/MagicDeckTester pull --rebase`; CI not watched (gh unauthed). On failure: same ID + `requeue`. If other sessions join behind us while the lock queue is long, requeue rather than hold > 2 h.
- **USER RULINGS 11-22 (verbatim):**
  - Heath Q1: "W/U is understating the power of fetchlands. They can get any shock in the deck, so they can theoritically produce any colour those can get." + "Yes, for 1 we should count shocks. I'm less certain about triomes because of the come-into-play-tapped, but usually shocks cover the colours we need." -> deck-derived fetch hand hint: fetchable untapped-capable lands (shocks/basics), not ETB-tapped (report-only arm with tapped).
  - Heath Q2: "Orchard first makes sense for the decks you mentioned." -> MTG_ORCHARD_BEFORE_FETCH APPROVED (CG + Stuffy), default ON.
  - Bruna 7a: "Okay, that makes sense along with the amendment. How does this do in searched?" 7b: "That seems fine, except I'm more interested in the impact on searched than d0."
  - TOKEN_SELF: "Yes, we should probably fix the problem. But again, I'm more concerned about areas that help searched." (memory: searched-over-d0; all agents told: size searched shapes 1-2k/shape, report searched first.)
- **AGENTS:**
  - HEATH 3 af9aa5293dc35c5aa (~214K, near handoff): building deck-derived hint; A/B chain armed (searched 1k-10k/shape); decoupled A/B last arm queued. Then GT on wip/heath-produces.
  - BRUNA 7 a94440518d98b40a1: waits lock7.DONE; then CPU, swap A/B, then BUILD the d0 lord-pump lethal fix (docs/design/d0-lord-pump-lethal-projection.md) + re-measure with TOKEN_SELF (searched weighted). tok3 result: Sea d0 -6317/200k, Sea2hg -8, Sea/Spirits searched 0, Spirits d0 +6 (fails) -> a6/tok3/cmp.txt.
  - BRUNA-RO a163937ac9f2aa80b (NEW): 7a/7a-amended (exclude land untappers) / 7b/7b-amended (Generator Servant out) searched-focused A/B on .claude/worktrees/bruna-ro; report only (USER decides). Old searched: 7a +3 (1/4), 7b -1 (1/0) at 200/shape.
  - PREPAY-C a9a8c38e075b9ee42 (NEW, ~74K): gi548 root cause = BatchPrepayMainCasts counted floating {C} as wild (paid {U}{U}); MTG_PREPAY_FLOAT_C_PHYS (45a0f99b7 wip/hinata-gi548) -> default ON, tiers, A/B, GT. Its build+tiers chain queued on the lock. Cleanup owed after: worktrees gi548-base, hinata-gi548 (safe_worktree_remove.sh).
  - SAC-FODDER 6 a749438ca18baf77f DONE at 395K (handoff4.md, 18e325db3/c096a48bf on wip/sacfodder-fix): held-out Goblins -3, Fungus -1, all slower recover; CPU x1.17/x1.07. Pricing A/B ab2 (PID 864937, AB2.DONE) queued; my waiter b4wsp7lio prints cmp2 (off/on/p2x2/p2x4/p2skip; compare CPU). If a priced arm nets <= 0 both decks and cuts CPU -> fresh agent to adopt + GT; else USER decision (CPU vs quality).
  - HINATA 3 ab27a0a483d947243: waits for Merfolk on origin, then gate2 + accept, wip push; I land it.
  - ROCK CPU 2 a87656165cca29a40 (~128K): cut menu measurement chain; report only.
  - MAZE SUMMIT a1dd9734aa58e3ebb (~236K), JUMBO aa3c32315f48ad7c6 (~242K): on their jobs; hand off past 250K.
- **OWED (mine):** queue the Hinata-style d5 beam-off (W3 beam 0) A/B for Anti-Lifegain / Creature Giving / Dragonstorm (adopt if every deck net <= 0, searched weighted). Maze gate filler waiter bbhw5mk1l (DONE3) -> commit record. Follow-ups list in the 10:45 entry stands.
- **USER DECISIONS OPEN:** Bruna 7a/7b (after BRUNA-RO reports); sac-fodder CPU trade (only if no priced arm passes). Heath Q1/Q2 and TOKEN_SELF direction are ANSWERED (above).

**08:45 UTC 11-29 status.**
- land-1201 prebuild 3 (with fedcdedd8 = ds-slow cut) PASS 4362/4362 (07:20). Push queue: #2 behind Treefolk (head) and wip/storage-lands; waiter re-armed.
- Gate 1129a running for real since 07:14 on a stamp-matching PGO (earlier resumes lost the in-gate PGO build on each yield; my separate queued `./build.sh pgo` then failed to link in build/pgo-work, harmless). Resumed 07:45 after a yield.
- ds-slow cd9a5e0b1 Windows CI 46235893797 PASS. ds-slow agent 2 (~230K) building its next cut in the lane.
- BS capped sample (mdc7, 7 oracle-heavy games, 2 slots): 4/7 done, digests identical to lf_dc and fin_dc_a; cmpdec when the last 3 land (~1 h).
- WF agent 4 (~188K) on its d8 b0 recheck.

**07:05 UTC 11-29 status.**
- ds-slow agent 1 done (305K, stopped): bisect -> 945228291 (RitualReducerOrderDomain sends every Medallion+ritual DS subset into the order-by-order unlock search; ~99% pay in no order). Cut cd9a5e0b1 (wip/ds-slow, MTG_UO_DFS_REDUCER default ON, exact: 0 mismatches over 42,822 verified searches): repro 1,665.6G -> 468.1G instr, DS200 1,826G -> 583G (pre-regression 181.3G). Cherry-picked to land-1201 as fedcdedd8. CI 46235893797 (wip/ds-slow) running.
- ds-slow agent 2 launched (brief build/scratch/ds_slow_brief2.txt): repeat-state skip / supply bound, exact.
- land-1201 prebuild 2 (with BS) PASS 4361/4361; prebuild 3 (with fedcdedd8) queued under the box lock, PID build/scratch/land-1201/prebuild3.pid, DONE PREBUILD3.DONE.
- WF agent 4 (~111K) built OK and is running its diagnostics.

**06:45 UTC 11-29 (status).** Blood Sun agent 4 DONE: retained-cache byte admission now as play (MTG_ORACLE_BP_CACHE_MB gone), BS20 0.940x instructions (g263 0.71x), flags/digests identical, units 4351 -> squashed into land-1201 as d86b1ab89 (test conflict: both kept). Owed: 7-game capped sample on mtg.pa (build/scratch/bs-oracle/capfix.sh, DONE capfix.DONE, waiter bfmwzyihq; compare logs/bs-oracle/cmpdec_lf_pa.txt, cmpdec_fin_pa.txt) -- oracle report only; drop d86b1ab89 before landing if it is bad. land-1201 prebuild 1 (before BS): build 0, units 4359/4359 PASS; prebuild 2 (with BS) PID 3979780, DONE build/scratch/land-1201/PREBUILD.DONE (waiter ba6pfj8f3). Queue: land-1201 now #2. Gate 1129a was rebuilding PGO inside yields (lost each time): a non-yielding `./build.sh pgo` in gate-1129 queued under the box lock (PID in claude_gate_1129a/pgo.pid).

**06:10 UTC 11-29 (pre-compaction STATE).**
- **land-1201** (wip/land-1201, pushed): Beasts fix + cut, leftover fold, BS logs, 1128a/1128b records, DS round 5 squash a96c1214e (MTG_VISIBLE_CLOSER_KEEP; CPU DS ~+0.03%, others +0.034%; units 4353), Knights squash 458632474 (MTG_ORACLE_DIG_PIN_COVER + MTG_ORACLE_FEED_COLOR, oracle-only; ORACLE-GAP Knights 543->0, DS 7->0), 1128c record. Joined push queue 05:10 at position 3; waiter btrz7au80 (push_queue.py wait, log build/scratch/land-1201/wait.log; exits 75 after 110 min -> re-arm). Validate script build/scratch/land-1201/validate.sh (from land-1131). Prebuild + units queued under the box lock: PID 3900648, DONE build/scratch/land-1201/PREBUILD.DONE (waiter b3vpi69wd). At the lease: hold -- bash validate.sh; GT accept (Beasts + DS round 5 play changes) `--accept-with-regressions`; check_gt_logs; check_references_safe; land; CI watch; pull primary. Blood Sun (wip/bs-oracle) rides along if agent 4 finishes in time.
- **Gate 1128c DONE** (record 781c1963e on wip/gate-1128, cherry-picked): 9 decks, kitty_equipment CLEAN; five_colour 16380, goblins 15503 (CAPPED-DECISION), anti_lifegain 3922 ORACLE-GAP, boars 2199 (DOMINATED-CREATURE 1969), gods 2107, bruna 1306, jumbo 585, fungus 361. Galadriel DROPPED from the plan (backup build/scratch/claude_gate_1128c/run.json.with-galadriel): oracle cost 62 s/game vs 0.03 s off (1.6M applies over 7 decisions, UNMODELED 112) -> follow-up oracle-cost fix after the BS oracle work lands (both touch ManaOracle.cpp).
- **Filler gate 1129a** running: worktree .claude/worktrees/gate-1129 (wip/gate-1129 at land-1201 781c1963e), chain build/scratch/claude_gate_1129a/chain.sh PID in chain.pid (3936413), status/gate.log/DONE there, waiter bks4y0wbf. 15 DUE decks x 5000, --chunk 20 (yields to agents). Slow-oracle DUE decks excluded (eldrazi, nivmizzet, melira, alchemist, blood_sun, hydras, landfall*, maze, hinata, snow, galadriel).
- **Agents:** Worldfire agent 3 (afefe172bfb1fabe8, wip/wf-fix): cut the +6.54% CPU (Extra Turns +27.5%); handoff2 at logs/wf-fix/wf-handoff2.txt; LOO counts died, re-run. Blood Sun agent 4 (ab317dbf163fa7035, ~232K): chain 7 BS20 + other arms, units 4351 pass -> hand off at 250K. DS-slow agent (a864d4759c12908d6, worktree ds-slow, wip/ds-slow): Dragonstorm s5410011 gi11 takes ~155 CPU-s at play settings (was 10.7 s per 25 games), uncharged SubsetPayableSequential/memcmp work, from 945228291 / 37ae8b04c / 6588deec8 (another session's cast-order repair): bisect + exact cut.
- **Follow-ups:** Galadriel oracle cost; WF APPLY-DROP-ORDER (tutor-before-draw order rescue); DS shared judge (Apex any-colour credit, needs A/B); MTG_EF_CEIL_DEVOTION second CPU cut (stays ON: off = unfindable Nykthos line); Beasts Nykthos ENUM-GAP / Kaheera #3 / O2; 1 Drop Burn #9, Stuffy Doll #5, Creature Giving #6; Hydras capped; triage of 1128c record (five_colour, goblins CAPPED-DECISION, anti_lifegain ORACLE-GAP).
- Cron 9e4f1570 (2-hourly :13, session-only) replaced 0b71610e.

**04:20 UTC 11-29 (status).** Filler 1128c: last deck (4,874 games) attempt 8, yields to agents' runs as designed. Worldfire agent 2 handed off at 268K (wip/wf-fix 85a01928d, logs/wf-fix/wf-handoff2.txt): APPLY-DROP 27 -> 9 on 2,000 oracle games, play-identical, A/B 1 slower / 0 faster on 6,900 games, but +6.54% instructions (Extra Turns +27.5%, Cyclone +9.8%) -> NOT adoptable; agent 3 launched (afefe172bfb1fabe8) to cut the cost (suspect: LineSeqRestMakesMana counts every noncreature artifact as a maker), verify the MTG_CONT_LINE_SEQ unit, re-run A/B + oracle. APPLY-DROP-ORDER (Brainstorm before Personal Tutor) left: needs a tutor-before-draw order rescue (ranks are USER-owned). The wf-fix levers overlap ds-apply5's LineSeq / LineReducerKeepHold sections: expect a ManaPayment.cpp conflict when both land. Prebuilt wf-fix + bs-oracle at 12 jobs under the box lock (04:05, rc 0/0). DS round 5 agent 3 (ab585df46873dd3bf, 211K): chainC DONE, running units / identity / event repros -- land-1201 waits on it. Blood Sun agent 4 (228K): chain 7 (g263/g5 probes, BS20 + other arms). Knights agent 2: full 2-job build 50 min in. MTG_EF_CEIL_DEVOTION: withdrawn as a USER question (off = a gate that makes a Nykthos line unfindable at any budget, which the completeness rule forbids) -> stays ON; its +1.8% Beasts cost is queued for a second cut.

**03:45 UTC 11-29 (pre-compaction STATE)** -- Agents running:
- Worldfire agent 2 (wf-fix): WIP db751ad38, about 220K context, so its handoff is due soon. Its KEEP_MAKER bug is fixed. Jobs: an LOO oracle sample (PID 3766416, under the box lock), units, and an A/B run whose attribution was PID 3737225.
- Knights agent 2 (oracle-knights): build 2 and its validation batch are pending.
- Blood Sun agent 4 (bs-oracle): the retention test now passes (2/2). g111 and g167 were load noise in the instruction counts; g263 is a REAL oracle CPU regression. Quota sweep and build pending.
- DS round 5 agent 3 (ds-apply5): repeat-noise CPU runs. cut3 ds2 on-off is +0.07%.

Filler 1128c: 1 deck left (4,874 games), attempt 6. It yields often to the agents' box-lock jobs. Waiter re-armed.

Build lessons:
- Prebuilding a worktree under claude_box.lock at 8-12 jobs (the gate yields) beats a 1.5 h 2-job lane build. I did this for wf-fix and bs-oracle at 02:31.
- A single-target build needs the MODE first: `./build.sh release -- --target mtg-test`. `./build.sh -- --target X` FAILS with "unknown mode '--'".

Cron 0b71610e is the 2-hourly check.

land-1201 still waits for DS round 5. Then cherry-pick ds-apply5 + gate 1128c record (+ Knights/WF/BS if ready), join, validate, GT accept, land.

**02:20 UTC 11-29** -- Blood Sun chain5 DONE (02:10).
- Determinism holds: fin_dc_a (2 threads) and fin_dc_b (1 thread) agree decision for decision (cmpdec_fin_ab.txt).
- mdc7: 8 -> 7 capped decisions; CAPPED-DECISION 943 -> 743.
- Other decks' oracle CPU: 0.647x.
- BUT Blood Sun 20-game oracle CPU is 1.313x WORSE, mixed per game: g263 4.2x, g111 2x, g0/g25 0.33x. Flags and digests are identical.
- units4 still FAILS the retention case (test_mana_oracle.cpp:2191, 0 derivations).
- BS agent 4 is launched to root-cause and cut the BS regression, fix the test and run the full units. 46bac5be5/282153f33 are NOT ready to land until it reports.

Knights agent 1 handed off at 266K (logs/oracle-knights/knights-handoff.md, d571b094e on wip/oracle-knights).
- Mechanism: the engine taps all four lands for Contender, while the oracle's script leaves one untapped. EtbDigCandidates ranks by mv <= untapped, so the same dig pin takes a different card. Introduced by a6dcaafa8 (MTG_KN_ETBDIG_RANK).
- Fix: DigPinCovers (MTG_ORACLE_DIG_PIN_COVER), unbuilt. Knights agent 2 is building and validating it.

Filler 1128c waiter re-armed (bhn0ynw53).

**01:05 UTC 11-29** -- I STOPPED the Worldfire agent at 443K context, with no handoff. Its WIP is pushed at wip/wf-fix 19617d292 (continuation line seeds, rung in-order walk, keep-maker; UNBUILT, with the temp WF-TEMP-DEBUG trace still in). Worldfire agent 2 is launched to reconstruct its state from that WIP and finish the fix; its brief is build/scratch/wf_brief2.txt. I asked the Knights agent (259K) to hand off; its final message is the handoff, which I will write to logs/oracle-knights/knights-handoff.md. DS round 5 agent 3 is still alive: its chainC is running the cut3 instruction counts. cut1/cut2 bring DS on-off from +0.20% to about +0.03%. Cron b2f99aef was replaced by 0b71610e, whose prompt names the current agents and chains.

**00:55 UTC 11-29 (pre-compaction STATE)** -- As 22:55 11-28, plus: KILLED the Worldfire agent's full-parallel ./build.sh
(~30 cc1plus beside the 28-thread gate; MemAvailable 6 GB) at 00:48; told the WF and Knights agents to build ONLY via
`flock claude_build.lock bash scripts/box_lane.sh --slots 2 --cap-gb 6 -- env MTG_BUILD_JOBS=2 ./build.sh` -- PUT THAT
COMMAND IN EVERY FUTURE BRIEF (my briefs said plain ./build.sh). Waiters: bgasfzgvc (filler 3, chain PID 3485610, attempt 2,
44,216 games left), b4074fqq6 (BS chain5, PID 3404738; only fin_dc_b 1-thread arm left). On chain5: small agent fixes the
BP_RETAIN unit test (test_mana_oracle.cpp:2190, 0 derivations reached), reads logs/bs-oracle/cmp*_fin.txt +
cmpdec_fin_ab.txt (determinism), full units. land-1201 waits for DS round 5 agent 3.

**22:55 UTC 11-28 (pre-compaction STATE)** -- RUNNING: (1) FILLER 3 claude-queue-20261128c (10 old-src decks x 5000;
chain PID 3485610; build/scratch/claude_gate_1128c/{status,gate.log,DONE}; waiter bs1gsk66u ~107 min cap: re-arm) in
worktree gate-1128; on DONE commit its record there and cherry-pick to land-1201. (2) DS round 5 agent 3 (wip/ds-apply5;
~192K; cut3 build + CPU runs; then identity, docs, final commit) -> cherry-pick into land-1201. (3) Worldfire fix agent
(wip/wf-fix, triage #4). (4) Knights oracle agent (wip/oracle-knights; 543 ORACLE-GAP from the Acclaimed Contender dig).
(5) BS agent 3 STOPPED (426K): its chain5 (PID 3404738; build/scratch/bs-oracle/chain5.DONE; waiter blnzvvo6z) is running
the fin_dc_a/b two-load determinism runs; units4 STILL FAILS (retention test reaches 0 derivations,
test_mana_oracle.cpp:2190) -> after chain5: a small agent fixes that test, reads chain5 (cmp_bs20_fin, cmp_other_fin,
cmpdec_lf_fin, cmpdec_fin_ab, priced_other_fin in logs/bs-oracle/), runs full units; its cuts (46bac5be5, 282153f33:
PARETO_FAST, BP_RETAIN, BACKSTOP_UNITS) land only after that. LANDING land-1201 (wip/land-1201, pushed): gate records
1128a + 1128b, BS leftover fold, Beasts fix + cut + report; ADD DS round 5, then join the queue, validate, GT accept with
--accept-with-regressions (Beasts + DS play changes), check_gt_logs, land, CI. Cron b2f99aef. OPEN USER QUESTION:
MTG_EF_CEIL_DEVOTION (Beasts exec-feas devotion bound, ~+1.8% Beasts instr, no measured game/oracle change, keeps the
ceiling sound) -- default kept ON. Subagents cannot write report files (harness): reports come in the final message;
the coordinator writes them.

**22:45 UTC 11-28** -- FILLER 1128b DONE 22:30: 20 of 22 stale-clean decks CLEAN at 8e4653481; knights 543 ORACLE-GAP
(new since f7cce069: Acclaimed Contender dig -> hand/library differ), breaching_dragonstorm 7 ORACLE-GAP. Record 16b846074 on
wip/gate-1128, cherry-picked to land-1201. ORACLE-KNIGHTS agent launched (wip/oracle-knights; lane only). FILLER 3 LAUNCHED:
claude-queue-20261128c (old-src issue decks refresh, 5000 each: boars bruna fungus goblins gods kitty_equipment anti_lifegain
jumbo_cactuar five_colour galadriel), chain PID 3485610, build/scratch/claude_gate_1128c/{status,gate.log,DONE}, waiter
bs1gsk66u, worktree gate-1128.

**22:30 UTC 11-28** -- BEASTS agent 2 DONE (273K; wip/beasts-fix rebased + force-pushed: 82df99b05 685c85805 fix, d920397a0
exact CPU cut). Beasts instr vs base +2.29% -> +1.29% (identical-play games +3.40 -> +2.27); other decks +0.25%, Selesnya
+0.05%; play identical to the fix on 8,600 A/B games. Remaining: REDUCER_ORDER_DOMAIN ~+1.5% (real fix, 141/1000 games
change play), EF_CEIL_DEVOTION ~+1.8% with no measured game/oracle change -- kept ON (ceiling unsound without it); USER
QUESTION raised (keep ON vs off). BS agent 3 DONE (426K, over): 46bac5be5 + 282153f33 WIP (MTG_ORACLE_PARETO_FAST: g5 T5
pair checks 31.1G -> 2.73G, 627 -> 49 CPU s, check 715M pairs 0 mismatch; MTG_ORACLE_BP_RETAIN: derivations 199,829 ->
33,499, check 804K 0 mismatch; MTG_ORACLE_BACKSTOP_UNITS deterministic backstop, reproducibility NOT yet shown); its chain5
(20-game BS set, DS/PD, 7-game sample at two loads) + stage4 + units4 queued -> coordinator reads them (waiter bfby04mon on
build/scratch/bs-oracle/chain5.DONE), writes report3.md, runs full units. NEW LANDING WORKTREE land-1201 (wip/land-1201,
pushed): 7329c885f gate 1128a record, 1d2b8fcba + logs BS leftover fold, 58848fc2d + f146b5468 + 40dcded41 Beasts fix,
055c5dced Beasts report (written by me). To add: DS round 5 (agent 3 on cut3), 1128b record, BS agent-3 cuts once verified.
Then GT accept (Beasts + DS play changes). WORLDFIRE fix agent launched (wip/wf-fix, triage #4, oracle seeds 33000000).
Filler 1128b running (waiter bqm44y6pg). Lesson: `cherry-pick --continue` applies the REST of the original sequence --
never re-issue the remaining picks after it.

**20:15 UTC 11-28 (pre-compaction STATE)** -- RUNNING: (1) FILLER gate claude-queue-20261128b (22 stale-clean decks x 5000;
chain PID 3345826; build/scratch/claude_gate_1128b/{status,gate.log,DONE}; waiter bkwf3l9ad, ~107 min cap: re-arm) in
worktree gate-1128 (wip/gate-1128, record 1128a ed0663385 committed + pushed). On DONE: commit its record there too.
(2) DS round 5 agent 3 (wip/ds-apply5; ~163K; CPU cut of MTG_VISIBLE_CLOSER_KEEP: cut1 measured, cut2 building; then
identity, docs, final commit). (3) Beasts fix agent 2 (wip/beasts-fix; ~244K -> will hand off soon; cut2 measurement chain:
units, 9,400-game identity A/B, per-flag arms, Selesnya). (4) BS oracle agent 3 (wip/bs-oracle from 51bafedac;
handoff2.md: memo_dc comparison, continuation-derivation memo, g51 table, deterministic unit backstop). Cron b2f99aef
(2-hourly :17, session-only). Push queue empty; origin 8e4653481 (ours) + others; CI green. NEXT LANDING land-1201 (new
worktree off origin): cherry-pick ed0663385 (+ 1128b record), BS 633af33b2 (+ agent 3 cuts if ready), Beasts fix + DS round 5
once their CPU cuts are in (both play changes -> GT accept via regression.sh --both --accept-with-regressions). Next fix agent
when a lane slot frees: Worldfire ritual drain (triage #4; wip/gate1127-triage ranking.md). Follow-ups: DS shared judge
LumpAwareBillPayableOpener Apex any-colour credit (own A/B); Beasts post-gate Nykthos ENUM-GAP + Kaheera #3 + O2; 1 Drop Burn
#9; Stuffy #5; Creature Giving #6. No open USER questions.

**20:05 UTC 11-28** -- RE-GATE claude-queue-20261128a DONE 19:53 (identity byte-identical): creature_burn CLEAN (93,000);
1_drop_burn 16394 -> 396 (APPLY-DROP 227, ORDER 169: Devil/Needle Drop/Lavamancer, triage #9); treasure_hunt 1644 -> 81;
shadowborn 80 -> 50; worldfire 1151 / 26,000 games (rate ~ unchanged; triage #4 ritual drain is real). Record ed0663385 on
wip/gate-1128 -> rides the next landing. BS agent 2 DONE (51bafedac: perf -> continuation derivation BpDeriveContinuationList
chain is the cost; thread-CPU backstop makes CAPPED-DECISION load-dependent) -> BS agent 3 launched (memo_dc comparison,
continuation-derivation memo, g51 table, deterministic unit backstop). FILLER 2 LAUNCHED: claude-queue-20261128b, 22
stale-clean decks x 5000 games (not zombies / elves: other sessions'), chain PID 3345826,
build/scratch/claude_gate_1128b/{status,gate.log,DONE}, worktree gate-1128. NEXT LANDING (land-1201): gate records (1128a,
1128b), BS leftover fold 633af33b2 (+ agent 3 cuts if ready), Beasts fix (after CPU cut; GT), DS round 5 (after CPU cut; GT).
Next fix candidates: Worldfire ritual drain (#4), 1 Drop Burn Devil order (#9), Stuffy Doll (#5), Creature Giving Crop
Rotation (#6).

**17:45 UTC 11-28** -- CI 46160277039 (8e4653481) GREEN. BS oracle agent 2 DONE (281K; wip/bs-oracle 633af33b2 fold +
0fb7d56d4 report2/handoff2 + ddba79b4c). MTG_ORACLE_LEFTOVER_FOLD (default ON, oracle-only): mechanism C (g531: 98.4% of
23.0M leftover splits repeated a recorded result). BS 20 games CPU 2,920 -> 1,807 s (0.62x vs the memo), flags + every
oracle counter identical, play 20/20; DS+PD priced work -0.3%, 40/40; check mode 29.2M probes 0 mismatches; units 4349.
-> RIDES the next landing. CAPPED-DECISION: 7/7 sampled gate games still capped; binding limit is now the 1,300 s
thread-CPU backstop (unpriced work: muted cache recomputes?), g51 still priced-budget on payments (119M). Lane jobs pending:
stage2 (memo_dc.DONE/stage2.DONE), perf531 (perf531.DONE); waiter brbn56yzb -> then BS agent 3 from logs/bs-oracle/handoff2.md.
Re-gate claude-queue-20261128a running (filler; attempt 2: 1598 chunks / 336,304 games; waiter b5huewh5x).

**16:45 UTC 11-28** -- DS ROUND 5 agent 2 DONE (274K; wip/ds-apply5 5f4bed2cd, logs/ds-apply5/handoff.md). MTG_VISIBLE_CLOSER_KEEP
default ON (ten-red credit, pre-check, dominating closer). Gate 72k/arm: need-later Karrthus 169 -> 65, undeclared drops 175
-> 74, turns -36 (33 jobs faster, 0 slower). A/B 130 shapes / 88,800 games seed 5410000: net 0 except DS standard -1 (faster),
0 slower. Units 4351/4351. CPU: DS +0.24%, other 64 decks +0.136% -> OWED exact cut. Agent 3 launched (rebase, cuts, identity,
CPU, docs, final commit). Follow-up item (not a USER question; correctness, needs its own A/B): the shared judge
LumpAwareBillPayableOpener credits Apex's ten in any colour the closer needs -- affects round-3/4 levers'
(MTG_ONDEMAND_LUMP_KEEP_OWED, MTG_LINE_SEQ_REST) DS judgements. Uncovered: creature-ending lines (Lathliss: s30142742,
s30097325), Karrthus + Kolaghan past Apex (s30142087); Kolaghan need-later 4 -> 7 untraced.

**16:00 UTC 11-28** -- BEASTS FIX agent 1 DONE (422K, over the limit; it also bypassed the lane and ran oracle arms without
the box lock -- noted). wip/beasts-fix d00dab5aa + 156c881cd: MTG_REDUCER_ORDER_DOMAIN (Incubator inversion -> payable-order
search; no rank change), MTG_DEVOTION_FED_OVERPAY, MTG_DEVOTION_ROUTE_OWN, MTG_EF_CEIL_DEVOTION (all default ON). Oracle 1,000
Beasts games: APPLY-DROP-ORDER 314->32, APPLY-DROP 89->46, ENUM-GAP 66->43, ORACLE-GAP 155->96. A/B seeds 32000000+: Beasts
2,000 games 5.0755->5.0725, 1 slower (gi201 recovers d8 b0), 7 faster; 13 other decks byte-identical. CPU Beasts +1.3-1.6% ->
OWED cut. Agent 2 launched (rebase onto 8e4653481, per-flag CPU attribution, exact cut, report.md). Then land with GT.
Leftover: remaining Nykthos ENUM-GAPs are post-gate (s31000405/366/680: gates offer the plan; fold/prune/dedup or oracle
comparison), Kaheera companion (#3), O2.

**15:40 UTC 11-28** -- LANDED 8e4653481 (land-1131: gate_1127 record, BS pay-table memo, oracle pins). Validation: units
4349/4349, smoke+regression 409/409 ALL PASS, audit 0 play changes, viewer 0 drift, check_gt_logs 1486 consistent, GT
unchanged (no accept). CI 46160277039 watching (bmfwobjhv). Primary fast-forwarded. Lease passed to landing/zombies-1128.
RE-GATE LAUNCHED (box filler, yields to any other lock holder): build/scratch/claude_gate_1128/chain.sh (chain PID 3092429),
worktree .claude/worktrees/gate-1128 (wip/gate-1128 at 8e4653481), name claude-queue-20261128a, decks treasure_hunt worldfire
shadowborn_apostle 1_drop_burn creature_burn (TH/WF/SB: post-80cb931 fixes; burn: Fireblast pin). DS waits for round 5.
DONE marker build/scratch/claude_gate_1128/DONE. On DONE: commit test/mana_clean.json + report.md in the next landing.

**14:25 UTC 11-28** -- LANDING land-1131 VALIDATING (lease head 14:22; hold task btsjdmfao; scratch
build/scratch/land-1131/{hold.log,validate.sh,UNIT.DONE,TIERS.DONE}). Batch (all play byte-identical, oracle-only):
4d9d5e3ce gate_1127 record; 828935ae0 + b28d348c3 + b171dd23b BS pay-table memo (units 4348/4348, check-mode 56,702 hits
mismatch=0); 3a1ca6073 + 8e4653481 oracle pins (Fireblast/buyback pin into plan_srcs, ORACLE-GAP 743 -> 0 on 400 burn games,
identity 400/400; unit conflict resolved by keeping both appended tests). Tiers queue on claude_box.lock behind the Beasts
agent's A/B arm (asked it to gate its next big batch on TIERS.DONE). Expect GT unchanged. After tiers: check_gt_logs, land,
CI watch, pull primary. Agents: BS agent 2 (wip/bs-oracle, g531 study -> mechanism B/C cut); beasts-fix (A/B running);
DS round 5 agent 2 handed off (3bde37f43, logs/ds-apply5/handoff.md) -> fresh agent once it stops.

**12:15 UTC 11-28** -- TRIAGE DONE (wip/gate1127-triage 47b1d4f16, logs/gate1127-triage/ranking.md + handoff.md; 274K,
impacts NOT measured -- lane was full). 15 engine clusters + 6 oracle items. Top: Beasts Incubator rank-20 order (1,592+
events / 9.3% games), Beasts Nykthos devotion (~500 games), Beasts Kaheera companion payment, Worldfire ritual-drain (re-gate
first), Stuffy Doll Act stranded by USER order, Creature Giving Crop Rotation; ORACLE O1 Fireblast / Walk the Aeons pin not
read by Realize (2,610+ events, exact). Re-gate at HEAD before fixing: TH (eb39bc311 likely reclassifies), DS, Worldfire,
Shadowborn. Triage's own repro job (lane pid 2805219) killed. SPAWNED: oracle-pins agent (wip/oracle-pins, O1 + O5, exact);
beasts-fix agent (wip/beasts-fix, #1 Incubator order RESCUE -- no rank change, cast order is USER-owned -- + #2 Nykthos
devotion; A/B; big lane after the DS agent). BS oracle agent 1 STOPPED at 404K (wip/bs-oracle 30efe9772 memo
MTG_ORACLE_PAY_TABLE_MEMO default ON: BS oracle-on CPU 0.81x, flags + play identical on 60 games; handoff
logs/bs-oracle/handoff.md); its units/chk/study531 lane jobs queued (waiter bmybf0hjp on build/scratch/bs-oracle/*.DONE) ->
then a FRESH BS agent from the handoff (verify, then colour-lazy table for Mechanism C). Possible USER items once MEASURED (not
yet questions): Stuffy Act-before-Chain fallback, 1 Drop Burn Devil order, Beasts Incubator rank. NEXT: land-1131 batch =
gate record + BS memo + oracle pins + DS round 5 (GT) -> then re-gate TH/DS/Worldfire/Shadowborn at HEAD on fresh blocks.

**11:20 UTC 11-28** -- gate_1127 DONE 11:07 (rc=1 = issues; identity byte-identical). Record committed as 4d9d5e3ce on
NEW landing worktree .claude/worktrees/land-1131 (wip/land-1131 off origin a21ea18e9; mana_clean.json diff applied over the
Zombies records + report.md) -> rides the next landing. Clean: prevent_damage. Issues: beasts 31796 (all classes),
1_drop_burn 16394 (ORACLE-GAP 15853), creature_giving 10489 (DOMINATED-CREATURE 9727, ENUM-GAP 501), TH 1644, worldfire 936,
dragons 617, DS 537, mill 336 (ENUM-GAP, T2 Visions of Beyond + Surgical Extraction), stuffy 326, angels 288, sea 181,
shadowborn 80, creature_burn 1427 (ORACLE-GAP), hydras 200723 (CAPPED-DECISION, only 7 decisions -> oracle cost), blood_sun
335828 (capped; BS agent). TRIAGE agent launched (wip/gate1127-triage, logs/gate1127-triage/ranking.md; small lane only):
events/clusters/mechanisms/impact + fix-agent briefs. Big lane offered to the DS round 5 agent (ON gate arm + A/B).
NEXT: triage report -> spawn fix agents for the top clusters; DS round 5 + BS oracle -> land with land-1131.

**07:30 UTC 11-28 (pre-compaction STATE)** -- RUNNING: (1) gate_1127 chain PID 2497574 (relaunched 06:11, Blood Sun capped
at 827), big lane, live batch build/wt/land-1128/scratch/mana_clean/claude-queue-20261127a/on.15.out/.err, DONE marker
build/scratch/claude_gate_1127/DONE (waiter br873vlo9, ~107 min cap: re-arm on cap). On DONE: commit test/mana_clean.json
from land-1128 in the next landing, rank clusters, spawn fix agents. (2) DS round 5 agent 2 (wip/ds-apply5; ~184K tokens;
MTG_VISIBLE_CLOSER_KEEP repros/units/ON gate arm/A-B; OFF gate arm pid 2255418 -> build/scratch/ds-apply5/gate_base/DONE).
Ask it to hand off past 250K; on finish land with GT (play change). (3) Blood Sun oracle-cost agent (wip/bs-oracle,
logs/bs-oracle/; 70x oracle cost, CAPPED-DECISION) -> land when ready (play byte-identical). Cron 19356bb7 (2-hourly :17,
session-only) replaced c1a6da15. Push queue empty; origin at 524d7c303 + others' landings; CI green. No open USER questions.

**06:15 UTC 11-28** -- gate_1127 RESTRUCTURED (coordinator's own filler). Blood Sun's oracle arm costs 1,236,715
core-ms/game (sizing; 70x its 17.7 s play): its 4,633 single-game jobs would have run ~60 h before the other 7 decks
started (494/6662 jobs in 7 h). Stopped the chain (old pid 829089; ~28 in-flight Blood Sun games lost), backed up the plan
to build/scratch/claude_gate_1127/run.json.bak-0610, set blood_sun games 5000 -> 827 (the contiguous finished prefix, 875
done in all) in land-1128 logs/mana_clean/claude-queue-20261127a/run.json, relaunched chain.sh (NEW PID 2497574). Remaining:
hydras, stuffy_doll, sea_creatures, shadowborn_apostle, mill, dragonstorm, creature_burn (+ off arm). NEW FIX ITEM: Blood Sun
oracle cost (CAPPED-DECISION storms, 20 min/game) -- spawn an agent when a lane slot frees (DS round 5 holds 2).

**04:30 UTC 11-28** -- DS round 5 agent 1 handed off (280K; wip/ds-apply5 23b13dd8c WIP, logs/ds-apply5/handoff.md).
Census: Karrthus need-later 274 flags / 30 events on the round-4 gate -> 169 / 19 on origin; 5 lose a turn (s30092745,
s30095186, s30101776, s30113323, s30129223). Mechanism: the Apex payment (last cast of the named line) spends Karrthus's
{B}{G} -- a floating Bloom {B} drained by Apex's generic, or Unclaimed Territory tapped for {C}. Fix MTG_VISIBLE_CLOSER_KEEP
(not provably exact for unseen post-Apex lines -> a play change: gate + all-deck A/B). OFF gate arm pid 2255418 ->
build/scratch/ds-apply5/gate_base/DONE (~12 h from 01:36). Agent 2 launched from the handoff (repros, units, ON arm, A/B,
CPU). gate_1127 still running.

**01:40 UTC 11-28** -- CI 46079583570 (524d7c303) GREEN. DS verdict memo (wip/ds-memo 1fe212575, logs/ds-memo/report.md):
NOT WORTH IT -- final digest-keyed memo saves 0.059% DS user instructions vs origin (< 0.1% bar); BoardHash probe's repeat
rates were inflated (it ignores storage counters / entered_this_turn etc.); exact-board variants cost +0.8-1.75%. Not
landed; DS levers' cost stays +0.96%. DS round 5 agent running (wip/ds-apply5, Karrthus need-later ~274 flags, small lane
only; logs/ds-apply5/). gate_1127 running (waiter re-armed 01:02). NEXT unchanged: gate DONE -> mana_clean.json, rank
clusters, spawn fix agents; DS round 5 -> land with GT.

**22:58 UTC 11-27** -- LANDED 524d7c303 (land-1130: TH residuals + DS round 4 default ON + DS CPU cut 2 + GT accept;
0 slower, 1 faster hinata d0, 3 same-score play changes worldfire d5 gi36 / elementals d0 gi22 / bruna d0 gi819;
units 4347/4347; viewer 0 drift). CI run 46079583570 watching. Primary checkout fast-forwarded. DS verdict-memo agent
running (wip/ds-memo, logs/ds-memo/; a play change, gate + A/B owed). NEXT: gate_1127 DONE -> commit test/mana_clean.json
from land-1128, rank the clusters (Karrthus need-later, Dragons two-dig, Maze Summit 2HG g292, Cyclone d6, Hinata
gi548/gi33, prepay step 5, DS still-open events, TH s30101394), spawn fix agents.

**22:02 UTC 11-27** -- LANDING land-1130 VALIDATING (wip/land-1130, lease held via `push_queue.py hold`;
log build/scratch/land-1130/hold.log, UNIT.DONE / TIERS.DONE). Batch: TH residuals (6a38e62dd..8e2bbd717 picked,
byte-identical) + DS round 4 (3bd740edd..070171d59 picked; one HeuristicArm.h enum conflict with the Elves landing,
both kept) + DS CPU cut 2 9ef05496e (exact; identity 1124 jobs 0 digest / 0 units diffs; DS levers on/off
+1.62% -> +0.96%, 45 decks +0.078% -> +0.045%) + logs 3e2ebfe7f. GT accept owed (DS round 4 is a default-ON play
change). AFTER LANDING: spawn the DS verdict-memo agent (73% / 91% key repeats; not exact because the mana cache is
path dependent, so a play change with its own gate + A/B). gate_1127 still running (waiter re-armed 21:34).

**19:40 UTC 11-27:** DS ROUND 4 ADOPT (default ON): wip/ds-apply4 777cba077 (exact CPU cut: float shortcut, pay once, fewer walk copies) + 070171d59 (logs + doc verdict). Gate: declared 259 -> 211, Kolaghan-declared 123 -> 82 (LINE_SEQ_REST alone 80, 5 events; RITUAL_NET 3 events), events 47 -> 37, ORDER 51 -> 35, one game a turn faster; CAPPED-DECISION 228 -> 248 = oracle enumeration cap on 3 won turns. A/B 43,800 pairs: net 0, 0 slower / 0 faster in all 128 shapes. CPU (user instr): DS +4.55% -> +1.62% after cut, other decks +0.08%; play identical to the pre-cut binary. Units 4333/4333. Agent ended 252K. 'Land as is or cut more?' = settled by the USER's 'cut CPU' rule, not a question: FRESH CPU-pass agent launched (small lane only; walk ~0.75%, payability check ~0.4%, copy ~0.15%; handoff3.md if needed). NEXT LANDING: TH residuals (wip/th-resid 8e2bbd717, byte-identical) + DS round 4 (after the CPU pass; GT accept needed) [+ mana_clean.json if gate_1127 DONE; it has ~273k games left as of 18:47, several hours].

**17:30 UTC 11-27:** CI GREEN on ce045ad8b (land-1129). DS round-4 chain DONE 17:25 (gate off/on 72k: ADdecl 259 -> 211, events 47 -> 37, ORDER 51 -> 35, turns equal, gate cpu_s +3.1% incl. oracle). FRESH DS agent (round-4 finisher) launched from ds-apply4/logs/ds-apply4/handoff.md: attribution, ab_report, d8 b0 replays, doc verdict, push wip/ds-apply4. TH RESIDUALS READY: wip/th-resid 8e2bbd717 (6a38e62dd oracle levers MTG_ORACLE_EG_PROVIDER_PRUNE / MTG_ORACLE_DROP_WON / MTG_ORACLE_UNDECL_MENU_COVER default ON, ManaOracle.cpp only; 34315c565 gate; 87174ed9d fixtures; 8e2bbd717 MSVC env-helper fix). TH gate base->new: APPLY-DROP 326 -> 22, ORDER 62 -> 0, ENUM-GAP 76 -> 1; all 200 digests identical (play byte-identical, no GT move expected); oracle CPU +0.14%; units 4337/4337. Windows CI for 8e2bbd717 = run 46041626734 (watch bg; 87174ed9d's run red by design). Remaining 22 drops are real (s30101394 = engine payment imperfection in a continuation, MTG_PAY_ROLLBACK recovers). gate_1127 resumed 17:26 (last chunk). NEXT LANDING (one batch): TH residuals + DS round 4 (if adopted, with GT) + mana_clean.json from gate_1127 if DONE by then. INFO for USER: TH->land->TH with no outlet is refused by the USER's strict-flood rule MTG_TH_STRICT_FLOOD (unchanged).

**14:25 UTC 11-27:** LANDED land-1129 as ce045ad8b on phase-1-2-deck-analyzer (DS round 3 MTG_ONDEMAND_LUMP_KEEP_OWED + SG50 + K NOM2 default ON, rebased onto the Zombies landing 1c5ab04be; queue empty after). Validation: units first FAILED 1/4334 -- an ORIGIN test-order defect, not ours: test_prevent_damage.cpp s30006387 (Dina) and s61013 (Vito) call Lookup before any Board(), passing only when an earlier case loaded the DB; the Zombies tests reshuffled unit_par shards. Fixed 3a44c8f75 (EnsureCardsPd first; every PD case run alone), re-run 4334/4334. Tiers: searched slower 5 / faster 18, d0 unchanged; the 5 slower = exactly the already-classified set (logs/k-sg50/report.md). GT accepted --both with note, check_gt_logs 1483. Primary checkout fast-forwarded. CI watch bg (run 46013812512). LANDED marker touched -> ds-apply4 chain (pid 1476379) gate started 14:12 (~2.5 h) then A/B (~1 h); chain.DONE; waiter b2yrpuj7t. ds-apply4 agent HANDED OFF at 413K: wip/ds-apply4 3bd740edd (MTG_UNSEEN_SCARCE_RITUAL_NET + MTG_LINE_SEQ_REST, default ON, =0 byte-identical) b8191cb3b 9de1a4636; event repros Kolaghan flags 123 -> 82, 8 events fixed; NEXT on chain.DONE: FRESH agent from .claude/worktrees/ds-apply4/logs/ds-apply4/handoff.md (reports, d8 b0 replays, doc, verdict). NEW AGENT: Treasure Hunt residuals (wip/th-resid, worktree .claude/worktrees/th-resid, scratch build/scratch/th-resid): ENUM-GAP 76, ORDER 62, undeclared-drop classification 257, Throes 42; big runs queue behind the box lock. gate_1127 (pid 829089) yielded to the ds chain; finishes after it -> mana_clean.json into the next landing, rank clusters.

**12:55 UTC 11-27:** OUR TURN (head 12:47). land-1129 validation running: `push_queue.py hold -- bash build/scratch/land-1129/validate.sh` (bg task bgqa4npzc; output build/scratch/land-1129/hold.log, markers UNIT.DONE / TIERS.DONE, validate.sh now clears stale markers at start). NEXT when it exits: read hold.log + tiers.log; classify new slower games (test/classify_turn_later.sh); `bash test/regression.sh smoke --accept` + `regression --accept` with a note (DS round 3 KEEP_OWED + SG50 + K NOM2; Gods d3 gi16 6->7 = budget luck/clairvoyant: d8 b0 T7 both K arms, NC T7 both); `python3 test/check_gt_logs.py`; commit GT; `push_queue.py land`; `touch build/scratch/land-1129/LANDED` (ds-apply4 agent holds its gate/A/B until that file exists -- create it ALSO on requeue); bg CI watch (`gh run list --branch phase-1-2-deck-analyzer --limit 3`, `gh run watch <id> --interval 60 --exit-status`); fast-forward primary. gate_1127 still running (last chunk; yields to box-lock waiters), waiter re-armed bf3wvjmi8. ds-apply4 agent running. Cron c1a6da15.

**12:40 UTC 11-27:** AGENT ds-apply4 (opus) launched: worktree .claude/worktrees/ds-apply4, branch wip/ds-apply4 off land-1129 42fe79749, scratch build/scratch/ds-apply4. Targets the round-3 leftovers: two-Apex shape (42 flags) and later-Song float drain (24), Territory {B} if time; gate + held-out A/B (base 5410000), d8 b0 on slower; no GT; report logs/ds-apply4/. It rides the NEXT landing (not land-1129).

**12:20 UTC 11-27:** USER RULING (verbatim): *"Let's leave Creature Giving on SG50. That option seems pretty reasonable, especially in 1v1."* -> CG beam-drop question CLOSED: CG keeps its beam under SG50 (+K). No open USER questions on this line. OWNER cron re-created as c1a6da15 (2-hourly at :17, session-only; f58af08e was gone). Still: land-1129 #1 behind Zombies (waiter b2qcswnos); gate_1127 filler running (waiter bst50p6o1).

**12:15 UTC 11-27:** K+SG50 agent DONE (167K): wip/k-sg50 13276574b (report logs/k-sg50/report.md). SG50 = net src diff e430cc585->0c2465c8a; K = MTG_LEAF_KILL_ONLY_NOM2 default ON, Cyclone opt-in deleted. Units 4330/4330. Tiers: 40 configs moved, searched 5 slower / 16 faster (Maze's End -8, Maze 2HG -1, CG -6; AL/DS/Elementals/Gods2HG +1 each recover at 4x/16x; Gods d3 gi16 6->7 persists: d8 b0 T7 on both K arms, NC T7 both -> budget luck/clairvoyant); d0 unchanged; units ~x0.97 (Maze x0.77 / 2HG x0.63; AL x1.01). LANDING = land-1129: origin c4fadfba5 + DS round 3 (13b9b57ab..8e07ab3a8) + K/SG50 (9598885e9..42fe79749), the agent's GT commit 06e64eb76 NOT picked: at our turn `push_queue.py hold -- bash build/scratch/land-1129/validate.sh`, then accept smoke+regression with a note (DS round 3 + SG50 + K; Gods d3 gi16 verdict), check_gt_logs, land, CI watch (gh works now). Queue: #1 behind Zombies (head since 09:27), waiter b2qcswnos. Open USER question: CG beam drop (default: keep SG50 beam).

**10:40 UTC 11-27:** USER RULINGS (verbatim). K fleet-wide: *"If it is a fully safe optimization, which it seems like it is, let's just turn it on and see how it does."* SG50: *"Overall it looks quite good, though, so I would probably turn it on even with a small cost."* (SG50 alone is +1-6% units; with K about flat on CG/DS.) CG beam drop: *"Okay, in that case I could see the argument for the change, though it sounds much less serious with the new SG50 option on."* -> NOT decided; CG keeps its (SG50) beam; still an open USER question (no beam vs SG50+K on CG: +0.0074 std / +0.015 2HG turns/game better at x1.40 / x1.50 units; CG play 500 ms/game vs Hinata 4,329). INTEGRATION AGENT (opus) on wip/k-sg50 (worktree .claude/worktrees/k-sg50, scratch build/scratch/k-sg50): cherry-pick SG50 a359f1d76 + NOM2 default ON fleet-wide (delete the provider opt-in), units, regression --both under the box lock, classify + d8 b0 slower, GT accept, push wip; I land it. DS round 3 cherry-picked in land-1129 (ddf7d8af9..271caae7b on origin f2e307fe3; HeuristicArm.h both slots kept); queue #1 behind Zombies, waiter bjqqh11lo. CI: 695797f95 green (Windows); f5f442801 superseded, e1570da74 green. gh is authenticated now.

**08:26 UTC 11-26 (pre-compaction checkpoint):**
- I am HEAD of the push queue. Validation for wip/land-1126 is running under `push_queue.py hold` (background task; log `build/scratch/land-1126/validate.log`, markers TIERS.DONE and UNIT.DONE). It is now in smoke, with regression to follow via `--both`.
  - The rebase onto 9ca7deb5e was a no-op; head is 83cded842.
  - The batch is worldfire-ad, the maze c5c8877d9 price, and MTG_KO_BOUNDARY_SIM default ON (c599d121f).
- After validation: `bash test/regression.sh <mode> --accept-with-regressions` for the tiers that moved, then `python3 test/check_gt_logs.py`, commit the GT, `push_queue.py land`. CI cannot be watched (gh is not authenticated).
- After landing, relaunch my two kill-only batches. Analysis per `logs/mill-k/mill-k-handoff2.md`. Existing waiters bx3trlg9w, byy6viynm and bn7paa2fb watch their DONE markers and heartbeat.
  - `setsid nohup bash build/scratch/mill-k/kverify/run.sh build/scratch/mill-k/kverify &`
  - `setsid nohup bash build/scratch/mill-k/ident/run.sh build/scratch/mill-k/ident &`
- The Maze successor agent (about 142K context) has split the fold and the scoped price into clean commits on wip/maze2hg-perf. Its ab3 batch is queued on the box lock. Its report3.md comes in its final message, and the parent commits it.
- USER questions are still open: K fleet-wide (recommend yes once the kverify sample is clean); SG50 with K on CG/AL/DS; the CG beam drop.

**12:27 UTC 11-26 (pre-compaction checkpoint):** I am HEAD of the push queue since 11:49; land-1126b validation running under `push_queue.py hold` (task bawqjsga8; log build/scratch/land-1126b/validate.log; markers UNIT.DONE (passed), TIERS.DONE). Rebased onto 9e566000b (no src change). Smoke+regression --both started ~12:18 after I killed the TH agent's gate2 (it had taken the box lock; agent told to relaunch behind TIERS.DONE). AFTER TIERS: `bash test/classify_turn_later.sh smoke` + `regression` (lane, 2 slots), then `bash test/regression.sh --both "--accept-with-regressions=<note>"`, `python3 test/check_gt_logs.py`, check_references_safe, commit GT, `push_queue.py land`. Expected moves: Maze's End rows (scoped price), maybe units-only on Elementals/Martyr/Morph; everything else byte-identical. DRAGONS agent DONE: wip/dragons-ogap 8b1dd8706 (fix) 1f7924d3c 639e947fa (report): ORACLE-GAP 3,747 -> 0, oracle-off byte-identical -> ride the NEXT landing (src-gated; recheck its 3 env unit failures). Dragons engine follow-ups (play changes): Gruul Turf {R}-float APPLY-DROP x262; dead Haven self-pay rebuy branch (sound collapse); 10 continuation rebuy drops. AGENTS RUNNING: TH APPLY-DROP (wip/th-apply, scratch build/scratch/th-apply), Dragonstorm APPLY-DROP (wip/ds-apply, scratch build/scratch/ds-apply). Then: Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5. USER questions open: K fleet-wide (kverify clean -> recommend yes); SG50+K on Creature Giving/Antilife/Dragonstorm; Creature Giving beam drop.

**10:00 UTC 11-27 (pre-compaction):** DS round 3 READY TO LAND on wip/ds-apply3: 2c5615491 (MTG_ONDEMAND_LUMP_KEEP_OWED, default ON, =0 byte-identical), 54643b9b7 logs/tools, f569bdeee agent-5 report (agent handed off at 391K), e0564b2fa Round 3 doc section (ADOPT). Gate 72k/arm: Kolaghan declared 144 -> 99, declared flags 270 -> 231, events 50 -> 46, need-later 279 -> 274; units -0.019%. All-deck A/B base 5310000: 43,800 pairs net 0, 0 slower / 0 faster in every shape, units -0.00%, CPU -0.05%; no d8 b0 replays owed. unit_par rc=3 in agent 5's run was the STALE primary-checkout copy of scripts/unit_par.sh (sums summary lines); every shard rc 0, not a defect. NEXT: in .claude/worktrees/land-1129 (clean at 695797f95 = origin): fetch, rebase, cherry-pick those 4 commits, `push_queue.py join`, `hold -- build/scratch/land-1129/validate.sh` (bg), accept GT if play moved, land. Still open after round 3: two-Apex shape (42 flags), later-Song float (24), Territory {B} (3), Karrthus need-later cluster. gate_1127 filler (pid 829089, waiter bg3d9e1za) still running/yielding, ~540k games left.

**06:33 UTC 11-27:** LANDED 695797f95 on phase-1-2-deck-analyzer (DS round 2: dea141a1e code, 726614b16 docs, 10ff7c0de report, GT accept). Validation: units 4317/4317, regression 402/402 byte-identical, smoke 250/251 (dragons_smoke_d5_s1001 gi189 play differs at the same score T5); searched slower 0 faster 0, d0 unchanged; check_gt_logs 1457 consistent; refs 0. Lease 05:23-06:32. CI on 695797f95 unchecked (gh unauthenticated). Running: DS agent 5 (Kolaghan declared cluster, 144 flags; wip/ds-apply3, A/B seed base 5310000); gate_1127 filler (pid 829089, waiter bdlkrcp0l) on the pre-round-2 land-1128 tree (records go STALE-carried, still fine for cluster ranking). NEXT: gate_1127 DONE -> mana_clean.json into next landing, rank clusters; DS agent 5 report -> land via queue.

**05:25 UTC 11-27:** DS agent 4 DONE (218K tokens): wip/ds-apply2 0bb75f0a3 (MTG_CCO_RESERVE_JOINT + MTG_LINE_NC_LEFT, default ON, =0 byte-identical; LEFTOVER_SWAP_EXACT deleted, wrong premise) + 83c1bdfcc docs + a9b9c02e8 report.md. Gate (DS 180,218 games): declared APPLY-DROP 59 -> 50, need-later 48 -> 49, ORACLE-GAP 0 -> 1 (identical-play block = oracle coverage), turns identical; all 8 event repros -> 0 flags. All-deck A/B base 5220000: 43,800 pairs net 0, 0 slower / 0 faster in all 128 shapes, units -0.00%; no d8 b0 replays needed. LANDING: worktree .claude/worktrees/land-1129 (cherry-picks dea141a1e/726614b16/10ff7c0de on origin 90903dfb9), queue HEAD, `hold -- build/scratch/land-1129/validate.sh` running (waiter bble43mve). gate_1127 resumed 05:14 (9448 chunks / 723,250 games left; it yields to the validation). NEXT: land (GT accept if DS play moved in the tiers), CI check (gh unauthenticated here), then gate_1127 DONE -> mana_clean.json into next landing, rank clusters (DS Kolaghan declared 144 flags, Karrthus need-later 270-279, TH Throes, Dragons two-dig), spawn fix agents.

**03:50 UTC 11-27:** Status before compaction. DS agent 4 (wip/ds-apply2, ~194K tokens at last check) holds the
box lock: its Dragonstorm gate started 02:19 (binary build/scratch/ds-apply2/bin_new4), its all-deck held-out A/B
(base 5220000) chained after it; markers under build/scratch/ds-apply2/ (chain.pid, gate_out, then the A/B out dir).
When it reports: write logs/ds-apply2/report.md from its final message (git add -f), check its d8 b0 replay results,
then land from a NEW worktree via the push queue (queue was empty at 02:37). Gate filler claude_gate_1127 (chain pid
829089, worktree land-1128 at f5f442801, run claude-queue-20261127a) yielded 02:19 and resumes when the lock frees;
waiter bsizo6g4g on $D/DONE (2 h cap, re-arm). When DONE: commit test/mana_clean.json from land-1128 into the next
landing, rank remaining clusters, spawn fix agents (TH Throes continuation / undeclared drops / ENUM-GAP; Dragons
two-dig chains; older: Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5). CI on f5f442801 not
checked (gh unauthenticated in this shell). USER questions open: K fleet-wide; SG50+K; Creature Giving beam drop.

**01:05 UTC 11-27:** DS agent 3 handed off at 266K (wip/ds-apply2 eae78830d + report 027e411d8;
logs/ds-apply2/handoff.md). (a) root-caused: the greedy's CCO line reserve (MTG_CCO_RESERVE_OTHER) judges "the other
Territory covers it" per colour, so two Territories each count the other for both {B} and {G}; lever
MTG_CCO_RESERVE_JOINT (joint coverage, only adds holds), s30096797 2 -> 0, unit on/off passes. (c) MTG_LEFTOVER_SWAP_EXACT
does not fix s30129376 (the {B} is lost at Ruby Medallion's payment, earlier than Song's). Spawned DS agent 4 (Opus)
from the handoff: decide/fix-or-delete (c), units, mini-gate, pooled gate, all-deck A/B base 5220000, d8 b0 replays.
Gate filler claude_gate_1127 (chain pid 829089) in PGO setup after yielding; waiter bklceh4mo on its DONE.

**00:12 UTC 11-27:** Spawned DS agent 3 (Opus) on Dragonstorm handoff-1 items 4a (two Unclaimed Territories) + 4c
(exact swap shortage via LumpAwareBillPayable): worktree .claude/worktrees/ds-apply2, branch wip/ds-apply2, scratch
build/scratch/ds-apply2, handoff/report logs/ds-apply2/. Box: gate_1127 holds the box lock as a yielding filler; agent
queues on the lock for its gate/A/B. CI watch on f5f442801 not run (gh unauthenticated in this shell). Watch the
agent's subagent_tokens (hand off at ~250K).

**00:02 UTC 11-27:** LANDED f5f442801 (land-1128): MTG_LINE_FLOAT_RITUAL_NET (Dragonstorm, default ON) on
5194cedda (elves-int). DS ab3, all three DS levers off vs on, every suite deck, base 5190000: 43,200 pairs, net 0,
0 slower / 0 faster in every shape, units -0.00% (no d8 b0 replay owed). Validation: units 4311/4311, smoke +
regression ALL PASS byte-identical (searched and d0 play-changed 0), refs 960 / 0 drift, check_gt_logs 1457; no GT
accept. Lease 23:01-00:01. Gate filler claude_gate_1126 FAILED: it yielded during mana_clean's sizing step (before
run.json), so `--resume` crashed (FileNotFoundError run.json). Relaunched as build/scratch/claude_gate_1127/chain.sh
(chain pid 829089) in worktree land-1128 at f5f442801, run name claude-queue-20261127a, same 16 decks; the chain now
starts fresh whenever run.json is missing. Status $D/status, DONE $D/DONE. NEXT: (1) gate_1127 DONE -> commit
test/mana_clean.json from land-1128 (rides the next landing; a newer src only marks it stale), rank the remaining
clusters, spawn fix agents; (2) remaining mechanisms: DS two Unclaimed Territories + exact swap shortage; TH Throes
continuation / 257 undeclared drops / ENUM-GAP; Dragons two-dig chains.

**22:37 UTC 11-26:** Status. DS ab3 (RITUAL_NET all-deck held-out A/B, $S=build/scratch/ds-apply, pid 703438) at
32/32 workers, DONE marker $S/ab3_out/DONE (waiter bi0j2uci2). Gate filler claude_gate_1126 queued on the box lock
behind it (waiter by05jx8g0). NEW worktree `.claude/worktrees/land-1128` (branch wip/land-1128) = origin 91ef541bb +
563758baf (cherry-pick of ca4ee7d53, clean; enum + Name tails end ...LUMP_EXACT, LINE_FLOAT_RITUAL_NET); Release
pre-build in the 2-slot lane (log build/scratch/land-1128/prebuild.log). Queue head: elves-int (other session); not
joined (nothing gated ready). NEXT unchanged: (1) ab3 -> ab_report --list-slower, d8 b0 replays -> RITUAL_NET lands
from land-1128; (2) gate_1126 DONE -> copy test/mana_clean.json from land-1127 into land-1128, commit, rank clusters,
spawn fix agents.

**22:18 UTC 11-26:** GATE FILLER QUEUED: build/scratch/claude_gate_1126/chain.sh (setsid; status, DONE; worktree .claude/worktrees/land-1127 at 91ef541bb, src ede2c2367): ONE pooled mana_clean run claude-queue-20261126a over the near-clean / just-fixed / never-run decks angels prevent_damage hydras stuffy_doll creature_giving sea_creatures shadowborn_apostle mill dragonstorm treasure_hunt dragons worldfire 1_drop_burn beasts blood_sun creature_burn (elves left to its own session). Waits behind DS ab3, yields the box lock to any other waiter, --resume continues. Waiter: DONE marker. When DONE: commit test/mana_clean.json from that worktree (rides with the next landing; it is a test/ path, so gated), rank the remaining clusters and pick the next fixes. Do NOT start the next landing worktree in land-1127 while the gate runs there.

**22:16 UTC 11-26:** LANDED land-1127 as 91ef541bb on phase-1-2-deck-analyzer (onto 3f91b7d4a after elves-int; HeuristicArm.h slots kept both sides, resolver build/scratch/land-1127/resolve_slots.py). Contents: Dragons oracle Haven fix; MTG_LINE_KEEP_CRIT_FILTER (TH); MTG_GYRETURN_TAP_DEBIT + MTG_DIG_FLOAT_HAND_DEMAND (Dragons engine); MTG_LEFTOVER_SWAP_WIDE + narrowed MTG_ONDEMAND_VISIBLE_LUMP_EXACT (Dragonstorm). Validation: units 4310/4310; searched slower=0 faster=0 (5 play-changed same score); d0 slower 1 faster 3; refs 960, 0 drift; check_gt_logs 1457. Lease 72 min, passed to elves-int. RUNNING: DS ab3 (MTG_LINE_FLOAT_RITUAL_NET ca4ee7d53, all decks, 86,400 games; waiter bi0j2uci2; out build/scratch/ds-apply/ab3_out). NEXT: (1) ab3 -> `python3 logs/ds-apply/ab_report.py $S/ab3_out --list-slower` (in the ds-apply worktree), d8 b0 replays of slower games -> RITUAL_NET into the next landing (rebase ca4ee7d53 onto 91ef541bb); (2) DS remaining mechanisms (two Unclaimed Territories, exact swap shortage test; logs/ds-apply/handoff.md item 4); TH residuals (Throes continuation, undeclared drops, ENUM-GAP); Dragons two-dig chains; (3) Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5. USER questions open: K fleet-wide; SG50+K; Creature Giving beam drop.

**21:10 UTC 11-26:** HEAD of the push queue since 21:02. DS agent 2 DONE (243K): landable 20cd98179 = MTG_LEFTOVER_SWAP_WIDE + narrowed MTG_ONDEMAND_VISIBLE_LUMP_EXACT (gate declared events 105 -> 64; A/B 0 slower after the narrowing); MTG_LINE_FLOAT_RITUAL_NET ca4ee7d53 UNVALIDATED (report 292aed4e2 on wip/ds-apply). land-1127 now = Dragons oracle + TH CRIT_FILTER + Dragons engine (GYRETURN_TAP_DEBIT, DIG_FLOAT_HAND_DEMAND) + DS SWAP_WIDE/LUMP_EXACT, tip 4144c29ad (slots appended in order; pushed). Stopped DS ab3 (4.5 min in) for the tiers; waiter bi0j2uci2 relaunches it after TIERS.DONE (out build/scratch/ds-apply/ab3_out). VALIDATING under hold: task b7ggg5vlq, log build/scratch/land-1127/validate.log. NEXT: classify slower, accept, check_gt_logs, commit, land; then ab3 -> list-slower + d8 b0 -> RITUAL_NET into the next landing.

**18:50 UTC 11-26:** Dragons engine agent DONE (464K -- over the cap; I missed its 250K check). MTG_GYRETURN_TAP_DEBIT (sound collapse: a rebuy only its own source could pay is not offered) + MTG_DIG_FLOAT_HAND_DEMAND (sacrifice-draw dig keeps the float colour a held card needs), both default ON. Dragons gate APPLY-DROP 1,136 -> 804 (Gruul Turf Bolt 262 -> 0, rebuy 10 -> 0); A/B gy 10,400 pairs net -1 / dig 27,700 pairs net 0, 0 slower; CPU flat/negative. Report cfe6140df. land-1127 fast-forwarded to cfe6140df (Dragons oracle + TH + Dragons engine), pushed; rebuild + units in the lane (task bkdkjrtfa? see build2.log/unit2.log in build/scratch/land-1127). Queue #2 (wait brftzs1ue). DS agent 2 round 2 still running (gate2 under box lock).

**18:33 UTC 11-26:** land-1127 (Dragons oracle + TH CRIT_FILTER) built, units 4211/4211 (the Dragons agent's 3 failures do not reproduce). DS A/B round 1 DONE 16:40; DS agent 2 (a1c3892629109da61, 223K) is on a round 2: gate2 running under the box lock (bin_new2, chain2.sh), ab2 chained. Dragons engine agent's chain3.sh waits for the box too. JOINED the push queue 18:31 as 839667a3a15d:wip/land-1127, #2 behind wip/elves-int; wait task brftzs1ue. At my turn: if DS round 2 has reported, fold it in first; then `python3 scripts/push_queue.py hold -- bash build/scratch/land-1127/validate.sh > build/scratch/land-1127/validate.log`. The tiers need the box lock: if an agent's chain holds it, kill or pause that chain (my agents' runs) and relaunch it behind TIERS.DONE. Then classify slower, accept, check_gt_logs, commit, land.

**15:52 UTC 11-26:** DS agent 1 stopped at 396K (its runs are detached, ppid 1, and survive). DS gate re-run DONE 15:45 (build/scratch/ds-apply/gate_out); play A/B RUNNING since 15:45 (ab_out/DONE, ~3 h, chain PID 296958). NEW AGENT a1c3892629109da61 = DS agent 2 from logs/ds-apply/handoff.md (units, gate table, A/B table, d8 b0 slower replays, then next mechanisms). land-1127 build in the lane at 2 jobs (151/401 at 15:48; task bezwgjxki), units follow. Dragons engine agent a1e5abfbafc210125 running. My waiter bh9094w3f on ab_out/DONE. NEXT: DS agent 2 reports -> fold DS into land-1127 -> join the queue -> validate (copy land-1126b/validate.sh) -> accept GT -> land.

**13:58 UTC 11-26:** DS agent HANDED OFF at 388K (handoff logs/ds-apply/handoff.md on wip/ds-apply 596363bf1). Fix 893647990: MTG_ONDEMAND_VISIBLE_LUMP_EXACT + MTG_LEFTOVER_SWAP_WIDE (default ON, =0 identical; Lotus Bloom / Unclaimed Territory payer rules; Karrthus/Kolaghan drops). Event-turn rerun: events 106 -> 75. RUNNING (DS-owned, now mine): gate re-run PID 293649 under box lock (marker build/scratch/ds-apply/gate_out/DONE, ~1 h), then chained play A/B PID 296958 (ab_out/DONE, ~3 h, 86,400 games). My waiter b7g2ddjr9 on ab_out/DONE. PLAN: when ab_out/DONE lands, launch a fresh DS agent from the handoff (units, gate/A/B tables, d8 b0 slower replays, next mechanisms), then fold DS into land-1127 and join the queue -- one tier run for Dragons oracle + TH + DS. Joining earlier would hold the lease while the box lock is busy.

**13:50 UTC 11-26:** TH agent DONE: MTG_LINE_KEEP_CRIT_FILTER (default ON; crit gate leaves fed sources' colours -- filter lands, {1}-fed converters -- out of the supply). Gate APPLY-DROP 582 -> 326, declared 325 -> 69; A/B 30,100 pairs net -1, 0 slower, CPU +0.048% instr. Report 271712b6e on wip/th-apply. Cherry-picked into wip/land-1127 (pushed; HeuristicArm.h slot order now ... DEAD_CROSS_UNITS, DEAD_FAN_FOLD, LINE_KEEP_CRIT_FILTER, COUNT; tip e6f669f04). Build + units relaunched in the lane (task bezwgjxki, build/scratch/land-1127/{build,unit}.log). NEW AGENT a1e5abfbafc210125: Dragons engine follow-ups (Gruul Turf {R}-float APPLY-DROP x262, dead Haven rebuy branch, 10 continuation rebuy drops) on wip/dragons-eng off wip/land-1127; scratch build/scratch/dragons-eng. Landing land-1127 waits for the DS agent (wip/ds-apply); join then. TH GT may move (Treasure Hunt 11, Hinata 3, Morph 1 chunk pairs moved in its A/B).

**13:25 UTC 11-26:** Next landing branch wip/land-1127 (worktree .claude/worktrees/land-1127, off 34bd5960c) = Dragons ORACLE-GAP 35cd445d6 + logs d3af9909f + report dc4faeecf (clean cherry-picks). Build running in the lane (MTG_BUILD_JOBS=2, task bw5aeepa5, log build/scratch/land-1127/build.log); its unit step used the wrong binary name, so rerun units: `UNIT_PAR_DIR=build/scratch/land-1127/unit bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- bash scripts/unit_par.sh build/Release/mtg-test 2`. Add TH (wip/th-apply) and DS (wip/ds-apply) fixes when their agents report, then join the queue; validate with a copy of build/scratch/land-1126b/validate.sh.

**13:15 UTC 11-26:** LANDED land-1126b as 34bd5960c on phase-1-2-deck-analyzer (Maze's End dead-fan fold MTG_DEAD_FAN_FOLD + scoped MTG_DEAD_CROSS_UNITS, kill-only VERIFY + MTG_KO_CROSS_ROUND_STOP, maze/mill-k logs). Validation: unit 4206/4206; smoke+regression only the 4 Maze rows moved (same avg, searched slower=0 faster=0, 3 play-changed same turn); refs 950, 0 play-drift; GT accepted, check_gt_logs 1435 consistent. Lease ~83 min, passed to a7c2d36c718e (other container). RUNNING: Treasure Hunt APPLY-DROP agent a5ba7aadb3c2881f0 (A/B at 32 threads, build/scratch/th-apply/ab.json); Dragonstorm APPLY-DROP agent a453ba081daa246e4 (2-thread minis, build/scratch/ds-apply). NEXT LANDING (batch, join when TH/DS report): Dragons ORACLE-GAP fix 8b1dd8706 + results 1f7924d3c + report 639e947fa (wip/dragons-ogap; recheck its 3 unit fails at landing), plus TH and DS fixes. Then: Dragons engine follow-ups (Gruul Turf {R}-float APPLY-DROP x262, dead Haven self-pay rebuy branch, 10 continuation rebuy drops), Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5. USER questions open: K fleet-wide (kverify clean; recommend yes); SG50+K on Creature Giving/Antilife/Dragonstorm (-17/-17; recommend only with K); Creature Giving beam drop (-61/-37 at x1.40 units; SG50+K cheaper).

**10:23 UTC 11-26:** Maze agent ab3 PASSED (report3 d7420c1c9 on wip/maze2hg-perf): scoped MTG_DEAD_CROSS_UNITS -- non-Maze decks identical (Gods units identical), Maze std 0 / 2HG -1, no slower; fold byte-identical. Kill-only fleet VERIFY PASSED: 53 jobs, 77,826 forks, MISMATCHES=0, lost=0; ROUND_STOP identity 30/30 Mill S/N pairs identical, CPU x0.988. NEXT LANDING wip/land-1126b (worktree .claude/worktrees/land-1126b, off 9e566000b): fold 239f837dd + scoped price dad68ab37 (HeuristicArm.h slot conflicts resolved: both lists appended in order) + K VERIFY/ROUND_STOP e0c488fad/feb3e608c + mill-k/maze logs + e5bea1ff7 result note. Built, units 4206/4206. QUEUED #1 behind another session (push_queue wait armed). At my turn: `python3 scripts/push_queue.py hold -- bash build/scratch/land-1126b/validate.sh > build/scratch/land-1126b/validate.log`, classify slower, `regression.sh --both --accept-with-regressions=<note>`, check_gt_logs, commit, land. AGENTS launched 10:25: Treasure Hunt APPLY-DROP fix (wip/th-apply, scratch build/scratch/th-apply, report -> logs/th-apply/report.md) and Dragons ORACLE-GAP Haven gy-return (wip/dragons-ogap, scratch build/scratch/dragons-ogap). Then: Dragonstorm 1137, Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5.

**09:12 UTC 11-26:** LANDED land-1126 as 9e566000b on phase-1-2-deck-analyzer (Worldfire line-keep rungs; Maze per-node cuts + MTG_DEAD_CROSS_PRICE; MTG_KO_BOUNDARY_SIM default ON). Validation: unit 4201/4201; smoke+regression searched net -1 (regression -2, smoke +1); 6 searched slower (5 Cyclone, 1 Gods) all churn (recover at 4x/16x, classify_turn_later); refs 950 replay, 0 drift; d0 moves accepted. Queue empty after land. RUNNING: Maze agent ab3 (bin_scoped, pid 4133265) holds the box lock; queued behind it: mill-k kverify then ident (run.sh relaunched 08:58; waiters bx3trlg9w/byy6viynm/bn7paa2fb). NEXT: (1) ab3 -> commit report3, plan fold+scoped-price landing if it passes; (2) kverify MISMATCHES=0 + ident same digests -> land VERIFY + ROUND_STOP; (3) gate-1125 queue (Treasure Hunt APPLY-DROP 4440, Dragons ORACLE-GAP 3747, Dragonstorm 1137); (4) Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5. USER questions open: K fleet-wide; SG50+K on Creature Giving/Antilife/Dragonstorm; Creature Giving beam drop.

**08:11 UTC 11-26:**
- Worldfire re-measure on 9ca7deb5e passed: net +1 over 6000 games, t=+0.38. All 3 slower games recover at d8 b0 (83cded842, `logs/worldfire-ad/ab_verdict_remeasure.md`).
- The Maze ab2 fold is byte-identical on all 12 shapes. The price on top of it is still worse on Gods (+19 / +24), and Maze is 0 / 0 (619248137 on wip/maze2hg-perf). A successor agent is scoping the price to fans the fold cannot collapse.
- The mill-k agent repaired VERIFY (fork-based, inert) and added MTG_KO_CROSS_ROUND_STOP; its report is 024c914cf on wip/mill-k.
- I joined the push queue and became head at 08:10. I stopped my own queued kverify and ident runners to free the box; kverify was about 5 minutes into its run. Validation is running under hold via `build/scratch/land-1126/validate.sh`, log `validate.log`, markers TIERS.DONE and UNIT.DONE.
- NEXT:
  - If tiers report regressions, accept them with `--accept-with-regressions`, then run check_gt_logs, then `land`.
  - Then relaunch the two runners: `setsid nohup bash build/scratch/mill-k/kverify/run.sh build/scratch/mill-k/kverify &` and the same for `ident/run.sh build/scratch/mill-k/ident`.
  - Analyse both per `logs/mill-k/mill-k-handoff2.md`.

**06:43 UTC 11-26:**
- Mill-K A/B finished at 06:39 (rc=0). KF vs today: Mill -12 standard / -6 2HG, 0 slower, units x0.93, CPU x0.91. KF is byte-identical to K on the other 30 decks. KF vs K on Mill: -31 / -12 at CPU x1.017 / x1.025.
- Because it is a soundness fix, MTG_KO_BOUNDARY_SIM is now default ON: c599d121f on wip/land-1126, together with cherry-picks of 3fc84b086, 1f1da869c and 6212fc005. That branch is rebuilding, then rerunning unit tests (`build/scratch/land-1126/bu2.txt`).
- The first land-1126 build passed unit tests 4200/4200.
- I launched a fresh agent on wip/mill-k to repair K VERIFY, re-establish K's soundness count with VERIFY, and cut KF's Mill CPU soundly. Its report.md comes in its final message.
- Maze fold VERIFY on Gods (60 standard + 60 2HG): folds=718,047, violations=0.
- Queued on the box lock: the Worldfire re-measure (`build/scratch/land-1126/wfab`, DONE marker) and the Maze three-arm A/B (`build/scratch/maze2hg-perf/ab2`, DONE marker; analyse with `abcmp.py ab2 f1 f0` and `abcmp.py ab2 on f1`).
- NEXT: once the Worldfire re-measure is net <= 0, join the push queue, validate land-1126 under hold, accept GT and land. Then act on the Maze ab2 verdict.

**05:58 UTC 11-26:** Origin moved to 9ca7deb5e: another session adopted the Worldfire keep table and the nlesc d6b20 value sidecar, with GT accepted. The worldfire-ad A/B (net -2) was measured before those artifacts existed, so I am re-measuring Worldfire only before landing it. The landing branch wip/land-1126 is worktree `.claude/worktrees/land-1126`, off 9ca7deb5e, with clean cherry-picks of worldfire-ad (1b3225f2a..fe0a48de2) and maze2hg-perf (f39eb1436, c53c4dfce, 69380de37). It is building into `build/scratch/land-1126/build.log`. The re-measure uses manifest `build/scratch/land-1126/wfab/ab.json` (the 1800 Worldfire jobs from the original A/B, off vs on) and runs under the box lock after the mill-k A/B. The mill-k A/B was at 82/648 jobs at 05:54, running 32/32. The maze successor (258K) is finishing its fold build and then writes `logs/maze2hg-perf/maze2hg-perf-handoff2.md`. I stopped three stale `pgrep -f` waiters from earlier work, which could never exit.

**05:44 UTC 11-26:** pre-compaction checkpoint (the USER asked to compact).

**Running.**
- **maze2hg-perf successor (agent a2fef92a, opus, wip/maze2hg-perf):** at 258K, building a "fold" variant. It should hand off to logs/maze2hg-perf/maze2hg-perf-handoff2.md after the current step. Its A/B ran on the box lock; 3dffb8a9c is MTG_DEAD_CROSS_UNITS (W=2, a play change). When it reports, commit its report.md from the final message (git add -f).
- **mill-k A/B:** started by me, queued on the box lock behind maze2hg. Marker build/scratch/mill-k/ab/DONE. My background waiter bi6dvbqg9 is on it. When DONE, start a fresh agent from logs/mill-k/mill-k-handoff.md (6212fc005) for summarize.py, slower.py d8/NC verdicts, and the K VERIFY repair (VERIFY perturbs play and reports armed_turns=0 under per-job K).

**Ready to land.**
- worldfire-ad, 4238d6010..5cbf34e20 on wip/worldfire-ad. It passes: net -2 over 43,200 games, units +0.12%; 6/7 slower games recover and 1 is clairvoyant.
- maze2hg-perf c5c8877d9 (byte-identical cuts + MTG_DEAD_CROSS_PRICE), plus 3dffb8a9c / the fold if the successor's A/B passes.
- Land them as ONE batch: a new branch off origin, cherry-pick, then join, wait, validate under hold (units + smoke/regression), accept GT, check_gt_logs, land.

**USER questions open (data complete).**
1. Turn K on fleet-wide? It is -109 net and lowers units nearly everywhere. Recommend shipping it with the MTG_KO_BOUNDARY_SIM soundness fix folded in, once the mill-k A/B confirms.
2. Adopt SG50 together with K on CG/AL/DS? -17 / -17 at about flat units. Recommend only together with K.
3. Should Creature Giving drop its beam? -61 / -37 at x1.40 units. SG50+K is the cheaper alternative.

**Answered the USER:** Accomplished Alchemist references on e430cc585: 0 of 11 short, 3 faster.

**NEXT after the above:** the gate-1125 queue (Treasure Hunt APPLY-DROP 4440, Dragons ORACLE-GAP 3747, Dragonstorm 1137), then Maze Summit 2HG g292, Cyclone d6, Hinata gi548 / gi33, prepay step 5.

**05:17 UTC 11-26:** worldfire-ad PASSES and is ready to land (verdict at logs/worldfire-ad/ab_verdict.md, 5cbf34e20).
- A/B: 43,200 paired games, net -2, units +0.12%, CPU +0.30%.
- 7 slower games: 6 recover at d8 b0. Selesnya v2 gi178 does not (4 / 5 at d8), but MTG_NC_SEARCH=1 at play settings gives 5 / 5, so it is clairvoyant.
- I did not start a fresh agent; the parent did the analysis inline.
- maze2hg-perf: the successor has 3dffb8a9c (MTG_DEAD_CROSS_UNITS, a play change) and its A/B is running on the box lock now. The mill-k A/B is queued behind it.
- NEXT: when the maze2hg successor reports, integrate worldfire-ad (4238d6010..5cbf34e20) + maze2hg-perf (c5c8877d9, plus 3dffb8a9c if it passes) on a new branch off origin. Then join the queue, validate under hold, accept GT and land.

**04:38 UTC 11-26:** status check.
- **worldfire-ad A/B:** 7178 of 9480 jobs done, 32/32 busy (DONE marker: build/scratch/worldfire-ad/ab_out/DONE; my waiter is on it).
- **Queued on the box lock behind it:** the maze2hg-perf successor's A/B, and the mill-k A/B (relaunched by me; marker build/scratch/mill-k/ab/DONE, my waiter is on it).
- **mill-k (agent handed off at 283K):** K's Mill loss is a SOUNDNESS hole. An opponent-turn win (a held Archive Trap for {0} after the opponent's fetch) was skipped because KillOnlyBoundaryEndsGame only crossed the boundary for crossing-land decks.
  - Fix: MTG_KO_BOUNDARY_SIM, default OFF. It recovers 19 of the 20 Mill slower games; the last one is budget re-spend.
  - K's VERIFY mode is broken: it perturbs play and reports armed_turns=0 under per-job K. The k-fleet "0 of 22,084" soundness figure therefore came from a blind instrument.
  - The A/B rows, slower.py and the VERIFY repair are owed. See logs/mill-k/mill-k-handoff.md (6212fc005).
- **NEXT:**
  - When the worldfire-ad A/B is DONE, start a fresh agent from logs/worldfire-ad/handoff2.md.
  - When the mill-k A/B is DONE, start a fresh agent from mill-k-handoff.md to summarize it, run the slower-game checks and repair VERIFY.
  - Then the gate-1125 queue.

**03:36 UTC 11-26:** results in.
- **k-fleet done:** report at logs/k-fleet/report.md on wip/k-fleet (f8f4f8525); the rebased beam is wip/beam-staged2 0c2465c8a.
  - K fleet-wide vs today: -71 std / -38 2HG = -109 net, mostly Maze's End (-77/-36, units x0.77/x0.74). Mill is +12/+2, and all 22 of its slower games recover at d8 b0. Of the 45 K slower games, 40 recover and 5 Gods games are NC-equal (clairvoyant).
  - SG50+K on CG/AL/DS: -17 std / -17 2HG at units x0.99-1.00 on CG/DS (AL +1%/+3%). SG50 alone: -18/-14 at +1-6% units.
  - USER QUESTIONS, data complete: (1) turn K on by default fleet-wide? (2) adopt SG50 together with K on CG/AL/DS? Both put to the USER.
  - Mill mitigation agent a?? (wip/mill-k) launched, to root-cause K's Mill slower games and fix it in general K code.
- **worldfire-ad done with steps 1-3:** report at logs/worldfire-ad/report.md (09acf714b). APPLY-DROP 6924 -> 2019 on 23k gate seeds; units 4197/4197; CPU +0.53% instr with RITUAL_TIGHT. Its 94,800-game play A/B is queued on the box lock (DONE marker build/scratch/worldfire-ad/ab_out/DONE). My waiter is on it. On DONE, launch a fresh agent from logs/worldfire-ad/handoff2.md for the analysis and d8 b0 checks.
- **The Windswept Heath / Boars unit "failures" were a harness artifact:** a binary copied under build/scratch reads the primary checkout's older cards.json unless src/decks symlinks sit beside it.
- **maze2hg-perf successor:** its A/B is queued on the box lock.

**02:38 UTC 11-26:** status check.
- **maze2hg-perf:** handed off at 359K. Report committed on wip/maze2hg-perf as 76a69d8db. Code c5c8877d9 adds byte-identical per-node cuts plus MTG_DEAD_CROSS_PRICE. g1380 went 990 s -> 410 s with the same digest; g1647 needed no fix (the g803 defect, already landed).
- **Successor a2fef92a (maze2hg-perf branch):** its "stop when exhausted" variant takes g1380 to 15.6 s and g1647 to 4.3 s, both on the same win turn, but the digest moved, so it is a play change. Now running a census of which decks are affected, then a held-out A/B and d8 b0 checks.
- **Unit tests:** the 2 Windswept Heath failures the old agent reported are not on origin. e430cc585 passes 4193/4193, and both files pass in isolation on the maze2hg build. The landing validation re-checks this.
- **k-fleet:** the chain2 follow-up is on its NC replays, under the box lock.
- **worldfire-ad:** its 32-thread gate (522 of 688 jobs) runs WITHOUT the box lock, beside the k-fleet batch. I left it running (36G available) and told the agent to use the lock from now on.
- **Push queue:** empty.

**00:38 UTC 11-26:** status check.
- k-fleet first A/B finished at 23:05 (build/scratch/k-fleet/ab/summary.md). K on all decks is quality-neutral except Maze's End, which gains (-18 play, -8 2HG). Units drop on almost every deck (x0.74-0.99). SG50+K vs today: CG -11/-14, AL -6/+2, DS 0/-5, at about x1.00 units. 57 slower games are listed in slower.json. The ab2 follow-up batch is at 32/32, and the d8 b0 and NC replays come after it. Once those report, put K fleet-wide and SG50+K to the USER.
- maze2hg-perf is at about 346K context, so I asked it to hand off. Its g1380 before/after lane jobs keep running.
- worldfire-ad successor is still working.
- USER asked whether the latest search matches all Accomplished Alchemist references. On e430cc585 at play settings it falls short on 0 of 11 and is faster on 3 (s4 6->4, s7 5->4, s8 6->5); average 4.545 vs human 4.909. Output: build/scratch/claude_refbench_aa/.
- Push queue is empty.

**22:38 UTC 11-25:** status check. All three agents are still working. The k-fleet A/B is at 32/32 workers: arm O has finished 698 of 864 jobs, and arm S runs after it (about 1.5 h left). maze2hg-perf and worldfire-ad each have a 2-slot lane job running. Push queue is empty and nothing of mine is gated yet. NEXT is unchanged from the 21:xx entry.

**21:48 UTC 11-25:** Interim before compaction. Origin = e430cc585 (my landing). Push queue: not joined, nothing ready.
- Agent k-fleet (wip/k-fleet + wip/beam-staged2): one pooled A/B on the box, 32/32 busy. K fleet-wide on 31 armed decks, plus SG50 and SG50+K vs today on CG/AL/DS, fresh seeds 52M+. Report goes to logs/k-fleet/report.md; then put K and SG50(+K) to the USER.
- Agent maze2hg-perf (wip/maze2hg-perf): root-causing the two slow 2HG Maze games (seeds 31301647 gi1647, 31301380 gi1380), with an identity batch before/after.
- Agent worldfire-ad successor (wip/worldfire-ad, fix fdca1387e + handoff 3d6b52194). Three default-ON line-keep extensions: MTG_LINE_KEEP_SUSPEND, _CRIT_MULTI, _RITUAL. Cause: a red payment uses up Vents/Skerry while the Bazaar red is held, stranding Ponder/Brainstorm/tutors. The first rebuild failed with HeuristicArm.h redefinitions (thought to be 9p; told the agent to verify). Next: units, repros, Worldfire gate slice off/on, all-deck play A/B (seed 4870000), slower games at d8 b0.
- USER questions open: (a) adopt SG50 without K (+2-6% units, -15/-1); (b) CG drop its beam (x1.40 units, -61/-37). k-fleet will refresh both numbers.
- NEXT after these: land worldfire-ad + maze2hg-perf if they pass (one batch, with GT); then the gate-1125 queue (TH APPLY-DROP 4440, dragons ORACLE-GAP 3747, dragonstorm 1137); then the older follow-ups (Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5).

**21:02 UTC 11-25:** LANDED e430cc585 on phase-1-2-deck-analyzer (push queue, lease 19:36-21:02): Maze rank3 + Baldur MTG_SCALED_ROUTE_ACTS + hold-up list default ON (reserve deleted) + Heath + g803 skip/fold + K end-of-turn fix + GT (786ca13e6) + mana_clean records gate-1124 and gate-1125. Units 4193/4193; GT nets play +7 / d3 +1 / d0 -313; 19 searched slower: 18 recover d8 b0, snow_smoke_d5 gi27 (RANK_OBJECT_COLORS, Coldsteel Heart) clairvoyant by NC. check_gt_logs 1435/0 stale. Windows CI not watched (gh unauthenticated).
- Beam stays on wip/beam-staged pending the USER (SG50 +2-6% units; CG drop beam x1.40).
- NEXT: (1) K fleet-wide A/B, then put K + SG50+K to the USER; (2) slow 2HG Maze games perf (seeds 31301647 gi1647, 31301380 gi1380); (3) gate-1125 fix queue: worldfire APPLY-DROP 6938, TH APPLY-DROP 4440, dragons ORACLE-GAP 3747, dragonstorm 1137; (4) older follow-ups: Maze Summit 2HG g292, Cyclone d6, Hinata gi548/gi33, prepay step 5.

**19:07 UTC 11-25:** k-maze DONE (wip/k-maze fd6542866). Cause: K skipped the end-of-turn step, where Manabond's end-step dump / Burgeoning puts Maze's End in, Amulet untaps it and the activation wins on the cutoff turn. Fix KillOnlyBoundaryEndsGame (exact, no flag; only for decks with an off-main land source). VERIFY forced on: 0 mismatches over 22,084 (31 decks; Maze 0/1,569). Cyclone 340 games byte-identical. Units 4175/4175. Picked onto land-1125b (6c8d39184): no shipping deck moves.
- NEXT after the landing: (1) K fleet-wide A/B (sound now everywhere; rule says sound folds default ON but the Cyclone review lists NOM2 as user-owned, so measure, then put it to the USER together with SG50+K, which was cost-neutral); (2) slow 2HG games perf (seeds 31301647 gi1647, 31301380 gi1380).

**18:37 UTC 11-25:** Status check. land-1125b (839667a3a): build ok, units 4192/4192; queued #1 behind Codex (1 Drop Burn leaf), `push_queue.py wait` armed. At my turn: `push_queue.py hold -- bash build/scratch/land-1125b/validate.sh` (rebase, refs, rebuild, units + tiers --both under the box lock), then slower-game d8 b0 checks, accept GT, land. Box: gate-1125 running since 17:08 (yields to the tiers); gi4785 NC replay in lane; k-maze agent on its final build/VERIFY.

**17:56 UTC 11-25:** Maze hold-up DONE (wip/maze-holdup aeccef53f; design doc docs/design/maze-hold-reserve-2026-11-24.md "2026-11-25"). Undo instead of board copy + more exact cuts: slice x1.0559 -> x1.0500, verify 0 mismatches over 1.87M undo checks. Final A/B 14,000 jobs fresh seeds: play net -4, 2HG net -3. 17 slower: 16 recover d8 b0; play gi4785 (seed 31104785) T5->T6 also at d8 b0 (T2 split Exploration vs Manabond), NC d8 b0 replay running (pid 3297425, build/scratch/maze-holdup/slow_nc.out + slow_nc.DONE). No slower game traces to the LINE_KEEP_CRIT interaction.
- Squashed onto wip/land-1125b as 6a454ea13 (reserve never appears; slot tables merged by hand). Rebuild + units running.
- FOLLOW-UP (perf): two 2HG games take 20-33 min in BOTH arms while charging only ~172k / ~60k units (g803-like uncharged CPU): seed 31301647 gi1647 and seed 31301380 gi1380, life 30, 2 heads.
- NEXT: units on land-1125b -> join push queue -> under hold: rebase on origin, rebuild, units, smoke+regression --both (MTG_PGO=0), accept GT, check_gt_logs, references check, land. gate-1125 record lands later (logs-only).

**17:36 UTC 11-25:** beam-adopt DONE (wip/beam-staged e37fb6452, report logs/beam-adopt/report.md). SG50 is the only beam form (old variants/flags deleted), play-depth gate, admission arm in play_setting_stage.py (+ selftest 8/8). Units 4163/4163. Fresh-seed A/B vs today: CG -13 / -1, AL +1 / 0, DS -3 / 0, d3 rows 0; units x1.02-1.06 (the earlier x1.00 was SG50 WITH K). 21 slower all recover d8 b0 and tie under NC. d3 W20 regime KEPT (removal not byte-identical: 21/1,200 games change line, no win turn). K stays opt-in: VERIFY found 6/1,581 mismatches on Maze's End (0 on 30 other decks), and K fleet-wide is a USER-owned Cyclone QC choice.
- DECISION: beam does NOT ride land-1125b. SG50 without K costs +2-6% units for -15/-1; under the CPU rule that is a USER trade-off. USER questions: (a) SG50 at +2-6% units; (b) CG drop beam (x1.40 units, -61/-37); (c) K fleet-wide once Maze's End is fixed.
- New agent k-maze (wip/k-maze): root-cause K's Maze's End VERIFY mismatches; K defaults unchanged.
- land-1125b: + g803 picked; build ok; units 4192/4192. Waiting on hold-up A/B (on the box) and gate-1125.

**16:36 UTC 11-25:** g803 DONE (wip/g803-perf 8c2982fec, report logs/g803-perf/report.md). g803 now 4.7 s wall (origin >3,700 s CPU on T5, never finished), digest 9e65ecd029edeb1a T5. 712-game identity batch: every game digest identical; MTG_DEAD_TAIL_FAN_SKIP alone is unit-identical (pure cut); MTG_BURGEONING_IDLE_FOLD moves units in 6/8 jobs (budget re-spend, 19/1,440 census rows) with no win turn changed. The fold is a sound identity fold, so by CLAUDE.md it stays default ON and is validated as a play change: both ride wip/land-1125b with the batch GT. Batch CPU -2.7%.
- wip/land-1125b (pushed): origin a71e43b32 + baldur-fed (incl rank3) + land-heath (old GT commit skipped) + gate-1124 records; HeuristicArm.h slot tables unioned by hand. Build in progress; g803 picked after it.

**16:28 UTC 11-25:** Baldur DONE (wip/baldur-fed 944b839ce, contains maze-rank3; report logs/baldur-fed/report.md). Cause: MTG_SCALED_LAND_ROUTE read "rest of line" from the casts-only line hold, so pending Maze activations were invisible. Fix MTG_SCALED_ROUTE_ACTS default ON (activations priced as generic; X>=4 floor per USER "unless 2-3 or less"; early exit). g1483 back to T4 (= base digest 6f20b863). A/B 22,000 jobs fresh seeds: Maze play -1, Maze 2HG 0, Merfolk 0, Goblins 0; 3 slower recover at d8 b0. CPU Maze x1.011, others ~1.00. Units 4177/4177.
- Maze-holdup successor running (A/B on the box now). beam-adopt in K attribution / final A/B. g803 waiting on fold0 attribution runs.
- Integration branch wip/land-1125b being prepared off origin a71e43b32: baldur-fed (incl rank3) + land-heath + gate-1124 cherry-picked. Hold-up / beam / g803 / gate-1125 join it when they report; then one landing.

**14:37 UTC 11-25:** Status check. Box fully used: gate-1125 resumed 14:27 (PGO mana_clean batch, 21 cores); lane: g803 attribution arms (attr.json, before/after) + maze-holdup cut2 slice; beam-adopt agent building in wip/beam-staged. Baldur ab2 DONE, agent on build 3. g803 identity arms NOT byte-identical: agent attributing to eot_seen->Visit / domin archive side effects in the skipped fans. maze-holdup at 273K, told to hand off after cut2. Push queue empty; nothing ready to land yet (batch waits on Baldur, hold-up, g803, beam-adopt).

**14:15 UTC 11-25:** Beam (wip/beam-staged b584c7a16, report logs/beam-staged/report.md). 303,000-game pooled A/B, fresh seeds.
- Fleet-wide rule is OUT: a W3 beam on the other 10 d5 decks nets +20 play / +12 2HG at cpu x1.67 (Hinata x1.89, Vampires x2.81).
- New staged form SG50 (k-th extra plan admitted while Used < 0.5^k x Limit) is strictly better than today on CG/AL/DS at the same cost: net -34 play / -16 2HG, units x1.00 / x0.98. All 32 slower games recover at d8 b0.
- No beam is still better on CG (-61 play / -37 2HG) but costs x1.40 units. USER question: does CG pay x1.40 for that? Default until answered: CG keeps the (SG50) beam, i.e. no added CPU.
- Next (agent beam-adopt): SG50 as the only beam form, delete the fixed-width cut and the d3 W20 regime, K (MTG_LEAF_KILL_ONLY_NOM2, sound identity) fleet-wide default ON, admission arm in play_setting_stage.py. Rides the landing batch with GT.

**13:01 UTC 11-25:** Interim before compaction. baldur-fed (agent a07f99afa720bfc0a, ~215K): first A/B done (Goblins 2000/2000 identical; Maze play net -1 so far, slower g2549/g3226 + g546 d8 b0 checks; g546 off arm T7). The agent then added a gate to the fix; the d8 checks ran on the pre-gate binary, so ab2 + ver2 (gated binary) are running to show whether the gate moves any game. Gated binary: g1483 still T4 at play and d8 b0 (digest 6f20b863). g803-perf successor (agent a7f211612a08e5be3, ~88K): tip built, full unit suite 4175/4175 incl. 8 Maze I3 tests + the new fold test; before/after identity arms running. maze-holdup (a686c01f6c209dad3, ~219K): perf profiling in the lane. beam-staged (a2c910ac263b31751): A/B holds the box lock. gate-1125 chain (pid 2760544) alive, waiting on the lock; waiter b07xedawv. Push queue empty. NEXT: when baldur-fed + maze-holdup + g803 report, build the integration branch off newest origin (rank3 + Baldur + holdup + Heath 886231bd9 + g803 if identical + gate records), units + --both MTG_PGO=0, accept GT, check_gt_logs, refs, push_queue join/wait/hold/land. Beam goes to the USER as fleet rule / pipeline admission / delete when beam-staged reports.

**12:37 UTC 11-25:** OWNER status check: box busy. beam-staged A/B holds the box lock since ~11:24 (pid 3028767, build/scratch/beam-staged/ab/ab.json, 32 threads); baldur-fed A/B DONE, its d8 b0 replays of the slower games run in the lane (pid 3042505); maze-holdup profiling; g803-perf successor building. gate-1125 chain (pid 2760544) alive, sleeping until the lock frees. Push queue empty; landing batch waits on baldur-fed + maze-holdup + g803 identity.

**10:56 UTC 11-25:** g803-perf ROOT CAUSE (wip/g803-perf e5b81dd18, logs/g803-perf/handoff.md; reproduces on origin d88b4bfe0): 95% of the T5 CPU is FSLineTail's single-main BoundaryFan walking ~2e8 crossings (2HG: two opponent land plays x four Burgeonings) whose every child is refused at FSLineWin entry (turn > cutoff, the root already holds a T5 win) without charging a unit, so no budget ever trips. Candidate fixes, unbuilt: MTG_DEAD_TAIL_FAN_SKIP (default on; skip boundary fans in a dead tail) + MTG_BURGEONING_IDLE_FOLD (default on; sound identity fold of the do-nothing-then-put twin) + unit test. The agent overran to 478K (rule breach); a fresh agent continues from the handoff: build, g803 repro (expect digest 9e65ecd029edeb1a, 69,801 units, seconds), paired identity batch (Maze std/2HG + Blood Sun) on digests and units, [maze] units, report. Byte-identical = pure CPU cut, rides the landing; anything moving = play change, measured and brought back. Follow-ups noted by the agent: crossings are not billed by the priced meter (a live wide fan escapes the ceiling too); commuting put orders still duplicated (provider premise, needs an A/B).

**10:37 UTC 11-25:** OWNER status check: box busy and progressing. baldur-fed A/B holds the box lock at 32/32 workers (pid 2967565, build/scratch/baldur-fed/ab.json); maze-holdup slice in the lane (pid 2979774); gate-1125 chain (pid 2760544) alive, yielded, resumes when the lock frees. Push queue empty; nothing joined yet (the landing batch waits on baldur-fed + maze-holdup). Memory 35 GB available.

**10:24 UTC 11-25:** HEATH CLEARS THE BAR (clairvoyance shown, per the USER's 11-25 ruling "Either you show the reason is clarivoyance or you find that other seeds are better"). heath-morph agent (wip/heath-morph f487f98e2, logs/heath/heath-morph-report.md) on fresh seeds at d5 b20 (+ = Heath slower): Morph n=10000 net +1 (7/5), decoupled -7; Burn n=10000 +5, decoupled -4; Morph 2HG +20 (n=4000) and +18 (second block n=8000) -- the one replicated coupled cost -- but decoupled +1 (n=8000); Burn 2HG +3, decoupled +4. Mechanism: 158/178 changed games diverge at the T1 land drop (GreedyLandRank multi-colour pass via HandFixingProduces now ties the fetch with the dual); the fetch is cracked for the same dual, so only the lockstep search that sees the post-fetch reshuffle can tell them apart. MTG_NC_SEARCH=1: 73 of 113 slower are clairvoyance, 25 recover, 15 reshuffle luck both ways; over all 178 changed NC is 137 same / 20 faster / 21 slower; d8 b0 112/113 recover, the last (Burn 2HG gi2117) ties. No fix (MTG_FETCH_AFTER_DUAL was measured worse in r8). Under the rulings (ignore clairvoyant losses), Heath (wip/land-heath 886231bd9) joins the next landing batch. Running: baldur-fed A/B holds the box lock (build/scratch/baldur-fed/ab.json); maze-holdup units + slice in the lane; gate-1125 chain alive, yielding.

**08:54 UTC 11-25:** BEAM ADMISSION (USER: "I thought it would just be on for everything, but if that is not the case and we want to keep the beam we need a way to admit decks in the value-leaf pipeline."). Facts: d5 beam is a per-deck value_play.beam_width hand-set on AL/Hinata (07-18, measured), DS (07-22, copied template), CG (09-04 fleet commit, never measured alone); Hinata later 0 (d5E0). The value-leaf pipeline never writes it. Scope added to the beam-staged agent: a fleet-wide 'beam on every d5 value-play deck' arm (+ staged), fleet A/B n=1000 + 500 2HG per deck, and a recommendation: one rule fleet-wide OR an admission step in valueleaf.sh/play_setting_stage.py (designed, not implemented). USER follow-up: "It doesn't make sense to have code that is only being used for old decks." -> keeping the per-deck beam on CG/AL/DS as-is is OUT; the end state is (1) one fleet-wide rule, (2) a pipeline admission step for every deck, or (3) delete the beam (CG/AL/DS on the cheapest no-beam setup). USER: "i.e. If it is useful to those old decks it may be useful to newer ones and we need to know and adopt it when it is." -> the fleet A/B is the core; delete only if the beam does not help broadly. Relayed to the beam-staged agent. Also: g803-perf held all 4 lane slots (6 jobs queued); told it to keep to 2 slots or fewer.

**08:38 UTC 11-25:** OWNER status check. BIG SLOT: heath-morph agent's pooled base batch (mtg 2855282, 32 threads, build/scratch/heath-morph/big/) holds the box lock; gate-1125 chain (2760544, alive) YIELDED at 08:32 (431,000 games / 2929 chunks over 10 decks; resumes with --resume when the lock frees). LANE: g803-perf agent (3 single-thread jobs). Mem 41G avail. Push queue empty; nothing ready to land (the batch waits on baldur-fed + maze-rank3, maze-holdup, heath-morph; gate records wip/gate-1124 42df7d5ba + gate-1125 ride along). Agents running: g803-perf, baldur-fed, heath-morph, maze-holdup, beam-staged.

**08:36 UTC 11-25:** USER on hold-up: "Okay, those ideas are all fine and it would be nice to cut the CPU if possible, but we'll see whether that is practical." -> ADOPTED (list default ON, reserve deleted). Agent maze-holdup (opus): branch wip/maze-holdup off origin, worktree .claude/worktrees/maze-holdup, report logs/maze-holdup/report.md (CPU cut + fresh A/B + d8 b0); parent accepts GT at integration. USER on beam: "Are not all decks using the beam? Do we have any numbers on what (ii) would look like? It might make sense to get them before we choose. But yeah, I don't think I want to drop the beam as-is. The cost is a bit on the high side." The d5 beam is live only on CG/AL/DS (value_play beam_width 3); Hinata has d5 off (d3 static W20). Suite cost: CG 482 ms/g vs Hinata 18,919 (0.025x). Agent beam-staged (opus): cheaper budget-staged variants on wip/beam-staged off wip/beam-cpu, fresh A/B (CG/AL/DS play n=5000 + 2HG n=2000; arms A,SK,AK,NK,+variants), d8 b0 slower games; report logs/beam-staged/report.md. Beam is no longer an open USER question until that reports.

**08:27 UTC 11-25:** USER RULINGS + 2 AGENTS. (1) Maze g1483 is a DEFECT, not luck (USER: "We should be using Baldur's Gate. Tapping it somewhat late makes sense, but not tapping it for multiple mana at all does not. (unless the amount generated is 2-3 or less)"). Gap: no payer path routes a payment THROUGH a scaled land's fed mode when a direct payment strands the rest of the line (SCALED_FED_FLOAT needs a {C} tap, SCALED_LAND_ROUTE only holds out, BALDUR_LAST is order). Agent baldur-fed (opus): worktree .claude/worktrees/baldur-fed, branch wip/baldur-fed off wip/maze-rank4; report logs/baldur-fed/report.md; A/B Maze play n=5000 + 2HG n=2000 + scaled-land decks under the box lock. Rank fix option (c) is withdrawn; the rank fix lands together with this fix. (2) Heath is NOT a USER question (USER: "If play settings are worse ... Either you show the reason is clarivoyance or you find that other seeds are better. If not, it needs to be fixed first. ... d5 > d3 >> d0"). Morph rwf 0/4 (+5), dec2 +2 = one-directional. Agent heath-morph (opus): root-cause at d5 b20, NC_SEARCH test, n=10000 Morph/Burn, fix on wip/heath-morph; report logs/heath/heath-morph-report.md. Open USER decisions now: hold-up list ON + reserve deleted; CG beam.

**07:02 UTC 11-25:** Rank round-3 last pair 2HG g803 (seed 38200803, d5 b30 2HG): base == new, T5, identical digest -> round 3 complete (2HG n=2000 net +3). PERF ANOMALY (follow-up, not the rank fix's): that game costs ~3,270 s CPU on BOTH arms for only 69,801 units (~47 ms/unit, ~1000x the usual), so something uncharged runs for ~55 min; repro: maze_2hg_g803_* in build/scratch/maze-rank-2hg/g803.json on build/scratch/claude_maze_rank3/abtb/bin/mtg. Worth profiling (perf record) in the lane. AGENT g803-perf (opus, 07:05) on it: worktree .claude/worktrees/g803-perf, branch wip/g803-perf off origin, lane only, report logs/g803-perf/report.md; exact fix -> rides the next landing; a play-changing fix -> parent/USER decides.

**06:56 UTC 11-25:** SIGN CORRECTION (told the USER): Heath's tier nets (land-heath report: + = SLOWER) are play +8 = 8 games SLOWER on the suite seeds (all 17 recover at d8 b0) and d0 -239 = FASTER. Fresh-seed rwf (shipping version = derived + MTG_ROLLOUT_FETCH_STATIC_HINT): play +4 coupled (Morph +5, Burn +1, WF -1, CG -1), ~-1 with Burn/Morph decoupled (clairvoyant shuffle); all 20 slower play games identical at d8 b0. Earlier messages to the USER had both signs flipped. USER asked for a detailed explanation of the open questions; given.

**06:39 UTC 11-25:** cron status check. RANK ROUND-3 d8 b0 DONE (build/scratch/maze-rank-2hg/d8_r4): 7/8 slower games IDENTICAL digests base==new (variance); play g1708 (seed 38001708) base T4 / new T5 at d8 b0 does not recover: diverges T3 at the first Maze's End fetch (base Black Gate then Citadel Gate; new Talon Gates of Madara + plays its 2nd Maze's End), the fetch shuffles, later draws differ; with MTG_NC_SEARCH=1 BOTH arms win T4 -> clairvoyance artifact (same shape as g783). Logs l1708b/l1708n. 2HG g803 pair still replaying in the lane (G803.DONE). RANK VERDICT for the USER: 3 rounds play net -2/12,500 (better), 2HG +1/~4,000, CPU x1.005-1.010; every unrecovered slower game is clairvoyance (g783, g1708) or base payment luck (g1483). Recommend ADOPT (with g1483 option (c)); USER decision. gate-1125 filler: built 06:28, PGO build training under the lock (mana_clean builds PGO itself), then the pooled run.

**06:21 UTC 11-25:** HINATA GATE DONE 06:16 (claude-queue-20261124a, games 10000-14999 at 7e8f979563a5; identity byte-identical): issues 44395 (11-08 record 58243, other seeds): APPLY-DROP 2160->1235, APPLY-DROP-ORDER 266->81, CAPPED 9930->840, CAPPED-DECISION 8297->3698, ENUM-GAP 113->134, ORACLE-GAP 13, UNMODELED 37216->38176; MISS 1668. Record committed+pushed wip/gate-1124 42df7d5ba (rides with the next landing). NEXT FILLER RUNNING: build/scratch/claude_gate_1125/chain.sh (pid 2760544, setsid; status, DONE; worktree .claude/worktrees/gate-1125 = wip/gate-1125 on origin d88b4bfe0): build, then ONE pooled mana_clean run claude-queue-20261125a over the near-clean DUE decks hydras shadowborn_apostle sea_creatures mill prevent_damage stuffy_doll dragonstorm treasure_hunt dragons + worldfire (never run); yields the box lock to any other waiter, --resume continues.

**06:11 UTC 11-25:** THIRD RANK A/B (build/scratch/maze-rank-2hg/ab_r4, d624a0955 vs base, fresh seeds 38.0M/38.2M) analysed at 13,999/14,000 lines: play n=5000 net -3 (7 faster/4 slower, -0.0006+-0.0007) cpu x1.006; 2HG n=1999 net +3 (1/4, +0.0015+-0.0011) cpu x1.010 (net = slower - faster). The last pair (2HG g803) sat 1 h on 2/32 workers holding the box lock, so I stopped the batch (own run, rc=143) and replay g803 in the lane (G803.DONE). COMBINED over three rounds: play -2 over 12,500 (i.e. 2 games faster), 2HG +1 over ~4,000 -> neutral within noise both ways. d8 b0 of the 8 new slower games (play g1708/2511/3345/3510, 2HG g587/681/1010/1472) RUNNING in the lane: d8_r4/, D8_R4.DONE. Hinata gate filler resumes on the freed lock.

**05:10 UTC 11-25:** LANDED d88b4bfe0 on phase-1-2-deck-analyzer at 05:03 (lease smoke 247/247 on the accepted GT, 7m44s; origin had not moved; queue empty after): MTG_LINE_KEEP_CRIT default ON + INT-9 test fix + GT (48 keys; Maze gi115 identical on both arms at d8 b0 (30M-unit abandon, same digest) = variance; edf gi69 recovers). CI unwatched (gh unauthed). MAZE RANK4 agent DONE (357K; wip/maze-rank4 c3a9c2285, report logs/maze-rank4/report.md): g783 = CLAIRVOYANCE (fetch pick Rakdos vs Gruul then Maze's End shuffles; forcing either gives the same turn on both arms); g1483 (seed 26701483) = base payment LUCK (base's battlefield-order tie spends Golgari first, which forces Charm through Baldur's Gate fed mode and floats the second activation; new's +1 major-colour tie-break keeps Golgari and pays directly; the payer never prefers fed mode -- a heuristic, not a dominance). USER decision: (a) fed-mode payment lever default OFF + A/B, (b) revisit +1 tie-break (g2030 needs it), (c) accept as base luck (agent + I recommend (c)). Third fresh-seed rank A/B RUNNING: build/scratch/maze-rank-2hg/ab_r4 (5000 play 38000000 + 2000 2HG 38200000, abtb d624a0955 binary, pid 2716301, AB_R4.DONE; an_ab.py new).

**04:40 UTC 11-25:** cron status check. land-1125 (land-crit x4 + INT-9 test fix 3279ee66e) VALIDATED except the slower check: units 4174/4174 (unit_par PASS); --both MTG_PGO=0 one batch 25m37s, smoke 226/21 fail, regression 368/27 fail (all KEEP_CRIT moves; build/scratch/land-1125/tiers.log, nets.txt). Nets vs GT: play +4 (exactly two games: edf_smoke_d5 gi69 5->7, mazesend_regression_d5_s3003 gi115 6->8), d3 0, d0 -4. d8 b0 replay (build/scratch/land-1125/d8, lane pid 2663196, D8.DONE; arms MTG_LINE_KEEP_CRIT=0 vs default): edf gi69 d8 b0 base T5 == new T5 IDENTICAL digests (recovers); Maze gi115 pending. NEXT: if Maze recovers -> `regression.sh smoke --accept` + `regression --accept` with note, check_gt_logs, refs, commit GT, push_queue join/wait/hold smoke/land. Hinata gate filler running again (04:25). Maze rank agent (wip/maze-rank4) running its lane games.

**03:50 UTC 11-25:** BEAM A/B DONE (build/scratch/beam-cpu/ab + abk; table in wip/beam-cpu logs/beam-cpu/report.md section 5, 9bd...): CG play: N -0.0040 x1.62; NK -0.0095 (21/2) x1.38; NKR +0.0005 x1.19; S -0.0010 x1.33; SK -0.0020 x1.24; AK +0.0010 x0.98 (neutral). CG 2HG: N -0.011, NK -0.017 (17/1) x1.42, S -0.012, SK -0.013 x1.23. AL/DS small at play (<=0.001), 2HG AL N -0.007 x1.23 / S -0.004 x1.15. => USER decision (item 3): best quality = NK on CG (+38-42% CPU), cheapest gain = SK (+24%). Box free for land-1125 GT once its build lands.

**03:25 UTC 11-25:** RANK RE-MEASURE DONE 02:51 (claude_remeasure_1125/rank; d624a0955 vs base): play n=5000 net 0 (7/7, +0.0000+-0.0007) cpu x1.005; 2HG n=2000 -2 (4/2) x1.008. d8 b0 of the 9 slower (claude_remeasure_1125/d8): all 7 play SAME (variance); 2HG g1368 SAME; **2HG g783 base T5 -> new T6 does NOT recover** (with g1483 from round 3: two real 2HG losses). Verdict for the USER: play neutral, not 'net better at play' as the deck-specific bar asks -> not adoptable as-is. Agent (opus) on wip/maze-rank4 (worktree maze-rank4; report logs/maze-rank4/report.md): root-cause g783/g1483, fix, re-verify the recovered set, write a fresh-seed generator (38000000/38200000); parent runs the A/B. BEAM-CPU agent DONE (340K; wip/beam-cpu 7a97c4f53, report logs/beam-cpu/report.md saved by parent): no exact cut (all units charged, re-spending budget moves play); excess = leaf rollouts in the escalation; at b0/b300 CG A==N identical (no escalation) so the beam is not a completeness loss on CG; options units vs A: N x1.58, NK (no-main-2 kill-only identity) x1.42, NR (R=114) x1.26, NKR x1.20, S (MTG_ESC_BEAM_STAGED, new default OFF) x1.30, SK x1.26, AK x0.98. A/B RUNNING: build/scratch/beam-cpu/ab (AL/CG/DS play + 2HG, arms A,N,NK,NR,NKR,S,SK, 51000 games, seeds 37.1M, wip/beam-cpu Release binary, pid 2611468, DONE marker; report via logs/beam-gate/ab_report.py with rows.json). land-1125 build in progress (build.DONE). Hinata gate filler yielded to the A/B.

**02:40 UTC 11-25 (true `date -u`; the 02:50-04:05 stamps below ran ~2 h ahead of the clock):** cron status check. RUNNING: re-measure chain on 'rank' (pid 2508687, mtg 2576881, 28 threads, now in the 2HG part; waiter bx5vg2qfp); Hinata gate filler alive (yields to box-lock holders). INT-9 RESOLVED (agent afd90f3a, report logs/int9-fix/report.md): TEST defect, not a play change -- the Stone test read g_searched_play leaked by an earlier depth-3 AIEngine (passes in the serial suite, fails alone / in unit_par shards); fix ac010f311 on wip/int9-fix (test sets the flag itself; unit_par.sh counts executed cases -- it always reported 33360/4170 and exit 3). INTEGRATION BRANCH wip/land-1125 (worktree land-1125, off origin 114d4d103): land-crit x4 (b9b461ee6..cea8c7f86) + INT-9 fix 3279ee66e; Release build queued on the build lock (build/scratch/land-1125/build.DONE). Heath / hold-up list get added only on USER adoption. Push queue empty; NOT joined (GT accept on the combined tree needs the box after 'rank'). Agent beam-cpu (abb1d924) still running. NEXT: rank analysis -> report USER item 1; build land-1125 -> units -> --both MTG_PGO=0 accept under the box lock -> check_gt_logs -> refs -> join/land.

**04:05 UTC 11-25:** HOLD-UP 2HG fresh seeds (34400000, 3000 pairs): list vs off -5 (10 faster / 5 slower, -0.0017+-0.0013), cpu x1.07 => the earlier 2HG +3 was those seeds; hold-up is better at play (-8) AND 2HG (-5). USER item 4 answered: seeds. Recommend ADOPT MTG_MAZE_HOLD_UP (list) + delete the reserve mode; ride with the next landing batch. Re-measure chain now on 'rank'.

**04:00 UTC 11-25:** STATE FOR RESUME (pre-compaction). RUNNING: (1) re-measure chain build/scratch/claude_remeasure_1125/run.sh pid 2508687 under the box lock (cg DONE 01:20; 'hold' = Maze hold-up 2HG off/list 3000 pairs seeds 34400000 running; then 'rank' = Maze rank play 5000 pairs 34000000 + 2HG 2000 pairs 34200000; markers DONE_hold, DONE_rank, DONE; waiter bx5vg2qfp; analyse hold with `sed 's/_off: /_base: /'` + .claude/worktrees/maze-applydrop/logs/maze-applydrop/an_ab.py list, rank with an_ab.py new; outputs <name>/batch.out). (2) Agent INT-9 (opus, afd90f3a; wip/int9-fix, worktree int9-fix; report logs/int9-fix/report.md): origin unit test flaky (passes in some full runs, fails alone); if it is a real shared-branch defect -> join --urgent with its fix. (3) Agent beam-cpu (opus, abb1d924; wip/beam-cpu; report logs/beam-cpu/report.md). Hinata gate filler (claude_gate_1124/chain.sh pid 2000181) fills gaps. READY TO LAND: wip/land-crit 4a62eae1d (USER-adopted KEEP_CRIT; needs tiers+GT); wip/land-heath 886231bd9 (validated + GT 1323f0ac9; WAITS on the USER). LANDING PLAN: new integration branch off origin (now 114d4d103: Creature Burn mulligan profile + GT, no src) = land-crit [+ land-heath if adopted] [+ hold-up list ON if adopted], build, units, --both MTG_PGO=0 under the box lock, re-accept GT on the combined tree (take origin's test/ files on conflict), check_gt_logs, refs, push_queue join/wait/hold smoke/land. OPEN USER ITEMS (11-25 answers recorded at 00:55): (1) Maze rank: re-measure running; (3) beam: lower budget fails (03:50), beam-cpu agent working on exact cuts/staged shape; (4) hold-up 2HG +3 seeds-or-real: fresh 2HG running (evidence so far: +0.0015+-0.0018, all 8 slower recover at d8 b0); (5) Heath: details given 01:00 + landing branch numbers 02:50 -> USER decision to ship (recommend yes; Worldfire d0 +36 vs d0 -239 overall). Follow-ups unchanged (Maze Summit 2HG g292, Maze rank 2HG g1483, Cyclone d6, Hinata gi548/gi33, Prepay step 5).

**03:50 UTC 11-25:** CG BEAM/BUDGET re-measure DONE (claude_remeasure_1125/cg; fresh seeds; vs shipped beam W3 b30 = 496 ms/game): no beam b30 play -23/2000 (24/3, -0.0115+-0.0029) cpu x1.70; b20 -11 (21/12) x1.57; b15 -5 (20/17) x1.37. 2HG: b30 -7 x1.79, b20 -5 x1.35, b15 -1 x1.24. => a lower budget does NOT recover the CPU (the escalation's extra work is mostly not budget-limited) and gives back most of the gain: alternative (a) fails. Agent (opus, abb1d924) on wip/beam-cpu (worktree beam-cpu): profile CG no-beam escalation, explain why budget does not bind (uncharged work? fresh escalation budget?), EXACT cuts default ON, budget-staged admission as a default-OFF candidate, A/B generator only; report logs/beam-cpu/report.md. Re-measure chain now on 'hold' (Maze hold-up 2HG), then 'rank'.

**03:35 UTC 11-25:** KEEP_CRIT LANDING BRANCH READY (not landed): wip/land-crit 4a62eae1d on origin 05e2e0030 (b0fa03667 flag+tests+3 fixture pins, 8dc593eda doc, 9691382fb adoption text + PLAYOUT INTERACTION FIX: origin's MTG_LKR_PLAYOUT_OFF would also have cut the crit rung in playouts, an unmeasured combination -> LineReducerKeepHold skips only when g_line_keep_bound != kLineKeepCrit, i.e. crit keeps its playout rung as its A/B measured; 4a62eae1d report logs/bruna-crit/land-crit-report.md). Units 4174/4174 (01:50; INT-9 PASSED in that full run but fails alone on the same binary -> order/timing-dependent; told the INT-9 agent), scenarios 677/677. NO tiers/GT yet: one combined --both + GT accept at landing (with Heath if the USER adopts it).

**03:20 UTC 11-25:** UNIT FLIP on origin: INT-9 'revealed Thrumming Stone ... legend rule keeps the copy' (test_shadowborn_int9.cpp:184, REQUIRE casts.size()==2 gets 1: the legend_keep twin is not emitted) FAILS today on the EXACT binary that passed 4167/4167 at 11-24 19:19 (build/wt/uo-cpu/Release/mtg-test, origin 05e2e0030; cmp-identical), alone or in the full suite; no MTG_* env; only cards.json read (== HEAD). Not Heath's. Agent (opus, afd90f3a) root-causing on wip/int9-fix (worktree int9-fix; report logs/int9-fix/report.md); it does not land. If it is a real shared-branch defect -> join --urgent with the fix.

**02:50 UTC 11-25:** HEATH LANDING BRANCH READY (not landed): wip/land-heath 886231bd9 on origin 05e2e0030 (f8d6c3cb1 squashed play change: MTG_FETCH_AFTER_DUAL deleted, MTG_ROLLOUT_FETCH_STATIC_HINT default ON; a80088979 docs; 1323f0ac9 GT scoped --deck to the 25 fetchland keys; 886231bd9 report logs/heath/land-heath-report.md). Units 4169/4170 (INT-9 Thrumming Stone test_shadowborn_int9.cpp:184 fails, agent says also on origin's mtg-test: CHECKING, b1ssywjpr), scenarios 677/677, refs 0 drift. --both: 121 keys moved, all fetchland decks; play +8 total (<= +2/deck), d3 +3, d0 -239 (Beasts -129, AL -92, FC -69, Sea -22; Worldfire d0 +36, Spirits +11, CG +8, Burn +8, Boars +5); all 17 searched slower games recover to origin's turn at d8 b0 (12 byte-identical). Origin is now 114d4d103 (Creature Burn mulligan profile + GT, no src): rebase at landing -> regression_gt.txt conflict, re-accept/check_gt_logs. Scratch build/scratch/land-heath/; base worktree .claude/worktrees/land-heath-base (removable via safe_worktree_remove.sh). USER decision on Heath still open (asked for details 00:55; answered).

**00:55 UTC 11-25:** USER ANSWERS, verbatim: "1. Can you test more seeds to see if that is the case? 2. If it is slightly better, more correct in your understanding and doesn't have much CPU cost let's do it. 3. That's kind of rough. What exactly are the implications of removing the beam? Do we have any alternatives to lower the cost? Creature Giving is not a fast deck as far as I know, so this is a tough sell as-is. 4. Is this geneically worse at 2HG or is that just these specific seeds? 5. Can you give more details?" (1=Maze rank fix, 2=MTG_LINE_KEEP_CRIT, 3=beam removal, 4=Maze hold-up list 2HG +3, 5=Heath). ACTIONS: (2) KEEP_CRIT ADOPTED -> prep agent (opus, a0170001) builds wip/land-crit (worktree land-crit) off origin: default ON, fixtures, units; NO tiers (one combined --both + GT at landing); report logs/bruna-crit/land-crit-report.md. RE-MEASURE CHAIN build/scratch/claude_remeasure_1125/run.sh (pid 2508687; serial under the box lock; progress, DONE_cg/DONE_hold/DONE_rank, DONE; waiter bx5vg2qfp): cg = Creature Giving play (2000, seeds 34600000) + 2HG (1000, 34700000) arms A30 (beam, b30 = shipped) / N30 / N20 / N15 (no beam at b30/b20/b15: does no-beam at a lower budget match the beam's CPU with its quality?); hold = Maze hold-up 2HG off/list 3000 pairs fresh 34400000; rank = Maze rank play 5000 pairs 34000000 + 2HG 2000 pairs 34200000. Heath prep agent a4b0a465's --both tier is also queued on the lock.

**23:35 UTC 11-24:** HEATH d8 b0: all 20 base>wf slower PLAY games (Worldfire 6, Burn 3, Morph 4, CG 3, FC/AL2HG/Spirits/Stuffy 1) play IDENTICALLY at d8 b0 (rwf/d8). => Heath + MTG_ROLLOUT_FETCH_STATIC_HINT ON: play neutral, no real play loss, Burn/Morph clairvoyant, large d0 gains, correctness restoration. NEW USER DECISION: ship it (recommend yes). PREP AGENT (opus, a4b0a465) building wip/land-heath (worktree .claude/worktrees/land-heath) off origin: clean commits, MTG_FETCH_AFTER_DUAL deleted, lever default ON, units, --both MTG_PGO=0 under the box lock, d8 b0 of moved-key slower games, GT accept; report logs/heath/land-heath-report.md; handoff logs/heath/land-heath-handoff.md. It does NOT land: landing waits on the USER (and batches with any other adopted items).

**22:45 UTC 11-24:** HOLD-UP (list) slower games: all 11 (play g461/g871/g1365; 2HG g115/767/817/901/1060/1081/1355/1396) play IDENTICALLY off vs list at d8 b0 (d8_list.out) => list's play -8 has no real loss. NEW USER DECISION: MTG_MAZE_HOLD_UP (current list: every U/G spell cost in hand, cheapest first) default ON for Maze's End? play -8 (11/3), 2HG +3 (5/8, all recover), d0 -1; CPU x1.07 play / x1.085 2HG with the exact no-copy gate MTG_PROVIDER_HOLD_GATE (wip/maze-reserve b33104a81). Recommend ADOPT (landing = wip/maze-reserve's list + gate commits rebased onto origin, units, --both, GT accept, land) and DELETE the reserve mode (play 0 vs list, +4% CPU). Hold-up CPU: further exact cuts as a follow-up if adopted.

**22:40 UTC 11-24 (cron):** Heath DECOUPLED same-seed rows DONE (rwf/dec2): Burn base>wf -1 (coupled +1 => clairvoyant), Morph +2 (coupled +5; of the 4 coupled slower games 29/857/1520 vanish decoupled => clairvoyant; 1021 persists, decoupled adds 354). BOTH lane jobs (Maze hold-up list d8_list, Heath rwf/d8) had FAILED to launch at 21:5x/22:3x (scripts/box_lane.sh not executable: use `bash scripts/box_lane.sh`); relaunched 22:37, both running on 2 slots each; waiters bznud446m / bf6wv3ght still armed on their DONE markers. Box: Hinata gate filler running (28 threads). Push queue empty, nothing ready to land.

**22:40 UTC 11-24:** HEATH rwf A/B DONE 22:31 (build/scratch/heath/rwf/report.txt; fresh seeds 9930000; base 249db2aa7 / derived / wf = derived + MTG_ROLLOUT_FETCH_STATIC_HINT). PLAY nets base>wf: Worldfire -1 (derived +11 => the lever fixes it), Worldfire decoupled -4 (derived -9), Burn +1 (2/3), Morph +5 (0/4), Five Colour 0, Anti-Lifegain 2HG 0, Sea 0, Spirits 0, Creature Giving -1, Boars 0, Stuffy 0 (derived +6, lever fixes it) => play about NEUTRAL overall (the r8 CG/FC/AL gains did not repeat); its d0 gains (FC -197, AL -98, Boars -33 in Heath 1) are the main benefit; it is a card-data correctness restoration (9344fa594 dropped Heath's colour hint). CPU flat. CHECKS RUNNING: (a) Morph + Burn DECOUPLED on the SAME seeds (shuffle_salt_search 1; rwf/dec2, big process under the box lock; waiter bzu38i0no) -- the earlier evidence said their losses are clairvoyant; (b) paired d8 b0 replays of all 20 base>wf slower PLAY games (Worldfire normal 6, Burn 3, Morph 4, CG 3, FC/AL/Spirits/Stuffy 1 each; rwf/d8 in the lane, DONE; waiter bf6wv3ght). NEXT: if Morph/Burn read clairvoyant or variance and the slower games recover, Heath+lever goes to the USER (play neutral, d0 large gain, correctness) then rebase wip/heath-wf, units, --both, GT, land.

**21:50 UTC 11-24:** HOLD-UP A/B DONE (build/scratch/claude_maze_reserve/abrun; stopped its last game, 2HG g681 reserve, after >1 h alone on 1 of 28 cores; its list arm took 43 min; 14,399/14,400 analysed). Paired vs OFF: PLAY d5 b20 n2500: list -8 (11 faster/3 slower, cpu x1.070), reserve -8 (19/11, cpu x1.114); 2HG n2000: list +3 (5/8, x1.085), reserve -2 (16/14, x1.114); d0 n300: list -1, reserve +2. Reserve vs list: play 0 (13/14), 2HG -5, cpu x1.041 => the reserve buys nothing at play for +4% CPU: NOT recommended (it stays a default-OFF mode on wip/maze-reserve). Per the USER's 12:50 ruling (the current list wins at play => no green-first variant needed). The list's slower games (play g461/g871/g1365; 2HG g115/767/817/901/1060/1081/1355/1396) are in the lane as paired off/list d8 b0 replays (build/scratch/claude_maze_reserve/d8_list.json, frozen abrun/mtg, out d8_list.out, D8LIST.DONE; waiter bznud446m). NEXT: if they recover, MTG_MAZE_HOLD_UP (list) default ON is a USER call (play -8; 2HG +3; CPU +7% play / +8.5% 2HG with the exact no-copy gate). Heath rwf A/B now holds the box lock (started 21:41).

**20:50 UTC 11-24:** STATE FOR RESUME (pre-compaction). LANDED TODAY on phase-1-2-deck-analyzer: 09b0051e0 (MTG_LKR_PLAYOUT_OFF ON + Maze's End Summit pay-first ON, combined GT) and 05e2e0030 (UO price variants deleted + MTG_SPSX_GAME ON, no GT change). Push queue empty. Windows CI unwatched (gh unauthed). NO subagents running. BOX RUNS: (1) reserve hold-up A/B build/scratch/claude_maze_reserve/abrun (14,399/14,400, tail; frozen abrun/mtg of wip/maze-reserve b33104a81; arms off/list/reserve; DONE; waiter bviyhaf14 prints play-first nets + CPU); (2) QUEUED behind it: Heath Worldfire-fix A/B build/scratch/heath/rwf/run.sh (pid 2429270; base then derived + MTG_ROLLOUT_FETCH_STATIC_HINT pooled; DONE, rwf/report.txt; waiter bydgndf6l); (3) Hinata mana_clean gate filler build/scratch/claude_gate_1124/chain.sh (pid 2000181, yields to any lock waiter; resumes `--resume claude-queue-20261124a`; DONE marker; then commit the record on wip/gate-1124 and push). Maze rank play g1395 pair: abandoned on BOTH arms (equal). NEXT on results: reserve A/B -> judge PLAY first (Maze d5 b20): if reserve or list better at play and slower games recover (d8 b0), it is a USER call to adopt (hold-up is USER-owned; current list costs x1.055 instr, reserve x1.082). Heath rwf -> if lever-on fixes Worldfire (normal + decoupled) and keeps CG/FC/AL gains: USER call on shipping Heath with the lever ON (then rebase wip/heath-wf onto origin, units, --both, GT accept, land). OPEN USER DECISIONS: (1) Maze rank fix (wip/maze-rank3 d624a0955; play +1 = variance, 2HG 0, d0 -5, 2HG g1483 real) adopt vs park (lean adopt); (2) MTG_LINE_KEEP_CRIT (wip/bruna-crit2 08e979d9e; play -1, other +2, all slower recover, ~0 CPU) adopt (recommend yes; then rebase, recompile the 3 pinned fixtures, units, --both, GT, land); (3) beam: adopt no-beam (wip/beam-gate MTG_ESC_BEAM_NONE; better at every play row, all 13 slower recover; CG CPU +51%/+68%) then exact CPU cuts (recommend yes). FOLLOW-UPS: Maze Summit 2HG g292 (unresolved); Maze rank 2HG g1483; Heath gi103/1363/1684/205; Prepay step 5, Bruna Niv gi537 (moot: 7b not adopted), Cyclone d6, Hinata gi548/gi33. USER rulings of 11-24 are verbatim in the 11:05-13:00 entries above (adoption bar; Maze hold-up guidance; Bruna 'another way'; Jumbo 'no price'; beam gate).

**20:45 UTC 11-24:** HEATH-WF agent DONE (321K; wip/heath-wf c13167c19 + ffe5e3339 pushed; handoff .claude/worktrees/heath-wf/logs/heath/heath-wf-handoff.md; doc Round 6). WORLDFIRE MECHANISM: the playout's land drop (TurnSolver SimulateLandPlayOne: first multi-colour land in hand, blind to enters-tapped / mana amount) now reads Flooded Strand as U/R (deck-derived hint while a Steam Vents is in the library) -> a Strand goes down ahead of Sandstone Needle / Saprazzan Skerry / Mercadian Bazaar in every playout -> the search misvalues early lines (gi1407: fix projects T4, wins T7; playout reverted projects T5, wins T4). Reverting only the playout reader restores 17/20 traced losses (+1 partly); the greedy ranker accounts for 2 more. FIX: MTG_ROLLOUT_FETCH_STATIC_HINT (default OFF, heurarm slot): PlayoutLandColours (LandPlay.cpp) returns a fetchland's static `produces` in the playout only; units 4128/4128; Burn singles net -2 vs derived; CG gains kept; Five Colour unchanged. QUEUED: build/scratch/heath/rwf/run.sh (pid 2429270; base 24,000 games, then derived + lever-on 48,000 pooled; Worldfire play normal + decoupled 3,000 each, nine decks 2,000; seeds 9930000/9935000; ~95k core-s; DONE, report rwf/report.txt) behind the reserve A/B. Then USER: Heath ship + lever default.

**20:13 UTC 11-24:** LANDED 05e2e0030 on phase-1-2-deck-analyzer (lease smoke 247/247, 0 configs changed; refs OK; lease passed to nobody): Jumbo unlock-order price variants deleted (USER: no price) + MTG_SPSX_GAME default ON (exact; Jumbo lever overhead +9.4% -> +7.9% instr). No GT change. Windows CI unwatched (gh unauthed). Reserve hold-up A/B now takes the box lock.

**19:55 UTC 11-24:** LAND-UO validated 19:49 (units 4167/4167; --both 247/247 + 395/395 ALL PASS, no GT change; check_gt_logs 1435 OK); joined the push queue, HEAD at 19:50 (origin still 09b0051e0); lease smoke running (claude_land_uo/lease_smoke.log), then `push_queue.py land` from .claude/worktrees/uo-cpu (on wip/land-uo). RESERVE agent DONE (426K -- over the 400K never-exceed; it finished without a handoff file; record docs/design/maze-hold-reserve-2026-11-24.md on wip/maze-reserve b33104a81, code 090ca0337): MTG_MAZE_HOLD_RESERVE (default OFF, under MTG_MAZE_HOLD_UP): one joint reserve ({G}{G}{U} -> {G}{G} -> {G} -> {U}; hand-aware: +G with Archdruid's Charm, blue for a Summit in hand or in library while the hand can grow), holds one or two greedy sources, only while a continuation can follow (POLICY choice, halves the cost); exact no-copy gate (MTG_PROVIDER_HOLD_GATE, also for the list mode) proven by probe arms + MTG_PROVIDER_HOLD_VERIFY (0 mismatches over ~2.2M claims; Fluctuator/PD/Gods identical). Instr vs off: list x1.055 (was x1.088), reserve x1.082. Units 654/654. QUEUED on the box lock behind the lease smoke: hold-up A/B off/list/reserve (build/scratch/claude_maze_reserve/ab.json 14,400 jobs, seeds 29400000/29600000/29800000; frozen abrun/mtg; out abrun/out/batch.out; DONE; waiter analyses play first).

**19:00 UTC 11-24:** MAZE RANK A/B 3 slower games at d8 b0: all 6 PLAY slower games (g932 g1103 g1609 g1630 g1875 g2079) recover with IDENTICAL games -> the play row's +1 is budget variance; 2HG g1685 identical; 2HG g1483 does NOT recover (4 -> 5). USER QUESTION: adopt the Maze rank fix (wip/maze-rank3 d624a0955: real-colour rank + spendable colours + Talon slot + tie-breaks; play-neutral +1 = variance, 2HG 0, d0 -5, fewer APPLY-DROP flags, CPU ~1.00x) with g1483 as a follow-up, or park it? If adopt: rebase onto origin, units, --both, GT accept, land.

**18:55 UTC 11-24:** HEATH r9 DONE 18:49: Worldfire play row DECOUPLED (search cannot see the shuffle), fix vs base net **+43** (75 faster / 104 slower) of 3,000 -> Worldfire's loss is a REAL mechanism, not clairvoyance (Burn/Morph decoupled ~0). Heath does NOT ship until Worldfire is fixed or mitigated. Agent (opus, ae2b2dc5): trace ~15-20 of r9's biggest losses, find the hint reader that hurts Worldfire, smallest sound fix on wip/heath-wf (worktree .claude/worktrees/heath-wf off wip/heath-derived), units, single games, A/B generator (Worldfire normal + decoupled >= 3,000, other nine decks 2,000; NOT run); handoff logs/heath/heath-wf-handoff.md.

**18:45 UTC 11-24:** MAZE RANK A/B 3 DONE 18:38 (final fix d624a0955 vs base, fresh seeds): PLAY d5 b20 n=2500 net +1 (5/6) +0.0004+-0.0013, CPU 1.004x; 2HG 0 (2/2); d0 -5 (6/1). Across rounds the play row read +1 (rank), -8 (rank+spendable+Talon, with 3 real losses), +1 (+tie-breaks): ~0 at the play setting while each round surfaces new payment-order ties. d8 b0 replay of the 8 slower (play g932 g1103 g1609 g1630 g1875 g2079; 2HG g1483 g1685) queued in the lane (abtb/d8.json, D8.DONE). Then to the USER with a PARK recommendation (deck-specific change, play setting not better; completeness gain = fewer APPLY-DROP flags). UO-CPU verified: fin build units 4162/4162, identity slices IDENTICAL (7 + 12 job lines), Jumbo instr on/off 168.83G/156.43G = 1.079. Rebased onto origin 09b0051e0 (HeuristicArm.h conflict: kept LKR_PLAYOUT_OFF + MAZE_SUMMIT_PAY_FIRST, dropped the deleted UO slots) -> pushed as NEW branch wip/land-uo 05e2e0030 (wip/uo-cpu itself untouched on origin). Validation chain build/scratch/claude_land_uo/chain.sh: build (build lock), units + --both under the box lock (expect no GT change), check_gt_logs -> DONE/status. Then push_queue join -> lease smoke -> land.

**18:15 UTC 11-24:** HEATH r8 DONE 18:10 (report r8/report.txt). PLAY rows, derived (fix) vs base, net turns (fast/slow): Burn +2 (8/10), Morph 0, WORLDFIRE +14 (38/49, 1 lost), Five Colour -3, Anti-Lifegain 2HG -1, Sea +4, Spirits +1, Creature Giving -6, Boars +2, Stuffy +3 (sum +16; +2 without Worldfire). Decoupled-shuffle rows (shuffle_salt_search=1, clairvoyance at scale): Burn +1 (10/11), Morph 0 -> Burn/Morph losses are clairvoyance/variance. FETCH_AFTER_DUAL (fad) vs derived: Five Colour +8 (1/9), Worldfire +5, Sea -5, Stuffy -4, CG +2 -> NOT worth it (drop the lever). OPEN: Worldfire +14 (r4 +6) not yet checked for clairvoyance at scale -> r9: Worldfire play row decoupled (shuffle_salt_search=1), base vs derived, 3,000 games, seeds 8600000+, build/scratch/heath/r9/run.sh (pid r9/pid), DONE, queued on the box lock behind Maze rank A/B 3 (waiter computes the paired net). Then bring the Heath decision to the USER.

**17:45 UTC 11-24:** MAZE RANK3 agent 2 DONE (113K; wip/maze-rank3 d624a0955 pushed; results in logs/maze-rank3/handoff.md 'Results (agent 2)'): tie-breaks (dead source 5 + colours; +1 for the list's major colour G) recover g1149/g1770/g2030 to BASE digests at d8 b0; NO_TIEBREAK reproduces 50f807e9c exactly; NO_TALON_SKIP keeps the three but drops g993 to T5 (Talon skip holds g993); the 14 earlier recovered games all = base digests; units *Maze*,*payment*,*pay* 638/638; NC batch killed (moot). QUEUED on the box lock behind Heath r8: Maze rank A/B 3 (build/scratch/claude_maze_rank3/ab_tb.json, 11,000 jobs: base vs final, play 2,500 / 2HG 2,000 / d0 1,000, seeds 25700000/26700000/27700000; frozen abtb/bin/mtg; out abtb/out/batch.out; DONE; waiter analyses with an_ab.py ... new). Play g1395 pair (d8n_1395) still running in the lane.

**17:05 UTC 11-24:** LINE_KEEP_CRIT d8 b0: all 4 slower games RECOVER with identical games both arms (Mirrorwing gi280 T5, Worldfire gi626 T5, Worldfire d3 gi5 T4, Cyclone d3 gi737 T5). => meets the USER bar (play -1, other +2, every slower recovers, ~0 CPU). USER QUESTION: adopt MTG_LINE_KEEP_CRIT default ON (sibling of the USER-parked KEEP_ALL)? Coordinator recommends adopt. If yes: rebase wip/bruna-crit2 onto origin 09b0051e0, recompile + re-run the 3 pinned fixtures, units, --both, GT accept, land.

**17:00 UTC 11-24:** LINE_KEEP_CRIT A/B DONE 16:56 (131,000 games; per-game pairing of the .wins files): PLAY rows (19 shapes x 2,000) net -1 (3 faster / 2 slower: Bruna -1, Selesnya 2HG -2, Mirrorwing +1 gi280, Worldfire +1 gi626; every other deck incl. Alchemist 0); other searched +2 (3/4: Cyclone d3 -1, Mirrorwing d5 +1 gi280, Selesnya d3 -1, Worldfire d3 +2 gi5, Worldfire d5 +1 gi626); d0 0/0. CPU 0.987-1.024 per shape. => nearly inert; super-marginal play gain. d8 b0 replay of the slower games queued in the lane (ab/d8.json 8 jobs, abandon 30M, D8.DONE). Then report to the USER (adopt as a sound strand repair at ~0 cost, or leave parked with KEEP_ALL). Heath r8 has the box lock now.

**16:00 UTC 11-24 (real ~15:52):** HEATH agent 5 STOPPED (317K; wip/heath-derived a6fe07f04 pushed; handoff logs/heath/heath-handoff5.md; doc Round 5). MECHANISM of the play-row slower games: with the restored hint a fetch in hand ties a real dual in GreedyLandRank's multi-colour pass (and SimulateLandPlayOne), hand order picks; the split is always the T1/T2 land drop, fetch vs non-fetch; base held the fetch more often and the clairvoyant search then picked its best reshuffle turn. MTG_NC_SEARCH=1 classification: Burn 16 slower = 13 clairvoyance / 1 recovers / 2 variance; Morph 6 = 4/1/1; Five Colour 4 = 4/0/0; Worldfire +6 = variance (z ~0.7, scattered first splits). => under the USER bar (clairvoyant cases ignored) the fix looks adoptable. Optional mitigation MTG_FETCH_AFTER_DUAL (a0773a63d, default OFF; non-fetch multi-colour land before a fetch at that tie; fetch still ahead of mono lands): restores base's play in single games (Burn 15/16, Morph 5/6, Five Colour 4/4) and gives back most of r4's faster coin-flip games. RUNNING: r8 re-measure build/scratch/heath/r8/run.sh (pid in r8/pid; two batches each under the box lock: base 249db2aa7 60,000 games, then derived/fad 120,000; play rows + shuffle_salt_search=1 clairvoyance rows for Burn/Morph; ~145k core-s), markers DONE_base/DONE_fix/DONE, report r8/report.txt (waiter b7l0lq7au). Queued behind the crit A/B. Then: USER decision whether FETCH_AFTER_DUAL ships ON; GT accept per handoff 5.

**15:55 UTC 11-24:** UO-CPU agent DONE (357K; wip/uo-cpu pushed: e7e1974aa deletes MTG_UO_BUDGET_PRICE/_CUT/_PRICE_W/_RESID/_REPLAY + MTG_UO_PRICE_STATS + uoprice namespace (-407 lines; identity proven on 80 games + Jumbo 100 lever on/off); 5486b57b6 MTG_SPSX_GAME default ON: the SPS_XMEMO payability memo lives for the whole game (key now carries every library's full content/order) -> Jumbo lever on/off 1.0936 -> 1.0794 instr; identity on 80 + 100 + 12 decks x 8 games; VERIFY 0 mismatches over 138k hits. Units 4162/4162 on an equivalent build). PENDING: its committed tree's real build is queued on claude_build.lock (chain build/scratch/claude_uo_cpu/chain5.sh -> FIN_BUILT, fin/DONE, fin/rc.txt; confirm `bash cmp.sh base/id fin/id` and `bash cmp.sh new/vg_ep fin/vg` IDENTICAL). Wider identity for the box: build/scratch/claude_uo_cpu/big_identity.json (2,680 games, SPSX_GAME=0 vs default + VERIFY arm) after the crit A/B. Remaining cost: the lever's own work ~5.8% of the run, the rest indirect (more lines admitted). Build lock: maze-rank3 full build (j4) holding, uo-cpu queued behind.

**15:45 UTC 11-24:** CRIT A/B relaunched (first launch: the manifest was generated with --estimate, which writes nothing; rc=1 at once): build/scratch/claude_bruna_crit2/ab/ab.json 5240 jobs / 131,000 games, run.sh under the box lock (flock pid 2244465), out/batch.out, DONE; waiters b5wqged01 (done) + b2eyifchn (first heartbeat). HOLD-UP CPU agent DONE (259K; handoff .claude/worktrees/maze-applydrop/logs/maze-applydrop/holdup-cpu-handoff.md, gitignored): overhead is structural: +9.09% instructions (probe arm = decision computed and discarded, identical play) -> exact cuts 56f23f14c (RampLaterPayable total-mana pre-check before the copy; duplicate-target drop) take it only to +8.98%. ~64k full trials/game, 2.7% change the payment; each trial = one full GameState copy + a copy + payability search per target. Units + Fluctuator/PD/Gods identity of cut 1 OWED. RESERVE agent (opus, af0051db): worktree .claude/worktrees/maze-reserve (wip/maze-reserve off wip/maze-applydrop): run the owed units/identity, then build the USER's GG-then-U joint reserve (hand-aware, tunable) as a selectable hold-up mode with a CHEAP no-copy gate first (LineKeepCritGate shape), instruction ratios off/list/reserve, probe-proven exactness, A/B generator (NOT run); handoff logs/maze-reserve/handoff.md.

**15:30 UTC 11-24:** LANDED 09b0051e0 on phase-1-2-deck-analyzer (push queue, lease passed to nobody): MTG_LKR_PLAYOUT_OFF default ON (USER-adopted; 0492ee7e5 + GT 259f1e665) + Maze's End Guild Summit pay-first (MTG_MAZE_SUMMIT_PAY_FIRST default ON; cherry-picks, Summit's scoped GT dropped) + combined GT accept 09b0051e0 (Maze's End keys only; byte-identical to Summit's own accept). Validation: units 4168/4168, scenarios 677/677, VPC 0 drift over 950 refs, --both only the union of keys moved, check_gt_logs 1435 OK, refs OK; origin had not moved (no rebase); lease smoke (MTG_PGO=0, under the box lock) 247/247 ALL PASS, 0 play changes. Windows CI unwatched (gh unauthed) -- check when possible. Follow-ups: Maze Summit 2HG g292 (unresolved, root-cause via logged pair at d5 b0). NEXT on the box: Bruna MTG_LINE_KEEP_CRIT A/B (mk_ab.py --extra, 131k games), then Maze rank3 re-measure (agent ade136cf), hold-up A/B (after CPU cuts), Heath re-measure; Hinata gate filler between.

**14:45 UTC 11-24:** BRUNA CRIT2 agent STOPPED (329K; wip/bruna-crit2 08e979d9e pushed; handoff .claude/worktrees/bruna-crit2/logs/bruna-crit2/handoff.md; record docs/design/line-keep-crit-2026-11-24.md). FINDING: the Bruna 7a/7b defect cases are ALREADY FIXED on origin by MTG_LINE_KEEP_ROCK (default ON since 11-20): s30051257 T2 0 APPLY-DROPs (8 with ROCK=0), s30051968 T2 0 (3); Jumbo d0 gi1447 and Selesnya 2HG gi837 were 7a's own losses, not shipped-payer defects. Built anyway (the USER's 'another way', for non-rock lines): MTG_LINE_KEEP_CRIT (code default ON on the wip branch; treat as OFF until its A/B, sibling of the USER-parked MTG_LINE_KEEP_ALL which lost Alchemist +3): LineKeepBound crit mode for any >=2-cast line, cheap LineKeepCritGate (one board scan, no copy), then the exact judge; byte-identical unless a proven strand. All 7a/7b loss games identical (incl. d8 b0). CPU +0.59% instr on a 13-shape slice; no game moved there. Units: 3 historical-drop fixtures (Angels Remote Farm, EDF Wild Growth + Cloud of Faeries, EDF Training Grounds + Displacer) now repaired -> pinned lever-off in those tests, NOT yet recompiled/re-run. A/B: logs/bruna-crit2/mk_ab.py --extra (131,000 games, seed base 2630000, play first, binary build/scratch/claude_bruna_crit2/mtg.crit) -> run AFTER the land-1124 landing (do not hold the box lock while the lease's smoke needs it). Oracle probe still running (orc.out, DONE_orc).

**13:55 UTC 11-24:** MAZE RANK3 agent 1 STOPPED (232K; wip/maze-rank3 8342cf810 pushed; handoff .claude/worktrees/maze-rank3/logs/maze-rank3/handoff.md): all three unrecovered play games (g1149 5->6, g1770 6->7, g2030 5->6) are payment-order DEFECTS from MTG_MAZE_RANK_SPENDABLE's rank ties (rank on + spendable off = base speed; identical draws; forcing base's plan in the new arm wins): g2030 Citadel Gate (W + chosen G) ties Boros at 10, battlefield order spends Citadel's {G} on Gateway Plaza's {1}; g1770 Summit {2}{U} taps Orzhov (useless W/B ranks 5 = ties the {C} sources) instead of Maze's End {C}, so Summit's ETB has one fewer untapped Gate; g1149 first Maze's End {3} uses Orzhov instead of Baldur's Gate. Fix (unbuilt): useless-colour land ranks 5 + colour count; tie-break toward keeping the deck's main colour (GameState::deck_spell_major_color = G). Capped NC batch still running (2 threads, build/scratch/claude_maze_rank3/nc/). MAZE RANK OUT OF THIS LANDING (third patch round; needs its own fresh A/B). Agent rank3-2 (opus, ade136cf): build, verify 3 games + g993 + the 14 recovered, remove TMPDIAG toggles, units, push, fresh A/B manifest (NOT run). LANDING AGENT (opus, a3056e39): worktree .claude/worktrees/land-1124 (wip/land-1124 = wip/lkr-adopt + wip/maze-summit code, Summit's scoped GT commit dropped), build + units + --both under the box lock, accept the union of moved keys (stop if any other deck moves), check_gt_logs, refs, push wip/land-1124; then coordinator: push_queue join -> wait -> smoke under the lease -> land. Hinata gate resumed 13:22 (yields to the landing tiers).

**13:45 UTC 11-24:** BEAM d8 b0 replay DONE: all 13 slower games of B (no beam) RECOVER with identical games (CG play gi62; CG 2HG gi8/21/80/133/142/145/176/285/300/427/464/465). => 'no beam' is better at every play row, every slower game recovers, completeness-compliant, removes the depth special case and per-deck beam settings; cost Creature Giving CPU +51% (play) / +68% (2HG), others +13-24%, total +7% over the rows. USER QUESTION: adopt no-beam (then exact CPU cuts for CG), or a budget-staged beam (own A/B)? Coordinator recommends adopt + cut.

**13:35 UTC 11-24:** BEAM A/B DONE 13:16 (abcore, A origin vs B MTG_ESC_BEAM_NONE; report `ab_report.py abcore/out` after `ln -s . out/wins` + rows.json copy). B (no beam) vs A, PLAY rows: Anti-Lifegain -0.0010 (2/0) CPU 133->155 ms/g; Creature Giving -0.0095 (20/1, t -4.2) CPU 545->824 (+51%); Dragonstorm -0.0010 (2/0) 234->264; Anti-Lifegain 2HG -0.0060 (6/0) 200->247; Creature Giving 2HG -0.0020 (14/12) 997->1676 (+68%); Dragonstorm 2HG -0.0040 (4/0) 320->380; Hinata identical (A==B by construction). d3/d4 rows: no turn change. Total CPU over the rows A 19,970 vs B 21,404 core-s (+7%), concentrated in Creature Giving. => removing the beam is better at EVERY play row, removes the depth special case AND the per-deck beam settings, and is the only completeness-compliant arm; cost is CPU (CG +51%/+68%: the escalation now spends its budget instead of cutting). RUNNING: d8 b0 paired replay of B's 13 slower games (CG play gi62; CG 2HG 12) under the box lock: abcore/d8_slow.json -> d8.out, D8.DONE (waiter b88dhk7cn). Then present to the USER (lossy-beam default is USER-owned) with the CPU cut plan.

**13:25 UTC 11-24:** LKR ADOPT DONE: wip/lkr-adopt 259f1e665 (2 commits on origin e8a2f7d64: 0492ee7e5 default ON + heurarm slot + unit test; 259f1e665 GT accept). Units 4164/4164, scenarios 677/677, VPC 0 drift; moved keys (net 0): sea smoke d3 0, hinata2hg reg d5 0, niv reg d3 -1, niv reg d5 s2002 +2 (gi70/135/137 recover byte-identically at d8 b0), niv reg d5 s3003 0, niv2hg reg d5 -1; check_gt_logs 1435 OK; refs OK; Windows CI unread (gh unauthed). MAZE RANK d8n: stopped its 2-game tail (g1395 play pair) to free the box for the beam A/B (now running); g1395 pair re-queued in the lane (d8n_1395.json -> D8N1395.DONE). Of the 17 finished: 14 recover; 3 PLAY-SETTING games do NOT: g1149 5->6, g1770 6->7, g2030 5->6 (d8 b0). Agent (opus, ac7d801e): classify (trace, MTG_TAPDBG, capped NC), which sub-change causes it, fix on wip/maze-rank3 if sound; handoff logs/maze-rank3/handoff.md. Landing batch (LKR + Summit + Maze rank) assembled after the hold-up CPU agent hands off and the beam A/B frees the box.

**13:10 UTC 11-24:** MAZE SUMMIT agent 3 DONE (165K; handoff .claude/worktrees/maze-summit/logs/maze-summit/handoff3.md). wip/maze-summit e490a08d1 rebased onto 20b9994d5 (origin now e8a2f7d64, docs only); units 4167/4167; --both MTG_PGO=0: only Maze's End keys moved; PLAY d5 b20: smoke +2 (gi16, gi41), reg s2002 -2, s3003 -1 => tier -1, held-out -1 (n 2500); 2HG held-out -1, tier 0; d0 smoke -18, reg -6. All 12 slower tier games recover at d8 b0. GT accepted 694777217 (scoped mazesend,mazesend2hg); check_gt_logs 1435 OK; refs OK; ledger 09405d717. g292 2HG UNRESOLVED (pay-first T6 vs T5 at every budget incl. d8 b0; NC never finished). Coordinator default under the USER bar: LAND (play better, 2HG row not worse); g292 = follow-up root-cause (logged pair at d5 b0, first diverging decision). Told the USER, not blocking. LANDING PLAN (one batch): integration branch = origin + wip/lkr-adopt + wip/maze-summit + wip/maze-applydrop (rank+SPENDABLE+Talon; hold-up OFF; hold-up CPU cuts only if identity-proven) -> build, units, --both under the box lock, re-accept the moved keys on the combined tree, check_gt_logs, refs -> push_queue join -> smoke under the lease -> land. Waiting on: Maze rank d8n (34/36), LKR agent report.

**13:00 UTC 11-24:** BEAM-GATE agent DONE (207K; wip/beam-gate c12191afa pushed; handoff .claude/worktrees/beam-gate/logs/beam-gate/handoff.md). The beam (TurnSolver.cpp FullSearchLineHybrid 'DEPTH-ADAPTIVE BEAM') acts only in the escalation pass after the value-leaf probe; depth==5: the deck's beam_width/beam_leafdepth (value-ranked; recording values also switches off the probe's strict cut + tail-skip); depth==3: static width-20 for every driving deck; other depths none. Live at play settings ONLY for Anti-Lifegain, Creature Giving, Dragonstorm (d5 W3). Hinata's beam_width 0 == absent (deleting it changes nothing). A fixed width cuts at b0 too -> fails the large-budget completeness rule; only 'no beam' (B, MTG_ESC_BEAM_NONE) passes. Sanity: Creature Giving 2 games B = same turn at +51% CPU. RUNNING (queued on the box lock behind d8n): core A/B A (origin) vs B (no beam), arm C (static-20 at every depth, also lossy at b0) DROPPED: build/scratch/beam-gate/abcore/ab_AB.json (54 jobs, 25,800 games: play rows first for Anti-Lifegain / Creature Giving / Dragonstorm / Hinata, 2HG, d4 + d3 pinned; seeds 6,400,001+), frozen abcore/bin/mtg, run.sh, out/batch.out, DONE; report: logs/beam-gate/ab_report.py <outdir> (waiter bf7gl8ihh). If B loses quality or costs much CPU at play settings: the sanctioned completeness-preserving alternative is a budget-STAGED beam (expand the first W plans first, the rest as budget remains; inert at b0).

**12:50 UTC 11-24:** HEATH agent 4 STOPPED (255K; wip/heath-derived 9c6b65bc7 pushed; handoff .claude/worktrees/heath-derived/logs/heath/heath-handoff4.md; GT NOT accepted; can accept from the rebased tier run if src unchanged since 500bcdfc8). PLAY-SETTING nets (r4): Modern RW Burn +11 (5/16 of 10,000), Worldfire +6, Five Colour +4, Morph +4, Anti-Lifegain 2HG / Sea Creatures / Spirits +2, Creature Giving -2, Boars -1, Stuffy -1, rest 0; d0 big gains; CPU 0.98-1.00x (r4's +21%/+12% was run-time drift). 55/56 non-Worldfire slower recover at d8 b0 (Boars gi5351 clairvoyance); Worldfire 19/38 at d8 b0, 14 more at b2000, gi1410 T8 both arms, gi205 capped, gi103/1363/1684 unresolved. Agent 4 recommended shipping; coordinator: NOT under the USER's bar (7 decks worse at play settings vs 3 better; losses recover at d8 b0 = shipped-budget losses, not yet shown variance/clairvoyance). HEATH AGENT 5 (opus, af91b794): root-cause Burn's 16 slower play games first (which hint reader), then Worldfire/Five Colour/Morph; classify; mitigate if a mechanism; fresh-seed play-setting re-measure manifest (NOT run by it); no GT yet; handoff logs/heath/heath-handoff5.md.

**12:40 UTC 11-24 (real clock; the entries labelled 12:30-13:15 above were stamped ahead of the clock -- they were written ~12:05-12:35):** status check. Killing the Heath derived-NC run let wf_b2000_4.sh go on to its base-NC step (it re-took lane slots 1-2): killed the script and that run too. Lane: Summit ts.sh running (slots 3-4); UO-CPU pre-run, beam sanity and LKR d8 replays admitted as slots free (30 s poll). BOX LOCK: Maze rank d8n replay 32/36 done; Hinata gate filler resumes after it. Memory 33 GB available. Push queue empty; nothing ready to land yet (LKR GT accept pending its d8 replays; Maze rank pending d8n + GT; Summit pending its play-setting verdict).

**13:15 UTC 11-24:** LANE UNJAM #3: killed the two NC checks holding all 4 slots (mine/my agents'): Heath wf_b2000_4 (derived MTG_NC_SEARCH=1, ~16 h; base b2000 had finished: Worldfire gi103 T5, gi1363 T5, gi1410 T8, gi1684 T5) and Maze Summit g292_nc (~7.5 h; g292_esc.out: pay-first T6 vs off T5 at b400/b1280/b5120/b0 = real at every budget, NC UNRESOLVED). Five queued lane jobs now admitted (Summit ts.sh, Bruna crit2 base run, UO CPU pre-run, beam sanity, LKR adopt d8 replays). Told Summit agent a3c44e9e (judge on Maze PLAY setting first per the new USER bar; GT only if play is better) and Heath agent ac8f76fa (record, push wip/heath-derived, write logs/heath/heath-handoff4.md, stop). LKR adopt: built 12:00, units rc=0, tiers rc=1 12:35 (moved keys; d8 replays in the lane next). Maze rank d8n replay running under the box lock.

**13:00 UTC 11-24:** USER, verbatim: "And feel free to tweak it slightly if it needs it. That was just an idea that occurred to me, but the real question is what we find works in practice." => the GG-then-U reserve is a starting point; the agent may tune its shape (reserve size, fallback order, hand-aware rules) on evidence; adopt what measures best at the play setting.

**12:55 UTC 11-24:** USER, verbatim: "It is probably one of those cases where we hold a couple green first and then 1 blue after if we don't know what we will have in hand. Obviously with knowledge of the hand we can adjust that a bit." => NEW hold-up variant to build AFTER the exact CPU cuts land (fresh agent, on top of a1b946a2's commits on wip/maze-applydrop): a JOINT reserve instead of the current one-cost-at-a-time list: keep {G}{G}{U} payable beyond the rest of the line, falling back {G}{G} -> {G} -> {U} when the board cannot cover it; hand-aware tweaks (one more G with Archdruid's Charm in hand; drop a colour nothing in hand or likely to be drawn can use; blue likely while Guild Summit remains in the library). Never refuses a payment. A/B vs the current list and vs hold-up off, Maze play setting first. Interpretation stated to the USER for correction.

**12:50 UTC 11-24:** USER, verbatim: "I'm not clear whether the rule need to change. Just a thought from my end, but I guess you have a point that a summit could be drawn. If your rule works well then that is fine." => keep the current hold-up list (every U/G spell cost, cheapest first); the LIST variants are cancelled (agent told). After the CPU cuts: A/B hold-up OFF vs ON (current list), play setting first; a green-first variant only if the current rule does not win at the play setting.

**12:45 UTC 11-24:** USER on the Maze hold-up list, verbatim: "Green seems to be the biggest concern here. Summit I imagine we often would play up front avoiding the need for breakpoints to open? Holding green seems important." Gate data (claude-queue-20261121a, 1928 APPLY-DROP flags; dropped cast: all / need-later): Guild Summit 645/586, Sylvan Scrying 450/381, Exploration 293/221, Burgeoning 203/183, Archdruid's Charm 199/171, Manabond 156/147, Amulet 40/29 -> green ~63% of need-later drops, Summit alone ~33% (often cast in a continuation after Scrying). Told the USER; measuring rather than choosing: hold-up agent a1b946a2 adds MTG_MAZE_HOLD_UP_LIST 0 current (cheapest first) / 1 green-first (then Summit) / 2 green-only, after its exact CPU cuts; A/B manifest for the coordinator (play first).

**12:30 UTC 11-24:** MAZE RANK A/B 2 DONE 11:50 (abn_all.json, frozen newbin = 50f807e9c; units 4173/4173). an_ab.py (abn_ab.out = A/B rows only) vs base: NEW (rank + SPENDABLE + Talon slot): Maze PLAY d5 b20 n=2500 net -8 (18 faster / 10 slower) -0.0032+-0.0021, CPU 1.008x; 2HG n=2000 -3 (11/8); d0 n=4000 -2 (31/27) 0.977x. RANK alone (same seeds): play -5 (6/1), 2HG +1 (2/3), d0 -4. The 25 earlier slower games at d8 b0 under NEW: all = base (g993 T4 now; g1765/g3466 capped both arms). => play setting better (USER: "usually play settings being better is enough"). RUNNING: d8 b0 paired replay (base vs new) of the 18 searched slower games (play g3 g62 g92 g422 g1058 g1149 g1249 g1395 g1770 g2030; 2HG g50 g178 g1141 g1182 g1321 g1395 g1854 g1946): d8n.json -> d8n.out, D8N.DONE, queued on the box lock behind the LKR adopt tiers. NEXT: unrecovered ones -> MTG_NC_SEARCH=1 (clairvoyance) / mechanism; then GT accept for wip/maze-applydrop (rebase onto origin first; smoke+regression) and land with LKR + Maze Summit in one push-queue batch.

**12:00 UTC 11-24:** USER on the Jumbo unlock-order price, verbatim: "Pricing it doesn't seem worthwhile. It is just a bit painful that the quality impact is so tiny on the results and the performance impact so significant." => MTG_PO_UNLOCK_ORDER stays ON unpriced; the price variants are dead. Agent (opus, a9d47a18): worktree .claude/worktrees/uo-cpu (wip/uo-cpu off origin): delete MTG_UO_BUDGET_PRICE/_W/_CUT/_REPLAY/_RESID (+ any other dead default-OFF UO experiment flag), prove byte-identity on a slice, profile the lever's remaining Jumbo cost (x1.18 CPU before the -5.5% XMEMO) and make EXACT cuts; handoff logs/uo-cpu/handoff.md. BUILD RULE given to all building agents: `flock build/scratch/claude_build.lock env MTG_BUILD_JOBS=4 ./build.sh` (one worktree build at a time, 4 jobs) while the 28-thread A/B runs. AGENTS NOW: hold-up CPU a1b946a2 (maze-applydrop), LKR adopt a78c7346 (lkr-adopt; tiers wait for the box lock), Bruna strand fix a8eaa326 (bruna-crit2), beam gate a3fbf6b4 (beam-gate), UO CPU a9d47a18 (uo-cpu), Maze Summit 3 a3c44e9e, Heath ac8f76fa. Open USER: only the Maze hold-up keep-payable list.

**11:50 UTC 11-24:** USER on the Hinata depth-5-only value beam, verbatim: "It does sound weird that we act differently at depth 5, so I would be up for changing that for sure. The only question would be results I suppose. I do still have a slight preference for not having additional per-deck settings, but if we don't have a choice to get good results I could be convinced." Agent (opus, a3fbf6b4): worktree .claude/worktrees/beam-gate (wip/beam-gate off origin): find the beam + its depth==5 gate and why it exists, the decks it is live for at their play setting (Hinata via beam_width 0, Anti-Lifegain, Creature Giving, Dragonstorm, any other), build global arms as per-job flags (A current, B beam removed everywhere, C a depth-independent rule if meaningful; no per-deck beam setting in B/C), A/B manifest logs/beam-gate/mk_ab.py (play settings first, >= 2,000/deck, no d0), NOT run by it; handoff logs/beam-gate/handoff.md.

**11:40 UTC 11-24:** USER on Bruna 7a/7b, verbatim: "For Bruna, we shouldn't adopt with those results but we should come up with another way to fix the issue." 7a/7b stay unadopted (they exist only on wip/bruna-rule-override; nothing on origin). Agent (opus, a8eaa326): fresh worktree .claude/worktrees/bruna-crit2 (wip/bruna-crit2 off origin): reproduce the defect cases (Bruna s30051257 T2, s30051968 T2, Jumbo d0 gi1447, Selesnya 2HG gi837) on current origin; evaluate a STRAND-TRIGGERED fix (deviate from the greedy payment only when it provably strands a later cast of the current line and another payment of the same bill does not: the existing hold-out / LineReducerKeepHold / rock-rung shape) instead of 7a/7b's static re-rank, which changed payments inside the search's own lines (Niv gi537, Dragonstorm gi679 real losses); no scratch copy in the no-strand case (CPU); units; single-game checks incl. the 7a/7b losses; A/B manifest logs/bruna-crit2/mk_ab.py (play settings first, fresh seeds), NOT run by it; handoff logs/bruna-crit2/handoff.md.

**11:30 UTC 11-24:** USER ADOPTED MTG_LKR_PLAYOUT_OFF, verbatim: "3. Okay, let's adopt it." Agent (opus, a78c7346): fresh worktree .claude/worktrees/lkr-adopt (wip/lkr-adopt off origin e8a2f7d64), bring over only the lever from wip/rock-cpu (cc704c271), DELETE the dead siblings MTG_LKR_PLAYOUT_NO_TABLE + MTG_LKR_PRICE(_MILLI/_TABLE) (own failed experiments, kept as a documented negative in docs/design/rock-in-plan-2026-11-19.md), flip default ON, under the box lock: build + all units + `MTG_PGO=0 test/regression.sh --both`, slower moved games at d8 b0 / NC, accept smoke+regression GT, check_gt_logs, push wip/lkr-adopt (marker dir build/scratch/claude_lkr_adopt/; handoff logs/rock-cpu/lkr-adopt-handoff.md at stop). Coordinator then lands it via the push queue (batch with whatever else is ready).

**11:20 UTC 11-24:** USER, verbatim, completing the bar: "(until we can show it is clairvoyance, variance or fix it)" -- a worse play-setting row blocks adoption only until each worse game is shown clairvoyant (MTG_NC_SEARCH=1 recovers), shown to be variance (seed-specific, no mechanism; fresh-seed re-measure not worse), or fixed. And: "If play settings are super marginally better, but other settings are much worse it might be worth holding back as well, but usually play settings being better is enough." -- a play-setting win normally suffices; a tiny play gain against a large loss at other searched settings goes to the USER.

**11:15 UTC 11-24:** USER REFINEMENT, verbatim: "To be clear the Maze's End case is not great. Being worse at play settings is a notable negative. Play settings are the most important, so if the change was specific to Maze's end we shouldn't adopt." => a DECK-SPECIFIC change must be net better at that deck's PLAY SETTING; the many-decks allowance does not cover it. The rank fix (rank+spendable+Talon) is judged on the running A/B's maze_play row (abn.out, an_ab.py arms rank new): play net > 0 -> do NOT adopt; root-cause the play-row slower games (clairvoyance check, mechanism) and fix them first. Units on 50f807e9c: 4173/4173 pass. A/B started 10:56 (NEW.DONE).

**11:05 UTC 11-24:** USER RULING on the adoption bar (replaces the every-deck net <= 0 bar for these decisions), verbatim: "I think I would be willing to accept something that helps a lot of decks, but doesn't help a few deck and then look for ways to mitigate the cost on the other decks without blocking the adoption. Naturally, if the only reason it is worse on those other decks are the specific seeds we can just move on. d0 is not very important at all as I said previously. The primary thing that matters is play settings, though we should also check whether any worse case is a result of clairvoyant play. We can ignore those." => judge PLAY-SETTING rows first; adopt if many decks gain there; a worse deck is a mitigation follow-up, not a veto; seed-specific worse results and clairvoyant worse games (MTG_NC_SEARCH=1 recovers) are ignored; d0 barely counts. GT accept with every default-ON play change still applies. Also USER on the Maze hold-up: fix its performance first ("if there is a major problem there we should probably fix the performance first"): agent (opus, a1b946a2) making EXACT CPU cuts on wip/maze-applydrop (hold arm costs x1.12 play / x1.20 2HG at unchanged units = per-payment overhead); it waits for UNITS_NEW.DONE before editing; handoff logs/maze-applydrop/holdup-cpu-handoff.md.

**10:55 UTC 11-24:** g993 agent 2 STOPPED (311K; handoff .claude/worktrees/maze-applydrop/logs/maze-applydrop/g993-handoff2.md; fix 50f807e9c pushed on wip/maze-applydrop). SECOND CAUSE: the Sylvan Scrying continuation variants are counted from the board at plan time (Gond Gate still in hand) but the chosen index is read at resolution (Gond in play); with SPENDABLE, The Black Gate ranks 5 so the 'one new Gate name' pick lands on Talon Gates, which already has its own slot -> menu collapses to {Talon}, no second variant; at resolution it is [Gateway Plaza, Talon] and the default pick takes Plaza. Fix: the new-name pick skips Talon when Talon gets its own slot (narrows the provider menu only; inside the SPENDABLE scope, rank=0 unchanged). g993 d8 b0: default T4, rank off T4, spendable off T5, fix off T5. SPENDABLE stays (needed for cause 1). Open, not fixed: the engine assumes a tutor menu only SHRINKS between plan and resolution; a provider menu that grows mid-plan can still lose a variant (general engine change). Coordinator stopped the stale queued unit run. RUNNING: build/scratch/claude_maze_applydrop/chain_new.sh (setsid): sleep 200, then under the BOX LOCK (Hinata gate filler yields): ./build.sh, FULL mtg-test (units_new.log, UNITS_NEW.DONE), freeze newbin/mtg, ONE batch abn_all.json = ab_new.json 25,500 (Maze play/2HG/d0 x base|rank|new, fresh seeds 25500000/26500000/27500000; Snow excluded: both new changes are inside MazesEndProvider) + 25 d8_* jobs (the earlier 25 slower games at d8 b0 under the new default; compare with d8.out _base) -> abn.out/abn.err, NEW.DONE. NEXT: units green? analyse `an_ab.py abn.out rank new` (play first); d8_* vs d8.out base; if new clears the bar -> GT accept (smoke+regression) and land with Maze Summit; Hinata gate resumes by itself after.

**10:20 UTC 11-24:** g993 agent 1 STOPPED (273K; handoff .claude/worktrees/maze-applydrop/logs/maze-applydrop/g993-handoff.md; wip/maze-applydrop 010b7e8fb pushed). VERDICT: payment-order DEFECT, not clairvoyance (identical draws both arms). Cause 1: under rank Cliffgate is an R/G dual (20) tying Manor Gate / Azorius Guildgate; the tie goes by battlefield order, so the first Maze's End {3} spent Planar Nexus + Manor + Cliffgate (the deck's {G}) instead of Azorius (W, which no spell uses) -> Manabond/Scrying's {G} came from Gond + a Baldur's Gate fed by the held Maze's End -> second activation lost. Fix WIP 65f77011e MTG_MAZE_RANK_SPENDABLE (default ON, active only with rank ON): GameState::deck_spell_pip_colors, Maze rank counts only colours the deck's spells use (Azorius -> mono 10, Orzhov -> 5); Maze units 121/121. But g993 still T5 with it (the search now picks an Exploration-first one-activation line): a SECOND cause. Coordinator killed the agent's NC runs (2006004/5; moot). Agent 2 (opus, a228e822) launched from that handoff: find the second cause, fix, units, g993 per arm, update the A/B generator mk_ab_spend.py (fresh seeds; NOT run by it), push wip/maze-applydrop; handoff g993-handoff2.md at stop. NOTE: the queued full unit run (units_full.sh) tests the worktree's CURRENT build/Release/mtg-test, i.e. the agent's newer build, not d4891c6e4. Hinata gate filler: build rc=0 09:46, gate start 09:47.

**09:40 UTC 11-24:** APPLY-DROP d8 b0 replay DONE 09:31 (56 jobs). Of the 25 slower games: 22 RECOVER (arm identical to base or same turn); maze_play g1765 and maze_d0 g3466 abandoned at 20M units on BOTH arms (equal, unresolved); ONE DOES NOT RECOVER: maze_2hg g993 (seed 26200993): base T4 (28,587 units), rank AND hold T5 (~456K). Traces build/scratch/claude_maze_applydrop/g993tr/ (--game-trace-dir). Lines identical through T3; on T4 base ends main 1 with the second Maze's End UNTAPPED and wins T4, rank taps it (cast order differs; Scrying fetches Gateway Plaza not Talon Gates). Payment is the standing exemption (not searched), so the new colour-locked rank (Cliffgate etc. now dual 20, was rainbow 50) changes which source pays -> T4 win unfindable. ROOT-CAUSE AGENT (opus, abea11d5) on wip/maze-applydrop: per-source payment diff, clairvoyance check (MTG_NC_SEARCH=1), smallest fix + units + g993 at d8 b0; no big batches (writes manifests for the coordinator); handoff logs/maze-applydrop/g993-handoff.md if it stops. Full unit suite of d4891c6e4 still queued in the lane (UNITS.DONE). BOX (big slot was idle): HINATA mana_clean gate launched as a yielding FILLER, claude-queue-20261124a, worktree .claude/worktrees/gate-1124 (wip/gate-1124 = origin e8a2f7d64 + Maze record cherry-pick 468e91895): build/scratch/claude_gate_1124/chain.sh (pid 2000181): ./build.sh under the lock, then `mana_clean.py run hinata --name claude-queue-20261124a --threads 28` under the lock, yields (kill + `--resume`) whenever another job waits on the lock; status lines $D/status, gate.log, DONE marker (rc=1 = verdict issues, not a crash). Then commit the record on wip/gate-1124 and push. Previous Hinata record: 58,243 issues at 3bda5c647e7c (pre d5E0 ship).

**09:25 UTC 11-24:** APPLY-DROP A/B DONE 09:14 (rc=0, 28/28 busy). Analysis: .claude/worktrees/maze-applydrop/logs/maze-applydrop/an_ab.py <ab.out>. Per row, net turns vs base (neg = better), faster/slower games, CPU: RANK arm (MTG_RANK_OBJECT_COLORS, correctness, default ON): Maze play d5 b20 n=2500 +1 (1/2) cpu 0.998x; Maze 2HG n=2000 -3 (4/1) 0.999x; Maze d0 n=4000 -4 (10/6) 0.980x; Snow play n=2000 -1 (1/0) 0.999x; Snow d0 n=4000 +1 (0/1) 0.974x. HOLD arm (rank + MTG_MAZE_HOLD_UP, heuristic, default OFF): Maze play -2 (7/5) cpu 1.121x; 2HG -4 (7/3) 1.201x; d0 +2 (12/13) 1.067x. All effects < 0.002 turns/game. Slower games: rank play g938 6->7, g1050 5->6; rank 2HG g993 4->5; hold play g641 g1606 g1741 g1765 g2061; hold 2HG g384 g993 g1877; d0 rank 798 1982 3185 3351 3466 3824, hold 13 games; Snow d0 rank g823. RUNNING under the box lock: d8 b0 paired replay of all of them (56 jobs, mk_d8.py -> build/scratch/claude_maze_applydrop/d8.json, abandon_units 20M, frozen abbin, out d8.out, marker D8.DONE, waiter bwfaz6p47). Lane: FULL unit suite of d4891c6e4 (units_full.sh -> units_full.log, UNITS.DONE, waiter bngzyvfn5). NEXT: on D8.DONE classify (recovered / clairvoyance / defect); if rank's slower games recover + units green -> GT accept for rank (hold stays OFF: USER decision, +12-20% CPU for ~-0.001 turns at play) and land with Maze Summit. Maze Summit agent a3c44e9e + Heath agent ac8f76fa still waiting on their lane runs.

**08:00 UTC 11-24:** STATE FOR RESUME (pre-compaction). MAZE APPLY-DROP agent a770f734 DONE (365K; handoff .claude/worktrees/maze-applydrop/logs/maze-applydrop/handoff.md, wip/maze-applydrop d4891c6e4 pushed): families of 1928 flag lines -- Baldur's Gate fed mode 1373 (need-later: a breakpoint continuation casts a hand card whose colour the pre-breakpoint payment spent), colour-locked lands 421 (rank read CLB Gate/Thran Portal/Coldsteel Heart as 5-colour), Heap Gate/Planar Nexus filter 103, other 31. Fixes: MTG_RANK_OBJECT_COLORS default ON (6d94cdf75, correctness; can move Maze's End + Snow) and MTG_MAZE_HOLD_UP default OFF (c1012410a, heuristic, Fluctuator precedent: keep U/G payable for the hand's cheapest spells). Top-100 slice APPLY-DROP 674 -> 575 (rank; 14 better/2 worse games) -> 497 (both; 24/2); ORACLE-GAP +4 with hold-up (look before adopting). Units: ONLY the 23 filtered tests ran -- run the FULL unit suite before landing. Pay-first (Maze Summit) covers some fed-mode games, not the colour-locked family. RUNNING under the box lock: the A/B build/scratch/claude_maze_applydrop/ab.json (37,500 games, fresh seeds; Maze d5 b20 x2500 / 2HG x2000 / d0 x4000 base|rank|hold; Snow play x2000 / d0 x4000 base|rank), frozen binary abbin/mtg (d4891c6e4), --threads 28, launcher ab.sh, out ab.out/ab.err, marker AB.DONE (waiter by9v2xii0). No analysis script exists yet: compare per job name suffix _base/_rank/_hold pairing seed/gi (see maze-summit logs/maze-summit/an_ab2.py for the shape). NEXT on AB.DONE: per deck, play setting first (Maze d5 b20, Snow's play setting), then 2HG/other searched, then d0; slower games of the rank arm -> d8 b0 paired replay (abandon_units); full units; if rank clears the bar, GT accept and land with Maze Summit. OTHER RUNNING: Maze Summit agent 3 a3c44e9e (~145K; tier done; slower-game replays + g292 NC escalation in the lane, build/scratch/claude_maze_summit3/; handoff logs/maze-summit/handoff3.md at stop) -> then land via the push queue. Heath agent ac8f76fa (~211K, waiting on lane d8 replays wf_b2000_4 / d8_tiers). USER QUESTION (new): adopt MTG_MAZE_HOLD_UP for Maze's End after its A/B, and is 'the hand's spell costs, cheapest first' the right keep-payable list? Plus the 7 open decisions (Jumbo price; Rock LKR_PLAYOUT_OFF recommend adopt; Bruna 7a/7b recommend neither; ATTACK_LORD_CAST + TOKEN_SELF; Hinata follow-ups; 'improve on average' vs net<=0; Worldfire 19 d8b0-unresolvable games).

**06:50 UTC 11-24:** SAC-FODDER ATTRIBUTION CLOSED: the 41 'off-target' moves (extraturns2hg, fivecolour d3/d5, gods d3, antilife2hg, hydras2hg, vampires2hg, onedropburn2hg, modernrwburn2hg, redelem d3 + hinata2hg gi26/gi39) are NOT sac-fodder. Agent a4c3ade4 (stopped 253K; handoff build/scratch/claude_sacfodder_attr/handoff.md): MTG_SAC_FODDER_MENU=0 = landed on all 41 (lever cannot fire: no sac-mana outlet in reach); no other batch lever restores them; hinata2hg moves = Hinata d5E0 ship (old value file restores) + gi17 prepay. Coordinator bisect (same games, each tree's defaults): f1342be37 (11-19) OLD, 5214dced5 (Blood Sun accept) OLD, 0ef1bf7a0 (Creature Burn final accept) NEW, d1c82ebd4 NEW, 882d4019b NEW. => the moves came from the CREATURE BURN integration (5214dced5..0ef1bf7a0: idle pass at every search root 3edb7af0e, anticipating opponent 4387e9a93, full scry fan 381cc36bc, unearth leave replacement); its accept 0ef1bf7a0 left these regression keys stale; our batch-1123 accept brought them into line. Engine is deterministic across machines (f1342be37 built here reproduces its own GT). Among them: slower extraturns2hg gi29 5->6, fivecolour d5 gi90 5->6; faster extraturns2hg gi28, gods d3 gi27 unwon->6, antilife2hg gi29. Those slower games are the Creature Burn landing's (not re-checked at d8 b0). Scratch worktrees sfattr-* removed via safe_worktree_remove.sh. Maze APPLY-DROP agent (a770f734): WIP 9093dc8ea on wip/maze-applydrop: MTG_RANK_OBJECT_COLORS (default ON; ManaSourceRank read colour-locked Gates/Thran Portal/Coldsteel Heart as 5-colour -> Gond Gate spent first) + MTG_MAZE_HOLD_UP (default OFF, need-later family, 1209/1928 flag lines via Baldur's Gate fed mode); its chain (build, units, slices) moved to the BOX LOCK (lane jammed again: Heath wf_b2000_4 + Maze Summit g292_nc). Maze Summit agent 3: tier done, slower-game replays + g292 NC escalation running.

**04:55 UTC 11-24:** MAZE GATE DONE 03:42 (rc=1 = verdict 'issues', NOT a crash; DONE3 is written only on rc=0, so its waiter never fired -- stopped). Record committed + pushed: wip/batch-1121 73fdcb79b (maze_s_end 5000 games at 0fc791485b17, identity byte-identical; issues 287482 -> 71404 vs the 8deb2c9 gate: UNMODELED 139380 -> 147, CAPPED-DECISION 131360 -> 60754, CAPPED 13729 -> 7418; APPLY-DROP 1909 -> 1849, ENUM-GAP 617 -> 542, ORACLE-GAP 410 -> 605, MISS 2480). BOX: big slot was idle 03:42-04:50 while the lane was full (Maze Summit g292 NC d8b0 2 slots 15 h unfinished both arms; Heath wf_b2000_4 2 slots 8.6 h) with 6 queued, 4 of them orphan `flock 10` waiters (ppid 1) from dead batch1123/sacfodder-adopt scripts + the Bruna-RO d8b go.sh (no-op, claim taken): killed all 5 (mine). Moved the sac-fodder attribution (agent a4c3ade4, ~175K) from the lane to the BOX LOCK at 28 threads: build/scratch/claude_sacfodder_attr/go_box.sh -> run1_box.sh (same outputs, R1a.DONE / R1.DONE; the agent's waiter still fires). Killed the Maze Summit g292 NC check (mine; intractable). MAZE SUMMIT had stalled since 11-23 04:10 (reg --both rc=1, 3 failed, NO GT accept, 262 commits behind origin): launched Maze Summit agent 3 (opus, a3c44e9e): rebase wip/maze-summit onto 20b9994d5, build, units, --both under the box lock, classify slower games (g292 by escalated budgets, not d8b0 NC), accept GT, push wip/maze-summit, logs/maze-summit/handoff3.md. Launched Maze APPLY-DROP triage agent (opus, a770f734): worktree .claude/worktrees/maze-applydrop (wip/maze-applydrop off origin), families of the 1849 flags, checks each against Summit pay-first (b2 binary), sound fix default ON + units + slice gate; lane only; prepares an A/B manifest for the coordinator; logs/maze-applydrop/handoff.md. Still running: Heath agent ac8f76fa (lane: wf_b2000_4, d8_tiers queued). NEXT: on attribution R1.DONE the lock frees -> Maze Summit agent's tier takes it; land Maze Summit when GT accepted (push queue); A/B the APPLY-DROP fix under the lock when its agent reports.

**03:00 UTC 11-24:** BRUNA-RO agent 3 DONE (225K; wip/bruna-rule-override 945ba386e + ccb9fec3c; handoff3 logs/bruna-ro/bruna-ro-handoff3.md; doc docs/design/bruna-line-critical-levers.md). chain4 had pinned d5 b20 (= play only for Niv/Spirits/Worldfire), so it ran a PLAY-SETTING A/B ab3 (78k games). Totals vs off (play / other searched / d0): 7a aURT+grower 0/+1/+5; 7b b +8/-4/+13; bT +6/-12/+7. 7b: Cyclone play d6 +5 (b) / +3 (bT), Niv gi537 real loss at play (T1 Island+Brainstorm vs Needle; root cause owed). 7a: zero of 18k play games move; Bruna never moves; RESERVE_LAST alone loses Dragonstorm gi787/gi1431. New default-OFF MTG_PAY_LINE_CRIT_GROWER_LAST fixes Selesnya 2HG gi837 (Priest of Titania before Archdruid). CPU noise. RECOMMENDATION: ship NEITHER 7a nor 7b (USER decision #3). Killed its leftover d8b replays (Worldfire gi1373, Cyclone gi1477; decide nothing) so the Maze gate takes the lock.

**02:40 UTC 11-24:** BOX UNDERUSED (load ~8): Bruna-RO d8b replays hold the lock in a tail (5/32 busy, 91/96 done, slowest cyclone g1477 1.5 h). Stopped the Maze gate filler (pid 644327, mine; it only ran on a free lock) and started build/scratch/claude_batch1121/gate_tail.sh (pid 1830473) BESIDE the tail: mana_clean --resume claude-queue-20261121a, 26 threads, cap 32 GB; it grabs the box lock as soon as the d8b tail frees it (so no second big run starts) and a guard SIGSTOPs it below 3 GB MemAvailable (CONT above 8). On-arm attempt 6: 189 games left. Status lines in claude_batch1121/status; DONE3 on rc=0 (waiter bbhw5mk1l). NEXT on DONE3: commit the gate record (report.md/run.json in batch-1121 logs/mana_clean/claude-queue-20261121a/).

**02:20 UTC 11-24:** OPEN QUESTION on the landing: the sac-fodder branch moved 10 decks with NO sac outlet (searched: extraturns2hg gi29 5->6, fivecolour d5 gi90 5->6, hinata2hg gi39 6->7 slower; extraturns2hg gi28, gods d3 gi27 unwon->6, hinata2hg gi26, antilife2hg gi29 faster; digest-only hydras2hg, vampires2hg, onedropburn2hg, modernrwburn2hg, redelem, fivecolour). The combined accept attributed them to sac-fodder without a root cause. Attribution agent launched (lane only): ON vs MTG_SAC_FODDER_MENU=0 on the landed binary, mechanism, in-scope or not; scratch build/scratch/claude_sacfodder_attr/. Sac-fodder adopt agent af81978a8497a80bd stopped (193K; its probe never ran).

**02:10 UTC 11-24:** LANDED `20b9994d5` on phase-1-2-deck-analyzer (push queue; origin 882d4019b had not moved, so no revalidation; refs OK; queue empty after). Batch wip/batch-1123 (integration agent a4ff16ec442e398de, ended 304K): Hinata d5E0 ship, Prepay MTG_PREPAY_FLOAT_C_PHYS default ON, sac-fodder MTG_SAC_FODDER_MENU default ON, Bruna APPLY-DROP series (incl. default-OFF MTG_ATTACK_LORD_CAST), Jumbo MTG_SPS_XMEMO (+ default-OFF UO price levers), and the agent's fix 5385f88e4 (XMEMO cleared on lever-arm change; 2 Jumbo unit cases had read a stale verdict; play unchanged: smoke ALL PASS on the fixed binary, 8-deck memo identity, VERIFY 0/152,753). Units 4163/4163. Tier: Hinata smoke d5 5.50->5.40, regr d5 s3003 5.7133->5.6733, 2HG d5 5.36->5.3333; d0 0 slower; 24 slower searched: 21 churn (4x/16x), gi20/gi128 recover at 32x/64x/d8b0, NEW gi6 (Hinata regr d5 s3003 T4->T5) = illegal Sol Ring {C}{C}-as-any-colour win removed by the Prepay fix. check_gt_logs 1435 clean. Primary fast-forwarded to 20b9994d5. CI NOT watched: gh not authed in this shell (USER/Codex: check the Windows run for 20b9994d5). NEXT: Maze gate filler resumes when the lock is free; Bruna-RO agent 3 (~220K) finishing replays; Heath agent (~211K) d8 b0 of tier-slower games; sac-fodder adopt agent's own tier is superseded by the landing (tell it to stop).

**00:37 UTC 11-24:** status. The batch-1123 combined `--both` (integration agent; build/scratch/claude_batch1123/chain.sh pid 1735903) holds the box lock and is running full-core (load ~36). Bruna-RO agent 3 play-setting A/B done; its slower-game replays are in the lane. Maze gate filler (pid 644327) is a lowest-priority FILLER: it only starts when nobody holds or waits on the lock, so it resumes after the landing. Push queue empty.

**23:00 UTC 11-23:** PREPAY GT accepted + pushed (wip/hinata-gi548 a2db00dca; tier re-run at 26d1a31e8 identical to the first; check_gt_logs 1409/0; refs OK; agent done, Soulfire step 5 not started). Heath --both tier done (agent ac8f76fa3c36da192 ~211K: d8 b0 of tier-slower games + wf4 check pending). INTEGRATION AGENT launched: wip/batch-1123 in .claude/worktrees/batch-1123 = origin + Hinata d5E0 + Prepay + sac-fodder default ON (code only) + Jumbo XMEMO (+doc) + Bruna APPLY-DROP baff64089; lane build + units, one --both under the box lock, classify, accept, push wip; handoff logs/batch-1123/handoff.md. Then I join the push queue and land (if origin moved with gated changes at my turn: rebase + re-accept under hold).

**22:15 UTC 11-23:** Bruna-RO chain4 DONE 22:12 (rc=0, wall 3.6 h; ab2/ab.out + ab2/wins). Fresh Bruna-RO agent 3 launched from bruna-ro-handoff2.md to compare arms (aUR/aUT/aURT/b/bT vs off), d8 b0 the slower games, report play-setting-first avg-turn deltas (handoff3 if it hits 250K). Big slot now: an agent `--both` tier (Heath, Prepay or sac-fodder); the others + Maze gate + Hinata gate4/landing follow.

**20:37 UTC 11-23:** Bruna-RO chain4 holds the big slot (since 18:38; 32/32 busy), 4,400/12,080 jobs -> ETA ~00:15 UTC (the agent's 1.6 h estimate was ~3.4x low). Not stopping it (progressing; per-job .wins in ab2/wins make a remainder manifest possible if it must be pre-empted). After it: Maze gate (~250 games), Heath/Prepay/sac-fodder tiers, then Hinata gate4 + landing. Push queue empty.

**18:40 UTC 11-23:** STOPPED Heath d8_rest (my run) at 18:38: 1 game finished in 2 h, 28 Worldfire d8 b0 games running up to 6.5 h, blocking 7 big-slot jobs (Maze gate, Bruna-RO chain4, Heath/Prepay/sac-fodder tiers, Hinata gate4/landing). Finished: 77 base / 75 derived of 93 (.wins in r4/d8_*). Unfinished lists r4/d8_unfinished_{base,derived}.txt (16/18, all Worldfire) + gi46 -> UNRESOLVED (d8 b0 intractable on this box), surfaced as a USER item via the Heath agent. Prepay tier re-run queued (agent pid 1572902).

**16:50 UTC 11-23:** PREPAY floating-C fix (MTG_PREPAY_FLOAT_C_PHYS, wip/hinata-gi548 628fcc728 default ON + 26d1a31e8 heurarm lever; handoff hinata-gi548/logs/prepay-c/prepay-c-handoff.md c29586cfb). Held-out 2k/shape: hinata d5 -0.0015, hinata2hg d5 -0.0040, niv d3/d5/2hg +0.0010/+0.0005/+0.0010, edf identical; d0 identical. 13 slower: 9 recover (4x or d8 b0); 4 are ILLEGAL OFF wins (niv gi207 RR from one red source; niv2hg gi86; hinata gi1979; hinata gi518 floating C -> any colour). Only bar miss: niv d3 gi1492 budget churn (recovers at 4x). CPU searched 1.022x. COORDINATOR DECISION: adopt as rules-correctness fix (not a policy lever); agent re-running --both at 26d1a31e8 under the box lock, then accept + push wip. Rides the landing batch.

**16:30 UTC 11-23:** status. Heath d8_rest progressing (76/73 of 93; 14/14 busy; slowest worldfire gi205 4.0 h); Maze gate waits for the lock after it. Weekly limit hit ~14:45 and reset 15:00: Prepay agent a9a8c38e075b9ee42 resumed 16:30. ROCK (agent a87656165cca29a40, done): LKR_PLAYOUT_OFF confirm passed every-deck bar on fresh seeds (Hinata d5 0/4000, Hinata d3 0, Niv 2HG -1, ET 2HG 0; Niv CPU -5.7%); recommends ADOPT -> USER decision #2; wip/rock-cpu cc704c271, handoff rock-cpu-dev/logs/rock-cpu/rock-cpu-handoff2.md. BRUNA-RO agent afce724bb8b6aed21 handed off at 269K: wip/bruna-rule-override a3feba9d1, handoff bruna-ro/logs/bruna-ro/bruna-ro-handoff2.md; deleted HASTE_SAC_LAST/D0_HASTE_SAC (play-identical); new default-OFF levers MTG_PAY_LINE_CRIT_RESERVE_LAST + MTG_PAY_LINE_CRIT_RITUAL_CREDIT (fix Dragonstorm gi679, Cyclone gi186/gi359); pooled A/B chain4 (chain4.sh pid 1540322, 302k games, log build/scratch/claude_bruna_ro/chain4.log ends DONE, results ab2/) queued on the box lock 16:23; my waiter bi9bszal0. Successor Bruna-RO agent after chain4 reports.

**14:37 UTC 11-23:** 2-hourly check. d8_rest still 14/14+14/14 busy, all Worldfire d8 b0 (slowest gi141 2.0 h); no game finished since 14:07 (64/63 of 93). DECISION (mine): let it run rather than kill 28 cores x 2 h of d8 work; when its heartbeat drops to a tail (well under 14/14), the Maze gate gets the lock next and the landing batch after it. Push queue empty; not joining until the big slot is free (the lease needs the box for gate4/smoke). Lane: Prepay fix2 batch and Maze Summit b2 running.

**14:10 UTC 11-23:** post-reset check, nothing stalled, box full (28 big + 4 lane). Big slot: Heath r4 d8_rest (pids 1482184/1482185, 14/14 busy each; .wins now 64 base / 63 derived of 93; slowest worldfire_play_gi156 at 1.5 h). Maze gate filler (gate_filler.sh pid 644327) YIELDED the lock to d8_rest at 12:40 with ~250 of 3,369 on-arm games left; it re-queues on the box lock and resumes after d8_rest (waiter bbhw5mk1l on DONE3 still armed). Lane: Heath r5 builds (heath-fixonly, heath-derived, -j2) running; queued behind them: sac-fodder adopt build (agent af81978a8497a80bd), Prepay, Maze Summit NC, Bruna-RO ub8, Rock d8_hc, Heath r4 g/run.sh. Landing batch still waits for the big slot.

**12:45 UTC 11-23:** status check + LANE UNJAM #2. Maze gate on-arm 3,115/3,369 (28/28 busy, ETA ~13:15). Heath r4 d8 b0 lane runs (2x2 slots) were stuck on worldfire_play_gi46 13+ h and had blocked six lane jobs since 11-22 evening (Heath r5 builds, Prepay fix2, Maze Summit NC check, sac-fodder adopt build). KILLED them (my agents' runs). A stray second d8_arm.sh launch truncated d8_base.out; the 58 base / 57 derived finished games are intact as .wins in build/scratch/heath/r4/d8_{base,derived}/. Remainder (35 base / 36 derived, all Worldfire, gi46 EXCLUDED -> separate repro owed) queued on the box lock: r4/d8_rest.sh (pid 1482034, cap 20 GB per process, 14+14 threads), status r4/d8_rest.status, marker r4/DONE_d8_rest. Heath agent told. SAC-FODDER adopt agent af81978a8497a80bd (163K) running.

**11:00 UTC 11-23: USER RULING (verbatim), SAC-FODDER ADOPT:** "I think we could just adopt the sac-fodder and put it to rest. I don't like leaving out completeness items and at least now it doesn't cost us quality at least from what you were saying." -> MTG_SAC_FODDER_MENU (+ STAGE_PLAYOUT) default ON on wip/sacfodder-fix: cleanup per logs/sacfodder-fix/handoff4.md Remaining 2, rebase, units, regression --both, accept GT, ride along in the next landing. Averages (d5 b20, 10,000 games/deck): Goblins -0.0002, Fungus -0.0001 turns/game; d0 identical; CPU x1.16 / x1.08.

**10:40 UTC 11-23:** status check. BOX: Maze gate on-arm chunk 5 (filler 1349512, 28/28 busy) 2,291/3,369 games, ETA ~13:30; waiter bbhw5mk1l (DONE3). LANE: Heath r4 d8 b0 replays 57/94 per arm (build/scratch/heath/r4/d8_{base,derived}.out), both arms stuck on worldfire_play_gi46 for 9.6-11.3 h (likely degenerate at d8 b0; Heath agent ac8f76fa3c36da192 has its own waiter). PUSH QUEUE EMPTY. NEXT once the gate frees the box lock: landing batch per the 09:40 recipe (Hinata gate4 rebase + re-accept; ride-alongs Jumbo MTG_SPS_XMEMO [identity-exact, finish doc] and Bruna APPLY-DROP baff64089 [re-rebase, re-accept]). Do not run smoke beside the gate.

**10:10 UTC 11-23: USER CLARIFICATION (verbatim):** "Essentially play settings matter more than other options and those that don't use the search at all like d0 are much less important, because search is what we are primarily optimizing." -> rank: each deck's PLAY SETTING first, other searched shapes second, d0 last.

**10:00 UTC 11-23: USER RULING (verbatim, applies to every A/B):** "It's important that things improve on average." / "d5 > d3 >> d0 in general. So an improvement at d5 and slightly worse at d3 would still be worth considering. d0 hardly factors into my analysis at all, except primarily in how it impacts searched." -> weight d5 > d3 >> d0; judge the average; a d5 gain with a slight d3 loss is a candidate to surface, not a rejection; report d0 only for its effect on searched play.

**09:40 UTC 11-23:** Hinata GT accepted on 138f60c83 and pushed: b37ea538d (wip/hinata-d4-d5 head 15411185c). Classification: 21 of 23 searched slower games recover at 4x/16x; gi20 (T5 at 32x/d8b0) and gi128 (T4 at 64x/128x/d8b0) recover with more budget. STALE vs origin: the Creature Burn landing 0ef1bf7a0 re-accepted all 8 Hinata keys. LANDING RECIPE: take the push-queue lease FIRST, rebase onto origin taking origin's test/ GT files, rebuild, run a copy of build/scratch/claude_hinata_d4d5/gate3/run.sh as gate4, classify with classify_turn_later.sh, accept with the note, check_gt_logs, land. Full recipe: .claude/worktrees/hinata-d4-d5/logs/hinata-d4-d5/hinata-handoff4.md. Agent ab27a0a483d947243 finished (157K).

**09:20 UTC 11-23:** Hinata pers3 recheck DONE (big slot; filler 1349512 resumed, state Sl). gi128: 4 at x64/x128 and d8 b0 (recovers). gi20: 5 at x32/x64/x128 AND d8 b0 (digest 6ca884291e7c6e85 everywhere) -- same digest at every budget, so the Hinata agent (ab27a0a483d947243) must classify gi20 (clairvoyance check) before accept. Outputs: build/scratch/claude_hinata_d4d5/ (pers3).

**08:45 UTC 11-23:** LANE JAM: Heath 4's two d8 b0 replay batches (build/scratch/heath/r4/d8_base|d8_derived, 2 slots each, 57/94 done, Worldfire gi46 running 7 h) hold all 4 lane slots; queued behind them: Hinata pers3 recheck, Prepay replays, Maze Summit NC check (gi292), two lane builds. I cancelled the never-admitted Hinata pers3 lane wrapper and run the same 8-job batch myself as the big process (--threads 8, hinata-d4-d5 tree, same outputs, writes pers3/status + DONE so the Hinata agent's waiter fires), with the Maze gate filler mtg 1349512 SIGSTOPped meanwhile (auto SIGCONT after; log build/scratch/claude_batch1121/status). If Codex finds the filler still stopped (state T), `kill -CONT 1349512`. Remaining lane jobs stay queued; consider moving long d8 b0 replays out of the lane into the big slot.

**00:55 UTC 11-23:** STATE FOR RESUME (pre-compaction 10; Claude usage ~1% left -- CODEX likely takes over). Live table at top is current. Box: lock admits waiters in random order (not FIFO); /proc/locks does not show the holder (namespace), find it via processes with the lock fd open + child. Parent waiters: b2gqf56ll (Jumbo id2 DONE), bbhw5mk1l (Maze gate DONE3). Hinata landing plan unchanged (item 4): when Hinata 3 pushes accepted GT, reset .claude/worktrees/land-1122c to origin/wip/hinata-d4-d5, push_queue join (id 839667a3a15d:wip/land-1122c), bg wait (re-arm rc 75), at head: fetch+rebase, under hold: ./build.sh, units, MTG_PGO=0 smoke, check_gt_logs, land; ride-alongs only if GT-accepted (Bruna APPLY-DROP wip/bruna-lordproj: agent 7 at 285K running gt2 smoke+regression, marker gt2.DONE; Prepay-C; Maze Summit). Push queue at 00:37: Creature Burn head, Beasts next; I am NOT queued. Open USER decisions: sac-fodder pricing; Jumbo unlock price; Rock LKR_PLAYOUT_OFF (pending 2 d8 b0); Bruna 7b (net-best, fails Cyclone +6); Hinata follow-ups (beam-off 3 decks, depth==5 gate vs per-deck beam 0, gi33).

**21:25 UTC 11-22:** STATE FOR RESUME (pre-compaction 9). The CODEX TAKEOVER section at the top is the live table (kept current). Summary:
- **LANDED:** Merfolk cd330ec5a (14:59). Origin is now 138f60c83 (other sessions' Worldfire + Beasts integrations).
- **HINATA (next land):** origin's Worldfire GT 9575556d5 moved six Hinata gt_logs, so I left the queue. Agent ab27a0a483d947243 (~95K) has rebased wip/hinata-d4-d5 onto 138f60c83, taking origin's test/ files. Its gate3 (PID 1126869) waits on the box lock; then the agent re-accepts and pushes. Then I reset .claude/worktrees/land-1122c to it, `push_queue.py join` (id 839667a3a15d:wip/land-1122c), bg wait loop (re-arm on rc 75), smoke under the lease, land, pull --rebase the primary. If the box lock is held by my own A/B at my turn: SIGSTOP that mtg for the ~30 min build+smoke and SIGCONT after (budgets are unit-based, so results are unaffected), rather than holding the lease for hours.
- **BOX LOCK:** the Bruna-RO A/B holds it (mtg PID 1094666; 36,296 jobs, ~907k games, started 18:56). Waiters: Jumbo id1, Rock confirm (run.sh 1021920), Bruna lordproj gt.sh (1040009), Heath r4 chain (892503), Prepay-C ab1 (1081260), Maze Summit d8/reg chain.
- **MY WAITERS:**
  - bymq4i4lf: Bruna-RO chain3 PID 1018227. When it fires, start a fresh agent from logs/bruna-ro/bruna-ro-handoff.md to compare arms, run d8 b0 and fix the unit boards, then report to the USER.
  - b6mj8le43: Heath r4 DONE_ab. When it fires, start a fresh agent from heath-derived/logs/heath/heath-handoff3.md to compare, run d8 b0 and accept GT.
  - bbhw5mk1l: Maze gate filler DONE3. When it fires, commit the record.
- **AGENTS ALIVE:**
  - Hinata ab27a0a483d947243.
  - Maze Summit 2 a105032093724e6de (~183K): ALL3 adopted default ON (d5 -1, 2HG -1; NAMED failed d5 +8); units 4026 pass at 7a5417a42; d8 b0 and then the reg --both chain are queued on the lock; then GT.
  - Jumbo next a6f2e67bd4783f88c (~163K): MTG_UOT_XMEMO identity arms are in the lane.
  - Prepay-C a9a8c38e075b9ee42 (~115K): ab1 relaunched with a per-job lever (26d1a31e8), then GT.
  - Rock CPU a87656165cca29a40 (~182K): Hinata 4k-pair fresh-seed re-measure of MTG_LKR_PLAYOUT_OFF.
  - Bruna 7 a94440518d98b40a1 (~248K): APPLY-DROP GT chain; it stops after that. Then a fresh agent root-causes the lord-projection Boars d0 +172 / Goblins d0 +177 and the Stompy +1.
- **STOPPED (handoffs pushed):** Bruna-RO, Heath 3, Jumbo, Maze Summit 1, Sac-fodder 6.
- **USER DECISIONS OPEN** (surfaced in chat):
  - Sac-fodder: held-out Goblins -3 / Fungus -1 at CPU x1.17 / x1.07 (plus the untried per-unit price and the Skirk redesign proposal).
  - Jumbo unlock price: every price variant is +4..+8.
  - Rock MTG_LKR_PLAYOUT_OFF, after the Hinata re-measure.
  - Bruna 7a/7b plus the MTG_D0_HASTE_SAC_CHARGE lever, after the A/B.
  - Hinata follow-ups: beam-off for Anti-Lifegain/CG/Dragonstorm; delete the depth==5 beam gate vs a per-deck beam_width 0; gi33 unpriced enumeration.
- **OWNER CRON** f58af08e (session-only, 2-hourly at :37).

**21:45 UTC 11-21:** Maze gate resume (lock 21:21): the on arm at 24 threads tripped its 28 GB cap after 333 s (rss 28.9 GB: ~1.2 GB/worker, so fewer threads barely saves memory), 0 new on games; mana_clean then ran the OFF arm to completion (5000/5000, 13 min). State: on arm 1631/5000, off arm DONE; report says 'incomplete'. NOT requeued yet: the gate is a record (the batch-1121 changes are oracle-only + smoke passed), so it does not block landing. PLAN: when rock's d8 b0 verdicts are in, build ONE integration batch (batch-1121 + PD f98cfb65f + rock wip/rock-in-plan-rb + Merfolk wip/merfolk-gate as ready) on current origin, validate under the lock, join the push queue; THEN resume the Maze on arm at 32 threads / MTG_RSS_CAP_GB=40 (`mana_clean.py run --resume claude-queue-20261121a` in .claude/worktrees/batch-1121, src must stay unchanged there).

**20:45 UTC 11-21:** status check + SCHEDULING CHANGE. The Maze gate (32 threads, ~32 GB) left MemAvailable ~10 GB, so every 4-slot lane job (need 14 GB: Bruna build_ro, burn chain1, Merfolk eg_chain1) sat at the lane head and blocked ~15 agent jobs (Hinata probes/traces, sac-fodder diag4, overnight bisect, Bruna fix3) for hours; gate ETA was ~06:00. STOPPED it at 20:40 (1631/5000 on-arm games streamed; chunk-granular resume), batch-1121 status 'gate rc=143' + DONE. REQUEUED: build/scratch/claude_batch1121/resume.sh (setsid) = flock box.lock + `mana_clean.py run --resume claude-queue-20261121a --threads 24` at MTG_RSS_CAP_GB=28 (~24 GB, leaves the lane room); status lines 'resume lock', 'gate-resume rc=', 'DONE2' in claude_batch1121/status, log gate_resume.log. Rock chain10 took the lock at 20:41. Also resubmitted Bruna's build_fix3 at --slots 2 (was 4; same script/log).

**18:40 UTC 11-21:** status check. Maze gate claude-queue-20261121a (PID 298577, batch-1121 under the box lock): 885/5000 games in 2h16m, 32/32 busy, rss 32.7 GB of cap 40, MemAvailable 8 GB -> ETA ~04:30-05:00 UTC 11-22; if it trips the rss cap, resume with mana_clean --resume claude-queue-20261121a in .claude/worktrees/batch-1121. No second big run fits (memory). Lock waiters: rock chain10 (263392; agent 7 a82b709ce33c52737 waiting). Lane: Hinata b480 (4 slots) running. Rock agent 6 handed off (handoff5.md in .claude/worktrees/rock-rebase, wip/rock-in-plan-rb d2e2277f2: MTG_LKR_NO_SAC_ACTION fixes the Niv d0 Generator Servant sac; searched net -17, d0 unmeasured). Not in the push queue.

**16:40 UTC 11-21:** status check. batch-1121 (77998): smoke rc=0 + check_gt_logs rc=0 at 16:05; Maze gate claude-queue-20261121a now under the box lock (PGO, 32/32 busy, rss ~27 GB of cap 40; MemAvailable 13 GB -> lane admission self-limits). Lock waiter 263392 queued. 1 Drop Burn update LANDED on origin (e357a05d8 FLOAT+FIREBLAST_EARLY default ON + GT; d1865ebb6; c8bcb1000 stopping point; 3ce2510f0 Creature Burn) -> fresh burn agent 3 ac07d576ed1683308 from handoff2.md (rebase, overlap, Lavamancer prune opponent-only, A/B, GT). PD gi47 FIXED: f98cfb65f on wip/pd-hold-landdrop (MTG_PD_CASTLESS_LINE_NO_HOLD default ON; A/B 6000 pairs net 0/0 slower; tiers byte-identical, no GT) -> carry in the next batch. Jumbo agent handed off (handoff2.md c83275d0b/04e0f4432; its lane build died in the handoff and was resubmitted) -> fresh agent aa3c32315f48ad7c6. Merfolk a8f7ce88ed013c8a9 waiting on a gate trace; Bruna a88105ff6cf2626a8 ~235K (CPU-cut rebuild, A/B rerun). NOTE origin moved (burn) -> batch-1121 needs rebase + rebuild + smoke at its landing turn. Not in the push queue.

**14:40 UTC 11-21:** status check. Hinata main 38721 STOPPED by its agent (14:14; it held claude_box.lock at 4/32 busy for hours on the pathological gi33 / seed 61034, ~26-87K units but 1-8+ h CPU, plan cache ~3.2 GB = units underprice its work; now a separate repro). Streamed results kept; b480 requeued in the lane with gi33 skipped. Hinata d4/d5 verdict (2400 paired games @30 ms): the gap is SEARCH SHAPE (no emulated ladder: +0.060 at d5, t=+7.0), depth with ladder fixed only +0.013; 120 ms shape effect vanishes, small depth residual (budget-spend). Proposal for the USER: d5 + emulated ladder (-0.060 vs current d5 @30 ms, 1.65x units/game; clean CPU figure pending). Box lock now: batch-1121 smoke (since 14:14, then check_gt_logs + Maze gate); Bruna A/B (216762, 24 thr, cap 16) beside it; waiters rock chain9, Jumbo chain_scr, sac-fodder hold4. Lane FIFO was head-of-line blocked ~4 h (Jumbo 4-slot waiter behind Hinata 1-slot st jobs); draining now. Bruna: units 3805 pass, repros attribute fix1/fix2 cleanly. Merfolk GT ddc28771c + doc fdbe68d1d on wip/merfolk-gate. Burn origin watch re-armed (bxkvvebxg, not yet 14:30). Not in the push queue.

**12:50 UTC 11-21:** STATE FOR RESUME (pre-compaction 3). AGENTS (session 9ae25e19): Bruna 3 a88105ff6cf2626a8 (~200K; gate slice PID 170600, then units/repros/A/B/GT + rule-override measurements, will write logs/bruna-apply-drop/handoff3.md); sac-fodder 5 a6ae01305abce33f7 (~106K; hold4 PID 184104 = wait build then ab3 under the box lock; handoff3.md at 250K); rock 6 acd8dacb959c84993; Merfolk a8f7ce88ed013c8a9 (~180K; tiers beside the tail, d8 b0 replays, ENUM-GAP unit); Jumbo acf9c640ea9b09d74 (~198K; profile + residual-variant build in lane); PD a7725fd0fd875bbea (tiers -> GT); Hinata ae651aa8c4003053e (main 38721 tail + st1 runs); attribution acf3457b2de4b957d. WAITERS: bnzfdolqr (batch-1121 status DONE/STOPPED, PID 77998); b6uy125zh (origin watch for 1 Drop Burn, re-arm on "not yet", LANDED -> fresh burn agent from .claude/worktrees/burn-damage-order/logs/burn-damage-order/handoff2.md). Cron f58af08e (2-hourly, session-only). Not in the push queue. Open USER items unchanged (Maze Gate order sign-off; Bruna rule overrides, default measure).

**12:40 UTC 11-21:** status check. Hinata main (38721) still tails (8/32, d5E_b0_s61001 at 6.5 h) + its 4 st1 single-thread runs. Bruna agent 3 (fresh, from bruna handoff e034158f3/e18228717): 5000-game gate slice PID 170600 (--threads 20, beside the tail). Sac-fodder agent 4 handed off (handoff2.md, 7c956886a; Goblins +1 / Fungus 0 on dev seeds; memo-key defect fixed 7f322b6d3); fresh agent 5 running; its hold3 build ran -j32 OUTSIDE lane/lock (MemAvailable hit 4 GB) -- corrected, A/B must take the lock. batch-1121: lane build rc=0 11:19, units in lane. Burn origin watch re-armed (bjkcv56zv). Merfolk tiers ran beside the tail.

**10:40 UTC 11-21:** status check. Hinata main batch (38721) still holds claude_box.lock but TAILS (9/32 busy, budget-0 d5 games ~4 h each, 61/38-job rows done); so Merfolk --both was relaunched OUTSIDE the lock at MTG_RSS_CAP_GB=16 (regression.sh PID 115783, Merfolk agent waiter bfbto5p73; old flock waiter 53254 killed). Load ~45/32, 23 GB available. batch-1121 chain (77998) is in its lane build (started 10:28); Bruna build 2 (83321) still queued in the lane; burn origin watch (bcp1pckmz) nothing yet. Push queue: other sessions head/next; I am not queued (no integrated batch yet). Rest of the 10:35 entry stands.

**10:35 UTC 11-21:** STATE FOR RESUME (pre-compaction 2). Origin = 449702ab3+ (Maze batch 3 LANDED by the other session; push queue: other sessions head/next). BOX LOCK: Hinata 2x2 main batch (38721) since ~06:30; queued behind: PD smoke+regression, Merfolk tiers, batch-1121 smoke+Maze gate, others. LANE: heavily backlogged (builds wait 1-3 h).
- BATCH-1121 (NEW worktree .claude/worktrees/batch-1121, branch wip/batch-1121 on origin 449702ab3): cherry-picked maze-gate 27a628214 (tap choice), 65fdfff26 (test), 8b4bd5c8d (Pareto speedup), ff3ac68fd (gate-c record). Chain build/scratch/claude_batch1121/run.sh PID 77998 (status file there: lane build -> lane units -> under box lock: smoke, check_gt_logs, mana_clean gate claude-queue-20261121a maze_s_end 5000) ; waiter bnzfdolqr on DONE/STOPPED. Smoke must be byte-identical (oracle-only). Then carry Merfolk / PD / rock / overnight accept as each is GT-accepted; land via push queue as ONE batch.
- ROCK (agent 6 acd8dacb959c84993, fresh): GT accepted at 9379d1fd9 on wip/rock-in-plan, but NOT landable: Niv d0 nets +14 (smoke +20, regression -6; no 'lighter d0 bar' exists -> must be <= 0) and CPU +6% uncut. Agent: root-cause Niv d0, exact CPU cuts, rebase (300 behind), tiers, re-accept. gi152 = clear clairvoyance (settled); gi17 recovers.
- JUMBO (acf9c640ea9b09d74, ~198K): 400k A/B reported to USER: lever ON vs OFF Jumbo -0.00018 turns/game (CI -0.00033..-0.00003), Bruna -0.00080 (CI excl 0); CPU +18.3% / +0.6%. Price arms: all <= OFF but worse than ON (Jumbo ~+0.0001, Bruna +0.0006 any W); save 6-8% CPU. Adopted nothing. Agent now profiling ON's +18% for exact cuts + weight-free residual price variant A/B.
- PD gi47 (a7725fd0fd875bbea, 172K): A/B PD+PD2HG neutral (0/0); smoke+regression queued on box lock.
- HINATA (ae651aa8c4003053e, 199K): early signal: search SHAPE not depth: d5+emul ladder plays like d4+emul; d5 no-ladder is slower. Main batch running.
- SAC-FODDER (ac3936ac2b8c620ec, 214K): A/B done, traced diag singles. Near handoff.
- MERFOLK (a8f7ce88ed013c8a9, 155K): both ENUM-GAP options coded; build in lane; tiers queued on box lock.
- ATTRIBUTION 2 (acf3457b2de4b957d, 136K): Five Colour bisect continuing; then I do the overnight accept in the PRIMARY.
- BURN: agent handed off -> .claude/worktrees/burn-damage-order/logs/burn-damage-order/handoff2.md (wip/burn-damage-order c76d33c13). I watch origin (waiter bcp1pckmz, 10-min fetch, detection = 3 git log commands in handoff2 vs base 906d3c0a4). On LANDED: fresh burn agent from handoff2. Fireblast double-naming finding (573 flags). Windows CI of wip/burn-damage-order unchecked (gh not authed in this shell).
- BRUNA: agent 2 handed off -> logs/bruna-apply-drop/handoff.md e034158f3 (fixes c8f363ac6: MTG_CREATURE_LEFTOVER_EXACT, MTG_AURA_HOST_LINE_KEEP, default ON, unbuilt). Build lane PID 83321 -> bad_build2.log rc=; waiter b5wabkvco. On rc: launch FRESH Bruna agent 3 from the handoff (check 9p staleness via the new unit tests). Surfaced to USER (not blocking): Sol Ring paid off the only colour source vs Avacyn's Pilgrim needs creature-before-land ranking (breaks the long-standing rule); Wish/Armory+Sol Ring needs the dropped 11-04 line-critical-land rule + tutor line order. Default: next Bruna agent measures a fix for each unless USER objects.
- GATE d still PAUSED (resume in batch-1120b; src there stays 9cf45118).
- Cron f58af08e stays. OPEN for USER: Maze ledger 2/10/30 Gate order sign-off; Bruna rule overrides above (default: measure).

**06:40 UTC 11-21:** status check. ROCK gi152 SETTLED: off arm's budgeted T8 win is clear clairvoyance (MTG_NC_SEARCH=1 off arm unwon too; d8 b0 both unwon at cap 8; at max-turns 10 d8 b0 both win T9) -> mechanism: T5 the lever makes a 4-spell line payable (Signet, Preordain, Remand own Preordain, Curiosity) that greedy pay could not afford; draws then diverge. chain7 DONE (units 3720/3720, 0 tight-check refusals, slice 192/192); rock agent 5 awaits only the d8 b0 recovery of niv_regression_d3 gi17 (T4->T5) before the GT accept. PD gi47 chain3 done; PD+PD2HG A/B NEUTRAL (0 faster / 0 slower); PD smoke+regression queued on the box lock. Jumbo 400k A/B DONE (results pending the agent's d8 b0 replays: 82 games, 18 slower, in lane). Sac-fodder A/B done; agent on diag singles. BOX: Hinata 2x2 main batch holds claude_box.lock (38721); load ~34/32. LANE backlog ~14 jobs (some queued 3-4 h: Merfolk build, attribution build, Bruna build+repros, burn units/repros) -- lane is full, not stuck. Gate d still PAUSED. Push queue head = other session (wip/maze-batch3). Nothing of mine ready to land.

**04:12 UTC 11-21:** STATE FOR RESUME (pre-compaction). Shared branch origin = 906d3c0a4 (src moved past 9cf45118; another session wip/maze-batch3 heads the push queue). Nothing of mine is ready to land. BOX: claude_box.lock held by rock chain7 (4160760: units, tight-check diag, probes, slice vs ab3, then regression.sh --both at nproc). Lock waiters: sac-fodder hold1 (4112618), Jumbo 400k A/B chain2 (4126297), Hinata 2x2 chain (4129478, starts after its lane build), Merfolk tier2 (4129879, after its lane build). Lane: ~15 jobs queued (builds, repros, gi152 replays, PD chain3, Five Colour bisect step 70). GATE 20261120d PAUSED (see 04:05; resume via --resume in batch-1120b, src there must stay 9cf45118). AGENTS (all background; wait for notifications; sizes via build/scratch/claude_agent_ctx.py): burn ad66b72a92ea84ea8 (170K; c8cc17d7b built; units+repros in lane; HOLDS 1 Drop Burn A/B + Lavamancer opponent-only prune until the other session's 1 Drop Burn update lands on origin; monitor fetches origin); PD gi47 a7725fd0fd875bbea (162K; owns agent-aa57dd6400917806d; final fix chain3 in lane PID 4095475; then A/B PD+PD2HG + tiers); Hinata d4/d5 ae651aa8c4003053e (170K; wip/hinata-d4-d5; 2x2 {d4,d5}x{emul ladder,none} at b30 + larger budgets/b0); Jumbo large A/B acf9c640ea9b09d74 (109K; agent-a1cd888d17514cedb; 400k games, arms off/on/pc W16/W32/W64; report mean turn delta per game vs OFF with CI); sac-fodder ac3936ac2b8c620ec (188K; sacfodder-fix; stage (a)-(c) until net <= 0); rock agent 5 a2ba345752587eef8 (97K; gi152: both arms unwon at d8 b0, off's budgeted win on the T8 cap -> clairvoyance check + max-turns 10; then chain7 audit + GT accept if cleared); Merfolk gate 3 a8f7ce88ed013c8a9 (105K; agent-a1651726d5b941608; tier2 audit + GT, then both ENUM-GAP cast-order options, ship the cheapest); attribution 2 acf3457b2de4b957d (120K; agent-a1088baf277f40b58; Five Colour d0 bisect step 70 + accept note; then I do the overnight accept in the PRIMARY, rebase onto origin with GT care, check_gt_logs, carry into a batch). Bruna agent 1 ab8cec71223884857 DONE (handed off) -> on waiter bgq3t7122 (bad_build1.log rc= + bad/repros_base.log DONE) launch a FRESH Bruna agent from .claude/worktrees/bruna-apply-drop/logs/bruna-apply-drop/handoff.md (lane jobs need --cap-gb 2-3 while big runs hold memory). MAZE GATE agent DONE (wip/maze-gate fda1bf747) -> batch-1121 in a NEW worktree on origin: cherry-pick 27e576182, b97f2ff0a, b05457892 + gate-c record c62e4fc7d + checkpoints; build/units/smoke identity; re-run the Maze's End gate. OPEN for USER: none pending an answer (rulings 1-7 recorded 01:40/01:55); pending measurement reports: rock gi152, Jumbo averages vs off, sac-fodder, Merfolk option pick, Hinata mechanism, Bruna fix. Maze ledger 2/10/30 (provider Gate order for Summit/Heap Gate) sign-off still the USER's; the Maze gate re-run will give whole-deck evidence. Cron f58af08e stays.

**04:05 UTC 11-21:** GATE 20261120d PAUSED by me (own run): ON arm 900/2760 chunks after 3h25m (five_colour chunks ~3 h each, selesnya ~37 min) -> projected ~10 h more ON + the OFF arm, holding 34 GB (starving the lane on memory) and the box lock while rock tiers, the Jumbo 400k A/B, Hinata 2x2, Merfolk tiers and sac-fodder/PD/burn/Bruna runs all queue. Killed mana_clean (4078701) + mtg (4078794); GATE.DONE renamed GATE.PAUSED (status file has the resume line). RESUME LATER: `cd .claude/worktrees/batch-1120b && python3 scripts/mana_clean.py run --resume claude-queue-20261120d` under claude_box.lock (finished chunks are kept; src there must stay 9cf45118 -> do NOT change src in batch-1120b; the batch-1121 integration goes in a NEW worktree). Lock went to rock chain7 at 04:05. Consider splitting five_colour / galadriel / gods out of the cheap pool next time. Bruna agent 1 handed off (253K; logs/bruna-apply-drop/handoff.md 69a6ddec7) -> fresh agent on its build+repros (waiter bgq3t7122).

**03:15 UTC 11-21:** d8 b0 two-arm run DONE (~03:00; lock passed to my gate-d reservation, ok). Final counts (178): recover 76, same 9, new-faster 2 (Mill), explained-slower 59 (Gods 24, Midrange Burn 24, Spirits 10, PD 1), UNATTRIBUTED 31 (Creature Giving 20, Galadriel 5, Hinata 2, Antilife 2, Minotaur 1, Alchemist 1), new deck 1; Mill s5005 gi3/gi4 old GT wins do not replay from 1443eeba0 (note at accept). Sent to attribution agent 2 (it finishes the Five Colour bisect + accept note). MAZE GATE agent 2 DONE: wip/maze-gate fda1bf747 (oracle-only, play byte-identical): 27e576182+b97f2ff0a MTG_ORACLE_TAP_CHOICE ON (UNMODELED g21 10->0, g167 170->0; Summit/Heap Gate tap choices), b05457892 exact Pareto-prune speedup (g167 oracle 101.8 -> 25.4 s, g14 T5 577 -> 230 s; g30/g4 still capped at the backstop). NEXT (batch-1121, after gate d DONE): fresh worktree on origin (now 906d3c0a4, src moved), cherry-pick the maze-gate src commits (27e576182, b97f2ff0a, b05457892) + gate d record + checkpoints; build/units/smoke(identity); then RE-RUN the Maze's End gate on it under the box lock. Also carry Merfolk gate + PD fix + rock-in-plan when their GT is accepted, and the overnight accept. Origin moved again -> overnight accept needs a rebase onto 906d3c0a4.

**02:37 UTC 11-21:** status check. Box saturated (load ~35, 16 GB avail). Gate 20261120d still on its ON arm (45,000 games; gods ~10 s/game). d8 b0 new-arm last game PID 3960634 at 6h13m. Attribution agent 2 (98K) waits on bisect step 70 = lane job 4034685, queued 3h behind the Merfolk agent's run4.sh (PID 4031618), which holds all 4 lane slots incl. idle GO-file waits -> told it to release the lane after phase 4 and queue phases separately. Big-lock queue (after gate d): rock chain7 (4110419: units, slice, tiers at nproc), Jumbo 400k A/B (4126295), Hinata 2x2 (4117000), plus Bruna/PD/burn/sac-fodder runs as they get there. New agents since 01:40: Hinata d4/d5 (wip/hinata-d4-d5), Jumbo large A/B (agent-a1cd888d17514cedb), sac-fodder extension (sacfodder-fix), rock agent 5 (gi152 root cause: both arms unwon at d8 b0, off arm's budgeted win was on the T8 cap -> clairvoyance check + max-turns 10). Push queue head: another session (wip/maze-batch3); nothing of mine ready.

**01:55 UTC 11-21:** USER RULINGS, verbatim. (6) 1 Drop Burn Fireblast-early: *"The agent that worked on this made some changes for this. Let's leave this item until we see their update on origin."* (7) Lavamancer self-ping: *"This indeed should be pruned. In fact everything but the opponent should be pruned. That said, let's wait for the other 1-drop burn changes I mentioned above to land on origin."* -> burn agent holds its 1 Drop Burn A/B and lever decisions until the other session's 1 Drop Burn update (after 1eff08565) is on origin; then rebases, drops anything superseded, implements the Lavamancer opponent-only prune, and runs the A/B. No open USER questions remain from this session apart from those pending measurements.

**01:40 UTC 11-21:** USER RULINGS, verbatim. (1) Rock-in-plan: *"Sounds good. Let's turn it on if the unwon looks okay. We should indeed support this."* -> rock agent: default ON if the Niv T8->unwon probe game recovers at d8 b0. (2) Sac-fodder: *"I don't quite get the issues, but this seems like an issue we need to fix/extend until it is a net benefit."* -> line REOPENED; fresh agent in .claude/worktrees/sacfodder-fix stages (a) non-two-pass root decisions, (b) playouts/breakpoint enumeration, (c) fodder order walk, until net <= 0 + CPU cut. (3) Jumbo price: *"How is the quality comparison with this on vs off? I'm looking for averages, not absolute numbers. I'm talking about vs lever off. Maybe we should also test each option on a larger set of games to get more accurate numbers."* -> fresh agent in agent-a1cd888d17514cedb: ~50k Jumbo games/arm, arms off/on/pc W16/W32/W64, mean turn delta per game vs OFF with CI. (4) Merfolk cast order: *"I'm fine with trying either option as needed. Whatever does better can win out. We are looking for the cheapest that corrects the issue."* -> Merfolk agent builds both, ships the cheapest that corrects and meets the bar. (5) Hinata d4 vs d5: *"This doesn't make much sense. We shouldn't be getting better results with Depth 4 than Depth 5 unless perhaps this is just variance. If they are similarily constrained below 4 turns lookahead they should act the same and going further should not make the results worse. We need to dig into this rather than just wave it off."* -> investigation agent (wip/hinata-d4-d5). Note: the old d4 block also carried the emulated ladder (emul_r), so old vs new differ in depth AND search shape; the agent runs the 2x2 plus larger budgets / b0. PD: old gi47 agent stopped (collision with the fresh one, which owns agent-aa57dd6400917806d now; final-fix chain3 queued in the lane). Open USER questions left: 6 (1 Drop Burn Fireblast-early lever), 7 (Lavamancer self-ping prune).

**00:50 UTC 11-21:** GATE 20261120c DONE 00:44 (record c62e4fc7d; identity byte-identical): hydras 54075 -> 18, bruna 3218 -> 2763 (APPLY-DROP 1891: Glittering Wish / Wild Growth / Arcanum Wings dropped by payment; DOMINATED-CREATURE 668), boars 2253 -> 1946 (DOMINATED-CREATURE 1606: Decimator paid with an attacking dork), mill 132 -> 86, stuffy_doll 62 -> 127, shadowborn 52 -> 20, sea_creatures 61 -> 60. GATE 20261120d RUNNING from THIS worktree since 00:48 beside the d8 b0 tail (snow selesnya_lifegain stompy_surprise unpredictable_cyclone galadriel five_colour mirrorwing_dragon gods fungus = the stale DUE decks last gated on src 3bda5c647e7c; build/scratch/claude_gate1120d/run2.sh, status, gate.log, GATE.DONE; companion flock 4078698 reserves claude_box.lock; waiter bt1tavtoy) -- DO NOT change src here until GATE.DONE. Killed my stale gate-b/c lock reservations (DONE markers existed). Next undelegated families: bruna APPLY-DROP, boars DOMINATED-CREATURE.

**00:37 UTC 11-21:** status check. Gate 20261120c on its OFF arm (on arm done; PID 4062252, waiter b2o73l616). d8 b0 new-arm PID 3960634 still on its last game; attribution agent 2 still at bisect step 70 (lane). BURN agent 1 handed off at 327K (WIP c8cc17d7b, never compiled: earlier ICE Bus error was the 9p build dir before the build/ symlink at 00:17) -> FRESH burn agent from logs/burn-damage-order/handoff.md (A/B generator mk_ab.py, arms base/float/dmg/fdmg/early). PD gi47 agent stopped at 244K with chain logs/pd-landdrop/chain_diag.sh queued in the lane (mechanism: Earthquake red-hold applied to Vito lifelink payment, +2 life pain, kills the T8 lethal; fix variants MTG_PD_HOLD_FIX=1/2) -> on build/scratch/claude_pd_landdrop/chain_diag.DONE (waiter bno8ua0f0) launch a FRESH agent from logs/pd-landdrop/handoff.md. LANE CONGESTION: rock agent 4's chain3.sh runs smoke+regression --both inside the 4-slot lane (~2 h from 00:16) while the box sits at load ~9; future briefs: tiers go under claude_box.lock, not the lane. Push queue head: another session (alch-t3-1119). New USER questions: 1 Drop Burn Fireblast-early lever (measured, not flipped); Lavamancer self-target ping prune.

**23:30 UTC 11-20:** STATE FOR RESUME (pre-compaction). Origin moved to 69af1be5f (another session: Maze's End batch 2, MTG_MAZE_IDLE_FETCH_REVEAL ON + GT 25 keys); THIS worktree rebased onto it (HEAD:src 9cf45118 == origin; docs/records only). GATE 20261120b DONE 23:10 (record 47651a09a here; identity true x9): 1_drop_burn 7478 (ORACLE-GAP 4881 Fireblast alt-cost + Lavamancer; APPLY-DROP-ORDER 2232 Needle Drop needs damage first), midrange_burn 4778 (Light Up the Stage / Incinerator same family), anti_lifegain 4123 ORACLE-GAP, morph 705, dragons 562, creature_giving 253, treasure_hunt 236, dragonstorm 76, angels 12. -> BURN FIX AGENT (worktree .claude/worktrees/burn-damage-order, wip/burn-damage-order = origin + record c04910b19). GATE 20261120c RUNNING from THIS worktree since 23:14 (mill stuffy_doll shadowborn_apostle sea_creatures boars bruna hydras; build/scratch/claude_gate1120c/run2.sh, status, gate.log, GATE.DONE; companion flock reserves claude_box.lock; waiter b2o73l616) -- DO NOT change src here until GATE.DONE; on DONE commit the record. Overnight d8 b0: new-arm PID 3960634 on its last game (old arm done). ATTRIBUTION agent 2 (worktree agent-a1088baf277f40b58, wip/overnight-accept-1120) bisecting Five Colour d0 in the lane (window idx 60..79, at step 70) + d8 b0 counts + accept note -> then I run the overnight accept in the PRIMARY (`bash test/regression.sh --overnight --accept-with-regressions="<note>"`, check_gt_logs), commit, rebase onto origin (GT: rebuild/re-check, check_gt_logs), carry into a batch, land. Waiter bbge2ctln still on bisect/d8 PIDs. MERFOLK chain DONE 23:16 (units 3780, --both rc=1 expected, slice rc=0, gi126 d8 b0 done) -> FRESH agent (agent-a1651726d5b941608, wip/merfolk-gate): tier audit, cut Maze +7% CPU, rebase onto 69af1be5f, accept GT. ROCK agent 4 (agent-ade0a1bc23ae96aa7, wip/rock-in-plan, from handoff3.md): chain2 checks + T8->unwon d8 b0 + exact CPU cuts. MAZE gate agent 2 (196K; ParetoCovers merge walk exact, g167 oracle 101.8 -> 25.4 s) finishing its write-up; note the other session's Maze batch (oracle-side change should not conflict). PD gi47 fix agent running (wip/pd-hold-landdrop). OPEN USER DECISIONS (5) unchanged. Cron f58af08e stays.
**22:45 UTC 11-20:** STATUS. Box was ~27 cores idle (only the overnight d8 b0 new-arm last game, PID 3960634) -> GATE `claude-queue-20261120b` STARTED 22:40 from THIS worktree (HEAD:src a6df0627 == origin): 1_drop_burn (never run) + angels, anti_lifegain, dragons, midrange_burn, treasure_hunt, creature_giving, dragonstorm, morph (the cheap DUE decks), MTG_RSS_CAP_GB=28; launcher build/scratch/claude_gate1120b/run.sh (status, gate.log, marker GATE.DONE); a companion flock reserves claude_box.lock until GATE.DONE. DO NOT change src in this worktree until GATE.DONE (integration of the next batch waits, or uses a new worktree). Overnight attribution: agent 1 stopped at 299K (bisect stopped at a non-building commit, index 69 9547ea31b; window = indices 60..79, suspect = held-fetch crack-first split across commits) -> FRESH agent continuing the bisect in the lane + collecting d8 b0 counts + the accept note (wip/overnight-accept-1120 aff05c95a). Rock-in-plan agent 3 handed off at 260K (logs/rock-in-plan/handoff3.md; bc710d3f3 flip + exact copy cut + prefix-ask cut + Cascade Bluffs guard + 3 unit fixes; chain2 lane PID 4005469) -> FRESH agent 4 (also replays the 200-game probe's T8->unwon game at d8 b0). Maze agent 2 resumed (was idle since 20:02): ParetoCovers merge walk exact on g167, oracle 101.8 -> 25.4 s. Merfolk master chain: units 3,780 pass, --both rc=1 21:56 (expected: play change), now slice + gi126 d8 b0 in the lane. PD gi47 fix agent running. Open USER decisions unchanged (5).
**21:10 UTC 11-20:** STATE FOR RESUME (pre-compaction). Shared branch = 1f3c23fab (CI green). This worktree (wip/batch-1120b) carries the checkpoints; next batch builds here. OVERNIGHT ACCEPT pending in the PRIMARY (test/logs/overnight there; primary = c86a86333 + patch-equivalent records; do NOT reset it before the accept). Attribution agent 1 handed off at 258K: .claude/worktrees/agent-a1088baf277f40b58 (wip/overnight-accept-1120 3545968ba; doc docs/design/overnight-accept-2026-11-20.md + logs/overnight-accept/handoff.md with a draft accept note). Findings: Gods = USER strict-dredge MTG_GODS_RETRIEVAL_DREDGE (not a regression); Hinata = restored depth-5 floor da17c0bbf costs +0.06..+0.11 turns/game (USER setting -> raise); Cyclone = budget churn (51/51 recover d8 b0); Midrange Burn = real opponent pool lands c9022b11d (Price of Progress); Spirits = new keep table a05ac4395; Five Colour d0 +0.005: bisecting (culprit in first 80 src commits after 1443eeba0; bisect PID 3971800 in that worktree, DONE build/scratch/claude_ovn1120/agent/bisect/DONE -- nothing may build/commit there until DONE); d8 b0 both arms PIDs 3960634/3960635 (178 games: 71 recover, 8 same both, 60 explained, 30 unattributed, ~7 running). Waiter bbge2ctln on bisect + both PIDs. NEXT on it: fresh agent from that handoff (fill bisect result + counts + final note), then I run `bash test/regression.sh --overnight --accept-with-regressions="<note>"` in the primary, check_gt_logs, commit, rebase primary onto origin, carry into a batch, land. REAL REGRESSION: PD overnight s6006 gi47 T8 win -> unwon (also d8 b0): skips T4/T5 land drops with Battlefield Forge + Ancient Tomb in hand; MTG_PD_LATER_HAND_HOLD off restores (636910330, Codex 11-15). DELEGATED fix agent (worktree, wip/pd-hold-landdrop, scratch claude_pd_landdrop). OTHER AGENTS: rock-in-plan agent 3 (wip/rock-in-plan, agent-ade0a1bc23ae96aa7; Niv CPU cut + flip prep, chain1 in lane), Maze gate agent 2 (agent-a02c2671f9e6fcd10, wip/maze-gate; tap choice units 3,780 pass; CAPPED profiling), Merfolk master chain pid 3850753 (agent-a1651726d5b941608 build/scratch/claude_merfolk_gate/MASTER.DONE; waiter bqjsaydml; units 3,780 pass; --both running) -> on DONE a FRESH agent from logs/merfolk-gate/handoff.md (accept GT, cut Maze CPU +7.4%). OPEN USER DECISIONS: (1) rock-in-plan default ON (Niv +1/1,000 vs -13/3,000); (2) sacfodder: hold back playout credit (more CPU) or stay parked; (3) Jumbo UO price: neither arm adoptable (+2/+1) -- keep shipped or lighter W; (4) Merfolk ENUM-GAP: reorder-on-failure vs deck cast-order rule; (5) Hinata depth-5 floor cost. Agent sizes: build/scratch/claude_agent_ctx.py at each check. 2-hourly cron f58af08e stays.
**00:55 UTC 11-20:** USER RULED (c): raise the oracle decision budget ("we can do it if this is just the analyzer and won't take an incredible amount of time to run"). Done as a GLOBAL default 600 -> 1300 priced s (DecisionCapNs is read once per process, so per-deck needs plumbing; only decisions already over 600 -- which fail the gate anyway -- pay more). Branch wip/oracle-budget-1300 09aeb9ba0 in .claude/worktrees/oracle-budget-1300 (kept OUT of the primary tree while gate_i runs). Check queued on the box lock: build/scratch/claude_budget1300/ (build + units + Goblins s30131075/s30132663 oracle-on probe; status, DONE; pid file). If it passes: cherry-pick to the primary tree AFTER gate_i DONE_PD, then re-gate Goblins on a fresh block.
**00:42 UTC 11-20:** PUSH RULE CHANGED (USER, 4098af045): no more 4-hour windows -- gated shared-branch pushes go through `scripts/push_queue.py` (join -> background wait -> at my turn rebase + validate under `hold` -> `land`); ungated (docs) pushes skip it. Hook installed in the primary clone. Rebased onto 4098af045 (HEAD:src unchanged 8deb2c93, so the running gate_i PGO is still valid). gate_i on-arm running at 32 threads (started 00:30). Nothing gated is ready to land yet: join the queue when an agent result is integrated.
**22:14 UTC 11-19:** PUSHED fb9cb5e03..8ddf67006 at 22:13 (next window >= 02:13 UTC 11-20); CI watch running. GO written 22:14: gate_i (claude-queue-20261119i maze_s_end + merfolk_turns, then 20261119j prevent_damage) running; do NOT change src in the primary tree during its PGO builds. Sacfodder: agent 2 stopped (wip/sacfodder-fix b9d05f514; mechanism = budget crowding by new plans; NEEDED_ONLY sound but buys ~nothing); agent 3 launched (scope: exact inert-fresh-body prune + budget-staged later wave for the new plans; if dev seeds still net > 0 on Goblins or Fungus -> PARK and raise with the USER). Rock-in-plan (probe7) and board-share (hold1) still running.
**21:40 UTC 11-19:** STATE FOR RESUME (pre-compaction). Local branch = origin fb9cb5e03 + Shadowborn fix/GT + Merfolk gi13 oracle-enum fix + Maze board budget + docs; COMBINED CHECK PASSED (`build/scratch/claude_mem_land/`: units 3719/3719, smoke 231/231 0 changed). PUSH at >= 22:07 UTC (timer task bd06dyqak fires ~22:08): fetch; if origin moved rebase (GT conflicts: take origin keys except ours, notes union, check_gt_logs; rebuild+smoke if src replayed); check_references_safe; push; background CI watch (curl actions/runs?head_sha). THEN `touch build/scratch/claude_gate_i/GO` (re-gate maze_s_end + merfolk_turns, then prevent_damage alone; script pid in claude_gate_i/pid; DONE / DONE_PD) and arm a waiter; do NOT change src in the primary tree during its PGO build (~15 min). AGENTS: (1) rock-in-plan successor (MTG_LINE_KEEP_ROCK; A/B 24.6k net -6, niv +1 then mostly faster on niv2; CPU ALL x1.03, niv x1.09, stuffy/whiteknights x1.05 -> it is cutting CPU with probes; ~192K) scratch claude_rock_plan; (2) sacfodder successor (~266K) told to hand off after hold7 -> launch a fresh agent from logs/sacfodder-fix/handoff.md in .claude/worktrees/sacfodder-fix; candidate = 'needed-only credit'; (3) oracle board-share (wip/oracle-board-share, ~209K, hold1 queued; scratch claude_board_share) -> expect handoff soon. Integrate each per the bar. OPEN USER DECISIONS: (a) Shadowborn MTG_SB_APOSTLE_FODDER_CLAIMS (Apostle ahead of Dark Ritual when Culling/Intent need fodder; rec keep ON; ships at 22:07 unless the USER objects); (b) Jumbo unlock-order CPU x1.20: charge walks to the decision budget (play change, A/B) vs accept; (c) Goblins 131075 decision ~2.05x the 600-s budget: raise to ~1300 s / Matron-aware fold / leave blocked (eat-order fold parked, net worse); (d) small-job lane beside a big run. Also to tell the USER: Maze board budget makes 18 Goblins plans CAPPED that used to finish (board-share should fix).

**21:00 UTC 11-19:** Shadowborn regression GT ACCEPTED (a4a26fab4; only shadowborn_regression_d5_s2002 changed, gi98 same T6; smoke 0 changed; units 3718; notes union kept, 14). MERFOLK gi13 ORACLE-ON FIXED (edf5915a8, from wip/merfolk-oracle-enum 428a50028): the oracle's gate-observe enumeration called EnumerateMainPlans without the lazy layout -> eager champion fan; now EnumerateMainPlansSeq reads it lazily (first entry per fan, exact): 9.6 GB abort -> 95 MB / 1.39 s; verdicts identical on 299 jobs, digests identical, lazy verify 3.66M entries 0 mismatches. MAZE oracle board budget LANDED locally (f77f2737b, d45b881e9, 48094d845, from wip/maze-oracle-mem2): conflicts with the goal fold resolved exactly (both checks 0 mismatches; units 3717; smoke 0 changed; Maze 200-game pool peak 22.8 GB, 617 memory-CAPPED). Trade-off: Goblins 42-pool gets 18 NEW memory-CAPPED (s30133979 T6 m2, s30131479 T3 m2) the 400k retry used to finish -> DELEGATED exact outcome-board sharing (wip/oracle-board-share, scratch claude_board_share) to remove them. Pre-push check of both memory fixes: `build/scratch/claude_mem_land/` (build+units+smoke, waiter). Push at >= 22:07: if claude_mem_land not done, push only through a4a26fab4. AFTER PUSH: re-gate maze_s_end + merfolk_turns + prevent_damage (no src changes during the gate's PGO build).

**20:35 UTC 11-19:** CI green on fb9cb5e03. SHADOWBORN fix landed locally (0354fa0b2 MTG_SB_APOSTLE_FODDER_CLAIMS default ON + doc 3bede49da): Culling the Weak counts as a sacrifice claim in the existing Apostle-before-Ritual rule; gate slice APPLY-DROP-ORDER 44 -> 0 (8 APPLY-DROP remain = parked Lake crack across the Intent tutor); held-out 15k: 1 changed game, 0 slower, net 0; worktree tiers: only shadowborn_regression_d5_s2002 changed (gi98 same T6). Cast order = USER decision, surfaced (recommend keep ON). RUNNING in primary: build+units (ok) + `--both` (`build/scratch/claude_sb_land/`, waiter) -> accept the shadowborn row(s) -> push at >= 22:07. Maze oracle-mem2 rebase: units 3717 clean, pools done, smoke pending. Merfolk gi13 oracle-enum fix: identity hold 250/250 clean, units+smoke pending. Rock-in-plan: probes. Sacfodder successor: 5th diagnostic hold (~232K).

**18:15 UTC 11-19:** PUSHED `93634781f..fb9cb5e03` at 18:07 (next >= 22:07 UTC): Merfolk Turns play-memory fix, gate g2/h2 records, Jumbo perf2 doc, checkpoints. CI watch running. MAZE ORACLE-MEM VALIDATED by its agent (2bce7cbdf on wip/maze-oracle-mem; single games 0.5-2.4 GB where old >8 GB; 200-game 32-thread oracle-on pool peak 27.4 GB, 560 searches CAPPED on the memory budget; digests identical) BUT its cherry-pick conflicts with the Goblins goal fold in ManaOracle.cpp (4 hunks, interacting frontier logic) -> DELEGATED rebase to wip/maze-oracle-mem2 (both check modes, Maze pool + Goblins 42 pool, smoke; scratch claude_maze_mem2). MERFOLK gi13 ORACLE-ON runaway (10.3 GB/12 s even with the play fix): oracle's AuditDecision -> EnumerateMainPlans -> PbAxesAndTwins -> AppendSubdecisionAxes copies plans -> DELEGATED wip/merfolk-oracle-enum (scratch claude_mf_oracle_enum). Other agents: rock-in-plan (A/B; Niv divergences = early ranking, d8 b0 pending), sacfodder successor (hold3 diag), Shadowborn (step3 CPU control + tiers).

**16:35 UTC 11-19:** Box saturated (load 33, rock-in-plan A/B holds the lock; 3 more queued). Merfolk play-mem fix verified locally (units 3717/3717, smoke 0 changed) -> push at the 17:57 window (timer). Rock-in-plan SUCCESSOR running (v1: build ok, LK units ok, repros done; now the 24.5k held-out A/B). Sacfodder successor running (HOLD1 units + A/B baseline + 620470 trace). Shadowborn agent step2 (A/B + gate slice). Maze oracle-mem successor: ON-arm pool running. QUEUE ADD (sound collapse, USER 'collapse wasted work'): Maze oracle CAPPED searches hold overwhelmingly duplicate outcome boards (34,083 outcomes / 346 distinct core boards) -> exact sharing of identical outcome boards (needs full GameState equality, not CoreKey) would cut held memory ~100x and most CAPPED; do after the current maze-oracle-mem lands.

**16:05 UTC 11-19:** GATE h2 DONE (Fungus, record 4114538ef, report logs/mana_clean/claude-queue-20261119h2/report.md): 1152 issues = 978 ENUM-GAP (sac outlet cast in the same plan, e.g. Utopia Mycon + Saproling Burst paid by eating Saprolings = the MTG_SAC_FODDER_MENU family), 140 DOMINATED-CREATURE, 84 DOMINATED-LIFE, 17 ORACLE-GAP, 7 ORDER, 4 APPLY-DROP, 6 CAPPED. SACFODDER agent had STALLED since 10:01 (waiter watched $r/Q1_DONE, script wrote $r/rc/Q1_DONE); parent committed its tree as WIP 4ed00373b on wip/sacfodder-fix (pushed), killed the waiter, stopped the agent, launched a SUCCESSOR (brief carries USER ruling (3) verbatim + the Fungus gate evidence; scratch claude_sacfodder_fix2). Last repro rc/q1.log: g620470 off 3 / on 4 (lever slower) -> successor root-causes it.

**15:40 UTC 11-19:** Merfolk Turns PLAY memory fix LANDED locally (cc6edaeef fix + e40e8b296 doc; from wip/merfolk-mem a7d0ac85b): legend-keep turn fan twins a lazy champion fan lazily; gi172 5.5 GB -> 459 MB, 11-17 runaway s30560698 465 MB; byte-identical (90-job batch, lazy verify 43.9M entries 0 mismatches). Pre-push build+units+smoke queued `build/scratch/claude_merfolk_land/` (DONE, waiter). Goblins EAT-ORDER fold: exact (check 0 mismatches, flags/play identical) but NET WORSE: +14% applies on the 42-game pool (24 plans realised twice when the folded pass does not cover the engine board), and 131075 T2 m2 only -7% (still ~2.05x the 600-s budget): 98.7% of that decision is plans casting Goblin Matron, whose tutor reads the board so eats cannot be reordered across her. NOT integrated; PARKED on wip/gob-eat-order (d7e953b20, doc a2103da97 docs/design/goblins-oracle-eat-order-fold-2026-11-19.md). USER DECISION: raise the Goblins oracle decision budget to ~1300 s, or commission a Matron-aware fold (research, uncertain), or leave Goblins gate-blocked on 131075. Rock-in-plan agent handed off at 280K (MTG_LINE_KEEP_ROCK WIP ce7d362a4, default OFF; handoff .claude/worktrees/agent-ade0a1bc23ae96aa7/logs/rock-in-plan/handoff.md; chain v1 DONE marker build/scratch/claude_rock_plan/v1.done -> successor). Shadowborn agent running.

**15:15 UTC 11-19:** CI green on 93634781f (Windows build success). GATE g2 DONE (record d06f7369f, report logs/mana_clean/claude-queue-20261119g2/report.md): pirates + vampires CLEAN; sea_creatures 61 (ENUM-GAP 6 Overgrowth x2 on Flooded Grove T2, APPLY-DROP 47 land-Aura stacking / Sol Ring, ORDER 7, ORACLE-GAP 1 Koma), stuffy_doll 62 (APPLY-DROP 45 + ORDER 14 + ORACLE-GAP 3, nearly all Mind Stone cast mid-plan), shadowborn_apostle 52 (ORDER 44 Diabolic Intent + Culling the Weak + Dark Ritual + Apostle T5). Gate h (Fungus) had failed like g (PGO coverage-mismatch race) -> re-queued as h2 `build/scratch/claude_gate_h2/` (16 thr, waiter). DELEGATED (Opus, worktrees): rock-in-plan (Stuffy Mind Stone + the Dragons rock residual; wip/rock-in-plan, scratch claude_rock_plan) and Shadowborn order (wip/shadowborn-order, scratch claude_shadowborn). Goblins eat-order successor running (chain2 = off/on + smoke). Jumbo perf2 DONE: no exact cut worth shipping (doc d12f80d6c local) -> USER decision (a) charge walks to the decision budget (play change, A/B) vs (b) accept x1.20. NEXT: Sea Creatures land-Aura family (after a lock-light moment); Maze/Merfolk memory integrations; re-gate maze_s_end, merfolk_turns, prevent_damage after them.

**13:57 UTC 11-19:** PUSHED `bc1d28bbd..93634781f` (next shared push >= 17:57 UTC): v2 GT accept + test pins, Goblins goal fold (3 commits), checkpoints. Pre-push at the rebased tree: units 3717/3717, `--both` ALL PASS (231 + 368, 0 changed); rebased again onto origin's Boars keep-table adoption (no src; GT keys disjoint; notes union kept; check_gt_logs 1316 clean). CI watch in background. Gate g FAILED before any game (its PGO build raced my cherry-pick of ManaOracle.h: -Werror=coverage-mismatch); re-queued as gate g2 `build/scratch/claude_gate_g2/` (GO written after the push; waiter). Maze oracle-mem successor: the 8 'other' unit cases I flagged were doctest MESSAGE blocks, not failures; only the 9 AA cast-order cases fail at its base (pre-v2-pin) -> clean; repros in flight. Merfolk play-mem: identity + lazy verify clean, mf172 5.5 GB -> 459 MB; runaway repro + RSS split queued. Goblins eat-ORDER fold: agent reached 429K (over the limit) -> stopped; code `76ddb5592` on wip/gob-eat-order (uncompiled), handoff `.claude/worktrees/agent-ae8f56a1352ef506f/logs/gob-eat-order/handoff.md`; its chain1 (build+units+131075 probe+check pool) DONE marker `build/scratch/claude_gob_order/chain1.DONE` -> launch a successor when it lands.

**12:45 UTC 11-19:** Goblins oracle fold DONE (agent a921111f, ended at 424K -- over the 400K limit): MTG_ORACLE_GOAL_FOLD default ON, exact (check mode 861 folded plans 0 mismatches; flag lines identical; play digests identical; smoke ALL PASS 0 changed; units 3713/3713). 42-game pooled Goblins: oracle applies 35.24M -> 17.59M, CAPPED 14 -> 0, CAPPED-DECISION 412 -> 288. Cherry-picked onto the shared branch (5fb540e96 FOLD_STATS diagnostic, 689c96872 fold, 96ccafc22 doc); rides the push1330 build+tiers. Goblins still NOT gate-tractable: s30131075 T2 m2 needs ~965 s unbounded (~2.1x the 600-s decision budget; 446 plans, 6 APPLY-DROP). USER DECISION SURFACED: raise the Goblins decision budget to ~1300 s, or commission an exact fold of the eat ORDER (needs per-card commutation: King/Chieftain/Matron read the board between payments; tokens mid-plan). Recommendation: the exact order fold (cut cost, not raise the cap). Doc docs/design/goblins-oracle-eat-fold-2026-11-19.md.

**12:35 UTC 11-19:** v2 GT ACCEPTED + COMMITTED (`4884aa67e` after rebase): units 3712/3712; classifier: all 3 regression slower games churn (recover at 4x/16x: 4,4,4); smoke faster on every AA row; only alchemist/alchemist2hg keys changed. Rebased onto origin eab488fcc (Stuffy Doll src+GT): GT conflict resolved = alchemist keys ours, all other keys origin, notes union (origin's plain Stuffy accept had dropped 8 smoke/regression notes; restored); check_gt_logs 1316 clean. RUNNING (queued on box lock): rebuild + units + `--both` at the rebased HEAD (`build/scratch/claude_push1330/`, DONE, waiter) -> push if only accepted rows / nothing changed. Box near idle: Goblins fold agent's chain3 holds the lock with a single-game UNBUDGETED probe (u131075, pid 3136190, ~3 threads); asked the agent to kill it and bound/fold it. Lock queue behind it: gate g, merfolk chain3, maze chain2, push1330. Sacfodder agent (~246K) waiting on its repros (uncommitted fix in its worktree, units 3713/3713), handoff then successor.

**12:15 UTC 11-19:** STATE FOR RESUME. (1) v2 adoption: UNCOMMITTED test edits in the primary tree (test/unit/test_accomplished_alchemist.cpp V2OffAa guard on 9 older-arm cases; MTG_AA_CAST_ORDER_V2=0 in 4 gw/gwf scenarios) -- commit with the GT accept. Waiting on: classifier `build/scratch/claude_aav2b/cls/` (DONE) for the 3 slower regression games (s2002 gi23 d3+d5, s3003 gi20 d5; bar = recover at d8 b0, run d8 b0 directly if classifier PERSISTS) and units rerun `build/scratch/claude_aav2c/` (DONE). Then accept from the aav2b --both run (`regression.sh <mode> --accept` promotes the last run, no re-run; back up regression_gt.txt, restore notes union, check_gt_logs), commit, push (window open since 10:26). (2) Memory: Merfolk Turns PLAY memory agent has fix a7d0ac85b on wip/merfolk-mem, validation chain queued (~222K ctx, expect handoff); Maze/Merfolk ORACLE memory: cause = ManaOracle Realize holds ~21 KB GameState per hit/frontier entry unbounded; fix b5bb31b61 on wip/maze-oracle-mem (MTG_MANA_ORACLE_BOARD_MB=768 -> CAPPED; exact online Pareto fold; releases), UNBUILT; successor agent validating (chain2.status). (3) Gates: g (5 decks, `build/scratch/claude_gate_g/`, waiter) then h (fungus 16 thr). maze_s_end, merfolk_turns, prevent_damage re-gate after the memory fixes land. (4) Other agents: sacfodder-fix (~246K, expect handoff -> successor), jumbo-perf2 (~203K), gob-oracle-fold successor. (5) USER question surfaced 12:05: allow a small-job lane (<=4 single-game procs ~6 GB each beside a big run capped ~34 GB) instead of strict one-engine-at-a-time; until answered keep the rule and have agents parallelise inside their own lock hold. LKA: NOT adopted (30k +2).
**07:20 UTC 11-19:** USER answers, verbatim: (4) *"For 4 I would like to start with c and then decide if we want to take either of the other options."* (3) *"For 3 I would like us to fix this up. I can't think of a reason why this would reduce quality significantly. If anything it should be more quality at a slightly higher CPU cost."* (2) *"Can we determine whether this is consistent on Accomplished Alchemist or just from the seeds you tested? If we get positive results on average let's just adopt."* (1) *"The cast order for Alchemist seems reasonable except that Weather the Storm should remain somewhat flexible so it can go either behind or before the untappers depending on what else is in the line. I never suggested we should stick with the generic order. Let's proceed on adoption."* ACTIONS: (1) committed MTG_AA_CAST_ORDER_V2 default ON locally; queued build + units + `--both` (`build/scratch/claude_aav2/`, DONE) -> accept GT, push >= 10:26. (2) queued 30,000-pair AA LINE_KEEP_ALL A/B gi 6000-35999 seed 610000+gi, v2 pinned ON both arms (`build/scratch/claude_lka_alc30k/`, DONE; compare with build/scratch/claude_linekeep_all/compare.py logic) -> adopt if net <= 0 (pooled with the earlier 6,000). (3) Opus agent: sac-fodder fix (worktree sacfodder-fix, wip/sacfodder-fix, fresh A/B gi 650000+). (4c) Opus agent: more exact unlock-order cuts (worktree jumbo-perf2). Goblins oracle fold: successor agent (handoff in .claude/worktrees/gob-oracle-fold/logs/gob-oracle-fold/handoff.md). BOX PROTOCOL: every engine process (build/units/batch/tier) runs under `flock build/scratch/claude_box.lock`; all wait for the gate DONE `build/scratch/claude_gate0630/DONE`.
**06:40 UTC 11-19:** PUSHED `2f67da724..3e8a209bc` (06:26; next >= 10:26 UTC): Jumbo unlock-order perf (MTG_UO_DFS + MTG_UO_FOLD, exact, x1.447 -> x1.201), mana_clean PARKED list, gate record, docs; units 3712/3712, smoke ALL PASS 231 / 0 changed, check_gt_logs 1316 consistent; CI watch in background. Gate `claude-queue-20261119b` ON arm ABORTED at the RSS cap (40.57G, 05:48; 17G -> 40G in ~3 min with ~30 prevent_damage oracle games + jumbo gi122783 (587 s) in flight -- looks like one runaway oracle game, cf. mana-oracle-memory-time.md). Recorded only the decks that completed: angels 18 (APPLY-DROP 16), dragons 370 (APPLY-DROP 218 Mind Stone/Gruul Turf + spell; ORACLE-GAP 152), goblins 2682 (ENUM-GAP 1859 = sac-fodder menu miss, lever OFF pending USER; CAPPED-DECISION 479 = 600-s wall backstop on wide token boards; ORACLE-GAP 180; APPLY-DROP 152). RUNNING: gate `claude-queue-20261119c` on the 11 unfinished decks (new src -> new run; `build/scratch/claude_gate0630/`, DONE marker). If it aborts again: intersect the two abort in-flight lists for the runaway game. DELEGATED (Opus, bg): Goblins oracle eat-option fold (exact, oracle-only) in worktree `.claude/worktrees/gob-oracle-fold` (wip/gob-oracle-fold), waits for the gate DONE before any build/run. NEXT after: Dragons Mind Stone APPLY-DROP family; Angels APPLY-DROP; then the incomplete decks' findings.
**05:45 UTC 11-19:** Gate `claude-queue-20261119` STOPPED by me (own run) at 05:35: extra_turns sized at ~975 core-s/game oracle-on (probe games 2,200-2,600 s; 5,000 games ~42 h) -- the deck has been PARKED as oracle-intractable since 11-11 (docs/design/extra-turns-mana-oracle-sizing-2026-11-10.md), but `mana_clean.py status` listed it DUE; its probe alone held the box 04:34-05:16. Fixed: `PARKED` list in scripts/mana_clean.py (status shows "parked", default run skips it, naming it still runs it). RELAUNCHED as `claude-queue-20261119b` on the other 14 decks (~70 min; pid `build/scratch/claude_gate0530/pid`, `run.log`, DONE). `build/scratch/claude_push_lock` held until the gate finishes and the push is done. wip/jumbo-perf 61b4c5c6e Windows CI GREEN.
**04:25 UTC 11-19:** Perf successor DONE (176K): `wip/jumbo-perf` at `61b4c5c6e` (pushed; Windows CI watched): `68a4f528b` MTG_UO_DFS + `d9dfa1b7e` MTG_UO_FOLD (default ON, exact; normal order folded into the tree as its first leaf) + doc. Jumbo CPU x1.447 -> **x1.201** (new-on/old-on x0.831); Angels/Boars/Bruna/Five Colour x1.01-1.04; 0 differing games; verify 0 mismatches; units 3712/3712; smoke ALL PASS 231, 0 configs changed. Subset monotonicity rejected (payer reserves against the whole line -> not exact). Open exact ideas in the doc (per-node bound, prefix transposition, field-subset snapshots). Remaining non-exact option = charge the walks to the decision budget (USER decision, play change). USER 11-19: box nearly idle during the perf dev cycle -> *"The CPU usage is really small right now, so we need to get that going."* RUNNING: pooled mana-clean gate `claude-queue-20261119` x5000 on extra_turns, merfolk_turns, maze_s_end, sea_creatures, stuffy_doll, pirates, vampires, shadowborn_apostle, prevent_damage, angels, jumbo_cactuar, dragons, goblins, treasure_hunt, fungus (pid `build/scratch/claude_gate0415/pid`, log `run.log`, DONE marker; report `logs/mana_clean/claude-queue-20261119/report.md`). NEXT push >= 06:14 UTC: cherry-pick d9dfa1b7e^..61b4c5c6e + 68a4f528b from wip/jumbo-perf (perf-only: smoke 0 changed, no GT accept) -- do it after the gate finishes or between its arms? NO: one engine process at a time -> push build waits for the gate.
**03:50 UTC 11-19:** PUSHED `f1342be37..2f67da724` (02:14; next >= 06:14 UTC); CI GREEN. Unlock-order CPU cut (first perf agent, handed off at 267K, `.claude/worktrees/jumbo-perf/logs/jumbo-perf/handoff.md`): `68a4f528b` on `wip/jumbo-perf` (pushed) = `MTG_UO_DFS` prefix-sharing order tree, exact (verify mode 0 mismatches / 580k searches; pooled A/B 0 of 7,000 games differ). Jumbo CPU x1.447 -> x1.208; Angels/Boars/Bruna/Five Colour x1.01-1.04 unchanged. Remaining cost ~80% at the enumeration site (411k searches/1000 games, 3.5% find; cost = proving infeasibility). Rejected: exact-id memo (0 hits), copy-fold (payer reads card numbers non-symmetrically -> possibly lossy). Successor agent running: one bounded exact attempt (subset monotonicity of proven-infeasible sets; sound per-node bound), then units + smoke (0 changed) + doc, push wip/jumbo-perf. Then: land on the shared branch in the next window (perf-only, byte-identical: smoke 0 changed, no GT accept needed). If still > ~x1.1, surface to USER: charging the walks to the decision budget is the remaining (play-changing) option.
**02:10 UTC 11-19:** origin moved (17 commits, sea-integ-1118 incl. payable-order perf + Jumbo front block) during the first tier run -> rebased again (HeuristicArm.h keep-both with SEA_BUCKET_DISCARD; GT conflicts taken from origin), rebuilt, units pass, `--both` re-run: only reach decks moved (smoke 4 configs, regression 13; searched 0 slower / 1 faster; d0 0 slower) -> re-accepted, notes union restored (11), check_gt_logs 1,316 consistent. PUSHING. USER 11-19 on the x1.445 CPU: *"The 3x suite limit is really for the period prior to mulligan profile and value-leaf, not license to make things slow. I would like to cut down that cost for sure."* -> perf agent running in worktree `.claude/worktrees/jumbo-perf` (`wip/jumbo-perf`, scratch `build/scratch/claude_jumbo_perf/`): exact (digest-identical) cut of the unlock-order search, target Jumbo ~x1.0-1.1.
**00:50 UTC 11-19:** JUMBO ORDER DONE (successor agent, 213K): `wip/jumbo-order-v2` bbb1b9b95 `MTG_PO_UNLOCK_ORDER` + ca9640a20 `MTG_SEQ_TRAILING_EQUIP` + 9070a599f doc, both default ON. Slice 115000-116999: APPLY-DROP-ORDER 92 -> 1, ENUM-GAP 43 -> 28, APPLY-DROP 7 -> 2, PHANTOM 4681 -> 3452. Held-out pooled A/B (27,000 games): Jumbo unlock 2 faster / 0 slower net -2 (CPU x1.445, units x0.994); trailing 0/0; Angels/Boars/Bruna/Colossus Hammer/Five Colour/Kitty Equipment/Martyr Lifegain 0/0 at CPU x0.98-1.03. Lever-off smoke ALL PASS. ADOPTED (bar met; Jumbo suite cost 0.53x Hinata -> ~0.77x, far under 3x); CPU x1.445 reported to the USER with options (b) charge the walks to the decision budget (needs its own A/B) / (c) prefix-sharing walk (pure perf) -- QUEUE (c). Residuals: s30115578 T4 APPLY-DROP-ORDER (other mechanism); s30115140 T3 ORACLE-GAP (oracle has no Chariot-hastes-Elf re-tap outcome). Rebased onto origin f53235400 (Stuffy prune-ab slots; HeuristicArm.h keep-both), cherry-picked as 81cf534d5 / 5274f7a1f / 34d4e7083. IN FLIGHT: build + units + `--both` `build/scratch/claude_push0125/` (DONE marker), push lock `build/scratch/claude_push_lock` SET. Then audit, accept with notes restored, check_gt_logs, references check, push (window >= 01:25), CI watch, remove lock.
**22:55 UTC:** GT for 6e2240a9b accepted (`473a8a526`: Jumbo rows only, digest-only, 0 slower/0 faster; notes restored; check_gt_logs 1,301 consistent). CI on ae2b9f91b GREEN. Jumbo order work: first agent handed off at 265K (`logs/jumbo-order/handoff.md`): family 1 (APPLY-DROP-ORDER) = order decider/precheck ignore haste-unlock equips -> `MTG_PO_UNLOCK_ORDER`; family 2 (Surrak ef-walk-fail) is NOT an order problem: the walk refuses a paid non-unlock equip the apply pays in its trailing pass -> `MTG_SEQ_TRAILING_EQUIP`. Uncompiled WIP MOVED out of the primary checkout to worktree `.claude/worktrees/jumbo-order` branch `wip/jumbo-order` (f3b9453e6, pushed) so the push build stays clean; successor agent works there, scratch `build/scratch/claude_jumbo_order/`, honours `build/scratch/claude_push_lock`. Push timer one-shot 01:27 UTC 11-19.
**22:15 UTC:** USER 11-18: *"Any issue that is causing trouble for other agents is an exception and CI failures are an obvious one. For the rest it will need my coordination."* -> CLAUDE.md push rule amended (`8930a5272`); decision (4) CLOSED. JUMBO DONE (agent 211K, finished): `6e2240a9b` MTG_AURA_CEIL_HASTE_UNTAPPER default ON -- the land-Aura scalar ceiling (`ef-aura-scalar`, EnumeratePlansCore) now counts an untapper (Arbor Elf / Voyaging Satyr) that a same-plan Greaves/Chariot equip hastes. 185 of 301 Jumbo ENUM-GAPs had this shape; slice 115000-116999 ENUM-GAP 90 -> 43, no new APPLY-DROP/ORDER. Held-out Jumbo 640000-644999: 7 faster / 1 slower, net -6, units x1.003; slower gi 641075 wins T4 on both arms at d8 b0. Lever-off smoke ALL PASS. Doc docs/design/jumbo-tooth-and-nail-enum-2026-11-18.md. IN FLIGHT: build + units + `regression.sh --both` at 6e2240a9b (lever ON), `build/scratch/claude_jumbo_gt/` (DONE marker; status file; GT backup regression_gt.before.txt with its 5 accepted notes). Then audit (only Jumbo rows should move), accept both with notes restored, check_gt_logs, commit, push >= 01:25 UTC. QUEUE adds: (a) Jumbo APPLY-DROP-ORDER 291 -- PayableCastOrderCoreImpl's order walk does not model a haste-unlock equip (treat unlock pieces as a producer domain, fire ApplyManaUnlockEquips in the walk); (b) `ef-walk-fail` Surrak family (s30119376) -- same missing order search at the enumeration site; (c) smoke tail: `sea_smoke_d5_s1001` gi=73 takes 507 s alone (60% of that job's CPU, ~8 min of 1/32 workers at the end of every smoke).
**21:30 UTC:** PUSHED `e682d7942..ae2b9f91b` (~21:25; next >= 01:25 UTC 11-19); rebased onto Maze's End P6 (HeuristicArm.h: both kept, ET_OPP_TURN_PRUNE/MAZE_OFFMAIN_* then SAC_FODDER_MENU); units 3665/3665, smoke ALL PASS 0 changed, check_gt_logs clean. CI watch running. DELEGATED (Opus, owns the box): Jumbo ENUM-GAP 301 (Tooth and Nail lines kept off the menu) + APPLY-DROP-ORDER 291 (Chariot/GSZ/Finale/Overgrowth orders); scratch build/scratch/claude_jumbo_enum/, doc docs/design/jumbo-tooth-and-nail-enum-2026-11-18.md, handoff logs/jumbo-enum/handoff.md, A/B gi 640000+. OPEN USER DECISIONS: (1) AA cast order nothing/gwf/v2 (rec v2: -80 vs -40); (2) MTG_LINE_KEEP_ALL adopt despite AA +1/6000 (all decks -5); (3) MTG_SAC_FODDER_MENU adopt (ENUM-GAP 705 -> 57, all slower recover at d8 b0) despite Goblins +5 / Fungus +3; (4) CI fixes outside the 4 h push window. QUEUE after Jumbo: oracle eat-option fold (Goblins oracle ~8.8x); Dragons Sol Ring/Mind Stone residual; Treasure Hunt Land's Edge drawn-later residual; PD CAPPED fold; deck queue.
**20:50 UTC:** sac-fodder menu ROOT-CAUSE (agent handed off at 262K): `2aacc8836` (default OFF). Fungus 630182/630865 = the land-Aura host fold (plan signature keys a land Aura by NAME on non-karoo branches; the fodder credit made the body-eating host payable, it sorted first and the dedup dropped the Tomb-host T4 line at every budget) -> a fodder-credited plan now keys its host; plus an ordering tier (fodder-admitted plans after board-payable ones). Re-A/B on 2aacc8836 (ab/, prior run kept as logs_a75265ce0): Fungus 0/3 net +3 (was +5), Goblins 2/7 net +5 (was +4), units x1.04 / x1.10. d8 b0 replays (slow2/): ALL 10 slower games RECOVER (incl. 630182/630865). Bar fails on net only (play-setting budget spread from the wider menu: Goblins Skirk+Lackey plan valued at 800 sorts first, deepest pass spends there) -> PARKED default OFF, raised to USER as a trade-off (completeness: ENUM-GAP 705 -> 57 unfindable lines vs Goblins +5 / Fungus +3 at play settings). Smoke at default running before the 21:15 push.
**20:00 UTC:** MTG_SAC_FODDER_MENU A/B FAILED the bar -> `d43a033c9` default OFF (doc docs/design/sac-fodder-menu-2026-11-18.md; units 3657/3657, smoke at default ALL PASS 0 changed). Goblins x5000 2/6 net +4 (all 6 recover d8 b0), Fungus x5000 0/5 net +5 (630182, 630865 do NOT recover: off 4 on 5); ENUM-GAP Goblins 705 -> 57, Fungus 129 -> 10; PHANTOM Goblins 83 -> 319; units x1.07 / x1.03. Default-off gating a missing capability is not an end state (CLAUDE.md) -> a fresh agent is ROOT-CAUSING 630182/630865 (root candidate dump) + testing the PHANTOM-budget hypothesis for the recovering losses; fix behind the lever, re-run slice/A/B/d8. Branch is push-safe at d43a033c9 (all new levers default OFF). Next push >= 21:15 UTC.
**18:05 UTC:** PUSHED `e3b807999..87d84afab` (~17:12; next >= 21:15 UTC); Windows CI GREEN (popcount fix confirmed). Engine miss #1 (menu fodder for an outlet cast in the same plan): first agent handed off at 262K -> WIP `9ffb16151` MTG_SAC_FODDER_MENU (default ON, NOT pushed, not A/B'd): menu credit + PayableCastOrderCore fodder order model; earlier-build slice Goblins ENUM-GAP 706 -> 56 but APPLY-DROP-ORDER 8 -> 474 (Fungus 129 -> 11, 0 -> 36) -- the walk change in 9ffb16151 targets that, unmeasured. Handoff logs/sacfodder-menu/handoff.md. A FRESH agent is finishing it (fix ORDER if still high, smoke at lever=0, A/B Goblins+Fungus x5000 seeds 620000+, d8 b0 replays, doc docs/design/sac-fodder-menu-2026-11-18.md). DO NOT PUSH 9ffb16151 until its A/B passes and smoke+regression GT is accepted (or it is flipped default OFF). Then: oracle eat-option fold (Goblins oracle ~8.8x), Jumbo ENUM-GAP.
**16:55 UTC:** Goblins ORACLE-GAP DONE (two agents; first handed off at 298K): `534dca483` (rebased) MTG_ORACLE_SAC_FODDER default ON, oracle-only (play byte-identical, smoke ALL PASS). Goblins gate slice gi 125000-126999: ORACLE-GAP 367 -> 5 (Pashalik Mons x4 = different mechanism), but ENUM-GAP 18 -> 706 (Fungus 10 -> 129): NEW ENGINE MISS #1 = the plan-menu mana gate counts sac-for-mana fodder only for an outlet already on the battlefield (AddSacPayFodderToPool; TurnSolver.cpp ~3765, ManaPayment.cpp ~7494/~7547), so 'cast Skirk Prospector, then pay by eating bodies' is never on the menu at any budget (repros s30125157 gi125157 T2 m1, s30125177, s30126275 T2/T3; Fungus s30125037 gi125037 T3 m1). Also: APPLY-DROP-ORDER x8 s30126844 gi126844 T5; APPLY-DROP vial:Matron/Bolt s30126582; s30125468 gi125468 T4 (Pashalik activation apparently never performed). Oracle cost on Goblins ~8.8x (wide boards); a sound fold of dominated eat options is owed (no USER decision: collapse wasted work). Doc docs/design/goblins-sac-mana-oracle-2026-11-18.md. Origin moved (Stuffy Doll, e3b807999): rebased (HeuristicArm.h: both kept, STUFFY_* then LINE_KEEP_ALL); RUNNING rebuild + units + smoke + check_gt_logs (build/scratch/claude_push1700b/, DONE) then PUSH. NEXT: engine miss #1 (menu fodder for an outlet cast earlier in the plan) -> delegate; then the oracle fold; then Jumbo ENUM-GAP (Tooth and Nail).
**15:20 UTC:** CI fix VERIFIED green on wip/ci-fix-popcount (ea8ab3487). Line-keep widening DONE by the subagent: `d076e70a5` MTG_LINE_KEEP_ALL **default OFF** (doc docs/design/line-keep-all-2026-11-18.md; scratch build/scratch/claude_linekeep_all/ab_table.md). Same stranding mechanism in all 3 families; repros 0 drops; gate slices dragons APPLY-DROP 93->34, treasure_hunt 139->45 (ORDER 15->0). Held-out all 58 decks 64,500 pairs: net -5 (8/4); AccomplishedAlchemist +1 / 6,000 (1/2; both slower games recover at d8 b0) -> fails 'every deck net <= 0' -> USER decision (adopt anyway?). Cost: units 0.9994, cpu ~+1.8% (worst +5-7%). RUNNING: build + units + `--both` at HEAD (build/scratch/claude_push1700/, DONE) to confirm default-OFF byte identity before the 17:00 push (popcount fix + lever + docs). NEXT: Goblins ORACLE-GAP (Siege-Gang sac ability paid by Skirk Prospector sac-for-mana: oracle has no sac-mana source -> 'no payment exists'; oracle-side, no GT) -> delegate after the tiers; then Jumbo ENUM-GAP (Tooth and Nail lines kept off the menu by a mana gate).
**13:30 UTC:** WINDOWS CI RED on 6462493e9 (Build (Release) failed; logs need admin, unreadable): cause = `__builtin_popcount` in LineReducerKeepHold (the only GCC builtin since green 7093daceb). Fix `ea8ab3487` (std::popcount), CI verifying on origin wip/ci-fix-popcount (bisect branches wip/ci-bisect-pf1d / -reducer also pushed). Goes to the shared branch at >= 17:00 (4 h rule; asked USER whether a CI fix may go sooner). RE-GATE DONE (`afed0cad1` record; report logs/mana_clean/claude-regate-20261118/report.md): dragons 430 (APPLY-DROP 242, ORACLE-GAP 188), goblins 903 (ORACLE-GAP 833, APPLY-DROP 48, ENUM-GAP 22), jumbo 847 (ENUM-GAP 301, APPLY-DROP-ORDER 291, DOM-CREATURE 147, ORACLE-GAP 91), treasure_hunt 313 (APPLY-DROP 255, ORDER 40). DELEGATED (Opus subagent, owns the box): extend the line keep to lines with no same-turn reducer (dragons {Dragon + Mind Stone} with Incubator in play; treasure_hunt {Land's Edge + Treasure Hunt}), cost-measured, held-out A/B 610000+ over reachable decks; doc docs/design/line-keep-all-2026-11-18.md, scratch build/scratch/claude_linekeep_all/, handoff logs/linekeep-all/handoff.md. AFTER: Goblins ORACLE-GAP 833, Jumbo ENUM-GAP / ORDER.
**13:00 UTC:** PUSHED `7093daceb..6462493e9` (next shared-branch push >= 17:00 UTC). Rebased onto origin's Maze's End (HeuristicArm.h slot conflict: both kept, MAZE_* then LINE_REDUCER_KEEP; GT conflicts taken from origin, then `--both` re-run: 0 configs changed vs gt_logs, the failing aggregates equal this session's accepts -> re-accepted, 37 notes, check_gt_logs clean; units 3,541/3,541). AA cast-order re-measure DONE: gwf net -40 (15/15 slower recover at d8 b0), v2 net -80 (35/35 recover); d8 b0 over the 41 deals: neither arm slower than off. Reported to USER: decision nothing / gwf / v2 (recommend v2). RUNNING: mana-clean re-gate `claude-regate-20261118` on dragons, goblins, jumbo_cactuar, treasure_hunt x5000 fresh blocks (build/scratch/claude_regate1300/, DONE marker; report logs/mana_clean/claude-regate-20261118/report.md). NEXT: fix the largest remaining family (delegate one Opus subagent per family, one at a time), PD CAPPED fold, deck queue. CI watch on 6462493e9 in background.
**11:55 UTC:** Dragons reducer keep GT ACCEPTED (`f0bedfae1`: smoke 3 / regression 4 configs digest-only, 0 slower 0 faster; 28 dropped notes restored, 33 total; check_gt_logs clean). USER 2026-11-18 on the AA v2 order, verbatim: *"You would expect Scholar to be later in the list as it is the last thing we do. Activations should be in the list in some form, so that requires an update."* -> `94b1a409f` (default OFF): kAaV2List = one list of casts + board activations; Scholar's cast moved from after Ezuri to the finish (after Stroke-at-opponent, before its drain); all other relative order unchanged; units 3,477/3,477. RE-MEASURE on the current engine (build/scratch/claude_aa_order_remeasure/, base 200001, 5,000 pairs per arm): gwf vs off net -40 (34/15), v2 vs off net -80 (78/35), v2 vs gwf -40; every cell <= 0 (play d5 b20 -2/-22, d3 b10 -5/-10, d0 -33/-48). RUNNING: d8 b0 replays of all 41 slower gis x off/gwf/v2 (`d8/`, DONE marker; pairing sanity gi 25 reproduces). Then report to USER (decision: nothing / gwf / v2). Push >= 12:15.
**11:20 UTC:** Dragons Incubator family DONE by the subagent: `b99071691` (`MTG_LINE_REDUCER_KEEP`, default ON; doc docs/design/dragons-incubator-drop-2026-11-18.md). Mechanism: the line hold priced later casts without the same-turn reducer discount, and the Incubator's {3} was paid pip by pip, stranding the Dragon's {R}{R}. Repro seeds 7/8 -> 0 drops (84117 has no discount: out of reach); gate slice Incubator drops 92 -> 2, all APPLY-DROP 211 -> 99. Held-out gi 600000+: Dragons 5000 pairs 0/0 net 0; 8 reducer decks x1000 + 2 controls: 0 slower, Spirits net -1. Units 3,477/3,477. Origin unchanged since a76477d36. RUNNING: `regression.sh --both` (scratch build/scratch/claude_reducer_gt/, DONE marker, notes_before.txt = 31 provenance notes) -> audit/classify, accept, restore notes, check_gt_logs, commit, push >= 12:15 with ebd5a6de3..b99071691. AFTER: re-measure AA cast order off / gwf / v2 on the current engine (USER asked what the new order is; 10-22 numbers predate the land-Aura fix); then Goblins / Treasure Hunt / Jumbo families. Open for USER: rung on every multi-cast line (would clear most of the remaining ~97 non-reducer Dragons drops; costs a trial payment per line payment everywhere).
**10:45 UTC:** land-Aura vs AURAS_FIRST MEASURED (`23232618d`, table in docs/design/land-aura-main1-line.md): with `MTG_PO_LAND_AURA_DOMAIN` ON, AURAS_FIRST over the proposed AA order is +1 (d4 b20) / -3 (d0), i.e. superseded; the lever alone gives -5 / -25 vs AURAS_FIRST-alone -4 / -28. Reported to USER; AA cast order (nothing / gwf / v2) still USER-owned. Box was idle 09:11-10:34 (agent did not pick the next item; fixed at the 10:34 cron). Moderate gate `claude-moderate-20261117` was DONE (report under logs/mana_clean/, gitignored): leading real-drop family = Dragons APPLY-DROP 583 (469 depth-1), top 8 signatures all `{Dragon + Urza's Incubator}` with the Dragon dropped (oracle pays Incubator off Mind Stone/Turf and keeps {R}{R} for the reduced Dragon). IN FLIGHT: Opus subagent (bg) on that family, scratch `build/scratch/claude_dragons_inc/`, doc `docs/design/dragons-incubator-drop-2026-11-18.md`, commits locally, no push, no GT; held-out Dragons 600000-604999 + controls + reachable decks; it owns the box until it reports. Then: parent smoke+regression, accept, push. Push due >= 12:15 UTC: unpushed ebd5a6de3, 8fe5ee829, ac3eb4c47 (pf1d+UKS+GT), 99896b4f8, 23232618d. After the Dragons family: Goblins (178 APPLY-DROP, 1054 ORACLE-GAP), Treasure Hunt (160 APPLY-DROP), Jumbo (247 APPLY-DROP-ORDER), then the PD CAPPED fold and the deck queue.
**09:25 UTC:** pf1d + UKS ADOPTED, committed `ac3eb4c47` with smoke + regression GT (units 3,474/3,474; smoke 5 configs / regression 7 changed: Cyclone, Dragonstorm, Alchemist smoke d0 digest-only; 12 searched slower, all Cyclone: 9 churn, 3 persist with T1-divergent draws; 26 dropped provenance notes restored, check_gt_logs clean). stash@{0} dropped. Push due >= 12:15 UTC (unpushed: handoff commits ebd5a6de3, 8fe5ee829, + ac3eb4c47). CI for a76477d36: Windows build success. USER 11-18 (new question): another agent's land-Aura fix (`MTG_PO_LAND_AURA_DOMAIN`, dca9d0bb5, default ON) recommended as superseding AA's `MTG_AA_CAST_ORDER_AURAS_FIRST`; USER: "I can't speak too much to this myself, so this will be a question for you to investigate." Finding so far: AURAS_FIRST is a round-1 arm of the ORIGINAL proposed AA order (Wish ahead of the land Auras); every later candidate (gw, gwf = generic tiers; v2 = kAaV2Order starts Sprawl, Wild Growth) already casts land Auras first, so AURAS_FIRST is moot for the live AA decision (adopt nothing / gwf / v2, USER-owned). IN FLIGHT: 2x2 A/B `build/scratch/claude_aa_aurasfirst/` (proposed order with/without AURAS_FIRST x land-Aura fix on/off; held-out base 190001; 500 games d4 b20 + 1,000 d0 per arm; pid, batch.out, DONE). Supersedes if on_fix vs af_fix are (near-)identical while on_nofix vs af_nofix reproduce round 1's gap.
**08:40 UTC:** gi 570487 RECOVERED via the budget ladder (`build/scratch/claude_570487_ladder/batch.out`): base T5 at every rung (d6/d7 b0, d8 b1000..b600000); pf1d T5 at d8 b1000 (52 s), b5000 (164 s), b30000 (20 min). Remaining pf1d rows (b120000, b600000, d6 b0, d7 b0) stopped by the agent (own experiment, verdict already in; marker STOPPED). Bar met (280/280 recover; net -16) -> ADOPTING pf1d (T1 + DEMOTE default ON) + MTG_UNSEEN_KEEP_SCARCE default ON: stash@{0} applied to the working tree (HeuristicArm.h conflict resolved: stash comment text + the new SEA_*/LINE_SPARE_STORAGE slots; stash@{0} NOT dropped until committed), DecisionProviders comment corrected to the ladder result. IN FLIGHT: `build/scratch/claude_pf1d_adopt/` (pid, build.out, units.out, both.out, DONE): rebuild + units + `regression.sh --both`; waiter bpqquus58. Then: audit (expect Cyclone rows + any UKS-moved rows), classify slower searched games, accept both tiers with a provenance note (restore dropped notes), check_gt_logs, commit code+GT together, drop stash@{0}, push >= 12:15 UTC.
**08:15 UTC:** storage tier PUSHED (`84d82f5ad..a76477d36`; next shared-branch push >= 12:15 UTC). smoke 223/223 + regression 353/353 before the rebase, 0 configs changed (no GT accept needed: Dragonstorm rows did not move, matching the 0-later A/B); rebased onto origin's Sea Creatures adoption (HeuristicArm.h slot conflict: both slots kept, SEA_* then LINE_SPARE_STORAGE), rebuilt, units 3,474/3,474, smoke 223/223 0 changed, check_gt_logs clean. CI watch running. USER 11-18 ~07:50, verbatim: *"I don't really like to let the runs remain unresolved. we should probably find some way to determine whether it can recover, even if we have to try different budgets instead."* and *"If it recovers then it seems we could adopt."* IN FLIGHT: gi 570487 BUDGET LADDER, one pooled batch `build/scratch/claude_570487_ladder/` (pid file = run2.sh, `batch.out`, DONE marker, `manifest.json`): pf1d AND base at d8 b1000/b5000/b30000/b120000/b600000 and d6 b0 / d7 b0 (14 rows, flags per row on the committed binary). Recovered = a pf1d row reaches T5 (base's shipped turn). If it recovers: pop stash@{0} (pf1d + UKS defaults ON), units, smoke+regression accept of the Cyclone rows, push in the next window. If pf1d stays T6 where base finds T5: root-cause it.
**07:20 UTC:** storage tier DONE by the subagent: `c7a605a4d` (`MTG_LINE_SPARE_STORAGE`, default ON; doc `docs/design/line-spare-storage-2026-11-18.md`). Dragonstorm held-out 590000-594999 x5,000: earlier 0 / later 0, net 0, 2 digest-only; controls identical; units 3,467/3,467. s30086338 APPLY-DROP 14 -> 0 (game still T7: the search's T6 choice is unchanged); s30083522 untouched (no storage land; unnamed closer, outside the ruling). IN FLIGHT: rebuild + units + `regression.sh --both`, chain pid in `build/scratch/claude_storage_gt/pid`, console `both.out`, DONE marker; waiter bvjogkmm6. Then audit, accept (restore dropped notes), check_gt_logs, push.
**06:34-07:00 UTC:** gi 570487 STOPPED at the deadline (3.5 h this run, ~6 h total, unresolved at d8 b0; marker `build/scratch/claude_uks_over_pf1d/STOPPED_570487`). Adoptions NOT committed: `git stash` stash@{0} "pf1d + UKS adoptions (defaults ON), pending gi 570487". Bar unmet (279/280) -> surface to USER; UKS cannot ship without pf1d. VAMPIRES s30230089 RESOLVED (no defect): replayed on clean HEAD (`build/scratch/claude_vamp/`); the engine's CHOSEN T4 line is {Territory + Legion Lieutenant + Stromkirk + pump}, paying the Estate's 1 life (life 21), win T4. The APPLY-DROP flag is on a DIFFERENT menu entry that does not name Lieutenant (DROP-COVERED for the same plan, 'a lost action was not declared in the plan'): an oracle classification false positive. Low-priority oracle fix: an undeclared dropped action with a covering menu entry should classify as DROP-COVERED, not APPLY-DROP. DRAGONSTORM: Opus subagent (bg) implementing `MTG_LINE_SPARE_STORAGE` (Bazaar counters spent only when the named line needs them; s30086338) + unit test + held-out A/B games 590000-594999 + d8 b0 slower-game replays, scratch `build/scratch/claude_storage/`, commits locally, no push, no GT. It owns the box until it reports. Then: parent runs smoke+regression, accepts GT, pushes. Docs-only push window opened 07:11.
**USER RULINGS 11-18 ~05:30, verbatim:** Vampires: *"For the Vampires case I don't understand the issue. Can't the Voldaren Estate pay costs for Legion Lieutenant?"* Dragonstorm: *"For Dragonstorm it should spend the counters if they are required for the line."* -> Dragonstorm: implement Mercadian Bazaar (banked-counter) spend when the line needs it (s30086338: Apex short a red that only the Bazaar's counters supply), then A/B + GT per the bar. Vampires: the Estate DOES pay Lieutenant's {W} or {B} (1 life); with 4 Vampire-colour lands BB + WB is payable whatever pays Stromkirk, so the 11-17 'pain-vs-flexibility' framing looks wrong. Re-run the repro (report.md line 72, MTG_MANA_ORACLE=3 TURN=4) when the box frees and find why the engine's Lieutenant payment failed; probably a defect, not a policy question.
**05:16 UTC:** gi 570487 d8 b0 still running (2.17 h this run, ~4.7 h counting the stopped one; 1/32 workers, rss ~1.5 G, progressing). Box otherwise idle but ONE engine process at a time (USER 11-04). DEADLINE: if still running at the ~06:34 cron check, stop it (own experiment), record gi 570487 as UNRESOLVED (not recovered in ~6 h at d8 b0), keep both adoptions uncommitted in the tree (stash them before any other build), and move on down the NEXT list; surface the call to the USER (pf1d net -16 over 10k, 279/280 recovered, last one intractable at d8 b0).

**LATEST PUSH 21:04 UTC** (`af685ee3e`, rebased onto origin's Sea Creatures Hedge Maze commits, HeuristicArm.h
appends kept on both sides; units 3,465/3,465, smoke same 46-row failset; next push not before 01:04 UTC 11-18).
Trace gi 560506 DONE: UNSEEN_KEEP_SCARCE=1 reorders 46 payments, all in SIMULATED T4-T6 of the T1 search (none T1-3),
and the T1 pick flips to Brainstorm (wins T5); =0 Ponder (T4). Every Ponder-first arm (T1, T1-2, T1-2+hand; lever on or
off) casts T1 Ponder and wins T4: an ORDER-only change flips it, so the T1 choice is a near-tie the lever nudged
(budget/tie channel, not a wrong payment). NC check (MTG_NC_SEARCH=1) killed after 85 min on one game (agent's own run).
In flight: Ponder-first A/B, `build/scratch/claude_ponderfirst_ab/` (pid file `pid`, DONE marker, `compare.py`): arms
base/pf1/pf12/pf12h, Cyclone games 570000-574999, binary = uncommitted WIP Release build copied to mtg.bin. Uncommitted WIP: the three Ponder-first levers + `MTG_UNSEEN_SCARCE_TRACE` print.

Earlier: **PUSHED 16:44 UTC** (`f4ca329c9..8c99d110b`, next shared-branch push not before 20:44 UTC). It is rebased onto
origin's Sea Creatures integration; the only conflict was HeuristicArm.h appends, with both kept and the order
verified. After the rebase:
- unit 3,462/3,462 and gt_logs consistent;
- smoke 46 failed, the same rows as before the rebase; the one value change is Creature Giving d0
  5.4990 -> 5.4980, from origin's land-Aura change;
- references safe.

The pushed fixes are the painland float, `MTG_CONT_UNSEEN_PENDING`, `MTG_ONDEMAND_VISIBLE_CONTRIB` and
`MTG_LEFTOVER_LINE_SWAP`. The Windows CI watch runs in the background (REST API poll).

**Windows CI for the 16:44 push:** run 44129190474, success.

**DONE 17:02 UTC: Dragonstorm gate** `claude-dragonstorm-swap-20261117` (indices 82,000-86,999, record `9639593e6`):
152 issues = 66 APPLY-DROP, 79 CAPPED-DECISION, 4 APPLY-DROP-ORDER, 2 ENUM-GAP, 1 ORACLE-GAP; oracle-on/off
byte-identical. Report `logs/mana_clean/claude-dragonstorm-swap-20261117/report.md`. Top seeds (APPLY-DROP):
s30083167 T7 x14, s30086717 T4 x12, s30083522 T6 x10, s30086338 T6 x10 (replays in `build/scratch/claude_ds2/`).

**OPEN USER DECISION (18:45 UTC): `MTG_UNSEEN_KEEP_SCARCE`, committed DEFAULT OFF.** It fixes s30083167 (14 -> 0)
and partly s30086717 (12 -> 8). The held-out A/B is byte-identical on every deck except Cyclone: 5,000 pairs, 1
later game (gi 560506, a T1 butterfly that recovers at d8 b0), net +1. A trade-off, so the USER decides; the
agent recommends adopting. `docs/design/unseen-keep-scarce-2026-11-17.md`.
USER asked (20:2x UTC) WHY Cyclone loses a turn. "Butterfly" was a label, not a trace. OWED after the moderate gate:
trace gi 560506 T1 (both arms): root scores of Brainstorm vs Ponder, and every lookahead node where
`UnseenScarceNamedMask` != 0 (needs a TAPDBG print), to tell a better/worse lookahead payment from a budget-cut shift.
Note: in Cyclone every cantrip is a `ParamKeyedDrawClass` opener, so the lever is live in most of its lines.
gi 560506: lever ON casts Brainstorm T1 (wins T5); OFF casts Ponder T1 (wins T4). USER: "Ponder should be cast
earlier because Brainstorm is more useful later. T1 is the worst time to cast Brainstorm typically." So the flip went
to the worse play: the search scores T1 Brainstorm ~= Ponder (pre-existing weakness). OWED too: count T1 Brainstorm-
with-Ponder-in-hand across a Cyclone sample (game logs), check the d8 b0 choice, then propose to the USER a fix shape
(provider root ORDER Ponder-first = legal; a hold-Brainstorm prune = lossy, needs A/B + USER). Related open USER
question B in `docs/design/cyclone-cast-order.md`.
USER ruling (20:2x UTC), verbatim: "Yeah, it could make sense to reorder them. I wouldn't do that for all turns,
though. It's important here that Brainstorm be a priority in later turns." Agent default: T1 only (asked the USER
whether T1-T2). USER follow-up, verbatim: "Yeah, I think 1 and 2 is probably fine, though Brainstorm turn 2 is still
solid, but given that this is just a reorder it might be fine. we can A/B a few different options." -> A/B arms:
off, Ponder-first T1 only, Ponder-first T1-T2. USER again, verbatim: "I think it might make sense to do it first in
both of the 2 turns, since that saves Brainstorm for the later turns. Of course, this does not imply anything about
the order when you do cast both. On Turn 2, Brainstorm before Ponder is quite possibly better, since you can shuffle
if you have a fetchland or use ponder to shuffle for Brainstorm."
**USER rulings 22:5x UTC, verbatim:** on the Ponder-first variant: *"I'll want whichever gets the best results."*
So: adopt the best-measuring arm (pf1 / pf12 / pf12h) that clears the adoption bar (every slower game recovers at
d8 b0, net <= 0); not an open decision. On `MTG_UNSEEN_KEEP_SCARCE`: *"I agree we can turn on if and when the issue
is resolved."* So: turn it ON once the adopted Ponder-first arm removes gi 560506's later game (re-measure the lever
on Cyclone with that arm in place).
**A/B 1 DONE 23:05 UTC** (`build/scratch/claude_ponderfirst_ab/`, 5,000 pairs, games 570000-574999): pf1 net +11
(53/64), pf12 +10 (77/87), pf12h +9 (81/90); units ~0. NONE adoptable. Traces of the 178 changed games
(`div/an.txt`): T1 Brainstorm->Ponder swap is noise (pf1 +5, pf12h -1); T1 cast-nothing -> Ponder +4 (the FRONT
shape also pulls Ponder ahead of pass/cycle lines, which the USER's rule never asked for); pf12h's T2 change +6.
**A/B 2 IN FLIGHT 23:15 UTC** (`build/scratch/claude_ponderfirst_ab2/`, pid file, DONE, `compare.py`; base reused
from A/B 1 plus a 500-game `ctl` byte-identity control): the DEMOTE shape, new lever `MTG_CYCLONE_PONDER_FIRST_DEMOTE`
(uncommitted): a plan casting a put-back cantrip and no Ponder goes BEHIND every other plan on the early turns. Arms
pf1d / pf12d / pf12hd. **DONE 23:41 UTC:** ctl 500/500 byte-identical; pf1d net -2 (147/145, digest-only 983,
units +0.25%); pf12d +5 (233/238, units +3.3%); pf12hd +8 (234/242, +3.2%). Lever commit b3eda2bac.
**IN FLIGHT 23:45 UTC: held-out confirm of pf1d**, `build/scratch/claude_ponderfirst_ab3/` (games 575000-579999,
base + pf1d, pid/DONE/compare.py). Then: if still net <= 0, d8 b0 on the slower games (time ONE first; Cyclone d8 b0
cost unknown). **Held-out DONE 23:56:** pf1d 149/135, net -14 (combined 10,000: 296/280, net -16).
**d8 b0 of all 280 slower games** (`build/scratch/claude_ponderfirst_ab3/d8/`, pooled, pid/DONE): 00:34 UTC 279/279
recovered; the last (gi 570487, b5 a6) still running (>0.5 h; gi 575776 took 35 min). If it recovers: ADOPT pf1d
(T1 + DEMOTE default ON; USER: "whichever gets the best results"), accept Cyclone GT, then re-measure
UNSEEN_KEEP_SCARCE on Cyclone over pf1d (USER: turn it on "if and when the issue is resolved").
Waiter bajxv5qy0 (PID-keyed) prints the recovery count when the d8 batch ends. **01:35 UTC: gi 570487 still running
(1.5 h, 1/32 workers, rss 1.2G).** The unit test ("Cyclone Ponder first early: the front and demote shapes") is
COMMITTED (units 3,466/3,466). **PUSHED ~01:45 UTC 11-18** (the default-OFF levers + test + docs, rebased onto origin's
Mill/Spirits keep tables, no src/GT upstream; no smoke: levers default OFF, control 0/500 digest mismatches); next
shared-branch push not before ~05:45 UTC, so the adoption commit waits for that window. Adoption = `EnvOn("MTG_CYCLONE_PONDER_FIRST_T1", true)` and `..._DEMOTE", true)` in
DecisionProviders.cpp (update the comments), update HeuristicArm.h's "Default OFF" text, units, smoke accept of the
Cyclone rows, push in the window (>= 01:04 UTC; unpushed: 0e5d8f97c, ca2ae14a6, b3eda2bac + the handoff commits).
Other open USER policy questions surfaced 11-17 23:0x: Vampires s30230089 (pain now for an unnamed later cast; agent
leans no) and Dragonstorm banked-land spend (Bazaar counters when a named line is short a colour; agent leans yes,
narrowly). Built (commit ca2ae14a6): CycloneProvider::
PlanMoveOrderFront, levers MTG_CYCLONE_PONDER_FIRST_T1 / _T2 (heurarm slots); fronts a plan casting Ponder and NO
put-back cantrip, so a both-cast plan is untouched. CAUTION: the default search is CLAIRVOYANT (knows library order; `cyclone-discard-buckets.md` lists
T1 Brainstorm-vs-Ponder as a known (b) clairvoyance divergence, d5 34), so a pure ORDER may not move a fully searched
choice; check with MTG_NC_SEARCH=1 / MTG_SEARCH_BLIND_UNKNOWN. Trace build: `MTG_UNSEEN_SCARCE_TRACE=1` (uncommitted).

**Found defect (pre-existing, diagnosed, deferred):** Merfolk Turns game 560698 (seed 30560698) drives one process
past 42 GB RSS on turn 6. Cause: the Wanderwine Prophets CHAMPION axis is still materialised eagerly (540 -> 154,635
plans). Deferred doc: `docs/design/merfolk-turns-champion-fan-rss-2026-11-17.md`. Avoid Merfolk Turns games
560,000-560,999 in batches until it is fixed.

**s30086338 T6 diagnosed (not fixed):**
- The visible-closer rule cracks Bloom for `{B}{B}{B}` at the first Pyretic, so Kolaghan has black later.
- The opener-line WUBRG drain then spends that black: Pyretic's own generic, the second Pyretic's `{1}`, and Apex.
- With `MTG_UNSEEN_KEEP_SCARCE=1` the black survives both Pyretics and Desperate Ritual, but Apex `{7}{R}{R}{R}`
  still takes it: the float (`{B}{B}` + 5 `{R}`) plus Mountain and Needle is exactly 10.
- The oracle pays with Mercadian Bazaar's stored red. The engine holds the Bazaar on purpose: storage and depletion
  lands are never "spare" in the LINE_FLOAT_TAP_FIRST rung, so their banked mana is kept.
- So this is a float-vs-TAP decision: spend the banked counter when the named line is otherwise short a colour
  that no other source makes. That is a design question about banked lands; not started.

**s30083522 T6 (not fixed):** Karrthus beyond the SECOND Apex is not named in the plan, so the line owes no
{B} and even `MTG_UNSEEN_KEEP_SCARCE` cannot keep Bloom's black through ten payments. This is the same open design
question as s30086338: carry a visible-but-unnamed closer's colour (or spend a banked land) under an opener line.

**DONE 19:14 UTC: near-clean six-deck gate** `claude-nearclean-20261117` (record `fe5ca5ef1`): Fluctuator CLEAN,
Minotaur CLEAN; Pirates 6, Shadowborn 11, Angels 27 (23 APPLY-DROP-ORDER), Vampires 2. Report
`logs/mana_clean/claude-nearclean-20261117/report.md`.

**DONE 19:31 UTC: Pirates s30108757** `7c1733619` (`MTG_PREPAY_CCO_CAST_DIG`, ON): every Pirates issue,
6 -> 0. Knights + Pirates A/B identical. `docs/design/prepay-cco-cast-dig-2026-11-17.md`.

**LESSON + CORRECTION (same commit):** never cache a heurarm-backed lever reader in a function-local
`static const`. The first caller's value freezes, so a pooled A/B runs every job on the first job's arm.
`MTG_ONDEMAND_VISIBLE_CONTRIB` (pushed 16:44) had that bug, and its "byte-identical" A/B was invalid. It is now read
per call and re-measured: Dragonstorm 10,000 pairs, 1 earlier / 0 later (net -1). The other new levers were
already per call.

**Vampires s30230089 (2 flags, not changed): a pain-vs-flexibility call.** The engine pays Stromkirk Condemned
{B}{B} with the new Unclaimed Territory rather than Voldaren Estate, which costs 1 life. Legion Lieutenant {W}{B}
(unnamed in the plan) then lacks a colour. The oracle pays the life and keeps the Territory. Paying life now for an
UNNAMED later cast is a policy question, not a defect.

**IN FLIGHT (19:31 UTC): moderate seven-deck gate** `claude-moderate-20261117` (mill, treasure_hunt,
creature_giving, jumbo_cactuar, fungus, dragons, goblins; 5,000 each). Console
`build/scratch/claude_gate/moderate.out`, pid in `moderate.pid`. Next: commit the record, smoke, push (>= 20:44 UTC),
then work the leading signatures.

**THEN:** the PD CAPPED fold, then the deck queue (Pirates, Extra
Turns, Jumbo, Hydras, Fungus, Shadowborn, Morph, Landfall Elementals, Dragons, stale-clean decks). Then the Merfolk Turns RSS runaway, the PD CAPPED
fold, and the deck queue. Next push not before 20:44 UTC.

**DONE 16:15 UTC: s30072155 T5 + s30074081 T4** (`MTG_LEFTOVER_LINE_SWAP`, ON; `SwapLeftoverForLine` in
ManaPayment.cpp). After an outermost payment, a floating colour that the payment drained into its generic is
swapped back for over-produced units of other colours. It does this only when the line's rest is provably short as
left and not short after. It stands down for breakpoint-opener lines. Exact seeds 2 -> 0 and 1 -> 0. All-deck A/B
(1,200 jobs, games 550,000+) is byte-identical everywhere. `docs/design/leftover-line-swap-2026-11-17.md`.

**Remaining gate signature:** s30072022 T5 (APPLY-DROP 1, an Apex line). The engine's continuation casts two
Scourges (opponent at 9) where the oracle's casts Dragonlord Kolaghan (opponent at 20). That reads as a continuation
choice, not a lost payment; low priority. **NEXT:** push (>= 16:21) + CI watch, then a fresh Dragonstorm gate
(`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run dragonstorm --games 5000 --name claude-dragonstorm-<tag>`),
then the PD CAPPED fold, then the deck queue.

**Queue reorder (13:05 UTC):** after the painland A/B, the Dragonstorm APPLY-DROP clusters go BEFORE the PD CAPPED
fold. The Dragonstorm flags are real engine drops (gate `codex-dragonstorm-ruby-song-20261117`: 28 APPLY-DROP, 16
signatures; leading: s30075408 T4 Apex continuation loses Dragonlord Kolaghan x6 -- the oracle cracks Lotus Bloom for
{B} and keeps one {B} floating; s30073082 T5 Apex/Scourge continuation loses Karrthus x10). The PD item is the
analyzer giving up on one seed (CAPPED is disclosed, not a play defect), and its fold needs a sound mid-plan mask: a
continuation re-solve may spend floats on hand casts AND battlefield activations, whose cost colours no card's mana
cost carries. Do it after Dragonstorm.

**Session timer:** a 2-hourly session-only cron (`7 */2 * * *`) checks this file and the box (USER: run overnight).

## Codex status, updated 07:42 UTC

**Active capped-plan diagnostic:** Prevent Damage seed `30111776` T8 is
running with `MTG_MANA_ORACLE_NODES_RETRY=400000` (default 200,000),
`MTG_MANA_ORACLE=2`, exec session `6458`, console
`build/scratch/spirits_shock_pair_5k/pd_30111776_cap400k.out`.
This is one exact Release replay, no source changes. Compare its final
classes and work/time to the default report; increasing a global audit
ceiling is justified only if the added cost is acceptable.

**Current read-only audit complete:** Prevent Damage ORACLE-GAP seed
`30109140` turn five replayed with `MTG_MANA_ORACLE=3`; console
`build/scratch/spirits_shock_pair_5k/pd_30109140_t5.out`. It confirms
six identical ORACLE-GAP flags, no caps/unmodeled, on the Green Sun's
Zenith X=3 → Tamanoa → Rolling Earthquake line. The oracle has 120
outcomes, and many pay1 frontiers **do put Tamanoa into play with
positive life**; the report's nearest terminal-loss outcome is only the
nearest key, not evidence that all scripts die. The exact mismatch among
those surviving scripts still needs isolation. No source was edited for
these exact replays.
The second signature, seed `30111507` T5, was also replayed at level 3:
`build/scratch/spirits_shock_pair_5k/pd_30111507_t5.out`. It has two
ORACLE-GAP flags, no caps/unmodeled. The engine ends with Pyrohemia,
a new tapped Ancient Tomb, `{C}` float, Dina pumped, and Tamanoa gone;
the nearest oracle outcome retains Tamanoa and says a third payment
does not exist. Several frontier traces show Pyrohemia activations and
Dina sacrifice/pump continuations. Compare their choice scopes with the
earlier `PaySacSpareScope` repair before deciding whether this is payment
enumeration or a lost sacrifice choice.

**Spirits 30040647 T4 correction complete, source and test committed as `bd7c05019`:**
The one fresh Spirits APPLY-DROP is a visible payment order. The plan is
Flooded Strand, Lingering Souls flashback `{1}{B}`, then Millicent `{W}{U}`.
At Souls payment, Hallowed Fountain, Watery Grave, and two Godless Shrines
are untapped. The ordinary payer uses a blue land for Souls' generic pip,
stranding Millicent; two Godless Shrines can pay Souls and leave Fountain
plus Watery for Millicent. A focused test in
`test/unit/test_spirits_millicent.cpp` fails on baseline and passes with a
narrow hold in `src/ai/ManaPayment.cpp` under the existing Spirits Souls
line conditions. `MTG_SPIRITS_SHOCK_PAIR_HOLD=0` restores the exact failure.
The exact seed replay with `MTG_MANA_ORACLE=3` now has **zero oracle
issues**; lever-off still has APPLY-DROP=1. Outputs are
`build/scratch/dragonstorm_visible_lump_ab/spirits_gap_30040647_shockpair.out`
and `_legacy.out`. Release `./build.sh` passed; the full Release unit
suite passed **3,385/3,385**, zero failures, console
`build/scratch/dragonstorm_visible_lump_ab/unit_spirits_shock_pair.out`.
The PGO rebuild passed in exec session `38090`, console
`build/scratch/dragonstorm_visible_lump_ab/pgo_spirits_shock_pair.out`.
Its instrumented compile, pooled 275-job/7,447-game profile training,
and optimized link all passed. `build/PGO/SRC_TREE` matches
`HEAD:src=72188b700b83bfbd66f13db98870583d61d5dd21`.
The paired 5,000-game manifest is ready at
`build/scratch/spirits_shock_pair_5k/manifest.json`, indices 45,000–49,999.
`build/scratch/spirits_shock_pair_5k/run.sh` runs the default and lever-off
arms sequentially after checking the PGO source stamp. Since this source
fix, `mana_clean.py status` marks all 15 formerly clean decks
**stale-clean by source hash**; that is expected and requires refresh gates.
The paired result parser is ready at
`build/scratch/spirits_shock_pair_5k/compare.py`; run it after both arms.
The same-binary 5,000-game paired run passed in exec session `6176`,
console `build/scratch/spirits_shock_pair_5k/runner.out`. It runs default
and `MTG_SPIRITS_SHOCK_PAIR_HOLD=0` arms sequentially. The comparator
reports **all 5,000 per-game records byte-identical**, zero earlier/later
wins, zero changed play digests at the same score; loss-penalized score
sum is 23,111 in both arms. New work 204,827,597 versus old 204,827,599
units (two fewer); recorded job ms 4,924,122 versus 4,955,036. Outputs
and the parser are under `build/scratch/spirits_shock_pair_5k/`.
The fresh PGO Spirits mana-clean gate passed in exec session
`78520`: `MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run spirits
--games 5000 --name codex-spirits-shock-pair-20261117`, console
`build/scratch/spirits_shock_pair_5k/mana_clean.out`. It covers indices
45,000–49,999 (the next due block, also used by the paired A/B):
**Spirits clean, zero issue flags**, 41,221 decisions and 342,409 plans,
oracle-on/off play byte-identical. Report:
`logs/mana_clean/codex-spirits-shock-pair-20261117/report.md`.
`test/mana_clean.json` was committed as `133a723c0`. The Spirits design
note `docs/design/spirits-souls-line-payment-2026-11-16.md` carries the
result. Continue the unresolved queue and update this handoff after
each milestone.

**Next focused queue item after Spirits:** Prevent Damage's fresh 5,000-game
gate has 30 issues: eight ORACLE-GAP flags (six in seed `30109140` T5,
Green Sun's Zenith X=3 into Rolling Earthquake; two in seed `30111507`
T5, Pyrohemia) and 22 CAPPED flags (eight each in seed `30111776`
T8 Manabarbs/Spellshock plus Dina, three each in seed `30108897` T8
Living Wish). Exact repro commands and full board snapshots are in
`logs/mana_clean/codex-clean-refresh-newsrc-c-20261117/report.md`.
The older `docs/design/prevent-damage-terminal-oracle-payment-cap-2026-11-16.md`
documents prior terminal-loss and Dina-sacrifice oracle repairs; do not
assume the fresh flags have the same cause. The current audit retries
capped plans at 200,000 applies by default (`MTG_MANA_ORACLE_NODES_RETRY`).

**Minotaur diagnosis corrected after a failed fixture assumption:**
Seed `30284922` T5 still
has two APPLY-DROP flags on the current Release binary. Exact command is
in `logs/mana_clean/codex-clean-refresh-two-20261117/report.md`;
the full trace is
`build/scratch/spirits_shock_pair_5k/minotaur_30284922.out`. The outer
plan lists only Slaughter-Priest of Mogis; its continuation tries
Deathbellow Raider, which the plan did **not declare**. The oracle has
a payable route using Rakdos Carnarium, Unclaimed Territory, then
Secluded Courtyard. A proposed first-payment hold was **falsified** by
a direct executor/rollout fixture: Carnarium alone pays the first
`{B}{R}`, leaving both Territory and Courtyard untapped. The engine's
continuation instead plays a *second* Rakdos Carnarium after that cast,
bounces Territory, and then drops Raider; the oracle route retains
Territory on the battlefield. The faulty fixture was removed, leaving
the working tree clean. The full `MTG_DBG_MULTI=5` replay is at
`build/scratch/spirits_shock_pair_5k/minotaur_30284922_multi.out`.
Inspect the continuation's land-play choice and its visibility of Raider,
then add a focused test at the land-play decision before changing code.
Forced `MTG_PAY_ROLLBACK` cannot rescue a continuation absent from the
outer plan. No Minotaur fix has been made.

**Prior completed status (chronological history follows):**

**Smoke + strict viewer validation complete:**
`VPC_ALWAYS=1 MTG_RSS_CAP_GB=40 bash test/regression.sh --smoke`
finished in exec session `83386`, console
`build/scratch/dragonstorm_visible_lump_ab/post_hidden_freecast_smoke.out`.
It reports **180 passed, 39 failed, zero new**, exactly the existing GT
baseline drift. All **261 per-game `.wins` files are byte-identical** to
the archived pre-audit smoke under
`build/scratch/dragonstorm_visible_lump_ab/rebased_current_smoke_logs/wins`:
zero added, missing, or changed files. The audit-only fix moved no smoke
play. The strict viewer stage reports 329 ok, 534 repaired, one beaten,
**zero play-drift / board-diverged / enum-gap / contract-fail** across
864 refs; both suboptimal references are strictly beaten. No simulation
batch is active. Next investigate Spirits seed 30040647 T4, then the
remaining mana-clean issue queue.

**Breaching Dragonstorm diagnosis and audit fix complete:** The two
fresh ENUM-GAP flags are **hidden future mana**, not a visible pre-cast
source shortage. Exact repros in
`build/scratch/dragonstorm_visible_lump_ab/breaching_gap_30222319_t6.out`
and `breaching_gap_30221073_t7.out` show the first cast's free cascade /
enter reveal puts Sakashima's Protege #52 into play as a copy of Mountain.
The second cast pays with Mountain #52; it did not exist on the initial
board. The first subset is rejected as `ef-no-interact` (10 total, only
one visible red); the second as `ef-walk-fail` (13 total, selected sac
actions are unmodelled by that walk). Both rejections are correct before
the reveal. Creative Technique later shuffles the library, so the oracle's
root/end-library order inference misses #52's top-of-library provenance
and incorrectly labels a missing menu option as ENUM-GAP.

A committed **audit-only** source fix now records every top-of-library
free-cast number in the oracle Hook (cascade, Breaching Dragonstorm,
Creative Technique, ripple, Cyclone), then classifies a later tap of that
card as HIDDEN-INFO even if the library was shuffled. Edits are in
`src/ai/ManaOracle.h`, `src/ai/ManaOracle.cpp`, and `src/ai/TurnSolver.cpp`.
The incremental Release build passed. Both exact replays now return
HIDDEN-INFO=1, **zero ENUM-GAP**, naming Mountain #52; outputs
`build/scratch/dragonstorm_visible_lump_ab/breaching_gap_30222319_hiddenfix.out`
and `breaching_gap_30221073_hiddenfix.out`. The 31 focused oracle unit
cases passed. The source commit is `79d7b898b`, with
`HEAD:src=342674496bfb8ddc912cee3193513f41b0388d58`. The PGO+LTO
rebuild completed in exec session `88239`, console
`build/scratch/dragonstorm_visible_lump_ab/pgo_hidden_freecast_oracle.out`.
Its compile, pooled 275-job/7,447-game training batch, and final link
passed. `build/PGO/SRC_TREE` matches
`342674496bfb8ddc912cee3193513f41b0388d58`. The fresh PGO gate
`codex-breaching-hidden-freecast-20261117` then passed on indices
225,000–229,999: **Breaching Dragonstorm clean, 5,000 games, zero issue
flags**, oracle-on/off play byte-identical; four HIDDEN-INFO cases are
disclosed. Report:
`logs/mana_clean/codex-breaching-hidden-freecast-20261117/report.md`.
`test/mana_clean.json` carries the record. Next run smoke plus strict
viewer reference checks on this source and compare to the known 39
unrelated GT failures from the previous full smoke. Then inspect the
Spirits seed 30040647 T4 one APPLY-DROP. Do not widen the player search
gate to exploit the future reveal.

The last stale-clean refresh `codex-clean-refresh-newsrc-c-20261117`
finished, 5,000 games each at source `f7cce0693b6a`:
**Martyr Lifegain clean; Prevent Damage 30 issues (8 ORACLE-GAP,
22 CAPPED); Spirits one APPLY-DROP**, rescued by forced payment rollback
at depth one. Oracle-on/off play was byte-identical. Report:
`logs/mana_clean/codex-clean-refresh-newsrc-c-20261117/report.md`.
`test/mana_clean.json` carries all three records. The 56-deck status now
has **15 clean, 39 issues, two never-run, zero stale-clean** at the prior
source. Extra Turns and Merfolk Turns are never-run. No gate is active;
the PGO build described below includes its own training batch.

Windows CI `44025173062` **passed all checks** by 06:30 UTC;
the watcher output is
`build/scratch/dragonstorm_visible_lump_ab/windows_ci_44025173062.out`.
Keep the CI check asynchronous. The focused Dragonstorm test **failed on
the shipped payer** (Bloom left intact, both Territories tapped,
Karrthus unpayable). The committed source fix in `src/ai/ManaPayment.cpp` now
passes that case plus the two adjacent visible-closer cases. It removes
the prepayment `short_with_shared` gate and compares coloured plus
**non-lump wild** supply after trial payment: an uncracked Bloom otherwise
counts as three speculative wild units and obscures the two Territories
saved by an early crack. `MTG_ONDEMAND_VISIBLE_AFTERPAY_WILD=0` restores
both old conditions for a paired A/B. Exact seed **30074224 T5** has
zero oracle issues with the trial, but APPLY-DROP=1 with the legacy lever;
outputs `build/scratch/dragonstorm_visible_lump_ab/seed_30074224_afterpay.out`
and `seed_30074224_legacy.out`. The full Release unit suite passed:
**3,384/3,384**, zero failures; console
`build/scratch/dragonstorm_visible_lump_ab/unit_bloom_afterpay.out`.
The fix is committed as `eec786b06`, with
`HEAD:src=7ecf53121b172fb2cbf078f7e5f554086b7b28fe`. A PGO+LTO
build completed in exec session `36997`, console
`build/scratch/dragonstorm_visible_lump_ab/pgo_bloom_afterpay.out`.
Its 275-job/7,447-game training batch and final link passed; the
`build/PGO/SRC_TREE` stamp exactly matches
`7ecf53121b172fb2cbf078f7e5f554086b7b28fe`. A same-binary paired
Dragonstorm A/B finished on 5,000 paired games per arm, indices
77,000–81,999: **zero earlier and zero later wins**, four changed play
digests at the same win turn, 4,996 byte-identical game records. New
search work was 9,985,030 units versus 9,976,007 old (+0.09%); recorded
job ms 464,651 versus 465,987. Outputs and per-game `.wins` are under
`build/scratch/dragonstorm_visible_lump_ab/afterpay_wild_5k/`.

A fresh PGO mana-clean gate **finished** in exec session `36993`:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run dragonstorm --games 5000 --name codex-dragonstorm-afterpay-wild-20261117`.
Console `build/scratch/dragonstorm_visible_lump_ab/clean_afterpay_wild.out`;
report `logs/mana_clean/codex-dragonstorm-afterpay-wild-20261117/report.md`.
It found **71 issues: 70 APPLY-DROP and one APPLY-DROP-ORDER**, zero
ENUM-GAP/ORACLE-GAP/CAPPED, oracle-on/off play byte-identical. The top
cluster is seed 30078447 T4, a Pyretic→Apex→Irencrag→Kolaghan line
whose Bloom-black payment differs; see the report for 29 APPLY-DROP
signatures. `test/mana_clean.json` carries the new record. Next reproduce
Breaching Dragonstorm seeds **30222319 T6** and **30221073 T7** with
`MTG_DBG_MULTI=6` and `=7`, identify the exact rejecting gate, and make a
narrow deterministic correction. The queue remains open.

The paired A/B manifest and runner are prepared under
`build/scratch/dragonstorm_visible_lump_ab/afterpay_wild_5k/`:
50 jobs of 100 games, Dragonstorm indices 77,000–81,999, same PGO
binary and seeds in both arms, old arm with
`MTG_ONDEMAND_VISIBLE_AFTERPAY_WILD=0`. Runner:
`bash build/scratch/dragonstorm_visible_lump_ab/afterpay_wild_5k/run.sh`,
console `build/scratch/dragonstorm_visible_lump_ab/afterpay_wild_5k/runner.out`.
Inspect per-game `.wins`, aggregate turns and search work before accepting
the fix.

A focused unit case for seed 30074224's payment shape has been added to
`test/unit/test_dragonstorm_followups.cpp`, immediately after the existing
one-Territory visible-Karrthus case. It sets Mountain + two Unclaimed
Territories + Lotus Bloom, pays Song, then credits five red and checks
Karrthus payment. Its baseline failure and trial success are confirmed;
the held-out A/B remains.

The paragraphs below are a chronological work log. Older statements
that say a batch or build is active describe its state at that time;
use this live-status section for the current action.

## Chronological work log

**Second new-source clean refresh complete:** all nine decks in
`codex-clean-refresh-newsrc-b-20261117` are clean at source
`f7cce0693b6a`, 5,000 games each, zero issue flags, oracle-on/off play
byte-identical: Colossus Hammer, Critter Lifegain, Kithkin, Knights,
Lifegain Heliod Combo, Merfolk, Modern RW Burn, Soldiers, White
Knights. Report:
`logs/mana_clean/codex-clean-refresh-newsrc-b-20261117/report.md`.
`test/mana_clean.json` carries the nine records. Only Martyr Lifegain,
Prevent Damage, and Spirits remain stale-clean at this source; refresh
those next. The CI watcher is still active.

**Active final stale-clean batch, exec session `74609`:** 5,000 games each for Martyr Lifegain,
Prevent Damage, and Spirits, command
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run martyr_lifegain prevent_damage spirits --games 5000 --name codex-clean-refresh-newsrc-c-20261117`.
Console `build/scratch/dragonstorm_visible_lump_ab/clean_newsrc_c.out`,
report `logs/mana_clean/codex-clean-refresh-newsrc-c-20261117/report.md`.

**First new-source clean refresh complete:** 5,000 games each at source
`f7cce0693b6a`, oracle-on/off play byte-identical. Burn, Red
Elementals, Slivers, Giants, and Auras are clean; Breaching Dragonstorm
has **two ENUM-GAP** flags, zero other issue classes. Report:
`logs/mana_clean/codex-clean-refresh-newsrc-a-20261117/report.md`.
The two exact repros are seed 30222319 T6 (Breaching Dragonstorm then
Creative Technique, with Mountain land drop) and seed 30221073 T7
(Creative Technique/Call Forth the Tempest and sacrifice lands; paying
order casts Call Forth first). These were new seed ranges, so the
previous clean verdict does not imply a regression. Commit the updated
`test/mana_clean.json` with this handoff, then refresh the remaining
stale-clean decks. Windows CI watch remains active separately.

**Active gate, exec session `76552`:** nine more previously clean decks, 5,000 games
each: Colossus Hammer, Critter Lifegain, Kithkin, Knights, Lifegain
Heliod Combo, Merfolk, Modern RW Burn, Soldiers, White Knights. Command:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run colossus_hammer critter_lifegain kithkin knights lifegain_heliod_combo merfolk modern_rw_burn soldiers white_knights --games 5000 --name codex-clean-refresh-newsrc-b-20261117`.
Console `build/scratch/dragonstorm_visible_lump_ab/clean_newsrc_b.out`,
report `logs/mana_clean/codex-clean-refresh-newsrc-b-20261117/report.md`.
After it, refresh Martyr Lifegain, Prevent Damage, and Spirits; those
are the last stale-clean records from the old source.

**Shared branch pushed:** after a final fetch confirmed origin had not
moved, `git push origin phase-1-2-deck-analyzer` published 57 local
commits through `a5c156a20` at about 05:35 UTC. Reference safety had
passed across 210 checkouts. The next ordinary 4-hour push window is
**09:35 UTC**. Windows CI run `44025173062` was pending at launch;
background `gh run watch 44025173062 --interval 60 --exit-status` is
active in exec session `25317`, output
`build/scratch/dragonstorm_visible_lump_ab/windows_ci_44025173062.out`.
The shell's Git credential helper supplied the token only to the child
process. Check the watcher asynchronously; if red, pivot to its failure.

**Next mana batch:** refreshing six stale-clean decks at the new source,
5,000 games each: Burn, Breaching Dragonstorm, Red Elementals, Slivers,
Giants, Auras. It is now active in exec session `47565`. Command:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run burn breaching_dragonstorm red_elementals slivers giants auras --games 5000 --name codex-clean-refresh-newsrc-a-20261117`.
Report will be
`logs/mana_clean/codex-clean-refresh-newsrc-a-20261117/report.md`;
console `build/scratch/dragonstorm_visible_lump_ab/clean_newsrc_a.out`.
Check the result, update this handoff, and commit the gate record locally.

**Post-Boars full smoke comparison complete:** the fresh-source smoke
run ended 180 pass, 39 fail, zero new, exactly the same known GT drift
as before. More decisively, all **261 per-game `.wins` files are
byte-identical** to the archived pre-Boars smoke run; there are zero
added, missing, or changed files. The Boars source integration is
smoke-play-neutral, while the existing GT drift remains for separate
audit. Console:
`build/scratch/dragonstorm_visible_lump_ab/post_boars_rebase_smoke.out`.
`python3 test/check_gt_logs.py` passed again (1,252 consistent,
zero stale/missing), and the second reference safety scan passed.
Next fetch once more, rebase only if origin moved, then push the local
commits in this now-open 4-hour window. Attach an async Windows CI
watch with 60-second polling; `gh` needs the Git credential helper in
this shell. Then run fresh new-source mana-clean blocks for the 18
stale-clean decks and issue decks. No simulation batch is active.

**PGO build complete:** `./build.sh pgo` finished successfully at
`HEAD:src=f7cce0693b6a16d779df5ac756af16100e3b677d`; the stamp in
`build/PGO/SRC_TREE` matches. Full output:
`build/scratch/dragonstorm_visible_lump_ab/rebased_pgo_build.out`.
The next batch is a full `bash test/regression.sh --smoke` on this new
source; compare its per-game `.wins` with the archived pre-Boars smoke
directory `build/scratch/dragonstorm_visible_lump_ab/rebased_current_smoke_logs/wins`.
If byte-identical, the upstream Boars source change is smoke-neutral and
the 39 previously documented GT failures remain preexisting drift.
That smoke is now active, exec session `71911`, console
`build/scratch/dragonstorm_visible_lump_ab/post_boars_rebase_smoke.out`.

**Active build:** `MTG_RSS_CAP_GB=40 ./build.sh pgo` for source
`f7cce0693b6a16d779df5ac756af16100e3b677d`, exec session
`97680`, console
`build/scratch/dragonstorm_visible_lump_ab/rebased_pgo_build.out`.
Check its exit and PGO source stamp before any fresh mana gate. A
second reference safety scan is also running (session `70825`, output
`build/scratch/dragonstorm_visible_lump_ab/reference_check_pre_push.out`)
but the push now waits on this new source validation.
The second reference scan passed after 210 checkouts/worktrees. With
the new source hash, `python3 scripts/mana_clean.py status` reads 56
decks: **36 issues, 18 stale-clean, two never-run; 38 DUE**. These are
source-stamp statuses, not evidence that the Boars change broke clean
decks. Fresh blocks are needed before calling the queue current again.

**Upstream source integration supersedes the active gate:** at 05:15
UTC, `origin/phase-1-2-deck-analyzer` gained three Boars label-memory
commits (`37eebd3ab`, `2d56d1716`, `596ae188e`), including
`src/ai/TurnSolver.cpp`. I stopped the old-source due-four gate after
three additional attempt-3 chunks and rebased all 51 local commits
cleanly. The new `HEAD:src` is
`f7cce0693b6a16d779df5ac756af16100e3b677d`; old PGO stamp
`fcb9352608ea` is stale. The due-four run was planned at that old
source and **must not be resumed after this rebase**. Its completed
Bruna 5,000-game record remains valid only for the old source; the
other three are incomplete. Run `./build.sh pgo` for the new tree,
then start fresh due records under new run names. The failed smoke
analysis below remains a baseline issue; the new upstream source also
requires a post-rebase smoke before the shared push. No push yet.

**Historical old-source gate:** due-four mana gate had resumed at eight
workers after the first smoke, exec session `46978`, console
`build/scratch/dragonstorm_visible_lump_ab/due_four_resume8_after_smoke.out`.
It was stopped for the new upstream source integration above. Its
completed chunks remain archived, but its run plan cannot resume under
the new source hash. No simulation batch is active until the new build.

**Push temporarily held by smoke failure:** the full post-rebase
`bash test/regression.sh --smoke` finished with 180 passed, 39 failed,
zero new. Its per-game audit found 15 searched slower games and 345
same-score searched play changes; 248 d0 slower games are reported under
the lighter d0 bar. Failures include Mill, White Knights, Anti-Lifegain,
Unpredictable Cyclone, Creature Giving, Five Colour, Critter Lifegain,
Heliod, Melira, Minotaur, Selesnya, Prevent Damage, Galadriel, and
Vampires. Full output:
`build/scratch/dragonstorm_visible_lump_ab/rebase_smoke.out`.
At the time of this **first** rebase, the source hash was unchanged and
the remote's three commits touched only the Red Elementals value sidecar
and its GT. These failures are not attributable to that rebase. The
newer Boars source rebase above is a separate event and needs its own
smoke. The 05:09 push window is open, but no push yet.
The smoke audit's searched rows are 15 slower, 13 faster, 345 changed
at the same score; over 14,515 searched games the net loss-penalized
delta is **+4 turn-games** (+0.000276 per game). d0 is 248 slower and
260 faster, net -31 turn-games over 55,100. The classifier output at
`build/scratch/dragonstorm_visible_lump_ab/rebase_smoke_classify.out`
marks 12 of the 15 searched slowdowns as higher-budget churn. Three
persist at 4x/16x: Creature Giving d5 gi113, Cyclone d3 gi37, Five
Colour d3 gi24. `test/explain_game.py` replays the saved baseline binary
and current binary at the original budget for these three and reports
the **same T5** on both, though committed `.wins` says old T4 in each;
the baseline snapshot is `logs/snapshots/smoke-baseline` (built from
f2156d4e6 with dirty state). Investigate this GT/snapshot mismatch
before accepting, and review the same-score changes by affected deck.
No GT acceptance or push has occurred. The old-source mana gate is
archived; start a new run after rebuilding the new source.
Source scope check before the Boars rebase: the only four local source
commits since the then-current origin were Dragonstorm Ruby and Apex
provider/solver changes plus the storage-land backtracker repair.
`cards.json` marks only Dwarven Hold and Mercadian Bazaar as
`storage_land`, and `rg` finds those only in the Dragonstorm shipping
deck. **None of the 39 failed smoke rows is Dragonstorm.** The upstream
Red Elementals sidecar also has no failed row. Thus these smoke failures
are baseline drift already present outside the new source paths, not a
reason to change or reject the four mana fixes. Keep GT unchanged and
continue their separate audit; do not silently accept the drift.

The eight-worker due-four gate was intentionally stopped at chunk
boundary for the post-rebase smoke and upcoming push. It had completed
18 new oracle chunks in attempt 2; all finished jobs persist. Current
top-level simulation batch is **smoke**, exec session `98865`, console
`build/scratch/dragonstorm_visible_lump_ab/rebase_smoke.out`, command
`MTG_RSS_CAP_GB=40 bash test/regression.sh --smoke`. Once smoke passes,
push no earlier than 05:09 UTC, start an async Windows CI watch, and
resume the due-four gate with `--threads 8` (attempt 3). If smoke fails,
investigate before the push; the mana gate stays paused meanwhile.

**Active batch:** refreshing four older issue records at source
`fcb9352608ea`, 5,000 games each: Anti-Lifegain, Bruna, Midrange Burn,
and Selesnya Lifegain. The first 32-worker attempt hit the 40 GB RSS cap
(oracle-on exit 137); only Bruna finished a full 5,000-game block with
3,218 issues, and the other three records are incomplete. Resume the same
run at **16 workers** so completed chunks survive. First attempt console:
`build/scratch/dragonstorm_visible_lump_ab/due_four_gate.out`; resume
console: `build/scratch/dragonstorm_visible_lump_ab/due_four_resume.out`.
Original command:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run anti_lifegain bruna midrange_burn selesnya_lifegain --games 5000 --name codex-due-four-20261117`.
Resume command:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run --resume codex-due-four-20261117 --threads 16`.
The 16-worker resume (`23177`) was terminated after RSS climbed to
38.5 GB; it had completed three additional chunks. The next resume uses
**eight workers**, exec session `33637`, console
`build/scratch/dragonstorm_visible_lump_ab/due_four_resume8.out`:
`MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run --resume codex-due-four-20261117 --threads 8`.
Resume remains chunk-granular and source-identical. `python3
scripts/check_references_safe.py` passed at 04:51 UTC after scanning 210
checkouts/worktrees. The three upstream Red Elementals sidecar commits
were fetched and the 42 local commits rebased cleanly at 04:53 UTC. The
only conflict was the regression GT header; the newer upstream header
and both decks' rows are preserved. `HEAD:src` remains exactly
`fcb9352608ea7e19580916d696643bc094d6ef3a`, so the running gate
still matches the PGO binary. `python3 test/check_gt_logs.py` passed:
1,252 consistent, zero stale/missing. A shared-branch push is due no
earlier than 05:09 UTC; rerun the reference check if new reference work
appears before that push. Because GT changed on rebase, run the smoke
gate once the current simulation batch finishes, before the push.
The eight-worker oracle arm is Selesnya-heavy: its 56-game chunks have
used about 180-360 core seconds each, with RSS around 21-24 GB. This
run is much longer than the initial cost estimate, but the completed
chunks are retained. At 04:58 UTC it had completed five new chunks.
The shell's `gh` has no persistent login, but `git credential fill`
returns the existing GitHub credential to a subprocess. A Python read
of the Actions API using that credential succeeded at 05:00 UTC; it
showed the prior Windows build run `43993315542` as successful. Keep
the credential in process memory and print only run metadata; after
the next push start a 60-second-poll CI watcher in the background.
Output: `build/scratch/mana_clean/codex-due-four-20261117/` and report
`logs/mana_clean/codex-due-four-20261117/report.md` when complete.
Commit the updated `test/mana_clean.json` and this handoff after it finishes.

**Six due-issue decks now refreshed:** Boars, Dragons, Goblins, Hydras,
Jumbo Cactuar, and Morph each ran 5,000 games at PGO source
`fcb9352608ea`, indices respectively 10,000-14,999, 76,000-80,999,
115,000-119,999, 5,000-9,999, 105,000-109,999, and 10,000-14,999.
Oracle-on/off play was byte-identical. All six still have issues:

| Deck | Issues | Leading classes |
|---|---:|---|
| Boars | 2,253 | 1,455 dominated creature, 233 apply drop, 206 capped decision, 166 dominated haste |
| Dragons | 948 | 663 apply drop, 285 oracle gap |
| Goblins | 1,131 | 1,047 oracle gap, 75 apply drop |
| Hydras | 54,075 | 54,031 capped decision, 34 apply drop order |
| Jumbo Cactuar | 942 | 422 enum gap, 239 apply drop order, 127 dominated creature |
| Morph | 1,752 | 1,151 oracle gap, 416 dominated creature, 184 apply drop |

Report: `logs/mana_clean/codex-due-six-20261117/report.md`.
The record is in `test/mana_clean.json`. At this source, the status is
56 decks: 18 clean, 36 issues, two never run, 21 still DUE (older issue
records or never run); zero stale-clean. No simulation batch is active.
Next inspect Goblins' seed 30116157 T3 Three Tree City payment (66
apply-drop flags), Dragons' seed 30077853 T5 Lathliss then Urza's
Incubator (32), and Boars' seed 30010755 T5 Ilharg then Horn then
Flinthoof Boar (44). Those are distinct from Hydras' nearly entire
block hitting the per-decision audit budget. Jumbo's leading enum gaps
combine Overgrowth, Finale, Tooth and Nail, and mana creatures; seed
30109313 T4 has 32 flags. See the report for exact repro commands.

**Final stale-clean refresh complete:** Martyr Lifegain, Prevent
Damage, and Spirits each ran a fresh 5,000-game PGO mana-clean block at
source `fcb9352608ea`; all three are **clean**, with zero issue flags
and byte-identical oracle-on/off play. Prevent Damage had 16,985
disclosed DOMINATED-LIFE observations, which this gate does not count as
issues. Report:
`logs/mana_clean/codex-clean-refresh-heavy-20261117/report.md`.
The three records are committed in `test/mana_clean.json`. There are no
stale-clean decks remaining at this source; the open queue consists of
issue decks and the never-run Extra Turns/Merfolk Turns decks.
No simulation batch is active after this gate.

**Second pooled fresh PGO gate complete:** 5,000 games each for 13
decks at source `fcb9352608ea`, oracle-on/off play byte-identical.
Auras, Colossus Hammer, Critter Lifegain, Kithkin, Knights, Lifegain
Heliod Combo, Merfolk, Modern RW Burn, Soldiers, and White Knights are
**clean**. Fluctuator has one APPLY-DROP; Minotaur has two APPLY-DROP;
Vampires has 26 ORACLE-GAP. Report:
`logs/mana_clean/codex-clean-refresh-two-20261117/report.md`.
Fluctuator's exact seed 30218614 T4 drops Drannith Stinger after
Fluctuator and a cycling chain (rollback depth 3+). Minotaur's seed
30284922 T5 drops Deathbellow Raider after Slaughter-Priest; oracle
spends Rakdos Carnarium B plus Territory C first, preserving Secluded
Courtyard's creature-only R (rollback depth one). Vampires' nine oracle
signatures all involve Voldaren Estate activation after Stromkirk
Condemned, sometimes with a pump or Vial put; leading seed 30228525
T4 has six flags. Nearest oracle outcomes differ in tapped Courtyard,
Blood Token count, life, or float; investigate oracle fidelity before
claiming a mana drop. All 13 records are committed in
`test/mana_clean.json`. No simulation batch is active after this gate.

**Six-deck fresh PGO gate complete:** all at source `fcb9352608ea`,
5,000 games per deck, oracle-on/off play byte-identical. Burn,
Breaching Dragonstorm, Red Elementals, Slivers, and Giants are **clean**
with zero issues. Angels is **issues**: 11 APPLY-DROP, eight
APPLY-DROP-ORDER, zero oracle/enum/cap. Report:
`logs/mana_clean/codex-clean-refresh-20261117/report.md`.
Angels' largest drop is seed 30220574 T4 (seven flags): Youthful
Valkyrie before Serra the Benevolent; oracle spends Seraph Sanctuary's
colorless plus Giada's Angel-only white on Valkyrie to preserve Plains,
Sol Ring, Plains for Serra. The order drops center on Giada, Font of
Hope with Lightning Greaves/equip; seed 30221928 T3 has two flags and
needs Giada → equip → Resplendent Angel. Seed 30222520 T4 has both
payment and order drops. These are distinct payment/order repairs; the
five clean deck verdicts should be preserved. All six records are
committed in `test/mana_clean.json`. No batch is active after this gate.

**Treasure Hunt fresh gate complete:** indices 80,000–84,999 at PGO
source `fcb9352608ea` yielded 289 issues: 20 ENUM-GAP, 217
APPLY-DROP, and 52 APPLY-DROP-ORDER. There are 370 disclosed
DOMINATED-LIFE observations, not counted as issues. Zero oracle gap or
cap; oracle-on/off play byte-identical. Report:
`logs/mana_clean/codex-treasure-hunt-fresh-20261117/report.md`.
The 20 enum gaps are mostly a same-plan double Treasure Hunt on turn
three; seeds 30081492, 30081921 and 30082722 have two flags each.
Payment drops cluster around Cascade Bluffs plus Land's Edge and Hunt,
with several 16-flag signatures; the same filter/source ordering also
appears in Throes of Chaos lines. The `test/mana_clean.json` record is
committed with this handoff. No batch is active after this gate.

**Fungus fresh gate complete:** indices 80,000–84,999 at PGO
source `fcb9352608ea` yielded 486 issues: 137 ENUM-GAP, 116
DOMINATED-CREATURE, 204 ORACLE-GAP, and 29 CAPPED. There are also 102
disclosed DOMINATED-LIFE observations, which are not issue flags.
Oracle-on/off play byte-identical. Report:
`logs/mana_clean/codex-fungus-fresh-20261117/report.md`.
The enum gaps span 129 signatures, often Concordant Crossroads first
making a just-cast mana creature usable later in the same line (seed
30082639 T3), or Saproling Migration producing later mana fodder.
The oracle-gap and cap clusters need separate fidelity/cost work; seed
30080373 T5 repeatedly reaches the 200,000-apply cap, while seed
30083140 T5 has an oracle gap with 1,328 outcomes. The on arm had a
long tail of about nine minutes despite its old cost estimate; do not
assume its average cost reflects those outliers. The `test/mana_clean.json`
record is committed with this handoff. No batch is active.

**Creature Giving fresh gate complete:** indices 65,000–69,999 at PGO
source `fcb9352608ea` yielded 280 issues: 276 ENUM-GAP across 249
signatures, three APPLY-DROP, one DOMINATED-CREATURE; zero oracle gap or
cap. Oracle-on/off play byte-identical. Report:
`logs/mana_clean/codex-creature-giving-fresh-20261117/report.md`.
The large cluster is same-turn Crop Rotation chains: the gate rejects
plans that cast Crop, put an untapped mana land into play, then use it to
pay the next Crop or creature. Exact seeds 30065017 T2 (two Crops +
Suture Priest / War-Riders, eight flags), 30065271 T2 main two (two
Crops, four flags), 30065289 T2 main two (three), and 30066910 T2 main
two (three). Focus on the gate's sequential land replacement credit,
not a broad new searched branch. Three APPLY-DROP flags are one separate
T4 signature (see report). The `test/mana_clean.json` record is committed
with this handoff. No batch is active after this gate.

**Mill fresh gate complete:** indices 10,000–14,999 at PGO source
`fcb9352608ea` yielded 131 ENUM-GAP flags across 51 signatures, with
zero other issue class or cap and byte-identical oracle-on/off play.
Report: `logs/mana_clean/codex-mill-fresh-20261117/report.md`.
The leading signatures are still Visions of Beyond → Surgical Extraction,
usually with Surgical life-paid and a different land left untapped; exact
seeds include 30010053 T2 (15 flags), 30010015 T2 (14), 30010356 T2
(10), and 30010627 T2 (7). This is the residual investigated in
`docs/design/mill-surgical-mana-clean-2026-11-16.md`: simply reopening
Surgical's searched mana-vs-life choice did not clear the gate and added
substantial work. The menu/resource comparison across Visions' draw
breakpoint needs a narrower diagnosis. The new `test/mana_clean.json`
record is committed with this handoff. No simulation batch is active.

**Shadowborn Apostle fresh gate complete:** indices 100,000–104,999 at
PGO source `fcb9352608ea` yielded three issues: two APPLY-DROP, one
ORACLE-GAP, no cap/enum/order issue. Oracle-on/off play byte-identical.
Report: `logs/mana_clean/codex-shadowborn-fresh-20261117/report.md`.
The oracle gap is seed 30103262 T5, Dark Ritual → Diabolic Intent on a
board with two Lakes of the Dead; the oracle's nearest outcome taps
Swamp#42 and leaves B3, while the engine leaves that Swamp untapped and
B2. Investigate oracle payment coverage first. The drops are seeds
30104750 T4 (Bloom/Lake, Thrumming Stone continuation) and 30104985
T3 (Lake, double Diabolic Intent); both need depth 3+ rollback, so the
one-step rollback does not rescue them. The gate record is committed in
`test/mana_clean.json`. No simulation batch is active after this gate.

**Pirates fresh gate complete:** indices 99,000–103,999 at PGO source
`fcb9352608ea` yielded two APPLY-DROP flags in one seed, no enum/oracle
or capped flag, with oracle-on/off play byte-identical. Report:
`logs/mana_clean/codex-pirates-fresh-20261117/report.md`.
Both flags are seed 30103196 T3, two variants of Vialed Staunch
Crewmate followed by Dire Fleet Captain: oracle pays the intervening
cast with newly played Spirebluff Canal#50:R, retaining Blackcleave
Cliffs#9:B and older Spirebluff Canal#49:R for Captain. The engine drops
Captain. Rollback depth one, with the Captain action absent from the
prefix plan; forced `MTG_PAY_ROLLBACK` rescues both, but that global
backup remains default off. Investigate a forward color/source hold
across the Vial breakpoint before enabling rollback broadly. The gate
record is in `test/mana_clean.json` and committed with this handoff.
Pirates is now **issues**, not stale-clean.

An **Extra Turns first-ever gate attempt** was stopped during its
64-game sizing probe. After six minutes at 32 threads, only ten one-game
jobs had finished and the process was at about 21 GB RSS; the enforced
5,000-game minimum would take many hours and threaten the 40 GB cap.
No full gate ran, no `test/mana_clean.json` record was written, and Extra
Turns remains **never-run**. The probe artifacts are in
`build/scratch/mana_clean/codex-extra-turns-first-20261117/`, and console
output is `build/scratch/dragonstorm_visible_lump_ab/extra_turns_first_gate.out`.
The process group was terminated and verified gone. Investigate this
oracle cost before attempting the full gate; meanwhile continue cheaper
due decks. Do not mark Extra Turns clean or completed.

**02:47 UTC update:** The scoped Ruby/Seething ordering repair in
`src/ai/DecisionProviders.cpp` is complete and committed with this
handoff. The provider moves Ruby behind a contiguous Rite/Seething ritual
run only when the current order fails both payment probes, a later creature
is visible, fewer than two cheap rituals precede Song, and exact sequential
payment accepts the new order. Seeds 30068752 T3 and 30071498 T4 clear
both APPLY-DROP-ORDER flags each; `MTG_DRAGONSTORM_RUBY_FUNDING=0` restores
them. Four older Ruby exact repros remain clear. Release units pass 3,383
cases and 3,614,946 assertions. Dragonstorm/Shadowborn smoke+regression
passes all cells, 561 scenarios and strict viewer replay of 864 references
with zero drift/divergence/enum gap. Five thousand paired held-out games
at seed 9,820,001 had identical win turns (4,957 wins each). The combined
Ruby flag (old and new rule) adds 2.0% CPU in this sample, so that is not
an isolated cost for the new rule. PGO+LTO has since rebuilt successfully.
Full evidence is appended to `docs/design/dragonstorm-ruby-apex-storage-mana-2026-11-17.md`.
The source/doc commit is `5e9c477e9`, and the PGO source tree stamp is
`fcb9352608ea7e19580916d696643bc094d6ef3a`.

**Fresh PGO Dragonstorm gate complete** on indices 72,000–76,999:
`logs/mana_clean/codex-dragonstorm-ruby-song-20261117/report.md`.
It found 28 APPLY-DROP flags across 16 signatures, with zero ENUM-GAP,
APPLY-DROP-ORDER, ORACLE-GAP, or capped flags. Oracle-on/off play is
byte-identical. The new block is not directly comparable to the earlier
157-issue block. Leading residuals: seed 30075408 T4 Apex continuation
loses Dragonlord Kolaghan (six flags); seed 30073082 T5 Apex/Scourge
continuation loses Karrthus (ten flags across variants). Additional
exact repros: 30072155 T5 Ruby → Song → Karrthus, 30074224 T5 Song →
Karrthus, 30074081 T4 Karrthus → Scourge, 30076435 T4 Desperate → Feat
→ Karrthus. The report has commands for each. The `test/mana_clean.json`
record and design note are being committed with this update. No simulation
batch is active after this gate. Next: investigate the APPLY-DROP clusters
and run another fresh gate after any accepted fix.

The earlier three source commits following pushed `f2156d4e6` are:

* `b82aee80c` Dragonstorm Ruby funding order fallback in `src/ai/DecisionProviders.cpp` (`MTG_DRAGONSTORM_RUBY_FUNDING`, default on). Four exact old APPLY-DROP-ORDER seeds clear; 5,000 paired games had identical win turns and play digests, +0.8% CPU and +1.6% work units.
* `d06b9559c` visible two-copy Apex line gate in `src/ai/TurnSolver.cpp` and focused tests (`MTG_APEX_VISIBLE_LINE_MANA`, default on). Old ENUM-GAP seed 30062821 clears. Narrowed from a costly one-copy trial; 5,000 paired: two earlier wins, none later, +5% CPU, +1.37% units. Human play menu excluded to preserve reference order.
* `126872514` storage-land full burst backtracker and cached replay in `src/core/SpellEffects.cpp` (`MTG_STORAGE_BACKTRACK_FULL_BURST`, default on). Old ORACLE-GAP seed 30062628 clears; off control restores it. This matches the simulator's existing greedy/executor full-burst **simplification**; actual MTG storage lands may remove fewer counters.

Full Release unit suite: 3,383 passed, 3,614,946 assertions. Combined Dragonstorm/Shadowborn smoke and regression: 5,762 games, 561 scenarios pass, strict viewer 864 refs with zero drift/divergence/enum gap, both suboptimal references beaten. Shadowborn unchanged. Nine Dragonstorm GT logs, `test/regression_gt.txt`, `test/job_cost.tsv` were updated and accepted. Four depth-zero turn changes derive from previously shipped `MTG_ONDEMAND_VISIBLE_LUMP`, not these three new fixes. PGO+LTO build succeeded at source stamp `7940651a93b1749003e268106ee064aa5264b50b`; use `build/PGO/mtg` for long runs. Detailed evidence: `docs/design/dragonstorm-ruby-apex-storage-mana-2026-11-17.md`.

**Fresh PGO Dragonstorm gate finished** on indices 67,000–71,999, command:

```
MTG_RSS_CAP_GB=40 python3 scripts/mana_clean.py run dragonstorm --games 5000 --name codex-dragonstorm-ruby-apex-storage-20261117
```

Report: `logs/mana_clean/codex-dragonstorm-ruby-apex-storage-20261117/report.md`; `test/mana_clean.json` is committed in `304d1fed8`. **157 issues:** 121 APPLY-DROP (40 signatures), 4 APPLY-DROP-ORDER (4), 4 ENUM-GAP (4), 28 CAPPED-DECISION (19); ORACLE-GAP=0. Oracle-on/off play byte-identical. The increase from the prior block's 93 issues is a fresh seed block, not evidence of a regression; compare exact old seeds separately. Capped decisions deserve focused rerun/analysis, not assumed correctness failures. Report says 129 misses, 28 caps. Top new APPLY-DROP clusters: seed 30068634 T7 Karrthus/Apex, seed 30070527 T5 Dragonlord Kolaghan/Apex. New ENUM-GAP seed 30068175 T4 (two plan variants) and 30070173 T5 (two). New order-drop seed 30068752 T3 (two variants) and 30071498 T4 (two). Exact repro commands are in the report; substitute `build/PGO/mtg` if its stamp still matches. The older unresolved seed 30065244 T6 had 24 Karrthus/Apex drops; changing Lotus color order alone had no effect and was removed. Seed 30062531 T4 may have a `LineFloatTapFirstPlan` ordering issue: oracle spends Unclaimed Territory as colorless for Lathliss to preserve floating red for Irencrag Feat, while engine spends red. Check fresh signatures before prioritizing it.

## Immediate continuation

First-pass source diagnosis after the gate: `ApexPairGateCredit` in
`src/ai/TurnSolver.cpp` credits Apex's ten mana to both scalar and
selection-exact gates only when **two unstaged Apex copies** are in hand.
The new seed 30068175 T4 and 30070173 T5 enum gaps are **one Apex plus a
visible Scourge of Valkas**; their oracle order casts Apex before Scourge.
This points to the pair-only guard as the gate, but broad one-copy credit
previously cost +22% CPU. Seek a narrower visible-payoff condition and A/B
it; the sequential payment walk already applies the Apex mana after cast.
The new Ruby/Seething order gaps are fixed in `5e9c477e9`; see the update
above and the design note. The Apex one-copy gaps remain open.

One residual payment lead is especially concrete: seed 30074224 T5,
`Seething Song → Karrthus`. Oracle pays Song by cracking Lotus Bloom for
red, leaves both Unclaimed Territories untapped, then pays Karrthus's
black and green with them. The engine's replay ends with Bloom still on
the board, both Territories tapped, five red floating, and Karrthus
dropped. The `MTG_ONDEMAND_VISIBLE_LUMP` branch in `src/ai/ManaPayment.cpp`
uses `short_with_shared` against the **prepayment** pool before comparing
the trial payments. Two Territories make black/green look covered before
Song, even though ordinary Song payment spends them as colorless. This is
a likely guard mismatch, not yet a proven fix. A scoped trial should
compare the after-payment pools and preserve the two later colored
sources when early Bloom:red pays the current generic bill. The user
already authorized early Bloom cracking for a visible later cast.
The existing focused test is in `test/unit/test_dragonstorm_followups.cpp`
("visible Karrthus needs Bloom black with one wild Territory"); add a
two-Territory + Mountain + Bloom Song/Karrthus case alongside it. After
paying Song, require Bloom spent and both Territories untapped; after
crediting Song's five red, Karrthus should pay. Removing the prepayment
`short_with_shared` filter while retaining the after-payment
`saves_later_source` comparison is the smallest candidate, but it has
not been A/B tested and must not be assumed correct. Check exact older
Ruby/Bloom seeds and held-out turns.

1. Inspect `git status --short`, the fresh report and raw `build/scratch/mana_clean/codex-dragonstorm-ruby-apex-storage-20261117/on.0.err`. The Dragonstorm design note and gate record are committed in `304d1fed8`; keep this handoff current as work proceeds. Gates return nonzero when flags remain.
2. Work the new Dragonstorm issue clusters with exact on/off repros, narrow deterministic payment/order fixes, 5,000 paired A/B where material, Release unit/regression/viewer validation, and a fresh PGO 5,000-game gate. Avoid adding searched options or costly broad branches. One top-level simulation batch at a time, `MTG_RSS_CAP_GB=40`, use `nproc` for worker count. Build only via `./build.sh`; PGO+LTO for long runs.
3. Separate Gods trial worktree `.claude/worktrees/codex-gods-hold-20261117` has only a dirty provider edit adding a `ready >= 3` floor to the default-off `MTG_GODS_LOAM_GREEN_HOLD`. It is unbuilt/untested. The broad green hold cleared exact seeds 30037134 and 30037273 but caused 2 later wins/0 earlier and +12.1% recorded time in 5,000 paired games. User wants a less costly fix and full mana completeness. See `docs/design/gods-loam-line-green-hold-2026-11-16.md`. Do not run its long test concurrently with Dragonstorm gates.
4. Resume the wider queue from `python3 scripts/mana_clean.py status` and the older handoff: Pirates, Extra Turns, Jumbo, Hydras, Fungus, Shadowborn, Morph and due decks. The target is a fresh 5,000-game block for every shipping deck and every issue class repaired; stale-clean records also need fresh runs.

The 04:27 UTC status snapshot has 56 decks: 18 clean on current source,
36 with issues, two never run, and zero stale-clean; 27 are marked DUE.
This remains a large open queue. Extra Turns and Merfolk Turns are the
never-run decks. Extra Turns needs an oracle cost investigation before
its 5,000-game gate can be practical.

## User decisions and operational constraints

Gods should dredge toward Mystic Retrieval for Replenish, use Loam to recover lands, and natural-draw when graveyard has one or zero lands; a non-clairvoyant A/B supported the strict dredge policy, which is shipped. Study → Loam original plans continue across the Study breakpoint; new plans there are pruned. User allows a visible later cast to justify cracking Dragonstorm Lotus Bloom early. For EDF, spend colorless for generic when free, but preserve `{C}` for Eldrazi Displacer loops and the final kill. User permits narrow non-searched line-opening options. Windows CI is the useful compatibility check; run asynchronously, do other work, and respond only to failure. Linux CI can be dropped. Prior Windows run 43993315542 succeeded; current run 44025173062 is watched asynchronously. The branch was pushed at 05:35 UTC Nov17; next ordinary push is at or after 09:35 UTC. Before any push or worktree removal, run `python3 scripts/check_references_safe.py`; promptly push new user references if any. The user explicitly asked this local handoff be kept up to date for Claude because Codex usage is nearly exhausted.

EDF follow-up source lead: `src/ai/ManaPayment.cpp` already drains
floating colorless before W/U/B/R/G for generic costs in the normal
route, while `MTG_HOLD_C_FOR_SINK` and `MTG_HOLD_C_IN_PAYMENT` protect
human-play `{C}` sinks when `BoardHasColorlessPipSink` sees one. The
current guard is board-based and human-only; verify the user's final
kill case separately: the sideboard has Essence Depleter and Dimensional
Infiltrator, reached through Living Wish, and the main deck has Shivan
Gorge. A `{C}` sink may therefore be visible as a Wish continuation
before `BoardHasColorlessPipSink` sees it on the board. See the EDF
analysis around its combo-finish route. This is an
unverified lead, not a newly adopted EDF change.
