# One-applier STEP 1 (the in-apply logger) -- report (2026-12-21)

Worktree `.claude/worktrees/one-applier`, branch `wip/one-applier-20261221`. Plan: twin-applier-breakdown report
section 4; step 0: `census-report.md`; design and earlier state: `step1-handoff.md`.

## Result

The search's applier (`ApplyPlanDirect` / `apply_one`) now emits, through the null-by-default `g_apply_logger`, the
game-log / play-digest event stream the executor emits for the same phase. Play is unchanged.

| Proof | Binary | Result |
|---|---|---|
| (1) smoke, logger null (census env unset) | `a88256a38` (final) | ALL PASS 311/311, configs changed 0, play-changed 0 (searched and d0), scenarios 796/796 |
| (2) smoke, census + log capture ON | `a88256a38` (final) | ALL PASS 311/311, configs changed 0, play-changed 0 (searched and d0), scenarios 796/796 |
| (3) log equality among fingerprint-equal phases | `a88256a38` | searched 99.88%, d0 99.77% (single-entry 99.96%); below |
| (4) unit golden test | `a88256a38` | 5/5 cases, 306/306 assertions |

`02b630b89` also passed both smokes (null and census ON: ALL PASS 311/311, 0 changed, scenarios 796/796), and every
intermediate census run (r2 `214031254`, r3 `18be570e4`) was ALL PASS / 0 changed.

### Log-stream equality (census r5, `build/scratch/one-applier/s5-on.jsonl`, 687K phase records; classified output
committed as `step1-r5-classes.txt`)

Share of FINGERPRINT-EQUAL phases whose full event stream is equal (the digest-folded stream share is identical: no
log-only `~` difference is left).

| | phases | r1 (handoff) | r2 | r3 | r4 | **r5 (final)** |
|---|---|---|---|---|---|---|
| searched | 104,277 | 88.54% | 96.80% | 99.37% | 99.86% | **99.88%** (127 differ) |
| d0, all | 563,471 | 91.65% | 97.84% | 99.46% | 99.71% | **99.77%** |
| d0, single-entry phases | 511,225 | | | 99.76% | 99.92% | **99.96%** (203 differ) |
| d0, multi-entry phases (the executor's d0 second pass) | 52,246 | | | 96.53% | 97.73% | **97.87%** (1,111 differ) |

Per deck (r4; r5 only adds the blink line, which lifts edf), only these are under 99%: d0 kittyv3 90.8, edf 93.4, th 96.1, jumbo 98.2, hinata 98.3,
creature_giving 98.5, mazesend 98.9; searched breaching 97.5 (2hg 97.2), edf 97.4, th 97.6, hinata 98.0 (2hg 98.3),
cmcburn 98.5, th2hg 98.6, jumbo 98.6, niv 98.8, cmcburn2hg 98.9.

## What was mirrored this session (on top of the handoff's list)

- Build fix: `TapTargetPumpPaidLabel` is a `TurnSolver::` static shared by both files (`214031254`).
- r3 (`18be570e4`): Treasure Hunt's REVEAL; Land's Edge's per-land ATTACK (K) at the end-of-main fire; the DISCARD
  (cycled card / sacrificed source) and DRAW lines at the searched cycle chain (`cycle_chain_step`) and the playout
  dig loop; Unpredictable Cyclone's walk cast as `free (<replacer>)`; the Remand / Remand-on-Remand cast lines and
  draws (paid rider and Cyclone's take-and-Remand); `cast_draw` draws (Magma Opus); staged cards (Light Up the
  Stage) are not draws; walk / reveal free casts (cascade, ripple, shuffle-reveal, exile-until-nonland) log no CAST,
  as `PushFreeCast` does not; the Combo Off route is one line (the casts it applies inside are silenced); scratch
  probes that play a land on a copy are silenced (`WithPlanLandDrop`, `DropOpenLandEnablesCast`,
  `CostPayableWithLand`, two enumeration probes, `EnumeratePlansWithLandUncachedBody`); the CAST line moved before the
  additional sacrifice / emerge / pitch costs (the executor's order).
- r4 (`02b630b89`): Birthing Pod, Aura swap (single and chain), replicate, Stoneforge/Soulstoke put, Jitte; a
  graveyard cast under a permission source (Gravecrawler, Martyr of Sands) logs the ordinary line, not "(retrace)";
  a spell's resolution DRAW lines are flushed before an inline breakpoint continuation (Treasure Hunt, cantrips).
- r5 (`a88256a38`): Eldrazi Displacer / Emiel blink line; the golden test's compile fix.

## Leftover differences (r4/r5), classified -- not chased

1. **The executor's d0 second pass** (multi-entry d0 phases, 1,186): executor-only events of the second entry
   (`Combo Off` on kittyv3/edf, land/cast ORDER on creature_giving, mazesend, buyback). Structural, known from step 0;
   it goes away when the executor applies through the applier (step 2/3), not by mirroring.
2. **Niv-Mizzet draw-ping loop** (niv, hinata; ~60 searched phases): the executor logs every draw of the loop,
   including cards drawn again after a reshuffle; the applier's hand-diff logs the net new cards.
3. **Hoisted equips** (jumbo, bruna; ~55): the executor logs an equip the mana-unlock hoist already fired at the
   action's plan position; the applier's equip mirror skips hoisted equips.
4. **Typecycling / Reliquary Tower X** (cmcburn triomes, th; ~25 searched): a cycling path still unmirrored.
5. **Breaching Dragonstorm ORDER** (15 searched): event order inside the cascade chain.
6. **Garth One-Eye conjure lines, Falkenrath Pit Fighter, Whispers of the Muse buyback draw** (a few each).
7. Classifier artefacts: `R:cards` FORMAT and `...` labels are the 2400-character cap on `log_exec` / `log_apply`
   (log_eq itself is computed on the full streams).

## Unit test

`test/unit/test_one_applier_log.cpp` builds and passes: `./build.sh release -- --target mtg-test`, then
`build/Release/mtg-test -tc='one-applier*'`: **5/5 test cases, 306/306 assertions** (source `a88256a38`). One compile
fix was needed (`GameEngine::ResolveStack` is private; the test now resolves through `MtgTestSeam::GeResolveStack`).
The golden cases compare the executor's and the applier's tapped streams and digests for every enumerated first-main
plan of a burn board, a cantrip board (Preordain / Brainstorm / Ponder) and a fetch + mana-creature board, wherever the
two applies reach the same zones; the other two cases check the hook is null by default and inside RevealLogPause,
and that an unbound apply logs no CAST / PLAY_LAND line.

## Effect on the 14-20 day estimate

Step 1 took about the time priced, and the result is better than its premise: the applier now reproduces the
executor's log for 99.88% of searched and 99.96% of single-entry d0 phases, so step 2's "every census-equal game
keeps its digest" gate starts from a near-complete stream rather than from a list of missing event kinds. The
leftovers are narrow (items 2-6 are each one mirror of the kind done here, about 0.5 day together) or structural
(item 1, which steps 2-3 remove by design). No change to the 14-20 day range; the lower half is more likely.

Risks carried into step 2 (unchanged from the handoff, plus two):
- `ApplyLogCastTargets` is a third copy of the target switch until step 4; human-chooser branches are not mirrored.
- Targets are computed at the log point (after payment); the executor picks before payment.
- The Remand cost text is computed after the Remand resolves (the executor computes it before payment). Equal for
  the cards in the pool; a cost reducer that changes during the resolution would show as a FORMAT difference.
- The replicate line is logged at the copies' creation (resolution), the executor's at the cast; a cast trigger
  logged in between would reorder them. None seen in the census.

## What step 2 needs

- Bind `g_apply_logger` (ApplyLogScope) to the game's logger around the executor's apply when it switches to
  `ApplyPlan`, and keep `g_reveal_logger` bound as today. Everything inside a search / rollout is already silent
  (RevealLogPause nulls it), and scratch probes are silenced explicitly.
- The census (`MTG_ONE_APPLY_CENSUS=1`) and `log_classify.py` are the regression instrument: run them on any change
  that touches an applier log site.
- The d0 second pass (leftover 1) and the recorded-continuation replay (step 0 item 4) are where the remaining
  digest moves will come from; they are step 2/3 decisions, not logging.
