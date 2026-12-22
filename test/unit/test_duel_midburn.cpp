// MIDRANGE BURN IN DUELS (logs/duel/midburn/audit.md; duel-audit-round2.md R2-33): the 1v1-specific rules gaps the
// stage-1 -> 2 audit found.
//   * Planeswalkers in a duel: a projected walker carries its real loyalty (it had 0, so one damage there killed the
//     real one), loyalty lost in the other state crosses as MsgKind::Loyalty, a death as Dies.
//   * Attacking a planeswalker (CR 506.3, 508.1b): the searched attack assignment (combat suffix walker groups) routes
//     an attacker's player-bound damage to the walker's loyalty in the shared combat core; the fan offers it.
//   * Fireblast's "sacrifice two Mountains" reads the land's CURRENT type (an islandized Mountain does not pay).
//   * The wire form of Given carries the projected loyalty.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/AIEngine.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/DamageReflection.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/GameEngine.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "duel/DuelWire.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int Count(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}

const duel::Msg* First(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    for (const duel::Msg& x : m) { if (x.kind == k) { return &x; } }
    return nullptr;
}

bool InGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

// Burn's state with a real Chandra (number 7, loyalty `loy`), projected into a fresh attacker state.
struct Pair
{
    GameState burn = Fresh();
    GameState att = Fresh();
    duel::Given g;
    explicit Pair(int loy)
    {
        const int ci = Put(burn, "Chandra, Torch of Defiance", 7);
        burn.battlefield[static_cast<std::size_t>(ci)].loyalty = loy;
        g = duel::Project(att, duel::Snapshot(burn));
    }
    int Proj() const { return Find(att, duel::kProjBase + 7); }
};

bool walker_gone_at_first_strike_priority = false;
bool CheckWalkerAtFirstStrikePriority(GameState& s, duelhook::PrioritySite& site)
{
    if (site.kind == duelhook::PrioritySite::Kind::CombatDamage && site.first_strike_step)
    { walker_gone_at_first_strike_priority = Find(s, duel::kProjBase + 7) < 0; }
    return false;
}
}  // namespace

TEST_CASE("midburn duel: a projected planeswalker carries its real loyalty")
{
    LoadCards();
    Pair p(5);
    REQUIRE(p.Proj() >= 0);
    const Permanent& w = p.att.battlefield[static_cast<std::size_t>(p.Proj())];
    CHECK(w.controller_index == 1);
    CHECK(w.card.HasType(CardType::Planeswalker));
    CHECK(w.loyalty == 5);
    // Nothing happened: no message about it.
    CHECK(Count(duel::Diff(p.att, p.g, duel::Channel::Full), duel::MsgKind::Loyalty) == 0);
    CHECK(Count(duel::Diff(p.att, p.g, duel::Channel::Full), duel::MsgKind::Destroy) == 0);
}

TEST_CASE("midburn duel: loyalty lost by the projection crosses as Loyalty; the owner's walker keeps the rest")
{
    LoadCards();
    Pair p(5);
    p.att.battlefield[static_cast<std::size_t>(p.Proj())].loyalty = 2;   // three damage dealt there
    const std::vector<duel::Msg> m = duel::Diff(p.att, p.g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Loyalty) == 1);
    CHECK(First(m, duel::MsgKind::Loyalty)->amount == 3);
    CHECK(duel::Apply(p.burn, m));
    const int bi = Find(p.burn, 7);
    REQUIRE(bi >= 0);
    CHECK(p.burn.battlefield[static_cast<std::size_t>(bi)].loyalty == 2);
}

TEST_CASE("midburn duel: Loyalty to 0 in the owner's state is a state-based death (704.5i)")
{
    LoadCards();
    GameState burn = Fresh();
    const int ci = Put(burn, "Chandra, Torch of Defiance", 7);
    burn.battlefield[static_cast<std::size_t>(ci)].loyalty = 3;
    std::vector<duel::Msg> m;
    m.push_back(duel::Msg{ duel::MsgKind::Loyalty, 7, 3, "Chandra, Torch of Defiance" });
    CHECK(duel::Apply(burn, m));
    CHECK(Find(burn, 7) < 0);
    CHECK(InGraveyard(burn, 0, 7));
}

TEST_CASE("midburn duel: an attacker pinned at the walker damages its loyalty, not the player (CR 506.3, 510.1c)")
{
    LoadCards();
    Pair p(5);
    GameState& s = p.att;
    s.phase = Phase::Combat;
    const int a = Put(s, "Monastery Swiftspear", 20);      // 1/2, pinned at Chandra
    const int b = Put(s, "Monastery Swiftspear", 21);      // 1/2, at the player
    s.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(duel::kProjBase + 7), dmgrx::AttackPwAttackerCode(20) };
    CHECK(dmgrx::AttackPwTarget(s, 20) == duel::kProjBase + 7);
    CHECK(dmgrx::AttackPwTarget(s, 21) == 0);
    ResolveCombatDamage(s, { a, b }, /*exalted_bonus=*/0, /*collect_descs=*/false);
    CHECK(s.players[1].life == 19);
    REQUIRE(p.Proj() >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(p.Proj())].loyalty == 4);
    const std::vector<duel::Msg> m = duel::Diff(s, p.g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Loyalty) == 1);
    CHECK(First(m, duel::MsgKind::Loyalty)->amount == 1);
}

TEST_CASE("midburn duel: lethal combat damage at the walker kills it there and in the owner's state")
{
    LoadCards();
    Pair p(5);
    GameState& s = p.att;
    s.phase = Phase::Combat;
    const int a = Put(s, "Chandra's Incinerator", 20);     // 6/6 trample, pinned at Chandra
    s.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(duel::kProjBase + 7), dmgrx::AttackPwAttackerCode(20) };
    ResolveCombatDamage(s, { a }, 0, false);
    CHECK(s.players[1].life == 20);                       // nothing reached the player (no trample past a walker)
    CHECK(p.Proj() < 0);
    const std::vector<duel::Msg> m = duel::Diff(s, p.g, duel::Channel::Full);
    CHECK(Count(m, duel::MsgKind::Loyalty) == 0);
    REQUIRE(Count(m, duel::MsgKind::Dies) == 1);
    CHECK(duel::Apply(p.burn, m));
    CHECK(Find(p.burn, 7) < 0);
    CHECK(InGraveyard(p.burn, 0, 7));
}

TEST_CASE("midburn duel: a walker killed by first strike is gone before priority and regular damage")
{
    LoadCards();
    Pair p(1);
    GameState& s = p.att;
    s.phase = Phase::Combat;
    const int ds = Put(s, "Swiftblade Vindicator", 20);   // first-strike damage kills Chandra
    const int reg = Put(s, "Monastery Swiftspear", 21);   // regular damage still reaches the player
    s.scripted_combat_reflect = { dmgrx::AttackPwWalkerCode(duel::kProjBase + 7), dmgrx::AttackPwAttackerCode(20) };
    walker_gone_at_first_strike_priority = false;
    const auto previous = duelhook::t_priority;
    duelhook::t_priority = &CheckWalkerAtFirstStrikePriority;
    ResolveCombatDamage(s, { ds, reg }, 0, false);
    duelhook::t_priority = previous;
    CHECK(walker_gone_at_first_strike_priority);
    CHECK(p.Proj() < 0);
    CHECK(s.players[1].life == 19);   // neither hit of the double striker spills to the player
    CHECK(InGraveyard(s, 1, duel::kProjBase + 7));
}

TEST_CASE("midburn duel: a damage spell's zero-loyalty walker dies at the resolution checkpoint")
{
    LoadCards();
    Pair p(3);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CardOf("Lightning Bolt", 30);
    e.controller_index = 0;
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = p.Proj();
    e.targets.push_back(t);
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    REQUIRE(bolt != nullptr);
    EffectHandler::Resolve(p.att, e, *bolt);
    REQUIRE(p.Proj() >= 0);   // resolution lowers loyalty; the SBA follows it
    CHECK(p.att.battlefield[static_cast<std::size_t>(p.Proj())].loyalty == 0);
    GameState executor = p.att;
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(ai);
    MtgTestSeam::GeCheckSba(ge, executor);
    LegendRuleSbaCheckpoint(p.att);   // the rollout's post-resolution checkpoint
    CHECK(Find(executor, duel::kProjBase + 7) < 0);
    CHECK(InGraveyard(executor, 1, duel::kProjBase + 7));
    CHECK(p.Proj() < 0);
    CHECK(InGraveyard(p.att, 1, duel::kProjBase + 7));
    const std::vector<duel::Msg> m = duel::Diff(p.att, p.g, duel::Channel::Full);
    const std::vector<duel::Msg> executor_m = duel::Diff(executor, p.g, duel::Channel::Full);
    CHECK(Count(executor_m, duel::MsgKind::Loyalty) == 0);
    CHECK(Count(executor_m, duel::MsgKind::Dies) == 1);
    CHECK(Count(m, duel::MsgKind::Loyalty) == 0);
    CHECK(Count(m, duel::MsgKind::Dies) == 1);
}

TEST_CASE("midburn duel: without a pin every attacker still hits the player (byte-identical combat)")
{
    LoadCards();
    Pair p(5);
    GameState& s = p.att;
    s.phase = Phase::Combat;
    const int a = Put(s, "Chandra's Incinerator", 20);
    ResolveCombatDamage(s, { a }, 0, false);
    CHECK(s.players[1].life == 14);
    REQUIRE(p.Proj() >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(p.Proj())].loyalty == 5);
}

TEST_CASE("midburn duel: the walker codes sit after the hold codes and are skipped as declaration codes")
{
    std::vector<int> combat = { dmgrx::AttackHoldCode(9), dmgrx::AttackPwWalkerCode(700007),
                                dmgrx::AttackPwAttackerCode(20), dmgrx::AttackPwAttackerCode(21), 0 };
    CHECK(dmgrx::LeadingAttackHolds(combat) == 4u);
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::AttackPwWalkerCode(1)));
    CHECK_FALSE(dmgrx::IsAttackHoldCode(dmgrx::AttackPwAttackerCode((1 << 24) - 1)));
    CHECK_FALSE(dmgrx::IsOrderCode(dmgrx::AttackPwAttackerCode((1 << 24) - 1)));
    CHECK(dmgrx::AttackPwWalkerCode((1 << 24) - 1) > dmgrx::kAttackPwAttackerBase);
    CHECK(dmgrx::AttackPwAttackerCode((1 << 24) - 1) > dmgrx::kOrderPinBase);
}

TEST_CASE("midburn duel: the searched attack fan offers sending the attacker at an opposing walker")
{
    LoadCards();
    GameState s = Fresh();
    s.phase = Phase::PreCombatMain;
    const int sw = Put(s, "Monastery Swiftspear", 20);
    s.battlefield[static_cast<std::size_t>(sw)].entered_this_turn = false;
    const int ci = Put(s, "Chandra, Torch of Defiance", 30, /*controller=*/1);
    s.battlefield[static_cast<std::size_t>(ci)].loyalty = 4;
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(CardOf("Mountain", 100 + i)); }
    bool base = false, at_walker = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const std::vector<int> c = dmgrx::CombatPinsOf(p.reflect_targets);
        const bool pw = dmgrx::HasAttackPwCodes(c);
        if (!pw && p.actions.empty()) { base = true; }
        if (pw && p.actions.empty())
        {
            GameState t = s;
            t.scripted_combat_reflect = c;
            at_walker = at_walker || dmgrx::AttackPwTarget(t, 20) == 30;
        }
    }
    CHECK(base);
    CHECK(at_walker);
}

TEST_CASE("midburn duel: no opposing walker -> no attack variant (inert)")
{
    LoadCards();
    GameState s = Fresh();
    s.phase = Phase::PreCombatMain;
    const int sw = Put(s, "Monastery Swiftspear", 20);
    s.battlefield[static_cast<std::size_t>(sw)].entered_this_turn = false;
    for (int i = 0; i < 10; ++i) { s.players[0].library.push_back(CardOf("Mountain", 100 + i)); }
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { CHECK_FALSE(dmgrx::HasAttackPwCodes(p.reflect_targets)); }
}

TEST_CASE("midburn duel: Fireblast cannot sacrifice a Mountain that Spreading Seas made an Island")
{
    LoadCards();
    GameState s = Fresh();
    Put(s, "Mountain", 1);
    Put(s, "Mountain", 2);
    Put(s, "Mountain", 3);
    CHECK(FireblastMountains(s, 0).size() == 3u);
    Put(s, "Spreading Seas", 50, /*controller=*/1);
    s.battlefield.back().aura_attached_to = 2;
    CHECK(FireblastMountains(s, 0).size() == 2u);
}

TEST_CASE("midburn duel: Given's projected loyalty survives the wire round trip (absent key = none)")
{
    duel::Given g;
    g.loyalty.emplace_back(700007, 4);
    const duel::Given back = duel::wire::GivenFromJson(duel::wire::GivenToJson(g));
    REQUIRE(back.loyalty.size() == 1u);
    CHECK(back.loyalty[0].first == 700007);
    CHECK(back.loyalty[0].second == 4);
    const duel::Given none = duel::wire::GivenFromJson(duel::wire::GivenToJson(duel::Given{}));
    CHECK(none.loyalty.empty());
    CHECK(std::string(duel::wire::MsgKindWire(duel::MsgKind::Loyalty)) == "Loyalty");
}

TEST_CASE("midburn duel: MTG_DUEL_PW_LEAF values the defender's walker in the block search's leaf")
{
    LoadCards();
    GameState s = Fresh();   // the attacker's state: player 1 defends
    const int ci = Put(s, "Chandra, Torch of Defiance", 30, /*controller=*/1);
    s.battlefield[static_cast<std::size_t>(ci)].loyalty = 4;
    GameState dead = s;
    dead.battlefield.erase(dead.battlefield.begin() + ci);
    const DecisionProvider* prov = &ResolveProvider(s);
    heurarm::t_arm[heurarm::DUEL_PW_LEAF] = 0;
    CHECK(duel::DefenderLeaf(s, prov).board == duel::DefenderLeaf(dead, prov).board);
    heurarm::t_arm[heurarm::DUEL_PW_LEAF] = 1;
    CHECK(duel::DefenderLeaf(s, prov).board == duel::DefenderLeaf(dead, prov).board + 8);   // MV 4 + loyalty 4
    CHECK(duel::DefenderLeaf(dead, prov) < duel::DefenderLeaf(s, prov));
    heurarm::t_arm[heurarm::DUEL_PW_LEAF] = -1;
}
