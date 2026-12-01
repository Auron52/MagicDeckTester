# Walls — deck analysis ledger

Deck: `decks/Walls/Walls.cod` (60 cards, Bant defender / toughness-damage). Worktree `.claude/worktrees/walls`,
branch `wip/walls`, forked from `3b90de64b` (2026-12-01). Scryfall JSON for the new cards:
`build/scratch/walls/scry/*.json` (primary checkout's build volume).

## Decklist

4 Wall of Blossoms, 4 Wall of Omens, 3 Wall of Denial, 4 Shield Sphere, 4 Assault Formation, 4 Green Sun's Zenith,
4 Birds of Paradise, 2 Perimeter Captain, 4 Arcades the Strategist, 4 Overgrown Battlement, 1 Tree of Redemption,
1 Jaddi Offshoot; lands: 2 Temple Garden, 3 Razorverge Thicket, 2 Boseiju, 1 Hallowed Fountain, 1 Breeding Pool,
2 Forest, 3 Plains, 4 Windswept Heath, 2 Flooded Strand, 1 Spara's Headquarters (21 lands).

## Stage 1 — coverage (2026-12-01)

Missing (11): Wall of Blossoms, Wall of Omens, Wall of Denial, Shield Sphere, Assault Formation, Perimeter Captain,
Arcades the Strategist, Overgrown Battlement, Spara's Headquarters, Tree of Redemption, Jaddi Offshoot.
Already implemented: Green Sun's Zenith, Birds, Temple Garden, Razorverge Thicket, Boseiju, Hallowed Fountain,
Breeding Pool, Forest, Plains, Windswept Heath, Flooded Strand. No sideboard.
`fetch_hold_review`: Windswept Heath + Flooded Strand, hold modelled — review owed at Stage 4/5.

Engine state found: `Keyword::Defender` exists and blocks attacking (`Permanent.h` CanAttack). NOT present:
toughness-as-combat-damage, "can attack as though it didn't have defender", per-defender mana, defender-ETB draw,
life/toughness exchange.

## Key interactions (read before implementing)

* Assault Formation's toughness rule covers EVERY creature you control; Arcades' covers only defenders. Arcades also
  lets defenders attack for free; Formation needs `{G}` per defender per turn and TARGETS.
* **Wall of Denial has shroud** -> Formation cannot target it; it attacks only under Arcades. Shroud is NOT inert here.
* Overgrown Battlement: tapping for mana and attacking are mutually exclusive (no vigilance).
* Tree of Redemption 0/13: `{T}` exchange (summoning sick applies) vs attacking — mutually exclusive in a turn. The
  exchange sets toughness (layer 7b) and is permanent; Formation's `+0/+1` is layer 7c on top. Jaddi lifegain feeds it.
* Defenders cast this turn are summoning sick; nothing in the deck grants haste.
* GSZ reaches green creatures only: Blossoms, Battlement, Tree, Jaddi, Birds, Arcades (not Omens/Denial/Sphere/Captain).
* Arcades is legendary (4 copies) -> legend rule.

## Stage 2 — cards (status)

| card | tier | status | viewer bucket | notes |
|---|---|---|---|---|

## Approved deferrals

(none yet)

## Provisional decisions (awaiting USER sign-off)

(none yet)

## Stage 5 verdicts

(not run)
