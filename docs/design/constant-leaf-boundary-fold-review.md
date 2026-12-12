# Review of constant-leaf folds at a turn boundary

## Proven case

Mana redesign report128 and logs/mana-proto-a/crossing766-772 retain an
original-engine actuald8/b0 miss: Maze1060884 winsT7 instead of the available
T6. CrossingLandUncoveredPending suppressed Manabond/Burgeoning choices at a
constant next-turn leaf, although their puts and the off-main win occur in
the current round. Restoring that existing axis recoversT6/8,875units versus
T7/205,199. Full4,854units and680controls pass; no global cache or horizon
disable. This proves that the future leaf alone cannot justify folding every
event in the crossing.

## Remaining evaluation

Read the actual source before changing another consumer:

- FaceUpUncoveredPending covers an opponent-end-step flip/put and currently
  checks EchoEdgeFoldHere.
- BoundaryFan::InitReanim checks the same fold before both the end-step Grace
  axis and the next-upkeep Emeria axis. Their event timing differs.
- Echo, upkeep tutor, Horn, dredge and other beginning-phase axes concern
  later events; the crossing-land counterexample does not establish that their
  folds are wrong.

These are review candidates, not demonstrated failures. Inspect card data
and shared effect resolution to find whether a choice can change a current-
round win. For each suspected miss, preserve the common starting state and
compare the omitted choice with retained play. Verify actuald8/b0 behavior
before using it to justify notable costs or additional strategic branches.
A tie, capped diagnostic or unmeasured interaction is not an exclusion proof.
If a current-round win is demonstrated, correct that consumer's timing/
coverage and its census, retaining future-leaf folding only where sound.

No broad default, provider prune, GT change, clean-ledger allowance or global
branch expansion is authorized by this review note. It is remaining mana-
redesign investigation before freezing source for the next long population.

## Adjacent evaluation, 2026-12-12

The adjacent candidates were compared with retained play before being called
useful or redundant. Raw experiments775–781 retain the distinctions:

| Candidate | Retained versus alternate | Measured result |
|---|---|---|
| Grace already on board, Bond payoff, Kami in graveyard | Return Kami versus gain1 with opponent at1 | Alternate kills now. Original crossing increments anyway; correcting shared win timing alone recovers the actual8 win. |
| Grace cast next turn | Same mode comparison after making Grace castable | Timing-only source recovers at actual8. DirectGrace also recovers at1 through the existing main-plan pin fan. Neither is evidence of a Grace-fold d8 miss. |
| Soulstoke, Awakening, tapped basic lands, Wanderer/Lynx in hand | Default Wanderer body versus Lynx's lethal nonbasic-land entry | Main put cannot pay. Awakening funds opponent-end-step put. Timing-only actual8/unlimited reportsT4 in both main modes, while the explicit legal Lynx crossing winsT3. Useful miss780/781. |

The Soulstoke board uses supported cards and real resolution menus. It is a
constructed legal state, not a measured population frequency or CPU gain.
Failed778 (missing include) and779 (absent Thunderblust in the initial fixture)
are fixture errors; they provide no engine evidence. Corrected780 uses
Maelstrom Wanderer, whose put does not cast its cascade spells.

The proposed correction preserves every realised opponent loss before turn
advance, restores current-round FaceUp menu coverage and removes its census
edge exemption. Grace is separated from next-upkeep Emeria: existing cast
pins already cover the direct tests; Grace entering through Replenish needs
an explicit test of the boundary path. That Replenish subcase executes and
passes after the discovery ordering correction in788;786 did not execute it.

Intermediate coverage alone leaves a tapped-source gap. GDB787 traces it;
strict788 needs Soulstoke attack2 plus Lynx entry10 against twelve life and
still misses at actual8. The final pre-check anticipates Awakening's untap
for an otherwise eligible source, and the crossing learns the actual menu.
Final789 passes122 assertions and zero uncovered searched choices. Full792
passes4,856 cases/3,858,295 assertions, zero skips; all680 controls791 have
exact play/work/final fingerprints. Native Maze793 retains its actual8 win.
Report129 and archive endstep775-793 retain the intermediate nonzero census
and every red/green distinction. No generic proof excludes body-only lines
by name. No new menu or cast ordering is introduced; future-only axes keep
their existing folds. Population CPU/quality remain unmeasured on this source;
these scoped results are not a completed population audit.
