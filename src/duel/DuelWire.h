#pragma once
// THE DUEL WIRE PROTOCOL, version 1 (docs/design/duel-protocol-v1.md; docs/design/duel-references.md 3.2 item 1).
// JSON codecs for everything that crosses between the two processes of a split duel: Card, Permanent, the turn-level
// channel (PublicView, Msg, Given), the block plan, the combat view / window site, the public-state export and the
// patch edits. Pure functions of value types; nothing here reads a thread-local or a hook.
//
// RULES (the spec's section 3 and 8):
//   * enumerations travel by NAME, never by C++ ordinal; a name the receiver does not know throws ProtocolGap;
//   * 64-bit values (seeds, digests) travel as lowercase hex strings (JavaScript loses bits above 2^53);
//   * a Card / Permanent member is sent only when it differs from its default; the receiver starts from a default
//     object and never re-derives a member from its own cards.json (a projection is BAKED);
//   * Encode(Decode(x)) == x for every value (test/unit/test_duel_wire.cpp), and an in-process duel run with
//     MTG_DUEL_WIRE=loopback (every crossing through encode -> decode) is byte-identical to the plain run.
#include "DuelChannel.h"
#include "../ai/Blocking.h"
#include "../core/DuelResponseHooks.h"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace duel::wire
{
// W3-LDF: 2 = the zone view (PublicView "zones" / "emblems", Given "graveyard" / "emblems", ExportSeat "zone_hand", the
// `view` reply's "real_hand") and the messages Discard, DiscardOwner, RevealHand, GraveExile, Emblem. A version-1 peer
// cannot name the new kinds (ProtocolGap: the duel fails closed).
// W3-MODAL: 3 = the control change MsgKind::Steal (C8) and Given "stolen". A version-2 peer cannot name Steal
// (ProtocolGap, the duel fails closed).
// W3-R45 / R4: 4 = the nested `window_x_op` request (DuelXOp.h: the active side's library operations inside a split
// exchange) and the state patch's "p0.casting" / "p1.casting" keys. A peer that does not know `window_x_op` answers it
// with "unknown request" (a ProtocolGap: the duel fails closed, never silently approximates). W3 pre-merge renumbering
// (2026-12-25): LDF 2, MODAL 3, R45 4 (R45 was written as 3).
// W3-CC: 5 = MsgKind::Steal's sub-kinds 2 (back to the receiver), 3 (back to the sender) and 4 (enter under the
// receiver's control) -- C8 extended, no new kind (DuelChannel.h kSteal*). A version-4 peer would read them as a lend or a
// take, so the handshake refuses it (ProtocolGap: the duel fails closed).
// W3-ZN: 6 = the messages HandExile, LibExile, ShuffleDraw, the Steal sub-kind 5 (kStealReanimate: a graveyard card
// reanimated by the sender; written as direction 2, renumbered past W3-CC's 2..4 at integration), and the
// `defender_pick` request (DuelSplit.inc: the defender's edict / graveyard choice outside combat). A version-5 peer
// cannot name the kinds or answer the request (ProtocolGap: the duel fails closed).
// Gorgons (Xathrid Gorgon, 2026-12-28): 7 = MsgKind::Petrify and Given "petrified" (a version-6 peer cannot name the
// kind: ProtocolGap, the duel fails closed). (Sibling Gorgons branches may bump too: the integrator renumbers.)
// Gorgons (Sisters of Stone Death, 2026-12-28): 8 = the Steal sub-kind 6 (kStealFromExile), Given "exiled_with" and the
// Permanent field "must_block_source" (a version-7 peer cannot name the sub-kind: ProtocolGap).
// Gorgons (Reaper of the Wilds, 2026-12-28): 9 = MsgKind::DeathScry (a version-8 peer cannot name the kind: ProtocolGap).
inline constexpr int kVersion = 9;
using json = nlohmann::json;

// A name (or shape) this receiver cannot represent: the duel is marked PROTOCOL-GAP, never silently defaulted.
struct ProtocolGap : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

std::string Hex64(std::uint64_t v);
std::uint64_t FromHex64(const std::string& s);

json CardToJson(const Card& c);
Card CardFromJson(const json& j);
json PermToJson(const Permanent& p);
Permanent PermFromJson(const json& j);

json ViewToJson(const PublicView& v);
PublicView ViewFromJson(const json& j);
json MsgToJson(const Msg& m);
Msg MsgFromJson(const json& j);
json MsgsToJson(const std::vector<Msg>& ms);
std::vector<Msg> MsgsFromJson(const json& j);
json GivenToJson(const Given& g);
Given GivenFromJson(const json& j);
json PlanToJson(const ctrlblock::Plan& p);
ctrlblock::Plan PlanFromJson(const json& j);

const char* MsgKindWire(MsgKind k);
MsgKind MsgKindFromWire(const std::string& s);
const char* BlocksWire(Blocks b);
Blocks BlocksFromWire(const std::string& s);
duelhook::Window WindowFromWire(const std::string& s);   // duelhook::WindowName's inverse

// ---- the public-state export (spec 3.4) ---------------------------------------------------------------------------
// What one side's process exports so the other can rebuild a scratch state of it. Built from public information and
// zone SIZES only: the exporter's hand and library contents are never read (the unseen pool is the open list minus the
// public zones, computed by the exporter from its decklist).
struct ExportSeat
{
    int life = 20;
    int poison = 0;
    int hand_n = 0;
    int library_n = 0;
    std::vector<Card> graveyard;
    int lands_played = 0;
    int cards_drawn = 0;
    int life_gained = 0;
    int energy = 0;
    // W1-3: Player::named_recast_casts (Approach of the Second Sun's public per-game cast count). Omitted on the wire
    // when 0, so every duel without the card sends the exact prior message.
    int named_recast_casts = 0;
    // seat[0] only: the keep evidence (Player::nc_keep_info / nc_priv_draws / nc_landmiss; duel-nc.md 7.9), omitted when 0.
    int nc_keep_info = 0, nc_priv_draws = 0, nc_landmiss = 0;
    int nc_unspent = 0;   // idea-worlds A (Player::nc_unspent), omitted when 0
    // The out-of-play zones a card can sit in face up (Player::staged_cards, Player::suspended_cards): public, and NOT
    // in the hidden pool (without them the scratch's hidden zones gained the staged cards).
    std::vector<StagedCard> staged;
    std::vector<SuspendedCard> suspended;
    // seat[1] only: the OTHER side's library as the exporter's state models it, top first (Project's view library, the
    // other side's own cards dealt to a library reader; empty unless the view carried one). Without it the scratch's
    // projected library was empty, so a library reader's effect (Ulamog's attack exile) decked the other side there
    // and never in-process (the cyclone e000_g09R end-step Force flip, 2026-12-11).
    std::vector<Card> library;
    // seat[0] only: what the OTHER side knows of the exporter's hidden zones (NC public card knowledge, Card::m_public_known;
    // docs/design/duel-nc.md 7.5): the hand cards that entered publicly or are staged face up, in hand order, and the
    // library top when its owner revealed it there (KnownTopRun >= 1 and flagged). ImportScratch puts them back under
    // t_nc_known, so the split's scratch models (forecast, window) keep them as the in-process models of the real state do.
    std::vector<Card> known_hand;
    std::vector<Card> known_top;   // 0 or 1 card
    // TELEPATHY (duel-nc.md 7.8): the hand is revealed to the importer, so known_hand is the WHOLE hand, in order, and the
    // import keeps it whole (ImportScratch) even when the exporter's battlefield does not show the revealer yet.
    bool hand_revealed = false;
    // W3-LDF seat[1] only: the other side's ZONE-VIEW hand as the exporter's state holds it (GameState::kZoneRecvHand);
    // ImportScratch restores it into players[1].hand (and the bit). The rest of that pool travels as `library` above.
    bool zone_hand_on = false;
    std::vector<Card> zone_hand;
};
struct PublicExport
{
    std::string deck;                 // the exporter's open decklist path
    int turn = 0;
    int active = 0;
    bool on_the_play = false;
    int phase = 0, step = 0;          // GameState::phase / step as their ordinals (informational in v1)
    int spells_cast = 0;
    int exch_casts = 0;   // S1 (duel-stage2-dragonstorm.md): GameState::duel_exch_casts_this_turn (storm counts every caster)
    int lib_search = 0;   // XDECK-2: GameState::lib_searches[0], the exporter's true library searches (mod 256); omitted when 0
    std::uint64_t search_count = 0;
    ExportSeat seat[2];               // [0] the exporter, [1] the other side as projected in the exporter's state
    std::vector<Card> exile;          // GameState::exile (the exporter's exile zone; linked projections included)
    std::vector<Permanent> perms;     // the whole battlefield as it stands in the exporter's state
    std::vector<std::string> unseen;  // open list minus every public zone, sorted (Determinise's pool)
    // Public between-turns state the scratch's next turn reads (each one moved a forecast when it was missing):
    int next_token_number = 0;        // GameState::next_token_number (a token's number = an identity the play keys on)
    bool boundary_dredge_active = false;   // set at the exporter's cleanup, cleared at its next main 1
    bool opponent_library_dealt = false;   // sticky once a view carried the other side's library (E8)
    bool duel_opp_searched = false;        // the other side searched the exporter's library this turn (untap reads it)
    // The exporter's sideboard as it stands (Player::sideboard, card numbers): the open list's sideboard minus every
    // card a wish (Living Wish) REVEALED and took into the game. Without it the scratch's hidden pool lacked a wished
    // card still in hand or library (the Prevent Damage "pool short by one" notes: Vito / Tamanoa).
    std::vector<int> sideboard;
    // Extra turns (public: a resolved extra-turn trigger, the turns taken): GameState::pending_extra_turns /
    // extra_turns_taken / in_extra_turn (TurnSeq() reads them). And deck_has_islandize, a STICKY stamp the real state
    // sets when it sees an islandized land (DuelChannel), which a scratch rebuilt from the current board alone loses.
    int pending_extra_turns = 0, extra_turns_taken = 0;
    bool in_extra_turn = false;
    bool islandize_seen = false;
    // LIMBO: the card numbers of the exporter's list in NO zone of its state -- the spell being cast at an after-cast /
    // enters-trigger window (the engine holds it off the stack while the window is open), a spell or ability source on
    // the stack, a staged card dropped at its expiry (Light Up the Stage). All public; without them the importer counted
    // them HIDDEN and its pool held more cards than the hand and library (a real hidden card dropped instead).
    std::vector<int> limbo;
    // W3-MODAL review (C8): GameState::duel_lent -- the exporter's own permanents the OTHER side controls (a steal), held
    // off the battlefield. Public (the taker's battlefield shows each one). The scratch import needs them so a leave
    // message for a lent card returns it to the owner's zone there as in-process (ReturnLentCard); without them the split's
    // scratch forecasts differed from the in-process ones after a steal. Their numbers are in `limbo` (no zone): not hidden.
    std::vector<Permanent> lent;
    // Public stack descriptors (resolution-only search riders omitted; permanent targets by card number).
    json stack = json::array();
};
// `mainboard` = the exporter's open list (the unseen pool's source); may be empty (unseen left empty). `universe` (may be
// null: no limbo) = every card number of the exporter's list as its setup numbered it.
// `reveal_hand`: the REQUESTER's board reveals the exporter's hand now (a forecaster's own Telepathy, which the exporter's
// state may not show yet: the exporter holds the requester's board as of its own last turn, so before its first turn it
// has none of it). The hand is then exported whole, as when the exporter's own state shows the revealer.
PublicExport ExportOf(const GameState& s, const std::vector<Card>& mainboard, const std::string& deck_path,
                      const std::vector<int>* universe = nullptr, bool reveal_hand = false);
json ExportToJson(const PublicExport& e);
PublicExport ExportFromJson(const json& e);

// ---- the combat view and the window site (spec 3.5) ---------------------------------------------------------------
struct CombatView
{
    std::vector<int> atk;                       // the attackers' CARD NUMBERS (atk_idx order)
    int declared_n = 0;
    int exalted_bonus = 0;
    std::vector<std::vector<int>> blocks;       // AfterBlockers: per attacker, its blockers' numbers
    int untapped_lands = 0;
};
// From the engine's view of a combat (`atk_idx` = battlefield indices of `s`).
CombatView CombatOf(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int exalted_bonus);
json CombatToJson(const CombatView& c);
CombatView CombatFromJson(const json& j);
// The battlefield indices of `nums` in `s` (an attacker no longer there is skipped).
std::vector<int> IndicesOf(const GameState& s, const std::vector<int>& nums);

// ---- a spell / ability on the stack (spec 3.5: the AfterCast / EtbTrigger window's `spell`) -------------------------
// The full codec carries every StackEntry member (sent only when it differs from its default; the size guard trips on
// a new member). A Permanent target travels as the CARD NUMBER at its index in `s` (the asking side's state) and is
// re-found by number in the receiver's state; a target whose number is not there throws ProtocolGap. Ulamog's cast
// triggers (CastExileTargets / CastDestroyTarget) already store card numbers in permanent_index and travel raw.
// PublicStackEntryToJson omits private resolution choices for exports and window sites; state patches use the full codec.
json StackEntryToJson(const GameState& s, const StackEntry& e);
StackEntry StackEntryFromJson(const GameState& s, const json& j);
// Search choices made for a later resolution are not part of the public stack descriptor.
// Keep StackEntryToJson complete for authoritative state patches.
void ClearPrivateStackRiders(StackEntry& e);
// Replace a synthesized face-down card's name with the public, nameless 2/2 face.
// The caller retains the original card in the owner's authoritative state.
void HideFaceDownCardIdentity(Card& c);
json PublicStackEntryToJson(const GameState& s, const StackEntry& e);

// ---- patch edits (spec 3.6) ---------------------------------------------------------------------------------------
struct Edit
{
    enum class Op : std::uint8_t { FadeExile, Destroy, Exile, Bounce, Sacrifice, Tap, Untap, Damage, Pump, Counters,
                                   Life, Perm };
    Op op = Op::Tap;
    int n = 0;          // the card number in the ASKING side's state (FadeExile: the target)
    int wave = 0;       // FadeExile: the projected Wave's number; Exile: the link source
    bool linked = false;
    int amount = 0;     // Damage / Counters delta / Life delta
    int p = 0, t = 0;   // Pump
    int seat = 0;       // Life
    Counter::Type counter = Counter::Type::PlusOnePlusOne;
    Permanent perm;     // Perm
};
json EditToJson(const Edit& e);
Edit EditFromJson(const json& j);
json PatchToJson(const std::vector<Edit>& es);
std::vector<Edit> PatchFromJson(const json& j);
}  // namespace duel::wire
