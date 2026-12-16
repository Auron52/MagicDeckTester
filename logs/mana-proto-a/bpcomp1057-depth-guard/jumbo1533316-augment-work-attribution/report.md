# Jumbo 1533316: augmentation work attribution

2026-12-16. This is a diagnostic of one shipped-profile loss, not a repair or a deck closure. The original engine wins on turn 4; prototype A wins on turn 5. The A depth-8/unlimited replay already recovers turn 4. All runs here used the isolated, clean diagnostic branch `wip/mana-proto-a-group-bound-20261216` at `289ae99ee2e83d14c7efb1830cb5c32d328b8fa5` (tree `c931875e717306326d3d6221652692bd885d3979`), Release binary SHA-256 `325745aa4e103b1178089ffb954d05e0a7b003509aa0d7150318b0931117aca6`. Its extra probes are default off and print only. The paired manifest copies the published old/A flags for seed 1533316 at Jumbo's shipped depth 6/20 ms profile. Common diagnostic flags were `MTG_BP_DEV_SEQ_ALL=1`, `MTG_DVS_DEFER_DEPTH_GUARD=1`, `MTG_DUMP_WINS=1`, `MTG_DUMP_UNITS=1`, `MTG_FD_ORACLE=1`, `MTG_P16_TRACE=1`, and `MTG_P17_LEDGER=1`; scoped traces used `MTG_GOB_ENUM_SCOPE_TRACE=2`, `3`, or `4`. The last flag's historical name does not limit it to Goblins. All engine jobs exited 0 with no forecast divergence.

## Exact ablation

| Arm | Only change | Win | Digest | Whole-game units | T1 depth-4 pass units | T1 depth-4 enumeration units |
|---|---|---:|---|---:|---:|---:|
| Original | Published original flags | T4 | `2096691d60279be1` | 5,610 | 5,375 | 5,036 |
| A | Published A flags | T5 | `42cd7cc4cc5971ed` | 19,520 | 17,783 | 17,530 |
| A, no core augmentation | `MTG_MANA_SOLVER_AUGMENT=false` | T4 | `2096691d60279be1` | 5,610 | 5,375 | 5,036 |

Both original and A start T1 depth 4 after identical depth-1/2/3 pass costs of 4/46/185 units. A's depth-4 work adds 12,408 pass units, crosses the 18,000-unit decision limit, reports no win in that pass, and falls back to a depth-1 result. The P17 ledger attributes 12,494 extra units to enumeration charge in that pass. The no-augmentation arm restores the original T4 and digest exactly, locating the mechanism in the augmented plan supply rather than the other composite flags. Disabling augmentation globally would remove A's known gains and is not a candidate repair.

## Where the extra work appears

The solo old/A runs isolate the scopes reached before the T1 decision's P17 line, avoiding ambiguity from later actual turns in a paired batch. These are projected search turns, not actual turns reached by the played game.

| Projected turn | Original scopes / raw visits / no-plan credit / billable visits | A scopes / raw visits / no-plan credit / billable visits | Same-state example, original → A visits |
|---|---|---|---|
| T3 | 65 / 639 / 0 / 639 | 72 / 4,939 / 369 / 4,570 | Key `f6167bae10ed04e9`, 128 → 2,104 |
| T4 | 185 / 11,037 / 0 / 11,037 | 164 / 35,371 / 320 / 35,051 | Key `c8e50819fe26554a`, 411 → 1,199 |

Each example has an identical state key and candidate-name list across arms, so this is a larger walk from augmentation at a matching search state, not just two unrelated played lines. The T3 example includes Finale of Devastation, Utopia Sprawl and Wild Growth; the T4 example includes Voyaging Satyr and Chariot of Victory. Candidate names alone do not prove which A-added subset is useful, and the scope key does not assert that the breakpoint plan lists match. The extra work is concentrated in wider plan enumeration; at T1 depth 4, A actually visits fewer P17 search nodes (102 versus 171) while paying more enumeration units.

`MTG_MANA_AUGMENT_ADDED_BEHIND=2`, an existing A-only ordering lever, leaves this seed at T5 with the same digest, units, and T1 pass costs. Earlier cross-deck evidence also found that moving all added plans behind old ones loses useful EDF lines at unlimited budget. This witness therefore gives no support to ordering alone as the repair.

The next source hypothesis is to avoid repeated wide augmented walks or to constrain augmentation with a sound, line-preserving condition at these projected states. It needs a source change, the known-witness replay, depth-8 recovery checks, and fresh broad paired validation before counting Jumbo closed. The December 22 gate still requires at least one of the three net-worse decks to close.

The archive includes exact manifests, stdout, and compressed stderr for the three-arm ablation, the paired T2 scope trace, solo T3/T4 traces, and the ordering ablation. Run `python3 verify-archive.py` and `sha256sum -c SHA256SUMS` from this directory to verify the receipts.
