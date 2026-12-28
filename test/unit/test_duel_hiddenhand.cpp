// DUEL HIDDEN HAND (logs/duel/duel-hiddenhand.md): targeted discard in the duel. The opponent's hand in a duel side's
// state (H1), aligned to the forecast's own deal (H2), the hand counterfactual (H3), the pick-free K root key and the
// whiff cast (H4), the real resolution's searched pick on the revealed real hand (H5), and the owner-choice record (H6).
#include <doctest/doctest.h>

#include "ai/NcK.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedHh()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardHh(const std::string& name, int number, bool known = false)
{
    Card c;
    if (const CardDefinition* d = CardDatabase::Instance().Lookup(name)) { c = d->card; }
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    c.m_public_known = known;
    return c;
}
GameState FreshHh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}
std::vector<int> NumsHh(const std::vector<Card>& z)
{
    std::vector<int> out;
    for (const Card& c : z) { out.push_back(c.m_number); }
    std::sort(out.begin(), out.end());
    return out;
}
std::vector<int> HiddenHh(const Player& p)
{
    std::vector<int> out = NumsHh(p.hand);
    for (std::size_t i = 0; i < p.library.size(); ++i) { out.push_back(p.library.RawAt(i).m_number); }
    std::sort(out.begin(), out.end());
    return out;
}
constexpr int kPH = duel::kProjBase;

// The owner Y: hand Counterspell #5, Lightning Bolt #6, Forest #7; library Mountain #8, Llanowar Elves #9, Forest #10.
GameState OwnerHh(bool lands_only = false)
{
    GameState o = FreshHh();
    o.game_seed = 55;
    if (lands_only) { o.players[0].hand = { CardHh("Forest", 5), CardHh("Mountain", 6) }; }
    else { o.players[0].hand = { CardHh("Counterspell", 5), CardHh("Lightning Bolt", 6), CardHh("Forest", 7) }; }
    o.players[0].library.push_back(CardHh("Mountain", 8));
    o.players[0].library.push_back(CardHh("Llanowar Elves", 9));
    o.players[0].library.push_back(CardHh("Forest", 10));
    return o;
}
// Our state X holding the zone view of Y's hand (Y's list is armed by OUR Thoughtseize).
GameState ReceiverHh(const GameState& o_in)
{
    GameState o = o_in;
    duel::ArmCrossSide(o, { CardHh("Thoughtseize", 1) });
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshHh();
    (void)duel::Project(r, v);
    return r;
}
Action CastHh(GameState& s, const std::string& name, int number)
{
    s.players[0].hand.push_back(CardHh(name, number));
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.def = CardDatabase::Instance().Lookup(name);
    a.card_name = name;
    a.hand_index = static_cast<int>(s.players[0].hand.size()) - 1;
    a.eval = 100;
    return a;
}

struct FakeChooser final : BlindOutcomeChooser
{
    int calls = 0, n_seen = 0, answer = 0;
    std::vector<std::string> trial_hands;   // the opponent hand each option leaves (names, for the check)
    int Choose(const GameState& state, int n, const std::function<void(int, GameState&)>& apply,
               const std::function<void(GameState&)>&, const char*) override
    {
        ++calls;
        n_seen = n;
        for (int i = 0; i < n; ++i)
        {
            GameState c = state;
            apply(i, c);
            std::string h;
            for (const Card& x : c.players[1].hand) { h += x.m_name.str() + ";"; }
            trial_hands.push_back(h);
        }
        return answer;
    }
};
}  // namespace

TEST_CASE("duel hidden hand H1: P20 cards read the opponent's hand; the zone view gives the state its count")
{
    EnsureCardsLoadedHh();
    for (const char* n : { "Thoughtseize", "Hymn to Tourach", "Syphon Mind" })
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        REQUIRE(d != nullptr);
        CHECK((duel::ZoneReadsOf(*d) & duel::kZoneHand) != 0);
    }
    CHECK((duel::ZoneReadsOf(*CardDatabase::Instance().Lookup("Lightning Bolt")) & duel::kZoneHand) == 0);
    // The gap this closes: a duel side's state with no zone view holds no opponent hand, so Thoughtseize gets no
    // variant at all (the empty-hand no-op fold).
    GameState bare = FreshHh();
    Action ts = CastHh(bare, "Thoughtseize", 40);
    std::vector<Action> out;
    oppdiscard::ExpandTargetedDiscardCast(bare, ts, false, false, out);
    CHECK(out.empty());
    // With the view: three cards (their count is exact), and the search branches over the eligible names.
    GameState r = ReceiverHh(OwnerHh());
    REQUIRE((r.duel_send_zones & duel::kZoneRecvHand) != 0);
    CHECK(r.players[1].hand.size() == 3);
    Action ts2 = CastHh(r, "Thoughtseize", 40);
    oppdiscard::ExpandTargetedDiscardCast(r, ts2, false, false, out);
    int nonland = 0;
    for (const Card& c : r.players[1].hand) { if (!opponentdeck::HandCardIsLandFront(c)) { ++nonland; } }
    if (nonland == 0) { CHECK(out.size() == 1); }   // the sample dealt only lands: the whiff cast (H4)
    else
    {
        CHECK(static_cast<int>(out.size()) >= 1);
        for (const Action& a : out) { CHECK(a.player_target == 1); CHECK(oppdiscard::IsPickPin(a.tutor_target.str())); }
    }
}

TEST_CASE("duel hidden hand H4: a sample with nothing eligible still offers the unpinned whiff; goldfish never does")
{
    EnsureCardsLoadedHh();
    GameState r = ReceiverHh(OwnerHh(/*lands_only=*/true));
    // Force the sampled hand to two lands (the hidden pool has an Elves: a sample may deal it).
    r.players[1].hand = { CardHh("Forest", kPH + 5), CardHh("Mountain", kPH + 6) };
    Action ts = CastHh(r, "Thoughtseize", 40);
    std::vector<Action> out;
    oppdiscard::ExpandTargetedDiscardCast(r, ts, false, false, out);
    REQUIRE(out.size() == 1);
    CHECK(out[0].player_target == 1);
    CHECK(out[0].tutor_target.empty());
    // A count of 0 is public: the sound no-op fold stays.
    r.players[1].hand.clear();
    out.clear();
    oppdiscard::ExpandTargetedDiscardCast(r, ts, false, false, out);
    CHECK(out.empty());
    // Goldfish (no zone-view stamp): a lands-only hand is the no-op fold, as before.
    GameState g;
    g.players[1].hand = { CardHh("Forest", 5) };
    Action tg = CastHh(g, "Thoughtseize", 40);
    out.clear();
    oppdiscard::ExpandTargetedDiscardCast(g, tg, false, false, out);
    CHECK(out.empty());
}

TEST_CASE("duel hidden hand H4: the K root key holds no pick at the opponent, keeps it at ourselves")
{
    EnsureCardsLoadedHh();
    auto plan = [](const std::string& pin, int pt)
    {
        TurnSolver::Plan p;
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = "Thoughtseize";
        a.def = CardDatabase::Instance().Lookup("Thoughtseize");
        a.player_target = static_cast<std::int8_t>(pt);
        a.tutor_target = pin;
        p.actions.push_back(a);
        return p;
    };
    const std::string k1 = nck::RootKey(plan(oppdiscard::PickPin("Counterspell"), 1));
    const std::string k2 = nck::RootKey(plan(oppdiscard::PickPin("Lightning Bolt"), 1));
    const std::string kw = nck::RootKey(plan("", 1));
    CHECK(k1 == k2);
    CHECK(k1.find("Counterspell") == std::string::npos);
    CHECK(kw == k1);   // the whiff (a sample with nothing eligible) is the same root decision
    CHECK(nck::RootKey(plan(oppdiscard::PickPin("Counterspell"), 0)) != nck::RootKey(plan(oppdiscard::PickPin("Lightning Bolt"), 0)));
}

TEST_CASE("duel hidden hand H2: the receiver's hand is the forecast's dealt hand, the hidden multiset kept")
{
    EnsureCardsLoadedHh();
    GameState r = ReceiverHh(OwnerHh());
    const std::vector<int> hidden0 = HiddenHh(r.players[1]);
    duel::Forecast fc;
    fc.det_hand_on = true;
    fc.det_hand = { CardHh("Llanowar Elves", 9), CardHh("Forest", 10), CardHh("Counterspell", 5) };
    REQUIRE(duel::AlignOpponentHandToForecast(r, &fc));
    CHECK(NumsHh(r.players[1].hand) == std::vector<int>{ kPH + 5, kPH + 9, kPH + 10 });
    CHECK(HiddenHh(r.players[1]) == hidden0);
    // A dealt card the receiver's pool does not hold, or a size mismatch: all or nothing, unchanged.
    GameState before = r;
    fc.det_hand = { CardHh("Thoughtseize", 77), CardHh("Forest", 10), CardHh("Counterspell", 5) };
    CHECK(!duel::AlignOpponentHandToForecast(r, &fc));
    CHECK(NumsHh(r.players[1].hand) == NumsHh(before.players[1].hand));
    fc.det_hand = { CardHh("Forest", 10) };
    CHECK(!duel::AlignOpponentHandToForecast(r, &fc));
    // No recorded hand / no zone view: nothing.
    duel::Forecast none;
    CHECK(!duel::AlignOpponentHandToForecast(r, &none));
    GameState g = FreshHh();
    fc.det_hand = { CardHh("Forest", 10) };
    CHECK(!duel::AlignOpponentHandToForecast(g, &fc));
}

TEST_CASE("duel hidden hand H3: a discard reads the forecast replayed with the hand edited; no edit, no replay")
{
    EnsureCardsLoadedHh();
    GameState r = ReceiverHh(OwnerHh());
    duel::Forecast fc;
    fc.base_turn = 3;
    fc.det_hand_on = true;
    fc.det_hand = { CardHh("Counterspell", 5), CardHh("Lightning Bolt", 6), CardHh("Forest", 7) };
    fc.det_hidden = { kPH + 5, kPH + 6, kPH + 7, kPH + 8, kPH + 9, kPH + 10 };
    REQUIRE(duel::AlignOpponentHandToForecast(r, &fc));
    std::vector<std::vector<duel::ForecastRemoval>> calls;
    auto ra = std::make_shared<duel::ForecastRemovalAlt>();
    ra->make = [&](const std::vector<duel::ForecastRemoval>& removed)
    {
        calls.push_back(removed);
        return std::vector<duel::ForecastTurn>{};
    };
    fc.removal = ra;
    CHECK(duel::RemovalCounterfactual(r, fc) == nullptr);   // the line did nothing to the hand: the forecast itself
    CHECK(calls.empty());
    // The line discarded the Counterspell (#5): one hand entry, dest 4.
    GameState a = r;
    for (std::size_t i = 0; i < a.players[1].hand.size(); ++i)
    {
        if (a.players[1].hand[i].m_number != kPH + 5) { continue; }
        a.players[1].graveyard.push_back(a.players[1].hand[i]);
        a.players[1].hand.erase(a.players[1].hand.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
    REQUIRE(duel::RemovalCounterfactual(a, fc) != nullptr);
    REQUIRE(calls.size() == 1);
    REQUIRE(calls[0].size() == 1);
    CHECK(calls[0][0].num == kPH + 5);
    CHECK(calls[0][0].dest == 4);
    (void)duel::RemovalCounterfactual(a, fc);
    CHECK(calls.size() == 1);   // cached
    // The real hand revealed (#8 Mountain, #9 Elves), the Elves discarded: 8 pulled in, 9 discarded, 5/6/7 back.
    GameState b = r;
    b.players[1].hand = { CardHh("Mountain", kPH + 8, true) };
    b.players[1].graveyard.push_back(CardHh("Llanowar Elves", kPH + 9, true));
    (void)duel::RemovalCounterfactual(b, fc);
    REQUIRE(calls.size() == 2);
    std::vector<std::pair<int, int>> got;
    for (const duel::ForecastRemoval& e : calls[1]) { got.emplace_back(e.num - kPH, e.dest); }
    std::sort(got.begin(), got.end());
    CHECK(got == std::vector<std::pair<int, int>>{ { 5, 7 }, { 6, 7 }, { 7, 7 }, { 8, 6 }, { 9, 4 } });
    // Goldfish / a state without the zone view: never a hand entry.
    GameState g = FreshHh();
    g.players[1].graveyard.push_back(CardHh("Counterspell", kPH + 5));
    CHECK(duel::RemovalCounterfactual(g, fc) == nullptr);
}

TEST_CASE("duel hidden hand H3: ApplyForecastHandEdits edits the dealt hand as the line did")
{
    EnsureCardsLoadedHh();
    GameState st = OwnerHh();   // hand 5 6 7, library 8 9 10
    duel::ApplyForecastHandEdits(st, { duel::ForecastRemoval{ kPH + 5, 7, 0 }, duel::ForecastRemoval{ kPH + 6, 7, 0 },
                                       duel::ForecastRemoval{ kPH + 7, 7, 0 }, duel::ForecastRemoval{ kPH + 8, 6, 0 },
                                       duel::ForecastRemoval{ kPH + 9, 4, 0 } });
    CHECK(NumsHh(st.players[0].hand) == std::vector<int>{ 8 });
    CHECK(NumsHh(st.players[0].graveyard) == std::vector<int>{ 9 });
    CHECK(HiddenHh(st.players[0]) == std::vector<int>{ 5, 6, 7, 8, 10 });
    GameState s2 = OwnerHh();
    duel::ApplyForecastHandEdits(s2, { duel::ForecastRemoval{ kPH + 6, 4, 0 } });
    CHECK(NumsHh(s2.players[0].hand) == std::vector<int>{ 5, 7 });
    CHECK(NumsHh(s2.players[0].graveyard) == std::vector<int>{ 6 });
    // A board removal entry is not applied here (ApplyForecastRemovals' job) and vice versa.
    GameState s3 = OwnerHh();
    duel::ApplyForecastRemovals(s3, { duel::ForecastRemoval{ kPH + 6, 4, 0 } });
    CHECK(NumsHh(s3.players[0].hand) == std::vector<int>{ 5, 6, 7 });
}

TEST_CASE("duel hidden hand H5: the real resolution re-solves the pick on the revealed REAL hand")
{
    EnsureCardsLoadedHh();
    GameState r = ReceiverHh(OwnerHh());
    // The sample our plan was made on held a Forest/Bolt; the real hand is Counterspell #5 + Llanowar Elves #9.
    std::vector<Card> real = { CardHh("Counterspell", kPH + 5), CardHh("Llanowar Elves", kPH + 9) };
    duel::t_opp_real_hand = &real;
    g_duel_life_real = &r;
    FakeChooser fake;
    fake.answer = 1;
    g_duel_resolution_chooser = &fake;
    const CardDefinition* ts = CardDatabase::Instance().Lookup("Thoughtseize");
    REQUIRE(ts != nullptr);
    const int life0 = r.players[0].life;
    const int n = oppdiscard::ResolveTargetedDiscard(r, 0, *ts, 1, 0, oppdiscard::PickPin("Lightning Bolt"));
    g_duel_resolution_chooser = nullptr;
    g_duel_life_real = nullptr;
    duel::t_opp_real_hand = nullptr;
    CHECK(n == 1);
    CHECK(fake.calls == 1);              // searched, never the provider's first
    CHECK(fake.n_seen == 2);             // both real names, the missing pin not among them
    REQUIRE(fake.trial_hands.size() == 2);
    CHECK(r.players[0].life == life0 - 2);
    // The answer (option 1) was discarded from the REAL hand; the other real card stays, known (revealed).
    REQUIRE(r.players[1].hand.size() == 1);
    CHECK(bool(r.players[1].hand[0].m_public_known));
    CHECK(real.size() == 1);
    CHECK(real[0].m_number == r.players[1].hand[0].m_number);
    bool discard_op = false, reveal_op = false;
    for (const std::int32_t op : r.duel_zone_ops)
    {
        discard_op = discard_op || (op >> 16) == 1;
        reveal_op = reveal_op || (op >> 16) == 3;
    }
    CHECK(discard_op);
    CHECK(reveal_op);
}

TEST_CASE("duel hidden hand H6: Syphon Mind's executor resolution records the owner's own discard")
{
    EnsureCardsLoadedHh();
    GameState r = ReceiverHh(OwnerHh());
    const CardDefinition* sm = CardDatabase::Instance().Lookup("Syphon Mind");
    REQUIRE(sm != nullptr);
    GameState rollout = r;
    g_duel_life_real = &r;
    const int n = oppdiscard::ResolveEachOtherPlayerDiscards(r, 0, *sm);
    const int nr = oppdiscard::ResolveEachOtherPlayerDiscards(rollout, 0, *sm);   // not the real state: no record
    g_duel_life_real = nullptr;
    CHECK(n == 1);
    CHECK(nr == 1);
    CHECK(std::count(r.duel_zone_ops.begin(), r.duel_zone_ops.end(), (2 << 16) | 1) == 1);
    CHECK(rollout.duel_zone_ops.empty());
}
