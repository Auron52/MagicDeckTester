// Control decks P15 (2026-12-24; docs/design/control-decks-integration-plan.md §5): layers 4 / 6 / 7b in the shared
// type-statics refresh (SpellEffects.h RefreshTypeStaticsP15), both worlds and both duel sides by construction.
//   * Humility        (static_all_creatures_lose_abilities_base_1_1): layer 6 ability loss (Card::kTsAbilitiesLost +
//                     the CardDefinition::ability_loss_twin) and layer 7b base 1/1.
//   * Living Plane    (static_all_lands_creatures_1_1): layer 4 land -> creature, 7b 1/1; land summoning sickness
//                     (LandTapSick, CR 302.6).
//   * Mycosynth Lattice (static_all_permanents_artifacts): layer 4 Artifact; spend-as-any-colour.
//   * Liquimetal Coating / Torque (PermAbilityMode::TapGrantArtifact): a searched target, layer 4 until end of turn.
//   * Urborg / Yavimaya (all_lands_gain_basic_land_type): layer 4 land type + its intrinsic mana ability.
//   * CR 613.7 timestamps between Opalescence's mana-value base and the 1/1 sources (the EE + Opalescence + Living
//     Plane case; Humility vs Opalescence in both orders).
// WRITTEN AHEAD WITHOUT A COMPILE (write-ahead batch p15): the integrator's first build is the first run.
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
const char* const kHum   = "Humility";
const char* const kLP    = "Living Plane";
const char* const kLat   = "Mycosynth Lattice";
const char* const kCoat  = "Liquimetal Coating";
const char* const kTorq  = "Liquimetal Torque";
const char* const kUrb   = "Urborg, Tomb of Yawgmoth";
const char* const kYav   = "Yavimaya, Cradle of Growth";
const char* const kEE    = "Enchanted Evening";
const char* const kOpal  = "Opalescence";
const char* const kPres  = "Enchantress's Presence";   // {2}{G} enchantment: MV 3

const CardDefinition& P15Def(const std::string& name)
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

Card P15Card(const std::string& name, int number)
{
    Card c = P15Def(name).card;
    c.m_number = number;
    return c;
}

int P15Put(GameState& s, const std::string& name, int number, int controller = 0, bool entered = false)
{
    Permanent p;
    p.card = P15Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = entered;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState P15Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(P15Card("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(P15Card("Plains", 100900 + k)); }
    return s;
}

Permanent* P15Find(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

void P15Erase(GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number == number)
        { s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i)); return; }
    }
}

bool HasColor(const std::vector<Color>& v, Color c)
{
    for (Color x : v) { if (x == c) { return true; } }
    return false;
}

std::vector<Action> GrantActs(const std::vector<Action>& acts)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapGrantArtifact)
        { out.push_back(a); }
    }
    return out;
}
}   // namespace

TEST_CASE("P15 data: params and the per-game layer bits")
{
    CHECK(P15Def(kHum).params.static_all_creatures_lose_abilities_base_1_1);
    CHECK(P15Def(kLP).params.static_all_lands_creatures_1_1);
    CHECK(P15Def(kLat).params.static_all_permanents_artifacts);
    CHECK(P15Def(kLat).params.static_spend_mana_any_color);
    CHECK(P15Def(kLat).params.static_all_cards_colorless);
    CHECK(P15Def(kCoat).params.tap_grant_artifact_type_target == "any");
    CHECK(P15Def(kTorq).params.tap_grant_artifact_type_target == "nonland");
    CHECK(P15Def(kUrb).params.all_lands_gain_basic_land_type == "Swamp");
    CHECK(P15Def(kYav).params.all_lands_gain_basic_land_type == "Forest");
    CHECK(CtlLayerBits(P15Def(kHum).params) == GameState::kCtlLayerAbilityLoss);
    CHECK(CtlLayerBits(P15Def(kLP).params) == GameState::kCtlLayerLandCreature);
    CHECK((CtlLayerBits(P15Def(kCoat).params) & GameState::kCtlLayerArtifact) != 0);
    CHECK(CtlLayerBits(P15Def(kUrb).params) == GameState::kCtlLayerLandTypes);
    CHECK(CtlLayerBits(P15Def(kOpal).params) == 0);   // a pre-P15 type static brings no P15 bit
    CHECK(CtlLayerBits(P15Def("Forest").params) == 0);
    // Every permanent definition has its Humility twin; the twin points back and has no params of note.
    const CardDefinition& elves = P15Def("Llanowar Elves");
    REQUIRE(elves.ability_loss_twin != nullptr);
    CHECK(elves.ability_loss_twin->ability_loss_original == &elves);
    CHECK(elves.ability_loss_twin->params.produces.empty());
    CHECK(elves.ability_loss_twin->card.m_name.str() == "Llanowar Elves");
}

TEST_CASE("P15 Humility: every creature 1/1 with no abilities (twin def, no keywords, no mana); lords stop; undone exactly when it leaves")
{
    GameState s = P15Board();
    P15Put(s, "Forest", 101);
    P15Put(s, "Llanowar Elves", 20);
    P15Put(s, "Lord of Atlantis", 21);
    P15Put(s, "Silvergill Adept", 22);
    // Without Humility: the Elves taps for G (Forest + Elves = 2), the lord pumps the Adept.
    CHECK(AvailableManaPool(s).Total() == 2);
    CHECK(ComputeLordBonus(P15Find(s, 22)->card, s, 0, false, P15Find(s, 22)) == std::make_pair(1, 1));
    P15Put(s, kHum, 50);
    CHECK(RefreshTypeStatics(s));
    for (int n : { 20, 21, 22 })
    {
        const Permanent* p = P15Find(s, n);
        CAPTURE(p->card.m_name.str());
        CHECK(p->EffectivePower() == 1);
        CHECK(p->EffectiveToughness() == 1);
        CHECK((p->card.m_ts_mask & Card::kTsAbilitiesLost) != 0);
        CHECK(CardDatabase::Instance().LookupCached(p->card) == P15Def(p->card.m_name.str()).ability_loss_twin);
    }
    CHECK(P15Find(s, 101)->card.m_ts_mask == 0);    // a non-creature land keeps its abilities
    CHECK(P15Find(s, 50)->card.m_ts_mask == 0);     // Humility is not a creature here
    CHECK(AvailableManaPool(s).Total() == 1);       // the Elves lost its mana ability; the Forest did not
    CHECK(ComputeLordBonus(P15Find(s, 22)->card, s, 0, false, P15Find(s, 22)) == std::make_pair(0, 0));
    // Idempotent.
    const GameState again = s;
    RefreshTypeStatics(s);
    CHECK(s.battlefield == again.battlefield);
    // Humility leaves: everything is back to the printed object.
    P15Erase(s, 50);
    CHECK(RefreshTypeStatics(s));
    for (int n : { 20, 21, 22 })
    {
        const Permanent* p = P15Find(s, n);
        CAPTURE(p->card.m_name.str());
        CHECK(p->card.m_ts_mask == 0);
        CHECK(CardDatabase::Instance().LookupCached(p->card) == &P15Def(p->card.m_name.str()));
    }
    CHECK(P15Find(s, 22)->EffectivePower() == 2);
    CHECK(AvailableManaPool(s).Total() == 2);
    CHECK_FALSE(RefreshTypeStatics(s));
}

TEST_CASE("P15 Humility's leave trap: a card that left under Humility is scrubbed in hand / graveyard at the checkpoint")
{
    GameState s = P15Board();
    P15Put(s, "Llanowar Elves", 20);
    P15Put(s, kHum, 50);
    REQUIRE(RefreshTypeStatics(s));
    REQUIRE((P15Find(s, 20)->card.m_ts_mask & Card::kTsAbilitiesLost) != 0);
    // Bounce it (the copy carries the bit and the twin, as the leave's own triggers must see).
    s.players[0].hand.push_back(P15Find(s, 20)->card);
    P15Erase(s, 20);
    CHECK((s.players[0].hand.back().m_ts_mask & Card::kTsAbilitiesLost) != 0);
    TypeStaticsSbaCheckpoint(s);
    CHECK(s.players[0].hand.back().m_ts_mask == 0);
    CHECK(CardDatabase::Instance().LookupCached(s.players[0].hand.back()) == &P15Def("Llanowar Elves"));
    // No Humility in the game (stamp bit clear): the scrub is a no-op even on a stale card.
    GameState t = P15Board();
    t.deck_ctl_layers = 0;
    Card stale = P15Card("Llanowar Elves", 30);
    stale.m_ts_mask = Card::kTsAbilitiesLost;
    t.players[0].graveyard.push_back(stale);
    ScrubAbilityLossOffBattlefield(t);
    CHECK(t.players[0].graveyard.back().m_ts_mask == Card::kTsAbilitiesLost);
}

TEST_CASE("P15 Living Plane: lands are 1/1 creatures; a land that entered this turn cannot tap for mana (CR 302.6)")
{
    GameState s = P15Board();
    P15Put(s, "Forest", 101);
    P15Put(s, "Island", 102, 0, /*entered=*/true);
    P15Put(s, "Plains", 100001, 1);
    P15Put(s, kLP, 50);
    CHECK(RefreshTypeStatics(s));
    for (int n : { 101, 102, 100001 })
    {
        const Permanent* p = P15Find(s, n);
        CAPTURE(n);
        CHECK(p->card.IsLand());
        CHECK(p->card.IsCreature());
        CHECK(p->EffectivePower() == 1);
        CHECK(p->EffectiveToughness() == 1);
    }
    CHECK_FALSE(P15Find(s, 50)->card.IsCreature());
    CHECK_FALSE(LandTapSick(s, *P15Find(s, 101)));
    CHECK(LandTapSick(s, *P15Find(s, 102)));
    CHECK(ManaDefOf(s, *P15Find(s, 102), LiveManaGrant(s, 0)) == nullptr);
    CHECK(ManaDefOf(s, *P15Find(s, 101), LiveManaGrant(s, 0)) == &P15Def("Forest"));
    CHECK(AvailableManaPool(s).Total() == 1);   // only the old Forest
    // Without the stamp bit, nothing is sick (every pre-P15 deck: one bit test).
    GameState t = s;
    t.deck_ctl_layers = 0;
    CHECK_FALSE(LandTapSick(t, *P15Find(t, 102)));
    // Living Plane leaves: lands are plain lands again; the fresh Island taps.
    P15Erase(s, 50);
    RefreshTypeStatics(s);
    CHECK_FALSE(P15Find(s, 102)->card.IsCreature());
    CHECK_FALSE(LandTapSick(s, *P15Find(s, 102)));
    CHECK(AvailableManaPool(s).Total() == 2);
}

TEST_CASE("P15 CR 613.7: Enchanted Evening + Opalescence + Living Plane -- the newer 7b set decides whether lands live")
{
    for (const bool lp_newer : { true, false })
    {
        CAPTURE(lp_newer);
        GameState s = P15Board();
        P15Put(s, "Forest", 101);
        P15Put(s, kEE, 51);
        const int oi = P15Put(s, kOpal, 52);
        const int li = P15Put(s, kLP, 53);
        s.battlefield[static_cast<std::size_t>(oi)].ts_stamp = static_cast<std::uint16_t>(lp_newer ? 1025 : 1026);
        s.battlefield[static_cast<std::size_t>(li)].ts_stamp = static_cast<std::uint16_t>(lp_newer ? 1026 : 1025);
        CHECK(RefreshTypeStatics(s));
        const Permanent* f = P15Find(s, 101);
        CHECK(f->card.IsCreature());
        CHECK(f->card.IsEnchantment());
        CHECK(f->EffectiveToughness() == (lp_newer ? 1 : 0));
        CHECK(LandDiesToTypeStatics(s, P15Def("Forest")) == !lp_newer);
        // Living Plane itself (an enchantment under EE, not a land) is animated by Opalescence at its MV (4).
        CHECK(P15Find(s, 53)->EffectivePower() == 4);
        TypeStaticsSbaCheckpoint(s);
        CHECK((P15Find(s, 101) != nullptr) == lp_newer);
    }
}

TEST_CASE("P15 CR 613.7: Opalescence vs Humility in both orders")
{
    for (const bool hum_newer : { true, false })
    {
        CAPTURE(hum_newer);
        GameState s = P15Board();
        P15Put(s, kPres, 50);                       // MV 3
        P15Put(s, "Silvergill Adept", 22);          // 2/1, not an enchantment
        const int oi = P15Put(s, kOpal, 52);
        const int hi = P15Put(s, kHum, 53);         // MV 4
        s.battlefield[static_cast<std::size_t>(oi)].ts_stamp = static_cast<std::uint16_t>(hum_newer ? 1025 : 1026);
        s.battlefield[static_cast<std::size_t>(hi)].ts_stamp = static_cast<std::uint16_t>(hum_newer ? 1026 : 1025);
        CHECK(RefreshTypeStatics(s));
        // Humility newer: every creature 1/1. Opalescence newer: animated enchantments are MV/MV, others 1/1.
        CHECK(P15Find(s, 50)->EffectivePower() == (hum_newer ? 1 : 3));
        CHECK(P15Find(s, 53)->EffectivePower() == (hum_newer ? 1 : 4));
        CHECK(P15Find(s, 22)->EffectivePower() == 1);
        // Humility is a creature, so it loses its ability -- and still applies (CR 613.6).
        CHECK((P15Find(s, 53)->card.m_ts_mask & Card::kTsAbilitiesLost) != 0);
        CHECK((P15Find(s, 22)->card.m_ts_mask & Card::kTsAbilitiesLost) != 0);
        CHECK_FALSE(P15Find(s, 52)->card.IsCreature());   // a lone Opalescence never animates itself
        const GameState again = s;
        RefreshTypeStatics(s);
        CHECK(s.battlefield == again.battlefield);
    }
}

TEST_CASE("P15 byte-identity guard: an EE / Opalescence-only board takes the pre-P15 pass and never stamps")
{
    GameState s = P15Board();
    P15Put(s, "Forest", 101);
    P15Put(s, kPres, 50);
    P15Put(s, kEE, 51);
    P15Put(s, kOpal, 52);
    CHECK(RefreshTypeStatics(s));
    for (const Permanent& p : s.battlefield)
    {
        CAPTURE(p.card.m_name.str());
        CHECK(p.ts_stamp == 0);
        CHECK((p.card.m_ts_mask & (Card::kTsAddedArtifact | Card::kTsAbilitiesLost)) == 0);
    }
    CHECK_FALSE(TypeStaticsOnBattlefield(s).AnyP15());
}

TEST_CASE("P15 Mycosynth Lattice: every permanent is also an artifact; undone when it leaves; any-colour spend flag")
{
    GameState s = P15Board();
    P15Put(s, "Forest", 101);
    P15Put(s, "Mind Stone", 60);
    P15Put(s, "Llanowar Elves", 20, 1);
    P15Put(s, kLat, 61);
    CHECK(RefreshTypeStatics(s));
    CHECK(P15Find(s, 101)->card.HasType(CardType::Artifact));
    CHECK(P15Find(s, 20)->card.HasType(CardType::Artifact));
    CHECK(P15Find(s, 101)->card.m_ts_mask == Card::kTsAddedArtifact);
    CHECK(P15Find(s, 60)->card.m_ts_mask == 0);   // already an artifact
    CHECK(P15ManaGrantsNow(s).any_color);
    P15Erase(s, 61);
    RefreshTypeStatics(s);
    CHECK_FALSE(P15Find(s, 101)->card.HasType(CardType::Artifact));
    CHECK(P15Find(s, 60)->card.HasType(CardType::Artifact));
    CHECK_FALSE(P15ManaGrantsNow(s).any_color);
}

TEST_CASE("P15 Liquimetal Coating / Torque: searched target set, the grant, and its end at cleanup")
{
    GameState s = P15Board();
    P15Put(s, kCoat, 70);
    P15Put(s, "Mind Stone", 60);         // already an artifact: never a target (sound dominance fold)
    P15Put(s, "Forest", 101);
    P15Put(s, kPres, 50);
    P15Put(s, "Plains", 100001, 1);      // the opponent's land
    const std::vector<Action> acts = GrantActs(TurnSolver::CollectActionsForTest(s, true));
    std::set<int> tgts;
    for (const Action& a : acts) { tgts.insert(a.sac_victim_id); CHECK(a.sac_source_id == 70); }
    CHECK(tgts == std::set<int>{ 101, 50, 100001 });
    // Torque: nonland only.
    const CardDefinition& torq = P15Def(kTorq);
    CHECK_FALSE(TapGrantArtifactTargetLegal(s, 0, torq, *P15Find(s, 101)));
    CHECK(TapGrantArtifactTargetLegal(s, 0, torq, *P15Find(s, 50)));
    CHECK_FALSE(TapGrantArtifactTargetLegal(s, 0, torq, *P15Find(s, 60)));
    // Resolve on the pinned Forest.
    const CardDefinition& coat = P15Def(kCoat);
    CHECK(ResolveTapGrantArtifact(s, 0, coat, kCoat, 101));
    CHECK(static_cast<bool>(P15Find(s, 101)->coated_artifact_eot));   // a bit-field (GCC: no bool& binding)
    CHECK(P15Find(s, 101)->card.HasType(CardType::Artifact));
    CHECK((P15Find(s, 101)->card.m_ts_mask & Card::kTsAddedArtifact) != 0);
    CHECK_FALSE(TapGrantArtifactTargetLegal(s, 0, coat, *P15Find(s, 101)));   // already coated
    // A stale pin (the target left) is a no-op.
    CHECK_FALSE(ResolveTapGrantArtifact(s, 0, coat, kCoat, 9999));
    // Cleanup (both cleanup sites: clear the bit, then refresh): the type goes.
    P15Find(s, 101)->coated_artifact_eot = false;
    CHECK(RefreshTypeStatics(s));
    CHECK_FALSE(P15Find(s, 101)->card.HasType(CardType::Artifact));
    CHECK(P15Find(s, 101)->card.m_ts_mask == 0);
    // Coating tapped: nothing offered.
    GameState t = s;
    P15Find(t, 70)->tapped = true;
    CHECK(GrantActs(TurnSolver::CollectActionsForTest(t, true)).empty());
}

TEST_CASE("P15 Urborg / Yavimaya: every land has the granted type and taps for its colour too")
{
    GameState s = P15Board();
    P15Put(s, "Forest", 101);
    P15Put(s, "Plains", 100001, 1);
    const CardDefinition& forest = P15Def("Forest");
    CHECK_FALSE(LandHasSubtypeNow(s, *P15Find(s, 101), "Swamp"));
    CHECK_FALSE(HasColor(EffectiveProducesFor(s, 0, forest, P15Find(s, 101)), Color::Black));
    P15Put(s, kUrb, 80);
    CHECK(LandHasSubtypeNow(s, *P15Find(s, 101), "Swamp"));
    CHECK(LandHasSubtypeNow(s, *P15Find(s, 100001), "Swamp"));   // both sides
    CHECK(LandHasSubtypeNow(s, *P15Find(s, 101), "Forest"));
    CHECK(HasColor(EffectiveProducesFor(s, 0, forest, P15Find(s, 101)), Color::Black));
    CHECK(HasColor(EffectiveProducesFor(s, 0, forest, P15Find(s, 101)), Color::Green));
    // Urborg itself is a Swamp; with Yavimaya too, a Plains is a Swamp Forest.
    P15Put(s, kYav, 81);
    CHECK(LandHasSubtypeNow(s, *P15Find(s, 100001), "Forest"));
    CHECK(HasColor(EffectiveProducesFor(s, 1, P15Def("Plains"), P15Find(s, 100001)), Color::Green));
    // A hand-card / definition-only query is untouched (the land is not on the battlefield).
    CHECK_FALSE(HasColor(EffectiveProducesFor(s, 0, forest, nullptr), Color::Black));
    // Without the stamp bit: no grant (every pre-P15 deck).
    GameState t = s;
    t.deck_ctl_layers = 0;
    CHECK_FALSE(LandHasSubtypeNow(t, *P15Find(t, 101), "Swamp"));
}
