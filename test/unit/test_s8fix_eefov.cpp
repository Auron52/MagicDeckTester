// SET8 REVIEW, EE SIDE OF CYCLONE vs ENCHANTED EVENING (s8fix-eefov, 2026-12-29; logs/duel/set8-review/Cyclone-EE.md,
// record logs/duel/s8fix-eefov.md):
//   1  S8__EE__Cyclone__01 seq 72: the after-cast window on Unpredictable Cyclone pitched Force of Vigor on two LANDS; the
//      window's leaf plays the rest of Cyclone's turn with no response windows, so a held Force could never meet the cycle.
//      MTG_DUEL_LEAF_CYCLE_FOV (DEFAULT OFF, a playout rule): the leaf's responder destroys the replacer at a replaced cycle.
//   3  S8__EE__Cyclone__00 seq 43-44: the development forecast built no counterfactual for the Cyclone that EE's own
//      Opalescence animates (it read as a creature), so Force of Vigor on it changed nothing in any world.
//      MTG_DUEL_FC_ALT_ANIMATED (DEFAULT ON): the counterfactual test reads the printed card.
//   4  S8__Cyclone__EE__02 seq 99-100: on a non-lethal turn an attack-ready animated Parallax Wave exiled our Sterling Grove
//      and itself (the self-blink reset), forfeiting its attack on an exact win-turn tie. MTG_EE_WAVE_ATTACK_BACK (DEFAULT
//      ON, ORDER only): such a plan is ordered last and behind the idle pass.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <optional>
#include <string>
#include <vector>

namespace duel
{
bool DuelLeafCycleFovForTest(GameState& xs, const GameState& y_st, const CardDefinition& cycled, GameState* y_after);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& EvDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card EvCard(const std::string& name, int number)
{
    Card c = EvDef(name).card;
    c.m_number = number;
    return c;
}

Permanent& EvPut(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = EvCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    if (EvDef(name).params.fading_counters > 0) { p.fade_counters = 4; }
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

bool OnBf(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

bool InHand(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].hand) { if (c.m_number == number) { return true; } }
    return false;
}

Action WaveOn(int source, int victim)
{
    Action a;
    a.kind = Action::Kind::ActivatePermAbility;
    a.ability_mode = Action::AbilityMode::FadeExileCreature;
    a.sac_source_id = source;
    a.sac_victim_id = victim;
    return a;
}

constexpr int kOpal = 26, kWave = 31, kGrove = 38, kPres = 11;
constexpr int kProj = GameState::kDuelProjectionBase;

// S8__Cyclone__EE__02 r7 before seq 99 (EE's own state, player 0): Opalescence animates Parallax Wave #31 (cast r4: a 4/4
// able to attack, four counters) and an old Enchantress's Presence; Sterling Grove was cast this turn. Opponent: lands only.
GameState WaveBoard(bool grove, bool wave_sick = false, bool opal = true, const DecisionProvider* prov = nullptr)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 7;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 16;
    s.players[1].life = 11;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = prov;
    if (opal) { EvPut(s, "Opalescence", kOpal); }
    EvPut(s, "Parallax Wave", kWave, 0, wave_sick);
    EvPut(s, "Enchantress's Presence", kPres);
    if (grove) { EvPut(s, "Sterling Grove", kGrove, 0, /*sick=*/true); }
    EvPut(s, "Island", 100019, 1);
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(EvCard("Plains", 900 + k)); }
    for (int k = 0; k < 20; ++k) { s.players[1].library.push_back(EvCard("Island", 100900 + k)); }
    RefreshTypeStatics(s);
    return s;
}

std::optional<TurnSolver::Plan> WavePlanOn(const std::vector<TurnSolver::Plan>& plans, int victim)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::FadeExileCreature
            && a.sac_source_id == kWave && a.sac_victim_id == victim)
        { return p; }
    }
    return std::nullopt;
}
}  // namespace

TEST_CASE("s8fix-eefov item 4: a Wave that could attack exiling itself or our Sterling Grove is a forfeit plan")
{
    {
        const GameState s = WaveBoard(/*grove=*/true);
        REQUIRE(s.battlefield[1].card.IsCreature());   // the Wave, animated by Opalescence
        const std::vector<Action> cands = { WaveOn(kWave, kGrove), WaveOn(kWave, kWave), WaveOn(kWave, kPres),
                                            WaveOn(kWave, kWaveLoopSweepPin) };
        CHECK(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 0 }));         // Sterling Grove (unshrouds the Wave)
        CHECK(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 1 }));         // the self-blink reset
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 2 }));   // a Presence: SelfHarmPlan's case
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 3 }));   // the loop sweep
    }
    {
        const GameState s = WaveBoard(true, /*wave_sick=*/true);   // cast this turn: it cannot attack, the reset is free
        const std::vector<Action> cands = { WaveOn(kWave, kGrove), WaveOn(kWave, kWave) };
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 0 }));
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 1 }));
    }
    {
        const GameState s = WaveBoard(true, false, /*opal=*/false);   // no Opalescence: the Wave is no attacker
        const std::vector<Action> cands = { WaveOn(kWave, kGrove), WaveOn(kWave, kWave) };
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 0 }));
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 1 }));
    }
    {
        GameState s = WaveBoard(true);
        s.battlefield[1].tapped = true;   // it already attacked: nothing left to forfeit
        const std::vector<Action> cands = { WaveOn(kWave, kWave) };
        CHECK_FALSE(EnchantedEveningDuel::WaveAttackForfeitPlan(s, cands, { 0 }));
    }
}

TEST_CASE("s8fix-eefov item 4: the forfeit plans are enumerated in the back tier, behind the idle pass")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    {
        const GameState s = WaveBoard(/*grove=*/true, false, true, &prov);
        CHECK(prov.IdlePassBeforeBackTier(s));
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        const std::optional<TurnSolver::Plan> grove = WavePlanOn(plans, kGrove);
        REQUIRE(grove.has_value());
        CHECK(grove->move_tier == -1);
        CHECK_FALSE(WavePlanOn(plans, kWave).has_value());   // the Grove's shroud: no self-target while it is out
    }
    {
        const GameState s = WaveBoard(/*grove=*/false, false, true, &prov);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        const std::optional<TurnSolver::Plan> self = WavePlanOn(plans, kWave);
        REQUIRE(self.has_value());
        CHECK(self->move_tier == -1);
    }
    {
        const GameState s = WaveBoard(false, /*wave_sick=*/true, true, &prov);   // no attack to keep: not ordered back
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        const std::optional<TurnSolver::Plan> self = WavePlanOn(plans, kWave);
        REQUIRE(self.has_value());
        CHECK(self->move_tier == 0);
    }
}

TEST_CASE("s8fix-eefov item 3: an animated noncreature keeps its forecast counterfactual; a printed creature does not")
{
    // Cyclone's own state (player 0 = Cyclone): Enchanted Evening's Opalescence (player 1's projection) animates the
    // Unpredictable Cyclone into a 5/5.
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    EvPut(s, "Unpredictable Cyclone", 30);
    EvPut(s, "Curator of Mysteries", 31);
    EvPut(s, "Opalescence", kProj + 26, 1);
    RefreshTypeStatics(s);
    REQUIRE(s.battlefield[0].card.IsCreature());       // animated
    CHECK_FALSE(duel::ForecastAltSkipsAsCreature(s.battlefield[0]));   // printed enchantment: keeps its alternative
    CHECK(duel::ForecastAltSkipsAsCreature(s.battlefield[1]));         // a printed creature: the attack model covers it
    GameState t;
    t.active_player_index = 0;
    EvPut(t, "Unpredictable Cyclone", 30);
    RefreshTypeStatics(t);
    CHECK_FALSE(duel::ForecastAltSkipsAsCreature(t.battlefield[0]));   // not animated: as before
}

namespace
{
// The leaf's active side (Cyclone, player 0 of its own state) with Unpredictable Cyclone out, and the responder (Enchanted
// Evening, player 0 of ITS state) holding Force of Vigor + Enchantress's Presence. `lands`: four Forests on the responder's
// side, projected untapped into the active state.
void CycleBoard(GameState& xs, GameState& ys, bool fov, bool lands, bool cyclone = true)
{
    xs.active_player_index = 0;
    xs.turn_number = 5;
    xs.phase = Phase::PreCombatMain;
    xs.step = Step::MainPhase;
    if (cyclone) { EvPut(xs, "Unpredictable Cyclone", 30); }
    EvPut(xs, "Island", 40);
    EvPut(xs, "Mountain", 41);
    ys.active_player_index = 0;
    ys.turn_number = 5;
    if (fov) { ys.players[0].hand.push_back(EvCard("Force of Vigor", 5)); }
    ys.players[0].hand.push_back(EvCard("Enchantress's Presence", 6));
    if (lands)
    {
        for (int k = 0; k < 4; ++k)
        {
            EvPut(ys, "Forest", 11 + k);
            EvPut(xs, "Forest", kProj + 11 + k, 1);
        }
    }
}
}  // namespace

TEST_CASE("s8fix-eefov item 1: the leaf's responder meets a replaced cycle with Force of Vigor on the replacer")
{
    const CardDefinition& wraith = EvDef("Street Wraith");
    SUBCASE("pitched: the Cyclone dies, the Force and the pitched green card leave the hand")
    {
        GameState xs, ys, after;
        CycleBoard(xs, ys, /*fov=*/true, /*lands=*/false);
        CHECK(duel::DuelLeafCycleFovForTest(xs, ys, wraith, &after));
        CHECK_FALSE(OnBf(xs, 30));
        CHECK(OnBf(xs, 40));          // only the replacer is destroyed
        CHECK_FALSE(InHand(after, 0, 5));
        CHECK_FALSE(InHand(after, 0, 6));   // the pitch
    }
    SUBCASE("hard cast: mana dominates the pitch, the Presence stays")
    {
        GameState xs, ys, after;
        CycleBoard(xs, ys, true, /*lands=*/true);
        CHECK(duel::DuelLeafCycleFovForTest(xs, ys, wraith, &after));
        CHECK_FALSE(OnBf(xs, 30));
        CHECK_FALSE(InHand(after, 0, 5));
        CHECK(InHand(after, 0, 6));
    }
    SUBCASE("no Force held: the cycle walks as before")
    {
        GameState xs, ys;
        CycleBoard(xs, ys, /*fov=*/false, false);
        CHECK_FALSE(duel::DuelLeafCycleFovForTest(xs, ys, wraith, nullptr));
        CHECK(OnBf(xs, 30));
    }
    SUBCASE("no replacer on the active side: nothing to answer")
    {
        GameState xs, ys;
        CycleBoard(xs, ys, true, false, /*cyclone=*/false);
        CHECK_FALSE(duel::DuelLeafCycleFovForTest(xs, ys, wraith, nullptr));
    }
}
