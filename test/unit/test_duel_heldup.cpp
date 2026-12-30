// HELD-UP MANA (USER 2026-12-30). The USER, verbatim: "It shouldn't be making that decision directly. It should be
// choosing a plan and letting it enter tapped if the plan doesn't require this mana." -- "Yeah, that makes sense. We
// reserve mana just like the human player would." -- "Actually if we are holding mana up and have a fetch we probably
// should not crack it until we commit to casting the spell."
//   (1) DuelLandTimingFold (TurnSolver.cpp) keeps a shock's PAY entry when an instant-speed card left in hand is
//       castable before our next untap only with the land untapped (Cyclone: Steam Vents + Remand).
//   (2) A held fetch is held-up mana: at a response window it is cracked as part of paying for an instant
//       (opresp::FetchPayMenu, OpponentResponses.cpp), the target chosen at crack time.
//   (3) The end-of-opponent's-turn crack (DuelRunner EndOfTurnFetchCracks) runs after the responder's end-step window
//       has been applied, so an end-step instant the held fetch pays (Brainstorm) is offered at that window first.
// Card facts (cards.json): Remand {1}{U} instant; Brainstorm {U} instant; Steam Vents U/R, etb_pay_life_to_untap 2;
// Scalding Tarn {T}, pay 1 life, sacrifice: search an Island or Mountain.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& HuDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card HuCard(const std::string& name, int number)
{
    Card c = HuDef(name).card;
    c.m_number = number;
    return c;
}
void HuPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = HuCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
struct HuLandLife
{
    bool saved = duelhook::t_land_life;
    int fm = duelhook::t_fetch_mode;
    HuLandLife() { duelhook::t_land_life = true; duelhook::t_fetch_mode = 3; }
    ~HuLandLife() { duelhook::t_land_life = saved; duelhook::t_fetch_mode = fm; }
};

// ---- (1) the shock fold ----------------------------------------------------------------------------------------------
GameState ShockBase()
{
    static const GenericProvider gp;
    GameState s;
    s.m_provider = &gp;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PostCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.own_death_live = true;
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(HuCard("Street Wraith", 900 + i)); }
    HuPut(s, "Island", 40);
    s.players[0].hand.push_back(HuCard("Steam Vents", 50));
    return s;
}
// The entry pins of every Steam Vents plan that casts nothing (the "pass holding mana up" line).
std::set<int> IdleVentsPins(const GameState& s)
{
    std::set<int> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false))
    { if (p.land_to_play == "Steam Vents" && p.actions.empty()) { out.insert(p.rad_mode); } }
    return out;
}
// The pins as text ("0,1"), so a failing CHECK prints the set (doctest cannot stringify a std::set).
std::string PinsStr(const std::set<int>& pins)
{
    std::string t;
    for (int v : pins) { t += (t.empty() ? "" : ",") + std::to_string(v); }
    return t;
}

// ---- (2)/(3) the response window -------------------------------------------------------------------------------------
// Our side (player 0 in our own state): a held Scalding Tarn (#5) and the lands `lands` (#6..); `hand` in hand; the
// library holds an Island, a Mountain and a Steam Vents. Projected into the active side's state (we are player 1 there).
struct WinBoard
{
    GameState own, act;
};
WinBoard MakeWinBoard(const std::vector<std::string>& lands, const std::vector<std::string>& hand)
{
    WinBoard b;
    for (GameState* g : { &b.own, &b.act })
    {
        g->players[0].life = 20;
        g->players[1].life = 20;
        g->turn_number = 5;
        duel::PrepareDuelState(*g);
    }
    HuPut(b.own, "Scalding Tarn", 5);
    int n = 6;
    for (const std::string& l : lands) { HuPut(b.own, l, n++); }
    for (const std::string& h : hand) { b.own.players[0].hand.push_back(HuCard(h, n++)); }
    b.own.players[0].library.push_back(HuCard("Island", 80));
    b.own.players[0].library.push_back(HuCard("Mountain", 81));
    b.own.players[0].library.push_back(HuCard("Steam Vents", 82));
    duel::Project(b.act, duel::Snapshot(b.own));
    return b;
}
int HuIdx(const GameState& g, int num)
{
    for (std::size_t i = 0; i < g.battlefield.size(); ++i) { if (g.battlefield[i].card.m_number == num) { return static_cast<int>(i); } }
    return -1;
}
std::vector<duelresp::Option> WinMenu(const WinBoard& b, duelhook::Window w, const StackEntry* spell)
{
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    duelresp::MenuCtx mc;
    mc.window = w;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(mc, out);
    return out;
}
bool Has(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }
StackEntry OppSpell()
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = HuCard("Exploration", 300);
    e.controller_index = 0;
    return e;
}
}  // namespace

TEST_CASE("HELD-UP MANA: a shock keeps its PAY entry when an instant in hand needs the land untapped")
{
    HuLandLife duel;
    {   // nothing to hold up: the idle Vents line enters TAPPED only (unchanged)
        GameState s = ShockBase();
        CHECK(PinsStr(IdleVentsPins(s)) == "0");
    }
    {   // Remand ({1}{U}) with one Island: castable on the opponent's turn ONLY with Vents untapped -> PAY rides beside
        GameState s = ShockBase();
        s.players[0].hand.push_back(HuCard("Remand", 51));
        CHECK(PinsStr(IdleVentsPins(s)) == "0,1");
    }
    {   // Brainstorm ({U}): the Island already pays it -> the untapped entry buys nothing held up: TAPPED only
        GameState s = ShockBase();
        s.players[0].hand.push_back(HuCard("Brainstorm", 51));
        CHECK(PinsStr(IdleVentsPins(s)) == "0");
    }
    {   // Remand with two Islands: payable without the Vents -> TAPPED only
        GameState s = ShockBase();
        HuPut(s, "Island", 41);
        s.players[0].hand.push_back(HuCard("Remand", 51));
        CHECK(PinsStr(IdleVentsPins(s)) == "0");
    }
    {   // at 2 life the shock cannot pay: no choice exists, so no pin is enumerated (LandShockPayPinned needs life > 2).
        // The one Vents line is UNPINNED (-1) and the engine rule (pay only while life stays above 0) enters it tapped;
        // the held-up rule has no PAY entry to keep.
        GameState s = ShockBase();
        s.players[0].life = 2;
        s.players[0].hand.push_back(HuCard("Remand", 51));
        CHECK(PinsStr(IdleVentsPins(s)) == "-1");
    }
}

TEST_CASE("HELD-UP MANA: a held fetch pays for an instant on the opponent's turn, cracked as part of the payment")
{
    const StackEntry spell = OppSpell();
    {   // one Island + a held Tarn, Remand in hand: Remand is offered only paid by the crack, one option per target
        WinBoard b = MakeWinBoard({ "Island" }, { "Remand" });
        const std::vector<duelresp::Option> m = WinMenu(b, duelhook::Window::AfterCast, &spell);
        const duelresp::Option* to_island = nullptr;
        int remands = 0;
        for (const duelresp::Option& o : m)
        {
            if (!Has(o.label, "Remand")) { continue; }
            ++remands;
            CHECK(Has(o.label, "Scalding Tarn cracked -> "));   // no uncracked Remand: {1}{U} needs the fetched land
            CHECK(o.counter == duelresp::Option::Counter::Hand);
            if (Has(o.label, "cracked -> Island)")) { to_island = &o; }
        }
        CHECK(remands >= 1);
        REQUIRE(to_island != nullptr);
        // The active state at cast time: the Tarn's projection leaves, we pay 1 life, the fetched Island's projection
        // enters and is tapped by the payment beside our Island.
        GameState x = b.act;
        to_island->pay_active(x);
        CHECK(HuIdx(x, duel::kProjBase + 5) < 0);
        CHECK(x.players[1].life == 19);
        REQUIRE(HuIdx(x, duel::kProjBase + 80) >= 0);
        CHECK(x.battlefield[static_cast<std::size_t>(HuIdx(x, duel::kProjBase + 80))].tapped);
        CHECK(x.battlefield[static_cast<std::size_t>(HuIdx(x, duel::kProjBase + 6))].tapped);
        // Our own state: the Tarn sacrificed, the Island fetched untapped and tapped with ours for {1}{U}.
        GameState g = b.own;
        to_island->pay(g);
        CHECK(HuIdx(g, 5) < 0);
        CHECK(g.players[0].life == 19);
        REQUIRE(HuIdx(g, 80) >= 0);
        CHECK(g.battlefield[static_cast<std::size_t>(HuIdx(g, 80))].tapped);
        CHECK(g.battlefield[static_cast<std::size_t>(HuIdx(g, 6))].tapped);
    }
    {   // two Islands: Remand is payable without the fetch -> offered once, uncracked (the fetch stays held)
        WinBoard b = MakeWinBoard({ "Island", "Island" }, { "Remand" });
        int remands = 0;
        for (const duelresp::Option& o : WinMenu(b, duelhook::Window::AfterCast, &spell))
        {
            if (!Has(o.label, "Remand")) { continue; }
            ++remands;
            CHECK_FALSE(Has(o.label, "cracked"));
        }
        CHECK(remands == 1);
    }
    {   // nothing castable: no composite at all
        WinBoard b = MakeWinBoard({ "Island" }, {});
        for (const duelresp::Option& o : WinMenu(b, duelhook::Window::AfterCast, &spell))
        { CHECK_FALSE(Has(o.label, "cracked -> ")); }
    }
    {   // at 1 life the crack's 1 life cannot be paid: no composite
        WinBoard b = MakeWinBoard({ "Island" }, { "Remand" });
        b.own.players[0].life = 1;
        for (const duelresp::Option& o : WinMenu(b, duelhook::Window::AfterCast, &spell))
        { CHECK_FALSE(Has(o.label, "cracked -> ")); }
    }
}

TEST_CASE("HELD-UP MANA: at the opponent's end step a held fetch pays an end-step Brainstorm (before the EOT crack)")
{
    // The held Tarn is the only blue source. The end-step window (which runs, and is applied in our state, before the
    // end-of-opponent's-turn crack: DuelRunner EndOfTurnFetchCracks at the start of our turn) offers Brainstorm paid by
    // the crack -- so the crack can never strand the Brainstorm, and its target is chosen for the Brainstorm.
    WinBoard b = MakeWinBoard({ "Mountain" }, { "Brainstorm" });
    const std::vector<duelresp::Option> m = WinMenu(b, duelhook::Window::EndStep, nullptr);
    const duelresp::Option* bs = nullptr;
    for (const duelresp::Option& o : m)
    {
        if (!Has(o.label, "Brainstorm")) { continue; }
        CHECK(Has(o.label, "Scalding Tarn cracked -> "));
        CHECK_FALSE(Has(o.label, "cracked -> Mountain)"));   // a Mountain cannot pay {U}: no such composite
        if (Has(o.label, "cracked -> Island)")) { bs = &o; }
    }
    REQUIRE(bs != nullptr);
    GameState g = b.own;
    bs->pay(g);
    CHECK(HuIdx(g, 5) < 0);   // the fetch is gone: the end-of-turn crack has nothing left to crack
    REQUIRE(HuIdx(g, 80) >= 0);
    CHECK(g.battlefield[static_cast<std::size_t>(HuIdx(g, 80))].tapped);
    CHECK_FALSE(g.battlefield[static_cast<std::size_t>(HuIdx(g, 6))].tapped);   // the Mountain stays untapped
}
