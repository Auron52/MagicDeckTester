// DAMAGE REFLECTION PIPELINE (core/DamageReflection.h, dmgrx::) -- design step 1, the core with no cards.
// docs/design/damage-reflection-pipeline.md section 2 / section 10 step 1.
//
// A symmetric sweep on an ARMED board (GameState::reflect_armed) is ONE damage event of the shared
// pipeline: marked damage, then ONE state-based-action pass that mirrors the executor's
// GameEngine::CheckStateBasedActions (lethal damage kills, indestructible saves, Equipment detaches;
// the card goes to its OWNER's graveyard, CR 400.3) plus what the pipeline needs inline (an orphaned Aura goes to the
// graveyard in the same pass; death watchers fire once per death). The unarmed board keeps the legacy
// PerformDamageAllCreatures body, pinned at the end.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/BoardIdentity.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/UpkeepPriority.h"
#include "deck/DeckLoader.h"
#include "mtg_test_seam.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <array>
#include <functional>
#include <set>
#include <string>
#include <vector>

// Local test seams avoid extending the production TurnSolver API.
extern std::array<long long, 3> OrchardIdentityProofForTest(const GameState&, const TurnSolver::Plan&,
                                                          bool, int, bool, GameState*);
extern std::array<int, 3> OrchardCompletedListEligibilityForTest(int);
extern std::array<long long, 3> OrchardIdentitySearchFrameForTest(const GameState&, const TurnSolver::Plan&, int);
extern std::array<long long, 6> OrchardIdentityCacheBoundaryForTest(const GameState&, bool);

extern void OrchardCompletedIdentityPlansForTest(const GameState&, bool, std::vector<TurnSolver::Plan>&);
extern std::array<long long, 8> OrchardTwinDiagnosticForTest(const GameState&, bool);

namespace
{

void EnsureCardsRfx()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefRfx(const std::string& name)
{
    EnsureCardsRfx();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Permanent& PutRfx(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card              = DefRfx(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A creature token exactly as the scenario loader / CreateToken shape it (tokens have no definition).
Permanent& TokenRfx(GameState& s, int number, int controller, int pw, int tg, const std::string& sub)
{
    Permanent p;
    p.card.m_name = std::to_string(pw) + "/" + std::to_string(tg) + " " + sub + " Token";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_subtypes  = { sub };
    p.card.m_power     = pw;
    p.card.m_toughness = tg;
    p.card.m_number    = number;
    p.is_token          = true;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState ArmedState()
{
    EnsureCardsRfx();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.reflect_armed       = true;
    return s;
}

const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int GyCount(const GameState& s, int player, const std::string& name)
{
    int n = 0;
    for (const Card& c : s.players[player].graveyard) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

}   // namespace

TEST_CASE("rfx pipeline: simultaneous kill, indestructible survives, survivors keep marked damage")
{
    GameState s = ArmedState();
    TokenRfx(s, 901, 0, 1, 1, "Goblin");
    TokenRfx(s, 902, 1, 2, 2, "Spirit");
    Permanent& ind = TokenRfx(s, 903, 0, 1, 1, "Construct");
    ind.temp_indestructible = true;
    TokenRfx(s, 904, 0, 3, 3, "Minotaur");
    PerformDamageAllCreatures(s, 0, DefRfx("Pyroclasm"), 2);

    CHECK(Find(s, 901) == nullptr);   // 1/1 dies
    CHECK(Find(s, 902) == nullptr);   // 2/2 dies in the SAME pass (simultaneous, CR 608.2)
    REQUIRE(Find(s, 903) != nullptr); // indestructible: lethal damage does not destroy it
    CHECK(Find(s, 903)->damage == 2);
    REQUIRE(Find(s, 904) != nullptr); // 3/3 survives 2 with the damage marked
    CHECK(Find(s, 904)->damage == 2);
    CHECK(dmgrx::t_frame.depth == 0);
    CHECK(dmgrx::t_frame.stack.empty());
}

TEST_CASE("rfx pipeline: a dead creature goes to its OWNER's graveyard (CR 400.3), whoever controls it")
{
    GameState s = ArmedState();
    Permanent& stolen = PutRfx(s, "Boros Reckoner", 911, /*controller=*/0);
    stolen.owner_index = 1;   // the opponent's card, under our control (a steal)
    dmgrx::Sweep(s, 0, DefRfx("Pyroclasm"), 13);
    CHECK(Find(s, 911) == nullptr);
    CHECK(GyCount(s, 1, "Boros Reckoner") == 1);
    CHECK(GyCount(s, 0, "Boros Reckoner") == 0);
}

TEST_CASE("rfx pipeline: an Aura on a dead host goes to the graveyard in the same pass; Equipment detaches")
{
    GameState s = ArmedState();
    PutRfx(s, "Boros Reckoner", 921);
    Permanent& armor = PutRfx(s, "Ethereal Armor", 922);
    armor.aura_attached_to = 921;
    Permanent& eq = PutRfx(s, "Bonesplitter", 923);
    eq.equipped_to = 921;
    dmgrx::Sweep(s, 0, DefRfx("Pyroclasm"), 13);

    CHECK(Find(s, 921) == nullptr);
    CHECK(Find(s, 922) == nullptr);                    // CR 704.5m, inline
    CHECK(GyCount(s, 0, "Ethereal Armor") == 1);
    REQUIRE(Find(s, 923) != nullptr);                  // the Equipment stays ...
    CHECK(Find(s, 923)->equipped_to == 0);             // ... unattached (CR 301.5c)
}

TEST_CASE("rfx pipeline: death watchers fire exactly once per death (OnCreatureDies, FireOppCreatureDies)")
{
    GameState s = ArmedState();
    // Slimefoot (2/3): "Whenever a Saproling you control dies, Slimefoot deals 1 damage to each opponent
    // and you gain 1 life." Massacre Wurm (6/5): "Whenever a creature an opponent controls dies, that
    // player loses 2 life." Pyroclasm's 2 kills the four 1/1s and neither watcher.
    PutRfx(s, "Slimefoot, the Stowaway", 931);
    PutRfx(s, "Massacre Wurm", 932);
    TokenRfx(s, 933, 0, 1, 1, "Saproling");
    TokenRfx(s, 934, 0, 1, 1, "Saproling");
    TokenRfx(s, 935, 1, 1, 1, "Spirit");
    TokenRfx(s, 936, 1, 1, 1, "Spirit");
    const int me0 = s.players[0].life, opp0 = s.players[1].life;
    PerformDamageAllCreatures(s, 0, DefRfx("Pyroclasm"), 2);

    REQUIRE(Find(s, 931) != nullptr);
    REQUIRE(Find(s, 932) != nullptr);
    CHECK(s.battlefield.size() == 2);
    CHECK(s.players[0].life == me0 + 2);              // Slimefoot: +1 per Saproling death
    CHECK(s.players[1].life == opp0 - 2 - 2 * 2);     // Slimefoot 1+1, Massacre Wurm 2+2
    CHECK(s.creature_died_this_turn);
}

TEST_CASE("rfx pipeline: an UNARMED board keeps the legacy sweep body byte-for-byte")
{
    GameState s = ArmedState();
    s.reflect_armed = false;
    PutRfx(s, "Boros Reckoner", 941);
    Permanent& armor = PutRfx(s, "Ethereal Armor", 942);
    armor.aura_attached_to = 941;
    PerformDamageAllCreatures(s, 0, DefRfx("Pyroclasm"), 13);
    CHECK(Find(s, 941) == nullptr);
    // The legacy body clears the link and leaves the Aura for the next checkpoint (SweepOrphanedAuras'
    // disclosed approximation) -- unchanged, which is the point of the gate.
    REQUIRE(Find(s, 942) != nullptr);
    CHECK(Find(s, 942)->aura_attached_to == 0);
}

// ---- design step 2: reflectors, the sweepers, Blasphemous Act's cost ------------------------------------

TEST_CASE("rfx step 2: a reflector killed by the same Act still deals 13 (LKI); the opponent dies")
{
    GameState s = ArmedState();
    PutRfx(s, "Mogg Maniac", 951);
    PutRfx(s, "Boros Reckoner", 952);
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 953 + i, 1, 1, 1, "Spirit"); }
    const int me0 = s.players[0].life;
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    CHECK(s.battlefield.empty());                      // every creature died to the 13 ...
    CHECK(s.players[1].life == 20 - 13 - 13);          // ... and BOTH reflections still resolved
    CHECK(s.players[0].life == me0);                   // F1: Reckoner's "any target" never picks our face
    CHECK(dmgrx::t_frame.stack.empty());
}

TEST_CASE("rfx step 2: one trigger per creature per EVENT, for the total (rulings)")
{
    GameState s = ArmedState();
    PutRfx(s, "Mogg Maniac", 961);
    dmgrx::Batch b;
    b.src.push_back({ DefRfx("Pyroclasm").card, 0, false });
    b.src.push_back({ DefRfx("Blasphemous Act").card, 0, false });
    b.hits.push_back({ 0, { false, 961 }, 2, false, false });
    b.hits.push_back({ 1, { false, 961 }, 3, false, false });   // two sources, ONE event
    dmgrx::DealDamageBatch(s, b);
    CHECK(Find(s, 961) == nullptr);
    CHECK(s.players[1].life == 20 - 5);                // one trigger, "that much" = 2 + 3
}

TEST_CASE("rfx step 2: Screaming Nemesis's reflection locks the damaged player's lifegain for the game")
{
    GameState s = ArmedState();
    PutRfx(s, "Screaming Nemesis", 971);
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    CHECK(Find(s, 971) == nullptr);                    // it died, and its trigger still resolved
    CHECK(s.players[1].life == 20 - 13);
    CHECK(s.cant_gain_life_rest_of_game_mask == 0b10); // the opponent's bit only
    OpponentGainsLife(s, 0, 4);                         // e.g. Swords to Plowshares' gain
    CHECK(s.players[1].life == 20 - 13);               // ... does not happen, after Nemesis is gone
    GainLife(s, 0, 3);
    CHECK(s.players[0].life == 23);                    // we were never dealt damage: we still gain
}

TEST_CASE("rfx step 2: Chain Reaction's X is the creature count AT RESOLUTION, both sides")
{
    GameState s = ArmedState();
    PutRfx(s, "Mogg Maniac", 981);
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 982 + i, 1, 1, 1, "Spirit"); }
    const CardDefinition& chain = DefRfx("Chain Reaction");
    CHECK(SweepDamageAmount(s, chain) == 5);
    PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 20 - 5);                // the Maniac was dealt 5 and dealt 5
    CHECK(SweepDamageAmount(s, DefRfx("Pyroclasm")) == 2);   // a printed N is unchanged
}

TEST_CASE("rfx step 2: Blasphemous Act costs {1} less per creature on the battlefield, floor {R}")
{
    GameState s = ArmedState();
    const CardDefinition& act = DefRfx("Blasphemous Act");
    ManaCost c = EffectiveSpellCost(act, s);
    CHECK(c.generic == 8);
    CHECK(c.red == 1);
    PutRfx(s, "Mogg Maniac", 991);
    PutRfx(s, "Boros Reckoner", 992);
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 993 + i, 1, 1, 1, "Spirit"); }   // the opponent's count too
    c = EffectiveSpellCost(act, s);
    CHECK(c.generic == 2);                             // 6 creatures -> {2}{R} (design scenario)
    CHECK(c.red == 1);
    for (int i = 0; i < 6; ++i) { TokenRfx(s, 1000 + i, 1, 1, 1, "Spirit"); }  // 12 creatures
    c = EffectiveSpellCost(act, s);
    CHECK(c.generic == 0);                             // "can't reduce the total cost below {R}"
    CHECK(c.red == 1);
    CHECK(c.ManaValue() == 1);
    CHECK(act.card.m_mana_cost.ManaValue() == 9);     // the mana VALUE is the printed cost (ruling)
}

TEST_CASE("rfx step 2: the Act's price is locked when it is priced -- a later board change does not move it")
{
    // "The total cost to cast Blasphemous Act is locked in before you pay that cost": the engine prices
    // a cast with EffectiveSpellCost on the board as it stands, BEFORE any mana ability is activated, and
    // pays that bill. A creature that leaves (sacrificed for mana) or a Spirit created while paying
    // (a Forbidden Orchard tap) changes a LATER pricing, never the bill already computed.
    GameState s = ArmedState();
    const CardDefinition& act = DefRfx("Blasphemous Act");
    for (int i = 0; i < 3; ++i) { TokenRfx(s, 1010 + i, 0, 1, 1, "Goblin"); }
    const ManaCost bill = EffectiveSpellCost(act, s);
    CHECK(bill.generic == 5);                          // the ruling's own example: three creatures -> {5}{R}
    s.battlefield.pop_back();                          // ... one is sacrificed while paying
    TokenRfx(s, 1020, 1, 1, 1, "Spirit");              // ... and an Orchard tap makes a Spirit
    TokenRfx(s, 1021, 1, 1, 1, "Spirit");
    CHECK(bill.generic == 5);                          // the bill already computed is what is paid
    CHECK(EffectiveSpellCost(act, s).generic == 4);    // only a NEW pricing would see the new board
}

TEST_CASE("rfx step 2: an UNARMED deck's reflector is a vanilla creature (Minotaur's Boros Reckoner)")
{
    GameState s = ArmedState();
    s.reflect_armed = false;
    PutRfx(s, "Boros Reckoner", 1031);
    PerformDamageAllCreatures(s, 0, DefRfx("Pyroclasm"), 13);
    CHECK(Find(s, 1031) == nullptr);
    CHECK(s.players[1].life == 20);                    // the legacy body raises no trigger
}

// ---- design step 3: the SEARCHED reflection-target axis (dmgrx::t_pins, Plan::reflect_targets) ----------

namespace
{
// Chain Reaction X = 2 on Boros Reckoner (#1101) + one opponent Spirit (#1102): the Spirit dies, the
// Reckoner survives with 2 marked, and its "any target" trigger has TWO legal targets -- the opponent's
// face (-2) and the Reckoner itself (F1 folds our own face). The step-2 tripwire case.
GameState ChainOnSurvivingReckoner()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 4; ++i) { PutRfx(s, "Mountain", 1110 + i); }
    PutRfx(s, "Boros Reckoner", 1101).entered_this_turn = true;   // summoning-sick: no attack line
    TokenRfx(s, 1102, 1, 1, 1, "Spirit");
    Card chain = DefRfx("Chain Reaction").card;
    chain.m_number = 1120;
    s.players[0].hand.push_back(chain);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1130 + i; s.players[0].library.push_back(m); }
    return s;
}
void ResolveStackRfx(GameState& s)
{
    while (!s.stack.empty())
    {
        const StackEntry e = s.stack.back();
        s.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(s, e, *d); }
    }
}
}   // namespace

TEST_CASE("rfx step 3: a CHOICE takes its pin; a singleton takes no ordinal; no pin = the front")
{
    const CardDefinition& chain = DefRfx("Chain Reaction");
    {   // no pins installed: the front (the opponent's face) -- the beyond-horizon / executor default
        GameState s = ChainOnSurvivingReckoner();
        PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));
        REQUIRE(Find(s, 1101) != nullptr);
        CHECK(Find(s, 1101)->damage == 2);
        CHECK(s.players[1].life == 18);
    }
    {   // pin the Reckoner itself: dealt 2 more (4 >= 3) -> it dies; its NEW trigger (LKI) has only the
        // face left -- a singleton, so it consumes no ordinal -- and the 2 still reach the opponent
        GameState s = ChainOnSurvivingReckoner();
        const std::vector<int> pins{ 1101 };
        dmgrx::PinScope scope(pins);
        PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));
        CHECK(Find(s, 1101) == nullptr);
        CHECK(GyCount(s, 0, "Boros Reckoner") == 1);
        CHECK(s.players[1].life == 18);
        CHECK(dmgrx::t_pin_cursor == 1);
    }
    {   // a pin that is not legal falls back to the front
        GameState s = ChainOnSurvivingReckoner();
        const std::vector<int> pins{ 9999 };
        dmgrx::PinScope scope(pins);
        PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));
        REQUIRE(Find(s, 1101) != nullptr);
        CHECK(s.players[1].life == 18);
    }
    {   // the probe sees the choice's full list, front first
        GameState s = ChainOnSurvivingReckoner();
        const std::vector<int> pins;
        std::vector<std::vector<int>> seen;
        dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { seen.push_back(legal); };
        dmgrx::TargetProbeScope probing(probe, pins, 0);
        dmgrx::PinScope scope(pins);
        PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));
        REQUIRE(seen.size() == 1);
        CHECK(seen[0] == std::vector<int>{ dmgrx::PlayerId(1), 1101 });
    }
}

TEST_CASE("rfx step 3: the search BRANCHES a reflection choice (no in-window pick, no tripwire)")
{
    const GameState s = ChainOnSurvivingReckoner();
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::vector<int>> pinned;
    for (const auto& p : plans)
    {
        const bool casts_chain = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.card_name.str() == "Chain Reaction"; });
        if (casts_chain) { pinned.insert(p.reflect_targets); }
        else             { CHECK(p.reflect_targets.empty()); }   // no sweeper -> no probe, no pin
    }
    // Exactly the two admitted targets, each its own plan: the face, and the Reckoner itself (whose own
    // re-trigger then has the face alone -- a singleton, not a second pin).
    CHECK(pinned == std::set<std::vector<int>>{ { dmgrx::PlayerId(1) }, { 1101 } });
}

TEST_CASE("rfx step 3: every pinned branch replays identically in the executor (lockstep)")
{
    const GameState initial = ChainOnSurvivingReckoner();
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int checked = 0;
    for (const auto& p : plans)
    {
        if (p.reflect_targets.empty()) { continue; }
        INFO("reflect pin ", p.reflect_targets.front());
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life == roll.players[1].life);
        CHECK(exec.players[0].life == roll.players[0].life);
        const bool roll_alive = Find(roll, 1101) != nullptr, exec_alive = Find(exec, 1101) != nullptr;
        CHECK(exec_alive == roll_alive);
        CHECK(roll_alive == (p.reflect_targets.front() != 1101));   // the pin is what decided it
        if (roll_alive && exec_alive) { CHECK(Find(exec, 1101)->damage == Find(roll, 1101)->damage); }
        ++checked;
    }
    CHECK(checked == 2);
}

// ---- STEP 4: Stuffy Doll (design 4.6) ---------------------------------------------------------------

namespace
{
// A Doll on the battlefield (chosen player set as the as-enters replacement would) plus `lands` Mountains.
GameState DollBoard(int chosen, bool sick, int lands)
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < lands; ++i) { PutRfx(s, "Mountain", 1210 + i); }
    Permanent& d = PutRfx(s, "Stuffy Doll", 1201);
    d.chosen_player     = static_cast<int8_t>(chosen);
    d.entered_this_turn = sick;
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1230 + i; s.players[0].library.push_back(m); }
    return s;
}
bool PlanPings(const TurnSolver::Plan& p)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::SelfPing; });
}
}   // namespace

TEST_CASE("rfx step 4: Stuffy Doll's card data (oracle shape, params, arming)")
{
    const CardDefinition& d = DefRfx("Stuffy Doll");
    CHECK(d.card.IsCreature());
    CHECK(d.card.HasType(CardType::Artifact));
    CHECK(d.card.m_power == 0);
    CHECK(d.card.m_toughness == 1);
    CHECK(d.params.etb_choose_player);
    CHECK(d.params.reflect_dealt_damage == CardParams::ReflectTo::ChosenPlayer);
    CHECK(d.params.self_ping_damage == 1);
    REQUIRE(d.params.self_ping_cost.has_value());
    CHECK(d.params.self_ping_cost->ManaValue() == 0);
    CHECK(dmgrx::DefCanDamageCreatures(d));      // the fan's pre-check sees the self-ping route
    CHECK_FALSE(dmgrx::DefReflectsWithChoice(d)); // a fixed recipient is never a choice
}

TEST_CASE("rfx step 4: a summoning-sick Doll offers no ping; a settled untapped one does")
{
    {
        const GameState s = DollBoard(1, /*sick=*/true, 0);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        for (const auto& p : plans) { CHECK_FALSE(PlanPings(p)); }
    }
    {
        const GameState s = DollBoard(1, /*sick=*/false, 0);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        CHECK(std::any_of(plans.begin(), plans.end(), PlanPings));   // the activation is offered
        for (const auto& p : plans) { CHECK(p.reflect_targets.empty()); }   // never a reflection pin
        // "Don't activate" must stay reachable. The main-1 walk skips the empty selection, so with the drop
        // spent the enumeration's ONLY plan here is the ping; the hosts append the HOLD pass (keep the Doll
        // untapped for later in the turn) -- step 5's root cause of the assertion step 4 dropped.
        CHECK(std::all_of(plans.begin(), plans.end(), PlanPings));
        CHECK(TurnSolver::HoldPassAppendedForTest(s, plans));
        // Since 2026-11-22 the pass does not depend on the board (USER hard rule: "it must always be able to do
        // nothing to end the phase"): a list without an apply-empty plan always gets it, an empty list is the
        // host's own nothing-to-cast case, and a list that already holds the pass gets nothing more.
        GameState tapped = s;
        for (Permanent& p : tapped.battlefield) { if (p.card.m_number == 1201) { p.tapped = true; } }
        CHECK(TurnSolver::HoldPassAppendedForTest(tapped, plans));
        CHECK_FALSE(TurnSolver::HoldPassAppendedForTest(s, {}));
        std::vector<TurnSolver::Plan> with_pass = plans;
        with_pass.push_back(TurnSolver::Plan{});
        with_pass.back().land_decided = true;
        CHECK_FALSE(TurnSolver::HoldPassAppendedForTest(s, with_pass));
    }
}

TEST_CASE("rfx step 4: the Doll's {T} deals 1 to itself and its reflection deals 1 to the CHOSEN player")
{
    {
        GameState s = DollBoard(/*chosen=*/1, false, 0);
        ApplyPermAbility(s, 0, 1201, PermAbilityMode::SelfPing);
        REQUIRE(Find(s, 1201) != nullptr);            // indestructible: 1 on a 0/1 does not kill it
        CHECK(Find(s, 1201)->damage == 1);
        CHECK(s.players[1].life == 19);
        CHECK(s.players[0].life == 20);
        CHECK(dmgrx::t_frame.stack.empty());
    }
    {
        GameState s = DollBoard(/*chosen=*/0, false, 0);  // a Doll that chose its controller (human play)
        ApplyPermAbility(s, 0, 1201, PermAbilityMode::SelfPing);
        CHECK(s.players[0].life == 19);
        CHECK(s.players[1].life == 20);
    }
}

TEST_CASE("rfx step 4: the ping plan replays identically in the executor (lockstep)")
{
    const GameState initial = DollBoard(1, false, 0);
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int checked = 0;
    for (const auto& p : plans)
    {
        if (!PlanPings(p)) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(roll.players[1].life == 19);
        CHECK(exec.players[1].life == roll.players[1].life);
        ++checked;
    }
    CHECK(checked >= 1);
}

TEST_CASE("rfx step 4: Blasphemous Act / Chain Reaction reflect the FULL amount to the chosen player")
{
    {
        GameState s = DollBoard(1, false, 0);
        for (int i = 0; i < 4; ++i) { TokenRfx(s, 1250 + i, 1, 1, 1, "Spirit"); }
        PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
        REQUIRE(Find(s, 1201) != nullptr);          // indestructible Doll survives the Act
        CHECK(Find(s, 1201)->damage == 13);
        CHECK(s.players[1].life == 20 - 13);         // "if dealt 13, it deals 13" (ruling)
        for (int i = 0; i < 4; ++i) { CHECK(Find(s, 1250 + i) == nullptr); }
    }
    {
        GameState s = DollBoard(1, false, 0);
        for (int i = 0; i < 2; ++i) { TokenRfx(s, 1260 + i, 1, 1, 1, "Spirit"); }
        const CardDefinition& chain = DefRfx("Chain Reaction");
        PerformDamageAllCreatures(s, 0, chain, SweepDamageAmount(s, chain));   // X = 3 creatures
        CHECK(s.players[1].life == 20 - 3);
        REQUIRE(Find(s, 1201) != nullptr);
        CHECK(Find(s, 1201)->damage == 3);
    }
}

TEST_CASE("rfx step 4: the as-enters choice -- the fold takes the opponent; without it the cast is FANNED")
{
    auto board = [](bool payoff_deck)
    {
        GameState s = ArmedState();
        s.phase = Phase::PreCombatMain;
        s.players[0].lands_played_this_turn = 1;
        s.dmg_events_armed = payoff_deck;   // a deck carrying Purity / Tamanoa breaks the fold (design 4.6)
        for (int i = 0; i < 5; ++i) { PutRfx(s, "Mountain", 1310 + i); }
        Card doll = DefRfx("Stuffy Doll").card;
        doll.m_number = 1301;
        s.players[0].hand.push_back(doll);
        for (int i = 0; i < 10; ++i)
        { Card m = DefRfx("Mountain").card; m.m_number = 1330 + i; s.players[0].library.push_back(m); }
        return s;
    };
    auto doll_casts = [](const std::vector<TurnSolver::Plan>& plans)
    {
        std::set<int> xs;
        for (const auto& p : plans)
            for (const Action& a : p.actions)
                if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Stuffy Doll") { xs.insert(a.chosen_x); }
        return xs;
    };
    {
        const GameState s = board(false);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        CHECK(doll_casts(plans) == std::set<int>{ 0 });   // the SOUND fold: unpinned, no fan
        for (const auto& p : plans)
        {
            if (doll_casts({ p }).empty()) { continue; }
            GameState roll = s;
            TurnSolver::ApplyPlan(roll, p, true);
            const Permanent* d = Find(roll, 1301);
            REQUIRE(d != nullptr);
            CHECK(d->chosen_player == 1);                // the opponent
        }
    }
    {
        const GameState s = board(true);
        const auto plans = TurnSolver::EnumerateMainPlans(s, true);
        CHECK(doll_casts(plans) == std::set<int>{ 1, 2 });   // both players, searched
        for (const auto& p : plans)
        {
            const std::set<int> xs = doll_casts({ p });
            if (xs.empty()) { continue; }
            GameState roll = s;
            TurnSolver::ApplyPlan(roll, p, true);
            const Permanent* d = Find(roll, 1301);
            REQUIRE(d != nullptr);
            CHECK(d->chosen_player == (*xs.begin() == 2 ? 0 : 1));
        }
    }
}

TEST_CASE("rfx step 4: human play is ASKED the chosen player, players only, opponent preselected")
{
    GameState s = ArmedState();
    PutRfx(s, "Stuffy Doll", 1401);
    std::vector<int> seen_legal;
    int seen_default = -2;
    TargetChooser chooser = [&](const GameState&, const CardDefinition& def, int, int, int,
                                const std::vector<ChosenTarget>& dflt) -> std::vector<ChosenTarget>
    {
        CHECK(def.params.etb_choose_player);
        REQUIRE(dmgrx::t_viewer_legal != nullptr);
        seen_legal = *dmgrx::t_viewer_legal;
        if (dflt.size() == 1) { seen_default = dflt[0].index; }
        return { ChosenTarget{ 0, 0, 0 } };   // the human picks THEMSELF
    };
    TargetChooser* saved = g_play_target_chooser;
    g_play_target_chooser = &chooser;
    dmgrx::EtbChoosePlayer(s, 0, 0, DefRfx("Stuffy Doll"), 0);
    g_play_target_chooser = saved;
    CHECK(seen_legal == std::vector<int>{ dmgrx::PlayerId(1), dmgrx::PlayerId(0) });
    CHECK(seen_default == 1);
    CHECK(s.battlefield[0].chosen_player == 0);
    // Locked per object: a second call (no re-entry) does not ask again or change it.
    dmgrx::EtbChoosePlayer(s, 0, 0, DefRfx("Stuffy Doll"), 2);
    CHECK(s.battlefield[0].chosen_player == 0);
}

// ---- STEP 5: Guilty Conscience + loops (design 3, 4.4) --------------------------------------------------

namespace
{
// Attach a Guilty Conscience (m_number `num`) to the permanent numbered `host`.
Permanent& AttachGc(GameState& s, int num, int host)
{
    Permanent& g = PutRfx(s, "Guilty Conscience", num);
    g.aura_attached_to = host;
    return g;
}
}   // namespace

TEST_CASE("rfx step 5: Guilty Conscience's card data (aura, param, arming route)")
{
    const CardDefinition& d = DefRfx("Guilty Conscience");
    CHECK(d.card.HasType(CardType::Enchantment));
    CHECK(d.params.is_aura);
    CHECK(d.params.aura_host_damage_back);
    CHECK(dmgrx::DefCanDamageCreatures(d));   // the fan's pre-check sees the GC route
    CHECK_FALSE(dmgrx::DefReflectsWithChoice(d));
}

TEST_CASE("rfx step 5: Doll + GC + one ping kills from 20 (and from 30, the 2HG team pool) and stops at the kill")
{
    for (int life : { 20, 30 })
    {
        INFO("opponent life ", life);
        GameState s = DollBoard(/*chosen=*/1, false, 0);
        s.players[1].life = life;
        AttachGc(s, 1260, 1201);
        ApplyPermAbility(s, 0, 1201, PermAbilityMode::SelfPing);
        CHECK(s.players[1].life == 0);                 // exactly to 0: the loop stops AT the kill
        CHECK(s.players[0].life == 20);
        REQUIRE(Find(s, 1201) != nullptr);             // indestructible
        CHECK(Find(s, 1201)->damage == life);          // the ping's 1, then one GC point per reflected point
        CHECK(dmgrx::t_last_drain.stop == dmgrx::DrainStop::GameOver);
        // 2 resolutions per point after the ping (reflection, GC), far below the 65,536 cap.
        CHECK(dmgrx::t_last_drain.resolutions <= 2 * life + 1);
        CHECK(dmgrx::t_frame.stack.empty());
    }
    {   // a Doll that chose US: the same loop runs against our own life (legal; only a human can choose it)
        GameState s = DollBoard(/*chosen=*/0, false, 0);
        AttachGc(s, 1260, 1201);
        ApplyPermAbility(s, 0, 1201, PermAbilityMode::SelfPing);
        CHECK(s.players[1].life == 20);
        CHECK(s.players[0].life <= 0);
    }
}

TEST_CASE("rfx step 5: GC on a NON-indestructible reflector ends when the creature dies")
{
    GameState s = ArmedState();
    PutRfx(s, "Boros Reckoner", 1301);                 // 3/3, any target (front = the opponent's face)
    AttachGc(s, 1302, 1301);
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 1);
    // dealt 1 -> 1 to the face -> GC 1 back -> ... -> dealt 3 total: dies, GC to the graveyard with it,
    // its LAST (LKI) reflection still deals 1, and with GC gone nothing triggers again.
    CHECK(s.players[1].life == 20 - 3);
    CHECK(Find(s, 1301) == nullptr);
    CHECK(Find(s, 1302) == nullptr);
    CHECK(GyCount(s, 0, "Guilty Conscience") == 1);
    CHECK(GyCount(s, 0, "Boros Reckoner") == 1);
    CHECK(dmgrx::t_last_drain.stop == dmgrx::DrainStop::Drained);
}

TEST_CASE("rfx step 5: combat damage by a GC-enchanted attacker triggers GC (armed only)")
{
    for (const char* name : { "Boros Reckoner", "Screaming Nemesis" })
    {
        INFO(name);
        GameState s = ArmedState();
        s.phase = Phase::Combat;
        PutRfx(s, name, 1401);
        AttachGc(s, 1402, 1401);
        ResolveCombatDamage(s, { 0 }, 0, false);
        // 3 combat damage; GC deals 3 back; the 3/3 dies (GC with it); its LKI reflection deals 3 to the face.
        CHECK(s.players[1].life == 20 - 6);
        CHECK(Find(s, 1401) == nullptr);
        CHECK(GyCount(s, 0, "Guilty Conscience") == 1);
    }
    {   // unarmed (a deck with neither a reflector nor GC): combat is the legacy body, GC never fires
        GameState s = ArmedState();
        s.reflect_armed = false;
        s.phase = Phase::Combat;
        PutRfx(s, "Boros Reckoner", 1401);
        AttachGc(s, 1402, 1401);
        ResolveCombatDamage(s, { 0 }, 0, false);
        CHECK(s.players[1].life == 17);
        CHECK(Find(s, 1401) != nullptr);
    }
}

TEST_CASE("rfx step 5: a loop that cannot progress stops by the NO-PROGRESS rule, not the cap")
{
    // An indestructible Boros Reckoner with GC, every reflection pinned at ITSELF: each resolution deals
    // damage to the Reckoner only -- no life changes, nothing dies. Constructed (the search's pins could
    // offer it; the face is always also offered).
    GameState s = ArmedState();
    Permanent& r = PutRfx(s, "Boros Reckoner", 1501);
    r.temp_indestructible = true;
    AttachGc(s, 1502, 1501);
    const std::vector<int> pins(4096, 1501);
    {
        dmgrx::PinScope scope(pins);
        PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 1);
    }
    CHECK(dmgrx::t_last_drain.stop == dmgrx::DrainStop::NoProgress);
    CHECK(dmgrx::t_last_drain.resolutions == dmgrx::kNoProgressLimit);
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].life == 20);
    CHECK(dmgrx::t_frame.stack.empty());
    // ...while a PROGRESSING loop never trips it: the Doll test above ends by GameOver after 2L resolutions
    // with every second one idle.
}

TEST_CASE("rfx step 5: the GC host is SEARCHED -- the plan 'GC on the Doll, then ping' kills, and replays in the executor")
{
    GameState initial = DollBoard(1, false, 0);
    PutRfx(initial, "Plains", 1220);
    PutRfx(initial, "Mogg Maniac", 1221);              // a second legal host
    Card gc = DefRfx("Guilty Conscience").card; gc.m_number = 1260;
    initial.players[0].hand.push_back(gc);
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    std::set<int> hosts;
    int killing = 0;
    for (const auto& p : plans)
    {
        for (const Action& a : p.actions) { if (a.card_name.str() == "Guilty Conscience") { hosts.insert(a.enchant_target); } }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        if (roll.players[1].life > 0) { continue; }
        ++killing;
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life <= 0);
    }
    CHECK(hosts.size() >= 2);    // one cast variant per legal host: the Doll AND the Maniac
    CHECK(killing >= 1);         // the Doll host + ping ordering is enumerated
}

// ---- STEP 5b: the combat-time reflection-target choice is SEARCHED (design section 14) -----------------

namespace
{
// A settled Boros Reckoner with GC attacks; a summoning-sick Stuffy Doll (chosen: the opponent, so its {T}
// line is closed) also carries a GC. Combat: 3 to the face, GC deals 3 back, the Reckoner dies and its LKI
// reflection of 3 is a CHOICE -- the face (opponent at 14) or the GC'd Doll (a loop that kills).
GameState CombatChoiceBoard()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Boros Reckoner", 1601);
    AttachGc(s, 1602, 1601);
    Permanent& d = PutRfx(s, "Stuffy Doll", 1603);
    d.chosen_player     = 1;
    d.entered_this_turn = true;
    AttachGc(s, 1604, 1603);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1630 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 5b: the combat suffix rides the state; the main-phase apply never reads it")
{
    const std::vector<int> v{ 7, dmgrx::kCombatPinMark, dmgrx::PlayerId(1), 1603 };
    CHECK(dmgrx::MainPinCount(v) == 1);
    CHECK(dmgrx::HasCombatPins(v));
    CHECK(dmgrx::CombatPinsOf(v) == std::vector<int>{ dmgrx::PlayerId(1), 1603 });
    CHECK_FALSE(dmgrx::HasCombatPins({ 7 }));
    TurnSolver::Plan p;
    p.reflect_targets = v;
    GameState s = ArmedState();
    TurnSolver::WritePostApplyStatePins(s, p);
    CHECK(s.scripted_combat_reflect == std::vector<int>{ dmgrx::PlayerId(1), 1603 });
    {   // a pin scope over the packed vector exposes only the prefix
        dmgrx::PinScope scope(v);
        CHECK(dmgrx::t_pins_n == 1);
    }
}

TEST_CASE("rfx step 5b: the search BRANCHES the combat-time reflection target, and the Doll line kills")
{
    const GameState s = CombatChoiceBoard();
    // Nothing to cast: the main-phase list is just the pass (the hosts append it), so feed the axes that.
    TurnSolver::Plan pass;
    pass.land_decided = true;
    const auto plans = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { pass });
    REQUIRE_FALSE(plans.empty());
    std::set<std::vector<int>> combat_pins;
    for (const auto& p : plans)
    {
        CHECK(dmgrx::HasCombatPins(p.reflect_targets));   // no plan's combat choice is left to the front
        combat_pins.insert(dmgrx::CombatPinsOf(p.reflect_targets));
    }
    // Both admitted targets are branched: the opponent's face and the GC'd Doll. (Our own face is F1-folded.)
    // Step 9c's HOLD of the GC'd Reckoner is not here: since step 9e WHO may stay home is the provider's
    // MayDeclineAttack, and this board runs the generic provider (default: nobody). The step-9c/9e cases check it.
    CHECK(combat_pins == std::set<std::vector<int>>{ { dmgrx::PlayerId(1) }, { 1603 } });
    int doll_lines = 0, face_lines = 0;
    for (const auto& p : plans)
    {
        const std::vector<int> pins = dmgrx::CombatPinsOf(p.reflect_targets);
        if (dmgrx::IsAttackHoldCode(pins.front())) { continue; }
        INFO("combat pin ", pins.front());
        // The rollout: the plan's apply, then the combat the scorer runs.
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        CHECK(roll.scripted_combat_reflect == pins);
        RolloutSimulateCombat(roll);
        CHECK(roll.scripted_combat_reflect.empty());   // consumed
        if (pins.front() == 1603) { ++doll_lines; CHECK(roll.players[1].life <= 0); }
        else                      { ++face_lines; CHECK(roll.players[1].life == 14); }
        // The executor: the committed plan, then GameEngine's real combat -- the same pin, the same result.
        GameState exec = s;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.scripted_combat_reflect == pins);
        exec.phase = Phase::Combat;
        GameEngine ge(eng);
        ge.PlayOutFrom(exec, exec.turn_number, GameEngine::ResumeAt::Combat);
        CHECK((exec.players[1].life <= 0) == (roll.players[1].life <= 0));
        if (roll.players[1].life > 0) { CHECK(exec.players[1].life == roll.players[1].life); }
    }
    CHECK(doll_lines >= 1);
    CHECK(face_lines >= 1);
}

TEST_CASE("rfx step 5b: no GC anywhere -> no combat probe, no combat pin (the pre-check)")
{
    GameState s = CombatChoiceBoard();
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(), [](const Permanent& q)
                        { return q.card.m_name.str() == "Guilty Conscience"; }), s.battlefield.end());
    TurnSolver::Plan pass;
    pass.land_decided = true;
    const auto plans = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { pass });
    CHECK(plans.size() == 1);
    for (const auto& p : plans) { CHECK(p.reflect_targets.empty()); }
}

// ---- STEP 6: Spiteful Sliver -- a GRANTED reflection, one instance per granter (design 2.2 step 3, 4.1) ----

TEST_CASE("rfx step 6: Spiteful Sliver's card data (a grant, not an own reflection; arms; a choice kind)")
{
    const CardDefinition& d = DefRfx("Spiteful Sliver");
    CHECK(d.card.IsCreature());
    CHECK(d.card.m_subtypes.size() == 1);
    CHECK(d.card.m_power == 2);
    CHECK(d.card.m_toughness == 2);
    CHECK(d.params.reflect_dealt_damage == CardParams::ReflectTo::None);
    CHECK(d.params.grants_reflect_to_subtype == CardParams::ReflectTo::TargetPlayer);
    CHECK(d.params.subtypes_affected == std::vector<std::string>{ "Sliver" });
    CHECK(dmgrx::DefReflectsWithChoice(d));        // the fan's pre-check sees the granter
    CHECK_FALSE(dmgrx::DefCanDamageCreatures(d));  // "target player": no new route to a creature
}

TEST_CASE("rfx step 6: two Spiteful Slivers under Blasphemous Act -- every Sliver reflects TWICE, LKI grants")
{
    // CR 113.2c: each instance of the granted trigger triggers separately. Both Spiteful Slivers die to the
    // same Act and STILL grant for that event (the snapshot is taken before SBA). Our three Slivers (two
    // Spiteful + a Sliver token) each reflect 13 twice: 3 x 2 x 13 = 78. Not granted: our Goblin token (not
    // a Sliver) and the OPPONENT's Sliver token ("Sliver creatures YOU control").
    GameState s = ArmedState();
    s.players[1].life = 200;
    PutRfx(s, "Spiteful Sliver", 1701);
    PutRfx(s, "Spiteful Sliver", 1702);
    TokenRfx(s, 1703, 0, 1, 1, "Sliver");
    TokenRfx(s, 1704, 0, 1, 1, "Goblin");
    TokenRfx(s, 1705, 1, 1, 1, "Sliver");
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 200 - 3 * 2 * 13);
    CHECK(s.players[0].life == 20);                // F1: "target player" never picks our own face
    CHECK(dmgrx::t_frame.stack.empty());
    {   // the paper count: two Spiteful + Reckoner under the Act = 2 x 2 x 13 + 13
        GameState t = ArmedState();
        t.players[1].life = 200;
        PutRfx(t, "Spiteful Sliver", 1711);
        PutRfx(t, "Spiteful Sliver", 1712);
        PutRfx(t, "Boros Reckoner", 1713);
        PerformDamageAllCreatures(t, 0, DefRfx("Blasphemous Act"), 13);
        CHECK(t.players[1].life == 200 - 4 * 13 - 13);
    }
}

TEST_CASE("rfx step 6: ONE Spiteful Sliver under Chain Reaction reflects X once")
{
    GameState s = ArmedState();
    PutRfx(s, "Spiteful Sliver", 1721);
    TokenRfx(s, 1722, 1, 1, 1, "Spirit");
    TokenRfx(s, 1723, 1, 1, 1, "Spirit");
    const CardDefinition& chain = DefRfx("Chain Reaction");
    const int x = SweepDamageAmount(s, chain);
    CHECK(x == 3);
    PerformDamageAllCreatures(s, 0, chain, x);
    CHECK(s.battlefield.empty());
    CHECK(s.players[1].life == 20 - 3);
}

TEST_CASE("rfx step 6: the grant ends when the Spiteful Sliver leaves; a lone Sliver token then reflects nothing")
{
    GameState s = ArmedState();
    PutRfx(s, "Spiteful Sliver", 1731);
    TokenRfx(s, 1732, 0, 3, 3, "Sliver");
    auto ping = [&](int number) {
        dmgrx::Batch b;
        b.src.push_back({ DefRfx("Pyroclasm").card, 0, false });
        b.hits.push_back({ 0, { false, number }, 1, false, false });
        dmgrx::DealDamageBatch(s, b);
    };
    ping(1732);
    CHECK(s.players[1].life == 19);                // granted: one instance
    CHECK(dmgrx::GrantedInstances(s, *Find(s, 1732)) == 1);
    s.battlefield.erase(s.battlefield.begin());    // the Spiteful Sliver leaves
    CHECK(dmgrx::GrantedInstances(s, *Find(s, 1732)) == 0);
    ping(1732);
    CHECK(s.players[1].life == 19);                // no grant, no trigger
    REQUIRE(Find(s, 1732) != nullptr);
    CHECK(Find(s, 1732)->damage == 2);
}

TEST_CASE("rfx step 6: a granted reflection with a real choice reaches the viewer as a REFLECTION prompt")
{
    // Purity lifts F1 (our face is then a real option), so the granted "target player" list is {opp, us}
    // and the resolver asks the chooser -- with the damaged Sliver's def, whose OWN reflection is None, so
    // main.cpp keys on t_viewer_reflection, not on the def.
    GameState s = ArmedState();
    s.dmg_events_armed = true;                     // a Purity deck arms the player-damage events
    PutRfx(s, "Spiteful Sliver", 1741);
    PutRfx(s, "Purity", 1742);
    int asked = 0;
    std::vector<int> seen_legal;
    TargetChooser chooser = [&](const GameState&, const CardDefinition& def, int, int, int,
                                const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
    {
        ++asked;
        CHECK(def.card.m_name.str() == "Spiteful Sliver");
        CHECK(dmgrx::t_viewer_reflection);
        REQUIRE(dmgrx::t_viewer_legal != nullptr);
        seen_legal = *dmgrx::t_viewer_legal;
        return { ChosenTarget{ 0, 0, 0 } };        // aim it at OURSELVES (Purity turns it into life)
    };
    TargetChooser* saved = g_play_target_chooser;
    g_play_target_chooser = &chooser;
    dmgrx::Batch b;
    b.src.push_back({ DefRfx("Pyroclasm").card, 0, false });
    b.hits.push_back({ 0, { false, 1741 }, 1, false, false });
    dmgrx::DealDamageBatch(s, b);
    g_play_target_chooser = saved;
    CHECK(asked == 1);
    CHECK_FALSE(dmgrx::t_viewer_reflection);
    CHECK(seen_legal == std::vector<int>{ dmgrx::PlayerId(1), dmgrx::PlayerId(0) });
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].life == 21);                // the pick was honoured (prevented and gained)
}

namespace
{
// A settled Boros Reckoner with GC attacks beside two summoning-sick Spiteful Slivers. Combat: 3 to the face,
// GC deals 3 back, the Reckoner dies and its LKI reflection of 3 is a CHOICE: the face (opponent at 14), or
// a Spiteful Sliver -- an AMPLIFIER (design 4.1, mult 2): it dies to the 3, and its two instances deal 6.
GameState SliverAmplifierBoard()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Boros Reckoner", 1801);
    AttachGc(s, 1802, 1801);
    PutRfx(s, "Spiteful Sliver", 1803).entered_this_turn = true;
    PutRfx(s, "Spiteful Sliver", 1804).entered_this_turn = true;
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1830 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 6: the search BRANCHES the Reckoner's target over the Slivers; a Sliver beats the face")
{
    const GameState s = SliverAmplifierBoard();
    TurnSolver::Plan pass;
    pass.land_decided = true;
    const auto plans = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { pass });
    REQUIRE_FALSE(plans.empty());
    std::set<std::vector<int>> combat_pins;
    for (const auto& p : plans)
    {
        CHECK(dmgrx::HasCombatPins(p.reflect_targets));
        combat_pins.insert(dmgrx::CombatPinsOf(p.reflect_targets));
    }
    // Every admitted target is its own line: the face and each Spiteful Sliver. The Slivers' own granted
    // "target player" triggers are singletons after F1 and take no pin.
    // No step-9c HOLD here: the generic provider names nobody under MayDeclineAttack (step 9e).
    CHECK(combat_pins == std::set<std::vector<int>>{ { dmgrx::PlayerId(1) }, { 1803 }, { 1804 } });
    for (const auto& p : plans)
    {
        const std::vector<int> pins = dmgrx::CombatPinsOf(p.reflect_targets);
        if (dmgrx::IsAttackHoldCode(pins.front())) { continue; }
        INFO("combat pin ", pins.front());
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        RolloutSimulateCombat(roll);
        const bool sliver = pins.front() != dmgrx::PlayerId(1);
        CHECK(roll.players[1].life == (sliver ? 20 - 3 - 2 * 3 : 20 - 3 - 3));
        if (sliver) { CHECK(Find(roll, pins.front()) == nullptr); }   // the amplifier died to the 3 ...
        // ... and the other Spiteful is untouched
        CHECK(Find(roll, pins.front() == 1803 ? 1804 : 1803) != nullptr);
        GameState exec = s;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        exec.phase = Phase::Combat;
        GameEngine ge(eng);
        ge.PlayOutFrom(exec, exec.turn_number, GameEngine::ResumeAt::Combat);
        CHECK(exec.players[1].life == roll.players[1].life);
    }
}

// ---- STEP 7: Loran's Escape (design 4.5 / 9 / 10 step 7) --------------------------------------------------

namespace
{
const Permanent* FindByName(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}
// A board where Loran's Escape is cast in main 1 alongside Blasphemous Act: a summoning-sick Boros Reckoner
// (#1901, no attack line) and a summoning-sick Mogg Maniac (#1902) -- the two NON-inert targets -- plus the
// three no-effect targets (Mind Stone #1903, Stuffy Doll #1904 with its printed indestructible, chosen the
// opponent) and two identical opponent Spirits (#1905, #1906). Five creatures: the Act costs 9 - 5 = {3}{R};
// lands: Plains + 6 Mountains (the Escape's {W} and the Act together).
GameState LoranBoard(bool with_act, bool gc_on_reckoner)
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    // GameState defaults this TRUE (the unstamped-conservative value); this board has no spell-target watcher, so
    // stamp it as a deck build would (otherwise the no-effect fold correctly refuses to fold the Doll).
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 1910);
    for (int i = 0; i < 6; ++i) { PutRfx(s, "Mountain", 1911 + i); }
    PutRfx(s, "Boros Reckoner", 1901).entered_this_turn = true;
    PutRfx(s, "Mogg Maniac", 1902).entered_this_turn = true;
    // Tapped: an untapped Mind Stone is a sac-draw DIG source, whose dig_choice twins the test executor
    // (CommitPhasePlan + TakeTurn) does not realise -- not what these tests measure.
    PutRfx(s, "Mind Stone", 1903).tapped = true;
    Permanent& d = PutRfx(s, "Stuffy Doll", 1904);
    d.chosen_player = 1;
    d.entered_this_turn = true;
    d.tapped = true;   // no ping line: keep the plan set to the Loran's / Act axes
    TokenRfx(s, 1905, 1, 1, 1, "Spirit");
    TokenRfx(s, 1906, 1, 1, 1, "Spirit");
    if (gc_on_reckoner) { AttachGc(s, 1907, 1901); }
    Card lor = DefRfx("Loran's Escape").card; lor.m_number = 1920;
    s.players[0].hand.push_back(lor);
    if (with_act) { Card act = DefRfx("Blasphemous Act").card; act.m_number = 1921; s.players[0].hand.insert(s.players[0].hand.begin(), act); }
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1930 + i; s.players[0].library.push_back(m); }
    return s;
}
int LoranTargetOf(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions) { if (a.card_name.str() == "Loran's Escape") { return a.enchant_target; } }
    return 0;
}
}   // namespace

TEST_CASE("rfx step 7: Loran's Escape's card data (artifact-or-creature target, indestructible, inert hexproof, scry 1)")
{
    const CardDefinition& d = DefRfx("Loran's Escape");
    CHECK(d.card.IsInstant());
    CHECK(d.card.m_mana_cost.ManaValue() == 1);
    CHECK(d.params.solo_target_trick);
    CHECK(d.params.trick_targets_artifact_or_creature);
    CHECK_FALSE(d.params.trick_own_target_only);
    CHECK(d.params.grants_temp_indestructible);
    CHECK(d.params.grants_temp_hexproof);
    CHECK(d.params.cast_scry == 1);
    // Legal set: artifacts and creatures, either side; not lands; not an opponent's Escaped (hexproof) creature.
    GameState s = LoranBoard(false, false);
    for (const Permanent& p : s.battlefield)
    {
        INFO(p.card.m_name.str());
        CHECK(ArtifactOrCreatureTrickTargetLegal(s, 0, p) == !p.card.IsLand());
    }
    Permanent* spirit = nullptr;
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 1905) { spirit = &p; } }
    REQUIRE(spirit != nullptr);
    spirit->temp_indestructible = true;
    CHECK_FALSE(ArtifactOrCreatureTrickTargetLegal(s, 0, *spirit));
}

TEST_CASE("rfx step 7: an Escaped Boros Reckoner survives Blasphemous Act and reflects 13; the scry fires")
{
    GameState s = LoranBoard(false, false);
    s.players[1].life = 60;   // room for all 39: at 20 the drain correctly stops at GameOver (after 26)
    const CardDefinition& lor = DefRfx("Loran's Escape");
    // The scry goes through ScryTop: under a top chooser (the viewer's) it is ASKED, with this card as the source.
    int asked = 0;
    TopChooser chooser = [&](const GameState&, const std::string& source, const std::vector<Card>& looked, LookKind kind)
    {
        ++asked;
        CHECK(source == "Loran's Escape");
        CHECK(looked.size() == 1);
        CHECK(kind == LookKind::Scry);
        return TopDisposition{};   // bottom it
    };
    const int top_before = s.players[0].library.front().m_number;
    g_play_top_chooser = &chooser;
    const bool resolved = ResolveSoloTargetTrick(s, 0, lor, 1901, 0, 0);
    g_play_top_chooser = nullptr;
    CHECK(resolved);
    CHECK(asked == 1);
    CHECK(s.players[0].library[s.players[0].library.size() - 1].m_number == top_before);   // bottomed
    REQUIRE(Find(s, 1901) != nullptr);
    CHECK(Find(s, 1901)->temp_indestructible);
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    REQUIRE(Find(s, 1901) != nullptr);                     // survived 13 (CR 702.12b)
    CHECK(Find(s, 1901)->damage == 13);
    CHECK(Find(s, 1904) != nullptr);                       // the Doll (printed indestructible) too
    CHECK(Find(s, 1902) == nullptr);                       // the Maniac died (LKI reflection still dealt)
    CHECK(Find(s, 1905) == nullptr);
    CHECK(Find(s, 1903) != nullptr);                       // Mind Stone is not a creature
    // Reckoner 13 (front: the face) + Maniac 13 + the Doll 13 (chosen: the opponent) -> 60 - 39.
    CHECK(s.players[1].life == 60 - 39);
    {   // the same Act WITHOUT the Escape: the Reckoner dies
        GameState t = LoranBoard(false, false);
        PerformDamageAllCreatures(t, 0, DefRfx("Blasphemous Act"), 13);
        CHECK(Find(t, 1901) == nullptr);
    }
}

TEST_CASE("rfx step 7: an Escaped Reckoner with Guilty Conscience loops to the kill under one sweep, and stops")
{
    for (int life : { 20, 60 })
    {
        INFO("opponent life ", life);
        GameState s = ArmedState();
        s.players[1].life = life;
        PutRfx(s, "Boros Reckoner", 1950);
        AttachGc(s, 1951, 1950);
        REQUIRE(ResolveSoloTargetTrick(s, 0, DefRfx("Loran's Escape"), 1950, 0, 0));
        PerformDamageAllCreatures(s, 0, DefRfx("Chain Reaction"), 1);   // a ping-sized sweep: X = 1
        CHECK(s.players[1].life <= 0);
        CHECK(s.players[1].life > -1 * 1 - 1);    // stops AT the kill: each cycle moves exactly 1
        CHECK(s.players[0].life == 20);
        REQUIRE(Find(s, 1950) != nullptr);
        CHECK(dmgrx::t_last_drain.stop == dmgrx::DrainStop::GameOver);
        CHECK(dmgrx::t_last_drain.resolutions <= 2 * life + 1);
    }
}

TEST_CASE("rfx step 7: the Escape's target is SEARCHED (folds stated), and every branch replays in the executor")
{
    const GameState initial = LoranBoard(false, false);
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    std::set<int> targets;
    for (const auto& p : plans) { const int t = LoranTargetOf(p); if (t != 0) { targets.insert(t); } }
    // Reckoner and Maniac each; ONE opponent Spirit (the identity fold); ONE no-effect representative (Mind
    // Stone and the Doll are the same scry-only line; own battlefield first, in battlefield order).
    CHECK(targets.count(1901) == 1);
    CHECK(targets.count(1902) == 1);
    CHECK(targets.count(1905) + targets.count(1906) == 1);
    CHECK(targets.count(1903) + targets.count(1904) == 1);
    CHECK(targets.size() == 4);
    int checked = 0;
    for (const auto& p : plans)
    {
        const int t = LoranTargetOf(p);
        if (t == 0) { continue; }
        INFO("Loran's target ", t);
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        REQUIRE(Find(roll, t) != nullptr);
        REQUIRE(Find(exec, t) != nullptr);
        CHECK(Find(roll, t)->temp_indestructible);
        CHECK(Find(exec, t)->temp_indestructible);
        for (const Permanent& q : roll.battlefield)
        {
            const Permanent* e = Find(exec, q.card.m_number);
            REQUIRE(e != nullptr);
            CHECK(e->temp_indestructible == q.temp_indestructible);
        }
        // The scry fired in both worlds the same way (same library order).
        REQUIRE(roll.players[0].library.size() == exec.players[0].library.size());
        for (std::size_t i = 0; i < roll.players[0].library.size(); ++i)
        { CHECK(roll.players[0].library[i].m_number == exec.players[0].library[i].m_number); }
        ++checked;
    }
    CHECK(checked >= 4);
}

TEST_CASE("rfx step 7: the Escape before the Act is a reachable plan, and it keeps the Reckoner")
{
    // The Act sits FIRST in hand: the line must not depend on hand order.
    const GameState initial = LoranBoard(true, false);
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int found = 0;
    for (const auto& p : plans)
    {
        if (LoranTargetOf(p) != 1901) { continue; }
        const bool act = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.card_name.str() == "Blasphemous Act"; });
        if (!act) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        if (Find(roll, 1901) == nullptr) { continue; }
        // (the Reckoner's own 13 is a searched target too: the face line kills; the drain stops at GameOver)
        if (roll.players[1].life <= 0) { ++found; }
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(Find(exec, 1901) != nullptr);
        CHECK(exec.players[1].life == roll.players[1].life);
    }
    CHECK(found >= 1);
}

TEST_CASE("rfx step 7: Guilty Conscience on the Doll BEFORE the Act is a reachable plan, and it loops to the kill")
{
    // The searched rfx order (design 4.8) covers GC too: GC on the (indestructible) Doll before the Act makes the
    // Doll's 13 come back to it, and the loop kills from 20; after the Act it is one 13. The Act sits FIRST in hand
    // and both are noncreature (CastOrderRank ties them), so before the order axis this line was unreachable.
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 1960);
    for (int i = 0; i < 6; ++i) { PutRfx(s, "Mountain", 1961 + i); }
    Permanent& d = PutRfx(s, "Stuffy Doll", 1970);
    d.chosen_player = 1;
    d.entered_this_turn = true;
    d.tapped = true;   // no ping line
    TokenRfx(s, 1971, 1, 1, 1, "Spirit");
    TokenRfx(s, 1972, 1, 1, 1, "Spirit");
    Card act = DefRfx("Blasphemous Act").card; act.m_number = 1980; s.players[0].hand.push_back(act);
    Card gc = DefRfx("Guilty Conscience").card; gc.m_number = 1981; s.players[0].hand.push_back(gc);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1990 + i; s.players[0].library.push_back(m); }
    const GameState initial = s;
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int before = 0, after = 0;
    for (const auto& p : plans)
    {
        int gc_at = -1, act_at = -1;
        for (int i = 0; i < static_cast<int>(p.actions.size()); ++i)
        {
            const std::string n = p.actions[i].card_name.str();
            if (n == "Guilty Conscience" && p.actions[i].enchant_target == 1970) { gc_at = i; }
            if (n == "Blasphemous Act") { act_at = i; }
        }
        if (gc_at < 0 || act_at < 0) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life == roll.players[1].life);
        if (gc_at < act_at) { ++before; CHECK(roll.players[1].life <= 0); }
        else                { ++after;  CHECK(roll.players[1].life == 20 - 13); }
    }
    CHECK(before >= 1);
    CHECK(after >= 1);
}

// ---- STEP 8: Nomads en-Kor redirection shields (design 2.2 step 1, 4.2, 10 step 8) ---------------------

namespace
{
// Nomads en-Kor(s) #2001.. + Stuffy Doll #2010 (chosen the opponent) + four opponent Spirits; opponent at `opp`.
GameState NomadsBoard(int nomads, int opp)
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    s.players[1].life = opp;
    for (int i = 0; i < nomads; ++i) { PutRfx(s, "Nomads en-Kor", 2001 + i); }
    PutRfx(s, "Stuffy Doll", 2010).chosen_player = 1;
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 2020 + i, 1, 1, 1, "Spirit"); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 8: en-Kor card data (the shared {0} shield param; a chooser, not a damage route)")
{
    for (const char* n : { "Nomads en-Kor", "Shaman en-Kor" })
    {
        const CardDefinition& d = DefRfx(n);
        CHECK(d.params.redirect_shield);
        CHECK(dmgrx::DefOffersShieldChoice(d));
        CHECK_FALSE(dmgrx::DefCanDamageCreatures(d));
        CHECK_FALSE(dmgrx::DefReflectsWithChoice(d));
    }
    CHECK(DefRfx("Nomads en-Kor").card.m_power == 1);
    CHECK(DefRfx("Shaman en-Kor").card.m_toughness == 2);
}

TEST_CASE("rfx step 8: Act + Nomads + Doll -- the shields move the Nomads' 13 onto the Doll: ONE event of 26")
{
    GameState s = NomadsBoard(1, 40);
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    REQUIRE(Find(s, 2010) != nullptr);
    CHECK(Find(s, 2010)->damage == 26);
    REQUIRE(Find(s, 2001) != nullptr);              // the Nomads survives: every point moved off it (F4)
    CHECK(Find(s, 2001)->damage == 0);
    CHECK(s.players[1].life == 40 - 26);            // ONE reflection for the total ...
    CHECK(dmgrx::t_last_drain.resolutions == 1);     // ... not 13 + 13
    for (int i = 0; i < 4; ++i) { CHECK(Find(s, 2020 + i) == nullptr); }
    // Two Nomads: 13 + 13 + 13 onto the Doll, still one trigger; identical en-Kors fold to one line.
    GameState t = NomadsBoard(2, 40);
    PerformDamageAllCreatures(t, 0, DefRfx("Blasphemous Act"), 13);
    CHECK(Find(t, 2010)->damage == 39);
    CHECK(t.players[1].life == 1);
    CHECK(dmgrx::t_last_drain.resolutions == 1);
    CHECK(Find(t, 2001) != nullptr);
    CHECK(Find(t, 2002) != nullptr);
}

TEST_CASE("rfx step 8: a shield whose target has left the battlefield does nothing and is not spent (Q-R1)")
{
    GameState s = NomadsBoard(1, 20);
    dmgrx::Batch b;
    b.src.push_back({ DefRfx("Blasphemous Act").card, 0, false });
    b.hits.push_back({ 0, { false, 2001 }, 1, false, false });
    b.shields.push_back({ 2001, 2099 });             // #2099 is not on the battlefield
    dmgrx::DealDamageBatch(s, b);
    CHECK(Find(s, 2001) == nullptr);                 // the 1 stayed on the 1/1 Nomads
    CHECK(s.players[1].life == 20);
    // The same shield list with a live target after the dead one: the dead one is skipped, the live one moves it.
    GameState t = NomadsBoard(1, 20);
    b.shields.push_back({ 2001, 2010 });
    dmgrx::DealDamageBatch(t, b);
    REQUIRE(Find(t, 2001) != nullptr);
    CHECK(Find(t, 2010)->damage == 1);
    CHECK(t.players[1].life == 19);
}

TEST_CASE("rfx step 8: chained shields (E1 -> E2 -> Doll) spend each shield once; the point keeps its source")
{
    GameState s = NomadsBoard(2, 20);
    dmgrx::Batch b;
    b.src.push_back({ DefRfx("Blasphemous Act").card, 0, false });
    b.hits.push_back({ 0, { false, 2001 }, 1, false, false });
    b.shields.push_back({ 2002, 2010 });             // listed FIRST: applies only on the second pass
    b.shields.push_back({ 2001, 2002 });
    b.shields.push_back({ 2002, 2010 });             // a second E2 shield: nothing left for it to move
    dmgrx::DealDamageBatch(s, b);
    REQUIRE(Find(s, 2001) != nullptr);
    REQUIRE(Find(s, 2002) != nullptr);
    CHECK(Find(s, 2001)->damage == 0);
    CHECK(Find(s, 2002)->damage == 0);
    CHECK(Find(s, 2010)->damage == 1);
    CHECK(s.players[1].life == 19);
}

TEST_CASE("rfx step 8: the shield allocation is SEARCHED -- Doll vs Reckoner branch, and each replays in the executor")
{
    // Nomads + Doll + a summoning-sick Boros Reckoner ("any target": its own sink class, not folded into the
    // Doll's face-only one) + 4 Spirits = 7 creatures: the Act costs {1}{R}. Opponent at 60 (no kill: every
    // line is played to its end state).
    GameState s = NomadsBoard(1, 60);
    PutRfx(s, "Boros Reckoner", 2011).entered_this_turn = true;
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 2010) { p.tapped = true; } }   // no ping line
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 2001) { p.entered_this_turn = true; } }   // no attack
    for (int i = 0; i < 2; ++i) { PutRfx(s, "Mountain", 2030 + i); }
    Card act = DefRfx("Blasphemous Act").card; act.m_number = 2040;
    s.players[0].hand.push_back(act);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 2050 + i; s.players[0].library.push_back(m); }
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    const int to_doll = dmgrx::ShieldCode(2010, 13), to_reck = dmgrx::ShieldCode(2011, 13);
    std::set<int> first_pins;
    for (const auto& p : plans)
    {
        const bool casts = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.card_name.str() == "Blasphemous Act"; });
        if (!casts) { continue; }
        REQUIRE_FALSE(p.reflect_targets.empty());
        const int pin = p.reflect_targets.front();   // the shield choice resolves BEFORE the reflections
        first_pins.insert(pin);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        const int dest = pin == to_doll ? 2010 : 2011;
        INFO("shield dest ", dest);
        // (the Nomads keeps none of the Act's 13, but the Reckoner's reflection may still be aimed at it)
        if (p.reflect_targets.size() >= 2 && p.reflect_targets[1] == dmgrx::PlayerId(1)) { CHECK(Find(roll, 2001) != nullptr); }
        // (the Reckoner's own reflection is a further searched target -- it may hit the Doll too)
        if (dest == 2010) { CHECK(Find(roll, 2010)->damage >= 26); }
        else { CHECK(Find(roll, 2011) == nullptr); CHECK(Find(roll, 2010)->damage >= 13); }
        GameState exec = s;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life == roll.players[1].life);
        REQUIRE(Find(exec, 2010) != nullptr);
        CHECK(Find(exec, 2010)->damage == Find(roll, 2010)->damage);
        CHECK((Find(exec, 2001) != nullptr) == (Find(roll, 2001) != nullptr));
    }
    CHECK(first_pins == std::set<int>{ to_doll, to_reck });
}

TEST_CASE("rfx step 8: no sink reflector -> the landmarks, {0} first (the legacy outcome where nothing pins)")
{
    // Nomads + a LIVE Boros Reckoner (3/3) under a 1-damage sweep: no sink with a reflection, so F4 does not hold.
    GameState s = ArmedState();
    PutRfx(s, "Nomads en-Kor", 2101);
    PutRfx(s, "Boros Reckoner", 2102);
    bool f4 = true;
    const auto opts = dmgrx::ShieldOptions(s, *Find(s, 2101), 1, {}, f4);
    CHECK_FALSE(f4);
    REQUIRE(opts.size() == 2);
    CHECK((opts[0].dest == 0 && opts[0].amount == 0));
    CHECK((opts[1].dest == 2102 && opts[1].amount == 1));
    // Unpinned (no plan): the front -- no shield; the Nomads dies, the Reckoner reflects only its own 1.
    const CardDefinition& pyro = DefRfx("Blasphemous Act");
    PerformDamageAllCreatures(s, 0, pyro, 1);
    CHECK(Find(s, 2101) == nullptr);
    REQUIRE(Find(s, 2102) != nullptr);
    CHECK(Find(s, 2102)->damage == 1);
}

TEST_CASE("rfx step 8: human play is ASKED a divide over the en-Kor and our other creatures")
{
    GameState s = NomadsBoard(1, 40);
    int asked = 0;
    std::vector<int> seen_legal;
    int seen_total = 0;
    TargetChooser chooser = [&](const GameState&, const CardDefinition& def, int, int, int per,
                                const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
    {
        ++asked;
        CHECK(def.params.redirect_shield);
        REQUIRE(dmgrx::t_viewer_shield != nullptr);
        seen_legal = dmgrx::t_viewer_shield->legal;
        CHECK(dmgrx::t_viewer_shield->defaults == std::vector<int>{ 0, 13 });   // the engine's F4 pick
        seen_total = per;
        // the human keeps 5 on the Nomads and moves 8 onto the Doll
        return { ChosenTarget{ 1, seen_legal[0], 5 }, ChosenTarget{ 1, seen_legal[1], 8 } };
    };
    TargetChooser* saved = g_play_target_chooser;
    g_play_target_chooser = &chooser;
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    g_play_target_chooser = saved;
    CHECK(asked == 1);
    CHECK(seen_total == 13);
    CHECK(seen_legal.size() == 2);                  // the Nomads itself, then the Doll (the Spirits are not ours)
    CHECK(Find(s, 2001) == nullptr);                 // 5 on a 1/1
    CHECK(Find(s, 2010)->damage == 21);
    CHECK(s.players[1].life == 40 - 21);
}

// ---- step 9: Shaman en-Kor's {1}{W} source pull ---------------------------------------------------------------
namespace
{
// Shaman en-Kor #2001 + Stuffy Doll #2010 (chosen the opponent) + four opponent Spirits #2020..; `plains` Plains
// #2030.. and `mountains` Mountains #2040.., untapped; opponent at `opp`.
GameState ShamanBoard(int opp, int plains, int mountains)
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    s.players[1].life = opp;
    PutRfx(s, "Shaman en-Kor", 2001);
    PutRfx(s, "Stuffy Doll", 2010).chosen_player = 1;
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 2020 + i, 1, 1, 1, "Spirit"); }
    for (int i = 0; i < plains; ++i) { PutRfx(s, "Plains", 2030 + i); }
    for (int i = 0; i < mountains; ++i) { PutRfx(s, "Mountain", 2040 + i); }
    return s;
}
int UntappedLands(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("rfx step 9: Shaman en-Kor's card data (the {1}{W} pull param beside the {0} shield)")
{
    const CardDefinition& d = DefRfx("Shaman en-Kor");
    REQUIRE(d.params.redirect_pull_cost.has_value());
    CHECK(d.params.redirect_pull_cost->ToString() == "{1}{W}");
    CHECK(d.params.redirect_shield);
    CHECK(dmgrx::DefOffersShieldChoice(d));
    CHECK_FALSE(DefRfx("Nomads en-Kor").params.redirect_pull_cost.has_value());
}

TEST_CASE("rfx step 9: Act + Shaman + Doll + Spirit -- the pull moves the Spirit's 13 onto the Shaman, its shields move "
          "26 on: the Doll is dealt 39 in ONE event, and the {1}{W} is paid")
{
    GameState s = ShamanBoard(60, 1, 1);
    const std::vector<int> pins{ dmgrx::PullCode(2020) };
    {
        dmgrx::PinScope ps(pins);
        PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    }
    REQUIRE(Find(s, 2010) != nullptr);
    CHECK(Find(s, 2010)->damage == 39);              // its own 13 + the Shaman's 13 + the Spirit's 13
    CHECK(s.players[1].life == 60 - 39);
    CHECK(dmgrx::t_last_drain.resolutions == 1);     // ONE reflection for the total
    REQUIRE(Find(s, 2001) != nullptr);               // the Shaman forwarded every point (F4): it survives
    CHECK(Find(s, 2001)->damage == 0);
    REQUIRE(Find(s, 2020) != nullptr);               // the pulled Spirit was dealt nothing
    CHECK(Find(s, 2020)->damage == 0);
    for (int i = 1; i < 4; ++i) { CHECK(Find(s, 2020 + i) == nullptr); }
    CHECK(UntappedLands(s) == 0);                    // the pull's {1}{W} was paid at the sweep
}

TEST_CASE("rfx step 9: without {1}{W} spare the pull is not offered -- the same pin does nothing")
{
    for (int lands : { 0, 1 })   // nothing; a lone Mountain (no {W})
    {
        GameState s = ShamanBoard(60, 0, lands);
        const std::vector<int> pins{ dmgrx::PullCode(2020) };
        std::vector<std::vector<int>> lists;
        dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { lists.push_back(legal); };
        {
            dmgrx::PinScope ps(pins);
            dmgrx::TargetProbeScope tp(probe, pins, 0);
            PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
        }
        CHECK(lists.empty());                         // no choice at all: the pull cannot be paid
        CHECK(Find(s, 2010)->damage == 26);           // step 8's line: the Shaman's own 13 shielded onto the Doll
        CHECK(Find(s, 2020) == nullptr);
        CHECK(UntappedLands(s) == lands);             // nothing tapped
    }
}

TEST_CASE("rfx step 9: the pull's option set -- stop first; folds P1 (own en-Kor), P2 (the Doll), P3 (identical "
          "Spirits); a multiset; the mana bounds the count")
{
    GameState s = ShamanBoard(60, 2, 2);             // {2}{W}{W}: two pulls, not three
    PutRfx(s, "Nomads en-Kor", 2002);
    PutRfx(s, "Mogg Maniac", 2011);
    const std::vector<int> pins{ dmgrx::PullCode(2020) };
    std::vector<std::vector<int>> lists;
    dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { lists.push_back(legal); };
    {
        dmgrx::PinScope ps(pins);
        dmgrx::TargetProbeScope tp(probe, pins, 0);
        PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    }
    REQUIRE(lists.size() >= 2);
    // battlefield order: Shaman, Doll, Spirits, lands, Nomads, Maniac -- the Nomads (P1) and the Doll (P2) are
    // folded out, the four Spirits are one class (P3), the Maniac (a doomed reflector) is kept
    CHECK(lists[0] == std::vector<int>{ dmgrx::PullCode(0), dmgrx::PullCode(2020), dmgrx::PullCode(2011) });
    // after a Spirit: the next Spirit or stop (the Maniac's class comes later in the order, so it is still open)
    CHECK(lists[1] == std::vector<int>{ dmgrx::PullCode(0), dmgrx::PullCode(2021), dmgrx::PullCode(2011) });
    // the second pick is unpinned -> the FRONT (stop): one pull, two lands tapped
    CHECK(UntappedLands(s) == 2);
    REQUIRE(Find(s, 2020) != nullptr);
    CHECK(Find(s, 2021) == nullptr);
}

TEST_CASE("rfx step 9: the pull is SEARCHED -- pull vs no pull branch, and each replays identically in the executor")
{
    // Shaman + Doll + 4 Spirits = 6 creatures: the Act costs {2}{R}; five lands leave exactly one {1}{W}.
    // Opponent at 80 (no kill: every line is played to its end state).
    GameState s = ShamanBoard(80, 3, 2);
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_number == 2010) { p.tapped = true; }             // no ping line
        if (p.card.m_number == 2001) { p.entered_this_turn = true; }  // no attack
    }
    Card act = DefRfx("Blasphemous Act").card; act.m_number = 2050;
    s.players[0].hand.push_back(act);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Plains").card; m.m_number = 2060 + i; s.players[0].library.push_back(m); }
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<int> first_pins;
    int n = 0;
    for (const auto& p : plans)
    {
        const bool casts = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.card_name.str() == "Blasphemous Act"; });
        if (!casts) { continue; }
        ++n;
        REQUIRE_FALSE(p.reflect_targets.empty());
        const int pin = p.reflect_targets.front();   // the pull resolves BEFORE the shields and the reflections
        first_pins.insert(pin);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        INFO("pull pin ", pin);
        if (pin == dmgrx::PullCode(2020))
        {
            CHECK(Find(roll, 2010)->damage == 39);
            CHECK(Find(roll, 2020) != nullptr);
            CHECK(UntappedLands(roll) == 0);
        }
        else { CHECK(Find(roll, 2010)->damage == 26); CHECK(Find(roll, 2020) == nullptr); }
        GameState exec = s;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life == roll.players[1].life);
        REQUIRE(Find(exec, 2010) != nullptr);
        CHECK(Find(exec, 2010)->damage == Find(roll, 2010)->damage);
        CHECK((Find(exec, 2020) != nullptr) == (Find(roll, 2020) != nullptr));
        CHECK(UntappedLands(exec) == UntappedLands(roll));
    }
    CHECK(n >= 2);
    CHECK(first_pins == std::set<int>{ dmgrx::PullCode(0), dmgrx::PullCode(2020) });
}

TEST_CASE("rfx step 9: human play is ASKED which creatures to pull from (either side, up to what the mana affords)")
{
    GameState s = ShamanBoard(80, 2, 2);
    int asked_pull = 0, asked_shield = 0;
    std::vector<int> seen_legal;
    int seen_max = -1;
    TargetChooser chooser = [&](const GameState& st, const CardDefinition& def, int, int max_targets, int,
                                const std::vector<ChosenTarget>& dflt) -> std::vector<ChosenTarget>
    {
        if (dmgrx::t_viewer_shield != nullptr) { ++asked_shield; return dflt; }   // keep the engine's allocation
        ++asked_pull;
        CHECK(def.params.redirect_pull_cost.has_value());
        REQUIRE(dmgrx::t_viewer_pull != nullptr);
        seen_legal = dmgrx::t_viewer_pull->legal;
        seen_max = max_targets;
        CHECK(dflt.empty());                          // unpinned: the engine's pick is no pull
        std::vector<ChosenTarget> out;
        for (int bi : seen_legal)
        {
            const int num = st.battlefield[static_cast<std::size_t>(bi)].card.m_number;
            if (num == 2020 || num == 2021) { out.push_back({ 1, bi, 0 }); }
        }
        return out;
    };
    TargetChooser* saved = g_play_target_chooser;
    g_play_target_chooser = &chooser;
    PerformDamageAllCreatures(s, 0, DefRfx("Blasphemous Act"), 13);
    g_play_target_chooser = saved;
    CHECK(asked_pull == 1);
    CHECK(seen_max == 2);
    CHECK(seen_legal.size() == 5);                   // the Doll and the four Spirits (not the Shaman itself)
    CHECK(Find(s, 2010)->damage == 13 + 13 + 26);    // the Shaman's 39 forwarded onto the Doll
    CHECK(Find(s, 2020) != nullptr);
    CHECK(Find(s, 2021) != nullptr);
    CHECK(Find(s, 2022) == nullptr);
    CHECK(UntappedLands(s) == 0);
    CHECK(asked_shield == 1);
}

// ---- Step 10: StuffyDollProvider (design section 8) -------------------------------------------------------------------

TEST_CASE("rfx step 10: Stuffy Doll routes to its own provider; the signature survives cutting any ONE card")
{
    EnsureCardsRfx();
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stuffy Doll/Stuffy Doll.cod"));
    CHECK(std::string(DetectDecisionProvider(d).Name()) == "StuffyDoll");
    for (const char* cut : {"Stuffy Doll", "Guilty Conscience", "Nomads en-Kor", "Shaman en-Kor", "Spiteful Sliver"})
    {
        Decklist e = d;
        e.mainboard.erase(std::remove_if(e.mainboard.begin(), e.mainboard.end(),
                                         [&](const Card& c) { return c.m_name.str() == cut; }),
                          e.mainboard.end());
        CHECK_MESSAGE(std::string(DetectDecisionProvider(e).Name()) == "StuffyDoll", "cutting ", cut);
    }
}

namespace
{
// Our Doll (chose the opponent), Mogg Maniac, Nomads en-Kor, Boros Reckoner, two Spiteful Slivers; one
// opponent Spirit. The ids the engine would offer a Reckoner-style "any target" reflection.
GameState FoldBoard()
{
    GameState s = ArmedState();
    PutRfx(s, "Stuffy Doll", 2101).chosen_player = 1;
    PutRfx(s, "Mogg Maniac", 2102);
    PutRfx(s, "Nomads en-Kor", 2103);
    PutRfx(s, "Boros Reckoner", 2104);
    PutRfx(s, "Spiteful Sliver", 2105);
    PutRfx(s, "Spiteful Sliver", 2106);
    TokenRfx(s, 2107, 1, 1, 1, "Spirit");
    return s;
}
std::vector<int> AllIds() { return { -2, 2101, 2102, 2103, 2104, 2105, 2106, 2107 }; }
}   // namespace

TEST_CASE("rfx step 10: the provider's SOUND folds F2/F3 drop mult-0 and mult-1 own targets; k >= 2 and the face stay")
{
    const GameState s = FoldBoard();
    const StuffyDollProvider p;
    std::vector<int> io = AllIds();
    p.ReflectTargetCandidates(s, 2104, 0, 3, static_cast<int>(CardParams::ReflectTo::AnyTarget), io);
    // Face first; the Doll (F2b), Maniac (F2b), Nomads (F2a, no instance) and Reckoner (F3, no GC on board)
    // are folded; the two Slivers (two granted instances each) stay searched. The opponent Spirit is dropped by
    // MTG_STUFFY_OPP_CREATURE_PRUNE (default ON since 2026-11-20).
    CHECK(io == std::vector<int>{ -2, 2105, 2106 });
}

TEST_CASE("rfx step 10: a GC elsewhere does not lift F2c (the source has none); a GC'd indestructible Doll moves to the FRONT")
{
    GameState s = FoldBoard();
    AttachGc(s, 2110, 2101);   // Guilty Conscience on the Doll: the unbounded amplifier
    const StuffyDollProvider p;
    std::vector<int> io = AllIds();
    p.ReflectTargetCandidates(s, 2104, 0, 3, static_cast<int>(CardParams::ReflectTo::AnyTarget), io);
    // The Reckoner source carries no GC, so routing through itself (F3) only delays the same 3: folded
    // (2026-11-20; before, any GC on the board kept it).
    CHECK(io == std::vector<int>{ 2101, -2, 2105, 2106 });
}

TEST_CASE("rfx F2c: a GC on the SOURCE keeps a one-instance own reflector (S -> T -> S fires the source's GC again)")
{
    GameState s = FoldBoard();
    PutRfx(s, "Screaming Nemesis", 2108);
    AttachGc(s, 2111, 2108);   // Guilty Conscience on the Nemesis that is reflecting
    const StuffyDollProvider p;
    std::vector<int> io = { -2, 2101, 2102, 2103, 2104, 2105, 2106, 2107 };   // "any OTHER target": not 2108
    p.ReflectTargetCandidates(s, 2108, 0, 3, static_cast<int>(CardParams::ReflectTo::AnyOtherTarget), io);
    // Doll / Maniac (F2b) and Nomads (F2a) still fold; the Reckoner stays (it can send the 3 back into the GC'd
    // Nemesis, which then deals damage again); Slivers stay (k = 2); the Spirit is pruned.
    CHECK(io == std::vector<int>{ -2, 2104, 2105, 2106 });
}

TEST_CASE("rfx step 10: with no opponent face in the list, nothing is dominated and nothing is folded")
{
    // Without the opponent's face in the list nothing is dominated by it, so nothing is dropped.
    const GameState s = FoldBoard();
    const StuffyDollProvider p;
    std::vector<int> io = { 2101, 2102, 2103, 2104 };
    p.ReflectTargetCandidates(s, 2105, 0, 3, static_cast<int>(CardParams::ReflectTo::AnyOtherTarget), io);
    CHECK(io == std::vector<int>{ 2101, 2102, 2103, 2104 });
}

TEST_CASE("rfx step 10: ExtraLethalDamage -- the Act's 13 through the Doll, the ping, and GC on a damaged Doll")
{
    GameState s = ArmedState();
    s.players[1].life = 13;
    for (int i = 0; i < 4; ++i) { PutRfx(s, i < 2 ? "Mountain" : "Plains", 2200 + i); }
    PutRfx(s, "Stuffy Doll", 2210).chosen_player = 1;
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 2220 + i, 1, 1, 1, "Spirit"); }
    Card act_c = DefRfx("Blasphemous Act").card; act_c.m_number = 2230; s.players[0].hand.push_back(act_c);
    Card gc_c = DefRfx("Guilty Conscience").card; gc_c.m_number = 2231; s.players[0].hand.push_back(gc_c);
    const StuffyDollProvider p;
    CHECK(p.HasExtraLethalModel());
    const CardDefinition* act  = &DefRfx("Blasphemous Act");
    const CardDefinition* doll = &DefRfx("Stuffy Doll");
    const CardDefinition* gcd  = &DefRfx("Guilty Conscience");
    CHECK(p.ExtraLethalDamage(s, {}) == 0);
    // A Doll def with no copy in hand is the plan's self-ping activation: 1 to the Doll -> 1 to the opponent.
    CHECK(p.ExtraLethalDamage(s, { doll }) == 1);
    // The Act: 13 reflected by the Doll (plus the ping when the plan also pings).
    CHECK(p.ExtraLethalDamage(s, { act }) == 13);
    CHECK(p.ExtraLethalDamage(s, { act, doll }) == 14);
    // GC onto the Doll plus the ping: the unbounded loop. GC with no damage reaching the Doll: nothing.
    CHECK(p.ExtraLethalDamage(s, { gcd, doll }) >= 1000000);
    CHECK(p.ExtraLethalDamage(s, { gcd }) == 0);
    // GC + the Act: the Act's 13 reaches the GC'd Doll -- the loop again.
    CHECK(p.ExtraLethalDamage(s, { gcd, act }) >= 1000000);
    // A tapped Doll cannot ping: the activation is not credited.
    s.battlefield[4].tapped = true;
    CHECK(p.ExtraLethalDamage(s, { doll }) == 0);
}

TEST_CASE("rfx step 10: a Shaman pull on a scheduled opponent spawn (numbered from 500000) encodes and decodes")
{
    const int spawn = GameState::kFirstOppSpawnNumber + 7;
    const int code  = dmgrx::PullCode(spawn);
    CHECK(dmgrx::PullDecode(code) == spawn);
    CHECK(code < dmgrx::ShieldCode((1 << 17) - 1, 1023));   // below every shield code
    CHECK(code > dmgrx::kCombatPinMark);                      // above the combat suffix mark
    CHECK(code < -2);                                         // never a player id
}

// ---- STEP 9b: the en-Kor riders on EVERY damage event; the USER's heuristic prunes (design section 14) ----------
namespace
{
const StuffyDollProvider& StuffyP() { static const StuffyDollProvider p; return p; }
// A reflection's event, built as ResolveTrig builds it: one source (a Boros Reckoner of ours), `amount` to `to`.
dmgrx::Batch ReflectionBatch(const GameState& s, int to, int amount)
{
    (void)s;
    dmgrx::Batch b;
    b.src.push_back({ DefRfx("Boros Reckoner").card, 0, true });
    b.hits.push_back({ 0, { false, to }, amount, false, false });
    b.window = dmgrx::RiderWindow::Reflection;
    return b;
}
int UntappedLands9b(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("rfx step 9b: a reflection aimed at a Nomads en-Kor -- the ENGINE forwards its shields; the Stuffy provider "
          "admits only our sweeper (lifted by MTG_UNPRUNE=redirectwindow)")
{
    // Generic provider (no deck provider attached): every window is admitted. F4: the Doll is the one sink
    // reflector, so the Nomads' 3 go onto it (a singleton list: no choice) and reflect to the opponent.
    {
        GameState s = ArmedState();
        s.players[1].life = 60;
        PutRfx(s, "Nomads en-Kor", 3001);
        PutRfx(s, "Stuffy Doll", 3002).chosen_player = 1;
        dmgrx::DealDamageBatch(s, ReflectionBatch(s, 3001, 3));
        REQUIRE(Find(s, 3001) != nullptr);
        CHECK(Find(s, 3001)->damage == 0);
        CHECK(Find(s, 3002)->damage == 3);
        CHECK(s.players[1].life == 57);
    }
    // The deck's provider: a reflection's event is not our sweeper -> no shield (the legacy outcome), unless lifted.
    {
        GameState s = ArmedState();
        s.m_provider = &StuffyP();
        s.players[1].life = 60;
        PutRfx(s, "Nomads en-Kor", 3001);
        PutRfx(s, "Stuffy Doll", 3002).chosen_player = 1;
        dmgrx::DealDamageBatch(s, ReflectionBatch(s, 3001, 3));
        if (DecisionUnpruned(UnprunedGate::RedirectWindow))
        {
            CHECK(Find(s, 3001) != nullptr);
            CHECK(s.players[1].life == 57);
        }
        else
        {
            CHECK(Find(s, 3001) == nullptr);   // the 1/1 took all 3
            CHECK(s.players[1].life == 60);
        }
    }
    // The hook itself: our sweeper only, every kind under the lifted gate.
    const GameState s = ArmedState();
    const bool open = DecisionUnpruned(UnprunedGate::RedirectWindow);
    CHECK(StuffyP().RedirectWindowAdmitted(s, 0, static_cast<int>(dmgrx::RiderWindow::Sweep), 0));
    CHECK(StuffyP().RedirectWindowAdmitted(s, 0, static_cast<int>(dmgrx::RiderWindow::Sweep), 1) == open);
    for (dmgrx::RiderWindow w : { dmgrx::RiderWindow::Reflection, dmgrx::RiderWindow::AuraHost, dmgrx::RiderWindow::SelfPing })
    { CHECK(StuffyP().RedirectWindowAdmitted(s, 0, static_cast<int>(w), 0) == open); }
}

TEST_CASE("rfx step 9b: a Shaman pull in a REFLECTION's event is a searched choice -- pinned, it moves the Spirit's 3 "
          "onto the Shaman (shields on to the Doll) and pays {1}{W}; under the Stuffy provider nothing is offered")
{
    for (int arm = 0; arm < 2; ++arm)
    {
        GameState s = ShamanBoard(60, 1, 1);
        if (arm == 1) { s.m_provider = &StuffyP(); }
        const std::vector<int> pins{ dmgrx::PullCode(2020) };
        std::vector<std::vector<int>> lists;
        dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { lists.push_back(legal); };
        {
            dmgrx::PinScope ps(pins);
            dmgrx::TargetProbeScope tp(probe, pins, 0);
            dmgrx::DealDamageBatch(s, ReflectionBatch(s, 2020, 3));
        }
        const bool offered = arm == 0 || DecisionUnpruned(UnprunedGate::RedirectWindow);
        INFO("arm ", arm);
        if (offered)
        {
            REQUIRE_FALSE(lists.empty());
            CHECK(lists.front().front() == dmgrx::PullCode(0));   // the FRONT is stop: no pull, no mana
            CHECK(std::find(lists.front().begin(), lists.front().end(), dmgrx::PullCode(2020)) != lists.front().end());
            REQUIRE(Find(s, 2020) != nullptr);
            CHECK(Find(s, 2020)->damage == 0);
            CHECK(Find(s, 2001)->damage == 0);    // the Shaman forwarded the 3 (F4: onto the Doll)
            CHECK(Find(s, 2010)->damage == 3);
            CHECK(s.players[1].life == 57);
            CHECK(UntappedLands9b(s) == 0);       // {1}{W} paid at the event
        }
        else
        {
            CHECK(lists.empty());
            CHECK(Find(s, 2020) == nullptr);
            CHECK(s.players[1].life == 60);
            CHECK(UntappedLands9b(s) == 2);
        }
    }
}

TEST_CASE("rfx step 9b: COMBAT -- Guilty Conscience on an attacking Nomads en-Kor: its trigger's 1 is shielded onto "
          "the Doll (generic); the Stuffy provider keeps the legacy outcome")
{
    for (int arm = 0; arm < 2; ++arm)
    {
        GameState s = ArmedState();
        if (arm == 1) { s.m_provider = &StuffyP(); }
        s.players[1].life = 60;
        PutRfx(s, "Nomads en-Kor", 3101);
        PutRfx(s, "Stuffy Doll", 3102).chosen_player = 1;
        AttachGc(s, 3103, 3101);
        s.players[1].life -= 1;   // the Nomads' combat damage, applied by the combat body
        dmgrx::CombatDamageDealt(s, { 3101 }, { 1 });
        const bool offered = arm == 0 || DecisionUnpruned(UnprunedGate::RedirectWindow);
        INFO("arm ", arm);
        if (offered)
        {
            REQUIRE(Find(s, 3101) != nullptr);
            CHECK(Find(s, 3101)->damage == 0);
            CHECK(Find(s, 3102)->damage == 1);
            CHECK(s.players[1].life == 58);   // 1 combat + 1 reflected by the Doll
        }
        else
        {
            CHECK(Find(s, 3101) == nullptr);   // GC's 1 killed the 1/1
            CHECK(s.players[1].life == 59);
        }
    }
}

namespace
{
// Our hosts for Guilty Conscience: ids as LegalEnchantTargets would list them (battlefield order).
std::vector<int> OwnCreatureIds(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.IsCreature()) { v.push_back(p.card.m_number); } }
    return v;
}
std::vector<int> GcHosts(const GameState& s)
{
    std::vector<int> io = OwnCreatureIds(s);
    StuffyP().DamageBackAuraHostCandidates(s, DefRfx("Guilty Conscience"), io);
    return io;
}
GameState HostBoard()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
}   // namespace

TEST_CASE("rfx step 9b: GC host PRUNE -- one host by default, two only in the split case (USER rulings)")
{
    const bool open = DecisionUnpruned(UnprunedGate::GcHost);
    // A Doll that can tap now dominates: ONE host (the Nomads, a vanilla and a settled Reckoner are pruned).
    {
        GameState s = HostBoard();
        PutRfx(s, "Nomads en-Kor", 3201);
        PutRfx(s, "Stuffy Doll", 3202).chosen_player = 1;
        PutRfx(s, "Boros Reckoner", 3203);
        const std::vector<int> all = OwnCreatureIds(s);
        CHECK(GcHosts(s) == (open ? all : std::vector<int>{ 3202 }));
    }
    // SPLIT: the Doll is summoning sick (no ping, no sweeper) but a settled Reckoner can attack now -> both.
    {
        GameState s = HostBoard();
        Permanent& d = PutRfx(s, "Stuffy Doll", 3211); d.chosen_player = 1; d.entered_this_turn = true;
        PutRfx(s, "Boros Reckoner", 3212);
        PutRfx(s, "Nomads en-Kor", 3213);
        const std::vector<int> all = OwnCreatureIds(s);
        CHECK(GcHosts(s) == (open ? all : std::vector<int>{ 3211, 3212 }));
    }
    // No Doll: a settled Mogg Maniac (power 1) can go off now; a summoning-sick Reckoner (power 3) is the bigger
    // wait-a-turn host -> both. With a sick reflector of NO greater power the go-off-now one is alone.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mogg Maniac", 3221);
        PutRfx(s, "Boros Reckoner", 3222).entered_this_turn = true;
        const std::vector<int> all = OwnCreatureIds(s);
        CHECK(GcHosts(s) == (open ? all : std::vector<int>{ 3221, 3222 }));
        GameState t = HostBoard();
        PutRfx(t, "Boros Reckoner", 3231);
        PutRfx(t, "Screaming Nemesis", 3232).entered_this_turn = true;   // 3/3: not bigger than the Reckoner
        CHECK(GcHosts(t) == (open ? OwnCreatureIds(t) : std::vector<int>{ 3231 }));
    }
    // Nothing can go off now: ONE wait-a-turn host -- the Doll if on board, else the highest power.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mogg Maniac", 3241).entered_this_turn = true;
        Permanent& d = PutRfx(s, "Stuffy Doll", 3242); d.chosen_player = 1; d.entered_this_turn = true;
        CHECK(GcHosts(s) == (open ? OwnCreatureIds(s) : std::vector<int>{ 3242 }));
        GameState t = HostBoard();
        PutRfx(t, "Mogg Maniac", 3251).entered_this_turn = true;
        PutRfx(t, "Boros Reckoner", 3252).entered_this_turn = true;
        CHECK(GcHosts(t) == (open ? OwnCreatureIds(t) : std::vector<int>{ 3252 }));
    }
    // Our castable sweeper is a starter for EVERY host: a sick Doll then dominates on its own.
    {
        GameState s = HostBoard();
        Permanent& d = PutRfx(s, "Stuffy Doll", 3261); d.chosen_player = 1; d.entered_this_turn = true;
        PutRfx(s, "Boros Reckoner", 3262);
        for (int i = 0; i < 9; ++i) { PutRfx(s, "Mountain", 3270 + i); }
        Card act = DefRfx("Blasphemous Act").card; act.m_number = 3280; s.players[0].hand.push_back(act);
        CHECK(GcHosts(s) == (open ? OwnCreatureIds(s) : std::vector<int>{ 3261 }));
    }
    // No loop-sustaining creature: the engine's list stands (never emptied).
    {
        GameState s = HostBoard();
        PutRfx(s, "Nomads en-Kor", 3291);
        TokenRfx(s, 3292, 0, 1, 1, "Soldier");
        CHECK(GcHosts(s) == OwnCreatureIds(s));
    }
}

TEST_CASE("rfx step 9b: GC host prune reaches the search -- CollectActions emits only the provider's host")
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    PutRfx(s, "Plains", 3301);
    PutRfx(s, "Stuffy Doll", 3302).chosen_player = 1;
    PutRfx(s, "Mogg Maniac", 3303);
    PutRfx(s, "Nomads en-Kor", 3304);
    Card gc = DefRfx("Guilty Conscience").card; gc.m_number = 3310; s.players[0].hand.push_back(gc);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 3320 + i; s.players[0].library.push_back(m); }
    std::set<int> hosts;
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
    { for (const Action& a : p.actions) { if (a.card_name.str() == "Guilty Conscience") { hosts.insert(a.enchant_target); } } }
    if (DecisionUnpruned(UnprunedGate::GcHost)) { CHECK(hosts.size() == 3); }
    else { CHECK(hosts == std::set<int>{ 3302 }); }   // the settled Doll pings now: ONE host
}

TEST_CASE("rfx step 9b: Loran's Escape target PRUNE -- the GC'd creature; else the highest-power non-Doll reflector; "
          "else the scry-only target")
{
    const bool open = DecisionUnpruned(UnprunedGate::EscapeTarget);
    const CardDefinition& lor = DefRfx("Loran's Escape");
    auto run = [&](const GameState& s, int inert, std::vector<int> io) {
        StuffyP().IndestructibleGrantTargetCandidates(s, lor, inert, io);
        return io;
    };
    GameState s = HostBoard();
    PutRfx(s, "Mogg Maniac", 3401);
    PutRfx(s, "Boros Reckoner", 3402);
    PutRfx(s, "Nomads en-Kor", 3403);
    PutRfx(s, "Stuffy Doll", 3404).chosen_player = 1;   // the no-effect representative (printed indestructible)
    TokenRfx(s, 3405, 1, 1, 1, "Spirit");
    const std::vector<int> io{ 3401, 3402, 3403, 3405, 3404 };
    // No GC: the highest-power reflector other than the Doll (Reckoner 3 > Maniac 1; the Nomads reflects nothing).
    CHECK(run(s, 3404, io) == (open ? io : std::vector<int>{ 3402 }));
    // GC on the Maniac: the Escape goes to it, whatever its power.
    GameState g = s;
    AttachGc(g, 3406, 3401);
    CHECK(run(g, 3404, io) == (open ? io : std::vector<int>{ 3401 }));
    // GC on the Doll (a no-effect target): the engine's no-effect representative stands for it.
    GameState gd = s;
    AttachGc(gd, 3407, 3404);
    CHECK(run(gd, 3404, io) == (open ? io : std::vector<int>{ 3404 }));
    // No reflector besides the Doll: the scry-only target (kept castable).
    GameState n = HostBoard();
    PutRfx(n, "Nomads en-Kor", 3411);
    PutRfx(n, "Stuffy Doll", 3412).chosen_player = 1;
    TokenRfx(n, 3413, 1, 1, 1, "Spirit");
    const std::vector<int> io2{ 3411, 3413, 3412 };
    CHECK(run(n, 3412, io2) == (open ? io2 : std::vector<int>{ 3412 }));
    // Nothing to keep (no reflector, no no-effect target): the engine's list stands.
    const std::vector<int> io3{ 3411, 3413 };
    CHECK(run(n, 0, io3) == io3);
}

TEST_CASE("rfx step 9b: Loran's Escape prune reaches the search -- one target per plan set (GC on the Maniac)")
{
    GameState s = LoranBoard(false, false);
    s.m_provider = &StuffyP();
    AttachGc(s, 1907, 1902);   // Guilty Conscience on the Mogg Maniac
    std::set<int> targets;
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true)) { const int t = LoranTargetOf(p); if (t != 0) { targets.insert(t); } }
    if (DecisionUnpruned(UnprunedGate::EscapeTarget)) { CHECK(targets.size() >= 4); }
    else { CHECK(targets == std::set<int>{ 1902 }); }
    GameState n = LoranBoard(false, false);
    n.m_provider = &StuffyP();
    targets.clear();
    for (const auto& p : TurnSolver::EnumerateMainPlans(n, true)) { const int t = LoranTargetOf(p); if (t != 0) { targets.insert(t); } }
    if (DecisionUnpruned(UnprunedGate::EscapeTarget)) { CHECK(targets.size() >= 4); }
    else { CHECK(targets == std::set<int>{ 1901 }); }   // the Reckoner (3) over the Maniac (1)
}

// ---- STEP 9c: the searched ATTACK HOLD of a GC-enchanted creature; the USER's GC-before-Escape order ----------
// USER 2026-11-17 ~20:45: "One slightly messy case is if we need to Guilty Conscience and Loren's Escape next turn.
// We need to not always attack in the meantime." ~20:50: "...(Guilty Conscience first?)"

TEST_CASE("rfx step 9c: hold codes -- encoding, AttackHeld reads only the leading codes, the drain skips them")
{
    const int h = dmgrx::AttackHoldCode(1601);
    CHECK(dmgrx::IsAttackHoldCode(h));
    CHECK(h > dmgrx::kCombatPinMark);
    CHECK(h < dmgrx::PullCode(0));                     // below every pull code
    CHECK(h < dmgrx::PullCode((1 << 28) - 1));
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::PlayerId(1)));
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::kCombatPinMark));
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::PullCode((1 << 28) - 1)));
    CHECK(dmgrx::LeadingAttackHolds({ h, dmgrx::AttackHoldCode(7), dmgrx::PlayerId(1) }) == 2);
    GameState s = ArmedState();
    s.scripted_combat_reflect = { h, dmgrx::PlayerId(1) };
    CHECK(dmgrx::AttackHeld(s, 1601));
    CHECK_FALSE(dmgrx::AttackHeld(s, 1602));
    s.scripted_combat_reflect = { dmgrx::PlayerId(1), h };   // not leading: a reflection pin, never a hold
    CHECK_FALSE(dmgrx::AttackHeld(s, 1601));
    s.reflect_armed = false;
    s.scripted_combat_reflect = { h };
    CHECK_FALSE(dmgrx::AttackHeld(s, 1601));                 // unarmed: inert
    // The drain: a GC'd Reckoner (not held) deals 3 in combat with a hold code for ANOTHER creature leading the
    // stream; its reflection (a choice: the face or the Doll -- the Reckoner itself has died to GC's 3 by then) takes
    // the pin after the hold, and the hold stays on the state.
    GameState d = ArmedState();
    PutRfx(d, "Boros Reckoner", 1601);
    AttachGc(d, 1602, 1601);
    PutRfx(d, "Stuffy Doll", 1603).chosen_player = 1;
    d.scripted_combat_reflect = { dmgrx::AttackHoldCode(1999), dmgrx::PlayerId(1) };
    d.players[1].life -= 3;
    dmgrx::CombatDamageDealt(d, { 1601 }, { 3 });
    CHECK(d.players[1].life == 14);                          // 3 combat + 3 reflected at the pinned face
    CHECK(d.scripted_combat_reflect == std::vector<int>{ dmgrx::AttackHoldCode(1999) });   // pin consumed, hold kept
}

namespace
{
// A settled GC'd Boros Reckoner that would attack; nothing in hand, two Mountains.
GameState HoldBoard()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Mountain", 3601);
    PutRfx(s, "Mountain", 3602);
    PutRfx(s, "Boros Reckoner", 3603);
    AttachGc(s, 3604, 3603);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Plains").card; m.m_number = 3620 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 9c: the search BRANCHES attack vs hold for a GC'd Reckoner, and both branches replay in the executor")
{
    for (int arm = 0; arm < 2; ++arm)
    {
        INFO("arm ", arm == 0 ? "generic provider" : "Stuffy provider");
        GameState s = HoldBoard();
        if (arm == 1) { s.m_provider = &StuffyP(); }
        TurnSolver::Plan pass;
        pass.land_decided = true;
        const auto plans = TurnSolver::SubdecisionAxesForTest(s, /*is_pre_combat=*/true, { pass });
        int hold_lines = 0, attack_lines = 0;
        for (const auto& p : plans)
        {
            const std::vector<int> pins = dmgrx::CombatPinsOf(p.reflect_targets);
            const bool hold = !pins.empty() && pins.front() == dmgrx::AttackHoldCode(3603);
            INFO("hold ", hold, " pins ", pins.size());
            if (hold) { CHECK(pins.size() == 1); }   // a held Reckoner deals no damage: no reflection choice follows
            GameState roll = s;
            TurnSolver::ApplyPlan(roll, p, true);
            RolloutSimulateCombat(roll);
            GameState exec = s;
            AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
            MtgTestSeam::CommitPhasePlan(eng, p, true);
            eng.TakeTurn(exec, true, ResolveStackRfx);
            exec.phase = Phase::Combat;
            GameEngine ge(eng);
            ge.PlayOutFrom(exec, exec.turn_number, GameEngine::ResumeAt::Combat);
            if (hold)
            {
                ++hold_lines;
                CHECK(roll.players[1].life == 20);
                REQUIRE(Find(roll, 3603) != nullptr);
                CHECK_FALSE(Find(roll, 3603)->tapped);
            }
            else
            {
                ++attack_lines;
                CHECK(roll.players[1].life < 20);
                CHECK(Find(roll, 3603) == nullptr);   // 3 combat, GC's 3 back: the 3/3 dies
            }
            // Lockstep: the executor's real combat made the same declaration and reached the same board.
            CHECK(exec.players[1].life == roll.players[1].life);
            CHECK((Find(exec, 3603) != nullptr) == (Find(roll, 3603) != nullptr));
        }
        // Step 9e: the generic provider names nobody under MayDeclineAttack, so only the Stuffy arm holds.
        CHECK(hold_lines == (arm == 1 ? 1 : 0));
        CHECK(attack_lines >= 1);
    }
}

TEST_CASE("rfx step 9c: no hold axis for an indestructible GC host, a sick one, or without GC; unarmed decks untouched")
{
    TurnSolver::Plan pass;
    pass.land_decided = true;
    // Step 9e: the hold set is the provider's MayDeclineAttack -- every case runs the Stuffy provider.
    auto holds = [&](GameState s) {
        s.m_provider = &StuffyP();
        int n = 0;
        for (const auto& p : TurnSolver::SubdecisionAxesForTest(s, true, { pass }))
        {
            const std::vector<int> c = dmgrx::CombatPinsOf(p.reflect_targets);
            if (!c.empty() && dmgrx::IsAttackHoldCode(c.front())) { ++n; }
        }
        return n;
    };
    {   // the Doll is indestructible: attacking costs it nothing
        GameState s = HoldBoard();
        s.battlefield.erase(s.battlefield.begin() + 2, s.battlefield.end());
        PutRfx(s, "Stuffy Doll", 3605).chosen_player = 1;
        AttachGc(s, 3606, 3605);
        CHECK(holds(s) == 0);
    }
    {   // an Escaped (indestructible this turn) Reckoner: no hold
        GameState s = HoldBoard();
        for (Permanent& q : s.battlefield) { if (q.card.m_number == 3603) { q.temp_indestructible = true; } }
        CHECK(holds(s) == 0);
    }
    {   // summoning sick: it cannot attack, nothing to hold
        GameState s = HoldBoard();
        for (Permanent& q : s.battlefield) { if (q.card.m_number == 3603) { q.entered_this_turn = true; } }
        CHECK(holds(s) == 0);
    }
    {   // no GC
        GameState s = HoldBoard();
        s.battlefield.pop_back();
        CHECK(holds(s) == 0);
    }
    {   // unarmed
        GameState s = HoldBoard();
        s.reflect_armed = false;
        CHECK(holds(s) == 0);
    }
    CHECK(holds(HoldBoard()) == 1);   // the control: the settled GC'd Reckoner is held under the Stuffy provider
    {   // two GC'd attackers: every subset (3 holds beside the natural attack)
        GameState s = HoldBoard();
        s.m_provider = &StuffyP();
        PutRfx(s, "Mogg Maniac", 3607);
        AttachGc(s, 3608, 3607);
        std::set<std::vector<int>> subsets;
        for (const auto& p : TurnSolver::SubdecisionAxesForTest(s, true, { pass }))
        {
            std::vector<int> c = dmgrx::CombatPinsOf(p.reflect_targets);
            c.resize(dmgrx::LeadingAttackHolds(c));
            subsets.insert(c);
        }
        CHECK(subsets == std::set<std::vector<int>>{ {}, { dmgrx::AttackHoldCode(3603) }, { dmgrx::AttackHoldCode(3607) },
                                                     { dmgrx::AttackHoldCode(3603), dmgrx::AttackHoldCode(3607) } });
    }
}

namespace
{
// Pin step 11's two heurarm slots for one test (-1 = the env default), restored on exit.
struct StuffyArm
{
    StuffyArm(int split, int order = -1)
    {
        heurarm::t_arm[heurarm::STUFFY_MAIN_SPLIT] = static_cast<std::int8_t>(split);
        heurarm::t_arm[heurarm::STUFFY_CAST_ORDER] = static_cast<std::int8_t>(order);
    }
    ~StuffyArm() { heurarm::t_arm[heurarm::STUFFY_MAIN_SPLIT] = -1; heurarm::t_arm[heurarm::STUFFY_CAST_ORDER] = -1; }
};
}   // namespace

TEST_CASE("rfx step 9c: CAST ORDER -- Guilty Conscience before Loran's Escape (USER); a plan casting both casts GC first")
{
    const StuffyArm arm(0);   // the step-9c order (step 11's order replaces it by default; its own case below)
    const StuffyDollProvider p;
    const GenericProvider g;
    GameState s = ArmedState();
    const int gc = p.CastOrderRank(s, DefRfx("Guilty Conscience"));
    const int esc = p.CastOrderRank(s, DefRfx("Loran's Escape"));
    CHECK(gc < esc);
    CHECK(esc == g.CastOrderRank(s, DefRfx("Loran's Escape")));
    CHECK(gc < p.CastOrderRank(s, DefRfx("Blasphemous Act")));
    for (const char* n : { "Blasphemous Act", "Chain Reaction", "Boros Reckoner", "Stuffy Doll", "Mind Stone", "Nomads en-Kor" })
    { INFO(n); CHECK(p.CastOrderRank(s, DefRfx(n)) == g.CastOrderRank(s, DefRfx(n))); }
    // A plan that casts both, with the Escape FIRST in hand.
    GameState b = HostBoard();
    b.m_provider = &StuffyP();
    PutRfx(b, "Plains", 3701);
    PutRfx(b, "Plains", 3702);
    PutRfx(b, "Boros Reckoner", 3703);
    Card e = DefRfx("Loran's Escape").card;    e.m_number = 3710; b.players[0].hand.push_back(e);
    Card c = DefRfx("Guilty Conscience").card; c.m_number = 3711; b.players[0].hand.push_back(c);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Plains").card; m.m_number = 3720 + i; b.players[0].library.push_back(m); }
    int both = 0;
    for (const auto& plan : TurnSolver::EnumerateMainPlans(b, true))
    {
        const std::vector<std::string> order = TurnSolver::RealisedNonSacCastOrder(b, plan);
        const auto ig = std::find(order.begin(), order.end(), "Guilty Conscience");
        const auto ie = std::find(order.begin(), order.end(), "Loran's Escape");
        if (ig == order.end() || ie == order.end()) { continue; }
        ++both;
        CHECK(ig < ie);
    }
    CHECK(both >= 1);
}

// ---- STEP 9d: Loran's Escape SAME-PLAN targets; the searched Loran's scry with a StuffyDollProvider verdict ----------
// USER 2026-11-17 ~23:25: "That should be fixed, given the potential creature -> Guilty Conscience -> Loran's Excape ->
// Blasphemous act line." and, on the scry: "It should be searched and typically overridden by a provider ... This is
// the kind of thing worth a prune."

namespace
{
Card HandRfx(GameState& s, const std::string& name, int number)
{
    Card c = DefRfx(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
    return c;
}
}   // namespace

TEST_CASE("rfx step 9d: Loran's Escape prune admits SAME-PLAN targets (hand reflectors, the same plan's GC hosts)")
{
    const bool open_esc = DecisionUnpruned(UnprunedGate::EscapeTarget);
    const bool open = open_esc || DecisionUnpruned(UnprunedGate::GcHost);   // the GC cases also read the host prune
    const CardDefinition& lor = DefRfx("Loran's Escape");
    auto run = [&](const GameState& s, int inert, std::vector<int> io) {
        StuffyP().IndestructibleGrantTargetCandidates(s, lor, inert, io);
        return io;
    };
    // A hand Reckoner and nothing on the battlefield but the scry-only Mind Stone: the Reckoner (it reflects; the
    // plan casts it first) AND the castable-alone scry line. Step 9b kept the Mind Stone alone.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mind Stone", 4001).tapped = true;
        HandRfx(s, "Boros Reckoner", 4002);
        const std::vector<int> io{ 4002, 4001 };
        CHECK(run(s, 4001, io) == io);
    }
    // No GC anywhere: the best reflector over battlefield + hand. A hand Reckoner (3) beats a settled Maniac (1); the
    // Maniac stays as the castable-alone line. The reverse (battlefield Reckoner, hand Maniac): the Reckoner alone.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mogg Maniac", 4011);
        HandRfx(s, "Boros Reckoner", 4012);
        const std::vector<int> io{ 4011, 4012 };
        CHECK(run(s, 0, io) == io);
        GameState t = HostBoard();
        PutRfx(t, "Boros Reckoner", 4021);
        HandRfx(t, "Mogg Maniac", 4022);
        CHECK(run(t, 0, { 4021, 4022 }) == (open_esc ? std::vector<int>{ 4021, 4022 } : std::vector<int>{ 4021 }));
    }
    // GC in HAND (the same plan may cast it, before the Escape): the creatures it would enchant. The GC-host prune's
    // split case keeps the settled Maniac (can go off now) and the sick Reckoner (bigger, wait a turn) -> both are
    // Escape targets; step 9b kept only the Reckoner (highest power), so "GC on the Maniac, Escape on it" was lost.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mogg Maniac", 4031);
        PutRfx(s, "Boros Reckoner", 4032).entered_this_turn = true;
        PutRfx(s, "Nomads en-Kor", 4033);
        HandRfx(s, "Guilty Conscience", 4034);
        const std::vector<int> io{ 4031, 4032, 4033 };
        CHECK(run(s, 0, io) == (open ? io : std::vector<int>{ 4031, 4032 }));
    }
    // GC in hand, one battlefield host (the Maniac) and a hand Reckoner: GC can go on either (the Reckoner once the
    // plan has cast it) -> both.
    {
        GameState s = HostBoard();
        PutRfx(s, "Mogg Maniac", 4041);
        HandRfx(s, "Boros Reckoner", 4042);
        HandRfx(s, "Guilty Conscience", 4043);
        const std::vector<int> io{ 4041, 4042 };
        CHECK(run(s, 0, io) == io);
    }
    // GC in hand whose host is the indestructible Doll (a Doll with a starter is the ONE host): the no-effect
    // representative stands for it, beside the best reflector.
    {
        GameState s = HostBoard();
        s.deck_has_spell_target_watch = false;
        PutRfx(s, "Stuffy Doll", 4051).chosen_player = 1;   // settled, untapped: its {T} ping is a starter
        PutRfx(s, "Boros Reckoner", 4052);
        PutRfx(s, "Nomads en-Kor", 4053);
        HandRfx(s, "Guilty Conscience", 4054);
        const std::vector<int> io{ 4052, 4053, 4051 };
        CHECK(run(s, 4051, io) == (open ? io : std::vector<int>{ 4052, 4051 }));
    }
}

TEST_CASE("rfx step 9d: the same-plan hand target reaches the search (Reckoner from hand, Escape on it)")
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 4101);
    for (int i = 0; i < 4; ++i) { PutRfx(s, "Mountain", 4102 + i); }
    PutRfx(s, "Mind Stone", 4110).tapped = true;    // the no-effect (scry-only) representative
    HandRfx(s, "Boros Reckoner", 4111);
    HandRfx(s, "Loran's Escape", 4112);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 4120 + i; s.players[0].library.push_back(m); }
    std::set<std::string> hand_targets;
    std::set<int> targets;
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() != "Loran's Escape") { continue; }
            targets.insert(a.enchant_target);
            if (!a.trick_hand_target.empty()) { hand_targets.insert(a.trick_hand_target); }
        }
    }
    CHECK(hand_targets.count("Boros Reckoner") == 1);
    CHECK(targets.count(4110) == 1);   // the castable-alone scry line stays
}

TEST_CASE("rfx step 9d: StuffyDollProvider ScryVerdict -- keep a missing piece / a land when short, bottom a flood land")
{
    const bool open = DecisionUnpruned(UnprunedGate::StuffyScry);
    const StuffyDollProvider& p = StuffyP();
    auto card = [](const std::string& n) { Card c = DefRfx(n).card; c.m_number = 4299; return c; };
    // Lands: 3 in play + 1 in hand = 4 < 5 -> keep; 5 -> no verdict; 7 -> bottom.
    GameState s = HostBoard();
    for (int i = 0; i < 3; ++i) { PutRfx(s, "Mountain", 4201 + i); }
    HandRfx(s, "Plains", 4210);
    CHECK(p.ScryVerdict(s, card("Plains")) == (open ? -1 : 1));
    PutRfx(s, "Mountain", 4204);
    CHECK(p.ScryVerdict(s, card("Plains")) == -1);
    PutRfx(s, "Mountain", 4205);
    PutRfx(s, "Mountain", 4206);
    CHECK(p.ScryVerdict(s, card("Plains")) == (open ? -1 : 0));
    CHECK_FALSE(p.ScryKeepOnTop(s, card("Plains")));
    // A sweeper: kept while we hold none; no verdict with one in hand.
    CHECK(p.ScryVerdict(s, card("Blasphemous Act")) == (open ? -1 : 1));
    CHECK(p.ScryKeepOnTop(s, card("Blasphemous Act")));
    HandRfx(s, "Chain Reaction", 4211);
    CHECK(p.ScryVerdict(s, card("Blasphemous Act")) == -1);
    // A reflector: kept while we control and hold none; no verdict once one is in play.
    CHECK(p.ScryVerdict(s, card("Boros Reckoner")) == (open ? -1 : 1));
    PutRfx(s, "Mogg Maniac", 4212);
    CHECK(p.ScryVerdict(s, card("Boros Reckoner")) == -1);
    CHECK(p.ScryVerdict(s, card("Stuffy Doll")) == -1);
    // Everything else: no verdict.
    CHECK(p.ScryVerdict(s, card("Mind Stone")) == -1);
    CHECK(p.ScryVerdict(s, card("Guilty Conscience")) == -1);
    CHECK(p.ScryVerdict(s, card("Nomads en-Kor")) == -1);
}

namespace
{
// Plains + 2 Mountains, a settled Reckoner, Loran's Escape in hand, a library whose top is `top`.
GameState ScryBoard(const std::string& top)
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 4301);
    PutRfx(s, "Mountain", 4302);
    PutRfx(s, "Mountain", 4303);
    PutRfx(s, "Boros Reckoner", 4304);
    HandRfx(s, "Loran's Escape", 4310);
    Card t = DefRfx(top).card; t.m_number = 4320; s.players[0].library.push_back(t);
    for (int i = 0; i < 9; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 4321 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 9d: Loran's scry is SEARCHED (pinned twin, both worlds) and the verdict prunes a firm card")
{
    // Mind Stone on top: no verdict -> each Escape variant is twinned (scry_pin -1 = the provider's keep, 1 = bottom).
    const GameState initial = ScryBoard("Mind Stone");
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    std::set<int> pins;
    int checked = 0;
    for (const auto& p : plans)
    {
        const Action* esc = nullptr;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Loran's Escape") { esc = &a; } }
        if (esc == nullptr) { continue; }
        pins.insert(esc->scry_pin);
        INFO("scry_pin ", static_cast<int>(esc->scry_pin));
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        const auto& lib = roll.players[0].library;
        REQUIRE(lib.size() == exec.players[0].library.size());
        for (std::size_t i = 0; i < lib.size(); ++i) { CHECK(lib[i].m_number == exec.players[0].library[i].m_number); }
        if (esc->scry_pin == 1) { CHECK(lib[lib.size() - 1].m_number == 4320); }   // bottomed
        else                    { CHECK(lib[0].m_number == 4320); }  // kept (the provider's default for a nonland)
        ++checked;
    }
    CHECK(pins == std::set<int>{ -1, 1 });
    CHECK(checked >= 2);
    // A firm card -- Blasphemous Act while we hold no sweeper: KEEP. The fan is sized off the look COUNT, never off the
    // hidden top (no clairvoyance about the look), so the twin still exists; the verdict applies at RESOLUTION, where it
    // leaves one candidate: the twin's pin clamps to it and the Act stays on top in both variants (unless lifted).
    const GameState firm_board = ScryBoard("Blasphemous Act");
    const int act_num = firm_board.players[0].library[0].m_number;
    std::set<int> firm;
    for (const auto& p : TurnSolver::EnumerateMainPlans(firm_board, true))
    {
        const Action* esc = nullptr;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Loran's Escape") { esc = &a; } }
        if (esc == nullptr) { continue; }
        firm.insert(esc->scry_pin);
        GameState roll = firm_board;
        TurnSolver::ApplyPlan(roll, p, true);
        const auto& lib = roll.players[0].library;
        REQUIRE(!lib.empty());
        const bool bottomed = lib[lib.size() - 1].m_number == act_num;
        CHECK(bottomed == (esc->scry_pin == 1 && DecisionUnpruned(UnprunedGate::StuffyScry)));
    }
    CHECK(firm == std::set<int>{ -1, 1 });
}

// ---- STEP 9e: the attack-hold PROVIDER HOOK (USER 2026-11-18 ~00:37) and human play's "attack with X?" --------
// "I think we can make it an exception to the always attack-rule. Perhaps have a deck heuristic that can be
// consulted to reject attacking?" DecisionProvider::MayDeclineAttack names who may stay home (default: nobody);
// the searched fan (step 9c) and the human prompt (AskHumanAttackHolds) read the same hook.

TEST_CASE("rfx step 9e: MayDeclineAttack -- default false; Stuffy names a GC'd, non-indestructible creature only")
{
    GameState s = HoldBoard();                                   // a settled GC'd Reckoner (3603, GC 3604)
    PutRfx(s, "Stuffy Doll", 3605).chosen_player = 1;
    AttachGc(s, 3606, 3605);                                     // GC'd but indestructible (printed)
    PutRfx(s, "Mogg Maniac", 3607);                              // no GC
    PutRfx(s, "Mogg Maniac", 3608).temp_indestructible = true;   // GC'd, Escaped this turn
    AttachGc(s, 3609, 3608);
    const GenericProvider g;
    for (const Permanent& q : s.battlefield)
    {
        INFO("permanent ", q.card.m_number);
        CHECK_FALSE(g.MayDeclineAttack(s, q));
        CHECK(StuffyP().MayDeclineAttack(s, q) == (q.card.m_number == 3603));
    }
}

namespace
{
struct HumanAttackAsk
{
    int answer = -1;
    std::vector<int> asked;          // examined[0]'s card number per ask
    std::vector<int> defaults;       // heuristic_pick per ask
    std::vector<std::string> sources;
    DigChooser fn;
    DigChooser* prior = nullptr;
    HumanAttackAsk()
    {
        fn = [this](const GameState&, int, const std::string& src, const std::vector<Card>& ex,
                    const std::vector<int>& legal, int def) {
            REQUIRE(ex.size() == 1u);
            CHECK(legal == std::vector<int>{ 0 });
            asked.push_back(ex[0].m_number);
            defaults.push_back(def);
            sources.push_back(src);
            return answer == 99 ? def : answer;
        };
        prior = g_play_dig_chooser;
        g_play_dig_chooser = &fn;
    }
    ~HumanAttackAsk() { g_play_dig_chooser = prior; }
};
bool Declared(const GameState& s, int number)
{
    for (int i : DeclareAttackerIndices(s)) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return true; } }
    return false;
}
// HoldBoard + a settled Mogg Maniac without a GC (3607): it attacks and is never asked about.
GameState HumanHoldBoard()
{
    GameState s = HoldBoard();
    s.m_provider = &StuffyP();
    PutRfx(s, "Mogg Maniac", 3607);
    return s;
}
}   // namespace

TEST_CASE("rfx step 9e: human play asks 'attack with X?' ONLY for the creature the hook names; 'no' holds it")
{
    {   // "keep it home": asked once, for the GC'd Reckoner, default attack; it does not attack, the Maniac does
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = -1;
        CHECK(AskHumanAttackHolds(s) == 1);
        CHECK(h.asked == std::vector<int>{ 3603 });
        CHECK(h.defaults == std::vector<int>{ 0 });
        CHECK(h.sources[0].find("(may attack)") != std::string::npos);
        CHECK(dmgrx::AttackHeld(s, 3603));
        CHECK_FALSE(Declared(s, 3603));
        CHECK(Declared(s, 3607));
    }
    {   // "attack": no hold written, both attack
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = 0;
        CHECK(AskHumanAttackHolds(s) == 1);
        CHECK(s.scripted_combat_reflect.empty());
        CHECK(Declared(s, 3603));
        CHECK(Declared(s, 3607));
    }
    {   // the REAL declaration (AIEngine::DeclareAttackers) asks and honours the answer
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = -1;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        const std::vector<Permanent*> atk = eng.DeclareAttackers(s);
        CHECK(h.asked == std::vector<int>{ 3603 });
        REQUIRE(atk.size() == 1u);
        CHECK(atk[0]->card.m_number == 3607);
    }
    {   // the generic provider names nobody: no prompt at all (every other deck)
        GameState s = HumanHoldBoard();
        s.m_provider = nullptr;
        HumanAttackAsk h;
        CHECK(AskHumanAttackHolds(s) == 0);
        CHECK(h.asked.empty());
        CHECK(Declared(s, 3603));
    }
    {   // an indestructible GC host (the Doll) and a summoning-sick GC'd creature are not asked about
        GameState s = HumanHoldBoard();
        for (Permanent& q : s.battlefield) { if (q.card.m_number == 3603) { q.entered_this_turn = true; } }
        PutRfx(s, "Stuffy Doll", 3605).chosen_player = 1;
        AttachGc(s, 3606, 3605);
        HumanAttackAsk h;
        CHECK(AskHumanAttackHolds(s) == 0);
    }
    {   // no chooser (autonomous play, every search scope): nothing asked, nothing held
        GameState s = HumanHoldBoard();
        CHECK(AskHumanAttackHolds(s) == 0);
        CHECK(s.scripted_combat_reflect.empty());
    }
}

TEST_CASE("rfx step 9e: a --force-attackers replay -- the prompt's default is the RECORDED declaration")
{
    std::vector<std::string> recorded;
    AttackersChooser pin = [&](int) -> const std::vector<std::string>* { return &recorded; };
    AttackersChooser* prior = g_play_attackers_chooser;
    g_play_attackers_chooser = &pin;
    {   // the recording held the Reckoner (absent from the recorded set): default -1, held
        recorded = { "Mogg Maniac" };
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = 99;   // take the default
        CHECK(AskHumanAttackHolds(s) == 1);
        CHECK(h.defaults == std::vector<int>{ -1 });
        CHECK_FALSE(Declared(s, 3603));
        CHECK(Declared(s, 3607));
    }
    {   // the recording attacked with it: default 0, attacks
        recorded = { "Boros Reckoner", "Mogg Maniac" };
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = 99;
        CHECK(AskHumanAttackHolds(s) == 1);
        CHECK(h.defaults == std::vector<int>{ 0 });
        CHECK(Declared(s, 3603));
    }
    {   // a stream answer "keep it home" outranks a pin that names it (the pinned path reads the hold)
        recorded = { "Boros Reckoner", "Mogg Maniac" };
        GameState s = HumanHoldBoard();
        HumanAttackAsk h;
        h.answer = -1;
        AskHumanAttackHolds(s);
        CHECK_FALSE(Declared(s, 3603));
        CHECK(Declared(s, 3607));
    }
    g_play_attackers_chooser = prior;
}

// ---- STEP 11: the main split (sweepers in main 2 only), the USER's total cast order, Mind Stone's dig at the end of
// main 1. USER 2026-11-17 ~21:48: "...So in that case it would just be sweepers in main 2."; 2026-11-18 00:55: "I want a
// full order with no ties."; 01:00: "Though we should also add mind stone's ability. Perhaps at the end of main 1."

TEST_CASE("rfx step 11: DeckUsesSecondMain -- Stuffy Doll plays a second main by default; =0 restores one main; one reader")
{
    EnsureCardsRfx();
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Stuffy Doll/Stuffy Doll.cod"));
    {
        const StuffyArm arm(-1);
        CHECK(StuffyMainSplitOn());
        CHECK(StuffyCastOrderOn());
        CHECK(GoldFishRunner::DeckUsesSecondMain(d));
    }
    {
        const StuffyArm arm(0);
        CHECK_FALSE(StuffyMainSplitOn());
        CHECK_FALSE(StuffyCastOrderOn());   // the sub-flag is inert while the split is off
        CHECK_FALSE(GoldFishRunner::DeckUsesSecondMain(d));
    }
    {
        const StuffyArm arm(1, 0);
        CHECK(StuffyMainSplitOn());
        CHECK_FALSE(StuffyCastOrderOn());
        CHECK(GoldFishRunner::DeckUsesSecondMain(d));
    }
    // Sweepers by PARAM.
    CHECK(StuffyIsCreatureSweeper(DefRfx("Blasphemous Act")));
    CHECK(StuffyIsCreatureSweeper(DefRfx("Chain Reaction")));
    for (const char* n : { "Loran's Escape", "Guilty Conscience", "Mogg Maniac", "Stuffy Doll", "Mind Stone" })
    { INFO(n); CHECK_FALSE(StuffyIsCreatureSweeper(DefRfx(n))); }
}

namespace
{
// Four Mountains, a settled Mogg Maniac, four opponent Spirits (Act costs {3}{R}); hand Act, Chain, Boros Reckoner.
GameState SplitBoard()
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.uses_second_main = true;
    for (int i = 0; i < 4; ++i) { PutRfx(s, "Mountain", 4101 + i); }
    PutRfx(s, "Mogg Maniac", 4110);
    for (int i = 0; i < 4; ++i) { TokenRfx(s, 4120 + i, 1, 1, 1, "Spirit"); }
    HandRfx(s, "Blasphemous Act", 4130);
    HandRfx(s, "Chain Reaction", 4131);
    HandRfx(s, "Boros Reckoner", 4132);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 4140 + i; s.players[0].library.push_back(m); }
    return s;
}
std::set<std::string> CastNames(const std::vector<TurnSolver::Plan>& plans)
{
    std::set<std::string> out;
    for (const auto& p : plans)
    { for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { out.insert(a.card_name.str()); } } }
    return out;
}
}   // namespace

TEST_CASE("rfx step 11: main 1 never offers a sweeper; main 2 does; creatures in BOTH; =0 offers the sweeper in main 1")
{
    {
        const StuffyArm arm(-1);
        GameState s = SplitBoard();
        const std::set<std::string> m1 = CastNames(TurnSolver::EnumerateMainPlans(s, true));
        CHECK(m1.count("Blasphemous Act") == 0);
        CHECK(m1.count("Chain Reaction") == 0);
        CHECK(m1.count("Boros Reckoner") == 1);
        s.phase = Phase::PostCombatMain;
        const std::set<std::string> m2 = CastNames(TurnSolver::EnumerateMainPlans(s, false));
        CHECK(m2.count("Blasphemous Act") == 1);
        CHECK(m2.count("Chain Reaction") == 1);
        CHECK(m2.count("Boros Reckoner") == 1);
        // The provider hook itself: main 1 refuses exactly the sweeper casts.
        Action act; act.kind = Action::Kind::CastFromHand; act.def = &DefRfx("Blasphemous Act");
        act.card_name = act.def->card.m_name;
        CHECK_FALSE(StuffyP().CollectedActionAllowed(s, act, true));
        CHECK(StuffyP().CollectedActionAllowed(s, act, false));
        Action cr = act; cr.def = &DefRfx("Boros Reckoner"); cr.card_name = cr.def->card.m_name;
        CHECK(StuffyP().CollectedActionAllowed(s, cr, true));
    }
    {
        const StuffyArm arm(0);
        GameState s = SplitBoard();
        s.uses_second_main = false;
        const std::set<std::string> m1 = CastNames(TurnSolver::EnumerateMainPlans(s, true));
        CHECK(m1.count("Blasphemous Act") == 1);
        CHECK(m1.count("Chain Reaction") == 1);
    }
}

TEST_CASE("rfx step 11: the USER's TOTAL cast order -- every listed card on its own rank, in the USER's sequence")
{
    const StuffyArm arm(-1);
    const StuffyDollProvider p;
    GameState s = ArmedState();
    const char* order[] = { "Mind Stone", "Nomads en-Kor", "Shaman en-Kor", "Mogg Maniac", "Screaming Nemesis",
                            "Spiteful Sliver", "Boros Reckoner", "Stuffy Doll", "Guilty Conscience", "Loran's Escape",
                            "Blasphemous Act", "Chain Reaction" };
    int prev = -1;
    for (const char* n : order)
    {
        INFO(n);
        const int r = p.CastOrderRank(s, DefRfx(n));
        CHECK(r > prev);   // strictly increasing: no ties anywhere
        prev = r;
        // The report's "main" column: only the sweepers are main 2.
        const auto mp = p.MainPhaseOverride(s, DefRfx(n));
        REQUIRE(mp.has_value());
        CHECK((*mp == DecisionProvider::MainPhase::Main2) == StuffyIsCreatureSweeper(DefRfx(n)));
        if (!StuffyIsCreatureSweeper(DefRfx(n))) { CHECK(*mp == DecisionProvider::MainPhase::Both); }
    }
    // An unlisted card keeps its generic tier, after the listed cards of that tier.
    const GenericProvider g;
    const CardDefinition& extra_creature = DefRfx("Venerable Knight");
    CHECK(g.CastOrderRank(s, extra_creature) == 10);
    CHECK(p.CastOrderRank(s, extra_creature) > p.CastOrderRank(s, DefRfx("Stuffy Doll")));
    CHECK(p.CastOrderRank(s, extra_creature) < p.CastOrderRank(s, DefRfx("Guilty Conscience")));
    CHECK(p.OrderOpaqueCastsByRank());
    CHECK(p.FixesTrickBeforeSweeperOrder());
    {
        const StuffyArm off(0);
        CHECK_FALSE(p.OrderOpaqueCastsByRank());
        CHECK_FALSE(p.FixesTrickBeforeSweeperOrder());
        CHECK_FALSE(p.MainPhaseOverride(s, DefRfx("Blasphemous Act")).has_value());
        CHECK(p.CastOrderRank(s, DefRfx("Loran's Escape")) == g.CastOrderRank(s, DefRfx("Loran's Escape")));
    }
}

TEST_CASE("rfx step 11: a main-2 plan casting Loran's Escape AND a sweeper casts the Escape FIRST (no searched reverse)")
{
    GameState b = HostBoard();
    b.m_provider = &StuffyP();
    b.uses_second_main = true;
    b.phase = Phase::PostCombatMain;
    for (int i = 0; i < 3; ++i) { PutRfx(b, "Plains", 4201 + i); }
    for (int i = 0; i < 3; ++i) { PutRfx(b, "Mountain", 4204 + i); }
    PutRfx(b, "Boros Reckoner", 4210);
    PutRfx(b, "Mogg Maniac", 4211);
    for (int i = 0; i < 4; ++i) { TokenRfx(b, 4220 + i, 1, 1, 1, "Spirit"); }
    HandRfx(b, "Blasphemous Act", 4230);   // FIRST in hand
    HandRfx(b, "Loran's Escape", 4231);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Plains").card; m.m_number = 4240 + i; b.players[0].library.push_back(m); }
    for (int arm_order : { -1, 0 })
    {
        INFO("cast-order arm " << arm_order);
        const StuffyArm arm(1, arm_order);
        int both = 0, escape_first = 0, act_first = 0;
        for (const auto& plan : TurnSolver::EnumerateMainPlans(b, false))
        {
            const std::vector<std::string> order = TurnSolver::RealisedNonSacCastOrder(b, plan);
            const auto ia = std::find(order.begin(), order.end(), "Blasphemous Act");
            const auto ie = std::find(order.begin(), order.end(), "Loran's Escape");
            if (ia == order.end() || ie == order.end()) { continue; }
            ++both;
            (ie < ia ? escape_first : act_first) += 1;
        }
        CHECK(both >= 1);
        CHECK(escape_first >= 1);
        if (arm_order < 0) { CHECK(act_first == 0); }   // the USER's order: never the Act first
        else { CHECK(act_first >= 1); }                 // step 7's searched order: both offered
    }
}

TEST_CASE("rfx step 11: Mind Stone's sac-draw -- a dig source in main 1, none in main 2 (autonomous); =0 keeps both")
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.uses_second_main = true;
    PutRfx(s, "Mountain", 4301);
    PutRfx(s, "Mountain", 4302);
    PutRfx(s, "Mind Stone", 4303);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 4310 + i; s.players[0].library.push_back(m); }
    {
        const StuffyArm arm(-1);
        s.phase = Phase::PreCombatMain;
        CHECK(StuffyP().HasAnyDigSource(s));
        s.phase = Phase::PostCombatMain;
        CHECK_FALSE(StuffyP().HasAnyDigSource(s));
    }
    {
        const StuffyArm arm(0);
        s.phase = Phase::PostCombatMain;
        CHECK(StuffyP().HasAnyDigSource(s));
    }
}

// ---- Step 9f: the BEST order of simultaneous triggers; the Shaman pull asked once per chain ----------------------
// USER 2026-11-18 ~07:30, item 2: "The simultaneous triggers using one order is fine, except we need to make sure that
// it is the best order when the order matters." Item 8: "I'm not sure what prompts for pull, but once per loop might
// make sense." Design 4.7 / section 14 step 9f; dmgrx::OrderSimultaneousTriggers, dmgrx::PullChainScope.

namespace
{
// Every pin sequence a damage event can take, depth first (the fan's own probe-and-clone, by hand): the lowest
// opponent life any line reaches. `canonical_order` keeps every ORDER ordinal at its front (the canonical order)
// while every target choice is still enumerated.
int BestOppLife9f(const GameState& base, const std::function<void(GameState&)>& fire, bool canonical_order,
                  int* lines = nullptr, int* order_choices = nullptr)
{
    int best = 1 << 20;
    std::function<void(const std::vector<int>&)> rec = [&](const std::vector<int>& pins) {
        GameState s = base;
        std::vector<std::vector<int>> seen;
        {
            dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { seen.push_back(legal); };
            dmgrx::TargetProbeScope probing(probe, pins, 0);
            dmgrx::PinScope scope(pins);
            fire(s);
        }
        if (seen.size() <= pins.size())
        {
            best = std::min(best, s.players[1].life);
            if (lines) { ++*lines; }
            return;
        }
        const std::vector<int>& nx = seen[pins.size()];
        const bool order = dmgrx::IsOrderCode(nx.front());
        if (order && order_choices) { ++*order_choices; }
        for (int o : nx)
        {
            if (canonical_order && order && o != nx.front()) { continue; }
            std::vector<int> p = pins;
            p.push_back(o);
            rec(p);
        }
    };
    rec({});
    return best;
}

// The contrived ORDER-MATTERS board: two Spiteful Slivers (#2903, #2904 -- every Sliver reflects TWICE while both
// live) and two Boros Reckoners, B (#2902, first on the battlefield) and A (#2901). One event deals B 3 (lethal) and
// A 1 (A survives). B's trigger (3) is canonically first. Best line: A's 1 into a Sliver first (it survives: 2 to the
// face), THEN B's 3 into a Sliver (lethal, still x2 by LKI: 6) = 8. B first can reach only 7: its lethal 3 kills an
// amplifier, so A's 1 is reflected once.
GameState OrderMattersBoard()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    PutRfx(s, "Boros Reckoner", 2902).entered_this_turn = true;
    PutRfx(s, "Boros Reckoner", 2901).entered_this_turn = true;
    PutRfx(s, "Spiteful Sliver", 2903).entered_this_turn = true;
    PutRfx(s, "Spiteful Sliver", 2904).entered_this_turn = true;
    return s;
}
void FireOrderMattersEvent(GameState& s)
{
    dmgrx::Batch b;
    b.src.push_back(dmgrx::SourceRef{ DefRfx("Chain Reaction").card, 0, false });
    b.hits.push_back({ 0, { false, 2902 }, 3, false, false });
    b.hits.push_back({ 0, { false, 2901 }, 1, false, false });
    dmgrx::DealDamageBatch(s, b);
}
// Chain Reaction X = 2 on a Guilty-Conscience-enchanted Boros Reckoner (#2911) and a Screaming Nemesis (#2913): both
// survive with 2 marked, and both "any (other) target" triggers can hit the other creature -- a REAL line where the
// order is not provably inert (the GC breaks every F2 fold), so it is searched.
GameState ChainOnReckonerAndNemesis()
{
    GameState s = ArmedState();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 4; ++i) { PutRfx(s, "Mountain", 2920 + i); }
    PutRfx(s, "Boros Reckoner", 2911).entered_this_turn = true;
    AttachGc(s, 2912, 2911);
    PutRfx(s, "Screaming Nemesis", 2913).entered_this_turn = true;
    Card chain = DefRfx("Chain Reaction").card;
    chain.m_number = 2930;
    s.players[0].hand.push_back(chain);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 2940 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("rfx step 9f: order codes -- encoding, disjoint from every other pin code")
{
    CHECK(dmgrx::IsOrderCode(dmgrx::OrderCode(0)));
    CHECK(dmgrx::IsOrderCode(dmgrx::OrderCode((1u << 24) - 1)));
    CHECK(dmgrx::OrderDecode(dmgrx::OrderCode(7)) == 7);
    CHECK_FALSE(dmgrx::IsOrderCode(dmgrx::kCombatPinMark));
    CHECK_FALSE(dmgrx::IsOrderCode(dmgrx::AttackHoldCode((1 << 27) - 1)));
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::OrderCode(0)));
    CHECK_FALSE(dmgrx::IsOrderCode(dmgrx::PullCode((1 << 28) - 1)));
    CHECK_FALSE(dmgrx::IsOrderCode(dmgrx::PlayerId(1)));
}

TEST_CASE("rfx step 9f: where the order CAN matter it is a searched choice, and the searched order is the BEST one")
{
    const GameState s = OrderMattersBoard();
    int lines = 0, order_choices = 0;
    const int searched = BestOppLife9f(s, FireOrderMattersEvent, false, &lines, &order_choices);
    const int canonical = BestOppLife9f(s, FireOrderMattersEvent, true);
    CHECK(order_choices >= 1);
    CHECK(searched == 20 - 8);     // A's 1 first (x2, the Sliver lives), then B's 3 (x2 by LKI)
    CHECK(canonical == 20 - 7);    // the canonical order (B first) cannot reach it
    // The pinned order is honoured: A's trigger (raised index 1) first, then both into Sliver #2903.
    GameState t = s;
    const std::vector<int> pins{ dmgrx::OrderCode(1), 2903, 2903 };
    {
        dmgrx::PinScope scope(pins);
        FireOrderMattersEvent(t);
    }
    CHECK(t.players[1].life == 20 - 8);
    // No pin: the front -- the canonical order, and the face (the legacy outcome).
    GameState u = s;
    FireOrderMattersEvent(u);
    CHECK(u.players[1].life == 20 - 4);
}

TEST_CASE("rfx step 9f: the sound folds -- no order choice where the order provably cannot matter")
{
    auto order_ordinals = [](GameState s, const std::function<void(GameState&)>& fire) {
        int n = 0;
        const std::vector<int> pins;
        dmgrx::TargetProbe probe = [&](const std::vector<int>& legal) { if (dmgrx::IsOrderCode(legal.front())) { ++n; } };
        dmgrx::TargetProbeScope probing(probe, pins, 0);
        dmgrx::PinScope scope(pins);
        fire(s);
        return n;
    };
    {   // O1: two Spiteful Slivers under the Act -- every trigger is a players-only "target player" (F1: the face)
        GameState s = ArmedState();
        PutRfx(s, "Spiteful Sliver", 2951);
        PutRfx(s, "Spiteful Sliver", 2952);
        PutRfx(s, "Mogg Maniac", 2953);
        CHECK(order_ordinals(s, [](GameState& g) { PerformDamageAllCreatures(g, 0, DefRfx("Blasphemous Act"), 13); }) == 0);
        GameState g = s;
        PerformDamageAllCreatures(g, 0, DefRfx("Blasphemous Act"), 13);
        CHECK(g.players[1].life <= 0);   // 13 x 2 per Sliver + the Maniac's 13
    }
    {   // O3: the Act on two Reckoners beside a GC'd Doll that chose the opponent -- either trigger can start the
        // proven loop, so the canonical order already reaches the kill
        GameState s = ArmedState();
        PutRfx(s, "Boros Reckoner", 2961);
        PutRfx(s, "Screaming Nemesis", 2962);
        PutRfx(s, "Stuffy Doll", 2963).chosen_player = 1;
        AttachGc(s, 2964, 2963);
        CHECK(order_ordinals(s, [](GameState& g) { PerformDamageAllCreatures(g, 0, DefRfx("Blasphemous Act"), 13); }) == 0);
    }
    {   // O3: the Doll's own ping with a GC (its reflection + the GC trigger: the loop itself)
        GameState s = ArmedState();
        PutRfx(s, "Stuffy Doll", 2971).chosen_player = 1;
        AttachGc(s, 2972, 2971);
        CHECK(order_ordinals(s, [](GameState& g) { ApplyPermAbility(g, 0, 2971, PermAbilityMode::SelfPing); }) == 0);
        GameState g = s;
        ApplyPermAbility(g, 0, 2971, PermAbilityMode::SelfPing);
        CHECK(g.players[1].life == 0);
    }
    {   // O2: two GC'd Mogg Maniacs attack -- two FIXED chains on different creatures (no choice anywhere)
        GameState s = ArmedState();
        PutRfx(s, "Mogg Maniac", 2981);
        AttachGc(s, 2982, 2981);
        PutRfx(s, "Mogg Maniac", 2983);
        AttachGc(s, 2984, 2983);
        CHECK(order_ordinals(s, [](GameState& g) { dmgrx::CombatDamageDealt(g, { 2981, 2983 }, { 1, 1 }); }) == 0);
    }
}

TEST_CASE("rfx step 9f: the search BRANCHES the order on a real line (Chain Reaction X=2, GC'd Reckoner + Nemesis), "
          "and every branch replays identically in the executor")
{
    const GameState initial = ChainOnReckonerAndNemesis();
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    std::set<int> first_order;
    int checked = 0;
    for (const auto& p : plans)
    {
        const bool casts_chain = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.card_name.str() == "Chain Reaction"; });
        if (!casts_chain) { continue; }
        REQUIRE_FALSE(p.reflect_targets.empty());
        const int first = p.reflect_targets.front();
        if (dmgrx::IsOrderCode(first)) { first_order.insert(first); }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        CHECK(exec.players[1].life == roll.players[1].life);
        CHECK((Find(exec, 2911) != nullptr) == (Find(roll, 2911) != nullptr));
        CHECK((Find(exec, 2913) != nullptr) == (Find(roll, 2913) != nullptr));
        ++checked;
    }
    // Both orders are branched (the Reckoner's trigger first = raised index 0, the Nemesis's = 1); none is picked.
    CHECK(first_order == std::set<int>{ dmgrx::OrderCode(0), dmgrx::OrderCode(1) });
    CHECK(checked >= 2);
}

TEST_CASE("rfx step 9f: human play is asked the order through the dig chooser '(reflection order)'; -1 = the AI's order")
{
    const GameState s = OrderMattersBoard();
    int asked = 0;
    std::vector<std::string> names;
    DigChooser chooser = [&](const GameState&, int, const std::string& source, const std::vector<Card>& examined,
                             const std::vector<int>& legal, int dflt) -> int
    {
        ++asked;
        CHECK(source.find("(reflection order)") != std::string::npos);
        CHECK(legal.size() == examined.size());
        CHECK(dflt == 0);   // the canonical next (nothing pinned)
        names.clear();
        for (const Card& c : examined) { names.push_back(c.m_name.str()); }
        return 1;           // A's trigger (the second tile) resolves first
    };
    DigChooser* saved = g_play_dig_chooser;
    g_play_dig_chooser = &chooser;
    GameState t = s;
    FireOrderMattersEvent(t);
    g_play_dig_chooser = saved;
    CHECK(asked == 1);      // two classes: one answer places both
    CHECK(names == std::vector<std::string>{ "Boros Reckoner", "Boros Reckoner" });
    CHECK(t.players[1].life == 20 - 4);   // targets unpinned: both at the face, in the human's order
}

TEST_CASE("rfx step 9f: the Shaman pull is asked ONCE per damage chain (a Doll + GC loop); 'ask again' re-asks")
{
    auto run = [](bool ask_again, int& asked) {
        GameState s = ShamanBoard(20, 2, 2);
        AttachGc(s, 2050, 2010);
        asked = 0;
        TargetChooser chooser = [&](const GameState&, const CardDefinition& def, int, int, int,
                                    const std::vector<ChosenTarget>& dflt) -> std::vector<ChosenTarget>
        {
            if (dmgrx::t_viewer_pull == nullptr) { return dflt; }
            CHECK(def.params.redirect_pull_cost.has_value());
            ++asked;
            if (ask_again) { return { ChosenTarget{ dmgrx::kPullAskAgainKind, -1, 0 } }; }
            return {};   // decline: for the rest of this chain
        };
        TargetChooser* saved = g_play_target_chooser;
        g_play_target_chooser = &chooser;
        ApplyPermAbility(s, 0, 2010, PermAbilityMode::SelfPing);
        g_play_target_chooser = saved;
        CHECK(s.players[1].life == 0);       // no pull: the loop runs to the kill
        CHECK(UntappedLands(s) == 4);        // and no mana was spent
        return s;
    };
    int once = 0, again = 0;
    run(false, once);
    run(true, again);
    CHECK(once == 1);        // the ping's event asks; every Guilty Conscience event after it is the same chain
    CHECK(again == 20);      // "ask again": the ping + one per Guilty Conscience hit on the Doll (19: the 20th
                             // reflection kills before its GC trigger resolves)
    {   // a NEW chain asks again: two separate top-level events, each asked once
        GameState s = ShamanBoard(20, 2, 2);   // no GC: each ping is one short chain (ping -> reflection)
        int asked = 0;
        TargetChooser chooser = [&](const GameState&, const CardDefinition&, int, int, int,
                                    const std::vector<ChosenTarget>&) -> std::vector<ChosenTarget>
        { if (dmgrx::t_viewer_pull != nullptr) { ++asked; } return {}; };
        TargetChooser* saved = g_play_target_chooser;
        g_play_target_chooser = &chooser;
        ApplyPermAbility(s, 0, 2010, PermAbilityMode::SelfPing);
        s.battlefield[1].tapped = false;   // untap the Doll by hand for a second, separate event
        ApplyPermAbility(s, 0, 2010, PermAbilityMode::SelfPing);
        g_play_target_chooser = saved;
        CHECK(asked == 2);
        CHECK(s.players[1].life == 18);
    }
}


std::uint64_t RfxCycleStateKey(const GameState& state);   // TurnSolver.cpp (dmgrx::CycleFold's configuration key)

TEST_CASE("rfx runaway fix: the zero-progress CYCLE FOLD -- an indestructible Nemesis aimed at a Nomads en-Kor whose "
          "shield returns the point is a cycle; a pinned cycle is reported, a face pick is not")
{
    // Generic provider: every rider window admitted (the MTG_UNPRUNE=redirectwindow shape). The Nemesis is the one
    // sink reflector, so each Nomads' shield list is the F4 singleton {all onto the Nemesis}: no ordinal. The
    // Nemesis's "any other target" list is {opponent, Nomads A, Nomads B} (our face: F1).
    auto run = [](const std::vector<int>& pins, std::size_t& calls) {
        GameState s = ArmedState();
        s.players[1].life = 20;
        PutRfx(s, "Screaming Nemesis", 3301).temp_indestructible = true;
        PutRfx(s, "Nomads en-Kor", 3302);
        PutRfx(s, "Nomads en-Kor", 3303);
        std::size_t seen_calls = 0;
        dmgrx::TargetProbe probe = [&](const std::vector<int>&) { ++seen_calls; };
        dmgrx::CycleFold cyc;
        cyc.state = &s;
        cyc.state_key = &RfxCycleStateKey;
        {
            dmgrx::PinScope pin_scope(pins);
            dmgrx::TargetProbeScope probing(probe, pins, 0);
            const dmgrx::CycleFoldScope cyc_scope(&cyc);
            dmgrx::DealDamageBatch(s, ReflectionBatch(s, 3301, 1));
        }
        calls = seen_calls;
        CHECK(cyc.calls == seen_calls);   // the fold's ordinal is the fan's
        return std::make_pair(cyc.repeat_at, s.players[1].life);
    };
    const std::size_t none = static_cast<std::size_t>(-1);
    std::size_t calls = 0;
    {
        // Nomads A, then Nomads B: back to the first choice's configuration at choice 1 (the Nemesis's marked damage
        // differs and is inert -- it is indestructible). Then the face: 1 to the opponent.
        const auto [rep, life] = run({ 3302, 3303, dmgrx::PlayerId(1) }, calls);
        CHECK(rep == 1);
        CHECK(life == 19);
    }
    {
        const auto [rep, life] = run({ dmgrx::PlayerId(1) }, calls);   // straight to the face: no cycle
        CHECK(rep == none);
        CHECK(life == 19);
        CHECK(calls == 1);
    }
}

// ---- ESCAPE-SCRY ARMS (2026-11-19): Loran's Escape as a bare scry 1 -- arm P (prune, LOSSY, DEFAULT OFF) and arm W
// (move-ordered last, ORDER only, DEFAULT OFF). USER 11-17 ~21:35: "I would prune Loran's Escape even when we have no
// guilty conscience to one creature or perhaps even not castable. It is essentially a Scry 1." USER 11-19 ~06:20: "the
// purpose of that card in the deck is primarily for indestructible and the combo, not for incidental scry 1."
namespace
{
// Pin the escape-scry slots (and optionally the 9b unprune lever) for one test; -1 = the env default, restored on exit.
struct EscArm
{
    EscArm(int prune, int last, int unprune = -1)
    {
        heurarm::t_arm[heurarm::STUFFY_ESCAPE_SCRY_PRUNE] = static_cast<std::int8_t>(prune);
        heurarm::t_arm[heurarm::STUFFY_ESCAPE_SCRY_LAST]  = static_cast<std::int8_t>(last);
        heurarm::t_arm[heurarm::STUFFY_UNPRUNE_9B]        = static_cast<std::int8_t>(unprune);
    }
    ~EscArm()
    {
        heurarm::t_arm[heurarm::STUFFY_ESCAPE_SCRY_PRUNE] = -1;
        heurarm::t_arm[heurarm::STUFFY_ESCAPE_SCRY_LAST]  = -1;
        heurarm::t_arm[heurarm::STUFFY_UNPRUNE_9B]        = -1;
    }
};
Action EscapeAt(int target, const std::string& hand_name = std::string())
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.def = &DefRfx("Loran's Escape");
    a.card_name = a.def->card.m_name;
    a.enchant_target = target;
    a.trick_hand_target = hand_name;
    return a;
}
// The seed-5 gi-4 T1 shape: our Plains, the opponent's Orchard Spirit (spawned on the Orchard's play), no creature of
// ours, Loran's Escape in hand.
GameState EscapeSpiritBoard()
{
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 4001);
    TokenRfx(s, 4002, 1, 1, 1, "Spirit");
    Card e = DefRfx("Loran's Escape").card; e.m_number = 4010; s.players[0].hand.push_back(e);
    for (int i = 0; i < 10; ++i) { Card m = DefRfx("Mountain").card; m.m_number = 4020 + i; s.players[0].library.push_back(m); }
    return s;
}
bool AnyEscapePlan(const GameState& s)
{
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true)) { if (LoranTargetOf(p) != 0) { return true; } }
    return false;
}
}   // namespace

TEST_CASE("escape-scry arm P: the seed-5 shape (only an opponent Spirit to target) -- no Escape under the arm; base keeps it")
{
    const bool open = DecisionUnpruned(UnprunedGate::EscapeTarget);
    {
        const EscArm arm(0, 0);
        CHECK(AnyEscapePlan(EscapeSpiritBoard()));
    }
    {
        const EscArm arm(1, 0);
        CHECK(AnyEscapePlan(EscapeSpiritBoard()) == open);
    }
    {
        const EscArm arm(1, 0, 1);   // MTG_STUFFY_UNPRUNE_9B lifts arm P with the step-9b prunes
        CHECK(AnyEscapePlan(EscapeSpiritBoard()));
    }
}

TEST_CASE("escape-scry arm P: the predicate -- useful only on our non-indestructible creature with damage this turn")
{
    if (DecisionUnpruned(UnprunedGate::EscapeTarget)) { return; }   // the arm is lifted wholesale (case above)
    const EscArm arm(1, 0);
    const StuffyDollProvider& P = StuffyP();
    GameState s = HostBoard();
    s.m_provider = &StuffyP();
    s.deck_has_spell_target_watch = false;
    PutRfx(s, "Plains", 4101);
    for (int i = 0; i < 6; ++i) { PutRfx(s, "Mountain", 4102 + i); }   // 7 mana
    PutRfx(s, "Boros Reckoner", 4110);
    PutRfx(s, "Stuffy Doll", 4111).chosen_player = 1;
    TokenRfx(s, 4112, 1, 1, 1, "Spirit");
    Card e = DefRfx("Loran's Escape").card; e.m_number = 4090; s.players[0].hand.push_back(e);
    // No GC, no sweeper: every target is a bare scry -- refused, in either main.
    CHECK_FALSE(P.CollectedActionAllowed(s, EscapeAt(4110), true));
    CHECK_FALSE(P.CollectedActionAllowed(s, EscapeAt(4110), false));
    CHECK_FALSE(P.CollectedActionAllowed(s, EscapeAt(4111), true));   // the Doll (printed indestructible)
    CHECK_FALSE(P.CollectedActionAllowed(s, EscapeAt(4112), true));   // the opponent's Spirit
    // A non-Escape action is untouched by arm P (post-combat: the main split has nothing to say about it).
    Action other = EscapeAt(4110);
    other.def = &DefRfx("Boros Reckoner");
    other.card_name = other.def->card.m_name;
    CHECK(P.CollectedActionAllowed(s, other, false));
    // Blasphemous Act castable alongside (3 creatures: {5}{R} + the Escape's {W} = 7): the Reckoner is useful.
    GameState a = s;
    Card act = DefRfx("Blasphemous Act").card; act.m_number = 4091; a.players[0].hand.push_back(act);
    CHECK(P.CollectedActionAllowed(a, EscapeAt(4110), true));
    CHECK_FALSE(P.CollectedActionAllowed(a, EscapeAt(4111), true));   // still nothing to gain on the Doll
    CHECK_FALSE(P.CollectedActionAllowed(a, EscapeAt(4112), true));   // nor on theirs
    // ...but not with one mana short: the Act and the Escape do not both fit.
    GameState a6 = a;
    for (Permanent& q : a6.battlefield) { if (q.card.m_number == 4107) { q.tapped = true; } }
    CHECK_FALSE(P.CollectedActionAllowed(a6, EscapeAt(4110), true));
    // An Escaped (already indestructible) Reckoner gains nothing even with the Act in hand.
    GameState ai = a;
    for (Permanent& q : ai.battlefield) { if (q.card.m_number == 4110) { q.temp_indestructible = true; } }
    CHECK_FALSE(P.CollectedActionAllowed(ai, EscapeAt(4110), true));
    // Guilty Conscience on the Reckoner: useful; GC on the Doll alone is no source for the Reckoner.
    GameState g = s;
    AttachGc(g, 4092, 4110);
    CHECK(P.CollectedActionAllowed(g, EscapeAt(4110), true));
    GameState gd = s;
    AttachGc(gd, 4093, 4111);
    CHECK_FALSE(P.CollectedActionAllowed(gd, EscapeAt(4110), true));
    // A Guilty Conscience in hand, castable alongside: useful.
    GameState gh = s;
    Card gc = DefRfx("Guilty Conscience").card; gc.m_number = 4094; gh.players[0].hand.push_back(gc);
    CHECK(P.CollectedActionAllowed(gh, EscapeAt(4110), true));
    // A same-plan HAND target (Mogg Maniac {1}{R}) with the Act: 1 + 2 + (9 - 4 creatures = 5) = 8 > 7 -> refused;
    // one more land -> kept.
    GameState h = a;
    Card mm = DefRfx("Mogg Maniac").card; mm.m_number = 4095; h.players[0].hand.push_back(mm);
    CHECK_FALSE(P.CollectedActionAllowed(h, EscapeAt(4095, "Mogg Maniac"), true));
    PutRfx(h, "Mountain", 4108);
    CHECK(P.CollectedActionAllowed(h, EscapeAt(4095, "Mogg Maniac"), true));
    // Arm OFF: nothing is refused (the main split refuses only sweepers, in main 1).
    const EscArm off(0, 0);
    CHECK(P.CollectedActionAllowed(s, EscapeAt(4112), true));
    CHECK(P.CollectedActionAllowed(s, EscapeAt(4110), true));
}

TEST_CASE("escape-scry arm W: a scry-only Escape plan is move-ordered LAST; nothing is removed")
{
    if (DecisionUnpruned(UnprunedGate::EscapeTarget)) { return; }
    GameState s = EscapeSpiritBoard();
    PutRfx(s, "Plains", 4003);
    // A second, non-Escape option (a hand creature would trip the step-9b target prune's hand rule).
    Card r = DefRfx("Guilty Conscience").card; r.m_number = 4011; s.players[0].hand.push_back(r);
    auto census = [&](int& esc, int& esc_back, int& other, int& other_back) {
        esc = esc_back = other = other_back = 0;
        for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const bool e = LoranTargetOf(p) != 0;
            (e ? esc : other) += 1;
            if (p.move_tier == -1) { (e ? esc_back : other_back) += 1; }
            CHECK(p.move_tier != 1);
        }
    };
    int e0, eb0, o0, ob0, e1, eb1, o1, ob1;
    { const EscArm arm(0, 0); census(e0, eb0, o0, ob0); }
    { const EscArm arm(0, 1); census(e1, eb1, o1, ob1); }
    CHECK(e0 >= 1);
    CHECK(e1 == e0);          // the same plans, every scry line still on the menu
    CHECK(o1 == o0);
    CHECK(eb0 == 0);          // arm off: no tier
    CHECK(ob0 == 0);
    CHECK(eb1 == e1);         // arm on: every scry-only Escape plan is at the back
    CHECK(ob1 == 0);          // and nothing else is
    // The hook itself: a selection holding the scry-only cast is at the back; an empty selection is not.
    const EscArm arm(0, 1);
    const StuffyDollProvider& P = StuffyP();
    std::vector<Action> cands{ EscapeAt(4002) };
    CHECK(P.PlanMoveOrderBack(s, cands, { 0 }, false));
    CHECK_FALSE(P.PlanMoveOrderBack(s, cands, {}, false));
}

// ---- Forbidden Orchard tapped BEFORE Blasphemous Act (TurnSolver::IsOrchardPreCastTap) ----------------------
// Stuffy smoke d5 s1001 gi6 T3: Orchard + Mountain + Sacred Foundry, two creatures of ours and three of the
// opponent's. The Act reads {3}{R} off five creatures -- one mana short. Tapping the Orchard FIRST (its Spirit is
// the sixth creature, the mana floats) and then casting the Act for {2}{R} is legal; a Spirit made while paying is
// too late (CR 601.2f locks the total cost before the mana abilities of 601.2g). The search must price that line
// as payable, and both plan appliers must apply the tap before the cast.
namespace
{
GameState OrchardActBoard()
{
    EnsureCardsRfx();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 1501);
    PutRfx(s, "Mountain", 1502);
    PutRfx(s, "Sacred Foundry", 1503);
    TokenRfx(s, 1504, 0, 1, 1, "Goblin").entered_this_turn = true;   // summoning-sick: no attack line
    TokenRfx(s, 1505, 0, 1, 1, "Goblin").entered_this_turn = true;
    TokenRfx(s, 1506, 1, 3, 3, "Beast");
    TokenRfx(s, 1507, 1, 1, 1, "Spirit");
    TokenRfx(s, 1508, 1, 1, 1, "Spirit");
    Card act = DefRfx("Blasphemous Act").card;
    act.m_number = 1520;
    s.players[0].hand.push_back(act);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1530 + i; s.players[0].library.push_back(m); }
    return s;
}
bool CastsAct(const TurnSolver::Plan& p)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Blasphemous Act"; });
}
bool TapsOrchard(const TurnSolver::Plan& p)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
        { return a.kind == Action::Kind::BankManaTap && a.card_name.str() == "Forbidden Orchard"; });
}
int CreatureCount(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsCreature()) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("Forbidden Orchard: tap it, then Blasphemous Act for {2}{R} -- offered, paid, lockstep")
{
    const GameState initial = OrchardActBoard();
    REQUIRE(EffectiveSpellCost(DefRfx("Blasphemous Act"), initial).generic == 3);   // five creatures: {3}{R}
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int checked = 0;
    for (const auto& p : plans)
    {
        if (!CastsAct(p) || !TapsOrchard(p)) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        for (const GameState* g : { &roll, &exec })
        {
            CHECK(GyCount(*g, 0, "Blasphemous Act") == 1);   // it was cast, for {2}{R}
            CHECK(CreatureCount(*g) == 0);                    // and swept all six creatures, the new Spirit too
            for (const Permanent& q : g->battlefield)
            { if (q.card.IsLand()) { CHECK(q.tapped); } }
        }
        ++checked;
    }
    CHECK(checked >= 1);   // the line is enumerated (the Orchard's Spirit credited to the Act's cost)
}

TEST_CASE("Forbidden Orchard: IsOrchardPreCastTap names an Orchard BankManaTap only")
{
    Action orchard;
    orchard.kind = Action::Kind::BankManaTap;
    orchard.card_name = "Forbidden Orchard";
    CHECK(TurnSolver::IsOrchardPreCastTap(orchard));
    Action mountain = orchard;
    mountain.card_name = "Mountain";
    CHECK_FALSE(TurnSolver::IsOrchardPreCastTap(mountain));
    Action cast = orchard;
    cast.kind = Action::Kind::CastFromHand;
    CHECK_FALSE(TurnSolver::IsOrchardPreCastTap(cast));
}


namespace
{
Action OrchardTapRfx(int id, char face)
{
    Action a;
    a.kind = Action::Kind::BankManaTap;
    a.card_name = "Forbidden Orchard";
    a.sac_source_id = id;
    a.chosen_float_color = std::string(1, face);
    return a;
}
Action HandCastRfx(const GameState& s, const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.def = &DefRfx(name);
    a.card_name = a.def->card.m_name;
    a.hand_index = 0;
    a.cost = EffectiveSpellCost(*a.def, s);
    a.is_noncreature = !a.def->card.IsCreature();
    return a;
}
bool CastsRfx(const TurnSolver::Plan& p, const char* name)
{
    return std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
        { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == name; });
}
GameState OrchardChainPrefixBoardRfx()
{
    GameState s = ArmedState();
    s.m_provider = &StuffyP();
    s.phase = Phase::PreCombatMain;
    s.uses_second_main = true;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 1601);
    PutRfx(s, "Forbidden Orchard", 1602);
    PutRfx(s, "Mountain", 1603);
    PutRfx(s, "Mountain", 1604);
    PutRfx(s, "Mogg Maniac", 1605);
    PutRfx(s, "Mogg Maniac", 1606);
    for (int i = 0; i < 6; ++i) { TokenRfx(s, 1610 + i, 1, 1, 1, "Spirit"); }
    HandRfx(s, "Chain Reaction", 1620);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Mountain").card; m.m_number = 1630 + i; s.players[0].library.push_back(m); }
    return s;
}
}   // namespace

TEST_CASE("Forbidden Orchard: pinned colours must pay Mogg before a d0 plan replaces best")
{
    GameState s = ArmedState();
    s.m_provider = &StuffyP();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 1701);
    PutRfx(s, "Forbidden Orchard", 1702);
    HandRfx(s, "Mogg Maniac", 1703);
    const Action mogg = HandCastRfx(s, "Mogg Maniac");
    std::vector<Action> acts{ mogg, OrchardTapRfx(1701, 'W'), OrchardTapRfx(1702, 'W') };
    const std::vector<int> order{ 0, 1, 2 };
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, acts, order));
    acts[2].chosen_float_color = "R";
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, order));
    acts[1].chosen_float_color = "R";
    CHECK(TurnSolver::OrderPaysSequentially(s, acts, order));
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Mogg Maniac"));
    GameState applied = s;
    TurnSolver::ApplyPlan(applied, p, true);
    CHECK(applied.players[0].hand.empty());
    CHECK(std::any_of(applied.battlefield.begin(), applied.battlefield.end(), [](const Permanent& q)
        { return q.controller_index == 0 && q.card.m_name.str() == "Mogg Maniac"; }));
}

TEST_CASE("Forbidden Orchard: selected Spirits enable Chain's main-1 lethal exception; unselected taps do not")
{
    const StuffyArm arm(1, 1);
    const GameState s = OrchardChainPrefixBoardRfx();
    const Action chain = HandCastRfx(s, "Chain Reaction");
    const std::vector<Action> acts{ chain, OrchardTapRfx(1601, 'R'), OrchardTapRfx(1602, 'R') };
    const std::vector<int> none{ 0 }, one{ 0, 1 }, both{ 0, 1, 2 };
    REQUIRE(StuffyP().CollectedActionAllowed(s, chain, true));   // collection keeps the possible line
    CHECK_FALSE(StuffyP().SelectedPrefixActionsAllowed(s, acts, none, true));
    CHECK(StuffyP().ExtraLethalDamage(s, { chain.def }) == 16);   // 8 creatures, two reflectors
    GameState p1 = s;
    REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(p1, acts, &one));
    CHECK_FALSE(StuffyP().SelectedPrefixActionsAllowed(p1, acts, one, true));
    GameState p2 = s;
    REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(p2, acts, &both));
    CHECK(StuffyP().SelectedPrefixActionsAllowed(p2, acts, both, true));
    CHECK(StuffyP().ExtraLethalDamage(p2, { chain.def }) == 20);  // 10 creatures; actual selected prefix
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!CastsRfx(p, "Chain Reaction")) { continue; }
        CHECK(std::count_if(p.actions.begin(), p.actions.end(), TurnSolver::IsOrchardPreCastTap) == 2);
    }
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Chain Reaction"));
    CHECK(p.wins_this_turn);
    CHECK(std::count_if(p.actions.begin(), p.actions.end(), TurnSolver::IsOrchardPreCastTap) == 2);
    GameState applied = s;
    TurnSolver::ApplyPlan(applied, p, true);
    CHECK(applied.players[1].life <= 0);
}


namespace
{
struct StuffyOrchardEvalArm
{
    std::int8_t saved = heurarm::t_arm[heurarm::STUFFY_ORCHARD_HOLD_EVAL];
    StuffyOrchardEvalArm() { heurarm::t_arm[heurarm::STUFFY_ORCHARD_HOLD_EVAL] = 1; }
    ~StuffyOrchardEvalArm() { heurarm::t_arm[heurarm::STUFFY_ORCHARD_HOLD_EVAL] = saved; }
};
GameState StuffyOrchardGreedyBoard()
{
    GameState s = ArmedState();
    s.m_provider = &StuffyP();
    s.phase = Phase::PreCombatMain;
    s.uses_second_main = true;
    s.deck_has_spell_target_watch = false;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 18001);
    PutRfx(s, "Plains", 18002);
    PutRfx(s, "Mountain", 18003);
    PutRfx(s, "Mountain", 18004);
    for (int i = 0; i < 8; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 18100 + i; s.players[0].library.push_back(c); }
    return s;
}
}

extern bool TurnSolverInGreedySolve();
// MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY (default ON): the -1 hold eval prices the GREEDY's Orchard pre-tap; outside the
// greedy picker (the searched menu) the tap keeps the default value, so the search's move order is the one it had
// before the hold eval. Order only: the same plans are offered either way.
TEST_CASE("Orchard hold eval is greedy-only: the searched menu keeps the default tap value")
{
    const StuffyOrchardEvalArm hold;
    GameState s = StuffyOrchardGreedyBoard();
    const Permanent* orchard = nullptr;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 18001) { orchard = &p; } }
    REQUIRE(orchard != nullptr);
    REQUIRE_FALSE(TurnSolverInGreedySolve());
    CHECK(StuffyP().BankManaTapEval(s, *orchard, &DefRfx("Forbidden Orchard"), true) != -1);
    CHECK(StuffyP().BankManaTapEval(s, *orchard, &DefRfx("Forbidden Orchard"), true)
          == StuffyP().DeckProvider::BankManaTapEval(s, *orchard, &DefRfx("Forbidden Orchard"), true));
    // The lever off: the hold eval orders the searched menu too (the pre-session-6 behaviour).
    heurarm::t_arm[heurarm::ORCHARD_HOLD_EVAL_GREEDY_ONLY] = 0;
    CHECK(StuffyP().BankManaTapEval(s, *orchard, &DefRfx("Forbidden Orchard"), true) == -1);
    heurarm::t_arm[heurarm::ORCHARD_HOLD_EVAL_GREEDY_ONLY] = -1;
}

TEST_CASE("Stuffy Orchard greedy: deploy the zero-power combo engine before crossing combat")
{
    const StuffyOrchardEvalArm hold;
    GameState s = StuffyOrchardGreedyBoard();
    PutRfx(s, "Mountain", 18005);
    HandRfx(s, "Stuffy Doll", 18010);
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Stuffy Doll"));
    TurnSolver::ApplyPlan(s, p, true);
    CHECK(s.players[0].hand.empty());
    CHECK(FindByName(s, "Stuffy Doll") != nullptr);
}

TEST_CASE("Stuffy Orchard greedy: protect the Guilty Conscience reflector before actual combat")
{
    const StuffyOrchardEvalArm hold;
    GameState initial = StuffyOrchardGreedyBoard();
    initial.players[1].life = 17;
    PutRfx(initial, "Screaming Nemesis", 18006);
    AttachGc(initial, 18007, 18006);
    HandRfx(initial, "Loran's Escape", 18010);
    const auto p = TurnSolver::SolveUncached(initial, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Loran's Escape"));
    REQUIRE(LoranTargetOf(p) == 18006);
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, p, true);
    REQUIRE(Find(roll, 18006) != nullptr);
    CHECK(Find(roll, 18006)->HasKeyword(Keyword::Indestructible));
    RolloutSimulateCombat(roll);
    CHECK(roll.players[1].life <= 0);
    GameState actual = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    eng.TakeTurn(actual, true, ResolveStackRfx);
    actual.phase = Phase::Combat;
    GameEngine game(eng);
    MtgTestSeam::GeCombatPhase(game, actual);
    CHECK(actual.players[1].life <= 0);
    CHECK(actual.players[1].life == roll.players[1].life);
}

TEST_CASE("Stuffy Orchard greedy: retain the fourth main-2 mana when main-1 has no cast")
{
    const StuffyOrchardEvalArm hold;
    GameState s = StuffyOrchardGreedyBoard();
    s.players[1].life = 20;
    HandRfx(s, "Stuffy Doll", 18010); // five mana: not yet castable
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    TurnSolver::ApplyPlan(s, p, true);
    REQUIRE(Find(s, 18001) != nullptr);
    CHECK_FALSE(Find(s, 18001)->tapped);
    RolloutSimulateCombat(s);
    CHECK(AvailableManaPool(s).Total() == 4);
}


TEST_CASE("Stuffy Orchard reader fold: a sweeper or Loran's Escape keeps the tap, anything else drops it")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::STUFFY_ORCHARD_READER_FOLD] = 1;
    GameState s = ArmedState(); s.m_provider = &StuffyP(); s.phase = Phase::PostCombatMain;
    PutRfx(s, "Forbidden Orchard", 20301);
    const auto cast = [](const char* name)
    {
        Action a; a.kind = Action::Kind::CastFromHand; a.def = &DefRfx(name); a.card_name = a.def->card.m_name;
        return a;
    };
    const Action tap = OrchardTapRfx(20301, 'R');
    const std::vector<Action> cands{tap, cast("Mind Stone"), cast("Loran's Escape"), cast("Blasphemous Act")};
    CHECK(StuffyP().RestrictsSelectedPrefixActions());
    CHECK_FALSE(StuffyP().SelectedPrefixActionsAllowed(s, cands, {0}, false));
    CHECK_FALSE(StuffyP().SelectedPrefixActionsAllowed(s, cands, {0, 1}, false));
    CHECK(StuffyP().SelectedPrefixActionsAllowed(s, cands, {0, 2}, false));
    CHECK(StuffyP().SelectedPrefixActionsAllowed(s, cands, {0, 3}, false));
    CHECK_FALSE(StuffyP().CollectedOrchardTailAllowed(s, {cands[1]}, false));
    CHECK(StuffyP().CollectedOrchardTailAllowed(s, {cands[2]}, false));
    CHECK(StuffyP().CollectedOrchardTailAllowed(s, {cands[3]}, false));
    // Collection: an Escape in hand admits the tap in either main; nothing that reads the Spirit admits none.
    HandRfx(s, "Mind Stone", 20302);
    CHECK_FALSE(StuffyP().CollectedActionAllowed(s, tap, false));
    HandRfx(s, "Loran's Escape", 20303);
    CHECK(StuffyP().CollectedActionAllowed(s, tap, false));
    CHECK(StuffyP().CollectedActionAllowed(s, tap, true));
}

TEST_CASE("Orchard prefix admission: Escape can target the Spirit a real selected tap creates")
{
    GameState initial = ArmedState();
    initial.m_provider = &StuffyP();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 20001);
    HandRfx(initial, "Loran's Escape", 20002);
    for (int i = 0; i < 6; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 20100 + i; initial.players[0].library.push_back(c); }
    REQUIRE(initial.battlefield.size() == 1);
    REQUIRE_FALSE(initial.battlefield.front().card.IsCreature());
    REQUIRE_FALSE(initial.battlefield.front().card.HasType(CardType::Artifact));
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, false))
    {
        if (!CastsRfx(p, "Loran's Escape")) { continue; }
        const auto bank_count = std::count_if(p.actions.begin(), p.actions.end(), TurnSolver::IsOrchardPreCastTap);
        REQUIRE(bank_count == 1);
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, false);
        REQUIRE(GyCount(roll, 0, "Loran's Escape") == 1);
        const auto spirit = std::find_if(roll.battlefield.begin(), roll.battlefield.end(), [](const Permanent& q)
            { return q.controller_index == 1 && q.is_token && q.card.IsCreature(); });
        REQUIRE(spirit != roll.battlefield.end());
        CHECK(spirit->HasKeyword(Keyword::Indestructible));
        const int actual_spirit_id = spirit->card.m_number;
        GameState actual = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        eng.SetSearchPostCombat(true);
        MtgTestSeam::CommitPhasePlan(eng, p, false);
        eng.TakeTurn(actual, false, ResolveStackRfx);
        REQUIRE(GyCount(actual, 0, "Loran's Escape") == 1);
        const Permanent* committed_spirit = Find(actual, actual_spirit_id);
        REQUIRE(committed_spirit != nullptr);
        CHECK(committed_spirit->HasKeyword(Keyword::Indestructible));
        CHECK(actual.next_token_number == roll.next_token_number);
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Orchard prefix admission: a later Soulstoke put preserves the selected Orchard payment")
{
    GameState initial = ArmedState();
    const GenericProvider provider;
    initial.m_provider = &provider;
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 21001);
    PutRfx(initial, "Mountain", 21002);
    PutRfx(initial, "Plains", 21003);
    PutRfx(initial, "Forest", 21004);
    PutRfx(initial, "Incandescent Soulstoke", 21005);
    HandRfx(initial, "Avenger of Zendikar", 21010);
    HandRfx(initial, "Loran's Escape", 21011);
    HandRfx(initial, "Might of Old Krosa", 21012);
    for (int i = 0; i < 6; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 21100 + i; initial.players[0].library.push_back(c); }
    const int spirit_number = initial.next_token_number;
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, false))
    {
        if (!p.orchard_collection_prefix) { continue; }
        const bool spirit_trick = std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
            { return a.kind == Action::Kind::CastFromHand && a.card_name == "Loran's Escape"
                && a.enchant_target == spirit_number; });
        const bool put_trick = std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.kind == Action::Kind::CastFromHand && a.trick_put_target
                && a.trick_hand_target == "Avenger of Zendikar"; });
        const bool put = std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
            { return TurnSolver::IsPreTrickPut(p.actions, a); });
        if (!spirit_trick || !put_trick || !put) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, false);
        const Permanent* spirit = Find(roll, spirit_number);
        REQUIRE(spirit != nullptr);
        CHECK(spirit->controller_index == 1);
        CHECK(spirit->HasKeyword(Keyword::Indestructible));
        CHECK(GyCount(roll, 0, "Loran's Escape") == 1);
        CHECK(GyCount(roll, 0, "Might of Old Krosa") == 1);
        CHECK(Find(roll, 21010) != nullptr);
        GameState actual = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        eng.SetSearchPostCombat(true);
        MtgTestSeam::CommitPhasePlan(eng, p, false);
        eng.TakeTurn(actual, false, ResolveStackRfx);
        const Permanent* committed = Find(actual, spirit_number);
        REQUIRE(committed != nullptr);
        CHECK(committed->controller_index == 1);
        CHECK(committed->HasKeyword(Keyword::Indestructible));
        CHECK(GyCount(actual, 0, "Loran's Escape") == 1);
        CHECK(GyCount(actual, 0, "Might of Old Krosa") == 1);
        CHECK(Find(actual, 21010) != nullptr);
        CHECK(actual.next_token_number == roll.next_token_number);
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Orchard prefix admission: a required fetch remains before the bank and consumes its pin once")
{
    GameState initial = ArmedState();
    const GenericProvider provider;
    initial.m_provider = &provider;
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    initial.deck_has_land_search = true;
    PutRfx(initial, "Forbidden Orchard", 22001);
    PutRfx(initial, "Arid Mesa", 22002);
    HandRfx(initial, "Loran's Escape", 22010);
    HandRfx(initial, "Lightning Bolt", 22011);
    for (int i = 0; i < 6; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 22100 + i; initial.players[0].library.push_back(c); }
    const int spirit_number = initial.next_token_number;
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, false))
    {
        if (!p.orchard_collection_prefix || TurnSolver::CollectedOrchardPreludeMask(p) == 0) { continue; }
        if (!CastsRfx(p, "Loran's Escape") || !CastsRfx(p, "Lightning Bolt")) { continue; }
        const auto check = [&](const GameState& s)
        {
            CHECK(Find(s, 22002) == nullptr);
            CHECK(GyCount(s, 0, "Arid Mesa") == 1);
            CHECK(GyCount(s, 0, "Loran's Escape") == 1);
            CHECK(GyCount(s, 0, "Lightning Bolt") == 1);
            REQUIRE(Find(s, spirit_number) != nullptr);
            CHECK(Find(s, spirit_number)->controller_index == 1);
            CHECK(Find(s, spirit_number)->HasKeyword(Keyword::Indestructible));
            CHECK(s.players[0].life == initial.players[0].life - 1);
            CHECK(s.players[1].life == initial.players[1].life - 3);
        };
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, false);
        check(roll);
        GameState actual = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        eng.SetSearchPostCombat(true);
        MtgTestSeam::CommitPhasePlan(eng, p, false);
        eng.TakeTurn(actual, false, ResolveStackRfx);
        check(actual);
        CHECK(actual.next_token_number == roll.next_token_number);
        found = true;
        break;
    }
    CHECK(found);
}


namespace
{
// These mechanics fixtures deliberately exercise an already selected first-main
// cast. Keep that explicit escape arm independent of the shipped main-two policy.
struct HinataFirstMainMechanicsArm
{
    std::int8_t saved = heurarm::t_arm[heurarm::HINATA_ALL_MAIN2];
    HinataFirstMainMechanicsArm() { heurarm::t_arm[heurarm::HINATA_ALL_MAIN2] = 0; }
    ~HinataFirstMainMechanicsArm() { heurarm::t_arm[heurarm::HINATA_ALL_MAIN2] = saved; }
};
struct HinataOrchardJointArm
{
    const HinataFirstMainMechanicsArm first_main;
    std::int8_t saved = heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL];
    std::int8_t saved_prep = heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP];
    HinataOrchardJointArm()
    {
        // Exercise the legacy joint arm independently of automatic preparation.
        heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 0;
        heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL] = 1;
    }
    ~HinataOrchardJointArm()
    {
        heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL] = saved;
        heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = saved_prep;
    }
};
GameState HinataOrchardJointBoard()
{
    static const HinataProvider provider;
    GameState s = ArmedState();
    s.m_provider = &provider;
    s.phase = Phase::PreCombatMain;
    s.uses_second_main = true;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Reflecting Pool", 19001);
    PutRfx(s, "Forbidden Orchard", 19002);
    PutRfx(s, "Ornithopter of Paradise", 19003);
    PutRfx(s, "Reflecting Pool", 19004);
    PutRfx(s, "Hinata, Dawn-Crowned", 19005);
    PutRfx(s, "Forbidden Orchard", 19006);
    TokenRfx(s, 19010, 1, 3, 3, "Creature");
    TokenRfx(s, 19011, 1, 1, 1, "Spirit");
    TokenRfx(s, 19012, 1, 1, 1, "Spirit");
    for (int i = 0; i < 16; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 19100 + i; s.players[0].library.push_back(c); }
    return s;
}
int JointOrchardBanks(const TurnSolver::Plan& p)
{
    return static_cast<int>(std::count_if(p.actions.begin(), p.actions.end(), TurnSolver::IsOrchardPreCastTap));
}
}

// The Hinata twin of "Orchard hold eval is greedy-only" (MTG_ORCHARD_HOLD_EVAL_GREEDY_ONLY): Hinata s3003 d5 g70 played
// the identical game with 4x the units and 16x the searched subsets when the -1 also ordered the searched menu.
TEST_CASE("Hinata Orchard hold eval is greedy-only: the searched menu keeps the default tap value")
{
    const auto saved_joint = heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL];
    const auto saved_prep = heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP];
    heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL] = 0;
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 0;
    GameState s = HinataOrchardJointBoard();
    const Permanent* orchard = nullptr;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 19002) { orchard = &p; } }
    REQUIRE(orchard != nullptr);
    const auto& hp = static_cast<const HinataProvider&>(*s.m_provider);
    const CardDefinition& od = DefRfx("Forbidden Orchard");
    REQUIRE_FALSE(TurnSolverInGreedySolve());
    CHECK(hp.BankManaTapEval(s, *orchard, &od, true) != -1);
    CHECK(hp.BankManaTapEval(s, *orchard, &od, true) == hp.DeckProvider::BankManaTapEval(s, *orchard, &od, true));
    heurarm::t_arm[heurarm::ORCHARD_HOLD_EVAL_GREEDY_ONLY] = 0;
    CHECK(hp.BankManaTapEval(s, *orchard, &od, true) == -1);
    heurarm::t_arm[heurarm::ORCHARD_HOLD_EVAL_GREEDY_ONLY] = -1;
    heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL] = saved_joint;
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = saved_prep;
}

TEST_CASE("Hinata Orchard joint ranking: actual discounted Soulfire retains two continuation mana")
{
    const HinataOrchardJointArm arm;
    const GameState initial = []
    {
        GameState s = HinataOrchardJointBoard();
        HandRfx(s, "Soulfire Eruption", 19020);
        return s;
    }();
    REQUIRE(EffectiveSpellCost(DefRfx("Soulfire Eruption"), initial).generic == 1);
    const auto p = TurnSolver::SolveUncached(initial, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Soulfire Eruption"));
    CHECK(JointOrchardBanks(p) == 1); // another tap cannot reduce below RRR
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, p, true);
    CHECK(GyCount(roll, 0, "Soulfire Eruption") == 1);
    CHECK(AvailableManaPool(roll).Total() >= 2);
    GameState actual = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    eng.TakeTurn(actual, true, ResolveStackRfx);
    CHECK(GyCount(actual, 0, "Soulfire Eruption") == 1);
    CHECK(AvailableManaPool(actual).Total() >= 2);
    CHECK(actual.players[1].life == roll.players[1].life);
}

TEST_CASE("Greedy Soulfire paying-Orchard ordering adds only an Orchard needed by the payer")
{
    const HinataOrchardJointArm joint;
    GameState initial = HinataOrchardJointBoard();
    HandRfx(initial, "Soulfire Eruption", 19020);
    bool needs_second_orchard = false;
    SUBCASE("spare Reflecting Pools leave the second Orchard unused") {}
    SUBCASE("the immutable red bill requires the second Orchard")
    {
        needs_second_orchard = true;
        // Leave exactly three mana sources: the two Orchards and one Pool.
        // After the selected R prefix, paying the remaining RR must use Orchard #2.
        for (Permanent& p : initial.battlefield)
        { if (p.card.m_number == 19003 || p.card.m_number == 19004) { p.tapped = true; } }
    }
    struct Arm
    {
        std::int8_t saved = heurarm::t_arm[heurarm::GREEDY_ORCHARD_READER_PAY_FIRST];
        ~Arm() { heurarm::t_arm[heurarm::GREEDY_ORCHARD_READER_PAY_FIRST] = saved; }
    } restore;
    heurarm::t_arm[heurarm::GREEDY_ORCHARD_READER_PAY_FIRST] = 0;
    const auto old = TurnSolver::SolveUncached(initial, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    heurarm::t_arm[heurarm::GREEDY_ORCHARD_READER_PAY_FIRST] = 1;
    const auto ordered = TurnSolver::SolveUncached(initial, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(old, "Soulfire Eruption"));
    REQUIRE(CastsRfx(ordered, "Soulfire Eruption"));
    CHECK(JointOrchardBanks(old) == 1);
    CHECK(JointOrchardBanks(ordered) == (needs_second_orchard ? 2 : 1));
    GameState a = initial, b = initial;
    TurnSolver::ApplyPlan(a, old, true);
    TurnSolver::ApplyPlan(b, ordered, true);
    CHECK(GyCount(b, 0, "Soulfire Eruption") == 1);
    if (needs_second_orchard)
    { CHECK(b.players[0].library.size() < a.players[0].library.size()); }
    else
    { CHECK(b.players[0].library.size() == a.players[0].library.size()); }
    // Real execution must declare exactly the same extra pre-cast Spirit targets as the rollout.
    GameState live = initial;
    AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(engine, ordered, true);
    engine.TakeTurn(live, true, ResolveStackRfx);
    CHECK(live.players[0].library.size() == b.players[0].library.size());
    CHECK(live.players[1].life == b.players[1].life);
}

TEST_CASE("Hinata Orchard joint ranking: bare taps do not spend next-phase mana")
{
    const HinataOrchardJointArm arm;
    GameState s = HinataOrchardJointBoard();
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    CHECK(JointOrchardBanks(p) == 0);
    TurnSolver::ApplyPlan(s, p, true);
    CHECK(AvailableManaPool(s).Total() == 5);
}

TEST_CASE("Hinata Orchard joint ranking: no redundant prefix after the discount is saturated")
{
    const HinataOrchardJointArm arm;
    GameState s = HinataOrchardJointBoard();
    TokenRfx(s, 19013, 1, 1, 1, "Spirit");
    HandRfx(s, "Soulfire Eruption", 19020);
    REQUIRE(EffectiveSpellCost(DefRfx("Soulfire Eruption"), s).generic == 0);
    const auto p = TurnSolver::SolveUncached(s, true,
        TurnSolver::GreedyPermit(TurnSolver::GreedySite::D0Runner, 0));
    REQUIRE(CastsRfx(p, "Soulfire Eruption"));
    // MTG_GREEDY_ORCHARD_PROMOTE (DEFAULT OFF since session 8: held-out Hinata d0 worse) would play the all-{R} prefix
    // here for one more Soulfire target; the shipped greedy takes no saturated-discount prefix.
    CHECK(JointOrchardBanks(p) == 0);
}

TEST_CASE("Hinata Orchard prefix affordability: new Spirit enables pinned own-target-zero Soulfire")
{
    const HinataOrchardJointArm arm;
    GameState initial = HinataOrchardJointBoard();
    initial.battlefield.erase(std::remove_if(initial.battlefield.begin(), initial.battlefield.end(),
        [](const Permanent& q) { return q.card.m_number == 19001 || q.card.m_number == 19003; }),
        initial.battlefield.end()); // two Orchards and one Reflecting Pool: three actual mana
    HandRfx(initial, "Soulfire Eruption", 19020);
    REQUIRE(AvailableManaPool(initial).Total() == 3);
    REQUIRE(EffectiveSpellCost(DefRfx("Soulfire Eruption"), initial).generic == 1);
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        if (JointOrchardBanks(p) != 1) { continue; }
        const auto cast = std::find_if(p.actions.begin(), p.actions.end(), [](const Action& a)
            { return a.kind == Action::Kind::CastFromHand && a.card_name == "Soulfire Eruption"
                  && a.soulfire_own_targets == 0; });
        if (cast == p.actions.end()) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        if (GyCount(roll, 0, "Soulfire Eruption") != 1) { continue; }
        GameState actual = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(actual, true, ResolveStackRfx);
        REQUIRE(GyCount(actual, 0, "Soulfire Eruption") == 1);
        CHECK(Find(actual, 19005) != nullptr); // the declared variant did not target Hinata
        found = true;
        break;
    }
    CHECK(found);
}

// MTG_SOULFIRE_COUNT_SIG: the autonomous plan dedup keyed Soulfire Eruption by name only, so every own-target count of
// one subset collapsed to the first-ranked variant (on a post-Orchard-tap board the costs tie and own_targets=0 won).
TEST_CASE("Soulfire own-target count is searched: the plan dedup keeps each count of one subset")
{
    const HinataOrchardJointArm arm;
    GameState s = HinataOrchardJointBoard();
    HandRfx(s, "Soulfire Eruption", 19020);
    const auto counts = [&s]
    {
        std::set<int> ot;
        for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (JointOrchardBanks(p) != 0) { continue; }
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Soulfire Eruption") { ot.insert(a.soulfire_own_targets); } }
        }
        return ot;
    };
    const auto saved = heurarm::t_arm[heurarm::SOULFIRE_COUNT_SIG];
    heurarm::t_arm[heurarm::SOULFIRE_COUNT_SIG] = 1;
    const std::set<int> on = counts();
    heurarm::t_arm[heurarm::SOULFIRE_COUNT_SIG] = 0;
    const std::set<int> off = counts();
    heurarm::t_arm[heurarm::SOULFIRE_COUNT_SIG] = saved;
    CHECK(on.size() >= 2);
    CHECK(on.size() > off.size());
}

TEST_CASE("Soulfire target declaration: a payment Spirit is too late, a pre-cast Spirit is legal")
{
    const HinataFirstMainMechanicsArm first_main;
    bool bank_first = false;
    SUBCASE("Spirit created during payment") { bank_first = false; }
    SUBCASE("Spirit created before target declaration") { bank_first = true; }
    static const HinataProvider provider;
    GameState initial = ArmedState();
    initial.m_provider = &provider;
    initial.phase = Phase::PreCombatMain;
    initial.uses_second_main = true;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Hinata, Dawn-Crowned", 19201);
    PutRfx(initial, "Forbidden Orchard", 19202);
    for (int i = 0; i < 3; ++i)
    {
        PutRfx(initial, "Mountain", 19210 + i);
        TokenRfx(initial, 19220 + i, 1, 1, 1, "Spirit");
    }
    HandRfx(initial, "Soulfire Eruption", 19230);
    for (int i = 0; i < 16; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 19300 + i; initial.players[0].library.push_back(c); }
    bool targets_self = false;
    const int declared_count = SoulfireTargetCount(initial, 0, targets_self) + (bank_first ? 1 : 0);
    REQUIRE(targets_self);
    TurnSolver::Plan plan;
    if (bank_first) { plan.actions.push_back(OrchardTapRfx(19202, 'R')); }
    plan.actions.push_back(HandCastRfx(initial, "Soulfire Eruption"));
    const auto check = [&](const GameState& state)
    {
        CHECK(GyCount(state, 0, "Soulfire Eruption") == 1);
        CHECK(state.players[0].library.size() == initial.players[0].library.size() - declared_count);
        CHECK(std::count_if(state.players[0].hand.begin(), state.players[0].hand.end(),
            [](const Card& c) { return c.m_is_staged; })
            + static_cast<int>(state.players[0].staged_cards.size()) == declared_count);
        CHECK(state.next_token_number == initial.next_token_number + 1);
    };
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, plan, true);
    check(roll);
    GameState actual = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    eng.TakeTurn(actual, true, ResolveStackRfx);
    check(actual);
}

TEST_CASE("Soulfire target declaration: human subsets are chosen before payment and pay their real bill")
{
    bool empty = false;
    SUBCASE("one target pays eight mana") { empty = false; }
    SUBCASE("zero targets pays nine mana") { empty = true; }
    GameState initial = ArmedState();
    initial.phase = Phase::PreCombatMain;
    initial.uses_second_main = true;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Hinata, Dawn-Crowned", 19401);
    PutRfx(initial, "Forbidden Orchard", 19402);
    for (int i = 0; i < 8; ++i) { PutRfx(initial, "Mountain", 19410 + i); }
    HandRfx(initial, "Soulfire Eruption", 19430);
    for (int i = 0; i < 16; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 19500 + i; initial.players[0].library.push_back(c); }
    int asks = 0;
    SoulfireTargetChooser chooser = [&](const GameState& state, int, const std::string&,
        const std::vector<int>& legal, int minimum, const std::vector<int>&) -> std::vector<int>
    {
        ++asks;
        CHECK(minimum == 0);
        CHECK(SpareUntappedMana(state, 0) == 9);
        CHECK(state.players[0].library.size() == 16);
        CHECK(state.next_token_number == initial.next_token_number);
        CHECK(legal.size() == static_cast<std::size_t>(gamesetup::OpponentHeads() + 2));
        return empty ? std::vector<int>{} : std::vector<int>{ TARGET_OPP_FACE };
    };
    struct RestoreChooser
    {
        SoulfireTargetChooser* saved = g_play_soulfire_chooser;
        ~RestoreChooser() { g_play_soulfire_chooser = saved; }
    } restore;
    g_play_soulfire_chooser = &chooser;
    const auto check = [&](const GameState& state)
    {
        CHECK(GyCount(state, 0, "Soulfire Eruption") == 1);
        CHECK(state.players[0].library.size() == static_cast<std::size_t>(empty ? 16 : 15));
        CHECK(AvailableManaPool(state).Total() == (empty ? 0 : 1));
    };
    TurnSolver::Plan plan;
    plan.actions.push_back(HandCastRfx(initial, "Soulfire Eruption"));
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, plan, true);
    check(roll);
    GameState actual = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool available = AvailableManaPool(actual);
    MtgTestSeam::CastSpellFromHand(eng, actual, actual.players[0].hand.front(), available, 0);
    REQUIRE(actual.stack.size() == 1);
    REQUIRE(actual.stack.back().soulfire_targets.has_value());
    CHECK(actual.stack.back().soulfire_targets->size() == static_cast<std::size_t>(empty ? 0 : 1));
    ResolveStackRfx(actual);
    check(actual);
    CHECK(asks == 2);
}

TEST_CASE("Soulfire target declaration: removed targets do not redirect onto replacement creatures")
{
    GameState state = ArmedState();
    PutRfx(state, "Hinata, Dawn-Crowned", 19601);
    TokenRfx(state, 19602, 1, 1, 1, "Spirit");
    TokenRfx(state, 19603, 1, 1, 1, "Spirit");
    for (int i = 0; i < 16; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 19700 + i; state.players[0].library.push_back(c); }
    const auto targets = DeclareSoulfireTargets(state, 0, 0, DefRfx("Soulfire Eruption"));
    state.battlefield.erase(state.battlefield.begin() + 1);
    TokenRfx(state, 19604, 1, 1, 1, "Spirit");
    const int expected = static_cast<int>(targets.size()) - 1;
    StackEntry entry;
    entry.type = StackEntry::EntryType::Spell;
    entry.source = DefRfx("Soulfire Eruption").card;
    entry.controller_index = 0;
    entry.soulfire_targets = targets;
    EffectHandler::Resolve(state, entry, DefRfx("Soulfire Eruption"));
    CHECK(state.players[0].library.size() == static_cast<std::size_t>(16 - expected));
    REQUIRE(Find(state, 19604) != nullptr);
    CHECK(Find(state, 19604)->damage == 0);
}


TEST_CASE("Soulfire target declaration: Krark's winning copy inherits the paid spell's target count")
{
    GameState initial = ArmedState();
    initial.phase = Phase::PreCombatMain;
    initial.uses_second_main = true;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Hinata, Dawn-Crowned", 19801);
    PutRfx(initial, "Krark, the Thumbless", 19802);
    PutRfx(initial, "Forbidden Orchard", 19803);
    for (int i = 0; i < 3; ++i)
    {
        PutRfx(initial, "Mountain", 19810 + i);
        TokenRfx(initial, 19820 + i, 1, 1, 1, "Spirit");
    }
    HandRfx(initial, "Soulfire Eruption", 19830);
    bool self = false;
    const int count = SoulfireTargetCount(initial, 0, self);
    for (int i = 0; i < 24; ++i)
    {
        Card c = DefRfx(i == 0 || i == count ? "Lightning Bolt" : "Mountain").card;
        c.m_number = 19900 + i;
        initial.players[0].library.push_back(c);
    }
    for (initial.game_seed = 1; !CoinFlipResultAt(initial, 19802, 0, 0, true); ++initial.game_seed) {}
    TurnSolver::Plan plan;
    plan.actions.push_back(HandCastRfx(initial, "Soulfire Eruption"));
    const auto check = [&](const GameState& state)
    {
        CHECK(GyCount(state, 0, "Soulfire Eruption") == 1);
        CHECK(state.players[0].library.size() == static_cast<std::size_t>(24 - count * 2));
        CHECK(state.players[1].life == initial.players[1].life - 2);
        CHECK(state.next_token_number == initial.next_token_number + 1);
        REQUIRE(state.coin_flip_events_by_card.size() == 1);
        CHECK((state.coin_flip_events_by_card[0] == std::pair<int,int>{19802, 1}));
    };
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, plan, true);
    check(roll);
    GameState actual = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool available = AvailableManaPool(actual);
    MtgTestSeam::CastSpellFromHand(eng, actual, actual.players[0].hand.front(), available, 0);
    ResolveStackRfx(actual);
    check(actual);
}


TEST_CASE("CG Orchard twin diagnostic reports guarded coverage and preserves receipts")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 24001);
    PutRfx(initial, "Forbidden Orchard", 24002);
    const auto neutral = OrchardTwinDiagnosticForTest(initial, false);
    CHECK(neutral[0] > 0);
    CHECK(neutral[1] == 0);
    CHECK(neutral[2] == 0);
    CHECK(neutral[3] == 0);
    CHECK(neutral[6] == 0);
    CHECK(neutral[7] == 1);
    CHECK(neutral[4] == 1);
    CHECK(neutral[5] > 0);
    const auto foreign = OrchardTwinDiagnosticForTest(initial, true);
    CHECK(foreign[0] == 0);
    CHECK(foreign[1] == 1);
    CHECK(foreign[3] == 1);
    CHECK(foreign[4] == 1);
    CHECK(foreign[5] == 0);
    CHECK(foreign[6] == 0);
    CHECK(foreign[7] == 0);
    HandRfx(initial, "Ponder", 24003);
    for (int i = 0; i < 4; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 24010 + i; initial.players[0].library.push_back(c); }
    const auto breakpoint = OrchardTwinDiagnosticForTest(initial, false);
    CHECK(breakpoint[0] == 0);
    CHECK(breakpoint[2] > 0);
    CHECK(breakpoint[3] == 1);
    CHECK(breakpoint[4] == 1);
    CHECK(breakpoint[6] == 0);
    CHECK(breakpoint[7] == 0);
}

TEST_CASE("Orchard identity folds decline all seven lazy families in full and compact delivery")
{
    for (int family = 0; family < 7; ++family)
    {
        INFO("lazy family ", family);
        const auto verdicts = OrchardCompletedListEligibilityForTest(family);
        CHECK(verdicts[0] == 0);
        CHECK(verdicts[1] == 0);
        CHECK(verdicts[2] == 1); // no synthesized entries remain
    }
}

TEST_CASE("Orchard identity folds isolate proof receipts and preserve actual work")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.deck_has_dredge = false; // This fixture has no dredge cards.
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 23801);
    const char* spell = "Lightning Bolt";
    bool accepted = true, runtime_only = false, lethal = false, spirit_lethal = false;
    int input = 0;
    bool cast_top = false, staged = false;
    SUBCASE("ordinary accepted proof") {}
    SUBCASE("lethal early return") { lethal = true; }
    SUBCASE("Spirit trigger lethal early return") { spirit_lethal = true; }
    SUBCASE("static breakpoint rejection") { spell = "Ponder"; accepted = false; }
    SUBCASE("runtime breakpoint rejection") { spell = "Ponder"; accepted = false; runtime_only = true; }
    SUBCASE("armed putback request") { input = 1; accepted = false; }
    SUBCASE("armed shared preplan input") { input = 2; accepted = false; }
    SUBCASE("armed main2 input") { input = 3; accepted = false; }
    SUBCASE("armed line-order observer") { input = 4; accepted = false; }
    SUBCASE("armed dirty-node container") { input = 5; accepted = false; }
    SUBCASE("armed dirty metadata container") { input = 6; accepted = false; }
    SUBCASE("armed dirty-key container") { input = 7; accepted = false; }
    SUBCASE("armed hard-key container") { input = 8; accepted = false; }
    SUBCASE("library-top source") { cast_top = true; accepted = false; }
    SUBCASE("staged exile source") { staged = true; accepted = false; }
    HandRfx(initial, spell, 23802);
    initial.players[0].hand[0].m_is_staged = staged;
    for (int i = 0; i < 8; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 23810 + i; initial.players[0].library.push_back(c); }
    if (lethal) { initial.players[1].life = 3; }
    if (spirit_lethal)
    { PutRfx(initial, "Suture Priest", 23803); initial.players[1].life = 1; }
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions.push_back(HandCastRfx(initial, spell));
    plan.actions.back().cast_from_top = cast_top;
    GameState result;
    const auto proof = OrchardIdentityProofForTest(initial, plan, false, input, runtime_only, &result);
    CHECK(proof[0] == (accepted ? 1 : 0));
    CHECK(proof[1] == 1);
    if (accepted || runtime_only) { CHECK(proof[2] > 0); }
    else { CHECK(proof[2] == 0); }
    if (accepted)
    {
        if (spirit_lethal)
        {
            CHECK(result.players[1].life <= 0);
            CHECK(std::any_of(result.battlefield.begin(), result.battlefield.end(), [](const Permanent& p)
                { return p.controller_index == 1 && p.is_token; }));
        }
        else
        {
            CHECK(result.players[1].life == initial.players[1].life - 3);
            CHECK(result.ActivePlayer().hand.empty());
            if (lethal) { CHECK(result.players[1].life <= 0); }
        }
    }
}

TEST_CASE("Orchard identity folds decline caller-owned search frames before apply")
{
    GameState initial = ArmedState();
    initial.deck_has_dredge = false; // This fixture has no dredge cards.
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 23851);
    HandRfx(initial, "Ponder", 23852);
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions.push_back(HandCastRfx(initial, "Ponder"));
    for (int input = 1; input <= 7; ++input)
    {
        INFO("search frame ", input);
        const auto result = OrchardIdentitySearchFrameForTest(initial, plan, input);
        CHECK(result[0] == 0);
        CHECK(result[1] == 1);
        CHECK(result[2] == 0);
    }
}

// Port with the shared free-extern completed-fold seam after frozen CGF18 validation.
TEST_CASE("CG Orchard completed identity folds preserve each fully pinned outcome")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 23901);
    PutRfx(initial, "Soul Warden", 23902);
    HandRfx(initial, "Loran's Escape", 23903);
    for (int i = 0; i < 6; ++i)
    { Card card = DefRfx("Mountain").card; card.m_number = 23910 + i; initial.players[0].library.push_back(card); }
    bool owned_route = false;
    SUBCASE("selected and owned prefix routes") { owned_route = true; }
    SUBCASE("explicit and payer taps") {}
    struct RestoreArm
    {
        std::int8_t tap = heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE];
        ~RestoreArm() { heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = tap; }
    } restore;
    heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = owned_route ? 0 : 1;
    TurnSolver::Plan bare;
    bare.land_decided = true;
    bare.scry_choice = 0;
    Action cast = HandCastRfx(initial, "Loran's Escape");
    cast.enchant_target = 23902;
    bare.actions.push_back(cast);
    const Action tap = OrchardTapRfx(23901, 'W');
    TurnSolver::Plan selected = bare;
    selected.actions.insert(selected.actions.begin(), tap);
    TurnSolver::Plan other = bare;
    if (owned_route)
    {
        GameState prefix_board = initial;
        REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(prefix_board, {tap}));
        auto prefix = std::make_shared<TurnSolver::OrchardCollectionPrefix>();
        prefix->taps = {tap};
        prefix->hand_numbers = TurnSolver::HandCardNumbers(prefix_board);
        prefix->next_token_number = prefix_board.next_token_number;
        other = selected;
        other.orchard_collection_prefix = std::move(prefix);
    }
    std::vector<TurnSolver::Plan> plans{selected, other};
    const auto full = plans;
    OrchardCompletedIdentityPlansForTest(initial, false, plans);
    REQUIRE(plans.size() == 1);
    const auto outcomes = [&](const auto& input)
    {
        std::vector<GameState> result;
        for (const auto& plan : input)
        {
            GameState board = initial;
            TurnSolver::ApplyPlan(board, plan, false);
            result.push_back(std::move(board));
        }
        return result;
    };
    const auto before = outcomes(full), after = outcomes(plans);
    for (const GameState& board : before)
    { CHECK(std::any_of(after.begin(), after.end(), [&](const GameState& candidate)
        { return boardid::BoardsEqual(board, candidate); })); }
    for (const GameState& board : after)
    { CHECK(std::any_of(before.begin(), before.end(), [&](const GameState& candidate)
        { return boardid::BoardsEqual(board, candidate); })); }
}

TEST_CASE("CG Orchard served folds keep complete families in both memo hosts")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 23901);
    PutRfx(initial, "Soul Warden", 23902);
    HandRfx(initial, "Loran's Escape", 23903);
    for (int i = 0; i < 6; ++i)
    { Card card = DefRfx("Mountain").card; card.m_number = 23910 + i; initial.players[0].library.push_back(card); }
    struct RestoreArm
    {
        std::int8_t tap = heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE];
        ~RestoreArm() { heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = tap; }
    } restore;
    heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = 1;
    for (const bool m2 : {false, true})
    {
        INFO("memo host m2=", m2);
        const auto boundary = OrchardIdentityCacheBoundaryForTest(initial, m2);
        CHECK(boundary[0] > boundary[1]);
        CHECK(boundary[2] == 1);
        CHECK(boundary[3] == 1);
        CHECK(boundary[4] > 0);
        CHECK(boundary[5] > 0);
    }
}

TEST_CASE("Orchard identity folds preserve every actual outcome")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.deck_has_dredge = false; // This fixture has no dredge cards.
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 23901);
    PutRfx(initial, "Soul Warden", 23902);
    HandRfx(initial, "Loran's Escape", 23903);
    for (int i = 0; i < 6; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 23910 + i; initial.players[0].library.push_back(c); }
    int slot = heurarm::ORCHARD_ROUTE_DEDUP;
    SUBCASE("selected route versus collected route") { slot = heurarm::ORCHARD_ROUTE_DEDUP; }
    SUBCASE("explicit tap versus the payer's same tap") { slot = heurarm::ORCHARD_TAP_SAME_STATE; }
    struct Arm
    {
        std::int8_t route = heurarm::t_arm[heurarm::ORCHARD_ROUTE_DEDUP];
        std::int8_t tap = heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE];
        ~Arm()
        {
            heurarm::t_arm[heurarm::ORCHARD_ROUTE_DEDUP] = route;
            heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = tap;
        }
    } restore;
    heurarm::t_arm[heurarm::ORCHARD_ROUTE_DEDUP] = 0;
    heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = 0;
    const auto full = TurnSolver::EnumerateMainPlans(initial, false);
    heurarm::t_arm[slot] = 1;
    for (const bool m2 : {false, true})
    {
        INFO("memo host m2=", m2);
        const auto boundary = OrchardIdentityCacheBoundaryForTest(initial, m2);
        CHECK(boundary[0] > boundary[1]);
        CHECK(boundary[2] == 1);
        CHECK(boundary[3] == 1);
        CHECK(boundary[4] > 0);
        CHECK(boundary[5] > 0);
    }
    const auto folded = TurnSolver::EnumerateMainPlans(initial, false);
    REQUIRE(folded.size() < full.size());
    const auto outcomes = [&](const auto& plans)
    {
        std::vector<GameState> out;
        for (const auto& plan : plans)
        {
            GameState b = initial;
            TurnSolver::ApplyPlan(b, plan, false);
            out.push_back(std::move(b));
        }
        return out;
    };
    const auto before = outcomes(full), after = outcomes(folded);
    const auto covers = [](const auto& a, const auto& b)
    {
        for (const GameState& x : a)
        { CHECK(std::any_of(b.begin(), b.end(), [&](const GameState& y) { return boardid::BoardsEqual(x, y); })); }
    };
    covers(before, after);
    covers(after, before);
}

TEST_CASE("Orchard prefix state fold preserves every physical outcome and prefix value")
{
    GameState initial = ArmedState();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 24001);
    // Two Orchards that are NOT interchangeable (one entered this turn), so MTG_ORCHARD_PREFIX_SYMMETRY_FOLD (default ON)
    // offers both at every level and the two tap orders (24001 then 24002, 24002 then 24001) reach one board: the
    // transposition this state fold exists to collapse. With two identical Orchards the symmetry fold already offers
    // only one order, leaving the state fold nothing to do under the shipped defaults (b15's unit15 failure).
    PutRfx(initial, "Forbidden Orchard", 24002).entered_this_turn = true;
    // A real post-prefix target and cost dependency, besides the bank-only plans.
    HandRfx(initial, "Loran's Escape", 24003);
    for (int i = 0; i < 6; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 24100 + i; initial.players[0].library.push_back(c); }
    struct Arm
    {
        std::int8_t saved = heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD];
        std::int8_t saved_twin = heurarm::t_arm[heurarm::ORCHARD_TWIN_FOLD];
        ~Arm()
        {
            heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = saved;
            heurarm::t_arm[heurarm::ORCHARD_TWIN_FOLD] = saved_twin;
        }
    } restore;
    // The two Orchards are twins: MTG_ORCHARD_TWIN_FOLD (default ON) would already fold them in BOTH arms, so pin it
    // off to measure the prefix STATE fold alone.
    heurarm::t_arm[heurarm::ORCHARD_TWIN_FOLD] = 0;
    heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = 0;
    const auto old = TurnSolver::EnumerateMainPlans(initial, false);
    heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = 1;
    const auto folded = TurnSolver::EnumerateMainPlans(initial, false);
    REQUIRE(folded.size() < old.size());
    struct Outcome { GameState board; int value; bool wins; };
    const auto apply = [&](const auto& plans)
    {
        std::vector<Outcome> out;
        for (const auto& plan : plans)
        {
            GameState board = initial;
            TurnSolver::ApplyPlan(board, plan, false);
            out.push_back({std::move(board), plan.value, plan.wins_this_turn});
        }
        return out;
    };
    const auto before = apply(old), after = apply(folded);
    const auto covers = [](const auto& a, const auto& b)
    {
        for (const auto& outcome : a)
        {
            CHECK(std::any_of(b.begin(), b.end(), [&](const auto& candidate)
            { return outcome.value == candidate.value && outcome.wins == candidate.wins
                  && boardid::BoardsEqual(outcome.board, candidate.board); }));
        }
    };
    covers(before, after);
    covers(after, before);
}


TEST_CASE("Orchard prefix state fold leaves speculative-payment trigger observers intact")
{
    GameState initial = ArmedState();
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 25001);
    PutRfx(initial, "Forbidden Orchard", 25002);
    HandRfx(initial, "Loran's Escape", 25003);
    struct Observer
    {
        std::int8_t saved = heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD];
        int* prior = g_deferred_orchard_spirits;
        int count = 0;
        Observer() { g_deferred_orchard_spirits = &count; }
        ~Observer()
        {
            g_deferred_orchard_spirits = prior;
            heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = saved;
        }
    } observer;
    heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = 0;
    const auto before = TurnSolver::EnumerateMainPlans(initial, false);
    const int old_count = observer.count;
    observer.count = 0;
    heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = 1;
    const auto after = TurnSolver::EnumerateMainPlans(initial, false);
    CHECK(old_count > 0);
    CHECK(observer.count == old_count);
    CHECK(after.size() == before.size());
}

TEST_CASE("Hinata automatic payoff preparation moves required red Orchard before Soulfire declaration")
{
    struct Arm
    {
        heurarm::Arm saved = heurarm::t_arm;
        Arm()
        {
            heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1;
            heurarm::t_arm[heurarm::HINATA_ORCHARD_JOINT_EVAL] = 0;
        }
        ~Arm() { heurarm::t_arm = saved; }
    } arm;
    static const HinataProvider provider;
    GameState initial = ArmedState();
    initial.m_provider = &provider;
    initial.phase = Phase::PostCombatMain;
    initial.uses_second_main = true;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Hinata, Dawn-Crowned", 19801);
    PutRfx(initial, "Forbidden Orchard", 19802);
    PutRfx(initial, "Mountain", 19803);
    PutRfx(initial, "Mountain", 19804);
    PutRfx(initial, "Island", 19805);
    PutRfx(initial, "Sol Ring", 19806);
    for (int i = 0; i < 6; ++i) { TokenRfx(initial, 19810 + i, 1, 1, 1, "Spirit"); }
    HandRfx(initial, "Soulfire Eruption", 19830);
    HandRfx(initial, "Remand", 19831);
    HandRfx(initial, "Icy Blast", 19832);
    for (int i = 0; i < 20; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 19900 + i; initial.players[0].library.push_back(c); }
    REQUIRE(EffectiveSpellCost(DefRfx("Soulfire Eruption"), initial).generic == 0);
    const std::vector<Action> legal{OrchardTapRfx(19802, 'R'), OrchardTapRfx(19802, 'U')};
    std::vector<std::vector<Action>> preparations;
    REQUIRE(provider.AutomaticOrchardPreparations(initial, false, initial.ActivePlayer().hand.front(), legal, preparations));
    REQUIRE(preparations.size() == 1);
    const auto& prep = preparations.front();
    REQUIRE(prep.size() == 1);
    CHECK(prep.front().chosen_float_color == "R");
    GameState floated = initial;
    REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(floated, prep));
    CHECK(floated.floating_mana.red == 1);
    CHECK(floated.floating_mana.wild == 0);
    CHECK(floated.next_token_number == initial.next_token_number + 1);
    bool targets_self = false;
    const int declared = SoulfireTargetCount(floated, 0, targets_self);
    bool found = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, false))
    {
        if (JointOrchardBanks(p) != 1 || !p.orchard_collection_prefix) { continue; }
        int casts = 0; const Action* cast = nullptr;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand) { ++casts; cast = &a; } }
        if (casts != 1 || cast == nullptr || cast->card_name != "Soulfire Eruption"
            || cast->soulfire_own_targets != 0 || !cast->remand_by.empty()
            || !cast->remand_chain_by.empty()) { continue; }
        const auto check = [&](const GameState& s)
        {
            CHECK(GyCount(s, 0, "Soulfire Eruption") == 1);
            CHECK(s.players[0].library.size() == initial.players[0].library.size() - declared);
            CHECK(Find(s, 19805) != nullptr);
            CHECK_FALSE(Find(s, 19805)->tapped); // required red activation did not spend the blue suffix source
            CHECK(s.floating_mana.wild == 0);
        };
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, false);
        check(roll);
        GameState actual = initial;
        AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
        engine.SetSearchPostCombat(true);
        MtgTestSeam::CommitPhasePlan(engine, p, false);
        engine.TakeTurn(actual, false, ResolveStackRfx);
        check(actual);
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Platinum Emperion: actual menu casts the artifact and its live controller owns the life lock")
{
    GameState initial = ArmedState();
    initial.phase = Phase::PreCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 8; ++i) { PutRfx(initial, "Mountain", 25000 + i); }
    HandRfx(initial, "Platinum Emperion", 25020);
    bool found = false;
    for (const auto& plan : TurnSolver::EnumerateMainPlans(initial, true))
    {
        if (std::none_of(plan.actions.begin(), plan.actions.end(), [](const Action& a)
            { return a.kind == Action::Kind::CastFromHand && a.card_name == "Platinum Emperion"; })) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, plan, true);
        GameState actual = initial;
        AIEngine engine(MulliganProfile::DefaultProfile(), 1, 20);
        MtgTestSeam::CommitPhasePlan(engine, plan, true);
        engine.TakeTurn(actual, true, ResolveStackRfx);
        for (GameState* state : {&roll, &actual})
        {
            const Permanent* emperor = Find(*state, 25020);
            REQUIRE(emperor != nullptr);
            CHECK(emperor->card.HasType(CardType::Artifact));
            CHECK(emperor->card.m_power == 8);
            CHECK(emperor->card.m_toughness == 8);
            CHECK(state->players[0].hand.empty());
            CHECK(AvailableManaPool(*state).Total() == 0);
            const dmgrx::SourceRef bolt{DefRfx("Lightning Bolt").card, 1, false};
            const int life0 = state->players[0].life;
            CHECK(dmgrx::ApplyDamageToPlayer(*state, bolt, 0, 3, false) == 3);
            CHECK(state->players[0].life == life0);
            // The effect follows current control, independently of ownership.
            for (Permanent& p : state->battlefield)
            { if (p.card.m_number == 25020) { p.controller_index = 1; } }
            const int life1 = state->players[1].life;
            CHECK(dmgrx::ApplyDamageToPlayer(*state, bolt, 0, 3, false) == 3);
            CHECK(state->players[0].life == life0 - 3);
            CHECK(dmgrx::ApplyDamageToPlayer(*state, bolt, 1, 3, false) == 3);
            CHECK(state->players[1].life == life1);
        }
        found = true;
        break;
    }
    CHECK(found);
}

TEST_CASE("Hinata automatic payoff preparation enables the generic-discount activation even when colored payment uses no Orchard")
{
    struct Arm
    {
        heurarm::Arm saved = heurarm::t_arm;
        Arm() { heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1; }
        ~Arm() { heurarm::t_arm = saved; }
    } arm;
    static const HinataProvider provider;
    GameState s = ArmedState();
    s.m_provider = &provider;
    s.players[0].life = 9; // suppress Soulfire's optional safe-self target: old8 -> new7
    s.phase = Phase::PostCombatMain;
    PutRfx(s, "Hinata, Dawn-Crowned", 20001);
    PutRfx(s, "Forbidden Orchard", 20002);
    PutRfx(s, "Island", 20003);
    PutRfx(s, "Sol Ring", 20004);
    for (int i = 0; i < 3; ++i) { PutRfx(s, "Mountain", 20010 + i); }
    HandRfx(s, "Soulfire Eruption", 20020);
    const ManaCost old_bill = EffectiveSpellCost(DefRfx("Soulfire Eruption"), s);
    CHECK(old_bill.ManaValue() == 8);
    CHECK(AvailableManaPool(s).Total() == 7);
    std::vector<std::vector<Action>> preparations;
    const std::vector<Action> legal{OrchardTapRfx(20002, 'R'), OrchardTapRfx(20002, 'U')};
    REQUIRE(provider.AutomaticOrchardPreparations(s, false, s.ActivePlayer().hand.front(), legal, preparations));
    REQUIRE(preparations.size() == 2);
    for (const auto& prep : preparations)
    {
        REQUIRE(prep.size() == 1);
        GameState board = s;
        REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(board, prep));
        const ManaCost bill = EffectiveSpellCost(DefRfx("Soulfire Eruption"), board);
        CHECK(bill.ManaValue() == 7);
        ManaPool left, full;
        CHECK(TapForCostBacktrack(board, bill, false, board.floating_mana,
              nullptr, nullptr, &left, 0, -1, 0, &full));
        CHECK(left.Total() == 0);
    }
    CHECK_FALSE(provider.AutomaticOrchardPreparations(s, true, s.ActivePlayer().hand.front(), legal, preparations));
}

TEST_CASE("Hinata automatic payoff preparation retains concrete cumulative blue and future red payment capacity")
{
    struct Arm
    {
        heurarm::Arm saved = heurarm::t_arm;
        Arm() { heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1; }
        ~Arm() { heurarm::t_arm = saved; }
    } arm;
    static const HinataProvider provider;
    GameState s = ArmedState();
    s.m_provider = &provider;
    s.phase = Phase::PostCombatMain;
    PutRfx(s, "Hinata, Dawn-Crowned", 20101);
    PutRfx(s, "Mountain", 20102);
    PutRfx(s, "Mountain", 20103);
    PutRfx(s, "Island", 20104);
    PutRfx(s, "Sol Ring", 20105);
    std::vector<Action> legal;
    for (int i = 0; i < 4; ++i)
    {
        PutRfx(s, "Forbidden Orchard", 20110 + i);
        legal.push_back(OrchardTapRfx(20110 + i, 'U'));
        legal.push_back(OrchardTapRfx(20110 + i, 'R'));
    }
    for (int i = 0; i < 6; ++i) { TokenRfx(s, 20120 + i, 1, 1, 1, "Spirit"); }
    HandRfx(s, "Soulfire Eruption", 20130);
    HandRfx(s, "Ponder", 20131);
    HandRfx(s, "Preordain", 20132);
    HandRfx(s, "Reality Spasm", 20133);
    std::vector<std::vector<Action>> preparations;
    REQUIRE(provider.AutomaticOrchardPreparations(s, false, s.ActivePlayer().hand.front(), legal, preparations));
    bool cumulative_blue = false, revealed_red = false;
    for (const auto& prep : preparations)
    {
        REQUIRE(prep.size() == 4);
        GameState board = s;
        REQUIRE(TurnSolver::ApplyOrchardPreCastTaps(board, prep));
        CHECK(board.floating_mana.wild == 0);
        ManaPool left, full;
        REQUIRE(TapForCostBacktrack(board, EffectiveSpellCost(DefRfx("Soulfire Eruption"), board),
                false, board.floating_mana, nullptr, nullptr, &left, 0, -1, 0, &full));
        board.floating_mana = left;
        ManaCost blue; blue.blue = 4; blue.generic = 1; // U + U + (1 + UU), not max(UU)
        ManaCost red; red.red = 2; red.generic = 1; // a future RR payoff without recolouring
        const ManaPool remaining = AvailableManaPool(board);
        cumulative_blue = cumulative_blue || remaining.CanPay(blue);
        revealed_red = revealed_red || remaining.CanPay(red);
    }
    CHECK(cumulative_blue);
    CHECK(revealed_red);
}

TEST_CASE("Hinata automatic payoff preparation restricts pre-Hinata banks to selected Soulfire")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1;
    static const HinataProvider provider;
    GameState s = ArmedState(); s.m_provider = &provider; s.phase = Phase::PostCombatMain;
    PutRfx(s, "Forbidden Orchard", 20201);
    HandRfx(s, "Soulfire Eruption", 20202);
    HandRfx(s, "Ponder", 20203);
    Action soulfire; soulfire.kind = Action::Kind::CastFromHand;
    soulfire.def = &DefRfx("Soulfire Eruption"); soulfire.card_name = soulfire.def->card.m_name;
    soulfire.hand_index = 0;
    soulfire.def = nullptr; // ordinary plain hand candidates may carry only their name
    Action ponder; ponder.kind = Action::Kind::CastFromHand;
    ponder.def = &DefRfx("Ponder"); ponder.card_name = ponder.def->card.m_name; ponder.hand_index = 1;
    const std::vector<Action> cands{OrchardTapRfx(20201, 'R'), soulfire, ponder};
    CHECK(provider.RestrictsSelectedPrefixActions());
    CHECK_FALSE(provider.SelectedPrefixActionsAllowed(s, cands, {0}, false));
    CHECK_FALSE(provider.SelectedPrefixActionsAllowed(s, cands, {0, 2}, false));
    CHECK(provider.SelectedPrefixActionsAllowed(s, cands, {0, 1}, false));
    CHECK(provider.SelectedPrefixActionsAllowed(s, cands, {2}, false));
    CHECK_FALSE(provider.CollectedOrchardTailAllowed(s, {ponder}, false));
    CHECK(provider.CollectedOrchardTailAllowed(s, {soulfire}, false));
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 0;
    // The plan-level ORCHARD READER FOLD (default ON) alone: a tap is kept only in a plan that casts a reader.
    heurarm::t_arm[heurarm::HINATA_ORCHARD_READER_FOLD] = 1;
    CHECK(provider.RestrictsSelectedPrefixActions());
    CHECK_FALSE(provider.SelectedPrefixActionsAllowed(s, cands, {0}, false));
    CHECK_FALSE(provider.SelectedPrefixActionsAllowed(s, cands, {0, 2}, false));
    CHECK(provider.SelectedPrefixActionsAllowed(s, cands, {0, 1}, false));
    CHECK_FALSE(provider.CollectedOrchardTailAllowed(s, {}, false));
    CHECK_FALSE(provider.CollectedOrchardTailAllowed(s, {ponder}, false));
    CHECK(provider.CollectedOrchardTailAllowed(s, {soulfire}, false));
    // Both off: nothing restricted.
    heurarm::t_arm[heurarm::HINATA_ORCHARD_READER_FOLD] = 0;
    CHECK_FALSE(provider.RestrictsSelectedPrefixActions());
    CHECK(provider.SelectedPrefixActionsAllowed(s, cands, {0}, false));
    CHECK(provider.CollectedOrchardTailAllowed(s, {}, false));
}

TEST_CASE("Hinata setup transport prepares a recollected Soulfire after the real setup cast")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1;
    static const HinataProvider provider;
    for (const bool spasm : {false, true})
    {
        GameState entry = ArmedState();
        entry.m_provider = &provider; entry.phase = Phase::PostCombatMain;
        if (spasm)
        {
            entry.players[0].life = 9; // no optional self target
            PutRfx(entry, "Island", 20310);
            PutRfx(entry, "Island", 20311);
            for (const int id : {20322, 20324, 20325})
            { PutRfx(entry, "Forbidden Orchard", id).tapped = true; }
            PutRfx(entry, "Hinata, Dawn-Crowned", 20323);
        }
        else
        {
            for (int i = 0; i < 5; ++i) { PutRfx(entry, "Mountain", 20301 + i); }
            for (int i = 0; i < 3; ++i) { PutRfx(entry, "Island", 20310 + i); }
            PutRfx(entry, "Mystic Monastery", 20320);
            PutRfx(entry, "Sol Ring", 20321);
            PutRfx(entry, "Forbidden Orchard", 20322);
        }
        const char* setup_name = spasm ? "Reality Spasm" : "Hinata, Dawn-Crowned";
        HandRfx(entry, setup_name, 20330);
        HandRfx(entry, "Soulfire Eruption", 20331);
        if (!spasm) { for (int i = 0; i < 6; ++i)
        { TokenRfx(entry, 20340 + i, 1, 1, 1, "Spirit").def_absent = true; } }
        for (int i = 0; i < 30; ++i)
        { Card c = DefRfx("Mountain").card; c.m_number = 20400 + i; entry.players[0].library.push_back(c); }
        // Real goldfish games have passive-opponent lands on this SAME board.
        // Build one through the production entry route, including the 2HG band.
        const CardDefinition& enemy_land = DefRfx("Forest");
        Card entering = enemy_land.card; entering.m_number = spasm ? 110001 : 100001;
        std::vector<std::string> notes; std::vector<std::pair<std::string, int>> gains;
        opponentdeck::OpponentLandEnters(entry, entering, enemy_land, false, spasm ? 2 : 1,
            entry.players[1].hand, &entry.players[1].graveyard, notes, gains);
        REQUIRE(provider.MayOfferAutomaticOrchardSetup(entry, false));
        GameState foreign = entry;
        for (Permanent& permanent : foreign.battlefield)
        { if (permanent.card.m_number == entering.m_number) { permanent.temp_power_bonus = 1; } }
        CHECK_FALSE(provider.MayOfferAutomaticOrchardSetup(foreign, false));
        bool generated = false;
        REQUIRE(provider.MayOfferAutomaticOrchardSetup(entry, false));
        const auto searched = TurnSolver::EnumerateM2HostPlansForTest(entry);
        CHECK(std::any_of(searched.begin(), searched.end(), [](const TurnSolver::Plan& p)
            { return static_cast<bool>(p.main_setup_prefix); }));

        for (const auto& candidate : TurnSolver::EnumerateMainPlans(entry, false))
        {
            if (!candidate.main_setup_prefix) { continue; }
            REQUIRE(candidate.main_setup_prefix->head.actions.size() == 1);
            CHECK(candidate.actions.front().card_name == setup_name);
            GameState search = entry;
            TurnSolver::Plan recorded = candidate;
            TurnSolver::ApplyPlanWithRecordsForTest(search, recorded, false);
            ReturnStagedFromHand(search);
            GameState live = entry;
            AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
            engine.SetSearchPostCombat(true);
            MtgTestSeam::CommitPhasePlan(engine, recorded, false);
            engine.TakeTurn(live, false, ResolveStackRfx);
            CHECK(GyCount(search, 0, "Soulfire Eruption") == 1);
            CHECK(boardid::BoardsEqual(search, live));
            generated = true;
            break;
        }
        CHECK(generated);
        TurnSolver::Plan head;
        head.land_decided = true; head.searched_order = true;
        Action setup; setup.kind = Action::Kind::CastFromHand;
        setup.card_name = setup_name; setup.def = &DefRfx(setup_name); setup.hand_index = 0;
        setup.chosen_x = spasm ? 5 : 0;
        setup.cost = EffectiveSpellCost(*setup.def, entry);
        head.actions.push_back(setup);
        GameState post_head = entry;
        TurnSolver::ApplyPlan(post_head, head, false);
        // The last setup card has resolved. No further HEAD can start, while
        // its freshly recollected prepared payoff must remain admissible.
        CHECK_FALSE(provider.MayOfferAutomaticOrchardSetup(post_head, false));
        REQUIRE(GyCount(post_head, 0, "Reality Spasm") == (spasm ? 1 : 0));
        REQUIRE(Find(post_head, 20322) != nullptr);
        REQUIRE_FALSE(Find(post_head, 20322)->tapped);
        if (spasm)
        {
            CHECK(post_head.floating_mana.wild == 0);
            CHECK(AvailableManaPool(post_head).Total() == 5);
            CHECK(EffectiveSpellCost(DefRfx("Soulfire Eruption"), post_head).ManaValue() == 8);
        }
        bool found = false;
        for (const auto& tail : TurnSolver::EnumerateMainPlans(post_head, false))
        {
            if (!tail.orchard_collection_prefix) { continue; }
            const auto first = std::find_if(tail.actions.begin(), tail.actions.end(), [](const Action& a)
            { return a.kind == Action::Kind::CastFromHand; });
            if (first == tail.actions.end() || std::count_if(tail.actions.begin(), tail.actions.end(), [](const Action& a)
                { return a.kind == Action::Kind::CastFromHand; }) != 1) { continue; }
            const Action& payoff = *first;
            if (payoff.card_name != "Soulfire Eruption" || payoff.soulfire_own_targets != 0
                || !payoff.remand_by.empty() || !payoff.remand_chain_by.empty()) { continue; }
            CHECK(provider.AutomaticOrchardSetupTailAllowed(post_head, tail.actions, false));
            const auto flat = TurnSolver::ComposeMainSetupPlan(entry, head, post_head, tail);
            if (!flat) { continue; }
            REQUIRE(flat->actions.size() == 2);
            CHECK(flat->actions[1].hand_index == 1); // post-head slot0 is original physical slot1
            GameState expected = post_head;
            TurnSolver::ApplyPlan(expected, tail, false);
            GameState rollout = entry;
            TurnSolver::Plan recorded = *flat;
            TurnSolver::ApplyPlanWithRecordsForTest(rollout, recorded, false);
            // TakeTurn closes the phase's staged-card view. ApplyPlan's caller
            // owns this boundary, so close the identical view before comparing.
            ReturnStagedFromHand(rollout);
            ReturnStagedFromHand(expected);
            GameState live = entry;
            AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
            engine.SetSearchPostCombat(true);
            MtgTestSeam::CommitPhasePlan(engine, recorded, false);
            engine.TakeTurn(live, false, ResolveStackRfx);
            CHECK(GyCount(rollout, 0, "Soulfire Eruption") == 1);
            CHECK(GyCount(live, 0, "Soulfire Eruption") == 1);
            CHECK(boardid::BoardsEqual(rollout, live));
            CHECK(boardid::BoardsEqual(rollout, expected));
            CHECK(rollout.floating_mana.wild == 0);
            found = true;
            break;
        }
        CHECK(found);
    }
}

TEST_CASE("Spasm literal float: actual surplus color survives payment in both worlds")
{
    for (bool dork : {false, true}) for (Color surplus : {Color::Blue, Color::Red})
    {
        GameState initial = ArmedState(); initial.phase = Phase::PostCombatMain;
        initial.uses_second_main = true; initial.players[0].lands_played_this_turn = 1;
        PutRfx(initial, "Hinata, Dawn-Crowned", 21000);
        for (int i = 0; i < 4; ++i)
        { PutRfx(initial, dork ? "Ornithopter of Paradise" : "Forbidden Orchard", 21010 + i).tapped = i == 0; }
        HandRfx(initial, "Reality Spasm", 21020);
        TurnSolver::Plan plan; plan.land_decided = true; plan.searched_order = true;
        Action spell = HandCastRfx(initial, "Reality Spasm"); spell.chosen_x = 4;
        spell.ritual_taps = LiteralManaTapPins({{21010,Color::White},{21011,Color::Blue},
            {21012,Color::Blue},{21013,surplus}});
        plan.actions.push_back(spell);
        CHECK(TurnSolver::OrderPaysSequentially(initial, plan.actions, {0}));
        GameState rollout = initial; TurnSolver::Plan recorded = plan;
        TurnSolver::ApplyPlanWithRecordsForTest(rollout, recorded, false); ReturnStagedFromHand(rollout);
        GameState live = initial; AIEngine engine(MulliganProfile::DefaultProfile(), 3, 20);
        engine.SetSearchPostCombat(true); MtgTestSeam::CommitPhasePlan(engine, recorded, false);
        engine.TakeTurn(live, false, ResolveStackRfx);
        CHECK(GyCount(rollout, 0, "Reality Spasm") == 1);
        CHECK(rollout.floating_mana.Total() == 1);
        CHECK(rollout.floating_mana.wild == 0);
        CHECK(LiteralColorHave(rollout.floating_mana, surplus) == 1);
        CHECK(boardid::BoardsEqual(rollout, live));
        for (int i = 0; i < 4; ++i) { REQUIRE(Find(rollout, 21010+i)); CHECK_FALSE(Find(rollout,21010+i)->tapped); }
    }
}

TEST_CASE("Spasm literal float: fallback commits and exports faces before a later reveal")
{
    GameState initial = ArmedState(); initial.phase = Phase::PostCombatMain;
    PutRfx(initial,"Hinata, Dawn-Crowned",21100);
    for(int i=0;i<4;++i) { PutRfx(initial,"Forbidden Orchard",21110+i).tapped=i==0; }
    ManaCost pending; pending.blue=2;
    ManaCost cumulative; cumulative.blue=4; cumulative.red=2;
    std::vector<LiteralManaTap> actual;
    GameState chosen=initial;
    REQUIRE(RitualTapAheadIntoFloat(chosen,4,&pending,{},&cumulative,&actual));
    CHECK(chosen.floating_mana.wild==0); CHECK(actual.size()==3);
    GameState replay=initial;
    REQUIRE(RitualTapAheadIntoFloat(replay,4,&pending,LiteralManaTapPins(actual),&cumulative));
    CHECK(boardid::BoardsEqual(chosen,replay));
    // Changing only the unseen library cannot change any already activated face.
    Card reveal=DefRfx("Crackle with Power").card;reveal.m_number=21130;
    replay.players[0].library.push_back(reveal);
    const ManaPool before=replay.floating_mana;
    StackEntry draw; draw.type=StackEntry::EntryType::Spell;
    draw.source=DefRfx("Ponder").card; draw.controller_index=0;
    EffectHandler::Resolve(replay,draw,DefRfx("Ponder"));
    CHECK(replay.floating_mana==before); CHECK(replay.floating_mana.wild==0);
    CHECK(LiteralManaTapPins(actual)==LiteralManaTapPins(actual));
    auto altered=actual;altered.back().color=Color::Red;
    CHECK_FALSE(LiteralManaTapPins(actual)==LiteralManaTapPins(altered));
}

TEST_CASE("Spasm literal float: recipes cover a source untapped by an earlier Spasm")
{
    GameState s=ArmedState();s.phase=Phase::PostCombatMain;
    PutRfx(s,"Hinata, Dawn-Crowned",21200);
    PutRfx(s,"Forbidden Orchard",21210).tapped=true;
    PutRfx(s,"Forbidden Orchard",21211);PutRfx(s,"Forbidden Orchard",21212);
    PutRfx(s,"Island",21213);PutRfx(s,"Island",21214);
    const auto sources=RitualLiteralSources(s);
    REQUIRE(sources.size()==3);
    CHECK(std::any_of(sources.begin(),sources.end(),[](const auto& source){return source.source_number==21210;}));
    HandRfx(s,"Reality Spasm",21220);HandRfx(s,"Reality Spasm",21221);
    TurnSolver::Plan p;p.land_decided=true;p.searched_order=true;
    Action a=HandCastRfx(s,"Reality Spasm");a.chosen_x=5;
    a.ritual_taps=LiteralManaTapPins({{21210,Color::Red},{21211,Color::Blue},{21212,Color::Blue}});
    Action b=a;b.hand_index=1;b.ritual_taps=LiteralManaTapPins({{21210,Color::Red},{21211,Color::Red},{21212,Color::Blue}});
    p.actions={a,b};
    CHECK(TurnSolver::OrderPaysSequentially(s,p.actions,{0,1}));
    GameState rollout=s;TurnSolver::Plan recorded=p;
    TurnSolver::ApplyPlanWithRecordsForTest(rollout,recorded,false);ReturnStagedFromHand(rollout);
    GameState live=s;AIEngine e(MulliganProfile::DefaultProfile(),3,20);e.SetSearchPostCombat(true);
    MtgTestSeam::CommitPhasePlan(e,recorded,false);e.TakeTurn(live,false,ResolveStackRfx);
    CHECK(GyCount(rollout,0,"Reality Spasm")==2);
    CHECK(rollout.floating_mana.wild==0);
    CHECK(rollout.floating_mana.red==2);
    CHECK(boardid::BoardsEqual(rollout,live));
}

TEST_CASE("Spasm literal float: invalid recipes and failed payment leave no tap or token")
{
    GameState s=ArmedState();s.phase=Phase::PostCombatMain;
    PutRfx(s,"Hinata, Dawn-Crowned",21300);PutRfx(s,"Mystic Monastery",21301);
    PutRfx(s,"Forbidden Orchard",21302);PutRfx(s,"Forbidden Orchard",21303);
    ManaCost bill;bill.blue=2;
    GameState copy=s;
    CHECK_FALSE(RitualTapAheadIntoFloat(copy,3,&bill,LiteralManaTapPins({{21301,Color::Red}})));
    CHECK(boardid::BoardsEqual(copy,s));
    CHECK_FALSE(RitualTapAheadIntoFloat(copy,3,&bill,LiteralManaTapPins({{21302,Color::Red},{21302,Color::Blue}})));
    CHECK(boardid::BoardsEqual(copy,s));
    // Two full-rainbow sources fixed red cannot pay UU, and the lone Monastery
    // is only one blue source. Its speculative tap and both Spirits roll back.
    HandRfx(s,"Reality Spasm",21310);
    TurnSolver::Plan p;p.land_decided=true;p.searched_order=true;
    Action a=HandCastRfx(s,"Reality Spasm");a.chosen_x=3;
    a.ritual_taps=LiteralManaTapPins({{21302,Color::Red},{21303,Color::Red}});p.actions={a};
    GameState failed=s;TurnSolver::ApplyPlan(failed,p,false);
    CHECK(GyCount(failed,0,"Reality Spasm")==0);
    CHECK(failed.next_token_number==s.next_token_number);
    CHECK(failed.floating_mana==s.floating_mana);
    for(int number:{21301,21302,21303}) { REQUIRE(Find(failed,number));CHECK_FALSE(Find(failed,number)->tapped); }
}

TEST_CASE("Spasm literal float: unpinned payment fallback agrees in live and rollout")
{
    GameState s=ArmedState();s.phase=Phase::PostCombatMain;s.uses_second_main=true;
    s.players[0].lands_played_this_turn=1;
    PutRfx(s,"Hinata, Dawn-Crowned",21400);
    for(int i=0;i<4;++i) { PutRfx(s,"Forbidden Orchard",21410+i).tapped=i==0; }
    HandRfx(s,"Reality Spasm",21420);
    TurnSolver::Plan p;p.land_decided=true;p.searched_order=true;
    Action a=HandCastRfx(s,"Reality Spasm");a.chosen_x=4;p.actions={a};
    GameState rollout=s;TurnSolver::Plan recorded=p;
    TurnSolver::ApplyPlanWithRecordsForTest(rollout,recorded,false);ReturnStagedFromHand(rollout);
    GameState live=s;AIEngine e(MulliganProfile::DefaultProfile(),3,20);e.SetSearchPostCombat(true);
    MtgTestSeam::CommitPhasePlan(e,recorded,false);e.TakeTurn(live,false,ResolveStackRfx);
    CHECK(GyCount(rollout,0,"Reality Spasm")==1);
    CHECK(rollout.floating_mana.Total()==1);CHECK(rollout.floating_mana.wild==0);
    CHECK(boardid::BoardsEqual(rollout,live));
}

TEST_CASE("Spasm literal float: energy sources remain for the real payer")
{
    GameState s = ArmedState(); s.phase = Phase::PostCombatMain;
    s.uses_second_main = true; s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Hinata, Dawn-Crowned", 21500);
    PutRfx(s, "Aether Hub", 21510); PutRfx(s, "Aether Hub", 21511);
    s.players[0].energy_counters = 2;
    HandRfx(s, "Reality Spasm", 21520);
    // A Hub's colored activation has a real energy cost. Tap-ahead must leave
    // it to the ordinary payer rather than treating it as a free rainbow.
    CHECK(RitualLiteralSources(s).empty());
    ManaCost bill; bill.blue = 2;
    GameState ahead = s;
    REQUIRE(RitualTapAheadIntoFloat(ahead, 2, &bill));
    CHECK(ahead.floating_mana.Total() == 0);
    CHECK(ahead.players[0].energy_counters == 2);
    REQUIRE(Find(ahead, 21510)); REQUIRE(Find(ahead, 21511));
    CHECK_FALSE(Find(ahead, 21510)->tapped); CHECK_FALSE(Find(ahead, 21511)->tapped);
    TurnSolver::Plan p; p.land_decided = true; p.searched_order = true;
    Action a = HandCastRfx(s, "Reality Spasm"); a.chosen_x = 2; p.actions = {a};
    CHECK(TurnSolver::OrderPaysSequentially(s, p.actions, {0}));
    GameState rollout = s; TurnSolver::Plan recorded = p;
    TurnSolver::ApplyPlanWithRecordsForTest(rollout, recorded, false);
    ReturnStagedFromHand(rollout);
    GameState live = s; AIEngine e(MulliganProfile::DefaultProfile(), 3, 20);
    e.SetSearchPostCombat(true); MtgTestSeam::CommitPhasePlan(e, recorded, false);
    e.TakeTurn(live, false, ResolveStackRfx);
    CHECK(GyCount(rollout, 0, "Reality Spasm") == 1);
    CHECK(rollout.players[0].energy_counters == 0);
    CHECK(rollout.floating_mana.Total() == 0);
    CHECK(boardid::BoardsEqual(rollout, live));
}

TEST_CASE("Spasm literal float: restricted and counter activations stay with the payer")
{
    for (const char* name : {"Ancient Ziggurat", "Gemstone Mine", "Tendo Ice Bridge",
                            "Vivid Creek", "Verdant Catacombs", "Accomplished Alchemist"})
    {
        CAPTURE(name);
        GameState s = ArmedState(); s.phase = Phase::PostCombatMain;
        Permanent& source = PutRfx(s, name, 21600);
        if (DefRfx(name).params.enters_with_mana_counters > 0) { source.charge_counters = 2; }
        CHECK(RitualLiteralSources(s).empty());
        GameState ahead = s; ManaCost bill; bill.blue = 2;
        REQUIRE(RitualTapAheadIntoFloat(ahead, 1, &bill));
        REQUIRE(Find(ahead, 21600));
        CHECK_FALSE(Find(ahead, 21600)->tapped);
        CHECK(ahead.floating_mana.Total() == 0);
        CHECK(Find(ahead, 21600)->charge_counters == source.charge_counters);
    }
    GameState restricted = ArmedState(); restricted.phase = Phase::PostCombatMain;
    PutRfx(restricted, "Hinata, Dawn-Crowned", 21610);
    PutRfx(restricted, "Ancient Ziggurat", 21611); PutRfx(restricted, "Ancient Ziggurat", 21612);
    HandRfx(restricted, "Reality Spasm", 21620);
    Action a = HandCastRfx(restricted, "Reality Spasm"); a.chosen_x = 2;
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(restricted, {a}, {0}));
}

TEST_CASE("Spasm literal float: mining counters and sacrifice are paid normally")
{
    GameState s = ArmedState(); s.phase = Phase::PostCombatMain;
    s.uses_second_main = true; s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Hinata, Dawn-Crowned", 21700);
    PutRfx(s, "Gemstone Mine", 21710).charge_counters = 1;
    PutRfx(s, "Gemstone Mine", 21711).charge_counters = 1;
    HandRfx(s, "Reality Spasm", 21720);
    TurnSolver::Plan p; p.land_decided = true; p.searched_order = true;
    Action a = HandCastRfx(s, "Reality Spasm"); a.chosen_x = 2; p.actions = {a};
    CHECK(TurnSolver::OrderPaysSequentially(s, p.actions, {0}));
    GameState rollout = s; TurnSolver::Plan recorded = p;
    TurnSolver::ApplyPlanWithRecordsForTest(rollout, recorded, false); ReturnStagedFromHand(rollout);
    GameState live = s; AIEngine e(MulliganProfile::DefaultProfile(), 3, 20);
    e.SetSearchPostCombat(true); MtgTestSeam::CommitPhasePlan(e, recorded, false);
    // Exhausting a Mine makes the post-resolution SBA observable. Use the real
    // resolver, including its depletion sacrifice, rather than the bare effect
    // resolver used by fixtures that have no state-based actions.
    GameEngine game(e);
    e.TakeTurn(live, false, [&](GameState& state) { MtgTestSeam::GeResolveStack(game, state); });
    CHECK(GyCount(rollout, 0, "Reality Spasm") == 1);
    CHECK(GyCount(rollout, 0, "Gemstone Mine") == 2);
    CHECK(Find(rollout, 21710) == nullptr); CHECK(Find(rollout, 21711) == nullptr);
    CHECK(rollout.floating_mana.Total() == 0);
    CHECK(GyCount(live, 0, "Reality Spasm") == 1);
    CHECK(GyCount(live, 0, "Gemstone Mine") == 2);
    CHECK(Find(live, 21710) == nullptr); CHECK(Find(live, 21711) == nullptr);
    CHECK(live.floating_mana.Total() == 0);
    CHECK(boardid::BoardsEqual(rollout, live));
}

TEST_CASE("Spasm literal float: color frontiers belong to setup derivation")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    static const HinataProvider provider;
    GameState s = ArmedState(); s.phase = Phase::PostCombatMain; s.m_provider = &provider;
    PutRfx(s, "Hinata, Dawn-Crowned", 21800);
    for (int i = 0; i < 4; ++i) { PutRfx(s, "Forbidden Orchard", 21810 + i).tapped = i == 0; }
    PutRfx(s, "Island", 21815); PutRfx(s, "Island", 21816);
    HandRfx(s, "Reality Spasm", 21820); HandRfx(s, "Soulfire Eruption", 21821);
    for (int enabled : {0, 1})
    {
        heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = enabled;
        const auto legal = TurnSolver::CollectActionsForTest(s, false);
        int ordinary = 0;
        for (const Action& a : legal)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name != "Reality Spasm") { continue; }
            ++ordinary; CHECK_FALSE(a.ritual_taps);
        }
        CHECK(ordinary == 1);
        std::vector<Action> setup;
        provider.AutomaticOrchardSetupActions(s, false, legal, setup);
        if (enabled == 0) { CHECK(setup.empty()); continue; }
        REQUIRE(setup.size() > 1);
        bool red = false, blue = false;
        for (const Action& a : setup)
        {
            REQUIRE(a.ritual_taps);
            CHECK(std::any_of(a.ritual_taps.value->begin(), a.ritual_taps.value->end(),
                [](const LiteralManaTap& tap) { return tap.source_number == 21810; }));
            for (const auto& tap : *a.ritual_taps.value)
            { red = red || tap.color == Color::Red; blue = blue || tap.color == Color::Blue; }
        }
        CHECK(blue); CHECK(red);
        std::vector<Action> entry_setup;
        provider.AutomaticOrchardSetupActions(s, false, legal, entry_setup, true);
        REQUIRE_FALSE(entry_setup.empty());
        CHECK(entry_setup.size() < setup.size());
        for (const Action& a : entry_setup)
        {
            REQUIRE(a.ritual_taps);
            CHECK(std::none_of(a.ritual_taps.value->begin(), a.ritual_taps.value->end(),
                [](const LiteralManaTap& tap) { return tap.source_number == 21810; }));
        }
    }
}

TEST_CASE("Spasm literal float: first setup cannot borrow blue from its own untap")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1;
    static const HinataProvider provider;
    GameState s = ArmedState(); s.phase = Phase::PostCombatMain; s.m_provider = &provider;
    PutRfx(s, "Hinata, Dawn-Crowned", 21900);
    PutRfx(s, "Forbidden Orchard", 21910).tapped = true;
    PutRfx(s, "Island", 21911).tapped = true;
    PutRfx(s, "Sol Ring", 21912);
    HandRfx(s, "Reality Spasm", 21920); HandRfx(s, "Soulfire Eruption", 21921);
    const auto legal = TurnSolver::CollectActionsForTest(s, false);
    REQUIRE(std::any_of(legal.begin(), legal.end(),
        [](const Action& a) { return a.card_name == "Reality Spasm"; }));
    std::vector<Action> setup;
    provider.AutomaticOrchardSetupActions(s, false, legal, setup, true);
    CHECK(setup.empty());
    // A nonempty cumulative HEAD can be repaid differently when extended.
    // Its extension must not inherit an entry-only impossibility conclusion.
    provider.AutomaticOrchardSetupActions(s, false, legal, setup, false);
    CHECK_FALSE(setup.empty());
    s.floating_mana.blue = 1;
    provider.AutomaticOrchardSetupActions(s, false, legal, setup, true);
    CHECK(setup.empty());
    s.floating_mana.blue = 2;
    provider.AutomaticOrchardSetupActions(s, false, legal, setup, true);
    CHECK_FALSE(setup.empty());

    GameState one_blue = s; one_blue.floating_mana.blue = 0;
    for (Permanent& p : one_blue.battlefield)
    { if (p.card.m_number == 21911) { p.tapped = false; } }
    provider.AutomaticOrchardSetupActions(one_blue, false, legal, setup, true);
    CHECK(setup.empty()); // One ready Island still cannot pay UU before untap.
    one_blue.floating_mana.blue = 1;
    provider.AutomaticOrchardSetupActions(one_blue, false, legal, setup, true);
    CHECK_FALSE(setup.empty());

    GameState filter = s; filter.floating_mana.blue = 0;
    PutRfx(filter, "Cascade Bluffs", 21913);
    provider.AutomaticOrchardSetupActions(filter, false, legal, setup, true);
    // Credit gross output two, not net one; ignoring the absent feeder is an
    // intentional over-count, so this necessary gate must retain the recipe.
    CHECK_FALSE(setup.empty());
}

TEST_CASE("Spasm literal float: first full-source recipe must fund UU before untap")
{
    const auto saved = heurarm::t_arm;
    struct Restore { heurarm::Arm saved; ~Restore() { heurarm::t_arm = saved; } } restore{saved};
    heurarm::t_arm[heurarm::HINATA_PAYOFF_ORCHARD_PREP] = 1;
    static const HinataProvider provider;
    GameState s = ArmedState(); s.phase = Phase::PostCombatMain; s.m_provider = &provider;
    PutRfx(s, "Hinata, Dawn-Crowned", 21930);
    PutRfx(s, "Forbidden Orchard", 21931); PutRfx(s, "Forbidden Orchard", 21932);
    PutRfx(s, "Island", 21933).tapped = true;
    PutRfx(s, "Sol Ring", 21934).tapped = true;
    HandRfx(s, "Reality Spasm", 21940); HandRfx(s, "Soulfire Eruption", 21941);
    auto legal = TurnSolver::CollectActionsForTest(s, false);
    std::vector<Action> high;
    provider.AutomaticOrchardSetupActions(s, false, legal, high, true);
    REQUIRE(high.size() == 1);
    REQUIRE(high.front().chosen_x == 4);
    REQUIRE(high.front().ritual_taps);
    CHECK(std::all_of(high.front().ritual_taps->begin(), high.front().ritual_taps->end(),
        [](const LiteralManaTap& tap) { return tap.color == Color::Blue; }));
    CHECK(TurnSolver::OrderPaysSequentially(s, {high.front()}, {0}));

    for (Action& a : legal)
    { if (a.card_name == "Reality Spasm") { a.chosen_x = 1; } }
    std::vector<Action> low;
    provider.AutomaticOrchardSetupActions(s, false, legal, low, true);
    const auto rr = std::find_if(low.begin(), low.end(), [](const Action& a)
    {
        return a.ritual_taps && a.ritual_taps->size() == 2
            && std::all_of(a.ritual_taps->begin(), a.ritual_taps->end(),
                [](const LiteralManaTap& tap) { return tap.color == Color::Red; });
    });
    REQUIRE(rr != low.end());
    // Two sources are already tapped: X1 does not use either recipe face,
    // so the ordinary payer can tap both ready Orchards for the required UU.
    CHECK(TurnSolver::OrderPaysSequentially(s, {*rr}, {0}));
    Action impossible = *rr; impossible.chosen_x = 4;
    CHECK_FALSE(TurnSolver::OrderPaysSequentially(s, {impossible}, {0}));

    s.floating_mana.blue = 2;
    legal = TurnSolver::CollectActionsForTest(s, false);
    provider.AutomaticOrchardSetupActions(s, false, legal, high, true);
    CHECK(std::any_of(high.begin(), high.end(), [](const Action& a)
    {
        return a.ritual_taps && a.ritual_taps->size() == 2
            && std::all_of(a.ritual_taps->begin(), a.ritual_taps->end(),
                [](const LiteralManaTap& tap) { return tap.color == Color::Red; });
    }));
}

namespace
{
GameState CgUpkeepResponseRfx(int creatures = 3, int opposing_life = 20)
{
    EnsureCardsRfx();
    static const CreatureGivingProvider provider;
    GameState s; s.m_provider = &provider; s.phase = Phase::Beginning; s.step = Step::Upkeep;
    s.active_player_index = 0; s.turn_number = 4; s.deck_has_sac_tutor = true;
    s.players[0].life = 20; s.players[1].life = opposing_life;
    PutRfx(s, "Defense of the Heart", 22000);
    PutRfx(s, "Forbidden Orchard", 22001); PutRfx(s, "Forbidden Orchard", 22002);
    for (int i = 0; i < creatures; ++i)
    { TokenRfx(s, 22100 + i, 1, 1, 1, "Spirit").def_absent = true; }
    for (int i = 0; i < 2; ++i)
    { Card c = DefRfx("Massacre Wurm").card; c.m_number = 22200 + i; s.players[0].library.push_back(c); }
    BeginUpkeepSacTutor(s);
    return s;
}
}

TEST_CASE("DotH upkeep response: already eligible double Wurm gets real Orchard taps")
{
    GameState s = CgUpkeepResponseRfx();
    REQUIRE(s.upkeep_sac_tutor_triggers.size() == 1);
    GameState live = s;
    AIEngine ai(MulliganProfile::DefaultProfile(), 3, 20); GameEngine game(ai);
    MtgTestSeam::GeUpkeepStep(game, live);
    CHECK(OpponentHasLost(live)); CHECK_FALSE(live.ActivePlayer().HasLost());
    CHECK(Find(live, 22001)->tapped); CHECK(Find(live, 22002)->tapped);
    CHECK(live.floating_mana.blue == 2); CHECK(live.floating_mana.wild == 0);
    CHECK(Find(live, 22200) != nullptr); CHECK(Find(live, 22201) != nullptr);
    PerformUpkeepSacTutor(s);
    CHECK(OpponentHasLost(s)); CHECK_FALSE(s.ActivePlayer().HasLost());
    REQUIRE(Find(s, 22001)); REQUIRE(Find(s, 22002));
    CHECK(Find(s, 22001)->tapped); CHECK(Find(s, 22002)->tapped);
    CHECK(s.floating_mana.blue == 2); CHECK(s.floating_mana.wild == 0);
    CHECK(GyCount(s, 0, "Defense of the Heart") == 1);
    CHECK(Find(s, 22200) != nullptr); CHECK(Find(s, 22201) != nullptr);
    CHECK(s.upkeep_sac_tutor_triggers.empty());
}

TEST_CASE("DotH upkeep response: gifts cannot create a missed beginning trigger")
{
    GameState s = CgUpkeepResponseRfx(2);
    REQUIRE(s.upkeep_sac_tutor_triggers.empty());
    for (int i = 0; i < 2; ++i) { CreateToken(s, 1, 1, 1, std::vector<std::string>{"Spirit"}); }
    PerformUpkeepSacTutor(s);
    CHECK_FALSE(OpponentHasLost(s));
    CHECK(Find(s, 22000) != nullptr); CHECK(Find(s, 22200) == nullptr);
    CHECK_FALSE(Find(s, 22001)->tapped); CHECK_FALSE(Find(s, 22002)->tapped);
    CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("DotH upkeep response: rejected preview preserves mana and resolves once")
{
    GameState s = CgUpkeepResponseRfx(3, 40);
    PerformUpkeepSacTutor(s);
    CHECK(s.players[1].life == 28); // three real bodies, both Wurms see every death
    CHECK_FALSE(Find(s, 22001)->tapped); CHECK_FALSE(Find(s, 22002)->tapped);
    CHECK(s.floating_mana.Total() == 0);
    CHECK(GyCount(s, 0, "Defense of the Heart") == 1);
    CHECK(Find(s, 22200) != nullptr); CHECK(Find(s, 22201) != nullptr);
}

TEST_CASE("DotH upkeep response: foreign metadata keeps the legacy resolution")
{
    GameState s = CgUpkeepResponseRfx();
    const auto orchard = std::find_if(s.battlefield.begin(), s.battlefield.end(),
        [](const Permanent& p) { return p.card.m_number == 22001; });
    REQUIRE(orchard != s.battlefield.end());
    orchard->temp_power_bonus = 1;
    PerformUpkeepSacTutor(s);
    CHECK(s.players[1].life == 8);
    CHECK_FALSE(Find(s, 22001)->tapped); CHECK_FALSE(Find(s, 22002)->tapped);
    CHECK(s.floating_mana.Total() == 0);
}

TEST_CASE("DotH upkeep response: Priest lethal stops before sacrifice or search")
{
    GameState s = CgUpkeepResponseRfx(3, 1);
    PutRfx(s, "Suture Priest", 22300);
    PerformUpkeepSacTutor(s);
    CHECK(OpponentHasLost(s)); CHECK(Find(s, 22000) != nullptr);
    CHECK(GyCount(s, 0, "Defense of the Heart") == 0);
    CHECK(Find(s, 22200) == nullptr); CHECK(Find(s, 22201) == nullptr);
    CHECK(s.floating_mana.blue == 1);
    CHECK(Find(s, 22001)->tapped); CHECK_FALSE(Find(s, 22002)->tapped);
}

namespace
{
struct CgResponseOutcome { int rank; int taps; int opp_life; bool resolved; };
// Every rank of ordinal 0's flattened menu, each on its own copy (the boundary fan's walk, by hand).
std::vector<CgResponseOutcome> CgResponseWalk(const GameState& base)
{
    int size = 0;
    {
        GameState probe = base;
        DothProbeScope scope;
        PerformUpkeepSacTutor(probe);
        size = scope.Read().size[0];
    }
    std::vector<CgResponseOutcome> out;
    for (int r = 0; r < size; ++r)
    {
        GameState s = base;
        s.scripted_doth_put = DothPinPack(1, &r);
        PerformUpkeepSacTutor(s);
        int taps = 0;
        for (const Permanent& p : s.battlefield)
        { taps += p.card.m_name == "Forbidden Orchard" && p.tapped; }
        out.push_back({r, taps, s.players[1].life, Find(s, 22000) == nullptr});
    }
    return out;
}
}

TEST_CASE("DotH upkeep response: a nonlethal Orchard response is a searched rank")
{
    // Three bodies, opponent at 40: no immediate win, so the provider's default declines (28).
    // Tapping in response adds a body each Wurm kills: one Orchard -> 24, both -> 20.
    const GameState base = CgUpkeepResponseRfx(3, 40);
    const auto walk = CgResponseWalk(base);
    REQUIRE(walk.size() >= 3);
    CHECK(walk[0].taps == 0); CHECK(walk[0].opp_life == 28); CHECK(walk[0].resolved);
    bool one = false, two = false;
    for (const auto& o : walk)
    {
        CHECK(o.resolved);
        CHECK(o.taps <= 2);
        if (o.taps == 1 && o.opp_life == 24) { one = true; }
        if (o.taps == 2 && o.opp_life == 20) { two = true; }
    }
    CHECK(one); CHECK(two);
}

TEST_CASE("DotH upkeep response: a response can repair the resolution-time recheck")
{
    // The trigger was put on the stack with three opposing creatures; one is gone before it resolves.
    GameState base = CgUpkeepResponseRfx(3, 40);
    REQUIRE(base.upkeep_sac_tutor_triggers.size() == 1);
    base.battlefield.erase(std::find_if(base.battlefield.begin(), base.battlefield.end(),
        [](const Permanent& p) { return p.card.m_number == 22100; }));
    {
        GameState s = base;   // unpinned (the playout policy): the recheck fails, nothing is tapped
        PerformUpkeepSacTutor(s);
        CHECK(Find(s, 22000) != nullptr);
        CHECK_FALSE(Find(s, 22001)->tapped); CHECK_FALSE(Find(s, 22002)->tapped);
    }
    const auto walk = CgResponseWalk(base);
    REQUIRE(walk.size() >= 2);
    CHECK_FALSE(walk[0].resolved); CHECK(walk[0].taps == 0);
    bool repaired = false;
    for (const auto& o : walk)
    {
        if (o.rank == 0) { continue; }
        CHECK(o.resolved); CHECK(o.taps >= 1);
        if (o.taps == 1 && o.opp_life == 28) { repaired = true; }   // 2 + 1 Spirit, each killed by both Wurms
    }
    CHECK(repaired);
}

// ---- Creature Giving: the ANY-COLOUR Orchard tap and the cross-route duplicate fold (2026-12-13) ---------------
// DecisionProvider::OrchardTapFloatsAnyColour (Creature Giving): a searched pre-cast Orchard tap is ONE action per
// Orchard, face '*', whose mana floats as `wild` (the payer picks its colour when it is spent). And
// EnumeratePlansCore drops a collection-route plan that is the same line as a selected-route plan.
namespace
{
const CreatureGivingProvider& CgP() { static const CreatureGivingProvider p; return p; }
GameState CgOrchardBoard()
{
    GameState s = ArmedState();
    s.m_provider = &CgP();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 23001);
    PutRfx(s, "Forest", 23002);
    PutRfx(s, "Suture Priest", 23003);   // a drain watcher of ours: the reader fold admits every Orchard tap
    HandRfx(s, "Birds of Paradise", 23010);
    HandRfx(s, "Soul Warden", 23011);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Forest").card; m.m_number = 23030 + i; s.players[0].library.push_back(m); }
    return s;
}
int OppCreatures(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("CG Orchard: the any-colour tap floats ONE wild unit and makes the opponent's Spirit")
{
    GameState s = CgOrchardBoard();
    const int wild0 = s.floating_mana.wild;
    REQUIRE(ApplyKruphixBankTap(s, 23001, '*'));
    CHECK(s.floating_mana.wild == wild0 + 1);
    CHECK(s.floating_mana.white == 0);
    CHECK(OppCreatures(s) == 1);
    CHECK(Find(s, 23001)->tapped);
    // '*' is the Orchard's face only: a Forest has no any-colour tap.
    GameState f = CgOrchardBoard();
    CHECK_FALSE(ApplyKruphixBankTap(f, 23002, '*'));
}

namespace {
struct SameStateArm   // pins MTG_ORCHARD_TAP_SAME_STATE for one scope
{
    std::int8_t saved;
    explicit SameStateArm(int v) : saved(heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE])
    { heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = static_cast<std::int8_t>(v); }
    ~SameStateArm() { heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = saved; }
};
}   // namespace

TEST_CASE("CG Orchard: one tap action per Orchard (face '*'); {tap, Birds, Soul Warden} offered and lockstep")
{
    // The same-state fold (below) drops this explicit-tap plan for its bare twin; pinned off to test the tap's lockstep.
    SameStateArm off(0);
    const GameState initial = CgOrchardBoard();
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    int both = 0;
    for (const auto& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (TurnSolver::IsOrchardPreCastTap(a)) { CHECK(a.chosen_float_color.str() == "*"); }
        }
        if (!TapsOrchard(p) || !CastsRfx(p, "Birds of Paradise") || !CastsRfx(p, "Soul Warden")) { continue; }
        GameState roll = initial;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState exec = initial;
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        eng.TakeTurn(exec, true, ResolveStackRfx);
        for (const GameState* g : { &roll, &exec })
        {
            CHECK(g->players[0].hand.empty());   // Birds ({G}) and Soul Warden ({W}) off Forest + the wild unit
            CHECK(OppCreatures(*g) == 1);         // exactly one Spirit
        }
        ++both;
    }
    CHECK(both >= 1);
}

TEST_CASE("CG Orchard: an explicit tap the payer would make anyway is folded into the bare plan (same board)")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    // {tap Orchard, Birds, Soul Warden} and {Birds, Soul Warden}: Soul Warden's {W} can come only from the Orchard, so
    // the bare plan's payer taps it and its Spirit enters while the Warden is on the stack, exactly as the pre-tap's
    // Spirit enters before it. Fold OFF: both are offered and reach equal boards. Fold ON: only the bare plan remains.
    const GameState initial = CgOrchardBoard();
    auto find = [](const std::vector<TurnSolver::Plan>& ps, bool tap) -> const TurnSolver::Plan*
    {
        for (const auto& p : ps)
        {
            if (TapsOrchard(p) != tap || p.actions.size() != (tap ? 3u : 2u)) { continue; }
            if (CastsRfx(p, "Birds of Paradise") && CastsRfx(p, "Soul Warden")) { return &p; }
        }
        return nullptr;
    };
    std::vector<TurnSolver::Plan> unfolded, folded;
    { SameStateArm off(0); unfolded = TurnSolver::EnumerateMainPlans(initial, true); }
    { SameStateArm on(1);  folded   = TurnSolver::EnumerateMainPlans(initial, true); }
    const TurnSolver::Plan* tap_u = find(unfolded, true);
    const TurnSolver::Plan* bare_u = find(unfolded, false);
    REQUIRE(tap_u != nullptr);
    REQUIRE(bare_u != nullptr);
    GameState a = initial, b = initial;
    TurnSolver::ApplyPlan(a, *tap_u, true);
    TurnSolver::ApplyPlan(b, *bare_u, true);
    CHECK(OppCreatures(a) == 1);
    CHECK(OppCreatures(b) == 1);
    CHECK(a.players[0].hand.empty());
    CHECK(b.players[0].hand.empty());
    CHECK(find(folded, true) == nullptr);
    CHECK(find(folded, false) != nullptr);
    CHECK(folded.size() < unfolded.size());
    // A plan without taps is never dropped (the idle plan, "do nothing", included).
    auto untapped = [](const std::vector<TurnSolver::Plan>& ps)
    { return std::count_if(ps.begin(), ps.end(), [](const TurnSolver::Plan& p) { return !TapsOrchard(p); }); };
    CHECK(untapped(folded) == untapped(unfolded));
}

TEST_CASE("CG Orchard: no collection-route plan duplicates a selected-route plan")
{
    const GameState initial = CgOrchardBoard();
    const auto plans = TurnSolver::EnumerateMainPlans(initial, true);
    auto norm = [](const TurnSolver::Plan& p)
    {
        TurnSolver::Plan n = p;
        n.orchard_collection_prefix.value.reset();
        n.value = 0;
        std::stable_partition(n.actions.begin(), n.actions.end(), TurnSolver::IsOrchardPreCastTap);
        return n;
    };
    int collected = 0, dups = 0;
    for (const auto& c : plans)
    {
        if (!c.orchard_collection_prefix) { continue; }
        ++collected;
        const TurnSolver::Plan nc = norm(c);
        for (const auto& o : plans)
        {
            if (o.orchard_collection_prefix || !TapsOrchard(o)) { continue; }
            if (norm(o) == nc) { ++dups; }
        }
    }
    CHECK(dups == 0);
    INFO("collection-route plans kept: " << collected);
}

TEST_CASE("CG Orchard: tap read capacity admits one tap per land-leaving reader, every tap under a drain watcher")
{
    // ORCHARD TAP READ CAPACITY (TurnSolver.cpp / DecisionProviders.cpp, a sound fold, DEFAULT ON): Crop Rotation
    // sacrifices ONE land, so of two pre-cast Orchard taps at most one is read; the other Spirit comes at the
    // last-priority tap anyway. {tap A, tap B, Crop Rotation} is dominated by {tap A, Crop Rotation} and its twin.
    GameState s = ArmedState();
    s.m_provider = &CgP();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 23101);
    PutRfx(s, "Forbidden Orchard", 23102);
    PutRfx(s, "Forest", 23103);
    PutRfx(s, "Forest", 23104);
    HandRfx(s, "Crop Rotation", 23110);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Forest").card; m.m_number = 23130 + i; s.players[0].library.push_back(m); }
    const DecisionProvider& prov = CgP();
    Action cr = HandCastRfx(s, "Crop Rotation");
    CHECK(prov.OrchardTapReadCapacity(s, {}) == 0);
    CHECK(prov.OrchardTapReadCapacity(s, {&cr}) == 1);
    CHECK(prov.OrchardTapReadCapacityAny(s) == 1);
    const std::vector<Action> cands{OrchardTapRfx(23101, '*'), OrchardTapRfx(23102, '*'), cr};
    CHECK(prov.SelectedPrefixActionsAllowed(s, cands, {0, 2}, true));
    CHECK(prov.SelectedPrefixActionsAllowed(s, cands, {1, 2}, true));
    CHECK_FALSE(prov.SelectedPrefixActionsAllowed(s, cands, {0, 1, 2}, true));
    CHECK_FALSE(prov.SelectedPrefixActionsAllowed(s, cands, {0}, true));
    CHECK(prov.SelectedPrefixActionsAllowed(s, cands, {2}, true));

    // The menu: no plan carries two Orchard taps; a one-tap Crop Rotation plan survives.
    const auto plans = TurnSolver::EnumerateMainPlans(s, true);
    int one_tap_cr = 0;
    std::set<int> tapped_ids;
    for (const auto& p : plans)
    {
        int taps = 0;
        for (const Action& a : p.actions)
        { if (TurnSolver::IsOrchardPreCastTap(a)) { ++taps; tapped_ids.insert(a.sac_source_id); } }
        CHECK(taps <= 1);
        if (taps == 1 && CastsRfx(p, "Crop Rotation")) { ++one_tap_cr; }
    }
    CHECK(one_tap_cr >= 1);
    // The collection walk folds twins; the selected route deliberately keeps both because payment can
    // distinguish them on other boards. This test checks read capacity, not the disabled selected-route fold.
    CHECK(tapped_ids.count(23101) == 1);
    CHECK(tapped_ids.count(23102) == 1);

    // A drain watcher of ours reads every Spirit: capacity is unbounded and both taps are admitted.
    GameState w = s;
    PutRfx(w, "Suture Priest", 23105);
    CHECK(prov.OrchardTapReadCapacity(w, {}) == std::numeric_limits<int>::max());
    CHECK(prov.SelectedPrefixActionsAllowed(w, cands, {0, 1}, true));

    // Every other provider leaves the capacity unbounded (the fold is inert there).
    static const GenericProvider base;
    CHECK(base.OrchardTapReadCapacity(s, {}) == std::numeric_limits<int>::max());
    CHECK(base.OrchardTapReadCapacityAny(s) == std::numeric_limits<int>::max());
}

TEST_CASE("CG Orchard: twin Orchards fold to the oldest copy in the collection walk; non-twins keep both")
{
    // TWIN ORCHARD FOLD (MTG_ORCHARD_TWIN_FOLD, TurnSolver.cpp OrchardTwinTag; a sound identity fold, DEFAULT ON).
    // Under a drain watcher every Spirit is read, so one- and two-tap plans are all admitted: with twin Orchards the
    // collection walk holds {23101} and {23101, 23102} but never {23102} alone (its mirror). Make them differ and
    // both single-tap walk lines come back. The selected route retains both single taps under its default-OFF fold.
    // Both routes, each on its own: the collection walk (taps first, tail collected after) and the search's selected
    // odometer (SelectedOrchardTwinNonCanonical: the canonical-prefix rule for twin taps, which the odometer otherwise
    // applies only under MTG_FOLD_SEARCH_ODO / a deck opt-in).
    auto tap_sets_route = [](const GameState& b, bool walk)
    {
        std::set<std::set<int>> out;
        for (const auto& p : TurnSolver::EnumerateMainPlans(b, true))
        {
            if (static_cast<bool>(p.orchard_collection_prefix) != walk) { continue; }
            std::set<int> ids;
            for (const Action& a : p.actions) { if (TurnSolver::IsOrchardPreCastTap(a)) { ids.insert(a.sac_source_id); } }
            if (!ids.empty()) { out.insert(ids); }
        }
        return out;
    };
    // Presence is checked over BOTH routes: the cross-route dedup drops the walk's copy of a line the selected route
    // already offers (identical up to the cached Action::def), so a tap set may live in either route.
    auto tap_sets = [&tap_sets_route](const GameState& b)
    { auto u = tap_sets_route(b, true); const auto v = tap_sets_route(b, false); u.insert(v.begin(), v.end()); return u; };
    auto sel_sets = [&tap_sets_route](const GameState& b) { return tap_sets_route(b, false); };
    GameState s = ArmedState();
    s.m_provider = &CgP();
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 23101);
    PutRfx(s, "Forbidden Orchard", 23102);
    PutRfx(s, "Forest", 23103);
    PutRfx(s, "Suture Priest", 23105);
    HandRfx(s, "Crop Rotation", 23110);
    for (int i = 0; i < 10; ++i)
    { Card m = DefRfx("Forest").card; m.m_number = 23130 + i; s.players[0].library.push_back(m); }
    const auto twins = tap_sets(s);
    CHECK(twins.count(std::set<int>{23101}) == 1);
    CHECK(twins.count(std::set<int>{23101, 23102}) == 1);
    CHECK(tap_sets_route(s, true).count(std::set<int>{23102}) == 0);   // the walk folds the younger twin
    // The selected route's twin fold is DEFAULT OFF (MTG_ORCHARD_TWIN_FOLD_SELECTED: it fails VERIFY, the payer is not
    // symmetric in the twins), so that route offers the younger twin's tap as well.
    const auto twins_sel = sel_sets(s);
    CHECK(twins_sel.count(std::set<int>{23101}) == 1);

    GameState d = s;
    for (Permanent& q : d.battlefield) { if (q.card.m_number == 23102) { q.entered_this_turn = true; } }
    const auto distinct = tap_sets(d);
    CHECK(distinct.count(std::set<int>{23101}) == 1);
    CHECK(distinct.count(std::set<int>{23102}) == 1);
    CHECK(distinct.count(std::set<int>{23101, 23102}) == 1);
    const auto distinct_sel = sel_sets(d);
    CHECK(distinct_sel.count(std::set<int>{23101}) == 1);
    CHECK(distinct_sel.count(std::set<int>{23102}) == 1);
}

TEST_CASE("CG Orchard: the lethal end-step tap fires only when the Spirits' drain kills now")
{
    GameState s = CgOrchardBoard();   // Orchard (untapped), Forest, Suture Priest
    s.players[1].life = 1;
    REQUIRE(PerformOrchardLethalEndStepTaps(s));
    CHECK(OpponentHasLost(s));
    CHECK(Find(s, 23001)->tapped);
    GameState alive = CgOrchardBoard();
    alive.players[1].life = 5;
    CHECK_FALSE(PerformOrchardLethalEndStepTaps(alive));
    CHECK_FALSE(Find(alive, 23001)->tapped);   // the final own-end-step sweep follows this lethal-only shortcut
    CHECK(alive.players[1].life == 5);
}

namespace {
GameState CgEndStepOrchardRfx()
{
    static const CreatureGivingProvider provider;
    GameState s = ArmedState();
    s.m_provider = &provider;
    s.phase = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    PutRfx(s, "Forbidden Orchard", 23001);
    PutRfx(s, "Forest", 23002);
    PutRfx(s, "Suture Priest", 23003);
    for (int i = 0; i < 10; ++i)
    { Card c = DefRfx("Forest").card; c.m_number = 23030 + i; s.players[0].library.push_back(c); }
    return s;
}
}

TEST_CASE("CG Orchard: real end step taps every unused Orchard before passing the turn")
{
    const auto end_board = CgEndStepOrchardRfx;
    GameState s = end_board();   // one untapped Orchard, Forest and Suture Priest
    s.players[1].life = 5;            // nonlethal: the early lethal shortcut leaves it alone
    PutRfx(s, "Forbidden Orchard", 23120);
    PutRfx(s, "Forbidden Orchard", 23121).tapped = true; // spent earlier: no second Spirit
    const int next_token = s.next_token_number;
    GameState rollout = s;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    MtgTestSeam::GeEndStep(engine, s);
    CHECK(s.turn_number == 4);
    CHECK(s.players[1].life == 3);
    CHECK(s.next_token_number == next_token + 2);
    CHECK(Find(s, 23001)->tapped);
    CHECK(Find(s, 23120)->tapped);
    CHECK(Find(s, 23121)->tapped);
    // The existing pre-untap backstop cannot mint a second token from these same taps.
    PerformOrchardLastPriorityTaps(s);
    CHECK(s.next_token_number == next_token + 2);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(rollout));
    CHECK(rollout.players[1].life == 3);
    CHECK(rollout.next_token_number == next_token + 2);

    // A beginning-of-end-step untap can make a previously spent Orchard available again. Its new tap
    // belongs after that trigger and still wins THIS turn in both worlds.
    GameState untap = end_board();
    for (Permanent& p : untap.battlefield) { if (p.card.m_number == 23001) { p.tapped = true; } }
    PutRfx(untap, "Wilderness Reclamation", 23122);
    untap.players[1].life = 1;
    GameState untap_rollout = untap;
    MtgTestSeam::GeEndStep(engine, untap);
    CHECK(OpponentHasLost(untap));
    CHECK(untap.turn_number == 4);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(untap_rollout));
    CHECK(OpponentHasLost(untap_rollout));
    CHECK(untap_rollout.turn_number == 4);

    // The own-end-step sweep is a real mana activation: a retainer must keep the Orchard's unused mana.
    GameState bank = end_board();
    PutRfx(bank, "Kruphix, God of Horizons", 23123);
    MtgTestSeam::GeEndStep(engine, bank);
    CHECK(bank.floating_mana.Total() == 1);
    CrossManaBoundary(bank, bank.active_player_index);
    CHECK(bank.floating_mana.colorless == 1);
}

TEST_CASE("CG Orchard: every Reclamation permits one new real tap before the final end-step sweep")
{
    for (int copies : {1, 2})
    {
        INFO("Reclamation copies: " << copies);
        GameState initial = CgEndStepOrchardRfx();
        for (int i = 0; i < copies; ++i) { PutRfx(initial, "Wilderness Reclamation", 23200 + i); }
        initial.players[1].life = copies + 1;  // the early lethal-only shortcut declines
        const int next_token = initial.next_token_number;
        GameState actual = initial, rollout = initial;
        AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
        GameEngine engine(ai);
        MtgTestSeam::GeEndStep(engine, actual);
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(rollout));
        for (const GameState* g : {&actual, &rollout})
        {
            CHECK(OpponentHasLost(*g));
            CHECK(g->turn_number == 4);
            CHECK(g->next_token_number == next_token + copies + 1);
            REQUIRE(Find(*g, 23001) != nullptr);
            CHECK(Find(*g, 23001)->tapped);
        }
        // No intervening untap: the old backstop must not add another Spirit.
        PerformOrchardLastPriorityTaps(actual);
        CHECK(actual.next_token_number == next_token + copies + 1);
    }
}

TEST_CASE("Orchard combined native guards preserve ordinary proof and decline owned contexts")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    GameState initial = ArmedState();
    initial.deck_has_dredge = false;
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 26001);
    HandRfx(initial, "Lightning Bolt", 26002);
    for (int i = 0; i < 4; ++i)
    { Card c = DefRfx("Mountain").card; c.m_number = 26010 + i; initial.players[0].library.push_back(c); }
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions.push_back(HandCastRfx(initial, "Lightning Bolt"));
    const UpkeepResponseScriptRef script(std::make_shared<const UpkeepResponseScript>());
    std::vector<UpkeepResponseChoice> offers;
    bool invalid = false, accepted = false, continuation = false;
    std::vector<std::string> labels{"sentinel"};
    std::vector<PlayEvent> events;
    GameLogger logger(true);
    struct Restore
    {
        UpkeepResponseProbe probe = g_upkeep_response_probe;
        bool paid = g_paid_exile_cast_prompt, real = g_real_resolution;
        const std::vector<std::string>* labels = g_paid_exile_cast_labels;
        int graveyard = g_graveyard_exile_cost_prompt;
        decltype(g_play_event_sink) events = g_play_event_sink;
        decltype(g_reveal_logger) logger = g_reveal_logger;
        ~Restore()
        {
            g_upkeep_response_probe = probe; g_paid_exile_cast_prompt = paid;
            g_paid_exile_cast_labels = labels; g_graveyard_exile_cost_prompt = graveyard;
            g_real_resolution = real; g_play_event_sink = events; g_reveal_logger = logger;
        }
    } restore;
    SUBCASE("ordinary hand proof remains eligible") { accepted = true; }
    SUBCASE("native main continuation") { continuation = true; }
    SUBCASE("probe target without output pointers") { g_upkeep_response_probe.target = &initial; }
    SUBCASE("probe first-offer output without target") { g_upkeep_response_probe.first_offer = &offers; }
    SUBCASE("probe invalid output without target") { g_upkeep_response_probe.invalid = &invalid; }
    SUBCASE("paid exile prompt") { g_paid_exile_cast_prompt = true; }
    SUBCASE("paid exile labels without prompt") { g_paid_exile_cast_labels = &labels; }
    SUBCASE("graveyard exile cost prompt") { g_graveyard_exile_cost_prompt = 26002; }
    SUBCASE("play event observer") { g_play_event_sink = &events; }
    SUBCASE("reveal observer") { g_reveal_logger = &logger; }
    SUBCASE("real resolution") { g_real_resolution = true; }
    SUBCASE("native script") { initial.scripted_upkeep_responses = script; }
    SUBCASE("native cursor without script") { initial.upkeep_response_cursor = 1; }
    SUBCASE("native rules observable") { initial.triad_rules_observable = true; }
    SUBCASE("pending stack") { initial.stack.emplace_back(); }
    SUBCASE("library cast mask") { initial.casting_library_mask = 1; }
    SUBCASE("declared attackers") { initial.declared_attack_priority_numbers.push_back(26001); }
    SUBCASE("waiting attack trigger") { initial.waiting_declared_attack_triggers.emplace_back(); }
    SUBCASE("our pending miracle") { initial.players[0].pending_miracle_card_number = 26002; }
    SUBCASE("other player's pending miracle") { initial.players[1].pending_miracle_card_number = 26002; }
    SUBCASE("plan main preparation") { plan.main_preparation = script; }
    SUBCASE("plan upkeep responses") { plan.upkeep_responses = script; }
    SUBCASE("plan physical exile land") { plan.land_exile_number = 26001; }
    SUBCASE("action main preparation") { plan.actions[0].rec_main_preparation = script; }
    SUBCASE("action physical cast") { plan.actions[0].cast_card_number = 26002; }
    SUBCASE("action library cast") { plan.actions[0].cast_from_top = true; }
    SUBCASE("action free-mana source") { plan.actions[0].free_mana_source_number = 26001; }
    SUBCASE("action physical exile source") { plan.actions[0].exile_cast_source_number = 26002; }
    SUBCASE("action physical exile land") { plan.actions[0].land_exile_number = 26001; }
    SUBCASE("action library land") { plan.actions[0].land_from_top = true; }
    SUBCASE("action graveyard source") { plan.actions[0].gy_cast_source_id = 26002; }
    std::optional<TurnSolver::MainContinuationScope> native;
    if (continuation) { native.emplace(20, true, nullptr); }
    const auto probe = g_upkeep_response_probe;
    const GameState before = initial;
    const auto proof = OrchardIdentityProofForTest(initial, plan, false, 0, false, nullptr);
    CHECK(proof[0] == (accepted ? 1 : 0));
    CHECK(proof[1] == 1);
    if (accepted) { CHECK(proof[2] > 0); }
    else { CHECK(proof[2] == 0); }
    CHECK(boardid::BoardsEqual(before, initial));
    CHECK(g_upkeep_response_probe.target == probe.target);
    CHECK(g_upkeep_response_probe.first_offer == probe.first_offer);
    CHECK(g_upkeep_response_probe.invalid == probe.invalid);
    CHECK(offers.empty());
    CHECK_FALSE(invalid);
    CHECK(events.empty());
    CHECK(labels == std::vector<std::string>{"sentinel"});
}

TEST_CASE("Orchard combined prefix canonicalizers preserve every colour and twin outcome")
{
    RevealLogPause search; // Proofs run in search; real resolution is a guarded foreign context.
    static const GenericProvider generic;
    static const CreatureGivingProvider cg;
    bool any_colour = false;
    SUBCASE("ordinary five-face provider") {}
    SUBCASE("Creature Giving any-colour provider") { any_colour = true; }
    struct Restore
    {
        heurarm::Arm arm = heurarm::t_arm;
        ~Restore() { heurarm::t_arm = arm; TurnSolver::ClearPerGameCaches(); }
    } restore;
    // Isolate the two prefix canonicalizers; selected-source pruning stays off.
    heurarm::t_arm[heurarm::ORCHARD_PREFIX_STATE_FOLD] = 0;
    heurarm::t_arm[heurarm::ORCHARD_ROUTE_DEDUP] = 0;
    heurarm::t_arm[heurarm::ORCHARD_TAP_SAME_STATE] = 0;
    GameState initial = ArmedState();
    initial.deck_has_dredge = false;
    initial.m_provider = any_colour ? static_cast<const DecisionProvider*>(&cg) : &generic;
    initial.phase = Phase::PostCombatMain;
    initial.players[0].lands_played_this_turn = 1;
    PutRfx(initial, "Forbidden Orchard", 26101);
    PutRfx(initial, "Forbidden Orchard", 26102);
    PutRfx(initial, "Suture Priest", 26103); // every Spirit is a reader in the CG domain
    // The collection walk emits prefixes only with a nonempty legal tail.
    HandRfx(initial, "Lightning Bolt", 26104);
    // Demand all five literal faces without adding another castable tail.
    Card colour_reader = DefRfx("Progenitus").card;
    colour_reader.m_number = 26105;
    initial.players[0].library.push_back(colour_reader);
    initial.players[1].life = 40;
    const auto outcomes = [&](int symmetry, int twins)
    {
        heurarm::t_arm[heurarm::ORCHARD_PREFIX_SYMMETRY_FOLD] = static_cast<std::int8_t>(symmetry);
        heurarm::t_arm[heurarm::ORCHARD_TWIN_FOLD] = static_cast<std::int8_t>(twins);
        TurnSolver::ClearPerGameCaches();
        const auto plans = TurnSolver::EnumerateMainPlans(initial, false);
        std::vector<GameState> out;
        for (const auto& plan : plans)
        {
            if (!plan.orchard_collection_prefix) { continue; }
            GameState board = initial;
            TurnSolver::ApplyPlan(board, plan, false);
            out.push_back(std::move(board));
        }
        return out;
    };
    const auto ordered = [](GameState b, bool swap)
    {
        const auto rename = [swap](int n)
        { return swap && n == 26101 ? 26102 : swap && n == 26102 ? 26101 : n; };
        for (Permanent& p : b.battlefield)
        { p.card.m_number = rename(p.card.m_number); p.created_by_number = rename(p.created_by_number); }
        std::stable_sort(b.battlefield.begin(), b.battlefield.end(),
            [](const Permanent& a, const Permanent& c) { return a.card.m_number < c.card.m_number; });
        return b;
    };
    const auto covers = [&](const auto& a, const auto& b)
    {
        for (const GameState& x : a)
        {
            const auto same = ordered(x, false), swapped = ordered(x, true);
            CHECK(std::any_of(b.begin(), b.end(), [&](const GameState& y)
            { const auto other = ordered(y, false);
              return boardid::BoardsEqual(same, other) || boardid::BoardsEqual(swapped, other); }));
        }
    };
    const auto full = outcomes(0, 0);
    REQUIRE_FALSE(full.empty());
    for (const auto [symmetry, twins] : {std::pair{1, 0}, std::pair{0, 1}, std::pair{1, 1}})
    {
        INFO("any_colour=", any_colour, " symmetry=", symmetry, " twins=", twins);
        const auto folded = outcomes(symmetry, twins);
        covers(full, folded);
        covers(folded, full);
        if (symmetry || any_colour) { CHECK(folded.size() < full.size()); }
    }
}
