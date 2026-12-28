# TurnSolver.cpp 94516-101345: the stretches the first reviewer did not read (second half)

`TS` = `src/ai/TurnSolver.cpp` in the snapshot. READ = seen in the code, INFERRED = reasoning. Nothing was built or run, and no failing
game was reproduced for any finding.

**In short.** Two limits hide lines at any budget, and the reasons written beside them no longer hold now that the real game applies plans
through this same function (findings 1 and 2). Two loops keep a position in the battlefield across a payment that can remove a permanent
(finding 3). The rest is duplication in the activation pass. The combat and turn-step code is healthy.

## Findings

### TurnSolver_cpp_7y-1. Site 9 opens only as the first breakpoint of an apply, to match an executor that is gone (bug, completeness)
- **Evidence (READ).** Site 9 lets a permanent cast this turn use its activated ability. The gate at TS:98265 needs `bp_seen == 0`, and so does
  the later copy after the deferred continuation (`s9d_on`, TS:98571). The comment at TS:98225-98233 gives one reason: the executor replayed
  an inline site without counting it, so the two worlds numbered occurrences differently (Dragonstorm gi117).
- **What it hides.** A plan variant that has already counted a breakpoint never opens site 9. Example shape: Apex of Power, then Lathliss, then
  Lathliss's pump. No budget reaches that activation through this site. Another route (the continuation's own activations) may cover some cases.
- **What changed.** The separate replay is gone; the real game now runs this body and counts the same way.
- **Still to check before changing it.** (a) `LivePlaybackPlan`, the fallback that plays recorded casts; (b) the node numbering
  `bp_seen_shadow` (TS:98261), which copies the same condition; (c) `site9-continuation-index-mismatch.md`, whose fix relies on it.
- **Change.** Replace `bp_seen == 0` with "this plan's choice targets the current index", the test the re-open loop already uses
  (TS:98338, `BpChoiceAt(plan, bp_seen) >= 0`), at TS:98265, 98261, 98239 and 98571 together. Rerun gi117 at budget 0 first.
- **Play:** yes. **Risk** medium: numbering is delicate. **Size** about 10 lines plus comments. **Effort** M.

### TurnSolver_cpp_7y-2. The second snow look in a turn can never use the card it finds (bug, fixed limit)
- **Evidence (READ).** `s_snow_look_depth` (TS:96983, tested at 97019) applies a searched continuation only at depth 0. Inside one, the next Scrying
  Sheets or Frost Augur look counts its occurrence and, if a continuation was chosen, drops it. The `else if (!searched)` arm does not run
  either, so even a found land is not played there.
- **The comment is out of date.** TS:96982 says "The committed/executor path is not capped", and 97103-97107 says the executor's re-solve is "NOT
  narrowed". The real game now goes through this function, so it is capped too.
- **Why the cap exists.** The recorded cost was in playouts: 166k-521k solves in one game, a ninefold multiplier.
  `snow-breakpoint-degeneracy.md:260` calls the cap a deliberate trade, but that text also assumes only playouts pay for it.
- **Change.** Keep the cap when `g_rollout_nest > 0`. Lift it for applies inside the search window and for the real game. Each look taps its source, so
  nesting is bounded by the number of look sources. If the cost is too high, price it in budget units instead of refusing.
- **Decision.** The trade is documented, so show the USER the measurement before changing it.
- **Play:** Snow. **Risk** medium (cost). **Size** 1-3 lines plus comments. **Effort** S to write, M to measure.

### TurnSolver_cpp_7y-3. A position in the battlefield is kept across a payment that can remove a permanent (bug)
- **Evidence (READ).** Payments erase a Treasure or an eaten creature (`CommitPaySacSacrifices`, ManaPayment.cpp:4448). The dig code already had
  this bug and re-finds its source by number (TS:98903-98907, a Pirates game). Two sites in this region do not:

| Site | What goes wrong |
|---|---|
| AnimateLand, TS:97424-97436 | `Permanent& p` is used after `TapForCostDirect`. If an earlier permanent was removed, `p` is now the next one, which gets `is_animated` |
| Echo loop, TS:100707-100731 | After a paid echo it does `++i`. If the payment removed an earlier permanent, the next one is skipped. Its echo stays unresolved until a later upkeep |

- **Reach.** AnimateLand: Mutavault is in Kithkin and Slivers, and I saw no such payer in their lists, so it is latent. Echo: Goblins has both
  an echo creature and Skirk Prospector, so it is possible but needs two obligations in one upkeep (INFERRED). The executor's
  `AIEngine::ResolveEchoUpkeep` (AIEngine.cpp:2217) has the same `++i`; fix both.
- **Change.** Keep the card number, pay, then find the permanent again. In the echo loop, continue from the re-found index.
- **Play:** rare. **Risk** low. **Size** about 12 lines. **Effort** S. Test with a Treasure placed before the source.

### TurnSolver_cpp_7y-4. Some activations pay first and only then find that nothing can happen (bug)
- **Evidence (READ).** Most branches of `apply_trailing_activations` were changed to check first ("LIVENESS FIRST ... a stale activation pays nothing").
  These still call `TapForCostDirect` before any check that the source, victim or target is still there:
  - ordinary sacrifice outlets, TS:96506. `ApplySacCreatureOutlet` returns silently when the source has gone (SpellEffects.h:29682);
  - Birthing Pod, TS:96549-96558. Mana and 2 life are paid before `PerformPodActivate`, which can return false for a missing or tapped Pod;
  - Call of the Wild (96535), Scavenging Ooze (96609), Pharika (96629), graveyard exile (97364) and Balan's attach (97465).
- **Effect.** When an earlier step of the same line removed the source, the turn loses mana (and life) for an ability the rules would not let you activate.
  Search and game agree, so no mismatch check can report it.
- **Change.** Add a check before each payment. `SacOutletLive` and `ResolvePodSourceId` exist; the others need a one-line source or target test.
  Count skips in `g_trailing_act_skips`, as the checked branches do.
- **Play:** rare, and only better. **Risk** low. **Size** about 25 lines. **Effort** S-M.

### TurnSolver_cpp_7y-5. Five filtered copies of the action list, one after another, before the trailing pass (refactor)
- **Evidence (READ).** TS:98112-98163 builds `trail`, `spectacle_filtered`, `mihail_filtered`, `pre_trick_filtered` and `orchard_filtered`, each a
  copy of the previous list with its own `erase(remove_if)` and its own "copy or original" reference. Every new pre-cast step adds about nine lines.
- **Change.** One predicate `already_ran(const Action&)` with the five tests, then one copy only if any action matches. Better still, let each early
  dispatch mark its index in a `ran[]` array, as the human walk does with `human_v2_done`; then no second rule has to agree with the first.
- **Caution.** The land-search part (`WithoutLandSearchActs`, `LandSearchActsMasked`) works from a mask over positions in the original list, so apply it first.
- **Play:** byte-identical. **Size** about -30 lines. **Risk** low. **Effort** S.

### TurnSolver_cpp_7y-6. The hand-cycle sequence is written three times and has drifted (refactor)
- **Evidence (READ).** Pay life and mana, find the copy, discard under `CycleDiscardScope`, madness, Curator triggers, `OnCardCycled`, typecycling,
  Cyclone, draw, draw triggers, miracle. It appears at TS:94926-94995 (searched chain), 96282-96328 (human) and 98921-98991 (dig loop). The
  "tap, pay, re-find, sacrifice" half appears twice: about 96243-96278 and 98879-98915.
- **Drift.** Only the searched chain skips staged cards when it looks for the copy (94928). The human site (96291) and the dig loop (98924) match by
  name alone, so with a staged and a real copy of the same card they can discard the staged one, which is not in hand.
- **Change.** `bool PayAndDiscardForCycle(state, name, pin)` and `DrawForCycle(...)`, plus `SacrificeSourceToDraw(...)`. Leave the recording and the
  re-solve with each caller; they really differ. Fix the staged test in the shared body.
- **Play:** identical except the staged case. **Size** about -80 lines. **Risk** low to medium. **Effort** M.

### TurnSolver_cpp_7y-7. Rules justified by the deleted executor: review these, not only their wording (docs)
The first report (finding 6) lists the stale names. These are places in my range where the stale statement is the *reason for a behaviour*:

| TS | Says | Consequence today |
|---|---|---|
| 98225-98233 | Site 9 only as the first occurrence | finding 1 |
| 96982, 97103-97107 | The executor is not capped or narrowed | finding 2 |
| 97550-97557 | A Stoneforge put does not truncate the plan, because the executor has no matching hook | The put arm and the cast arm of site 6 differ for no current reason. Re-test truncation |
| 96581-96588, 96957-96960 | Pod and snow sites are safe only because no deck mixes them with deferred sites | The ordering worry was between two loops; there is one loop now |
| 95031-95036 | Canon cycle seeds are skipped elsewhere because "the executor MIRRORS" them | Check whether the special case is still needed |

- **Change.** For each: confirm against `ApplyPlanLive` and `LivePlaybackPlan`, then remove the restriction or write the reason that still applies.
- **Play:** comments none; rule changes yes, one at a time. **Effort** S for comments, M per rule.

### TurnSolver_cpp_7y-8. `ActivatePermAbility`: a 446-line branch that can be cut into four parts (refactor)
- **Evidence (READ).** TS:96750-97196. It installs eight pin scopes, each repeating "if this mode, then this action field, else 0"
  (96760-96791 and 96876), then pays, applies, runs repeats, runs breakpoint site 8 (about 180 lines) and reports failures.
- **Change, in order.**
  1. `struct PermAbilityPins { explicit PermAbilityPins(const Action&, int src_id); }` owning the scopes, with one `switch` on the mode.
  2. Site 8 (96950-97133) becomes its own lambda or member `snow_look_breakpoint(a, hand_before)`.
  3. The repeats (96904-96942) become `SpendRepeats(...)`.
  4. The `MTG_ACT_DROP_AUDIT` before/after scan (97041-97060, 97067-97093) becomes a small scope object.
- **Fix on the way.** After resolving a hand-cast source to `src_id`, two calls still use `a.sac_source_id`: the self-untap repeats (96939) and the
  "tapped for mana" report (97166) are wrong for such an action; the audit line below them (97180) already uses `src_id`.
- **Play:** identical, apart from the two id fixes. **Risk** low if scope order is kept. **Effort** M.

### TurnSolver_cpp_7y-9. The human walk repeats blocks of the ordinary walk (refactor)
- Breakpoint leftovers: TS:95721-95735 and 95869-95881 are the same rule. One lambda `set_leftovers(i)`.
- Garth: TS:95785-95788 repeats the pay-and-apply half of `apply_garth` (95944-95948), and 97741-97745 is a third copy that runs only with
  `MTG_GARTH_ORDERED=0`. `cast-order-rankings.md:469` records that lever as adopted, so the third copy and the lever can go.
- The comment at 95888-95904 says a dropped activation is silent in the viewer. It is now reported in the whole-sequence walk (`report_step_fail`, 95796)
  and for permanent abilities (97147) and puts (97526). Shorten it to what is still silent.
- **Play:** identical at defaults. **Size** about -35 lines. **Risk** low. **Effort** S.

### TurnSolver_cpp_7y-10. The Dragonstorm order builder can return an order with a card missing (bug, latent)
- **Evidence (READ).** `DragonstormCastOrderings` puts a cast whose `def` is null into `other` (TS:101272), but when a cost reducer is present it keeps only
  casts whose `def` is set (101323). Such a cast then vanishes from every returned order.
- **Reach.** Needs an action without `def`; the first report's finding 7 shows one injector that makes them, though not for this deck.
- **Change.** Test "is it one of the medallion indices" instead of re-deriving it from `def`. Add an assertion that every order has `n` entries.
- **Play:** none today. **Size** 2 lines. **Effort** S.

### TurnSolver_cpp_7y-11. Smaller items (style)
- **Phyrexian life** is subtracted directly at TS:91330, 96553 and AIEngine.cpp:8572, while other life payments use `lifechange::PayNoEvents`. Paying life is
  losing life (CR 119.4). Use the shared call. Latent for current decks.
- **Repeated tests at the end of `apply_one`.** TS:94651-94654 recomputes four predicates just evaluated at 94628-94633. Store the results. Only on the
  arming path, so the gain is clarity.
- **`PlayLandByName`** fills the same `LandPlayOptions` three times (100843-100850, 100861-100868, 100899-100909). One lambda, about -14 lines.
- **Aura swap** logs `a.card_name` even when the card was chosen at resolution (97577 with `hand_index == -2`); the chain branch (97617) logs the real one.
- **Aura-swap chain** recasts by name (97608) but checks the result by card number (97612). With a second copy of the Aura in hand it can cast the wrong
  one and stop the chain early.
- **Put branch.** The comment at 97495-97499 says a definition lookup is slow because it builds a string. `CardDatabase::Lookup` now accepts the interned
  name directly (CardDatabase.h:6809), but line 97504 still passes `.str()`. Pass `a.card_name` and shorten the comment.
- **Site-9 gate evaluated repeatedly** (98240, 98250, 98255, 98263, 98266): already reported as TurnSolver_cpp_3y-1; the sites are here.

## Healthy, no action
- Combat (99304-99840) is a flat list of shared helpers in a stated order; the staged-hand scope restores correctly.
- The turn step (99944-100811) shares nearly every rule with the real game. The gap left is the duplication known from finding 9 of the first report.
- State that must survive a payment restart is mostly held in scope objects; the snow-look and hoist flags were fixed that way.
- The Cyclone walk, ripple and dig loop explain each ordering rule and why it exists.
- The first dig-site search and the chain-end land re-solve offer the empty line, as the "do nothing" rule asks.

## Coverage
- **How the half was chosen.** The unread stretches total about 11,270 lines. The second half starts at TS:94516.
- **Read in full:** 94516-95065, 95285-96000, 96275-97752, 97806-98425, 98816-99200.
- **Read as code with whole-line comments stripped:** 99304-99972, 100021-100141, 100165-100318, 100502-100912, 101100-101344. Outdated comments there
  would not have been seen.
- **Not read:** 99973-100020, 100142-100164 and 100319-100501, which the first reviewer matched line for line to `GameEngine.cpp`; and
  100913-100935, a comment block.
- **Outside the range, only to check a finding:** 78137-78240, 40836-40860, 98560-98586, 89936-89962, and parts of AIEngine.cpp, SpellEffects.h and
  ManaPayment.cpp.
- Deck names come from the `shrines-rb` checkout. No timing or line saving was measured.
