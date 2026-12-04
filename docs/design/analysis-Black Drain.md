# Analysis ledger -- Black Drain

Worktree: `.claude/worktrees/black-drain` (`wip/black-drain`), started 2026-12-04 from shared
`5c76cf122`. The deck file was copied from the primary checkout's untracked
`decks/Black Drain/Black Drain.cod` (the original is left in place).

## Checkpoint (update after every milestone)

- 2026-12-04: Stage 1 coverage run. 15 cards missing. Stage 2 research fan-out launched (6 agents,
  read-only drafts): Exquisite Blood + Sanguine Bond; Geralf's Messenger; Liliana of the Dark Realms;
  Divinity of Pride / Vampire Nighthawk / Phyrexian Obliterator / Phyrexian Arena; Go for the Throat /
  Doom Blade / Bloodchief's Thirst / Consuming Vapors; Thoughtseize / Hymn to Tourach / Tourach.
  Worktree Release build done (`5c76cf122`).
- 2026-12-04 ~08:20 UTC: all 6 drafts in (`logs/black-drain/drafts/*.md`, gitignored). Integration in
  two parallel lanes (serial within a lane), each its own worktree off `5c76cf122`:
  lane1 `wip/bd-lane1` (cores 0-15): bodies + Arena + discard (Tourach/Thoughtseize/Hymn), then Liliana;
  lane2 `wip/bd-lane2` (cores 16-31): Exquisite Blood + Sanguine Bond + Geralf's Messenger, then
  removal (GftT / Doom Blade / Bloodchief's Thirst) + Consuming Vapors (rebound).
  Next: second agent per lane, then rebase lane1 onto lane2 here, build, coverage, Stage 4.

## Deck

60 cards, mono-black: 23 Swamp, 4 Dark Ritual, 1 Sol Ring; 3 Geralf's Messenger, 4 Gray Merchant of
Asphodel, 3 Phyrexian Obliterator, 2 Vito, 1 Vampire Nighthawk, 1 Divinity of Pride, 1 Massacre Wurm,
1 Tourach Dread Cantor; 1 Sanguine Bond, 1 Exquisite Blood, 1 Phyrexian Arena, 1 Liliana of the Dark
Realms; 3 Thoughtseize, 4 Hymn to Tourach, 1 Doom Blade, 1 Go for the Throat, 1 Bloodchief's Thirst,
1 Consuming Vapors, 1 Toxic Deluge. Sideboard 2 Nykthos (unreachable: no wish effect).

## Stage 1 -- coverage (2026-12-04)

Missing (15): Geralf's Messenger, Sanguine Bond, Exquisite Blood, Thoughtseize, Divinity of Pride,
Vampire Nighthawk, Hymn to Tourach, Liliana of the Dark Realms, Doom Blade, Phyrexian Arena,
Phyrexian Obliterator, Bloodchief's Thirst, Go for the Throat, Tourach Dread Cantor, Consuming Vapors.

Already implemented: Swamp, Sol Ring, Dark Ritual, Massacre Wurm, Toxic Deluge (`goldfish_inert`,
USER ruling 2026-10-27 recorded on the entry), Gray Merchant, Vito.

## Stage 2 -- cards

(filled in as drafts are integrated)

### Research finding: the passive opponent HAS a hand (2026-12-04)

Since 2026-11-17 the opponent is dealt a real 60-card list and a 7-card hand
(`OpponentDeck.h:150-169`, `GoldFishRunner.cpp:2647`); it draws, plays its leftmost land and
discards down to 7 at its own cleanup (`OpponentDeck.h:444-461`, rollout twin
`TurnSolver.cpp` ~89487). So "target opponent discards" is NOT a no-op, and Tourach, Dread
Cantor's "whenever an opponent discards" fires on the opponent's own cleanup discards nearly every
game. Decision (agent default, faithful route; no deferral needed): one shared
`OpponentDiscards` helper + `FireOpponentDiscardWatchers`; Thoughtseize / Hymn implemented
faithfully (target player = plan variant, the Dimir Machinations precedent); Tourach's trigger +
kicker modelled. The provider folds Thoughtseize/Hymn-at-opponent away while no
`opponent_discard_plus_counters` permanent is ours (sound dominance: without a watcher the cast
only spends a card, mana and life). Thoughtseize's which-nonland pick is auto-resolved (inert to a
passive opponent; disclosed in 6a).

## Viewer classifications (2c-ter)

## Verification verdicts (Stage 5)

## Decisions and follow-ups

Agent defaults taken (surfaced to the USER; PROVISIONAL until answered):
- Thoughtseize / Hymn / Tourach modelled faithfully (opponent has a hand), not goldfish_inert.
- Doom Blade modelled faithfully (nonblack filter -> no legal target in this list), not goldfish_inert.
- Phyrexian Obliterator's damage-dealt trigger: PROVISIONAL deferral (nothing in this list ever
  damages it).
- Removal may target our own creatures (undying Messenger re-drain; Vapors own-sac lifegain); new
  provider hooks default to no pruning.
- Pre-existing engine defects found by research, fixed as correctness changes: targeted-destroy plan
  signature ignores the target (Fatal Push / Drown keep only the first creature) and targeted destroy
  skips OnCreatureDies. Moves Mill's play.

Open USER questions:
- Cast order: creatures (incl. Gray Merchant / Messenger) rank before Sanguine Bond / Exquisite Blood,
  so a same-turn Merchant + Bond resolves Merchant first and Bond misses the gain. Cast order is
  user-owned; no change made.
- Deck routes today to PreventDamageProvider (Vito/Bond set prevent_damage); it gets its own
  BlackDrainProvider derived from that (Stage 4a).

## Approved deferrals

