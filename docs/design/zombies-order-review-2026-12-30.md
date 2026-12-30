# Zombies: complete action order for user review

**Status:** Draft only. The current 60-card list has no deck-specific cast
rank; this document changes no play. The 2026-11-25 earliest-win miner favored
Dark Ritual before Undead Warchief, but a 400-game trial of that one relation
changed no win turn (`docs/design/analysis-zombies.md`, stage 5g). A complete
order should be user reviewed before another implementation trial.

| Position | Action | Timing and exception |
|---:|---|---|
| Land | Play Swamp | Usually before casts. Keep the option to delay it until after a draw or a return from the graveyard when the current mana already pays. |
| 1 | Cast Gravecrawler | An early attacker, Zombie enabler, and possible Culling fodder. Its graveyard recast is the same name at a later available window, after the current cast or sacrifice changes the board. |
| 2 | Cast Dread Wanderer | Early attacker and possible Culling fodder; its graveyard return is available only when the hand-size condition and sorcery timing hold. |
| 3 | Cast Diregraf Ghoul | Early attacker, entering tapped. |
| 4 | Cast Dark Ritual | Before a cast that uses its black mana; move after an already payable creature when that creature is needed for Culling. Do not cast it just to empty the hand. |
| 5 | Cast Culling the Weak | After its intended sacrifice creature is on the battlefield and before the spell it funds. The victim is a searched choice, and the sacrifice can make Gravecrawler recastable. |
| 6 | Cast Undead Warchief | Cost reducer and broad Zombie pump before later Zombie casts. Move it after another creature only when that creature funds it or provides the intended Culling victim. |
| 7 | Cast Cemetery Reaper | Lord before later attacks and creatures. Its graveyard exile and Zombie-token activation is a separate action after the casts it can fund or strengthen. |
| 8 | Cast Lord of the Accursed | Lord before later attacks. The menace grant is a separate action at its useful combat window. |
| 9 | Cast Lord of the Undead | Lord before later attacks. Its graveyard return activation is a separate choice, preferably before casting the returned creature. |
| 10 | Cast Death Baron | Lord before later attacks; deathtouch is currently inert in passive goldfish combat. |
| 11 | Cast Blood Scrivener | Develop before a later empty-hand draw; its draw replacement happens at the actual draw, not as a cast action. |
| 12 | Cast Fleshbag Marauder | Its sacrifice resolution follows the cast. Opposing and own victims are chosen from the board at that point, so an earlier cast may provide expendable fodder. |
| 13 | Cast Gray Merchant of Asphodel | After other black permanents when payable, so its entry sees their devotion. A funding or lethal line may cast it earlier. |

These are preferred positions, not a restriction on the payable set. The line
payer may move a ritual or land earlier to fund a cast, and a draw or graveyard
return opens a new decision. The order covers every nonland name in the current
list and the three activated abilities. It does not fix the sacrifice victim,
the Lord of the Undead target, or Cemetery Reaper's exile target.

Before adoption: get user review of this entire table, implement a deck-only
default-off rank and ability timing, validate standard and 2HG paired play,
and replay every slower game at depth 8 with no budget limit.
