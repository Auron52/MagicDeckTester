// WP13 / review set 1 WP-C1 (docs/design/duel-review-set1-plan.md): Toxic Deluge in the duel.
//   * The card (ported from phase-1-2-deck-analyzer): X life paid at the cast (life, not damage; X <= life - 1), every
//     creature -X/-X until end of turn, toughness-0 deaths at once -- an indestructible creature dies too -- and in a
//     duel state a projection's toughness-0 death is recorded as an SBA death (it crosses as Dies, R2-17).
//   * CycloneDuel (USER ruling 2, 2026-12-06): the duel casts it (the goldfish provider never does), pruned while the
//     opponent controls no creature, X restricted to {kill every opposing creature} plus a lower opposing breakpoint
//     only when that X kills creatures of ours too; the search branches over what is left.
//   * Enchanted Evening's response reader (MassThreat): a Deluge's -X/-X threatens exactly the creatures it would
//     kill, so the Wave is offered to exile them in response.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& TdDef(const std::string& name)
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

Card TdCard(const std::string& name, int number)
{
    Card c = TdDef(name).card;
    c.m_number = number;
    return c;
}

void TdPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = TdCard(name, number);
    p.controller_index = p.owner_index = controller;
    if (TdDef(name).params.fading_counters > 0) { p.fade_counters = TdDef(name).params.fading_counters; }
    s.battlefield.push_back(p);
}

// A vanilla N/N creature body (an Opalescence-animated enchantment stands in fine: P/T only).
void TdBody(GameState& s, int n, int number, int controller = 1)
{
    Card c;
    c.m_name = "Body " + std::to_string(number);
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = n;
    c.m_toughness = n;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}

const Permanent* TdFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

// Cyclone's own turn, main 1: three Watery Graves (B available), Toxic Deluge in hand.
GameState CycBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(TdCard("Island", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(TdCard("Plains", 100900 + k)); }
    for (int k = 0; k < 3; ++k) { TdPut(s, "Watery Grave", 101 + k); }
    s.players[0].hand.push_back(TdCard("Toxic Deluge", 40));
    return s;
}

const Decklist& TdDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    TdDef("Island");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kCyc = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
const char* const kEE  = "decks/Enchanted Evening/Enchanted Evening.cod";
const DecisionProvider& CycDuel()
{
    const Decklist& ee = TdDeck(kEE);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(TdDeck(kCyc)), ee, DetectDecisionProvider(ee));
}
const DecisionProvider& CycGold() { return DetectDecisionProvider(TdDeck(kCyc)); }

// The X of every Deluge cast in the enumerated plans.
std::set<int> DelugeXs(const GameState& s)
{
    std::set<int> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Toxic Deluge") { out.insert(a.chosen_x); }
        }
    }
    return out;
}
std::string Xs(const std::set<int>& xs)
{
    std::string s;
    for (int x : xs) { s += std::to_string(x) + " "; }
    return s;
}
}  // namespace

TEST_CASE("Toxic Deluge: the X life is a cost (X <= life - 1); -X/-X kills toughness <= X, indestructible included; "
          "a projection's death is an SBA death")
{
    const CardDefinition& td = TdDef("Toxic Deluge");
    REQUIRE(td.params.pay_x_life_all_creatures_minus_x);
    CHECK(td.params.goldfish_inert);   // the goldfish ruling stands; casting is opt-in
    GameState s = CycBoard();
    s.players[0].life = 5;
    CHECK(AllCreaturesMinusXLifePayable(s, 0, td, 4));
    CHECK_FALSE(AllCreaturesMinusXLifePayable(s, 0, td, 5));   // paying to 0 loses before the sweep resolves
    PayAllCreaturesMinusXLife(s, 0, td, 3);
    CHECK(s.players[0].life == 2);

    GameState d = CycBoard();
    duel::PrepareDuelState(d);
    TdBody(d, 3, duel::kProjBase + 1);                 // an opposing projection 3/3
    TdBody(d, 5, duel::kProjBase + 2);                 // an opposing projection 5/5
    TdPut(d, "Ulamog, the Infinite Gyre", 60, 0);      // ours, 10/10 indestructible
    TdPut(d, "Curator of Mysteries", 61, 0);           // ours, 4/4
    const int left = ResolveAllCreaturesMinusX(d, 0, td, 3);
    CHECK(left == 1);
    CHECK(TdFind(d, duel::kProjBase + 1) == nullptr);
    CHECK(d.DuelLeaveOf(duel::kProjBase + 1) == static_cast<int>(GameState::DuelLeave::Sba));
    REQUIRE(TdFind(d, duel::kProjBase + 2) != nullptr);
    CHECK(LethalToughness(*TdFind(d, duel::kProjBase + 2), d) == 2);   // -3/-3 until end of turn
    REQUIRE(TdFind(d, 61) != nullptr);
    CHECK(LethalToughness(*TdFind(d, 61), d) == 1);

    GameState u = CycBoard();
    TdPut(u, "Ulamog, the Infinite Gyre", 60, 0);
    CHECK(ResolveAllCreaturesMinusX(u, 0, td, 10) == 1);   // CR 704.5f: toughness 0 is not destruction
    CHECK(TdFind(u, 60) == nullptr);
}

TEST_CASE("Toxic Deluge: the goldfish Cyclone never casts it; the duel class casts it only vs an opposing creature")
{
    const CardDefinition& td = TdDef("Toxic Deluge");
    CHECK_FALSE(CycGold().CastsModelledInertCard(td));
    CHECK(CycDuel().CastsModelledInertCard(td));
    CHECK_FALSE(CycDuel().CastsModelledInertCard(TdDef("Ponder")));

    GameState s = CycBoard();
    TdBody(s, 2, 600001);
    s.m_provider = &CycGold();
    CHECK(DelugeXs(s).empty());

    // No opposing creature (ruling 2: "If they have no creatures, though, it can remain pruned").
    GameState none = CycBoard();
    TdPut(none, "Curator of Mysteries", 61, 0);
    none.m_provider = &CycDuel();
    CHECK_FALSE(CycDuel().OffersCastNow(none, 0, td));
    CHECK(DelugeXs(none).empty());
    CHECK(CycDuel().OffersCastNow(none, 0, TdDef("Ponder")));

    s.m_provider = &CycDuel();
    CHECK(CycDuel().OffersCastNow(s, 0, td));
    const std::set<int> xs = DelugeXs(s);
    INFO("X: " << Xs(xs));
    CHECK(xs == std::set<int>{ 2 });
}

TEST_CASE("Toxic Deluge X (ruling 2): kill every opposing creature; a lower breakpoint only when it spares ours")
{
    const CardDefinition& td = TdDef("Toxic Deluge");
    // Opposing 2/2 and 4/4, nothing of ours: X = 4 alone (no X = 0, no X = 2).
    GameState a = CycBoard();
    TdBody(a, 2, 600001);
    TdBody(a, 4, 600002);
    a.m_provider = &CycDuel();
    {
        const std::set<int> xs = DelugeXs(a);
        INFO("X: " << Xs(xs));
        CHECK(xs == std::set<int>{ 4 });
    }
    // Ours: a 3/3 -- X = 4 kills it too, so the lower opposing breakpoint X = 2 (spares it) is offered. X = 3 (it kills
    // only ours) is no opposing breakpoint and stays out.
    GameState b = a;
    TdBody(b, 3, 62, 0);
    {
        const std::set<int> xs = DelugeXs(b);
        INFO("X: " << Xs(xs));
        CHECK(xs == std::set<int>{ 2, 4 });
    }
    // Ours: Emrakul 15/15 -- X = 4 spares it: X = 4 alone.
    GameState c = a;
    TdPut(c, "Emrakul, the Aeons Torn", 63, 0);
    {
        const std::set<int> xs = DelugeXs(c);
        INFO("X: " << Xs(xs));
        CHECK(xs == std::set<int>{ 4 });
    }
    // Life 4: X <= 3, the wipe (X = 4) is unaffordable -> the largest payable opposing breakpoint, X = 2.
    GameState d = a;
    d.players[0].life = 4;
    {
        const std::set<int> xs = DelugeXs(d);
        INFO("X: " << Xs(xs));
        CHECK(xs == std::set<int>{ 2 });
    }
    // The hook itself is a restriction of the engine menu: the goldfish (default) provider leaves it unchanged.
    std::vector<int> menu = AllCreaturesMinusXCandidates(b, 0, /*fold=*/true);
    CHECK(menu == std::vector<int>{ 0, 2, 3, 4 });
    std::vector<int> gold = menu;
    CycGold().SweepXCandidates(b, 0, td, gold);
    CHECK(gold == menu);
    // The X = 4 cast: 4 life paid, both opposing bodies and our 3/3 die.
    GameState roll = b;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(b, true))
    {
        if (p.actions.size() != 1 || p.actions.front().card_name.str() != "Toxic Deluge"
            || p.actions.front().chosen_x != 4) { continue; }
        TurnSolver::ApplyPlan(roll, p, true);
        break;
    }
    CHECK(roll.players[0].life == gamesetup::StartingLife() - 4);
    CHECK(TdFind(roll, 600001) == nullptr);
    CHECK(TdFind(roll, 600002) == nullptr);
    CHECK(TdFind(roll, 62) == nullptr);
}

namespace
{
// Enchanted Evening's side (player 0 in its own state): Opalescence (#1), Parallax Wave (#2, 4/4 under Opalescence,
// five counters), Enchantress's Presence (#3, 3/3), Exploration (#4, 1/1), a Plains (#6); projected into the active
// (Cyclone) state.
struct EeBoard
{
    GameState own, act;
};
GameState EeFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}
EeBoard MakeEe()
{
    EeBoard b{ EeFresh(), EeFresh() };
    GameState& o = b.own;
    o.deck_has_type_statics = true;
    o.deck_has_wave_opal_sweep = true;
    TdPut(o, "Opalescence", 1);
    TdPut(o, "Parallax Wave", 2);
    TdPut(o, "Enchantress's Presence", 3);
    TdPut(o, "Exploration", 4);
    TdPut(o, "Plains", 6);
    RefreshTypeStatics(o);
    duel::ArmCrossSide(b.act, { TdCard("Opalescence", 90), TdCard("Enchanted Evening", 91) });
    duel::Project(b.act, duel::Snapshot(b.own));
    RefreshTypeStatics(b.act);
    return b;
}
std::vector<duelresp::Option> EeMenu(const EeBoard& b, const StackEntry& spell)
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &spell;
    std::vector<duelresp::Option> out;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    prov.DuelResponseMenu(mc, out);
    return out;
}
StackEntry Deluge(int x)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = TdCard("Toxic Deluge", 70);
    e.controller_index = 0;
    if (x > 0) { e.chosen_x = x; }
    return e;
}
std::string EeLabels(const std::vector<duelresp::Option>& m)
{
    std::string s;
    for (const duelresp::Option& o : m) { s += "[" + o.label + "] "; }
    return s;
}
}  // namespace

TEST_CASE("Toxic Deluge vs Enchanted Evening: the Wave is offered for exactly what the -X/-X kills")
{
    // X = 3: Presence 3/3 and Exploration 1/1 die, the Wave 4/4 does not.
    {
        const EeBoard b = MakeEe();
        const std::vector<duelresp::Option> m = EeMenu(b, Deluge(3));
        INFO(EeLabels(m));
        bool save = false;
        for (const duelresp::Option& o : m)
        {
            CHECK(o.label.find("Opalescence") == std::string::npos);
            CHECK(o.counter == duelresp::Option::Counter::None);   // a sweeper is not countered
            if (o.label.find("Parallax Wave exiles") != std::string::npos
                && o.label.find("Enchantress's Presence") != std::string::npos
                && o.label.find("Exploration") != std::string::npos) { save = true; }
        }
        CHECK(save);
    }
    // X = 4 kills the Wave too: the Wave guards the others and its own death returns them.
    {
        const EeBoard b = MakeEe();
        const std::vector<duelresp::Option> m = EeMenu(b, Deluge(4));
        INFO(EeLabels(m));
        const duelresp::Option* guard = nullptr;
        for (const duelresp::Option& o : m)
        {
            if (o.label.find("Parallax Wave exiles") != std::string::npos
                && o.label.find("Enchantress's Presence") != std::string::npos
                && o.label.find("Exploration") != std::string::npos) { guard = &o; }
        }
        REQUIRE(guard != nullptr);
        GameState o = b.own;
        guard->pay(o);
        CHECK(TdFind(o, 3) == nullptr);
        CHECK(TdFind(o, 4) == nullptr);
        ctrlinject::ApplyOwnerOp(o, ctrlinject::OwnerOp::Destroy, { 2 });   // the Deluge kills the Wave
        CHECK(TdFind(o, 3) != nullptr);
        CHECK(TdFind(o, 4) != nullptr);
    }
    // X = 0 (a Remand-only cast never resolves; nothing would die): no Wave save.
    {
        const EeBoard b = MakeEe();
        const std::vector<duelresp::Option> m = EeMenu(b, Deluge(0));
        INFO(EeLabels(m));
        for (const duelresp::Option& o : m) { CHECK(o.label.find("Parallax Wave exiles") == std::string::npos); }
    }
}
