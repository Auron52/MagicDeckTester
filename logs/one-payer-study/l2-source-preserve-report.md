# Source-preservation guard and Alchemist route (2026-12-23)

This is a copy-only payer study on `wip/one-payer-study-20261222`. No live payer, defaults, profiles, or ground truth changed.

## 480-game source-state census

The 12-job pooled run covered the same 40 games per deck and seed as the corrected fixed and held-out score tables. All 12 live batch digests matched their archived runs. Its first-payment receipt recorded the full six-pip residual capacity vector and tapped permanent IDs. The offline guard first keeps native when its capacity dominates priced; on equal capacities, it also keeps native if its tapped-ID set is a strict subset of priced's. Otherwise it picks priced. Unknown vectors are excluded from the scored comparison.

| Corpus | First vectors | Scored complete phases | Equal-capacity source-preserve choices, scored | Native win-weight sum | Priced | Guard without source check | Guard with source check |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Fixed | 145 (1 unknown) | 84 | 6 | 5.012761 | 5.907246 | 5.992353 | 5.992353 |
| Held-out | 125 (1 unknown) | 83 | 11 | 6.495375 | 5.282609 | 5.495375 | 6.495375 |

Only two scored phases in each corpus were directional. The fixed Hinata loss is rejected by capacity dominance; the fixed Niv gain is kept. In held-out, capacity dominance rejects the Hinata loss; source preservation rejects the Alchemist gi29 loss. Thus the guard avoids every observed loss and retains the observed fixed gain in this small scored set. The held-out score ties native; this is not sufficient evidence to ship the payer. Of 270 first vectors, 101 known vectors lack a complete scored join and two have unknown capacity.

The source-preservation condition is deliberately narrow. It is not a proof that untapped source IDs are the right general soft ranking: a tap can have activation, aura, type, or timing consequences that the six-pip vector does not express. The script is an offline selector over copied receipts, not a live decision rule.

## Exact Alchemist gi29 mechanism

The two post-Wish boards have the same named hand, battlefield, breakpoint inventory rule (`LIFE-HAND+LOOP-UMBRA+FIN-STAFF-HAND-DIG`), and aggregate `AvailableManaPool` (`G3,wild1`). Native leaves Forests 32 and 27 open and has `G1` floating; A0/priced taps both and has `G3` floating. The copied native continuation has the Combo Off route, and its provider trial proves a six-link win. The priced provider sees the rule as possible but its trial returns 0 with no links. It then omits Combo Off. The direct next `Crab Umbra` cast remains payable on both boards.

With `MTG_UNTAP_LOOP_KILL_FOLD=0`, the priced frontier expands from one to nine checked plans but still has no lethal plan; native has one lethal among ten. The default kill fold compounds the menu difference, but it is not the cause of the lost win. With `MTG_NO_BP_ENUM_CACHE=1`, the A0 plan remains nonlethal, so the breakpoint enumeration cache is not the cause either. The exact live game digest is `333c60765d983d6a` in each replay. The source layout changes what the route can execute; equal aggregate capacity and immediate cast affordability cannot substitute for an actual copied continuation.

## Reproduction

Run `python3 scripts/one_payer_one_pip_guard.py logs/one-payer-study/l2-source-state-fixed.log.gz logs/one-payer-study/l2-segment-sixdeck-scores.tsv --capacity --source-preserve` and the same command with `l2-source-state-heldout.log.gz` and `l2-one-pip-heldout-scores.tsv`. The archived pooled raw receipt and batch log are `l2-source-state-480-study.log.gz` and `l2-source-state-480-batch.log`. The route-offer trace is `l2-route-offer-gi29-stderr.log.gz`; `l2-route-nokillprobe-gi29-stderr.log.gz` is the kill-fold-off comparison. Use `MTG_MANA_L2_STUDY_ROUTE_PROBE=1` only on a focused replay: it is default off and emits every route offer to stderr.

The next candidate should price the planned post-breakpoint route and reusable source state, then be measured against native and oracle frontier options on complete, nonoverflow scenarios before any live payer A/B.
