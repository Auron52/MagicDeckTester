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
//      (Vodalian Hexcatcher; any creature card under Teferi, Mage of Zhalfir's grant -- W3-EOT) after attackers (a
//      blocker) and at the end step; and AETHER VIAL after a cast of a spell that threatens the Vial. A choice made
//      while the action resolves (a put-back, the tutored card, a cycling scry, the free cast, a look-take dig's pick)
//      is the driver's searched OwnerChoose (DuelResponse.h).
//      W3-EOT (OwnInstantWindow.inc): ONE classifier (EotKindOf, an allowlist of own-state resolution shapes with
//      per-card hook rows) decides which instants the end-step window casts in our own state; the flash family reads
//      core/FlashGrant.h. The hook rows that need another branch's params land with that branch (the W3-EOT report's
//      readiness table).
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
// combat tricks (Swords to Plowshares, Invigorate, Heliod, Dina, Unexpectedly Absent). W3-EOT additions: an own-state
// instant with no hook row in EotKindOf (token / lifegain / land-search instants such as Spore Swarm, Harrow, Nourish:
// a completeness follow-up, each needing its projection or a stated end-step dominance); Teferi's own early windows
// (draw step / beginning of combat / after a cast) and his sorcery-timing lock (the cast-lock package); a flash
// creature's follow-up objects (Snapcaster's flashback cast, Gearhulk's recast: R3 / R7). W3-EOT review additions: a
// cast trigger's optional bounce (Hullbreaker Horror, Brinelin) fired by an own-state cast of (b) or (d) DECLINES on
// every thread (duelhook::t_offturn_own_cast; the engine's unpinned default, and no human prompt: its opposing targets
// are X's projections there) -- the off-turn bounce, Hullbreaker's "return target spell you don't control" included,
// needs R4's window_x_op; the other own-state cast sites (burn, counters, Sink, Vial, the free casts) still fire the
// trigger unscoped (the integrator's follow-up, one scope line each). A creature whose enter bounce is RECORDED for a
// later drain (Brinelin: PutUnsupported) is never put or flashed here.
#include "DuelResponse.h"

#include <string>
#include <vector>

struct GameState;
struct CardDefinition;
struct Card;
struct StackEntry;
class DecisionProvider;

namespace opresp
{
// The windows (duelhook::WindowBit mask) our coming responses may need, read from our own state (player 0) before the
// other side's turn. A cheap over-approximation: each window re-checks everything when it opens.
unsigned Windows(const GameState& own);
// Our legal actions at one window of the other side's turn (without "pass").
void Menu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);
// duel-speed7: THE SURPLUS-LAND RULE for a Horizon land's end-step draw (MTG_DUEL_WINDOW_SACDRAW_SURPLUS, DEFAULT OFF: a
// LOSSY one-option provider prune of the window menu, adopted only on its A/B and the USER's word). Offered only when the
// land is SURPLUS: after sacrificing it we still control at least max(2, the highest mana value among the nonland cards in
// our hand) lands. Pure; unit-tested. `lands_after` = our lands without the sacrificed one, `hand_max_mv` = 0 for no
// nonland card in hand.
bool SacDrawLandSurplus(int lands_after, int hand_max_mv);
bool SacDrawSurplusOn();
// idea-mburn item W1: A LANDFALL BURN SPELL CAST ON THE OTHER SIDE'S TURN WITHOUT ITS LANDFALL MODE
// (MTG_DUEL_WINDOW_LANDFALL_HOLD, DEFAULT OFF: a LOSSY one-option provider restriction of the window menu; A/B + the USER's
// word before it can be adopted; s11fix-sb USER question 3). Searing Blaze deals 3 + 3 on our own turn after a land drop
// and 1 + 1 anywhere else. An ENGINE responder is offered the 1 + 1 cast in a window of the other side's turn only when
// it does something the landfall cast on our next turn cannot: the base damage kills X now (face lethal), kills the
// creature target now (lethal damage, a Phantasmal Image copy that dies on becoming a target, a blocked attacker after
// blockers), or the landfall mode is live anyway. Pure; unit-tested (test_idea_mburn.cpp). Card params only, no names.
bool LandfallWindowCastAdmitted(int landfall_damage, int base_damage, bool landfall_live, bool face_lethal,
                                bool kills_target);
bool WindowLandfallHoldOn();

// STAGE-2 MILL (docs/design/duel-stage2-mill.md). Each DEFAULT ON (a missing legal line / a rules fix; =0 restores the
// old behaviour), read per call through EnvOn so a unit test can toggle it:
//   * M-C2 MTG_DUEL_EOT_ARCHIVE_TRAP: Archive Trap is cast at the other side's END STEP (free when that side searched its
//     library this turn, MenuCtx::active_searched; else at its printed cost), milling the active side's REAL library;
//     the WP8 next-turn fold (PublicView::searched -> opponent_searched_library_this_turn on our next turn) is retired.
//   * M-C3 MTG_DUEL_CYCLE_MILL_CROSS: a cycling trigger that mills the other side (Fractured Sanity: "When you cycle this
//     card, each opponent mills four cards") mills the active side's REAL library when cycled on its turn (before, only
//     our own stale copy of it, which the next projection erased).
//   * M-C4 MTG_DUEL_OFFTURN_PUSH_DROWN: Fatal Push and Drown in the Loch's destroy mode are offered in the off-turn
//     removal windows (before: own main phase only). Off-turn Push reads its base cap (revolt not credited: the
//     caster's "a permanent left the battlefield under your control this turn" is not tracked in the active state).
bool EotArchiveTrapOn();
bool CycleMillCrossOn();
bool OffTurnPushDrownOn();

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
// set6 fix A item 5 (OpponentResponses.cpp): a held fetch cracked in response to a spell that takes it (included in
// Windows() / Menu(); declared for a deck class that overrides the menu, as CounterMenu is).
unsigned FetchResponseWindows(const GameState& own);
void FetchResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);
// HELD-UP FETCH MANA (USER 2026-12-30; OpponentResponses.cpp): the options of `out` from `begin` on are the uncracked
// menu; appends, for each held fetch and each target whose crack makes mana now, the post-crack menu's NEW options whose
// payment taps the fetched land, each as one composite (crack, then cast). MTG_DUEL_FETCH_PAY (DEFAULT ON).
void FetchPayMenu(const duelresp::MenuCtx& c, std::size_t begin, std::vector<duelresp::Option>& out);
// nowindow diagnostic: MTG_DUEL_FETCH_RESP_TRACE (DEFAULT OFF, log only) -- the fetch-response menu's gates and the
// driver's after-cast window entry (DuelRunner.cpp GenericWindowY) print "[fetch-resp] ..." lines.
bool FetchResponseTraceOn();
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
// W3-OFF (OffTurnResponses.inc 7c): the same after-blockers route's other options -- Maze of Ith on our own attacker,
// and an instant removal / a tap pinger of ours at the responder's blockers. OffTurnActiveWindows: the after-blockers
// bit while one may exist (ORed into the driver's x_win_mask beside ActiveWindows).
unsigned OffTurnActiveWindows(const GameState& active);
void OffTurnActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// Gorgons (OffTurnResponses.inc 7d): Reaper of the Wilds' "{B}: gains deathtouch" for our blocked attacker at the same
// after-blockers route -- offered to a HUMAN active side too (called outside ActiveAfterBlockersPut's AI-only gate).
unsigned ReaperActiveWindows(const GameState& active);
void ReaperActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// WK-D1 (OpponentResponses.cpp section 4c): Dauntless Bodyguard's sacrifice for our blocked chosen attacker at the same
// after-blockers route (ActiveWindows names the bit while a Bodyguard of ours has a live chosen creature) -- offered to a
// HUMAN active side too.
void GuardActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// W3-OFF (OffTurnResponses.inc 7a/7b): the responder's off-turn answers (included in Windows() / Menu(); declared for
// a deck class that overrides the menu, as CounterMenu is).
unsigned OffTurnWindows(const GameState& own);
void OffTurnMenu(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<duelresp::Option>& out);
// WK-C3 (OffTurnResponses.inc; docs/design/duel-stage2-wknights.md): the test seam of MTG_DUEL_OFFTURN_EXILE_REMOVAL
// (Swords to Plowshares / Unexpectedly Absent on the other side's turn): -1 = the env value, 0 / 1 = forced.
namespace offturn { extern int t_force_offturn_exile; }
// THE ACTIVE SIDE'S FADE-EXILE ANSWER TO BLOCKS (USER 2026-12-24: "With the combo active we should be attacking with at
// least Parallax Wave every turn."; ai/Blocking.h "THE ATTACKER'S OWN ANSWER TO BLOCKS"). At the same after-blockers
// site, the active side's "remove a fade counter: exile target creature" sources (Parallax Wave) may exile blockers
// (CR 509.6 / 117.3b; the attacker stays blocked, CR 509.1h). Options: every subset of the blockers our sources can
// target (FadeExileTargetLegal + protection from the source's colours), within the counters -- no prune (none is sound
// cheaply; the definition says why); the subsets that change this combat's outcome are ORDERED first. Pass is the
// driver's. ActiveWindows names the after-blockers bit while
// such a source holds a counter.
void ActiveBlockExiles(const GameState& active, const duelhook::PrioritySite& site, std::vector<duelresp::Option>& out);
// Gorgons (Sisters of Stone Death): the active side's {B}{G} exiles of its attacking Sisters' blockers at the same site
// (every payable subset, ordered smaller first; the linked exile). ActiveWindows names the after-blockers bit while a
// Sisters of ours is on the battlefield.
void ActiveCombatPartnerExiles(const GameState& active, const duelhook::PrioritySite& site,
                               std::vector<duelresp::Option>& out);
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
//                       (W3-R3: a FOLLOW-UP of the responder's copy in the exchange, decided at its choice node). A copy at its own side would hand the chain straight back to itself,
//                       and the window does not model that further turn of it: not offered (a stated restriction).
// A copy is not cast (CR 707.10): no storm, prowess, Eidolon or Steam-Kin trigger. Its own noncombat-damage triggers
// (Chandra's Incinerator) resolve right after it.
unsigned ChainCopyWindows(const GameState& own, const std::vector<Card>& other_mainboard);
void ChainCopyMenu(const duelresp::MenuCtx& c, const CardDefinition& def, std::vector<duelresp::Option>& out);
void ChainCopyBacks(const GameState& active, const CardDefinition& def, std::vector<duelresp::Option>& out);

// BARAL, CHIEF OF COMPLIANCE (CardParams::counters_spell_may_loot): "Whenever a spell or ability you control counters a
// spell, you may draw a card. If you do, discard a card." Called by the exchange (exch::Exchange::FinishResolve) right
// after a counter LANDED on a spell, for the counter's controller `looter` (0 = the active side X, 1 = the responder Y):
// the trigger as a follow-up option when that player controls a permanent with the param (X: its own permanent in
// `active`; Y: its projection there, controller 1), else nothing. The exchange offers it beside "decline" (the "may").
// On resolution it draws one card and the looter discards one, a searched choice over every distinct hand card (provider-
// ordered): Y's in its own state (resolve_own + OwnerChoose), X's in the active state (a ResChoice of decider 0).
std::vector<duelresp::Option> CounterLootFollowUps(const GameState& active, int looter);

// W3-R3 (duel-control-response-architecture.md 3.4): THE DEEPER NODES' EXCHANGE MENU (Responder::DeeperExchangeMenu's
// default): the holder's actions at an exchange node past today's two levels (a Y re-response, an X act after a
// resolution, a stacked act). Reached only when the driver's exchange limits admit a deeper act -- never at cap 2 (R3),
// where every node is today's window menu or today's answers. EMPTY in R3, stated: the counter family generalised over
// the stack (a hand counter at any opposing live spell object, counter_target that object's ordinal, card_number set so
// the card goes onto the stack via Player::casting, Leave::ExileAlways for a flashback cast) is R5's to fill when it
// lifts the cap, with its own units. An empty menu offers pass only, so the node is a forced pass.
void ExchangeMenu(const duelresp::ExchangeCtx& c, std::vector<duelresp::Option>& out);

// THE REDUNDANT SECOND COUNTER (MTG_EXCH_REDUNDANT_COUNTER_FOLD, DEFAULT ON, =0 off; logs/duel/s7fix-ce.md item 4). True
// when the holder already has a copy of card `d` on the stack (not gone) targeting object `target_ordinal`: casting
// another copy at the same object is then dominated by passing. ExchangeMenu calls it only for the unconditional hand
// counters (Hard, Remand, LibraryTop: no tax, no discard rider, no legality bound read at resolution), and never for a
// human holder (the human's menu is unpruned). Pure; unit-tested (test_s7fix_ce.cpp).
bool RedundantSameCounter(const duelresp::ExchangeCtx& c, int holder, int target_ordinal, const CardDefinition* d);

// W3-TRIG: TRIGGER RESPONSE WINDOWS (duel-stack-priority.md S1 / G2 / G3; duel-control-response-architecture.md 3.9 and
// C9; integration plan section 6 "Trigger response windows"). Card-driven, for EVERY responder (no provider override
// needed, the ChainCopyWindows shape), defined in TriggerResponses.inc:
//   TriggerWindowKinds -- the S1 trigger-point kinds (duelresp::KindBit of PrioritySite::Kind; CastTrigger /
//                         InlineTrigger) at which this side, from its own state `own` before the active side's turn,
//                         holds something that answers a trigger. Read beside win_mask into RespCtx::trig_mask (both
//                         routes; it crosses in the split's brief). 0 on the base: no card of any list answers a
//                         trigger yet, so no trigger point opens and every duel is unchanged byte for byte.
//   TriggerMenu        -- the responder's options at one S1 trigger point: `c.site->kind` CastTrigger / InlineTrigger,
//                         `c.site->object` the trigger (a native StackEntry, or the engine's descriptor: source,
//                         controller, targets), `c.site->counterable` whether the engine site can honour a counter.
//                         Empty on the base. The light-ups that fill it, each its own commit with the card it needs:
//                           * Sublime Epiphany's "counter target activated or triggered ability" (W3-MODAL / P4, C9):
//                             one option per Sublime mode subset holding that mode, only where `counterable`; its
//                             resolve sets the site's `countered` through the window driver (object 0 countered).
//                           * Tormod's Crypt (ctl-w1-4, tap_sac_exile_target_player_graveyard) against a trigger whose
//                             resolution reads the active player's graveyard -- needs a trigger fact the S1 descriptors
//                             do not carry yet (no graveyard-reading trigger has an S1 point on the base: Emrakul's
//                             graveyard shuffle and the attack reanimations open none). Deferred, stated.
//                           * Atemsis's alt-win trigger: the defender's only answers would be an instant-speed discard
//                             or a hand-size change; none in any duel list. Deferred (inert), stated.
//                         Each option is an ordinary duelresp::Option: pass is always first (the driver's), the provider
//                         may only restrict or order, and the choice is searched exactly as a window's.
unsigned TriggerWindowKinds(const GameState& own);
void TriggerMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out);
// Did the last Chain Lightning copy resolved on this thread (a ChainCopyMenu / ChainCopyBacks option's resolve) resolve?
// 1 yes, 0 it FIZZLED (its only target was illegal on resolution -- a Phantasmal Image copy sacrificed as it became the
// target, a creature that left: CR 608.2b), -1 no copy since the driver's reset. A fizzled copy does not resolve, so
// nobody may copy it on (the chain ends there: the executor's ContinueChainLightning is skipped the same way). The
// exchange (DuelExchange.cpp FinishResolve) resets it before an object's resolve and reads it after.
inline thread_local int t_chain_copy_resolved = -1;
// S8 stompy item 2 (set8 S8__MBurn__Stompy__00 seq 24): the provider's tutor names (RankedTutorCandidates, deduped) read
// on a copy of `g` whose library of `controller` is sorted by name, so the list depends on the library's CONTENTS and
// not its order. A resolution choice (duelresp::OwnerChoose) is an INDEX into this list and the window's search applies
// it after NcBlind re-samples our library per determinisation; with library-order ties the same index named different
// cards in different samples. Used by the end-step instant tutor and the typecycling tutor find.
std::vector<std::string> OrderFreeTutorNames(const GameState& g, int controller, const CardParams& p);
// THE HELD-COUNTER PLAYOUT RULE's judgement (s10fix-counterhold; docs/design/duel-counter-hold-value.md option A; read by
// DuelBase::PlayoutCounters for the window leaf's MTG_DUEL_LEAF_HELD_COUNTER and the reaction walk's
// MTG_DUEL_HOLD_PLAYOUT_THREAT). Is the active side's spell `spell` (on the stack of `active`, cast by
// spell.controller_index; the responder is the other player there) one that a responder PLAYING PAST ITS SEARCH spends a
// held counter on? A heuristic, so it lives in the provider and is read only beyond the search window (never inside it:
// the window's own candidates and the in-window reaction digits are searched). Public information only: the spell on the
// stack, the board, the responder's life as the active side sees it. True when (in this order):
//   1. a fixed-amount burn spell (DirectDamage, any / player / multi target) whose damage reaches the responder's life
//      (a counter that stops a lethal spell is never wrong to spend);
//   2. a PERMANENT spell the owner's duel class (`threat_owner`, the responder's opponent profile) declares at tier T1 or
//      above (>= 3 x kThreatTierStep: EE's Opalescence / Enchanted Evening / Parallax Wave / an O-Ring holding a card, its
//      first Sterling Grove; Merfolk's lords) as it would enter -- read on a copy of `active` with the spell's card put
//      onto the battlefield; a declared lower tier (EE's Utopia Sprawl, Enchantress's Presence) is NOT countered;
//   3. otherwise (no declaration, or a nonpermanent spell): printed mana value (+ X) >= 4 (Natural Order, Call of the
//      Wild, the big creatures, Chandra, Calming Verse, Unpredictable Cyclone, Fireblast).
// `remover` = the responder's own duel class (ThreatCtx::remover; may be null).
bool PlayoutCounterWorthy(const GameState& active, const StackEntry& spell, const DecisionProvider* threat_owner,
                          const DecisionProvider* remover);
// prunes-cyc item 1 (USER 2026-12-31, prune item 4: "That makes sense, Even better if it costs a lot because they can
// replay cheap spells."). THE RETURNING-COUNTER THREAT SCORE of the active side's spell `spell` (on the stack of
// `active`, cast by spell.controller_index; the responder is the other player there): the key by which a counter that
// RETURNS its spell (Remand to hand, Memory Lapse to the library top) picks the ONE cast of a forecast turn it may
// strike (duel/DuelHold.cpp Walk::Events, MTG_DUEL_RETURN_COUNTER_TOP). Public information only. Higher = struck
// first:
//   1. lethal fixed burn at the responder (LethalFixedBurnAt): above everything (a Remand there buys a turn alive);
//   2. otherwise MANA VALUE first (printed + X): a returned spell costs its caster that mana again, so a returned cheap
//      spell is simply replayed (the USER's point) -- score = 8 x mana value;
//   3. ties broken by the owner's declared threat tier of a PERMANENT spell (`threat_owner`'s ThreatTier read with the
//      card put onto a copy of `active`, the s10fix-counterhold rule-2 read), 0..5, so EE's Parallax Wave (3, T1)
//      beats a 3-drop nobody declared.
// `remover` = the responder's own duel class (ThreatCtx::remover; may be null). Never negative.
// MERGE POINT (s10fix-counterhold): its opresp::PlayoutCounterWorthy rule 1 is LethalFixedBurnAt; fold the two.
bool LethalFixedBurnAt(const GameState& active, const StackEntry& spell);
int ReturnCounterThreatScore(const GameState& active, const StackEntry& spell, const DecisionProvider* threat_owner,
                             const DecisionProvider* remover);
// prunes-cyc item 4 (ai/duel/InstantWindows.h): is `d` a card the end-step window casts as an instant DRAW (the W3-EOT
// classifier's Draw class: Brainstorm, Brainsurge, ...)? The shared instant-window category's scope for spells.
bool EndStepDrawCard(const CardDefinition& d);
// s12fix-levers #43: would an off-turn window (the opponent's end step, a response) TAKE Cyclone's free cast of the walk's
// hit `d`? False for the FreeCastUnsupported shapes (THE PRUNES above: a cast or enter trigger acting on the other side --
// both Ulamogs -- or a nested resolution choice), which the window declines to the bottom instead. The instant-window
// category reads it to tell whether deferring a walk cycle to the end step keeps the same use (CycloneInstantWindowFacts).
bool WalkHitOffTurnCastable(const CardDefinition& d);
}  // namespace opresp
