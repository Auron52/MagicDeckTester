# Analysis ledger — Donate

In-flight state for the analyze-deck workflow on `decks/Donate/Donate.cod` (60 cards).
Branch `donate-analysis`, worktree `.claude/worktrees/donate`. Updated continuously.

**Current status (2026-12-12):** All 22 deck cards are covered and viewer-wired.
The full Donate cast/ability order and main-2-only restriction were measured
and remain default off in the historical implementation after play-quality losses.
The earlier claim of USER approval for disabling the cast order is withdrawn; see
the 2026-12-29 correction below. The main-2-only
root-cause check found a shallow search budget loss, not a missing legal line;
that lever also remains off. The Brainstorm and two-pair
Dig caps pass the final-source same-run PGO 3× Hinata cost gate at 1.57×.
A baseline static-mulligan profile and smoke/regression suite ground truth are
accepted. The 15-game Codex-play sweep found an upkeep mana-allocation bug,
fixed in `76707e52d`, and a human Donate-target default error, fixed in
`129eff019`. The corrected-source six-worker PGO build and regenerated profile
were used for the accepted smoke/regression runs. The larger Stage 5c2 leaf
check is complete and favors its default; the overnight tier is accepted.
The runtime verifier's coverage, costs, viewer surface and wiring, two-seed
d3/d5 mismatch sweeps, suite registration and provider-policy gates passed.
Its sole failure was an invariant-driver gap for the already-wired `echo`
decision; that driver is fixed and its focused rerun passes.

The final-source PGO cost rerun on 2026-12-12 measured Donate at
12,617.783 core-ms/game and Hinata at 8,058.760 core-ms/game (1.57×),
using the same pooled regression. All 13 regression configurations matched
their accepted per-game logs, with no changed game. Donate's overnight entry
set completed on the final-source PGO binary: 14 jobs and 10,806 games,
including four 2,000-game d0 blocks, four 400-game d3 blocks, four 300-game
d5 blocks, and the two three-game unlimited-budget backstops. The pooled
d0/d3/d5 averages were 8.0595 / 5.3969 / 5.3567 turns. The tier reported
14 new keys, zero failures and no changed prior games. After the per-game
audit, all 14 Donate overnight keys and logs were accepted; the ground-truth
consistency check found zero stale or missing logs.

The overnight preflight initially stopped at two stale unit expectations:
`test_donate_buckets.cpp` assumed the now-default-on Brainstorm discard lever
was off when isolating the older put-back lever, and the exhaustive provider
routing table in `test_pirates_provider.cpp` lacked Donate. Both tests were
updated, their individual cases passed, and the corrected full unit gate
passed all 4,781 cases before the overnight game batch began.

The full `verify_deck.py` run passed 22-card coverage, cost and field checks,
all three accepted suite tiers, the 40-game viewer surface sweep (including
ten wired decision types), d3/d5 nonconvergence and full-depth mismatch batches
(two seeds × 60 games at each depth), Codex-play record, and provider policy.
Its sole failing line was `play_invariants`: the generic driver had not yet
listed the existing `echo` decision, so it stopped on eight games. Adding
`echo` to the driver's known types and following its exposed pay/sacrifice
default resolved the gap. A focused rerun drove eight games and 376 decisions
with all determinism, integrity and progress invariants holding. Four advisory
repeated-menu cycles on seed 7001 turn 6 were handled by the driver's pass
rule and did not violate an invariant.

## Record correction — USER 2026-12-29

USER, verbatim: "No such ruling ever exists. If the order you propose or I propose doesn't match our needs we should make it do so, not turn it off."

This supersedes and withdraws the ledger's unsupported attribution of consent to
leave Donate's full cast order OFF. ROOT repeated that attribution as verified
approval without establishing an original user message; that was an error.
The measured losses and existing historical OFF implementation are evidence to
investigate, not an accepted resolution. Diagnose the slower sequences, revise the
full order and its execution to meet the deck's needs, present the complete order
for USER review, and validate the resulting play. This work remains unfinished
and must precede resuming Donate K17 generation against a frozen play policy.
The separate main-2-only experiment is a separate decision; this correction does
not claim it received cast-order approval either.

## Full-order repair investigation — 2026-12-29

The correction above is also recorded in `CLAUDE.md` for all proposed orders.
ROOT and an independent Codex reviewer inspected the current PRIMARY provider,
card definitions, shared cast comparator, Brainstorm resolution and continuation
contracts. This is read-only diagnosis on source tree
`d072ca25ba9a017ff468842d17dd4bc83e3cdea0`, not a measured repair or adoption.
The historical `build/scratch/codex-donate` directory is absent in this checkout;
its older traces are described by this ledger but have not been freshly inspected
or reproduced. The earlier 5.25 baseline and later 5.30 same-binary comparison
are different experiments and must not be combined.

The first repair hypothesis is the interaction of Probe-before-Brainstorm with
the put-back policy. With the same two chosen casts, matching Probe payment,
at least four library cards and no intervening action or interaction, Probe
first can reveal four fresh cards; Brainstorm first normally returns cards that
the subsequent Probe redraws. A restricted/default return pair can lose that
benefit. This does not establish universal dominance: with exactly three cards
left, Brainstorm-first can draw three, return two and safely Probe, whereas
Probe-first can attempt a fourth fresh draw and lose. Payment, life, fetches,
known top and actual chosen casts must be held explicit. Brainstorm's draws and
returns are one resolution; a fetch cannot intervene inside it.

Current Donate does not opt into breakpoint condemnation, so adding a latest-rank
range alone would be inert. The separate generic cantrip-order diagnostic is
default off and must not be assumed active. A correct printed rank table also
does not prove that every continuation realizes the promised order. The other
priority checks are Ponder selection and budget/tie effects, known-top/fetch
behavior, cleanup losing a needed Illusions, and any continuation that changes
the order of already chosen casts. None is yet established as the current cause.

Next executable work: reconstruct effective seeds81010/81015/81017 with original
game indices0/5/7, d3/b10 and d5/b20, T8, recording exact current inputs and
distinguishing reconstruction from exact historical reproduction. Capture physical
cards, Probe payment, actual cast order, look/return/discard choices, known masks,
fetch/shuffle state and continuation scores/depths. Add focused scenarios for
the proven mechanism, including low life, small library, duplicate cantrips,
no-shuffle returns, cleanup, delve and the Persecutor lock. Repair the responsible
provider rule or execution path, then measure the complete deterministic order
with every slower game classified and fresh held-out/blind checks. No ties,
silent candidate widening or order disabling are authorized by this investigation.
Present the full order and its state conditions for USER review before Donate K17.

Independent note:
`build/scratch/codex-donate-full-order-repair-review-20261229/DIAGNOSIS.md`,
SHA256 `e2bb00675248934ce0fc83aab62e256b3528a0ae0609e117fbef85b640b24008`.
The current Triple baseline's frozen worktree, source and assets remain unchanged;
no Donate engine, build, flag, profile or default changed during this investigation.

### Fresh reconstruction and first measured repair target (2026-12-29)

ROOT then ran current-source bootstrap PGO `4e60c49202a12901a51f7b82d4be8912ef720cee`
with the shipped Donate apparatus, explicit original game indices and isolated
cast-order0/1. The old reported gi0/5/7 losses do not reproduce in twelve targeted
games: both arms winT6/T5/T5 at d3b10 and d5b20. This is a fresh reconstruction,
not proof that an unavailable historical trace was wrong. Logs and exact inputs:
`build/scratch/codex-donate-order-reconstruction-20261229/{run,matrix-targets}/`.

A larger paired Standard/2HG screen completed in that directory's `paired-screen/`:
16 jobs/320 games, two seeds,20 games per arm and d3b10/d5b20, T8. ROOT validated
every unique trace's seed/index/result, all16 result rows and all8 pinned inputs.
RESULTS.json SHA4c9fa1c559c904f37931c123bfab33bb6676a207fb05aded456eed9dc0e2dcd8.
The seed81010 Standard d5b20 pair has20/20 wins per arm, average5.20→5.25.
Its sole slower game is gi14, T6→T7;
all20 paired opening hands/mulligan sequences match. First divergence is T1:
after the same untapped Watery Grave, the generic arm casts Brainstorm#5 and the
draft waits. Neither arm casts Probe anywhere in this game. The first Brainstorm
return pair matches, merely a turn later. This is a current cast-versus-wait
target, not evidence for swapping Probe and Brainstorm or a condemnation repair.
The same loss occurs at d3b10. A second distinct slower Standard game is effective
seed94026/gi16, T7→T8 at both depths. Its first difference is T1 Ponder's returned
order: both draw Donate#14, generic keeps[14,19,51] versus draft[14,51,19], with
#19 Flooded Strand and #51 Thoughtseize. Both slower hands have matching opening
hands and mulligan sequences. Neither observed difference yet establishes the
responsible provider rule, budget effect or execution defect.

| seed / format | d3 generic→draft | d5 generic→draft |
| --- | --- | --- |
|81010 / Std|5.20→5.25|5.20→5.25|
|94010 / Std|5.25→5.20|5.25→5.25|
|81010 / 2HG|7.20→7.20|7.15→7.15|
|94010 / 2HG|7.15→7.15|7.10→7.10|

Draft gains occur at seed94020/gi10 T6→T5 at both depths and94024/gi14 T6→T5 at
d3. All80 paired HG comparisons have unchanged win turns; one opening/mulligan
pair differs at each HG depth, so equal averages are not proof of equal policies.
This is a diagnostic sample, not held-out adoption evidence or a repaired order.

ROOT launched `recovery.py` at09:56 UTC with16 single-game jobs covering both slower
targets, both orders, d5b20/b80/b320/d8b0, all full traces and seed81024 trajectories.
ActualCPU24,25/lane2/per-slotcap4→engine8GiB/soft2048; exact manifests and process
receipts under `screen-recoveries/`. All16 games completed0 and passed ROOT's
strict row/trace/input/control validation; native completion1218 collected.
Recovery RESULTS SHAe849966146c8bdc97645ebf5c3342c14d3e102ab2c5a62905c649e5eea2b908e.
Both losses recover by b80 and b320:81024 bothT6,94026 bothT7. At d8b0 both targets
areT6 in both arms;81024 even has equal digest861f8eadfa97ac27. All16 retain the
same seven-card opening/keep, with no bottoming confound. This demonstrates
finite-budget sensitivity for these two hands, not the precise cause or a repair.

Four additional T1 root/rollout diagnostic replays on oneCPU26 completed0; all
full-play payloads match their screen controls exactly. ROOT-RESULTS SHA
17a930cfa17ae9811772820eca3af04c8ec15194fef986ced5b00d27652fc602.
The captured root pass offers/scans the initial Brainstorm and Ponder choices;
it is d1 with beyond-horizon tail estimates, not a verified final d5 ladder.
In81024 the draft wait tail estimatesT6 but actual play winsT7 after later
re-solving changes its T3 land/fetch and T4 payoff. Both cases first show changed
nested simulated states under the same printed Cruise/Blood plan labels, retaining
versus removing Persecutor. Labels are plan vectors, not actual cast/drop/payment
witnesses; do not infer a precise skipped-cast cause or impossible Donate from them.
Independent exact log/source analysis:
`codex-donate-completed-pair-review-20261229/DIAGNOSTIC-ANALYSIS.md`, SHA
72d27e1db11d05a943a9e127476b60a675ac0063b4a09490e4ce97c91732df14.
Next attribution: actual per-cast/payment/continuation witness and final root
comparison/depth, then a motivated full-order repair and measured validation.
Full-order repair, held-out validation and complete USER review remain owed.

Four further fallback/census replays also completed0 and retained the exact
opening/mulligan/result/turns/seed of their controls; all8 input pins match.
`fallback-diagnostics/ROOT-RESULTS.json` SHA
ddc68a9e547bf2f584f81fd69076932c5e36ba1dab47faec6da5511362aa6832.
The census is TSV despite its .jsonl extension. Both81024 arms and94026 generic
use a nonempty Hybrid current-turn line with no fresh real T1 fallback.94026
draft instead enters the fallback, completes subdepth0/1 and ranks no-win leaf
quantities: first Ponder beats five alternatives on leaf quantity, passes on
plan value, and an exact-tied Ponder by incumbent order. This attributes the
immediate selection, not the earlier nested Cruise/Blood execution difference.
TRACE_SOLVE can disable nested tie pruning, so realized-game equality does not
certify identical internal exploration or canonical cost. The fourth log has
four trace headers; an earlier claim of silence in allfour was corrected.
Independent `FALLBACK-ANALYSIS.md` SHA
9d3dae78691ed63215c8e45a2c200a4f3334735b8d79818dc3ec20ace7ecd516.

The next prepared diagnostic is a temporary, observational TurnSolver patch,
`build/scratch/codex-donate-nested-cast-witness-proposal-20261229/`, patch SHA
b41acd98e4778bddc6401100fea674aee47491bbd45b71ad98e41fecb1193be1.
It reuses the existing root-simulation/seed selectors to print the actual
post-order dispatch, physical cast attempts, existing payment results,
committed delve costs, continuation choice and scope exit for the two first
divergent Cruise/Blood contexts. It adds no trial apply, policy flag or tie-prune
change. The proposal is not compiled or runtime-validated yet. ROOT is creating
the separate diagnostic checkout `donate-order-repair-20261229-codex` from frozen
4e60 source; W/PRIMARY source and the running Triple baseline remain unchanged.
No order repair or adoption follows from this preparation.

Independent40-trace review `codex-donate-completed-pair-review-20261229/ACTUAL-PAIR.md`
SHA d726c4cdf28aa7dbcb93b7416ae73bb61961257b620e2b9c38679c385bcc3ac6;
read with `ADDENDUM.md` SHA10c777cec8faf790844979ab2ef56a466dd563a8236298308ebf8673963b57f5.
The addendum withdraws the note's resource-prose error: lane2 ×4GiB per slot is
the actual8GiB engine cap, explicitly confirmed in stderr. No source, shipped
default or profile changed.

## User rulings (verbatim where available)

- 2026-12-09 USER: *"the intention is to use 12 cores for landing CMC burn and 6 for the analysis."*
  Every Donate-analysis job (builds, batches, sweeps) runs at **<= 6 threads** (`MTG_BUILD_JOBS=6`,
  `--threads 6`, `taskset` to 6 cores where a harness ignores the flag).
- 2026-12-09 USER: "analyze the Donate deck overnight" (full analyze-deck workflow).
- 2026-12-10 USER (threads, for the Codex handoff): *"I would keep the cores as-is for codex, though we can use 12 when
  landing something that would hold up the queue."*
- 2026-12-10 USER (main 2): *"I'm actually thinking that we might want to always use only Main 2. Main 1 is not needed
  in the deck as the only creature Abyssal Persecutor cannot get haste or pumped. However, we might need to kill or
  Donate it in the second main and that is probably why it did worse."* -> build and measure a main-2-only lever; see
  `docs/design/handoff-donate-2026-12-10.md` item 0.
- 2026-12-29 correction: the prior entry claiming a 2026-12-12 USER ruling to leave the order OFF is withdrawn.
  The original user message has not been verified, and the USER explicitly denies that ruling.
  Do not cite the old ledger attribution as approval. Full-order revision and USER review remain owed.
- 2026-12-12 USER (main 2): *"Let's figure out why it isn't working. This is probably worth doing before landing the changes.
  My suspicion is something is wrong with our handling. Maybe we actually do require the order be on for it to work properly?"*
  The older paired both-on arm was still slower; the current-source 2×2 batch and replay below confirmed this.

## Deck concept

UB Donate / Illusions of Grandeur combo with an Abyssal Persecutor beatdown plan:

- **Illusions of Grandeur** (cumulative upkeep {2}; ETB gain 20; leaves -> controller loses 20)
  + **Donate** (give it to the opponent) -> opponent cannot keep it -> loses 20.
- **Puca's Mischief** -- upkeep exchange of a nonland permanent we control with an opponent's of
  equal or lesser MV (the passive opponent's scheduled 1/1 spawns are legal targets).
- **Abyssal Persecutor** -- 6/6 flying trample for 4, but "you can't win / opponents can't lose";
  removed by Donate, Innocent Blood, or Toxic Deluge once the opponent is at <= 0.
- Cantrip/dig shell: Brainstorm, Ponder, Preordain, Gitaxian Probe, Dig Through Time, Treasure
  Cruise; Thoughtseize, Memory Lapse (goldfish-inert-ish interaction).

## Stage 1 -- coverage (2026-12-09)

Missing (8): Donate, Abyssal Persecutor, Puca's Mischief, Illusions of Grandeur, Dig Through Time,
Dimir Aqueduct, Innocent Blood, Treasure Cruise.
Fetch hold review: Polluted Delta / Flooded Strand hold modelled; **Bloodstained Mire hold NOT
modelled**.

## Open questions for the USER (defaults taken, PROVISIONAL)

- Q1: Does the passive opponent pay cumulative upkeep on a donated Illusions of Grandeur?
  DEFAULT: no (passive opponent takes no optional actions -> sacrificed at its first upkeep,
  loses 20). **RESOLVED 2026-12-10, USER:** *"I guess that's okay for now. It usually becomes difficult to pay very
  quickly and frequently we donate it after paying once ourselves, so it's not a huge deal."* -> default stands.

## CHECKPOINT (2026-12-09 ~13:40 UTC) -- resume here after compaction

- CMC Burn landing (primary checkout, commit f55db197d, 1 ahead of origin): full smoke running
  under our push-queue lease (`push_queue.py hold`, PIDs 3362071/3362072/batch 3362154, 12 workers,
  started 13:12 UTC; `test/logs/smoke/`). A background waiter on PID 3362071 notifies on exit. Next:
  inspect smoke summary + GT (`test/check_gt_logs.py`), `check_references_safe.py`, then
  `push_queue.py land` (or `requeue` on failure), background `gh run watch <id> --interval 60`.
  Viewer-history item VERIFIED: seed-1 reference replays to T6; Blast of Genius's discard frame
  carries its 3 draws (`drew`), the final result carries Calibrated Blast's reveal, index.html
  logs both (`logReveals`/`logDraws` in step() and showResult()).
- Donate: two Opus research agents running (read-only):
  (a) control cluster design -> `docs/design/donate-control-exchange.md` (this worktree);
  (b) Dig Through Time / Treasure Cruise / Dimir Aqueduct / Bloodstained Mire hold + audit of the
      existing deck cards -> `logs/donate/simple-cards-drafts.md` (this worktree, gitignored).
  Next: one Opus integrator agent implements both drafts serially (cards.json + C++, build with
  MTG_BUILD_JOBS=6), 2d review, 2d-bis audits, Stage 3/4 (profile, own DonateProvider), 4-bis suite
  rows, Stage 5 verify (6 threads), claude-play sweep (Claude agents).
- Primary checkout still has the user's untracked `decks/Donate/Donate.cod` (copied here; leave it).
- 2-hourly session cron status timer is armed (`7 */2 * * *`).

## Stage 2 -- cards

### Control-exchange cluster (integrator, 2026-12-09; design `docs/design/donate-control-exchange.md`)

USER CPU cap for this integrator: **3 threads** (the delve integrator has the other 3).

| Card | Tier | Model (params) | Viewer (2c-ter) |
|---|---|---|---|
| Donate | 3 | `donate_own_permanent` + `targeting: player`; searched permanent (`enchant_target` #DN, battlefield identity classes + same-plan hand permanents via `trick_hand_target`), player = opponent autonomously (#PT); `ResolveDonate` both worlds | A: `target` players-only + `target` (loyalty chooser) at apply_one / ResolveDonate |
| Illusions of Grandeur | 3 | `cumulative_upkeep_cost {2}` on the ECHO FAMILY (repeating, age counter first, searched echo axis); `etb_self_lifegain 20`; `ltb_controller_loses_life 20` (FireLeavesBattlefieldTriggers, last controller); opponent-side upkeep `PerformOpponentCumulativeUpkeep` in both opponent_turn lambdas | A: `echo` (reuse) |
| Abyssal Persecutor | 3 | `cant_win_opponents_cant_lose`: derived lock in `OpponentHasLost` / `OpponentLostRaw` / `WonLocked` / `SelfHasLost` (+ PlayOutFrom's own-loss tests), deck stamp `deck_has_cant_lose_lock`; projection gate `PersecutorLockBlocksProjectedWin` at both `wins` sites | none |
| Puca's Mischief | 3 | `upkeep_exchange_control_nonland`; `PerformUpkeepExchange` before the echo obligations, both worlds; searched as ordinals of the UPKEEP LAND-SEARCH PIN STREAM (see deviations) | A: `free_cast` + `target` x2 |
| Innocent Blood | 2 | `spell_each_player_sacrifice_creature`; the Fleshbag resolver with a spell source; own victim searched (`chosen_x` #IB) | A: `sacrifice` (reuse) |
| Toxic Deluge | 1 + opt-in | existing; DonateProvider `CastsModelledInertCard` + `OffersCastNow` only while we control Persecutor (Q5) | existing |

Engine changes beyond the cards: rollout win credit for an opponent-turn LIFE kill (`opponent_lost_in_own_turn`,
`SimulateEndAndStartNextTurn` no longer advances the counter; SimulateToEndImpl's loop head returns the frozen turn) --
a PLAY CHANGE for any deck that kills during the opponent's turn (Mogis/Gods today; Gods is not in the suite);
`DeckUsesSecondMain` Persecutor + lock-breaker pair; `AIEngine.cpp` human main-phase break and `Combat.cpp`
FbProbeCombat no longer open-code `life <= 0`; `DonateProvider` (own class, routed FIRST by Persecutor's param OR
Donate + Illusions' LTB param; does NOT implement ProvenWinlessThisTurn / PostCombatCannotKillOptIn).

### Deviations from the design

- **Puca's Mischief rides the existing upkeep land-search pin stream** (`ConsumeUpkeepLandPin`,
  `UpkeepLandUncoveredPending`, `ChooseRealCrossingLand`) instead of a new `GameState::scripted_upkeep_exchange` +
  a new BoundaryFan axis. Same shape as the Consuming Vapors rebound (one ordinal per trigger, menu width learned
  by the crossing, folded in every key already, executor crossing node already wired) -- a much smaller change
  with the same searched semantics.
- `GainControlOfPermanent` (Kiora III) is left byte-identical; Donate / Puca's use a new `ChangeControlOfPermanent`
  with a label and sickness only for the active player.
- Lands are dropped from Donate's battlefield targets by `DonateProvider::RestrictDonateTargets` (a provider
  prune, not an engine rule); identity folds are the engine's (`RemovalSelfTargetFoldKey`).
- Innocent Blood pins only battlefield creatures (no same-plan hand pins): casting a body to sacrifice it is the
  same as not casting it.
- The second `wins` projection site (the enumeration twin) gets the lock gate but still does NOT add
  `ExtraLethalDamage` (pre-existing asymmetry, untouched).

### Validation (control cluster, 2026-12-09)

- Scenarios: 8 new `test/scenarios/donate_*.json` (T5 pay-then-Donate, same-turn Illusions+Donate, Persecutor +
  main-2 Donate / Innocent Blood / Deluge X=6, Persecutor with no breaker = no win, Puca's exchange, unpayable
  upkeep kills us); full `test/scenarios.sh` 719/719 PASS (3 cores).
- Probe (no profile, delve cards not yet in cards.json so Dig/Cruise/Aqueduct load as unknown):
  `mtg decks/Donate/Donate.cod --games 50 --depth 3 --budget-ms 200 --threads 3` -> **avg 5.46** turns.
  COST WARNING for Stage 4 / the 3x gate: many games are slow (35-240 s at b200; 22 of 50 over 30 s,
  up to 11M units) -- not yet profiled (echo axis on a repeating obligation every turn + Puca's land-pin fan +
  the cantrip shell are the suspects).
- `scripts/audit_card_costs.py --deck decks/Donate/Donate.cod`: rc 0 (12/12 compared match).
- `scripts/audit_card_fields.py` (new cards, snapshot updated for the 5 cards): hard fields match.
- Unit: `test/unit/test_donate_control.cpp` 13 cases PASS; full `mtg-test` (3 cores) 4752/4753 -- the one failure is
  `tier2 overflow: concurrent per-thread stores` (a thread-timing test, untouched code; passes 3/3 re-run alone).
- `scripts/audit_viewer_decisions.py decks/Donate/Donate.cod --no-sweep`: expected types include target / echo /
  sacrifice / free_cast; advisory oracle cross-check flags Donate and Puca's 'target' (they ARE modelled -- the
  regex reads the `targeting` param); the protocol sweep (5h) is not run here.
- `test/check_plan_sig_lockstep.py`: rc 1, PRE-EXISTING (`crackle_targets`, `splice_count` fast-only on the
  parent commit too); the new #DN / #IB keys are in both signatures.

### 2d review (mtg-rules Step 4), per card

- Donate: both targets rechecked at resolution (permanent gone / no longer ours -> nothing); control change is not
  an entering (no ETB, counters kept); owner unchanged. Sorcery timing. OK.
- Illusions: cumulative upkeep triggers at EVERY upkeep of its controller (repeating), age counter BEFORE the
  payment (CR 702.24a), cost per counter; ETB gain to the controller at entry; LTB loss for the LAST controller
  (CR 603.10a), life loss not damage. Leave routes in this pool: sacrifice (echo loop, opponent upkeep, Innocent
  Blood does not hit it). OK.
- Persecutor: static, no stack; "can't lose" read at every predicate check, so removal ends the game at the next
  check (CR 704.5a). Opponent-controlled copy protects us only. OK.
- Puca's: "you may" (decline is an option), both targets rechecked at resolution, MV <= ours, the received
  permanent is sick (CR 302.6). Trigger order vs our cumulative upkeep: ours to choose (CR 603.3b), Puca's first.
- Innocent Blood: simultaneous sacrifice from one snapshot; a player with no creature sacrifices nothing. OK.

### Initial defaults and subsequent rulings

- Q1 passive opponent does NOT pay cumulative upkeep on a donated Illusions (`OpponentPaysCumulativeUpkeep` false).
- Q2 an opponent-turn loss after our turn N credits N in both executor and rollout (rollout fixed).
- Q3 Persecutor: opponent at <= 0 does not lose while we control it; loses at the next check after it leaves.
- Q4 Puca's may have no legal opponent target (spawn patterns 0/1, before spawns arrive) -- accepted, disclosed.
- Q5 Toxic Deluge cast only while we control Abyssal Persecutor.
- Q6 generic cast order.

## Verification

See the dated checks below, especially the corrected-source PGO suite and
completed 15-game Codex-play sweep. The Stage 5c2 leaf check, overnight tier,
and final runtime verifier remain in progress as of 2026-12-12.

## Stage 2 research (b) DONE 2026-12-09 -- `logs/donate/simple-cards-drafts.md` (raw Scryfall in logs/donate/scryfall/)

- Delve absent -> Tier 3 (new `delve` param; searched exile COUNT `#DV<k>`, which-cards inert here;
  shared PayDelve both worlds; mana-bound sites like Hollow One; graveyard size into both state keys).
- Treasure Cruise Tier 1 on delve. Dig Through Time Tier 3 (new look-7-take-2, searched pair variants,
  viewer `dig` twice). The bottom-order and instant-timing simplifications were
  explicitly approved by the user for this goldfish landing on 2026-12-12.
- Dimir Aqueduct Tier 1 (copy Rakdos Carnarium). Bloodstained Mire hold: data fix (Misty precedent
  7c680f8dc, `fetch_hold_human_only`); check antilife/minotaur digests.
- Toxic Deluge is `goldfish_inert` -> DonateProvider must opt in via `CastsModelledInertCard`.
- Engine bug: EquivalenceDiscovery.cpp:160-175 buckets all goldfish_inert cards together (Deluge+Lapse).
- Text-only fixes: Gitaxian Probe note (opponent hand now dealt), Memory Lapse note (own spells targetable).
- To MEASURE (not yet a user question): fetch hold for Brainstorm-shuffle lines (11-14 ruling default
  = no hold; Polluted Delta has a hardcoded `LegacyImmediateOutsideMill` name check).

## MERGE 2026-12-09 ~15:5x UTC
`donate-delve` rebased onto `donate-analysis` (CMakeLists test-list conflict only) and fast-forwarded:
`donate-analysis` HEAD 8bb40c064 = control cluster (54f1886a7, 578624b7b, 12b1c1c6e) + Aqueduct/Mire/notes
(de62568a1) + EquivalenceDiscovery fix (cf3fb8d80) + delve/Cruise/DTT (8bb40c064). Delve status notes:
`logs/donate/delve-status.md` in the (now redundant) `donate-delve` worktree.

OPEN before Stage 4:
1. DEFECT (no-greedy): Dig Through Time's take-2 pick reuses Brainstorm's put-back choice slot, so a plan
   with both searches only one; the other takes the provider default. Give DTT its own slot/axis.
2. PERF: 50-game d3 b200 probe (pre-delve) avg 5.46 turns but 22/50 games > 30 s, worst ~4 min
   (11M units). Unprofiled; suspects: echo decision per plan every turn, Puca fan, cantrip shell.
3. Same-turn delve credit gaps: Thoughtseize-on-self extra discard; line prepay.
4. Generic cast order gained a delve-after-feeders rule (affinity rule 25 analogue).

## PERF + DTT axis (perf agent, 2026-12-09 ~16:00-18:30 UTC)

### Done
- **1d27c3bfe DTT take on its own searched axis** (`Plan::looktake_choice`, `ScriptedLookTake`). OPEN item 1 closed.
  Note found on the way: Dig is ordered after Brainstorm (delve after feeders), and Brainstorm's draw breakpoint
  re-decides the rest of the turn in BOTH worlds, so in practice the joint pick was already reached through the
  continuation; the separate pin matters where no breakpoint intervenes. Pre-existing, NOT fixed: a SECOND
  put-back spell in one plan (two Brainstorms) still takes the provider default (documented card-note limitation).
- `MTG_DONATE_M2_ON_DAMAGE` (heurarm, DEFAULT OFF): opens the post-combat main only on a turn whose combat damaged
  the opponent, instead of the implementer's every-turn main 2 (GoldFishRunner Persecutor pairing).

### Measurements (s2002, 30 games per shape, 6 threads, shared box -> wall is noisy, UNITS are the measure)
Raw per-game lines: `logs/donate/perf/{m0,m1,m2}.games.txt`; tools `slow.py` / `cmp.py` / `cen.py` there.

| arm | d3 b10 units/game | d3 avg wt | d5 b20 units/game | d5 avg wt | d5 ms/game |
|---|---|---|---|---|---|
| A shipped (1d27c3bfe) | 2,170,094 (28 g) | 5.357 | 4,144,897 | 5.333 | 142,341 |
| B `MTG_DONATE_M2_ON_DAMAGE=1` | 1,597,549 (0.74x) | 5.429 | 2,759,981 (0.67x) | 5.433 | 148,384 (load) |
| C B + greedy tail leaf (`leaf_greedy_from_depth 1`) | 617,615 | 5.500 | 1,018,974 (0.25x of A) | 5.500 | 40,672 |
| D B + tail-rollout cantrip defaults (deleted) | 770,447 | 5.633 | 1,159,537 | 5.600 | 42,892 |
| Hinata (same run as C/D) d3 b10 / d5 b30 | 50,431 | 5.440 | 73,343 | 5.480 | 3,173 (d3 2,844) |

- **Ratio vs Hinata (same run, wall, standard rows only):** best arm C 42.1 s / 3.17 s = **~13x**; shipped arm A
  ~45x (cross-run), ~56x in units. **Far over the 3x gate. Do NOT add Donate to the suite yet.**
- Every cheaper arm is WORSE on these seeds: B 8 worse / 3 better; C and D +0.07..+0.3 turns. "Cheaper and worse".
  The 1-ply tail leaf matters on this deck (cantrip lines need searched playouts). D deleted (delete, don't lever).

### Root causes (census `MTG_TURN_CENSUS`, `MTG_LA_HIST`, `MTG_BF_DUMP`)
1. **Mulligan bottom probes dominate a mulligan game** (pre-keep-table bottoming plays every candidate bottom as a
   full game at play settings): seed 2031 gi29 d5 -- real game 20-68K units, probes 1.81M of 1.88M (96%). Keep-
   policy changes are NOT a gate lever (USER 12-05); only play-search cost counts and the probes scale with it.
2. **Aborted iterative-deepening passes**: 51% of gi29's units (leaf-0 run) are 4 passes the start gate admitted
   (c_k x growth estimate) that blew through the 25x-budget overrun ceiling and were discarded. Per-decision use
   of 10-25x the budget is within the engine's design ceiling (kOverrunBudgetMult 25) -- the budget DOES bind, at
   25x; Donate's growth just defeats the estimate. A start-gate change is engine-wide (every deck's play moves).
3. **Every-turn searched main 2** nested a main-2 solve under every main-1 candidate of every rollout turn
   (`[lahist]` T5 post-combat 22,750 lists / 489,577 cands vs 388 / 49,795 pre-combat on gi12).
4. **Brainstorm put-back fans** (ordered class pairs, ~60-90 per Brainstorm; two in hand double it): on gi12
   `MTG_PUTBACK_AXIS=0` takes 174K -> 57K units (upper bound on any put-back treatment). Most of it is in the
   TAIL rollout's 1-ply lists (beyond the horizon), the rest in-window.
5. Not the cause: the echo/Illusions axis and Puca's crossing were not visible in any hot list (not measured
   separately -- `MTG_ECHO_AXIS=0` is the cheap check, owed).

### Open questions for the USER (defaults kept)
- **Main-2 placement (USER-owned):** the every-turn main 2 came from the implementer's Persecutor pairing. The
  damage-only main 2 (`MTG_DONATE_M2_ON_DAMAGE=1`) is 0.67-0.74x units but measured slightly worse (8 worse / 3
  better of 58 paired games). Default kept: every-turn main 2. Recommendation: keep OFF unless a larger A/B says
  otherwise.

## PERF, part 2 (perf agent #2, 2026-12-09 ~18:30-21:00 UTC)

All on s2002, 30 games/shape, 6 threads on a shared box (wall noisy; UNITS are the measure). Raw lines + manifests:
`logs/donate/perf/{c1_single,c2_lever,p1_base,p1_price,p2}.*`. `cmp.py` pairs games by (job, gi).

### Step 1 -- single-game upper bounds (seed 2031 gi29 d5 b20 / seed 2014 gi12 d3 b10, units, win turn)
| arm | gi29 | gi12 |
|---|---|---|
| base | 1,482,002 wt5 | 620,548 wt6 |
| `MTG_ECHO_AXIS` off | 1,478,934 (1.00x) wt5 | 620,527 (1.00x) wt6 |
| `MTG_PONDER_AXIS=0` | 1,312,197 (0.89x) wt5 | 685,940 (1.11x) wt6 |
| `MTG_PUTBACK_AXIS=0` (upper bound, not a lever) | 779,077 (0.53x) wt5 | 56,541 (0.09x) wt6 |
| `MTG_PUTBACK_PRICE` (gross, incl. price) | 2,066,925 wt5 | 653,939 wt **7** |
Echo is not a cost. The put-back fan is THE cost driver; Ponder's order axis is minor.

### Step 1 -- pooled `MTG_PUTBACK_PRICE` arm (same binary 222c11a, base and price as two 3-thread processes)
| shape | base units/g | price units/g gross / NET | base avg wt | price avg wt | per-game |
|---|---|---|---|---|---|
| d3 b10 | 2,718,601 | 3,195,235 / 2,190,882 (0.81x net) | 5.367 | **5.500** | 3 slower (gi4 5->7, gi12 6->7, gi28 5->6), 0 faster |
| d5 b20 | 4,144,897 | 5,083,270 / 3,503,836 (0.85x net) | 5.333 | 5.333 | none |
**Verdict: WORSE (d3 +0.133 turns, 0 better / 3 worse); stays OFF.** (The base arm reproduces m0's d5 units exactly;
m0's d3 had 28 games, these 30.)

### Step 2 -- sound folds: none left of consequence (evidence)
- **F3 mirror fold never fires on Donate**: `[pb-fold-x] F3 groups=0` over 1.30M fan tables (pooled base). The plan-level
  window needs a tutor / trailing land-search activation after the put-back; Donate's fetches resolve AT the land drop
  (no hold) and a base plan never puts the land after its casts (no `LandOrderMatters`), so "Brainstorm, then fetch"
  exists only as a breakpoint CONTINUATION.
- **Node-level F3** (that continuation): the mirror child (b,a)+fetch reaches the identical state as (a,b)+fetch, and
  the node's cross-pend post-apply dedup already discards it before any rollout (`[bp-node] child_dupes` = 577,884 of
  1,339,084 children, pooled base). A pre-apply fold would save only the apply + key build, and a folded child is still
  charged its unit (the NodePutBackFold contract) -- units unchanged. Not built.
- **Gitaxian Probe pay-life vs pay-U twins**: already folded by `SubsetPhyrexianDominated` (weak dominance; off in human play).
- Ordered put-back pairs over a library that is NOT shuffled before the next draw are genuinely distinct states (each
  order changes a later draw), so there is no further identity: the residue is real breadth, which is why the
  remaining lever is a budget RE-PRICE (below), not a fold.

### NEW LEVER -- `MTG_NESTED_EXH_PUTBACK` (heurarm NESTED_EXH_PUTBACK, DEFAULT OFF)
The design's B2 in its Brainstorm form (cantrip-search-optimization.md 3.4; `MTG_NESTED_EXH_AXIS` is the Ponder form):
once the decision budget is EXHAUSTED, a nested (non-enforcing) SolveWithLookahead admits put-back variants only below
rank W (`MTG_NESTED_EXH_PUTBACK_W`, default and minimum 2: the provider's default pair + the next). Budget-staged
admission: inert at an unlimited budget and before exhaustion, never collapses a fan to one option, root / bp-node /
FSLineWin hosts untouched. Lever off = byte-identical (base units reproduce exactly).
Single games: gi12 620,548 -> 344,162 (0.55x) wt6=6; gi29 1,482,002 -> 1,002,758 (0.68x) wt5=5.
Pooled (p2, ONE batch with Hinata):
| shape | A shipped units/g, ms/g, avg wt | N (+lever) | NP (+lever + `MTG_NESTED_EXH_AXIS`) |
|---|---|---|---|
| d3 b10 | 2,718,601 / 142,723 / 5.367 | 1,192,050 (0.44x) / 75,118 / 5.333 | 1,032,195 (0.38x) / 42,443 / 5.333 |
| d5 b20 | 4,144,897 / 84,483 / 5.333 | 1,651,200 (0.40x) / 40,508 / 5.300 | 1,542,205 (0.37x) / 51,281 / 5.300 |
Per game (N and NP identical): d3 gi22 6->5 (faster); d5 gi9 7->6, gi22 6->5 (faster), **gi18 6->7 (slower)**.
3 faster / 1 slower in 60 -- cheaper AND better on these (training) seeds. Held-out A/B: see below.

### Step 3 -- the iterative-deepening waste (engine-wide; NOT changed)
Pooled base (60 games, `MTG_ROLLOUT_STATS`): `id_pass starts=2242 aborted=1110 rescuable=662 waste_units=134.8M`
of `units_total=205.9M` -> **65.5% of Donate's units are passes discarded at the 25x overrun ceiling** (price arm:
77.1%). `rescuable` = the aborted pass had already proven a strictly better win, which `MTG_ID_ANYTIME` (default ON)
keeps, so those units are not wholly lost. Anatomy (gi12 census): the T3/T4 decisions' FIRST FSLine pass blows through
225K units (25 x 9,000) and is discarded with nothing committed (`lad_commit_units=0`), so ~73% of that game is waste.
How a fix would look (all are play changes for EVERY deck, so the USER's call / an engine-wide A/B):
1. An in-pass projection abort for the FSLine ladder, the twin of SolveWithLookahead's root `kOverrunBeta` guard
   ("finish if almost done, else abort"): once the budget is exhausted, project the pass from root candidates done and
   abort as soon as the projection clears the ceiling, instead of spending to 25x first. Re-price; inert at unlimited.
   Moves: where an aborted pass would have finished under 25x (lost commit) and what the anytime rescue keeps.
2. A start-gate estimate that sees a fan's width (per-root-candidate cost x projected candidate count) instead of the
   pure growth ratio c_k^2/c_(k-1), which Donate's put-back fan defeats.
3. Making passes complete instead of abort -- which is what `MTG_NESTED_EXH_PUTBACK` does from the deck side (it
   removes the post-exhaustion fan work that drives the passes into the ceiling).

#### `MTG_NESTED_EXH_PUTBACK` held-out A/B (s5005, 50 games/shape, A vs N interleaved in ONE pooled batch; `p3_heldout.*`)
| shape | A units/g | N units/g | A ms/g | N ms/g | A avg wt (wins) | N avg wt (wins) | per game |
|---|---|---|---|---|---|---|---|
| d3 b10 | 1,381,971 | 860,717 (0.62x) | 45,789 | 29,263 (0.64x) | 5.660 (50) | **5.520** (50) | 5 faster (gi8 6->5, gi36 7->6, gi39 7->5, gi42 8->5, gi49 8->7), 1 slower (gi33 5->6) |
| d5 b20 | 2,088,706 | 1,188,987 (0.57x) | 48,667 | 30,980 (0.64x) | 5.490 (49) | **5.360** (50) | 7 faster (gi0 6->5, gi10 no-win->5, gi20 7->5, gi25 6->5, gi31 7->5, gi36 7->6, gi39 7->5), 3 slower (gi15 7->8, gi33 5->6, gi49 6->7) |
**Cheaper AND better overall on held-out seeds** (d3 -0.140, d5 -0.130 avg turns plus one extra win; 12 faster / 4
slower over 100 paired games; 0.57-0.62x units). It is a budget re-price, so it is the CLAUDE.md "good shape" (inert at
`--budget-ms 0`). It moves only decks that play a put-back card (Brainstorm / Brainsurge: Donate, Cyclone, Niv) and only
when the flag is on; DEFAULT OFF here. Recommendation to the USER/parent: adopt (default ON) after the slower games'
d8 b0 recovery check and an A/B on the other put-back decks (Cyclone, NivMizzetCombo), since ON would move their play
and GT too. Recovery probe (d8 b0, `abandon_units` 20M, `p4_recovery.*`): all three slower games (seeds 5020 gi15, 5038 gi33, 5054 gi49) were ABANDONED at 20M units (456-974 s each) -- d8 unbudgeted is intractable for Donate today, so the recovery bar cannot be checked at that cap (OWED; it needs either a much larger cap or the ID-waste fix first). The lever is inert at b0 by construction, so the d8 b0 answer is the same with it on or off.

### Step 4 -- pooled re-measure, Donate + Hinata in ONE batch (p2, s2002; `p2.*`)
Metric = suite_gate's: max pooled ms/game over the searched (depth, budget) shapes. Hinata same run: d3 b10 2,500,
d5 b30 3,394, **hinata2hg d5 b30 3,562 ms/g (worst shape)**; units d5 62,803/g. 3x gate = 10,686 ms/g in this run.
| Donate arm | worst shape ms/g | ratio vs Hinata (wall) | d5 units/g vs Hinata d5 units/g |
|---|---|---|---|
| A shipped | 142,723 (d3) | **40.1x** | 4,144,897 = 66x |
| N `MTG_NESTED_EXH_PUTBACK` | 75,118 (d3) | **21.1x** | 1,651,200 = 26x |
| NP N + `MTG_NESTED_EXH_AXIS` | 51,281 (d5) | **14.4x** | 1,542,205 = 25x |
Wall on the shared box is noisy (A's d3 shape ran slower per game than its d5 shape despite fewer units). Donate is far
over the 3x gate in every arm: NOT added to the suite. `suite_gate.py --require decks/Donate` -> BLOCKED (rc 3, not in
the suite); `--cost` cannot run until it is (it measures through `regression.sh --deck`). Committed table: hinata
6,251 ms/g on the reference box (3x = 18,753).
Avg win turns (s2002): A 5.367 d3 / 5.333 d5; N and NP 5.333 / 5.300. Held-out s5005: A 5.660 / 5.490, N 5.520 / 5.360.

### What is left between Donate and 3x (ordered by size)
1. ID waste: 65.5% of shipped units are discarded passes (engine-wide; fix shapes above; USER/parent decision). **CORRECTED in part 3: true discarded-pass waste is ~5.7%; the 65.5% double-counts nested aborts and counts rescued passes.**
2. Mulligan bottom probes (~96% of a mulligan game before a keep table) -- they shrink with every play-cost cut, and
   the keep table removes them; keep policy itself is NOT a lever (USER 12-05).
3. Every-turn searched main 2 (`MTG_DONATE_M2_ON_DAMAGE`, USER-owned, OFF): 0.67-0.74x units, slightly worse.
4. The 1-ply tail leaf (`leaf_greedy_from_depth 1`): ~0.25x units but +0.1..0.3 turns -- cheaper and worse.

## PERF, part 3 (perf agent #3, 2026-12-09 ~21:15- UTC)

Raw: `logs/donate/perf3/` (b1 = Donate s2002 30 games/shape, arms A/P/P2/NP + Hinata in ONE pooled 6-thread batch on
binary `mtg.idp1`; `pair.py` pairs games by (shape, gi), `sim.py` replays the cut rule offline from the lever-OFF
trace). Lever OFF is byte-identical to the previous binary (A digests d89dfbd6524f2f0c / 38f8d54d124fc1af and units
equal p2's exactly). Box shared (load 25-32 on 24 cores), so wall is noise; UNITS are the measure.

### Correction: the "65.5% ID waste" is mostly NOT waste
`[rollout-stats] id_pass ... waste_units` sums every abort site (the top-level ladder, nested ladders, the escalation
and SolveWithLookahead pass ceilings), so a nested abort inside a top-level pass is counted twice, and it counts a
RESCUED pass (cut at 25x, its proven best line committed by `MTG_ID_ANYTIME`) as waste. New print-only trace
`MTG_IDPROJ_TRACE` (`[idproj]` per pass-root candidate, `[idproj-pass]` per top-level pass) splits the top-level
passes of A (1,984 passes, 196M units = ~95% of A's 206M):

| top-level pass outcome | passes | units | share |
|---|---|---|---|
| pass 1 completed | 1,297 | 78.7M | 40.2% |
| pass 1 cut at 25x, RESCUED (its best line is the commit) | 326 | 103.7M | 52.9% |
| pass 1 cut at 25x, discarded | 26 | 7.7M | 3.9% |
| pass >= 2 completed | 325 | 2.3M | 1.2% |
| pass >= 2 cut, discarded | 10 | 3.6M | 1.8% |

**True discarded-pass waste is ~5.7% of Donate's units**, so no ID-pass fix can move Donate far: its whole ceiling is
~40x -> ~38x. The start gate barely matters (deeper passes are 3% of units). Donate's cost IS pass 1: the decision's
only pass, a depth-1 search whose leaf rollouts (searched rollouts with nested per-turn solves and Brainstorm fans)
cost several decision budgets EACH. Median pass 1 has 15 root candidates, and its costliest root candidate holds 50%
of the pass's units (p25 27%). Once the 25x ceiling trips, the rest of the root list costs ~1 unit each, so the cut
itself is already prompt.

### Task 1 -- projected pass abort (`MTG_ID_PROJ_ABORT`, heurarm ID_PROJ_ABORT; DEFAULT OFF) -- REFUTED
Design: at the ladder's PASS ROOT (FSLineWin with the ladder's arm flag), before each root candidate after the first,
once the decision budget is exhausted, project the pass's total as (pass units so far) x n / i; if that exceeds
`MTG_ID_PROJ_ABORT_X` (default 1.0) x the armed ceiling's allowance, tighten the ceiling to the units used, so every
host and the ladder take exactly today's overrun path (same unwind, same anytime rescue, same rollback). Inert at
`--budget-ms 0` by construction (never Exhausted; the ceiling is LLONG_MAX). What it changes at a finite budget: a
pass projected not to finish is cut earlier, so the rescue keeps the best of FEWER root candidates, and a misjudged
pass (one that would have finished under 25x) loses its completed commit. Variant `MTG_ID_PROJ_ABORT_P2` arms it only
on a pass with a completed pass below it (pass >= 2, the turn-complete form).

| arm (s2002, 30 g/shape) | d3 b10 units/g | d3 avg wt | d5 b20 units/g | d5 avg wt | per game |
|---|---|---|---|---|---|
| A shipped | 2,718,601 | 5.367 | 4,144,897 | 5.333 | -- |
| P `MTG_ID_PROJ_ABORT` (X=1) | 1,710,424 (0.63x) | **5.867** | 2,505,747 (0.60x) | **5.733** | d3 9 slower / 1 faster, d5 8 slower / 1 faster |
| P2 (pass >= 2 only) | 2,715,814 (1.00x) | 5.367 | 4,137,524 (1.00x) | 5.333 | digest-identical to A |
| NP (P + `MTG_NESTED_EXH_PUTBACK`) | 577,290 (0.21x) | 5.600 | 880,699 (0.21x) | 5.533 | vs N alone (p2: 5.333 / 5.300) clearly worse |

Offline replay of the rule on A's trace (`b1.sim.txt`): the mean-cost projection badly over-predicts because the
cost is front-loaded in one or two heavy candidates. At X=1 it cuts 743 passes, 381 of which COMPLETED in A; commits
change in 310 passes, 284 to a worse projected win and 0 to a better one. Even at X=16 it changes 31 commits, all
worse. The 25x exploration is load-bearing on this deck, as the 2026-09-08/09 ceiling sweeps found engine-wide.
**Verdict: worse on the deck it was built for (+0.50 / +0.40 turns); fails the adoption bar, so no cross-deck sample
was run for it** (every deck's aggregate must be net <= 0, and Donate's is +15 / +12 turn-sum). P2 is inert on
Donate (saves 0.1-0.2% of units). Both stay DEFAULT OFF; the lever and the trace stay in the tree for the record
pending the USER (conventions rule 5: delete the losing branch with sign-off).

### Ratio vs Hinata (same run b1, wall; worst shape ms/game, heavy contention)
Hinata: d3 b10 5,610, d5 b30 8,357 (worst), 2hg d5 b30 5,267 ms/g; d5 units 73,591/g.
| Donate arm | worst shape ms/g | ratio | d5 units/g vs Hinata d5 |
|---|---|---|---|
| A shipped | 198,833 (d5) | 23.8x | 56x |
| P | 90,789 (d5) | 10.9x | 34x |
| NP | 42,060 (d3) | 5.0x | 12x |
Wall is untrustworthy here: P2's d3 ran 141 s/g against A's 92 s/g for the same units. By units, shipped Donate is
~56x Hinata at d5.

### Task 2 -- `MTG_NESTED_EXH_PUTBACK` on the other put-back decks (held-out s61061, ONE pooled 4-thread batch, `t4.*`)
Every shipping list holding Brainstorm / Brainsurge: Unpredictable Cyclone, NivMizzetCombo, and **Worldfire** (4
Brainstorm; not in the brief's list, but ON would move it too). All their REGRESSION-tier searched shapes, A vs N
interleaved, 100 games/shape (Worldfire 30), 1,380 games.

| shape | games | A avg wt | N avg wt | digest | units/g A -> N |
|---|---|---|---|---|---|
| cyclone d3 b10 | 100 | 4.690 | 4.690 | identical | 45,020 -> 45,021 |
| cyclone d5 b20 | 100 | 4.580 | 4.580 | identical | 52,615 -> 52,616 |
| cyclone2hg d3 b10 | 100 | 4.730 | 4.730 | identical | 71,606 -> 71,608 |
| niv d3 b10 | 100 | 4.580 | 4.580 | identical | 18,469 -> 18,469 |
| niv d5 b20 | 100 | 4.510 | 4.510 | identical | 26,429 -> 26,429 |
| niv2hg d5 b20 | 100 | 4.510 | 4.510 | identical | 25,954 -> 25,954 |
| worldfire d3 b10 | 30 | 4.733 | 4.733 | identical | 20,977 -> 20,977 |
| worldfire d5 b20 | 30 | 4.567 | 4.567 | identical | 37,591 -> 37,591 |
| worldfire2hg d5 b20 | 30 | 4.633 | 4.633 | identical | 39,128 -> 39,128 |

**Play-neutral on all three (every digest identical, 0 games moved; units +0 to +0.004%).** These decks rarely reach
an exhausted budget with a put-back fan inside a nested solve, so the admission never binds. Default ON would
therefore move Donate only (held-out s5005: 0.57-0.62x units, d3 -0.140 / d5 -0.130 turns, 12 faster / 4 slower).
The open item for adoption is still the d8 b0 recovery of Donate's slower games, which is intractable at 20M units
(the lever is inert at b0, so that answer does not depend on it).

### What this leaves
The route to 3x runs through pass-1 rollout cost, not ID passes: `MTG_NESTED_EXH_PUTBACK` (and `_AXIS`) is the
working shape (per-rollout work re-priced after exhaustion, which is what is actually expensive); then the
every-turn searched main 2 (USER-owned) and the mulligan bottom probes (keep table).

## PERF, part 4 (perf agent #4, 2026-12-10 ~00:30- UTC)

Scratch: `build/scratch/claude-donate/p5..p11` (manifests, `.out`/`.err`, game traces); tools `cand.py` (per pass-root
candidate cost), `top.py` (costliest candidate per pass), `sites.py` (per-site units of it), `hist.py` (nested lists under
it), `glog.py` (game-log diff) in `build/scratch/claude-donate/`. 4 threads throughout.

### Task 1 -- `MTG_ID_PROJ_ABORT` / `_P2` deleted (c9e99143f)
Refuted in part 3, so deleted (heurarm slots, projection, rollout-stats line, ladder arming). `MTG_IDPROJ_TRACE` stays
print-only and now prints every root candidate (i=0 too) with its plan, axis pins (`pb`/`pbg`/`po`/`lt`/`bp`) and, under
`MTG_P17_LEDGER`, the thread's per-site units; `[idproj-hist]` (same flag) lists the nested SolveWithLookahead lists
scored under each root candidate costing >= `MTG_IDPROJ_HIST_MIN` (20000) units. Flags off = byte-identical: the A and N
arms of s5005 gi15/33/49 and s2031 gi29 / s2014 gi12 reproduce their recorded units and win turns exactly. Unit tests
4764/4764, scenarios 722/722.

### Task 3 -- the four slower held-out `MTG_NESTED_EXH_PUTBACK` games (s5005; A = lever off, N = on)
Win turn per arm and budget (clairvoyant play, the engine default), and under the KNOWN-TOP BLIND (`blind_salt`: only the
library positions the player does not know are re-randomised; Brainstorm put-backs, Ponder/Preordain keeps stay known):

| game | A b20 | N b20 | A b100 | N b100 | A b200 | N b200 | blind A / N (salts) | first divergent decision |
|---|---|---|---|---|---|---|---|---|
| gi15 d5 (s5020) | 7 | 8 | 8 | 7 | 8 | **6** | 8.67 / 8.67 (6; every salt equal) | T1: A casts Gitaxian Probe (+ Preordain in main 2), N passes; both valued 7 |
| gi49 d5 (s5054) | 6 | 7 | 7 | 7 | 7 | **6** | 8.50 / 8.33 (6) | T1: A casts Innocent Blood, N holds it to T2 (A 7, N 6 predicted); A's spare T3 mana casts Ponder |
| gi33 d5 (s5038) | 5 | 6 | 5 | 6 | 5 | 6 | 8.15 / **7.85** (20; N 5 faster, 2 slower) | T1: A Preordain, N Ponder -- a TIE, both valued 6 |
| gi33 d3 (s5038) | 5 | 6 | 5 | 6 | 5 | 6 | 8.35 / **8.20** (20; N 5 faster, 1 slower) | same |

* **gi15, gi49: recovered by a larger budget with the lever ON** (b200: 6 and 6, as good as or better than A at any
  budget; A itself gets WORSE with budget, 7 -> 8 and 6 -> 7). Not lost lines: budget-bound noise of a cut search.
* **gi33: not recovered by budget (N = 6 at b20/b100/b200, d3 and d5, one digest), but recognisable as clairvoyance.**
  The T1 choice is a tie (Ponder and Preordain both valued 6 in both arms); the lever moved the tie-break. A's T5 then
  rests on cards unknown at T2 (Illusions drawn T3, Donate found by the T3 Ponder): A's T2 pass predicts 5 only through
  the real library order. N's branch also held a T5 (T2 Preordain keeping the KNOWN Flooded Strand and bottoming Illusions
  draws Strand, then Memory Lapse, Donate) that likewise needs the unknown Donate position; N's T2 pass valued it 6 (its
  Preordain candidates were answered from T1's subtree for 200-378 units). Under the known-top blind the base arm's edge
  is gone: over 20 salts N is 0.30 (d5) / 0.15 (d3) turns BETTER than A (se 0.31 / 0.21).
* **Side finding (not a lever question, but it frames every Donate number):** under the known-top blind these four
  hands average 7.9-8.7 against 5-7 clairvoyant, and many salts do not win by the max turn. Donate's clairvoyant numbers
  lean heavily on clairvoyance -- above all on fetch-land shuffles (10 fetches: each crack reshuffles away a Ponder /
  Brainstorm keep, and the clairvoyant search knows the post-shuffle order) and on the dig spells' unknown cards.

### Task 2 -- what the costliest pass-1 root candidate is, and why (s2014 gi12 d3 b10, s2031 gi29 d5 b20, s5020 gi15 / s5054 gi49 / s5038 gi33 d5 b20)
* **WHICH plan:** no single card. Over 39 heavy top-level passes (>= 20K units) the costliest root candidate was the
  FIRST one scanned (i=0) in 19, and in 20 it was scored with NO incumbent (best = max_turns+1, so nothing below it can
  cut). Its plan is whatever the provider ranks first: Ponder / Preordain / Gitaxian Probe at T1-T3, Brainstorm (gi15
  T3: one Brainstorm candidate consumed the WHOLE 25x ceiling, 450,000 units), Innocent Blood, Treasure Cruise, Donate
  (gi15 T6: 79% of its pass), even `<pass>` (gi29 T3: 92%). Later candidates are cheap because the incumbent bounds them.
  Brainstorm's root fan is a separate shape: g12 T4 has 138 put-back root candidates at ~15K units each, so the 25x
  ceiling cuts it after ~14 of them.
* **WHY it costs half the pass:** its leaf rollouts. Per-site units of the costliest candidates (`MTG_P17_LEDGER`):
  `la_cand` 66% (one unit per candidate of a NESTED SolveWithLookahead list), rollout steps 15%, greedy fallback 15%,
  `la_bp_wave` 3%; breakpoint nodes, main-2 FSLine and the put-back price are ~0. The nested lists under them
  (`[idproj-hist]`, 2.22M candidates over gi12 + gi29 + gi15): **~90% are POST-COMBAT (main-2) lists at rollout nest 1,
  depth 1** -- the every-turn searched main 2 runs one main-2 solve under EVERY main-1 candidate of every rollout turn
  (~53 main-2 lists per main-1 list; 35,946 main-2 lists vs 682 main-1 lists at T+1). 36% of the nested candidates are
  Brainstorm put-back clones, 5% other fans (Ponder / look-top); the largest single list held 13,796 candidates.
* **Transposition census (`MTG_XTURN_DUP_CENSUS`, print-only; gi12 + gi29 + gi15 + gi49, units unchanged):** of 3.29M
  main-2 candidates that reach the post-apply point, **1.40M (42.6%) land on a state an EARLIER main-1 candidate of the
  same main-1 list already reached through its own main 2** (P then Q in main 2 = P+Q in main 1 then nothing), beyond the
  within-list dedup. `[m2-search-memo]` hits only 20% (72K of 362K): it keys on the post-main-1 position, so it cannot
  see these.
* **Candidate SOUND collapse (NOT built; for the successor):** skip such a cross-list duplicate before its rollout. Why it
  should be exact on win turns: the earlier main-1 candidate Y already scored state S, so Y >= S; a later X whose best
  child is S can at most TIE Y, and a tie only changes which equal-win plan a rollout plays, not its win turn (the
  main-1 tie-break is `plan.value`, plan-dependent, so the chosen rollout plan CAN change on ties -- the rollout's win
  turn cannot). Requirements found: key the set by (post-apply state, list depth, max_turns, kill-only mode) and scope it
  to one main-1 list (same turn and rollout nest); TAINT the m2 search memo (`SearchedSecondMainMemoized` must not store a
  main-2 result whose list skipped a cross-list duplicate -- it would be served in another context); the m1 rollout memo
  is safe (the skips are a deterministic function of its own key). It saves only POST-apply work (the `la_cand` unit is
  charged before apply), so at most the rollout share (~36% of units) x 42.6%. A pricing probe is wired
  (`MTG_XTURN_M2_FOLD_PROBE=1`: skips with no memo taint, so a PRICE, not a lever) and the binary is built, but the
  probe batch was NOT run (context handoff). Second candidate, unmeasured: the main-1 candidate re-rolls the SAME
  post-(X, main-2 pick) state its main-2 list just scored (ApplySecondMainInSearch applies the pick and the main-1
  candidate's rollout runs again from there) -- reusing that score would be an identity when the depth and cutoff
  match.
* **What does not move this:** the 25x ceiling and the ID ladder (part 3). The la_cand mass is the NUMBER of nested
  candidates, ~90% of it the every-turn searched main 2 -- the USER-owned main-2 placement (`MTG_DONATE_M2_ON_DAMAGE`,
  OFF, measured 0.67-0.74x units but slightly worse in part 1) is the only lever that removes it wholesale.

## PERF, part 5 (perf agent #5, 2026-12-10 ~04:50- UTC)

Scratch: `build/scratch/claude-donate/{v1,v2,x1}` (manifests, `.out`/`.err`; `x1/pair.py` pairs A_/F_ jobs per game from
`MTG_SLOW_GAME_MS=1` lines). 4 threads throughout; box shared, so wall is noisy and UNITS are the measure.

### Task 1 -- HEAD 48cafe6bb diagnostics validated
Unit tests 4764/4764, scenarios 722/722 on 48cafe6bb as committed. Nothing to fix.

### Task 2 -- `MTG_NESTED_EXH_PUTBACK` adopted, DEFAULT ON (715becc01)
`EnvOn("MTG_NESTED_EXH_PUTBACK", true)`, `=0` off; heurarm comment and code comment cite the part 2-4 evidence. The new
binary with the fold off reproduces the old lever-on units exactly (s2014 gi12 d3 b10 344,162; s2031 gi29 d5 b20
1,002,758). Unit tests 4764/4764, scenarios 722/722.

### Task 3 -- the main-2 cross-list transposition fold (`MTG_XTURN_M2_FOLD`, heurarm XTURN_M2_FOLD)
* **Agent #4's probe over-counted and was unsound as a lever.** It keyed the seen-set on the main-2 LIST depth and
  checked "earlier" against `reframe_seen`, which is per PASS: a depth >= 2 main-2 list's second pass found its own
  first pass's states in the set and skipped them. Priced anyway (p10, s2014 gi12 / s2031 gi29 / s5020 gi15 /
  s5054 gi49, old binary): 1.45M skips, units only -0.5..-2.2%, digests identical.
* **Depth matters for the soundness argument.** Main-1 pass k re-rolls each candidate at sub_depth k, while its main-2
  lists (depth k) score their candidates at sub_depths 0..k-1, so "the earlier list's pick <= S" bounds the main-1
  incumbent only where the two depths match: main-1 pass 0 (its main-2 lists run at eff depth 1, pass 0).
* **First form (commit 3f381cb9b): SKIP + TAINT, pass-0 only.** Skip the duplicate in the later list; the list result
  then changes, so a list that skipped is never stored in the searched-m2 memo. Records only from passes that ran to
  the end. Verify (`MTG_XTURN_M2_FOLD_VERIFY=1`, 6 games): 322,597 duplicates compared, 0 score mismatches; 338,769
  main-1 incumbent checks (incumbent <= earlier score), 0 violations. So it is SOUND on the main-1 win turn. But it
  COSTS units: pooled batch `x1/all.*` (one batch, 1,196 games, A = `MTG_XTURN_M2_FOLD=0` vs F):

  | Donate shape | units/g A -> F | ms/g A -> F | avg wt A -> F | per game |
  |---|---|---|---|---|
  | s2002 d3 b10 (30) | 1,192,050 -> 1,203,980 (1.010x) | 81,386 -> 83,540 | 5.333 -> 5.333 | digest differs, no win turn moved |
  | s2002 d5 b20 (30) | 1,651,200 -> 1,662,214 (1.007x) | 100,735 -> 110,874 | 5.300 -> 5.300 | digest identical |
  | s5005 d3 b10 (50) | 860,717 -> 889,089 (1.033x) | 56,351 -> 41,051 | 5.520 -> **5.460** | gi10 7->6, gi15 8->7, gi25 6->5 |
  | s5005 d5 b20 (50) | 1,188,987 -> 1,306,852 (1.099x) | 70,425 -> 83,598 | 5.360 -> 5.380 | gi0 5->6 |
  | s2002 d3 **b0** (8) | all 8 games ABANDONED at 5M units in both arms -- d3 unbudgeted is intractable for Donate | | | |

  Cross-deck (146 searched regression shapes, standard format, 3 games each, seed 9301, each deck's profile; one d3
  and one d5 shape per deck at the lowest regression budget): **144/146 digests identical**; niv d5 and shadowborn d5
  digests moved with no win turn changed; units 1.0065x overall, shadowborn d3 **1.44x at an identical digest**, niv d5
  1.10x, most others within +-2%.
  **Root cause of the extra units:** the duplicate's rollout is cheap (Donate's sub_depth-0 rollouts are greedy
  playouts, and wins are already `SimulateToEnd` TT hits), while the TAINT forfeits m2-memo stores, so later arrivals
  at the same post-combat position re-solve whole main-2 lists (`la_cand` units, charged per candidate before apply):
  F solved 7% more armed main-2 lists than the unfolded verify run (398,905 vs 371,796) on the 6 games. Same play,
  more units = the fold was removing less than it added.
* **Second form (WIP, built, measured on 6 games only -- see the handoff): SERVE instead of skip.** The later list
  serves the recorded rollout tuple (win, graded leaf, life, inf) where the record IS this rollout's answer (exact under
  its own cutoff and within this candidate's cutoff); every other step of the candidate runs. The list returns the
  plan it would have returned, so no taint, no pass-0 restriction (the key carries the rollout sub_depth), and it is an
  identity at any depth. Verify now checks the whole served tuple.
  Measured (`v2/*`, binary `mtg.xf2`, the 6 games s2014 gi12 d3 b10, s2031 gi29 / s5020 gi15 / s5054 gi49 / s5038 gi33
  d5 b20, s5038 gi33 d3 b10): **units and digests identical to the fold-off arm in all 6** (so play is unchanged:
  the served rollouts cost no budget units -- they were unit-free playouts or TT hits); 269,786 rollouts served of
  339,957 duplicates; verify: 323,562 full served-tuple comparisons (win, graded leaf, inf), **0 mismatches**. Wall
  per game F vs A: 13.1 / 13.8 s, 28.0 / 27.5, 67.1 / 66.4, 3.6 / 4.0, 2.9 / 3.0, 30.2 / 30.2 (4 concurrent, noise
  level). A sound identity that removes CPU work and changes nothing else: DEFAULT ON per the collapse rule.
  OWED (successor): unit tests + scenarios on the serving form, the pooled cross-deck digest/units sample (expected
  identical everywhere since units are unchanged), then commit; second identity (task 4) unmeasured.

## PERF, part 6 (perf agent #6, 2026-12-10 ~08:20-10:40 UTC; handed to Codex mid-task)

Scratch: `build/scratch/claude-donate/{v3,cg,x2}`; binaries `mtg.xf2` (= 733ed98b6), `mtg.xf3` (733ed98b6 + clean-record
rule + verify instrument). 4 threads max; box load 21-35 on 24 cores, so wall is noise and the CPU measure here is
CALLGRIND INSTRUCTION COUNTS (exact, contention-free; `perf` has no HW counters under WSL).

### Task 1 -- the serving form (733ed98b6) validated
Unit tests: fold ON 4764/4764; fold OFF 4763/4764, the one failure (`test_keep_table.cpp:289`, keep-table loader) a
collision of the two concurrently running `mtg-test` processes in one shared TmpDir -- rerun alone 8/8 pass. Scenarios
722/722 both ways.

### Task 2/3 -- what the fold actually removes (it removed nothing; it ADDED ~1-2% instructions)
* **Every served duplicate was already a leaf-table HIT with the fold off.** New verify counters (`mtg.xf3`,
  `MTG_XTURN_M2_FOLD_VERIFY=1`, the 6 part-5 games): 269,786 servable duplicates, their fold-off re-rolls cost
  **0 units in total** and moved **no** watermark; 0 tuple mismatches. (The unservable duplicates' re-rolls cost 126,666
  units, so serving those would NOT be an identity.) The earlier rollout STORED its clean result, so the duplicate's
  rollout is one BuildSimKey (~5.4K instructions; 830K calls on g12) + one lookup. That is all a serve can save.
* **Callgrind, fold OFF vs ON (733ed98b6 semantics, `mtg.xf3`), same units and digests:**
  s5038 gi33 d3 b10 16.256G -> 16.434G Ir (**+1.10%**); s2014 gi12 d3 b10 100.398G -> 102.499G (**+2.09%**).
  Attribution (g12, inclusive): `BuildDedupKey` 2.31G -> 4.42G -- the fold built the dedup key a SECOND time per armed
  main-2 candidate (2.33M candidates for 270K serves) instead of reusing the within-list dedup's key.
* **Not an exact identity by construction either.** `BuildSimKeyBase` bills one `workctr::kSimKey` to the PRICED meter
  the armed decision ceiling reads (`MTG_DECISION_PRICED_X`, default 100) and bumps `combatpin::t_reads` (the put-bounce
  fold's clean witness). The fold's extra key build added both per armed candidate, and a serve skipped the hit's key
  build. Play/units were identical on every game measured, but only because no ceiling or witness happened to bind.
* **Fix (WIP commit on top, built, NOT yet measured):** (1) the fold reuses the dedup key (built once; muted with the
  combat-pin witness restored where the dedup is off); (2) a serve replays the hit's trace: `workctr::Inc(kSimKey)`,
  `++combatpin::t_reads`, the TT lookup/hit telemetry; (3) only CLEAN records are served -- no truncation, bind,
  condemnation drop, cut-win read, exceeded ceiling, or refused leaf-table store
  (`TranspositionTable::t_store_refusals`, new observational counter) under the original rollout, and for a no-win the
  no-win table armed + ungraded stores on -- i.e. exactly when the table holds the entry; `tt != nullptr` required.
  Expected net: saves ~270K x ~5.4K = ~1.5G Ir on g12 minus ~2.3M map find/insert -- roughly -1%, to be measured.
* **Task 4 (second identity: the main-1 candidate re-rolls the post-(X, pick) state its main-2 list just scored):** same
  structure -- at matching sub_depth it is the same leaf-table key, so the re-roll is already a hit; it could save one
  key build per main-1 candidate at most. Judged NOT worthwhile until the fixed fold's callgrind shows what one served
  key build is worth in practice.
* **Donate/Hinata ratio: not measured this session** (the pooled x2 batch was stopped by me after 48 min to rebuild
  with the fix; its manifest is ready). Last same-run numbers remain parts 2-3 (wall, contended).

## Codex continuation (2026-12-10)

- `MTG_DONATE_M2_ONLY` and `MTG_DONATE_CAST_ORDER` are isolated DEFAULT OFF arms under paired measurement. The first
  offers only the idle pass in main 1 and leaves the full searched main 2 open every turn. The second applies the full
  14-card order in `donate-cast-ability-order-2026-12-10.md`, including Blood/Deluge before delve. `--cast-order-report`
  confirms all ranks. A targeted T5 fixture with Illusions, our Persecutor, Donate and Innocent Blood passes with
  both arms on: main 1 idle, Persecutor attacks, then Blood and Donate in main 2; win credited on opponent upkeep.
- The USER's latest “dropping Persecutor when donating Illusions” refers to the discard/bottom policy: with an
  Illusions win line, Persecutor is expendable even though Illusions kills on the opponent's turn. The buckets branch
  already classifies Persecutor as piece fodder when Illusions is in the pool or ours (`DonateBucketRank`, bucket 1).
  Verify this behavior before adopting that branch. Casting Persecutor and retaining control would keep its opponent-
  cannot-lose lock active on the opponent's upkeep.
- Stage 1 re-coverage: no missing or partial cards; no reachable sideboard; fetch hold modelled for Polluted Delta,
  Flooded Strand and Bloodstained Mire. Fetch timing remains a provider audit item.
- Paired batch in progress at `build/scratch/codex-donate/ab.json` (8 jobs, 20 games each, d3 b10 and d5 b20, seed
  81010, 4 threads; fold OFF in every arm). Compare win turn, units and wall for baseline, each arm, and both; classify
  every slower game with larger budget and the known-top blind. No conclusion until the batch finishes.

### Main-2-only land reachability correction

The first run of that batch was **stopped as invalid**: `m2_d5` produced many no-wins at ~700 units because the
post-combat enumerator historically offers casts only, so passing the main-1 land drop left the deck without mana.
The targeted Persecutor scenario had lands already on the battlefield and missed this. The correction uses the
existing provider `Main1LandDropFolded` hook to open the still-unused land drop in `M2DropLive` and follow its searched
plan in the executor. It also suppresses the depth-zero greedy main-1 drop in both the executor and rollout. Rebuild
and rerun the targeted scenario plus an opening game, then restart the paired batch. The incomplete first batch's
figures are not evidence for the lever's quality.

The corrected binary passes `donate_main2_only_deferred_land_combo.json` and the Persecutor/Blood scenario with both
new arms on. In the first two opening games (seed 81010, d3 b10, fold OFF), base won turns 6/5 at 903,117 pooled units;
main-2-only won 8/5 at 1,160,576 units. Seed 81010's first divergent decision is T2: base casts Ponder before the
land drop, draws Brainstorm, then plays a fetch and casts Brainstorm; main-2-only plays the fetch first, Ponder draws
Treasure Cruise, and casts Innocent Blood. This is a quality regression to classify, not an adoption result. A d3
b100 recovery run is in progress at `build/scratch/codex-donate/recover_g0.*`. The per-turn traces are under
`build/scratch/codex-donate/trace_{base,m2}/`.

Recovery result: main-2-only g0 is T7 at d3 b100 (1,075,164 units) and remains T7 at b200 (1,395,268 units);
base is T6 at b100 (518,910 units). It is not a simple b10 budget cliff. A corrected 8-job, 20-game-per-job paired
batch is running at `build/scratch/codex-donate/ab2.{out,err}`; the first aborted batch's file names are `ab.{out,err}`.

### Paired held-out phase/order A/B, corrected binary

`build/scratch/codex-donate/ab2.{out,err}`: seed 81010, 20 paired games per arm and depth, d3 b10 and d5 b20,
fold OFF in all arms. Each cell finished 20/20. The per-game stdout values below are wall under shared load, so units
and paired win-turn moves carry the conclusion.

| depth | arm | avg win turn | units/game (vs base) | ms/game (vs base) | slower / faster |
|---|---|---:|---:|---:|---:|
| d3 | base | 5.25 | 662,216 (1.00x) | 56,987 (1.00x) | -- |
| d3 | main-2-only | 5.65 | 470,929 (0.71x) | 30,387 (0.53x) | 7 / 0 |
| d3 | cast order | 5.35 | 675,148 (1.02x) | 56,678 (1.00x) | 2 / 0 |
| d3 | both | 5.50 | 446,791 (0.67x) | 38,739 (0.68x) | 5 / 0 |
| d5 | base | 5.25 | 995,391 (1.00x) | 75,893 (1.00x) | -- |
| d5 | main-2-only | 5.60 | 607,780 (0.61x) | 51,084 (0.67x) | 6 / 0 |
| d5 | cast order | 5.30 | 1,066,231 (1.07x) | 97,956 (1.29x) | 1 / 0 |
| d5 | both | 5.50 | 570,946 (0.57x) | 41,294 (0.54x) | 5 / 0 |

Main-2-only slower indices: d3 `0,2,7,10,13,14,18`; d5 `0,7,10,13,14,18`. Cast-order-only: d3 `5,7`;
d5 `5`. Both: d3/d5 `0,10,13,14,18`. None of the arms has a faster game than base. The combined arm repairs
some individual losses (main-2-only gi2, gi7; cast-order gi5, gi7) but remains worse overall. Keep both defaults OFF
pending root cause and a revised A/B. The order's gi5/gi7 per-turn traces are being generated. This is a measured
USER-owned placement/order verdict, not a silent generic-order fallback.

### Cast-order amendment to measure

`trace_{base5,order5}`: on gi5 T1 both start with fetch, Probe, Brainstorm. The original order's Brainstorm puts back a
second Probe and Dig; base puts back Deluge and Dig, then casts the kept Probe on T1 and finds Illusions for a T5 win.
`trace_{base7,order7}`: on gi7 the original order casts Probe before Brainstorm on T1, changing the drawn card and
fetch path; base saves Probe until T2 and wins T5 instead of T6. The draft was amended by swapping only Brainstorm and
Probe (Brainstorm rank 1, Probe rank 2) for a new A/B.

The revised 20-game paired run (`build/scratch/codex-donate/revised_order.{out,err}`) finished at d3 b10 and d5 b20,
seed 81010, fold OFF. At d3, average win turn was 5.40 versus base 5.25, with 711,640 versus 662,216 units/game
(1.075x); gi7 recovered to T5, but gi0 was T8 versus T6 and gi5 T6 versus T5. At d5, average was 5.30 versus base
5.25, with 1,028,500 versus 995,391 units/game (1.033x); gi5 alone was slower. No game was faster. The rank swap
corrected one decision but did not justify adopting the entire strict cast order. Keep DEFAULT OFF. Trace gi0/gi5
and consider whether these preferences should be narrower, or whether the full order should remain documentation of
the intended prioritisation while search retains flexible timing.

The revised gi0 trace first diverges at T2 Ponder, *before* any different cast sequence: both see Donate, Probe and
Brainstorm. Baseline draws Brainstorm, then plays Flooded Strand and casts Brainstorm that turn; the ranked arm draws
Probe, delays Brainstorm to T3, and wins T8 instead of T6. A fixed cast rank therefore changes look-card selection
through the searched plan/tie order even when the visible cast prefix is identical. The bucket stream's Ponder
ranking is a plausible place to test this particular preference; keep the cast rank isolated until joint measurement.
The revised gi5 d5 trace first diverges on T1: baseline casts Probe, draws a
second Probe, casts Brainstorm and then the second Probe in main 1. The ranked
arm casts Brainstorm first and the Probe in main 2. By T3 it also casts
Brainstorm ahead of Preordain, unlike baseline. Both paths see Illusions and
Donate, but the ranked arm sheds an Illusions at cleanup and wins T6 versus
baseline T5. A fixed Brainstorm-first rule is therefore too broad for this
hand; the order needs a conditional cantrip preference or a flexible tier.

### Cross-list fold continuation

The fixed `MTG_XTURN_M2_FOLD` build passed its six-game verify run
(`build/scratch/codex-donate/fold_verify.*`) and the normal serving run
(`fold_serve.*`). Every paired digest, win turn and unit count agrees. Verify
compared 323,562 duplicate results with **zero mismatches**; 269,786 were
servable, and re-rolling those with the fold off cost zero search units and
moved no watermark. Normal serving served exactly 269,786 duplicates. This
establishes the intended identity on the measured games; instruction cost is
the adoption decision. Callgrind on gi33 d3 and g12 is in progress under
`build/scratch/codex-donate/cg/`.

The first paired callgrind case, seed 5038 gi33 d3 b10, is negative:
fold OFF 16,251,173,075 instructions; fold ON 16,429,982,728
(**+1.10%**), with the same T6 digest and 94,403 units. The fixed serving
form still adds CPU on this case. The larger g12 pair tests whether high
duplicate density changes that verdict.

The larger paired case, seed 2014 gi12 d3 b10, also rejects the fold:
fold OFF 100,552,777,899 instructions; fold ON 102,654,243,253
(**+2.09%**), with the same T6 digest and 344,162 search units. Both measured
cases spend more CPU to serve the duplicates than to let the leaf table answer
them. The source fold, its verification counters, and its heuristic-arm slot
were removed by reversing the three source patches (3f381cb9b, 733ed98b6,
270a0344b). The older `MTG_XTURN_DUP_CENSUS` diagnostic remains print-only by
default. The optimized no-fold binary built and reproduced g12 exactly:
T6, digest `7890b440c5ba02ac`, 344,162 units. Its full scenario suite passed
724/724. The integrated branch still needs its own checks after rebase.

### Coverage continuation

The Stage 3 coverage rerun on `decks/Donate/Donate.cod` (2026-12-10) exited 0:
22 cards, no missing entries, and every card reports full coverage. The three
fetch lands all report their hold modelled. This is a coverage check only; the
remaining cost, play, and viewer gates still need their own results.

The Stage 5h static viewer precheck (`audit_viewer_decisions.py --no-sweep`)
also exited 0 for 22 definitions. It expects ten interactive decision types.
Its two advisory target-text notes are Donate and Puca's Mischief; both have
modelled target choices in the engine and need confirmation in the live viewer
sweep. The dynamic viewer audit has not run yet.

### Integrated result and cost gate (2026-12-10)

`donate-buckets` was rebased onto the no-fold analysis branch and the
`+`/`-` patch lines were identical before and after the rebase (1,729 lines).
The analysis branch was fast-forwarded to the rebased tip. The integrated
optimized `mtg` built and its scenario suite passed **724/724**.

The same-run direct cost probe (`build/scratch/codex-donate/cost-gate-direct.*`)
pooled Donate and the pinned Hinata yardstick in one 200-game batch on the
same binary and machine load. It used seed 86008, 25 Donate games per depth
and 75 Hinata games per depth. The searched tier shapes were Donate d3 b10 /
d5 b20 and Hinata d3 b10 / profiled d5 b30; the metric is each job's reported
CPU milliseconds divided by games:

| Deck | d3 CPU ms/game | d5 CPU ms/game | Worst searched shape |
|---|---:|---:|---:|
| Donate | 24,063 | 33,783 | 33,783 |
| Hinata | 3,543 | 7,695 | 7,695 |

**Donate / Hinata = 4.39x**, over the repository's **3x** rule (limit 23,086
CPU ms/game). The available default-on control prune, fetch preference and
Illusions upkeep rule are included. Main-2-only and the strict cast order were
measured worse and remain OFF; keep buckets and bucket put-backs remain OFF
pending the slower-game and blind-cost work in `logs/donate/buckets-status.md`.
The full integrated unit target was started but stopped when this gate failed;
the prior bucket binary passed 4,778/4,778 unit cases before its two simple
default changes, and the integrated scenario run is green. No provisional
suite rows, ground truth, value leaf, mulligan profile, dynamic viewer sweep,
or push-queue landing were made: `CLAUDE.md` says to report and stop when the
deck exceeds 3x rather than admit it or bypass the suite.

### Ponder nested-axis continuation (2026-12-10)

The existing `MTG_NESTED_EXH_AXIS` lever was retested on the integrated binary
with seed 87008, 25 paired Donate hands at each searched shape, plus the pinned
Hinata in the same six-worker, 250-game batch. Manifest and output:
`build/scratch/codex-donate/axis-gate.{json,out,err}`. `A` is the current
default; `N` enables the axis lever. Per-game slow logs include all 50 Donate
pairs: **zero win-turn changes** at either depth, though the play digests move.

| Arm | d3 CPU ms/game | d5 CPU ms/game | d3/d5 units per game |
|---|---:|---:|---:|
| Donate A | 23,763 | 31,816 | 367,643 / 548,004 |
| Donate N | 21,463 | 30,057 | 329,943 / 486,359 |
| Hinata | 3,678 | 6,696 | 37,394 / 63,251 |

The axis saves Donate 10.3%/11.2% units and 9.7%/5.5% CPU at d3/d5, but its
worst searched shape is still **4.49x** Hinata's (the default is 4.75x on this
seed). The minimum further reduction required at the d5 shape is about 33%.
Keep `MTG_NESTED_EXH_AXIS` DEFAULT OFF: this batch is evidence for Donate only,
and even its ON arm cannot pass the cost gate. The main-2 nested candidate
lists remain the largest measured cost source (PERF part 4); work there must
preserve or improve the slower-game quality seen in the main-2-only trial.

### Main-2 placement x keep-bucket ordering continuation (2026-12-10)

`A` is the current default, `M` sets `MTG_DONATE_M2_ONLY=1`, `B` sets
`MTG_DONATE_KEEP_BUCKETS=1` with `MTG_DONATE_BUCKET_RESTRICT=0` (ordering only),
and `MB` combines them. Fetch-first and the control prune retain their adopted
defaults. An unwon blind game counts as turn 9. All runs used the integrated
optimized binary and at most six workers.

First, the seven hands that M had slowed in the seed-81010 phase A/B were
replayed with three known-top blind salts, both depths, all A/M pairs
(`main2-blind.*`, 84/84 jobs). M remained worse on average: d3 A 8.190 vs M
8.619 (4 faster, 6 slower); d5 A 8.286 vs M 8.381 (5 faster, 5 slower).
M used 0.577x/0.481x A's units at d3/d5. Thus the main-2-only losses are not
all explained by the search knowing the hidden library. The seed-81010,
game-index-14, salt-0 trace is a real d5 example: A wins T6, M has no win by
T8; at T2 Ponder, A orders Bloodstained Mire ahead of Dimir Aqueduct, while M
reverses them, loses the T3 land-development turn, and delays Illusions.

On those *selected* blind hands MB repaired many losses (`main2-bucket-blind.*`,
42/42): d3 A 8.190 vs MB 6.857, 14 faster and zero slower; d5 A 8.286 vs MB
6.429, 17 faster and zero slower. That sample was selected on M's failures.
The independent seed-89008 x10 hands x3 salts (`main2-bucket-fresh-blind.*`,
120/120) gives a less one-sided answer:

| Depth | A average / wins | MB average / wins | MB faster / slower | MB units / CPU versus A |
|---|---:|---:|---:|---:|
| d3 b10 | 7.000 / 18 | 6.400 / 24 | 11 / 12 | 1.134x / 0.988x |
| d5 b20 | 7.133 / 16 | 5.767 / 29 | 16 / 10 | 1.003x / 1.030x |

The bucket order improves blind mean and wins, but the combined arm still has
real slower salts and does not reduce blind CPU on the fresh sample. It is an
ordering-only bucket trial; the stricter Ponder/Preordain/cleanup restriction
remains OFF. The normal-play pooled cost probes included Hinata in each run:

| Seed | Depth | A avg / CPU ms per game | M avg / CPU ms per game | B avg / CPU ms per game | MB avg / CPU ms per game | Hinata CPU ms per game |
|---|---|---:|---:|---:|---:|---:|
| 90008 | d3 | 5.60 / 24,135 | — | — | 5.60 / 15,789 | 5,640 |
| 90008 | d5 | 5.56 / 33,960 | — | — | 5.60 / 22,889 | 9,849 |
| 91008 | d3 | 5.36 / 35,025 | 5.68 / 16,047 | 5.28 / 34,593 | 5.56 / 15,928 | 3,151 |
| 91008 | d5 | 5.36 / 46,541 | 5.72 / 22,867 | 5.20 / 45,521 | 5.56 / 23,629 | 5,377 |

Manifests/results: `main2-bucket-cost.*` (250 games) and
`main2-bucket-factorial.*` (350 games) under `build/scratch/codex-donate/`.
MB is 2.32x Hinata on seed 90008 but **4.39x on seed 91008** at the worst
searched shape; each ratio uses the same-run d5 Hinata. The latter fails the
3x gate. On seed 91008, B alone improves average turn at both depths but
saves only about 2% CPU; M supplies the cost cut and the quality loss. MB is
still 0.20 turns slower than A at both depths (two faster and five slower
individual games at each depth). Seed 90008 is also not a quality win: MB is
0.04 turns slower at d5 and tied at d3.

The exact seed-91029/game-index-21 normal trace reproduces A T5 vs MB T7.
A plays fetches on T1/T2, finds Illusions T4 and Donates T5; MB leads with
Watery Grave plus Preordain on T1, delays Illusions to T6, and Donates T7.
Under a three-salt blind check of that hand (`main2-bucket-g21-blind.*`), d5
A is 8/5/5 and MB is 5/6/6: the normal edge partly depends on hidden draws,
but MB still loses a salt. A prior standalone trace made with seed 91008
instead of the batch's per-game seed 91029 is not a replay of this game and
was discarded. The one-game blind manifest uses its listed seed unchanged;
its seed-81010 hand-14 trace above is the correct replay.

Keep M and B DEFAULT OFF. Neither their combination's cost gate nor its
normal-play quality is stable enough for adoption. The outstanding cost task
is to remove work from the nested main-2 candidate lists while preserving
the fetch/selection lines that M loses; bucket ordering can be revisited as
a separate quality heuristic after its slower blind cases are understood.

### Bucket-only and restricted-bucket isolation (2026-12-10)

The seed-89008 known-top blind sample above was extended with `B` alone
(`bucket-only-fresh-blind.*`, 60/60 jobs). The A and MB cells are the same
previously completed hands, depths, and salts. B is not a standalone quality
win under the blind, despite the seed-91008 normal A/B improvement:

| Depth | A average / wins | B average / wins | B faster / slower | B units versus A |
|---|---:|---:|---:|---:|
| d3 b10 | 7.000 / 18 | 7.367 / 19 | 9 / 12 | 1.671x |
| d5 b20 | 7.133 / 16 | 7.567 / 16 | 9 / 12 | 1.252x |

`MR` combines main-2-only, keep buckets, and the existing bucket restriction
(`MTG_DONATE_BUCKET_RESTRICT=1`); `MB` has the same settings except restriction
OFF. On the same 60 blind states (`main2-bucket-restrict-blind.*`, 60/60), MR
beats A's mean but has a new d5 loss versus MB:

| Depth | MB average / wins | MR average / wins | MR faster / slower than MB | MR units versus MB |
|---|---:|---:|---:|---:|
| d3 b10 | 6.400 / 24 | 5.800 / 28 | 6 / 0 | 0.776x |
| d5 b20 | 5.767 / 29 | 5.800 / 28 | 2 / 1 | 0.805x |

The new loss is seed 89008, game index 2, salt 1 at d5: MB wins T6,
MR does not win by T8. These blind arms ran in separate batches, so the unit
ratios are the stable cost comparison; CPU ratios across their runs are only
diagnostic (0.915x d3, 0.994x d5).

The normal same-run cost probe `main2-bucket-restrict-cost.*` (seed 91008,
25 Donate games per depth and 75 Hinata games per depth, 200/200) yields MR
5.60 average turn at d3/d5, versus A's 5.36 in the preceding factorial on
the same hands. At each depth MR is faster in two games and slower in seven.
MR's CPU cost is 13,409 ms/game at d3 and **20,252 ms/game at d5**. Hinata's
worst searched shape in this run is d5 at **5,871 ms/game**, so MR is
**3.45x** Hinata and fails the 3x rule. Keep B and M DEFAULT OFF. The bucket
restriction remains conditional on B and is therefore inactive by default;
no suite rows or artifact generation follows this failed gate.

### Breakpoint continuation cache cap probe (2026-12-10)

The current normal search spends much of its work building nested main-2
continuation lists. On a costly seed-91011/game-index-3 d3 hand, the main-1
enumeration memo had only 4 hits, 4,475 misses, and no clears; the separate
main-2 enumeration memo was unused. The breakpoint continuation cache had
28,152 computations and 68,391 hits at its default 8,192-entry cap. Raising
`MTG_BP_ENUM_CACHE_CAP` to 32,768 reduced computations to 17,830 and raised
hits to 78,713. The hand's digest and 1,085,429 search units were identical;
CPU fell from 59,356 to 54,699 ms, while peak plan-cache occupancy grew
from 35,523 to 61,637 KB. A 128-entry cap ran in 57,124 ms and made 37,627
continuation computations, so it was weaker on this hand.

A fresh seed-92008 normal paired sample (`bpcap-{base,32}-sample.out`, 10
Donate games per depth, 20 Hinata games per depth, 120 games total) compared
the default cap with 32,768. All four job digests and Donate search units
matched. CPU ms/game and the Donate/Hinata same-depth ratio were:

| Depth | Donate default / 32,768 | Hinata default / 32,768 | Ratio default / 32,768 |
|---|---:|---:|---:|
| d3 | 23,997 / 20,497 | 5,250 / 5,647 | 4.57x / **3.63x** |
| d5 | 29,908 / 25,884 | 10,405 / 8,534 | 2.87x / **3.03x** |

This is a useful absolute-speed lead, but it also helps Hinata, requires
more cache memory, and fails the 3x relative-cost gate at both sampled depths.
The two three-thread batches shared a six-thread host, so the small CPU
differences should not be used as a precise speed claim. Keep the default
cap at 8,192. No suite entry or artifact generation follows this probe.

A follow-up 20-hand seed-81010 paired run (2026-12-11) tested 65,536 against
the 8,192 default at d3 b10 and d5 b20, three threads per arm. Digests,
5.30-turn averages, and search units matched exactly at both depths. CPU
rose from 693,435 to 739,677 ms at d3 (+6.7%) and from 787,232 to
978,839 ms at d5 (+24.3%). The 65,536-entry cap is rejected; a matched
32,768-entry repeat on the same hands finished with the same exact digests,
turn averages, and units. At d3 it used 655,362 versus 664,452 CPU ms
(-1.4%); at d5 it used 759,186 versus 897,684 CPU ms (-15.4%). The depth-3
gain is small, but the standard PGO 3.62x Donate/Hinata ratio came from the
depth-5 Donate cell. A 15.4% saving there would approach the 3x threshold,
although the two Release samples disagree on its magnitude. Keep the default
at 8,192 pending a same-run PGO gate check of the 32,768 cap, potentially
combined with the existing Donate-only solve-memo arm. Files:
`build/scratch/codex-donate/bpcap-a{0,1}-{32,64}.{out,err}`.

### Combined speed levers and one-ply main-2 probe (2026-12-10)

The seed-92008 sample above was repeated with both
`MTG_NESTED_EXH_AXIS=1` and `MTG_BP_ENUM_CACHE_CAP=32768`
(`axis-bpcap32-sample.*`, 60 games, six threads). This combination did not
compound the earlier Donate savings. Versus the default-cap/default-axis arm
on the same hands, Donate d3 changed from 5.90 to 5.70 average win turn but
units rose from 3,530,950 to 3,857,874 per 10 games; d5 changed from 5.60
to 5.70 and units rose from 4,565,930 to 5,651,833. Hinata d5 fell from
1,867,648 to 1,199,842 units per 20 games. The largest cost averages were
32,098 ms/game for Donate and 6,051 for Hinata, a 5.30x same-run ratio.
Keep both experimental levers OFF.

An independent sample (`m2cap1-sample.*`, same seed and shape, 60 games)
enabled the existing `MTG_M2_CAP1` only on Donate jobs and left Hinata pinned.
Donate d5 retained the exact default digest and 4,565,930 units across 10
games; d3 retained the digest and used 3,525,781 instead of 3,530,950 units,
only 0.15% less. The apparent d5 CPU ratio was 23,004 / 7,705 = 2.99x,
but search work was identical and the two batches ran under different host
loads. This small timing difference is not evidence that the deck meets the
3x rule. The cap does not address the dominant pass-0 nested main-2 lists;
keep it OFF and require a full pooled tier measurement before any admission.

### Solve-memo capacity and deck-specific probe (2026-12-10)

The searched-main-2 solve memo clears under Donate's large decisions. On
seed-91011/game-index-3 d3, the 16,384-entry default had 8 main-2 memo clears,
35,167 hits and 138,662 misses. `MTG_SOLVE_MEMO_CAP=65536` reduced clears to
2 and increased hits to 38,570, with the same win turn and digest; search
units moved 1,085,429 -> 1,079,057. The original separate-run CPU times
(59,356 -> 24,136 ms) were confounded by host conditions: an immediate
16k/64k/16k alternating check on the same hand ran in 22,971 / 23,294 /
23,533 ms. A 262,144-entry cap removed the last clears but gave no
convincing single-hand speed gain over 65,536.

The fresh seed-92008 60-game Donate/Hinata sample at a GLOBAL 65,536 cap
preserved all four digests. Donate d5 CPU fell to 13,408 ms/game, but Hinata
also fell to 4,443; the largest-cost ratio was 3.02x. Combining this with a
32,768-entry breakpoint continuation cache gave negligible extra Donate
savings and a 3.14x ratio. A full 200-game seed-86008 global-cap probe gave
Donate d5 12,686 versus Hinata d5 3,480 CPU ms/game: **3.65x**.

The branch has a WIP `DecisionProvider::SolveMemoEntryCapOptIn()` and
`MTG_DONATE_SOLVE_MEMO_64K` arm, now DEFAULT OFF. The direct provider-cap
200-game seed-86008 probe (`donate-memcap-gate.*`) was 3.76x Hinata. More
decisively, the six-thread SAME-RUN paired test (`donate-memcap-ab.*`, 25
Donate hands per depth and arm plus 75 Hinata per depth, 250/250 games) found:

| Shape | 16k CPU ms/game | 64k CPU ms/game | 16k / 64k units (25 games) | Avg win turn 16k / 64k |
|---|---:|---:|---:|---:|
| d3 b10 | 9,105 | 8,994 | 9,272,754 / 9,244,769 | 5.40 / 5.40 |
| d5 b20 | 11,882 | 11,669 | 12,982,331 / 12,609,808 | 5.36 / 5.32 |

Hinata d5 used 3,228 CPU ms/game in that run, so the 64k arm was **3.61x**
the pinned yardstick (16k: 3.68x). All d3 game digests matched; the d5
digest changed, so this is a budgeted play change, not a pure runtime
identity. A 4x entry cap for roughly 1-2% CPU gain does not solve the gate.
Keep the Donate arm OFF. The rebuilt default-OFF binary reproduces the
16k hand's digest, 1,085,429 units, and memo counts (8 main-2 clears);
its scenarios pass 724/724.

### Strict keep buckets without main-2-only (2026-12-10)

The remaining bucket factor was isolated with `MTG_DONATE_KEEP_BUCKETS=1`,
`MTG_DONATE_BUCKET_RESTRICT=1`, and `MTG_DONATE_M2_ONLY=0`. `BR` is this
arm; `A` is the current default. The same-run seed-91008 normal probe
(`bucket-restrict-only-cost.*`, 25 Donate hands per arm and depth, 75 Hinata
hands per depth, 250/250 games) gave:

| Depth | A / BR average win turn | A / BR search units (25 games) | A / BR CPU ms/game |
|---|---:|---:|---:|
| d3 b10 | 5.36 / 5.24 | 14,674,681 / 9,547,686 | 32,554 / 30,608 |
| d5 b20 | 5.36 / 5.28 | 20,324,116 / 13,774,677 | 18,172 / 14,964 |

The normal result is faster on average and uses 0.65x/0.68x units, but the
largest Donate cost is the d3 cell at 30,608 CPU ms/game. Hinata's largest
searched cell is d5 at 6,311 CPU ms/game in the same batch: **4.85x**,
failing the 3x gate.

The independent seed-89008, ten hands x three known-top-blind salts at each
depth (`bucket-restrict-only-blind.*`, 60/60) compares directly with the A
and ordering-only B cells already measured on the same hidden-library
states. An unwon game counts as turn 9:

| Depth | A avg / wins | B avg / wins | BR avg / wins | BR faster / slower than A | BR units / A units |
|---|---:|---:|---:|---:|---:|
| d3 b10 | 7.000 / 18 | 7.367 / 19 | 6.400 / 22 | 11 / 7 | 1.459x |
| d5 b20 | 7.133 / 16 | 7.567 / 16 | 6.400 / 22 | 11 / 7 | 1.224x |

BR beats B on ten blind states per depth and is never slower than B, but
seven states per depth are slower than the baseline. One repeated loss is
game 3, salt 1: A wins T5 at both depths, BR has no win by T8. The d5
trace (`bucket-restrict-g3-trace/`) has A cast Illusions T4 and Donate T5;
BR draws Illusions on T1 and holds Donate, yet casts Dig Through Time T4
instead and never deploys Illusions. The same BR line persists at b200
(`bucket-restrict-g3-recovery.*`), so a 10x budget did not rescue it. B also
fails this state, making it a keep-bucket interaction rather than a loss
introduced by the stricter Ponder/Preordain restriction. Turning
`MTG_DONATE_FETCH_FIRST` OFF in a targeted BR replay did not change the
opening, digest, or outcome, so that flag alone does not explain it.
The trace also shows why holding Illusions can be rational on that line:
BR has four one-mana lands on T4 and draws no fifth mana source on T5.
Casting Illusions on T4 would require two mana for its T5 upkeep and three
to Donate it, while only four are available. A's different T1 land/Ponder
line plays Dimir Aqueduct, whose two-mana tap ability supplies five mana
from four lands on T5, and executes that sequence. The opening-line
divergence, not the cast order between Illusions and Dig alone, needs repair.

The blind mean and win count improve, but real slower states remain and
blind search units rise 46%/22%. Keep the strict buckets DEFAULT OFF. Their
normal cost gate also fails; no suite entry or artifact generation follows.

### PGO cost gate and greedy-walk charge (2026-12-10)

The integrated tree was built with PGO+LTO (`PGO_FRACTION=0.01`, six training
threads, 360 suite jobs / 1,756 games, then profile-use build). This is a
smaller training sample than the standard PGO fraction, so this probe is
exploratory. The optimized binary's same-run direct seed-86008 cost probe
(`pgo-cost-gate-direct.*`, 25 Donate games per depth and 75 Hinata games per
depth, six threads) gave:

| Shape | Avg win turn | Search units | CPU ms/game |
|---|---:|---:|---:|
| Donate d3 b10 | 5.40 | 9,272,754 | 13,184 |
| Donate d5 b20 | 5.36 | 12,982,331 | **15,185** |
| Hinata d3 b10 | 5.507 | 2,460,787 | 2,369 |
| Hinata d5 b30 | 5.467 | 4,971,131 | **4,861** |

The largest Donate/Hinata cost ratio is **3.12x** (15,185 / 4,861), still
above the 3x admission rule. The PGO build changed the CPU scale but not the
play digest or search units from the Release probe.

`MTG_SOLVE_CHARGE=1` with `solve_charge_w=16` was then tested against the
uncharged baseline in one PGO batch (`pgo-donate-solve-charge-w16.*`, 25
Donate games per arm/depth plus 75 Hinata games per depth, six threads):

| Shape | Baseline / W16 avg win turn | Baseline / W16 search units | Baseline / W16 CPU ms/game |
|---|---:|---:|---:|
| d3 b10 | 5.40 / 5.40 | 9,272,754 / 10,027,549 | 12,633 / 13,917 |
| d5 b20 | 5.36 / 5.36 | 12,982,331 / 14,137,340 | 17,105 / 19,164 |

Both arms have identical digests at each depth. Charging raises CPU by
10.2%/12.0% and search units by 8.1%/8.9%; its largest same-run ratio is
3.77x Hinata (baseline 3.36x). Keep charge OFF for Donate. The difference
between the direct and paired baseline CPU times illustrates scheduling
noise; the unit and digest comparisons are stable. No suite entry or
artifact generation follows while the cost rule fails.

### Standard PGO training confirms the gate failure (2026-12-10)

The standard PGO+LTO build trained on the full pooled regression manifest:
360 jobs / 9,526 games with six threads. Its optimized binary repeated the
same seed-86008 direct gate manifest (`pgo-standard-cost-gate-direct.*`, 200
games, six threads). All four outcome digests and search-unit totals matched
the exploratory 1% PGO probe. CPU cost changed as follows:

| Shape | CPU ms/game |
|---|---:|
| Donate d3 b10 | 6,517 |
| Donate d5 b20 | **9,036** |
| Hinata d3 b10 | 1,210 |
| Hinata d5 b30 | **2,494** |

The largest Donate/Hinata ratio is **3.62x** (9,036 / 2,494), above the
repository's 3x rule. Full training made both decks faster, but improved the
Hinata yardstick more than Donate. This standard-build result supersedes the
exploratory 3.12x observation; Donate remains out of the suite.

### T1 Island/Ponder diagnostic for the bucket blind loss (2026-12-10)

An isolated default-off lever, `MTG_DONATE_T1_ISLAND_PONDER`, restricts a T1
fetch drop when Island and Ponder are both in hand and keep buckets are on;
the land menu then offers Island. This tests the user's fetch-after-cantrip
preference without changing human or unpruned play. Source and results live
in the `donate-fetch-timing` worktree. On blind seed 89008/game 3/salt 1,
the strict-bucket arm changes from no win by T8 to a T5 win at both d3 and
d5 (`g3-combined.*`, traces): Island and Ponder on T1, Dimir Aqueduct on T2,
Illusions on T4, Donate on T5.

The paired 120-game blind batch (`blind-ab.*`, ten games x three salts x two
depths, strict buckets with/without the T1 lever) gave:

**Superseded for bucket quality:** the blind resolution chooser reopened all
Ponder dispositions even when the Donate provider restricted the search to its
bucket choice. The numbers below describe the old binary, not a valid
strict-bucket blind run. The corrected results follow this section.

| Depth | Strict buckets avg / wins | T1 lever avg / wins | T1 faster / slower | Strict / T1 search units |
|---|---:|---:|---:|---:|
| d3 b10 | 6.400 / 22 | **5.600 / 26** | 7 / 0 | 14,591,493 / 13,301,225 |
| d5 b20 | 6.400 / 22 | **5.633 / 26** | 7 / 0 | 21,350,618 / 22,118,768 |

Against the ordinary default arm on those same hidden states, T1 is faster
on 13 and slower on two per depth; the two losses are games 0 and 1, salt 0,
which share the same opening. A trace of game 0 (`g0-loss.*`) shows the T1
lever plays Island then Ponder and looks at Memory Lapse, Dimir Aqueduct,
Gitaxian Probe. It shuffles those cards, misses the Aqueduct tempo, and has
no win by T8; the default arm wins on T8. The existing `MTG_PONDER_TRACE`
records `keep_decision=-1`, `chose=SHUFFLE`, and a provider forced-keep order
of Probe, Aqueduct, Lapse. Turning off `MTG_PONDER_SEARCH` and separately
`MTG_PONDER_AXIS` did not change the outcome. Pin-path diagnosis found that
`AIEngine::BlindChooseDrawSpell` ignored `ReorderSingleCandidate` at real
resolution. It set a scripted Ponder shuffle pin even though the Donate
provider's default was to keep Probe, Aqueduct, Lapse. A diagnostic fix makes
the blind chooser defer to the provider's single disposition. The targeted
game then keeps those cards and wins on T5 (`g0-chooser.*`), instead of
missing the T8 horizon. The corrected pooled blind batch
(`blind-chooser-ab.*`, 120 jobs/games, six threads) compared strict buckets
with and without the T1 Island/Ponder land restriction on the same ten games,
three blind salts, and two depths:

| Depth | Strict buckets avg / wins | T1 lever avg / wins | T1 faster / slower | Strict / T1 search units |
|---|---:|---:|---:|---:|
| d3 b10 | 6.633 / 20 | **5.400 / 27** | 10 / 0 | 13,001,571 / 11,818,938 |
| d5 b20 | 6.633 / 20 | **5.400 / 27** | 10 / 0 | 19,134,195 / 18,514,813 |

The ordinary default arm's earlier same-state `main2-bucket-fresh-blind.*`
results remain valid: it does not request a single Ponder disposition, so the
chooser fix does not change its resolution. Against that arm, corrected T1
buckets win 27/30 versus 18/30 at d3 and 16/30 at d5, with 15 faster and
zero slower cases at each depth. The earlier two g0/g1 salt-0 losses are gone.

The chooser fix is committed separately as `959fcdc35`; the default-off T1
diagnostic as `414f0de95` on `donate-analysis` (measured in
`donate-fetch-timing`). The old normal-play cost comparison is unaffected
because the chooser only runs in blind mode. The standard PGO same-run cost
gate is still needed before adoption.

The 300-game seed-91008 normal Release batch (`normal-cost-ab.*`, 25 Donate
games per arm/depth and 75 Hinata per depth, six threads) found T1's avg win
turn equal to strict buckets (5.24 d3 / 5.28 d5), search units lower by
3.7%/2.7%, and CPU lower by 6.8%/9.4% in the paired cells. Its largest
cell was d5 at 33,252 CPU ms/game versus Hinata d5 at 6,003: **5.54x**,
still over the 3x rule. Absolute Release CPU varied substantially from
earlier runs; same-run ratios and search units are the meaningful comparison.
The T1 lever remains DEFAULT OFF, strict buckets remain DEFAULT OFF, and no
suite or artifact work follows while quality and cost gates fail.

### Standard PGO cost of the corrected T1 arm (2026-12-11)

The `donate-fetch-timing` worktree built the standard PGO+LTO binary after
the chooser fix and T1 diagnostic (`./build.sh pgo`, 360 pooled training jobs /
9,526 games; six workers). Its six-thread seed-91008 pooled batch
(`pgo-standard-normal-cost-ab.*`, 25 Donate games per arm/depth and 75 Hinata
games per depth) gave byte-identical digests and search-unit totals to the
earlier Release batch:

| Shape | Default Donate CPU ms/game | Strict buckets | T1 Island/Ponder buckets | Hinata CPU ms/game | T1 / Hinata |
|---|---:|---:|---:|---:|---:|
| d3 b10 | 24,820 | 19,883 | **19,550** | 2,587 | **7.56x** |
| d5 b20 / Hinata b30 | 29,868 | 24,213 | **27,214** | 4,465 | **6.10x** |

The T1 arm lowers strict-bucket search units by 3.7% at d3 and 2.7% at d5,
but its d5 PGO CPU time is higher. This seed's same-run ratios are much larger
than the earlier seed-86008 direct baseline (3.62x), so the gate is not robust
to the game sample. The largest observed T1 ratio is **7.56x**, well above the
repository's 3x admission rule. Keep the T1 and bucket restrictions DEFAULT
OFF; do not add Donate to the suite or start its profile and value-leaf
artifacts. Search-cost reduction remains the first integration task.

### Main-2-only with corrected T1 buckets (2026-12-11)

The same standard PGO binary tested the user's main-2-only proposal jointly
with strict buckets and T1 Island/Ponder. One six-thread seed-91008 pooled
batch (`pgo-m2-t1-cost.*`, 25 games per Donate arm/depth plus 75 Hinata games
per depth) compared the T1 arm with and without `MTG_DONATE_M2_ONLY=1`:

| Shape | T1 avg / CPU ms per game | Main-2-only T1 avg / CPU ms per game | T1 / M2-T1 units | Hinata CPU ms per game | M2-T1 / Hinata |
|---|---:|---:|---:|---:|---:|
| d3 b10 | 5.24 / 15,707 | **5.60** / 8,647 | 9,194,635 / 5,929,262 | 2,111 | **4.10x** |
| d5 b20 / Hinata b30 | 5.28 / 22,872 | **5.60** / 13,401 | 13,398,151 / 9,029,635 | 3,598 | **3.72x** |

Main-2-only cuts units by 35.5%/32.6%, but slows average play by
0.36/0.32 turns at d3/d5, and the largest same-run ratio still exceeds 3x.
Keep `MTG_DONATE_M2_ONLY` DEFAULT OFF. The earlier main-2-only losses and
their blind replays are recorded above; the corrected opening policy does not
repair its normal-play regression.

### Persecutor-presence second-main gate rejected (2026-12-11)

A default-off diagnostic kept the normal full main-1 search and opened a
searched second main only while we still controlled Abyssal Persecutor after
combat. It retained the post-combat kill/Donate opportunity even on a turn
when Persecutor dealt no damage. The six-thread Release seed-91008 batch
(`persecutor-m2-cost.*`, 25 games per Donate arm/depth plus 75 Hinata per
depth) compared this gate against corrected T1 buckets:

| Shape | Full second main avg / units | Persecutor gate avg / units | Gate CPU ms/game | Hinata CPU ms/game | Gate / Hinata |
|---|---:|---:|---:|---:|---:|
| d3 b10 | 5.24 / 9,194,635 | **5.64** / 7,604,940 | 11,982 | 2,294 | **5.22x** |
| d5 b20 / Hinata b30 | 5.28 / 13,398,151 | **5.60** / 10,862,748 | 16,417 | 3,963 | **4.14x** |

The control arm's digests and units matched the previous T1 batch. The gate
saves only 17.3%/18.9% units and loses 0.40/0.32 average turns. A second-main
search after a main-1 draw or top-card look can use the new information even
without Persecutor on the board, so mere Persecutor presence does not
identify all valuable post-combat decisions. The experimental source was
removed after this result; the deck's current full-second-main behavior is
unchanged.

### Brainstorm single put-back screen (2026-12-11)

The blind resolution chooser now honors a provider's single Brainstorm
put-back candidate, as the searched solver already did (`6051e3995`). The
fix was committed separately from the experimental Donate prune. A default-off
`MTG_DONATE_PUTBACK_SINGLE` diagnostic tests searching only the first pair in
the active ranking; human and unpruned play retain the full menu.

With T1 Island/Ponder and strict keep buckets on, the ten-hand seed-91008
Release screen (`putback-single-screen.*`) compared the current generic
put-back ranking (A), bucket ranking with the full pair fan (B), and bucket
ranking with one pair (S). At d3 b10, A/B/S average win turns were
5.40/5.50/5.50 and search units were 3,131,006/3,025,427/1,005,912.
At d5 b20, the averages were 5.40/5.50/5.50 and units were
4,180,440/4,298,849/1,685,053. The one-pair cut saves substantial work,
but the bucket ranking already loses quality against A in this sample.

The paired known-top-blind run (`putback-single-blind.*`, seed 89008, three
salts per hand) was stopped after 78 of 180 jobs when the d5 evidence was
decisive against the *bucket-ranked package*. The 24 completed d5 triples
average A 5.167, B 5.750, S 5.708 turns, with an unwon game scored as turn
9. B is slower than A on five salts and faster on one; S is slower on the
same five and faster on one. Four of the slower salts are A turn 5 against
an S no-win by turn 8. S uses 12.7% of A's search units on these triples.
S itself is one salt faster than B and none slower, so these results do not
isolate the single-candidate cut as the cause of the loss. The bucket-ranked
single candidate is left OFF. The next screen isolates the cut under the
existing generic ranking before any cost-gate claim.

### Generic single put-back: fast but loses a held-out line (2026-12-11)

The isolated generic-ranking single-choice arm (G) used only 837,529 and
1,168,726 units on ten seed-91008 games at d3/d5, versus A's 3,131,006 and
4,180,440, but averaged 5.60 rather than A's 5.40 turns at both depths.
Its 120-game seed-89008 known-top-blind replay (`putback-generic-blind-full.*`)
was better: 29/30 wins and 5.133 mean turns at each depth, versus A's 27/30
and 5.400; two faster salts, zero slower, and 8.8%/7.4% of A's units.

The full seed-91008 Release cost comparison (`putback-generic-cost.*`, six
threads, 25 Donate games per arm/depth and 75 Hinata per depth) remained
under the pinned same-run 3x gate: G averaged 5.32 at both depths versus A
5.24/5.28, with 2,624,554/4,290,231 units versus A's
9,194,635/13,398,151. G cost 256,282/427,075 CPU ms in 25 games; Hinata
cost 303,248/557,448 CPU ms in 75 games, so G/H was **2.54x/2.30x**.
Ordinary-play games 1 and 4 were each one turn slower at both depths; game
11 was one turn faster at d5.

The targeted known-top-blind replay of ordinary slower games 1 and 4
(`putback-generic-slower-blind.*`, three salts, d3/d5) found six slower and
one faster G salt across 12 pairs. In game 4/salt 2 at d5, A wins T5 and G
does not win by T8. Their T1 Brainstorms return the same two cards in
opposite orders: A puts Treasure Cruise on top and draws it T2, G puts a
surplus Donate on top. A's T3 Brainstorm draws Illusions of Grandeur and
the T4/T5 Illusions/Donate line wins; G does not find Illusions until T8.
In game 1/salt 2, both return Donate then Treasure Cruise on T1, but G
spends Gitaxian Probe T1 while A saves it; A wins T5, G T6. Thus the
generic single pick can change both the put-back itself and the earlier
search plan. Keep this arm DEFAULT OFF; the Release cost pass is insufficient
without resolving these quality losses. A turn-1 full-fan exception is the
next diagnostic, and no standard PGO gate or suite admission starts yet.

The turn-1 exception (`putback-except-t1-screen.*` and
`putback-except-t1-slower-blind.*`) left the ten-hand ordinary-play average
at 5.60 at both depths while using 1,130,945/1,416,503 units. On the
targeted blind salts it still missed the game-4/salt-2 T5 win at both depths
and was slower on game 1/salt 2 too. The full turn-1 fan changes nothing
about the later narrowed lookahead that guides the opening plan. This
variant is rejected. The experimental single-choice source was removed;
the required search-cost reduction remains open.

### Provider plan grouping for Brainstorm rejected (2026-12-11)

The existing `CantripPlanOf` hook was tested as a Donate-only, default-off
alternative to a single put-back pair. It groups ordered Brainstorm returns
by the card placed on top and keeps the first candidate per group. A first
two-group implementation was invalid: it supplied the plan and fan-cap hooks
but omitted `CantripReadinessOf` and `ScoreTopDisposition`. Those callbacks
are required before `PutBackPickAt` filters the resolution list, so that
initial run capped the search width while resolution still saw the full fan.
Its results are excluded from the quality comparison.

With neutral readiness and score callbacks, the resolution and solver used
the same restricted list. The corrected two-group policy kept the best
combo-piece-top and other-top candidates. On the held-out seed-91008 blind
slower games at d5/salt 2 (`pb-two-plan-slower-blind-v2.*`), game 1 still
won T6 instead of the full-fan T5, and game 4 won T8 instead of T5. Units
fell to 177,210/305,224 from the controls' 1,804,414/1,816,139.
`MTG_PB_EXACT_WIDTH_VERIFY=1` checked 26,999 resolutions with zero
mismatches. The game-4 trace still put a surplus Donate above Treasure
Cruise on T1; the broad other-top group had selected a different candidate.

A three-group refinement separated delve-top from other-top, retaining a
combo-piece-top, delve-top, and other-top candidate (`pb-three-plan-slower-blind.*`).
Game 1 recovered its T5 win at 126,655 units, but game 4 still won only T8
at 362,225 units. The verifier checked 21,531 resolutions with zero
mismatches. This is a real search-quality loss after a valid candidate-list
restriction, not a solver/resolution width discrepancy. The experimental
provider hooks and heuristic-arm slot were removed. No standard PGO cost
claim or suite admission follows; a quality-safe cut of the nested postcombat
search remains the open gate.

An ordered-role-pair refinement kept the first candidate for each combination
of top-card and deeper-card role (combo piece, delve spell, other), at most
nine Brainstorm choices (`pb-role-pairs-slower-blind.*`). This explicitly
retained the Treasure Cruise-on-top, Donate-beneath class from the game-4
trace. Game 1/salt 2 won T5 at 306,012 units, but game 4/salt 2 still won
only T8 at 738,516 units; the full fan wins both on T5 at 1,804,414 and
1,816,139 units. `MTG_PB_EXACT_WIDTH_VERIFY=1` checked 85,572 resolutions
with zero mismatches. Retaining that early role pair is insufficient because
the narrower later search changes the selected opening line. The role-pair
flag and hooks were removed. No further fixed Brainstorm grouping is queued
without a new explanation of the game-4 loss.

### Existing second-main coarse memo key has negligible Donate effect (2026-12-11)

`MTG_M2_KEY_COARSE=2` was checked as a full-choice cost lever. On one
seed-89008/game-0/salt-0 d5 blind game, `MTG_SOLVE_MEMO_VERIFY=1` reported
84 searched-second-main plan mismatches with the exact key and the same 84
with coarse mode 2; both runs had the same T5 digest and 248,205 units.
These verifier findings predate the coarse key on this state, so they cannot
be attributed to this lever. The verifier itself adds work versus the
245,250-unit non-verifying control.

The non-verifying seed-91008 ten-game d3/d5 sample (`m2-exact-sample.*` and
`m2-coarse-sample.*`, six workers) was byte-identical in play digest and
search units: 3,131,006 at d3 and 4,180,440 at d5 in each arm. The exact
key had 312,877 memo hits and 723,894 misses; coarse mode 2 had 312,890
hits and 723,878 misses. Thirteen extra hits among more than 700,000 misses
cannot close Donate's 3x cost gap. Keep the existing exact-key default; no
source change or PGO build is warranted for this lever.

### Draw-aware second-main gate rejected (2026-12-11)

A default-off `MTG_DONATE_M2_AFTER_DRAW` diagnostic restricted Donate's
searched second main to turns with either opponent combat damage or an extra
card draw after the normal draw step. This was intended to retain the
post-cantrip replan that the Persecutor-presence gate lost. The first 40-game
screen was invalid: the provider's gate changed, but `DeckUsesSecondMain`
still stamped an unconditional every-turn main 2. Its identical A/B units
revealed the missing setup wiring; the flag was then shared between deck
setup and provider through `EngineFlags.h` and the same manifest rerun.

The corrected six-worker seed-91008 screen (`m2-after-draw-screen-v2.*`, ten
paired games at each depth) lost quality and work:

| Shape | Full main 2 avg / units | Draw-aware avg / units | Slower / faster |
|---|---:|---:|---:|
| d3 b10 | 5.40 / 3,131,006 | 6.00 / 3,301,454 | 5 / 0 |
| d5 b20 | 5.40 / 4,180,440 | 6.00 / 4,682,733 | 5 / 0 |

The same game indices (0, 1, 2, 4, 7) were slower at both depths; game 2
lost two turns, the others one. The control digests and unit totals matched
the prior T1 strict-bucket screen. The new gate therefore does not preserve
the useful second-main decisions and increases search work in this sample.
The diagnostic source was removed. No broader blind or PGO run is warranted.

### Probe/Brainstorm tied-order diagnostic rejected (2026-12-11)

The revised full Donate cast order fixes Brainstorm before Gitaxian Probe.
Its traced seed-81015 hand 5 loses a T5 baseline win because Probe should
precede Brainstorm in that hand. A default-off diagnostic gave the two cards
the same rank and left their relative order to the plan, while preserving the
other twelve ranks. On the current same-binary seed-81010 20-game held-out
run at d3 b10 and d5 b20 (`cantrip-{base,strict-control,flex}.out`, six
workers, `MTG_XTURN_M2_FOLD=0`), all three arms averaged **5.30 turns** at
both depths. Their total units were:

| Arm | d3 units | d5 units |
|---|---:|---:|
| Generic baseline | 9,215,491 | 11,717,086 |
| Strict Donate order | 8,288,394 | 10,890,191 |
| Tied Probe/Brainstorm | 8,389,914 | 11,060,141 |

The targeted hand 5 returned to T5 at both depths with the tie; hand 0 took
T7 at both depths. Across the full set the tie is slightly more expensive
than the strict order without a mean-turn gain. The current baseline's 5.30
differs from the 5.25 in the earlier paired order run; the branch has gained
other play fixes since that run, so only the same-binary cells above are
compared here. The tie also abandons the requested total order. Its source
was removed and the full-order flag remains default OFF. A conditional
cantrip ranking needs a stronger reason than this fixed tie.

### Viewer decision surface checked before suite admission (2026-12-11)

The Stage 5h static audit of all 22 Donate card definitions found ten expected
interactive decision types and no unmapped choice parameter. The first
three-game protocol sweep reported Innocent Blood's `sacrifice` as a hard miss,
but the resolver prompts only with **two or more** of our creatures: with zero
or one, no choice exists. The seed-20000 targeted verifier cast it during 20
driven games without reaching a two-creature board. The auditor now checks
that state before treating a missing prompt as a hard miss. A constructed
two-Persecutor unit test proves the human chooser receives both victims and
can select the second. A constructed Puca's Mischief test proves the optional
`free_cast` exchange question and both permanent-target picks; its targeted
protocol verifier surfaced the prompt in seed-20000/game-3.

`audit_viewer_decisions.py decks/Donate/Donate.cod '' 20000 4 10`
reports all ten expected decision types surfaced, Innocent Blood as a
state-gated soft row, no hard miss, and **5h PASS**. The oracle-text advisory
was also corrected to recognize Donate's and Puca's existing target params;
the static cross-check is clean. These checks verify the viewer surface,
not the remaining search-cost gate or the full deck-analysis pipeline.

### State-conditioned Brainstorm single-pair probes rejected (2026-12-11)

The unconditional single-pair put-back had passed a Release cost screen but
lost seed-91008 known-top-blind game 4/salt 2, T5 to no win by T8. Four
Donate-provider-only, default-off conditions were tested with the generic
put-back ranking; human and unpruned play retained the full choice set. A
condition kept the full fan whenever the post-draw hand held:

| Mode | Full fan when | game 1/salt 2 d5 | game 4/salt 2 d5 |
|---|---|---:|---:|
| Control | Always | T5 | T5 |
| 1 | Any combo piece or delve spell | T5 | T5 |
| 2 | A combo piece **and** a delve spell | T5 | no win by T8 |
| 3 | Any combo piece | T5 | T5 |
| 4 | Any delve spell | T5 | no win by T8 |

Here combo means Donate, Illusions of Grandeur, or Abyssal Persecutor;
delve means Dig Through Time or Treasure Cruise. The paired ten-game
seed-91008 ordinary sample (strict buckets and T1 Island/Ponder correction
on, d3 b10 and d5 b20) gave the control 5.40 turns at both depths, with
3,131,006/4,180,440 total units. Mode 1 also averaged 5.40, using
2,642,785/4,126,636 units (15.6%/1.3% less). Mode 3 used
2,490,909/3,514,310 units (20.4%/15.9% less), but averaged 5.50 turns at
both depths. Modes 2 and 4 fail the known blind line, and mode 3 loses
ordinary quality; mode 1's depth-5 cost saving is too small to close the
same-run 3x Hinata gate. No broader blind or PGO run is warranted. All four
diagnostic modes and their provider hook were removed. The full Brainstorm
fan remains the default.

The current coverage recheck (`analyze_deck.py --coverage-only`) found zero
missing or partial cards among the 22 Donate definitions. Coverage and the
viewer surface are ready; the search-cost gate and remaining play validation
remain open.

### Main-1 selection with other spells in main 2 rejected (2026-12-11)

The main-2-only restriction lost play quality partly because a main-1
cantrip draw no longer guides the searched second main. A default-off
Donate-provider diagnostic kept the land drop and Brainstorm, Ponder,
Preordain, and Gitaxian Probe in main 1, with the other actions searched
only in the always-open main 2 (mode 1). Mode 2 also allowed Dig Through
Time and Treasure Cruise in main 1. Human and unpruned play were unchanged.

On the seven seed-81010 hands previously slower under main-2-only at d3/d5,
both modes matched the full-menu control on six and improved hand 0 from T7
to T6. Mode 1 used 3,448,402 units across those 14 replays versus
6,786,700 for full menus. The same-binary 20-hand paired run found mode 1
averaged **5.25** turns at both depths versus the control's **5.30**, with
6,856,131/9,421,758 units versus 9,215,491/11,717,086 at d3/d5
(25.6%/19.6% less). This justified a blind check, not adoption.

In the seed-91008, game-0, salt-2 known-top blind at d5 b20, full menus
won T5, mode 1 did not win by T8, and mode 2 won T6. The broader 60-state
per-arm blind batch was stopped after this paired loss. A trace of the
control and mode 2 shows the same T1 Brainstorm and T2 Preordain/Brainstorm
casts, but the T2 Brainstorm returns Puca's Mischief above Treasure Cruise
in the control and Treasure Cruise above Puca's Mischief in mode 2. That
changes the T3 draw and plan; the control casts Ponder, Brainstorm, and
Treasure Cruise in main 1 on T3, then Illusions on T4 and Donate on T5.
Mode 2 can cast all three T3 selection spells in main 1, but its restricted
future choices change the earlier put-back valuation. The blind loss is
therefore not repaired by merely allowing delve draws in main 1.

Both diagnostic modes were removed. The same-run PGO/Hinata cost gate was
not run for an arm with a known blind loss. Full searched menus in both
mains remain the default.

### No-mana second-main fast-path diagnostic (2026-12-11)

The second-main yield counters on the saved game-0 replay found 42,397
searched second mains, of which 21,831 (51.5%) returned an empty plan. A
conservative Donate-only diagnostic skipped the solver when no mana, live
land drop, free spell, fetch activation, or relevant upkeep choice appeared
available. It was default off and left human and unpruned play untouched.

The paired 20-hand seed-81010 run preserved the control's 5.30-turn average
and exact play digests at both depths, but reduced search units by only 0.28%
at d3 (9,215,491 to 9,189,565) and 0.59% at d5 (11,717,086 to 11,647,952).
CPU rose 18.6% at d3 (590,078 to 699,762 ms) and 23.1% at d5 (731,272 to
900,353 ms). Its repeated state/card-pool scan cost more than the solver work
it avoided. The diagnostic was removed without further gate testing.

### PGO breakpoint-cache-cap cost gate (2026-12-11)

At source tree `f9a9018801988ecf44bca6d6b541d006c3eec401`, the standard
six-worker PGO build completed 360 training jobs / 9,526 games. One pooled
six-worker seed-86008 batch then ran 25 Donate games per arm and depth and
75 Hinata games per depth (`build/scratch/codex-donate/cost-gate-bpcap-pooled.json`,
`pgo-bpcap-pooled.{out,err}`). A is the default cache caps, C enables the
32K breakpoint-continuation cache, and CM also enables the 64K solve memo.
CPU is the batch's summed process CPU divided by games; each ratio uses the
Hinata cell from the same batch.

| Depth | Arm | Donate avg win turn | Donate CPU ms/game | Hinata CPU ms/game | Donate/Hinata |
|---|---|---:|---:|---:|---:|
| d3 b10 | A | 5.40 | 17,373 | 3,076 | 5.65x |
| d3 b10 | C | 5.40 | 15,970 | 3,076 | 5.19x |
| d3 b10 | CM | 5.40 | 15,606 | 3,076 | 5.07x |
| d5 b20 / Hinata b30 | A | 5.36 | 21,887 | 6,308 | 3.47x |
| d5 b20 / Hinata b30 | C | 5.36 | 22,529 | 6,308 | 3.57x |
| d5 b20 / Hinata b30 | CM | 5.32 | 21,510 | 6,308 | 3.41x |

C kept the baseline play digest and exact search-unit total at both depths.
CM changed the d5 digest and cut its search units from 12,982,331 to
12,609,808, so it is not a pure speed change. The strict 3x worst-depth
gate fails for every arm, and C is slower at d5. Both caps remain DEFAULT
OFF. This outcome supersedes the earlier Release-only 15.4% d5 cap saving;
the same-build PGO comparison is the admission measurement. A current
branching census is recorded separately in `donate-branching-profile-2026-12-11.md`.

### Donate-target and Toxic Deluge X restrictions rejected (2026-12-11)

A current one-game branching census found a 2,824-plan list with two Toxic
Deluges, one Abyssal Persecutor, and X=0..6 variants. Two default-off Donate
diagnostics were screened: restrict Donate's autonomous targets to Illusions
or Persecutor, and offer Deluge X=0 or the lethal X when our Persecutor is
the board's only creature. The ten-game seed-91008 Release d5 b20 paired run
(`target-deluge-screen.{json,out,err}`) found:

| Arm | Avg win turn | Search units | CPU ms / 10 games | Digest versus control |
|---|---:|---:|---:|---|
| Control | 5.60 | 8,173,201 | 471,694 | same |
| Donate targets only | 5.60 | 8,211,716 | 522,053 | changed |
| Deluge X only | 5.60 | 8,168,736 | 480,687 | same |
| Both | 5.60 | 8,211,602 | 565,320 | changed |

Each arm is slower in the worst searched depth; the Deluge cut is almost
unit-neutral despite its effect on the widest single candidate list. The
remaining d3 jobs were stopped after this decisive result. Both diagnostics
were removed; Donate keeps its existing target and X menus. No PGO gate or
play-quality sweep is warranted for these cuts.

### Discard-ranked Brainstorm single-pair retry rejected (2026-12-11)

The user's proposal was tested as an isolated Donate Brainstorm rule. It
ranked the two returned cards by the discard buckets, with spare combo
copies shed before delve spells, and placed the less expendable of the two
on top. The full ranked fan (R) separated ranking from the single-pair cut
(S); the current full generic fan was the control (A). Human and unpruned
choices remained open. On the two seed-91008 blind salts already known to
expose the earlier single-pair loss, strict buckets and the T1 Island/Ponder
correction were held equal across arms (`brainstorm-discard-blind-pin.*`).

| Blind hand / depth | A win turn / units | R win turn / units | S win turn / units |
|---|---:|---:|---:|
| game 4, salt 2, d3 b10 | T5 / 1,088,872 | T5 / 1,119,091 | no win / 151,955 |
| game 4, salt 2, d5 b20 | T5 / 1,816,139 | T5 / 2,085,383 | no win / 192,763 |
| game 1, salt 2, d3 b10 | T5 / 1,159,269 | not completed | no win / 77,453 |
| game 1, salt 2, d5 b20 | T5 / 1,804,414 | not completed | T7 / 103,005 |

The full ranking preserves the game-4 T5 win but adds 15% d5 units and
59% d5 CPU on that hand. The single-pair cut still removes the known T5
line despite the corrected top-card preference. The run was stopped after
these decisive pairs; no ordinary cost gate was run. Both experimental
Brainstorm flags were removed. The current full fan remains in force.

### Ponder keep/shuffle and Preordain keep/skip screen (2026-12-11)

Two independent, default-off Donate rules were tested with the existing discard buckets.
Ponder (P) searches the bucket-ranked keep order and shuffle; Preordain (Q)
searches the bucket-ranked useful-card keep order and bottom-both when no
looked card fills a missing Illusions/Persecutor or Donate/Puca role. If a
crucial role appears in the two-card look, Q offers only the keep order.
Human and unpruned play retain every legal order. A is the unchanged
current provider, and PQ combines both. The ten-game seed-91008 paired
Release screen used six workers (`ponder-preordain-screen.{json,out,err}`).

| Depth | Arm | Avg win turn | Search units | CPU ms / 10 games |
|---|---|---:|---:|---:|
| d3 b10 | A | 5.60 | 5,228,879 | 298,781 |
| d3 b10 | P | 5.70 | 4,216,260 | 261,578 |
| d3 b10 | Q | 5.50 | 4,501,137 | 252,125 |
| d3 b10 | PQ | 5.50 | 4,395,392 | 288,434 |
| d5 b20 | A | 5.60 | 8,173,201 | 471,496 |
| d5 b20 | P | 5.70 | 6,487,907 | 384,150 |
| d5 b20 | Q | 5.40 | 7,077,482 | 419,090 |
| d5 b20 | PQ | 5.50 | 5,685,932 | 353,845 |

P delays game 4 from T5 to T6 at both depths. Q delays game 1 from T5 to
T6 at both depths, but improves game 6 from T8 to T6/T5 at d3/d5. PQ
retains Q's game-1 loss, additionally delays game 2 at d5, and recovers
P's game-4 loss. These ten hands justify blind checks, not adoption. Q's
changed hands are being replayed at three known-top-blind salts; the P/PQ
blind chooser must first be aligned with the searched keep/shuffle menu.
Even Q's Release saving alone is too small to establish the 3x standard-PGO
cost gate.

The first Q blind check was stopped after shuffle seed 91008, opponent game
index 1, salt 2 at d5:
the current fan won T5, Q won T6. Paired traces in
`preordain-g1s2-traces/` show the first divergence at T2 Preordain, looking
at Dimir Aqueduct and Abyssal Persecutor. The control kept only Abyssal and
bottomed Aqueduct; Q's original rule kept both, leaving Aqueduct in the
subsequent draw path. This is a real, directly explained loss, not a
clairvoyance artifact or a later-search tie. A revised Q2 rule now offers
the bucket keep order *and* a crucial-only keep order when a missing combo
role appears; for looks without a crucial card, its second option remains
bottom-both. The paired ten-game Q2 screen and pinned blind replay
were byte-identical to Q in play digest and search units: adding the
crucial-only option without moving it to rank zero did not change the bounded
search's choices. Q3 put crucial-only first and restored the pinned blind T5
win with the control digest (3,225,639 versus 3,116,091 search units). Its
ten-game screen still delayed ordinary game 1 from T5 to T6, despite reducing
units from 5,228,879 to 4,434,770 at d3 and 8,173,201 to 6,963,649 at d5.
The exact ordinary replay used shuffle seed 91009 and opponent index 1;
this is a different starting library from the earlier blind pin. Its first
play divergence is on T1: the control casts Ponder and Q3 does not. The
control's T3 Preordains bottom two lands each; the two-choice menu permits
that disposition, so the loss is a bounded-search choice effect, not a
missing legal scry outcome.

Q4 left T1 scry fully searched. It kept the blind T5 but still delayed the
same ordinary game; its d3 saving fell to 11.3% of units. Q5 instead put
bottom-both first when neither looked card filled a missing combo role and
the hand/board still lacked either role, with bucket keep-all second. It put
crucial-only first when a looked card filled a missing role, with keep-all
second. Human and unpruned menus remain complete. This matches the user's
"skip useful cards to find a crucial card" case, but Q5 also has a known
ordinary loss and was not adopted:

| Depth | Arm | Avg win turn | Search units | CPU ms / 10 games |
|---|---|---:|---:|---:|
| d3 b10 | Control | 5.60 | 5,228,879 | 335,390 |
| d3 b10 | Q5 | 5.50 | 4,476,973 | 289,323 |
| d5 b20 | Control | 5.60 | 8,173,201 | 543,168 |
| d5 b20 | Q5 | 5.50 | 7,192,685 | 515,159 |

The same ten hands have identical win turns across both depths: Q5 restores
game 1's T5 and improves game 6 T8 to T6, but delays game 2 T5 to T6. On
game 2, the control's T5 route never casts Preordain. The first divergence
is its T1 land (Watery Grave versus Bloodstained Mire), showing that the
smaller Preordain menu perturbs the bounded planner before it actually
resolves a Preordain. The paired traces and counts are in
`preordain-v5-g2-traces/` and `preordain-v5-screen.{out,err}`. Its 14.4% d3
and 12.0% d5 unit reductions are too small to establish the standard PGO
3x cost gate in any case. Raw CPU varied widely across the repeated batches;
these paired values are diagnostic only. All experimental Preordain source
hooks were removed after the failed quality checks.

The completed Q3 blind replay of seed 91008, game index 1 at salts 0, 1,
and 2 (`preordain-q3-blind-g1.{json,out,err}`) found no slower blind win:
control/Q3 were T8/T6 at salt 0 and T5/T5 at salts 1 and 2. Salt 2 had
the same play digest. Thus the ordinary Q3 game-1 T5/T6 loss is not seen in
these three alternate unknown library orders. This is evidence that the
ordinary loss depends on the particular hidden order, although the T1
Ponder/no-Ponder divergence still warrants a direct line review before
calling it clairvoyance.

The matching ordinary opening (seed 91009, game index 1) was also replayed
at blind salts 0, 1, and 2 (`preordain-q3-blind-ordinary-g1.{json,out,err}`).
Neither control nor Q3 won by the T8 cutoff in any of those six games.
Their play digests differ, but no blind replay reproduces the ordinary
T5-to-T6 loss. The single ordinary library may make the T1 Ponder line
valuable through hidden order; this test does not prove that the line is
clairvoyant, since the alternate orders also remove the fast win from the
control.

The Ponder-only arm was removed after its T5-to-T6 ordinary loss; PQ's d3
CPU saving was only 3.5% despite a larger d5 saving, so it was not advanced
to blind validation. A first one-game Ponder trace used shuffle seed 91008
with opponent index 4, so it did not replay game 4 of the ten-game screen.
The corrected replay used seed 91012/index 4 and reproduced control T5
versus P T6 (`ponder-g4-trace-corrected.{out,err}`). A closer reading of the
paired traces found that the mulligan bottom differs *before any in-play
Ponder choice*: control bottoms Innocent Blood, P bottoms Thoughtseize from
the same six-card keep. Thus the resulting libraries and Ponder looks differ.
That initial trace alone does not isolate the Ponder menu. A heuristic-bottom
replay with `MTG_BOTTOM_ROLLOUTS=0`
(`ponder-g4-fixedbottom.{json,out,err}`) made both arms bottom Thoughtseize
and both win T6; P still reduced units from 624,921 to 134,643. This removes
the T5/T6 gap on that shared starting hand, although the two arms choose
different Ponder draws. A second replay *forced the original Innocent Blood
bottom* with `force_mulligan: "1:28"` (`ponder-g4-force28.{json,out,err}`).
Both arms then had exactly the same opening hand and library, yet control
won T5 in 193,617 units and P won T6 in 1,029,609 units. The first in-play
divergence is T2 Ponder: looking at Drowned Catacomb, Brainstorm, Flooded
Strand, control draws Brainstorm and P draws Flooded Strand. The bucket order
puts a second land ahead of a cantrip even though a Bloodstained Mire in
hand already supplies the T3 land drop. Control casts Brainstorm T2, stacks
Treasure Cruise and a fetch, then draws Dig and Donate in time for the T5
win. This is a visible ordering error. A cantrip-first amendment for Ponder
when the hand already has its next land drop was tested. Hand `Card` copies
do not expose the land type here, so the rule reads each card's definition.
Drawing Brainstorm before the looked lands alone still won T6: the bucket
order put Flooded Strand before Drowned Catacomb, and the search cast
Preordain after Ponder. The amended order draws Brainstorm first and keeps
the nonfetch Drowned Catacomb before the fetch. On the exact forced-bottom
replay it restores the control T5 play digest in 99,554 units, versus
193,617 for the full fan and 1,000,536 for the stricter one-disposition
diagnostic (`ponder-g4-next3-N.{out,err}` and its trace). The restored
line proves the next-draw order matters. The actual two-choice keep/shuffle
menu is being measured separately; the one-disposition diagnostic is not
an adoption candidate.

The corrected Ponder keep/shuffle arm (N) searches those two choices and
orders a keep so a looked Brainstorm is drawn before a redundant looked
land when another land is in hand; when the other looked lands are a fetch
and a nonfetch, it puts the nonfetch next. The seed-91008 paired Release
screen used one six-worker batch (`ponder-next-screen2.{json,out,err}`):

| Depth | Arm | Avg win turn | Search units | CPU ms / 10 games |
|---|---|---:|---:|---:|
| d3 b10 | Control | 5.60 | 5,228,879 | 152,810 |
| d3 b10 | Original keep/shuffle | 5.70 | 4,216,260 | 134,123 |
| d3 b10 | Next-draw amendment | 5.60 | 4,205,690 | 123,309 |
| d5 b20 | Control | 5.60 | 8,173,201 | 216,991 |
| d5 b20 | Original keep/shuffle | 5.70 | 6,487,907 | 184,306 |
| d5 b20 | Next-draw amendment | 5.60 | 6,023,876 | 180,455 |

N restores the average while saving 19.6% of d3 and 26.3% of d5 search
units, and 19.3%/16.8% of CPU in this paired run. Its play digest differs
from control, but a second paired batch with per-game `.wins` logs
(`ponder-next-quality.{json,out,err}`) confirmed **all ten individual win
turns match** at both depths. The original P values match the prior
screen's units, confirming the two-choice implementation is aligned. On
the forced-bottom game-4 opening, three known-top-blind salts likewise
matched control: salts 0 and 2 missed the T8 cutoff in both arms, and salt
1 won T6 in both. A disjoint 20-hand seed-81010 held-out batch
(`ponder-next-heldout.{json,out,err}` and its `.wins` files) found one
faster game, index 0 T7→T6, at both depths and **no slower game**:

| Depth | Arm | Avg win turn | Search units | CPU ms / 20 games |
|---|---|---:|---:|---:|
| d3 b10 | Control | 5.30 | 9,215,491 | 272,663 |
| d3 b10 | Next-draw amendment | 5.25 | 5,792,621 | 185,669 |
| d5 b20 | Control | 5.30 | 11,717,086 | 325,905 |
| d5 b20 | Next-draw amendment | 5.25 | 7,902,980 | 236,922 |

The held-out saving is 37.1%/32.5% of units and 31.9%/27.3% of CPU at
d3/d5. The rule remains default off pending the standard PGO cost gate
and the user review of this heuristic amendment.

The standard full-suite-trained PGO build (`build/PGO/SRC_TREE` matching
`94417903b:src`) ran 25 Donate games per arm/depth and 75 Hinata games per
depth in one six-worker batch (`ponder-next-cost-gate.{json,out,err}`). Each
ratio divides the Donate CPU per game by Hinata CPU per game in that same
depth cell:

| Depth | Arm | Donate avg | Donate CPU ms/game | Hinata CPU ms/game | Ratio |
|---|---|---:|---:|---:|---:|
| d3 b10 | Control | 5.40 | 7,213 | 1,372 | 5.26× |
| d3 b10 | Next-draw amendment | 5.44 | 6,226 | 1,372 | 4.54× |
| d5 b20 / Hinata b30 | Control | 5.36 | 9,155 | 2,787 | 3.29× |
| d5 b20 / Hinata b30 | Next-draw amendment | 5.36 | 7,432 | 2,787 | 2.67× |

The amendment cuts d3/d5 CPU by 13.7%/18.8% on this seed and brings d5
under the 3× gate. D3 still exceeds the gate by 51% (4.54× versus 3×).
The d3 average is worse by 0.04 because game index 9, seed 86017, moves
from T5 to T6; all 25 d5 win turns match. At d3 budget 100 ms, both arms
win this exact game on T5, with N using 350,754 search units versus the
control's 516,048 (`ponder-next-g9-classify.{json,out,err}`). With budget
10 ms and known-respecting blind library orders, N wins T8/T5/T5 at salts
0/1/2; control reaches no win by T8/no win by T8/T6. The first ordinary
decision divergence is T1: control plays Island and Brainstorms into two
Donates that were unknown before casting; N fetches first and Brainstorms
into another set. The ordinary T5-to-T6 loss is thus library-order
dependent and recovers with more search, while the blind checks favor N.
It does not identify a visible Ponder ordering error like the forced-bottom
game-4 replay. No cost gate has passed for the deck.

### Brainstorm blind replay diagnosis (2026-12-11)

The earlier discard-ranked single-pair Brainstorm arm lost a known-respecting
blind seed-91008/index-4/salt-2 game: control won T5, while the single-pair
arm did not win by T8 (`brainstorm-discard-g4-trace.{json,out,err}` and
traces, using the saved `mtg-cantrip-v1` binary). Both kept the same seven
cards and played Watery Grave then Brainstorm on T1. The trace's `DRAW`
rows *look* differently ordered: control lists Watery Grave, Preordain,
Donate; the pruned arm lists Preordain, Watery Grave, Donate. This is a
logger presentation rule, not different physical draws. For a draw spell,
`GameEngine::ResolveStack` logs newly retained hand cards first in hand
order; `GameLogger::FlushPutBack` then appends any drawn cards that were
immediately returned, in put-back order. Setup and actual-resolution top
traces proved that both arms saw Donate, Watery Grave, Preordain in that
order. No library shuffle preceded the cast. The control put Treasure
Cruise back on top, while the pruned arm put Watery Grave there. The
blind batch therefore does compare the same revealed cards; its T5 loss
is a real choice loss. A freshly trained PGO control and Ponder-amendment
replay showed the same actual top order.

A controlled viewer-prefix hand-off did isolate it. The prefix keeps the
same seven cards, plays untapped Watery Grave, and casts Brainstorm; both
arms actually draw Donate, Watery Grave, Preordain in that order. The
hand-off then runs the ordinary d5/b20 search with blind salt 2. The
unrestricted *default* returns Donate on top and Treasure Cruise beneath
and misses the T8 cutoff. The discard-ranked single-pair *default* returns
Watery Grave on top and Donate beneath and wins T6. Forcing Treasure
Cruise on top and Donate beneath wins T5 under **both** arms
(`brainstorm-prefix-{A,S}-forced-log/`), proving the faster pair is legal
and the later single-pair prune does not itself block the continuation.
The pinned loss is a real put-back *choice* issue after a shared reveal:
the discard rank treats the land as the second expendable card, while the
T5 line keeps the ready land in hand and uses the currently uncastable
Cruise as its next draw. The unrestricted search found that pair, but its
own default did not. A narrowly gated next-draw amendment restores that
specific blind T5 line: A/S/N at d5/b20 are T5/no win by T8/T5, with
1,816,139/192,763/90,132 search units (`brainstorm-next-blind-g4.*`).

The six-worker paired Release screen (`brainstorm-next-screen.*`, seed
91008, ten hands at each depth) compared the full fan A, discard-ranked
single pair S, and next-draw amendment N. All three arms enabled the
strict keep buckets and T1 Island/Ponder rule. Earlier Ponder screens
used a different control configuration, so compare these arms only
within this batch:

| Depth | Arm | Avg win turn | Search units | CPU ms / 10 games |
|---|---|---:|---:|---:|
| d3 b10 | A | 5.40 | 3,131,006 | 198,982 |
| d3 b10 | S | 5.50 | 1,194,972 | 90,009 |
| d3 b10 | N | 5.50 | 1,194,997 | 94,151 |
| d5 b20 | A | 5.40 | 4,180,440 | 288,575 |
| d5 b20 | S | 5.50 | 1,660,553 | 116,175 |
| d5 b20 | N | 5.50 | 1,660,578 | 138,359 |

At both depths S and N are identical on all ten win turns and play
digests: games 1 and 4 move T5→T6, while game 6 moves T6→T5. N's narrow
condition was not encountered in those ordinary plays. The search-unit
saving is 61.8% at d3 and 60.3% at d5, but the quality losses prevent
adoption. On game 1 (replay seed 91009, index 1), the first divergence
is the T1 fetch/Probe sequence before either Brainstorm: A draws another
Probe from an unknown top card, N draws Donate after a different fetch.
At d5/b100 both arms win T6, so A's T5 at b20 is not stable under more
search. A discard-ranked **full-fan** replay D also wins T6, with N's
play digest, so the ranking/default priority, not the one-pair cap, drives
this ordinary loss. A missed the T8 cutoff on all three known-top-blind
salts tested; N wins T8 on salts 0 and 1 and also misses on salt 2. On game 4 (replay seed 91012, index 4),
the arms first bottom different cards at the mulligan. Forcing both to
bottom Island still gives A T5 and N T6 at b20, with the first play
divergence being Probe-before-Ponder versus Ponder-before-Probe on T1.
At d5/b100, both forced-bottom arms win T5 with the **same play digest**;
the narrower menu has not removed that line. D wins T5 with the same
digest already at b20. The three known-top-blind game-4 salts give A/N
T6/T6, T8/no win by T8, and no win by T8/T6. The salt-1 loss is being
traced to distinguish a visible put-back mistake from a hidden-order
choice. That trace has the same mulligan bottom, T1 play, and T2 draw in
both arms. A then casts Ponder **before** cracking Polluted Delta and
reveals Illusions, Puca's Mischief, and Preordain; N cracks the fetch
**before** Ponder and reveals a different three cards. No top card was
known to the player before that choice. This one-salt loss is a
hidden-order-dependent fetch/Ponder choice made before any Brainstorm,
not a visible put-back error. The blind sample is mixed (one tie, one
loss, one gain), so it does not by itself settle the quality gate. No
Brainstorm cut is adopted.

The disjoint seed-81010 20-hand screen (`brainstorm-next-heldout.*`) found
one N loss at each depth, the same index 14: A wins T6 and N wins T7.
All other 19 individual win turns match; there is no faster game. At
d3, A/N use 5,270,428/1,874,056 search units and 418,234/165,856 CPU ms;
at d5 they use 7,634,016/3,323,491 units and 570,850/308,623 CPU ms.
The screen saves 64.4%/56.5% of units, but is 0.05 turns worse at both
depths. On game 14 both arms keep the same seven, play the
same T1 Watery Grave, and cast Brainstorm. A's first put-back is Puca's
Mischief on top of Treasure Cruise; N puts Thoughtseize on top of Memory
Lapse. No fetch is in hand or on the battlefield. N then redraws the
two inert spells on T2/T3 and even stacks them again on later Brainstorms,
while A redraws cards that become useful as mana grows. A discard-ranked
**full-fan** replay D restores T6 on this hand, so the one-pair cap is
the lost choice. This is a visible and fixable next-draw error in the
discard analogy: without a shuffle, put-back cards are upcoming draws.
A new default-off `MTG_DONATE_BRAINSTORM_NO_SHUFFLE_FULL` diagnostic keeps
the full fan when no fetch is available. On the pinned index-14 replay,
A/N/the exception R win T6/T7/T6, respectively. R takes the same
discard-ranked full-fan route as D, proving the condition is reached and
repairs this visible loss. It costs 308,910 units on that hand versus
A's 106,035 and N's 23,597, so the broader paired screen must show
whether enough cost saving remains.

The completed six-worker 20-hand R screen (`brainstorm-noshuffle-heldout.*`)
matches A's individual win turns at both depths (including index 14).
At d3, A/N/R use 5,270,428/1,874,056/4,096,563 units and
286,571/124,416/220,439 CPU ms. At d5, they use
7,634,016/3,323,491/6,033,920 units and
397,623/240,170/342,186 CPU ms. R saves only 22.3%/21.0% of units and
23.1%/13.9% of CPU at d3/d5. A second default-off experiment expands
`MTG_DONATE_BRAINSTORM_NEXT_DRAW`: with no fetch in hand or on the board,
rank two distinct spells that are still uncastable after the next land
drop as delayed draws, putting the more useful one on top. It keeps the
one-pair cap and was first tested on the pinned hand before a batch.
The first version staged Puca's Mischief and Treasure Cruise on T1 but
still won T7: on T2 it staged the **only** Abyssal Persecutor ahead of
those cards, changing the draw path. Its targeted A/N/R result was
T6/T7/T6 (`brainstorm-nextdraw-g14.*`). Restricting the rule to delve
spells or duplicated cards still gave T7: this hand has only one Puca's
Mischief, so it kept the old junk pair (`brainstorm-nextdraw2-g14.*`).
The third default-off version admits Puca's Mischief and delve spells as
deferred draws, while keeping the sole Persecutor in hand. It staged the
desired Puca/Cruise pair on T1 and T2 but still won T7
(`brainstorm-nextdraw3-g14.*`). The first divergence from A is now on T3:
N plays Watery Grave **before** Brainstorm and cannot play the Flooded
Strand it then draws until T4; A Brainstorms first, plays the fetch, and
shuffles away the put-backs before its next draw. The same default-off
`NEXT_DRAW` probe is being extended to defer a nonfetch land drop while
Brainstorm can be cast from an existing blue source. The fetch remains
offered. On the pinned hand, A/N/R now all win T6; N uses 44,764 units,
versus A's 106,035 and R's 264,599 (`brainstorm-nextdraw-land-g14.*`).
N casts Brainstorm before the T3 land, then finds a different successful
continuation; it does not need to crack the fetch immediately. A six-worker
20-hand paired screen (`brainstorm-nextdraw-land-heldout.*`) finds all 20
individual win turns identical across A/N/R at both depths:

| Depth | Arm | Avg win turn | Search units | CPU ms / 20 games |
|---|---|---:|---:|---:|
| d3 b10 | A | 5.30 | 5,270,428 | 177,724 |
| d3 b10 | N | 5.30 | 1,639,671 | 70,515 |
| d3 b10 | R | 5.30 | 3,841,892 | 130,369 |
| d5 b20 | A | 5.30 | 7,634,016 | 244,988 |
| d5 b20 | N | 5.30 | 2,777,035 | 123,451 |
| d5 b20 | R | 5.30 | 5,927,967 | 199,241 |

N saves 68.9%/63.6% of units and 60.3%/49.6% of CPU at d3/d5 in
this paired run; R saves 27.1%/22.4% of units. The separate seed-91008
ten-hand screen (`brainstorm-nextdraw-screen.*`) conflicts with that
quality result: at both depths A averages 5.40 and N 5.60. N delays
indices 0, 1 and 4 from T5 to T6, and advances index 3 from T6 to T5,
while cutting units from 3,131,006 to 934,640 at d3 and 4,180,440 to
1,642,339 at d5. The pinned known-top-blind seed-91008/index-4/salt-2
hand remains T5 in both arms (N 108,107 units versus A 1,816,139).
The ordinary losses are being traced and tested at larger budget/blind
orders; the probe is not adopted.

The first trace pass (`brainstorm-nextdraw-{g0,g1g4}-traces/`) finds every
loss diverges **before** the first Brainstorm put-back. Game 0 keeps the
same seven; A fetches and Brainstorms on T1, N plays Watery Grave and
waits. At d5/b100 both win T5 (A/N 347,152/83,853 units), so this is a
bounded-search opening choice. Game 1 keeps the same seven and casts
Gitaxian Probe twice on T1, but A plays Polluted Delta and N plays Flooded
Strand between Probes; the shuffled unknown library then differs. Game 4
bottoms Island under A but Thoughtseize under N from the same six-card
keep. With both forced to bottom Island, N recovers A's exact T5 play
digest at d5/b100; at b20 A/N are T5/T6. None of these
three traces yet identifies a directly pruned Brainstorm put-back pair.

On the **current default bucket settings** (no strict keep buckets or T1
Island/Ponder flag), a disjoint seed-81010 20-hand Release batch
(`brainstorm-nextdraw-default-heldout.*`) compares the full fan A with N:

| Depth | Arm | Avg win turn | Search units | CPU ms / 20 games |
|---|---|---:|---:|---:|
| d3 b10 | A | 5.30 | 9,215,491 | 253,094 |
| d3 b10 | N | 5.25 | 2,586,142 | 79,108 |
| d5 b20 | A | 5.30 | 11,717,086 | 317,561 |
| d5 b20 | N | 5.25 | 3,713,952 | 116,953 |

N improves index 0 from T7 to T6 at both depths, loses no individual
win turn, and saves 71.9%/68.3% of units. This favorable default-setting
sample does not override the strict-bucket blind losses. In the latter's
seed-91008/index-0 blind salts, A/N are no win by T8/no win by T8,
T5/T6, and T5/no win by T8. The salt-2 trace shows A playing Polluted
Delta then Brainstorm, while N plays Watery Grave then Brainstorm; the
unknown cards drawn differ. The arm
remains default off.

The original ten default-setting hands (`brainstorm-nextdraw-default-screen.*`)
give A/N 5.60/5.70 average at both depths. N delays indices 1 and 4
T5→T6 and advances index 8 T6→T5, saving 61.2%/67.3% of d3/d5 search
units (A/N 5,228,879/2,029,987 and 8,173,201/2,674,092). Across
these ten and the disjoint twenty, total win turns tie at both depths.
The candidate remains default off pending the blind and PGO verdicts.

Those default-setting blind checks (`brainstorm-nextdraw-default-g1g4-blind.*`)
finished with **no N loss** at d5/b20 through T8. For game 1, A misses
the T8 cutoff on all three salts; N misses on salts 0 and 1 and wins T8
on salt 2. For game 4, A misses on salts 0 and 1 and wins T8 on salt 2;
N wins T8 on salts 0 and 2 and misses on salt 1. The two faster N salts
and four ties contrast with the strict-bucket blind regressions, which
are conditional on unadopted bucket/T1 flags. Across the 30 ordinary
default-setting hands, N has equal total win turns and far less work.
The standard PGO/Hinata cost gate is the next test; no adoption yet.

The completed strict-bucket blind set (`brainstorm-nextdraw-loss-blind.*`)
also gives game 1 A/N no win by T8/T8, no win/no win, and no win/T7;
game 4 gives T6/no win, T8/no win, and no win/no win. The game-0 salt-2
trace has the same opening hand and both arms cast T1 Brainstorm. A first
plays Polluted Delta, N first plays Watery Grave, so their unknown top
cards differ before the put-back. The game-4 salt-0 trace diverges at the
mulligan bottom: A sheds Innocent Blood and keeps two Ponders, while N
sheds a Ponder. Forcing N to bottom Innocent Blood instead restores T6
on the same blind library (`brainstorm-nextdraw-blind-g4s0-bottom28.*`).
This is a visible mulligan-policy loss. No blind trace
so far shows an unavailable Brainstorm put-back pair, but the ordinary
and blind quality losses prevent adoption.

### Dig Through Time two-pair cut rejected (2026-12-11)

The next isolated default-off probe ranked Dig's seven looked cards by the
Donate discard buckets and searched only the first two distinct pairs. The
search-axis width and resolution candidate list used the same cap; human and
unpruned play retained every pair. In the ten-game seed-91008 paired Release
screen (`dig-two-pairs-screen.{json,out,err}`), all ordinary win turns and
play digests matched the full-fan control:

| Depth | Arm | Avg win turn | Search units | CPU ms / 10 games |
|---|---|---:|---:|---:|
| d3 b10 | Control | 5.60 | 5,228,879 | 320,451 |
| d3 b10 | Two pairs | 5.60 | 4,036,374 | 307,643 |
| d5 b20 | Control | 5.60 | 8,173,201 | 519,660 |
| d5 b20 | Two pairs | 5.60 | 6,043,121 | 427,803 |

That is 22.8% and 26.1% fewer units, but only 4.0% and 17.7% less CPU in
this paired run. The blind sample was stopped after a decisive loss: shuffle
seed 91008, opponent index 1, salt 0 finished T8 with the full fan, while
the two-pair arm did not win by the T8 cutoff (reported as average turn 9).
The paired trace (`dig-two-pairs-g1s0-traces/`) shows the first play
divergence on T4: full-fan plays Watery Grave, the cap plays Bloodstained
Mire. This is a *known-top* decision. T3 Brainstorm put Puca's Mischief on
top of Dig; after drawing Puca's on T4, the next card was known to be Dig.
The cap's fetch play cracked to pay for Persecutor and shuffled that Dig away,
so it drew Toxic Deluge on T5 and had no Dig on T6. The full fan kept the top
card by playing Watery Grave, drew Dig on T5, cast it on T6 and took Illusions
plus another card. This is a fixable land/fetch timing error, not a lucky
unknown draw. The two-pair cap was not advanced to PGO and its source hooks
were removed. A default-off known-top fetch rule was checked separately on
that blind game (`known-top-fetch-g1s0-{A,K}.{json,out,err}`). With the full
Dig fan still in place, both arms chose the same lines: no win at d3, T8 at
d5, identical play digests. The rule added 1.9% / 2.5% search units at d3/d5.
It is not yet evidence that the rule repairs the two-pair cap; that requires
replaying the cap and measuring the *combined* arm.

### PGO Ponder plus Brainstorm cost gate and next-draw loss (2026-12-11)

The full-suite-trained PGO binary has source tree `d312575b2b7db210d9cec5a98585c0ed5083d3f0`, matching
`a65657fdc:src`. One six-worker batch (`brainstorm-ponder-cost-gate.{json,out,err}`) paired 25 Donate games per
arm/depth against 75 Hinata games per depth. P is the two-choice Ponder keep/shuffle menu with the cantrip-first
amendment; B is the discard-ranked, single-pair Brainstorm menu with the next-draw amendment; PB combines them.
All three remain default off. CPU ratios divide each Donate arm by Hinata in the same batch cell.

| Depth | Arm | Avg win turn | Search units | CPU ms/game | Donate/Hinata |
|---|---|---:|---:|---:|---:|
| d3 b10 | A | 5.40 | 9,272,754 | 16,980 | 6.09× |
| d3 b10 | P | 5.44 | 7,165,078 | 14,524 | 5.21× |
| d3 b10 | B | 5.44 | 3,743,747 | 8,346 | 2.99× |
| d3 b10 | PB | 5.36 | 2,599,632 | 5,456 | 1.96× |
| d5 b20 | A | 5.36 | 12,982,331 | 20,889 | 3.52× |
| d5 b20 | P | 5.36 | 9,329,833 | 16,180 | 2.72× |
| d5 b20 | B | 5.36 | 5,534,249 | 10,236 | 1.72× |
| d5 b20 | PB | 5.36 | 3,696,144 | 7,662 | 1.29× |

Hinata used 2,790/5,940 CPU ms/game at d3/d5 in this run. PB passes the 3× cost gate at both depths, with
72.0%/71.5% fewer search units than A. The per-game `.wins` files reveal quality risk hidden by averages: at d3
PB has one faster game (index 11 T7→T6) and none slower; at d5 PB has index 18 T7→T6 and index 0 T5→T6.
B alone has three slower and two faster d3 games, and two slower and two faster d5 games. P alone has the
previously classified d3 index-9 T5→T6 budget loss and matches every d5 win turn.

Index 0 at d5 does **not** recover under a 100 ms budget: A wins T5, PB T6 (`pb-cost-g0-classify.*`). The
ordinary A and PB traces start from the same five-card hand. A uses one T1 Probe, then Preordain; PB casts the
second Probe before Preordain and pays its only blue mana, delaying Preordain to T2. That change puts different
unknown cards under the two cantrips. Three unforced known-top-blind salts are mixed: A/PB T6/T7, no win by
T8/T7, and T7/T7. The first blind salt also differs at the mulligan bottom. Forcing the same two-card bottom
(`2:24,5`) leaves the salt-0 loss intact: A T6, PB no win by T8 at b20 and T8 at b100. Both isolated P and B
also miss T8 on that fixed-bottom salt; the combined loss cannot be assigned to only one prune.

The B trace exposes a specific next-draw decision. Both A and B cast T4 Brainstorm on the fixed-bottom salt.
A returns Illusions of Grandeur above Abyssal Persecutor, plays Island, draws the *known* Illusions on T5,
then uses a fetch to shuffle the deeper put-back away. B's single discard pair returns Island above
Thoughtseize, then cracks a fetch and shuffles those cards away. B draws Ponder on T5; its T6 Ponder consumes
mana needed to Donate, so it misses the T6 win. The full-fan line is a timing choice about the next draw,
similar to the user's Ponder point. It is visible information, so PB is **not adopted** on cost alone.
A default-off `MTG_DONATE_BRAINSTORM_PIECES_FULL` diagnostic left the full Brainstorm fan when Donate and
Illusions were held with at least two lands (`pb-pieces-full-g0.*`). It restored the ordinary index-0 T5
win, from PB's T6, but increased units 1.63M→2.02M. On forced-bottom blind salt 0 it still missed T8,
and units rose 211k→784k; salt 1 tied T5 at 38k→220k units; salt 2 worsened T6→T7 at 55k→2.41M
units. This broad exception was removed without advancing to a new cost gate. A replay of the existing
Donate cast order is the next diagnostic, because the decisive fixed-bottom divergence precedes any
Ponder and starts with Probe consuming T1 blue mana before Preordain.

The existing full Donate cast order (`MTG_DONATE_CAST_ORDER=1`) also restores the ordinary index-0 T5 win
with PB (`pb-cast-g0.*`, 1.73M units), but on the forced-bottom blind salt 0 it follows the same paid-Probe
opening and still misses T8. Salts 1 and 2 tie PB at T5/T6. This is an ordering improvement on the ordinary
library, not a repair for the visible blind loss; cast order remains default off. A separate default-off
Probe payment diagnostic was tested: when another one-mana cantrip was held and life exceeded 6, it offered
only Probe's two-life cost (`pb-probe-life-g0.*`). It restored the ordinary T5 win with PB at 1.70M units,
and kept blind salts 1/2 at T5/T6, but fixed-bottom salt 0 still missed T8 (248k units against PB's 211k).
The second Probe now costs life, but the search still waits until T2 to cast Preordain despite having T1 blue
mana. This is a search-order choice rather than a missing life-paid option, so the diagnostic was removed.
Removing Brainstorm's single-pair cap while retaining its discard ranking also missed T8 on this salt at
b20 and b100 (`b-full-g0-s0*`); units rose from 140k to 745k and 2.56M. The full fan alone does not
repair the ranking's priority. A new default-off `MTG_DONATE_BRAINSTORM_STAGE_ILLUSIONS` ranking diagnostic
puts an uncastable Illusions on top when the current second put-back would be a land, preserving that land
for this turn. The next pinned replay will test whether this specific next-draw choice can be found early.

The first stage-only replay (`brainstorm-stage-g0.*`) moved Illusions onto the known top in the B-only
fixed-bottom salt, but the search played and cracked Flooded Strand that turn, shuffling the staged draw
away. PB's earlier T1 divergence meant the stage condition never fired there. Combining stage with the
existing known-top fetch hold (`brainstorm-stage-fetch-g0.*`) still missed T8: the old suitability check
treated only a UB dual in hand as a suitable nonfetch land, so Island was ignored even with untapped
Watery Graves supplying black. The check was amended, behind the same default-off known-top flag, to
accept Island with an untapped black-producing land already on the battlefield (and Swamp with blue).
The paired replay (`brainstorm-stage-fetch-g0-v2.*`) now has **B+stage+known-top T6 in 75,347 units**,
matching full-fan A's T6 on the fixed-bottom blind salt; B alone misses T8 in 139,814 units. PB plus both
amendments still misses T8, because its first divergent action is before this Brainstorm. Adding the
existing Donate cast order restores PB's ordinary index-0 T5, but does not repair this blind salt
(`pb-stage-cast-g0.*`). The B+stage+known-top combination is being screened on 25 ordinary hands at d3/d5
before any adoption or new PGO cost gate.

The first 25-hand paired Release screen (`brainstorm-stage-qual.*`, seed 86008) used BSK = B plus
stage-Illusions and the amended known-top fetch flag. At d3 b10, A and BSK both averaged 5.40;
BSK used 4.09M versus A's 9.27M search units (55.9% less). At d5 b20, BSK averaged 5.32
versus A's 5.36 and used 5.95M versus 12.98M units (54.2% less). D3 has two slower games
(indices 10 and 17, each T5→T6) and two faster (3 T6→T5, 11 T7→T6). D5 has one slower
(10 T5→T6) and two faster (3 T6→T5, 18 T7→T6). Index 10 recovers to T5 under a 100 ms
budget at both depths; its three d5 known-top-blind salts give A/BSK no win by T8 / no win,
no win / no win, and T6/T5 (`brainstorm-stage-g10-classify.*`). Its ordinary first divergence
is T1 Flooded Strand versus Watery Grave, before a Brainstorm; the different unknown cantrip
draws explain the budget sensitivity. Index 17 also recovers T5 at d3 b100; its three blind
salts give A no win by T8 each time, while BSK wins T7/T8/no win
(`brainstorm-stage-g17-classify.*`). The two ordinary slower games are budget-sensitive and
do not reproduce as blind losses. A disjoint 20-hand held-out sample and the earlier 10-hand
screen are running before BSK advances to a PGO gate. BSK is not adopted yet.

The paired held-out Release screen (`brainstorm-stage-heldout.*`) completed. On seed 81010's 20
hands, BSK improved index 0 T7→T6 at both depths with no slower games: d3 A/BSK average
5.30/5.25 and units 9.22M/3.04M; d5 average 5.30/5.25 and units 11.72M/4.30M.
On seed 91008's 10 hands, BSK has two slower (indices 1 and 4, T5→T6) and one faster
(index 8, T6→T5) at both depths: averages 5.60/5.70, d3 units 5.23M/2.06M,
d5 units 8.17M/2.72M. The two slower games are being checked at a larger budget and
under three blind salts each. The current quality evidence is positive on 20 held-out
hands but not sufficient to adopt the prune.

The seed-91008 indices 1 and 4 were replayed at b100 and with three blind salts each
(`brainstorm-stage-g1g4-classify.*`). Index 1 remains T5/T6 at b100, but its ordinary
first divergence is T1 Probe before versus after a fetch, which reveals different unknown
cards. All three blind salts miss T8 with A; BSK wins T8 in one and misses in two.
Index 4 also remains T5/T6 at b100, but the ordinary arms choose different mulligan
bottoms before any play (A sheds Innocent Blood, BSK sheds Thoughtseize). The unforced
blind salts are A/BSK: no win/T8, no win/no win, T8/T8. Forcing the same Innocent Blood
bottom (`brainstorm-stage-g4-fixedbottom-v2.*`) retains the ordinary T5/T6 gap and
reveals one blind salt A T6 versus BSK no win, alongside two salts A no win versus
BSK T8/T7. In that losing salt both arms have the same actions through T2; the first
divergence is T3 fetch-before-Preordain versus Preordain-before-fetch after a Ponder
shuffle, with no known useful top. The different unseen order determines the draws.
This is not evidence that the Brainstorm return menu removed a visible winning pair.
The paired 20-hand held-out sample, the repaired fixed-bottom index-0 blind win, and
these blind replays favor BSK overall. The standard full-suite-trained PGO cost gate
is still required; BSK remains default off pending that gate and user review.

The standard full-suite-trained PGO gate (`brainstorm-stage-cost-gate.*`) used source tree
`c98ca501f3718fd760e9bfcdb3370a04b710274b`, matching `0726d9f78:src`, with six workers.
For each depth, 25 Donate games per arm and 75 Hinata games ran in one process:

| Depth | Arm | Avg win turn | Search units | CPU ms/game | Donate/Hinata |
|---|---|---:|---:|---:|---:|
| d3 b10 | A | 5.40 | 9,272,754 | 15,781 | 5.23× |
| d3 b10 | BSK | 5.40 | 4,088,889 | 9,575 | **3.17×** |
| d5 b20 | A | 5.36 | 12,982,331 | 20,139 | 3.29× |
| d5 b20 | BSK | 5.32 | 5,946,513 | 12,670 | 2.07× |

Hinata was 3,017/6,127 CPU ms/game at d3/d5. BSK passes d5 but misses the <=3× d3 gate
by 5.8%; it remains default off and Donate still cannot enter the suite. The next cost
candidate is the provider-owned two-pair Dig Through Time cap. Its earlier blind loss was a
fetch shuffle of a known Dig; the amended known-top rule may repair that line.

The two-pair Dig cap has been restored under default-off `MTG_DONATE_DIG_TWO_PAIRS`, with
the bucket-ranked first two distinct take pairs and matching resolution/axis widths.
The exact old blind pin (seed 91008, game index 1, salt 0, d5 b20) reproduces A T8 versus
Dig-only no win by T8 (`dig-bsk-pinned.*`). BSK without and with the cap both win T6,
with units 265,116→188,963. This proves the repaired Brainstorm/fetch setup removes the
old cap's decisive loss on that hand; it does not establish broader quality. In a paired
25-hand ordinary screen (`dig-bsk-qual.*`), BSK and BSKD have identical win turns in all
25 games at both d3 and d5; d5 search units fall from 5,946,513 to 4,470,818. A disjoint
screen (`dig-bsk-heldout.*`) adds 20 hands at seed 81010 and 10 at seed 91008 at both
depths. All 60 additional per-game comparisons also tie in win turn. On the 20-hand set,
search units fall 3,037,118→2,031,092 at d3 and 4,296,507→3,073,523 at d5; on the
10-hand set they fall 2,063,208→1,129,048 and 2,716,726→1,644,370. Thus all 55
ordinary hands per depth tie BSK on win turn, while the cap removes substantial work.
The next check is the standard full-suite-trained PGO cost gate.

The full-suite PGO build on source tree `0a2d7b312c7ab75d0fe1608c08feff0ae0cb4512`
trained on 360 jobs / 9,526 games with six workers. One pooled 300-game gate
(`dig-bsk-cost-gate.*`) measured 25 Donate games per arm and 75 Hinata games at
each depth:

| Depth | Arm | Avg win turn | Search units | CPU ms/game | Donate/Hinata |
|---|---|---:|---:|---:|---:|
| d3 b10 | A | 5.40 | 9,272,754 | 14,647 | 5.40× |
| d3 b10 | BSK | 5.40 | 4,088,889 | 6,626 | 2.44× |
| d3 b10 | BSKD | 5.40 | 3,186,702 | 5,640 | **2.08×** |
| d5 b20 | A | 5.36 | 12,982,331 | 20,001 | 3.83× |
| d5 b20 | BSK | 5.32 | 5,946,513 | 10,324 | 1.98× |
| d5 b20 | BSKD | 5.32 | 4,470,818 | 8,349 | **1.60×** |

Hinata cost 2,712/5,221 CPU ms/game at d3/d5 in this same run. BSKD passes the
3× gate at both searched shapes. BSK itself passes in this PGO build, although
the earlier full-suite PGO build put it at 3.17× d3. The Dig cap gives a larger
margin and does not lose an ordinary win turn against BSK in the 55-hand screens.

A paired Release blind check (`dig-bsk-blind.*`) replayed three salts for each
of the previously troublesome g10, g17, and forced-bottom g4 hands. BSKD lost
no win turn against BSK across the nine salts. It improved g17 salt 2 and g4
salt 1 from no win by T8 to T8; the other seven tied. The old pinned Dig loss
also tied BSK at T6 after the known-top repair. This supports adopting the
combined BSKD rule; the Ponder and Preordain cuts remain unadopted.

The six BSKD switches were then adopted as Donate defaults, with
`MTG_LEGACY_DONATE_SEARCH=1` restoring the old defaults and the individual
`=0` switches still available for isolation (`dig-adopt-*`). A Release build
completed, and the pinned known-top-blind hand confirmed the wiring:
clean default and explicit BSKD both win T6 with 188,963 units and digest
`039287beef8ef09c`; all six explicit off switches and the legacy setting
both win T8 with 3,606,705 units and digest `d7041ad968cc4822`. The
coverage-only rerun reports `missing: []`. The Brainstorm and Dig card notes
now state the autonomous caps and the full human/unpruned menus.

Ponder's two-choice keep/shuffle cut still fixes the order of a kept three-card group. The
user's next-draw observation applies here too: the best *set* of cards to keep can have
multiple useful orders, depending on which card needs to be drawn immediately. The
cantrip-first amendment covers one observed land-versus-cantrip case, but does not prove
that the remaining order choices are interchangeable. A Ponder quality check should
compare the earliest kept draw against the full fan before adopting its cost saving.

### Baseline artifact and suite entry (2026-12-11)

The adopted source tree (`f9bf9c49165b6a1af1ad38459f1e05232c293bf7`)
completed another full-suite PGO+LTO build with six workers (360 training jobs,
9,526 games). `analyze_deck.py` generated the baseline
`decks/Donate/Donate.profile.json` from 1,000 depth-5 card-scoring games at seed
73123. This is a 22-card score profile with the static mulligan policy; it does
not contain a learned keep table or value leaf. The cost-interaction diagnostic
found no same-turn cost interactions, so the base mana aggregate suffices.

The new smoke rows use d0 1,000 games, d3 b10 10 games, d5 b20 40 games, and
a d5 b20 20-game 2HG canary. All four passed and their ground truth was accepted:
8.0790, 5.2000, 5.4000, and 7.0500 average win turns, respectively. The sole
unwon 2HG game shares a digest with the base d5 game 19. A replay showed that
the static mulligan discarded a six-card hand with both combo pieces and kept a
five-card hand with only Dimir Aqueduct; it did not expose a Dig-cap loss. A
future user-initiated keep-table pass can address that mulligan decision.

Static card coverage, card fields, costed-card audit (14/14), viewer wiring
(all ten expected decision types), suite membership, and provider policy pass.
The full runtime verification and regression/overnight ground truth remain.
Repository-wide provider audit flags
pre-existing Landfall and Selesnya Lifegain policy issues outside Donate.

The budget-0 backstop screen ran 16 three-game depth-5 blocks and 12 depth-3
blocks in the 30001–30301 seed range, with a 2,000,000-unit abandon ceiling
and per-game slow logs. Unbudgeted Donate has a pronounced heavy tail: many
blocks abandoned one or more games. The selected regression blocks, d3 s30161
and d5 s30301, completed 3/3 games in 31.6 and 67.4 core-seconds. The disjoint
overnight block s30221 completed 3/3 at both depths in 67.2 and 78.7
core-seconds. Those four rows now cover the unlimited path in both tiers.

### Codex-play payment finding (2026-12-11)

The first four same-type Codex-play games covered seeds 650001–650004. Three
matched or beat the autonomous win turn. Seed 650004 exposed a real payment
gap: on turn five, Illusions of Grandeur's age-one `{2}` upkeep tapped both
Island and Dimir Aqueduct, then discarded the Aqueduct's spare `{B}` at the
upkeep boundary. The human viewer and rollout therefore had no payable
same-turn Donate plan. Tapping Aqueduct alone pays the entire upkeep and
preserves Island for the combo. This is a deterministic mana-allocation error,
not a clairvoyant cantrip line.

Both upkeep executors now use the same narrowly guarded payer. On Donate's
exact `{2}` expiring upkeep, if the ordinary payer taps an untapped painless
Karoo plus a basic land, it trials paying with the Karoo alone and commits
only when that works without tapping another land. The default-on
`MTG_UPKEEP_KAROO_EXACT=0` switch restores the former allocation for A/B.
`test/donate_upkeep_payment_check.py` replays the actual 650004 viewer prefix:
the old allocation offers no Donate on T5, the new allocation offers the
Polluted Delta → Island + Donate plan, and donating Illusions wins on the
opponent's T5 upkeep. It is wired into `test/viewer_checks.sh`.

The old-source discard A/B and interrupted regression processes were stopped
after this discovery. Current-source profile, regression, cost, and remaining
Codex-play checks must use the corrected payer.

A current-source Release combined Donate smoke/regression run used six workers,
11 jobs and 2,241 games. All 724 scenarios passed. The strict viewer sweep
reported 458 ok, 611 repaired, one beaten, and zero play-drift, board
divergence, enumeration gaps or contract failures across 1,070 references;
both suboptimal references remained beaten. The smoke d3/d5/2HG average turns
were unchanged (5.200/5.400/7.050). Depth zero improved 8.079→8.071, with
three faster wins and no slower games. Search had no changed win turns, but
three same-turn line digests moved. The regression entry rows (new, pending
GT) averaged 8.068 d0, 5.533 d3, 5.333/5.317 d5, and 7.033 for 2HG;
the two budget-zero backstops completed 3/3 at d3 and d5. This run used
the pre-fix profile. Regenerate its card scores before accepting GT.
The smoke audit found three searched games with unchanged win turn but a
different line: 2HG gi3 T7 and base gi22 T5 diverged at earlier fetch/land
choices; a longer replay resolved base gi28 T7 as a different land sequence
with the same opening hand, draws, and T7 Donate win.

The corrected-source PGO+LTO build trained on the full suite (365 jobs,
9,642 games, six workers) and stamped source tree
`adbf398069a6cca6b75f2022784430f415ba1d57`. Its pinned-seed 73123
analyzer completed 1,000 d5 card-scoring games on six cores. Thirteen card
score entries changed; `hand_score_threshold` remained `-1e18`. The generated
profile has been updated. The focused seed-650004 viewer replay still passes
with the new profile. The prior Release suite outcomes were diagnostic only;
the refreshed profile was used for the final PGO run and GT acceptance below.

### Corrected-source PGO suite and cost gate (2026-12-12)

The six-worker pooled smoke/regression run covered Donate, Donate2HG, Hinata,
and Hinata2HG together (22 jobs, 4,875 games). All 724 scenarios and the
current-source regression unit target passed. The strict viewer sweep had
1,070 references with zero play drift, board divergence, enumeration gaps, or
contract failures; both suboptimal references were beaten. The smoke audit
found no searched slower or faster game, three same-turn line changes explained
above, and three depth-zero faster wins with no slower game.

Accepted Donate smoke means: d0 8.071, d3 5.200, d5 5.400, 2HG d5 7.050.
Accepted Donate regression means: d0 8.068, d3 5.533, d5 5.333/5.317.
The selected unlimited-budget d3/d5 backstops also completed without abandon.
`test/check_gt_logs.py` found zero stale or missing per-game logs after the
filtered accepts.

The same pooled regression measured Donate's worst searched shape, d5 b20
across both seeds, at 15,350.042 core-ms/game. Hinata's d5 b30 shape was
6,679.930 core-ms/game, so Donate is **2.30× Hinata**, below the 3× gate.
The provisional Donate2HG d5 regression row cost 60,505.367 core-ms/game
(9.06× Hinata). That optional variant is retained as a smoke canary for
donation behavior against a 30-life two-headed team, matching the suite's
smoke-only 2HG policy for most decks; its expensive regression row was removed
before acceptance. The ordinary Donate deck is cost-gated; 2HG is not being
claimed to meet the 3× cost limit.

### Codex-play continuation (2026-12-12)

Seeds 650006–650009 matched the autonomous win turn (T5, T5, T7, T5)
with no legality or state flags. The seed-650008 Preordain line kept a known
Dig Through Time and bottomed Toxic Deluge; a trial that bottomed both cards
failed to find Illusions by T8. This is a concrete case against blanket
"skip useful top cards" pruning.

An exploratory seed-650009 viewer plan queued Brainstorm and Thoughtseize.
The whole-plan `BatchPrepayMainCasts` path tapped mana for both before
Brainstorm's put-back choice; putting Thoughtseize back prevented its cast
but left Watery Grave tapped. The Brainstorm-only plan preserved that mana,
and `MTG_NO_BATCH_PAY=1` reproduced the same preservation on the combined
plan. This is legal early mana activation and a plan-quality hazard for an
optimistic queued cast, not a rules or payment failure. The winning T5 line
used the Brainstorm-only plan. Further tuning is warranted only if this
changes winning lines or becomes a recurrent viewer issue.

### Human Donate target default (2026-12-12)

Seed 650014 exposed a viewer recommendation error: Donate's human permanent
prompt listed every legal target, but its `heuristic_default` was the first
battlefield entry, Watery Grave. A `-1` default reply gave away that land; an
explicit Illusions choice won. Autonomous search uses its own pinned Donate
targets and was unaffected. `ResolveDonate` now keeps the full human menu but
preselects Illusions when present, or our Persecutor first when the opponent
is already at nonpositive life and removing the lock releases a win. An
explicit pinned target retains priority. A focused unit test checks the
default, the lock-breaking case, and the full legal option count. The seed
650014 viewer replay on the rebuilt Release binary offered all six legal
permanents and preselected Illusions (`heuristic_default: 5`). The full unit
target and final PGO suite still need to run before sign-off.

## Codex-play sweep

- commit: `76707e52d` (current PGO/profile; human target-default fix followed the sweep)
- seeds: 650001–650015 (distinct one-game seeds)
- games: 15
- flags: 0 unresolved

The same-type Codex agents played all 15 games through the stateless viewer
protocol and compared against autonomous depth-5, 20-ms-budget search. The
autonomous/Codex win turns were: 650001 5/6, 650002 5/5, 650003 5/5,
650004 5/8 on the old payer and **5/5 after the focused payer repair**,
650005 5/5, 650006 5/5, 650007 5/5, 650008 7/7, 650009 5/5,
650010 5/5, 650011 5/5, 650012 5/5, 650013 5/no win by T8,
650014 6/6, and 650015 6/7. After the 650004 repair, twelve matched the
search and three were slower or unwon; no agent found an earlier win.

The sole hard flag was 650004's upkeep mana allocation, fixed and retested in
`test/donate_upkeep_payment_check.py`. Seed 650013's human kept an opening
hand that the search mulliganed; the other slower lines were human cantrip or
land-sequencing choices. All other observed viewer decisions and state changes
matched the deck's card definitions. The sweep exercised mulligan, bottom,
main phase, tutor, land entry, bounce, target, discard, scry, dig, reorder,
and echo decisions. The Puca exchange prompt was separately forced in the
Stage 5h targeted check above.

### Stage 5c2 leaf tie-break check (2026-12-12)

The fresh eight-block depth-5, budget-20 comparison at seeds 1,200,000–1,900,000
ran 80 paired Donate games (`donate-stage5c2-escalated-core1`). The tie-break
bound on two games (2.5%): seed 1,200,000 game 6 changed T6→T7 with it on,
and seed 1,300,000 game 6 changed T6→T5. The halves and total each have zero
net turns. The script reports `NO SIGN` because fewer than 20 games changed.
Its original suggestion of 41 ten-game blocks double-counted the two arms
in the paired sample size; the corrected estimate is 81 blocks. Both
changed games still win, and this screen supplied no reason to switch the
current default off. Its low binding rate prompted the 81-block screen below.
The sole regressed game's leaf-on unlimited-budget replay (seed 1,200,000,
game 6, depth 5) recovered T5 from its PLAY-settings T7, so it did not
structurally delete that winning line.

The 81-block PGO screen (`donate-stage5c2-81blocks-pgo6`, seeds
11,000,000–19,000,000) completed all 810 paired games on six cores. It changed
21 games (2.593%): half A, 400 pairs, had six slower and three faster games,
net +3 turns; half B, 410 pairs, had six slower and six faster games, net -2.
The overall 12 slower / nine faster games cost +1 turn. The script printed
`OPT OUT` but explicitly requires a 2–4× fresh-seed rerun when the halves
disagree. A disjoint 162-block, 1,620-pair PGO check at seeds
20,000,000–36,100,000 (`donate-stage5c2-162blocks-pgo5`) used five cores.
Its first 810 pairs had seven slower / nine faster games, net -3 turns; its
second 810 pairs had 12 slower / nine faster games, net zero. Overall 37 games
changed (2.284%), 19 slower and 18 faster, net -3 turns. The script's verdict
is KEEP THE DEFAULT (ON), so Donate does not opt out of the no-win leaf
tie-break. A focused unlimited-budget replay of seed 13,700,001, game
index 1 (base T8, leaf loss at PLAY settings) made no output after ten minutes
of one-core search and was stopped; this structural check is inconclusive.
A bounded b2000 replay at the same depth also produced no result before a
120-second wall timeout. Recoverability of this PLAY T8→loss regression is
therefore still inconclusive, not a proved structural deletion; both replay
attempts are separate from the valid paired PLAY quality results.

The current-source `verify_deck.py --no-sweep` precheck passed all 22-card
coverage, Scryfall costs, card-field audit, static viewer surface and ten
viewer decision types, Codex-play record, suite registration, and provider
policy. Its expected sole blocking failure is `regression_tiers`: the Donate
overnight rows have no accepted ground truth yet. Runtime mismatch and viewer
sweep checks were intentionally skipped by `--no-sweep` and remain pending.

### Stage 6a disclosure draft — shipped Donate choices

The authoritative implementation is `DonateProvider` in
`src/ai/DecisionProviders.h` and `src/ai/DecisionProviders.cpp`, selected by
`DetectDecisionProvider` for this list. The table records **active defaults**;
the measured full cast order and main-2-only experiment remain off. Card-model
bracket notes are in the `oracle_text` fields of `src/cards/data/cards.json`.

| Assumption or provider hook | Classification | Effect and possible missed line |
|---|---|---|
| Passive opponent; known library; d5 b20 with lookahead bottoming | Global model | The opponent does not cast or block and does not pay donated Illusions upkeep. Search uses deterministic known-library draws, so headline win turns can favor clairvoyant cantrip lines. |
| `DeckUsesSecondMain` for Persecutor plus breaker | Global phase model | A searched second main is available every turn for the Persecutor attack then Donate/Blood/Deluge line. `MTG_DONATE_M2_ONLY` and `MTG_DONATE_M2_ON_DAMAGE` are off after their measured losses. |
| `RestrictDonateTargets` | Pruning | Searches nonland permanents we control; giving away a land is legal in the human viewer but omitted from autonomous search. It could miss a land-donation line if a future card rewards the control change. |
| `CastsModelledInertCard`, `OffersCastNow` | Pruning | Enables Deluge but offers it only while we control Persecutor; control pruning omits Thoughtseize and Memory Lapse and offers Innocent Blood only with our Persecutor. This can omit self-Thoughtseize as delve fuel or an interaction line if the passive-opponent model changes. |
| `LandPlayOffered`, `ConsiderFetchHold` | Pruning / timing | Preserves a known useful top card by favoring a suitable nonfetch land or holding a fetch crack; cantrips can first change the top. With an untapped blue source and Brainstorm in hand, a nonfetch land drop waits until after Brainstorm. These rules can miss a land-first line if the top-card valuation is wrong. |
| `UpkeepExchangeOrder` | Dominance fold / ordering | Removes a smaller definition-less opponent spawn when a larger one dominates it in power and toughness; puts a lock-breaking Persecutor exchange, then an Illusions exchange, at the front. Other nondominated exchanges remain searched. |
| `HasExtraLethalModel`, `ExtraLethalDamage` | Correctness shortcut | Credits a Donate-on-Illusions plan with projected 20-life loss on the opponent's upkeep so the search does not dismiss its noncombat win; execution checks the actual line. |
| `PutBackRanking`, `PutBackRankingPerCard`, `PutBackSingleCandidate` | Pruning | Brainstorm puts back the bucket-ranked two expendable cards in autonomous search. Alternate put-backs can be missed when that ranking is wrong; human and unpruned play retain the full menu. |
| `LookTakeRanking`, `LookTakeSearchCap` | Pruning | Dig still looks at seven and takes two, but autonomous search keeps only the first two distinct bucket-ranked take pairs. Up to 19 other pairs can be missed; human and unpruned play retain all legal pairs. |
| `EchoInvertRestrictLive`, `EchoInvertOffered` | Pruning | Search pays our Illusions cumulative upkeep when payable, after Puca's exchange has had its chance to move it. Deliberately declining to lose 20 life for a graveyard card is omitted; human/unpruned play can decline. |
| `BpEnumCacheEntryCapOptIn` | Performance bound | Donate uses a 32,768-entry breakpoint enumeration cache. It changes cache pressure, not legal choices. |

The default-off `MTG_DONATE_KEEP_BUCKETS` / `MTG_DONATE_BUCKET_RESTRICT`
leave Ponder, Preordain, and cleanup discard searchable. The default-off full
cast order remains available as `MTG_DONATE_CAST_ORDER=1` for replay. The viewer
surfaces target, echo, sacrifice, exchange, dig, reorder, scry, and discard
choices; the 15-game Codex-play sweep found and repaired the Donate target
default. The later runtime and verifier passes completed, including 2×60
d3/d5 mismatches, a 40-game viewer decision sweep, the 10,806-game overnight
tier, all 4,781 unit tests, and `verify_deck.py --no-sweep`.

The earlier assertion that the user accepted disabling the strict cast order is
withdrawn by the 2026-12-29 correction. Full-order repair and review remain owed.
A fresh current-source PGO 2×2 A/B used two
20-game seeds (81010 and held-out 94010), at d3 b10 and d5 b20, with the
profile's play settings ignored. Main-2-only lost six net turns at d3 and five
at d5 across the 40 pairs per depth. Adding the strict cast order produced the
same net losses, so the order does not repair the phase restriction.

The largest loss, seed 94010 game index 17 (replay seed 94027), was T5→T8 at
d5 b20. The normal search plays Island T1, uses Preordain to find Brainstorm
T2, plays Illusions T4 and Donates T5. Main-2-only plays Swamp T1 and never
finds that cantrip path within its budget. The full-depth trace shows both
arms commit only searched depth 1 on T1; the main-2-only T1 search costs
14,946 units versus 6,255 for normal. Its depth-0 second-main scorer does
enumerate Island (including Island plus Preordain), but scores Island alone
as a T9 forecast and Swamp as T8. At b100 it still searches depth 1 and wins
T8; at b200 it reaches depth 3, selects an Island/Preordain line, and wins T5.
This is a budget and shallow-rollout quality loss, not an absent legal main-2
land or cast action. Main-2-only remains OFF for landing; revisiting it needs
a better low-depth policy or cheaper two-phase search, then a fresh paired gate.
The full cast/ability order stays available for the requested later review.

Card-model simplifications to disclose with the result are the exact Dig note
fragments **"the rest on the bottom in any order" is look order** and
**"instant timing collapsed to our main phase"**. The first can matter only
if play reaches deep bottom cards without a shuffle, which the user expects to
be practically irrelevant in any mode because the deck will not be drawn
through; the second could matter
if opponent-turn information or an instant-speed response becomes relevant.
The current passive opponent has neither. Gitaxian Probe's opponent-hand look
is information-only in this goldfish, and the opponent is treated as one team
in 2HG. Donated Illusions' opponent-upkeep nonpayment is the user's accepted
passive-opponent ruling. The user explicitly approved both Dig simplifications
for this goldfish landing on 2026-12-12: *"Approve both for this landing"*
and *"Those are no issue. In Goldfish this won't practically matter."* The
two `cards.json` notes now record that approval.

### Landing smoke isolation (2026-12-12)

The first full landing smoke exposed same-turn line changes outside Donate.
The new main-one land fold and memo provider lookup now run only for Donate;
post-pass action scans run only when the hand contains a matching card. One
remaining AntiLife 2HG land choice traced to `MTG_NESTED_EXH_PUTBACK` calling
`SearchBudget::Exhausted()` on ordinary plans. That call records a budget bind
and changes memo-store eligibility even when no Brainstorm put-back is present.
Checking that a candidate is an eligible put-back clone before reading the
budget restored the pinned AntiLife game exactly, including its search units.

The targeted six-worker replay then matched the prior `.wins` files byte for
byte for Sea Creatures d0/d3/d5/2HG and AntiLife 2HG. Donate d3 (10 games), d5
(40), and 2HG (20) kept every win turn. Five Donate digests changed on the same
turn: d3 game 4, d5 games 4/16/23, and 2HG game 4. Accepted smoke-binary versus
new-binary traces show legal alternate cantrip, land, and fetch sequencing:
d3 game 4 still Donates on turn 6; d5 games 4 and 23 still Donate on turn 5;
d5 game 16 still exchanges Illusions on turn 6; 2HG game 4 swaps the first two
land drops and wins on turn 7. No target, payment, zone, or timing violation
appeared in these lines. Fresh final-source Donate and Donate2HG smoke runs
reproduced those lines, and their per-game logs were accepted alongside the
Donate regression changes. The full landing smoke remains the release gate.

The final-source six-worker pooled regression cost gate then passed at
**2.33× Hinata**: Donate's worst searched cell cost 13,388.692 core-ms/game
against Hinata's 5,748.407 in the same run, under the 3× limit. Its 13 jobs
covered 2,600 games. The regression audit found no changed win turn and 16
Donate same-turn line changes; the per-game report records each alternate
land, fetch, cantrip, or Dig path. Only Donate regression ground truth was
accepted from this run.

## Viewer cantrip recommendations (2026-12-13, Claude)

USER: *"A lot of the recommendations in Donate games don't make sense for Ponder, Preordain or Brainstorm. You can
see a number of weird recommendations in my references so far."*

- **Cause.** The viewer's default for a Ponder order, a Preordain scry and a Brainstorm put-back was the static
  `DefaultTopDisposition` / `PutBackCandidates[0]`, not a searched answer (the resolution happens inside the spell,
  where the search never values the choice). The Brainstorm second put-back also fell back to the first card in hand
  when the human's first pick took the rule's second card (s6 Donate, s8 Illusions, s10 Flooded Strand).
- **Change** (viewer only, `--search-defaults`, passed by `server.js`; `PLAY_SEARCH_DEFAULTS=0` turns it off): each
  answer is resolved on 8 paired blind samples (seen cards fixed, rest of the library and any shuffle re-randomised)
  and played on by the shipped executor (`RolloutWinTurnFrom`); the static pick stands unless another answer wins by
  paired t >= 2. The frame shows each answer's mean win turn. Autonomous play pays one thread-local bool test per
  draw-spell resolution.
- **Result on the 10 references** (`scripts/cantrip_rec_diag.py`): 47 frames, 5 overridden (s10 T2 Brainstorm second
  = Treasure Cruise; s10 T3 / T5 scry bottom both; s10 T4 Ponder shuffle; s1 T3 scry keep Brainstorm only). The USER's
  pick agrees with the old default in 15 frames, with the new one in 19. 42 frames are ties, where the static rule
  still shows (e.g. "keep Toxic Deluge on top").
- **Validation.** Smoke full on the hooked build ALL PASS 303/303 unchanged; VPC on Hinata/Niv/Cyclone/Worldfire/Donate
  (50 refs) identical per reference on the base and the new binary (20 ok, 30 repaired, both); Donate 10/10 with the
  flag on; `test/search_default_check.py` PASS.
- **Made asynchronous 2026-12-15** (USER, Buyback: *"Why is casting Brainstorm so insanely slow in the viewer?"*):
  the viewer now passes `--search-defaults-defer`, so these frames show the static rule at once and the search's
  answer arrives from `/api/search-default` when it is ready; saves and replays never run it.
  `tools/play/DECISIONS.md`, "Search-backed cantrip defaults are asynchronous".
- **USER ruling 2026-12-15 (VERBATIM), asked "Donate tie fallback: generic rule vs keep buckets?":** *"Is this just
  for the viewer? If so, yes we should use the keep buckets."* Done (branch `donate-tiebuckets`): in HUMAN play only
  (the viewer and claude-play), the static default of a Donate cantrip frame -- the default shown at once and the tie
  fallback of the asynchronous search recommendation -- follows the keep buckets
  (`DonateProvider::HumanLookDefault` / `HumanPutBackRankedFallback`; `tools/play/DECISIONS.md`, "Donate's static
  cantrip defaults are the keep buckets"):
  * Ponder: was the generic keep-iff-any-nonland rule in look order (almost always keep); now keep in bucket order
    iff a looked card fills an open bucket, else shuffle.
  * Preordain: was keep every nonland in look order, bottom lands once 2 are out; now keep the bucket fillers in
    bucket order, bottom the rest.
  * Brainstorm: the top slot was already the buckets (`MTG_DONATE_BRAINSTORM_DISCARD`, default ON: the two most
    expendable back, the less expendable on top since it is drawn next); the second slot, when the human put the
    rule's deeper card on top, was the first card in hand and is now the most expendable card left by that ranking.
  Autonomous play is untouched (`MTG_DONATE_KEEP_BUCKETS` stays OFF and is not read by the human hooks); the
  autonomous form of the same change remains an A/B question, not part of this ruling.
  On the 47 cantrip frames of the 10 references the static default changed in 26; the USER's pick equals the new
  default in 27 frames (old: 15). The search recommendation now agrees with the static pick at all six pinned
  frames of `test/search_default_check.py`, including the three where it used to overrule the generic rule (s10 T4
  Ponder shuffle, s10 T5 scry bottom both, s10 T2 Brainstorm second slot). Validation: 12 Donate games at d5 b20
  (seed 77001) byte-identical to the pre-change binary in per-game win turn, digest and units; Donate unit cases
  19/19; scenarios 789/789; `search_default_check.py` and `viewer_search_default_async_check.py` PASS; VPC 10/10 ok.
