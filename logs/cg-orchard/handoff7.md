# Creature Giving Orchard slowdown: handoff 7 (Claude, 2026-12-13 ~15:10 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/cg-orchard-claude`, branch `wip/cg-orchard-claude`.
Scratch S=`/workspaces/MagicDeckTester/build/scratch/claude-cg-orchard`. Run everything from the worktree.

## USER rulings, complete and VERBATIM (in order)
1. "We should not be accepting Hinata and Stuffy being slower..."
2. "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail as well as I don't want it to be slower except where it specifically required the creature generated before the upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
3. "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the beginning of the main phase."
4. "And then work from there to change it to the final result."
5. "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the justified losses."
6. "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything different and we can discuss further."
7. (Stuffy) "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
8. "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token should be created before we cast and pay for the costs."
9. "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
10. "(to pay the higher cost for Blasphemous Act)"
11. "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger. However, it is also correct that we wouldn't choose that as it simply wastes mana."

USER rulings 2026-12-13 relayed by the coordinator (VERBATIM, with the coordinator's ACTION):
1. Varchild: USER: "Hmm... Are we starting with the critters on the field? If so, we should isolate the change for testing."
   ACTION: isolate the fed9d3f40 Defense-of-the-Heart beginning-upkeep snapshot: build MAIN + the snapshot ONLY (plus any
   prerequisite), run pooled vs MAIN on the same manifest (searched + d0 + b0); every slower game must be the Varchild class.
   Also split C5f8->Cfed so the remaining folds are measured without the snapshot. Report both tables, and confirm in one
   line: tokens from Varchild's PREVIOUS upkeep count; only the same-upkeep ones do not.
2. End-of-turn Orchard taps: USER: "Possibly, but we should still tap orchards before the end of turn when goldfishing with
   these decks." ACTION: confirm every unused Orchard is tapped before end of turn in searched, playout and d0; Spirits must
   exist before the next upkeep. Any path that lets an untapped Orchard pass the turn is a defect: fix it.
3. Recovery bar: USER: "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A
   small amount of extra CPU is likely expected, though. Naturally Creature Giving will have more branching because it wins
   later." ACTION: target is NO extra branches vs MAIN/pre-Coin; report census branching (units/nodes) next to turns; small CPU
   increase OK; extra branching only from winning later is expected; name any other extra branching and fold it where sound.

Coordinator rules: only OLD->MAIN slowdowns are accepted, and only lines that needed the opponent's creature before the
upkeep; every later step must show no slower games (a slower game = defect to root-cause and fix soundly). Tapping the
Orchard during payment is legal but dominated; pruning it is a sound fold. VARCHILD default until the USER answers:
accept a game only with the Orchard class's standard of proof, and list those games separately. Holds
(MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL) stay env arms, DEFAULT OFF; "Because the holds are default OFF and
USER-owned, the comparison of record must be the default-OFF build. Make sure your step table has a holds-OFF arm for
every step, and report holds-ON only as the A/B." Never restart auto_run.sh; big runs go under
build/scratch/claude_box.lock, one at a time. Rebase only, never merge. Subagents never push the shared branch.
Parent brief 2026-12-13 (this session): BRANCHING is the USER's central test ("Ideally these changes don't require
extra branches ... A small amount of extra CPU is likely expected"); sound folds default ON; greedy levers A/B/C/H
default OFF regardless, adoption is the USER's call; a lever is a clean win only if net <= 0 on every deck that moves.
Coordinate with the sibling on wip/orchard-recover-claude (never edit its worktree).

## Done this session
- **Validation of 9887d46f5** (== ec9245bd2 source): unit suite 4908/4908 pass (`S/unit11.log`; the relaxed twin
  assertion is verified); scenarios 725/725 pass (`S/scen11.log`, binary `S/arms/CGF10/mtg`). Smoke NOT yet run.
- **CI**: ec9245bd2 Windows run 49122887121 was still in progress at handoff (`S/ci_ec92.log`, watcher may have died).
  4611e1403 and 57b81e3b0 were GREEN.
- **Root cause of the inert walk twin fold**: Orchard taps (`BankManaTap`) were never given an `equiv_tag`
  (only casts and `ActivationEquivTag` activations are), so the act-source canonical-prefix fold never saw twin
  Orchards in ANY route, and the 9887d46f5 walk code + cross-route `clear_tags` were inert.
- **6e377158e (WIP, UNVERIFIED, pushed with this file)**:
  - TWIN ORCHARD FOLD `MTG_ORCHARD_TWIN_FOLD` (heurarm slot ORCHARD_TWIN_FOLD, default ON): `OrchardTwinTag` stamps a
    (class, face) tag on twin Orchards' taps in `CollectBankManaActions` (`OrchardsInterchangeable` = the sibling's
    test, plus `PermIsPlainForFold`); FinalizeFoldTags + the prefix rule fold the selected route and greedy; the walk
    code now gates on stamped tags (`MTG_ORCHARD_WALK_TWIN_FOLD` removed); walk prefix copies clear the tags.
    `MTG_ORCHARD_TWIN_FOLD_VERIFY=1`: `EnumeratePlansCore` is now a wrapper over `EnumeratePlansCoreBody` that
    re-enumerates with the fold off and compares canonical boards (twin ids renamed, battlefield sorted); prints
    `[orchard-twin-verify] ... unmatched=N` at exit.
  - ORCHARD TAP READER DEPENDENCY `MTG_ORCHARD_TAP_DEP` (heurarm slot ORCHARD_TAP_DEP, default ON, cost only):
    `AppendOrchardTapReaderDeps` adds an any-of-reader-groups requirement per Orchard-tap digit to the odometer's
    `EquipPieceDeps` (both sites: greedy Solve and EnumeratePlansCoreOnBoard) when the capacity's board term is 0; keeps
    `gs` sorted. Under `MTG_ORCHARD_TAP_CAP_VERIFY` it is off and `[orchard-tap-cap] MISMATCH dep` is printed for any
    subset it would skip that the full test admits.
  - Unit tests: the capacity test now asserts `tapped_ids == {23101}`; new "CG Orchard: twin Orchards fold to the oldest
    copy in both routes; non-twins keep both".
  - Doc: "Handoff-7 session" section in docs/design/creature-giving-orchard-slowdown.md (mechanism; numbers TODO).
- The sibling's `MTG_ORCHARD_PREFIX_SYMMETRY_FOLD` (8f88d300a) covers the collection walk only, not the selected route;
  not cherry-picked (its commit is a WIP bundle). Its planned "per-colour fold" is what this branch already has as the
  any-colour tap (`OrchardTapFloatsAnyColour`); tell the coordinator so the sibling can reuse it.

## Chains armed at handoff (may die with this agent; relaunch commands below)
- Build: lane PID 3569456 (`./build.sh && ./build.sh release -- --target mtg-test`, log `S/build_twin.log`, ends with
  `EXIT <rc>`). TurnSolver.cpp compile started 14:56:06, after the last source edit (14:55:40), so the binary matches
  6e377158e. If it died: `bash scripts/box_lane.sh --slots 2 --cap-gb 5 -- bash -c './build.sh && ./build.sh release -- --target mtg-test'`
- Waiters (sleep-15 loops; parents 3571219 / 3571341 / 3571253) chained on `^EXIT 0` in `S/build_twin.log`:
  1. snapshot + census: `mkdir -p S/arms/CGF11; cp build/Release/mtg S/arms/CGF11/; cp src/cards/data/cards.json S/arms/CGF11/;`
     then `bash S/tools/cen11.sh > S/g/cen11.driver.log 2>&1` (marker: `ALLDONE` in `S/g/cen11/STATUS`). It runs, two
     at a time through the lane: gi5 b0 census arms (default, TAP_DEP=0, TWIN_FOLD=0, both off; with
     MTG_ENUM_REJECT_CENSUS=1) into `S/g/cen11`, the verifiers (TWIN_FOLD_VERIFY+EQUIP_DEP_SKIP_VERIFY, TAP_CAP_VERIFY),
     then gi12 b0 d3 and d5 (CGF11 vs MAIN) into `S/g/cen11g12d3`, `S/g/cen11g12d5`.
  2. unit suite: `cp build/Release/mtg-test S/mtg-test-cgf11; bash scripts/box_lane.sh --slots 1 --cap-gb 6 -- S/mtg-test-cgf11 --no-colors > S/unit12.log 2>&1`
  3. a Monitor on the build EXIT (notification only).

## Remaining, in order
1. Build done -> unit suite (S/unit12.log) must pass, incl. the two "CG Orchard" twin/capacity tests.
2. Census + VERIFY (S/tools/cen11.sh): `[orchard-twin-verify] unmatched=0`, no `MISMATCH dep`, `[equip-dep-skip] VERIFY
   unsound=0 dep_miss=0 verdict_miss=0`. Compare `python3 S/tools/cencmp.py S/g/cen5/MAIN.census <arm>.census 1` (MAIN
   gi5 T1: 145,595 units, 63,238 emitted; CGF8: 501,072 / 132,941, x3.44 / x2.10). Report branching vs MAIN after
   each fold (twin alone = TAP_DEP=0 arm; dep alone = TWIN_FOLD=0 arm). The both-off arm should equal the CGF8 census
   (`S/g/cen8/CGF8:MTG_ENUM_REJECT_CENSUS=1.census`). If VERIFY shows mismatches: fix or set the default OFF.
3. gi12 b0 abandons (CGF8 abandons at 2M units on reg d3/d5 s30001; MAIN does not): read the census at the abandon turn
   in `S/g/cen11g12d{3,5}`.
4. Smoke WITHOUT --accept, under the box lock, MTG_PGO=0:
   `flock /workspaces/MagicDeckTester/build/scratch/claude_box.lock env MTG_PGO=0 bash test/regression.sh --smoke --deck=creature_giving,creature_giving2hg`
5. ONE pooled big batch under the lock: `bash S/tools/big11.sh` (manifest `S/runs/big11/manifest.json` = full CG
   manifest x {ON, TWOFF, DEPOFF, BOTHOFF} (40 jobs) + cross-deck held-out d0 s7007 lever A/B (76 regression d0 rows x
   {off, A, B, H}, C only on creature_giving/blackdrain; 306 jobs, 302,400 games; d0 ~2 ms/game). Marker `DONE` in
   `S/runs/big11/STATUS`. Then `python3 S/tools/big11_report.py`: CG rows per arm vs CGF8 and MAIN (BOTHOFF must be
   byte-identical to CGF8 digests), units/cpu, the 17 residual games (`S/runs/cgf11/residual17.list`) at row settings,
   and the per-deck d0 lever table. Levers stay DEFAULT OFF; adoption is the USER's call (clean win = net <= 0 on every
   deck that moves).
6. Fill the numbers into the doc's Handoff-7 section; commit (drop "WIP"/"UNVERIFIED" once verified); push
   wip/cg-orchard-claude only; watch CI with `gh run watch <id> --interval 60 --exit-status` in the background.

## Measurements so far (baseline, S/runs/cgf8, 32 threads)
MAIN -> CGF8 per row, units / cpu ratio: 2HG smoke d5 x1.42/x1.27; reg d3 s2002 x1.50/x1.57; reg d3 s30001 (b0)
x1.67/x2.83; reg d5 s2002 x1.60/x1.43; reg d5 s30001 (b0) x1.99/x3.52; reg d5 s3003 x1.60/x1.50; smoke d3 x1.37/x1.29;
smoke d5 x1.50/x1.51; d0 rows cpu x1.31 / x1.51. gi5 b0 T1 census MAIN -> CGF8: units x3.44, emitted plans x2.10,
enumerations x9.23 (461K refused at selected-prefix-cap).

## Open USER questions
- Hold switches MTG_ORCHARD_GREEDY_HOLD / MTG_CG_ORCHARD_HOLD_EVAL (held-out: d0 -395 summed turns, searched ~neutral).
- Greedy levers A/B/C/H adoption (CG: A cleanest; cross-deck A/B is step 5 above, not yet run).
- Varchild acceptance standard (the 18 searched Varchild games).

## Addendum (~15:45 UTC)
`./build.sh` (mtg + mtg-analyze) FINISHED; the lane job is now compiling mtg-test (410 TUs, the HeuristicArm.h slot
forces a full recompile; ~80/410 at 15:45 on 2 slots). The chained census/unit waiters key on `^EXIT 0`, which only
appears after mtg-test links, so they idle until then. You need not wait: `build/Release/mtg` already matches
6e377158e. Snapshot it into `S/arms/CGF11` and run `bash S/tools/cen11.sh` now (if the old waiter survives, it would
re-copy and rerun the census; stop it first: the sleep-15 loops under parents 3571219 / 3571341 / 3571253).

## Addendum 2
The build FINISHED with `EXIT 0` (mtg + mtg-test, both matching 6e377158e). The chained waiters were killed at the handoff before starting, so nothing ran and `S/unit12.log` does not exist. Run the snapshot, `S/tools/cen11.sh`, and the unit suite directly (commands above).
