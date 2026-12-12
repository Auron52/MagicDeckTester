# Handoff: mana-payment redesign (prototype A) to Codex, 2026-12-10

Continuation pointer (2026-12-12): read the latest checkpoint at the top of
`logs/mana-proto-a/handoff.md`, report §§90–103 and `mana-resource-coverage.md`.
The completed i79 quality/CPU refresh still has five worse means and +12.8%
CPU; all13 later games retain their results on i83. The funded cycling
experiment gains13 earlier standard wins and10 earlier2HG wins per1,000
fresh games, with none worse in either payer. Two useful original misses at
actuald8/b0 recoverT3. PGO parity652 and the cache-checked census1,126 pass.
Four additional Mirrorwing alternatives have evaluated objective bounds.
Source fb04d473b additionally repairs the demonstrated temporary-power cache
dependency: all4,847 unit cases pass and all652 control results/work remain
exact. The next cost experiment only observes proposed earlier refusals; no
new prune is enabled. That diagnostic now covers all three walk paths:
1,879,430 proposed refusals emit no native plans in680 games, while all678
known controls remain exact. Source1ff78af87 is validated, defaultOFF.
A separate104-game attribution restores the known Gods/Cyclone losses by
changing the forecast-tail flag. Its complete18,000-game population check
finds other losses, including CycloneT8→unwon in both fresh formats; no
generic forecast-policy repair is established. The guarded nonbinding-bound
shortcut preserves972 control games and all4,847 unit cases. It removes4.0%
of model builds in those controls, but a small CPU screen is aggregate-flat.
Print-only P16/P17 traces demonstrate charged enumeration contributing to
specific pass failures. The defaultOFF no-plan price prototype51b388fd5
preserves680 baseline games and24 explicit unlimited jobs exactly, restores
eight of13 selected normal losses, and passes all4,847 unit cases. A selected
112-game CPU screen is1.008; full PGO quality/cost remain open. No callbacks
or legal choices are pruned. Source98179ab7a separately defers unused
candidate-payload resets, preserving1,556 controls and4,848 unit cases.
Its selected CPU result is small (0.994overall); canonical PGO648 and
compiler/combined-flags parity649 remain pending before broader measurements.
The private prototype remains unadopted.
The original handoff below is historical. Validated i73 global-source and
capacity work is measured in the completed 142,000-game run: eight better
main-deck means, 56 ties, five worse means, and +12.2% thread CPU. Thirteen of
14 later games recovered at shipped-depth/b0 and d8/b0 in that run;
EDF1060398's remaining T6 versus old T5 is now fixed by i79. A missing selected
rad-entry mode caused search/execution disagreement. All six A contexts now
win T5; the prior 176-game control is exact and all 4,842 unit cases pass.
Matched counterfactuals still favor holding Cloud/Drake in this position,
without a general dominance claim or provider prune. Refreshed PGO measurement
is pending. AA/EDF holding independently improves both means.
Offline i74 life-prefix refinement passes
all 4,838 unit cases and exact 168-game live control; it has no live caller. I75 additionally corrects effective activation fees
for Island replacements and suppressed City triggers, with full unit and exact
168-game control passing.
I77 removes the repeated flashback definition copy with exact pricing: all
4,840 unit cases pass and all 176 control games retain exact play/work,
including the useful d8/b0 witnesses. One balanced Release Gods screen saves
29.6% thread CPU; all-deck PGO savings have not been measured.
I78 adds guarded live life-certificate repair with full strict/both-SAFE
proofs and no repaired model-memo entries. All 4,841 unit cases pass and all
176 control games keep exact play/work. The separate optional Staff internal
payment remains unresolved; no new full-game or clean-deck recovery is claimed.
I79 PGO passes all188 compiler-parity games and the refreshed66-deck census
retains every prior raw class count. Whole553's142,000-game controlled refresh
is running. Separately, a complete Fluctuator T3 cycling-fuel line is missed by
both original/A at actuald8/b0. A small ordering experiment recovers it with no
new branches and gains two wins without losses on100 fresh games; its proper
integration gates and larger comparison are pending. Report89 / `fluct566.json`.
The user clarified that alternative payments are ordinary payment solving;
the concern about extra search refers to additional strategic lines. Full
recoverability, per-deck quality and CPU remain open; no adoption.

You are taking over the mana-payment redesign from a Claude session. This file gives the direction and the
rules. The detailed engineering state is in the files listed under "Read next".

## Where to work
- Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a`
- Branch: `wip/mana-proto-a-20261210` (HEAD `faa8e23ce` at handoff, pushed)
- Push only this branch, and push it directly; it is not shared. Never push `phase-1-2-deck-analyzer`. Adopting
  this work is the USER's decision, made after a held-out A/B.
- Binaries and scratch go under `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/`. Summaries go under
  `logs/mana-proto-a/`.

## Read next (targeted ranges, never whole)
1. `logs/mana-proto-a/handoff.md`. The **Session 8** section at the top is the exact engineering state: running
   jobs, pending checks, binaries, and remaining work in order. Every USER ruling is in it verbatim (the Session 6
   section and the bottom).
2. `logs/mana-proto-a/ordering-rulings.md`. These are the USER's rulings on ordering cases A-E (verbatim), with an
   implementation outline.
3. `docs/design/mana-proto-a-report.md`. Read §8 for the first in-play measurement (A as gatekeeper: quality loss on 3
   decks), §9 for augment mode, the per-fix regression table, the extra-search table and the ordering census, and §10
   when written.
4. `docs/design/unified-mana-payment-solver.md`, the design doc. Read §5 for the options and §6.6 for the harness
   interface.
5. The repo `CLAUDE.md`. Its hard rules all apply to you. Its "Codex IDE equivalent" paragraph covers waiting on
   long runs.

## Why this exists
The incremental route ran for 1.5+ months and did not converge. It patched about 15 separate payability
approximations that must all agree. Only 28 of 69 decks are clean on the mana completeness oracle
(`scripts/mana_oracle.py`, `scripts/mana_clean.py`, ledger `test/mana_clean.json`), and each defect was a
disagreement between two approximations. The USER then made the redesign the priority:
*"I think we absolutely need to priortize any redesign options that seem promising and don't have to make
significant negative concessions even expecting some performance losses."*

Two options were prototyped:
- **D (engine-replay line search)**: correct, but far too slow to be the check, so it was rejected.
- **A (one exact resource-time solver)**: chosen.

## The three GOALS (USER, 2026-12-10, verbatim)
*"The three goals are maintaining the overall quality average, adding recoverablility of missing lines and mitigating
any major CPU increase. It seems like the first might be a struggle to maintain, but I would like us to least keep it
even. The second helps decide when the work is finished (via analyzer cases) so the only major concern is that we make
good progress using this design and the third will probably also require work."*
- Quality: the per-deck average must stay at least even with today's.
- Recoverability: missing lines become findable and payable. The analyzer/oracle cases (the mana_clean ledger) decide
  when the work is DONE. Steady progress on that measure is the main thing.
- CPU: mitigate any major increase. It ranks below quality.

## The DIRECTION (confirmed by the USER, 2026-12-10)
**A is a completeness layer on top of today's code, not a replacement for it.**
1. **Gate (augment mode, `MTG_MANA_SOLVER_AUGMENT`):** today's checks answer first. A is asked only where they refuse
   a line for mana. A can only ADD lines, and its "no" never overrides today's "yes". Quality was measured as never
   worse on six decks.
2. **Payer side: OPEN, raised with the USER.** The per-cast fallback payer (`MTG_MANA_FALLBACK_PAY`) was measured in
   session 8 (chk1). It realised **0** of the lines A admitted that the engine then dropped. Every drop comes from an
   EARLIER payment choice, so the failing cast really is unpayable on the board the engine left. A's whole-line
   payment replays most of them: AA 26 of 55, EDF 416 of 448, Niv 65 of 69, Sea 55 of 55. Delete the per-cast
   fallback (`MTG_MANA_FALLBACK_PAY`); the handoff's §10 recommends this.
   Recovering these lines needs **plan-level payment with A's certificate**. Two shapes are proposed:
   (i) a line only A admitted is paid from its start with A's certificate;
   (ii) a line today's checks admitted but the payer drops is rolled back to the plan start and re-paid with A's
   certificate.
   The earlier "Stage 2 is not contained" verdict (report §8) assumed the gate's certificate is reused. Instead,
   re-ask A for the FINAL plan at apply time: that answers "variants are added after the gate", and a breakpoint
   gets the certificate of the plan prefix.
   **Scope it first:** hook sites in both the search's apply and the executor, how the two stay consistent, and
   the cost. Write that up for the USER. Then prototype it behind a default-off lever (it is payment execution, not
   extra search).
3. **Stop tuning the old approximations.** New mana cases go into A, one contained fix per case, each with its own
   per-fix regression row. The parked incremental branches are closed, not merged: `wip/sea-enumgap-20261209`,
   `wip/sea-walk-sound-20261209`, `wip/sea-oracle-leak-20261209`. Leave them in place; do not delete them.
4. **No cast-order search, ever.** Use the enforced IDEAL order from `ordering-rulings.md`. A fallback order runs only
   when the ideal order fails to pay AND its stated condition holds.
5. **Quality before CPU.** USER: *"I think I would rather cost CPU than quality, though. I'm gearing up to expect
   some CPU cost, but quality hurts when this should be a more correct solution."*
   - Cut CPU where you can, but never with a cut that costs quality.
   - Report CPU as a discussion item, never as a gate.
   - Every cut must be exact: identical verdicts and play.

USER rulings that shape the work (verbatim):
- On search: *"With the extra search I think it could be okay under some circumstances, but I would want to review
  them because we want to keep this to a minimum. Most cases we want to be solved without any extra search."*
- On costly additions: *"Naturally, you may also find a specific addition adds a lot of cost. In that case, you would
  want to look for an alternative anyway."*
- On searching costs: *"It might be best to avoid making the costs searched as much as possible. Technically we
  shouldn't need them to be searched in most situations, it is more 'find additional payable lines'."* And:
  *"(part of the issue with them being searched is that the budget kicks in and quality degrades, in addition to the
  CPU hit)"*.
- On churn: *"the biggest concern is that we struggle to support the new case without breaking something else. ...
  reworking code for other decks is expected at times, we just need to be careful that this doesn't start dominating
  our implementation."* Keep the per-fix table's running rework share. So far it is 0 of 9+ fixes.

## Priorities, in order
1. **Read the pending checks (chk1, chk2) and the convergence run (c8)**. The how-to is in Session 8. If a check is
   non-IDENTICAL, or `kcx`/`pfu`/`domx` is above 0, fix or drop that lever first.
2. **FIRST, find out why augment barely moves ENUM-GAP. This decides whether goal 2 is on track.** The partial c8
   numbers (attempt 0, the finished jobs only) give ENUM-GAP 1,144 with augment off and 1,151 with augd. APPLY-DROP
   is 898 off and 1,203 augd, and decks clean are 14 off and 14 augd. Trace one augd ENUM-GAP with
   `MTG_RESOURCE_TRACE` to tell which of two causes it is:
   - (i) the oracle's menu enumeration never asks augment, a harness/wiring gap: fix the wiring;
   - (ii) A refuses those lines (for example Goblins' sacrifice-for-mana): per-case modelling in A.
   If it is (i), re-measure before anything else. Either way, report the split to the USER early: it is the main
   evidence for the design.
3. **Convergence table**: decks clean off -> on, and MISS by class. Group what remains into: (a) A does not model it,
   (b) the payer drops it, (c) ordering, (d) other. This is measurement only: no ledger edit, no accept.
4. **Plan-level certificate payment**: the scoping write-up first, then a prototype behind a lever (direction item
   2). Measure it as the share of APPLY-DROP lines realised, plus play identity and quality on the held-out A/B.
5. **Encode the ordering rulings** (A-E). Then re-run the order census (`MTG_RESOURCE_ORDER_SEARCH=1` diagnostic) and
   report the leftovers per case with repros. **Case B's fallback is shown to the USER with examples BEFORE it is
   encoded.**
6. **CPU**: measure the consider cache and the dominance cut, then one pooled ip500, off vs augd. At session 7, augd
   cost +19.7% CPU on Sea, +9.4% on Jumbo, +5.6% on Elves, +2.5% on Niv, +8.2% on EDF and +17.5% on AA. The
   USER's earlier target was "a few percent", which ranks below quality.
7. **A's per-case gaps** from the convergence grouping (a), one contained fix each, each with a regression row.
   Known open groups: R11 (EDF untap choice), R14 (AA set-aside, not root-caused), R2 (churn risk), R1/R1b
   (harness side).
8. Write the **recommendation** for the USER. Cover correctness, the per-fix and rework-share trend, the measured
   CPU, the remaining gaps and the adoption plan. List every place A branches (any extra search) for the USER's
   review.

## How to measure (do not invent new harnesses)
- **Shadow corpus**: `scripts/mana_shadow.py`, corpus `test/mana_spike_corpus.json` (game indices 900000+). Check
  `records:` for UNALIGNED before trusting break counts; the site arm is not byte-stable between binaries.
- **In play**: `scripts/mana_inplay.py` (arms `off`, `on`, `aug`, `augd`, `augfb`; `--audit`). Use held-out game
  indices 950000+, ONE pooled `mtg --batch`, `MTG_PGO=0` on both arms, and `nproc` workers. Check that the heartbeat
  is near full.
- **Convergence**: `$S8/conv.py`, where `S8=/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8`. A copy is in
  `logs/mana-proto-a/conv8/`.
- **Play identity with every lever off** must stay byte-identical to the previous HEAD. Check it on 96 games across
  the six decks.

## Hard rules (from CLAUDE.md; the ones that bite here)
- Build only with `./build.sh`, never raw cmake. Build the unit target with `./build.sh release -- --target mtg-test`.
  It has not been built since session 7: build it and fix any test broken by the order-search removal. A test
  expecting a reorder that the engine rule does not make becomes an ordering case.
- No `timeout` wrappers. Wait on a PID (`kill -0 <pid>`) or a DONE marker, never `pgrep -f` or `pkill -f`.
- Run ONE big engine process at a time. Small checks go through `scripts/box_lane.sh` (at most 2 slots).
- Never touch, revert or delete anything under `references/`.
- No GT accepts, no tier runs and no ledger edits on this branch. Every lever stays default OFF in play.
- After each push, check Windows CI on this branch (`gh run list --branch wip/mana-proto-a-20261210`;
  `gh run watch <id> --interval 60 --exit-status`). Capture gh's own exit code. The branch was red since session 4
  on an MSVC error. The fix (`a91a2fff7`) had not been verified green at handoff. If CI is red, fix it first.
- Never block on a question: state it, take the default, keep going. A USER-owned decision (adoption, a new search
  site, case B's fallback) is surfaced, never settled by you.
- Before ending a session, run `python3 scripts/check_references_safe.py`. Update `logs/mana-proto-a/handoff.md`
  with a new Session section.

## Jobs running at handoff (all killable, owned by this work)
These are the c8 convergence run (attempt 0 was killed at the 40 GB memory cap at 10:14 UTC; the resume, attempt 1, has driver pid 7504, runs 20 threads deck-interleaved and has DONE marker `$S8/c8/DONE`; if it dies again: `conv.py resume c8 --bin <mtg-h0> --threads 12`)
and the chk2 check chain (progress file `$S8/chk2.progress`; chk1 is DONE, see the handoff, `3b1836ea0`). Their completion
wakes no agent: check them first.

## Late results (2026-12-10, after the handoff was first written)
- **The subset-dominance cut (`MTG_AUGMENT_DOMINANCE`) is UNSOUND.** chk2 counted `domx=5`: 5 refusals that the full
  route would have paid, all in AA gi 4, T5, at the gate. Run with `MTG_AUGMENT_DOMINANCE=0` until it is fixed. Its
  "pure consumer" test needs tightening: a life-gain spell feeding a board Alchemist and a cost reducer are the
  suspects. The consider-board cache, the key check and the prefilter check are all clean (0). Lever-off play is
  IDENTICAL.
- **The convergence run is not finished.** On the 43 of 69 decks finished on both arms:
  - ENUM-GAP 1,162 off vs 1,169 augd;
  - APPLY-DROP 1,140 off vs 1,445 augd;
  - decks clean 23 off vs 23 augd.
  Full table in Session 8 of `logs/mana-proto-a/handoff.md`. The coordinator relaunched the rest detached at about
  13:05 UTC: `conv.py resume c8 --bin $S8/mtg-h0 --threads 20`, driver pid 197042, log `$S8/c8/driver2.log`.
  Attempts 0 and 1 died (the RSS cap, then an unexplained silent death, probably a kill of the parent shell).
  `conv.py tally c8` / `sigs c8` combine every attempt.
- **14:50 UTC: the coordinator STOPPED that relaunch** (attempt 2). After 1 h 50 min it had finished 41 of 1,398
  remaining jobs. Oracle games on the remaining decks take 7 to 80 minutes each: EDF gi 5004 ran for 4,838 s, and an
  AA game was still running at 1.8 h. Batch RSS reached 26 GB, with 11 GB available. Finishing would have taken
  around 12 h, and its augd arm may be obsolete once the ENUM-GAP diagnosis lands.
  **For Codex:** re-measure convergence AFTER the diagnosis (and any wiring fix). Use a smaller per-deck game count
  on the oracle-heavy decks (EDF, AA, Niv, Snow, Storage Lands, Landfall), and treat the slow EDF/AA oracle games as a
  cost lead of their own: `run.2.err` has `SLOW-GAME` repro lines. The 43-deck table above stands.
