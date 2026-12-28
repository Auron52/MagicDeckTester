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

Research workers changed no files and ran no builds/games. All implementation remains queued behind Coin Flip landing.

## Landing push 2026-12-28 (Claude subagent, branch `wip/triple-land-20261228`, scratch `build/scratch/claude-triple-land/`)

USER 2026-12-28: "focus on all of the possible items you can think of to land various decks and get them running in the
viewer", "Please continue autonomously overnight." Triple Triad is next in the USER's deck queue.

The latest Codex hand-off (`wip/triple-triad-codex`, 2026-12-16) records that Stage 4 has NOT produced a profile: the
one-worker analyzer baseline failed its own 12 GiB guard (peak 14.05 GB, in-flight gi48). Since then the Triple memory and
tail fixes landed on the shared branch (prep ply, lazy tutor fans, gi162 dredge, the gi35 overrun cut, the exact tail
cuts; `triple-preparation-branching-20261218-claude.md`, `triple-tail-cost-20261220-claude.md`).

### Gap list: what stands between Triple Triad and suite admission (2026-12-28)

| # | item | state at start | this branch |
|---|---|---|---|
| 1 | Cost bar: <= 0.65x Hinata real wall per game at play settings (d5 b20, no `value_play`), bottoming excluded | never measured under the 0.65x rule (the old 3x gate counted trials: d5 51.8 s/game, 2HG 217.7 s/game) | probe below |
| 2 | Stage 4 baseline profile (`analyze_deck.py --no-rebuild`) | MISSING (12-16 run hit the 12 GiB guard) | owed, box lock |
| 3 | Stage 4a provider audit (`provider_audit.py --check`) | TripleTriadProvider exists | run below |
| 4 | Cast order (USER-approved 12-27, 15 lines) | not built (generic rank) | BUILT, `MTG_TRIPLE_CAST_ORDER` |
| 5 | Discard buckets + bucket bottoming (USER-ruled 12-27, Q7/Q8) | not built | BUILT, `MTG_TRIPLE_BUCKET_DISCARD` / `_BOTTOM` (0e1563ed7 on `wip/triple-discard-20261228`) |
| 6 | Tutor-stack prune (USER: DEFAULT ON) | not built | BUILT, `MTG_TRIPLE_TUTOR_NO_BURY` |
| 7 | Completeness Q3: same-main One with the Multiverse -> free hand cast (OWED scenario) | hole (s1 won T6, s2 never cast the Triad) | FIXED, site-10 arming `FreeHandOrTopCastNewlyLive`; 2 scenarios |
| 8 | Completeness R3: two tutor -> top-cast pairs in one main | not findable | BUILT, `TopResolveOptInAt` (`MTG_TRIPLE_TOP_RESOLVE`); scenario |
| 9 | Held-out A/B of the play changes + d8 b0 recovery of slower games | - | below |
| 10 | Suite rows (smoke / regression / overnight ENTRY set + 2HG canary) + budget-0 backstop screen + GT accept | absent | after 1 |
| 11 | Stage 5: mismatch harnesses, play invariants, 5c2 horizon tie-break, 5d claude-play sweep, 5h viewer decisions, 5i discard evidence, `verify_deck.py` | per the Codex ledger: viewer/human-priority work done 12-12/12-16; sweep and verify_deck not recorded as run | not in this branch's scope; listed for the parent |
| 12 | Reference games | none exist for the deck | n/a |

### Scenarios (single games, `scripts/box_lane.sh`, d3 b200 as written in each fixture)

| fixture | shared-branch binary (c33d6c797 src) | this branch |
|---|---|---|
| `triple_owtm_free_emrakul_same_main_landtop` | win T6 (One with the Multiverse T5, Emrakul waits to T6) | PASS: OwtM then free Emrakul T5, win T5 |
| `triple_owtm_free_triad_same_main_landtop` (USER-owed, answer 12) | Triad never cast in T5 | PASS: OwtM then free Triple Triad T5 |
| `triple_owtm_tutor_chain_two_topcasts` | FAIL: Worldly, Worldly back to back (the second buries the first's Emrakul), Emrakul, no T5 kill | PASS: Worldly, Emrakul from top, Worldly, Ulamog from top, win T5 |
| (s1b, s3 of the investigation: OwtM with a spell on top; prep tutor then top cast) | win T5 / win T5 | unchanged |

Attribution (same binary, the chain fixture with one lever off): `MTG_TRIPLE_TOP_RESOLVE=0` -> win T6 (FAIL: the second
tutor / top-cast pair slips a turn), `MTG_TRIPLE_TUTOR_NO_BURY=0` -> win T5 (PASS). So the reset is what finds the chain;
the no-bury prune is not needed for it (it removes the back-to-back bury the shared-branch binary played).

### Tests (binary efdb7a1ec src)
* `test/unit/test_triple_tutor_sequencing.cpp`: 8 cases (cast order total + `=0` generic; stacked top consumed; priority host
  refusals incl. own tutor on the stack and a Triad trigger above it; the plan-list filter's keep/remove table with and
  without a stacked top; filter liveness; `TopResolveOptInAt` hand / battlefield / opponent's; `FreeHandOrTopCastNewlyLive`).
* Focused run (`*Triple*`, `*Triad*`, `*tutor*`, ...): 216 cases / 10,896 assertions pass. Full `mtg-test`: **5711 / 5711
  cases, 4,097,465 assertions pass**.
* `provider_audit.py --check`: Triple Triad -> `TripleTriad` (its own provider). The audit's FAIL lines name other decks
  (Landfall, Selesnya_Lifegain: Genesis Wave / Nykthos Paragon), pre-existing.
* `verify_deck.py --no-sweep --no-network`: coverage PASS (24/24 full), viewer PASS (static), viewer_wiring PASS (8 types),
  provider_policy PASS; FAIL regression_tiers + suite (not in the suite yet); SKIP mismatch / play_invariants / claude_sweep
  (runtime gates not run: no `## Claude-play sweep` section exists for this deck).

## Codex continuation — 2026-12-28 21:06 UTC

Owner `/root`, active global deck-landings goal; same-type standby `/root/continuity_backup`
has verified repository/tool access and a 30-minute ownership timer. Root status/completion
watcher cell8 also maintains a separate two-hour check. The active host session is required;
no verified closed-host continuation guarantee exists.

Current source before this documentation checkpoint is `410080704`. Working tree is clean;
no new Triple implementation or engine run has started. The older full-unit result at
`efdb7a1ec` does not certify the later lazy-filter and battlefield-only OwtM changes. A read-only
Ninja dry-run finds 450 unit-target steps, so this is a broad rebuild and must use the common
build lock, after the queued Curses/PW builds. Canonical command only: `./build.sh release`,
then `./build.sh release -- --target mtg-test`, using a two-slot lane capped at 3 GiB per slot.

Prepared queue command: `bash build/scratch/claude-triple-land/build-codex.sh` in PRIMARY.
It waits for PW `build3-codex.done` rc0, guards this checkpoint's HEAD plus clean source,
then builds and writes `build/scratch/claude-triple-land/codex-build/DONE`. Process IDs and
verified completion waiters are recorded in PRIMARY's handoff and scratch watcher inventory
after launch. Do not edit this tree while its frozen build/verification is pending.

Next: current-source focused/full units and the three OwtM scenarios; then the existing ONE
pooled cost+held-out A/B manifest (with a newly pinned binary), all slower-game recovery including
gi103/seed2216104, profile and cost/suite admission, runtime correctness/viewer/Codex-play gates,
discard/bottoming quality and effort. Full horizon tie-break validation will share one fresh-PGO
pooled stage with other ready deck streams after their independent tests/A/B/cost checks pass.
No fresh mulligan-table generation is authorized before all five required deck landings.

Other agents own Curses and Coin worktrees. Root also owns PW; its current source remains frozen
at `c0f494504`. Preserve PRIMARY's unrelated modified ref_bench and untracked deck folders.
