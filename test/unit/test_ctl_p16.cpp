// Control decks P16 (2026-12-24; docs/design/control-decks-integration-plan.md §5): THE ONE ACTIVATION PROHIBITION
// PREDICATE (SpellEffects.h ActivationBlocked) and the two cards that need it now.
//   * Pithing Needle (as_enters_choose_card_name + static_named_activations_blocked): the name is a SEARCHED axis (one
//     CastFromHand variant per NeedleNameMenu entry, Action::tutor_target "NAME:<n>"), stored on the Needle object
//     (Permanent::lens_imprinted_land); non-mana activated abilities of sources with that name, any zone.
//   * Karn, the Great Creator (static_opp_artifact_abilities_cant_activate): opposing artifacts' activated abilities,
//     mana abilities included; +1 (P15's ApplyMvAnimationUntilNextTurn, up to one target, searched) and -2 (a wish from
//     the sideboard or our own face-up exile, searched per name).
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead batch p16): the integrator's first build is the first run.
#include <doctest/doctest.h>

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
const char* const kNeedle = "Pithing Needle";
const char* const kKarn   = "Karn, the Great Creator";
const char* const kVial   = "Aether Vial";
const char* const kElves  = "Llanowar Elves";
const char* const kWraith = "Street Wraith";
const char* const kRing   = "Sol Ring";
const char* const kLotus  = "Black Lotus";

const CardDefinition& P16Def(const std::string& name)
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

Card P16Card(const std::string& name, int number)
{
    Card c = P16Def(name).card;
    c.m_number = number;
    return c;
}

int P16Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = P16Card(name, number);
    p.controller_index = p.owner_index = controller;
    if (P16Def(name).card.HasType(CardType::Planeswalker)) { p.loyalty = P16Def(name).params.loyalty_start; }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState P16Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(P16Card("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(P16Card("Plains", 100900 + k)); }
    return s;
}

Permanent* P16Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

std::vector<Action> OfKind(const std::vector<Action>& acts, Action::Kind k, const std::string& name = std::string())
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == k && (name.empty() || a.card_name.str() == name)) { out.push_back(a); } }
    return out;
}

std::vector<Action> KarnActs(const GameState& s, int ability)
{
    std::vector<Action> out;
    for (const Action& a : OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateLoyalty, kKarn))
    { if (a.loyalty_ability == ability) { out.push_back(a); } }
    return out;
}
}   // namespace

TEST_CASE("P16 data: params, the per-game stamp bits and the non-mana activation classifier")
{
    CHECK(P16Def(kNeedle).params.as_enters_choose_card_name);
    CHECK(P16Def(kNeedle).params.static_named_activations_blocked);
    CHECK(P16Def(kKarn).params.static_opp_artifact_abilities_cant_activate);
    REQUIRE(P16Def(kKarn).params.loyalty_abilities.size() == 2);
    CHECK(P16Def(kKarn).params.loyalty_abilities[0].effect == "animate_target_noncreature_artifact_mv");
    CHECK(P16Def(kKarn).params.loyalty_abilities[1].effect == "wish_artifact_or_own_exile");
    CHECK(ActStaticBits(P16Def(kNeedle).params) == GameState::kActStaticName);
    CHECK((ActStaticBits(P16Def(kKarn).params) & GameState::kActStaticOppArtifacts) != 0);
    CHECK((ActStaticBits(P16Def(kKarn).params) & GameState::kActStaticName) != 0);   // its -2 wishes a Needle
    CHECK((CtlLayerBits(P16Def(kKarn).params) & GameState::kCtlLayerArtifact) != 0);  // the +1's P15 layers
    CHECK(ActStaticBits(P16Def(kVial).params) == 0);
    CHECK(ActStaticBits(P16Def("Forest").params) == 0);
    // CardDefinition::nonmana_activation: what a Needle can usefully name.
    CHECK(P16Def(kVial).nonmana_activation);
    CHECK(P16Def(kWraith).nonmana_activation);     // cycling
    CHECK(P16Def(kKarn).nonmana_activation);       // loyalty abilities
    CHECK(P16Def("Mind Stone").nonmana_activation);  // {1}, {T}, sacrifice: draw
    CHECK_FALSE(P16Def(kElves).nonmana_activation);  // a mana ability only
    CHECK_FALSE(P16Def(kRing).nonmana_activation);
    CHECK_FALSE(P16Def(kLotus).nonmana_activation);
    CHECK_FALSE(P16Def(kNeedle).nonmana_activation);
    CHECK_FALSE(P16Def("Forest").nonmana_activation);
}

TEST_CASE("P16 every Action::Kind has a verdict in the activation kind table")
{
    for (int k = 0; k <= static_cast<int>(Action::Kind::CompanionToHand); ++k)
    {
        CAPTURE(k);
        CHECK(TurnSolver::ActivationClassOfKind(static_cast<Action::Kind>(k)) != TurnSolver::kActUnknown);
    }
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::CastFromHand) == TurnSolver::kActNot);
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::PlayLand) == TurnSolver::kActNot);
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::ActivateLoyalty) == TurnSolver::kActLoyalty);
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::SacForMana) == TurnSolver::kActManaBattlefield);
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::ActivateVial) == TurnSolver::kActBattlefield);
    CHECK(TurnSolver::ActivationClassOfKind(Action::Kind::Unearth) == TurnSolver::kActGraveyard);
}

TEST_CASE("P16 Pithing Needle: naming Aether Vial removes the Vial's activation; a named mana creature still taps")
{
    GameState s = P16Board();
    const int vi = P16Put(s, kVial, 10);
    s.battlefield[static_cast<std::size_t>(vi)].charge_counters = 1;
    s.players[0].hand.push_back(P16Card(kElves, 11));
    REQUIRE_FALSE(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateVial).empty());
    const int ni = P16Put(s, kNeedle, 12, /*controller=*/1);
    // The inert name blocks nothing.
    CHECK_FALSE(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateVial).empty());
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = kVial;
    CHECK(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateVial).empty());
    CHECK(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(vi)]));
    // Mana abilities are exempt from the Needle.
    P16Put(s, kElves, 13);
    const int before = AvailableManaPool(s).Total();
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = kElves;
    CHECK(AvailableManaPool(s).Total() == before);
    CHECK_FALSE(ManaAbilityBlocked(s, *P16Find(s, 13)));
    // A card in HAND with the name cannot cycle (CR 602.2: any zone).
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = kWraith;
    const Card wraith = P16Card(kWraith, 14);
    CHECK(ActivationBlocked(s, wraith, nullptr, 0, ActKind::Other));
    CHECK_FALSE(ActivationBlocked(s, P16Card(kVial, 15), nullptr, 0, ActKind::Other));
}

TEST_CASE("P16 Pithing Needle: naming a planeswalker removes its loyalty abilities")
{
    GameState s = P16Board();
    P16Put(s, kKarn, 20);
    REQUIRE_FALSE(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateLoyalty).empty());
    const int ni = P16Put(s, kNeedle, 21, /*controller=*/1);
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = kKarn;
    CHECK(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateLoyalty).empty());
}

TEST_CASE("P16 the cheap guard: deck_act_statics == 0 makes every test false (byte-identical decks)")
{
    GameState s = P16Board();
    const int vi = P16Put(s, kVial, 10);
    const int ni = P16Put(s, kNeedle, 12, 1);
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = kVial;
    P16Put(s, kKarn, 13, 1);
    const int ri = P16Put(s, kRing, 14, 0);
    REQUIRE(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(vi)]));
    REQUIRE(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(ri)]));
    s.deck_act_statics = 0;
    CHECK_FALSE(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(vi)]));
    CHECK_FALSE(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(ri)]));
    CHECK_FALSE(GatherActProhibitors(s).Any());
}

TEST_CASE("P16 Pithing Needle's name is a searched axis: one cast variant per menu entry, the inert class always there")
{
    GameState s = P16Board();
    P16Put(s, "Forest", 30);
    s.players[0].hand.push_back(P16Card(kNeedle, 31));
    P16Put(s, kVial, 100030, /*controller=*/1);   // the opponent's activator
    const std::vector<std::string> menu = NeedleNameMenu(s, 0);
    REQUIRE(menu.size() == 2);
    CHECK(menu[0] == kVial);          // the opponent's battlefield names first
    CHECK(menu[1].empty());           // then the inert class
    const std::vector<Action> casts =
        OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::CastFromHand, kNeedle);
    REQUIRE(casts.size() == menu.size());
    std::vector<std::string> pins;
    for (const Action& a : casts) { pins.push_back(a.tutor_target.str()); }
    CHECK(std::find(pins.begin(), pins.end(), NeedleNamePin(kVial)) != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), NeedleNamePin(std::string())) != pins.end());
    // Goldfish with nothing to name: the inert class alone (our own activators are folded into it).
    GameState g = P16Board();
    P16Put(g, kVial, 40);
    const std::vector<std::string> gm = NeedleNameMenu(g, 0);
    REQUIRE(gm.size() == 1);
    CHECK(gm[0].empty());
}

TEST_CASE("P16 ResolveNeedleName: the pin sets the name on the Needle object; no pin takes the menu front")
{
    GameState s = P16Board();
    P16Put(s, kVial, 100030, 1);
    const int ni = P16Put(s, kNeedle, 31);
    ResolveNeedleName(s, 0, ni, NeedleNamePin(std::string()));
    CHECK(s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land.empty());
    s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land = std::string();
    ResolveNeedleName(s, 0, ni, NeedleNamePin(kVial));
    CHECK(s.battlefield[static_cast<std::size_t>(ni)].lens_imprinted_land == kVial);
    const int n2 = P16Put(s, kNeedle, 32);
    ResolveNeedleName(s, 0, n2, std::string());
    CHECK(s.battlefield[static_cast<std::size_t>(n2)].lens_imprinted_land == kVial);
}

TEST_CASE("P16 Karn's static: an opposing artifact's mana ability is stopped, a land and our own artifact are not")
{
    GameState s = P16Board();
    P16Put(s, kKarn, 50, 0);
    const int theirs = P16Put(s, kRing, 100050, 1);
    const int land   = P16Put(s, "Forest", 100051, 1);
    const int ours   = P16Put(s, kRing, 51, 0);
    CHECK(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(theirs)]));
    CHECK_FALSE(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(land)]));
    CHECK_FALSE(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(ours)]));
    CHECK(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(theirs)], ActKind::Mana));
    // Their Vial's put is stopped too; ours is not.
    const int tv = P16Put(s, kVial, 100052, 1);
    const int ov = P16Put(s, kVial, 52, 0);
    CHECK(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(tv)]));
    CHECK_FALSE(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(ov)]));
    // A creature they control is not an artifact: untouched (until a Lattice makes it one).
    const int te = P16Put(s, kElves, 100053, 1);
    CHECK_FALSE(ManaAbilityBlocked(s, s.battlefield[static_cast<std::size_t>(te)]));
}

TEST_CASE("P16 Karn +1: one variant per target identity class plus the zero-target action")
{
    GameState s = P16Board();
    P16Put(s, kKarn, 60);
    P16Put(s, kRing, 61);                 // two plain, identical, untapped Sol Rings: one class
    P16Put(s, kRing, 62);
    P16Put(s, kVial, 100060, 1);          // an opposing noncreature artifact: its own class
    P16Put(s, kElves, 63);                // a creature: not a target
    const std::vector<Action> acts = KarnActs(s, 0);
    REQUIRE(acts.size() == 3);
    int zero = 0, rings = 0, vial = 0;
    for (const Action& a : acts)
    {
        if (a.enchant_target == 0) { ++zero; }
        else if (a.enchant_target == 61 || a.enchant_target == 62) { ++rings; }
        else if (a.enchant_target == 100060) { ++vial; }
    }
    CHECK(zero == 1);
    CHECK(rings == 1);
    CHECK(vial == 1);
}

TEST_CASE("P16 Karn +1 resolves: P/T = mana value until Karn's controller's next turn; a 0-MV artifact dies")
{
    GameState s = P16Board();
    P16Put(s, kKarn, 60);
    P16Put(s, kRing, 61);
    P16Put(s, kLotus, 62);
    ApplyLoyaltyAbility(s, 0, 60, 0, 61);
    Permanent* ring = P16Find(s, 61);
    REQUIRE(ring != nullptr);
    CHECK(ring->card.IsCreature());
    CHECK(ring->card.HasType(CardType::Artifact));
    CHECK(ring->EffectivePower() == 1);
    CHECK(ring->EffectiveToughness() == 1);
    CHECK(P16Find(s, 60)->loyalty == 6);
    // The opponent's turn does not end it; ours does.
    ExpireMvAnimations(s, 1);
    CHECK(P16Find(s, 61)->card.IsCreature());
    ExpireMvAnimations(s, 0);
    CHECK_FALSE(P16Find(s, 61)->card.IsCreature());
    // Black Lotus (mana value 0) becomes a 0/0 and is put into the graveyard.
    P16Find(s, 60)->loyalty_activated_this_turn = false;
    ApplyLoyaltyAbility(s, 0, 60, 0, 62);
    CHECK(P16Find(s, 62) == nullptr);
    bool in_gy = false;
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == 62) { in_gy = true; } }
    CHECK(in_gy);
    // The zero-target choice banks the loyalty and changes nothing else.
    P16Find(s, 60)->loyalty_activated_this_turn = false;
    const int lo = P16Find(s, 60)->loyalty;
    ApplyLoyaltyAbility(s, 0, 60, 0, 0);
    CHECK(P16Find(s, 60)->loyalty == lo + 1);
    CHECK_FALSE(P16Find(s, 61)->card.IsCreature());
}

TEST_CASE("P16 Karn -2: one variant per wished name plus the decline; one copy consumed, no shuffle; own exile only")
{
    GameState s = P16Board();
    P16Put(s, kKarn, 70);
    s.players[0].sideboard.push_back(P16Card(kNeedle, 71));
    s.players[0].sideboard.push_back(P16Card(kNeedle, 72));
    s.players[0].sideboard.push_back(P16Card(kElves, 73));   // not an artifact
    s.exile.push_back(P16Card(kRing, 74));                   // ours, face up
    s.exile.push_back(P16Card(kVial, 100075));               // the opponent's: not ours to take
    const std::vector<std::string> pins = KarnWishPins(s, 0);
    REQUIRE(pins.size() == 3);
    CHECK(pins[0].empty());
    CHECK(pins[1] == kNeedle);
    CHECK(pins[2] == std::string("EX:") + kRing);
    CHECK(KarnActs(s, 1).size() == pins.size());
    const std::vector<Card> library_before(s.players[0].library.begin(), s.players[0].library.end());
    ApplyLoyaltyAbility(s, 0, 70, 1, 0, kNeedle);
    CHECK(P16Find(s, 70)->loyalty == 3);
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_name.str() == kNeedle);
    CHECK(s.players[0].sideboard.size() == 2);   // one Needle consumed, the other and the Elves stay
    const std::vector<Card> library_after(s.players[0].library.begin(), s.players[0].library.end());
    CHECK(library_after.size() == library_before.size());
    for (std::size_t i = 0; i < library_after.size() && i < library_before.size(); ++i)
    { CHECK(library_after[i].m_number == library_before[i].m_number); }
    // From exile.
    P16Find(s, 70)->loyalty_activated_this_turn = false;
    ApplyLoyaltyAbility(s, 0, 70, 1, 0, std::string("EX:") + kRing);
    CHECK(s.players[0].hand.size() == 2);
    CHECK(s.exile.size() == 1);
    CHECK(s.exile[0].m_number == 100075);
    // The decline puts nothing anywhere.
    GameState d = P16Board();
    P16Put(d, kKarn, 70);
    d.players[0].sideboard.push_back(P16Card(kNeedle, 71));
    ApplyLoyaltyAbility(d, 0, 70, 1, 0, std::string());
    CHECK(d.players[0].hand.empty());
    CHECK(d.players[0].sideboard.size() == 1);
    CHECK(P16Find(d, 70)->loyalty == 3);
}

// P14 x P16 GLUE (needs wip/ctl-p14: Overwhelming Splendor's entry, Permanent::chosen_player, deck_has_player_auras).
TEST_CASE("P16 x P14 Overwhelming Splendor: the enchanted player's non-mana, non-loyalty activations are stopped")
{
    GameState s = P16Board();
    s.deck_has_player_auras = true;
    const int vi = P16Put(s, kVial, 80);
    P16Put(s, kKarn, 81);
    P16Put(s, kElves, 82);
    const int si = P16Put(s, "Overwhelming Splendor", 100083, 1);
    s.battlefield[static_cast<std::size_t>(si)].chosen_player = 0;   // enchanting us
    CHECK((ActStaticBits(P16Def("Overwhelming Splendor").params) & GameState::kActStaticPlayer) != 0);
    CHECK(ActivationBlockedPerm(s, s.battlefield[static_cast<std::size_t>(vi)]));
    CHECK(ActivationBlocked(s, P16Card(kWraith, 84), nullptr, 0, ActKind::Other));    // cycling from hand
    CHECK_FALSE(ActivationBlocked(s, P16Card(kWraith, 85), nullptr, 1, ActKind::Other));   // not the enchanted player
    CHECK_FALSE(ActivationBlockedPerm(s, *P16Find(s, 81), ActKind::Loyalty));          // loyalty abilities exempt
    CHECK_FALSE(ManaAbilityBlocked(s, *P16Find(s, 82)));                               // mana abilities exempt
    CHECK_FALSE(OfKind(TurnSolver::CollectActionsForTest(s, true), Action::Kind::ActivateLoyalty).empty());
}
