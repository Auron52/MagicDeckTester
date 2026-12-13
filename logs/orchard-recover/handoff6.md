# Orchard recovery -- handoff 6 (Claude, 2026-12-13 ~11:55 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`, `C=$S/census`. Read handoff5.md (USER rulings are
repeated below) and `docs/design/orchard-deck-slowdown-recovery.md`, section "Session 6".

## Done this session

Commit (see `git log`; the WIP commit after 3b3a78b32 -- "WIP b13") holds:
1. `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY` (DEFAULT ON, DecisionProviders.cpp `OrchardHoldEvalApplies`): the Hinata and
   Stuffy -1 Orchard hold evals apply only inside the greedy picker. `TurnSolverInGreedySolve()` (TurnSolver.cpp) reads
   `g_greedy_solve_nest`, which is now also raised for the whole `TurnSolver::SolveUncached` (so SolveCrackFirst's
   collected-prefix walk prices taps as greedy). Order-only change for search. Unit test "Orchard hold eval is
   greedy-only: the searched menu keeps the default tap value" (test_rfx_pipeline.cpp) -- NOT YET BUILT/RUN.
2. `MTG_GREEDY_ORCHARD_PROMOTE` restored to b11's Soulfire-only form (b12's generalised dominance-checked form measured
   Hinata d0 +23 net vs +19 for b11, and cost 45x the d0 CPU: smoke cpu 140,876 ms vs 3,155 ms with it off).
3. TEMP diagnostics (env-gated, REMOVE before landing): `MTG_GREEDY_CAND_DUMP=<turn>` (SolveUncachedBody candidate
   list + board), `namespace orchdiag` counters + `MTG_ORCH_ENUM_DIAG[_SHOW]` in EnumeratePlansCore, TEMP lever
   `MTG_SEARCH_ORCHARD_FLAT_FOLD` (default off). NOTE the orchdiag atomics increment unconditionally (small CPU bias);
   gate them on the env static before any wall-clock comparison.
4. Doc section "Session 6".

Binaries: `$S/mtg-diag1` = b12 + diags (no greedy-only, b12 promote). `$S/mtg-diag2` = the WIP commit (b13);
chain_h copies it to `$S/mtg-b13`.

## Findings

**Branching (priority 1).** Census bisect (17 Hinata games): searched subsets pre-Coin 0.54M, b6 0.94M, **b7 3.99M**,
b9 3.96M, b10 2.59M, b11 3.21M, b12 2.67M. The b7 jump is the hold eval's MOVE ORDER (eval 2 -> -1 for an Orchard tap;
the searched walk never prunes on value). Hinata s3003 d5 g70: identical game (digest 8c7d36f17713052f) on b6 and b7,
units 23,707 vs 94,644, searched subsets 4,533 vs 74,576 (`$S/bis70`). Fix = item 1 above; measurement in chain_h.
Second source: the searched `EnumeratePlansCore` carries each Orchard twice (flat odometer groups in the ordinary walk +
the collected-prefix walk). TEMP `MTG_SEARCH_ORCHARD_FLAT_FOLD=1` on b12: searched subsets 2.58M -> 1.10M, CPU 166 s ->
121 s (pre-Coin 100 s), turns equal on 16/17 games, smoke d3 g39 T6 -> T5 (= pre-Coin) (`$C/hd1`, `$C/hd1sf`).
Soundness check: 118K of 376K flat Orchard plans had no prefix plan with the same `orchdiag::Sig`; the dump
(`$S/unm/err.txt`) shows they are ALL two-Orchard plans whose faces are swapped between the two Orchards (11R,12W vs
11W,12R): the prefix walk's state fold keeps one of the two identical boards. So `Sig` must canonicalise interchangeable
Orchards (sort faces, drop source ids) before the check can be called clean. Do that, re-run the check on the 17 games,
and if unmatched = 0 make the flat fold permanent: rename to a real lever (e.g. `MTG_SEARCH_ORCHARD_FLAT_FOLD`, DEFAULT
ON), unit test (a two-Orchard reader board: every flat plan's canonical signature is in the prefix walk), measure.
Further folds still owed (each Orchard should add one choice, tap-before-cast or not): (a) the prefix walk offers each
untapped Orchard separately (11R vs 12R are isomorphic boards; fold interchangeable Orchards); (b) per-face prefixes
(W/U/R for Hinata): the face is a payment choice; a deferred-colour float would collapse 3 faces to 1 but touches the
payer -- design first.

**gi350 d0 (priority 2), root cause found.** Old and new Soulfire exile the SAME 7 cards (pre-Coin had 5 free Spirits,
new has 4 + the pre-tap Spirit). b12 does not pre-tap (6 targets, Crackle not exiled) -> T6. b11 pre-taps R (Soulfire
promotion) but then the payer strands the blue: `MTG_FLOAT_TRACE` on b11 (`$S/g350/d1/ft11.err`): Orchard tapped R
(float r1); Soulfire's bill reached the payer as {R}{R}; it tapped Mountain (R) AND fed Cascade Bluffs from an ISLAND
(RR), three R for a two-R bill, leaving R floating and only one Island untapped -> no {U}{U} for Reality Spasm, no
Crackle. Pre-Coin's equivalent payment left both Islands. The legal pre-Coin line is: pre-tap R, pay the rest with
Mountain -> Bluffs (RR), keep Island + Island, Spasm x2, Crackle from exile. So the defect is a PAYER source choice
with a filter land (per-pip greedy over a filter that yields two), a mana-payment-exemption site. Next: find the per-cast
payer path for a single-cast plan with a plain float (prepay declines single casts), and make the filter feed exact-fit
(feed the filter from a source of the pips being paid when that pays the bill without leftover). Broad: every deck
with a filter land moves; scope + A/B accordingly.

**Stuffy 7 on b12** (`$S/stf/b12`): every game = pre-Coin turn except stuffy_regression_d3_s2002 g23 (T5 vs T4; d8 b0
recovers per handoff3). Stuffy census b12 297K units vs pre-Coin 215K (b11 469K).

**b11 tier vs pre-Coin** (`$S/tier_b11`): Hinata d0 +19 (36/17), Hinata searched +5 (17/12), Stuffy d0 -6, Stuffy
searched +7 (7/0).

## Update at handoff (~12:10 UTC)

* WIP b13 committed as 7518b4f42 (= `$S/mtg-b13`). Its chain_h results (census, d0 arms, Stuffy 7) are in the doc's
  "b13 measurements" paragraph: Hinata census units 1.63M / searched subsets 1.40M / CPU 132 s (pre-Coin 1.34M / 0.54M /
  100 s), 15/17 games at the pre-Coin turn. d0 b13 vs flags off: FLAT_FOLD Hinata -5, CG -23, Coin -14, Stuffy +1;
  PROMOTE Hinata -3, others 0. b13 d0 vs pre-Coin GT: Hinata +19 (36/17), Stuffy -6, CG +69 (79/10). Arm script:
  `$S/armcmp.py <dirA> <dirB> [--ref=<rev>]` (per deck).
* Greedy-only regressed Stuffy s3003 d5 g56 (T4 -> T5), so the NEXT commit (b14, after 7518b4f42) scopes
  `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY` to HINATA only and drops the Stuffy-based unit test. A Hinata unit test for the
  greedy-only order is OWED (BankManaTapEval outside the greedy != -1 with the hold eval on). b14 binary: a lane build
  was started at handoff -> `$S/mtg-b14` (log `$S/val/build_b14.log`); if it is missing, rebuild. The b13 TIER
  (`$S/tier_b13`) is still running under chain_h: its Hinata rows are valid for b14 (Hinata code identical); its Stuffy
  rows are the greedy-only Stuffy and must be re-run on b14 (Stuffy 7 + Stuffy census + Stuffy tier rows).

## Running jobs (all mine; harness-tracked in the old session -- if gone, relaunch the script)

- chain_g: DONE (tier_b12: Hinata d0 +23, Hinata searched +7 (19/12), Stuffy d0 -6, Stuffy searched +1).
- chain_h (`$S/val/chain_h.sh`, STATUS `$S/val/chain_h.STATUS`): waits for chain_g DONE and `$S/mtg-diag2`, then under
  the lock: d0 arms over Hinata/Stuffy/CG/Coin (`$S/d0x/{b13,b13nf,b13np}`, manifest `$S/d0x/m.json`), census `$C/hb13`,
  `$C/hb13go0` (greedy-only off), `$C/hb13sf` (search flat fold on), `$C/sb13`, Stuffy 7 `$S/stf/b13`, tier `$S/tier_b13`.

## What remains, in order

1. (census/d0 parts DONE, see Update) When chain_h's tier lands: `python3 $C/ccmp.py hold hb12 hb13 hb13go0 hb13sf` (+ bf_scored / cpu lines); `ccmp.py old sb12
   sb13`; d0 per deck: Hinata/Stuffy `python3 $S/deckagg.py $S/d0x/b13` (and nf/np); CG and Coin: compare b13 vs b13nf and
   vs b13np per game (net games, slower/faster; write a 20-line script, `.wins` in `$S/d0x/<arm>/w`); tier
   `deckagg.py $S/tier_b13`.
2. Build + run unit tests (`./build.sh release -- --target mtg-test` via the lane, then `scripts/unit_par.sh`).
3. Canonical `Sig` check, then the searched flat fold (above).
4. gi350 payer fix (above), then re-run the d0 classifier over the remaining slower games.
5. d8 b0 on every remaining searched slower game (`mklist.py <out> d8b0 key:gi ...`, under the lock).
6. Justified-loss list with proofs (a game is justified only if no legal line reaches the pre-Coin turn).
7. Remove TEMP diags before any landing; doc; commit; push wip/orchard-recover-claude only.

## Open USER questions (surface, do not block)

- Defaults of `MTG_HINATA_ORCHARD_HOLD_EVAL`, `MTG_HINATA_ORCHARD_READER_GATE`, `MTG_HINATA_ORCHARD_READER_FOLD`,
  `MTG_STUFFY_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`, and now `MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY`
  (changes Stuffy's searched move order too, where the Coin landing's Stuffy hold eval was measured).
- `MTG_GREEDY_ORCHARD_FLAT_FOLD` / `MTG_GREEDY_ORCHARD_PROMOTE` move Creature Giving / Coin Flip d0 (measurement in chain_h).
- g29-type budget-only recoveries.

## USER rulings (verbatim, carried from handoff5)

- "We should not be accepting Hinata and Stuffy being slower..."
- "There is no logical reason for them to be slower. For creature giving we need to go through the results in detail
  as well as I don't want it to be slower except where it specifically required the creature generated before the
  upkeep in the original. (there was no way to get 3 creatures for the opponent before that)"
- "Maybe the better way for Creature Giving would be to do an incremental change to the original to make it the
  beginning of the main phase."
- "And then work from there to change it to the final result."
- "That way the change should show no slowdown when going from beginning of main -> on tap and we can isolate the
  justified losses."
- "I don't think we should see any changes like that from Stuffy or Hinata, though. Let me know if you see anything
  different and we can discuss further."
- "I think this is still fine because: If we need the mana in main 1 we create the token then. If we don't we create it
  at the beginning of main 2, since all of our sweepers (that care about opponent creatures) are cast there."
- "Yes, but if that is the case it is still a defect. It means we aren't properly ordering those things. The token
  should be created before we cast and pay for the costs."
- "If the spells were instants it would be possible to cast in response to the trigger, but magic doesn't allow
  sorceries to be cast before the trigger goes off and the creature is present. So it is actually an invalid line."
- "(to pay the higher cost for Blasphemous Act)"
- "Okay, nevermind, you are right that it can be tapped to pay and end up with the sorcery cast under the trigger.
  However, it is also correct that we wouldn't choose that as it simply wastes mana."
- "+1 is not neutral. 0 is neutral."
- 2026-12-13: "Possibly, but we should still tap orchards before the end of turn when goldfishing with these decks."
- 2026-12-13: "That's a maybe from me. Ideally these changes don't require extra branches, so I'm a bit dubious. A
  small amount of extra CPU is likely expected, though."
- Brief: target NO extra branches vs pre-Coin; budget-only recoveries are not an acceptable end state; a d0 game is
  justified only if no legal ordering reaches the pre-Coin outcome (list with proof). Adoption bar: every slower game
  recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.
- Parent brief (this session): mana floated from a pre-cast Orchard tap stays in the pool through the phase, and the
  Orchard makes any colour.

Standing rules: no timeouts; one big process under `build/scratch/claude_box.lock`, small work via
`scripts/box_lane.sh --slots <=2`; MTG_RSS_CAP_GB <= 20; pooled batches; no greedy in the search window; "do nothing"
always offered; sound folds default ON, lossy OFF until A/B; never accept GT; push only wip/orchard-recover-claude;
never json.dumps cards.json; never touch Codex PID 2688203 or Coin launchers 2760531 2761584 2775190 2805337; rebase
only; rebuild mtg-test before trusting unit results; never edit src while a lane build of this worktree is compiling
(ninja keeps an object newer than an edit made mid-compile -- that broke one diag2 link this session).
