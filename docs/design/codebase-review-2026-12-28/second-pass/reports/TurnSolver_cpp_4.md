# TurnSolver.cpp lines 43613-58150: plan-order helpers, main-phase classification, candidate emission

All line numbers are `src/ai/TurnSolver.cpp` in the snapshot unless another file is named. Everything below was read or
counted; nothing was built or run. "Saves" and play effects are my reasoning unless a measurement is cited.

## Shape of the region

- 14,538 lines: about 4,570 comment lines and 9,970 code or blank lines.
- About 100 file-level functions (43613-50580), then the first 7,570 lines of `CollectActions` (50581-66643, 16,063 lines).
  Its hand loop alone is 5,280 lines (50783-56062).
- Largest helpers: `FadeKLandmarks` 46408 (399), `EmitRipplePins` 48272 (275), `ClassifyMainPhase` 45500 (~220),
  `StampM1Hand` 45292 (204), `OptimisticTurnMana` 45757 (188), `BuildAttachSpellPairs` 47363 (179),
  `ReadFadeBoard` 46233 (171), `MadnessFanForUncached` 49061 (169), `EmitStealVariants` 47774 (164).
- Counts in code lines: 114 `for (const Permanent& x : state.battlefield)` loops, 148 `LookupCached`, 115
  `ResolveProvider(`, 105 `HumanPlayActive()`, 21 card-name comparisons (19 of them Worldfire cards).
- 96 `MTG_*` flags are read here: 40 `MTG_WF_*` and 56 others.
- Exact copy-paste is rare: a scan for identical runs of 9+ code lines found three (finding 9). The repetition is in shape.

## Findings

### TurnSolver_cpp_4-1. Worldfire: 77 card-name levers patch single seeds inside the engine
**Theme** refactor. **Value** high. **Where** 43720-43992 (40 `Wf...On()` getters and four signature functions), fan-out at
107529-108144 and 117304-117737, also 80597-80674; `ManaPayment.cpp` 14022-15049, 16300, 18376-18508; `EngineFlags.h:35`.

- **Read.** Each lever adds, skips or re-pays one plan shape recognised by card names plus exact source counts. Example at
  ~107560: `ready == 3 && vents == 2 && bazaars == 1 && song && feat && worldfire`, commented "Seed 30271951 T6".
- **Counted.** 77 distinct `MTG_WF_*` flags are read in these files, on 45 lines of TurnSolver.cpp and 32 of ManaPayment.cpp. Clustering lines that name these
  levers or cards gives about 1,390 + 750 lines. None is per-job, so all are process-wide.
- **Conflict with rulings.** The bank and pay levers (`tapmode_choice` 2, 4 and similar) add searched siblings that differ only in how
  mana is paid. The USER ruled on 2026-12-16 that the game search must not branch on mana allocation. The levers date from
  about 2026-12-01, before that ruling. Deck logic by card name also belongs in the provider, not the engine.
- **Benefit recorded** in `docs/design/worldfire-residual-cpu-2026-11-30.md`, mostly as payment-oracle flags removed. Several
  A/Bs show identical digests (lines 217, 225, 119-123). One 10,000-game pair had 40 changed digests, 3 faster and 3 slower,
  net +1 turn (line 317). The order variants differ: one gave 11 faster and 5 slower over 2,000 games (line 59).
- **Change.** In order:
  1. Run one pooled A/B with all the bank/pay levers off, then one with the order levers off.
  2. Delete the bank/pay group and give the shapes to the mana solver (payment step 2 in the first review).
  3. Replace surviving order variants with one rule: for a small set of cantrip, tutor and ritual casts, keep each distinct
     relative order, with one generic order signature. Put the restriction in the Worldfire provider.
- **Lines** about 2,000 removed. **Play** may move Worldfire. **Risk** medium: the payment oracle would report those seeds again.
  **Effort** L; the getters alone could collapse to a table now (S, byte-identical, -200 lines).
- These defaults were adopted, so removal is a play change for the USER to see, not a silent cleanup.

### TurnSolver_cpp_4-2. Equipment host widths make lines unfindable at any budget
**Theme** bug. **Value** high. **Where** 57193-57200, 57289-57294; `DecisionProvider.h:3834`; `DecisionProviders.h:3031`.

- **Read.** Haste Equipment offers only the top `EquipHostWidth()` fresh hosts: 1 by default, 2 for `EquipmentProvider`.
  Rider Equipment offers only the top 3 by `rider_delta`; that 3 is an engine constant, not a provider hook. Both `resize`
  calls run at every budget, including unlimited.
- **Known cost.** The comment at 56488-56494 records a line lost this way: a 0-power Primalcrux lost "the single haste slot" to
  an Arbor Elf, so the attack "was never offered". It was fixed by re-ranking; the cap remains. Separate exceptions
  (`unpark_id`, `unlock_id`, untapper, Kemba, Stoneforge) re-admit hosts the cap drops.
- **Rules.** This breaks "a budget may not make a line unfindable" and the USER's stated dislike of width caps (2026-11-22).
- **Change.** Offer every host with a benefit. Keep the sound folds (cost dominance, one-host rule) and move any further
  restriction into a provider rule. If the cost is too high, admit the lower-ranked hosts in a later wave.
- **Lines** ~20 changed, more once the exceptions go. **Play** moves for decks with a haste Equipment, or with 4+ benefiting
  hosts. **Risk** search cost (the width exists because of `fivecolour-search-cost.md`). **Effort** M plus an A/B.

### TurnSolver_cpp_4-3. Nicol Bolas -2: the engine picks the stolen creature
**Theme** bug. **Value** medium. **Where** 57919-57956, emitted once at 58546; `SpellEffects.h:21037`.

- **Read.** The comment says "Target is SEARCHED (enchant_target), like Oko's elk_target". The code keeps the single
  highest-power opposing creature and emits one action. Oko's branch (58457-58535) does emit one action per target.
- Power ties go to battlefield order. `continue` when the best power is 0 also removes the ability from the search.
- `grep 'effect == "steal_creature"'` finds only these handling sites, so no later pass opens the target.
- **Why.** An engine-side front pick inside the search window is what the 2026-09-30 rule forbids.
- **Change.** Emit one action per distinct opposing creature, folding identical tokens. A provider may prune. Correct the comment.
- **Lines** ~25. **Play** may move Five Colour, rarely: most targets are identical spawn tokens. **Risk** low. **Effort** S.

### TurnSolver_cpp_4-4. `MTG_LOOKUP_INTERNED` does nothing: both arms are the same call
**Theme** dead-code. **Value** medium. **Where** 49537-49549.

- **Read.** `s_interned ? LookupInterned(a.card_name) : LookupInterned(a.card_name)`. The comment says `=0` "restores the
  string lookup". It does not, so an A/B on this flag compares a build with itself.
- **Change.** Drop the flag, the ternary and the last two comment sentences. Correct `docs/design/vampires-search-cost-2.md:394`.
- **Lines** -6. **Play** byte-identical. **Risk** none. **Effort** S.

### TurnSolver_cpp_4-5. `MTG_CANTRIP_ORDER` failed its bar, and its comment still calls it lossless
**Theme** dead-code. **Value** medium. **Where** 44001-44072, 44024-44031, 44118-44129, 44148-44158; users of `g_cantrip_order_site`.

- **Read.** The comment says the prune "deletes a true permutation duplicate, never a subset". Later measurement refuted that:
  `docs/design/bp-node-partition.md:191-194` and `exemption-free-condemnation-order.md:72-75` record that it deletes train
  gi811's T4 win even at 100x budget, and conclude it "fails the bar, stays a measurement lever".
- **Change.** Delete the getter, `CantripOrderTier`, `CantripOrderBans`, the site watermark, the heurarm slot and the candidate
  ban in `CollectActions`. **Keep** `CantripOrderScope`: it also binds the hand snapshot, plan casts, site and land state for
  condemnation and new-only. Rename it (`BreakpointSiteScope`).
- **Lines** about -110. **Play** byte-identical (off by default). **Risk** low. **Effort** S.
- The idea came from the USER (2026-08-15), so mention the deletion when it is made.

### TurnSolver_cpp_4-6. Deletable off-by-default branches and callerless functions
**Theme** dead-code. **Value** medium. All byte-identical at defaults.

| Item | Where | Evidence | Lines |
|---|---|---|---|
| `PartitionCantrip`, `BpNodeSearch`, `BpNodeHostedSites` | 44198-44200; `TurnSolver.h:3124-3134` | whole-word grep of src, test, tools: only declaration, definition and header comments | ~12 |
| `MTG_BLOODSUN_X_DIAG` | 52068-52113 | one-off trace with six hard-coded card names; no doc, test or script names it | ~46 |
| `MTG_EDF_ETB_CREDIT` | 55260-55265 | own comment: unsound, "must never be default-on". Also an uncached `getenv` per candidate | 6 |
| `MTG_LEGACY_STAGED_SUSPEND` | 56228-56232 | restores a rules violation. Remove its rows in `test/prepay_recheck.py:71,75` and `test/gt_line_playable.py:130,354` | ~5 + 4 |
| `MTG_UNLOCK_HOST_GREEDY` | 57266, 57599 | A/B hatch; `analysis-Bruna.md:969` records the greedy offer as a defect, now fixed | ~5 |
| `MTG_TT_PUT_WIDTH` | 53134-53160 | default 0 (uncapped); a width cap, which the USER rejects on principle | ~27 |
| `MTG_PHASE_CLASSIFY` force arm | 45080, 45094 | `DecisionProviders.cpp:26970`: the global force "remains rejected". Check its other mentions first | ~3 |
| three `own_creatures` counters | 57963/57974, 57992/57997, 58064/58069 | incremented, never read | 6 |

**Effort** S for the batch. **Risk** low.

### TurnSolver_cpp_4-7. Off-by-default levers that need a decision, not a deletion
**Theme** dead-code. **Value** medium.

- **`MTG_LAND_AURA_HOST_PICK`** (47006-47079) and **`MTG_LAND_AURA_FOLD_KAROO`** (46932).
  `docs/design/land-aura-host-decision.md:298-308` asks the USER about adoption and says both are blocked because Eldrazi
  Displacer Flicker was not in the suite. It was added on 2026-10-17 (`test/regression_cases.sh:874`), so the blocker is gone.
  Measure, then ask. Losing both sides would remove about 95 lines.
- **`MTG_EMIT_PRUNE`** (45946; tests at 51254, 53923, 53953, 63515, 64333, 65853, 65898, 65918).
  `mana-prune-tight-bounds.md:312` lists it as a USER call with "not yet"; it measured ~0.4% CPU, noise. The sound-collapse
  rule argues for ON and the measurement for deletion. `OptimisticTurnMana` stays either way: the madness fan uses it (49105).
- **`MTG_DOUBT_MAIN2`** (45601-45606, 45717). The USER's placement rule, measured worse (4.3267 to 4.3933) and parked until the
  second main's ordering is improved. Not deletable.
- **`MTG_EQUIP_DRAW_BP_INLINE`** (44202-44206, branch at 94254, truncation at 88587). A USER-described shape, off; I found no
  recorded verdict in docs. Trace it before touching it.
- **`MTG_SAC_SPAWN_GATE_DRAIN` / `_REFETCH`** (53004-53005). The code ships the plain gate ON and says the USER rejected both
  refinements. `mana-order-and-reserve-overhaul.md:1222-1245` says both were "REQUIRED" and that the gate is off. Settle which
  is current, then delete the losing side.

**Effort** S to trace, M to measure. **Play** only if a default changes.

### TurnSolver_cpp_4-8. Split `CollectActions` by action family
**Theme** refactor. **Value** high. **Where** 50581-66643.

- **Read.** The first review proposed moving the function to its own file. This is about the function itself: one scope of 16,063
  lines with lazy caches held in local lambdas (`haste`, `turn_pool`, `sac_x_credits`, `fade_read`, `rep_granter_in_hand`,
  50625-50727). Blocks cannot be extracted because they capture those locals.
- **Change.** Put the caches in a `CollectContext` struct (state, player, `actions`, the flags and the lazy reads). It can absorb
  `CollectMemo` (47562), which exists for the same purpose. Then move blocks out unchanged, one commit each. Natural cuts:
  - X spells 51514-52711 (1,198 lines), including `tutor_up_to_x` 52035-52283
  - library tutors 52940-53219 (280)
  - Auras 53400-53540 (141)
  - solo-target tricks 54128-54767 (640)
  - Equipment 56380-57724 (1,345)
  - Garth 57733-57863 (131)
  - loyalty 57869-58551 (683)
  - The existing `Emit...` helpers (sac-for-mana, steal, ripple, face-up) already show the pattern.
- **Start with** Equipment and loyalty: self-contained, after the hand loop.
- **Lines** ~4,400 moved, few removed. **Play** byte-identical. **Risk** low per block; the emission order must not change.
  Check instruction counts, since this is a hot function. **Effort** L in total, S-M per block.

### TurnSolver_cpp_4-9. Repeated Action construction and three copied blocks
**Theme** refactor. **Value** medium.

- **Counted** over all of `CollectActions` and the helpers before it: 160 `x.kind = Action::Kind::...` assignments (55 `CastFromHand`, 26
  `ActivatePermAbility`, 10 `ActivateLoyalty`), 98 `hand_index = -1`, 40 `cost = ManaCost{}`. Each site sets 7-10 fields by hand.
- **Exact copies:**
  - 53819-53828 and 53853-53862: the evoke action. One `emit_evoke()` serves both.
  - 53049-53058 and 53202-53211: the `sac_victims` loop.
  - 45668-45683 and 45706-45714: the haste, scaling and Greaves test, for templated and for custom creatures.
- **Change.** Add `MakeHandCast(source, def, cost, eval)` and `MakeSourceAction(kind, permanent, eval)`. A field forgotten at one
  site then becomes impossible.
- **Lines** about -300 if applied throughout. **Play** byte-identical. **Risk** low. **Effort** M, or with finding 8.

### TurnSolver_cpp_4-10. Loyalty abilities are matched by string, and the token estimates have drifted
**Theme** refactor. **Value** medium. **Where** 57869-58551.

- **Counted.** `.effect == "..."` or `!=`: 73 in SpellEffects.h, 51 in TurnSolver.cpp, 8 in DecisionProviders.cpp, 5 in
  GoldFishRunner.cpp. An unrecognised effect falls through here with `ev = 1`, silently.
- **Drift.** The `pridemate_token` and `angel_token_44` branches are near-copies. Angel counts
  `own_creature_enters_lifegain_toughness` watchers (Righteous Valkyrie) and omits `lifegain_target_own_counter`;
  Pridemate does the reverse. `lifegain_creatures_plus_walkers` repeats the same recipient walk.
- **Change.** Resolve the effect to an enum at load, rejecting unknown names. Use one helper for warden and recipient counts.
- **Lines** about -60 here, ~130 comparisons touched. **Play** the enum is byte-identical. The shared helper changes an ordering
  score, so it may move play; do it separately. **Risk** low. **Effort** M.

### TurnSolver_cpp_4-11. `StampM1Hand` rebuilds each cast's cost by hand
**Theme** refactor. **Value** medium. **Where** 45413-45487.

- **Read.** About 45 lines reapply kicker, evoke, emerge, awaken, morph, X, convoke, redirect, Phyrexian, delve, twobrid, Remand
  and library-search costs. Similar chains sit at 15674, 80941 and 90889 here and at `AIEngine.cpp:8217`. A new
  alternative cost has to be added to each; a miss here wrongly condemns a card.
- Component-by-component cost sums (`x.generic += ...; x.white += ...`) appear at about 18 sites in 6 files (TurnSolver.cpp:
  25297, 40796, 45470, 45480, 80854, 80859, 81096, 81113), although `AddManaCosts` exists (`SpellEffects.h:43567`).
- **Change.** One `CastCostOfAction(action, def, state)` shared by these sites, and a `ManaCost::operator+=`. Some sums drop
  hybrid pips on purpose (see the comment above `StampM1Hand`), so give that its own name (`AddFlat`).
- **Lines** about -120. **Play** intended identical; differences found on the way are bugs. **Risk** medium, since it touches
  payment. Do it with payment step 2. **Effort** M.

### TurnSolver_cpp_4-12. Small allocations on the emission path
**Theme** inefficiency. **Value** low.

- `ActivationDiscardClasses` (47620) returns its memoised `vector<string>` by value, so every hit copies all the strings.
  Callers: 47659 (only tests `.empty()`), 60588, 60918, 61918, 62138. Return a reference to an entry in stable storage: the
  outer vector can grow, so use a `deque`.
- `CollectMemo::Fan` (47572) keys on three `std::string` / cost copies; `InternedName` keys compare as pointers.
- Twelve `unordered_set<string>` or `set` dedup sets are built per call or per card (51691, 51773, 52213, 52958, 53126, 53878,
  54412, 54659, 54688, 54819, 55991, 56144). Hands are small and names are interned: a small vector of `InternedName`
  avoids the hashing.
- In the Equipment emission, each (Equipment, host) pair rescans the battlefield to find the host (57483-57493), and the loop
  above had already visited it. Store the battlefield index in `Host`.
- **Unmeasured**: I expect a small gain. Profile first. **Play** byte-identical. **Risk** low. **Effort** S.

### TurnSolver_cpp_4-13. Outdated and oversized comments
**Theme** docs. **Value** low.

- Findings 3, 4 and 5 each include a comment that states the opposite of the code or of a later measurement.
- The `actions.reserve` comment (50735) says `Action` carries "a card_name string". It is an `InternedName` now
  (`struct Action`, TurnSolver.h).
- 45098-45104 warns that the filter must not stand down in rollouts, right after code that does so on future turns for decks with
  `PhaseFilterRootTurnOnly`. State both rules together.
- The one-host rule (57100-57150) has roughly 45 comment lines before 20 lines of code, mostly dated history for one deck. Keep
  the rule and its conditions; move the history to `kitty-one-host-rootcause.md`, which it already cites.
- **Play** byte-identical. **Effort** S. Best done while splitting (finding 8).

## Healthy, no action
- The lazy per-call reads and `CollectMemoScope` are sound, and `MTG_COLLECT_MEMO_VERIFY` checks hits by recomputing.
- Flags use `EnvOn` and are cached in statics; the one exception found is `MTG_EDF_ETB_CREDIT`.
- The diagnostics `MTG_POOL_AUDIT`, `MTG_BPPUT_CENSUS` and `MTG_FADE_K_DUMP` are off by default and cost little. They hold about 280
  lines and could move to a diagnostics file during a split.
- `ClassifyMainPhase` is long but linear, and gives a reason for each rule.

## Coverage
- **Outlined:** every file-level function in 43613-50580, and the large blocks of `CollectActions` to 58150.
- **Read closely:** 43613-45110; `StampM1Hand`; `ClassifyMainPhase`; the pool audit; land-Aura hosts; the collect memo;
  `EmitSacForManaActions`; the start of `CollectActions`; most of the Equipment block; the loyalty block.
- **Skimmed:** `OptimisticTurnMana`, fade landmarks, madness books, tutor emission, evoke, suspend.
- **Not reached:** the bodies of `EmitRipplePins`, `EmitStealVariants`, `EmitTapSacTransformVariants`, `EmitSacNamedVariants`,
  `EmitFaceUpActions`, `BuildAttachSpellPairs`, `MadnessTriggerBooks`, the Orchard subset walk (50239-50498), and most of the X-spell,
  Aura, trick and Garth blocks (51514-52700, 53220-53760, 53870-55240, 55280-56060, 57733-57863). They were covered only by the flag, unused-local,
  duplicate-block and pattern scans.
- **Limits:** `decks/` is not in the snapshot, so I did not count the decks each finding affects. One history search was stopped
  because it was slow, so dates come from comments and docs.
