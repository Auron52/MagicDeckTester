# Cantrips implementation handoff — 2026-12-22

Objective: implement and verify Stage 2/3 of `analysis-Cantrips.md`: all seven
missing cards, faithful shared mechanics, human choices and a dedicated provider.
Owner: Codex `/root/cantrips_integrator`; parent `/root` owns primary no-trade
validation and all Stage 4 onward work. One serial implementation writer.

Worktree: `/workspaces/MagicDeckTester/.claude/worktrees/cantrips-impl-20261222-codex`,
branch `wip/cantrips-implementation-20261222`, base `903205bd0`.
Parent confirmed checkout complete rc0 at 02:58 UTC. Primary stays untouched.
Concrete goal: thread `01a29ba7-32b0-7800-a6b2-ea260e94dd2a` (active).
Verified active-turn 30-minute timer: `functions.exec` cell 2.
Verified same-type standby: `/root/cantrips_integrator/standby`, acknowledged
repository/tool access and 25-minute monitor timer cell 5. Monitor only while
owner active; coordinate exclusive takeover with `/root` before writes.
Host cannot guarantee timers or standby survive a closed conversation; owner
keeps its turn active through this work rather than promising detached continuation.

Current stage: instructions/research read, source mapping in progress; no source
changes or builds yet. Primary ledger contains the seven live research drafts.
Pre-change provider: source review finds the present ten cards set no archetype
signature; final fallback is Generic. No profile exists yet. Runtime confirmation
and dedicated robust parameter signature remain required after implementation.

Build directory is symlinked to the unique ext4 directory
`/workspaces/MagicDeckTester/build/worktrees/cantrips-impl-20261222`.
Before build: `free -g`; then ONLY `scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh release ...`
with maximum 2 build jobs while primary regression runs. No raw cmake. No heavy
run without parent coordination; no PGO/profile/mulligan/value/full-regression.
Parent protected processes at checkout completion: regression PID 1217305;
Hinata DIAG PID 1238804. Never cancel them. No implementation process running.

Next: implement Opt scoped scry/fan/upkeep, Sleight mandatory chooser wording,
Talrand generic token metadata, own provider; then shared Portent/Manamorphose/
cast damage/Ring mechanics and meaningful tests. Run targeted build/tests,
live cost/field audits and coverage; report coherent commits to parent.

Ownership: all Cantrips code/data/viewer/tests/provider/implementation docs in
this worktree belong to integrator. Primary no-trade code/data/tests belong to
parent. Paused Donate worktree/references are outside scope. Never run a viewer
server from any worktree; protocol CLI is permitted. No shared push/merge/rebase;
own WIP branch push permitted after checkpoint. Preserve original 60-card list.

Standing USER rules: no game-search mana allocation branching; no greedy choice
inside searched window; only measured provider narrowing; no silent Tier 1–3
deferral. Follow authoritative `.claude/skills/` and `CLAUDE.md`. Subagent handoff
trigger is 250K context (not 150K); finish consistent step, commit and hand off
normally at 250–350K, never exceed 400K. Parent's initial brief and ledger hold
the exact research requirements; copy all USER rulings verbatim on actual takeover.
