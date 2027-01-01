# Check of TurnSolver_cpp_1.md

Read-only, against the snapshot. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` unless a file is named.
The snapshot has no `decks/`, so I could not check which decks hold which cards.

| Id | Verdict | In one line |
|---|---|---|
| 1 | corrected | The snow half holds, for Scrying Sheets. The Astrolabe "payable plan refused" half does not |
| 2 | corrected | Two rows are USER matters, one is a sound collapse; the other rows hold |
| 3 | corrected | `MTG_CAND_DEDUP` cites superseded evidence; the Kemba line range contains live code |
| 4 | confirmed | The common reducer test is byte-identical today, not play-moving |
| 5 | confirmed | |
| 6 | confirmed | Ungated writes are real; no script reads the lines. Cost unproven |
| 7 | confirmed | A third copy is in `ManaPayment.cpp:2954`; the Beasts test is largely covered already |
| 8 | corrected | Four unnumbered pushes, not five; the first review already gives a different fix |
| 9 | confirmed | All rows checked |
| 10 | confirmed | 5,003 comment lines recounted |
| 11 | corrected | The three loops differ in more ways than three options |
| 12 | corrected | The proposed helper signature loses a per-colour cap |
| 13 | confirmed | Counts differ slightly |

## 1. Self-funding debit
- **Holds.** `PermAbilityTapDebitOf` (4185) and `SubtractPoolClamped` (4208) skip `snow_units`, and `CanPayFlat` reads
  `min(snow_units, Total())`. Scrying Sheets plus two non-snow lands: after the debit Total = 2 and snow_units = 1, so {1}{S} still passes.
- **Reach is one card.** In `cards.json` only Scrying Sheets has a snow-pip cost with {T} and makes mana. Frost Augur makes none, so its
  debit is empty; Rimefeather Owl's ability has no {T}. The result is a wasted offer the payer drops, not wrong play.
- **Refuted: "a payable plan can be refused at any budget".** The report says the Astrolabe's wild unit goes with its feeder. It does not.
  `AvailableManaPool(state, &p)` skips `p` only in its own loop. The Astrolabe's credit comes from `AnyColorFilterFedSlots(state)`
  (`SpellEffects.h:59473`), which rescans the real board and still counts `p`. So wild and wild_phantom are both unchanged in
  `without`, the debit has no wild part from the Astrolabe, and the amount stays right.
- **Trap for the proposed fix.** A shared `DebitFrom` over every field is safe for the same reason (the phantom difference is 0). Making the skip
  reach the fed-slot count as well would create the mismatch unless both change together.
- **Call sites missed:** 106093-106094 (`EnumeratePlans`, the search's own menu, more important than the 75730 site in Solve),
  106232, 106277, 171566, 171663.
- `PoolCredit` feeds `ColorFeasibility`, which only rejects and tests the five colours. Dropping the subset counts there looks deliberate.

## 2. "Rejected" switches
- **`MTG_CCO_NONCREATURE_POOL`: do NOT delete.** There is a later USER ruling: "This is fine to turn on as long as we make sure to fix any
  issues we might find." It is recorded as OWED (ON for human menus) in `docs/design/analysis-Stuffy Doll.md:280` and
  `docs/design/stuffy-doll-deferred-2026-11-20.md`, section 2. `analysis-Spirits.md:642` also queues it. The code comment (4064-4078) is out of date.
- **`MTG_BP_CONDEMN_LAND`: ask first.** The rule is the USER's own (quoted at 8155-8162). The rejection is an agent's measurement
  (+0.0018 / +0.0027, 23 faster / 46 slower), and its root cause is a cast-order weakness, not the land rule
  (`breakpoint-condemnation-status.md`, "ROOT CAUSE"). It belongs in item 3. `cast-order-review-2026-10-14.md` Q86 still asks about
  a land slot. If it goes, `LandDropCastOrderRank` has no reader left in play code (8214 and a trace at 129549), though unit tests pin it.
- **`MTG_FS_PRE_STATE_SKIP`: not simply dead.** It skips a repeated identical state, a sound identity (151277-151306). The report uses
  the "collapse unconditionally" ruling for `MTG_CAND_DEDUP` but not here. It fired 248,695 times and removed no simulated turn-steps.
  Deleting it is defensible, but the two should be decided together.
- **`MTG_NO_M2_SOLVE`** is not a finished question: the Kitty, Beasts and Shadowborn analyses each reused it as an upper bound. Deletable,
  at the price of that instrument.
- **`MTG_LEAF_REDUCER_CREDIT`**: verdict confirmed. Comments at 11042, 11748, 74773 and `EngineFlags.h:2039` cite "the
  LeafReducerCreditEnabled law" by name, so move that rule to a comment that stays.
- **`MTG_BP_VARIANT_FIRST`**: verdict confirmed. The `bp_sched` list misses the test helper at 6621.
- **`MTG_LEAF_TB_*`, `MTG_LEAF_VALUE_RES`**: "rejected, kept as instruments" confirmed. The two horizon folds (9363, 9381) read the three TB ones.
- The remaining rows hold: verdict text found, no hit in `test`, `scripts`, `tools` or `.claude`.

## 3. Switches waiting on the USER
- **`MTG_CAND_DEDUP`.** "0 slower, 12 faster" was later withdrawn as a cell count. The held-out rerun (`snow-breakpoint-degeneracy.md`, F-bis)
  gives +1 turn over 3,120 games, 0 cells better and 1 worse. Speed evidence conflicts: -5.2% CPU unbudgeted on Snow
  (`snow-branching-residual.md` 7), neutral at d3 b10, +0.1% instructions on Selesnya, inert on Vampires. So the case for ON is the
  2026-10-01 ruling alone; it has already been re-measured, and what is left is the USER's answer.
- **Kemba park.** The range 8319-8591 must not be deleted whole. It contains the live metalcraft statistics (`mcstats`, 8399-8521) and
  `ControlledDefByNumber` (8338), which has callers at 27766, 28374, 31579 and 113513. About 190 lines are removable, not a contiguous block.
- The other rows match their comments and documents.

## 4. Order domains
- The 13 tests are the same, in the same order, at 17558-17571 and 18004-18016.
- **The reducer change is byte-identical today.** The loader defaults `reduces_spell_subtype_amount` to 1 (`CardDatabase.cpp:2846`), and the only
  two type-choosing cards (Herald's Horn 1, Urza's Incubator 2) are above 0. No separate A/B is needed.

## 5. Moving the reporters
- 235 atomics and the 1,056-line reporter confirmed. An included `.inc` does not change compile time. Not in the first review.

## 6. Ungated counters
- All named sites confirmed, plus `cachecharge::g_replays` at 132116. No script, test or tool parses `[leaf-eval]`.
- The one figure given (17.9 million in a very long game) suggests a small cost. Treat it as clean-up; it is not evidence on thread scaling.

## 7. Provider names
- Also `ManaPayment.cpp:2954` (`SeaCreatures`). Kaheera is a Beast and Krosan Warchief reduces Beasts, so `SpellReducerOrderDomain`
  already fires when Kaheera is ordered first. It does not when Warchief is first; check that case before deleting.

## 8. Payment probes
- The needless copy is real: `PayStore::Payable` passes the whole list with an identity selection.
- The Aura block (13985) already numbers its permanent (`NumberWalkAura`, 13990). `mana.md` item 1 already proposes one numbering scheme that
  replaces it, so take the helper from there. The five blocks also differ in `DevotionCardOf`, chosen colour and attachment.

## 9. Comments
- Checked each row: 6992, 7008, 7048, 5546, 5300-5306, 7434, 8310, 9120, 9178, 8601 are all wrong as reported, as are both misplaced comments.

## 11. Three pool loops
- Differences to carry: source skip; creature-only sources; attackers (tested BEFORE graveyard fuel is spent, so order matters);
  the `colored_creature_only` branch, which must stay (item 2); which floating pools are added; and the skip and attacker arguments to
  the sacrifice helpers. Still worth doing, but not "three options".

## 12. Devotion bounds
- The fill is the same, but `DevotionGrowthBoundPrePaid` combines each colour as `min(board + val, pips_c[c]) - feed`, and the other as
  `board + val`. A helper returning one bound cannot express both. It should return the five per-colour fills and leave the
  combination to each caller.

## 13. Small items
- `a.def ? a.def : ... LookupInterned(a.card_name)` occurs 158 times with that exact name, 196 with any variable; 10 in this region.
- `BpNewOnlyActive` ignoring its argument, the unused `ap`, the `getenv` read and the three wave switches are confirmed.

## Not checked
Line-saving estimates beyond those above, the comment-block sizes in item 10, and the USER-question rows of item 3 beyond the text of their comments.
