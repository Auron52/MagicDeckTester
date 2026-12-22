# Cantrips whole-look scry prune — private proposal

Owner Codex `/root`; active overall goal01a29b50. ROOT25min timer431, overall
2h269, SAME-TYPE cleanup_continuity_backup (timer28) own continuity. No verified
continuation survives host/container death; keep owner turn active.

The USER explicitly requested significant Cantrips prunes reusing the discard
buckets and then clarified one threat and three total mana net of battlefield
and hand, with very few excess lands/threats in small Brainstorm hands. Their
full verbatim rulings are in analysis-Cantrips.md. The current private prototype
reuses that allocator for cleanup, Brainstorm, Sleight, Ponder, scry defaults and
scry order. Its scry prune currently keeps every distinct kept SET searchable;
for two distinct cards this still leaves four sets.

Proposed experiment: a provider-owned whole-look single-candidate hook for scry
and surveil, default false in the base provider. Cantrips opts in through the
existing experimental prune lever and owner-library gate. The mechanism returns
the provider's existing TopDispositionPick, whose Retain allocator sees the
whole looked set plus fixed hand. A per-card ScryVerdict cannot express a quota
across two offered threats or lands, so it cannot implement this joint rule.
No generic depth or breadth cap, no new engine greedy choice. Human/unpruned
and opponent-library paths retain their legal full menus.

This is UNADOPTED. Preserve the original strict-floor Ring missed-lethal failure
and the pending USER question; this experiment does not authorize a lethal
override. Original and repaired menus must be reproducible with original flags
OFF. Need actual candidate and resolution tests across small hands, held versus
deployed payoff, missing versus satisfied mana and open/spent drop, duplicate
cards, human/unpruned/opponent scope, and per-job restoration. Measure separately
from previous correctness fixes before a combined quality/cost verdict.

Next action: prepare a new private combined tree from the eleven clean exports
plus the committed cleanup/Portent followups. PRIMARY source remains frozen for
the no-trade strict report. Implement the hook privately, build through
./build.sh in the small lane after one current build releases its slots; pin
source/test/binary and retain negative, baseline and known-failure receipts.
This proposal is not a final profile, suite admission or Stage5 PASS.


Private combined implementation checkpoint14:35UTC: checkout
.claude/worktrees/cantrips-convergence-20261222-codex, branch
wip/cantrips-convergence-20261222-codex. Base725fc9550 combines original11exports
and cleanup/Portent48c9; sourcefd0afc9157e9a52f23fec0a65ca5fd8358c6bae8,
test7b09d9e88d5f238076344a1bc87a70c830c384bb. Triad fixture c77e079 test-only
followup also applied. ROOT sole owner; SAME-TYPE standby ACK received14:33.
New provider ScrySingleCandidate and per-job MTG_CANTRIPS_SCRY_PRUNE defaultOFF
implemented privately. It is additionally gated by existing cantrip-prune and
human/unpruned/opponent bypasses. Three meaningful cases check whole-look
quotas, actual owned Opt/Preordain count versus physical draw, and pool restoration/
neutral-provider/target scope. Tests not yet built or run. Known original
strict-floor Ring failure remains unchanged and unapproved.

Next: build mtg, mtg-analyze, mtg-cantrips-test and mtg-regression-test with
./build.sh release, MTG_BUILD_JOBS2, box_lane slots2/cap3; source stays frozen
while building. Capture exact commands/PID and verified completion+2h timer
before long work. No PRIMARY runtime changes; pre-prune scoring remains active.


Build launched14:36UTC, wrapper137885/session67017. Exact command:
`bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- env MTG_BUILD_JOBS=2 ./build.sh release -- --target mtg mtg-analyze mtg-cantrips-test mtg-regression-test`.
Log/PID/rc: PRIMARY build/scratch/cantrips-analysis-20261222/convergence-scry/build.*.
Completion571 and separate recurring2h572 VERIFIED (due16:36UTC); root25min431
and overall2h269 remain active. Build admitted; output lives on ext4 volume via
official build.sh symlink. Source2258506bcf97ee1d17b92fb87f060b54f2aff398,
test58c3ff43b4c403ff01bb0f58f20067b5a968f097, behaviorc59653b39.
Source/test frozen throughout build. Fresh SAME-TYPE cantrips_scry_prune_review
is read-only except its separate report; root backup ACK exchanged. No test
results yet. ROOT sole implementation/run owner; PRIMARYsrc stilla7bb frozen.

After normal0: pin fresh bins and run new three-case scry tests, normal combined
Cantrips (expect only unchanged Ring4assert failure), flags0baseline, human and
unpruned surfaces, CSV/restoration, human4Triad and CLI8groups. Review findings
are dependent work, not signoff. Then use explicit scry0/1 paired manifest for
small development diagnosis; PGO and full held-out quality/cost remain required
before adoption. Final original policy defaults remain USER-owned.
