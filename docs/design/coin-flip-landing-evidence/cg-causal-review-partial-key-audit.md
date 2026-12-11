# Supplemental pending-source partial-key audit

Read-only follow-up against coin-doth-final at committed HEAD c477c195a06ccb8942b4db63e804d8f1bf25afdc, source tree 2bbdcde56f140fc16cb06d7c133ebd43623d2ee8. Root may be integrating fixes concurrently; these are the omissions observed during review, not a claim about its subsequent working tree.

A pending Defense source is tied to a physical copy and a trigger ordinal. Two marked copies are not freely interchangeable merely because both markers are true. Conservative refusal or marker-plus-physical-number keys preserve the association. The current Creature Giving list alone cannot prove these generic surfaces unreachable during all suspended/upkeep resolutions.

| Surface | Source anchor | Recommendation | Role |
|---|---|---|---|
| PermIsPlainForFoldImpl | src/ai/TurnSolver.cpp:23869 | Refuse when upkeep_sac_tutor_source is true. | Shared live plain-permanent collapse guard. |
| LandfallTargetFoldKey | src/core/SpellEffects.h:13375 | Refuse marked sources. It bypasses PermIsPlainForFoldImpl. | Shared live target identity fold; several other target folds build on it. |
| RemovalSelfTargetFoldKey | src/core/SpellEffects.h:67391 | Add a value-gated marker domain and physical card number. | Live removal/sacrifice target identity classes. |
| HumanTwinPermanents | src/ai/TurnSolver.cpp:79380 | After identical-ID fast path, refuse if either source is marked. | Human protocol twin substitution must preserve original physical object. |
| RouteSig | src/ai/DecisionProviders.cpp:52751 | Value-gate pending queue, cursor, source records, and per-Permanent marker. The signature already carries scripted_doth_put at 52827 and card physical IDs through SigCard. | Live exact cache signature: AttemptCacheStore/Find at 55302/55311; also used for route rollback verification. EDF closed list lacks Defense, but the generic signature explicitly promises all mutable resolution state. |
| FungibilityKey | src/ai/TurnSolver.cpp:679 | Value-gate marker plus physical card number. | Diagnostic census only: Record uses it near 805; not itself a live collapse. |
| BoardSignature | src/ai/TurnSolver.cpp:3761 | Add marked source physical identity and queue/cursor when preserving its exact-board claim. | Diagnostic only: trace=nil users near 136635/136642. |
| LegendKeepOldDominates | src/ai/TurnSolver.cpp:47116; old-source test near 47175 | Refuse a marked old source. | Its VanillaCreature legendary restriction excludes current printed Defense; conservative consistency safeguard. |
| Payment parity checker | src/ai/ManaPayment.cpp:564 | Compare upkeep_sac_tutor_source. | Checker completeness, not a behavior change. |

All recommended additions/refusals are gated on nondefault pending state, retaining prior keys and fold behavior for decks without Defense. No engines, builds, source edits, or cache edits were performed by this reviewer.
