# TurnSolver.cpp 116301-130837: sub-decision axes, plan-list folds, land enumeration

All lines are `src/ai/TurnSolver.cpp` in the review2 snapshot unless another file is named. Nothing was built or run.
READ = seen in the code. COUNTED = grep or script over the range. INFERRED = my reasoning, not reproduced.
"Moves play" means it needs an A/B and accepted ground truth; "identical" means digests should not change.

## What is in the range

14,537 lines, of which 3,379 are whole-line comments.

| Lines | What | Size |
|---|---|---|
| 116301-117246 | small helpers for the axes: state-pin ranks, echo, legend keep, fan charge, Etbc twins, land-search pins | 950 |
| **117247-127044** | **`AppendSubdecisionAxes`: one function, about 60 top-level blocks, one per searched choice** | **9,798** |
| 127045-127560 | idle-pass, soulbond, miracle, held-fetch and mill-fetch appenders | 515 |
| 127558-127770 | provider plan-list filter (eager and lazy), identity fold, cast dominance, `EnumerateM2PlansBody` | 210 |
| 127772-128084 | `PlanDomKey` / `PlanDomCensus` (diagnostic) | 312 |
| 128085-128633 | lazy-layout helpers, plan dump, `bpshapes` diagnostic | 550 |
| 128634-129130 | `CastDominanceFold` (265), `EnumeratePlansWithLandUncached` (157) | 500 |
| 129131- | `EnumeratePlansWithLandUncachedBody` (continues past the range) | 1,700+ |

`AppendSubdecisionAxes` has grown from the 9,692 lines the first review recorded (search.md 7) to 9,798. COUNTED inside it
(comment lines excluded): 93 local plan vectors, 127 `make_move_iterator`, 84 `extra.push_back(std::move(v))`, 78
`HumanPlayActive()`, 75 loops over permanents, 102 `LookupCached`, 59 `ResolveProvider(state)`.

---

## TurnSolver_cpp_9-1. Worldfire payment branches: seven engine blocks that branch the search on mana (refactor, high)

- **Evidence (READ).** Lines 117298-117747 (450 lines) hold seven blocks. Each opens with the same gate, ending in
  `std::strcmp(ResolveProvider(state).Name(), "Worldfire") == 0` (117306, 117341, 117401, 117440, 117474, 117582, 117627).
  Each matches exact card names, exact source counts and exact plan shapes, for example
  `ready_sources == 4 && bloom && mistrise && needle && skerries == 1 && !vents && visible_feat` (117533), then clones the
  plan with `tapmode_choice` = 2 to 8. That value only says which source pays: "Mode 2 banks Vents's {U} before the draw"
  (117298). The consumers are at 88239-88247 and `ManaOracle.cpp:5494, 5503`.
- **COUNTED.** 21 `Wf...On` / `MTG_WF_*` names are used in these blocks; `src/` reads 78 distinct `MTG_WF_*` flags. The
  gates sampled here default ON, and many are described as "removes this sibling".
- **Why it matters.** The USER rule of 2026-12-16 is "we should not be branching on mana. Handling any complexity this brings
  is the mana solver's job." The one block I dated (`MTG_WF_BLOOM_RED_BANK`) landed 2026-12-01, before that rule. The blocks
  also put deck logic in the engine, outside the DecisionProvider, and several conditions fit one board so closely that they
  probably came from single games.
- **Change.** (a) State the need as payment input: colours to keep for the visible later spells, which is the rule's own
  example (keep blue for Reality Spasm). (b) With that in, drop the blocks one by one and check the games each was added
  for. (c) Until then, move all seven unchanged behind one provider hook, `AppendPaymentSiblings(state, plans)`.
- **Size.** About 450 lines here, plus the flag readers around 43724-43923 and the appliers. **Play:** (c) identical;
  (a)+(b) moves Worldfire only. **Risk:** (c) low; (b) some Worldfire games will get slower unless the payer covers them.
  **Effort:** (c) S, (a)+(b) L.
- **Conflict to know about.** These siblings were adopted as measured gains, so removing them is a play decision for the USER.

## TurnSolver_cpp_9-2. The Ring fan multiplies every plan by about the size of all zones, often when no loot can happen (inefficiency, high)

- **Evidence (READ).** 126947-126967. When `ring_live`, every plan becomes `width` copies with `discard_choice = rank`, where
  `width = hand + library + graveyard + exile + 1`. The consumer clamps the rank to the hand:
  `legal[min(scripted_discard_choice, legal.size() - 1)]` (`src/core/Ring.h:176`). With a 45-card library that is roughly
  55-60 copies of each plan for at most about 8 distinct answers.
- **It also fires too early.** `ring_live` is set if ANY plan casts a card with `etb_ring_tempts > 0`. One temptation raises
  `ring_level` by one (`Ring.h:18`) and the attack loot needs level 2 (`SpellEffects.h:31855`). So at level 0, one temptation
  cannot turn the loot on, yet the whole list is multiplied, including plans that do not cast it.
- **The duplicates are not cheap.** `discard_choice` is a pending state pin that goes into the post-apply key (140157), so on
  my reading two clamped ranks stay distinct until combat spends the pin (INFERRED). The fan charges no budget, and the
  lazy list is materialised first.
- **It overwrites a pin.** The cleanup-discard axis (118997) writes the same field; its variants would become exact duplicates.
- **Reach.** Only Fiery Inscription has the parameter in `cards.json`; the one decklist I found with it is Cantrips.
- **Change.** Per plan, fan only if `ring_level` + temptations in the plan (+1 if it opens a breakpoint) >= 2. Bound the width
  by the largest hand the plan can have at the attack, or read the real offer with a probe as the neighbouring fans do.
- **Play:** may move Cantrips: budget is freed, and an unspent rank is also read at cleanup today. **Lines:** about 15.
  **Risk:** low if the width stays an upper bound. **Effort:** S. **Verify:** `MTG_AXIS_TRACE` list sizes before and after, then an A/B.

## TurnSolver_cpp_9-3. Two materialise calls skip the index remap, so later stamps can land on the wrong plan (bug, latent, medium)

- **Evidence (READ).** `axes_materialize` (117898-117905) exists because `putback_based` and `dig_twinned` store indices into
  the compact list. It remaps both, materialises, then clears `plan_tr`. Its comment says a base would otherwise "be stamped
  at the wrong position". Two later blocks call `PbLazyMaterialize(all, *pb_lazy)` directly: **123357** (graveyard package
  tutor) and **123525** (extort). By then both lists may be filled (120589, 122793). The stamps are applied at 126068-126073
  as `all[t.first].putback_group` and `all[t.first].dig_choice = 2`.
- **Effect.** If a fan block sits before a recorded index, the wrong plan is marked `dig_choice = 2` and the real base is not.
- **Reach (INFERRED).** It needs a package or extort card together with a put-back or searched-dig source. I know of no shipped
  deck with that mix, so treat it as latent. `plan_tr` is also left stale, but its last read (122977) is before both calls.
- **Change.** Call `axes_materialize(__LINE__)` at both sites and at 117945. While there, drop the redundant
  `pb_lazy != nullptr && pb_lazy->active` guards round the other calls: the lambda already returns when inactive.
- **Lines:** about 15. **Play:** identical on decks without the mix. **Risk:** very low. **Effort:** S.

## TurnSolver_cpp_9-4. The "base plans only" test is written out by hand about 37 times, and the copies differ (refactor, high)

- **Evidence (COUNTED).** From 118900 to the end of the function, 37 conditions start from `p.scry_choice >= 0 || ...` and list
  4 to about 24 pin fields. The same idea exists centrally as `PlanIsAxisVariantExceptOrder` (37302) and
  `PlanHasCombatPin`, and the newer axes use those (124216, 124375, 124512, 125594).
- **Repeated copies:**
  - the 20+ field list: 121857, 121974, 122092, 122259, 122462, 122755 (7-11 matching statements per pair)
  - the combat list: 119547, 119628, 119802, 119895, 120058, 120263
  - the 13-field list: 120890, 120949, 121220
  - several are written twice within one axis, once for the lazy barrier and once for the loop: 118965/118973, 119002/119010,
    120498/120534, 121539/121545, 121768/121777, 122591/122602. Those pairs must stay equal for the lazy list to be exact.
- **They already disagree.** The Cipher axis (120157) omits `etbdig`, `lackey`, `vial`, `fling` and `tectonic`, which its
  neighbours at 120058 and 120263 list. The combat axes omit `tutor_choice`; the later turn-boundary axes include it. Each
  omission silently makes a cross product of two axes. The code does not say which are intended.
- **Change.** Add `uint64_t PlanPinMask(const Plan&)`, one bit per pin, and one named constant per axis
  (`kSkipForVial = kScry | kBp | ...`). Use the same constant in the barrier and in the loop. First pass: copy today's lists
  exactly. Second pass: review the differences.
- **Lines:** removes about 150-200. **Play:** first pass identical; closing a difference moves play. **Risk:** low with a
  unit test that compares old and new predicates. **Effort:** M.

## TurnSolver_cpp_9-5. Eight copies of the "apply, read the offer, expand" loop (refactor, high)

- **Evidence (READ).** The same algorithm appears at: Incinerator 126095-126127, reflection main 126180-126273, reflection combat
  126423-126520, dredge 126675-126701, Keranos 126729-126762, Loam 126782-126824, Counter Harvest 126845-126884, Ring-bearer
  126900-126940. Each one materialises the list, reverses it into a work stack, pops a plan, copies the state, pauses the
  log, opens a hand-written probe scope, calls `ApplyPlanDirect`, then keeps the plan or pushes one clone per answer in
  reverse order.
- **Near-identical pairs (COUNTED by script).** 126191-126207 = 126436-126452 (13 statements), 126178-126188 = 126421-126431 (9),
  126256-126267 = 126503-126514 (8), 126870-126883 = 126927-126940 (10), 126789-126797 = 126856-126864 (7).
- Loam, Harvest and Ring-bearer differ only in marker string, "none" value and probe globals. The Ring-bearer block still
  calls its flag `has_harvest` (126890).
- **Change.** `ExpandByOffer(all, may_offer, probe, apply_answer, on_no_offer)` plus one `ProbeScope<T>` that saves and restores
  a pointer and an int. Move Loam, Harvest, Ring-bearer, Keranos and dredge first. Share `run_probe` and the killer search
  between the two reflection fans second; those carry extra rules (poll, cycle fold, killer).
- **Lines:** removes about 250-300. **Play:** identical if clone order is kept. **Risk:** low to medium. **Effort:** M.

## TurnSolver_cpp_9-6. Six of those fans apply a whole plan per probe without charging or polling (inefficiency, medium)

- **Evidence (READ).** The comment at 116900-116917 says why the reflection fans needed it: an uncharged fan "cannot be seen by
  the budget and never read the per-game stop flag", and one ran 21.7 minutes to 8 GB. `RfxFanChargeProbe` and
  `RfxFanShouldStop` were added for the two reflection fans only (126199, 126223, 126444, 126469). The Incinerator, dredge,
  Keranos, Loam, Harvest and Ring-bearer loops, and the attack-hold loop (126324-126350), make the same `ApplyPlanDirect`
  probe with neither call in the block. I did not check whether something inside `ApplyPlanDirect` charges for them.
- **Change.** Put the charge and the poll in the shared helper of item 5, so every fan gets them. Adding only the stop poll
  first is the smaller step.
- **Play:** the game-stop poll alone is identical unless a stop fires; the charge moves budgeted play on decks with those cards.
  **Risk:** medium for the charge. **Effort:** S after item 5.

## TurnSolver_cpp_9-7. The legacy name-bound tutor axis can go (dead-code, high)

- **Evidence (READ).** `TutorAxisResolveMode()` returns `MTG_TUTOR_AXIS_RESOLVE`, "DEFAULT ON (adopted 2026-08-05); =0 restores
  the legacy name-bound axis" (`EngineFlags.h:2887`). The other side is the `else if` at **118479-118635**. Three flags are
  read only inside it: `MTG_TUTOR_AXIS_POSTLAND` (118533, recorded as "measurably WORSE", 0 better / 18 worse),
  `MTG_TUTOR_AXIS_REBASE` (118547) and `MTG_TUTOR_PREFIX_STATS` (118488).
- **COUNTED.** No use of any `MTG_TUTOR_AXIS*` name in `test/`, `scripts/` or `tools/`. The verdicts are kept in
  `goblins-enabler-worse-games.md` and `goblins-tutor-handoff.md`.
- **Change.** Delete the branch, make the `if` unconditional, then retire the reader, its use at 53046 and the provider branches
  that mention it (`DecisionProviders.cpp:25411, 25717`; read those first).
- **Lines:** about 160 here, more outside. **Play:** identical at the default. **Risk:** low. **Effort:** S here, M in all.
- `PlanContext.h:24` refers to POSTLAND, so check whether `land_done` still has another writer.

## TurnSolver_cpp_9-8. Delete the plan-dominance census; it charges every new `Plan` field a manual step (dead-code, high)

- **Evidence (READ).** `PlanDomKey` and `PlanDomCensus`, 127772-128084 (312 lines), run only under `MTG_PLANDOM_CENSUS` (default
  OFF; nothing in `test/`, `scripts/` or `tools/`). A `static_assert(sizeof(Plan) == 896)` (127876) stops the build whenever
  `Plan` changes size, with the message "add the new field to PlanDomCensus's Xaxes key". So every new axis must update a
  census nobody runs, and the comments show repeated bumps (816, 848, 888, 896).
- The question it answered (Snow, "skip candidates that play strictly less") is recorded in
  `docs/design/snow-intractable-games.md:1048` onward, with its corrected numbers.
- **Change.** Delete both functions, the assert, the call and `MTG_PLANDOM_CAP`. If the assert is also wanted as a reminder for
  the dedup keys, move it beside those keys with a message that says so.
- **Lines:** about 315. **Play:** identical. **Risk:** very low; confirm the Snow document needs no further census. **Effort:** S.

## TurnSolver_cpp_9-9. Settled or unused levers in the range (dead-code, medium)

COUNTED over the whole snapshot (`src`, `test`, `scripts`, `tools`, `docs`). All are single-side deletions at today's default,
so play is identical. None of these names appears in `test/`, `scripts/` or `tools/`.

| Flag | Line | State | Delete |
|---|---|---|---|
| `MTG_FORCED_EARLY_LAND` | 129672 | OFF; comment says "the hook is WITHDRAWN", +1.87% rollouts, worse | block, base hook (`DecisionProvider.h:3429`), Goblins override (`DecisionProviders.cpp:19816`) |
| `MTG_LAND_FAN_CAP` | 129690 | 0; a width cap for a finished FiveColour sweep | about 15 lines; against the no-widths ruling if ever used |
| `MTG_FETCH_FAN_CAP` | 130067, 130086, 130203 | 0; the same cap read by three separate statics | three copies |
| `MTG_LEGACY_BLOODSUN_CTT_OPP_WIDTH` | 121279 | second switch for what `MTG_BLOODSUN_CTT_OPP_WIDTH=0` already does | one term; no document mentions it |
| `MTG_LEGACY_KAROO_SELFBOUNCE` | 129465, 129476 | OFF; "restores the old enumeration" | flag only; no document mentions it |
| `MTG_LEGACY_MILL_FETCH_TIMING` | 127466 | OFF; "restores both timing choices" | flag only; no document mentions it |
| `MTG_COLOR_BLIND_TIEBREAK` | 130527, 130651 | OFF; old rule, "all flat on TH" (`clairvoyant-reference-shortfalls.md:449`) | flag and early return |

Keep, or ask first:
- `MTG_NO_DEVELOP_TIEBREAK` (130659): the same document records one reference game that is a turn faster with it set.
- `MTG_BRUNA_GATHER_FULL` (119469) and `MTG_AURA_SWAP_BRANCH` (119510): the full-branching controls that justify Bruna's pruned
  menus (`analysis-Bruna.md:98-102`). They are test oracles, not rejected experiments.
- `MTG_LHC_MARTYR_THREE_NO_EARLY` (118077): OFF, part of a drafted order (`lifegainheliodcombo-order-and-discard-proposal.md:368`).
  Trace the USER's answer before touching it.
- **Lines:** about 80. **Risk:** low. **Effort:** S.

## TurnSolver_cpp_9-10. The 27-variant product caps refuse lines at any budget (bug against a project rule, medium)

- **Evidence (READ).** The same loop, `while (fit < n_ord && combos * width <= cap)`, sits at 119370 (Tectonic), 119907 (attack
  choose-one), 120083 (combat dig), 120289 (proliferate) and 121707 (Lackey), each with its own constant 27. Ordinals past
  the cap take the provider's front. The attack-hold fan stops at four creatures in battlefield order (126338), and
  `kEchoAxisMaxNewPerPlan = 4` (116561) is similar.
- The comments call these "a disclosed representation limit", and some say no current list reaches them (119349, 116559). But
  the cap is read at every budget, so a line past it is unfindable at `--budget-ms 0`. The 2026-10-06 rule forbids that, and
  the USER has since asked for no widths.
- The look-top and land-search caps (125648, 117122) differ: past the cap they fall back to a one-at-a-time fan.
- **Change.** One helper, `EmitOrdinalProduct(widths, emit)`. Past 27, admit the rest only while the decision budget is not
  exhausted, as `MTG_GY_PKG_WAVE` already does at 123370: nothing is refused at an unlimited budget.
- **Lines:** five loops become one, about 60 fewer. **Play:** identical where no cap is reached; may move play otherwise.
  **Risk:** list size on boards with many copies, hence the staging. **Effort:** M. **Verify:** first count how often `fit < n_ord`.

## TurnSolver_cpp_9-11. Split `AppendSubdecisionAxes` by axis, with one shared context (refactor, high)

- **Evidence.** 9,798 lines and about 60 blocks. Most follow one shape: gate, scan the board for a source, lazy barrier, loop over
  base plans, clone with one pin set, append. The state they share is small: `all`, `pb_lazy`, `plan_tr`, `putback_based`,
  `dig_twinned`, and the flags `cont_axes_only`, `idle_pass`, `is_pre_combat`.
- **Change.** Put that state in a `struct AxisCtx` with members `Traits(i)`, `Materialize()`, `TutorBarrier(pred)` and
  `Append(extra)`. Make each block a static function `AxisVial(AxisCtx&)` and so on. The parent becomes an ordered list of
  calls, which also documents the order. Order matters: later axes filter on earlier pins.
- **Suggested files, in this order:** (1) the tail fans of item 5; (2) combat pins 119037-120325; (3) turn-boundary pins (saga,
  grace, demon, Emeria: 121817-122530); (4) put-back, ponder and dig; (5) tutor and land search. The land-search block alone is
  about 835 lines (124629-125465) and the extort block about 540 (123496-124033).
- This is a finer cut of seam 3 in search.md item 7, and it can be done inside the file first.
- **Lines:** moves about 9,000. **Play:** identical. **Risk:** mechanical, but it conflicts with every branch adding an axis.
  **Effort:** L, one group per landing. Do items 3, 4 and 5 first; they shrink it.

## TurnSolver_cpp_9-12. Scans every deck pays for a few decks' cards (inefficiency, medium)

- **Evidence (READ).** Some axes are gated by a deck constant (`deck_has_attack_attach`, `deck_has_dredge`, ...). These are not,
  and run on every top-level list for every deck:
  - Bruna and Aura swap, 119449-119507: scans battlefield and hand twice each
  - Loam 126774-126780, Harvest 126833-126842, Ring-bearer 126888-126897: three separate passes over all plans and actions,
    looking for a marker name. The Loam and Ring-bearer passes compare against a `const char*`, which `NameRegistry.h:71` does as
    a string compare rather than the pointer compare two interned names get. The Loam pass also only breaks its inner loop.
  - Ring loot 126947-126955: another pass over all plans
  - graveyard package 123346-123355 and extort 123513-123522: two more passes over all plans, with a card lookup per match
- `plan_traits` (117850) already computes per-plan facts once; these passes predate it or ignore it.
- **Change.** Add deck constants for Bruna / Aura swap, Loam, Harvest and Ring, as the neighbours have. Or add bits to
  `plan_traits` and OR them into one list-wide mask. Hold the markers as static `InternedName`s.
- **Lines:** about 60. **Play:** identical. **Benefit:** INFERRED small per list but paid at every node; profile before
  claiming a figure. **Risk:** low, provided the deck constant also covers sideboard and tutored cards. **Effort:** S.

## TurnSolver_cpp_9-13. Clones are built twice and grown without a reserve (inefficiency, medium)

- **Evidence.** COUNTED: 84 sites copy a plan into a local, move it into `extra`, then move `extra` into `all`; one
  `extra`/`twins` vector in the function reserves. A `Plan` is 896 bytes (127775) plus its actions. The resolve-mode tutor axis
  (118460-118475) already shows the better form: count first, reserve once, then `push_back(all[i])` and set the pin in place.
- **Change.** `AxisCtx::Clone(i)`, which appends to `all` and returns a reference. Where the count is known (`bases * (w - 1)`)
  reserve it; keep geometric growth as 118463 does. Loops that use `for (const Plan& p : all)` must become index loops first.
- **Play:** identical if order is kept. **Risk:** dangling references if a range loop is missed. **Effort:** M; cheap during
  item 11. No timing evidence was collected. Capacity affects memory accounting, so compare peak RSS.

## TurnSolver_cpp_9-14. Diagnostics take about 700 lines of hot-path source (dead-code, medium)

COUNTED as default OFF with no user in `test/`, `scripts/` or `tools/`:

| Diagnostic | Lines | Size | Mentioned in docs |
|---|---|---|---|
| `MTG_PLANDOM_CENSUS` | 127772-128084 | 312 | yes (item 8) |
| `MTG_BP_WAVE_SHAPES` | 128502-128633 | 130 | no; Maze's End investigation, 2026-11-19; callers 151783, 151856 |
| `MTG_AXIS_TRACE`, `_DUMP` | 116391-116440 | 50 | yes, several; keep |
| `MTG_VAMP_PLAN_DUMP`, `_N` | 129093-129126, 128483-128502 | 55 | `vampires-search-cost.md` |
| `MTG_AXIS_CENSUS` | 117263-117297 | 35 | `analysis-Shades.md` |
| `MTG_ECHO_AXIS_STATS`, `MTG_DOTH_AXIS_STATS` | 116680-116732 | 52 | yes |
| `MTG_SB_MAIN1_STATS` | 128951-128971 | 21 | no |
| `MTG_CAST_DOM_STATS` | 128665-128681 | 17 | no |
| `MTG_CTT_DUMP`, `MTG_PB_EXACT_WIDTH_STATS`, `_DEBUG` | 121177, 120572, 120593 | small | no |

- **Change.** Delete the ones no document uses, starting with `MTG_BP_WAVE_SHAPES`. Keep one general dump: `MTG_AXIS_TRACE` and
  `MTG_VAMP_PLAN_DUMP` print much the same list, and the second is not specific to Vampires despite its name.
- **Play:** identical. **Risk:** very low. **Effort:** S.

## TurnSolver_cpp_9-15. Smaller items (style / dead-code, low)

1. **`LegendLandOnlyEntryRouteParams` (116770) has no caller.** COUNTED: its only other mention is the comment at 116742. Its four
   terms are repeated in `LegendEntryRouteParams` (116765). Either call it there or delete it.
2. **`LegendAnyEntryRouteParams` (116783)** keeps the term `0 > q.land_search_to_hand`, true only for a negative parameter. The
   comment explains it as left over from evaluating a cleared copy. COUNTED: `cards.json` sets it twice, both to 1, so the term is always false. Drop it; the function
   is then just `LegendNonLandEntryRouteTerms`.
3. **The admit-and-compact loop** is written out four times (127620, 127689, 127711, 129089), with a variant at 118847. One
   `CompactByMask(all, admit)`. About 15 lines.
4. **Deck tests by name string:** eight `strcmp(...Name(), ...)` in the range, seven Worldfire and one Blood Sun (121282). The
   Blood Sun one should be a provider method, for example `UlamogTargetsOpponentOnly()`.
5. **Card lookup by name:** the Fling axis looks up "Surtland Flinger" to read one parameter (119151), although it already
   scanned for a permanent or hand card with `attack_sac_fling`. Keep that definition instead; a second such card would today
   use the Flinger's subtype.
6. **`any_attacker` (120125)** and similar source scans repeat the same battlefield loop in the attack-reanimate, choose-one, dig,
   Cipher and proliferate axes. One `AttackerFacts` built once per call would serve all five.

---

## Checked and healthy

- The lazy clone layout is carefully documented, and most later axes use its barrier correctly. Item 3 is the exception.
- `EnumerateM2PlansBody` and the no-drop path of `EnumeratePlansWithLandUncachedBody` run the fold, breakpoint and axis steps in
  the same order. The lazy and eager plan-list filters read as equivalent.
- The Vial axis emits a duplicate of the base on purpose, and its comment says so.
- I found no `Solve` call or engine-side front pick in the parts I read. The attack-hold fan offers the natural attack first.
- The default-ON flags with a stated reason (`MTG_PB_LAZY_*`, `MTG_EXTORT_*`, `MTG_GY_PKG_WAVE`) look recent; leave them for now.

## Suggested order

3, 8, 7, 9 and 14 (deletions and one safe fix), then 2, then 4 and 5, then 6 and 10, then 11 to 13. Item 1 belongs with the
payment project.

## Coverage

- **Read closely (code, most comments skipped):** 116341-116930, 117247-120145, 126074-127043, 127558-127770, 128973-129200.
- **Partly read, by targeted extract:** 116301-116340, 120485-120590, 121196-121282, 122750-122793, 123340-123526, 127458-127468,
  127772-127887, 128500-128632, and the flag sites in 129463-130660.
- **Only outlined or grepped:** 116931-117246 (Etbc twins, land-search readers); 120145-126073 apart from the extracts above
  (ponder, landfall, Lackey, sagas, Karoo bounce, extort, land search, look-top, prophets); 127045-127550; 128085-128500;
  `CastDominanceFold` 128682-128947; most of 129200-130837.
- Whole-range evidence there comes from counts and a repeated-block script (six or more identical statements).
- No speed figure here was measured.
