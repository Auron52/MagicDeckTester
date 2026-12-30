# PRIMARY and pending three-deck integration

ROOT owns this integration under the active shared deck-work goal. Stage: **preparing an isolated candidate; no build, runtime or acceptance**. Existing ROOT ownership/completion/two-hour monitoring and same-Codex standby remain active through the shared handoff.

Objective: preserve PRIMARY's Cipher fixes, single-spell viewer sequencing, user references and personal history while preparing the pending Planeswalkers/Curses/Triple Triad implementation for later integration. Use a new personal worktree and linear cherry-picks; never replace PRIMARY or the frozen baseline tree with the other's files wholesale.

Inputs:

- PRIMARY source `9e7482b19a5654f4c099d69491488393811a5ffb`; preparation parent `446e67c1bd` plus this documentation checkpoint. Cipher source commit `98bc291f16` and ordinary viewer plan sequencing `90bb93d0db` must remain ancestors and retain their behavior.
- Frozen W4 HEAD `81534bc0ffab096267c08c6d62a2b8c706ac1707`, source `61ec964d9cba4a29bb6a5cef1339f92a7d23d533`. Its active S3 generation and exact files remain untouched.
- Common ancestor `65d037`; W4's implementation starts with `00c515c197`. Later non-documentation corrections are identified from the actual chronological commit/path inventory before application.
- Candidate path `.claude/worktrees/primary-three-deck-integration-20261230-codex`, branch `codex/primary-three-deck-integration-20261230`. ROOT alone writes it. No process started there yet.

Next action: create that worktree from the committed PRIMARY checkpoint, apply W4's implementation/correction commits serially, inspect conflicts and record exact outcomes. Apply source-related tests/scripts and deck definitions with their originating changes. Historical profiles/ledgers carried by a cherry-pick are inherited development evidence, not accepted final integrated artifacts. The accepted final profiles are still owed by the separate S3/archive/adoption chain.

Read `.claude/skills/mtg-rules.md` and `mtg-ai.md` when reviewing shared core/search changes. Resolve overlaps explicitly, preserving both intended behaviors; a successful textual apply is not functional verification. Do not add heuristic choices in the engine, mana-allocation game-search branches or compatibility shortcuts to conceal a conflict.

This preparation does not release a second engine/build during S3. After source integration, review the actual combined diff and exact source identity. A later separately admitted build must use `./build.sh`, then verify focused Cipher tests, all fifteen Cipher scenarios, strict saved references, viewer decision/priority/sequence contracts and applicable three-deck gates. Current-source ordinary PGO is required before long integrated-source runs. W4-only proofs never acquire an integrated-source fingerprint by relabeling.

PRIMARY stays on its current personal branch and the viewer stays PID749450/start10229910 with the active game's pin untouched. Do not stage or revert the user's `test/ref_bench.json`, `build.lock`, `run4.pid`, or untracked PRIMARY `decks/Curses/` and `decks/Planeswalkers/`. References remain commit-and-push-only in PRIMARY. Other agents' worktrees and ledgers are outside this candidate's write scope.

Shared landing remains ROOT-owned through the queue on `phase-1-2-deck-analyzer` after the required W4 gates; candidate preparation itself grants no landing permission or gate credit. Future PRIMARY adoption must preserve personal history and use tested actual combined artifacts. See [the active workflow](codex-active-state-20261229.md) for S3 commands, native collectors, timers and all remaining stages.
