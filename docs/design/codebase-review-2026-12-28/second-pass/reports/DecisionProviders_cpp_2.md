# DecisionProviders.cpp, lines 15259-30517

Read-only review of the snapshot. All `file:line` references are to `src/ai/DecisionProviders.cpp` unless another file is named.
Labels: **READ** = I read the code; **COUNTED** = a script counted it; **INFERRED** = reasoning, not run. Nothing was built or run.
The earlier review's `providers.md` items (routing, lever totals, file split, drafts awaiting the USER) are not repeated.

## Overall picture

- 15,259 lines: 10,050 code, 4,671 comment, 538 blank (COUNTED). About 30 deck providers, from Auras to Shades.
- 157 `MTG_*` names are read here (COUNTED).
- **No dead functions found.** Every file-static function whose name appears only twice in `src/` is one definition plus one caller.
- **Little copied code.** Comparing 9-line blocks (spaces and comments ignored) against the whole file gave 6 repeats, 4 of them in Shades.
- The weight is in old measurement levers and in a few very long functions, above all `GoblinsProvider::TutorCandidates` (1,445 lines).

Longest functions: Goblins `TutorCandidates` 1,445; Treasure Hunt `CleanupDiscardFullRanking` 507; Goblins `CleanupDiscardCandidates` 490;
Creature Giving discard 404; Vial/Slivers discard 393; Five Colour `FetchCandidates` 377; `KnightsCurveShed` 318; Breaching Dragonstorm
discard 274; Dragonstorm discard 256; Hinata discard 245.

## Findings

### DecisionProviders_cpp_2-1. Delete the rejected and inert levers inside the Goblins tutor ranking
- **Theme** dead-code. **Value** high. **Effort** M. **Play** byte-identical at defaults.
- **Where** 24487-25931. 723 of its 1,445 lines are comments (COUNTED). It reads 36 of the 157 flags (COUNTED).
- **Settled by their own comments, default off (READ):**

| Lever | Lines | Status in the code |
|---|---|---|
| `MTG_GOBLIN_PENDING_LAND` | 24737-24771 | "REJECTED, kept default-off with its number": +7 to +9 held-out |
| `MTG_GOBLIN_DOMINATED_BURN` (modes 1, 2) | 24890-24921, 25096-25130, 25698-25700 | "MEASURED AND NOT ADOPTED": 0 searched games changed, d0 +88 |
| `MTG_GOBLIN_CUT_WIDTH` | 25264-25297 | "MEASURED AND REJECTED": worse on both tiers |
| `MTG_GOBLIN_ROLE_CUT` modes 2, 3 | 25764-25766, 25778-25791, 25805-25818, 25824 | mode 2 measured -3.0 against -9.0 for the shipped mode 1. No number is given for mode 3 |

- **Off or zero by default, but the comment here states no verdict. Read `docs/design/goblins-enabler-worse-games.md` first:**
  - `MTG_GOBLIN_PLAN_AWARE` (24601-24668 and its `plan_known` branches). Mode 1 measured +2.0, and the comment calls it a bug. Mode 2 has no number in the code.
  - `MTG_GOBLIN_IMPULSE_PER` (25008-25042). Weight 0, so both terms add nothing. `deathwatch_on` has no other use.
  - `MTG_GOBLIN_LACKEY_REPEAT` and `_PCT` (25211-25252, 25374-25383).
- **Losing sides of adopted levers.** These can go once nobody needs the comparison: `SKIRK_FODDER` 0/2/3, `SKIRK_SELFSAC=0`,
  `PILEDRIVER_CROWD` 0/1, `RANK_V2=0`, `SKIRK_FETCH_FODDER=0`, `BOARD_LORD_POWER=0`, `BOARD_PUMP_POWER=0`, `FACE_VALUE=0`,
  `RESOLVE_CAP=0`, `SWING_LETHAL=0`, `DUP_HAND=0`, `DOMINANCE=0`.
- **Change** Delete the first table, then the second group once the doc confirms it, then the losing sides. Keep each measured lesson as one or
  two lines and move the history to the doc. My estimate is 500-700 lines, mostly comments.
- **Risk** low. These scripts name some of the flags and must change or go in the same commit: `test/goblins_face_value_train.sh`,
  `goblins_rank_ab.sh`, `goblins_swing_lethal_ab.sh`, `goblins_skirk_rate_train.sh`, `goblins_tutor_states.py`. Keep `MTG_TUTOR_RANK_DUMP`,
  `MTG_TUTOR_FORCE_RANK` and `MTG_TUTOR_FORCE_CARD`: the `goblins_tutor_*` tools use them.
- **Verify** Goblins smoke, byte-identical.

### DecisionProviders_cpp_2-2. Resolve the Goblins tutor candidates once instead of rescanning the library
- **Theme** inefficiency. **Value** high. **Effort** S. **Play** byte-identical.
- **Evidence (READ)** The comment at 25715-25721 says this ranking runs "inside every plan apply that casts a tutor" and that its library
  scans were "eating wall-clock search budget". Only the final sort was fixed. Still there:
  - 24850-24879: strict dominance calls `lookup(an)`, a scan of the library by name, for every pair of candidates, and rebuilds both 14-value capability arrays per pair.
  - 25576-25580: `score_of` scans again for each name.
  - 25754-25795: `role_of` and `role_metric` scan again. `role_of` runs in two loops, and `role_metric` recomputes `value_of` for the current keeper at each comparison.
  - The search for the tutor in hand is written three times: 24715-24721, 24783-24789, 25489-25496. The last two compute the same mana value.
- **Change** Build one small array up front, `{name, definition, card, capabilities, value, role}`, with a single pass over the library, and find
  the tutor in hand once. Touches about 100 lines and removes about 50.
- **Risk** low. Keep the whiff entry (empty name, score 0) and the stable order.
- **Not measured** I did not profile it, so the size of the gain is unknown.

### DecisionProviders_cpp_2-3. The Shades folds compare 11 action fields by hand and ignore the rest
- **Theme** bug (possible), refactor. **Value** high. **Effort** S-M. **Play** may move Shades.
- **Evidence (READ)** Four plan folds each carry their own hash, action comparison and "blank the plan" helper:

| Fold | Hash | Compare | Blank |
|---|---|---|---|
| Max X | 29846 | 29862 | 29878 |
| Discard into X | 30015 | 30031 | 30048 |
| Ritual waste | 30188 | 30205 | 30222 |
| Single X drain | 30330 | 30346 | 30363 |

  - The four comparisons test only the fields below (30205 also tests `is_draw`): kind, card_name, hand_index, chosen_x, player_target, tutor_target,
    enchant_target, sac_source_id, sac_victim_id, ability_mode, phyrexian_life.
  - `Action` (`src/ai/TurnSolver.h:102`) has about 127 fields (COUNTED by regex) and already has a default `operator==` (`TurnSolver.h:1101`).
    `blank` clears the actions before the plans are compared, so nothing else checks the omitted fields.
  - One omitted field is `discard_name`. Shades uses self-discard choices (`OffersSelfDiscardName`, 29621). Two plans that differ only in the
    card discarded therefore count as equal, and one may be dropped. These folds are meant to be exact.
- **How much it matters (INFERRED)** Often nothing: the dropped plan's exact counterpart is normally in the list too. I have no failing game.
- **Change** One shared helper: copy the action, blank the fields the fold deliberately ignores, compare with `==`. A new field is then compared by
  default. Replaces about 150 lines with about 50. Derived fields such as `eval` may need blanking too, as `blank` already does for plans.
- **Risk** The exact comparison may admit more plans. That is the safe direction, but it costs time.
- **Verify** Count plans dropped before and after on Shades smoke (`MTG_AXIS_CENSUS` prints it). Any difference is a pair the old test wrongly merged, or a derived field to blank.

### DecisionProviders_cpp_2-4. Shades folds copy a whole plan for every comparison
- **Theme** inefficiency. **Value** medium. **Effort** S. **Play** byte-identical.
- **Evidence (READ)** Each `blank` does `Plan b = p;` and then `b.actions.clear()`, so it copies the full action list only to discard it.
  Call sites: 29909, 29914, 30105, 30114, 30287-30288, 30416-30417. The last two pairs copy both plans per candidate match.
- **Change** Compare the plans without their action lists: put the non-action fields in a sub-struct with its own `==`, or blank each plan once and keep it. Do it with finding 3.
- **Risk** low. **Not measured.**

### DecisionProviders_cpp_2-5. Remove nine old Treasure Hunt discard variants
- **Theme** dead-code. **Value** medium. **Effort** M. **Play** byte-identical at defaults.
- **Evidence (READ)** `ThDiscard` has ten rungs (16374-16397). The comment at 16349 says "ADOPTED: rung 9 is the default". The rest survive as
  `variant >= ThDiscard::X` tests at about 18 places between 16420 and 16919 (grep `ThDiscard::`), inside a 507-line function. Everything after the
  rung-9 path is there for rungs nobody ships.
- **Change** Delete the enum, `MTG_TH_DISCARD` and the lower branches, and shorten the ladder history. My estimate is 150-250 lines.
- **Risk** low. Remove or retire the test scripts that sweep it: `th_discard_sweep.sh`, `th_discard_power_ab.sh`, `le_pitch_power_ab.sh`, `th_mechanism_probe.sh`, `th_rung0_baseline_ab.sh`.
- **Same deck** `MTG_TH_LEGACY_SCRY` (16007) appears in one doc and no test or script. `MTG_TH_DISCARD_WIDTH` (16986) probably does nothing
  above 1, since `CleanupDiscardCandidates` cuts the list to one card at 16427 (INFERRED; I did not trace the caller).

### DecisionProviders_cpp_2-6. Hinata: delete the finished test arms, and settle the rest with the USER
- **Theme** dead-code. **Value** medium. **Effort** S for the first group. **Play** byte-identical at defaults.
- **Deletable: test arms with no pending decision (READ)** `MTG_HINATA_FIND_LATE` (20100), `MTG_HINATA_PAY_TIE` (20106), `MTG_HINATA_DORK_TIE` (20135).
  The comment calls the group "LEAVE-ONE-OUT DECOMPOSITION ARMS" from August. `FIND_LATE` appears nowhere else except the slot list.
  `test_hinata_cast_order.cpp` uses `DORK_TIE`. Their branches are in `HinataFullOrderRank` (20151).
- **Measured, but cast order is the USER's, so ask before deleting:** `GAMBLE_LATE` (+71 at depth 0), `SPASM_LATE` (+16), `PP_SEARCHED` ("measured worse"), `PP_STRICT`.
  Figures are from `docs/design/hinata-cast-order.md`.
- **Marked as awaiting the USER, not deletable:** `GAMBLE_PAST_DORK` (20542), `DORK_THEN_GAMBLE` (20466), `HOLD_NEEDS_HINATA` (21494).
- **Status not established:** `DORK_BEFORE_GAMBLE`, `RANGE`, `MANA_FLOAT_RANK`.
- **Also for the USER** `MTG_HINATA_ORDER_FULL` and `GAMBLE_SEARCHED` have shipped ON since 2026-10-15 "pending the USER" (20062, 20505). I did not find whether that was ever confirmed.

### DecisionProviders_cpp_2-7. Comments and docs that state the wrong default
- **Theme** docs. **Value** medium. **Effort** S. **Play** none.

| Where | It says | The code does |
|---|---|---|
| 15914 | `MTG_TH_KEEPFLOOR` "default OFF -> byte-identical" | ON unless set to 0 (15932) |
| 17187 | `MTG_NO_TH_HOLD_FOR_DIG` "presence-tested, so =0 also disables" | `EnvOn`: 0 leaves the hold on (17190) |
| 25589 | `MTG_GOBLIN_LORD_CLOSER` "default off pending its A/B" | ON through `TutorAxisResolveEnabled()` (25613); the same block says so at 25609 |
| 25066 | face value "100 ... adopted" | the next comment says 160 was trained, and 90 is shipped (25080-25090) |
| 26598 | `MTG_CG_ORCHARD_HOLD_EVAL` off | turned on by `heuristic_defaults.env` (already in `providers.md` 11) |
| `docs/design/hinata-cast-order.md`, table 0.5 | `ORDER_FULL` and `GAMBLE_SEARCHED` OFF | both ON (20066, 20524) |

- The Goblins ranking also reasons about a tutor window ("W=4", "W=6") that its own notes say was deleted on 2026-11-22; I counted 15 such comment lines. Finding 1 removes most of them.

### DecisionProviders_cpp_2-8. Two "TEMPORARY" fetch diagnostics read the environment on every call
- **Theme** inefficiency. **Value** medium. **Effort** S. **Play** byte-identical.
- **Evidence (READ)** `MTG_FETCHKEY` (28179) and `MTG_FETCHRANK` (28232) in `FiveColourProvider::FetchCandidates` call `EnvOn` directly, not through a
  cached static. Both are commented "TEMPORARY". Outside this file only docs mention them.
- A script found no other uncached `EnvOn` or `EnvInt` in the range, apart from one inside the Goblins dump. (`MTG_NO_DRAGONSTORM_GOFF`, 21908, is a file-level constant, so it is read once.)
- **Change** Delete the two diagnostics (roughly 50 lines).
- **Risk** none to play.

### DecisionProviders_cpp_2-9. Split the Goblins tutor ranking
- **Theme** refactor. **Value** medium. **Effort** M, after findings 1 and 2. **Play** byte-identical.
- **Evidence (READ)** One function holds many lambdas that share its local variables, so no part can be read or tested alone.
- **Change** The existing section comments give the seams:
  1. Board, hand and mana inputs (24506-24808) into a `GoblinTutorInputs` struct.
  2. Strict dominance (24810-24886).
  3. Card value, enabler credit and deploy discount (24888-25471).
  4. This-turn and next-turn kill projections (25473-25697).
  5. Role cut (25728-25829).
  6. Diagnostics (25836-25929) into their own function.
- **Benefit** Each part can be unit tested on a struct. The kill projections share the "each opponent" burn formula, now written five times (24837, 24897, 25093, 25537, 25685).

### DecisionProviders_cpp_2-10. Thirteen flags are mentioned nowhere outside this file
- **Theme** dead-code. **Value** medium. **Effort** S. **Play** byte-identical at defaults.
- **Evidence (COUNTED)** Whole-snapshot search, excluding `references/`, compressed files and other mentions in this file:
  `MTG_FORCED_EARLY_LAND_TURNS` (19833), `MTG_HINATA_SRC_TIEBREAK` (20915), `MTG_GOBLIN_SAC_HASTE_MODE` (23724), `MTG_GOBLIN_SKIRK_FODDER` (24704),
  `MTG_GOBLIN_SKIRK_SELFSAC` (24731), `MTG_GOBLIN_PILEDRIVER_PER` (24972), `MTG_GOBLIN_LACKEY_REPEAT_PCT` (25238), `MTG_GOBLIN_SKIRK_FETCH_FODDER` (25338),
  `MTG_GOBLIN_DISC_STEP` (25463), `MTG_GOBLIN_DUP_HAND` (25575), `MTG_GOBLIN_ROLE_CUT` (25751), `MTG_TUTOR_RANK_DUMP_MAX` (25848), `MTG_NO_5C_HOLD_DORK` (26885).
- **Change** Fix each at its shipped value and drop the read. For `SAC_HASTE_MODE`, keep mode 2 and delete modes 0 and 1 (23719-23729).
- **Caution** This removes the switch, not the behaviour. I read the Goblins entries, but not the code around 19833, 20915 and 26885.

### DecisionProviders_cpp_2-11. Old off-switches and hand-written flag reads
- **Theme** style. **Value** low. **Effort** S. **Play** byte-identical at defaults.
- **Evidence** Nine flags are named in the negative: `MTG_NO_LE_HOLD_LETHAL` (17152), `NO_TH_HOLD_FOR_DIG` (17190), `NO_CASCADE_LETHAL` (17292), `NO_PHASE_CLASSIFY` (20265),
  `NO_HINATA_HOLD_DORK` (21479), `NO_HINATA_HOLD_CRACKLE` (21507), `NO_DRAGONSTORM_GOFF` (21908), `NO_GOBLIN_SAC_2ND` (23717), `NO_GOBLIN_ECHO` (23779). `NO_5C_HOLD_DORK` (finding 10) makes ten.
  None appears in a test or script (COUNTED).
- Two on/off flags use raw `getenv` instead of `EnvOn`: `MTG_TH_STRICT_FLOOD` (15901) and `MTG_TH_KEEPFLOOR` (15932). An empty value and 0 behave the same as with `EnvOn`, so this is consistency only.
- **Change** Delete the switches whose behaviour is settled; convert the two reads. `NO_PHASE_CLASSIFY` is also read in `TurnSolver.cpp`, so treat it separately.

### DecisionProviders_cpp_2-12. Two copies of the Treasure Hunt mana-pool scan
- **Theme** refactor. **Value** low. **Effort** S. **Play** byte-identical.
- **Evidence (READ)** 17064-17073 and 17205-17214 are the same loop. The first says it "mirrors TurnSolver::BuildPool", so there is a third version to keep in step.
- **Change** One helper, or `AvailableManaPool(s)`, which Goblins uses at 24735, if a check shows it gives the same pool. About 10 lines.

## Not deletable: marked as waiting on the USER
`MTG_VAMP_FREE_DISCARD_V2` and `_DEAD` (28298), `MTG_SHADES_WIPE_NEVER` (29690), `MTG_FIVECOLOUR_TRIOME_BESIDE` (27643). `MTG_VAMP_DRAFT_ORDERS` ships ON but is marked
"PENDING USER REVIEW" (28260). I did not check whether any has since been answered.

## Healthy
- No function without a caller; little copy-paste between decks.
- Flag reads are nearly all cached and use `EnvOn`.
- Card-name comparisons: 77 literals (COUNTED), 53 of them between lines 26500 and 27500. I did not check whether any is on a hot path.

## Coverage
- **Outlined by script:** every function in the range (name, size). Caller counts were checked only for rarely used names. Every flag was counted across the snapshot.
- **Read closely:** Goblins `TutorCandidates` (24500-25931).
- **Read in part:** Treasure Hunt flags, discard ladder and retrace; Hinata order levers; Vampires flag block; Shades max-X, discard-into-X and single-X folds.
- **Not read (names and sizes only):** the bodies of the bucket-discard functions for Auras, Knights, Slivers, Soldiers, Burn, Dragonstorm, Breaching Dragonstorm, Goblins, Creature Giving,
  Five Colour and Vampires; the Burn volley levers; Storage Lands; Spirits; Walls; most of Five Colour's fetch logic. The bucket-discard functions total over 3,000 lines and deserve a separate pass for a shared skeleton. My
  duplicate check finds only identical text, so it would miss one.
- **Slip:** I briefly created a scratch folder, `out/.dp2tmp`, against the "report file only" limit, and removed it. Nothing else was written.
