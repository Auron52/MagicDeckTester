// Control-deck package P3 (central LoseLife / GainLife + Everybody Lives!), 2026-12-25. Every case is prefixed "P3 "
// so the integrator can filter them (-tc='P3*'). Sections, in commit order:
//   * helper   -- LoseLife / PayLife / CanPayLifeNow and the per-player this-turn locks (GameState::turn_player_locks):
//                 byte-identity with no lock, the per-player lock, the untap reset, the state-key folds.
//   * migrate  -- identity guards for migrated sites (ApplyLoseLife / Grim Tutor, the armed damage event).
//   * game end -- OpponentHasLost / SelfHasLost / SbaCheckpoint / MarkLostOnDraw under "can't lose or win".
//   * 119.8    -- life payments refused under "can't lose life" (shock land, Toxic Deluge's X).
//   * card     -- Everybody Lives!: params, the shared resolver, executor == rollout on the enumerated cast.
// Written ahead of compilation (write-ahead batch): NOT built.
#include <doctest/doctest.h>
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"
#include <string>
#include <vector>

namespace
{
const CardDefinition& P3Def(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card P3Card(const char* name, int number)
{
    Card c = P3Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& P3Put(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = P3Card(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
// Our main phase with `plains` untapped Plains (numbers 20..) and a library of Plains.
GameState P3Board(int plains = 2)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < plains; ++k) { P3Put(s, "Plains", 20 + k); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(P3Card("Plains", 40 + k)); }
    return s;
}
// The executor's stack-resolve callback: TakeTurn puts the cast on the stack and hands resolution to the caller
// (the same helper as the other executor == rollout tests, e.g. test_boars_cards.cpp ResolveAllSh).
void P3ResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
constexpr std::uint8_t kAllLocks = 0xFF;   // what Everybody Lives! sets: every lock for both players
}   // namespace

// =====================================================================================================================
// helper
// =====================================================================================================================

TEST_CASE("P3 helper: LoseLife and PayLife are the raw subtraction while no lock is set")
{
    GameState s = P3Board();
    REQUIRE(s.turn_player_locks == 0);
    CHECK(LoseLife(s, 1, 3) == 3);
    CHECK(s.players[1].life == 17);
    CHECK(LoseLife(s, 0, 0) == 0);
    CHECK(s.players[0].life == 20);
    // A refactor does not change the raw semantics, even for a negative amount (no site passes one).
    CHECK(LoseLife(s, 0, -2) == -2);
    CHECK(s.players[0].life == 22);
    PayLife(s, 0, 2);
    CHECK(s.players[0].life == 20);
    CHECK(CanPayLifeNow(s, 0, 5));
    CHECK_FALSE(PlayerCantLoseLifeNow(s, 0));
    CHECK_FALSE(PlayerCantLoseGameNow(s, 1));
    CHECK(PlayerTargetableBy(s, 1, 0));
}

TEST_CASE("P3 helper: the 'can't lose life' lock is per player and blocks payment, not the subtraction of a payment")
{
    GameState s = P3Board();
    s.turn_player_locks = GameState::kLockNoLifeLoss;   // players[0] only
    CHECK(LoseLife(s, 0, 5) == 0);
    CHECK(s.players[0].life == 20);
    CHECK(LoseLife(s, 1, 5) == 5);                      // the other player is not protected
    CHECK(s.players[1].life == 15);
    CHECK_FALSE(CanPayLifeNow(s, 0, 1));                // CR 119.8
    CHECK(CanPayLifeNow(s, 0, 0));                      // paying 0 life is always possible
    CHECK(CanPayLifeNow(s, 1, 1));
    // A 2HG second head (index 2) is the opposing team: index 1's bit.
    s.turn_player_locks = static_cast<std::uint8_t>(GameState::kLockNoLifeLoss << 1);
    CHECK(PlayerCantLoseLifeNow(s, 2));
}

TEST_CASE("P3 helper: the locks reset at the executor's untap step")
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    GameEngine ge(eng);
    GameState s = P3Board();
    s.turn_player_locks = kAllLocks;
    MtgTestSeam::GeUntapStep(ge, s);
    CHECK(s.turn_player_locks == 0);
}

TEST_CASE("P3 helper: the dominance key folds turn_player_locks only when set")
{
    auto snap = [](std::uint8_t locks)
    {
        GameState s = P3Board();
        s.step = Step::Untap;
        s.turn_player_locks = locks;
        return dominance::Build(s, DefaultProvider());
    };
    const dominance::DomSnap none = snap(0);
    const dominance::DomSnap all  = snap(kAllLocks);
    REQUIRE(none.comparable);
    REQUIRE(all.comparable);
    CHECK(none.exact != all.exact);
    CHECK(snap(GameState::kLockNoLifeLoss).exact != all.exact);
}

// =====================================================================================================================
// migrate (identity guards)
// =====================================================================================================================

TEST_CASE("P3 migrate: ApplyLoseLifeOnResolve (Grim Tutor) loses its 3 life exactly as before")
{
    GameState s = P3Board();
    ApplyLoseLifeOnResolve(s, 0, P3Def("Grim Tutor"));
    CHECK(s.players[0].life == 17);
    // The P7 entry point with a computed amount (Reanimate's MV).
    ApplyLoseLife(s, 0, 6, "Reanimate");
    CHECK(s.players[0].life == 11);
    ApplyLoseLife(s, 0, 0, "Reanimate");               // an X = 0 card loses nothing
    CHECK(s.players[0].life == 11);
}

TEST_CASE("P3 migrate: an armed lethal ApplyLoseLife parks own death through the ONE SbaCheckpoint")
{
    GameState s = P3Board();
    s.dmg_events_armed = true;
    s.own_death_live   = true;
    s.players[0].life  = 3;
    ApplyLoseLife(s, 0, 3, "Grim Tutor");
    CHECK(s.players[0].life == dmgev::kLostLife);
    CHECK(SelfHasLost(s));
}

TEST_CASE("P3 migrate: under the lock the armed damage event is still DEALT but removes no life")
{
    GameState s = P3Board();
    s.dmg_events_armed = true;
    s.turn_player_locks = kAllLocks;
    const int dealt = dmgev::DealDamageEvent(s, 0, /*src_is_creature=*/false, /*combat=*/false, 0, /*to_opp=*/4, 0,
                                             "test burn");
    CHECK(dealt == 4);                                                  // dealt (Tamanoa would see it)
    CHECK(s.players[1].life == 20);                                     // no life lost
    CHECK((s.player_dealt_damage_this_turn[1] & GameState::kDealtDamage) != 0);   // Needle Drop still sees it
}

// =====================================================================================================================
// game end
// =====================================================================================================================

TEST_CASE("P3 game end: 'can't lose or win' suspends OpponentHasLost, SelfHasLost and the draw loss")
{
    GameState s = P3Board();
    s.players[1].life = 0;
    CHECK(OpponentHasLost(s));
    s.turn_player_locks = static_cast<std::uint8_t>(GameState::kLockNoLose << 1);   // the opponent can't lose
    CHECK_FALSE(OpponentHasLost(s));
    s.turn_player_locks = GameState::kLockNoWin;                                    // we can't win
    CHECK_FALSE(OpponentHasLost(s));
    s.turn_player_locks = kAllLocks;
    CHECK_FALSE(OpponentHasLost(s));
    // Poison persists: once the lock resets, the next check sees it.
    s.players[1].life = 20;
    s.players[1].poison_counters = 10;
    CHECK_FALSE(OpponentHasLost(s));
    s.turn_player_locks = 0;
    CHECK(OpponentHasLost(s));
    // Own death and the empty-library draw (consumed under the lock, CR 704.5b).
    GameState o = P3Board();
    o.turn_player_locks = kAllLocks;
    o.players[0].life = 0;
    CHECK_FALSE(SelfHasLost(o));
    MarkLostOnDraw(o);
    CHECK_FALSE(o.player_lost_on_draw);
    o.turn_player_locks = 0;
    MarkLostOnDraw(o);
    CHECK(o.player_lost_on_draw);
}

TEST_CASE("P3 game end: SbaCheckpoint parks nothing and ends nothing while both players are protected")
{
    GameState s = P3Board();
    s.dmg_events_armed = true;
    s.own_death_live   = true;
    s.turn_player_locks = kAllLocks;
    s.players[0].life = 0;          // reachable only through a path that bypassed the lock; must not be parked
    s.players[1].life = 0;
    CHECK_FALSE(dmgev::SbaCheckpoint(s));
    CHECK(s.players[0].life == 0);
    s.turn_player_locks = 0;
    CHECK(dmgev::SbaCheckpoint(s));
    CHECK(s.players[0].life == dmgev::kLostLife);
}

// =====================================================================================================================
// CR 119.8
// =====================================================================================================================

TEST_CASE("P3 119.8: a shock land enters tapped and Toxic Deluge's X life is unpayable under 'can't lose life'")
{
    GameState s = P3Board();
    s.turn_player_locks = kAllLocks;
    CHECK(LandWouldEnterTapped(s, P3Def("Sacred Foundry"), /*allow_pay_life=*/true, 0));
    CHECK_FALSE(LandEntryHasChoice(s, P3Def("Sacred Foundry"), 0));
    const CardDefinition& deluge = P3Def("Toxic Deluge");
    s.turn_player_locks = 0;
    CHECK(AllCreaturesMinusXLifePayable(s, 0, deluge, 3));
    s.turn_player_locks = kAllLocks;
    CHECK_FALSE(AllCreaturesMinusXLifePayable(s, 0, deluge, 3));
    CHECK(AllCreaturesMinusXLifePayable(s, 0, deluge, 0));   // X = 0 pays no life
}

// =====================================================================================================================
// card
// =====================================================================================================================

TEST_CASE("P3 card: Everybody Lives! loads its five params")
{
    const CardParams& p = P3Def("Everybody Lives!").params;
    CHECK(p.mass_temp_indestructible);
    CHECK(p.mass_temp_hexproof);
    CHECK(p.players_hexproof_this_turn);
    CHECK(p.players_cant_lose_life_this_turn);
    CHECK(p.players_cant_lose_or_win_this_turn);
    CHECK(EverybodyLivesShaped(p));
    CHECK_FALSE(EverybodyLivesShaped(P3Def("Grim Tutor").params));
}

TEST_CASE("P3 card: the resolver grants every creature on the battlefield now, both sides, and sets every lock")
{
    GameState s = P3Board();
    P3Put(s, "Llanowar Elves", 60, 0);
    P3Put(s, "Llanowar Elves", 61, 1);
    ApplyEverybodyLives(s, P3Def("Everybody Lives!").params, "Everybody Lives!");
    for (const Permanent& p : s.battlefield)
    {
        const bool creature = p.card.IsCreature();
        CHECK(p.temp_indestructible == creature);
        CHECK(p.temp_hexproof == creature);
        if (creature)
        {
            CHECK(p.HasKeyword(Keyword::Hexproof));
            CHECK(p.HasKeyword(Keyword::Indestructible));
        }
    }
    CHECK(s.turn_player_locks == kAllLocks);
    CHECK_FALSE(PlayerTargetableBy(s, 1, 0));   // the opponent is hexproof against us...
    CHECK(PlayerTargetableBy(s, 0, 0));         // ...we can still target ourselves
    // CR 611.2c: a creature entering afterwards gets nothing.
    Permanent& late = P3Put(s, "Llanowar Elves", 62, 0);
    CHECK_FALSE(late.temp_indestructible);
    CHECK_FALSE(late.temp_hexproof);
    // Damage to a player removes no life; the game cannot end this turn.
    CHECK(LoseLife(s, 1, 20) == 0);
    s.players[1].life = 0;
    CHECK_FALSE(OpponentHasLost(s));
}

TEST_CASE("P3 card: the enumerated Everybody Lives! cast resolves identically in the rollout and the executor")
{
    GameState s = P3Board(2);
    P3Put(s, "Llanowar Elves", 60, 0);
    s.players[0].hand.push_back(P3Card("Everybody Lives!", 70));
    const TurnSolver::Plan* found = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name == "Everybody Lives!") { found = &p; break; } }
        if (found != nullptr) { break; }
    }
    REQUIRE_MESSAGE(found != nullptr, "Everybody Lives! must be an enumerated cast (an untargeted custom instant)");
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, *found, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, *found, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, P3ResolveAll);   // the instant resolves through EffectHandler::Resolve
    CHECK(ro.turn_player_locks == kAllLocks);
    CHECK(ex.turn_player_locks == ro.turn_player_locks);
    auto elf = [](const GameState& g) -> const Permanent* {
        for (const Permanent& p : g.battlefield) { if (p.card.m_number == 60) { return &p; } }
        return nullptr;
    };
    REQUIRE(elf(ro) != nullptr);
    REQUIRE(elf(ex) != nullptr);
    CHECK(elf(ro)->temp_hexproof);
    CHECK(elf(ex)->temp_hexproof == elf(ro)->temp_hexproof);
    CHECK(elf(ex)->temp_indestructible == elf(ro)->temp_indestructible);
}
