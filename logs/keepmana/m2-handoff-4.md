# Keep Mana m2 deferral + buckets -- HANDOFF 4 (2026-12-05)

Worktree `.claude/worktrees/keepmana-m2`, LOCAL branch `keepmana-m2`. NEVER push. CPU: cores 0-5, 6 threads
(`taskset -c 0-5`, `--threads 6`, `MTG_BUILD_JOBS=4`), no nice. Scratch `S=/workspaces/MagicDeckTester2/build/scratch/kmm2`.
Brief: `logs/keepmana/m2-4-brief.md` (tasks 1-6); background: `m2-handoff-3.md`.

## Commits (keepmana-m2, local)
- earlier: aaa0df2c5, 7a827ac9e (m2 WIP), 6643fe5ca (bucket amendment lever), 875f7e3a8 (docs).
- `00f89e91c` (this agent, WIP, everything below in one commit):
  * `src/ai/ManaPayment.cpp` PreCombatHoldSplitTapLands: same payable prefix held/banked -> hold iff the held pool leaves
    more {G} after paying it (`green_left`), i.e. the tail spends the Chamber's {U}.
  * `src/ai/AIEngine.cpp` TakeTurn: the thread-local tail re-entry stamp (t_tail_m2_owner/turn) is cleared at the same
    engine's next main-1 call.
  * B+U DEFAULT: one lever `MTG_KEEPMANA_M2_DEFER_OMNATH` (heurarm KEEPMANA_M2_DEFER_OMNATH), `EnvOn(..., true)`;
    slots/env KEEPMANA_M2_DEFER (variant A) and KEEPMANA_M2_DEFER_UNTAP DELETED; untappers always deferred
    (DecisionProviders.cpp/.h, HeuristicArm.h).
  * Bucket amendment the ONLY path: `BucketsAmendOn`, slot KEEPMANA_BUCKETS_AMEND and the old order deleted.
  * `test/unit/test_keep_mana_provider.cpp`: tests updated to the single default-ON lever and amended buckets; new
    split-tap subcase ("a tail payable either way"); new case "the executor's tail re-entry stamp dies at the engine's
    next main 1".
  * Docs: `docs/design/keepmana-m2-defer.md` STATUS note + new section 6 (6.1 gi100, 6.2 gi14+leak, 6.3 d8 b0 table);
    `docs/design/keepmana-provider.md` 1a (amendment = only path) + section-2 pointer.
  NOTE: the new unit cases of the fixes passed (39/39 Keep Mana) on the PRE-default-flip build (`bin/mtg-fix1`); the
  default-flipped tests are NOT yet compiled/run -- build9 is doing that now.

## Findings
- **d5 gi100** (seed 85101): T4 Pool + tail Awakening banked the Chamber (old rule: hold only if a LONGER prefix pays;
  here both pay) -> Chamber's {G} pumped Omnath, tail ate it, {U} emptied, one mana short of the T5 Emrakul
  (`MTG_FSW_TRACE=1 MTG_FSW_TURN=4`: Pool line tail=9). Scored as played (same function both worlds) -> an encoding
  gap in the bank rule, not scoring. Fixed as above. **For the USER (via parent):** reads "If we need the mana for
  later" as including the {G} the tail would otherwise eat (it carries to the next turn under Omnath).
- **d3 gi14 + the cross-job "cache" leak = ONE defect**, not a cache: the executor's static thread-local tail re-entry
  stamp outlived its game; a later game on the thread whose AIEngine reused the address opened a main-2 solve at the
  same TurnSeq with no tail (gi14: T6 post-combat Myriad crack; leak: +200 units, same play). Fixed; leak repro
  `$S/idchk/m2.json --threads 1` on `bin/mtg-fix1`: base g17 = 163,514 units (exact).
- **d8 b0, every B+U slower game, fixed binary `bin/mtg-fix1` (pre-default-flip), one pooled batch `$S/r8b/`
  (pool.out):** base / B+U: d3 gi11 5/5, gi14 7/7 (identical digest), gi148 5/5, d5 gi74 5/5, gi100 5/5, gi144 6/6,
  2HG gi133 6/6, gi134 5/5. ALL RECOVER. Forced base kept hand (`force_mulligan` "2:38,32" gi11, "2:15,31" gi148):
  B+U 5/5, digests equal the natural B+U runs (B+U now keeps base's hand in both).
- So B+U passes (1)-(4) -> made default (task 5); fixes moved play -> confirmation A/B owed (running in the chain).

## RUNNING (do NOT kill)
- build9: `$S/build9.sh` PID 1714029 (`./build.sh release -- --target mtg mtg-test`, full 411-step rebuild because
  HeuristicArm.h changed). DONE marker `$S/build9.DONE` (rc); copies the binary to `$S/bin/mtg-def`. Log `$S/build9.log`.
- chain3: `$S/chain3.sh` PID 1714262, waits on build9.DONE then: Keep Mana unit (`$S/unit_km3.out`, `UNIT_KM3_DONE`;
  chain stops if it fails) -> full mtg-test (`unit_full3.out`, `UNIT_FULL3_DONE`) -> `test/scenarios.sh`
  (`scen3.out`, `SCEN3_DONE`) -> smoke `THREADS=6 MTG_PGO=0 ... --smoke` (`smoke3.out`, `SMOKE3_DONE`) -> confirmation
  A/B `$S/cf/cf.json` on `bin/mtg-def` (`cf/cf.out`, `cf/logs/*.wins`, `cf/CF_DONE`) -> `$S/CHAIN3_DONE` ("ok", or
  "build rc=" / "unit rc=" on an early stop). Wait with a run_in_background waiter on the markers.
- Confirmation A/B design: 150 g/shape, arms base = `{"MTG_KEEPMANA_M2_DEFER_OMNATH": false}` vs new = default, SAME
  binary (so base carries the amended buckets too; buckets were measured separately in keepmana-provider.md 1a: 2
  faster / 0 slower). Fresh seeds d3 b10 s90001 (ignore_play_profile) / d5 b20 s91001 / 2HG d5 b20 s92001 (30 life,
  2 heads). Job names cf_base_<sh>, cf_new_<sh>. Pair with `$S/pair5.py` after `sed 's/km_/cf_/g'` into a copy, arms
  `new`.

## What remains, in order
1. When chain3 lands: check unit (Keep Mana + full; previous full count 4589 cases), scenarios (698 before), smoke.
   Known pre-existing smoke movers: gods d0/d3/d5 s1001, gods2hg d5 s1001, cyclone d5 s1001. Keep Mana rows WILL move
   (our play change: buckets + B+U default) -- list them as ours; list any other mover with its cause. Do not accept GT.
   If a default-flip unit test fails, fix the test/code (likely suspects: the Emrakul-loop case now has an Omnath added;
   the "plan set" case now has an Omnath added; the stamp case sets the lever =0 for g2-g4).
2. Confirmation A/B: pair per game; every slower game -> d8 b0 replay (base vs new, one pooled batch, on `bin/mtg-def`,
   jobs like `$S/r8b/pool.json` with flags `{"MTG_KEEPMANA_M2_DEFER_OMNATH": false}` vs `{}`). Each must recover or get
   a named cause for the parent/USER. If B+U then fails, flip the lever default back OFF and report why.
3. Add the A/B + validation results to `docs/design/keepmana-m2-defer.md` section 6 (new 6.4) and commit (amend-free,
   a new commit).
4. Short report to the parent: gi100/gi14 causes + fixes, the leak fix, the d8 b0 table (above), B+U default, bucket
   default, validation, the confirmation A/B. Surface for the USER: the split-tap reading in 6.1.

## Parent decisions (binding on you)
1. **The candidate is B+U** (`MTG_KEEPMANA_M2_DEFER_OMNATH` + `MTG_KEEPMANA_M2_DEFER_UNTAP`). The USER said of A vs B:
   *"Either are fine, but I think we should include the untappers and eldrazi there whenever we do main 2."* The
   data picks B+U (lower units d3/d5, better total win turn, fewer slower games, fewer moved games). Drop A+U work:
   do NOT inspect A+U gi133 / d5 gi74.
2. **The bucket amendment is the USER's ruled policy, so it becomes the default.** The USER gave the rules; the
   thresholds as encoded (Myriad early-first below 5 lands or while untappers in play + hand < 2; Eye fills a land
   slot only as the 6th+ land) ARE the rulings' encoding and are settled. Its A/B is 2 faster / 0 slower. Make it
   the only path: delete the lever and the superseded bucket code ("delete, don't lever"); if the old code is shared
   with something else, default the lever ON instead and say why.
3. The kept-hand games (d3 gi11, gi148): the mulligan's bottom playouts play with the lever, so the kept hand can
   change. That is a mulligan interaction, not an in-game loss. To separate it, replay each with the BASE arm's kept
   hand forced (exact hand; see `scripts/ref_bench.py --force-mulligan` or the engine's forced-hand option) at
   `--depth 8 --budget-ms 0` under B+U. Report both readings.


## USER quotes (verbatim, all binding)
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."*
- 2026-12-05: *"Arguably we could even put the untappers in main 2."*
- 2026-12-05: *"Simic Growth Chamber is the only difficult one because the blue will be wasted. If we need the mana for
  later and don't have lethal we should keep it up. Otherwise we can tap."*
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
- 2026-12-05: *"We just need to find a way to avoid heavy cost there, and in theory that should be possible if we are
  smart about it."*
- 2026-12-05: *"Since we are splitting items that go in one and the other phase."*
- 2026-12-05: *"2. Either are fine, but I think we should include the untappers and eldrazi there whenever we do main
  2."* (candidates A+U and B+U; base / A / B are controls)
- 2026-12-05 (buckets): *"I would keep a singletone Eye over quite a few things. It can even help with mana, so it
  should fill that bucket when we are doing okay on mana, but it probably should not be prioritized over a singleton
  Emrakul. We only need 2 untappers generally."*
- 2026-12-05: *"Also, I wouldn't deprioritize Myriad landscape unless we have a fair amount of mana out. When it is
  earlier the card is pretty strong."*
- 2026-12-05: *"For Eye of Ugin I would still try to have at least 5 non-eye lands, but I guess that means that our
  6th could be eye."* (coordinator's encoding: Eye fills a land slot only when non-Eye lands in play + non-Eye lands
  kept ahead of it >= 5; it does NOT rank first among lands)
- 2026-12-05: *"1. Awakening should actuallly be top priority and kept over Wilderness Reclamation, since it gives 2
  additional taps. The Myriad Landscape adjustment seems okay unless we are lacking in untappers. In that case I would
  keep it as-is to fetch more mana."* (encoding: Awakening > Reclamation, quota 2 net of play; Myriad early-first
  while in play + in hand untappers < 2, last only at 5+ lands with the quota filled)

## UPDATE after writing (chain3 stopped early)
build9 rc=0 (`bin/mtg-def` exists). chain3 STOPPED at the Keep Mana unit step: `CHAIN3_DONE` = "unit rc=1". 37/38
pass; the one failure is `Keep Mana main-2 deferral: the Emrakul loop still wins in round 5` (test line 613):
`CHECK(e.extra_turns_taken >= 2)` got 1. Both `== 5` win checks PASS. Cause: the Omnath I added to that test (so the turn
is a deferral turn under B) adds attack damage, so the opponent (45 life) dies after one extra turn. A test
assumption, not a play defect. Fix: raise `s.players[1].life` (e.g. 45 -> 60, check the round-5 win still holds) or
drop to `>= 1`, rebuild `--target mtg-test`, then rerun chain3 from the full mtg-test step (edit chain3.sh to wait
on the new build marker; the A/B binary `bin/mtg-def` is unaffected by a test-only change).
