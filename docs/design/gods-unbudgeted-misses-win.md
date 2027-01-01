# Unlimited search misses a turn-5 win (Gods, seed 2048, game index 46)

Found 2027-01-01 while checking a slower game for the Shrines landing. NOT caused by that work: it reproduces on the 2026-12-27 build of the shared
branch. Open, not being worked on.

## The defect

A legal turn-5 win exists, and an unlimited depth-3 search plays it. Unlimited depth 5 or more sees turns 1-5 from the first decision, so it must
find that win or an earlier one. It finds no win by turn 8.

| Settings | 2026-12-27 build | Shrines branch, payment rules on | Payment rules off |
|---|---|---|---|
| d3 b0 | T5 | T5 | T5 |
| d4 b0 | no win (574 s) | no win (975 s) | no win (757 s) |
| d5 b0 | no win (167 s) | no win (93 s) | no win (186 s) |
| d5 b30 (the regression row) | not run | T7 | T6 (the accepted result) |
| d8 b0 | not finished | no win, both formats (3.3-3.6 h) | not run |

At d3, d4 and d5 b0 all three builds play the same game (equal digests).

d4 b0 alone would not prove anything (from turn 1 it sees only to turn 4). d5 b0 does.

## The winning line (d3 b0)

- T1 Tendo Ice Bridge.
- T2 City of Brass, Magus of the Bazaar.
- T3 Gemstone Mine, Faithless Looting by flashback ({2}{R}).
- T4 Mystic Retrieval by flashback ({2}{R}).
- T5 Tendo Ice Bridge, Replenish ({3}{W}), attack for the win.

## Repro

    build/Release/mtg decks/Gods/Gods.cod --profile decks/Gods/Gods.profile.json --seed 2048 --game-index 46 --games 1 \
        --depth 5 --budget-ms 0 --ignore-play-profile --threads 1

Use `--depth 3` for the win (about 1 s).

## Where to start

- Play the winning line's first k turns, then search at d5 b0 from there. The first k that finds the win names the turn whose option is missing.
- Not investigated: whether a prune, a memo or the leaf drops it, and how many other games or decks are affected.
