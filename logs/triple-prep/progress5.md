# Triple Triad -- progress after handoff4 (Claude subagent, 2026-12-13 ~17:50 UTC)

S = /workspaces/MagicDeckTester/build/scratch/claude-triple-fold (rebase scratch S/rb/).

## Done
- Binaries: S/mtg-T-rebased (62cb797df src, Triple-only), S/mtg-G-rebased (80ca1cc93 = HEAD src, + general fix),
  S/mtg-O-787557d3 (origin base, built in scratch worktree .claude/worktrees/triple-origin-base),
  S/mtg-B0-47aa5bf6 (old base = copy of orchard-pretap's Release build, src tree == 47aa5bf61:src).
- check_gt_logs.py: 1762 consistent, 0 stale, 0 missing.
- Identity run (T binary, smoke+regression pooled, NO accept; saved S/rb/bothT-save/, log S/rb/bothT.log):
  739 pass / 58 FAIL. Scenarios PASS (scen.rc 0). Reference replays 472 ok, 619 repaired, 1 beaten,
  0 play-drift / shuffle-dead / board-diverged / enum-gap. Audit smoke: searched slower 3 / faster 2,
  play-changed 109; d0 slower 9 / faster 16, play-changed 347.
  Moved decks: edf, walls, merfolkturns, fivecolour, extraturns, dragonstorm, donate, mill, sea (+2hg rows).
- Attribution: origin binary reproduces GT on all 15 moved d0 rows -> movement is TRIPLE-CAUSED (defect hunt).
  The pre-rebase history reproduces it exactly: old base (47aa5bf61) -> a98897d46 moves the same games per row
  (Donate excepted: old base predates Donate support). Bisecting over the 79 src commits
  (S/rb/bisect_commits.txt, line 1 = 47aa5bf61, line 80 = a98897d46) with S/rb/bisect_run.sh <idx...>
  (under the box lock; builds in .claude/worktrees/triple-origin-base; runs the moved d0 rows S/rb/d0fail.json
  from THIS worktree with each commit's cards.json; results S/rb/bis/<idx>/, log S/rb/bisect.log;
  compare with S/rb/bcmp.sh <dirA> <dirB>).
- Mechanisms seen in single-game diffs (origin vs T): Five Colour d0 -- Scalding Tarn held and cracked after Oko
  instead of on the land drop (new FetchEntryCallbacksAllowCollapse, SpellEffects.h: a permanent with no
  card definition, e.g. an Elk, or any landfall watcher blocks the collapse); Merfolk Turns d0 -- extra logged
  Merfolk Sovereign activation; Extra Turns d0 -- Walk the Aeons cast once (O casts twice), different taps;
  Mill searched d5 gi3 (seed 1004) -- T plays Polluted Delta BEFORE Ruin Crab + Hedron Crab (loses landfall
  mills), win T6 vs T5.
- Aura change (AuraSpellCastLegal via LegalEnchantTargets): rules-correct (CR 303.4a / 601.2c); no moved deck
  holds an Aura, so it is NOT the cause of any movement seen.
- scryfall_reference.json: the squash rewrote 711 lines (em-dash -> — escapes). Reference file only, not
  read by the engine; cosmetic churn (cards.json itself is untouched textually apart from real edits).

## Running
- Bisect round 1 (idx 40 20 60 10 30 50 70), under the box lock. Relaunch: `bash S/rb/bisect_run.sh <idx...>`.
- Unit build in the lane: `bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- ./build.sh release -- --target mtg-test`
  (log S/rb/unitbuild.log, marker S/rb/unitbuild.DONE).
