# Check of TurnSolver_cpp_5.md

Line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Read and grep only; nothing was built or run.
All 16 findings were checked. None is refuted outright. Nine need a correction before anyone acts on them.

| Id | Verdict | In one line |
|---|---|---|
| 1 | confirmed | gain unmeasured, so "high" is a guess |
| 2 | corrected | the cap of 3 really allows 6; Jitte is not the same case; a redundant-branch defect was missed |
| 3 | confirmed | two cautions on scope |
| 4 | confirmed | 21 sites in the region, not 20 |
| 5 | confirmed | moves about 6,200 lines, not 5,000 |
| 6 | corrected | a verdict is on record in git; the arm is not purely additive |
| 7 | confirmed | the rejection tests are not copies of each other |
| 8 | confirmed | |
| 9 | confirmed | |
| 10 | corrected | a sixth copy exists; the comment to fix is right |
| 11 | confirmed | saving unknown |
| 12 | corrected | eight or more local names, not two |
| 13 | corrected | already in the first review (providers.md item 9); more shared key bases than stated |
| 14 | confirmed | counts match |
| 15 | corrected | the `MTG_UNPRUNED` item can change behaviour |
| 16 | corrected | only one of the three shift sites is reachable by default; no caller guard exists |

## Corrections with evidence

### 2. Fixed widths
- **The K variants are not mutually exclusive, although the comments at 59394 and 61628 say so.**
  `ActivationFamilyKey` returns 0 for `ActivatePump` unless it is mode 4 (66752-66753; its comment says Burning-Fist, Sethron and Valiant
  Knight "keep their independent bits"). It has no case for `ActivateRevealTop`, so that also returns 0.
  `SubsetHasDuplicateSacSource` (27288 on) has clauses for mana sacrifice, free casts, loyalty, Garth, blink, permanent abilities, Remand,
  pitch, Fireblast and Pod. It has none for these two kinds.
- So one plan can hold K=1, K=2 and K=3 together: **6 activations from one source, not 3**. What is hidden at every budget is 7 or more
  in one plan. That needs 14 mana and 7 cards for Burning-Fist, 21 mana for Sethron, 42 for Resplendent Angel, 14 oil for Migloz, 28 mana for
  Call of the Wild. The defect against the "findable at large budget" rule stands, but its practical reach is much smaller.
- **Missed, and probably worth more than the cap:** the same fact is wasted search. {1,2} and {3} are the same total under different
  signatures (`APUMP#..x` at 102562, `CWILD#..x` at 102548). Three bits give 8 positions for 7 distinct totals; without the cap
  the waste would be 2^K. **Lifting the cap without first grouping the variants would make the odometer explode.**
  Correct order: give both kinds a per-source family key, then lift the cap. Doing only the first step would lose totals 4 to 6.
  The change alters enumeration order, so it may move play.
- **Drop the Jitte cap (59209) from the list as a search defect.** The autonomous search does not emit mode 3 at all: it is behind `jitte_modes_open`
  (59126), and no provider overrides `OffersJitteNonCombatModes`. That is a USER doctrine (comment at 59121), and combat spends counters.
  In human play the menu returns after each segment, so the player can spend the rest.
- The swap chain cap at 59099 is a real width of the same shape.
- After the pump cap goes, 61692 still limits a one-hybrid cost to 6, so Sethron stays capped. Storage for hybrid pips sets that limit.

### 3. Settled levers
- Every named flag was searched across the tree (json and references excluded). No test or script sets any of them.
- `MTG_SPORE_HOLD_*`: the 7/7 byte-identical result is recorded, but the same section limits it: 8-turn games against a passive opponent,
  "they do not say it never is". `HOLD_WIDE` came from a USER remark, so mention its removal to the USER.
  `MTG_SPORE_HOLD_TURNS` (61079) already does what `_WIDE` and `_NONE` do.
- `MTG_EDF_BLINK_CREDIT`: the comment also records an unresolved "about 19% cheaper" reading. Quality is settled; cost is not.
- `MTG_XWASTE_EARLY`: `g_drops` is also printed under `MTG_GATE_EF_CENSUS` (70090). Keep that counter or drop it knowingly.
- `MTG_POD_VICTIM_TOP`: the caution about the USER is right and must be kept.

### 4. Float flag
- 67330 is a further copy inside the region (21 lines plus the ternary at 59566), and the file has 44. The total of 132 references is correct.
- `test_dork_growth_x.cpp:138` has `REQUIRE(FloatLeftoverManaEnabled())`, so that test needs editing too.

### 5. Splitting `CollectActions`
- The ranges listed for steps 1 to 12 add up to about 3,360 lines; the post-pass range adds 2,857. Total about 6,200.

### 6. Drain-lethal burst
- "No recorded verdict" is true of the tree, not of the history. Commit `414beaf14` (2026-09-25) records two cells more than 1.1x and 1.8x slower
  (both killed unfinished) and "NOT ADOPTED". Commit `6d7935150`, same day, found the cause (the burst was emitted when it could not win), fixed it, and
  says the arm "needs a proper multi-game sample (and a Goblins measurement)". `mullgen-cost-is-driven-by-bucket-count.md:350` mentions that fix.
  So this is an awaited measurement with a known reason, and the old slowdown does not apply to today's code.
- "Emitted only when it wins" holds for the mana burst (62757 on) and for outlets that deal no damage. For a real damage outlet
  (Siege-Gang Commander with Pashalik Mons) the arm **changes the size** of the existing burst (62806 on), and it changes the counts in
  `SacOutletActivationManaDemands` (26039). It is not a pure addition there.
- The advice (measure, then adopt or tell the USER; do not delete) is right.

### 7. `EnumeratePlanPositions`
- The carry steps and the `sel` build are duplicates as described. The two rejection tests are not: the flat walk evaluates the copy test first and
  records a jump (71183-71200), uses the masked dependency overload, and judges the full digit vector. Stage A judges a partial vector and maps the
  jump digit. Do not merge them into one helper.

### 10. Cost scaling
- A sixth hand-written copy is at `SpellEffects.h:43779`. `ScaleFlatManaCost` and `SumManaCostInto` are as described.

### 12. Decision space
- Counts of 35 and 23 match. Local names for the test also exist at 47131, 48756, 50990, 64579, 64651 and 64983, besides 63999 and 66350.
  48756 and 66350 add "not human", so there are two meanings; the two proposed helpers cover both.

### 13. Deck and card names in `PlanGroupKey`
- The first review has this as providers.md item 9, with the same three card names and a hook proposal. Keep only the key-range part as new.
- That part is stronger than written. Three bases are each used by two families: -5000000 (Condemned pump 66753, Remand 66805),
  -6000000 (Cemetery Reaper 66684, cycle seeds 66809), -8000000 (Lurrus 66761, companion 66810). The comments at 66759 and 66802 claim their base
  is "clear of every other key space", which is no longer true. I found no shipped deck where two families would meet.

### 15. Flag reads
- 64860 reads `MTG_UNPRUNED` raw. `DecisionUnpruned()` (`DecisionProviders.cpp:2169`) also returns false while the hand-back or human suppression is active.
  Switching is right, but inside a viewer session it can turn the delve fold back on, so it is **not** byte-identical there. Tiers are unaffected.
- The other flag and doc items are correct.

### 16. Silent limits
- The missing guard is confirmed, callers included: `CapGroupsBySituationalRank` drops groups, never independent bits, and says "the walker bounds it"
  (67905-67909). The three callers (74322, 78073, 109535) pass `independent` through.
- Only 71214 is exposed by default. More than 1,000,000 lines on a side (about 20 bits) sends the call to the flat walk, so 71368 and 71437 see
  32 or more bits only with `MTG_ODO_FLAT_FALLBACK=0`, or never. At 32 bits a full walk could not finish anyway, so report or abort rather than widen the type.
- The scry limit is as stated.

## Confirmed as written
- **1:** the unconditional rebuild is at 66491-66504, the guarded sibling at 66509. Card counts match `cards.json`. No measurement exists.
- **8:** 71468 and 71476 `continue` without the resize that 71459 does.
- **9:** `GefWalkLog` has one caller (106818) and prints only.
- **11:** all nine loops exist. 59134 breaks at once unless a Jitte mode is open, so eight matter. 59279 is a pre-scan that already skips absent definitions.
- **14:** 72, 70, 69 and 128 reproduced.

## Not checked
- The line counts per diagnostic block in 9, the "about 300 lines" in 14, and the second batch in 3 beyond confirming that the flags exist.
