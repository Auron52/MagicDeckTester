# payer-life handoff (2026-12-27, context ~250K)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/payer-life`, branch `wip/payer-life-20261227` (pushed),
base `2c4e0f781` (`HEAD:src` 66510f31). Report: `logs/payer-life/report.md` (complete except the pending census).

## Done (commits)
- `fd5b80735` life release (MTG_LINE_PAYER_LIFE, default ON; rollouts OFF), unit tests (10/10 pass incl. attack tests)
- `2f494c158` joint-solve minimum-pain signal, no-batch pass, restore-before-every-pass fix
- `553afc5e9` pain floor for the joint-solve signal (binary `build/scratch/payer-life/mtg.new6`)
- census on mtg.new5 (2f494c158): DOMINATED-LIFE 10,492 -> 2,124, 0 broken verdicts
- A/B mtg.new5 (23 decks, 5,300/arm) and mtg.new6 (8 decks, 2,200/arm): 1 faster, 0 slower; CPU +12..29% on
  Selesnya / CMC Burn / Fungus

## Running
- `bash /workspaces/MagicDeckTester/build/scratch/payer-life/run6.sh`, PID 2056598, waiting on the bigrun lock, then
  census `payerlife3-light` (selesnya) and `payerlife3-heavy` (EDF, Fungus, LFE, Melira) on mtg.new6.
  Status: `build/scratch/payer-life/run6.status`; DONE marker `build/scratch/payer-life/run6.DONE`;
  outputs `logs/mana_oracle/payerlife3-{light,heavy}/flags.jsonl` (in the worktree).
  Compare: `python3 logs/payer-life/census_cmp.py <attack-pay-cut>/logs/mana_oracle/census1227-heavy/flags.jsonl
  logs/mana_oracle/payerlife3-heavy/flags.jsonl eldrazi_displacer_flicker,fungus,landfall_elementals,melira_pod`
  (light: census1227-light vs payerlife3-light, selesnya_lifegain). Expect the same closures as payerlife2.

## Remaining, in order
1. When run6.DONE: compare as above, add the numbers to report section 3, commit (`git add -f logs/...`), push the wip branch.
2. CPU reduction (USER decision pending, report section 5.1): memoise the release verdict per (entry board, plan).
3. Open mechanisms: Selesnya 7310035 gi34 (Brushland coloured mode with a scaled Priest in the joint solve); EDF
   painland + land-Aura joint solve; Melira's residual 1,782 flags unclassified.

## Rules (verbatim from the brief)
- "Other agents are working concurrently: `wip/step2-walks-20261227` (enumerator payability walks), `wip/payer-strands-20261227` (APPLY-DROP strands in the line payer), `wip/native-delete-20261227` (deleting retired native rungs in ManaPayment.cpp). Keep your change local to the pain/life ranking so rebases are clean; don't refactor shared code."
- "One big process at a time: big A/Bs take `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock <cmd>` with `nproc` threads (check `free -g`); builds, small censuses and single games through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- <cmd>` (threads <= 2)."
- "Never `timeout`; never `pkill -f`/`pgrep -f`; wait with a background waiter on a PID (`kill -0`) or DONE marker. Wait ~200 s after edits before building (9p lag). Build only with `./build.sh`. Scratch on `/workspaces/MagicDeckTester/build/scratch/payer-life/`. `test/regression.sh` with `bash`. Never touch `references/`."
- "Context: past ~250K tokens, finish the step, commit WIP, write `logs/payer-life/handoff.md` (done with hashes; what remains; these rules verbatim; running jobs with PIDs/outputs/DONE markers; measurements) and stop. Never exceed 400K."
- NEVER push `phase-1-2-deck-analyzer`; commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- USER quotes carried: "not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some point we'll need to clean it up"; "We need to make the tricky payment decision before we reveal the new cards."; "The mana system NEVER adds branches."
