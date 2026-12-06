// WELLWISHER ELVES onboarding (2026-12-06, docs/design/analysis-Wellwisher Elves.md): the three new cards, each
// checked in BOTH worlds -- the rollout (TurnSolver::ApplyPlan / RolloutSimulateCombat) and the real executor (a
// committed plan run by AIEngine::TakeTurn / GameEngine::CombatPhase) -- from the SAME enumerated plan or board, so
// the search can only predict what the game does. Plus the deck's routing (WellwisherElvesProvider, a thin deck over
// the shared ElvesBaseProvider) and the base's shared hooks answering identically for both decks.
//
//  1. IMPERIOUS PERFECT: the +1/+1 lord ("other"); "{G}, {T}: create a 1/1 green Elf Warrior" is a SEARCHED plan
//     action (TapForTokenPay) beside the plan that does not activate -- never auto-taken -- and is not offered while
//     Perfect is summoning-sick; the token is an Elf (lords, Priest's count) and enters sick.
//  2. DWYNEN, GILT-LEAF DAEN: the lord; "whenever Dwynen attacks, gain 1 life for each attacking Elf you control"
//     (Dwynen included, non-attackers and non-Elves not), in both combat worlds.
//  3. PELT COLLECTOR: a counter when ANOTHER creature we control enters with GREATER power (equal does not count);
//     trample at three counters.
//  4. ROUTING + the shared base's hooks.
//  5. PERFECT'S TOKEN, THEN THE SCALED DORK: the token (made in the trailing pass, after every cast) presents a NEW
//     site-9 key beside an untapped Priest / Archdruid (kActScaledDorkTokens), so the rest of the main re-plans against
//     the grown yield -- the 8-mana line that needs the token's extra mana is found in both worlds and by a search turn (unbudgeted and budgeted).
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace {
const CardDefinition& WD(const std::string& name)
{
    static const bool loaded = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card WCard(const std::string& name, int id) { Card c = WD(name).card; c.m_number = id; return c; }
int WPut(GameState& s, const std::string& name, int id, bool tapped = false, bool sick = false)
{
    Permanent p; p.card = WCard(name, id); p.controller_index = 0; p.owner_index = 0;
    p.tapped = tapped; p.entered_this_turn = sick; s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void WHand(GameState& s, const std::string& name, int id) { s.players[0].hand.push_back(WCard(name, id)); }
void WForests(GameState& s, int n, int first = 100) { for (int i = 0; i < n; ++i) { WPut(s, "Forest", first + i); } }
GameState WBase()
{
    GameState s; s.active_player_index = 0; s.turn_number = 5; s.game_seed = 4711;
    s.players[0].life = 20; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop in these boards
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(WCard("Forest", 900 + i)); }
    return s;
}
const Permanent* WN(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
int WPow(const GameState& s, int num) { const Permanent* p = WN(s, num); REQUIRE(p != nullptr); return CombatPowerOf(*p, s); }
int WTokens(const GameState& s)
{ int n = 0; for (const Permanent& p : s.battlefield) { n += (p.is_token && p.controller_index == 0) ? 1 : 0; } return n; }
const Permanent* WFirstToken(const GameState& s)
{
    for (const Permanent& p : s.battlefield) { if (p.is_token && p.controller_index == 0) { return &p; } }
    return nullptr;
}
bool HasTokenAct(const TurnSolver::Plan& p, int src)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [src](const Action& a)
    { return a.kind == Action::Kind::TapForTokenPay && a.sac_source_id == src; });
}
struct WWorlds
{
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };
    GameState  roll;
    GameState  exec;
    void Run(const GameState& s, const TurnSolver::Plan& plan)
    {
        roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        MtgTestSeam::CommitPhasePlan(eng, plan, true);
        exec = s;
        eng.TakeTurn(exec, true, [this](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    }
};
}   // namespace

// ---- 1. IMPERIOUS PERFECT ----------------------------------------------------------------------------------------

TEST_CASE("Imperious Perfect: other Elves get +1/+1, Perfect itself does not")
{
    GameState s = WBase();
    WPut(s, "Imperious Perfect", 1);
    WPut(s, "Llanowar Elves", 2);
    CHECK(WPow(s, 1) == 2);   // printed 2/2, no self bonus ("other")
    CHECK(WPow(s, 2) == 2);   // 1/1 + 1
}

TEST_CASE("Imperious Perfect: the {G},{T} token is a SEARCHED plan action beside not activating; both worlds agree")
{
    GameState s = WBase();
    WForests(s, 1);
    WPut(s, "Imperious Perfect", 1);
    WPut(s, "Priest of Titania", 2);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto with = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return p.actions.size() == 1 && HasTokenAct(p, 1); });
    REQUIRE(with != plans.end());
    // Not an auto-pick: a plan that does NOT activate is on the same menu (the idle pass is appended by the hosts;
    // the enumerator itself must offer a non-activating alternative only when another action exists -- here none,
    // so the activation's own presence as ONE option among the host's menu is the searched shape).
    CHECK(std::none_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return std::count_if(p.actions.begin(), p.actions.end(), [](const Action& a)
             { return a.kind == Action::Kind::TapForTokenPay; }) > 1; }));
    WWorlds w;
    w.Run(s, *with);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        REQUIRE(WTokens(*g) == 1);
        const Permanent* t = WFirstToken(*g);
        REQUIRE(t != nullptr);
        CHECK(CardHasSubtype(t->card, "Elf"));
        CHECK(CardHasSubtype(t->card, "Warrior"));
        CHECK(t->card.HasColor(Color::Green));
        CHECK(t->entered_this_turn);                      // summoning-sick
        CHECK(CombatPowerOf(*t, *g) == 2);                // 1/1 + Perfect's lord
        CHECK(WN(*g, 1)->tapped);                         // the {T}
        CHECK(ScaledDorkCount(*g, 0, WD("Priest of Titania")) == 3);   // Perfect, Priest, the token: all Elves
    }
}

TEST_CASE("Imperious Perfect: not offered while summoning-sick, nor without {G}")
{
    {
        GameState s = WBase();
        WForests(s, 1);
        WPut(s, "Imperious Perfect", 1, /*tapped=*/false, /*sick=*/true);
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { CHECK_FALSE(HasTokenAct(p, 1)); }
    }
    {
        GameState s = WBase();
        WPut(s, "Forest", 100, /*tapped=*/true);
        WPut(s, "Imperious Perfect", 1);
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { CHECK_FALSE(HasTokenAct(p, 1)); }
    }
}

TEST_CASE("Imperious Perfect: the activation is an OPTION -- the same cast with and without it are both enumerated")
{
    GameState s = WBase();
    WForests(s, 2);
    WPut(s, "Imperious Perfect", 1);
    WHand(s, "Llanowar Elves", 20);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    auto casts_llanowar = [](const TurnSolver::Plan& p)
    {
        return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Llanowar Elves"; });
    };
    CHECK(std::any_of(plans.begin(), plans.end(), [&](const TurnSolver::Plan& p)
    { return casts_llanowar(p) && HasTokenAct(p, 1); }));
    CHECK(std::any_of(plans.begin(), plans.end(), [&](const TurnSolver::Plan& p)
    { return casts_llanowar(p) && !HasTokenAct(p, 1); }));
}

// ---- 2. DWYNEN, GILT-LEAF DAEN -----------------------------------------------------------------------------------

TEST_CASE("Dwynen: other Elf creatures get +1/+1; Dwynen is a 3/4 with reach")
{
    GameState s = WBase();
    WPut(s, "Dwynen, Gilt-Leaf Daen", 1);
    WPut(s, "Llanowar Elves", 2);
    CHECK(WPow(s, 1) == 3);
    CHECK(WPow(s, 2) == 2);
    CHECK(WN(s, 1)->card.HasKeyword(Keyword::Reach));
    CHECK(WN(s, 1)->card.HasSupertype(Supertype::Legendary));
}

TEST_CASE("Dwynen: the attack trigger gains 1 per ATTACKING Elf we control (itself included) -- the shared helper")
{
    GameState s = WBase();
    const int dw = WPut(s, "Dwynen, Gilt-Leaf Daen", 1);
    const int e1 = WPut(s, "Llanowar Elves", 2);
    WPut(s, "Llanowar Elves", 3);                 // does not attack: not counted
    const int bear = WPut(s, "Vexing Shusher", 4); // attacks, but is no Elf
    std::vector<int> atk{ dw, e1, bear };
    ApplyAttackLifegainTeamPump(s, 0, atk);
    CHECK(s.players[0].life == 22);
    CHECK(s.players[0].life_gained_this_turn == 2);
    // No Dwynen among the attackers: no trigger.
    GameState t = WBase();
    WPut(t, "Dwynen, Gilt-Leaf Daen", 1);
    const int e2 = WPut(t, "Llanowar Elves", 2);
    std::vector<int> atk2{ e2 };
    ApplyAttackLifegainTeamPump(t, 0, atk2);
    CHECK(t.players[0].life == 20);
}

TEST_CASE("Dwynen: both combat worlds gain the same life (rollout SimulateCombat, executor GameEngine::CombatPhase)")
{
    GameState s = WBase();
    WPut(s, "Dwynen, Gilt-Leaf Daen", 1);
    WPut(s, "Llanowar Elves", 2);
    WPut(s, "Imperious Perfect", 3);
    GameState roll = s;
    RolloutSimulateCombat(roll);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine ge(eng);
    GameState exec = s;
    MtgTestSeam::GeCombatPhase(ge, exec);
    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        CHECK(g->players[0].life == 23);           // three attacking Elves
        CHECK(g->players[1].life == 20 - (4 + 3 + 3));   // Dwynen 3+1 (Perfect), Llanowar 1+2, Perfect 2+1
    }
}

// ---- 3. PELT COLLECTOR -------------------------------------------------------------------------------------------

TEST_CASE("Pelt Collector: a counter only when ANOTHER creature we control enters with GREATER power, both worlds")
{
    GameState s = WBase();
    WForests(s, 3);
    WPut(s, "Pelt Collector", 1);
    WHand(s, "Imperious Perfect", 20);   // a 2/2 entering vs Pelt's 1/1 (+1 from Perfect once it is out = 2/2)
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto cast = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    {
        return p.actions.size() == 1 && p.actions[0].kind == Action::Kind::CastFromHand
            && p.actions[0].card_name.str() == "Imperious Perfect";
    });
    REQUIRE(cast != plans.end());
    WWorlds w;
    w.Run(s, *cast);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        // Perfect enters a 2/2; Pelt is a 1/1 + Perfect's lord = 2/2 as the watcher reads it -> NOT greater.
        CHECK(PlusCountersOn(*WN(*g, 1)) == 0);
    }
}

TEST_CASE("Pelt Collector: a 3-power Dwynen entering puts a counter on it, in BOTH worlds")
{
    GameState s = WBase();
    WForests(s, 4);
    WPut(s, "Pelt Collector", 1);
    WHand(s, "Dwynen, Gilt-Leaf Daen", 20);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto cast = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    {
        return p.actions.size() == 1 && p.actions[0].kind == Action::Kind::CastFromHand
            && p.actions[0].card_name.str() == "Dwynen, Gilt-Leaf Daen";
    });
    REQUIRE(cast != plans.end());
    WWorlds w;
    w.Run(s, *cast);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        // Dwynen 3 > Pelt 1/1 + Dwynen's lord = 2 -> one counter; Pelt is then 3/3.
        CHECK(PlusCountersOn(*WN(*g, 1)) == 1);
        CHECK(WPow(*g, 1) == 3);
    }
}

TEST_CASE("Pelt Collector: a bigger entrant adds one counter; equal and token entrants do not; trample at three")
{
    GameState s = WBase();
    const int pelt = WPut(s, "Pelt Collector", 1);
    // A 2/2 non-Elf entering: greater (2 > 1).
    WPut(s, "Vexing Shusher", 2);
    FireCreatureEnterWatchers(s, 0, static_cast<int>(s.battlefield.size()) - 1);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(pelt)]) == 1);
    // Another 2/2: equal now (Pelt is 2/2) -> nothing.
    WPut(s, "Vexing Shusher", 3);
    FireCreatureEnterWatchers(s, 0, static_cast<int>(s.battlefield.size()) - 1);
    CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(pelt)]) == 1);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(pelt)].card.HasKeyword(Keyword::Trample));
    // An opponent's creature never counts ("you control").
    {
        Permanent o; o.card = WCard("Allosaurus Shepherd", 4); o.controller_index = 1; o.owner_index = 1;
        s.battlefield.push_back(o);
        FireCreatureEnterWatchers(s, 1, static_cast<int>(s.battlefield.size()) - 1);
        CHECK(PlusCountersOn(s.battlefield[static_cast<std::size_t>(pelt)]) == 1);
    }
    // Two more counters (direct) -> three -> trample; the chokepoint toggles the keyword.
    AddPlusCounters(s.battlefield[static_cast<std::size_t>(pelt)], 2);
    CHECK(s.battlefield[static_cast<std::size_t>(pelt)].card.HasKeyword(Keyword::Trample));
}

// ---- 4. ROUTING + THE SHARED BASE ------------------------------------------------------------------------------

TEST_CASE("Wellwisher Elves routes to WellwisherElvesProvider; decks/Elves still to ElvesProvider; both share the base")
{
    (void)WD("Forest");
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const fs::path ww = root / "Wellwisher Elves" / "Wellwisher Elves.cod";
    const fs::path el = root / "Elves" / "Elves.cod";
    REQUIRE(fs::exists(ww));
    REQUIRE(fs::exists(el));
    const DecisionProvider& pw = SelectDecisionProvider(DeckLoader::LoadFromFile(ww.string()));
    const DecisionProvider& pe = SelectDecisionProvider(DeckLoader::LoadFromFile(el.string()));
    CHECK(std::string(pw.Name()) == "WellwisherElves");
    CHECK(std::string(pe.Name()) == "Elves");
    CHECK(dynamic_cast<const ElvesBaseProvider*>(&pw) != nullptr);
    CHECK(dynamic_cast<const ElvesBaseProvider*>(&pe) != nullptr);
    CHECK(dynamic_cast<const WellwisherElvesProvider*>(&pw) != nullptr);
    CHECK(dynamic_cast<const DeckProvider&>(pw).Certificate().state == CertState::NotAssessed);
}

TEST_CASE("Discard buckets: Wellwisher Elves' own classification -- Pelt Collector is a rank-1 threat, not a plain body")
{
    const WellwisherElvesProvider ww;
    const ElvesProvider el;
    CHECK(ww.DiscardThreatValue(WD("Pelt Collector")) == 1);
    CHECK(el.DiscardThreatValue(WD("Pelt Collector")) == 0);          // decks/Elves' reading is untouched
    for (const char* n : { "Imperious Perfect", "Dwynen, Gilt-Leaf Daen" })
    { CHECK(ww.DiscardThreatValue(WD(n)) == 3); CHECK_FALSE(ww.DiscardScalingThreat(WD(n))); }
    for (const char* n : { "Wellwisher", "Reclamation Sage", "Taunting Elf" }) { CHECK(ww.DiscardThreatValue(WD(n)) == 0); }
    CHECK(ww.DiscardScalingThreat(WD("Genesis Wave")));
    // A cleanup with a sink in hand sheds the plain bodies first: Taunting Elf before Pelt Collector here, while the
    // decks/Elves reading (both plain bodies, the later copy first) sheds Pelt Collector first.
    GameState s = WBase();
    WForests(s, 2);
    WHand(s, "Taunting Elf", 20);
    WHand(s, "Genesis Wave", 21);
    for (int i = 0; i < 5; ++i) { WHand(s, "Forest", 30 + i); }
    WHand(s, "Pelt Collector", 22);
    const std::vector<int> w = ww.CleanupDiscardCandidates(s, nullptr);
    const std::vector<int> e = el.CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(w.empty());
    REQUIRE_FALSE(e.empty());
    CHECK(s.players[0].hand[static_cast<std::size_t>(w.front())].m_name.str() == "Taunting Elf");
    CHECK(s.players[0].hand[static_cast<std::size_t>(e.front())].m_name.str() == "Pelt Collector");
}

// ---- 4b. WELLWISHER'S LIFEGAIN TAP: a SOUND fold out of the autonomous menu (Stage 5, MTG_WWELVES_WELLWISHER_FOLD) --
// Nothing in this list reads our life, so "{T}: gain 1 life per Elf" only forfeits Wellwisher's attack. The provider
// refuses it for the search / rollout / d0 runner (CollectActions' tail); the generic menu (and human play) keep it.
namespace {
bool HasLifeTap(const TurnSolver::Plan& p)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
    { return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapLifegain; });
}
}   // namespace

TEST_CASE("Wellwisher's life tap: offered on the generic menu, folded by WellwisherElvesProvider, kept by ElvesProvider")
{
    GameState s = WBase();
    WForests(s, 1);
    WPut(s, "Wellwisher", 1);
    WPut(s, "Llanowar Elves", 2);
    WHand(s, "Pelt Collector", 20);
    // Generic provider (no deck provider on the state): the activation is a real option.
    const std::vector<TurnSolver::Plan> gen = TurnSolver::EnumerateMainPlans(s, true);
    REQUIRE(std::any_of(gen.begin(), gen.end(), HasLifeTap));
    const WellwisherElvesProvider ww;
    const ElvesProvider el;
    CHECK(ww.RestrictsCollectedActions());
    CHECK_FALSE(el.RestrictsCollectedActions());
    for (const TurnSolver::Plan& p : gen)
    {
        for (const Action& a : p.actions)
        {
            const bool life_tap = a.kind == Action::Kind::ActivatePermAbility
                               && a.ability_mode == Action::AbilityMode::TapLifegain;
            CHECK(ww.CollectedActionAllowed(s, a, true) == !life_tap);
            CHECK(ww.CollectedActionAllowed(s, a, false) == !life_tap);
            CHECK(el.CollectedActionAllowed(s, a, true));
        }
    }
    // Routed through the state's provider: the search's own menu never holds the tap, and the other plans survive
    // (the Pelt Collector cast, the idle-able land-only board).
    GameState r = s;
    r.m_provider = &ww;
    const std::vector<TurnSolver::Plan> folded = TurnSolver::EnumerateMainPlans(r, true);
    CHECK(std::none_of(folded.begin(), folded.end(), HasLifeTap));
    CHECK(std::any_of(folded.begin(), folded.end(), [](const TurnSolver::Plan& p)
    { return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
             { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Pelt Collector"; }); }));
}

// ---- 5. PERFECT'S TOKEN, THEN THE SCALED DORK (site 9, kActScaledDorkTokens) ------------------------------------
// The token is made in the TRAILING activation pass, after every cast of the plan, so before 2026-12-06 nothing could
// spend what it adds to Priest of Titania / Elvish Archdruid in the same main: "token, then tap both dorks for one more
// each" was unfindable at ANY budget. The board below makes 7 mana without the token and 8 with it (the Forest pays
// the {G}; Priest counts Perfect, Priest, Archdruid + the token; Archdruid the same Elves we control), and the hand's
// Craterhoof Behemoth costs 8.
namespace {
GameState WTokenDorkBoard(bool hoof)
{
    GameState s = WBase();
    WForests(s, 1);
    WPut(s, "Imperious Perfect", 1);
    WPut(s, "Priest of Titania", 2);
    WPut(s, "Elvish Archdruid", 3);
    if (hoof) { WHand(s, "Craterhoof Behemoth", 20); }
    return s;
}
bool OnlyTokenAct(const TurnSolver::Plan& p)
{ return p.actions.size() == 1 && HasTokenAct(p, 1) && p.land_to_play.empty(); }
bool WHas(const GameState& s, const char* name)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(), [name](const Permanent& p)
    { return p.controller_index == 0 && p.card.m_name.str() == name; });
}
}   // namespace

TEST_CASE("Perfect's token beside an untapped scaled dork is a NEW site-9 key; a cast, a tapped dork, a declined tap are not")
{
    const GameState s = WTokenDorkBoard(false);
    const std::vector<uint64_t> pre = TurnSolver::SnapshotActivatableAbilities(s);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(s, pre));

    // The token arrives (the real activation, applied without a continuation): the dorks' yield grew by a token.
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto tok = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return OnlyTokenAct(p) && p.bp_choice < 0; });
    REQUIRE(tok != plans.end());
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *tok) & (1 << 9)) != 0);   // the wave-0 mark
    GameState t = s;
    {
        TurnSolver::Plan line = *tok;
        line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true;   // no continuation
        TurnSolver::ApplyPlan(t, line, true);
    }
    REQUIRE(WTokens(t) == 1);
    CHECK_FALSE(WN(t, 2)->tapped);
    CHECK_FALSE(WN(t, 3)->tapped);
    CHECK(TurnSolver::PostEntryActivationPending(t, pre));            // re-plan the rest of the main
    // A token already there when the plan started, and no new one: the same key (a declined tap is never re-opened).
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(t, TurnSolver::SnapshotActivatableAbilities(t)));
    // Both dorks tapped: nothing new to spend.
    GameState u = t;
    for (Permanent& p : u.battlefield) { if (p.card.m_number == 2 || p.card.m_number == 3) { p.tapped = true; } }
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(u, pre));
    // A CAST Elf grows the same dorks, but a cast is the enumeration credit's business (ScanDorkGrowthGroups): no key.
    GameState v = s;
    WPut(v, "Llanowar Elves", 50, /*tapped=*/false, /*sick=*/true);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(v, pre));
    // No scaled dork on the board: the plan holding the activation is not marked.
    GameState w = WBase();
    WForests(w, 1);
    WPut(w, "Imperious Perfect", 1);
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(w, true))
    { if (OnlyTokenAct(p) && p.bp_choice < 0) { CHECK((TurnSolver::PlanOpensBreakpointForTest(w, p) & (1 << 9)) == 0); } }
}

TEST_CASE("Perfect's token, THEN Priest + Archdruid for one more each: the 8-mana Craterhoof is FOUND, in both worlds")
{
    const GameState s = WTokenDorkBoard(true);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    auto casts_hoof = [](const TurnSolver::Plan& p)
    {
        return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Craterhoof Behemoth"; });
    };
    // 7 mana without the token: no plan casts the Hoof directly.
    CHECK(std::none_of(plans.begin(), plans.end(), casts_hoof));
    // "Do nothing more" stays on the menu: the token plan WITHOUT a continuation (the base) is offered.
    CHECK(std::any_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return OnlyTokenAct(p) && p.bp_choice < 0; }));
    // A site-9 variant of the token plan casts the Hoof off the grown dorks -- the rollout and the executor agree.
    int found = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!OnlyTokenAct(p) || p.bp_choice < 0) { continue; }
        WWorlds w;
        w.Run(s, p);
        const bool ro = WHas(w.roll, "Craterhoof Behemoth");
        const bool ex = WHas(w.exec, "Craterhoof Behemoth");
        CHECK(ro == ex);
        if (ro && ex)
        {
            ++found;
            CHECK(WTokens(w.roll) == 1);
            CHECK(WTokens(w.exec) == 1);
        }
    }
    CHECK(found >= 1);
}

TEST_CASE("Perfect's token then the dorks: a search turn takes the line (token, then the lethal Craterhoof), unbudgeted and budgeted")
{
    for (const auto& [depth, budget] : { std::pair<int, int>{ 2, 0 }, std::pair<int, int>{ 3, 20 } })
    {
        INFO("depth " << depth << " budget " << budget);
        GameState s = WTokenDorkBoard(true);
        s.players[1].life = 10;   // the hasty Hoof (5/5 + five creatures) kills THIS turn; nothing else does
        AIEngine eng(MulliganProfile::DefaultProfile(), depth, budget);
        GameEngine ge(eng);
        eng.TakeTurn(s, true, [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
        CHECK(WHas(s, "Craterhoof Behemoth"));
        CHECK(WTokens(s) == 1);
    }
}

// ---- 6. WIREWOOD LODGE x IMPERIOUS PERFECT: THE RETOKEN UNTAP (2026-12-06) --------------------------------------
// USER 2026-12-06: "That's a good point on the Perfect with Wirewood lodge. That is likely a case we should actually
// support." The Lodge's auto-target untap picks the highest MANA yield and Perfect yields 0, so "token, untap Perfect,
// token again" was unfindable at any budget. The retoken variant (UntapCreature with sac_victim_id = the tap-token Elf)
// untaps THAT Elf and fires its token; it runs last in the trailing pass (TurnSolver::TrailingRetokenUntap), so the
// same plan's own token activation taps Perfect first. SubsetLodgeRetokenDead folds the two dead selections. The
// whole section FAILS with MTG_LODGE_RETOKEN=0 (no variant is emitted), except the negative control.
namespace {
bool IsRetoken(const Action& a, int victim)
{ return a.kind == Action::Kind::UntapCreature && a.sac_victim_id == victim; }
int CountKind(const TurnSolver::Plan& p, Action::Kind k)
{ return static_cast<int>(std::count_if(p.actions.begin(), p.actions.end(), [k](const Action& a) { return a.kind == k; })); }
bool HasRetoken(const TurnSolver::Plan& p, int victim)
{ return std::any_of(p.actions.begin(), p.actions.end(), [victim](const Action& a) { return IsRetoken(a, victim); }); }
bool AnyRetoken(const TurnSolver::Plan& p)
{ return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a) { return TurnSolver::TrailingRetokenUntap(a); }); }
}   // namespace

TEST_CASE("Lodge retoken: a TAPPED Perfect -- one variant ({G}+{G}), both worlds untap it and make ONE token; two Perfects collapse")
{
    GameState s = WBase();
    WForests(s, 2);
    WPut(s, "Wirewood Lodge", 10);
    WPut(s, "Imperious Perfect", 1, /*tapped=*/true);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto it = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return p.actions.size() == 1 && HasRetoken(p, 1) && p.land_to_play.empty(); });
    REQUIRE(it != plans.end());
    CHECK(it->actions[0].cost.ManaValue() == 2);
    CHECK(it->actions[0].cost.green == 2);
    // The auto-target untap is still offered on its own, and never beside the retoken (one Lodge {T}: fold (a)).
    CHECK(std::any_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return CountKind(p, Action::Kind::UntapCreature) == 1 && !AnyRetoken(p); }));
    CHECK(std::none_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return CountKind(p, Action::Kind::UntapCreature) > 1; }));
    WWorlds w;
    w.Run(s, *it);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK(WTokens(*g) == 1);
        CHECK(WN(*g, 1)->tapped);    // untapped by the Lodge, tapped again by its own {T}
        CHECK(WN(*g, 10)->tapped);   // the Lodge's {T}
        CHECK(WN(*g, 100)->tapped);
        CHECK(WN(*g, 101)->tapped);
    }
    // Two tapped Perfects: the same outcome whichever is untapped -> ONE variant.
    WPut(s, "Imperious Perfect", 2, /*tapped=*/true);
    int variants = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true)) { variants += TurnSolver::TrailingRetokenUntap(a) ? 1 : 0; }
    CHECK(variants == 1);
}

TEST_CASE("Lodge retoken: an UNTAPPED Perfect -- token, untap, token in ONE plan (the retoken runs last), both worlds; the dead selections are folded")
{
    GameState s = WBase();
    WForests(s, 3);
    WPut(s, "Wirewood Lodge", 10);
    WPut(s, "Imperious Perfect", 1);
    const std::vector<Action> cands = TurnSolver::CollectActionsForTest(s, true);
    const auto v = std::find_if(cands.begin(), cands.end(), [](const Action& a) { return IsRetoken(a, 1); });
    REQUIRE(v != cands.end());
    // Emitted BEFORE Perfect's own activation here (the Lodge is earlier on the battlefield), yet run after it.
    const auto tok = std::find_if(cands.begin(), cands.end(), [](const Action& a)
    { return a.kind == Action::Kind::TapForTokenPay && a.sac_source_id == 1; });
    REQUIRE(tok != cands.end());
    CHECK(v < tok);
    std::vector<Action> pass{ *v, *tok };
    TurnSolver::OrderTrailingActivations(s, pass);
    CHECK(pass[0].kind == Action::Kind::TapForTokenPay);
    CHECK(TurnSolver::TrailingRetokenUntap(pass[1]));

    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto it = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return p.actions.size() == 2 && HasRetoken(p, 1) && HasTokenAct(p, 1) && p.land_to_play.empty(); });
    REQUIRE(it != plans.end());
    // Fold (b): the retoken of an untapped Perfect WITHOUT its token activation can never fire -- not enumerated.
    for (const TurnSolver::Plan& p : plans)
    {
        if (!HasRetoken(p, 1) || HasTokenAct(p, 1)) { continue; }
        std::string kinds;
        for (const Action& a : p.actions)
        {
            kinds += std::to_string(static_cast<int>(a.kind)) + "/" + std::to_string(a.sac_source_id) + "/"
                   + std::to_string(a.sac_victim_id) + " ";
        }
        INFO("dead retoken plan: land=" << p.land_to_play << " actions(kind/src/victim)=" << kinds);
        CHECK(false);
    }
    // Fold (a): never two untaps of one Lodge.
    CHECK(std::none_of(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return CountKind(p, Action::Kind::UntapCreature) > 1; }));
    WWorlds w;
    w.Run(s, *it);
    for (const GameState* g : { &w.roll, &w.exec })
    {
        INFO("world: " << std::string(g == &w.roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
        CHECK(WTokens(*g) == 2);
        CHECK(WN(*g, 1)->tapped);
        CHECK(WN(*g, 10)->tapped);
        CHECK(WN(*g, 100)->tapped);
        CHECK(WN(*g, 101)->tapped);
        CHECK(WN(*g, 102)->tapped);
    }
}

TEST_CASE("Lodge retoken: a retoken plan beside an untapped Priest of Titania is marked for site 9 (the second token grows it)")
{
    GameState s = WBase();
    WForests(s, 2);
    WPut(s, "Wirewood Lodge", 10);
    WPut(s, "Imperious Perfect", 1, /*tapped=*/true);
    WPut(s, "Priest of Titania", 2);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const auto it = std::find_if(plans.begin(), plans.end(), [](const TurnSolver::Plan& p)
    { return p.actions.size() == 1 && HasRetoken(p, 1) && p.land_to_play.empty() && p.bp_choice < 0; });
    REQUIRE(it != plans.end());
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *it) & (1 << 9)) != 0);
}

TEST_CASE("Lodge retoken NEGATIVE: no variant for a summoning-sick Perfect, a tapped Wellwisher, or a tapped mana dork")
{
    GameState s = WBase();
    WForests(s, 2);
    WPut(s, "Wirewood Lodge", 10);
    WPut(s, "Imperious Perfect", 1, /*tapped=*/false, /*sick=*/true);
    WPut(s, "Wellwisher", 2, /*tapped=*/true);
    WPut(s, "Llanowar Elves", 3, /*tapped=*/true);
    int auto_untaps = 0, retokens = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::UntapCreature) { continue; }
        (TurnSolver::TrailingRetokenUntap(a) ? retokens : auto_untaps) += 1;
    }
    CHECK(auto_untaps == 1);
    CHECK(retokens == 0);
    // A tapped Perfect that is still summoning-sick cannot fire again either.
    GameState t = WBase();
    WForests(t, 2);
    WPut(t, "Wirewood Lodge", 10);
    WPut(t, "Imperious Perfect", 1, /*tapped=*/true, /*sick=*/true);
    for (const Action& a : TurnSolver::CollectActionsForTest(t, true)) { CHECK_FALSE(TurnSolver::TrailingRetokenUntap(a)); }
}
