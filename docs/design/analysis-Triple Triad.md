# Triple Triad analysis — Codex

## Objective and ownership
Finish full analyze-deck convergence and suite admission after Coin Flip lands. No mulligan/value-leaf generation is part of analyze-deck. Root Codex owns integration; `/root/continuity_backup` is verified standby. Root goal spans Coin Flip and this deck; 30-minute timer cell 5 and separate 2-hour timer cell 12 are active. Continuation requires the active host session.

## Current stage — preparation only, 2026-12-10
Coin Flip final validation runs first in `.claude/worktrees/coin-admit`; no Triple Triad source edits or simulation runs yet. User list remains untracked in primary and committed separately on `wip/triple-triad` (26d1333cd); preserve the primary copy. Read-only coverage JSON: coin-admit `build/scratch/codex-coin/triple-triad-coverage.json`. Missing: Congregation at Dawn, Platinum Emperion, Triple Triad, One with the Multiverse.

## Card research
All research uses live Scryfall. Per-card research agents perform no writes.
- Triple Triad: {3}{R}{R}{R}, upkeep each player exiles top; permission until EOT for own card and every opposing card with STRICTLY LOWER mana value than own. Ordinary timing/land-drop limits. Reuse staged/exile representation with per-card free permission and physical identity/owner; do not use the global Yusri bank or force immediate free casting. Shared upkeep resolver in real/rollout, opponent-zone detection, owner-aware zone transitions and state hashes required. Empty own library gives no reference card and no opposing permissions; 2HG compares both opposing cards independently.
- One with the Multiverse: {6}{U}{U}; privately look at top; play lands/cast spells from top; each object independently grants one free hand/top cast during each own turn. New per-Permanent used state, reset at own turn start and included in keys; shared complete cast-variant generation for hand/top; same-main continuations on changed top; paid/free choices in viewer. Existing Mihail top branch only emits a base action and misses arbitrary spell variants; global free-cast bank is unsuitable. Additional costs still paid and free X is 0.
- Congregation at Dawn: {G}{G}{W}, search UP TO three creatures, reveal, shuffle, put selected cards on top in chosen order. Ordered multi-tutor research pending.
- Platinum Emperion: {8}, Artifact Creature — Golem 8/8; controller life total cannot change; life payments above zero forbidden. Life-change/payment-path research pending.

## Existing-card review owed
Arbor Elf currently assumes the host Forest basic mana is G, but this deck has nonbasic Forests; Voyaging Satyr currently reuses Forest-only model though it may untap ANY land. Existing bracket notes and all fetch holds need review against this list. Terastodon imports historical K/victim heuristics: disclose and evaluate for this deck rather than inheriting silently.

## Next actions
Finish and land Coin Flip first. Create/update an isolated Triple Triad implementation branch from that landed source; apply research drafts serially, review all Oracle clauses and viewer choices, cost/field audits, baseline profile/provider, convergence harnesses and same-type Codex-play sweep, blind exposure screen, cost gate and all suite tiers. Only root pushes shared branch through push queue.
