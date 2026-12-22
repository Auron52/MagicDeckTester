# Hand-off: one applier + payer redesign, Claude -> Codex (2026-12-22 ~01:00 UTC)

**Status update, 2026-12-22:** Step 4 and its independent mana-oracle untapper correction are complete on `wip/one-applier-20261221`. The Step 5 evidence is in `logs/one-applier/step5-adoption-report.md`; the user deferred the adoption decision until the next check-in. Here, *adoption* means accepting the one-applier refactor and its measured GT label changes, then landing that source on the shared branch through the push queue. The single-payer A comparison is an experimental study on `wip/one-payer-study-20261222` and is not part of that adoption decision. The original handoff below records the state and instructions at transfer time.

Owner from now: the Codex session. Previous owner: the mana-redesign Claude session (it no longer acts on these runs).
Read CLAUDE.md first. Everything below is on `wip/*` branches. **Never touch the shared branch `phase-1-2-deck-analyzer`,
defaults, profiles, ground truth (`test/regression_gt.txt`, `test/gt_logs`) or `references/`** without the USER's
decision. `wip/*` branches are pushed directly (no push queue). Rebase, never merge.

## 1. What this work is

The redesign started from `docs/design/handoff-mana-redesign-to-claude-2026-12-17.md` (on `wip/mana-proto-a-20261210`).
The USER decided the direction on Dec 21: **ONE applier and ONE payer, with the mana oracle kept separate as an
independent checker.** Before this work, two appliers existed: the search's `TurnSolver::ApplyPlan` / `apply_one`, and
the executor's twin `AIEngine::TakeTurn`. Steps (plan in `logs/mana-proto-a/twin-applier-breakdown/report.md` section 4,
on `wip/mana-proto-a-20261210`):

| step | what | status |
|---|---|---|
| 0 | census of the two appliers | DONE (99.29% of searched phases equal, 0 rules classes) |
| 1 | in-apply logger (`g_apply_logger`, `ApplyLogScope`) | DONE |
| 2 | `MTG_ONE_APPLIER` lever: TakeTurn calls ApplyPlan on the real state | DONE |
| 3 | move every scope onto the applier (reports 1-8) | DONE |
| 4 | delete the executor twin and the transition levers; keep the oracle and `MTG_POST_APPLY_ORACLE` | **IN PROGRESS: your first task** |
| 5 | adoption: GT acceptance, held-out A/B at play settings, landing on the shared branch via the push queue | not started |
| then | the payer: one payer, with the flexibility ranking in section 5 | not started |

Prototype "A" (`wip/mana-proto-a-20261210`, `wip/mana-proto-a-payfix-20261219`) is now comparison-only evidence.

## 2. Branches and key commits

- **`wip/one-applier-20261221`** (worktree `.claude/worktrees/one-applier`), HEAD `e4a312dd1`:
  - step 1 `214031254`..`532603ef5`; step 2 `b7b24caef`..`7800890e0`; step 3 `faade3b94`..`c9978a5ed` (3a-3l);
  - step 4a `c7be777e5`: the d0 breakpoint fix; `MTG_ONE_APPLIER_D0_BP` ON by default under the lever; every remaining
    verdict and empty-plan phase goes to the applier under the lever;
  - step 4b `177dd78d2`: a main phase with no plan does nothing (56 d0 games still differ from r8b; see section 3). 4a applied an empty plan there, which ran a main-2
    cycling chain the executor never makes: 12 searched smoke games were slower, e.g. fluctuator d3 gi8 T3 -> T4.
    **4b is not yet verified.**
  - `e4a312dd1`: `logs/one-applier/step4-handoff.md` and the d0 screen tables.
- **`wip/one-applier-s4-del-20261222`** (`660000692`, local name `s4-del-wip`): the deletion. AIEngine.cpp goes from
  14,665 to 8,763 lines (+105 / -6,484 over 8 files). It builds; the 78,100 d0 screen games are byte-identical to the 4a
  lever-ON reference. It sits on 4a, not 4b; searched configs are not yet checked.
- **`wip/mana-proto-a-20261210`** (worktree `.claude/worktrees/mana-proto-a`): the evidence branch. It holds the running
  record `docs/design/mana-proto-a-checkpoint-2026-12-18.md` (items 19-30 cover this work; item 30 holds the USER's
  answers), `docs/design/mana-proto-a-dec22-recommendation.md` and the twin-applier breakdown.
- **`wip/native-haste-seq-20261220`** `04ceda0c8`: the Elves same-plan haste prototype (section 6, Q1).

Reports: `logs/one-applier/` on the one-applier branch: `census-report.md`, `step1-report.md`, `step2-report.md`,
`step3-report.md`, `step3-report-2.md` .. `step3-report-8.md`, `step3-design-notes.md`, `step4-handoff.md`.

## 3. Your first task: finish step 4

**Late result (`68a567340`): 4b is NOT yet a clean baseline.** With D0_BP off, its d0 screen (`$S/rp/s4ref2-B`)
should match r8b-B, but 56 of the 78,100 d0 games differ: dragonstorm 31, edf 16, keepmana 9. Examples: edf gi807 is
slower (T4 -> T6), and dragonstorm gi846 turns a T8 win into a loss. There are two suspects, not yet traced:
- 4a's other routes: d0 post-combat tails whose verdict was cont or bp now go to the applier. KeepMana uses main-2 tails.
- 4b's do-nothing rule: on an empty main 2 the executor still did end-of-main work, such as EDF's go-off, the trailing
  activations and Grove's drip.

Trace edf d0 gi807 and one keepmana game on `$S/mtg-r8b` against `$S/mtg-s4ref2` (`replogb.sh`, `difflog.py`). Fix this
and check the searched half of the lever-ON smoke **before** rebasing the deletion.

**Follow `logs/one-applier/step4-handoff.md`, "Remaining, in order", steps 1-5.** In short:

1. Verify 4b on the chain below:
   - the d0 screen must equal r8b-B on every digest;
   - searched configs must equal r8b ON on every digest.
   - If searched games move, root-cause it before going on.
2. Cherry-pick the deletion onto 4b. At the end of TakeTurn the conflict resolves to `return false;` for a phase with no
   plan. Wait 200 s (9p clock lag), `./build.sh`, then run `chain-s4.sh s4final ""` (no lever env). It must be
   **byte-identical to s4ref2** on all 311 configs and on the scenarios.
3. Build and run the unit target once with the box free (`./build.sh release -- --target mtg-test`). Tests of the
   deleted executor are expected to break: `test_dragonstorm_ritual_order`, and `test_one_applier_log`, the step-1
   golden test. Update or delete those; the applier's own tests must pass.
4. Payment audit on the final binary with `pa_compare.py`. The bar: **0 applier-introduced findings in unmoved games.**
5. Write `logs/one-applier/step4-report.md` (`git add -f`), push, and check Windows CI once.

The D0_BP decision is made: ON. On the d0 screen of 78,100 games vs GT, D0_BP on scores −405 net turns and +255 net
wins, against −248 / +203 with it off. The USER's standing rule is "d0 barely counts, judge by averages". Snow is still
+28 turns at d0 (a separate site-8 shape, not fixed).

**Out of scope for step 4:** two shared model defects. The opponent's Gemstone Mine counts as "entered this turn" on our
turn, and 0-counter land removal is timed differently. Record them; don't fix them here.

## 4. Running jobs (Codex now owns them)

| job | PID | output / markers | action |
|---|---|---|---|
| `chain-s4b.sh` (started 00:41 UTC): builds 4b into `$S/mtg-s4ref2`, runs scenarios with the payment audit and a lever-ON smoke with the audit; in parallel, a d0 screen with D0_BP=0 | 4039391 | `$S` = `/workspaces/MagicDeckTester/build/scratch/one-applier`; `$S/build-s4ref2.log` (BUILDRC), `$S/chain-s4ref2.done`, `$S/s4ref2-d0.done` | **Do not edit src in the one-applier worktree until `build-s4ref2.log` shows BUILDRC.** Then do step 4 item 1. Waiting on the wrapper PID did not work for the previous agent; wait on the DONE markers. |
| AA 1552515 d8b0 lane replay (prototype-A evidence, low priority) | 2570806 (>36 h) | `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/aa-1552515-d8b0/d8b0.DONE`, `d8b0.out` (`: played=`) | When it lands, record the result as a new item in the evidence checkpoint. AA 1552515 already recovers at d5 b40 (checkpoint item 15). This replay is the d8 b0 confirmation. |

Windows CI (`.github/workflows/build.yml`) on `wip/one-applier-20261221`:
- 3g, 3h, 3i and 3k green;
- 3l `50931307625` and the step-4 handoff run were still pending at hand-off.

Check them with `gh run list --branch wip/one-applier-20261221 --limit 4`. Any `gh run watch` takes `--interval 60`. A red run means pivot and fix it.

## 5. After step 4

### Step 5: adoption

The bar: every moved game census-explained; 0 slower searched games or each one recovering at d8 b0; averages at play
settings.
- GT acceptance of smoke and regression with the one applier.
- A held-out A/B at play settings on the decks that move.
- d8 b0 repros of any slower searched games.
- Regression and overnight coverage of the paths that now go through the applier:
  - observed-native (Coin Flip at d>0; smoke has 0 observed verdicts);
  - `MTG_NC_SEARCH` plans.
- Landing on the shared branch through `scripts/push_queue.py` (CLAUDE.md "PUSH TO THE SHARED BRANCH"), batched.

Follow-up after step 5: helpers called only by unit tests. These are `AIEngine::UseSurplusLandAbilities`,
`PerformDig`, `PerformDigFull`, `LandDrawCensusAfterDig` and `m_bp_resolves`. Delete them with their tests:
`test_cyclone_phase1/3/stage5/remand_chain`, `test_sacdraw_refind`.

### The payer: which one, and the flexibility ranking (USER answer Q2, section 6)

- **Which payer is decided after the applier:** native upgraded, or A's core. It takes a ~3-day experiment with the
  ranking below.
- **The ranking is lexicographic:**
  1. legality;
  2. the current line's demands (hard);
  3. soft demands weighted by expected use, in this order: holds the plan chose (e.g. "hold for Memory Lapse",
     "cast X after the draw"), then hand cards likely to be cast after the breakpoint, then the deck (draw
     likelihood x impact: blue for a cantrip, Hinata's mana).
- **The search chooses intents (which card to hold for, or nothing). It never branches on sources or colours.**
- **The deck tier has a draw-knowledge mode:**
  - clairvoyant search may use the known draws;
  - 1v1 is fully non-clairvoyant (deck-weighted);
  - the viewer is non-clairvoyant (deck-weighted). The USER confirmed: "Yes, that would be fine."
- **What exists today:**
  - The base plans run past the cantrip's breakpoint. Each tail is a hand-based hold that the tap layer reads.
  - The engine re-solves after the draw.
  - The deferred `docs/design/breakpoint-truncation-via-reservation-axis.md` must key its axis by intent, not by sources.

### Payment findings (USER answer Q5)

- **The oracle's untapper gap is an oracle bug: fix it.** There are 3,762 UNPAYABLE findings, mostly jumbo and
  alchemist. `manaoracle::MinimalPayments` does not model "untap a Forest and tap it again" inside one payment: Arbor
  Elf, Voyaging Satyr, and aura-boosted lands (Utopia Sprawl, Wild Growth, Overgrowth). Breakdown in
  `logs/one-applier/step3-report.md` A, finding 1.
  - Verify a sample first: each must be legal and of that class.
  - Fix in `src/ai/ManaOracle.cpp` only. Never reuse payer code: the oracle must stay independent.
  - Add unit tests: an Arbor Elf / Satyr untap; a summoning-sick untapper must not count; a non-Forest target must not
    count.
  - Audit before and after, lever off, on those decks.
  - Check whether the oracle is on any default play path (e.g. `MTG_REAL_PAY_SCRIPT`); if it is, smoke must stay
    byte-identical.
  - Independent of step 4: it can run in the small lane alongside.
- **The 964 DOMINATED findings (needless ritual taps) come from the payer being replaced: leave them.** Re-check them
  on the new payer.

### The 1v1 held-mana interface (Q3: approved, write the document)

**Branches:**
- The 1v1 work is on `feature/control-mode` (plus `wip/duel-*`).
- Its turn search "never holds mana for its own answer" (`docs/design/duel-stack-priority.md` 1.5 on that branch).
- Its next work needs holds: draw-go, Ice-Fang flash, Skred, counters.

**The risk:**
- A duel-side mechanism that chooses sources itself, like `HoldManaSourceForCollapsedMain` in `DecisionProviders.cpp`.
- That would be a third payer, and churn later.

**The proposal: an interface document only, no code.**
- Each hold = {card or cost shape, class (line / planned hold / hand / deck), weight}.
- The search picks the holds; only the payer picks the sources.
- The duel code produces holds and spends what is open in its response windows.

**Rebase note:** control-mode calls `DropCommittedLineForCtrlInject` at window sites in the executor's TakeTurn code,
which step 4 deletes. Its next rebase onto the one applier needs care there.

## 6. The USER's answers to the open questions (Dec 22, verbatim)

**Q1: land the native model fixes?** The fixes:
- Elves same-plan haste `04ceda0c8`, `MTG_SAME_PLAN_HASTE_SEQ`. Held-out Elves −145 over 7,000 games, 0 later; ~+10% CPU
  on Elves and Fungus.
- AccomplishedAlchemist L1 lifegain (not built, ~1 day).
- The MazesEnd Baldur's Gate colour filter.
- Details are in `mana-proto-a-dec22-recommendation.md`.

USER: "Okay, I guess those would be fine to land although only if they help our future implementation. It sounds like
you are saying that they would."

The answer given:
- They survive the one-applier refactor: TurnSolver is the shared search and applier.
- They remove A's main measured advantage, so the payer comparison is not confounded.
- They do NOT shorten the one-applier work.
- The haste prototype needs one rebase onto the one-applier branch.

**Not for immediate implementation.**

**Q2: flexibility in the payer.** USER: "We need to satisfy the demands of the current line first and then keep things as
flexible as we can for after, prioritizing needs of our hand and in the deck. So, for example, if it seems like we will
likely be playing a card from hand after the draw then we should keep mana up for it. On the other hand if there is
nothing relevant to play and are depending on the draw we should try to keep mana that is the most useful on average to
play what we draw. What we are essentially looking for is our best approximation of what humans do. Sometimes they plan
out the whole line ahead of time and figure out how to pay it. (note that this works well with tutors especially where
you know what you are getting) Other times they keep mana up based on what is in their hand, but change the plan if
something better is drawn and lastly they sometimes hold mana up based on what is in the deck hoping to draw either
something relatively common (like keeping up Blue for a cantrip) or something high-impact. (like keeping up the mana for
a Hinata you might draw off a cantrip) In some ways the "hold mana up" idea is something that we end up searching when we
don't truncate the line. It actually makes sense to include that option in some fashion and I think we already do that to
some degree by planning out turns that go beyond the cantrip? In the viewer we just have to choose an option, but in 1v1
you would want to choose based on the best expected value of a particular option. That said, it is important that we
don't search the mana allocation, but just deciding what we want to do with it. So for example, in 1v1 you might choose
to hold up mana for a memory lapse. To some degree it is part of the plan, but may or may not be cast."

Follow-ups:
- "I think it does replan after the cantrip, but I think we also decide on mana allocation based on a longer plan. I may
  be wrong on that, though." (Both are correct.)
- "In clairvoyant play we could technically cheat a bit in the mana holding logic by using only those cards available. I
  have mixed feelings about that idea. In clairvoyant search it would probably be okay. In the viewer it is probably not
  great because it would start doing things with mana allocation that the user couldn't plan for, though maybe that
  isn't the end of the world when we are comparing against a real clairvoyant. In 1v1 it needs to do this fully
  non-clairvoyantly."

**Q3: the 1v1 held-mana interface.** ANSWERED. After the explanation in section 5, USER: "Sure, that is fine." So:
draft the interface document (no code) and agree it with the control-mode session.

**Q4: NivMizzetCombo budget.** USER (final): "Maybe b30? 40 is almost worth it, but it is starting to get costly at that
point." So the target is **b30**. Before changing Niv's shipped budget (a profile / play change), check the 15 slower
b30 games for recoverability at d8 b0. Then land it as a play change: held-out confirmation, smoke and regression GT
accepted, through the push queue, batched with other landings. Earlier USER message: "What is the quality average as a number for each rather than games
faster/slower? In general this is the metric we should be using primarily with faster/slower just informative and of
course the slower games checked for recoverability."

The data: 7,000 held-out games, d5, same games per arm. Source:
`logs/mana-proto-a/bpcomp1057-depth-guard/narrow-slotbound-followup-complete/native_budget/` on the evidence branch.

| budget | avg win turn | avg score (unwon = 9) | win % | CPU vs b20 | cost/game vs Hinata (6,251 ms at b30) |
|---|---:|---:|---:|---:|---:|
| b20 (now) | 4.4853 | 4.4937 | 99.81 | 0 | 1,753 ms = 0.28x |
| b30 | 4.4631 | 4.4716 (−0.022) | 99.81 | +45.7% | ~2,550 ms = 0.41x |
| b40 | 4.4516 | 4.4587 (−0.035) | 99.84 | +80.4% | ~3,160 ms = 0.51x |

The slower games (15 at b30, 20 at b40) have not been checked for recoverability yet.

**Q5: executor payment findings.** USER: "If they are bugs in the oracle we should fix them. I just don't want to spend
time on a mana engine that we are working to replace." The USER then ruled: "No don't start the oracle work. That is
part of the handoff for Codex."

## 7. Standing USER rulings for this work (verbatim)

- Dec 21: "Making the applier and payer the same seems to make sense from where I'm standing as long as we can be
  careful to avoid introducing payment issues of any type while we do so. In that vein, the Oracle should remain separate
  so it can hopefully catch any such issues. Minimizing these issues is one of the potential few advantages to having
  multiple implementations, but it does seem much less important than avoiding churn and we at least have the Oracle as
  a backup."
- "Some parts will be incremental obviously, but the idea is to minimize the work involved and especially ensure don't
  have to churn a whole lot to complete the incremental work."
- "One problem for me is that a full line payer does not replace smart payment on smaller lines. This is especially true
  for the non-clairvoyant player using the viewer and non-clairvoyant 1v1 play which is currently being started in
  another branch."
- "We don't usually had one spell at a time, but with draw spells there are breakpoints."
- "Simplicity is less about lines of code here and more about time to implement primarily..." / "If it doesn't help that
  bar vs the original we should just discard it."
- "We'll have to make a call on the cost at some point, but we need to get something worthwhile if we are going to pay a
  heavy cost..." / "6% is potentially okay if it solves our problem..."
- "5-8 weeks is a extremely long time o implement any refactor, I have no idea how it comes to that."
- "Let's not do nothing either way."
- "only averages should count". Play settings matter most; d0 barely counts.
- d8 b0 non-recoveries are bugs.
- Dec 10: no new incremental mana-fix agents; the redesign comes first.
- The CLAUDE.md hard rules apply: no greedy pick inside the search window (the d0 runner is a permitted greedy site),
  "do nothing" is always an option at every search root, budgets may re-price work but never make a line unfindable,
  and there are no per-colour branches for any-colour mana.

## 8. Operating rules for the Codex session

- **Box.** Run ONE big process at a time (a smoke, a d0 screen, a full build). Small work goes through
  `scripts/box_lane.sh --slots N` (at most 2 slots per job, at most 4 cores total). Check `free -g` first. List lane jobs
  with `ps`; `box_lane.sh status` queues a bogus job.
- **Run hygiene.**
  - No `timeout`; never `pkill -f` / `pgrep -f`.
  - Wait ~200 s after source edits before building (9p clock lag).
  - Scratch goes under `build/scratch/`; summaries go under `logs/` (`git add -f`).
- **Waiters and timers.** Follow the CLAUDE.md "Codex IDE equivalent":
  - a yielded cell with a PID- or marker-based waiter and `notify()`;
  - a timed two-hourly status notification while runs are going;
  - re-arm before any cap.
- **Questions.** Never block on a question: state it with your default, keep working, and repeat open questions in each
  closing summary. USER-owned decisions go to the USER with the data. Q1-Q5 and the viewer default are all answered
  (section 6).
- **Checkpoint.** Keep the running checkpoint up to date. Either add items to
  `docs/design/mana-proto-a-checkpoint-2026-12-18.md` on the evidence branch, or start a new one on the one-applier
  branch and point to it from there.
- **Session close.** Run `python3 scripts/check_references_safe.py`.
