// Control-deck package P2 (2026-12-24): DESTROY ALL / SWEEPERS.
//   * CardParams::destroy_all_type_mask (cards.json "destroy_all_types"): Wrath of God / Day of Judgment [Creature],
//     Jokulhaups [Artifact, Creature, Land], Ruination [NonbasicLand] -- ResolveDestroyAll over the simultaneous destroy
//     halves (DestroyAllTogether), both worlds' sorcery resolution (lockstep); the pre-float FLOAT "DF" / NO-FLOAT "DN"
//     cast-variant axis; destroy_all_cant_regenerate carried for P9.
//   * Elspeth, Sun's Champion: +1 soldier_tokens_11, -3 destroy_all_creatures_min_power (the shared core; a sound
//     dominance fold when nothing qualifies), -7 emblem_team_pump_flying (+2/+2; flying deferred).
//   * Porphyry Nodes: the least-power destroy and its identity-folded tie classes (the upkeep wiring is P17).
//   * Indestructible interaction (Boros Charm mode 2, an Everybody Lives!-style all-creatures grant) and the searched
//     setup-before-sweeper order; the duel / free-turn predicates that read the new param.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kWrath   = "Wrath of God";
const char* const kDoJ     = "Day of Judgment";
const char* const kJokul   = "Jokulhaups";
const char* const kRuin    = "Ruination";
const char* const kElspeth = "Elspeth, Sun's Champion";
const char* const kNodes   = "Porphyry Nodes";

const CardDefinition& P2Def(const std::string& name)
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

Card P2Card(const std::string& name, int number)
{
    Card c = P2Def(name).card;
    c.m_number = number;
    return c;
}

Permanent& P2Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = P2Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A vanilla P/P creature with no definition (a token when `token`; the opponent's spawn bodies are tokens).
Permanent& P2Body(GameState& s, int controller, int pw, int number, bool token)
{
    Card c;
    c.m_name = std::to_string(pw) + "/" + std::to_string(pw) + " Creature";
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = controller;
    p.is_token = token;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState P2Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(P2Card("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(P2Card("Plains", 100900 + k)); }
    return s;
}

const Permanent* P2Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool P2InGy(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard)
    { if (c.m_number == number) { return true; } }
    return false;
}

// Every distinct pin a single-cast plan of `name` carries.
std::set<std::string> P2Pins(const std::vector<TurnSolver::Plan>& plans, const std::string& name)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.insert(a.tutor_target.str()); }
    }
    return out;
}

std::optional<TurnSolver::Plan> P2Plan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                       const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name && a.tutor_target.str() == pin)
        { return p; }
    }
    return std::nullopt;
}

struct P2Worlds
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
    void Check(const std::function<void(const GameState&)>& f) const
    {
        for (const GameState* g : { &roll, &exec })
        {
            INFO("world: " << std::string(g == &roll ? "rollout (ApplyPlan)" : "executor (AIEngine::TakeTurn)"));
            f(*g);
        }
    }
};

Decklist P2Deck(std::initializer_list<const char*> names)
{
    Decklist d;
    int n = 1;
    for (const char* nm : names) { d.mainboard.push_back(P2Card(nm, n++)); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(P2Card("Plains", 500 + k)); }
    return d;
}
}   // namespace

TEST_CASE("P2 card data: one destroy_all_types mask, the regeneration rider, Elspeth's three effects, Porphyry's param")
{
    const CardDefinition& w = P2Def(kWrath);
    CHECK(w.card.IsSorcery());
    CHECK(w.card.m_mana_cost.ManaValue() == 4);
    CHECK(w.params.destroy_all_type_mask == CardParams::kDestroyAllCreature);
    CHECK(w.params.destroy_all_cant_regenerate);
    CHECK_FALSE(w.params.destroy_all_enchantments);       // its OWN key (the wipe recheck keys on that one)
    CHECK_FALSE(w.params.goldfish_inert);                  // castable in both worlds (E11's lesson)
    CHECK(CastableOnItsOwn(w));
    const CardDefinition& d = P2Def(kDoJ);
    CHECK(d.params.destroy_all_type_mask == CardParams::kDestroyAllCreature);
    CHECK_FALSE(d.params.destroy_all_cant_regenerate);     // the only difference from Wrath (inert until P9)
    const CardDefinition& j = P2Def(kJokul);
    CHECK(j.card.m_mana_cost.ManaValue() == 6);
    CHECK(j.params.destroy_all_type_mask
          == (CardParams::kDestroyAllArtifact | CardParams::kDestroyAllCreature | CardParams::kDestroyAllLand));
    CHECK(j.params.destroy_all_cant_regenerate);
    const CardDefinition& r = P2Def(kRuin);
    CHECK(r.params.destroy_all_type_mask == CardParams::kDestroyAllNonbasicLand);
    const CardDefinition& e = P2Def(kElspeth);
    CHECK(e.card.HasType(CardType::Planeswalker));
    CHECK(e.params.loyalty_start == 4);
    REQUIRE(e.params.loyalty_abilities.size() == 3);
    CHECK(e.params.loyalty_abilities[0].effect == "soldier_tokens_11");
    CHECK(e.params.loyalty_abilities[0].amount == 3);
    CHECK(e.params.loyalty_abilities[1].delta == -3);
    CHECK(e.params.loyalty_abilities[1].effect == "destroy_all_creatures_min_power");
    CHECK(e.params.loyalty_abilities[1].amount == 4);
    CHECK(e.params.loyalty_abilities[2].delta == -7);
    CHECK(e.params.loyalty_abilities[2].effect == "emblem_team_pump_flying");
    const CardDefinition& n = P2Def(kNodes);
    CHECK(n.params.upkeep_destroy_least_power_creature);
    CHECK(n.params.destroy_all_cant_regenerate);
    // No existing sweeper picked the param up (byte identity for the decks that hold them).
    for (const char* other : { "Pyroclasm", "Calming Verse", "Whelming Wave", "Toxic Deluge" })
    {
        CAPTURE(other);
        CHECK(P2Def(other).params.destroy_all_type_mask == 0);
    }
    CHECK(revpkg::CardCanEndOwnEnchantment(w.params));
}

TEST_CASE("P2 Wrath of God: every creature on both sides dies; tokens cease; noncreatures and the indestructible stay")
{
    GameState s = P2Board();
    for (int k = 0; k < 4; ++k) { P2Put(s, "Plains", 101 + k); }
    P2Body(s, 0, 1, 201, /*token=*/true);                        // our Soldier token
    P2Body(s, 0, 3, 202, /*token=*/false);                       // our creature card (no definition)
    P2Put(s, kElspeth, 203).loyalty = 4;                          // a planeswalker: not a creature
    P2Body(s, 1, 2, 600001, /*token=*/true);                     // the opponent's spawn body
    P2Body(s, 1, 4, 100201, /*token=*/false);                    // an opposing creature card
    P2Body(s, 1, 5, 100202, /*token=*/false).temp_indestructible = true;   // an until-EOT indestructible grant
    P2Put(s, "Plains", 100101, 1);
    ResolveDestroyAll(s, 0, P2Def(kWrath), "DN");
    CHECK(P2Find(s, 201) == nullptr);
    CHECK_FALSE(P2InGy(s, 0, 201));                              // a token ceases to exist
    CHECK(P2Find(s, 202) == nullptr);
    CHECK(P2InGy(s, 0, 202));                                    // a card to its OWNER's graveyard
    CHECK(P2Find(s, 203) != nullptr);                            // Elspeth survives
    CHECK(P2Find(s, 600001) == nullptr);
    CHECK(P2Find(s, 100201) == nullptr);
    CHECK(P2InGy(s, 1, 100201));
    CHECK(P2Find(s, 100202) != nullptr);                         // indestructible stays (CR 702.12b)
    CHECK(P2Find(s, 100101) != nullptr);                         // lands are not creatures
    int lands = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && p.controller_index == 0) { ++lands; } }
    CHECK(lands == 4);
}

TEST_CASE("P2 indestructible: Boros Charm mode 2 makes a sweep one-sided; an all-creatures grant saves both sides")
{
    // Boros Charm mode 2: "Permanents you control gain indestructible until end of turn."
    GameState s = P2Board();
    P2Body(s, 0, 2, 201, false);
    P2Body(s, 1, 2, 100201, false);
    ApplyBorosCharm(s, 0, 2, 0);
    ResolveDestroyAll(s, 0, P2Def(kWrath), "DN");
    CHECK(P2Find(s, 201) != nullptr);
    CHECK(P2Find(s, 100201) == nullptr);
    // Jokulhaups after the Charm: our lands and creature survive, theirs do not.
    GameState j = P2Board();
    P2Put(j, "Mountain", 101);
    P2Body(j, 0, 2, 201, false);
    P2Put(j, "Mountain", 100101, 1);
    P2Body(j, 1, 2, 100201, false);
    ApplyBorosCharm(j, 0, 2, 0);
    ResolveDestroyAll(j, 0, P2Def(kJokul), "DN");
    CHECK(P2Find(j, 101) != nullptr);
    CHECK(P2Find(j, 201) != nullptr);
    CHECK(P2Find(j, 100101) == nullptr);
    CHECK(P2Find(j, 100201) == nullptr);
    // Everybody Lives! ("All creatures gain hexproof and indestructible until end of turn"; its card is package P3):
    // the same temp_indestructible grant on every creature -> Wrath destroys nothing.
    GameState e = P2Board();
    P2Body(e, 0, 2, 201, false);
    P2Body(e, 1, 2, 100201, false);
    for (Permanent& p : e.battlefield) { if (p.card.IsCreature()) { p.temp_indestructible = true; } }
    ResolveDestroyAll(e, 0, P2Def(kWrath), "DN");
    CHECK(P2Find(e, 201) != nullptr);
    CHECK(P2Find(e, 100201) != nullptr);
}

TEST_CASE("P2 Jokulhaups: artifacts, creatures and lands of both sides; planeswalkers stay; FLOAT taps the doomed first")
{
    auto board = [] {
        GameState s = P2Board();
        P2Put(s, "Plains", 101);
        P2Put(s, "Mountain", 102);
        P2Put(s, "Mountain", 103, 0, /*tapped=*/true);
        P2Put(s, kElspeth, 110).loyalty = 4;
        P2Body(s, 0, 1, 201, true);
        P2Put(s, "Mountain", 100101, 1);
        P2Body(s, 1, 3, 100201, false);
        return s;
    };
    for (const char* pin : { "DF", "DN" })
    {
        CAPTURE(pin);
        GameState s = board();
        ResolveDestroyAll(s, 0, P2Def(kJokul), pin);
        CHECK(P2Find(s, 101) == nullptr);
        CHECK(P2Find(s, 102) == nullptr);
        CHECK(P2Find(s, 103) == nullptr);
        CHECK(P2InGy(s, 0, 101));
        CHECK(P2Find(s, 110) != nullptr);                          // a planeswalker is none of the three types
        CHECK(P2Find(s, 201) == nullptr);
        CHECK(P2Find(s, 100101) == nullptr);
        CHECK(P2InGy(s, 1, 100101));
        CHECK(P2Find(s, 100201) == nullptr);
        if (std::string(pin) == "DF")
        {
            CHECK(s.floating_mana.white == 1);                     // the untapped Plains floated
            CHECK(s.floating_mana.red == 1);                       // the untapped Mountain floated; the tapped one not
        }
        else { CHECK(s.floating_mana.Total() == 0); }
    }
    // The unpinned cast (a rollout leaf beyond the horizon) floats.
    GameState u = board();
    ResolveDestroyAll(u, 0, P2Def(kJokul), "");
    CHECK(u.floating_mana.Total() == 2);
    // A doomed source list: own, untapped, matching, not indestructible.
    GameState g = board();
    const std::vector<int> doomed = DestroyAllDoomedOwnSources(g, 0, P2Def(kJokul).params.destroy_all_type_mask);
    CHECK(doomed == std::vector<int>{ 101, 102 });
    CHECK(DestroyAllDoomedOwnSources(g, 0, P2Def(kWrath).params.destroy_all_type_mask).empty());
}

TEST_CASE("P2 Ruination: only nonbasic lands, both sides")
{
    GameState s = P2Board();
    P2Put(s, "Plains", 101);
    P2Put(s, "Sacred Foundry", 102);
    P2Put(s, "Mountain", 100101, 1);
    P2Put(s, "Clifftop Retreat", 100102, 1);
    P2Body(s, 1, 2, 100201, false);
    ResolveDestroyAll(s, 0, P2Def(kRuin), "DN");
    CHECK(P2Find(s, 101) != nullptr);
    CHECK(P2Find(s, 102) == nullptr);
    CHECK(P2InGy(s, 0, 102));
    CHECK(P2Find(s, 100101) != nullptr);
    CHECK(P2Find(s, 100102) == nullptr);
    CHECK(P2InGy(s, 1, 100102));
    CHECK(P2Find(s, 100201) != nullptr);
}

TEST_CASE("P2 Jokulhaups is searched: FLOAT and NO-FLOAT are both cast variants, and each replays in the executor")
{
    // Seven Mountains: six pay {4}{R}{R}, the seventh is a doomed untapped source -> the two variants end apart.
    GameState s = P2Board();
    for (int k = 0; k < 7; ++k) { P2Put(s, "Mountain", 101 + k); }
    P2Put(s, "Mountain", 100101, 1);
    P2Body(s, 1, 3, 100201, false);
    s.players[0].hand.push_back(P2Card(kJokul, 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(P2Pins(plans, kJokul) == std::set<std::string>{ "DF", "DN" });
    for (const char* pin : { "DF", "DN" })
    {
        CAPTURE(pin);
        const std::optional<TurnSolver::Plan> p = P2Plan(plans, kJokul, pin);
        REQUIRE(p.has_value());
        P2Worlds w;
        w.Run(s, *p);
        const bool flt = std::string(pin) == "DF";
        w.Check([flt](const GameState& g) {
            int lands = 0;
            for (const Permanent& q : g.battlefield) { if (q.card.IsLand()) { ++lands; } }
            CHECK(lands == 0);                                     // every land of both sides
            CHECK(P2Find(g, 100201) == nullptr);
            CHECK(P2InGy(g, 0, 30));                               // the spell resolved
            CHECK(g.floating_mana.red == (flt ? 1 : 0));
        });
    }
}

TEST_CASE("P2 Wrath of God with no doomed mana source: one pinned variant, and both worlds agree")
{
    GameState s = P2Board();
    for (int k = 0; k < 4; ++k) { P2Put(s, "Plains", 101 + k); }
    P2Body(s, 0, 2, 201, true);
    P2Body(s, 1, 4, 100201, false);
    s.players[0].hand.push_back(P2Card(kWrath, 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(P2Pins(plans, kWrath) == std::set<std::string>{ "DF" });   // a creature-only sweep dooms no land
    const std::optional<TurnSolver::Plan> p = P2Plan(plans, kWrath, "DF");
    REQUIRE(p.has_value());
    P2Worlds w;
    w.Run(s, *p);
    w.Check([](const GameState& g) {
        CHECK(P2Find(g, 201) == nullptr);
        CHECK(P2Find(g, 100201) == nullptr);
        CHECK(P2InGy(g, 1, 100201));
        CHECK(P2InGy(g, 0, 30));
    });
}

TEST_CASE("P2 setup before sweep: Boros Charm (indestructible) then Wrath is a reachable plan and keeps our creature")
{
    // Wrath sits FIRST in hand: the line must not depend on hand order (the rfx order expansion searches it).
    GameState s = P2Board();
    for (int k = 0; k < 5; ++k) { P2Put(s, "Plains", 101 + k); }   // spare mana: either order pays both
    for (int k = 0; k < 3; ++k) { P2Put(s, "Mountain", 106 + k); }
    P2Body(s, 0, 3, 201, false);
    P2Body(s, 1, 4, 100201, false);
    s.players[0].hand.push_back(P2Card(kWrath, 30));
    s.players[0].hand.push_back(P2Card("Boros Charm", 31));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    int charm_first = 0, wrath_first = 0, kept = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        int ci = -1, wi = -1;
        for (int i = 0; i < static_cast<int>(p.actions.size()); ++i)
        {
            const Action& a = p.actions[static_cast<std::size_t>(i)];
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() == "Boros Charm" && a.chosen_x == 2) { ci = i; }
            if (a.card_name.str() == kWrath) { wi = i; }
        }
        if (ci < 0 || wi < 0) { continue; }
        (ci < wi ? charm_first : wrath_first) += 1;
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        if (ci < wi)
        {
            CHECK(P2Find(roll, 201) != nullptr);                   // indestructible through the destroy
            CHECK(P2Find(roll, 100201) == nullptr);
            if (P2Find(roll, 201) != nullptr) { ++kept; }
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            GameEngine ge(eng);
            MtgTestSeam::CommitPhasePlan(eng, p, true);
            GameState exec = s;
            eng.TakeTurn(exec, true, [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
            CHECK(P2Find(exec, 201) != nullptr);
            CHECK(P2Find(exec, 100201) == nullptr);
        }
        else { CHECK(P2Find(roll, 201) == nullptr); }               // the Charm after the Wrath saves nothing
    }
    CHECK(charm_first >= 1);
    CHECK(wrath_first >= 1);                                       // both orders searched
    CHECK(kept >= 1);
}

TEST_CASE("P2 Elspeth: +1 makes three white 1/1 Soldiers; -3 destroys power >= 4 on both sides; -7 is the +2/+2 emblem")
{
    GameState s = P2Board();
    P2Put(s, kElspeth, 110).loyalty = 4;
    ApplyLoyaltyAbility(s, 0, 110, 0);
    int soldiers = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == 0 && p.is_token && p.card.IsCreature() && p.card.m_power == 1
            && p.card.m_toughness == 1 && p.card.HasColor(Color::White)) { ++soldiers; }
    }
    CHECK(soldiers == 3);
    CHECK(P2Find(s, 110)->loyalty == 5);

    GameState m = P2Board();
    P2Put(m, kElspeth, 110).loyalty = 4;
    P2Body(m, 0, 5, 201, false);                                   // ours, power 5: dies (symmetric)
    P2Body(m, 0, 2, 202, true);                                    // ours, power 2: stays
    P2Body(m, 1, 4, 100201, false);                                // theirs, exactly 4: dies
    P2Body(m, 1, 3, 100202, false);                                // theirs, 3: stays
    P2Body(m, 1, 6, 100203, false).temp_indestructible = true;     // indestructible: stays
    ApplyLoyaltyAbility(m, 0, 110, 1);
    CHECK(P2Find(m, 201) == nullptr);
    CHECK(P2Find(m, 202) != nullptr);
    CHECK(P2Find(m, 100201) == nullptr);
    CHECK(P2InGy(m, 1, 100201));
    CHECK(P2Find(m, 100202) != nullptr);
    CHECK(P2Find(m, 100203) != nullptr);
    REQUIRE(P2Find(m, 110) != nullptr);
    CHECK(P2Find(m, 110)->loyalty == 1);

    GameState u = P2Board();
    P2Put(u, kElspeth, 110).loyalty = 7;
    ApplyLoyaltyAbility(u, 0, 110, 2);
    CHECK(u.players[0].emblem_team_pump == 2);
    CHECK(P2Find(u, 110) == nullptr);                              // -7 from 7: she dies
    CHECK(P2InGy(u, 0, 110));
}

TEST_CASE("P2 Elspeth -3 is folded away with nothing to destroy, and offered when a power-4 creature exists")
{
    auto minus3_offered = [](const GameState& s) {
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 1) { return true; } }
        }
        return false;
    };
    auto plus1_offered = [](const GameState& s) {
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 0) { return true; } }
        }
        return false;
    };
    GameState s = P2Board();
    P2Put(s, kElspeth, 110).loyalty = 4;
    P2Body(s, 1, 2, 100201, false);
    CHECK(plus1_offered(s));
    CHECK_FALSE(minus3_offered(s));                                // sound dominance fold: it would only spend loyalty
    P2Body(s, 1, 4, 100202, false);
    CHECK(minus3_offered(s));
}

TEST_CASE("P2 Porphyry Nodes' destroy: the least power over both sides; identical creatures are one tie class")
{
    GameState s = P2Board();
    P2Body(s, 0, 3, 201, false);
    P2Body(s, 1, 1, 600001, true);
    P2Body(s, 1, 1, 600002, true);                                 // identical to 600001: folded
    P2Body(s, 0, 1, 202, false);                                   // ours, also power 1: its own class
    P2Body(s, 1, 2, 100201, false);
    const std::vector<int> reps = LeastPowerDestroyClasses(s);
    REQUIRE(reps.size() == 2);
    CHECK(std::find(reps.begin(), reps.end(), 202) != reps.end());
    CHECK((std::find(reps.begin(), reps.end(), 600001) != reps.end()
           || std::find(reps.begin(), reps.end(), 600002) != reps.end()));
    // The pinned class is destroyed (and only it).
    GameState a = s;
    CHECK(ResolveLeastPowerDestroy(a, 0, kNodes, 202, true) == 1);
    CHECK(P2Find(a, 202) == nullptr);
    CHECK(P2Find(a, 600001) != nullptr);
    CHECK(P2Find(a, 600002) != nullptr);
    // A pick that is not a tied class falls back to the first class (beyond-horizon only).
    GameState b = s;
    CHECK(ResolveLeastPowerDestroy(b, 0, kNodes, 201, true) == 1);
    CHECK(P2Find(b, 201) != nullptr);
    // No creature: nothing happens.
    GameState e = P2Board();
    P2Put(e, "Plains", 101);
    CHECK(LeastPowerDestroyClasses(e).empty());
    CHECK(ResolveLeastPowerDestroy(e, 0, kNodes, 0, true) == 0);
}

TEST_CASE("P2 predicates: the free-turn lock trait takes the land destroy-alls; the duel profile counts the sweepers")
{
    CHECK(GoldFishRunner::DeckMayLockOpponent(P2Deck({ kJokul })));
    CHECK(GoldFishRunner::DeckMayLockOpponent(P2Deck({ kRuin })));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(P2Deck({ kWrath, kDoJ, kElspeth })));
    const duelprov::OpponentProfile with = duelprov::DeriveOpponentProfile(P2Deck({ kWrath, kDoJ, kJokul, kElspeth }),
                                                                           nullptr);
    CHECK(with.has_sweepers);
    CHECK(with.creature_sweepers == 4);                            // Wrath, Day of Judgment, Jokulhaups, Elspeth's -3
    const duelprov::OpponentProfile ruin = duelprov::DeriveOpponentProfile(P2Deck({ kRuin }), nullptr);
    CHECK_FALSE(ruin.has_sweepers);                                // a land wipe is not a creature sweeper
}

TEST_CASE("P2 Farewell's effect bodies (for P4): each chosen mode exiles its live type on both sides, in printed order")
{
    GameState s = P2Board();
    P2Put(s, "Plains", 101);
    P2Put(s, "Sol Ring", 102);
    P2Body(s, 0, 1, 201, true);
    P2Put(s, kElspeth, 110).loyalty = 4;
    P2Body(s, 1, 4, 100201, false).temp_indestructible = true;    // exile ignores indestructible
    P2Put(s, "Plains", 100101, 1);
    s.players[0].graveyard.push_back(P2Card("Plains", 150));
    s.players[1].graveyard.push_back(P2Card("Plains", 100150));
    ResolveExileAllModes(s, 0, "Farewell", kExileAllArtifacts | kExileAllCreatures);
    CHECK(P2Find(s, 102) == nullptr);
    CHECK(P2Find(s, 201) == nullptr);
    CHECK(P2Find(s, 100201) == nullptr);
    CHECK_FALSE(P2InGy(s, 1, 100201));                             // exiled, not destroyed
    CHECK(P2Find(s, 101) != nullptr);                              // lands and planeswalkers always stay
    CHECK(P2Find(s, 110) != nullptr);
    CHECK(P2Find(s, 100101) != nullptr);
    CHECK(P2InGy(s, 0, 150));                                      // the graveyard mode was not chosen
    ResolveExileAllModes(s, 0, "Farewell", kExileAllGraveyards);
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[1].graveyard.empty());
    CHECK(std::any_of(s.exile.begin(), s.exile.end(), [](const Card& c) { return c.m_number == 100150; }));
}
