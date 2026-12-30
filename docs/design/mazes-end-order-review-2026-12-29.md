# Maze's End: complete cast-order proposal (2026-12-29)

Deck: `decks/Maze's End/Maze's End.cod`. It has eight distinct nonland
names. **USER-directed revision staged in `wip/maze-reviewed-order-20261229`;
the Amulet-plus-Summit guard builds and all three focused scenarios pass
(80/80 assertions), but the CPU cost and current-source integration remain
open.** In 300 standard and 150 2HG pairs it was 13/12 and 4/3
faster/slower, with CPU ratios 1.219 and 1.209. All 15 slower games
recovered at exact depth 8. The provider already owns the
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

## Isolated trial implementation

`MTG_MAZE_REVIEWED_ORDER` defaults off. When enabled, the eight casts have
distinct ranks 10 through 80 in the displayed order, and order-opaque cast
sets use those ranks. A set containing Guild Summit offers the preferred
Summit-first order and at most seven bounded funding variants that move
Exploration, Sylvan Scrying, or Archdruid's Charm ahead of Summit. The
land-position axis counts Amulet and Summit casts: its
preferred clone places the chosen land after the latest payable one, while
the land-first plan remains available. The land search activation timing
menu stays searched independently. Both the real executor and rollout use
the shared positioned-plan applier. The focused test checks the full cast
rank, the funding candidate, and a payable Summit → Gate draw.

The base build passed on 2026-12-29. The revised focused test also
checks both tutors and a Summit → Gate → Exploration → second Gate
continuation with two Summit draws. The first payable-Summit guard keeps the
preferred order alone when Summit is already payable and the plan has
no Amulet; the funding alternatives remain when Summit is not yet
payable. Its focused suite passed 3 cases / 69 assertions. A matched
300-standard / 150-2HG pilot gave 13 faster / 12 slower standard and
4 faster / 3 slower 2HG games. Work ratios were 1.153 / 1.158 and CPU
ratios were 1.268 / 1.204. This lowers the earlier pilot's CPU ratios
of 1.399 / 1.312 and recovers one 2HG slower game. All off-arm wins
files are byte-identical to the earlier pilot. Keep this arm off until
the remaining slower games and CPU cost have a validation verdict.

The 15 slower pilot games (12 standard, 3 2HG) were replayed in exact
depth-8, unlimited-budget off/on pairs with the payable-Summit build.
All 15 pairs reached the same win turn. Ten play traces differed; their
first differences were reviewed cast or land timing, including Summit
before a Gate and Amulet before a tapped Gate. The remaining five traces
were identical. These replays resolve the slower-turn concern at depth 8,
but the order still costs more work, so it remains default OFF.

A narrower guard probes whether the full
Amulet-then-Summit prefix is payable before offering funding permutations.
The earlier guard skipped that probe whenever Amulet was in the plan,
even on a board that could already pay for both reviewed casts. The
fallback orders remain offered when the prefix cannot pay for Summit.
The focused suite passed 3 cases / 80 assertions. On the same 300
standard / 150 2HG pilot seeds it retained 13 faster / 12 slower and
4 faster / 3 slower games. Work was 1.148x / 1.160x the inherited arm;
CPU was 1.219x / 1.209x. Two standard win turns swapped in opposite
directions versus the prior guard, leaving the net win-turn change
unchanged. All 15 revised slower games (12 standard, 3 2HG) were
replayed as exact depth-8, unlimited-budget off/on pairs: all 15
reached the same win turn, and five play traces were identical. The
newly slower standard gi75 also recovered its turn-5 win. This remains
an isolated, default-OFF trial until the CPU tradeoff and current-source
integration are decided.

## Current-source integration check (2026-12-30)

The Maze-only commits were replayed onto shared tip `e011e9026` in
`wip/reviewed-maze-20261230`. The Release simulator built, and
`--cast-order-report` showed all eight distinct ranks in the proposed
order. The current-source paired pilot used the same 300 standard and
150 2HG seeds with only `MTG_MAZE_REVIEWED_ORDER` varied:

| Format | Faster / slower | Net win turns | Work off → on | CPU off → on |
|---|---:|---:|---:|---:|
| Standard | 13 / 12 | -1 | 9,289,164 → 10,661,637 (1.148x) | 776,403 → 962,540 (1.240x) |
| 2HG | 4 / 3 | -1 | 4,842,906 → 5,619,155 (1.160x) | 518,365 → 616,282 (1.189x) |

All 15 slower seeds were replayed from this exact current-source build
at depth 8 with unlimited budget, with 8 workers and a 24 GB RSS cap
because the 30 exact jobs ran alongside the unit build. Every pair
reached the same win turn. Ten traces first differed at a reviewed cast
or land-timing action; five were identical. The primary reference
safety scan passed. The current-source unit build, regression check,
and the CPU tradeoff verdict remain open; the flag stays default OFF.

### Fresh held-out quality and cost

A separate 1,000-standard / 500-2HG paired run on the same current-source
binary used fresh seeds and again varied only `MTG_MAZE_REVIEWED_ORDER`.

| Format | Faster / slower | Net win turns | Work off → on | CPU off → on |
|---|---:|---:|---:|---:|
| Standard | 41 / 34 | -15 | 31,254,539 → 36,191,690 (1.158x) | 3,055,984 → 4,101,080 (1.342x) |
| 2HG | 22 / 14 | -10 | 14,624,294 → 16,903,014 (1.156x) | 1,412,910 → 1,728,691 (1.223x) |

The win-turn aggregate clears the per-format net-improvement bar, but
the exact depth-8, unlimited-budget replay does **not** clear the
per-game recovery bar. Of the 48 slower seeds (34 standard, 14 2HG),
46 recovered the original win turn and two remained one turn slower:
standard gi596 (T5 to T6) and 2HG gi338 (T4 to T5). Keep the order
default OFF. Standard gi596 first diverges on turn two: the old line
plays Boros Guildgate then casts Amulet, while the reviewed-order line
casts Amulet then plays Gateway Plaza. Forcing Boros as the turn-two
land still gives a T6 win: the reviewed-order line then casts Sylvan
Scrying on turn three where the old line casts Burgeoning. The 2HG
gi338 line first diverges on turn three: the old line plays Gateway
Plaza then casts Guild Summit; the reviewed-order line plays Azorius
Guildgate, casts Summit, then casts Scrying. Both deviations are
search selections from legal plans, so neither a cast-order nor a
land-pick unprune repaired gi596. The CPU increase also remains open.
The unit build was paused after preserving its completed objects so
the exact replays could use the full-core lane first.
