// W3-LDF (control decks, wave 3): the land-destruction forecast fix (DuelChannel.h ForecastRemovalAlt) and the
// opponent graveyard / hand / player-attachment state on the duel wire (DuelChannel.h ZoneView, DuelWire).
#include <doctest/doctest.h>

#include "ai/ForecastTurnPool.h"
#include "ai/GameWorkMeter.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedLdf()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Permanent& PutLdf(GameState& s, const std::string& name, int number, CardType type, int power = 0, int toughness = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(type);
    if (type == CardType::Creature)
    {
        p.card.m_power = power;
        p.card.m_toughness = toughness;
    }
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState FreshLdf()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int FindLdf(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
Card CardLdf(const std::string& name, int number, bool known = false)
{
    Card c;
    if (const CardDefinition* d = CardDatabase::Instance().Lookup(name)) { c = d->card; }
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    c.m_public_known = known;
    return c;
}

std::vector<int> NumsLdf(const std::vector<Card>& z)
{
    std::vector<int> out;
    for (const Card& c : z) { out.push_back(c.m_number); }
    return out;
}

std::vector<int> HiddenLdf(const Player& p)   // hand + library numbers, sorted (the multiset a re-deal must keep)
{
    std::vector<int> out = NumsLdf(p.hand);
    for (std::size_t i = 0; i < p.library.size(); ++i) { out.push_back(p.library.RawAt(i).m_number); }
    std::sort(out.begin(), out.end());
    return out;
}

bool HasLdf(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; });
}

// The owner of the zones: hand Lightning Bolt #5 (publicly known), Forest #6, Mountain #7; library #8 #9 #10; graveyard #11.
GameState OwnerLdf()
{
    GameState o = FreshLdf();
    o.game_seed = 77;
    o.players[0].hand = { CardLdf("Lightning Bolt", 5, true), CardLdf("Forest", 6), CardLdf("Mountain", 7) };
    for (int n = 8; n <= 10; ++n) { o.players[0].library.push_back(CardLdf("Forest", n)); }
    o.players[0].graveyard = { CardLdf("Lightning Bolt", 11) };
    return o;
}

int g_ldf_gaps = 0;
void CountGapLdf(const char*) { ++g_ldf_gaps; }

constexpr int kPL = duel::kProjBase;
}  // namespace

// The forecast burns us 12 with all its lands (its development); the same forecast played without its land #20 burns
// 0. Before LD-F the lookahead read the 12 whatever our line did to the land (ForecastAlt skips lands): destroying it was
// worth nothing. Now a line without the land reads the counterfactual; a line that keeps it reads exactly the forecast.
TEST_CASE("W3-LDF a line that destroyed their land reads the forecast played without it")
{
    EnsureCardsLoadedLdf();
    GameState now = FreshLdf();
    PutLdf(now, "Forest", 20, CardType::Land);
    PutLdf(now, "Mountain", 21, CardType::Land);
    PutLdf(now, "Engine", 9, CardType::Enchantment);
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    auto turn = [&](int burn)
    {
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = burn;
        return ft;
    };
    fc.turns = { turn(12) };
    fc.alt.push_back(duel::ForecastAlt{ duel::kProjBase + 9, { turn(12) } });   // the engine alone: still 12
    fc.start_lands = { duel::kProjBase + 20, duel::kProjBase + 21 };
    std::vector<std::vector<duel::ForecastRemoval>> calls;
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    ra->make = [&](const std::vector<duel::ForecastRemoval>& removed)
    {
        calls.push_back(removed);
        bool forest = false;
        for (const duel::ForecastRemoval& r : removed) { forest = forest || r.num == duel::kProjBase + 20; }
        return std::vector<duel::ForecastTurn>{ turn(forest ? 0 : 12) };
    };
    fc.removal = ra;
    auto line = [&](std::initializer_list<int> destroyed, std::initializer_list<int> bounced)
    {
        GameState a = FreshLdf();
        a.players[0].life = 10;
        duel::Project(a, v);
        auto take = [&](int n, bool to_hand)
        {
            const int i = FindLdf(a, duel::kProjBase + n);
            REQUIRE(i >= 0);
            Card c = a.battlefield[static_cast<std::size_t>(i)].card;
            a.battlefield.erase(a.battlefield.begin() + i);
            if (to_hand) { a.players[1].hand.push_back(c); } else { a.players[1].graveyard.push_back(c); }
        };
        for (int n : destroyed) { take(n, false); }
        for (int n : bounced) { take(n, true); }
        a.turn_number = 3;
        return a;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = &fc;
    {
        GameState a = line({}, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // every land stays: 12 burn kills us at 10
        CHECK(duel::t_lookahead.dev_land_alt_used == 0);
        CHECK(calls.empty());                       // never played: identity for a duel where no land leaves
    }
    {
        GameState a = line({ 9 }, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // the engine alone: ForecastAlt, exactly as before
        CHECK(calls.empty());
    }
    {
        GameState a = line({ 20 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));    // the Forest destroyed: the counterfactual burns 0
        CHECK(a.players[0].life == 10);
        REQUIRE(calls.size() == 1);
        REQUIRE(calls[0].size() == 1);
        CHECK(calls[0][0].num == duel::kProjBase + 20);
        CHECK(calls[0][0].dest == 0);
        CHECK(duel::t_lookahead.dev_land_alt_used == 1);
    }
    {
        GameState a = line({ 20 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(calls.size() == 1);                   // the same set: cached, not played again
        CHECK(ra->made.load() == 1);
    }
    {
        GameState a = line({ 21 }, {});
        CHECK(!duel::LookaheadOpponentCombat(a));   // the other land: its own counterfactual (12 here)
        CHECK(calls.size() == 2);
    }
    {
        GameState a = line({}, { 20 });
        CHECK(duel::LookaheadOpponentCombat(a));    // bounced, not destroyed: a different set (it is in its hand)
        REQUIRE(calls.size() == 3);
        CHECK(calls[2][0].dest == 1);
    }
    {
        GameState a = line({ 20, 9 }, {});
        CHECK(duel::LookaheadOpponentCombat(a));    // a land AND the engine: ONE set holding both (no least-burn pick)
        REQUIRE(calls.size() == 4);
        CHECK(calls[3].size() == 2);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

TEST_CASE("W3-LDF ApplyForecastRemovals puts each removed permanent where the line put it")
{
    EnsureCardsLoadedLdf();
    GameState st = FreshLdf();
    PutLdf(st, "Forest", 20, CardType::Land);
    PutLdf(st, "Mountain", 21, CardType::Land);
    PutLdf(st, "Saproling", 1001, CardType::Creature, 1, 1).is_token = true;
    PutLdf(st, "Engine", 23, CardType::Enchantment);
    PutLdf(st, "Swamp", 24, CardType::Land);
    for (int n = 50; n < 53; ++n)
    {
        Card c;
        c.m_name = "Lib";
        c.RehashName();
        c.m_number = n;
        st.players[0].library.push_back(c);
    }
    std::vector<duel::ForecastRemoval> rm(5);
    rm[0].num = duel::kProjBase + 20;                 // destroyed
    rm[1].num = duel::kProjBase + 21; rm[1].dest = 1; // bounced
    rm[2].num = duel::kProjBase + 1001;               // a token: gone
    rm[3].num = duel::kProjBase + 23; rm[3].dest = 3; rm[3].pos = 1;   // tucked second from the top
    rm[4].num = duel::kProjBase + 24; rm[4].dest = 2; // exiled
    duel::ApplyForecastRemovals(st, rm);
    CHECK(st.battlefield.empty());
    REQUIRE(st.players[0].graveyard.size() == 1);
    CHECK(st.players[0].graveyard[0].m_number == 20);
    REQUIRE(st.players[0].hand.size() == 1);
    CHECK(st.players[0].hand[0].m_number == 21);
    CHECK(bool(st.players[0].hand[0].m_public_known));
    REQUIRE(st.players[0].library.size() == 4);
    CHECK(st.players[0].library.RawAt(1).m_number == 23);
    REQUIRE(st.exile.size() == 1);
    CHECK(st.exile[0].m_number == 24);
}

// The owner side's turn view carries its zones only when the other list reads them (the stamp): no stamp = no zone view
// (identity). With it: the graveyard as projections, the hand as its known cards + a canonical sample of the unseen pool.
TEST_CASE("W3-LDF the zone view: nothing without the stamp, graveyard + known hand + a sample with it")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    {
        duel::PublicView v;
        duel::FillZoneView(o, v);
        CHECK(!v.has_zones);
        CHECK(v.graveyard.empty());
        CHECK(v.hand.empty());
        CHECK(v.unseen.empty());
        CHECK(v.emblems.empty());   // no crossing emblem on this base
    }
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    duel::FillZoneView(o, v);
    REQUIRE(v.has_zones);
    REQUIRE(v.graveyard.size() == 1);
    CHECK(v.graveyard[0].m_number == kPL + 11);
    CHECK(v.hand_n == 3);
    REQUIRE(v.hand.size() == 3);
    CHECK(v.hand[0].m_number == kPL + 5);      // known: kept, first
    CHECK(bool(v.hand[0].m_public_known));
    CHECK(!v.hand[1].m_public_known);
    CHECK(!v.hand[2].m_public_known);
    CHECK(v.unseen.size() == 3);
    std::vector<int> pool = { v.hand[1].m_number, v.hand[2].m_number };
    for (const Card& c : v.unseen) { pool.push_back(c.m_number); }
    std::sort(pool.begin(), pool.end());
    CHECK(pool == std::vector<int>{ kPL + 6, kPL + 7, kPL + 8, kPL + 9, kPL + 10 });   // the unseen pool, exactly
    duel::PublicView again;
    duel::FillZoneView(o, again);
    CHECK(NumsLdf(again.hand) == NumsLdf(v.hand));   // deterministic in the owner's state
    CHECK(NumsLdf(again.unseen) == NumsLdf(v.unseen));
    o.duel_send_zones = duel::kZoneGraveyard;
    duel::PublicView gy;
    duel::FillZoneView(o, gy);
    CHECK(gy.has_zones);
    CHECK(gy.graveyard.size() == 1);
    CHECK(gy.hand.empty());
    CHECK(gy.hand_n == 0);
}

TEST_CASE("W3-LDF the zone view, its messages and the zone-view hand round-trip on the wire")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    v.emblems = { { "draw_life_loss", 1 } };
    const duel::wire::json j = duel::wire::ViewToJson(v);
    const duel::PublicView w = duel::wire::ViewFromJson(duel::wire::json::parse(j.dump()));
    CHECK(w.has_zones);
    CHECK(NumsLdf(w.graveyard) == NumsLdf(v.graveyard));
    CHECK(w.hand_n == v.hand_n);
    CHECK(NumsLdf(w.hand) == NumsLdf(v.hand));
    REQUIRE(!w.hand.empty());
    CHECK(bool(w.hand[0].m_public_known));
    CHECK(NumsLdf(w.unseen) == NumsLdf(v.unseen));
    CHECK(w.emblems == v.emblems);
    CHECK(duel::wire::ViewToJson(w) == j);
    duel::PublicView plain;
    plain.life = 20;
    const duel::wire::json pj = duel::wire::ViewToJson(plain);
    CHECK(!pj.contains("zones"));     // no zone view: the version-1 message, unchanged
    CHECK(!pj.contains("emblems"));

    duel::Given g;
    g.graveyard = { kPL + 11 };
    g.emblems = { { "draw_life_loss", 2 } };
    const duel::Given gr = duel::wire::GivenFromJson(duel::wire::GivenToJson(g));
    CHECK(gr.graveyard == g.graveyard);
    CHECK(gr.emblems == g.emblems);
    CHECK(!duel::wire::GivenToJson(duel::Given{}).contains("graveyard"));

    for (const duel::MsgKind k : { duel::MsgKind::Discard, duel::MsgKind::DiscardOwner, duel::MsgKind::RevealHand,
                                   duel::MsgKind::GraveExile, duel::MsgKind::Emblem })
    {
        duel::Msg m;
        m.kind = k;
        m.number = 7;
        m.amount = 2;
        m.name = k == duel::MsgKind::Emblem ? "draw_life_loss" : "";
        const duel::Msg r = duel::wire::MsgFromJson(duel::wire::MsgToJson(m));
        CHECK(r.kind == k);
        CHECK(r.number == 7);
        CHECK(r.amount == 2);
        CHECK(r.name == m.name);
    }

    // The receiver's zone-view hand rides in the export (seat 1), so a scratch rebuilt from it holds the same sample.
    GameState r = FreshLdf();
    duel::Project(r, v);
    REQUIRE((r.duel_send_zones & duel::kZoneRecvHand) != 0);
    const duel::wire::PublicExport e = duel::wire::ExportOf(r, {}, "x");
    CHECK(e.seat[1].zone_hand_on);
    CHECK(NumsLdf(e.seat[1].zone_hand) == NumsLdf(r.players[1].hand));
    const duel::wire::json ej = duel::wire::ExportToJson(e);
    CHECK(ej.dump().find("zone_hand") != std::string::npos);
    const duel::wire::PublicExport er = duel::wire::ExportFromJson(duel::wire::json::parse(ej.dump()));
    CHECK(er.seat[1].zone_hand_on);
    CHECK(NumsLdf(er.seat[1].zone_hand) == NumsLdf(r.players[1].hand));
    GameState r0 = FreshLdf();
    CHECK(!duel::wire::ExportOf(r0, {}, "x").seat[1].zone_hand_on);
}

// The receiver: Project puts the zone view on players[1] (graveyard, hand, the unseen pool as its library) and marks it;
// the next view without zones takes it all away. The K-sample hook re-deals the hidden part for k > 0 only, keeping
// the known cards and the multiset (never the real hand: the receiver has only the view).
TEST_CASE("W3-LDF Project holds the zone view; the K-sample hook re-deals only its hidden part")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshLdf();
    r.game_seed = 5;
    const duel::Given g = duel::Project(r, v);
    CHECK((r.duel_send_zones & duel::kZoneRecvHand) != 0);
    CHECK(g.graveyard == std::vector<int>{ kPL + 11 });
    CHECK(NumsLdf(r.players[1].graveyard) == std::vector<int>{ kPL + 11 });
    CHECK(NumsLdf(r.players[1].hand) == NumsLdf(v.hand));
    CHECK(r.players[1].library.size() == 3);
    const std::vector<int> hidden = HiddenLdf(r.players[1]);

    GameState k0 = r;
    duel::ResampleOpponentHidden(k0, 0);
    CHECK(NumsLdf(k0.players[1].hand) == NumsLdf(r.players[1].hand));   // sample 0 = the view itself
    GameState off = r;
    off.duel_send_zones = 0;
    duel::ResampleOpponentHidden(off, 3);
    CHECK(NumsLdf(off.players[1].hand) == NumsLdf(r.players[1].hand));  // no zone view: nothing to re-deal
    for (int k = 1; k <= 4; ++k)
    {
        GameState kk = r;
        duel::ResampleOpponentHidden(kk, k);
        REQUIRE(kk.players[1].hand.size() == 3);
        CHECK(kk.players[1].hand[0].m_number == kPL + 5);   // the known card stays in every sample
        CHECK(HiddenLdf(kk.players[1]) == hidden);
    }

    duel::PublicView plain;
    plain.life = 20;
    duel::Project(r, plain);
    CHECK((r.duel_send_zones & duel::kZoneRecvHand) == 0);
    CHECK(r.players[1].hand.empty());
    CHECK(r.players[1].graveyard.empty());
    CHECK(r.players[1].library.empty());
}

// The executor's real-hand scope (a Hymn's resolution in the side's REAL turn): players[1].hand IS the real hand inside
// it; what left is recorded as a Discard op; afterwards the remainder goes back to a sample (unless revealed).
TEST_CASE("W3-LDF RealHandScope resolves on the real hand, records the discard, and hides the rest again")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshLdf();
    duel::Project(r, v);
    std::vector<Card> real = { CardLdf("Lightning Bolt", kPL + 5, true), CardLdf("Forest", kPL + 6), CardLdf("Mountain", kPL + 7) };
    duel::t_opp_real_hand = &real;
    {
        g_duel_life_real = nullptr;   // not the driver's real state (a search copy): inactive, acts on the sample
        const std::vector<int> before = NumsLdf(r.players[1].hand);
        {
            duel::RealHandScope sc(r, false);
            CHECK(!sc.Active());
            CHECK(NumsLdf(r.players[1].hand) == before);
        }
        CHECK(r.duel_zone_ops.empty());
    }
    g_duel_life_real = &r;
    {
        duel::RealHandScope sc(r, false);
        REQUIRE(sc.Active());
        CHECK(NumsLdf(r.players[1].hand) == std::vector<int>{ kPL + 5, kPL + 6, kPL + 7 });
        CHECK(HiddenLdf(r.players[1]) == std::vector<int>{ kPL + 5, kPL + 6, kPL + 7, kPL + 8, kPL + 9, kPL + 10 });
        auto& h = r.players[1].hand;
        const auto it = std::find_if(h.begin(), h.end(), [](const Card& c) { return c.m_number == kPL + 6; });
        REQUIRE(it != h.end());
        r.players[1].graveyard.push_back(*it);   // the effect discards the Forest
        h.erase(it);
    }
    REQUIRE(r.duel_zone_ops.size() == 1);
    CHECK(r.duel_zone_ops[0] == ((1 << 16) | 6));
    CHECK(NumsLdf(real) == std::vector<int>{ kPL + 5, kPL + 7 });
    CHECK(r.players[1].hand.size() == 2);
    CHECK(HasLdf(r.players[1].hand, kPL + 5));
    CHECK(HiddenLdf(r.players[1]) == std::vector<int>{ kPL + 5, kPL + 7, kPL + 8, kPL + 9, kPL + 10 });
    {
        duel::RealHandScope sc(r, /*revealed=*/true);
        REQUIRE(sc.Active());
        for (const Card& c : r.players[1].hand) { CHECK(bool(c.m_public_known)); }
    }
    REQUIRE(r.duel_zone_ops.size() == 2);
    CHECK(r.duel_zone_ops[1] == (3 << 16));
    CHECK(NumsLdf(r.players[1].hand) == std::vector<int>{ kPL + 5, kPL + 7 });   // revealed: the real cards stay, known
    for (const Card& c : real) { CHECK(bool(c.m_public_known)); }
    duel::RecordOwnerDiscard(r, 2);
    REQUIRE(r.duel_zone_ops.size() == 3);
    CHECK(r.duel_zone_ops[2] == ((2 << 16) | 2));
    g_duel_life_real = nullptr;
    duel::t_opp_real_hand = nullptr;
    duel::RecordOwnerDiscard(r, 1);   // not the real state any more: nothing recorded
    CHECK(r.duel_zone_ops.size() == 3);
}

// Diff -> Apply: the receiver's record becomes messages; the owner applies them to its REAL zones with its own primitives.
TEST_CASE("W3-LDF the zone messages: Diff emits them, Apply plays them in the owner's state")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshLdf();
    const duel::Given g = duel::Project(r, v);
    duel::t_zone_gap = &CountGapLdf;
    g_ldf_gaps = 0;
    {
        std::vector<duel::Msg> out;
        std::vector<std::string> notes;
        duel::DiffZones(r, g, out, &notes);
        CHECK(out.empty());   // nothing happened to the zones
        CHECK(notes.empty());
    }
    GameState d = r;
    d.exile.push_back(d.players[1].graveyard[0]);   // a Crypt exiled its graveyard card
    d.players[1].graveyard.clear();
    d.duel_zone_ops = { (1 << 16) | 6, (2 << 16) | 1, 3 << 16 };
    std::vector<duel::Msg> out;
    std::vector<std::string> notes;
    duel::DiffZones(d, g, out, &notes);
    REQUIRE(out.size() == 4);
    CHECK(out[0].kind == duel::MsgKind::GraveExile);
    CHECK(out[0].number == 11);
    CHECK(out[1].kind == duel::MsgKind::Discard);
    CHECK(out[1].number == 6);
    CHECK(out[2].kind == duel::MsgKind::DiscardOwner);
    CHECK(out[2].amount == 1);
    CHECK(out[3].kind == duel::MsgKind::RevealHand);
    CHECK(notes.empty());
    CHECK(g_ldf_gaps == 0);
    {
        GameState other = r;   // the graveyard card went to the receiver's hand: a named gap, never a silent drop
        other.players[0].hand.push_back(other.players[1].graveyard[0]);
        other.players[1].graveyard.clear();
        std::vector<duel::Msg> o2;
        std::vector<std::string> n2;
        duel::DiffZones(other, g, o2, &n2);
        CHECK(o2.empty());
        REQUIRE(n2.size() == 1);
        CHECK(n2[0].find("LDF-GY-OTHER") != std::string::npos);
        CHECK(g_ldf_gaps == 1);
    }

    // The owner applies them (its own state: it is player 0 and the active index is 0 between turns here).
    GameState w = OwnerLdf();
    std::vector<std::string> log;
    CHECK(duel::Apply(w, { out[0], out[1] }, &log));
    CHECK(!HasLdf(w.players[0].hand, 6));
    CHECK(HasLdf(w.players[0].graveyard, 6));     // discarded through the owner's DiscardCardFromHand
    CHECK(!HasLdf(w.players[0].graveyard, 11));
    CHECK(HasLdf(w.exile, 11));
    CHECK(duel::Apply(w, { out[3] }, &log));
    for (const Card& c : w.players[0].hand) { CHECK(bool(c.m_public_known)); }
    const std::size_t before = w.players[0].hand.size();
    CHECK(duel::Apply(w, { out[2] }, &log));
    CHECK(w.players[0].hand.size() == before - 1);   // the owner chose one (its provider's order: LDF-OWNER-DISCARD)
    duel::Msg missing;
    missing.kind = duel::MsgKind::Discard;
    missing.number = 99;
    std::vector<std::string> mlog;
    CHECK(!duel::ApplyZoneMsg(w, missing, &mlog));
    REQUIRE(!mlog.empty());
    CHECK(mlog.back().find("LDF-DISCARD-MISSING") != std::string::npos);
    CHECK(g_ldf_gaps == 2);
    duel::Msg emblem;
    emblem.kind = duel::MsgKind::Emblem;
    emblem.amount = 1;
    emblem.name = "draw_life_loss";
    CHECK(!duel::ApplyZoneMsg(w, emblem, nullptr));   // no crossing emblem on this base (W1-2 adds it)
    duel::t_zone_gap = nullptr;
}

// W3-LDF review: with an E8 library in the same view (a library reader), the zone-view hand is the known cards plus the
// pool cards that library left out, so no hidden card is in both zones.
TEST_CASE("W3-LDF review: Project keeps the hidden multiset exact when the view also carries the E8 library")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    v.has_library = true;   // the E8 determinisation: 3 of the 5 pool cards (library size 3)
    v.library = { CardLdf("Forest", kPL + 6), CardLdf("Forest", kPL + 8), CardLdf("Forest", kPL + 9) };
    GameState r = FreshLdf();
    const duel::Given g = duel::Project(r, v);
    REQUIRE(r.players[1].hand.size() == 3);
    CHECK(r.players[1].hand[0].m_number == kPL + 5);   // the known card
    CHECK(HiddenLdf(r.players[1]) == std::vector<int>{ kPL + 5, kPL + 6, kPL + 7, kPL + 8, kPL + 9, kPL + 10 });
    CHECK(HasLdf(r.players[1].hand, kPL + 7));
    CHECK(HasLdf(r.players[1].hand, kPL + 10));
    CHECK(g.zone_hand.size() == 3);
}

// W3-LDF review: a zone-view hand card that leaves for a public zone with no recorded real-hand op is named (a hand
// effect that resolved on the sample outside RealHandScope reaches nobody); an owner-choice discard op covers it.
TEST_CASE("W3-LDF review: DiffZones names a sample hand card taken outside the real-hand scope")
{
    EnsureCardsLoadedLdf();
    GameState o = OwnerLdf();
    o.duel_send_zones = static_cast<std::uint8_t>(duel::kZoneGraveyard | duel::kZoneHand);
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshLdf();
    const duel::Given g = duel::Project(r, v);
    REQUIRE(r.players[1].hand.size() == 3);
    duel::t_zone_gap = &CountGapLdf;
    g_ldf_gaps = 0;
    GameState d = r;
    const int taken = d.players[1].hand[1].m_number;
    d.players[1].graveyard.push_back(d.players[1].hand[1]);
    d.players[1].hand.erase(d.players[1].hand.begin() + 1);
    {
        std::vector<duel::Msg> out;
        std::vector<std::string> notes;
        duel::DiffZones(d, g, out, &notes);
        CHECK(out.empty());
        REQUIRE(notes.size() == 1);
        CHECK(notes[0].find("LDF-HAND-UNSCOPED #" + std::to_string(taken - kPL)) != std::string::npos);
        CHECK(g_ldf_gaps == 1);
    }
    {
        GameState m = r;   // moved into the library (a re-deal): still hidden, not a departure
        m.players[1].library.push_back(m.players[1].hand[2]);
        m.players[1].hand.erase(m.players[1].hand.begin() + 2);
        std::vector<duel::Msg> out;
        std::vector<std::string> notes;
        duel::DiffZones(m, g, out, &notes);
        CHECK(notes.empty());
    }
    d.duel_zone_ops = { (2 << 16) | 1 };   // Syphon Mind's owner-choice discard resolved on the sample: covered
    {
        std::vector<duel::Msg> out;
        std::vector<std::string> notes;
        duel::DiffZones(d, g, out, &notes);
        REQUIRE(out.size() == 1);
        CHECK(out[0].kind == duel::MsgKind::DiscardOwner);
        CHECK(notes.empty());
    }
    duel::t_zone_gap = nullptr;
}


// ==== FCOST (logs/duel/forecast-cost.md; logs/duel/fcost-impl.md): the forecast-cost folds and re-prices ====
namespace
{
// A per-job lever override for the scope of one block (heurarm::t_arm is this thread's job arm).
struct ArmScopeFc
{
    heurarm::Slot slot;
    std::int8_t saved;
    ArmScopeFc(heurarm::Slot s, int v) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = static_cast<std::int8_t>(v); }
    ~ArmScopeFc() { heurarm::t_arm[slot] = saved; }
};

// What a lookahead turn left on our state: alive, our life, the battlefield's numbers (sorted).
struct OutcomeFc
{
    bool alive = false;
    int life = 0;
    std::vector<int> bf;
    bool operator==(const OutcomeFc& o) const { return alive == o.alive && life == o.life && bf == o.bf; }
};
OutcomeFc RunHookFc(GameState a)
{
    OutcomeFc o;
    o.alive = duel::LookaheadOpponentCombat(a);
    o.life = a.players[0].life;
    for (const Permanent& p : a.battlefield) { o.bf.push_back(p.card.m_number); }
    std::sort(o.bf.begin(), o.bf.end());
    return o;
}

// The opponent's board now: Forest #20, and the noncreature permanents `engines`; the forecast's `turns` rounds.
struct FcFixture
{
    duel::PublicView v;
    duel::Forecast fc;
    std::map<int, int> alt_calls;   // engine number -> games played
    int removal_calls = 0;
};
duel::ForecastTurn TurnFc(const duel::PublicView& end, int burn)
{
    duel::ForecastTurn ft;
    ft.end = end;
    ft.burn = burn;
    return ft;
}
// `alt_end(n)`: the end board of engine n's counterfactual (its burn in `alt_burn`), 3 rounds, metered at 4000 units.
std::unique_ptr<FcFixture> MakeFcFixture(const std::vector<int>& engines, const std::map<int, int>& alt_burn,
                                         const std::map<int, int>& alt_body, int horizon)
{
    auto f = std::make_unique<FcFixture>();
    GameState now = FreshLdf();
    PutLdf(now, "Forest", 20, CardType::Land);
    for (int n : engines) { PutLdf(now, "Engine", n, CardType::Enchantment); }
    f->v = duel::Snapshot(now);
    f->fc.base_turn = 3;
    f->fc.horizon = horizon;
    for (const duel::PubPerm& pp : f->v.perms) { f->fc.start.push_back(pp.perm.card.m_number); }
    f->fc.turns = { TurnFc(f->v, 0), TurnFc(f->v, 0), TurnFc(f->v, 0) };
    FcFixture* const fx = f.get();
    for (int n : engines)
    {
        GameState g = now;   // the counterfactual's board: without n, with its own new body (if any)
        g.battlefield.erase(g.battlefield.begin() + FindLdf(g, n));
        auto body = alt_body.find(n);
        if (body != alt_body.end()) { PutLdf(g, "Bear", body->second, CardType::Creature, 2, 2); }
        const duel::PublicView end = duel::Snapshot(g);
        auto b = alt_burn.find(n);
        const int burn = b != alt_burn.end() ? b->second : 0;
        f->fc.alt.push_back(duel::ForecastAlt::MakeLazyMetered(kPL + n, [fx, n, end, burn](long long* units)
        {
            ++fx->alt_calls[n];
            if (units != nullptr) { *units = 4000; }
            return std::vector<duel::ForecastTurn>{ TurnFc(end, burn), TurnFc(end, 0), TurnFc(end, 0) };
        }));
    }
    f->fc.start_lands = { kPL + 20 };
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    ra->make_u = [fx](const std::vector<duel::ForecastRemoval>&, long long* units)
    {
        ++fx->removal_calls;
        if (units != nullptr) { *units = 7000; }
        return std::vector<duel::ForecastTurn>{ TurnFc(fx->v, 0), TurnFc(fx->v, 0), TurnFc(fx->v, 0) };
    };
    f->fc.removal = ra;
    return f;
}
// Our state at the opponent's notional turn k of the forecast, with `gone` of its permanents destroyed by our line.
GameState LineFc(const duel::PublicView& v, const std::vector<int>& gone, int k)
{
    GameState a = FreshLdf();
    a.players[0].life = 10;
    duel::Project(a, v);
    for (int n : gone)
    {
        const int i = FindLdf(a, kPL + n);
        REQUIRE(i >= 0);
        a.players[1].graveyard.push_back(a.battlefield[static_cast<std::size_t>(i)].card);
        a.battlefield.erase(a.battlefield.begin() + i);
    }
    a.turn_number = 3 + k - 1;   // the forecast was made for our turn 3: its turn k follows our turn 3 + k - 1
    return a;
}
void LookaheadFc(const duel::Forecast* fc)
{
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.forecast = fc;
}
}  // namespace

// FCOST S1: a lookahead turn past the forecast's horizon reads no forecast turn whatever source it selects, so it no
// longer selects one: a line that removed a permanent (or a land) at notional turn 4 plays no counterfactual game. The
// outcome of every turn, inside the horizon and beyond it, is the one the full selection gives (MTG_FCAST_SOUND_FOLDS=0).
TEST_CASE("FCOST S1: no counterfactual is selected or played beyond the forecast horizon; outcomes unchanged")
{
    EnsureCardsLoadedLdf();
    for (const int k : { 4, 6, 2, 1 })
    {
        for (const bool land : { false, true })
        {
            CAPTURE(k);
            CAPTURE(land);
            // Two identical fixtures: one played with the folds (default), one with the full selection.
            auto on = MakeFcFixture({ 9 }, {}, {}, /*horizon=*/3);
            auto off = MakeFcFixture({ 9 }, {}, {}, /*horizon=*/3);
            const std::vector<int> gone{ land ? 20 : 9 };
            LookaheadFc(&on->fc);
            const OutcomeFc o_on = RunHookFc(LineFc(on->v, gone, k));
            const long long alt_used_on = duel::t_lookahead.dev_alt_used;
            OutcomeFc o_off;
            {
                ArmScopeFc arm(heurarm::FCAST_SOUND_FOLDS, 0);
                LookaheadFc(&off->fc);
                o_off = RunHookFc(LineFc(off->v, gone, k));
            }
            CHECK(o_on == o_off);   // the selection's result is unchanged
            const int played_on = land ? on->removal_calls : on->alt_calls[9];
            const int played_off = land ? off->removal_calls : off->alt_calls[9];
            CHECK(played_off == 1);   // the full selection plays the counterfactual on its first touch, at any k
            if (k > 3)
            {
                CHECK(played_on == 0);      // beyond the horizon: never played
                CHECK(alt_used_on == 0);    // ...and not counted as read
            }
            else
            {
                CHECK(played_on == 1);      // inside it: played and read exactly as before
                CHECK(alt_used_on == 1);
            }
        }
    }
    // A hand-built forecast (horizon unknown, -1) selects at every k, as before the fold.
    {
        auto u = MakeFcFixture({ 9 }, {}, {}, /*horizon=*/-1);
        LookaheadFc(&u->fc);
        (void)RunHookFc(LineFc(u->v, { 9 }, 5));
        CHECK(u->alt_calls[9] == 1);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

// FCOST S2: the least-burning scan picks the strictly least-burning missing alternative (board order on ties); a burn
// sum of 0 cannot be beaten, so it stops there. Engines #9 (burns 5), #10 (0, develops Bear #30), #11 (0, develops Bear
// #31) all removed: both scans select #10 (its Bear develops, #11's does not), and the fold never plays #11's game.
TEST_CASE("FCOST S2: the least-burning alternative scan stops at the first burn 0 with the same selection")
{
    EnsureCardsLoadedLdf();
    const std::map<int, int> burn{ { 9, 5 }, { 10, 0 }, { 11, 0 } };
    const std::map<int, int> body{ { 10, 30 }, { 11, 31 } };
    auto on = MakeFcFixture({ 9, 10, 11 }, burn, body, 3);
    auto off = MakeFcFixture({ 9, 10, 11 }, burn, body, 3);
    LookaheadFc(&on->fc);
    const OutcomeFc o_on = RunHookFc(LineFc(on->v, { 9, 10, 11 }, 1));
    OutcomeFc o_off;
    {
        ArmScopeFc arm(heurarm::FCAST_SOUND_FOLDS, 0);
        LookaheadFc(&off->fc);
        o_off = RunHookFc(LineFc(off->v, { 9, 10, 11 }, 1));
    }
    CHECK(o_on == o_off);
    CHECK(o_on.alive);
    CHECK(o_on.life == 10);   // #10's counterfactual burns nothing (not #9's 5)
    CHECK(std::find(o_on.bf.begin(), o_on.bf.end(), kPL + 30) != o_on.bf.end());   // #10's game was the one read
    CHECK(std::find(o_on.bf.begin(), o_on.bf.end(), kPL + 31) == o_on.bf.end());
    CHECK(off->alt_calls[9] == 1);
    CHECK(off->alt_calls[10] == 1);
    CHECK(off->alt_calls[11] == 1);   // the full scan played #11 and never read it
    CHECK(on->alt_calls[9] == 1);
    CHECK(on->alt_calls[10] == 1);
    CHECK(on->alt_calls[11] == 0);    // the fold stopped at #10's burn 0
    // Burn 0 first in board order: nothing after it is played.
    auto first = MakeFcFixture({ 10, 9, 11 }, burn, body, 3);
    LookaheadFc(&first->fc);
    (void)RunHookFc(LineFc(first->v, { 9, 10, 11 }, 1));
    CHECK(first->alt_calls[10] == 1);
    CHECK(first->alt_calls[9] == 0);
    CHECK(first->alt_calls[11] == 0);
    duel::t_lookahead = duel::LookaheadCfg{};
}

// FCOST R1 (MTG_FCAST_CF_CHARGE): the charge is once per decision and game, and INERT with no finite decision budget --
// TurnSolver::DecisionBudget() is null at an unlimited budget, as it is here with no decision frame open -- so with the
// lever on, every line reads exactly what it reads with the lever off. The metered makers carry their game units.
TEST_CASE("FCOST R1: a counterfactual's charge is once per decision and inert without a finite budget")
{
    EnsureCardsLoadedLdf();
    // The core, with a budget given.
    int a = 0, b = 0;
    CHECK(duel::ChargeForecastCfTo(nullptr, 1, &a, 5000) == 0);   // unlimited: nothing
    SearchBudget budget(1000000);
    CHECK(duel::ChargeForecastCfTo(&budget, 7, &a, 5000) == 5000);
    const long long used1 = budget.Used();
    CHECK(used1 > 0);
    CHECK(duel::ChargeForecastCfTo(&budget, 7, &a, 5000) == 0);   // the same game, same decision: paid already
    CHECK(budget.Used() == used1);
    CHECK(duel::ChargeForecastCfTo(&budget, 7, &b, 3000) == 3000);
    CHECK(duel::ChargeForecastCfTo(&budget, 8, &a, 5000) == 5000);   // the next decision pays again
    CHECK(duel::ChargeForecastCfTo(&budget, 8, nullptr, 5000) == 0); // an unmetered / eager alternative
    CHECK(duel::ChargeForecastCfTo(&budget, 8, &b, 0) == 0);
    // The public entry: off by default; on, still inert with no finite decision budget.
    CHECK_FALSE(duel::FcastCfChargeOn());
    CHECK(duel::ChargeForecastCf(&a, 5000) == 0);
    {
        ArmScopeFc arm(heurarm::FCAST_CF_CHARGE, 1);
        CHECK(duel::FcastCfChargeOn());
        CHECK(duel::ChargeForecastCf(&a, 5000) == 0);
        // The hook with the lever on reads exactly what it reads with it off (removal alternative and land set).
        for (const int gone : { 9, 20 })
        {
            CAPTURE(gone);
            auto on = MakeFcFixture({ 9 }, { { 9, 4 } }, {}, 3);
            LookaheadFc(&on->fc);
            const OutcomeFc o_on = RunHookFc(LineFc(on->v, { gone }, 1));
            auto off = MakeFcFixture({ 9 }, { { 9, 4 } }, {}, 3);
            OutcomeFc o_off;
            {
                ArmScopeFc arm0(heurarm::FCAST_CF_CHARGE, 0);
                LookaheadFc(&off->fc);
                o_off = RunHookFc(LineFc(off->v, { gone }, 1));
            }
            CHECK(o_on == o_off);
            if (gone == 9)
            {
                CHECK(o_on.life == 6);                   // the counterfactual's burn 4 was read
                CHECK(on->fc.alt[0].Units() == 4000);    // ...and its game's units travelled with it
                CHECK(on->fc.alt[0].GameId() != nullptr);
            }
            else { CHECK(on->removal_calls == 1); }
        }
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

// FCOST R2 (MTG_FCAST_TURN_POOL; ai/ForecastTurnPool.h): inside an armed forecast turn a decision's budget is capped at
// what the turn's pool has left (never below 1 unit); unarmed, or for an unlimited budget, the limit is unchanged -- so at
// an unlimited budget the pool can never make a line unfindable.
TEST_CASE("FCOST R2: the forecast-turn pool caps a finite decision budget and leaves an unlimited one alone")
{
    const long long used0 = gamework::t_used;   // this thread's game meter, restored at the end
    CHECK(fcastpool::CapUnits(18000) == 18000);   // unarmed: unchanged
    CHECK(fcastpool::CapUnits(0) == 0);           // unlimited: unchanged
    {
        const fcastpool::TurnScope pool(54000);
        CHECK(fcastpool::CapUnits(18000) == 18000);   // the turn's first decision: its full budget
        CHECK(fcastpool::CapUnits(0) == 0);           // an unlimited budget is never capped
        gamework::Add(40000);                          // the turn's decisions so far spent 40000
        CHECK(fcastpool::CapUnits(18000) == 14000);
        gamework::Add(20000);                          // overspent (a pass may overrun its own budget)
        CHECK(fcastpool::CapUnits(18000) == 1);        // a spent pool is 1 unit, never 0 (which would mean unlimited)
        CHECK_FALSE(SearchBudget(fcastpool::CapUnits(18000)).Unlimited());
        {
            const fcastpool::TurnScope next(54000);    // the next turn: a fresh pool
            CHECK(fcastpool::CapUnits(18000) == 18000);
        }
        CHECK(fcastpool::CapUnits(18000) == 1);        // restored on exit
    }
    {
        const fcastpool::TurnScope unarmed(0);         // the lever off, or an unlimited model budget: pool_units 0
        gamework::Add(100000);
        CHECK(fcastpool::CapUnits(18000) == 18000);
    }
    CHECK(fcastpool::CapUnits(18000) == 18000);
    gamework::t_used = used0;
}

// logs/duel/s8fix-vote.md item d (MTG_DUEL_FC_MANA_CF, DEFAULT ON): a line in which one of the forecast side's starting
// MANA CREATURES is gone (it chump-blocked our attack, our removal hit it) reads the removal counterfactual, as a line
// that removed one of its lands does -- the forecast replayed without what the line removed, not the development that
// creature's mana paid for (S8__Stompy__Merfolk__02 seq 45: two chump-blocking elves, then the forecast's Craterhoof).
TEST_CASE("W3-LDF a line that killed their mana creature reads the forecast played without it")
{
    EnsureCardsLoadedLdf();
    GameState now = FreshLdf();
    PutLdf(now, "Forest", 20, CardType::Land);
    PutLdf(now, "Llanowar Elves", 30, CardType::Creature, 1, 1);
    PutLdf(now, "Grizzly Bears", 31, CardType::Creature, 2, 2);
    const duel::PublicView v = duel::Snapshot(now);
    duel::Forecast fc;
    fc.base_turn = 3;
    for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
    fc.start_lands = { kPL + 20 };
    fc.start_mana = { kPL + 30 };   // MakeForecast records only CardTemplate::ManaDork creatures here
    duel::ForecastTurn ft;
    ft.end = v;
    ft.burn = 12;
    fc.turns = { ft };
    std::vector<std::vector<duel::ForecastRemoval>> calls;
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    ra->make = [&](const std::vector<duel::ForecastRemoval>& removed)
    {
        calls.push_back(removed);
        duel::ForecastTurn t = ft;
        t.burn = 0;
        return std::vector<duel::ForecastTurn>{ t };
    };
    fc.removal = ra;
    auto line = [&](std::initializer_list<int> died)
    {
        GameState a = FreshLdf();
        duel::Project(a, v);
        for (int n : died)
        {
            const int i = FindLdf(a, kPL + n);
            REQUIRE(i >= 0);
            a.players[1].graveyard.push_back(a.battlefield[static_cast<std::size_t>(i)].card);
            a.battlefield.erase(a.battlefield.begin() + i);
        }
        return a;
    };
    {
        GameState a = line({});
        CHECK(duel::RemovalCounterfactual(a, fc, nullptr, nullptr) == nullptr);   // nothing removed: the forecast
    }
    {
        GameState a = line({ 31 });
        CHECK(duel::RemovalCounterfactual(a, fc, nullptr, nullptr) == nullptr);   // a creature with no mana ability:
        CHECK(calls.empty());                                                       // as before (its attack leaves with it)
    }
    {
        GameState a = line({ 30 });
        std::vector<int> nums;
        const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, fc, &nums, nullptr);
        REQUIRE(got != nullptr);
        CHECK(got->front().burn == 0);
        REQUIRE(calls.size() == 1);
        REQUIRE(calls[0].size() == 1);
        CHECK(calls[0][0].num == kPL + 30);
        CHECK(calls[0][0].dest == 0);   // it died: the graveyard
        CHECK(nums == std::vector<int>{ kPL + 30 });
    }
    {
        // Without the list (MTG_DUEL_FC_MANA_CF=0 records none): the line reads the forecast as before.
        fc.start_mana.clear();
        GameState a = line({ 30 });
        CHECK(duel::RemovalCounterfactual(a, fc, nullptr, nullptr) == nullptr);
    }
}

// logs/duel/s9slow-cyc.md item 1 (MTG_DUEL_CF_ZONE_FOLD, DEFAULT ON; ForecastRemovalAlt::zone_blind): when the forecast
// side's model cannot tell its graveyard from exile, a line that EXILED a land (Ulamog, the Ceaseless Hunger's cast
// trigger) and one that DESTROYED it (Ulamog, the Infinite Gyre's, Emrakul's annihilator) read ONE counterfactual game:
// S9__Cyclone__EE__01 played those two games for Enchanted Evening's only land, with identical turns and units. A bounce
// keeps its own game; without the premise (zone_blind false) the exile keeps its own game too.
TEST_CASE("S9SLOW-CYC zone fold: an exiled and a destroyed land read one counterfactual game when the side is zone-blind")
{
    EnsureCardsLoadedLdf();
    std::vector<duel::ForecastRemoval> all(8);
    for (int d = 0; d < 8; ++d) { all[static_cast<std::size_t>(d)].num = kPL + 40 + d; all[static_cast<std::size_t>(d)].dest = static_cast<std::uint8_t>(d); }
    duel::FoldRemovalZones(all);
    const int want[8] = { 0, 1, 0, 3, 4, 4, 6, 7 };   // exile -> graveyard, hidden exile -> discard; the rest unchanged
    for (int d = 0; d < 8; ++d) { CHECK(static_cast<int>(all[static_cast<std::size_t>(d)].dest) == want[d]); }
    {
        GameState st = FreshLdf();
        st.deck_gy_readers = 0;
        st.duel_send_zones = 0;
        st.deck_has_gy_shuffle = st.deck_has_dredge = st.deck_has_self_gy_cast = st.deck_has_madness = false;
        st.deck_has_upkeep_reanimate = st.deck_has_endstep_reanimate = st.deck_has_attack_reanimate = false;
        st.deck_has_gy_land_play = false;
        CHECK(duel::ForecastZoneBlind(st));
        st.deck_has_gy_shuffle = true;                  // Emrakul / Ulamog IG: a graveyard land shuffles back in
        CHECK(!duel::ForecastZoneBlind(st));
        st.deck_has_gy_shuffle = false;
        st.duel_send_zones = duel::kZoneGraveyard;     // the other side's list reads this side's graveyard
        CHECK(!duel::ForecastZoneBlind(st));
        st.duel_send_zones = 0;
        st.deck_gy_readers = GyR_RetraceNames;          // the side's own deck reads it
        CHECK(!duel::ForecastZoneBlind(st));
        st.deck_gy_readers = 0xFFFFFFFFu;               // unstamped: fail closed
        CHECK(!duel::ForecastZoneBlind(st));
    }
    if (!duel::CfZoneFoldOn()) { return; }   // MTG_DUEL_CF_ZONE_FOLD=0 in the environment: the fold is off by request
    GameState now = FreshLdf();
    PutLdf(now, "Forest", 20, CardType::Land);
    const duel::PublicView v = duel::Snapshot(now);
    for (const bool blind : { true, false })
    {
        duel::Forecast fc;
        fc.base_turn = 3;
        for (const duel::PubPerm& pp : v.perms) { fc.start.push_back(pp.perm.card.m_number); }
        fc.start_lands = { kPL + 20 };
        duel::ForecastTurn ft;
        ft.end = v;
        ft.burn = 12;
        fc.turns = { ft };
        std::vector<std::vector<duel::ForecastRemoval>> calls;
        auto ra = std::make_shared<duel::ForecastRemovalAlt>();
        ra->zone_blind = blind;
        ra->make = [&](const std::vector<duel::ForecastRemoval>& removed)
        {
            calls.push_back(removed);
            duel::ForecastTurn t = ft;
            t.burn = 0;
            return std::vector<duel::ForecastTurn>{ t };
        };
        fc.removal = ra;
        auto line = [&](int zone)   // 0 graveyard, 1 hand, 2 exile
        {
            GameState a = FreshLdf();
            duel::Project(a, v);
            const int i = FindLdf(a, kPL + 20);
            REQUIRE(i >= 0);
            const Card c = a.battlefield[static_cast<std::size_t>(i)].card;
            a.battlefield.erase(a.battlefield.begin() + i);
            if (zone == 0) { a.players[1].graveyard.push_back(c); }
            else if (zone == 1) { a.players[1].hand.push_back(c); }
            else { a.exile.push_back(c); }
            return a;
        };
        {
            GameState a = line(2);   // exiled first: the game played is still the graveyard one under the fold
            REQUIRE(duel::RemovalCounterfactual(a, fc, nullptr, nullptr) != nullptr);
            REQUIRE(calls.size() == 1);
            REQUIRE(calls[0].size() == 1);
            CHECK(static_cast<int>(calls[0][0].dest) == (blind ? 0 : 2));
        }
        {
            GameState a = line(0);   // destroyed: the same game when blind, its own game otherwise
            duel::CfRead r0;
            REQUIRE(duel::RemovalCounterfactual(a, fc, nullptr, &r0) != nullptr);
            CHECK(calls.size() == (blind ? 1u : 2u));
            CHECK(ra->made.load() == (blind ? 1 : 2));
        }
        {
            GameState a = line(1);   // bounced: never folded
            REQUIRE(duel::RemovalCounterfactual(a, fc, nullptr, nullptr) != nullptr);
            CHECK(calls.size() == (blind ? 2u : 3u));
            CHECK(static_cast<int>(calls.back()[0].dest) == 1);
        }
    }
}

// logs/duel/s9slow-cyc.md item 2 (MTG_FCAST_CPU_PRICE, DEFAULT OFF; heurarm FCAST_CPU_PRICE): a charged forecast game costs
// the reading decision its units x MTG_FCAST_CPU_PRICE_MULT (default 16) with the lever on, its units with it off; the
// R1 public entry stays inert with no finite decision budget whatever the price (a re-price, never a gate).
TEST_CASE("S9SLOW-CYC forecast CPU price: units x the multiplier when on, unchanged when off, inert when unlimited")
{
    EnsureCardsLoadedLdf();
    {
        ArmScopeFc arm(heurarm::FCAST_CPU_PRICE, 0);
        CHECK_FALSE(duel::FcastCpuPriceOn());
        CHECK(duel::FcastPriceUnits(5000) == 5000);
        CHECK(duel::FcastPriceUnits(0) == 0);
    }
    {
        ArmScopeFc arm(heurarm::FCAST_CPU_PRICE, 1);
        CHECK(duel::FcastCpuPriceOn());
        const long long p = duel::FcastPriceUnits(5000);
        CHECK(p >= 5000);
        CHECK(p % 5000 == 0);   // a constant multiple (16 unless MTG_FCAST_CPU_PRICE_MULT says otherwise)
        CHECK(duel::FcastPriceUnits(0) == 0);
        CHECK(duel::FcastPriceUnits(-3) == -3);
        ArmScopeFc arm_r1(heurarm::FCAST_CF_CHARGE, 1);
        int a = 0;
        CHECK(duel::ChargeForecastCf(&a, 5000) == 0);   // no decision frame open: unlimited, nothing charged
    }
}
