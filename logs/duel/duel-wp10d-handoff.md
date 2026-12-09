# WP10d handoff (agent for parent session 9343bb0f, 2026-12-09; stopped at ~292K context on the coordinator's request)

## Done (branch wip/duel-wp10d, worktree .claude/worktrees/duel-wp10d)
* COMBINED 10b+10c BASE = `048f4f8bf` (origin/wip/duel-wp10b 1b354fab8 + WP10c 92b0f2127..a0e96f40b cherry-picked:
  24add86b9, c6a838a9c, aecced7ae, 6ea1dc99c, 9c2f26a94, plus 048f4f8bf fixing the merged doc notes). Conflicts: only
  CMakeLists.txt (both test files kept) and the WP10 doc row (both notes kept). Code merged cleanly. Not yet built/unit-tested.
  A detached worktree `.claude/worktrees/duel-wp10d-base` (048f4f8bf) exists ONLY to build the old-arm binary
  (remove with scripts/safe_worktree_remove.sh when the A/B is done).
* `f7d54e65f` WP10d WIP code (NOT compiled yet; a -fsyntax-only check was queued in the small lane):
  - DuelResponse.h: Option gains `tax` (tax counter), `spell_def` / `spell_number` (the option is a spell);
    CounterCtx gains `payer_can_pay(n)` and `responder` (Y's own state).
  - DuelResponseHooks.h: new window `DrawStep` (last in the enum, kWindowCount 6); GameEngine.cpp opens it after the
    draw (before Main1); GenericWindow's continuation for it = ResumeAt::Main1; test_duel_wp10a.cpp switch case added.
  - GameState::noncreature_cast_lock (Ranger-Captain), reset in GameEngine::UntapStep and TurnSolver's turn advance
    (lockstep); ManaPayment.cpp CtrlInjectSpellTax returns 99 for a noncreature spell while locked (priced out).
  - OpponentResponses.cpp section 5 (card-driven, in every DuelBase menu; EE's override calls CounterMenu too):
    Counterspell (Graveyard), Drown counter mode (MV <= caster's graveyard), Remand (Hand + Y draws), Sink spell mode
    (Hand; works vs can't-be-countered), Hexcatcher (sac a Merfolk, one per name tapped-first, tax 1; flash-from-hand
    variant only when none on the battlefield), Wanderer (instant/sorcery, tax = projection power), Boros Charm
    indestructible vs destroy spells (Calming Verse, FoV), Ranger-Captain (DrawStep / BeginCombat / AfterCast,
    resolve sets the lock). Hexcatcher/Wanderer/Ranger recognised BY NAME (their abilities are not in cards.json:
    goldfish omits them; no cards.json change, so no goldfish digest moves). Burn options now carry spell_def.
  - opresp::Answers (DuelBase::DuelCounterMenu): the active side's counters to the responder's SPELL (hand counters,
    Charm vs destroy spell; Hexcatcher/Wanderer only when payer_can_pay is false).
  - DuelRunner.cpp: GenericWindow adds X's "pay {N}" answer to a Y tax counter when X can pay (searched; pass = don't
    pay); FovCounterStep (R2-15) after each Force of Vigor choice in the cycle, combat and end-step windows: when X has
    answers, SearchResponse over {pass, the chosen Force} x {X's answers}; CastFov(answer) counters it (cost stands,
    answer's Y-side op e.g. Remand back-to-hand queued in owner_ops). DuelChannel: FovCycleResolve extracted from
    SearchFovCycle (byte-identical refactor intended).
  - test/unit/test_duel_wp10d.cpp (12 cases; added to CMakeLists).

## Remaining, in order
1. Syntax check DONE (2026-12-09, after the stop): 0 errors in all 8 changed TUs (OpponentResponses, test_duel_wp10d,
   DuelRunner, DuelChannel, EnchantedEveningDuel, ManaPayment, GameEngine, test_duel_wp10a); the only warnings are
   pre-existing (e.g. DuelRunner.cpp:1530 %d with std::optional, from 258c17975). TurnSolver.cpp was not checked
   (a one-line reset). Link / unit errors are still possible.
2. Launch `nohup bash build/scratch/duel/wp10d/chain.sh &` (build under BOX.lock -> bin/ freeze -> build.DONE ->
   full units -> identity (23 goldfish/control jobs vs wp10a/identity/gold -> identity_result.txt) -> new arm
   ab/new via ab.sh). Fix unit failures, rebuild if needed (chain is re-runnable; delete build.DONE first).
3. The OLD ARM (old_arm.sh, PID below) waits for base_units.DONE AND build.DONE AND wp10c/READY.txt, then runs
   ab.sh old with base/mtg. Two separate batches (one binary per arm; a single pooled manifest cannot hold two
   binaries) -- report this deviation. Manifest: build/scratch/duel/wp10d/ab/manifest.json = wp9 screen minus
   Breaching (840 duels). WP10c's 900-duel arm took ~2.5 h.
4. `python3 build/scratch/duel/wp10d/perdeck.py` (per-deck table, byte-identity per deck, flips). Decks with none
   of the cards (AL, Burn, CG, Dragons, LFE, Giants, 1DB, PD, Stompy) must be byte-identical; check MRW too (Charm).
   Replay and attribute every flip (`[duel-resp]` lines, MTG duel log).
5. READY.txt (binary sha, commit, HEAD:src) in build/scratch/duel/wp10d/; WP10d note in the WP10 row of
   docs/design/duel-audit-round2.md (and R2-15 status); push wip/duel-wp10d only.
6. Report cast-order notes (A6): EE's profile has NO per-deck cast order (generic/search); its search does not see
   opposing counters (only the window reacts), so baiting (cheap enchantment first vs UC Remand / Merfolk Hexcatcher /
   Spirits Wanderer / Mill Counterspell) and holding {1} up vs Hexcatcher (the deferral audit's "tax-counter exception
   on EE's side") are unmodelled -> information for a later USER review, no change made.

## Known gaps / defaults taken (report)
* One-level: an answer is never answered; Remand's draw and a flashed Hexcatcher are booked in `pay` (stand even if
  the counter were countered -- no deck can counter it today).
* Hexcatcher/Wanderer tax vs Y's Force: offered only when Y cannot pay (Y would pay: mana has no other use).
* Boros Charm double-strike mode and combat use not offered; Charm vs FoV treated as countered (destroys nothing).
* Ranger lock = unpayable price (99 generic) on noncreature spells, not a cast-legality gate.
* Drown's destroy mode not offered (counter mode only). Sacrificed lords: other projections re-baked (PutResolve).
* Mill (Counterspell, Drown) is not in the screen manifest: unit-tested only.

## USER rulings (verbatim)
* A4: "Yes, they should both act as duel decks, which means that technically Mill should be able to counterspell or
  kill things. We should work to make that work well."
* A6: "Cast order is probably okay, though with counterspells we'll have to give it a double-check. It is trickier
  there just because sometimes you want to bait the counterspell. But casting cheaper stuff is somewhat reasonable in
  most of those cases and our orders tend to lean that way, so it might mostly be okay. The only exception perhaps
  would be crucial cards going early when they can wait a bit." -> do NOT change cast orders in WP10d.

## Running jobs (as of stopping)
* base.sh PID 2581386: builds 048f4f8bf in duel-wp10d-base under BOX.lock (queued), freezes base/, full units.
  Markers base_build.DONE | base_build.FAILED, base_units.DONE (base_units.log).
* old_arm.sh PID 2585413: waiting loop (see step 3); marker ab/old/DONE | ab/old/STOPPED | ab/old.STOPPED.
* syncheck (box_lane, 1 slot) -> syncheck.out ends with SYNCHECK-DONE.
All under /workspaces/MagicDeckTester/build/scratch/duel/wp10d/.

## DONE (2026-12-09 ~19:45 UTC, second agent)
* Syntax check clean; chain ran: units 4628/4628 (base 4616/4616), identity 23/23, both arms 840/840.
* Per-deck (perdeck.py): EE 37.5% -> 36.9%, 0 gains / 5 losses (Merfolk 4, Spirits 1), all attributed via replay
  (replay.sh, replay/flips): Hexcatcher counters Opalescence (e056, e080), Hexcatcher counters a pitched FoV (e070),
  EE pays Hexcatcher's {1} tax and loses its end-step sweep mana (e043), Wanderer counters a pitched FoV (spirits e007).
  Cyclone 10 games moved, no flips; every other deck byte-identical (Critter: Ranger offered 12x, taken 0).
* READY.txt written; audit-doc WP10 note + R2-15 DONE committed; base worktree removed.
