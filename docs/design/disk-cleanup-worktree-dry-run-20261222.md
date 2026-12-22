# Worktree cleanup dry run, 2026-12-22

Read-only audit found 185 STALE and 70 KEEP out of 255 checkouts. The more
conservative cleanup below selects only 35 stale checkouts whose commits are
on origin by hash and whose ignored files contain only Python bytecode caches
or a build symlink. All other checkouts are retained, including 139 candidates
with unclassified ignored files: some contain generation journals or draft
patches. Nested worktrees/parents, control-mode, Cantrips and no-trade paths
are excluded. Branches and Git history will be retained.

Removal is pending the full reference safety scan; use only
`scripts/safe_worktree_remove.sh --batch-file <verified-list>`.

All paths below are relative to `.claude/worktrees/`.

| Worktree | Branch | HEAD | Age (days) |
| --- | --- | --- | ---: |
| ab-order | wip/ab-order | b43a5bc0 | 32.9 |
| beasts-payer | wip/beasts-payer | bd07f1c3 | 19.3 |
| bp-host | wip/bp-node-host | 82dd3a38 | 31.4 |
| cg-arms2 | (detached) | fa578a6c | 8.9 |
| cg-chain | (detached) | fa578a6c | 8.9 |
| cg-chain-edit | wip/cg-orchard-chain-edit | c41fc33b | 9.4 |
| cg-varchild | (detached) | 350a4e24 | 8.9 |
| cg-vonly | wip/cg-vonly-claude | 0987a7a3 | 9.0 |
| cmc-frozen-readiness-codex | wip/cmc-frozen-readiness-codex | 55fd19e8 | 7.8 |
| coin-final-defaults | wip/coin-final-defaults | bf614134 | 10.1 |
| coin-forward-readiness-codex | wip/coin-forward-readiness-codex | a2daaecd | 7.1 |
| cyclone-landing138 | cyclone-landing138 | ce2d4a2f | 52.0 |
| cyclone-portable | cyclone-portable | 934c5728 | 52.4 |
| edf-gi552 | wip/edf-gi552 | d1504ccc | 17.8 |
| elves-tweaks-int | wip/elves-tweaks-int | 78baac17 | 25.1 |
| hedron-default-20261220 | wip/hedron-default-20261220 | 57c046d4 | 2.4 |
| leaf-contract-codex | wip/leaf-contract-codex | 8b7f311f | 7.7 |
| maze-r1 | wip/maze-r1 | 3becde4d | 33.1 |
| maze-rc3 | wip/maze-rc3-diag | cf34c70f | 31.7 |
| maze-s6 | wip/maze-s6 | 21f1ddc9 | 33.2 |
| p18-ship-parent | (detached) | 8cd0bbf2 | 35.4 |
| triple-aura-payer-20261218 | wip/triple-aura-payer-20261218 | bf76fc68 | 3.5 |
| triple-coin-landing-20261218-claude | wip/triple-coin-landing-squash-20261218-claude | e90801dc | 4.0 |
| triple-elf-base-20261218 | (detached) | ca2a811d | 2.9 |
| triple-elf-payer-20261218 | wip/triple-elf-payer-20261218 | 363dfea7 | 3.9 |
| triple-gi179-borrow | wip/triple-gi179-borrow | d79afb6a | 2.4 |
| triple-gi179-release | wip/triple-gi179-release | aa091ccb | 2.4 |
| triple-gi191-20261219 | wip/triple-gi191-20261219 | 1ab4bc21 | 2.5 |
| triple-gi191-batch2 | wip/triple-gi191-batch2 | de1707e1 | 2.5 |
| triple-mem162-20261219 | wip/triple-mem162-20261219 | 570bf325 | 2.5 |
| triple-orchard-payer-20261218 | wip/triple-orchard-payer-20261218 | 61fa81e0 | 3.5 |
| triple-origin-base | (detached) | 724a37ea | 8.5 |
| triple-prep-branching-20261218-claude | wip/triple-prep-branching-20261218-claude | 61fa81e0 | 2.8 |
| triple-prep-ply-host-20261219 | wip/triple-prep-ply-host-20261219 | de3d42a0 | 3.0 |
| triple-tail-20261220 | wip/triple-tail-20261220 | f1dc5091 | 2.0 |
