# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Purpose

MagicDeckTester simulates Magic: The Gathering games to compare card and deck performance. The goal is to let users build or modify decks and run simulated games to evaluate how different card choices affect outcomes.

## Building — ALWAYS use `./build.sh` (never raw `cmake`)

Build with the repo-root script, which produces an **optimized** binary every time:

```
./build.sh                 # Release (-O3)  -> build/Release          (DEFAULT; use this for almost everything)
./build.sh relwithdebinfo  # -O2 + symbols  -> build/RelWithDebInfo   (debugging a crash with a faithful stack)
./build.sh profile         # -O3 + symbols  -> build/Profile          (faithful profiling: Release codegen + symbols)
./build.sh pgo             # -O3 + PGO+LTO  -> build/PGO              (~1.3x faster, byte-identical; Linux only)
```

An ordinary `./build.sh` builds `mtg` and `mtg-analyze`, not the 377-source unit
executable. Build it explicitly when needed with
`./build.sh release -- --target mtg-test` (or `build.cmd release -- --target mtg-test`
on Windows). `test/regression.sh` builds and runs the six-source `mtg-regression-test`
target in regression mode; overnight builds and runs the full `mtg-test` target (a `--deck=` overnight run builds only `mtg-regression-test`).
Smoke does not compile unit tests. Never run a pre-existing `mtg-test` binary as
evidence for current source without first building its target.

**PGO+LTO is the engine for every LONG run** (user, 2026-10-08: *"we should be using PGO+LTO for
everything except maybe quick development cycles. It would also be good for screening changes."*).
`./build.sh pgo` trains on the whole regression suite in one pooled batch (~10-15 min) and stamps
`build/PGO/SRC_TREE` with `HEAD:src`. Its games are byte-identical to Release (no `-ffast-math`, no
`-march`), so ground truth does not care which one ran. **You rarely call it yourself:** the binary is
chosen in ONE place, `test/lib/harness.sh` (`harness_bin`; `scripts/engine_bin.py` for Python). It uses
`build/PGO` whenever the stamp matches `HEAD:src` with a clean `src/`, and otherwise `build/Release`, so
a development cycle (dirty or freshly committed src) never waits on a PGO build. The long runners --
`mullgen.sh`, `valueleaf.sh`, `deck_compare.py`, the overnight tier -- call `harness_pgo_ensure` first
and build it when stale. `MTG_PGO=0` pins Release; **set it on BOTH arms of any wall-clock
comparison**, since PGO against Release measures the compiler, not the change.

**Do NOT run `cmake` directly.** A bare `cmake -S . -B build/Release` leaves `CMAKE_BUILD_TYPE`
empty, which compiles with **no optimization (`-O0`) — a silent ~10x slowdown** (it once turned a
~2h Hinata gen chunk into ~26h). `build.sh` sets an explicit build type per mode, each in its own
directory, so an unoptimized binary cannot happen by accident. A CMake guard also defaults an unset
build type to Release as a backstop. There is deliberately **no Debug (`-O0`) mode** — if one is ever
needed it must be a separate, deliberate route (`cmake -DCMAKE_BUILD_TYPE=Debug -B build/Debug`), never
the default. `scripts/analyze_deck.py` rebuilds via the same multi-config `build/` tree (always
optimized); the regression harness expects a pre-built binary at `build/Release/mtg` — build it with
`./build.sh` first.

## Long-running agent work

A shell job finishing does not, by itself, resume an agent conversation. When a
requested workflow has dependent stages (for example, generate a mulligan table,
validate and commit it, then generate a value leaf), keep the agent turn active,
watch the job to completion, and carry out the remaining stages. If the agent
cannot stay active, arrange and verify an explicit continuation in the same
conversation when a scheduling tool is available. Otherwise tell the user
plainly that completion will not wake the agent, where to check the job, and
which work remains. Starting a background command is not completion of its
dependent workflow.

**Codex IDE equivalent:** Claude Code's `run_in_background` and `CronCreate` tools
are not necessarily available to Codex. Check the actual Codex tool list. When
`functions.exec` supports `yield_control()` and `notify()`, keep a yielded cell
alive while it awaits a PID-based shell waiter (`kill -0 <captured-pid>`; never
`pgrep -f`). `notify()` on completion wakes the *active* Codex turn; use a timed
notification for the two-hour status check. Verify that the yielded cell is
still running. Do not treat a finalized turn or a detached shell process as a
verified same-conversation wakeup. A durable follow-up after the turn ends needs
a session automation tool exposed by the Codex host.

## CPU concurrency

**Use the maximum concurrency the machine supports by default** (USER,
2026-10-31). Respect the available CPU affinity and machine limits; do not reserve
cores or carry forward an arbitrary smaller worker cap. Read the count from the machine
you are on (`nproc`, which honours the affinity); never take it from a doc or a previous run.
The project runs on several machines with different core counts, so no doc states one (USER
2026-11-13: *"any one number is going to be wrong somewhere"*). Smaller counts are for rare, explicit purposes such as debugging
memory behavior, verifying thread invariance, or investigating a race. Record the
reason and actual worker count for those exceptions. A question about CPU use is
not permission to cancel an existing run; fixed worker settings change on the next
launch unless the user requests a restart.
On RAM-limited machines, cap concurrent **build** jobs when compilation risks OOM;
simulation runs are less memory intensive and should still use all available cores
unless a measured run needs a memory cap (USER 2026-12-12).

**One big run at a time, plus a small-job lane (USER 2026-11-04 / 2026-11-20).** `MTG_RSS_CAP_GB` is per
process, so several big engine processes at once have no memory protection (2026-11-04: six at once took the
container down). Run ONE big process at a time (a gate, tier, A/B or full-core build; serialise on a lock).
Beside it, small work (a few single games, a d8 b0 replay, a unit-test run, a worktree build) may use up to
4 cores through `scripts/box_lane.sh --slots N [--cap-gb G] -- <cmd>`: per-slot memory cap, admitted only
when the memory is free, **at most 2 slots per job** (a 3- or 4-slot job at the head of the arrival-order queue
blocked the whole lane for hours on 2026-11-22). The USER: *"I wouldn't try 2 32-core processes, but your suggestion makes sense."*
**Fill mode takes the tail (USER 2027-01-01: *"That's a good idea if we can do it as well."*).** A big pooled batch may
run beside the big run through `scripts/box_fill.sh [--cap-gb G] [--reserve-gb R] -- <mtg --batch ... --threads N>`: nice 19,
one at a time, and before every game each worker checks that the machine has an idle core and free memory. Its timings mean
nothing, and a game in flight is never stopped, so do not fill with games that run for hours. Wrap a timing measurement in
`scripts/quiet_box.sh -- <cmd>`, which holds the filler off.
**Do not leave the box underused.** Start the next big process when the current one is stuck in a long tail
or is only waiting on long-running d8 b0 results (*"We should avoid getting stuck in a way that poorly uses
the CPU if possible."*), checking memory (`free -g`) first.

## Repository Conventions

- **THE PLAY SERVER MUST NEVER, EVER RUN FROM A TEMPORARY FOLDER (user directive, 2026-10-05).**
  The viewer (`play.sh` / `play.cmd` / `tools/play/server.js`) saves the user's hand-played
  reference games into **its own checkout's** `references/` (`ROOT` = the tree the server was
  started from). Start it from `/tmp`, a scratch worktree, a build sandbox, or any directory that
  can be wiped, and every game the user saves lands there and **dies with it**.
  * **What it cost:** on 2026-09-28 an agent started the viewer from a scratch worktree at
    `/tmp/pd-wt`. The user then played and saved reference games (Angels, WhiteKnights,
    SelesnyaLifegain, Snow) through it for a week. On 2026-10-05 the container was recreated,
    `/tmp` was emptied, and **every reference saved since the last commit was destroyed** —
    unrecoverable, hand-played user work. The user: *"one of the stupidest errors I have seen
    from agents."*
  * **The rule:** run the viewer ONLY from a **persistent, up-to-date checkout** — never under
    `/tmp`, `/var/tmp`, `$TMPDIR`, or any `git worktree` an agent created for scratch work. If
    unsure whether a directory is persistent, it is not: use one that is.
  * **It is GATED:** `tools/play/server.js` refuses to start when its root resolves inside a
    temporary directory. Do NOT add a bypass, and do not work around it by copying the server
    elsewhere.
  * **Commit references promptly.** Whenever an agent sees new or modified files under
    `references/` in the viewer's tree, commit them (and push) at once — an uncommitted
    reference has exactly one copy.
  * Before restarting or killing a viewer, check its tree for uncommitted references and commit
    them first.
  * **HARD RULES added 2026-10-06 (the user asked for "a lot of hard rules to prevent this under
    any situation"). Every one is mandatory; none has a bypass.**
    1. **The viewer runs ONLY from the PRIMARY checkout** (`/workspaces/MagicDeckTester` here) —
       never a linked worktree, never a clone made for scratch work. GATED: `server.js` exits 2
       when its root is a temp dir OR a linked `git worktree` (`tools/play/refsafe.js`). To run
       new viewer code, land it on the branch and fast-forward the primary checkout
       (`git -C /workspaces/MagicDeckTester pull --rebase`), then restart there.
    2. **Before removing, pruning, resetting or recreating ANY worktree or clone, run
       `python3 scripts/check_references_safe.py <path>`** on THAT checkout and commit + push every
       file it lists. Use `--all` only for a deliberate full audit. Remove worktrees with
       **`scripts/safe_worktree_remove.sh <path>`**, never a bare
       `git worktree remove` / `rm -rf` (`worktree_audit.py --prune-stale` runs the same scan).
    3. **Commit AND push a new reference the moment it appears** — or confirm it is already on
       `origin/references-autosave` (the scanner checks exactly that). A local commit alone is
       not enough: a container rebuild takes the unpushed branch with it.
    3b. **NEVER delete, move or "clean up" a reference file — not even after committing it
       somewhere else.** Commit references IN THE TREE WHERE THEY ARE (the primary checkout, where
       the viewer writes them); if you must commit from another tree, COPY the file there and leave
       the original in place. 2026-10-06: an agent committed the user's freshly saved Bruna /
       CritterLifegain references from its own tree, pushed them, and the originals vanished from
       the primary checkout — one of them existed only on the autosave branch until restored.
    4. **Session-close checklist item:** run `python3 scripts/check_references_safe.py` on the
       PRIMARY checkout. It is read-only, so start it in the background while continuing other
       work; do not hold a session handover just to wait for it. If it reports an unprotected
       reference, commit and push that file promptly.
    5. **What the viewer does by itself** (defence in depth, not a substitute for 1-4): each save
       copies the file to `$MDT_REFERENCE_BACKUP_DIR` (default `~/.mdt-reference-backups/<repo>/`,
       never overwritten — **in the devcontainer `~` is the container's throwaway overlay, so start
       the viewer with `MDT_REFERENCE_BACKUP_DIR=/home/vscode/.claude/mdt-reference-backups`, a
       persistent docker volume**; only `/workspaces/MagicDeckTester` and the `~/.claude`, `~/.config/gh`
       and `build/` volumes survive a container rebuild — check `findmnt` before trusting any path), commits it to the `references-autosave` branch with git plumbing (your
       working tree, index and branch are untouched) and pushes that branch; at startup it does
       the same for any untracked/modified reference. A failure shows as a RED banner in the GUI
       — treat one as an emergency: commit and push the file by hand. NOTE: in the devcontainer
       `~` is on the ephemeral overlay, so the local backup does not survive a rebuild; the push
       is the copy that does.

- **NO GREEDY PICK INSIDE THE SEARCH WINDOW — the ENGINE is heuristic-free (user hard rule,
  2026-09-30).** The user's words: *"We need to make sure all of them are purged"*, *"I don't care
  whether it is main 1 or 2"*, *"the code that calls that way should be deleted"*, *"Only heuristics
  in the provider are allowed to interfere with the search and there just to prune options."*
  * **Where heuristics may live:** in a `DecisionProvider`, and only to RESTRICT or ORDER options (a
    tested one-option prune such as a fetch target is fine). The engine (TurnSolver, AIEngine,
    SpellEffects, ManaPayment) makes no heuristic choice at any node with search depth remaining.
  * **The only permitted greedy:** the playout policy BEYOND the horizon (remaining depth <= 0), the
    depth-0 runner, and the standing attack / mana-payment exemptions.
  * **Delete, don't lever.** A default-off flag that gates a missing searched capability is the same
    defect. A host that takes a provider's top candidate out of several because it did not branch is
    a greedy pick.
  * **It is gated.** `TurnSolver::Solve()` requires a `GreedyPermit` naming a site from a closed enum
    (`HorizonLeaf`, `D0Runner`); the constructor ABORTS if remaining depth > 0, in every build. Do not
    add a site or a "diagnostic" exemption without the user.
  * **What it has cost when it slipped:** a month of "audit clean" readings missed a live in-window
    greedy (the instrument never counted the playout's main 2). Full history, the step log and every
    worse case: `docs/design/no-greedy-in-search-window.md`, `docs/design/no-greedy-worse-cases.md`.
  * **The adoption bar for a change here:** every slower game must recover at `--depth 8
    --budget-ms 0`, and every DECK's aggregate must be net <= 0 vs the committed tree on a large
    held-out sample (*"+1 is not neutral. 0 is neutral."*; the goal is *"overall better"*, not better
    on the regression seeds).

- **DO NOT BRANCH THE GAME SEARCH ON MANA ALLOCATION (USER 2026-12-16).**
  "In general, my rule is that we should not be branching on mana. Handling any
  complexity this brings is the mana solver's job." Tapping Forbidden Orchard
  before a spell changes Spirit timing, not the plan's mana allocation method.
  Assign its mana against the selected plays and available sources through the
  mana solver. Preserve scarce colours across breakpoints when necessary (for
  example, Soulfire Eruption while holding blue for Reality Spasm); do not add
  game-search branches for those colours.

- **AGENT FAN-OUT IS EXPECTED — do NOT stop to ask before it (user directive, 2026-08-26).**
  Where a skill in this repo says to fan work out across subagents — the analyze-deck Stage 5d
  claude-play sweep, the Stage 2 per-card research fan-out, the Stage 5 verification verdicts —
  **just do it.** The user's words: *"I don't want agents stopping before doing the fan-out."*
  Pausing to request permission, or quietly downgrading a prescribed fan-out to serial work, is
  the failure mode this rule exists to prevent: it strands a mandated verification step
  (`verify_deck.py`'s `claude_sweep` gate) as un-run and hands the user a deck that only *looks*
  analyzed.
  * **Cost is not the constraint it once was.** The user is on a Max 20x plan and has said
    plainly that **cost is not a concern** here.
  * **FABLE is the only genuinely scarce model. Sonnet AND OPUS are both fine for a fan-out.**
    The user's words: *"Sonnet agents are quite cheap. If they were Fable agents it would be a
    different story"* and *"even opus would be fine as part of the fan-out... and I have
    difficulty using the non-fable part of my usage."* So the non-Fable budget is going UNUSED —
    defaulting a fan-out to Sonnet to "save money" saves a resource the user has a surplus of
    while giving up judgement quality. **Pick the model on task difficulty, not on price:** Opus
    for anything whose value IS the judgement (the claude-play sweep's flag verification, card-data
    reasoning, adversarial review), Sonnet for mechanical protocol-following at high volume.
    Reserve Fable for where it is genuinely required.
  * This OVERRIDES the `model: 'sonnet'` pin in `.claude/skills/claude-play.md`'s sweep section,
    whose stated rationale is cost-control ("the chain's most expensive step") — that rationale no
    longer holds. Likewise treat its "~15-20 games, never near 100" as a *signal* guideline, not a
    budget one, and size up when a wider sample buys real coverage.
  * If a session's harness blocks agents/workflows outright, say so explicitly and record the step
    as **UN-RUN** in the per-deck ledger — never as "deferred to the user", which reads as a
    sign-off the user never gave.
  * **"Cost is not a concern" covers HOW MANY agents and WHICH model, never a bloated one** — see the
    250K handoff rule below.

- **A SUBAGENT OVER ~250K CONTEXT HANDS OFF TO A FRESH AGENT (user directive, 2026-11-03).** The user's
  words: *"If the subagents go over 250K context you should ask them to handoff and create a new agent to
  continue on the work. Somehow almost 50% of my weekly budget has been eaten today by poor agent usage..."*
  and *"We should make that a rule included in the repository agent documentation so that agents do it
  automatically."* Every turn of an agent re-reads its whole context, so a long-lived agent's cost grows
  with the square of its length: a 400K agent idling through an hour of background-run notifications
  burns budget while doing nothing. It was not one session's habit; when another session's agents were
  given this same rule, *"the problems slowed down a lot."*
  * **As a subagent:** when your context passes ~250K tokens, finish the current step (never leave a
    build running unattended or a file half-edited), commit WIP if the tree is consistent, write a
    handoff file (`logs/<work>/<name>-handoff.md`: what is done with commit hashes; what remains, in
    order; every USER ruling you were given, VERBATIM, since a brief rarely holds them all; running jobs
    with PIDs, output paths and DONE markers; measurements so far), then stop with a short report naming
    that file.
  * **As the parent:** put this rule in every brief you write, check the `subagent_tokens` figure in
    each completion/interim notification, and when an agent passes ~250K ask it to hand off, then launch
    a NEW agent from the handoff file. Do not keep resuming the old one.
  * **250K is the TRIGGER, not a ceiling -- no earlier margin (USER 2026-11-14).** The user's words:
    *"we shouldn't handoff at 150K or the context will run out too quickly. It's even okay if we end up a
    bit above 250K, but the idea is to ensure we generally end somewhere in the 250-350 range and never go
    above 400K. That is why I chose 250K."* So do not ask an agent to hand off below ~250K, and do not
    brief agents to a smaller self-chosen budget "for safety" (a parent once used 150K that way: every
    early handoff costs a fresh agent re-reading its context). Past 250K, finishing the current step is
    fine; an agent should normally stop between 250K and 350K, and **400K is the never-exceed limit**.
  * **Keep agents small in the first place:** one narrow, focused change set per agent; **batch** USER
    rulings into one message instead of many small `SendMessage`s (each resumes the agent and grows its
    context); wait on long runs with a `run_in_background` waiter on the PID or a DONE marker, never
    repeated polling or "still waiting" turns; do a cheap check inline rather than spawning for it.

- **NEVER BLOCK ON A QUESTION — SURFACE IT AND KEEP WORKING (user directive, 2026-08-31).**
  Asking is not the problem; **waiting for the answer is.** Raise the question in your message
  so the user sees it if they happen to be reading, then **immediately carry on and finish
  everything.** Nothing — no stage, no run, no commit — may sit idle pending a reply.
  * The user's words: *"you must not ask questions until everything is complete"*, and
    *"you can surface the question while other things are running for if the user happens to
    read, but you must not block anything on it."*
  * **Concretely:** put the question in prose, mid-report, and continue in the same turn. Do NOT
    call `AskUserQuestion`, and do NOT end a turn waiting on an answer, for anything that is not
    a genuine blocker (below). Batch the full set of open questions again in the closing message
    so none is lost.
  * This OVERRIDES every "stop and check with the user" instruction in the skills —
    `analyze-deck`'s Tier-4 escalation and deferral approvals, `audit_viewer_decisions.py`'s
    self-guard ("needs the user's OK"), `mulligan-profile`'s and `heuristic-optimization`'s
    adopt-on-approval steps. Those sign-offs are still **required**; they are *collected*
    without ever halting the work.
  * When you hit one: **state the question, take the documented default (or the option you would
    have recommended), say plainly which way you went, and keep going.** A wrong assumption
    costs a rerun of one cheap step. Blocking costs the user their window.
  * **What this cost, and why the rule exists.** 2026-08-31: with 32 cores just freed by the
    Dragons generation and a ~36 h Mirrorwing value-leaf run not yet started, the agent called
    `AskUserQuestion` about which of three `cards.json` params were inert — pure classification
    paperwork that changed nothing about the run — and stopped. The machine sat idle through the
    user's weekend window and it did not come back. *"Wasting this many hours is a massive
    headache for me."*
  * **And note WHICH question it was, because that is the sharpest part of the lesson.** It was
    about **play-viewer decision surfacing** — whether a human should be offered a trigger-order
    choice. Value-leaf and mulligan generation depend on **play correctness**, which the mismatch
    harnesses, play-invariants and claude-play sweep had already passed; they do not read the
    viewer manifest at all. So the question was not merely deferrable, it was **entirely
    unrelated to the work it halted**. Before letting anything wait, ask the one-line test:
    *does this answer change what the pending run computes?* If it does not even touch it —
    which is the common case for classification, naming, docs and viewer paperwork — then
    blocking on it is indefensible, not just suboptimal.
  * The ONLY true blockers are the ones already carved out elsewhere in this file: an action
    that is **destructive or hard to reverse**, and a fork where **either choice would waste the
    run itself** (which deck, which list, which commit to freeze). Nothing else. If you are
    unsure which kind you have, surface it and keep working.

- **A USER-OWNED DECISION IS NEVER SETTLED BY AN AGENT — NOT EVEN "LEAVE IT OFF" (user directive,
  2026-10-04).** Cast order, its range, main-1-vs-main-2, mulligan/keep policy, discard buckets, card
  deferrals: the user decides these per deck. That covers REJECTING, keeping default-off, or quietly
  falling back from something the user asked for, exactly as much as adopting it. A measurement is
  input to the user's decision, never the decision.
  * **What went wrong.** 2026-09-25 an agent measured the user's own Snow cast order, found it a few
    thousandths of a turn worse, wrote *"`MTG_SNOW_CAST_ORDER` stays OFF, measured, not deferred"* into
    `docs/design/snow-intractable-games.md` §7, and never told the user. Snow ran the generic order for
    nine days, until the user asked: *"we are still using the generic order for snow? We shouldn't be."*
    *"I need agents to stop making these decisions unilaterally without telling me."*
  * **How to apply:** state the decision IN YOUR MESSAGE to the user (verdict, numbers, what you would
    recommend), keep working, and repeat it in the closing summary until they answer. A doc line, a
    commit message, or a code comment is NOT telling the user. Until they answer, the user's stated
    intent stands. The current setting is not the default just because it is already in place.
    This is surfacing, not blocking (see NEVER BLOCK above).
  * **When the user's own order/rule measures worse, ROOT-CAUSE IT and propose a fix.** USER: *"If I
    gave you an order you should try to figure out why it doesn't work and maybe suggest
    alternatives."* Find the games it loses, name the mechanism (e.g. which sub-rule, which card
    interaction), and bring back an amended version plus its measurement. Never stop at "it's worse,
    so it stays off", and never fall back to a generic default. *"There is no case where we should do
    that."*
  * **An order that misses the deck's needs must be repaired, not disabled (USER 2026-12-29).**
    *"No such ruling ever exists. If the order you propose or I propose doesn't match our needs we should
    make it do so, not turn it off."* This applies to both agent-proposed and user-proposed orders.
    Diagnose the losing sequences and amend the full order or its execution; a measured regression
    does not authorize disabling it. This correction arose when an agent incorrectly attributed
    approval to leave Donate's order off. That attribution is withdrawn.

- **A QUESTION FOR THE USER IS AN AREA WAITING ON THE USER'S INPUT — NOT ON YOUR INVESTIGATION OR TESTS
  (user directive, 2026-11-21).** The user's words: *"questions for me should all be something that is
  blocking a part of the work or integration"*, and *"I don't mean blocking as in you can't do anything
  else. I mean blocking as-in you don't know how to proceed on an area and need my input on it."*
  * **What prompted it.** 2026-11-21 an agent's "outstanding questions" list for the Blood Sun analysis
    had ten items. One was still being measured (*"This shouldn't be in the question list until you are
    finished with it"*). Others the standing rules already settled: a sound fold defaults ON, and an
    agent's own dead lever gets deleted. Others were just status or notes. By the user's test, not one of
    the ten was a question. A list like that buries the real ones.
  * **The test, per item: do you know how to proceed on this area without the user?** If not, ask. If you
    do, it is not a question.
  * **Not a question (report it as status, or just do it):**
    * Anything still waiting on an agent's investigation, a test, a measurement or a running job. It
      becomes a question when that work is FINISHED and the user's decision is what is left, for example
      a user-owned default once its A/B and recovery checks are in.
    * Anything a rule in this file or a recorded user ruling already decides. Act on it and say what you
      did.
    * Information the user may want, such as a viewer default they can toggle or a known gap you chose
      to leave. Say it as information.
  * **Still a question, so ask it (this rule must NOT suppress these):**
    * Any USER-OWNED decision whose data is in (the rule above): cast order, mulligan or keep policy,
      discard buckets, card deferrals, the default of a heuristic prune or lossy lever.
    * Anything where the request is ambiguous, or two user rulings conflict.
    * Card or deck facts only the user knows, such as how they play a card or what a placeholder stands
      for.
    * A design fork no rule settles where either choice changes the work.
    * Any action that is destructive or hard to reverse.
    * When unsure which kind an item is, ask. A real question left out costs far more than one
      borderline question asked.
  * **This changes WHAT counts as a question, never HOW you ask.** NEVER BLOCK ON A QUESTION above still
    applies: state the question and your default, keep working, and repeat open questions in the closing
    summary.

- **A DRAFTED ORDER IS A FULL ORDER: EVERY ITEM, ONE PER LINE, NO TIES (USER 2026-12-26).** The user's words: *"we
  should make the order full with one item per line. I don't like unlisted orders because they act different based on
  hand order. Can you make that a rule for any orders that are drafted?"*
  * **Why:** a tie, or a card the order does not list, falls back to hand (or battlefield) order, so the same board plays
    differently depending on the order the cards were drawn. It came up on a Curses cast order presented with grouped
    lines ("the Curses", "Bolt / Diabolic Tutor / Brainspoil / Toxic Deluge").
  * **How to apply:** every order an agent drafts for the user -- cast order, tap order, activation order, discard or
    bottom priority, any other ranking the user reviews -- lists EVERY card or ability it governs, each with its own
    DISTINCT rank: no shared ranks, no "the rest in the generic order", nothing falling through to a default rank. When
    two items really are interchangeable, still fix an order and say why. Present it to the user one item per line, and
    put this rule in the brief of any agent that drafts an order. Where practical, pin it with a unit test that every
    card of the decklist the order governs has an explicit, distinct rank.

- **THE OVERNIGHT TIER IS AN OCCASIONAL RUN, USUALLY ONCE A DAY -- NEVER BETWEEN FIXES OR
  OPTIMIZATIONS (the user's design all along, restated 2026-10-10).** The user's words: *"It isn't
  intended to be run in between each fix (or optimization)"*, *"That was always the design. Whoever set
  this rule did not consult me. Overnight is an occasional thing, usually once a day."* An agent added a
  per-change "never leave the overnight tier stale; re-running it is your job" rule to the regression
  skill on 2026-08-25 (inside measurement commit bd1a9953) without asking, and it turned every play
  change into another overnight run, slowing every development cycle. Validate a fix with unit tests, scenarios, smoke
  and regression; check a slower game the bar cares about as a single-game repro, not by re-running a
  tier; accept smoke/regression GT and leave the overnight GT to the periodic overnight run, which
  accepts everything landed since the last one in one pooled run. A lossy narrowing or heuristic still
  earns adoption through a held-out A/B -- scoped to the decks that move and sized to the effect, not
  a full overnight tier. Details: `.claude/skills/regression-testing.md`.

- **NEVER create merge commits — REBASE local work onto origin (user directive, 2026-08-12).**
  The user wants linear history. `git config pull.rebase true` + `rebase.autoStash true` are
  set in this repo; keep them set on any new clone, and integrate remote work with
  `git pull --rebase` (or `git fetch` + `git rebase origin/<branch>`), never `git merge`.
  Never rebase commits that are already pushed — only your local, unpushed commits move.
  Two repo-specific caveats:
  * After a rebase that replayed engine changes, REBUILD and re-run the byte-identity check
    (smoke) before trusting any measurement — same rule as after a merge.
  * If both sides touched `test/regression_gt.txt`, do not hand-resolve numbers: rebase the
    code, rebuild, and regenerate/accept GT under the rebased binary (see the
    gt-rebaseline-rebase lesson — GT is a measurement, not a text file to merge).
  * A rebase SPLITS THE TWO GT HALVES even when every conflict is resolved correctly:
    conflicted files take the side you picked while non-conflicting ones replay yours, so
    `regression_gt.txt` can end up holding one run's aggregate and `gt_logs/*.wins` another
    run's per-game outcomes. Run `python3 test/check_gt_logs.py` after ANY rebase that
    touched GT. Accepting a tier repairs its own keys; for a tier you are not re-running
    (someone else owns it), restore its `.wins` to the side whose aggregate you kept —
    otherwise that tier's next audit diffs against a baseline no binary ever produced.
  * Generation freezes (value-leaf / mulligan artifacts) key on the `HEAD:src` TREE hash, so
    a rebase that lands identical src content keeps a paused run resumable; verify with
    `git rev-parse HEAD:src` against the queue's `freeze.src` before resuming.

- **NEVER wrap commands in a timeout (no `timeout N`, no Bash `timeout` parameter).**
  A timeout silently truncates a run — a partially-finished regression sweep, batch,
  or build reads as a *result* when it is actually cut off, which corrupts A/B
  comparisons and hides real slowness. Let long commands run to completion; if one is
  exceedingly slow the **user** will manually stop it (that choice is theirs, not the
  agent's). This applies to every tool call in this repo: analysis runs, the test
  harness, builds, and ad-hoc scripts.

- **ONLY THE USER cancels a USER-REQUESTED run past ~10 minutes — a question is not a cancel.**
  What this rule protects is a long run **the user asked for**: an overnight sweep, a
  generation job, a rebaseline, anything they set going or told you to start. For those,
  the ~10-minute mark is a **detection deadline**. If you spot a *clear* defect within a
  run's first ~10 minutes (wrong flags, a methodology bug, obviously-corrupt output), you
  MAY stop it, fix the cause, and restart right away — little is lost, and that is the
  right move. **Past ~10 minutes, do NOT `TaskStop`/`kill`/`pkill`/Ctrl-C it for ANY
  reason** — not to "fix" it, not to restart it more efficiently, and above all not because
  the user asked a question about it. A question about a run's progress, CPU use, or
  correctness is NOT a request to cancel it. If you believe such a run is wrong or
  inefficient, **let it keep running and surface a question to the user** (flag the problem,
  propose the fix, note that re-running is their call); the decision is theirs alone. (This
  rule exists because agents kill in-flight runs when the user is only inquiring —
  destroying work the user did not ask to discard.)

  **EXCEPTION — your own experiments.** A run *you* started on your own initiative (a probe,
  a benchmark, an A/B you chose to launch) is yours to kill at any age, no permission needed.
  Nothing is destroyed that the user asked for, and a superseded probe left running is just
  noise: kill it, say you did, and move on. The test is *who asked for it*, not how long it
  has been running. When in doubt about which kind a run is, name it and ask — that is
  cheap; guessing wrong in the protective direction costs only a couple of cores, guessing
  wrong the other way destroys user work.

- **EVERY OVERNIGHT RUN GETS A SEPARATE 2-HOUR STATUS TIMER — NO EXCEPTIONS (user directive,
  2026-10-17; interval changed from 1 h to 2 h by the USER 2026-10-24: *"Every hour is just a bit too
  often."*).** The user's words: *"Any time I give you instructions to run something overnight
  you MUST set up an additional 1hr timer to check the status of the chain."* and *"I'm tired of
  broken overnight chains wasting hours of compute time."*
  * **What it cost.** 2026-10-17, Landfall mulligan profile. The agent launched a detached chain to
    derive the generation setting and then release the HOLD for `mullgen.sh run`. The settings stage
    measured that the play setting was the right one and, by design, wrote nothing ("== play
    settings; emit no override"). The chain's own check had been written from an assumption about
    that output, called it a failure, and stopped at 14:07 UTC with the generation never started. A
    detached process cannot notify the agent and nothing else was watching, so the box sat idle until
    the user asked at 21:18. The user: *"You failed badly here and wasted the overnight."*
  * **How.** In the same turn that launches the chain, create the timer with `CronCreate`: a
    recurring 2-hourly cron on an off-minute (e.g. `7 */2 * * *`), **`durable: false` (session-only) --
    NEVER `durable: true`** (USER 2026-10-24: *"We should not be creating them this way."*). A durable job
    lives in the SHARED `.claude/scheduled_tasks.json`, and every session in this checkout reads that file,
    lists the job and FIRES it -- so one agent's timer lands in every other session, prompting each to
    act on a run it does not own. 2026-10-23/24: the LFE mullgen timer fired in three sessions, and kept
    arriving for hours after its run finished and the file entry was deleted (mechanism unconfirmed;
    no session's CronList showed it any more, so nothing could cancel it). Durability buys nothing
    anyway: the harness-tracked run is a child of the session, so a closed session loses the run's
    waiter too. Its prompt names the OWNER session (so a stray copy is recognisably someone else's),
    the chain and where its status lives (log file, DONE/STOPPED markers, pid). On every fire, read that status. If the chain stopped, stalled, or left the box
    idle, take the next step yourself: fix and relaunch it, or run the step it should have reached.
    Then report what you did. `CronDelete` the timer once the chain has finished and its result is
    reported. The timer comes IN ADDITION to a `run_in_background` waiter on the chain's markers (the
    immediate notification), never instead of it. Re-arm the waiter before its 2 h cap.
  * **"Overnight" is a TIME WINDOW, not a label (USER 2026-10-22, a general rule for every agent).** *"always
    wait on the process and set an extra waiter when it is overnight. I guess I didn't say that it was, but if
    it is anywhere in the 5:30 AM - 1:00 PM PDT range you should use the waiter."* So ANY long run whose span
    touches **5:30 AM - 1:00 PM Pacific (12:30 - 20:00 UTC under PDT, 13:30 - 21:00 UTC under PST)** gets the
    2-hourly `CronCreate` timer above, whether or not the user called it overnight -- and EVERY long run, in or
    out of the window, gets a `run_in_background` waiter. 2026-10-22: a Landfall screen round finished at
    16:49 UTC with neither working, and the box sat idle ~4.5 h until the user asked "What's going on?".
  * **A waiter keys on the PID, never on `pgrep -f`.** `while pgrep -f "deck_compare.py spec.json"; do sleep 30;
    done` matches the WAITER'S OWN command line (the pattern is in it), so it never exits and never notifies --
    that is exactly how the 2026-10-22 waiters failed silently. Use `while kill -0 <pid> 2>/dev/null; do sleep 30;
    done` with the run's PID (`$!` right after launching it), or wait on a DONE marker file. Same trap as
    `pkill -f` killing its own shell.
  * **Test the chain's stop conditions before launching.** Read the code of every tool the chain
    calls for each outcome it can legitimately produce, and dry-run each check against real output;
    "nothing to write" is a result, not a failure. A stop should halt only for a genuine hazard (wrong
    settings, a corrupt artifact), and the hourly timer is what catches the ones that slip through.

- **Long / multi-item runs MUST batch into ONE pooled work queue — never a loop of
  many small invocations.** Launching a run as many separate per-item commands (e.g.
  one `mtg` per seed, per profile, or per A/B arm) strands cores on *each* invocation's
  load-imbalance tail, and any serial single-threaded step between them (a rebuild, a
  profile reconstruction, a merge) idles the whole machine — cores sit ~half-used. Pool
  ALL work (every game of every job) into ONE `mtg --batch <manifest>` so the runner
  keeps cores saturated to a single tail. Do reconstruction/prep for every variant
  first, then run one batch over all of them (bake per-variant profiles into the
  manifest's `profile` field rather than re-launching per variant). This is the same
  lesson as the regression harness's per-mode pooling — one tail, not one-per-item.

  **WAVES ARE A LOOP.** Splitting a pooled run into phases/waves, or into one batch per
  arm/deck/variant, re-introduces exactly the defect the rule forbids: every wave is a
  barrier that idles the box until its slowest game lands, and separate pools never share
  threads. This has now failed twice (a per-cell loop: 3 of 24 cores for 15 h; then a
  two-wave per-arm split: **3 of 20 cores for 23 h**, delivering 5% of the job). A barrier
  is only allowed where a genuine data dependency requires it.

  **CHECK UTILISATION IN THE FIRST TEN MINUTES.** `mtg --batch` prints a
  `[batch] heartbeat: N/M workers busy` line every 10 minutes (and a `SLOW-GAME` repro for
  any game over 30 s) — both ON BY DEFAULT, `MTG_BATCH_HEARTBEAT=0` / `MTG_SLOW_GAME_MS=0`
  to silence. If that line is not near M/M, stop and fix the scheduling before letting the
  run continue; do not reach for an engine explanation first. Both times the box was
  starved, the cause was diagnosed as something else (an engine regression, a tractability
  guard) while the heartbeat number said plainly what it was. Anything that runs work
  without going through `--batch` therefore has NO utilisation reporting — which is one
  more reason the pooled queue is the only route.

- **COLLAPSE WASTED SEARCH UNCONDITIONALLY — a collapse does NOT have to buy wall to be worth
  keeping (user directive, 2026-10-01).** The user's words: *"I do indeed want to collapse
  unnecessary search as much as possible even if it causes us to search further. Wasted work is
  wasted work regardless of the situation."*
  * **Freed budget being spent on more depth is not a reason to withhold the collapse.** Narrowing
    a menu, folding a symmetry, or deleting a dominated branch very often shows up as ~0% wall,
    because the search simply goes deeper inside the same budget. That is the budget being spent
    *better*, not the collapse failing. Judge a collapse on **work removed and soundness** — never
    on whether wall fell. Do not report a sound collapse as though a small wall number were a
    verdict against it.
  * **The SECOND reason is diagnostic, and it is the sharper one:** *"Another important reason to do
    this collapse is to allow us to more accurately locate remaining issues in our branching."*
    Every unnecessary branch is noise in the enumeration/odometer census, so each collapse sharpens
    the signal that finds the *next* defect. A collapse worth 0.2% of wall that makes the census
    legible has already paid for itself. This repo has demonstrated it: pooling the interchangeable
    sac outlets took the worst odometer shape **4.61e+03 -> 2.02e+03 and `ind` -> 0**, and that is
    what made the remaining shape readable at all.
  * **The method is iterative and it TERMINATES IN A DIAGNOSIS:** *"We should just keep pruning
    anything that seems unreasonable and then the any remaining unreasonable items should be more
    obvious. Once all of those are gone the expectation would be that whatever remains is not
    branching related."* So keep pruning the unreasonable, and do **not** stop because one prune
    measured small. When nothing unreasonable is left, the residual cost is **per-node** rather than
    branching — that is the point at which allocation/evaluation profiling (`operator new`,
    `~vector<Action>`) is the right next move, and not before.
  * **Do NOT add complexity whose purpose is to dodge a depth increase:** *"I don't want to
    duplicate work or overcomplicate search just to prevent us from going to the next depth. If we
    find that going to the next depth is not worth it, (the quality gain is not worth the
    performance) then we should change our settings so that we don't go there."* Depth economics are
    a **settings** question — the depth matrix and escalation config — not a search-hack question.
    Recomputing something redundantly, or bolting on a second estimator, so the search can decide a
    ply earlier is the forbidden shape.
  * **What this does NOT license.** A *lossy* narrowing is still a quality question and still needs
    its A/B: "it removes work" never excuses dropping a line that might be best. The distinction
    that matters is **sound dominance / identity fold** (collapse freely, default ON) vs
    **projection / heuristic narrowing** (earn it, default OFF until measured).
    `MTG_FUNGUS_DEVOUR_LETHAL` is the first kind — a proven kill makes `k = own` dominant — and is
    ON despite measuring 0.2%. `MTG_FUNGUS_DEVOUR_LANDMARKS` is the second — eating 3 of eight
    identical N/N tokens really does differ from eating 5 — and stays OFF until a quality A/B.

- **"DO NOTHING MORE" IS ALWAYS AN OPTION — AT EVERY SEARCH ROOT, MID-PHASE INCLUDED (user hard rule,
  restated 2026-11-22).** Every searched decision about what to do next in a phase must offer ending the phase
  with nothing further done (the idle pass), whatever the root: the start of a main phase, a re-solve after a
  mid-turn draw or breakpoint, the executor's second entry into a main, the viewer's search-from-here, a
  scenario or fixture resumed mid-turn. No prune, fold, filter, provider hook or "something is castable" rule
  may remove it. The user's words: *"This needs to stop reappearing. I say every time that it must always be
  able to do nothing to end the phase."* It reappeared (2026-11-22, Creature Burn) as a search rooted mid-main
  that offered only cast plans while anything was castable, so "pass, attack, then main-2 Browbeat" was
  unfindable. It is a COMPLETENESS defect, not a quality lever: no flag, no A/B to adopt it; validate it as a
  play change and accept the GT.

- **A BUDGET MAY RE-PRICE WORK, IT MAY NOT MAKE A LINE UNFINDABLE — COMPLETENESS AT LARGE BUDGET IS
  THE INVARIANT (user directive, 2026-10-06).** The user's words: *"I won't accept a lossy
  solution"*, and the general form: *"You can use practically any methods with good results to
  utilize the budget better, but everything should be findable at unlimited or large budgets. Adding
  more budget should fill in more of these lines proportionally."*
  * **The test is at the TOP of the budget range, not at the shipped setting.** A lever that changes
    what the engine can find at `--budget-ms 0` (unlimited) or at a large budget is **lossy and is
    out** — no quality A/B at the shipped budget can buy it in, because the A/B only shows what that
    one budget happened to reach. A lever that changes only *how fast a finite budget is spent* is
    legitimate and is the preferred shape: it is inert at unlimited budget by construction, so raising
    the budget restores exactly what the price removed.
  * **Concretely, the two shapes, using the equip route as the worked example.**
    `MTG_EQUIP_ROUTE_NODE_UNITS` (the per-link price) is the GOOD shape:
    `TurnSolver::ChargeDecisionUnits` returns immediately when `budget == nullptr`, and the route's
    per-link cut test is `b.budget != nullptr && (Exhausted() || Overrun())`, so at an unlimited root
    the price is **never read** — provably inert, and monotone in budget below that.
    `MTG_EQUIP_ROUTE_TOPMAIN` is the BAD shape: it is a predicate in the *gate*
    (`EquipRoutePiecesInPlace`, `s_topmain && s.spells_cast_this_turn != 0 → return false`), consulted
    at every budget including unlimited, so a kill reachable only after a mid-turn cast is unfindable
    at any budget. Its in-code justification is a *redundancy* argument (the first main's playout
    plays the whole turn out, so it already contains the answer) — if that argument is true the gate
    is a sound identity fold rather than a loss, and **the way to find out is to run it at a large
    budget and compare per game**, never to measure it at the shipped budget.
  * **WAVES ARE THE SANCTIONED WAY TO GET A LOSSY LEVER'S WIN LEGITIMATELY.** If a restriction has
    good results, do not ship it as a gate — ship it as a **budget-staged admission order**: the
    restricted frames run in a later wave, so a small budget spends on the high-yield frames first
    and a larger budget reaches the rest, with nothing refused at unlimited. The user: *"there might
    be a way to do this with waves if TOPMAIN has good results."* Note this is the one case where a
    wave is **required** rather than forbidden — the "WAVES ARE A LOOP" rule above is about
    *scheduling a pooled run*, and has nothing to do with staging work inside one search.
  * **IT MUST STILL BE SEARCHED-WITH-HEURISTICS.** The user: *"I still want to retain
    searched-with-heuristics no matter the approach."* A wave or a price may **order** and **restrict
    options**, and the search still branches over what is admitted; it may never collapse a decision
    to one option it did not branch on. This is the NO-GREEDY rule above, and budget pressure does
    not suspend it: "the budget ran out" is not a licence to pick.
  * **WHEN A BUDGET BINDS, FINISH THE TURN BEFORE REACHING THE NEXT (user preference, same date).**
    *"I prefer solutions that fully complete a turn before going to the next, but we may have no
    choice but to accept something lossier if results point that way"* — *"(when restricted by a
    budget)"*. So the preferred spending order under a binding budget is **turn-complete**: exhaust
    the current turn's frames (all its mains, all its breakpoint continuations) before spending on
    the next turn's depth. Two consequences. (1) A cut should bound work **within** each frame of a
    turn (a per-link price, a per-frame node ceiling) rather than dropping some of the turn's frames
    — which is exactly why TOPMAIN is the wrong shape even before the completeness objection: it is
    a *within-turn* truncation. (2) If a wave scheme is built, the wave boundary should be the TURN,
    not the main phase — wave *k* = turn *k* fully explored. The concession ("something lossier") is
    explicitly conditional on results, and is the user's call to make, never an agent's.

- **NO UNBUDGETED-ONLY CHANGES (user directive, 2026-10-14).** A search change must apply to
  budgeted play too, unless it STRUCTURALLY requires an unlimited budget. The user's words: *"Generally
  speaking, I don't like changes that only impact unbudgeted. We should avoid those in the future. The
  only exception is where the change structurally requires unbudgeted, like perhaps for that
  no-leaf-until-final-depth mode"* (the lazy leaf, `MTG_LAZY_LEAF`).
  * **Why: the tiers run ONLY budgeted games.** A change gated on `g_unbudgeted_play` /
    `budget->Unlimited()` never executes in smoke or regression, so a green tier says nothing about it,
    and nothing standing catches a later break. On 2026-10-14 the exact Snow unit cuts
    (`MTG_FS_STRICT_CUT`, `MTG_LA_TIE_PRUNE`/`_TIGHTEN`, `MTG_NOWIN_STORE_UNGRADED`,
    `MTG_ROLLOUT_M1_MEMO`) were gated that way so budgeted ground truth would stay byte-identical. The
    user: *"there is nothing wrong with changing the play. The way you did it was a bit of a cop-out.
    As-in, you really did change things, but you avoided needing to test it"*, and *"Because our tests
    do not run unbudgeted."*
  * **Changing budgeted play is fine; test it as a play change.** Run a held-out A/B on the decks that
    move, then accept smoke/regression GT through the normal flow. Scope a change by where it is VALID,
    never by what keeps the GT still.
  * **An exception must say why in its code comment**: what makes the change meaningless or
    inapplicable under a finite budget, not merely "it would move budgeted play".
  * **Owed:** every other existing unbudgeted-only gate gets either a budgeted version or a stated
    structural reason. (The 2026-10-14 cuts have run at every budget since 2026-10-15.)
  * **The UNBUDGETED BACKSTOP is in the suite (USER 2026-10-22).** Every deck plays a few screened
    budget-0 games at d3 and at its play depth in REGRESSION and OVERNIGHT (never smoke), about 300
    core-s per tier. These rows SMOKE the unbudgeted paths; they do not measure unbudgeted quality. A
    row turning degenerate is abandoned at a fixed unit ceiling and FAILS the tier. See "Unbudgeted
    backstop rows" in `.claude/skills/regression-testing.md`.

- **A DECK MUST BE IN THE REGRESSION SUITE BEFORE THE VALUE LEAF OR MULLIGAN PROFILE (user
  directive, 2026-09-26).** Adding the deck to `test/regression_cases.sh` is a **required step of
  the analysis**, and both generators now **refuse to start** (exit 3) without it:
  `scripts/valueleaf.sh run` checks per deck before phase 0 freezes anything, and
  `scripts/mullgen.sh run` checks before it truncates its report or plays a game. The shared check is
  `python3 scripts/suite_gate.py --require decks/<Deck>`.
  * **It is a gate because a note did not work.** `verify_deck.py` already disclosed *"<deck> is NOT a
    regression case, so NO digest tracks its play"* — as a 6a disclosure nobody had to act on, and it
    was duly skipped. Worse, `mullgen.sh`'s own regression step silently logs `not in
    test/regression_cases.sh -- skipping (nothing to move)` and returns 0, so a profile can report
    **VALIDATION PASSED** having run one fewer check than every other deck gets. WhiteKnights shipped
    exactly that way on 2026-09-26.
  * **Why it must come FIRST:** a value leaf and a keep table are *fitted to the deck's play*. With no
    suite cases there is no ground truth, so no engine change can ever be shown to have broken that
    play — the hours go into artifacts whose foundation nothing is checking.
  * **THE COST RULE: ≤ 0.65x HINATA PER REAL GAME, AT EACH DECK'S SHIPPED PLAY SETTING, IGNORING THE NEW
    DECK'S BOTTOMING (USER 2026-12-23 / 12-24 / 12-26; replaces the old 3x rule).** A deck may be added only
    if its per-game cost, NOT counting the work spent inside its mulligan bottom trials (before a keep table,
    `AIEngine::BottomCards` plays each candidate bottom out as a full game), is **≤ 0.65x Hinata's**, Hinata
    measured in the same pooled run.
    - **The number (USER 2026-12-24):** *"I am changing the bar to 0.65. There was another deck where 0.55
      was significantly more strict than the original (in fact even 0.65 is more strict than the original)
      so I will go with that number instead. Just under 2/3 of Hinata seems okay to me."*
    - **Why bottoming is excluded (USER 2026-12-23):** *"The ignoring bottoming here is mainly relevant to
      the new deck which runs heavy search and rollouts to determine what to bottom. It isn't relevant to
      Hinata because it has a keep table."* and *"what I really care about is the overall performance of the
      deck"*. Hinata is measured as it plays (its keep table runs ~0 bottom trials).
    - **The comparison shape (USER 2026-12-26):** *"I guess comparing play settings of the deck to play
      settings on Hinata is the primary thing. They don't need to be the same settings, but what we ship for
      the deck."* So the PRIMARY ratio is the new deck at ITS shipped play setting (its `value_play`
      depth/budget; d5 b20 when it has no `value_play` block) against Hinata at Hinata's shipped play row
      (profile attached, its `value_play` depth, b30). The same-shape d3 b10 ratio is secondary information,
      never the verdict.
    - **Exceptions are rare and the USER's alone:** *"there will be exceptions to that gate in rare cases
      just like the current one, but they will be rare and difficult decks. Probably one like Blood Sun would
      fit the bill."* and *"I'm the only one who decides when an exception is required."* An agent never
      grants one, never proposes one as a way round the bar, and never moves the multiple, the metric or the
      shape. The bar was adopted partly *"to avoid recurring headaches with agents trying to find a way
      around it"*.
    - **How to get under it:** search and per-node performance only. NEVER by changing mulligan or keep
      policy (USER 2026-12-05) and never by cutting the deck's play settings.
    - **Measure it** in ONE pooled, interleaved batch holding both decks' play-setting games (never a
      per-deck loop -- "waves are a loop"), real games only. `MTG_BOTTOM_TRIAL_TRACE` prints each bottom
      trial's work units on stderr (`[btrial]` lines). **The tool:** `scripts/suite_gate.py --cost decks/<Deck>`
      (v6) on each deck's standard play rows at its shipped setting, real = minus the batch line's `bottom_*=`
      fields, units / wall / thread-CPU ratios all printed. **Wall gates by default** and a pass is final; a
      cached (not same-batch) reference is NOT MEASURED. **`--contended`**, only for a box that cannot measure
      wall: units <= 0.65x gate, plus a time sanity check (thread CPU, else wall): >= 1.0x Hinata FAILS,
      >= 0.8x is a re-measure (exit 5). USER 2026-12-28: *"The real gate is wall time, but we give some leeway on
      those numbers if there is contention. We may use units or some other measure (CPU time?) for the
      situation where there is contention."* A borderline reading is re-measured on another seed (USER
      2026-12-25), never settled by switching mode. A deck not yet in the suite is timed from one pooled probe
      batch (`--probe <stdout> <manifest>`; play rows omit `depth`, carry the shipped `budget_ms`). Cache:
      `test/suite_cost.json` (metric `play_setting_real_v4`; older metrics dropped, never compared).
    - The yardstick stays PINNED to Hinata (it was once "the most expensive deck with BOTH artifacts", which
      RATCHETS: AccomplishedAlchemist moved the limit 5,366 -> 14,042 ms/game. USER 2026-10-22: *"We
      shouldn't be arbitrarily increasing the limit."* Only the USER changes it.)
  * **A deck ENTERS with the small overnight ENTRY set and expands at its keep-table adoption** (USER
    2026-10-10): before the keep table every mulligan game plays out each candidate bottom as a full game,
    so the deck is at its most expensive (Bruna at the standard shape was 28.6% of the overnight tier). Expand
    just before adopting, accept the resized rows with the profile ABSENT, then measure the adoption.
    `.claude/skills/regression-testing.md`, "Sizing a deck's overnight rows".
  * **If it is over 0.65x: do NOT add it and do NOT skip the suite.** Report it to the user at the end;
    **getting the deck into that range becomes the first goal**, ahead of both generators (by search and
    per-node performance, never by changing mulligan or keep policy). An intractable deck is a performance
    problem to fix, not a deck to quietly exempt; an exception is the USER's call alone.
  * `MTG_ALLOW_UNTESTED_DECK=1` overrides. That is a **USER** decision, never an agent's — an agent
    that hits either gate reports it and stops.

- **GENERATION STAGES ARE STRICTLY SERIAL, IN ORDER, AT THE RIGHT SETTINGS (user directive,
  2026-08-31; ORDER CHANGED 2026-10-18).** The per-deck pipeline is now **profile → mulligan → value
  leaf** (USER 2026-10-18, *"at least for the time being"*), and each stage — including a *scout* or
  `recommend` probe — runs **alone on the box, only after the previous stage has finished, and at the
  settings that stage will really use**. Never two generations at once, not even "just a quick probe
  alongside".
  * **Why the mulligan profile now comes first.** The USER: *"We were able to make some optimizations to
    the no-leaf approach and these mean that the value-leaf is currently underperforming. Hence, the
    mulligan profile is the obvious thing to run first as it has significant performance
    implications."* Before a keep table exists, every mulligan's bottom is chosen by playing out each
    candidate as a full game at play settings, and that dominates every game the value leaf plays
    (Galadriel 2026-10-18: ~96% of CPU at d3 b10, 245 s vs 10 s user over 60 games). The keep table also
    decides which hands get played, i.e. the distribution the value leaf is fitted on. The order was
    originally the reverse because the leaf changed generation cost by 1.35–84.8x; with the no-leaf
    optimizations that is no longer the case. If the leaf overtakes the no-leaf shapes again, raise the
    order with the USER rather than switching back unilaterally.
  * **The generation SETTING is screened by the mulligan stage itself.** `mullgen.sh run` measures
    `mull_gen_depth` / `mull_gen_budget_ms` (and records K) once per deck, before its first table, and
    writes them into `<deck>.profile.json` when there is no sidecar (USER 2026-10-18; it used to be the
    value leaf's phase F). **Never hand-write a `<deck>.value.json`**: sidecar PRESENCE activates the
    value-leaf hybrid in play.
  * **A later value leaf does not by itself mean regenerating the keep table.** Rule 0 of
    `mulligan-profile.md` (generation binds, a profile's lifetime does not) still applies; a regen after
    adopting a leaf is the USER's call.
  * **Contention makes the output WRONG, not just slow.** A `recommend` probe's deliverable IS a
    wall-clock projection, so measuring it on a shared box produces a number that cannot answer
    the question it was run for. Same for any timing-based estimate.
  * **A generation can go LIVE mid-run and corrupt its neighbour.** Keep tables and value sidecars
    are presence-gated — the file existing IS adoption — so an artifact dropped beside the decklist
    changes play *while* the other stage is being fitted to that play. Hence strictly serial.
  * **What went wrong.** 2026-08-31, Mirrorwing: a mulligan `recommend` probe was started
    alongside a running value-leaf generation *and* before it finished — contended, at an inherited
    depth, and reading settings nobody had measured. It measured 8 rollouts/s and produced a
    projection inflated on every axis. The user: *"We shouldn't be running it with the value leaf.
    Those should absolutely be serial."*

- **PUSH TO THE SHARED BRANCH THROUGH THE PUSH QUEUE -- KEEP WORKING UNTIL IT IS YOUR TURN (user
  directive, 2026-11-19; replaces the 2026-11-11 "once every 4 hours" rule).** The user's words: *"I would
  prefer agents to be able to skip churning when they are not the next to push"*, *"My preference would be
  that they continue working on other things and if they can do that we don't need the 4-hour or even a
  1-hour limit"*, and *"As long as the rule is 'keep working and only push changes when the queue opens up'
  I think we would be fine."*
  * **Why:** several sessions, on more than one container, push one branch (currently
    `phase-1-2-deck-analyzer`). Each push that moves play makes the next pusher rebase, rebuild and re-run
    smoke. The 4-hour rule was meant to space sessions out, and in practice it did not: a session would
    validate, find origin had moved, and validate again (*"it doesn't seem to be working as well in
    practice"*). The queue gives ONE session at a time the lease; origin cannot move under it, so one
    validation is enough, and since both containers share the host's CPU it also serialises the heavy
    validation runs.
  * **STILL BATCH YOUR CHANGES (USER 2026-11-20: *"It seems that it wasn't clear to other agents that we
    should still batch up changes. I still would like that."*).** The queue removes the fixed time limit,
    not the batching. Each gated landing costs every other session a rebase, rebuild and re-smoke, so
    land a session's ready work as ONE batch per turn. Do not join, land, and re-join for each fix.
    Gather what is ready, join once, and let every commit made while waiting ride along in the same
    landing. The one exception is `join --urgent` for a fix to something breaking other sessions (below).
  * **How (`scripts/push_queue.py`; the queue is `queue.json` on origin's `push-queue` branch):**
    1. Commit locally as you go. When you have something ready to land, `python3 scripts/push_queue.py
       join` (it also installs the pre-push hook in your clone).
    2. **Keep working.** Do NOT rebase, rebuild or re-smoke for the shared branch while you are not the
       head. Arm a background waiter: `python3 scripts/push_queue.py wait` (`run_in_background`; it exits
       0 at your turn, and 75 after 110 min so you can re-arm it). Commits you make meanwhile ride along.
    3. **At your turn** (you hold the lease): `git fetch` + `git rebase origin/<shared>` (never merge),
       `scripts/check_references_safe.py` on the PRIMARY checkout, and -- when the rebase replayed
       someone else's gated changes or
       your own commits touch gated paths -- rebuild (`./build.sh`, i.e. `mtg` + `mtg-analyze` ONLY) + smoke
       + `test/check_gt_logs.py`. **Never build or run the full `mtg-test` under the lease** (USER
       2026-12-04: *"we must not need to build every unit test for smoke or full regression. Only overnight
       should require the majority."*): smoke compiles no unit target, regression builds only the
       six-source `mtg-regression-test`, and the full unit target is overnight's. 2026-12-04 a landing
       script that added `--target mtg-test` spent 42 of its 54 build minutes on 384 unit TUs and pushed
       the lease past 2 h on the slow box. **Scope the smoke with `python3 scripts/landing_scope.py`**
       (USER 2026-12-04): `SCOPE deck <list>` (the batch changes only those decks' own files and GT) means
       `regression.sh --smoke --deck=<list>`; `SCOPE full` means the full smoke; `SCOPE none` means no
       smoke. That is sound because `test/deck_scope_audit.py` traced every smoke job and proved each reads
       only its own deck's directory (2026-12-04, 271/271; the hourly keep-table cache sweep's stats of
       other decks' sidecars are recognised as outcome-neutral). Re-run the audit after any change to how
       the engine or the harness finds files. Run that
       validation under `push_queue.py hold -- <command>` (or `keepalive --pid <pid>` for a detached
       run) so the lease stays alive; a head silent for 45 min is reaped by the next waiter.
    4. `python3 scripts/push_queue.py land`: pushes HEAD to the shared branch and hands the lease to the
       next session in ONE atomic push. If ungated commits landed meanwhile it rebases over them itself.
       Then start the background CI watch (below).
    5. **Validation failed?** `push_queue.py requeue` (back of the queue), fix it, then wait again. Never
       hold the lease while you debug. Giving up: `push_queue.py leave`.
  * **STILL BATCH YOUR CHANGES (USER 2026-11-20):** *"I still want you to batch changes up for pushing."*
    The queue removes the time limit, not the batching. Join when you have a meaningful batch (an
    integrated, validated result), not after every commit, and land everything you have in that one turn.
    The same applies to pushes that skip the queue: a docs or checkpoint commit is not a reason to push on
    its own. Let it ride along with your next landing. (Exceptions: references, and an urgent fix for
    something troubling other sessions.)
  * **A LEASE LASTS 1-2 HOURS AT MOST, EVEN ON THE SLOWEST MACHINE (USER 2026-11-20:** *"1-2 hours should
    be the maximum even for this slow machine."*). 2026-11-20 a 12-thread / 10.9 GB box held the lease
    3 h 41 min with two sessions waiting: 19 min rebase, an 87 min Release build (swapping), 61 min of PGO
    built only so smoke could use it, and 49 min of smoke. So under the lease: build Release only and run
    smoke on it (`MTG_PGO=0`). Never add a stage that the landing does not need: no PGO build (only the
    generators need it, and they build it themselves), no overnight tier, no A/B. Run those after `land`,
    or before you take the lease, never while other sessions are waiting on you.
  * **ON A SLOW MACHINE, JOIN AT MOST ONCE EVERY 4 HOURS (USER 2026-11-20:** *"Let's keep the 4-hour window
    for this machine. If we are going to hold up the queue it should be quite infrequent."*). The slow box is
    the 12-thread / ~11 GB laptop (`nproc` 12, `free -g` ~10; a full Release build there is ~20+ min of
    TurnSolver.cpp alone). Sessions on it keep the old rhythm: commit locally, and `join` the queue at most once
    per 4 hours from that session's last `land`, so its long leases are rare. A push that touches no gated
    path skips the queue and holds nobody up, so it does not count. A fix for something breaking other
    sessions is exempt: `join --urgent`. If a validation will not fit in 2 h on your box, `requeue` and say so, rather
    than holding the queue.
  * **What skips the queue:** a push that touches no GATED path goes straight to the shared branch,
    because it cannot make anyone rebuild. GATED = `src/ test/ decks/ cmake/`, the build files, and every
    `scripts/`/`tools/` file the build or a tier can reach. That last set is COMPUTED from the pushed commit
    (`push_queue.py closure` prints it), not listed by hand, so a tier that starts calling a new script
    gates that script automatically. **The invariant (USER: *"We do need to be careful that this invariant
    holds going forward ... if it doesn't it needs to be flagged and addressed"*):** an ungated push can
    never change what the build produces or what a tier reports. If you find a tier or the build reading
    something the closure misses (a path built at run time, an env-named file), that is a defect: flag it
    to the USER and fix `tier_closure` in the same change. `test/push_queue_test.py` covers the
    mechanism. **The one deliberate exemption is `references/`:** a user reference is never delayed (play
    server hard rules). A reference that lands during someone's validation is replayed by the next tier
    run, and one that stops replaying is the agent's to fix.
  * **Enforced by a pre-push hook** (`.githooks/pre-push`, `core.hooksPath=.githooks`, set by `join` or
    `push_queue.py install-hook`): a gated push to the shared branch that does not come from `land` is
    refused. Never bypass it; a clone of the repo needs the hook installed before its first push.
  * **Subagents do not push the shared branch;** the parent session does. Put this in every brief.
  * **Other branches are exempt:** `wip/*`, `backup/*` and personal branches may be pushed whenever needed.
  * **THE QUEUE COVERS ONLY `phase-1-2-deck-analyzer`, AND WORK ON YOUR OWN BRANCH STAYS THERE (USER
    2026-12-04).** The user's words: *"you don't need to wait for the push queue if you are using your own
    branch"*, *"if anything it makes it worse for others for no reason to do this"*, and *"we shouldn't be
    using the shared branch for this work."* Experimental or in-progress work streams (for example the
    control-mode / 1v1 duel work on `feature/control-mode` and `wip/*`, and fixes made for them) live on
    their own branch: push it directly, with no queue, and carry fixes between your own branches by
    cherry-pick/rebase. Do NOT land such work on the shared branch just to share a fix with yourself: every
    gated landing costs every other session a rebase, rebuild and re-smoke, and buys them nothing. 2026-12-04
    an agent queued a memory fix and a sound search cut onto the shared branch only so its own control
    branches could use them. Land on the shared branch only an integrated result meant for everyone.
    **One queue per shared branch:** if another branch ever becomes shared, it gets its OWN queue branch
    (`MDT_SHARED_BRANCH` and `MDT_PUSH_QUEUE_BRANCH` in `scripts/push_queue.py` are set together, e.g.
    `push-queue-<branch>`). Never point two shared branches at one `push-queue`: a session landing on one
    branch would hold up sessions landing on the other.
  * **A fix for an issue that is CAUSING TROUBLE FOR OTHER AGENTS goes right behind the current head**
    (USER 2026-11-18: *"Any issue that is causing trouble for other agents is an exception and CI failures
    are an obvious one."*): `push_queue.py join --urgent`. Examples: red CI on the shared branch, a broken
    build or failing tier that other sessions inherit on rebase. Land ONLY the fix in that turn (rebase so
    it goes first) and re-join for the rest.

- **After pushing platform-sensitive code, WATCH CI and report the Windows result.**
  `.github/workflows/build.yml` builds on **windows-latest** on every push
  (any branch) that touches `src/**`, `test/unit/**`, `CMakeLists.txt`, `CMakePresets.json`,
  `cmake/**`, `build.*`, `play.*`, or `tools/play/**`. You cannot verify MSVC from the Linux
  container, so CI is the only Windows signal — and **push CI notifies, it does not block**
  (required status checks exist only on PRs, and this repo works on shared branches). It is
  therefore on YOU to look:
  ```
  gh run list --branch "$(git rev-parse --abbrev-ref HEAD)" --limit 3   # the just-pushed run's id
  gh run watch <id> --interval 60 --exit-status # run THIS in the background (it blocks until the run lands)
  gh run view --log-failed                      # on a red run
  ```
  **Always pass `--interval 60`.** `gh run watch` polls every 3 s by default, which is well over a thousand
  API calls per CI run, and GitHub's 5,000/hour limit is SHARED by every session and agent on this machine
  (they all authenticate as `dtippett-bot`). 2026-11-13: the limit hit 0 mid-watch (HTTP 403) and the watch
  died without a verdict. After a 403, check `gh api rate_limit --jq .resources.core` and wait for the
  reset rather than retrying.
  **CI never cancels a running build (USER 2026-11-19):** `cancel-in-progress: false` -- the running build
  finishes and at most one run waits behind it per branch (a newer push replaces the WAITING run), so a
  burst of pushes cannot build a backlog. A run you watch may therefore show as cancelled while it is
  still queued; the next one covers your commits.
  **Do NOT wait on CI (USER 2026-10-21: *"we could also not wait on CI, but still check the result when it
  finishes. It rarely fails after all."*).** Start the watch in the background and carry on: never hold a
  landing, a report or the next step for it. Report the per-OS outcome when it lands; if it has not landed
  by your closing message, say it is still running and report it when it does. **A red run is the exception:
  pivot to it at once** and fix it before going on (*"if it does fail then we should pivot and fix it, but most
  of the time not waiting should save us time."*). Do NOT rely on email: pushes
  authenticate as `dtippett-bot`, so GitHub's failure mail goes to the bot's mailbox, not the
  user's. Agents run Linux builds and regression checks locally; the CI job checks Windows.

- **WORKTREES LIVE UNDER `.claude/worktrees/` (the persistent host mount), NEVER `/tmp` (user
  directive, 2026-10-06).** `/tmp` and `/workspaces` are the container's overlay filesystem: a
  stopped or replaced container takes them with it. Only the repo itself
  (`/workspaces/MagicDeckTester2`, a 9p mount of the host folder) survives, so a worktree is
  retrievable later ONLY if it is under the repo: `git worktree add .claude/worktrees/<name> ...`
  (gitignored; the agent harness already uses it). The user's words: *"having a location where they
  can be retrieved is important as sometimes the container is stopped or even replaced."*
  * **What it cost:** on 2026-10-05 another agent ran the play viewer from a worktree under `/tmp`;
    the hand-played references it saved were lost with the container. The viewer now refuses to
    start from a temporary root (`c7487fb9`), but that guard covers the viewer only -- a worktree
    holding unpushed commits or uncommitted edits under `/tmp` is just as exposed.
  * **Recreatable output goes on the build VOLUME; everything persistent STAYS on the Windows drive
    (USER ruling 2026-10-15, after the 9p mount died twice).** `build.sh` makes a worktree's `build/` a
    symlink into `<primary>/build/wt/<worktree>` on its first build, so binaries cannot SIGBUS and
    compiles stay off 9p. Long ad-hoc batches run staged on the volume via `scripts/vol_stage.py`;
    `--publish logs/<dir>` copies the results back where the user can see them. The repo, references and
    generation artifacts (value-leaf queues, keep journals) stay on the Windows drive -- do NOT propose
    moving them (*"I lost references to that before so I would rather persist the changes"*). See
    `docs/design/repo-mount-failures.md`.
  * **Clean up occasionally, but only what has NOTHING TO ADD** (the user's words: *"we probably do
    want to occasionally clean them up if there are old outdated worktrees with nothing to add"*).
    `python3 scripts/worktree_audit.py` is the test, made explicit: a worktree is STALE only when it
    is clean (no modified/untracked files), every commit is on origin by hash OR on the main branch
    by patch (`git cherry`), no process is working in it, and it has not been touched for 2 days.
    Everything else is KEEP with the reason named. `--prune-stale --yes` removes STALE ones with
    `git worktree remove` (the branch stays; it is retrievable from the remote, which is what the
    test guarantees). Removing a worktree is destructive for whichever session owns it, so run the
    prune only when the user asks, and show the dry-run list first.

- **IRREPLACEABLE DATA STAYS ON THE HOST DRIVE; ONLY REGENERABLE CHURN GOES ON THE BUILD VOLUME (user
  directive, 2026-10-10).** In the devcontainer the checkout is a 9p/drvfs bind of the Windows drive:
  ONE connection shared by every container on the machine, and the Linux 9p client never reconnects.
  `build/` in the primary checkout is a separate ext4 Docker volume.
  * **What it cost:** on 2026-10-10 at 14:51 UTC the 9p mount went to `Input/output error` (the first
    symptom was SIGBUS in binaries executed off it) and stayed dead for ~7 h until the user restarted
    WSL/Docker. It took down BOTH containers, including the user's other generation. The load at that
    moment was ours: four agent worktrees each compiling into its own `build/` on 9p, binaries copied
    into worktree `logs/` and run from there, and two large batches. The user: *"incredibly
    disruptive"*.
  * **The remedy is a SPLIT, not a move.** The user rejected moving the repo off the host drive:
    *"not just switching this problem for another. If we do everything off Windows then we can easily
    lose it"* (the `/tmp` references loss is the precedent). The user's statement of the split:
    *"long runs and source where we need persistence stay on the Windows mount whereas easily
    reproducible things like binaries and per-game logs go in the container."* So:
    - **On the host drive (the checkout, worktrees under `.claude/worktrees/`) -- anything that must
      persist:** source, `.git`, uncommitted edits, references, docs, deck artifacts, and the
      persistent state of LONG runs (generation journals and their backups, resumable queues and
      checkpoints, frozen inputs), plus the final results and summaries of every run.
    - **On the build volume (`/workspaces/MagicDeckTester/build/`) -- anything easily reproduced:**
      compile output, every binary that is EXECUTED, and per-game logs and other in-flight batch
      scratch (manifests, `.out`/`.err` while a run is going). Copy the summaries back to the host
      drive when the run finishes. Losing the volume costs a rebuild and a re-run of the scratch;
      losing 9p pauses commits but no longer kills runs.
    - **When unsure, ask "can I regenerate this from the source in the checkout?"** Yes means the
      volume; no means the host drive. A journal is days of compute (see the GENERATION JOURNAL
      rule): it is never "scratch".
  * **It is gated for builds.** `./build.sh` in a linked worktree on 9p turns `build/` into a symlink
    onto `<primary>/build/wt/<worktree>` before anything compiles (an old 9p `build/` is renamed to
    `build.9p-old`, never deleted; `.git/info/exclude` hides both). Do not replace that symlink.
    The regression harness's run snapshot (`test/logs/<mode>/mtg.run`), its accept baselines and
    `test/snapshot_bin.sh` go through `harness_install_bin` (`test/lib/harness.sh`): on 9p the bytes
    land in `build/offmount/<path>` and the old path becomes a symlink, so every reader is unchanged.
  * **Not gated, so it is on you:** never copy a binary into `logs/` (or anywhere on 9p) and run it
    there -- use `harness_install_bin` or run it from `build/`; point per-game logs and batch scratch
    at `build/scratch/<who>/`; keep concurrent worktree builds to two.

- **Log/output directories go under `logs/` (or `test/logs/`), never the repo root.**
  Any script or command that writes game logs, batch output, or A/B scratch must
  target a subdirectory of `logs/` (e.g. `logs/fd_quick`), not a root-level
  `logs_*` directory. This keeps the repo root uncluttered. Both `logs/` and
  `logs_*/` are gitignored, so this is purely about tidiness, not tracking.
  In the devcontainer `logs/` is on the 9p host mount: a heavy run writes its in-flight scratch to
  `build/scratch/` and copies its summaries into `logs/` (rule above).

- **NEVER COMMIT SCREENING / CANDIDATE LISTS — they are not final lists (user directive, 2026-09-17).**
  A deck-screening or list-settling run produces many trial decklists (`<Deck>A`, `<Deck>B`, …). These
  are *scaffolding*, not decks. Do **not** create `decks/<Deck>X/` folders for them and do not commit
  their artifacts. `decks/` is for **shipping lists only**.
  * The user's words: *"we don't need the other versions anymore. Only the original and the new list
    should be present"*, and *"We shouldn't generally commit these lists as part of the process
    either. Because they are not final lists."*
  * **Why it matters beyond tidiness:** `tools/play/server.js` `listDecks()` enumerates EVERY
    directory under `decks/` as a selectable deck, so eight screening candidates become eight bogus
    entries in the play viewer's dropdown, indistinguishable from real decks. It cost a cleanup and a
    1.1 GB disk reclaim on 2026-09-17.
  * **Where trial lists DO belong:** keep them under `logs/` (gitignored) for the duration of the
    screen — `scripts/deck_compare.py` already pools its apparatus under `logs/deckcmp/<Deck>/`.
  * **When a list IS adopted**, it lands in `decks/<Deck>/` and its predecessor is archived as
    `decks/<Deck>/v<N>-<slug>/` (the `CritterLifegain/v1-thune4-basilica`, `Mirrorwing Dragon/
    v1-twinflame-anger` convention). **Move that list's references too** —
    `references/<Deck>/v<N>-<slug>/` — because a reference belongs to the list it was played on
    (server.js: `refsOnArchivedList`). Leaving them at top level silently credits the OLD list's
    hand-played games to the NEW one and lends it a green bench it never earned.

- **A GENERATION JOURNAL IS DAYS OF COMPUTE AND THE ONLY COPY — COPY IT ASIDE BEFORE YOU RUN
  ANYTHING NEAR IT (user directive, 2026-10-02).** The user's words, after the loss below:
  *"we need to absolutely stop this from EVER HAPPENING AGAIN"*, and on the remedy: *"Disk space is
  cheap. Losing work like this is extremely expensive."*
  * **What happened.** A 350 MB / 5.58M-record Fungus candidate-b keep journal was destroyed by
    launching `mullgen.sh run` with the **wrong recipe**: the journal was rolled at `fast` (**R=30**),
    the run was launched as the default `complete` (**R=40**). The in-engine resume gate refused it
    exactly as designed — and the refusal then **truncated** it, ten minutes later, behind bucket
    discovery, into an append-mode `gen.log` nobody reads live. Journals are gitignored, so there was
    no second copy anywhere. Unrecoverable.
  * **`MTG_KEEP_RETAIN_FOREIGN` DOES NOT COVER THIS, and assuming it did is what made the mistake.**
    It admits a foreign **play digest** only. The resume gate is a short-circuit chain —
    `bucket_fp && deck_fp && seed_base && K && max_mull && equiv_seed && R && PlayIdentityAllows(...)`
    — so a mismatched **R** fails several links *before* the check that flag overrides, and the flag
    is never consulted. **Read the journal's own header first** (`head -c 1200 <journal>` prints all
    of K, R, bucket_fp, deck_fp, play_digest, commit, depth, budget_ms, max_mull, seed_base) and
    **match the recipe to its R: `fast` = 30, `complete` = 40.**
  * **A gate refusing is NOT proof the artifact is dead — read WHICH field refused.** Here it was
    resumable; just not by the recipe that was asked for.
  * **The mechanical protections now in place (do not rely on them instead of the rule above):**
    `mullgen.sh run` copies any existing journal aside *before anything runs* and **refuses to start**
    on a recipe/depth/budget mismatch, naming the recipe that would resume it; the generator writes
    **automatic rolling backups** (`.journal.bak1`/`.bak2`, `MTG_JOURNAL_BACKUP_S`, default 900 s) so
    a loss is bounded to minutes; and the resume gate now **renames a rejected journal aside instead
    of truncating it**, exiting rather than truncating if that rename fails.
  * **The agent-side rule that still matters, because tooling cannot cover every path:** before any
    command that could write near an irreplaceable artifact, **`cp` it aside first**. One inode
    operation against days of compute is never a close call. And **`MTG_KEEP_RETAIN_VERIFY` is
    diagnostic-only** — it returns *before* the journal is opened, so it must never be set on a real
    generation run, and it cannot serve as a cheap pre-flight because it sits behind discovery.

- **Each deck lives in its own folder under `decks/`, not the repo root.** The
  per-deck folder layout is `decks/<name>/` holding the decklist
  (`decks/<name>/<name>.txt` or `.cod`) plus its generated profile
  (`decks/<name>/<name>.profile.json`) and sibling models (`.value.json`,
  `.eval.json`, `.keepmodel.exhaustive.profile.json.gz` + `.raw.json.gz`). The
  analyzer writes the profile next to the deck (directory-relative), and the
  engine resolves every sibling model directory-relative off the profile path.
  Reference decks by their folder path (e.g.
  `scripts/analyze_deck.py decks/<name>/<name>.cod`); the regression harness's
  `DECK_FILE`/`DECK_PROF` maps in `test/regression_cases.sh` already point there.
  See `docs/design/per-deck-folder-layout.md` for the layout rationale and the
  raw-artifact policy (commit the gzipped `.raw.json.gz`; never the uncompressed
  raw — it's gitignored).

- **Reference games under `references/` are COMMIT-ONLY — never revert, discard,
  overwrite, or delete them.** The files in `references/<deck>/claude_s*_gi*.json`
  are user-owned, hand-played ground-truth games that represent real work the user
  saved deliberately. An agent may ONLY *commit* them (to protect them from loss);
  an agent must NEVER run `git checkout` / `git restore` / `git reset` / `git clean`
  or any other command that discards changes to a file under `references/`, and must
  never overwrite or delete one. If a reference shows as modified or untracked in
  `git status`, **commit it** — do not revert it, and do not assume a change was
  accidental (the user may have re-saved it via the play viewer). Only the user
  decides to change or remove a reference. This rule exists because reverting a
  re-saved reference already destroyed unrecoverable user work once.
  **A reference that stops replaying is the AGENT's to fix, never the user's to re-save** (user
  directive, 2026-10-06: *"I shouldn't need to re-save a reference. It is up to you to fix it if the
  reference broke."*). A play-drift / board-diverged / enum-gap / shuffle-dead reference is a defect
  in the engine or in the replay checker: root-cause it and make the recorded game replay again.
  Never list "user re-save" as an owed item or a remedy.

- **Deferred work goes in `docs/design/`, not private agent memory.** If a
  project, plan, or idea is *deferred* — i.e. not being worked on right now — write
  it as a self-contained `docs/design/<name>.md` (see `mana-source-reservation.md`
  for the shape). The deferral is the sole trigger: do NOT reason about whether
  another agent will need it — a deferred item belongs in git and is available to
  everyone by default, because per-agent memory is not shared between agents or
  machines. Keep such docs standalone (no references to any agent's private notes).
  Private memory is only for a single agent's own continuity across compaction / a
  new session (personal working prefs, resume hooks), never for parking deferred
  project state.

- **Checkpoint active long-running work in the repo.** Keep one short, task-specific
  file in `docs/design/` with the last completed stage, current source/build state,
  running command and output paths, unresolved findings, and exact next steps.
  Update it after milestones and before starting long runs; do not wait for a
  compaction prompt. After compaction or a new session, read that file and verify
  the current files and processes before resuming. This is shared project state,
  so both Claude and Codex use the same checkpoint. Commit and push the checkpoint
  before moving work to another machine.

## Coding Conventions Skill

Before **adding or changing an env flag (`MTG_*`), a debug toggle, or an A/B lever**, read
`.claude/skills/coding-conventions.md`. The one-line version: every boolean flag is read via
`EnvOn("MTG_X")` / `EnvOn("MTG_X", true)` from `src/core/EnvFlags.h` — `=0` always means off,
`=1` always means on; never write a presence-only `getenv(...) != nullptr` truthiness read
(that convention once made `MTG_X=0` mean ON and silently corrupted an A/B arm). Flags read
by both executor and rollout get one shared reader in `src/ai/EngineFlags.h`.

## MTG Rules Skill

This project has a custom skill at `.claude/skills/mtg-rules.md` that **all agents working in this repository must use**. It is the authoritative reference for both MTG rules correctness and implementation patterns.

The skill is not an invokable slash command. Access it by reading the file directly:

```
Read `.claude/skills/mtg-rules.md` and [answer / implement / review] ...
```

It covers four modes of use:

| Mode | Example prompt |
|------|---------------|
| Rules question | "Read the skill and answer: how does the legend rule work?" |
| Code review | "Read the skill and review this implementation for rule violations." |
| Build guidance | "Read the skill and give me patterns for implementing the stack." |
| Card implementation | "Read the skill and implement this card: [oracle text]" |

### When to consult the skill

- **Before implementing any MTG game mechanic** — read the skill for correct data models and patterns; do not implement from memory.
- **Before implementing any specific card** — read the skill and provide the card's oracle text to get the correct ability type, timing, and targeting structure.
- **After implementing any MTG logic** — read the skill and review the code for rule-violation bugs before committing.
- **When a rules question arises during development** — read the skill rather than relying on training data; edge cases (layer system, state-based actions, replacement effects) are subtle.

### Key correctness areas the skill covers

The skill contains detailed rules and implementation guidance for the areas most commonly implemented incorrectly:

- Stack resolution and priority passing
- State-based actions (must run after every event, not just end of turn)
- Combat damage assignment including trample + deathtouch interactions
- Summoning sickness tracking across turns
- Zone transitions (objects become new objects when changing zones)
- The layer system for continuous effects
- Triggered vs. replacement effects (replacement effects do not use the stack)

## MTG AI Skill

This project has a second custom skill at `.claude/skills/mtg-ai.md` covering the AI engine: decision-making, board evaluation, game logging, and deterministic seeding. It builds on top of the rules skill.

Read it before implementing any AI decision logic, the game log format, the shuffle/seeding system, or opponent behaviour.

```
Read `.claude/skills/mtg-ai.md` and [implement / design / review] ...
```

| Mode | Example prompt |
|------|---------------|
| AI decisions | "Read the skill and implement the spell selection logic for the goldfishing AI." |
| Game logging | "Read the skill and implement the game logging module." |
| Seeding | "Read the skill and implement card numbering and deterministic shuffle seeding." |
| Phase 2 planning | "Read the skill and outline what changes when we add a real opponent." |

### When to consult the skill

- **Before implementing any AI decision point** — read the skill for the heuristic ordering and evaluation approach.
- **Before designing the game log format** — the skill specifies the required structure and disk-cleanup policy.
- **Before implementing shuffle or random event logic** — the seeding contract between d1 and d2 is non-obvious; read the skill first.
- **When considering Phase 2 (opponent AI)** — the skill flags where encoded logic becomes impractical and prompts a discussion.

## Deck Analysis Skill

When the user asks to **analyze a deck**, **add a new deck**, or **run the simulator on a deck file**, read `.claude/skills/analyze-deck.md` first. It describes the full three-stage workflow:

1. **Coverage check** — run `scripts/analyze_deck.py --coverage-only` to find missing cards and implementation gaps
2. **Implement & review** — use the MTG Rules skill to implement missing cards, review each one, write to `cards.json`
3. **Analyze** — run `scripts/analyze_deck.py` to build and run the C++ simulator

This workflow requires no external API calls — all generation and review happens in the conversation.

## Regression Testing Skill

When the user asks to **run regression tests**, **smoke/overnight test**, **A/B a change**, **update/rebaseline ground truth**, or **add a deck to the test suite**, read `.claude/skills/regression-testing.md` first. It is the authoritative guide for the `test/` harness.

```
Read `.claude/skills/regression-testing.md` and [run / accept / A/B / extend] ...
```

Key points it covers: the three modes (smoke < 15 min, regression < 45 min, overnight < 8 h) with disjoint seeds; reading the `<games_won>/<avg_win_turn>` fingerprint and per-case logs/timings; the **accept flow** (`regression.sh <mode> --accept` promotes an inspected run into ground truth — never hand-edit or re-run to regenerate); using the suite itself as the A/B harness; and how to add a deck within the shared per-mode time budgets.

## Heuristic Optimization Skill

When the user asks to **optimize / tune / improve a decision heuristic**, **try different orderings or weights**, or **make a decision empirically "searched"** (offline variant testing, not in-play search), read `.claude/skills/heuristic-optimization.md` first. It is the authoritative guide for AI-driven, empirically-measured optimization of the engine's judgment heuristics — the choices the in-play search can't cover (mana-source tap order, cast order, attack/block shortcuts).

```
Read `.claude/skills/heuristic-optimization.md` and [propose variants / sweep / adopt] ...
```

**Rule 0 it enforces:** this is for HEURISTIC judgment (no correct answer, only measurably-better), NOT correctness/modeling bugs — if the engine models a card or rule wrong, that is a bug to fix against the MTG Rules skill, not a heuristic to tune. The skill drives the loop: AI authors motivated variants, exposes them behind a temporary runtime selector, sweeps the regression suite (train seeds) for win%/avg-win-turn, validates the winner on held-out (overnight) seeds, **reports the decision to the user**, and adopts only on approval — in the archetype provider, never the root. The value proposition: the alternative is a human inventing every ordering/constant; here AI proposes and the harness decides. Its worked example (measurement refuting an intuitive "rank Grove last" simplification) shows why you measure instead of assume.

## Value-Leaf Skill

When the user asks to **build / generate / regenerate / evaluate / adopt a value-leaf (value sidecar)
model** for a deck, read `.claude/skills/value-leaf.md` first. The value leaf is a learned O(1)
evaluator that replaces the search's horizon rollout.

```
Read `.claude/skills/value-leaf.md` and [build / measure / adopt] the value leaf for <deck> ...
```

**The whole interface is one command** — `bash scripts/valueleaf.sh run decks/<Deck>`
(and `status decks/<Deck>` for progress). It handles a brand-new deck and a regeneration identically,
runs all five phases pooled, resumes incrementally, and never stops for a decision: it adopts a leaf
that is cheaper and not notably worse in the run's checkout (uncommitted), leaves anything else staged
for the user, and records every such call in `<queue>/DECISIONS.txt` (USER 2026-10-11).
**Do not hand-roll the phases and do not add knobs**: there is ONE route (incremental batching, no
condemnation at d<=5, profile always attached), fixed inside the script. Hand-rolling is how the
profile-less-measurement bug, the silent H-cell perf cliff, and a run stuck at 3 of 24 cores all
happened. Rule 0 it enforces: generate on ONE frozen commit (artifacts are
engine-state fingerprints). Two traps it documents: sidecar PRESENCE activates the hybrid in play
(`enabled: false` is NOT off — ship a rejected model as `<stem>.value.DISABLED.json`), and the
H-cell ladder is guarded on the sidecar EXISTING, so a missing model silently costs 1.35–84.8x.

## Deck-Combination Screening Skill

When the user asks to **compare deck combinations / ratios / counts**, **try N of card X instead of
M**, **A/B a card swap within an already-implemented pool**, or **screen deckbuilding changes
quickly**, read `.claude/skills/deck-screening.md` first. It is the authoritative guide for the
per-COMBINATION loop, as distinct from adopting a combination as a deck (hours, via
`mulligan-profile.md` + `value-leaf.md`).

```
Read `.claude/skills/deck-screening.md` and [screen / floor-check / interpret] ...
```

**The whole interface is one command** — `python3 scripts/deck_compare.py <spec.json>` (plus
`--preflight` for the checks that need YOU, `--with-floor <tags>` to bracket the apparatus bias in the
same batch, and `--confirm <tag>` to re-measure a multi-arm screen's winner on held-out seeds). **Rule 0 it enforces:** do NOT regenerate per-deck artifacts per combination — every arm
shares ONE apparatus, which is not a cheap approximation but the *better* measurement (sharing one
keep table halves the se). Its traps: the deck's `profile` must be attached to the measurement **and**
to any keep-table generation **and** on the table-drop path (a profile-less gen silently fits the
table to a deck we do not ship — it merged a mana source that provably cannot cast the deck's key
artifact), and `t` alone settles nothing — an effect must clear the measured bias floor.

**Introducing a card the deck has never held is in scope, and it is where the AI's work is.** The
driver refuses a card that is not in `cards.json` or whose implementation has gaps, and prints the
`analyze-deck` + `mtg-rules` route; it then pools a `card_scores` entry for the new card
automatically, because an unscored card is scored as an *empty slot* and that penalty falls only on
the arm that plays it. What no guard can do is notice that the engine models one side of a comparison
more completely than the other (a `[bracket note]` in a card's `oracle_text`) — say so in the report.

## Deck-Update Summary Skill

When the user asks to **compare a deck's current list against the version it replaced**, to **summarize
how a deck changed between v1 and now**, or for **a write-up of what a list adoption actually bought**,
read `.claude/skills/deck-update-summary.md` first. It is the retrospective measurement — two lists that
each already shipped, one pooled batch per format, one document page per deck. Distinct from
`deck-screening.md` (which compares *candidate* lists against a SHARED apparatus to decide what to
adopt) and from the adoption pipeline; nothing here regenerates an artifact. **Two outputs every time**
(USER 2026-10-18): the full document in `docs/design/`, and a condensed one-page-per-section printable
summary in `docs/deck-update-summaries/` (`<name>.md` rendered to `<name>.html` by
`scripts/md_to_print_html.py`).

**Rule 0 it enforces:** each arm plays with **its own** shipped apparatus out of its own directory
(`decks/<Deck>/v1-<slug>/` carries a full profile + value sidecar + keep table), which is the right
pairing for "did the deck get better" **and** a deliberate confound that the document must state. Its
traps: the pairing contract needs **both** `seed = BASE+off` and `game_index = off` or the arms silently
unpair; `provider=` must be verified identical across arms, because an edited list can cross an
archetype signature and swap the heuristics under one arm; a 50-game probe over-estimated per-game cost
by **5x**, so re-project off the first real block; `max_turns` must be validated per format before
spending the run (2HG's 30 team life can push games past the horizon and turn the metric into a non-win
rate); and a format-sensitive result is explained from `cards.json` `parameters`, never the oracle text —
`attack_tokens_per_opponent` defaults to **true**, so *absence* of the key is the heads-scaling case.
Standard and 2HG are co-equal, and the format does reorder the gains.

## Mulligan Profile Generation Skill

When the user asks to **generate / regenerate / pool / A-B / adopt a mulligan (keep or bottom) profile**, or to **hand profile generation to the secondary machine**, read `.claude/skills/mulligan-profile.md` first. It is the authoritative guide for the **exhaustive bucketed mulligan profile** — the separate, expensive, hand-off-able mulligan stage (distinct from `analyze-deck`, which does cards/coverage/play).

```
Read `.claude/skills/mulligan-profile.md` and [feasibility-check / generate / merge / A-B / adopt] ...
```

**Rule 0 it enforces:** generate **late, on a frozen commit** — generation is expensive *and* commit-bound (the raw sidecar's `commit` fingerprint gates cross-machine pooling; a later play-logic fix invalidates prior sidecars). Only generate once cards are implemented, reviewed, and play is validated. It also covers the three mulligan tiers (defaults → low-R exhaustive keep → high-R exhaustive, static skipped), the feasibility pre-check, the multi-machine handoff/merge protocol (parity fingerprints + determinism handshake + seed allocation), and the clairvoyance-vs-R-noise attribution method.

**BOTTOMING IS ALWAYS ON. It is not a decision, and there is nothing to report about it.**
Generation bakes `bottoming_enabled=true` unconditionally and **there is no off switch** — every
keep table in the repo reads true. Do not describe shipping a profile with bottoming on as a
choice, a departure from a default, or something the evidence "permitted": it is the only thing
that can happen. If a confounded bottoming A/B comes back bad, the response is **raise R or fix
the heuristic**, never disable bottoming. `mullgen.sh run` already runs both A/Bs and the artifact
check (which *fails* on `bottoming_enabled != true`) as one command, so this needs no agent
attention at all. The single exception is internal to the harness: `test/keepmodel_exhaustive_ab.sh`
uses `MTG_EXHAUSTIVE_BOTTOM` to isolate the halves — `KM_MODE=keep` pins it off on *both* arms to
measure keep alone. That is the harness's business, not a knob to reach for.
*(This paragraph replaces a stale "ships off until a validated high-R run" summary that outlived
the policy by months and caused a shipped adoption to be hedged as though enabling bottoming had
been an agent's call.)*

## Claude-Play Runner Skill

When the user asks to **run the claude-play oracle / claude runner**, **have Claude play a deck**, or **sweep games with an external agent to find bugs/misplays**, read `.claude/skills/claude-play.md` first. It is the authoritative guide for the opt-in `--claude-play` protocol. The protocol name is historical: the sweep is model agnostic. **The sweep's driver MATCHES THE PARENT AGENT (USER 2026-11-11): a Claude session spawns Claude agents, a Codex session spawns Codex agents.** The user's words: *"whatever the parent agent is should spawn the same type of agents to do the play sweep"* -- the user switches between the two as either runs low on budget, so the type the user is talking to is the one with budget. Record the actual driver as `Codex-play sweep` or `Claude-play sweep`; an explicit request for one model still requires that model.

```
Read `.claude/skills/claude-play.md` and [play / sweep / verify a flag] ...
```

**Rule 0 it enforces:** always read the *deck's* cards from `src/cards/data/cards.json` (mana cost, P/T, oracle text, parameters) before reasoning about or flagging any card — Claude's card recall is unreliable, and unverified flags are usually card-data mistakes. It also covers the stateless-replay protocol (`--choices`/`--reveal`, exit-70 decision dumps), how to play competently, what counts as a real bug flag vs a false positive, and how to run a sweep comparing Claude to the search.
