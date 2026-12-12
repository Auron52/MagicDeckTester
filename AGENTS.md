# Repository instructions

Read `CLAUDE.md` in the repository root before working in this repository and follow
its repository instructions. It is the shared, authoritative instruction file for
both Claude Code and Codex.

The authoritative skill documents are `.claude/skills/*.md`. Read the applicable
source document before following a workflow. Codex discovery entrypoints under
`.agents/skills/` point to those files; they do not duplicate the workflows.
After adding, renaming, or updating a skill's introduction, run
`python3 scripts/sync_codex_skills.py` and include the entrypoint changes with it.

Claude-specific tool names describe capabilities: use the equivalent available
Codex tools. The external-play correctness sweep (the historically named
`--claude-play` protocol) is driven by agents of the SAME type as the parent
(USER 2026-11-11: "whatever the parent agent is should spawn the same type of
agents to do the play sweep"): a Codex session spawns Codex agents and records
the sweep as Codex-play; a Claude session spawns Claude agents. The user switches
between the two when one runs low on budget. An explicit user request for a
specific model still requires that model; do not silently substitute another.

## Codex continuity for long work

Every Codex agent that owns repository work MUST set a timer and arrange a
same-type backup agent before starting substantive work. This is a
work requirement, not a promise that a detached shell command will wake a closed
conversation.

Every Codex agent MUST also create or resume a concrete Codex goal for its
repository task before starting substantive work. Keep it active through the
handoff and verification stages. Mark it complete only when the objective is
actually achieved; a status update, a running process, or the end of a turn is
not completion. A backup taking over must resume the same objective and record
the takeover in the handoff.

1. Write a git-tracked handoff in the task's ledger or design document: objective,
   current stage, exact commands and process IDs, completed evidence, next action,
   and files that belong to other agents. Update it after each material change.
2. Arm a status timer that checks ownership and progress at least every 30
   minutes while the task is open. For each long process, also arm a completion
   waiter and the separate recurring two-hour status timer required by
   `CLAUDE.md` for overnight work. Verify that each timer and waiter actually
   exists. Check the run on each fire and start its next stage.
3. Spawn a standby **Codex** agent with the handoff path and explicit instruction
   to check the owner's status at least every 30 minutes and take over when the
   owner has ended or become inactive while the handoff still shows work to do.
   Check that it has repository/tool access and acknowledges the assignment. Keep one active
   owner at a time to avoid conflicting writes or duplicate large runs. On
   takeover, the standby becomes the owner and must arm its own timer and arrange
   a replacement standby before launching long work.
4. If the host cannot provide a verified timer, watcher, or backup that survives
   the relevant failure, say exactly which guarantee is unavailable. Keep the
   current turn active and work to completion; do not present a background job or
   an idle standby as an autonomous overnight continuation.

When a user asks why work stopped, resume from the handoff immediately. Do not
substitute a progress summary for the remaining authorized work.
