# Maze's End: complete cast-order proposal (2026-12-29)

Deck: `decks/Maze's End/Maze's End.cod`. It has eight distinct nonland
names and no deck-scoped cast-order hook in the inherited build.
**USER-directed order staged in an isolated branch, default OFF; focused
test passed, paired trial remains unvalidated.** The provider already owns the
Gate, tutor, Manabond, and Maze's End decisions; this proposal orders
casts within a chosen plan and leaves those decisions to their existing
searches.

## Proposed action order

| Position | Action | Reason for this slot |
|---:|---|---|
| 1 | Amulet of Vigor | Untap a Gate or a Charm-fetched land as it enters; the untapped mana can fund later casts. |
| 2 | Guild Summit | Prefer it before a Gate drop so the entry draws a card; its own enter trigger can also draw from existing untapped Gates. |
| Land | Play this turn's land drop | Prefer after Guild Summit for its Gate-entry draw. Move earlier when its mana is needed to pay Amulet, Summit, or another planned cast; a tutor may also need to find the land before this drop. |
| 3 | Exploration | After a payable Summit and the first drop, open another land drop that Summit can also draw from. Move Exploration ahead of Summit when its extra drop is needed to fund Summit. |
| 4 | Sylvan Scrying | Find a land after any Summit enter draws, unless the tutored land funds an earlier cast; the target remains searched. |
| 5 | Archdruid's Charm | Its land-put mode can use Amulet and trigger Guild Summit already in play; its mode and target remain searched. |
| 6 | Burgeoning | Put it in play before the opponent's next land play. It has no same-main land entry, so it can follow the immediate draw and tutor actions. |
| 7 | Manabond | Put it in play before the end-step decision, after the land tutors can secure Maze's End. Its land put and hand discard happen later, not at cast. |
| 8 | Gates Ablaze | Outcome-inert in this goldfish list, which has no creatures and faces no opposing attacks; keep it last. |

The five setup permanents have distinct positions even though several
same-turn orders may tie. That makes the order reviewable and keeps it
independent of hand order. Gates Ablaze stays castable for a human, but
the autonomous provider already excludes its inert cast.

## Land-drop position

The USER's preferred line is **Guild Summit → first Gate drop →
Exploration → next Gate drop** when Summit is payable from the existing
three-mana board. Both Gate entries draw. If the preferred order is
unpayable, the search can move a drop or Exploration ahead of Summit to
fund it. Amulet should still precede a tapped Gate when its untap
benefit is affordable. This is a searched timing choice within the
plan, while the eight nonland casts retain their preferred relative
order except for the stated funding move. Maze's End's own
activation and the Gate selected by its tutor remain separate searched
actions.

The land row covers Maze's End, Azorius Guildgate, Rakdos Guildgate,
Selesnya Guildgate, Simic Guildgate, Gruul Guildgate, Golgari Guildgate,
Dimir Guildgate, Orzhov Guildgate, Boros Guildgate, Izzet Guildgate,
Thran Portal, Sea Gate, Manor Gate, Heap Gate, Gond Gate, Cliffgate,
Black Dragon Gate, Baldur's Gate, Citadel Gate, Basilisk Gate,
Gateway Plaza, Planar Nexus, Talon Gates of Madara, and The Black Gate. Their
relative selection remains with the existing Gate and tutor policies;
this proposal governs when the chosen drop happens.

**Main phases:** retain the provider's current phase policy for the
initial A/B. No new autonomous Gates Ablaze cast is proposed.

## USER direction (2026-12-29)

The USER requested the land drop in the displayed order, preferably
after Guild Summit for an extra draw, with an earlier funding placement
allowed. Burgeoning moves back near Manabond. The preferred Summit →
Exploration order and its payable fallback should be tried and measured.

Implement the trial order in both executor and rollout, report
the actual rank and land-timing behavior, and run paired standard and
2HG seeds. A rank-only implementation is insufficient if the land drop
or a draw/tutor breakpoint bypasses it.

## Current isolated trial

The payable-Summit guard keeps the preferred order alone when Summit
is already payable and the plan has no Amulet; the funding alternatives
remain when Summit is not yet payable. The focused suite passed 3 cases
/ 69 assertions. A matched 300-standard / 150-2HG pilot found 13
faster / 12 slower standard and 4 faster / 3 slower 2HG games. Work
ratios were 1.153 / 1.158 and CPU ratios were 1.268 / 1.204, down from
the earlier 1.399 / 1.312 CPU ratios. All off-arm wins files match the
earlier pilot byte for byte. Fifteen slower games remain for exact-depth
replay, and the order stays default OFF pending validation.
