// THE ATTACKER'S OWN FADE-EXILE ANSWER TO BLOCKS (duel; USER 2026-12-24, ai/Blocking.h "THE ATTACKER'S OWN ANSWER TO
// BLOCKS"). USER: "With the combo active we should be attacking with at least Parallax Wave every turn." / "there is no
// disadvantage to attacking with Parallax Wave unless there is an untargetable creature that can attack or block or some
// other way we get punished." Enchanted Evening's Opalescence animates its Parallax Wave (a 4/4); when the Wave attacks
// and is blocked, its controller -- the ACTIVE player, who gets priority first in the declare-blockers step (CR 509.6 /
// 117.3b) -- may remove fade counters to exile the blockers. The engine offered that answer only to the non-active side,
// so EE's hold-back kept the Wave home whenever a block would kill it.
//   (a) the active side's after-blockers search offers the exile and takes it against a lethal blocker;
//   (b) the hold-back (HoldBackAttacker) no longer holds the Wave against a targetable blocker it can exile, and still
//       holds it against a hexproof one (the USER's counterexample) or with no counter to pay;
//   (c) the attacker's lookahead combat (ResolveCombatDamage inside AttackerAnswerModelScope) applies the same answer.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace duel
{
bool DuelWaveActiveAfterBlockersForTest(GameState& s, const duelhook::PrioritySite& site, std::string* line);   // DuelRunner.cpp
}

namespace
{
const CardDefinition& WDef(const std::string& name)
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

void WPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = WDef(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

GameState WFresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 7;
    s.phase               = Phase::Combat;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    duel::PrepareDuelState(s);
    return s;
}

int WFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

constexpr int kWave = 30;
constexpr int kHoof = 61;   // the opponent's Craterhoof Behemoth (5/5): kills a 4/4 Wave and survives it

// Enchanted Evening's side (player 0): Opalescence animates the Wave (4/4) with `fade` counters; the opponent (projected,
// player 1) shows a Craterhoof Behemoth, hexproof when `hexproof`.
GameState WaveBoard(int fade, bool hexproof)
{
    GameState x = WFresh();
    WPut(x, "Opalescence", 26);
    WPut(x, "Parallax Wave", kWave);
    x.battlefield.back().fade_counters = fade;
    x.deck_has_type_statics = true;
    RefreshTypeStatics(x);
    GameState y = WFresh();
    WPut(y, "Craterhoof Behemoth", kHoof);
    duel::Project(x, duel::Snapshot(y));
    const int hi = WFind(x, duel::kProjBase + kHoof);
    REQUIRE(hi >= 0);
    if (hexproof) { x.battlefield[static_cast<std::size_t>(hi)].card.AddKeyword(Keyword::Hexproof); }
    const int wi = WFind(x, kWave);
    REQUIRE(wi >= 0);
    REQUIRE((x.battlefield[static_cast<std::size_t>(wi)].card.IsCreature() || x.battlefield[static_cast<std::size_t>(wi)].is_animated));
    REQUIRE(CombatPowerOf(x.battlefield[static_cast<std::size_t>(wi)], x) == 4);
    return x;
}

ctrlblock::AttackOracle WAllAttack()
{
    return { [](const Permanent&) { return true; }, [](const Permanent&) { return false; } };
}
}   // namespace

TEST_CASE("Duel Wave attack (a): the active side's after-blockers search exiles a lethal blocker with its Wave")
{
    for (const bool hexproof : { false, true })
    {
        CAPTURE(hexproof);
        GameState x = WaveBoard(5, hexproof);
        CHECK((opresp::ActiveWindows(x) & duelhook::WindowBit(duelhook::Window::AfterBlockers)) != 0u);
        const int wi = WFind(x, kWave);
        x.battlefield[static_cast<std::size_t>(wi)].tapped = true;   // attacking
        const std::vector<int> atk{ wi };
        const std::vector<std::vector<int>> rows{ { duel::kProjBase + kHoof } };
        duelhook::PrioritySite site;
        site.window = duelhook::Window::AfterBlockers;
        site.atk_idx = &atk;
        site.declared_n = 1;
        site.blocks = &rows;
        // The menu: one option (exile the Craterhoof) against a targetable blocker, none against a hexproof one.
        std::vector<duelresp::Option> menu;
        opresp::ActiveBlockExiles(x, site, menu);
        CHECK(menu.size() == (hexproof ? 0u : 1u));
        std::string line;
        const bool acted = duel::DuelWaveActiveAfterBlockersForTest(x, site, &line);
        MESSAGE("window: ", line);
        if (hexproof)
        {
            CHECK_FALSE(acted);
            CHECK(WFind(x, duel::kProjBase + kHoof) >= 0);
            CHECK(x.battlefield[static_cast<std::size_t>(WFind(x, kWave))].fade_counters == 5);
            continue;
        }
        REQUIRE(acted);
        CHECK(line.find("exile blocker") != std::string::npos);
        CHECK(WFind(x, duel::kProjBase + kHoof) < 0);   // exiled (it crosses to its owner as a linked Exile)
        CHECK(std::any_of(x.exile.begin(), x.exile.end(), [](const Card& c)
              { return c.m_number == duel::kProjBase + kHoof && CardIsExileUntilLeaves(c) && ExileUntilLeavesSource(c) == kWave; }));
        REQUIRE(WFind(x, kWave) >= 0);
        CHECK(x.battlefield[static_cast<std::size_t>(WFind(x, kWave))].fade_counters == 4);   // one counter paid
        CHECK(x.DuelLeaveOf(duel::kProjBase + kHoof) == static_cast<int>(GameState::DuelLeave::Exile));
    }
}

TEST_CASE("Duel Wave attack (b): the hold-back keeps the Wave home only against a blocker it cannot exile")
{
    // With five fade counters the Wave can exile the Craterhoof that blocks it: not threatened, it attacks.
    {
        const GameState x = WaveBoard(5, /*hexproof=*/false);
        CHECK(ctrlblock::OwnFadeExileCapacity(x, 0) == 5);
        CHECK_FALSE(ctrlblock::HoldBackAttacker(x, x.battlefield[static_cast<std::size_t>(WFind(x, kWave))], WAllAttack()));
    }
    // A hexproof Craterhoof cannot be targeted (the USER's counterexample): held, as before.
    {
        const GameState x = WaveBoard(5, /*hexproof=*/true);
        CHECK(ctrlblock::HoldBackAttacker(x, x.battlefield[static_cast<std::size_t>(WFind(x, kWave))], WAllAttack()));
    }
    // No counter left to pay: held, as before (the control: the same board, nothing to answer with).
    {
        const GameState x = WaveBoard(0, /*hexproof=*/false);
        CHECK(ctrlblock::OwnFadeExileCapacity(x, 0) == 0);
        CHECK(ctrlblock::HoldBackAttacker(x, x.battlefield[static_cast<std::size_t>(WFind(x, kWave))], WAllAttack()));
    }
    // Outside a duel side's state (goldfish / control) nothing changes: no capacity is read.
    {
        GameState x = WaveBoard(5, /*hexproof=*/false);
        x.duel_hex_search = false;
        CHECK(ctrlblock::OwnFadeExileCapacity(x, 0) == 0);
    }
}

TEST_CASE("Duel Wave attack (c): the lookahead combat applies the attacker's answer; the real combat does not")
{
    for (const bool modelled : { false, true })
    {
        CAPTURE(modelled);
        GameState x = WaveBoard(5, /*hexproof=*/false);
        const int wi = WFind(x, kWave);
        x.battlefield[static_cast<std::size_t>(wi)].tapped = true;
        std::vector<int> atk{ wi };
        ctrlblock::Plan plan;
        plan.by_atk = { { duel::kProjBase + kHoof } };
        ctrlblock::ForcePlanForTest(&plan);
        if (modelled)
        {
            const ctrlblock::AttackerAnswerModelScope scope;
            ResolveCombatDamage(x, atk, 0, /*collect_descs=*/false, 1);
        }
        else { ResolveCombatDamage(x, atk, 0, /*collect_descs=*/false, 1); }
        ctrlblock::ForcePlanForTest(nullptr);
        if (modelled)
        {
            CHECK(WFind(x, kWave) >= 0);                        // the Wave survives, blocked (no damage through)
            CHECK(WFind(x, duel::kProjBase + kHoof) < 0);       // its blocker exiled
            CHECK(x.battlefield[static_cast<std::size_t>(WFind(x, kWave))].fade_counters == 4);
        }
        else
        {
            CHECK(WFind(x, kWave) < 0);                         // the Wave dies to the 5/5
            CHECK(WFind(x, duel::kProjBase + kHoof) >= 0);
        }
        CHECK(x.players[1].life == gamesetup::StartingLife());
    }
}

// ---- EE fix F4 (ee-census-losses D3; Blocking.h "THE LOOP AS THE ATTACKER'S ANSWER", MTG_EE_ANSWER_LOOP) -------------
// The lookahead's fixed answer spent a looping Wave's last counter on a blocker, so the Wave faded and the lock was lost
// in every Opalescence line. Now: when the single exiles would leave a legal loop illegal, the loop is the answer (and
// the real after-blockers window offers the loop as one more option).
namespace
{
GameState LoopBoard(int fade)
{
    GameState x = WaveBoard(fade, /*hexproof=*/false);
    x.deck_has_wave_opal_sweep = true;   // Enchanted Evening's stamp (PrepareDuelState reads the provider; none here)
    const int wi = WFind(x, kWave);
    x.battlefield[static_cast<std::size_t>(wi)].tapped = true;   // attacking
    return x;
}
}   // namespace

TEST_CASE("EE fix F4: OwnWaveLoopLegal -- an Opalescence, an animated Wave, a counter for its own self-target")
{
    GameState x = LoopBoard(1);
    CHECK(ctrlblock::OwnWaveLoopLegal(x, 0));
    x.battlefield[static_cast<std::size_t>(WFind(x, kWave))].fade_counters = 0;
    CHECK_FALSE(ctrlblock::OwnWaveLoopLegal(x, 0));
    GameState y = LoopBoard(3);
    y.deck_has_wave_opal_sweep = false;
    CHECK_FALSE(ctrlblock::OwnWaveLoopLegal(y, 0));
}

TEST_CASE("EE fix F4: the lookahead answer loops instead of spending a looping Wave's last counter")
{
    for (const int arm : { 1, 0 })
    {
        CAPTURE(arm);
        heurarm::t_arm[static_cast<int>(heurarm::EE_ANSWER_LOOP)] = static_cast<std::int8_t>(arm);
        GameState x = LoopBoard(1);
        std::vector<int> atk{ WFind(x, kWave) };
        ctrlblock::Plan plan;
        plan.by_atk = { { duel::kProjBase + kHoof } };
        ctrlblock::ForcePlanForTest(&plan);
        {
            const ctrlblock::AttackerAnswerModelScope scope;
            ResolveCombatDamage(x, atk, 0, /*collect_descs=*/false, 1);
        }
        ctrlblock::ForcePlanForTest(nullptr);
        REQUIRE(WFind(x, kWave) >= 0);                       // the Wave survives either way
        CHECK(WFind(x, duel::kProjBase + kHoof) < 0);        // its blocker is gone either way
        const int fc = x.battlefield[static_cast<std::size_t>(WFind(x, kWave))].fade_counters;
        if (arm == 1)
        {
            CHECK(fc == 5);                                   // the loop: the Wave back with fresh counters
            CHECK(ctrlblock::OwnWaveLoopLegal(x, 0));         // the lock survives
        }
        else
        {
            CHECK(fc == 0);                                   // the old answer: the last counter spent
            CHECK_FALSE(ctrlblock::OwnWaveLoopLegal(x, 0));
        }
        CHECK(x.players[1].life == gamesetup::StartingLife());   // blocked: no damage through
    }
    heurarm::Clear();
    // With counters to spare (5), the single exile keeps the loop legal: it stands (the Wave stays in combat).
    GameState z = LoopBoard(5);
    std::vector<int> atk{ WFind(z, kWave) };
    ctrlblock::Plan plan;
    plan.by_atk = { { duel::kProjBase + kHoof } };
    ctrlblock::ForcePlanForTest(&plan);
    {
        const ctrlblock::AttackerAnswerModelScope scope;
        ResolveCombatDamage(z, atk, 0, /*collect_descs=*/false, 1);
    }
    ctrlblock::ForcePlanForTest(nullptr);
    REQUIRE(WFind(z, kWave) >= 0);
    CHECK(z.battlefield[static_cast<std::size_t>(WFind(z, kWave))].fade_counters == 4);
}

TEST_CASE("EE fix F4: the real after-blockers window offers the loop first while it is legal; not for an unblocked Wave")
{
    for (const int arm : { 1, 0 })
    {
        CAPTURE(arm);
        heurarm::t_arm[static_cast<int>(heurarm::EE_ANSWER_LOOP)] = static_cast<std::int8_t>(arm);
        GameState x = LoopBoard(1);
        const std::vector<int> atk{ WFind(x, kWave) };
        const std::vector<std::vector<int>> rows{ { duel::kProjBase + kHoof } };
        duelhook::PrioritySite site;
        site.window = duelhook::Window::AfterBlockers;
        site.atk_idx = &atk;
        site.declared_n = 1;
        site.blocks = &rows;
        std::vector<duelresp::Option> menu;
        opresp::ActiveBlockExiles(x, site, menu);
        REQUIRE(menu.size() == (arm == 1 ? 2u : 1u));
        if (arm == 1)
        {
            CHECK(menu[0].label.find("loop") != std::string::npos);
            GameState g = x;
            menu[0].pay_active(g);
            CHECK(WFind(g, duel::kProjBase + kHoof) < 0);
            CHECK(g.battlefield[static_cast<std::size_t>(WFind(g, kWave))].fade_counters == 5);
        }
    }
    heurarm::Clear();
    GameState u = LoopBoard(3);
    const std::vector<int> atk{ WFind(u, kWave) };
    const std::vector<std::vector<int>> unblocked{ {} };
    CHECK(ctrlblock::LoopWouldBlinkUnblockedAttacker(u, atk, unblocked));
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterBlockers;
    site.atk_idx = &atk;
    site.declared_n = 1;
    site.blocks = &unblocked;
    std::vector<duelresp::Option> menu;
    opresp::ActiveBlockExiles(u, site, menu);
    CHECK(menu.empty());
}
