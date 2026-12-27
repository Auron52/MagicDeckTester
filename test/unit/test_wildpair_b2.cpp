// Unit tests for the WILD PAIR onboarding, integrator batch B2 (2026-12-25).
//
//  1. THE DAMAGE FUNNEL (dmgev::ReplacePlayerDamage / DamagePlayerNoEvents, core/DamageEvents.h): Gisela doubles damage
//     to an OPPONENT of her controller and prevents half (rounded up) of damage to her controller; Elderscale Wurm's
//     ongoing floor caps the LIFE change at 7 (after prevention) while the damage still counts as dealt. Gated on
//     GameState::deck_has_damage_replacement (identity when clear).
//  2. COMBAT + PROJECTION: Gisela's doubling at both combat loops, before lifelink (Griselbrand deals and gains 14), and
//     in the search's attack projection.
//  3. ANCIENT TOMB through the funnel: Gisela -> 1 damage; Elderscale at 8 -> 7, at 7 -> stays 7.
//  4. GRISELBRAND: PayLifeDrawLive at 6 / 7 / 8+ life (CanPay + the suicide fold, the deck-out fold), the shared
//     resolver (life is a cost, then seven draws), the hand-entry breakpoint mark, the enumeration.
//  5. OWN DEATH ARMED by Griselbrand's own param; the Wild Pair list stamps deck_has_damage_replacement; the restricted
//     post-combat main opens exactly when the activation is live after combat.
//
// Written under the CPU-free phase rule (no build, no run): syntax-checked only.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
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

void LoadWp2()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dw2(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState FreshWp2()
{
    GameState s;
    s.active_player_index         = 0;
    s.turn_number                 = 6;
    s.game_seed                   = 1225;
    s.players[0].life             = 20;
    s.players[1].life             = 20;
    s.deck_has_damage_replacement = true;
    s.own_death_live              = true;
    return s;
}

int PutW2(GameState& s, const std::string& name, int number, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = Dw2(name).card;
    p.card.m_number     = number;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void FillLibrary(GameState& s, int n)
{
    static int next = 500;   // unique card numbers across calls
    for (int i = 0; i < n; ++i)
    {
        Card c = Dw2("Forest").card;
        c.m_number = next++;
        s.players[0].library.push_back(c);
    }
}

const char* const kGisela      = "Gisela, Blade of Goldnight";
const char* const kGriselbrand = "Griselbrand";
const char* const kElderscale  = "Elderscale Wurm";

}   // namespace

// ---- 1. THE FUNNEL --------------------------------------------------------------------------------------------

TEST_CASE("Gisela: damage to the opponent doubles; damage to her controller is half prevented, rounded up")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGisela, 1);
    CHECK(Dw2(kGisela).params.damage_to_opponents_doubled);
    CHECK(Dw2(kGisela).params.damage_to_self_prevent_half);
    CHECK(dmgev::ReplacePlayerDamage(s, 1, 5).dealt == 10);
    CHECK(dmgev::ReplacePlayerDamage(s, 1, 5).life_delta == -10);
    CHECK(dmgev::ReplacePlayerDamage(s, 0, 2).dealt == 1);   // Ancient Tomb: prevent 1
    CHECK(dmgev::ReplacePlayerDamage(s, 0, 3).dealt == 1);   // prevent ceil(3/2) = 2
    CHECK(dmgev::ReplacePlayerDamage(s, 0, 1).dealt == 0);   // prevent ceil(1/2) = 1: nothing dealt
    CHECK(dmgev::ReplacePlayerDamage(s, 0, 0).dealt == 0);
    // An OPPONENT's Gisela doubles damage to US and halves damage to THEM (the general rule; never in goldfish).
    GameState t = FreshWp2();
    PutW2(t, kGisela, 1, /*controller=*/1);
    CHECK(dmgev::ReplacePlayerDamage(t, 0, 2).dealt == 4);
    CHECK(dmgev::ReplacePlayerDamage(t, 1, 4).dealt == 2);
}

TEST_CASE("the funnel is the identity with the deck stamp clear, and with no replacement on the board")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGisela, 1);
    s.deck_has_damage_replacement = false;
    CHECK(dmgev::ReplacePlayerDamage(s, 1, 5).dealt == 5);
    CHECK(dmgev::ReplacePlayerDamage(s, 0, 2).dealt == 2);
    GameState e = FreshWp2();   // stamp set, nothing on the board
    CHECK(dmgev::ReplacePlayerDamage(e, 0, 2).dealt == 2);
    CHECK(dmgev::ReplacePlayerDamage(e, 0, 2).life_delta == -2);
    CHECK(dmgev::DamagePlayerNoEvents(e, 0, 2) == 2);
    CHECK(e.players[0].life == 18);
}

TEST_CASE("Elderscale Wurm: the ongoing floor caps the life change at 7; the damage is still dealt")
{
    LoadWp2();
    CHECK(Dw2(kElderscale).params.damage_life_floor == 7);
    CHECK(Dw2(kElderscale).params.etb_life_floor == 7);
    {   // 8 life, 2 damage -> 7 (dealt 2)
        GameState s = FreshWp2();
        PutW2(s, kElderscale, 1);
        s.players[0].life = 8;
        const dmgev::PlayerDamage r = dmgev::ReplacePlayerDamage(s, 0, 2);
        CHECK(r.dealt == 2);
        CHECK(r.life_delta == -1);
        CHECK(dmgev::DamagePlayerNoEvents(s, 0, 2) == 2);
        CHECK(s.players[0].life == 7);
        // at 7, a further 2 leaves it at 7
        CHECK(dmgev::DamagePlayerNoEvents(s, 0, 2) == 2);
        CHECK(s.players[0].life == 7);
    }
    {   // below 7 the floor does not apply: 6 -> 4
        GameState s = FreshWp2();
        PutW2(s, kElderscale, 1);
        s.players[0].life = 6;
        dmgev::DamagePlayerNoEvents(s, 0, 2);
        CHECK(s.players[0].life == 4);
    }
    {   // well above 7: ordinary damage, 20 -> 18
        GameState s = FreshWp2();
        PutW2(s, kElderscale, 1);
        dmgev::DamagePlayerNoEvents(s, 0, 2);
        CHECK(s.players[0].life == 18);
    }
    {   // the OPPONENT's floor is not ours: an Elderscale we control does not protect the opponent
        GameState s = FreshWp2();
        PutW2(s, kElderscale, 1);
        s.players[1].life = 8;
        dmgev::DamagePlayerNoEvents(s, 1, 5);
        CHECK(s.players[1].life == 3);
    }
}

TEST_CASE("Gisela + Elderscale + Ancient Tomb: prevention first, then the floor")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGisela, 1);
    PutW2(s, kElderscale, 2);
    s.players[0].life = 8;
    CHECK(dmgev::DamagePlayerNoEvents(s, 0, 2) == 1);   // halved to 1
    CHECK(s.players[0].life == 7);
    CHECK(dmgev::DamagePlayerNoEvents(s, 0, 4) == 2);   // halved to 2, floored at 7
    CHECK(s.players[0].life == 7);
}

// ---- 2. COMBAT + PROJECTION -----------------------------------------------------------------------------------

TEST_CASE("Gisela doubles combat damage before lifelink: Griselbrand deals and gains 14; the projection agrees")
{
    LoadWp2();
    GameState s = FreshWp2();
    s.players[1].life = 40;
    const int gi = PutW2(s, kGisela, 1);
    const int gb = PutW2(s, kGriselbrand, 2);
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 24);   // (5 + 7) x 2
    const CombatDamageResult r = ResolveCombatDamage(s, { gi, gb }, /*exalted_bonus=*/0, /*collect_descs=*/false);
    CHECK(r.total_damage == 24);
    CHECK(s.players[1].life == 16);
    CHECK(s.players[0].life == 34);   // lifelink gains the damage DEALT (CR 702.15b)
}

TEST_CASE("without Gisela (or with the stamp clear) combat and the projection are unchanged")
{
    LoadWp2();
    GameState s = FreshWp2();
    s.players[1].life = 40;
    const int gb = PutW2(s, kGriselbrand, 2);
    CHECK(TurnSolver::ProjectedAttackDamageForTest(s) == 7);
    ResolveCombatDamage(s, { gb }, 0, false);
    CHECK(s.players[1].life == 33);
    CHECK(s.players[0].life == 27);
    GameState t = FreshWp2();
    t.players[1].life = 40;
    t.deck_has_damage_replacement = false;
    const int gi = PutW2(t, kGisela, 1);
    CHECK(TurnSolver::ProjectedAttackDamageForTest(t) == 5);
    ResolveCombatDamage(t, { gi }, 0, false);
    CHECK(t.players[1].life == 35);
}

// ---- 3. ANCIENT TOMB ------------------------------------------------------------------------------------------

TEST_CASE("Ancient Tomb's tap goes through the funnel: Gisela -> 1 damage")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGisela, 1);
    const int tomb = PutW2(s, "Ancient Tomb", 2);
    ManaCost two; two.generic = 2;
    REQUIRE(TapForCostDirect(s, two, false));
    CHECK(s.battlefield[static_cast<std::size_t>(tomb)].tapped);
    CHECK(s.players[0].life == 19);
}

TEST_CASE("Ancient Tomb under Elderscale: 8 -> 7, and 7 stays 7")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kElderscale, 1);
    PutW2(s, "Ancient Tomb", 2);
    PutW2(s, "Ancient Tomb", 3);
    s.players[0].life = 8;
    ManaCost two; two.generic = 2;
    REQUIRE(TapForCostDirect(s, two, false));
    CHECK(s.players[0].life == 7);
    REQUIRE(TapForCostDirect(s, two, false));
    CHECK(s.players[0].life == 7);
}

// ---- 4. GRISELBRAND -------------------------------------------------------------------------------------------

TEST_CASE("Griselbrand: PayLifeDrawLive at 6 / 7 / 8 life, and the folds")
{
    LoadWp2();
    const CardDefinition& g = Dw2(kGriselbrand);
    CHECK(g.params.pay_life_draw_life == 7);
    CHECK(g.params.pay_life_draw_count == 7);
    CHECK_FALSE(PermAbilityTaps(PermAbilityMode::PayLifeDraw));
    GameState s = FreshWp2();
    PutW2(s, kGriselbrand, 1, 0, /*sick=*/true);   // no {T}: legal while summoning-sick
    FillLibrary(s, 20);
    s.players[0].life = 6;
    CHECK_FALSE(PayLifeDrawLive(s, 0, g));            // CR 119.4: can't pay 7 at 6
    s.players[0].life = 7;
    CHECK_FALSE(PayLifeDrawLive(s, 0, g));            // the suicide fold: paying to 0 loses (own death live)
    s.own_death_live = false;
    CHECK(PayLifeDrawLive(s, 0, g));                  // legal when our life cannot lose
    s.own_death_live = true;
    s.players[0].life = 8;
    CHECK(PayLifeDrawLive(s, 0, g));
    CHECK(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::PayLifeDraw, nullptr));
    // The deck-out fold: fewer than seven cards left -> drawing seven loses.
    GameState t = FreshWp2();
    PutW2(t, kGriselbrand, 1);
    t.players[0].life = 8;
    // GameState defaults deck_has_dredge to TRUE (conservative until the deck is stamped); the Wild Pair list holds
    // no dredge, so its stamped games have it false -- the fold needs that.
    t.deck_has_dredge = false;
    FillLibrary(t, 6);
    CHECK_FALSE(PayLifeDrawLive(t, 0, g));
    FillLibrary(t, 1);
    CHECK(PayLifeDrawLive(t, 0, g));
}

TEST_CASE("Griselbrand: the activation pays 7 life as a cost (no damage replacement) and draws seven")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGriselbrand, 1);
    PutW2(s, kElderscale, 2);   // the floor does NOT apply to a life payment
    PutW2(s, kGisela, 3);       // nor does Gisela's prevention
    FillLibrary(s, 20);
    s.players[0].life = 10;
    const std::size_t hand0 = s.players[0].hand.size();
    ApplyPermAbility(s, 0, 1, PermAbilityMode::PayLifeDraw);
    CHECK(s.players[0].life == 3);
    CHECK(s.players[0].hand.size() == hand0 + 7);
    CHECK(s.players[0].library.size() == 13);
    CHECK(s.players[0].cards_drawn_this_turn == 7);
    // A second activation at 3 is not payable: a stale plan is a clean no-op.
    CHECK_FALSE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::PayLifeDraw, nullptr));
}

TEST_CASE("Griselbrand: one enumerated activation per main, and it marks the hand-entry breakpoint (site 10)")
{
    LoadWp2();
    GameState s = FreshWp2();
    PutW2(s, kGriselbrand, 1, 0, /*sick=*/true);
    FillLibrary(s, 20);
    s.phase = Phase::PreCombatMain;
    int n = 0;
    Action found;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::PayLifeDraw)
        { ++n; found = a; }
    }
    REQUIRE(n == 1);
    CHECK(found.sac_source_id == 1);
    CHECK(found.cost.ManaValue() == 0);
    TurnSolver::Plan p;
    p.actions.push_back(found);
    CHECK((TurnSolver::PlanOpensBreakpointForTest(s, p) & (1 << 10)) != 0);
    // At exactly 7 life (own death live) the suicide fold removes it from the menu.
    s.players[0].life = 7;
    int m = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::PayLifeDraw) { ++m; }
    }
    CHECK(m == 0);
}

// ---- 5. ARMING + THE POST-COMBAT MAIN -------------------------------------------------------------------------

TEST_CASE("the Wild Pair list arms our own death (Griselbrand's param) and the damage-replacement stamp")
{
    LoadWp2();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    {
        const Decklist deck = DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK(s.own_death_live);
        CHECK(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK(static_cast<bool>(s.deck_has_opp_damage_replacement));   // Gisela doubles our combat damage (B6b)
        CHECK(s.deck_reads_life_total);
    }
    {   // Stompy Surprise holds Elderscale and nothing that damages it: the floor can never apply, so BOTH bits are
        // clear (B6b, 2d "rest" RISK 3 -- byte- and cost-identical to before Wild Pair); own death NOT armed
        const Decklist deck = DeckLoader::LoadFromFile(root / "Stompy Surprise" / "Stompy Surprise.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK_FALSE(static_cast<bool>(s.deck_has_damage_replacement));
        CHECK_FALSE(static_cast<bool>(s.deck_has_opp_damage_replacement));
        CHECK_FALSE(s.own_death_live);
    }
    {   // a deck with none of the three cards: the stamp is clear
        const Decklist deck = DeckLoader::LoadFromFile(root / "Storage Lands" / "Storage Lands.cod");
        GameState s;
        GoldFishRunner::StampDeckTraits(s, deck);
        CHECK_FALSE(static_cast<bool>(s.deck_has_damage_replacement));
    }
}

TEST_CASE("Wild Pair's restricted post-combat main opens exactly when Griselbrand's activation is live after combat")
{
    LoadWp2();
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    REQUIRE(std::string(wp.Name()) == "WildPair");
    // USER 2026-12-27: the restricted main 2 ships OFF (MTG_WILDPAIR_M2 default false); the clause below is tested armed.
    CHECK_FALSE(wp.MayOpenRestrictedSecondMain());
    struct ArmM2 { ArmM2() { heurarm::t_arm[heurarm::WILDPAIR_M2] = 1; } ~ArmM2() { heurarm::t_arm[heurarm::WILDPAIR_M2] = -1; } } arm_m2;
    CHECK(wp.MayOpenRestrictedSecondMain());
    GameState s = FreshWp2();
    s.phase = Phase::PostCombatMain;
    FillLibrary(s, 20);
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));   // no Griselbrand
    PutW2(s, kGriselbrand, 1);
    s.players[0].life = 7;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));   // exactly 7: the suicide fold
    s.players[0].life = 14;                        // lifelink funded a repeat (no combat stamp: the -1 reading, open)
    CHECK(wp.RestrictedSecondMainLive(s));
    // 2026-12-25 narrowing (USER: "make it cheaper"): with the combat-start life stamped, main 2 opens only when combat
    // raised the number of payable activations, floor((life - 1) / 7).
    s.life_at_combat = 14;                         // no life gained in combat: main 1 had the same draws
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    s.life_at_combat = 8;                          // 8 -> 14: still ONE activation (1 -> 1)
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    s.players[0].life = 15;                        // 8 -> 15: lifelink created a second activation (1 -> 2)
    CHECK(wp.RestrictedSecondMainLive(s));
    s.life_at_combat = 1;                          // 1 -> 15: from none to two
    CHECK(wp.RestrictedSecondMainLive(s));
    s.life_at_combat = -1;
    s.players[0].life = 14;
    // The menu admits everything (drawn lands and spells are castable in the phase opened for them).
    Action land;
    land.kind = Action::Kind::PlayLand;
    CHECK(wp.RestrictedSecondMainAdmits(s, land));
}

// ---- 6. THE USABLE-THIS-TURN FOLD (2026-12-26, MTG_WILDPAIR_M2_USABLE) -----------------------------------------------
// Main 2's draw opens only when a DRAWN card (the library's top 7k, k = payable activations) is usable THIS turn: (a) an
// open land drop + a drawn land, (b) a drawn suspend card (Lotus Bloom), (c) a drawn spell the available mana pays for,
// (d) mana up and an affordable reorder / shuffle / life setter. Otherwise drawing in the next main 1 weakly dominates
// (proof at WildPairSecondMainLive).
namespace
{
struct ArmWp2
{
    heurarm::Slot slot;
    ArmWp2(heurarm::Slot s, int v) : slot(s) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); }
    ~ArmWp2() { heurarm::t_arm[slot] = -1; }
};

void LibraryOf(GameState& s, const std::vector<std::string>& names)
{
    static int next = 900;
    s.players[0].library = Library();
    for (const std::string& n : names)
    {
        Card c = Dw2(n).card;
        c.m_number = next++;
        s.players[0].library.push_back(c);
    }
}

void HandOf(GameState& s, const std::vector<std::string>& names)
{
    static int next = 1900;
    s.players[0].hand.clear();
    for (const std::string& n : names)
    {
        Card c = Dw2(n).card;
        c.m_number = next++;
        s.players[0].hand.push_back(c);
    }
}
}   // namespace

TEST_CASE("Wild Pair's main-2 draw opens only when a drawn card is usable this turn (the usable-this-turn fold)")
{
    LoadWp2();
    ArmWp2 arm_m2(heurarm::WILDPAIR_M2, 1);   // main 2 ships OFF (USER 2026-12-27); the fold is tested armed
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const DecisionProvider& wp = SelectDecisionProvider(DeckLoader::LoadFromFile(root / "Wild Pair" / "Wild Pair.cod"));
    REQUIRE(std::string(wp.Name()) == "WildPair");
    GameState s = FreshWp2();
    s.phase = Phase::PostCombatMain;
    PutW2(s, kGriselbrand, 1);
    s.players[0].life = 15;                            // k = 2 activations: the draw takes the top 14
    s.life_at_combat  = 8;                             // combat created the second one: the old clause opens
    LibraryOf(s, { "Wild Pair", "Hunted Horror", "Forest", "Ashen Rider" });
    s.players[0].lands_played_this_turn = 1;           // land drop used
    const int forest = PutW2(s, "Forest", 70);
    s.battlefield[static_cast<std::size_t>(forest)].tapped = true;   // no untapped mana, nothing floating
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));       // nothing drawn is usable now: closed
    {
        ArmWp2 old(heurarm::WILDPAIR_M2_USABLE, 0);    // =0 -> the pre-fold clause
        CHECK(wp.RestrictedSecondMainLive(s));
    }
    {   // the -1 reading (no combat stamped) is folded too
        const int keep = s.life_at_combat;
        s.life_at_combat = -1;
        CHECK_FALSE(wp.RestrictedSecondMainLive(s));
        s.life_at_combat = keep;
    }
    // (a) an open land drop opens it (a Forest is among the drawn cards) ...
    s.players[0].lands_played_this_turn = 0;
    CHECK(wp.RestrictedSecondMainLive(s));
    // ... but not when no drawn card is a land
    LibraryOf(s, { "Wild Pair", "Hunted Horror", "Ashen Rider" });
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    // ... nor when the only land sits BELOW the cards the draw takes (14 non-lands first)
    {
        std::vector<std::string> deep(14, "Ashen Rider");
        deep.push_back("Forest");
        LibraryOf(s, deep);
        CHECK_FALSE(wp.RestrictedSecondMainLive(s));
        s.players[0].life = 22;                        // k = 3: the draw now reaches the Forest
        s.life_at_combat  = 15;
        CHECK(wp.RestrictedSecondMainLive(s));
        s.players[0].life = 15;
        s.life_at_combat  = 8;
    }
    s.players[0].lands_played_this_turn = 1;
    // (b) a drawn Lotus Bloom ({0} suspend) opens it
    LibraryOf(s, { "Wild Pair", "Lotus Bloom", "Ashen Rider" });
    CHECK(wp.RestrictedSecondMainLive(s));
    LibraryOf(s, { "Wild Pair", "Hunted Horror", "Ashen Rider" });
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    // (c) a drawn spell the mana pays for: one untapped Forest pays a drawn Dreadnought ({1}), not a Horror ({B}{B})
    s.battlefield[static_cast<std::size_t>(forest)].tapped = false;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    LibraryOf(s, { "Wild Pair", "Phyrexian Dreadnought", "Ashen Rider" });
    CHECK(wp.RestrictedSecondMainLive(s));
    LibraryOf(s, { "Wild Pair", "Hunted Horror", "Ashen Rider" });
    s.battlefield[static_cast<std::size_t>(forest)].tapped = true;
    // ... an untapped storage land pays at its counters ...
    const int trees = PutW2(s, "Hollow Trees", 71);
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));       // no counters: no mana
    s.battlefield[static_cast<std::size_t>(trees)].storage_counters = 2;
    CHECK(wp.RestrictedSecondMainLive(s));             // 2 pays the Horror
    s.battlefield[static_cast<std::size_t>(trees)].tapped = true;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    // ... an untapped Lotus Bloom on the battlefield (its crack, 3) ...
    const int bloom = PutW2(s, "Lotus Bloom", 72);
    CHECK(wp.RestrictedSecondMainLive(s));
    s.battlefield[static_cast<std::size_t>(bloom)].tapped = true;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    // ... and floating mana (2 pays the Horror; 1 does not)
    s.floating_mana.green = 1;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    s.floating_mana.green = 2;
    CHECK(wp.RestrictedSecondMainLive(s));
    s.floating_mana.green = 1;
    // (d) mana up + an affordable reorder: Enlightened Tutor ({W}) in hand opens it; an unaffordable one does not
    HandOf(s, { "Enlightened Tutor" });
    CHECK(wp.RestrictedSecondMainLive(s));
    s.floating_mana.green = 0;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    s.floating_mana.green = 1;
    HandOf(s, { "Phyrexian Dreadnought" });            // a creature, but no Wild Pair out: no shuffle
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    PutW2(s, "Wild Pair", 73);                         // now its cast fires Wild Pair's fetch (a shuffle)
    CHECK(wp.RestrictedSecondMainLive(s));
    s.floating_mana.green = 0;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
    // the old clause still gates first: no new activation -> closed even with a usable draw
    s.floating_mana.green = 2;
    s.life_at_combat = 15;
    CHECK_FALSE(wp.RestrictedSecondMainLive(s));
}
