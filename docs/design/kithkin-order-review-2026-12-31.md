# Kithkin: complete action-order draft

**Status (2026-12-31):** Proposed for user review. The current goldfish
deck has eleven distinct nonland names and two land names. No Kithkin
cast order is implemented here. The present `KithkinProvider` ties the
creatures at rank 10 and the other spells at rank 20; this table is a
proposed sequence for selected actions in its single main phase.

| Preferred position | Card or action | Reason |
|---:|---|---|
| Land | Play Plains or Mutavault | Use the chosen drop before casts it funds; the land choice and decision to hold the drop remain searched. Plains supplies the deck's white costs. |
| 1 | Cast Aether Vial | Begin its upkeep charge sequence as early as possible. Its charge choice and creature put are separate actions. |
| 2 | Cast Metallic Mimic | Choose Kithkin through the existing provider rule. Later Kithkin creatures enter with a +1/+1 counter. Mimic is a Shapeshifter in hand, so its cast does not consume a Kithkin card that Goldmeadow Stalwart could reveal. |
| 3 | Cast Goldmeadow Stalwart | Cast before the last other Kithkin card leaves hand so its free reveal pays the additional cost. Militia's Pride is also a Kithkin card in hand and can be revealed. The current reveal-or-pay choice remains with the existing rule. |
| 4 | Cast Figure of Destiny | A cheap Kithkin body; its permanent form-changing activations remain separately chosen, with useful levels before combat. |
| 5 | Cast Militia's Pride | Put its attack trigger in play before combat. As a Kindred Kithkin permanent, it also raises Kinsbaile Borderguard's entry counter count. The optional `{W}` payment and attacking token happen at combat. |
| 6 | Cast Cenn's Heir | Its attack trigger counts other attacking Kithkin, including Militia's Pride tokens that enter attacking. |
| 7 | Cast Knight of Meadowgrain | Lifelink attacker; the Mimic counter and lords apply when present. |
| 8 | Cast Wizened Cenn | Its static +1/+1 strengthens the other Kithkin for combat. |
| 9 | Cast Adaptive Automaton | Choose Kithkin through the existing provider rule. It is a Kithkin on the battlefield and contributes to Borderguard's counter count; Mimic can give it an entry counter. |
| 10 | Cast Kinsbaile Borderguard | After every selected Kithkin permanent above, maximizing its entry counters. A selected Vial put of another Kithkin or Mutavault animation may precede it when that adds an entry counter. |
| 11 | Cast Unexpectedly Absent | Last. Its target and X remain searched; the goldfish opponent's spawned creatures are tokens, so removing one does not clear a blocker in this passive model. |

For a selected Aether Vial put, use the creature's position in the table:
put Mimic before later Kithkin entries, and put Borderguard after the
Kithkin permanents that will count for it. **Named reveal exception:**
cast Goldmeadow Stalwart before a Vial put that would remove its last
revealable Kithkin card from hand. The Vial charge decision is at upkeep,
outside this main-phase sequence.

Mutavault's `{1}` animation is a separate action. If selected with a
Borderguard entry and payable, animate first so it counts as a Kithkin;
otherwise animate before combat when it will attack. Figure levels and
Militia's Pride attack payments remain separate choices at their normal
windows. This draft proposes no general permission to move a cast ahead
of the reviewed sequence. A better order of the same selected actions
found by the mana analyzer would require a specific review.

The order has not been implemented or measured. The main positions to
check in paired games are Mimic before the one-drop Kithkin, Stalwart's
reveal preservation, and the Borderguard count with Vial and Mutavault.
