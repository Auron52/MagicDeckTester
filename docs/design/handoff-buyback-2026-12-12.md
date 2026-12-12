# Buyback handoff — 2026-12-12

Worktree: `/workspaces/MagicDeckTester2/.claude/worktrees/buyback` on branch
`buyback-analysis`. Continue from [the analysis ledger](analysis-Buyback.md),
which records Stage 1–5 evidence and the detailed 2026-12-12 A/B results.
The user has parked Donate and wants Buyback continued. Use at most six
threads for normal work and twelve only while landing under the push lease.
No Buyback push or landing has been done.

## Current state

All six new Buyback cards and their viewer decisions were implemented in
Stage 2. The live cost audit matched 823/823 entries; the offline field audit
checked 1,039 cards with zero hard mismatches or unfetched entries. The
current optimized Release build completed successfully. All 26 Buyback
scenario fixtures pass, including same-turn paid Sprout recast, green Convoke
payment without double tapping, human choice of physical Convoke bodies,
Anvil imprint/decline and discount, full human/unpruned options, Pool/fallback
fetch targets, Sprawl decisions, and the T5 Brainstorm/Sprout win.
`git diff --check` passed.

The earlier live viewer audit passed six games from seed 9001 through turn 8,
surfacing all seven expected decision types. It used engine defaults because
the Stage 4 profile does not yet exist. A profile-backed sweep is still due.
Provider routing was confirmed independently with `provider=Buyback` in a
temporary one-game manifest; the global provider audit still has unrelated
Landfall/Selesnya flags. Fetch hold remains reviewed but unoptimized: both
fetches crack immediately in autonomous play, while human/unpruned can hold.

The fixed Stage 4 analyzer/profile and formal pooled cost gate are **open**.
An earlier PGO cost probe failed at a 4.95-times-Hinata lower bound; the hard
same-binary Release seed 7611 still takes 37.396 seconds under the broad
experimental bundle versus Hinata's 6.057 seconds, a 6.17-times ratio for
that one tail. It is not a pooled gate result. Do not start the fixed
1,000-game analyzer until a viable cost route is measured.

## Source switches and current recommendation

Default-on, previously adopted: `MTG_BUYBACK_CAPSIZE_PRUNE=1` and
`MTG_BUYBACK_SPRAWL_COLORS=1`. Both retain human and unpruned legal menus.

New **default-off** user-guided policy switches:

| Switch | Effect |
| --- | --- |
| `MTG_BUYBACK_POOL_FETCH=1` | Prefer and narrow to Breeding Pool when legal and life >3; ordinary targets when absent/low life. |
| `MTG_BUYBACK_SPRAWL_BLUE_RULE=1` | Name blue unless at least two blue sources and fewer than two green sources exist. |
| `MTG_BUYBACK_ANVIL_FODDER=1` | Offer inert instant imprints first; protect the sole Sprout; keep human/unpruned full. |
| `MTG_BUYBACK_DISCARD_ORDER=1` | Apply the shared Buyback shed ranking to cleanup and the Brainstorm experiments. |
| `MTG_BUYBACK_DISCARD_SINGLE=1` | Try one ranked ordinary cleanup discard. |

The shared ranking follows the user's current hand priorities: retain the
last Sprout, a needed Anvil plus Crystal or two Instant Anvils, one useful
draw spell, and roughly two lands plus one *usable* accelerator in a tight
empty-board opener. A fourth mana source ranks below the first draw when
pieces are missing. At about four mana, surplus Birds, unavailable lands and
Growth Chamber, Exploration, then Sprawl and usable lands become easier
sheds. Inert Burst/Capsize are expendable spells but useful Anvil fuel;
Brainstorm/Whispers are more valuable because they are live spells and also
Instant imprint fuel. Extra reducers shed early once the route is secured.
Human and `MTG_UNPRUNED` retain complete legal choices.

Other default-off experiments: `MTG_BUYBACK_BRAINSTORM_SINGLE=1` is known
unsafe; `MTG_BUYBACK_BRAINSTORM_TWO_PLANS=1` is now known unsafe on held-out
seed 7802; `MTG_BUYBACK_SELF_COUNTER_PRUNE=1` has a seed-7102 budget-order
regression; `MTG_BUYBACK_CAPSIZE_TARGETS=1`, `MTG_REMAND_RADIX_SKIP=1`, and
`MTG_BUYBACK_M2_NO_REACH=1` did not yield a compelling full-game saving.
Keep them off. A main-2-only Sprout cast rule has **not** been implemented:
main-1 may convoke with attack-ready creatures before they tap to attack.

## Latest paired evidence

All figures below use one current Release binary, depth 3/budget 20 except
hard seed 7611 (depth 5/budget 20), with one worker per diagnostic game.
The "joint" arm enables all five new policy switches plus two-plan
Brainstorm and self-counter pruning.

| Seed | Control | Joint |
| --- | --- | --- |
| 7102 | T7, 8.699 s, 95,885 units | T8, 16.700 s, 139,596 units |
| 7105 | loss by T8, 76.647 s, 1,170,464 units | T8, 20.333 s, 300,794 units |
| 7611 d5 | loss, 112.526 s, 611,877 units | loss, 37.396 s, 326,703 units |
| 7800–7802, 3 games | two losses and one T8 win, 167.139 s total | three losses, 127.756 s total |

The held-out 7802 T8 win is lost by the **two-plan Brainstorm flag alone**
(73.505 s, 1,344,974 units). Self-counter pruning alone preserves T8
(78.738 s, 2,204,525 units). All five new policy flags without those two
older cuts also preserve T8 (58.505 s, 1,346,434 units). The two-plan rule
is the immediate quality blocker; investigate its first decision divergence
and decoupled shuffle salts before any revision. Keep it off for adoption.

Pool-first alone made unsalted seed 7102 T8 and slower. The control and
Pool-first winning traces *both actually fetch Breeding Pool* on turn 2;
their first divergence is the earlier turn-1 Brainstorm putback selected by
finite-budget search. With decoupled shuffle salts 1/1001 and 2/1002,
Pool-first and control have identical outcomes and digests (T8 and T7,
respectively), and Pool-first is slightly faster. The original-seed T7
discrepancy is shuffle-sensitive; it does not prove Pool is a poor target.
Sprawl-blue, Anvil-fodder, and discard-order individually preserve 7102 T7.

## Next work

1. Keep two-plan Brainstorm off. Inspect seed 7802's first divergence and
   whether its lost T8 line is known-information value or a shuffle artifact.
2. Measure the new five policy switches with the older lossy cuts off on
   more disjoint games. The one 7802 replay preserves its win, but this is
   insufficient for adoption or a pooled cost claim.
3. Re-census depth-5 seed 7611 with viable policies to identify the largest
   residual branch family; then test a quality-preserving cut. Old two-plan
   census found large overlapping Sprout, Sprawl, Anvil, Crystal, Whispers,
   and self-counter rider mass. Preserve human and unpruned full legality.
4. When the projected cost is viable, build PGO+LTO with explicit
   `PGO_THREADS=6`, run the formal same-run Hinata cost gate, then the fixed
   Stage 4 analyzer/profile and remaining Stage 5 verification. Update the
   ledger and only land under the user's push lease.

Useful paired commands (from this worktree; keep no more than six workers
for normal work):

```bash
MTG_BUILD_JOBS=4 ./build.sh
timeout 180s bash scripts/box_lane.sh --slots 1 -- \
  build/Release/mtg --batch /tmp/buyback_policy_7802.json --threads 1
timeout 180s bash scripts/box_lane.sh --slots 1 -- \
  env MTG_BUYBACK_POOL_FETCH=1 MTG_BUYBACK_SPRAWL_BLUE_RULE=1 \
      MTG_BUYBACK_ANVIL_FODDER=1 MTG_BUYBACK_DISCARD_ORDER=1 \
      MTG_BUYBACK_DISCARD_SINGLE=1 \
  build/Release/mtg --batch /tmp/buyback_policy_7802.json --threads 1
```

The `/tmp/buyback_policy_*.json` manifests and paired logs are machine-local
diagnostics, not committed fixtures. The committed scenarios and this ledger
contain the durable checks and findings.
