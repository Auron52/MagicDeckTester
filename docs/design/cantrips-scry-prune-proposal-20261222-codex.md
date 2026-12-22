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
