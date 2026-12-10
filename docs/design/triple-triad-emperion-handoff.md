# Platinum Emperion implementation handoff

Root Codex owns this isolated implementation on `wip/triple-emperion-codex` in `.claude/worktrees/triple-emperion-codex`, based on Triple `afe5deb97`. The active parent goal covers Coin Flip admission followed by Triple Triad convergence. Root timers5/12 and the verified same-type continuity backup remain active. No second writer or build is assigned here.

Current stage: arithmetic primitives and seven focused fixture tests drafted; not built. Added the declarative parameter and parser, live per-controller lock query, simultaneous-event snapshot, payment legality and arithmetic-only change/set helpers. Review corrected zero-cost payment below zero life (CR118.3b) and clarified complete cost-order preflight: a prior sacrifice may legally remove Emperion before payment. No actual Emperion card entry, event routing, damage bookkeeping or payment-path migration is implemented yet. No simulation or artifact generation is permitted as evidence of completion.

Next: finish the160-site migration in [the plan](triple-triad-emperion-plan.md), route gain/loss/damage with actual life delta separate from damage dealt, implement early atomic cost validation at the legal payment step, snapshot simultaneous effects, fix replay undo/cache keys, then add the live Oracle card and full interaction fixtures. Build only through build.sh, serialize heavy work and respect the small-job lane. Root's Coin and Triple builds are in other checkouts and must remain untouched.

The primary checkout's modified test/ref_bench.json and untracked Triple Triad decklist/build.lock/run4.pid belong to other work and are preserved. Never change user references or run the viewer from this worktree.

The two shared gain entrypoints now reject a locked recipient before replacements or gain bookkeeping. Eight focused cases are drafted, still unbuilt. All loss/damage/payment/set/exchange call-site migration remains pending; this is not a complete Emperion implementation.
