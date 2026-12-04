# Duel S1 handoff (2026-12-04 ~13:40 UTC; FOURTH agent stopping -- code written, nothing buildable until exp2 frees the box)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/duel`, branch `wip/duel-s1`. Spec:
`git show wip/true-1v1-scoping:docs/design/true-1v1-scoping.md`. Plan: `docs/design/duel-s1-plan.md` (READ FIRST).
Results doc (when written): `docs/design/duel-s1-results.md`.

## USER words (verbatim, 2026-12-04)
> "Please try your best to come up with good defaults. I'm not so set on any particular idea at this time. I'm
> treating this more as a prototype with the goal being to model the advantage in real play. Unfortunately you are
> absolutely right that control cards on the gauntlet decks side are undermodeled and this itself might be an issue.
> Possible true 1v1 will be the only real option and we may need to build it sooner rather than later even just to
> determine that."

> On the gauntlet replay's cost: "it sounds unreasonable. We need an approach that is less costly so you can do what
> needs to be done, but just cutting accuracy is not good enough. We need an actual solution."

> "maybe we just need 1v1 rather than this gauntlet approach. In theory we could potentially play 1v1 games instead to
> create the card scores for the control mode."

> "Or potentially the control mode is not workable at all, but it would be nice to have a mode that can work for
> control decks that doesn't require expensive 1v1 games in the mulligan profile."

> "I do think now that we need 1v1, though, even if it is used to tune the other mode it seems to be a necessity."

> "All of this work is experimental and for now I give you clearance to stop whatever you wish until we have
> something good working."

> "For 1v1 we need to be careful about adding lossy heuristics but at the same time try to find ways to get a fully
> accurate result without it being extremely slow. That makes it a bit tricky, but all options are on the table to get
> this working. My original idea a few months back was to train a model to play each deck and then train then against
> each other, but given that haven't even been able to make a goldfish-playing model this might be difficult to
> manage. The problem I have is that the only route we have now is non-clairvoyant play that needs to re-search after
> each opponent interaction, but I'm expecting this to have major performance issues. We'll need to find an option
> that is performant enough (though it won't be fast) while being relatively accurate. This is definitely a tricky
> task."

> "Sure, either way all of the options that are promising should be tried and evaluated. We'll take whatever produces
> the best results and keep looking if none are good enough."

(2026-12-04 ~12:55 UTC, on duel blocks)
> "We should probably search blocks to an extent, but heuristically prune obvious cases."
=> SearchBlocks stays the default; RulePlan is NOT a standing exemption; later, a provider-side block-option prune for
obvious cases (restrict / order only), measured against unpruned SearchBlocks (cost + per-game identity on the exp2
pairs); sound => default on, lossy => numbers to the USER.

(2026-12-04 ~13:00 UTC, AMENDMENT to the ruling above; replaces "no block always stays an option")
> "There are some cases where blocking is obvious and we should prune the no block case as well. That doesn't always
> need to be available. Cases that make it trickier are when you have pumps and such. In those cases no block should
> always be available, but if the opponent has none of those and the block is safe we should do it."
Design default (the coordinator's, to be flagged to the USER): "no block" is pruned only when (a) the block is SAFE
(the blocker survives and nothing of the defender's is lost) and (b) no pump / combat trick can change it: the
defender holds none, and the attacker cannot have one -- judged on PUBLIC information only (the attacker's open mana
against every instant-speed pump / trick / flash in its decklist). Whenever a trick is possible, "no block" stays. A
heuristic (lossy) prune: measured against unpruned SearchBlocks on the exp2 pairs, numbers to the USER.

(2026-12-04 ~12:55 UTC, EE real-play anchor)
> "it should beat most creature decks, except insane ones like Breaching Dragonstorm. I would expect an over 50% winrate
> at least against the decklists we currently have. Probably higher like 60% or so. Its weakness is decks that don't
> need a board beyond lands to win, have significant removal for enchantments or counterspells."
=> compare EE's duel win rate per opponent with it (overall > 50%, ~60% expected; loses to Breaching Dragonstorm and
to boardless / enchantment-removal / counterspell decks). A large miss is a model defect to root-cause, starting with
plan 6.1.

(2026-12-04 ~13:05 UTC, addition to the EE anchor)
> "EE might lose to Cyclone, particularly if it can land Emrakul off the first cycle. However, Force of Vigor seems quite
> good in that matchup as you can respond to the cycle."
=> (a) add Unpredictable Cyclone (cache key `cyclone`) to the follow-up pooled re-run (check its per-game cost first);
(b) S1 cannot cast Force of Vigor in response to the cycle trigger (no mid-turn window): written as plan 6 item 7.

(2026-12-04 ~13:10 UTC, anchor addition + a duel modelling item)
> "Burn might be tough because there is no way to gain life. Those matchups are likely some of the worse ones, but
> should sometimes be winnable by locking down whatever creatures are out. As a side note this is a case where we need
> to let Vexing Devil through as a creature in the mid to late game."
=> (a) anchor: EE vs burn among its worst matchups, sometimes winnable by locking down the creatures; (b) in the DUEL the
Vexing Devil choice belongs to the defender (EE), not the passive model (`VexingDevilOpponentTakesDamage`,
SpellEffects.h, USER-ruled 2026-11-17 for goldfish: take the 4 unless life is low -- leave goldfish unchanged); default
per the USER: early take the 4, mid-to-late let it through as a creature; pick + document a concrete "mid-to-late"
(e.g. EE has a lock piece or an answer to a 4/3 on board, or round >= N) and flag it to the USER; (c) add 1 Drop Burn
and Modern RW Burn (cache keys `onedropburn`, `modernrwburn`) to the follow-up re-run with Cyclone, after a per-game
cost check. (exp2's `burn` = decks/Burn has no Vexing Devil.)

(2026-12-04 ~13:15 UTC, a duel modelling item)
> "Burn is a case where the 'always get shockland' heuristic is often wrong. In that situation you often fetch basics or
> have the land enter tapped if you don't need it this turn."
=> (a) whenever own_death_live is true (the duel), shock pay vs tapped must be a SEARCHED option: prefer a generic
DeckProvider default keyed on own_death_live (`SearchesShockLandPay()`, DecisionProvider.h:5548; Blood Sun opts in,
EnchantedEveningProvider does not, so EE always pays the 2) over an EE-only override; if that changes any goldfish
digest (own_death_live is also armed in goldfish for some decks: fetch/shock decks at life 1, Prevent Damage), scope it
to the duel and say why; (b) in the duel the fetch target must offer a basic as well as Temple Garden
(`FetchLandSearchPickWidth` / `LandSearchFetchPickOrder`, DecisionProvider.h ~4503-4531), and the fetch's own 1 life
must be priced; (c) both only matter when the objective prices EE's life against the opponent's clock: the race
lookahead (plan 7.2) does (burn's attackers hit EE in the lookahead; burn SPELLS do not -- the opponent model never
casts, so vs a creature-light burn hand the life is still under-priced: a known gap). Acceptance test: vs burn, EE at
low life with no need for the second colour this turn fetches a basic or plays Temple Garden tapped. EE runs 4 Temple
Garden, 4 Windswept Heath, 4 Wooded Foothills.

(2026-12-04 ~13:20 UTC, caveat on the EE anchor)
> "One thing I should note, though, is that without a mulligan profile it is somewhat expected that the other decks
> would win out more often. So EE will be punished by its lack of a profile."
=> state the asymmetry (EE has no keep table, most opponents do) next to every anchor comparison; size it with a small
symmetric arm in the re-run: `Bnk` (B with the OPPONENT's keep table detached, `"exh_profile": "none"` in the duel
block, built in BatchRunner, unbuilt) on a few opponents (`--nk-decks`), enough pairs to read a difference above se;
skip it if it more than doubles the re-run's cost (an opponent without its table mulligans with bottoming playouts, like
EE: cheap for the cheap decks) and say so.

Coordinator's asks with that last quote: instrument where the duel's cost goes (re-solves by cause, units / cpu by
cause, duel vs the two goldfish games, caches warm or cold across re-solves); write down LOSSLESS cuts costed from
that data, then model-based options (a two-sided value leaf fitted on duel outcomes as the search's horizon
evaluation), each marked lossy / lossless. Nothing lossy adopted without the USER.

## Done (commits on wip/duel-s1)
* c2a6ce8dc race leaf chump-aware (the failing `no chump at 20` test): both clocks let the defender put one creature
  in front of the biggest blockable attacker each turn; board before life in the tie-break. Duel* 7/7, full unit
  suite 4421/4421 (`scripts/unit_par.sh`, 24 cores).
* c26a4f9ed B resolves its OWN play settings (it inherited A's), B game_index, one-way life (`a_life`/`b_life`:
  `taken`), blocks-off => attacker's lookahead ctrl_block 0, per-side CPU in `[duel]`, `[duel-cost]` line (FRESH /
  LIVE / SKIPPABLE turns, block search), `scripts/duel_compare.py make|report` + `scripts/duel_report.py` +
  `scripts/true1v1_s0.py` (copied from the scoping branch), arm-A unit test (Duel* 8/8).
* Goldfish identity vs the frozen v4 binary (`build/frozen/control-mode/1097c7d98be3/mtg`): 12/12 jobs, 62 games,
  identical digest / avg / units (`build/scratch/duel/identity/{base,new}`).
* Fixtures (`build/scratch/duel/fixture2/run1`): Stompy vs Goblins 10/10, EE vs Stompy 2/18; every game resolves,
  every loser at <= 0 life, blocks searched (95 / 42), destroy + exile messages, two copies of each job in one batch
  identical 20/20 (determinism across worker threads).
* Mini pipeline run (`build/scratch/duel/exp_mini`, 54 duels): report works end to end.

## FOURTH agent (2026-12-04 12:45-13:40 UTC): done, UNBUILT (the reason is below)
Code for the shared mulligan (L1) and the race-aware lookahead (plan 6.1) is WRITTEN and syntax-checked file by file
(`-fsyntax-only` with the Release compile flags: DuelRunner.cpp, DuelChannel.cpp, test_duel.cpp, BatchRunner.cpp --
the last BEFORE the small `exh_profile` edit; GameEngine.cpp / TurnSolver.cpp got a one-line hook each and were not
checked), committed on `wip/duel-s1` as WIP. NOT BUILT: exp2 holds all 24 cores until
~19:30 UTC and the small lane (`scripts/box_lane.sh`) had ~20 jobs queued ahead (a 2-slot `./build.sh` queued at 12:45,
box_lane PID 812414, log `build/scratch/duel/s4/build1.log`, may or may not have run by the time you read this). The
design of both is in `docs/design/duel-s1-plan.md` section 7 (7.1 sharing, 7.2 race lookahead, 7.4 block prune
sketch) and items 7-8 of section 6 (FoV response window, Vexing Devil). What changed:
* `src/duel/DuelRunner.{h,cpp}`: `SideConfig::share_key` + `race`; a process-wide mulligan cache (`MullEntry`,
  `ComputeMulligan` on a FRESH `SideThread`; the side thread always runs the goldfish setup, then takes state + a copy
  of the AIEngine + the digest logger + gamework counters, re-stamps the profile pointers (`AttachProfile`, a copy of
  HandleMulligan's first lines -- keep in lockstep) and clears per-game caches). `[duel-cost] ... mull=computed|shared|own
  la=<calls>/<cands>`. Race: after the mulligan, the side thread installs `duelhook::t_opp_combat =
  &duel::LookaheadOpponentCombat` and `duel::t_lookahead` (unlimited = budget 0; blocks = the side's own mode).
* `src/duel/DuelChannel.{h,cpp}`: `LookaheadOpponentCombat` (untap theirs, attack with everything, our blocks by
  SearchBlocks on a MIRRORED scratch state, map life / deaths (ApplyOwnerOp Destroy) / taps / lifelink back).
* `src/core/DuelHooks.h` (new): the thread-local hook pointer. Called in `GameEngine::RunTurnFrom`'s opponent_turn
  (ONLY when `m_ai.InRolloutForCtrlInject()`, never the real game) and `TurnSolver.cpp` SimulateEndAndStartNextTurn's
  opponent_turn (returns false = we died). Null outside a duel side thread: goldfish must stay byte-identical.
* `src/runner/BatchRunner.cpp`: duel keys `share_mulligan` (default true), `race` / `a_race` / `b_race` (default
  off); `Job::duel_mull_key_a` (canonical spec minus non-play keys, "duel", "ctrl_log_cards"); B's key from its
  resolved deck / profile / setting; `DuelSpec::deck_path`.
* `test/unit/test_duel.cpp`: 2 new cases (lookahead combat on hand-built boards; shared vs computed vs own-thread
  mulligan identity + race smoke). `scripts/duel_compare.py`: arms `R` (race both) and `Ra` (race EE only),
  `--no-solo`, `--no-share` (else duel jobs get `same_seed_inflight: 1`), `load()` reads only the requested decks.
  `scripts/duel_ident.py <runA> <runB>`: per-line identity ([duel] minus cpu, job digests) + CPU saving.
* Removed the force-added `scripts/__pycache__/*.pyc` from the index.

## RUNNING
* exp2 (`build/scratch/duel/exp2`), relaunched 12:39 UTC by the PARENT session, detached: run_pooled.sh PID 810414,
  mtg PID **810418** (binary md5 795b09ea... = `build/frozen/duel/2343bbe4705e/mtg` = the old `build/wt/duel/Release/mtg`
  inode it holds open). DONE marker `build/scratch/duel/exp2/DONE` (batch.out ends `EXIT <rc>`). Heartbeat 24/24 at
  12:54. NOTE: its `--resume` reused **0** games ("REUSED 0 finished game(s)": run1 wrote no partial records), so it
  replays all 6,308 jobs; its batch.err alone holds every [duel] line (no need to concatenate run1's).
* box_lane PID 812414 (my `./build.sh` in the duel worktree, queued). Harmless if it runs: it builds the current tree.

## Measurements so far (exp2 run1, 373 duels at 12:37 UTC, all stompy)
* CPU per duel 32.0 s, of which EE's MULLIGAN (setup, on the goldfish state) 27.3 s = 85%. EE solo game 56.6 s (exp1,
  197 games). Kept hands 16/16 equal to the S0 trace's. Gauntlet per-game cost (control-mode baseline cpu_ms / 40):
  stompy 0.12 s, cyclone 2.9 s, onedropburn 0.09 s, modernrwburn 0.27 s, pd 1.7 s, mill 1.0 s.

## Remaining, in order (each its own step; build only with `./build.sh` in the worktree)
1. Wait for exp2 DONE (`run_in_background` waiter: `while kill -0 810418 2>/dev/null; do sleep 60; done`; never pgrep -f).
   Then the full box is yours under `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock`.
2. Build: `env -C .claude/worktrees/duel ./build.sh` (under BOX.lock, full cores). Fix compile errors (only
   `-fsyntax-only` has run). Then `scripts/unit_par.sh` (or the mtg-test binary) incl. `Duel*` (10 cases now).
3. GOLDFISH identity (the hooks touch GameEngine / TurnSolver): the pooled identity batch as before
   (`build/scratch/duel/identity/{base,new}`, frozen v4 binary `build/frozen/control-mode/1097c7d98be3/mtg`): must be
   identical.
4. SHARED-MULLIGAN identity: manifest `build/scratch/duel/s4/ident/manifest.json` (54 mini duels with
   same_seed_inflight 1 + 13 solo jobs). Run it with the OLD binary (`build/frozen/duel/2343bbe4705e/mtg`) into
   `s4/ident/old`, the new binary into `s4/ident/new`, and the new binary with every duel's `"share_mulligan": false`
   into `s4/ident/noshare`; then `python3 scripts/duel_ident.py s4/ident/old s4/ident/noshare` (must be IDENTICAL: the
   unshared route is the old code) and `... s4/ident/noshare s4/ident/new` (identical by construction unless the
   per-game-cache warmth the bottoming playouts left behind moved a budgeted search: if lines differ, count them and
   report it as the one semantic change; the new route is the cleaner definition, cold caches at turn 1). Report the
   CPU saving (setup cpu, duel side cpu). Run the three in ONE batch? No: different binaries; run them back to back.
5. Race debug: `build/scratch/duel/s4/race72/manifest.json` (EE game 72 vs stompy gi 3, arms B and R, `log: true`): does
   R spend the Wave on the attackers and survive round 4? Read the `[duel-turn]` / `[duel-msg]` lines and the
   `la=` cost; if the lookahead's SearchBlocks in rollouts is too costly, switch rollouts (GameEngine twin, the
   `InRolloutForCtrlInject` branch) to RulePlan on the mirrored state (greedy is allowed beyond the horizon) and say so.
6. exp2 report: `python3 scripts/duel_compare.py report build/scratch/duel/exp2 --json build/scratch/duel/exp2/rep.json`;
   copy `exp2/report.md` to `logs/duel/exp2-report.md` (force-add); fill `docs/design/duel-s1-results.md` (sections:
   (a) cost by side and cause vs solo, (b) control mode's per-pair prediction error per deck, (c) predictability +
   the cheap duel-fitted score, blocks searched vs rule (Brule), cost anatomy (fill MULL_SHARE / LIVE_SHARE / L1_SAVING
   / SKIP_SAVING in `logs/duel/results-cost-section-draft.md`)). ADD: EE's duel win rate per opponent against the USER's
   anchor (overall > 50%, ~60% expected; Breaching Dragonstorm a loss; burn among the worst but sometimes winnable;
   boardless / enchantment-removal / counterspell decks are EE's weakness). A large miss = model defect, root-cause it
   (start with 6.1).
7. Re-run (one pooled batch, full box, under BOX.lock, DETACHED with setsid nohup + PID file; check the heartbeat is
   ~24/24 within 10 min): `python3 scripts/duel_compare.py make build/scratch/duel/exp3 --arms B,R,Ra --no-solo
   --decks stompy,burn,dragons,critter,creature_giving,antilife,mill,spirits,merfolk,giants,elementals,pd,breaching,cyclone,onedropburn,modernrwburn`
   (same sample seed => the same pairs as exp2 for the 13; B on the new binary is the control for R / Ra and for the
   exp2 comparison). Add `--arms B,R,Ra,Bnk --nk-decks stompy,giants,merfolk,critter` (cheap creature decks; check the
   Bnk cost on a few duels first). Then the report, and R vs B vs exp2's B per deck (win share, cost per duel).
8. Then (USER-ruled queue): the shock / fetch choice in the duel (plan 6 item 9), the block-option prune (plan 7.4; measure vs unpruned SearchBlocks on the exp2 pairs, report
   numbers), the Vexing Devil defender-side choice (plan 6 item 8; SpellEffects.h is a global header: one full rebuild),
   the FoV response window (plan 6 item 7; S2-sized), the "die later" tie-break among dying lines (plan 7.2 gap).
9. Commit; push `wip/duel-s1` ONLY.

## The cheap score for mulligan generation (what (c) is meant to produce)
Per candidate EE hand / game g, with NO duel: S_g = mean over the gauntlet decks d of mean over d's cached games of
p(pair), where p is a logistic model on features of EE's SOLO game (its kill round W, which control effects landed and
when, attack power by round, the lock round) and of the cached gauntlet game (K, its board by turn), optionally the
S0 open-loop block replay (W') and control mode's own race_win / K - E margin. Fitted offline on duel outcomes, held
out by EE game. The report prints held-out log loss / Brier / AUC / per-deck bias for each model, and per EE game the
model error net of duel noise with the number of duels per hand a duel estimate would need for the same precision.

## Debug job (superseded by Remaining step 5)
* `build/scratch/duel/dbg1/manifest.json`: EE game 72 vs stompy gi 3 with `log: true`, arm A and B (the closed-loop
  case: control mode credits a round-3 Wave, E = 3; the duel loses on round 4). Was QUEUED in the small lane at
  12:37 (box_lane PID 786813, output `build/scratch/duel/dbg1/batch.{out,err}`); note this ran with the exp1-era
  binary semantics only if it started before the rebuild at ~11:55 -- re-run it if the log looks off.

## Open questions for the USER (nothing waits on them)
* Scoping Q1 (blocks) is ANSWERED (search, prune obvious cases; see the 12:55 / 13:00 rulings).
* Vexing Devil in a duel: the concrete "mid-to-late" definition proposed in plan 6 item 8 (defender lets it through when
  it has a lock piece or an answer to a 4/3 on board, OR round >= 4, OR taking 4 puts it at <= 8 life). Default taken
  until the USER answers; not built yet.
* Block prune: the coordinator's "safe block + no possible trick (public info: attacker's open mana vs instant-speed
  pumps / flash in its decklist)" definition (plan 7.4). Not built yet.
* Race lookahead opponent model: "attacks with everything, never develops" (plan 7.2). Default OFF until R is measured.
