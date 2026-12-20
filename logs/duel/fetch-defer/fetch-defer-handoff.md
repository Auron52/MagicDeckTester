# DUEL-FETCH handoff (wip/duel-fetch-defer, worktree .claude/worktrees/duel-fetch-defer)

Branch from origin/feature/control-mode (c40293560). May push `wip/duel-fetch-defer` only; never feature/control-mode or
phase-1-2-deck-analyzer. Commit with `git commit -- <paths>` (never -a); trailer
"Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Builds / units / single games ONLY via
`bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- <cmd>`; no `timeout`; wait on PID / DONE markers (never pgrep -f).
Scratch: build/scratch/duel/fetch-defer/; findings: logs/duel/fetch-defer/findings.md (draft: fetch-path section done).

## USER rulings (VERBATIM)
1. "That isn't entirely correct. Sometimes you want the dual for future turns."
2. "But, if you already have the other colours you need in hand or board or additional fetchlands that can get them we can defer it as needed."
3. "As long as we don't need them all at once anyway."
4. "In decks with more than 2 colours you much more often need to get multiple shocks taking 6 or more damage."
5. "Five Colour would be a good example where you can only rarely afford to get a basic."
6. "We may need to fiddle with the existing heuristics for 1v1. It's important that we don't just take the goldfish heuristics at face value. The existing five colour heuristic does not consider life loss."
7. "Or rather, we should have both, goldfish should maintain the existing one and five colour should occasionally grab basics to minimize life loss."
Coordinator asks: lever MTG_DUEL_FETCH_DEFER default OFF (heuristic; A/B + USER per-deck approval, agent does not adopt);
goldfish byte-identical; 3-colour unit test (Five Colour hand/board, several shocks taken); report how often Five Colour
picks a basic (lever on, a few lane games) -- should be rare; list other life-blind goldfish land/mana heuristics
(pain lands, shock pay-vs-tapped) for the duel audit (list only).

## DONE (commit dc7af1bf8, "WIP, not yet compiled")
* heurarm slot DUEL_FETCH_DEFER / "MTG_DUEL_FETCH_DEFER" (src/ai/HeuristicArm.h).
* duelprov::DuelFetchDeferOn / DuelFetchDeferBasic / DuelFetchDeferFront (src/ai/duel/DuelProviders.{h,cpp}): basic
  over a pay-life shock iff (1) COVERAGE of the shock's extra hand-asked colours by board / hand land / remaining fetch
  reach, (2) SIMULTANEOUS NEED: every hand spell set, at its first castable turn k (one land drop per turn; held fetch
  available now; fetches take distinct library copies; past known lands one unknown draw scored at its WORST hand-asked
  colour), max pip matching with the basic now >= with the dual now. Caps: >10 spells or >7 future drops -> dual.
* RuledFetchPrune(..., const CardDefinition* fetch = nullptr): after the (b)-false branch, lever on -> keep the deferral
  basic. Applies pressured or not (DEFAULT I TOOK; surface to USER: WP21 (c) takes the shock vs non-pressuring decks).
* DecisionProvider::DuelFetchTargets gains `const CardDefinition* fetch`; DuelBase passes it; NarrowOnPlayFetch passes &land.
* DuelRunner EndOfTurnFetchCracks: t_fetch_off_turn now also wraps OnPlayFetchCandidates (only reader besides
  NarrowOnPlayFetch is the new code -> lever-off byte-identical).
* FiveColourDuel::FetchCandidates override -> DuelFetchDeferFront (duel side, lever on, not off-turn: a deferral basic
  moves to the front of the doctrine's list; width stays top-1).
* test/unit/test_duel_fetch_defer.cpp (+ CMakeLists.txt): deal-080 T1 (Forest on / full fan off), needed-now, not twice
  at once (Wave WW + Wild Growth), no deferral path + non-shock dual, goldfish unchanged (EE + Five Colour), Five Colour
  T1-T3 shocks + rare basic (T4 Tarn -> Island). Expected values hand-traced; NOT yet run.

## RUNNING
* Lane build: PID 769223 (`box_lane.sh --slots 2 --cap-gb 8 -- ./build.sh` in the worktree; wrapper subshell 769222),
  log build/scratch/duel/fetch-defer/build1.log, DONE marker build/scratch/duel/fetch-defer/build1.DONE ("rc=N").
  Queued behind ~13 lane jobs at 11:25 UTC 2026-12-20. Leave it running.

## REMAINING, in order (after build1.DONE)
1. Fix compile errors if any (rebuild via lane). Run units via lane: build/Release/mtg-test (worktree build is a symlink to
   build/wt/duel-fetch-defer); at least `-tc="DUEL-FETCH*"` and `-tc="WP21*"`, then the full unit suite. Adjust tests only
   if the hand trace was wrong (say so), not the rule.
2. Lane single games (worktree binary, `--threads 2`, cards-json of the worktree, --game-trace-dir):
   build/scratch/duel/fetch-defer/single080.json = FD080_off, FD080_on, TTC__merfolk__080 (plain replay; byte-identity
   check: its [duel] a_digest must equal 5699c450f281d1ec, winner A round 6, as in
   build/scratch/duel/threat-tiers/ab/batch.err -- that ran on wip/duel-threat-tiers with levers off; control-mode differs
   only by Knight Exemplar 6e7432a02). Report what deal 080 does with the lever on (T1 fetch target, result).
   M-arm flags (MER2/MER3/THREAT_ORDER) exist only on wip/duel-threat-tiers -> not replayable here (say so).
3. build/scratch/duel/fetch-defer/fivecolour.json (12 jobs: Five Colour vs Merfolk, 6 deals, lever off/on): count fetch
   targets basic vs shock per arm from the duel traces (compare.py's census logic; FETCH/BASIC/SHOCK sets need Five
   Colour's names: fetches Heath/Foothills/Verdant/Misty/Tarn, shocks SG/Tomb/Pool/Vents/Shrine/Crypt).
4. Snapshot the tested binary: cp to build/scratch/duel/fetch-defer/bin/mtg.fd, write bin/mtg.fd.src (commit hash).
5. Finish logs/duel/fetch-defer/findings.md; final commit; push wip/duel-fetch-defer.
6. Report to parent: rule location (file:line), decks reached (EE via RuledFetchPrune; Five Colour via its duel hook;
   NOT reached: Cyclone (own doctrine, <=2 targets, no basic+shock pair), Anti-Lifegain/Modern RW Burn, Morph, Boars,
   Sea Creatures, Landfall(s), in-plan activation of a held fetch), units, byte-identity, deal 080, Five Colour basic rate,
   shock pay-or-tapped finding (below), A/B paths, hashes.

## FINDINGS so far
* Shock pay-or-tapped in duels: a hand shock enumerates pay/tapped pins, DuelLandTimingFold keeps PAY only when the tapped
  twin cannot make the same actions (needed-now rule); a fetched shock cracked on our turn always pays (engine rule, life >
  2); the end-of-opponent's-turn crack fetches tapped. Not the same rule as DUEL-FETCH; not changed.
* Five Colour doctrine premises (goldfish): rank enables_now, untapped, accel_new, spell_new, breadth, soft_new, depth,
  colours; no life term ("A shock pays 2 life for the privilege, which the engine's own entry choice already weighs");
  basics only Mountain + Island; width 1.
* Duel decks 3+ colours with fetch+shock: Anti-Lifegain, Beasts, Creature Giving, Five Colour, Minotaur, Morph, Cyclone
  (BRU; in review set 1, side B). EE scans as GUW only via the hybrid {W/U}; plays G/W.
* Other life-blind goldfish land/mana heuristics for the duel audit (list, not yet complete): MTG_FETCH_RANK_PIPS base
  rank (shock over basic, no life term); Boars shock-first; Five Colour doctrine; fetched-shock always-pay; check pain
  lands (City of Brass etc.) payment order in ManaPayment -- not yet looked at.

## PREPARED (not run; parent runs under both locks)
* build/scratch/duel/fetch-defer/make_manifest.py -> ab/manifest.json (200 jobs: EE side A vs stompy/merfolk/cyclone/burn,
  25 deals each, seeds A 8800001+, B 8810001+, gi 800+, FDOFF/FDON flags block).
* build/scratch/duel/fetch-defer/run_ab.sh (flock claude_box.lock + control-mode/BOX.lock, MTG_PGO=0,
  MTG_RSS_CAP_GB=20, --threads 24, binary bin/mtg.fd -- create it in step 4, --resume, ab/batch.DONE).
* build/scratch/duel/fetch-defer/compare.py (paired delta per opponent + fetch census from traces).
