// SET6 REVIEW C (2026-12-26; logs/duel/set6-review/EE-Cyclone.md, SHORTLIST row C): Parallax Wave exiled Enchanted
// Evening's OWN untapped Enchantress's Presence before combat in all three EE wins against Cyclone. Cyclone__EE__00 seq 77
// threw away a guaranteed kill (Presence 3 + Oblivion Ring 3 + Wave 4 = 10 into 9 life, the defender creatureless):
//   (1) the attack PROJECTION credited the exiled attacker, so "Wave exiles our Presence" read as lethal
//       (TurnSolver BuildAttackTapCtx now takes the Wave's own-side target out of the attack);
//   (2) SolveWithLookahead's root returned the first projected-lethal candidate UNSCORED, before the idle pass was even
//       on the list; a duel side no longer trusts that projection (DecisionProvider::TrustProjectedLethal, DuelBase);
//   (3) on an exact tie (EE__Cyclone__00 seq 111, EE__Cyclone__01 seq 86) the pass, appended last, lost to the activation:
//       Enchanted Evening's provider now orders such a plan LAST and behind the pass (MTG_EE_SELF_HARM_BACK, ORDER only),
//       and the same for an Oblivion Ring cast with no opposing nonland permanent (Cyclone__EE__00 seq 30: it exiled our
//       own Utopia Sprawl).
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <optional>
#include <string>
#include <vector>

namespace
{
const CardDefinition& ShDef(const std::string& name)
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

Card ShCard(const std::string& name, int number)
{
    Card c = ShDef(name).card;
    c.m_number = number;
    return c;
}

void ShPut(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card = ShCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = sick;
    if (ShDef(name).params.fading_counters > 0) { p.fade_counters = 4; }
    s.battlefield.push_back(p);
}

struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    explicit ArmScope(int v, heurarm::Slot slot = heurarm::EE_SELF_HARM_BACK)
    { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::t_arm = saved; }
};

constexpr int kPres = 11, kPresNew = 12, kORing = 25, kWave = 30, kOpal = 26;

// Cyclone__EE__00 round 6, after the mid-turn draw (seq 76): Opalescence animates our Enchantress's Presence (3/3, not
// sick), Oblivion Ring (3/3) and Parallax Wave (4/4, four counters); a second Presence was cast this turn (sick). The
// land drop is spent and the hand is empty, so the list holds only the Wave's activations. The opponent is creatureless.
GameState ShBoard(int opp_life, const DecisionProvider* prov, bool tie_board = false)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = 17;
    s.players[1].life = opp_life;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = prov;
    ShPut(s, "Opalescence", kOpal);
    ShPut(s, "Enchantress's Presence", kPres);
    // The tie board (EE__Cyclone__00 seq 111's shape): a second OLD Presence instead of the sick one, and no O-Ring, so
    // the only plan that ties the pass is the self-harm one (the Wave's self-exile leaves 6, under 7).
    ShPut(s, "Enchantress's Presence", kPresNew, 0, /*sick=*/!tie_board);
    if (!tie_board) { ShPut(s, "Oblivion Ring", kORing); }
    ShPut(s, "Parallax Wave", kWave);
    ShPut(s, "Island", 100019, 1);
    for (int k = 0; k < 20; ++k) { s.players[0].library.push_back(ShCard("Plains", 900 + k)); }
    for (int k = 0; k < 20; ++k) { s.players[1].library.push_back(ShCard("Island", 100900 + k)); }
    RefreshTypeStatics(s);
    return s;
}

std::optional<TurnSolver::Plan> WavePlan(const std::vector<TurnSolver::Plan>& plans, int target)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::FadeExileCreature
            && a.sac_source_id == kWave && a.sac_victim_id == target)
        { return p; }
    }
    return std::nullopt;
}

// Which Wave target a returned plan exiles (0 = the plan activates no Wave: the pass).
int WaveTargetOf(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::FadeExileCreature)
        { return a.sac_victim_id; }
    }
    return 0;
}
}  // namespace

TEST_CASE("set6 C (1): the attack projection takes the Wave's own-side target out of the attack")
{
    const GameState s = ShBoard(9, nullptr);   // the goldfish provider: the projection fix holds without the duel hooks
    REQUIRE(s.battlefield[1].card.IsCreature());
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 10);   // Presence 3 + O-Ring 3 + Wave 4; the new Presence is sick
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::optional<TurnSolver::Plan> pres = WavePlan(plans, kPres);
    const std::optional<TurnSolver::Plan> oring = WavePlan(plans, kORing);
    const std::optional<TurnSolver::Plan> self = WavePlan(plans, kWave);
    const std::optional<TurnSolver::Plan> fresh = WavePlan(plans, kPresNew);
    REQUIRE(pres.has_value());
    REQUIRE(oring.has_value());
    REQUIRE(self.has_value());
    REQUIRE(fresh.has_value());
    CHECK_FALSE(pres->wins_this_turn);    // 10 - 3 = 7 < 9 (was: projected lethal, returned unscored)
    CHECK_FALSE(oring->wins_this_turn);   // 10 - 3
    CHECK_FALSE(self->wins_this_turn);    // the self-exile returns the Wave summoning sick: 10 - 4
    CHECK(fresh->wins_this_turn);         // the sick Presence was never in the attack
}

TEST_CASE("set6 C (2): the duel does not trust the projected-lethal return; the goldfish still does")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    CHECK_FALSE(prov.TrustProjectedLethal());
    CHECK(DefaultProvider().TrustProjectedLethal());
    // Cyclone__EE__00 seq 77 itself: 10 into 9 with the pass. The EE duel side passes: the scored loop finds the pass's
    // kill (the activations that cost an attacker do not kill, and exiling the sick Presence is ordered behind the pass).
    {
        const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(ShBoard(9, &prov), true, /*depth=*/1, /*max_turns=*/15);
        CHECK(WaveTargetOf(pick) == 0);
    }
    // The goldfish keeps its projected-lethal return; with the projection fixed it can only return a line that still
    // kills (the pass, or exiling the sick Presence that was never attacking), never one that drops an attacker.
    {
        const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(ShBoard(9, nullptr), true, 1, 15);
        const int t = WaveTargetOf(pick);
        CHECK((t == 0 || t == kPresNew));
    }
}

TEST_CASE("set6 C (3): an exact tie between the pass and exiling our own Presence goes to the pass (EE, lever on)")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    // 7 life, two old Presences + the Wave = 10: exiling one Presence still leaves 7, so it kills this turn like the pass.
    {
        ArmScope arm(1);
        CHECK(prov.IdlePassBeforeBackTier(ShBoard(7, &prov, true)));
        const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(ShBoard(7, &prov, true), true, 1, 15);
        CHECK(WaveTargetOf(pick) == 0);
    }
    {
        ArmScope arm(0);   // the control arm: the old order, the activation first and the first verified kill
        // The pass-before-back-tier switch is shared with the Wave attack-forfeit order (s8fix-eefov item 4,
        // MTG_EE_WAVE_ATTACK_BACK, default ON), so with the self-harm arm off it follows that lever. The self-harm
        // plan itself is no longer in the back tier, which is what the pick below checks.
        CHECK(prov.IdlePassBeforeBackTier(ShBoard(7, &prov, true)) == EnvOn("MTG_EE_WAVE_ATTACK_BACK", true));
        const TurnSolver::Plan pick = TurnSolver::SolveWithLookahead(ShBoard(7, &prov, true), true, 1, 15);
        CHECK(WaveTargetOf(pick) == kPres);
    }
}

TEST_CASE("set6 C (3): which plans are self-harm -- inert own exiles and a forced own O-Ring; never the loop or a reset")
{
    const GameState s = ShBoard(20, nullptr);
    std::vector<Action> cands;
    auto wave_on = [&](int victim)
    {
        Action a;
        a.kind = Action::Kind::ActivatePermAbility;
        a.ability_mode = Action::AbilityMode::FadeExileCreature;
        a.sac_source_id = kWave;
        a.sac_victim_id = victim;
        return a;
    };
    auto cast = [&](const std::string& name)
    {
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.def = &ShDef(name);
        return a;
    };
    cands = { wave_on(kPres), wave_on(kPresNew), wave_on(kWave), wave_on(kORing), wave_on(kWaveLoopSweepPin),
              cast("Calming Verse"), cast("Oblivion Ring") };
    CHECK(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 0 }));         // our Presence: inert
    CHECK(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 1 }));         // the sick one too
    CHECK_FALSE(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 2 }));   // the Wave itself: the Opalescence loop
    CHECK_FALSE(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 3 }));   // Oblivion Ring: its leave / re-entry matter
    CHECK_FALSE(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 4 }));   // the loop sweep
    CHECK_FALSE(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 0, 5 }));   // with Calming Verse: maybe protection
    // Oblivion Ring with only an opposing LAND (not a legal target): the enters trigger must take one of ours.
    CHECK(EnchantedEveningDuel::SelfHarmPlan(s, cands, { 6 }));
    GameState t = s;
    ShPut(t, "Unpredictable Cyclone", 100057, 1);   // an opposing nonland permanent: the O-Ring has a real target
    RefreshTypeStatics(t);
    CHECK_FALSE(EnchantedEveningDuel::SelfHarmPlan(t, cands, { 6 }));
}

// SET6 REVIEW C3 (CEN__Merfolk__EE__00 seq 44): Opalescence #1 (4/4, animated by Opalescence #2) attacked into a blocker
// that trades with it. The hold-back rule read the single trade as safe (Q3: "a trade is not dying for nothing"), but
// the attacker's death also turns Opalescence #2 back into a plain enchantment: EE lost its only two creatures for one.
// RuleKills now counts such a trade as a threat (MTG_CTRL_TRADE_CASCADE, default ON); a plain trade stays safe.
TEST_CASE("set6 C3: a trade that de-animates our other enchantments is a threat; a plain trade is not")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    ShPut(s, "Opalescence", 1);                    // Opal #1: animated by #2, controlled since the turn began
    ShPut(s, "Opalescence", 2, 0, /*sick=*/true);  // Opal #2: animated by #1, cast this turn
    ShPut(s, "Enchantress's Presence", 3);         // a 3/3 under the Opalescences
    ShPut(s, "Vexing Devil", 50, 1);               // 4/3: trades with either
    RefreshTypeStatics(s);
    REQUIRE(s.battlefield[0].card.IsCreature());
    REQUIRE(s.battlefield[1].card.IsCreature());
    REQUIRE(s.battlefield[2].card.IsCreature());
    {
        ArmScope on(1, heurarm::CTRL_TRADE_CASCADE);
        const std::vector<int> k = ctrlblock::RuleKills(s, { 0 });
        CHECK(k == std::vector<int>{ 1 });                       // Opal #1 takes Opal #2 (and the Presence) with it
        CHECK(ctrlblock::RuleKills(s, { 2 }).empty());           // the Presence trading takes nothing with it
    }
    {
        ArmScope off(0, heurarm::CTRL_TRADE_CASCADE);
        CHECK(ctrlblock::RuleKills(s, { 0 }).empty());           // the control arm: every single trade is safe
    }
}

// SET6 REVIEW C2 follow-up (CEN__Cyclone__EE__00 re-run, round 3): the self-harm ORDER cannot stop an Oblivion Ring cast
// that scores strictly better (win T6 vs the pass's T7), and that O-Ring exiled our own Utopia Sprawl. MTG_EE_ORING_HOLD
// (DEFAULT OFF, a lossy prune) stops collecting it when every legal target is one of our own blink-inert permanents.
TEST_CASE("set6 C2: MTG_EE_ORING_HOLD refuses an Oblivion Ring that can only exile our own inert permanent")
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    ShPut(s, "Temple Garden", 1);
    ShPut(s, "Forest", 2);
    ShPut(s, "Wild Growth", 3);
    ShPut(s, "Utopia Sprawl", 4);
    ShPut(s, "Enchantress's Presence", 5);
    ShPut(s, "Island", 60, 1);
    ShPut(s, "Steam Vents", 61, 1);
    s.battlefield[2].aura_attached_to = 1;
    s.battlefield[3].aura_attached_to = 1;
    RefreshTypeStatics(s);
    Action oring;
    oring.kind = Action::Kind::CastFromHand;
    oring.def = &ShDef("Oblivion Ring");
    Action verse;
    verse.kind = Action::Kind::CastFromHand;
    verse.def = &ShDef("Calming Verse");
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    CHECK(EnchantedEveningDuel::ORingOnlyHitsOwnInert(s, 0));
    {
        ArmScope off(0, heurarm::EE_ORING_HOLD);   // the shipped default: nothing restricted
        CHECK(prov.CollectedActionAllowed(s, oring, true));
    }
    {
        ArmScope on(1, heurarm::EE_ORING_HOLD);
        CHECK(prov.RestrictsCollectedActions());
        CHECK_FALSE(prov.CollectedActionAllowed(s, oring, true));
        CHECK(prov.CollectedActionAllowed(s, verse, true));   // only the O-Ring class is touched
        GameState t = s;
        ShPut(t, "Unpredictable Cyclone", 62, 1);   // an opposing target: allowed
        RefreshTypeStatics(t);
        CHECK(prov.CollectedActionAllowed(t, oring, true));
        GameState u = s;
        ShPut(u, "Parallax Wave", 6);   // our own Wave: an O-Ring reset line exists, allowed
        RefreshTypeStatics(u);
        CHECK(prov.CollectedActionAllowed(u, oring, true));
    }
}
