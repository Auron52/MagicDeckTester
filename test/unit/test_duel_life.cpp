// WP-L (2026-12-21): price own life in 1v1 duels (docs/design/duel-review-set1-plan.md, "Price own life against a
// life-pressure opponent"; Burn e172 / e186 vs Enchanted Evening died at -2 and 0 after 6 / 5 life spent on fetch +
// shock). Item 1: a fetched shock's pay / tapped answer is SEARCHED on a duel side (crack-on-play pin 0, the land-search
// pin's shock-tapped region), as a hand shock's is. Item 2: a duel side with a pain source arms the pain-aware payer.
// Item 3: the own-life tie-break lever (DuelBase::OwnLifeTieBreak, default ON since 2026-12-31, USER-ruled).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
void LoadCardsWpl()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefL(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card CardL(const std::string& name, int number)
{
    Card c = DefL(name).card;
    c.m_number = number;
    return c;
}
void AddPerm(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = CardL(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
struct BoolScope
{
    bool& f; bool saved;
    BoolScope(bool& flag, bool on) : f(flag), saved(flag) { f = on; }
    ~BoolScope() { f = saved; }
};
struct ArmScope
{
    heurarm::Arm saved;
    ArmScope(heurarm::Slot slot, bool on) : saved(heurarm::t_arm) { heurarm::t_arm[slot] = on ? 1 : 0; }
    ~ArmScope() { heurarm::t_arm = saved; }
};
GameState LifeBase(int life)
{
    LoadCardsWpl();
    static const GenericProvider gp;
    GameState s;
    s.m_provider          = &gp;
    s.active_player_index = 0;
    s.turn_number         = 2;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.own_death_live      = true;
    s.players[0].library.push_back(CardL("Forest", 900));
    s.players[0].library.push_back(CardL("Plains", 901));
    s.players[0].library.push_back(CardL("Temple Garden", 902));
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CardL("Calming Verse", 910 + k)); }
    return s;
}
// (fetch target, pin) of every enumerated plan that plays Windswept Heath from hand.
std::set<std::pair<std::string, int>> HeathOpts(const GameState& s)
{
    std::set<std::pair<std::string, int>> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (p.land_to_play == "Windswept Heath") { out.insert({ p.fetch_target, p.rad_mode }); } }
    return out;
}
}   // namespace

TEST_CASE("WP-L 1: a fetched shock enters tapped when the crack's searched answer says so (crack-on-play pin)")
{
    LoadCardsWpl();
    const CardParams& heath = DefL("Windswept Heath").params;
    {   // goldfish: own death not live -> the engine rule (pay) whatever the pin says
        GameState g = LifeBase(20);
        g.own_death_live = false;
        PerformFetch(g, 0, heath, "Temple Garden", LandEntryTap::Natural, /*shock_tapped=*/true);
        REQUIRE_FALSE(g.battlefield.empty());
        CHECK_FALSE(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 17);
    }
    BoolScope duel(duelhook::t_land_life, true);
    {   // duel, TAPPED answer: only the fetch's 1 life
        GameState g = LifeBase(20);
        PerformFetch(g, 0, heath, "Temple Garden", LandEntryTap::Natural, /*shock_tapped=*/true);
        REQUIRE_FALSE(g.battlefield.empty());
        CHECK(g.battlefield.back().card.m_name.str() == "Temple Garden");
        CHECK(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 19);
    }
    {   // duel, the PAY answer (unpinned): untapped, 1 + 2 life
        GameState g = LifeBase(20);
        PerformFetch(g, 0, heath, "Temple Garden");
        CHECK_FALSE(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 17);
    }
    {   // lever off (the A/B control arm): the engine rule again
        ArmScope off(heurarm::DUEL_FETCHED_SHOCK, false);
        GameState g = LifeBase(20);
        PerformFetch(g, 0, heath, "Temple Garden", LandEntryTap::Natural, /*shock_tapped=*/true);
        CHECK_FALSE(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 17);
    }
    {   // a basic is never affected by the pin
        GameState g = LifeBase(20);
        PerformFetch(g, 0, heath, "Forest", LandEntryTap::Natural, /*shock_tapped=*/true);
        CHECK_FALSE(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 19);
    }
}

TEST_CASE("WP-L 1: the crack-on-play offers the fetched shock's TAPPED answer beside the paid one on a duel side")
{
    // Exploration open (an extra drop with a land left in hand): DuelLandTimingFold keeps every crack, so both answers
    // of the Temple Garden crack reach the search.
    auto exploration = [](GameState& s)
    {
        s.players[0].hand.push_back(CardL("Windswept Heath", 70));
        s.players[0].hand.push_back(CardL("Forest", 72));
        s.deck_has_static_land_drops = true;
        AddPerm(s, "Exploration", 75);
        s.players[0].bonus_land_drops_this_turn = 1;
    };
    {   // goldfish: no pin-0 variant (the always-pay fold stays, see FetchedShockTapChoiceLive)
        GameState s = LifeBase(20);
        exploration(s);
        for (const auto& o : HeathOpts(s)) { CHECK(o.second == -1); }
    }
    BoolScope duel(duelhook::t_land_life, true);
    {
        GameState s = LifeBase(20);
        exploration(s);
        const auto o = HeathOpts(s);
        CHECK(o.count({ "Temple Garden", -1 }) == 1);
        CHECK(o.count({ "Temple Garden", 0 }) == 1);
        CHECK(o.count({ "Forest", 0 }) == 0);   // a basic has no answer to search
    }
    {   // at 4 life the crack's 1 leaves 3: still a choice; at 3 life it leaves 2 -- paying would kill, no TAPPED twin
        GameState s = LifeBase(4);
        exploration(s);
        CHECK(HeathOpts(s).count({ "Temple Garden", 0 }) == 1);
        GameState t = LifeBase(3);
        exploration(t);
        CHECK(HeathOpts(t).count({ "Temple Garden", 0 }) == 0);
    }
    {   // lever off: no TAPPED twin
        ArmScope off(heurarm::DUEL_FETCHED_SHOCK, false);
        GameState s = LifeBase(20);
        exploration(s);
        CHECK(HeathOpts(s).count({ "Temple Garden", 0 }) == 0);
    }
    {   // Utopia Sprawl ({G}) and no other green source: the line needs the Garden's MANA now, so only the PAID crack
        // survives the timing fold (the TAPPED crack casts nothing -- the held fetch's line)
        GameState s = LifeBase(20);
        s.players[0].hand.push_back(CardL("Windswept Heath", 70));
        s.players[0].hand.push_back(CardL("Utopia Sprawl", 73));
        const auto o = HeathOpts(s);
        CHECK(o.count({ "Temple Garden", -1 }) == 1);
        CHECK(o.count({ "Temple Garden", 0 }) == 0);
        CHECK(o.count({ "", -1 }) == 1);   // the held fetch
    }
}

TEST_CASE("WP-L 1: a held fetch's land-search pin carries the fetched shock's TAPPED answer (duel region)")
{
    GameState s = LifeBase(20);
    AddPerm(s, "Windswept Heath", 60);
    const LandSearchSpec spec = LandSearchSpecOf(DefL("Windswept Heath").params);
    {   // goldfish: no region (the pin space is exactly the old one)
        const landsearchmemo::Slot& ms = LandSearchMemoSlot(s, 0, spec);
        CHECK(LandSearchExtendedWidth(ms) == LandSearchShockRegionBase(ms));
    }
    BoolScope duel(duelhook::t_land_life, true);
    const landsearchmemo::Slot& ms = LandSearchMemoSlot(s, 0, spec);
    REQUIRE(ms.shock_picks.size() == 1);
    const int garden = ms.shock_picks.front();
    REQUIRE(ms.picks[static_cast<std::size_t>(garden)].front() == "Temple Garden");
    const int base = LandSearchShockRegionBase(ms);
    CHECK(LandSearchExtendedWidth(ms) == base + 1);
    const LandSearchPinPick tap = LandSearchPinDecode(ms, base);
    CHECK(tap.pick == garden);
    CHECK(tap.shock_tapped);
    const LandSearchPinPick pay = LandSearchPinDecode(ms, garden);
    CHECK(pay.pick == garden);
    CHECK_FALSE(pay.shock_tapped);
    CHECK(LandSearchShockEntryLive(s, ms, spec, 0, /*life_cost=*/1));
    {   // the TAPPED pin: the Garden enters tapped, nothing paid (the activation's own life is its cost, not this)
        GameState g = s;
        PerformLandSearch(g, 0, spec, "Windswept Heath", base);
        CHECK(g.battlefield.back().card.m_name.str() == "Temple Garden");
        CHECK(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 20);
    }
    {   // the pick's own pin: the engine rule, paid
        GameState g = s;
        PerformLandSearch(g, 0, spec, "Windswept Heath", garden);
        CHECK(g.battlefield.back().card.m_name.str() == "Temple Garden");
        CHECK_FALSE(g.battlefield.back().tapped);
        CHECK(g.players[0].life == 18);
    }
    {   // at 3 life the activation's 1 leaves 2: the TAPPED entry is not a choice any more (not fanned)
        GameState g = LifeBase(3);
        AddPerm(g, "Windswept Heath", 60);
        CHECK_FALSE(LandSearchShockEntryLive(g, LandSearchMemoSlot(g, 0, spec), spec, 0, /*life_cost=*/1));
    }
}

TEST_CASE("WP-L 1: a held fetch's crack-first roots search both answers of a fetched shock")
{
    // Exploration open after the Forest drop (Plains left in hand), Utopia Sprawl castable off the Forest: the roots
    // "crack the held Heath into Temple Garden, then play Forest + cast Sprawl" exist in the paid AND the tapped form
    // (the open drop keeps both: the continuation may want the Garden's mana).
    BoolScope duel(duelhook::t_land_life, true);
    GameState s = LifeBase(20);
    AddPerm(s, "Windswept Heath", 60);
    AddPerm(s, "Exploration", 75);
    s.deck_has_static_land_drops = true;
    s.deck_has_land_search = true;
    s.players[0].bonus_land_drops_this_turn = 1;
    s.players[0].hand.push_back(CardL("Forest", 72));
    s.players[0].hand.push_back(CardL("Plains", 74));
    s.players[0].hand.push_back(CardL("Utopia Sprawl", 73));
    const LandSearchSpec spec = LandSearchSpecOf(DefL("Windswept Heath").params);
    const landsearchmemo::Slot& ms = LandSearchMemoSlot(s, 0, spec);
    REQUIRE(ms.shock_picks.size() == 1);
    const int garden = ms.shock_picks.front();
    const int base = LandSearchShockRegionBase(ms);
    bool paid = false, tapped = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (p.actions.empty() || p.actions.front().card_name.str() != "Windswept Heath") { continue; }
        if ((TurnSolver::LandSearchActFirstMask(p.land_search_act_slot) & 1) == 0) { continue; }
        const int pin0 = p.land_search_pins.empty() ? -1 : p.land_search_pins.front();
        if (pin0 == base) { tapped = true; }
        if (pin0 == garden || (garden == 0 && pin0 == -1)) { paid = true; }
    }
    CHECK(paid);
    CHECK(tapped);
}

TEST_CASE("WP-L 2: a duel side with a pain source arms the pain-aware payer; goldfish and the control arm do not")
{
    LoadCardsWpl();
    GameState s = LifeBase(20);
    CHECK_FALSE(duel::OwnListArmsPainPay(s));
    s.players[0].library.push_back(CardL("Waterlogged Grove", 920));
    CHECK(duel::OwnListArmsPainPay(s));
    {
        ArmScope off(heurarm::DUEL_PAIN_PAY, false);
        CHECK_FALSE(duel::OwnListArmsPainPay(s));
    }
    {
        GameState d = s;
        d.dmg_events_armed = false;
        duel::PrepareDuelState(d);
        CHECK(d.dmg_events_armed);
        CHECK(d.own_death_live);
    }
    {   // the armed payer takes the painless pair for {G}{U} out of Forest / Island / Waterlogged Grove
        GameState d = s;
        d.players[0].library = Library{};
        AddPerm(d, "Waterlogged Grove", 61);
        AddPerm(d, "Forest", 62);
        AddPerm(d, "Island", 63);
        duel::PrepareDuelState(d);
        REQUIRE(d.dmg_events_armed);
        ManaCost c;
        c.green = 1;
        c.blue = 1;
        REQUIRE(TapForCostShared(d, c, /*for_creature=*/false, nullptr, true));
        CHECK(d.players[0].life == 20);
        for (const Permanent& p : d.battlefield)
        { if (p.card.m_name.str() == "Waterlogged Grove") { CHECK_FALSE(p.tapped); } }
    }
}

TEST_CASE("WP-L 3: the own-life tie-break is live only on a duel side facing life pressure with the lever on")
{
    LoadCardsWpl();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const DecisionProvider& gold = DetectDecisionProvider(ee);
    duelprov::OpponentProfile calm, burn;
    burn.pressures_life = true;
    const DecisionProvider* d_calm = duelprov::DuelProviderFor(gold, calm);
    const DecisionProvider* d_burn = duelprov::DuelProviderFor(gold, burn);
    REQUIRE(d_calm != nullptr);
    REQUIRE(d_burn != nullptr);
    GameState s = LifeBase(20);
    CHECK_FALSE(gold.OwnLifeTieBreak(s));
    CHECK(d_burn->OwnLifeTieBreak(s));         // DEFAULT ON (USER-ruled 2026-12-31)
    CHECK_FALSE(d_calm->OwnLifeTieBreak(s));
    {
        ArmScope off(heurarm::DUEL_LIFE_TIE, false);
        CHECK_FALSE(d_burn->OwnLifeTieBreak(s));
    }
    ArmScope on(heurarm::DUEL_LIFE_TIE, true);
    CHECK(d_burn->OwnLifeTieBreak(s));
    CHECK_FALSE(d_calm->OwnLifeTieBreak(s));
    CHECK_FALSE(gold.OwnLifeTieBreak(s));
}
