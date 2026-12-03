// Ancestor's Prophet (Clerics C, 2026-12-02):
//   "Tap five untapped Clerics you control: You gain 10 life."
//
// PermAbilityMode::TapSubtypeLifegain -- Captivating Vampire's "tap five untapped <subtype>" cost machinery
// (StealTapSpec count vectors, the one payer PayTapSubtypeCost) with a flat gain for its effect. These pin:
//   1. legality: no {T} in the cost, so summoning-sick Clerics and the Prophet itself pay; four untapped
//      Clerics offer nothing; a Prophet the plan casts can tap itself;
//   2. both worlds realise the same board: five tapped, +10 as ONE life-gain event (one Voice counter, one
//      Heliod counter);
//   3. the tap-set axis: one variant per class vector -- attack vs free classes in main 1, all free in main 2;
//   4. the Speaker classification fix: below its gate in main 2, a lower-numbered Speaker is NOT folded with
//      the inert bodies, so some variant leaves it untapped (the +10 is what lifts its gate);
//   5. a stale pin pays nothing in either world;
//   6. ten Clerics: the plan holding the activation opens site 9 and the continuation offers the second one;
//      nine do not;
//   7. g_steal_unpinned does not move during a lockstep sweep (the no-greedy instrument);
//   8. human play: five `target` prompts, forced when only the owed bodies remain;
//   9. ClericsProvider: routing, the restricted post-combat main (Prophet OR Speaker), its lever, and the
//      Prophet -> Speaker continuation inside it.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/GreedyWindow.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace
{

constexpr const char* kProphet = "Ancestor's Prophet";
constexpr const char* kWarden  = "Soul Warden";
constexpr const char* kSpeaker = "Speaker of the Heavens";

void EnsureCardsAp()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefAp(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const ClericsProvider& Clerics()
{
    static const ClericsProvider p;
    return p;
}

struct ArmAp
{
    heurarm::Slot slot;
    ArmAp(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmAp() { heurarm::t_arm[slot] = -1; }
};

GameState FreshAp(bool main2 = false, int life = 20)
{
    EnsureCardsAp();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.game_seed           = 4243;
    s.phase               = main2 ? Phase::PostCombatMain : Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &Clerics();
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefAp("Plains").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int PutAp(GameState& s, const std::string& name, int number, bool sick = false, bool tapped = false)
{
    Permanent p;
    p.card              = DefAp(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
    return number;
}

void HandAp(GameState& s, const std::string& name, int number)
{
    Card c = DefAp(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}

const Permanent* FindAp(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
Permanent* FindApMut(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool IsGain(const Action& a)
{ return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapSubtypeLifegain; }

std::vector<Action> GainActions(const std::vector<TurnSolver::Plan>& plans)
{
    std::vector<Action> out;
    for (const TurnSolver::Plan& p : plans) { for (const Action& a : p.actions) { if (IsGain(a)) { out.push_back(a); } } }
    return out;
}

// The plan whose only action is one Prophet activation carrying `spec` (no land), or nullptr.
const TurnSolver::Plan* SoleGain(const std::vector<TurnSolver::Plan>& plans, int spec = -1)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1 || !IsGain(p.actions[0]) || !p.land_to_play.empty()) { continue; }
        if (spec >= 0 && p.actions[0].steal_spec != spec) { continue; }
        return &p;
    }
    return nullptr;
}

int TappedCount(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.tapped) { ++n; } }
    return n;
}

int PlusCountersTotal(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0) { n += PlusCountersOn(p); } }
    return n;
}

void ResolveAllAp(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

// ApplyPlan with NO breakpoint continuation (site 9 is searched-only: the continuation is the next plan the
// test enumerates by hand).
void ApplyNoCont(GameState& r, const TurnSolver::Plan& line0, bool pre)
{
    TurnSolver::Plan line = line0;
    if (line.bp_choice < 0) { line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true; }
    TurnSolver::ApplyPlan(r, line, pre);
}

// Run `line` in both worlds from `s`.
void BothWorlds(const GameState& s, const TurnSolver::Plan& line0, bool pre, GameState& roll, GameState& exec)
{
    TurnSolver::Plan line = line0;
    if (line.bp_choice < 0) { line.bp_choice = TurnSolver::kBpEmptyChoice; line.bp_all = true; }
    roll = s;
    {
        greedywindow::Frame frame(3);
        TurnSolver::ApplyPlan(roll, line, pre);
    }
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    eng.SetSearchPostCombat(true);
    MtgTestSeam::CommitPhasePlan(eng, line, pre);
    exec = s;
    eng.TakeTurn(exec, pre, ResolveAllAp);
}

}   // namespace

// ---- 1. legality ---------------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: card data -- {4}{W} 1/5 Human Cleric, tap five Clerics, gain 10")
{
    EnsureCardsAp();
    const CardDefinition& d = DefAp(kProphet);
    CHECK(d.card.m_power.value_or(-1) == 1);
    CHECK(d.card.m_toughness.value_or(-1) == 5);
    CHECK(CardHasSubtype(d.card, "Cleric"));
    CHECK(d.params.tap_subtype_cost_count == 5);
    CHECK(d.params.tap_subtype_cost_subtype == "Cleric");
    CHECK(d.params.tap_subtype_lifegain == 10);
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::TapSubtypeLifegain));   // no {T}: in the exclusion list
}

TEST_CASE("Ancestor's Prophet: sick Clerics and the Prophet itself pay; four untapped Clerics offer nothing")
{
    {
        GameState s = FreshAp();
        PutAp(s, kProphet, 1, /*sick=*/true);
        for (int k = 0; k < 4; ++k) { PutAp(s, kWarden, 10 + k, /*sick=*/true); }
        const std::vector<Action> gains = GainActions(TurnSolver::EnumerateMainPlans(s, true));
        REQUIRE_FALSE(gains.empty());
        const std::vector<TurnSolver::Plan> line_plans = TurnSolver::EnumerateMainPlans(s, true);   // owned: the result points into it
        const TurnSolver::Plan* line = SoleGain(line_plans);
        REQUIRE(line != nullptr);
        GameState r = s;
        ApplyNoCont(r, *line, true);
        CHECK(r.players[0].life == 30);
        CHECK(TappedCount(r) == 5);
        CHECK(FindAp(r, 1)->tapped);
    }
    {
        GameState s = FreshAp();
        PutAp(s, kProphet, 1, true);
        for (int k = 0; k < 3; ++k) { PutAp(s, kWarden, 10 + k, true); }
        PutAp(s, kWarden, 13, true, /*tapped=*/true);   // a tapped Cleric does not count
        CHECK(GainActions(TurnSolver::EnumerateMainPlans(s, true)).empty());
        CHECK_FALSE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapSubtypeLifegain));
    }
}

TEST_CASE("Ancestor's Prophet: a Prophet cast this plan taps itself among the five")
{
    GameState s = FreshAp();
    for (int k = 0; k < 4; ++k) { PutAp(s, kWarden, 10 + k, true); }
    for (int k = 0; k < 5; ++k) { PutAp(s, "Plains", 50 + k); }
    HandAp(s, kProphet, 30);
    bool ok = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (std::none_of(p.actions.begin(), p.actions.end(), IsGain)) { continue; }
        GameState r = s;
        ApplyNoCont(r, p, true);
        // The cast Prophet enters (four Warden triggers: +4) and taps itself with the four Wardens (+10).
        if (r.players[0].life == 34 && FindAp(r, 30) != nullptr && FindAp(r, 30)->tapped) { ok = true; }
    }
    CHECK(ok);
}

// ---- 2. both worlds -----------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: rollout and executor -- five tapped, +10, ONE gain event (one Voice, one Heliod counter)")
{
    GameState s = FreshAp();
    PutAp(s, kProphet, 1, true);
    PutAp(s, "Voice of the Blessed", 2, true);
    for (int k = 0; k < 3; ++k) { PutAp(s, kWarden, 10 + k, true); }
    PutAp(s, "Heliod, Sun-Crowned", 40);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* line = SoleGain(plans);
    REQUIRE(line != nullptr);
    GameState roll, exec;
    BothWorlds(s, *line, true, roll, exec);
    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        CHECK(g->players[0].life == 30);
        for (int n : { 1, 2, 10, 11, 12 }) { CHECK(FindAp(*g, n)->tapped); }
        CHECK_FALSE(FindAp(*g, 40)->tapped);
        CHECK(PlusCountersOn(*FindAp(*g, 2)) >= 1);    // Voice: one counter for the one event
        CHECK(PlusCountersTotal(*g) == 2);             // Voice's own + Heliod's one targeted counter
    }
}

// ---- 3. the tap-set axis --------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: one variant per class vector -- attack vs free in main 1, all free in main 2")
{
    for (bool main2 : { false, true })
    {
        GameState s = FreshAp(main2);
        PutAp(s, kProphet, 1, true);
        for (int k = 0; k < 3; ++k) { PutAp(s, kWarden, 10 + k, /*sick=*/false); }   // can attack in main 1
        for (int k = 0; k < 3; ++k) { PutAp(s, kWarden, 20 + k, /*sick=*/true); }
        std::set<std::string> specs;
        for (const Action& a : GainActions(TurnSolver::EnumerateMainPlans(s, !main2)))
        { specs.insert(StealSpecText(a.steal_spec)); }
        INFO("main2=" << main2);
        // Main 1: ATTACK class (3 ready Wardens) + FREE class (Prophet + 3 sick Wardens, all white, no {T}):
        // 5 = 3+2, 2+3, 1+4 -> three vectors. Main 2: every body is free and one class -> one vector.
        CHECK(specs.size() == (main2 ? 1u : 3u));
    }
}

// ---- 4. the Speaker classification fix -----------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: below its gate, a lower-numbered Speaker is its own class -- a variant leaves it untapped")
{
    GameState s = FreshAp(/*main2=*/true, /*life=*/20);
    PutAp(s, kSpeaker, 2);                                  // the LOWEST number of the Clerics
    PutAp(s, kProphet, 5, true);
    for (int k = 0; k < 4; ++k) { PutAp(s, kWarden, 10 + k, true); }
    const Permanent& sp = *FindAp(s, 2);
    const Permanent& wd = *FindAp(s, 10);
    // The steal's code files the gated Speaker with the inert Warden (unchanged: Vampires byte-identical) ...
    CHECK(StealFreeCodeOf(s, sp) == StealFreeCodeOf(s, wd));
    // ... the lifegain cost does not.
    CHECK(TapCostFreeCodeOf(s, sp, true) != TapCostFreeCodeOf(s, wd, true));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false);
    bool spares_speaker = false, taps_speaker = false;
    for (const Action& a : GainActions(plans))
    {
        const StealTapSpec* spec = stealspec::Get(a.steal_spec);
        REQUIRE(spec != nullptr);
        const std::vector<int> bodies = ResolveStealBodies(s, 0, "Cleric", *spec, /*lifegain=*/true);
        REQUIRE(bodies.size() == 5u);
        bool sp_in = false;
        for (int i : bodies) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 2) { sp_in = true; } }
        (sp_in ? taps_speaker : spares_speaker) = true;
    }
    CHECK(spares_speaker);
    CHECK(taps_speaker);   // still offered: no prune
    // The plan holding the gain opens site 9 (Speaker is below its gate and able to tap).
    const TurnSolver::Plan* line = nullptr;
    for (const TurnSolver::Plan& p : plans) { if (p.actions.size() == 1 && IsGain(p.actions[0])) { line = &p; break; } }
    REQUIRE(line != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *line) & (1 << 9)) != 0);
}

// ---- 5. stale pin ---------------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: a stale pin pays nothing and gains nothing, in both worlds")
{
    GameState s = FreshAp();
    PutAp(s, kProphet, 1, true);
    for (int k = 0; k < 3; ++k) { PutAp(s, kWarden, 10 + k, true); }
    PutAp(s, "Soul's Attendant", 20, true);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* line = SoleGain(plans);
    REQUIRE(line != nullptr);
    GameState stale = s;
    FindApMut(stale, 20)->tapped = true;   // the Attendant -- its class had one member
    {
        const StealPinScope pin(0, line->actions[0].steal_spec);
        CHECK_FALSE(PermAbilitySourceLive(stale, 0, 1, PermAbilityMode::TapSubtypeLifegain));
    }
    GameState roll, exec;
    BothWorlds(stale, *line, true, roll, exec);
    for (const GameState* g : { &roll, &exec })
    {
        INFO("world: " << std::string(g == &roll ? "rollout" : "executor"));
        CHECK(g->players[0].life == 20);
        CHECK(TappedCount(*g) == 1);   // only the Attendant we tapped by hand
    }
}

// ---- 6. the second activation (site 9) ------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: ten Clerics -- the plan opens site 9 and the continuation offers the second activation")
{
    GameState s = FreshAp();
    PutAp(s, kProphet, 1, true);
    for (int k = 0; k < 9; ++k) { PutAp(s, kWarden, 10 + k, true); }
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const TurnSolver::Plan* line = SoleGain(plans);
    REQUIRE(line != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *line) & (1 << 9)) != 0);
    GameState r = s;
    ApplyNoCont(r, *line, true);
    REQUIRE(r.players[0].life == 30);
    // What the continuation sees: five untapped Clerics, the activation again.
    const std::vector<TurnSolver::Plan> again_plans = TurnSolver::EnumerateMainPlans(r, true);   // owned: the result points into it
    const TurnSolver::Plan* again = SoleGain(again_plans);
    REQUIRE(again != nullptr);
    GameState r2 = r;
    ApplyNoCont(r2, *again, true);
    CHECK(r2.players[0].life == 40);
    CHECK(TappedCount(r2) == 10);
    // Nine Clerics: no second activation is possible, so no site-9 mark from this route.
    GameState n = FreshAp();
    PutAp(n, kProphet, 1, true);
    for (int k = 0; k < 8; ++k) { PutAp(n, kWarden, 10 + k, true); }
    const std::vector<TurnSolver::Plan> l9_plans = TurnSolver::EnumerateMainPlans(n, true);   // owned: the result points into it
    const TurnSolver::Plan* l9 = SoleGain(l9_plans);
    REQUIRE(l9 != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(n, *l9) & (1 << 9)) == 0);
}

// ---- 7. lockstep sweep ----------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: every Prophet plan realises the same board in both worlds; nothing unpinned")
{
    for (bool main2 : { false, true })
    {
        GameState s = FreshAp(main2);
        PutAp(s, kProphet, 1, true);
        PutAp(s, kSpeaker, 2);
        PutAp(s, "Voice of the Blessed", 3);
        for (int k = 0; k < 2; ++k) { PutAp(s, kWarden, 10 + k); }
        for (int k = 0; k < 2; ++k) { PutAp(s, "Soul's Attendant", 20 + k, true); }
        PutAp(s, "Plains", 50); PutAp(s, "Plains", 51);
        HandAp(s, "Soul Warden", 30);
        const long long unpinned_before = g_steal_unpinned.load();
        int checked = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, !main2))
        {
            if (std::none_of(p.actions.begin(), p.actions.end(), IsGain)) { continue; }
            GameState roll, exec;
            BothWorlds(s, p, !main2, roll, exec);
            INFO("main2=" << main2 << " plan " << checked);
            CHECK(roll.players[0].life == exec.players[0].life);
            CHECK(roll.battlefield.size() == exec.battlefield.size());
            for (const Permanent& q : roll.battlefield)
            {
                if (q.is_token) { continue; }
                const Permanent* e = FindAp(exec, q.card.m_number);
                REQUIRE(e != nullptr);
                CHECK(e->tapped == q.tapped);
                CHECK(PlusCountersOn(*e) == PlusCountersOn(q));
            }
            if (++checked >= 40) { break; }
        }
        CHECK(checked > 0);
        CHECK(g_steal_unpinned.load() == unpinned_before);
    }
}

// ---- 8. human play ---------------------------------------------------------------------------------------

TEST_CASE("Ancestor's Prophet: human play -- five target prompts, forced when only the owed bodies remain")
{
    for (int bodies : { 6, 5 })
    {
        GameState s = FreshAp();
        PutAp(s, kProphet, 1, true);
        for (int k = 0; k < bodies - 1; ++k) { PutAp(s, kWarden, 10 + k, true); }
        std::vector<std::string> prompts;
        LoyaltyTargetChooser fn = [&](const GameState&, int, const std::string& src, const std::string& prompt,
                                      const std::vector<int>& legal, int heur) -> int
        {
            CHECK(src == kProphet);
            CHECK_FALSE(legal.empty());
            prompts.push_back(prompt);
            return heur;
        };
        LoyaltyTargetChooser* saved = g_play_loyalty_chooser;
        g_play_loyalty_chooser = &fn;
        {
            const StealPinScope pin(0, 0);   // unpinned: the human picks
            REQUIRE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapSubtypeLifegain));
            ApplyPermAbility(s, 0, 1, PermAbilityMode::TapSubtypeLifegain);
        }
        g_play_loyalty_chooser = saved;
        INFO("bodies=" << bodies);
        CHECK(s.players[0].life == 30);
        CHECK(TappedCount(s) == 5);
        CHECK(prompts.size() == (bodies == 6 ? 5u : 0u));
        if (!prompts.empty()) { CHECK(prompts.front() == "tapped to pay its cost (1 of 5)"); }
    }
}

// ---- 9. ClericsProvider ----------------------------------------------------------------------------------

TEST_CASE("ClericsProvider: routing -- the Clerics cards route to Clerics, above Soldiers and CritterLifegain")
{
    EnsureCardsAp();
    const Decklist core = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("test/scenarios/decks/ClericsCore.txt"));
    CHECK(std::string(DetectDecisionProvider(core).Name()) == "Clerics");
    // Any one signature card carries it (a deckbuilding swap cannot lose it).
    for (const char* keep : { "Ancestor's Prophet", "Fiend Hunter", "Leonin Relic-Warder", "Glowrider" })
    {
        Decklist d = core;
        d.mainboard.erase(std::remove_if(d.mainboard.begin(), d.mainboard.end(), [&](const Card& c)
        {
            const std::string n = c.m_name.str();
            return n != keep && (n == "Ancestor's Prophet" || n == "Fiend Hunter" || n == "Leonin Relic-Warder"
                                 || n == "Glowrider");
        }), d.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(d).Name()) == "Clerics", "keep=", keep);
    }
    // Thalia (a Soldier with the same tax) does not route a deck here.
    Decklist t;
    for (int k = 0; k < 20; ++k) { t.mainboard.push_back(DefAp("Plains").card); }
    t.mainboard.push_back(DefAp("Thalia, Guardian of Thraben").card);
    CHECK(std::string(DetectDecisionProvider(t).Name()) != "Clerics");
}

TEST_CASE("ClericsProvider: the restricted main 2 opens for a live Prophet or Speaker, admits only them; the lever closes Prophet's")
{
    Action prophet;
    prophet.kind = Action::Kind::ActivatePermAbility;
    prophet.ability_mode = Action::AbilityMode::TapSubtypeLifegain;
    prophet.card_name = InternedName(kProphet);
    Action speaker;
    speaker.kind = Action::Kind::TapForTokenPay;
    speaker.card_name = InternedName(kSpeaker);
    Action cast;
    cast.kind = Action::Kind::CastFromHand;
    cast.card_name = InternedName(kWarden);
    {
        GameState s = FreshAp(true);
        PutAp(s, kProphet, 1, true);
        for (int k = 0; k < 4; ++k) { PutAp(s, kWarden, 10 + k); }
        CHECK(Clerics().MayOpenRestrictedSecondMain());
        CHECK(Clerics().RestrictedSecondMainLive(s));
        CHECK(Clerics().RestrictedSecondMainAdmits(s, prophet));
        CHECK(Clerics().RestrictedSecondMainAdmits(s, speaker));
        CHECK_FALSE(Clerics().RestrictedSecondMainAdmits(s, cast));
        FindApMut(s, 13)->tapped = true;   // four untapped Clerics: closed
        CHECK_FALSE(Clerics().RestrictedSecondMainLive(s));
    }
    {
        ArmAp off(heurarm::CLERICS_PROPHET_M2, 0);
        GameState s = FreshAp(true);
        PutAp(s, kProphet, 1, true);
        for (int k = 0; k < 4; ++k) { PutAp(s, kWarden, 10 + k); }
        CHECK_FALSE(Clerics().RestrictedSecondMainLive(s));
        CHECK_FALSE(Clerics().RestrictedSecondMainAdmits(s, prophet));
        // Speaker's clause is MTG_SPEAKER_M2's (shared with Colossus Hammer / Martyr Lifegain) and stays.
        GameState t = FreshAp(true, 27);
        PutAp(t, kSpeaker, 2);
        CHECK(Clerics().RestrictedSecondMainLive(t));
        CHECK(Clerics().RestrictedSecondMainAdmits(t, speaker));
    }
}

TEST_CASE("ClericsProvider: in the restricted main 2, Prophet's +10 is followed by Speaker's Angel (site 9); do-nothing stays offered")
{
    GameState s = FreshAp(/*main2=*/true, /*life=*/21);
    PutAp(s, kSpeaker, 2);                                   // vigilant: untapped after its attack
    PutAp(s, kProphet, 3, true);
    for (int k = 0; k < 4; ++k) { PutAp(s, "Soul's Attendant", 10 + k, true); }
    PutAp(s, "Plains", 50);
    HandAp(s, kWarden, 30);                                  // a cast the restricted menu refuses
    REQUIRE(Clerics().RestrictedSecondMainLive(s));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/false);
    bool empty_plan = false;
    const TurnSolver::Plan* spare = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.empty()) { empty_plan = true; }
        for (const Action& a : p.actions)
        {
            CHECK_MESSAGE(a.kind != Action::Kind::CastFromHand, "the restricted menu admitted a cast");
            if (!IsGain(a) || p.actions.size() != 1) { continue; }
            const std::vector<int> b = ResolveStealBodies(s, 0, "Cleric", *stealspec::Get(a.steal_spec), true);
            bool sp = false;
            for (int i : b) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == 2) { sp = true; } }
            if (!sp) { spare = &p; }
        }
    }
    // "Do nothing more" stays offered. The enumeration itself holds the pass only while the land drop is open (the
    // drop is spent here); every search host appends it when the list has none (IdlePassMissing ->
    // AppendIdlePassAxes), and element 0 of that pass is apply-empty (the Enchanted Evening lock-4 precedent).
    if (!empty_plan)
    {
        const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);
        REQUIRE_FALSE(pass.empty());
        CHECK(pass.front().actions.empty());
    }
    REQUIRE(spare != nullptr);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, *spare) & (1 << 9)) != 0);
    GameState r = s;
    ApplyNoCont(r, *spare, /*is_pre_combat=*/false);
    REQUIRE(r.players[0].life == 31);
    CHECK_FALSE(FindAp(r, 2)->tapped);
    // The continuation's menu (the phase is still the restricted main 2): Speaker's Angel is on it.
    bool angel = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, false))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::TapForTokenPay && a.card_name == kSpeaker) { angel = true; } }
    }
    CHECK(angel);
}
