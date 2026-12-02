// Clerics cast order: enter-lifegain watchers before the creatures they watch (MTG_CLERICS_WATCHER_ORDER, heurarm
// CLERICS_WATCHER_ORDER; DEFAULT ON, PROVISIONAL -- the deck's cast order is the USER's call). ClericsProvider,
// DecisionProviders.cpp "ClericsProvider cast order".
//
// The finding (claude-play sweep seed 50014, 2026-12-02): T3 {Auriok Champion, Speaker of the Heavens} on the generic
// order tied at tier 10 and fell to plan order, Speaker first, so Champion missed Speaker's entry (life 23 instead of
// 24). The T4 lifelink swing then reached 26, not 27, Speaker's post-combat Angel was never live, and the T5 kill was
// unfindable at any depth and budget (the search does not permute a plan's casts on this deck).
//
// What is pinned:
//   1. the realised order: every watcher ahead of every other creature, whatever the plan order; lever off = the
//      generic order (plan order among creatures);
//   2. at apply level, the seed-50014 T3 board: {Speaker, Champion} in either plan order gains 3 (21 -> 24) with the
//      lever on, and the Speaker-first plan gains only 2 with it off;
//   3. the cast-order report names the tier.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& CoDef(const std::string& name)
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

const ClericsProvider& CoClerics()
{
    static const ClericsProvider p;
    return p;
}

// The lever for this thread, restored on scope exit.
struct CoWatcherArm
{
    explicit CoWatcherArm(bool on) { heurarm::t_arm[heurarm::CLERICS_WATCHER_ORDER] = on ? 1 : 0; }
    ~CoWatcherArm() { heurarm::t_arm[heurarm::CLERICS_WATCHER_ORDER] = -1; }
};

int g_co_num = 300;

void CoPut(GameState& s, const std::string& name)
{
    Permanent p;
    p.card             = CoDef(name).card;
    p.card.m_number    = g_co_num++;
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

// Main 1: `plains` untapped Plains (the land drop made), `board` on the battlefield (not sick), `hand` in hand.
GameState CoBoard(int plains, const std::vector<std::string>& board, const std::vector<std::string>& hand, int life)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.players[0].life = life;
    s.players[1].life = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    s.m_provider = &CoClerics();
    for (int k = 0; k < plains; ++k) { CoPut(s, "Plains"); }
    for (const std::string& n : board) { CoPut(s, n); }
    for (const std::string& n : hand)
    {
        Card c = CoDef(n).card;
        c.m_number = g_co_num++;
        s.players[0].hand.push_back(c);
    }
    for (int k = 0; k < 20; ++k)
    {
        Card c = CoDef("Plains").card;
        c.m_number = g_co_num++;
        s.players[0].library.push_back(c);
    }
    return s;
}

Action CoCast(const GameState& s, const std::string& name)
{
    const CardDefinition& d = CoDef(name);
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def       = &d;
    a.cost      = EffectiveSpellCost(d, s, 1);
    a.card_mv   = d.card.m_mana_cost.ManaValue();
    return a;
}

// The order an apply site realises: the shared comparator, the deck's arrangement, the payable fallback.
std::vector<std::string> CoRealised(const GameState& s, const std::vector<std::string>& plan_order)
{
    std::vector<Action> acts;
    for (const std::string& n : plan_order) { acts.push_back(CoCast(s, n)); }
    std::vector<int> ord(acts.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = static_cast<int>(i); }
    std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    ApplyDeckCastArrangement(s, acts, ord);
    ApplyPayableCastOrder(s, acts, ord);
    std::vector<std::string> v;
    for (int i : ord) { v.push_back(acts[static_cast<std::size_t>(i)].card_name.str()); }
    return v;
}

// Apply a plan of these casts (in this plan order) through the rollout apply.
GameState CoApply(GameState s, const std::vector<std::string>& plan_order)
{
    TurnSolver::Plan plan;
    for (const std::string& n : plan_order) { plan.actions.push_back(CoCast(s, n)); }
    plan.land_decided = true;
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    return s;
}

bool CoOnBattlefield(const GameState& s, const std::string& name)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_name.str() == name; });
}
}   // namespace

TEST_CASE("Clerics cast order: an enter-lifegain watcher casts before the creatures it watches")
{
    const GameState s = CoBoard(20, {}, {}, gamesetup::StartingLife());
    const std::string warden = "Soul Warden", attend = "Soul's Attendant", champ = "Auriok Champion";
    const std::string speaker = "Speaker of the Heavens", mother = "Mother of Runes", hunter = "Fiend Hunter";

    SUBCASE("lever on: watchers first whatever the plan order")
    {
        CoWatcherArm on(true);
        CHECK(CoRealised(s, { speaker, champ }) == std::vector<std::string>{ champ, speaker });
        CHECK(CoRealised(s, { champ, speaker }) == std::vector<std::string>{ champ, speaker });
        const std::vector<std::string> r = CoRealised(s, { mother, hunter, champ, speaker, warden });
        REQUIRE(r.size() == 5);
        // The two watchers lead (between them plan order: they see each other once either way), then the rest.
        CHECK(((r[0] == champ && r[1] == warden) || (r[0] == warden && r[1] == champ)));
        CHECK(std::find(r.begin() + 2, r.end(), mother) != r.end());
        CHECK(std::find(r.begin() + 2, r.end(), hunter) != r.end());
        CHECK(std::find(r.begin() + 2, r.end(), speaker) != r.end());
        CHECK(CoRealised(s, { speaker, attend })[0] == attend);
        CHECK(CoClerics().CastOrderRank(s, CoDef(champ)) < CoClerics().CastOrderRank(s, CoDef(speaker)));
        CHECK(CoClerics().CastOrderTierName(CoClerics().CastOrderRank(s, CoDef(warden))) != nullptr);
    }
    SUBCASE("lever off: the generic order (creatures tie, plan order stands)")
    {
        CoWatcherArm off(false);
        CHECK(CoRealised(s, { speaker, champ }) == std::vector<std::string>{ speaker, champ });
        CHECK(CoRealised(s, { champ, speaker }) == std::vector<std::string>{ champ, speaker });
        CHECK(CoClerics().CastOrderRank(s, CoDef(champ)) == CoClerics().CastOrderRank(s, CoDef(speaker)));
        CHECK(CoClerics().CastOrderTierName(CoClerics().CastOrderRank(s, CoDef(warden))) == nullptr);
    }
}

TEST_CASE("Clerics cast order: seed 50014 T3 -- {Speaker, Champion} beside a Soul Warden gains 3, not 2")
{
    // The sweep's T3 board: Plains, Cavern (here a Plains), Plains; Soul Warden and Leonin Relic-Warder out; life 21.
    const GameState s = CoBoard(3, { "Soul Warden", "Leonin Relic-Warder" },
                                { "Auriok Champion", "Speaker of the Heavens" }, 21);
    {
        CoWatcherArm on(true);
        for (const auto& plan : { std::vector<std::string>{ "Speaker of the Heavens", "Auriok Champion" },
                                  std::vector<std::string>{ "Auriok Champion", "Speaker of the Heavens" } })
        {
            const GameState t = CoApply(s, plan);
            REQUIRE(CoOnBattlefield(t, "Auriok Champion"));
            REQUIRE(CoOnBattlefield(t, "Speaker of the Heavens"));
            CHECK(t.players[0].life == 24);   // Warden on both entries, Champion on Speaker's
        }
    }
    {
        CoWatcherArm off(false);
        const GameState t = CoApply(s, { "Speaker of the Heavens", "Auriok Champion" });
        REQUIRE(CoOnBattlefield(t, "Auriok Champion"));
        CHECK(t.players[0].life == 23);       // the defect: Champion entered after Speaker
    }
}
