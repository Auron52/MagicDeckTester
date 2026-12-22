# Midrange Burn duel (stage 1 -> 2) -- HANDOFF / checkpoint

Worktree `.claude/worktrees/duel-midburn`, branch `wip/duel-midburn` (from `origin/wip/duel-int` 33d43e73f). Push ONLY
`wip/duel-midburn`; never feature/control-mode or phase-1-2-deck-analyzer. Commits end with
"Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>". Scratch: `build/scratch/duel/midburn/` (primary checkout).
Builds: `bash scripts/box_lane.sh --slots 2 --cap-gb 8 -- <cmd>` (max 2 slots); never take claude_box.lock /
control-mode/BOX.lock. Never `timeout`, never run the viewer, never touch references/, leave the primary checkout's
test/ref_bench.json and o1.txt / r*.txt alone. Do not rebase while a build of this tree runs or is queued.

## USER rulings in force (verbatim, from docs/design/duel-small-set-stages.md and duel-review-set1-plan.md)
* "Let's actually replace Burn with Midrange Burn in our set." / "Because Burn is actually not a real deck we are
  using, just a one constructed by an agent."
* "I would like to have all of them able to play against each other before adding any other decks to that set."
* Stages: "1 -> 2 is just you going through an implementing everything that is 1v1 specific 2 -> 3 is additional
  inference to check for any missing possibilities and playing many test 1v1 games and perhaps even a agent play mode."
* "Another step we will need for many decks in the process is a heuristic creating one to make performance more
  acceptable and address quality concerns. Ideally you would suggest some up front before I even begin to review and
  test 1v1 deck play (based on performance or quality issues) and then we can add more later after I begin testing."
* "We may need to fiddle with the existing heuristics for 1v1. It's important that we don't just take the goldfish
  heuristics at face value. The existing five colour heuristic does not consider life loss."
* Burn order: B1 "That could be fine, but a lot of the time you want to hit different targets with blood and blaze and
  kill them both. However, if there is one high-value or only target that has 5 or less toughness hitting with both,
  blood first makes sense."; B2 "That makes sense to me."; B3 "Yes, we should consider this option." (Burn's levers live
  on wip/duel-burn-order; only the Blaze signature fix 5c05854bf is cherry-picked here.)
* Burn duel mulligans: "I would just leave it as-is pending a new mulligan table that we will eventually generate more
  applicable to 1v1." Orders: "For an order I want a full list with one item per position always."

## Done
* e8d06082b cherry-pick of 5c05854bf (Searing Blaze opposing-creature pin keyed in both plan signatures).
* Audit: `logs/duel/midburn/audit.md` (three read-only sub-audits merged).
* Uncommitted at the time of writing (commit after the syntax check): planeswalker support (projected loyalty,
  MsgKind::Loyalty, attack-a-planeswalker searched fan + combat routing + 704.5i at combat end, DUEL_PW_LEAF lever),
  Fireblast current land type, off-turn Magma Jet scry, MIDBURN_DUEL_GENERIC_DISCARD lever, test/unit/test_duel_midburn.cpp.

## Running
* Syntax check (lane): PID 1389988, `build/scratch/duel/midburn/syntax.sh`, log `syntax.log` ("done" last line;
  per-file `syn_<file>.log`).

## Remaining, in order
1. Syntax fixes; commit. 2. Full build in the lane (`./build.sh`, ~hours at 2 slots; header changes). 3. Full unit suite
in the lane (`build/Release/mtg-test`), fix. 4. Duel check: `python3 build/scratch/duel/midburn/make_manifest.py
build/scratch/duel/midburn/check1/manifest.json 2` (16 jobs), run on this tree's binary with `--threads 2` in the lane
(`--batch <manifest> --cards-json <wt>/src/cards/data/cards.json --game-log-dir check1/logs --game-trace-dir
check1/trace`, env -C the worktree, MTG_PGO=0). Read traces for misplays / `unsupported:`. 5. findings.md + push.

## Measurements
(none yet)
