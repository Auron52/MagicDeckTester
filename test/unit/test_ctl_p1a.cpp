// P1a (control decks, docs/design/control-decks-integration-plan.md §5 P1, the SPELLS half): THE TYPED DESTROY-TARGET
// ROUTE (SpellEffects.h DestroyTargetSpec). Ancient Grudge, Smash, Shattering Pulse, Embereth Shieldbreaker // Battle
// Display, Stone Rain, Molten Rain, Pillage, Roiling Terrain, Maelstrom Pulse, Abrupt Decay.
//   * legality (type / nonland / MV cap; Force of Vigor's predicate delegates, unchanged);
//   * the target is a SEARCHED cast axis: one variant per class, pinned "FV<n>", distinct in the plan dedup (hand AND
//     graveyard casts), the USER's S13 own-target prune at the root provider (MTG_UNPRUNE=counterdestroy restores);
//   * lockstep: the rollout's ApplyPlan and the executor's AIEngine::TakeTurn reach the same board;
//   * "did it resolve": a gone / illegal target -> no rider, no buyback return, the printed card to the graveyard;
//   * riders: Smash's draw, Molten Rain's nonbasic damage, Roiling Terrain's graveyard-land damage, Maelstrom Pulse's
//     same-name sweep (a duel projection's " (opp)" suffix is not part of the name);
//   * Shattering Pulse's mana buyback returns the card; Ancient Grudge's flashback is fanned and exiled; Battle
//     Display's adventure stages the Shieldbreaker on resolution;
//   * the plan §8 land ORDER; the goldfish lock trait.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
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
const CardDefinition& P1Def(const std::string& name)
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

Card P1Card(const std::string& name, int number)
{
    Card c = P1Def(name).card;
    c.m_number = number;
    return c;
}

int P1Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = P1Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState P1Board()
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
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(P1Card("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(P1Card("Plains", 100900 + k)); }
    return s;
}

const Permanent* P1Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

bool P1In(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

std::string Pin(int number) { return DestroyUpToArtEnchPin({ number }); }

// Every distinct pin a single-action plan casting `name` (from `kind`) carries.
std::set<std::string> P1Pins(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                             Action::Kind kind = Action::Kind::CastFromHand, int kicked = -1, int adventure = -1)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != kind || a.card_name.str() != name) { continue; }
        if (kicked >= 0 && a.kicked != (kicked == 1)) { continue; }
        if (adventure >= 0 && a.adventure != (adventure == 1)) { continue; }
        out.insert(a.tutor_target.str());
    }
    return out;
}

std::optional<TurnSolver::Plan> P1Plan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                       const std::string& pin, Action::Kind kind = Action::Kind::CastFromHand,
                                       int kicked = -1, int adventure = -1)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != kind || a.card_name.str() != name || a.tutor_target.str() != pin) { continue; }
        if (kicked >= 0 && a.kicked != (kicked == 1)) { continue; }
        if (adventure >= 0 && a.adventure != (adventure == 1)) { continue; }
        return p;
    }
    return std::nullopt;
}

struct P1Worlds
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

Decklist P1DeckWith(const char* card)
{
    Decklist d;
    for (int k = 0; k < 4; ++k) { d.mainboard.push_back(P1Card(card, 1 + k)); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(P1Card("Mountain", 10 + k)); }
    return d;
}
}   // namespace

TEST_CASE("P1a params: every spell carries its spec; the riders and the buyback face are wired")
{
    CHECK(P1Def("Smash").params.destroy_target_type_mask == kDestroyTypeArtifact);
    CHECK(P1Def("Smash").params.destroy_then_draw == 1);
    CHECK(P1Def("Ancient Grudge").params.flashback_cost.has_value());
    CHECK(P1Def("Stone Rain").params.destroy_target_type_mask == kDestroyTypeLand);
    CHECK(P1Def("Pillage").params.destroy_target_type_mask == (kDestroyTypeArtifact | kDestroyTypeLand));
    CHECK(P1Def("Pillage").params.destroy_target_no_regenerate);
    CHECK(P1Def("Molten Rain").params.destroy_target_nonbasic_damage_controller == 2);
    CHECK(P1Def("Roiling Terrain").params.destroy_target_damage_controller_gy_lands);
    CHECK(P1Def("Maelstrom Pulse").params.destroy_target_nonland_permanent);
    CHECK(P1Def("Maelstrom Pulse").params.destroy_same_name_as_target);
    CHECK(P1Def("Abrupt Decay").params.destroy_target_max_mv == 3);
    CHECK(P1Def("Abrupt Decay").params.cant_be_countered);
    CHECK(P1Def("Embereth Shieldbreaker").params.adventure_face_name == "Battle Display");
    CHECK(P1Def("Battle Display").params.adventure_parent_name == "Embereth Shieldbreaker");
    // Shattering Pulse: the buyback is the kicker face, which returns to hand on resolution.
    const CardDefinition& sp = P1Def("Shattering Pulse");
    CHECK(sp.params.kicker_is_buyback);
    const CardDefinition& face = P1Def("Shattering Pulse (Kicked)");
    CHECK(face.card.m_mana_cost.ManaValue() == 5);
    CHECK(IsManaBuybackFace(face));
    CHECK_FALSE(IsManaBuybackFace(sp));
    CHECK(IsBuybackResolved(face, ""));
    CHECK(HasExactDestroyTarget(face.params));
    // Exact specs only; Force of Vigor stays the "up to" spec.
    CHECK(DestroyTargetSpecOf(P1Def("Smash").params).Exact());
    CHECK(DestroyTargetSpecOf(P1Def("Force of Vigor").params).Active());
    CHECK_FALSE(DestroyTargetSpecOf(P1Def("Force of Vigor").params).Exact());
    CHECK_FALSE(HasExactDestroyTarget(P1Def("Force of Vigor").params));
}

TEST_CASE("P1a legality: type, nonland, the MV cap; Force of Vigor's predicate is unchanged")
{
    GameState s = P1Board();
    const int ring  = P1Put(s, "Sol Ring", 100050, 1);
    const int mtn   = P1Put(s, "Mountain", 100061, 1);
    const int expl  = P1Put(s, "Exploration", 100062, 1);
    const int big   = P1Put(s, "Mythic Proportions", 100063, 1);
    auto legal = [&](const char* card, int bi)
    {
        const CardDefinition& d = P1Def(card);
        return DestroyTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(bi)], DestroyTargetSpecOf(d.params),
                                  d.card.m_color_mask);
    };
    CHECK(legal("Smash", ring));
    CHECK_FALSE(legal("Smash", mtn));
    CHECK_FALSE(legal("Smash", expl));
    CHECK(legal("Stone Rain", mtn));
    CHECK_FALSE(legal("Stone Rain", ring));
    CHECK(legal("Pillage", ring));
    CHECK(legal("Pillage", mtn));
    CHECK(legal("Maelstrom Pulse", ring));
    CHECK(legal("Maelstrom Pulse", expl));
    CHECK(legal("Maelstrom Pulse", big));
    CHECK_FALSE(legal("Maelstrom Pulse", mtn));
    CHECK(legal("Abrupt Decay", ring));                  // MV 1
    CHECK(legal("Abrupt Decay", expl));                  // MV 1
    CHECK_FALSE(legal("Abrupt Decay", big));             // MV > 3
    CHECK_FALSE(legal("Abrupt Decay", mtn));             // a land
    // Force of Vigor (the delegation): artifact / enchantment, not a land.
    const std::uint32_t g = P1Def("Force of Vigor").card.m_color_mask;
    CHECK(DestroyUpToArtEnchTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(ring)], g));
    CHECK(DestroyUpToArtEnchTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(expl)], g));
    CHECK_FALSE(DestroyUpToArtEnchTargetLegal(s, 0, s.battlefield[static_cast<std::size_t>(mtn)], g));
}

TEST_CASE("P1a Smash: one searched variant per target class, distinct plans; S13 own-target prune; lockstep + draw")
{
    GameState s = P1Board();
    for (int k = 0; k < 3; ++k) { P1Put(s, "Mountain", 101 + k); }
    P1Put(s, "Izzet Signet", 45);                         // ours
    P1Put(s, "Sol Ring", 100050, 1);                      // the opponent's
    P1Put(s, "Bonesplitter", 100051, 1);                  // the opponent's
    s.players[0].hand.push_back(P1Card("Smash", 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::string> want{ Pin(100050), Pin(100051) };
    if (DecisionUnpruned(UnprunedGate::CounterDestroy)) { want.insert(Pin(45)); }
    CHECK(P1Pins(plans, "Smash") == want);                // both opponent targets survive the dedup (#DV)
    CHECK(P1Pins(plans, "Smash").count("") == 0);         // never an unpinned cast in the decision space
    const std::optional<TurnSolver::Plan> hit = P1Plan(plans, "Smash", Pin(100050));
    REQUIRE(hit.has_value());
    P1Worlds w;
    w.Run(s, *hit);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100050) == nullptr);              // destroyed...
        CHECK(P1In(g.players[1].graveyard, 100050));      // ...into its owner's graveyard
        CHECK(P1Find(g, 100051) != nullptr);              // the other class untouched
        CHECK(P1Find(g, 45) != nullptr);
        CHECK(P1In(g.players[0].graveyard, 30));          // Smash resolved
        CHECK(g.players[0].hand.size() == 1);             // and drew a card
        CHECK(g.players[0].library.size() == 7);
    });
}

TEST_CASE("P1a fizzle: a gone or illegal target -> the spell does not resolve (no draw); two Smashes on one target")
{
    GameState s = P1Board();
    P1Put(s, "Sol Ring", 100050, 1);
    P1Put(s, "Mountain", 100061, 1);
    const CardDefinition& smash = P1Def("Smash");
    {
        GameState g = s;
        CHECK_FALSE(ResolveDestroyTarget(g, 0, smash, Pin(424242)));   // not on the battlefield
        CHECK(g.players[0].hand.empty());
        CHECK(g.players[0].library.size() == 8);
    }
    {
        GameState g = s;
        CHECK_FALSE(ResolveDestroyTarget(g, 0, smash, Pin(100061)));   // a land: illegal for Smash
        CHECK(P1Find(g, 100061) != nullptr);
        CHECK(g.players[0].hand.empty());
    }
    {
        GameState g = s;
        CHECK(ResolveDestroyTarget(g, 0, smash, Pin(100050)));
        CHECK(P1Find(g, 100050) == nullptr);
        CHECK(g.players[0].hand.size() == 1);
    }
    // Both worlds: two Smashes aimed at the one Sol Ring. The first resolves (destroy + draw); the second's target is
    // gone, so it does not resolve: no second draw, and it still goes to the graveyard.
    GameState t = P1Board();
    for (int k = 0; k < 6; ++k) { P1Put(t, "Mountain", 101 + k); }
    P1Put(t, "Sol Ring", 100050, 1);
    t.players[0].hand.push_back(P1Card("Smash", 30));
    t.players[0].hand.push_back(P1Card("Smash", 32));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(t, true);
    std::optional<TurnSolver::Plan> both;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 2) { continue; }
        bool ok = true;
        for (const Action& a : p.actions)
        { ok = ok && a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Smash" && a.tutor_target.str() == Pin(100050); }
        if (ok) { both = p; break; }
    }
    REQUIRE(both.has_value());
    P1Worlds w;
    w.Run(t, *both);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100050) == nullptr);
        CHECK(P1In(g.players[0].graveyard, 30));
        CHECK(P1In(g.players[0].graveyard, 32));
        CHECK(g.players[0].hand.size() == 1);             // ONE draw: the second Smash did not resolve
    });
}

TEST_CASE("P9 wiring: Pillage's \"It can't be regenerated\" ignores a regeneration shield; Smash's destroy does not")
{
    // P9's shield is live, so the flag that was inert before it (destroy_target_no_regenerate) must now be read.
    GameState s = P1Board();
    P1Put(s, "Sol Ring", 100050, 1);
    REQUIRE(GrantRegenShield(s, 100050));
    {
        GameState g = s;
        CHECK(ResolveDestroyTarget(g, 0, P1Def("Smash"), Pin(100050)));
        REQUIRE(P1Find(g, 100050) != nullptr);              // regenerated: the shield was used ...
        CHECK(P1Find(g, 100050)->RegenShields() == 0);
        CHECK(P1Find(g, 100050)->tapped);                   // ... and it is tapped (CR 701.15b)
    }
    {
        GameState g = s;
        CHECK(ResolveDestroyTarget(g, 0, P1Def("Pillage"), Pin(100050)));
        CHECK(P1Find(g, 100050) == nullptr);                // CR 701.15c: no shield is used
    }
}

TEST_CASE("P1a Shattering Pulse: the buyback cast returns the card on resolution; a fizzled buyback goes to the graveyard")
{
    GameState s = P1Board();
    for (int k = 0; k < 5; ++k) { P1Put(s, "Mountain", 101 + k); }
    P1Put(s, "Sol Ring", 100050, 1);
    s.players[0].hand.push_back(P1Card("Shattering Pulse", 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(P1Pins(plans, "Shattering Pulse", Action::Kind::CastFromHand, /*kicked=*/1) == std::set<std::string>{ Pin(100050) });
    CHECK(P1Pins(plans, "Shattering Pulse", Action::Kind::CastFromHand, /*kicked=*/0) == std::set<std::string>{ Pin(100050) });
    const std::optional<TurnSolver::Plan> bb = P1Plan(plans, "Shattering Pulse", Pin(100050), Action::Kind::CastFromHand, 1);
    REQUIRE(bb.has_value());
    P1Worlds w;
    w.Run(s, *bb);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100050) == nullptr);
        CHECK(P1In(g.players[0].hand, 30));               // bought back...
        CHECK_FALSE(P1In(g.players[0].graveyard, 30));
        for (const Card& c : g.players[0].hand)
        { if (c.m_number == 30) { CHECK(c.m_name.str() == "Shattering Pulse"); } }   // ...as the printed card
    });
    // The fizzle filing (CR 702.27a): the printed card, not the "(Kicked)" face, and not back to hand.
    const Card filed = FizzledSpellCard(P1Def("Shattering Pulse (Kicked)"), P1Card("Shattering Pulse (Kicked)", 30));
    CHECK(filed.m_name.str() == "Shattering Pulse");
    CHECK(filed.m_number == 30);
}

TEST_CASE("P1a Ancient Grudge flashback: the graveyard cast is fanned per target (distinct plans) and exiled")
{
    GameState s = P1Board();
    P1Put(s, "Forest", 101);
    P1Put(s, "Sol Ring", 100050, 1);
    P1Put(s, "Bonesplitter", 100051, 1);
    s.players[0].graveyard.push_back(P1Card("Ancient Grudge", 31));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(P1Pins(plans, "Ancient Grudge", Action::Kind::CastFromGraveyard)
          == std::set<std::string>{ Pin(100050), Pin(100051) });
    const std::optional<TurnSolver::Plan> fb
        = P1Plan(plans, "Ancient Grudge", Pin(100051), Action::Kind::CastFromGraveyard);
    REQUIRE(fb.has_value());
    P1Worlds w;
    w.Run(s, *fb);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100051) == nullptr);
        CHECK(P1Find(g, 100050) != nullptr);
        CHECK(P1In(g.exile, 31));                         // flashback: exiled
        CHECK_FALSE(P1In(g.players[0].graveyard, 31));
    });
}

TEST_CASE("P1a Battle Display: the adventure cast is fanned; resolved -> the Shieldbreaker is staged; fizzled -> graveyard")
{
    GameState s = P1Board();
    P1Put(s, "Mountain", 101);
    P1Put(s, "Sol Ring", 100050, 1);
    s.players[0].hand.push_back(P1Card("Embereth Shieldbreaker", 33));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    CHECK(P1Pins(plans, "Embereth Shieldbreaker", Action::Kind::CastFromHand, -1, /*adventure=*/1)
          == std::set<std::string>{ Pin(100050) });
    const std::optional<TurnSolver::Plan> adv
        = P1Plan(plans, "Embereth Shieldbreaker", Pin(100050), Action::Kind::CastFromHand, -1, 1);
    REQUIRE(adv.has_value());
    P1Worlds w;
    w.Run(s, *adv);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100050) == nullptr);
        // On an adventure: castable from exile. The rollout keeps it in hand flagged m_is_staged; the executor's
        // TakeTurn returns an unplayed staged card to Player::staged_cards at its tail (ReturnStagedFromHand).
        bool staged = false;
        for (const Card& c : g.players[0].hand)
        { if (c.m_number == 33 && c.m_name.str() == "Embereth Shieldbreaker" && c.m_is_staged) { staged = true; } }
        for (const StagedCard& sc : g.players[0].staged_cards)
        { if (sc.card.m_number == 33 && sc.card.m_name.str() == "Embereth Shieldbreaker") { staged = true; } }
        CHECK(staged);
        CHECK_FALSE(P1In(g.players[0].graveyard, 33));
    });
    const Card filed = FizzledSpellCard(P1Def("Battle Display"), P1Card("Battle Display", 33));
    CHECK(filed.m_name.str() == "Embereth Shieldbreaker");   // CR 715.4: the card, to the graveyard
    CHECK(filed.m_number == 33);
}

TEST_CASE("P1a Molten Rain / Roiling Terrain: the damage riders read the land's last known information")
{
    GameState s = P1Board();
    P1Put(s, "Sacred Foundry", 100060, 1);
    P1Put(s, "Mountain", 100061, 1);
    const int life = s.players[1].life;
    {
        GameState g = s;
        CHECK(ResolveDestroyTarget(g, 0, P1Def("Molten Rain"), Pin(100060)));
        CHECK(P1Find(g, 100060) == nullptr);
        CHECK(g.players[1].life == life - 2);             // nonbasic: 2 to its controller
    }
    {
        GameState g = s;
        CHECK(ResolveDestroyTarget(g, 0, P1Def("Molten Rain"), Pin(100061)));
        CHECK(g.players[1].life == life);                 // basic: no damage
    }
    {
        GameState g = s;
        CHECK_FALSE(ResolveDestroyTarget(g, 0, P1Def("Molten Rain"), Pin(424242)));
        CHECK(g.players[1].life == life);                 // did not resolve: no rider
    }
    {
        GameState g = s;
        g.players[1].graveyard.push_back(P1Card("Mountain", 100070));
        g.players[1].graveyard.push_back(P1Card("Plains", 100071));
        g.players[1].graveyard.push_back(P1Card("Sol Ring", 100072));   // not a land card
        CHECK(ResolveDestroyTarget(g, 0, P1Def("Roiling Terrain"), Pin(100061)));
        CHECK(g.players[1].life == life - 3);             // two land cards + the destroyed Mountain
    }
}

TEST_CASE("P1a Maelstrom Pulse: same-name sweep across sides (the ' (opp)' suffix is not the name); classes fold by name")
{
    GameState s = P1Board();
    P1Put(s, "Llanowar Elves", 100070, 1);
    P1Put(s, "Llanowar Elves", 100071, 1);
    P1Put(s, "Llanowar Elves", 46, 0);
    Permanent proj;
    proj.card = P1Card("Llanowar Elves", 700100);
    proj.card.m_name = "Llanowar Elves (opp)";
    proj.card.RehashName();
    proj.def_absent = true;
    proj.controller_index = proj.owner_index = 1;
    s.battlefield.push_back(proj);
    P1Put(s, "Sol Ring", 100050, 1);
    CHECK(SameNameKey(s.battlefield[3]) == "Llanowar Elves");
    const CardDefinition& pulse = P1Def("Maelstrom Pulse");
    const std::vector<int> reps = DestroyTargetClassReps(s, 0, DestroyTargetSpecOf(pulse.params),
                                                         pulse.card.m_color_mask, /*same_name=*/true);
    CHECK(reps.size() == 2);                              // the Elves (one name class) and the Sol Ring
    for (int bi : reps)
    {
        if (s.battlefield[static_cast<std::size_t>(bi)].card.IsCreature())
        { CHECK(s.battlefield[static_cast<std::size_t>(bi)].controller_index == 1); }   // an opposing representative
    }
    GameState g = s;
    CHECK(ResolveDestroyTarget(g, 0, pulse, Pin(100071)));
    CHECK(P1Find(g, 100070) == nullptr);
    CHECK(P1Find(g, 100071) == nullptr);
    CHECK(P1Find(g, 46) == nullptr);                      // ours shares the name
    CHECK(P1Find(g, 700100) == nullptr);
    CHECK(P1Find(g, 100050) != nullptr);
}

TEST_CASE("P1a land ORDER (plan §8, order only): only colour source > nonbasic > untapped; every land stays offered")
{
    GameState s = P1Board();
    P1Put(s, "Mountain", 100061, 1, /*tapped=*/true);
    P1Put(s, "Sacred Foundry", 100060, 1);                // only W source, nonbasic, untapped
    P1Put(s, "Forest", 100062, 1);                        // only G source, untapped
    const std::vector<int> reps = DestroyTargetSearchReps(s, 0, P1Def("Stone Rain"));
    std::vector<int> nums;
    for (int bi : reps) { nums.push_back(s.battlefield[static_cast<std::size_t>(bi)].card.m_number); }
    CHECK(nums == std::vector<int>{ 100060, 100062, 100061 });
}

TEST_CASE("P1a goldfish lock trait: land specs are IN, artifact / nonland specs are OUT")
{
    CHECK(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Stone Rain")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Pillage")));
    CHECK(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Roiling Terrain")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Smash")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Maelstrom Pulse")));
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(P1DeckWith("Abrupt Decay")));
}

TEST_CASE("P1a E4: Acidic Slime's mandatory ETB target is searched in the goldfish -- every class, both sides, lockstep")
{
    // The goldfish opponent has real lands (USER 2026-11-17): an untapped Plains and a tapped Plains (two classes) and
    // our own Sol Ring. Every class is a pinned variant ("OT<n>"); the empty-pin base (the provider's live pick) stays.
    GameState s = P1Board();
    for (int k = 0; k < 5; ++k) { P1Put(s, "Forest", 101 + k); }
    P1Put(s, "Sol Ring", 45);
    P1Put(s, "Plains", 100001, 1);
    P1Put(s, "Plains", 100002, 1, /*tapped=*/true);
    s.players[0].hand.push_back(P1Card("Acidic Slime", 30));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::string> pins = P1Pins(plans, "Acidic Slime");
    CHECK(pins.count(OpposingEtbPin(100001)) == 1);
    CHECK(pins.count(OpposingEtbPin(100002)) == 1);
    CHECK(pins.count(OpposingEtbPin(45)) == 1);          // mandatory: an own target is a real option, no prune
    CHECK(pins.count(std::string()) == 1);               // the live-board base
    // Our five untapped Forests are ONE identity class (whatever the cast taps, the pin names one representative).
    int forest_pins = 0;
    for (int k = 0; k < 5; ++k) { forest_pins += static_cast<int>(pins.count(OpposingEtbPin(101 + k))); }
    CHECK(forest_pins <= 1);
    const std::optional<TurnSolver::Plan> tapped = P1Plan(plans, "Acidic Slime", OpposingEtbPin(100002));
    REQUIRE(tapped.has_value());
    P1Worlds w;
    w.Run(s, *tapped);
    w.Check([](const GameState& g) {
        CHECK(P1Find(g, 100002) == nullptr);             // the searched target, not the provider's untapped pick
        CHECK(P1Find(g, 100001) != nullptr);
        CHECK(P1Find(g, 45) != nullptr);
        CHECK(P1Find(g, 30) != nullptr);                 // the Slime itself is on the battlefield
    });
}
