# Keep Mana push prep -- report (2026-12-06/07)

Branch `keepmana-push` (LOCAL, not pushed) in `.claude/worktrees/keepmana-push`. Nothing pushed, push queue untouched.

## Re-rebase (step 0)
- Old tip 53e52516d (on origin 22a4d1193) kept as local branch `keepmana-push-pre2`.
- Rebased onto origin/phase-1-2-deck-analyzer **3d3294c0d** (66 new origin commits: Worldfire / Storage Lands,
  Wellwisher Elves, refs). One conflict: `src/ai/HeuristicArm.h` (enum + Name() table) -- union, origin's 4 new
  Wellwisher/Elves levers (WWELVES_DISCARD_DRAFT, WWELVES_WELLWISHER_FOLD, ELVES_SINK_LAST,
  WWELVES_FEEDER_CHEAP_FIRST) first, then ours, same order in both lists.
- Range-diff (22a4d1193..53e52516d vs 3d3294c0d..keepmana-push): 109 `=`, 3 `!` (commits 23, 28, 85) -- all three
  are HeuristicArm.h context lines only (the neighbouring origin enum entries changed). No content change.
- `git diff --numstat` old-base..old-tip == new-base..new-tip, file for file: nothing of origin's dropped,
  nothing of ours altered.
- Origin did not touch GameState.h, regression_gt.txt, gt_logs, suite_cost.json or job_cost.tsv in these 66
  commits. `static_assert(sizeof(GameState) == 1816)` compiled.
- Docs commits cherry-picked clean (no gated path; ledger + logs/keepmana only): 53c2dacf6, 3872658a4, 410b4057a,
  44a35aa49 -> a9d3611cd, 574a35d54, 9a3a45153, 1ee9b15d1. The ledger is byte-identical to keepmana-analysis's.

## Validation (cores 0-5, THREADS=6, MTG_PGO=0, Release)
- Build Release + mtg-test: OK.
- mtg-test: 4727/4727 test cases, 3,780,002 assertions, 0 failed.
- Scenarios: 705/705.
- ONE pooled smoke+regression over ALL decks (makespan 187 min): smoke 276 pass / 3 fail, regression 451 pass /
  4 fail. **Every keepmana / keepmana2hg key is byte-identical** (smoke 4 + regression 7 incl. the b0 backstops).
- Keep Mana overnight rows (`--overnight --deck=keepmana,keepmana2hg`, separate run: `--deck` filters every
  tier of a run, so it cannot be pooled with a full smoke+regression): 13/13 byte-identical.
- So **nothing to accept**: GT unchanged, no test/ files to commit.
- `test/check_gt_logs.py`: 1631 consistent, 0 stale, 0 missing. `suite_gate.py --require "decks/Keep Mana"`: ok.

## Movers (all 7 are OURS; none accepted)
Origin's own binary (3d3294c0d, built in a scratch worktree) reproduces origin's GT on all 21 gods / gods2hg /
cyclone smoke+regression keys (7 + 14 pass). So the "known pre-existing" list is wrong as a label: these rows
move because of the Keep Mana branch, as the ledger itself already recorded (line ~312: "The 4 Gods rows are the
phase-A bank-fold movers"; f397a99e7's message: "Smoke: only Cyclone d5 moves (gi65 T6->T5)").
**No slower game anywhere.**

| key | change | games |
|---|---|---|
| gods_smoke_d0_s1001 | 8.7810 -> 8.7790 | gi539 8->7, gi828 no-win->8 |
| gods_smoke_d3_s1001 | 5.5000 same score | gi18 play differs, T5 both |
| cyclone_smoke_d5_s1001 | 4.6600 -> 4.6500 | gi65 6->5 |
| gods_regression_d5_s1011 | 5.3500 same score | gi18 play differs, T5 both |
| gods2hg_regression_d5_s1011 | 5.4000 same score | gi18 play differs, T5 both |
| gods_regression_d0_s2002 | 8.7520 -> 8.7460 | gi41/939 no-win->8, gi351/936 no-win->7 |
| cyclone_regression_d5_s2002 | 4.6400 -> 4.6333 | gi34 5->4 |

(gods_smoke_d5_s1001 and gods2hg_smoke_d5_s1001, on the old list, now PASS.)

- **Gods = Kruphix, God of Horizons (phase A 98cfc9506: mana retention + bank fold).** Repro:
  `build/Release/mtg decks/Gods/Gods.cod --profile decks/Gods/Gods.profile.json --games 1 --seed 2043
  --game-index 41 --depth 0 --budget-ms 0 --ignore-play-profile`. Origin: no win; ours: T8. Divergence T7 main 1:
  ours pays Magus of the Bazaar with banked colorless (Kruphix) + one Vivid Creek, keeps a land up, and T8 casts
  Replenish + two Faithless Looting flashbacks for 23 damage. With `MTG_BANK_FOLD=0` our game is identical to
  origin's line for line. Rules fix: the draw step used to wipe the pool unconditionally, so a Kruphix bank never
  reached the turn it was banked for; plus the sound bank-fold (tap every free source just before untap).
- **Cyclone = f397a99e7 (free-turn reach certificate now serves annihilator / library-exile decks; sound,
  unflagged).** Cyclone holds Emrakul (annihilator) and both Ulamogs. Search units drop 2-7% on every cyclone
  searched row (identical digests on the unmoved rows; the budget-0 backstop d3_s30031 is identical in digest
  with 672,472 -> 628,362 units), so a 20 ms budget reaches further. Repro: `build/Release/mtg
  "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod" --profile "decks/Unpredictable Cyclone/Unpredictable
  Cyclone.profile.json" --games 1 --seed 2036 --game-index 34 --budget-ms 20` -> origin T5, ours T4 (first
  divergence T2 main 1: ours cycles Curator of Mysteries before the land drop). `MTG_BANK_FOLD`,
  `MTG_DUP_LEGEND_INERT`, `MTG_KEEPMANA_ULAMOG_FIXED_TARGET`, `MTG_BANK_FOLD_PRECOMBAT` off (singly and together)
  do not revert it; the certificate change has no flag, so this attribution rests on the commit's own smoke
  record (it moved exactly this row the same way) rather than a lever toggle.
- **For the landing:** these 7 keys will fail the parent's landing smoke/regression until accepted. They are
  play changes from this branch, all faster or same-score, so they need accepting with the landing
  (`--accept --deck=gods,gods2hg,cyclone` per tier, then check_gt_logs). Not done here, per the brief.

## Cost (same pooled regression run, 6 threads, ms/game, largest searched depth+budget shape, b0 excluded)
- Keep Mana worst shape keepmana_regression_d5_b20: **10,823 ms/game** (keepmana2hg d5 b20: 7,983).
- Hinata worst shape hinata_regression_d5_b30: **7,955 ms/game**.
- Ratio **1.36x <= 3x**. (test/suite_cost.json not rewritten; its cached keepmana 18,571 is from an earlier
  measurement.)

## verify_deck.py (full run, no --write-ledger): GATE PASS, rc=0
coverage PASS (18/18 full); card_costs PASS; card_fields PASS (1007 match, 23 allowlisted); clause_ledger SKIP
(not built, disclosed); regression_tiers PASS; viewer PASS; viewer_wiring PASS (bounce, land_entry, legend_keep,
target, tutor_etb); mismatch PASS (seeds 7001, 8001 x 60); play_invariants PASS (8 games / 324 decisions);
claude_sweep PASS (0 unresolved; recorded at 12a344795 -- the tool notes a re-run if play changed since);
suite PASS; provider_policy PASS. Nothing needed fixing.

## Open for the USER (unchanged by this work)
- The no-win tie-break (`GradesNoWinLeaf`) Keep Mana default: still ON, untouched (5c2 net +5/12,000, halves
  disagree).
