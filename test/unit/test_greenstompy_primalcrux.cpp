// Unit tests for Primalcrux (Green Stompy onboarding, 2026-12-20): "Chroma -- This creature's power and
// toughness are each equal to the number of green mana symbols in the mana costs of permanents you
// control." Modelled as pt_equals_devotion_color "G" (chroma over permanents you control == devotion).
//
//  1. Card data and the CDA on both axes: lands add 0, hybrid {G/W} adds 1 per pip, {X} adds 0, Auras
//     we control count, Equipment with a colourless cost adds 0, an opponent's permanents add 0, a
//     token with no mana cost adds 0, and the value is LIVE (no refresh).
//  2. DevotionTo after the colour-selection hoist: mixed hybrids and two-colour devotion unchanged.
//  3. The search's entry estimate (ProjectedEntryCdaPower) = board green pips + its own six.
//  4. Lightning Greaves' haste host ranking reads the CDA: a fresh Primalcrux in hand is offered Greaves
//     over a Kalonian Tusker (it was never offered while the ranking read printed power 0).
//  5. The attack projection adds the plan's own pre-combat green pips to a ready Primalcrux.
//  6. USER ruling 2026-12-20 ("Primalcrux should not be read as 0 power. It should always be at least a 6/6
//     and typically bigger because we have other permanents out."): the learned-model features under
//     featurizer 3 (kFeaturizerLivePT) read the live P/T -- the board power sums CombatPowerOf, the plan
//     summary adds the cast creature's entry CDA (6/6 off an empty board) -- while featurizers 1 / 2 (every
//     shipped model) read exactly what they were fitted on, and a non-CDA board reads the same under all.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/KeepModel.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <functional>
#include <string>
#include <vector>

namespace
{

void EnsureCardsPx()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefPx(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int PutPx(GameState& s, const std::string& name, int number, int controller = 0, int attached_to = 0)
{
    Permanent p;
    p.card              = DefPx(name).card;
    p.card.m_number     = number;
    p.card.RehashName();
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.aura_attached_to  = attached_to;
    s.battlefield.push_back(p);
    return number;
}

const Permanent& ByNumPx(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return p; } }
    static Permanent none;
    REQUIRE_MESSAGE(false, "permanent not found: ", number);
    return none;
}

GameState FreshPx()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}

int Chroma(const GameState& s)
{
    const CardDefinition& d = DefPx("Primalcrux");
    const int p = DynamicBasePower(d, s, 0);
    CHECK(DynamicBaseToughness(d, s, 0) == p);
    return p;
}

void AddHand(GameState& s, const std::string& name, int number)
{
    Card c = DefPx(name).card;
    c.m_number = number;
    c.RehashName();
    s.players[0].hand.push_back(c);
}

void AddLibrary(GameState& s)
{
    for (int k = 0; k < 10; ++k)
    {
        Card c = DefPx("Forest").card;
        c.m_number = 900 + k;
        c.RehashName();
        s.players[0].library.push_back(c);
    }
}

bool CastsOnlyPx(const TurnSolver::Plan& p, const std::vector<std::string>& names)
{
    int casts = 0;
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand) { continue; }
        if (a.kind != Action::Kind::CastFromHand) { return false; }
        bool listed = false;
        for (const std::string& n : names) { if (a.card_name.str() == n) { listed = true; } }
        if (!listed) { return false; }
        ++casts;
    }
    return casts == static_cast<int>(names.size());
}

}   // namespace

TEST_CASE("Primalcrux: card data")
{
    EnsureCardsPx();
    const CardDefinition& d = DefPx("Primalcrux");
    CHECK(d.params.pt_equals_devotion_color == "G");
    CHECK(d.card.m_mana_cost.green == 6);
    CHECK(d.card.m_mana_cost.ManaValue() == 6);
    CHECK(d.card.m_power.value_or(-1) == 0);
    CHECK(d.card.m_toughness.value_or(-1) == 0);
    CHECK(d.card.HasKeyword(Keyword::Trample));
    CHECK(d.tmpl == CardTemplate::VanillaCreature);
}

TEST_CASE("Primalcrux chroma: lands 0, hybrid 2, {X} 0, Auras count, opponent and tokens do not, live")
{
    EnsureCardsPx();
    GameState s = FreshPx();
    PutPx(s, "Primalcrux", 1);
    const int f1 = PutPx(s, "Forest", 2);
    const int f2 = PutPx(s, "Forest", 3);
    PutPx(s, "Forest", 4);
    CHECK(Chroma(s) == 6);                              // its own six; lands have no mana cost
    PutPx(s, "Kitchen Finks", 5);                       // {1}{G/W}{G/W}
    CHECK(Chroma(s) == 8);
    PutPx(s, "Primordial Hydra", 6);                    // {X}{G}{G}: X is not a green symbol
    CHECK(Chroma(s) == 10);
    PutPx(s, "Wild Growth", 7, 0, f1);                  // Auras we control count
    PutPx(s, "Utopia Sprawl", 8, 0, f2);
    PutPx(s, "Rancor", 9, 0, 1);
    CHECK(Chroma(s) == 13);
    PutPx(s, "Lightning Greaves", 10);                  // {2}: no green symbol
    CHECK(Chroma(s) == 13);
    // Rancor's +2/+0 is on top of the CDA in combat; toughness is the chroma alone.
    CHECK(CombatPowerOf(ByNumPx(s, 1), s) == 13 + 2);
    // An opponent's green permanents are not "permanents you control".
    PutPx(s, "Gigantosaurus", 11, /*controller=*/1);
    CHECK(Chroma(s) == 13);
    // A token has no mana cost (CR 111.4) -- even one carrying a creature card's body.
    {
        Permanent tok;
        tok.card = DefPx("Kalonian Tusker").card;
        tok.card.m_mana_cost = ManaCost{};
        tok.card.m_number = 12;
        tok.controller_index = 0;
        tok.owner_index = 0;
        tok.is_token = true;
        s.battlefield.push_back(tok);
    }
    CHECK(Chroma(s) == 13);
    // LIVE: Finks leaving drops it by 2 at once, with no refresh call.
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number == 5) { s.battlefield.erase(s.battlefield.begin() + static_cast<long>(i)); break; }
    }
    CHECK(Chroma(s) == 11);
    // A second Primalcrux adds its six to both.
    PutPx(s, "Primalcrux", 13);
    CHECK(Chroma(s) == 17);
}

TEST_CASE("DevotionTo: the hoisted colour selection counts hybrids exactly as before")
{
    EnsureCardsPx();
    GameState s = FreshPx();
    PutPx(s, "Kitchen Finks", 1);                       // {1}{G/W}{G/W}
    PutPx(s, "Gigantosaurus", 2);                       // {G}x5
    CHECK(DevotionTo(s, 0, "G") == 7);
    CHECK(DevotionTo(s, 0, "W") == 2);                  // the second halves of the {G/W} pips
    CHECK(DevotionTo(s, 0, "GW") == 7);                 // each hybrid symbol once
    CHECK(DevotionTo(s, 0, "R") == 0);
    CHECK(DevotionTo(s, 0, "") == 0);
    CHECK(DevotionTo(s, 1, "G") == 0);
}

TEST_CASE("Primalcrux entry estimate: the board's green pips plus its own six")
{
    EnsureCardsPx();
    GameState s = FreshPx();
    PutPx(s, "Forest", 1);
    PutPx(s, "Kalonian Tusker", 2);                     // {G}{G}
    PutPx(s, "Wild Growth", 3, 0, 1);                   // {G}
    CHECK(ProjectedEntryCdaPower(DefPx("Primalcrux"), s, 0) == 3 + 6);
    CHECK(ProjectedEntryCdaPower(DefPx("Kalonian Tusker"), s, 0) == 0);   // not a CDA creature
}

TEST_CASE("Lightning Greaves host: a fresh Primalcrux in hand is offered Greaves (CDA-aware ranking)")
{
    EnsureCardsPx();
    heurarm::Clear();
    GameState s = FreshPx();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { PutPx(s, "Forest", 10 + k); }
    PutPx(s, "Lightning Greaves", 30);
    AddHand(s, "Primalcrux", 100);
    AddHand(s, "Kalonian Tusker", 101);
    AddLibrary(s);
    bool greaves_on_crux = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::Equip && a.sac_victim_id == 100) { greaves_on_crux = true; } }
    }
    CHECK(greaves_on_crux);
}

TEST_CASE("Primalcrux projection: the plan's own pre-combat green pips pump a ready Primalcrux")
{
    EnsureCardsPx();
    heurarm::Clear();
    // A ready Primalcrux (6/6) and three Forests; Leatherback Baloth ({G}{G}{G}) in hand. Casting the
    // Baloth pre-combat makes the Primalcrux 9/9 at combat damage; the Baloth itself is summoning-sick.
    auto board = [](int life) {
        GameState s = FreshPx();
        s.players[1].life = life;
        s.players[0].lands_played_this_turn = 1;
        PutPx(s, "Primalcrux", 1);
        for (int k = 0; k < 3; ++k) { PutPx(s, "Forest", 10 + k); }
        AddHand(s, "Leatherback Baloth", 100);
        AddLibrary(s);
        return s;
    };
    CHECK(TurnSolver::ProjectedAttackDamageForTest(board(20)) == 6);
    int best = 0;
    bool seen = false;
    for (int life = 1; life <= 15; ++life)
    {
        bool win = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(board(life), /*is_pre_combat=*/true))
        {
            if (!CastsOnlyPx(p, { "Leatherback Baloth" })) { continue; }
            seen = true;
            if (p.wins_this_turn) { win = true; }
        }
        if (win) { best = life; }
    }
    CHECK(seen);
    CHECK(best == 9);
}

namespace
{
const int kOurPowerPx   = static_cast<int>(MidGameFeature::OurTotalPower);
const int kPlanPowerPx  = static_cast<int>(MidGameFeature::PlanPowerAdded);
const int kPlanToughPx  = static_cast<int>(MidGameFeature::PlanToughnessAdded);

// Callers run heurarm::Clear() first, so the MTG_PLACEHOLDER_FEATURES experiment override is unset and each
// call reads exactly the featurizer it names.
std::vector<int> FeatsPx(const GameState& s, const MidGamePlanSummary& plan, int featurizer)
{
    return ExtractMidGameFeatures(s, plan, featurizer);
}
}   // namespace

TEST_CASE("Featurizer 3 (USER 2026-12-20): a Primalcrux on the board reads its chroma, not printed 0")
{
    EnsureCardsPx();
    heurarm::Clear();
    GameState s = FreshPx();
    PutPx(s, "Primalcrux", 1);                          // chroma 6 + Tusker's 2 = 8
    PutPx(s, "Kalonian Tusker", 2);                     // printed 3/3, {G}{G}
    for (int k = 0; k < 4; ++k) { PutPx(s, "Forest", 10 + k); }
    REQUIRE(kFeaturizerLivePT == 3);
    CHECK(FeaturizerKnown(kFeaturizerLivePT));
    const MidGamePlanSummary none{};
    CHECK(FeatsPx(s, none, kFeaturizerLivePT)[kOurPowerPx] == 8 + 3);
    // Every shipped model (1 / 2) keeps the read it was fitted on: Primalcrux printed 0.
    CHECK(FeatsPx(s, none, kFeaturizerDefinition)[kOurPowerPx] == 3);
    CHECK(FeatsPx(s, none, kFeaturizerPlaceholder)[kOurPowerPx] == 3);
    // Live: Rancor on the Primalcrux adds its own green pip AND its +2/+0 (the power combat realises).
    PutPx(s, "Rancor", 3, 0, /*attached_to=*/1);
    CHECK(FeatsPx(s, none, kFeaturizerLivePT)[kOurPowerPx] == (9 + 2) + 3);
    CHECK(FeatsPx(s, none, kFeaturizerDefinition)[kOurPowerPx] == 3);
}

TEST_CASE("Featurizer 3: a Primalcrux cast from an opening hand is at least a 6/6 in the plan summary")
{
    EnsureCardsPx();
    heurarm::Clear();
    GameState s = FreshPx();
    for (int k = 0; k < 6; ++k) { PutPx(s, "Forest", 10 + k); }   // lands carry no green symbol
    const MidGamePlanSummary sum = SummarizePlanByNames({ "Primalcrux" }, false, &s);
    CHECK(sum.power_added == 0);                        // the printed read, unchanged
    CHECK(sum.toughness_added == 0);
    CHECK(sum.cda_power_added == 6);                    // its own six {G}
    CHECK(sum.cda_toughness_added == 6);
    const std::vector<int> f3 = FeatsPx(s, sum, kFeaturizerLivePT);
    CHECK(f3[kPlanPowerPx] == 6);
    CHECK(f3[kPlanToughPx] == 6);
    const std::vector<int> f2 = FeatsPx(s, sum, kFeaturizerDefinition);
    CHECK(f2[kPlanPowerPx] == 0);
    CHECK(f2[kPlanToughPx] == 0);
    // Typically bigger: green permanents already out add their pips (Tusker {G}{G}, Wild Growth {G}).
    PutPx(s, "Kalonian Tusker", 2);
    PutPx(s, "Wild Growth", 3, 0, /*attached_to=*/10);
    const MidGamePlanSummary sum2 = SummarizePlanByNames({ "Primalcrux", "Kalonian Tusker" }, false, &s);
    CHECK(sum2.power_added == 3);
    CHECK(sum2.cda_power_added == 3 + 6);
    CHECK(FeatsPx(s, sum2, kFeaturizerLivePT)[kPlanPowerPx] == 3 + 9);
    CHECK(FeatsPx(s, sum2, kFeaturizerLivePT)[kPlanToughPx] == 3 + 9);
    // No board given (an old caller): the CDA terms stay 0, so nothing is invented.
    const MidGamePlanSummary bare = SummarizePlanByNames({ "Primalcrux" }, false);
    CHECK(bare.cda_power_added == 0);
    CHECK(bare.cda_toughness_added == 0);
}

TEST_CASE("Featurizer 3: a non-CDA board's features are unchanged from featurizer 2")
{
    EnsureCardsPx();
    heurarm::Clear();
    GameState s = FreshPx();
    PutPx(s, "Kalonian Tusker", 1);
    PutPx(s, "Leatherback Baloth", 2);
    for (int k = 0; k < 5; ++k) { PutPx(s, "Forest", 10 + k); }
    AddHand(s, "Gigantosaurus", 100);
    AddHand(s, "Forest", 101);
    AddLibrary(s);
    const MidGamePlanSummary sum = SummarizePlanByNames({ "Kalonian Tusker", "Leatherback Baloth" }, true, &s);
    CHECK(sum.cda_power_added == 0);
    CHECK(sum.cda_toughness_added == 0);
    CHECK(sum.power_added == 3 + 4);
    CHECK(sum.toughness_added == 3 + 5);
    const std::vector<int> f3 = FeatsPx(s, sum, kFeaturizerLivePT);
    const std::vector<int> f2 = FeatsPx(s, sum, kFeaturizerDefinition);
    CHECK(f3 == f2);                                    // every feature, not just the power ones
    CHECK(f3[kOurPowerPx] == 3 + 4);
    // The entry estimate's toughness twin is 0 for an ordinary creature, chroma for Primalcrux.
    CHECK(ProjectedEntryCdaToughness(DefPx("Kalonian Tusker"), s, 0) == 0);
    CHECK(ProjectedEntryCdaToughness(DefPx("Primalcrux"), s, 0) == 2 + 3 + 6);
}
