# Check of DecisionProviders_cpp_3.md

Everything below was read or grepped in the snapshot; nothing was built or run. "DP" = `src/ai/DecisionProviders.cpp`.
Result: no finding is refuted. Items 3, 4, 9 and 14 need the corrections below. Item 1 is larger than reported.

## 1. Zone-card type reads: CONFIRMED, and wider
- `Card::IsLand()` (`Card.h:655`) reads the card's own mask; `MakePlaceholder` (`DeckLoader.cpp:160`) sets only the name, and
  `GoldFishRunner.cpp:2969` copies the decklist straight into the library. All four in-range sites (34378, 35787, 36183, 36318) have no fallback.
  `MTG_COIN_ROUTE`, `MTG_COIN_SMART_DISCARD` and `MTG_BUYBACK_BIRDS_OVER_SPRAWL` are all default ON, so the sites are live.
- "`WinningLand` never tries a land" limits the route only. A plan may still play the land by itself; what is lost is the
  route that needs the drop, in the state where it has not been made.
- The out-of-range sites 10077, 10172, 67267, 80770, 83257, 83932 and 86209 are all real raw reads.
  - 80770 (Midrange Burn) prunes a paid Fireblast that needs the land drop, so it removes a line at any budget.
  - 86209 (Blood Sun) leaves `lands` empty, so the 3-land floor never applies and lands keep rank 0.
  - 67267 (Shrines) errs on the safe side: a dead duplicate still counts toward the bound. The certificate is weaker, not unsound.
- **Missed sites outside DP** (scan of range-for loops over hand/library/graveyard in all of `src/`, raw reads with no fallback):
  - `TurnSolver.cpp:55686`, `if (!c.IsCreature() ...`: under `etb_each_player_sacrifice_creature`, a creature in hand is never offered as the
    same-plan sacrifice victim, although the comment above says it is. This is a missing option, so a completeness defect.
  - `SpellEffects.cpp:4627` (`ScaledFedColourOrder`, `MTG_SCALED_FED_FLOAT`, default ON) and `ManaPayment.cpp:13313` (`LumpColourOrder`):
    the hand-pip tie-break is always 0.
  - `ManaPayment.cpp:10618` is harmless (the next test skips lands). `TurnSolver.cpp:128556` is a trace.
  The scan covers only that loop form; indexed reads such as DP 10077 need the fuller scanner of `placeholder-card-reads.md`.

## 2. Minotaur: CONFIRMED
- With `MINOTAUR_EV_DISCARD` on, `_EVHARD`, `_EV`, `_DUPES` and `_EV2` are forced and the `da/db` branch cannot run. The other arms are independent
  and off. No name occurs in `test/`, `scripts/` or `tools/`.
- Wording: the design doc retracts "Vial measured worse" ("does not hold up", "barely measurable in either direction"). Tell the USER "null", not
  "worse". `_REDUCER` also came from the USER's words (2026-09-01); its rows are no better than the arms without it, and it was not re-measured on EV2.
- **Extra gain:** the `_CS*` arms are the only reader of `GameState::m_card_scores` (`GameState.h:2424`). Deleting them also frees that field, its
  seven stamping sites (`AIEngine.cpp:1535` and six in `src/analyzer/`), and the note at `Dominance.h:1424` (its size check needs the new size).

## 3. Prevent Damage ladder: CONFIRMED, test cost understated
- The `else` and the listed locals are used only by the old ladder. `needed_reqs` must stay (the live ladder uses it when `core` is empty).
- The helper `Pd()` is used beyond T1-T11: also by the Shriekmaw case (257) and the two unused-land-drop cases (278, 321), plus T10, which tests
  `MTG_PD_BUCKET_DISCARD`. So 14 cases, and most of their rules (dead cards, NEG, staged, unplayed land) are still live. Restate them, do not drop them.

## 4. Off flags: CORRECTED, three rows come out of the list
- **`MTG_GODS_LOAM_GREEN_HOLD`: not settled, do not delete.** `handoff-mana-chain-to-codex-2026-11-14.md:270-273` says "the USER tradeoff question is
  pending"; the 11-17 handoff (line 6663) says the USER wants a less costly fix; the note itself says the two APPLY-DROP cases are outstanding.
- **`MTG_GODS_PHARIKA_NOGOD`: not settled.** `analysis-gods.md:135`: "remains an experiment pending a larger held-out quality comparison".
- **`MTG_PD_M2_ROOT_ONLY`: keep with `MTG_PD_ALL_M2`.** It is the diagnostic for that lever, which the report itself lists as an open USER question. The
  base hook stays in any case: Anti-Lifegain (13808) and Fungus (65752) override it.
- `MTG_PD_QUAKE_NO_UNDERSHOOT`: refuted as stated, but `test/unit/test_prevent_damage_spells.cpp:586-595` names its slot and will not compile without an edit.
  The report does not say so. The rule was the USER's wording; `MTG_PD_QUAKE_TOP_X` is its adopted form.
- `MTG_PD_LEAF_OWN_LIFE`: the base hook has three readers (`TurnSolver.cpp:9302, 9365, 9383`), not one. No other deck overrides it.
- `MTG_TUTOR_RANKED_DEFAULT`: I found no recorded verdict. Delete both copies together or neither: the Prevent Damage copy exists to stay exact when the
  root one is on. Comments at `DecisionProvider.h:658` and `SpellEffects.h:18857` cite it.
- `MTG_MW_GR_LADDER_POSITIVE`: its doc offers it as an optional guard, "may be flipped on ... or left off". Deleting is consistent with that.
- The other rows check out (`COIN_GEYSER_SPLIT`: `DrawXCopyOffered` has no other override; `MW_CANTRIP_ORDER`: unreachable by default).

## 5. Shades win-turn: CONFIRMED
Only `TutorRuleReading() == 0` reaches it. Not mentioned: three unit cases pin it (`test_shades_cards.cpp:1679, 1759, 1784`) and go with it.

## 6. Shed builder: CONFIRMED
Counts reproduce (20 `put`, 12 `ShedStats` tails). The shared helper at 5004 compares with `CleanupDiscardRanking`, the copies with
`GenericProvider::CleanupDiscardCandidates`; that affects the statistics counter only.

## 7. Fluctuator: CONFIRMED
The two functions are identical apart from the tapped test and `extra_land`.

## 8. Gods: CONFIRMED
Both lists hold the same ten flags. They have already drifted: `MTG_GODS_COL_TWIN` is read only in `CollectedActionAllowed` (harmless while another
default is on). The rule-5 comparison at `analysis-gods.md:409` is described there as "not a shipped-profile A/B" and "pending a matched-profile check",
so call rule 5 an unfavourable probe, not a settled loss. `MTG_GODS_RETRIEVAL_DREDGE` lives inside rule 4 and stays.

## 9. Prevent Damage roles: CORRECTED
- The five definitions differ on purpose. `PdEngineRole` is creature-only and leaves out Purity and Bilbo (USER doctrine); the discard's `is_gain` / `is_amp`
  include them; `EtbDestroyTargetPick` also counts fuel. The mask needs one bit per property, with each caller choosing its own set. One shared "role" would move play.
- The repeated scans are in the Living Wish path only, and the shipped maximum is four; the fifth needs `MTG_PD_WISH_LAND_CAST`, which is off.

## 10. Shades state copies: CONFIRMED
Eight copies in the range; four at most per resolution. Caution: the yield is measured on two boards (now, and next turn with everything untapped), so
"once per resolution" means one value per board unless they are shown equal. A copy-on-write library (first review, performance 1) would cut the cost too.

## 11. Name comparisons: CONFIRMED as style only
The three sites are not hot in general: two are cleanup rankings (hand over seven) and one is the Loam ranking.

## 12. Hand-order ties: CONFIRMED
All four code paths read. Prevent Damage's tied C_OTHER / C_NEG cards are the sideboard utility bodies, so that tie is rare. For Coin Flip, item 1 puts every
land at 300 as well, so lands now tie with Fiery Gambit; fix item 1 first.

## 13. Casts: CONFIRMED
471 occurrences on 431 lines.

## 14. Comments: CORRECTED
- 30583-30585 already says in its first sentence that this is the old reading and where the live one is. It is misplaced, not wrong. The lethal bounds
  below it are shared with the live reading, so shorten the comment; do not delete it with item 4.
- 42232 and 43836 are as described.

## Not checked
Item 11's exact count (a cruder grep gives 201 literal comparisons against the report's 182), the line totals, and the full settled history of Loam modes 1-8.
