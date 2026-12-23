# One applier, step 3 (third part): items 2 and 3 validated, item 3 narrowed

Branch `wip/one-applier-20261221`. All runs: Release (`MTG_PGO=0`), `MTG_RSS_CAP_GB=30`, the full
`test/regression.sh --smoke` (311 configs + scenarios), via `build/scratch/one-applier/chain-s3d.sh <tag>` (lever OFF
with census + post-apply oracle, then lever ON with post-apply oracle + `MTG_FD_ORACLE`). Scratch:
`/workspaces/MagicDeckTester/build/scratch/one-applier/` (`smoke-s3{d,e,f}-{off,on}.log`, `wins-s3{d,e,f}-{off,on}`,
`s3{d,e,f}-off-census.jsonl`, `s3{d,e,f}-{off,on}-pa.jsonl`).

## Commits

| commit | what |
|---|---|
| `c868c01b4` | item 2: committed searched lines with recorded continuations go to the applier (`apply-rec`), applied in the recording world (`ApplyPlanLive`) |
| `a91fc9335` | item 2 MISS RULE (`rec-miss`: an isolated copy apply must re-make the records, `RecTreeKey`); item 3 live re-solve hook (`TurnSolver::LiveResolveFn` / `LiveResolveScope`), installed for every lever apply; gate `apply-fresh-{pinned,combo,bp}` + `apply-cont` |
| `7aa079b59` | **item 3 narrowed**: the hook returns the applier canon on a COMMITTED line (no live re-solve); `apply-cont` back on the executor. `pa_compare.py --moved` (splits findings into moved / unmoved games, `--examples 0` lists all), `speed_moves.py` (names every searched slower / faster game) |
| (this report) | report, `step3e-*` / `step3f-*` evidence, `step3d-pa-compare.txt` |

## Smoke, both ways

| run | binary | lever | result |
|---|---|---|---|
| s3d-OFF | `c868c01b4` | OFF + census | ALL PASS 311/311, 0 changed (previous agent) |
| s3d-ON | `c868c01b4` | ON | 63 configs changed; searched 216 play-changed, **2 slower** (hydras / hydras2hg gi 3, `recm ne`), 2 faster |
| s3e-OFF | `a91fc9335` | OFF + census | **ALL PASS 311/311, 0 configs changed, 0 play-changed** (the census copy now runs the re-solve hook under `CopyApplyIsolation`: no leak) |
| s3e-ON | `a91fc9335` | ON | 87 configs changed; searched **478** play-changed, **5 slower**, 7 faster, **1 unexplained** (hinata d5 gi 11) |
| s3f-OFF | `7aa079b59` | OFF + census | **ALL PASS 311/311, 0 configs changed, 0 play-changed** (makespan 11m50s) |
| s3f-ON | `7aa079b59` | ON | 68 configs changed; searched **230 play-changed, 0 slower, 3 faster, 0 unexplained**; d0 1,107 (390 slower / 57 faster, the step-2 classes, unchanged); scenarios pass |

### What went wrong in s3e, and the narrowing

- **The hook re-solved on committed lines; the executor never does.** On a committed line the executor's cast-armed
  occurrence takes `replay_segment()` (nothing when the plan recorded nothing there), and its section / acquisition
  fallbacks are gated on `!fd_plan_committed`. In the s3e census the hook re-solved in ~1,850 committed phases
  (apply-pinned 1,098, apply-rec 384, apply-bp 79, apply-cont 287), and the executor re-solved in 6 of them. Result:
  41 kind-4 "bp_choice re-derived" moves, slower buyback / buyback2hg gi 1 (6 -> 8, three configs) and donate2hg d5
  gi 12 (7 -> unwon), and the unexplained hinata d5 gi 11 (7 -> unwon: its T4 committed re-solve ran on the real
  game's memos, while the census copy ran on isolated ones, so the census said equal). **Fix:** `fd_plan_committed`
  makes the hook return false (applier canon / EMPTY), which is the 3c/3d behaviour validated before. Trace `lr` = `c`.
- **`apply-cont` did not converge.** The executor reaches no breakpoint in 3,116 of 3,139 such phases (its own
  reactive self-return / dig handling), while the applier resolves a site-10 occurrence there: 379
  fingerprint-different phases (breaching which-copy 239, extraturns casting Walk the Aeons / Horn of Greed after the
  plan 110, buyback recasting Sprout Swarm with buyback 14). Moved 195 breaching which-copy games and 32 "applier cast
  beyond the plan" games. **Narrowed:** these phases stay on the executor (`cont`), as the handoff allowed. Porting
  them needs the executor's reactive self-return / dig policy as an applier rule, not the re-solve hook.

## s3f lever-ON moved searched games (230), by class (`step3f-moves-lever-on.txt`)

| class | games | effect | kind |
|---|---:|---|---|
| log only, both won (alchemist post-win hand-entry canon; 3c class) | 92 | none | L |
| hidden state (graveyard / hand / staged order) | 72 | none | H |
| log only, state equal | 23 | none | L |
| which identical copy | 14 | none | 1 |
| executor re-solved at a breakpoint (buyback fresh-bp: both re-solve, the Karoo / shock-land outcome differs; snow) | 10 | none | 1 |
| searched bp_choice re-derived outside the solve context (boars, bruna; cyclone / th2hg fresh-pinned) | 8 | th2hg gi 47 faster | 4 |
| breakpoint plan, both greedy, continuation differs | 6 | none | 1 |
| recorded continuation replayed by executor, re-derived (the `recm` keq-but-different and morph phases; niv gi 81) | 5 | niv gi 81 faster | 4 |
| different card discarded / milled (th) | 2 | none | 1 |
| applier cast beyond the plan (bruna gi 100 fresh-bp: the re-solve casts after Open the Armory) | 1 | none | 1 |

By the first census-different lever-applied phase: apply-rec 69, apply-bp 65, apply-combo 54, apply 15, apply-pinned 12,
**apply-fresh-bp 14, apply-fresh-pinned 4** (the item-3 share: 18 games, 0 slower, 1 faster).

**Slower searched: 0. Faster searched: 3**, each with its cause:
- niv d5 gi 81 (6 -> 5): the FD oracle's `[fd-diverge]` game (present since 3a). The applier realises the line the
  search scored: T4 `apply-rec` `Preordain | bp[k4:Spirebluff Canal k0:Preordain]`, where the executor's replay
  drifts. The s3e and s3f batch.err hold 0 `[fd-diverge]`.
- shades d3 gi 42 (6 -> 5): as in 3b / 3c. T5 apply-pinned `Increasing Ambition + Liliana + Increasing Ambition
  bp_choice=0@0`: the applier realises the FD oracle's predicted T5.
- th2hg d5 gi 47 (unwon -> T8): T2 `apply-fresh-pinned` `(defer) + Treasure Hunt bp_choice=2@0`. The executor
  re-derives the targeted pick outside the solve context and plays Cascade Bluffs, where the applier plays the scored
  Reliquary Tower (kind 4).

The item-3 fresh classes left as they are (no slower game; documented, not chased further, per the brief):
- **Fresh `(defer)` land + tutor / exile-draw** (hinata Gamble, mirrorwing Oracle's Restoration / Fists of Flame,
  bruna Open the Armory: 7 games). The hook re-solves at site 3 / 5, while the executor's census shows no re-solve
  (`exec_bp_resolves 0`) and leaves the deferred land in hand. The applier plays the land the re-solve chose, so the
  executor appears to lose a land drop here. This is worth a repro later, because it may be an executor defect.
- **Fresh Karoo + cantrip** (buyback Simic Growth Chamber + Brainstorm / Whispers: 6 games). Both sides re-solve, and
  the executor ends with the Chamber in hand and a shocked Breeding Pool where the applier plays the Chamber. This
  differs in the `karoo_deferred` handling around the re-solve's land.

## Item 2 (`recm`, s3f lever-OFF census, `step3f-recm.txt`)

4,704 `apply-rec` + 7 `rec-miss` searched record phases. 3,906 equal, 731 hidden, 30 log-only, 40 DIFF. `rec-miss`
fell from 21 (s3e) to 7: the committed-line re-solve had itself broken the re-make check. The hydras gi 3 slower pair
of s3d is gone: the miss rule sends those phases to the executor.

## Post-apply oracle and payment findings (`step3f-pa-compare.txt`, `step3e-pa-compare.txt`, `step3d-pa-compare.txt`)

s3f-ON: `DOMINATED=965 END-FLOAT=24,149 UNPAYABLE=3,788` (OFF: 965 / 24,345 / 3,771). Applier-introduced, listed
individually by `pa_compare.py --examples 0 --moved`:
- **In games the lever did NOT move: 0** among the 311 configs. One scenario record remains: `- seed=1 T3 m1 END-FLOAT
  +1 g1` (a pays-180 apply where the executor's 178-payment line floats one generic). It has been in every lever-ON
  run since 3c (s3g-ON holds the same record), where the colliding scenario key (`job "-"`, seed 1) hid it. It
  predates items 2 and 3, and the record does not name the scenario. It is floating mana, not an unpayable or
  dominated payment.
- **In moved games:** UNPAYABLE 17. All are alchemist / alchemist2hg Combo Off games (Arbor Elf in the taps: the
  oracle's known untapper gap), the same set as 3c plus 3 more seeds of the same class. DOMINATED 1 (extraturns d0
  seed 1283, the d0 second-pass class, as in 3b / 3c). END-FLOAT 264, in moved d0 / alchemist games.
- The s3d-ON (item 2 only) and s3e-ON runs show the same picture: no unmoved-game finding apart from that scenario
  record; UNPAYABLE 14 / 13 alchemist.

No new payment difference anywhere. The executor's own 3,771 UNPAYABLE and 965 DOMINATED are unchanged and outside
this refactor.

## Estimate

Items 2 and 3 cost about 1.5 days together, at the low end of the earlier estimate, because item 3 shrank to fresh
plans. Of the searched first entries, the lever now applies 103k of 106k (apply 86.4k, apply-bp 7.5k, apply-rec 4.7k,
apply-pinned 3.4k, apply-combo 0.4k, fresh 0.17k). The executor keeps `cont` (3,155), `rec-miss` (7), the tail,
`pinned` (3) and all of d0's breakpoint / cont phases. Whole refactor: **12-17 days** remaining is my estimate, now
mostly the d0 side (second-pass replacement, 834 d0 games, plus the d0 breakpoint phases) and the `cont` port (the
executor's reactive self-return / dig / cycling policy as applier rules, about 2-3 days with validation). The cycling
ports (Cyclone / Fluctuator / Treefolk) fall inside that `cont` work.

## What remains, in order

1. **`cont` phases (3,155 searched)**: port the executor's reactive self-return / dig / cycling handling
   (`UseSurplusLandAbilities`, `eom.dig_choice`, the buyback recast policy, breaching's which-copy) so the applier
   reaches no site-10 occurrence the executor does not. Then re-gate `apply-cont`.
2. The two fresh item-3 classes above (a `(defer)` land the executor leaves in hand; the Karoo + cantrip re-solve
   land). Repro one each, e.g. mirrorwing d5 gi 15 T7 and buyback d5 gi 6 T2.
3. Step-1 log leftovers (Niv draw loop, hoisted equips, typecycling), as their phases reach the lever (none is among
   the s3f moves).
4. d0 breakpoint phases (the hook returns false at depth 0 today).
5. NOT unless asked: the d0 second-pass replacement; the Cyclone / Fluctuator / Treefolk cycling ports.
6. Optional: the alchemist / EDF post-win hand-entry log class (92 searched, both won), as in report 2.
7. Payment follow-ups outside the one applier (USER call, unchanged): the oracle's untapper gap; the shared payer's
   DOMINATED payments.

## Questions / notes for the user (none blocking)

- Item 3 is narrowed rather than complete: `cont` phases stay on the executor. This follows the brief's instruction
  to narrow a class that does not converge. Default taken: narrow now and port the executor's reactive policy later
  (item 1 above).
- The fresh `(defer)`-land class suggests the executor may skip a land drop after a fresh tutor / exile-draw plan at
  depth > 0. It needs a repro before anyone calls it a defect.
