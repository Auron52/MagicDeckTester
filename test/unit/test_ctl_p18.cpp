// Unit tests for control-deck package P18 (docs/design/control-decks-p18.md): MADNESS INSTANTS (Fiery Temper, Violent
// Eruption), the TAP+DISCARD ability family (Jaya Ballard, Task Mage; Plargg, Dean of Chaos's rummage), MONUMENT TO
// ENDURANCE's modal discard trigger, RINGS OF BRIGHTHEARTH's copy of a tap+discard activation, and CHANDRA ABLAZE's three
// loyalty abilities.
//
// WHY UNIT TESTS. Every defect here is quiet: a madness instant that "casts" without resolving is a phantom spell; a
// Monument mode not stamped on the permanent lets one mode be chosen twice; a target or discard pin dropped from the Action
// collapses distinct lines into one plan (an in-window greedy). None crashes; only a direct test sees them.
// Written AHEAD OF COMPILATION (the write-ahead batch): the first compile is the integrator's.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <set>
#include <utility>
#include <string>
#include <vector>

namespace
{

void P18Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& P18Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// A goldfish board: no provider (the default provider; FixedBurnSearchEnabled is false), 20 Swamps in the library.
GameState P18Fresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 20; ++k)
    {
        Card c = P18Def("Swamp").card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}

int P18Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool sick = false)
{
    Permanent p;
    p.card              = P18Def(name).card;
    p.card.m_number     = number;
    p.controller_index  = ctrl;
    p.owner_index       = ctrl;
    p.entered_this_turn = sick;
    if (P18Def(name).params.loyalty_start > 0) { p.loyalty = P18Def(name).params.loyalty_start; }
    s.battlefield.push_back(p);
    return number;
}

int P18Hand(GameState& s, const std::string& name, int number)
{
    Card c = P18Def(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
    return number;
}

int P18HandIdx(const GameState& s, int number)
{
    const auto& h = s.players[0].hand;
    for (int i = 0; i < static_cast<int>(h.size()); ++i) { if (h[static_cast<std::size_t>(i)].m_number == number) { return i; } }
    return -1;
}

const Permanent* P18Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int P18CountIn(const std::vector<Card>& zone, const std::string& name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

int P18Tapped(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && p.tapped) { ++n; } }
    return n;
}

// Discard `number` through the shared hook and resolve its madness with `pin` under the rollout payer.
int P18DiscardResolve(GameState& s, int number, MadnessPin pin)
{
    std::vector<MadnessPending> mq;
    const int hi = P18HandIdx(s, number);
    REQUIRE(hi >= 0);
    DiscardCardFromHand(s, 0, hi, &mq, "test");
    const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
    return ResolvePendingMadness(s, mq, MadnessWindow::PreCombatMain, pin, "test");
}

int P18Monument(const GameState& s, int number)
{
    const Permanent* p = P18Find(s, number);
    REQUIRE(p != nullptr);
    return p->MonumentModesChosen();
}

}   // namespace

// ---- 1. card data -------------------------------------------------------------------------------------------------

TEST_CASE("P18 card data: madness instants, the tap+discard family, Monument, Chandra Ablaze, Rings")
{
    P18Load();
    const CardDefinition& ft = P18Def("Fiery Temper");
    REQUIRE(ft.params.madness_cost.has_value());
    CHECK(ft.params.madness_cost->ManaValue() == 1);
    CHECK(ft.params.madness_cost->red == 1);
    CHECK(ft.params.damage == 3);
    CHECK(ft.card.IsInstant());
    CHECK(ft.card.HasKeyword(Keyword::Madness));
    const CardDefinition& ve = P18Def("Violent Eruption");
    REQUIRE(ve.params.madness_cost.has_value());
    CHECK(ve.params.madness_cost->ManaValue() == 3);
    CHECK(ve.params.damage_divided);
    CHECK(ve.params.damage == 4);
    const CardDefinition& jaya = P18Def("Jaya Ballard, Task Mage");
    REQUIRE(jaya.params.tap_discard_abilities.size() == 3);
    CHECK(jaya.params.tap_discard_abilities[0].effect == "destroy_target_color_permanent");
    CHECK(jaya.params.tap_discard_abilities[0].color == 'U');
    CHECK(jaya.params.tap_discard_abilities[0].cost.ManaValue() == 1);
    CHECK(jaya.params.tap_discard_abilities[1].effect == "damage_any_target");
    CHECK(jaya.params.tap_discard_abilities[1].amount == 3);
    CHECK(jaya.params.tap_discard_abilities[1].no_regen);
    CHECK(jaya.params.tap_discard_abilities[2].effect == "damage_each_creature_and_player");
    CHECK(jaya.params.tap_discard_abilities[2].cost.ManaValue() == 7);
    const CardDefinition& plargg = P18Def("Plargg, Dean of Chaos");
    REQUIRE(plargg.params.tap_discard_abilities.size() == 1);
    CHECK(plargg.params.tap_discard_abilities[0].effect == "draw");
    CHECK(plargg.params.tap_discard_abilities[0].cost.ManaValue() == 0);
    const CardDefinition& mon = P18Def("Monument to Endurance");
    CHECK(mon.params.discard_trigger_modal);
    CHECK(MonumentModesOffered(mon.params) == 7);
    CHECK(mon.params.discard_trigger_drain == 3);
    const CardDefinition& ch = P18Def("Chandra Ablaze");
    CHECK(ch.params.loyalty_start == 5);
    REQUIRE(ch.params.loyalty_abilities.size() == 3);
    CHECK(ch.params.loyalty_abilities[0].effect == "discard_red_damage");
    CHECK(ch.params.loyalty_abilities[1].effect == "wheel_discard_hand_draw");
    CHECK(ch.params.loyalty_abilities[2].effect == "cast_gy_red_instants_sorceries_free");
    const CardDefinition& rings = P18Def("Rings of Brighthearth");
    REQUIRE(rings.params.copy_activated_ability_cost.has_value());
    CHECK(rings.params.copy_activated_ability_cost->ManaValue() == 2);
    // Nothing else in the pool carries the new params (the byte-identity premise).
    CHECK(P18Def("Lightning Bolt").params.tap_discard_abilities.empty());
    CHECK_FALSE(P18Def("Mind Stone").params.discard_trigger_modal);
}

TEST_CASE("P18 TapDiscardPin round-trips through its tutor_target encoding")
{
    TapDiscardPin p;
    p.ability = 2; p.target = kAbilitySelfTarget; p.rings = 1; p.copy_target = 1234; p.mon = "77=dx;78=t";
    TapDiscardPin q;
    REQUIRE(DecodeTapDiscardPin(EncodeTapDiscardPin(p), q));
    CHECK(q.ability == 2);
    CHECK(q.target == kAbilitySelfTarget);
    CHECK(q.rings == 1);
    CHECK(q.copy_target == 1234);
    CHECK(q.mon == "77=dx;78=t");
    TapDiscardPin r;
    CHECK_FALSE(DecodeTapDiscardPin("Lightning Bolt", r));   // a plain tutor target is never read as a pin
}

// ---- 2. madness instants ------------------------------------------------------------------------------------------

TEST_CASE("P18 MadnessInstantSupported: fixed burn and divided burn yes, creatures yes")
{
    P18Load();
    CHECK(MadnessInstantSupported(P18Def("Fiery Temper")));
    CHECK(MadnessInstantSupported(P18Def("Violent Eruption")));
    CHECK(MadnessInstantSupported(P18Def("Markov Baron")));   // the A1 creature branch is untouched
}

TEST_CASE("P18 Fiery Temper: a pinned madness CAST resolves at the face; a DECLINE goes to the graveyard")
{
    P18Load();
    {
        GameState s = P18Fresh();
        P18Put(s, "Mountain", 50);
        P18Hand(s, "Fiery Temper", 10);
        const int life = s.players[1].life;
        const int casts = s.spells_cast_this_turn;
        CHECK(P18DiscardResolve(s, 10, MadnessPin{ 1, 0, 0 }) == 1);
        CHECK(s.players[1].life == life - 3);
        CHECK(s.spells_cast_this_turn == casts + 1);
        CHECK(P18Tapped(s) == 1);                                       // {R}, not {1}{R}{R}
        CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1); // a resolved instant goes to the graveyard
        CHECK(s.exile.empty());
    }
    {
        GameState s = P18Fresh();
        P18Put(s, "Mountain", 50);
        P18Hand(s, "Fiery Temper", 10);
        const int life = s.players[1].life;
        CHECK(P18DiscardResolve(s, 10, MadnessPin{ 0, 0, 0 }) == 0);
        CHECK(s.players[1].life == life);
        CHECK(P18Tapped(s) == 0);
        CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1);
    }
}

TEST_CASE("P18 Fiery Temper: the pinned TARGET is honoured -- an opposing creature dies, the face is untouched")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Mountain", 50);
    P18Put(s, "Elvish Mystic", 70, /*ctrl=*/1);
    P18Hand(s, "Fiery Temper", 10);
    const int life = s.players[1].life;
    CHECK(P18DiscardResolve(s, 10, MadnessPin{ 1, 0, 70 }) == 1);
    CHECK(P18Find(s, 70) == nullptr);
    CHECK(s.players[1].life == life);
}

TEST_CASE("P18 Fiery Temper: a pinned target that is gone makes the cast a DECLINE before anything is paid")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Mountain", 50);
    P18Hand(s, "Fiery Temper", 10);
    CHECK(P18DiscardResolve(s, 10, MadnessPin{ 1, 0, 4242 }) == 0);
    CHECK(P18Tapped(s) == 0);
    CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1);
}

TEST_CASE("P18 Violent Eruption: a madness cast for {1}{R}{R} deals all 4 to the face (the damage_divided model)")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Mountain", 50); P18Put(s, "Mountain", 51); P18Put(s, "Mountain", 52);
    P18Hand(s, "Violent Eruption", 10);
    const int life = s.players[1].life;
    CHECK(P18DiscardResolve(s, 10, MadnessPin{ 1, 0, 0 }) == 1);
    CHECK(s.players[1].life == life - 4);
    CHECK(P18Tapped(s) == 3);
    CHECK(P18CountIn(s.players[0].graveyard, "Violent Eruption") == 1);
}

// ---- 3. Monument to Endurance -------------------------------------------------------------------------------------

TEST_CASE("P18 Monument: pinned modes resolve, each mode once per turn, a stranded pin takes the default, then nothing")
{
    P18Load();
    GameState s = P18Fresh();
    const int mon = P18Put(s, "Monument to Endurance", 60);
    for (int k = 0; k < 4; ++k) { P18Hand(s, "Swamp", 10 + k); }
    const int opp = s.players[1].life;
    const std::string enc = "@tda/-1/0/0/0/" + std::to_string(mon) + "=x";
    {
        const TapDiscardPinScope pin(&enc);
        DiscardCardFromHand(s, 0, P18HandIdx(s, 10), nullptr, "test");
    }
    CHECK(s.players[1].life == opp - 3);                 // drain
    CHECK(P18Monument(s, mon) == 4);
    const long long stranded = g_monument_stranded.load();
    const std::size_t hand_before = s.players[0].hand.size();
    {
        const TapDiscardPinScope pin(&enc);              // drain again: already chosen -> stranded -> default (draw)
        DiscardCardFromHand(s, 0, P18HandIdx(s, 11), nullptr, "test");
    }
    CHECK(g_monument_stranded.load() == stranded + 1);
    CHECK(s.players[0].hand.size() == hand_before);      // -1 discarded, +1 drawn
    CHECK(P18Monument(s, mon) == 5);
    DiscardCardFromHand(s, 0, P18HandIdx(s, 12), nullptr, "test");   // unpinned: the only mode left, Treasure
    CHECK(P18Monument(s, mon) == 7);
    int treasures = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Treasure Token") { ++treasures; } }
    CHECK(treasures == 1);
    const int life_now = s.players[1].life;
    const std::size_t hand_now = s.players[0].hand.size();
    DiscardCardFromHand(s, 0, P18HandIdx(s, 13), nullptr, "test");   // no mode left: the trigger does nothing
    CHECK(s.players[1].life == life_now);
    CHECK(s.players[0].hand.size() == hand_now - 1);
}

TEST_CASE("P18 Monument modes are a per-object state bit set that fits the Permanent")
{
    Permanent p;
    CHECK(p.MonumentModesChosen() == 0);
    p.SetMonumentModesChosen(5);
    CHECK(p.MonumentModesChosen() == 5);
    p.SetMonumentModesChosen(0);
    CHECK(p.MonumentModesChosen() == 0);
}

// ---- 4. the tap+discard family ------------------------------------------------------------------------------------

TEST_CASE("P18 Jaya: the pinned 3-damage ability discards the pinned card and hits the pinned target")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    P18Hand(s, "Swamp", 10);
    P18Hand(s, "Mountain", 11);
    const int life = s.players[1].life;
    TapDiscardPin tp; tp.ability = 1; tp.target = 0;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Mountain";
    {
        const TapDiscardPinScope pin(&enc);
        REQUIRE(PermAbilitySourceLive(s, 0, jaya, PermAbilityMode::TapDiscardAbility, &dpin));
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyPermAbility(s, 0, jaya, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(s.players[1].life == life - 3);
    CHECK(P18CountIn(s.players[0].graveyard, "Mountain") == 1);
    CHECK(P18CountIn(s.players[0].hand, "Swamp") == 1);
}

TEST_CASE("P18 Jaya: the blue-destroy ability has no legal target vs colourless spawns -- not live, not offered")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    for (int k = 0; k < 7; ++k) { P18Put(s, "Mountain", 50 + k); }
    P18Hand(s, "Swamp", 10);
    TapDiscardPin tp; tp.ability = 0; tp.target = 50;   // a Mountain is not blue
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Swamp";
    {
        const TapDiscardPinScope pin(&enc);
        CHECK_FALSE(PermAbilitySourceLive(s, 0, jaya, PermAbilityMode::TapDiscardAbility, &dpin));
    }
    int destroy = 0, burn = 0, sweep = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapDiscardAbility) { continue; }
        TapDiscardPin q;
        REQUIRE(DecodeTapDiscardPin(a.tutor_target.str(), q));
        if (q.ability == 0) { ++destroy; } else if (q.ability == 1) { ++burn; } else if (q.ability == 2) { ++sweep; }
    }
    CHECK(destroy == 0);
    CHECK(burn >= 1);    // at least the face (own-target candidates depend on the provider's prune)
    CHECK(sweep == 1);   // one discard class, no target, no Rings, no Monument, no madness card
}

TEST_CASE("P18 Jaya + Fiery Temper: discarding Temper as the cost with a CAST pin deals 3 + 3")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    P18Put(s, "Mountain", 50);
    P18Hand(s, "Fiery Temper", 10);
    const int life = s.players[1].life;
    TapDiscardPin tp; tp.ability = 1; tp.target = 0;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Fiery Temper";
    {
        const TapDiscardPinScope pin(&enc);
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{ 1, 0, 0 });
        ApplyPermAbility(s, 0, jaya, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(s.players[1].life == life - 6);
    CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1);
}

TEST_CASE("P18 Jaya: the 6-damage mode hits each creature and each player, Jaya included")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    P18Hand(s, "Swamp", 10);
    const int me = s.players[0].life, opp = s.players[1].life;
    TapDiscardPin tp; tp.ability = 2;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Swamp";
    {
        const TapDiscardPinScope pin(&enc);
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyPermAbility(s, 0, jaya, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(s.players[0].life == me - 6);
    CHECK(s.players[1].life == opp - 6);
    CHECK(P18Find(s, jaya) == nullptr);
}

TEST_CASE("P18 Rings of Brighthearth: a pinned copy of Jaya's 3-damage ability deals 3 more, with one discard")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    P18Put(s, "Rings of Brighthearth", 2);
    P18Hand(s, "Swamp", 10);
    P18Hand(s, "Swamp", 11);
    const int life = s.players[1].life;
    TapDiscardPin tp; tp.ability = 1; tp.target = 0; tp.rings = 1; tp.copy_target = 0;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Swamp";
    {
        const TapDiscardPinScope pin(&enc);
        REQUIRE(PermAbilitySourceLive(s, 0, jaya, PermAbilityMode::TapDiscardAbility, &dpin));
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyPermAbility(s, 0, jaya, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(s.players[1].life == life - 6);
    CHECK(P18CountIn(s.players[0].hand, "Swamp") == 1);   // the copy never repays the discard
}

TEST_CASE("P18 Rings: a copy pin without a live Rings is not a live activation")
{
    P18Load();
    GameState s = P18Fresh();
    const int jaya = P18Put(s, "Jaya Ballard, Task Mage", 1);
    P18Hand(s, "Swamp", 10);
    TapDiscardPin tp; tp.ability = 1; tp.rings = 1;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Swamp";
    const TapDiscardPinScope pin(&enc);
    CHECK_FALSE(PermAbilitySourceLive(s, 0, jaya, PermAbilityMode::TapDiscardAbility, &dpin));
}

TEST_CASE("P18 Plargg: the rummage discards the pinned card and draws one")
{
    P18Load();
    GameState s = P18Fresh();
    const int pl = P18Put(s, "Plargg, Dean of Chaos", 1);
    P18Hand(s, "Mountain", 10);
    TapDiscardPin tp; tp.ability = 0;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Mountain";
    {
        const TapDiscardPinScope pin(&enc);
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyPermAbility(s, 0, pl, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(P18CountIn(s.players[0].graveyard, "Mountain") == 1);
    CHECK(P18CountIn(s.players[0].hand, "Swamp") == 1);
    CHECK(s.players[0].hand.size() == 1);
}

TEST_CASE("P18 enumeration: Plargg's rummage fans one action per discard class x madness answer")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Plargg, Dean of Chaos", 1);
    P18Put(s, "Mountain", 50);
    P18Hand(s, "Swamp", 10);
    P18Hand(s, "Fiery Temper", 11);
    int swamp = 0, temper = 0;
    std::vector<int> temper_choices;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapDiscardAbility) { continue; }
        if (a.discard_name.str() == "Swamp") { ++swamp; }
        if (a.discard_name.str() == "Fiery Temper") { ++temper; temper_choices.push_back(a.madness_choice); }
    }
    CHECK(swamp == 1);
    CHECK(temper >= 2);   // decline + the {R} cast (goldfish: the face only)
    CHECK(std::find(temper_choices.begin(), temper_choices.end(), 0) != temper_choices.end());
}

TEST_CASE("P18 enumeration: a Monument multiplies the discard actions by its mode sequences")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Plargg, Dean of Chaos", 1);
    P18Put(s, "Monument to Endurance", 60);
    P18Hand(s, "Swamp", 10);
    std::vector<std::string> mons;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapDiscardAbility) { continue; }
        TapDiscardPin q;
        REQUIRE(DecodeTapDiscardPin(a.tutor_target.str(), q));
        mons.push_back(q.mon);
    }
    std::sort(mons.begin(), mons.end());
    REQUIRE(mons.size() == 3);
    CHECK(mons[0] == "60=d");
    CHECK(mons[1] == "60=t");
    CHECK(mons[2] == "60=x");
}

// ---- 5. Chandra Ablaze --------------------------------------------------------------------------------------------

TEST_CASE("P18 Chandra +1: a red discard deals 4 at the pinned target; a non-red discard deals nothing")
{
    P18Load();
    {
        GameState s = P18Fresh();
        const int ch = P18Put(s, "Chandra Ablaze", 1);
        P18Hand(s, "Fiery Temper", 10);
        const int life = s.players[1].life;
        TapDiscardPin tp; tp.target = 0;
        const std::string enc = EncodeTapDiscardPin(tp);
        const std::string dpin = "Fiery Temper";
        {
            const TapDiscardPinScope pin(&enc);
            const ActivationDiscardPinScope dscope(&dpin);
            const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{ 0, 0, 0 });   // madness DECLINED
            ApplyLoyaltyAbility(s, 0, ch, 0);
        }
        CHECK(s.players[1].life == life - 4);
        CHECK(P18Find(s, ch)->loyalty == 6);
        CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1);
    }
    {
        GameState s = P18Fresh();
        const int ch = P18Put(s, "Chandra Ablaze", 1);
        P18Hand(s, "Swamp", 10);
        const int life = s.players[1].life;
        TapDiscardPin tp;
        const std::string enc = EncodeTapDiscardPin(tp);
        const std::string dpin = "Swamp";
        {
            const TapDiscardPinScope pin(&enc);
            const ActivationDiscardPinScope dscope(&dpin);
            ApplyLoyaltyAbility(s, 0, ch, 0);
        }
        CHECK(s.players[1].life == life);
        CHECK(P18CountIn(s.players[0].graveyard, "Swamp") == 1);
        CHECK(P18Find(s, ch)->loyalty == 6);
    }
}

TEST_CASE("P18 Chandra +1 + Fiery Temper CAST: 4 from Chandra, then 3 from the madness Temper")
{
    P18Load();
    GameState s = P18Fresh();
    const int ch = P18Put(s, "Chandra Ablaze", 1);
    P18Put(s, "Mountain", 50);
    P18Hand(s, "Fiery Temper", 10);
    const int life = s.players[1].life;
    TapDiscardPin tp;
    const std::string enc = EncodeTapDiscardPin(tp);
    const std::string dpin = "Fiery Temper";
    {
        const TapDiscardPinScope pin(&enc);
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{ 1, 0, 0 });
        ApplyLoyaltyAbility(s, 0, ch, 0);
    }
    CHECK(s.players[1].life == life - 7);
}

TEST_CASE("P18 Chandra -2: we discard our hand and draw three")
{
    P18Load();
    GameState s = P18Fresh();
    const int ch = P18Put(s, "Chandra Ablaze", 1);
    P18Hand(s, "Mountain", 10);
    P18Hand(s, "Mountain", 11);
    {
        const std::string enc = EncodeTapDiscardPin(TapDiscardPin{});
        const TapDiscardPinScope pin(&enc);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyLoyaltyAbility(s, 0, ch, 1);
    }
    CHECK(P18CountIn(s.players[0].graveyard, "Mountain") == 2);
    CHECK(s.players[0].hand.size() == 3);
    CHECK(P18CountIn(s.players[0].hand, "Swamp") == 3);
    CHECK(P18Find(s, ch)->loyalty == 3);
}

TEST_CASE("P18 no-greedy: the madness pins of a wheel's LATER triggers round-trip; older pins are byte-identical")
{
    TapDiscardPin p;
    p.mon = "77=dx";
    const std::string plain = EncodeTapDiscardPin(p);
    CHECK(plain.find('|') == std::string::npos);            // no extra: the pre-closure string exactly
    MadnessExtraPins ex;
    ex.emplace_back("Fiery Temper", MadnessPin{ 1, 0, 0 });
    ex.emplace_back("Kozilek, Test Name", MadnessPin{ 0, 2, -1 });   // a comma inside a name is safe (name last)
    p.mad_extra = EncodeMadnessExtra(ex);
    TapDiscardPin q;
    REQUIRE(DecodeTapDiscardPin(EncodeTapDiscardPin(p), q));
    CHECK(q.mon == "77=dx");                                 // the Monument part is unchanged
    const MadnessExtraPins back = DecodeMadnessExtra(q.mad_extra);
    REQUIRE(back.size() == 2);
    CHECK(back[0].first == "Fiery Temper");
    CHECK(back[0].second.choice == 1);
    CHECK(back[1].first == "Kozilek, Test Name");
    CHECK(back[1].second.choice == 0);
    CHECK(back[1].second.arm == 2);
    CHECK(back[1].second.target == -1);
}

TEST_CASE("P18 no-greedy: Chandra -2 with two madness cards -- the SECOND trigger resolves by its own pin")
{
    P18Load();
    struct Want { int first; int second; int dmg; };
    for (const Want w : { Want{ 1, 1, 6 }, Want{ 1, 0, 3 }, Want{ 0, 1, 3 }, Want{ 0, 0, 0 } })
    {
        GameState s = P18Fresh();
        const int ch = P18Put(s, "Chandra Ablaze", 1);
        P18Put(s, "Mountain", 50);
        P18Put(s, "Mountain", 51);
        P18Hand(s, "Fiery Temper", 10);
        P18Hand(s, "Fiery Temper", 11);
        const int life = s.players[1].life;
        TapDiscardPin tp;
        MadnessExtraPins ex;
        ex.emplace_back("Fiery Temper", MadnessPin{ static_cast<std::int8_t>(w.second), 0, 0 });
        tp.mad_extra = EncodeMadnessExtra(ex);
        const std::string enc = EncodeTapDiscardPin(tp);
        const std::string dpin = "Fiery Temper";
        {
            const TapDiscardPinScope pin(&enc);
            const ActivationDiscardPinScope dscope(&dpin);
            const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{ static_cast<std::int8_t>(w.first), 0, 0 });
            ApplyLoyaltyAbility(s, 0, ch, 1);
        }
        CHECK(s.players[1].life == life - w.dmg);
        CHECK(P18Tapped(s) == w.dmg / 3);
        CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 2);
    }
}

TEST_CASE("P18 no-greedy: Chandra -2 enumeration crosses the second madness card's answers with the first's")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Chandra Ablaze", 1);
    P18Put(s, "Mountain", 50);
    P18Put(s, "Mountain", 51);
    P18Hand(s, "Fiery Temper", 10);
    P18Hand(s, "Fiery Temper", 11);
    std::set<std::pair<int, int>> seen;   // (first trigger's choice, second trigger's choice)
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivateLoyalty || a.loyalty_ability != 1) { continue; }
        TapDiscardPin q;
        REQUIRE(DecodeTapDiscardPin(a.tutor_target.str(), q));
        const MadnessExtraPins ex = DecodeMadnessExtra(q.mad_extra);
        REQUIRE(ex.size() == 1);
        CHECK(ex[0].first == "Fiery Temper");
        const int c1 = a.madness_choice > 0 ? 1 : 0;
        const int c2 = ex[0].second.choice > 0 ? 1 : 0;
        seen.insert({ c1, c2 });
        CHECK(static_cast<int>(a.madness_mv) == c1 + c2);   // both casts' {R} reserved
        CHECK(a.cost.generic == c1 + c2);
    }
    CHECK(seen == std::set<std::pair<int, int>>{ { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } });
}

TEST_CASE("P18 Chandra -7: every red burn instant in the graveyard is cast free at the face and returns to it")
{
    P18Load();
    GameState s = P18Fresh();
    const int ch = P18Put(s, "Chandra Ablaze", 1);
    Permanent* w = nullptr;
    for (Permanent& p : s.battlefield) { if (p.card.m_number == ch) { w = &p; } }
    REQUIRE(w != nullptr);
    w->loyalty = 7;
    for (const char* n : { "Fiery Temper", "Violent Eruption", "Swamp" })
    {
        Card c = P18Def(n).card;
        c.m_number = 300 + static_cast<int>(s.players[0].graveyard.size());
        s.players[0].graveyard.push_back(c);
    }
    const int life = s.players[1].life;
    const int casts = s.spells_cast_this_turn;
    ApplyLoyaltyAbility(s, 0, ch, 2);
    CHECK(s.players[1].life == life - 7);
    CHECK(s.spells_cast_this_turn == casts + 2);
    CHECK(P18CountIn(s.players[0].graveyard, "Fiery Temper") == 1);
    CHECK(P18CountIn(s.players[0].graveyard, "Violent Eruption") == 1);
    CHECK(P18CountIn(s.players[0].graveyard, "Swamp") == 1);
}

TEST_CASE("P18 Chandra +1 enumeration: a non-red class is ONE variant; the red class fans target x madness")
{
    P18Load();
    GameState s = P18Fresh();
    P18Put(s, "Chandra Ablaze", 1);
    P18Put(s, "Mountain", 50);
    P18Hand(s, "Swamp", 10);
    P18Hand(s, "Fiery Temper", 11);
    int swamp = 0, temper = 0;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivateLoyalty || a.loyalty_ability != 0) { continue; }
        TapDiscardPin q;
        REQUIRE(DecodeTapDiscardPin(a.tutor_target.str(), q));
        if (a.discard_name.str() == "Swamp") { ++swamp; CHECK(q.target == 0); }
        if (a.discard_name.str() == "Fiery Temper") { ++temper; }
    }
    CHECK(swamp == 1);
    CHECK(temper >= 2);   // >= 1 target x (decline + the {R} cast)
}

TEST_CASE("P18 Chandra -7 is not offered where burn targets are searched (the P5 hook)")
{
    P18Load();
    GameState s = P18Fresh();
    const int ch = P18Put(s, "Chandra Ablaze", 1);
    for (Permanent& p : s.battlefield) { if (p.card.m_number == ch) { p.loyalty = 7; } }
    bool ult = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == 2) { ult = true; } }
    CHECK(ult == !FixedBurnSearchEnabled(s));
}
