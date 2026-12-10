# Prototype A (resource-time solver) -- handoff, 2026-12-10

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`, based on
`e0de1571d` (H1). The commit hash for this handoff is in `git log -1` on that branch ("Prototype A WIP"). Nothing here touches play.

## State

- Written: `src/ai/manasolve/ResourceSolver.{h,cpp}` (~1300 lines), registered as `resource` in `SolverList.cpp` (one line),
  `test/unit/test_manasolve_resource.cpp` (9 test cases), both added to `CMakeLists.txt` (after `LineQuery.cpp` /
  `test_manasolve_linequery.cpp`).
- Build: `MTG_BUILD_JOBS=8 ./build.sh release -- --target mtg-test` is CLEAN on the committed source (log
  `build/scratch/mana-proto-a/build2.log`). Tests: `bash scripts/box_lane.sh --slots 1 -- build/Release/mtg-test
  -tc="manasolve*,resource solver*"` -> **9 of 12 cases pass, 3 fail, all CERTIFICATE-TOKEN issues** found by replaying the
  taps through the engine's `ApplyEnginePreTap` (the verdicts themselves are right):
  1. **Karoo** (`a Karoo yields its whole bundle`): `PreTap.color = -1` is refused ("names no colour -- write
     tap=<name>#<num>:<W|U|B|R|G|C> (or a filter's output, e.g. :UR)"). Fix: in `BuildCertificate`, for a fixed bundle set
     `t.combo` = the bundle's colours (sorted) instead of `t.color = -1`. ~3 lines.
  2. **Filter** (`a filter land converts a fed unit into two`): Flooded Grove's fed tap is refused because its feed was not in
     the float yet -- the taps within one step are emitted in SOURCE order, so the filter came before the Forest that feeds it.
     Fix: sort each step's taps so plain taps come first and fed filters follow in fed_k order (keep the k order: filter k may
     feed k+1). ~6 lines in `BuildCertificate`. Also set `PreTap.feed_color` to the feed unit's colour (the demand
     `feed_src` flow tells which).
  3. **Painland dual** (`a dual pays either colour`): Yavimaya Coast + Island for Lord of Atlantis {U}{U}: the taps apply but
     the float does not pay {U}{U}. Not diagnosed. Likely the Coast's PreTap colour is wrong (the pain split makes two lanes,
     {C} and {G}{U}+life; `t.color` takes the first ROLE-0 credited unit, which may be an UNUSED unit credited as the lane's
     lowest colour, {C}) or ApplyEnginePreTap puts the unit in `wild`. Print the float after each tap to see which.
- The coordinator stopped this agent at ~280K context before these three were fixed.
- No measurement yet: the harness (H2 oracle shadow, H3 site shadow, H4 checker, H7 driver) was not pushed. The harness agent's
  uncommitted work is in `.claude/worktrees/mana-spike-harness` (Certificate.h/.cpp, EngineSolver.cpp, Shadow.h/.cpp,
  test/mana_spike_corpus.json). Rebase onto `origin/wip/mana-spike-harness-20261210` once it has those commits.

## Code layout (ResourceSolver.cpp, in file order)

- TIME: an int per event. Position p (REALISED order) owns `[p*64, p*64+64)`. In-line sources appear at `TAfter(p-1) = p*64`;
  the k-th fed filter at p takes its feed at `p*64+2k+1` and yields at `p*64+2k+2`; p's bill is at `TPay(p) = p*64+63`; the
  reserve is at `1<<29`. Edge supply->demand iff `avail <= time`. This makes self-feeding impossible and lets filter k feed k+1.
- `Lane` (mask over WUBRG+C bits 0..5, cap, per-unit cost, creature_only, snow, haste, life, energy, role 0 = own unit / i = i-th
  any-colour land-Aura bonus for PreTap::aura_colors). `Source` (num, kind Plain/Filter/Float, avail, attacker, one_shot, land,
  tapped_now, lanes, `auras` = AuraArrival list for in-line Auras, filter fields feed_mask/feed_amt/fed_out/free_c).
  `Demand` (time, mask, amount, snow, creature, noncreature, pos, feed_src). `Group` = one flow supply node (one tap of a source in
  one chosen variant). `LineModel` = srcs + demands + choices + untaps + `pays[]` (positions with an outermost payment).
- FLOW: `Flow` = min-cost max-flow (SPFA successive shortest paths). `RunFlow(groups, demands, use_cost, want_use)`:
  S -> group (cap) -> lane (cap, cost) -> demand (iff `LaneServes`) -> T. Feasible iff flow == total demand.
- ONE FUNCTION PER MECHANIC:
  - `AuraBonusNow` -- land Auras already on a land (LandAuraProducesFor = Sprawl's locked colour).
  - `PlainLanes` -- one tap's lanes from produced letters + own yield (1 unit of a mask; N of one colour; Karoo fixed bundle).
  - `FilterShape` -- is_filter / ramp_filter / any_color_filter (+ free {C}).
  - `BoardSourceOf` -- a board permanent: creature_mana_only lanes, offer route via `HumanPreTapOfferFor` (PaySac = Treasure,
    Conversion = FilterShape, Plain = PlainLanes with `PermanentManaYield - LandAuraBonus`, `ScaledDorkCount` for scalers),
    painland split (C free, colours cost life), soft-Unmodeled list for untap-target-land, storage, domain, energy, scaled lands,
    subtype-restricted, big-spell.
  - `EffectOfLandDrop` (incl. fetch target, enters-tapped fact, Karoo = no supply), `EffectOfLandAura` (one AuraArrival on the
    pinned host; an in-line land host is matched as the only synthetic land), `EffectOfManaPermanent` (rock; dorks are sick),
    `EffectOfRitual`, `EffectOfReducer` (reduces_spell_color / _subtype on later bills' generic), `EffectOfTreasureMaker`
    (etb_creates_treasures), `EffectOfSacForMana` (pinned colour float, source removed), `EffectOfUntapLands` (Drake / Cloud),
    `CastUnmodeled` (the explicit not-built list).
- CHOICES (`GroupsFor(model, val)`; `kUndecided` = RELAXED, every variant at once, no feeds): `aura-window` (window index m..0:
  the host taps before / between / after its in-line Auras), `filter-mode` (-1 free {C}; t = fed at paying position t; candidates
  = supply change points moved to the next paying position), `untap-select` (count vectors over identical-land classes summing to
  min(N, candidates); candidates = plain lands without in-line Auras, tapped-before-the-line lands included via `tapped_now`).
  `Search` = DFS with relaxed pruning; records fires/leaves/ns per kind into `Stats::uses`. Budget: `Consume(1)` per node when
  `q.budget` != nullptr; Capped only on exhaustion.
- ORDER: `SolveUncached`: anchor; if Unpayable and NearestPayable: enablers (`IsEnabler` = one-step line has an effect, or a land)
  permuted by inversion count, each tried with plain steps in their anchor slots then plain steps last; > 7 enablers = Unmodeled.
  Recorded as ChoiceUse "order-search". Unpayable `fail_step` = shortest infeasible anchor prefix.
- OBJECTIVE: per-unit flow costs kWOneShot 1e12 > kWAttacker 1e9 > kWLife 1e6 > kWEnergy 1e3 > kWHaste 10 (haste {C} on a
  noncreature, an edge cost). Applied by the min-cost flow on the FIRST feasible leaf only (not across leaves). Provider rank (tier 6)
  is NOT built (0).
- CERTIFICATE (`BuildCertificate`): a group is tapped at the earliest paying position any of its units serves (or its fed
  activation); reserve-only groups stay untapped; floats (start pool, ritual, SacForMana) are untapped float. PreTap: name, num
  (0 for in-line), colour of first own unit, aura_colors per any-colour bonus unit, combo for fed filters, colour -1 for a Karoo
  bundle. Stash = running float after the step, set ONLY on paying steps (the H4 checker's rule: 0 entries for Land / ManaAction /
  Special; 1 for a Cast with non-empty Pins::cost; taps+stash on the first entry). Generic pips take {C} first (`UnitColour`).
- MEMO: thread-local `unordered_map<string,MemoEntry>`, key = `BuildBoard`'s serialized model (sources, lanes, flags, soft/hard
  reasons) + line (kind, name, cost fields, aura_host, chosen_colour, source_id, alt, fetch, face, enters-tapped fact) + reserve.
  Hit replays the budget units. Cap 200K entries then clear. Not class-folded (keys include m_numbers).
- UNMODELED: "hard" (activation steps, specials other than Suspend, bank tap, graveyard/Vial casts, continuation, wild float,
  land-tap amplifier on board, reducer variants, dynamic cost after earlier steps, unpinned colours) -> Unmodeled at once.
  "soft" (supply the model cannot value) -> ignored; Payable stays sound; an infeasible answer becomes Unmodeled with the reason.

## Mechanic coverage

| Mechanic | Status |
|---|---|
| Basics, duals, triomes, untapped lands, Karoo (bundle), ETB-tapped (LandWouldEnterTapped), fetch (target pinned), shock (via LandWouldEnterTapped; life not in objective) | done |
| Rocks (board + in-line), dorks on board, summoning sick in-line dorks (no supply) | done |
| Land Auras on board (fixed / any-colour / Sprawl locked) and in-line (Wild Growth, Overgrowth, Fertile, Trace, Sprawl pinned colour) + aura-window choice | done |
| Filters, ramp filters (Signets), any-colour filters + filter-mode choice | done |
| Rituals (fixed colour; empty colour = any), SacForMana (Lotus, Generator Servant haste {C}), Treasures (board, ETB makers) | done |
| Painlands (life objective), {C} pips, snow pips, hybrid pips, creature-only mana (no subtype) | done |
| Subtype / colour reducers on later steps (generic only) | done |
| Drake / Cloud single-event untaps + untap-select choice | written, untested |
| Scaled dorks (Priest, Archdruid, Marwyn, Alchemist) at time 0 | done (static yield); growth in-line = soft Unmodeled (tap-time choice not built) |
| Arbor Elf / Satyr re-tap, storage, depletion, domain, reflecting, energy (Aether Hub), scaled lands (Nykthos, Three Tree), subtype-restricted, big-spell, land-tap amplifiers, creates_treasures triggers | Unmodeled (soft/hard as above) |
| Activations (Displacer / Emiel blinks, Staff, Crab Umbra, equips, any {T} ability), graveyard casts, Vial, convoke, X/kicker beyond Pins::cost, alt-cost specifics | Unmodeled (hard) |
| Haste-granted dorks cast in-line, Karoo victim, objective tier 6 (provider rank) | not built (noted) |

## Deviations from §6

- Bills come from `Pins::cost` (the enumeration's cost), adjusted only by in-line reducers -- NOT the engine's live
  `EffectiveCost` per prefix (§6.2). Fine for X/kicker (folded into Pins::cost); wrong for dynamic costs that change mid-line.
- Objective: lexicographic only within the first feasible choice leaf (no search across leaves for a better objective).
- Untaps use a choice (untap-select), not pure flow: §6.2's claim that single-event untaps are flow holds only for 1-unit lands;
  multi-unit lands make it a fixed-charge constraint.
- Order search: enablers <= 7 exhaustive, else Unmodeled (no "> 7" neighbour search; not lossy, just not built).
- Relaxed(): only for OrderPolicy::Fixed with no Unmodeled; returns true otherwise.
- Memo key includes m_numbers (no source-class canonicalisation).

## Next steps, in order

1. Fix the three certificate-token failures above (wait ~200 s after the last edit before `./build.sh release -- --target
   mtg-test`, MTG_BUILD_JOBS=8) and re-run the tests until 12/12. The untap (Drake), Sprawl, Wild Growth, rock/order, ritual+memo
   and plain-land cases already pass.
2. Rebase onto `origin/wip/mana-spike-harness-20261210` when H2/H4/H7 land; run the H4 checker on unit-test certificates.
3. Run the three Sea repros through the harness (seeds 30137005 T6, 30130115 T3, 30130893 T5; command in the brief), then the
   H7 driver on Sea / Jumbo / Niv / Elves / EDF / AA at <= 8 threads via `scripts/box_lane.sh --slots 2` for small runs.
4. Group residuals by Unmodeled reason / false payable step / false unpayable; fix the largest groups (expected first: activation
   steps, Arbor Elf, scaler growth = a "scaler-time" choice, energy).
5. Write the §9.3 report (items 1-7) to `logs/mana-proto-a/report.md` and copy to `docs/design/mana-proto-a-report.md`; push.

## What to read (and skip)

- Design doc `docs/design/unified-mana-payment-solver.md`: §6 (600-780), §9.2-9.4 (937-995), §11 (1052-1083). Skip §2, §4, §5.3-5.6.
- `src/ai/manasolve/LineQuery.h` (all), `LineQuery.cpp` 202-280 (MakeStep pins). Skip LineQueryFromPlan's body.
- Harness `Certificate.h` (in the harness worktree/branch) for the per-step rule.
- Engine: `HumanPreTapOfferFor` ManaPayment.cpp:18938 (face legality per route); `ApplyEnginePreTap` ManaPayment.h:1459;
  `PreTap` TurnSolver.h:1467; `ManaCost` core/Card.h:241 (hybrid packing, snow in generic); `ManaPool` core/ManaPool.h;
  `PermanentManaYield` SpellEffects.h:38993; `LandAuraAddToPoolOfLand` 38589; `LandAuraProducesFor` 38371;
  `CanTapNow` 10319; `IsScaledManaDork` 38085; `LandWouldEnterTapped` 57108; land-Aura params CardDatabase.h:5180-5235;
  filter params 1150-1190. The oracle's `BuildSources` ManaOracle.cpp:1702 is the closest existing model (read once for
  coverage ideas; it measures faces on scratch copies, which A does not). The walk's live cost: TurnSolver.cpp:14215-14300.

## USER rulings (verbatim, 2026-12-10)

- "I think we absolutely need to prioritize any redesign options that seem promising and don't have to make significant negative concessions even expecting some performance losses."
- "The size of the performance losses are something we will have to discuss. For now we can prototype some solutions and make a call based on what we find."
- "they don't need to 100% work out of the box against the oracle for the options we prototype, but it should be apparent that fixing the issues will be doable without extreme effort. From what you were saying of the previous design it sounds like it was too inflexible for what we need and that is a big reason why we were unable to get it to converge in around 1.5 months."
- On extra search: "With the extra search I think it could be okay under some circumstances, but I would want to review them because we want to keep this to a minimum. Most cases we want to be solved without any extra search." / "The review can be done post-implementation and usage so that you don't get stuck waiting on me, but it should be surfaced for my review at some point." / "Naturally, you may also find a specific addition adds a lot of cost. In that case, you would want to look for an alternative anyway."
- The objective for choosing among valid payments uses §11 Q1's default order.

Brief constraints: build only with ./build.sh and MTG_BUILD_JOBS=8; no `timeout`; engine work through
`scripts/box_lane.sh --slots 2` (batch --threads <= 2), bigger passes <= 8 threads; scratch under build/scratch/; never push
phase-1-2-deck-analyzer, run tiers, accept GT or touch references/; push only this branch; 250K handoff rule.
