# Triple Triad: search-to-top tutor sequencing (investigation, 2026-12-27)

**Status: investigation only, nothing built.** Read-only against `wip/notrade-cantrips-20261222` @ `3d91d5e6a`
(src). Scenarios ran on the `cantrips-land2-20261226` worktree binary (src `d97710621`, a few perf commits
behind; nothing here touches the paths read). The USER requirements are restated at the end of
`cast-order-drafts-cantrips-pw-triple.md` (Triple section). Fixtures: `build/scratch/claude-triple-seq/*.json`
(scratch, not committed; copy into `test/scenarios/` when the work is built).

Cards (cards.json): Enlightened / Worldly Tutor = instant `tutor_to_top` (1 card); Congregation at Dawn =
instant `tutor_to_top`, `tutor_top_count` 3; every one shuffles, then puts its card(s) on top. One with the
Multiverse (OwtM) = `cast_spells_from_library_top` (PAID top casts too, not only the free one),
`play_lands_from_library_top`, `free_hand_or_top_cast_once_own_turn`. Triple Triad = upkeep exile of the top,
free play this turn.

## 1. Current behaviour, per USER requirement

### R1. Upkeep: at most one tutor before Triad's exile resolves; one before + one after is fine

**Findable both ways, and the wrong way is findable too. SEARCHED, not a policy pick; NOT pruned.**

* With a Triad trigger on the stack (or any instant in hand: Triple's states have `triad_rules_observable`, so
  `HasPreDrawLibraryInstant` holds), the upkeep is the owned priority host:
  `GameEngine.cpp:1306-1323` (`HasTriadPriorityWindow` -> `RunUpkeepResponses` / `DecideUpkeepResponses`).
  The old one-tutor pin (`scripted_upkeep_tutor`, `GameEngine.cpp:1400`) is used only when there is no
  owned window.
* The menu (`CollectUpkeepResponses`, `UpkeepPriority.h:69-335`) offers, at EVERY priority point: each payable
  instant cast (`UpkeepSpellOptions` -> `CollectPrioritySpellActions`, `TurnSolver.cpp:168418`, instant timing
  only) whether or not the stack already holds our own tutor, `Pass` (resolve the top object), and at a
  tutor's resolution one `TutorResolve` per provider candidate. Triple does not override
  `OffersPriorityInstantCast` (`DecisionProvider.h:6051`, default true; `DecisionProviders.h:497-542`).
* Real upkeep: `TurnSolver::ChooseRealUpkeepResponses` (`TurnSolver.cpp:141307-141380`) DFS-expands EVERY
  prefix of that menu, no width cap and no transposition fold, iteratively deepened. Forecast upkeep (the
  previous turn's crossing): `BoundaryFan` `upkeep_` (`TurnSolver.cpp:139555-139562`, the probe/expand in
  `Cross` `140276-140291`), same menu, all prefixes, with a duplicate-board fold (`CanFoldUpkeepOffer`).
  Beyond the horizon (`t_rollout_narrow`) the provider default takes `menu[0]` (`DecisionProvider.h:249`),
  which is Pass/resolve, never a cast: the permitted playout policy.
* So "W1, resolve, Triad exiles W1's card, W2, resolve -> W2's card is the draw" is findable
  (`test_triad_permissions.cpp:637` builds exactly that interleave between two Triad triggers), and so are
  the dominated shapes: W1 resolve, W2 resolve, then Triad (W1's card shuffled away unused), and W2 cast in
  response to W1 (both on the stack; same end board as the serial order). Each is a full child of the DFS.

### R2. Main phase: no two tutors back to back unless a consumer uses the first card between them

**Not enforced: back-to-back tutors are enumerated in BOTH main-phase stages.**

* Stage 1, main preparation (`MainPreparationPlans`, `TurnSolver.cpp:129630`): the same owned priority menu as
  the upkeep, DFS over every script; instants only, so the tutors are here (and OwtM's sorcery-speed top casts
  are not). "W1, W2" with W1's card buried is a script like any other. The preparation census
  (`triple-preparation-branching-20261218-claude.md`) counted 1.66M Spell and 6.86M TutorResolve DFS children
  over 32 games, and its "still open" T1 root is two Enlightened Tutors.
* Stage 2, the base plan at each endpoint (the cast-order enumerator): tutors are ordinary instant casts.
  The reviewed draft order (tutors 13-15, last) is NOT built yet (`TripleTriadProvider` has no
  `CastOrderRank`; the generic rank puts every noncreature spell at 20, after creatures,
  `DecisionProviders.cpp:10769`), so either way a plan holding two tutors casts them adjacently, the second
  burying the first. Nothing in `TripleTriadProvider` (`DecisionProviders.cpp:58-480`) reads whether the top is
  a card a tutor stacked: `TutorCandidates` / `TutorNeedsCandidate` / `OrderedTutorTopHold` look at enablers,
  hand and mana only. `top_stacked_card_number` (`GameState.h:1066`, stamped at `SpellEffects.cpp:664` and
  `8591`) is read for Triple only by the fetch hold (`ConsiderFetchHold`, `DecisionProviders.cpp:478`).

### R3. Interleave: tutor, consumer, tutor

**Partly findable, through two mechanisms; one consumer pass per main.**

* "W1, then consume W1's card from the top": W1 in preparation; the endpoint's base enumeration runs on the
  post-W1 board, where `CollectActions` offers the new top as a cast source (`TurnSolver.cpp:49790-49810`,
  `PlayableTopSpellNumber`, free via `FreeHandOrTopCastSourceNumbers`). Then W2 can follow in that base plan.
  So `[prep W1] + [base: cast X1 from top, W2]` is a plain enumerated line. (Scenario s3 below.)
* A tutor cast INSIDE a base plan with OwtM live: the per-cast site-10 arming (`TurnSolver.cpp:91200-91235`,
  `TopSpellNewlyPlayable`) opens a deferred re-solve, but (a) only ONE arming per main
  (`!deferred_cantrip_resolve`, `semantic_sink_empty()`), (b) site 10 does not truncate the base plan (no
  `node_owns_site(10)`; note at `TurnSolver.cpp:109167`), so a base plan that also holds W2 casts it right
  after W1 and the continuation sees only W2's card. A plan stopping at W1 gets the continuation (cast X1, then
  W2), but a SECOND consumer of W2's card in the same main needs a second pass, which only the Stompy
  `TopResolveActive` do-while gives (`TurnSolver.cpp:90388-90402`; Triple does not opt in). Triple searches no
  post-combat main (`GoldFishRunner::DeckUsesSecondMain` has no Triple param), so there is no later re-solve.
  In practice the chain "W1, X1, W2, X2" in one main is not findable; "W1, X1, W2 (X2 next turn)" is.

### R4. OwtM's top cast considered BEFORE any tutor stacks a card, and AFTER

* BEFORE: the root base enumeration offers the current top (paid, or free once) beside the hand; a base plan
  "cast X0 from top, then W1" follows the cast order (creatures rank 8-12, tutors 13-15). Findable.
* AFTER: as R3 (preparation tutor, then the endpoint's base sees the stacked top). Findable.
* "X0 from top, W1, X1 from top" needs the deferred continuation after the base plan: armed by X0's own cast
  when the newly exposed top is a nonland (or a land with the drop open), else by W1. Findable once.

### Q3. Same-main "cast OwtM, then use its free cast on a hand Triad" (OWED item)

A plan's cast sources are collected ONCE from the root board (`TurnSolver.cpp:49790-49810`): the free-cast
variants exist only for an OwtM already on the battlefield. After OwtM resolves mid-plan, the only route to its
free cast is a breakpoint continuation, and nothing arms one for "a new free-cast permission appeared". OwtM's
cast arms site 10 only incidentally: `TopSpellNewlyPlayable` (the top is a nonland: before OwtM it was not
castable, now it is) or `TopLandNewlyPlayable` (top is a land and the land drop is still open). With a land
on top and the drop used, nothing arms, and there is no searched main 2. Predicted: unfindable in that board,
findable otherwise. Scenarios s1/s1b/s2 test it (results below).

## 2. Scenario results

**UN-RUN.** The lane job queued ~20 min behind two 2-slot d7/d8 batches (1 h+ in, no end in sight) and two
more waiters, so it was cancelled (own experiment). The four fixtures are written; each stages a Triple Triad
on the battlefield, because a scenario arms `triad_rules_observable` only from a battlefield Triad
(`GoldFishRunner::StampReachableOpponentRules`), while real Triple games arm it from the decklist
(`GoldFishRunner.cpp:1709`). Run from the worktree whose binary is current:

    S=/workspaces/MagicDeckTester/build/scratch/claude-triple-seq
    bash scripts/box_lane.sh --slots 1 --cap-gb 3 -- bash -c "for f in $S/s*.json; do echo == \$f; \
      ./build/Release/mtg --scenario \$f 2>&1 | grep scenario: ; done"

| fixture | board (T5, main 1, land drop used, Triad + 8 lands) | predicted |
|---|---|---|
| s1 | hand OwtM + Emrakul, opp 15, top Forest | win T6 (Q3 hole: nothing arms after OwtM) |
| s1b | as s1, top Arbor Elf | win T5 (site 10 armed by `TopSpellNewlyPlayable`) |
| s2 | hand OwtM + Triple Triad, opp 20, top Forest | log: no free Triad cast in T5 (the hole) |
| s3 | OwtM live, 1 G open, hand Worldly, Emrakul deep, opp 15 | win T5 (prep tutor -> endpoint base free top cast) |

s1 winning T5 would mean some route I did not find arms the re-solve; s1 winning T6 with s1b winning T5
confirms the Q3 completeness bug and its exact condition.

## 3. Proposed design

### 3a. SOUND fold: a tutor never buries an earlier tutor's still-unconsumed stack (default ON)

Rule (the USER's prune in its exact form): **do not cast a search-to-top tutor while the library top is still
the first card an earlier tutor placed this turn** (`top_stacked_card_number` == library top's number and
stamped this turn).

Why it is a dominance, not a heuristic:
* Consumption is only ever from the top, in order (draw, Triad's exile, OwtM's top cast or land play), so "the
  first placed card is still on top" is exactly "nothing T1 placed was used" (this also covers Congregation's
  three-card package: one card consumed means T1 was not wasted, and the fold stands down).
* A tutor's only effects are the library order and its cost. If none of T1's placed cards is consumed before
  T2 shuffles, the line `[T1 ... T2]` reaches the board `[hold T1 ... T2]` reaches, except: T1 is in the
  graveyard instead of hand (holding it can only add options; a cleanup discard can discard T1 itself), T1's
  mana is spent instead of available, and the library below the top was shuffled one extra time. The last is
  the only way the cast line can score better, and it is clairvoyance (the USER's own exception).
* The check is at T2's ANNOUNCEMENT: T2 goes on top of the stack and resolves before anything under it, so a
  Triad trigger below it cannot consume T1's card first. "One before Triad, one after" is untouched: after the
  trigger resolves the top is no longer T1's card. Same for "W1, X1 from top, W2".
* The dominating line `[hold T1 ... T2]` stays enumerated (any subset of casts / any script), so nothing
  becomes unfindable at unlimited budget.
* Arming conditions to keep it sound: deck has no cast-count or graveyard-count reader (Triple has none; gate
  on deck flags so a future card turns it off), and the stamped card is ours and placed by a tutor.

Where: the provider, as a RESTRICTION only (`DecisionProvider` hook consulted by both cast hosts: the owned
priority menu `CollectUpkeepResponses` Spell section and the base enumerator's tutor actions), e.g.
`OffersPriorityInstantCast` returning false for a `tutor_to_top` action while the stacked top is unconsumed,
plus the same predicate in the base cast collection. Human play and `DecisionUnpruned(Tutor)` bypass it, as
every Triple prune does. It does NOT remove "W2 announced in response to W1" (no stacked top exists yet
then). That ordering resolves W2 first and W1 second, which buries W2's card exactly like the serial order "W2,
then W1", so it is the same dominated shape; the fold should also refuse a tutor-to-top announced while our
own tutor-to-top is the top object of the stack (its card would be shuffled away by the one below before any
consumer can act). Sound for the same reason as above.

Covers R1 (no two before Triad) and R2 (no two back to back without a consumer) exactly as the USER worded
them. Flag: new `MTG_TRIPLE_TUTOR_NO_BURY` (default ON as a sound fold; it moves budgeted play, so validate as
a play change: smoke/regression GT accept, Triple held-out games, d8 b0 recovery of any slower game). The
USER owns the default because it is their prune; recommend ON.

The forward-looking version in the drafts doc ("prune when the stacked count already equals the consumption
capacity before our next decision") is a HEURISTIC (it guesses future consumers) and is not needed: the
backward check above already forbids every wasted stack at the moment it would be wasted.

### 3b. Completeness: the R3/R4 interleave and Q3 (no prune, no flag: completeness defects)

* **Q3 / "new free-cast permission" arming.** Arm the existing site-10 deferred re-solve when a cast makes
  `FreeHandOrTopCastSourceNumbers` grow (OwtM entering), the same outcome-keyed shape as
  `TopSpellNewlyPlayable`, in BOTH worlds (rollout `TurnSolver.cpp:91200-91235` and the section check
  `94736-94749`; executor twins `AIEngine.cpp:6957`, `9990`, `11110`). Then "OwtM, free Triad/Eldrazi from
  hand" is findable whatever the top is. Exact alternative: emit free-cast variants for a source cast earlier
  in the same plan (pre-pricing), but that is a new plan shape and more code.
* **Tutor chains with OwtM: Triple opts into the tutor-to-top reset** (`TopResolveOptIn`, the Stompy
  mechanism, `DecisionProvider.h:4509`). Each tutor-to-top re-arms a re-solve on the post-tutor board, looping
  while tutors are cast, so "X0, W1, X1, W2, X2" is reachable in one main. It is searched (the continuation is
  a breakpoint list hosted by the node / waves), the cast order still orders within a section, and with 3a the
  loop cannot wander into buried stacks. It moves play and cost (Stompy: ~1.9x work units at shipped settings,
  `stompy-order-2026-10-14.md` §5), so it is a measured adoption, but on completeness grounds rather than a
  quality lever: offer it only while OwtM is live (that is the only same-main consumer; without OwtM a
  tutor-to-top has no same-main consumer and the reset only costs work).
* **The cast order itself needs no searched dual slots** (Stompy's `WantsCastOrderingSearch` /
  `CastOrderingCandidates` / `ArrangeCastOrder`): in Triple the "before" side is already the root top cast and
  the "after" side is the preparation endpoint / the re-solve. Tutors stay last within a section.

## 4. The Green Stompy precedent (Q5)

StompySurprise's "when the cards are used" problem (Worldly Tutor feeding Turntimber Symbiosis / Call of the
Wild activations / Natural Order) was solved with two pieces, both reusable: (1) **searched dual cast-order
slots**: `CastOrderRank` gives the default slot, `ArrangeCastOrder` moves Worldly Tutor to a MID slot only
when a Turntimber in the plan takes the stacked card, and `WantsCastOrderingSearch` +
`CastOrderingCandidates` (`MTG_STOMPY_ORDER_SEARCH`) search the canonical order plus one variant per dual
card; (2) **the tutor-to-top reset** `MTG_TOP_RESOLVE` (global, default OFF) opted in per deck by
`TopResolveOptIn` (`MTG_STOMPY_TOP_RESOLVE`): a tutor-to-top arms the deferred re-solve, a do-while that
re-arms for every tutor cast in a continuation (`TurnSolver.cpp:90388-90402`, executor twins in
`AIEngine.cpp:6902`, `7007`). Docs: `stompy-order-2026-10-14.md` §1.1 and §5, `stompy-order-and-top-resolve.md`.
It also used `top_stacked_card_number` ("the top already stacked this turn: Turntimber consumes it where it
stands; the tutor goes late"), the field 3a needs. For Triple, piece (2) is the useful one (3b); piece (1) is
not needed because Triple's consumer (OwtM's top cast) is a static permission, not a card the plan casts.

## 5. Tests that would prove each part

* 3a fold, unit: owned upkeep menu with Triad trigger on the stack, W1 resolved (its card on top): no Spell
  entry for W2 until Pass resolves the trigger; after it, W2 offered. Main preparation: W1 resolved -> no W2;
  W1 resolved, X1 cast from top -> W2 offered. Congregation: one of three consumed -> W2 offered.
  `DecisionUnpruned(Tutor)` / human play -> all offered. Response-tutor identity fold: the child sets of
  "W2 in response to W1" and "W1 then W2" reach the same endpoint keys.
* 3a fold, scenario: the s1 board class where the engine today casts two tutors back to back (find one in a
  Triple log first: grep two `tutor_to_top` casts with no top consumer between) still reaches the same win turn.
* Q3: s1 (land top, drop used) must win T5 after the arming fix; s1b already should; s2 log must show the free
  Triad in T5. Add as `test/scenarios/triple_owtm_free_hand_cast_same_main_*.json`.
* 3b reset: a T5 board with OwtM live (free cast spent via an earlier cast), two Worldly Tutors, mana for two
  paid Eldrazi top casts: the "W1, X1, W2, X2" line wins a turn earlier than any line without it.
* Unit: `test_triad_permissions.cpp` "repeated tutor responses" (line 261) and the interleave test (637) must
  still pass (both are one-before/one-after shapes, which the fold keeps).

## 6. Open points

* Run s1/s1b/s2/s3 (section 2). By code reading Q3 is a completeness bug exactly on boards where, after OwtM
  resolves, the top is not newly playable (a land with the drop used; or a top whose playability did not
  change). Every other board reaches the free cast through the site-10 re-solve.
* Whether `ChooseRealUpkeepResponses` should get the `visited` transposition fold its cleanup sibling has
  (`TurnSolver.cpp:141060-141120`): it currently re-expands transposed tutor orders (pure work, sound).
