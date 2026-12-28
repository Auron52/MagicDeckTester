# Set7 fix group `tera`: Stompy's Terastodon and the opponent-model gaps Stompy hits

Branch `wip/s7fix-tera` off `origin/wip/duel-fetchfix` (4ed09bb76). Inference only: no build, no engine run, no unit-test
run; the changed .cpp files and both test files pass `g++ -fsyntax-only` with the ctl-int11 flags. The parent's combined
build must run `test_duel_s7fix_tera.cpp` and the updated `test_duel_terastodon.cpp`, then the repros below.

## Item 1: TeraMenuPrune never offered the opponent's lands against a fast deck (S7__MBurn__Stompy__01 seq 56)

**Mechanism.** `duelprov::TeraMenuPrune` (src/ai/duel/DuelProviders.cpp) set `v = IsLand ? -1 : 0` for every opposing
permanent when `TeraFastOpponent` (Burn: `pressures_life`). The `desperate` test (life <= 5, or the opposing power is
lethal) only widened the OWN count (`own_kmax`). At 2 life against Burn on exactly two lands, destroying both was the only
out, and the menu held own-only variants. A second, hidden cause in `DuelBase::EtbDestroyMenuSelect`
(src/ai/duel/DuelBase.h): every uncertain (verdict 0) target together earned ONE menu slot (`has_margin ? 1 : 0`), and
the take order fills opposing count 1 first, so even a verdict of 0 would not reach the 2-land set whenever only one
own-only option is admitted (spare mana: own_kmin = 3).

**Fix.**
* `TeraMenuPrune`: `desperate` is computed before the verdict loop; against a fast deck, opposing lands are verdict 0
  (searched) when we are desperate OR the opponent has <= 3 lands (Terastodon reaches every one, the hand is stranded),
  else -1 as before. The unpinned beyond-horizon pick (`TeraDefaultOpposingPick`, verdict > 0 only) is unchanged.
* `EtbDestroyMenuSelect`: uncertain targets earn `min(3, margin targets)` slots (one per opposing count) instead of 1,
  under the same `MTG_DUEL_TERA_MENU_CAP` ceiling (8).

**Kind.** A play change that WIDENS a USER-agreed prune (default-on `MTG_DUEL_TERA_PRUNE`) toward completeness, per the
USER 12-22 rule that a non-clairvoyant loss from a prune is a defect to fix. No new lever. The width change also widens
non-fast menus with 2+ uncertain targets (e.g. EE developing on <= 3 basics: own + 2 instead of own + 1); the existing
test bound "marginal.size() <= 2" became `<= 3`.

**Should change:** S7__MBurn__Stompy__01 seq 56 (and any Stompy Terastodon vs Burn/Merfolk at <= 5 life or vs <= 3 lands;
MBurn-Stompy game 5 seq 46 now SEARCHES Burn's 3 Mountains, it does not force them).

**Repro:** `S7__MBurn__Stompy__01`, r4 T4 Stompy main 1, with `MTG_DUEL_TERA_TRACE=1`: the `[tera]` line must show
verdict 0 on Fiery Islet and Mountain, and the cast menu must contain `Terastodon>TD<islet>,<mountain>` (with K=1). The
review expects the search to pick {Islet, Mountain, own Forest}; `MTG_DUEL_TERA_PRUNE=0` is the cross-check.

## Item 2: World War Hulk's freed Terastodon took the provider's pick (S7__Stompy__Cyclone__00 seq 57-61)

**Mechanism.** Chapter I of World War Hulk (`PerformSagaFreeCast`, src/core/SpellEffects.h) puts the freed creature with
`PutCardOntoBattlefield`, no carrier. A freed Ghalta's ETB opens `TeraPutChoiceScope(chosen_tutor)` with an empty
carrier, so the Terastodon it puts is UNPINNED and takes `EtbDestroyOpposingPick` (the provider's clearly-valuable
targets: Cyclone, a lock piece) inside the search window. TurnSolver's Terastodon post-pass pins casts, named puts, a
cast Ghalta and an Image copy; the Call of the Wild path decides at the trigger (`Plan::call_tera_choices`,
`CallTerastodonMenu`). The Hulk path had neither: a greedy pick inside the window.

**Fix (the Call of the Wild route, reused).**
* `PerformSagaFreeCast`: the final put runs under `TeraCallActiveScope`, so every Terastodon trigger it causes (direct,
  or put by a freed Ghalta, one ordinal each) replays a searched menu rank. The scoring trial puts on copies run with
  `g_tera_call_active` off, so they never consume an ordinal.
* TurnSolver's trigger probe (`has_call`, the CALL OF THE WILD -> TERASTODON expansion) also probes plans that cast a
  card with `saga_ch1_free_cast_creature_colors`. A plan whose apply fires no Terastodon trigger adds no branch.
* Inert in goldfish, human play and the executor/rollout without searched choices (the menu is installed only when
  `SearchesOpposingEtbTargets` and the plan carries choices / is being probed), exactly as for Call.

**Kind.** Completeness (no-greedy): the choice is now searched; no lever. The menu is the provider's pruned
`TerastodonTriggerMenu`. "Choosing no opposing target" is always on it as an own-only option (the select always admits
own-only options first); I did NOT force the literal (`TD`, K=0) entry onto every menu, because the USER-agreed prune
collapses spare own Forests IN (an existing test asserts `TD,0` is pruned when mana is spare), and an own-only option
already leaves the opponent without a blocker (it is what makes the set7 Hoof exact lethal).

**Should change:** S7__Stompy__Cyclone__00 r4 T4 (seq 58-61): the WWH plan now branches on Terastodon's targets; the
own-only branch leaves Cyclone without an Elephant, Craterhoof unblocked, which the review computes as exact lethal T4.

**Repro:** `S7__Stompy__Cyclone__00`, r4 T4 Stompy main 1: the WWH plan's variants carry `call_tera_choices`; expected
play is WWH -> Ghalta -> Terastodon with no opposing target and a lethal Hoof swing (Cyclone at <= 0 that turn).

## Item 3: Stompy's forecast of Merfolk cannot see Phantasmal Image copying a big creature (design only)

**Mechanism.** The development forecast is made once before our turn against our PRE-turn board (`Half()` ->
`ForecastInto` -> `MakeForecast`), and the lookahead only replays it (`LookaheadOpponentCombat`, `DevelopTo`). Every
counterfactual family (alt, removal, counter, hand) is keyed on what we do to THEIR side; nothing is keyed on what we
ADD to ours, so the opponent's engine never sees a Craterhoof / Ghalta we deploy this turn. Not Image-specific.

**Not fixed: a large model change.** Design: `docs/design/duel-forecast-deploy-counterfactual.md` (a lazily computed,
memoised "deploy counterfactual" replay of the forecast keyed on our new permanents, gated on the opponent's pool
holding a board-reading card, budget-priced). Needs an implementer plus a small-set A/B.

## Item 4: Stompy's search ignored EE's free pitched Force of Vigor (S7__Stompy__EE__01 seq 62-64)

**Mechanism.** There is no "respond/counter model" of the defender's HIDDEN hand in the active side's own-turn search.
The active state never holds the opponent's hand (`PrepareDuelState`), and the only defender answers modelled in its
combat are PUBLIC ones (`ai/DuelDefenderModel.h`: the Parallax Wave projection's fade counters, the Wave+Opalescence
loop; the Hexcatcher counter tax). Force of Vigor in EE's hand, cast free by pitching a green card on our turn, existed
only in the real response window after the plan was committed. Under Enchanted Evening every creature of ours is an
enchantment, so it kills attackers; the search's this-turn-kill verification (SimulateCombat) never met it.

**Fix.** `dueldef::ApplyDefenderHandForce` (src/ai/DuelDefenderModel.cpp), called in `SimulateCombat` right after the
Wave model (the defender's declare-attackers window): the defender's hand AS THE CURRENT NC-K SAMPLE DEALT IT (the
development forecast's `det_hand`, through a new hook `duelhook::g_defender_hand` registered in DuelChannel.cpp, only on
the turn the forecast was made for) casts each Force of Vigor it can pay (mana from 4 untapped lands first, else a pitch
of another green nonland card), each destroying up to two of our legal artifact/enchantment permanents, picked greedily
by the damage they remove from this combat, resolved by the real `ResolveDestroyUpToArtEnch`. Not clairvoyant (a sample's
hand). Search and rollout only.

**Kind.** A model-correctness change (an opponent answer modelled; no option removed), behind `MTG_DUEL_DEF_HAND_FOV`
(DEFAULT ON, `=0` = control arm). Default ON rests on the USER's 2026-12-13 ruling that the active side should model
Enchanted Evening's defence (the Wave model's ruling); it is the same family. Stated approximations (in the header):
the hand is the sample's as of the turn start (a Force already spent this turn is not subtracted), the Forces are not
removed from the forecast of the defender's next turn, projection lands are any colour, and the in-response-to-the-cast
window (shrinking a Craterhoof's X) is not modelled.

**Should change:** S7__Stompy__EE__01 R5 T5 (seq 62-64): in samples whose EE hand holds a payable Force, the Hoof swing is
no longer a this-turn kill; the review's alternative (Terastodon on Enchanted Evening first, which ends the type change so
Force can no longer target creatures) should score better. Also EE__Stompy__01 R5 (the same blind spot).

**Repro:** `S7__Stompy__EE__01`, R5 Stompy main 1 (`MTG_NCK_TRACE=1`): the Hoof line's per-sample values must show
no-win (or a later win) in the Force-holding samples, and the vote should move off `Forest + Craterhoof`.

## Item 5: Turntimber's land face for 3 life while holding a Forest (Cyclone-Stompy G3 seq 15, G6 seq 24)

**Not a provider force; theme 1 (a tie).** `S7__Cyclone__Stompy__02` seq 15 `why`: every NC-K world's pass 1 and 2
(5 options each) found no win; pass 3 (d3) scored ONE option, `land=Turntimber Symbiosis/back[rad]: Elvish Archdruid`,
found `win T4` and committed it on the first winning option. The Forest line wins T4 as well (the review), so the two
tie on win turn and life is not priced; the root option order decided. No provider forces the face or the payment
(`[rad]` = the searched pay-life mode). This is the win-turn plateau (set6 theme 1) and the USER's 12-26 win-probability
objective; no fix in this group.

## Files

* src/ai/duel/DuelProviders.cpp, src/ai/duel/DuelBase.h (item 1)
* src/core/SpellEffects.h, src/ai/TurnSolver.cpp (item 2; TurnSolver also item 4's call site)
* src/core/DuelHooks.h, src/duel/DuelChannel.cpp, src/ai/DuelDefenderModel.h/.cpp (item 4)
* test/unit/test_duel_s7fix_tera.cpp (new; in CMakeLists), test/unit/test_duel_terastodon.cpp (one bound)
* docs/design/duel-forecast-deploy-counterfactual.md (item 3)
