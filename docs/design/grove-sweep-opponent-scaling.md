# Grove sweep: per-opponent scaling

## Observed defect

The no-spell Grove of the Burnwillows sweep is already implemented. It does
not need a new strategic branch. However, its shared helper passes one gain
to OpponentGainsLife, while the ordinary coloured payment tap passes one gain
per opposing head. OpponentGainsLife itself applies the supplied total.

Authored red802 starts at turn3 with Grove and Tainted Remedy, no hand, a
Forest library, and opponent life equal to the number of opposing heads.
It uses the real AntiLifegain provider and card definitions. At one head,
manual tap and sweep both win now. With two opposing heads, the real
coloured tap reduces team life2→0; the sweep only reduces2→1. Actual
FullSearchLine depth8/nullbudget reportsT4 instead of the legalT3.

The freshly built test fails only the three 2HG checks: life total, realised
win, and unlimited search win turn. Build/test own exits are0/1. Raw red802
log/patch and frozen mtg-test-i106-grove-red are in the mana scratch s8; its
JSON receipt includes source/test hashes. The current benchmark binary is
unchanged i106 from1b05d4c21 / source tree20e72b128f62a0ed40a05cf092beed9f1229f502.

## Validated correction

Build807 corrects TapDripLandsIfUseful's gain by OpponentHeads(), preserving
its source argument and other policy choices. This is effect scaling, not an
extra cast order, payment branch or provider prune. The authored original8
miss now winsT3 at one head and2HG:20focused assertions pass.

Fresh full813 passes4857cases/3858315assertions/0skips. Targeted811 compares
160games per binary on AntiLifegain and its ModernRWBurn subclass, both
formats/payers, with deliberate serial worker reuse. All win turns remain
unchanged; one-head play/work/finalFP are exact. Eight records change digest
and finalFP: four2HG AntiLife seeds in both payment arms. Seed1060009 also
uses184fewer work units per payer; all other work stays exact.

Trace828 replays all four changed seeds before/after, matching their original
untraced play/work exactly. Openings, actual decisions, combat damage and all
board fields except opponent life stay exact. Grove under Plague Drone now
loses the proper extra1per sweep for the second opposing head. ATTACK.oppLife
is a resulting-total log field, not a changed attack decision. NoFD/board/
enabler mismatch. This sample has no earlier win; the authored actual8 miss
supplies the useful recovery. It is not a population or CPU equivalence claim.

Frozen i107 engine SHA is
c711e5279fa32408e65be2b1c20476a7ec4410d96110b6ca8510d2a885c31f0f.
Exact source patch, hashes, commands, full units and controls are retained in
grove807-828 (87verifiedmembers); red802 is in utility802-810. The running
whole798 population remains its actual immutable i106 binary. No GT, tier,
default or mana-clean ledger change.

## Current population scope

whole798 is an exact177,000-game replay on frozen i106. scope803 reads all
17,700 actual provider banners and job head counts. Its17,000 two-head games
use AccomplishedAlchemist, EldraziFlicker, Gods, JumboCactuar, LandfallElementals,
MazesEnd, Cyclone or Fluctuator. Their inheritance reaches the defaultfalse
OpponentLifegainUseful hook, so the changed sweep statement is not reached.
AntiLifegain and its ModernRwBurn subclass are absent from that two-head
cohort. One-head calls multiply by1.

This is a reachability review for the proposed statement. It is not a patched
population run or CPU equivalence claim. Keep whole798 attributed to its
actual frozen binary. Confirm the input scope and affected format checks
when integrating the correction; do not silently relabel old measurements.
