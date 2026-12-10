# Triple Triad analysis — Codex

## Objective and ownership
Finish full analyze-deck convergence and suite admission after Coin Flip lands. No mulligan/value-leaf generation is part of analyze-deck. Root Codex owns integration; `/root/continuity_backup` is verified standby. Root goal spans Coin Flip and this deck; 30-minute timer cell 5 and separate 2-hour timer cell 12 are active. Continuation requires the active host session.

## Current stage — isolated implementation, 2026-12-10
Coin Flip final validation runs first in `.claude/worktrees/coin-admit`; Coin source remains frozen for that run. Triple Triad implementation now proceeds in `.claude/worktrees/triple-triad-codex` / `wip/triple-triad-codex`, based on Coin 47aa5bf61 plus deck ec26c3dae; no Triple simulations yet. User list remains untracked in primary and committed separately on `wip/triple-triad` (26d1333cd); preserve the primary copy. Read-only coverage JSON: coin-admit `build/scratch/codex-coin/triple-triad-coverage.json`. Missing: Congregation at Dawn, Platinum Emperion, Triple Triad, One with the Multiverse.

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

## Completed integration research (read-only, before Coin Flip landing)

### Congregation
Use a distinct ordered package pin (do not reuse Revelation's package marker blindly). Emit ordered selections of 0–3 creature copies, grouping only identity-equivalent copies, with multiplicity. Remove selected cards, reveal the SET, shuffle ONCE even for zero selections, then insert top-first and preserve known positions/deliberate-top marker. Viewer reuses sac_tutor set selection followed by ReorderNoShuffle; chosen order is private. Existing ReorderTopNoShuffle is heuristic in autonomous resolution and must consume a searched pin rather than decide there.

### Platinum Emperion
Add controller-specific live life-lock/payment helper. Enforce actual life delta, not damage prevention: damage/triggers/lifelink still happen; life-loss/gain watchers see only actual changes. Positive life costs are illegal before any cost mutation (shock/fetch/Mana Confluence/Phyrexian/Pod/cycling/Deluge/etc.); zero costs legal; damage mana sources remain usable. Check live state at sequential life-setting clauses (Worldfire exiles Emperion first). Snapshot lock for SIMULTANEOUS creature/player damage (Rolling Earthquake kills Emperion but that same event cannot lower controller life). Exchange fails atomically if required life change is forbidden. No deck stamp may hide a stolen opposing Emperion.

### Untappers — confirmed gaps
Arbor Elf and Voyaging Satyr currently retain printed G base output; UntapLandHostsOfUncached (SpellEffects.h ~38992) compares Aura bonuses only and ignores host base colors/unenchanted hosts, with a fixed class cap. Satyr incorrectly requires Forest. Replace with shared source-aware target legality and full host tap profiles (base color mode + attached Aura output + current subtype/restrictions), used by projections and exact payers. Arbor: current Forest subtype; Satyr: any land. Tapped Breeding Pool + Arbor must produce U; Satyr + Sacred Foundry/Overgrowth must produce RGG or WGG, never GGG. Fetch proxy produces is not a battlefield mana ability, even with a Growth. Existing manual UntapLand consumers/UI exist but CollectActions never emits it; both cards need reachable literal target variants for human play. Update same-plan Aura/haste/reserve recognizers (~13492/22530/76955 TurnSolver) when changing Satyr's subtype field.

### Provider, Terastodon and timing — confirmed gaps
Current list routes to Stompy from untapper subtype flags and silently inherits foreign narrowing. New TripleTriadProvider must derive DeckProvider with own Certificate and route via unique engine signatures above Stompy/AntiLifegain.
Terastodon K uses Stompy's Hoof/Call model; which victims is not searched. Add victim-set search with provider ordering, all-controller legal noncreature targets, correct Elephant controller and actual destruction/graveyard test. Enchanted land vs bare land differs; preserve Triad/Multiverse/Auras through actual choices. Sweep orphan Auras before subsequent actions after destroyed hosts. Passive opponent now has lands, so the old bracket's no-opponent-noncreatures assumption is stale. Human victim chooser also stops at own-default count instead of all legal targets.
Heath/Foothills default immediate fetch; Misty fetch_hold_human_only bypasses ConsiderFetchHold via LegacyImmediateOutsideMill. New provider capability is needed to admit Misty holds without changing other decks' user policies. Review hand-fixing width=1 vs held full target fan. Concrete hold: preserve Congregation's stacked top through Triad, shuffle later if wanted. Emperion cost legality must gate before sacrificing fetch.
Most important timing gap: current paid upkeep tutors run AFTER upkeep triggers (~GameEngine 917 / TurnSolver 91680), so cannot respond to pending Triad. Add shared searched/viewer pre-resolution priority window for top tutors and held-fetch shuffles; Congregation must carry ordered multi-target package there. This is required for the deck's actual tutor-before-exile line.

Research workers changed no files and ran no builds/games. Root implements Congregation first in the isolated Triple tree while Coin validation runs. Coin Flip still lands first; Triple will rebase onto its landed source before admission.

### Implementation ownership checkpoint
Root remains the single writer. Standby acknowledged the new worktree. Goal, 30-minute owner timer and 2-hour status timer remain active; Coin batch PID1956054/watcher31 still runs. Next: ordered tutor package representation, shared resolution, complete searched emissions, viewer set/order choices, focused rules tests; then remaining missing cards and existing-card gaps. Build only in the small-job lane beside the Coin batch. User primary decklist remains untouched.
