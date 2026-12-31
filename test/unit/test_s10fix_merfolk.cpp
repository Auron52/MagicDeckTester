// S10FIX MERFOLK (logs/duel/s10fix-merfolk.md): the set10 review's Merfolk group.
//   item 1 (S10__Merfolk__Cyclone__00 seq 36-38): a GRAVEYARD counter on a forecast spell (Vodalian Hexcatcher's tax on
//   Unpredictable Cyclone) reads the counter counterfactual -- the forecast replayed without the spell -- instead of the
//   struck model, which kept the Emrakul its cycling trigger cast and Emrakul's extra turn (MTG_DUEL_HOLD_GY_REPLAY,
//   DEFAULT ON); a tax counter carries its tax in the strike and the replay lets the spell resolve when the forecast side
//   can pay (StrikeTaxPaid).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHold.h"

#include <memory>
#include <string>
#include <vector>

namespace
{
void LoadCardsS10m()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
Card CardS10m(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}
void PermS10m(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardS10m(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}
int FindS10m(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
struct S10mResponder final : duelresp::Responder
{
    unsigned DuelResponseWindows(const GameState& own) const override { return opresp::Windows(own); }
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override
    { opresp::Menu(c, out); }
};
struct S10mScope
{
    duelhook::OppCombatFn saved = duelhook::t_opp_combat;
    S10mScope() { duel::t_lookahead = duel::LookaheadCfg{}; duelhook::t_opp_combat = &duel::LookaheadOpponentCombat; }
    ~S10mScope() { duel::t_lookahead = duel::LookaheadCfg{}; duelhook::t_opp_combat = saved; duelhook::t_react_probe = nullptr; }
};
constexpr int kCyc = duel::kProjBase + 7;   // the forecast side's Unpredictable Cyclone
constexpr int kEmr = duel::kProjBase + 8;   // ...and the Emrakul its cycling trigger casts
// Merfolk at our turn 3: two Islands, a Vodalian Hexcatcher (3) and a Silvergill Adept (4) on the battlefield.
GameState MerfolkS10m()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    PermS10m(s, "Island", 1);
    PermS10m(s, "Island", 2);
    PermS10m(s, "Vodalian Hexcatcher", 3);
    PermS10m(s, "Silvergill Adept", 4);
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(CardS10m("Island", 20 + i)); }
    return s;
}
// The forecast side's turn 1 after our turn 3 (S10__Merfolk__Cyclone__00 r4 in miniature): it casts Unpredictable
// Cyclone (tapping out), cycles a Street Wraith, the trigger casts Emrakul (a creature spell: the Hexcatcher cannot
// counter it), and Emrakul's cast trigger gives it an extra turn in which Emrakul attacks.
duel::Forecast CycloneEmrakulForecast()
{
    duel::Forecast fc;
    fc.base_turn = 3;
    GameState y;
    y.players[0].life = 20;
    PermS10m(y, "Unpredictable Cyclone", 7);
    PermS10m(y, "Emrakul, the Aeons Torn", 8);
    duel::ForecastTurn ft;
    ft.end = duel::Snapshot(y);
    duel::ForecastEvent cyc;
    cyc.seq = 0;
    cyc.card = CardS10m("Unpredictable Cyclone", kCyc);
    cyc.mv = 5;
    cyc.produced = { kCyc };
    duel::ForecastEvent emr;
    emr.seq = 1;
    emr.card = CardS10m("Emrakul, the Aeons Torn", kEmr);
    emr.mv = 15;
    emr.counterable = false;
    emr.produced = { kEmr };
    ft.events = { cyc, emr };
    duel::ForecastTurn extra;
    extra.had_combat = true;
    extra.combat = duel::Snapshot(y);
    extra.attackers = { kEmr };
    extra.end = duel::Snapshot(y);
    ft.extra.push_back(extra);
    fc.turns.push_back(ft);
    return fc;
}
// The replay of the strike "Cyclone countered to the graveyard (tax 1)": nothing produced, no Emrakul, no extra turn.
// `paid`: the forecast side could pay the tax there, so the replay is the forecast itself with the event marked paid.
std::shared_ptr<duel::ForecastCounterAlts> CycloneReplay(const duel::Forecast& main_fc, int* made, bool paid)
{
    auto ctr = std::make_shared<duel::ForecastCounterAlts>();
    ctr->make = [main_fc, made, paid](const std::vector<int>& chain) -> duel::ForecastCounterAlts::Made
    {
        ++*made;
        if (chain != std::vector<int>{ duel::PackStrike(1, 0, 0, 1) }) { return { main_fc.turns, 0 }; }
        duel::ForecastTurn t1 = main_fc.turns[0];
        if (paid)
        {
            t1.events[0].tax_paid = true;
            return { { t1 }, 0 };
        }
        t1.events.resize(1);
        t1.events[0].countered = 1;
        t1.events[0].produced.clear();
        t1.extra.clear();
        GameState empty;
        empty.players[0].life = 20;
        t1.end = duel::Snapshot(empty);
        return { { t1 }, 0 };
    };
    return ctr;
}
int OurCreatures(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.IsCreature()) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("S10FIX MERFOLK: strike codes carry a tax; a tax-0 code is the pre-fix code bit for bit")
{
    CHECK(duel::PackStrike(2, 3, 1) == ((2 << 20) | (3 << 2) | 1));
    CHECK(duel::PackStrike(2, 3, 1, 0) == duel::PackStrike(2, 3, 1));
    const int c = duel::PackStrike(2, 3, 0, 1);
    CHECK(duel::StrikeTurn(c) == 2);
    CHECK(duel::StrikeSeq(c) == 3);
    CHECK(duel::StrikeDest(c) == 0);
    CHECK(duel::StrikeTax(c) == 1);
    CHECK(duel::StrikeTax(duel::PackStrike(1, 0, 1)) == 0);
}

TEST_CASE("S10FIX MERFOLK: the replay recorder's tax test reads the forecast side's untapped mana")
{
    LoadCardsS10m();
    GameState y;
    y.active_player_index = 0;
    y.players[0].life = 20;
    y.players[1].life = 20;
    PermS10m(y, "Mountain", 5);
    CHECK(duel::StrikeTaxPaid(y, duel::PackStrike(1, 0, 0, 1)));        // one open Mountain pays {1}
    CHECK_FALSE(duel::StrikeTaxPaid(y, duel::PackStrike(1, 0, 0, 2)));  // ...not {2}
    CHECK_FALSE(duel::StrikeTaxPaid(y, duel::PackStrike(1, 0, 0, 0)));  // no tax: never "paid"
    y.battlefield[0].tapped = true;                                      // tapped out for its spell
    CHECK_FALSE(duel::StrikeTaxPaid(y, duel::PackStrike(1, 0, 0, 1)));
}

TEST_CASE("S10FIX MERFOLK item 1: a Hexcatcher counter on a forecast Cyclone replays the forecast -- no Emrakul, no "
          "extra turn (the struck model kept both)")
{
    LoadCardsS10m();
    S10mScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    S10mResponder resp;
    duel::t_lookahead.responder = &resp;
    {
        // THE GAP (no replay available: the struck model): the Cyclone is struck, but the Emrakul it enabled lands.
        const duel::Forecast fc = CycloneEmrakulForecast();
        duel::t_lookahead.forecast = &fc;
        GameState a = MerfolkS10m();
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };   // the Hexcatcher on the Cyclone
        duel::LookaheadOpponentCombat(a);
        CHECK(duel::t_lookahead.react_struck == 1);
        CHECK(FindS10m(a, kCyc) < 0);
        CHECK(FindS10m(a, kEmr) >= 0);
        CHECK(a.duel_fc_ctr.empty());
    }
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.responder = &resp;
    {
        // THE FIX: the same counter reads the replay, whose engine never casts the Emrakul.
        duel::Forecast fc = CycloneEmrakulForecast();
        int made = 0;
        fc.ctr = CycloneReplay(fc, &made, /*paid=*/false);
        duel::t_lookahead.forecast = &fc;
        GameState a = MerfolkS10m();
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };
        CHECK(duel::LookaheadOpponentCombat(a));
        CHECK(made == 1);
        CHECK(a.duel_fc_ctr == std::vector<int>{ -1, duel::PackStrike(1, 0, 0, 1) });
        CHECK(duel::t_lookahead.react_replayed == 1);
        CHECK(FindS10m(a, kCyc) < 0);
        CHECK(FindS10m(a, kEmr) < 0);
        CHECK(a.players[0].life == 20);
        CHECK(OurCreatures(a) == 1);   // the counter's cost: one Merfolk sacrificed
    }
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    duel::t_lookahead.responder = &resp;
    {
        // The pass line is untouched: no replay is read, the Emrakul lands.
        duel::Forecast fc = CycloneEmrakulForecast();
        int made = 0;
        fc.ctr = CycloneReplay(fc, &made, /*paid=*/false);
        duel::t_lookahead.forecast = &fc;
        GameState a = MerfolkS10m();
        a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 0 };
        duel::LookaheadOpponentCombat(a);
        CHECK(made == 0);
        CHECK(FindS10m(a, kEmr) >= 0);
        CHECK(OurCreatures(a) <= 2);
    }
}

TEST_CASE("S10FIX MERFOLK item 1: a tax the forecast side paid in the replay -- the counter does nothing, the spell "
          "resolves, no chain is kept")
{
    LoadCardsS10m();
    S10mScope scope;
    duel::t_lookahead.unlimited = true;
    duel::t_lookahead.blocks = duel::Blocks::Searched;
    S10mResponder resp;
    duel::t_lookahead.responder = &resp;
    duel::Forecast fc = CycloneEmrakulForecast();
    int made = 0;
    fc.ctr = CycloneReplay(fc, &made, /*paid=*/true);
    duel::t_lookahead.forecast = &fc;
    GameState a = MerfolkS10m();
    a.scripted_opp_reaction = { GameState::kOppReactionPinTag, 1 };
    duel::LookaheadOpponentCombat(a);
    CHECK(made == 1);
    CHECK(a.duel_fc_ctr.empty());
    CHECK(duel::t_lookahead.react_replayed == 0);
    CHECK(FindS10m(a, kCyc) >= 0);   // it resolved
}

// ---- item 2 (S10__Stompy__Merfolk__01 seq 20): a creature of ours the forecast side COUNTS is an addition ----------------
namespace
{
std::unique_ptr<duel::Forecast> CountedFixture(std::shared_ptr<duel::ForecastRemovalAlt>& ra,
                                               std::vector<std::vector<duel::ForecastRemoval>>& calls)
{
    auto fc = std::make_unique<duel::Forecast>();
    fc->base_turn = 3;
    duel::ForecastTurn ft;
    fc->turns = { ft, ft, ft };
    fc->start_ours_on = true;
    ra = std::make_shared<duel::ForecastRemovalAlt>();
    std::vector<std::vector<duel::ForecastRemoval>>* sink = &calls;
    ra->make = [sink](const std::vector<duel::ForecastRemoval>& removed)
    {
        sink->push_back(removed);
        duel::ForecastTurn t;
        t.burn = 7;   // marks "the counterfactual was read"
        return std::vector<duel::ForecastTurn>{ t, t, t };
    };
    fc->removal = ra;
    return fc;
}
}  // namespace

TEST_CASE("S10FIX MERFOLK item 2: the subtypes a list counts on both sides, and which additions they cover")
{
    LoadCardsS10m();
    CHECK(duel::FcAddCountedOn());   // DEFAULT ON (the test environment sets no MTG_DUEL_FC_ADD_COUNTED)
    const std::vector<Card> stompy = { CardS10m("Priest of Titania", 1), CardS10m("Fyndhorn Elves", 2),
                                       CardS10m("Priest of Titania", 3), CardS10m("Forest", 4) };
    CHECK(duel::FcAddCountedSubtypes(&stompy, nullptr) == std::vector<std::string>{ "Elf" });
    const std::vector<Card> burn = { CardS10m("Lightning Bolt", 1), CardS10m("Mountain", 2) };
    CHECK(duel::FcAddCountedSubtypes(&burn, nullptr).empty());
    CHECK(duel::FcAddCountedSubtypes(nullptr, nullptr).empty());

    GameState s;
    PermS10m(s, "Fyndhorn Elves", 5);
    PermS10m(s, "Tide Shaper", 6);
    const std::vector<std::string> elf = { "Elf" };
    CHECK(duel::FcAddCounted(s.battlefield[0], elf));
    CHECK_FALSE(duel::FcAddCounted(s.battlefield[1], elf));        // not an Elf
    CHECK_FALSE(duel::FcAddCounted(s.battlefield[0], {}));         // the list counts nothing
    Permanent tok = s.battlefield[0];
    tok.is_token = true;
    CHECK_FALSE(duel::FcAddCounted(tok, elf));
    Permanent theirs = s.battlefield[0];
    theirs.controller_index = 1;
    CHECK_FALSE(duel::FcAddCounted(theirs, elf));
    // A Phantasmal Image copying Fyndhorn Elves: the copied card (an Elf, plus Illusion) -- counted.
    Permanent img = s.battlefield[0];
    img.card.m_number = 7;
    img.card.m_subtypes.push_back("Illusion");
    img.copy_printed_name = CardS10m("Phantasmal Image", 0).m_name;
    CHECK(duel::FcAddCounted(img, elf));
    CHECK_FALSE(duel::FcAddEligible(img));   // the printed-noncreature rule alone kept it out
}

TEST_CASE("S10FIX MERFOLK item 2: a line whose Image copied an Elf reads the Priest deck's forecast replayed with it")
{
    LoadCardsS10m();
    std::shared_ptr<duel::ForecastRemovalAlt> ra;
    std::vector<std::vector<duel::ForecastRemoval>> calls;
    auto fc = CountedFixture(ra, calls);
    GameState a;
    a.players[0].life = 20;
    a.players[1].life = 20;
    a.turn_number = 3;
    duel::PrepareDuelState(a);
    PermS10m(a, "Island", 1);
    PermS10m(a, "Fyndhorn Elves", 7);   // the copy, entered this turn
    a.battlefield.back().entered_this_turn = true;
    {
        // The forecast side counts no Elf: nothing is played (the pre-fix read).
        CHECK(duel::RemovalCounterfactual(a, *fc, nullptr, nullptr) == nullptr);
        CHECK(calls.empty());
    }
    ra->add_counted = { "Elf" };
    const std::vector<duel::ForecastTurn>* got = duel::RemovalCounterfactual(a, *fc, nullptr, nullptr);
    REQUIRE(got != nullptr);
    CHECK(got->front().burn == 7);
    REQUIRE(calls.size() == 1);
    REQUIRE(calls[0].size() == 1);
    CHECK(calls[0][0].dest == 8);
    CHECK(calls[0][0].num == duel::kProjBase + 7);
    CHECK(calls[0][0].at == 1);
    REQUIRE(calls[0][0].add != nullptr);
    CHECK(calls[0][0].add->card.IsCreature());
}
