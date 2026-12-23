# duel-deluge2 handoff (2026-12-22, agent #1 at ~230K context)

Worktree `.claude/worktrees/duel-deluge2`, branch `wip/duel-deluge2` (from `origin/wip/duel-int` 44e12994f).
Scratch: `/workspaces/MagicDeckTester/build/scratch/duel/deluge2/`.

## USER rulings (verbatim, 2026-12-22; docs/design/duel-open-questions-2026-12-22.md "Answered")
(A) Q13: "Q13. Yes, they should be on, though the cycle one is kind of lacking. (we should just not put it back if we
need to waste our cycler to get it) As such it is more arguable. For Fetch I don't think that rule is quite enough.
Having a known Deluge in the top few cards should be enough. Arguably we could be even more aggressive when life is
unimportant and just get black when we aren't starved for other colours and can afford to do so."
(B) Q11 S2 (Apex Altisaur): "S2 Yes, we need to implement this. Typically we try to kill enough that our creature
doesn't die (and potentially even try to mitigate the possibility of finishing it with burn where that can happen."
Also standing: USER 2026-11-11 (goldfish Altisaur): "They do have creatures, but we would always decline the ability
since killing them is useless".
Brief rules: do NOT flip MTG_DUEL_DELUGE_RANKS/_LTP/_FETCH/_CYCLE (another agent does, on wip/duel-int); do not adopt
any default; build only `bash scripts/box_lane.sh --slots 2 -- env -C <worktree> ./build.sh`; no timeout; no big job
(the box is held by an A/B); push only wip/duel-deluge2 (never feature/control-mode / phase-1-2-deck-analyzer);
`gh run watch <id> --interval 60` in the background after pushing src.

## Done (commits on wip/duel-deluge2)
* 269c90877 -- Q13 Deluge:
  * `MTG_DUEL_DELUGE_PUTBACK_GUARD` (heurarm DUEL_DELUGE_PUTBACK_GUARD, DEFAULT ON, an amendment of RANKS: read only
    through the RANKS level, inert while RANKS is off / in goldfish). `CycDelugeGuardLive` (DecisionProviders.cpp,
    beside CycInertNeed): our turn + opposing creature + a creature cycler in hand + {2}{B} castable now (untapped
    mana lands, a fetch counts as black, the open drop with an untapped land in hand) + life >= 2. Live -> a Deluge's
    keep need = kCycFreeCycler + 1 (251; also over the bucket keep-need model), the put-back scorer charges it its FULL
    need even at p <= k, and a Deluge never counts as a lost go-off piece. Keyed in CantripOrderKey (0x100 bit).
  * `MTG_DUEL_DELUGE_FETCH_KNOWN` (heurarm DUEL_DELUGE_FETCH_KNOWN, DEFAULT ON, amends FETCH): a Deluge KNOWN
    (Library::KnownAt) within `CycloneDuel::DelugeReachDepth` (1 for the next draw + Brainstorm/Brainsurge draw + Ponder
    look 3 + 1 per creature cycler) counts as in hand. Life-danger half = a HOOK comment in
    CycloneDuel::FetchSearchCandidates only (owned by wip/duel-lifedanger).
  * Tests appended to test/unit/test_duel_deluge.cpp ("Q13 MTG_DUEL_DELUGE_PUTBACK_GUARD ...", "Q13
    MTG_DUEL_DELUGE_FETCH_KNOWN ...").
* 2e7893595 -- Apex Altisaur:
  * cards.json: params `etb_fight_up_to_one_opp_creature`, `enrage_fight_up_to_one_opp_creature`; template KEPT
    `vanilla_creature` (goldfish main-phase class / folds read the template); note rewritten.
  * SpellEffects.h (after ResolveFight): AltisaurPin ("AF<n>.<n>", "AF" = decline), AltisaurFightLegal,
    AltisaurFightChains (DFS, identity fold by AltisaurFoldKey, end-board dedup, deaths without triggers),
    AltisaurFightChainsOnEntry, ResolveAltisaurFights (pinned chain link by link via ResolveFight; human: modal chooser
    then target chooser per link; unpinned: provider's AltisaurFightsUnpinned ? front : decline, counting
    g_altisaur_unpinned_in_window). Hook in FireOwnEtbTriggersBody before the Breaching Dragonstorm block.
  * DecisionProvider.h: struct AltisaurChain; hooks AltisaurFightChainOrder (ORDER/RESTRICT), AltisaurFightsUnpinned
    (base false). DuelBase.h: order = burn-safe survivors (self_left > AltisaurBurnReach = max direct_damage `damage`
    in the opponent decklist) / survivors / deaths, then killed_value desc, killed desc, damage asc, shorter.
  * TurnSolver.cpp: cast post-pass after the R2-49 opposing-ETB pass (decline + one variant per chain; base keeps
    the empty pin); #AF in both plan signatures (gated on an AF pin, so goldfish keys never move); main-phase class
    Both for the cast in a duel.
  * CardDatabase.{h,cpp}: params, kSafe + walk-inert lists. CMakeLists: test/unit/test_apex_altisaur.cpp (new).
* Syntax-only compiles PASSED: CycloneDuel.cpp (pulls SpellEffects.h, DuelBase.h, DecisionProvider.h),
  test_apex_altisaur.cpp, test_duel_deluge.cpp. NOT yet checked: TurnSolver.cpp, DecisionProviders.cpp (queued).

## CI (Windows) -- the first real compile verdict
* Run 51002371171 (d9c4a8be0): Release BUILD PASSED on MSVC (TurnSolver.cpp, DecisionProviders.cpp included); unit tests
  4872/4873 -- the one failure was a TEST bug (test_apex_altisaur.cpp: the two "identical" 2/2 bodies had distinct names,
  and AltisaurFoldKey keys the name). Fixed in 682382af3 (same-statted bodies share a name); re-run 51013993116 watching
  into build/scratch/duel/deluge2/ci2.log. All Q13 / WP-C1 Deluge tests passed on Windows.

## Update (agent #1, ~255K, stopping)
* CI re-run 51013993116 on 682382af3: GREEN (Windows build + all unit tests).
* Local DecisionProviders.cpp syntax check: clean (one pre-existing Alchemist enum warning).
* LOCAL BUILD DONE (EXIT 0): binaries in /workspaces/MagicDeckTester/build/wt/duel-deluge2/Release/{mtg,mtg-test}.
* Targeted unit run (Altisaur, Q13, WP-C1, Toxic Deluge) via the lane: log
  build/scratch/duel/deluge2/units_targeted.log: PASSED locally, 18/18 test cases, 3703/3703 assertions.
* PARENT COMPARISON BINARY: /workspaces/MagicDeckTester/build/wt/duel-int/Release/mtg (worktree duel-int, HEAD:src
  fa9b7cfce = this branch's base 44e12994f:src, so it is the exact pre-change engine).
* NEXT = remaining steps 2-6 below (full unit suite, smoke digests on Stompy Surprise / Breaching Dragonstorm /
  Unpredictable Cyclone rows at <= 2 slots through the lane vs the parent binary, then the duels).

## Running jobs (historical)
* DecisionProviders.cpp syntax check via lane: marker `build/scratch/duel/deluge2/syn_dp.DONE`, log `syn_dp.log`
  (empty log + EXIT 0 = clean).
* FULL BUILD via lane (queued behind ~10 lane jobs, hours): launcher PID 1473112 (`build1.sh`), log
  `build/scratch/duel/deluge2/build1.log`, marker `build1.DONE` ("EXIT <rc>").

## Remaining, in order
1. On build1.DONE: fix any compile error (most likely spots: TurnSolver main-phase hook uses `p`/`state` -- check the
   enclosing function's names; DecisionProviders.cpp guard helper placement/namespace). Rebuild through the lane.
2. Unit tests: `build/wt/duel-deluge2/Release/mtg-test` (or via the worktree's `build/Release/mtg-test`)
   `-tc="*Altisaur*,*Q13*,*WP-C1*,*Toxic Deluge*"` then the whole suite.
3. Smoke digests vs the wip/duel-int binary (goldfish MUST be byte-identical). Expected goldfish movers: none. Things
   to suspect if Stompy / Breaching Dragonstorm move: a generic params-empty reader of Altisaur's cards.json entry.
   DefHash (template+params, oracle stripped) moves for Apex Altisaur: only keep-table GENERATION reuse reads it
   (ExhaustiveKeep card_defs), no play-time reader.
4. Duels (small, through the lane, <= 2 slots): Cyclone vs EE with MTG_DUEL_DELUGE_RANKS=1 (guard default on) vs
   RANKS=1 MTG_DUEL_DELUGE_PUTBACK_GUARD=0, and FETCH=1 with/without FETCH_KNOWN; Stompy vs EE and vs Merfolk (Altisaur
   fights: grep play events "fights"), compare traces with the wip/duel-int binary. Watch the branching cost of the
   Altisaur fan (chains can be dozens on a wide board).
5. Push wip/duel-deluge2 (if not yet), `gh run watch <id> --interval 60` in the background; report Windows result.
6. Report to the parent: movers with numbers; USER questions below.

## Open questions for the USER (state with numbers once measured)
* Altisaur put paths (Natural Order / Call of the Wild / Ghalta) take the provider's front chain unsearched (the
  R2-49 Vial-put precedent). A searched put-path fan needs a plan-level pin (the Prophets champion_pins plumbing,
  ~25 sites). OK as is, or build the fan?
* Enrage from combat damage / opposing burn is not raised (no dealt-damage event for this card in the duel combat /
  burn paths). Needed?
* The Altisaur chain fan is ORDER-only (complete). A dominance restriction (drop a chain whose kills are a strict subset
  of another surviving chain with >= toughness left) is NOT proven sound; propose it only with an A/B.
* Guard / FETCH_KNOWN default ON as amendments of the USER-ruled-ON RANKS / FETCH: confirm (numbers owed).

## ADDENDUM (parent, 2026-12-22): answers to the three questions

1. Altisaur entering by a PUT taking the provider's top chain unsearched is a greedy pick inside the search window,
   which CLAUDE.md's NO-GREEDY hard rule forbids (only the playout beyond the horizon may pick). Not a USER question:
   build the searched version (the plan-level pin). If it is a big change, do it as its own commit after the cast path
   is validated. Note the same defect in the duel Aether Vial put (pre-existing): record it in the handoff for the
   Vial agent (logs/duel/vial/vial-handoff.md in the duel-vial worktree), do not fix it here.
2. Enrage from combat damage and from the opponent's burn is part of the card, so implement it (completeness, no
   lever): blocks, being blocked, and burn all trigger the fight, still "up to one target", searched where the search
   reaches it.
3. Both Deluge levers default ON: fine, they implement the USER's own Q13 wording. Bring the A/B numbers back anyway.
