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
#include "ai/duel/CycloneDuel.h"
#include "ai/duel/DuelResponse.h"
#include "ai/HeuristicArm.h"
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

// ---- review set 1 WP-C1, the USER's 2026-12-20 rulings: THE DELUGE POWER READ and its three DEFAULT-OFF duel levers --
//   * ReadDelugePower: the opponent's committed board (mana values; a legendary lynchpin weighted again) over its lands =
//     turns bought; plus the deck profile's bodies (creature_cards >= 16 = a creature deck). Levels 0 dead, 1 live, 2 top.
//   * MTG_DUEL_DELUGE_RANKS: the keep need, the discard bucket (and so the put-back tie-break) from the level.
//   * MTG_DUEL_DELUGE_LTP: Long-Term Plans may fetch a live Deluge when a hand card draws / reorders down to position 3.
//   * MTG_DUEL_DELUGE_FETCH: the Tarn doctrine admits the first black target when a live Deluge has no black source.
// The goldfish Cyclone reads level 0 always, so it is unchanged with every lever on.
namespace
{
const char* const kMer  = "decks/Merfolk/Merfolk.cod";
const char* const kBurn = "decks/Burn/Burn.txt";
const CycloneDuel& CycVs(const char* opp, duelprov::OpponentProfile* prof = nullptr)
{
    const Decklist& o = TdDeck(opp);
    const DecisionProvider& p = duelprov::SelectDuelProvider(CycGold(), o, DetectDecisionProvider(o), prof);
    const CycloneDuel* c = dynamic_cast<const CycloneDuel*>(&p);
    REQUIRE(c != nullptr);
    return *c;
}
struct TdArm
{
    heurarm::Arm saved;
    TdArm(heurarm::Slot slot, int v) : saved(heurarm::t_arm) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); }
    ~TdArm() { heurarm::t_arm = saved; }
};
// Our (player 0) main 1 with `hand`, and `opp_lands` Islands + the named opposing permanents for player 1.
GameState DuelBoard(const std::vector<std::string>& hand, int opp_lands, const std::vector<std::string>& opp_perms)
{
    GameState s = CycBoard();
    s.players[0].hand.clear();
    int num = 200;
    for (const std::string& n : hand) { s.players[0].hand.push_back(TdCard(n, num++)); }
    for (int k = 0; k < opp_lands; ++k) { TdPut(s, "Island", 300 + k, 1); }
    for (const std::string& n : opp_perms) { TdPut(s, n, num++, 1); }
    return s;
}
int HandIndex(const GameState& s, const std::string& name)
{
    const auto& h = s.players[0].hand;
    for (std::size_t i = 0; i < h.size(); ++i) { if (h[i].m_name.str() == name) { return static_cast<int>(i); } }
    return -1;
}
}  // namespace

TEST_CASE("WP-C1: the duel Deluge power read -- the committed board over the opponent's mana, the lynchpin, the profile")
{
    heurarm::Clear();
    duelprov::OpponentProfile mer, burn, ee;
    CycVs(kMer, &mer);
    CycVs(kBurn, &burn);
    CycVs(kEE, &ee);
    INFO("creature_cards: merfolk " << mer.creature_cards << " burn " << burn.creature_cards << " ee " << ee.creature_cards);
    CHECK(mer.creature_cards >= CycloneDuel::kCreatureDeckCards);
    CHECK(burn.creature_cards < CycloneDuel::kCreatureDeckCards);   // a few creatures (12): not a creature deck
    CHECK(ee.creature_cards >= CycloneDuel::kCreatureDeckCards);    // Opalescence bodies count (the profile's own rule)

    // Empty board: a creature deck is LIVE (future targets); Burn is DEAD (the goldfish rank).
    GameState e = DuelBoard({ "Toxic Deluge" }, 2, {});
    CHECK(CycloneDuel::ReadDelugePower(e, 0, mer).level == 1);
    CHECK(CycloneDuel::ReadDelugePower(e, 0, burn).level == 0);
    // Burn, two one-drops on two lands: one turn bought -> LIVE.
    GameState b2 = DuelBoard({}, 2, { "Goblin Guide", "Monastery Swiftspear" });
    const CycloneDuel::DelugeRead r2 = CycloneDuel::ReadDelugePower(b2, 0, burn);
    CHECK(r2.board == 2);
    CHECK(r2.opp_mana == 2);
    CHECK(r2.turns10 == 10);
    CHECK(r2.level == 1);
    // A lynchpin (legendary Hinata, MV 4) alone on four lands: 4 + 6 = 10 over 4 -> 2.5 turns -> TOP; a non-legendary
    // MV-4 creature (Curator) in its place buys one turn -> LIVE.
    GameState h = DuelBoard({}, 4, { "Hinata, Dawn-Crowned" });
    CHECK(CycloneDuel::ReadDelugePower(h, 0, burn).turns10 == 25);
    CHECK(CycloneDuel::ReadDelugePower(h, 0, burn).level == 2);
    GameState c = DuelBoard({}, 4, { "Curator of Mysteries" });
    CHECK(CycloneDuel::ReadDelugePower(c, 0, burn).level == 1);
    // A committed creature deck: three Lords on three lands -> 2 turns -> TOP; one Lord on two lands, a creature deck
    // that has started to commit -> TOP too; the same board for Burn's profile is LIVE.
    GameState m3 = DuelBoard({}, 3, { "Lord of Atlantis", "Lord of Atlantis", "Lord of Atlantis" });
    CHECK(CycloneDuel::ReadDelugePower(m3, 0, mer).turns10 == 20);
    CHECK(CycloneDuel::ReadDelugePower(m3, 0, mer).level == 2);
    GameState m1 = DuelBoard({}, 2, { "Lord of Atlantis" });
    CHECK(CycloneDuel::ReadDelugePower(m1, 0, mer).level == 2);
    CHECK(CycloneDuel::ReadDelugePower(m1, 0, burn).level == 1);
    // The provider hook: the duel class answers the read, the goldfish provider 0.
    m3.m_provider = &CycVs(kMer);
    CHECK(CycVs(kMer).DuelDelugeLevel(m3, 0) == 2);
    CHECK(static_cast<const CycloneProvider&>(CycGold()).DuelDelugeLevel(m3, 0) == 0);
}

TEST_CASE("WP-C1 MTG_DUEL_DELUGE_RANKS: the discard bucket and the keep need of a duel Deluge come from the power read")
{
    heurarm::Clear();
    // Merfolk with three Lords out: TOP. Hand: Deluge, Remand, Island.
    GameState s = DuelBoard({ "Toxic Deluge", "Remand", "Island" }, 3, { "Lord of Atlantis", "Lord of Atlantis", "Lord of Atlantis" });
    s.m_provider = &CycVs(kMer);
    const int td = HandIndex(s, "Toxic Deluge"), rm = HandIndex(s, "Remand");
    auto tier = [&](const GameState& g) { return CycloneBucketRankOf(g, 0, CycloneBucketOptsNow(g, 0)).tier[static_cast<std::size_t>(td)]; };
    auto shed = [&](const GameState& g)
    {
        const std::vector<int> c = ResolveProvider(g).CleanupDiscardCandidates(g, nullptr);
        REQUIRE(!c.empty());
        return c.front();
    };
    auto need = [&](const GameState& g, int i)
    {
        CantripReadiness r;
        REQUIRE(ResolveProvider(g).CantripReadinessOf(g, 0, r));
        return r.keep_need[static_cast<std::size_t>(i)];
    };
    // Lever OFF (=0; the default is ON since USER Q13 2026-12-22): the goldfish dead rank, shed first.
    {
        TdArm _o(heurarm::DUEL_DELUGE_RANKS, 0);
        CHECK(tier(s) == kCycTierDead);
        CHECK(shed(s) == td);
        CHECK(need(s, td) < need(s, rm));
    }
    {
        TdArm _a(heurarm::DUEL_DELUGE_RANKS, 1);
        CHECK(tier(s) == kCycTierDelugeTop);
        CHECK(shed(s) == rm);
        CHECK(need(s, td) > need(s, rm));
        // An empty Merfolk board: LIVE (above every non-crucial card, below the quota tiers).
        GameState e = DuelBoard({ "Toxic Deluge", "Remand", "Island" }, 3, {});
        e.m_provider = &CycVs(kMer);
        CHECK(tier(e) == kCycTierDelugeLive);
        CHECK(shed(e) == rm);
        // Burn's profile with an empty board: still DEAD.
        e.m_provider = &CycVs(kBurn);
        CHECK(tier(e) == kCycTierDead);
        CHECK(shed(e) == td);
        // The goldfish provider never reads it.
        GameState g = s;
        g.m_provider = &CycGold();
        CHECK(tier(g) == kCycTierDead);
        CHECK(shed(g) == td);
    }
}

TEST_CASE("WP-C1 MTG_DUEL_DELUGE_LTP: Long-Term Plans may fetch a live Deluge when a hand card reaches position 3")
{
    heurarm::Clear();
    const CardParams& lp = TdDef("Long-Term Plans").params;
    REQUIRE(lp.tutor_library_position == 3);
    // A Cyclone out; Emrakul and a Deluge in the library; LTP + Brainstorm in hand -> the rule admits Emrakul.
    auto board = [&](const std::vector<std::string>& hand, const DecisionProvider& prov)
    {
        GameState s = DuelBoard(hand, 3, { "Lord of Atlantis", "Lord of Atlantis", "Lord of Atlantis" });
        TdPut(s, "Unpredictable Cyclone", 70, 0);
        s.players[0].library.push_back(TdCard("Toxic Deluge", 801));
        s.players[0].library.push_back(TdCard("Emrakul, the Aeons Torn", 802));
        s.m_provider = &prov;
        return s;
    };
    const std::vector<std::string> emr{ "Emrakul, the Aeons Torn" };
    const std::vector<std::string> both{ "Emrakul, the Aeons Torn", "Toxic Deluge" };
    const CycloneDuel& mer = CycVs(kMer);
    GameState s = board({ "Long-Term Plans", "Brainstorm" }, mer);
    {
        TdArm _o(heurarm::DUEL_DELUGE_LTP, 0);   // lever off (the default is ON since USER Q13)
        CHECK(mer.TutorCandidates(s, 0, lp) == emr);
    }
    TdArm _a(heurarm::DUEL_DELUGE_LTP, 1);
    CHECK(mer.TutorCandidates(s, 0, lp) == both);
    // Ponder reaches it too (reorder 3, then draw); Brainsurge (draw 4) too.
    CHECK(mer.TutorCandidates(board({ "Long-Term Plans", "Ponder" }, mer), 0, lp) == both);
    CHECK(mer.TutorCandidates(board({ "Long-Term Plans", "Brainsurge" }, mer), 0, lp) == both);
    // No early draw in hand: not admitted.
    CHECK(mer.TutorCandidates(board({ "Long-Term Plans", "Remand" }, mer), 0, lp) == emr);
    // A Deluge already in hand: not admitted.
    CHECK(mer.TutorCandidates(board({ "Long-Term Plans", "Brainstorm", "Toxic Deluge" }, mer), 0, lp) == emr);
    // Not good in the matchup (Burn's profile, no creature out): not admitted.
    {
        GameState b = board({ "Long-Term Plans", "Brainstorm" }, CycVs(kBurn));
        b.battlefield.erase(std::remove_if(b.battlefield.begin(), b.battlefield.end(),
                                           [](const Permanent& p) { return p.controller_index == 1; }), b.battlefield.end());
        CHECK(CycVs(kBurn).TutorCandidates(b, 0, lp) == emr);
    }
    // The goldfish provider never admits it.
    CHECK(CycGold().TutorCandidates(board({ "Long-Term Plans", "Brainstorm" }, CycGold()), 0, lp) == emr);
}

TEST_CASE("WP-C1 MTG_DUEL_DELUGE_FETCH: the Tarn doctrine admits the black target for a live Deluge (e017 T2)")
{
    heurarm::Clear();
    const CardParams& tp = TdDef("Scalding Tarn").params;
    // e017's T2 shape: a Mountain out, Toxic Deluge + Ponder + Seething Song in hand (the Song is the second red: not
    // short), every Tarn target in the library. Against Enchanted Evening (Opalescence bodies: a creature deck).
    auto board = [&](const std::vector<std::string>& hand, const DecisionProvider& prov)
    {
        GameState s = DuelBoard(hand, 0, {});
        s.battlefield.clear();
        s.players[0].lands_played_this_turn = 0;
        TdPut(s, "Mountain", 60, 0);
        TdPut(s, "Temple Garden", 61, 1);
        int n = 810;
        for (const char* l : { "Steam Vents", "Watery Grave", "Blood Crypt", "Island", "Mountain", "Xander's Lounge" })
        { s.players[0].library.push_back(TdCard(l, n++)); }
        s.m_provider = &prov;
        return s;
    };
    auto search = [&](const DecisionProvider& prov, const GameState& s)
    { return prov.FetchSearchCandidates(s, 0, tp, prov.FetchCandidates(s, 0, tp)); };
    auto has = [](const std::vector<std::string>& v, const char* n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    const CycloneDuel& ee = CycVs(kEE);
    const GameState s = board({ "Toxic Deluge", "Ponder", "Seething Song" }, ee);
    const std::vector<std::string> off = [&]
    {
        TdArm _o(heurarm::DUEL_DELUGE_FETCH, 0);   // lever off (the default is ON since USER Q13)
        return search(ee, s);
    }();
    REQUIRE(!off.empty());
    CHECK(off.front() == "Steam Vents");
    CHECK_FALSE(has(off, "Watery Grave"));
    TdArm _a(heurarm::DUEL_DELUGE_FETCH, 1);
    std::vector<std::string> want = off;
    want.push_back("Watery Grave");   // the doctrine's first black target (blue over red: not short on red)
    CHECK(search(ee, s) == want);
    // Short on red (no Song): the black target is Blood Crypt.
    {
        const GameState r = board({ "Toxic Deluge", "Ponder" }, ee);
        const std::vector<std::string> got = search(ee, r);
        CHECK(has(got, "Blood Crypt"));
        CHECK_FALSE(has(got, "Watery Grave"));
    }
    // No Deluge in hand, a black land already held, or a black source out: unchanged.
    CHECK_FALSE(has(search(ee, board({ "Ponder", "Seething Song" }, ee)), "Watery Grave"));
    CHECK_FALSE(has(search(ee, board({ "Toxic Deluge", "Ponder", "Seething Song", "Blood Crypt" }, ee)), "Watery Grave"));
    {
        GameState b = board({ "Toxic Deluge", "Ponder", "Seething Song" }, ee);
        TdPut(b, "Watery Grave", 62, 0);
        // Compare with the lever OFF on THIS board, not with `off`: the Grave out pays Ponder's {U}, so the goldfish
        // doctrine's Lounge-idle test already changes its answer (Steam Vents + Xander's Lounge). The lever must add
        // nothing on top of that.
        std::vector<std::string> b_off;
        {
            TdArm _o(heurarm::DUEL_DELUGE_FETCH, 0);
            b_off = search(ee, b);
        }
        CHECK(search(ee, b) == b_off);
    }
    // Burn's profile with no creature out: Deluge DEAD -> unchanged.
    CHECK(search(CycVs(kBurn), board({ "Toxic Deluge", "Ponder", "Seething Song" }, CycVs(kBurn))) == off);
    // The goldfish provider: unchanged.
    CHECK(search(CycGold(), board({ "Toxic Deluge", "Ponder", "Seething Song" }, CycGold())) == off);
}

TEST_CASE("WP-C1 MTG_DUEL_DELUGE_CYCLE: the free cycler is re-admitted when a known-top Deluge faces a live board (C1ALL__006 R5)")
{
    heurarm::Clear();
    // C1ALL__006 R5's shape: two Cyclones + Street Wraith + Remand in hand, none out; a Ponder kept Toxic Deluge on top
    // (KNOWN); Enchanted Evening has animated bodies on the battlefield.
    auto board = [&](bool known, bool bodies, const DecisionProvider& prov)
    {
        GameState s = DuelBoard({ "Unpredictable Cyclone", "Unpredictable Cyclone", "Street Wraith", "Remand" }, 3, {});
        s.players[0].library = Library{};
        s.players[0].library.push_back(TdCard("Toxic Deluge", 880));
        for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(TdCard("Island", 881 + k)); }
        if (known) { s.players[0].library.NoteKnownAt(0); }
        if (bodies) { TdBody(s, 4, 500); TdBody(s, 4, 501); }
        s.m_provider = &prov;
        return s;
    };
    auto admits_wraith = [](const DecisionProvider& prov, const GameState& s)
    {
        std::vector<std::string> out, no;
        REQUIRE(prov.CycleSeedAdmissionSets(s, out, no));
        return std::find(no.begin(), no.end(), "Street Wraith") != no.end();
    };
    const CycloneDuel& ee = CycVs(kEE);
    // Lever OFF (=0; the default is ON since USER Q13): the goldfish rule ("keep Street Wraith for Cyclone") drops
    // the Wraith while a Cyclone is in hand.
    {
        TdArm _o(heurarm::DUEL_DELUGE_CYCLE, 0);
        CHECK_FALSE(admits_wraith(ee, board(true, true, ee)));
    }
    TdArm _a(heurarm::DUEL_DELUGE_CYCLE, 1);
    CHECK(admits_wraith(ee, board(true, true, ee)));
    // Not KNOWN on top (a blind search never reads the order), or no opposing creature: unchanged.
    CHECK_FALSE(admits_wraith(ee, board(false, true, ee)));
    CHECK_FALSE(admits_wraith(ee, board(true, false, ee)));
    // The goldfish provider: unchanged.
    CHECK_FALSE(admits_wraith(CycGold(), board(true, true, CycGold())));
}

TEST_CASE("Q13 MTG_DUEL_DELUGE_PUTBACK_GUARD: a Deluge castable now is not put back when only a wasted cycle would return it")
{
    heurarm::Clear();
    // Our main 1: three untapped Watery Graves ({2}{B} open), Merfolk with three Lords out (TOP). Hand: Cyclone, Street
    // Wraith (the cycler the rule keeps for the Cyclone), Toxic Deluge, Remand.
    auto board = [&](int active, bool cycler, bool tapped)
    {
        std::vector<std::string> hand = { "Unpredictable Cyclone", "Toxic Deluge", "Remand" };
        if (cycler) { hand.insert(hand.begin() + 1, "Street Wraith"); }
        GameState s = DuelBoard(hand, 3, { "Lord of Atlantis", "Lord of Atlantis", "Lord of Atlantis" });
        s.active_player_index = active;
        if (tapped) { for (Permanent& q : s.battlefield) { if (q.controller_index == 0) { q.tapped = true; } } }
        s.m_provider = &CycVs(kMer);
        return s;
    };
    auto need = [&](const GameState& g, const char* name)
    {
        CantripReadiness r;
        REQUIRE(ResolveProvider(g).CantripReadinessOf(g, 0, r));
        return r.keep_need[static_cast<std::size_t>(HandIndex(g, name))];
    };
    // The put-back of two hand cards (top first), scored by the Cyclone put-back scorer (lower = put back sooner).
    auto putback = [&](const GameState& g, const char* a, const char* b)
    {
        CantripReadiness r;
        REQUIRE(ResolveProvider(g).CantripReadinessOf(g, 0, r));
        TopDispositionView v;
        v.putback = true;
        v.n_removed = 2;
        v.removed[0] = HandIndex(g, a);
        v.removed[1] = HandIndex(g, b);
        v.top[0] = &g.players[0].hand[static_cast<std::size_t>(v.removed[0])];
        v.top[1] = &g.players[0].hand[static_cast<std::size_t>(v.removed[1])];
        v.n_top = 2;
        int score = 0;
        REQUIRE(ResolveProvider(g).ScoreTopDisposition(g, 0, r, v, score));
        return score;
    };
    const GameState s = board(0, true, false);
    // RANKS off: the goldfish dead rank (the guard amends RANKS and is inert without it).
    {
        TdArm _o(heurarm::DUEL_DELUGE_RANKS, 0);
        CHECK(need(s, "Toxic Deluge") < need(s, "Remand"));
    }
    TdArm _r(heurarm::DUEL_DELUGE_RANKS, 1);
    // RANKS on, guard live (the default): the Deluge keeps above the free cycler, and putting it back costs more than
    // putting the Wraith back.
    CHECK(need(s, "Toxic Deluge") > need(s, "Street Wraith"));
    CHECK(putback(s, "Toxic Deluge", "Remand") > putback(s, "Street Wraith", "Remand"));
    int guarded_score = putback(s, "Toxic Deluge", "Remand");
    {
        TdArm _g(heurarm::DUEL_DELUGE_PUTBACK_GUARD, 0);
        // Guard off: RANKS' TOP need (below the free cycler), and the cheaper put-back of the Deluge.
        CHECK(need(s, "Toxic Deluge") < need(s, "Street Wraith"));
        CHECK(putback(s, "Toxic Deluge", "Remand") < guarded_score);
    }
    const int top_need = [&] { TdArm _g(heurarm::DUEL_DELUGE_PUTBACK_GUARD, 0); return need(s, "Toxic Deluge"); }();
    // Not live: the opponent's turn (the next draw step returns it), no cycler to waste, or no mana to cast it now.
    CHECK(need(board(1, true, false), "Toxic Deluge") == top_need);
    CHECK(need(board(0, false, false), "Toxic Deluge") == top_need);
    CHECK(need(board(0, true, true), "Toxic Deluge") == top_need);
    // The goldfish provider never reads it.
    GameState g = s;
    g.m_provider = &CycGold();
    CHECK(need(g, "Toxic Deluge") < need(g, "Remand"));
}

TEST_CASE("Q13 MTG_DUEL_DELUGE_FETCH_KNOWN: a Deluge KNOWN within reach counts like one in hand for the Tarn's black target")
{
    heurarm::Clear();
    const CardParams& tp = TdDef("Scalding Tarn").params;
    // The FETCH test's e017 board, but the Deluge is in the LIBRARY at `pos` (known or not); hand: Ponder + Seething Song.
    auto board = [&](int pos, bool known, const DecisionProvider& prov)
    {
        GameState s = DuelBoard({ "Ponder", "Seething Song" }, 0, {});
        s.battlefield.clear();
        s.players[0].lands_played_this_turn = 0;
        TdPut(s, "Mountain", 60, 0);
        TdPut(s, "Temple Garden", 61, 1);
        s.players[0].library = Library{};
        int n = 810;
        std::vector<std::string> lib = { "Steam Vents", "Watery Grave", "Blood Crypt", "Island", "Mountain", "Xander's Lounge",
                                         "Island", "Island" };
        lib.insert(lib.begin() + pos, "Toxic Deluge");
        for (const std::string& l : lib) { s.players[0].library.push_back(TdCard(l, n++)); }
        if (known) { s.players[0].library.NoteKnownAt(static_cast<std::size_t>(pos)); }
        s.m_provider = &prov;
        return s;
    };
    auto grave = [&](const DecisionProvider& prov, const GameState& s)
    {
        const std::vector<std::string> v = prov.FetchSearchCandidates(s, 0, tp, prov.FetchCandidates(s, 0, tp));
        return std::find(v.begin(), v.end(), "Watery Grave") != v.end();
    };
    const CycloneDuel& ee = CycVs(kEE);
    // Reach: the next draw step (1) + Ponder's look (3) = the top 4.
    CHECK(CycloneDuel::DelugeReachDepth(board(1, true, ee), 0) == 4);
    // FETCH off: nothing.
    {
        TdArm _o(heurarm::DUEL_DELUGE_FETCH, 0);
        CHECK_FALSE(grave(ee, board(1, true, ee)));
    }
    TdArm _f(heurarm::DUEL_DELUGE_FETCH, 1);
    CHECK(grave(ee, board(1, true, ee)));
    CHECK(grave(ee, board(3, true, ee)));          // the last card Ponder can see
    CHECK_FALSE(grave(ee, board(4, true, ee)));    // beyond reach
    CHECK_FALSE(grave(ee, board(1, false, ee)));   // not KNOWN: a blind search never reads the order
    {
        TdArm _k(heurarm::DUEL_DELUGE_FETCH_KNOWN, 0);
        CHECK_FALSE(grave(ee, board(1, true, ee)));   // the hatch: a Deluge in hand only
    }
    // The goldfish provider: unchanged.
    CHECK_FALSE(grave(CycGold(), board(1, true, CycGold())));
}
