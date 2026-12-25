// W3-LDF: OPPONENT ZONES ON THE WIRE (DuelChannel.h, the section of that name): the zone view a side's turn view
// carries for the other side (graveyard, hand, emblems), its sampling, the executor's real-hand scope, and the zone
// parts of Diff and Apply. Every piece is inert unless a list holds a zone-reading card (ZoneReadsOf), so every duel
// without one is byte-identical. Reached only by the duel driver and the unit tests.
#include "DuelChannel.h"
#include "../cards/CardDatabase.h"
#include "../core/SpellEffects.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace duel
{
namespace
{
bool InCardsZ(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; });
}
int FindOnBfZ(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}
// A seeded deal that reads neither the real order nor anything but the multiset: the pool in CANONICAL order (card
// number, then name), shuffled by the engine's own platform-stable Library shuffle, the first `n_hand` to `hand`, the
// rest to `rest` in the dealt order.
void DealCanonical(std::vector<Card> pool, std::size_t n_hand, std::uint64_t seed, std::vector<Card>& hand,
                   std::vector<Card>& rest)
{
    std::sort(pool.begin(), pool.end(), [](const Card& a, const Card& b)
              { return a.m_number != b.m_number ? a.m_number < b.m_number : a.m_name.str() < b.m_name.str(); });
    Library lib;
    for (Card& c : pool) { lib.push_back(std::move(c)); }
    lib.Shuffle(seed);
    for (std::size_t i = 0; i < n_hand && !lib.empty(); ++i) { hand.push_back(lib.DrawTop()); }
    for (std::size_t i = 0; i < lib.size(); ++i) { rest.push_back(lib.RawAt(i)); }
}
constexpr std::uint64_t kZoneTag = 0x5A4F4E4556494557ull;   // "ZONEVIEW"
std::uint64_t ZoneSeed(const GameState& s, std::uint64_t salt)
{
    return (s.game_seed * 0x9E3779B97F4A7C15ull) ^ (static_cast<std::uint64_t>(s.turn_number) << 32) ^ kZoneTag ^ salt;
}
void Gap(const char* what) { if (t_zone_gap != nullptr) { t_zone_gap(what); } }
// A recorded real-hand Discard op of the owner's card `own` (GameState::duel_zone_ops kind 1).
bool DiscardOpFor(const GameState& s, int own)
{
    for (const std::int32_t op : s.duel_zone_ops) { if ((op >> 16) == 1 && (op & 0xFFFF) == (own & 0xFFFF)) { return true; } }
    return false;
}
}  // namespace

// ---- the consumer registry ------------------------------------------------------------------------------------------
// W3-LDF PER-CONSUMER HOOKS. Each package that brings a zone-reading card adds ONE line here when it lands (its param
// is not on this base, so the line cannot be written yet). Until then the zones never cross (byte-identical):
//   * P20 (wip/ctl-p20; Hymn to Tourach, Mind Twist, Thoughtseize, Inquisition of Kozilek, Syphon Mind):
//       if (oppdiscard::IsOpponentDiscardCard(d.params)) { bits |= kZoneHand; }      (#include "../core/OpponentDiscard.h")
//     and, in EffectHandler's executor call of the shared targeted-discard body only (never apply_one):
//       duel::RealHandScope real_hand(state, /*revealed=*/oppdiscard::IsRevealPick(def.params));
//     and, in the each-other-player (Syphon Mind) body's EXECUTOR call: duel::RecordOwnerDiscard(state, n_discarded).
//   * W1-4 (wip/ctl-w1-4; Tormod's Crypt):  if (d.params.tap_sac_exile_target_player_graveyard) { bits |= kZoneGraveyard; }
//   * P4 (wip/ctl-p4; Farewell's "Exile all graveyards" mode):
//       for (const std::string& m : d.params.modal_modes) { if (m == "ExileAllGraveyards") { bits |= kZoneGraveyard; } }
//   * P7 (wip/ctl-p7; Reanimate, Animate Dead, Dance of the Dead): if (d.params.reanimate_any_graveyard) { bits |= kZoneGraveyard; }
//     (its target then sees the other side's graveyard; putting that card onto OUR battlefield is the named gap
//     LDF-FOREIGN-REANIMATE until the C8 control-change message exists.)
// Existing cards that read an opponent's graveyard (Deathrite Shaman's land exile, Scavenging Ooze-like effects) are
// deliberately NOT listed: adding them is a correctness change that moves existing duels, for its own A/B.
std::uint8_t ZoneReadsOf(const CardDefinition& d)
{
    std::uint8_t bits = 0;
    (void)d;
    return bits;
}

// W3-LDF EMBLEM HOOKS. An emblem a player holds that acts in the OTHER side's state too (Ob Nixilis Reignited's -8:
// "Whenever a player draws a card, you lose 2 life" -- the holder loses life for the other side's draws). Add when W1-2
// lands (Player::emblem_draw_life_loss):
//   EmblemsOf:      if (p.emblem_draw_life_loss > 0) { out.emplace_back("draw_life_loss", p.emblem_draw_life_loss); }
//   ProjectEmblems: if (name == "draw_life_loss") { opp.emblem_draw_life_loss = n; }
//   GrantEmblem:    if (name == "draw_life_loss") { me.emblem_draw_life_loss += amount; return true; }
// Emblems that act only in their holder's own state (Gideon's team pump, Chandra's spell-cast damage) never cross.
std::vector<std::pair<std::string, int>> EmblemsOf(const Player& p)
{
    std::vector<std::pair<std::string, int>> out;
    (void)p;
    return out;
}
void ProjectEmblems(Player& opp, const std::vector<std::pair<std::string, int>>& emblems)
{
    for (const auto& [name, n] : emblems) { (void)name; (void)n; }
    (void)opp;
}
bool GrantEmblem(Player& me, const std::string& name, int amount)
{
    (void)me; (void)name; (void)amount;
    return false;
}

// ---- the owner's side: the zone view --------------------------------------------------------------------------------
void FillZoneView(const GameState& owner, PublicView& v)
{
    const Player& me = owner.players[0];
    v.emblems = EmblemsOf(me);
    const std::uint8_t bits = static_cast<std::uint8_t>(owner.duel_send_zones & 0x7F);
    if ((bits & (kZoneGraveyard | kZoneHand)) == 0) { return; }
    v.has_zones = true;
    if ((bits & kZoneGraveyard) != 0)
    {
        for (Card c : me.graveyard)
        {
            c.m_number = kProjBase + c.m_number;
            v.graveyard.push_back(std::move(c));
        }
    }
    if ((bits & kZoneHand) != 0)
    {
        // The other side KNOWS: every card publicly seen (m_public_known), a staged card, or the whole hand while it is
        // revealed (Telepathy). The rest is a sample of the unseen pool (the hand's unknown cards + the library: as a
        // multiset exactly the open list minus every public zone), dealt canonically.
        const bool revealed = HandRevealed(owner, 0);
        std::vector<Card> pool;
        std::vector<Card> known;
        for (const Card& c : me.hand)
        {
            if (revealed || c.m_public_known || c.m_is_staged) { known.push_back(c); }
            else { pool.push_back(c); }
        }
        const std::size_t unknown = pool.size();
        for (std::size_t i = 0; i < me.library.size(); ++i) { pool.push_back(me.library.RawAt(i)); }
        std::vector<Card> sampled, rest;
        DealCanonical(std::move(pool), unknown, ZoneSeed(owner, me.hand.size()), sampled, rest);
        v.hand_n = static_cast<int>(me.hand.size());
        for (Card c : known) { c.m_number = kProjBase + c.m_number; c.m_public_known = true; v.hand.push_back(std::move(c)); }
        for (Card c : sampled) { c.m_number = kProjBase + c.m_number; c.m_public_known = false; v.hand.push_back(std::move(c)); }
        for (Card c : rest) { c.m_number = kProjBase + c.m_number; c.m_public_known = false; v.unseen.push_back(std::move(c)); }
    }
}

// ---- the receiver's side: the K-sample chance node ------------------------------------------------------------------
void ResampleOpponentHidden(GameState& s, int k)
{
    if (k <= 0 || (s.duel_send_zones & kZoneRecvHand) == 0) { return; }
    Player& opp = s.players[1];
    std::vector<Card> pool;
    std::vector<Card> keep;
    for (const Card& c : opp.hand) { if (c.m_public_known || c.m_is_staged) { keep.push_back(c); } else { pool.push_back(c); } }
    const std::size_t unknown = pool.size();
    for (std::size_t i = 0; i < opp.library.size(); ++i) { pool.push_back(opp.library.RawAt(i)); }
    std::vector<Card> sampled, rest;
    DealCanonical(std::move(pool), unknown, ZoneSeed(s, 0x4B00ull + static_cast<std::uint64_t>(k)), sampled, rest);
    opp.hand = std::move(keep);
    for (Card& c : sampled) { opp.hand.push_back(std::move(c)); }
    opp.library = Library{};
    for (Card& c : rest) { opp.library.push_back(std::move(c)); }
}

// ---- the executor's real-hand scope ---------------------------------------------------------------------------------
RealHandScope::RealHandScope(GameState& s, bool revealed)
{
    if (t_opp_real_hand == nullptr || (s.duel_send_zones & kZoneRecvHand) == 0 || &s != g_duel_life_real) { return; }
    s_ = &s;
    active_ = true;
    revealed_ = revealed;
    Player& opp = s.players[1];
    // Everything players[1] holds hidden here (the sample + the unseen pool) is, as a multiset, the real hand + the real
    // library: take the real hand's cards out of it BY NAME (one each) and the rest is the real library's multiset.
    std::vector<Card> pool = opp.hand;
    for (std::size_t i = 0; i < opp.library.size(); ++i) { pool.push_back(opp.library.RawAt(i)); }
    opp.hand.clear();
    for (const Card& rc : *t_opp_real_hand)
    {
        Card c = rc;
        c.m_public_known = revealed || rc.m_public_known;
        before_.push_back(c.m_number);
        auto it = std::find_if(pool.begin(), pool.end(), [&](const Card& p) { return p.m_number == rc.m_number; });
        if (it == pool.end())
        { it = std::find_if(pool.begin(), pool.end(), [&](const Card& p) { return p.m_name.str() == rc.m_name.str(); }); }
        if (it != pool.end()) { pool.erase(it); }
        opp.hand.push_back(std::move(c));
    }
    opp.library = Library{};
    for (Card& c : pool) { opp.library.push_back(std::move(c)); }
}

RealHandScope::~RealHandScope()
{
    if (!active_) { return; }
    GameState& s = *s_;
    Player& opp = s.players[1];
    std::vector<Card>& real = *t_opp_real_hand;
    for (const int n : before_)
    {
        if (InCardsZ(opp.hand, n)) { continue; }
        s.NoteDuelZoneOp(1, OwnerNumber(n));   // it left the real hand: the owner discards that card
        real.erase(std::remove_if(real.begin(), real.end(), [&](const Card& c) { return c.m_number == n; }), real.end());
    }
    if (revealed_)
    {
        s.NoteDuelZoneOp(3, 0);
        for (Card& c : real) { c.m_public_known = true; }
        return;   // seen: the real cards stay as they are, known
    }
    // Not revealed: what is left of the real hand goes back into the pool and a fresh sample comes out (the only real
    // information kept is what the effect made public: the discarded cards).
    std::vector<Card> pool;
    std::vector<Card> keep;
    for (const Card& c : opp.hand) { if (c.m_public_known || c.m_is_staged) { keep.push_back(c); } else { pool.push_back(c); } }
    const std::size_t unknown = pool.size();
    for (std::size_t i = 0; i < opp.library.size(); ++i) { pool.push_back(opp.library.RawAt(i)); }
    std::vector<Card> sampled, rest;
    DealCanonical(std::move(pool), unknown, ZoneSeed(s, 0x52480000ull + before_.size()), sampled, rest);
    opp.hand = std::move(keep);
    for (Card& c : sampled) { opp.hand.push_back(std::move(c)); }
    opp.library = Library{};
    for (Card& c : rest) { opp.library.push_back(std::move(c)); }
}

void RecordOwnerDiscard(GameState& s, int n)
{
    if (n <= 0 || (s.duel_send_zones & kZoneRecvHand) == 0) { return; }
    s.NoteDuelZoneOp(2, n);
}

// ---- Diff / Apply ---------------------------------------------------------------------------------------------------
void DiffZones(const GameState& s, const Given& g, std::vector<Msg>& out, std::vector<std::string>* notes)
{
    const Player& opp = s.players[1];
    for (const int num : g.graveyard)
    {
        if (InCardsZ(opp.graveyard, num)) { continue; }
        const int own = OwnerNumber(num);
        if (InCardsZ(s.exile, num)) { out.push_back(Msg{ MsgKind::GraveExile, own, 0, "" }); continue; }
        const int bi = FindOnBfZ(s, num);
        if (bi >= 0 && s.battlefield[static_cast<std::size_t>(bi)].controller_index != 1)
        {
            if (notes) { notes->push_back("unsupported: LDF-FOREIGN-REANIMATE #" + std::to_string(own)); }
            Gap("ldf_foreign_reanimate");
            continue;
        }
        if (notes) { notes->push_back("unsupported: LDF-GY-OTHER #" + std::to_string(own)); }
        Gap("ldf_gy_other");
    }
    for (const std::int32_t op : s.duel_zone_ops)
    {
        const int kind = static_cast<int>(op >> 16);
        const int val = static_cast<int>(op & 0xFFFF);
        if (kind == 1) { out.push_back(Msg{ MsgKind::Discard, val, 0, "" }); }
        else if (kind == 2) { out.push_back(Msg{ MsgKind::DiscardOwner, 0, val, "" }); }
        else if (kind == 3) { out.push_back(Msg{ MsgKind::RevealHand, 0, 0, "" }); }
    }
    // W3-LDF review: a zone-view hand card that left players[1]'s hidden zones (hand + library) for any other zone
    // without a recorded op was taken by a hand effect that resolved on the SAMPLE outside RealHandScope (a rollout-only
    // path in the executor, an off-turn window where no real hand is installed, a consumer that did not open the scope):
    // nothing reaches the owner, so it is named, never silent. A card the scope or a re-deal moved into the library is
    // still hidden (not a departure).
    int owner_discards = 0;
    for (const std::int32_t op : s.duel_zone_ops) { if ((op >> 16) == 2) { owner_discards += op & 0xFFFF; } }
    for (const int num : g.zone_hand)
    {
        if (InCardsZ(opp.hand, num) || DiscardOpFor(s, OwnerNumber(num))) { continue; }
        bool hidden = false;
        for (std::size_t i = 0; i < opp.library.size() && !hidden; ++i) { hidden = opp.library.RawAt(i).m_number == num; }
        if (hidden) { continue; }
        if (owner_discards > 0) { --owner_discards; continue; }   // the sample's share of an owner-choice discard
        if (notes) { notes->push_back("unsupported: LDF-HAND-UNSCOPED #" + std::to_string(OwnerNumber(num))); }
        Gap("ldf_hand_unscoped");
    }
    for (const auto& [name, n] : EmblemsOf(opp))
    {
        int was = 0;
        for (const auto& [gn, gv] : g.emblems) { if (gn == name) { was = gv; } }
        if (n > was) { out.push_back(Msg{ MsgKind::Emblem, 0, n - was, name }); }
    }
}

bool ApplyZoneMsg(GameState& s, const Msg& m, std::vector<std::string>* log)
{
    const int me = s.active_player_index;
    Player& p = s.players[static_cast<std::size_t>(me)];
    switch (m.kind)
    {
        case MsgKind::Discard:
        {
            for (int i = 0; i < static_cast<int>(p.hand.size()); ++i)
            {
                if (p.hand[static_cast<std::size_t>(i)].m_number != m.number) { continue; }
                // The owner's own discard primitive: madness, Curator and graveyard-entry watchers fire HERE. A madness
                // card is treated as declined (no host for its trigger out of turn: P18's duel routing).
                (void)DiscardCardFromHand(s, me, i, nullptr, "discarded by the other side");
                return true;
            }
            if (log) { log->push_back("unsupported: LDF-DISCARD-MISSING #" + std::to_string(m.number)); }
            Gap("ldf_discard_missing");
            return false;
        }
        case MsgKind::DiscardOwner:
        {
            // NAMED GAP LDF-OWNER-DISCARD: the owner's provider order (ChooseNonCleanupDiscardIndex), not a searched
            // choice. A human owner reaches the viewer's non-cleanup discard chooser only if g_play_discard_chooser is
            // installed on the applying thread (not verified for duel play; R9 owns the duel prompt).
            int done = 0;
            for (; done < m.amount; ++done)
            {
                const int idx = ChooseNonCleanupDiscardIndex(s, me, "the other side's effect");
                if (idx < 0) { break; }
                (void)DiscardCardFromHand(s, me, idx, nullptr, "discarded for the other side's effect");
            }
            return done > 0;
        }
        case MsgKind::RevealHand:
            for (Card& c : p.hand) { c.m_public_known = true; }
            return !p.hand.empty();
        case MsgKind::GraveExile:
            for (std::size_t i = 0; i < p.graveyard.size(); ++i)
            {
                if (p.graveyard[i].m_number != m.number) { continue; }
                s.exile.push_back(p.graveyard[i]);
                p.graveyard.erase(p.graveyard.begin() + static_cast<std::ptrdiff_t>(i));
                return true;
            }
            return false;
        case MsgKind::Emblem:
            return GrantEmblem(p, m.name, m.amount);
        default:
            return false;
    }
}
}  // namespace duel
