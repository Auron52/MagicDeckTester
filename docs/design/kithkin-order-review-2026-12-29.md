# Kithkin: complete current-list order proposal

**Status:** unreviewed draft, implemented behind default-OFF
`MTG_KITHKIN_ORDER`. The current 60-card main deck has eleven distinct nonland cards
and no sideboard. It uses one main phase; no card creates a postcombat
resource. The search still chooses which actions belong in a line.

| Position | Action | Reason |
|---:|---|---|
| Land | Play Plains or Mutavault | No main-deck draw spell rewards waiting. Preserve the engine's legal land-choice and timing checks. |
| 1 | Cast Aether Vial | It needs future upkeep counters; the existing root heuristic prioritizes a turn-one Vial when two two-mana creatures are in hand. Charge choice happens in upkeep, outside this order. |
| 2 | Cast Goldmeadow Stalwart | Its reveal remains available while another Kithkin card is in hand; casting other Kithkin first can add a `{3}` surcharge. |
| 3 | Cast Figure of Destiny | One-mana body before the two-mana cards. Its later form activations remain separate actions. |
| 4 | Cast or Vial-put Metallic Mimic, choosing Kithkin | Subsequent Kithkin creature entries receive a +1/+1 counter, including Vial puts. Mimic itself is not a Kithkin card in hand for Stalwart's reveal. |
| 5 | Cast or Vial-put Wizened Cenn | The lord applies at combat and is a Kithkin permanent for Borderguard. |
| 6 | Cast Militia's Pride | Kindred Kithkin permanent increases Borderguard's entry count; its paid token choice happens on attack, outside this main-phase order. |
| 7 | Cast or Vial-put Knight of Meadowgrain | Two-mana Kithkin body; lifelink has no payoff in this deck against the passive opponent. |
| 8 | Cast or Vial-put Cenn's Heir | Two-mana body; attack trigger counts the other attacking Kithkin, including Pride tokens. |
| 9 | Cast or Vial-put Adaptive Automaton, choosing Kithkin | Three-mana lord and Kithkin permanent. Mimic first can give it an entry counter. |
| 10 | Cast or Vial-put Kinsbaile Borderguard | Its entry counters count every earlier Kithkin permanent, including Pride and chosen-type artifacts. |
| 11 | Cast Unexpectedly Absent | No passive-opponent permanent needs removal in normal goldfish play; preserve the legal instant for unusual states. |
| 12 | Activate Figure of Destiny's 2/2, then 4/4, then 8/8 form as chosen | These are separate paid abilities with form prerequisites. Prefer after casts when the entire line pays; finish before combat. |
| 13 | Animate Mutavault, if chosen | It remains a land for mana until this action and becomes a Kithkin attacker for combat. |

An existing Aether Vial put follows the corresponding creature's position
above. It is not a cast and does not consume mana; its timing and charge
restriction remain enforced by the engine. If a preferred full line cannot
pay, use the existing payable-order fallback rather than dropping actions.
In particular, Stalwart's reveal cost is recomputed as cards leave hand.

The strict positions among the two-mana bodies are a cheap-first tie-break
proposal. They are not claimed to be best in every state; searched plan
selection still decides the action set. The Vial charge, Pride's combat
payment, target choice for Unexpectedly Absent, and creature-type choice
are decisions on their own surfaces, not extra main-phase casts.

The Release build passed, and `--cast-order-report` prints all eleven
distinct ranks in the proposed order. A paired shipped-setting pilot
(depth 6, 30 ms, value-play) ran 200 standard and 100 2HG games per arm.
Standard: one faster (gi129, turn 5 to 4), three slower (gi74, gi98,
gi166, each turn 4 to 5), 89 play-digest changes, +3.913% work units and
+4.623% CPU. 2HG: one faster (gi51, turn 6 to 5), none slower, 58
play-digest changes, -0.331% work units and +0.535% CPU. Exact
depth-8/unlimited-budget replay of all five changed-turn games tied
the win turn in both arms. These pilot shifts depend on the budget.

The independent held-out comparison ran 2,000 standard and 1,000 2HG
pairs at the same shipped setting. Standard: 8 faster, 12 slower (net
+4 win turns), 997 play-digest changes, +2.299% work units and +2.066%
CPU. 2HG: 4 faster, 9 slower (net +5 win turns), 579 play-digest
changes, +0.391% work units and +2.745% CPU. Exact depth-8/unlimited
replay of all 33 changed-turn games tied 32 win turns; standard gi350
remained slower, turn 4 to 5. In the gi350 trace, the OFF arm casts a
turn-one Aether Vial, then Vial-puts Stalwart and Knight on subsequent
turns. The ON arm chooses turn-one Stalwart despite Vial's preferred
cast rank, casts Vial on turn three, and loses the turn-four kill.
The order influences plan choice as well as the sequence within a
chosen plan. This draft is rejected for adoption and remains OFF.

Before a revised proposal is reviewed: account for the gi350 Vial
decision, test Stalwart/Mimic/Borderguard/Vial/Figure/Mutavault ordering,
then run a new paired comparison and oracle census. Do not spend effort
on isolated tie tweaks while other decks still lack full orders.
