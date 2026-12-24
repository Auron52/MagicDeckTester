# Analysis ledger: Counterspells (1v1 mono-blue control)

Deck: `decks/Counterspells/Counterspells.cod` (feature/control-mode). Started 2026-12-24 at the USER's request
to load new control decks ("at least do some of the heavy inference parts").

List: 4 Counterspell, 4 Cryptic Command, 4 Dismiss, 2 Fact or Fiction, 2 Snapcaster Mage, 3 Sapphire Medallion,
4 Memory Lapse, 4 Torrential Gearhulk, 2 Archmage's Charm, 2 Sublime Epiphany, 4 Mystic Sanctuary,
2 Force of Will, 1 Spell Snare, 2 Miscalculation, 20 Island.

## Stage 1: coverage (2026-12-24)

12 cards missing; Counterspell, Memory Lapse (goldfish-inert), Island modelled. Sideboard not reachable.

## Stage 2a: per-card research (DONE 2026-12-24)

Drafts (gitignored scratch, full JSON incl. proposed cards.json entries, C++ sites, viewer buckets, tests):
`logs/control-decks/Counterspells/<card-slug>.json`. Brief: `logs/control-decks/research-brief.md`.

| Card | Tier | What it needs |
|---|---|---|
| Dismiss | 2 | hard counter + `draw: 1`; duel counter menus read draw only for Remand-style today (OpponentResponses.cpp ~901/~1089) |
| Spell Snare | 2 | new `counter_target_spell_exact_mv`; CounterRiderCanTarget (SpellEffects.h) + CounterLegal (OpponentResponses.cpp) |
| Miscalculation | 2 | new `CtrKind::Tax` from hand (`counter_unless_pays: 2`); cycling {2}; goldfish-inert cast |
| Sapphire Medallion | 1 (+2 duel) | `reduces_spell_color: "U"` (Ruby's param); duel response casts price the PRINTED cost -> caster-aware `EffectiveSpellCostFor` |
| Mystic Sanctuary | 2 | `checkland_min_count` (+4 copied sites incl. the land-sameness key) and `etb_untapped_recur_to_top_types` riding the searched land-entry pin |
| Force of Will | 2 | generic `pitch_alt_cost_*` params; reuse the duel's searched FoV pitch (colour arg); 1 life paid once; never on a graveyard cast (CR 118.9a) |
| Fact or Fiction | 3 | opponent-separated piles (16 splits); our pile pick searched; reveal not draw; end-step cast |
| Snapcaster Mage | 3 | temporary flashback GRANT; exile-by-cast-mode (~11 sites read printed flashback_cost); flash-creature response family |
| Torrential Gearhulk | 3 | ETB free cast of a graveyard instant (searched pick + modes); exile-if-to-graveyard flag; free-cast counters legal vs a real opposing spell; "inner spell" in duel options |
| Cryptic Command | 3 | data-driven choose-N modal instant (shared with Charm, Sublime) |
| Archmage's Charm | 3 | modal; `modal_spell` so the draw mode is castable alone; duel STEAL message (DuelChannel.cpp:711 "unsupported"; also fixes Kiora / Captivating Vampire / Bolas in duels) |
| Sublime Epiphany | 3 | choose-one-or-more (608.2b per-mode targets); counter target ABILITY (triggered: existing priority points; activated: none except Cyclone cycling); token copy must fire the copied ETB |

## Shared work packages (synthesis)

Engine-level, deck-independent (the drafts each found these):
- **WP-C1 caster-aware cost** in every duel response cast (Medallion; any cost reducer in any duel deck).
- **WP-C2 Memory Lapse is not a duel counter today** (goldfish_inert only) -> LibraryTop counter kind; the 4 copies
  do nothing in duels now.
- **WP-C3 EXISTING BUG: a countered Remand still draws in duels** (a responder's own-side effects are applied even
  when the active side counters the response). Moves duel play for Remand decks (Cyclone) -> validate as play change.
- **WP-C4 response-menu architecture for control:** opponent-turn instant-speed casts whose effect lands in the
  caster's own state (end-step draw-go: FoF, Charm, Cryptic, Sublime, Miscalculation cycling = duel-stack-priority
  gap row 14); flash-creature family (Snapcaster, Gearhulk; Hexcatcher is by-name today); graveyard-source
  responses with full modes; modal `CtrKind`; the "inner spell" of a composite option.
- **WP-C5 counter-war depth:** the duel models one level of response (a counter can be answered once by the active
  side; the answer cannot itself be countered). A mono-blue mirror needs deeper stacks. Treated as a COMPLETENESS
  gap (legal lines unfindable), not a lever.
- **WP-C6 hold-vs-deploy:** our own-turn search does not price the opponent's turn's response windows, so the deck
  taps out instead of holding counters. Central to every control deck.
- **WP-C7 graveyard casting:** flashback grant, exile-by-cast-mode, free cast from graveyard; mode/target variants
  must cover graveyard casts (today the Lurrus route builds a bare action: a flashed-back Cryptic would take a
  default mode = greedy).
- **WP-C8 duel steal message.**
- **WP-C9 counter target ability** (activated-ability priority points).

## Open USER questions (defaults taken; nothing blocks)
1. Miscalculation (and the existing creature taxes): on our own turn the tax counter is offered against the
   opponent's response only when they cannot pay {2} (drops "counter to drain their mana"). Default: keep.
2. Cryptic Command: omit the "counter our own spell" mode (legal; only useful to bin an instant for a later Gearhulk).
   Default: omit provisionally.
3. Archmage's Charm draw mode on the opponent: offered only when it decks them (the Stroke of Genius prune, itself
   still an OPEN user question in analysis-Accomplished Alchemist.md). Default: same as Stroke; humans see both.
4. Fact or Fiction: the passive/goldfish opponent's split rule (default: public card values, minimise the better
   pile; alternatives: best-card-alone, exact worst case ~16x cost), and whether a real duel AI opponent searches its
   split (default) or uses the same rule.
5. Sublime Epiphany: "counter target activated ability" only at the Cyclone cycling site until activated-ability
   priority points exist (partial). Default: PROVISIONAL bracket note.
6. Cast order for Counterspells is USER-owned; the generic order puts Medallions early.
7. (info) Gearhulk: do you ever flash it in and decline the recast? Both are offered.

## Next (2026-12-24)
- Integrator I1 (Tier 1/2 cards + WP-C1/C2/C3) on the combined duel tip.
- Design docs: WP-C4+C5 (response architecture + counter-war depth), WP-C6 (hold-vs-deploy).
- Then the Tier 3 cards on the designed architecture.
