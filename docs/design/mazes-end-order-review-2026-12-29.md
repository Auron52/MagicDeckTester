# Maze's End: complete cast-order proposal (2026-12-29)

Deck: `decks/Maze's End/Maze's End.cod`. It has eight distinct nonland
names. **USER-directed revision staged in `wip/maze-current-20261230`;
the Amulet-plus-Summit guard builds and all three focused scenarios passed
(80/80 assertions) on its original branch. A current-source paired pilot is
complete, and the CPU cost remains an adoption blocker.** In 300 standard and 150 2HG pairs it was 13/12 and 4/3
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
newly slower standard gi75 also recovered its turn-5 win. This was an
isolated, default-OFF trial before current-source integration.

## Current-source integration, 2026-12-30

The eight Maze trial commits were moved onto shared `de365d783`, with only
the Maze lever default OFF. The optimized Release build passed. A paired
pilot varied only `MTG_MAZE_REVIEWED_ORDER` on 300 standard and 150 2HG
seeds, with the current defaults for every other lever. Standard had 13
earlier and 12 later wins, saving one net turn; 2HG had four earlier and
three later wins, also saving one net turn. The reviewed arm used 1.148x
standard and 1.160x 2HG work, and 1.196x / 1.306x CPU on this box.
CPU varies with host load, but the work increase confirms substantial
extra search for a very small measured gain.

The current-source play digest matched the original pilot in all but
standard control game 113; that game still won turn six. All 15 current
slower shipped-setting games have the same per-game win turn and digest
as the corresponding original-pilot games. The original branch's exact
depth-eight, unlimited-budget replays recovered all 15, but no new
current-source exact replay is claimed. The current-source CPU and work
costs already block adoption, so this complete order remains default OFF.

## Funding-variant cost isolation, 2026-12-31

A default-preserving trial compared the complete reviewed order with
and without its named Exploration / Sylvan Scrying / Archdruid's Charm
pre-Summit funding permutations. Both arms retained the cast ranks and
land-position search. Across the same 300 standard and 150 2HG paired
pilot games, all win turns and all play digests matched. Standard work
was 10,661,307 without the permutations versus 10,661,708 with them;
2HG work was 5,619,170 versus 5,619,155. CPU was 358,381 versus
364,887 ms standard and 257,289 versus 258,415 ms 2HG, with ordinary
host-load variation. These negligible work differences rule out the
funding permutations as the main source of the reviewed order's 15–16%
work increase. The temporary switch was discarded. Future cost work
should examine the land-position axis while preserving the reviewed
Summit-before-Gate preference and its named funding cases.

## Plain-Guildgate land-position trial, 2026-12-31

A second default-OFF cost-isolation trial omitted the land-first clone
when a plain Guildgate, a selected Guild Summit cast, and a checked
payable position after the last counted Amulet/Summit cast were present.
The same 300 standard / 150 2HG paired seeds found one earlier standard
win (game 119), no later wins, and no changed 2HG win turn. Only five
standard and three 2HG play digests changed. Standard work fell from
10,661,708 to 10,641,866 units (0.19%); 2HG work fell from 5,619,155
to 5,601,050 (0.32%). CPU was 377,878 → 376,293 ms standard and
261,357 → 263,255 ms 2HG. The small work reduction cannot resolve
the reviewed order's roughly 15–16% work increase.

The proposed dominance rule was also too broad to prove. When an
existing Guild Summit is on the battlefield, playing the Gate first
draws a card *before* casting another selected Summit. That earlier
draw can open a different continuation, so a later Gate is not
unconditionally at least as good. A payable check for the selected
casts does not compare those draw timings. The trial source was
removed; the complete reviewed order remains default OFF. Artifacts:
`/workspaces/MagicDeckTester/build/scratch/reviewed-maze-current/guildgate-dominance-pilot-20261231.json`,
the corresponding `.out`, and `guildgate-dominance-pilot-20261231-logs/`.
