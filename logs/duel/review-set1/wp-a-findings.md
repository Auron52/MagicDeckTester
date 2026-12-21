# WP-A findings: the defender's visible instant-speed interaction in the active side's search

Branch `wip/duel-rs1-wpa` (worktree `.claude/worktrees/rs1-wpa`, based on `origin/feature/control-mode` c40293560).
Plan: `docs/design/duel-review-set1-plan.md` WP-A. Audits: merfolk F2 (e049 r4, e057 r4, e173 r4), burn 3.3 F3
(e029 r4), stompy e002 r4. USER ruling 2026-12-13: *"Yes, it should."*

STATUS: COMPLETE (2026-12-21). Commits: 2cea0a8e2 (the model + two levers), ac2f001ea (side B's per-job flags; the A/B
needs it). Both are on `wip/duel-rs1-wpa` and pushed. Nothing was landed on feature/control-mode.

## 1. Where the false kill came from (root cause, verified in code)

* The `[fd] ... d1/no-leaf/0 opts/win T4*` record with "(pass 1 scored no root option itself: ... a this-turn kill on
  the first option)" is `FSLineWinBody`'s breakpoint-child kill exit: `SimulateCombat(s3); if (OpponentHasLost(s3))
  ... return win;` (TurnSolver.cpp, the `[bp child]` loop), which returns BEFORE `FDTRACE_OPT`, hence 0 options.
  The ordinary root loop's "first VERIFIED win" horizon exit and `LethalCutKillIsReal` verify the same way.
* Every one of those verifications runs the ROLLOUT combat (`SimulateCombat` -> `SimulateOneCombatAfterTitan` ->
  `ResolveCombatDamage`). In a duel side's state the other side's permanents are projections without a definition
  (`DuelChannel.cpp` Snapshot, `q.def_absent = !cross && twin == nullptr`), so the Wave (5 counters, synced) did nothing
  in that combat: 13 damage "into" 11 life was a verified kill.
* So the cheap half (item 1, "do not trust the kill while the defender shows an untapped answer") and the projection
  model (item 2) meet at ONE site: the verification is the rollout combat. Making the rollout combat apply the
  defender's answer makes every kill exit trust-worthy against it (the kill is only reported when it survives the
  answer) and also fixes every rollout leaf that plays a later combat into the Wave. A separate "do not trust, rerun
  the frame" gate without the model changes nothing: with the ability-less projection every attacking option scores
  the same false `win T4`, and the first scanned still wins the tie. That is why the two items were built as one
  mechanism (`dueldef::DefenderShowsAnswer` is the predicate; `ApplyDefenderAttackerExile` is the model).

## 2. What changed (commit list in section 6)

* `src/ai/DuelDefenderModel.{h,cpp}` (new, in mtg-core):
  * `ProjectionBaseDef`: the printed definition behind a projection (`"<name> (opp)"`) or a cross-side card.
  * `DefenderAttackerExile`: the defending side's fade-exile capacity (card-driven:
    `fade_exile_target_creature` on the projection's printed card, its synced `fade_counters`), and the loop
    (an Opalescence-param permanent on that side, at most one `grants_other_enchantments_shroud` granter, a Wave with
    >= 1 + groves counters) -> unbounded. Duel side states only (`GameState::duel_hex_search`, stamped by
    `duel::PrepareDuelState`), projections only (the defender's REAL Wave in a forecast is never read).
  * `ApplyDefenderAttackerExile`: after attackers are declared and their triggers resolved, before exalted /
    firebreathing / damage: the defender's best response, greedy on the damage each exile removes (measured by
    taking the creature off the board, so a lord at home or attacking counts with what it pumps; ties: an attacker,
    then the higher power + toughness). One counter per exile, most-charged Wave first; under the loop every attacker
    goes for good and no counter is spent (always-sweep, USER 12-11 Q2). Uses the engine's `FadeExilePermanent`
    (Phantasmal Image's targeted sacrifice, leave triggers, attachments), under `g_tap_speculating`.
  * Levers (heurarm slots, per-job in a pooled batch):
    * `MTG_DUEL_WAVE_MODEL` DEFAULT ON. A modelling capability the USER ruled for; `=0` exists ONLY as the paired
      A/B's control arm and should be deleted when the A/B is recorded ("delete, don't lever").
    * `MTG_DUEL_HEX_TAX_ORDER` DEFAULT OFF (heuristic ORDER, item 2b): `DuelBase::PlanMoveOrderBack` puts a plan
      that taps out into the other side's public Vodalian Hexcatcher (a counterable noncreature cast, casts' mana value
      >= the mana available) after its peers. Ordering only; nothing removed at any budget.
    * `MTG_DUEL_WAVE_LOOP_HOLD` DEFAULT OFF (standing attack policy): `DecisionProvider::AttackWith` keeps home an
      attacker the defender's live loop can target (it would be exiled for good for no damage); an attacker with
      attack-trigger value still attacks (`AttackHasNonPowerValue`). Executor and every projection read it alike.
* `src/ai/TurnSolver.cpp` `SimulateOneCombatAfterTitan`: one call, gated on `duel_hex_search`.
* `src/ai/duel/DuelBase.h`: the `PlanMoveOrderBack` override (deck's own back tier first).
* `src/ai/DecisionProviders.cpp` `AttackWith`: the loop hold, inside the control-mode hold-back block.
* `src/ai/HeuristicArm.h`: three slots.

## 3. Why it obeys the standing rules

* NO GREEDY IN THE SEARCH WINDOW: the exile pick is the OTHER side's predicted response (an opponent model, like the
  control-mode block Rule the same combat already applies), not a choice of the searching side. No option of the
  searching side is removed or collapsed.
* DO NOTHING MORE: untouched (no menu changes).
* COMPLETENESS AT LARGE BUDGET / NO UNBUDGETED-ONLY: the model applies at every budget, and changes only the
  predicted outcome of a combat into a public Wave; nothing becomes unfindable. The two levers are an ORDER and a
  standing-attack-policy rule, both default off.
* Search and rollout only (executor untouched), the `duel_hex_search` precedent: the real Wave answers in the
  defender's real after-attackers window and the executor re-plans.
* Goldfish: inert (`duel_hex_search` is false outside duel side states; the unit test checks a goldfish state with a
  Wave projection keeps the old combat).

## 4. Tests

`test/unit/test_duel_wpa.cpp`: lord-first exile and counters spent; a kill the Wave breaks is no kill; the control arm
and a goldfish state keep the old combat; the loop exiles every attacker and spends nothing; Grove counts for the
loop; the Hexcatcher tap-out predicate; the loop hold.

RESULTS (2cea0a8e2, Release, lane build): compiles clean (pre-built outside the lane, then the lane job's build was a no-op); `mtg-test -tc='Duel WP-A*'` 6/6 cases, 839/839 assertions; the whole unit suite 4811/4811 cases, 3,737,870 assertions, 0 failed.

SMOKE (goldfish byte-identity; `MTG_PGO=0 test/regression.sh --smoke` in the worktree, both box locks): **255 passed, 0 failed, 0 new; per-game audit vs committed gt_logs: 0 configs changed, 0 slower / 0 faster / 0 play-changed** (searched and d0). The three new heurarm slots moved no key fold. Nothing to accept.

## 5. Repros of the audit games

Manifest `build/scratch/duel/review-set1/wpa/manifest_wpa.json` (set4 job shapes: K8 both sides, NC on, 100 ms turn
budgets): per deal three arms on the new binary -- `WPAm` (model, default), `WPAx` (model + both levers), `WPA0`
(`MTG_DUEL_WAVE_MODEL=0`) -- plus `base/` = the c40293560 tip binary on the same deals.

Run 1 (2cea0a8e2 binary) was void for side B (section 6: flags reached side A only) and was stopped; its burn `WPAm`
(default flags) is valid and used. Run 2 (`wpa/wpa2/`, ac2f001ea binary, `manifest_wpa2.json`) arms `WPA0` / `WPAx`
on BOTH sides. One game per cell; winner, final life (EE / opp), digest prefix, CPU ms:

| deal | base (c40293560) | WPA0 (model off) | WPAm (model) | WPAx (model + levers) |
|---|---|---|---|---|
| burn e029 | EE r7, 1/-1, d8e9, 563K | = base (d8e9), 391K | EE r7, 1/0, b901, 284K | = WPAm (b901), 543K |
| merfolk e049 | EE r8, 5/0, 9eae, 718K | = base (9eae), 772K | EE r8, **11**/0, aaaf, **11,537K** | EE r8, 11/0, eaca, 11,402K |
| merfolk e057 | Mer r6, -9/19, e81f, 2,022K | = base (e81f), 1,718K | Mer r6, -48/18, 0a26, 2,464K | = WPAm (0a26), 3,009K |
| merfolk e173 | Mer r4, -1/16, 1147, 972K | = base (1147), 916K | = base (1147), 493K | = base (1147), 572K |
| stompy e002 | EE r6, 8/-4, efb6, 437K | = base (efb6), 397K | EE r6, 8/-4, 39a4, 847K | EE r6, 6/-4, 30fd, **2,255K** |

* **The control arm is exact:** `WPA0` reproduces the base binary's digest on all five deals, so with the model off
  the change is inert (as goldfish smoke also showed), and run-to-run determinism holds across batches.
* **No winner flips** in these five games (they were picked for the false kill, not as a sample).
* **The audit questions:**
  * merfolk e049 r4 / e057 r4: the `d1/no-leaf/0 opts/win T4*` commit is GONE. Merfolk's T4 searches now report
    `win T7`-`T10` or `no win`. e049: Merfolk casts nothing (Lord of Atlantis and both Phantasmal Images stay in hand)
    and attacks with three, so EE ends r4 at 11 life (base: 5). e057: it still casts Lord + Image, now as a `win T8`
    line, and the Wave takes Lord, Adept and Master. The executor still attacks into a non-loop Wave (attacking is the
    standing rule; only the loop hold, default off, changes that).
  * burn e029 r4: Burn no longer plans Shard Volley + Bolt as `win T4`. It casts Bolt only and keeps Volley (its land
    stays); EE ends r4 at 4 (base: 1). The game result is unchanged (EE wins r7 at 1 life).
  * stompy e002 r4: no T4 kill is planned (`win T7`); Stompy still casts Natural Order and attacks into the Wave,
    which exiles Ghalta, Stampede Tyrant and Craterhoof (same as base). Under `WPAx` it skips Natural Order, plays a
    Forest and attacks with four.
  * merfolk e173 r4 under `WPAx`: **unchanged** -- EE still casts Wild Growth + Opalescence into the Hexcatcher. In
    this run it is not a tie: EE's search scores that line `win T7 v=200` and Wild Growth alone `no win v=100`, so an
    ORDER lever cannot (and by design must not) move it. A plausible reason the search prefers it is that the
    Hexcatcher's counter costs Merfolk a creature (it sacrificed Tide Shaper), slowing Merfolk's clock; EE is dead on
    Merfolk's r4 turn either way. The handoff's "every line is no win" reading does not hold on this binary, so
    `MTG_DUEL_HEX_TAX_ORDER` has no target game in this set; its A/B (section 6) should run before anyone keeps it.
* **Where the model engages:** `WPA0` and `WPAm` first differ in Merfolk's / Burn's T1 or T2 search on every deal,
  before EE has a Wave on the real battlefield (predicted win turns move later, e.g. e049 B T1 `win T4` -> `win T6`).
  This happens through the develop forecast: `ScratchForecast` (DuelRunner.cpp, the `[duel-dev]` site) plays EE's next
  turns from EE's real state and hands the boards to the attacker's lookahead. Those boards carry a Wave's fade
  counters (DuelChannel.cpp Snapshot), so the model correctly applies to a Wave EE is forecast to cast.
* **COST -- the open problem:** e049 under the model used **16x base CPU** (11.5M vs 0.72M ms; ~0.5-0.8 h per
  half-round from r4 to r7, after EE's loop went live in r5), and stompy `WPAx` used 5x. The other deals stayed within
  about 2x. See section 7.

## 6. What the parent's paired A/B must cover

**Arm the lever on BOTH sides.** Until ac2f001ea a job's `"flags"` reached side A only (`dc.a.flags = job.flags`;
side B always ran the env default, and a split duel dropped them for both sides). Every WP-A lever is read in the
OTHER deck's play (the attacker's own-turn search reads `MTG_DUEL_WAVE_MODEL`, the attacker's `AttackWith` reads
`MTG_DUEL_WAVE_LOOP_HOLD`), and EE is side A in every set4 shape, so an arm set only at the job level measures
nothing: run 1's `WPA0` was byte-identical to `WPAm` on burn e029. Put the same override in the job's `"flags"` AND in
`"duel": {"flags": {...}}` (new key, side B; unknown names throw). Manifests built before ac2f001ea that
set a lever for side B are void.

**DUPLICATE KEY -- unify at landing (noted 2026-12-21).** Other review-set-1 branches already arm side B, under a
different key: `"duel": {"b_flags": {...}}` (`src/runner/BatchRunner.cpp`, e.g. wip/duel-rs1-wpc1c 7eed13cb7,
wip/duel-life, wip/duel-burn-order; same contract: `heurarm::SlotOf`, unknown name throws, `dc.b.flags = ds.b_flags`).
ac2f001ea's `"duel": {"flags": {...}}` is the same feature under a second name. At landing keep ONE key -- `b_flags`,
since the other branches' manifests already use it -- and drop ac2f001ea's BatchRunner hunk (the WP-A A/B manifest in
section 8 uses `duel.flags` only because the binary it ran on, ac2f001ea, understands that key). What `b_flags` LACKS is
ac2f001ea's split-wire half: `git show 7eed13cb7:src/duel/DuelSplit.inc` has no flags in `SideToJson` /
`SideScalarsFromJson`, so in a SPLIT (two-process) duel the server-side model of either side still runs every lever on
the env default. That half (14 lines in `DuelSplit.inc`) should be kept on top of `b_flags`. In-process batch duels (every
A/B so far) do not use the split wire, so no measured A/B is affected.

Paired (same deal seeds per arm, one pooled `--batch`), held-out deals, EE vs **Merfolk, Burn, Stompy Surprise,
Unpredictable Cyclone**, set4 job shapes (K8 both sides, NC on, 100 ms turn budgets). Report per matchup: EE win
rate, mean win round, and every game whose winner flips, with the round where the attacker's line first differs.

1. **The model** (`MTG_DUEL_WAVE_MODEL`, default ON; the USER ruled for it 2026-12-13, so this A/B records its effect
   and then the `=0` arm is DELETED -- "delete, don't lever"): control = `{"MTG_DUEL_WAVE_MODEL": false}` on both
   sides vs default. Expect it to move only games where EE has a face-up Wave with counters during the opponent's
   turn; Cyclone's attacks are rare, so it is mostly a no-regression check there. The direction expected: the
   attacker stops spending its turn on kills the Wave breaks (burn e029 r4: Bolt only, Shard Volley kept), which is
   BETTER play for the opponent and so may LOWER EE's win rate. That is the intended outcome (a stronger, honest
   opponent), not a regression of EE.
2. **`MTG_DUEL_HEX_TAX_ORDER`** (default OFF; an ORDER, nothing removed): on vs off, both sides. It reads only a public
   Vodalian Hexcatcher on the other side, so it can move EE vs Merfolk only; the other three matchups must come back
   byte-identical (a free power check of the lever's gate). Target game: merfolk e173 r4 (Wild Growth alone over
   Wild Growth + Opalescence into the tax).
3. **`MTG_DUEL_WAVE_LOOP_HOLD`** (default OFF; a standing attack-policy rule): on vs off, both sides. It can move only
   games where EE's Wave + Opalescence loop is live on the attacker's turn (all four opponents can reach that).
   Watch for an attacker that holds back and then loses to EE's clock anyway (the hold is "do not feed the loop",
   not "never attack": attack-trigger creatures still attack).

Arms 2 and 3 each need only the matchups where their gate can fire; arm 1 needs all four. Run all three arms in ONE
pooled batch (not one batch per arm).


## 7. Cost (profiled), and what is still open

* **Profile** (`build/scratch/duel/review-set1/wpa/prof/`, perf at 99 Hz, e049 `WPAm` for 70 min plus one stompy
  game, 395K samples): the model's own code is negligible. `ApplyDefenderAttackerExile` is 0.28%,
  `FadeExilePermanent` 0.08%, and `DefenderAttackerExile` / `ProjectionBaseDef` / `Lookup` / `LoopHoldsAttacker` are
  0.03% or less each. The top of the profile is the ordinary search (mana backtracking, `operator new`,
  `SolveUncachedBody`, `CollectActions`, lord bonuses).
* So the 16x (e049) and 5x (stompy `WPAx`) CPU is **more search, not costlier nodes**. With the false kill gone, the
  attacker's own-turn searches and EE's forecasts of them end as `no win`, so they run every pass instead of leaving
  at the first verified win. Trace counts for e049: 4,100 search passes against base's 1,650, and r3 B ran 248 `[fd]`
  searches against 8. After EE's loop goes live (r5), every attack in Merfolk's lookahead is futile, so every turn is
  a full no-win search. This is the engine's existing no-win search cost, newly exposed by an honest opponent model.
  It is not the model's overhead, and nothing in WP-A should be "optimised" by bringing back the false win. It belongs
  with the duel perf work: why does a no-win own-turn search at a 20 ms decision budget take seconds? Size the A/B
  for it; Merfolk and Stompy cells can cost several times their base.
* Determinism: a stompy `WPAm` game re-run alone, in a different batch, reproduced its digest (39a451a3717d1211), and
  `WPA0` reproduced base on all five deals.
* **Plan items NOT covered by WP-A** (`duel-review-set1-plan.md` lists them under WP-A; not built here, since the
  handoff scoped WP-A to the Wave): Merfolk's Aether Vial instant-speed puts and EE's Force of Vigor pitch as visible
  answers in the active side's search. The Hexcatcher's tax was already modelled (`duel_hex_search`); only the ORDER
  lever was added.
* The executor still attacks into a non-loop Wave (the standing attack rule). Only `MTG_DUEL_WAVE_LOOP_HOLD` (default
  OFF) changes attacking, and only into the live loop.
* Smoke was run on 2cea0a8e2. ac2f001ea changes only duel manifest parsing and the split wire (no goldfish path), so
  it was not re-smoked. Units pass on it (4811/4811).
