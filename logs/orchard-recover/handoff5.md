# Orchard recovery -- handoff 5 (Claude, 2026-12-13 ~11:00 UTC)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/orchard-recover-claude`, branch `wip/orchard-recover-claude`.
Scratch `S=/workspaces/MagicDeckTester/build/scratch/claude-orchard`. Read handoff4.md and
`docs/design/orchard-deck-slowdown-recovery.md` (section "Session 5") first.

## Done (commits on wip/orchard-recover-claude)

| hash | what | binary |
|---|---|---|
| e96f4eb3b | Hinata Soulfire TARGET CREDIT (greedy prefix credit) -- measured WORSE, deleted in 7ee7cb764 | b10 (on) |
| 119e90506 | CG pick of 9919fc478 (prepay Orchard makes its Spirit) | b10+ |
| b87cf8f72 | CG pick of c3d4aca2e (selected Orchard-tap plan payable as executed) | b10+ |
| 284c94ae0 | greedy FLAT FOLD (`MTG_GREEDY_ORCHARD_FLAT_FOLD`, ordinary greedy walk drops Orchard bank cands; the collected walk covers them) + Soulfire-R same-plan promotion; credit default OFF; doc section | b11 |
| 7ee7cb764 | WIP b12: (1) Stuffy Escape reader tightened -- an Escape targeting OUR permanent / a same-plan hand card is no reader (sound: the no-tap plan casts the same Escape); (2) target-credit code deleted (Hinata credit back to 2672383cf); (3) promotion GENERALISED as `MTG_GREEDY_ORCHARD_PROMOTE` (renamed from `..._SOULFIRE_PROMOTE`): any collected-walk candidate with the SAME tail as the chosen no-prefix plan is executed (ApplyPlan) alongside it and promoted only if it DOMINATES (same own battlefield + hand, own tapped set a subset, opp life <=), most taps first, keeping the chosen plan's value. **Compile not verified at commit** (lane build in progress). | b12 |

Binaries: `$S/mtg-b4..b11`, `$S/mtg-old` (pre-Coin; run it from `.claude/worktrees/orchard-old-claude`, digest matches GT).
Every binary from b10 on includes both CG commits.

## Measurements so far (vs pre-Coin = a92f296d1~1)

**Hinata d0 (2000 games, deckagg net games / slower / faster):** b10nc +25 (43/18); b10 (credit on) +33 (61/28);
**b11 +19 (36/17)**; b11 flat-fold off +24; b11 promote off +21. Flat fold is NOT digest-identical (b11 vs b11nf
differ) but cuts d0 CPU ~25% (smoke cpu 2713 vs 3649; pre-Coin ~2191-2591). 40 of the 49 original residual games
recover on some legal binary; 9 never have: smoke 284 334 350 385 961, reg 175 514 777 826.
Pre-Coin d0 traces for all 2000 games: `$S/d0old/t` (new). b11 traces `$S/d0b11/t`. Classifier on the 36 b11-slower
games (`pretapcheck3.py d0old/t d0b11/t ...`, list `$S/d0b11/slower2.txt`): SAME 22, EXTRA 11, NOGAP 3; most diverge
at the KILL turn where pre-Coin ran Soulfire -> Reality Spasm x2 -> (Irencrag Feat) -> Crackle with Power.

**Root-cause lead (gi350 smoke, unfinished):** b11 reproduces pre-Coin's Soulfire exactly (same 7 targets incl. the
pre-tapped Spirit, same exiled cards), then the post-Soulfire greedy re-solve offers only Ornithopter/Preordain: no
Reality Spasm subset is scored, and Crackle (exiled by Soulfire, castable) never appears as a candidate on ANY new
binary b4-b11. With `MTG_HINATA_ORCHARD_READER_GATE=0` Spasm subsets come back (supply 12) but still no Crackle and still
T6. Pre-Coin's line is legal (float mana from the lands before each Spasm untaps them; supply 12 vs Crackle {6}{R}{R}).
Hypotheses to test: the Orchard bank candidate removes the Orchard from the payer pool so {Spasm} alone is unaffordable;
Crackle's X enumeration does not see the Spasm refloat. Repro: `$S/g350/m.json` (seed 1351 gi 350, d0),
`MTG_SOLVE_PROJ_TRACE=5` prints every fully scored greedy subset of T5. No candidate-list dump exists yet (needs a
temporary print in SolveUncachedBody).

**Stuffy searched, the 7 b8-slower games** (`$S/stf/<bin>/w`, traces `$S/stf/trb6`, `trb8`): b4 = b6 = pre-Coin on 6 of
7; b8 and b10 = landed (all +1). Cause = ba933fafa (Escape counted as reader for EVERY Escape plan; divergence is at T1
land choice under budget). stuffy_regression_d3_s2002 g23 is +1 on every binary (pre-Coin T4 relied on turn-start
Spirits for a T4 Blasphemous Act; d8 b0 on b6 = T4, recovers -- handoff3). b12 tightens the Escape reader; result pending.

**Branching census (17 Hinata slow games, units / greedy subsets / search subsets / cpu):**
pre-Coin 1.34M / 1.20M / 0.54M / 100s; b6 1.47M / 10.5M / 0.94M / 150s; **b11 1.97M / 3.74M / 3.21M / 188s**.
b11 la_cand 834K vs 478K pre-Coin, la_bp_wave 431K vs 228K. b11 searched slower in census: 2hg g45 T6, reg d3/d5 g26 T7,
smoke d3 g39 T6. Units rose b6 -> b11: bisect running (`$C/hb7`, `hb9`, `hb10`, C=$S/census; compare with
`python3 $C/ccmp.py hold hb6 hb7 hb9 hb10 hb11`). Stuffy census: pre-Coin 215K units, b11 469K (Escape re-admission).

## Running jobs (leave them; wait on PIDs / markers, never pgrep -f)

- **chain_f** PID 3381860 (`$S/val/chain_f.sh`, STATUS `$S/val/chain_f.STATUS`, DONE line at end): holds the big lock,
  running the full Hinata+Stuffy tier on b11 (mtg-b11 PID 3410256) -> `$S/tier_b11/{w,out.txt}`.
- **b12 lane build** box_lane PID 3411460 (build.sh 3413996), log `$S/val/build_b12.log` ('>>> done' on success).
- **copy_b12** PID 3416632 (detached): after 3411460 exits copies build/Release/mtg -> `$S/mtg-b12`; STATUS
  `$S/val/copy_b12.STATUS` ("copied" or "BUILD FAILED"). If the build fails, fix the compile, rebuild, copy by hand.
- **chain_g** PID 3416431 (`$S/val/chain_g.sh`, STATUS `$S/val/chain_g.STATUS`, DONE at end): waits for `$S/mtg-b12`
  and chain_f DONE, then under the lock: d0 arms `$S/d0b12`, `$S/d0b12np` (promote off), Stuffy 7 `$S/stf/b12`,
  census `$C/hb12`, `$C/sb12`, tier `$S/tier_b12`. NOTE: chain_g and chain_f are children of the old session; if
  either is gone without its DONE, relaunch the script (they are idempotent per stage only if you delete the stage dirs).
- **census bisect** lane PID 3411708 (`$C/lane3.sh`): hb7, hb9, hb10 into `$C/h<bin>`.

## What remains, in order

1. When b12 lands: `python3 $S/deckagg.py $S/d0b12`; `d0cmp.py $S/d0b11 $S/d0b12`; `resid.py ... $S/d0b12`; Stuffy
   7 games vs pre-Coin (table above); `ccmp.py old sb12`, `ccmp.py hold hb11 hb12`.
2. If b12 is clean: unit tests (`./build.sh release -- --target mtg-test` via the lane, then `scripts/unit_par.sh`);
   the Escape test "Orchard prefix admission: Escape can target the Spirit a real selected tap creates" must pass.
3. Finish the gi350 root cause (Spasm/Crackle missing from the post-Soulfire greedy re-solve) -- it is the shape of
   most remaining d0 slower games. Fix it in the greedy (permitted site) or in the Hinata gate if the gate is wrong.
4. Searched rows: `rowcmp.py $S/tier_b11` / `tier_b12`; `deckagg.py` (vs pre-Coin, and `--ref=a92f296d1`); list every
   searched slower game and run d8 b0 on it (`mklist.py <out> d8b0 key:gi ...`) under the lock.
5. Branching: read the hb7/hb9/hb10 bisect; root-cause la_cand / la_bp_wave / search_subsets growth; fold soundly.
   Target: no extra branches vs pre-Coin.
6. Doc: binaries table (b11, b12), credit deleted (measured worse), flat fold not identity, classification; commit;
   push wip/orchard-recover-claude only; `python3 scripts/check_references_safe.py`.
7. Final report.

## Open USER questions (surface, do not block)

- Defaults of `MTG_HINATA_ORCHARD_HOLD_EVAL`, `MTG_HINATA_ORCHARD_READER_GATE`, `MTG_HINATA_ORCHARD_READER_FOLD`,
  `MTG_STUFFY_ORCHARD_READER_FOLD`, `MTG_STUFFY_ORCHARD_CHAIN_CREDIT`.
- New generic TurnSolver levers `MTG_GREEDY_ORCHARD_FLAT_FOLD` (not digest-identical, so lossy-ish in d0) and
  `MTG_GREEDY_ORCHARD_PROMOTE`: they also move Creature Giving / Coin Flip d0 -- the coordinator should know.
- g29-type budget-only recoveries.

## USER rulings (verbatim)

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
- Brief: the target is NO extra branches vs pre-Coin; budget-only recoveries are NOT acceptable as the end state; the
  46 d0 "free-Spirit" games are not justified unless no legal ordering reaches the pre-Coin outcome (list with proof).
- Adoption bar: every slower game recovers at d8 b0 AND each deck's aggregate is net <= 0 vs pre-Coin.

Standing brief rules: no timeouts; one big process under `build/scratch/claude_box.lock`, small work via
`scripts/box_lane.sh --slots <=2`; MTG_RSS_CAP_GB <= 20; pooled batches; no greedy in the search window; sound folds
default ON, lossy OFF until A/B; never accept GT; push only wip/orchard-recover-claude; never json.dumps cards.json;
never touch Codex PID 2688203 or Coin launchers 2760531 2761584 2775190 2805337; rebase only; rebuild mtg-test before
trusting unit results; never edit a running chain script; never change src while a chain waits to build from the tree.
