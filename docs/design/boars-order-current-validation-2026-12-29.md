# Boars: current-source check of the reviewed cast order

The USER approved the complete Boars order on 2026-11-14 in
`docs/design/boars-cast-order-2026-11-14.md`. The current provider ships
it default ON through `MTG_BOARS_CAST_ORDER`. Its ranked groups are
Herald's Horn, Lightning Greaves, Herald of Ilharg, cheap creatures
ordered by cost and name, Ilharg, End-Raze, then Decimator. The payable
Greaves-hasted mana-creature exception remains part of the order.

## Fresh paired play

Binary `build/scratch/phantom/mtg.ph4` uses guarded source `1d37e0e50`.
The shipped profile and value play were used. Arms differ only in
`MTG_BOARS_CAST_ORDER`. Standard has 1,000 pairs from seed 9980001;
2HG has 500 pairs from seed 9990001, 30 starting life and two opponent
heads. Each pair shares seed and game index.

| Format | Pairs | Order faster | Order slower | Changed play digest | Search units on/off | CPU on/off |
|---|---:|---:|---:|---:|---:|---:|
| Standard | 1,000 | 3 | 1 | 462 | 0.98372 | 0.97983 |
| 2HG | 500 | 6 | 0 | 224 | 1.00228 | 0.99991 |

The standard slower game is index 629, seed 9980630: generic wins T4
and the reviewed order wins T5. Exact replays reproduce T4/T5 at the
deck's depth-6 / 40 ms setting and at depth 8 / unlimited budget. This
is a persistent change, even though the aggregate sample gains two
turns in standard and six in 2HG. Exact traces in
`build/scratch/boars-order-current/traces/` identify the cause. On turn
3 the generic arm leaves Lightning Greaves in hand, casts Herald of
Ilharg, then Zhur-Taa Druid, adding Herald's two counters. On the same
draw the reviewed arm casts Greaves and Druid, equips the Druid for
haste, taps it to fund Herald, and thus casts the Druid before Herald.
Turn 4 draws End-Raze Forerunners; the missing counters make that
attack nonlethal in the reviewed arm. The Greaves-funded line is legal
and follows the USER-approved mana-creature exception. The searched
cast set differs; the order does not drop or mis-sequence a chosen
cast. The batch, replay, traces and wins are in
`build/scratch/boars-order-current/`.

**Verdict:** the complete USER-reviewed default-ON order passes
current-source validation. It saves eight turns net across these
1,500 pairs at essentially unchanged CPU. The one persistent slower
game is a legal, draw-sensitive cast-set choice, not an order or rules
failure. Keep its seed as a documented strategy case for later deck
tuning.
