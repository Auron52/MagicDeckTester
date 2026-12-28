# DecisionProviders.cpp, lines 54055-61035: the second half of what the first review did not read

Read-only review of the snapshot. Nothing was built or run. Line numbers are `src/ai/DecisionProviders.cpp` unless another file is named.
READ = read in the code or docs. COUNTED = grep. INFERRED = reasoning, not reproduced by a run.

**In short.** The Eldrazi route code is careful and mostly sound. The worthwhile items are:
- One card with no discard rule (item 1, your decision).
- Several places where the Eldrazi route gives up on a line it could play (items 2, 3, 6, 7).
- One out-of-date lethal formula for Stompy (item 4).
- Three cheap savings on a function its own comments call "millions of times" per game (item 5).
- One pair of near-identical 40-line loops (item 9).

Items are numbered by value and grouped by theme, so the numbers are not in reading order. I repeat nothing from the first review except where I add a site or a correction.

---

## Bugs and lost lines

### DecisionProviders_cpp_4y-1. World War Hulk has no bucket in the Stompy discard rule, so it is kept above almost everything
- **Theme / value:** bug / high (needs your ruling on where it belongs)
- **Evidence (READ):** the hand census at 54114-54128 sorts each card into dorks, Turntimber, Call, tutor, Natural Order, Guile, mana or creature. World War Hulk is a
  Saga (an enchantment) with none of those parameters, so it lands in no list. Only the safety sweep at 54376 names it, after every kept mana card, the kept enabler,
  the kept threats and Turntimber. Only the last Craterhoof is shed later.
- **Effect:** a hand with two Hulks sheds the four mana cards, the Call and both threats before either Hulk. The deck plays two (COUNTED in the shipped list).
- **Cause:** the rule dates from 2026-08-21. Hulk came with a later list. The cast order was extended for it (`kStompyHulkEarly` / `Late`), the discard rule was not.
  I found no note on Hulk's discard place in `docs/design/analysis-Stompy Surprise.md` or `stompy-order-2026-10-14.md`. The keep table groups Hulk with Call of the Wild (that doc, line 1429).
- **Change:** ask the USER. My suggestion: put it in the enabler bucket. Its rank could follow `StompyHulkLateByHand`: high with a Craterhoof or Ghalta in hand, otherwise below Natural Order.
  Also make the sweep detectable: a unit test that every card of the shipped list falls in a named bucket. That would catch the next new card.
- **Size:** about 8 lines plus a test. **Play:** changes Stompy, mostly in rollouts. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_4y-2. The route's DEVELOP step gives up if the dearest creature in hand cannot be cast
- **Theme / value:** bug / medium
- **Evidence (READ):** `Develop` (59623-59658) picks the highest-mana-value creature in hand with no check that the board can make its colours. It then blinks until the
  float pays for that card. If a colour is missing, that never happens: the stall count passes 40 and the loop ends with `casts == 0`. The function returns false,
  so the route's answer is "no finisher route". A cheaper creature that was castable is never tried. The comment above says "the most expensive **castable** creature".
- **Example:** a second Peregrine Drake ({4}{U}) and an Emiel ({2}{W}{W}) in hand, on a board that makes white but no blue. The route waits for the Drake and never casts Emiel.
- **Change:** choose the dearest creature whose coloured pips all pass `CanMakeColor`. If it still stalls, drop it from the candidates and try the next.
- **Keep in step:** `PregateRefuses` already uses the cheapest payable creature, so it stays a safe bound.
- **Size:** about 8 lines. **Play:** may change Eldrazi play, only by adding a develop line. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_4y-3. A failed creature cast in the route leaves its lands tapped
- **Theme / value:** bug / medium-low
- **Evidence (READ):** the "ROLLBACK DOCTRINE" at 58449-58456 says every primitive "either completes or leaves the state exactly as it found it", and tells how a violation once
  lost a turn. `Blink` obeys: its undo is taken at 58786, before the tap-ahead. `CastCreature` does not: it taps ahead at 58830 and takes the undo at 58833.
  The comment at 58349 records the gap ("stays un-undone on failure, exactly as before").
- **Effect:** in deploy step 3 (59468-59517) a failed untapper leaves lands tapped for *that* card's colours. The next candidate, the reducer and the outlet inherit a float of the
  wrong colours. The total is unchanged, so `AvailableTotal` does not notice.
- **Change:** take the `TapUndo` before the tap-ahead, as `Blink` does.
- **Size:** 2 lines moved, 2 comments corrected. **Play:** may change Eldrazi play. **Risk:** low; compare wins on the `edf` and `edf2hg` rows. **Effort:** S.

### DecisionProviders_cpp_4y-4. Stompy's "extra lethal" still uses the pump formula that was corrected elsewhere
- **Theme / value:** bug / medium
- **Evidence (READ):** `StompyProvider::ExtraLethalDamage` adds `n*n + n + 5` (54756), where `n` counts every creature on the battlefield plus every creature being cast.
  Its comments (54719, 54748) say this is the same formula as `TutorCandidates`. It no longer is: that function was corrected on 2026-08-26 to
  `atk_sum + atk_n*(n_cre+1) + 5 + (n_cre+1)` (54490), with a note (54483-54489) that the old form both undercounts X by one and credits pump to creatures that cannot attack.
- **Two errors in opposite directions:**
  - With `n` attackers ready it is too low by `n + 1`. A real kill is missed.
  - Creatures cast this turn cannot attack, yet each gets the full pump. With 4 creatures of which 2 are new, it claims 25 where the true extra is 20. The comment calls undercounting "the safe direction"; this overcounts.
- **Reach:** the value is added to the projected attack of every scored set of casts (`TurnSolver.cpp:76256`), which sets the "wins this turn" flag.
- **Change:** one helper used by both functions: ready attackers, total creatures, and the pump arithmetic. Add a unit test for the two cases above.
- **Size:** about 15 lines. **Play:** changes Stompy, mainly at depth 0 and in rollouts. **Risk:** low to medium; measure it. **Effort:** S.
- **Same family, tiny:** the discard rule prices a Call of the Wild activation at 3 (54166, 54170). The card costs {2}{G}{G}, which is 4. The tutor code uses the right total (5 with the tutor), but its comment says "{2}{G}" (54466).

### DecisionProviders_cpp_4y-6. A finisher in hand is chosen without checking its colour, which blocks every other finish
- **Theme / value:** bug / low
- **Evidence (READ):** `Decide` takes an Essence Depleter or Infiltrator **in hand** at 59161-59172 with no colour test. The Wish and Call branches just below do test
  (`CanMakeColor` at 59193, 59195, 59209, 59211). An uncastable Depleter therefore hides a Shivan Gorge, a Wish for the Infiltrator, or a dig, and the loop stalls to "no".
  The count-sizing code was given exactly this test (`MTG_COMBO_FINISH_COLOR`, 56538-56566).
- **Reach:** rare. Both cards are sideboard singletons, usually fetched when castable.
- **Change:** test the colours in the two hand loops too. **Keep in step:** the pre-gate relies on "a drainer in hand keeps `Decide` off None" (60865-60867, `drainer_held`). That must also require a payable drainer, or the gate stops being exact.
- **Size:** 4 lines. **Play:** adds lines only. **Risk:** low if the gate changes with it; check with `MTG_EDF_ROUTE_PREGATE_VERIFY`. **Effort:** S.

### DecisionProviders_cpp_4y-7. Smaller correctness items on the Eldrazi route
- **Theme / value:** bug / medium-low as a group (all READ; effects INFERRED)

| Where | Problem | Change |
|---|---|---|
| 56570, 56582 | `ScanHandSinks` prices a finisher in hand, sideboard or library at its printed activation. The board scan (56294, 56302) and the plan scan (57044, 57052) use `EffectiveActivationCost`. With Training Grounds out, {1}{C} costs 1, not 2. The count is up to twice too long, and the kill needs one more mana to "start" (73757) than it really does | Use `EffectiveActivationCost(s, controller, d->card, ...)` in both |
| 58729, 59151, 59185, 59202 | The Gorge's pings needed are `life / damage`, without the number of opponent heads. The recogniser (56289) and the pre-gate (`heads`, 60947) include it. In two-headed games, which are in the suite (`edf2hg`), the route asks for twice the pings and twice the red | One `GorgePings(cx, d)` helper with `OpponentHeads()` |
| 60100-60112 | At most 5 other Aura orders are tried. That is all of them for three different Auras, but the deck plays exactly four, which have 23. The 5 tried all start with the same first Aura, because they are in dictionary order. These attempts run only when everything before them failed, so this is a fixed limit that hides a line at any budget | Try all orders. Attempts are already skipped when they would repeat; the predictor's limit of 64 attempts is not reached (at most 50) |
| 58541 with 58365-58438 | The narrow undo says nothing on its paths adds a permanent (58333-58334). Since 2026-12-19 `TapLand` can create a Spirit for a Forbidden Orchard, which the undo does not remove. No Eldrazi list plays Orchard, so this is latent | `Eligible` returns false when we control an Orchard; correct the comment |
| 58555-58556 | Paying a coloured pip from `wild` lowers `wild` but not `wild_c`. The generic branch clamps it (58580). If more `wild` is added later, an any-colour Aura's mana can pay {C} | Clamp `wild_c` beside `wild_phantom` at 58584 |
| 57744-57778 | The draw-land route uses the first draw land it can afford in battlefield order, not the cheapest. An Investigate land costs 6 a card, Mariposa 5, so the count depends on play order. The file fixes the same fault for untappers at 56790-56809 | Use the shared cheapest-draw helper (item 8) |

- **Size:** about 30 lines. **Play:** may move Eldrazi play. **Risk:** low each. **Effort:** S each. Land them together with items 2, 3 and 6 as one measured batch.

---

## Speed

### DecisionProviders_cpp_4y-5. The loop recogniser does avoidable work each time it scores a set of casts
- **Theme / value:** inefficiency / medium
- **Evidence (READ; the cost is not measured):** `ExtraLethalDamage` and `ProjectsAlternateWin` (73701, 73817) call `RecogniseFlickerLoopProspective` for each scored set of casts.
  The comment at 56184-56187 says this path "must not allocate" and that a sort once cost 3.5% of a whole game here.

| Site | Waste | Change (same results) |
|---|---|---|
| 56977-56993 | When the board has no loop, it builds two vectors and rescans the battlefield even if the casts add no outlet and no untapper | Return at once unless a cast is an outlet or an untapper. Sound: with only board pieces, the arithmetic is what the board scan just rejected. Then replace the vectors with small fixed arrays |
| 56763 | `ScanBoardSinks` runs before the pair search. The function's own comment (56850-56852) says paying for sinks without a loop is "pure cost", and moved only the hand scan | Move it below, under `if (best.ok)`. `MTG_EDF_TURN_TRACE` prints sinks without a loop; have it scan for itself |
| 56787 | `FlickerTopLandYields` scans all permanents again for every outlet and untapper pair, though it depends only on the untap count (2 or 5) | Remember the result per count within the call |
| 56505-56528 | `dig_aura` (three board scans, the hand and possibly the whole library) is worked out before any finisher is seen. It is used only when a finisher's colours cannot be paid (56562) | Compute it on first need |
| 57609 | `FlickerGoOffCount` always calls `PipFreeOutletFromHandLive`, which may walk the library, even when no drain or exile sink exists | Compute it inside the two sink branches |

- **Why the last two matter now:** the comments defending them say the search never gets there (item 10). That stopped being true when `MTG_EDF_EXACT_EXECUTOR` went on by default (`GameLogger.h:2122`).
- **Size:** about 40 lines. **Play:** byte-identical. **Risk:** low. **Effort:** S. Count calls first; the early return is one small loop and worth doing regardless.

### DecisionProviders_cpp_4y-11. Smaller costs
- **Theme / value:** inefficiency / low
- 55251, 55357: two `EnvOn` calls are not cached in a `static`, so each reads the environment and builds a string whenever Unite the Coalition is enumerated. The comment says "at EVERY search node". These are the only uncached `EnvOn` reads inside a function in this range (COUNTED).
- 58891: `CastTutor` copies the whole game state before every tutor cast. It is needed only if the target is missing afterwards. Look for the target first (`SideboardFind` and `LibraryFind` have usually just found it) and drop the copy.
- 58823-58836, 58851-58866: casts find their card again by name after paying. Paying never changes the hand, so `hand_idx` is still right. This removes a string per cast, a string scan and an unreachable restore. It can pick a different copy of the same card, so compare play digests.
- 59816-59817: every blink rebuilds eight vectors in `ScanHand`. A bank of 60 blinks does not change the hand. Rebuild only after a step.
- 59920, 59932: the untap set is chosen twice per banking blink, each time with a yield computation per land and two stable sorts. Only the chosen one and the income are needed.
- 60346: `RunAttempts` builds every Aura order, with strings, before the first attempt. Often the first attempt wins. Build the later ones on demand.
- 54615-54630, 54558-54571: Stompy's tutor sort looks up both cards by name and recomputes the rank in each comparison, and Ghalta's class rescans the hand. Compute once per card.
- **Play:** byte-identical except as noted. **Risk:** low. **Effort:** S each. No measurement, so do them when the code is open.

---

## Refactoring and dead code

### DecisionProviders_cpp_4y-9. `Run` contains the attempt loop twice
- **Theme / value:** refactor / medium
- **Evidence (READ):** the board path (60362-60407) and the hand path (60423-60463) both do: predict, find twin, skip, restore, arm, deploy, record twice, count mismatches, loop, record, check the twin, decide. About 30 of 40 lines match in meaning.
  Every one of the three skip mechanisms had to be wired in twice.
- **Real differences:** the board path tests "nothing deployed", sets `protect_blink`, and keeps the plain loop's DEVELOP. The hand path tests `deployed`, and holds a DEVELOP from attempt 0 or 1.
- **Change:** `RunOneAttempt(cx, k, mode)` returning `Skipped / Repeat / NoLoop / Verdict(r)`, holding the bookkeeping. Each path keeps only its own decision.
- **Same file, same kind (exact pairs)**
  - Aura order pick: 59342-59352 and 59361-59370. One `PickByOrder(order, hand)`.
  - The loop-untapper test: 59493-59497 and 59501-59505. One `LoopUntapperBetter(...)`.
  - "Cheapest untapper" from sideboard and library: 59524-59526 and 59531-59533. One helper over a card list.
  - `TwinOf` (60202-60208) and `Parent` (60288-60292): the same search for a sibling attempt.
- **Size:** about -60 lines. **Play:** byte-identical. **Risk:** medium: the logic is subtle, so run the route's verify modes before and after. **Effort:** M.

### DecisionProviders_cpp_4y-8. There is a fourth copy of the draw-price scan
- **Theme / value:** refactor / medium
- **Evidence (READ):** the first review and its check found three (56511, 56671, 57380). `FlickerGoOffCount` has a fourth at 57744-57771. It prices the Clue from its definition through a lookup by name (57767) where the others add a fixed 2, and it takes the first land, not the cheapest (item 7).
- **Change:** one `CheapestRepeatableDrawMv` for all four, plus one `FirstReachable(library, ...)` for the "scan the library, never the last card, price = (i+1) draws + cast" walk, which is also written twice (56416-56426 and 57397-57408).
- **Size:** about -45 lines. **Play:** byte-identical for the first three; the fourth may move Eldrazi play. **Risk:** low. **Effort:** S.

### DecisionProviders_cpp_4y-12. Settled or unused code to delete
- **Theme / value:** dead code / medium

| What | Where | Why | Play |
|---|---|---|---|
| `MTG_FIVEC_UNITE_ALLIN` | 55355-55357 | Settled on 2026-08-09: "keep the net (default 1)", five held-out seeds, `=0` never better (`docs/design/unite-split-resume.md`). No test or script sets it | same |
| `PayCand::want` and `::sink` | 58641-58642, 58652 | Always 0, never read. Kept "so the rejected orders are one edit away". Git keeps them; retain the two-line finding | same |
| `loop.drain_cost_mv >= 0` | 57673 | Always true | same |
| `v.push_back(0)` | 58300 | A constant in the route's exact signature | same |
| First clause of `cheat_secured` | 55960 | The kept enabler is always in `kept`, which the next clause scans | same |
| Two nested brace pairs | 56872-56873, 56917-56918 | Left over from an earlier shape of `EdfTurnTraceImpl` | same |
| `perm` beside `user` | 60097-60103 | `perm` is only copied into `user` | same |

- **Size:** about 20 lines. **Risk:** none to low. **Effort:** S.
- **Ask before deleting:** the correction levers `MTG_EDF_GOFF_C_ITERS`, `_GOFF_PHASES`, `_GOFF_LIB_DEPTH`, `_OUTLET_NETC`, `MTG_COMBO_OFF_GORGE_SLOT`, `MTG_COMBO_OFF_DIG_OUTLET` are all on, each fixes a stated arithmetic error, and no test or script sets one (COUNTED).
  They can become unconditional together. `DIG_OUTLET` and `OUTLET_SWITCH` are also read in `SpellEffects.h` (51719, 52004, 52391), so change both sides at once. Not a USER policy, but check with the Eldrazi work's owner.
- **Keep:** `MTG_STOMPY_NO_DOCTRINE` and `_GHALTA_RANK` follow USER rulings, and the `KE_BUCKET_V3` test pins one.

---

## Comments

### DecisionProviders_cpp_4y-10. Comments that now say the opposite of the code
- **Theme / value:** docs / medium. The first three hide real cost or scope.

| Lines | Says | Now |
|---|---|---|
| 57372-57374 | "`HumanPlayActive()` is already established above, so the search never reaches this at all" | The gate is `ComboOffExactSizingActive()` (57328), true in autonomous play by default. The search does walk the library here |
| 56485-56490, 56542-56544 | `MTG_COMBO_OFF_DIG_COLOR` "is off, which is the default"; "autonomous play never reaches it" | Default on (56367) and live autonomously; the comment 15 lines later says so. (The heading at 56311 is already known) |
| 57416-57419, 57654-57655; `GameLogger.h:2114-2116` | No deck in the regression suite uses this provider, so ground truth cannot move | `edf` and `edf2hg` have been in `test/regression_cases.sh` since 2026-10-17 (98, 874-880). An agent trusting this would skip the test |
| 57432-57434 | `PipFreeOutletFromHandLive` is deliberately left out of autonomous play | Its own header (57321-57326) says it was let in |
| 57591, 57629 | "human play only" | Also autonomous, as the end of each block says |
| 54830-54833 | Stompy order "DEFAULT OFF for now" | On (54837-54839) |
| 54403 | Stompy tutor: "ordering-only over the full candidate list" | It cuts the list (54607-54608). "There is no fixed width anywhere" (54609) sits above `k < 3` (54674) |
| 54719, 54748 | Same pump formula as `rank_threat` | See item 4 |
| 58455-58456 | The snapshot is a whole-state copy per failed step | It is the narrow undo, taken per attempt. "The note above `Rollback`" (58621) names a function that does not exist |
| 58333-58334 | Nothing on these paths adds a permanent | See item 7, Orchard |

- **Change:** correct each; delete where the paragraph is only history. **Play:** none, but an edit under `src/` is gated, so let it ride with other work. **Effort:** S.

## Questions for you
1. **Where should World War Hulk go in the Stompy discard order?** (item 1)
2. **Do you adopt the Stompy cast order?** `docs/design/stompy-order-2026-10-14.md` (status 2026-10-17) says it was switched on "pending the USER's ruling" and that none is on record. It is still on.
3. **Stompy's Worldly Tutor offers the search only three threats when no kill is computed** (54674), plus the scaling elves. You agreed to a cut list in August, and later ruled out fixed widths. Should this become all threats? Natural Order is less affected: its pool follows your four named kinds of target.

## Healthy areas
- `PregateRefuses` (read whole, to 61230): I followed the bound for each kind of step and found no unsound refusal at today's settings. Its scope statement is precise.
- `RepeatPredictor` and `AuraTwins`: the arguments in the comments match the code.
- `RouteSig`: apart from the known `wild_conv`, I did not compare it field by field with the structures. The narrow undo's list of fields matches its stated writers, except for Orchard.
- Kitty discard: every card of the shipped list falls in a named bucket or the equipment default. (Cid, only in the archived v2 list, does not.) The rule matches the quoted rulings.
- Stompy order: each card of the shipped list gets its own slot. The searched second positions are built and compared correctly.
- Five Colour split: matches the quoted rule.

## Suggested order
1. Items 5, 12 and 8 (first three copies): no play change.
2. Item 1's question, then items 1 and 4 with one Stompy measurement.
3. Items 2, 3, 6 and 7 as one Eldrazi batch, with the verify modes on once.
4. Item 9 last, when nothing else is changing the route. Item 10 rides along.

## Coverage
- **Unread stretches I derived from the first report** (about 11,800 lines): 45900-46500, 46560-46990, 47160-48838, 48882-50060, 50460-50722, 51285-51556, 52060-52272, 52665-53397, 53552-53871, 53935-57085, 57250-57512, 57631-57957, 58115-58734, 58800-59595, 59800-60529, 60650-60704, 60812-61035.
  The midpoint by line count is about 54170; I started at the nearest function, 54055.
- **Read closely:** 54055-57090, 57250-57960, 58040-59596, 59796-60535, 60812-61230. **Partly:** 57958-58040, 59598-59690, 60535-60704, 61230-61430, and callers in `TurnSolver.cpp`, `SpellEffects.h` and `GameLogger.h`.
- **Not read:** 60650-60676 (diagnostic printer), and the last 120 lines before 54055 (colleague's half).
- No finding was reproduced by a run. Line savings marked "about" are estimates.
