# int13k-c integration record (wip/ctl-int13kc)

Base: `wip/ctl-int13kb` 888bbf2175 (int13k-b). Scope: merge + syntax check only. **No build and no games** (the lane
held the int13k-b build); the parent builds int13k-c incrementally on top of int13k-b.

## Picks (cherry-picked in this order, `git log --oneline 888bbf2175..<tip>`, oldest first)

| source | source commit | int13k-c commit | what |
|---|---|---|---|
| wip/memspike-fix 628adb564a | 628adb564a | d310f92639 | lazy attack-vs-hold fan (kFanHold), test_memspike_lazy.cpp |
| wip/s12fix-vote 5e4c4823d5 | d06afbcaae | 1562867258 | idle yield (NOM2 / LANDONLY / LAND_FIRST), completeness no-win tops, test_s12fix_vote.cpp |
| | a08bd81292 | 678a8fec0f | lead-plan empty guard; record; handoff |
| | 48b4480234 | a3718340a2 | handoff (hash fix) |
| | 5e4c4823d5 | 6e5d17fb9d | handoff (syntax passed) |
| wip/s12fix-ee 5809b2c1aa | b5d954d2b0 | 04f80598af | Wave vs team-benefit ETB, bucket FoV pitch, known-top main fold, aura spread, test_s12fix_ee.cpp, test_duel_wp10e.cpp edit |
| | 5809b2c1aa | 6def3edcef | record logs/duel/s12fix-ee.md |
| wip/s12fix-fc e83295cfd1 | b7b2afda2d | 013508b20e | lookahead islandize stamp, forecast Hexcatcher counts, test_s12fix_fc.cpp, handoff (CONFLICT, below) |
| | d3c6f12ace | 2d01dd5cf8 | handoff + draft record |
| | 8e30a117f0 | 6bc14661aa | item 11: forecast side's live Wave + Opalescence loop sweep (MTG_DUEL_LA_OPP_LOOP_SWEEP), unit tests |
| | b4a0933752 | 7433927778 | record draft |
| | adaef09e93 | afca0eb6ca | handoff: r2 finished |
| | 58a2b1417d | 154e53ee68 | handoff: syntax check invalid (wrong path root) |
| | e83295cfd1 | b988e8c675 | record: r2 readings, syntax bad=0, Q3 |
| | b60f17165e | dbf773f190 | record final (r1 seq 40 reading, next-round section); handoff closed (picked after a re-fetch; docs only) |

| wip/s12fix-fc2 7c2c8acfd0 | 7c2c8acfd0 | 7d132f7b8c | forecast side's Wave fades at its upkeep (d1), refill sync (d2), defender loop-reserve lever (d3, OFF); DuelChannel.cpp, DuelDefenderModel.cpp, test_s12fix_fc2.cpp, CMakeLists line, record logs/duel/s12fix-fc2.md (picked after the fc picks, on the coordinator's request) |

wip/s12fix-fc final tip b60f17165e: every commit over 888bbf2175 is picked. The syntax run started before the last
pick; b60f17165e touches only logs/duel/s12fix-fc{,-handoff}.md, so the check covers the final code.

## Conflicts and resolutions

One conflict in the whole fold:

* **CMakeLists.txt, unit-test list (pick of s12fix-fc b7b2afda2d).** HEAD had added `test/unit/test_s12fix_ee.cpp`, the
  fc commit `test/unit/test_s12fix_fc.cpp`, at the same spot (after `test_s11fix_fcast.cpp`). Resolved by keeping both
  lines (ee then fc). The list now carries test_memspike_lazy.cpp, test_s12fix_vote.cpp, test_s12fix_ee.cpp and
  test_s12fix_fc.cpp once each (and test_s12fix_fc2.cpp after the fc2 pick).

Auto-merged without conflict: `src/ai/TurnSolver.cpp` (memspike-fix and s12fix-ee both touch it; disjoint hunks) and the
other CMakeLists.txt lines, including s12fix-fc2's test_s12fix_fc2.cpp line (clean pick). AIEngine.cpp / NcK.h are touched only by s12fix-vote, so vote and ee did not meet there.

**Union check.** Every file touched by exactly one branch is byte-identical to that branch's tip
(`git diff --quiet origin/wip/<b> HEAD -- <f>` for each; all quiet). s12fix-fc2 is based on s12fix-fc's final tip, so
its DuelChannel.cpp, DuelDefenderModel.cpp, test and record are byte-identical to wip/s12fix-fc2 7c2c8acfd0. For TurnSolver.cpp, the +/- lines of
`888bbf2175..s12fix-ee` equal those of `memspike-fix..HEAD` exactly, so both behaviours are present unchanged.

## Flag defaults (diff of `EnvOn("MTG_...", true)` over src/ and test/unit, 888bbf2175 -> int13k-c)

Added (13 default ON), removed (0):

| flag | branch | record says |
|---|---|---|
| MTG_NCK_IDLE_NOM2 | s12fix-vote | ON (USER-ruled "do nothing should usually lose out") |
| MTG_NCK_IDLE_LANDONLY | s12fix-vote | ON (same ruling) |
| MTG_NCK_IDLE_LAND_FIRST | s12fix-vote | ON (same ruling) |
| MTG_NCK_COMP_NOWIN_TOPS | s12fix-vote | ON (completeness) |
| MTG_DUEL_EE_PITCH_BUCKET | s12fix-ee | ON (USER Q1 in its record) |
| MTG_DUEL_EE_WAVE_ETB | s12fix-ee | ON (completeness) |
| MTG_DUEL_KNOWN_TOP_MAIN | s12fix-ee | ON (USER known-top ruling) |
| MTG_DUEL_EE_AURA_SPREAD | s12fix-ee | ON (order only) |
| MTG_DUEL_LA_ISLANDIZE | s12fix-fc | ON (rules fact) |
| MTG_DUEL_FC_HEX_COUNTS | s12fix-fc | ON (USER Q1 in its record) |
| MTG_DUEL_LA_OPP_LOOP_SWEEP | s12fix-fc | ON (model of the other side) |
| MTG_DUEL_LA_FADE_UPKEEP | s12fix-fc2 | ON (d1, rules fact) |
| MTG_DUEL_LA_FADE_SYNC | s12fix-fc2 | ON (d2, sound sync) |

Added default OFF (1): `MTG_DUEL_DEF_WAVE_RESERVE` (s12fix-fc2 d3, a lever for USER Q3; `EnvOn("MTG_DUEL_DEF_WAVE_RESERVE")`,
read in DuelDefenderModel.cpp and DuelChannel.cpp).

This is exactly the set of ON flags in the four s12fix records (vote, ee, fc, fc2). Note: the integration brief named only ISLANDIZE and
FC_HEX_COUNTS for s12fix-fc; its later commit 8e30a117f0 (item 11) added `MTG_DUEL_LA_OPP_LOOP_SWEEP` default ON, and
its record's flag table lists all three. memspike-fix adds no flag (it reads the existing diagnostic
`MTG_PB_LAZY_CANDS_VERIFY`). No `EnvInt` default is added or changed by the fold. s12fix-fc's (d1)-(d3) are coded by s12fix-fc2 (above); its Q2 lever (multi-counter Hexcatcher) is NOT coded.

fc2 link note: the d3 hook `dueldef::g_loop_upkeeps` is declared `extern` in DuelChannel.cpp and test_s12fix_fc2.cpp
(no header change) and defined in DuelDefenderModel.cpp inside `namespace dueldef` with the identical type
`int (*)(const GameState&)`; constant-initialised to nullptr, registered by a namespace-scope initializer in
DuelChannel.cpp. Syntax-only cannot see a mismatch across TUs, so this was checked by reading; the link will confirm.

## Syntax check

`g++ -std=c++20 -fsyntax-only` with the Release compile commands of build/wt/ctl-int13k (int13k-b's build), every
`-I<ctl-int13k>/src|test` rewritten to THIS worktree (`.claude/worktrees/ctl-int13kc`); new unit tests borrow
test_s11fix_vote.cpp's entry. All paths in the file lists are absolute paths in the int13k-c worktree (checked: 0 lines
outside it, every file exists). Scripts and logs: `build/scratch/int13kc/` (closure.py, syntax.py, syntax_run.sh,
syntax2_run.sh, logs/syntax*/). Run through `box_lane.sh --slots 1 --cap-gb 4`.

* **Pass 1: 55 files checked, 55 OK, bad=0** (rc=0, 19:15Z). The list: every changed .cpp (AIEngine, ManaPayment,
  TurnSolver, EeHandEval, EnchantedEveningDuel, DuelChannel, DuelRunner), every new/edited unit test
  (test_memspike_lazy, test_s12fix_vote/ee/fc, test_duel_wp10e), every .cpp/test that directly includes a changed header
  (NcK.h, DecisionProvider.h, EeHandEval.h, EnchantedEveningDuel.h) or LifeTwin.h (which includes NcK.h), plus one
  uncommitted TU including all four changed headers and the four headers that include them directly (DecisionProviders.h,
  Dominance.h, LifeTwin.h, DeckPrunes.h).
* **Pass 2 (s12fix-fc2 pick): 3 files, 3 OK, bad=0** (19:17Z): DuelDefenderModel.cpp, DuelChannel.cpp (re-checked with
  the fc2 code), test_s12fix_fc2.cpp. fc2 changes no header.
* Transitive includers (about 580 more .cpp via DecisionProvider.h -> DecisionProviders.h / SpellEffects.h) were not
  compiled one by one: the header changes are additive only (two new virtual hooks with default bodies, new inline
  NcK functions, one NcK function gained trailing default arguments, one new EeHandEval declaration), and a grep shows
  none of the new identifiers (IdleNoMain2On, IdleLandOnlyOn, IdleLandFirstOn, IdleShape, MakesLandDrop,
  ExtendsLandOnly, CompNowinTopsOn, RemovalLoss, DuelPitchRestrict, LandAuraHostOrder) occurs outside the fold's own
  files, so no collision is possible in a TU that does not include a changed header directly.
* Warnings: only `-Winvalid-pch` (45, the borrowed ctl-int13k PCH was built with other flags). gcc then reads
  cmake_pch.hxx as text and its quoted includes resolve through `-I` to this worktree (test_s12fix_vote.cpp, which uses
  the new NcK functions, compiled clean, confirming it).

## Combined repro list (expected play per record)

Jobs come from the set11 manifest `build/scratch/duel/set11/manifest.json` (set10r jobs from the set10 manifests),
with `stop_after_round` set as shown. Rounds 1-2 on int13k-c need not reproduce set11's positions exactly (int13k-b
changed play; s12fix-vote's caveat applies to all).

| # | job | stop | env | expected with int13k-c | source |
|---|---|---|---|---|---|
| 1 | S10__EE__Cyclone__01 | 4 | -- | same play as int13k-b (the lazy hold fan is the eager list index for index, `MTG_PB_LAZY_CANDS_VERIFY=1` checks it); no ~14 GB one-thread RSS spike in EE's round-4 turn; no `[pb-big-list]` note from the attack-vs-hold fan | memspike-fix (logs/duel/duel-memspike.md; no memspike-fix.md on its branch) |
| 2 | S10r__Stompy__EE__01 | 3 | MTG_NCK_TRACE=1 | A's T3 main-1 `[nc-k]` line: `yield=1`, played `land=Forest + 0:Elvish Archdruid` (Llanowar attacks as a 2/2) | s12fix-vote |
| 3 | S10r__Stompy__EE__01 | 2 (seq 15) | MTG_NCK_TRACE=1 | `yield=1` to `land=Forest + 0:Elvish Mystic + 0:Worldly Tutor #tut4`; side effect: Worldly Tutor cast in main 1, not at EE's end step | s12fix-vote |
| 4 | S11__Stompy__EE__01 | 3 (seq 33) | MTG_NCK_TRACE=1 | B's T3 `[nc-k]` line shows `cnwtop>=1` and `land=Forest + 0:Enchantress's Presence` scored on all 8 worlds (played or not is the vote's call; Idyllic stays if it wins first) | s12fix-vote |
| 5 | S11__Merfolk__EE__01 | 3 | -- | round-2/3 Force of Vigor pitches Calming Verse, not Presence of Gond; `batch.err` pitch line shows `pitch=0` for a one-candidate restriction | s12fix-ee (#8) |
| 6 | S11__EE__Stompy__01 | 5 | -- | trace shows Parallax Wave options at the Natural Order AfterCast window; EE survives round 5 (taking them is the search's call) | s12fix-ee (Wave ETB) |
| 7 | S11__EE__Merfolk__00 | 6 | -- | after Sterling Grove puts EE on top, no Heath crack that turn; EE drawn next turn | s12fix-ee (known-top main) |
| 8 | S10r__EE__Stompy__01 | 4 | -- | the second land aura goes on a different land from the first | s12fix-ee (#3 aura spread) |
| 9 | S11__EE__Merfolk__01 | 4 | MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1 | seq 40-45: fewer attack wins in the vote, or a hold of Presence; `[la-trace]` for cand `Utopia Sprawl(x1)@17 #rad1` shows EE's next-turn Wave meeting the forecast Hexcatcher | s12fix-fc (9b) |
| 10 | S11__EE__Merfolk__01 | 6 | MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1 | seq 76: EE reads its death (no 8/8 win row); after a forecast Seas on Forest #17, `[la-trace]` `ours:` shows #17 as an Island and no Utopia Sprawl | s12fix-fc (9a) |
| 11 | S10r__Merfolk__EE__00 | 4 | MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1 | seq 46: `[la-trace]` shows `opp loop sweep (pre-attack) exiled=N` where EE's developed Wave still has counters with Opalescence (~5% of T5-T6 exits); the 8/8 itself stays until (d1)-(d3) land | s12fix-fc (item 11) |
| U | unit | -- | -- | `mtg-test -tc="memspike-fix*"` (3 cases), `-tc="s12fix-vote*"`, `-tc="s12fix-ee*"`, `-tc="s12fix-fc*"` (4 cases), plus the edited `test_duel_wp10e.cpp` (EtbTrigger now named, Finks stays empty) | all |

s12fix-fc2 repros: `build/scratch/s12fix-fc2/r1/` (stop 4) and `r2/` (stop 6), S10r__Merfolk__EE__00, each `run.sh` with
`MTG_DUEL_FC_TRACE=1 MTG_DUEL_LA_TRACE=1 "MTG_DUEL_LA_TRACE_CAND=Tide Shaper"`. **Run each twice: as is, and with
`MTG_DUEL_DEF_WAVE_RESERVE=1`.** **The `BIN` default in run.sh is a GUESS** (`BIN=${BIN:-.../build/scratch/int13kc/mtg-int13kc}`):
set `BIN` to the real int13k-c binary before running. Also note run.sh runs with cwd = the s12fix-fc2 worktree
(`env -C .claude/worktrees/s12fix-fc2`) and the set11 cards.json.

| # | job | stop | arm | expected with int13k-c | source |
|---|---|---|---|---|---|
| 12 | S10r__Merfolk__EE__00 (fc2 r1) | 4 | default (d1+d2) | `[la-trace]   opp upkeep fading: Parallax Wave (opp) sacrificed (linked returned=N)` at the first EE turn after a drain; no T5-T6 exit with Opalescence shows the original Wave with counters (~658 of ~13.1k show a new Wave, as before); seq 46 still 8/8 or more wins | s12fix-fc2 |
| 13 | S10r__Merfolk__EE__00 (fc2 r1) | 4 | MTG_DUEL_DEF_WAVE_RESERVE=1 | in the lock worlds the T4/T5 exits keep the Wave at >= 2; at T5 (round 6 B) `fade sync (combat\|end) 1` and `opp loop sweep (pre-attack) exiled=N`; seq 46 reads fewer than 8/8 wins | s12fix-fc2 |
| 14 | S10r__Merfolk__EE__00 (fc2 r2) | 6 | both arms | the r5 line where the real EE looped (seq 63-64) should be met by the lookahead in the reserve arm | s12fix-fc2 |
| U2 | unit | -- | as is, and with MTG_DUEL_DEF_WAVE_RESERVE=1 | `mtg-test -tc="s12fix-fc2*"`: 4 cases | s12fix-fc2 |

Row 11 (fc item 11) and rows 12-14 are the same job at stop 4; with fc2 in, row 11's "8/8 stays" reading applies to the
default arm only.

s12fix-fc manifests to copy: `build/scratch/s12fix-fc/r1/m.json`, `r2/m.json`.

## Open USER questions carried by the branch records (defaults taken; nothing blocks the build)

* s12fix-vote Q1: `MTG_DUEL_EARLY_LAND` stays OFF until the USER rules.
* s12fix-ee Q1: `MTG_DUEL_EE_PITCH_BUCKET` shipped ON (a prune default; keep, or hold OFF until an A/B?). Q2/Q3: see
  logs/duel/s12fix-ee.md (defaults: no change).
* s12fix-fc Q1: `MTG_DUEL_FC_HEX_COUNTS` ON reverses the 12-10 cand11 exclusion. Q2 (more than one Hexcatcher counter
  per spell) not built.
* s12fix-fc2 Q3: `MTG_DUEL_DEF_WAVE_RESERVE` (the defender keeps the Wave counters its coming Opalescence loop needs)
  is built and default OFF; its record recommends deciding after the rows 13/14 reserve-arm reading.
