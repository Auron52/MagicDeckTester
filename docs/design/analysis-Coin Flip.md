# Coin Flip analysis ledger

## Landed on the shared branch — 2026-12-13 (Claude)

- Squash of `wip/coin-final-defaults` (bf614134c) onto origin 8513f5506 as `wip/coin-land-claude`:
  5321741fb (engine + deck), fa578a6cb (Hinata defaults back OFF), a92f296d1 (GT accept).
- **`MTG_HINATA_ALL_MAIN2` and `MTG_HINATA_PAYOFF_ORCHARD_PREP` ship OFF.** ALL_MAIN2=1 fails three Hinata
  scenarios on the rebased tree (`hinata_gi22_t4_*` lose the T4 win; `hinata_remand_draws_the_kill` T3 -> T4);
  PREP alone does not. The USER asked for them ON; a root cause and amended rule are owed (see the open question
  in the session report), and the levers remain for that work.
- Validation (one pooled `--both`, Release): unit 344/344 (3,360,439 assertions), 725/725 scenarios, 1073
  references (461 ok, 611 repaired, 0 drift / enum-gap / shuffle-dead), require-beat 2/2. Per-config moves:
  Creature Giving d5 ~+0.4-0.55 turn/game, CG 2HG +0.48, Hinata +0.16 and Stuffy +0.11 summed over their rows --
  the Orchard rules correction attributed at 2026-12-10 11:10 below; every non-Orchard deck neutral or better
  (Clerics, Maze's End, Worldfire, Keep Mana improve). Accepted with that note; `check_gt_logs` 1744/1744.
- Overnight GT for the coinflip rows (and the Orchard decks' overnight moves) is left to the periodic overnight run.

## Admission checkpoint — 2026-12-11 13:31 UTC

The engine is not landed yet. User wants proper shared landing before PRIMARY viewer testing; Coin mulligan/value-leaf artifacts remain excluded. Source3297fa305 includes clean Soulfire fallback continuation4f669dc17, exact prefix fold defaultON689919516 and measured Stuffy bank valuation defaultON3297fa305. Fresh Soulfire production scenario recovers WIN4 from oldWIN5; old legacyWIN4 and all6 exact development replays pass. Regression target289cases/2,712,001assertions and18,262 signatures0mismatch pass on the fix source. Stuffy heldout9,635 improves409 summed turns, training2,610 improves98; main play-depth1,205 worsens5 turns, disclosed. ALL29 searched slower pairs genuinely recover atd8/b0, no unlimited arm loss, strict58physical outcomes/provenancePASS.

Hinata canonical work is now attributed to legal Orchard last-priority timing: same frozen PGO/case/physical WIN5 at1,779,703units OFF versus2,407,752 ON. Other checked canonical case needs2,620,116/2,620,312units. Three motivated provider ordering/own-target probes failed to reduce that cost and are removed, not adopted. A scoped Hinata-only3M backstop exception was asked asynchronously; approval PENDING, production2M guard unchanged. Other quality/cost gates remain required.

Fresh source-matched regression/PGO and complete joint-only Hinata quality revalidation is ACTIVE at PRIMARY hinata-quality-v6, session76630/completion1254, source treede91498a8486ac0f9477a6ca6ae26e0e4d2dec9e, frozen.52jobs/25,732games/12,866pairs; fresh heldout+1M; explicit no-ceiling canonical QUALITY scope16games in both arms, separate from unchanged required production guard. This cannot fill old v5 guard omissions or justify GT. Every searched slower needs genuine d8/b0 audit after fullscore. No joint adoption, final GT, shared landing or viewer server yet. See coin-flip-codex-handoff.md for exact commands, PIDs, timers and remaining gates.


## Input and state

- Deck: `decks/Coin Flip/Coin Flip.cod` (60 cards, no sideboard).
- Stage 1 coverage (2026-12-08): 11 missing card definitions, no fetchland hold review.
- Existing `Gamble`, `Forbidden Orchard`, and `Sulfur Falls` carry bracket notes. Gamble's random discard is seeded and may hit its tutored card; Sulfur Falls uses the shared subtype check. The former Forbidden Orchard approximation created a Spirit on land entry and at turn start, allowing Fiery Gambit to target a creature that did not yet exist. The corrected engine creates Spirits on committed taps, including Reality Spasm tap-ahead; the rebuilt full test suite passed. The Orchard correction changes older regression turns as documented below.
- Two other agents' low-CPU engine jobs were already running. At the start of this analysis they used about four cores total on a 32-core host with 18 GiB available memory; no observed contention. A Release build completed while they ran.
- User direction (2026-12-08): prioritize the Muddle/Recruiter search line for Tavern Scoundrel + Frenetic Efreet + Braingeyser; treat Frenetic + Chance Encounter as a rare backup. Thumb mainly supports Stitch in Time and Fiery Gambit. Key flip outcomes to each physical card's event sequence, independent of turn or other cards' flips.
- The initial per-card research subagents could not access shell/repository tools. Card specifications were independently fetched from Scryfall, and the scoped cost audit passed. A later same-type Codex-play agent completed the external-play sweep; its evidence is recorded below.
- Continuity (2026-12-08): after a premature agent stop, the user required every Codex repository agent to have a timer and backup, then suggested a goal for every Codex agent. `AGENTS.md` now requires all three. The current owner has an active goal for completion and verification, an active-turn 30-minute heartbeat (cell 3613; older cell 3410 also live), and `/root/coin_backup` as a same-type standby with its own goal and timer. The Codex-play child completed its goal and stopped its timer after the sweep. These in-session checks do not prove a wakeup after the conversation ends; the owner must keep working until completion or a documented handoff.
- Current status (2026-12-09 03:39 UTC): All 19 cards have coverage and the scoped Scryfall cost audit passed. The source-fresh Release test suite passed 4,685 cases and 3,776,910 assertions after the rejected cost trial was reverted. The 20-distinct-seed Codex-play sweep is recorded with zero unresolved flags. The search-cost gate remains over its 3× Hinata limit, so no value leaf or regression-suite admission has been accepted. A source-matched PGO build completed. The 1,000-game baseline analyzer is running with two workers after 32, 16, 8, and 4 workers hit RSS caps; no profile has been written yet. Later chronological notes supersede the historical "pending" labels in the early implementation table below.

## Deck plan and observed lines

The primary plan is to find both Tavern Scoundrel and Frenetic Efreet with Imperial Recruiter or Muddle the Mixture, then put Efreet's zero-cost activations on the stack. Every won flip creates two Treasures through Tavern, even when Efreet phases out or is sacrificed as an earlier activation resolves. The engine chooses a stack size from the deterministic flip sequence attached to that *physical Efreet*, reaching the first useful Treasure threshold. It then casts Braingeyser targeting the opponent for the minimal forced-draw count that decks them this turn. Seed 72041 demonstrated a turn-4 win through Recruiter; seed 72008 used Muddle and two separate Efreets for a turn-5 win. These are exact game replays, not a win-rate estimate.

The backup is Frenetic Efreet plus Chance Encounter: ten won flips place ten luck counters, and the next upkeep wins immediately. It won on turns 6 and 7 in seeds 72037 and 72127. Krark's Thumb improves individual flip outcomes and is especially useful with Stitch in Time and Fiery Gambit. Fiery needs a creature target before payment; Forbidden Orchard can create one when tapped, but a Spirit from the spell's own payment arrives too late to target that spell. Three won Fiery flips deal creature and opponent damage, draw nine cards, and untap lands, so it can bridge into the main line. Yusri's five-win free casts and Krark's spell copies are additional routes, exercised in the Codex-play sweep below.

Coin outcomes are indexed by physical card and flip-event number, independent of turn or other cards' flips. A focused interleaving test verified that two Efreets keep separate sequences across turn changes. The search knows its card-specific outcomes, so it can commit a productive stack or spell when that card's next flips support it. This is a deterministic goldfish search convention; the 20 Codex-play probes validate rule behavior and decision surfaces, while the missing baseline profile and regression suite prevent a population-level performance claim.

## Card implementation

| Card | Oracle-verified facts | State |
| --- | --- | --- |
| Shivan Reef | `{T}: {C}` or `{U}/{R}` with 1 self damage on colored mode | Added using existing painland model; Release build and scoped Scryfall audits passed |
| Muddle the Mixture | `{U}{U}`; counter instant/sorcery; transmute `{1}{U}{U}` | Added using existing transmute and hard-counter rider with a new target-type gate; Release build and scoped Scryfall audits passed |
| Imperial Recruiter | `{2}{R}` 1/1 Human Advisor; ETB tutor creature with printed power <= 2 | Added using existing ETB tutor and a new numeric power filter; Release build and scoped Scryfall audits passed |
| Krark's Thumb | `{2}`; replace each flip by two and ignore one | Deterministic replacement implemented; the viewer can retain a loss when both outcomes are present; autonomous play retains a win |
| Stitch in Time | `{1}{U}{R}`; win a flip for an extra turn | Conditional extra turn implemented in executor and rollout; verification pending |
| Krark, the Thumbless | `{1}{R}` 2/2 Goblin Wizard; instant/sorcery cast trigger flip, return or copy | Cast trigger, bounce, and copy implemented; copy target redirection and lockstep verification pending |
| Fiery Gambit | `{2}{R}`; flip until loss or stop; 3 creature damage, 6 opponent damage, draw 9 + untap lands at 1/2/3 wins | Shared flip/rider resolver and searched stop choice implemented; provider keeps payoff milestones; verification pending |
| Chance Encounter | `{2}{R}{R}`; luck counter per won flip; upkeep win at 10 | Counter and upkeep win implemented; verification pending |
| Tavern Scoundrel | `{1}{R}` 1/3 Human Rogue; two Treasures per won flip; `{1},{T},sacrifice another permanent`: flip | Watcher and searched/viewer sacrifice victim implemented; verification pending |
| Frenetic Efreet | `{1}{U}{R}` 2/1 Efreet flying; `{0}` flip, phase out on win or sacrifice on loss | Stacked action and phased-out zone implemented; provider narrows to payoff milestones, viewer offers counts 1–128; verification pending |
| Yusri, Fortune's Flame | `{1}{U}{R}` 2/3 Efreet flying; attack choose 1..5 flips, wins draw, losses deal 2 self damage, five wins allow free hand casts | Attack choice, per-flip effects, free-cast bank and second-main detection implemented; verification pending |

## Verification and convergence

All 19 named deck cards now have definitions; the Scryfall snapshot has been refreshed for all 19. Coverage's trigger-name recognizer was taught the new `coin_win_` and `krark_cast_` parameters. The Release build passed. Stage 3 coverage reports zero missing or partial cards. The deck-scoped cost audit compared all 12 costed cards to Scryfall and passed; the full snapshot field audit checked 1012 cards, with zero hard mismatches and zero unfetched. The viewer static audit has no unclassified params or unmodeled Oracle choice phrase; its runtime sweep is pending. Two baseline profile attempts were stopped after under 100 of 1000 d5 card-score games because search was too slow; no profile exists yet. The Coin Flip provider offers the first physical-card-tape prefix reaching either Braingeyser's live mana need or Chance's remaining luck threshold, while human and unpruned search retain all represented sizes. An already-queued activation past the first only adds nonnegative Treasure/luck in this deck, so the smaller prefixes cannot improve the current board. Fixed-seed profiling identified the post-combat search as a major cost: on seed 1007, full second-main search took 50.3 s and 1.51 million units; the initial restricted gate took 8.5 s and 429 thousand units. That gate delayed two observed wins by one turn, so it now opens for fresh combo pieces, fresh Treasures, or multiple main-1 draws as well as Yusri attack. Crucially, Tavern's triggered Treasures are now marked immediately spendable; the old fresh-hold treatment prevented same-turn Efreet/Tavern/Braingeyser plays. All earlier win-turn comparisons predate this rules fix and must be rerun. Provider routing audit cannot include Coin Flip until its profile exists and currently reports unrelated preexisting heuristic-required red flags for Landfall and Selesnya Lifegain. Suite cost gate, all three regression tiers, mismatch and multi-depth checks, Codex-play sweep, play-viewer runtime surface, and Stage 6 disclosure remain **UN-RUN**. No win-rate or win-turn claims are valid yet.

A third profile attempt used the corrected Treasure rule and restricted second main. It reached only 50/1000 scored games after 2m42s and remained below 100 after seven minutes; individual games exceeded five minutes. It was stopped for a provider-cost experiment. That experiment offered a large Efreet stack only when Braingeyser or a hand tutor was present, and a small stockpile for Stitch/Fiery. It **regressed** fixed seed 1014 game 13 from a turn-6 win (71 s, 1.48m units) to turn 7 (102 s, 1.81m units), so the experiment was reverted. Corrected-rule full second-main search won that seed on turn 6 in 101 s (1.39m units). The established combo seed 1011 game 10 still wins on turn 4 with the immediate-Treasure rule. A fresh baseline profile remains required; the third run did not produce one.

A fourth profile attempt pinned analyzer seed `20261208` and was stopped below 100/1000 after about 15 minutes to investigate its slow tail. Card-score game 33 is reproduced with CLI seed `23261241` (`+3,000,000` scoring offset) and `--game-index 33`: the old provider did not win by the turn-8 limit (142 s alone, 1.78m units), having cast two unsupported Krark's Thumbs and delayed Muddle transmute. A Coin Flip tutor-first plan-order rule, `MTG_COIN_TUTOR_FRONT`, reached the Tavern/Efreet/Braingeyser line and won on turn 8 (212 s, 2.50m units). A separate `MTG_COIN_COMBO_VALUE` card-value boost also won on turn 8 but cost 258 s; it is default OFF. The two together won on turn 8 but cost 271 s. These single-game A/B results support the tutor-first ordering as a play improvement, not as a cost fix.

`perf` on the earlier tutor-first 10-game block attributed 64% of sampled cycles to `TapForCostBacktrackWorker` with large Tavern Treasure boards. `MTG_COIN_TREASURE_SRC_CAP` now offers at most `cost.ManaValue()` plain, spendable Tavern Treasures to a single payment, preserving any explicitly pinned victim. Every later identical one-mana source can substitute for an unused earlier one; no payment can spend more than the cost's mana value. In six completed fixed-seed block games, capped and uncapped tutor-first play had the same win turns; capped slow games 3/2/5 took 82/227/260 s versus 107/291/312 s uncapped. A capped CPU sample put the payer at 14% of sampled cycles. The four longer games in that block were stopped, so this remains a small A/B, not an aggregate win-rate claim. The cap is default ON with `=0` hatch, scoped to Coin Flip's plain free Treasures. The baseline profile, suite gate, and runtime verification are still outstanding.

The pinned full scoring attempt used analyzer seed `20261208`, the committed tutor-first ordering and Treasure cap, and the default 1,000-game depth-5/budget-20 scorer. It was stopped after one hour with fewer than 200 games complete: several individual games exceeded 30 minutes, game 3 took 44.6 minutes, and the process emitted a 15.24 GiB RSS warning against its 19.94 GiB cap. A 15-second CPU sample during this run attributed 15.9% to `TapForCostBacktrackWorker` and 8.7% to `TapForCostSharedOnceImpl`; the payer is still material, though it is no longer the 64% bottleneck seen before the cap. The documented `MTG_ANALYZE_SCALE=10` 200-game floor at depth 3 was then tried with the same pinned seed; the outcome is below. A one-core d3/b5 probe found a known T4 win in 2.6 s, then spent over five minutes on the next game before being stopped. The latter hand contained Forbidden Orchard, Imperial Recruiter, Braingeyser and Fiery Gambit, a real combinatorial line because Orchard gives Gambit a creature target. No observed pressure came from the unrelated background jobs. A static `verify_deck.py --no-sweep --no-network` precheck passes coverage, card-field snapshot, viewer surface, viewer wiring, and provider policy; its only hard failures are the expected missing regression-tier and suite entries. A single known combo seed (`1011`, game index `10`, d5/b20) wins on turn 4 with no `nonconv` or `fd-diverge` flag. Those are interim checks, not a Stage-5 sweep.

The 200-game depth-3/budget-20 attempt was also stopped without a profile: after 85 minutes, approximately 176 games had finished and 24 workers were still occupied by hands exceeding an hour. This is an engine cost blocker, not contention from the other agent. A depth-1/budget-5 single-game probe at seed 1012, game index 1 took 2.95 s with a turn-5 horizon, 28 s with a turn-6 horizon, and over one minute at turn 7. The turn-6 log exposed a real missed line: Muddle found Tavern on turn 5, Efreet minted 54 Treasures in main 2, but Braingeyser waited until turn 6. A prospective Tavern/Efreet provider proposal found a turn-5 win on that seed, but delayed held-out seed 2003/game 1 from turn 5 to 6 at d3/b5. Narrowing the proposal to Braingeyser already in hand restored the held-out result but lost the original turn-6 win by changing an earlier mulligan choice; the proposal was removed. A same-turn nested-win stop saved roughly one-third of one slow game's work (28→19 s at turn 6) but did not clear the full-horizon cost. An exact trial-applied Braingeyser immediate-win shortcut made essentially no full-horizon speed difference (100.5→101.3 s) and was removed.

The direct same-phase fixpoint experiment treated a net increase in Tavern Treasures during a second-main plan as a re-entry trigger in the executor and both search paths. An existing `MTG_M2_FIXPOINT=1` run without that trigger still won seed 1012/game 1 on turn 6. The Treasure trigger alone also retained turn 6: the existing follow-up scan filters to projected damage wins, while Braingeyser wins by drawing out the opponent. Combining the trigger with `MTG_M2_FIX_UNFILTERED=1` found the turn-5 win in 19.7 s at d1/b5 and six-turn horizon. A Braingeyser-only probe reproduced turn 5 in 25.3 s and preserved held-out seed 2003/game 1 on turn 5, but delayed the Fiery Gambit seed 1014/game 13 from turn 6 to 7 at d5/b20. Requiring a live Tavern, Efreet, and held Braingeyser kept that Fiery seed at turn 6 but lost the original gain and delayed the held-out seed. A final event-only trigger (new Treasure plus Braingeyser in hand, without changing the general fixpoint mode) also kept the Fiery seed at turn 6, but left seed 1012 at turn 6 and delayed the held-out seed to turn 6. All variants were removed from the engine; the same-phase line remains a known search gap. No suite cost verdict, profile, or aggregate win-rate claim is available yet.

After restoring the shipped code, the Release build passed again. The static `verify_deck.py --no-sweep --no-network` gate still passes coverage (19/19), snapshot fields (1012), viewer surface/wiring, and provider policy; it fails only the missing regression tiers and suite case. The separate static viewer audit reports no unmodeled choice phrase. Seed 1011/game 10 wins on turn 4 at d1/b5, d3/b10, and d5/b20. Seed 2003/game 1 wins on turn 5 at d1/b5 and d3/b5. The d5 seed 1011 and d3 seed 2003 runs with `MTG_FLAG_NONCONV=1 MTG_FD_ORACLE=1` emitted no mismatch flag. These are a narrow multi-depth sanity check, not the required sweep. The skill's `MTG_FULL_DEPTH=1` setting is obsolete: the current binary warns that it does not read that flag; the fidelity oracle itself remains available.


## Active continuation (2026-12-08)

The Forbidden Orchard correction is in progress. The shared mana payer compares untapped Orchard copies before a payment with committed taps afterward and creates one opponent Spirit per tap. Manual pre-taps and the combo-route direct tap create the same trigger; ordinary land entry, searched-land entry, put-land effects, and turn start no longer do. Fiery Gambit's search gate requires a creature present before casting, and its rollout pins the creature target before payment, so the Spirit made by an Orchard paying that spell cannot be its target. The real executor already chooses targets before paying. A focused payer unit checks first tap, failed payment, and later retap; it passed all 9 assertions after the final rollout-target edit. The final rebuilt focused regression binary passed 124 cases and 2,703,347 assertions after removal of the remaining searched-land and put-land entry spawns. Seed 1011/game 10 at d1/b5 still wins on turn 4, and the Fiery seed 1014/game 13 at d5/b20 still wins on turn 6, with no oracle mismatch. Seed 2003/game 1 at d3/b5 moved from turn 5 to turn 6: its turn-4 search now Gambles for a Mountain and transmutes Muddle for Tavern, then casts Efreet on turn 5; the previous line cast Efreet before Gambling for Tavern and won on turn 5. This is search-order churn in a game whose first four turns did not use Orchard, not a demonstrated rules mismatch. `MTG_COIN_TUTOR_FRONT=0` recovers that seed to turn 5 but moves the Fiery seed from turn 6 to turn 7, so the default remains on. `MTG_COIN_COMBO_VALUE=1` did not finish the held-out d3/b5 game within 120 seconds, so it is not a viable cost fix. The static `verify_deck.py --no-sweep --no-network` gate still passes 19/19 coverage, 1012 field snapshots, viewer wiring, and provider policy; only the absent regression tiers and suite case fail. The Release rebuild passed. The full smoke regression is running (session 48641); its per-game audit still needs review. Other agents own `test/ref_bench.json`, `build.lock`, and `run4.pid`.

The full smoke completed in 507 seconds: 263 rows passed and 12 changed rows failed, all in Forbidden Orchard decks (Stuffy Doll, Hinata, Creature Giving). All three decks were slower on net after the rules correction, so no ground truth was accepted. The audit lists 68 searched slower games. Inspection found a missing *legal search action*: the AI could pay with Orchard but could not tap it deliberately for a Spirit when no spell needed its mana. The follow-up offers each legal mana face of an untapped Orchard as a searched `BankManaTap` action, resolves it through the same `ApplyEnginePreTap` route as the viewer, and logs the Spirit. Search must retain the distinct mana colours; choosing one in the generic enumerator would be an illegal narrowing under the deck-analysis skill. Coin Flip's restricted second main now opens when a new opponent creature is created and Fiery Gambit is in hand, allowing the spell to target that creature in the next decision window. This option does not restore the illegal automatic entry/turn-start Spirit. The final Release rebuild passed; the focused Orchard test passed 13 assertions, and the full focused regression binary passed 124 cases / 2,703,350 assertions. The static `verify_deck.py --no-sweep --no-network` gate again passed coverage 19/19, 1012 card fields, viewer surface/wiring, and provider policy; it failed only missing regression tiers and suite registration. An affected-deck smoke rerun is now running (session 46403). Reference safety scan passed across 176 checkouts/worktrees; all untracked or modified references are on origin or the autosave branch.

During that rerun, the new optional tap improved Stuffy d3 from 4.68 to 4.56 turns and Creature Giving d3 from 4.70 to 4.66, but Hinata d3 worsened from 5.50 to 5.72 with its extra colour branches. Hinata's provider now prunes the optional Orchard `BankManaTap` from autonomous searched play; the viewer and unpruned audit retain every legal tap. This is a deck-specific heuristic, and a new Release build with `MTG_BUILD_JOBS=3` is running (session 42333) to avoid memory pressure during the simultaneous smoke batch. The known Coin Flip seed 1011/game 10 still wins T4 at d1/b5. The Fiery seed 1014/game 13 still wins T6 at d5/b20 with `MTG_FLAG_NONCONV=1 MTG_FD_ORACLE=1` and no mismatch flag. The first smoke run and this ongoing affected-deck run remain unaccepted.

A focused unit compares 12 flips of one physical Frenetic Efreet against a separate copy of the same game while interleaving 12 flips from another physical Efreet and advancing the turn. The rebuilt test passed 39 assertions, directly checking the per-card tape requirement. The full rebuilt unit binary passed 125 cases / 2,703,389 assertions.

The affected-deck smoke using the pre-Hinata-filter binary was interrupted after its batch completed and its audit began: 9 changed rows and 57 searched slower games were reported, but that run is obsolete because its Hinata d0/d3 rows incurred optional Orchard tap branches. No ground truth was accepted. The Release rebuild with Hinata's provider filter completed, and a fresh affected-deck smoke began at 20:34 UTC (shell session 10857, output `/tmp/coin_orchard_smoke_current.log`). Its batch and per-game audit are pending. The obsolete run's partial values are diagnostic only.

The fresh smoke finished in 102 seconds: nine changed rows remain, all in the three Orchard decks. The searched audit found 48 slower games. The required higher-budget classifier completed (`/tmp/coin_orchard_classify_current.log`): **31 persist** at 4x/16x budget and **17 recover**. The legacy `logs/snapshots/smoke-baseline` binary dates to November 15, while the committed Stuffy GT was updated November 30, so `test/explain_game.py` with that default binary is **not** a trustworthy old-versus-current trace for these rows (for example, it calls Stuffy gi5 an old loss when the committed GT says turn 4). Do not accept the GT or cite that trace as the old line. The persistent slower games need rules/search attribution; the old baseline created illegal free Spirits on Orchard entry and turn start, which likely explains some, but this has not been proved for all 31.

Stage 4 baseline analyzer restarted with a fixed seed at 20:36 UTC: `MTG_RSS_CAP_GB=12 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic`, shell session 88128, analyzer PID 1132675, stderr `/tmp/coin_analyze_current.log`, JSON `/tmp/coin_analyze_current.json`. The cost diagnostic is deferred until after a profile exists. A 12 GiB RSS cap leaves memory for other agents; the fixed recipe is still 1000 card-scoring games and may take hours. Continue monitoring and then run the cost diagnostic and Stage 5 gates.

Commit `13541a4e2` contains the Orchard correction, legal optional tap action, Hinata provider filter, per-card tape test, and this ledger. The only remaining dirty paths at commit time were another agent's `test/ref_bench.json`, `build.lock`, and `run4.pid`; do not stage or overwrite them. The analyzer completion waiter is shell session 98800 keyed to PID 1132675; 30-minute and two-hour timer cells 1723 and 1621 were still live at 20:36 UTC. `/root/coin_backup` acknowledged the current run and remains standby, without edits or duplicate runs.

Attribution hypothesis for the persistent Orchard rows: Stuffy Doll loses cheap Blasphemous Act casts when the former free entry/turn-start Spirits no longer inflate creature count; Creature Giving loses early opponent creature count for Defense of the Heart when Orchard is not actually tapped; Hinata loses potential targets for its targeted-spell discount. These are expected consequences of the Oracle correction, but the precise old lines cannot be read from the stale snapshot binary, so acceptance still needs either a matching old binary or a complete per-game causal audit. The current Stuffy gi6 trace has one Orchard played on turn 1 and wins on turn 4; the GT says turn 3, while the stale old binary itself loses on turn 7, confirming that binary is unsuitable as a baseline. A current-binary replay of all 31 persistent games (`/tmp/coin_orchard_persistent_audit.txt`) found Orchard played in 26. The five without a current Orchard are all Creature Giving, where earlier Orchard tutor/fetch decisions may have changed; matching-old-binary review remains necessary for these five.

An isolated worktree `/tmp/mdt-coin-gt-baseline` was checked out at `3fed42817`, the November 30 commit that last updated Stuffy's committed GT. The Stuffy, Creature Giving, and Hinata decklists and profiles are unchanged between that commit and current HEAD. A two-job Release build is running there (shell session 3130, `/tmp/coin_gt_build.log`), independently from the current analyzer. Once built, first verify that its single-game scores match the committed GT before using its play traces; it may be unsuitable for earlier Creature Giving/Hinata GT if intervening engine changes affected them.

The first fixed-seed analyzer process (PID 1132675) hit its 12 GiB RSS watchdog after roughly 17 minutes, with 50/1000 card-score games completed and 76 dispatched at its earlier warning; the script exited 1 and wrote no profile. It used all 32 cores. A clean restart at the same seed and recipe is running with **16 affinity cores** and an 8 GiB cache budget under the same 12 GiB RSS cap: `taskset -c 0-15 env MTG_MEM_BUDGET_MB=8192 MTG_RSS_CAP_GB=12 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic`. Shell session 54060, analyzer PID 1136685, stderr `/tmp/coin_analyze_16core.log`, JSON `/tmp/coin_analyze_16core.json`, completion waiter session 16806. Monitor RSS and throughput; if it caps again, inspect the watchdog report and reduce workers/cache further. The original 32-core log remains at `/tmp/coin_analyze_current.log` for diagnostics.

The isolated `3fed42817` Release build completed. Its `mtg` binary, with the matching historical cards.json selected through a `.meta` file, reproduced the committed old win turns for **all 31** persistent searched smoke games; exact old/new explanations are in `/tmp/coin_orchard_persistent_exact_old.txt`. Sixteen Stuffy cases and two Creature Giving cases kept identical opening hands and draws, so they are real line changes. Stuffy's older turns repeatedly cast Blasphemous Act one turn sooner with Orchard-created extra Spirits (for example, gi6 old T3 vs corrected T4); Creature Giving gi6 and gi125 formerly reached earlier Defense of the Heart lines. Eleven other Creature Giving cases and both Hinata cases changed fetch/shuffle decisions and subsequently drew different physical cards. The five persistent games without an Orchard on the current actual line are all among those Creature Giving search divergences; old gi0 played Orchard after its different T2 tutor path, while the others changed Crop Rotation or tutor decisions before the divergent draw. The 17 other searched slower games recovered at 4x/16x budget, so they are budget churn. No ground truth has been accepted yet; the d0 effects and net tier delta still need final review before acceptance.

The d0 slower-game audit is now complete as exact old/new replays (`/tmp/coin_orchard_d0_exact_old.txt`), with **zero** recorded-score mismatches against GT/current wins. Stuffy has 150 slower d0 games (146 same draws, 4 divergent); Hinata 47 (29 same, 18 divergent); Creature Giving 79 (66 same, 13 divergent). Every Stuffy and Hinata d0 slower trace displays Forbidden Orchard; nine Creature Giving traces do not display it as a land play but all nine cast Crop Rotation, which can change Orchard selection and subsequent draws under the corrected rules. Smoke loss-penalized averages moved Stuffy d0/d3/d5 5.787/4.460/4.500 → 5.975/4.560/4.620, Hinata 6.738/5.480/5.400 → 6.778/5.500/5.410, and Creature Giving 5.498/4.580/4.620 → 5.595/4.660/4.747. These are material slowdowns from eliminating the illegal free-Spirit approximation; the corrected rules remain the intended implementation.

The final provenance check found no affected-deck decklist/profile changes since the matching old GT commit and no unresolved old-score mismatch. The three affected decks' **smoke** rows were accepted under a deck-filtered `--accept-with-regressions` note on 2026-12-08; `test/check_gt_logs.py` reports 1607 consistent logs, zero stale/missing. This did not touch other decks' GT. The accept script refreshed six `test/job_cost.tsv` measurements while the 16-core Coin analyzer and two mismatch probes were competing for CPU; those contaminated timings were restored to their prior scheduling values rather than committed. Regression-tier Orchard GT still needs its own run/audit; the overnight tier is left for the periodic pooled run under the regression-testing policy.

The 16-core analyzer was stopped below 100/1000 card-score games after its observed throughput and a direct suite-cost probe showed the deck far beyond the new-deck admission limit; it produced no profile. A single-worker depth-5/budget-20 Coin Flip game (`--seed 3003 --game-index 0`) took 133.29 seconds and 1,162,570 units, versus 1.21 seconds for the matching Hinata probe. This is roughly 110 times Hinata's wall cost, far above the required ≤3x. `perf` attributed about 44% of Coin samples to the backtracking and shared mana payers, with additional source-bound helpers. A default-off experiment placing Tavern Treasures first in payer candidate order made the same Coin game slower (140.37 seconds, 1,164,979 units) with the same turn-5 win; its source change was reverted. The next work is to isolate repeated payment queries and branching before restarting a 1,000-game profile. Two 10-game depth-3/depth-5 mismatch probes remain in progress, with no mismatch reported in their completed games as of 21:24 UTC. A single-game payer/branch diagnostic is running separately.

That diagnostic finished on seed 3003/game 0 (`/tmp/coin_cost_diag.err`). The one game made 4,220 plan-enumeration calls, 165,332,811 odometer positions, about 1,990,123 final base plans, and another 10,777,257 post-dedup tutor-target variants. Braingeyser drove the largest option group in roughly 107 million odometer positions; Fiery Gambit was next. Payment work is largely the consequence of this breadth: 7,078,413 shared-payer questions, 98.3% solved by its greedy path, 49,009 top-level backtracker entries averaging only 4.1 nodes. The per-plan batch prepay ran 1,168,634 times. This supports reducing search breadth before changing the payer again.

An A/B-flagged Coin tutor rule (`MTG_COIN_TUTOR_PIECES`, default on in an uncommitted experiment) now offers missing Tavern/Efreet/Braingeyser targets and a conditional Thumb for live Stitch/Fiery, with a fallback when no piece is missing; human play and unpruned tutor audit still see the full legal menu. Seed 1011/game 10 remains a turn-4 win at d1/b5. Paired d5 seed 1014/game 13 stayed turn 6 and fell from 1.62m to 1.11m units with the rule, but seed 3003/game 0's tutor-only arm was still running after four minutes versus 130 seconds with it off, so that rule is **not accepted** yet. A generic group-cap A/B found cap 4 delayed seed 1014 from turn 6 to turn 7 and raised seed 3003 to 2.12m units; cap 4 is rejected. Cap 8 with the tutor rule retained turn 5/6 on these two seeds at 231k/858k units; cap 8 with the tutor rule off retained the wins at 947k/1.23m units. A ten-game cap-8+tutor-on depth-5 run and seed-2003 depth-3 check are in progress. No profile or suite rows exist yet.

**Correction at 21:44 UTC:** the initial experimental tutor filter also reduced **Gamble** to one target, because its fallback path applied to tutors without Muddle's exact mana value or Recruiter's power ceiling. All speed and win-turn comparisons in the preceding paragraph with the tutor flag on are therefore confounded; they do not establish a benefit for Muddle/Recruiter pruning. The ten-game cap-8+tutor-on run was stopped after three completed games, and the two older Stage 5 probes were stopped because their loaded binary predates the current experiment. Source now guards the filter so only Muddle the Mixture and Imperial Recruiter can be narrowed; Gamble retains its full target list. A new Release build is in progress (shell session 75902, `/tmp/coin_group8_build.log`), and must be followed by an incremental rebuild because the guard was edited after compilation started. Then rerun paired fixed-seed A/B checks with and without the corrected filter, keeping cap 8 constant. No result from the broad filter is accepted. `/root/coin_backup` acknowledged the correction and remains standby; timer cells 1723 and 1621 remain armed. Another agent owns `test/ref_bench.json`, `build.lock`, and `run4.pid`.

The corrected Release build and incremental build completed; source and object timestamps confirm the guard was compiled. With cap 8 held constant, paired single-worker checks of `MTG_COIN_TUTOR_PIECES=0/1` gave seed 3003/game 0 d5/b20 turn 5 both ways, **947,050→230,968 units** and 79.15→47.98 s; seed 1014/game 13 d5/b20 turn 6 both ways, **1,233,184→858,427 units** and 69.80→40.10 s; seed 2003/game 1 d3/b10 turn 7→5, **945,126→under the slow-game reporting threshold** and 174.86→5.72 s. The filter does not touch Gamble and is accepted with the cap-8 group setting in commit `d4fcee200`. The old broad-filter results remain invalid; these paired corrected results replace them. Static viewer/coverage/field audit passed, while `verify_deck --no-sweep` still fails only the expected absent regression tiers/suite rows. A corrected 10-game d5/b20 sample is running (PID 1153049, shell session 54409, `/tmp/coin_corrected_10.err`, completion waiter cell 2486); a fresh 16-core 1000-card-score analyzer is running (PID 1153381, shell session 46835, stdout `/tmp/coin_analyze_cap8_corrected.json`, stderr `/tmp/coin_analyze_cap8_corrected.log`, completion waiter cell 2495). Its exact command is `taskset -c 0-15 env MTG_MEM_BUDGET_MB=8192 MTG_RSS_CAP_GB=12 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic`. The new cost gate, profile, mismatch sweep, regression tiers, and runtime viewer/Codex-play gates remain pending. The backup agent is standby; other-agent files remain `test/ref_bench.json`, `build.lock`, `run4.pid`.

The corrected analyzer was stopped after its first wave still took multi-minute card-score games (slow gi 6 at 177 s); a subsequent source experiment would have invalidated its profile anyway. It wrote no profile. A 10-game d5/b20 sample of the committed rule exposed seed 3004/game 1 at 358 s/2.34m units, seed 3007/game 4 at 362 s/2.75m units (unwon), and seed 3008/game 5 at 180 s/1.35m units; the sample continues. A lower global plan-space cap of 32,768 preserved the three checked wins but slowed seed 3003 from 48 to 99 s/231k→462k units and seed 1014 from 40 to 64 s, so it was rejected. A default-off experimental suppression of Tavern's paid flip after sufficient lethal-Braingeyser mana was also rejected: on seed 3003 it retained turn 5 but rose from 231k to 1.74m units and 48→119 s; seed 2003 slipped from turn 5 to turn 6; seed 1014 improved turn 6→5 but rose from 858k to 1.18m units. The two slower experiment probes were stopped, and its source change was restored to commit `d4fcee200`. The Release binary must be rebuilt from this restored source before another analyzer or verification run. The remaining cost problem is broader search enumeration, especially Tavern-related option groups on large boards; no final profile, suite admission, or cost pass exists.

A second default-off experiment removed Tavern's paid-flip action when Frenetic Efreet was live, since its free flip stack can trigger the same Treasure/luck watchers. That is not exact dominance under the per-card flip tapes, and the A/B confirmed harm: seed 2003 slipped turn 5→6; seed 3003 retained turn 5 but rose 231k→1.04m units and 48→107 s. Seed 1014 improved turn 6→5 but rose 858k→1.18m units and 40→60 s. The seed-3004 probe was stopped after these regressions, and the experiment was restored from HEAD. Its compiled Release binary is now stale against source and must be rebuilt before further engine runs. The 10-game committed baseline remains in progress under PID 1153049. The backup agent remains standby. These results show why the remaining Tavern option space cannot be removed with a simple payoff or Efreet-presence gate.

The restored committed Release build completed, and a baseline diagnostic of the slow seed 3004/game 1 is running with `MTG_TAP_STATS=1 MTG_BRANCH_STATS=1` (PID 1157950, shell session 84436, `/tmp/coin_slow_3004_diag.err`, completion waiter cell 2586). While auditing rules, a separate correctness gap was found: Reality Spasm has used a literal untap by default since September, but `FloatSourceTapCommitted`, the shared helper for ritual tap-ahead, Karoo pre-tap, and untap-ability pre-tap, omitted Forbidden Orchard's on-tap Spirit trigger. The live Scryfall Oracle text for both cards was rechecked. Source now creates the Spirit for every committed tap via that helper, and `TapAheadUndo` defers the trigger until the attempted spell payment commits; failed casts discard it. The Orchard and Reality Spasm bracket notes were corrected, and a focused unit test covers committed and rolled-back ritual taps. Build of `mtg`, `mtg-analyze`, and `mtg-test` is running (PID 1158934, shell session 55503, `/tmp/coin_orchard_tapahead_build.log`, completion waiter cell 2626). The old loaded 10-game sample and diagnostic do not include this rules fix, so their performance numbers remain baseline diagnostics only. Once built, run the focused test, full unit if practical, and Orchard/Hinata regression audit before accepting any new ground truth. The profile still does not exist.

The old-binary seed 3004/game 1 diagnostic completed at 300.18 s, turn-6 win, 2,337,478 units, 5.83 million enumerator odometer positions and 1.43 million scored plans. Tavern Scoundrel led 2.92 million odometer positions; Forbidden Orchard led 1.15 million. Mana payer reported 1.59 million top-level entries and 4.76 million backtrack nodes, with 1.04 million memo-disabled entries. It is a search-space cost, not just an isolated slow payment. The 10-game old-binary sample was stopped after 26 minutes: six completed games had slow reports (40, 44, 358, 362, 180, and 92 s); one remaining worker was still consuming a full CPU core on a pathological game. It yielded no aggregate result and must not be treated as one. The CPU was released for the shared-header rebuild. The diagnostic and sample predate the Orchard tap-ahead correctness fix.

At 22:28 UTC, the shared-header build was still progressing through the full `mtg-test` target without errors (over 210/416 Ninja steps); `mtg` and `mtg-analyze` have linked. The rebuilt `mtg` retained the established seed 1011/game 10 depth-5 turn-4 win. Static `verify_deck.py --no-sweep --no-network` again passed coverage 19/19, card fields 1012, viewer surface/wiring and provider policy; its failures are the expected absent Coin Flip regression tiers and suite rows. The completion waiter is cell 2712 for PID 1158934. The two-hour status timer fired, was checked, and was rearmed as cell 2729; the 30-minute owner timer cell 1723 remains armed. A read-only backup review rejected broad Orchard BankManaTap suppression: its mana can be banked before Fiery Gambit's three-win land untap or before Tavern sacrifices that Orchard. Its W/B/G/C pre-tap faces are dominated by U/R for this exact deck, and identical same-name plain lands may be foldable Tavern victims. Those are candidate provider-only A/B levers after the focused correctness test, not accepted results.

The Orchard shared-header build completed. Its focused rollback/commit test passed (12 assertions). The relevant Coin Flip/Orchard/Braingeyser four-case selection passed 85 assertions after an older Accomplished Alchemist test was corrected: Braingeyser now legally targets the opponent, so a deck with it must deal that opponent a library. The new binary retained seed 3003/game 0 at turn 5 (628,392 units) and reached turn 5 on seed 1014/game 13 (1,183,879 units), while the saved pre-fix executable reproduced the old turn-6/858,427-unit result. Those are binary comparisons under a timed budget, not proof that the Orchard trigger itself improved play. Two provider folds are now in the worktree under separate default-on switches: `MTG_COIN_ORCHARD_FACE2` keeps U/R BankManaTap faces and `MTG_COIN_TAVERN_LAND_FOLD` groups otherwise identical Mountain, Island, Steam Vents, and Sulfur Falls sacrifice victims. Orchard and Shivan Reef remain distinct victims. Both folds preserve human and unpruned menus. Rebuild of `mtg`/`mtg-analyze` is running (PID 1166238, shell session 47592, `/tmp/coin_provider_folds_build.log`, completion waiter cell 2785). They are **unverified candidates**: run per-switch paired fixed-seed A/B before accepting. The full `mtg-test` target must be rebuilt again after this provider-header change before final unit verification.

**22:47 UTC correction:** the provider-fold build completed and an eight-run same-binary, single-core-per-run 2×2 switch matrix (`/tmp/coin_fold_matrix.py`, summary `/tmp/coin_fold_matrix.summary`) finished. On seed 3003/game 0 d5/b20, both switches off won turn 5 at 628,392 units/124.7 s; land fold alone won turn 5 at 632,728 units/123.9 s; Orchard face fold alone won turn 5 at **1,401,476 units/164.1 s**; both on won turn 5 at 1,405,341 units/162.7 s. On seed 1014/game 13, all four won turn 5; off/off was 1,183,879 units/66.3 s, land fold alone identical units/68.1 s, face fold alone 1,171,527 units/65.5 s, both on 1,171,526 units/64.0 s. The face fold strongly regressed seed 3003 search cost despite preserving the win; land fold showed no useful gain. **Both experiments are rejected and their source edits have been restored from HEAD.** The compiled `mtg`/`mtg-analyze` binaries currently contain the rejected experiment and must be rebuilt before further accepted measurements. The `mtg-test` binary still contains the previously accepted Orchard fix and Braingeyser test update; rebuild it for final source freshness.

**22:50 UTC:** Global solve-group caps 6 and 7 were checked with both rejected provider folds OFF in the saved experiment binary (`/tmp/coin_cap67.summary`). Both delayed seed 3003/game 0 d5/b20 from turn 5 at cap 8 to turn 6; cap 6 used 1,184,263 units and cap 7 used 590,537. Seed 1014/game 13 remained turn 5, using 663,016 and 1,026,480 units respectively. These narrower caps are rejected for the observed win delay. The restored-source full `mtg`/`mtg-analyze`/`mtg-test` build is running (PID 1168058, shell session 4758, completion waiter cell 2820, `/tmp/coin_restored_build.log`). A read-only backup review found the payable-mana cache gates on at most 64 mana sources despite an observed maximum of 102 in the slow seed 3004/game 1 diagnostic; 83.6% of its backtrack nodes were classified `skipped-shape`. Widening only that cache's source-ordinal pre-tapped bitset to 128 is a candidate exact optimization. It is not yet implemented or verified.

**22:55 UTC update:** The restored build was deliberately interrupted after `mtg`/`mtg-analyze` linked and 66 test object files compiled, so a focused cache source edit could be built first. `/root/coin_backup` drafted a read-only patch and audited the cache index path; the owner applied it to `src/core/SpellEffects.cpp`. It widens the payable-cache pre-tapped source snapshot to two 64-bit words, and `MTG_MANA_CACHE_SRC128=0` restores the old 64-source gate for A/B. The separate failure memo and source-reservation bitmasks retain their own gates. `mtg` and `mtg-analyze` were rebuilt successfully from this source at 22:54. A same-binary six-run A/B on seeds 3004/game 1, 3003/game 0, and 1014/game 13 is running as Python PID 1170387, session 63761, completion waiter cell 2867, summary `/tmp/coin_cache128_ab.summary`; all use depth 5/budget 20 and log `MTG_TAP_STATS`. An independent cache soundness run on the slow 3004/game 1 with `MTG_MANA_CACHE_VERIFY=1` and `MTG_MANA_CACHE_VERIFY_TAPS=1` is running in session 90118, waiter cell 2876, logs `/tmp/coin_cache128_verify.{out,err}`. The remaining `mtg-test` build resumed in session 93552, waiter cell 2869, log `/tmp/coin_cache128_testbuild.log`. This cache edit is **UNVERIFIED** and uncommitted pending win-turn, work-unit, and replay comparisons. Other-agent files remain `test/ref_bench.json`, `build.lock`, and `run4.pid`.

**23:00 UTC update:** The first six-run cache A/B completed (`/tmp/coin_cache128_ab.summary`). Source-128 OFF/ON preserved seed 3004/game 1 turn 6 and 2,337,478 search units, seed 3003/game 0 turn 5 and 628,392 units, and seed 1014/game 13 turn 5 and 1,183,879 units. On the slow 3004 case, cache skips fell 281,155→0 and payer backtrack nodes 4,755,461→874,686, but logged runtime improved only 323.49→318.93 s (1.4%). The two shorter cases were effectively unchanged in runtime. A second four-run A/B on long-tail seeds 3007/game 4 and 3008/game 5 is running (session 48653, waiter cell 2911, `/tmp/coin_cache128_tail_ab.summary`). Both source-64 and source-128 verifier runs initially printed identical board differences at turn 5. `/root/coin_backup` traced them to a diagnostic comparison-point error: the verifier's fresh copy had not yet sacrificed pay-sac Treasures, while the real hit path had. The owner patched `McVerifyHit` to settle the fresh copy before board comparison; this diagnostic fix is **not yet in the running binaries** and requires another build and rerun. The two old-binary verifier runs remain active in sessions 90118 and 50245; their final verdict/pool mismatch counts may still be useful, but their board-difference lines are invalid. The `mtg-test` build continues in session 93552. The 128-source optimization remains uncommitted pending verification and cost decision.

**23:06 UTC update:** The second long-tail A/B completed. On seed 3008/game 5, both settings won turn 5 at 1,352,734 search units; widening the cache reduced payer nodes 1,462,407→1,263,398 and wall 206.697→194.028 s. On seed 3007/game 4, both settings reported turn 7 at 2,800,664 units; payer nodes fell 1,918,904→1,842,656 and wall 312.909→309.259 s. The old-binary cache verifier finished on seed 3004/game 1: **0 verdict/pool mismatches** over 4,736,264 hits at 64 sources and 5,002,075 hits at 128 sources (including 187,403 tier-2 served hits in the widened run). Its board-difference diagnostics were false positives from the pre-settlement comparison. The owner rebuilt `mtg` with the corrected verifier and started the stronger board+pool check on the 128-source setting (session 68882, waiter cell 2932, `/tmp/coin_cache128_verify2.{out,err}`); no early board differences have appeared. `mtg-test` build resumed after a deliberate interruption in session 72758, waiter cell 2934, log `/tmp/coin_cache128_testbuild2.log`. A direct 70-Forest unit case was added to `test_mana_payment.cpp` to exercise a source ordinal above 64; its test binary has not linked yet. The cache change remains provisional until that unit and corrected verifier pass. The next Coin-specific candidate is a default-off Tavern victim fold when a plain tapped Treasure can be sacrificed instead of a plain Steam Vents or Sulfur Falls; backup drafted `/tmp/coin_tavern_dual_dominance.patch` but source is untouched pending the cache gate.

**23:15 UTC update:** The corrected 128-source cache verifier completed the slow seed 3004/game 1 with zero board, verdict, or mana-pool differences across 5,001,984 cache hits, including 187,312 tier-2 hits. The new 70-Forest source-ordinal-69 unit passed all 78 assertions after `mtg-test` linked. The cache and verifier fix were committed as `d8a36f3d7`. A patched, default-off Coin-only Tavern victim experiment is now building: if both plain untapped Treasure and plain untapped Steam Vents/Sulfur Falls are sacrifice choices, it omits the dual, preserving the reusable U/R land. This replaced the earlier tapped-Treasure idea, which could not occur after payment sacrifice settlement. The new experiment is unverified and must be A/B tested before adoption. Other-agent benchmark/lock/PID files remain untouched.

**23:24 UTC update:** The Tavern victim A/B finished. With default-off `MTG_COIN_TAVERN_TREASURE_OVER_DUAL=1`, seed 3003/game 0 remained T5 but rose 628,392→645,000 units (paired walls 97.23→91.07 s); seed 1014/game 13 remained T5 at essentially identical units 1,183,879→1,183,887 (61.68→57.39 s); slow seed 3004/game 1 remained T6 while falling 2,337,478→2,027,214 units and 286.72→220.55 s. A held-out seed 2003/game 1 d3/b10 pair is running; the fold is not adopted yet. The full 4,685-case unit run passed 4,683 and failed two: the Karoo tap-in-response test expected no Spirit from a committed Forbidden Orchard tap, contrary to the new rules fix; its expectation has been corrected but not rebuilt. The tier-2 overflow test failed only in the full run and passed on isolated rerun, suggesting a suite interaction or resource-sensitive flake, not yet root-caused. The backup found that autonomous plan order casts before Frenetic activation, so it cannot cast Braingeyser using Treasures created by that activation in the same main phase. A narrow kill-only second-main follow-on patch is being drafted and remains uncompiled/unverified. No profile or suite admission exists.

**23:27 UTC update:** Held-out seed 2003/game 1 d3/b10 remained T6 with the Tavern dual-victim fold on/off, while work fell 1,114,571→771,164 units and wall 108.41→51.04 s. Together with the three d5/b20 pairs above, four tested win turns were unchanged; two slow games improved substantially, one faster game had a small work increase, and one was flat. The fold is adopted default ON with `MTG_COIN_TAVERN_TREASURE_OVER_DUAL=0` restoring the full victim menu; it remains Coin-only and requires plain untapped owned Treasure and dual. The corrected Karoo/Orchard unit passed all 13 assertions after rebuild. A second full unit run is in progress to check the isolated tier-2 overflow failure.

**23:28 UTC update:** The Tavern fold, corrected Orchard expectation, and prior ledger were committed as `8f738be92`. The first pinned full-unit rerun passed 4,684/4,685; only the tier-2 overflow concurrency test refused-count assertion failed. Its isolated unpinned run passed, and its local 64 KiB pool can remain under budget when eight worker threads are serialized onto one CPU; a full unpinned suite rerun is now running (session 27394, waiter cell 3094). A default-off `MTG_COIN_EFREET_M2` experiment from the backup is applied but uncommitted. It opts Coin into kill-only second-main continuation, detects a resolved Frenetic stack, tries opponent-target Braingeyser as one normal cast on a copied post-Efreet state, and accepts only verified opponent loss. It preserves a phase-scoped executor latch for noncommitted play. Release `mtg` build is running (session 29280, waiter cell 3098, `/tmp/coin_efreet_m2_build.log`). This needs compilation, same-binary A/B, play replay and unit checks before adoption. Other-agent files remain untouched.

**23:32 UTC update:** The first Release build of the default-off Efreet follow-on compiled and linked, but the backup review found two issues before testing: a failed root Braingeyser probe merged staged cards into the original search state, and the new root plan scan ran before checking the opt-in mode. The owner corrected both in `TurnSolver.cpp`: the trial now merges on a copy and only commits the winning state, and the scan is gated by `m2fmode != 0`. A second Release `mtg` build is running (session 47519, waiter cell 3121, `/tmp/coin_efreet_m2_build2.log`); no A/B results exist yet. The backup separately checked that two consecutive second-main `PhasePlan`s fit committed replay and found no horizon exception. The unpinned full unit suite passed 4,685/4,685 cases and 3,776,910 assertions before the new experiment; its earlier pinned tier-2 failure was the concurrency test's eight workers serialized on one CPU. The goal and 30-minute/two-hour timers remain active. Other-agent files remain untouched.

**23:36 UTC update:** The corrected Efreet follow-on Release build passed. The paired A/B is running (session 24896, waiter cell 3136, `/tmp/coin_efreet_m2_ab.summary`). Its first seed 1012/game 1 d1/b5, six-turn-horizon pair changed the win from turn 6 with the flag off to turn 5 with the flag on; work fell 712,139→639,262 units and wall was 36.80→38.72 s. This is provisional until the actual `--log-dir` replay (session 70651, waiter cell 3142) and held-out pairs finish. The route is scoped to second main, where two consecutive `PhasePlan`s can replay; a first-main Efreet activation still cannot get the same within-phase Braingeyser follow-on through this patch. The backup review found no committed-replay or horizon exception for the second-main route.

**23:40 UTC update:** The first Efreet A/B has a held-out regression and is rejected as written: seed 1014/game 13 d5/b20 changed turn 5→6, work 1,183,887→1,467,548 units. Seed 2003/game 1 d3/b10 improved turn 6→5, and seed 1012/game 1 d1/b5 improved turn 6→5. The seed 1012 `--log-dir` replay confirms the real turn-5 line: Muddle transmuted for Tavern, Efreet stacked flips in main 2, then opponent-target Braingeyser cast for X=49; the result is a player win on turn 5. The broad version opted Coin into generic M2 mode 1, which also changes draw-breakpoint search. A narrower **unbuilt, unverified** source revision keeps Coin's generic `M2FixpointOptIn` at zero and separately gates only the Efreet-triggered kill trial and second-main committed replay with `MTG_COIN_EFREET_M2`; it also covers wave variants. The original slow seed 3004 pair is still running from the first binary. Rebuild and rerun the same paired seeds after that pair finishes. The first-main Efreet follow-on remains out of scope because adjacent main-1 plans can span turns.

**23:42 UTC update:** The broad Efreet mode-1 A/B completed all four pairs (`/tmp/coin_efreet_m2_ab.summary`). Seed 3004/game 1 d5/b20 stayed T6 but improved 2,027,214→764,729 units and 218.95→94.98 s; seed 1014's T5→T6 regression still rejects this version. The narrower source build is running (session 62677, waiter cell 3173, `/tmp/coin_efreet_m2_narrow_build.log`). It leaves generic mode-1 off and separately enables the Efreet event in root, rollout, breakpoint-wave, committed second-main replay, and noncommitted executor paths. No narrow-version results yet.

**23:44 UTC update:** Backup review found two parity gaps in the narrow revision before measurement: a failed Coin trial could fall into generic M2 scanning when its plan also fired a breakpoint, and the noncommitted executor could enumerate unrelated kill plans after Efreet. The owner closed the first with mode-0 early returns in root and rollout, and the second with a public TurnSolver one-action, payable, opponent-Braingeyser kill-plan wrapper used by the executor under the Coin Efreet latch. The earlier narrow build was interrupted after these edits; the corrected build is running (session 56219, waiter cell 3189, `/tmp/coin_efreet_m2_narrow_build2.log`). No narrow A/B results yet. Other-agent files remain untouched.

**23:48 UTC update:** The corrected narrow build passed and its paired A/B is running (session 50092, waiter cell 3198, `/tmp/coin_efreet_m2_narrow_ab.summary`). First three same-binary pairs: seed 1012 d1/b5 improved T6→T5 at 5.62→4.78 s; seed 2003 d3/b10 stayed T5 at 7.57→5.04 s; Fiery seed 1014 d5/b20 improved T6→T5 at 36.41→35.88 s. The Fiery control was T5 in the previous binary, so cross-build outcomes differ despite fixed game seed and virtual work budget; do not claim a robust Fiery gain until repeated same-binary runs and trace comparison. Seed 3004 still running. All narrow results provisional.

**23:52 UTC correction:** The entire first narrow A/B is INVALID as a flag-on quality comparison. Backup audit found that the new unconditional `if (!fix) return false` in `ApplySecondMainInSearch` also ran on its ordinary, initial second-main call when Coin's generic mode was zero, skipping the normal second-main solve for **both** flag arms. This explains the sudden 5-second control and Fiery control T6 versus the previous binary's T5. The owner changed it to `if (coin_after_efreet && !fix) return false`, so it only exits a failed extra Efreet probe. The invalid narrow results remain in `/tmp/coin_efreet_m2_narrow_ab.summary` for provenance; they must not be used to adopt the change. The interrupted `mtg-test` build was restarted with `mtg` from corrected source (session 91702, waiter cell 3227, `/tmp/coin_efreet_m2_narrow_build3.log`). Fresh paired results and full tests are pending.

**23:54 UTC update:** Read-only backup audit checked all four ordinary `ApplySecondMainInSearch` callers plus rollout, root, wave, GameEngine, and executor. After the corrected Coin-only early return, flag-off calls follow the original paths; no other default-off behavioral difference was found. The combined `mtg mtg-test` build was interrupted after 36/386 test steps so the main binary could link first. Release `mtg` alone is building now (session 74440, waiter cell 3236, `/tmp/coin_efreet_m2_narrow_build4.log`); resume `mtg-test` after the main A/B. Fresh corrected-source A/B has not started.

**00:00 UTC update (2026-12-09):** The corrected-source Release `mtg` build passed. Fresh A/B is running (session 4483, waiter cell 3246, `/tmp/coin_efreet_m2_corrected_ab.summary`). Flag-off seed 1012/game 1 returned to its exact old 712,139 units and T6, confirming the ordinary second-main path was restored; flag-on T5 at 639,307 units. Seed 2003/game 1 d3/b10 changed T6 off (771,164 units, 100.8 s) to T5 on (6.18 s, no slow-game line). Fiery seed 1014 off is again T5 at 1,183,887 units; its flag-on run is pending. The corrected `mtg-test` build is running on CPUs 0–7 (session 26538, waiter cell 3253, `/tmp/coin_efreet_m2_corrected_testbuild.log`), separate from paired probes on CPUs 16–17. Other-agent files remain untouched.

**00:04 UTC update:** Corrected narrow Efreet A/B completed all four same-binary pairs (`/tmp/coin_efreet_m2_corrected_ab.summary`). Seed 1012/game 1 d1/b5 improved T6→T5, units 712,139→639,307; seed 2003/game 1 d3/b10 improved T6→T5, off 771,164 units/100.80 s, on 6.18 s (no slow-game unit line). Held-out Fiery seed 1014/game 13 d5/b20 stayed T5, units 1,183,887→1,192,038; slow seed 3004/game 1 d5/b20 stayed T6, units 2,027,214→2,074,703 and wall 246.25→250.34 s. The corrected seed 1012 log confirms Efreet stack then opponent-target Braingeyser X=49 in turn-5 main 2. Seed 2003's gain uses Efreet in main 1 and Braingeyser in main 2, so it is an improved search choice rather than a direct same-main-2 follow-on. No tested win-turn regression, but 3004 has a small work increase and the suite cost gate is still far away. The narrow patch remains default OFF and uncommitted pending broader quality checks and full unit verification; the test binary build continues (session 26538, waiter cell 3253). Other-agent files remain untouched.

**00:09 UTC update:** The additional same-binary pairs (`/tmp/coin_efreet_m2_extra_ab.summary`, session 27435) found a decisive regression: seed 3003/game 0 d3/b10 changed T5/361,001 units/39.58 s with the flag off to T6/1,651,362 units/115.12 s on. Seed 1011/game 10 d1/b5 improved T4→T3, but that does not excuse the regression. The opt-in patch is **rejected as written** and remains default OFF. Off/on `--log-dir` reproductions for seed 3003 are running (session 38519, dirs `/tmp/coin_efreet_m2_3003_trace_{off,on}`) to identify the bad search choice; seed 3007 pair is still pending. The corrected `mtg-test` build continues (session 26538). Do not adopt or commit the experiment without resolving the slower game and rechecking held-out seeds. Other-agent files remain untouched.

**00:13 UTC update:** Seed 3003's off/on traces completed from the same kept hand. Flag off plays Shivan Reef on turn 1, develops Tavern then Recruiter/Efreet, and wins turn 5 with Fiery Gambit and Braingeyser. Flag on skips its turn-1 land drop, spends turn 4 on two Thumbs, and wins turn 6. The search grows from 361,001 to 1,651,362 units; this is a real finite-budget choice regression, not an observed illegal play. The additional seed 3007/game 4 d3/b10 stayed T7 in both arms at exactly 2,160,682 units. Read-only audit identified the global wave `m2w_fix` opt-in as unnecessary for non-Efreet variants. The owner changed the wave hook to check `CoinEfreetPlan(v)` per variant, while retaining generic opt-ins; a Release `mtg` rebuild via `./build.sh` is running (session 29392, `/tmp/coin_efreet_m2_waveguard_build.log`). The previous corrected-source full unit binary linked successfully and its unpinned suite is running (session 83256, `/tmp/coin_efreet_m2_corrected_fullunit.log`). Rerun the same target and regression seeds on the wave-guard binary; do not call this accepted yet. Other-agent files remain untouched.

**00:15 UTC unit result:** The previous corrected-source `mtg-test` binary passed unpinned: 4,685/4,685 cases and 3,776,910/3,776,910 assertions (`/tmp/coin_efreet_m2_corrected_fullunit.log`). This predates the per-variant wave guard by one source edit; that edit requires its own build/test if adopted. The wave-guard `mtg` build remains in progress. Backup audit confirms root and rollout hooks remain limited to flagged Efreet plans with live Tavern/B, and the wave hook is placed before each variant apply. It also noticed the guard computes the generic `heurarm::Flag` on flag-off Coin even though the prior code short-circuited; restore that short-circuit before acceptance for exact default-off parity.

**00:21 UTC update:** The per-variant wave guard built and its same-binary A/B (`/tmp/coin_efreet_m2_waveguard_ab.summary`, session 26262) still reproduced seed 3003's T5/361,001-unit off versus T6/1,651,362-unit on regression exactly. Seed 1012 retained T6→T5; seed 2003 retained T6→T5. Thus the broad wave hook was not the cause of this seed's bad first-turn choice, and that version remains rejected/default OFF. A new source experiment adds a Coin-only, one-action Braingeyser pre-check before `CollectActions`: `ForcedDrawLethalX` must be positive, and an optimistic available-mana total must cover at least `ceil(lethal X / (1 + live Krark copies))`; Yusri free-cast skips the mana check. It also restores the short-circuited generic wave flag in default-off Coin. The Release `mtg` build is running (session 73411, watcher cell 3373, `/tmp/coin_efreet_m2_managate_build.log`). Backup is auditing soundness. Fiery held-out arms of the preceding wave-guard batch are still running; do not attribute them to this new source until the build finishes and a fresh A/B is run. Other-agent files remain untouched.

**00:22 UTC audit:** The preceding wave-guard batch finished: held-out Fiery seed 1014/game 13 remained T5 in both arms, units 1,183,887→1,192,038. Backup checked the new mana bound against every listed source: each source's total mana contribution is conservatively counted, Cascade Bluffs' filter consumes one feeder, extra floating mana only overestimates, Krark gives at most one copy per live copy, and Yusri's free-cast bypasses the bound. It is sound for this 60-card list's *single-action Braingeyser probe* but intentionally weak and must be re-audited if the card pool changes. `git diff --check` passed. The mana-gate build remains in progress; no new A/B result exists yet.

**00:25 UTC update:** The mana-gate Release `mtg` build passed. A same-binary off/on A/B is now running (session 90388, watcher cell 3385, `/tmp/coin_efreet_m2_managate_ab.summary`) on regressed seed 3003, target seeds 1012 and 2003, and Fiery held-out seed 1014. The full unit suite still covers the previous corrected-source binary, not this latest source; rebuild/retest only if the A/B clears the regression. Backup confirmed Krark's flip occurs after X payment, so its new Tavern Treasures cannot enlarge the *current* Braingeyser. Other-agent files remain untouched.

**00:27 UTC rejection:** The mana gate did not affect the decisive regression: seed 3003/game 0 d3/b10 remains T5/361,001 units off versus T6/1,651,362 units on. Seed 1012 retains T6→T5 with the feature on, but the 3003 regression and unchanged work reject this route as a default. The entire uncommitted Efreet M2 source experiment was saved to `/tmp/coin_efreet_m2_rejected.patch` and restored to committed baseline in `AIEngine.{cpp,h}`, `DecisionProviders.h`, `TurnSolver.{cpp,h}`, and `GameEngine.cpp`; the experiment's traces and same-binary summaries remain in `/tmp`. The mana-gate A/B process may finish remaining arms from its already-loaded binary; no result from it is a shipped feature. The owner must rebuild `mtg` from restored source before further current-code measurements. The static deck gate still fails the missing profile/suite and runtime sweep stages, despite 19/19 card coverage. Other-agent `test/ref_bench.json`, `build.lock`, and `run4.pid` were not touched.

**00:29 UTC continuity/cost update:** The restored-baseline Release `mtg` build is running via `./build.sh` (session 36335, completion watcher cell 3396, `/tmp/coin_restore_build.log`). The former timer cells 1723 and 2729 were closed; a new verified yielded cell 3410 now holds a recurring 30-minute ownership/progress notification and a separate recurring two-hour overnight-chain notification. `/root/coin_backup` remains active, read-only, and ready to take over. The backup corrected a cost-analysis interpretation: the 107m odometer positions attributed to Braingeyser are full cross-products, not a causal count. The next cost measurement will use `MTG_BRANCH_SHAPE=1 MTG_BRANCH_HEAVY=5` on seed 3003 after the restored build, then inspect actual group widths before proposing exact pruning. Other-agent files remain untouched.

The final mana-gate batch completed (`/tmp/coin_efreet_m2_managate_ab.summary`): seed 2003 kept T6→T5, Fiery seed 1014 stayed T5 in both arms, and seed 3003 still regressed T5→T6 with exactly unchanged 361,001→1,651,362 units. The gate saved no measured work in these games and the patch remains rejected.

**00:32 UTC update:** Restored committed-source Release `mtg` build passed (session 36335, `/tmp/coin_restore_build.log`). A single-thread branch-shape/heavy run is now active on seed 3003/game 0 d3/b10: `MTG_BRANCH_SHAPE=1 MTG_BRANCH_HEAVY=8 taskset -c 16 ./build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --games 1 --seed 3003 --game-index 0 --depth 3 --budget-ms 10 --max-turns 8 --threads 1`, session 28536, watcher cell 3419, output `/tmp/coin_heavy_d3.{out,err}`. The purpose is to inspect actual option-group widths and shared-resource rejects before another cost edit. Backup noted a possible double count of floating mana in Braingeyser `dmax`, but same-plan mana generation can legitimately enlarge the cast, so no source edit is justified from that observation alone. Other-agent files remain untouched; continuity timer cell 3410 and backup remain active.

**00:35 UTC cost experiment:** The restored-baseline branch diagnostic completed on seed 3003/game 0 d3/b10 (`/tmp/coin_heavy_d3.err`). The top `EnumeratePlans` frames each combine Fiery Gambit (4 options), Braingeyser (6), two Forbidden Orchard manual taps (5 colors each), and two Tavern victim axes (~10 each); the largest frame visited 108,971 subsets and deduplicated to 1,511 plans. Shared-resource rejects were zero. A Coin-only, default-on `MTG_COIN_ORCHARD_GENERIC_FACE` experiment now folds Orchard's W/B/G manual taps to a W representative, retaining U and R. This is a proposed exact color equivalence for the current list (no W/B/G colored cost; all three pay generic identically; none pays Cascade Bluffs' {U/R}; Orchard Spirit trigger is color-independent), preserving all faces for human and unpruned audit. An opt-out same-binary A/B is required before adoption. The Release `mtg` build is in progress (session 2254, watcher cell 3428). Other-agent files remain untouched.

**00:39 UTC rejection:** The Orchard W/B/G equivalence fold built and its same-binary seed 3003/game 0 d3/b10 pair preserved T5 but only reduced units 361,001→352,259 (2.4%) while wall increased 34.10→37.26 seconds. This is far short of the ~110× gap to the Hinata cost comparator. The source experiment was rejected and both provider files restored to HEAD; only this ledger is dirty from our work. The candidate's off/on logs are `/tmp/coin_face_3003_{0,1}.{out,err}`. The current on-disk binary still contains that rejected experiment until the next build, so set `MTG_COIN_ORCHARD_GENERIC_FACE=0` for any interim baseline measurement. Other-agent files remain untouched.

**00:43 UTC correctness finding:** The heavy-frame 108,971→1,511 plan collapse exposed an unsafe signature omission: both `PlanSignatureFast` and its legacy builder keyed Tavern Scoundrel's activation by source/mode/count but ignored `sac_victim_id`. Sacrificing an Orchard, Treasure, other Tavern, or other permanent produces different states, so the dedup could retain only the first payable victim and hide legal choices. Both builders now include a `#P<victim ID>` tag for `TavernFlip`. Backup audited the other autonomous keys: action fold and breakpoint candidate fingerprints already include victim; the remaining omissions are diagnostics/human-only. `test/check_plan_sig_lockstep.py` itself had a preexisting asymmetric exemption that made it fail on two fast-only human fields; its set comparison now excludes the exempt fields on both sides and passes (77 markers, 39 action kinds, 68 action fields). The Release build for the victim-key correction is running (session 70341, watcher cell 3460); cost and play effects are pending. Other-agent files remain untouched.

**00:49 UTC victim-key measurement:** The corrected Release binary built. Seed 1011/game 10 d1/b5 still wins T4 in 0.84s. Seed 3003/game 0 d3/b10 now wins T6 with 1,279,248 units/102.72s/3.46 GiB RSS, versus the formerly lossy-signature T5 with 361,001 units/34.10s. This is a bounded-search quality and cost regression caused by exposing previously hidden distinct sacrifice choices; the signature must remain correct. A new branch-shape run on this binary is active (session 31304, watcher cell 3498), and the full test binary is building (session 3208, watcher cell 3490). A proposed losing-flip Tavern prune was rejected before implementation because even a loss advances that physical card's flip tape, potentially exposing a later win. The static verify gate still passes 19/19 coverage, 1012 field snapshots, and viewer wiring, and fails absent regression tier/suite/profile/runtime sweeps. Other-agent files remain untouched.

**00:53 UTC cost experiment:** A fresh signature-correct branch run (`/tmp/coin_tavern_key_shape.{out,err}`) found its heaviest T4 frame visits 108,971 subsets and now retains 43,631 plans (formerly 1,511); the greedy walk totals 41,964,837 visits (formerly 14,182,520), while `EnumeratePlans` totals 6,131,457. The source is not a missed duplicate class: the victims include Orchard, Thumb, Tavern, Yusri, Krark, Treasure, Shivan Reef, and Mountain, which can produce distinct states. Perf's mana payer already has an identical-source sibling collapse and a Coin Treasure source cap, so simply adding another payer copy fold duplicates existing work. A default-off, provider-owned `MTG_COIN_TAVERN_VICTIM_WIDTH3` heuristic now retains three ranked physical victim candidates per Tavern after existing exact/dominance folds; it is explicitly lossy, preserves human/unpruned choices, and needs same-binary quality/cost A/B before adoption. The first full `mtg-test` build was interrupted at ~70/397 test objects after this source revision; compiled objects remain for an incremental restart. Release `mtg` is building the width experiment (session 38159, watcher cell 3514). Other-agent files remain untouched.

**01:02 UTC width policy rejection:** Same-binary seed 3003/game 0 d3/b10 with the Tavern victim-width policy OFF won T6 with 1,279,248 work units in 103.45 s; ON exceeded the 180 s cap with no completed game. A quick seed 1011/game 10 d1/b5 still won T4 in both arms (0.88→0.83 s), but the heavy regression is decisive. The default-off `MTG_COIN_TAVERN_VICTIM_WIDTH3` experiment has been removed from source, restoring `DecisionProviders.cpp` to HEAD. The second pair, seed 1012/game 1 d1/b5, remains running from the prior binary; its OFF arm won T6 in 98.26 s. The corrected Tavern victim plan signatures remain. The backup found a possible narrow exact rejection of paired Tavern plans that sacrifice the same victim or the later Tavern source before it acts, but this cannot close the ~110× cost gap by itself and is unimplemented. Other-agent files remain untouched.

**01:04 UTC second width pair:** The second same-binary pair finished: seed 1012/game 1 d1/b5 stayed T6, while width-three changed 2,440,593→2,261,845 work units and 98.26→105.56 s wall. Alongside the seed 3003 timeout, it offers no win-turn benefit and worsens wall time; rejection stands. The signature-correct full `mtg-test` build is running from the restored source (`/tmp/coin_sig_testbuild.log`).

**01:07 UTC viewer spot-check:** Static `scripts/audit_viewer_decisions.py --no-sweep` passed for all 19 card definitions, with no oracle-text choice phrase left unmodeled. The live `--claude-play` protocol on seed 1011 surfaced a mulligan, a turn-one main-phase Gamble plan, then a separate `tutor_etb` decision listing all 18 distinct legal library names including Frenetic Efreet, Tavern Scoundrel, Braingeyser, Chance Encounter and Imperial Recruiter. After selecting Efreet, turn-two plans included Tavern Scoundrel and Gamble → Stitch in Time options. This is a targeted surface spot-check, not the full 15–20-game Codex-play sweep. `MTG_PLAN_SIG_FAST_VERIFY=1` on seed 1011/game 10 d1/b5 passed and won T4. `suite_gate.py --cost` reports the current pinned Hinata budget as 18,753 ms/game; Coin has no provisional suite cases, so the command does not yet give a formal paired cost verdict. The signature-correct seed 3003 d3/b10 at 103,148 ms is already more than five times that budget. The signature-correct full test build is still running.

**01:08 UTC depth and mismatch sample:** On the signature-correct binary, seed 1011/game 10 at b20 wins T4 at d0, d3, and d5 (0.12, 0.92, 0.92 s). The Fiery Gambit seed 1014/game 13 at b20 wins T6 at d0, d3, and d5 (0.12, 52.67, 51.28 s). These two samples are monotone and plausible but show the extreme searched cost of the Fiery case. A combined `MTG_FLAG_NONCONV=1 MTG_FD_ORACLE=1` d5/b20 run of seed 1011/game 10 had no `[nonconv]` or `[fd-diverge]` line. Seed 2003/game 1 d3/b10 is now running with both flags. The full test build is at ~93/304 objects and has not finished.

**01:09 UTC continuity check:** The new active-turn timer cell 3613 fired its 60-second test tick and is scheduled every 30 minutes thereafter. Goal inspection still reports the Coin Flip objective active; collaboration status shows `/root/coin_backup` running with its own 30-minute standby timer. The full-test build watcher cell 3545 remains active, with compilation at 111/304 objects. The older timer cell 3410 also remains live. These are active-conversation checks; they do not imply a wakeup after this conversation ends.

**01:11 UTC budget sensitivity:** At d3 on seed 1014/game 13, b1 finishes in 10.06 s but does not win by the eight-turn horizon (reported turn 9), while b5 restores the T6 win in 24.32 s; b20 also wins T6 but costs 52.67 s. Thus reducing the budget to fit the 18.75 s current suite yardstick loses a real win on this sample. On seed 2003/game 1 d3/b10, the combined nonconv/FD run took 129.84 s, won T7, and emitted neither mismatch line. A b3 sensitivity sweep for seeds 1014, 2003 and 3003 is running; no new play policy has been adopted.

**01:13 UTC b3 and viewer finding:** The b3 d3 sensitivity sweep kept seed 1014/game 13 at T6 in 17.28 s, seed 2003/game 1 at T7 in 37.28 s, and seed 3003/game 0 at T6 in 54.64 s. Thus b3 does not make the sampled combo seeds fit the current 18.75 s budget, and b1 loses the Fiery sample outright. A live external-play seed 1011, after a T2 Tavern cast, reached T3 with several legal Tavern victim variants (plan indices 169–173). The emitted JSON gave these distinct plans identical summaries and identical action objects, omitting the pinned victim, so an external agent could not tell which one it was choosing by index. `TurnSolver::CheckLine` already has a Tavern victim subchoice for the GUI. `src/main.cpp` now appends the victim's distinct copy label to each Tavern activation plan summary and emits `victim_num`/`victim_name` in its action JSON. This is source-only until the `mtg` rebuild and live protocol replay. Other-agent files remain untouched.

**01:18 UTC verification stage:** The signature-correct full `mtg-test` build completed successfully (304 Ninja steps, `/tmp/coin_sig_testbuild.log`). The `mtg` rebuild for the external-play Tavern victim labels is running (`/tmp/coin_viewer_build.log`, watcher cell 3684). Next run the full unpinned test executable and replay the exact seed 1011 external-play choices, then inspect distinct victim labels. The active goal, owner timer, and standby remain in place; other-agent files remain untouched.

**01:19 UTC live viewer replay:** The `mtg` viewer build completed. Replaying seed 1011 with `--choices '1,0,0,-1,-1,0,-1,-1'` reached turn-three plans 169–173. The emitted plan summaries now distinguish `Mountain #1`, `Mountain #2`, and `Island` sacrifices, with matching distinct `victim_num`/`victim_name` action fields; the earlier indistinguishable-choice defect is resolved in the live protocol. The plan-signature lockstep check passes (77 markers, 39 action kinds, 68 action fields), and `git diff --check` is clean. The full unpinned `mtg-test` run is active (shell session 66116, `/tmp/coin_sig_fulltest.out`). A read-only same-type Codex-play agent `/root/coin_play_sweep` has been assigned the 15–20 seed correctness sweep, with `/root/coin_backup` acknowledging standby coverage; the root retains repository edits.

**01:21 UTC full test verdict:** The rebuilt unpinned `./build/Release/mtg-test` completed with exit 0: 4,685/4,685 test cases and 3,776,910/3,776,910 assertions passed (`/tmp/coin_sig_fulltest.out`). The current static `verify_deck.py --no-sweep --no-network` again passed 19/19 card coverage, 1,012 field snapshots, viewer surface and wiring, and provider policy. It still fails the absent Coin Flip regression tiers and suite rows, skips network and runtime gates by request, and has no recorded Codex-play sweep yet. Current measured Coin search cost remains above the 3× Hinata admission limit, so the suite/profile/value-leaf stages remain pending a safe cost reduction or explicit measured-cost deferral.

**01:22 UTC exact-prune review:** The backup narrowed its paired-Tavern review. A pair where the first sacrifices the later Tavern source can change the first payment through the trailing activation reserve, even though the later action then fails, so early rejection is unsafe. Same-victim pairs may be redundant in autonomous play, but exact equivalence under the joint payer and line scheduling has not been proved, and this class is only a small fraction of the victim cross-product. No prune was implemented. The live Codex-play sweep has confirmed a fresh-seed Muddle transmute menu and distinct duplicate Steam Vents victim labels, with no flag so far.

**01:24 UTC cost audit:** `python3 scripts/audit_card_costs.py --deck "decks/Coin Flip/Coin Flip.cod"` completed successfully. It found all 19 deck names in `cards.json` and compared all 12 costed cards to live Scryfall; every mana cost matched (`/tmp/coin_cost_audit.out`). The previous `verify_deck.py --no-network` omission therefore has a separate deck-scoped live-cost check. The signature and viewer changes were committed as `030bdc6a0`; only the other agent's `test/ref_bench.json`, `build.lock`, and `run4.pid` remain outside this ledger edit.

**01:25 UTC Codex-play Chance result:** On distinct seed 72001, the agent reached turn 7 with Chance Encounter, Krark's Thumb, Tavern Scoundrel, and Frenetic Efreet. A combined Stitch/Tavern/Efreet stack of 20 (plan 2550) required 13 mixed Thumb keep-result prompts; the agent chose wins. The game ended in a Chance Encounter alternate win on turn 7 (`opponent.alt_win: true`), 40 external decisions, with no rules flag. The exact CSV is in `/tmp/coin_play_72001_x20.log` and the sweep journal is `/tmp/coin_codex_play_sweep.log`. An earlier x128 display candidate was stopped because replaying 60+ Thumb prompts became impractical; this is a menu/replay cost observation, not a gameplay correctness finding.

**01:26 UTC search comparison:** A bounded single-core autonomous replay of Codex-play seed 72001 is running at d3/b10/8 turns (`timeout 240s taskset -c 16 ./build/Release/mtg ... --games 1 --seed 72001 --game-index 0 --depth 3 --budget-ms 10 --max-turns 8 --threads 1`), shell session 61913, output `/tmp/coin_codex_72001_auto.{out,err}`. This compares the search win turn against the external Chance T7 line; no result is assumed until completion. The Codex-play agent continues other distinct seeds.

**01:28 UTC Fiery target-timing flag (OPEN until replay):** Codex-play seed 72056, prefix `1,3,-1,-1,11,-1,-1,66,1`, reached a turn-three Fiery Gambit target frame. Opponent Spirits 1000 and 1001 existed before the cast, but paying with Forbidden Orchard created Spirit 1002, and the target menu incorrectly offered it as option 3. The agent selected it and the spell proceeded, violating target choice before cost payment (CR 601.2c) and the Orchard bracket note. `TurnSolver.cpp` had an autonomous prepayment target pin, yet asked the human target in the later direct-damage resolution after payment and coin flips. A source patch now invokes the human chooser in the existing prepayment block, stores the chosen creature number, and suppresses the later Fiery-specific duplicate prompt. Release `mtg` rebuild is running (`/tmp/coin_fiery_target_build.log`, session 8110). The Codex-play child is paused for the new binary; exact replay, test rebuild, and full unit verification remain. Autonomous seed 72001 d3/b10/8 won T5 (`/tmp/coin_codex_72001_auto.out`), earlier than Codex-play T7.

**01:32 UTC Fiery live fix VERIFIED:** The rebuilt `mtg` replay of seed 72056 with the same prefix now pauses for a target before any Orchard payment or Fiery flips. The target frame has only opponent Spirits 1000 and 1001 plus own Tavern; Spirit 1002 is absent, lands are untapped, `per_target_damage` is 3, and no Tavern Treasures exist yet. Choosing legal option 0 then pays the cost, creates Spirit 1002, flips, makes two Treasures, and moves Fiery to graveyard. The agent independently reproduced the same before/after. The resolved target-timing flag is in the sweep log. An incremental `mtg-test` rebuild is running (`/tmp/coin_fiery_testbuild.log`, watcher cell 3789), after which the full unpinned suite will be run again. Broader direct-damage human target timing outside this deck merits a separate audit; Fiery is the Coin list's only targeted direct-damage spell.

**01:34 UTC Fiery full-test verdict:** The rebuilt unpinned `./build/Release/mtg-test` completed with exit 0: 4,685/4,685 test cases and 3,776,910/3,776,910 assertions passed (`/tmp/coin_fiery_fulltest.out`). `git diff --check` is clean. Codex-play continues with a Recruiter-fetched Efreet into Tavern/Braingeyser line on seed 72041. Its Braingeyser menu's `lethal X=50` for a 50-card opponent library is consistent with the engine's same-turn forced opponent draw at end of turn; the agent is replaying the exact choice to confirm the outcome.

**01:36 UTC main-combo live result:** The Codex-play seed 72041 line completed on the Fiery-corrected binary. Imperial Recruiter fetched Frenetic Efreet on turn 3, with Tavern Scoundrel already on the battlefield. On turn 4 the agent selected a 60-activation Efreet stack from the uncapped 902-plan menu (`MTG_PLAY_PLANS_CAP=0`), received 64 Treasures from the retained winning flips, and cast Braingeyser targeting the opponent for X=50. The opponent's library reached zero and `opponent.decked:true`; the game won on turn 4 after 17 external decisions, with no correctness flag. Exact choices: `1,0,0,-1,-1,0,1,-1,-1,3,1,-1,-1,6,494,5877,50`. The agent continues distinct-seed coverage. An independent read-only cost-review agent has been assigned to seek a safe way through the search-cost gate; owner/standby continuity remains active.

**01:37 UTC Thumb/Stitch negative case:** On distinct seed 72025, Codex-play cast Krark's Thumb on turn 2 and Stitch in Time on turn 3. Stitch's physical card #48, first flip event, had two losing raw flips under this seed; there was no `coin_flip_keep` prompt because both possible retained results lost. Stitch moved to the graveyard and normal turn progression resumed without an extra turn. This is expected behavior and checks that Thumb does not manufacture a win when both flips lose.

**01:39 UTC full Fiery payoff and cost experiment:** On seed 72046, Codex-play chose Fiery Gambit for three wins with Krark's Thumb, targeting a pre-existing Orchard Spirit before payment. The three mixed-result Thumb prompts retained wins; resolution put the Spirit in the opponent's graveyard, dealt six to the opponent, drew nine, untapped all four lands, and produced six Tavern Treasures. No correctness flag. Exact choices through resolution: `1,19,0,-1,-1,2,-1,-1,264,117,-1,-1,804,1,0,0,0`; the next menu had 435,821 proposals and was not pursued. A read-only review found no provably exact material fold for the heavy Tavern/Fiery/Brain/Orchard frame. An explicitly lossy, default-off `MTG_COIN_TAVERN_ONE_SOURCE` experiment is now in `CoinFlipProvider::TavernVictimCandidates`: autonomous play chooses one ready physical Tavern source by its next three card-specific coin outcomes, while human and unpruned play keep every source. In theory this removes one 10-option Tavern group from the 152,460-position raw frame (~11× fewer positions), but it can discard a second activation needed to cross Treasure/luck thresholds. Release `mtg` is building; fixed-seed same-binary cost and win-turn A/B must precede any adoption. The Codex-play agent is instructed to keep the experiment off in its correctness sweep.

**01:43 UTC Chance upkeep terminal flag (OPEN):** Codex-play seed 72037 reached turn 6 after Chance Encounter had ten or more luck counters. The pre-main JSON already had `opponent.alt_win:true`, but the protocol still asked for a main-phase choice. `GameEngine::RunTurnFrom` called `UpkeepStep` and then entered `DrawStep`/`MainPhase` without checking `CheckWinCondition`; it only checked after main 1. A source patch adds a win check after upkeep and after draw, so no post-win viewer decision is offered. The sweep agent will replay its exact prefix on the rebuilt binary. The one-source Tavern A/B pair for seed 3003/game 0 is running from the pre-patch binary; its cost comparison is independent of this upkeep fix.

**01:44 UTC one-source rejection:** The same-binary seed 3003/game 0 d3/b10 A/B finished. Both arms won on turn 6, but the one-source arm raised work units from 1,279,248 to 1,817,727 and wall from 108.06 to 116.27 seconds; RSS fell from 3.50 GiB to 2.15 GiB. The cost regression rejects this lossy heuristic. Its source branch will be removed after the in-progress Chance-upkeep build, then the binary rebuilt from restored provider source. The old binary needed one extra `-1` main-phase choice to return seed 72037's already-earned T6 Chance win, confirming the viewer timing defect; the new binary replay remains pending.

**01:47 UTC Chance terminal fix VERIFIED:** The one-source Tavern experiment was removed, and Release `mtg` rebuilt with only the `GameEngine::RunTurnFrom` upkeep/draw terminal checks. Exact seed 72037 prefix `1,1,-1,-1,0,-1,-1,0,1,-1,-1,930,-1,-1,9471,98,-1,-1` now returns directly `won:true`, `win_turn:6`, `decisions_made:18`, with a Chance Encounter 11-luck-counter event and no turn-6 choice frame (`/tmp/coin_play_72037_fixed.log`). The old binary had required a nineteenth, post-win choice. `mtg-test` rebuilt and its full unpinned suite is running (`/tmp/coin_chance_fulltest.out`). The Codex-play agent resumed distinct seeds on the corrected binary.

**01:49 UTC full test verdict:** The rebuilt unpinned `./build/Release/mtg-test` passed all 4,685 test cases and all 3,776,910 assertions after the Chance upkeep terminal fix (`/tmp/coin_chance_fulltest.out`). `git diff --check` is clean. The binary and source both exclude the rejected Tavern one-source experiment. The Coin deck remains outside regression suite admission because its measured search cost exceeds the pinned 3× Hinata rule.

**01:50 UTC second live main line:** On fresh seed 72008, Codex-play used Recruiter to fetch Tavern on turn 3, deployed Tavern on turn 4, then used Thumb and two physical Efreets on turn 5. The first 20-activation stack made 28 Treasures; Muddle transmuted for Braingeyser, and a second 20-activation stack made 32 more. Braingeyser targeted the opponent for X=49 and decked them on turn 5, `decisions_made:39`, no correctness flag (`/tmp/coin_play_72008_result.log`; exact CSV in the sweep log). This exercises separate physical Efreet flip tapes and the tutor path. A bounded current-binary mismatch probe on seed 1011/game 10 d3/b10 won turn 4 with no `[nonconv]` or `[fd-diverge]`; seed 2003/game 1 d3/b5 is still running.

**01:51 UTC static and mismatch gates:** The seed 2003/game 1 d3/b5 mismatch probe completed T7 in 62.98 seconds, with no `[nonconv]` or `[fd-diverge]`; this matches its prior signature-correct T7 at d3/b10, rather than the older pre-Orchard/pre-signature T5 line. A fresh `verify_deck.py --no-sweep --no-network` passes 19/19 coverage, 1,012 card-field snapshots, static viewer surface, five emitter/GUI decision types, and provider policy. It fails the expected absent regression tiers/suite, and skips network, runtime mismatch, play invariants, and the still-in-progress Codex-play sweep (`/tmp/coin_current_static_verify.out`). This is a partial gate, not a completed analysis.

**01:52 UTC width-6 probe:** With the current corrected binary unchanged, three `MTG_SOLVE_GROUP_CAP=6` trials are running on fixed seeds 3003/game 0 d3/b10, 1014/game 13 d3/b20, and 2003/game 1 d3/b5. The shipped provider cap remains eight. The lower cap is explicitly a lossy search setting; it must preserve observed wins and materially reduce wall cost before a provider-owned change can be considered. Logs are `/tmp/coin_cap6_<seed>.{out,err}`. The Codex-play agent runs without this override.

**01:54 UTC width-6 verdict:** Seed 3003/game 0 improved T6→T5 and 108.06→53.46 seconds (1,279,248→633,688 units); Fiery seed 1014/game 13 remained T6 and fell 52.67→42.45 seconds (prior corrected-binary cap-8 comparator); seed 2003/game 1 remained T7 and rose 62.98→68.91 seconds (676,148→711,545 units). Every sampled run still exceeds the 18.75-second pinned suite limit, and one slowed, so this setting is not adopted. No source was changed for the cap-6 probe. Codex-play seed 72009 separately verified an Efreet x40 stack without Thumb gave 30 wins and 60 Tavern Treasures, then stopped at the inflated-board followup after its menu spent over a minute enumerating; no rules flag.

**02:04 UTC search-cost review:** A read-only review found no proven exact shortcut large enough to meet the 18.75-second admission limit. The solver already groups each Tavern's mutually exclusive victim choices and interchangeable Treasures; the heavy turn-4 frame still retained 43,631 distinct signatures from 108,971 generated positions. Pruning physical Tavern sources would change their separate flip tapes and live trigger effects. An Orchard color fold needs a payment proof and, even if sound, would be too small. The rejected one-source experiment raised seed 3003's wall time from 108.06 to 116.27 seconds. No cost change was adopted.

**02:04 UTC Krark/Fiery target audit in progress:** Codex-play seed 72026 targeted own Imperial Recruiter with Fiery Gambit on turn 5, then won Krark's Thumb's mixed replacement flip. The previous direct executor gave the copied Gambit a different own creature without a target-change decision, so Recruiter survived a copied three-win spell. The first fix made the copy inherit Recruiter's physical identity and offered an optional redirection. Exact replay then chose Recruiter, which died to the copy's 3 damage; it exposed a second issue: the original still flipped after its only target became illegal. The direct and stack paths now check the original physical target before any flip, and the stack path records the target identity across index shifts. Rebuild and exact replay are pending; the sweep is paused for that rebuild. Saved evidence: `/tmp/coin_play_72026_fixed_post.json` and `/tmp/coin_codex_play_sweep.log`.

**02:08 UTC follow-up on the same seed:** The first fizzle-check rebuild still showed the original flip because the copied spell marked lethal damage on Recruiter but left the creature on the battlefield until a later state-based-action pass. The direct Krark copy path now runs the shared lethal-damage SBA immediately after that copy resolves, before the original checks its target. A third rebuild and exact replay are pending. Separately, seed 72071 live Codex-play confirmed Thumb's mixed Yusri flips and a positive Stitch in Time flip granting an extra turn with no intervening opponent draw; no correctness flag (`/tmp/coin_codex_play_sweep.log`).

**02:12 UTC Krark/Fiery exact replay PASS:** The rebuilt release binary replayed seed 72026 with CSV `1,1,-1,-1,0,-1,-1,6,-1,-1,9,-1,-1,0,0,0,0`. After Krark's won flip, the copied Fiery won three flips, dealt 3 to the chosen Recruiter and 6 to the opponent, drew nine, and Recruiter died before the original's resolution. The original then made no flip and granted no riders because its only target was gone. Evidence: `/tmp/coin_play_72026_sba_post.json` and `.log`. The full C++ suite is running on this binary (`/tmp/coin_krark_sba_fulltest.out`); the external play sweep continues toward 15–20 distinct seeds.

**02:14 UTC test verdict:** Commit `d3ed52830` contains the copy-target and illegal-target fixes. The rebuilt `mtg-test` passed all 4,685 cases and 3,776,910 assertions; `git diff --check` passed. The static deck gate still passes 19/19 coverage, 1,012 card-field snapshots, viewer wiring, and provider policy, while the regression tiers and suite rows remain absent because the search cost exceeds the pinned limit (`/tmp/coin_krark_static_verify.out`). No Coin profile or value leaf exists yet.

**02:15 UTC autonomous main-line check:** A fresh current-binary seed 72041 d3/b10/8-turn single-thread game won on turn 4 in 0.22 seconds (`/tmp/coin_auto_72041_new.out`, full game JSON in `/tmp/coin_auto_72041_new/`). It played Tavern, Recruiter fetched Efreet, cast Efreet, and in main 2 stacked coin flips before Braingeyser X50 targeted the opponent. This matches the Codex-play turn-4 main line; the earlier turn-5 autonomous result was from a different intermediate binary and is superseded. This is a single seed, not a win-rate estimate.

**02:17 UTC Efreet/Tavern prune rejected:** Read-only review confirmed that dropping Tavern activation options when Efreet is live is unsound. Their flips have separate physical-card tapes; Efreet can leave on its first resolved activation and its represented stack is capped at 128, so a Tavern flip can supply a win the available Efreet stack cannot. Tavern also sacrifices a chosen permanent, changing the board. This prune cannot reduce the worst measured seed 3003 frame, which has no Efreet, and the earlier exploratory A/B regressed seeds 2003, 3003, and 1014. No source change was made. A 20-game, one-core d3/b10 pooled cost probe on current binary is running with a 30-minute timeout (`/tmp/coin_pooled_cost_3003.{out,err}`); it is a cost estimate, not the formal suite gate.

**02:26 UTC Yusri free-cast pin fix:** Codex-play seed 72160 won all five Yusri attack flips with Thumb, granting free hand casts. After a paid Stitch in Time, the default viewer dropped all Fiery Gambit free-cast groups; pinning Fiery at main ordinal 16 still kept three unaffordable paid groups first and produced only pass plans. The pin valve now gives affordable pinned groups first. Exact same-prefix `--full-enum '16:Fiery Gambit' --validate-line 'cast=Fiery Gambit'` offers free Fiery variants, including index 214 at three wins. The agent selected index 214 and targeted its own Efreet: Fiery resolved from hand into the graveyard, the expected first physical-card flip lost, and no land was tapped to pay for the cast (`/tmp/coin_play_72160_free_fiery_post.json`). The copied Fiery target suggestion also now follows the original physical target after battlefield index changes. The rebuilt full `mtg-test` passed 4,685/4,685 cases and 3,776,910 assertions (`/tmp/coin_yusri_pin_fulltest.out`). Static verification still passes coverage, card fields, viewer wiring, and provider policy, with regression tiers and suite rows pending the search-cost gate (`/tmp/coin_yusri_pin_verify.out`). The Codex-play sweep has reached 13 distinct seeds and continues.

**02:28 UTC tighter breadth rejected:** A seed-3003/game-0 d3/b10/8-turn trial with `MTG_SOLVE_GROUP_CAP=4` still took 52.94 seconds, above the 18.75-second admission limit, and won on turn 6. The cap-6 trial took 53.46 seconds but won on turn 5; the default cap-8 trial won on turn 6 in 108.06 seconds. Cap 4 gives no useful improvement over cap 6 and delays the faster line, so it is not adopted (`/tmp/coin_cap4_3003.{out,err}`). The 20-game pooled cost probe continues. Codex-play has reached 14 distinct seeds without an unresolved rule flag.

**02:32 UTC breadth-2 and Krark copy check:** `MTG_SOLVE_GROUP_CAP=2` brought seed 3003/game 0 to 2.02 seconds but damaged play: seed 1014/game 13 fell from T6 to T8, seed 2003/game 1 fell from T7 to unwon by turn 8, and the main-line seed 72041 fell from T4 to T8. It is rejected (`/tmp/coin_cap2_{3003,1014,2003,72041}.{out,err}`). Targeted mismatch flags were clean for seeds 72041 and 72001 at d3/b10; depth sanity on those seeds gave T5/T4/T4 and T6/T5/T5 at depths 0/3/5, respectively. This is only a two-seed sample. The Codex-play agent reached 17 distinct seeds and flagged seed 72121: a won Krark trigger copied self-targeted Braingeyser but offered no new player target. Both the direct rollout and stack executor now offer the optional target chooser on the copy; the exact replay and rebuild are pending.

**02:35 UTC breadth-3 rejected:** `MTG_SOLVE_GROUP_CAP=3` improved seed 3003/game 0 to T5 in 6.97 seconds but delayed the key Recruiter→Efreet→Braingeyser seed 72041 from T4 to T7 (`/tmp/coin_cap3_{3003,72041}.{out,err}`). A blanket cap of 3 would obstruct the requested main combo and is not adopted. A state-specific breadth policy remains an untested idea; no source change was made for this trial.

**02:38 UTC Krark/Braingeyser copy target PASS:** Rebuilt seed 72121 with exact prior prefix `1,7,-1,-1,6,-1,-1,49,1` now exposes a new target frame after Krark wins its coin flip. The agent chose opponent for the copy and left the original targeting self: the opponent library fell 51→50 and hand rose 6→7, while own library fell 50→49. The Braingeyser spell entered the graveyard; both copies drew X=1 for their chosen players (`/tmp/coin_play_72121_krark_braingeyser_fixed_target.json`, `_fixed_post.json`). Both direct and stack paths carry this option. The full rebuilt `mtg-test` again passed 4,685/4,685 cases and 3,776,910 assertions (`/tmp/coin_krark_drawcopy_fulltest.out`). The flagged gap is resolved; the distinct-seed sweep continues.

**02:43 UTC breadth-3 slow-case rejection:** The no-log cap-3 replay of seed 3004/game 1 d3/b10/8 turns took 155.16 seconds and won turn 7 (`/tmp/coin_cap3_3004_nolog.{out,err}`). Default cap 8 won turn 6 in 273.73 seconds in the pooled run. Cap 3 therefore remains far over the 18.75-second admission limit and delays this win; a board-specific cap derived from this setting is not a general cost solution. No source change was made. The pooled 20-game probe remains active under its 30-minute timeout.

## Codex-play sweep

- commit: `fe8f132f1` (final corrected engine used for the last replays)
- seeds: `72001, 72056, 72041, 72025, 72046, 72037, 72008, 72009, 72026, 72071, 72160, 72131, 72116, 72122, 72238, 72150, 72121, 72127, 72112, 72147`
- games: 20 distinct-seed Codex-driven play probes; some were bounded after the relevant decision or effect, so this is a correctness sweep rather than a 20-game win-rate sample.
- flags: 0 unresolved. Every confirmed flag was fixed and live-replayed: Fiery Gambit target choice before payment (`72056`), immediate Chance Encounter upkeep win (`72037`), Krark's copied Fiery target and the original's illegal-target fizzle after lethal state-based actions (`72026`), Yusri's free Fiery plan pin (`72160`), and Krark's copied Braingeyser player-target choice (`72121`).

The main-line probe `72041` won on turn 4 after Recruiter found Efreet, Tavern supplied Treasures, and Braingeyser decked the opponent. Seed `72008` used two physical Efreets, Muddle transmuted for Braingeyser, and won on turn 5. Chance Encounter won on turns 6 and 7 in `72037` and `72127`, respectively. Thumb/Stitch, Thumb/Fiery, Yusri, double Thumb, Krark copies, Gamble discard, and no-Thumb flips were exercised across the other seeds. Seed `72112` reached a free Fiery cast and optional Krark copy-target decision, but its inflated-board post-resolution replay was stopped for cost; no terminal outcome is claimed. Exact choice prefixes, outcomes, and artifact paths are in `/tmp/coin_codex_play_sweep.log` and the chronological entries above. The sweep found no remaining correctness flag in its observed decisions.

## Post-Gamble-filter Codex-play correctness sweep

The source-matched Release simulator after default-on Gamble filter `14eb69f75` was driven externally on **16 fresh, distinct seeds**. Four lines won and twelve were intentionally bounded at a meaningful decision or state transition. The observed play decisions produced **zero correctness flags and zero unresolved flags**. The command for each line was `./build/Release/mtg 'decks/Coin Flip/Coin Flip.cod' --claude-play --seed <seed> --max-turns 8 --reveal 6 --choices '<CSV>'`; the exact CSV, card identities, intermediate results, and limitations for every seed are in `/tmp/coin_post_gamble_play_sweep.log`. The `73094` line additionally used `--full-enum '9:Chance Encounter'` to expose a plan below the viewer cap.

| Seed | Observed result |
| --- | --- |
| `73005` | Gamble's human menu retained all 19 legal targets; Tavern fetched, random discard hit Efreet; Fiery stopped after a loss and made two Tavern Treasures. |
| `73008` | Gamble discarded its fetched Tavern; Recruiter found another physical copy; Efreet x30 made 15 wins and 30 Treasures. |
| `73021` | Gamble found Tavern; Stitch won; Yusri's five flips made four wins and eight additional Treasures; Chance was cast afterward. |
| `73022` | Gamble found Efreet and discarded original Braingeyser; with Tavern in play, Efreet x20 made eight wins and 16 Treasures. |
| `73030` | Thumb/Efreet x16 offered nine mixed keep choices; choosing wins yielded 13 wins and 26 Tavern Treasures. |
| `73035` | Thumb/Fiery won twice then lost; no Fiery damage, draw, or untap rider fired. |
| `73036` | **Won T3:** Gamble → Tavern, Efreet x60 made 27 wins/54 Treasures, Braingeyser X51 decked opponent (`/tmp/coin_post_73036_result.json`). |
| `73039` | Gamble fetched Tavern and discarded Fiery; Efreet x20 made 11 wins and 22 Treasures. |
| `73094` | **Won T4:** two physical Efreets and Tavern produced 18 Chance luck counters after Chance entered; terminal check fired at upkeep (`/tmp/coin_post_73094_result.json`). |
| `73170` | Muddle transmuted for Tavern from its five legal MV2 candidates; Braingeyser was drawn and Efreet cast. An x70 post-board replay was stopped after about 45 seconds of enumeration; no activation result is claimed. |
| `73186` | Recruiter fetched a second physical Tavern; Fiery's target menu included own creatures and the preexisting opponent Spirit. One win followed by a loss caused no damage/riders and exactly two Tavern Treasures. |
| `73178` | Thumb/Stitch chose a winning flip and gave an extra own turn without an opponent draw; Fiery's two raw Thumb flips both lost at flip 1, leaving Efreet alive. |
| `73019` | One-land Gamble found Mountain and randomly discarded one Muddle; the other Muddle transmuted for Thumb. |
| `73106` | **Won T5:** Gamble found Tavern but discarded Efreet; second Efreet phased out after x20, returned on Stitch's extra turn, and x20 more flips brought Chance to 12 luck counters (`/tmp/coin_post_73106_result.json`). |
| `73161` | **Won T5:** pure Chance/Efreet backup without Tavern. Efreet lost its first flip and entered graveyard, but all 30 queued flips resolved, with 14 wins and 14 Chance luck counters (`/tmp/coin_post_73161_result.json`). |
| `73289` | Tavern and Efreet were cast by T3 with Braingeyser in hand; x1–x128 human options were available. The wide post-board menu was left unexpanded while the analyzer ran. |

The source-matched full unit suite passed 4,685 cases (`/tmp/coin_gamble_fulltest.out`). Root's post-filter runtime verification passed mismatch checks in both arms for `72008 72041`, play invariants over 276 decisions in two games, and static coverage/fields/wiring/provider checks (`/tmp/coin_gamble_verify_runtime.out`). The dynamic viewer sweep needs the still-missing baseline profile, and suite tiers are absent. The final land-refined exact scoring game 1 (seed `3001002`, index 1, d5/b20) won T6 with one extra turn in 319.65 CPU seconds, peak 266,008 KiB (`/tmp/coin_gi1_gamble_final.{out,err}`); this is one game, not a cost-gate pass.

**Handoff:** `/root` retains the Coin analysis and cost gate. Its source-matched PGO Stage 4 1,000-game analyzer is running under PID `1262285`, command `taskset -c 0-15 env MTG_MEM_BUDGET_MB=2048 MTG_RSS_CAP_GB=14 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic --offline`, stdout `/tmp/coin_analyze_gamble_16.json`, stderr `/tmp/coin_analyze_gamble_16.log`, completion waiter cell `4664`. Sweep owner `/root/coin_play_sweep` had an active goal, 30-minute timer cell `645`, two-hour timer cell `646`, and acknowledged same-type standby `/root/coin_backup`; these cover only this completed correctness sweep. Next analysis action belongs to root: inspect the analyzer output and profile, run the profile-dependent verification, and resolve the suite cost gate. Root owns all source/build changes and all other ledger sections.

**02:47 UTC pooled-cost timeout:** The one-core d3/b10 20-game probe reached its 1,800-second timeout without an aggregate result (`/tmp/coin_pooled_cost_3003.{out,err}`). It reported individual slow games at 103.67 seconds (seed 3003, turn 6), 273.73 seconds (seed 3004, turn 6), and 106.07 seconds (seed 3006, turn 5); maximum RSS was 3.47 GiB. The suite rule pools core time over a searched shape's games and then takes the maximum shape average. These three completed games alone total 483.46 core-seconds, giving any complete 20-game result from this probe a lower bound of 24.17 seconds/game, above the pinned 18.75-second ceiling even if every other game cost zero. This is still a provisional shape, not the formal same-run Coin-versus-Hinata gate; the partial probe cannot establish its actual average or win rate. It was pinned to one core, separate from the build and the other agents' jobs; no resource contention was observed.

**02:53 UTC self-draw X trial rejected:** A same-binary, one-core-per-arm d3/b10 A/B of `MTG_COIN_DRAW_SMALL=0/1` preserved the main-line seed 72041 turn-4 win (0.38/0.29 seconds). On slow seed 3003/game 0, both arms won turn 6; work changed 1,279,248→1,266,865 units and wall changed 110.55→108.81 seconds, within run noise and far above the admission limit (`/tmp/coin_drawsmall_{72041,3003}_{0,1}.{out,err}`). The trial reduces only self-targeted Braingeyser X choices, so its tiny effect shows that this axis is not the dominant search cost on that case. The source change is rejected; final source/binary freshness requires reverting it and rebuilding.

**02:57 UTC greedy-space reduction rejected:** With the self-draw trial disabled, `MTG_SOLVE_SPACE_CAP=4096` preserved seed 72041's turn-4 main-line win but kept seed 3003/game 0 at turn 6, increased work from 1,279,248 to 1,360,996 units, and took 112.29 seconds (`/tmp/coin_greedyspace4096_{72041,3003}.{out,err}`). The default greedy cap is 16,384 positions; a fourfold tighter cap did not reduce this slow case's cost. This was an environment-only A/B; no source change was adopted. The source-fresh `mtg`/`mtg-test` rebuild continues.

**03:18 UTC source-fresh verification and next run:** The restored Release build completed (`/tmp/coin_final_restored_build.log`). Its full unit suite passed 4,685 cases and 3,776,910 assertions with no failures (`/tmp/coin_final_restored_tests.log`). Source remains clean. A source-matched PGO build is running under PID 1241395 (cell 4398; `/tmp/coin_final_pgo_build.log`) with six compiler jobs for memory and 32 training workers. On success, run Stage 4: `taskset -c 0-31 env MTG_MEM_BUDGET_MB=8192 MTG_RSS_CAP_GB=12 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic` and save stdout/stderr separately. The analyzer includes a later discard-evidence phase; the baseline profile is written after card scoring. Do not touch `test/ref_bench.json`, `build.lock`, or `run4.pid`; they belong to another agent. The owner goal and timer cells 3613/3410 remain active, with `/root/coin_backup` monitoring through its own timer.

**03:34 UTC baseline analyzer launched:** The PGO build completed and stamped source tree `d8b6fbb89c45bf29eb6dc61d2aaaafbdd702634e`, matching `git rev-parse HEAD:src`; the tree has no dirty `src/` files. The exact Stage 4 command above is running as Python PID 1246875 / PGO `mtg-analyze` PID 1246897, with stdout `/tmp/coin_analyze_final.json`, stderr `/tmp/coin_analyze_final.log`, and active-turn completion waiter cell 4435. The log confirms `Card scores (1000 games, depth=5)` on the PGO executable. Inspect and commit the generated `decks/Coin Flip/Coin Flip.profile.json` after scoring, then run the profile-dependent verification. The script's later discard analysis may continue after the profile is written. The owner and backup timers remain active.

**03:36 UTC analyzer memory retry:** The 32-worker launch exited 137 after 46/1000 games were dispatched: its watchdog measured 13.05 GiB RSS above the 12 GiB cap (`/tmp/coin_analyze_final.log`). This is an explicit memory constraint on the 23 GiB host, not a completed profile. The same fixed-seed PGO run was restarted with affinity CPUs 0–15 (16 workers), `MTG_MEM_BUDGET_MB=8192`, and `MTG_RSS_CAP_GB=14`: `taskset -c 0-15 env MTG_MEM_BUDGET_MB=8192 MTG_RSS_CAP_GB=14 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic > /tmp/coin_analyze_final_16.json 2> /tmp/coin_analyze_final_16.log`. Python PID 1247135 / PGO analyzer PID 1247155; completion waiter cell 4440. Watch memory and the log. Continue to generated-profile verification once scoring finishes; do not treat this running process as completion.

**03:39 UTC analyzer memory escalation:** The 16-worker run exited at 14.06 GiB after 26 games were dispatched (`/tmp/coin_analyze_final_16.log`); eight workers exited at 14.03 GiB after 14 dispatched (`/tmp/coin_analyze_final_8.log`); four workers with a 4 GiB engine budget exited at 14.10 GiB after six dispatched (`/tmp/coin_analyze_final_4.log`). The cap prevented host exhaustion each time. A one-worker, 2 GiB-budget diagnostic ran for 120 seconds at about 264 MiB RSS, then timed out before its first game completed (`/tmp/coin_analyze_one_diag.log`). The same fixed-seed PGO analyzer is now running with two workers and 2 GiB engine budget: `taskset -c 0-1 env MTG_MEM_BUDGET_MB=2048 MTG_RSS_CAP_GB=14 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic > /tmp/coin_analyze_final_2.json 2> /tmp/coin_analyze_final_2.log`. Python PID 1248046 / analyzer PID 1248067; completion waiter cell 4455. This worker cap is forced by measured memory, not by background agents. Watch RSS and scoring progress; if it also crosses the cap, inspect the search-state allocations before another full pass.

**03:46 UTC single-game memory diagnosis:** The two-worker analyzer also exited 137 after about 20 seconds with only scoring games 0 and 1 in flight (`/tmp/coin_analyze_final_2.log`); the preceding two-worker command is no longer running. Scoring game 1 alone is reproducible with PGO `mtg`, `--seed 3001002 --game-index 1 --games 1 --max-turns 8 --depth 5 --budget-ms 20 --threads 1`. With a 2 GiB cache budget and 14 GiB RSS watchdog, it reached 14.03 GiB in 17 seconds (`/tmp/coin_score_gi1_repro.{out,err}`). A 4 GiB-capped minor-fault profile (`/tmp/coin_mem_perf.data`) points to `AppendSubdecisionAxes` copying `TurnSolver::Plan` and `Action`, not to cache storage. `MTG_AXES_MEM_TRACE=1` captured 312,768 plans already present at the turn-5 post-breakpoint/axis entry, consuming about 1.4 GiB, before expansion exceeded 4 GiB (`/tmp/coin_score_gi1_axmem.err`). The prior completed turn-5 post-combat enumeration had 2,212 plans, 1,950 involving a tutor. The oversized next enumeration has not finished, so the exact axis multiplier is still unknown. A single-core `MTG_SOLVE_GROUP_CAP=4` replay is running under PID 1249232 / waiter cell 4487, output `/tmp/coin_score_gi1_cap4.{out,err}`; at 03:46 it remained near 241 MiB RSS after 1m45s. The generic cap 3 has already delayed the key main-combo seed 72041 T4 to T7, so this is a diagnostic, not an accepted policy. The baseline profile and suite admission remain blocked by this plan explosion.

**03:51 UTC isolated breadth and Gamble experiment:** The cap-4 replay completed in 258.90 seconds wall time, with maximum RSS 387,184 KiB and a turn-8 win (`/tmp/coin_score_gi1_cap4.{out,err}`). It prevents the memory spike on this seed but is much too slow for the suite cost gate and may suppress earlier combo lines. Disabling the tutor axis on the same seed with default group cap stayed below 285 MiB through 90 seconds but did not finish (`/tmp/coin_gi1_notutor.{out,err}`); that changes the play trajectory and is diagnostic only. The turn-5 hand includes Gamble, whose unrestricted tutor target axis can clone a large base plan for every remaining card name. A default-off `MTG_COIN_GAMBLE_PIECES` experiment now filters autonomous Gamble target candidates to missing Tavern, Efreet, and Braingeyser, plus Chance when Efreet is held and Thumb when Stitch/Fiery is held. Human play and the unpruned tutor audit keep every legal target. `./build.sh release` is running (`/tmp/coin_gamble_build.log`, waiter cell 4513); after it finishes, replay exact scoring game 1 with the flag on and the default group cap under a 4 GiB RSS watchdog. This is an unaccepted source experiment.

**03:54 UTC paired Gamble memory result and land exception:** The first experimental Release build completed. On exact scoring game 1 at depth 5/budget 20 and the default eight-group cap, `MTG_COIN_GAMBLE_PIECES=0` reproduced the 312,768-plan turn-5 entry and exceeded the 4 GiB watchdog in 6.35 seconds (peak 4,828,880 KiB; `/tmp/coin_gi1_gamble0.{out,err}`). With the flag on, the paired replay is still running (PID 1251097, waiter cell 4520), below 200 MiB after two minutes (`/tmp/coin_gi1_gamble1.{out,err}`). The main-line seed 72041 still wins on turn 4 in both arms. The Codex-play backup seed 72127 had used a turn-1 Gamble to fetch Mountain, so the experiment now leaves Gamble's full legal menu when fewer than three lands are in play. A second Release build containing that exception is running (`/tmp/coin_gamble_build2.log`, waiter cell 4531). The running paired replay uses the first build; rerun affected cases with the second build before acceptance. No profile or suite cost pass exists yet.

**04:00 UTC Gamble policy refinement and cost probes:** The second Release build passed, and filtered search kept the Muddle→Braingeyser seed 72008 at turn 5 and Recruiter main-line seed 72041 at turn 4. Filtered autonomous seed 72127 did not finish within a three-minute, one-core diagnostic (`/tmp/coin_chance_gamble1.{out,err}`); its earlier Codex-play Chance backup remains valid, but this adds no search-performance claim. The original filtered scoring game 1 has stayed below 400 MiB for eight minutes and is approaching its 10-minute timeout; it has not yet produced a win turn. A group-cap-6 filtered arm preserved seed 72041's turn-4 win and is separately running exact scoring game 1 (`/tmp/coin_gi1_gamble1_cap6.{out,err}`, waiter cell 4547). The Gamble rule has been switched default on, with a further refinement: at three or four lands, preserve one available colour-fixing land target so Gamble can still build Braingeyser's double-blue mana. A final Release build is in progress (`/tmp/coin_gamble_final_build.log`, waiter cell 4555); the land refinement was edited after build launch, so an incremental rebuild is required before final verification. This source change is not committed yet.

**04:02 UTC filtered scoring game completed:** The first-build, eight-group Gamble filter won exact scoring game 1 on turn 6, with one extra turn, in 553.76 seconds wall time and peak RSS 671,180 KiB (`/tmp/coin_gi1_gamble1.{out,err}`). Its unfiltered paired arm hit the 4 GiB watchdog in 6.35 seconds before a result. This strongly supports the Gamble target fan as the memory multiplier and shows the filter can retain a productive line. The filtered game is still far too expensive for suite admission; a completed result on one seed is not a cost-gate pass. The final policy adds early land access and one colour-fixing land option; it needs its own build and replay before shipping. The cap-6 arm remains running, and the profile remains absent.

**04:03 UTC cap-6 result and source-fresh build:** The filtered cap-6 exact scoring-game arm reached its five-minute diagnostic timeout with no game result (`/tmp/coin_gi1_gamble1_cap6.{out,err}`). It preserved the Recruiter seed 72041 T4 but has not demonstrated a useful speed gain over the default cap 8, so the global eight-group setting remains. `touch src/ai/DecisionProviders.cpp && ./build.sh release` is running (`/tmp/coin_gamble_final_rebuild.log`, waiter cell 4569) to make compilation of the final land-refined default-on Gamble policy certain. Once complete, run main-line and backup checks, build/run the source-matched full unit suite, then commit the source and build PGO before any long analyzer. The original paired memory result is on the first filter version; the final version remains unverified.

**04:05 UTC final-policy verification launched:** The source-certain Release rebuild completed (`/tmp/coin_gamble_final_rebuild.log`). The final default-on Gamble policy retains Recruiter seed 72041 at T4 and Muddle seed 72008 at T5 at depth 5/budget 20. The source-matched full `mtg-test` target was built and its suite is running (`/tmp/coin_gamble_fulltest_build.log`, `/tmp/coin_gamble_fulltest.out`, waiter cell 4580). An exact final-policy scoring-game replay is running on one core with 2 GiB engine budget, 4 GiB RSS watchdog, and 15-minute timeout (`/tmp/coin_gi1_gamble_final.{out,err}`, timeout PID 1254270, waiter cell 4581). Check its win turn, wall time, and peak RSS before relying on the final filter for Stage 4. The profile and suite cost gate remain pending.

**04:07 UTC final-policy unit pass:** The rebuilt full `mtg-test` passed 4,685/4,685 cases and 3,776,910/3,776,910 assertions (`/tmp/coin_gamble_fulltest.out`). Source-matched main-line seeds 72041 and 72008 remain T4 and T5. The Gamble filter is adopted as a memory-safety and combo-search improvement, with `MTG_COIN_GAMBLE_PIECES=0` as the A/B hatch; the final scoring replay is still running and will verify the precise land-refined build. The filtered eight-group game on the earlier version took 553.76 core-seconds, so this change does not meet the suite cost gate by itself. Commit the source and ledger, then build PGO from the committed source before a long Stage 4 retry.

**04:08 UTC committed filter and PGO build:** The final Gamble policy and ledger were committed as `14eb69f75` after the full unit pass. A source-matched PGO+LTO build is running with `PGO_COMPILE_JOBS=6 PGO_THREADS=32 ./build.sh pgo`, stderr/stdout `/tmp/coin_gamble_pgo_build.log`, completion waiter cell 4591. The final Release replay (timeout PID 1254270, engine PID 1254272, waiter cell 4581) continues on one core under a 4 GiB watchdog; its timing may share the host with PGO training and should not be used as a clean wall-time A/B. On PGO completion, confirm `build/PGO/SRC_TREE` equals `git rev-parse HEAD:src`, then retry 1,000-game Stage 4 with a memory-safe worker cap. The previous cap-8 filtered exact game peaked at 671 MiB, so 16 workers under a 14 GiB RSS cap is a reasonable first retry; monitor for rare larger games and do not claim a profile until it is written.

**04:36 UTC Stage 4 progress:** The PGO+LTO build completed; `build/PGO/SRC_TREE` and `git rev-parse HEAD:src` both equal `4e50069c2ff3679fc86607e429804502b0a0e9f3`, and `scripts/engine_bin.py` selected PGO+LTO. The fixed-seed 1,000-game analyzer now runs under PID `1262285`, waiter cell `4664`, with the exact command and output paths in the post-Gamble Codex-play handoff above. It logged `Card-score progress: 50/1000 games` at about 10.5 minutes, including slow game 0 (617.27 seconds) and game 1 (381.06 seconds); RSS fluctuated between about 3.5 and 6.1 GiB, below the 14 GiB cap. The profile is not written yet. The 16-seed post-filter Codex-play sweep completed clean and was committed as `aeb40cc89`; it found a main combo T3 win and three Chance Encounter backup wins. Keep the analyzer running, inspect its final profile/JSON, then run profile-dependent viewer verification and the cost/suite gates. Other-agent files `test/ref_bench.json`, `build.lock`, and `run4.pid` remain untouched.

**04:53 UTC analyzer memory and CPU check:** Card scoring reached 100/1000 games at about 21.6 minutes; the process remains live near 30 minutes with game indices beyond 125 dispatched. The RSS watchdog gave its informational three-quarter warning at 10.74 GiB, with 119 games dispatched and 16 in flight. It does not reclaim memory; RSS fell naturally as games finished, and the hard abort remains 14 GiB. A 12-second live `perf` sample (`/tmp/coin_analyzer_live_perf.data`) attributed about 30% of cycles to `TapForCostBacktrackWorker` and 13% to `TapForCostSharedOnceImpl`, consistent with the earlier Release profile. No source change is made during this fixed-recipe analyzer run. If it hits the hard cap (exit 137), retry with fewer workers after inspecting the logged in-flight game indices; do not claim a profile from partial output.

**05:25 UTC one-hour analyzer check:** PID `1262285` remains live after one hour, with all 16 workers consistently using their assigned cores and RSS about 4.1 GiB at this check. The log has passed game index 147 but has not yet reported `150/1000` completed; several in-flight games lasted 17–29 minutes (game 115: 1,645 s, 142: 1,100 s, 135: 1,748 s). A roughly nine-minute completion pause ended when game 115 finished, so the process was computing rather than stalled. RSS has fluctuated about 4–10.7 GiB and returned below 5 GiB after hard games completed; no 14 GiB abort. The other low-CPU background work has not visibly reduced analyzer utilization. Keep the source and PGO build fixed for this run. On completion, inspect the generated profile, run profile-dependent viewer verification, then measure the cost gate; the earlier 18.75-second-per-game limit is not met by the current partial sample, and the suite tiers remain absent. Standby `/root/coin_backup` has acknowledged the handoff and remains read-only; root waiter cell `4664` and continuity timers `3613`/`3410` remain active.

**06:06 UTC hard-game and isolated memo experiment:** The primary fixed-seed analyzer (PID `1262285`, waiter `4664`) remains live at about 1h42m and ~16 cores, RSS about 4.2 GiB. It has dispatched past index 161; game 15 completed after 3,731 s and game 150 after 1,807 s, but no `150/1000` completed marker has appeared because older games remain in flight. A second 10-second `perf` sample of the hard-game stretch (`/tmp/coin_analyzer_hard_perf.data`) attributed 76.19% of cycles to `TapForCostBacktrackWorker`. To test the likely >64-source memo boundary without changing this source-matched run, root created isolated worktree `/tmp/mdt-coin-memo` on branch `wip/coin-memo-128`. Its uncommitted two-file experiment (`src/core/SpellEffects.{h,cpp}`) extends the exact failure-memo mask to 128 source candidates for Coin Flip only, flag `MTG_COIN_TAP_MEMO128=0` restoring the 64-source gate. The isolated Release build passed (`/tmp/coin_memo128_build2.log`). Paired exact scoring-game-1 replays (seed 3001002, index 1, depth 5/budget 20, one spare core each, 480-second bound) are running with flag off/on as PIDs `1282927`/`1282928`, sessions `78250`/`17961`, outputs `/tmp/coin_memo128_{0,1}.{out,err}`. Compare outcome, runtime, and memory; run correctness tests if promising. Do not merge or ship the experiment from this checkpoint. Backup `/root/coin_backup` has acknowledged both the main run and the isolated experiment and remains read-only.

**06:14 UTC memo trial update:** Both isolated scoring-game-1 arms reached their 480-second bound without a result: flag-off peak 263,328 KiB and flag-on peak 264,000 KiB (`/tmp/coin_memo128_{0,1}.err`). That gives no evidence to adopt the 128-source memo experiment; even the flag-off isolated build is slower than the earlier 319.65-second main Release run, so the changed key shape may carry overhead. A more targeted flag-on replay of the primary analyzer's game 15 is running on spare CPU 18 (seed `3001016`, index 15, depth 5/budget 20, 900-second bound, PID `1283633`, session `61277`, output `/tmp/coin_memo128_gi15.{out,err}`). The primary game 15 took 3,731 seconds. Treat the >64-source explanation as a hypothesis until this replay finishes; do not change the primary source or analyzer. At this check the analyzer was still at full 16-core utilization with ~4.5 GiB RSS and no 150-game progress marker.

**06:23 UTC memo trial rejected:** The targeted game-15 flag-on replay also reached its 900-second bound without finishing, peak 644,616 KiB (`/tmp/coin_memo128_gi15.err`). The main analyzer's game 15 needed 3,731 seconds, so this bound cannot exclude a later benefit, but the experiment produced no demonstrated speedup on either tested game and the enlarged memo key appeared costly on game 1. Leave the isolated worktree unmerged and do not use it for the baseline profile. The primary analyzer remains live at ~16-core CPU and ~4.47 GiB RSS, with no new completion after game 150; the backup agent is monitoring. No source changes were made in the main worktree.

**06:30 UTC memo-cap A/B closed:** On the source-matched PGO+LTO binary, paired one-core scoring-game-1 replays (`3001002`, index 1, d5/b20) with `MTG_TAP_MEMO_CAP=1` and `=0` produced byte-identical stdout and the same 22,173,083 search units. The current default-on arm took 375.77 seconds, peak 259,708 KiB; off took 378.97 seconds, peak 258,420 KiB (`/tmp/coin_memo_cap_{1,0}.{out,err}`). This setting does not explain the pathological Coin Flip cost on that game; leave it unchanged. The primary analyzer continues unchanged.

**06:50 UTC payment-cost probes:** A 30-second `MTG_TAP_STATS=1 MTG_TAP_BIG_DUMP=1000` replay of analyzer game 15 (`/tmp/coin_tap_small_gi15.err`) caught repeated *successful* full-pool payment solves of 1,172–6,617 backtracker nodes on turn 7, mostly costs around `{2}{U}{U}{R}{R}` and `{3}{U}{U}{U}{R}{R}{R}` on a board with about 50 Tavern Treasures. The existing Coin Flip source candidate cap already admits at most the mana value's worth of eligible identical Treasures per solve, so an additional identical-token cap is not a new fix. `MTG_FLOW_ORDER=1` (bare and scarcity modes) made the exact PGO scoring game 1 slower at 391.95/394.88 seconds versus 375.77 seconds default, all winning turn 6 (`/tmp/coin_flow_order_{bare,scarce}.err`); its game-15 replay timed out at 900 seconds, peak 633,788 KiB (`/tmp/coin_flow_order_gi15.err`). Leave flow order off. A 128 MiB tier-two overflow cache raised game-1 mana-cache hits from 19,269 to 42,868 and eliminated 57,696 refused stores, but still took 379.57 seconds (turn 6), compared with 375.77 seconds at 32 MiB (`/tmp/coin_tier2_128mb_gi1.err`). A bounded game-15 cache replay remains in progress at `/tmp/coin_tier2_128mb_gi15.err`. No setting has demonstrated a meaningful speed gain yet; the fixed analyzer remains live with 16 active cores and ~4.47 GiB RSS, still below 150/1000 completed games.

**07:01 UTC search-width and cache trial closed:** The 128 MiB tier-two game-15 replay timed out at 900 seconds, peak 653,948 KiB (`/tmp/coin_tier2_128mb_gi15.err`), so no cache increase is adopted. `MTG_SOLVE_GROUP_CAP=4` shortened scoring game 1 from 375.77 to 255.99 seconds but delayed the known Recruiter combo seed `72041` from turn 4 to turn 6 and changed game 1 from one extra turn to two; reject that quality loss. Cap 6 preserved Recruiter `72041` at turn 4 and Muddle `72008` at turn 5 in short probes, and Chance seed `72037` won on turn 5, but exact scoring game 1 exceeded a 480-second bound without result (peak 601,868 KiB) and Chance seed `72127` exceeded 240 seconds without result (`/tmp/coin_cap6_*.{out,err}`). It is not a measured cost improvement, so retain the provider's cap 8. The primary Stage 4 analyzer remains the only active deck run at this checkpoint, still live at ~16 cores and ~4.47 GiB RSS after about 2h36m; no new completion has logged since game 150. Backup `/root/coin_backup` independently confirmed all 16 worker threads runnable and continues its 30-minute timer. The profile and suite gates remain pending.

**07:14 UTC payment-policy check closed:** A source-matched PGO scoring-game-1 replay with `MTG_PAY_PAIN_LAST=0` won on the same credited turn 6 with one extra turn, byte-identical stdout to the current arm, but took 382.70 seconds versus 375.77 seconds default and executed 23.11 million versus 22.17 million search units (`/tmp/coin_painlast_off_gi1.{out,err}`). Leave the default on. No probed setting has improved cost without harming a known combo line. The primary analyzer is still active at ~16 cores, ~4.47 GiB RSS after about 2h49m, without a new completion since game 150. Continue its fixed run; on completion inspect the profile and run dependent verification. If this cohort remains intractable, investigate the underlying repeated payment work with a source-level fix rather than treating these heuristic toggles as adopted.

**07:20 UTC near-three-hour hotspot check:** The analyzer log's last write was 05:52:22 UTC (game 150, 1,807 seconds); its 16 workers are still runnable at ~16 cores and RSS remains 4.47 GiB, so this is an active but exceptionally long payment-search cohort. A fresh 10-second `perf` sample (`/tmp/coin_analyzer_3h_perf.data`, 15,824 samples, no lost samples) put **91.05% of sampled cycles** in `TapForCostBacktrackWorker`, up from 76.19% in the earlier hard-game sample. This strongly localizes the current stall to exact mana-payment search, but does not by itself identify a safe shortcut. The fixed analyzer remains untouched while it runs. Backup `/root/coin_backup` continues its verified 30-minute checks; root goal, 30-minute and two-hour timers, and completion waiter remain active.

## Claude handoff — 2026-12-09 08:08 UTC

**Objective and ownership.** The user requested a local handoff to a Claude agent because Codex usage is low. Claude should take ownership of completing Coin Flip analysis and verification. This section supersedes earlier statements that analyzer PID `1262285` or Codex waiters are live. No push is required; this handoff is committed locally. The Codex goal remains incomplete. Read `CLAUDE.md` and applicable authoritative `.claude/skills/*.md` before continuing, especially `analyze-deck.md`, `mtg-ai.md`, `regression-testing.md`, and `claude-play.md` if running an external-play sweep.

**Current shipped state.** Main branch `phase-1-2-deck-analyzer` at `5f62088ed` before this handoff commit has the implemented card rules, per-physical-card coin-flip tapes, combo lines, and final Gamble filter. Main source tree `4e50069c2ff3679fc86607e429804502b0a0e9f3` matches `build/PGO/SRC_TREE`. Coverage is 19/19 cards, Scryfall costs 12/12, field audit 1012, and static play-viewer/wiring/provider checks pass. The source-matched full Release suite passed 4,685 cases and 3,776,910 assertions (`/tmp/coin_final_restored_tests.log`). Main-line seeds 72041 (Recruiter, turn 4) and 72008 (Muddle, turn 5), backup Chance seeds 72037 (turn 6) and 72127 (turn 7), and Thumb/Stitch/Fiery, Yusri, and Krark-copy paths have been exercised. The post-filter Codex-play sweep covered 16 distinct seeds with four wins and zero correctness/unresolved flags; see the sweep section above. `verify_deck.py --seeds '72008 72041' --games 1 --no-network` passed mismatch and 276 play-invariant decisions; dynamic viewer verification awaits a profile.

**Interrupted analyzer and cost gate.** The fixed PGO Stage 4 command was `taskset -c 0-15 env MTG_MEM_BUDGET_MB=2048 MTG_RSS_CAP_GB=14 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic --offline > /tmp/coin_analyze_gamble_16.json 2> /tmp/coin_analyze_gamble_16.log`. It ran with stable RSS around 4.47 GiB and dispatched past game 161, but pathological in-flight games prevented the 150/1000 completion marker; game 15 took 3,731 seconds. The VS Code reload interrupted the turn around 08:05 UTC and killed analyzer PID `1262285` and its waiter. PID is absent and JSON output is empty. There is **no baseline profile** and no live Coin Flip analyzer or scoring process to await. A 10-second perf sample at 07:20 put 91.05% of 15,824 cycles in `TapForCostBacktrackWorker` (`/tmp/coin_analyzer_3h_perf.data`), with no evidence that other low-CPU background jobs interfered. Final-policy scoring game 1 (seed 3001002, index 1, depth 5/budget 20) won turn 6 in 319.65 seconds on Release and 375.77 seconds on PGO. A partial pooled depth-3/budget-10 probe already gives a lower bound of 24.17 seconds per game, over the pinned 18.75-second three-times-Hinata admission ceiling. This is not the formal same-run gate, but performance is the immediate blocker. Do not add Coin Flip to the regression suite, or start value-leaf/mulligan stages, until the cost gate passes.

**Isolated experiments after the last checkpoint.** Detached worktree `/tmp/mdt-coin-skip-tapped` at `5f62088ed` holds two **uncommitted, unadopted** source changes: `src/core/SpellEffects.cpp` and `src/ai/TurnSolver.cpp`. The first adds `MTG_COIN_SKIP_TAPPED_CANDS`, default on, to omit tapped Coin Flip mana candidates at payment entry. Short seeds 72041/72008/72037 were byte-identical, but paired exact scoring game 1 improved only 561.47 to 537.85 seconds; game 15 timed out in both arms at 900 seconds and depth-3/budget-10 at 360 seconds. Do not merge this change on present evidence. The second adds experimental `MTG_COIN_GROUP4_TREASURE_THRESHOLD`, default 0 (off): when Coin Flip's active player has at least the threshold number of Treasures, cap the search group at four rather than the provider's eight. All its A/B probes used `MTG_COIN_SKIP_TAPPED_CANDS=0` to isolate the lever. Threshold 12 preserved Recruiter 72041 turn 4, Muddle 72008 turn 5, Chance 72037 turn 5, and main-combo 73036 turn 4; Muddle CPU fell from 29.86 to 8.94 seconds. Threshold 6 also preserved Recruiter and Muddle in short probes. Earlier *global* cap 4 delayed Recruiter 72041 from turn 4 to turn 6. Full-depth scoring game 1 and game 15 threshold 0/12/6 comparisons were killed by the reload before finishing; `/tmp/coin_group4_gi{1,15}_{off,on,t6}.{out,err}` contain no outcomes. The isolated Release build compiled, but its `mtg-test` build stopped with 29/287 compilation units remaining and has not passed tests. No speed or quality conclusion for the conditional cap is yet warranted. An older isolated worktree `/tmp/mdt-coin-memo` contains a rejected 128-source payment-memo experiment; see prior entries.

**Next actions.** Inspect the isolated diff; resume its Release test build and run a representative correctness/cost A/B for the conditional Treasure threshold, including exact full-depth scoring games 1 and 15 and the known early combo seeds. If it gives a defensible gain without quality loss, port only the `TurnSolver.cpp` change to main and reverify; otherwise investigate repeated successful mana-payment search directly. Rebuild source-matched PGO before another long analyzer run. Complete Stage 4's 1,000-game card scoring/profile and Stage 5 profile-dependent mismatch, multi-depth, and play-viewer verification. Measure the formal same-run three-times-Hinata cost gate before suite admission. Preserve the user's priority: search Muddle/Recruiter into Tavern Scoundrel, Frenetic Efreet, and Braingeyser; Chance Encounter is backup; Krark's Thumb supports Stitch in Time and Fiery Gambit; coin results stay assigned per physical card. Main-worktree `test/ref_bench.json`, `build.lock`, and `run4.pid` belong to another agent and must not be changed for this task.

## Claude session — 2026-12-09 (checkpoint before compaction)

**Root cause found for the payment hotspot (a correctness defect, not just cost).** In `TapForCostBacktrackWorker` (`src/core/SpellEffects.cpp`, per-source loop ~L5195) a source's colours come from `def->params.produces`, except for reflecting / graveyard-legend / controlled-subtype / etb-colour / mana-counter shapes. A pay-sac Treasure (`IsPaySacSource`, which *requires* `produces.empty()`) therefore falls into the `produces.empty()` branch (~L5703) and adds **{C} only**. `EffectiveProduces` (SpellEffects.h ~L52770) and the greedy payer treat it as any colour (`wild`), so the two payers disagree: the backtracker can never pay a coloured pip with a Treasure. Evidence: an instrumented `[tap-big]` dump (pre-solve tapped state marked `(T)`, newly tapped `(NEW)`) of scoring game 15 (seed 3001016, gi 15, d5/b20) shows batch-prepay solves of `{2}{U}{U}{R}{R}` (MV 6) that tapped **50 Treasures plus five U/R lands** (log: `logs/coin-claude/g15_dump.err`). The DFS cracks Treasure after Treasure for useless {C} until it reaches the turn's later-played lands. That also explains the old diagnostic's "PREPAY OVER-TAP 19.4 surplus mana per accepted prepay" and the 600–6,600-node successful solves. The 50 Treasures are *not* `fresh_hold_exempt`, so `MTG_COIN_TREASURE_SRC_CAP` never capped them.

**Planned fix (not yet written):** in the worker, resolve a pay-sac source's colours through `EffectiveProducesFor` (pinned-colour sac sources such as Eldrazi Spawn keep their one colour). Preferably book a plain any-colour one-mana tap as a single `wild` unit (CanPay/PrepayColoursFit already accept plain `wild`; no `wild_c`), which removes the colour branching losslessly. Then audit the sibling bounds for the same omission: the flow oracle's colour set (~L3943–3990, which also reads `def->params.produces` and credits an empty one as {C}), `SourceColorCapLive`, `SourceMaxNetLive`, and the mana-cache key. A further lossless idea, still unbuilt: skip a generic-only-colour branch once the floating pool's generic-only units already cover `cost.generic`. It is sound only when no candidate consumes floating mana (filters, ramp filters, Three Tree feeders, untap bursts) and there are no hybrid pips. This change is general (every Treasure deck: Mirrorwing, Gold Rush and others), so it is a play change: unit test, smoke, slower-game audit, accept.

**State.** Worktree `.claude/worktrees/coin-pay` (detached at `efbe7f986`) holds only a diagnostic edit to the `[tap-big]` dump (pre-solve tapped marks, `[fx]`/`[eaten]` flags); its `mtg` is built. The baseline `perf record` of scoring game 1 on main `build/Release/mtg` (seed 3001002, gi 1, d5/b20; output `build/scratch/claude-coin/g1_base.{out,err,perf.data}`) is running as my own experiment. No Coin Flip analyzer is running. The Codex `/tmp/mdt-coin-skip-tapped` experiments are superseded by this finding; do not port them. Branch is 60 commits ahead of / 347 behind origin, all unpushed; landing will need the push queue plus rebase, rebuild and smoke.

**Next:** implement the Treasure-colour fix in the worktree, then add a unit test (Treasure pays {U} in the backtracker; no over-tap). Re-run game 15 and game 1 dumps/timings plus the known combo seeds (72041 T4, 72008 T5, 72037, 1011/gi10 T4). Then re-measure cost against the 18.75 s ceiling and resume Stage 4.

## Claude session — 2026-12-09 (Treasure-colour fix built and tested)

**Fix.** `wip/coin-paysac-colors` commit `fb3a85a10` in worktree `.claude/worktrees/coin-pay` (based on `efbe7f986`; binary `build/wt/coin-pay/Release/mtg`). The backtracker's worker, flow oracle (`TapFlowInfeasible`) and colour gate (`SourceColorCapLive`) now resolve a pay-sac source's colours through `EffectiveProducesFor` (any colour; a pinned `sac_for_mana_color` such as Eldrazi Spawn keeps its one colour). The worker's candidate list orders pay-sac sources last, matching the greedy's rank, as an order only. `MTG_BT_PAYSAC_COLORS=0` restores the old behaviour. The colour gate also had the defect: it credited a Treasure {C} only, so it would have pruned the payments the worker fix allows. The mana amount bound (`SourceMaxNetLive`) already credits 1. New unit test "backtracker: a Treasure pays a coloured pip, and lands pay before Treasures" passes, and fails under `MTG_BT_PAYSAC_COLORS=0`. Full `mtg-test`: 4,686/4,686 cases, 3,776,935 assertions pass.

**Replays (Release, single thread, `build/scratch/claude-coin/`).** d3/b10, base -> fix: 72041 T4 0.60 -> 0.48 s; 72008 T6 8.9 -> 8.4 s; 72037 T5; 72127 T5 50.6 -> 31.1 s; 1011/gi10 T4; 1014/gi13 T7 53 -> 47 s; 2003/gi1 T5 45.8 -> 32.8 s; 3003/gi0 **T6 3:57 -> T5 1:53**. Scoring game 1 (3001002/gi1, d5/b20): T6 both arms, 5:29.7 -> 5:25.3 (12-way loaded box). Scoring game 15 (3001016/gi15, d5/b20) on the fix: **won T5 in 2,554 s, 35.0M units, peak RSS 2.0 GB**. The baseline arm was still running past 48 min (the analyzer had it at 3,731 s). So the fix does not remove game 15's cost. A `perf record -g` of the fix arm on game 15 is running (`build/scratch/claude-coin/g15_fix2.perf.data`).

**Ground truth on this branch is stale independently of the fix.** Smoke+regression (`--both`, Release) on the fix arm: 401 passed, 48 failed, 1,966 d0 play-changed. A control showed the BASE binary reproduces the fix's digests on creature_giving/hinata/stuffy smoke d0 (e.g. creature_giving 5.5880/cd4c8984b95f91e6 on both arms, GT 5.5950/229a0aaf). The committed GT does not match this branch's own source, presumably because of the 61 unpushed local commits. Do not accept GT on this base. Isolate the fix by running the base binary over the same pooled manifest (`build/scratch/claude-coin/basetier/`), and re-validate after rebasing onto origin.

**Pre-existing hazard noted (not changed).** In `TapForCostBacktrackWorker`, `top_level` is `fail_memo == nullptr`. On a board with more than 64 sources the memo is never installed, so every recursion node is "top level". It rebuilds the thread-local candidate list the parent's loop is still iterating, re-runs the flow oracle, and rebuilds the dup chain. Coin Flip's Treasure cap admits one more Treasure per tapped one, so the child list can grow. With pay-sac sources ordered last that growth is a tail append, which is benign. A proper fix (top level = `src_cands == nullptr`) would also drop the per-node flow prune that keeps those boards tractable, so it needs its own measurement.

**Fix isolated against the base binary (same pooled manifest, 723 smoke+regression cases).** Only **12 cases** change digest, all Maze's End and Mirrorwing (the Treasure decks); every other deck is identical to base. Searched games slower: **one**, `mazesend_regression_d5_s2002` gi51 T5 -> T6 (single-run repro `--seed 2053 --game-index 51 --profile` reproduces it: base T5, fix T6). It **recovers at d8 b0** (T5). The d0 rows are net faster on all four moved d0 cases: slower are Maze's End gi250/gi418 and Mirrorwing gi463, gi716 and gi321 (T8 -> unwon); faster are eight games, including Mirrorwing gi681 T8 -> T5 and gi860 unwon -> T7. GT accept waits for the rebase onto origin (this base's GT is stale, above). Logs: `build/scratch/claude-coin/basetier/` (base) and `.claude/worktrees/coin-pay/test/logs/{smoke,regression}/` (fix).

**Game 15 after the fix is search-bound, not payment-bound.** `perf` of the fix arm: flat profile (greedy payer 4.2%, `BuildSimKeyBase` 3.1%; backtracker not in the top 15), 2,499 s, 35.0M units, won T5. The base arm was still running at 91 min.

**Where Coin Flip's per-game cost actually is (`MTG_TURN_CENSUS`, scoring game 1, fix binary, `build/scratch/claude-coin/census_g1.tsv`).** 131 decisions, 22.17M units, 312 s wall, **14.1 us/unit**. **42 of 131 decisions (32%) run to the 450K-unit work ceiling, 25x their 18,000-unit budget, and hold 86% of the wall.** The budget does not bind on these turns; the ceiling stops them. Site split: `la_cand` 53%, `rollout_step` 23%, `greedy_fallback` 22%. Example (census `explain` decision #0): **turn 1**, empty board, hand {Chance Encounter x2, Krark's Thumb, Mountain, Stitch in Time}. It cost 458K units / 4.2 s, with 213K plans emitted, 2.59M odometer steps, 175K rollouts, 371K pay calls, and 674K units of iterative-deepening waste over 4 passes. The worst decision (turn 3) emitted 555K plans and scored 405K deep-lookahead candidates in 2,408 lists. **Next lead:** find why a d5 lookahead from a one-land turn-1 board enumerates 200K+ plans. Likely suspects are the future-turn enumeration of the coin/Thumb/Chance cards and identical-card symmetry. Do not reach for budget or depth settings (play depth floor 5; the budget may re-price, never remove).

## Go-off route checkpoint (2026-12-09, Claude)

USER 2026-12-09: *"We need go-off heuristics for this deck. It is pretty easy to go-off when you have the three combo pieces."*

- WIP commit `c7e5cbc78` on `wip/coin-paysac-colors` (worktree `.claude/worktrees/coin-pay`, on top of the Treasure-colour fix `fb3a85a10`). It adds a fourth ComboRoute sibling, `DecisionProvider::CoinRouteEnabled` (CoinFlipProvider true; `MTG_COIN_ROUTE`, default on; `MTG_COIN_ROUTE_TRACE`).
- `coinroute::Run` (DecisionProviders.cpp) applies engine actions one at a time via `TurnSolver::CollectActionsForRoute` + `ApplyPlan`, in this order:
  1. optional land drop;
  2. cast or tutor Tavern (Muddle, Recruiter);
  3. cast or Recruiter Efreet;
  4. Efreet stack at the provider's largest offered count;
  5. Muddle transmute for Braingeyser;
  6. Braingeyser at the opponent for the lethal X.
- The trial runs on copies, trying no land first and then each land in hand. The action is emitted only if the opponent has lost. The apply is all-or-nothing.
- Wiring in TurnSolver.cpp:
  - emission in CollectActions after the equip route;
  - a verified cut in the EnumeratePlans host (land deferred, re-verify by apply) and in the SolveUncached host;
  - the greedy land fallback treats the route as owning the drop;
  - breakpoint canon off inside the route;
  - plan-cache context bits and the enum memo exclude in-route frames.
- Unit test: `test/unit/test_coin_route.cpp` (added to CMakeLists).
- **Next:**
  1. Finish the worktree build (`build/scratch_route_build.log` in the worktree) and fix compile errors.
  2. Build `mtg-test` and run `test_coin_route`.
  3. Replay `build/scratch/claude-coin/jobs3.txt` (`route_*`: 8 combo seeds at d3/b10, scoring g1 and g15 at d5/b20) against the `fix2_*` baselines; `MTG_COIN_ROUTE=0` is the control.
  4. Slower-game audit at d8 b0; then the cost re-measure toward the 3x gate.

### Go-off route: first replays (2026-12-09 ~12:00 UTC, Claude)

The route builds. Replays use 1 thread per game, run concurrently on one box, so compare `route` against `ctl` (same binary with `MTG_COIN_ROUTE=0`, run at the same time). The `fix2` column is the earlier, uncontended pre-route baseline. Each cell is win turn / wall.

| job | fix2 | ctl (route off) | route | route + memo |
|---|---|---|---|---|
| 72041/0 d3b10 | T4 / 0.5 s | T4 / 0.5 s | T4 / 0.4 s | T4 / 0.3 s |
| 72008/0 d3b10 | T6 / 8 s | T6 / 9 s | **T5** / 0.9 s | T5 / 0.4 s |
| 72037/0 d3b10 | T5 / 0.4 s | T5 / 0.3 s | **T4** / 0.4 s | T4 / 0.2 s |
| 72127/0 d3b10 | T5 / 31 s | T5 / 50 s | T5 / 55 s | T5 / 55 s |
| 1011/10 d3b10 | T4 / 0.9 s | T4 / 0.9 s | **T3** / 0.7 s | T3 / 0.5 s |
| 1014/13 d3b10 | T7 / 47 s | T7 / 75 s | *T8* / 94 s | T8 / 106 s |
| 2003/1 d3b10 | T5 / 33 s | T5 / 42 s | T5 / 61 s | T5 / 69 s |
| 3003/0 d3b10 | T5 / 113 s | T5 / 223 s | T5 / 163 s | T5 / 140 s |
| scoring g1 d5b20 | T6 / 325 s | T6 / 512 s | T6 / 467 s | T6 / 331 s |
| scoring g15 d5b20 | T5 / 2,555 s | (running) | **T4** / 419 s | **T4 / 277 s** |

- **Control is clean:** with the route off, every win turn and unit count matches `fix2` exactly. Units: 2003 463,447 and 72127 481,688 in both arms.
- **The memo is sound:** play is identical with and without it (2003: 962,001 units in both arms).
- **Cost:** wall tracks units. The route's own work is negligible: the traced 2003 game spent 0.26 s in trials and 0.22 s in applies, out of 68 s. Units move both ways:

  | game | units, route vs off |
  |---|---|
  | g1 | −15% |
  | 3003 | −25% |
  | 72127 | −4% |
  | 2003 | +108% (same turn, different line) |
  | 1014 | +53% |

  The route also wins a turn earlier on 4 of 10 games.
- **Slower game 1014/13:**
  - It **recovers at d8 b0**: both arms win T4 (`d8_{route,ctl}_1014`).
  - The game logs (`gl_{route,ctl}`) diverge on turn 4, before the route ever fires. The route arm casts Braingeyser on itself and Gambles for Krark's Thumb; the route-off arm Gambles for Efreet.
  - So the route causes no misplay. The budgeted search spends its units differently because its lookahead now sees route wins on T5 and later.
- **Bug found by the unit test, now fixed:** after the Efreet stack resolves, the Efreet has phased out (won flip) or been sacrificed (lost flip). `NextLink` step 4 then returned -1 before step 5 could run (Muddle for Braingeyser). Steps 3 and 4 now fall through. The traced trial logs every candidate action when it stops (`MTG_COIN_ROUTE_TRACE`).
- **Exact memo:** `coinroute::WinningLandMemo` keeps 32 entries per thread, keyed on `BoardHash` and confirmed by `BoardsEqual`. The procedure is a pure function of the board: coin flips hash (game_seed, card number, n) from the state's own counters.
- Artifacts are in `build/scratch/claude-coin/` (`cmp.sh fix2 ctl route memo`).

### Stage 4 profile, rebase onto origin, formal cost gate (2026-12-09 ~13:30 UTC, Claude)

**Game 15 control is confirmed:**
- route off: T5, 35.02M units, 2,405 s;
- route on: **T4, 4.80M units, 277 s** (−86% units).

**Stage 4 (1,000 card-score games, d5):**
- Run from worktree `coin-pay` (commit `69af93188`, route + memo + fall-through): `MTG_MEM_BUDGET_MB=2048 MTG_RSS_CAP_GB=18 python3 scripts/analyze_deck.py 'decks/Coin Flip/Coin Flip.cod' --no-rebuild --analyzer-seed 1001 --no-cost-diagnostic --offline`, PID 1400029. Logs: `build/scratch/claude-coin/stage4_route.{json,log}`.
- All 1,000 card-score games finished in about 80 min at 28 of 32 cores. The slowest game was 995 s; earlier attempts never passed ~150 games in 3 h.
- `Coin Flip.profile.json` was written (in the worktree).
- The analyzer then entered its discard analysis, which runs 400 games at d3 on one thread by design.

**Rebase:**
- Branch `wip/coin-rebase` (worktree `.claude/worktrees/coin-rebase`), commit `4e4e469a4`: the 63 local commits squashed onto origin `7d1e9377e`.
- Conflicts resolved:
  - `TriggerKind` keeps both CastDraw and KrarkCoin;
  - `sizeof(GameState)` is 1872;
  - the Kruphix bank-tap menu stays gated on the bank fold, while Forbidden Orchard's tap is offered either way;
  - provider order is keep_mana, then coin_flip;
  - the viewer audit keeps both param sets;
  - GT files take origin's version.
- Full `mtg-test` passes 4,750/4,750. The fast combo seeds reproduce the route's turns.

**Draft suite rows** (rebase worktree, uncommitted): `coinflip`/`coinflip2hg` at the Keep Mana ENTRY shape in smoke, regression and overnight. The unlimited backstop rows are not screened yet.

**Formal cost gate** (`MTG_PGO=0 suite_gate.py --cost "decks/Coin Flip"`, same run as Hinata): **FAIL, 7.89×.**
- coinflip: 62,826 ms/game at d5/b20 (worst case `coinflip_regression_d5_b20`). Hinata: 7,959 ms/game.
- Play is strong: average win turn 4.10 (s2002) and 4.48 (s3003) at d5; d3 4.07; d0 5.99.
- Units are only 0.55–0.63M per game, at about **97 µs/unit** (the earlier census had 14 µs/unit). For example, seed 2022 gi 20 took 272 s on 657K units.
- So most of the wall is unpriced per-unit work, not search breadth. That is the next lead.

**Cost lead (2026-12-09 13:20 UTC):**
- **Contention inflates the gate number.** The same game, seed 2022 gi 20 (657,229 units), takes 18 s alone and 272 s inside the full 32-worker tier, with CPU time equal to wall (no waiting). So Coin Flip's large states also pay heavily under contention.
- **A 32-game batch at d5/b20** (`build/scratch/claude-coin/b32.*`): 32 s/game on average, and 8 slow games hold 911 of the 1,035 core-s.
- **The worst game is seed 2020 gi 18:** it wins T3 yet costs 415 s and 8.2M units. That is impossible under an 18K-unit decision budget unless some decision runs to a very large ceiling.
- Census running: `MTG_TURN_CENSUS=build/scratch/claude-coin/census_2020.tsv`, output `c2020.{out,err}`.
- Also running: the Stage 4 discard step (PID 1400029, single-thread), with a 2-hourly status cron in the session.
- **Next:**
  1. Read `census_2020.tsv` to find the decision(s) that blow past the budget and why.
  2. Fix or fold, then re-run the cost gate from `coin-rebase`. The draft rows there are uncommitted.

**Cost diagnosis (2026-12-09 ~15:00 UTC)** (`build/scratch/claude-coin/`):
- Census of 2020/18: **72% of the wall is mulligan-bottoming trial games** (`probe=1`, 295 of 415 s). The rest is real-play decisions. Almost every non-trivial decision in both runs to the **25x overrun ceiling** (450K units against an 18K budget). Coin Flip's first pass starts straight at d5 (sparse ladder) and its d5 tree is far larger than the ceiling, so a decision costs about min(tree, 25 x budget).
- `MTG_BRANCH_HEAVY`: the greedy rollout walk (unbudgeted, uncharged) visits 29M subsets in one d5 game, 25M of them on rollout turn 7. Each untapped **Forbidden Orchard was a 6-way group** (none + WUBRG), so two Orchards multiplied every walk by 36.
- **Orchard colour fold** (`f0acd1012` on `wip/coin-rebase`, `MTG_ORCHARD_COLOR_FOLD`, default ON, sound): the Orchard offers only the colours `ChosenFloatColorCandidates` admits (the deck-wide pip-demand filter already used for Treasure/Lotus floats). d5 b20, 64 games: units -24..-26% on s2002 and -2% on s3003; avg 4.125 -> 4.094 (s2002), 4.656 unchanged (s3003). It also touches Hinata, Creature Giving and Stuffy Doll, so their GT is owed at landing.
- **Bottoming-eval A/B** (fold binary, 64 games, units / avg s2002 / s3003): none 41.1M 4.094/4.656; d0 + top-5 29.2M, same; **d0 + top-2 20.3M, same**; units=600 19.5M, 4.125/4.688 (worse). Adopted **d0 + top-2 (the Gods setting) PROVISIONALLY** in the profile; this is the USER's call. When the Stage 4 discard step rewrites the profile, re-add `mulligan.bottom_eval_depth=0, bottom_eval_topk=2`.
- Formal gate re-run with both: `build/scratch/claude-coin/costgate2.log`.

**Cost gate re-run (2026-12-09 ~14:20 UTC), Orchard fold + bottom_eval d0/top-2: FAIL, 5.09x** (was 7.89x).
- coinflip 38,560 ms/game (worst `coinflip_regression_d5_b20`) vs Hinata 7,571 in the same run (`build/scratch/claude-coin/costgate2.log`).
- Per case: d5 s2002 29.4 s/game at 243K units/game (avg 4.100); d5 s3003 47.7 s/game at 392K units/game (avg 4.517); d3 10.1 s/game; 2hg d5 23.2 s/game. Hinata d5 is about 62K units/game at a similar ~100 us/unit, so the gap is UNITS, not per-unit cost.
- **Why the units:** real-play decisions hit the 25x overrun ceiling (450K units). The start gate's estimate (c_prev x c_prev/c_prev2) under-predicts by up to 155x when the next pass exposes the T3+ menus: 2003/1 T1 d2 = 1,953 -> d3 = 302,510. With the sampled gate (p18) the first pass can be K=5 directly and run to the ceiling (3024/21 T1-T3). Sound folds cut wall per unit but not units while the ceiling binds.
- **Tavern victim fold** (`9c5ed6d56`, `MTG_COIN_TAVERN_VICTIM_FOLD`, sound identity fold): four untapped Mountains were four victims. 64 games: s2002 byte-identical at -6% units; s3003 same avg, digest moved.
- **Open (USER):** (1) keep bottom_eval d0/top-2? (2) the remaining 5.09x is search-shape (pass estimator / sampled K versus the 25x ceiling) and engine-wide; options are an engine change, a Coin Flip shape setting, or the `MTG_ALLOW_UNTESTED_DECK` override.
- Box: the Keep Mana mulligan generation started 14:50 UTC from `.claude/worktrees/km-gen2` (origin aa62432d6), log `build/scratch/claude-coin/kmgen2.log`.

**Stage 4 finished (2026-12-09 18:07 UTC).** The analyzer wrote the profile:
- 19 card scores, no hand-score gate, lands 1–5.
- The `coin-rebase` copy already matches it, plus the provisional `bottom_eval` d0/top-2 keys.
- Its final discard step died with `[Errno 12] Cannot allocate memory` (Python), while the machine had ~18 GB free.
- The discard step is re-running alone (`--discard-analysis --discard-ab-threads 2`) in the small lane. Output: `build/scratch/claude-coin/discard.{json,log}`.
- Its result is report-only; adopting a discard policy is the USER's call.
- The Keep Mana generation finished, validated, and is being adopted on `wip/km-mull` (`.claude/worktrees/km-gen2`).

**Overrun ceiling measurement (2026-12-09 ~21:30 UTC; small lane, 2 threads; `mtg_vf` binary, `prof_k2`, d5 b20, 32 games per seed).** Data for the USER's cost decision; nothing is adopted.

| `MTG_OVERRUN_MULT` | s2002 avg / units | s3003 avg / units | CPU, both seeds |
|---|---|---|---|
| 25 (current) | 4.094 / 5.92M | 4.656 / 14.70M | 1,624 s |
| 8 | 4.156 / 2.45M | 4.719 / 4.67M | 830 s |
| 4 | 4.156 / 3.72M | 4.656 / 6.70M | 1,095 s |

- At 8x, CPU is about half and each seed is 2 game-turns worse out of 32.
- Scaled from the worst case, that is roughly 2.5x Hinata. This is an estimate only, not a formal gate run.
- Cost is not monotonic: 4x costs more than 8x, probably because more passes abort and the ladder retries.
- A ceiling is a budget re-price: it has no effect at unlimited budget. As a per-deck setting it is still the USER's call.
- Outputs: `build/scratch/claude-coin/om{8,4}.{out,err}`.

**USER ruling (2026-12-09 ~22:00 UTC): the bottoming override is REMOVED.** In the USER's words: *"We should not EVER be changing the bottoming until the mulligan profile. This is just cheating the gate, which I intentionally made high at 3x one of the slowest decks to accomodate slow bottoming."* And: *"Generally I don't want to accept the vast majority of decks being as slow as Hinata because we have a lot of them and Hinata is very sluggish."*
- The `bottom_eval` d0/top-2 keys are gone from the `coin-rebase` profile, which now equals the Stage 4 output. So the 5.09x gate above is NOT the deck's number; the real gate is higher and must be re-measured.
- Direction from the USER: an engine-wide fix to how the search predicts its next pass's cost "might be okay", and Coin Flip "absolutely" needs smart heuristic prunes (in the provider) and go-off mechanics.
- The Keep Mana value leaf runs first. Coin Flip resumes when it finishes.

**Gate-definition calibration (2026-12-09 ~23:20 UTC), for the USER's idea of a gate at about 0.5x Hinata with bottoming excluded.**
- Run: Keep Mana `keepmana_regression_d5_s2002`, 60 games, Release snapshot from `wip/km-mull`, `MTG_TURN_CENSUS`, table off (`MTG_EXHAUSTIVE_PROFILE=none`) vs on.
- Both arms reproduce their GT digests (off `23fb23c9...` = the pre-adoption GT; on `a1aa425c...`).
- Units per game:
  - table off: real 16,262, mulligan-trial games (`probe=1`) 139,961, total 156,223;
  - table on: real 16,562, trials 0.
- So **pre-table units with bottoming excluded predicted the post-table cost within 1.8%**, and bottoming was 90% of Keep Mana's pre-table cost. One deck and one seed: decks whose keep table moves mulligan rates a lot may drift more.
- Scratch: `build/scratch/claude-coin/kmcal/`.

**Discard step fixed (`b4c3f60b0` on `wip/coin-rebase`).**
- `analyze_deck._RunBatch` captured engine stderr in memory.
- `MTG_DISCARD_TRACE` also prints the Gamble random-discard line for every in-search discard: on Coin Flip ~50K lines/game, so ~3.4 GB per 400 games.
- Fix: output now streams to files, and the evidence run drops the unread `[discard] real=0` lines. Parse checked identical.
- The full discard analysis is re-running in the small lane on the `coin-rebase` binary: `build/scratch/claude-coin/discard.{json,log}`.

### 2026-12-10 ~00:40 UTC — baseline gate running; Braingeyser copy split built (Claude)

- **Baseline cost gate, default bottoming** (the USER's definition): `MTG_PGO=0 MTG_RSS_CAP_GB=18 suite_gate.py --cost "decks/Coin Flip"` from `coin-rebase`, log `build/scratch/claude-coin/costgate3.log`. Running beside the Keep Mana value leaf's one-game phase-A tail (~5 cores) and the discard analysis (2 lane cores). Hinata is timed in the same pool, so the contention lands on both sides.
- **Where enumeration goes** (`MTG_BRANCH_STATS`, d5/b20; `bs_3024_21.err`, `bs_2003_1.err`):
  - 3024/21 (T4 win, 2.73M units): Braingeyser drives ~85M of 95M odometer. Each copy offers self X ∈ {cap, half, 1, 2, 3} plus the lethal X at the opponent, and copies with several variants cannot join the hand-cast fold. The census prices the interchangeable-copy fold at 5.16x.
  - 2003/1 (T4 win, 0.71M units): only 0.70M odometer, led by Tavern Scoundrel. That game's cost is not enumeration breadth.
- **Coin tape vs copy folds, checked and left alone.** Flip results hash the physical card number, so copies of a flip source have different tapes. The hand-cast, activation and Tavern-victim folds all pick the earliest copy. That is the realistic behaviour: real copies are identical, and letting the search choose a copy for its pre-known flips would add clairvoyance. Patching the folds was tried and reverted. Open option for the USER: key flips by name plus a per-name count, so copies are interchangeable by construction.
- **Braingeyser copy split** (`CoinFlipProvider::DrawXCopyOffered`, a new default-true hook consulted per copy and target in the DrawX loop; `MTG_COIN_GEYSER_SPLIT`, default OFF until A/B):
  - With 2+ identical copies, the first offers self, the second offers the opponent, and later copies offer nothing.
  - Off when a Krark trigger is possible this turn: Krark in play, Krark in hand, or a tutor in hand with Krark in the library.
  - Lossy only because X+Y may fall outside the self X menu.

### 2026-12-10 ~01:15 UTC — baseline gate 7.61x; Braingeyser split is a null; the ceiling holds 61% (Claude)

- **Baseline gate, default bottoming: FAIL 7.61x.** Coin Flip 62,639 ms/game (worst case `coinflip_regression_d5_b20`) vs Hinata 8,230 ms/game in the same run (`costgate3.log`).
- **`MTG_COIN_GEYSER_SPLIT` A/B** over the gate's searched rows (d3 15 games, d5 s2002 and s3003 at 60 each, 2HG 30; one binary, consecutive full-box batches, `build/scratch/claude-coin/split_ab/`):
  - All four job digests are **identical**.
  - Units 84.61M → 84.44M (−0.2%).
  - The ON arm's wall doubled only because the value leaf's later phases started under it (its CPU time is well below its wall).
  - Verdict: **no effect**. The flag stays OFF.
- **Why menu prunes cannot buy cost here** (census of the OFF arm, 1,606 decisions):

  | units as a multiple of the decision budget | decisions | share of units |
  |---|---|---|
  | < 1x | 1,053 | 4.7% |
  | 1-5x | 336 | 12.1% |
  | 5-20x | 88 | 16.8% |
  | 20-24.9x | 13 | 5.3% |
  | **≥ 24.9x (the overrun ceiling)** | **116** | **61.2%** |

  - A pass the start gate admits on an under-estimate runs to the 25x ceiling, is rolled back, and its work is discarded. The exception is an anytime rescue, which keeps an aborted pass only when it proved a strictly better win.
  - Narrowing the menu only lets that pass go deeper before it hits the same ceiling.
  - Mulligan-trial (probe) games are **51%** of units in these rows.
- **Next:** a per-pass trace (`MTG_P16_TRACE`, seed 3024/21) to measure estimate vs actual for each aborted pass, toward the engine-wide pass-cost-estimate fix.
- **Built but not compiled yet** (they will go into `build/Profile` so the running discard analysis keeps one consistent `build/Release`):
  - `MTG_COIN_DUP_THUMB`: no second Krark's Thumb while one is in play. A sound fold for this pool, default ON.
  - `MTG_COIN_TAVERN_KEEP_ENGINE`: heuristic, default OFF.

### 2026-12-10 ~01:50 UTC — USER Braingeyser menu design + smart discard proposal built (Claude)
USER 2026-12-10: *"When we have enough mana to finish the opponent just do so. When we are low on mana just draw the
maximum and only when we have like maybe 12+ mana should we consider keeping enough mana to go off with the combo
... We also need a smart discard heuristic, though, as drawing the maximum can put important cards at risk."*
Built in `wip/coin-rebase` (uncommitted, default OFF so `build/Release` stays play-identical for the running discard
analysis):
- `MTG_COIN_GEYSER_MENU` (`CoinFlipProvider::DrawXCandidates`): lethal at the opponent affordable -> only that cast
  (no self target); else no opponent cast and self X = {cap}; with `MTG_COIN_GEYSER_KEEP_MANA` (12) or more mana also
  one keep-back X = cap minus the cost of the combo creatures missing from the battlefield (Tavern 2, Efreet 3).
  Replaces the agent's `MTG_COIN_GEYSER_SELF_X` modes (deleted).
- `MTG_COIN_SMART_DISCARD` (`CoinCleanupRanking`): combo-aware keep buckets (one Braingeyser 950; first Tavern /
  Efreet not on battlefield 900; tutor while the go-off is incomplete 850; land quota 800; Gamble 700; backup Efreet
  650; 2nd Braingeyser 600; first Thumb 550; 2nd Tavern 500; Stitch 500; Krark 400; Yusri 350; Fiery Gambit 300;
  Chance Encounter 250; surplus copies / lands last). Candidates = the two most expendable distinct names.
- A/B: `build/scratch/claude-coin/menu_ab/run.sh` (arms menu, both, disc on the gate's 165 games, lane 2 threads)
  vs `split_ab` off arm (84.61M units). Then the cost gate. Both defaults are the USER's call.
- Revised same session (USER): keep-back offers *"whichever or both of Tavern Scoundrel or Frenetic Efreet"* (cap-2,
  cap-3, cap-5 when both are missing). Discard is now BUCKETED (*"Tutors should fill in for missing pieces that they
  can get when the piece itself is missing"*; *"for Frenetic Efreet the sacrifice doesn't reallly matter"*): roles
  kill / Tavern / Efreet filled by the piece or one tutor that reaches it (Muddle: Braingeyser, Tavern; Recruiter:
  Tavern, Efreet; Gamble: any, last), then land quota, support, surplus (extra Efreets are surplus).
- 3024/21 replay (one game, T4 win in every arm): base 2.73M units / 359 s / 65 aborted passes; split 2.73M; always
  {cap,cap-2,cap-3} 2.72M / 303 s / 61 aborted; cap-only 0.99M / 100 s / 0 aborted -- the narrow menu lets passes finish.
- USER: *"Gamble should be prioritized below other tutors because of the random effect, but should fill in any
  remaining gaps."* Specific tutors are assigned to open roles first (Efreet <- Recruiter, kill <- Muddle, Tavern <-
  either); Gamble then fills any role still open, at CORE 900 (specific tutors 920); a spare Gamble ranks 420 (spare
  tutor 450).
- USER: *"Another good card is Stitch in Time, particularly if we are using it with Krark's thumb, but these go below
  hitting 3 mana and the combo. Chance Encounter can be kept if we are missing key pieces like Scoundrel or
  Braingeyser. In that case we would need 4 mana."* Buckets now: CORE roles 900+; lands to 3 mana 860; Chance
  Encounter backup 840 (Tavern not in play/hand or Braingeyser not in hand) + its 4th land 830; Stitch 800 (810 with a
  Thumb in play/hand), first Thumb beside a Stitch 790; then support/surplus as before.
- Keep Mana value leaf DONE: not adopted, every arm a trade (staged -0.0229 t-25.5 at 1.21x units; nlesc -0.0060
  1.17x; emul -0.0043 1.10x; nlfit -0.0011 1.10x); E.8 sparse not adopted. USER call.
- Running: heavy.lock full-core build + `menu_ab/run.sh` (arms menu, both, disc).
- USER: *"Similarily Fiery Gambit can be good as a backup if the opponent has a creature target. It should go below 1
  thumb, since you almost require thumb to succeed on all 3 flips."* Fiery Gambit 780 while the opponent controls a
  creature (else 300); the first Thumb is 790 beside a Stitch OR a live Gambit.
- USER: keep-back by MINIMUM DRAW, not a mana threshold (*"based on drawing at least x (let's say 5) cards instead
  ... Efreet out, draw 5 and play the Scoundrel for 9 mana ... scoundrel out ... efreet for 10 ... neither out ...
  both for 12"*); "you can try a few numbers". `MTG_COIN_GEYSER_MIN_DRAW` (default 5) replaces
  `MTG_COIN_GEYSER_KEEP_MANA`. A/B arms now menu5/menu3/menu7/both5/disc.
- USER on Keep Mana: *"That Keep Mana value-leaf option seems to make sense. Though I would like to know how it does
  vs Hinata."* Chained after the A/B: `build/scratch/claude-coin/km_vs_hinata.sh` (suite_gate --cost in km-gen2 with
  the staged leaf installed, then without).
- USER on N: *"there will always be clairvoyant costs no matter which x we choose. I'm thinking of 5 because you want
  to at least give a decent chance of drawing it and preferring that option rather than just getting benefits when it
  is clarivoyantly near the top."* So in the menu3/5/7 A/B a lower N winning on turns is NOT evidence for it (the
  search sees the library order, so a small keep-back draw pays mostly when the piece is clairvoyantly on top). Read
  the arms for COST; N = 5 is the USER's pick unless cost says otherwise.
- USER: *"it might actually be a good idea to go even higher for both pieces, since the odds of drawing them both is
  pretty low even with X=5. Unless we happen to have one in hand, but then we should play that one."* Keep-backs now
  count only pieces neither on the battlefield nor in hand; the BOTH keep-back needs `MTG_COIN_GEYSER_MIN_DRAW_BOTH`
  (default 10; P(both in 10 of ~45) ~ 0.4 vs ~0.13 at 5). Arms: menu5 (5/10), both5 (+discard), disc, menu3, menu7,
  menu5b5 (5/5).

### Braingeyser keep-back: judged NON-clairvoyantly (USER 2026-12-10)

USER: *"I don't think speed is the only sensible thing to consider for the Braingeyser prune, but we should judge the
quality keeping in mind that clairvoyance can cause issues in this situation. Potentially we want to focus more on the
non-clairvoyant cost or benefit. i.e. At which point does it make sense to hold back mana non-clairvoyantly?"*

Method (queued behind the clairvoyant 6-arm A/B on heavy.lock): one pooled BLIND batch (`blind_salt` 1-3; the search
sees a re-randomised library, the real game is unchanged) over the gate's 165 games, four per-job arms
(`heurarm` slots added): base (menu off), free (menu, search picks), cap (`MTG_COIN_GEYSER_FORCE_CAP`: max draw
only), keep (`MTG_COIN_GEYSER_FORCE_KEEP`: only the keep-backs whenever one qualifies). Min draw 1 / both 1 so every
keep-back is offered; smart discard ON in every arm. `MTG_DRAWX_TRACE` logs each REAL draw-X resolution (job, seed,
turn, X, library, hand), so cap vs keep pairs per game at the first diverging Braingeyser and the paired win-turn
difference is stratified by the keep-back's draw count: the draw count where forced keep starts beating forced cap is
the non-clairvoyant threshold. Scratch: `build/scratch/claude-coin/blind_ab/`.

Interim (clairvoyant, menu5 = N 5/10, discard off) vs `split_ab/off`: units 79.5M vs 84.6M (0.94x), wall 601 s vs
694 s; avg win turn d3 4.067 = 4.067, d5 s3003 4.383 vs 4.500, d5 s2002 4.117 vs 4.100, 2HG 4.133 = 4.133.

#### Clairvoyant 6-arm A/B (165 gate games; units vs `split_ab/off` 84.61M, wall 694 s)

| arm | units | x | wall | d3 | d5 s3003 | d5 s2002 | 2HG |
|---|---|---|---|---|---|---|---|
| off (base) | 84.61M | 1.00 | 694 | 4.067 | 4.500 | 4.100 | 4.133 |
| menu5 (N 5/10) | 79.51M | 0.94 | 601 | 4.067 | 4.383 | 4.117 | 4.133 |
| menu3 (3/10) | 78.54M | 0.93 | 647 | 4.067 | 4.383 | 4.117 | 4.133 |
| menu7 (7/10) | 79.38M | 0.94 | 616 | 4.067 | 4.383 | 4.117 | 4.133 |
| menu5b5 (5/5) | 79.52M | 0.94 | 598 | 4.067 | 4.383 | 4.117 | 4.133 |
| disc (discard only) | 68.65M | 0.81 | 577 | 4.067 | 4.417 | 4.067 | 4.100 |
| both5 (menu5 + discard) | 53.75M | 0.64 | 456 | 4.000 | 4.333 | 4.067 | 4.067 |

N barely matters clairvoyantly (menu5 / menu7 / menu5b5 share 3 of 4 digests: the keep-backs rarely qualify at
those draw counts); the cost comes from the menu cut + the discard together. Projected gate (d5 pooled ms/game scales
~ units): 7.61x * (44.53/64.54) ~ 5.2x Hinata -- still over 3x.

#### Keep Mana staged leaf vs Hinata (suite_gate --cost, same run)
Leaf ON 1257.8 ms/game = 0.31x Hinata (134.9 core-s); leaf OFF 553.4 ms/game = 0.14x (76.9 core-s). Both PASS; the
leaf makes the worst gate row (keepmana2hg d5 b20) 2.27x slower. Adoption is the USER's call.

#### USER rulings 2026-12-10 (after the A/B)
- Smart discard: *"It is fine to just turn on without blind search."* -> `MTG_COIN_SMART_DISCARD` DEFAULT ON (coin-rebase,
  uncommitted with the batch).
- Keep Mana leaf: *"We could adopt, but we should first try the sparse ladder at higher budgets. If that recovers the
  same quality at lower cost then we should go with it instead."* Queued behind the blind batch on heavy.lock:
  `build/scratch/claude-coin/km_sparse/` (km-gen2 binary, freeze src 0c53e29f), E.5's seeds 600000..607000 x 1000, d5,
  arms innermost: live b20, staged leaf b20, live b40, sparse b20/b30/b40/b60. Compare each to live b20 on paired
  delta and units; sparse wins if some budget matches staged's -0.0229 at < staged's 1.21x units.

#### Keep Mana sparse ladder at higher budgets (USER ask 2026-12-10) -- does NOT beat the staged leaf
`build/scratch/claude-coin/km_sparse/`, 8 x 1000 paired games (E.5 seeds), d5, units vs live b20:

| arm | delta | t | better/worse | units |
|---|---|---|---|---|
| staged leaf b20 | -0.0291 | -8.7 | 260/64 | 1.21x |
| live b40 | -0.0146 | -5.5 | 138/7 | 1.45x |
| sparse b20 | +0.0006 | +2.2 | 0/5 | 0.98x |
| sparse b30 | -0.0094 | -4.2 | 90/8 | 1.22x |
| sparse b40 | -0.0151 | -5.6 | 143/8 | 1.41x |
| sparse b60 | -0.0239 | -7.6 | 226/12 | 1.71x |

The sparse ladder's gain is the budget (sparse b40 = live b40); even b60 stays short of the leaf at 1.4x its cost.
Per the USER's conditional, the staged leaf is ADOPTED: `km_adopt.sh` (cp staged -> decks/Keep Mana/Keep Mana.value.json in
km-gen2, clear E6/E7/E7b markers, `valueleaf.sh run`) queued on heavy.lock behind the blind resume.

#### Blind batch crash: STACK OVERFLOW in TapForCostBacktrackWorker (engine defect, open)
The first blind run died at 49 min (SIGSEGV, 14/48 jobs banked): dmesg shows the fault on a stack probe in
`TapForCostBacktrackWorker` (one recursion level per tapped source, ~15 KB frames; 8 MB thread stack = ~550 levels).
Resume (`blind_ab/run2.sh`): 1 GB RLIMIT_STACK (glibc sizes thread stacks from it), `--resume`, and
`MTG_TAP_DEPTH_TRACE` (new, diagnostic) to name the game that descends past 300 levels. Fix owed after the shape is known.

#### BLIND keep-back study RESULT (1980 games, salts 1-3; blind1 + blind2 resume)
Forced keep vs forced cap, paired at the first differing Braingeyser self-cast, by the keep-back's draw count
(win-turn delta keep - cap; + = keep slower; unwon = 9):

| keep draws | std d5 n / mean / better-worse | 2HG | std d3 |
|---|---|---|---|
| 1-2 | 30 / +0.80 / 5-18 | 8 / -0.13 / 3-2 | 5 / +1.00 / 1-4 |
| 3-4 | 18 / +0.78 / 2-11 | 1 / +1.00 | 2 / -0.50 / 1-0 |
| 5-6 | 7 / -0.14 / 1-1 | 1 / 0 | |
| 7-9 | 7 / -0.29 / 2-0 | 1 / 0 | |
| 10+ | 3 / -0.67 / 2-0 | | |
| keep arm skipped the cast | 18 / -0.22 / 5-1 | 4 / -1.00 / 3-0 | |

390 of 495 pairs never differed. Non-clairvoyantly a keep-back that draws fewer than 5 cards LOSES (7-29 over 48 std
d5 games); at 5+ it is neutral-to-better (5-1 over 17, too few to separate 5 from 7 or 10). Row averages (pooled):
d5 s2002 cap 5.122 / keep 5.183 / free 5.156 / base 5.178; s3003 5.478 / 5.539 / 5.467 / 5.483; d3 4.911 / 5.000 /
4.911 / 5.000; 2HG 5.389 / 5.311 / 5.356 / 5.356. Blind play is ~1 turn slower than clairvoyant overall (the size of
the clairvoyance the user flagged). Supports the USER's minimum draw of 5.

#### Stack overflow reproduces CLAIRVOYANTLY
The discard analysis (bjm703lb7) died the same way (SIGSEGV, same ip) in its control d3 arm. Single-game repro:
seed 920184 game_index 184, d3 b10, menu off, discard off (`build/scratch/claude-coin/tapdepth/m1.json`). The trace
shows depth 300 while paying cost MV 5-10 on ~320-permanent boards, inside searches (real=0) -- the DFS descends through
sources that do not advance the payment. Root-causing.

#### Stack overflow ROOT CAUSE + fix (MTG_BT_GENERIC_SURPLUS, sound fold, default ON)
Trace at depth 300 (seed 920184 gi 184, search copy): `cost={3}{U}{R}{R} floating W294 U4 B0 R0 G0 C1 tot299 ::
Treasure Token=294t/6u`. A Treasure's first colour branch is White (the generic-only representative); the DFS
took it at every level -- 294 Treasures tapped for W -- before trying red, and the ~15 KB frames overflowed the 8 MB
stack. Even where it does not crash, such a payment sacrifices hundreds of Treasures for one spell. Fix
(TapForCostBacktrackWorker): once floating.Total() >= cost.ManaValue() (every generic pip covered), skip any colour
branch the cost does not name (no coloured / hybrid / {C} pip) -- it can only pay generic, so it cannot turn a colour
failure into a success. Not applied with a twobrid or snow pip (extra generic can help those). =0 restores the old DFS.
A play change wherever the old DFS tapped a surplus generic source first (it now taps a subset): validate as a
play change (smoke/regression GT at landing).

#### Generic-surplus v1 was not enough; per-colour deficit test (v2)
The first version (skip colours the cost does not name) still overflowed: trace `floating W1 U297` for
{3}{U}{R}{R} -- once the {U} pip was covered the DFS kept tapping Treasures for blue. v2 (`BtColourStillHelps`): with
generic covered, a colour branch is taken only while that colour is still short (cost pip > floating of that colour,
or a hybrid pip names it). v2 replay: no overflow, exit 0, T5 -- but **1043 s for one d3 b10 game** (1.82M units,
~0.57 ms/unit). perf: the time is payment (`TapForCostSharedOnceImpl`, `TapFlowInfeasible`, `EffectiveProduces`,
`PaySacSpendableNow`).

#### USER ruling 2026-12-10: Braingeyser menu DEFAULT ON at MIN_DRAW 5 / MIN_DRAW_BOTH 10
USER: *"Okay, sounds good on the X=5 or more call. Let's go with it."* `MTG_COIN_GEYSER_MENU` now reads
`EnvOn(..., true)` in coin-rebase (=0 -> the base menu).

#### The Treasure source cap missed carried-over Treasures (MTG_COIN_TREASURE_CAP_OLD, sound fold, default ON)
`MTG_COIN_TREASURE_SRC_CAP` (offer at most MV plain Treasures to one payment) admitted only `fresh_hold_exempt`
Treasures, and the untap step clears that bit. Seed 920184's 300 Treasures were all from earlier turns, so the
backtracker's source list was ~310, the 64-source failure memo switched off, and every node re-ran the flow oracle
-- the root of both the stack overflow and the 1043 s. Fix: a plain Treasure that did not enter this turn is its own
interchangeable class, capped at the same MV (the two classes stay apart: entered_this_turn distinguishes them on
the board after payment). =0 restores the fresh-only cap. Replay pending (`tapdepth/mtg4`, out5/err5).
Identity check (`build/scratch/claude-coin/trskip`, same mtg5 binary, MTG_PAY_TREASURE_SKIP=1 vs 0, d3 b10 seed
7100000): Maze's End 30, Mirrorwing 30, Pirates 30, Coin Flip 20 games -- **all four digests and unit totals
identical**. Wall not comparable (arms ran sequentially under different lane contention; the =1 arm read slower on
the three small decks while other lane jobs overlapped it) -- an uncontended wall A/B is owed before landing.
gi 184 with the skip: 1043 -> 705 (cap) -> 504-525 s, same digest throughout; payment share 35% -> 14%. Seed 920175
gi 175 (mtg4): 980 s, T4, 7.97M units -- a search-VOLUME game, not a per-node one; turn census running.

#### gi 184 log and gi 175 census (2026-12-10 ~07:00 UTC)
- gi 184 (`tapdepth/glog2`): T4 main 2 Efreet go-off makes 56 Treasures with no kill in hand; two Stitch in Time
  extra turns grow the board 60 -> 76 -> 150 -> 166 Treasures before the T5 (credited) win. Search copies reach ~317.
- gi 175 (`tapdepth/census175.tsv`, MTG_TURN_CENSUS, mtg5): 62 decisions, **33 end at exactly 225K units = 25.0x
  the 9,000-unit decision budget** (the overrun ceiling, `MTG_OVERRUN_MULT` 25), 14-32 s each, many on T1-T4 before
  any go-off. Decision #0 is turn 1 with an EMPTY board: 43% rollout steps, 42% greedy fallback, 15% lookahead
  candidates; 6 aborted iterative-deepening passes worth 465K units. So this game's cost is pass-admission waste
  (passes the predictor admits that then overrun), not Treasures -- the USER's "engine-wide fix to how the search
  predicts its next pass's cost". Census of the gate's d5 b20 row running (`build/scratch/claude-coin/census_d5`) to
  split the deck's cost between the two shapes.

#### Cost gate re-run, 2026-12-10 07:28 UTC: **4.72x FAIL** (was 7.61x)
`MTG_BIN=build/Profile/mtg` (coin-rebase 3f5f64ed2 source: menu ON, smart discard ON, both Treasure folds, restricted
generic-surplus fold), `gate4.log`: coinflip 33,789 ms/game (worst coinflip_regression_d5_b20), hinata 7,156, both in
one run. 62.6 s -> 33.8 s per game (-46%). The 3x line needs ~21.5 s: another 1.57x.
- **The earlier 12-10 "7.61x" re-read was STALE:** the regression tier's unit gate failed (test_mana_oracle: the first
  GENERIC-SURPLUS form was unsound with land auras -- see below), regression.sh exited 1 before the batch, and
  suite_gate.py parsed the 00:29 batch.log. Fixed: the gate now fails when no new batch.log is written (3f5f64ed2).
- **GENERIC-SURPLUS soundness fix:** a tap's extra land-aura / lens / untap-host mana can be the missing colour
  (Mariposa + Fertile Ground; two of them would make {U}{U} unpayable). The skip now applies only when the tap yields
  nothing but the branch colour. 128/128 regression unit tests.

#### Where the remaining cost is (census d5 b20, seeds 2002.., 20 games, `census_d5/`)
- 58% of units are mulligan-trial (probe) games -- default bottoming, which the 3x allowance exists for (USER).
- 6 of 119 decisions sit at the 25x overrun ceiling (450K) = 62% of units (4 probe, 2 real). They abort at **pass 1**
  (depth 1): the first pass alone overruns, so this is not the predictor admitting a deeper pass. One such pass
  (seed 2020 T2): 47.6K rollouts, 349K lookahead candidates in 26K lists, 11.2M greedy-walk visits.
- Branch stats (seed 2020, `bs_2020.err`, 55M walk visits): the heavy walk shapes are two Tavern Scoundrels' victim
  groups (7-8 options: Orchard, Cascade Bluffs, Mountain, Island, a 2nd Mountain, Krark's Thumb, the other Tavern, a
  Treasure) x Orchard bank-mana x2 x Fiery Gambit casts, in rollout turns.
- Next: A/B of `MTG_COIN_TAVERN_KEEP_ENGINE` (existing, never measured) and new `MTG_COIN_TAVERN_LAND_REP` (cheapest
  tapped + cheapest untapped land victim only), both heuristic, default OFF, heurarm slots; pooled on the gate rows
  (`build/scratch/claude-coin/victim_ab`).

#### Tavern victim prunes, gate rows (train seeds), 2026-12-10 07:45 UTC (`victim_ab/ab.out`, one pooled batch)
| arm | units (4 rows) | d5 ms/game (2002+3003) | 2HG ms/game | projected gate | d3 / d5 s2002 / d5 s3003 / 2HG avg |
|---|---|---|---|---|---|
| base (menu+discard ON) | 51.8M | 34.4 s | 28.3 s | 4.80x | 4.000 / 4.050 / 4.333 / 4.067 |
| KEEP_ENGINE | 0.75x | 23.7 s | 19.2 s | 3.31x | 4.000 / 4.050 / 4.333 / 4.100 |
| KEEP_ENGINE + LAND_REP | 0.64x | 19.8 s | 15.2 s | **2.77x** | 4.000 / 4.067 / 4.317 / 4.100 |
Net turns +1 for each arm over 165 games (noise). Held-out run (seeds 6006/7007 d5 x150, 2HG x80, d3 x60, 1320
games) running: `victim_ab/ho.out`. Note: coin flips hash `game_seed`, and blind mode (`blind_salt`) re-randomises only
the library, so every arm here is flip-clairvoyant; that bias favours the UNPRUNED arm (it can exploit the tape when
choosing a victim), so a neutral result is conservative for the prunes.

#### Tavern victim prunes, HELD-OUT (seeds 6006/7007, 1320 games, `victim_ab/ho.out`, flip-clairvoyant = conservative)
| row (games) | base | KEEP_ENGINE | KEEP_ENGINE + LAND_REP |
|---|---|---|---|
| d5 s6006 (150) | 4.393 | 4.380 (-2 turns) | 4.367 (-4) |
| d5 s7007 (150) | 4.480 | 4.460 (-3) | 4.433 (-7) |
| 2HG d5 (80) | 4.425 | 4.463 (+3) | 4.463 (+3) |
| d3 (60) | 4.400 | 4.383 (-1) | 4.433 (+2) |
| net turns / units | -- / 147.6M | **-3 / 0.78x** | **-6 / 0.61x** |
| d5 / 2HG ms per game | 35.1 / 39.6 s | 26.3 / 34.8 s | 19.6 / 26.2 s |
Both arms are net better and much cheaper. 2HG is the heavy-tailed shape on these seeds (26 s/game even with both).
Defaults are the USER's call (lossy heuristics); recommended ON (both). Gate with both ON via env running (`gate5.log`).

#### Cost gate with both Tavern victim prunes ON (env only), 2026-12-10 08:17 UTC: **2.51x PASS**
`gate5.log`: coinflip 16,909 ms/game (worst coinflip_regression_d5_b20) vs hinata 6,741, same run. The source defaults
are still OFF: whether they ship is the USER's call (question asked 08:10). If ON: flip both defaults, re-run the
gate from source defaults, then admission (regression rows + GT accept) -> mulligan profile -> value leaf.

#### 2026-12-10 08:45 UTC: defaults ON (USER), Treasure-skip gated, flip-blind instrument
- **USER: both Tavern victim prunes default ON** (*"the changes make sense logically to me ... your suggestion seems
  reasonable"*). Source defaults flipped in coin-rebase; `=0` restores the full menus.
- **Treasure skip gated on board size** (`bn >= 32`, cheap field prefilter, coin-rebase ef9811657). ABBA x120
  (Maze's End / Mirrorwing / Pirates d3b10): +1.2% total wall (ungated +3.0%), per-deck deltas inside same-arm
  spread, digests identical. Coin Flip seed 920184: 167 s skip ON vs 232 s OFF, same digest.
- **Blind mode now hides coin flips** (USER: *"non-clairvoyant should also not be able to predict the coin flip"*).
  `GameState::coin_flip_salt` (0 in real play = the old hash, byte-identical) is set on the blinded SEARCH copy
  (`MTG_SEARCH_BLIND_FLIPS`, default ON inside blind mode); AI predictions from the real state
  (`CoinFlipPredictAt`: Yusri's count, the attack check, Fiery stop counts, the solver's Fiery enumeration) read
  an independent blind tape. Every earlier "blind" Coin Flip number (incl. the Braingeyser menu check) was
  flip-clairvoyant. Known gap: the executor does not re-solve after a real flip lands differently from the
  plan's (draws have breakpoint machinery; flips do not), so blind Coin Flip play is pessimistic in absolute
  terms; arms of an A/B share it.
- USER goal restated: Coin Flip in the regression suite and playable in the viewer for references. Next:
  backstop screen -> smoke/regression/overnight scoped runs + accept -> batched landing.

#### 2026-12-10 09:20 UTC: admission worktree, discard analysis, DUP_THUMB ON
- **Admission worktree** `.claude/worktrees/coin-admit` (wip/coin-admit) = coin-rebase rebased onto
  origin/phase-1-2-deck-analyzer (46 behind; HeuristicArm slot lists + test_pirates_provider routing union-merged).
  Identity: 64 games d3 b10 s2002, old binary with the prunes ON via env vs new source defaults: same digest
  be3d182b336ff68e.
- **Discard analysis: STATUS_QUO_OK** (every card at the searched optimum, mean regret 0.0). Report only.
- **`MTG_COIN_DUP_THUMB` now default ON in source** (it was held OFF only to keep the discard run's binary
  play-identical; a sound fold, see the code comment).
- **Backstop screen** (28 blocks x3 games, d3+d5, b0, abandon 2M, MTG_SLOW_GAME_MS=5000; 52/56 jobs, the 4
  unfinished were the slowest blocks): ~1/3 of blocks lose a game to the 2M-unit cap. All 3 games under ~6 s total
  at BOTH depths: 30001, 30041, 30101, 30341, 30381, 30541. Re-screened on the DUP_THUMB-ON binary before use.

#### 2026-12-10 10:10 UTC: full smoke+regression on wip/coin-admit (rebased) -- what the branch moves
- Backstop rows committed (f8611f9ac). Scoped Coin Flip run: all keys NEW (not yet accepted).
- **Reference stage FAILS on the branch, passes on origin** (origin-base worktree, 25c36677a): 6 enum-gap + 2
  shuffle-dead in Hinata/Stuffy refs, all from the Orchard rules correction (recordings relied on the illegal free
  Spirits). A replay-only legacy-Orchard-tap FALLBACK repair is in progress on wip/coin-refs (27/29 Orchard refs pass).
- **Split GT halves fixed:** the squash carried 8 unaccepted Orchard-deck smoke `.wins`; restored to origin's side
  (071048f4a). Origin binary reproduces its own GT digests (8 failing jobs checked), so every move below is ours.
- **Per-config audit (loss scored 12):** non-Orchard decks neutral or better (searched: Maze's End smoke d5 +1,
  regression d5 -2 / d3 -1; d0: Worldfire 9+5 losses -> wins, Mirrorwing better, Melira/Cyclone one game each;
  ~20 decks d0 play-only digest changes = shared payer changes). **Orchard decks slower:** Creature Giving d5
  regression +87 / +83 turns over 150 games each (76/70 slower, 0/1 faster), smoke d5 +19/50, 2HG +12; Stuffy d5
  +10/+10, smoke +11; Hinata searched ~neutral; Orchard-deck d0 much slower. gi51 (CG d5 s2002): old line won T5 on
  three free Spirits feeding Defense of the Heart -- the legal equivalent (tap the Orchards for DotH) exists, so
  whether the search finds Orchard-tap lines is an open question. Classifier (4x/16x) running.

#### 2026-12-10 11:10 UTC: Orchard last-priority tap; attribution of the Orchard-deck slowdown
- **New sound fold, wip/coin-admit 186d9c613** (`MTG_ORCHARD_LAST_PRIORITY_TAP`, default ON): an Orchard still
  untapped at the end of the turn cycle is tapped just before our untap step (executor + rollout, after
  PerformPreUntapBank), giving the opponent its Spirit. The engine had no decision point there, so that legal
  per-cycle Spirit was unfindable; the goldfish opponent's creatures never act, so the tap weakly dominates.
- Scoped tiers (Orchard decks + Coin Flip) vs origin GT: Hinata improves (d0 +46 -> +23 regression, +38 -> +5 smoke;
  searched now net -2 to -4 per row), Creature Giving / Stuffy barely move (their Orchards are already tapped every
  turn; Stuffy d0 identical).
- **What remains is the old model's front-loading, which no legal line can reproduce:** the old engine made each
  turn's Spirit at turn START, before upkeep. Defense of the Heart's intervening-if checks at the beginning of upkeep,
  before any priority, so only Spirits from earlier turn cycles can count. Like-for-like slower games (CG d5 s2002
  gi108, gi147: same line, 2-4 less drain) match. Classifier: smoke 18 churn / 43 persist, regression 111 / 87,
  essentially all Orchard decks; the one non-Orchard persist (Maze d5 s2002 gi127) diverges in draws (variance; the
  row is net -2). So Creature Giving ~+0.55 turn/game at d5 and Stuffy ~+0.07 are the cost of the rules correction.
- Reference repair: legacy Orchard-tap fallback continuing on wip/coin-refs (re-measured on top of 186d9c613).

## Actual observed continuation recovery — 2026-12-10 23:49 UTC

The guarded native continuation now realizes seed3015's simulated win on turn4 (game index12, budget20, normal deck/profile and unchanged input manifest). The frozen Release v4 executable5a8a020656c761e82905226469d2697718105c671a219fb55aa5eafef6304f9a produces digest036c939d3305a6b4. Both prior v3 and v4 use MTG_PGO=0. The paired trace metadata and first changed actual phase are recorded in coin-flip-observed-3015-proof.json. This is one selected diagnostic, not an aggregate quality estimate.

All five phase entry and post-TakeTurn+ResolveStack completion guards match the saved full state. The native Deferred3 Recruiter node also matches exactly, including owned payer frame, semantic context and selected Tavern Scoundrel plan. Execution follows the same raw turn sequence through Stitch's extra turn and matches the saved terminal board at the final main-phase boundary. Phase verified bits and global BP closure remain false: this is the conditional suffix actually simulated, not a promoted searched-horizon certificate.

The last missing host was the clean cast-set branch. It did not arm the deferred acquisition that explicit-order/opaque execution already armed. Draft unit fixtures inherited explicit order and missed it; clean-order fixtures now cover the actual route, alongside an explicit-order control. A supported observed native acquisition now reaches its ordinary deferred host. Unobserved legacy policy is unchanged. A finite saved same-main suffix also runs beyond the legacy reentry count; a ten-phase real-executor test ends in the correct Bolt win. Targeted source-matched171cases /2,706,167assertions pass. Full source-matched units are running. A redundant OnGameEnd terminal recheck after phase bookkeeping will be removed before final-source validation; the exact successful main-boundary comparison is already recorded.

Remaining admission work: final-source unit checks, seven inherited FD reproductions, full both-tier and changed-game/slower classification, same-run Hinata cost gate, Coin ENTRY overnight rows, justified GT, runtime viewer decision surface, push-queue landing, Windows CI and safe primary update/restart. Mulligan/value artifacts remain excluded.


### Final native source verification — 2026-12-11 00:01 UTC

The final-main terminal capability guard now declines suffixes whose terminal lies beyond the last captured main exit. OnGameEnd no longer rechecks that earlier boundary after phase bookkeeping; a real-main test verifies that the exact successful receipt survives. Final rebuilt full target passes4,792cases /3,854,756assertions and small target171cases /2,706,172assertions, with both RFX and fast-signature verification. PRIMARY coin-full-native-v5-{build,test,targeted}.log/.exit. Frozen Release e6520ea0e6f6a0602625637ba8e8ace60a1390165c592b26a9c40c7000a60b51 is repeating exact3015 before broad gates. No aggregate/GT/admission claim yet.


### 2026-12-11 03:12 UTC — Stuffy Orchard development validation

The default-OFF `MTG_STUFFY_ORCHARD_HOLD_EVAL` experiment values a bare Orchard bank at -1 in Stuffy's provider. It is not adopted. Current production action collection still misses spells targeting the Spirit a selected Orchard tap creates; that actual-prefix admission repair remains open. Long Stuffy/Hinata A/B studies remain unrun until admission and fresh source provenance are ready.

The original routine171-case target excluded `test_rfx_pipeline.cpp`; its success did not validate the three new fixtures. Added that existing TU to the routine CMake target, rebuilt via `./build.sh release -- --target mtg-regression-test --parallel 2` in the two-slot lane, then ran RFX/FAST_SIG/PLAN_SIG verification. PASS274cases/2,711,031assertions;17,997signature comparisons,0mismatches. Separate `--test-case=Stuffy Orchard greedy*` PASS3cases/100assertions. Actual fixtures exercise d0 planning, simulator application and committed live execution/combat, including protected Guilty Conscience/Nemesis and retaining fourth main2 mana. PRIMARY `build/scratch/coin-stuffy-rfx-target-{build,test,focused}.log`, exit0; exact source/binary hashes at `codex-coin/stuffy-orchard-eval/validated-development-manifest.json` (development evidence, not final landing gate).

Eight actual paired controls passed all six required historical turn/per-game-digest identities. Stuffy gi121 hold1 wins4 versus hold0 wins8; gi29 hold1 wins7 versus hold0 unwon. Hinata gi516 unchanged5/digest263e4fe7022979ec under both arms. Actual Coin3015 remains win4/digest036c939d3305a6b4 under both arms. Evidence `stuffy-orchard-eval/{controls-manifest.json,control-results.json,control-wins,control-traces}`. These two selected recoveries do not establish aggregate quality or permit default adoption.

Corrected unlimited replay completed all five arms at d8/b0 with ignored play profile and no abandon: Stuffy38 d3/d5/2HG persists5vs4, Hinata45 2HG persists6vs5, Stuffy147 recovers5=5. Physical audit v2 now cuts off at the old terminal turn AND phase: of126Stuffy cases81have identical physical draw/reveal sequences,73identical ordered phase information; of30Hinata cases5/5match. Earlier84/81Stuffy counts used a turn-only cutoff and are superseded. This information classification is not a quality waiver. Exact artifacts and source provenance are in the current integration handoff.

### 2026-12-11 08:02 UTC — Orchard hard witnesses and Hinata candidate

Fresh6eeb actual-prefix full suite4,800cases/3,855,179assertions and PGO+LTO PASS. One12-job PGO control pool recovers Stuffy38 all three unlimited rows WIN4 and Stuffy147 WIN5, but Hinata45 remains WIN6vsold5. Candidate default-OFF Hinata provider joint ranking now builds and passes4production fixtures/210assertions plus routine283/2,711,564 and18,233plan signatures0mismatch. One18-job Release development pool confirms9 exact default-OFF/unrelated baseline identities and the actual Hinata45 d8/b0 recovery6→5; shipped6→6. No broad-quality/adoption claim. Next source-matched PGO and one combined Stuffy/Hinata predeclared train+held-out study; final gates/landing still open.

USER requests proper landing before viewer, explicitly rejects WIP preview. PRIMARY staysaf3038fa6 with local files unchanged; cancelled preview setup never switched/stashed/started server. Keep Coin blocking path first and postpone new Triple expansion until landing.


### 2026-12-11 08:57 UTC — source-fresh full pass and bounded Hinata arm revision

The unconditional Hinata joint arm on source326019a5 passed the fresh full target:4,804cases /3,855,389assertions;1,395,912plan signatures,0mismatch. Its combined104cell/50,222game quality study did **not** complete: the engine RSS guard exited137 at32workers (16.20GiB) and16workers (17.07GiB), under the configured16GiB safety limit. The container stayed up. A425game baseline cell is complete; none of the incomplete candidate aggregate is adoption evidence. Actual isolated Hinata seed4009/gi5 completedWIN6 vs baselineWIN5 and exposed a sampled1,276MiB live-plan allocation: AppendSubdecisionAxes cumulative62.8%, prefix attachment19.7%. This identifies a materialization cost, not the remote extension-host V8 allocator. The4worker continuation was intentionally stopped143 after the scoped replacement passed tests; all original logs/provenance are archived underPRIMARY combined-orchard-study-v1/.

Applied a **default-OFF experimental amendment**, onlyDecisionProviders.cpp: the Hinata provider offers an explicit Orchard tap with liveHinata and a Soulfire actually in hand whose current generic cost remains positive. Each real prefix tap rechecks that condition. This is a provider heuristic scoped to the joint cost-reduction line, not a lossless claim about every possible use of an additional Soulfire target. Human/unpruned play and the prune=0 escape retain all taps. Baseline arm0 is unchanged. Separate immutable-provenance sharing proposal remains unapplied.

The scoped arm passed4actualfixtures /210assertions, including the newly affordable searched own-target-zero Soulfire, and a fresh full4,804cases /3,855,389assertions,1,395,908plan signatures0mismatch. PRIMARY hinata-joint-scoped-v3/build-test.sh session32917/completion611 ended0. Its24job control pool is running at4workers with a12GiB guard and measured resources:14baseline exactturn/digest identities, oldHinata45 at shipped and genuine d8/b0, memory-witness gi5/39/48, and unrelatedStuffy/Coin controls. No scoped arm quality/adoption verdict yet; a complete fresh-source combined training/held-out study and every searched slower audit remain required.

A separate current326019a5 strict Coin viewer-protocol sweep is still running against the immutable PGO binary, without starting a viewer server. It requires20actualterminal results and rejects engine crashes/missing protocol results;19terminals confirmed, including gi12's201decision finite-flip witness. The lastgi19 remains in its finite sequence. No new Coin mulligan or value-leaf artifact, no shared admission/GT acceptance, and no PRIMARY branch/file/server mutation has occurred.


## Scoped v4 / actual status — 2026-12-11 09:12 UTC

Root remains sole owner, goal active; read-only continuity_backup_v3 acknowledged actual09:08:23. Owner timer2338368 actual09:08:27, next09:33:27; separate2h2338369 next09:23. Next-fire watcher session1948/cell644 verified. Host19GiB available, remote extension-host2315648 unchanged. Active-session continuation only; no host-crash guarantee.

V3 full PASS4,804/3,855,389 and14baselineidentities PASS, peak1,780,396KiB, but oldHinata45 genuineunlimited joint1 remainedWIN6: quality REJECTED, no adoption. New scopedv4 removes generic-positive gate, retaining liveHinata+realSoulfireinhand. Increment636c31a39983253bee286d4f6b5771153327bb6a2a77decb4f191988d857949d atPRIMARY hinata-joint-scoped-v4/increment.patch. Current source dirty/defaultOFF/FROZEN for consumers. Build/focus633 finished0,4cases/210assertions/39plan signatures0mismatch. Full session23151/cell640, one24job4worker/12GiBcap quality-resource pool session66789/cell641 running; scripts/logs/exit markers in that directory. No source edit until consumers finish.

IMPORTANT audit OPEN: oldv2Hinata45 T5MAIN2 explicitlybanksONEOrchard, but Soulfire reveals9cards against3players+2/2+5Spirits. Prebankboard had2/2+3Spirits; another Spirit appears during spellpayment. SoulfireDig currently re-derives targets at resolution in both executor and rollout. Determine actual CR601.2c/601.2g target timing and add a real failing fixture before accepting oldWIN5 quality receipt. Legal two-explicit-tap line may remain available. This is a concrete investigation, not yet a tested defect fix. No aggregate/GT/adoption from interrupted originalstudy.

Strict current-source Coin viewer audit553 finished0:20/20 actualterminalprotocolresults, gi12=201decisions/gi19=225, controlledcrash/missing-result checksPASS. No server started. PRIMARY/userfiles untouched. Prepared freshstudyv4 uses newheldoutseeds (Hinata+12,110,000;Stuffy+12,210,000),50,222games/104cells and supported--resume, NOT RUN until candidatequality+rules audit passes. KeepMana existing approved leaf commits must accompany Coin once; not already shared. Coin mulligan/value excluded. No Triple expansion.


## Soulfire declaration defect reproduced / fix building — 2026-12-11 09:18 UTC

V4full640 PASS4,804/3,855,389;1,395,908planchecks0mismatch. V4control641 finished0:14baselineidentities, old45unlimited6→5, d0benefits andCoin/Stuffyidentities retained;24jobpeak9,368,656KiB (NOT v3's1.78GB), so large-poolresourceadoptionstillOPEN. Oldv2/v4WIN5 quality receipt INVALID as a legal proof: trace uses a payment-created Spirit as Soulfire's ninth target. It may have a legal two-explicit-tap analogue, unproven until new source replay.

Actual regression fixture established before fix: Soulfire target declaration payment-vs-precast in test_rfx_pipeline.cpp, baseline1case/112assertions/4FAIL. Both actual executor and rollout exiled6cards withonly5declaredprepaymenttargets; explicitprecasttapcontrolPASS. baseline-test.log plus build log atPRIMARY soulfire-target-declaration. CR601.2c targets precede601.2g mana; verified currentofficial https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.pdf and liveSoulfireOracle https://scryfall.com/card/cmr/201/soulfire-eruption .

Applied UNBUILT/UNVERIFIED fix toGameState.h/ManaPayment.{h,cpp}/SpellEffects.h/AIEngine.cpp/TurnSolver.cpp/EffectHandler.cpp plus main.cppcomments: SoulfireoptionalstabletargetIDs capturedbeforepayment/casttriggers, resolutiononlysurvivingdeclaredtargets; humanchoicesmovedbeforepaymentwithsharedexactcostcalculator(includingzero targets), freecastcapture; combinedprepaydeclinesSoulfireevenwithoutHinata; actualspelllognamesdeclaredset. Threefocusedfixtures includeactualpayment/precast, human0/1targetcost+prompttiming, removedtargetidentity. Noheuristicadoption, noGT. Current sourceFROZEN forbuild/full.

PRIMARY soulfire-target-declaration/build-test.sh wrapperpid inbuild-test.pid, session10030/completion684. Buildvia./build.sh Release mtg+mtg-test at8compilerworkers underPRIMARYheavy.lock: explicitmemoryinvestigationexception for~2GiBlargeTUson23GiBhost; noothersimulation/buildalongside. Focus7casesexpectedthenimmutablebinary/SHAcopy+full1smallslot. Completionmustbechecked; noPASSyet. Nextactuallegalold45shipped/unlimited replay, unrelatedCoin3015identity andquality/resourcecontrols. Combinedfreshstudyv4 remainsNOTRUN. Sourceeditdidnotalterexisting20PASSviewerimmutableevidence; finalnewsourceauditstillrequired.


## Actual two-hour fire / focused review — 2026-12-11 09:27 UTC

Root actual09:23:27 two-hour fire checked: timer2338369 next11:23:27; owner2338368 next09:33:27, standby2338354 next09:33:23. Root goal/ownership active, 15GiB available atcheck, remotePID2315648 unchanged. Next-fire watcher session86931/cell707 verified. No idlebackgroundhandoff guarantee.

First fixcompile684 failed on stale diagnostic-only `base` variable, preserved compile-diagnostic-first.log; corrected to declared_targets->size(), no behavior test PASS claimed. Fresh build session66202/completion689, wrapper2408360, ~224/423TUs at09:26, eight-worker memoryexception heavylock. build-test.exit explicitlyRUNNING to disambiguate priorfailure; runner nowsetsRUNNING atstart. Source remainsFROZEN.

Read-only standby reviewed newdiff and found required Krark rollout winning-copy amendment: source84649 createsfreshStackEntry without soulfire_targets/facecarrier, whereas actualexecutor copiesfulloriginal. Prepared actualwinningcopy fixture inPRIMARY soulfire-target-declaration/krark-copy-test.cpp, NOTAPPLIED/NOTRUN. Aftercurrentbuild/focus/fullcomplete, addfixtureandprovebaselinefailure, thenpreservedeclaredset+facecarrier+ownmetadata inrolloutcopy andfreshbuild/focus/full. Noacceptance fromcurrentfixalone.

Broader inherited targetinglimits recorded, NOTnewCoinblockers: m_number identifiesphysicalcard, not newbattlefieldobject aftersame-cardblink; preexistingtargetselection/resolution protection/shroud/hexproofchecks incomplete. CurrentnewcaptureclaimsONLYphysicalcardidentity acrossindexshifts, not universalobject-incarnationproof. Standbyconfirmedno pendingSoulfire same-cardreentrypath in currentHinata list, CoincontainsnoSoulfire. Do not introduceglobalincarnation/lifetimeinfrastructurehere; carrybroaderobligations into engine/Triplefoundationaudit. Boardidentity full equality automaticallyincludesoptionalvector throughdefaultStackEntryequality; BuildSimKey stack.size-only ispreexisting, do notclaimcompletepending-stackhashing.

Nextcontrols PREPARED in soulfire-target-declaration/run-controls.sh:24jobs4workers12GiBguard; expectedidentity narrowed to4unrelatedCoin/Stuffyrows, becauseSoulfirerulescorrectionchangesHinata botharms. Freshstudy sourcecandidatecommentupdated,NOTRUN. Final landing gatesunchanged.


## Legal witness recovered / copy amendment — 2026-12-11 09:35 UTC

Root actual09:33:27 ownerfirechecked, next09:58:27; standbyactual09:33:22 acknowledged next09:58:22. Separate2hnext11:23:27. Rootnextfirewatcher session34999,completiontofollow. Alltimerslive,17GiBavailableat09:33,remotePID2315648same. Rootsolewriter/goalactive.

Verification wrapper was rewritten WHILE ACTIVE to addRUNNING status and Bash resumed at a shifted read offset (`allel`), causingexit127 AFTER compilation beforetests. Rooterroracknowledgedtouser; preserved wrapper-read-offset-error.log. NEVER rewrite an active shellscript; only its distinctstatusfile maychange. Reran unchanged wrapper session67888/cell717 finished0: current-source focus7cases/520assertions/42planchecks0mismatch; full4,807cases/3,855,699assertions/1,395,915planchecks0mismatch PASS. RFX enabled. FrozenRelease SHAe65ea3d3d933fbbf8033d68ef13bd6ff2faf014573ecfe98f5a6bad7604bdd33 inPRIMARY soulfire-target-declaration/mtg; source-before-copy.patch retained.

24job4worker12GiBguard controls723/session72647 run immutable e65ea3d3, NOTnewcopyamendment. Old45actualgenuined8b0joint1 WIN5, baselinejoint0 WIN6. Crucially newtrace showsBOTHOrchard11+12 explicitlybankedBEFORESoulfirecast,9declaredtargets=9exiles, RealitySpasm48thenCrackleX3. Machinechecked hinata45-legal-target-receipt.json traceSHAd9caf9b39f0c47b04a7fe88755121d62ec3f34e2cd56c4ec1a2daaa9780b3799. This is a legal receipt; earlierone-bankreceiptsremaininvalid. Coin3015bothsettingsWIN4/case12aeca9f6f88bd8e; Stuffy121bothWIN8/exactdigest. Full24results/resourcesstillPENDING; noadoption. Initialcontrolpreflightquotingfailurestarted0games, correctedbeforeactualpool.

Actual Krark copybaselinefixture appendedandrun:1case/77assertions/2FAIL inrollout (13librarycardsinstead14, opp20instead18); actualexecutorcontrolPASS. PRIMARY copy-baseline-test.log. AppliedONLYreviewednewSoulfireblock to rolloutKrarkcopy: preservecast-time soulfire_targets/own_targets and facecarrier. SourceFROZEN forPRIMARY soulfire-target-declaration-copyfix/build-test.sh, wrapper2413098/session94553/cell729. Build.sh2compiler smallslots/6GiBtotalcap; thenfocus8expected+full4808expected andNEWseparateimmutablebinarycopy/SHA. DoNOToverwrite e65ea3d3 whilecontrolsuseit. CurrentcopyfixsourceUNVERIFIEDuntilactualcompletion.

Input-specific inertness proof copy-amendment-inertness.json: HinatahasSoulfire/noKrark, CoinhasKrark/noSoulfire, Stuffyneither; exactdeckSHArecorded. Therefore24controls remainsemanticallyrelevant tocopyamendment, but finalsource stillrequiresown build/full. AfterPASScommit/pushdefaultOFFexperiment+rulesfix+ledgers; freshPGO and predeclaredfreshheldoutstudy. NoGT/artifact/PRIMARY/viewerchange. WindowsTripleEmperion815fc CI48729551308 nowSUCCESS, other2CIstillinprogress.


## Verified Soulfire fix / default-OFF checkpoint — 2026-12-11 09:40 UTC

Copyfix729/session94553 finished0: focus8cases/597assertions, full4,808cases/3,855,776assertions PASS,1,395,915plan signatures0mismatch; RFX enabled. FreshimmutableReleaseSHA5d9cc23d9797e1963cded508cecea9f6336276ed42c5f2ec74ce46355f6b1374 inPRIMARY soulfire-target-declaration-copyfix/mtg. Corrected realKrarkcopyfixture nowPASS afterbaseline2FAIL; no source/header timestamp hacks. Source freeze ends afteractualfullcompletion; rootpreparingonebatcheddefaultOFFcommit, notheuristicadoption.

All24immutablee65ea3d3controls723/session72647 finished0:4exactunrelatedCoin/StuffyidentitiesPASS; Hinata45shipped6→6 andgenuined8b0unlimited6→5 withcheckedTWOpre-castOrchardbanks; memorygi5/39/48bothWIN5. Poolresources619.64usersec/4:40.85wall/10,412,964KiBpeak (~9.93GiB), cap12GiBnotexceeded. Candidate cost materiallyhigh atmemorygi48 (269610ms vs2579ms baseline), so this is not a performance/aggregateadoption verdict. Pureprovenance-sharingpatchc8e2remainsUNAPPLIED; avoidunmeasuredstoragechanges inthischeckpoint.

Freshlargecomparison PREPARED NOTRUN atPRIMARY combined-orchard-study-v4.50,222games/25,111pairs/104cells,22trainingkeys+30freshheldoutkeys. Heldoutseeds shiftedHinata+12,110,000/Stuffy+12,210,000 beforeobservingresults; original4004memorywitnesses nowdevelopmentonly. Source, allrelevantdecksidecars,manifest/indexandrunner/scoringcodeSHAverified beforePGO/afterPGO/afterstudy. Namednormal48games/deckPGOtraining usesnproc32; compile8memoryexception. Actualstudy ONE4worker queue/16GiBguard/supported--resume: explicitmemoryinvestigationexception fromrepeated32/16workerfailuresandcurrent9.93GiBfour-workerpeak. Bothdecks/arms shareonequeue. Noartifactregeneration, noGT, noPRIMARY/viewerchange. Aftercompletequalityscore, genuinelyd8b0auditEVERYsearchedslower; noadoptionfrompartialsuccessorwrapperexit0.


## Fresh PGO / large comparison running — 2026-12-11 09:43 UTC

Verifiedrulesfix+scopeddefaultOFFexperiment committed/pushed9794b74b755b763dd2a2494696d68f5e5691391f, source0fa310d0c55b4060447f2718f8f5760be80b5a79. Onlydirtyworktreefileaftercommit isoldtest/suite_cost.json; doNOTcommitit asfreshcost. NoPRIMARY/sharedlandingyet.

Freshstudy input preparationandverificationPASS. PRIMARY combined-orchard-study-v4/run.sh nowACTIVE wrapper2414711/session91049/completion750, ownsPRIMARYheavy.lock. NamedPGOphase first,~12/37instrumentedTUs09:42;8compilerworkers, normaltrainingnproc32. Then104jobs/50,222games/25,111pairs one4worker16GiBguardqueuewithsupported--resume. ExactmanifestSHAfe7c0be87e2b87062659d493a823107556925851b791467c038db1a1f0a6a03d; source+allsidecars+manifests+runner/scoringcodehashes inprovenance.json, checkedbeforePGO/afterPGO/afterstudy. Scripts areFROZEN; doNOTrewriteactive shellscripts. PGO/study/qualityverdict PENDING. Noheuristicadoption/GT/artifacts.

Freshstaticverifier static-9794b74b7.json:19/19coverage,1029snapshotcards,staticviewer+wiring5types,provider,recordedCodexsweep0unresolved PASS. OverallNOTPASS: CoinGTsmoke/regression/overnightstillmissing, network/mismatch/runtimeSKIP intentionally. Earlier20actualviewerterminalsremainseparateevidence; finalruntimechecksnotwaived. WindowsnewCI48756382659 pending,watcherbeingarmed; old628CI48743696998 inprogress, Triple815fcCI48729551308SUCCESS. Rootnextstatus09:58:27,standby09:58:22,2h11:23:27; nextfire735/session34999 verified. Rootgoalactive,read-onlystandbyackrequested. SourceFROZEN forwholePGO/study, docs-onlycheckpointupdatesallowed.


### 2026-12-11 10:36 UTC — isolated memory cause and exact-state experiment

Shared immutable prefix provenance plus exact action reserve passed full4,808cases/3,855,776assertions and all24 exact outcome/per-game-digest/case-digest/deterministic-unit controls with shipped cache settings. They did not solve the candidate resource problem: same gi72/seed12114076 at one worker still exceeded normal16GiB after49seconds (exit137). No broad candidate aggregate, adoption, final GT, viewer start or PRIMARY change.

A print-only production census now locates the multiplication: T7 postcombat breakpoint derivation,20-card Soulfire hand, four Orchard sources; prefix878 had563,130 retained plans and640 newly collected tails. Diagnostic intentionally stopped at4GiB; this is not a scored game. Root is testing a default-OFF per-job exact-state transposition fold, requiring COMPLETE GameState equality (hash only bucket), same used physical-source set, same summed prefix evaluation; retain the first actual DFS route. This is a sound-endpoint proposal with changed redundant plan signatures/work, not byte-identical storage. Production test demands fewer plans with exact complete physical outcome and value coverage both ways, including Escape's new Spirit target. Build/session33471/completion867 and queued focused/one-game verification/session13702/completion871 are active under the single PRIMARY lock, frozen source at orchard-prefix-state-fold-v1/source.patch. External oracle observers bypass it; deferred-payment observer boundary remains to conservatively guard before final adoption.

Original shared25c Hinata45 oldWIN5 was audited separately from the later illegal one-bank receipt: nine reveals fit its pre-MAIN2 board, but the fifth Spirit is created by the OLD on-land-entry approximation while Orchard remains untapped. Source25c LandPlay.cpp320 and AIEngine.cpp10468–10474 explicitly establish that approximation. This does not waive the standing quality bar; current legal two-bank WIN5 is verified, and making that space tractable remains open.


### 2026-12-11 10:56 UTC — guarded exact-state fold verified, adoption pending

Default-OFF fold + deferred-trigger/oracle-observer bypass passed full4,810cases/3,855,826assertions/1,395,941signatures; globallyON passed4,810/3,855,825/1,395,938, zero mismatches in both. Two focused physical-outcome/observer tests passed50assertions. All26 diagnostic games completed: prior24 exact turns and per-game digests retained; original45 d8/b0 remains6→5; new72 d8/b0 is5=5 with same physical play digest, classifying its finite-budget8vs5 as a budget miss. Pool peak2,644,100KiB and2:28.86wall, versus ~10GiB beforefold; gi48joint1CPU137540ms vs264889 prior. Individual finite-budget72 previously completed underfold at2.73GiB rather than exceeding16GiB. Exactfold alters redundant plan keys/workcounts and remainsdefaultOFF/unadopted. No broad quality verdict, GT or PRIMARY change. Storage-only sharing/reserve committed separately60b1cd3ba after its24 exact units/digests controls. Next complete clean-source paired train/newheldout study, then final Coin gates and sharedland; no mulligan/value-leaf artifacts.


### Fresh strict viewer verification — 2026-12-11 11:42 UTC

Coin source tree `a6877dbb5bd84e72bd522317c29e62ed9b15069d`, frozen PGO binary SHA256 `cd82bb79108e96771416fcf5aab0201a24439baf913487aab9c0b8986e063f60`: strict audit `build/scratch/codex-coin/final-viewer-a6877dbb` in PRIMARY completed with exit0. All20 seeded games reached genuine terminal protocol results, covering1,218 decisions. The two long finite-flip games completed201 and225 decisions. All five expected interactive types surfaced; seven types were observed. Controlled crash and missing-result outputs were rejected. Every complete choice tape is identical to the earlier326 receipt; before/after source, executable, deck/sidecar and driver hashes passed. Summary SHA256 is `7fca8fbaf82ee5a326ad8c263d4bd648f294c71e14914dba7a569a1baa17ef40`.

No viewer server was started, and PRIMARY remains unchanged. This source's broader paired Hinata/Stuffy study is still running after a measured four-worker memory exception; no aggregate adoption or final Coin regression/GT/landing claim follows from this viewer receipt. The initial16-worker guard outputs and resumed results remain separate. The complete details and next action are in `coin-flip-codex-handoff.md`.


### Narrow unlimited recovery — 2026-12-11 11:52 UTC

The two slow first-cell Hinata witnesses completed genuine depth 8 / budget 0 with the same frozen source and PGO binary as the main v5 comparison. Both baseline and joint arms won both physical games on turn 5. Game 98 had finite results 5 versus 6; game 104 had finite results 6 versus unwon. Neither unlimited job had an abandonment ceiling. Game 104's unlimited physical play digest is identical in both arms, `066d176ec28e24a9`; game 98 retains distinct turn-5 lines. Candidate CPU was 89,289 ms and 395,561 ms respectively, so recovery does not imply a cost pass.

PRIMARY `build/scratch/codex-coin/v5-early-unlimited-98-104` completed exit 0, including before/after provenance and frozen-input checks. All 68,523,972 signatures matched, with no FD or nonconvergence flag. Four-game pool wall was 7:19.67 and peak RSS 1,698,336 KiB. Exact IDs, digests, original outcomes and evidence hashes are in `receipt.json`. The full study remains active at four workers; these are two classified games, not a full-study aggregate or adoption decision.


### New paired-study blockers — 2026-12-11 12:04 UTC

Candidate Hinata seed 13117339 / game 332 proves turn 7 but realizes turn 8; the baseline wins on turn 7. A separate exact two-game trace reproduces both physical turns and play digests with unchanged source, executable and inputs. Both actual lines match through T7 Soulfire Eruption, after which only the baseline continues to the win. The Coin-only observed-suffix recorder is not enabled for Hinata, so its empty diagnostic does not establish a recording bug. This new nonconvergence remains open and blocks candidate adoption. Evidence: PRIMARY `build/scratch/codex-coin/v5-nonconv-13117339`.

Both arms also hit the canonical 2M-unit backstop at actual seed 30002 / gi1 and held-out seed 13140021 / gi0. These four physical results are absent, and the original full-study scorer must reject that incompleteness. They are not losses. The frozen main study continues; investigate genuine unlimited outcomes and cost before any complete-score or landing claim.

## Active owner: controlled Hinata stop, Stuffy independent cohort — 2026-12-11 12:24 UTC

Root remains the sole writer, with read-only standby `continuity_backup_v3`, the active Coin-then-Triple goal, a 25-minute owner timer and a separate two-hour timer. PRIMARY remains unchanged and no viewer server runs. The user wants a properly landed engine before testing. Coin mulligan/value-leaf artifacts are excluded; preserve the user benchmark, all reference originals and untracked PRIMARY files. Keep Mana's approved leaf accompanies Coin once.

At 12:18 root deliberately stopped the original Hinata comparison: engine 2445018, wrapper completion 980, exit 143. This was a controlled correctness stop, not an OOM. The completed SOLO held-out play stratum contains four 425-pair cells (1,700 pairs): baseline sum 9,255, candidate 9,286, a candidate loss of 31 turns. This is not a complete all-mode or 2HG aggregate. Original v5 remains incomplete and has no valid full score or adoption. Exact candidate seed 13117339 / gi332 independently reproduced WIN8 versus baseline WIN7 with identical physical digests to the main run. Preserve `combined-orchard-study-v5-resume4/controlled-stop.json` and all original guard/partial records.

A real executor defect is confirmed. Soulfire's rollout arms deferred acquisition after resolution, but the clean fallback executor only arms that family when Coin's observed-native receipt exists. Hinata does not enable that receipt; its absence is expected, not a capture failure. The actual T7 fallback casts Soulfire but never enters the deferred continuation and leaves eleven playable exiled cards for T8. Existing breakpoint/FD traces reproduce the exact NC without source instrumentation. A direct production scenario at `soulfire-clean-fallback/scenario-v3.json` casts Soulfire in main2 with ten Mountains, opponent life 4, and Lightning Bolt atop the library: current source wins turn 5 instead of the asserted legal turn 4. Baseline failure and full trace are preserved. After the source freeze ends, add only the clean `damage_equals_top_mv && acq_deferred` mirror to the existing deferred-acquisition condition, preserving end-of-main timing, cast-paid checks and committed-line rules; add this meaningful baseline-failing regression. Do not broaden all clean tutor families or observed capture without evidence.

Independent original Stuffy jobs are now running under the heavy lock at PRIMARY `build/scratch/codex-coin/combined-orchard-study-v5-stuffy`: wrapper session 47270, completion 1099, engine 2460312. All original 52 Stuffy/2HG jobs, 24,490 games and 12,245 pairs retain their original seeds, flags, profiles, limits and IDs; the filtered index has 26 rows. This is separate declared scope, not a fabricated completion of original v5. Default 32 workers and 16 GiB guard; actual 12:22 engine RSS was 0.45 GiB. The runner verifies frozen source/binary/sidecars and script/input hashes before and after, and writes a score marker only after actual engine success and strict complete-ID scoring. Source is CLEAN and FROZEN at a6877dbb5bd84e72bd522317c29e62ed9b15069d until this completes. Frozen PGO SHA256 cd82bb79108e96771416fcf5aab0201a24439baf913487aab9c0b8986e063f60. Do not edit active scripts or inputs. Then review full per-deck training/held-out quality and every searched slower at genuine depth8/budget0 before adoption.

Canonical 2M-work backstops omitted four actual results in original v5. A separate unchanged-source no-ceiling diagnostic completed 0 with all before/after hashes passing: training seed30002 / gi1 BOTH WIN5 at 2,407,752 units; held-out seed13140021 / gi0 BOTH WIN5 at 2,620,116 and 2,620,312 units. Peak RSS360,464 KiB, wall1:32.84, 2,690,652 signatures with zero mismatch, no FD/nonconv. These genuine outcomes do not replace guarded originals or prove the canonical guard passed. Historical c07 smoke/regression also played only four of five Hinata backstop games, so this cost issue predates the latest amendments. Actual backstop cost still must be resolved; no GT waiver, ceiling increase or silent loss scoring.

The original gi98/104 genuine depth8 recovery receipt is committed and pushed at 2820c1b05. Both recover to WIN5, but candidate gi104 costs 395,561 CPUms versus 20,489; this is a recovery receipt, not cost acceptance. Fresh strict Coin viewer protocol receipt is committed at 2efbb1c4a: all 20 terminal games, 1,218 decisions and controlled rejection tests PASS. Static coverage/provider/viewer wiring pass; Coin GT tiers remain missing. Existing GT consistency passed 1,678 cases; all-worktree reference safety passed 188 trees at 11:36.

Timers: owner PID2338368/session95822 and standby PID2338354/session49562 actually fired 12:03; next checks 12:28. Root watcher1062/session19229 and standby waiter127 remain live. Separate two-hour timer PID2338369/session37624 next fires13:23. These are active-session guarantees only; no host-crash-surviving continuation is available. Latest pushed checkpoint before this update is2820c1b05. CI watchers929 and757 remain nonblocking.

Remaining: finish independent Stuffy scope and its unlimited audit; apply and verify the narrow Soulfire fix; resolve actual canonical backstop cost and reject or remeasure Hinata policy appropriately; final source-matched PGO, one fresh pooled smoke/regression, same-pool ALL74/Coin cost gate, Coin-entry overnight, final static/viewer/GT checks, shared push-queue landing, safe PRIMARY update/build and viewer startup, then Triple Triad. No final GT or shared landing has occurred.


## Fiery Gambit searched target: cost work — 2026-12-28 18:15 UTC

Branch `wip/coin-fiery-target-20261228`: 04d6cde80 (the searched target/copy-target/stop fix, rebased onto
149964dc3) + 8f08ef3a7 (cost work). Not landed; the parent lands it with a GT accept.

**Where the original fix's cost came from** (29 high-growth std games, units vs base = 1.00):
original fix 2.57x / maxRSS 985 MB vs 321 MB. Removing the copy fan: 2.11x; removing the stop key: 1.73x;
removing both target fans (stop key only): 1.39x. Most of it was the beyond-the-horizon playout branching
on target x copy target x stop; the remainder is the in-window stop key, which is the correctness fix.

**What 8f08ef3a7 does**
- Narrowed tail rollout (`t_rollout_narrow`, beyond the horizon only): no target / copy-target / stop fan;
  keeps the stop the base dedup used to keep. Permitted greedy (playout policy past the horizon).
- `MTG_FIERY_FLIP_FOLD` (default ON, identity fold): a stop holding a lost flip at the most thumbs the plan
  can have does nothing, so its copy fan (and the target fan when the original also loses at every thumb
  count) folds to one cast. Off in human play and with blind flips.
- Completeness: the Krark copy may target any legal creature except the original's target (the old fan could
  not hit the second of two identical Spirits).
- `MTG_FIERY_OPPOSING_DOMINANCE` (default OFF, USER decision): goldfish strategy-stealing prune of
  own-creature targets while an opposing creature is legal.

**500-game A/B** (400 std seed 61001+c / gi c, 100 2HG seed 62001+c life 30 heads 2; d5 b20, profile,
MTG_PGO=0; side slot 2x6 threads). Units are the currency (ms are box-load dependent across runs).

| Arm | net turns (std / 2HG) | slower | faster | units/game | x base | peak RSS |
|---|---|---|---|---|---|---|
| base 149964dc3 | — | — | — | 213,367 | 1.000 | 2.08 GB |
| fix (8f08ef3a7) | +4 / 0 | gi49 6→7, gi240 4→5, gi304 6→7, gi369 5→6 | none | 226,856 | 1.063 (std 1.048, 2HG 1.165) | 3.93 GB |
| fix + OPPOSING_DOMINANCE=1 | +2 / 0 | gi49 6→7, gi240 4→5 | none | 221,990 | 1.040 (std 1.030, 2HG 1.106) | 1.89 GB |

Identical digests: fix 478/500, fix+dominance 483/500. Dominance vs fix: 493/500 identical, gi304 and gi369
return to base's exact games.

**Recovery ladder (fix binary)**: gi240 T4 at d5 b80 (= base); gi304 T5 at d5 b80 (< base T6); gi49 T7 at
d5 b80 and b320, T6 at d8 b0 (= base, 6.6M units); gi369 T4 at d8 b0 (< base T5). Every slower game recovers.
Mechanisms: gi240 diverges at T2 (Shivan Reef + Krark's Thumb instead of Sulfur Falls; no Muddle transmute
on T3); gi304 casts Fiery in main 1 at T6 instead of base's main-2 chain (budget dilution).

**Memory**: the 3.93 GB peak is one game (2hg_gi57, alone in flight, plan cache 13M, 6.14M units vs base's
4.98M): per-decision TT fill bounded by a RAM-derived cap (MemBudget sizes from MemTotal/2, not
`MTG_RSS_CAP_GB`). Not a leak. The original fix's 4 GB cap kills came from the full rollout fans, now gone.

**Verification**: the committed (DIAG-free) binary reproduces the measured binary's digests on 16/16 sampled
games; unit run below.

Unit run (build of 8f08ef3a7's source): 5698/5698 test cases pass, including the 14 Fiery cases (795 assertions).


## Fiery searched-target round3 held-out validation — 2026-12-28

The frozen `addd7992d` engine remains **held on the wip branch**: net turns are positive, so the standing
net <= 0 adoption gate fails. No shared landing or GT accept. `MTG_FIERY_OPPOSING_DOMINANCE=0` explicitly;
its disposition remains the user's decision. The engine source tree is
`ca8d46b373cf73073058cda1c4e133f1b4e0f50a`.

Round3 adds opposing-entry-age, copy-swap and stop identity folds, and extends Fiery playout narrowing to
all beyond-horizon rollout turns. Historical A is **149964dc3**. The exact 500 held-out jobs reuse r2's
A results and play settings: 400 std, 100 2HG, d5 b20, shipped profile, seed/gi paired. Deck, profile,
card data and complete deck-folder bytes match A. Round3 B ran as **one 500-job, two-thread pool** under
the common side lock and lane2, 4 GiB process cap, MTG_PGO=0. These resource settings differ from the
historical A run; turns and work units are compared, observed wall times are not a speed claim.

| Format | Games | A mean turn | B mean turn | Net turns | Slower / faster | Identical digest | A units/game | B units/game | Work ratio | Excluding bottoming |
|---|---:|---:|---:|---:|---|---:|---:|---:|---:|---:|
| Standard | 400 | 4.3775 | 4.3825 | +2 | 2 / 0 | 384 | 231096.98 | 241172.45 | 1.043598 | 1.052972 |
| 2HG | 100 | 4.54 | 4.54 | 0 | 0 / 0 | 96 | 142446.41 | 174283.50 | 1.223502 | 1.250829 |
| All | 500 | 4.410 | 4.414 | +2 | 2 / 0 | 480 | 213366.866 | 227794.66 | 1.067620 | 1.084655 |

Only gi49 (6→7) and gi240 (4→5) remain slower. Gi304 and gi369 return to A's exact digests at the original
settings. 2HG gi57 retains A's T6 and digest but uses 7023711 units versus A's 4976817; it is the final
expensive tail. B completed rc0 at 22:07:48 UTC: observed wall **3731.76 s**, maxRSS **3407524 KiB**.
Historical A: wall 3022.50 s, maxRSS 2079512 KiB, with different thread/load conditions.

Current-source canonical incremental build (`./build.sh release -- --target mtg mtg-test`) passed:
28.82 s, 1625844 KiB maxRSS. Full unit target passed **5701/5701 cases, 4097767/4097767 assertions**:
523.11 s, 1585096 KiB maxRSS. The unit-only lifetime repair makes `GambitCasts` own Action values rather
than returning pointers into temporary `CollectActionsForTest` vectors; engine source stayed frozen.

Evidence: `logs/coin-fiery/round3-{A,B}.out.gz`, B stderr, A/B time files, `round3-comparison.json`,
`round3-manifest-B.json`, full unit output/error archives and `round3-units.time`. Strict comparator rejects
missing, duplicate or incomplete rows. Manifest SHA256:
`255aadc2d3e34e42a408fd470bfefb4c54fc19601f67342b6b33e69a83ec4117`.

**Recovery completed rc0**, all six jobs with explicit ignore-play-profile:

| Game | A / B turn | d5 b80 | d5 b320 | d8 b0 | Classification |
|---|---|---|---|---|---|
| gi240 | 4 / 5 | T4, 72049 units | T4, 78580 units | T4, 5946 units | Budget-sensitive |
| gi49 | 6 / 7 | T7, 2919268 units | T7, 3671089 units | T6, 6603164 units | Horizon-sensitive at tested budgets |

Both slower games recover at unlimited. The pooled ladder finished at 22:16:09 UTC: observed wall
478.43 s, maxRSS 2158496 KiB, two threads / 4 GiB cap. Full rows, manifest, stderr and classification
are preserved under `logs/coin-fiery/round3-recovery*`.

**Causal traces completed**: both A games and both B games exactly match the original 500-game rows in
win turn, digest **and work units**. Source and binary hashes stayed unchanged. Every logged state and action
before the first differing phase is identical: 21 phases for gi49, five for gi240.

- **gi49 first differs at T6 MAIN_1.** Both play Mountain and tap Orchard. A then sacrifices the newly played
  Mountain through Tavern Scoundrel, makes four Treasures, attacks, and casts Stitch in Time in MAIN_2.
  B casts Stitch immediately in MAIN_1, then spends its four Treasures on Chance Encounter in MAIN_2.
  A reaches the extra turn with six Treasures and develops the Scoundrel/Braingeyser chain; B reaches it
  with zero Treasures and delays the Braingeyser chain until T7. The tested d5 budgets do not recover this
  line, while d8 unlimited does.
- **gi240 first differs at T2 MAIN_1.** A plays Sulfur Falls and holds Thumb; B plays Shivan Reef and casts
  Krark's Thumb. A transmutes Muddle for Scoundrel on T3, while B does so on T4. A's Fiery/Stitch line wins
  T4; B's wins T5. All larger-budget recovery rungs restore T4.

The actual Fiery creature targets agree in each A/B pair (gi49's opposing 1/1; gi240's Orchard Spirit).
These are different setup/phase-order divergences before Fiery is in hand. The evidence does **not** identify
one shared bad creature pin or justify a Fiery-target heuristic change. Recovery supports budget/horizon
sensitivity; the action traces alone do not prove a particular internal root score or fan-order mechanism.
The concrete next diagnostic decision, if the parent continues tuning, is gi49 T6 MAIN_1's Scoundrel-first
versus Stitch-first line, separately from gi240 T2's land/Thumb line. No additional A/B or tuning was started.

A's two-job trace pool used two threads, cap4GiB:87.09s,544336KiB peak. Curses acquired the side lock before
B; after proving the B queue never launched an engine, root authorized a B-only exception: normal shared
lane1, cap3GiB, CPU2/threads1, fresh available>=6GiB, bypassing the side lock beside Curses. Admission had
11133364KiB available. B finished rc0:105.17s,302240KiB peak. One-CPU affinity changed automatic cache sizing
(memworkers1 versus32); exact original turns/digests/units validate these diagnostic traces. No timing or
memory improvement is inferred from the different resource conditions.

Evidence: `logs/coin-fiery/round3-trace-*` contains both full trace pairs, manifests, strict first-difference
comparison, admission/resource records and queued-replacement proof. `round3-trace-comparison.json` includes
the exact preceding state and both first differing phases. Continuity: `docs/design/coin-fiery-round3-continuity-20261228.md`.

Windows CI: old52378328304 (89a8bbe96) failed only on the two stale unary* test-helper uses at448/451, already
fixed by52443a05f and covered by the successful current Linux unit run. Corrected52383382674 (2d55415e4) is
running its Windows build as of22:35UTC. Root inherits that nonblocking watch and the broader Coin backlog.
