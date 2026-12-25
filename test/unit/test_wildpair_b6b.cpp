// Unit tests for the WILD PAIR onboarding, fix batch B6b (2026-12-25): the Stage 2d "rest" review's findings.
//
//  1. BUG 1 (mana cache replaying a stale Ancient Tomb self_life): end-to-end through the payable-mana cache -- a solve
//     stored with no Gisela must not replay under Gisela (2 vs 1), one stored under Elderscale at 8 must not replay at 20
//     (1 vs 2) or back, and one stored under an Emissary on Creature must not replay under an Emissary on Land (2 vs 0).
//     Non-source permanents sit AFTER the sources so the source ordinals match and only the self-damage context can
//     split the key (the B5 fold, dmgev::PaymentSelfDamageContext + the per-source effective damage).
//  2. RISK 3 (the stamp split): an Elderscale-only list stamps neither damage-replacement bit and keeps the floor out
//     of the life-total readers; a damage-to-us source makes the floor live (own side only); a control gift makes it
//     opponent-side too; Gisela sets both. The combat loop and the attack projection read the OPPONENT-side bit.
//  3. NIT 6: CanAttackWithRestriction -- a lone Rhonas is not a ready attacker (Permanent::CanAttack() still says yes).
//  4. B6a open item (a MayDeferToPostCombat tail): the Wild Pair deck's provider never defers, so no Wild Pair-deck
//     event can sit in a tail; SplitPostCombatTail refuses and census kind 11 stays 0.
//  (RISK 5 -- Griselbrand's repeat in the restricted main 2 -- is the two scenarios
//   test/scenarios/wildpair_griselbrand_m2_*.json.)
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{

const char* const kB6Tomb       = "Ancient Tomb";
const char* const kB6Forest     = "Forest";
const char* const kB6Gisela     = "Gisela, Blade of Goldnight";
const char* const kB6Elderscale = "Elderscale Wurm";
const char* const kB6Emissary   = "Serra's Emissary";
const char* const kB6Rhonas     = "Rhonas the Indomitable";
const char* const kB6Horror     = "Hunted Horror";
const char* const kB6WildPair   = "Wild Pair";
const char* const kB6Donate     = "Donate";

constexpr int kB6Land     = static_cast<int>(CardType::Land);
constexpr int kB6Creature = static_cast<int>(CardType::Creature);

void LoadWp6b()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw6b(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// The Wild Pair deck's stamps (own death armed by Griselbrand, unarmed board, both replacement bits, type protection).
GameState FreshWp6b(int life)
{
    GameState s;
    s.active_player_index             = 0;
    s.turn_number                     = 5;
    s.game_seed                       = 1225;
    s.players[0].life                 = life;
    s.players[1].life                 = 20;
    s.own_death_live                  = true;
    s.dmg_events_armed                = false;
    s.deck_has_damage_replacement     = true;
    s.deck_has_opp_damage_replacement = true;
    s.deck_has_type_protection        = true;
    return s;
}

int PutW6b(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = Dw6b(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// Tomb (ordinal 0) + Forest (ordinal 1): the only payment of {3} taps both -- Ancient Tomb's 2 damage to us.
GameState TombForestBoard(int life)
{
    GameState s = FreshWp6b(life);
    PutW6b(s, kB6Tomb, 1);
    PutW6b(s, kB6Forest, 2);
    return s;
}

ManaCost Generic6b(int n) { ManaCost c; c.generic = n; return c; }

// One cache-shaped payment (the leftover + full-pool outputs: the backtracker's keyed shape, as the Zhur-Taa cache test
// uses it). Returns our life afterwards.
int PayThree(GameState s)
{
    ManaPool leftover, full;
    REQUIRE(TapForCostBacktrack(s, Generic6b(3), false, ManaPool{}, nullptr, nullptr, &leftover, 0, -1, 0, &full));
    return s.players[0].life;
}

Decklist DeckOf(const std::vector<std::string>& names)
{
    Decklist d;
    int n = 1;
    for (const std::string& nm : names)
    {
        for (int k = 0; k < 4; ++k) { Card c = Dw6b(nm).card; c.m_number = n++; d.mainboard.push_back(c); }
    }
    return d;
}

}   // namespace

// ---- 1. BUG 1: THE MANA CACHE NEVER REPLAYS A STALE SELF-DAMAGE ---------------------------------------------------

TEST_CASE("B6b cache: a Tomb payment stored without Gisela does not replay under her (and vice versa)")
{
    LoadWp6b();
    SUBCASE("store first, Gisela enters, same sources and cost: 1 damage, not the stored 2")
    {
        ManaCacheClearPerGame();
        CHECK(PayThree(TombForestBoard(20)) == 18);
        const std::size_t after_store = ManaCacheSizeForTest();
        REQUIRE(after_store >= 1);   // the solve was stored
        GameState g = TombForestBoard(20);
        PutW6b(g, kB6Gisela, 3);     // a NON-source permanent, after the sources
        CHECK(PayThree(g) == 19);
        CHECK(ManaCacheSizeForTest() > after_store);   // a miss: the key split, so a new entry was stored
        ManaCacheClearPerGame();
    }
    SUBCASE("store under Gisela, she is gone: 2 damage, not the stored 1")
    {
        ManaCacheClearPerGame();
        GameState g = TombForestBoard(20);
        PutW6b(g, kB6Gisela, 3);
        CHECK(PayThree(g) == 19);
        CHECK(PayThree(TombForestBoard(20)) == 18);
        ManaCacheClearPerGame();
    }
    SUBCASE("own death at 2 life: under Gisela the Tomb pays (2 -> 1); without her the same payment is refused")
    {
        ManaCacheClearPerGame();
        GameState g = TombForestBoard(2);
        PutW6b(g, kB6Gisela, 3);
        CHECK(PayThree(g) == 1);
        GameState bare = TombForestBoard(2);
        ManaPool leftover, full;
        CHECK_FALSE(TapForCostBacktrack(bare, Generic6b(3), false, ManaPool{}, nullptr, nullptr, &leftover, 0, -1, 0, &full));
        CHECK(bare.players[0].life == 2);   // no phantom death from a replayed entry
        ManaCacheClearPerGame();
    }
}

TEST_CASE("B6b cache: Elderscale's floor -- stored at 8 never replays at 20, stored at 20 never replays at 8")
{
    LoadWp6b();
    auto board = [](int life) { GameState s = TombForestBoard(life); PutW6b(s, kB6Elderscale, 3); return s; };
    SUBCASE("8 then 20 then 8")
    {
        ManaCacheClearPerGame();
        CHECK(PayThree(board(8)) == 7);     // the floor: 8 -> 7, not 6
        CHECK(PayThree(board(20)) == 18);   // not the stored delta of 1
        CHECK(PayThree(board(8)) == 7);
        ManaCacheClearPerGame();
    }
    SUBCASE("20 then 8: the floor holds (8 -> 7, never 6)")
    {
        ManaCacheClearPerGame();
        CHECK(PayThree(board(20)) == 18);
        CHECK(PayThree(board(8)) == 7);
        ManaCacheClearPerGame();
    }
    SUBCASE("ordinary totals share the clamped context and still solve right (30 then 20)")
    {
        ManaCacheClearPerGame();
        CHECK(PayThree(board(30)) == 28);
        CHECK(PayThree(board(20)) == 18);
        ManaCacheClearPerGame();
    }
}

TEST_CASE("B6b cache: an Emissary on Creature store does not replay under an Emissary on Land")
{
    LoadWp6b();
    auto board = [](int type) { GameState s = TombForestBoard(20); const int e = PutW6b(s, kB6Emissary, 3);
                                s.battlefield[static_cast<std::size_t>(e)].SetChosenCardType(type); return s; };
    ManaCacheClearPerGame();
    CHECK(PayThree(board(kB6Creature)) == 18);
    CHECK(PayThree(board(kB6Land)) == 20);       // the Tomb's damage is prevented
    CHECK(PayThree(board(kB6Creature)) == 18);
    ManaCacheClearPerGame();
}

// ---- 2. RISK 3: THE STAMP SPLIT -----------------------------------------------------------------------------------

TEST_CASE("B6b stamps: Elderscale alone is inert; a damage source makes it own-side live; a gift makes it opponent-side")
{
    LoadWp6b();
    {   // Elderscale + Forests: nothing damages us, nothing hands the floor away -- both bits clear, life not read
        GameState s;
        GoldFishRunner::StampDeckTraits(s, DeckOf({ kB6Elderscale, kB6Forest }));
        CHECK_FALSE(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK_FALSE(static_cast<bool>(s.deck_has_opp_damage_replacement));
        CHECK_FALSE(s.deck_reads_life_total);
        CHECK(s.deck_life_inert);   // the pre-Wild-Pair stamp
    }
    {   // + Ancient Tomb: the floor can apply to our own damage -- own-side bit, and the floor reads our life
        GameState s;
        GoldFishRunner::StampDeckTraits(s, DeckOf({ kB6Elderscale, kB6Tomb, kB6Forest }));
        CHECK(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK_FALSE(static_cast<bool>(s.deck_has_opp_damage_replacement));   // combat to the opponent: no walk
        CHECK(s.deck_reads_life_total);
        CHECK_FALSE(s.deck_life_inert);
    }
    {   // + Donate: the floor could end up under the opponent, where it would cap OUR combat damage
        GameState s;
        GoldFishRunner::StampDeckTraits(s, DeckOf({ kB6Elderscale, kB6Donate, kB6Forest }));
        CHECK(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK(static_cast<bool>(s.deck_has_opp_damage_replacement));
    }
    {   // Gisela: a doubler -- both bits
        GameState s;
        GoldFishRunner::StampDeckTraits(s, DeckOf({ kB6Gisela, kB6Forest }));
        CHECK(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK(static_cast<bool>(s.deck_has_opp_damage_replacement));
    }
    {   // the shipped Stompy Surprise list: as before Wild Pair (Elderscale, no damage-to-us source, no gift)
        namespace fs = std::filesystem;
        const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
        GameState s;
        GoldFishRunner::StampDeckTraits(s, DeckLoader::LoadFromFile(root / "Stompy Surprise" / "Stompy Surprise.cod"));
        CHECK_FALSE(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK_FALSE(static_cast<bool>(s.deck_has_opp_damage_replacement));
    }
}

TEST_CASE("B6b stamps: the combat loop and the attack projection read the OPPONENT-side bit")
{
    LoadWp6b();
    GameState s = FreshWp6b(20);
    s.players[1].life = 40;
    const int gi = PutW6b(s, kB6Gisela, 1);
    SUBCASE("opponent-side bit set: Gisela doubles her own 5 (projection and the combat core agree)")
    {
        CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 10);
        ResolveCombatDamage(s, { gi }, 0, false);
        CHECK(s.players[1].life == 30);
    }
    SUBCASE("opponent-side bit clear: no walk, the printed 5 (the funnel is never asked)")
    {
        s.deck_has_opp_damage_replacement = false;
        CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 5);
        ResolveCombatDamage(s, { gi }, 0, false);
        CHECK(s.players[1].life == 35);
    }
}

// ---- 3. NIT 6: RHONAS IN THE CanAttack() READERS --------------------------------------------------------------------

TEST_CASE("B6b CanAttackWithRestriction: a lone Rhonas is not ready; with another power-4 creature it is")
{
    LoadWp6b();
    GameState s = FreshWp6b(20);
    const int rh = PutW6b(s, kB6Rhonas, 1);
    const Permanent& rhonas = s.battlefield[static_cast<std::size_t>(rh)];
    CHECK(rhonas.CanAttack());   // the battlefield-free test cannot see the clause
    CHECK_FALSE(CanAttackWithRestriction(rhonas, s.battlefield, 0));
    CHECK_FALSE(CanAttackFull(rhonas, s.battlefield, 0));   // consistent with the engine's reader
    PutW6b(s, kB6Horror, 2);   // a 7/7
    const Permanent& rhonas2 = s.battlefield[static_cast<std::size_t>(rh)];
    CHECK(CanAttackWithRestriction(rhonas2, s.battlefield, 0));
    CHECK(CanAttackWithRestriction(s.battlefield[1], s.battlefield, 0));   // an unrestricted creature: CanAttack()
    s.battlefield[1].tapped = true;
    CHECK_FALSE(CanAttackWithRestriction(s.battlefield[1], s.battlefield, 0));
}

// ---- 4. B6a OPEN ITEM: NO WILD PAIR-DECK EVENT IN A POST-COMBAT TAIL -------------------------------------------------

TEST_CASE("B6b tail: the Wild Pair provider never defers, so a Horror cast under Wild Pair is never split into a tail")
{
    LoadWp6b();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    REQUIRE(std::string(wp.Name()) == "WildPair");
    CHECK_FALSE(wp.MayDeferToPostCombat());

    GameState s = FreshWp6b(20);
    s.deck_has_wild_pair         = true;
    s.deck_has_sac_power_etb     = true;
    s.deck_has_enter_dies_choice = true;
    s.m_provider = &wp;
    PutW6b(s, kB6WildPair, 1);
    TurnSolver::Plan p;
    Action a;
    a.kind       = Action::Kind::CastFromHand;
    a.def        = &Dw6b(kB6Horror);
    a.card_name  = Dw6b(kB6Horror).card.m_name;
    a.hand_index = 0;
    p.actions.push_back(a);
    TurnSolver::ArmWildPairCensusForTest();
    const long long before = TurnSolver::WildPairDeferredTailEventsForTest();
    TurnSolver::Plan head, tail;
    CHECK_FALSE(TurnSolver::SplitPostCombatTail(s, p, head, tail));
    CHECK(TurnSolver::WildPairDeferredTailEventsForTest() == before);
}
