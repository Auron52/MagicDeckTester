# FiveColour reviewed scaling-dork fallback: current-source check

The 2026-08-19 user-reviewed order gives Bloom Tender and Faeburrow Elder two
positions with Greaves live and fewer than five domain colours: after a
domain-completing cast when that pays, or near the front when the line needs
the dork's mana. `FiveColourProvider::CastOrderFallbackRanks` encodes those
positions, but the range ladder is gated off for this provider. This branch
adds `MTG_5C_RANGE=1` as a default-off trial lever.

The older October probe no longer distinguishes the arms. On a four-land
board with Mana Cannons, Greaves and a ready Deathrite, hand Bloom Tender and
Cosmic Spider-Man, both arms cast Bloom before Spider-Man and win on turn 4.
With the lever on, `MTG_ORDER_RANGE_PROBE=1` confirms the ladder moves Bloom
from its ideal slot to the front. With it off, the newer unlock-order search
already finds the payable sequence. The current engine therefore recovers
that formerly missing line without this lever.

Paired current-source screen: 300 standard games, seed 18004001, and 150 2HG
games, seed 18104001, with the current value play settings. ON versus OFF:

| Format | Faster | Slower | Net turns | Work ratio | CPU ratio |
|---|---:|---:|---:|---:|---:|
| Standard | 0 | 0 | 0 | 1.0001 | 0.9943 |
| 2HG | 0 | 1 | +1 | 1.0001 | 1.0213 |

The 2HG loss is game index 87 (shuffle seed 18104088): OFF wins turn 5,
ON wins turn 6. It reproduces in a one-game chunk with `game_index=87` and
that seed. At depth 7 and 160 ms (four times the shipped 40 ms), it remains
turn 5 versus turn 6. OFF develops Greaves on turn 2 and Birds, Cannons on
turn 3; ON develops Birds turn 1 and the two Cannons on turns 2 and 3. The
different early line leaves ON's turn-five attack four damage short, despite
its earlier turn-four combat damage. Because the first difference precedes
the drawn Faeburrow, the full cause may include the searched future; these
traces establish the regression, not a local casting mistake on turn 4.

**Verdict:** keep the fallback default OFF. The approved preferred ranks
remain enabled, and the current unlock-order path pays the concrete line
that motivated the missing fallback. This trial showed no recovered win and
one persistent loss, so a larger held-out batch is not warranted for
adoption. Scratch manifests, paired output, and turn traces are under
`build/scratch/fivecolour-range-20261230/`.
