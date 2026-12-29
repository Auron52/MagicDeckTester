# s8fix-wave: Parallax Wave defence could not exile more than 2 attackers (2026-12-29)

Input: `logs/duel/set8-review/EE-Stompy.md` finding 1 (S8__Stompy__EE__00 seq 97-100). Branch `wip/s8fix-wave`, based on
`origin/wip/s8fix-block` (ae5ae1bba), because it extends that branch's block-search survival stage in the same file
(`src/duel/DuelChannel.cpp`). Cherry-pick order for the parent: s8fix-block first, then this.

**Done by inference only.** No build, no unit-test run. `src/duel/DuelChannel.cpp` and `test/unit/test_s8fix_wave.cpp`
passed `g++ -fsyntax-only` with the ctl-int11 build's include and flag set. The tests in `test/unit/test_s8fix_wave.cpp`
(registered in CMakeLists.txt) have **not been compiled into a binary or run**. One single-game replay of the set8
binary (old code) was run to confirm the mechanism (below).

| item | kind | flag (default) |
|---|---|---|
| Wave subset cut (Stompy__EE__00 seq 97-100) | completeness fix of a budget cut: an admission ORDER, inert at unlimited budget | `MTG_DUEL_WAVE_STAGE` (ON; `=0` = the old cut byte for byte, the A/B control arm) |

## Mechanism

`duel::SearchWaveBlocks` (src/duel/DuelChannel.cpp) enumerates the subsets W of the targetable attackers with
|W| <= the Wave counters, by size (0 first), each size in lexicographic order of the targets sorted biggest first. Each
W is exiled on a copy, the rest's blocks are searched (`SearchBlocks`) and the pair is scored by `DefenderLeaf`. At a
finite budget it stopped at `kWaveSubsetCap` = 16 subsets (DuelChannel.h). The set8 job has `budget_ms` 20, so EE's
response context is finite (`Y.block.unlimited = PlayBudgetMs() == 0`, DuelRunner.cpp).

Seq 97-100: EE (B) at 10, no creatures, a fresh Wave with 5 counters. Stompy attacks with Llanowar, Fyndhorn x2,
Elvish Archdruid, Elvish Mystic and Craterhoof (X = 8: elves 1+1+8 = 10, Archdruid 2+8 = 10, Hoof 13; 63 in all). Six
targets, so the 16 subsets are 1 + 6 + 9: **at most 2 exiles**. Every one leaves at least 4 attackers (40+), so all are
tier 0 (dead) and the tie goes to index 0, no exile. EE takes 63. The surviving defences are 5 exiles: Archdruid +
Craterhoof + three of the four elves. The last elf loses the Archdruid's +1 and deals 9, so EE survives at 1. Those are
indices 57, 59, 60 and 61 of the 63 subsets.

**At unlimited budget** the cap is `1 << 20`, a count limit like `ctrlblock::kEnumerateCountLimit`, so every subset is
scored. C(n, <= counters) stays far below it in any real combat (six attackers, 5 counters: 63). The 16-cap does not
apply there, so **the defect was finite-budget only**: the budget made a line unfindable.

## Fix

Same shape as s8fix-block item 1, sharing its code:
- `StageAdmitMask(n, cap, pinned, survives)` (new, DuelChannel.{h,cpp}). This is s8fix-block's admission loop moved
  out of `StageBlockCandidates` so both searches use it: candidate 0 first, then every candidate the estimate says the
  defender survives (in enumeration order), then the rest. `pinned` (the block rule's declaration) rides on top.
  `StageBlockCandidates` now calls it with the same steps in the same order, so its behaviour is unchanged.
- At a finite budget `SearchWaveBlocks` now enumerates up to `kWaveSubsetStagePool` = 1024 subsets (same order).
  `StageWaveSubsets` then keeps 16 in StageAdmitMask's order: no exile, then every subset W the defender survives by
  `WaveSurvivalDamage`, then the rest. The kept ones stay in enumeration order, so ties still go to the earlier subset
  (fewer exiles).
- `WaveSurvivalDamage` (new) is the estimate. It removes W from a scratch copy, the way the lookahead removes it (no
  leave triggers). A lord in W therefore stops pumping (the Archdruid), and an until-EOT pump already given
  (Craterhoof's) stays on the attackers that are left. It rebuilds the attack and blocks it as `ctrlblock::RulePlan`
  would: chump blocks when lethal, plus SurviveReassign. Then it measures `ctrlblock::IncomingDamage` (the block
  stage's estimate) and adds the exalted bonus for each unblocked attacker. The defender survives when that is less
  than its life.
- **Exile first, then block with what is left** was already how the search works (W exiled, then `SearchBlocks` on the
  rest). The estimate now follows the same order and counts EE's blockers through the rule's declaration. Unit test 3
  covers it: with one EE 1/1, four exiles plus a chump survive.
- The estimate only ORDERS. Every admitted subset is still exiled and its blocks searched (SearchBlocks, which runs its
  own staged order) and scored by DefenderLeaf. W = {} is always admitted first. Nothing is picked greedily.

What stays exactly as it was:
- an unlimited budget;
- every combat with at most 16 subsets, at every budget;
- a combat where the defender survives every subset (all pass the estimate, so the order is the enumeration order) or
  none of them;
- `MTG_DUEL_WAVE_STAGE=0`, the old first-16 cut.

The price (16 scored subsets, each with its block search) is unchanged. The added cost is one battlefield copy +
RulePlan + IncomingDamage per pooled subset up to the 15th survivor, only when the pool exceeds 16.

**Kind.** A completeness fix of a budget cut (USER: "A budget may re-price work, it may not make a line unfindable").
It is a play change only where a Wave combat has more than 16 subsets and the defender survives some but not all of
them. Default ON. `MTG_DUEL_WAVE_STAGE=0` restores the old order exactly; keep it as the A/B control arm only.

Reach: every `SearchWaveBlocks` caller gets the stage:
- the real response window (DuelRunner `ResolveResponses`);
- the FoV joint combat (`SearchFovCombat` / `ResolveRestOfCombat`);
- the annihilator's rest-of-combat;
- EE's own lookahead of the opponent's combat (`LookaheadOpponentCombatImpl`, real_exile=false).

**Not done (follow-ups, noted):**
- (a) `SearchAnnihilator`'s W0 pre-sacrifice exile subsets (DuelChannel.cpp, `wcap = kWaveSubsetCap`) still take the
  first 16. It is the same class of cut, but no set8 game reached it. The same `StageWaveSubsets` call would fit there.
- (b) With the WP9b loop refund live (`wave_loop_need > 0`), exiles are free and the best subset is often the LARGEST
  one (exiled for good). When the defender survives the no-exile case, every subset passes the survival estimate, so
  the order stays fewest-first and a large free subset can still fall past 16. That is a VALUE ordering question, not
  survival. It would need its own stage (for example, free subsets largest-first). No set8 spot measured it.
- (c) The 16 is still a flat finite-budget price. Scaling it with the defender's play budget (the `SacCandidateCap`
  shape) needs the budget passed in. s8fix-block noted the same for its 64.

## The attacker's model already expected this defence (note)

Stompy's own NC-K vote at seq 96 scored every world **win T8**, not T7 (`why.py ... 96`: "found land=Forest: Craterhoof
Behemoth (win T8)" in worlds 0-3, Ghalta lines T8 in 4-5). The attacker models the defender's public Wave with
`dueldef::ApplyDefenderAttackerExile` (src/ai/DuelDefenderModel.h). That model takes one exile per counter, each time
the creature whose leaving removes the most damage, with a lord at home counted through the attackers it pumps. It
takes the Archdruid and then the biggest attackers, so it found the 5-exile defence and predicted EE alive at 1. The
defender's own capped search did not find it. So the attacker's model and the defender's real choice disagreed. With
the stage, the defender's search admits and scores those subsets, and the two agree: EE survives R7. (Whether Stompy
then wins on R8 is the review's "B would likely still lose next turn".) Nothing on the attacker's side needs changing.

## set8 spots it changes

- **S8__Stompy__EE__00 (gi 9700) round 7, seq 97-100.** EE's Wave now exiles 5: Archdruid, Craterhoof and three elves.
  EE survives at 1 (one elf through for 9). The game goes on past R7. The review expects EE to still lose on R8 (empty
  Wave, everything returns), but that is no longer forced in R7.
- Any other Wave combat with more than 16 subsets where some but not all subsets survive. That needs 5+ targetable
  attackers with 3+ counters, 6+ with 2+, or 16+ with 1. In the set8 traces, the only other real window that hit the
  cap is **S8__Merfolk__EE__00 (gi 9710) round 5 seq 70**. EE was at 4 with 5 counters against Merfolk's attack, and
  the old cut stopped at 2 exiles (`wave exiles Master of the Pearl Trident,Vodalian Hexcatcher (subsets=16, counters
  left 3)`). EE survived there with 2 exiles. With the stage, the 15 admitted subsets are now the first 15 SURVIVING
  ones (some 3-exile ones among them), not every 1- and 2-exile subset. So the leaf may pick a different surviving
  exile set (for example, 3 exiles for a better board). Check that it is not worse: EE won that game on R8 at 1 life. (S8__EE__Stompy__00 seq 77, 4 elves
  at subsets=16, was the full pool 1+4+6+4+1, not a cut: unchanged.)

## Unit tests (test/unit/test_s8fix_wave.cpp, not run)

1. The seq-97 board, built from real cards (Archdruid's lord) with Craterhoof's +8 and trample on the team, EE at 10:
   - Preconditions (REQUIRE): the elves read 10 and Hoof 13; the estimate with no exile is 63.
   - The pool holds 63 subsets. Exactly 4 survive (each is 5 exiles including Archdruid and Hoof, estimate 9), and the
     first survivor sits at index >= 16 (the defect).
   - StageWaveSubsets keeps 16: no exile first, all 4 survivors, sizes never falling.
   - A pool of 7 is untouched.
2. SearchWaveBlocks with 5 counters:
   - at a finite budget: 16 scored, tier >= 1, a 5-exile set with Archdruid and Hoof;
   - at unlimited: 63 scored, the same exile set;
   - with 4 counters: tier 0 (no defence exists).
3. A hypothetical board (no trample, an EE 1/1 at home): Archdruid + Hoof + two elves out leaves 18, and the chump makes
   it 9 (survive). Without the blocker it is 18. SearchWaveBlocks finds a surviving pair with >= 4 exiles.

If the combined build shows the precondition REQUIRE in test 1 failing (elves not at 10), the board set-up (a real
card's lord bonus in a duel-prepared state) needs adjusting, not the fix.

## Repro the build must confirm

S8__Stompy__EE__00 (gi 9700), round 7.
- **New binary:** EE's response log shows `wave exiles Elvish Archdruid,Craterhoof Behemoth,...` (5 names,
  `subsets=16, counters left 0`). The ATTACK at seq 100 deals 9, not 63, and the game does not end in round 7.
- **`MTG_DUEL_WAVE_STAGE=0` on EE's side:** identical to set8 (no exile, 63, A wins R7).

Since the attacker's R7 choice comes before the window, every earlier decision should be byte-identical up to seq 99.
The exception is an earlier Wave window with more than 16 subsets, if one exists (see the replay diag).

## Replay of the set8 binary (old code), to confirm the mechanism

`build/scratch/s8fix-wave/r1/` (one-job manifest, `MTG_DUEL_SWEEP_KEYS_DIAG=1`: one `[duel-wavediag]` line per scored
subset). The game replayed **byte-identical** to set8: same `a_digest=d79b9e1344b72ed8 b_digest=a180adb8664b8506`,
winner A in round 7, B at -53. EE's real round-7 window (`real=1 active=0 ... lives=17/10`, err.txt lines
1795899-1795914) scored exactly **16 subsets: 1 with n=0, 6 with n=1, 9 with n=2. Every one had keys `0/0/0/0/0`
(tier 0, dead)**, and none had 3+ exiles. That is the cut described above, confirmed on the set8 binary. (err.txt is
145 MB of diag output and lives on the build volume only.)
