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

## Done (commits on wip/duel-midburn, pushed)
* e8d06082b cherry-pick of 5c05854bf (Searing Blaze opposing-creature pin keyed in both plan signatures).
* a229c69b1 planeswalker support (projected loyalty, MsgKind::Loyalty, searched attack-a-planeswalker fan + combat
  routing + 704.5i at combat end, MTG_DUEL_PW_LEAF lever), Fireblast current land type, off-turn Magma Jet scry,
  MTG_MIDBURN_DUEL_GENERIC_DISCARD lever, test/unit/test_duel_midburn.cpp. UNCOMPILED at commit.
* Later commit: off-turn Price of Progress (NonbasicBurnOptions) + Lavamancer at AfterCast when threatened
  (OpponentResponses.cpp), findings.md, this file.
* 0840fc67c audit.md + handoff.

## Running (all in build/scratch/duel/midburn/)
* Syntax check (lane, 2 slots): PID in `syntax.pid` (1389988), `syntax.sh`; result `syntax.log` (one "<file> rc=N" per
  TU, "done" last); per-TU errors `syn_<file>.log`. NOTE: it compiles the tree as it is when the lane admits it.
* Gate: PID in `gate1.pid` (1391776), `gate1.sh`: waits for the syntax PID; all rc=0 -> queues `chain1.sh` in the lane
  (2 slots); else writes "SYNTAX FAIL" to `gate1.status`.
* chain1 (`chain1.sh`): ./build.sh -> bin/mtg.mb1 (+ .commit) -> FULL units (`chain1/units.log`, ends "rc=") -> the
  16-game duel check (`check1/manifest.json`, `check1/logs`, `check1/trace`, `check1/batch.out|err`). Markers:
  `chain1/STAGE`, `chain1/stages.log`, `chain1/DONE` ("OK build=0 units=<rc> duel=<rc>" or "FAIL build rc=").
  Arm a waiter on `chain1/DONE` (a file test loop), never pgrep -f.

## Remaining, in order
1. If `gate1.status` says SYNTAX FAIL: fix the TUs (`syn_*.log`), commit, rerun `syntax.sh` + `gate1.sh` (lane).
2. When chain1/DONE lands: FAIL build -> read `chain1/build.log`, fix, requeue chain1 (lane). Units: every case must
   pass (test_duel_midburn.cpp is new; the fan test and the leaf test rest on assumptions: GenericProvider's AttackWith
   attacks with a lone Swiftspear vs an empty board; the idle plan exists with no actions; DefenderLeaf's board term
   is reached with a provider) -- root-cause, never weaken a test.
3. Read the 16 traces (`check1/trace/*_duel.json`, logs in `check1/logs`): grep `unsupported:`, aborts in batch.err,
   `SLOW-GAME`; look for Chandra being attacked (`[duel]`/combat lines), Loyalty messages ("loyalty #"), off-turn PoP
   ("Price of Progress -> each player"), Lavamancer after a cast, Fireblast vs Seas, face-vs-creature burn choices vs
   Stompy/Merfolk, Searing Blaze targets. Fix what is a defect; list misplays.
4. Goldfish identity: Midrange Burn goldfish digest must be unchanged except where a rules fix explains it (run a
   small goldfish batch of Midrange Burn on bin/mtg.mb1 vs a baseline built from 33d43e73f + e8d06082b, or confirm
   via the smoke tier on the integrated tip).
5. A/B for the two levers (arms C / P=MTG_DUEL_PW_LEAF / D=MTG_MIDBURN_DUEL_GENERIC_DISCARD via flags + duel.b_flags:
   `make_manifest.py <out> N '{"MTG_DUEL_PW_LEAF": true}'`), sized by the parent (big box), then the USER questions
   in findings.md get numbers.
6. Update findings.md; push wip/duel-midburn; report to the parent.

## Measurements
(none yet)
