# Planeswalkers batch C2 -- handoff (2026-12-24 ~22:50 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/planeswalkers-20261224-claude`, branch
`wip/planeswalkers-20261224-claude`. Handed off for context cost only (the remaining work is a ~3 h unit build wait on a
saturated box, then test runs).

## Done (pushed to origin/wip/planeswalkers-20261224-claude)

* `8965b47fe` -- batch C2 implementation: Narset, Parter of Veils (-2 dig on the ETB-dig axis, statics inert), Teferi,
  Time Raveler (+1 loyalty_only, -3 none / own non-token / opponent targets + draw), Chandra -X / Sorin -X / Vraska -3 /
  Elspeth -3 enumerated at opponent targets through `C1LoyaltyOptions` (now takes `loyalty`), `LoyaltyPinnedTargetIndex`,
  `LoyaltyEffectPutsInHand` site-10 marks, `NoncreatureNonland` sentinel, `CarriesEtbDig` loyalty dig, viewer audit rows,
  free-turn audit comment, cards.json (two new walkers + four rewritten notes), scryfall_reference.json (+2),
  `test/unit/test_planeswalkers_batch_c2.cpp` (in CMakeLists), B2 tests updated (Elspeth -3 / Sorin -X / Vraska -3 now
  enumerated at opponent targets).
* `5913a969f` -- ledger (`docs/design/analysis-Planeswalkers.md`, "Batch C2" section: status, decisions, provisional
  deferrals, batch-D notes, validation so far incl. the COST measurement).
* Release `mtg` built rc 0 at `8965b47fe` (copy: `build/scratch/claude-planeswalkers/mtg-c2`). audit_card_costs rc 0
  (876); audit_card_fields --update + offline diff rc 0; audit_viewer_decisions --no-sweep clean; coverage: only Nicol
  Bolas missing.

## Remaining, in order

1. **Finish the unit build** (it dies with the previous agent's session; ninja resumes incrementally, it was at
   195/431): `cd <worktree> && MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg-test >
   /workspaces/MagicDeckTester/build/scratch/claude-planeswalkers/c2-unit-build.log 2>&1; echo rc=$? >
   /workspaces/MagicDeckTester/build/scratch/claude-planeswalkers/c2-unit-build.done` (run_in_background; wait on the
   `.done` file; check rc -- `build.sh | tail` hides failures, so read the log). The new test file had NOT compiled yet
   when handed off -- a compile error there is possible.
2. Run the Planeswalkers cases: `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 6 --
   build/Release/mtg-test -tc="*Planeswalkers*,*Narset*,*Teferi*,*Chandra*,*Sorin*,*Vraska*,*Elspeth*,*Karn*,*Kaya*,*Jace*,*Liliana*,*Nissa*,*Ajani*,*Ral*"`
   (adjust to how earlier batches named them; B1/B2/C1 = 172 cases passing at C1). Fix any failure (most likely
   candidates: exact action counts in the C2 tests -- Teferi -3 expects 4 options, Chandra -X 4, Sorin -X 12, Vraska -3
   2 -- or the default Narset pick with no deck provider).
3. Full suite once (`build/Release/mtg-test`, box lane 2 slots). Known pre-existing failures, not ours: "Moltensteel can
   pay life for a Firebreathing activation in upkeep" and "Leaf game over: ...". Report any OTHER failure.
4. Rebuild Release `mtg` at the final source if anything changed; fill the ledger's "Validation (batch C2)" with the
   unit numbers; commit (message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`), `git push origin
   HEAD` (wip branch only).
5. Report back to the parent (compact): commits; per card status; the Chandra/Sorin/Vraska/Elspeth changes + folds;
   provisional deferrals; USER questions; batch-D notes; the COST finding below.

## USER rulings in the brief (verbatim)

* ENGINE heuristic-free inside the search window: "Only heuristics in the provider are allowed to interfere with the
  search and there just to prune options."
* "In general, my rule is that we should not be branching on mana. Handling any complexity this brings is the mana
  solver's job."
* Target player: "targeting the player is correct, though the better way to do this is actually allow either and
  heuristically prune the target to be yourself" (direction per ability; prune lives in the provider).
* The idle pass must remain at every search root. No unbudgeted-only changes. MTG_* flags only via EnvOn. Every effect
  in BOTH worlds.
* Never rewrite cards.json with json.dumps -- edit textually. Every clause implemented or bracket-noted with WHY; any
  deferral is PROVISIONAL and goes in the report.
* Never touch references/, other worktrees, or the primary checkout. No `timeout` anywhere. No mulligan/value-leaf
  generation, no smoke/regression tiers. NEVER push phase-1-2-deck-analyzer; no push_queue.
* Context cap: at ~250K hand off (this file).

## Running jobs

None after this agent exits (the unit build task is a child of its session and is terminated with it). Scratch:
`/workspaces/MagicDeckTester/build/scratch/claude-planeswalkers/` (c2-*.log, sanity-c2/, g7*/, dg*/, dh*/).

## Measurements so far

* Sanity d3 b20 seed 31 x8: 5/5 finished won (T6 x3, T7 x2); Teferi -3 cast-turn draw then cast Nissa the same main
  (site-10 continuation), Teferi +1, "-- return nothing", Narset -2 x2, Elspeth +1, Chandra +1, Vraska -7 seen; then the
  run was aborted by box_lane's RSS cap (12 GB = 2 slots x 6) with gi 2/4/7 (bottoming-heavy) in flight.
* COST, seed 38 gi 7 (hand Teferi + Narset + Chandra after a mull to 5, a 4/4 spawn on T3), MTG_DECISION_PROGRESS,
  pre-keep-table bottoming playouts: C1 binary (same cards.json) whole game 171 s / 2.20 M units; C2 binary 645 s / 5.71
  M units over its first 225 decisions, killed. First 60 decisions: 1.26 M vs 0.33 M units (3.8x); with
  MTG_BP_HAND_ENTRY=0 on both 0.99 M vs 0.33 M (the site-10 marks ~1/4 of the increase); with MTG_ETBDIG_AXIS=0 too,
  first 40: 0.46 M vs 0.26 M. The rest = Teferi -3 / Chandra -X options and their cast variants. All completeness items;
  no lossy cut taken. Candidate SOUND collapse for the cost work: Chandra -X sub-lethal X is wasted unless another
  creature-damage source can act the same turn (deck-content dependent, not taken).
