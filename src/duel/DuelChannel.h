#pragma once
// DUEL CHANNEL (docs/design/duel-s1-plan.md sections 3.2-3.6): the mirrored duel's two-way link between two
// authoritative GameStates. Each side is player 0 in its own state; the other side appears there as controller-1
// PROJECTIONS (its public permanents) and player 1's life. After a side's turn, what it did to that foreign part is
// read back as MESSAGES and applied in the owner's state. Every function here is a pure function of the states it is
// handed: the duel driver calls each one on the thread that owns the state it mutates.
//
// Reached only by the duel driver (a batch job with a "duel" block) and the unit tests: goldfish and control games
// never call in here.
#include "../ai/Blocking.h"
#include "../core/GameState.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

struct CardDefinition;
class DecisionProvider;
class SearchBudget;   // FCOST R1: ChargeForecastCfTo (ai/SearchBudget.h)
namespace duelresp { class Responder; }   // W3-HOLD: LookaheadCfg::responder (ai/duel/DuelResponse.h)

namespace duel
{
// A projection's card number = kProjBase + the owner's card number. Deck cards are 1..~75, tokens 1000+, pool
// opponent cards 100000+, scheduled spawns 500000+, legacy opponent lands 600000+: no collision, exact inverse.
constexpr int kProjBase = 700000;
inline bool IsProjection(int number) { return number >= kProjBase; }
static_assert(kProjBase == GameState::kDuelProjectionBase, "the duel projection base lives in GameState.h too");
inline int OwnerNumber(int proj_number) { return proj_number - kProjBase; }
// W3-MODAL (C8): a card number in the OTHER side's numbering. A projection (kProjBase + n) is the other side's own n; an
// own number n is kProjBase + n there. With a control change a side's battlefield can hold the other side's card (a
// stolen permanent: projection number, controller 0) and the other side's view then shows it under the owner's own
// number. For every number of a duel without a steal this equals OwnerNumber / kProjBase + n as before.
inline int CrossNumber(int n) { return n >= kProjBase ? n - kProjBase : kProjBase + n; }

// One public permanent of a side, already baked into the Card it projects as (see Snapshot).
struct PubPerm
{
    Permanent perm;   // controller / owner 1, projection number, baked characteristics
};
// A side's public state as the OTHER side sees it.
struct PublicView
{
    int life = 20;
    int poison = 0;
    std::vector<PubPerm> perms;
    // E8 (duel-deferral-audit.md): the owner's LIBRARY as a viewer whose deck mills or exiles from the top may model it
    // (filled by the driver only for such a viewer, see ReadsOpponentLibrary): exactly as many cards as the owner's
    // library holds, drawn by a seeded DETERMINISATION of the owner's hidden cards (library + hand, public information
    // only: the open list minus the public zones; the owner's real order is never read), with projection numbers.
    bool has_library = false;
    std::vector<Card> library;
    // WP8 (R2-16): the side searched its library since the viewer's last turn (set by the duel driver).
    bool searched = false;
    // W3-LDF ZONE VIEW (see "OPPONENT ZONES ON THE WIRE" below): the owner's graveyard, hand and emblems as the other side
    // may know them, sent only when the owner's state is stamped (GameState::duel_send_zones: the OTHER side's list
    // holds a card that reads them, ArmCrossSide). has_zones false = none of it (every duel without such a card).
    bool has_zones = false;
    std::vector<Card> graveyard;      // the owner's graveyard, in order, projection numbers (public: real cards)
    int hand_n = 0;                   // the owner's hand size (public)
    std::vector<Card> hand;           // hand_n cards: the KNOWN ones (m_public_known) real, the rest a seeded sample of
                                      // the owner's unseen pool (never its real hidden cards); projection numbers
    std::vector<Card> unseen;         // the rest of that pool (the library's contents as a multiset, sampled order)
    std::vector<std::pair<std::string, int>> emblems;   // the owner's crossing emblem counters (EmblemsOf)
};

// What a side was given in its last projection (the baseline Diff compares against).
struct Given
{
    int life = 20;
    int poison = 0;
    std::vector<std::pair<int, bool>> perms;   // (projection number, tapped)
    // Projection cards held in exile, linked to one of this side's own sources (E10): (projection number, source).
    // The SOURCE is part of the key (VERIFY8 bug 1): a card that came back when its source left and was exiled again by
    // a second source in the same turn is in exile under the same number, but its link is new (Diff sends Return, then
    // the Exile with the new source).
    std::vector<std::pair<int, int>> linked;
    std::vector<int> library;  // the projected library cards (E8)
    std::vector<int> island;   // WP8: the projected lands that were Islands here at the projection (R2-20)
    std::vector<std::pair<int, int>> loyalty;   // R2-33: (projected planeswalker number, its loyalty at the projection)
    // W3-LDF: the zone view's baseline (empty without one): the projected graveyard numbers, and the other side's crossing
    // emblem counters as projected (Diff reports what grew).
    std::vector<int> graveyard;
    std::vector<std::pair<std::string, int>> emblems;
    // W3-LDF review: the zone-view hand as projected (numbers). DiffZones names a card of it that left for a public
    // zone without a recorded real-hand op (LDF-HAND-UNSCOPED: a hand effect resolved outside RealHandScope).
    std::vector<int> zone_hand;
    // W3-MODAL (C8): the permanents of the OTHER side's that this side CONTROLS at the projection (a steal: projection
    // number, controller 0 here). Diff reports each one that left since, so the owner gets its card where it went.
    std::vector<int> stolen;
    // Gorgons (Xathrid Gorgon): the projections that were petrified here at the projection (number, counters). Diff sends
    // MsgKind::Petrify for each projection whose petrify (or counter count) is new since.
    std::vector<std::pair<int, int>> petrified;
    // Gorgons (Sisters of Stone Death): the other side's cards in OUR exile linked to one of our Sisters ("exiled with",
    // kExiledWithBase) at the projection (projection numbers). Diff sends Steal kStealFromExile for each one that left our
    // exile onto our battlefield (the {2}{B} return), so the owner lends it from its own exile.
    std::vector<int> exiled_with;
};

// What a side's effects may do to the other across the channel (spec arm A = Damage: life only).
enum class Channel : std::uint8_t { Full, Damage };
// How a side declares blocks when it DEFENDS.
enum class Blocks : std::uint8_t { Searched, Rule, None };

// GIFT (E1, duel-deferral-audit.md): a TOKEN the active side created under the OTHER player's control (Hunted
// Phantasm's Goblins, Varchild's War-Riders' Survivors, Forbidden Orchard's Spirits, Skyclave Apparition's leave
// token, Terastodon's Elephants). In the creator's state it is a controller-1 permanent that the next Project would
// erase; the message re-creates it in the RECEIVER's state under the receiver's control (CR 111.2: a token is created
// under the control of the player the effect names) through the enter cascade, so the receiver's enter watchers see
// it, and from then on it is the receiver's permanent, projected back like any other. A NONTOKEN permanent that ended
// up under the other player's control is a control change: MsgKind::Steal (W3-MODAL C8), not a Gift.
// LINKED EXILE (E10, duel-deferral-audit.md): Parallax Wave and Oblivion Ring exile "until it leaves" (CR 607.2a,
// 610.3c). The LINK lives in the OWNER's state, where the real card is: an Exile message carries the exiler's source
// number, and the owner parks the card with the exile-until-leaves marker of that source's PROJECTION number there.
// The card returns (a new object, through the owner's put, so its enter triggers fire again) on whichever route the
// source leaves by:
//   * in the owner's own state (the owner destroys, bounces or exiles the source's projection): at once, through the
//     shared leave hook (FireLeavesBattlefieldTriggers reads a projection source);
//   * in the exiler's state: the exiler keeps its own copy of the link across projections (Project does not erase a
//     linked projection card from exile), so the card returns there too (it can block that turn), and the exiler's
//     Diff sends RETURN, which the owner applies;
//   * a safety net in Project: an owner's card linked to a projection source that is absent from the new view
//     returns then (the exiler's state lost track of it; see ReturnUnlinked).
// MILL / EXILE-TOP (E8): `amount` cards of the projected library went to the graveyard / to exile in the active side's
// state; the owner mills / exiles that many from the TOP of its real library (a fixed-count effect: the count is
// exact). EXILE-UNTIL-MV: one Tasha's Hideous Laughter run ("until their total mana value is `amount` or more"): the
// owner repeats it on its REAL top cards, so the real resolution acts on the real library while the active side's
// own state (and every search in it) only ever saw the determinised copy (GameState::duel_until_mv_runs).
// EXILE-NAME: Surgical Extraction's search exiled a projected library card that was not on top: the owner exiles
// every card of that `name` from its real library and hand (CR 701.19: the search finds what the real zones hold).
// LEAVE KINDS (R2-17, WP3): a projection leaving for the graveyard crosses by cause. Sacrifice and SBA death
// ignore indestructible and umbra armor; Destroy observes them. Exiled and bounced tokens cross without dying.
// TUCK (WP19e / R2-37): a permanent put into its owner's library crosses with its projected position in `amount`.
// The owner moves its real permanent to that position and fires its leave triggers.
// COUNTERS (WP6): `amount` +1/+1 counters were put on the owner's projection in the active side's state (Hamletback
// Goliath watching the active side's entrants); the owner adds them to its real permanent.
// OWNER-SIDE LAND VERBS (WP8, G10 part 2; duel-audit-round2.md R2-20, R2-21, R2-16, R2-49's aura-host bit):
//   * SEARCH-BASIC: White Orchid Phantom destroyed the owner's nonbasic land in the active side's state; "its controller
//     may search their library for a basic land card, put it onto the battlefield tapped, then shuffle" runs in the
//     OWNER's state through its own land search (the active side puts no placeholder).
//   * ISLAND (`amount` 1 = became an Island, 0 = stopped being one): the owner's land is an Island in the active side's
//     state (its Spreading Seas, its kicked Tide Shaper). The owner marks its real land at once (its mana is {U}, it
//     loses its other abilities, an "Enchant Forest" Aura on it falls off, CR 305.7 / 704.5m); from the owner's next
//     Project on, the projected Seas / Tide Shaper carries the link itself (Snapshot maps islandize_target and the land
//     Aura's host across the number spaces), so the effect lasts exactly as long as its source does.
//   * The PublicView's `searched` bit says the side searched its library since the viewer's last turn; Project turns it
//     into "an opponent searched this turn" for the viewer's turn (Archive Trap's free cost).
//   * A land Aura's projection keeps its host (aura_attached_to, mapped across the number spaces), so the other side can
//     tell an enchanted land from a bare one (R2-49).
// LIFE EVENTS (WP7 / G9, duel-audit-round2.md R2-25, R2-6): a Life message carries, besides its net `amount`, the
// EVENTS behind it as the active side's real state recorded them (GameState::duel_life, DuelLifeEv): each damage dealt
// to the owner (combat or not), each gain by the owner (a blocker's lifelink), each damage dealt by one of the owner's
// NONCREATURE sources (a Manabarbs / Spellshock projection hitting the active side). Apply replays them in the owner's
// state through the owner's own primitives: a damage through the owner's damage replacements (Purity prevents a
// noncombat one and gains that much; Elderscale Wurm's floor), a gain through GainLife (Rhox Faithmender's doubling,
// the lifegain watchers: Pridemate, Archangel of Thune, Heliod, Vito's and Dina's drains), a source's damage through
// the owner's Tamanoa. What the events do not account for still crosses raw. The drains the replay causes (Vito, Dina:
// the owner's player 1 loses life) go BACK in the same exchange as Apply's `reply`, which the driver applies in the
// sender's state (and so on, until nothing more crosses).
enum class MsgKind : std::uint8_t { Life, Poison, Destroy, Exile, Bounce, Tap, Gift, Return, Mill, ExileTop,
                                    ExileUntilMv, ExileName, Sacrifice, Dies, Tuck, Counters, SearchBasic, Island,
                                    // WP-B item 3: `amount` Goblin Guide reveals of the OWNER's real top card (a land goes
                                    // to its hand; a nonland stays on top). GameState::duel_guide_reveals.
                                    RevealTopLand,
                                    // R2-33: `amount` loyalty the OWNER's planeswalker lost in the other state (its projection
                                    // was attacked or burned and survived); a walker that died there crosses as Dies.
                                    Loyalty,
                                    // W3-LDF (OPPONENT ZONES ON THE WIRE, below): the owner discards its card `number` (an
                                    // effect of the active side chose it, or drew it at random, over the owner's REAL hand);
                                    // the owner discards `amount` cards of ITS OWN choice (Syphon Mind); the owner's hand was
                                    // revealed (its cards are seen: m_public_known); the owner's graveyard card `number` was
                                    // exiled (Tormod's Crypt, Farewell); the owner got emblem `name` x `amount`.
                                    Discard, DiscardOwner, RevealHand, GraveExile, Emblem,
                                    // W3-MODAL (C8, wire version 3): a CONTROL CHANGE across the channel. `number` = the
                                    // OWNER's card number (owner's numbering); `amount` = the direction:
                                    //   0 = the SENDER (the taker) took control of the receiver's permanent `number` (the
                                    //       receiver, its owner, lends it: duel_lent, no leave event -- CR 108.4 / 613.1b, a
                                    //       control change is not a zone change -- and replies Steal 1 with the real card);
                                    //   1 = the RECEIVER (the taker) controls the sender's permanent `number`: `gift` is the
                                    //       real permanent as it stands in the owner's state (a responder's steal of the
                                    //       active side's permanent; or the owner's reply to a Steal 0, which makes the
                                    //       taker's def-absent projection the real, def-present card).
                                    // W3-CC (wire version 5) EXTENDS C8 -- one message kind for every control change, the
                                    // sub-kind in `amount` (kSteal* below):
                                    //   2 = BACK TO THE RECEIVER: the receiver's own card `number`, which the sender
                                    //       controlled, is the receiver's again and stays on the battlefield (Confusion's
                                    //       exchange swapping it back; closes C8's STEAL-RETURN gap). `gift` = the
                                    //       permanent as it stands in the sender's state (tapped, counters);
                                    //   3 = BACK TO THE SENDER: the sender's own card `number`, which the receiver
                                    //       controlled, is the sender's again (the owner took it back on its turn); the
                                    //       receiver drops its copy (no leave event: not a zone change);
                                    //   4 = ENTER: the sender's own card `number` ENTERED the battlefield from the
                                    //       sender's library under the receiver's control (Curse of Unbinding); `gift` =
                                    //       the real permanent. The receiver enters it through its enter cascade and fires
                                    //       its own enter triggers (they are the controller's); the sender lends it.
                                    // An exchange is two of these (0 or 3 for one half, 1 or 2 for the other) in ONE
                                    // batch, replayed before any window: no half-swap state is visible anywhere.
                                    //   5 = W3-ZN (wire version 6; written as direction 2, renumbered at the W3-CC x W3-ZN
                                    //       integration): the SENDER put the receiver's GRAVEYARD card `number` onto its own
                                    //       battlefield under its control (a reanimation: Reanimate / Animate Dead from
                                    //       either graveyard, Portal to Phyrexia's upkeep). The receiver lends it from its
                                    //       graveyard (duel_lent) and sends NO reply: the sender's permanent is already
                                    //       the real card (it entered there, with whatever the entry gave it).
                                    Steal,
                                    // W3-ZN (wire version 6; OPPONENT ZONES, the section of that name below): the owner
                                    // exiles its HAND card `number` (an effect searched its revealed hand: The Stone
                                    // Brain; `name` = the card's name, the fallback when the number went stale); the owner
                                    // exiles its LIBRARY card `number` (or one card named `name`); the owner shuffles its
                                    // library, then draws `amount` cards (The Stone Brain's "That player shuffles, then
                                    // draws a card for each card exiled from their hand this way").
                                    HandExile, LibExile, ShuffleDraw,
                                    // Gorgons (Xathrid Gorgon; implementer i4): the OWNER's permanent `number` was petrified
                                    // in the sender's state (Xathrid's activation on its projection there: Permanent::
                                    // petrified, indefinite) and carries `amount` petrification counters now (absolute).
                                    Petrify,
                                    // Gorgons (Reaper of the Wilds; wire version 9): the OWNER's Reaper(s), projected in the
                                    // sender's state, saw `amount` creature deaths there ("Whenever another creature dies,
                                    // scry 1": GameState::duel_reaper_scries). The owner queues them (Player::
                                    // pending_death_scry) and scries on its real library at the top of its next upkeep.
                                    DeathScry };
// W3-CC: MsgKind::Steal's sub-kinds (Msg::amount). 0 and 1 are W3-MODAL's C8; 2..4 are W3-CC's (wire version 5).
inline constexpr int kStealTake           = 0;   // the sender took the receiver's permanent
inline constexpr int kStealGive           = 1;   // the receiver controls the sender's permanent (`gift` = it)
inline constexpr int kStealBackToReceiver = 2;   // the receiver's own card is the receiver's again
inline constexpr int kStealBackToSender   = 3;   // the sender's own card is the sender's again
inline constexpr int kStealEnter          = 4;   // the sender's card entered under the receiver's control
inline constexpr int kStealReanimate      = 5;   // W3-ZN: the sender reanimated the receiver's graveyard card (no reply)
// Gorgons (Sisters of Stone Death; implementer i4): the sender put the receiver's EXILED card (one its Sisters exiled,
// "exiled with" it) onto its battlefield -- the receiver lends it from its exile (no reply). Wire version 8.
inline constexpr int kStealFromExile      = 6;
struct Msg
{
    MsgKind kind = MsgKind::Life;
    int number = 0;   // owner's card number; Gift carries the creator's token number
    int amount = 0;   // Life: signed delta; Poison: counters added; Tuck: cards above it in library
    std::string name; // for the log
    Permanent gift;   // Gift: the token as it stands in the creator's state (card, counters, tapped)
    int link = 0;     // Exile: the exiler's source number in the exiler's state (exiled until it leaves); 0 = for good
    std::vector<DuelLifeEv> life_ev;   // Life (WP7): the recorded events behind `amount`; empty = a raw delta
    int src_life = 0;                  // Life with events: the SENDER's own life, synced into the owner's player 1
    // Return (sweep 2 Merfolk G1-F3, DISPLAY ONLY): the exiler's source that left in the sender's state -- its number
    // there, its name, and whether it is back on the sender's battlefield (it was blinked: Parallax Wave exiling itself
    // under Opalescence). The owner's Apply shows one line per source before the cards it held come back; nothing in
    // the owner's state reads these fields. Empty name = unknown source (no line).
    int left_src = 0;
    std::string left_name;
    bool left_back = false;
};
// WP7: record the duel life events of `s` (GameState::duel_life) while this scope lives: `s` must be a side's REAL state,
// on the thread that owns it. Nested scopes restore the previous target.
struct DuelLifeScope
{
    const GameState* prev;
    explicit DuelLifeScope(const GameState& s) : prev(g_duel_life_real) { g_duel_life_real = &s; }
    ~DuelLifeScope() { g_duel_life_real = prev; }
    DuelLifeScope(const DuelLifeScope&) = delete;
    DuelLifeScope& operator=(const DuelLifeScope&) = delete;
};
const char* MsgKindName(MsgKind k);

// The owner's public state, from its own state `s` (player 0 = the owner). Most nonland permanents become vanilla
// projections (name "<name> (opp)", no definition): printed type and base P/T are sent separately from observed combat
// modifiers, so the receiving board can apply its own type statics at the correct layer. Lands retain their real card
// for landwalk and land targets.
// CROSS-SIDE ABILITIES (E3, duel-deferral-audit.md; WP5, duel-audit-round2.md). A small parameter whitelist keeps a
// projected card's definition when its effect must operate in the other side's state: Eidolon/Spellshock on casts,
// Manabarbs on land taps, Spirit of the Labyrinth on draws, and Enchanted Evening/Opalescence type statics. These
// cards have no other abilities that would incorrectly run from the projection.
// WP6 (G7, duel-audit-round2.md): the whitelist is now ALSO a scan of the card's parameter KEYS
// (CardDefinition::duel_cross_side, derived at load): enter watchers (Soul / Essence Warden, Soul's Attendant, Auriok
// Champion, Suture Priest's drain, Hamletback Goliath -- its counters cross as a Counters message), Massacre Wurm's
// death drain (fired from OnCreatureDies, the death hub), Pyrohemia's every-end-step sacrifice (crossing as a
// Sacrifice), and Chandra's Incinerator's noncombat-damage trigger. A projection watcher sees only the ACTIVE
// player's events, and Apply marks each object it replays so the
// projections stay quiet for an event the other side's real watchers already saw (SpellEffects.h, "DUEL CROSS-SIDE
// WATCHERS").
bool CrossSideCard(const CardDefinition& d);
// Arm, in a side's duel state, the deck-gated machinery the other side's cross-side cards need there (read from the
// other side's open decklist): Manabarbs needs the damage-event pipeline (dmg_events_armed), Spirit of the Labyrinth
// the draw cap (deck_has_draw_cap), and Evening/Opalescence the type-static refresh (deck_has_type_statics).
void ArmCrossSide(GameState& s, const std::vector<Card>& other_mainboard);
PublicView Snapshot(const GameState& s);
// E8: does this decklist hold a card that mills or exiles from the OPPONENT's library, or puts an opposing permanent into
// it (Unexpectedly Absent: its X is a depth in that library -- WP19e), so its duel state needs the other side's library?
// And the determinised library of `s`'s player 0 (see PublicView::library).
bool ReadsOpponentLibrary(const std::vector<Card>& mainboard);
// s9fix-rules item 1: the same question for a deck that can come to hold one of the OTHER deck's library readers --
// a copy of it (an enter-as-copy card: Phantasmal Image copying Ulamog, the Ceaseless Hunger) or the original (a
// steal). True when `mainboard` reads by itself, or when it AcquiresOpposingAbilities and `other_mainboard` reads.
// Without it a Merfolk Image-Ulamog's attack trigger met an empty, undealt projected library and exiled nothing
// (S9__Cyclone__Merfolk__00 seq 94 / 129): ApplyAttackExileDefenderTop returns at !opponent_library_dealt.
bool AcquiresOpposingAbilities(const std::vector<Card>& mainboard);
bool ReadsOpponentLibrary(const std::vector<Card>& mainboard, const std::vector<Card>& other_mainboard);
// NC public card knowledge (t_nc_known): the hand cards the viewer knows (publicly entered, staged, or the whole hand
// while it is revealed, HandRevealed) stay out of the pool the library is drawn from.
std::vector<Card> HiddenLibrary(const GameState& s, std::uint64_t seed);
// TELEPATHY (cards/RevealedHands.h; docs/design/duel-nc.md 7.8): player `player`'s hand in `s` is revealed to the other
// player -- a permanent another player controls there (in a side's duel state: the other side's projection) says "Your
// opponents play with their hands revealed." A model of that hand then keeps it whole (DeterminiseSample, HiddenLibrary,
// under t_nc_known).
bool HandRevealed(const GameState& s, int player);
// The view's owner controls a permanent that reveals the OTHER side's hand: what HandRevealed reads on a state into which
// `v` is projected (MakeForecast: Project, then Determinise).
bool ViewRevealsHand(const PublicView& v);
// ...and while it is, every card in it is SEEN: marked Card::m_public_known, so it stays known after the reveal ends (the
// duel driver calls this on the owner's thread at each of the owner's turn boundaries; a no-op without a revealer).
void MarkRevealedHand(GameState& s, int player);
// E8 ACROSS AN END-STEP SYNC: `v` (the other side's end-step view, which Snapshot builds without a library) carries the
// library `s` already projects for the other side (player 1's library of `s`: the turn projection's HiddenLibrary less
// what `s`'s own turn took from it), so the sync's Project keeps it, and its numbers in the Given, instead of emptying
// it. `s`'s own information only. Call it for a library READER (Side::reads_lib) only: a non-reader holds no library,
// and a view with one marks it dealt (opponent_library_dealt).
void CarryProjectedLibrary(const GameState& s, PublicView& v);

// Write `v` into `s` as the foreign side (player 1): every controller-1 permanent and every projection card left in
// player 1's zones or in exile is removed first, then `v`'s permanents are added (no enter triggers: they were
// already there) and player 1's life and poison are set. Returns the baseline for Diff.
Given Project(GameState& s, const PublicView& v);

// What the active side (player 0 of `s`) did to the foreign part of its state since `g`, as messages for the owner.
// `notes` receives one line per change the channel cannot carry yet (control change, a gifted permanent).
std::vector<Msg> Diff(const GameState& s, const Given& g, Channel ch, std::vector<std::string>* notes = nullptr);

// Apply the other side's messages in the owner's state `s` (player 0 = the owner). Returns true if anything changed.
// `reply` (WP7, optional) receives what the replay did to the SENDER (player 1 here), as a Life message for the
// sender's state; null = dropped. WP7b: the reply covers the replay of ANY message, not only a Life message's events:
// a Return / Gift / Dies replayed here fires the owner's own triggers, and those that touch the sender (Scourge of
// Valkas's or Inferno Titan's enter ping, a Vito / Dina drain off a gain, Massacre Wurm's loss) are recorded as events
// in `s` while Apply runs and go back the same way. `sender_life` (WP7b; kNoSenderLife = unknown) is the sender's REAL
// life, synced into player 1 before anything replays, so a choice made here (a ping at the face for lethal) reads the
// true total and the reply is measured from it. Nothing is counted twice: the sender's own state saw none of these
// triggers (its copies of the owner's permanents are vanilla projections), and a Life message's events are replayed
// once, as before.
// S9FIX-EECYC item 2 (MTG_DUEL_REPLY_LEAVES, DEFAULT ON, =0 = life-only replies as before): the reply also carries what
// those triggers did to the SENDER's PERMANENTS -- each of its projections here that the replay destroyed, exiled
// (linked to our source when "until it leaves"), bounced, tucked or sacrificed, and each of its cards our exile held
// linked to a source of ours that left (Return) -- the Diff kinds ForecastHitsSince keeps. S9__EE__Cyclone__01 seq
// 165-176: Cyclone's Toxic Deluge killed our Parallax Wave, its "dies" message returned our Oblivion Ring here, and the
// returned O-Ring's mandatory enters trigger exiled Cyclone's Unpredictable Cyclone in OUR state only; the next Project
// then dropped that exile as a fizzle (the view still showed the Cyclone), so the trigger did nothing in the game.
// Sweep 2 Merfolk G1-F3: the owner-side display line for a Return's source leaving (Msg::left_*), as Apply emits it.
std::string LeftSourceLine(const Msg& m);
inline constexpr int kNoSenderLife = -(1 << 30);
bool Apply(GameState& s, const std::vector<Msg>& msgs, std::vector<std::string>* log = nullptr,
           std::vector<Msg>* reply = nullptr, int sender_life = kNoSenderLife);
// WP7: does this batch carry a Life message with events (the owner's replay, not the sender's view, decides life)?
bool HasLifeEvents(const std::vector<Msg>& msgs);
// WP7: is the batch nothing but Life messages with events? Then Apply's result alone says whether the owner's state
// changed (a zero-net batch of Tamanoa events with no Tamanoa is a no-op that must not mark its committed line stale).
bool OnlyLifeEvents(const std::vector<Msg>& msgs);
// S10FIX-RULES item 1 (EVENT ORDER; S10__Merfolk__Stompy__01 seq 61-66). The Diff used to send a side's Life message
// FIRST and its removals after, whatever order they happened in, so a floor / prevention permanent of the owner that
// the active side removed BEFORE its damage still applied to that damage in the owner's replay (Apex Altisaur's fight
// made Merfolk's Phantasmal Image-Elderscale sacrifice itself in main 1, yet Elderscale's floor saved Merfolk at 7
// from 57 combat damage). The active state now writes order markers into duel_life (DuelLifeEv::BfSnap / BfNum), and
// the Diff puts each removal of a projection that had left before a recorded event AHEAD of that event, splitting the
// Life message where a removal falls between events (the later fragments carry src_life = kNoSenderLife: Apply syncs
// the sender's life once, from the first fragment, before anything replays).
// RealLifeEvents: the recorded events without the markers (what a Life message carries).
std::vector<DuelLifeEv> RealLifeEvents(const std::vector<DuelLifeEv>& rec);
// LifeEventsBeforeLeave: how many REAL events in `rec` were recorded while projection `num` was still on the battlefield
// (the index of the first real event whose snapshot lacks it); the real-event count when it never left before one.
int LifeEventsBeforeLeave(const std::vector<DuelLifeEv>& rec, int num);
// OrderLeavesBeforeLife: reorder a Diff's output. `life_at` = the index of its Life message (-1 = none); each leave is
// (projection number, [begin, end) of its messages in `out`). Removals that happened before some event move ahead of it.
struct LeaveSpan { int num = 0; std::size_t begin = 0, end = 0; };
void OrderLeavesBeforeLife(std::vector<Msg>& out, int life_at, const std::vector<LeaveSpan>& leaves,
                           const std::vector<DuelLifeEv>& rec);

// E10 helpers. ParkLinked: in the EXILER's state `s`, hold the projection card `proj` in exile linked to the exiler's own
// source `source` (owner = player 1), as FadeExilePermanent would have parked it. LinkOwnerExile: in the OWNER's state,
// mark the owner's exiled card `number` as linked to the projection of the exiler's source `source`. ReturnUnlinked: in
// the owner's state, return every owner's card linked to a projection source that is no longer on the battlefield.
// Returns how many returned.
void ParkLinked(GameState& s, int source, Card proj);
bool LinkOwnerExile(GameState& s, int number, int source);
int ReturnUnlinked(GameState& s);

// The defender's race leaf on a combat result (docs/design/duel-s1-plan.md 3.6). `s` is the ATTACKER's state after
// combat; the defender is player 1 there. Larger is better for the defender. Both clocks are CHUMP-AWARE: each
// turn the defending side of a race puts one creature in front of the biggest attacker it can block, so a creature
// kept back is priced as a future chump (a plain power race made every chump look free).
struct LeafScore
{
    int tier = 0;            // 0 dead, 1 losing the race, 2 winning it
    int clock = 0;           // winning: -(my turns to kill); losing: their turns to kill me
    int clock2 = 0;          // winning: their turns to kill me; losing: -(my turns to kill)
    long long board = 0;     // (power + toughness) of my creatures - theirs
    long long life = 0;      // my life - theirs (the clocks already price life; a tied race keeps the board first)
    // S8 item 2 (MTG_DUEL_LEAF_EXPOSURE, DEFAULT OFF; set8 S8__Stompy__Merfolk__00 seq 31): 1 when my life exceeds the
    // power the other side could swing at me on its next turn with NOTHING blocked (its creatures that race from turn
    // 1), else 0. Ranked after the clocks and before the board: with the race tied, a line that survives an unblocked
    // swing (landwalk granted later, a lord, a pump) beats one that keeps more material. Always 0 with the lever off,
    // so every comparison is the old one. Last in the struct so positional initialisers are unaffected.
    int safe = 0;
    // s9fix-deck item 2 (MTG_DUEL_LEAF_MANA, DEFAULT OFF, a VALUATION: the USER's call; S9__Merfolk__Stompy__02 seq 21):
    // while SearchBlocks scores a declaration with the lever on (t_leaf_mana) and the race is not won (tier 1), `calm` = 1
    // when their race clock against me exceeds LeafManaCalm() turns (no pressure), and then `mana` = the mana my
    // surviving mana creatures make on my next turn. Ranked right after the tier: between two calm lines the one that
    // keeps more creature mana wins before the clocks; a line under pressure keeps the old order. Both 0 with the lever
    // off, so every comparison is the old one. Last in the struct so positional initialisers are unaffected.
    int calm = 0;
    int mana = 0;
    bool operator<(const LeafScore& o) const
    {
        if (tier != o.tier) { return tier < o.tier; }
        if (calm != o.calm) { return calm < o.calm; }
        if (mana != o.mana) { return mana < o.mana; }
        if (clock != o.clock) { return clock < o.clock; }
        if (clock2 != o.clock2) { return clock2 < o.clock2; }
        if (safe != o.safe) { return safe < o.safe; }
        if (board != o.board) { return board < o.board; }
        return life < o.life;
    }
};
bool LeafExposureOn();   // MTG_DUEL_LEAF_EXPOSURE (DEFAULT OFF)
// s9fix-deck item 2: THE CALM-BOARD MANA KEY. The race leaf is a STATIC race: neither side develops, so a defender whose
// kill comes from its hand (Stompy: Natural Order / Craterhoof off its elves) reads "their clock 18 turns" (a 2/2 traded
// for Elvish Archdruid) as far better than "their clock 5" (take 2 at 17, keep the Archdruid), and gave up its lord and
// best mana creature at 17 life with no pressure (and the elf chumps of MBurn-Stompy at 16-17). With the lever on,
// SearchBlocks scores its declarations with t_leaf_mana set; DefenderLeaf then fills LeafScore::calm / mana (above).
// LeafManaOn() = MTG_DUEL_LEAF_MANA (heurarm DUEL_LEAF_MANA, DEFAULT OFF); LeafManaCalm() = MTG_DUEL_LEAF_MANA_CALM
// (turns, default 4). LeafCreatureMana(s, who) = the mana `who`'s live creatures make in one tap each (a fixed dork its
// amount, a scaled dork its count over the survivors), the key's value; exposed for the unit tests.
bool LeafManaOn();
int LeafManaCalm();
int LeafCreatureMana(const GameState& s, int who);
inline thread_local bool t_leaf_mana = false;
// S8 stompy item 1: THE RACE CLOCK HORIZON (MTG_DUEL_LEAF_CLOCK_HORIZON = N, a numeric valuation setting, DEFAULT 0 =
// off; set8 S8__Stompy__MBurn__00 / S8__MBurn__Stompy__00 seq 22). With N > 0, in the leaves that get the defender's
// provider (block, Wave and defender-choice searches), each side's race clock past N of the attacker's turns reads N + 1
// (tier and both clocks): two races that neither side finishes within N tie there and the board decides. The race is a
// static board, so "dead in 16 turns" against "dead in 15" is not a difference the game can realise; it outranked the
// defender's only mana creature. LeafClockHorizon() = the setting (t_leaf_clock_horizon >= 0 overrides it: unit tests).
int LeafClockHorizon();
inline thread_local int t_leaf_clock_horizon = -1;
LeafScore DefenderLeaf(const GameState& s, const DecisionProvider* defender_provider = nullptr);
// S8 THE SURVIVAL STAGE (SearchBlocks at a finite budget; set8 S8__Merfolk__Stompy__01 seq 54): `cands` (an
// EnumerateDeclarations pool, fewest blockers first, the rule's declaration at `rule_at` or -1) is cut to kEnumerateCap
// declarations in this ADMISSION ORDER: the first one (no block), then every declaration the defender survives by
// ctrlblock::IncomingDamage (< its life), then the rest; the rule's declaration rides on top. The kept ones stay in
// enumeration order (so SearchBlocks' ties still go to the earlier declaration) and `rule_at` is remapped. A no-op when
// the pool has at most kEnumerateCap entries. An ORDER, not a prune: what it leaves out is scored at a larger budget.
void StageBlockCandidates(const GameState& s, const std::vector<int>& atk_idx, std::vector<ctrlblock::Plan>& cands,
                          int& rule_at);
// THE BUDGET-STAGED ADMISSION ORDER shared by StageBlockCandidates and StageWaveSubsets: of `n` pooled candidates in
// enumeration order, mark `cap` to score -- candidate 0 first (no block / no exile), then every candidate `survives(i)`
// accepts, in order, then the rest, in order; `pinned` (>= 0: the rule's declaration) is kept on top of the `cap`.
// Returns the keep mask (the caller keeps the marked candidates in enumeration order). `survives` is an ESTIMATE that
// only orders admission; every admitted candidate is still resolved and scored by the search.
std::vector<char> StageAdmitMask(int n, int cap, int pinned, const std::function<bool(int)>& survives);

// The defender's SEARCHED declaration (3.5): every distinct legal declaration (complete when `unlimited`, else
// kEnumerateCap of them in StageBlockCandidates' admission order; the rule's declaration is always included), each resolved on a copy of `s` by the real combat
// code with the plan forced, scored by DefenderLeaf; the best (ties: the earlier candidate) is returned. `s` is the
// attacker's real state at the combat damage step. `info` (optional) receives a log line.
// BLOCK PRUNE for obvious cases (USER 2026-12-04, ruling 1b: "There are some cases where blocking is obvious and we
// should prune the no block case as well. That doesn't always need to be available. Cases that make it trickier are
// when you have pumps and such. In those cases no block should always be available, but if the opponent has none of
// those and the block is safe we should do it."). LOSSY (a heuristic restriction of the defender's declarations), so
// DEFAULT OFF (manifest "block_prune": "on" on the DEFENDING side) and measured against the unpruned search.
// A side's possible COMBAT TRICKS are read from its DECKLIST (open lists: public information) at duel start: every
// nonland instant or flash card with a combat-relevant effect (damage, a pump, creature removal / bounce / tuck, Boros
// Charm, a flash creature). Whether one is possible NOW is judged from public facts only: its mana value against the
// side's untapped lands in the state the declaration is made in, an alternative cost (Fireblast, Invigorate) always
// payable. When neither side can have one, for every attacker that has a SAFE single block (a blocker that survives
// it: toughness > its combat damage, no deathtouch, not a reflector), every declaration that leaves that attacker
// unblocked is removed. It removes declarations only; the rest are still resolved and scored (the search decides).
struct TrickCard { int mv = 0; bool alt = false; };
using TrickList = std::vector<TrickCard>;
TrickList TricksOf(const std::vector<Card>& mainboard);
bool TrickPossible(const TrickList& tricks, int untapped_lands);
struct BlockPrune
{
    const TrickList* atk = nullptr;   // the ATTACKING side's tricks (player 0 of the declaration's state)
    const TrickList* def = nullptr;   // the DEFENDING side's (player 1)
    const DecisionProvider* defender_provider = nullptr; // scorer's deck, even when the prune is off
    // WP9b THE END-STEP LOOP REFUND (WaveLoopNeed; 0 = off): the defender's Opalescence + Parallax Wave loop runs at the
    // end of this turn (the opponent's end-step sweep), so a Wave counter spent at this combat comes back (the Wave
    // exiles itself and re-enters with its fading count) and the attacker it exiled is exiled for good. SearchWaveBlocks
    // scores an exile set as free when, after paying it, some Wave still holds at least this many counters (its
    // enablers + itself: the loop stays possible); otherwise as before (the counter is gone, the attacker returns).
    int wave_loop_need = 0;
    // set6 row D item 2 (MTG_DUEL_LEAF_BURN, DEFAULT OFF): each side's public burn reach per card (BurnPerCard of its
    // decklist, hundredths of a damage point). atk = the ATTACKING side (player 0 of the declaration's state), def =
    // the defender. SearchBlocks hands them to DefenderLeaf through t_leaf_burn while the lever is on.
    int atk_burn = 0;
    int def_burn = 0;
};
// set6 row D item 2: a deck's expected FACE burn per card drawn, in hundredths of a damage point: the summed damage of
// its instants and sorceries that can deal damage to a player (direct damage aimed at any target / a player / the
// paired Searing Blaze form, Fireblast's 4) over the decklist's size. Open decklist = public information.
int BurnPerCard(const std::vector<Card>& mainboard);
// While set (SearchBlocks, MTG_DUEL_LEAF_BURN on), DefenderLeaf's race adds each side's burn: its hand count times its
// per-card reach now, and the per-card reach again for every turn's draw. {attacker, defender} of the leaf's state, in
// hundredths. nullptr everywhere else: DefenderLeaf unchanged.
struct LeafBurn { int atk = 0; int def = 0; };
inline thread_local const LeafBurn* t_leaf_burn = nullptr;
bool LeafBurnOn();
// WP9b: the counters a Wave of player 0 in `s` needs for the Opalescence loop (WaveSelfTargetEnablers + 1; the least
// over its Waves), or 0 when no loop is possible (no sweep rule, no Opalescence, no Wave that can target itself).
// MTG_DUEL_WAVE_LOOP_REFUND=0 turns the refund off (returns 0).
int WaveLoopNeed(const GameState& s);
// F2 (ee-census-losses D2): the counters a Wave of player 0 should END this turn with so the loop runs after we cast the
// Opalescence in our HAND next turn (the Wave + its Grove enablers + 1 for our fading upkeep), or 0 when that does not
// apply (Opalescence already on our battlefield, none in hand, not castable by our mana sources, no Wave, two Groves).
// WaveLoopNeed returns it in place of 0 under MTG_DUEL_WAVE_RESERVE_AHEAD=1 (DEFAULT OFF).
int WaveReserveAhead(const GameState& s);
struct BlockSearchStats
{
    int cands = 0;     // declarations resolved and scored
    int chosen = -1;   // the index chosen
    int rule_at = -1;  // the index of RulePlan's declaration (what the attacker's lookahead predicted)
    int pruned = 0;    // declarations the block prune removed (0 when it is off or did not apply)
};
ctrlblock::Plan SearchBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                             bool unlimited, std::string* info = nullptr, BlockSearchStats* stats = nullptr,
                             const BlockPrune* prune = nullptr, LeafScore* score_out = nullptr);
bool SearchDevilKillChoice(const GameState& s, int defender, int amount, int devil_number,
                           const DecisionProvider* defender_provider);
// W3-CC: THE NON-ACTIVE SIDE'S EXCHANGE CHOICE (duelhook::t_exchange_choice; Confusion in the Ranks, "its controller
// chooses target permanent another player controls"). `s` = the ACTIVE side's real state, `chooser` = the non-active
// player there (player 1: DefenderLeaf's side), `entrant_number` = the entrant it controls, `cands` = the FULL legal
// target list (battlefield indices). Each candidate is exchanged on a copy (ExchangeControl, the real primitive) and
// scored by DefenderLeaf with the chooser's provider; the best is returned (ties: the earlier candidate, the engine
// order). The trigger is mandatory, so there is no decline. -1 when nothing applies (no candidate, chooser not player 1).
// The other player's decision, made by its own model -- never one of the searching side's options.
int SearchExchangeChoice(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands,
                         const DecisionProvider* chooser_provider);

// ---- INSTANT-SPEED RESPONSES (plan section 6 item 7; manifest "respond", DEFAULT ON: it only ADDS options, "pass" is
// always one of them) --------------------------------------------------------------------------------------------
// WAVE RETURNS in DefenderLeaf (WP14a, VERIFY8 "SEARCH-QUALITY"; replaces the permanent counter price
// t_leaf_waves). A Parallax Wave's exile lasts only until the Wave leaves (CR 607.2a), and Fading sacrifices it at
// its controller's upkeep when no counter can be removed (CR 702.32a): a Wave left with c fade counters after this
// combat (and no further spends) loses one at each of the defender's next c upkeeps and is sacrificed at the (c+1)-th,
// so every creature it holds is back, untapped, for the attacker's (c+1)-th turn from now. While t_leaf_waves is set
// (by the response searches and the defender's block searches; nullptr everywhere else: DefenderLeaf unchanged), the
// leaf scores the race with those returns, under the better of two future policies for the remaining counters:
//   HOLD  -- spend nothing more: each Wave's creatures return at attacker turn c+1;
//   SPEND -- every Wave with c >= 2 spends its c - 1 counters left after the next fade at the attacker's next combat
//            on the biggest targetable attackers present then; that Wave is then sacrificed at the following upkeep, so
//            those and its held creatures are back for attacker turn 2.
// Both are lines the defender can really take (public information only: the counters, the exiled cards); the leaf
// takes the better, as an evaluation, never a choice made in the window.
struct LeafReturn
{
    int pow = 0;
    int tough = 0;
    bool fly = false;
    bool reach = false;
};
struct LeafWave
{
    int left = 0;                     // fade counters on it now (after this window's spends)
    std::vector<LeafReturn> held;     // the attacker's creatures it exiled until it leaves (tokens never: CR 111.8)
};
inline thread_local const std::vector<LeafWave>* t_leaf_waves = nullptr;
// The leaf's Waves of `s` (pay order = battlefield order): every Parallax Wave in `waves` (its number on `s`'s
// battlefield and in the exile links, its fade counters now), each holding the creature cards of `s.exile` linked to
// that number (the stats a returning card has: its printed / projected characteristics on `s`).
std::vector<LeafWave> LeafWavesOf(const GameState& s, const std::vector<std::pair<int, int>>& waves);
// The stats of a creature returning to the attacker's board (healed, untapped), read from permanent `p` on `s`.
LeafReturn ReturnStatsOf(const Permanent& p, const GameState& s);
// HEALED SURVIVORS in DefenderLeaf: while set, a surviving creature counts at full toughness (its marked damage wears
// off at cleanup) instead of its remaining toughness. Set only inside the response searches (SearchWaveBlocks), so the
// plain block search keeps the exp4 model byte for byte; making it universal is a separate play change (to measure).
inline thread_local bool t_leaf_heal = false;
// Can the defender's Parallax Wave target this attacker? The REAL legality test (FadeExileTargetLegal, the Wave's own
// main-phase and sweep test): a creature, no shroud (COMPUTED: Lightning Greaves on an attacker in its own state), no
// hexproof against the Wave's controller. The Wave's controller is the side that is not active (the defender): in the
// attacker's real state that is player 1; in the lookahead's mirrored state too. (duel-audit-round2.md R2-2.)
bool WaveTargetable(const Permanent& p, const GameState& s);
// ---- RESPONSE-WINDOW HYGIENE (duel-audit-round2.md G4, R2-10) ----------------------------------------------------
// A response window opens in the ACTIVE side's state, part-way through its turn, so the responder's resources are
// re-derived there at the moment it opens, never taken from the read made before the turn.
// The responder's Parallax Waves still able to pay: `waves` = (the responder's card number, fade counters) at the start
// of the active turn, battlefield order; `spent` = the responder's card number of the Wave that paid each exile of this
// turn's windows. A Wave whose projection (kProjBase + number) has left `s` -- destroyed, exiled, bounced or sacrificed
// earlier in the turn -- has no ability left to activate (CR 113.6 / 602.1), so it contributes nothing; the others keep
// their counters less what this turn already took off them. Same order, zero-counter Waves dropped.
std::vector<std::pair<int, int>> LiveWaves(const GameState& s, const std::vector<std::pair<int, int>>& waves,
                                           const std::vector<int>& spent);
// Can the responder still pay `cost` from its untapped sources? `responder` = a copy of the responder's state from
// before the active turn; every permanent of the responder's whose projection has left `s` is removed (with any Aura
// left attached to nothing, so Utopia Sprawl goes with its land), and one the active turn tapped is tapped, before its
// available mana is read. (Force of Vigor's mana cost after land destruction.)
bool LiveCanPay(const GameState& s, GameState responder, const ManaCost& cost);
// The defender's SEARCHED instant-speed Wave + block decision at a combat (`s` = the attacker's state, the defender is
// player 1): every subset W of the targetable attackers with |W| <= wave_left (fewest exiles first; complete when
// `unlimited`, else the first kWaveSubsetCap), each W exiled on a copy (`real_exile`: through the owner's exile, so
// leave triggers fire; else the attackers are simply removed -- the lookahead's projections), then the blocks of the
// rest searched (SearchBlocks) and scored with DefenderLeaf under the Wave returns (t_leaf_waves: `waves` with W paid
// by the first Waves first, each exiled attacker added to its paying Wave's held creatures; `waves` nullptr = one Wave
// holding `wave_left` counters and nothing else). The best pair wins; ties go to the earlier candidate (no exile first).
// A searched node, never a pick: W = {} is always a candidate.
// S8 (set8 S8__Stompy__EE__00 seq 97-100): at a finite budget the kWaveSubsetCap scored subsets are no longer the first
// ones in that order but StageWaveSubsets' admission order over up to kWaveSubsetStagePool of them (MTG_DUEL_WAVE_STAGE,
// DEFAULT ON; =0 = the old first-kWaveSubsetCap cut, the A/B control arm).
constexpr int kWaveSubsetCap = 16;
// The finite-budget Wave search's ADMISSION POOL (S8): up to this many subsets are enumerated (fewest exiles first),
// staged, and the first kWaveSubsetCap of that order scored. A PRICE on enumeration, never read at an unlimited budget.
constexpr int kWaveSubsetStagePool = 1024;
// The damage the rest of an attack deals the defender after a Wave exile: `atk_idx` = the attackers left on `s` (W
// already removed), each blocked as ctrlblock::RulePlan would block it (chump blocks when lethal, SurviveReassign),
// measured by ctrlblock::IncomingDamage, plus `exalted_bonus` per unblocked attacker. An ESTIMATE on combat facts that
// orders admission (StageWaveSubsets), never a decision: the search exiles W and SEARCHES the blocks.
int WaveSurvivalDamage(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus);
// S8 THE WAVE SURVIVAL STAGE: `subsets` (SearchWaveBlocks' pool, fewest exiles first, {} first) is cut to
// kWaveSubsetCap in StageAdmitMask's order: no exile, then every subset W after which the defender survives
// (WaveSurvivalDamage of the attackers left once W is removed < the defender's life; a lord in W stops pumping), then
// the rest. Kept in enumeration order. A no-op when the pool has at most kWaveSubsetCap entries. An ORDER, not a prune.
void StageWaveSubsets(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int exalted_bonus,
                      std::vector<std::vector<int>>& subsets);
struct WaveChoice
{
    std::vector<int> exile;   // the attackers' card numbers to exile (empty = pass)
    ctrlblock::Plan plan;     // the blocks of the remaining attackers (indices = positions in the rebuilt atk list)
    int subsets = 0;          // candidates W scored
    long long cands = 0;      // block declarations scored over all W
    LeafScore score;          // the chosen pair's DefenderLeaf (WP4: SearchAnnihilator compares sacrifices by it)
};
WaveChoice SearchWaveBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            int wave_left, bool unlimited, const BlockPrune* prune, bool real_exile,
                            const std::vector<LeafWave>* waves = nullptr);
// After exiling `exile` from `s` (already done), rebuild the attacker list of `nums` (the attackers' card numbers in
// atk order) and the count of declared attackers among the first `declared_n`.
void RebuildAttackers(const GameState& s, const std::vector<int>& nums, int declared_n, std::vector<int>& atk_idx,
                      int& declared_out);
// FORCE OF VIGOR in response to a cycling ability whose draw a replacer would replace (`s` = the cycling side's state,
// player 0; the responder is player 1). Candidates: pass, then every set of up to `max_targets` of the cycler's
// artifacts / enchantments (larger sets first). Each is scored on a copy: the targets destroyed, the cycler's hidden
// zones replaced by one seeded determinisation (public information only), the cycle resolved (a replaced draw: the walk,
// and a creature hit put onto the battlefield), then DefenderLeaf. Ties go to the earlier candidate (pass first).
// Returns the targets' card numbers (empty = pass).
// A target is a cycler's permanent that is an artifact or an enchantment NOW and that the responder may target (no
// hexproof, no shroud: CR 702.11b / 702.18a). `every_permanent_enchantment`: the responder's Enchanted Evening is on the
// battlefield. The caller reads this explicitly on the responder's side; WP5 also carries the Evening as a
// definition-present projection, so its layer-4 static applies in the cycler's state. Every cycler's permanent,
// creatures and lands included, is then a legal target (CR 601.2c). (duel-fov-audit.md, defect A.)
std::vector<int> SearchFov(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                           bool every_permanent_enchantment = false);

// ANNIHILATOR: THE DEFENDER'S SEARCHED EDICT (duel-audit-round2.md R2-7 / R2-8, WP4; USER ruling 3; CR 702.86a). `s` =
// the attacker's REAL state at declare attackers with the trigger(s) on the stack (the defender is player 1); `n` = the
// permanents to sacrifice. `classes`: the defender's permanents (card numbers in `s`) grouped into INTERCHANGEABLE
// classes (same characteristics in both states: an identity fold), ordered by the defender's sacrifice order, cheapest
// class first (the caller's order, see DuelRunner DefenderSacClasses). Candidates: every multiset of min(n, all) of them
// (complete when `unlimited`, else the first kSacCap; the first candidate is the n cheapest), in the order "most of the
// cheaper classes first". R2-8: when a candidate sacrifices a Parallax Wave that still has fade counters (`waves`: the
// defender's Waves with counters, (projection number, counters)), the defender may first spend THOSE counters on
// attackers with the trigger on the stack -- each subset W0 of the targetable attackers up to that many (fewest first,
// complete when `unlimited`, else kWaveSubsetCap) is a candidate too; the sacrifice then returns them (the Wave left),
// untapped and out of combat. Each (sacrifice, W0) is resolved on a copy and scored by the rest of the defender's combat
// as it will really be searched: SearchWaveBlocks over the surviving Waves' counters (`wave_left` minus the sacrificed
// Waves'), blocks included. The best wins; ties go to the earlier candidate (the cheaper sacrifice, then no W0). A
// searched choice of the DEFENDER, never a pick: every candidate is resolved and scored.
// `exalted_bonus` is 0 (the trigger resolves before the attacker's exalted is counted; no annihilator deck has exalted).
// THE CANDIDATE COUNT (WP-B item 5, duel review set 1; CLAUDE.md "COMPLETENESS AT LARGE BUDGET"): a budget RE-PRICES the
// enumeration, it never makes a sacrifice unfindable. Unlimited (budget 0): every candidate. A finite budget scores
// kSacCap candidates per kSacCapRefMs of the defender's play budget (at least kSacCap), so a larger budget scores
// proportionally more and every choice is reached once it is large enough. Before this the cap was kSacCap at every
// finite budget. Candidates removed by the sound folds below (identity classes, the Aura-host dominance) do not count.
constexpr int kSacCap = 24;
constexpr int kSacCapRefMs = 100;
inline int SacCandidateCap(int play_budget_ms)
{
    if (play_budget_ms <= 0) { return 1 << 20; }
    const long long c = static_cast<long long>(kSacCap) * play_budget_ms / kSacCapRefMs;
    return static_cast<int>(std::min<long long>(1 << 20, std::max<long long>(kSacCap, c)));
}
// An Aura of the defender's attached to another of its permanents, as card numbers in the ATTACKER's state `s` (both are
// projections there, and a projection carries no attachment: the owner's state says which Aura is on which host).
//  * The probe (SearchAnnihilator) puts `aura` into the graveyard when `host` is sacrificed (CR 704.5m), so a set that
//    sacrifices an enchanted land is priced with the Auras it takes along. Before this the probe kept them, so
//    sacrificing a Wild Growth land looked free.
//  * `fold` (THE AURA-HOST DOMINANCE, a SOUND fold, default ON -- cyclone audit P1): a set that sacrifices `host` but not
//    `aura` loses host AND aura; the same set with `aura` in place of `host` loses the aura only. Its board is a
//    superset, every other permanent identical, so it is never worse, and the set is dropped. Proven only where
//    keeping the host can cost nothing and losing it gains nothing: the host is a LAND (no land in the card pool has a
//    leave or dies trigger; its own abilities are optional), the Aura is the defender's own (not a bestowed face), no
//    exile is linked to either, neither has counters, and the owner's deck reads no graveyard projection a land card
//    can change (GyR_AllNames / TypeCounts / LandsEdgeNames / DescendCount: a land in the graveyard could matter).
struct SacAttach
{
    int aura = 0;
    int host = 0;
    bool fold = false;
};
// The defender's SACRIFICE ORDER and identity classes (SearchAnnihilator's `classes`), cheapest first, and its Aura
// attachments. `s` = the attacker's state (the defender is player 1), `owner` = the defender's real state, `prov` = the
// defender's provider (the value order, below; may be null).
struct SacClasses
{
    std::vector<std::vector<int>> classes;
    std::vector<SacAttach> attach;
};
SacClasses DefenderSacClasses(const GameState& s, const GameState& owner, const DecisionProvider* prov);
struct SacChoice
{
    std::vector<int> sacrifice;                       // the card numbers (in `s`) to sacrifice, in class order
    std::vector<std::pair<int, int>> pre_exile;       // W0: (attacker card number, paying Wave projection number)
    int cands = 0;                                    // (sacrifice, W0) candidates scored
    LeafScore score;
};
SacChoice SearchAnnihilator(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int n,
                            const std::vector<std::vector<int>>& classes, const std::vector<std::pair<int, int>>& waves,
                            int wave_left, bool unlimited, const BlockPrune* prune,
                            const std::vector<SacAttach>* attach = nullptr, int sac_cap = kSacCap);
// W3-ZN: THE DEFENDER'S CHOICE OUTSIDE COMBAT (core/DuelHooks.h t_defender_pick; control-decks batch 5 W3-ZN). `s` = the
// ACTIVE side's state (the defender is player 1), `owner` = the defender's real state (or a stand-in holding its own
// board: read for the Aura attachments only), `kind` = duelhook::DefenderPick. Returns card numbers in `s`.
//  * EdictCreatures (Portal to Phyrexia: "each opponent sacrifices three creatures of their choice"): the annihilator
//    edict without the combat -- DefenderSacClasses' order and identity classes restricted to the defender's CREATURES
//    (the Aura-host dominance is switched off: its premise substitutes an Aura, which is not a creature), then
//    SearchAnnihilator with no attackers and no Waves: every multiset of min(n, creatures) resolved on a copy and scored
//    by DefenderLeaf; ties go to the earlier (cheaper) candidate.
//  * GraveyardExile (Relic of Progenitus: "target player exiles a card from their graveyard"): candidates = every
//    multiset of min(n, cards) of the defender's graveyard IDENTITY classes (same name: interchangeable cards, an
//    identity fold), in DefenderGraveyardOrder (lands first, then lowest mana value, then oldest: the goldfish rule's
//    order), each resolved on a copy (the cards to exile) and scored by DefenderLeaf; ties go to the earlier candidate.
// A searched choice of the DEFENDER, never the active side's pick. `cap` = the candidate count (SacCandidateCap of the
// defender's play budget; every candidate when `unlimited`): a price, never a gate -- a larger budget reaches more.
std::vector<int> DefenderPickChoice(const GameState& s, const GameState& owner, int kind, int n,
                                    const DecisionProvider* prov, bool unlimited, const BlockPrune* prune, int cap,
                                    int* cands_out = nullptr);
// The defender's graveyard identity classes (card numbers in `s`, players[1].graveyard), in the candidate order above.
std::vector<std::vector<int>> DefenderGraveyardClasses(const GameState& s);
// ---- FORCE OF VIGOR WINDOWS ON THE ACTIVE SIDE'S TURN (duel-fov-audit.md section 7) -----------------------------
// The responder (player 1 of the active side's state `s`) may cast Force of Vigor in three windows of the active
// side's real turn: in response to a cycle Unpredictable Cyclone would replace (SearchFov), at the declare-attackers
// step jointly with its Parallax Wave and its blocks (SearchFovCombat), and at the end step (SearchFovTargets with no
// continuation). Every window is the same SEARCHED node: "pass" is candidate 0, then every set of up to two legal
// targets (pairs first, then singles; identical permanents folded), each scored by the SAME scorer. Ties go to the
// earlier candidate, so a cast must strictly beat passing.
//
// THE SCORE (FovScore): the WHOLE position after the candidate, valued by playing it forward -- both sides, the
// responder's hand and resources included (duel-fov-audit.md section 7.2). The candidate's targets are destroyed on a
// copy (the real owner op: dies triggers fire), the window's own continuation runs (the cycle's walk; the combat with
// the searched Wave and blocks), the active side's hidden zones are determinised (public information only; one seed
// for every candidate of a window: common random numbers), and the scorer plays the position forward. In the duel
// (DuelRunner FovForecast): the rest of the active side's turn by a copy of its engine; then the responder pays for the
// candidate exactly as it will after the turn (the Force to the graveyard; its mana, or the pitched card chosen by the
// same searched pitch, SearchPitch) on a copy of its own state; then the responder's next fov_turns turns (SideConfig; default kFovTurnsDefault) by a copy of
// its own engine, with the active side's turn between them, the two states exchanged through the real channel
// (Snapshot / Project / Diff / Apply). Read from the responder's state at the end with the evaluation the duel's
// searched pitch uses (SearchPitch): alive, won (earlier better), DefenderLeaf from the responder's side, then the
// resources key when pitch_res is on. So the Force and the pitched card cost exactly what holding them would have
// been worth to the responder's own next turns, and an engine piece (Unpredictable Cyclone, Aether Vial, Manabarbs)
// or a land is worth what its absence changes in the active side's turn between: no card is weighted by hand.
// FovScoreOf (the zero-turn leaf, unit tests) reads the active side's state only: outcome and DefenderLeaf.
struct FovScore
{
    int outcome = 1;      // 0 the responder lost in the forecast, 1 neither, 2 the active side lost
    int won = 0;          // the responder won: plies of the forecast left when it did (earlier = larger); else 0
    LeafScore leaf;       // DefenderLeaf from the responder's side at the forecast's end
    long long res = 0;    // SearchPitch's resources key (pitch_res; 0 when off)
    // AGREEMENT METRIC (log only, MTG_DUEL_AGREE; DuelRunner.cpp AgreeNote): the forecast's own continuation of the
    // active side's current turn -- its CAST_SPELL / PLAY_LAND lines -- for comparison with what the active side really
    // does next. Not part of the order; null unless the metric is on. Add keeps the first determinisation's.
    std::shared_ptr<const std::vector<std::string>> x_line;
    bool operator<(const FovScore& o) const
    {
        if (outcome != o.outcome) { return outcome < o.outcome; }
        if (won != o.won) { return won < o.won; }
        if (leaf < o.leaf || o.leaf < leaf) { return leaf < o.leaf; }
        return res < o.res;
    }
    // THE RACE KEYS (outcome, won, the leaf's tier / clock / clock2): what a held card can be traded for. The rest of
    // the order (the leaf's board and life, resources) prices the board at the forecast's end but not the cards each
    // side still holds, so between candidates that spend DIFFERENT cards it is not a comparison of positions.
    bool RaceLess(const FovScore& o) const
    {
        if (outcome != o.outcome) { return outcome < o.outcome; }
        if (won != o.won) { return won < o.won; }
        if (leaf.tier != o.leaf.tier) { return leaf.tier < o.leaf.tier; }
        if (leaf.clock != o.leaf.clock) { return leaf.clock < o.leaf.clock; }
        return leaf.clock2 < o.leaf.clock2;
    }
    // K DETERMINISATIONS (SearchFovTargets `k_dets`): a candidate's score is the per-key SUM of its K scores (K x the
    // per-key mean; every candidate has the same K). Each key's sum is monotone in that key, so a candidate at least as
    // good as another in every determinisation (the full order) is at least as good in the sum; the order and RaceLess
    // read the sums as they read one score.
    void Add(const FovScore& o)
    {
        outcome += o.outcome;
        won += o.won;
        leaf.tier += o.leaf.tier;
        leaf.clock += o.leaf.clock;
        leaf.clock2 += o.leaf.clock2;
        leaf.board += o.leaf.board;
        leaf.life += o.leaf.life;
        leaf.calm += o.leaf.calm;
        leaf.mana += o.leaf.mana;
        res += o.res;
        if (!x_line) { x_line = o.x_line; }
    }
};
// The score of a finished forecast state (`s` = the active side's state, the responder = player 1).
FovScore FovScoreOf(const GameState& s);
// A scorer: `probe` = the active side's state after the candidate and the window's continuation (hidden zones
// already determinised); `resume` = where the active side's current turn resumes (GameEngine::ResumeAt as int);
// `cast` = the candidate casts the Force (false: pass), so the scorer charges the responder its cost; `det` = the
// determinisation (0..k_dets-1): the scorer's own hidden draws (the responder's library) use FovDetSeed(base, det), the
// same for every candidate (common random numbers).
using FovScorer = std::function<FovScore(GameState& probe, int resume, bool cast, int det)>;
// The zero-turn scorer: FovScoreOf(probe) at once (unit tests; a caller without an engine to forecast with).
FovScore FovLeafScore(GameState& probe, int resume, bool cast, int det);
// The seed of determinisation `det` of a window whose base seed is `base`: det 0 = `base` itself (k_dets 1 = the single
// determinisation the window always used), det > 0 a mix of both. A function of the window's seed and the index only,
// never of the candidate: every candidate, pass included, is scored on the same K shuffles.
std::uint64_t FovDetSeed(std::uint64_t base, int det);
// The window forecast's plies after the rest of the active side's turn ('X' = the active side's turn, 'Y' = the
// responder's): fov_turns responder turns with the active side's turns between them; `close_opp` (manifest
// "fov_window_close": "opp") adds the active side's turn after the responder's last, so the score is read after the
// turn in which a threat left on the board is used. Index 0 is the rest of the current turn ('X').
std::string FovForecastSchedule(int fov_turns, bool close_opp);
// The most determinisations a window may score per candidate (manifest "fov_window_k", 1..kFovKMax).
constexpr int kFovKMax = 16;
// The legal targets of the responder's Force of Vigor on the active side's battlefield, IDENTITY-FOLDED into classes
// (CastTriggerTargetFoldKey: same characteristics, tapped / sick state, counters, attachments; attackers never fold
// with non-attackers): each class lists the card numbers of interchangeable permanents. A target is an artifact or an
// enchantment NOW (every permanent under the responder's Enchanted Evening, SearchFov's note) without hexproof or
// shroud. Never the responder's own permanents (projections): destroying our own is never offered (the Enchanted
// Evening provider's rule for the own-turn cast). `fold_spared` (every SEARCH caller; false for a human responder, who
// is offered every legal target): CY2's spared-target fold (DestroyTargetSpared, SpellEffects.h) -- a target the
// destroy leaves in place (indestructible) is dropped, since every set holding it duplicates the set without it
// (pass, or the other class alone), unless being targeted is itself observable (a Phantasmal Image copy, ward).
std::vector<std::vector<int>> FovTargetClasses(const GameState& s, bool every_permanent_enchantment,
                                               const std::vector<int>& attackers, bool fold_spared);
// The DEFAULT forecast length: the responder's turns played after the active side's current one (the active side's
// turn between them is played too). The duel reads SideConfig::fov_turns (manifest "fov_window_turns"); the default is
// SearchPitch's horizon (kPitchTurns). The searched pitch keeps its own horizon whatever the window's length.
constexpr int kFovTurnsDefault = 2;
// FINITE-BUDGET PRICE of the pair candidates (a budget re-pricing, never a refusal at unlimited budget): with
// `unlimited` every pair is scored; otherwise pass and every single are scored first and a pair is admitted only when
// both its classes are among the kFovPairTop best singles (ties: canonical order). The precedent is SearchWaveBlocks'
// kWaveSubsetCap.
constexpr int kFovPairTop = 4;
// The number of candidates SearchFovTargets may score for `classes` (pass, the singles, the pairs it admits).
int FovCandidateBound(const std::vector<std::vector<int>>& classes, int max_targets, bool unlimited);
struct FovSearchResult
{
    std::vector<std::vector<int>> cands;   // [0] = pass, then pairs, then singles (card numbers)
    int best = 0;                          // index into cands
    int scored = 0;                        // candidates scored
    int folded = 0;                        // of those, scored by the identity fold (SearchFovTargets) without a forecast
    int demoted = 0;                       // race_ties: the cast that beat pass only below the race keys (0 = none)
    FovScore best_score;
    FovScore pass_score;
    int majority_dropped = 0;              // FovMajorityGate: casts the gate kept out of the pick (0 = none / gate off)
};
// MTG_DUEL_FOV_VIAL0_MAJORITY (DEFAULT OFF; idea-quality, set11 FIX-QUEUE #18 option (c), a USER question). The window's
// pick SUMS each key over its K determinisations, so one determinisation reaching a better leaf tier can outweigh seven
// that are equal or worse (S11__Merfolk__EE__01 r3 end step: pass 8/0/8/9 vs cast 8/0/9/2 -- one world moved the tier
// sum 8 -> 9 -- and Enchanted Evening pitch-cast Force of Vigor, two cards, at a 0-counter Aether Vial). THE GATE: a
// candidate the gate `needs` (in the duel: a PITCHED Force whose targets hold a 0-counter Aether Vial) may be picked only
// when it is at least as good as pass in a STRICT MAJORITY of the K determinisations (FovMajorityAllows; "at least as
// good" = not below pass on the window's own comparison: the race keys under race ties, the full order otherwise). A
// candidate that fails keeps its score and is simply not eligible; the pick falls to the next eligible candidate, pass
// always among them. It changes no score, no admission and no other candidate; at K = 1 it is inert (the best cast is
// already at least as good as pass in its one determinisation). A DECISION-RULE change (an aggregate), so DEFAULT OFF.
// Scoped, not a parameter: DuelRunner's three Force windows install it around their search (cycle, declare attackers,
// end step); SearchFovTargets applies it only when its `s` is the state the scope names (a nested window inside a
// forecast never reads it).
struct FovMajorityGate
{
    const GameState* state = nullptr;
    std::function<bool(const std::vector<int>& targets)> needs;
};
// The gate installed on this thread (null = none).
const FovMajorityGate* FovMajorityGateActive();
class ScopedFovMajorityGate
{
public:
    // `on` false installs nothing (the scope is then a no-op).
    ScopedFovMajorityGate(const GameState& s, bool on, std::function<bool(const std::vector<int>&)> needs);
    ~ScopedFovMajorityGate();
    ScopedFovMajorityGate(const ScopedFovMajorityGate&) = delete;
    ScopedFovMajorityGate& operator=(const ScopedFovMajorityGate&) = delete;
private:
    FovMajorityGate gate_;
    const FovMajorityGate* saved_ = nullptr;
    bool on_ = false;
};
// The determinisations in which `cand` is at least as good as `pass` (same index = same determinisation).
int FovDetsAtLeastPass(const std::vector<FovScore>& cand, const std::vector<FovScore>& pass, bool race_ties);
// A strict majority of the K determinisations (2 x count > K); an empty or mismatched list is not allowed.
bool FovMajorityAllows(const std::vector<FovScore>& cand, const std::vector<FovScore>& pass, bool race_ties);
// `targets` holds an Aether Vial (by name) with no charge counters on `s`'s battlefield.
bool FovTargetsHoldZeroCounterVial(const GameState& s, const std::vector<int>& targets);
// MTG_DUEL_FOV_VIAL0_MAJORITY (EnvOn, DEFAULT OFF).
bool DuelFovVial0MajorityOn();
// A Wave activation inside the FoV combat candidate, to apply on the responder's forecast copy.
struct FovWaveUse { int wave = 0; Card proj; bool token = false; };
// The shared window search. `cont(probe, i)` runs the window's continuation on candidate i's probe (targets already
// destroyed) and returns the resume point; the probe's hidden zones are then determinised with `seed` and `score`d.
// IDENTITY FOLD (sound): `score` must be a deterministic function of (probe, resume, cast); a candidate whose probe
// equals an earlier candidate's (boardid::BoardsEqual, the complete state equality) with the same resume point and
// the same cast flag takes that candidate's score without being scored again (FovSearchResult::folded).
// RACE TIES (`race_ties`; duel-fov-audit.md section 8): every cast spends the Force and (pitched) a second card that
// pass keeps, and the score's keys below the race (FovScore::RaceLess) do not price held cards. So a cast beats pass
// only when it improves the race keys; a cast equal to pass on them is a TIE, and ties keep the earlier candidate,
// pass. Among the casts (the same cards spent) the full order still decides. Off: the full order against pass too.
// K DETERMINISATIONS (`k_dets`, manifest "fov_window_k"; duel-fov-audit.md section 10): every candidate, pass included,
// is scored k_dets times, determinisation d with FovDetSeed(seed, d) for the active side's hidden zones (and `cont` /
// the scorer's own draws with their FovDetSeed of d): the same K seeds for every candidate. Its score is the per-key
// sum (FovScore::Add); the identity fold is per determinisation. k_dets 1 = the single determinisation, byte for byte.
// Never reads the real hidden order: each determinisation reshuffles the hidden cards. Removes no candidate.
FovSearchResult SearchFovTargets(const GameState& s, const std::vector<std::vector<int>>& classes, int max_targets,
                                 bool unlimited, std::uint64_t seed,
                                 const std::function<int(GameState& probe, std::size_t cand, int det)>& cont,
                                 const FovScorer& score, bool race_ties = false, int k_dets = 1);
// The cycle window with a scorer (SearchFov = this with FovLeafScore).
// The cycle of `cycled` resolving in a probe (SearchFovCycle's continuation, determinisation `det` of its `seed`): the
// replacer's walk when the replacer is still there, else the plain draw. Shared with the WP10d counter step.
void FovCycleResolve(GameState& probe, const CardDefinition& cycled, std::uint64_t seed, int det);
FovSearchResult SearchFovCycle(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                               bool every_permanent_enchantment, bool unlimited, const FovScorer& score,
                               bool race_ties = false, int k_dets = 1);
// The declare-attackers window: Force of Vigor searched JOINTLY with the Parallax Wave + blocks decision. For each
// candidate target set T the attackers are rebuilt, the responder's existing combat decision is searched on that
// board (SearchWaveBlocks with counters and searched blocks, else SearchBlocks; RulePlan / no blocks for those
// modes) and the combat resolved with it; the forecast then scores the result. Returns T (empty = pass); the caller
// re-runs the existing Wave / block decision on the real board after T, so a pass is the old window byte for byte.
FovSearchResult SearchFovCombat(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                                int wave_left, Blocks mode, bool unlimited, const BlockPrune* prune,
                                bool every_permanent_enchantment, std::uint64_t seed, const FovScorer& score,
                                bool race_ties = false, int k_dets = 1,
                                const std::vector<std::pair<int, int>>* wave_payers = nullptr,
                                const std::function<void(std::vector<FovWaveUse>)>& wave_used = {});
// The resume point of the active side's turn after a window at the current step (the cycle window: re-enter the
// current main phase; a combat: main 2; the end step: cleanup). GameEngine::ResumeAt as int.
int FovResumeAfter(const GameState& s);

// ---- GENERALISED RESPONSE WINDOWS (WP10a; duel-audit-round2.md WP10, round-1 gap E2) --------------------------------
// The rest of a combat on a probe, after a window at the declare-attackers step: the attackers `nums` (card numbers,
// declared_n of them declared) re-found, the responder's existing combat decision taken on that board (the joint Wave +
// blocks search with `wave_left` counters and `wave_payers`, else SearchBlocks, RulePlan or none by `mode`) and the
// combat damage resolved with it. The Wave exiles it made are reported to `wave_used` (SearchFovCombat's continuation,
// shared). Returns the resume point (main 2).
int ResolveRestOfCombat(GameState& probe, const std::vector<int>& nums, int declared_n, int exalted_bonus, int wave_left,
                        Blocks mode, bool unlimited, const BlockPrune* prune,
                        const std::vector<std::pair<int, int>>* wave_payers,
                        const std::function<void(std::vector<FovWaveUse>)>& wave_used);
// The rest of a combat on a probe, after a window at the declare-blockers step: the DECLARED blocks `rows` (per attacker
// of `nums`, its blockers' card numbers) forced as already made (ctrlblock::ForceDeclaredPlan: a blocker that left stays
// declared, rampage does not fire again), the attackers re-found, combat damage resolved. Returns the resume point.
int ResolveDeclaredCombat(GameState& probe, const std::vector<int>& nums, int declared_n, int exalted_bonus,
                          const std::vector<std::vector<int>>& rows);
// A response decision's result (W3-R45 / R5: SearchResponse is deleted; the exchange's drivers still report in this
// shape). y = the responder's choice (0 pass, else its option y-1); x = the active side's answer to it (0 pass, else its
// candidate x-1 at its node); scored = the leaves scored (each K times).
struct RespSearchResult
{
    int y = 0;           // the responder's choice: 0 pass, else its option y-1
    int x = 0;           // the active side's answer to it: 0 pass, else its counter-option x-1
    int scored = 0;      // leaves scored (each K times)
    int demoted = 0;     // race_ties: the option that beat pass only below the race keys (0 = none)
    int untap_tie = 0;   // s12fix-levers #42 (log only): the untap-restored option taken over a tied pass (0 = none)
    FovScore best_score; // the responder's answered score of its choice
    FovScore pass_score;
    // LOG ONLY (set8 review G3 seq 29): the best NON-pass candidate's score, so a window that passes shows what it
    // passed over. Without it a pass logs "keys P->P" (best_score IS pass_score), which reads as "the option scored
    // exactly equal to pass". has_alt = false when the decider had no candidate but pass.
    FovScore alt_score;
    bool has_alt = false;
};

// ---- DEVELOPMENT FORECAST (spec 2.4; manifest "develop", DEFAULT OFF: an opponent model, like "race") ------------
// The opponent's own play for its next few turns, on ONE seeded determinisation of its hidden zones (public
// information only), against our board as it stands: what its public board looks like at each of its combats (pumps
// included) and at each turn's end, and the non-combat damage it dealt us. Inside our race lookahead, its notional
// turn k then adds what it developed (new permanents, changed characteristics) and that damage to the projection.
// W3-HOLD H1 (docs/design/duel-hold-vs-deploy.md 4.1): ONE SPELL the forecast side cast on a forecast turn, recorded at
// the point it was about to resolve (GameEngine::ResolveStack's AfterCast point, duelhook::t_fc_cast_record), so our
// lookahead can react to it (H3: a counter strikes it). Public information only: the card was cast, so its face is
// known. Its two EFFECTS the lookahead represents are attributed by interval: everything between this record and the
// next MARK (the next cast, the turn's combat damage, the end of the turn) belongs to this spell --
//   produced -- the projection numbers of the NONLAND permanents that entered the forecast side's battlefield in that
//               interval (the spell itself, its tokens, what it put);
//   burn     -- the life WE lost in that interval, combat damage excluded (negative = we gained).
// A spell with neither is MODEL-INERT: the lookahead does not represent what it did (removal of our permanents, discard,
// its own card draw), so a counter of it changes nothing the model sees (H3 folds such a counter into pass unless the
// counter has a rider of its own, e.g. Remand's and Dismiss's draw). Approximation, stated: a permanent or a life change
// from another source inside the interval (a trigger of something already there) is credited to the spell.
// HOLD-TIE FIX (2026-12-26, X-3b game 1 Cyclone__EE__00; USER-endorsed direction "the opponent's notional turn applies its
// known answers to our permanents"): ONE OF OUR PERMANENTS THE FORECAST SIDE REMOVED on a forecast turn. The forecast is
// the forecast side's own engine playing its turns against our board (our permanents are projections there), so when it
// destroyed, exiled, bounced, tucked or sacrificed one of them, that is the answer the opponent model says it uses.
// Before this nothing the forecast did to OUR side reached the lookahead (duel-hold-vs-deploy.md 1.1: "removal, discard,
// counters and steal are absent"), so holding an engine action to the opponent's end step (W3-HOLD) scored as risk free:
// Cyclone passed with Unpredictable Cyclone live and Curator in hand "to cycle at the end step", and Enchanted Evening's
// Opalescence + Parallax Wave exiled the Cyclone on its turn. Recorded by the cast recorder with the real channel's own
// classification (Diff: the leave cause, the destination, a link to an exile-until-leaves source), and applied by the
// lookahead hook with the real channel's own appliers (ApplyForecastHit), in the forecast's order (before its combat /
// after it), skipping the hits of a spell our reaction countered. Combat deaths are NOT hits: the lookahead resolves the
// forecast side's attack itself. A card of ours its exile-until-leaves source gave back later in the forecast (a Parallax
// Wave that faded) is a Return hit, so a temporary exile stays temporary. Not carried (stated): a control change
// (Steal), a token gift (Terastodon's Elephants for us), tapping, counters, a land made an Island, discard.
struct ForecastHit
{
    MsgKind kind = MsgKind::Destroy;   // Destroy, Exile, Bounce, Tuck, Sacrifice, Dies (the leave cause, as Diff names
                                       // it) or Return (our linked card came back)
    int number = 0;                    // OUR card number (the owner's numbering)
    int amount = 0;                    // Tuck: its position from the top of our library
    int link = 0;                      // Exile: the exiler's source (the forecast side's own number) it is exiled until
                                       // it leaves (LinkOwnerExile); 0 = for good
    bool after_combat = false;         // happened after the turn's combat damage (false: before it, or no combat)
};
struct ForecastEvent
{
    int seq = 0;                    // its order among the turn's events (0, 1, ...)
    bool after_combat = false;      // cast after the turn's combat damage (false: before it, or a turn without combat)
    Card card;                      // its public face; m_number = its projection number (kProjBase + its owner's number)
    int mv = 0;                     // its mana value, X included
    int x_value = 0;                // its chosen X (0 = none)
    bool counterable = true;        // false: "can't be countered" (CardParams::cant_be_countered)
    std::vector<int> produced;      // projection numbers (above)
    int burn = 0;                   // (above)
    // W3-HOLD H5: in a COUNTER COUNTERFACTUAL (ForecastCounterAlts below) the spell the replay countered: 1 + its
    // destination (MoveCounteredSpell's: 0 graveyard, 1 hand, 2 library top). 0 = it resolved (every main forecast).
    int countered = 0;
    // S10FIX MERFOLK (PackStrike's tax): in a replay, the strike named this spell with a tax the forecast side paid
    // (StrikeTaxPaid), so it RESOLVED (countered stays 0). The reaction walk then reads the counter as doing nothing.
    bool tax_paid = false;
    // HOLD-TIE FIX (ForecastHit above): our permanents that left the battlefield in this spell's interval. A spell with
    // hits is not model-inert (a counter of it keeps them).
    std::vector<ForecastHit> hits;
};
struct ForecastTurn
{
    bool had_combat = false;
    PublicView combat;              // its board as its combat damage was dealt (until-end-of-turn pumps included)
    std::vector<int> attackers;     // the projection numbers that attacked
    PublicView end;                 // its board at the end of its turn
    int burn = 0;                   // life we lost during its turn, combat damage excluded
    // W3-HOLD H1: its spells, in cast order (above), and the part of the raw life loss no spell's interval holds (its
    // upkeep, before its first cast; after its combat until its next cast). Unless `burn` was clamped at 0 (a turn in
    // which we gained more than we lost), burn == burn_other + the sum of events[i].burn. Nothing read these before H2;
    // with every reaction a pass (H2/H3) the lookahead still reads `burn` alone, so the forecast's lump is unchanged.
    std::vector<ForecastEvent> events;
    int burn_other = 0;
    // HOLD-TIE FIX: our permanents that left in no spell's interval (an activated ability before its first cast: a
    // Parallax Wave activation, an upkeep trigger; after its combat until its next cast), in order.
    std::vector<ForecastHit> hits_other;
    // NON-DAMAGE LOSS (duel forecast fix, 2026-12-27; MTG_DUEL_FC_ALT_LOSS, DEFAULT ON): we LOST during this turn by
    // something neither `burn` nor the combat carries -- a deck-out (an Ulamog's attack exiling our library, a mill
    // spell, our next draw from an emptied library) or an alternate win (won_by_effect). The lookahead treats the turn
    // as killing us, unless one of our reactions struck a spell of the turn (then the loss is not assumed).
    bool opp_alt_loss = false;
    // EXTRA TURNS IN THE SAME ROUND (duel forecast fix, 2026-12-27; MTG_DUEL_FC_EXTRA_TURNS, DEFAULT ON): the turns the
    // forecast side took right after this one, before our next turn (Emrakul, the Aeons Torn's cast trigger), each a
    // full turn of its own (untap, its spells, its combat, its end). The lookahead reads them, in order, in the SAME
    // notional opponent turn as this one: the forecast is indexed by ROUND (our turn T is followed by its turn
    // T - base + 1), so an extra turn kept as the next entry was read one round late (and pushed every later turn one
    // round back). Never nested: an extra turn's own extra turns are appended here. Not reacted to by our reaction axis
    // (W3-HOLD: their spells carry no events for a counter; a stated approximation) and not counterfactual-replayed by H5.
    std::vector<ForecastTurn> extra;
    // READ-SIDE FIDELITY AUDIT (duel/FcFidelity.h; MTG_DUEL_FC_FID, DEFAULT OFF, print only): the forecast game's own
    // combat damage to us this turn (its rule blocks; CaptureHook's figure, which `burn` excludes), and -- recorded only
    // with the audit on -- our card numbers of our untapped creatures at its first combat. Nothing in play reads either.
    int combat_dmg = 0;
    std::vector<int> fid_blockers;
    bool fid_rule = false;   // its combat was blocked by the rule (GameState::ctrl_block != 0), else unblocked
};
// HOLD-TIE FIX: the cast recorder's baseline on the FORECAST side's state `s` (player 0 = the forecast side): our
// permanents there (player 1's projections: number, tapped) and our cards its sources hold in linked exile (number,
// source) -- exactly the Given fields Diff reads for them.
struct ForecastBase
{
    std::vector<std::pair<int, bool>> perms;
    std::vector<std::pair<int, int>> linked;
};
ForecastBase ForecastBaseOf(const GameState& s);
// ...and what happened to them since `base`: the real channel's Diff, keeping only the hits (ForecastHit).
std::vector<ForecastHit> ForecastHitsSince(const GameState& s, const ForecastBase& base, bool after_combat);
// HOLD-TIE FIX: apply one forecast hit to OUR state `s` (player 0 = us, the active player of the lookahead state) with
// the real channel's appliers (Apply's Destroy / Exile / Bounce / Sacrifice / Dies / Tuck / Return cases: our leave and
// enter triggers fire, an exile-until-leaves is linked to the source's projection). Returns 1 if it changed our state
// (0: the permanent or card is not there).
int ApplyForecastHit(GameState& s, const ForecastHit& h);
// " hit=<n>" for a forecast turn with hits (empty without): the [duel-dev] log.
std::string ForecastHitsLog(const ForecastTurn& ft);
// COUNTERFACTUAL FORECASTS (tenth duel agent, 2026-12-05; the forecast-harm root cause, results section 10). The
// forecast is made before our turn, so without these its burn and its development are FIXED whatever our turn
// removes: a line that exiles Tainted Remedy still takes the Remedy-flipped life loss, a line that exiles Defense of
// the Heart still meets the two creatures it fetches. Removing an engine piece was worth nothing to the lookahead,
// removing a creature at least its attack, so the forecast moved our removal from engines to creatures (antilife,
// creature giving). `alt` holds, for each NONCREATURE NONLAND permanent on the opponent's starting board, the same
// forecast (same determinisation, same engine) played without it; a lookahead line in which that permanent is gone
// reads its alternative from then on. Creatures get alternatives only when the forecast burns us (a creature can be
// the burn engine: Suture Priest); otherwise their own attacks already leave with them (DevelopTo) and there are many
// of them (cost). Tokens never. Several removed in one line: the first in board order (a known approximation).
// LAZY (duel perf agent, 2026-12-05; MTG_DUEL_ALT_LAZY, DEFAULT ON, =0 computes every alternative up front): an
// alternative is played the FIRST time a lookahead line reads it (its permanent gone from that line), never before.
// It is a pure function of the forecast's inputs (Y's state and engine as of the forecast, the shared seed, the
// removed permanent), played on a fresh scratch thread exactly as the eager loop played it, so when it is computed
// cannot change what it returns -- and one never read is never computed. Measured: a side whose deck cannot remove
// the other side's engines (most creature decks against Enchanted Evening) read none of them, yet paid for one
// three-turn game of the forecast side per noncreature permanent per round.
struct ForecastCounterAlts;   // W3-HOLD H5 (below)
// THREAD-SAFE (duel scratch-race forecast follow-up, 2026-12-25): the side's forecast is also installed in the scratch
// copies of the side's engine that play its turns (FovForecast's active-side copy, the own-end-step sweep window's
// playout: ScratchModelScope), so a lazy alternative can be first read on a scratch thread. The build runs exactly once
// (std::call_once), every reader waits for it and then sees the finished turns; a single-threaded reader sees exactly
// what it saw before (the first read computes, later reads return the same vector). Copies of an alternative share its
// lazy state, so a copy made before the first read never plays the game a second time.
struct ForecastAlt
{
    struct Lazy
    {
        std::once_flag once;
        std::function<std::vector<ForecastTurn>()> make;
        // FCOST R1 (logs/duel/forecast-cost.md; MTG_FCAST_CF_CHARGE): the metered maker MakeForecast installs instead of
        // `make` -- the same game, which also reports its game units (PlayForecast's stats[2]) into `units`, the price a
        // reading decision pays under R1. Exactly one of make / make_u is set.
        std::function<std::vector<ForecastTurn>(long long* units)> make_u;
        std::vector<ForecastTurn> turns;
        long long units = 0;   // the game's units (0: unmetered -- a unit test's maker, or not yet played)
        std::atomic<bool> done{ false };
    };
    int num = 0;                    // the projection number of the removed permanent
    std::vector<ForecastTurn> turns;   // the forecast without `num` when computed up front (lazy == null)
    std::shared_ptr<Lazy> lazy;        // non-null: computed by lazy->make on the first Turns() call, from any thread
    // Turns(): the forecast without `num`.
    const std::vector<ForecastTurn>& Turns() const
    {
        if (!lazy) { return turns; }
        Lazy& l = *lazy;
        std::call_once(l.once, [&l]
        {
            if (l.make_u) { l.turns = l.make_u(&l.units); }
            else { l.turns = l.make(); }
            l.make = nullptr;
            l.make_u = nullptr;
            l.done.store(true, std::memory_order_release);
        });
        return l.turns;
    }
    bool Ready() const { return !lazy || lazy->done.load(std::memory_order_acquire); }
    // FCOST R1: the game units of the alternative's game, valid after Turns() (0 when unmetered or computed up front:
    // MTG_DUEL_ALT_LAZY=0 meters nothing, so R1 charges nothing on that legacy route).
    long long Units() const { return (lazy && Ready()) ? lazy->units : 0; }
    // FCOST R1: the identity of the alternative's one game (shared by every copy), the key of R1's once-per-decision
    // charge. Null for an alternative computed up front.
    const void* GameId() const { return lazy.get(); }
    // A lazy alternative of `num`, played by `make` on its first read.
    static ForecastAlt MakeLazy(int num, std::function<std::vector<ForecastTurn>()> make)
    {
        ForecastAlt fa;
        fa.num = num;
        fa.lazy = std::make_shared<Lazy>();
        fa.lazy->make = std::move(make);
        return fa;
    }
    // ...and the metered form (FCOST R1): `make` also writes the game's units.
    static ForecastAlt MakeLazyMetered(int num, std::function<std::vector<ForecastTurn>(long long* units)> make)
    {
        ForecastAlt fa;
        fa.num = num;
        fa.lazy = std::make_shared<Lazy>();
        fa.lazy->make_u = std::move(make);
        return fa;
    }
    std::shared_ptr<const ForecastCounterAlts> ctr;   // W3-HOLD H5: this alternative's counter counterfactuals (below)
};
// W3-HOLD H5 (docs/design/duel-hold-vs-deploy.md 4.8 "Development forecast", stage H5): COUNTER COUNTERFACTUALS. When
// our lookahead's reaction axis counters a forecast spell with a counter that RETURNS it -- Remand / Sink into Stupor
// (to its owner's hand), Memory Lapse (onto its library top) -- the rest of the line no longer reads the forecast in
// which the spell resolved, nor one in which it is struck for good (the H3 model, which over-valued them by the struck
// permanent's every later turn), but the forecast REPLAYED with that spell countered to that zone: the same game of the
// forecast side (same determinisation, same engine copy, same seed: common random numbers, so turns before the strike
// and its turn up to the countered spell are identical), whose engine then plays on with the spell back in hand (or on
// top) and its mana spent -- recasting it, or something else, as its own search decides. A chain of strikes (a Remand on
// two turns) is one replay with every strike applied. Each replay is LAZY (computed the first time a lookahead line
// reads it) and MEMOISED per chain, a pure function of the forecast's inputs and the chain (as ForecastAlt). A strike
// code is PackStrike(forecast turn k >= 1, the event's seq in that turn, destination 1 or 2).
// S10FIX MERFOLK (logs/duel/s10fix-merfolk.md item 1; MTG_DUEL_HOLD_GY_REPLAY, DEFAULT ON): a GRAVEYARD counter
// (destination 0: Counterspell, Vodalian Hexcatcher) replays too, and a TAX counter ("unless its controller pays {N}")
// carries N (`tax`, 0..15): the replay's recorder lets the spell resolve when the forecast side CAN pay N at that point
// (StrikeTaxPaid; ForecastEvent::tax_paid), so a ritual's or a mana creature's mana is seen. A code with tax 0 is the
// pre-fix code bit for bit (k < 64 always: k <= the forecast horizon).
inline int PackStrike(int k, int seq, int dest, int tax = 0)
{
    return ((tax < 0 ? 0 : tax > 15 ? 15 : tax) << 26) | (k << 20) | (seq << 2) | (dest & 3);
}
inline int StrikeTurn(int code) { return (code >> 20) & 0x3F; }
inline int StrikeSeq(int code) { return (code >> 2) & 0x3FFFF; }
inline int StrikeDest(int code) { return code & 3; }
inline int StrikeTax(int code) { return (code >> 26) & 0xF; }
// S10FIX MERFOLK: the replay recorder's tax test -- the forecast side (the ACTIVE player of `s`, its spell's own cost
// already paid) can still pay the strike's tax from its untapped sources and floating mana (AvailableManaPool: the
// same test the own-turn search's Hexcatcher prediction uses, TurnSolver.cpp `hex_countered`). False for tax 0.
bool StrikeTaxPaid(const GameState& s, int code);
struct ForecastCounterAlts
{
    // One replay: its turns and the game units it took (the forecast game's whole meter, gamework::Used(): what a
    // replay played from the forecast's start costs, whichever route computed it -- MTG_DUEL_CTR_RESUME below).
    struct Made
    {
        std::vector<ForecastTurn> turns;
        long long units = 0;
    };
    // The forecast replayed with every strike of `chain` applied (computed by `make` on the first call per chain).
    // `units` (optional) receives the replay's game units (MTG_DUEL_CTR_REPLAY_CHARGE: the reader's price).
    const std::vector<ForecastTurn>& Turns(const std::vector<int>& chain, long long* units = nullptr) const
    {
        std::lock_guard<std::mutex> lk(mu);
        auto it = done.find(chain);
        if (it == done.end())
        {
            it = done.emplace(chain, make(chain)).first;
            ++computed;
        }
        if (units != nullptr) { *units = it->second.units; }
        return it->second.turns;
    }
    std::function<Made(const std::vector<int>& chain)> make;
    mutable std::mutex mu;
    mutable std::map<std::vector<int>, Made> done;   // node-stable: references stay valid
    mutable long long computed = 0;                  // instrumentation: replays played
};
// W3-LDF: LAND COUNTERFACTUALS (docs/design/control-decks-integration-plan.md section 6, "LD-F"; the model fix every
// land-destruction card's duel value waits on). ForecastAlt holds no LAND: a lookahead line that destroyed, exiled,
// bounced or tucked one of the forecast side's lands still met the development that land paid for in the forecast, so
// land destruction (Stone Rain, Strip Mine, Wasteland, Ruination, Jokulhaups, Ajani Vengeant's -7, Deus of Calamity's
// trigger; Terastodon or Ulamog on a land; Force of Vigor / Oblivion Ring on a land under Enchanted Evening) was worth
// nothing to the lookahead while it cost us the card, the mana, or our own land -- "we lost a land".
// With at least one of the forecast side's starting-board LANDS gone from the line's state, the line reads the forecast
// played WITHOUT EVERY ELIGIBLE PERMANENT THE LINE REMOVED -- its lands and the permanents ForecastAlt covers (noncreature
// nonland; creatures when the forecast burns us) -- each put where the line put it (graveyard, hand, exile, library
// position; a token ceases to exist). The same model as ForecastAlt (the same frozen inputs, determinisation seed and
// engine copy), keyed by the removed SET, so ForecastAlt's "several removed: the least-burning one" approximation does
// not apply to it (a land destroy-all removes many). Played on the first read of each distinct set (there is no finite
// set to compute up front, so it is lazy whatever MTG_DUEL_ALT_LAZY says) and cached for the round. A line that
// removed no land of theirs reads exactly what it read before (ForecastAlt or the forecast): a duel in which no land of
// the forecast side ever leaves the battlefield inside a lookahead is unchanged.
// NAMED GAP LDF-X-STATIC (not wired here): OUR permanents that change how the forecast side develops -- Thalia and The
// Gitrog Monster's "creatures and nonbasic lands your opponents control enter tapped" (its static is itself a W1-4
// deferral), Harbinger of the Seas' "nonbasic lands are Islands" (P1a), Spreading Seas on one of its lands (Merfolk,
// already live) -- are seen by the forecast only when they were on our board when it was made (Project puts them into
// the forecast side's state). One entering during the line is missed until the next round's forecast. The fix has the
// same shape as this one (a set key of our permanents added since the forecast, the forecast re-played with them
// projected), but it needs the forecasting side's decklist at MakeForecast (to keep the hook's scan off every duel
// without such a card) and both routes' export of it.
struct ForecastRemoval
{
    int num = 0;            // the projection number (kProjBase + the owner's number) of the removed permanent
    // where the line put it: 0 graveyard (a token: gone), 1 hand, 2 exile, 3 library. DUEL HIDDEN HAND (H3) hand
    // entries, applied AFTER the forecast's determinisation (ApplyForecastHandEdits): 4 a hidden card the line discarded
    // (to the graveyard), 5 one it exiled, 6 a card in the line's opponent hand the forecast did not deal (a revealed real
    // card: pulled from the library into the hand), 7 a dealt card no longer in the line's hand (back to the library).
    // S9FIX CYCGAP (Gap B, docs/design/duel-own-turn-search-gaps-eot-and-added-permanents.md; MTG_DUEL_FC_ADD_CF): 8 one
    // of OUR permanents the line ADDED since the forecast (absent from Forecast::start_ours), projected into the forecast
    // side's state as Snapshot projects it (`add`) at the start of forecast round `at` (1 = before its first turn). `num`
    // is then OUR projection number there (kProjBase + our number), and `pos` packs `at` and a hash of the projection
    // (FcAddKey), so the set key fixes the projection exactly and the game stays a pure function of its key.
    std::uint8_t dest = 0;
    int pos = 0;            // dest 3: its position from the top of the line's projected library (0 = top)
    int at = 0;                              // dest 8: the forecast round it enters at (1-based)
    std::shared_ptr<const Permanent> add;    // dest 8: the projection (set only on the maker's copy; never in the key)
};
// THREAD-SAFE (W3-LDF review): a side's forecast is also read from scratch threads (the duel scratch-race forecast
// follow-up installs it in FovForecast's active-side copy and the own-end-step sweep playout), so the set-keyed cache is
// guarded: the map under `mu`, each entry built exactly once (std::call_once) outside the lock, every reader of the
// same set waiting for that one build. A single-threaded reader sees exactly what an unguarded cache would give.
struct ForecastRemovalAlt
{
    struct Entry
    {
        std::once_flag once;
        std::vector<ForecastTurn> turns;
        long long units = 0;   // FCOST R1: the game's units (0 when the maker is unmetered)
        // IDEA-REUSE COPY FOLD (MTG_DUEL_CF_COPY_FOLD; CfCopyCanonicalize below): the reads of THIS (canonical) game by
        // sets that equal it up to a renaming of interchangeable copies of our additions. Keyed by the renaming
        // (canonical raw number -> the line's raw number); the value is the game's output with our card numbers renamed
        // back (or, under MTG_DUEL_CF_COPY_FOLD_VERIFY, the line's own set game). Never erased while the forecast lives.
        struct Renamed
        {
            std::shared_ptr<const std::vector<ForecastTurn>> turns;
            long long units = 0;   // the units a read reports (the canonical game's; VERIFY: the line's own game's)
        };
        std::mutex rmu;
        std::map<std::vector<std::pair<int, int>>, Renamed> renamed;
    };
    // make(removed): the forecast played without `removed`. A unit test may set its own.
    std::function<std::vector<ForecastTurn>(const std::vector<ForecastRemoval>&)> make;
    // FCOST R1: the metered maker MakeForecast sets (used instead of `make` when set): the same game, which also writes
    // its game units.
    std::function<std::vector<ForecastTurn>(const std::vector<ForecastRemoval>&, long long* units)> make_u;
    // S9SLOW-CYC ZONE FOLD (MTG_DUEL_CF_ZONE_FOLD, DEFAULT ON; logs/duel/s9slow-cyc.md item 1): true when the forecast
    // side's model cannot tell a card of its own in its GRAVEYARD from the same card in EXILE, so RemovalCounterfactual
    // keys (and plays) an exile removal as the graveyard one. Set by MakeForecast's FillForecast from the frozen state:
    // the side's deck reads no graveyard (deck_gy_readers == 0, the stamp the TT / dominance keys already rest on: with it
    // clear, BuildSimKey keys nothing of player 0's graveyard, and it keys no plain exile at all) and the other side's
    // list reads none of its graveyard (no kZoneGraveyard stamp), and no deck trait moves or casts a card out of a
    // graveyard (ForecastZoneBlind: the graveyard-shuffle trigger, dredge, madness, ...). False (never folds) on a
    // hand-built forecast.
    bool zone_blind = false;
    // Keyed by (num, dest, pos) of every removal, sorted. Entries are never erased (the returned turns stay valid).
    // IDEA-REUSE COPY FOLD (CfCopyCanonicalize): the raw numbers of every card of OURS (the other side's) present anywhere in
    // the forecast's frozen state (battlefield, either player's hand / graveyard / library, exile), sorted. A canonical
    // number is never one of them, so a renamed addition can never collide with a card the forecast state already holds.
    // Set by MakeForecast; `ours_present_set` false (a hand-built forecast) = the fold never applies.
    std::vector<int> ours_present;
    bool ours_present_set = false;
    mutable std::mutex mu;
    mutable std::map<std::vector<std::array<int, 3>>, std::shared_ptr<Entry>> cache;
    mutable std::atomic<long long> made{ 0 };   // instrumentation: distinct sets played
    // addcf-bound (MTG_DUEL_FC_ADD_BLIND; duel::FcAddBlindPremise): the FORECAST SIDE's half of the blind fold, fixed when
    // the forecast is made -- every card its list holds is on the reviewed blind list, its frozen state has no type-static
    // source, and every nonland permanent of ours there is a vanilla projection. False (the default, and a hand-built
    // forecast's) keeps every addition in the set.
    bool add_blind = false;
    mutable std::atomic<long long> add_folded{ 0 };   // instrumentation: additions dropped by the blind fold (reads)
    // int13i-split (MTG_DUEL_FC_ADD_CF_AFFORD; FcAddAffordAdmits): the game units of the forecast's OWN game (the game every
    // counterfactual of it replays with a different set), the price estimate of an addition game a decision has not yet
    // paid for. Set by MakeForecast's FillForecast; 0 (a hand-built forecast) = no estimate, and the admission then
    // never refuses.
    long long base_units = 0;
    mutable std::atomic<long long> add_refused{ 0 };   // instrumentation: addition reads the admission refused
    // S10FIX MERFOLK item 2 (MTG_DUEL_FC_ADD_COUNTED; FcAddCounted): the creature subtypes the forecast side's list COUNTS
    // on BOTH sides of the battlefield (Priest of Titania: "{T}: Add {G} for each Elf on the battlefield",
    // mana_per_creature_count_all), from its open list (FcAddCountedSubtypes). Set by MakeForecast; empty (a hand-built
    // forecast, or a list that counts no opposing creature) keeps creature additions out of the set, as before.
    std::vector<std::string> add_counted;
};
struct ForecastLazy;   // S8FIX LAZYFC (below)
// s12fix-fitr (FIX-QUEUE #29; MTG_DUEL_FC_R_CARRY, below): a forecast game's learned FIT R as plain values (TurnSolver::FitRGet):
// the game key it was learned under, R (units per rollout leaf) and its sample count. n = 0: no FIT decision learned R.
struct FcFitR
{
    std::string key;
    double R = 0.0;
    int n = 0;
    bool Valid() const { return n > 0 && R > 0.0 && !key.empty(); }
};
// S8FIX LAZYFC (logs/duel/s8fix-lazyfc.md; MTG_FCAST_LAZY, DEFAULT ON, =0 plays every main forecast up front as before).
// A Forecast made by MakeForecast is a STUB plus its lazy state: the stub always holds base_turn, horizon, start and the
// dealt hand (det_hand / det_hidden / det_hand_on / det_hand_dealt -- the cheap determinisation, made up front because
// the receiver's hand is aligned to it at the turn's start and the defender-hand model reads it); the forecast GAME and
// everything built from it (turns, alt, start_lands, removal, ctr) is played on the first Body() call, from any thread.
// READ THE GAME'S CONTENT ONLY THROUGH Body(): under the lever the stub's turns / alt / removal / ctr / start_lands are
// empty. A hand-built forecast (unit tests) has no lazy state and Body() is the forecast itself.
struct Forecast
{
    // The forecast's content (turns, alt, start_lands, removal, ctr, and the det_* fields, which equal the stub's):
    // played on the first call when deferred (std::call_once; every reader waits for that one game), else this forecast
    // itself. Marks the forecast as READ (the [duel-turn] fc_read counter) in both modes.
    const Forecast& Body() const;
    // True when the content is there without playing anything (computed up front, or deferred and already played).
    bool Played() const;
    // The content when Played() (no read mark, never plays): the log lines' view. Undefined to call when !Played().
    const Forecast& Content() const;
    std::shared_ptr<ForecastLazy> lazy;   // MakeForecast's (null: a hand-built forecast)
    int base_turn = 0;              // our turn_number during the real turn this forecast was made for
    // FCOST S1 (logs/duel/forecast-cost.md): the number of rounds every game of this forecast was ASKED to play
    // (MakeForecast's `turns`). The main forecast and every counterfactual (ForecastAlt, ForecastRemovalAlt,
    // ForecastCounterAlts) is played by PlayForecast with that same `turns`, one entry per round, so none of them holds
    // more than `horizon` entries, and a lookahead turn k > horizon reads no forecast turn whichever source it selected.
    // -1 = unknown (a hand-built forecast in a unit test): the hook then selects as it always did.
    int horizon = -1;
    std::vector<int> start;         // the projection numbers on the board it was made from
    std::vector<ForecastTurn> turns;
    std::vector<ForecastAlt> alt;   // counterfactuals (above); empty unless "develop_alt" is on
    // W3-LDF (above): the forecast side's NONTOKEN lands on the starting board (projection numbers) and the lazy
    // set-keyed counterfactual. Empty / null unless "develop_alt" is on.
    std::vector<int> start_lands;
    // MANA-CREATURE COUNTERFACTUALS (MTG_DUEL_FC_MANA_CF, DEFAULT ON; logs/duel/s8fix-vote.md item d): the forecast side's
    // NONTOKEN mana creatures (CardTemplate::ManaDork) on the starting board. A lookahead line in which one of them is gone
    // (it chump-blocked our attack, our removal hit it) reads the removal counterfactual exactly as a line that removed a
    // land does: the forecast replayed without everything the line removed. Before this the forecast kept casting what
    // that creature's mana paid for (S8__Stompy__Merfolk__02 seq 45: Merfolk's all-in attack forced Stompy to chump with
    // both mana elves, and the forecast still hard-cast the Craterhoof their mana paid for). Empty unless "develop_alt".
    std::vector<int> start_mana;
    std::shared_ptr<const ForecastRemovalAlt> removal;
    // S9FIX CYCGAP (Gap B; MTG_DUEL_FC_ADD_CF, ForecastRemoval dest 8): the projection numbers of OUR permanents on the
    // board this forecast was made against (the other side's projections in its state), sorted. `start_ours_on` false (a
    // hand-built forecast, or "develop_alt" off): no line reads an addition counterfactual.
    std::vector<int> start_ours;
    bool start_ours_on = false;
    // W3-HOLD H5: the counter counterfactuals of `turns` (above); null unless "develop_alt" is on with lazy alternatives
    // (MTG_DUEL_ALT_LAZY, default on) -- then a returned counter falls back to the H3 struck model.
    std::shared_ptr<const ForecastCounterAlts> ctr;
    // DUEL HIDDEN HAND (logs/duel/duel-hiddenhand.md H2 / H3): the forecast side's hand as this forecast's determinisation
    // dealt it (OWNER numbers; known cards included) and the projection numbers of every card of its hidden pool then
    // (hand + library, sorted). The receiver's hand is aligned to det_hand (AlignOpponentHandToForecast), and a line whose
    // opponent hand differs from it reads the hand counterfactual (RemovalCounterfactual's hand entries, dest 4..7).
    bool det_hand_on = false;
    std::vector<Card> det_hand;
    std::vector<int> det_hidden;
    // v12 (tera-4 follow-up): det_hand holds the dealt hand for the DEFENDER-HAND MODEL (core/DuelHooks.h
    // g_defender_hand, ai/DuelDefenderModel.h ApplyDefenderHandForce) in EVERY main forecast, also when no card of the
    // other side reads this side's hand (det_hand_on false: the hidden-hand readers above stay off and det_hidden empty).
    bool det_hand_dealt = false;
    // s12fix-fitr (MTG_DUEL_FC_R_CARRY / _VERIFY): the FIT R the MAIN game held when it ended (PlayForecast, det_out); read
    // through Content() by the forecaster at the end of its half-turn (FcFitRHarvest). Recorded whatever the lever says.
    FcFitR fit_r;
};
// S8FIX LAZYFC: a MakeForecast forecast's lazy state, shared by every copy of the stub. `deferred` is fixed before the
// forecast is shared (false: the content was computed up front and the stub is the content; only `read` is used).
// `make` fills `body` with exactly what the eager MakeForecast puts in a forecast (it plays the same game from the same
// frozen inputs: Y's state and engine as of the forecast, the shared seed and the sample), on a fresh scratch thread.
struct ForecastLazy
{
    bool deferred = false;
    std::once_flag once;
    std::function<void(Forecast& body)> make;
    Forecast body;
    std::atomic<bool> done{ false };
    std::atomic<bool> read{ false };   // instrumentation: some reader asked for the content (Body())
    long long cpu_us = 0;              // instrumentation: the deferred game's CPU (written inside the once, read after done)
};
inline const Forecast& Forecast::Body() const
{
    if (!lazy) { return *this; }
    ForecastLazy& l = *lazy;
    if (!l.read.load(std::memory_order_relaxed)) { l.read.store(true, std::memory_order_relaxed); }
    if (!l.deferred) { return *this; }
    std::call_once(l.once, [&l]
    {
        l.make(l.body);
        l.make = nullptr;
        l.done.store(true, std::memory_order_release);
    });
    return l.body;
}
inline bool Forecast::Played() const { return !lazy || !lazy->deferred || lazy->done.load(std::memory_order_acquire); }
inline const Forecast& Forecast::Content() const { return (lazy && lazy->deferred) ? lazy->body : *this; }
// W3-LDF: the forecast turns lookahead line `s` (our state; the forecast side is player 1) reads under the land
// counterfactual, or null when the line removed none of the forecast side's starting lands (the caller then reads
// ForecastAlt / the forecast exactly as before).
// `removed_nums` (optional) receives the projection numbers of the removals the read was keyed on.
// `read` (optional, FCOST R1) receives the read game's identity (its cache entry) and game units.
struct CfRead
{
    const void* id = nullptr;
    long long units = 0;
    bool add = false;   // addcf-bound: the read set holds an addition (dest 8) -- MTG_DUEL_FC_ADD_CF_CHARGE's charge
};
bool FcManaCfOn();   // MTG_DUEL_FC_MANA_CF (Forecast::start_mana), DEFAULT ON
const std::vector<ForecastTurn>* RemovalCounterfactual(const GameState& s, const Forecast& fc,
                                                       std::vector<int>* removed_nums = nullptr, CfRead* read = nullptr);
// FCOST R1 (logs/duel/forecast-cost.md R1; MTG_FCAST_CF_CHARGE, DEFAULT OFF until its A/B and the USER's call): a
// removal / land / hand counterfactual game a lookahead line reads INSIDE the forecast horizon is charged to the reading
// decision's budget at its own game units, once per decision and game -- P1's shape for counter replays
// (DuelHold.h ChargeCtrReplay). A RE-PRICE, never a gate: with no finite decision budget (TurnSolver::DecisionBudget()
// is null at an unlimited budget and outside a decision frame) nothing is charged and nothing else happens, so every
// line reads exactly what it reads with the lever off. Returns the units charged (0 = inert / already paid / off).
// addcf-bound (MTG_DUEL_FC_ADD_CF_CHARGE, DEFAULT OFF): `add` (CfRead::add) also charges the read when R1 is off and this
// lever is on -- the same once-per-decision-and-game charge, inert at an unlimited budget (ChargeForecastCfTo).
long long ChargeForecastCf(const void* id, long long units, bool add = false);
// ...its core with the budget and the decision epoch given (the unit test's seam; ChargeForecastCf passes
// TurnSolver::DecisionBudget() / DecisionEpoch()). Ignores the lever.
long long ChargeForecastCfTo(SearchBudget* budget, std::uint64_t epoch, const void* id, long long units);
bool FcastCfChargeOn();     // MTG_FCAST_CF_CHARGE (per job: heurarm FCAST_CF_CHARGE)
// s9slow-cyc item 2 (MTG_FCAST_CPU_PRICE, DEFAULT OFF; per job heurarm FCAST_CPU_PRICE): the units a CHARGED forecast game
// costs the reading decision -- `units` with the lever off, units x MTG_FCAST_CPU_PRICE_MULT (default 16) with it on.
// Used by P1 (DuelHold.cpp ChargeCtrReplay) and R1 (ChargeForecastCf), each after its own unlimited-budget early return.
bool FcastCpuPriceOn();
long long FcastPriceUnits(long long units);
bool FcastSoundFoldsOn();   // MTG_FCAST_SOUND_FOLDS (DEFAULT ON; =0 restores the S1 / S2 / S3 full scans)
// s8fix-eefov item 3 (DuelRunner.cpp MakeForecast): true when the forecast's counterfactual loop treats `p` (a permanent of
// the forecast side) as a creature -- skipped unless the forecast burns us. Under MTG_DUEL_FC_ALT_ANIMATED (DEFAULT ON) only
// a PRINTED creature counts: a noncreature animated by another effect (the other side's Opalescence) keeps its alternative.
bool ForecastAltSkipsAsCreature(const Permanent& p);
// W3-LDF: apply `removed` to the forecast side's OWN state `st` (player 0 = that side): each starting-board permanent
// (found by its owner number) leaves the battlefield for its destination; a token ceases to exist. Pure state edit, no
// triggers (as ForecastAlt's erase: the forecast starts after the removal happened).
void ApplyForecastRemovals(GameState& st, const std::vector<ForecastRemoval>& removed);
// DUEL HIDDEN HAND H3: the hand entries (dest 4..7) of `removed`, applied to the forecast side's state `st` after its
// determinisation. By number, else by name (a sample's copy of the same card). Pure state edit, no triggers.
void ApplyForecastHandEdits(GameState& st, const std::vector<ForecastRemoval>& removed);
// S9FIX CYCGAP (Gap B): THE ADDITION COUNTERFACTUAL. The forecast is played once, before our turn, against the board we
// had then, so a permanent our line adds during the turn being searched (Unpredictable Cyclone) is on no forecast board:
// no forecast turn can remove it (Force of Vigor, Oblivion Ring, Calming Verse, Parallax Wave + Opalescence), and every
// line keeps it through the opponent's turns (set9 S9__Cyclone__EE__01 seq 70-71: cast tapped out into a Calming Verse;
// the Gap D end-step-walk "wins" of S9__EE__Cyclone__01 seq 32-36 and three other games). With an eligible addition on
// the line, RemovalCounterfactual reads the forecast REPLAYED with it projected into the forecast side's state from the
// round it entered (`at`), through the same set-keyed cache as the land / hand counterfactuals, so the forecast side's
// own engine may answer it and its hits (ForecastHit) reach the line. Eligible (FcAddEligible): ours, nontoken, nonland,
// PRINTED noncreature and not an Aura -- the mirror of ForecastAlt's noncreature scope (a creature we add already
// fights the forecast's attackers in the lookahead's own combat; an Aura goes with its host). Stated approximations:
// the round an addition entered is read from Permanent::entered_this_turn at the crossing (true: our turn just played,
// at = k; false: an earlier turn, at = 1 -- exact for k <= 2, the forecast horizon's last round may date a permanent
// added in round 2 to round 1); a line with an addition reads no H5 counter replay (as a land counterfactual).
// A model completeness fix: DEFAULT ON (MTG_DUEL_FC_ADD_CF, heurarm DUEL_FC_ADD_CF; =0 -> the forecast as made).
bool FcAddCfOn();
bool FcAddEligible(const Permanent& p);
// S10FIX MERFOLK item 2 (logs/duel/s10fix-merfolk.md; S10__Stompy__Merfolk__01 seq 20). A MODEL COMPLETENESS FIX of the
// addition counterfactual, DEFAULT ON (MTG_DUEL_FC_ADD_COUNTED; =0 -> creature additions stay out of the set, as before).
// WHAT WAS WRONG: FcAddEligible keeps every CREATURE we add out of the set ("a creature we add already fights the
// forecast's attackers in the lookahead's own combat"). That holds for its combat, not for a card of the forecast side
// that COUNTS creatures on both sides: Merfolk's Phantasmal Image copied Stompy's Fyndhorn Elves, Priest of Titania counts
// every Elf on the battlefield, and the copy was exactly the 8th mana of Stompy's T3 Terastodon, which destroyed both of
// Merfolk's lands -- while Merfolk's own lookahead read Stompy's forecast as made against a board with no Elf of ours (7
// mana: no Terastodon), so the copy looked free. THE FIX: a creature of ours the line added (nontoken, not a projection)
// that has a subtype the forecast side's list counts on both sides (ForecastRemovalAlt::add_counted) is an addition too:
// the line reads the forecast replayed with it projected (the same set-keyed lazy game, the same charges and admission as
// every addition). Scope, stated: the mana_per_creature_count_all family (the only opposing-creature counter on the small
// set's lists); a list without one adds nothing, so every other matchup reads exactly what it read before.
bool FcAddCountedOn();
bool FcAddCounted(const Permanent& p, const std::vector<std::string>& counted);
std::vector<std::string> FcAddCountedSubtypes(const std::vector<Card>* main, const std::vector<Card>* side);
// addcf-bound (logs/duel/addcf-bound.md): THE BLIND FOLD of the addition counterfactual (MTG_DUEL_FC_ADD_BLIND, heurarm
// DUEL_FC_ADD_BLIND, DEFAULT ON -- a sound identity fold; =0 replays every eligible addition, the identity check's
// control arm). An addition is DROPPED from the set when the forecast game provably cannot see it, so the line reads the
// game it would read without it (with nothing else in the set: the plain forecast, exactly the read before Gap B).
// Two halves, both FAIL CLOSED:
//   * the FORECAST SIDE (FcAddBlindPremise, fixed at the forecast): every card of its list (main + sideboard), and every
//     nontoken permanent it controls, is on a reviewed list of cards that can neither target, count, destroy, exile,
//     bounce, tap, sacrifice-force, copy nor take control of an opponent's NONCREATURE NONLAND NON-PLANESWALKER permanent
//     (FcAddBlindCard: today Midrange Burn and Merfolk Turns, each card reviewed in the record); its frozen state holds
//     no type-static source (TypeStaticsOnBattlefield empty, no card carrying a type-statics mark), so nothing there
//     can make an addition a creature; nothing of ours is lent there; and every nonland permanent of ours on its board
//     is a vanilla projection (def_absent: no live twin -- Heliod's devotion would count an addition's pips -- and no
//     cross-side card).
//   * the ADDITION (FcAddInert, per read): its card is duel_add_inert (CardDefinition, a reviewed parameter-key list),
//     its projection (SnapshotPerm) is def_absent, an artifact and / or enchantment only (no creature, planeswalker,
//     battle or land type), not a token, carries no public resource another state reads (fade / charge counters,
//     loyalty, petrification, monstrous, a walker deterrent, a Tezzeret animation, an islandize or Aura link, a chosen
//     player, a copy name), and is not named "Parallax Wave" (the one prefix reader).
//   * and the SET: when any eligible addition of the line keeps a definition there (Opalescence, Enchanted Evening:
//     cross-side type statics that would animate the rest), nothing is dropped.
// Why that is an identity: the projection has no ability in the forecast state, and with the premise nothing there can
// read its characteristics -- no card of the forecast side's names it as a legal target or counts it, no type static
// changes it, and no printed-name reader matches it -- so every decision of the forecast game, and every unit it
// spends, is the same with and without it. (Residual, disclosed: the projection is in the search's state keys, so a
// transposition-table eviction or hash collision could differ; the replay evidence shows identical units turn by turn,
// and the combined build's identity check is the test.) Beyond what the fold removes, it also restores the H5 counter
// replay for a line whose only additions were dropped (a line with an addition reads none), which is what the ideal
// read -- the forecast with an invisible permanent added -- holds.
bool FcAddBlindOn();
bool FcAddCfChargeOn();   // MTG_DUEL_FC_ADD_CF_CHARGE (above; heurarm DUEL_FC_ADD_CF_CHARGE)
// int13i-split: THE AFFORDABILITY ADMISSION of the addition counterfactual (MTG_DUEL_FC_ADD_CF_AFFORD, heurarm
// DUEL_FC_ADD_CF_AFFORD; a RE-PRICE, DEFAULT OFF until its A/B and the USER's call).
// WHY: an addition game is a whole forecast game, played lazily and charged to no budget (FCOST R1 / ADD_CF_CHARGE are
// off by default), one per DISTINCT addition set a lookahead line reaches, and Enchanted Evening's lines add several
// enchantments in many combinations and entry rounds. Unpredictable Cyclone vs Enchanted Evening seed 21 at d1 b5 (the
// "Duel human side over the split" unit test): 91 addition games (6.26M game units, 13k-338k each against a 4,500-unit
// decision budget) beside 5 main forecasts, 1,031 s against 73 s with MTG_DUEL_FC_ADD_CF=0 -- the same game (digests
// equal); the whole test went from passing in int13e to 10+ h. ADD_CF_CHARGE bounds it (280 s) but charges the FIRST read
// whatever it costs, so the decision ends on it (round 1: 18 lookahead calls instead of 2,483).
// WHAT: a read whose set holds an addition is ADMITTED when the reading decision can pay for the game -- it already paid
// for this game in this decision, or its remaining budget covers the price estimate (ForecastRemovalAlt::base_units, the
// forecast's own game, x MTG_FCAST_CPU_PRICE when that lever is on) -- and an admitted read is charged at the game's
// own units (FCOST R1's once-per-decision charge, ChargeForecastCf). A refused read drops the additions from the set, so
// the line reads exactly what it reads with MTG_DUEL_FC_ADD_CF=0 (the removal / hand set's game, else ForecastAlt / the
// forecast), with its H5 counter replay.
// INERT AT AN UNLIMITED BUDGET, by construction: TurnSolver::DecisionBudget() is null there (and outside a decision
// frame), and a null budget always admits and is never charged, so every line reads every addition game it reads with
// the lever off. Below that the lever only decides how a finite budget is spent: raising the budget admits more games,
// and everything is findable at a large budget (CLAUDE.md "A BUDGET MAY RE-PRICE WORK"). Deterministic: the decision's
// search is single-threaded, its budget is in units, and the estimate is a pure function of the forecast's inputs.
bool FcAddAffordOn();
// The admission test (the unit test's seam): `budget` the reading decision's (null = unlimited), `paid` whether this
// decision already paid for this game, `price` the estimate in units (<= 0: none, admit).
bool FcAddAffordAdmits(const SearchBudget* budget, bool paid, long long price);
// s12fix-cf (logs/duel/s12fix-cf.md item 1): THE ADDITION PREFIX RESUME (MTG_DUEL_FC_ADD_RESUME, DEFAULT ON; a SOUND identity,
// live only under MTG_DUEL_CTR_RESUME's per-turn cache scope, which is its one prerequisite and itself a play change that
// is the USER's call). An addition entering at round a >= 2 is inserted at the start of round a (InsertForecastAdditions),
// and the set game is causal (round r is played from the state rounds 1 .. r - 1 left), so rounds 1 .. a - 1 of the game
// of a set S are, byte for byte, those of the game of S without its round-a additions (its PARENT; the main game when
// nothing else is in S). Under the per-turn cache scope every round starts from cold per-game caches, so the state at the
// start of round a -- the game state, the engine copy, the digest logger, the unit meter (FcSnap) -- is all the rest of
// the game depends on, and S's game resumes from its parent's snapshot there instead of replaying a - 1 rounds. Measured
// (S10r__Cyclone__EE__00 round 1, Enchanted Evening's forecasts of Unpredictable Cyclone): 71% of the addition games'
// units are such prefix rounds. It plays no fewer games and no shorter ones: every set still gets exactly its own game.
bool FcAddResumeOn();
// s12fix-budget (FIX-QUEUE #28; MTG_DUEL_FC_CARRY_LEARNED, DEFAULT ON; live only under MTG_DUEL_CTR_RESUME): the forecast's
// per-turn cache scope keeps the hybrid's learned cost model (TurnSolver::HybridLearnedState: the FIT pass's R) across the
// forecast's turns, and each turn snapshot carries it. Without it the scope made every FIT deck (Unpredictable Cyclone, Merfolk,
// Midrange Burn) recalibrate R at the first decision of EVERY forecast turn: a d1 leafless + d1 rollout pass charged to the
// decision (S10r__Cyclone__EE__00 r1: that turn-2 decision 33,938 -> 70,011 units; the measured +28% units per forecast game
// of MTG_DUEL_CTR_RESUME), and a different R, so a different FIT depth and forecast output. Carried, R is what the default
// forecast (no scope) has at each turn: a sound fold of repeated work, and one channel fewer by which the scope moves play.
bool FcCarryLearnedOn();
// s12fix-fullresume (logs/duel/s12fix-fullresume.md; MTG_DUEL_FC_FULL_RESUME, DEFAULT ON): FULL RESUME IDENTITY. A forecast
// game's turn snapshot (FcSnap) also carries the scratch thread's whole per-game state (TurnSolver::SavePerGameState: the
// id-order hints, the all-paths condemnation accumulator, the continuation-length memo, the plan ledger's shadows, the solve /
// m1 / game-line / in-window / rollout-game memos, the learned cost model, the route and refine memos, the work counters and the
// decision epoch), and a resumed game restores it. So MTG_DUEL_CTR_RESUME no longer needs its per-turn cache clear: with both on,
// every forecast game plays exactly as the DEFAULT forecast (warm caches across its turns), and a resumed game is that game,
// byte for byte, from the snapshot on -- reuse of play already computed, nothing cut. MTG_DUEL_CTR_RESUME therefore defaults
// ON when this is on (USER 2027-01-02: "We can enable any reuse that is truly lossless and not redoing playouts we have already
// done is one of those."); =0 here restores the per-turn-clear scope, and MTG_DUEL_CTR_RESUME then defaults OFF as before.
bool FcFullResumeOn();
// s12fix-fitr (FIX-QUEUE #29; MTG_DUEL_FC_R_CARRY, DEFAULT ON since int13k-h: identical decisions, less time, USER 2027-01-02;
// DuelRunner.cpp "THE FIT R CARRY").
// Every development forecast game counted as a new game, so a FIT deck's model (Unpredictable Cyclone, Merfolk, Midrange Burn)
// recalibrated R at the first FIT decision of EVERY forecast game -- main, removal / counter / addition counterfactuals alike --
// 38% of the forecast decisions' overrun (logs/duel/s12fix-budget.md section 1). With the lever the forecaster carries, from one
// half-turn to its next, the R its world-0 main forecast game ended with, and every forecast game of the next half-turn (all K
// main games and every counterfactual built from them) starts with it instead of calibrating. Inside a forecast game the R also
// survives the end-step window's cache clear (ForecastEndStepWindow). Inert at an unlimited budget (the FIT walk needs a finite
// one) and never fewer or shorter forecasts: only the calibration pass goes. MTG_DUEL_FC_R_CARRY_VERIFY (diagnostic): play as
// today, and each forecast game's first FIT decision prints the carried R, its own calibrated R, and the FIT depth each picks.
bool FcRCarryOn();
bool FcRCarryVerifyOn();
// The carry's harvest (the pure part): `fc` is the world-0 main forecast of the half-turn that just ended. Its main game's R
// when that game was played and learned one; otherwise `prev` (a half-turn whose world 0 was never read, or whose model made
// no FIT decision, keeps the older carry). Only world 0, so the value never depends on which other worlds a vote read.
FcFitR FcFitRHarvest(const std::optional<Forecast>& fc, const FcFitR& prev);
// The pure parts (the unit test's seam): a set's cache key (RemovalCounterfactual's: (num, dest, pos) in the set's order),
// the latest entry round of its additions (0: none), and its parent's key (the key without the additions entering at `at`).
std::vector<std::array<int, 3>> FcSetKey(const std::vector<ForecastRemoval>& removed);
int FcAddMaxAt(const std::vector<ForecastRemoval>& removed);
std::vector<std::array<int, 3>> FcAddParentKey(const std::vector<ForecastRemoval>& removed, int at);
// True when `parent` is exactly `child` without its additions entering at `at`: every other entry equal in num / dest / pos /
// at and each addition's projection equal as a whole Permanent (the key holds only a 24-bit hash of it, so the resume checks
// the projections themselves, as the prefetch's claim does).
bool FcAddIsParent(const std::vector<ForecastRemoval>& child, const std::vector<ForecastRemoval>& parent, int at);
// s12fix-cf item 2 (logs/duel/s12fix-cf.md): THE PERMISSIVE ADDITION ALLOWANCE (MTG_DUEL_CF_ALLOW, DEFAULT OFF: a lossy
// re-price, the USER's call after an A/B). Each search (one decision epoch: a world's stage-1 search, a vote cell, a
// completeness round) may read addition-set games worth MTG_DUEL_CF_ALLOW_MULT (default 64) x its decision budget, in game
// units; once a search has read that much, a further addition set it has not read yet is read WITHOUT its additions (the
// read MTG_DUEL_FC_ADD_CF=0 gives: the removal / hand set's game, else ForecastAlt / the forecast) and the cut is FLAGGED:
// one `[cf-allow]` stderr line per search at its first cut (job, turn, units read, allowance, the set) and a count of every
// cut. Deterministic (units, one thread per search, charged on the search's first read of each set whether or not that
// read played the game). Inert at an unlimited budget (TurnSolver::DecisionBudget() null): nothing is cut there, so every
// line stays findable at a large budget, and a larger budget admits proportionally more games. The search's own budget is
// NOT charged: it is never cut short by this lever.
bool CfAllowOn();
// The admission (the unit test's seam): `budget` the reading decision's (null = unlimited: admit), `spent` the addition-set
// units this search has read so far, `mult` the multiplier. Admits while spent < mult x budget->Limit().
bool CfAllowAdmits(const SearchBudget* budget, long long spent, long long mult);
bool FcAddBlindCard(const std::string& name);
// `st0`: the forecast side's frozen state (player 0 = that side); `main` / `side`: its list (null = not known: false).
bool FcAddBlindPremise(const GameState& st0, const std::vector<Card>* main, const std::vector<Card>* side);
// `real`: our permanent in the line's state; `proj`: its projection there (SnapshotPerm(s, real, 0).perm).
bool FcAddInert(const Permanent& real, const Permanent& proj);
// One permanent of player `me` as the other side sees it: Snapshot's per-permanent projection (controller / owner 1,
// projection number, baked characteristics).
PubPerm SnapshotPerm(const GameState& s, const Permanent& p, int me);
// A 24-bit hash of everything a projection carries into the forecast side's state (ForecastRemoval::pos for dest 8).
int FcAddKey(const Permanent& proj);
// Put every dest-8 entry of `adds` whose round is `at` onto the forecast side's battlefield `st` (player 1 = us there),
// then re-apply its type statics. No enter triggers (the permanent is projected, as Project does). Returns the count.
int InsertForecastAdditions(GameState& st, const std::vector<ForecastRemoval>& adds, int at);
// MTG_DUEL_HAND_CF (DEFAULT ON; =0 = a discard leaves the forecast unchanged, the pre-route lookahead).
bool HandCfOn();
// S9SLOW-CYC ZONE FOLD (ForecastRemovalAlt::zone_blind; DuelLandForecast.cpp has the soundness argument).
bool CfZoneFoldOn();                              // MTG_DUEL_CF_ZONE_FOLD, DEFAULT ON; =0 disables
bool ForecastZoneBlind(const GameState& st0);     // the premise, on the forecast side's frozen state (player 0)
void FoldRemovalZones(std::vector<ForecastRemoval>& removed);   // exile (2 / 5) -> graveyard (0 / 4)
// IDEA-REUSE COPY FOLD (docs/design/duel-idea-reuse.md item R1; MTG_DUEL_CF_COPY_FOLD, DEFAULT OFF until its verify mode
// shows the same outputs on the repros -- USER 2027-01-02: "If these give us the same decisions with less time then sure";
// MTG_DUEL_CF_COPY_FOLD_VERIFY plays the line's own set game too, compares, and keeps the line's own: a diagnostic whose
// run is byte-identical to the lever off).
// THE WASTE: an addition counterfactual is keyed by our added card's NUMBER, so two lines that added different physical
// copies of the same card in the same state (Enchantress's Presence #8 in one line, #11 in another: the draw engine draws
// different copies in different lines) play two forecast games whose inputs differ only in that number. s12fix-cf r1 / r1s
// and duel-prunes (EE vs Cyclone, CF_TRACE with fc=): 10 / 10 / 17 such extra games, 12-13% of the set-game units; all 24
// pairs found gave the same output up to the renaming, with equal units.
// THE FOLD: before the set is keyed, the additions of each card name are renumbered to a CANONICAL choice of copies --
// sorted by (entry round, projection key, number), they take that name's lowest copy numbers that the forecast state does
// not already hold (ForecastRemovalAlt::ours_present) -- so renamed sets share one key and one game; the reader gets that
// game's output with our numbers renamed back (CfRemapTurns). The canonical set is itself a set a line could have read, and
// a group whose copies the fold cannot pool (a copy effect, a card already held by the forecast state) is left as it is.
// NOT PROVABLY BYTE-IDENTICAL: the forecast side's TT key folds every permanent's card number on a board with an
// attachment (TurnSolver BuildSimKeyBase; Enchanted Evening's land Auras), so the two games' TT placement differs; hence
// default OFF and the verify mode.
bool CfCopyFoldOn();         // MTG_DUEL_CF_COPY_FOLD (DEFAULT OFF)
bool CfCopyFoldVerifyOn();   // MTG_DUEL_CF_COPY_FOLD_VERIFY (DIAGNOSTIC, DEFAULT OFF; implies the fold's bookkeeping)
using CfRename = std::vector<std::pair<int, int>>;   // (canonical raw number, the line's raw number), canonical != line's
// The raw numbers of every nontoken card of ours in `s` (the reading side's state, player 0 = us) whose name is `p`'s,
// sorted: battlefield, hand, graveyard, library, exile. Empty when `p` is a copy (copy_printed_name) or a token.
std::vector<int> CfCopyPool(const GameState& s, const Permanent& p);
// Renumber `added` / `added_proj` (parallel; dest-8 entries with projection numbers) in place to the canonical copies.
// `pools[i]`: CfCopyPool of added[i]'s permanent. `ours_present`: sorted raw numbers the forecast state holds. Returns the
// renaming applied (only the entries whose number changed), sorted by canonical number.
CfRename CfCopyCanonicalize(std::vector<ForecastRemoval>& added, std::vector<PubPerm>& added_proj,
                            const std::vector<std::vector<int>>& pools, const std::vector<int>& ours_present);
// Rename our card numbers in a forecast game's output: every hit (ForecastHit::number) and every link of the forecast
// side's permanents (aura_attached_to, equipped_to, islandize_target) naming a canonical number gets the line's number.
void CfRemapTurns(std::vector<ForecastTurn>& turns, const CfRename& ren);

// ---- W3-LDF: OPPONENT ZONES ON THE WIRE (control decks, W3 table: "Opponent graveyard / hand / emblems / player-auras") ----
// Each side is player 0 in its own state and holds only the other side's PUBLIC BATTLEFIELD (Project erases the rest).
// A card that acts on the other side's graveyard (Tormod's Crypt, Farewell's graveyard mode, Reanimate on either
// graveyard) or hand (Hymn to Tourach, Mind Twist, Thoughtseize, Inquisition of Kozilek, Syphon Mind) needs those zones
// in its state, and its effect must reach the owner's REAL zones. The pieces, every one inert unless a list holds such
// a card (byte-identical otherwise):
//   * THE STAMP: ArmCrossSide sets the OWNER's GameState::duel_send_zones from the other side's open list (ZoneReadsOf
//     per card), so the owner's turn view carries the zones (FillZoneView at the turn-view and end-step-sync sites of
//     both routes). Graveyard: real cards (public). Hand: the size, the cards the other side KNOWS (m_public_known,
//     staged, or the whole hand under Telepathy) and, for the rest, a seeded sample of the owner's unseen pool (canonical
//     order, so neither the owner's real hidden cards nor their order is read) with the rest of the pool as `unseen`.
//   * THE RECEIVER: Project puts the graveyard into players[1].graveyard, the hand into players[1].hand and the unseen
//     pool into players[1].library (unordered: a determinisation), and sets GameState::kZoneRecvHand. The search acts on
//     that sample; with K joint samples (NcK.h) every sample k > 0 re-deals the hidden part (ResampleOpponentHidden, the
//     nck view hook): the CHANCE NODE over the hidden hand. Never clairvoyant.
//   * THE REAL RESOLUTION (RealHandScope): a hand effect resolved by the EXECUTOR on the real state swaps in the owner's
//     REAL hand for the resolution (the turn-start copy each route takes in its turn brief: YBrief::real_hand, the split's
//     `view` reply), records what left it (GameState::duel_zone_ops), and puts a fresh sample back unless the hand was
//     revealed. The rollout never opens the scope: it resolves on the sample.
//   * THE MESSAGES (Diff -> Apply, both routes): Discard (the owner discards that real card through its own
//     DiscardCardFromHand: madness / discard watchers fire there), DiscardOwner (the owner picks; NAMED GAP
//     LDF-OWNER-DISCARD: the provider's order, not a searched choice yet), RevealHand, GraveExile (a projected
//     graveyard card our effect exiled), Emblem (EmblemsOf counters that grew on players[1]).
//   * NAMED GAPS (logged as "unsupported:" notes in both routes, counted through t_zone_gap -> NoteGap in the split / peer runs):
//     LDF-FOREIGN-REANIMATE (a card of the other side's graveyard put onto OUR battlefield: a control change, C8 / R8),
//     LDF-GY-OTHER (a projected graveyard card that left for any zone but exile), LDF-DISCARD-MISSING (a Discard of a card
//     the owner no longer holds: the turn-start copy went stale after a response), LDF-SCORER-ZONES (the FoV scorer's
//     forecast views and the development forecast carry no zones: their models of the other side see no graveyard or
//     hand), LDF-OWNER-DISCARD (above), LDF-HAND-UNSCOPED (review: a zone-view hand card that left for a public zone
//     with no recorded op -- a hand effect resolved on the SAMPLE outside RealHandScope, e.g. in a window of the other
//     side's turn, where no real hand is installed: nothing reaches the owner).
//   * WITH THE E8 LIBRARY (a reader): Project makes the hand the known cards plus the pool cards the E8 library left out,
//     so no hidden card sits in both zones; Diff's E8 mill count skips a card that crossed as a Discard.
enum ZoneBits : std::uint8_t
{
    kZoneGraveyard = 1,   // the other side's list reads this side's graveyard
    kZoneHand      = 2,   // ... this side's hand (count, known cards, a sampled rest)
    kZoneEmblems   = 4,   // ... this side's emblems (EmblemsOf: always sent when nonzero; the bit is informational)
    kZoneRecvHand  = 0x80 // on the RECEIVER: players[1].hand / library hold a zone view (Project sets, clears)
};
// Which zones of its opponent a card reads (0 for every card on this base: each consumer package adds its param here,
// DuelZoneWire.cpp lists them).
std::uint8_t ZoneReadsOf(const CardDefinition& d);
// 8 RACK STAGE 2 (docs/design/duel-stage2-8rack.md B1; MTG_DUEL_BRIDGE_HAND_COUNT): the zones of its OWN side a card
// needs the OTHER side's state to hold, because its projection there reads them. Ensnaring Bridge's cap is the number of
// cards in its CONTROLLER's hand: in the other side's state (where that side declares its real attackers) the Bridge is a
// projection whose controller is players[1], so players[1].hand must be the owner's hand COUNT (the zone view: the count,
// the public cards and a non-clairvoyant sample of the rest). 0 for every other card; 0 for every card with the lever off.
std::uint8_t ZoneSendsOwnOf(const CardDefinition& d);
bool BridgeHandCountOn();
// The owner's turn view gets its zones (no-op unless `owner` is stamped). Deterministic in the owner's state.
void FillZoneView(const GameState& owner, PublicView& v);
// The crossing emblem counters a player holds, by name (empty on this base; see DuelZoneWire.cpp), and their receiving
// sides: put the view's counters on the receiver's players[1] (Project), grant `amount` more to the owner (Apply).
std::vector<std::pair<std::string, int>> EmblemsOf(const Player& p);
void ProjectEmblems(Player& opp, const std::vector<std::pair<std::string, int>>& emblems);
bool GrantEmblem(Player& me, const std::string& name, int amount);
// (Player-attached permanents -- P14's Curses, Paradox Haze -- cross on the battlefield: wip/ctl-p14 maps the enchanted
// player in Snapshot and keeps the Aura's definition there (CrossSideCard); nothing here.)
// The K-sample hook's duel part (NcK.h t_view_sample): re-deal players[1]'s hidden hand + library in sample k > 0.
void ResampleOpponentHidden(GameState& s, int k);
// DUEL HIDDEN HAND H2 (DuelZoneWire.cpp): make the receiver's zone-view hand forecast `f`'s determinised hand. True when
// done; false (state unchanged) without a recorded hand, a zone-view hand, or a match.
bool AlignOpponentHandToForecast(GameState& s, const Forecast* f);
// THE REAL HAND for an executor resolution (see above). The driver installs the turn-start copy on the active side's
// thread for its real turn (projection numbers; null elsewhere: search threads, forecasts, windows).
inline thread_local std::vector<Card>* t_opp_real_hand = nullptr;
// 8 RACK STAGE 2 A2 (MTG_DUEL_REAL_HAND_REFRESH, DEFAULT ON): drop from `real` every card that has left the hand in `s`
// since the copy was taken (its number is on the battlefield, on the stack as a spell, in exile or in a graveyard: the
// owner responded from hand during this turn). Public zones only. Returns how many were dropped. RealHandScope calls it.
bool RealHandRefreshOn();
int PruneDepartedRealHand(const GameState& s, std::vector<Card>& real);
// While alive on a state that holds a zone-view hand and with a real copy installed: players[1].hand IS the real hand
// (`revealed`: every card of it is seen, and stays known). On destruction: each card that left the hand is recorded as a
// Discard op (and taken out of the real copy), a reveal as a RevealHand op, and, when not revealed, the remaining cards
// are replaced by a fresh sample of the unseen pool. Inactive (does nothing) otherwise: the resolver then acts on the
// sample, as the rollout does.
class RealHandScope
{
public:
    RealHandScope(GameState& s, bool revealed);
    ~RealHandScope();
    RealHandScope(const RealHandScope&) = delete;
    RealHandScope& operator=(const RealHandScope&) = delete;
    bool Active() const { return active_; }
private:
    GameState* s_ = nullptr;
    bool active_ = false;
    bool revealed_ = false;
    std::vector<int> before_;   // the real hand's numbers when the scope opened
};
// Record the OWNER-CHOICE discard of `n` cards (Syphon Mind) on the active side's real state (no-op elsewhere).
// `n` may carry oppdiscard::kOwnerDiscardArtAlt (Wrench Mind: "unless they discard an artifact card"; the owner chooses).
void RecordOwnerDiscard(GameState& s, int n);
// W3-ZN: the core resolvers' RealHandScope (core/DuelHooks.h CoreRealHandScope, registered as duelhook::g_real_hand_open /
// g_real_hand_close by DuelChannel.cpp). Open returns null when the scope is inactive (nothing to close).
void* OpenRealHandForCore(GameState& s, bool revealed);
void CloseRealHandForCore(void* scope);
// Diff's and Apply's zone parts (DuelZoneWire.cpp).
void DiffZones(const GameState& s, const Given& g, std::vector<Msg>& out, std::vector<std::string>* notes);
bool ApplyZoneMsg(GameState& s, const Msg& m, std::vector<std::string>* log);
// The split / peer gap counter for a zone gap (DuelSplit.inc NoteGap; null-safe, nothing in the plain in-process run).
inline thread_local void (*t_zone_gap)(const char* what) = nullptr;
// Replace player `player`'s hand + library by one seeded shuffle of the same cards (hand size kept).
// NON-CLAIRVOYANT DUELS (t_nc_canon, docs/design/duel-nc.md section 2.8): the pooled hidden cards are first put in a
// CANONICAL order (card number), so the sample depends only on WHICH cards are hidden and the seed, never on their real
// order, and the deliberate-stack knowledge (top_stacked_turn / _card_number, private to the library's owner) is
// cleared, and the active player's per-turn hand stamps keep only their public counts (NcPublicHandStamps). Off = the
// pool in its real order (cand11's determinisation, byte-identical).
void Determinise(GameState& s, int player, std::uint64_t seed);
// K JOINT SAMPLES (src/ai/NcK.h): joint sample `sample` of player's hidden zones. Sample 0 = Determinise(seed). Sample k > 0
// takes the k-th disjoint segment of sample 0's permutation as the unknown part of the hand (stratified: unbiased per
// sample, the K hands as disjoint as the pool allows) and an independently shuffled library of the rest. Under t_nc_known
// the publicly known hand cards and a revealed top stay where they are in every sample.
void DeterminiseSample(GameState& s, int player, std::uint64_t seed, int sample);
// A face-down Morph card is another unknown card in the open deck. Before a blind hidden-zone sample, assign its
// unknown identity among the unrevealed Morph cards, leaving the face itself generic. `face_reals` supplies the
// face's true deck card only to construct the multiset; the sampled state never keeps that assignment.
void SampleFaceDownHiddenCards(GameState& s, int player, std::uint64_t seed, const std::vector<Card>& face_reals);
// Per thread: set by the duel's InstallThreadSettings from SideConfig::nc on every thread a duel side runs on (its own
// thread, its mulligan helper, its scratch scorers). False elsewhere (goldfish, control, unit tests by default).
inline thread_local bool t_nc_canon = false;
// PUBLIC CARD KNOWLEDGE (docs/design/duel-nc.md 7.5; SideConfig::nc_known, manifest "nc_known", default on): with
// t_nc_canon, a determinisation keeps the cards the other side knows (Card::m_public_known in hand, staged cards, a
// revealed top). Off = the NC determinisation of 996f4817c (the A/B control arm).
inline thread_local bool t_nc_known = false;

// RACE-AWARE LOOKAHEAD (plan 6.1; the duel's "race" option, default off). A side's own search keeps its objective (the
// earliest win, own death = no win), but inside its LOOKAHEAD the projected opponent now attacks at each of its
// notional turns, so a line that lets the opponent's board kill us before our kill round scores as no win, and
// removal, blockers and life gain on the opponent's attackers get their value. The OPPONENT MODEL (inside our
// lookahead only, public information only): at its untap step every one of its permanents untaps; every untapped
// creature with power > 0 and no defender attacks (the S0 "attacks with everything" policy); its board does not grow
// (its hidden hand is not modelled). OUR blocks there are declared by the same procedure the side really uses as a
// defender (`blocks`: SearchBlocks -- every legal declaration resolved and scored by the race leaf, complete when
// `unlimited` -- or the rule, or none), so the lookahead predicts our own future declaration with our own policy.
// The combat is resolved by the real combat code on a MIRRORED scratch state (the opponent's projections as player
// 0's attackers, our public board baked as player 1's blockers); its result is mapped back: our life, our creatures
// that died (destroyed in our state, so their dies triggers fire), the opponent's attackers that died (removed), its
// lifelink, and its attackers tapped (they cannot block on our next turn).
struct LookaheadCfg
{
    bool unlimited = false;            // our budget is unlimited: the block enumeration is complete
    Blocks blocks = Blocks::Searched;  // how we declare blocks (the side's own `blocks` setting)
    BlockPrune prune;                  // our block prune (atk = the opponent's tricks, def = ours); atk null = off
    long long pruned = 0;              // instrumentation: declarations the prune removed in the lookahead
    bool respond = false;              // our Parallax Wave answers the opponent's attackers at instant speed
    const Forecast* forecast = nullptr;   // the opponent develops (null = its board does not grow)
    long long wave_used = 0;           // instrumentation: Wave exiles chosen in the lookahead
    long long dev_added = 0;           // instrumentation: forecast permanents added in the lookahead
    long long dev_hits = 0;            // HOLD-TIE FIX instrumentation: our permanents a forecast hit removed (ForecastHit)
    long long dev_alt_used = 0;        // instrumentation: lookahead turns that read a counterfactual forecast
    long long dev_land_alt_used = 0;   // W3-LDF instrumentation: ... of which the land counterfactual (RemovalCounterfactual)
    // Duel forecast fix (2026-12-27), instrumentation only: notional opponent turns that read a forecast turn; turns past
    // the forecast's end with a forecast installed (its board as it stands attacks, nothing develops); extra turns read
    // (ForecastTurn::extra); non-damage losses applied (ForecastTurn::opp_alt_loss); forecast burn applied (life).
    long long dev_reads = 0;
    long long dev_beyond = 0;
    long long dev_extra = 0;
    long long dev_alt_loss = 0;
    long long dev_burn = 0;
    long long calls = 0;               // instrumentation: combats resolved / block declarations scored
    long long hook_calls = 0;          // instrumentation: notional opponent turns this hook ran (attack or not)
    long long kills = 0;               // instrumentation: notional opponent turns that killed us (the hook returned false)
    long long cands = 0;
    // ---- W3-HOLD (docs/design/duel-hold-vs-deploy.md) -------------------------------------------------------------
    // H0 CENSUS (instrumentation only, no behaviour): per notional opponent turn, what we HELD into it -- our untapped
    // lands (summed), the turns in which we held at least one, the turns in which we also held an instant-speed card
    // our duel provider's response windows name (DuelResponseWindows: AfterCast, AfterAttackers or EndStep), and the forecast events
    // the turn had (H1).
    long long hold_turns = 0;          // notional opponent turns with >= 1 untapped land of ours
    long long hold_lands = 0;          // the untapped lands of ours, summed over the notional opponent turns
    long long hold_answer_turns = 0;   // ...of which our response windows (AfterCast / EndStep) were non-empty
    long long fc_events = 0;           // forecast events (H1) the notional opponent turns walked
    // H3 CENSUS: reaction points met with a non-empty menu; those decided by a fan pin (searched) and those played by the
    // playout policy because the turn carried no pin (a rollout, beyond the horizon, or a crossing no fan covered --
    // the no-greedy invariant's count; see LookaheadOpponentCombat); reactions taken (a non-pass rank applied); events
    // struck by a taken counter; menus folded by the sound folds (H3, DuelHold.cpp).
    long long react_points = 0;
    long long react_pinned = 0;
    long long react_unpinned = 0;
    long long react_taken = 0;
    long long react_struck = 0;
    long long react_folded = 0;
    long long react_replayed = 0;      // H5: returned counters that switched the line to a counter counterfactual
    long long react_ctr_turns = 0;     // H5: notional opponent turns read from a counter counterfactual
    long long react_followups = 0;     // H3b: follow-up objects a taken reaction pushed and that were applied
    // TEST SEAM (unit tests only): the responder whose menu the reaction points read. Null (every duel thread) = the
    // calling state's own duel provider (s.m_provider as a duelresp::Responder).
    const duelresp::Responder* responder = nullptr;
};
inline thread_local LookaheadCfg t_lookahead;
// The hook (core/DuelHooks.h): false iff player 0 lost in the combat.
bool LookaheadOpponentCombat(GameState& s);
// S9FIX-EECYC item 1 (logs/duel/s9fix-eecyc.md; MTG_DUEL_LA_ATTACK_MILL, DEFAULT ON, =0 = the int13 lookahead): the
// forecast side's declared attackers in a notional turn of OUR lookahead (`attackers`: their cards, projected names
// "<name> (opp)" included) fire their "whenever this attacks, defending player exiles the top N cards of their library"
// triggers (CardParams::attack_exile_defender_top; Ulamog, the Ceaseless Hunger) against OUR library in `s` (player 0
// = us): the top N go to exile, as the real channel's ExileTop does on the owner's real library. An emptied library
// loses at our next draw (the rollout's own deck-out). Before this the lookahead resolved the attack's damage only, so
// a Parallax Wave exiling Ulamog in our main phase tied passing and letting it attack (S9__EE__Cyclone__02 seq 84-92,
// S9__Cyclone__EE__02 seq 125-131: EE was decked). Returns the number of cards exiled.
int LookaheadAttackMill(GameState& s, const std::vector<Card>& attackers);

// Prepare a freshly set-up goldfish state for a duel (3.3): the pool opponent's library and hand removed, its land
// turn and spawns off, our own death live, blocking armed (the attacker's lookahead models the defender with RulePlan).
void PrepareDuelState(GameState& s);
// WP-L item 2: PrepareDuelState arms the damage-event model (pain-aware payment) iff this is true (see DuelChannel.cpp).
bool OwnListArmsPainPay(const GameState& s);
// Option::drop_spell_targets (ai/duel/DuelResponse.h) applied to a spell's fixed-burn pin (DuelChannel.cpp).
void DropPinTargets(StackEntry& e, const std::vector<int>& drop);
}  // namespace duel
