#pragma once
// THE OPPONENTS' RESPONSE MENUS (WP10c; docs/design/duel-audit-round2.md R2-14, WP10). What a duel side may do at
// instant speed during the OTHER side's turn, in the generalised windows WP10a built (core/DuelResponseHooks.h, the
// driver's GenericWindow). Card-driven and deck-independent: every <Deck>Duel class gets them through DuelBase, so any
// deck holding one of these cards uses it; a deck's own class may still override (Enchanted Evening's, WP10b).
//
// What is offered (each a SEARCHED option: the driver always adds "pass", which wins every tie; the menu only lists
// legal actions and prunes, it never picks one):
//   1. AETHER VIAL puts (any untapped Vial; a creature card in hand with mana value = its charge counters): after
//      attackers (a flash blocker; only when X attacked), after blockers (only a creature that pumps another creature
//      of ours: a lord, when we blocked), and at the end step (the deploy that untaps with us and attacks).
//      INCANDESCENT SOULSTOKE puts (tap_put_from_hand_*: {1}{R}, {T}, an Elemental creature card): after attackers
//      only (the put creature is sacrificed at the beginning of the NEXT end step, which is this turn's; the
//      projection carries sac_at_end_step, so the engine's end-step sweep sacrifices it in X's state and the
//      Sacrifice crosses back).
//   2. INSTANT BURN (template direct_damage, an Instant in hand: Lightning Bolt, Lightning Helix, Shard Volley,
//      Searing Blood, Fireblast, Needle Drop, Skullcrack; Boros Charm's damage mode): at a creature of X's after
//      attackers / after blockers / at the end step, and at X's face at the end step only.
//   3. PINGS: Pyrohemia's {R} (1 to each creature and each player, repeatable: k = 1..the red mana we can make) after
//      blockers and at the end step; Grim Lavamancer's {R},{T}, exile two cards from our graveyard: 2 to any target,
//      in the burn windows.
//   4. FIREBREATHING BLOCKERS: after blockers, a blocking creature of ours with "{R}: +1/+0" (Scourge of Valkas,
//      Inferno of the Star Mounts) pumps just enough to kill the attacker it blocks (every count when it shares it).
//
// THE PRUNES (provider restrictions, each stated where it is applied in OpponentResponses.cpp):
//   * face damage only at the end step (the same damage earlier in the turn reaches the same total, and the end step
//     holds the mana and the card longest: a dominance under the duel's model, where X's own turn cannot gain from
//     our having cast it earlier);
//   * a burn spell / Lavamancer at a creature only when that damage kills it now (damage already marked + this
//     damage >= its lethal toughness), or, after blockers, at a blocked attacker (combat damage may finish it);
//   * identical targets folded (LegendCopiesInterchangeable: a sound identity fold);
//   * a sacrificed land (Shard Volley, Fireblast's alternative cost) is a tapped one before an untapped one of the
//     same name (a sound dominance: the remaining lands are then a superset in untapped mana).
// NOT OFFERED YET (WP10c's remaining list, reported): Vial / Soulstoke puts of a creature whose enter trigger acts on
// the OTHER side (Skyclave Apparition, White Orchid Phantom, Fury, Foundation Breaker) or that copies (Phantasmal
// Image); Searing Blaze; end-step tutors and digs; combat tricks (Swords to Plowshares, Invigorate, Heliod, Dina, Unexpectedly Absent).
#include "DuelResponse.h"

#include <vector>

struct GameState;

namespace opresp
{
// The windows (duelhook::WindowBit mask) our coming responses may need, read from our own state (player 0) before the
// other side's turn. A cheap over-approximation: each window re-checks everything when it opens.
unsigned Windows(const GameState& own);
// Our legal actions at one window of the other side's turn (without "pass").
void Menu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);

// ---- WP10d: COUNTERSPELLS AND THEIR KIN (OpponentResponses.cpp section 5) -------------------------------------------
// Card-driven like the rest: Counterspell, Drown in the Loch (counter mode), Remand, Sink into Stupor (spell mode),
// Vodalian Hexcatcher and Mausoleum Wanderer (tax counters), Boros Charm (indestructible vs a destroy spell),
// Ranger-Captain of Eos (the noncreature lock). Menu() includes CounterMenu(); a deck class that overrides the menu
// (Enchanted Evening) calls it itself.
//   CounterMenu        -- as the RESPONDER: at the after-cast window (and Ranger-Captain at the draw step / beginning of
//                         combat too);
//   CounterMenuWindows -- the windows it needs (included in Windows());
//   Answers            -- as the ACTIVE side: the counters to the responder's spell (DuelBase::DuelCounterMenu).
void CounterMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);
unsigned CounterMenuWindows(const GameState& own);
void Answers(const duelresp::CounterCtx& c, std::vector<duelresp::Option>& out);
// Mana helpers of the tax counters (the driver's "pay {N}" answer, GenericWindow): can the responder (player 0 of
// `own`) still pay {n} from its sources usable at this window of `active`; can / does the active side (player 0 of
// `active`) pay {n} now.
bool CanPayGeneric(const GameState& active, const GameState& own, int n);
bool CanPayGenericActive(const GameState& active, int n);
bool PayGenericActive(GameState& active, int n);
}  // namespace opresp
