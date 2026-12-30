# Grozoth G15 handoff (2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md`, section **G15**. Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g15/` (below `$G`; G14's is `g14/` = `$S`).
Binary `$G/mtg.tb` = src `9b13b4441` (EMPTY_FIRST deleted, graded tie-break on plan.value, root dump prints grade).
`$S/mtg.bpef` = the G14 binary (NOWIN without the tie-break; EMPTY_FIRST present, default off).

## Done (commits)
- `9b13b4441` (1) `MTG_BP_EMPTY_FIRST` DELETED (dead agent lever: no deck faster, Cyclone 1 job slower, units 1.08x on
  moved suite rows, Grozoth +28.6% / +19.5%; net win turn 0). (2) `GradeBetterP`: the graded no-win update ranks by win
  turn, grade, then plan.value on an equal valid grade (the fallback's own order) at nine node sites (the single-main
  boundary fan keeps first-reached). Fixes `cyclone_putback_unusable_before_redraw` (FAILED on mtg.bpef with NOWIN on,
  PASSES on mtg.tb). `MTG_NOWIN_LINE=0` byte-identical by construction. (3) `MTG_FS_ROOT_DUMP` prints `d<depth>` + `tb=`.
- `e11c18f5e`, `8f541debf` ledger: A/B table, repro check, mechanism, tie-break, EMPTY_FIRST census, d8 b0 recovery.

## Results
- Held-out NOWIN A/B (`$S/c3`, mtg.bpef, 14 decks x 2 formats x 32, seeds 8008001+gi): play moved only on Buyback (3),
  Buyback 2HG (6; gi22 no-win -> T6, -93), Creatureless Burn (1 slower) / 2HG (2), Keep Mana (1 slower), Keep Mana 2HG
  (1 slower). Units new/old: Buyback 0.713, Buyback 2HG 0.630, Creatureless Burn 0.866 / 2HG 0.860, Coin Flip 2HG 0.970,
  Storage Lands 2HG 0.972, Gods 0.997 / 0.998, Keep Mana 1.031 / 2HG 0.997, Wellwisher Elves 1.002 / 1.004, Sea 2HG 1.001,
  Hydras 2HG 1.0003; all else 1.0000.
- Repro check: seed 8008002 gi1 IS game 1 (BatchRunner: seed+k, game_index+k); units match c3 exactly.
- Keep Mana gi1 mechanism: T1, every graded root child ties (tb 18,000,000, val 0); only d5 saw a win (Breeding Pool +
  suspend Search for Tomorrow, T8 tail estimate); the completed d6 pass returned no-win for all, first-reached (pass)
  committed. Old won T8 only via the fallback's FRESH-budget second search. Creatureless Burn gi31: T2 Magma Jet +
  Fireblast a turn earlier than old; same life, the scry timing reshuffles every later draw.
- **d8 b0 recovery (`$G/rec`, mtg.tb): all three recover, both arms identical** -- Keep Mana T8, Keep Mana 2HG T8,
  Creatureless Burn T7.
- Scenarios on mtg.bpef: 796/797 (the Cyclone fixture above, now fixed on mtg.tb).

## Running at handoff
- `$G/chain6.sh`, bash PID **1444976** (detached): rec DONE (rc=0) -> `./build.sh release -- --target mtg-test-g14`
  (`$G/build_test.log/.done`) -> `$G/mtg-test-g14` run (`$G/unit.log/.done`) -> full scenarios on mtg.tb
  (`$G/scen.log/.done`) -> `$G/chain6.DONE`. Do NOT edit src until build_test.done exists (the unit build compiles the
  worktree source = 9b13b4441). Arm a waiter: `kill -0 1444976` / `$G/chain6.DONE`.

## Remaining, in order
1. chain6: unit + scenario results; fix anything red first (the unit case "a no-win decision returns its graded line"
   may need updating if its fixture had an equal-grade tie with unequal plan values).
2. Re-run the NOWIN-ON arms on mtg.tb in ONE pooled batch (2 threads): c3's 28 `__new` A/B jobs, `$S/bi/bi.json`'s 206
   `__new` jobs, `$S/bi5/bi5.json`'s 150 `__new` jobs (rename `__tb`), plus the gate (`$S/gate/gate.json`, 200 games).
   Pair with the existing old arms (NOWIN=0 is unchanged on mtg.tb). Every slower game -> d8 b0 recovery.
3. Gate: `$S/gate/gate.py` (point `new` at the new logs): units ratio + se, ms, avg win turn, top-5 share; Grozoth vs
   G12 gate100. G12's reading was 0.934 +- 0.134 (need ~30% fewer Grozoth units for 0.65).
4. Report the NOWIN default: recommend ON (every slower game recovers at d8 b0; the old arm's wins were the fallback's
   second budget). The aggregate bar reads +91 on Keep Mana / Keep Mana 2HG / Creatureless Burn at 32 games on mtg.bpef --
   re-read it on mtg.tb (step 2).
5. GT-moving decks for the parent's landing accept (see list below).
6. **NEXT WORK ITEM (USER 2026-12-27): the breakpoint roadmap + the bounced-land exemption**, now AHEAD of "last", after
   the no-win fix and the Keep Mana g1 root cause close.

## GT-moving decks (for the parent's landing accept; play or units)
From census 1/2 + the A/B on mtg.bpef: play moves on Buyback, Buyback 2HG, Creatureless Burn / 2HG, Keep Mana / 2HG
(A/B seeds; tier rows were play-identical); `.units` move on Storage Lands (+2HG), Fluctuator (+2HG), Buyback (+2HG),
Gods (+2HG), Accomplished Alchemist (+2HG), Coin Flip (+2HG), Keep Mana (+2HG), Hydras 2HG, Maze's End (+2HG), Beasts
2HG, Sea Creatures 2HG, Creatureless Burn 2HG, Mirrorwing 2HG, Wellwisher Elves (+2HG), and Cyclone (scenario fixed;
its tier rows need checking under the tie-break). The tie-break (mtg.tb) can add decks: take the final list from step 2.
Grozoth is not in the suite. The full smoke/regression accept is the parent's landing step.

## Open questions for the USER (surfaced, not blocking)
- Carried: unit pricing of post-apply duplicates -- the USER's.
- (BP_EMPTY_FIRST is no longer a question: deleted as a dead agent lever per the coordinator.)

## USER rulings (verbatim)
NEW, 2026-12-27 (via coordinator), on moving the breakpoint roadmap and the bounced-land exemption ahead of "last":
- "3. Let's try them out."
Coordinator: "Make the roadmap + bounced-land exemption the NEXT work item, after the no-win fix and the Keep Mana g1
root cause close." Earlier words restated by the coordinator as still applying: "Yes, that simplifies things for now. We
might want to try allowing replay of any bounced land without a breakpoint…" / "But this is a follow-up step." /
"Yeah, I can't see a great reason for the additional breakpoints on additional lands… It would be great if it actually
helped decks like Blood Sun and Maze's End which are difficult cases."

Copied from g14-handoff.md:
From the G12 brief (2026-12-26 / cache):
- "We can't break "the hit charges what a miss would" for the shared cache. That was an intention design decision to
  keep games consistent everywhere."
- "I consider it a bug if we have to open main 2 just to reconsider options."
- "Unless it is truly something relevant to going after combat … it should be either considered by the original line
  or after a breakpoint. We often seem to use the second main as a crutch to fix issues with our line or breakpoint
  handling."
Carried from g11-handoff.md (verbatim there; copied):
- "Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any decks
  that have cards that allow more than one. If we don't allow this then what is the reasoning and how to we avoid
  issues?"
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands. We could potentially even
  allow additional lands when an exploration or fastbond is played in the line. But yes, the question is whether doing
  it this way is an actual positive. I would initially expect that to be the case since it avoids reconsidering
  cards. It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
- "But this is a follow-up step." (the broad bounced-land exemption)
- "The 0.65 is preferably wall time, but on this box we should use work units because of contention." (2026-12-26,
  via the G10 brief) -- gate on units, report ms beside them.
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY = Grozoth d5 b20 (no profile) vs Hinata
  shipped (value_play d5 b30), interleaved, real-game cost only; d3 vs d3 secondary.
- THE GOAL: "real-game cost at most 0.65x Hinata. Real game means excluding the new deck's bottoming (mulligan trial)
  cost. Only the USER grants exceptions, and agents never propose one."
- Breakpoint minimisation (LAST): "I would also be curious as to whether we need the ability breakpoints after landing
  or if we should add all of that to the plan at the start. This item can wait until last, but really the only 100%
  required breakpoints are for cards going into hand, particularly those that are unknown. For now we can keep it
  limited to cards going into hand and abilities and then consider whether we want to integrate the ability option.
  If removing the breakpoints is a big help we could even consider then allowing access to tutored cards or the like.
  I'm not sure this is a good idea or needs to be done, but it is an option if there is headroom to be gained.
  Essentially the only breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in
  clairvoyant goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
  breakpoint pruning, because the complexity of putting together plans can be higher."
- Karoo cycle: "I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does
  because the Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should
  be able to use the land drops there just as generators of mana." / "Though I guess we need to be a bit careful to
  ensure we can multi-play those lands. If they were in hand originally and returned we should be able to play them
  again as part of the same plan or this won't work." / "So that would be as true for the regular land you bounced as
  the bounce land you returned as-is." / "Yes, that simplifies things for now. We might want to try allowing replay of
  any bounced land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could
  be particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
  replaying."
- Coordinator 2026-12-26 (mid G10): "On v2's default: if v2 is a SOUND cover, meaning nothing is unfindable at
  unlimited budget and the deferred wave still fans any plan that fails the check, then by repo rule it is a sound fold
  and defaults ON. It is not a USER-owned decision. ... It only becomes a USER decision if the A/B shows slower games
  that do not recover at d8 b0 ..., or if v2 turns out to be lossy." Also: "Hand off only once you pass ~250K."
- Coordinator (G10 brief): v2 is PLANNED work, not an open question. Re-pricing that only re-prices a finite budget is
  allowed; lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

Added by the G13 brief (coordinator): fixes search-side only; never change mulligan/keep policy or play settings; never
propose a cost exception; gate on units, report ms beside them; don't change unit pricing (open USER question); the
breakpoint roadmap and bounced-land exemption stay LAST.


NOTE: the G13/G14 brief line "the breakpoint roadmap and bounced-land exemption stay LAST" is SUPERSEDED by the
2026-12-27 ruling above.

## Standing brief rules (G15 brief)
- 2 threads total (engine + build; `MTG_BUILD_JOBS=2`), box shared under an 8-thread cap. `MTG_RSS_CAP_GB` on every
  engine run (12 batch / 4 single). No timeouts. Long runs `setsid nohup` + DONE marker + a run_in_background waiter
  (115-min cap, re-arm). NOTE: `setsid nohup ... &` FORKS, so `$!` is NOT the job's PID -- read the real PID with ps.
  Never pgrep/pkill by name; never kill what you did not start. Build only with `./build.sh`.
- No greedy pick in the search window; "do nothing" at every root; a budget may re-price, never make a line unfindable
  at unlimited budget; the shared cache keeps hit == miss; caches never change a decision.
- References commit-only; rebase only; commit locally, never push. 250K handoff (stop 250-350K, never above 400K).
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Fixes search-side only; never change mulligan/keep policy or play settings; never propose a cost exception; gate on
  units, report ms beside them; don't change unit pricing; NOWIN_LINE must end ON by default if validated.
