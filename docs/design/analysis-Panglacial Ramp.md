# Panglacial Ramp: analysis ledger

Deck: `decks/Panglacial Ramp/Panglacial Ramp.cod` (WBG ramp). Mirari's Wake and extra land drops into a lethal Debt to
the Deathless, with Panglacial Wurms cast from the library during a search. The Wurm itself is a separate change
(branch `panglacial-wurm`), rebased onto this one.

## Decisions

| Item | What was done |
|---|---|
| Mirari's Wake | `land_tap_bonus_same_as_land`: the added mana is the type THAT tap made, one per Wake, in every payer. A pool projection of a land that has not tapped yet stays "any of its types". The payability cache key counts it. Anthem through `lord_effect`. |
| Debt to the Deathless | Exsanguinate's drain with `x_drain_multiplier` 2. One helper, `XDrainPerHead`, is read by both worlds, the damage projection and the lethal fold. |
| Farewell, Merciless Eviction | One shared resolver, one cast variant per legal set of modes, both players affected. |
| Kodama's Reach, Indatha Triome | Cultivate's and the other Triomes' existing parameters. |
| Routing | `PanglacialRampProvider`, first in the chain, on Wake's and Debt's own parameters. |
| Burgeoning + shock land | Provider decision, not a general rule: during the opponent's turn the land enters tapped and no life is paid. It untaps before this deck can use it, except for a search that casts a Panglacial Wurm on that turn: while a search land is untapped the untapped entry is a searched option of the put. A deck with instants or off-turn abilities would want it untapped, so every other deck keeps paying. |
| Debt at X = 0 | Not offered to the search (it does nothing); every X from 1 up to the smallest lethal X is searched. |

## Decided by the USER (2026-12-26)

1. Cast order: approved with two changes (checkpoint 09:30).
2. Land searches: two green, then two white and two black, pruned heavily (checkpoint 09:35).
3. Hold a fetchland for the opponent's turn: NO. "Yeah, we don't need to hold fetch lands in this deck."
4. Mulligan settings: unchanged. "For mulligan settings I would probably prefer to leave it as-is. The reason being that
   our goal is to have a mulligan table and I even recently removed this from the performance bar so agents would not use
   skimping on mulligans to avoid optimizing properly."
5. Cost bar: 0.65x Hinata with mulligans excluded: on origin since 236f0575e (CLAUDE.md, "THE COST RULE"; `suite_gate.py --cost` still computes the retired 3x metric). Verdict in work units at each deck's shipped play setting, ms beside: `python3 logs/panglacial/land/bar.py`.
   The USER, first: "essentially the new rule is 0.65 x Hinata with mulligans excluded."
   The 3.40x and 5.46x figures below included
   mulligans and do not apply.

## Simplifications to disclose

- Farewell and Merciless Eviction are never cast by the AI. The simulated opponent has nothing worth exiling, and they
  would exile our own permanents. The simulator therefore undervalues them: a list screen that cuts them will look
  better than it is.
- On the opponent's turn a fetchland or Krosan Verge is activated only right after a Burgeoning put, and only to cast at
  least one Panglacial Wurm during the search (`LibrarySearchOffMainBank`, searched; human play is asked). A plain crack on
  that turn is not offered. A fetchland already in play is cracked at our own end step unless `MTG_PANGLACIAL_CARRY_FETCH`
  (default off) keeps it.
- Cultivate and Kodama's Reach are searched as one spell (`PlanIdentityFold`): no card of the deck splices onto Arcane. Not with either name in hand twice: then the end states really differ (lands left untapped).
- Arbor Elf style untappers together with Wake would still project the extra mana as any colour. No list holds both.

## State

See the end of this file for what was built and tested.

## Claude-play sweep
- commit: `b094204c1` (before the speed folds and the rebase)
- seeds: 970001-970018 games: 18 (all won, T5-T7; six Opus players, `logs/panglacial/sweep/P1..P6.md`)
- flags: 0 unresolved (3 fixed, 1 known limit)
  - Line-payer restart asks a human prompt twice and leaves phantom events: FIXED `0551f08c3`
  - Human menu takes 50-200 CPU-s on some boards: FIXED `10f57e7bf` (53.6 / 10.6 / 21.6 -> 5.4 / 1.6 / 2.9 CPU-s)
  - Human payment holds a float the untapped lands still make (taps one land too many): FIXED `851bb6c3e`, with the reserved-land check on top
  - Farewell then Debt X=2 is labelled DROPS though 12 floated mana pays both (970015); Debt first is offered and better. Traced 2026-12-25: the line payer exhausts its own space (exhausted=1, capped=0, 19,064 nodes) because it never taps lands beyond a spell's cost before Farewell exiles Mirari's Wake. Human play only (the AI never casts Farewell); known limit
- Wording fixed: the library-cast prompt, and the name of a fetchland cracked at the land drop. Cosmetic, open: that route logs no search event.
- Not exercised: Merciless Eviction (sideboard).

## Checkpoint 2026-12-26 10:35 UTC

- **COST BAR PASSES (0.65x Hinata, mulligan trials out, one batch, work units):** all d5 b20 games 0.34x (74 games); one-on-one 0.29x (50), 2HG 0.44x (24). Time: 0.30x / 0.24x / 0.42x. d3 b10 0.24x. Hinata d5 b30: 300 games, 79,351 units and 43.4 s a game. Mulligan trials are 86% of this deck's units. `logs/panglacial/land/bar.py`.
- Scenarios 46 of 46.
- Still running in the same chain (`logs/panglacial/land/chain.out`, ends LAND_DONE): `mtg-test` build, full units, prune on vs off (280 paired games), bottoming cut identity.
- Then: slower games at depth 8 budget 0, reference replay, budget-0 rows, tiers, `verify_deck.py`, landing.

## Checkpoint 2026-12-26 09:37 UTC

- Rebased onto origin 5066130b0. Land rule written (`panglacialland` in DecisionProviders.cpp, `MTG_PANGLACIAL_LAND_PRUNE`, default ON) with tests; per-job `bottom_ms` cherry-picked from the Cantrips session (7895c35de).
- **Running** under the heavy lock: `logs/panglacial/land/run2.sh` (`chain.out`, ends LAND_DONE): build, scenarios, `bar.json` (cost beside Hinata, mulligans excluded), `mtg-test` build and full units in 6 shards, `ab.json` (prune on vs off, 280 paired games), bottoming cut identity. Do not edit `src/` or `test/` until it ends.
- Next: slower games at depth 8 budget 0; reference replay; if over 0.65x, profile the non-mulligan games.

## Checkpoint 2026-12-26 09:35 UTC (before a compaction)

**USER 2026-12-26, land searches (verbatim):** "I would generally aim for 2 of each black and white so you can guaranteed cast Debt, at the same time getting a good amount of green for Wums and other spells. At least 2 green is the priority early but you should usually get shocklands in goldfishing. We should prune all of this heavily because the colours are relatively easy in this deck."

NOTHING below is compiled. In the tree: the approved cast order plus `WakeAfterCastDomain`, and `MTG_BOTTOM_REFINE_CUT` (AIEngine.cpp). My earlier build and the cut chain were stopped on purpose; the land rule changes `DecisionProviders.h`, so all three go into ONE build.

Land rule to write (`PanglacialRampProvider`; model: `KeepManaProvider` LandSearch* hooks; lever `MTG_PANGLACIAL_LAND_PRUNE`, default ON as the USER asked for it, heurarm entry like `KEEPMANA_LAND_PRUNE`):
- Count sources of G, W, B among our lands in play and non-fetch lands in hand. Rank picks by, in order: more lands; least green shortfall against 2; a colour the hand needs and we lack (`LandSearchLackMask`); least W + B shortfall against 2 each; more green; more colours; name.
- Keep ONE pick: Krosan Verge, a held fetchland, the land-drop crack (already width 1 through `OnPlayFetchWidth`). Cultivate / Kodama's Reach: the best pair in both arrangements (which one enters, which goes to hand). A fetchland whose best pick is the tapped Triome also keeps the best shockland (width 2, `OnPlayFetchWidth` too).
- Override `LandSearchPickOrder`, `LandSearchFetchPickOrder`, both widths, `LandSearchPickOrderKey` (fold the three clamped counts into bits 5..21 plus a lever bit), `FetchSearchCandidates`. Human play and `MTG_UNPRUNE=landpick` stay unrestricted.
- Tests: pick tables per colour state; scenarios that name an exact fetch may move, check each against the rule before touching it.
- Measure: prune ON vs OFF, 280 paired games (`logs/panglacial/bottom/m.json` seeds); slower games must recover at depth 8, budget 0, or be brought to the USER.

Then: build `mtg` + `mtg-test` under the heavy lock; units (wake order test, routing row, Panglacial cases) and 46 scenarios; `logs/panglacial/cut/run.sh` (on / off digests must match; it builds first, harmless); cost gate with the middle and quick settings.

## Checkpoint 2026-12-26 09:30 UTC

- **USER 2026-12-26, cast order APPROVED:** "Technically Mirari's Wake before Exploration might make sense in some rare cases because it doubles the mana of the land tapped for Exploration. Usually you want the other order for cost reasons. Burgeonning Can go before Panglacial since it doesn't help cast anything this turn." and "Otherwise the order is fine."
  1. Exploration
  2. Mirari's Wake (ahead of Exploration when only that pays for the whole set: `WakeAfterCastDomain`)
  3. Cultivate
  4. Kodama's Reach
  5. Burgeoning
  6. Panglacial Wurm (from hand)
  7. Debt to the Deathless
  8. Farewell (human play only)
  9. Merciless Eviction (human play only)
- Walk supply bound: 13-deck self-check 493,863 calls, 726 proved short, 0 violations; full units 5,477 of 5,478 (the routing table lacked this deck: row added); scenarios 46 of 46. It changes no play and gives NO measurable speed gain on the gate's games (same units).
- Gate games again (before the next item): middle setting's worst case 155 CPU-s a game (2HG d5), about 3.4x.
- The remaining cost is flat (largest function 3.8%). Two-stage bottoming had none of the trial cuts the one-stage path has: `MTG_BOTTOM_REFINE_CUT` (default ON, exact) adds them. Running: `logs/panglacial/cut/run.sh` (`chain.out`, ends CUT_DONE): on and off must give identical digests on Gods, Beasts, Melira Pod (tables off) and this deck.
- Next if still over 3x: compare a depth-0 first pass with top 3 / top 5 (Melira Pod and Beasts ship such settings) on the 280 paired games.

## Checkpoint 2026-12-26 08:25 UTC

- Discard thread check: 16 decisions identical at 4 and 12 threads.
- Discard analysis (400 games, d3): only 2 real discard decisions, both already best as played, so no order was derived and no A/B ran (`logs/panglacial/gate2/discard.out`). Current ranking kept; the choice stays the USER's.
- Running: `mtg-test` build, then `logs/panglacial/bound/run.sh` (Release build, unit filter, 13-deck self-check, timing); read `logs/panglacial/bound/chain.out`, ends BOUND_DONE. Do not edit `src/` or `test/` until then.

## Checkpoint 2026-12-26 06:45 UTC
- **Cost gate's own games** (`logs/panglacial/gate2/cost.out`, beside Hinata at 45.8 s a game): depth 1, budget 1, top 2 = 161 s = 3.52x FAIL; depth 1, budget 1 = 113 s = 2.47x PASS. Contention moves these (one Hinata game took 1,178 s here and 4,204 s last time).
- **Speed fix under test:** `SeqWalkProvablyShort` now covers this deck's cards and no longer credits a joining land bonus to the lands that paid for it. Mirari's Wake then Debt lines that are short on mana count went to the line payer, which searched each to exhaustion (77% of one 40 s game; 1,855 of 1,879 attempts failed).
- Discard thread check: 16 decisions on Cipher, 4 and 12 threads identical.
- **Running:** `gate2/rest.sh` (discard analysis, then the unit test build), then `logs/panglacial/bound/run.sh` (build, unit cases, bound self-check on 13 decks, timing; ends with BOUND_DONE).

## Checkpoint 2026-12-26 05:20 UTC
- **Bottoming comparison done** (280 paired games an arm: 200 one-on-one, 80 2HG, d5 b20; `logs/panglacial/bottom/an.py`). CPU-s a game and net turns lost against the current setting:

  | setting | one-on-one | 2HG | net turns lost |
  |---|---|---|---|
  | current | 221 | 166 | 0 |
  | depth 1, budget 1, top 2 | 95 | 99 | 1 |
  | depth 1, budget 1 | 68 | 65 | 5 |
  | 600 units | 66 | 62 | 5 |

  No arm was faster in any game. Recommendation: top 2. The USER decides; nothing is adopted.
- Rebased onto origin ac23256b3 or later (old tip: branch `panglacial-prerebase-1226`). Conflicts were both-sides additions only.
- **Running:** `logs/panglacial/gate2/run.sh` (`chain.out`, ends with GATE2_DONE): build, the two lighter settings on the cost gate's own regression games beside Hinata, thread check (Cipher), discard analysis, unit test build.

## Checkpoint 2026-12-26 02:15 UTC
- Cipher landed at ac23256b3 (02:10 UTC). This branch is still on 461e7e8bc: rebase onto origin before the next build.
- **Running:** the bottoming comparison (`logs/panglacial/bottom/run.sh`, results `out`, wins in `build/scratch/pangl/bottom/wins`), about 3 h.
- **Then:** put its numbers to the USER (a lighter setting is their decision); discard analysis (stage 9); more speed work; `suite_gate.py --cost`.

## Checkpoint 2026-12-26 01:35 UTC
- **Cost gate FAIL, 5.46x Hinata** (353.8 vs 64.8 s a game; worst case 2HG d5 on 24 games; one-on-one d5 is 193 s, 2.99x). NOT added to the suite; Cipher lands alone. Getting under 3x is the first goal.
- Stages 1-6 passed: 1,153 references replay; 712 human plans, 0 mismatches; opponent's-turn window 0 turn changes in 80 games (census 0); carry fetch net 0 (one game faster, one slower); profile committed; nonconv 0, fd-diverge 0.
- Budget-0 screen: most blocks hit the 60k-unit cap (`logs/panglacial/verify/b0.out`; use blocks that played fully).
- **Next, once Cipher has landed:** `flock build/.heavy.lock bash logs/panglacial/bottom/run.sh` (4 arms x 280 paired games: base, d1 b1 top-2, d1 b1, units 600). Adopting a lighter bottoming search until the keep table exists is the USER's decision.
- **Owed:** discard analysis (stage 9, now multi-threaded). Its 1-vs-12-thread check was vacuous (Creature Giving: 0 decisions); repeat it on a deck that really discards.

## Checkpoint 2026-12-25 13:15 UTC (parent session)
- Build at the withdrawn two-copy fold: units 194/194, scenarios 46/46. The nine stages are running (`logs/panglacial/stages/chain.out`).
- Cipher (worktree `cipher`) has all three tiers accepted; both decks land in one batch.

## Checkpoint 2026-12-25 08:05 UTC (parent session)
- **Work only from `panglacial-next`** (HEAD includes the reserved-land check and the suite entry rows; the two-copy twin fold was tried and withdrawn). `panglacial-wurm` is finished: 170 cases of which 2 had wrong expectations (fixed here), 2,910 games of other decks unchanged, folds d3 5.775 -> 5.775, d5 5.875 -> 5.850, CPU 158 -> 131 and 177 -> 153 s a game.
- **Queued on the heavy lock:** build, units, scenarios, slow menus (`logs/panglacial/next1.log`, `probe1.log`), then `logs/panglacial/stages/run.sh` (`chain.out`; `STAGES="4 5"` reruns a subset): 1 saved references, 2 human plan realised, 3 opponent's-turn window against `firstlook2` (crossing census must be 0), 4 `MTG_PANGLACIAL_CARRY_FETCH=1`, 5 baseline profile, 6 nonconv / fd-diverge, 7 cost gate, 8 budget-0 screen, 9 discard analysis.
- **Then:** pick two backstop blocks per tier, commit the profile, three tiers, accept, `verify_deck.py`, land. USER 2026-12-25: finish everything except artifact generation (mulligan profile, value leaf).

## Checkpoint 2026-12-25 06:10 UTC (parent session)
- **Branches:** `panglacial-wurm` (776a57825) is the measurement tree for the speed folds; `panglacial-next` = the same rebased onto origin 461e7e8bc plus the three human-play fixes and the opponent's-turn Wurm (072ec81cd). Land from `panglacial-next`.
- **Speed folds:** the review (`review-perf.md`) found the ramp-twin fold ran after the breakpoint variants recorded their base index, which loses lines at every budget; it now runs before (776a57825), pinned by a test.
- **Running:** build + unit + scenarios (`panglacial-wurm/logs/panglacial/build6.log`), then the 2,910-game replay of other decks and the 80 "after" games (`games2.log`; "before" is `games1.log`: d3 5.775 / 158 CPU-s, d5 5.875 / 177 CPU-s).
- **Review of the four new changes** (`review-next.md`): gaps 1, 2 and 7 fixed in f027ebda5 (uncompiled). Open, low: 5 and 6 (human float release may strand a colour; add fixtures), 8 (crossing pin overflow in 2HG; census).
- **Queued on the heavy lock** (order not fixed): `panglacial-wurm` build6 -> games2; `panglacial-next` build + units + scenarios (`logs/panglacial/next1.log`) + slow-menu CPU probe (`probe1.log`, old 53.6 / 10.6 / 21.6 CPU-s); Cipher's chain (`cipher/logs/cipher/final/chain.out`).
- **Next:** (1) read those; (2) replay any slower game at budgets 60 / 200 / 600; (3) replay all saved references and `test/human_plan_realised_check.py` (851bb6c3e changes human payment for every deck); (4) paired A/B of the opponent's-turn window, and of `MTG_PANGLACIAL_CARRY_FETCH=1` for the USER; (5) trace the Farewell + Debt X=2 drop; (6) coverage DONE (20 of 20 full, 9 of 9 costs match), baseline profile, `suite_gate.py --cost`, three tiers, harnesses, discard analysis, `verify_deck.py`; (7) land.
- **USER question added:** hold a fetchland across turns for the opponent's-turn Wurm? Off (the 2026-11-14 ruling); a turn-4 win in `panglacial_wurm_burgeoning_heath_not_carried.json` is missed because of it. Measure first.

## Checkpoint 2026-12-25 05:00 UTC (parent session)

- Branch `panglacial-wurm` holds everything (the sibling branch `panglacial-analysis` is an ancestor's line; do not use it). Last green commit b094204c1: 166/166 unit cases, 35/35 scenarios, 2,910 games of 13 other decks unchanged.
- First look (no profile): d3 b10 5.775, 158 CPU-s a game; d5 b20 5.875, 177 CPU-s a game (40 games each). Suite limit is 3x Hinata, about 160. 80-90% of the work is mulligan bottoming (`logs/panglacial/perf-diagnosis.md`).
- WIP 3ae4d8749: four speed fixes, NOT compiled. Build queued on the heavy lock (`logs/panglacial/perf_build.sh`); read `perf-handoff.md`. A soundness review is being written to `review-perf.md`.
- Next: build green; paired 80-game units comparison, slower games replayed at bigger budgets; apply the review; split into one commit per fix; rebase onto origin; then the opponent's-turn window (`logs/panglacial/bank2.py`, with review-B findings 3 to 5) as its own commit; analyze-deck Stages 3 to 6 (coverage, profile, cost gate, three tiers, harnesses, play sweep, `verify_deck.py`).
- Handoffs: `logs/panglacial/{impl-A,impl-B,integrator,perf}-handoff.md` (impl-A in the `panglacial` worktree).

USER questions open: cast order (default Exploration, Burgeoning, Wake, Cultivate, Reach, Wurm from hand, Debt; Debt first when lethal); fetch / Verge targets guaranteeing one white and one black source (default: missing colours, then duals); fetch hold across turns (`MTG_PANGLACIAL_CARRY_FETCH`, off; to be measured); a much lighter bottoming search until the keep table exists (only if the sound fixes do not reach the limit; not used).
USER instruction: started 2026-12-24 ~23:25 UTC to use inference budget over the following 7 hours.

### Checkpoint 2026-12-26 12:45 UTC
- Units on ab38fceff: 5,486/5,489. Two stale tests (land rule) fixed; one real gap: Wake + Exploration + Cultivate on 4 Forest 3 Plains
  needed the Wake-first order AND the line payer. Fix (uncommitted until built and green): `WakeFirstOrder`, both payability sites.
- Land rule on vs off, 280 paired games (no win by turn 8 counted as 9): see `logs/panglacial/land/pair.py ab on ab off`; units 13.1M vs 57.0M.
- Running: `chain.out` (cut identity) -> `next.out` (build, scenarios, wf replay, units) -> `recchain.out` (slower games at d8 b0). Markers
  LAND_DONE / NEXT_DONE / REC_DONE; pids `pid`, `next.pid`, `rec.pid`.
- Then: re-check cost bar with the fix, commit, references, rebase, tiers, verify_deck, land.

### Checkpoint 2026-12-26 14:05 UTC
- Bottoming cuts on vs off: 434 games (Gods, Beasts, Melira Pod with tables off; this deck), same win turn in all, same digest in 9 of 10
  blocks. The tenth (Gods 42001 game 52) bottomed another copy of the same card after a skipped trial. Kept; the code comment now says so.
- Wake-first, second half: the apply never asked for the exact walk because the aggregate decider called Exploration, Wake, Cultivate
  payable. `AuraPayableOrder` now takes `WakeAfterCastDomain` too.
- Land rule (USER's), 280 paired games: one-on-one 14 faster, 7 slower (net -7 turns); 2HG 9 faster, 8 slower (net 0). Slower games at
  depth 8, unlimited budget: 2 of 15 recover. Read game by game: the lines part at a different fetch or search, which reshuffles and
  deals other draws; no slow game was short of a colour. The rule stays.
- Running: `logs/panglacial/land/fix2.sh` (`fix2.out`, ends FIX2_DONE): builds, scenarios + units, cost bar, budget-0 screen, 280-game replay.
- Next: commit, budget-0 rows, rebase, tiers (smoke, regression incl. references, overnight once), `verify_deck.py`, land.

### Checkpoint 2026-12-27 01:15 UTC
- Rebased onto origin f6dc498ef. Smoke + regression ALL PASS: 848 existing rows unchanged in every game, 12 new Panglacial rows accepted.
  All 1,153 references replay (0 drift); scenarios 46/46.
- Official cost gate (`suite_gate.py --cost --no-run`, same pooled run as Hinata): PASS, 0.295x in units (limit 0.65x), 0.200x in time.
- Running: the overnight tier for this deck only (`logs/panglacial/land/overnight.sh`, `overnight.out`, ends OVERNIGHT_DONE), then
  `post.sh` (`post.out`, ends POST_DONE): value-tie check (720 games) and `verify_deck.py`.
- Next: accept overnight, read the verification, land through the push queue, watch CI.

### Checkpoint 2026-12-27 03:50 UTC
- **Landed** bbe256c68 (all code, smoke + regression ground truth). Its Windows build failed: a unit test used a variable named `far`, a
  windows.h macro. Renamed; the fix lands through the urgent lane together with the overnight ground truth.
- **Overnight tier** (once, this deck): 18 new rows, no failures. One-on-one d5 5.65 (400 games), d3 5.68 (400); Two-Headed Giant d5 5.24 (80).
- **Value tie-break:** 8 of 360 paired games changed (5 better, 3 worse): no direction. The default (on) stays.
- **`verify_deck.py`: GATE PASS.** Coverage 18/18, viewer, mismatch harness, play invariants, suite, provider policy.
- **Mulligan profile and value leaf: not started** (USER: everything except artifact generation).
- **Owed, no engine effect:** branch `wip/panglacial-followups` (one commit: Panglacial Wurm in the card snapshot, one comment path). It
  touches `src/`, which would force a full smoke by itself, so cherry-pick it into the next landing that changes `src/`.
- **Known limits:** the AI never casts Farewell or Merciless Eviction, so simulation undervalues them; land entry order can occasionally decide
  the leftover colour; a shockland found on the opponent's turn enters tapped; a fetch cracked at the land drop logs no search event.

## USER reference games vs the search (2026-12-27)
Ten hand-played games (`references/Panglacial_Ramp`, s1..s10), same opening hands forced, d5 b20, no mulligan table. Strict viewer replay: 10 ok.

| seed | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | mean |
|---|---|---|---|---|---|---|---|---|---|---|---|
| USER | 8 | 6 | 7 | 7 | 7 | 6 | 5 | 6 | 6 | 7 | 6.50 |
| search | 7 | 6 | 7 | 6 | 6 | 5 | 5 | 6 | 6 | 6 | 6.00 |
| blind search (`blind_salt` 0..9, mean of 10) | 7.1 | 6.0 | 7.0 | 7.0 | 6.6 | 6.9 | 5.0 | 6.1 | 6.3 | 6.5 | 6.45 |

No shortfall. The search's 0.50-turn lead is almost all knowledge of the library order (0.45 of it goes when blinded). Clearest case: s6 T4,
Debt to the Deathless instead of the USER's Panglacial Wurm, right only because a second Debt is the T5 draw; no blind sample wins on T5.

## Cleanup-discard bucket policy (USER design 2026-12-27; built, on/off neutral)

The USER's words are quoted at `panglacialshed` in DecisionProviders.cpp. Lever `MTG_PANGLACIAL_BUCKET_DISCARD`, default ON.
Buckets: mana 4 (up to two two-land cards: Krosan Verge, Cultivate, Kodama's Reach; the rest lands by colour need); Debt 1, else a Wurm; Wake 1; Exploration 1, else Burgeoning.
USER, later: once we have enough to reach five lands, the later mana goes below Debt and Wake, from the opening hand on too: mana is kept only until five lands are reached, a two-land card counting two
(USER: "three lands + cultivate for example would go first and then Mirari's Wake and then Debt"), at most 4 cards, with 3 real lands among them.
USER 2026-12-27: the order also decides mulligan BOTTOMS (the coming policy, `MTG_BOTTOM_VIA_DISCARD`, another session's branch wip/notrade-cantrips-20261222;
docs/design/bucket-bottoming-test-lever.md there; it asks this hook once per bottomed card). It goes in before Panglacial's mulligan profile. Rulings: on four cards keep two lands + Krosan Verge + Wake;
on five, Exploration over Debt or the fourth land; with a Cultivate, the lands that cast it come first ("You need to be able to use your acceleration").
"I would rather keep 3 lands + cultivate over 2 lands, cultivate and exploration or 3 lands and exploration. But if one of the 3 were krosan verge I would keep the 3 + exploration likely." Then, replacing that last part: "3 lands + Cultivate is still
probably better there than keeping the exploration since we don't have enough to use it with. So only in the 4 land + exploration would you drop a land to keep exploration."
Ladder, most protected first: (1) Verge and lands to three real lands, or three lands + one Cultivate / Reach; (2) Wake; (3) a second two-land card while short of five lands; (4) Exploration, else Burgeoning, if three real lands are there, then lands to five;
(5) Debt, else a Wurm; (6) Exploration, else Burgeoning, otherwise; (7) every further land and two-land card; (8) spare copies and the mass exile.
USER 2026-12-27, last: "Extra lands and acceleration are also useful in the deck, particularly if you have extra space and exploration, but those would only go at the end. Certainly we want to keep land drops beyond five
once we get later in the game as much as our hand allows this." So spare mana now outranks a second Debt or Wake (it was below them); one Debt and one Wake still outrank it.
Details I filled in, told to the USER: a Wake / Exploration / Burgeoning in play fills its bucket; spare lands go by colour need, then in the order below; order inside the overflow:
Farewell, Merciless Eviction, Panglacial Wurm, Burgeoning, Exploration, Debt to the Deathless, Mirari's Wake, Plains, Swamp, Godless Shrine, Forest, Indatha Triome, Overgrown Tomb, Temple Garden, Wooded Foothills, Verdant Catacombs, Windswept Heath, Krosan Verge, Kodama's Reach, Cultivate.
Evidence for the old rule: 2 cleanup discards in 400 games, both optimal, so no measurable gain is expected.
**On/off result (2026-12-28, 200 paired games, d5 b20, seeds 7001-7200, same bottoming in both arms):** 0 slower, 0 faster; 2 games changed play (7029, 7041).
USER 2026-12-27, approving the buckets: "But otherwise your rule for the deck looks good. When the Cantrips (ideally or some other deck) change lands for using the discard heuristic let's pick it up and test out the same for Panglacial."
Bar for the bottoming switch (USER, same day): "The goal is to show that it doesn't lose signficantly when the lookahead bottoming is confounded. If that is the case we can just adopt. Otherwise let me know and we can discuss where it is losing out."
So: paired seeds, bucket bottoming against lookahead bottoming, both unconfounded and confounded (`MTG_CONFOUND_BOTTOM=3`) in one pooled batch, sized to resolve about 0.05 turns. No significant loss when confounded: adopt without asking. Otherwise report the losing games by mechanism.
Trigger: `git grep -l MTG_BOTTOM_VIA_DISCARD origin/phase-1-2-deck-analyzer -- src` finds it (2026-12-27 12:20 UTC: not landed; built on origin/wip/bucket-bottom-20261227; plan in bucket-bottoming-test-lever.md on wip/notrade-cantrips-20261222).
To do: build, unit case, paired on/off A/B (non-inferior), land with the next batch, before any keep-table generation.
Status 2026-12-27: the buckets are built and all 11 Panglacial unit cases pass (Shrines chain 8, 6abbc212b). The paired on/off A/B has NOT run: 200 pairs, seeds 7001-7200, d5 b20, are in the
pooled manifest build/scratch/shr/compare8.json of the shrines worktree and wait for its next binary (logs/shrines/integrator8-handoff.md).

## Bottoming switch ADOPTED (2026-12-28)

`MTG_PANGLACIAL_BUCKET_BOTTOM`, default ON: until a keep table exists, mulligan bottoms use the approved buckets. 1,280 games:
160 paired mulligan games per arm and format, d5 b20 (`logs/shrines/pbot.out` in the shrines worktree; per game = x 0.46, the share that mulligan).

| Format | Reading | Look-ahead | Buckets | Per mulligan game (se) | Per game | Slower / faster |
|---|---|---|---|---|---|---|
| Standard | confounded (the bar) | 6.306 | 6.094 | -0.212 (0.054) | -0.098 | 11 / 35 |
| 2HG | confounded (the bar) | 6.081 | 5.931 | -0.150 (0.057) | -0.069 | 16 / 33 |
| Standard | as dealt | 5.850 | 6.081 | +0.231 (0.039) | +0.106 | 32 / 0 |
| 2HG | as dealt | 5.688 | 5.944 | +0.256 (0.038) | +0.118 | 38 / 0 |

CPU per mulligan game: 138-149 s with look-ahead, 11-12 s with the buckets.

The USER's bar (no significant loss once confounded) is met: the buckets are significantly faster. The as-dealt loss is the look-ahead
bottomer knowing the coming draws, so ground truth will read about 0.11 turns slower at the switch; that is not worse bottoming.
