# Dragonstorm 1534904: scalar walk widening ablation

2026-12-15. The fixed composite candidate's pinned Release binary (`bdf6b271bdf17333ea92a0df014eb4314da2570d69553ea518bf66c01a2effe4`) ran exact original/A one-game jobs with `MTG_MANA_SOLVER_PLAY_STATS=1`. Both reproduced the published turn, digest and unit row. The A arm made **6,406 gate asks, 0 pay admits, 6,406 refusals**, and no consider asks. This whole-game diagnostic alone shows that no positive A payment verdict was used on this seed; it does not distinguish the other ways augmentation changes enumeration.

An isolated private source commit `0b90c0aa9a53759331a3e8353aace18bfd28284d` adds comparison-only `MTG_AUGMENT_WALK_EXTRA=0` at `TurnSolver::EnumeratePlans`' optimistic scalar walk bound. Unset/default and explicit `=1` retain the fixed candidate's widening. The source patch and Release binary SHA-256 (`2200ea14c2d10568b8df51dde80e4c818e4c9c8879c95a06ed79ebb536d41d09`) are archived. Five one-worker exact-seed controls use the shipped 20 ms profile and the same composite flags. All exit 0 with no forecast divergence.

| Arm | Game row | Fallback depth-2/3 units | Depth 4 | A gate asks / pay admits |
| --- | --- | --- | --- | ---: |
| Original, flag unset | T7; original digest; 46,753 units | 1,621 / 4,336 | enters | 0 / 0 |
| Original, walk widening off | exact original row | 1,621 / 4,336 | enters | 0 / 0 |
| A, flag unset | loss; published A digest; 36,908 units | 1,642 / 4,801 | skips | 6,406 / 0 |
| A, flag explicitly on | exact published A row | 1,642 / 4,801 | skips | 6,406 / 0 |
| **A, walk widening off** | **exact original T7 row** | **1,621 / 4,336** | **enters** | **7,231 / 0** |

With widening off, every depth-2/3 candidate cost also matches original: the extra 7/7/7 and 142/151/172 units in the three pass candidates disappear. A's payment gate still runs and refuses every ask. Thus **scalar walk widening is the causal path for this seed's 486 extra fallback units and lost play win**. This is a comparison-only diagnosis, not a candidate fix: the widening exists to make resource-funded subsets reachable, and removing it generally could lose useful lines. The exact mechanism within widening—extra odometer positions or suppression of the selection-exact gate when the bound widens—remains to be separated.

The independent verifier checks raw game rows, pass and candidate costs, the on/off flag semantics and payment-stat lines. The SHA-256 receipt checks every archived file. No fixed candidate source, shipped profile, shared default, ground truth, reference game or adoption status changed.
