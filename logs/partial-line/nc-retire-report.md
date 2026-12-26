# Retiring the native rungs under the NC guard (2026-12-26) -- INTERIM

Branch `wip/nc-retire-rungs-20261226` off `5066130b0` (not landed). Change: `52df21a2f`, a temporary heurarm slot
`MTG_NC_RETIRE_RUNGS` (default OFF): `RungsRetired() = LiveOn() && (!NcGuardOn() || NcRetireRungs())`. The guard's
fixed prefix (no restart past a hidden event, `NcRechoiceAllowed`, `LiveFrameWhy` 9) is unchanged; only the 15 rung
gates (13 in ManaPayment.cpp, 2 in TurnSolver.cpp; e.g. line-spare tight, ramp-feed route, haste keep, unseen-keep
scarce, on-demand lump keep-owed, leftover line swap) stand down, as they already do in clairvoyant play. No
search-demand code. Prior evidence (search-demand A/B, seed 9800001, 20 decks x 50): arm r 998 paired NC games,
0 faster / 0 slower over 1,000 (final), 4 decks' payments moved, -2.37% CPU.

## (d) Default autonomous play byte-identical
* Non-NC, 12 decks x 40 games (seed 7310001): head `5066130b0` vs this branch, **12/12 job digests identical**
  (`build/scratch/nc-retire/ident.{head,ret}.dig`). Outside NC/human play `!NcGuardOn()` short-circuits, so the slot
  is never read.
* NC flag-off identity: `identnc` jobs ride in the A/B batch (compare with `build/scratch/search-demand/identnc.head.dig`).

## (b) The viewer (`NcGuardOn` is true in human play)
What changes: the engine's automatic payments of human-committed casts (no manual tap) are made by the line payer
without the rungs, and plan enumeration's feasibility payments likewise, so menus can change size.
Strict reference replay (`viewer_protocol_check.py --strict`, 1,153 references, 32 workers):

| Arm | ok | repaired | beaten | play-drift / shuffle-dead / board-diverged / enum-gap / mull-drift / contract-fail |
|---|---|---|---|---|
| retire off (= head) | 480 | 672 | 1 | 0 / 0 / 0 / 0 / 0 / 0 |
| retire on | 474 | 678 | 1 | 0 / 0 / 0 / 0 / 0 / 0 |

**No reference stops replaying.** 6 move ok -> repaired, each with the SAME outcome and only stale menu indices
repaired (the menu's size changed): Blood Sun s11_gi10 (2 indices) and s12_gi11 (2), Buyback s10_gi9 (1), Keep Mana
s3_gi2 (4), NivMizzetCombo s4_gi3 (1), Walls s6_gi5 (1). No reference moved the other way. Wall: 180 s off, 183 s on.

## (a) Held-out NC A/B -- RUNNING
`MTG_NC_SEARCH=1`, every regression-suite deck except the six NC-intractable ones (niv, alchemist, walls, mazesend,
hinata, cyclone: their NC games do not finish in useful time), 76 decks x 200 games x {base, ret}, seed 9900001
(disjoint from 9800001..9800050), one pooled batch (`build/scratch/nc-retire/ab.*`, started ~09:59 UTC; started beside
the search-demand A/B's last 8-game tail, so not under the big-run lock for its first part).
Analyse: `python3 logs/line-payer/arms_compare.py build/scratch/nc-retire/ab --moved build/scratch/nc-retire/ab.moved`
(ignore the identnc arm rows).

## (c) CPU -- from the A/B (cpu% column, same batch)

## Pending
Slower games at d8 b0 / NC + clairvoyance check; if (a) clean: delete the slot and the guard term (retirement
unconditional), keep the viewer retired too (the replay gives no reason to keep its rungs), run scenarios + full mtg-test.
