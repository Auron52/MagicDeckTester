// The duel channel: projections, the diff, the owner-side appliers and the defender's searched blocks.
// See DuelChannel.h and docs/design/duel-s1-plan.md.
#include "NcKeepCond.h"
#include "DuelPruneStats.h"
#include "../ai/BudgetBindLog.h"
#include "DuelChannel.h"
#include "DuelSpeed.h"   // duel-speed: MTG_FCAST_AFFORD, MTG_DUEL_BLOCK_PRICE, [duel-dcost]
#include "DuelHold.h"   // W3-HOLD
#include "DuelMill.h"   // STAGE-2 MILL M-C1: MillRealLibrary
#include "../ai/BoardIdentity.h"
#include "../ai/BlockingMemo.h"   // duel speed 2026-12-31: ctrlblock::FactMemoScope (the per-board combat-fact memo)
#include "../ai/Combat.h"
#include "../ai/ManaPayment.h"
#include "../ai/SearchBudget.h"   // duel-speed: MTG_FCAST_AFFORD / MTG_DUEL_BLOCK_PRICE
#include "../ai/TurnSolver.h"     // duel-speed: TurnSolver::DecisionBudget / ChargeDecisionUnits
#include "../ai/NcK.h"   // EE fix F4 diagnostic (MTG_DUEL_LA_TRACE reads nck::t_filter)
#include "../ai/DecisionProvider.h"
#include "../ai/DuelDefenderModel.h"   // set7 burn item 4: dueldef::VialAmbushOn (the projected Vial's charge)
#include "../core/ControlInject.h"
#include "../core/DuelResponseHooks.h"
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/SpellEffects.h"
#include "../core/EnvFlags.h"
#include "../core/FlashGrant.h"   // W3-EOT: a creature-flash grant in the list (TricksOf)
#include "../core/LifeFloor.h"    // set8 floor: the damage life floor (Elderscale Wurm) in every projection
#include "FcFidelity.h"   // fcfid: the read-side fidelity audit (MTG_DUEL_FC_FID, print only)
#include "../cards/CardDatabase.h"
#include "../cards/RevealedHands.h"
#include <algorithm>
#include <chrono>
#include <climits>
#include <cstdlib>
#include <functional>
#include <cstdio>
#include <optional>
#include <random>
#include <set>

// duel-prunes item 2: THE ATTACKER CLASSES of one combat (ai/Blocking.cpp; the block enumerator's own attacker fold:
// [k] = the atk_idx index of the first attacker interchangeable with attacker k). Declared here rather than in Blocking.h
// only to keep that header's ~36 includers from rebuilding on this wip branch; move it there when integrating.
namespace ctrlblock { std::vector<int> AttackerClasses(const GameState& s, const std::vector<int>& atk_idx); }
// S12FIX-FC2 (d3): defined in ai/DuelDefenderModel.cpp (DuelDefenderModel.h deliberately untouched); registered below.
namespace dueldef { extern int (*g_loop_upkeeps)(const GameState& s); }

namespace duel
{
namespace
{
std::vector<Card> RealFaceDownCards(const GameState& s, int player)
{
    std::vector<Card> out;
    std::set<int> seen;
    auto add = [&](const Card& c)
    {
        if (IsProjection(c.m_number)) { return; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->params.face_down_real_name.empty() || c.m_public_known) { return; }
        if (!seen.insert(c.m_number).second) { return; }
        const CardDefinition* real = CardDatabase::Instance().Lookup(d->params.face_down_real_name);
        if (real != nullptr) { out.push_back(real->card); }
    };
    for (const Permanent& p : s.battlefield) { if (p.owner_index == player) { add(p.card); } }
    for (const StackEntry& e : s.stack)
    { if (e.type == StackEntry::EntryType::Spell && e.controller_index == player) { add(e.source); } }
    return out;
}

bool CreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

int FindBf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool InZone(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [number](const Card& c) { return c.m_number == number; });
}

template <typename Z>
void EraseProjections(Z& z)
{
    z.erase(std::remove_if(z.begin(), z.end(), [](const Card& c) { return IsProjection(c.m_number); }), z.end());
}

// A projection card in this side's exile, linked to one of this side's OWN sources (E10): kept across projections.
bool OwnLinked(const Card& c)
{
    return IsProjection(c.m_number) && CardIsExileUntilLeaves(c) && !IsProjection(ExileUntilLeavesSource(c));
}
// Gorgons (Sisters of Stone Death): the other side's card in our exile "exiled with" one of OUR Sisters (kExiledWithBase).
// It stays across projections (the {2}{B} return reads it); the owner exiled its real card for good (a plain Exile).
bool OwnExiledWith(const Card& c)
{
    return IsProjection(c.m_number) && CardIsExiledWith(c) && !IsProjection(ExiledWithSource(c));
}
// An owner's card in exile, linked to a PROJECTION source (the other side's Wave / O-Ring, E10).
bool ForeignLinked(const Card& c)
{
    return !IsProjection(c.m_number) && CardIsExileUntilLeaves(c) && IsProjection(ExileUntilLeavesSource(c));
}
// Return the owner's exiled card at exile index `i` (player 0 of `s` = the owner) as a new object, through the put.
void ReturnOwnerCard(GameState& s, std::size_t i, const std::string& why)
{
    Card r = s.exile[i];
    r.m_staged_expiry = 0;
    s.exile.erase(s.exile.begin() + static_cast<std::ptrdiff_t>(i));
    const int me = s.active_player_index;
    PutCardOntoBattlefield(s, me, r, why, 0, false, me);
}

// ---- W3-MODAL (C8): CONTROL CHANGES ACROSS THE CHANNEL --------------------------------------------------------------
// The TAKER's state holds the other side's card as a real permanent under its projection number (controller 0, owner
// 1); the OWNER's state holds it in GameState::duel_lent (off the battlefield, no leave event: CR 108.4 -- a control
// change is not a zone change) and sees it as an opposing projection under its own number (Snapshot's CrossNumber).
// When it leaves the taker's battlefield, the taker's Diff (or, for a departure caused by a message, its Apply's reply)
// sends the ordinary leave message keyed by the owner's number; the owner's Apply moves the lent card to that zone.
// Its leave triggers fired in the taker's state, where it was controlled (CR 603.6c/603.10), so the owner fires none.
// NAMED GAP (logged as an "unsupported:" note, never silent): STEAL-ATTACH (an Aura or Equipment attached to the stolen
// permanent stays with the owner's state; the taker's real permanent carries no attachment).
// W3-CC extends C8 (DuelChannel.h kSteal*): STEAL-RETURN is closed (control going back to the owner while the permanent
// stays crosses as BACK_TO_RECEIVER / BACK_TO_SENDER), a card entering from its owner's library under the other side's
// control crosses as ENTER (Curse of Unbinding), and the OWNER's state holds its lent card's view as the REAL card
// (Project: HydrateLentViews), so on the owner's own turn the card acts with its real abilities (Glitterfang's end-step
// bounce, Norin) and a departure there puts the real card in the owner's own zone; Diff then tells the taker (where()).
bool StolenHere(const Permanent& p) { return p.controller_index == 0 && IsProjection(p.card.m_number); }

int LentIndex(const GameState& s, int own_number)
{
    for (std::size_t i = 0; i < s.duel_lent.size(); ++i)
    { if (s.duel_lent[i].card.m_number == own_number) { return static_cast<int>(i); } }
    return -1;
}

// The owner's state: every copy of a lent card's projection that a turn left in the other side's zones of this state
// (its projection under the owner's own number, owner_index 1) or in the shared exile. The owner's state is
// authoritative for the card itself, which is in duel_lent or, once returned, in the owner's own zone.
void EraseLentGhosts(GameState& s, int own_number)
{
    auto gone = [own_number](const Card& c) { return c.m_number == own_number; };
    Player& o = s.players[1];
    o.graveyard.erase(std::remove_if(o.graveyard.begin(), o.graveyard.end(), gone), o.graveyard.end());
    o.hand.erase(std::remove_if(o.hand.begin(), o.hand.end(), gone), o.hand.end());
    s.exile.erase(std::remove_if(s.exile.begin(), s.exile.end(), gone), s.exile.end());
}

bool IsLeaveKind(MsgKind k)
{
    return k == MsgKind::Destroy || k == MsgKind::Exile || k == MsgKind::Bounce || k == MsgKind::Sacrifice
        || k == MsgKind::Dies || k == MsgKind::Tuck;
}

// W3-CC: the owner's state: has its lent card `own_number` already come home here -- left the battlefield on the owner's
// own turn (its view is the real card, so the card went to the owner's own zone), or back on the battlefield under the
// owner's control (Norin's return, a control change taken back)? Then duel_lent holds a stale entry.
bool LentCameHome(const GameState& s, int own_number)
{
    const Player& me = s.players[static_cast<std::size_t>(s.active_player_index)];
    auto in = [own_number](const auto& z)
    { return std::any_of(z.begin(), z.end(), [own_number](const Card& c) { return c.m_number == own_number; }); };
    if (in(me.hand) || in(me.graveyard) || in(s.exile)) { return true; }
    for (std::size_t i = 0; i < me.library.size(); ++i) { if (me.library.RawAt(i).m_number == own_number) { return true; } }
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_number == own_number && p.controller_index == s.active_player_index) { return true; } }
    return false;
}

// W3-CC: the owner's state: drop every duel_lent entry whose card came home (LentCameHome). Returns how many.
int PruneLentHome(GameState& s)
{
    int n = 0;
    for (std::size_t i = 0; i < s.duel_lent.size(); )
    {
        if (LentCameHome(s, s.duel_lent[i].card.m_number)) { s.duel_lent.erase(s.duel_lent.begin() + static_cast<std::ptrdiff_t>(i)); ++n; }
        else { ++i; }
    }
    return n;
}

// W3-CC: the owner's state, at Project: each view projection of a LENT card (our own number, controlled by the other
// side) becomes our REAL card -- its definition, its real name, owner = us -- keeping what the view says of its state
// now (tapped, damage, counters, controller, sickness). duel_lent keeps the authoritative copy, so the next Project
// erases this permanent exactly as it erased the plain view (LentIndex >= 0). Returns how many were hydrated.
int HydrateLentViews(GameState& s)
{
    int n = 0;
    const int me = s.active_player_index;
    for (Permanent& p : s.battlefield)
    {
        if (p.controller_index == me || IsProjection(p.card.m_number)) { continue; }
        const int li = LentIndex(s, p.card.m_number);
        if (li < 0) { continue; }
        const Permanent& l = s.duel_lent[static_cast<std::size_t>(li)];
        const std::optional<int> pw = p.card.m_power, tg = p.card.m_toughness;   // the view's observed P/T (baked)
        p.card        = l.card;
        p.card.m_power     = pw;
        p.card.m_toughness = tg;
        p.def_absent  = l.def_absent;
        p.is_token    = l.is_token;
        p.owner_index = me;
        ++n;
    }
    return n;
}

// The owner's state: the lent card `li` left the taker's battlefield as `m` says. Returns 1 (applied).
int ReturnLentCard(GameState& s, int li, const Msg& m, std::string& name)
{
    const Permanent lent = s.duel_lent[static_cast<std::size_t>(li)];
    s.duel_lent.erase(s.duel_lent.begin() + li);
    EraseLentGhosts(s, lent.card.m_number);
    name = lent.card.m_name.str() + " (lent)";
    // W3-CC: it already came home in this state (it left on our own turn as the real card, and this is the taker's
    // replay of that departure): only the stale entry goes, never a second copy.
    if (LentCameHome(s, lent.card.m_number)) { name += " (already home)"; return 1; }
    if (lent.is_token) { return 1; }   // a token ceases to exist in any zone but the battlefield (CR 111.7)
    const int me = s.active_player_index;
    Player& pl = s.players[static_cast<std::size_t>(me)];
    Card c = lent.card;
    c.m_is_staged = false;
    switch (m.kind)
    {
        case MsgKind::Bounce: pl.hand.push_back(c); break;
        case MsgKind::Exile:
            s.exile.push_back(c);
            if (m.link != 0) { (void)LinkOwnerExile(s, c.m_number, m.link); }
            break;
        case MsgKind::Tuck:
        {
            const int pos = std::clamp(m.amount, 0, static_cast<int>(pl.library.size()));
            pl.library.insert(pl.library.begin() + pos, c);
            break;
        }
        default: pl.graveyard.push_back(RevealedCard(c)); break;   // Destroy / Sacrifice / Dies
    }
    return 1;
}

// The taker's state: the stolen permanent `num` (a projection number) is no longer on the battlefield; the leave
// message the owner replays (keyed by its own number), read from where the card is now -- `where` in Diff, for a card
// whose owner is player 1 here (its zones are player 1's).
void StolenLeaveMsg(const GameState& s, int num, std::vector<Msg>& out)
{
    const int own = OwnerNumber(num);
    const Player& opp = s.players[1];
    if (InZone(opp.hand, num)) { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); return; }
    for (const Card& c : s.exile)
    {
        if (c.m_number != num) { continue; }
        Msg m{ MsgKind::Exile, own, 0, "" };
        if (OwnLinked(c)) { m.link = ExileUntilLeavesSource(c); }
        out.push_back(std::move(m));
        return;
    }
    for (std::size_t i = 0; i < opp.library.size(); ++i)
    {
        if (opp.library.RawAt(i).m_number == num)
        { out.push_back(Msg{ MsgKind::Tuck, own, static_cast<int>(i), "" }); return; }
    }
    const int why = s.DuelLeaveOf(num);
    if (why == static_cast<int>(GameState::DuelLeave::Sacrifice)) { out.push_back(Msg{ MsgKind::Sacrifice, own, 0, "" }); return; }
    if (why == static_cast<int>(GameState::DuelLeave::Sba)) { out.push_back(Msg{ MsgKind::Dies, own, 0, "" }); return; }
    if (why == static_cast<int>(GameState::DuelLeave::Exile) && !InZone(opp.graveyard, num))
    { out.push_back(Msg{ MsgKind::Exile, own, 0, "" }); return; }
    if (why == static_cast<int>(GameState::DuelLeave::Bounce) && !InZone(opp.graveyard, num))
    { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); return; }
    out.push_back(Msg{ MsgKind::Destroy, own, 0, "" });
}

// The taker's state: the owner's real permanent `gift` (its number in the owner's numbering) becomes ours -- in place
// of our def-absent projection of it when we took it on our own turn, or entering our records when the owner's state
// changed its controller (the responder's steal during the owner's turn). Not a zone change: no enter event.
void TakeStolen(GameState& s, const Msg& m)
{
    const int me = s.active_player_index;
    const int num = kProjBase + m.number;
    Permanent r = m.gift;
    r.card.m_number = num;
    r.controller_index = me;
    r.owner_index = 1 - me;
    r.def_absent = false;
    // Its links point at the owner's numbering: an Aura / Equipment host or an islandize target crosses (STEAL-ATTACH:
    // a host that is not on this battlefield leaves the link dangling, and the SBA sweep handles an orphaned Aura).
    if (r.aura_attached_to != 0) { r.aura_attached_to = CrossNumber(r.aura_attached_to); }
    if (r.equipped_to != 0) { r.equipped_to = CrossNumber(r.equipped_to); }
    if (r.islandize_target != 0) { r.islandize_target = CrossNumber(r.islandize_target); }
    if (r.guard_chosen != 0) { r.guard_chosen = CrossNumber(r.guard_chosen); }   // WK-D1 (read-time verified: a
    // chosen creature that did not come along is no longer "you control", so GuardChosenIndex answers -1)
    const int bi = FindBf(s, num);
    if (bi >= 0)
    {
        // Our projection of it (we took it on our turn): this turn's state stays ours -- tapped, damage, sickness.
        const Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
        r.tapped = q.tapped;
        r.damage = q.damage;
        r.entered_this_turn = q.entered_this_turn;
        r.gained_control_this_turn = q.gained_control_this_turn;
        s.battlefield[static_cast<std::size_t>(bi)] = std::move(r);
    }
    else
    {
        r.entered_this_turn = false;
        r.gained_control_this_turn = true;   // CR 302.6: not continuously controlled since our most recent turn began
        s.battlefield.push_back(std::move(r));
    }
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
}

// W3-CC (Steal BACK_TO_RECEIVER): the owner's state: its own card `m.number`, which the sender controlled, is ours again
// and stays on the battlefield. The authoritative card comes off duel_lent (LendGiven ran at the start of Apply, so a card
// taken during our own turn is there too); the sender's state of it now (`gift`: tapped, counters) is kept. Not an
// entering and not a zone change: no trigger. Any view of it here (a hydrated view) goes first. Returns 1 if applied.
int StealBackToReceiver(GameState& s, const Msg& m, std::string& name)
{
    const int li = LentIndex(s, m.number);
    if (li < 0) { return 0; }
    Permanent back = s.duel_lent[static_cast<std::size_t>(li)];
    s.duel_lent.erase(s.duel_lent.begin() + li);
    EraseLentGhosts(s, m.number);
    const int me = s.active_player_index;
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [&](const Permanent& p) { return p.card.m_number == m.number && p.controller_index != me; }),
                        s.battlefield.end());
    back.controller_index = me;
    back.owner_index = me;
    back.tapped = m.gift.tapped;
    back.counters = m.gift.counters;
    back.damage = 0;
    back.entered_this_turn = false;
    back.gained_control_this_turn = true;   // CR 302.6 (cleared at our next untap)
    back.skip_next_untap = false;
    name = back.card.m_name.str() + " (back)";
    s.battlefield.push_back(std::move(back));
    SweepOrphanedAuras(s);   // an Aura the taker put on it there is not here (STEAL-ATTACH, the same gap)
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    return 1;
}

// W3-CC (Steal BACK_TO_SENDER): the taker's state: the sender's own card `m.number` (ours as kProjBase + number) is the
// sender's again. Our copy is dropped with no event (not a zone change); the next Project brings the owner's view of it.
int StealBackToSender(GameState& s, const Msg& m, std::string& name)
{
    const int bi = FindBf(s, kProjBase + m.number);
    if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { return 0; }
    name = s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str() + " (back to its owner)";
    s.battlefield.erase(s.battlefield.begin() + bi);
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    return 1;
}

// W3-CC (Steal ENTER): the taker's state: the sender's card `m.number` entered the battlefield from the sender's library
// under OUR control (Curse of Unbinding). A real permanent under its projection number (controller us, owner the sender,
// so a departure routes home: StolenLeaveMsg), entering here through the enter cascade with the owner's watchers quiet
// for it (they saw it in the owner's state; g_duel_quiet_entrant), then its own enter triggers, which are ours.
int StealEnter(GameState& s, const Msg& m, std::string& name)
{
    const int me = s.active_player_index;
    const int num = kProjBase + m.number;
    if (FindBf(s, num) >= 0) { return 0; }
    Permanent r = m.gift;
    r.card.m_number = num;
    r.controller_index = me;
    r.owner_index = 1 - me;
    r.def_absent = false;
    r.entered_this_turn = true;
    r.gained_control_this_turn = true;
    r.aura_attached_to = 0;
    r.equipped_to = 0;
    r.guard_chosen = 0;   // WK-D1: a new object (CR 400.7) chooses anew -- its enter choice is not carried
    name = r.card.m_name.str() + " (entered under our control)";
    g_duel_quiet_entrant = num;
    s.battlefield.push_back(std::move(r));
    FireEtbWatchers(s, me, static_cast<int>(s.battlefield.size()) - 1);
    g_duel_quiet_entrant = 0;
    const int bi = FindBf(s, num);   // the cascade may have moved it
    if (bi >= 0) { FireOwnEtbTriggers(s, me, bi); }
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    return 1;
}

// The owner's state: every OWN, nontoken permanent the other side now controls here (a steal resolved during this
// side's turn by the other side's response -- Archmage's Charm in a window -- or a Donate-style gift) is lent: it leaves
// the battlefield for duel_lent with no event. Run at the start of Apply (the taker's turn is over, so the owner's
// turn-end Diff has told the taker: Steal 1), before any leave message for it is read. Returns how many were lent.
int LendGiven(GameState& s)
{
    int n = 0;
    for (std::size_t i = 0; i < s.battlefield.size(); )
    {
        const Permanent& p = s.battlefield[i];
        if (p.controller_index != 1 || IsProjection(p.card.m_number) || p.is_token || LentIndex(s, p.card.m_number) >= 0)
        { ++i; continue; }
        s.duel_lent.push_back(p);
        s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        ++n;
    }
    return n;
}
}  // namespace

const char* MsgKindName(MsgKind k)
{
    switch (k)
    {
    case MsgKind::Life:    return "life";
    case MsgKind::Poison:  return "poison";
    case MsgKind::Destroy: return "destroy";
    case MsgKind::Exile:   return "exile";
    case MsgKind::Bounce:  return "bounce";
    case MsgKind::Tap:     return "tap";
    case MsgKind::Gift:    return "gift";
    case MsgKind::Return:  return "return";
    case MsgKind::Mill:    return "mill";
    case MsgKind::ExileTop: return "exile-top";
    case MsgKind::ExileUntilMv: return "exile-until-mv";
    case MsgKind::ExileName: return "exile-name";
    case MsgKind::Sacrifice: return "sacrifice";
    case MsgKind::Dies:    return "dies";
    case MsgKind::Tuck:    return "tuck";
    case MsgKind::Counters: return "counters";
    case MsgKind::SearchBasic: return "search-basic";
    case MsgKind::Island:  return "island";
    case MsgKind::RevealTopLand: return "reveal-top-land";
    case MsgKind::Loyalty: return "loyalty";
    case MsgKind::Discard: return "discard";               // W3-LDF (reserved in W3-MODAL's tree; LDF's own strings)
    case MsgKind::DiscardOwner: return "discard-owner";
    case MsgKind::RevealHand: return "reveal-hand";
    case MsgKind::GraveExile: return "graveyard-exile";
    case MsgKind::Emblem: return "emblem";
    case MsgKind::Steal: return "steal";                   // W3-MODAL (C8)
    case MsgKind::HandExile: return "hand-exile";          // W3-ZN
    case MsgKind::LibExile: return "library-exile";
    case MsgKind::ShuffleDraw: return "shuffle-draw";
    case MsgKind::Petrify: return "petrify";               // Gorgons (Xathrid Gorgon)
    case MsgKind::DeathScry: return "death-scry";          // Gorgons (Reaper of the Wilds)
    }
    return "?";
}

bool CrossSideCard(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return p.on_cast_trigger_damage > 0 || p.land_tap_damage_each_player > 0 || p.each_player_draw_cap_per_turn > 0
        || p.each_opponent_draw_cap_per_turn > 0   // W1-2 Narset: the projection must keep its cap in the other state
        || p.static_all_permanents_enchantments || p.static_animate_other_nonaura_enchantments_mv   // WP5
        // P14: an "Enchant player" Aura keeps its definition in the other state, attached to the mapped player
        // (Snapshot), so Curse of Death's Hold's -1/-1 applies there to the creatures that side really controls (and
        // Splendor / Haze reach their P15 / P16 / P17 readers there). Its own-controller triggers never run on a
        // projection (PerformUpkeepCursePuts skips a projected Misfortunes).
        || p.enchant_player
        || CtlLayerBits(p) != 0   // P15: Humility / Living Plane / Lattice / Liquimetal / Urborg act on the other state
        || ActStaticBits(p) != 0  // P16: Pithing Needle / Karn's prohibitions bind the other side's activations
        // W3-CC: the Confusion cross-side cards (Confusion in the Ranks itself rides CtlLayerBits' kCtlExchangeWatcher):
        // Genesis Chamber's any-side nontoken-creature watcher, Norin the Wary's any-player cast / any-creature attack
        // exile (it returns at THIS side's end step, under its owner), Glitterfang's every-end-step self-bounce ("each").
        // A "controller" bouncer (Fleeting Effigy, Reinforced Ronin) and The Great Henge act only for their controller:
        // they work after a swap through the control-change core's hydrate, not as projections.
        || p.nontoken_creature_enters_token_for_its_controller
        || p.exile_self_on_any_cast_or_attack_return_next_end_step
        || p.endstep_return_self_to_hand == 1
        || d.duel_cross_side;   // WP6 (G7): the param-key scan (CardDefinition::duel_cross_side)
}

void ArmCrossSide(GameState& s, const std::vector<Card>& other_mainboard)
{
    for (const Card& c : other_mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        if (d->params.land_tap_damage_each_player > 0) { s.dmg_events_armed = true; }
        if (d->params.each_player_draw_cap_per_turn > 0 || d->params.each_opponent_draw_cap_per_turn > 0)   // W1-2
        { s.deck_has_draw_cap = true; }
        if (d->params.incinerator_damage_trigger) { s.deck_tracks_noncombat_damage = true; }
        // WP6: the enter cascade's per-game presence gate, for the other side's enter watchers projected here.
        if (CrossSideCard(*d) && d->enter_watcher) { s.deck_has_creature_enter_watcher = true; }
        if (d->params.static_all_permanents_enchantments || d->params.static_animate_other_nonaura_enchantments_mv)
        { s.deck_has_type_statics = true; }
        if (d->params.enchant_player) { s.deck_has_player_auras = true; }   // P14: the other side's Curses
        if (d->params.static_attack_max_power_hand_size) { s.deck_has_attack_statics = true; }   // 8 Rack: its Bridge binds us
        // 8 Rack R8-R: the other side's The Rack / Shrieking Affliction trigger on THIS side's upkeep (the P26 walk).
        if (d->params.upkeep_chosen_player_damage_hand_deficit > 0 || d->params.upkeep_each_opponent_lose_life_hand_at_most >= 0)
        { s.deck_has_player_auras = true; }
        // P26: the other side's Cruel Reality on this side makes THIS side choose a victim on its upkeep axis.
        if (d->params.upkeep_enchanted_player_edict_else_lose_life > 0) { s.deck_has_sac_tutor = true; }
        // P15: the other side's layer statics apply to this side's permanents (Humility, Living Plane, Lattice, Urborg /
        // Yavimaya; a Liquimetal grant on one of ours).
        if (const std::uint8_t cb = CtlLayerBits(d->params); cb != 0)
        { s.deck_has_type_statics = true; s.deck_ctl_layers |= cb; }
        // P16: the other side's Pithing Needle / Karn prohibit this side's activations (in this side's own process).
        s.deck_act_statics |= ActStaticBits(d->params);
        // W3-CC: the other side's Confusion cross-side cards act here (CrossSideCard), and any of its cards can end up
        // under THIS side's control (an exchange, a steal): the deck gates their machinery needs here. Genesis Chamber
        // rides the enter-watcher stamp above (an enter watcher); Norin's walks need kCtlNorinWatch; a self-bouncer the
        // end-step sweep's gate; a taken Cityscape Leveler its attack-trigger gate.
        if (d->params.exile_self_on_any_cast_or_attack_return_next_end_step) { s.deck_ctl_layers |= GameState::kCtlNorinWatch; }
        if (d->params.endstep_return_self_to_hand != 0) { s.deck_has_endstep_self_sac = true; }
        if (d->params.attack_trigger_destroy_nonland_up_to_one) { s.deck_ctl_layers |= GameState::kCtlLevelerAttack; }
        if (d->params.nontoken_creature_enters_token_for_its_controller) { s.deck_has_creature_enter_watcher = true; }
        // W3-LDF: the other side reads this side's graveyard / hand: this side's turn view sends them (ZoneReadsOf).
        s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | (ZoneReadsOf(*d) & 0x7F));
    }
    // 8 RACK STAGE 2 B1 (ZoneSendsOwnOf; MTG_DUEL_BRIDGE_HAND_COUNT): THIS side's own cards whose projection in the other
    // state reads this side's zones (Ensnaring Bridge: its controller's hand count). Every call site arms a state that
    // still holds its whole list in its hidden zones and the battlefield (the game start after the mulligan, a scratch
    // import right after SetupGame), so the scan reads a deck constant. Skipped entirely with the lever off.
    if (BridgeHandCountOn())
    {
        std::uint8_t own = 0;
        auto scan = [&](const Card& c)
        {
            if (const CardDefinition* d = CardDatabase::Instance().LookupCached(c)) { own |= ZoneSendsOwnOf(*d); }
        };
        const Player& me = s.players[0];
        for (const Card& c : me.hand) { scan(c); }
        for (std::size_t i = 0; i < me.library.size(); ++i) { scan(me.library.RawAt(i)); }
        for (const Card& c : me.sideboard) { scan(c); }
        for (const Permanent& p : s.battlefield) { if (p.controller_index == 0) { scan(p.card); } }
        s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | (own & 0x7F));
    }
}

bool ReadsOpponentLibrary(const std::vector<Card>& mainboard)
{
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        const CardParams& p = d->params;
        if (p.spell_mill_opponent > 0 || p.landfall_mill_opponent > 0 || p.spell_exile_opponent_until_mv > 0
            || p.cycling_mill_opponent > 0 || p.attack_exile_defender_top > 0
            || p.tuck_to_library   // WP19e: the tuck's X is a depth in the owner's library
            // P26: Curse of Fool's Wisdom drains per projected draw in our lookahead; Curse of Unbinding reveals it.
            || p.curse_enchanted_player_draw_drain > 0 || p.upkeep_enchanted_player_reveal_until_creature_steal)
        { return true; }
        // W1-6 Drown in Dreams: its mill-X mode mills the opponent's library (the deck-out sizes X off it).
        for (const ModalMode mm : p.modal_modes) { if (mm == ModalMode::TargetPlayerMillsX) { return true; } }
    }
    return false;
}

// s9fix-rules item 1 (DuelChannel.h). The ways a card of this deck can come to hold an opposing permanent's abilities:
// an enter-as-copy replacement (CR 707.2: the copy has the copied object's abilities, its attack trigger included)
// and the modelled control changes (Archmage's Charm's mode, the exchange on enter, the tap-N steal, Curse of
// Unbinding's reveal). A steal route not listed here keeps the pre-fix behaviour (the stolen reader exiles nothing).
bool AcquiresOpposingAbilities(const std::vector<Card>& mainboard)
{
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr) { continue; }
        const CardParams& p = d->params;
        if (p.EntersAsCopy() || p.modal_steal_max_mv >= 0 || p.enters_exchange_control_shared_type
            || p.steal_tap_count > 0 || p.upkeep_enchanted_player_reveal_until_creature_steal)
        { return true; }
        for (const ModalMode mm : p.modal_modes) { if (mm == ModalMode::GainControlNonlandMvLe) { return true; } }
    }
    return false;
}

bool ReadsOpponentLibrary(const std::vector<Card>& mainboard, const std::vector<Card>& other_mainboard)
{
    return ReadsOpponentLibrary(mainboard)
        || (AcquiresOpposingAbilities(mainboard) && ReadsOpponentLibrary(other_mainboard));
}

bool HandRevealed(const GameState& s, int player)
{
    if (!revealed_hands::Any()) { return false; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != player && revealed_hands::RevealsOpponentHands(q.card)) { return true; }
    }
    return false;
}

bool ViewRevealsHand(const PublicView& v)
{
    if (!revealed_hands::Any()) { return false; }
    for (const PubPerm& pp : v.perms) { if (revealed_hands::RevealsOpponentHands(pp.perm.card)) { return true; } }
    return false;
}

void MarkRevealedHand(GameState& s, int player)
{
    if (!HandRevealed(s, player)) { return; }
    for (Card& c : s.players[static_cast<std::size_t>(player)].hand) { c.m_public_known = true; }
}

std::vector<Card> HiddenLibrary(const GameState& s, std::uint64_t seed)
{
    GameState model;
    const GameState* read = &s;
    if (t_nc_canon)
    {
        const std::vector<Card> faces = RealFaceDownCards(s, 0);
        if (!faces.empty())
        {
            model = s;
            SampleFaceDownHiddenCards(model, 0, seed, faces);
            read = &model;
        }
    }
    const Player& p = read->players[0];
    Library pool;
    // NC public card knowledge (t_nc_known, duel-nc.md 7.5 / 7.8): the hand cards the viewer KNOWS are not in the pool
    // the library is drawn from (they are in the hand), so only the unknown share of the hand is drawn off it.
    const bool revealed = t_nc_known && HandRevealed(s, 0);
    std::size_t unknown = 0;
    for (const Card& c : p.hand)
    {
        if (t_nc_known && (revealed || c.m_public_known || c.m_is_staged)) { continue; }
        pool.push_back(c);
        ++unknown;
    }
    for (std::size_t i = 0; i < p.library.size(); ++i) { pool.push_back(p.library.RawAt(i)); }
    pool.Shuffle(seed);
    for (std::size_t i = 0; i < unknown && !pool.empty(); ++i) { pool.DrawTop(); }   // the hand's unknown share
    std::vector<Card> out;
    out.reserve(pool.size());
    for (std::size_t i = 0; i < pool.size(); ++i)
    {
        Card c = pool.RawAt(i);
        c.m_number = kProjBase + c.m_number;
        out.push_back(std::move(c));
    }
    return out;
}

void CarryProjectedLibrary(const GameState& s, PublicView& v)
{
    const Library& lib = s.players[1].library;
    v.has_library = true;
    v.library.clear();
    v.library.reserve(lib.size());
    for (std::size_t i = 0; i < lib.size(); ++i) { v.library.push_back(lib.RawAt(i)); }
}

// The P/T `p`'s own side's lords give it that the receiving state re-applies LIVE (duel X-3b triage game 16): each such
// lord travels as its live twin carrying its plain lord static (CardDatabase's WP9 twins, "a PLAIN LORD's P/T"), so
// ComputeLordBonus there adds the bonus while the projected lord is on the battlefield and drops it the moment it leaves.
// Snapshot takes exactly this out of the baked modifiers. A lord that does not travel as a twin projection (a land, a
// face-down card, a cross-side card with its whole definition, a lord without a plain P/T twin) stays baked, as before;
// so does every bonus to an all-creature-types animation (the receiving board's match could differ).
static std::pair<int, int> LiveLordPT(const GameState& s, const Permanent& p, const Card& projected)
{
    std::pair<int, int> out{ 0, 0 };
    if (p.AnimatedAllTypes()) { return out; }
    for (const Permanent& lord : s.battlefield)
    {
        if (lord.controller_index != p.controller_index || lord.def_absent || lord.card.IsLand()) { continue; }
        const CardDefinition* ld = CardDatabase::Instance().LookupCached(lord.card);
        if (ld == nullptr || ld->duel_live_twin == nullptr || CrossSideCard(*ld)
            || !ld->params.face_down_real_name.empty()) { continue; }
        const CardDefinition& tw = *ld->duel_live_twin;
        if (!IsLordPermanent(tw) || (tw.params.power_bonus == 0 && tw.params.tough_bonus == 0)) { continue; }
        if (tw.params.lord_excludes_self && &lord == &p) { continue; }
        auto matches = [&tw](const Card& c)
        {
            if (tw.params.affects_all_creatures) { return true; }
            for (const std::string& sub : tw.params.subtypes_affected)
            { for (const std::string& cs : c.m_subtypes) { if (cs == sub) { return true; } } }
            return false;
        };
        // Both boards must agree: the owner counted it (p's live subtypes), the receiving board will (the projection's).
        if (!matches(p.card) || !matches(projected)) { continue; }
        out.first  += tw.params.power_bonus;
        out.second += tw.params.tough_bonus;
    }
    return out;
}

// S9FIX CYCGAP: Snapshot's per-permanent projection, also used alone by the addition counterfactual (DuelChannel.h).
PubPerm SnapshotPerm(const GameState& s, const Permanent& p, int me)
{
    PubPerm pp;
    Permanent& q = pp.perm;
    const bool creature = CreatureNow(p);
    std::optional<Card> printed;
    const Card* base = &p.card;
    const CardDefinition* own_def = CardDatabase::Instance().LookupCached(p.card);
    const bool face_down = own_def != nullptr && !own_def->params.face_down_real_name.empty();
    if (s.deck_has_type_statics)
    {
        printed.emplace(p.card);
        RestoreTypeStatics(*printed); // the receiving board re-applies its live statics
        base = &*printed;
    }
    // P15: a land that is a creature only through a type static (Living Plane; the restored printed copy is not a
    // creature) keeps the real-land projection: the receiving board holds the same Living Plane (a cross-side card)
    // and re-applies it, and the land keeps its land identity there (land destruction, nonbasic counts). Gated on
    // a Living Plane game, so Enchanted Evening's 0/0 land projections are unchanged.
    const bool lp_land = (s.deck_ctl_layers & GameState::kCtlLayerLandCreature) != 0 && p.card.IsLand()
                      && !p.is_animated && !base->IsCreature();
    if (p.card.IsLand() && (!creature || lp_land))
    {
        q.card = *base;   // a real land, as the passive opponent's lands are
        q.card.m_number = CrossNumber(p.card.m_number);   // W3-MODAL: a stolen card shows as its owner's own
    }
    else
    {
        const CardDefinition* pd = p.def_absent ? nullptr : own_def;
        const bool cross = pd != nullptr && CrossSideCard(*pd);   // E3: keeps its definition (see the header)
        // WP9 (R2-23): a conditional static the other side can change (Serra Ascendant's life, Heliod's / Daxos's
        // devotion) travels as the live twin, "<name> (opp)", and is re-evaluated in the other state (CR 611.3).
        const CardDefinition* twin = (!cross && pd != nullptr) ? pd->duel_live_twin : nullptr;
        Card c;
        c.m_name = face_down ? (p.card.m_public_known ? p.card.m_name.str() : "Face-down creature")
                 : cross ? p.card.m_name.str() : p.card.m_name.str() + " (opp)";
        c.RehashName();
        c.m_number         = CrossNumber(p.card.m_number);   // W3-MODAL (C8; == kProjBase + n without a steal)
        c.m_public_known   = face_down && p.card.m_public_known;
        c.m_type_mask      = base->m_type_mask;
        c.m_supertype_mask = base->m_supertype_mask;
        c.m_color_mask     = base->m_color_mask;
        c.m_mana_cost      = base->m_mana_cost;
        c.m_subtypes       = base->m_subtypes;
        // WP9 (R2-23). The live part as the OWNER's state evaluates it now; the projection's baked P/T leaves it out,
        // and the twin's reader adds back the other state's value (the same readers: ComputeLordBonus,
        // DynamicBaseToughness, EvasionOf, RefreshDevotionCreatures).
        bool pump_on = false;
        int live_tough = 0;
        if (twin != nullptr)
        {
            const CardParams& tp = twin->params;
            pump_on = tp.life_threshold_pump_life > 0
                   && s.players[static_cast<std::size_t>(p.controller_index)].life >= tp.life_threshold_pump_life;
            if (pump_on) { live_tough += tp.life_threshold_pump_tough; }
            if (!tp.toughness_equals_devotion_color.empty())
            { live_tough += DevotionTo(s, p.controller_index, tp.toughness_equals_devotion_color); }
        }
        if (creature)
        {
            const int live_power = pump_on ? twin->params.life_threshold_pump_power : 0;
            // A twin may bake below 1 (Daxos's printed toughness is 0): the other state's live part keeps it alive.
            // P14: a Curse on this creature's controller (Curse of Death's Hold, PlayerCursePT) is re-applied LIVE
            // by the Curse's own projection in the receiving state (CrossSideCard keeps its definition), so it is
            // taken back OUT of the baked P/T here -- the live twin's / type statics' rule -- or the receiving
            // state would count it twice. {0, 0} for every deck without a player Aura.
            const std::pair<int, int> curse = PlayerCursePT(s, p.controller_index);
            const int lethal_t = twin != nullptr ? std::max(0, LethalToughness(p, s) - curse.second)
                                                 : std::max(1, LethalToughness(p, s) - curse.second);
            if (s.deck_has_type_statics)
            {
                if (p.is_animated) { c.AddType(CardType::Creature); }
                // WP5b. The projection's P/T is its PRINTED base plus the 7c/7d modifiers its owner observes
                // (lords, anthems, counters, Equipment): the owner's own 7b overwrite (an Opalescence applying in
                // the owner's state) is taken back out, because the receiving board re-applies its live statics
                // (RefreshTypeStatics keeps a projection's modifiers on top of the mana-value base). The modifiers
                // live in the BASE, never in temp_power_bonus / temp_tough_bonus: those are until-end-of-turn
                // fields and every cleanup in the receiving state zeroes them. WP5 carried the modifiers there,
                // so inside a side's lookahead each opposing lord / anthem / counter bonus vanished at the first
                // simulated cleanup, before the opponent's notional attack (LookaheadOpponentCombat): Merfolk's
                // lord-pumped team attacked at printed size, so Enchanted Evening's search took lines that die
                // to the real attack (duel-wp5b, Merfolk e000_g03n). With no 7b at the owner this is exactly the
                // pre-WP5 baked value (max(0, power), max(1, toughness)) less the owner's until-end-of-turn pumps.
                // Those pumps (prowess, firebreathing, Giant Growth: the owner's temp_*_bonus) DO end at a
                // cleanup, so they -- and only they -- travel in the projection's temp fields. A live twin's
                // live part (WP9) is left out of the modifiers too.
                // A lord that travels live (LiveLordPT) is re-applied by the receiving board: out of the base too.
                const std::pair<int, int> lord_live = LiveLordPT(s, p, *base);
                const int mod_p = std::max(0, CombatPowerOf(p, s) - curse.first) - p.card.m_power.value_or(0)
                                - p.temp_power_bonus - live_power - lord_live.first;
                const int mod_t = lethal_t - p.card.m_toughness.value_or(0) - p.temp_tough_bonus - live_tough
                                - lord_live.second;
                if (base->m_power.has_value() || mod_p != 0)     { c.m_power = base->m_power.value_or(0) + mod_p; }
                if (base->m_toughness.has_value() || mod_t != 0) { c.m_toughness = base->m_toughness.value_or(0) + mod_t; }
                q.temp_power_bonus = p.temp_power_bonus;
                q.temp_tough_bonus = p.temp_tough_bonus;
            }
            else
            {
                c.AddType(CardType::Creature);
                const std::pair<int, int> lord_live = LiveLordPT(s, p, *base);   // re-applied there (see above)
                c.m_power     = std::max(0, CombatPowerOf(p, s) - curse.first - live_power - lord_live.first);
                c.m_toughness = twin != nullptr ? std::max(0, lethal_t - live_tough - lord_live.second)
                              : lord_live.second != 0 ? std::max(0, lethal_t - lord_live.second) : lethal_t;
            }
            bool flying = ctrlblock::HasFlying(p, s);
            if (flying && pump_on && (twin->params.life_threshold_pump_evasion & CardParams::kEvFlying) != 0)
            {
                Permanent q0 = p;
                q0.def_absent = true;   // EvasionOf without the creature's own statics: the pump's flying is live
                flying = ctrlblock::HasFlying(q0, s);
            }
            if (flying)                              { c.AddKeyword(Keyword::Flying); }
            if (ctrlblock::HasReach(p, s))           { c.AddKeyword(Keyword::Reach); }
            if (ctrlblock::HasTrample(p, s))         { c.AddKeyword(Keyword::Trample); }
            if (ctrlblock::HasMenace(p, s))          { c.AddKeyword(Keyword::Menace); }
            if (CreatureHasDoubleStrike(p, s))       { c.AddKeyword(Keyword::DoubleStrike); }
            else if (CreatureHasFirstStrike(p, s))   { c.AddKeyword(Keyword::FirstStrike); }
            if (CreatureHasDeathtouch(p, s))         { c.AddKeyword(Keyword::Deathtouch); }
            if (CreatureHasLifelink(p, s))           { c.AddKeyword(Keyword::Lifelink); }
            // The responder casts instants in this state during the active side's turn.
            // Keep prowess so that cast-time triggers pump this live projection.
            if (p.card.HasKeyword(Keyword::Prowess))  { c.AddKeyword(Keyword::Prowess); }
        }
        else if (twin != nullptr && twin->params.creature_requires_devotion > 0)
        {
            // A devotion god that is not a creature now: printed P/T, for the moment the other state's devotion makes
            // it one (RefreshDevotionCreatures toggles the type, never the P/T).
            c.m_power     = twin->card.m_power;
            c.m_toughness = twin->card.m_toughness;
        }
        // The keyword only (printed, counter threshold, until end of turn). A lord's grant (Knight Exemplar) is NOT
        // baked: the projected lord's live twin grants it (CreatureKeywordFromLord), so it ends when the lord leaves.
        if (p.HasKeyword(Keyword::Indestructible)) { c.AddKeyword(Keyword::Indestructible); }
        if (p.HasKeyword(Keyword::Hexproof))       { c.AddKeyword(Keyword::Hexproof); }
        q.card = c;
        // No definition (unless whitelisted): no triggered, activated or static abilities here. A live twin's
        // definition holds only its conditional statics (WP9).
        q.def_absent = !cross && twin == nullptr;
        // WP-B item 1 (CR 702.16b): "protection from spells that are one or more colors" (Emrakul) is a static the
        // other side must see -- its own-turn Force of Vigor may not target it. The projection has no definition,
        // so it travels as a tag (ProtectedFromSource reads it).
        if (pd != nullptr && pd->params.protection_from_colored_spells)
        { q.card.AddKeyword(Keyword::ProtectionFromColoredSpells); }
    }
    // SHROUD (CR 702.18a) as the owner's state computes it -- Lightning Greaves on a creature, Sterling Grove's grant
    // on every other enchantment of its controller (under Enchanted Evening: every permanent, lands included), a
    // shroud Aura on a land -- is baked as HEXPROOF: the projection has no definition and no attachments here, so
    // PermanentHasShroud cannot see the grant, and to the other side (the only one that ever targets a projection;
    // its controller takes no action in this state) shroud and hexproof are the same restriction. The control
    // replay's precedent (ControlInject: GroveShroudHolds writes Grove's shroud as hexproof). Before this the
    // projection was targetable. (duel-fov-audit.md, defect C.)
    if (PermanentHasShroud(p, s)) { q.card.AddKeyword(Keyword::Hexproof); }
    // WP6 (R2-29): a Phantasmal Image copy keeps its printed name, so its "becomes the target -> sacrifice"
    // exception fires when the other side targets the projection (SacrificeTargetedImageCopy).
    if (!face_down) { q.copy_printed_name = p.copy_printed_name; }
    q.controller_index  = 1;
    q.owner_index       = 1;
    q.tapped            = p.tapped;
    q.is_token          = p.is_token;
    q.fade_counters     = p.fade_counters; // public Wave resource, used by the defender's projected leaf
    // set7 fix (burn group item 4): an Aether Vial's charge counters are public (CR 122.1) and say which creature it
    // can put at instant speed -- the attacker's Vial-ambush model reads them (dueldef::AddVialAmbushBlockers).
    // Carried only with that model on (MTG_DUEL_VIAL_AMBUSH, DEFAULT OFF), so every projection is unchanged without it.
    if (dueldef::VialAmbushOn()) { q.charge_counters = p.charge_counters; }
    // Gorgons: MONSTROUS is public (CR 701.37b); the responder's off-turn menu reads it off the projection too (no
    // second monstrosity in a later window of the same turn). false for every other permanent.
    q.monstrous         = p.monstrous;
    // Gorgons (Vraska the Unseen +1): the deterrent is public and lasts through the OTHER side's turn -- its attack
    // search (ResolveCombatDamage on its own state) reads the bit off this projection (def_absent: never the def).
    q.walker_dmg_destroys = p.walker_dmg_destroys;
    // Gorgons (Xathrid Gorgon): PETRIFIED is public and indefinite. The projection card is built from the printed base
    // (colour, types, no Defender), so the bit travels and the receiving state's type-statics refresh applies layers
    // 4 / 5 / 6 there (Project refreshes when a projection arrives petrified); the P16 chokepoints read the bit
    // directly. The counter count travels too (TotalCountersOn).
    q.petrified              = p.petrified;
    q.petrification_counters = p.petrification_counters;
    // R2-33: a planeswalker's loyalty is public and is what the other side attacks / burns; before this a projected
    // walker had loyalty 0, so one point of damage there killed the real one (Diff sent its death).
    q.loyalty           = p.loyalty;
    q.entered_this_turn = false;
    // Tezzeret, Betrayer of Flesh -2: the permanent animation is a per-object grant the receiving board re-applies
    // through its own type-statics refresh (layer 4 Creature + 7b base 4/4 over the projection's modifiers), so the
    // other side blocks, attacks into and sweeps our animated artifact as the 4/4 it is. The projection is unstamped
    // (newest), like a P15 projection new at a handoff.
    q.tez_animated_44   = p.tez_animated_44;
    // WP8 (R2-20, R2-49): what this permanent does to a LAND, in the viewer's numbering (an own number n is
    // kProjBase+n there; a projection kProjBase+n is the viewer's own n). A land Aura keeps its host; a Spreading
    // Seas on a land and a kicked Tide Shaper's link carry islandize_target, which LandTypeChangedToIsland reads
    // without the (absent) definition. A land's own until-end-of-turn mark is not carried.
    {
        auto cross = [](int x) { return x >= kProjBase ? x - kProjBase : kProjBase + x; };
        if (p.islandize_target != 0 && p.islandize_target != p.card.m_number)
        { q.islandize_target = cross(p.islandize_target); }
        // WK-D1: Dauntless Bodyguard's chosen creature, so the other side's keys tell which body its sacrifice can save.
        // Projections are def_absent and controller 1 there, so no Bodyguard reader (LiveGuards) acts on it.
        if (p.guard_chosen != 0) { q.guard_chosen = cross(p.guard_chosen); }
        if (p.aura_attached_to != 0)
        {
            const int hi = FindBf(s, p.aura_attached_to);
            if (hi >= 0 && s.battlefield[static_cast<std::size_t>(hi)].card.IsLand())
            {
                q.aura_attached_to = cross(p.aura_attached_to);
                const CardDefinition* ad = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
                if (ad != nullptr && ad->params.land_aura_sets_island) { q.islandize_target = q.aura_attached_to; }
            }
        }
    }
    // P14: an "Enchant player" Aura's attached player, mapped into the receiving state's numbering: the owner
    // (`me`, the projection's controller there) becomes player 1, the other side player 0.
    {
        const int ep = EnchantedPlayerOf(p);
        if (ep >= 0) { q.chosen_player = static_cast<int8_t>(ep == me ? 1 : 0); }
    }
    return pp;
}

PublicView Snapshot(const GameState& s)
{
    PublicView v;
    const int me = s.active_player_index;
    v.life   = s.players[static_cast<std::size_t>(me)].life;
    v.poison = s.players[static_cast<std::size_t>(me)].poison_counters;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me) { continue; }
        v.perms.push_back(SnapshotPerm(s, p, me));
    }
    return v;
}

// S9FIX CYCGAP (Gap B, DuelChannel.h "THE ADDITION COUNTERFACTUAL"): which of our permanents a line's addition read covers.
bool FcAddEligible(const Permanent& p)
{
    if (p.controller_index != 0 || p.is_token || p.card.IsLand() || IsProjection(p.card.m_number)) { return false; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr || d->card.IsCreature() || d->card.IsLand()) { return false; }   // PRINTED: an animated one counts
    return !IsAuraDef(d->params);
}

// S10FIX MERFOLK item 2 (DuelChannel.h FcAddCounted): a creature addition the forecast side's list counts.
bool FcAddCountedOn()
{
    static const bool on = EnvOn("MTG_DUEL_FC_ADD_COUNTED", true);   // DEFAULT ON; =0 disables
    return on;
}
bool FcAddCounted(const Permanent& p, const std::vector<std::string>& counted)
{
    if (counted.empty() || p.controller_index != 0 || p.is_token || IsProjection(p.card.m_number)) { return false; }
    if (!p.card.IsCreature()) { return false; }   // as it is now: a copy carries the copied card's types
    for (const std::string& sub : counted) { if (CardHasSubtype(p.card, sub)) { return true; } }
    return false;
}
std::vector<std::string> FcAddCountedSubtypes(const std::vector<Card>* main, const std::vector<Card>* side)
{
    std::vector<std::string> out;
    auto scan = [&out](const std::vector<Card>* list)
    {
        if (list == nullptr) { return; }
        for (const Card& c : *list)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->params.mana_per_creature_count_all || d->params.mana_per_creature_subtype.empty())
            { continue; }
            if (std::find(out.begin(), out.end(), d->params.mana_per_creature_subtype) == out.end())
            { out.push_back(d->params.mana_per_creature_subtype); }
        }
    };
    scan(main);
    scan(side);
    std::sort(out.begin(), out.end());
    return out;
}

// Everything SnapshotPerm writes that the forecast side's state can read, hashed (FNV-1a), 24 bits. Two lines whose
// projections differ get different set keys, so the cached game is a pure function of its key whichever line (and
// thread) reached it first.
int FcAddKey(const Permanent& q)
{
    std::uint64_t h = 1469598103934665603ULL;
    auto mix = [&h](std::uint64_t v)
    {
        for (int i = 0; i < 8; ++i) { h ^= (v >> (8 * i)) & 0xFFu; h *= 1099511628211ULL; }
    };
    for (const char ch : q.card.m_name.str()) { mix(static_cast<unsigned char>(ch)); }
    mix(q.card.m_type_mask);
    mix(q.card.m_supertype_mask);
    mix(q.card.m_color_mask);
    mix(q.card.m_keyword_mask);
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.card.m_power.value_or(-999))));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.card.m_toughness.value_or(-999))));
    mix(q.card.m_public_known ? 1u : 0u);
    for (const char ch : q.copy_printed_name.str()) { mix(static_cast<unsigned char>(ch)); }
    mix((q.def_absent ? 1u : 0u) | (q.tapped ? 2u : 0u) | (q.monstrous ? 4u : 0u) | (q.petrified ? 8u : 0u)
        | (q.walker_dmg_destroys ? 16u : 0u) | (q.tez_animated_44 ? 32u : 0u) | (q.is_token ? 64u : 0u));
    mix(static_cast<std::uint64_t>(q.petrification_counters));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.fade_counters)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.loyalty)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.charge_counters)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.temp_power_bonus)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.temp_tough_bonus)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.islandize_target)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.aura_attached_to)));
    mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(q.chosen_player)));
    if (q.guard_chosen != 0) { mix(0x6A2D00000000ull ^ static_cast<std::uint64_t>(static_cast<std::int64_t>(q.guard_chosen))); }   // WK-D1
    return static_cast<int>(h & 0xFFFFFFu);
}

int InsertForecastAdditions(GameState& st, const std::vector<ForecastRemoval>& adds, int at)
{
    int n = 0;
    for (const ForecastRemoval& r : adds)
    {
        if (r.dest != 8 || r.at != at || !r.add) { continue; }
        if (FindBf(st, r.add->card.m_number) >= 0) { continue; }   // already there (never expected: a set holds it once)
        st.battlefield.push_back(*r.add);
        ++n;
    }
    // Under the forecast side's type statics (Opalescence, Enchanted Evening) the projection is what that board makes
    // it (Snapshot sends the printed base for exactly this reason).
    if (n > 0 && st.deck_has_type_statics) { RefreshTypeStatics(st); }
    return n;
}

// addcf-bound (DuelChannel.h "THE BLIND FOLD"; logs/duel/addcf-bound.md). THE FORECAST SIDE'S REVIEWED BLIND LIST: cards
// none of whose abilities, as implemented, can target, count, destroy, exile, bounce, tap, sacrifice-force, copy or take
// control of an opponent's noncreature, nonland, non-planeswalker permanent, nor read one by name. Each card was
// reviewed against its cards.json oracle text and parameters (the record lists them); a card not on the list FAILS
// CLOSED (the whole list is not blind, and every addition is replayed). Keep a card here only while that stays true: a
// new mode that can hit an artifact or enchantment (or an "any permanent" target) takes it off.
//   Midrange Burn: the burn is creature / player / planeswalker only (targeting "any" / "multi": AIEngine's Targeting::Any
//   enumerates the opponent's face and its creatures / walkers), Price of Progress counts nonbasic LANDS, Chandra's
//   abilities hit a creature or the opponent, Chandra's Incinerator a creature or planeswalker, Fireblast sacrifices our
//   own Mountains, Fiery Islet / Light Up the Stage / Swiftspear act on our own cards.
//   Merfolk Turns: Dockhand / Tidal Warrior target LANDS, Douser / Sovereign / Rogue's Passage target CREATURES, Greaves
//   equips our own creature, Seahunter / Vial / Mihail / Banneret / Svyelun / Prophets / Pilgrimage / Three Tree City /
//   Cavern act on our own cards and creatures, Sol Ring / Island make mana.
bool FcAddBlindCard(const std::string& name)
{
    static const std::set<std::string> kBlind = {
        // Midrange Burn
        "Chain Lightning", "Chandra's Incinerator", "Chandra, Torch of Defiance", "Fiery Islet", "Fireblast",
        "Grim Lavamancer", "Light Up the Stage", "Lightning Bolt", "Magma Jet", "Monastery Swiftspear", "Mountain",
        "Price of Progress", "Rift Bolt", "Searing Blaze", "Skewer the Critics",
        // Merfolk Turns
        "Aether Vial", "Cavern of Souls", "Deeproot Pilgrimage", "Emperor Mihail II", "Island", "Lightning Greaves",
        "Merfolk Sovereign", "Rishadan Dockhand", "Rogue's Passage", "Seahunter", "Silvergill Douser", "Sol Ring",
        "Stonybrook Banneret", "Svyelun of Sea and Sky", "Three Tree City", "Tidal Warrior", "Wanderwine Prophets" };
    return kBlind.count(name) != 0;
}

bool FcAddBlindPremise(const GameState& st0, const std::vector<Card>* main, const std::vector<Card>* side)
{
    if (main == nullptr || main->empty()) { return false; }   // the list is not known: fail closed
    for (const Card& c : *main) { if (!FcAddBlindCard(c.m_name.str())) { return false; } }
    if (side != nullptr) { for (const Card& c : *side) { if (!FcAddBlindCard(c.m_name.str())) { return false; } } }
    if (!st0.duel_lent.empty()) { return false; }   // a card of ours under its control (W3-MODAL): not on the list
    for (const Permanent& p : st0.battlefield)
    {
        // Nothing there may carry a type-statics mark or a per-object type grant: an addition must stay what it was printed.
        if (p.card.m_ts_mask != 0 || p.coated_artifact_eot || p.mv_animated_p0 || p.mv_animated_p1 || p.tez_animated_44
            || p.petrified) { return false; }
        if (p.controller_index == 0)
        {
            // Its own permanents: on the list (a token is its creator's, reviewed with it; a stolen projection of ours
            // carries an "(opp)" name, which is on no list).
            if (!p.is_token && !FcAddBlindCard(p.card.m_name.str())) { return false; }
            continue;
        }
        // Ours there. A nonland permanent must be a vanilla projection: a live twin (Heliod's devotion counts an
        // addition's pips, CR 700.5) or a cross-side card keeps a definition that may read the board.
        if (!p.card.IsLand() && !p.def_absent) { return false; }
        if (p.def_absent) { continue; }
        // A real land of ours (Snapshot sends lands with their definition): no type static (Urborg, Yavimaya, Living
        // Plane's land half) -- caught below as well, through the stamp-independent definition read.
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && (d->params.static_all_permanents_enchantments
                             || d->params.static_animate_other_nonaura_enchantments_mv || CtlLayerBits(d->params) != 0))
        { return false; }
    }
    const TypeStaticsPresent ts = TypeStaticsOnBattlefield(st0);
    return !ts.ee && ts.opals == 0 && !ts.AnyP15();
}

bool FcAddInert(const Permanent& real, const Permanent& proj)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(real.card);
    if (d == nullptr || !d->duel_add_inert || CrossSideCard(*d) || d->duel_live_twin != nullptr) { return false; }
    if (real.is_token || proj.is_token || !proj.def_absent || CreatureNow(real) || CreatureNow(proj)) { return false; }
    const Card& c = proj.card;
    if (c.IsLand() || c.HasType(CardType::Planeswalker) || c.HasType(CardType::Battle)
        || c.HasType(CardType::Instant) || c.HasType(CardType::Sorcery)) { return false; }
    if (!c.HasType(CardType::Artifact) && !c.IsEnchantment()) { return false; }
    // A public resource another state reads off the projection (DuelChannel.cpp SnapshotPerm's carried fields).
    if (proj.fade_counters != 0 || proj.charge_counters != 0 || proj.loyalty != 0 || proj.petrified
        || proj.petrification_counters != 0 || proj.monstrous || proj.walker_dmg_destroys || proj.tez_animated_44
        || proj.islandize_target != 0 || proj.aura_attached_to != 0 || proj.chosen_player >= 0 || proj.guard_chosen != 0
        || !proj.copy_printed_name.empty()) { return false; }
    // The one printed-name PREFIX reader of the other state (LaBoard, the Wave responders): never inert.
    if (real.card.m_name.str().rfind("Parallax Wave", 0) == 0) { return false; }
    return true;
}

Given Project(GameState& s, const PublicView& v)
{
    // P15: the 7b TIMESTAMPS of the old view's projections (Permanent::ts_stamp, this side's clock), by number, so a
    // projection that is still there keeps its place in the 7b order; a new one is stamped at the refresh below, i.e. at
    // its arrival -- after this side's last turn, before its next (see NextTypeStaticStamp). Empty in every game
    // without a 1/1-kind 7b source (nothing is ever stamped there).
    std::vector<std::pair<int, std::uint16_t>> p15_stamps;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 1 && p.ts_stamp != 0) { p15_stamps.emplace_back(p.card.m_number, p.ts_stamp); } }
    // Out with the old view: every foreign permanent, and every projection card left behind in a zone by the turn
    // that just ended (its owner's state is authoritative for where it went).
    // W3-MODAL (C8): except our OWN nontoken permanent the other side took control of (a steal by its response): it is
    // not the view, and it stays until Apply lends it (LendGiven) -- a mid-turn Project (the end-step sync) comes
    // before the Diff that tells the taker, so lending here could lose the message.
    (void)PruneLentHome(s);   // W3-CC: a lent card that came home on our last turn is no longer lent
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [&s](const Permanent& p)
                                       {
                                           // (a view projection of our LENT card carries our own number: also the view)
                                           return p.controller_index == 1
                                               && (IsProjection(p.card.m_number) || p.is_token
                                                   || LentIndex(s, p.card.m_number) >= 0);
                                       }),
                        s.battlefield.end());
    EraseProjections(s.players[1].graveyard);
    EraseProjections(s.players[1].hand);
    for (const Permanent& l : s.duel_lent) { EraseLentGhosts(s, l.card.m_number); }   // W3-MODAL (C8)
    Given g;
    // Gorgons (Reaper of the Wilds' hexproof answer): a projection card parked in our exile LINKED to one of our sources
    // (a Wave exile's owner-side `pay`: EnchantedEveningDuel OppExileOption -> ParkLinked) whose real permanent the view
    // still shows on the other side's battlefield was NOT exiled there: the activation did nothing on resolution because
    // its target had become illegal (CR 608.2b), after the owner-side park was queued. It goes (and its source's link
    // digest is restamped), or the source leaving would return it as a second body. A real linked exile is never on the
    // other side's battlefield, so every other game is unchanged.
    {
        std::vector<int> restamp;
        s.exile.erase(std::remove_if(s.exile.begin(), s.exile.end(), [&](const Card& c)
                      {
                          if (!OwnLinked(c)) { return false; }
                          const bool live = std::any_of(v.perms.begin(), v.perms.end(), [&](const PubPerm& pp)
                                                        { return pp.perm.card.m_number == c.m_number; });
                          if (live) { restamp.push_back(ExileUntilLeavesSource(c)); }
                          return live;
                      }), s.exile.end());
        for (int src : restamp) { RestampFadeExileLinks(s, src); }
    }
    // E10: a projection card linked to one of our own sources (our Wave / O-Ring exiled it until it leaves) stays: if
    // that source leaves on our turn, the card comes back here as the owner's body. Every other projection card goes.
    s.exile.erase(std::remove_if(s.exile.begin(), s.exile.end(),
                                 [](const Card& c) { return IsProjection(c.m_number) && !OwnLinked(c) && !OwnExiledWith(c); }),
                  s.exile.end());
    for (const Card& c : s.exile) { if (OwnLinked(c)) { g.linked.emplace_back(c.m_number, ExileUntilLeavesSource(c)); } }
    for (const Card& c : s.exile) { if (OwnExiledWith(c)) { g.exiled_with.push_back(c.m_number); } }   // Gorgons (Sisters)
    g.life   = v.life;
    g.poison = v.poison;
    s.players[1].life            = v.life;
    s.players[1].poison_counters = v.poison;
    // WP8 (R2-20): an Island mark the last Apply put on one of our lands ends here: from now on the projected source
    // (Seas / Tide Shaper, pushed below) carries it, and only while it is on the other side's battlefield. No other
    // own-land self-mark is live at a turn start (they end at cleanup, GameEngine's end-of-turn reset).
    for (Permanent& p : s.battlefield)
    {
        if (p.controller_index == 0 && p.card.IsLand() && p.islandize_target == p.card.m_number) { p.islandize_target = 0; }
    }
    for (const PubPerm& pp : v.perms)
    {
        s.battlefield.push_back(pp.perm);
        for (const auto& [num, st] : p15_stamps)   // P15: keep a surviving projection's 7b timestamp
        { if (num == pp.perm.card.m_number) { s.battlefield.back().ts_stamp = st; break; } }
        g.perms.emplace_back(pp.perm.card.m_number, pp.perm.tapped);
        // Gorgons (Xathrid): the petrify baseline Diff measures from.
        if (pp.perm.petrified) { g.petrified.emplace_back(pp.perm.card.m_number, static_cast<int>(pp.perm.petrification_counters)); }
        if (pp.perm.islandize_target != 0) { s.deck_has_islandize = true; }   // a stamp: true is always sound
        // An Image can copy Incinerator even when the opponent's deck has no printed copy.
        // Its projected trigger needs damage history on this active side.
        const CardDefinition* projected_def = CardDatabase::Instance().LookupCached(pp.perm.card);
        // Harbinger of the Seas on the other side makes OUR nonbasic lands Islands too (a stamp: true is always sound).
        if (projected_def != nullptr && projected_def->params.nonbasic_lands_are_islands) { s.deck_has_islandize = true; }
        // Naban on the other side doubles only ITS controller's triggers, but a stamp: true is always sound.
        if (projected_def != nullptr && !projected_def->params.etb_trigger_doubler_subtype.empty())
        { s.deck_has_etb_doubler = true; }
        if (projected_def != nullptr && projected_def->params.incinerator_damage_trigger)
        { s.deck_tracks_noncombat_damage = true; }
        // WP9 (R2-23): a devotion god's live twin needs RefreshDevotionCreatures here (the stamp's default is true).
        if (!pp.perm.def_absent)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(pp.perm.card);
            if (d != nullptr && d->params.creature_requires_devotion > 0) { s.deck_has_devotion_creature = true; }
        }
    }
    // W3-CC: our LENT cards' views are our real cards (their abilities act on our turn; a departure goes to our zone).
    if (HydrateLentViews(s) > 0 && s.deck_has_type_statics) { RefreshTypeStatics(s); }
    // Gorgons (Xathrid Gorgon): a projection arriving petrified gets its layers 4 / 5 / 6 here (its card is the printed
    // base). Only when one exists -> every other game is unchanged.
    else if (!g.petrified.empty() && s.deck_has_type_statics) { RefreshTypeStatics(s); }
    // W3-MODAL (C8): the other side's permanents we control (Diff reports each one that leaves).
    for (const Permanent& p : s.battlefield) { if (StolenHere(p)) { g.stolen.push_back(p.card.m_number); } }
    // WP8 (R2-16): the other side searched since our last turn.
    s.duel_opp_searched = v.searched;
    // E10 safety net: a linked source of the other side that is gone from the view. The card came back during the other
    // side's turn, so its until-end-of-turn effects end with that turn (VERIFY8 bug 2; see the end of Apply).
    // (WP5b: a projection's observed 7c/7d modifiers are in its base P/T -- see Snapshot -- so this reset leaves them.)
    if (ReturnUnlinked(s) > 0) { EotWindowEndOfTurnReset(s); }
    // WP8 (R2-20): which projected lands are Islands here now (our Seas / Tide Shaper): Diff reports the changes.
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == 1 && p.card.IsLand() && IsProjection(p.card.m_number) && LandTypeChangedToIsland(s, p))
        { g.island.push_back(p.card.m_number); }
        // R2-33: each projected walker's loyalty here, the baseline Diff's Loyalty message is measured from.
        if (p.controller_index == 1 && IsProjection(p.card.m_number) && p.card.HasType(CardType::Planeswalker))
        { g.loyalty.emplace_back(p.card.m_number, p.loyalty); }
    }
    // E8: the other side's library (empty unless the view carries one): the deck-out gate is live with it.
    s.players[1].library = Library{};
    s.opponent_decked = false;
    s.duel_until_mv_runs = 0;
    s.duel_guide_reveals = 0;   // WP-B item 3
    s.duel_reaper_scries = 0;   // Gorgons: Reaper of the Wilds' deaths seen by the projection (Diff's DeathScry)
    s.duel_leaves.clear();   // R2-17: this turn's leave causes start empty
    s.duel_life.clear();     // WP7: this turn's life events start empty
    s.duel_until_mv_threshold = 0;
    s.duel_until_mv_cards = 0;
    if (v.has_library)
    {
        for (const Card& c : v.library) { s.players[1].library.push_back(c); g.library.push_back(c.m_number); }
        s.opponent_library_dealt = true;
    }
    // W3-LDF ZONE VIEW (DuelChannel.h "OPPONENT ZONES ON THE WIRE"): the other side's graveyard, hand (known + a sample)
    // and the rest of its unseen pool as an unordered library (unless the view already carries the E8 library), and its
    // crossing emblems. Without a zone view (every duel without a zone-reading card) nothing here changes the state.
    s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones & ~kZoneRecvHand);
    s.duel_zone_ops.clear();
    if (!v.emblems.empty()) { ProjectEmblems(s.players[1], v.emblems); g.emblems = v.emblems; }
    if (v.has_zones)
    {
        for (const Card& c : v.graveyard) { s.players[1].graveyard.push_back(c); g.graveyard.push_back(c.m_number); }
        if (!v.hand.empty() || !v.unseen.empty())
        {
            if (!v.has_library)
            {
                for (const Card& c : v.hand) { s.players[1].hand.push_back(c); }
                for (const Card& c : v.unseen) { s.players[1].library.push_back(c); }
            }
            else
            {
                // W3-LDF review: the E8 library (HiddenLibrary) is ITS OWN determinisation of the same hidden pool, so
                // the view's sampled hand may hold cards that library holds too. Keep the hidden multiset exact: the
                // hand is the known cards plus the pool cards the E8 library left out (view order: hand, then unseen),
                // up to the view's hand size. Deterministic in the view, so both routes agree.
                std::vector<int> lib;
                for (const Card& c : v.library) { lib.push_back(c.m_number); }
                std::sort(lib.begin(), lib.end());
                auto in_lib = [&](int n) { return std::binary_search(lib.begin(), lib.end(), n); };
                std::vector<Card>& hand = s.players[1].hand;
                const std::size_t want = static_cast<std::size_t>(std::max(0, v.hand_n));
                for (const Card& c : v.hand) { if (c.m_public_known && !in_lib(c.m_number)) { hand.push_back(c); } }
                for (const Card& c : v.hand)
                { if (hand.size() < want && !c.m_public_known && !in_lib(c.m_number)) { hand.push_back(c); } }
                for (const Card& c : v.unseen)
                { if (hand.size() < want && !in_lib(c.m_number)) { hand.push_back(c); } }
            }
            for (const Card& c : s.players[1].hand) { if (IsProjection(c.m_number)) { g.zone_hand.push_back(c.m_number); } }
            s.duel_send_zones = static_cast<std::uint8_t>(s.duel_send_zones | kZoneRecvHand);
        }
    }
    if (s.deck_has_type_statics)
    { RefreshTypeStatics(s); } // the next side can act at a response window before its turn-start SBA
    return g;
}

void ParkLinked(GameState& s, int source, Card proj)
{
    proj.m_is_staged     = false;
    proj.m_staged_expiry = kExileUntilLeavesBase - (2 * source + 1);
    s.exile.push_back(std::move(proj));
    RestampFadeExileLinks(s, source);
}

bool LinkOwnerExile(GameState& s, int number, int source)
{
    for (std::size_t i = s.exile.size(); i-- > 0; )
    {
        Card& c = s.exile[i];
        if (c.m_number != number) { continue; }
        c.m_is_staged     = false;
        c.m_staged_expiry = kExileUntilLeavesBase - (2 * (kProjBase + source) + (s.active_player_index & 1));
        return true;
    }
    return false;
}

int ReturnUnlinked(GameState& s)
{
    int n = 0;
    for (std::size_t i = 0; i < s.exile.size(); )
    {
        const Card& c = s.exile[i];
        if (!ForeignLinked(c) || FindBf(s, ExileUntilLeavesSource(c)) >= 0) { ++i; continue; }
        g_duel_quiet_entrant = c.m_number;   // WP6: it returned in the exiler's state, where its watchers saw it
        ReturnOwnerCard(s, i, "exiled until a source left (it is gone)");
        g_duel_quiet_entrant = 0;
        ++n;
    }
    return n;
}

// S10FIX-RULES item 1: the net life change a slice of events accounts for (ReplayLife's `covered`).
static int CoveredBy(const std::vector<DuelLifeEv>& ev, std::size_t b, std::size_t e)
{
    int c = 0;
    for (std::size_t i = b; i < e; ++i)
    {
        if (ev[i].kind == DuelLifeEv::Damage) { c -= ev[i].amount; }
        else if (ev[i].kind == DuelLifeEv::Gain) { c += ev[i].amount; }
    }
    return c;
}

std::vector<DuelLifeEv> RealLifeEvents(const std::vector<DuelLifeEv>& rec)
{
    std::vector<DuelLifeEv> out;
    for (const DuelLifeEv& e : rec)
    { if (e.kind != DuelLifeEv::BfSnap && e.kind != DuelLifeEv::BfNum) { out.push_back(e); } }
    return out;
}

int LifeEventsBeforeLeave(const std::vector<DuelLifeEv>& rec, int num)
{
    int real = 0;
    bool have_snap = false, present = true;
    for (std::size_t i = 0; i < rec.size(); ++i)
    {
        const DuelLifeEv& e = rec[i];
        if (e.kind == DuelLifeEv::BfSnap)
        {
            have_snap = true;
            present = false;
            const std::size_t n = static_cast<std::size_t>(std::max(0, e.amount));
            for (std::size_t k = 1; k <= n && i + k < rec.size(); ++k)
            { if (rec[i + k].kind == DuelLifeEv::BfNum && rec[i + k].amount == num) { present = true; } }
            continue;
        }
        if (e.kind == DuelLifeEv::BfNum) { continue; }
        if (have_snap && !present) { return real; }   // this event happened after `num` had left
        ++real;
    }
    return real;
}

void OrderLeavesBeforeLife(std::vector<Msg>& out, int life_at, const std::vector<LeaveSpan>& leaves,
                           const std::vector<DuelLifeEv>& rec)
{
    if (life_at < 0 || static_cast<std::size_t>(life_at) >= out.size()) { return; }
    const Msg life = out[static_cast<std::size_t>(life_at)];
    if (life.kind != MsgKind::Life || life.life_ev.empty()) { return; }
    const int n = static_cast<int>(life.life_ev.size());
    std::vector<std::pair<int, std::size_t>> early;   // (real events before the leave, index into `leaves`)
    for (std::size_t k = 0; k < leaves.size(); ++k)
    {
        if (leaves[k].begin >= leaves[k].end) { continue; }
        const int g = LifeEventsBeforeLeave(rec, leaves[k].num);
        if (g < n) { early.emplace_back(g, k); }
    }
    if (early.empty()) { return; }   // every removal came after the last event: the old layout is the real order
    std::stable_sort(early.begin(), early.end(),
                     [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<char> moved(out.size(), 0);
    moved[static_cast<std::size_t>(life_at)] = 1;
    for (const auto& [g, k] : early) { for (std::size_t i = leaves[k].begin; i < leaves[k].end; ++i) { moved[i] = 1; } }
    std::vector<Msg> res;
    res.reserve(out.size() + early.size());
    int at = 0, covered = 0;
    auto fragment = [&](int b, int e)
    {
        Msg f = life;
        f.life_ev.assign(life.life_ev.begin() + b, life.life_ev.begin() + e);
        f.src_life = b == 0 ? life.src_life : kNoSenderLife;   // the first fragment syncs; the rest continue
        return f;
    };
    for (std::size_t q = 0; q < early.size(); )
    {
        const int g = early[q].first;
        if (g > at)
        {
            Msg f = fragment(at, g);
            f.amount = CoveredBy(life.life_ev, static_cast<std::size_t>(at), static_cast<std::size_t>(g));
            covered += f.amount;
            res.push_back(std::move(f));
            at = g;
        }
        for (; q < early.size() && early[q].first == g; ++q)
        {
            const LeaveSpan& sp = leaves[early[q].second];
            for (std::size_t i = sp.begin; i < sp.end; ++i) { res.push_back(out[i]); }
        }
    }
    Msg last = fragment(at, n);
    last.amount = life.amount - covered;   // the raw remainder rides on the last fragment, as before
    res.push_back(std::move(last));
    for (std::size_t i = 0; i < out.size(); ++i) { if (!moved[i]) { res.push_back(std::move(out[i])); } }
    out = std::move(res);
}

bool HasLifeEvents(const std::vector<Msg>& msgs)
{
    return std::any_of(msgs.begin(), msgs.end(),
                       [](const Msg& m) { return m.kind == MsgKind::Life && !m.life_ev.empty(); });
}

bool OnlyLifeEvents(const std::vector<Msg>& msgs)
{
    return !msgs.empty() && std::all_of(msgs.begin(), msgs.end(),
                                        [](const Msg& m) { return m.kind == MsgKind::Life && !m.life_ev.empty(); });
}

namespace
{
// WP7: the Life message for player 1's change in `s` since `base`: the net delta, the recorded events behind it (when
// any) and the sender's own life.
void PushLife(std::vector<Msg>& out, const GameState& s, int base)
{
    const int delta = s.players[1].life - base;
    std::vector<DuelLifeEv> ev = RealLifeEvents(s.duel_life);   // S10FIX-RULES item 1: order markers never cross
    if (ev.empty())
    {
        if (delta != 0) { out.push_back(Msg{ MsgKind::Life, 0, delta, "" }); }
        return;
    }
    Msg m{ MsgKind::Life, 0, delta, "" };
    m.life_ev = std::move(ev);
    m.src_life = s.players[0].life;
    out.push_back(std::move(m));
}

// Elderscale Wurm: "As long as you have 7 or more life, damage that would reduce your life total to less than 7 reduces
// it to 7 instead." The card's one param (etb_life_floor) names the floor of both halves; 0 = no floor.
// set8 floor: the one reader of the floor is core/LifeFloor.h (it also reads a projection we control -- a stolen
// Elderscale -- by its printed card). The real state's replay is the rule itself, so it ignores MTG_DUEL_LIFE_FLOOR_PROJ.
int DamageLifeFloor(const GameState& s, int player) { return lifefloor::FloorOf(s, player); }

// WP7: replay one Life message's events in the owner's state (player `me`); returns the log text. `did` = the replay
// changed the owner's state (a damage, a gain, a Tamanoa trigger, a raw remainder): a message of Tamanoa events with no
// Tamanoa to see them and a zero net is a no-op, and must not mark the owner's committed line stale.
std::string ReplayLife(GameState& s, const Msg& m, bool& did, bool sync)
{
    did = false;
    const int me = s.active_player_index;
    const int op = 1 - me;
    Player& pl = s.players[static_cast<std::size_t>(me)];
    // The sender's real life: the drains below are measured against it (the reply), and the owner's checks read it.
    // WP7b: unless Apply already synced it from the driver before the batch (then a message replayed earlier in the
    // batch may have moved it since, and that must stand).
    if (sync) { s.players[static_cast<std::size_t>(op)].life = m.src_life; }
    // The owner's this-turn flags are its LAST turn's (they reset at its next untap). The events' own turn applied its
    // locks in the sender's state already (a prevented gain records no event), so they must not filter the replay; an
    // unpreventable damage carries its own flag.
    const bool keep_gain = s.players_cant_gain_life_this_turn, keep_prev = s.damage_cant_be_prevented_this_turn;
    s.players_cant_gain_life_this_turn = false;
    int covered = 0;   // the part of m.amount the events account for (the rest crosses raw)
    std::string t;
    for (const DuelLifeEv& e : m.life_ev)
    {
        const int before = pl.life;
        switch (e.kind)
        {
        case DuelLifeEv::Damage:
        {
            did = true;
            covered -= e.amount;
            s.damage_cant_be_prevented_this_turn = (e.flags & DuelLifeEv::kUnpreventable) != 0;
            if (!(e.flags & DuelLifeEv::kCombat) && dmgev::PurityProtects(s, me))
            { GainLife(s, me, e.amount); t += " dmg" + std::to_string(e.amount) + "(Purity)"; break; }
            pl.life = lifefloor::ApplyFloor(pl.life, e.amount, DamageLifeFloor(s, me));
            t += " dmg" + std::to_string(e.amount) + ((e.flags & DuelLifeEv::kCombat) ? "c" : "");
            break;
        }
        case DuelLifeEv::Gain:
            covered += e.amount;
            did = true;
            GainLife(s, me, e.amount);
            t += " gain" + std::to_string(e.amount);
            break;
        case DuelLifeEv::SourceDealt:
        {
            // Tamanoa: "Whenever a noncreature source you control deals damage, you gain that much life" -- one trigger per
            // Tamanoa per damage event (the damage itself was dealt in the sender's state).
            const int n = s.dmg_events_armed ? dmgev::CountTamanoa(s, me) : 0;
            for (int k = 0; k < n; ++k) { GainLife(s, me, e.amount); }
            if (n > 0) { did = true; }
            t += " src" + std::to_string(e.amount);
            break;
        }
        default: break;
        }
        if (pl.life != before + (e.kind == DuelLifeEv::Damage ? -e.amount : e.kind == DuelLifeEv::Gain ? e.amount : 0))
        { t += "->" + std::to_string(pl.life - before); }
    }
    pl.life += m.amount - covered;
    s.players_cant_gain_life_this_turn = keep_gain;
    s.damage_cant_be_prevented_this_turn = keep_prev;
    if (m.amount != covered) { t += " rest" + std::to_string(m.amount - covered); did = true; }
    return "events:" + t;
}
}  // namespace

std::vector<Msg> Diff(const GameState& s, const Given& g, Channel ch, std::vector<std::string>* notes)
{
    std::vector<Msg> out;
    const Player& opp = s.players[1];
    if (ch == Channel::Damage)
    {
        // Arm A (one-way): only damage crosses; a life GAIN the active side gave the other is not a damage.
        if (opp.life < g.life) { out.push_back(Msg{ MsgKind::Life, 0, opp.life - g.life, "" }); }
        return out;
    }
    PushLife(out, s, g.life);   // WP7: with the recorded events, when any
    const int life_at = !out.empty() && out.back().kind == MsgKind::Life ? static_cast<int>(out.size()) - 1 : -1;
    std::vector<LeaveSpan> leaves;   // S10FIX-RULES item 1: each projection's removal messages (OrderLeavesBeforeLife)
    if (opp.poison_counters > g.poison)
    { out.push_back(Msg{ MsgKind::Poison, 0, opp.poison_counters - g.poison, "" }); }
    // E8: the projected library cards that left it (a notional draw into its hand is not carried: the owner draws for
    // real in its own turn).
    {
        // A card removed from BELOW a card still in the library was not taken from the top: Surgical Extraction's
        // search (by name). Its name is carried, and every exiled card of that name is the search's, not a top count.
        int first_left = static_cast<int>(g.library.size());
        auto in_library = [&](int num)
        {
            for (std::size_t k = 0; k < opp.library.size(); ++k) { if (opp.library.RawAt(k).m_number == num) { return true; } }
            return false;
        };
        for (int i = 0; i < static_cast<int>(g.library.size()); ++i)
        { if (in_library(g.library[static_cast<std::size_t>(i)])) { first_left = i; break; } }
        auto card_of = [&](int num) -> const Card*
        {
            for (const Card& c : s.exile) { if (c.m_number == num) { return &c; } }
            return nullptr;
        };
        std::vector<std::string> names;
        for (int i = first_left + 1; i < static_cast<int>(g.library.size()); ++i)
        {
            const Card* c = card_of(g.library[static_cast<std::size_t>(i)]);
            if (c != nullptr && std::find(names.begin(), names.end(), c->m_name.str()) == names.end())
            { names.push_back(c->m_name.str()); }
        }
        int milled = 0, exiled = 0;
        // W3-LDF review: a card of the E8 library that the real-hand scope (RealHandScope) put into the real hand and an
        // effect then discarded crosses as its Discard (DiffZones), never also as a milled card.
        auto zone_discarded = [&](int num)
        {
            for (const std::int32_t op : s.duel_zone_ops)
            { if ((op >> 16) == 1 && (op & 0xFFFF) == (OwnerNumber(num) & 0xFFFF)) { return true; } }
            return false;
        };
        for (const int num : g.library)
        {
            if (InZone(opp.graveyard, num)) { if (!zone_discarded(num)) { ++milled; } continue; }
            const Card* c = card_of(num);
            if (c == nullptr) { continue; }
            if (std::find(names.begin(), names.end(), c->m_name.str()) == names.end()) { ++exiled; }
        }
        // Tasha's runs: their cards are not a top count either; the owner repeats each run on its real library.
        exiled = std::max(0, exiled - static_cast<int>(s.duel_until_mv_cards));
        if (milled > 0) { out.push_back(Msg{ MsgKind::Mill, 0, milled, "" }); }
        if (exiled > 0) { out.push_back(Msg{ MsgKind::ExileTop, 0, exiled, "" }); }
        for (int r = 0; r < s.duel_until_mv_runs; ++r)
        { out.push_back(Msg{ MsgKind::ExileUntilMv, 0, static_cast<int>(s.duel_until_mv_threshold), "" }); }
        // WP-B item 3: Goblin Guide's reveals, resolved by the owner on its real top card.
        if (s.duel_guide_reveals > 0)
        { out.push_back(Msg{ MsgKind::RevealTopLand, 0, static_cast<int>(s.duel_guide_reveals), "Goblin Guide" }); }
        // Gorgons: the deaths the other side's projected Reaper(s) saw here, resolved by the owner at its next upkeep.
        if (s.duel_reaper_scries > 0)
        { out.push_back(Msg{ MsgKind::DeathScry, 0, static_cast<int>(s.duel_reaper_scries), "Reaper of the Wilds" }); }
        for (const std::string& n : names) { out.push_back(Msg{ MsgKind::ExileName, 0, 0, n }); }
    }
    // Where a projection that is no longer on our battlefield went.
    auto where = [&](int num)
    {
        const int own = CrossNumber(num);   // W3-MODAL: == OwnerNumber(num) for every projection number
        // W3-CC: OUR lent card's view (our own number; the real card since HydrateLentViews) left the battlefield on our
        // turn: the card is in OUR zone now. The taker drops its copy (keyed kProjBase + num = `own` here), and its reply
        // finds the card already home (ReturnLentCard).
        if (!IsProjection(num))
        {
            const Player& me = s.players[0];
            if (InZone(me.hand, num)) { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); return; }
            if (InZone(s.exile, num)) { out.push_back(Msg{ MsgKind::Exile, own, 0, "" }); return; }
            for (std::size_t i = 0; i < me.library.size(); ++i)
            { if (me.library.RawAt(i).m_number == num) { out.push_back(Msg{ MsgKind::Tuck, own, static_cast<int>(i), "" }); return; } }
            out.push_back(Msg{ MsgKind::Destroy, own, 0, "" });   // our graveyard (or a card no zone retains)
            return;
        }
        if (InZone(opp.hand, num)) { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); return; }
        for (const Card& c : s.exile)
        {
            if (c.m_number != num) { continue; }
            Msg m{ MsgKind::Exile, own, 0, "" };
            if (OwnLinked(c)) { m.link = ExileUntilLeavesSource(c); }   // E10: exiled until our source leaves
            out.push_back(std::move(m));
            return;
        }
        // WP19e: the current library zone wins over a leave-cause record from an earlier departure.
        for (std::size_t i = 0; i < opp.library.size(); ++i)
        {
            if (opp.library.RawAt(i).m_number != num) { continue; }
            out.push_back(Msg{ MsgKind::Tuck, own, static_cast<int>(i), "" });
            return;
        }
        // R2-17: preserve the leave cause when a projection disappears.
        const int why = s.DuelLeaveOf(num);
        const bool in_gy = InZone(opp.graveyard, num);
        if (why == static_cast<int>(GameState::DuelLeave::Sacrifice))
        { out.push_back(Msg{ MsgKind::Sacrifice, own, 0, "" }); return; }
        if (why == static_cast<int>(GameState::DuelLeave::Sba))
        { out.push_back(Msg{ MsgKind::Dies, own, 0, "" }); return; }
        if (why == static_cast<int>(GameState::DuelLeave::DestroyedSearchBasic))   // WP8 (R2-21): White Orchid
        {
            out.push_back(Msg{ MsgKind::Destroy, own, 0, "" });
            out.push_back(Msg{ MsgKind::SearchBasic, own, 0, "" });
            return;
        }
        if (in_gy) { out.push_back(Msg{ MsgKind::Destroy, own, 0, "" }); return; }
        // Exiled or bounced tokens leave without dying even though no zone retains the token.
        if (why == static_cast<int>(GameState::DuelLeave::Exile))
        { out.push_back(Msg{ MsgKind::Exile, own, 0, "" }); return; }
        if (why == static_cast<int>(GameState::DuelLeave::Bounce))
        { out.push_back(Msg{ MsgKind::Bounce, own, 0, "" }); return; }
        out.push_back(Msg{ MsgKind::Destroy, own, 0, "" });
    };
    for (const auto& [num, was_tapped] : g.perms)
    {
        const int bi = FindBf(s, num);
        const int own = CrossNumber(num);   // W3-MODAL: == OwnerNumber(num) unless the view showed our lent card
        if (bi >= 0)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
            if (p.controller_index != 1)
            {
                // W3-MODAL (C8): we took control of it this turn (Archmage's Charm, Kiora, Captivating Vampire, Bolas).
                // The owner lends its card and replies with it (Steal 1), so our projection becomes the real card.
                if (p.controller_index == 0 && IsProjection(num))
                {
                    Msg m{ MsgKind::Steal, own, kStealTake, p.card.m_name.str() };
                    m.gift = p;
                    out.push_back(std::move(m));
                }
                else if (p.controller_index == 0)
                {
                    // W3-CC: OUR lent card is ours again (an exchange swapped it back, a steal took it back, Norin came
                    // home): the taker drops its copy. `num` is our own number here (owner's numbering).
                    Msg m{ MsgKind::Steal, num, kStealBackToSender, p.card.m_name.str() };
                    m.gift = p;
                    out.push_back(std::move(m));
                }
                else if (notes) { notes->push_back("unsupported: control change of " + p.card.m_name.str()); }   // a third controller (none in a duel)
                continue;
            }
            if (p.tapped && !was_tapped) { out.push_back(Msg{ MsgKind::Tap, own, 0, p.card.m_name.str() }); }
            // WP6: +1/+1 counters put on the projection here (Hamletback Goliath watching our entrants). A
            // projection is made with none (its P/T is baked), so every one it holds was put this turn.
            if (const int pc = PlusCountersOn(p); pc > 0)
            { out.push_back(Msg{ MsgKind::Counters, own, pc, p.card.m_name.str() }); }
            // WP8 (R2-20): the land became an Island here (our Seas / Tide Shaper), or stopped being one.
            // R2-33: loyalty the projected walker lost here (attacked, burned) and survived; its death crosses as Dies.
            if (p.card.HasType(CardType::Planeswalker))
            {
                for (const auto& [wn, was] : g.loyalty)
                {
                    if (wn == num && p.loyalty < was)
                    { out.push_back(Msg{ MsgKind::Loyalty, own, was - p.loyalty, p.card.m_name.str() }); }
                }
            }
            if (p.card.IsLand())
            {
                const bool now = LandTypeChangedToIsland(s, p);
                const bool was = std::find(g.island.begin(), g.island.end(), num) != g.island.end();
                if (now != was) { out.push_back(Msg{ MsgKind::Island, own, now ? 1 : 0, p.card.m_name.str() }); }
            }
            // Gorgons (Xathrid Gorgon): the projection was petrified here (our Xathrid on our turn), or got another
            // petrification counter: the owner's real permanent takes the effect and the counter count (absolute).
            if (p.petrified)
            {
                int was_pc = -1;
                for (const auto& [pn, pc] : g.petrified) { if (pn == num) { was_pc = pc; break; } }
                if (was_pc < 0 || was_pc != static_cast<int>(p.petrification_counters))
                { out.push_back(Msg{ MsgKind::Petrify, own, static_cast<int>(p.petrification_counters), p.card.m_name.str() }); }
            }
            continue;
        }
        const std::size_t span0 = out.size();
        where(num);
        leaves.push_back(LeaveSpan{ num, span0, out.size() });
    }
    // Gorgons (Sisters of Stone Death): a projection card "exiled with" our Sisters at the projection that left our exile
    // onto OUR battlefield (the {2}{B} return): the owner lends it from ITS exile (it exiled its real card when the exile
    // crossed). Still exiled, or gone elsewhere (no such route in the pools): nothing / a note. (Exiled and returned in
    // the SAME turn, the card was still a projection permanent at the projection: the perm loop above sends kStealTake.)
    for (const int num : g.exiled_with)
    {
        bool still = false;
        for (const Card& c : s.exile) { if (c.m_number == num) { still = true; break; } }
        if (still) { continue; }
        const int bi = FindBf(s, num);
        if (bi >= 0 && s.battlefield[static_cast<std::size_t>(bi)].controller_index == 0)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
            Msg m{ MsgKind::Steal, CrossNumber(num), kStealFromExile, p.card.m_name.str() };
            m.gift = p;
            out.push_back(std::move(m));
        }
        else if (notes) { notes->push_back("unsupported: exiled-with card #" + std::to_string(CrossNumber(num)) + " left exile elsewhere"); }
    }
    // E10: a linked projection card that left our exile this turn came back (its source left): the owner returns it,
    // then whatever happened to it afterwards (killed, exiled again, bounced) crosses like any other change.
    // VERIFY8 bug 1: "still exiled" means by the SAME source. A card that came back and was exiled again by another
    // source (Wave A ran out, Wave B took it) is a Return followed by an Exile linked to the new source (where()).
    for (const auto& [num, src] : g.linked)
    {
        bool still = false;
        for (const Card& c : s.exile)
        { if (c.m_number == num && OwnLinked(c) && ExileUntilLeavesSource(c) == src) { still = true; break; } }
        if (still) { continue; }
        // Sweep 2 Merfolk G1-F3 (display only): name the source that left, and whether it is back on our battlefield
        // (blinked), so the owner's side can show the step it cannot see (our own permanent's blink crosses no message).
        Msg ret{ MsgKind::Return, OwnerNumber(num), 0, "" };
        ret.left_src = src;
        if (const int si = FindBf(s, src); si >= 0 && s.battlefield[static_cast<std::size_t>(si)].controller_index == 0)
        {
            ret.left_name = s.battlefield[static_cast<std::size_t>(si)].card.m_name.str();
            ret.left_back = true;
        }
        else
        {
            for (const Card& c : s.players[0].graveyard) { if (c.m_number == src) { ret.left_name = c.m_name.str(); } }
            for (const Card& c : s.exile) { if (c.m_number == src) { ret.left_name = c.m_name.str(); } }
        }
        out.push_back(std::move(ret));
        const int bi = FindBf(s, num);
        if (bi >= 0)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
            if (p.tapped) { out.push_back(Msg{ MsgKind::Tap, OwnerNumber(num), 0, p.card.m_name.str() }); }
            continue;
        }
        where(num);
    }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1 || IsProjection(p.card.m_number)) { continue; }
        if (LentIndex(s, p.card.m_number) >= 0) { continue; }   // W3-MODAL: the view's projection of our lent card
        if (!p.is_token)
        {
            // W3-MODAL (C8): the other side took control of our permanent (its response stole it, CR 506.4 removed it
            // from our combat). It crosses as the real permanent; our Project / Apply lend it (LendGiven).
            // W3-CC: one that ENTERED from our library under its control (Curse of Unbinding) crosses as ENTER, so the
            // taker's cascade and its own enter triggers run there.
            const bool entered_there = s.DuelLeaveOf(p.card.m_number) == static_cast<int>(GameState::DuelLeave::ControlEnter);
            Msg m{ MsgKind::Steal, p.card.m_number, entered_there ? kStealEnter : kStealGive, p.card.m_name.str() };
            m.gift = p;
            out.push_back(std::move(m));
            continue;
        }
        Msg m{ MsgKind::Gift, p.card.m_number, 0, p.card.m_name.str() };
        Permanent& q = m.gift;   // a fresh object: only what a new token carries over (no links, no damage)
        q.card       = p.card;
        q.counters   = p.counters;
        q.tapped     = p.tapped;
        q.is_token   = true;
        q.def_absent = p.def_absent;
        out.push_back(std::move(m));
    }
    DiffZones(s, g, out, notes);   // W3-LDF: graveyard exiles, the real-hand discards / reveal, emblems (none without zones)
    // W3-MODAL (C8): the other side's permanents we controlled at the projection that are gone now -- the owner gets
    // its card where ours went. W3-CC: still here under its owner's control again (an exchange swapped it back): Steal
    // BACK_TO_RECEIVER, the owner takes its card back off duel_lent (closes C8's STEAL-RETURN gap).
    for (const int num : g.stolen)
    {
        const int bi = FindBf(s, num);
        if (bi < 0) { StolenLeaveMsg(s, num, out); continue; }
        const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
        if (p.controller_index != 0)
        {
            Msg m{ MsgKind::Steal, OwnerNumber(num), kStealBackToReceiver, p.card.m_name.str() };
            m.gift = p;
            out.push_back(std::move(m));
        }
    }
    OrderLeavesBeforeLife(out, life_at, leaves, s.duel_life);   // S10FIX-RULES item 1: the real order
    return out;
}

std::string LeftSourceLine(const Msg& m)
{
    const std::string who = "\xF0\x9F\x8C\x8C " + m.left_name + " (opp)";
    return m.left_back ? who + " left the battlefield and came back (blinked): the cards it exiled return"
                       : who + " left the battlefield: the cards it exiled return";
}

// Apply's Tuck / Destroy / Exile / Bounce / Tap / Sacrifice / Dies cases (the owner's permanent `m.number`, as the other
// side's effect), shared with the lookahead's forecast hits (ApplyForecastHit, HOLD-TIE FIX). `name` receives the
// permanent's name when it is there. Returns how many it applied (0 or 1).
static int ApplyOwnerLeave(GameState& s, const Msg& m, std::string& name)
{
    int applied = 0;
    if (m.kind == MsgKind::Tuck)
    {
        // WP19e: the owner's real permanent into its real library, `amount` cards down (clamped to its size).
        const int bi = FindBf(s, m.number);
        if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { return 0; }
        name = s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str();
        // Unearth's replacement (CR 702.84a): exiled instead.
        if (!UnearthExileInstead(s, static_cast<std::size_t>(bi), "put into its owner's library"))
        { TuckPermanentIntoLibrary(s, bi, m.amount); }
        SweepOrphanedAuras(s);
        return 1;
    }
    const int bi = FindBf(s, m.number);
    if (bi >= 0) { name = s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str(); }
    const ctrlinject::OwnerOp op = m.kind == MsgKind::Destroy   ? ctrlinject::OwnerOp::Destroy
                                 : m.kind == MsgKind::Exile     ? ctrlinject::OwnerOp::Exile
                                 : m.kind == MsgKind::Bounce    ? ctrlinject::OwnerOp::Bounce
                                 : m.kind == MsgKind::Sacrifice ? ctrlinject::OwnerOp::Sacrifice
                                 : m.kind == MsgKind::Dies      ? ctrlinject::OwnerOp::Dies
                                                                : ctrlinject::OwnerOp::Tap;
    // WP6: this death happened in the other side's state, where its real Massacre Wurm drained for it.
    g_duel_quiet_dead = m.number;
    applied = ctrlinject::ApplyOwnerOp(s, op, { m.number });
    g_duel_quiet_dead = 0;
    if (applied > 0 && m.kind == MsgKind::Exile && m.link != 0) { LinkOwnerExile(s, m.number, m.link); }
    return applied;
}

ForecastBase ForecastBaseOf(const GameState& s)
{
    ForecastBase b;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == 1 && IsProjection(p.card.m_number)) { b.perms.emplace_back(p.card.m_number, p.tapped); }
    }
    for (const Card& c : s.exile) { if (OwnLinked(c)) { b.linked.emplace_back(c.m_number, ExileUntilLeavesSource(c)); } }
    return b;
}

std::vector<ForecastHit> ForecastHitsSince(const GameState& s, const ForecastBase& base, bool after_combat)
{
    std::vector<ForecastHit> out;
    // Fast path (every mark of most forecasts): every baseline permanent still ours on the battlefield, every linked card
    // still held by the same source.
    bool any = false;
    for (const auto& pr : base.perms)
    {
        const int bi = FindBf(s, pr.first);
        if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != 1) { any = true; break; }
    }
    for (std::size_t i = 0; !any && i < base.linked.size(); ++i)
    {
        const auto& [num, src] = base.linked[i];
        bool still = false;
        for (const Card& c : s.exile)
        { if (c.m_number == num && OwnLinked(c) && ExileUntilLeavesSource(c) == src) { still = true; break; } }
        if (!still) { any = true; }
    }
    if (!any) { return out; }
    Given g;
    g.life = s.players[1].life;
    g.poison = s.players[1].poison_counters;
    g.perms = base.perms;
    g.linked = base.linked;
    for (const Msg& m : Diff(s, g, Channel::Full))
    {
        if (m.kind != MsgKind::Destroy && m.kind != MsgKind::Exile && m.kind != MsgKind::Bounce && m.kind != MsgKind::Tuck
            && m.kind != MsgKind::Sacrifice && m.kind != MsgKind::Dies && m.kind != MsgKind::Return) { continue; }
        bool mine = false;
        for (const auto& pr : base.perms) { if (OwnerNumber(pr.first) == m.number) { mine = true; break; } }
        for (const auto& pr : base.linked) { if (OwnerNumber(pr.first) == m.number) { mine = true; break; } }
        if (!mine) { continue; }
        ForecastHit h;
        h.kind = m.kind;
        h.number = m.number;
        h.amount = m.kind == MsgKind::Tuck ? m.amount : 0;
        h.link = m.kind == MsgKind::Exile ? m.link : 0;
        h.after_combat = after_combat;
        out.push_back(h);
    }
    return out;
}

int ApplyForecastHit(GameState& s, const ForecastHit& h)
{
    if (h.kind == MsgKind::Return)
    {
        // Apply's Return case: our card linked to a projection source comes back as a new object.
        for (std::size_t i = 0; i < s.exile.size(); ++i)
        {
            const Card& c = s.exile[i];
            if (c.m_number != h.number || !ForeignLinked(c)) { continue; }
            g_duel_quiet_entrant = c.m_number;
            ReturnOwnerCard(s, i, "returned (the exiling source left)");
            g_duel_quiet_entrant = 0;
            return 1;
        }
        return 0;
    }
    const int bi = FindBf(s, h.number);
    if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { return 0; }
    Msg m{ h.kind, h.number, h.amount, "" };
    m.link = h.link;
    std::string name;
    return ApplyOwnerLeave(s, m, name);
}

std::string ForecastHitsLog(const ForecastTurn& ft)
{
    std::size_t n = ft.hits_other.size();
    for (const ForecastEvent& ev : ft.events) { n += ev.hits.size(); }
    return n == 0 ? std::string() : " hit=" + std::to_string(n);
}

namespace
{
// S9FIX-EECYC item 2 (DuelChannel.h Apply): the reply carries the sender's permanents our replayed triggers removed.
// DEFAULT ON (a rules fix: those triggers' effects were lost); =0 = the int13 life-only reply.
bool ReplyLeavesOn()
{
    static const bool env = EnvOn("MTG_DUEL_REPLY_LEAVES", true);
    return env;
}
}  // namespace

bool Apply(GameState& s, const std::vector<Msg>& msgs, std::vector<std::string>* log, std::vector<Msg>* reply,
           int sender_life)
{
    bool changed = false;
    bool entered = false;   // a card was put onto our battlefield (a Return, a Gift): see the reset at the end
    Player& me = s.players[static_cast<std::size_t>(s.active_player_index)];
    // WP7b: the sender's real life first (a sync, not a change: it is not reported as one).
    Player& sender = s.players[static_cast<std::size_t>(1 - s.active_player_index)];
    if (sender_life != kNoSenderLife) { sender.life = sender_life; }
    // WP7: what this replay does to the sender (player 1 here) is recorded and measured from the synced life. WP7b: for
    // every batch whose reply is wanted, not only one carrying life events (a Return's enter ping, e116).
    const bool life_ev = HasLifeEvents(msgs);
    const bool record = life_ev || reply != nullptr;
    std::optional<DuelLifeScope> rec;
    // S10FIX-RULES item 1: with no driver life, the sender's life is synced ONCE, from the batch's first Life message
    // with events, before anything replays -- a removal the Diff now sends ahead of it (its real order) must not have
    // its replay's effect on the sender overwritten by a later sync. That message then replays without re-syncing;
    // a fragment continuing it (src_life == kNoSenderLife) never syncs.
    const Msg* presynced = nullptr;
    if (sender_life == kNoSenderLife)
    {
        for (const Msg& m : msgs)
        {
            if (m.kind != MsgKind::Life || m.life_ev.empty() || m.src_life == kNoSenderLife) { continue; }
            sender.life = m.src_life;
            presynced = &m;
            break;
        }
    }
    int reply_base = sender.life;
    if (record) { s.duel_life.clear(); rec.emplace(s); }
    // W3-MODAL (C8): our own permanents the other side controls since our last turn are lent before any message is
    // read (a leave message for one of them returns the card: ReturnLentCard), and the other side's permanents we
    // control are noted, so one that a message below removes is reported back (the reply) to its owner.
    if (LendGiven(s) > 0)
    {
        changed = true;
        if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    }
    std::vector<int> stolen_before;
    for (const Permanent& p : s.battlefield) { if (StolenHere(p)) { stolen_before.push_back(p.card.m_number); } }
    // S9FIX-EECYC item 2 (DuelChannel.h Apply; MTG_DUEL_REPLY_LEAVES, DEFAULT ON): the sender's permanents here before
    // the replay, so what our own triggers do to them during it goes back in the reply (below).
    const bool reply_leaves = reply != nullptr && ReplyLeavesOn();
    ForecastBase reply_base_perms;
    if (reply_leaves) { reply_base_perms = ForecastBaseOf(s); }
    std::vector<int> announced;   // G1-F3: Return sources already shown in this batch
    std::vector<int> handed_back;   // W3-CC: stolen permanents a BACK_TO_SENDER returned (no leave reply for them)
    for (const Msg& m : msgs)
    {
        int applied = 0;
        std::string name;
        // W3-MODAL (C8): a leave of our card the other side controlled -- it returns to our zone, no trigger here.
        if (const int li = IsLeaveKind(m.kind) ? LentIndex(s, m.number) : -1; li >= 0)
        { applied = ReturnLentCard(s, li, m, name); }
        else
        switch (m.kind)
        {
        case MsgKind::Steal:
        {
            // W3-CC's sub-kinds (DuelChannel.h kSteal*).
            if (m.amount == kStealBackToReceiver) { applied = StealBackToReceiver(s, m, name); break; }
            if (m.amount == kStealBackToSender)
            {
                applied = StealBackToSender(s, m, name);
                handed_back.push_back(kProjBase + m.number);   // not a departure: no leave reply for it below
                break;
            }
            if (m.amount == kStealEnter)
            {
                applied = StealEnter(s, m, name);
                if (applied > 0) { entered = true; }
                break;
            }
            if (m.amount == kStealGive)
            {
                // We control the sender's permanent: it becomes (or already is, as our projection) the real card.
                TakeStolen(s, m);
                name = m.name;
                applied = 1;
                break;
            }
            // The sender took control of our permanent: lend it (no leave event), and send the real card back so the
            // taker's projection becomes it. LDF-FOREIGN-REANIMATE (W3-LDF's named gap): the taker put our GRAVEYARD
            // card onto its battlefield -- the same control split, the card leaving our graveyard.
            const int me_ix = s.active_player_index;
            Permanent lent;
            bool found = false;
            // W3-ZN: kStealReanimate (5) = the sender REANIMATED our graveyard card (only the graveyard is searched; no reply:
            // the sender's permanent is already the real card, entered there).
            const bool from_gy = m.amount == kStealReanimate;
            // Gorgons (Sisters of Stone Death): kStealFromExile (6) = the sender's Sisters put our EXILED card onto its
            // battlefield ("exiled with" it there; here it is a plain exile card) -- lend it from our exile, no reply.
            const bool from_ex = m.amount == kStealFromExile;
            if (from_ex)
            {
                for (std::size_t i = 0; i < s.exile.size(); ++i)
                {
                    if (s.exile[i].m_number != m.number) { continue; }
                    lent.card = s.exile[i];
                    lent.card.m_staged_expiry = 0;
                    lent.controller_index = me_ix;
                    lent.owner_index = me_ix;
                    s.exile.erase(s.exile.begin() + static_cast<std::ptrdiff_t>(i));
                    found = true;
                    break;
                }
            }
            else if (const int bi = from_gy ? -1 : FindBf(s, m.number); bi >= 0)
            {
                lent = s.battlefield[static_cast<std::size_t>(bi)];
                s.battlefield.erase(s.battlefield.begin() + bi);
                found = true;
            }
            else
            {
                std::vector<Card>& gy = s.players[static_cast<std::size_t>(me_ix)].graveyard;
                for (std::size_t i = 0; i < gy.size(); ++i)
                {
                    if (gy[i].m_number != m.number) { continue; }
                    lent.card = gy[i];
                    lent.controller_index = me_ix;
                    lent.owner_index = me_ix;
                    gy.erase(gy.begin() + static_cast<std::ptrdiff_t>(i));
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                if (from_gy && log) { log->push_back("unsupported: ZN-REANIMATE-MISSING #" + std::to_string(m.number)); }
                if (from_ex && log) { log->push_back("unsupported: SISTERS-RETURN-MISSING #" + std::to_string(m.number)); }
                break;
            }
            name = lent.card.m_name.str();
            if (reply != nullptr && !from_gy && !from_ex)
            {
                Msg back{ MsgKind::Steal, m.number, 1, name };
                back.gift = lent;
                back.gift.controller_index = me_ix;   // as it stood here (TakeStolen rewrites the control fields)
                reply->push_back(std::move(back));
            }
            lent.controller_index = 1 - me_ix;
            s.duel_lent.push_back(std::move(lent));
            SweepOrphanedAuras(s);   // CR 704.5m (STEAL-ATTACH: an Aura of ours on it is left without its host here)
            if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
            applied = 1;
            break;
        }
        case MsgKind::Life:
            if (m.life_ev.empty()) { me.life += m.amount; applied = 1; }
            else
            {
                bool did = false;
                const bool sync = sender_life == kNoSenderLife && m.src_life != kNoSenderLife && &m != presynced;
                name = ReplayLife(s, m, did, sync);
                if (sync) { reply_base = m.src_life; }
                applied = did ? 1 : 0;   // a no-op replay reports "(no effect)" and leaves Apply's result false
            }
            break;
        case MsgKind::Poison:
            me.poison_counters += m.amount;
            applied = 1;
            break;
        case MsgKind::Gift:
        {
            // Created under the receiver's control in the receiver's state, entering through the enter cascade.
            const int me_ix = s.active_player_index;
            Permanent p = m.gift;
            p.card.m_number    = s.next_token_number++;
            p.controller_index = me_ix;
            p.owner_index      = me_ix;
            p.entered_this_turn = true;
            name = p.card.m_name.str();
            // WP6: the creator's state already showed this entry to the creator's real watchers (the Wardens,
            // Suture Priest): their projections here stay quiet for it.
            g_duel_quiet_entrant = p.card.m_number;
            s.battlefield.push_back(std::move(p));
            FireEtbWatchers(s, me_ix, static_cast<int>(s.battlefield.size()) - 1);
            g_duel_quiet_entrant = 0;
            applied = 1;
            entered = true;
            break;
        }
        case MsgKind::Mill:
            // STAGE-2 MILL M-C1 (DuelMill.h, MTG_DUEL_MILL_GY_TRIGGERS, DEFAULT ON): the milled cards' graveyard triggers
            // (Emrakul / Ulamog, the Infinite Gyre shuffle the graveyard in; Worldspine Wurm shuffles itself in) fire on
            // the owner's REAL library, before the E8 deck-out check reads it (a reshuffle refills it).
            applied = s.active_player_index == 0 ? MillRealLibrary(s, 0, m.amount)
                                                 : MillPlayerLibrary(s, s.active_player_index, m.amount);
            break;
        case MsgKind::ExileTop:
        {
            Player& p = s.players[static_cast<std::size_t>(s.active_player_index)];
            for (; applied < m.amount && !p.library.empty(); ++applied) { s.exile.push_back(p.library.DrawTop()); }
            break;
        }
        case MsgKind::RevealTopLand:
        {
            // WP-B item 3 (Goblin Guide's attack trigger): "defending player reveals the top card of their library. If
            // it's a land card, that player puts it into their hand." Each reveal on the owner's REAL top card, in order:
            // a land goes to the hand (a nonland stays on top, so a second reveal shows the same card).
            // The log line names each revealed card (Apply's log; the replay's SYNC step shows it). No play event: the
            // per-side log's actions are the side's own (the replay checker matches them one to one).
            Player& p = s.players[static_cast<std::size_t>(s.active_player_index)];
            name = m.name + " x" + std::to_string(m.amount) + ":";
            for (int k = 0; k < m.amount && !p.library.empty(); ++k)
            {
                const Card top = p.library.front();
                const CardDefinition* def = CardDatabase::Instance().LookupCached(top);
                const bool land = def != nullptr ? def->card.IsLand() : top.IsLand();
                name += std::string(k == 0 ? " " : ", ") + top.m_name.str() + (land ? " to hand" : " stays on top");
                if (!land)
                {
                    // REVEAL FIX (duel-nc.md 7.9.1): the revealed nonland stays on top, known to both players.
                    if (duelhook::t_reveal_fix) { p.library.RawAt(0).m_public_known = true; p.library.NoteKnownAt(0); }
                    continue;
                }
                p.library.erase(p.library.begin());
                EnterHand(s, s.active_player_index, top, HandEntryReason::Reveal);
                ++applied;
            }
            break;
        }
        case MsgKind::ExileUntilMv:
        {
            // E8: the real resolution of the run, on the owner's REAL top cards (the active side counted it on a
            // determinised copy). Same loop as ResolveOpponentLibrarySpell.
            Player& p = s.players[static_cast<std::size_t>(s.active_player_index)];
            int total_mv = 0;
            while (total_mv < m.amount && !p.library.empty())
            {
                Card top = p.library.DrawTop();
                const CardDefinition* def = CardDatabase::Instance().LookupCached(top);
                total_mv += def != nullptr ? def->card.m_mana_cost.ManaValue() : top.m_mana_cost.ManaValue();
                s.exile.push_back(std::move(top));
                ++applied;
            }
            break;
        }
        case MsgKind::ExileName:
        {
            // E8: Surgical Extraction's search of the owner's real library and hand for the named card.
            Player& p = s.players[static_cast<std::size_t>(s.active_player_index)];
            for (auto it = p.library.begin(); it != p.library.end();)
            {
                if (it->m_name.str() == m.name) { s.exile.push_back(*it); it = p.library.erase(it); ++applied; }
                else { ++it; }
            }
            for (std::size_t i = 0; i < p.hand.size();)
            {
                if (p.hand[i].m_name.str() == m.name)
                { s.exile.push_back(p.hand[i]); p.hand.erase(p.hand.begin() + static_cast<std::ptrdiff_t>(i)); ++applied; }
                else { ++i; }
            }
            break;
        }
        case MsgKind::Return:
        {
            // E10: the exiler's source left in the exiler's state; our card linked to it comes back as a new object.
            for (std::size_t i = 0; i < s.exile.size(); ++i)
            {
                const Card& c = s.exile[i];
                if (c.m_number != m.number || !ForeignLinked(c)) { continue; }
                name = c.m_name.str();
                // Sweep 2 Merfolk G1-F3 (display only): the source's leave, once per source, before its cards return.
                if (!m.left_name.empty()
                    && std::find(announced.begin(), announced.end(), m.left_src) == announced.end())
                {
                    announced.push_back(m.left_src);
                    if (g_play_event_sink) { EmitPlayEvent(s.turn_number, "trigger", LeftSourceLine(m)); }
                }
                g_duel_quiet_entrant = c.m_number;   // WP6: it returned in the exiler's state too, seen there
                ReturnOwnerCard(s, i, "returned (the exiling source left)");
                g_duel_quiet_entrant = 0;
                applied = 1;
                entered = true;
                break;
            }
            break;
        }
        case MsgKind::Tuck:
        case MsgKind::Destroy: case MsgKind::Exile: case MsgKind::Bounce: case MsgKind::Tap:
        case MsgKind::Sacrifice: case MsgKind::Dies:
            applied = ApplyOwnerLeave(s, m, name);   // HOLD-TIE FIX: shared with the lookahead's ApplyForecastHit
            break;
        case MsgKind::SearchBasic:
        {
            // WP8 (R2-21): White Orchid Phantom's "its controller may search their library for a basic land card, put
            // it onto the battlefield tapped, then shuffle", in the owner's state through its own land search (the
            // provider's pick, as every between-turn resolution; the search is never worse than declining).
            const int me_ix = s.active_player_index;
            const std::size_t bf0 = s.battlefield.size();
            PerformLandSearch(s, me_ix, WhiteOrchidLandSearchSpec(), "White Orchid Phantom", -1);
            if (s.battlefield.size() > bf0) { name = s.battlefield.back().card.m_name.str(); entered = true; }
            applied = 1;   // a search and a shuffle happened even if it found nothing
            break;
        }
        case MsgKind::Island:
        {
            // WP8 (R2-20): our land is an Island (or no longer one) in the other side's state.
            const int bi = FindBf(s, m.number);
            if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index
                || !s.battlefield[static_cast<std::size_t>(bi)].card.IsLand()) { break; }
            name = s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str();
            if (m.amount > 0)
            {
                s.battlefield[static_cast<std::size_t>(bi)].islandize_target = m.number;
                s.deck_has_islandize = true;
                SweepOrphanedAuras(s);   // CR 704.5m: an "Enchant Forest" Aura on it is now attached illegally
            }
            else
            {
                for (Permanent& p : s.battlefield) { if (p.islandize_target == m.number) { p.islandize_target = 0; } }
            }
            applied = 1;
            break;
        }
        case MsgKind::Discard:        // W3-LDF (DuelZoneWire.cpp ApplyZoneMsg)
        case MsgKind::DiscardOwner:
        case MsgKind::RevealHand:
        case MsgKind::GraveExile:
        case MsgKind::Emblem:
        case MsgKind::HandExile:      // W3-ZN
        case MsgKind::LibExile:
        case MsgKind::ShuffleDraw:
            name = m.name;
            applied = ApplyZoneMsg(s, m, log) ? 1 : 0;
            break;
        case MsgKind::Petrify:
        {
            // Gorgons (Xathrid Gorgon): our permanent was petrified in the other state (the effect is indefinite: it
            // survives Xathrid and the counter). Set the effect and the counter count on our REAL permanent and refresh
            // the type statics (layer 4 Artifact, 5 colorless, 6 Defender). A permanent that left meanwhile: nothing.
            const int bi = FindBf(s, m.number);
            if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { break; }
            Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
            name = q.card.m_name.str();
            q.petrified = true;
            q.petrification_counters = static_cast<std::uint8_t>(std::clamp(m.amount, 0, 3));
            s.deck_has_type_statics = true;                       // a stamp: true is always sound
            s.deck_act_statics |= GameState::kActStaticPetrify;   // (ArmCrossSide already set both for a Xathrid list)
            RefreshTypeStatics(s);
            applied = 1;
            break;
        }
        case MsgKind::DeathScry:
        {
            // Gorgons (Reaper of the Wilds): our Reaper's projection saw `amount` creature deaths in the other state on
            // its turn. Queued on our player and resolved one scry 1 each at the top of our next upkeep
            // (ResolvePendingDeathScries), under our real turn's choosers. No play event (the per-side log's actions are
            // the side's own); the scries themselves are logged as reveals when they resolve.
            Player& pl = s.players[static_cast<std::size_t>(s.active_player_index)];
            name = m.name;
            if (m.amount > 0)
            {
                pl.pending_death_scry = static_cast<std::uint8_t>(std::min(255, static_cast<int>(pl.pending_death_scry) + m.amount));
                applied = 1;
            }
            break;
        }
        case MsgKind::Loyalty:
        {
            // R2-33: our planeswalker lost `amount` loyalty in the other state (its projection was attacked or burned
            // there and survived). 0 loyalty here is a state-based death (CR 704.5i).
            const int bi = FindBf(s, m.number);
            if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { break; }
            Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
            if (!q.card.HasType(CardType::Planeswalker)) { break; }
            name = q.card.m_name.str();
            q.loyalty -= m.amount;
            for (Counter& c : q.counters) { if (c.type == Counter::Type::Loyalty) { c.count = std::max(0, q.loyalty); } }
            if (q.loyalty <= 0)
            {
                const Card dead = q.card;
                s.players[static_cast<std::size_t>(q.owner_index)].graveyard.push_back(RevealedCard(dead));
                s.battlefield.erase(s.battlefield.begin() + bi);
                RefreshDevotionCreatures(s);
                RefreshTypeStatics(s);
                RefreshReconfigureCreatures(s);
            }
            applied = 1;
            break;
        }
        case MsgKind::Counters:
        {
            // WP6: +1/+1 counters put on our permanent's projection in the other state (Hamletback Goliath).
            const int bi = FindBf(s, m.number);
            if (bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].controller_index != s.active_player_index) { break; }
            Permanent& q = s.battlefield[static_cast<std::size_t>(bi)];
            name = q.card.m_name.str();
            AddPlusCounters(q, m.amount);
            applied = 1;
            break;
        }
        }
        if (applied > 0) { changed = true; }
        if (log)
        {
            log->push_back(std::string(MsgKindName(m.kind)) + (m.number && m.kind != MsgKind::Gift ? " #" + std::to_string(m.number) : "")
                           + (name.empty() ? "" : " " + name)
                           + (m.kind == MsgKind::Life || m.kind == MsgKind::Poison || m.kind == MsgKind::Mill
                              || m.kind == MsgKind::ExileTop || m.kind == MsgKind::ExileUntilMv || m.kind == MsgKind::Tuck
                              || m.kind == MsgKind::Counters || m.kind == MsgKind::Island || m.kind == MsgKind::Loyalty
                              || m.kind == MsgKind::DiscardOwner || m.kind == MsgKind::Emblem   // W3-LDF
                              || m.kind == MsgKind::DeathScry                                     // Gorgons
                              ? " " + std::to_string(m.amount) : "")
                           + (m.link != 0 ? " (until #" + std::to_string(m.link) + " leaves)" : "")
                           + (applied > 0 ? "" : " (no effect)"));
        }
    }
    // VERIFY8 bug 2: the messages are the OTHER side's turn, applied in our state between our turns. A card put onto
    // our battlefield then (a Return, a Gift) may set until-end-of-turn effects through its enter cascade (Craterhoof
    // Behemoth's pump, a landfall pump off Risen Reef's land); in the real game they ended at that turn's cleanup
    // (CR 514.2), which this state never runs, so they would last through our whole next turn. End them here, as the
    // opponent's-end-step put does (EotWindowEndOfTurnReset). Our state ran its own cleanup at the end of our last
    // turn, so nothing else of ours is "until end of turn" at this point.
    if (entered) { EotWindowEndOfTurnReset(s); }
    // W3-MODAL (C8): the other side's permanents we controlled that the messages removed (its Destroy of its own card's
    // projection on its turn) -- the owner gets the card where ours went, in the same exchange.
    if (reply != nullptr)
    {
        for (const int num : stolen_before)
        {
            if (FindBf(s, num) >= 0 || std::find(handed_back.begin(), handed_back.end(), num) != handed_back.end()) { continue; }
            StolenLeaveMsg(s, num, *reply);
        }
    }
    // S9FIX-EECYC item 2: OUR triggers in this replay that removed the sender's permanents (a returned Oblivion Ring's
    // mandatory enters trigger exiling one, S9__EE__Cyclone__01 seq 165-176), and the sender's cards our exile held
    // linked to a source of ours that left. The sender's state saw none of it (our permanents are vanilla projections
    // there), and the next Project here would drop such an exile as a fizzle while the sender's view still shows the
    // permanent. The kinds ForecastHitsSince keeps (the real Diff's leave kinds + Return); the sender applies them to
    // its real permanents (ApplyOwnerLeave; a Return of a card it already returned does nothing).
    if (reply_leaves)
    {
        for (const ForecastHit& h : ForecastHitsSince(s, reply_base_perms, /*after_combat=*/false))
        {
            Msg m{ h.kind, h.number, h.amount, "" };
            m.link = h.link;
            reply->push_back(std::move(m));
        }
    }
    // WP7: the replay's effect on the sender (Vito / Dina drains), back to the sender in the same exchange.
    if (record)
    {
        rec.reset();
        if (reply != nullptr) { PushLife(*reply, s, reply_base); }
        s.duel_life.clear();
    }
    return changed;
}

namespace
{
// from: the first attacker turn it is there. unblk: no creature of the other side can block it (landwalk, "can't be
// blocked", protection from creatures; set6 row D item 3) -- never blocked in the race.
// unblk_any: not even a fresh untapped creature with reach could block it (landwalk, "can't be blocked"): it stays
// unblocked when a Wave-held creature returns as a blocker (the returner is not on the battlefield to ask).
struct RaceAtk { int pow; bool fly; int from = 1; bool tgt = false; bool unblk = false; bool unblk_any = false; };
struct RaceBlk { int tough; bool reach; };

bool LeafMultiBlockOn()
{
    static const bool env = EnvOn("MTG_DUEL_LEAF_MULTIBLOCK", true);
    return heurarm::Flag(heurarm::DUEL_LEAF_MULTIBLOCK, env);
}

// Turns for `atks` to take `life` to 0 when the defender, every turn, puts one of `blks` in front of the biggest
// attacker it can legally block (a flier only by a flier / reach). A blocker that survives that attacker (toughness >
// power) stays for the next turn; one that does not is used up (a chump). Untapping is assumed on both sides. This is
// a LEAF estimate only: it prices a creature kept on the board as a future chump, which a plain power race does not.
// An attacker takes part from turn `from` on (1 = now; a later turn = a Wave's exile that returns, WP14a).
// set6 row D (duel-combat): MULTI-BLOCK (MTG_DUEL_LEAF_MULTIBLOCK, DEFAULT ON) -- every turn EACH blocker may block one
// attacker, not one blocker per turn (one chump a turn priced a board of chump blockers as a single one): every
// blocker that survives an attacker blocks the biggest one it survives; one chump a turn goes in front of the biggest
// attacker still unblocked, and further chumps only while that turn's damage would otherwise be lethal. BURN (t_leaf_burn, hundredths): `burn_now` is dealt before the
// first attack (the attacker's cards in hand, cast after this combat or on its next turn), `burn_turn` once more on
// every turn (its draw). Life and damage are then counted in hundredths; with both zero the result is the old one.
// set8 floor (core/LifeFloor.h): `floor` is the defender's damage life floor (Elderscale Wurm; 0 = none). At or above
// it no damage can take the defender below it, so the race never ends (stated approximations: the race assumes the
// floor permanent stays, as it assumes every board stays, and the burn lanes' non-damage parts -- a drain, The Rack's
// cousin Shrieking Affliction -- are counted as damage).
int ChumpAwareTurns(long long life, std::vector<RaceAtk> atks, std::vector<RaceBlk> blks, long long burn_now = 0,
                    long long burn_turn = 0, int floor = 0)
{
    constexpr int kInf = 1000;
    if (life <= 0) { return 0; }
    if (floor > 0 && life >= floor) { return kInf; }
    long long total = 0;
    for (const RaceAtk& a : atks) { total += a.pow; }
    if (burn_now > 0 || burn_turn > 0)
    {
        life = life * 100 - burn_now;
        if (life <= 0) { return 0; }
        for (RaceAtk& a : atks) { a.pow *= 100; }
        total *= 100;
        if (total + burn_turn <= 0) { return kInf; }
    }
    else if (total <= 0) { return kInf; }
    const bool multi = LeafMultiBlockOn();
    std::sort(atks.begin(), atks.end(), [](const RaceAtk& x, const RaceAtk& y) { return x.pow > y.pow; });
    bool late = false;
    for (const RaceAtk& a : atks) { late = late || a.from > 1; }
    for (int t = 1; t <= 60; ++t)
    {
        long long dmg = total;
        if (late)
        {
            dmg = 0;
            for (const RaceAtk& a : atks) { if (a.from <= t) { dmg += a.pow; } }
        }
        dmg += burn_turn;
        const bool scaled = burn_now > 0 || burn_turn > 0;
        auto tough_of = [&](const RaceBlk& k) { return scaled ? 100LL * k.tough : static_cast<long long>(k.tough); };
        if (multi)
        {
            // Successor fix (set6 D3): survivors block for free, each once a turn (the biggest attacker it survives).
            // A chump is spent on the biggest attacker still unblocked once a turn, and on the next biggest only
            // while this turn's damage would still be lethal: an eager chump of a small attacker wastes a blocker
            // that would stop the biggest attacker next turn (5/5 + 1/1 into two chumps at 11: eager dies on turn
            // 3, the one-block race on turn 4).
            std::vector<char> used(blks.size(), 0);
            std::vector<char> blocked(atks.size(), 0);
            for (std::size_t i = 0; i < atks.size(); ++i)
            {
                const RaceAtk& a = atks[i];
                if (a.from > t || a.unblk) { continue; }
                int pick = -1;
                for (int b = 0; b < static_cast<int>(blks.size()); ++b)
                {
                    const RaceBlk& k = blks[static_cast<std::size_t>(b)];
                    if (used[static_cast<std::size_t>(b)] || (a.fly && !k.reach) || tough_of(k) <= a.pow) { continue; }
                    if (pick < 0 || k.tough < blks[static_cast<std::size_t>(pick)].tough) { pick = b; }
                }
                if (pick < 0) { continue; }
                used[static_cast<std::size_t>(pick)] = 1;
                blocked[i] = 1;
                dmg -= a.pow;
            }
            std::vector<int> spent;   // this turn's chumps, removed after it
            for (std::size_t i = 0; i < atks.size(); ++i)
            {
                const RaceAtk& a = atks[i];
                if (a.from > t || a.unblk || blocked[i]) { continue; }
                if (!spent.empty() && life - dmg > 0) { break; }
                int pick = -1;
                for (int b = 0; b < static_cast<int>(blks.size()); ++b)
                {
                    const RaceBlk& k = blks[static_cast<std::size_t>(b)];
                    if (used[static_cast<std::size_t>(b)] || (a.fly && !k.reach)) { continue; }
                    if (pick < 0 || k.tough < blks[static_cast<std::size_t>(pick)].tough) { pick = b; }
                }
                if (pick < 0) { continue; }
                used[static_cast<std::size_t>(pick)] = 1;
                spent.push_back(pick);
                dmg -= a.pow;
            }
            std::sort(spent.begin(), spent.end(), std::greater<int>());
            for (int b : spent) { blks.erase(blks.begin() + b); }
        }
        else
        {
            for (const RaceAtk& a : atks)
            {
                if (a.from > t) { continue; }
                // The smallest blocker that survives it, else the smallest one that can block it at all (used up).
                // A creature's power and toughness are compared in the same units (both scaled when burn is on).
                int pick = -1;
                bool survives = false;
                for (int b = 0; b < static_cast<int>(blks.size()); ++b)
                {
                    const RaceBlk& k = blks[static_cast<std::size_t>(b)];
                    if (a.fly && !k.reach) { continue; }
                    const bool sv = tough_of(k) > a.pow;
                    if (pick < 0 || (sv && !survives)
                        || (sv == survives && k.tough < blks[static_cast<std::size_t>(pick)].tough))
                    { pick = b; survives = sv; }
                }
                if (pick < 0) { continue; }
                dmg -= a.pow;
                if (!survives) { blks.erase(blks.begin() + pick); }
                break;   // one block per turn (MTG_DUEL_LEAF_MULTIBLOCK=0)
            }
        }
        life -= dmg;
        if (life <= 0) { return t; }
    }
    return kInf;
}
}  // namespace

bool LeafExposureOn()
{
    // S8 item 2: a VALUATION (the order of the leaf's keys), so the USER's call: DEFAULT OFF, =1 on.
    static const bool env = EnvOn("MTG_DUEL_LEAF_EXPOSURE");
    return heurarm::Flag(heurarm::DUEL_LEAF_EXPOSURE, env);   // per-job arm (manifest "flags")
}

int LeafClockHorizon()
{
    // S8 stompy item 1: a VALUATION (how far the leaf's race clocks are read), so the USER's call. A numeric setting:
    // 0 (DEFAULT, unset) = off, N > 0 = the horizon in the attacker's turns. A unit test pins it via t_leaf_clock_horizon.
    if (t_leaf_clock_horizon >= 0) { return t_leaf_clock_horizon; }
    static const int env = std::max(0, EnvInt("MTG_DUEL_LEAF_CLOCK_HORIZON", 0));
    // Per-job arm MTG_DUEL_LEAF_CLOCK_H6 (a boolean manifest lever): unset keeps the env value; on = the env horizon,
    // or 6 when the env leaves it off; off = 0.
    return heurarm::Flag(heurarm::DUEL_LEAF_CLOCK_H6, env > 0) ? (env > 0 ? env : 6) : 0;
}

bool LeafManaOn()
{
    // s9fix-deck item 2: a VALUATION (a new leaf key ahead of the clocks), so the USER's call: DEFAULT OFF, =1 on.
    static const bool env = EnvOn("MTG_DUEL_LEAF_MANA");
    return heurarm::Flag(heurarm::DUEL_LEAF_MANA, env);   // per-job arm (manifest "flags")
}

int LeafManaCalm()
{
    static const int env = std::max(0, EnvInt("MTG_DUEL_LEAF_MANA_CALM", 4));
    return env;
}

namespace
{
// A creature that is lethally damaged now is gone at the next state-based check (DefenderLeaf's own test).
bool LeafLive(const Permanent& p, const GameState& s)
{ return CreatureNow(p) && LethalToughness(p, s) - p.damage > 0; }
}   // namespace

int LeafCreatureMana(const GameState& s, int who)
{
    int total = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != who || p.def_absent || !LeafLive(p, s)) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || d->tmpl != CardTemplate::ManaDork) { continue; }
        if (!IsScaledManaDork(*d))
        { total += ManaProducedPerTap(*d); continue; }
        if (d->params.mana_per_life_gained || d->params.mana_per_own_power)
        { total += ScaledDorkCount(s, who, *d); continue; }
        // "{T}: Add {G} for each Elf you control / on the battlefield": the SURVIVORS only (a blocker that died in
        // this combat is still on the probe's battlefield until the next state-based check).
        int n = 0;
        for (const Permanent& q : s.battlefield)
        {
            if (!d->params.mana_per_creature_count_all && q.controller_index != who) { continue; }
            if (LeafLive(q, s) && CardHasSubtype(q.card, d->params.mana_per_creature_subtype)) { ++n; }
        }
        total += n;
    }
    return total;
}

static bool PwLeafOn()
{
    static const bool env = EnvOn("MTG_DUEL_PW_LEAF");
    return heurarm::Flag(heurarm::DUEL_PW_LEAF, env);
}

LeafScore DefenderLeaf(const GameState& s, const DecisionProvider* defender_provider)
{
    const ctrlblock::FactMemoScope fact_memo(s);   // ai/BlockingMemo.h: `s` is read-only here (CanBlock's facts)
    const int att = s.active_player_index;
    const int def = 1 - att;
    // Only the block and Wave searches supply the defender's provider. Other users of this
    // leaf (fetch timing, pitch and gifts) keep their previous score and decision boundaries.
    LeafScore r;
    const Player& me  = s.players[static_cast<std::size_t>(def)];
    const Player& opp = s.players[static_cast<std::size_t>(att)];
    // Gorgons (Vraska the Unseen's Assassin tokens, combat_damage_to_player_loses_game): `s` is the ATTACKER's state, so
    // won_by_effect there means the attacker won = the defender LOST -- scored like a lethal hit (the block search then
    // chumps an Assassin rather than take 1). False in every state without such an effect, so every leaf is unchanged.
    if (me.HasLost() || s.won_by_effect) { return r; }
    const bool multi_leaf = LeafMultiBlockOn();
    long long my_mat = 0, opp_mat = 0;
    std::vector<RaceAtk> my_atk, opp_atk;
    std::vector<RaceBlk> my_blk, opp_blk;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index == def && defender_provider != nullptr)
        { my_mat += defender_provider->DefenderPermanentValue(s, def, i); }
        // R2-33 (MTG_DUEL_PW_LEAF, a valuation lever, DEFAULT OFF, USER-owned): a planeswalker counts in its controller's
        // board as mana value + loyalty, so the block search can defend one the attackers sent damage at. Block / Wave
        // searches only (they pass the defender's provider); every other user of this leaf keeps its score.
        if (defender_provider != nullptr && p.card.HasType(CardType::Planeswalker) && p.loyalty > 0 && PwLeafOn())
        {
            const long long v = std::max(0, p.card.m_mana_cost.ManaValue()) + p.loyalty;
            if (p.controller_index == def) { my_mat += v; } else { opp_mat += v; }
        }
        if (!CreatureNow(p)) { continue; }
        // v12 (VERIFY-int12d new misplay 1, S7__MBurn__EE__02 r3 seq 39-40): every race turn this leaf counts is a LATER
        // turn, after this turn's cleanup has ended the until-end-of-turn effects (CR 514.2) -- prowess triggers, a
        // Craterhoof's +X/+X, a pump spell, a 7b "becomes X/Y until end of turn" (all carried in temp_*_bonus). A 4/5
        // Swiftspear pumped by three prowess triggers was raced as a 4-power attacker on every future turn, so EE at 7
        // read "block" (7 life / 4 = 2 turns) as no better than taking 4 and keeping its 3/3 chump, and died to exact
        // lethal. The race now uses the power and toughness without those bonuses; the board material (my_mat /
        // opp_mat) and the "lethally damaged now" test keep this turn's values. MTG_DUEL_LEAF_EOT_BASE (DEFAULT ON; =0 =
        // the old race on this turn's pumped values).
        static const bool s_eot_base = EnvOn("MTG_DUEL_LEAF_EOT_BASE", true);
        const int pw_now = std::max(0, CombatPowerOf(p, s));
        const int lt = LethalToughness(p, s);
        if (lt - p.damage <= 0) { continue; }   // lethally damaged: gone at the next state-based check
        // A survivor's marked damage wears off at cleanup, so under t_leaf_heal it counts at full toughness in the
        // board and as a blocker in the race (t_leaf_heal off: the remaining toughness, the exp4 model).
        const int tg_now = std::max(0, t_leaf_heal ? lt : lt - p.damage);
        const int pw = s_eot_base ? std::max(0, pw_now - p.temp_power_bonus) : pw_now;   // the race's (future) power
        const int tg = s_eot_base ? std::max(1, tg_now - p.temp_tough_bonus) : tg_now;   // ...and toughness
        const bool fly = ctrlblock::HasFlying(p, s);
        RaceAtk a{ pw, fly, 1, WaveTargetable(p, s) };
        if (pw > 0 && multi_leaf)
        {
            // set6 row D item 3: no creature of the other side can block it (islandwalk against an Island, "can't
            // be blocked", ...): the race never blocks it.
            bool blockable = false;
            for (const Permanent& q : s.battlefield)
            {
                if (q.controller_index == p.controller_index || !CreatureNow(q)) { continue; }
                // The race untaps both sides: a creature tapped now (it attacked this turn) blocks on later turns, so
                // ask CanBlock about it untapped (successor fix: tapped attackers made every creature "unblockable").
                if (!q.tapped) { if (ctrlblock::CanBlock(s, q, p)) { blockable = true; break; } continue; }
                Permanent u = q;
                u.tapped = false;
                if (ctrlblock::CanBlock(s, u, p)) { blockable = true; break; }
            }
            a.unblk = !blockable;
            if (a.unblk)
            {
                // Could ANY creature block it? (A fresh untapped 99-power creature with reach of the other side:
                // passes the flying and power restrictions, fails landwalk / "can't be blocked".)
                Permanent g;
                g.card.m_name = "race-blocker";
                g.card.RehashName();
                g.card.AddType(CardType::Creature);
                g.card.AddKeyword(Keyword::Reach);
                g.card.m_power = 99;
                g.card.m_toughness = 99;
                g.def_absent = true;
                g.entered_this_turn = false;
                g.controller_index = 1 - p.controller_index;
                g.owner_index = g.controller_index;
                a.unblk_any = !ctrlblock::CanBlock(s, g, p);
            }
        }
        const RaceBlk b{ tg, fly || ctrlblock::HasReach(p, s) };
        // 8 Rack G3 (Ensnaring Bridge): a creature the Bridge forbids NOW does not race (the clock assumes the Bridge
        // controller's hand stays as it is -- the deck keeps it at 0-1); it still blocks. One bool test without a Bridge.
        const bool races = pw > 0 && !(s.deck_has_attack_statics && BridgeForbidsAttack(s, p));
        if (p.controller_index == def) { my_mat += pw_now + tg_now; if (races) { my_atk.push_back(a); } my_blk.push_back(b); }
        else                           { opp_mat += pw_now + tg_now; if (races) { opp_atk.push_back(a); } opp_blk.push_back(b); }
    }
    constexpr int kInf = 1000;
    const bool expose = defender_provider != nullptr && LeafExposureOn();
    // s9fix-deck item 2 (t_leaf_mana: SearchBlocks with MTG_DUEL_LEAF_MANA on): my creature mana, read once.
    const int my_mana = t_leaf_mana ? LeafCreatureMana(s, def) : 0;
    const int horizon = defender_provider != nullptr ? LeafClockHorizon() : 0;
    // set8 floor (core/LifeFloor.h): each side's damage life floor (Elderscale Wurm), read once per leaf; 0 without one
    // (or with MTG_DUEL_LIFE_FLOOR_PROJ=0).
    const int floor_def = lifefloor::ProjFloorOf(s, def);
    const int floor_att = lifefloor::ProjFloorOf(s, att);
    auto score_with = [&](const std::vector<RaceAtk>& mine, const std::vector<RaceAtk>& oatk,
                          const std::vector<RaceBlk>& oblk, long long omat)
    {
        LeafScore q;
        // BURN (t_leaf_burn, MTG_DUEL_LEAF_BURN): the attacker can still cast its hand this turn (after combat) and
        // draws before its next attack; I cast mine on my next turn, before I attack. Hand COUNTS only (public).
        long long b_me_now = 0, b_me_turn = 0, b_opp_now = 0, b_opp_turn = 0;
        if (t_leaf_burn != nullptr)
        {
            b_opp_now  = static_cast<long long>(t_leaf_burn->atk) * static_cast<long long>(opp.hand.size());
            b_opp_turn = t_leaf_burn->atk;
            b_me_now   = static_cast<long long>(t_leaf_burn->def) * static_cast<long long>(me.hand.size());
            b_me_turn  = t_leaf_burn->def;   // turn 1's draw included (ChumpAwareTurns adds it every turn)
        }
        // 8 Rack G2: The Rack / Shrieking Affliction take life at each upkeep of their victim; counted as per-turn burn
        // (hundredths) from the CURRENT hand counts (the race assumes they stay). 0 -- the old score -- without a source.
        b_me_turn  += 100LL * PkuLossPerUpkeep(s, att);
        b_opp_turn += 100LL * PkuLossPerUpkeep(s, def);
        // S8 stompy item 1 (MTG_DUEL_LEAF_CLOCK_HORIZON = N, DEFAULT 0 = off; set8 S8__Stompy__MBurn__00 / S8__MBurn__Stompy__00
        // seq 22): each race clock past N turns reads N + 1, so two races neither side finishes within N tie on tier and
        // clocks and the board decides. The race is a STATIC board (no draws, no development, no hidden burn while
        // MTG_DUEL_LEAF_BURN is off): Fyndhorn Elves chump-blocked a 1-power Swiftspear because "dead in 16 turns" beat
        // "dead in 15" in a game that ends by round 5, and the elf was the deck's T2-T3 mana. With N = 0 the cap is kInf
        // and every comparison is the old one. Block / Wave / defender-choice searches only (they pass a provider).
        const int cap   = horizon > 0 && horizon < kInf ? horizon + 1 : kInf;
        const int t_me  = std::min(cap, ChumpAwareTurns(opp.life, mine, oblk, b_me_now, b_me_turn, floor_att));   // I attack next
        const int t_opp = std::min(cap, ChumpAwareTurns(me.life, oatk, my_blk, b_opp_now, b_opp_turn, floor_def));
        const bool win = t_me < cap && t_me <= t_opp;
        q.tier     = win ? 2 : 1;
        q.clock    = win ? -t_me : t_opp;
        q.clock2   = win ? t_opp : -t_me;
        q.board    = my_mat - omat;
        q.life     = static_cast<long long>(me.life) - opp.life;
        // S8 item 2 (MTG_DUEL_LEAF_EXPOSURE, DEFAULT OFF): the block and Wave searches only (they pass the defender's
        // provider), as R2-33's planeswalker term. Their whole next-turn swing, every attacker unblocked, against my life.
        if (expose)
        {
            long long swing = 0;
            for (const RaceAtk& a : oatk) { if (a.from <= 1) { swing += a.pow; } }
            q.safe = swing < static_cast<long long>(me.life) ? 1 : 0;
        }
        // s9fix-deck item 2 (MTG_DUEL_LEAF_MANA, DEFAULT OFF): a race not won and their clock past the calm horizon.
        if (t_leaf_mana && !win && t_opp > LeafManaCalm())
        {
            q.calm = 1;
            q.mana = my_mana;
        }
        return q;
    };
    auto score = [&](const std::vector<RaceAtk>& oatk, const std::vector<RaceBlk>& oblk, long long omat)
    { return score_with(my_atk, oatk, oblk, omat); };
    if (t_leaf_waves == nullptr) { return score(opp_atk, opp_blk, opp_mat); }
    // WAVE RETURNS (DuelChannel.h t_leaf_waves): every held creature counts in their board (it is coming back), and
    // blocks our next attack when its Wave is gone by then (no counter left: sacrificed at our next upkeep).
    std::vector<RaceAtk> hold = opp_atk;
    std::vector<RaceBlk> blk = opp_blk;
    long long omat = opp_mat;
    bool spend_any = false;
    for (const LeafWave& w : *t_leaf_waves)
    {
        spend_any = spend_any || w.left >= 2;
        for (const LeafReturn& h : w.held)
        {
            omat += h.pow + h.tough;
            if (h.pow > 0) { hold.push_back(RaceAtk{ h.pow, h.fly, std::max(0, w.left) + 1, true }); }
            if (w.left <= 0) { blk.push_back(RaceBlk{ h.tough, h.fly || h.reach }); }
        }
    }
    // A creature held by a Wave with no counter left returns as a blocker (blk above): an attacker of ours that only
    // the battlefield's absence of blockers made "unblockable" can be blocked by it (multi-block race, set6 D3).
    std::vector<RaceAtk> mine = my_atk;
    if (blk.size() > opp_blk.size())
    {
        for (RaceAtk& a : mine) { if (a.unblk && !a.unblk_any) { a.unblk = false; } }
    }
    LeafScore best = score_with(mine, hold, blk, omat);
    if (!spend_any) { return best; }
    // SPEND: the Waves with c >= 2 spend c - 1 at the attacker's next combat; they and what they hold are back at 2.
    std::vector<RaceAtk> sp = opp_atk;
    int k = 0;
    for (const LeafWave& w : *t_leaf_waves)
    {
        if (w.left >= 2) { k += w.left - 1; }
        const int back = w.left >= 2 ? 2 : std::max(0, w.left) + 1;
        for (const LeafReturn& h : w.held)
        { if (h.pow > 0) { sp.push_back(RaceAtk{ h.pow, h.fly, back, true }); } }
    }
    std::vector<int> order;   // the attackers present at turn 1, biggest first (ties: list order)
    for (int i = 0; i < static_cast<int>(sp.size()); ++i)
    { if (sp[static_cast<std::size_t>(i)].from <= 1 && sp[static_cast<std::size_t>(i)].tgt) { order.push_back(i); } }
    std::stable_sort(order.begin(), order.end(), [&](int x, int y)
                     { return sp[static_cast<std::size_t>(x)].pow > sp[static_cast<std::size_t>(y)].pow; });
    for (int j = 0; j < static_cast<int>(order.size()) && j < k; ++j) { sp[static_cast<std::size_t>(order[static_cast<std::size_t>(j)])].from = 2; }
    const LeafScore alt = score_with(mine, sp, blk, omat);
    if (best < alt) { best = alt; }
    return best;
}

// W3-MODAL (design 8.4): a modal instant with a mode that changes a combat -- a bounce, the tap-all, a steal, a token
// copy (a blocker), the fog, a regeneration -- is a combat trick for the race lookahead (a counter-only or draw-only
// modal card is not). Param-gated on CardParams::modal_modes: every list without such a card is unchanged.
static bool ModalCombatTrick(const CardParams& p)
{
    for (ModalMode m : p.modal_modes)
    {
        switch (m)
        {
            case ModalMode::BouncePermanent: case ModalMode::BounceNonland: case ModalMode::TapAllOppCreatures:
            case ModalMode::GainControlNonlandMvLe: case ModalMode::TokenCopyOwnCreature:
            case ModalMode::PreventAllCombatDamage: case ModalMode::RegenerateTargetCreature:
                return true;
            default: break;
        }
    }
    return false;
}

TrickList TricksOf(const std::vector<Card>& mainboard)
{
    TrickList out;
    // W3-EOT: with a creature-flash grant in the list (Teferi, Mage of Zhalfir), every creature card is a potential flash
    // blocker, so the block prune must count it (an under-count would make the prune unsound). False for every list
    // without one: byte-identical.
    const bool grant = ListHasCreatureFlashGrant(mainboard);
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->card.IsLand()) { continue; }
        const bool instant = d->card.IsInstant();
        const bool flash = d->card.HasKeyword(Keyword::Flash) || (grant && d->card.IsCreature());
        if (!instant && !flash) { continue; }
        const CardParams& p = d->params;
        const bool combat = (flash && d->card.IsCreature()) || p.damage > 0 || p.power_bonus != 0 || p.tough_bonus != 0
                         || p.destroy_target_creature_max_mv > 0 || p.bounce_opponent_nonland_permanent
                         || p.bounce_target_permanent
                         || p.tuck_to_library || p.boros_charm_modal || p.modal_counter_or_destroy_by_controller_graveyard
                         // P1a: an instant typed destroy (Abrupt Decay's nonland, Smash / Ancient Grudge / Pillage on an
                         // artifact creature or an animated land) can remove a combatant: conservatively a trick.
                         || HasExactDestroyTarget(p)
                         || ModalCombatTrick(p);   // W3-MODAL (design 8.4): Cryptic / Charm / Sublime / Dawn Charm
        if (!combat) { continue; }
        out.push_back(TrickCard{ d->card.m_mana_cost.ManaValue(),
                                 p.sacrifice_mountains_alternative || !p.alt_cost_requires_subtype.empty() });
    }
    return out;
}

int BurnPerCard(const std::vector<Card>& mainboard)
{
    if (mainboard.empty()) { return 0; }
    long long sum = 0;
    for (const Card& c : mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || d->tmpl != CardTemplate::DirectDamage) { continue; }
        if (!d->card.IsInstant() && !d->card.IsSorcery()) { continue; }
        const CardParams& p = d->params;
        if (p.targeting != Targeting::Any && p.targeting != Targeting::Player && p.targeting != Targeting::Multi)
        { continue; }
        if (p.damage_divided || d->card.m_mana_cost.has_x) { continue; }   // not a fixed face amount
        sum += std::max(p.damage, p.landfall_damage);
    }
    return static_cast<int>(sum * 100 / static_cast<long long>(mainboard.size()));
}

bool LeafBurnOn()
{
    static const bool env = EnvOn("MTG_DUEL_LEAF_BURN");   // DEFAULT OFF (a valuation: the USER's call)
    return heurarm::Flag(heurarm::DUEL_LEAF_BURN, env);
}

bool TrickPossible(const TrickList& tricks, int untapped_lands)
{
    for (const TrickCard& t : tricks) { if (t.alt || t.mv <= untapped_lands) { return true; } }
    return false;
}

namespace
{
int UntappedLands(const GameState& s, int who)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == who && p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
// Remove every declaration that leaves an attacker with a SAFE single block unblocked (BlockPrune above). Returns the
// number removed. Never empties the list.
int PruneObviousNoBlocks(const GameState& s, const std::vector<int>& atk_idx, const BlockPrune& bp,
                         std::vector<ctrlblock::Plan>& cands)
{
    if (bp.atk == nullptr || bp.def == nullptr) { return 0; }
    if (TrickPossible(*bp.atk, UntappedLands(s, 0)) || TrickPossible(*bp.def, UntappedLands(s, 1))) { return 0; }
    std::vector<char> safe(atk_idx.size(), 0);
    bool any = false;
    for (const ctrlblock::Plan& c : cands)
    {
        for (std::size_t k = 0; k < atk_idx.size() && k < c.by_atk.size(); ++k)
        {
            if (safe[k] || c.by_atk[k].size() != 1) { continue; }
            const Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
            const Permanent* bp_ = nullptr;   // by_atk holds the blockers' CARD NUMBERS
            for (const Permanent& q : s.battlefield) { if (q.card.m_number == c.by_atk[k][0]) { bp_ = &q; break; } }
            if (bp_ == nullptr) { continue; }
            const Permanent& b = *bp_;
            const int dmg = std::max(0, CombatPowerOf(a, s)) * (CreatureHasDoubleStrike(a, s) ? 2 : 1);
            if (LethalToughness(b, s) > dmg && !CreatureHasDeathtouch(a, s) && !ctrlblock::IsReflector(s, a))
            { safe[k] = 1; any = true; }
        }
    }
    if (!any) { return 0; }
    std::vector<ctrlblock::Plan> kept;
    for (ctrlblock::Plan& c : cands)
    {
        bool drop = false;
        for (std::size_t k = 0; k < atk_idx.size() && !drop; ++k)
        { if (safe[k] && (k >= c.by_atk.size() || c.by_atk[k].empty())) { drop = true; } }
        if (!drop) { kept.push_back(std::move(c)); }
    }
    const int removed = static_cast<int>(cands.size() - kept.size());
    if (kept.empty()) { return 0; }   // cannot happen (a safe block is a declaration), but never empty the list
    cands = std::move(kept);
    return removed;
}
}   // namespace

std::vector<char> StageAdmitMask(int n, int cap, int pinned, const std::function<bool(int)>& survives)
{
    std::vector<char> keep(static_cast<std::size_t>(std::max(0, n)), 0);
    if (n <= 0) { return keep; }
    int left = cap;   // the scored slots (`pinned` rides on top)
    auto admit = [&](int i)
    {
        if (left <= 0 || keep[static_cast<std::size_t>(i)]) { return; }
        keep[static_cast<std::size_t>(i)] = 1;
        --left;
    };
    admit(0);   // the first candidate: no block / no exile
    if (pinned >= 0 && pinned < n) { keep[static_cast<std::size_t>(pinned)] = 1; }
    // Stage 1: every candidate the defender survives (enumeration order); stage 2: the rest, in order.
    for (int i = 1; i < n && left > 0; ++i)
    {
        if (!keep[static_cast<std::size_t>(i)] && survives(i)) { admit(i); }
    }
    for (int i = 1; i < n && left > 0; ++i) { admit(i); }
    return keep;
}

void StageBlockCandidates(const GameState& s, const std::vector<int>& atk_idx, std::vector<ctrlblock::Plan>& cands,
                          int& rule_at)
{
    const int n = static_cast<int>(cands.size());
    if (n <= ctrlblock::kEnumerateCap || atk_idx.empty()) { return; }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    const int life = s.players[static_cast<std::size_t>(defender)].life;
    // The first declaration is no block when it is legal (a lure / Sisters requirement may forbid it); the rule's
    // declaration rides on top of the kEnumerateCap slots, as it always did. (S8 wave: the order is StageAdmitMask,
    // shared with the Wave search's StageWaveSubsets; the same steps as before, moved, byte for byte.)
    const std::vector<char> keep = StageAdmitMask(n, ctrlblock::kEnumerateCap, rule_at, [&](int i)
        { return ctrlblock::IncomingDamage(s, atk_idx, cands[static_cast<std::size_t>(i)]) < life; });
    std::vector<ctrlblock::Plan> out;
    out.reserve(static_cast<std::size_t>(ctrlblock::kEnumerateCap) + 1);
    int new_rule = -1;
    for (int i = 0; i < n; ++i)
    {
        if (!keep[static_cast<std::size_t>(i)]) { continue; }
        if (i == rule_at) { new_rule = static_cast<int>(out.size()); }
        out.push_back(std::move(cands[static_cast<std::size_t>(i)]));
    }
    cands = std::move(out);
    rule_at = new_rule;
}

ctrlblock::Plan SearchBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                             bool unlimited, std::string* info, BlockSearchStats* stats, const BlockPrune* prune,
                             LeafScore* score_out)
{
    // ai/BlockingMemo.h: `s` is read-only here -- the rule, the enumeration, the staging's IncomingDamage per
    // declaration and the prune all read one board's facts (the probes below are copies: they miss).
    const ctrlblock::FactMemoScope fact_memo(s);
    int total = 0;
    bool capped = false;
    const bool pruning = prune != nullptr && prune->atk != nullptr;
    // S8 THE SURVIVAL STAGE (set8 S8__Merfolk__Stompy__01 seq 54). At a finite budget only kEnumerateCap declarations
    // are scored. They used to be the FIRST kEnumerateCap in enumeration order (fewest blockers first), so a block that
    // needs the whole team was never scored: Merfolk at 8, four untapped 4/4s against Ghalta + Craterhoof + two elves
    // (175 declarations), every surviving declaration used all four blockers (positions 96-175), and it declared no
    // blocks into 21 damage. USER: "A budget may re-price work, it may not make a line unfindable" -- so the cap is now
    // an ADMISSION ORDER over a larger pool (StageBlockCandidates: no block, the rule's declaration, then every
    // declaration the defender survives by the IncomingDamage estimate, then the rest), still scored in enumeration
    // order (ties: the earlier declaration, as before). At an unlimited budget every declaration is enumerated and
    // scored, exactly as before; a combat with at most kEnumerateCap declarations is unchanged at every budget.
    // MTG_DUEL_BLOCK_STAGE (DEFAULT ON; =0 = the old first-kEnumerateCap cut, byte for byte: the A/B control arm only).
    static const bool s_stage = EnvOn("MTG_DUEL_BLOCK_STAGE", true);
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk_idx);
    int pruned = 0;
    const int cap = unlimited ? ctrlblock::kEnumerateCountLimit
                  : !s_stage  ? (pruning ? 4 * ctrlblock::kEnumerateCap : ctrlblock::kEnumerateCap)
                              : std::max(ctrlblock::kEnumerateStagePool, pruning ? 4 * ctrlblock::kEnumerateCap : 0);
    std::vector<ctrlblock::Plan> cands = ctrlblock::EnumerateDeclarations(s, atk_idx, cap, &total, &capped);
    if (pruning && !s_stage && !unlimited)
    {
        pruned = PruneObviousNoBlocks(s, atk_idx, *prune, cands);
        if (static_cast<int>(cands.size()) > ctrlblock::kEnumerateCap)
        { cands.resize(static_cast<std::size_t>(ctrlblock::kEnumerateCap)); }
    }
    else if (pruning)
    {
        // The rule's declaration takes the prune like any other (appended first when the pool did not reach it), so
        // "unless the prune removed it" below is decided on the declaration itself, not on where the pool ended.
        const bool appended = ctrlblock::MatchDeclaration(s, atk_idx, cands, rule) < 0;
        if (appended) { cands.push_back(rule); }
        pruned = PruneObviousNoBlocks(s, atk_idx, *prune, cands);
        if (appended && pruned > 0 && ctrlblock::MatchDeclaration(s, atk_idx, cands, rule) < 0) { --pruned; }
    }
    int rule_at = ctrlblock::MatchDeclaration(s, atk_idx, cands, rule);
    // The rule's declaration is always included -- unless the prune removed it (it left a safely blocked attacker
    // unblocked): then rule_at stays -1 and the declaration counts as deviating from the attacker's prediction.
    const bool old_shape = !s_stage && !unlimited;
    if (rule_at < 0 && (old_shape ? pruned == 0 : !pruning))
    { cands.push_back(rule); rule_at = static_cast<int>(cands.size()) - 1; }
    // duel-prunes item 5 (diagnostic): a finite budget cut this search's candidate pool (the [budget-bind] record).
    if (!unlimited && (capped || static_cast<int>(cands.size()) > ctrlblock::kEnumerateCap)) { ++bindlog::t_pool; }
    if (!old_shape && !unlimited && static_cast<int>(cands.size()) > ctrlblock::kEnumerateCap)
    { StageBlockCandidates(s, atk_idx, cands, rule_at); }
    if (cands.empty())
    {
        if (score_out) { *score_out = DefenderLeaf(s, prune ? prune->defender_provider : nullptr); }
        return ctrlblock::Plan{ std::vector<std::vector<int>>(atk_idx.size()) };
    }
    // duel-prunes item 3: THE ONE-DECLARATION FOLD (MTG_DUEL_BLOCK_ONE_FOLD, DEFAULT ON; =0 scores it anyway -- the identity
    // check's control arm). With exactly one candidate left -- the common case is no legal block at all (every attacker
    // unblockable for this defender: islandwalk into Islands, flyers into a ground team, no untapped creature), where the
    // enumeration holds only "no block" -- the loop below can only choose index 0, so its probe (a GameState copy, a
    // combat resolution and a DefenderLeaf) decides nothing. SOUND: the returned declaration and the stats are what the
    // loop yields (cands 1, chosen 0); nothing in the probe writes outside its copy (the reveal log is paused, ForcePlan is
    // cleared, DefenderLeaf only reads) and no budget is charged there. Skipped only when no caller reads the score
    // (score_out) or the info line (both need the probe's LeafScore).
    static const bool s_one_fold = EnvOn("MTG_DUEL_BLOCK_ONE_FOLD", true);
    if (s_one_fold && cands.size() == 1 && score_out == nullptr && info == nullptr)
    {
        if (stats) { stats->cands = 1; stats->chosen = 0; stats->rule_at = rule_at; stats->pruned = pruned; }
        duelprune::Stats().block_one.fetch_add(1, std::memory_order_relaxed);
        return cands[0];
    }
    int best = -1;
    LeafScore best_score;
    // set6 row D item 2 (MTG_DUEL_LEAF_BURN): both sides' public burn reach in the race leaf, for this search only.
    const LeafBurn burn{ prune ? prune->atk_burn : 0, prune ? prune->def_burn : 0 };
    const LeafBurn* const saved_burn = t_leaf_burn;
    if (prune != nullptr && (burn.atk > 0 || burn.def > 0) && LeafBurnOn()) { t_leaf_burn = &burn; }
    struct RestoreBurn { const LeafBurn* v; ~RestoreBurn() { t_leaf_burn = v; } } restore_burn{ saved_burn };
    // s9fix-deck item 2 (MTG_DUEL_LEAF_MANA, DEFAULT OFF): the calm-board mana key, for this search's declarations only
    // (the real block and the lookahead's notional blocks; the other DefenderLeaf users keep their score).
    const bool saved_mana = t_leaf_mana;
    t_leaf_mana = LeafManaOn();
    struct RestoreMana { bool v; ~RestoreMana() { t_leaf_mana = v; } } restore_mana{ saved_mana };
    {
        RevealLogPause pause;   // the probes' reveals and choosers are not the real game's
        const bool dcost = duelcost::TraceOn();
        const auto w0 = dcost ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        for (int i = 0; i < static_cast<int>(cands.size()); ++i)
        {
            GameState probe = s;
            ctrlblock::ForcePlanForTest(&cands[static_cast<std::size_t>(i)]);
            ResolveCombatDamage(probe, atk_idx, exalted_bonus, /*collect_descs=*/false, declared_n);
            ctrlblock::ForcePlanForTest(nullptr);
            const LeafScore sc = DefenderLeaf(probe, prune ? prune->defender_provider : nullptr);
            // s11fix-sb item 3 (MTG_DUEL_BLOCK_TRACE, DIAGNOSTIC, print-only): each scored declaration's leaf and the
            // defender's board after the probe's combat (did a dies trigger -- Vaultborn Tyrant's token copy -- run?).
            static const bool s_btrace = EnvOn("MTG_DUEL_BLOCK_TRACE");
            if (s_btrace)
            {
                std::string desc, board;
                for (const std::string& d : ctrlblock::DescribePlan(s, atk_idx, cands[static_cast<std::size_t>(i)]))
                { desc += (desc.empty() ? "" : ",") + d; }
                const int def = 1 - probe.active_player_index;
                for (const Permanent& q : probe.battlefield)
                {
                    if (q.controller_index != def || !CreatureNow(q)) { continue; }
                    board += q.card.m_name.str() + (q.is_token ? "(tok)" : "") + "; ";
                }
                std::fprintf(stderr, "[block-trace] T%d cand=%d plan=%s tier=%d clock=%d clock2=%d board=%lld life=%lld "
                             "def_life=%d def_creatures=[%s]\n", s.turn_number, i, desc.empty() ? "-" : desc.c_str(),
                             sc.tier, sc.clock, sc.clock2, sc.board, sc.life,
                             probe.players[static_cast<std::size_t>(def)].life, board.c_str());
            }
            if (best < 0 || best_score < sc) { best = i; best_score = sc; }
        }
        // duel-speed P1 (MTG_DUEL_BLOCK_PRICE, DEFAULT OFF; DuelSpeed.h DuelBlockPriceOn): the declarations just scored,
        // and the staged pool (1 unit per 64), are charged to the decision budget. Every declaration was scored; only
        // the decision's remaining budget moves. TurnSolver::ChargeDecisionUnits is a no-op on a null budget (unlimited,
        // or no decision frame): inert there.
        if (DuelBlockPriceOn())
        {
            static const int s_units = std::max(1, EnvInt("MTG_DUEL_BLOCK_PRICE_UNITS", 4));   // value-carrying
            const long long n = static_cast<long long>(cands.size()) * s_units + total / 64;
            TurnSolver::ChargeDecisionUnits(TurnSolver::DecisionBudget(),
                                            static_cast<int>(std::min<long long>(n, 1LL << 30)));
        }
        ++duelcost::t_blk_calls;
        duelcost::t_blk_decl += static_cast<long long>(cands.size());
        // duel-speed: the lookahead's combat work (counted always; priced only under MTG_DUEL_COMBAT_PRICED, DEFAULT OFF).
        duelspeed::CombatWork(duelcost::kCwStaged, total);
        duelspeed::CombatWork(duelcost::kCwDecl, static_cast<long long>(cands.size()));
        if (dcost)
        {
            duelcost::t_blk_us += std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - w0).count();
        }
    }
    if (score_out) { *score_out = best_score; }
    if (stats)
    {
        stats->cands = static_cast<int>(cands.size()); stats->chosen = best; stats->rule_at = rule_at;
        stats->pruned = pruned;
    }
    if (info)
    {
        std::string plan;
        for (const std::string& d : ctrlblock::DescribePlan(s, atk_idx, cands[static_cast<std::size_t>(best)]))
        { plan += (plan.empty() ? "" : ",") + d; }
        *info = "cands=" + std::to_string(cands.size()) + " total=" + std::to_string(total)
              + " capped=" + std::to_string(capped ? 1 : 0) + " chosen=" + std::to_string(best)
              + " rule=" + std::to_string(rule_at) + " tier=" + std::to_string(best_score.tier)
              + " clock=" + std::to_string(best_score.clock) + " plan=" + (plan.empty() ? "-" : plan);
    }
    return cands[static_cast<std::size_t>(best)];
}

bool SearchDevilKillChoice(const GameState& s, int defender, int amount, int devil_number,
                           const DecisionProvider* defender_provider)
{
    int di = -1;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.card.m_number == devil_number && p.controller_index == 1 - defender) { di = i; break; }
    }
    if (di < 0) { return true; }
    GameState take = s;
    LoseLife(take, defender, amount);
    take.battlefield.erase(take.battlefield.begin() + di);
    const LeafScore take_score = DefenderLeaf(take, defender_provider);
    const BlockPrune bp{ nullptr, nullptr, defender_provider };
    LeafScore let_score;
    const bool saved_heal = t_leaf_heal;
    t_leaf_heal = true; // marked damage on a surviving blocker heals at cleanup
    (void)SearchBlocks(s, { di }, 0, 1, /*unlimited=*/false, nullptr, nullptr, &bp, &let_score);
    t_leaf_heal = saved_heal;
    return !(let_score < take_score); // ties retain the prior rule: let the Devil resolve
}

int SearchExchangeChoice(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands,
                         const DecisionProvider* chooser_provider)
{
    if (cands.empty() || chooser != 1 - s.active_player_index) { return -1; }
    const RevealLogPause quiet;   // the scoring copies emit no play events
    int best = -1;
    LeafScore best_score;
    for (const int bi : cands)
    {
        if (bi < 0 || bi >= static_cast<int>(s.battlefield.size())) { continue; }
        GameState c = s;
        if (!ExchangeControl(c, entrant_number, s.battlefield[static_cast<std::size_t>(bi)].card.m_number,
                             "Confusion in the Ranks"))
        { continue; }
        const LeafScore sc = DefenderLeaf(c, chooser_provider);
        if (best < 0 || best_score < sc) { best = bi; best_score = sc; }   // ties: the earlier (engine order)
    }
    return best;
}

bool WaveTargetable(const Permanent& p, const GameState& s)
{
    // Parallax Wave is a white ability. Protection from colored spells does not stop it.
    return FadeExileTargetLegal(s, p, 1 - s.active_player_index)
        && !ProtectedFromSource(p, Card::Bit(Color::White), /*is_spell=*/false);
}

std::vector<std::pair<int, int>> LiveWaves(const GameState& s, const std::vector<std::pair<int, int>>& waves,
                                           const std::vector<int>& spent)
{
    std::vector<std::pair<int, int>> out;
    for (const auto& [wnum, cnt] : waves)
    {
        const int i = FindBf(s, kProjBase + wnum);
        if (i < 0 || s.battlefield[static_cast<std::size_t>(i)].controller_index == s.active_player_index) { continue; }
        const int left = cnt - static_cast<int>(std::count(spent.begin(), spent.end(), wnum));
        if (left > 0) { out.emplace_back(wnum, left); }
    }
    return out;
}

bool LiveCanPay(const GameState& s, GameState responder, const ManaCost& cost)
{
    std::vector<Permanent>& bf = responder.battlefield;
    bf.erase(std::remove_if(bf.begin(), bf.end(), [&](Permanent& p)
             {
                 if (p.controller_index != responder.active_player_index) { return false; }
                 const int i = FindBf(s, kProjBase + p.card.m_number);
                 if (i < 0 || s.battlefield[static_cast<std::size_t>(i)].controller_index == s.active_player_index)
                 { return true; }
                 if (s.battlefield[static_cast<std::size_t>(i)].tapped) { p.tapped = true; }
                 return false;
             }), bf.end());
    // An Aura whose host is gone goes too (no SBA call on the copy: it would emit play events).
    for (bool again = true; again; )
    {
        again = false;
        for (std::size_t i = 0; i < bf.size(); ++i)
        {
            const int host = bf[i].aura_attached_to;
            if (host == 0 || FindBf(responder, host) >= 0) { continue; }
            bf.erase(bf.begin() + static_cast<std::ptrdiff_t>(i));
            again = true;
            break;
        }
    }
    // THE EXACT PAYMENT (duel Claude-play sweep 2, 2026-12-25; opresp::PayMana's shape): the executor's real payer on
    // this copy -- the shared payment when the flat pool allows it, else the direct payer. The flat pool alone is
    // optimistic about colour (a dual's `wild` pays any pip; a colored_creature_only land pays a noncreature spell), so
    // it is never the answer by itself. A probe: no play events, no reveals.
    TapSpeculationScope spec;
    RevealLogPause pause;
    ManaPool pool = AvailableManaPool(responder);
    if (pool.CanPay(cost))
    {
        GameState trial = responder;
        if (TapForCostSharedOnce(trial, cost, /*for_creature=*/false, 0, &pool, /*honor_legacy_cco=*/false)) { return true; }
    }
    return TapForCostDirect(responder, cost, /*for_creature=*/false);
}

void RebuildAttackers(const GameState& s, const std::vector<int>& nums, int declared_n, std::vector<int>& atk_idx,
                      int& declared_out)
{
    atk_idx.clear();
    declared_out = 0;
    for (int k = 0; k < static_cast<int>(nums.size()); ++k)
    {
        const int i = FindBf(s, nums[static_cast<std::size_t>(k)]);
        if (i < 0) { continue; }
        atk_idx.push_back(i);
        if (declared_n < 0 || k < declared_n) { ++declared_out; }
    }
}

LeafReturn ReturnStatsOf(const Permanent& p, const GameState& s)
{
    LeafReturn h;
    h.pow   = std::max(0, CombatPowerOf(p, s));
    h.tough = std::max(1, LethalToughness(p, s));
    h.fly   = ctrlblock::HasFlying(p, s);
    h.reach = ctrlblock::HasReach(p, s);
    return h;
}

std::vector<LeafWave> LeafWavesOf(const GameState& s, const std::vector<std::pair<int, int>>& waves)
{
    std::vector<LeafWave> out;
    for (const auto& [num, left] : waves)
    {
        LeafWave w;
        w.left = std::max(0, left);
        for (const Card& c : s.exile)
        {
            if (!CardIsExileUntilLeaves(c) || ExileUntilLeavesSource(c) != num || !c.IsCreature()) { continue; }
            Permanent q;   // the card as it would return: a new object, untapped, its printed / projected self
            q.card = c;
            q.card.m_staged_expiry = 0;
            q.controller_index = ExileUntilLeavesOwner(c);
            q.owner_index = q.controller_index;
            q.def_absent = IsProjection(c.m_number) && CardDatabase::Instance().LookupCached(c) == nullptr;
            w.held.push_back(ReturnStatsOf(q, s));
        }
        out.push_back(std::move(w));
    }
    return out;
}

// F2 (ee-census-losses D2, Merfolk__EE__01): THE RESERVE FOR AN OPALESCENCE IN HAND. With an Opalescence in our hand that
// we can cast in our next main phase, the loop runs on our next turn (our own end step, or their next begin-combat), so
// a Wave that ends THIS turn with enough counters gets every counter spent now back and exiles the creatures for good
// -- the refund WP9b gives the loop at this turn's end step. "Enough" is one more than the loop's own need, for our
// fading upkeep (CR 702.32a: a counter comes off before we can cast Opalescence): the Wave itself + each Sterling Grove
// whose shroud grant must be exiled first + 1. Two Groves shroud each other (WaveSelfTargetEnablers finds no enabler):
// no loop, 0. "Castable" counts mana SOURCES only (each land 1, each land Aura's extra, + 1 for a land in hand), not
// colours. 0 when Opalescence is already ours on the battlefield (WaveLoopNeed's own case), when none is in hand, or
// when we hold no Wave with a counter. Nothing is removed by its use: SearchWaveBlocks still scores every subset,
// "spend everything" included (a lethal attack still takes it); only the refund's premise widens.
int WaveReserveAhead(const GameState& s)
{
    if (!s.deck_has_wave_opal_sweep) { return 0; }
    const Player& me = s.players[0];
    const CardDefinition* opal_def = nullptr;
    bool land_in_hand = false;
    for (const Card& h : me.hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(h);
        if (d == nullptr) { continue; }
        if (d->params.static_animate_other_nonaura_enchantments_mv && opal_def == nullptr) { opal_def = d; }
        land_in_hand = land_in_hand || d->card.IsLand();
    }
    if (opal_def == nullptr) { return 0; }
    int sources = land_in_hand ? 1 : 0, groves = 0;
    bool wave = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (d->params.static_animate_other_nonaura_enchantments_mv) { return 0; }   // WaveLoopNeed's case
        if (p.card.IsLand()) { ++sources; }
        if (d->params.is_land_aura) { sources += std::max(0, d->params.land_aura_extra_mana); }
        if (d->params.grants_other_enchantments_shroud && !d->params.is_aura) { ++groves; }
        wave = wave || (d->params.fade_exile_target_creature && p.fade_counters > 0);
    }
    if (!wave || groves >= 2 || sources < opal_def->card.m_mana_cost.ManaValue()) { return 0; }
    return groves + 2;
}

int WaveLoopNeed(const GameState& s)
{
    static const bool on = EnvOn("MTG_DUEL_WAVE_LOOP_REFUND", true);
    if (!on || !s.deck_has_wave_opal_sweep) { return 0; }
    bool opal = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; break; }
    }
    if (!opal)
    {
        // F2 (ee-census-losses D2; WaveReserveAhead): an Opalescence in HAND castable in our next main phase.
        // MTG_DUEL_WAVE_RESERVE_AHEAD, DEFAULT OFF: a change to what the response model SCORES (the refund's premise
        // widens), not a prune and not an order, so it is measured before it is adopted (the USER's call).
        static const bool ahead_env = EnvOn("MTG_DUEL_WAVE_RESERVE_AHEAD");   // DEFAULT OFF; per job: heurarm flags
        return heurarm::Flag(heurarm::EE_WAVE_RESERVE_AHEAD, ahead_env) ? WaveReserveAhead(s) : 0;
    }
    int need = 0;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& w = s.battlefield[static_cast<std::size_t>(i)];
        if (w.controller_index != 0 || w.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(w.card);
        if (d == nullptr || !d->params.fade_exile_target_creature) { continue; }
        std::vector<int> en;
        if (!WaveSelfTargetEnablers(s, 0, i, en)) { continue; }
        const int n = static_cast<int>(en.size()) + 1;
        need = need == 0 ? n : std::min(need, n);
    }
    return need;
}

int WaveSurvivalDamage(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus)
{
    if (atk_idx.empty()) { return 0; }
    const ctrlblock::Plan plan = ctrlblock::RulePlan(s, atk_idx);
    int dmg = ctrlblock::IncomingDamage(s, atk_idx, plan);
    if (exalted_bonus > 0)
    {
        // The exalted bonus rides on each attacker's power in the combat core (Combat.cpp base_pw); IncomingDamage reads
        // the creature's own power, so add it for every attacker the rule leaves unblocked.
        for (std::size_t k = 0; k < atk_idx.size(); ++k)
        { if (k >= plan.by_atk.size() || plan.by_atk[k].empty()) { dmg += exalted_bonus; } }
    }
    return dmg;
}

void StageWaveSubsets(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int exalted_bonus,
                      std::vector<std::vector<int>>& subsets)
{
    const int n = static_cast<int>(subsets.size());
    if (n <= kWaveSubsetCap || atk_idx.empty()) { return; }
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const int defender = 1 - s.battlefield[static_cast<std::size_t>(atk_idx[0])].controller_index;
    const int life = s.players[static_cast<std::size_t>(defender)].life;
    // One scratch copy; each subset restores its battlefield and removes W's attackers (the lookahead's removal, not
    // the owner's exile: an estimate, no leave triggers), so a lord W takes away stops pumping the rest (Elvish
    // Archdruid), and an until-end-of-turn pump already given (Craterhoof's) stays on the attackers that are left.
    GameState est = s;
    std::vector<int> atk2;
    const std::vector<char> keep = StageAdmitMask(n, kWaveSubsetCap, -1, [&](int i)
    {
        est.battlefield = s.battlefield;
        for (int num : subsets[static_cast<std::size_t>(i)])
        {
            const int b = FindBf(est, num);
            if (b >= 0) { est.battlefield.erase(est.battlefield.begin() + b); }
        }
        int decl2 = 0;
        RebuildAttackers(est, nums, declared_n, atk2, decl2);
        return WaveSurvivalDamage(est, atk2, exalted_bonus) < life;
    });
    std::vector<std::vector<int>> out;
    out.reserve(static_cast<std::size_t>(kWaveSubsetCap));
    for (int i = 0; i < n; ++i)
    { if (keep[static_cast<std::size_t>(i)]) { out.push_back(std::move(subsets[static_cast<std::size_t>(i)])); } }
    subsets = std::move(out);
}

WaveChoice SearchWaveBlocks(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                            int wave_left, bool unlimited, const BlockPrune* prune, bool real_exile,
                            const std::vector<LeafWave>* waves)
{
    const ctrlblock::FactMemoScope fact_memo(s);   // ai/BlockingMemo.h: `s` is read-only here (the probes are copies)
    WaveChoice out;
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    // Targetable attackers, biggest first (power, ties in attack order): the enumeration order within a subset size.
    std::vector<std::pair<int, int>> tg;   // (power, number)
    for (int i : atk_idx)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (WaveTargetable(p, s)) { tg.emplace_back(std::max(0, CombatPowerOf(p, s)), p.card.m_number); }
    }
    std::stable_sort(tg.begin(), tg.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    const int n = static_cast<int>(tg.size());
    const int kmax = std::min(n, std::max(0, wave_left));
    // Subsets by size (0 first), each size in lexicographic order of the sorted targets.
    // S8 THE WAVE SURVIVAL STAGE (set8 S8__Stompy__EE__00 seq 97-100). At a finite budget only kWaveSubsetCap subsets
    // are scored. They used to be the FIRST kWaveSubsetCap in this order (fewest exiles first), so a defence that needs
    // many exiles was never scored: EE at 10 with a fresh 5-counter Wave against Ghalta -> Craterhoof (+8) and six
    // attackers (63 damage). 1 + 6 + 9 subsets stop at 2 exiles, every one of them lethal, so the tie went to no exile;
    // exiling Elvish Archdruid, Craterhoof and three elves leaves one 9-power elf (the Archdruid's +1 gone) and EE lives
    // at 1. USER: "A budget may re-price work, it may not make a line unfindable" -- so the cap is now an ADMISSION ORDER
    // over a larger pool (StageWaveSubsets, the block search's StageAdmitMask: no exile, then every subset the defender
    // survives by WaveSurvivalDamage -- the rest of the attack against the defender's rule blocks -- then the rest),
    // still scored in enumeration order (ties: the earlier subset, fewer exiles, as before). Each admitted subset is
    // still exiled and its blocks searched and scored by DefenderLeaf: an order, never a pick. At an unlimited budget
    // every subset is enumerated and scored, exactly as before (the 1 << 20 there is a count limit, like
    // ctrlblock::kEnumerateCountLimit: C(n, <= counters) stays far below it in any real combat); a combat with at most
    // kWaveSubsetCap subsets is unchanged at every budget.
    // MTG_DUEL_WAVE_STAGE (DEFAULT ON; =0 = the old first-kWaveSubsetCap cut, byte for byte: the A/B control arm only).
    static const bool s_stage = EnvOn("MTG_DUEL_WAVE_STAGE", true);
    // duel-prunes item 2: THE INTERCHANGEABLE-ATTACKER FOLD (MTG_DUEL_WAVE_TWIN_FOLD, DEFAULT ON; =0 enumerates every
    // subset -- the identity check's control arm). Two targetable attackers of one class of ctrlblock::AttackerClasses
    // (the block enumerator's own attacker fold: SameCombatFacts -- name, P/T, damage, counters, keywords, evasion, combat
    // power / toughness, strikes, deathtouch, lifelink, token-ness, nothing attached -- plus the same possible blockers,
    // menace, max-one-blocker, not named by a forced blocker) are permuted duplicates for the exile: exiling one or the
    // other leaves the same attack, the same blocks to search and the same Wave return (a token ceases to exist either
    // way), up to which of two identical objects remains. So only the CANONICAL subset of each multiset is enumerated --
    // within a class, its first members in `tg` order. That is the lexicographically earliest of the duplicates, i.e.
    // exactly the one the unfolded loop below keeps on a tie (strict `best < sc`, earlier subset wins), so the choice is
    // the one the full enumeration makes whenever the duplicates score alike. Nothing else is removed: every multiset of
    // exiles (count per class) is still scored, and an unlimited budget still reaches each. Under a finite budget the
    // staged pool now fills with distinct subsets instead of duplicates (an admission change only where the pool binds).
    static const bool s_twin = EnvOn("MTG_DUEL_WAVE_TWIN_FOLD", true);   // ctrlblock::AttackerClasses: Blocking.cpp
    std::vector<int> tcls(static_cast<std::size_t>(n), -1);   // [tg index] -> its class (an atk_idx index), -1 = alone
    bool any_twin = false;
    if (s_twin && n > 1)
    {
        const std::vector<int> ac = ctrlblock::AttackerClasses(s, atk_idx);
        for (int j = 0; j < n; ++j)
        {
            for (std::size_t q = 0; q < atk_idx.size(); ++q)
            {
                if (nums[q] != tg[static_cast<std::size_t>(j)].second) { continue; }
                tcls[static_cast<std::size_t>(j)] = q < ac.size() ? ac[q] : static_cast<int>(q);
                break;
            }
        }
        for (int j = 1; j < n && !any_twin; ++j)
        {
            for (int i = 0; i < j; ++i)
            {
                if (tcls[static_cast<std::size_t>(i)] >= 0 && tcls[static_cast<std::size_t>(i)] == tcls[static_cast<std::size_t>(j)])
                { any_twin = true; break; }
            }
        }
    }
    // Canonical: no chosen member of a class has an unchosen earlier member of the same class (c is ascending).
    auto canonical = [&](const std::vector<int>& c)
    {
        if (!any_twin) { return true; }
        for (std::size_t a = 0; a < c.size(); ++a)
        {
            const int ca = tcls[static_cast<std::size_t>(c[a])];
            if (ca < 0) { continue; }
            for (int j = 0; j < c[a]; ++j)
            {
                if (tcls[static_cast<std::size_t>(j)] != ca) { continue; }
                if (std::find(c.begin(), c.begin() + static_cast<std::ptrdiff_t>(a), j) == c.begin() + static_cast<std::ptrdiff_t>(a))
                { return false; }
            }
        }
        return true;
    };
    std::vector<std::vector<int>> subsets;
    const int cap = unlimited ? 1 << 20 : !s_stage ? kWaveSubsetCap : kWaveSubsetStagePool;
    for (int k = 0; k <= kmax && static_cast<int>(subsets.size()) < cap; ++k)
    {
        std::vector<int> c(static_cast<std::size_t>(k));
        for (int j = 0; j < k; ++j) { c[static_cast<std::size_t>(j)] = j; }
        for (;;)
        {
            if (canonical(c))
            {
                std::vector<int> w;
                for (int j : c) { w.push_back(tg[static_cast<std::size_t>(j)].second); }
                subsets.push_back(std::move(w));
            }
            else { duelprune::Stats().wave_twin.fetch_add(1, std::memory_order_relaxed); }
            if (static_cast<int>(subsets.size()) >= cap) { break; }
            int j = k - 1;
            while (j >= 0 && c[static_cast<std::size_t>(j)] == n - k + j) { --j; }
            if (j < 0) { break; }
            ++c[static_cast<std::size_t>(j)];
            for (int q = j + 1; q < k; ++q) { c[static_cast<std::size_t>(q)] = c[static_cast<std::size_t>(q - 1)] + 1; }
        }
    }
    if (s_stage && !unlimited && static_cast<int>(subsets.size()) > kWaveSubsetCap)
    { StageWaveSubsets(s, atk_idx, declared_n, exalted_bonus, subsets); }
    std::vector<LeafWave> base;
    if (waves != nullptr) { base = *waves; }
    else { base.push_back(LeafWave{ std::max(0, wave_left), {} }); }
    const std::vector<LeafWave>* const saved = t_leaf_waves;
    const bool saved_heal = t_leaf_heal;
    t_leaf_heal = true;   // the response searches score survivors healed (a counter is not spent to spare a blocker
                          // damage that wears off at cleanup)
    bool have = false;
    LeafScore best;
    for (const std::vector<int>& w : subsets)
    {
        GameState probe = s;
        if (!w.empty())
        {
            if (real_exile)
            {
                RevealLogPause pause;
                ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Exile, w);
            }
            else
            {
                for (int num : w) { const int i = FindBf(probe, num); if (i >= 0) { probe.battlefield.erase(probe.battlefield.begin() + i); } }
            }
        }
        std::vector<int> atk2;
        int decl2 = 0;
        RebuildAttackers(probe, nums, declared_n, atk2, decl2);
        // The Wave returns: W paid by the first Waves first (as the spend is made), each exiled attacker held by its
        // payer -- a token is not (it ceased to exist, CR 111.8).
        std::vector<LeafWave> lw = base;
        {
            std::size_t wi = 0;
            for (int num : w)
            {
                while (wi < lw.size() && lw[wi].left <= 0) { ++wi; }
                if (wi >= lw.size()) { break; }
                --lw[wi].left;
                const int i = FindBf(s, num);
                if (i >= 0 && !s.battlefield[static_cast<std::size_t>(i)].is_token)
                { lw[wi].held.push_back(ReturnStatsOf(s.battlefield[static_cast<std::size_t>(i)], s)); }
            }
            // WP9b THE END-STEP LOOP REFUND (BlockPrune::wave_loop_need): the loop still possible after paying W, the
            // end-step sweep gives the counters back and exiles W's attackers for good -- W cost nothing.
            if (!w.empty() && prune != nullptr && prune->wave_loop_need > 0)
            {
                bool loop = false;
                for (const LeafWave& x : lw) { loop = loop || x.left >= prune->wave_loop_need; }
                if (loop) { lw = base; }
            }
        }
        t_leaf_waves = &lw;
        LeafScore sc;
        BlockSearchStats bs;
        ctrlblock::Plan plan = SearchBlocks(probe, atk2, exalted_bonus, decl2, unlimited, nullptr, &bs, prune, &sc);
        t_leaf_waves = saved;
        ++out.subsets;
        out.cands += bs.cands;
        static const bool s_diag = EnvOn("MTG_DUEL_SWEEP_KEYS_DIAG");
        if (s_diag)
        {
            // WP9b DIAGNOSTIC (log only): each Wave subset's leaf.
            int left = 0; std::size_t held = 0;
            for (const LeafWave& x : lw) { left += x.left; held += x.held.size(); }
            std::fprintf(stderr, "[duel-wavediag] real=%d active=%d n=%zu keys %d/%d/%d/%lld/%lld left=%d held=%zu lives=%d/%d\n",
                         real_exile ? 1 : 0, s.active_player_index, w.size(), sc.tier, sc.clock, sc.clock2, sc.board,
                         sc.life, left, held, s.players[0].life, s.players[1].life);
        }
        if (!have || best < sc) { have = true; best = sc; out.exile = w; out.plan = std::move(plan); }
    }
    t_leaf_heal = saved_heal;
    out.score = best;
    return out;
}

// NC: THE ACTIVE PLAYER'S PRIVATE HAND STAMPS, made public (docs/design/duel-nc.md section 2.8; USER: "we shouldn't read
// the opponent's hand"). Three per-turn stamps name hand cards by NUMBER: m1start_hand_mask (held since main 1: the main-2
// land drop), m1_hand (the main-1 cards declined: order condemnation) and combat_hand (the cards a combat dig put in
// hand). On a determinised copy whose hand is a sample, a stamp naming a hidden card would tell the model WHICH sampled
// cards the real hand holds. What the other side may know is only the counts, so after the sample (`hidden` = the
// numbers of the hidden pool, sorted): the held-since-main-1 bits on hidden cards move to the first that many sampled
// hand cards (after the known ones, nc_known), the combat arrivals to the last that many, and a declined hidden card is no longer named (which hidden
// cards were declined is not known). Entries naming a public card (cast, played, discarded) stay. A function of the
// stamps and the hidden SET only, so the in-process model and the split's scratch (X's stamps carried, its hand a
// sample) restamp alike. Only `player`'s own turn's stamps (they describe the active hand).
static void NcPublicHandStamps(GameState& s, int player, const std::vector<int>& hidden, std::size_t first_sampled)
{
    if (player != s.active_player_index) { return; }
    const std::vector<Card>& hand = s.players[static_cast<std::size_t>(player)].hand;
    auto is_hidden = [&hidden](int n) { return n > 0 && std::binary_search(hidden.begin(), hidden.end(), n); };
    const int seq = s.TurnSeq();
    if (s.m1start_hand_turn == seq)
    {
        std::size_t held = 0;
        for (int n : hidden)
        {
            if (n < 0 || n >= 128) { continue; }
            std::uint64_t& w = s.m1start_hand_mask[n >> 6];
            const std::uint64_t bit = 1ULL << (n & 63);
            if ((w & bit) != 0) { ++held; w &= ~bit; }
        }
        for (std::size_t i = first_sampled; i < hand.size() && i < first_sampled + held; ++i)
        {
            const int n = hand[i].m_number;
            if (n >= 0 && n < 128) { s.m1start_hand_mask[n >> 6] |= 1ULL << (n & 63); }
        }
    }
    // A main-2 stager snapshots held cards (and, for one provider, public
    // lands). Keep the public bits, but remap any hidden held-card bits to the
    // sampled hand just as the main-1 held stamp does.
    if (s.m2_stage_turn == seq)
    {
        std::size_t held = 0;
        for (int n : hidden)
        {
            if (n < 0 || n >= 128) { continue; }
            std::uint64_t& w = s.m2_prestaged_mask[n >> 6];
            const std::uint64_t bit = 1ULL << (n & 63);
            if ((w & bit) != 0) { ++held; w &= ~bit; }
        }
        for (std::size_t i = first_sampled; i < hand.size() && i < first_sampled + held; ++i)
        {
            const int n = hand[i].m_number;
            if (n >= 0 && n < 128) { s.m2_prestaged_mask[n >> 6] |= 1ULL << (n & 63); }
        }
    }
    if (s.m1_hand_turn == seq)
    {
        std::uint8_t k = 0;
        for (std::uint8_t i = 0; i < s.m1_hand_n && i < GameState::kM1HandCap; ++i)
        {
            if (!is_hidden(s.m1_hand[i])) { s.m1_hand[k++] = s.m1_hand[i]; }
        }
        for (std::uint8_t i = k; i < s.m1_hand_n && i < GameState::kM1HandCap; ++i) { s.m1_hand[i] = 0; }
        s.m1_hand_n = k;
    }
    if (s.combat_hand_turn == static_cast<std::int16_t>(seq))
    {
        std::size_t from = hand.size();
        for (std::uint8_t& c : s.combat_hand)
        {
            if (!is_hidden(c)) { continue; }
            c = 0;
            while (from > 0)
            {
                const int n = hand[--from].m_number;
                if (n > 0 && n < 256) { c = static_cast<std::uint8_t>(n); break; }
            }
        }
    }
}

void Determinise(GameState& s, int player, std::uint64_t seed) { DeterminiseSample(s, player, seed, 0); }

void SampleFaceDownHiddenCards(GameState& s, int player, std::uint64_t seed, const std::vector<Card>& face_reals)
{
    if (!t_nc_canon || face_reals.empty()) { return; }
    Player& p = s.players[static_cast<std::size_t>(player)];
    std::vector<Card> identities;
    identities.reserve(face_reals.size() + p.hand.size() + p.library.size());
    for (const Card& c : face_reals)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && (d->params.morph_cost.has_value() || d->params.megamorph_cost.has_value()))
        { identities.push_back(d->card); }
    }
    const std::size_t face_count = identities.size();
    if (face_count == 0) { return; }
    std::vector<Card*> hidden_morphs;
    const bool revealed = t_nc_known && HandRevealed(s, player);
    auto add_hidden = [&](Card& c)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d == nullptr || !(d->params.morph_cost.has_value() || d->params.megamorph_cost.has_value())) { return; }
        hidden_morphs.push_back(&c);
        identities.push_back(d->card);
    };
    for (Card& c : p.hand)
    { if (!t_nc_known || !(revealed || c.m_public_known || c.m_is_staged)) { add_hidden(c); } }
    const bool top_known = t_nc_known && !p.library.empty()
                        && ((p.library.KnownTopRun() >= 1 && p.library.RawAt(0).m_public_known)
                            || (duelhook::t_reveal_fix && NcLibraryTopRevealed(s, player)));   // + Courser (7.9.1)
    for (std::size_t i = top_known ? 1 : 0; i < p.library.size(); ++i)
    { add_hidden(p.library.RawAt(i)); }
    std::sort(identities.begin(), identities.end(), [](const Card& a, const Card& b)
    { return a.m_name.str() < b.m_name.str(); });
    std::sort(hidden_morphs.begin(), hidden_morphs.end(), [](const Card* a, const Card* b)
    { return a->m_number < b->m_number; });
    std::mt19937_64 rng(seed ^ 0x4D4F525048464143ull);
    std::shuffle(identities.begin(), identities.end(), rng);
    for (std::size_t i = 0; i < hidden_morphs.size(); ++i)
    {
        Card& slot = *hidden_morphs[i];
        Card sampled = identities[face_count + i];
        sampled.m_number = slot.m_number;
        sampled.m_public_known = slot.m_public_known;
        sampled.m_is_staged = slot.m_is_staged;
        sampled.m_impulse_no_land = slot.m_impulse_no_land;
        sampled.m_staged_expiry = slot.m_staged_expiry;
        slot = sampled;
    }
}

void DeterminiseSample(GameState& s, int player, std::uint64_t seed, int sample)
{
    if (t_nc_canon)
    {
        const std::vector<Card> faces = RealFaceDownCards(s, player);
        if (!faces.empty())
        {
            SampleFaceDownHiddenCards(s, player, seed, faces);
            for (Permanent& p : s.battlefield)
            {
                if (p.owner_index != player) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d != nullptr && !d->params.face_down_real_name.empty() && !p.card.m_public_known)
                { p.card.Rename("Face-down creature"); }
            }
            for (StackEntry& e : s.stack)
            {
                if (e.controller_index != player) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
                if (d != nullptr && !d->params.face_down_real_name.empty() && !e.source.m_public_known)
                {
                    e.source.Rename("Face-down creature");
                    e.face_up_on_resolve = false;
                    e.tutor_target.clear();
                }
            }
        }
    }
    Player& p = s.players[static_cast<std::size_t>(player)];
    const std::size_t h = p.hand.size();
    std::vector<int> hidden_nums;   // NC: the hidden pool's numbers (NcPublicHandStamps)
    if (!t_nc_canon)
    {
        // cand11's determinisation (the clairvoyant arm): one shuffle of hand + library in their real order.
        for (Card& c : p.hand) { p.library.push_back(std::move(c)); }
        p.hand.clear();
        p.library.Shuffle(seed);
        for (std::size_t i = 0; i < h && !p.library.empty(); ++i) { p.hand.push_back(p.library.DrawTop()); }
        return;
    }
    // A first draw is relevant to Miracle as a yes/no turn stamp. Keeping its
    // real card number in a sampled model lets a private identity reach search
    // keys even when the drawn card itself was replaced by the sample.
    if (p.first_draw_card_number_this_turn != 0) { p.first_draw_card_number_this_turn = 1; }
    // NC: what the other side KNOWS stays (t_nc_known, docs/design/duel-nc.md 7.5): a hand card that entered publicly or
    // is staged face up, and a card revealed onto the top that the owner still knows is there. A hand the other player
    // sees (HandRevealed: Telepathy, duel-nc.md 7.8) is known whole.
    std::vector<Card> keep;
    std::vector<Card> hidden_hand;
    const bool revealed = t_nc_known && HandRevealed(s, player);
    int unstamped = 0;   // hidden hand cards the keep bookkeeping never saw enter (nckeep falls back)
    for (Card& c : p.hand)
    {
        if (t_nc_known && (revealed || c.m_public_known || c.m_is_staged)) { keep.push_back(std::move(c)); }
        else { if (!c.m_priv_hand) { ++unstamped; } hidden_hand.push_back(std::move(c)); }
    }
    const bool top_known = t_nc_known && !p.library.empty()
                        && ((p.library.KnownTopRun() >= 1 && p.library.RawAt(0).m_public_known)
                            || (duelhook::t_reveal_fix && NcLibraryTopRevealed(s, player)));   // + Courser (7.9.1)
    std::optional<Card> top;
    if (top_known) { top = p.library.RawAt(0); }
    // The hidden MULTISET in a canonical order, then the seeded shuffle (see the header).
    std::vector<Card> pool;
    pool.reserve(p.library.size() + h);
    for (std::size_t i = top_known ? 1 : 0; i < p.library.size(); ++i) { pool.push_back(p.library.RawAt(i)); }
    for (Card& c : hidden_hand) { pool.push_back(std::move(c)); }
    std::stable_sort(pool.begin(), pool.end(), [](const Card& a, const Card& b)
    {
        if (a.m_number != b.m_number) { return a.m_number < b.m_number; }
        return a.m_name.str() < b.m_name.str();
    });
    p.hand.clear();
    p.library.assign(pool.begin(), pool.end());
    s.top_stacked_turn        = -1;   // the owner's private knowledge of a stacked top
    s.top_stacked_card_number = -1;
    hidden_nums.reserve(pool.size());
    for (const Card& c : pool) { hidden_nums.push_back(c.m_number); }   // (sorted: the canonical order)
    // MULLIGAN-KEEP CONDITIONING (nckeep, duel-nc.md 7.9; MTG_DUEL_NC_KEEPCOND DEFAULT ON since int11, MTG_DUEL_NC_LANDMISS off): the
    // unknown hand is a draw from the posterior given the other side's keep and its public plays since, instead of a
    // uniform draw. The library is the rest of the pool, shuffled with the sample's own seed. False = the uniform path.
    if ((nckeep::t_keepcond || nckeep::t_landmiss) && t_nc_known && !revealed)
    {
        const std::size_t hu_k = h - std::min(h, keep.size());
        std::vector<std::size_t> kc_idx;
        if (nckeep::ConditionedHand(s, player, pool, keep, unstamped, hu_k, seed, sample, kc_idx))
        {
            std::vector<char> taken(pool.size(), 0);
            for (std::size_t i : kc_idx) { taken[i] = 1; }
            std::vector<Card> rest;
            rest.reserve(pool.size());
            for (std::size_t i = 0; i < pool.size(); ++i)
            { if (!taken[i]) { rest.push_back(pool[i]); rest.back().m_priv_hand = false; } }
            p.library.assign(rest.begin(), rest.end());
            std::uint64_t z = seed + static_cast<std::uint64_t>(std::max(sample, 0)) * 0x9E3779B97F4A7C15ull;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            p.library.Shuffle(sample <= 0 ? seed : (z ^ (z >> 31)));
            const std::size_t first_k = keep.size();
            for (Card& c : keep) { p.hand.push_back(std::move(c)); }
            for (std::size_t i : kc_idx)
            {
                Card c = pool[i];
                c.m_priv_hand = true;   // a sampled hidden hand card entered privately (the sampler's own premise)
                if (duelhook::t_reveal_fix) { c.m_public_known = false; }
                p.hand.push_back(std::move(c));
            }
            if (top) { p.library.insert(p.library.begin(), std::move(*top)); }
            NcPublicHandStamps(s, player, hidden_nums, first_k);
            return;
        }
    }
    p.library.Shuffle(seed);
    const std::size_t hu = h - std::min(h, keep.size());   // the hand cards to sample
    const std::size_t first_sampled = keep.size();
    for (Card& c : keep) { p.hand.push_back(std::move(c)); }
    if (sample <= 0)
    {
        for (std::size_t i = 0; i < hu && !p.library.empty(); ++i) { p.hand.push_back(p.library.DrawTop()); }
    }
    else
    {
        // K JOINT SAMPLES (src/ai/NcK.h): sample k's unknown hand is the k-th disjoint hu-sized segment of sample 0's
        // permutation (wrapping when K hands exceed the pool): each sample's hand is uniformly random (unbiased, the true
        // hypergeometric odds) and the K hands share as few cards as the pool allows, so a card likely to be in hand is
        // in some sample's hand far more often than with K independent hands. Its library is the rest, shuffled with its
        // own seed (sampled, never fixed).
        std::vector<Card> perm;
        perm.reserve(p.library.size());
        for (std::size_t i = 0; i < p.library.size(); ++i) { perm.push_back(p.library.RawAt(i)); }
        const std::size_t n = perm.size();
        if (n > 0)
        {
            const std::size_t off = (static_cast<std::size_t>(sample) * hu) % n;
            std::vector<bool> in_hand(n, false);
            for (std::size_t i = 0; i < hu && i < n; ++i)
            {
                in_hand[(off + i) % n] = true;
                p.hand.push_back(perm[(off + i) % n]);
            }
            std::vector<Card> rest;
            rest.reserve(n);
            for (std::size_t i = 0; i < n; ++i) { if (!in_hand[i]) { rest.push_back(std::move(perm[i])); } }
            p.library.assign(rest.begin(), rest.end());
            std::uint64_t z = seed + static_cast<std::uint64_t>(sample) * 0x9E3779B97F4A7C15ull;   // splitmix64(seed, k)
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            p.library.Shuffle(z ^ (z >> 31));
        }
    }
    // The revealed top goes back on top, still known to its owner (the modelled player put it there).
    if (top) { p.library.insert(p.library.begin(), std::move(*top)); }
    NcPublicHandStamps(s, player, hidden_nums, first_sampled);
}

FovScore FovScoreOf(const GameState& s)
{
    FovScore r;
    GameState v = s;
    v.active_player_index = 0;   // DefenderLeaf scores the non-active player: the responder (player 1)
    if (v.players[1].HasLost()) { r.outcome = 0; }
    else if (v.player_lost_on_draw || v.players[0].HasLost()) { r.outcome = 2; }
    r.leaf = DefenderLeaf(v);
    return r;
}

FovScore FovLeafScore(GameState& probe, int resume, bool cast, int det)
{
    (void)resume;
    (void)cast;
    (void)det;
    return FovScoreOf(probe);
}

std::uint64_t FovDetSeed(std::uint64_t base, int det)
{
    if (det == 0) { return base; }
    std::uint64_t z = base + static_cast<std::uint64_t>(det) * 0x9E3779B97F4A7C15ull;   // splitmix64
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

std::string FovForecastSchedule(int fov_turns, bool close_opp)
{
    std::string s = "X";
    for (int k = 0; k < std::max(1, fov_turns); ++k) { s += k == 0 ? "Y" : "XY"; }
    if (close_opp) { s += "X"; }
    return s;
}

int FovResumeAfter(const GameState& s)
{
    using RA = GameEngine::ResumeAt;
    switch (s.phase)
    {
        case Phase::Beginning:      return static_cast<int>(s.step == Step::Draw ? RA::Main1 : RA::Draw);
        case Phase::PreCombatMain:  return static_cast<int>(RA::Main1);
        case Phase::Combat:         return static_cast<int>(RA::Main2);
        case Phase::PostCombatMain: return static_cast<int>(RA::Main2);
        case Phase::Ending:         return static_cast<int>(s.step == Step::Cleanup ? RA::NewTurn : RA::Cleanup);
    }
    return static_cast<int>(RA::Main2);
}

std::vector<std::vector<int>> FovTargetClasses(const GameState& s, bool every_permanent_enchantment,
                                               const std::vector<int>& attackers, bool fold_spared)
{
    const int me = s.active_player_index;
    std::vector<std::vector<int>> classes;
    std::vector<std::uint64_t> keys;   // parallel; 0 = a singleton (not foldable)
    std::vector<int> linked;
    LandfallTargetLinks(s, linked);
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || OpposingHexproof(s, p, 1 - me) || PermanentHasShroud(p, s)) { continue; }
        if (ProtectedFromSource(p, Card::Bit(Color::Green), /*is_spell=*/true)) { continue; }
        if (!(every_permanent_enchantment || p.card.HasType(CardType::Artifact) || p.card.IsEnchantment())) { continue; }
        if (fold_spared && DestroyTargetSpared(s, p))   // CY2 (the header): a duplicate of the set without it
        {
            sparedfold::g_class_drops.fetch_add(1, std::memory_order_relaxed);
            continue;
        }
        std::uint64_t k = 0;
        bool foldable = CastTriggerTargetFoldKey(s, p, k, &linked) && k != 0;
        if (foldable && std::find(attackers.begin(), attackers.end(), p.card.m_number) != attackers.end())
        { k = (k ^ 0xA77ACCE5ull) * 0x9E3779B97F4A7C15ull; if (k == 0) { foldable = false; } }
        bool placed = false;
        if (foldable)
        {
            for (std::size_t c = 0; c < classes.size(); ++c)
            { if (keys[c] == k) { classes[c].push_back(p.card.m_number); placed = true; break; } }
        }
        if (!placed) { classes.push_back({ p.card.m_number }); keys.push_back(foldable ? k : 0); }
    }
    return classes;
}

int FovCandidateBound(const std::vector<std::vector<int>>& classes, int max_targets, bool unlimited)
{
    const int n = static_cast<int>(classes.size());
    if (max_targets < 1) { return 1; }
    if (max_targets < 2) { return 1 + n; }
    // Pairs: one per two classes and one inside each class of two or more; at a finite budget only among the
    // kFovPairTop best singles' classes.
    const int k = unlimited ? n : std::min(n, kFovPairTop);
    int same = 0;
    if (unlimited) { for (const auto& c : classes) { same += c.size() >= 2 ? 1 : 0; } }
    else { same = k; }   // a bound: the admitted classes may each hold two
    return 1 + n + k * (k - 1) / 2 + same;
}

// MTG_DUEL_FOV_VIAL0_MAJORITY (DuelChannel.h FovMajorityGate; idea-quality, set11 FIX-QUEUE #18 option (c)).
namespace
{
thread_local const FovMajorityGate* t_fov_majority_gate = nullptr;
}  // namespace

const FovMajorityGate* FovMajorityGateActive() { return t_fov_majority_gate; }

ScopedFovMajorityGate::ScopedFovMajorityGate(const GameState& s, bool on,
                                             std::function<bool(const std::vector<int>&)> needs)
    : saved_(t_fov_majority_gate), on_(on && static_cast<bool>(needs))
{
    if (!on_) { return; }
    gate_.state = &s;
    gate_.needs = std::move(needs);
    t_fov_majority_gate = &gate_;
}

ScopedFovMajorityGate::~ScopedFovMajorityGate()
{
    if (on_) { t_fov_majority_gate = saved_; }
}

int FovDetsAtLeastPass(const std::vector<FovScore>& cand, const std::vector<FovScore>& pass, bool race_ties)
{
    const std::size_t n = std::min(cand.size(), pass.size());
    int count = 0;
    for (std::size_t d = 0; d < n; ++d)
    {
        const bool worse = race_ties ? cand[d].RaceLess(pass[d]) : cand[d] < pass[d];
        if (!worse) { ++count; }
    }
    return count;
}

bool FovMajorityAllows(const std::vector<FovScore>& cand, const std::vector<FovScore>& pass, bool race_ties)
{
    if (cand.empty() || cand.size() != pass.size()) { return false; }
    return 2 * FovDetsAtLeastPass(cand, pass, race_ties) > static_cast<int>(cand.size());
}

bool FovTargetsHoldZeroCounterVial(const GameState& s, const std::vector<int>& targets)
{
    for (const Permanent& p : s.battlefield)
    {
        if (p.charge_counters != 0 || p.card.m_name != "Aether Vial") { continue; }
        if (std::find(targets.begin(), targets.end(), p.card.m_number) != targets.end()) { return true; }
    }
    return false;
}

bool DuelFovVial0MajorityOn()
{
    // A decision-rule change (the window's aggregate for a pitched 2-for-1 on a 0-counter Vial), the USER's call
    // (FIX-QUEUE #18): DEFAULT OFF, =1 on.
    static const bool env = EnvOn("MTG_DUEL_FOV_VIAL0_MAJORITY");
    return env;
}

FovSearchResult SearchFovTargets(const GameState& s, const std::vector<std::vector<int>>& classes, int max_targets,
                                 bool unlimited, std::uint64_t seed,
                                 const std::function<int(GameState& probe, std::size_t cand, int det)>& cont,
                                 const FovScorer& score, bool race_ties, int k_dets)
{
    FovSearchResult out;
    const int kd = std::max(1, k_dets);
    const int me = s.active_player_index;
    // Candidates in CANONICAL order (the tie order): pass, pairs, singles. A pair ties a single it contains only when
    // the extra target changed nothing the score sees; destroying it anyway is weakly better (SearchFov's order).
    std::vector<std::pair<int, int>> cls;   // per candidate: its classes (-1 = none)
    out.cands.push_back({});
    cls.emplace_back(-1, -1);
    if (max_targets >= 2)
    {
        for (std::size_t a = 0; a < classes.size(); ++a)
        {
            if (classes[a].size() >= 2)
            {
                out.cands.push_back({ classes[a][0], classes[a][1] });
                cls.emplace_back(static_cast<int>(a), static_cast<int>(a));
            }
            for (std::size_t b = a + 1; b < classes.size(); ++b)
            {
                out.cands.push_back({ classes[a][0], classes[b][0] });
                cls.emplace_back(static_cast<int>(a), static_cast<int>(b));
            }
        }
    }
    const std::size_t first_single = out.cands.size();
    if (max_targets >= 1)
    {
        for (std::size_t a = 0; a < classes.size(); ++a)
        {
            out.cands.push_back({ classes[a][0] });
            cls.emplace_back(static_cast<int>(a), -1);
        }
    }
    std::vector<FovScore> sc(out.cands.size());
    std::vector<char> done(out.cands.size(), 0);
    // MTG_DUEL_FOV_VIAL0_MAJORITY: the gate (DuelChannel.h FovMajorityGate), only for this window's own state; with it,
    // every candidate's K determinisation scores are kept for the majority test at the pick.
    const FovMajorityGate* const gate
        = (FovMajorityGateActive() != nullptr && FovMajorityGateActive()->state == &s) ? FovMajorityGateActive() : nullptr;
    std::vector<std::vector<FovScore>> per_det(gate != nullptr ? out.cands.size() : 0);
    // Per determinisation: the probes already scored and their scores (the identity fold compares like with like).
    struct Seen { int det; int resume; bool cast; std::uint64_t h; GameState st; FovScore f; };
    std::vector<Seen> seen;
    auto eval = [&](std::size_t i)
    {
        done[i] = 1;
        ++out.scored;
        const bool cast = !out.cands[i].empty();
        bool all_folded = true;
        for (int d = 0; d < kd; ++d)
        {
            GameState probe = s;
            {
                RevealLogPause pause;   // the probes' reveals are not the real game's
                if (!out.cands[i].empty()) { ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Destroy, out.cands[i]); }
            }
            const int resume = cont(probe, i, d);
            Determinise(probe, me, FovDetSeed(seed, d));
            const std::uint64_t h = boardid::BoardHash(probe);
            FovScore f;
            bool folded = false;
            for (const Seen& e : seen)
            {
                if (e.det == d && e.h == h && e.resume == resume && e.cast == cast && boardid::BoardsEqual(e.st, probe))
                {
                    f = e.f;
                    folded = true;
                    break;
                }
            }
            if (!folded)
            {
                all_folded = false;
                seen.push_back(Seen{ d, resume, cast, h, probe, FovScore{} });   // (the scorer may change `probe`)
                const std::size_t at = seen.size() - 1;
                f = score(probe, resume, cast, d);
                seen[at].f = f;
            }
            if (gate != nullptr) { per_det[i].push_back(f); }
            if (d == 0) { sc[i] = f; }
            else { sc[i].Add(f); }
        }
        if (all_folded) { ++out.folded; }
    };
    // Evaluation order: pass, the singles, then the admitted pairs (all of them at unlimited budget).
    eval(0);
    for (std::size_t i = first_single; i < out.cands.size(); ++i) { eval(i); }
    std::vector<char> top(classes.size(), 0);
    if (!unlimited)
    {
        std::vector<std::size_t> ord;
        for (std::size_t i = first_single; i < out.cands.size(); ++i) { ord.push_back(i); }
        std::stable_sort(ord.begin(), ord.end(), [&](std::size_t x, std::size_t y) { return sc[y] < sc[x]; });
        for (std::size_t k = 0; k < ord.size() && k < static_cast<std::size_t>(kFovPairTop); ++k)
        { top[static_cast<std::size_t>(cls[ord[k]].first)] = 1; }
    }
    for (std::size_t i = 1; i < first_single; ++i)
    {
        if (!unlimited && !(top[static_cast<std::size_t>(cls[i].first)] && top[static_cast<std::size_t>(cls[i].second)]))
        { continue; }
        eval(i);
    }
    // The best; ties go to the earlier candidate in canonical order (pass first).
    out.best = 0;
    for (std::size_t i = 1; i < out.cands.size(); ++i)
    {
        if (!done[i]) { continue; }
        // MTG_DUEL_FOV_VIAL0_MAJORITY: a gated candidate below pass in most determinisations is not eligible (its score
        // is kept; pass is always eligible).
        if (gate != nullptr && gate->needs(out.cands[i]) && !FovMajorityAllows(per_det[i], per_det[0], race_ties))
        {
            ++out.majority_dropped;
            continue;
        }
        if (sc[static_cast<std::size_t>(out.best)] < sc[i]) { out.best = static_cast<int>(i); }
    }
    // RACE TIES: the best cast is the full order's best, so it also has the best race keys of every cast; when those
    // equal pass's, no cast improves the race and the tie keeps pass.
    if (race_ties && out.best != 0 && !sc[0].RaceLess(sc[static_cast<std::size_t>(out.best)]))
    {
        out.demoted = out.best;
        out.best = 0;
    }
    out.best_score = sc[static_cast<std::size_t>(out.best)];
    out.pass_score = sc[0];
    return out;
}

FovSearchResult SearchFovCycle(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                               bool every_permanent_enchantment, bool unlimited, const FovScorer& score,
                               bool race_ties, int k_dets)
{
    const std::vector<std::vector<int>> classes
        = FovTargetClasses(s, every_permanent_enchantment, {}, /*fold_spared=*/true);
    const int resume = FovResumeAfter(s);
    auto cont = [&](GameState& probe, std::size_t, int det) -> int
    {
        FovCycleResolve(probe, cycled, seed, det);
        return resume;
    };
    RevealLogPause pause;
    return SearchFovTargets(s, classes, max_targets, unlimited, seed ^ 0xF0F0C1C1Eull, cont, score, race_ties, k_dets);
}

void FovCycleResolve(GameState& probe, const CardDefinition& cycled, std::uint64_t seed, int det)
{
    const int me = probe.active_player_index;
    {
        // The cycle resolves: with the replacer still there, its walk (one seeded determinisation of the cycler's
        // hidden zones, determinisation `det`) and a creature hit put onto the battlefield; without it, the plain draw.
        Determinise(probe, me, FovDetSeed(seed, det));
        if (CycleDrawReplacer(probe, me, cycled) != nullptr)
        {
            CycleWalk walk;
            WalkExileUntilSharedType(probe, me, CycleWalkTypeMask(cycled.card), walk);
            const CardDefinition* hd = walk.have ? CardDatabase::Instance().LookupCached(walk.hit) : nullptr;
            if (hd != nullptr && hd->card.IsCreature() && CycleHitCastable(probe, me, hd))
            {
                Permanent q;
                q.card = hd->card;   // the definition (a library card may be a placeholder with empty masks)
                q.card.m_number = walk.hit.m_number;
                q.controller_index = me;
                q.owner_index = me;
                probe.battlefield.push_back(std::move(q));
            }
        }
        else
        {
            Player& pl = probe.players[static_cast<std::size_t>(me)];
            if (!pl.library.empty()) { pl.hand.push_back(pl.library.DrawTop()); }
        }
    }
}

std::vector<int> SearchFov(const GameState& s, const CardDefinition& cycled, std::uint64_t seed, int max_targets,
                           bool every_permanent_enchantment)
{
    const FovSearchResult r = SearchFovCycle(s, cycled, seed, max_targets, every_permanent_enchantment,
                                             /*unlimited=*/true, &FovLeafScore);
    return r.cands[static_cast<std::size_t>(r.best)];
}

int ResolveRestOfCombat(GameState& probe, const std::vector<int>& nums, int declared_n, int exalted_bonus, int wave_left,
                        Blocks mode, bool unlimited, const BlockPrune* prune,
                        const std::vector<std::pair<int, int>>* wave_payers,
                        const std::function<void(std::vector<FovWaveUse>)>& wave_used)
{
    std::vector<FovWaveUse> uses;
    std::vector<int> atk;
    int decl = 0;
    RebuildAttackers(probe, nums, declared_n, atk, decl);
    ctrlblock::Plan plan{ std::vector<std::vector<int>>(atk.size()) };
    if (!atk.empty())
    {
        if (mode == Blocks::Searched && wave_left > 0)
        {
            // The responder's existing joint Wave + blocks decision on this board (CombatResponse's call).
            std::vector<std::pair<int, int>> projected_waves;
            if (wave_payers != nullptr)
            {
                for (const auto& [num, cnt] : *wave_payers)
                { projected_waves.emplace_back(kProjBase + num, cnt); }
            }
            const std::vector<LeafWave> leaf_waves = LeafWavesOf(probe, projected_waves);
            WaveChoice wc = SearchWaveBlocks(probe, atk, exalted_bonus, decl, wave_left, unlimited, prune,
                                             /*real_exile=*/true, wave_payers != nullptr ? &leaf_waves : nullptr);
            if (!wc.exile.empty())
            {
                RevealLogPause pause;
                if (wave_payers == nullptr || wave_payers->empty())
                { ctrlinject::ApplyOwnerOp(probe, ctrlinject::OwnerOp::Exile, wc.exile); }
                else
                {
                    const PublicView before = Snapshot(probe);
                    std::size_t wi = 0;
                    int used = 0;
                    for (int num : wc.exile)
                    {
                        while (wi < wave_payers->size() && used >= (*wave_payers)[wi].second) { ++wi; used = 0; }
                        if (wi >= wave_payers->size()) { break; }
                        const int paying = kProjBase + (*wave_payers)[wi].first;
                        FovWaveUse use;
                        use.wave = (*wave_payers)[wi].first;
                        for (const PubPerm& pp : before.perms)
                        { if (pp.perm.card.m_number == kProjBase + num)
                          { use.proj = pp.perm.card; use.token = pp.perm.is_token; break; } }
                        if (FadeExilePermanent(probe, 1, paying, "Parallax Wave", num, /*linked=*/true))
                        {
                            // The forecast's X state and the candidate identity fold must see this payment too.
                            for (Permanent& p : probe.battlefield)
                            { if (p.card.m_number == paying && p.fade_counters > 0) { --p.fade_counters; break; } }
                            uses.push_back(std::move(use));
                        }
                        ++used;
                    }
                }
                RebuildAttackers(probe, nums, declared_n, atk, decl);
            }
            plan = std::move(wc.plan);
        }
        else if (mode == Blocks::Searched)
        {
            plan = SearchBlocks(probe, atk, exalted_bonus, decl, unlimited, nullptr, nullptr, prune);
        }
        else if (mode == Blocks::Rule) { plan = ctrlblock::RulePlan(probe, atk); }
        if (!atk.empty())
        {
            RevealLogPause pause;
            ctrlblock::ForcePlanForTest(&plan);
            ResolveCombatDamage(probe, atk, exalted_bonus, /*collect_descs=*/false, decl);
            ctrlblock::ForcePlanForTest(nullptr);
        }
    }
    if (wave_used) { wave_used(std::move(uses)); }
    return static_cast<int>(GameEngine::ResumeAt::Main2);
}

FovSearchResult SearchFovCombat(const GameState& s, const std::vector<int>& atk_idx, int exalted_bonus, int declared_n,
                                int wave_left, Blocks mode, bool unlimited, const BlockPrune* prune,
                                bool every_permanent_enchantment, std::uint64_t seed, const FovScorer& score,
                                bool race_ties, int k_dets, const std::vector<std::pair<int, int>>* wave_payers,
                                const std::function<void(std::vector<FovWaveUse>)>& wave_used)
{
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::vector<std::vector<int>> classes
        = FovTargetClasses(s, every_permanent_enchantment, nums, /*fold_spared=*/true);
    auto cont = [&](GameState& probe, std::size_t, int) -> int
    {
        return ResolveRestOfCombat(probe, nums, declared_n, exalted_bonus, wave_left, mode, unlimited, prune, wave_payers,
                                   wave_used);
    };
    return SearchFovTargets(s, classes, 2, unlimited, seed, cont, score, race_ties, k_dets);
}

int ResolveDeclaredCombat(GameState& probe, const std::vector<int>& nums, int declared_n, int exalted_bonus,
                          const std::vector<std::vector<int>>& rows)
{
    std::vector<int> atk;
    int decl = 0;
    ctrlblock::Plan plan;
    // The attackers re-found exactly as the engine's after-blockers site re-finds them (duelhook::RefindAttackers), and
    // the rows of those still there, in their order.
    duelhook::RefindAttackers(probe, nums, declared_n, atk, decl);
    for (std::size_t k = 0; k < nums.size() && k < rows.size(); ++k)
    {
        for (int i : atk)
        {
            if (probe.battlefield[static_cast<std::size_t>(i)].card.m_number == nums[k])
            { plan.by_atk.push_back(rows[k]); break; }
        }
    }
    if (!atk.empty() && plan.by_atk.size() == atk.size())
    {
        RevealLogPause pause;
        ctrlblock::ForceDeclaredPlan(&plan);
        ResolveCombatDamage(probe, atk, exalted_bonus, /*collect_descs=*/false, decl);
        ctrlblock::ForceDeclaredPlan(nullptr);
    }
    return static_cast<int>(GameEngine::ResumeAt::Main2);
}

// (W3-R45 / R5: SearchResponse, the one-level generic response search, is DELETED. Every response decision is an
// exchange now (DuelExchange.h): GenericWindow, the Force of Vigor counter step and the active side's after-blockers put.)

// The defender's SACRIFICE ORDER and identity classes (SearchAnnihilator's `classes`), cheapest first. It is the order
// of the candidates, not the choice: SearchAnnihilator resolves and scores every candidate (every one at an unlimited
// budget; SacCandidateCap of them, in this order, at a finite one), and DefenderLeaf decides every trade that touches the
// race (a creature, a Wave's counters, a linked exile coming back). The order settles only what the leaf cannot see,
// which is the noncreature permanents: tokens, then lands (an unenchanted one first, a tapped one first), then the other
// noncreatures (enchantments, artifacts: EE's lock pieces), then creatures (smallest first). Ties in battlefield order
// (oldest first, the goldfish rule). A CLASS is a run of interchangeable permanents: same name, tapped state,
// token-ness, counters and P/T, with no Aura on it, not attached to anything as an Aura, and no exile linked to it (an
// identity fold). WP-B item 5: an attached Aura is its own class (two Wild Growths on different lands are not
// interchangeable once a sacrificed host takes its Auras along), and the attachments travel in `attach`.
// THE VALUE ORDER (WP-B item 5, cyclone audit P2; an ORDER, so a temporary lever, default OFF until its A/B):
// MTG_DUEL_SAC_VALUE_ORDER=1 orders the other noncreatures by the owner's DefenderPermanentValue (least valuable first),
// then by name, instead of by name alone (Opalescence sorted before Sterling Grove, Utopia Sprawl and Wild Growth).
// It changes which candidates a finite budget reaches first and which one wins a tie; nothing at an unlimited budget.
SacClasses DefenderSacClasses(const GameState& s, const GameState& owner, const DecisionProvider* prov)
{
    static const bool s_value_order = EnvOn("MTG_DUEL_SAC_VALUE_ORDER");
    SacClasses out;
    // The owner's Auras of its own, by host (owner numbers). Owner state: player 0 is the owner.
    struct Att { int aura, host; bool fold_ok; };
    std::vector<Att> atts;
    const std::uint32_t land_gy_readers = GyR_AllNames | GyR_TypeCounts | GyR_LandsEdgeNames | GyR_DescendCount;
    const bool gy_blind = (owner.deck_gy_readers & land_gy_readers) == 0;
    auto linked_in = [](const GameState& st, int num)
    {
        for (const Card& c : st.exile)
        { if (CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == num) { return true; } }
        return false;
    };
    for (const Permanent& q : owner.battlefield)
    {
        if (q.aura_attached_to == 0 || q.controller_index != 0 || IsProjection(q.card.m_number)) { continue; }
        const CardDefinition* ad = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
        if (ad == nullptr || !ad->params.is_aura) { continue; }
        const Permanent* host = nullptr;
        for (const Permanent& h : owner.battlefield) { if (h.card.m_number == q.aura_attached_to) { host = &h; break; } }
        if (host == nullptr || host->controller_index != 0 || IsProjection(host->card.m_number)) { continue; }
        const bool fold_ok = gy_blind && host->card.IsLand() && !ad->params.aura_is_bestow_face
                          && q.counters.empty() && host->counters.empty() && q.fade_counters == 0
                          && !linked_in(owner, q.card.m_number) && !linked_in(owner, host->card.m_number);
        atts.push_back({ q.card.m_number, host->card.m_number, fold_ok });
    }
    struct E { int rank, auras, untapped, pt, value, idx, num; std::string name; bool single; };
    std::vector<E> es;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != 1) { continue; }
        const bool cr = p.card.IsCreature() || p.is_animated;
        const int own = IsProjection(p.card.m_number) ? OwnerNumber(p.card.m_number) : 0;
        int auras = 0;
        if (own != 0)
        { for (const Permanent& q : owner.battlefield) { if (q.aura_attached_to == own || q.equipped_to == own) { ++auras; } } }
        bool attached = false;
        for (const Att& a : atts) { if (own != 0 && a.aura == own) { attached = true; break; } }
        const bool linked = linked_in(s, p.card.m_number);
        E e;
        e.rank = cr ? 3 : (p.is_token ? 0 : (p.card.IsLand() ? 1 : 2));
        e.auras = auras;
        e.untapped = p.tapped ? 0 : 1;
        e.pt = cr ? p.card.m_power.value_or(0) + p.card.m_toughness.value_or(0) : 0;
        e.value = (s_value_order && e.rank == 2 && prov != nullptr) ? prov->DefenderPermanentValue(s, 1, i) : 0;
        e.idx = i;
        e.num = p.card.m_number;
        e.name = p.card.m_name.str();
        e.single = auras > 0 || attached || linked || p.fade_counters > 0 || !p.counters.empty();
        es.push_back(std::move(e));
    }
    std::stable_sort(es.begin(), es.end(), [](const E& a, const E& b)
    {
        if (a.rank != b.rank) { return a.rank < b.rank; }
        if (a.auras != b.auras) { return a.auras < b.auras; }
        if (a.untapped != b.untapped) { return a.untapped < b.untapped; }
        if (a.pt != b.pt) { return a.pt < b.pt; }
        if (a.value != b.value) { return a.value < b.value; }
        if (a.name != b.name) { return a.name < b.name; }
        return a.idx < b.idx;
    });
    for (std::size_t i = 0; i < es.size(); ++i)
    {
        const E& e = es[i];
        const bool join = i > 0 && !e.single && !es[i - 1].single && es[i - 1].rank == e.rank
                       && es[i - 1].untapped == e.untapped && es[i - 1].pt == e.pt && es[i - 1].name == e.name;
        if (join) { out.classes.back().push_back(e.num); } else { out.classes.push_back({ e.num }); }
    }
    // The attachments, in `s`'s numbers, for the defender's permanents present there.
    auto present = [&](int num)
    {
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == num && p.controller_index == 1) { return true; } }
        return false;
    };
    for (const Att& a : atts)
    {
        const int an = kProjBase + a.aura, hn = kProjBase + a.host;
        if (present(an) && present(hn)) { out.attach.push_back({ an, hn, a.fold_ok }); }
    }
    return out;
}

SacChoice SearchAnnihilator(const GameState& s, const std::vector<int>& atk_idx, int declared_n, int n,
                            const std::vector<std::vector<int>>& classes, const std::vector<std::pair<int, int>>& waves,
                            int wave_left, bool unlimited, const BlockPrune* prune,
                            const std::vector<SacAttach>* attach, int sac_cap)
{
    SacChoice out;
    int avail = 0;
    for (const std::vector<int>& c : classes) { avail += static_cast<int>(c.size()); }
    const int m = std::min(n, avail);
    // The sacrifice multisets: counts per class summing to m, most of the earlier (cheaper) classes first.
    std::vector<std::vector<int>> sets;
    const int cap = unlimited ? 1 << 20 : std::max(1, sac_cap);
    // THE AURA-HOST DOMINANCE (SacAttach::fold; DuelChannel.h): a set holding a host but not its foldable Aura is
    // dominated by the same set with the Aura in its place (enumerated too: the Aura is a class of its own). Skipped
    // before it counts toward the cap, so a finite budget spends its candidates on sets that can be best.
    auto dominated = [&](const std::vector<int>& set)
    {
        if (attach == nullptr) { return false; }
        for (const SacAttach& a : *attach)
        {
            if (!a.fold) { continue; }
            const bool h = std::find(set.begin(), set.end(), a.host) != set.end();
            if (h && std::find(set.begin(), set.end(), a.aura) == set.end()) { return true; }
        }
        return false;
    };
    {
        const int k = static_cast<int>(classes.size());
        std::vector<int> suffix(static_cast<std::size_t>(k) + 1, 0);   // members in classes [i, k)
        for (int i = k - 1; i >= 0; --i)
        { suffix[static_cast<std::size_t>(i)] = suffix[static_cast<std::size_t>(i) + 1] + static_cast<int>(classes[static_cast<std::size_t>(i)].size()); }
        std::vector<int> pick;
        std::function<void(int, int)> rec = [&](int i, int left)
        {
            if (static_cast<int>(sets.size()) >= cap) { return; }
            if (left == 0) { if (!dominated(pick)) { sets.push_back(pick); } return; }
            if (i >= k || suffix[static_cast<std::size_t>(i)] < left) { return; }
            const std::vector<int>& c = classes[static_cast<std::size_t>(i)];
            const int hi = std::min(left, static_cast<int>(c.size()));
            for (int t = hi; t >= 0; --t)
            {
                if (suffix[static_cast<std::size_t>(i) + 1] < left - t) { break; }
                for (int j = 0; j < t; ++j) { pick.push_back(c[static_cast<std::size_t>(j)]); }
                rec(i + 1, left - t);
                pick.resize(pick.size() - static_cast<std::size_t>(t));
                if (static_cast<int>(sets.size()) >= cap) { return; }
            }
        };
        rec(0, m);
        if (sets.empty()) { sets.emplace_back(); }
    }
    std::vector<int> nums;
    for (int i : atk_idx) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    // Targetable attackers, biggest first (power, ties in attack order): the W0 enumeration order.
    std::vector<int> tg;
    {
        std::vector<std::pair<int, int>> t;
        for (int i : atk_idx)
        {
            const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
            if (WaveTargetable(p, s)) { t.emplace_back(std::max(0, CombatPowerOf(p, s)), p.card.m_number); }
        }
        std::stable_sort(t.begin(), t.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
        for (const auto& x : t) { tg.push_back(x.second); }
    }
    bool have = false;
    RevealLogPause pause;   // the probes' events are not the real game's
    for (const std::vector<int>& sac : sets)
    {
        // The sacrificed Waves' counters: spent (or not) before the trigger resolves; the rest stay for the combat.
        std::vector<std::pair<int, int>> paying;   // (projection number, counters)
        int pre_max = 0;
        for (const auto& [wn, cnt] : waves)
        {
            if (std::find(sac.begin(), sac.end(), wn) == sac.end()) { continue; }
            paying.emplace_back(wn, cnt);
            pre_max += cnt;
        }
        const int rest = wave_left - pre_max;
        // W0 subsets of the targetable attackers, size 0 first.
        std::vector<std::vector<int>> w0s{ {} };
        const int wcap = unlimited ? 1 << 20 : kWaveSubsetCap;
        const int nt = static_cast<int>(tg.size());
        for (int kk = 1; kk <= std::min(pre_max, nt) && static_cast<int>(w0s.size()) < wcap; ++kk)
        {
            std::vector<int> c(static_cast<std::size_t>(kk));
            for (int j = 0; j < kk; ++j) { c[static_cast<std::size_t>(j)] = j; }
            for (;;)
            {
                std::vector<int> w;
                for (int j : c) { w.push_back(tg[static_cast<std::size_t>(j)]); }
                w0s.push_back(std::move(w));
                if (static_cast<int>(w0s.size()) >= wcap) { break; }
                int j = kk - 1;
                while (j >= 0 && c[static_cast<std::size_t>(j)] == nt - kk + j) { --j; }
                if (j < 0) { break; }
                ++c[static_cast<std::size_t>(j)];
                for (int q = j + 1; q < kk; ++q) { c[static_cast<std::size_t>(q)] = c[static_cast<std::size_t>(q - 1)] + 1; }
            }
        }
        for (const std::vector<int>& w0 : w0s)
        {
            GameState probe = s;
            std::vector<std::pair<int, int>> paid;
            {
                std::size_t pw = 0;
                int used = 0;
                for (int a : w0)
                {
                    while (pw < paying.size() && used >= paying[pw].second) { ++pw; used = 0; }
                    if (pw >= paying.size()) { break; }
                    if (FadeExilePermanent(probe, 1, paying[pw].first, "Parallax Wave", a, /*linked=*/true))
                    { paid.emplace_back(a, paying[pw].first); }
                    ++used;
                }
            }
            for (int v : sac)
            {
                const int bi = FindBf(probe, v);
                if (bi < 0) { continue; }
                const bool cr = CreatureNow(probe.battlefield[static_cast<std::size_t>(bi)]);
                SacrificePermanentAt(probe, 1, bi);
                if (cr) { FireOppCreatureDies(probe, 1); }
            }
            // CR 704.5m (WP-B item 5): the Auras on a sacrificed host go to the graveyard with it. The projections here
            // carry no attachment, so the owner's (`attach`) says which; the owner's real state does the same.
            if (attach != nullptr)
            {
                for (const SacAttach& a : *attach)
                {
                    if (FindBf(probe, a.host) >= 0) { continue; }
                    const int ai = FindBf(probe, a.aura);
                    if (ai < 0) { continue; }
                    const Permanent gone = probe.battlefield[static_cast<std::size_t>(ai)];
                    probe.battlefield.erase(probe.battlefield.begin() + ai);
                    if (!gone.is_token) { probe.players[1].graveyard.push_back(RevealedCard(gone.card)); }
                }
            }
            // An attacker exiled by W0 and returned by the sacrifice is a NEW object (CR 400.7), out of combat.
            std::vector<int> nums2;
            int decl_in = declared_n;
            for (int k = 0; k < static_cast<int>(nums.size()); ++k)
            {
                const int a = nums[static_cast<std::size_t>(k)];
                bool gone = false;
                for (const auto& pa : paid) { if (pa.first == a) { gone = true; break; } }
                if (!gone) { nums2.push_back(a); }
                else if (declared_n >= 0 && k < declared_n) { --decl_in; }
            }
            std::vector<int> atk2;
            int decl2 = 0;
            RebuildAttackers(probe, nums2, decl_in, atk2, decl2);
            // The surviving Waves still hold their linked cards; price their eventual return in either leaf.
            std::vector<std::pair<int, int>> remaining;
            for (const auto& w : waves)
            { if (std::find(sac.begin(), sac.end(), w.first) == sac.end()) { remaining.push_back(w); } }
            const std::vector<LeafWave> leaf_waves = LeafWavesOf(probe, remaining);
            LeafScore sc;
            if (atk2.empty())
            {
                // No attacker left: no combat, the board as it stands (scored as SearchWaveBlocks scores a pass).
                const std::vector<LeafWave>* const saved = t_leaf_waves;
                const bool sh = t_leaf_heal;
                t_leaf_waves = &leaf_waves;
                t_leaf_heal = true;
                sc = DefenderLeaf(probe, prune ? prune->defender_provider : nullptr);
                t_leaf_waves = saved;
                t_leaf_heal = sh;
            }
            else
            {
                sc = SearchWaveBlocks(probe, atk2, 0, decl2, std::max(0, rest), unlimited, prune,
                                      /*real_exile=*/true, &leaf_waves).score;
            }
            ++out.cands;
            if (!have || out.score < sc)
            { have = true; out.score = sc; out.sacrifice = sac; out.pre_exile = paid; }
        }
    }
    return out;
}

// ---- W3-ZN: THE DEFENDER'S CHOICE OUTSIDE COMBAT (DuelChannel.h DefenderPickChoice) ---------------------------------
std::vector<std::vector<int>> DefenderGraveyardClasses(const GameState& s)
{
    struct G { int land, mv, idx, num; std::string name; };
    std::vector<G> gs;
    const std::vector<Card>& gy = s.players[1].graveyard;
    for (int i = 0; i < static_cast<int>(gy.size()); ++i)
    {
        const Card& c = gy[static_cast<std::size_t>(i)];
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        G g;
        g.land = (d != nullptr ? d->card.IsLand() : c.IsLand()) ? 0 : 1;
        g.mv = d != nullptr ? d->card.m_mana_cost.ManaValue() : c.m_mana_cost.ManaValue();
        g.idx = i;
        g.num = c.m_number;
        g.name = d != nullptr ? d->card.m_name.str() : c.m_name.str();
        gs.push_back(std::move(g));
    }
    // The goldfish rule's order (RelicOpponentExileIndex: land first, then lowest mana value, then oldest), with the
    // copies of one name adjacent so they form one class.
    std::stable_sort(gs.begin(), gs.end(), [](const G& a, const G& b)
    {
        if (a.land != b.land) { return a.land < b.land; }
        if (a.mv != b.mv) { return a.mv < b.mv; }
        if (a.name != b.name) { return a.name < b.name; }
        return a.idx < b.idx;
    });
    std::vector<std::vector<int>> out;
    for (std::size_t i = 0; i < gs.size(); ++i)
    {
        if (i > 0 && gs[i].name == gs[i - 1].name) { out.back().push_back(gs[i].num); }
        else { out.push_back({ gs[i].num }); }
    }
    return out;
}

namespace
{
// Every multiset of `m` members over `classes` (counts per class, most of the earlier classes first), at most `cap`.
std::vector<std::vector<int>> ClassMultisets(const std::vector<std::vector<int>>& classes, int m, int cap)
{
    std::vector<std::vector<int>> sets;
    const int k = static_cast<int>(classes.size());
    std::vector<int> suffix(static_cast<std::size_t>(k) + 1, 0);
    for (int i = k - 1; i >= 0; --i)
    { suffix[static_cast<std::size_t>(i)] = suffix[static_cast<std::size_t>(i) + 1] + static_cast<int>(classes[static_cast<std::size_t>(i)].size()); }
    std::vector<int> pick;
    std::function<void(int, int)> rec = [&](int i, int left)
    {
        if (static_cast<int>(sets.size()) >= cap) { return; }
        if (left == 0) { sets.push_back(pick); return; }
        if (i >= k || suffix[static_cast<std::size_t>(i)] < left) { return; }
        const std::vector<int>& c = classes[static_cast<std::size_t>(i)];
        for (int t = std::min(left, static_cast<int>(c.size())); t >= 0; --t)
        {
            if (suffix[static_cast<std::size_t>(i) + 1] < left - t) { break; }
            for (int j = 0; j < t; ++j) { pick.push_back(c[static_cast<std::size_t>(j)]); }
            rec(i + 1, left - t);
            pick.resize(pick.size() - static_cast<std::size_t>(t));
            if (static_cast<int>(sets.size()) >= cap) { return; }
        }
    };
    rec(0, m);
    if (sets.empty()) { sets.emplace_back(); }
    return sets;
}
}  // namespace

std::vector<int> DefenderPickChoice(const GameState& s, const GameState& owner, int kind, int n,
                                    const DecisionProvider* prov, bool unlimited, const BlockPrune* prune, int cap,
                                    int* cands_out)
{
    if (cands_out != nullptr) { *cands_out = 0; }
    if (n <= 0) { return {}; }
    if (kind == static_cast<int>(duelhook::DefenderPick::EdictCreatures))
    {
        SacClasses sc = DefenderSacClasses(s, owner, prov);
        std::vector<std::vector<int>> cr;
        for (const std::vector<int>& c : sc.classes)
        {
            std::vector<int> keep;
            for (const int num : c)
            {
                const int bi = FindBf(s, num);
                if (bi >= 0 && CreatureNow(s.battlefield[static_cast<std::size_t>(bi)])) { keep.push_back(num); }
            }
            if (!keep.empty()) { cr.push_back(std::move(keep)); }
        }
        if (cr.empty()) { return {}; }
        for (SacAttach& a : sc.attach) { a.fold = false; }   // its substitute (the Aura) is not a creature: not sound here
        const SacChoice ch = SearchAnnihilator(s, std::vector<int>{}, 0, n, cr, {}, 0, unlimited, prune, &sc.attach, cap);
        if (cands_out != nullptr) { *cands_out = ch.cands; }
        return ch.sacrifice;
    }
    if (kind == static_cast<int>(duelhook::DefenderPick::GraveyardExile))
    {
        const std::vector<std::vector<int>> classes = DefenderGraveyardClasses(s);
        int avail = 0;
        for (const std::vector<int>& c : classes) { avail += static_cast<int>(c.size()); }
        if (avail == 0) { return {}; }
        const std::vector<std::vector<int>> sets
            = ClassMultisets(classes, std::min(n, avail), unlimited ? 1 << 20 : std::max(1, cap));
        RevealLogPause pause;   // the probes' events are not the real game's
        std::vector<int> best;
        LeafScore best_sc;
        bool have = false;
        int cands = 0;
        for (const std::vector<int>& set : sets)
        {
            GameState probe = s;
            std::vector<Card>& gy = probe.players[1].graveyard;
            for (const int num : set)
            {
                for (std::size_t i = 0; i < gy.size(); ++i)
                {
                    if (gy[i].m_number != num) { continue; }
                    probe.exile.push_back(gy[i]);
                    gy.erase(gy.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
            }
            const LeafScore sc = DefenderLeaf(probe, prov);
            ++cands;
            if (!have || best_sc < sc) { have = true; best_sc = sc; best = set; }
        }
        if (cands_out != nullptr) { *cands_out = cands; }
        return best;
    }
    return {};
}

// MTG_DUEL_LA_TRACE (DIAGNOSTIC, default off, print-only; EE fix F4): narrates every notional opponent turn of the
// lookahead ("[la-trace]": the forecast turn it reads, burn, attackers, the always-sweep, the combat, life totals and
// both boards). Narrowed by MTG_DUEL_LA_TRACE_K=<k> (only joint sample k's searches; DuelRunner's InstallNcKSample sets
// t_la_trace_k) and MTG_DUEL_LA_TRACE_CAND=<substring> (only an NC-K candidate scoring whose root key contains it).
// Nothing here changes a decision.
thread_local int t_la_trace_k = -1;
namespace
{
bool LaTraceOn()
{
    static const bool on = EnvOn("MTG_DUEL_LA_TRACE");
    if (!on) { return false; }
    static const int want_k = [] { const char* e = std::getenv("MTG_DUEL_LA_TRACE_K"); return e ? std::atoi(e) : -1; }();
    static const std::string cand = [] { const char* e = std::getenv("MTG_DUEL_LA_TRACE_CAND"); return std::string(e ? e : ""); }();
    if (want_k >= 0 && t_la_trace_k != want_k) { return false; }
    if (!cand.empty())
    {
        if (!nck::t_filter.active || nck::t_filter.keys.empty()) { return false; }
        if (nck::t_filter.keys[0].find(cand) == std::string::npos) { return false; }
    }
    return true;
}
std::string LaBoard(const GameState& s, int ctrl)
{
    std::string out;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl || p.card.IsLand()) { continue; }
        const bool wave = p.card.m_name.str().rfind("Parallax Wave", 0) == 0;
        const bool cr = CreatureNow(p);
        if (!cr && !wave && ctrl == 1) { continue; }
        out += " " + p.card.m_name.str();
        if (cr) { out += "(" + std::to_string(CombatPowerOf(p, s)) + ")"; }
        if (wave) { out += "[fc=" + std::to_string(p.fade_counters) + "]"; }
        if (p.tapped) { out += "{T}"; }
    }
    return out;
}
}   // namespace

namespace
{
// The forecast's permanent of projection number `num` in view `v`, or null.
const Permanent* InView(const PublicView& v, int num)
{
    for (const PubPerm& pp : v.perms) { if (pp.perm.card.m_number == num) { return &pp.perm; } }
    return nullptr;
}
// S12FIX-FC item 9 (logs/duel/s12fix-fc.md; MTG_DUEL_LA_ISLANDIZE, DEFAULT ON: a rules fact the lookahead reads, no
// lever on a choice; =0 = the int13k-b lookahead). A forecast turn in which the other side puts a land-type changer on
// OUR land (Spreading Seas: "Enchanted land is an Island"; a kicked Tide Shaper's link; Harbinger of the Seas) develops
// that permanent into our lookahead state carrying islandize_target (Snapshot maps the link into our numbering), but
// LandTypeChangedToIsland returns false at once unless the state's deck_has_islandize stamp is set, and a deck with no
// islandizer of its own (Enchanted Evening) has it clear until the REAL channel first projects one (Project stamps it).
// So in every line of EE's lookahead the Seas'd Forest stayed a Forest: it still tapped for {G}, Utopia Sprawl on it
// stayed attached and kept making mana (CR 305.7 / 704.5m: the Aura goes to the graveyard), and the line planned its
// next turns on mana it no longer has (S11__EE__Merfolk__01 r6: Seas on the Sprawl Forest). The mirror's combat already
// reads the Island (s11fix-lethal's relink, the mirror's stamp defaults true); this is the same fact on OUR side.
// The fix stamps the state when a developed projection carries an island link (as Project does), and runs the SBA
// sweep for an "Enchant Forest" Aura whose host stopped being a Forest (SweepOrphanedAuras, the real channel's Island
// message does the same). A stamp is sound (it only gates a scan; with no islandizer present the scan finds nothing).
bool LaIslandizeOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_ISLANDIZE", true);
    return env;
}
// Does projection `q` (the other side's permanent, as developed into our state) change one of our lands' types?
bool ProjectionIslandizes(const Permanent& q)
{
    if (q.islandize_target != 0) { return true; }
    std::string nm = q.card.m_name.str();
    if (nm.size() > 6 && nm.compare(nm.size() - 6, 6, " (opp)") == 0) { nm.resize(nm.size() - 6); }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(q.card);
    if (d == nullptr) { d = CardDatabase::Instance().Lookup(nm); }
    return d != nullptr && d->params.nonbasic_lands_are_islands;
}
// S12FIX-FC item 11 (logs/duel/s12fix-fc.md; MTG_DUEL_LA_OPP_LOOP_SWEEP, DEFAULT ON: a model of the OTHER side's play,
// no lever on a choice of ours; =0 = the int13k-b lookahead). THE FORECAST SIDE'S PARALLAX WAVE + OPALESCENCE LOOP
// SWEEPS OUR CREATURES IN ITS NOTIONAL TURN. The lookahead removed our creatures in the forecast side's turns only by
// the forecast's hits, which name OUR card numbers on the board the forecast was made from. A creature the line ADDED
// (cast this turn, or in a notional turn of ours) is in no forecast game (FcAddEligible keeps creature additions out of
// the addition counterfactual), so the loop never met it, and beyond the forecast horizon nothing sweeps at all: only
// our attackers meet the loop (dueldef::ApplyDefenderAttackerExile in our own combat). S10r__Merfolk__EE__00 r4
// (seq 46): Merfolk read 8/8 wins (T6-T11) one turn before the lock, with sample 0's forecast itself looping 5 of our
// start-board permanents away in its turn 2 -- the Silvergill / Tide Shaper / later casts of the line stayed and won.
// The real Enchanted Evening sweeps every targetable creature of ours at the first window of its turn while the loop is
// live (USER 2026-12-11 Q2, "Always sweep makes sense for any opponent creatures"; its provider's
// DuelAlwaysSweepsCreatures), and the loop costs it nothing (the Wave returns with its counters). So when the forecast
// side's PUBLIC board in our state shows the live loop (DefenderAttackerExile(s).loop: an Opalescence, at most one
// Sterling Grove, a Wave with the counters to exile its enablers and itself), every creature of ours its Wave may target
// (FadeExileTargetLegal) is exiled for good, once before its attack and once at its end (for a loop its main 2
// completed). Stated approximations: the policy is read as always-sweep for any list that shows the loop (only Enchanted
// Evening's does in the small set); the Wave's counters in our state are left as the view has them (the loop refills
// them; the next development syncs them); a creature we flash in at its end step (the hold walk's end step) is not
// swept in that same turn.
bool LaOppLoopSweepOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_OPP_LOOP_SWEEP", true);
    return env;
}
int LaOppLoopSweep(GameState& s)
{
    if (!LaOppLoopSweepOn() || s.active_player_index != 0) { return 0; }
    if (!dueldef::DefenderAttackerExile(s).loop) { return 0; }   // the defender (player 1) shows the live loop
    std::vector<int> nums;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == 0 && FadeExileTargetLegal(s, q, 1)) { nums.push_back(q.card.m_number); }
    }
    if (nums.empty()) { return 0; }
    return ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Exile, nums);
}
// S12FIX-FC2 (d1; logs/duel/s12fix-fc2.md; MTG_DUEL_LA_FADE_UPKEEP, DEFAULT ON: a rules fact of the other side's board,
// no lever on a choice of ours; =0 = the s12fix-fc lookahead). FADING AT THE FORECAST SIDE'S UPKEEP (CR 702.32a: "At the
// beginning of your upkeep, remove a fade counter from it. If you can't, sacrifice it."; Parallax Wave's leave trigger
// returns every card exiled with it, CR 607.2a / 610.3c). Nothing applied it in our lookahead: the forecast side's Wave
// kept its counters from one notional turn to the next, and a Wave with none stayed on its board for ever -- a 4/4
// attacker under Opalescence that held our linked exiles in exile. S10r__Merfolk__EE__00 r4 (seq 46): in Merfolk's
// lookahead EE's Wave entered its notional turn at [fc=0] in all 11853 T5-T6 turns that began with a Wave and ended with
// an Opalescence (the r2 trace). Now, right after its untap step, each fading permanent the forecast side controls in our state loses a
// counter, or, with none, is sacrificed (FireLeavesBattlefieldTriggers: a projection's leave returns the cards of ours
// linked to it, under our control, as new objects).
// THE LIVE LOOP TOPS ITS WAVE UP FIRST. The real Enchanted Evening keeps a Wave beside an Opalescence from fading away:
// with nothing to exile, the loop's top-up (PerformWaveOpalSweep's NO TARGET cycle: the Wave and its Grove exile
// themselves and return, the Wave with five) runs at its opponent's end step, i.e. in OUR end step, which comes before
// this upkeep; a Wave whose linked cards are all the opponent's creature cards is RELEASED by the same cycle (they return
// and the fresh Wave exiles them for good). So when the forecast side's PUBLIC board in our state shows the live loop
// at its upkeep (an Opalescence, at most one Sterling Grove, and this Wave holding the counters for the Grove and
// itself), a fade-exile Wave below its fading count with nothing attached and only our creature cards linked (or none)
// is set to its fading count, those links become exile for good, and then fading removes one. Without this a live loop would decay to nothing a few notional turns beyond the forecast horizon,
// where no forecast view refills it. Stated approximations: a linked card that would not be targetable when it returns
// (hexproof) is treated as re-exiled; a fading token-maker's tokens (Saproling Burst) are not shrunk (no deck of the
// small set plays one against us).
bool LaFadeUpkeepOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_FADE_UPKEEP", true);
    return env;
}
// May the live loop top up the forecast side's Wave `w`? PerformWaveOpalSweep's no-target rule
// on our state: nothing attached to it, and each card linked to it is one of OUR creature cards (the release).
bool LaLoopTopUpOk(const GameState& s, const Permanent& w)
{
    for (const Permanent& o : s.battlefield)
    {
        if (o.aura_attached_to == w.card.m_number || o.equipped_to == w.card.m_number) { return false; }
    }
    for (const Card& c : s.exile)
    {
        if (!CardIsExileUntilLeaves(c) || ExileUntilLeavesSource(c) != w.card.m_number) { continue; }
        if (ExileUntilLeavesOwner(c) != 0 || !c.IsCreature()) { return false; }
    }
    return true;
}
// Returns the fading permanents sacrificed. `tr` prints one [la-trace] line per permanent touched.
int LaOppUpkeepFading(GameState& s, bool tr)
{
    if (!LaFadeUpkeepOn() || s.active_player_index != 0) { return 0; }
    std::vector<int> nums;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        const CardDefinition* d = dueldef::ProjectionBaseDef(p);
        if (d != nullptr && d->params.fading_counters > 0) { nums.push_back(p.card.m_number); }
    }
    if (nums.empty()) { return 0; }
    // The loop's legality on its public board (dueldef::DefenderAttackerExile's pass 2, per Wave as PerformWaveOpalSweep
    // checks it): an Opalescence, at most one Sterling Grove, and THIS Wave's counters for the Grove and itself.
    bool opal = false;
    int groves = 0;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index != 1) { continue; }
        const CardDefinition* d = dueldef::ProjectionBaseDef(q);
        if (d == nullptr) { continue; }
        if (d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; }
        if (d->params.grants_other_enchantments_shroud) { ++groves; }
    }
    const bool loop = opal && groves <= 1;
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;   // a model of the other side's turn: no play events, ever
    int sacrificed = 0;
    for (const int num : nums)
    {
        const int bi = FindBf(s, num);
        if (bi < 0) { continue; }   // gone already this upkeep
        Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
        const CardDefinition* d = dueldef::ProjectionBaseDef(p);
        const int was = p.fade_counters;
        bool topped = false;
        if (loop && d != nullptr && d->params.fade_exile_target_creature && p.fade_counters >= 1 + groves
            && p.fade_counters < d->params.fading_counters && LaLoopTopUpOk(s, p))
        {
            bool released = false;
            for (Card& c : s.exile)
            {
                if (CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == num) { c.m_staged_expiry = 0; released = true; }
            }
            if (released) { RestampFadeExileLinks(s, num); }   // no battlefield erase: `p` stays valid
            p.fade_counters = d->params.fading_counters;
            topped = true;
        }
        if (p.fade_counters > 0)
        {
            --p.fade_counters;
            if (tr)
            {
                std::fprintf(stderr, "[la-trace]   opp upkeep fading: %s fc %d->%d%s\n", p.card.m_name.str().c_str(), was,
                             p.fade_counters, topped ? " (loop top-up)" : "");
            }
            continue;
        }
        int linked = 0;
        for (const Card& c : s.exile) { if (CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == num) { ++linked; } }
        const Card dead = p.card;
        s.battlefield.erase(s.battlefield.begin() + bi);
        FireLeavesBattlefieldTriggers(s, 1, dead);   // a projection's leave: our linked cards return (ReturnExiledUntilLeaves)
        ++sacrificed;
        if (tr) { std::fprintf(stderr, "[la-trace]   opp upkeep fading: %s sacrificed (linked returned=%d)\n", dead.m_name.str().c_str(), linked); }
    }
    g_tap_speculating = spec;
    if (sacrificed > 0)
    {
        if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
        (void)SweepOrphanedAuras(s);
    }
    return sacrificed;
}
// S12FIX-FC2 (d2; logs/duel/s12fix-fc2.md; MTG_DUEL_LA_FADE_SYNC, DEFAULT ON: a sound sync of the other side's public
// board, no lever on a choice of ours; =0 = the s12fix-fc lookahead). A WAVE THE FORECAST REFILLED TAKES THE FORECAST'S
// COUNT. DevelopTo copied a present projection's card and pumps but never its fade counters, so a Wave the forecast
// side's loop (or a blink) brought back with five counters stayed, in our state, at whatever our own combats had left it
// -- 0 in every S10r__Merfolk__EE__00 r4 line -- and the loop the forecast played could never be live in our state. A
// Wave gains counters only by re-entering (CR 400.7: a new object, with its fading counters). So when the forecast's
// count in view `v` is HIGHER than its own count for the same permanent in the view BEFORE it (the previous turn's end
// board, this turn's combat board, or the board the forecast was made from: `fade_before`), the forecast refilled it in
// between, and our projection takes the view's count. A HIGHER count than OURS is not the test: our own attacks spend
// counters the forecast (whose other side is passive) never spends, so the view is usually above ours without any
// refill, and syncing then would hand back counters the defender already spent. A second test needs no baseline: a view
// count EQUAL TO THE CARD'S FADING COUNT (Parallax Wave: 5) means it re-entered in that very turn -- every view is taken
// after the forecast side's upkeep, which removed one from a Wave that was already there (CR 702.32a) -- so it also
// covers the forecast's FIRST turn, whose baseline (the board the forecast was made from) the lookahead does not keep.
// The sync also needs OUR Wave to afford the loop that refilled the forecast's (see DevelopTo), and it returns the
// cards linked to the old object. Returns through `synced` the projections synced (instrumentation).
bool LaFadeSyncOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_FADE_SYNC", true);
    return env;
}
using FadeCounts = std::vector<std::pair<int, int>>;   // (projection number, fade counters)
FadeCounts FadeCountsOf(const PublicView& v)
{
    FadeCounts out;
    for (const PubPerm& pp : v.perms) { out.emplace_back(pp.perm.card.m_number, pp.perm.fade_counters); }
    return out;
}
// Bring the opponent's projections in `s` to view `v`: a projection present in both takes the view's characteristics
// and until-end-of-turn pumps (keeping its tapped flag and damage), and -- S12FIX-FC2 (d2, above) -- the view's fade
// counters when the forecast refilled it (`fade_before`: its counts in the view before, null = the fading-count test
// alone); a permanent of `v` that is in neither
// `prev` nor `s` is NEW (developed) and is added when `add` says so. Returns the number added.
int DevelopTo(GameState& s, const PublicView& v, const std::vector<int>& prev, const std::function<bool(int)>& add,
              const FadeCounts* fade_before = nullptr, int* synced = nullptr)
{
    int added = 0;
    bool islandized = false;   // S12FIX-FC item 9: a developed projection changes one of our lands' types
    FadeCounts refills;        // S12FIX-FC2 (d2): (projection number, the view's count) of each Wave the forecast refilled
    for (Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        if (const Permanent* f = InView(v, p.card.m_number))
        {
            p.card = f->card;
            const CardDefinition* projected_def = CardDatabase::Instance().LookupCached(p.card);
            if (projected_def != nullptr && projected_def->params.incinerator_damage_trigger)
            { s.deck_tracks_noncombat_damage = true; }
            // WP5c. ... and the view's until-end-of-turn pumps. Against a type-statics deck (Enchanted Evening /
            // Opalescence: ArmCrossSide) Snapshot sends a creature's PRINTED base (+ its static 7c/7d modifiers) and
            // carries its owner's until-end-of-turn pumps -- prowess, firebreathing -- in temp_power_bonus /
            // temp_tough_bonus, not in the card. The combat view is the board AS IT ATTACKED, so copying the card
            // alone dropped every pump on a creature already on our board: Burn's twice-prowessed Swiftspears
            // attacked our lookahead as 1/2s, and Enchanted Evening took lines that die to the real attack (Burn
            // e085_g16n, Dragons e009_g02). Without type statics the pumps are baked into the card and the view's
            // temp fields are zero. The end view carries no pumps (its turn's cleanup ran): the same copy ends them.
            p.temp_power_bonus = f->temp_power_bonus;
            p.temp_tough_bonus = f->temp_tough_bonus;
            // S12FIX-FC2 (d2, above): the forecast refilled this Wave (it re-entered) since the view before this one.
            // Applied below, once the view's additions (the Opalescence it cast) are on the board.
            if (LaFadeSyncOn() && f->fade_counters > 0 && f->fade_counters != p.fade_counters)
            {
                bool refilled = false;
                if (const CardDefinition* fd = dueldef::ProjectionBaseDef(p);
                    fd != nullptr && fd->params.fading_counters > 0 && f->fade_counters >= fd->params.fading_counters)
                { refilled = true; }
                if (!refilled && fade_before != nullptr)
                {
                    for (const auto& [n, c] : *fade_before)
                    {
                        if (n == p.card.m_number) { refilled = f->fade_counters > c; break; }
                    }
                }
                if (refilled) { refills.emplace_back(p.card.m_number, f->fade_counters); }
            }
        }
    }
    for (const PubPerm& pp : v.perms)
    {
        const int num = pp.perm.card.m_number;
        if (std::find(prev.begin(), prev.end(), num) != prev.end() || FindBf(s, num) >= 0 || !add(num)) { continue; }
        Permanent q = pp.perm;
        q.damage = 0;
        // A forecast Hexcatcher is not one the own-turn counter model may read (GameState::duel_fc_hex).
        if (DuelIsHexcatcher(q.card) && s.duel_fc_hex < 255) { ++s.duel_fc_hex; }
        const CardDefinition* projected_def = CardDatabase::Instance().LookupCached(q.card);
        if (projected_def != nullptr && projected_def->params.incinerator_damage_trigger)
        { s.deck_tracks_noncombat_damage = true; }
        if (LaIslandizeOn() && ProjectionIslandizes(q)) { islandized = true; }
        s.battlefield.push_back(std::move(q));
        ++added;
    }
    if (islandized)
    {
        // S12FIX-FC item 9 (above): the stamp, then CR 704.5m for an Aura whose land stopped being its host type.
        s.deck_has_islandize = true;
        (void)SweepOrphanedAuras(s);
    }
    // S12FIX-FC2 (d2, above): the refills, each only where OUR state's Wave could have paid for the refill the forecast
    // made -- the loop (an Opalescence on its side now, at most one Sterling Grove, and the counters for the Grove and the
    // self-exile: PerformWaveOpalSweep's cost). A Wave our own combats drained below that cost cannot loop in our state
    // (the forecast's copy was never attacked), so it keeps its count. A synced Wave re-entered: a new object (CR 400.7),
    // so the cards of ours linked to the old one return now (CR 607.2a / 610.3c); a live loop re-exiles them for good at
    // the next sweep point (LaOppLoopSweep runs right after each development), the forecast's own release.
    if (!refills.empty())
    {
        bool opal = false;
        int groves = 0;
        for (const Permanent& q : s.battlefield)
        {
            if (q.controller_index != 1) { continue; }
            const CardDefinition* d = dueldef::ProjectionBaseDef(q);
            if (d == nullptr) { continue; }
            if (d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; }
            if (d->params.grants_other_enchantments_shroud) { ++groves; }
        }
        std::vector<Card> released;
        for (const auto& [num, count] : refills)
        {
            const int bi = FindBf(s, num);
            if (bi < 0) { continue; }
            Permanent& w = s.battlefield[static_cast<std::size_t>(bi)];
            if (!opal || groves > 1 || w.fade_counters < 1 + groves) { continue; }
            w.fade_counters = count;
            released.push_back(w.card);   // the linked cards are found in exile by the Wave's number
            w.linked_exile_number = 0;
            if (synced != nullptr) { ++*synced; }
        }
        if (!released.empty())
        {
            const bool spec = g_tap_speculating;
            g_tap_speculating = true;   // a model of the other side's turn: no play events, ever
            for (const Card& c : released) { ReturnExiledUntilLeaves(s, c); }
            g_tap_speculating = spec;
        }
    }
    // WP5d. Re-apply the live type statics to what was just copied in. Snapshot sends the PRINTED types and base of a
    // type-statics side's permanents (the receiving board re-applies Enchanted Evening / Opalescence itself), so a
    // card copied from a view is, until the next refresh, exactly its printed self: an Opalescence-animated
    // enchantment is no creature and has no P/T. LookaheadOpponentCombat reads the board right after this copy
    // (`any_attacker`), so against Enchanted Evening -- whose every attacker is an Opalescence-animated enchantment --
    // the forecast's attack was skipped on every notional turn in which it attacked. Project ends with the same
    // refresh for the real turn's view.
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    return added;
}
}  // namespace

// The hook proper (below); this wrapper only counts (LookaheadCfg::hook_calls / kills: instrumentation, no behaviour).
namespace
{
// s8fix-leaf item 1: the forecast side's notional attack is its team hold-back (LookaheadOpponentCombatImpl).
bool LaOppHoldBackOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_OPP_HOLDBACK", true);
    return heurarm::Flag(heurarm::DUEL_LA_OPP_HOLDBACK, env);
}
// S9FIX-EECYC item 1: the forecast side's attack library triggers in our lookahead (DuelChannel.h LookaheadAttackMill).
// DEFAULT ON (a model correction: a mandatory trigger the lookahead skipped); =0 = the int13 lookahead.
bool LaAttackMillOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_ATTACK_MILL", true);
    return env;
}
// S10FIX FORECAST item 1 (logs/duel/s10fix-forecast.md; MTG_DUEL_LA_PRECOMBAT_BOARD, DEFAULT ON: a model correction of
// the other side's notional turn; =0 = the int13i lookahead): the forecast turn's combat view is its board AS IT ATTACKED,
// and every permanent it cast or put before combat is on the battlefield during that combat. Only the ones that ATTACKED
// (haste) used to be added before the notional combat; the rest came in at the end of the turn. So a lord cast in main 1
// (Lord of Atlantis, Merfolk Mistbinder, a Vial put) was absent from the combat whose damage its static pumps -- a live
// twin's bonus is taken out of the attackers' baked P/T (Snapshot's LiveLordPT) and re-applied only while the projected
// lord is present -- and the forecast's lethal attack (R14__EE__Merfolk__02 seq 40-44: 4 attackers + Lord = 15 against
// EE's 14; S10__Stompy__Merfolk__00 seq 83-84: a drawn lord at 2 life) hit for its unpumped damage in every world. Now
// every new permanent of the combat view enters before the combat; one that did not attack in the forecast cannot attack
// in ours (summoning sick, or held), and none of them comes back at the turn's end once the combat or our reaction removed
// it (an attacker our Wave parked, a lord our reaction killed: before this the end view re-added both).
bool LaPrecombatBoardOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_PRECOMBAT_BOARD", true);
    return env;
}
// S10FIX FORECAST item 4 (logs/duel/s10fix-forecast.md; MTG_DUEL_LA_SWITCH_PREV, DEFAULT ON: a model correction of the
// other side's notional turns; =0 = the int13i lookahead): when a line removes one of the forecast side's starting
// permanents AFTER its first notional turn, the next turn switches to the forecast played without it (ForecastAlt / the
// removal counterfactual), and that turn's "board it already had" (`prev`, which DevelopTo never re-adds) was the
// ALTERNATIVE's previous turn. But the line's board holds what the source it actually read last time developed: the
// alternative's earlier developments were never added, and being in `prev` they never would be. S10__Stompy__MBurn__01 r2
// (Burn): the main forecast's turn 1 put Craterhoof; a line that burned a Fyndhorn on its next turn switched to the
// alternative whose turn 1 put Ghalta + Apex Altisaur, so its turn 2 attacked with neither -- the board neither game had --
// and Burn survived at 1 and read "win T6" on every line that delayed its elf kill a turn, while killing the elf now read
// death (the alternative from its first turn). Now `prev` is the previous turn of the source the line last read
// (GameState::duel_fc_src); the new source's developments not on the board come in as new. A stated approximation that
// stays: what the old source developed stays on the board (DevelopTo never removes).
bool LaSwitchPrevOn()
{
    static const bool env = EnvOn("MTG_DUEL_LA_SWITCH_PREV", true);
    return env;
}
// THE MIRRORED SCRATCH STATE of the forecast side's notional combat (moved out of LookaheadOpponentCombatImpl unchanged,
// so the hold-back above can read the board as it declares): the opponent's projections as player 0 (the attacker), our
// public board baked as player 1. Our projections get a second offset so their numbers cannot collide with the
// opponent's (both are kProjBase + n). `my_creatures` (if set) receives our card numbers of every creature we put in.
constexpr int kLaMirror = 100000;
// S11FIX-LETHAL item 1 (logs/duel/s11fix-lethal.md; S11__Merfolk__Stompy__01 seq 39-40): a permanent's LINK to a land
// or host (islandize_target, aura_attached_to, equipped_to) must name that permanent's number IN THE MIRROR. The mirror
// renumbers our side (Snapshot's CrossNumber, then + kMirror) but copies the forecast side's permanents with their numbers
// in `s`; their links kept OUR numbering in `s` and our projections' links kept the receiving-side numbering Snapshot
// writes. So a kicked Tide Shaper's islandize_target (our Turntimber #50) named no land of the mirror, our land was no
// Island there, islandwalk lapsed (Blocking.cpp DefenderHasLandType -> LandTypeChangedToIsland), and the lookahead let
// Ghalta / Terastodon block every lord-pumped islandwalker: the forecast's lethal Master turn (`[duel-dev] round=3 by=B
// turns=1`) read as survival in all 8 worlds. A Spreading Seas on our land lost its Island the same way. A model
// correction (a rules fact the combat reads), no lever.
void LaMirrorRelink(const GameState& s, GameState& t, const PublicView& mine)
{
    // An `s` number -> its number in `t`: the forecast side's (controller 1 in s) is unchanged, ours is
    // CrossNumber(n) + kLaMirror. A number on no battlefield of `s` stays (a dangling link stays dangling).
    auto to_t = [&](int x) -> int
    {
        const int si = FindBf(s, x);
        if (si < 0 || s.battlefield[static_cast<std::size_t>(si)].controller_index == 1) { return x; }
        return CrossNumber(x) + kLaMirror;
    };
    for (Permanent& q : t.battlefield)
    {
        if (q.card.m_number >= kProjBase + kLaMirror || q.controller_index != 0) { continue; }   // the forecast side's copies
        if (q.islandize_target != 0) { q.islandize_target = to_t(q.islandize_target); }
        if (q.aura_attached_to != 0) { q.aura_attached_to = to_t(q.aura_attached_to); }
        if (q.equipped_to != 0) { q.equipped_to = to_t(q.equipped_to); }
    }
    // Our projections: Snapshot wrote each link in the receiving side's numbering (CrossNumber of the `s` number).
    for (const PubPerm& pp : mine.perms)
    {
        if (pp.perm.islandize_target == 0 && pp.perm.aura_attached_to == 0 && pp.perm.equipped_to == 0) { continue; }
        const int ti = FindBf(t, pp.perm.card.m_number);
        if (ti < 0) { continue; }
        Permanent& q = t.battlefield[static_cast<std::size_t>(ti)];
        if (q.islandize_target != 0) { q.islandize_target = to_t(CrossNumber(q.islandize_target)); }
        if (q.aura_attached_to != 0) { q.aura_attached_to = to_t(CrossNumber(q.aura_attached_to)); }
        if (q.equipped_to != 0) { q.equipped_to = to_t(CrossNumber(q.equipped_to)); }
    }
}
GameState LaCombatMirror(const GameState& s, std::vector<int>* my_creatures)
{
    constexpr int kMirror = kLaMirror;
    GameState t;
    t.active_player_index = 0;
    t.turn_number = s.turn_number;
    t.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    t.players[0].life = s.players[1].life;
    t.players[0].poison_counters = s.players[1].poison_counters;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1) { continue; }
        Permanent q = p;
        q.controller_index = 0;
        q.owner_index = 0;
        q.damage = 0;
        t.battlefield.push_back(std::move(q));
    }
    PublicView mine = Snapshot(s);
    for (PubPerm& pp : mine.perms) { pp.perm.card.m_number += kMirror; }
    Project(t, mine);
    LaMirrorRelink(s, t, mine);
    // WP5d. Which of ours are creatures is read AFTER Project's type-statics refresh: Snapshot sends a type-statics
    // side's permanents with their PRINTED types, so an Opalescence-animated enchantment of ours -- every creature
    // Enchanted Evening has -- is no creature in `mine` until `t` re-applies the Opalescence. Read before it, our
    // animated blockers that died in this combat were never destroyed in `s`: the lookahead let them block again
    // every turn.
    if (my_creatures != nullptr)
    {
        for (const PubPerm& pp : mine.perms)
        {
            const int ti = FindBf(t, pp.perm.card.m_number);
            if (ti >= 0 && CreatureNow(t.battlefield[static_cast<std::size_t>(ti)]))
            { my_creatures->push_back(OwnerNumber(pp.perm.card.m_number - kMirror)); }
        }
    }
    return t;
}
// The mirror's attack candidates: every untapped creature of the forecast side (player 0) with power, not a Defender.
std::vector<int> LaMirrorAttackers(const GameState& t)
{
    std::vector<int> atk;
    for (int i = 0; i < static_cast<int>(t.battlefield.size()); ++i)
    {
        const Permanent& p = t.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index == 0 && !p.tapped && CreatureNow(p) && !p.card.HasKeyword(Keyword::Defender)
            && CombatPowerOf(p, t) > 0)
        { atk.push_back(i); }
    }
    return atk;
}
}   // namespace

int LookaheadAttackMill(GameState& s, const std::vector<Card>& attackers)
{
    // A projection's name ends " (opp)" and has no definition; its trigger is the printed card's. The by-name lookup is
    // memoised per thread by the name's hash (this runs on every notional combat of every rollout).
    thread_local std::vector<std::pair<std::uint64_t, int>> s_count_of;
    auto count_of = [](const Card& c) -> int
    {
        if (const CardDefinition* d = CardDatabase::Instance().LookupCached(c))
        { return d->params.attack_exile_defender_top; }
        const bool memo = c.m_name_hash != 0;   // an unhashed name is never memoised (0 is no key)
        if (memo) { for (const auto& [h, n] : s_count_of) { if (h == c.m_name_hash) { return n; } } }
        std::string nm = c.m_name.str();
        if (nm.size() > 6 && nm.compare(nm.size() - 6, 6, " (opp)") == 0) { nm.resize(nm.size() - 6); }
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        const int n = d != nullptr ? d->params.attack_exile_defender_top : 0;
        if (memo) { s_count_of.emplace_back(c.m_name_hash, n); }
        return n;
    };
    int total = 0;
    Player& me = s.players[0];
    for (const Card& c : attackers)
    {
        const int n = count_of(c);
        for (int k = 0; k < n && !me.library.empty(); ++k)
        {
            s.exile.push_back(me.library.DrawTop());   // the real channel's ExileTop (Apply), on our library
            ++total;
        }
    }
    return total;
}

// IDEA-REUSE R2 CENSUS (docs/design/duel-idea-reuse.md section 4; MTG_DUEL_BLOCK_MEMO_CENSUS, LOG ONLY, DEFAULT OFF): how
// often the lookahead's plain block search (LookaheadOpponentCombatImpl's searched branch) meets an input it already scored
// in the same decision on the same thread -- the hit rate a block-search memo would have. The key is what that call reads
// of its inputs: the mirror's battlefield (Permanent's defaulted operator==, exact), both players' life and poison, the
// turn, the attackers, the budget mode, and our Waves (number, counters; the cards they hold in exile are not compared, so
// the census may over-count there). Per thread and decision epoch, at most kCap keys (a full census stops storing).
// Changes nothing: it only compares and counts. "[block-memo-census] ..." at exit.
namespace blkcensus
{
struct Key
{
    int turn = 0, l0 = 0, l1 = 0, p0 = 0, p1 = 0;
    bool unlimited = false;
    std::vector<int> atk;
    std::vector<std::pair<int, int>> waves;
    std::vector<Permanent> bf;
    bool operator==(const Key& o) const
    {
        return turn == o.turn && l0 == o.l0 && l1 == o.l1 && p0 == o.p0 && p1 == o.p1 && unlimited == o.unlimited
            && atk == o.atk && waves == o.waves && bf == o.bf;
    }
};
constexpr std::size_t kCap = 512;
struct Tls { std::uint64_t epoch = ~0ULL; std::vector<std::pair<Key, int>> seen; };
inline thread_local Tls t_tls;
struct Totals
{
    std::atomic<long long> calls{ 0 }, repeat{ 0 }, decl{ 0 }, repeat_decl{ 0 }, same_plan{ 0 }, full{ 0 };
    ~Totals()
    {
        if (calls.load() == 0) { return; }
        std::fprintf(stderr, "[block-memo-census] calls=%lld repeat=%lld decl=%lld repeat_decl=%lld same_cands=%lld full=%lld\n",
                     calls.load(), repeat.load(), decl.load(), repeat_decl.load(), same_plan.load(), full.load());
    }
};
inline Totals g_tot;
bool On() { static const bool v = EnvOn("MTG_DUEL_BLOCK_MEMO_CENSUS"); return v; }   // LOG ONLY, DEFAULT OFF
void Note(const GameState& t, const std::vector<int>& atk, bool unlimited, const std::vector<std::pair<int, int>>& waves,
          int cands)
{
    Tls& z = t_tls;
    const std::uint64_t ep = TurnSolver::DecisionEpoch();
    if (z.epoch != ep) { z.seen.clear(); z.epoch = ep; }
    g_tot.calls.fetch_add(1, std::memory_order_relaxed);
    g_tot.decl.fetch_add(cands, std::memory_order_relaxed);
    Key k;
    k.turn = t.turn_number;
    k.l0 = t.players[0].life; k.l1 = t.players[1].life;
    k.p0 = t.players[0].poison_counters; k.p1 = t.players[1].poison_counters;
    k.unlimited = unlimited;
    k.atk = atk;
    k.waves = waves;
    k.bf = t.battlefield;
    for (const auto& [sk, sc] : z.seen)
    {
        if (!(sk == k)) { continue; }
        g_tot.repeat.fetch_add(1, std::memory_order_relaxed);
        g_tot.repeat_decl.fetch_add(cands, std::memory_order_relaxed);
        if (sc == cands) { g_tot.same_plan.fetch_add(1, std::memory_order_relaxed); }
        return;
    }
    if (z.seen.size() >= kCap) { g_tot.full.fetch_add(1, std::memory_order_relaxed); return; }
    z.seen.emplace_back(std::move(k), cands);
}
}  // namespace blkcensus

static bool LookaheadOpponentCombatImpl(GameState& s);
bool LookaheadOpponentCombat(GameState& s)
{
    ++t_lookahead.hook_calls;
    duelspeed::CombatWork(duelcost::kCwLa, 1);   // duel-speed (counted always; priced only under MTG_DUEL_COMBAT_PRICED)
    // W3-HOLD H0 CENSUS (instrumentation only; DuelChannel.h LookaheadCfg): what we hold into this notional turn. Runs
    // only under MTG_DUEL_HOLD_CENSUS (diagnostic, DEFAULT OFF): the land scan and the answer-window read (a hand scan)
    // cost a pass per notional turn. W3-HOLD review: the turn's H0/H3 counters are added to the process totals printed
    // at exit (duel/DuelHold.h CensusAdd), so the price calibration and the unpinned-point count can be read at all.
    static const bool s_census = hold::CensusOn();
    hold::CensusSnap snap{};
    if (s_census)
    {
        snap = hold::CensusTake(t_lookahead);
        int lands = 0;
        for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.IsLand() && !p.tapped) { ++lands; } }
        if (lands > 0)
        {
            ++t_lookahead.hold_turns;
            t_lookahead.hold_lands += lands;
            if (hold::HeldWindows(s) != 0) { ++t_lookahead.hold_answer_turns; }
        }
    }
    const bool la_tr = LaTraceOn();
    if (la_tr)
    {
        std::fprintf(stderr, "[la-trace] k=%d T%d enter us=%d them=%d | ours:%s | theirs:%s\n", t_la_trace_k,
                     s.turn_number, s.players[0].life, s.players[1].life, LaBoard(s, 0).c_str(), LaBoard(s, 1).c_str());
    }
    const bool alive = LookaheadOpponentCombatImpl(s);
    if (la_tr)
    {
        std::fprintf(stderr, "[la-trace] k=%d T%d exit alive=%d us=%d them=%d | ours:%s | theirs:%s\n", t_la_trace_k,
                     s.turn_number, alive ? 1 : 0, s.players[0].life, s.players[1].life, LaBoard(s, 0).c_str(),
                     LaBoard(s, 1).c_str());
    }
    if (!alive) { ++t_lookahead.kills; }
    if (s_census) { hold::CensusAdd(snap, t_lookahead); }
    return alive;
}

static bool LookaheadOpponentCombatImpl(GameState& s)
{
    LookaheadCfg& cfg = t_lookahead;
    // DEVELOPMENT (cfg.forecast): this notional turn is the opponent's k-th after the real turn the forecast was made
    // for (the hook runs before the turn counter advances, so our turn T is followed by its turn k = T - base + 1).
    const ForecastTurn* ft = nullptr;
    const std::vector<int>* prev = nullptr;
    std::vector<int> prev_end;
    std::optional<FadeCounts> fade_prev;   // S12FIX-FC2 (d2): the forecast's fade counts on its previous turn's end board
    hold::CtrSource csrc;   // W3-HOLD H5: where this turn's forecast came from (for a returned counter's replay)
    if (cfg.forecast != nullptr)
    {
        // S8FIX LAZYFC (DuelChannel.h ForecastLazy; MTG_FCAST_LAZY): the forecast's content is read through Body(), which
        // plays a deferred forecast on its first read. A turn that reads no forecast content does not ask for it: beyond
        // the horizon (k outside [1, horizon]) with the S1 fold on and no returned-counter chain on the line, nothing
        // below reads the content -- no source is selected (S1), the counter read is skipped (no chain), and no source
        // holds more than `horizon` entries, so ft stays null whatever the source -- and the stub's base_turn / horizon /
        // start (made up front) are all this turn reads. Every result is the one Body() would give: the deferred game is a
        // pure function of the forecast's frozen inputs, charged to no budget. Only the read mark differs, the same in
        // both lever positions (Body() marks in both), so fc_read (lever off) equals fc_made (lever on).
        const Forecast* fcp = cfg.forecast;
        {
            const int k0 = s.turn_number - cfg.forecast->base_turn + 1;
            const int hz0 = cfg.forecast->horizon;
            const bool unread = hz0 >= 0 && (k0 < 1 || k0 > hz0) && FcastSoundFoldsOn() && s.duel_fc_ctr.empty();
            if (!unread) { fcp = &cfg.forecast->Body(); }
            else if (cfg.forecast->Played()) { fcp = &cfg.forecast->Content(); }   // else the stub (nothing is read)
        }
        const Forecast& F = *fcp;
        // COUNTERFACTUALS (DuelChannel.h ForecastAlt): a permanent of its starting board that this line removed
        // switches the forecast to the one played without it. Several removed: the one whose forecast burns us least
        // (ties: board order) -- the removals' effects are not combined (a known approximation).
        const std::vector<ForecastTurn>* src = &F.turns;
        // W3-LDF (DuelChannel.h ForecastRemovalAlt): a line that removed one of its starting lands reads the forecast
        // played without everything it removed; any other line reads ForecastAlt / the forecast exactly as before.
        // (Our permanents that change its development -- the named gap LDF-X-STATIC -- are not covered.)
        csrc.ctr = F.ctr.get();   // W3-HOLD H5: the replays of the forecast this turn reads
        csrc.base = -1;
        const int k = s.turn_number - F.base_turn + 1;
        // FCOST S1 (logs/duel/forecast-cost.md S1; MTG_FCAST_SOUND_FOLDS, DEFAULT ON): NO SELECTION BEYOND THE HORIZON.
        // The source chosen below is read only as (*src)[k - 1] under `k >= 1 && k <= src->size()`, and no source holds
        // more than Forecast::horizon entries (every game of the forecast is played for `horizon` rounds, one entry per
        // round). So for k outside [1, horizon] nothing reads the choice, and choosing played a counterfactual game on
        // its first touch for nothing -- most rollout turns are past forecast turn 3, and that is where Ulamog, Emrakul's
        // annihilator and Terastodon remove permanents. An identity for every result the search reads: the lazy games
        // are pure functions charged to no budget (R1 charges only inside the horizon, below), so skipping a read changes
        // only when, if ever, a game is played. Only the instrumentation counters dev_alt_used / dev_land_alt_used drop
        // (they no longer count turns that read nothing). The counter-replay read further down is kept as it was: a chain
        // is created (and its replay played) by the reaction walk inside the horizon, so a read beyond it is a memo hit
        // that computes nothing -- and it carries P1's charge and cache note, which byte-identity must not move.
        const int hz = F.horizon;
        const bool inside = hz < 0 || (k >= 1 && k <= hz);   // hz < 0: a hand-built forecast (unit tests), as before
        const bool select = inside || !FcastSoundFoldsOn();
        std::vector<int> land_removed;
        CfRead land_read;
        int src_tag = GameState::kFcSrcMain;   // S10FIX FORECAST item 4: the source this turn reads (GameState::duel_fc_src)
        const std::vector<ForecastTurn>* land = select ? RemovalCounterfactual(s, F, &land_removed, &land_read)
                                                       : nullptr;
        if (land != nullptr)
        {
            src = land;
            src_tag = GameState::kFcSrcRemovalCf;
            ++cfg.dev_land_alt_used;
            // PREMERGE-W3 (LDF x HOLD H5): a land counterfactual has no counter counterfactuals of its own, so a returned
            // counter on this line falls back to the H3 struck model (CtrSource::ctr null = none available).
            csrc.ctr = nullptr;
            // FCOST R1 (inert unless on and budgeted); addcf-bound: an addition set also with MTG_DUEL_FC_ADD_CF_CHARGE
            if (inside) { ChargeForecastCf(land_read.id, land_read.units, land_read.add); }
        }
        else if (select)
        {
            // FCOST S2 (MTG_FCAST_SOUND_FOLDS): the scan picks the STRICTLY least-burning missing alternative, board order
            // on ties. Every turn's burn is max(0, ...) (PlayForecast), so a sum of 0 cannot be beaten and no later
            // alternative replaces it (the comparison is strict): stopping at the first 0 selects exactly what the full
            // scan selects, without playing the alternatives after it (Enchanted Evening's forecasts always burn 0).
            const bool stop_at_zero = FcastSoundFoldsOn();
            int src_burn = INT_MAX;
            for (std::size_t ai = 0; ai < F.alt.size(); ++ai)
            {
                const ForecastAlt& fa = F.alt[ai];
                if (FindBf(s, fa.num) >= 0) { continue; }
                // duel-speed (MTG_FCAST_AFFORD; DuelSpeed.h FcastAffordOn): an alternative not yet played is read only
                // when this decision can pay for its game (estimate: the forecast's own game units); refused, the scan
                // passes over it as if the line had not removed that permanent. The decision that plays it pays its
                // units. Inert at an unlimited budget (DecisionBudget() null).
                SearchBudget* const afford_budget = (inside && FcastAffordOn()) ? TurnSolver::DecisionBudget() : nullptr;
                const bool afford_unplayed = afford_budget != nullptr && !fa.Ready();
                if (afford_budget != nullptr
                    && !FcastAffordAdmits(afford_budget, !afford_unplayed, F.removal ? F.removal->base_units : 0))
                { continue; }
                int b = 0;
                for (const ForecastTurn& t : fa.Turns()) { b += t.burn; }
                if (afford_unplayed) { FcastAffordCharge(afford_budget, fa.Units()); }   // pay on play
                if (inside) { ChargeForecastCf(fa.GameId(), fa.Units()); }   // FCOST R1: each game the scan read
                if (b < src_burn) { src = &fa.Turns(); src_burn = b; csrc.ctr = fa.ctr.get(); csrc.base = static_cast<int>(ai); src_tag = static_cast<int>(ai); }
                if (stop_at_zero && src_burn == 0) { break; }
            }
        }
        if (src != &F.turns) { ++cfg.dev_alt_used; }
        // W3-HOLD H5 (DuelChannel.h ForecastCounterAlts, GameState::duel_fc_ctr): this line returned a forecast spell to
        // its owner's hand / library top earlier (Remand, Memory Lapse): it reads that forecast REPLAYED with the strikes,
        // and stays on the forecast the first strike was recorded against.
        if (!s.duel_fc_ctr.empty())
        {
            const int base = s.duel_fc_ctr[0];
            const ForecastCounterAlts* ctr = base < 0 ? F.ctr.get()
                                           : static_cast<std::size_t>(base) < F.alt.size()
                                                 ? F.alt[static_cast<std::size_t>(base)].ctr.get() : nullptr;
            if (ctr != nullptr)
            {
                const std::vector<int> key(s.duel_fc_ctr.begin() + 1, s.duel_fc_ctr.end());
                long long replay_units = 0;
                src = &ctr->Turns(key, &replay_units);
                hold::ChargeCtrReplay(ctr, key, replay_units);   // P1 (DuelHold.h): once per decision and chain
                csrc.ctr = ctr;
                csrc.base = base;
                ++cfg.react_ctr_turns;
            }
        }
        csrc.k = k;
        csrc.est_units = F.removal ? F.removal->base_units : 0;   // duel-speed: a counter replay's estimate (MTG_FCAST_AFFORD)
        if (k >= 1 && k <= static_cast<int>(src->size()))
        {
            ft = &(*src)[static_cast<std::size_t>(k - 1)];
            if (k == 1 && land != nullptr && !land_removed.empty())
            {
                // W3-LDF: what the line removed is not "already there" -- a bounced land the counterfactual replays
                // from hand is new on its first turn (its removed permanents are absent from that forecast otherwise).
                for (const int n : F.start)
                {
                    if (std::find(land_removed.begin(), land_removed.end(), n) == land_removed.end())
                    { prev_end.push_back(n); }
                }
                prev = &prev_end;
            }
            else if (k == 1) { prev = &F.start; }
            else
            {
                // The board the previous round ENDED with: its last extra turn's, when it took any (ForecastTurn::extra).
                // S10FIX FORECAST item 4 (LaSwitchPrevOn): of the source the line read for that round, when it read
                // another one (a counter replay's chain keeps its own source, as before).
                const std::vector<ForecastTurn>* psrc = src;
                if (LaSwitchPrevOn() && s.duel_fc_ctr.empty() && s.duel_fc_src != src_tag)
                {
                    const int tag = s.duel_fc_src;
                    const std::vector<ForecastTurn>* was = nullptr;
                    if (tag == GameState::kFcSrcMain) { was = &F.turns; }
                    else if (tag >= 0 && static_cast<std::size_t>(tag) < F.alt.size())
                    { was = &F.alt[static_cast<std::size_t>(tag)].Turns(); }   // read (so played and charged) last round
                    // kFcSrcRemovalCf: the counterfactual as this round reads it (a stated approximation when the removal
                    // set grew since; null now = keep this round's source)
                    else if (tag == GameState::kFcSrcRemovalCf) { was = land; }
                    if (was != nullptr && static_cast<int>(was->size()) >= k - 1) { psrc = was; }
                }
                const ForecastTurn& pt = (*psrc)[static_cast<std::size_t>(k - 2)];
                for (const PubPerm& pp : (pt.extra.empty() ? pt : pt.extra.back()).end.perms)
                { prev_end.push_back(pp.perm.card.m_number); }
                prev = &prev_end;
                fade_prev = FadeCountsOf((pt.extra.empty() ? pt : pt.extra.back()).end);
            }
            // S10FIX FORECAST item 4: what this line read this round (the next round's `prev` source). Not on a counter
            // replay's chain (GameState::duel_fc_ctr records its own source).
            if (LaSwitchPrevOn() && s.duel_fc_ctr.empty()) { s.duel_fc_src = static_cast<std::int16_t>(src_tag); }
        }
    }
    // Its untap step.
    for (Permanent& p : s.battlefield) { if (p.controller_index == 1) { p.tapped = false; } }
    const bool la_tr = LaTraceOn();   // MTG_DUEL_LA_TRACE (diagnostic, print-only)
    // S12FIX-FC2 (d1; LaOppUpkeepFading, above DevelopTo): its upkeep -- fading, on every notional turn (beyond the
    // forecast too: a rule of its board, not a forecast event).
    (void)LaOppUpkeepFading(s, la_tr);
    if (la_tr)
    {
        std::string an;
        if (ft != nullptr && ft->had_combat)
        {
            for (const int n : ft->attackers)
            {
                const Permanent* q = InView(ft->combat, n);
                an += " " + (q ? q->card.m_name.str() : std::to_string(n));
            }
        }
        std::string en;
        if (ft != nullptr) { for (const PubPerm& pp : ft->end.perms) { if (!pp.perm.card.IsLand()) { en += " " + pp.perm.card.m_name.str(); } } }
        std::fprintf(stderr, "[la-trace]   fc_k=%d ft=%d burn=%d combat=%d atk=[%s ] end=[%s ]\n",
                     cfg.forecast ? s.turn_number - cfg.forecast->base_turn + 1 : -99, ft ? 1 : 0, ft ? ft->burn : 0, (ft && ft->had_combat) ? 1 : 0,
                     an.c_str(), en.c_str());
    }
    // W3-HOLD H2/H3 (DuelHold.h): OUR REACTIONS to this turn. The walk consumes the crossing's pin; with no pin and no fan
    // probe it is inactive (the playout policy: every point passes), and with every point a pass nothing below differs.
    // Every forecast event's counter digit is decided first, in cast order (the plan for the turn is one pin; the mana a
    // post-combat counter spends is not used in its combat), then the burn the struck spells saved is not taken, their
    // permanents are never developed, and the end step's actions come last.
    hold::Walk walk(s, cfg);
    hold::TurnReactions rx;
    if (ft != nullptr)
    {
        cfg.fc_events += static_cast<long long>(ft->events.size());   // H0 census
        ft = walk.Events(*ft, csrc, rx);   // H5: a returned counter may switch this turn to its replay
        if (s.players[0].HasLost()) { return false; }   // a reaction's own cost (a life payment) killed us
    }
    const auto struck = [&rx](int num) { return std::find(rx.struck.begin(), rx.struck.end(), num) != rx.struck.end(); };
    // HOLD-TIE FIX (DuelChannel.h ForecastHit): what the forecast side did to OUR permanents on turn `tf`, in its order --
    // the hits before its combat now, the ones after it before its end step (so an action we hold to its end step finds
    // the board its turn left us). On the round's own turn (`main`) a spell our reaction countered did nothing (its hits
    // are skipped); an extra turn (ForecastTurn::extra) is not reacted to, so all its hits apply. (int10: the hold-tie
    // fix's applier, called per turn inside the forecast fix's one_turn.)
    const auto apply_hits = [&](const ForecastTurn* tf, bool main, bool after_combat)
    {
        if (tf == nullptr) { return; }
        for (const ForecastEvent& ev : tf->events)
        {
            if (ev.hits.empty() || ev.after_combat != after_combat) { continue; }
            if (main && std::find(rx.struck_seq.begin(), rx.struck_seq.end(), ev.seq) != rx.struck_seq.end()) { continue; }
            for (const ForecastHit& h : ev.hits) { cfg.dev_hits += ApplyForecastHit(s, h); }
        }
        for (const ForecastHit& h : tf->hits_other)
        {
            if (h.after_combat == after_combat) { cfg.dev_hits += ApplyForecastHit(s, h); }
        }
    };
    // ONE TURN OF THE FORECAST SIDE on our state: `ft` (null beyond the forecast), `prev` the permanents its board already
    // had, `main` the round's own turn (our reactions apply: the walk, the struck spells, the saved burn) -- false for an
    // extra turn it took in the same round (ForecastTurn::extra). -1 = we died; 1 = nothing happens beyond the forecast
    // (no forecast turn, no attacker: the early return below); 0 = played.
    // S12FIX-FC2 (d2): `tfade` = the forecast's fade counts on the board before this turn (null: no sync).
    auto one_turn = [&](const ForecastTurn* tf, const std::vector<int>* tprev, bool main, const FadeCounts* tfade) -> int
    {
        // S10FIX FORECAST item 1 (LaPrecombatBoardOn): what the combat view added before the combat, and of those the ones
        // that did not attack in the forecast (they stay out of our notional declaration).
        const bool precombat = LaPrecombatBoardOn();
        std::vector<int> pre_added, la_sick;
        const auto sick = [&la_sick](int num) { return std::find(la_sick.begin(), la_sick.end(), num) != la_sick.end(); };
        if (tf != nullptr)
        {
            // Its non-combat damage (burn), then its board as it attacked: pumps on what is there, and what it cast and
            // attacked with (haste) added -- with the S10FIX lever, everything it cast or put before combat.
            const int burn = (main && rx.saved_burn > 0) ? std::max(0, tf->burn - rx.saved_burn) : tf->burn;
            if (burn > 0)
            {
                cfg.dev_burn += burn;
                // set8 floor (core/LifeFloor.h; S8__MBurn__Stompy__02 seq 57): our damage life floor (an Elderscale Wurm
                // the line put onto the battlefield) holds our life at the floor. Stated approximation: the forecast's
                // `burn` is its whole non-combat life loss (a drain or a "loses N life" is counted as damage here).
                s.players[0].life = lifefloor::LifeAfterDamage(s, 0, s.players[0].life, burn);
                if (s.players[0].HasLost()) { return -1; }
            }
            apply_hits(tf, main, /*after_combat=*/false);
            if (tf->had_combat)
            {
                const std::vector<int>& atk_n = tf->attackers;
                int synced = 0;
                cfg.dev_added += DevelopTo(s, tf->combat, *tprev, [&](int num)
                    {
                        const bool attacked = std::find(atk_n.begin(), atk_n.end(), num) != atk_n.end();
                        if (struck(num) || !(attacked || precombat)) { return false; }
                        if (precombat)
                        {
                            pre_added.push_back(num);
                            if (!attacked) { la_sick.push_back(num); }
                        }
                        return true;
                    }, tfade, &synced);
                if (la_tr && synced > 0) { std::fprintf(stderr, "[la-trace]   fade sync (combat) %d theirs:%s\n", synced, LaBoard(s, 1).c_str()); }
            }
        }
        // ALWAYS-SWEEP IN THE LOOKAHEAD (USER 2026-12-11 Q2: "Always sweep makes sense for any opponent creatures."; the
        // provider's DuelAlwaysSweepsCreatures, Enchanted Evening): the real duel sweeps with the Parallax Wave + Opalescence
        // loop at the first window of the opponent's turn where it controls a creature our Wave can target (DuelRunner
        // GenericWindow: after a cast, an enters trigger, begin combat), so this projected turn sweeps the same way -- after
        // its burn and the creatures it cast and attacked with (haste) are on the board, BEFORE its attack -- not only at its
        // end step (SimulateEndAndStartNextTurn / RunTurnFrom run the ruled end-step sweep after this hook, for what it cast
        // after combat). PerformWaveOpalSweep does nothing unless the loop is live. Both rollout twins call this hook, so
        // they stay in lockstep.
        if (s.m_provider != nullptr && s.m_provider->DuelAlwaysSweepsCreatures()
            && OpponentHasWaveTargetCreature(s, s.active_player_index))
        {
            const int cyc = PerformWaveOpalSweep(s, "the opponent's turn, before its attack");
            if (la_tr)
            { std::fprintf(stderr, "[la-trace]   sweep cycles=%d theirs:%s ours:%s\n", cyc, LaBoard(s, 1).c_str(), LaBoard(s, 0).c_str()); }
        }
        else if (la_tr)
        {
            std::fprintf(stderr, "[la-trace]   no sweep (always=%d target=%d) theirs:%s\n",
                         (s.m_provider != nullptr && s.m_provider->DuelAlwaysSweepsCreatures()) ? 1 : 0,
                         OpponentHasWaveTargetCreature(s, s.active_player_index) ? 1 : 0, LaBoard(s, 1).c_str());
        }
        // S12FIX-FC item 11 (LaOppLoopSweep, above DevelopTo): ITS loop sweeps OUR creatures, before its attack.
        if (const int swept = LaOppLoopSweep(s); swept > 0)
        {
            if (la_tr) { std::fprintf(stderr, "[la-trace]   opp loop sweep (pre-attack) exiled=%d ours:%s\n", swept, LaBoard(s, 0).c_str()); }
        }
        bool any_attacker = false;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != 1 || sick(p.card.m_number)) { continue; }   // S10FIX: a non-attacker of the view
            if (CreatureNow(p) && !p.card.HasKeyword(Keyword::Defender) && CombatPowerOf(p, s) > 0) { any_attacker = true; }
        }
        // s8fix-leaf item 1 (MTG_DUEL_LA_OPP_HOLDBACK, DEFAULT ON; S8__Merfolk__EE__02 seq 38): ITS ATTACK IS ITS OWN TEAM
        // HOLD-BACK, not "everything attacks". The attack below used to send every untapped creature of the forecast side
        // whatever we could block with, while the real declaration of the same engine holds back what the defender's
        // blocks would kill for nothing (DecisionProvider::AttackWith -> ctrlblock::HoldBackAttacker on a duel side,
        // GameState::ctrl_block). So after Enchanted Evening + Opalescence, Merfolk's two 3/3 lords attacked our 5/5 in
        // every notional turn, one died to its block each time, and the 5/5 then walked in: EE scored a symmetric
        // Armageddon "win T8-T10" in all 8 worlds and kept reporting "win T9" for eleven rounds in which neither side ever
        // attacked (the real 3/3s held, and our 5/5 held from their double block). Now the forecast side keeps home what
        // ctrlblock::TeamHeldAmong holds -- the rule's declaration against the whole attack, then the clock projection
        // (everything attacks when it kills within MTG_CTRL_CLOCK_SWINGS attacking turns), to a fixpoint -- on the mirror
        // of the board as it DECLARES, i.e. before our after-attackers reactions below (a flash blocker we cast then is
        // not known to its declaration). With blocks off (cfg.blocks == None) nothing blocks, so nothing is held. A model
        // of the OTHER side's play, read on the searching side's thread: it removes no line of ours at any budget.
        std::vector<int> la_held;   // the forecast side's projections kept home (card numbers; the mirror keeps them)
        bool la_all_held = false;
        if (any_attacker && cfg.blocks != Blocks::None && LaOppHoldBackOn())
        {
            const GameState t0 = LaCombatMirror(s, nullptr);
            std::vector<int> cand = LaMirrorAttackers(t0);
            if (!la_sick.empty())   // S10FIX FORECAST item 1: a non-attacker of the view is no candidate
            {
                cand.erase(std::remove_if(cand.begin(), cand.end(), [&](int i)
                           { return sick(t0.battlefield[static_cast<std::size_t>(i)].card.m_number); }), cand.end());
            }
            la_held = ctrlblock::TeamHeldAmong(t0, 0, cand, {});
            la_all_held = !cand.empty() && la_held.size() >= cand.size();
            if (la_tr && !la_held.empty())
            {
                std::string hn;
                for (const int n : la_held) { const int bi = FindBf(s, n); hn += " " + (bi >= 0 ? s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str() : std::to_string(n)); }
                std::fprintf(stderr, "[la-trace]   opp holds %zu of %zu:%s\n", la_held.size(), cand.size(), hn.c_str());
            }
        }
        if ((!any_attacker || la_all_held) && tf == nullptr) { return 1; }   // (as before the forecast existed: the early return below)
        if (any_attacker && !la_all_held)
        {
            // W3-HOLD H3b: the after-attackers point (DuelHold.h): a flash blocker, a Vial put, burn or a bounce at an
            // attacker, on the attacking board, before the mirror below is built from it (so a flash blocker blocks).
            if (main && walk.Active())
            {
                walk.AfterAttackers();
                if (s.players[0].HasLost()) { return -1; }
            }
            // The mirrored scratch state (LaCombatMirror): the opponent's projections as player 0, our public board baked
            // as player 1, our projections offset by kMirror.
            constexpr int kMirror = kLaMirror;
            std::vector<int> my_creatures;   // our card numbers of every creature we put in
            GameState t = LaCombatMirror(s, &my_creatures);
            std::vector<int> atk = LaMirrorAttackers(t);
            if (!la_held.empty())   // s8fix-leaf item 1: what its declaration keeps home does not attack
            {
                atk.erase(std::remove_if(atk.begin(), atk.end(), [&](int i)
                          {
                              const int n = t.battlefield[static_cast<std::size_t>(i)].card.m_number;
                              return std::find(la_held.begin(), la_held.end(), n) != la_held.end();
                          }), atk.end());
            }
            if (!la_sick.empty())   // S10FIX FORECAST item 1: on the board for its statics, not in the attack
            {
                atk.erase(std::remove_if(atk.begin(), atk.end(), [&](int i)
                          { return sick(t.battlefield[static_cast<std::size_t>(i)].card.m_number); }), atk.end());
            }
            ++cfg.calls;
            // S9FIX-EECYC item 1 (LookaheadAttackMill; MTG_DUEL_LA_ATTACK_MILL, DEFAULT ON): its attackers' "whenever this
            // attacks" library triggers resolve against OUR library at the declaration, before our Wave response below
            // (CR 508.1m / 603.3: the trigger is on the stack before we get priority, so exiling the attacker in response
            // does not stop it -- the real channel's order, DuelRunner's BlockHook). A stated approximation: an attacker
            // our after-attackers reaction (walk.AfterAttackers above) already removed does not trigger here.
            if (LaAttackMillOn() && !atk.empty())
            {
                std::vector<Card> declared;
                for (const int i : atk) { declared.push_back(t.battlefield[static_cast<std::size_t>(i)].card); }
                const int milled = LookaheadAttackMill(s, declared);
                if (la_tr && milled > 0)
                { std::fprintf(stderr, "[la-trace]   attack mill %d (our library %zu)\n", milled, s.players[0].library.size()); }
            }
            // RESPONSE (cfg.respond): our Parallax Wave's fade counters may exile attackers before we block.
            int wave_left = 0;
            // WAVE RETURNS (WP14a; DuelChannel.h t_leaf_waves): our Waves (counters, and the attackers each holds in our
            // exile) so the leaf sees every exile come back when its Wave goes -- with or without a response.
            std::vector<std::pair<int, int>> wave_nums;
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index == 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
                { wave_nums.emplace_back(p.card.m_number, p.fade_counters); }
            }
            const std::vector<LeafWave> leaf_waves = LeafWavesOf(s, wave_nums);
            if (cfg.respond && cfg.blocks == Blocks::Searched)
            {
                for (const Permanent& p : s.battlefield)
                {
                    if (p.controller_index == 0 && p.fade_counters > 0 && p.card.m_name.str().rfind("Parallax Wave", 0) == 0)
                    { wave_left += p.fade_counters; }
                }
            }
            std::vector<std::pair<int, int>> parked;   // (attacker number, the paying Wave's number): parked, not gone
            int fid_wave = 0;   // READ-SIDE FIDELITY AUDIT (FcFidelity.h): attackers our Wave exiled below (print only)
            ctrlblock::Plan plan{ std::vector<std::vector<int>>(atk.size()) };
            if (cfg.blocks == Blocks::Rule) { plan = ctrlblock::RulePlan(t, atk); }
            else if (cfg.blocks == Blocks::Searched && wave_left > 0)
            {
                BlockPrune pr = cfg.prune;
                pr.wave_loop_need = WaveLoopNeed(s);   // WP9b: our loop at this turn's end step (s = our state)
                WaveChoice wc = SearchWaveBlocks(t, atk, /*exalted_bonus=*/0, static_cast<int>(atk.size()), wave_left,
                                                 cfg.unlimited, &pr, /*real_exile=*/false, &leaf_waves);
                cfg.cands += wc.cands;
                if (!wc.exile.empty())
                {
                    fid_wave = static_cast<int>(wc.exile.size());
                    std::vector<int> nums;
                    for (int i : atk) { nums.push_back(t.battlefield[static_cast<std::size_t>(i)].card.m_number); }
                    for (int num : wc.exile) { const int i = FindBf(t, num); if (i >= 0) { t.battlefield.erase(t.battlefield.begin() + i); } }
                    int decl = 0;
                    RebuildAttackers(t, nums, -1, atk, decl);
                    // Spend the counters (the first Waves first); each exiled attacker is parked in our exile linked to the
                    // Wave that paid for it, so it comes back when that Wave leaves (its fading sacrifice in our lookahead).
                    for (int num : wc.exile)
                    {
                        for (Permanent& p : s.battlefield)
                        {
                            if (p.controller_index != 0 || p.fade_counters <= 0 || p.card.m_name.str().rfind("Parallax Wave", 0) != 0) { continue; }
                            --p.fade_counters;
                            parked.emplace_back(num, p.card.m_number);
                            break;
                        }
                    }
                    cfg.wave_used += static_cast<long long>(wc.exile.size());
                }
                plan = std::move(wc.plan);
            }
            else if (cfg.blocks == Blocks::Searched)
            {
                BlockSearchStats bs;
                const std::vector<LeafWave>* const saved = t_leaf_waves;
                if (!leaf_waves.empty()) { t_leaf_waves = &leaf_waves; }
                plan = SearchBlocks(t, atk, /*exalted_bonus=*/0, static_cast<int>(atk.size()), cfg.unlimited, nullptr, &bs,
                                    &cfg.prune);
                t_leaf_waves = saved;
                cfg.cands += bs.cands;
                cfg.pruned += bs.pruned;
                if (blkcensus::On()) { blkcensus::Note(t, atk, cfg.unlimited, wave_nums, bs.cands); }   // IDEA-REUSE R2 (log only)
            }
            // READ-SIDE FIDELITY AUDIT (FcFidelity.h; MTG_DUEL_FC_FID, DEFAULT OFF, PRINT ONLY): the same attackers resolved
            // with the FORECAST's blocking rule on a copy of the mirror; with the same inputs it must deal the forecast's
            // own combat damage (a difference is a transfer defect). Reads nothing back: play is identical on and off.
            const bool fid = fcfid::On() && tf != nullptr && tf->had_combat;
            fcfid::Obs fo;
            if (fid)
            {
                fo.fc_atk = tf->attackers;
                for (const int i : atk) { fo.la_atk.push_back(t.battlefield[static_cast<std::size_t>(i)].card.m_number); }
                fo.fc_blk = tf->fid_blockers;
                for (const Permanent& q : t.battlefield)
                {
                    if (q.controller_index == 1 && !q.tapped && CreatureNow(q) && q.card.m_number >= kProjBase + kMirror)
                    { fo.la_blk.push_back(q.card.m_number - kProjBase - kMirror); }
                }
                fo.fc_dmg = tf->combat_dmg;
                fo.wave_exiled = fid_wave;
                fo.la_dmg = t.players[1].life;   // before the resolution below; the difference is taken after it
                if (!atk.empty())
                {
                    GameState tr = t;
                    // Only the forecast's blockers may block in the copy (FcFidelity.h Obs): ours the line added are tapped.
                    for (Permanent& q : tr.battlefield)
                    {
                        if (q.controller_index == 1 && q.card.m_number >= kProjBase + kMirror
                            && !fcfid::MayBlockInRuleCopy(fo, q.card.m_number - kProjBase - kMirror))
                        { q.tapped = true; }
                    }
                    const ctrlblock::Plan rp = tf->fid_rule ? ctrlblock::RulePlan(tr, atk)
                                                            : ctrlblock::Plan{ std::vector<std::vector<int>>(atk.size()) };
                    RevealLogPause pause;
                    ctrlblock::ForcePlanForTest(&rp);
                    ResolveCombatDamage(tr, atk, /*exalted_bonus=*/0, /*collect_descs=*/false, static_cast<int>(atk.size()));
                    ctrlblock::ForcePlanForTest(nullptr);
                    fo.rule_dmg = t.players[1].life - tr.players[1].life;
                }
            }
            if (!atk.empty())
            {
                RevealLogPause pause;
                ctrlblock::ForcePlanForTest(&plan);
                ResolveCombatDamage(t, atk, /*exalted_bonus=*/0, /*collect_descs=*/false, static_cast<int>(atk.size()));
                ctrlblock::ForcePlanForTest(nullptr);
            }
            if (fid)
            {
                fo.la_dmg -= t.players[1].life;
                const int fk = cfg.forecast ? s.turn_number - cfg.forecast->base_turn + 1 : -99;
                std::fprintf(stderr, "%s\n", fcfid::Line(fo, fk, main, s.players[0].life).c_str());
            }
            // Map the result back into our state.
            s.players[0].life = t.players[1].life;
            s.players[0].poison_counters = t.players[1].poison_counters;
            s.players[1].life = t.players[0].life;
            for (int i = static_cast<int>(s.battlefield.size()) - 1; i >= 0; --i)
            {
                Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
                if (p.controller_index != 1) { continue; }
                const int ti = FindBf(t, p.card.m_number);
                if (ti < 0)   // it died attacking, or our Wave exiled it (parked until that Wave leaves; a token is gone)
                {
                    for (const auto& [num, wave] : parked)
                    {
                        if (num != p.card.m_number || p.is_token) { continue; }
                        ParkLinked(s, wave, p.card);
                        break;
                    }
                    s.battlefield.erase(s.battlefield.begin() + i);
                    continue;
                }
                p.tapped = t.battlefield[static_cast<std::size_t>(ti)].tapped;
            }
            std::vector<int> died;
            for (int n : my_creatures) { if (FindBf(t, kProjBase + kMirror + n) < 0) { died.push_back(n); } }
            if (la_tr)
            {
                std::string dn;
                for (const int n : died) { const int bi = FindBf(s, n); dn += " " + (bi >= 0 ? s.battlefield[static_cast<std::size_t>(bi)].card.m_name.str() : std::to_string(n)); }
                std::fprintf(stderr, "[la-trace]   combat atk=%zu wave_left=%d us=%d them=%d died=[%s ]\n", atk.size(), wave_left,
                             s.players[0].life, s.players[1].life, dn.c_str());
            }
            if (!died.empty()) { ctrlinject::ApplyOwnerOp(s, ctrlinject::OwnerOp::Destroy, died); }
            if (s.players[0].HasLost()) { return -1; }
        }
        if (tf != nullptr)
        {
            apply_hits(tf, main, /*after_combat=*/true);   // HOLD-TIE FIX (above)
            // Its board at the end of its turn: pumps worn off, counters kept, and what it cast after combat (or did not
            // attack with) added as it stood.
            // S10FIX FORECAST item 1: what the combat view already put in and the combat or our reaction removed (died,
            // parked by our Wave) stays gone; FindBf already skips what is still here.
            // S12FIX-FC2 (d2): the end board's baseline is this turn's combat board when it had one.
            std::optional<FadeCounts> fcomb;
            if (tf->had_combat) { fcomb = FadeCountsOf(tf->combat); }
            int synced = 0;
            cfg.dev_added += DevelopTo(s, tf->end, *tprev, [&struck, &pre_added](int num)
                { return !struck(num) && std::find(pre_added.begin(), pre_added.end(), num) == pre_added.end(); },
                fcomb ? &*fcomb : tfade, &synced);
            if (la_tr && synced > 0) { std::fprintf(stderr, "[la-trace]   fade sync (end) %d theirs:%s\n", synced, LaBoard(s, 1).c_str()); }
            // S12FIX-FC item 11: a loop its main 2 completed sweeps at its end step.
            if (const int swept = LaOppLoopSweep(s); swept > 0)
            {
                    if (la_tr) { std::fprintf(stderr, "[la-trace]   opp loop sweep (end) exiled=%d ours:%s\n", swept, LaBoard(s, 0).c_str()); }
            }
        }
        return 0;
    };
    if (ft != nullptr) { ++cfg.dev_reads; }
    else if (cfg.forecast != nullptr) { ++cfg.dev_beyond; }
    const int r0 = one_turn(ft, prev, /*main=*/true, fade_prev ? &*fade_prev : nullptr);
    if (r0 < 0) { return false; }
    if (r0 > 0)
    {
        if (!walk.Active()) { return true; }
        walk.EndStep();   // W3-HOLD: beyond the forecast, the end step's actions (draw-go) are still ours
        return !s.players[0].HasLost();
    }
    if (ft != nullptr)
    {
        // EXTRA TURNS it took in this round (ForecastTurn::extra), each from its untap step, after the previous one.
        std::vector<int> xprev;
        const ForecastTurn* last = ft;
        for (const ForecastTurn& e : ft->extra)
        {
            ++cfg.dev_extra;
            xprev.clear();
            for (const PubPerm& pp : last->end.perms) { xprev.push_back(pp.perm.card.m_number); }
            for (Permanent& p : s.battlefield) { if (p.controller_index == 1) { p.tapped = false; } }
            (void)LaOppUpkeepFading(s, la_tr);   // S12FIX-FC2 (d1): each extra turn has its own upkeep
            const FadeCounts xfade = FadeCountsOf(last->end);   // d2: the board the previous turn ended with
            if (one_turn(&e, &xprev, /*main=*/false, &xfade) < 0) { return false; }
            last = &e;
        }
        // NON-DAMAGE LOSS (ForecastTurn::opp_alt_loss; MTG_DUEL_FC_ALT_LOSS, DEFAULT ON, =0 ignores it as before
        // 2026-12-27): its turn decked us or won by an alternate condition. Not assumed when our reaction struck one of
        // its spells (the line no longer follows the forecast that produced it), nor while we can't lose the game.
        static const bool s_alt_loss = EnvOn("MTG_DUEL_FC_ALT_LOSS", true);
        if (s_alt_loss && ft->opp_alt_loss && rx.struck.empty() && !PlayerCantLoseGameNow(s, 0))
        {
            ++cfg.dev_alt_loss;
            s.player_lost_on_draw = true;   // our loss as the rollout reads it (a deck-out is exactly this)
            return false;
        }
    }
    // W3-HOLD H3: its end step, after its whole turn developed: our instant-speed actions (DuelHold.h).
    if (walk.Active() && !s.players[0].HasLost()) { walk.EndStep(); }
    return !s.players[0].HasLost();
}

// W3-HOLD H3: core/DuelHooks.h g_react_live, registered once (this file is always linked into a duel build).
namespace
{
[[maybe_unused]] const bool s_react_live_registered = (duelhook::g_react_live = &hold::ReactLive, true);
// SET7 tera-4: core/DuelHooks.h g_defender_hand -- this thread's current development forecast's dealt hand (the joint
// sample's determinisation, nck::InstallSample keeps t_lookahead.forecast on sample k), on the turn it was made for only.
const std::vector<Card>* DefenderHandForModel(const GameState& s)
{
    const Forecast* f = t_lookahead.forecast;
    // v12: det_hand_dealt (every main forecast), not det_hand_on (set only when the other side reads this hand).
    if (f == nullptr || !(f->det_hand_dealt || f->det_hand_on) || s.turn_number != f->base_turn) { return nullptr; }
    return &f->det_hand;
}
[[maybe_unused]] const bool s_defender_hand_registered = (duelhook::g_defender_hand = &DefenderHandForModel, true);
// S12FIX-FC2 (d3): dueldef::g_loop_upkeeps (defined in ai/DuelDefenderModel.cpp, declared at the top of this file:
// DuelDefenderModel.h / DuelHooks.h are deliberately untouched, to keep the combined build incremental) -- how
// many of the defender's upkeeps come before its first
// turn with an Opalescence on its board, read off THIS sample only: its dealt hand (an Opalescence there = cast in its next
// turn, 1) and its development forecast (the first turn k' >= k whose combat or end board shows one: k' - k + 1, where
// k = s.turn_number - base_turn + 1 is its next notional turn, the hook's own convention). The forecast is read only
// inside its horizon (where the lookahead hook reads it on the same line anyway); 0 = neither shows one.
bool ViewShowsOpalescence(const PublicView& v)
{
    for (const PubPerm& pp : v.perms)
    {
        const CardDefinition* d = dueldef::ProjectionBaseDef(pp.perm);
        if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { return true; }
    }
    return false;
}
int DefenderLoopUpkeepsForModel(const GameState& s)
{
    int best = 0;
    if (const std::vector<Card>* hand = DefenderHandForModel(s))
    {
        for (const Card& c : *hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { best = 1; break; }
        }
    }
    const Forecast* f = t_lookahead.forecast;
    if (best != 1 && f != nullptr)
    {
        const int k = s.turn_number - f->base_turn + 1;
        const int hz = f->horizon;
        if (k >= 1 && (hz < 0 || k <= hz))
        {
            const Forecast& F = f->Body();
            for (int j = k; j <= static_cast<int>(F.turns.size()); ++j)
            {
                const ForecastTurn& t = F.turns[static_cast<std::size_t>(j - 1)];
                if ((t.had_combat && ViewShowsOpalescence(t.combat)) || ViewShowsOpalescence(t.end))
                {
                    const int u = j - k + 1;
                    if (best == 0 || u < best) { best = u; }
                    break;
                }
            }
        }
    }
    return best;
}
[[maybe_unused]] const bool s_defender_loop_registered = (dueldef::g_loop_upkeeps = &DefenderLoopUpkeepsForModel, true);
// W3-ZN: the core resolvers' real-hand scope (core/DuelHooks.h CoreRealHandScope; DuelZoneWire.cpp).
[[maybe_unused]] const bool s_real_hand_registered
    = (duelhook::g_real_hand_open = &OpenRealHandForCore, duelhook::g_real_hand_close = &CloseRealHandForCore, true);
// DUEL HIDDEN HAND H6: an owner-choice discard resolved by the executor reaches the owner (DuelHooks.h); the real state only.
void RecordOwnerDiscardForCore(GameState& s, int n) { if (&s == g_duel_life_real) { RecordOwnerDiscard(s, n); } }
[[maybe_unused]] const bool s_owner_discard_registered
    = (duelhook::g_record_owner_discard = &RecordOwnerDiscardForCore, true);
}

// WP-L item 2: does this duel side's own list (every zone that holds our cards after the mulligan) hold a land or
// permanent whose mana tap damages us (CardParams::tap_self_damage: pain lands, City of Brass, Ancient Tomb)? Behind
// MTG_DUEL_PAIN_PAY (HeuristicArm DUEL_PAIN_PAY, default ON). A side with no pain source is left unarmed: the payer
// would have nothing to minimise, and arming also turns off payment shortcuts that read an unarmed board.
bool OwnListArmsPainPay(const GameState& s)
{
    static const bool env = EnvOn("MTG_DUEL_PAIN_PAY", true);
    if (!heurarm::Flag(heurarm::DUEL_PAIN_PAY, env)) { return false; }
    auto pain = [](const Card& c)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        return d != nullptr && d->params.tap_self_damage > 0;
    };
    const Player& me = s.players[0];
    for (const Card& c : me.hand) { if (pain(c)) { return true; } }
    for (std::size_t i = 0; i < me.library.size(); ++i) { if (pain(me.library[i])) { return true; } }
    for (const Card& c : me.graveyard) { if (pain(c)) { return true; } }
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && pain(p.card)) { return true; } }
    return false;
}

void PrepareDuelState(GameState& s)
{
    Player& opp = s.players[1];
    opp.library = Library{};
    opp.hand.clear();
    opp.graveyard.clear();
    s.opponent2_library = Library{};
    s.opponent2_hand.clear();
    s.opponent_library_dealt = false;
    s.opponent_plays_lands   = false;
    s.opponent_library_read  = false;
    s.opponent_spawns        = nullptr;
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                       [](const Permanent& p) { return p.controller_index != 0; }),
                        s.battlefield.end());
    s.own_death_live = true;
    // WP-L item 2 (2026-12-21): on a duel side our life always matters, so a side whose own list holds a pain source
    // arms the damage-event model (OwnListArmsPainPay), and the pain-aware minimum-damage payer (dmgev::PainAwarePay)
    // chooses among the payments that make the same mana (a dominance fold under the mana-payment exemption).
    if (OwnListArmsPainPay(s)) { s.dmg_events_armed = true; }
    s.ctrl_block = static_cast<std::uint8_t>(1 + static_cast<int>(ctrlblock::Policy::Rule));
    // The own-turn search's Hexcatcher counter model: GameState::duel_hex_search's comment.
    s.duel_hex_search = true;
}
// Option::drop_spell_targets on the spell `e` (CR 608.2b, a spell with several targets some of which became illegal):
// the dropped card numbers leave its fixed-burn pin, so it resolves for the rest only (ResolveFixedBurnPin checks each
// half independently: a first of -3 and a second of -2 hit nothing). A blinked permanent keeps its card number here,
// so without this the spell would still find it (CR 400.7: it is a new object). GenericWindow (DuelRunner.cpp) and the split
// (DuelSplit.inc) apply it.
void DropPinTargets(StackEntry& e, const std::vector<int>& drop)
{
    if (drop.empty()) { return; }
    FixedBurnPin pin;
    if (!DecodeFixedBurnPin(e.tutor_target, pin)) { return; }
    const auto in = [&](int n) { return n > 0 && std::find(drop.begin(), drop.end(), n) != drop.end(); };
    if (in(pin.first)) { pin.first = -3; }
    if (in(pin.second)) { pin.second = -2; }
    e.tutor_target = WithFixedBurnPin(e.tutor_target, pin);
}

}  // namespace duel
