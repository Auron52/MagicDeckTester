# Primary checkout reconciliation audit

At the reviewed shared tip25c36677a, the primary checkout af3038fa6 contains
100 commits absent from that shared tip, while that shared tip contains401
commits absent from the primary tip. Their merge
base is b9fffcbf69be6a4f0d94e22f75af15a4a4fbf74e. The primary tip is preserved on
origin/backup/primary-2026-12-10 (af3038fa6ad73e66303550ead9726e42c8ba18b6).
This audit supports an eventual reconciliation after Coin admission; it does not
record a reset or waive admission gates.

Root reviewed the full removed-context comparison: PRIMARY
build/scratch/codex-coin/primary-removed-context-v2.patch, 4,934 lines, SHA256
`da036550b78c798fb8cf4bc8d414ef12e96f5921a2820222889fa3dfb4dfe616`.
Unlike an earlier ambiguous removed-hunk count, this artifact includes surrounding
context for each replaced primary implementation. The 100 unique commits affect
44 files and contain no reference files.

The review covered the Coin card definitions/provider, AI and GameEngine execution,
TurnSolver enumeration/apply/search/keys, ManaPayment and ManaOracle, shared payer
helpers, SpellEffects/EffectHandler, KeepMana, GFR, analyzer/main/viewer, tests,
configuration and documentation. No missing Coin implementation was found. Removed
bodies were preserved elsewhere or replaced coherently by newer shared KeepMana,
Elves, Worldfire, CMC, Orchard and passive-recording work. This is a source-history
review, not evidence that runtime regression or cost gates passed.

The primary's local test/ref_bench.json modification, untracked decks/Triple Triad/
files, build.lock and run4.pid belong to the user's existing checkout state. Preserve
them. Before changing the primary branch, run the all-worktree reference-safety
scanner and resolve every unsafe reference. Only after Coin is admitted and pushed
may the primary move to `origin/phase-1-2-deck-analyzer`, subject to its actual
then-current status. The later preserving-operation probe below supersedes the
original `reset --keep` proposal: it refuses the overlapping user edit. Do not use
a hard reset or delete untracked files. The viewer must run from the primary
checkout and requires a restart after that reconciliation.

After this source audit, shared advanced through71d5a305c (three CMC Burn
references) and9aba5f1f4 (the independently landed350K Codex configuration).
Those additions do not replace Coin source. Recheck the then-current shared tip
before primary reconciliation; the counts above intentionally name a fixed tip.

At 2026-12-11 09:53 UTC, PRIMARY still has its original HEAD and user-owned
files. A read-only comparison against Coin checkpoint `9794b74b7` confirms
the preserved `test/ref_bench.json` SHA remains unchanged and every reference
already present in PRIMARY has identical bytes in the candidate. The incoming
reference delta only adds paths. Detailed counts and current status are in
PRIMARY `build/scratch/codex-coin/primary-reconcile-9794-readonly.json`.

The preserving `switch` / `reset --keep` routes were separately tested and
refuse the overlapping local ref-bench edit. No PRIMARY update was performed.
An eventual reviewed index/HEAD update must leave that file's bytes untouched
and exclude **both** `test/ref_bench.json` and the whole `references/` tree from
any worktree restore. Create missing incoming reference paths without
overwriting existing originals. Repeat the safety scanner, dirty-file checks,
reference byte comparison, and backup verification against the actual landed
shared tip before applying any update. The earlier private WIP preview setup
was cancelled before mutation and must not be run; the user requests a proper
shared landing first.
