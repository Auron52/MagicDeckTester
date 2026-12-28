// Discard Land Destruction (control decks, 2026-12-28), implementer a: Sinkhole, Rain of Tears, Rancid Earth,
// Helldozer, Victim of Night (and the Strip Mine / Wasteland off-turn activation that rides Helldozer's W3-OFF block).
//   * Sinkhole / Rain of Tears: data on the live P1a typed destroy-target route -- one searched cast per opposing land
//     class, lockstep, the goldfish lock trait;
//   * Rancid Earth: destroy_target_threshold_damage_each -- threshold read AS IT RESOLVES (the card on the stack and the
//     destroyed land are not counted), one damage event to each creature and each player, no damage on a fizzle; both
//     worlds agree at 6 and at 7; GyR_SelfSize folds the graveyard size into the dedup / breakpoint / dominance keys;
//     the sweeper lists (DefCanDamageCreatures, the duel opponent profile's IsCreatureSweeper);
//   * Helldozer: PermAbilityMode::TapDestroyLand -- {B}{B}{B} + {T} (summoning sickness), one activation per opposing
//     land class, nonbasic -> untapped / basic -> tapped in both worlds, the stale-pin no-op, the site-9 key that moves
//     on the untap, the lock trait, the W3-OFF off-turn option (and Strip Mine / Wasteland's);
//   * Victim of Night: destroy_target_non_subtype as a LIST (Rend Flesh's string form still loads), legality,
//     resolution, the W3-OFF instant-removal family.
// Every TEST_CASE name starts with "DLD-a " (`mtg-test -tc='DLD-a*'`).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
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
const CardDefinition& DlDef(const std::string& name)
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

Card DlCard(const std::string& name, int number)
{
    Card c = DlDef(name).card;
    c.m_number = number;
    return c;
}

int DlPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = DlCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState DlBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.deck_float_wild_exact = true;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(DlCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(DlCard("Plains", 100900 + k)); }
    return s;
}

// `n` nonland, non-retrace cards in our graveyard (threshold fuel that no other key reader observes).
void DlFillGraveyard(GameState& s, int n)
{
    for (int k = 0; k < n; ++k) { s.players[0].graveyard.push_back(DlCard("Sinkhole", 500 + k)); }
}

const Permanent* DlFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool DlIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

std::string Pin(int number) { return DestroyUpToArtEnchPin({ number }); }

// Every distinct pin a single-action plan casting `name` from hand carries.
std::set<std::string> DlPins(const std::vector<TurnSolver::Plan>& plans, const std::string& name)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != name) { continue; }
        out.insert(a.tutor_target.str());
    }
    return out;
}

std::optional<TurnSolver::Plan> DlPlan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                       const std::string& pin)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name && a.tutor_target.str() == pin) { return p; }
    }
    return std::nullopt;
}

std::vector<Action> DlModeActs(const GameState& s, Action::AbilityMode m)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == m) { out.push_back(a); } }
    return out;
}

std::set<int> DlTargets(const std::vector<Action>& acts)
{
    std::set<int> out;
    for (const Action& a : acts) { out.insert(a.sac_victim_id); }
    return out;
}

TurnSolver::Plan DlOnePlan(const Action& a)
{
    TurnSolver::Plan p;
    p.land_decided = true;
    p.actions.push_back(a);
    return p;
}

struct DlWorlds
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

Decklist DlDeckWith(const char* card, const char* filler = "Swamp")
{
    Decklist d;
    for (int k = 0; k < 4; ++k) { d.mainboard.push_back(DlCard(card, 1 + k)); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(DlCard(filler, 10 + k)); }
    return d;
}

// ---- the W3-OFF harness (test_w3_off.cpp's shape) ----
GameState DuelFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int DlIndex(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    DlPut(own, name, number, 0, tapped);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != duel::kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

std::vector<duelresp::Option> MenuAt(const GameState& X, const GameState& own, duelhook::Window w,
                                     const std::vector<int>& atk)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = &atk;
    c.site = &site;
    std::vector<duelresp::Option> out;
    opresp::Menu(c, out);
    return out;
}

const duelresp::Option* Labelled(const std::vector<duelresp::Option>& m, const std::string& prefix)
{
    for (const duelresp::Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}   // namespace

// ================================================================================================================
// Card data
// ================================================================================================================

TEST_CASE("DLD-a params: the five cards carry their params; Rend Flesh's string form still loads")
{
    CHECK(DlDef("Sinkhole").params.destroy_target_type_mask == kDestroyTypeLand);
    CHECK(DlDef("Sinkhole").card.m_mana_cost.ManaValue() == 2);
    CHECK(DlDef("Rain of Tears").params.destroy_target_type_mask == kDestroyTypeLand);
    CHECK(DlDef("Rain of Tears").card.m_mana_cost.ManaValue() == 3);
    CHECK(DlDef("Sinkhole").params.destroy_target_threshold_damage_each == 0);
    const CardParams& re = DlDef("Rancid Earth").params;
    CHECK(re.destroy_target_type_mask == kDestroyTypeLand);
    CHECK(re.destroy_target_threshold_damage_each == 1);
    const CardDefinition& hd = DlDef("Helldozer");
    REQUIRE(hd.params.tap_destroy_land_cost.has_value());
    CHECK(hd.params.tap_destroy_land_cost->black == 3);
    CHECK(hd.params.tap_destroy_land_cost->ManaValue() == 3);
    CHECK(hd.params.tap_destroy_land_untap_if_nonbasic);
    CHECK(CardHasSubtype(hd.card, "Zombie"));
    CHECK(CardHasSubtype(hd.card, "Giant"));
    CHECK(ActivatedDestroyCarries(hd.params, PermAbilityMode::TapDestroyLand));
    CHECK(IsTypedDestroyAbilityMode(PermAbilityMode::TapDestroyLand));
    CHECK(PermAbilityTaps(PermAbilityMode::TapDestroyLand));
    CHECK_FALSE(ActivatedDestroyCarries(DlDef("Strip Mine").params, PermAbilityMode::TapDestroyLand));
    const CardParams& v = DlDef("Victim of Night").params;
    CHECK(v.destroy_target_creature_max_mv == CardParams::kDestroyAnyManaValue);
    CHECK(v.destroy_target_non_subtype == std::vector<std::string>{ "Vampire", "Werewolf", "Zombie" });
    CHECK(DlDef("Rend Flesh").params.destroy_target_non_subtype == std::vector<std::string>{ "Spirit" });
    CHECK(DlDef("Go for the Throat").params.destroy_target_non_subtype.empty());
    // The goldfish lock trait: every land destroyer of the deck is IN.
    CHECK(GoldFishRunner::DeckMayLockOpponent(DlDeckWith("Sinkhole")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(DlDeckWith("Rain of Tears")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(DlDeckWith("Rancid Earth")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(DlDeckWith("Helldozer")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(DlDeckWith("Victim of Night")));
}

// ================================================================================================================
// Sinkhole / Rain of Tears -- the P1a route, black
// ================================================================================================================

TEST_CASE("DLD-a Sinkhole / Rain of Tears: one searched cast per opposing land class; lockstep destroy")
{
    GameState s = DlBoard();
    DlPut(s, "Swamp", 101);
    DlPut(s, "Swamp", 102);
    DlPut(s, "Mountain", 100030, 1);
    DlPut(s, "Mountain", 100031, 1);                      // the same class as 100030
    DlPut(s, "Stomping Ground", 100032, 1);
    s.players[0].hand.push_back(DlCard("Sinkhole", 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::set<std::string> pins = DlPins(plans, "Sinkhole");
    CHECK(pins.count(Pin(100032)) == 1);
    CHECK(pins.count(Pin(100030)) + pins.count(Pin(100031)) == 1);
    CHECK(pins.count(std::string()) == 0);                // never an unpinned cast in the decision space
    if (!DecisionUnpruned(UnprunedGate::CounterDestroy)) { CHECK(pins.size() == 2u); }
    const std::optional<TurnSolver::Plan> hit = DlPlan(plans, "Sinkhole", Pin(100032));
    REQUIRE(hit.has_value());
    DlWorlds w;
    w.Run(s, *hit);
    w.Check([](const GameState& g) {
        CHECK(DlFind(g, 100032) == nullptr);
        CHECK(DlIn(g.players[1].graveyard, 100032));      // the owner's graveyard
        CHECK(DlFind(g, 100030) != nullptr);
        CHECK(DlFind(g, 100031) != nullptr);
        CHECK(DlIn(g.players[0].graveyard, 30));          // Sinkhole resolved
    });

    GameState r = DlBoard();
    for (int k = 0; k < 3; ++k) { DlPut(r, "Swamp", 101 + k); }
    DlPut(r, "Forest", 100040, 1);
    DlPut(r, "Temple Garden", 100041, 1);
    r.players[0].hand.push_back(DlCard("Rain of Tears", 31));
    const std::set<std::string> rp = DlPins(TurnSolver::EnumerateMainPlans(r, true), "Rain of Tears");
    CHECK(rp.count(Pin(100040)) == 1);
    CHECK(rp.count(Pin(100041)) == 1);
    CHECK(rp.count(std::string()) == 0);
    if (!DecisionUnpruned(UnprunedGate::CounterDestroy)) { CHECK(rp.size() == 2u); }
    // Two Swamps do not pay {1}{B}{B}: not castable.
    GameState poor = r;
    poor.battlefield.erase(poor.battlefield.begin());
    CHECK(DlPins(TurnSolver::EnumerateMainPlans(poor, true), "Rain of Tears").empty());
}

// ================================================================================================================
// Rancid Earth -- the threshold rider
// ================================================================================================================

TEST_CASE("DLD-a Rancid Earth: threshold read as it resolves; one damage event; the destroyed land and a fizzle")
{
    GameState s = DlBoard();
    DlPut(s, "Mountain", 100061, 1);
    DlPut(s, "Swamp", 101, 0);
    DlPut(s, "Dauntless Bodyguard", 41, 0);               // our 2/1
    DlPut(s, "Llanowar Elves", 100070, 1);                // their 1/1
    DlPut(s, "Diregraf Ghoul", 100071, 1);                // their 2/2
    const int life0 = s.players[0].life;
    const int life1 = s.players[1].life;
    const CardDefinition& re = DlDef("Rancid Earth");
    {
        // Six cards: below threshold (Rancid Earth itself is on the stack and not counted).
        GameState g = s;
        DlFillGraveyard(g, 6);
        CHECK(ResolveDestroyTarget(g, 0, re, Pin(100061)));
        CHECK(DlFind(g, 100061) == nullptr);
        CHECK(g.players[0].life == life0);
        CHECK(g.players[1].life == life1);
        CHECK(DlFind(g, 41) != nullptr);
        CHECK(DlFind(g, 100070) != nullptr);
        CHECK(DlFind(g, 100071)->damage == 0);
    }
    {
        // Seven: the land is destroyed AND 1 to each creature (both sides) and each player.
        GameState g = s;
        DlFillGraveyard(g, 7);
        CHECK(ResolveDestroyTarget(g, 0, re, Pin(100061)));
        CHECK(DlFind(g, 100061) == nullptr);
        CHECK(g.players[0].life == life0 - 1);
        CHECK(g.players[1].life == life1 - gamesetup::OpponentHeads());
        CHECK(DlFind(g, 41) == nullptr);                  // our own 2/1 dies too
        CHECK(DlIn(g.players[0].graveyard, 41));
        CHECK(DlFind(g, 100070) == nullptr);
        CHECK(DlIn(g.players[1].graveyard, 100070));
        REQUIRE(DlFind(g, 100071) != nullptr);
        CHECK(DlFind(g, 100071)->damage == 1);            // the 2/2 survives, damaged
    }
    {
        // Six cards and OUR OWN Swamp as the target: the destroyed land is not yet in the graveyard when threshold is
        // read, so there is no sweep.
        GameState g = s;
        DlFillGraveyard(g, 6);
        CHECK(ResolveDestroyTarget(g, 0, re, Pin(101)));
        CHECK(DlIn(g.players[0].graveyard, 101));
        CHECK(g.players[0].graveyard.size() == 7u);
        CHECK(g.players[0].life == life0);
        CHECK(g.players[1].life == life1);
        CHECK(DlFind(g, 100070) != nullptr);
    }
    {
        // Seven cards, the target gone: the spell does not resolve -- no damage either (CR 608.2b).
        GameState g = s;
        DlFillGraveyard(g, 7);
        CHECK_FALSE(ResolveDestroyTarget(g, 0, re, Pin(424242)));
        CHECK(g.players[0].life == life0);
        CHECK(g.players[1].life == life1);
        CHECK(DlFind(g, 41) != nullptr);
        CHECK(DlFind(g, 100070) != nullptr);
    }
    {
        // Sinkhole never sweeps, whatever the graveyard holds.
        GameState g = s;
        DlFillGraveyard(g, 9);
        CHECK(ResolveDestroyTarget(g, 0, DlDef("Sinkhole"), Pin(100061)));
        CHECK(g.players[1].life == life1);
        CHECK(DlFind(g, 100070) != nullptr);
    }
}

TEST_CASE("DLD-a Rancid Earth lockstep: executor and rollout agree at 6 (no sweep) and at 7 (sweep)")
{
    for (int gy : { 6, 7 })
    {
        CAPTURE(gy);
        GameState s = DlBoard();
        for (int k = 0; k < 3; ++k) { DlPut(s, "Swamp", 101 + k); }
        DlPut(s, "Mountain", 100061, 1);
        DlPut(s, "Llanowar Elves", 100070, 1);
        DlFillGraveyard(s, gy);
        s.players[0].hand.push_back(DlCard("Rancid Earth", 30));
        const int life0 = s.players[0].life;
        const int life1 = s.players[1].life;
        const std::optional<TurnSolver::Plan> hit
            = DlPlan(TurnSolver::EnumerateMainPlans(s, true), "Rancid Earth", Pin(100061));
        REQUIRE(hit.has_value());
        DlWorlds w;
        w.Run(s, *hit);
        const bool sweep = gy >= 7;
        w.Check([&](const GameState& g) {
            CHECK(DlFind(g, 100061) == nullptr);
            CHECK(DlIn(g.players[0].graveyard, 30));
            CHECK(g.players[0].life == life0 - (sweep ? 1 : 0));
            CHECK(g.players[1].life == life1 - (sweep ? gamesetup::OpponentHeads() : 0));
            CHECK((DlFind(g, 100070) == nullptr) == sweep);
        });
    }
}

TEST_CASE("DLD-a Rancid Earth keys: GyR_SelfSize folds the graveyard size; the sweeper lists know the card")
{
    CHECK((GoldFishRunner::DeckGraveyardReaders(DlDeckWith("Rancid Earth")) & GyR_SelfSize) != 0);
    CHECK((GoldFishRunner::DeckGraveyardReaders(DlDeckWith("Sinkhole")) & GyR_SelfSize) == 0);
    CHECK((GoldFishRunner::DeckGraveyardReaders(DlDeckWith("Helldozer")) & GyR_SelfSize) == 0);
    GameState a = DlBoard();
    DlPut(a, "Swamp", 101);
    a.deck_gy_readers = GyR_SelfSize;
    DlFillGraveyard(a, 6);
    GameState b = a;
    b.players[0].graveyard.push_back(DlCard("Sinkhole", 599));   // 7: across threshold
    CHECK(TurnSolver::DedupKeyOf(a) != TurnSolver::DedupKeyOf(b));
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(b));
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap sa = snap(a), sb = snap(b);
    if (sa.comparable && sb.comparable) { CHECK(sa.exact != sb.exact); }
    // The sweeper lists: the reflection pre-check, and the duel opponent profile (has_sweepers -> hold-back).
    CHECK(dmgrx::DefCanDamageCreatures(DlDef("Rancid Earth")));
    CHECK_FALSE(dmgrx::DefCanDamageCreatures(DlDef("Sinkhole")));
    auto sweepers = [](const char* card)
    {
        const Decklist d = DlDeckWith(card);
        const DecisionProvider& gold = DetectDecisionProvider(d);
        return duelprov::DeriveOpponentProfile(d, duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{}))
            .creature_sweepers;
    };
    CHECK(sweepers("Rancid Earth") == 4);
    CHECK(sweepers("Sinkhole") == 0);
}

// ================================================================================================================
// Helldozer -- PermAbilityMode::TapDestroyLand
// ================================================================================================================

TEST_CASE("DLD-a Helldozer: one activation per opposing land class at {B}{B}{B}; sickness / mana / tapped gates")
{
    GameState s = DlBoard();
    DlPut(s, "Helldozer", 5);
    for (int k = 0; k < 3; ++k) { DlPut(s, "Swamp", 10 + k); }
    DlPut(s, "Mountain", 100030, 1);
    DlPut(s, "Mountain", 100031, 1);
    DlPut(s, "Stomping Ground", 100032, 1);
    const std::vector<Action> acts = DlModeActs(s, Action::AbilityMode::TapDestroyLand);
    const std::set<int> t = DlTargets(acts);
    CHECK(t.count(100032) == 1);
    CHECK(t.count(100030) + t.count(100031) == 1);
    if (!DecisionUnpruned(UnprunedGate::CounterDestroy))
    {
        CHECK(t.size() == 2u);
        for (int k = 0; k < 3; ++k) { CHECK(t.count(10 + k) == 0); }   // the root's S13 own-target prune
    }
    for (const Action& a : acts)
    {
        CHECK(a.sac_source_id == 5);
        CHECK(a.cost.black == 3);
        CHECK(a.cost.ManaValue() == 3);
    }
    GameState sick = s;
    for (Permanent& p : sick.battlefield) { if (p.card.m_number == 5) { p.entered_this_turn = true; } }
    CHECK(DlModeActs(sick, Action::AbilityMode::TapDestroyLand).empty());   // CR 302.6
    GameState poor = s;
    poor.battlefield.erase(std::remove_if(poor.battlefield.begin(), poor.battlefield.end(),
                                          [](const Permanent& p) { return p.card.m_number == 12; }),
                           poor.battlefield.end());
    CHECK(DlModeActs(poor, Action::AbilityMode::TapDestroyLand).empty());   // two Swamps: {B}{B}{B} unpaid
    GameState tapped = s;
    for (Permanent& p : tapped.battlefield) { if (p.card.m_number == 5) { p.tapped = true; } }
    CHECK(DlModeActs(tapped, Action::AbilityMode::TapDestroyLand).empty());
}

TEST_CASE("DLD-a Helldozer resolution: nonbasic -> untapped, basic -> tapped, in both worlds; stale pin no-op")
{
    GameState s = DlBoard();
    DlPut(s, "Helldozer", 5);
    for (int k = 0; k < 3; ++k) { DlPut(s, "Swamp", 10 + k); }
    DlPut(s, "Mountain", 100030, 1);
    DlPut(s, "Stomping Ground", 100032, 1);
    std::optional<Action> nonbasic, basic;
    for (const Action& a : DlModeActs(s, Action::AbilityMode::TapDestroyLand))
    {
        if (a.sac_victim_id == 100032) { nonbasic = a; }
        if (a.sac_victim_id == 100030) { basic = a; }
    }
    REQUIRE(nonbasic.has_value());
    REQUIRE(basic.has_value());
    {
        DlWorlds w;
        w.Run(s, DlOnePlan(*nonbasic));
        w.Check([](const GameState& g) {
            CHECK(DlFind(g, 100032) == nullptr);
            CHECK(DlIn(g.players[1].graveyard, 100032));
            CHECK(DlFind(g, 100030) != nullptr);
            REQUIRE(DlFind(g, 5) != nullptr);
            CHECK_FALSE(DlFind(g, 5)->tapped);            // the nonbasic untapped it
            for (int k = 0; k < 3; ++k) { CHECK(DlFind(g, 10 + k)->tapped); }   // {B}{B}{B} paid
        });
    }
    {
        DlWorlds w;
        w.Run(s, DlOnePlan(*basic));
        w.Check([](const GameState& g) {
            CHECK(DlFind(g, 100030) == nullptr);
            CHECK(DlFind(g, 100032) != nullptr);
            REQUIRE(DlFind(g, 5) != nullptr);
            CHECK(DlFind(g, 5)->tapped);                  // a basic: it stays tapped
        });
    }
    // The pinned target gone: PermAbilitySourceLive refuses (nothing is paid for nothing).
    GameState g = s;
    g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(),
                                       [](const Permanent& p) { return p.card.m_number == 100032; }),
                        g.battlefield.end());
    const TapTargetPumpPinScope pin(100032, 0);
    CHECK_FALSE(PermAbilitySourceLive(g, 0, 5, PermAbilityMode::TapDestroyLand));
}

TEST_CASE("DLD-a Helldozer: the nonbasic untap moves the site-9 activation key (a second activation is findable)")
{
    GameState s = DlBoard();
    DlPut(s, "Helldozer", 5);
    for (int k = 0; k < 6; ++k) { DlPut(s, "Swamp", 10 + k); }
    DlPut(s, "Mountain", 100030, 1);
    DlPut(s, "Stomping Ground", 100032, 1);
    const std::vector<uint64_t> before = TurnSolver::SnapshotActivatableAbilities(s);
    auto pay = [](GameState& g)
    {   // the caller's half of the cost: {T} and {B}{B}{B}
        for (Permanent& p : g.battlefield)
        { if (p.card.m_number == 5 || (p.card.m_number >= 10 && p.card.m_number <= 12)) { p.tapped = true; } }
    };
    GameState r = s;
    pay(r);
    {
        const TapTargetPumpPinScope pin(100032, 0);
        ApplyPermAbility(r, 0, 5, PermAbilityMode::TapDestroyLand);
    }
    CHECK(DlFind(r, 100032) == nullptr);
    REQUIRE(DlFind(r, 5) != nullptr);
    CHECK_FALSE(DlFind(r, 5)->tapped);
    CHECK(r.cast_untap_refunds == static_cast<std::uint8_t>(s.cast_untap_refunds + 1));
    const std::vector<uint64_t> after = TurnSolver::SnapshotActivatableAbilities(r);
    bool fresh = false;
    for (uint64_t k : after) { if (std::find(before.begin(), before.end(), k) == before.end()) { fresh = true; } }
    CHECK(fresh);                                         // a NEW key: site 9 re-plans the rest of the main
    // A basic target: no untap, no counter bump.
    GameState b = s;
    pay(b);
    {
        const TapTargetPumpPinScope pin(100030, 0);
        ApplyPermAbility(b, 0, 5, PermAbilityMode::TapDestroyLand);
    }
    CHECK(DlFind(b, 100030) == nullptr);
    CHECK(DlFind(b, 5)->tapped);
    CHECK(b.cast_untap_refunds == s.cast_untap_refunds);
}

TEST_CASE("DLD-a W3-OFF Helldozer / Strip Mine / Wasteland: the responder may destroy X's land off-turn")
{
    using duelhook::Window;
    using duelhook::WindowBit;
    DlDef("Helldozer");   // loads the database
    GameState X = DuelFresh();
    GameState own = DuelFresh();
    DlPut(X, "Mountain", 100030, 0);
    DlPut(X, "Stomping Ground", 100032, 0);
    Ours(own, X, "Helldozer", 50);
    for (int k = 0; k < 3; ++k) { Ours(own, X, "Swamp", 60 + k); }
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0);
    const std::vector<int> atk;
    const std::vector<duelresp::Option> m = MenuAt(X, own, Window::EndStep, atk);
    const duelresp::Option* nb = Labelled(m, "Helldozer -> Stomping Ground");
    const duelresp::Option* bs = Labelled(m, "Helldozer -> Mountain");
    REQUIRE(nb != nullptr);
    REQUIRE(bs != nullptr);
    CHECK(nb->spell_def == nullptr);                      // an ability, not a spell
    {
        GameState x2 = X;
        if (nb->pay_active) { nb->pay_active(x2); }
        if (nb->resolve) { nb->resolve(x2); }
        CHECK(DlIndex(x2, 100032) < 0);
        CHECK(DlIndex(x2, 100030) >= 0);
        REQUIRE(DlIndex(x2, duel::kProjBase + 50) >= 0);
        CHECK_FALSE(x2.battlefield[static_cast<std::size_t>(DlIndex(x2, duel::kProjBase + 50))].tapped);   // untapped
        GameState o2 = own;
        if (nb->pay) { nb->pay(o2); }
        if (nb->resolve_own) { nb->resolve_own(o2); }
        CHECK_FALSE(o2.battlefield[static_cast<std::size_t>(DlIndex(o2, 50))].tapped);
        int tapped_swamps = 0;
        for (int k = 0; k < 3; ++k) { tapped_swamps += o2.battlefield[static_cast<std::size_t>(DlIndex(o2, 60 + k))].tapped ? 1 : 0; }
        CHECK(tapped_swamps == 3);                        // {B}{B}{B} paid in our own state
    }
    {
        GameState x2 = X;
        if (bs->pay_active) { bs->pay_active(x2); }
        if (bs->resolve) { bs->resolve(x2); }
        CHECK(DlIndex(x2, 100030) < 0);
        REQUIRE(DlIndex(x2, duel::kProjBase + 50) >= 0);
        CHECK(x2.battlefield[static_cast<std::size_t>(DlIndex(x2, duel::kProjBase + 50))].tapped);         // basic: stays
        GameState o2 = own;
        if (bs->pay) { bs->pay(o2); }
        if (bs->resolve_own) { bs->resolve_own(o2); }
        CHECK(o2.battlefield[static_cast<std::size_t>(DlIndex(o2, 50))].tapped);
    }
    // A tapped or summoning-sick Helldozer offers nothing.
    {
        GameState Xs = DuelFresh();
        GameState owns = DuelFresh();
        DlPut(Xs, "Stomping Ground", 100032, 0);
        Ours(owns, Xs, "Helldozer", 50);
        for (int k = 0; k < 3; ++k) { Ours(owns, Xs, "Swamp", 60 + k); }
        owns.battlefield[static_cast<std::size_t>(DlIndex(owns, 50))].entered_this_turn = true;
        CHECK(Labelled(MenuAt(Xs, owns, Window::EndStep, atk), "Helldozer") == nullptr);
    }
    // Strip Mine: {T}, sacrifice it -- every X land; Wasteland: the nonbasic only.
    {
        GameState Xs = DuelFresh();
        GameState owns = DuelFresh();
        DlPut(Xs, "Mountain", 100030, 0);
        DlPut(Xs, "Stomping Ground", 100032, 0);
        Ours(owns, Xs, "Strip Mine", 51);
        Ours(owns, Xs, "Wasteland", 52);
        CHECK((opresp::Windows(owns) & WindowBit(Window::EndStep)) != 0);
        const std::vector<duelresp::Option> sm = MenuAt(Xs, owns, Window::EndStep, atk);
        CHECK(Labelled(sm, "Strip Mine -> Mountain") != nullptr);
        CHECK(Labelled(sm, "Wasteland -> Mountain") == nullptr);
        const duelresp::Option* w = Labelled(sm, "Wasteland -> Stomping Ground");
        REQUIRE(w != nullptr);
        GameState x2 = Xs;
        if (w->pay_active) { w->pay_active(x2); }
        if (w->resolve) { w->resolve(x2); }
        CHECK(DlIndex(x2, 100032) < 0);
        CHECK(DlIndex(x2, duel::kProjBase + 52) < 0);    // the projection sacrificed
        GameState o2 = owns;
        if (w->pay) { w->pay(o2); }
        CHECK(DlIndex(o2, 52) < 0);                       // sacrificed as the cost
        CHECK(DlIn(o2.players[0].graveyard, 52));
        CHECK(DlIndex(o2, 51) >= 0);
    }
}

// ================================================================================================================
// Victim of Night -- destroy_target_non_subtype as a list
// ================================================================================================================

TEST_CASE("DLD-a Victim of Night: non-Vampire / non-Werewolf / non-Zombie; our Helldozer is never a target")
{
    const CardDefinition& v = DlDef("Victim of Night");
    const CardDefinition& rend = DlDef("Rend Flesh");
    GameState s = DlBoard();
    DlPut(s, "Bloodthrone Vampire", 31, 1);
    DlPut(s, "Moonrage Brute", 32, 1);
    DlPut(s, "Diregraf Ghoul", 33, 1);
    DlPut(s, "Llanowar Elves", 34, 1);
    DlPut(s, "Ornithopter of Paradise", 35, 1);           // an artifact creature: legal (not Go for the Throat's filter)
    DlPut(s, "Helldozer", 36, 0);                         // our own Zombie
    DlPut(s, "Hinata, Dawn-Crowned", 37, 1);              // a Spirit
    auto legal = [&](const CardDefinition& d, int num)
    { return MillRemovalTargetLegal(s, 0, d, s.battlefield[static_cast<std::size_t>(DlIndex(s, num))]); };
    CHECK_FALSE(legal(v, 31));
    CHECK_FALSE(legal(v, 32));
    CHECK_FALSE(legal(v, 33));
    CHECK(legal(v, 34));
    CHECK(legal(v, 35));
    CHECK_FALSE(legal(v, 36));
    CHECK(legal(v, 37));
    // Rend Flesh (the string form): only the Spirit is refused.
    CHECK(legal(rend, 33));
    CHECK(legal(rend, 36));
    CHECK_FALSE(legal(rend, 37));
    // An all-creature-types animation counts as every listed subtype.
    GameState a = s;
    a.battlefield[static_cast<std::size_t>(DlIndex(a, 34))].is_animated = true;   // all types (no printed-types flag)
    CHECK_FALSE(MillRemovalTargetLegal(a, 0, v, a.battlefield[static_cast<std::size_t>(DlIndex(a, 34))]));
    // Resolution: the shared ResolveCreatureRemovalAt destroys a legal target and refuses an illegal one (CR 608.2b).
    GameState r = s;
    ResolveCreatureRemovalAt(r, DlIndex(r, 33), v, 0, -1);
    CHECK(DlIndex(r, 33) >= 0);
    ResolveCreatureRemovalAt(r, DlIndex(r, 34), v, 0, -1);
    CHECK(DlIndex(r, 34) < 0);
}

TEST_CASE("DLD-a W3-OFF Victim of Night joins the off-turn removal family; never on a Zombie attacker")
{
    using duelhook::Window;
    using duelhook::WindowBit;
    DlDef("Victim of Night");   // loads the database
    GameState X = DuelFresh();
    GameState own = DuelFresh();
    DlPut(X, "Llanowar Elves", 7, 0, /*tapped=*/true);
    DlPut(X, "Diregraf Ghoul", 8, 0, /*tapped=*/true);
    for (int k = 0; k < 2; ++k) { Ours(own, X, "Swamp", 60 + k); }   // {B}{B}
    own.players[0].hand.push_back(DlCard("Victim of Night", 70));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0);
    const std::vector<int> atk{ DlIndex(X, 7), DlIndex(X, 8) };
    const std::vector<duelresp::Option> m = MenuAt(X, own, Window::AfterAttackers, atk);
    const duelresp::Option* elves = Labelled(m, "Victim of Night -> Llanowar Elves");
    REQUIRE(elves != nullptr);
    CHECK(elves->spell_def != nullptr);                   // a spell: counterable
    CHECK(Labelled(m, "Victim of Night -> Diregraf Ghoul") == nullptr);
    GameState x2 = X;
    if (elves->pay_active) { elves->pay_active(x2); }
    if (elves->resolve) { elves->resolve(x2); }
    CHECK(DlIndex(x2, 7) < 0);
    CHECK(DlIndex(x2, 8) >= 0);
}
