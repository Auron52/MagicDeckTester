# Check of TurnSolver_cpp_3x.md and TurnSolver_cpp_3y.md

Read-only. Nothing was built or run. Line numbers are `src/ai/TurnSolver.cpp` unless another file is named. Decklists were read from the
`shrines-rb` worktree (88 list files, one level below `decks/`).

**Result.** All 23 findings were checked. None is refuted outright. 14 are confirmed and 9 need a correction. The corrections that change what to do:
- **3y-6:** 25 of the 44 sites use a cached pool. The proposed helper would undo a measured optimisation there.
- **3y-4:** the gap in the list is real, but no lost line has been shown. A provider rule covers the lethal-pump case.
- **3x-6:** already in the merged plan as E16.
- **3x-3 and 3x-5:** each says "no current list has this combination". Each missed one list. Neither list loses a line.
- **3x-11, item 3:** as written, the change would be wrong in `Solve`.

## Corrections

### 3x-3 (land-host key): the gap is real, the deck count is wrong
- Confirmed: `LandHostClassKey` (32785-32814) reads neither the land's `chosen_color` nor its `chosen_subtype_id`. `PermIsPlainForFold` tests both.
- Wrong: "no top-level list holds both a land Aura and a land with a chosen colour or type". **Beasts** has 4 Utopia Sprawl, 4 Wild Growth and 2 Cavern of Souls.
  A Cavern stores `chosen_subtype_id` (`src/core/SpellEffects.h`:15024-15052).
- It is still latent. `BeastsProvider` does not override the type choice, so both Caverns get the deck's most common creature type (SpellEffects.h:13843). Make the 3-line fix.

### 3x-5 (four "who names this card" scans): the example and the count need changing
- Confirmed: the four lists differ, and lines 33183-33184 add nothing.
- Magnetic Theft is a poor example. Its creature target is in `enchant_target`, which the creature-Aura scan does read (33372). Only the moved piece (`attach_equip_id`) is missed.
- The count missed soulbond. **Accomplished Alchemist** holds Crab Umbra (a creature Aura) and Galvanic Alchemist (a soulbond pin in `chosen_x`).
- I see no lost line there. `SoulbondPartnerPinCandidates` (46850) offers every unpaired creature on the battlefield, so any dropped pairing has a relabelled twin.
  A line is lost only if another action offers just some of the identical creatures.
- One shared collector is still right, because the comment at 33300 promises that named creatures are left out. For this deck it could widen the menu, so test it as a play change.

### 3x-6 (`DefOf`): duplicate
- Already item E16 in `merged-inefficiency.md` (460 copies over several files). My count here is 261 one-line copies, against the report's 281; the difference is probably copies split over lines.

### 3x-7 (Equip dependency checks): keep the fast form's verdict simple
- Confirmed: with `MTG_EQUIP_DEP_SKIP` on, the `Violated` forms run only in verify mode (71200-71204, 71353-71359, 77899-77904, 109304-109310, 34717).
- If `Violated` calls `Advance`, the `dep_miss` and `verdict_miss` counters compare the code with itself. Better: when the off side of the switch is retired, delete the masked form and keep the slow one for verify only.

### 3x-11 (small items)
- Items 1, 2, 4 and 5 hold. Item 2 applies only when the list has an Equip candidate.
- **Item 3 is wrong as stated.** In `Solve`, `AppendGreedySelfHasteRiders` adds candidates between the two builds (74615, 74617, 74682). The second build is needed if anything was dropped **or added**.
- Item 6: `SpellCastsOf` does ignore `library_casts`. The resolver itself caps the number by the casts left (SpellEffects.h:67475), so no illegal extra cast can happen. What remains is a plan that may promise more casts than it gets. Unproven.

### 3y-4 (untap refund cap): real gap, unproven loss
- Confirmed: `UntapFloatSpendCap` lists 12 costs, while its comment promises any "mana-costed ability of a permanent we control". `team_pump_cost` is missing, and Accomplished Alchemist holds Ezuri.
- It affects **one deck today**. The key needs a Crab Umbra, Staff, Galvanic or Seedcradle untapper, and only that list has one. Of the 13 missing costs I searched for, only Ezuri's is in it.
- The provider already sizes this case. `ComputeUntapLoopNeed` (c) (SpellEffects.h:57087-57097) funds the exact number of lethal pumps for a team pump on the battlefield. It is off only under `g_untap_loop_no_pump`.
- So "can hide a line at any budget" holds only without the provider's need. That still matters, since the key exists to work without one (39871-39888). Run the proposed scenario before changing anything. **Medium, not high.**

### 3y-6 (one line of mana pricing, 44 copies): the helper does not fit most of them
- COUNTED: 44 is right, but 25 of them (51100 to 64735) start from `turn_pool()`, not from `AvailableManaPool(state)`.
- `turn_pool` (50651) is a per-call cache, added because repeated pool builds cost "1-2% of a game" on Accomplished Alchemist (50645-50648). A blind `SpendablePool(state)` would bring that cost back.
- Three more differ: 16550 and 22005 add three floating pools, and 62018 can start from the no-attackers pool.
- **Better change:** `SpendablePool(state)` for the plain sites, and a second lazy local, `turn_spendable()`, beside `turn_pool` for the 25. Expect far fewer than 80 lines saved, because most copies are one line that becomes one line.

### 3y-7 (three ability tables): one more missing mode
- Confirmed: 32, 37 and 28 rows; the order differs; `TapSubtypeSteal`, `TransformSelf`, `SacNamedTutorPut` and `UntapLand` never appear in 7967-8142.
- Of the five modes in the second table but not the first, four have their own block below it. **`SacTutorTop` (Sterling Grove) has none**, so add it to that list.
- The effect is as stated: the filter keeps too much, never too little.

### 3y-11 (switches)
- Confirmed: no file in `test/` or `scripts/` sets any of them. `MTG_TRUNC_COMPLETE` has **seven** readers, not eight; the other mention, at 5539, is a comment.
- `MTG_PUTBACK_PRICE`: agreed, not dead. `niv-cantrip-branching.md` says to re-measure it once a better order lands.

## Confirmed
| Id | What I checked |
|---|---|
| 3x-1 | 29234-29242 builds a pool, copies the state and runs the payer. Both callers are per subset and gated by `pre.morph_fdup`. The state does not change |
| 3x-2 | The test at 35954-35956 lacks the listed fields; `IsLibraryTutor` (`CardDatabase.h`:6411) does not cover them. Only Donate and Cantrips hold a `dig_look` card, and neither has a card with a missing field |
| 3x-4 | The four numbering loops and three different added-field sets are as described. The five fields are absent from `ActionFoldSig` |
| 3x-8 | `c_attaches` and clauses (b) to (d) appear in both loops; clause (f) only in the battlefield one |
| 3x-9 | Creature mana is withheld at 31857-31865. Only Luxurious Libation has the parameter, and no list holds it |
| 3x-10 | All seven rows hold |
| 3y-1 | Five calls with the same arguments, and only counters change between them. The conditions allow at most three for one plan |
| 3y-2 | Both loops run for each untapped permanent (the first only for creatures), with no deck gate. Each lookup is a cheap cached pointer read, so expect a small gain outside wide boards |
| 3y-3 | `ToString` prints only the flat pips and `{X}`, so integers separate everything the string does. 11 call sites counted. The payment memo at 16760 does use the hash as its key |
| 3y-5 | The five loops match apart from the listed differences. `BuildInPlanView`'s first parameter is unnamed, and six callers pass it |
| 3y-8 | An outline for splitting the function. The blocks I read share only `total_cache` |
| 3y-9 | Eight call sites; the scan reads the library each time; the state is const. The environment read inside it is already in the merged list |
| 3y-10 | Tokens do get a unique number (SpellEffects.h:13190), so 40751 is wrong. The rows at 43189, 36845, 41640, 37855 and 39236 also hold |
| 3y-12 | All six hold. For item 4, line 88102 picks between three values with `?:`, so returning a reference needs that line restructured too. |

## Not checked
- Speed: neither report measured any, and nor did I.
- The line-count savings, except where a correction above says otherwise.
- The "healthy areas" sections and the lists of known patterns.
