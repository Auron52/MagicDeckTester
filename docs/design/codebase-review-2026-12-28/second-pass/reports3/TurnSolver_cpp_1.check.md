# Check of TurnSolver_cpp_1x.md and TurnSolver_cpp_1y.md

Read-only check against the snapshot. Nothing was built or run. Lines are `src/ai/TurnSolver.cpp` unless a file is named.
All 24 findings were checked. None is refuted outright; 10 need a correction, and four of those would have caused harm if followed as written:
**1x-9**, **1y-1**, **1y-3** and **1y-10**. I found none of the 24 already in `out/merged-*.md`, apart from the overlaps the reports name themselves.

## Corrections that change what to do

### 1x-9. Do not delete the library check as described
- **The "question closed" evidence is out of date.** The comment at 6833-6841 says no hit was ever served under a different library. Later,
  `analysis-Unpredictable Cyclone.md:1567-1570` records that this same switch found hits under a library differing by copy, with different
  content. That was a real key hole, fixed by `MTG_PLAN_CACHE_EXACT_KEY`; afterwards it read 0 of 1.06M.
- So the tool found a real bug after the comment was written. Deleting it is a choice, not a clean-up. Correct the comment either way.
- **`bplibcheck::t_game` must stay.** `MTG_BP_SCRATCH_KEEP`, another diagnostic, reads it at 167132 and 167288; it is bumped at 135759.
  The report lists both lines as part of the block to delete.
- The real check block is 166643-166683, plus the stamps at 167258-167263. Not 166645-166668 and 167258-167288.
- The other three rows are correct: print-only, off, not named in `test`, `scripts` or `tools`.

### 1y-1. Real, but the list of "enters" kinds is one short
- **Confirmed.** `a.def` is stamped on every action (63788). `CountSameTurnReducers` calls `credit(d)` for any kind, and `SameTurnReducerDiscountFor`
  has no cast test. Siege-Gang (`{1}{R}`), Pashalik Mons, Cid and Eye of Ugin match `cards.json`. The gate at 104400-104416 also accepts any action with a reducer's def.
- **Correction.** `PutFromHandAbility` also puts a card onto the battlefield, and its `card_name` is the PUT card (58894-58896), so its def is that
  card. Add it to the shared `enters` test. No shipped put (Equipment, Elemental) is a reducer today, so nothing is lost now, but the four-kind
  list would drop a legal credit later.
- **One more case.** For the same reason a Stoneforge put (`{1}{W}`) gets Cid's Equipment discount.
- **Greedy leaf.** Safe as claimed: 75689 is off, and the ritual walk receives a state only when that switch is on (75762, 76371).
- Effect as stated: extra unpayable offers, not illegal play.

### 1y-3. `!is_rock` is the wrong test
- **The missing sickness flag is confirmed** at 13915-13920 and in the sequential walk (only the two haste branches set it).
- **The double push of Brightcap Badger is confirmed** (13912, then the rock branch).
- **But adding `!is_rock` would lose a credit.** `is_rock` is also true for an ETB Treasure maker and a land-put cast, and those two take their own branches, which do NOT
  push the body. Corsair Captain (Human Pirate) would stop growing a Three Tree City. Exclude only what the rock branch pushes:
  `is_rock && !is_etb_treasure && !is_land_put`.
- The third fault (the scan stops before a later Nykthos) is confirmed. All three are latent; I found no deck that hits them, and I could not read the decklists.
- Combine with the unnumbered-permanent fix (`mana.md` item 1): these pushed creatures have no card number either.

### 1y-10. Two groups are not as described
- **"None is named in test" is wrong for the fold pair.** `test/unit/test_shrines_rest.cpp:975-979` sets `heurarm::CASTDOM_LAZY_PAY` and
  `heurarm::CASTDOM_INDEX` in all four combinations and compares menus. Removing the switches means rewriting that test. They also have `HeuristicArm.h` entries (1291-1292, 2529-2530).
- **The audit also covers a cut that is not "exact by inspection".** `MTG_MANA_WALK_CUT_VERIFY` audits the plain cut AND the gate cut (11304-11308,
  69242, 77794-77809). "By inspection" (11278) is said only of the plain one. The gate cut has a relief term and a graveyard-ritual term. Keep the audit
  while the gate cut is young, or drop only its plain half. That takes about 95 lines off the saving.
- The other switches are confirmed: default on, no second spelling, no test or script.

## Smaller corrections

### 1x-1. Nine kinds, not ten, and the flips are not exempt
- COUNTED: 55 real values, 13 without a bit. Confirmed.
- `TapPing` is human play only (`Permanent.h` at the enum; `AppendHumanManualPingPlans` returns at once in autonomous play). It belongs with `UntapLand`.
- `TurnFaceUp` / `TurnFaceUpLate` were set aside as "flips". They are `ActivatePermAbility` actions (48853, 48883), so 165651-165656 reads them as new every time, like the others.
  Morph decks are therefore affected too.
- So: 11 search-side modes without a bit, two of them flips. Two (steal, transform) are recorded as deliberate in `analysis-Vampires.md`.
- The advice to read `kept_act` first is right.

### 1x-5. A failed no-win check is not silent
- The seven switches and the early return at 2429 are confirmed.
- But `MTG_NOWIN_VERIFY` prints each failure as it happens: `STALE CAUSE` and `STALE NO-WIN` go straight to stderr (139684-139700).
  Only the summary is hidden, including the "NO POWER" line that says nothing was tested. That is still worth fixing.

### 1y-2. One of the three Spirits does not apply
- The missing `enters` test is confirmed, and unlike 1y-1 this one reaches the greedy leaf (75666 has no switch).
- Mausoleum Wanderer has no activated ability in `cards.json` parameters, so it cannot trigger this. Kami of False Hope (when its sacrifice is useful, 62355) and Usher (boast, after attacking) can.
- "Then drop the caller's own filter" at 81045 is not quite neutral: that filter excludes `BronzePut`, which `enters` includes. Keep it, or check that case.

### 1y-8. The two artifact counts differ
- The five threshold loops are confirmed. The counts at 11066 and 11822 are not the same: the second finds the card through `CastCandidateDef`, because it runs before
  definitions are filled in. Share the threshold helper only.

### 1y-12. The colour split is not a one-line parameter
- Moves confirmed as low risk. For `UntapRitualColors::Widen`, "ignore tapped" must also reach the helpers that read the board
  (`LiveManaGrant`, `LandAuraColorMask`, `UntapLandBurstNet`). The copy runs once per enumeration (`ready`, 12047) and only with an untap ritual, so the gain is small.

### 1x-2. Counts and drift
- 32, 37 and 28 rows confirmed. The third table also lacks `TapTutorPut`, `TapBlood`, `BloodDraw` and `DiscardDamageCreature`, which have their own
  emission blocks. A single table must say which rows are emitted there.
- Keying by mode value fits today: out-of-band keys start at 200 (39903).

### 1x-4. Why it is off
- The commit that added it (`1dee2d589`, "historical ... experiment") gives no measurement either. The equality test is real (`test_triad_permissions.cpp:3463-3464`). Confirmed.

## Confirmed without change
- **1x-3.** The pool is built before the loop (40906) and every row is tested. Cost unmeasured, as the report says.
- **1x-6.** `ConsumeAt(x)` and `ConsumeAtN(x, 1)` do the same work apart from the counter.
- **1x-7.** Three routines, two of them with the copy branch. The hard-coded 10 is at 6331-6339.
- **1x-8.** Whole-tree search: `g_replays` and `g_replay_refused` are written only, `g_replayed_priced` is never touched. The `[pb-lazy-cands]` printer has no switch.
- **1x-10.** The ten named fields all exist in `Plan` and none is compared. By script, 21 choice or pin fields are missing.
- **1x-11, 1x-12.** Every row I opened is right (5706, 5817, 2206, 2868, 6012, 6417, 6581, 763, 8788). `FungibilityKey` has one caller (832).
- **1y-4.** `LiveDevotionLands` has no deck flag and its twin does (9680). The Bellower scan is listed as not built in the Beasts document.
- **1y-5.** Local array is safe: longer questions leave at 13349. Two notes: the filter probe already returns before allocating when no copies exist, and
  the statistics line comparing `canon_ids != raw_ids` needs a small rewrite.
- **1y-6.** The copy precedes the cost test. Summing the cost in the loop first is enough; a 2^n table is optional.
- **1y-7.** The two reveal walks match line for line, apart from the cost sum and where the non-cast kinds are filtered out.
- **1y-9.** Listed reducer tests and colour ladders are there. 10746 adds 2; `ManaPayment.cpp:4893` uses the parameter.
- **1y-11.** Rows opened are right: the memo note at 13157 is contradicted by 14091 and 16961; 14405 is a redundant declaration.

## Not checked
- Speed claims, and how often 1y-1 fires: nothing was run.
- Decklists (the snapshot has no `decks/`).
- The rest of the comment tables row by row, and every line number in the 1y-9 colour list.
