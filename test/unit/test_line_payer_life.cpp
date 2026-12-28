// THE LIFE RELEASE (MTG_LINE_PAYER_LIFE; TurnSolver.cpp, "THE LIFE RELEASE"): the line payer's within-turn payment
// optimisation for life. A plan whose payments cost life is re-paid with painless taps first, and the re-paid line
// replaces the payer's own only when it realises the plan identically at more life and the rest of the turn does not
// miss what it spent -- never a search branch, never a dropped cast.
// docs/design/ancient-tomb-pain-ordering-2026-12-25.md; logs/payer-life/report.md.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/LinePayProbe.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <cstdint>
#include <string>

namespace
{
const CardDefinition& LrDef(const char* name)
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
Card LrCard(const char* name, int number)
{
    Card c = LrDef(name).card;
    c.m_number = number;
    return c;
}
void LrPut(GameState& s, const char* name, int number, bool sick = false)
{
    Permanent p;
    p.card = LrCard(name, number);
    p.controller_index = p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}
const Permanent* LrNum(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
Action LrCast(const GameState& s, const char* name)
{
    const CardDefinition& d = LrDef(name);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = d.card.m_name;
    a.def            = &d;
    a.cost           = d.card.m_mana_cost;
    a.is_noncreature = !d.card.IsCreature();
    a.card_mv        = d.card.m_mana_cost.ManaValue();
    a.hand_index     = -1;
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == name) { a.hand_index = i; break; } }
    return a;
}
struct LifeArmPin
{
    explicit LifeArmPin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_LIFE] = static_cast<std::int8_t>(v); }
    ~LifeArmPin() { heurarm::t_arm[heurarm::LINE_PAYER_LIFE] = -1; }
};
GameState LrBoard(int turn)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(LrCard("Forest", 900 + k)); }
    return s;
}
}   // namespace

// Fungus game 1065 T4 (docs/design/ancient-tomb-pain-ordering-2026-12-25.md): Saproling Migration {1}{G} paid with
// Ancient Tomb's {C}{C} and a Forest, two Forests untapped all turn, life 20 -> 18. Nothing else this turn wants a
// Forest (no card in hand, no land drop open), so the release pays with two Forests and the Tomb stays up.
TEST_CASE("life release: Fungus -- Saproling Migration paid with Forests, Ancient Tomb stays up")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(4);
        LrPut(s, "Ancient Tomb", 1);
        LrPut(s, "Forest", 2);
        LrPut(s, "Forest", 3);
        LrPut(s, "Forest", 4);
        s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Saproling Migration") };
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(g.players[0].hand.empty());   // the Migration resolved either way
        if (arm == 1)
        {
            CHECK_FALSE(LrNum(g, 1)->tapped);
            CHECK(g.players[0].life == 20);
        }
        else
        {
            CHECK(LrNum(g, 1)->tapped);   // the payer's own line: the Tomb pays the generic pip
            CHECK(g.players[0].life == 18);
        }
    }
}

// Fungus game 1035 T4: Beastmaster Ascension {2}{G} paid with a Forest and the Tomb while two Forests stayed up.
TEST_CASE("life release: Fungus -- Beastmaster Ascension paid with three Forests")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Beastmaster Ascension", 5));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Beastmaster Ascension") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(LrNum(s, 5) != nullptr);
    CHECK_FALSE(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 20);
}

// THE TOMB MUST PAY: the plan's later green pip needs the second Forest. Under the hold the Migration takes both
// Forests, Llanowar Elves {G} is left with the Tomb's {C}, and the line payer re-pays the Migration with the Tomb: the
// line is never dropped for life, and the payer's own line (Tomb + Forest, then Forest) stands.
TEST_CASE("life release: the Tomb still pays when a later green pip needs the Forest")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(4);
        LrPut(s, "Ancient Tomb", 1);
        LrPut(s, "Forest", 2);
        LrPut(s, "Forest", 3);
        s.players[0].hand.push_back(LrCard("Saproling Migration", 4));
        s.players[0].hand.push_back(LrCard("Llanowar Elves", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Saproling Migration"), LrCast(s, "Llanowar Elves") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());   // both casts resolved
        REQUIRE(LrNum(s, 5) != nullptr);
        CHECK(LrNum(s, 1)->tapped);
        CHECK(LrNum(s, 2)->tapped);
        CHECK(LrNum(s, 3)->tapped);
        CHECK(s.players[0].life == 18);
    }
}

// Melira Pod 7310003 gi2 T2 (census 2026-12-27, DOMINATED-LIFE): {land=Branchloft Pathway + cast:Carrion Feeder}.
// Carrion Feeder {B} took Llanowar Wastes' {B} (1 life): the land band outranks a mana creature's painless {B}. With
// Birds of Paradise (a 0-power body, no attack lost) the release pays the {B} with Birds -- a trade, Birds for the Wastes,
// that the rest of the turn does not miss (Melira {1}{G} stays castable in main 2 off Branchloft's {G} and the Wastes'
// painless {C}). With Ignoble Hierarch, whose exalted attack deals 1, the trade costs damage, and LIFE IS ONLY A
// TIE-BREAK: the payer's own line stands.
TEST_CASE("life release: Melira Pod -- Carrion Feeder's {B} from a mana creature only when no attack is lost")
{
    for (const char* dork : { "Birds of Paradise", "Ignoble Hierarch" })
    {
        CAPTURE(dork);
        const bool birds = std::string(dork) == "Birds of Paradise";
        for (int arm : { 0, 1 })
        {
            CAPTURE(arm);
            LifeArmPin pin(arm);
            GameState s = LrBoard(2);
            s.players[0].life = 19;
            LrPut(s, "Llanowar Wastes", 1);
            LrPut(s, dork, 2);
            LrPut(s, "Branchloft Pathway", 3);
            s.players[0].hand.push_back(LrCard("Carrion Feeder", 4));
            s.players[0].hand.push_back(LrCard("Melira, Sylvok Outcast", 5));
            TurnSolver::Plan plan;
            plan.actions = { LrCast(s, "Carrion Feeder") };
            TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
            REQUIRE(LrNum(s, 4) != nullptr);
            if (arm == 1 && birds)
            {
                CHECK(s.players[0].life == 19);
                CHECK_FALSE(LrNum(s, 1)->tapped);
                CHECK(LrNum(s, 2)->tapped);
            }
            else
            {
                CHECK(s.players[0].life == 18);
                CHECK(LrNum(s, 1)->tapped);
                CHECK_FALSE(LrNum(s, 2)->tapped);
            }
        }
    }
}

// Both casts in the plan: every source ends tapped either way, and the payer's own line already pays painlessly
// (Feeder off Hierarch, Melira off Branchloft and the Wastes' {C}); the release leaves it alone.
TEST_CASE("life release: Melira Pod -- Feeder and Melira in one plan pay painlessly in both arms")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(2);
        LrPut(s, "Llanowar Wastes", 1);
        LrPut(s, "Ignoble Hierarch", 2);
        LrPut(s, "Branchloft Pathway", 3);
        s.players[0].hand.push_back(LrCard("Carrion Feeder", 4));
        s.players[0].hand.push_back(LrCard("Melira, Sylvok Outcast", 5));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Carrion Feeder"), LrCast(s, "Melira, Sylvok Outcast") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        CHECK(s.players[0].hand.empty());
        CHECK(LrNum(s, 1)->tapped);
        CHECK(LrNum(s, 2)->tapped);
        CHECK(LrNum(s, 3)->tapped);
        CHECK(s.players[0].life == 20);
    }
}

// Ordering only: a pip only a painful source can pay is still paid (a lone Llanowar Wastes, Carrion Feeder {B}).
TEST_CASE("life release: a painful source that must pay still pays")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(2);
    LrPut(s, "Llanowar Wastes", 1);
    LrPut(s, "Forest", 2);
    s.players[0].hand.push_back(LrCard("Carrion Feeder", 3));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Carrion Feeder") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(LrNum(s, 3) != nullptr);
    CHECK(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 19);
}

// THE JOINT SOLVE (BatchPrepayMainCasts -> TapForCostBacktrack): a multi-cast line is paid up front by the backtracker,
// not the per-pip greedy, so the hold must reach it too (g_bt_pain_allow's minimum-pain solve, SpellEffects.cpp).
// {Saproling Migration, Llanowar Elves} = {1}{G}{G} with the Tomb first in battlefield order and three Forests: three
// Forests pay it, and the Tomb stays up at life 20.
TEST_CASE("life release: a two-cast joint solve pays with Forests and leaves the Tomb up")
{
    LifeArmPin pin(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
    s.players[0].hand.push_back(LrCard("Llanowar Elves", 6));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Saproling Migration"), LrCast(s, "Llanowar Elves") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    CHECK(s.players[0].hand.empty());
    CHECK_FALSE(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 20);
}

// THE 1v1-ONLY ARM (MTG_LINE_PAYER_LIFE_1V1_ONLY; TurnSolver.cpp liferel::On). With the arm on, goldfish pays the payer's
// own line (the Fungus 1065 board: the Tomb pays, life 18, as with the release off), and under 1v1 observable rules the
// release still runs (the last test in this file: a dominating line, which 1v1 rules accept).
namespace
{
struct OnlyOneVOnePin
{
    explicit OnlyOneVOnePin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_1V1_ONLY] = static_cast<std::int8_t>(v); }
    ~OnlyOneVOnePin() { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_1V1_ONLY] = -1; }
};
}   // namespace

TEST_CASE("life release: 1v1-only arm -- goldfish pays the payer's own line")
{
    LifeArmPin pin(1);
    OnlyOneVOnePin only(1);
    GameState s = LrBoard(4);
    LrPut(s, "Ancient Tomb", 1);
    LrPut(s, "Forest", 2);
    LrPut(s, "Forest", 3);
    LrPut(s, "Forest", 4);
    s.players[0].hand.push_back(LrCard("Saproling Migration", 5));
    TurnSolver::Plan plan;
    plan.actions = { LrCast(s, "Saproling Migration") };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    REQUIRE(s.players[0].hand.empty());
    CHECK(LrNum(s, 1)->tapped);
    CHECK(s.players[0].life == 18);
}

// MTG_PAINLESS_AURA_WILD_SPARE (ManaPayment.cpp PainlessAuraPipColor; EDF census 7310019 gi18 T4). A painland whose land
// Auras pay the pip: Brushland carrying Wild Growth and Trace of Abundance, a {1}{G} creature. The Trace unit arrives as
// `wild`, which never pays a pip inside the payment, so it floats whichever mode Brushland taps; it is no spare the
// generic pip must absorb. {C} pays the {1}, Wild Growth's {G} the {G}: life 20. The previous count (2 spares against
// one generic pip) tapped Brushland's {G} for 1 life. The release is pinned OFF: this is the payer's own default.
namespace
{
struct WildSparePin
{
    explicit WildSparePin(int v) { heurarm::t_arm[heurarm::PAINLESS_AURA_WILD_SPARE] = static_cast<std::int8_t>(v); }
    ~WildSparePin() { heurarm::t_arm[heurarm::PAINLESS_AURA_WILD_SPARE] = -1; }
};
void LrAura(GameState& s, const char* name, int number, int host)
{
    LrPut(s, name, number);
    s.battlefield.back().aura_attached_to = host;
}
}   // namespace

TEST_CASE("painless Aura pip: an any-colour Aura unit is no spare (Brushland + Wild Growth + Trace of Abundance)")
{
    for (int fix : { 0, 1 })
    {
        CAPTURE(fix);
        LifeArmPin pin(0);
        WildSparePin ws(fix);
        GameState s = LrBoard(4);
        s.deck_has_land_aura = true;
        LrPut(s, "Brushland", 1);
        LrAura(s, "Wild Growth", 2, 1);
        LrAura(s, "Trace of Abundance", 3, 1);
        s.players[0].hand.push_back(LrCard("Silhana Ledgewalker", 4));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Silhana Ledgewalker") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        REQUIRE(LrNum(s, 4) != nullptr);
        CHECK(LrNum(s, 1)->tapped);
        CHECK(s.players[0].life == (fix == 1 ? 20 : 19));
    }
}

// ...and under the life release's hold the {C} is taken even when a unit of the tap floats: Llanowar Elves {G} off
// Brushland + Wild Growth. The payer's own line taps {G} (1 life) and floats Wild Growth's {G}; the held line taps {C}
// and floats it, the {G} pays. The float vanishes at the end of the main and the line is otherwise identical, so the
// release takes it (dominance: the same source tapped): life 20. Before the fix no painless candidate existed for the
// pip, the release logged no_alt and never armed.
TEST_CASE("painless Aura pip: under the hold a floating {C} is taken (Brushland + Wild Growth, Llanowar Elves)")
{
    for (int fix : { 0, 1 })
    {
        for (int arm : { 0, 1 })
        {
            CAPTURE(fix);
            CAPTURE(arm);
            LifeArmPin pin(arm);
            WildSparePin ws(fix);
            GameState s = LrBoard(4);
            s.deck_has_land_aura = true;
            LrPut(s, "Brushland", 1);
            LrAura(s, "Wild Growth", 2, 1);
            s.players[0].hand.push_back(LrCard("Llanowar Elves", 3));
            TurnSolver::Plan plan;
            plan.actions = { LrCast(s, "Llanowar Elves") };
            TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
            REQUIRE(LrNum(s, 3) != nullptr);
            CHECK(LrNum(s, 1)->tapped);
            CHECK(s.players[0].life == (fix == 1 && arm == 1 ? 20 : 19));
        }
    }
}

// ...and an ANY-COLOUR Aura unit covers the pip under the hold: Llanowar Elves {G} off Brushland + Trace of Abundance.
// The payer's own line taps {G} (1 life) and floats the Trace unit; the held line taps {C} and commits the Trace unit
// to {G} (CR 106.1b: its colour is chosen as the ability resolves), the {C} floats. Same source tapped, the float
// vanishes: life 20 with the release on. Outside the hold the greedy never spends a wild unit on a pip.
TEST_CASE("painless Aura pip: under the hold an any-colour Aura unit pays the pip (Brushland + Trace of Abundance)")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        LifeArmPin pin(arm);
        GameState s = LrBoard(4);
        s.deck_has_land_aura = true;
        LrPut(s, "Brushland", 1);
        LrAura(s, "Trace of Abundance", 2, 1);
        s.players[0].hand.push_back(LrCard("Llanowar Elves", 3));
        TurnSolver::Plan plan;
        plan.actions = { LrCast(s, "Llanowar Elves") };
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
        REQUIRE(LrNum(s, 3) != nullptr);
        CHECK(LrNum(s, 1)->tapped);
        CHECK(s.players[0].life == (arm == 1 ? 20 : 19));
    }
}

// THE 1v1-ONLY ARM under 1v1 rules (triad_rules_observable): the release still runs. The Brushland + Wild Growth board
// above: the held line taps the same source (dominance, no trade), so 1v1 rules accept it -- life 20 with the release on,
// whichever way the arm is set; 19 with the release off.
TEST_CASE("life release: 1v1-only arm -- under 1v1 rules the release still takes a dominating line")
{
    for (int only : { 0, 1 })
    {
        for (int arm : { 0, 1 })
        {
            CAPTURE(only);
            CAPTURE(arm);
            LifeArmPin pin(arm);
            OnlyOneVOnePin o(only);
            GameState s = LrBoard(4);
            s.triad_rules_observable = true;
            s.deck_has_land_aura = true;
            LrPut(s, "Brushland", 1);
            LrAura(s, "Wild Growth", 2, 1);
            s.players[0].hand.push_back(LrCard("Llanowar Elves", 3));
            TurnSolver::Plan plan;
            plan.actions = { LrCast(s, "Llanowar Elves") };
            TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
            REQUIRE(LrNum(s, 3) != nullptr);
            CHECK(LrNum(s, 1)->tapped);
            CHECK(s.players[0].life == (arm == 1 ? 20 : 19));
        }
    }
}

// THE PAYMENT-LEVEL SHADOW (MTG_LINE_PAYER_LIFE_SHADOW; TurnSolver.cpp, liferel). An exact fold of the release's first
// held pass: each payment of the payer's own line that moved lifepay::t_alt is paid again under the hold from the same
// board, and when all come out equal the first held pass is not run. Whatever the fold does, the applied line must be
// the one the release makes without it -- board, life and taps, every member.
namespace
{
struct ShadowPin
{
    explicit ShadowPin(int v) { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_SHADOW] = static_cast<std::int8_t>(v); }
    ~ShadowPin() { heurarm::t_arm[heurarm::LINE_PAYER_LIFE_SHADOW] = -1; }
};
GameState ShadowApply(int shadow, const GameState& s, const TurnSolver::Plan& plan, long long* folds)
{
    LifeArmPin life(1);
    ShadowPin pin(shadow);
    GameState g = s;
    const long long f0 = lifepay::t_folds;
    TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
    if (folds != nullptr) { *folds = lifepay::t_folds - f0; }
    return g;
}
}   // namespace

TEST_CASE("life release shadow: the fold changes no applied line")
{
    // (a) Fungus 1065 T4: the held line is taken (Forests pay, the Tomb stays up) -- pass 0 differs, nothing folds.
    // (b) the Tomb must pay ({Migration, Llanowar Elves} on Tomb + 2 Forests).
    // (c) Mind Stone {2} on Ancient Tomb + Sacred Foundry (CMC Burn's shape, report section 11): the greedy's first pip
    //     takes the Tomb while the painless Foundry could pay it (t_alt), but the payment is the Tomb's {C}{C} alone with
    //     the hold or without it, so the first held pass re-makes the payer's line and is folded.
    struct Case { const char* name; std::vector<std::pair<const char*, int>> bf; std::vector<std::pair<const char*, int>> hand; };
    const Case cases[] = {
        { "fungus-migration", { { "Ancient Tomb", 1 }, { "Forest", 2 }, { "Forest", 3 }, { "Forest", 4 } }, { { "Saproling Migration", 5 } } },
        { "tomb-must-pay", { { "Ancient Tomb", 1 }, { "Forest", 2 }, { "Forest", 3 } }, { { "Saproling Migration", 4 }, { "Llanowar Elves", 5 } } },
        { "tomb-pays-alone", { { "Ancient Tomb", 1 }, { "Sacred Foundry", 2 } }, { { "Mind Stone", 3 } } },
    };
    long long folds_total = 0;
    for (const Case& c : cases)
    {
        CAPTURE(c.name);
        GameState s = LrBoard(4);
        for (const auto& [n, k] : c.bf) { LrPut(s, n, k); }
        for (const auto& [n, k] : c.hand) { s.players[0].hand.push_back(LrCard(n, k)); }
        TurnSolver::Plan plan;
        for (const auto& [n, k] : c.hand) { plan.actions.push_back(LrCast(s, n)); }
        long long folds_off = 0, folds_on = 0;
        const GameState off = ShadowApply(0, s, plan, &folds_off);
        const GameState on = ShadowApply(1, s, plan, &folds_on);
        CHECK(folds_off == 0);
        CHECK(on == off);
        CHECK(on.players[0].life == off.players[0].life);
        folds_total += folds_on;
    }
    CHECK(folds_total > 0);   // the fold is exercised (case c)
}
