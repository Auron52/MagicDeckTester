# Retiring the native rungs under the NC guard (2026-12-26/27) -- FINAL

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


## (a) Held-out NC A/B (seed 9900001, `MTG_NC_SEARCH=1`, `mtg.ret`, arms `__base` flag off / `__ret` flag on)

Ran in five pooled batches plus a 4-game pilot screen (`build/scratch/nc-retire/ab1..ab5`, `pilot`, `chain.log`),
because NC search ignores the play budget and several decks' games ran for hours (see
`docs/design/nc-search-intractable-decks-2026-12-27.md`). Pooled with `logs/partial-line/nc_retire_pool.py` (pairs by
gi; a partial job pairs only games finished in BOTH arms; a (deck, arm, gi) seen in two batches must agree: **0
conflicts**). Loss-penalized win turn, unwon = 9.

**49 decks fully paired (200/arm; jumbo, keepmana, lhc, minotaur 100/arm) + 7 partial = 10,419 paired games: 1 faster,
2 slower, net +1 turn (+0.0001 t/game).** 37 of 49 full jobs byte-identical digests; 12 moved digest (bruna,
dragonstorm, elves, fluctuator, fungusv3, mirrorwing, morph, selesnyav2, storagelands, stuffy, th, wwelves), all but
three with every win turn unchanged.

| Deck | paired | faster | slower | net | note |
|---|---|---|---|---|---|
| dragonstorm | 200 | 0 | 1 | **+1** | gi185 3 -> 4 (verdict below) |
| stuffy | 200 | 0 | 1 | **+1** | gi75 4 -> 5 (verdict below) |
| th | 200 | 1 | 0 | -1 | |
| 46 other full decks | 9,200 | 0 | 0 | 0 | |
| partial: elementals 80, fivecolour 199, goblins 198, gods 40, greenstompy 198, hydras 105, pd 199 | 1,019 | 0 | 0 | 0 | games unfinished in either arm excluded |
| edf | 0 | - | - | - | base 122, ret 0 when stopped: unpaired |
| Not run: 19 pilot-excluded NC-slow decks + 6 known NC-intractable (niv, alchemist, walls, mazesend, hinata, cyclone) | | | | | NC cost, pre-existing |

**Decks with net > 0: Dragonstorm +1 and Stuffy Doll +1** (one game each; both recover, below). Sea Creatures never
wins under NC in either arm (pre-existing; in the issue doc).

### Slower games
Both are K=8 sampling near-ties in `ReshuffleAvgChoosePlan`, flipped because the retired rungs changed a payment in
one or two of the sampled honest rollouts (the payer found a faster sampled line), not a payment defect in the played
line:
* **Dragonstorm gi185 (3 -> 4).** T1 land: base plays Mercadian Bazaar (avg 5.375 vs Unclaimed Territory 5.375, tie
  broken by order), ret plays Unclaimed Territory (one sample faster under ret: 5.250). The Bazaar's storage counter
  funds the T3 kill in the real game. (`MTG_NC_TRACE=2`, `build/scratch/nc-retire/s2/logs/ds_*.trace`.)
* **Stuffy Doll gi75 (4 -> 5).** T3 second main: base casts Loran's Escape (5.375 vs pass 5.500), ret passes (pass
  5.250 vs Escape 5.375); the Escape's scry bottoms a Mountain and the next draw is the Spiteful Sliver that kills T4.
  (`s2/logs/st_*.trace`.)
* `--depth 8 --budget-ms 0` with `MTG_NC_SEARCH=1`: **both unchanged** (dragonstorm 3/4, stuffy 4/5, byte-identical to
  the play setting). NC plan choice reads neither the play depth nor the budget (`MTG_NC_K`=8, `MTG_NC_DEPTH`=2,
  `budget == nullptr`), so this repro cannot move it; recorded as such, not as unrecovered.
* **A stronger NC search recovers both**: `MTG_NC_K=16 MTG_NC_DEPTH=3` (still non-clairvoyant) gives ret = base =
  T3 (dragonstorm) and T4 (stuffy; the two arms byte-identical).
* Clairvoyant play (no NC; the slot is not read there): T3 and T4 in both arms.
Verdict: both are NC sampling noise that a better-sampled non-clairvoyant search removes. Mitigation items only.

## (c) CPU
Summed `cpu=` over the fully paired jobs: **ret/base 0.9697 (-3.0%)** over 103 base core-hours. Minotaur's two arms ran
in different batches (+93% from contention), so it was re-run with both arms in one batch: -4.75%
(241,228 -> 229,760 ms) and that figure is used. Per deck: 44 of 49 cheaper; up: knights +3.3%, kittyv3 +2.0%,
fungusv3 +2.0%, martyr +0.9%, stuffy +0.2% (per-job CPU in a shared 32-worker batch carries a few % of noise).

## (d') NC flag-off identity
`identnc` jobs (flag off, NC, seed 7320001, 8 games) vs head `5066130b0` (`search-demand/identnc.head.dig`): bruna
and elves from ab1, selesnya_lifegain and stompy_surprise re-run (`s2/misc.*`): **4/4 identical**.

## Verdict and change
Clean: 1 faster / 2 slower over 10,419 paired NC games, both slower games recover under a stronger non-clairvoyant
search, -3.0% CPU, default play identical, no reference stops replaying. Under the adoption bar no deck gains in turns
(this is a simplification + CPU change); Dragonstorm and Stuffy Doll each carry net +1 from those two noise games.
The slot is deleted: `RungsRetired() = LiveOn()` (viewer included), HeuristicArm `NC_RETIRE_RUNGS` removed, stale
"outside the NC guard" comments updated. The NC guard's fixed prefix (no re-choice past a hidden event:
`NcRechoiceAllowed`, `LiveFrameWhy` 9) is unchanged.

## Validation of the deletion (binary md5 cac5bcfac0fa..., `build/scratch/nc-retire/s2/validate.log`)
* Non-NC identity, 12 decks x 40 games (seed 7310001) vs head `5066130b0`: **12/12 identical** (`s2/ident.final.dig`).
* NC: the final binary (no flag) reproduces the `__ret` arm's digests on 7 decks x 200 games (breaching, burn, colossus,
  critter, dragonstorm, knights, th; the latter two digests that moved): **7/7 identical** (`s2/ncequiv.out`).
* Strict viewer replay (1,153 references): 474 ok / 678 repaired / 1 beaten / 0 failures, **every reference's status
  identical to the retire-on run**; no reference stops replaying (`s2/vpc.final.out`).
* Scenarios: **810/810 pass**.
* `./build.sh release -- --target mtg-test` + `scripts/unit_par.sh`: **5,440/5,440 test cases pass**.
* Budgeted (non-NC) GT does not move (identity above), so no tier re-run.
