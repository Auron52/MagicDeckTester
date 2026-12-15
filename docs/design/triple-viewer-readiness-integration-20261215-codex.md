# Triple Triad viewer integration — isolated current source

## Objective and ownership
Prepare a reviewable Triple Triad viewer integration on exact Coin candidate
`ab6793322`, preserving current Coin/CMC/Donate engine and PRIMARY viewer safety.
Root `/root` is the explicit same-type standby and sole final landing/deploy owner;
active integrator `/root/triple_viewer_integration` has repository/tool access.
Concrete Codex goal is ACTIVE. Active-turn timer initially cell4 (60s), replaced
below with a 25-minute progress notification. No closed-host wake guarantee exists.

## Stage and restrictions
Inventory/source integration only. Root's Coin PGO625290/625379 completion2116
must finish and be reviewed before ANY engine, compiler, analyzer, binary probe,
or engine-spawning test starts. No mulligan/value-leaf/artifact generation.
No viewer from linked worktrees; root handles actual PRIMARY viewer deployment.
No changes to PRIMARY `build.lock`, `run4.pid`, untracked Triple Triad input or
other agents' files. Never delete/move references or remove/prune/reset worktrees.
Only this WIP branch may be pushed; never use shared push queue.

## Provenance and scope inventory
Base `ab6793322`, source `e9c42b3882477bd3afcfa90235f7724f636b6e6b`.
Worktree `.claude/worktrees/triple-viewer-readiness-codex`, branch
`wip/triple-viewer-readiness-codex`.
Historical Triple source: core `58e1eb95a`, final correctness checkpoint
`b77410c842`. Import selected engine/UI/test/card data plus the tracked Triple
input; exclude huge logs, references and historical broad ledgers.
C1 `1ad5385c4`, C2 `651a6de4d`+test fix `6c7cfe1ff`, C3 `1f7ed019d`,
C4 `2ca412308`, C5 `5156a2bd3`, budget ownership `724a37eaf` are NOT ancestors
of the Coin base. Each is reviewed/applied separately, preserving independent
review boundaries. Post-core correctness fixes must include the final grouping
revision `b77410c842`, never stop at intermediate `519e17078`.

## Evidence and next action
Read CLAUDE.md and applicable authoritative skill sources; existing oracle/card
correctness and historic native evidence are provenance only, not current-source
validation. Worktree creation completed normally (session57447).
Next: integrate C1..C5, scoped core patch, and necessary post-core correctness;
resolve conflicts against current source without wholesale file replacement.
No engine/compiler/test processes owned here. Root owns Coin PGO and all PRIMARY
files. Existing Triple/Orchard worktrees belong to other agents and are read-only.

## Integration checkpoint A
C1 `cfa974dae`; C2+CI fixture `0c5875bdc`; C3 `9a9997988`;
C4 `ec8b45634`; C5 `d5f730171`. All applied without conflicts.
Scoped core patch from `58e1eb95a` has 80 paths, excluding all historical logs,
references and design ledgers. `scryfall_reference.json` semantic changes are
exactly four new cards; removed historical wholesale Unicode escape churn,
leaving 36 inserted lines and retaining current reference additions.
Only core conflict: three TurnSolver regions. Kept current HorizonM1 fold plus
new native-priority declaration; kept current Coin Fiery payoff milestone list
and use the new physical `source_card` for hand/top/exile uniformity; retained
native completion catch before the current RolloutTurnDepth declaration.
Coin memory-bound menu implementation and latest PRIMARY UI additions applied
cleanly. `git diff --cached --check` passed. These are static merge observations,
not native verification. Next: post-core correctness and scoped static checks.
