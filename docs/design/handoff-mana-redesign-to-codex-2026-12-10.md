# Handoff: mana-payment redesign (prototype A) to Codex, 2026-12-10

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

## The DIRECTION (confirmed by the USER, 2026-12-10)
**A is a completeness layer on top of today's code, not a replacement for it.**
1. **Gate (augment mode, `MTG_MANA_SOLVER_AUGMENT`):** today's checks answer first. A is asked only where they refuse
   a line for mana. A can only ADD lines, and its "no" never overrides today's "yes". Quality was measured as never
   worse on six decks.
2. **Payer (fallback payer, `MTG_MANA_FALLBACK_PAY`):** only when today's payer fails an action that A certified, A's
   payment pays that one action. It is prototyped and not yet measured; see Session 8.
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
2. **Convergence table**: decks clean off -> on, and MISS by class. Group what remains into: (a) A does not model it,
   (b) the payer drops it, (c) ordering, (d) other. This is measurement only: no ledger edit, no accept.
3. **Fallback payer**: its yield (`afb` numbers), play identity, and a containment verdict. If drops caused by an
   earlier mis-tap dominate, report it. Do not build the plan-wide certificate without raising it with the USER first.
4. **Encode the ordering rulings** (A-E). Then re-run the order census (`MTG_RESOURCE_ORDER_SEARCH=1` diagnostic) and
   report the leftovers per case with repros. **Case B's fallback is shown to the USER with examples BEFORE it is
   encoded.**
5. **CPU**: measure the consider cache and the dominance cut, then one pooled ip500, off vs augd. At session 7, augd
   cost +19.7% CPU on Sea, +9.4% on Jumbo, +5.6% on Elves, +2.5% on Niv, +8.2% on EDF and +17.5% on AA. The
   USER's earlier target was "a few percent", which ranks below quality.
6. **A's per-case gaps** from the convergence grouping (a), one contained fix each, each with a regression row.
   Known open groups: R11 (EDF untap choice), R14 (AA set-aside, not root-caused), R2 (churn risk), R1/R1b
   (harness side).
7. Write the **recommendation** for the USER. Cover correctness, the per-fix and rework-share trend, the measured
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
These are the c8 convergence run (driver pid 4131356, DONE marker `$S8/c8/DONE`, started 09:13 UTC, about 2-3 h)
and the chk1/chk2 check chains (progress files `$S8/chk1.progress` and `$S8/chk2.progress`). Their completion
wakes no agent: check them first.
