# Green Stompy — analysis ledger

Worktree `.claude/worktrees/greenstompy`, branch `wip/greenstompy-analysis` (from
`origin/phase-1-2-deck-analyzer` d0b20905a). Decklist `decks/Green Stompy/Green Stompy.cod`
(user-added 2026-12-20; the original stays untracked in the primary checkout).

**Box constraint (USER 2026-12-20):** "we can't use the CPU or memory until other tasks are
done" — inference-only work (coverage scan, Scryfall research, drafting cards.json/C++) until
the Shades `_prgw` agent and the Shades landing finish. No builds, no engine runs before then.

## Decklist (60)

4 Arbor Elf, 1 Forgotten Ancient, 4 Gigantosaurus, 2 Indrik Stomphowler, 2 Kalonian Tusker,
4 Kitchen Finks, 2 Leatherback Baloth, 4 Primalcrux, 2 Primordial Hydra, 1 Silvos, Rogue
Elemental, 2 Thrun, the Last Troll, 1 Garruk, Caller of Beasts, 2 Rancor, 1 Exploration,
1 Overwhelming Stampede, 2 Lightning Greaves, 2 Utopia Sprawl, 3 Wild Growth, 19 Forest,
1 Mosswort Bridge. No sideboard.

## Stage 1 — coverage (2026-12-20)

`analyze_deck.py --coverage-only`: 9 full (Arbor Elf, Kitchen Finks, Primordial Hydra, Rancor,
Exploration, Lightning Greaves, Utopia Sprawl, Wild Growth, Forest), **11 missing**:
Forgotten Ancient, Gigantosaurus, Indrik Stomphowler, Kalonian Tusker, Leatherback Baloth,
Primalcrux, Silvos Rogue Elemental, Thrun the Last Troll, Garruk Caller of Beasts,
Overwhelming Stampede, Mosswort Bridge. `fetch_hold_review.required = false`; no sideboard.

Existing bracket notes re-read for this deck:
- Kitchen Finks: the +1/+1 vs -1/-1 annihilation SBA is not modelled. Forgotten Ancient CAN put
  +1/+1 counters on Finks here, but persist only returns Finks if it dies, and the passive
  opponent never kills it, so no -1/-1 counter ever appears. Still inert; re-check in Stage 5.
- Primordial Hydra: trample at 10+ counters inert (no blocks). Forgotten Ancient can move
  counters onto Hydra before its upkeep doubling — upkeep trigger ORDER becomes a real choice.

## Stage 2 — per-card research fan-out (in progress)

Research agents (no builds), drafts in `logs/greenstompy/drafts/`:
1. vanillas — Gigantosaurus, Kalonian Tusker, Leatherback Baloth
2. regenerators — Silvos, Thrun
3. Forgotten Ancient
4. Indrik Stomphowler
5. Primalcrux
6. Garruk, Caller of Beasts
7. Overwhelming Stampede
8. Mosswort Bridge

Integration (serial, one agent) follows; the build waits for the box.

## Checkpoint

- 2026-12-20 ~06:00 UTC: Stage 1 done; Stage 2 research fan-out launched.
