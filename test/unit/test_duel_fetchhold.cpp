// duel-fetchhold (2026-12-27): on a duel side EVERY activated fetch can be played and kept uncracked (the legacy
// immediate-fetch shim for Scalding Tarn / Polluted Delta / fetch_hold_human_only is goldfish-only:
// LegacyImmediateOutsideMill, DecisionProviders.cpp); the held fetch cracks later where the line needs it (the
// crack-first roots); and the end-of-opponent's-turn crack scores HOLD first, so a crack that only ties the hold keeps
// the life (MTG_DUEL_EOT_HOLD_TIES; DuelRunner.cpp SearchFetchCrack, EotCrackTargetOf / EotCrackPickOf).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& FhDef(const std::string& name)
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
Card FhCard(const std::string& name, int number)
{
    Card c = FhDef(name).card;
    c.m_number = number;
    return c;
}
void FhPut(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = FhCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
struct LandLife
{
    bool saved = duelhook::t_land_life;
    int fm = duelhook::t_fetch_mode;
    explicit LandLife(bool on) { duelhook::t_land_life = on; if (on) { duelhook::t_fetch_mode = 3; } }
    ~LandLife() { duelhook::t_land_life = saved; duelhook::t_fetch_mode = fm; }
};
// Turn 3, pre-combat main, 13 life (the census game's Cyclone), library Island / Mountain / Steam Vents + filler.
GameState FhBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 13;
    s.players[1].life = 20;
    s.own_death_live = true;
    s.players[0].library.push_back(FhCard("Island", 60));
    s.players[0].library.push_back(FhCard("Mountain", 61));
    s.players[0].library.push_back(FhCard("Steam Vents", 62));
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(FhCard("Street Wraith", 70 + i)); }
    return s;
}
bool IsTarnCrack(const Action& a) { return TurnSolver::IsLandSearchActivation(a) && a.card_name == "Scalding Tarn"; }
bool CastsPonder(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Ponder") { return true; } }
    return false;
}
bool Cracks(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions) { if (IsTarnCrack(a)) { return true; } }
    return false;
}
// The fetch_target of every enumerated plan that plays Scalding Tarn from hand.
std::set<std::string> TarnDrops(const GameState& s)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    { if (p.land_to_play == "Scalding Tarn") { out.insert(p.fetch_target); } }
    return out;
}
}  // namespace

TEST_CASE("duel-fetchhold: a duel side may play Scalding Tarn and keep it uncracked (goldfish keeps the immediate route)")
{
    const CardDefinition& tarn = FhDef("Scalding Tarn");
    {   // goldfish: the legacy shim -- resolved on play, every drop names a target, no held drop
        LandLife off(false);
        GameState s = FhBase();
        s.players[0].hand.push_back(FhCard("Scalding Tarn", 50));
        CHECK(FetchResolvesOnPlay(s, tarn));
        const std::set<std::string> d = TarnDrops(s);
        REQUIRE_FALSE(d.empty());
        CHECK(d.count("") == 0);
    }
    LandLife duel(true);
    {   // nothing in hand needs the mana: the held drop is THE Tarn option (the timing fold drops every crack-on-play,
        // each makes the same empty action set and pays 1-3 life) -- before the fix this was "crack or no land"
        GameState s = FhBase();
        s.players[0].hand.push_back(FhCard("Scalding Tarn", 50));
        CHECK_FALSE(FetchResolvesOnPlay(s, tarn));
        CHECK(FetchCrackOnPlayOffered(s, tarn));
        const std::set<std::string> d = TarnDrops(s);
        CHECK(d == std::set<std::string>{ "" });
    }
    {   // Ponder ({U}) and no blue source: the crack-on-play into a blue land survives beside the held drop
        GameState s = FhBase();
        s.players[0].hand.push_back(FhCard("Scalding Tarn", 50));
        s.players[0].hand.push_back(FhCard("Ponder", 51));
        bool held = false, crack_ponder = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            if (p.land_to_play != "Scalding Tarn") { continue; }
            if (p.fetch_target.empty() && !CastsPonder(p)) { held = true; }
            if (!p.fetch_target.empty() && CastsPonder(p)) { crack_ponder = true; }
        }
        CHECK(held);
        CHECK(crack_ponder);
    }
    {   // Polluted Delta, the shim's other name, follows the same rule
        GameState s = FhBase();
        CHECK_FALSE(FetchResolvesOnPlay(s, FhDef("Polluted Delta")));
    }
}

TEST_CASE("duel-fetchhold: a held Scalding Tarn cracks in a later main exactly when the line needs its land")
{
    LandLife duel(true);
    {   // Tarn held from an earlier turn, Ponder in hand, no blue source: crack first (pre-cast), then Ponder
        GameState s = FhBase();
        s.players[0].lands_played_this_turn = 1;
        s.deck_has_land_search = true;
        FhPut(s, "Scalding Tarn", 40);
        s.players[0].hand.push_back(FhCard("Ponder", 51));
        bool found = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            if (!CastsPonder(p)) { continue; }
            CHECK(Cracks(p));   // the only blue mana is the fetched land
            CHECK(p.land_search_act_slot != TurnSolver::kLandSlotAfterCasts);
            GameState g = s;
            TurnSolver::ApplyPlan(g, p, /*is_pre_combat=*/true);
            bool tarn_left = false, ponder_cast = false;
            for (const Permanent& q : g.battlefield) { tarn_left = tarn_left || q.card.m_name == "Scalding Tarn"; }
            for (const Card& c : g.players[0].graveyard) { ponder_cast = ponder_cast || c.m_name == "Ponder"; }
            if (ponder_cast && !tarn_left) { found = true; CHECK(g.players[0].life <= 12); }
        }
        CHECK(found);
    }
    {   // nothing to fund: no surviving plan cracks it (the unneeded crack waits; "do nothing" keeps the life)
        GameState s = FhBase();
        s.players[0].lands_played_this_turn = 1;
        s.deck_has_land_search = true;
        FhPut(s, "Scalding Tarn", 40);
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        { CHECK_FALSE(Cracks(p)); }
    }
}

TEST_CASE("duel-fetchhold: the end-of-turn crack holds on a tie and cracks only when strictly better")
{
    using duel::BoundaryKey;
    // Scored order with hold first: candidate 0 = hold, 1..n = the targets; hold last: 0..n-1 targets, n = hold.
    CHECK(duel::EotCrackTargetOf(0, 2, true) == -1);
    CHECK(duel::EotCrackTargetOf(1, 2, true) == 0);
    CHECK(duel::EotCrackTargetOf(2, 2, true) == 1);
    CHECK(duel::EotCrackTargetOf(0, 2, false) == 0);
    CHECK(duel::EotCrackTargetOf(2, 2, false) == -1);
    BoundaryKey base;
    base.leaf.tier = 1;
    base.leaf.clock = 4;
    base.leaf.life = 0;
    // (1) The hold's playout cracked the fetch itself in a main where the line needed the land: same life, same board
    // -- an exact tie. Hold-first keeps the fetch (the crack happens in that main, when needed); hold-last cracked.
    {
        const BoundaryKey hold = base, crack = base;
        const int first = duel::BoundaryBest({ hold, crack });
        CHECK(duel::EotCrackPickOf(first, 1, true) == 1);    // 1 == n_targets: hold on
        const int last = duel::BoundaryBest({ crack, hold });
        CHECK(duel::EotCrackPickOf(last, 1, false) == 0);    // the old order: the tie cracked
    }
    // (2) The hold's playout never needed the land: the hold kept the life point -- hold in both orders.
    {
        BoundaryKey hold = base;
        hold.leaf.life = base.leaf.life + 1;
        CHECK(duel::EotCrackPickOf(duel::BoundaryBest({ hold, base }), 1, true) == 1);
        CHECK(duel::EotCrackPickOf(duel::BoundaryBest({ base, hold }), 1, false) == 1);
    }
    // (3) A shock target entering tapped for free where the hold's turn paid 2 for it untapped: the crack is strictly
    // better on life -- cracked in both orders. Likewise a crack whose land enables a creature (board).
    {
        BoundaryKey crack = base;
        crack.leaf.life = base.leaf.life + 2;
        CHECK(duel::EotCrackPickOf(duel::BoundaryBest({ base, base, crack }), 2, true) == 1);
        BoundaryKey dev = base;
        dev.leaf.board = 3;
        CHECK(duel::EotCrackPickOf(duel::BoundaryBest({ base, dev, base }), 2, true) == 0);
    }
    // (4) BoundaryBetter is SearchBoundary's comparison: alive, then won, then the leaf, then the resources.
    {
        BoundaryKey dead = base;
        dead.alive = 0;
        dead.leaf.life = 99;
        CHECK(duel::BoundaryBetter(base, dead));
        BoundaryKey res = base;
        res.res = 2;
        CHECK(duel::BoundaryBetter(res, base));
        CHECK_FALSE(duel::BoundaryBetter(base, base));
    }
}
