# Zombies: complete action-order draft

**Status (2026-12-29):** Proposal for USER review. No Zombies order is
enabled from this draft. It covers every nonland name in the current
60-card list, the land drop, and the deck's activated and graveyard actions.
The earlier Dark Ritual-before-Warchief trial in
`docs/design/analysis-Zombies.md` made no measured live-game improvement;
this is a complete proposal, not adoption of that isolated trial.

| Position | Action | Reason and condition |
|---:|---|---|
| Land | Play Swamp | Prefer the drop before spells when it supplies mana. The search may keep it in hand when the turn does not need it. |
| 1 | Cast Dark Ritual | Fund the setup and leave its black mana available for the later casts in this main. |
| 2 | Cast Culling the Weak | Fund Warchief or a payoff. When no expendable creature is already out, cast the chosen one-drop victim before Culling. The sacrifice victim remains searched. Do not spend Culling when its mana has no useful same-main spend. |
| 3 | Cast Undead Warchief | Its Zombie discount pays for later Zombies, and its +2/+1 raises damage from Zombies already able to attack. Move Culling ahead when it funds Warchief. |
| 4 | Cast Blood Scrivener | Establish the empty-hand draw trigger before later turns; its place among same-turn bodies is a tie-break. |
| 5 | Cast Gravecrawler from hand | A cheap Zombie body; when it is the intended Culling victim, move it before Culling. |
| 6 | Cast Dread Wanderer | A cheap body that enters tapped; when it is the intended Culling victim, move it before Culling. |
| 7 | Cast Diregraf Ghoul | A cheap body that enters tapped; when it is the intended Culling victim, move it before Culling. |
| 8 | Cast Lord of the Undead | Buff existing Zombies and enable its later graveyard return. Warchief's discount applies if it is already out. |
| 9 | Cast Cemetery Reaper | Buff existing Zombies and establish the graveyard-exile token ability. |
| 10 | Cast Lord of the Accursed | Add its lord bonus; its menace activation remains a separate precombat choice. |
| 11 | Cast Death Baron | Add its lord bonus. Deathtouch has no target in the passive goldfish. |
| 12 | Cast Fleshbag Marauder | Resolve its each-player sacrifice after disposable bodies are available; the search still chooses our victim. Move earlier when its ETB removes a live obstacle. |
| 13 | Cast Gray Merchant of Asphodel | Last among ordinary casts so its devotion drain counts the black permanents that survive earlier sacrifices. |

**Graveyard and activated actions.** Gravecrawler's graveyard cast follows
the same body slot once another Zombie makes it legal; it may move before
Culling when it is the sacrifice fuel. Lord of the Undead's tap ability
returns a Zombie before a cast that uses the returned card, including
Merchant. Cemetery Reaper's tap ability exiles a legal graveyard creature
and makes a Zombie token; prefer it after lord deployment, except when
the token is needed to pay Culling. Dread Wanderer's return is offered
when the hand-size condition is met, generally after hand casts; it can
add a black pip before Merchant. Lord of the Accursed's menace activation
belongs before combat when it matters and can otherwise be omitted. Land
taps and ritual float are payment actions, taken as costs need them.

The preferred cast order is a tie-break and a plan sequencing rule. It
does not force all payable cards to be cast. The Culling victim and
Fleshbag victim stay searched, and graveyard actions remain separate
choices. Both mains remain available under the current phase policy.

**Review points.** Please check the distinct one-drop and lord tie-breaks,
the Culling victim exception, and whether Fleshbag should precede
Merchant when both are in a plan. After review, implement behind a
deck-only switch, verify the realised order in search and executor, run
paired standard and 2HG samples, then replay every slower game at depth
8 with unlimited budget.
