// W3-LDF: OPPONENT ZONES ON THE WIRE (DuelChannel.h, the section of that name): the zone view a side's turn view
// carries for the other side (graveyard, hand, emblems), its sampling, the executor's real-hand scope, and the zone
// parts of Diff and Apply. Every piece is inert unless a list holds a zone-reading card (ZoneReadsOf), so every duel
// without one is byte-identical. Reached only by the duel driver and the unit tests.
#include "DuelChannel.h"
#include "../cards/CardDatabase.h"
#include "../core/SpellEffects.h"
#include "../core/OpponentDiscard.h"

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
// A recorded real-hand Discard op of the owner's card `own` (GameState::duel_zone_ops kind 1), or (W3-ZN) a hand
// exile of it (kind 4) or a library exile of it (kind 5: a hidden card the zone view had dealt into the sample hand and
// the real-hand scope's re-split put back into the library before The Stone Brain exiled it there).
bool DiscardOpFor(const GameState& s, int own)
{
    for (const std::int32_t op : s.duel_zone_ops)
    {
        const int kind = static_cast<int>(op >> 16);
        if ((kind == 1 || kind == 4 || kind == 5) && (op & 0xFFFF) == (own & 0xFFFF)) { return true; }
    }
    return false;
}
// W3-ZN: the name of the card `kProjBase + own` this state exiled (the LibExile / HandExile fallback), or "".
std::string ExiledName(const GameState& s, int own)
{
    for (const Card& c : s.exile) { if (c.m_number == kProjBase + own) { return c.m_name.str(); } }
    return std::string();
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
// W3-ZN (2026-12-25): the W1-4 / P4 / P7 lines above are now IN ZoneReadsOf below (their params are on this base), with
// W1-8's Relic of Progenitus, The Stone Brain and Portal to Phyrexia. The P20 hand lines are NOT (W3-ZN's scope is the
// graveyard cards and The Stone Brain; P20's executor-side RealHandScope call is its own change).
// Existing cards that read an opponent's graveyard (Deathrite Shaman's land exile, Scavenging Ooze-like effects) are
// deliberately NOT listed: adding them is a correctness change that moves existing duels, for its own A/B.
std::uint8_t ZoneReadsOf(const CardDefinition& d)
{
    std::uint8_t bits = 0;
    const CardParams& p = d.params;
    // W3-ZN (control decks batch 5): the opponent-zone cards whose params are on this base. Each reads the OTHER
    // side's graveyard (its target / its "all graveyards" / its reanimation candidates); The Stone Brain also searches
    // the hand (revealing it) and the library, which the zone view's unseen pool stands for.
    if (p.tap_sac_exile_target_player_graveyard) { bits |= kZoneGraveyard; }               // W1-4 Tormod's Crypt
    for (const ModalMode mm : p.modal_modes)                                                // P4 Farewell
    { if (mm == ModalMode::ExileAllGraveyards) { bits |= kZoneGraveyard; } }
    if (p.reanimate_any_graveyard) { bits |= kZoneGraveyard; }                              // P7 Reanimate, Animate Dead
    if (p.tap_target_player_exiles_gy_card || p.exile_self_exile_all_graveyards_draw_cost.has_value())
    { bits |= kZoneGraveyard; }                                                              // W1-8 Relic of Progenitus
    if (p.stone_brain_extirpate_cost.has_value()) { bits |= kZoneGraveyard | kZoneHand; }   // W1-8 The Stone Brain
    if (p.upkeep_gy_reanimate_any_graveyard) { bits |= kZoneGraveyard; }                   // W1-8 Portal to Phyrexia
    // DUEL HIDDEN HAND (logs/duel/duel-hiddenhand.md H1; MTG_DUEL_HIDDEN_HAND, DEFAULT ON): the P20 cards (Hymn to
    // Tourach, Mind Twist, Thoughtseize, Inquisition of Kozilek, Syphon Mind) read the other side's hand: its count, the
    // cards this side has seen, and a sample of the rest. Their executor resolutions open the real-hand scope
    // (OpponentDiscard.h) and Syphon Mind's records the owner's own discard (RecordOwnerDiscard).
    if (oppdiscard::DuelHiddenHandOn() && oppdiscard::IsOpponentDiscardCard(p)) { bits |= kZoneHand; }
    // 8 RACK STAGE 2 (docs/design/duel-stage2-8rack.md B2; same switch, completeness): The Rack (3 minus the cards in the
    // chosen player's hand) and Shrieking Affliction (one or fewer cards) read the OTHER side's hand COUNT at its notional
    // upkeep in this side's lookahead. Without the zone view that hand is empty there, so a list holding either card but
    // no discard spell would credit the full 3 per Rack and the Affliction's 3 on every notional upkeep. 8 Rack's own
    // list is already stamped by its discard spells, and no other list holds either card: byte-identical today.
    if (oppdiscard::DuelHiddenHandOn()
        && (p.upkeep_chosen_player_damage_hand_deficit > 0 || p.upkeep_each_opponent_lose_life_hand_at_most >= 0))
    { bits |= kZoneHand; }
    for (const CardParams::LoyaltyAbilityParam& ab : p.loyalty_abilities)                  // Liliana Vess -8
    { if (ab.effect == "reanimate_all_creatures_all_graveyards") { bits |= kZoneGraveyard; } }
    return bits;
}

// 8 RACK STAGE 2 B1 (MTG_DUEL_BRIDGE_HAND_COUNT; DuelChannel.h ZoneSendsOwnOf). THE DEFECT: Ensnaring Bridge's cap is its
// controller's hand size (BridgeForbidsAttack reads s.players[controller].hand). In the OTHER side's state -- where that
// side's executor declares its REAL attackers (Combat.cpp DeclareAttackerIndices, AIEngine::DeclareAttackers), its
// forecast of its own turns runs, and the human duel ask is built -- the Bridge is a projection controlled by
// players[1], whose hand is EMPTY unless that side's list reads hands (ZoneReadsOf). So the cap read there is 0: every
// creature with power > 0 is refused in the real game even while the Bridge's controller holds cards (CR 508.1c reads
// the real count). A rules error in the real game, in 8 Rack's favour, in every pairing whose opponent list has no
// hand reader (all nine of the combined set). THE FIX: the Bridge's owner sends its hand zone (count + public cards +
// a sample of the rest: FillZoneView, never its real hidden cards), so the other state holds the exact count.
bool BridgeHandCountOn()
{
    static const bool v = EnvOn("MTG_DUEL_BRIDGE_HAND_COUNT", true);   // DEFAULT ON (int13k-f integration, coordinator 2027-01-02; was OFF per the ideas brief): a rules fix
    return v;
}
std::uint8_t ZoneSendsOwnOf(const CardDefinition& d)
{
    std::uint8_t bits = 0;
    if (BridgeHandCountOn() && d.params.static_attack_max_power_hand_size) { bits |= kZoneHand; }   // Ensnaring Bridge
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

// ---- DUEL HIDDEN HAND H2: the zone-view hand IS the forecast's hand ---------------------------------------------------
// The opponent's development in our lookahead is its forecast, played on the forecast's own determinisation of its hand
// (DeterminiseSample: keep-conditioned exactly when the forecast is, revealed cards pinned). The hand our search acts on
// must be that same hand, or a discard hits a card the forecast does not hold (and the hand counterfactual,
// RemovalCounterfactual, would replay every line). So: the known cards stay; the forecast's dealt cards are taken from
// our hidden multiset (by number, else by name); the rest of that multiset is the library, in its order. All or nothing:
// a hand that cannot be matched (sizes differ, a card not found, the E8 library holds the hidden pool) keeps the old deal.
bool AlignOpponentHandToForecast(GameState& s, const Forecast* f)
{
    if (f == nullptr || !f->det_hand_on || !oppdiscard::DuelHiddenHandOn() || (s.duel_send_zones & kZoneRecvHand) == 0
        || s.opponent_library_dealt)
    { return false; }
    Player& opp = s.players[1];
    std::vector<Card> keep, pool;
    for (const Card& c : opp.hand) { if (c.m_public_known || c.m_is_staged) { keep.push_back(c); } else { pool.push_back(c); } }
    for (std::size_t i = 0; i < opp.library.size(); ++i) { pool.push_back(opp.library.RawAt(i)); }
    std::vector<Card> dealt;
    for (const Card& d : f->det_hand)
    {
        const int num = kProjBase + d.m_number;
        if (InCardsZ(keep, num)) { continue; }   // a card this side knows: already kept
        auto it = std::find_if(pool.begin(), pool.end(), [&](const Card& c) { return c.m_number == num; });
        if (it == pool.end())
        { it = std::find_if(pool.begin(), pool.end(), [&](const Card& c) { return c.m_name.str() == d.m_name.str(); }); }
        if (it == pool.end()) { return false; }
        Card c = *it;
        c.m_public_known = false;
        dealt.push_back(std::move(c));
        pool.erase(it);
    }
    if (keep.size() + dealt.size() != opp.hand.size()) { return false; }
    opp.hand = std::move(keep);
    for (Card& c : dealt) { opp.hand.push_back(std::move(c)); }
    opp.library = Library{};
    for (Card& c : pool) { opp.library.push_back(std::move(c)); }
    return true;
}

// ---- the receiver's side: the K-sample chance node ------------------------------------------------------------------
void ResampleOpponentHidden(GameState& s, int k)
{
    if (k <= 0 || (s.duel_send_zones & kZoneRecvHand) == 0) { return; }
    // H2: joint sample k's hand is forecast k's (NcK.h: InstallSample(k) installed it just before this hook).
    if (AlignOpponentHandToForecast(s, t_lookahead.forecast)) { return; }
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
// 8 RACK STAGE 2 A2 (docs/design/duel-stage2-8rack.md; MTG_DUEL_REAL_HAND_REFRESH, DEFAULT ON: a correctness fix). The
// real copy (t_opp_real_hand) is taken at the START of the active side's turn (DuelRunner: y_real_hand; DuelSplit:
// YBrief::real_hand) and the owner's own state is not touched until that turn ends. A card the owner took out of its
// hand DURING the turn -- a response cast from hand (a counterspell, Brainstorm, Force of Vigor cast or pitched), an
// Aether Vial put, a cycled card -- is already in the active side's REAL state as the owner's public card, under the same
// projection number, while the copy still lists it. The scope then installed it as a hand card a second time (and took
// a same-named card out of the hidden pool for it): the pick could name a card that is gone (LDF-DISCARD-MISSING in the
// owner's process) and the hand count was one too many. THE FIX: before installing, drop from the copy every card whose
// number is on the battlefield, on the stack (a spell), in exile or in a graveyard of this state -- a card cannot be in
// two zones, so this is exact, and it reads only public zones (no hidden information enters). NOT covered (documented
// residual): cards the owner DREW in response (they are in its real hand, but only the owner's process knows which).
bool RealHandRefreshOn()
{
    static const bool v = EnvOn("MTG_DUEL_REAL_HAND_REFRESH", true);
    return v;
}
int PruneDepartedRealHand(const GameState& s, std::vector<Card>& real)
{
    auto elsewhere = [&](int n)
    {
        if (FindOnBfZ(s, n) >= 0 || InCardsZ(s.exile, n)) { return true; }
        for (const Player& p : s.players) { if (InCardsZ(p.graveyard, n)) { return true; } }
        for (const StackEntry& e : s.stack)
        { if (e.type == StackEntry::EntryType::Spell && !e.is_copy && e.source.m_number == n) { return true; } }
        return false;
    };
    const std::size_t before = real.size();
    real.erase(std::remove_if(real.begin(), real.end(), [&](const Card& c) { return elsewhere(c.m_number); }), real.end());
    return static_cast<int>(before - real.size());
}

RealHandScope::RealHandScope(GameState& s, bool revealed)
{
    if (t_opp_real_hand == nullptr || (s.duel_send_zones & kZoneRecvHand) == 0 || &s != g_duel_life_real) { return; }
    s_ = &s;
    active_ = true;
    revealed_ = revealed;
    if (RealHandRefreshOn()) { (void)PruneDepartedRealHand(s, *t_opp_real_hand); }   // A2 (see PruneDepartedRealHand)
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
        // It left the real hand: the owner discards that card -- or (W3-ZN) exiles it, when it went to exile (The Stone
        // Brain's search): no discard, no madness, no discard watcher.
        s.NoteDuelZoneOp(InCardsZ(s.exile, n) ? 4 : 1, OwnerNumber(n));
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

// W3-ZN: the core resolvers' handle on RealHandScope (core/DuelHooks.h CoreRealHandScope; registered in DuelChannel.cpp).
void* OpenRealHandForCore(GameState& s, bool revealed)
{
    RealHandScope* sc = new RealHandScope(s, revealed);
    if (!sc->Active()) { delete sc; return nullptr; }   // inactive: nothing to close
    return sc;
}
void CloseRealHandForCore(void* scope) { delete static_cast<RealHandScope*>(scope); }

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
        if (bi >= 0 && s.battlefield[static_cast<std::size_t>(bi)].controller_index == 0)
        {
            // W3-ZN (was the named gap LDF-FOREIGN-REANIMATE): we put the owner's graveyard card onto OUR battlefield
            // (Reanimate / Animate Dead on either graveyard, Portal to Phyrexia's upkeep). A control split, the card
            // leaving the owner's graveyard: the owner lends it (Steal kStealReanimate, no reply); our permanent is the real
            // card, and its later departure returns it to the owner (ReturnLentCard).
            const Permanent& p = s.battlefield[static_cast<std::size_t>(bi)];
            Msg m{ MsgKind::Steal, own, kStealReanimate, p.card.m_name.str() };
            m.gift = p;
            out.push_back(std::move(m));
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
        // 8 RACK STAGE 2 B3 (MTG_DUEL_OWNER_ART_ALT): the value may carry oppdiscard::kOwnerDiscardArtAlt (Wrench Mind's
        // "unless they discard an artifact card"); it crosses as DiscardOwner's `number` 1 (0 = plain N cards, as before).
        else if (kind == 2)
        {
            const bool alt = (val & oppdiscard::kOwnerDiscardArtAlt) != 0;
            out.push_back(Msg{ MsgKind::DiscardOwner, alt ? 1 : 0, val & ~oppdiscard::kOwnerDiscardArtAlt, "" });
        }
        else if (kind == 3) { out.push_back(Msg{ MsgKind::RevealHand, 0, 0, "" }); }
        // W3-ZN (The Stone Brain): a hand exile, a library exile (with the name: the owner's fallback), the shuffle +
        // draws -- in the order the resolution recorded them.
        else if (kind == 4) { out.push_back(Msg{ MsgKind::HandExile, val, 0, ExiledName(s, val) }); }
        else if (kind == 5) { out.push_back(Msg{ MsgKind::LibExile, val, 0, ExiledName(s, val) }); }
        else if (kind == 6) { out.push_back(Msg{ MsgKind::ShuffleDraw, 0, val, "" }); }
    }
    // W3-LDF review: a zone-view hand card that left players[1]'s hidden zones (hand + library) for any other zone
    // without a recorded op was taken by a hand effect that resolved on the SAMPLE outside RealHandScope (a rollout-only
    // path in the executor, an off-turn window where no real hand is installed, a consumer that did not open the scope):
    // nothing reaches the owner, so it is named, never silent. A card the scope or a re-deal moved into the library is
    // still hidden (not a departure).
    int owner_discards = 0;
    for (const std::int32_t op : s.duel_zone_ops)
    { if ((op >> 16) == 2) { owner_discards += (op & 0xFFFF) & ~oppdiscard::kOwnerDiscardArtAlt; } }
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
                // card is treated as declined (no host for its trigger out of turn: P18's duel routing). QUIET for the
                // opponent-discard watchers (Tourach, Dread Cantor): the active side's state counted this discard on its
                // real watcher when it resolved; a projection here must not count it again (g_duel_quiet_entrant shape).
                const QuietDiscardScope quiet;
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
            const QuietDiscardScope quiet;   // the active side counted these on its real watchers (see Discard above)
            // 8 RACK STAGE 2 B3 (MTG_DUEL_OWNER_ART_ALT): Wrench Mind's alternative (`number` 1). The OWNER chooses between
            // one artifact card and N cards (CR 701.8b); its model is the one our side's model of it uses
            // (OpponentDiscard.h OwnerChoiceDiscard: the artifact whenever it holds one -- one card lost instead of N).
            // The artifact is the one its own ranking sheds first when that is an artifact, else the first in hand order.
            if (m.number == 1)
            {
                const auto is_art = [&](int i)
                {
                    const Card& c = p.hand[static_cast<std::size_t>(i)];
                    return !c.m_is_staged && oppdiscard::HandCardIsArtifactFront(c);
                };
                int art = -1;
                const int top = ChooseNonCleanupDiscardIndex(s, me, "the other side's effect");
                if (top >= 0 && top < static_cast<int>(p.hand.size()) && is_art(top)) { art = top; }
                for (int i = 0; art < 0 && i < static_cast<int>(p.hand.size()); ++i) { if (is_art(i)) { art = i; } }
                if (art >= 0)
                {
                    (void)DiscardCardFromHand(s, me, art, nullptr, "discarded an artifact for the other side's effect");
                    return true;
                }
            }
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
        // W3-ZN: The Stone Brain's search of the owner's REAL hidden zones (the owner holds them; the searcher chose
        // the name and how many from each zone, and saw the hand). By number, else one card of the same name (a pool
        // number that went stale); neither: a named gap, never silent.
        case MsgKind::HandExile:
        case MsgKind::LibExile:
        {
            const bool hand = m.kind == MsgKind::HandExile;
            auto pick = [&](auto&& at, std::size_t n) -> int
            {
                for (std::size_t i = 0; i < n; ++i) { if (at(i).m_number == m.number) { return static_cast<int>(i); } }
                for (std::size_t i = 0; i < n; ++i)
                { if (!m.name.empty() && at(i).m_name.str() == m.name) { return static_cast<int>(i); } }
                return -1;
            };
            if (hand)
            {
                const int i = pick([&](std::size_t k) -> const Card& { return p.hand[k]; }, p.hand.size());
                if (i >= 0)
                {
                    s.exile.push_back(p.hand[static_cast<std::size_t>(i)]);
                    p.hand.erase(p.hand.begin() + i);
                    return true;
                }
            }
            else
            {
                const int i = pick([&](std::size_t k) -> const Card& { return p.library.RawAt(k); }, p.library.size());
                if (i >= 0)
                {
                    auto it = p.library.begin() + i;
                    s.exile.push_back(*it);
                    p.library.erase(it);
                    return true;
                }
            }
            if (log) { log->push_back(std::string("unsupported: ZN-") + (hand ? "HAND" : "LIB") + "-EXILE-MISSING #"
                                      + std::to_string(m.number)); }
            Gap(hand ? "zn_hand_exile_missing" : "zn_lib_exile_missing");
            return false;
        }
        case MsgKind::ShuffleDraw:
            // "That player shuffles, then draws a card for each card exiled from their hand this way." The owner's own
            // shuffle (its shuffle watchers fire) and its own draw primitive (a short library loses: CR 704.5b).
            ShuffleNotSearch(s, me);   // XDECK-2: the owner did not search (the other side did)
            TrickDraw(s, me, m.amount);
            return true;
        default:
            return false;
    }
}
}  // namespace duel
