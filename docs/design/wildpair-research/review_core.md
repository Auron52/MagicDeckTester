# Stage 2d adversarial review: Wild Pair search-facing combo cards (946564941..121b02d58, src/ + tests)

Scope: Wild Pair, Phyrexian Dreadnought, Ashen Rider, Serra's Emissary. Read-only; nothing built or run.
Line numbers are at worktree HEAD unless marked @121b.

## BUG

1. **BUG: the champion-stream fan is a full product at one uniform width, and an overflow falls into an unbounded eager loop.** TurnSolver.cpp ~121795-121860.
   - What the code does: the Dreadnought (sp), Rider (ed) and Emissary events all ride one stream. `width = max(sp_width, ed_width)`. The code then fans `(width+1)^entries` variants per plan. When that product overflows int, `fan = 0`; `pb_lazy && fan > 1` is then false, so the eager `for(;;)` enumerates the whole product.
   - Why the width gets large: sp_width is the menu over a pool where every Wild Pair candidate name is its own synthetic class, so there is no identity fold. ed_width = the opponent's classes + every permanent of ours unfolded + every permanent the plan adds, typically 15-25. An Emissary event (menu 2) still pays the full width.
   - Example: 1 Wild Pair, Rhonas on board, a plan casting Hunted Horror then Dreadnought. The pool is Rhonas 5, six 7s, two 12s, so sp_width = 23 (C(6,2)+6+2). That gives 2 sp events + 1 Emissary event: 24^3 = 13,824 variants for one plan, multiplied by every land-search variant the champion axis clones (about 12).
   - Example: 2 Wild Pairs and a Dreadnought + Ashen Rider turn: entries is about 9 (3 sp + 3 rider etb + rider bodies), width about 25. 26^9 overflows, so the eager loop never ends (hang or OOM).
   - Should: the fold must not be exponential in over-counted events. Suggested fix:
     - (a) A per-event radix where the event order is deterministic (it is: both worlds share the resolvers). Otherwise a separate stream per kind (Dreadnought / Rider / Emissary), each with its own width.
     - (b) Fold the pool's synthetic entrants by name + power (SacReadinessBaseKey), not "synth|N".
     - (c) An overflow or over-cap must never take the eager path. Fall back to a bounded representation and count it in the census. This is the collapse rule ("wasted work is wasted work"), and it also concerns the 3x cost gate.

2. **BUG (no-greedy): the Wild Pair fetch rides the in-plan land-search stream, which drops to the ADDITIVE one-hot fan above `kLandSearchProductCap = 64`.** TurnSolver.cpp ~120728-120747 (Wild Pair ordinals) and ~120858-120866 (cap).
   - What the code does: each trigger has names+1 values (class 14: up to 6; class 10: up to 5). At 3+ triggers, 6^3 = 216 > 64. Examples: 2 Wild Pairs + 2 creature casts, or 1 Wild Pair + Rhonas + Horror + Dreadnought. Past the cap, only one trigger may deviate from rank 0 (the provider's front). Every other trigger takes WildPairProvider::TutorCandidates' top name.
   - Should: a fetch is not a hand entry, so no breakpoint re-solves it. Joint lines such as "Horror fetches Griselbrand AND Rhonas fetches Gisela" become unfindable at any budget. That is a host taking a provider's top candidate because it did not branch, which NO GREEDY PICK forbids. The census cannot see it, because the pins exist and are not exhausted.
   - Fix: exempt the Wild Pair ordinals from the additive fallback (a full product, or a per-trigger stream). At minimum, count "additive-mode non-deviating trigger" in MTG_WILDPAIR_AXIS_STATS.

3. **BUG (test): the B4 census test cannot pass.** test/unit/test_wildpair_b4.cpp, "census: an exhausted champion list ...".
   - What the code does: `wildpaircensus::Note` returns early, counting `g_real`, whenever `g_real_resolution` is true. `g_real_resolution` defaults to **true** (GameLogger.cpp:19, cleared only by RevealLogPause). The test sets only `greedywindow::Frame`. Neither unit test file assigns `g_real_resolution = false`, and no test main does either.
   - Result: `WildPairSearchedFrameExhaustedForTest(2/3) == rider0/emis0 + 1` reads +0. The existing champion census test (test_red_elementals.cpp:652) only asserts "unchanged", so it never hit this.
   - Fix: save and clear `g_real_resolution` in the test (RAII), as RevealLogPause does.

## RISK

4. **RISK (completeness, USER-owned cast order): Wild Pair is ranked 20 by GenericProvider::CastOrderRank and creatures are ranked 10, so in a canonical plan Wild Pair always resolves after every creature of the same main.** The provider adds no override.
   - What the code does: the in-plan fan's `wp_plan` and the champion pool's `wp_seen` count Wild Pairs "cast EARLIER (action order = cast order)". Under canonical order that path is dead code.
   - The line "cast Wild Pair, then Hunted Horror (BB) for a fetch" (8 mana: Lotus Bloom / storage lands make it real) appears unreachable in one main unless some breakpoint re-solves after a watcher cast. I found none for this param.
   - Cast order is the USER's call. Surface it with the watcher-before-triggerer option (rank 9, the MTG_WATCHER_ORDER shape) and a measurement.

5. **RISK (no-greedy, census-invisible): only TUTOR variants were made Wild Pair bases.** TurnSolver.cpp ~120615-120634 and 120730.
   - What the code does: every other non-`base_plan` variant that exists before this block skips the Wild Pair fan. That covers any `PlanIsAxisVariantExceptOrder` field (bp_choice, scry/etbdig/putback, tapmode/freshmode, X variants ...) on a plan that casts a creature under a live Wild Pair. Such a plan resolves its fetch at the front, and the census files it as kind 1 "unlisted", which the doc reads as benign (base plan / unvisited frame).
   - The tutor DECLINE variant (`kTutorDeclineChoice`) is excluded explicitly. It is nearly dominated, but declining still shuffles, so it is not an identity fold.
   - Fix: make the base test "every variant that does not already carry land_search_pins". Or split census kind 1 into "base plan" and "non-base variant" so these become visible.

6. **RISK (lossy fold that nothing checks): WildPairProvider::CardTypeProtectionOrder drops the inert type whenever Land is on the menu.** DecisionProviders.cpp ~1105-1117.
   - What the code does: soundness rests on "every Land-typed observer is a damage-to-us source", argued in a comment only. The provider routes any list holding Wild Pair or Dreadnought. TypeProtectionObserverTypes already counts land-typed TARGETING sources (tap_target_pump_cost on a land, e.g. Kessig Wolf Run; tap_fight_cost, e.g. Contested Cliffs). With one of those in the list, Land would forbid our own useful targeting, so Land no longer dominates the inert type and the drop silently becomes lossy.
   - Fix: compute the predicate. Drop only if every observed Land source in the game is `tap_self_damage && !tap_is_life_payment` and none targets.

7. **RISK (rules, extra illegal option): the Ashen Rider enter target is chosen at the drain, after a simultaneous Wild Pair trigger has put its creature.** SpellEffects.h FireExileTargetPermanentTrigger and its header TIMING note.
   - What the code does: CR 603.3d / 601.2c say the target is chosen as the trigger is put on the stack, before Wild Pair resolves, so the fetched creature cannot be a target. The engine offers it. The note calls this "only ADDS options". Those options are illegal: an extra line no real game can play. That is harmless in goldfish today, but the search can pick it.
   - The same applies to the dies trigger relative to later events in the same resolution.
   - Fix: snapshot the legal set at record time (store eligible m_numbers in PendingEtbBounce), or exclude permanents that entered after the record.

8. **RISK (byte identity, intended rules fixes, un-gated): cast-provenance changes move other decks.** AIEngine.cpp:6811, EffectHandler.cpp:1805, TurnSolver.cpp 87694/88166, replicate copy at AIEngine 13452.
   - Every graveyard cast and every free walk cast (cascade / ripple / Cyclone / Bridge / Scepter) now stamps `cast_from_hand=false` for every card, not just rebound cards.
   - Readers that move:
     - Apex of Power's float (EffectHandler 880 / TurnSolver 90602) off a cascaded or rippled Apex.
     - The rollout's rebound exile off a cascade (now false; it was a lockstep bug).
     - `CardOrigins.h:79`, which emits `cast_from_hand` into its stack-entry digest/fold, now differs for every flashback / retrace / escape cast.
   - Correct per CR, but these are play changes on Storm / cascade / flashback decks. They need a GT pass on those decks, not a "byte-identical" claim.

9. **RISK (fan correctness assumption): the Wild Pair ordinals are sized off the PRINTED total, while the resolver reads the LIVE total (CombatPowerOf + LethalToughness).** TurnSolver ~120733 vs SpellEffects ResolveWildPairTriggers.
   - The two agree for this list, as disclosed.
   - A pump or lord making the live total larger gives a larger menu at resolution. Ranks past the node's menu are then unreachable: an under-size, not a clamp. Nothing asserts it.
   - Fix: a cheap guard, e.g. assert/census when `uniq.size() > node menu width`, or size from WildPairEntrantTotal of a projected body.

10. **RISK (unstamped states): the new deck bits default TRUE.** `deck_has_wild_pair`, `deck_has_sac_power_etb`, `deck_has_enter_dies_choice`.
    - On any unstamped GameState (unit tests of other decks, any path that skips StampDeckTraits), the champion block now runs `tutor_fan_barrier_all()` + `axes_materialize` and computes CastTriggerTargetClasses and CardTypeProtectionMenu for every plan.
    - The layout should be equivalent, but it changes list-construction timing in existing unit tests that never had Prophets.
    - Confirm the scenario runner stamps traits. Consider gating the block on the stamp AND a cheap board/hand presence test.

## NIT

11. NIT: WildPairProvider::OrderSacPowerMenu's key `(self, rider, attack, power, size)` puts every Rider set after every plain set. The doc says "follow their plain twin". Also, `attack` treats Rhonas as attack-ready on the current board, ignoring that its power-4 partner may be in the same set; the doc says "a Rhonas only while another power-4 creature would remain". Ordering only.

12. NIT: SacPowerMenu's `cap = 4096` truncation is ignored by both the resolver and the fan (`truncated` is never read). It is unreachable today. If it is ever hit, it is a silent lossy cut: at least count it.

13. NIT: SacReadinessBaseKey (the identity fold of the Dreadnought menu) does not include per-object state such as `chosen_card_type_p1`, linked exile or temp keywords. It is moot with one Emissary, but it is an unsound merge in principle for two Emissaries with different types.

14. NIT: the Dominance.h field-classification ledger has no entry for Permanent::chosen_card_type_p1 or the five new GameState deck bits. The folds are present; only the classification comment is missing.

15. NIT: SacrificeCreaturesTogether's header says death triggers resolve "after the lord SBA", but no SBA is called between the leaves and FireDeferredDevourDeaths.

## Checked and found sound (brief)

- The Wild Pair-first trigger order fold with Dreadnought and LKI (re-read per trigger, LKI after it leaves). The B3 "fetch sacrifices the first" test expectation is correct.
- The Dreadnought MINIMALITY fold (the in-DFS break is a correct prune), the READINESS fold (base includes power), `{self}` = decline, and `{self, Rider}` kept. The "already gone" early return before ConsumeSacPowerPin is the same in both worlds.
- Rider legality: shroud via PermanentHasShroud; protection by colour (W/B vs pro-black) and by type, with the dies LKI using the printed card. The PendingEtbBounce (src, kind) dedup and the bounce path are unchanged byte-for-byte.
- Emissary: the observer identity fold is sound (union of zones is invariant within a plan). Keys: chosen_card_type_p1 is folded at every site that folds chosen_player.
- B3 tests and the other B4 tests: expectations match the code, given the base CastTriggerTargetOrder (opponent first, then own lands / creatures by power) and the Generic menu order. Both scenarios' lines check out on paper. Scenario 2 relies on EffectiveTapSelfDamage gating every unarmed tap site; @121b TapSourceIntoFloat, the backtrack worker and the drip all gate on it.
