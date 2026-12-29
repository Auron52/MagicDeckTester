# Handoff: mana redesign, Claude -> Codex (2026-12-28, ~20:00 UTC)

This hands the mana-redesign program to Codex. It is self-contained. Read it in full, then `CLAUDE.md`, before
acting. Earlier context is in `docs/design/handoff-mana-redesign-to-claude-2026-12-23.md` and
`docs/design/line-payer-plan-2026-12-24.md`.

## 0. First actions, in order

1. **Batch 11 is mid-landing, and this session holds the push-queue lease** (section 2). Finish it: wait for the
   validation, read the audit, accept GT, check GT logs, run the reference check, then `land`. The landing is the most
   time-critical item, because the lease blocks every other session.
2. Check which jobs in section 4 are still alive (`ps -eo pid,etime,args | grep -E 'mtg|chain|box_lane'`). Each
   stream's handoff or report file tells you how to continue it.
3. Carry the open USER questions (section 6) into your messages, and repeat them in every closing summary until they are
   answered.

## 1. The goal and the USER's rulings (verbatim; they govern everything)

The goal: one applier, one payer (the line payer, `src/ai/LinePayProbe.{h,cpp}`, now unconditional), and an
independent mana oracle (`src/ai/ManaOracle.cpp`) that never reuses payer code. The USER wants *"almost all of the mana
issues sorted out over the next few weeks"*, then a merge of `phase-1-2-deck-analyzer` to main (the 1v1 control-mode
branch rebases on top). *"It is crucial that the work continue on this"*. *"So, we cannot really afford to stop at all."*
Never go idle: keep streams running, and never pause development for measurement.

**Payer and search**
- "The mana system NEVER adds branches."
- "best way to pay turn with plan X is not something that should add branches."
- "the search informs the mana system."
- "Most cases we want to be solved without any extra search."

**Non-clairvoyant (NC)**
- "We need to make the tricky payment decision before we reveal the new cards."
- "Importantly we cannot look at our actual future first."
- "Even if we are looking at possible futures ahead to do so."
- "we want to take the non-clairvoyant case seriously since initial 1v1 work is already underway on a branch."

**CPU**
- "Remember that we still need to be careful about the non-clairvoyant case... I do expect to pay some cost for this no
  matter what we do and 15% is not totally out of the realm of expectation."
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you
  decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used
  to significantly speed up convergence."
- CPU is minimised, never justified by headroom.

**Rollouts**
- "I think the attack fix could be skipped in the playouts". `MTG_LINE_PAYER_ATTACK_ROLLOUT` defaults OFF.

**Ordering (12-10)**
- "I don't want to search every order."
- The shape is an ideal order plus fallbacks.
- Agreed orders:
  - Wild Growth before Utopia Sprawl, with a usable-host fallback.
  - Land Auras -> untapper -> rest.
  - The untapped host's Aura first.
  - Auras -> lifegain -> Alchemist tap.
  - A rock goes after the land Auras it cannot help pay for.

**Cast-order fallbacks (12-28)**
- "Trying multiple options to find the best is different form branching the search on it. As long as we have a
  preference order encoded I think this is potentially workable. To be clear, we still want to minimize the extra work
  and minimize it if possible, though."
- "These are less of a concern than actual branches from mana payment which we need to avoid. I suppose the idea is that
  we have a priority order for cast positions for specific spells. If we can't make the best one work we try some of the
  other options. This is okay from my perspective except that it must be approved by me as a change to the cast order,
  not randomly searched by the engine. You are free to prototype cast-order changes like, but just not accept them
  without my consent. We do not want to add new orders that do not actually buy anything."
- "The reason these need approval is that they are, at root, cast order changes. Those need to go through the user."
- "Yes, and I mean you can feel free to prototype changes without consulting me. I don't want to be a bottleneck on
  this, but the final step should be to seek an approval, before moving on to other work that is not blocked."

**Accomplished Alchemist, Sprawl vs Wild Growth (12-28)**
- "We potentially need a fallback here because the right order depends on our needs. If we needed a different colour
  than green in our current line then Utopia Sprawl would be better, but usually Wild Growth is better because it makes
  it easier to cast the Utopia Sprawl when we can use the Wild Growth mana"
- "With the Sprawl situation you actually need 2 things: 1. The Sprawl colour is needed 2. We can't or don't want to
  chain them so that the Sprawl lands on an untapped land. It is because there are two requirements that the Wild Growth
  would be the default."
- "But yes, I'm sure there will be cases where we can't afford to do this. Wild Growth first is the better default
  because the G can pay for Utopia Sprawl which is given flexibility in the colour to pick, whereas in the other way
  around the Sprawl may have to choose G or spend G from a dual to play the Wild Growth. But the calculus changes when
  we aren't making the Utopia Sprawl usable this turn."

**Cast-order proposals (12-28)**
- On (a)-(e): "All but d) seem to make sense. What is going on with d)?"
- On (d): "It seems like some of the lines are false positives and 7310040 sounds like a really bad line. Why are we
  not using Song to cast the Unpredictable cyclone and cycling the Curator."

**Ancient Tomb life**
- "Yes, this is not something urgent for goldfishing, but will be relevant when we get to 1v1. So at some point we'll
  need to clean it up."
- 12-28: "I'm okay with making it 1v1 specific potentially but I think we first evaluate if we can make it faster."

**Adoption bar (11-24)**
- Many decks gain at play settings.
- Every slower game must recover at `--depth 8 --budget-ms 0`.
- Only clear clairvoyance is excepted. Check it with `MTG_NC_SEARCH=1`.

**Pacing**
- "Okay, let's re-evaluate more seriously in a few days to a week."

**Standing practice** (all in `CLAUDE.md`)
- Push to the shared branch only via `scripts/push_queue.py`, and batch the changes.
- One big process at a time under `flock /workspaces/MagicDeckTester/build/scratch/line-payer/bigrun.lock`. Small jobs
  go through `bash scripts/box_lane.sh --slots <=2 -- <cmd>`.
- No `timeout`. No `pkill -f` / `pgrep -f`; kill by PID.
- Build only with `./build.sh` (`MTG_PGO=0` for A/B). No PGO build while other agents run.
- Wait ~200 s after a source edit before building: the 9p mount lags.
- Never touch, revert or delete `references/`. Run `python3 scripts/check_references_safe.py` before every landing and
  at session end; it takes ~20 min over 201 worktrees.
- Accept smoke + regression GT with every play change, then run `python3 test/check_gt_logs.py`.
- Watch CI in the background with `gh run watch <id> --interval 60`. Never block on CI.
- Never block on a question. USER-owned decisions (cast order, lossy defaults) are surfaced, never settled by an agent.
- Long runs between 13:30 and 21:00 UTC get a 2-hourly status timer. For Codex, see `CLAUDE.md`, "Codex IDE
  equivalent".
- Run `test/regression.sh` with `bash`.
- `logs/` is gitignored: use `git add -f`.

## 2. Batch 11: validated, ready to land (lease HELD)

- **Worktree:** `/workspaces/MagicDeckTester/.claude/worktrees/attack-pay-cut`.
- **Branch:** `batch11-20261228`, based on `149964dc3` (origin at 18:17Z).
- **Commits:**
  - `35d78279f`: design doc `docs/design/step2-trial-apply-verdicts-parked.md`.
  - `08714d8b6`: oracle reveal points (`MTG_ORACLE_DOM_REVEAL_POINT`). Checker-only; the engine hooks only record
    while the oracle is mid-apply.
  - `f629dfe24`: `RevealLogPause`, so a live cast sink takes the full path (batch = viewer). A correctness fix that may
    move batch play, so it needs GT.
  - `7befce484`: Triple Triad crash fix (`ce06239f3` from `wip/tt-native-crash-20261228`). A dredge/Keranos offer probe
    ends its scratch apply at a native main window only where there is no horizon. It was byte-identical on a sample.
  - This handoff doc. Commit it if it is still uncommitted.
- **Queue identity:** `839667a3a15d:batch11-20261228` (hostname:branch). Run every `push_queue.py` command from that
  worktree, on that branch, so the identity matches.
- **Validation:** `push_queue.py hold -- /workspaces/MagicDeckTester/build/scratch/line-payer/b11-validate.sh` (hold
  PID 2616337), started 18:52Z.
  - Build finished at 19:10Z.
  - Lock taken at 19:29Z; `bash test/regression.sh --both` is running.
  - Status file: `build/scratch/line-payer/b11.status`. Done marker: `b11.DONE`. Log: `b11-both.log`.
  - Exiting `hold` does not release the lease. If the hold dies, keep the lease alive with
    `python3 scripts/push_queue.py heartbeat` (a head silent for 45 min is reaped).
- **RESULT (21:27Z): validation PASSED with nothing to accept.** Smoke 334/334, regression 548/548 ALL PASS;
  both per-game audits report 0 slower, 0 faster, 0 play changed (searched and d0). References: 0 play-drift, 0
  enum-gap; REQUIRE-BEAT 2/2. So steps 1-4 below are moot (no d8 b0 replays, no `--accept`, no GT commit). What
  remains: the reference check (step 5, slow; see section 7), then `land` (step 6), then the CI watch (step 7).
  The `hold` has exited, so **the lease is going silent**: run `python3 scripts/push_queue.py heartbeat` from this
  worktree at once, or it is reaped 45 min after 21:27Z; if it was reaped, `join` again.
- **When it finishes (original plan):**
  1. Read the regression audit in `b11-both.log`, especially the SEARCHED slower list.
  2. Replay each slower game at d8 b0 with one manifest:
     - Each entry is `{deck, profile, "depth": 8, "budget_ms": 0, "ignore_play_profile": true, seed: case_seed + gi,
       game_index: gi}`.
     - Run it as `build/Release/mtg --batch m.json` through the lane.
     - Every slower game must recover, apart from clear clairvoyance (check with `MTG_NC_SEARCH=1`).
  3. Run `bash test/regression.sh --both --accept`, then `python3 test/check_gt_logs.py`.
  4. Commit the GT.
  5. Run `python3 scripts/check_references_safe.py`.
  6. Run `python3 scripts/push_queue.py land`.
  7. Start a background `gh run watch <id> --interval 60` for the shared branch's run. Report the Windows result.
- If validation fails: `push_queue.py requeue`, fix, then wait again. Never debug while holding the lease.

Landed earlier, with CI green:
- Batch 9: `4df8cc9d7`.
- Batch 10: `1c03cf1c4` (`MTG_PAY_REFINE_ATWILL`, oracle `MTG_ORACLE_DOM_REVEAL_FLOAT`, `src/core/UntapCover.h`).

## 3. Streams: state and next step

Each stream lives on its own `wip/*` branch and worktree under `.claude/worktrees/`. Subagents never pushed the shared
branch.

### 3.1 Cast-order rules: approval request pending; follow-up prototypes running
- **Branch:** `wip/cast-order-rules-20261228`; final report at `563bae9fd`.
- **Files:** `.claude/worktrees/cast-order-rules/logs/cast-order-rules/{report.md, report-d.md, cast-order-handoff.md}`.
- **What it is:** `TurnSolver::ApplyManaCastOrderRules`, behind `MTG_CAST_ORDER_RULES` (default ON on the branch):
  - (a) grow the count first;
  - (b) cost reducer first;
  - (c) land-tap amplifier first.
- **The setting under approval:** `MTG_CAST_ORDER_RULES_ONLY_SHORT` (default ON) applies the rules only when the given
  order does not pay. A provider's pinned order trial is respected.
- **Dropped or off:**
  - Rule (e) never fired, so it was dropped.
  - AA Wild Growth first is behind `MTG_AA_WG_FIRST`, with the two-condition Sprawl fallback.
- **Results** (25 decks × 300 games, seed 7340001):

  | comparison | faster | slower | net turns |
  |---|---|---|---|
  | off -> enforced | 8 | 0 | -8 |
  | off -> only-short | 6 | 0 | -6 |

  - Only-short leaves the USER's Stompy and Panglacial lists byte-identical.
  - Only-short costs Panglacial +18% CPU at identical play.
  - Enforced -> only-short gives back 2 games: Elves gi98, through a Visionary-draw order effect; Shades gi227, because
    the only-short check ignores extort payments. Neither recovers at d8 b0.
  - Every census case clears under only-short, with no new flag class.
- **The approval request was sent to the USER; no answer yet** (section 6).
- **Running:** a Claude subagent prototypes three things:
  - item 11, skip a rule when the deck's own list already orders the pair (removes the Panglacial cost);
  - an extort-aware only-short check;
  - Cantrips with `MTG_PAYABLE_ORDER_RITUALS` (family off = Cantrips -19 turns, -24% units over 300 games, while
    Shades, Zombies and Storage Lands need it, +180 turns).
- The worktree has **uncommitted edits** (`HeuristicArm.h`, `ManaPayment.cpp`, `TurnSolver.cpp`), and an `mtg.ab4`
  batch is running (`build/scratch/cast-order-rules/ab4.json`).
- If that agent is gone, continue from the worktree and the handoff. The deliverable is report §13 plus updated §11
  approval items.
- Nothing lands without USER approval.

### 3.2 Hinata gi102 slowdown (Orchard walk cost): running
- **Repro:** manifest `build/scratch/line-payer/h102/m.json` (Hinata, seed 3105, gi102, b30).

  | binary | win | wall |
  |---|---|---|
  | before `25402952e` | T5 | 50 s |
  | origin | T6 | 4,826 s |

- **Root cause:** `25402952e` (the Cantrips integration, hunk from `d66e6f8d8`) widened scry twins to every
  `cast_scry` card, so Hinata's Preordain becomes 5 casts. That widening is CORRECT under the no-greedy rule.
  - The bisect agent proposed `MTG_CAST_SCRY_OPT_IN`, which restores the provider's single in-window pick. **Claude
    rejected it as a greedy pick inside the search window.** Do not revive it.
- **Real defect:** three effects multiply:
  - The Orchard subset walk keeps refusing after the work limit trips (268M visits).
  - The continuation cache wipes itself when full, so lists are re-derived 6-9×.
  - 82% of stored plans are twins.
- **Branch:** `wip/orchard-walk-cost-20261228` at `2f00f5ffd`. Handoff:
  `.claude/worktrees/orchard-walk-cost/logs/orchard-walk-cost/handoff.md`; report `report.md` alongside.
- **Fixes, all default ON:**
  - `MTG_SPSX_SCRY_FOLD`
  - `MTG_ORCHARD_PREP_FOLD` (an exact identity)
  - `MTG_BP_PRICED_STOP_WALK`
  - `MTG_BP_CACHE_KEEP_CURRENT`
  - `MTG_BP_STORE_COMPACT` (`e38ac0694`; revert it if it is not exact)
- **A/B** (85 decks, 2,740 games per arm, seed 88101): every digest identical and no slower game, so the A/B part is
  done.
- **Open:** h102 at the DEFAULT 3.2 GB cache.

  | configuration | wall | win |
  |---|---|---|
  | both folds, 10 GB cache | 529 s | T6 |
  | folds + stop-walk, default cache | 3,200 s | T6 |

  - T5 alone needs about 6.2 GB of distinct lists, which is why compaction is the expected lever.
  - Running when written: c6on (PID 2611438, h102 with the new eviction); chain6 (unit-test build); chain7 (PID 2625587,
    the compaction build, then h102 with compaction on and off); and the exactness batch `ab/exact.json` next.
- **Next steps:**
  1. Finish the default-cache table, the compaction verdict and the unit tests.
  2. Land with GT, since the regression GT holds the slow h102 game.
- **Also open:** `MTG_BP_DERIVE_METER` stays a USER decision; leave it untouched.

### 3.3 PHANTOM census class: started 19:50Z
- **Branch:** `wip/phantom-plans-20261228`, worktree `.claude/worktrees/phantom-plans`. It has only uncommitted edits
  so far; scratch is in `build/scratch/phantom/`.
- **What PHANTOM is:** a plan the search evaluated whose cast the apply drops, because no order or payment realises it.
- **Corpus:** `build/scratch/line-payer/census1227/{light,heavy}-new-flags.jsonl`.
  - Light decks: 6,041. Cyclone 2,967, Worldfire 1,066, Beasts 658, 1-drop Burn 392.
  - Heavy decks: 1,066. Snow 371.
  - Example: Goblins T1, "Cavern of Souls + Lightning Bolt"; Cavern's coloured mana only casts creature spells.
- **Brief:**
  1. Group the flags by mechanism and name the site that admits each.
  2. Fix soundly at that site, or in the oracle if the oracle is wrong.
  3. Measure the census, a play A/B and d8 b0 recovery; run the unit tests.
  4. Write `logs/phantom-plans/report.md` and `handoff.md`.
- Step 2's trial-apply verdicts did not reduce PHANTOM, so the cause is elsewhere.

### 3.4 Odometer payer-supply bound: ready for the next batch

**Codex update, 2026-12-29:** Batch 13 completed the full smoke/regression
validation (334/548 jobs). The single searched slowdown, Niv 2HG gi64 T6→T7
at d5, recovers T6 with an identical off/on digest at d8 budget 0. All other
searched changed games keep their win turns; the one d0 Cantrips improvement
also occurs with the odometer flag off. The reference protocol found zero play
drift and enum gaps. Ground truth was accepted after per-game audit, and all
1,948 GT logs are consistent. See `logs/odometer/report.md` for the audit.
- **Branch:** `wip/odometer-20261228` at `5404d5031`, rebased on `1c03cf1c4`. `logs/odometer/report.md` has
  uncommitted additions; commit them.
- **What it is:** `MTG_ODO_PAYER_SUPPLY` (default ON), a sound bound from the payer's `UntappedManaUpperBound` plus
  per-candidate terms. It also carries:
  - the surge fix (`a44e0edab`, `d37dd277c`);
  - the oracle fresh-hold (`895f9f0fe`; Mirrorwing ENUM-GAP 61 -> 1);
  - the oracle coin-flip worst case (`a7812482c`; touches `SpellEffects.h`).
- **Screen** (51 decks × 40, seed 8700001):
  - Flag off: identical to origin on all 51 digests and units.
  - Flag on: only Beasts' digest moves, with the same average and no slower or faster game.
  - Units: +0.016%.
- **Census:** light ENUM-GAP 145 -> 74, and no new class.
  - The light PHANTOM +16 is one Beasts decision whose added plans really are unpayable: the devotion term credits
    every cast's growth as though all resolved before the tap. It does not affect play.
- **Open defect:** oracle-ON play identity is broken on Coin Flip by `a7812482c`. Oracle-off play is identical, so GT
  is unaffected. The run-to-run variation suggests shared or wall-bounded state leaking from the oracle's copies.
  - A job localising game 8 was running when written: `build/scratch/odometer/ph/g8.sh`, in the lane.
  - Fix it, or land the odometer without `a7812482c`, before relying on the Coin Flip census.
- **Next steps:**
  1. Include it in batch 12 with GT, after resolving or splitting `a7812482c`.
  2. Goblins Skirk Prospector needs demand-driven sac in the payer. It is not a gate defect.
- **Deferred:** `docs/design/odometer-audited-gain-keys.md`, and `odo-dev-timing-prototype.patch`, which was not
  recommended.

### 3.5 Payer life release (Ancient Tomb / pain lands): DONE, USER decision pending
- **Branch:** `wip/payer-life-20261227`, head `5ca55a525`, CI green (52349758846). Report:
  `.claude/worktrees/payer-life/logs/payer-life/report.md` §12.
- **Speed:** no exact speed-up exists. Two pass-0 shortcuts were built, verified exact, found CPU-neutral and deleted.
  perf puts the cost in the held re-applies themselves.
- **CPU** (300 games per deck per arm):

  | deck | CPU cost | play |
  |---|---|---|
  | Selesnya | +24.4% | identical |
  | CMC Burn | +20.1% | identical |
  | Fungus | +18.6% | identical |
  | Melira | +7.6% | 1 game faster |
  | EDF | +4.7% | identical |
  | Elves (noise floor) | -1.6% | identical |

- **Census:** DOMINATED-LIFE 10,411 -> 1,500 (-85.6%), with 0 decisions opened.
- **The USER chooses:** on everywhere, or `MTG_LINE_PAYER_LIFE_1V1_ONLY=1` (identical to off in goldfish). Claude
  recommended 1v1-only. Do not land it until answered.
- **Residual:** Melira has 11 DOMINATED-LIFE decisions, untraced. The life reveal rule closes only 2 flags.

### 3.6 Step 2.0 (trial-apply verdicts in place of walks): PARKED
- See `docs/design/step2-trial-apply-verdicts-parked.md` in batch 11. Code: `wip/step2-walks-20261227` at `a43d201fa`.

### 3.7 Triple Triad crash: fixed (batch 11)
- Residual issues, not fixed (`wip/tt-native-crash-20261228` `logs/tt-native-crash/report.md`):
  - Other scratch probes can still hit a native window under the real apply: Well, damage reflection, end-of-turn
    hold, loam/harvest/ring-bearer, and slot-prefix probes. Their answers depend on the continuation, which is a design
    question.
  - The continuation-list cache is keyed on the board only, so a possible "main preparation stub has no current search
    context" crash exists. It has not been observed.
  - Two Triple Triad games (`tt_a` gi5 seed 7350006, `tt_b` gi13 seed 7350014) run over an hour even on base.
  - Triple Triad's dredge axis comes from its opponent pool and may be pure cost.
  - The rejected first version, `832b0e236`, showed that probe test-applies are not charged to the budget.
- Write these up as a `docs/design/` deferred doc if nobody picks them up.

## 4. Running processes at handoff (~19:55Z)

| PID | what | marker / output |
|---|---|---|
| 2616337 | batch 11 `hold` (validation, regression --both since 19:29Z) | `build/scratch/line-payer/b11.status`, `b11.DONE` |
| 2611438 | h102 with the new eviction (orchard-walk-cost c6on) | see the orchard-walk-cost handoff |
| 2605957 / 2625587 | orchard-walk-cost chain6 (unit-test build) / chain7 (compaction build + h102 on/off) | same |
| 2627618 | cast-order `mtg.ab4` batch (follow-up prototypes) | `build/scratch/cast-order-rules/ab4.*` |
| 2652604 | odometer gi8 localisation (lane) | `build/scratch/odometer/ph/` |
| 2619592 / 2623276 | phantom-plans build + repros (lane) | `build/scratch/phantom/` |

**Update 20:10Z: the USER stopped the Claude session.**
- **The four Claude subagents are stopped:** cast-order follow-ups, orchard-walk-cost, phantom-plans and odometer.
- **Killed with them:** the odometer gi8 job and the phantom-plans repros. The PHANTOM agent had only just started, and
  its worktree holds uncommitted edits (its last step was writing a unit-test file).
- **Still alive at 20:10Z, ownerless; use the results or kill them by PID:**

  | PID | job |
  |---|---|
  | 2611438 | orchard c6on |
  | 2605957 | orchard chain6 |
  | 2625587 | orchard chain7 |
  | 2629331 | orchard lane build |
  | 2627618 / 2627732 | cast-order ab4 batch |
  | 2629716 | cast-order lane job |
  | 2619592 | phantom lane build |

- **The batch 11 validation (`hold` PID 2616337) is still running. Finish that landing first** (section 2).
- **Cast-order follow-up worktree:** the agent was stopped while starting the rules-side edits for item 11 and the
  extort check, so treat its uncommitted diff as partial. Check it against report §13, which is not written yet.

## 5. Census reference (`build/scratch/line-payer/census1227`, origin around batch 9/10)

Light decks, 40 games:

| class | flags |
|---|---|
| PHANTOM | 6,041 |
| DOMINATED-LAND | 4,263 |
| DROP-COVERED | 2,613 |
| CONTINUATION-DIFFERS | 1,639 |
| UNMODELED | 523 |
| ENUM-GAP | 145 |
| DOMINATED-CREATURE | 144 |
| HIDDEN-INFO | 123 |
| DOMINATED-LIFE | 92 |
| ORACLE-GAP | 72 |
| APPLY-DROP-ORDER | 37 |
| APPLY-DROP | 29 |

Heavy decks, 20 games:

| class | flags |
|---|---|
| DOMINATED-LIFE | 10,400 |
| CAPPED-DECISION | 5,281 (Blood Sun 3,600) |
| DOMINATED-LAND | 3,558 |
| DROP-COVERED | 3,531 |
| UNMODELED | 2,715 (EDF 1,369, Galadriel 881) |
| PHANTOM | 1,066 |
| CAPPED | 824 |
| ORACLE-GAP | 254 |
| ENUM-GAP | 147 |

- **Census command:** `MTG_MANA_ORACLE=2 python3 scripts/mana_oracle.py <decks> --games N --seed 7310001 --no-identity
  --bin <bin>`.
- **Compare with:** `build/scratch/line-payer/census1227/cmp.py`.
- **Single decision:** `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=T build/Release/mtg '<deck>' --profile '<prof>' --games 1
  --seed S --game-index G`.

**Suggested next streams once the current ones report:**
1. DOMINATED-LAND: line-level ranking. Top decks: Cyclone, Jumbo, Beasts, Wellwisher, Stompy; Melira and Mill (heavy).
2. CAPPED-DECISION on Blood Sun.
3. UNMODELED on EDF, Galadriel and Creature Giving.
4. The order-decider migration onto the USER-approved priority orders (cast-order inventory, report §10).
5. Deleting the `MTG_LINE_PAYER=0` path.

**Later:**
- the beasts last-payment signal;
- an NC search budget doc;
- the 1v1 attack-offer doc;
- disk cleanup (201 worktrees; `scripts/worktree_audit.py`, only with the USER's go-ahead).

## 6. Open USER questions (repeat until answered)

1. **Cast-order approval** (full request in `cast-order-rules/report.md` §11):
   - (a) grow the count first, (b) reducer first and (c) amplifier first, under ONLY-SHORT. Recommended: approve.
   - Only-short rather than enforced. Recommended: approve.
   - New: skip a rule when the deck's own list already orders the pair (being prototyped).
   - AA Wild Growth first: keep or drop? It bought nothing in 15,000 games or the census.
   - (d) 7310040: the decider credits a filter land converting floating mana (preferred), or turn on the drafted
     Cyclone order `MTG_CYCLONE_CAST_ORDER`?
   - New Elves deck order: Leaf-Crowned Visionary before the other Elf spells (wins back gi98).
   - Proceeding unless the USER objects (modelling fixes, not orders): the Shades extort-aware check, and the 7310002
     fold that refuses a plan whose ritual mana no cast spends.
2. **Life release:** on everywhere, or 1v1-only (`MTG_LINE_PAYER_LIFE_1V1_ONLY`)? Recommended: 1v1-only.
3. **For the USER's information:** Claude rejected `MTG_CAST_SCRY_OPT_IN` (Hinata) as an in-window greedy pick. The
   USER may overrule.

## 7. Task: make the reference check fast and scope it to the primary checkout (USER-approved, 12-28)

`scripts/check_references_safe.py` takes about 20 minutes over the 201 worktrees. Even a primary-only run
(`python3 scripts/check_references_safe.py /workspaces/MagicDeckTester`) was still running after 2 minutes, so the per-file
blob lookup against every origin branch is slow too, not only the worktree count.

The USER, verbatim:
- "This is kind of silly honestly, since I only save references on the primary worktree now?"
- "Overall, though, I just don't want to have to wait for the check before I start Codex."
- On the proposal to speed it up and relax the rule: "That sounds like a good idea to include in the handoff."

Why the narrower scope is safe: the viewer refuses to start anywhere but the primary checkout (`tools/play/refsafe.js`,
CLAUDE.md play-server hard rule 1). So new or re-saved references can only appear in the primary checkout.

Do this:
1. **Speed up the script.** Profile it first; the blob lookup is the likely cost. One option is to build the set of
   blob ids on origin's branches and `references-autosave` once, with a single `git ls-tree -r` / `rev-list --objects`
   pass restricted to `references/`, then test each candidate file's hash against that set.
2. **Default to the primary checkout only.** Keep the all-worktrees scan behind a flag, e.g. `--all`.
3. **Update the rule text** in `CLAUDE.md` (play-server hard rules 2 and 4, and the push-queue landing step), and in
   the script's docstring:
   - Session close and every landing check the PRIMARY checkout.
   - Removing, pruning or recreating a worktree checks THAT worktree (path argument).
   - `--all` is for a deliberate full audit.
4. **Never block a session handover on the check.** It is read-only; run it in the background, and act only if it
   reports a file.
5. Land it with the next batch. Script and docs only, so no GT is needed. Confirm with `push_queue.py closure` whether
   the script is gated.

## 8. Codex continuation (2026-12-29)

- Batch 11 landed as `d3b4193dd`; its Windows build and checks passed.
- The faster primary-only reference check and Orchard walk cost landed as `a11ed8b59`;
  Orchard's Windows run `52408229536` passed. The new scanner checked the primary
  checkout's references with no unprotected files while PHANTOM validation ran.
- Odometer's default-on payer-supply and Coin Flip oracle work landed as
  `65d037567` after batch 13 audit and GT acceptance. Windows run `52421542452`
  passed.
- PHANTOM's rebased Release build and 235,772-game smoke/regression sweep completed.
  All scenarios, the strict viewer reference protocol, and the six corrected-seed
  depth-8 replay checks passed. Its expected GT drift is not accepted yet. A
  preexisting Cantrips d0 T6/T7 batch inconsistency was traced to a temporary
  `AIEngine` leaving `g_searched_play` changed on its worker thread. The PHANTOM
  worktree now carries a scoped restoration fix and a focused test. Its corrected
  binary passed a fresh 12-deck, 2,400-game held-out A/B with a net seven-turn
  gain. The corrected light oracle census removed 1,259 PHANTOM flags (5,425 to
  4,166), with no new class; a three-deck heavy pair was class-identical.
  Hinata has Irencrag Feat and remains outside that pair pending an expensive
  oracle check. A later soundness pass conservatively excluded Gamble random
  discard, graveyard-shuffler and filter-conversion routes from the ritual fold; those guards
  still need a fresh build and census. The full smoke/regression sweep started
  at 04:19 UTC but stopped at its unit-test
  gate before any games. Observed-continuation fixtures depended on the old
  searched-play state leak; the corrected fixtures now pass all 992 regression
  unit cases. The branch left the push queue for the fix, rejoined, and the
  fresh full sweep completed 334 smoke and 548 regression jobs. Scenarios,
  strict viewer references and required beats passed; expected GT drift is
  under per-game audit. Six searched slowdowns recover at depth 8; the new
  Cantrips smoke gi29 recovers at 4× budget and its depth-8 replay is running.
  The corrected non-clairvoyant Worldfire gi166 pair both win T5. No GT has
  been accepted yet. PHANTOM released the push-queue head at 05:58 UTC so the
  waiting `phase-1-2-deck-analyzer` landing can proceed during the replay;
  PHANTOM must rejoin, rebase if needed, and repeat its gate before landing.
  Details and evidence are in
  `logs/phantom-plans/report.md`.
- Cast-order follow-up prototypes are committed default-off at `94ba15bf3`.
  The payoff-keep A/B finished. The corrected-seed depth-8 replay was stopped
  after 1 h 31 m to free the lane for PHANTOM validation; no replay verdict or
  oracle census is available yet. A 40-game Cantrips oracle attempt on the old
  `mtg.ab4` binary aborted on the first game at the native-continuation bug
  fixed by batch 11; its zero-flag header is invalid. Rebase and rebuild before
  retrying. See cast-order commits `9228e610c` and `78b2731b6`.
  The cast-order adoption and payer-life default remain open USER decisions from
  section 6. No default was changed for those pending choices.
