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
//      of ours: a lord, when we blocked), and at the end step (the deploy that untaps with us and attacks); after a
//      cast when the spell threatens the Vial, or (Q9 (e), USER 2026-12-22) a Cosi's Trickster when the spell searches
//      the caster's library (its shuffle then triggers the Trickster). Q9 (d): Vial -> Vodalian Hexcatcher then its
//      sacrifice counter is section 5's Vial route. Q9 (a): the ACTIVE side's own lord put after blockers is
//      ActivePuts below. docs/design/duel-vial-instant-speed.md.
//      INCANDESCENT SOULSTOKE puts (tap_put_from_hand_*: {1}{R}, {T}, an Elemental creature card): after attackers
//      only (the put creature is sacrificed at the beginning of the NEXT end step, which is this turn's; the
//      projection carries sac_at_end_step, so the engine's end-step sweep sacrifices it in X's state and the
//      Sacrifice crosses back).
//   2. INSTANT BURN (template direct_damage, an Instant in hand: Lightning Bolt, Lightning Helix, Shard Volley,
//      Searing Blood, Fireblast, Needle Drop, Skullcrack; Boros Charm's damage mode): at a creature of X's after
//      attackers / after blockers / at the end step, and at X's face at the end step only. Searing Blaze pairs
//      X's player or planeswalker with a creature that player controls; its landfall amount reads the live state
//      at resolution, and one target can still be hit if the other becomes illegal.
//   3. PINGS: Pyrohemia's {R} (1 to each creature and each player, repeatable: k = 1..the red mana we can make) after
//      blockers and at the end step; Grim Lavamancer's {R},{T}, exile two cards from our graveyard: 2 to any target,
//      in the burn windows.
//   4. FIREBREATHING BLOCKERS: after blockers, a blocking creature of ours with "{R}: +1/+0" (Scourge of Valkas,
//      Inferno of the Star Mounts) pumps just enough to kill the attacker it blocks (every count when it shares it).
//   5. COUNTERSPELLS AND THEIR KIN (WP10d; below).
//   6. OUR OWN INSTANT-SPEED ACTIONS (WP-C2; OpponentResponses.cpp section 6 states windows, prunes and choices):
//      CYCLING at the end step and after a cast of a spell that threatens our cycling-draw replacer (Unpredictable
//      Cyclone's walk and free cast run in our own state; a free-cast Emrakul's extra turn is taken right after the
//      other side's turn); INSTANT DRAWS AND TUTORS at the end step (Brainstorm, Brainsurge, Long-Term Plans; any
//      instant draw_spell without a target or another resolution choice); a HORIZON LAND's draw at the end step
//      (Waterlogged Grove); SINK INTO STUPOR's permanent mode after attackers and at the end step; a FLASH CREATURE
//      (Vodalian Hexcatcher) after attackers (a blocker) and at the end step; and AETHER VIAL after a cast of a spell
//      that threatens the Vial. A choice made while the action resolves (a put-back, the tutored card, a cycling
//      scry, the free cast) is the driver's searched OwnerChoose (DuelResponse.h).
//
// THE PRUNES (provider restrictions, each stated where it is applied in OpponentResponses.cpp):
//   * face-only damage at the end step (the same damage earlier in the turn reaches the same total, and the end step
//     holds the mana and the card longest: a dominance under the duel's model, where X's own turn cannot gain from
//     our having cast it earlier);
//   * ordinary burn / Lavamancer at a creature only when that damage kills it now (damage already marked + this
//     damage >= its lethal toughness), or, after blockers, at a blocked attacker (combat damage may finish it);
//     Searing Blaze also offers any legal X creature at the end step because its paired player hit is useful;
//   * identical targets folded (LegendCopiesInterchangeable: a sound identity fold);
//   * a sacrificed land (Shard Volley, Fireblast's alternative cost) is a tapped one before an untapped one of the
//     same name (a sound dominance: the remaining lands are then a superset in untapped mana).
// NOT OFFERED YET (WP10c's remaining list, reported): Vial / Soulstoke puts of a creature whose enter trigger acts on
// the OTHER side (Skyclave Apparition, White Orchid Phantom, Fury, Foundation Breaker), Image copies whose enter effects
// or choices still lack a two-state response path (the Vial menu admits reviewed simple faces and Apex fight chains),
// and a flash creature of either kind; Cyclone's free cast of a hit whose cast or enter trigger acts on the
// other side (the Ulamogs) or carries its own resolution choice (declined to the bottom instead); the active side's
// own cycling in answer to a response (a second cycle against a Force of Vigor at its cycle point); instant digs with
// a look (Opt's scry, a cast_reorder) or a target; the split route's responder extra turn (in-process only);
// combat tricks (Swords to Plowshares, Invigorate, Heliod, Dina, Unexpectedly Absent).
#include "DuelResponse.h"

#include <string>
#include <vector>

struct GameState;
struct CardDefinition;
struct Card;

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

// ---- Q9: AETHER VIAL AT INSTANT SPEED (docs/design/duel-vial-instant-speed.md; USER 2026-12-22) ----------------------
// (a) THE ACTIVE SIDE'S OWN COMBAT. At the after-blockers site of its real turn the ACTIVE side gets priority first
// (CR 117.3b): GenericWindow offers it ActivePuts -- each untapped Vial level x each distinct LORD name in hand at that
// charge (a non-lord put cannot change this combat; main 2 holds it with more information) -- searched beside pass.
// `pay_active` puts the creature in the active side's own state (player 0). ActiveWindows: the after-blockers bit while
// such a put exists (ORed into the window mask by the driver).
unsigned ActiveWindows(const GameState& active);
void ActivePuts(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// THE ACTIVE SIDE'S FADE-EXILE ANSWER TO BLOCKS (USER 2026-12-24: "With the combo active we should be attacking with at
// least Parallax Wave every turn."; ai/Blocking.h "THE ATTACKER'S OWN ANSWER TO BLOCKS"). At the same after-blockers
// site, the active side's "remove a fade counter: exile target creature" sources (Parallax Wave) may exile blockers
// (CR 509.6 / 117.3b; the attacker stays blocked, CR 509.1h). Options: every subset of the blockers our sources can
// target (FadeExileTargetLegal + protection from the source's colours), within the counters -- no prune (none is sound
// cheaply; the definition says why); the subsets that change this combat's outcome are ORDERED first. Pass is the
// driver's. ActiveWindows names the after-blockers bit while
// such a source holds a counter.
void ActiveBlockExiles(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// (e) THE OTHER SIDE'S END-OF-TURN FETCH CRACK. Our Vial puts of a creature that watches the other side's shuffles
// (Cosi's Trickster), one per Vial level and name: (Vial card number, creature card number, name). VialPut taps the
// Vial and puts the card (player 0 of `own`); false if either is gone or the Vial is tapped.
struct WatcherPut { int vial = 0; int card = 0; std::string name; };
std::vector<WatcherPut> ShuffleWatcherPuts(const GameState& own);
bool VialPut(GameState& own, int vial, int card);
bool CanPayGenericActive(const GameState& active, int n);
bool PayGenericActive(GameState& active, int n);

// ---- CHAIN LIGHTNING'S COPY (docs/design/duel-small-set-cross-audit.md "Chain Lightning's missing copy") -------------
// "Chain Lightning deals 3 damage to any target. Then that player or that permanent's controller may pay {R}{R}. If the
// player does, they may copy this spell and may choose a new target for that copy." The ChainCopy window
// (core/DuelResponseHooks.h) opens inside the resolution, after the damage, when the damage hit the responder's side; it
// is the DRIVER's (DuelRunner BuildWindowMenu), not a deck's menu: the option is the card's, so every responder that can
// pay gets it, and a provider cannot remove "pass" (the driver always offers it).
//   ChainCopyWindows -- the ChainCopy bit when the other side's list holds a chain_lightning_copy card and we (player 0
//                       of `own`) can make {R}{R} from our sources now (an over-approximation: the window re-checks the
//                       live sources); else 0.
//   ChainCopyMenu    -- as the RESPONDER (player 1 of the active state): pay {R}{R} and copy, one option per legal
//                       target of the copy (both players, every creature and planeswalker the copy may target, both
//                       sides). No other prune. `pay` taps our sources in our own state (the shared payment; the
//                       executor's payer when the flat pool cannot express a filter land), `pay_active` taps the same
//                       sources' projections, `resolve` resolves the copy (3 damage) in the active state. A copy is a
//                       spell, so the active side's counterspells may answer it (spell_def set, nothing to return).
//   ChainCopyBacks   -- as the ACTIVE side (player 0 of `active`), the answer to a copy that hit its own side: pay
//                       {R}{R} from its sources and copy it back, one option per legal target on the RESPONDER's side
//                       (Option::resolves_after). A copy at its own side would hand the chain straight back to itself,
//                       and the window does not model that further turn of it: not offered (a stated restriction).
// A copy is not cast (CR 707.10): no storm, prowess, Eidolon or Steam-Kin trigger. Its own noncombat-damage triggers
// (Chandra's Incinerator) resolve right after it.
unsigned ChainCopyWindows(const GameState& own, const std::vector<Card>& other_mainboard);
void ChainCopyMenu(const duelresp::MenuCtx& c, const CardDefinition& def, std::vector<duelresp::Option>& out);
void ChainCopyBacks(const GameState& active, const CardDefinition& def, std::vector<duelresp::Option>& out);
// Did the last Chain Lightning copy resolved on this thread (a ChainCopyMenu / ChainCopyBacks option's resolve) resolve?
// 1 yes, 0 it FIZZLED (its only target was illegal on resolution -- a Phantasmal Image copy sacrificed as it became the
// target, a creature that left: CR 608.2b), -1 no copy since the driver's reset. A fizzled copy does not resolve, so
// nobody may copy it on (the chain ends there: the executor's ContinueChainLightning is skipped the same way). The
// driver (DuelRunner GenericWindow) resets it before a copy's resolve and reads it after.
inline thread_local int t_chain_copy_resolved = -1;
}  // namespace opresp
