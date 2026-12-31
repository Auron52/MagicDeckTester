// Unit tests for the Planeswalkers COST FOLDS (2026-12-25, analyze-deck 5f): PlaneswalkersProvider's collected-action
// restriction (MTG_PW_LOYALTY_FOLDS, DEFAULT ON). Each fold drops an option whose outcome is identical to, or dominated by,
// one that stays (or by not activating):
//   F1 a borrowed loyalty-only +1 beside an identical one on the same borrower;
//   F2 a borrowed Vraska the Unseen -3 at a creature beside Nicol Bolas, Dragon-God's own -3;
//   F3 a borrowed Ral Zarek -2 at the opponent beside a borrowed Ajani Vengeant -2 at the opponent;
//   F4 a SUB-LETHAL Chandra Nalaar -X (own or borrowed, on board or as a cast + activate variant) when no finisher (Chandra
//      / Sorin -X, Chandra -8 short of lethal, any borrower) is present on our battlefield (unactivated) or in our hand.
// Without the provider (no deck routed) every option stays -- the engine itself prunes nothing here.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/FreeTurns.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& FDef(const char* name)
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
Card FCard(const char* name, int number)
{
    Card c = FDef(name).card;
    c.m_number = number;
    return c;
}
int FPutWalker(GameState& s, const char* name, int number, int loyalty, bool activated = false)
{
    Permanent p;
    p.card = FCard(name, number);
    p.controller_index = p.owner_index = 0;
    p.loyalty = loyalty;
    p.counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    p.loyalty_activated_this_turn = activated;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int FPutBody(GameState& s, int number, int controller, int power, int toughness)
{
    Permanent p;
    p.card.m_name = "Test Body " + std::to_string(power) + "/" + std::to_string(toughness);
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState FBase()
{
    FDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 1225;
    // Batch E (2026-12-26): the provider's LOCK-CLOSE GATE (USER rulings 15 / 16) drops opponent-side Chandra / Sorin -X
    // and Vraska -3 on a turn the free-turn lock cannot complete. These tests exercise the FOLDS, so their base is a turn
    // where freeturn::LockReachableThisTurn is TRUE: the rule armed, a real opponent, and a Lightning Bolt in our library
    // (a nonland card outside the bound's closed classification list -- it fails closed at ANY mana; a walker would not,
    // because the bound skips a walker it cannot cast). The library is read by no fold.
    s.deck_has_free_turn   = true;
    s.opponent_plays_lands = true;
    FDef("Lightning Bolt");
    s.players[0].library.push_back(FCard("Lightning Bolt", 900));
    return s;
}
int FAbility(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> FActs(const GameState& s, int walker_number, int code)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == code)
        { out.push_back(a); }
    }
    return out;
}
const PlaneswalkersProvider& FProv()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
GameState WithProv(GameState s) { s.m_provider = &FProv(); return s; }
constexpr int kOpp = opponentdeck::kNumberBase;
const char* const kBolas = "Nicol Bolas, Dragon-God";
}  // namespace

TEST_CASE("Cost fold F4: a sub-lethal Chandra Nalaar -X is dropped when no finisher is present")
{
    const int ab = FAbility(FDef("Chandra Nalaar"), "damage_x_target_creature");
    REQUIRE(ab >= 0);
    GameState s = FBase();
    FPutWalker(s, "Chandra Nalaar", 20, 6);
    FPutBody(s, kOpp + 1, 1, 4, 4);
    FPutBody(s, kOpp + 2, 1, 1, 1);
    // No provider: X = 1..4 at the 4/4 and X = 1 at the 1/1.
    CHECK(FActs(s, 20, ab).size() == 5);
    // The provider keeps only the lethal X at each class.
    const std::vector<Action> folded = FActs(WithProv(s), 20, ab);
    REQUIRE(folded.size() == 2);
    for (const Action& a : folded)
    {
        if (a.enchant_target == kOpp + 1) { CHECK(a.chosen_x == 5); }   // X = 4
        else { CHECK(a.enchant_target == kOpp + 2); CHECK(a.chosen_x == 2); }
    }
    // Chandra's loyalty below the 4/4's lethal: every X there is sub-lethal -> none at the 4/4.
    GameState low = FBase();
    FPutWalker(low, "Chandra Nalaar", 20, 3);
    FPutBody(low, kOpp + 1, 1, 4, 4);
    CHECK(FActs(low, 20, ab).size() == 3);
    CHECK(FActs(WithProv(low), 20, ab).empty());
    // Marked damage lowers the lethal amount: 4/4 with 2 damage -> X = 2 is lethal and stays.
    GameState hurt = FBase();
    FPutWalker(hurt, "Chandra Nalaar", 20, 6);
    const int b = FPutBody(hurt, kOpp + 1, 1, 4, 4);
    hurt.battlefield[static_cast<std::size_t>(b)].damage = 2;
    const std::vector<Action> h = FActs(WithProv(hurt), 20, ab);
    REQUIRE(h.size() == 1);
    CHECK(h[0].chosen_x == 3);
}

TEST_CASE("Cost fold F4: a finisher present keeps every sub-lethal X")
{
    const int ab = FAbility(FDef("Chandra Nalaar"), "damage_x_target_creature");
    auto board = [] {
        GameState s = FBase();
        FPutWalker(s, "Chandra Nalaar", 20, 6);
        FPutBody(s, kOpp + 1, 1, 4, 4);
        return s;
    };
    {   // Sorin on the battlefield, not yet activated this turn.
        GameState s = board();
        FPutWalker(s, "Sorin, Grim Nemesis", 21, 6);
        CHECK(FActs(WithProv(s), 20, ab).size() == 4);
    }
    {   // Sorin already activated this turn: no finisher.
        GameState s = board();
        FPutWalker(s, "Sorin, Grim Nemesis", 21, 6, /*activated=*/true);
        CHECK(FActs(WithProv(s), 20, ab).size() == 1);
    }
    {   // Sorin in hand.
        GameState s = board();
        s.players[0].hand.push_back(FCard("Sorin, Grim Nemesis", 40));
        CHECK(FActs(WithProv(s), 20, ab).size() == 4);
    }
    {   // A borrower in hand (Bolas could borrow Chandra's -X).
        GameState s = board();
        s.players[0].hand.push_back(FCard(kBolas, 40));
        CHECK(FActs(WithProv(s), 20, ab).size() == 4);
    }
    {   // A walker in hand with no creature damage: not a finisher.
        GameState s = board();
        s.players[0].hand.push_back(FCard("Teferi, Time Raveler", 40));
        CHECK(FActs(WithProv(s), 20, ab).size() == 1);
    }
}

TEST_CASE("Cost fold F4: Bolas borrowing Chandra -X -- Chandra herself unactivated is the finisher")
{
    const CardDefinition& ch = FDef("Chandra Nalaar");
    const int code = EncodeBorrowedLoyalty("Chandra Nalaar", FAbility(ch, "damage_x_target_creature"));
    GameState s = FBase();
    FPutWalker(s, kBolas, 20, 5);
    FPutWalker(s, "Chandra Nalaar", 21, 6);
    FPutBody(s, kOpp + 1, 1, 4, 4);
    CHECK(FActs(s, 20, code).size() == 4);
    CHECK(FActs(WithProv(s), 20, code).size() == 4);   // Chandra can still finish
    GameState t = FBase();
    FPutWalker(t, kBolas, 20, 5);
    FPutWalker(t, "Chandra Nalaar", 21, 6, /*activated=*/true);
    FPutBody(t, kOpp + 1, 1, 4, 4);
    const std::vector<Action> acts = FActs(WithProv(t), 20, code);
    REQUIRE(acts.size() == 1);
    CHECK(acts[0].chosen_x == 5);
}

TEST_CASE("Cost fold F4 on a cast + activate variant (the pin in tutor_target)")
{
    const int ab = FAbility(FDef("Chandra Nalaar"), "damage_x_target_creature");
    GameState s = WithProv(FBase());
    FPutBody(s, kOpp + 1, 1, 4, 4);
    s.players[0].hand.push_back(FCard("Chandra Nalaar", 40));
    Action v;
    v.kind = Action::Kind::CastFromHand;
    v.card_name = "Chandra Nalaar";
    v.hand_index = 0;
    v.loyalty_ability = ab;
    v.tutor_target = EncodeCastLoyaltyPin(kOpp + 1, /*chosen_x=X+1*/ 3, std::string());
    CHECK_FALSE(FProv().CollectedActionAllowed(s, v, true));   // X = 2 at a 4/4, nothing else
    v.tutor_target = EncodeCastLoyaltyPin(kOpp + 1, 5, std::string());
    CHECK(FProv().CollectedActionAllowed(s, v, true));         // X = 4: lethal
    s.players[0].hand.push_back(FCard("Sorin, Grim Nemesis", 41));
    v.tutor_target = EncodeCastLoyaltyPin(kOpp + 1, 3, std::string());
    CHECK(FProv().CollectedActionAllowed(s, v, true));         // Sorin in hand can finish
    // The plain cast (no ability) is never touched.
    Action plain = v;
    plain.loyalty_ability = -1;
    plain.tutor_target = std::string();
    CHECK(FProv().CollectedActionAllowed(s, plain, true));
}

TEST_CASE("Cost fold F1: one borrowed loyalty-only +1 per borrower")
{
    GameState s = FBase();
    FPutWalker(s, kBolas, 20, 4);
    FPutWalker(s, "Ajani Vengeant", 21, 3);
    FPutWalker(s, "Vraska the Unseen", 22, 5);
    FPutWalker(s, "Teferi, Time Raveler", 23, 4);
    auto loyalty_only = [](const GameState& g) {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(g, true))
        {
            if (a.kind != Action::Kind::ActivateLoyalty || a.sac_source_id != 20) { continue; }
            const CardParams::LoyaltyAbilityParam* ab = LoyaltyAbilityOf(CardDatabase::Instance().Lookup(kBolas),
                                                                         a.loyalty_ability);
            if (ab != nullptr && ab->effect == "loyalty_only") { ++n; }
        }
        return n;
    };
    CHECK(loyalty_only(s) == 3);
    CHECK(loyalty_only(WithProv(s)) == 1);
    // The lenders keep their own +1.
    const int aj = FAbility(FDef("Ajani Vengeant"), "loyalty_only");
    CHECK(FActs(WithProv(s), 21, aj).size() == 1);
    // The representative is the first lender in name order (Ajani Vengeant).
    CHECK(FActs(WithProv(s), 20, EncodeBorrowedLoyalty("Ajani Vengeant", aj)).size() == 1);
}

TEST_CASE("Cost fold F2: a borrowed Vraska -3 at a creature is Bolas's own -3")
{
    const int vcode = EncodeBorrowedLoyalty("Vraska the Unseen",
                                            FAbility(FDef("Vraska the Unseen"), "destroy_target_nonland_permanent"));
    const int own = FAbility(FDef(kBolas), "destroy_target_creature_or_planeswalker");
    GameState s = FBase();
    FPutWalker(s, kBolas, 20, 5);
    FPutWalker(s, "Vraska the Unseen", 21, 5);
    FPutBody(s, kOpp + 1, 1, 2, 2);
    CHECK(FActs(s, 20, vcode).size() == 1);
    CHECK(FActs(WithProv(s), 20, vcode).empty());
    CHECK(FActs(WithProv(s), 20, own).size() == 1);
    // Vraska's own -3 is untouched.
    CHECK(FActs(WithProv(s), 21, FAbility(FDef("Vraska the Unseen"), "destroy_target_nonland_permanent")).size() == 1);
}

TEST_CASE("Cost fold F3: a borrowed Ral -2 at the opponent is dominated by a borrowed Ajani -2")
{
    const int ral  = EncodeBorrowedLoyalty("Ral Zarek", FAbility(FDef("Ral Zarek"), "damage_any_target"));
    const int ajni = EncodeBorrowedLoyalty("Ajani Vengeant", FAbility(FDef("Ajani Vengeant"), "damage_any_target_gain_life"));
    GameState s = FBase();
    FPutWalker(s, kBolas, 20, 5);
    FPutWalker(s, "Ajani Vengeant", 21, 3);
    FPutWalker(s, "Ral Zarek", 22, 4);
    CHECK(FActs(s, 20, ral).size() == 2);            // no provider: both players
    CHECK(FActs(WithProv(s), 20, ral).empty());      // self pruned (B1), opponent folded (F3)
    CHECK(FActs(WithProv(s), 20, ajni).size() == 1);
    // Without Ajani on the battlefield the borrowed Ral -2 at the opponent stays.
    GameState t = FBase();
    FPutWalker(t, kBolas, 20, 5);
    FPutWalker(t, "Ral Zarek", 22, 4);
    const std::vector<Action> r = FActs(WithProv(t), 20, ral);
    REQUIRE(r.size() == 1);
    CHECK(r[0].player_target == 1);
}

TEST_CASE("Cost fold F5: on Bolas, the cheapest way to make an opponent token leave stays")
{
    const CardDefinition& bolas = FDef(kBolas);
    const int own3  = FAbility(bolas, "destroy_target_creature_or_planeswalker");
    const int vra3  = EncodeBorrowedLoyalty("Vraska the Unseen", FAbility(FDef("Vraska the Unseen"), "destroy_target_nonland_permanent"));
    const int jace1 = EncodeBorrowedLoyalty("Jace, the Mind Sculptor", FAbility(FDef("Jace, the Mind Sculptor"), "bounce_target_creature"));
    const int sorx  = EncodeBorrowedLoyalty("Sorin, Grim Nemesis", FAbility(FDef("Sorin, Grim Nemesis"), "damage_x_creature_or_walker_gain_life"));
    const int tok = GameState::kFirstOppSpawnNumber + 1;   // a spawn: a token
    GameState s = FBase();
    FPutWalker(s, kBolas, 20, 5);
    FPutWalker(s, "Vraska the Unseen", 21, 5);
    FPutWalker(s, "Jace, the Mind Sculptor", 22, 3);
    FPutBody(s, tok, 1, 1, 1);
    CHECK(FActs(s, 20, own3).size() == 1);
    CHECK(FActs(s, 20, vra3).size() == 1);
    CHECK(FActs(s, 20, jace1).size() == 1);
    GameState p = WithProv(s);
    CHECK(FActs(p, 20, own3).empty());          // 3 loyalty vs Jace -1's 1
    CHECK(FActs(p, 20, vra3).empty());
    CHECK(FActs(p, 20, jace1).size() == 1);
    // A borrowed Sorin -X kills it for 1 AND gains 1: every pure removal goes; Sorin's every X stays.
    GameState t = s;
    FPutWalker(t, "Sorin, Grim Nemesis", 23, 6);
    GameState tp = WithProv(t);
    CHECK(FActs(tp, 20, jace1).empty());
    CHECK(FActs(tp, 20, own3).empty());
    CHECK(FActs(tp, 20, sorx).size() == FActs(t, 20, sorx).size());
    // The lenders' own activations are untouched (a different walker's loyalty).
    CHECK(FActs(tp, 22, FAbility(FDef("Jace, the Mind Sculptor"), "bounce_target_creature")).size() == 1);
    // An opponent creature that is NOT a token keeps every route (exile and destroy differ for a card).
    GameState c = FBase();
    FPutWalker(c, kBolas, 20, 5);
    FPutWalker(c, "Jace, the Mind Sculptor", 22, 3);
    FPutBody(c, kOpp + 1, 1, 1, 1);
    CHECK(FActs(WithProv(c), 20, own3).size() == 1);
    CHECK(FActs(WithProv(c), 20, jace1).size() == 1);
}

// ---- F6 IDENTITY (2026-12-28; MTG_PW_ELK_IDENTITY_FOLD, DEFAULT ON): Oko, Thief of Crowns +1 at identical permanents ----
namespace
{
const char* const kOko = "Oko, Thief of Crowns";
// n untapped Food tokens made before this turn (identical: same provenance, no counters).
std::vector<int> FFoods(GameState& s, int n)
{
    if (s.next_token_number < GameState::kFirstTokenNumber) { s.next_token_number = GameState::kFirstTokenNumber; }
    const std::size_t at = s.battlefield.size();
    CreateFoodTokens(s, 0, n);
    std::vector<int> out;
    for (std::size_t i = at; i < s.battlefield.size(); ++i)
    {
        s.battlefield[i].entered_this_turn = false;
        out.push_back(s.battlefield[i].card.m_number);
    }
    return out;
}
int FBirds(GameState& s, int number)
{
    Permanent p;
    p.card = FCard("Birds of Paradise", number);
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
std::vector<int> FElkTargets(const GameState& s, int oko_number)
{
    const int ab = FAbility(FDef(kOko), "elk_transform");
    REQUIRE(ab >= 0);
    std::vector<int> out;
    for (const Action& a : FActs(s, oko_number, ab)) { out.push_back(a.enchant_target); }
    std::sort(out.begin(), out.end());
    return out;
}
bool FHas(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

TEST_CASE("Cost fold F6: Oko +1 at four identical Food tokens keeps one (the youngest); +2 is untouched")
{
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    const std::vector<int> foods = FFoods(s, 4);
    // No provider: one Elk option per Food.
    CHECK(FElkTargets(s, 20) == std::vector<int>(foods.begin(), foods.end()));
    // Provider: the youngest Food (last in battlefield order) is the class's one target.
    const GameState p = WithProv(s);
    CHECK(FElkTargets(p, 20) == std::vector<int>{ foods.back() });
    // Oko +2 (no target) stays.
    CHECK(FActs(p, 20, FAbility(FDef(kOko), "food_token")).size() == 1);
}

TEST_CASE("Cost fold F6: Foods that differ are separate classes (tapped, made this turn, counters)")
{
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    const std::vector<int> foods = FFoods(s, 4);
    for (Permanent& q : s.battlefield)
    {
        if (q.card.m_number == foods[0]) { q.tapped = true; }              // class A: {0}
        if (q.card.m_number == foods[1]) { q.entered_this_turn = true; }   // class B: {1}
    }
    // foods[2], foods[3] identical (class C) -> one; A and B singletons stay.
    CHECK(FElkTargets(WithProv(s), 20) == std::vector<int>{ foods[0], foods[1], foods[3] });
    // A counter splits too.
    GameState c = FBase();
    FPutWalker(c, kOko, 20, 4);
    const std::vector<int> cf = FFoods(c, 2);
    for (Permanent& q : c.battlefield)
    { if (q.card.m_number == cf[0]) { q.counters.Add(Counter{Counter::Type::PlusOnePlusOne, 1}); } }
    CHECK(FElkTargets(WithProv(c), 20) == cf);
}

TEST_CASE("Cost fold F6: two identical Birds keep the youngest; Birds that differ both stay")
{
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    FBirds(s, 3);
    FBirds(s, 5);
    CHECK(FElkTargets(s, 20) == std::vector<int>{ 3, 5 });
    CHECK(FElkTargets(WithProv(s), 20) == std::vector<int>{ 5 });
    // A +1/+1 counter on one (power 1, still an Elk candidate) makes them different.
    GameState d = s;
    for (Permanent& q : d.battlefield) { if (q.card.m_number == 3) { q.counters.Add(Counter{Counter::Type::PlusOnePlusOne, 1}); } }
    CHECK(FElkTargets(WithProv(d), 20) == std::vector<int>{ 3, 5 });
}

TEST_CASE("Cost fold F6: Teferi -3 names the OLDEST Bird, Oko +1 keeps the YOUNGEST -- the pair stays findable")
{
    GameState s = WithProv(FBase());
    FPutWalker(s, kOko, 20, 4);
    FPutWalker(s, "Teferi, Time Raveler", 21, 4);
    FBirds(s, 3);
    FBirds(s, 5);
    const int bounce = FAbility(FDef("Teferi, Time Raveler"), "bounce_up_to_one_art_cre_ench_draw");
    REQUIRE(bounce >= 0);
    std::vector<int> teferi;
    for (const Action& a : FActs(s, 21, bounce)) { if (a.enchant_target != 0) { teferi.push_back(a.enchant_target); } }
    CHECK(FHas(teferi, 3));
    CHECK_FALSE(FHas(teferi, 5));
    CHECK(FElkTargets(s, 20) == std::vector<int>{ 5 });
}

TEST_CASE("Cost fold F6: a Nicol Bolas, Planeswalker that could +3 our oldest Food keeps that Food too")
{
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    const std::vector<int> foods = FFoods(s, 4);
    FDef("Nicol Bolas, Planeswalker");
    s.players[0].hand.push_back(FCard("Nicol Bolas, Planeswalker", 40));
    CHECK(FElkTargets(WithProv(s), 20) == std::vector<int>{ foods.front(), foods.back() });
    // On the battlefield too.
    GameState b = FBase();
    FPutWalker(b, kOko, 20, 4);
    const std::vector<int> bf = FFoods(b, 3);
    FPutWalker(b, "Nicol Bolas, Planeswalker", 41, 5);
    CHECK(FElkTargets(WithProv(b), 20) == std::vector<int>{ bf.front(), bf.back() });
    // ...but not for a CREATURE class (the +3 needs a noncreature): two Birds still keep one.
    GameState c = FBase();
    FPutWalker(c, kOko, 20, 4);
    FBirds(c, 3);
    FBirds(c, 5);
    c.players[0].hand.push_back(FCard("Nicol Bolas, Planeswalker", 40));
    CHECK(FElkTargets(WithProv(c), 20) == std::vector<int>{ 5 });
}

TEST_CASE("Cost fold F6: a BORROWED Oko +1 (Nicol Bolas, Dragon-God) keeps every Food; Oko's own folds")
{
    GameState s = WithProv(FBase());
    FPutWalker(s, kOko, 20, 4);
    FPutWalker(s, kBolas, 21, 5);
    const std::vector<int> foods = FFoods(s, 3);
    CHECK(FElkTargets(s, 20) == std::vector<int>{ foods.back() });
    std::vector<int> borrowed;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivateLoyalty || a.sac_source_id != 21 || !IsBorrowedLoyalty(a.loyalty_ability)) { continue; }
        if (FHas(foods, a.enchant_target)) { borrowed.push_back(a.enchant_target); }
    }
    std::sort(borrowed.begin(), borrowed.end());
    CHECK(borrowed == foods);
}

TEST_CASE("Cost fold F6: a non-token, non-mana-dork class is never folded (the run-time guard)")
{
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    FPutBody(s, 3, 0, 1, 1);
    FPutBody(s, 5, 0, 1, 1);
    CHECK(FElkTargets(s, 20) == std::vector<int>{ 3, 5 });
    CHECK(FElkTargets(WithProv(s), 20) == std::vector<int>{ 3, 5 });
}

// ---- F7 FOOD POWERSET (2026-12-28; MTG_PW_FOOD_SOURCE_FOLD, DEFAULT ON): identical Foods join the interchangeable-source
// fold (k of n, the OLDEST k). Read off the activations' equiv_tag / equiv_ord after CollectActions' FinalizeFoldTags. ----
namespace
{
void FLands(GameState& s, int n, int first_number)
{
    for (int i = 0; i < n; ++i)
    {
        Permanent p;
        p.card = FCard("Forest", first_number + i);
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
}
struct FoodAct { int source; int tag; int ord; };
std::vector<FoodAct> FFoodActs(const GameState& s)
{
    std::vector<FoodAct> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapLifegain)
        { out.push_back({ a.sac_source_id, a.equiv_tag, a.equiv_ord }); }
    }
    std::sort(out.begin(), out.end(), [](const FoodAct& x, const FoodAct& y) { return x.source < y.source; });
    return out;
}
}  // namespace

TEST_CASE("Cost fold F7: four identical Foods share one class, ords oldest-first; no provider -> no fold")
{
    GameState s = FBase();
    FLands(s, 4, 60);
    const std::vector<int> foods = FFoods(s, 4);
    // No provider: tokens are refused (PermIsPlainForFold) -> every Food activation untagged.
    const std::vector<FoodAct> raw = FFoodActs(s);
    REQUIRE(raw.size() == 4);
    for (const FoodAct& f : raw) { CHECK(f.tag == 0); }
    // Provider: one nonzero tag, ords 0..3 in battlefield (entry) order -- the canonical prefix eats the oldest first.
    const std::vector<FoodAct> fa = FFoodActs(WithProv(s));
    REQUIRE(fa.size() == 4);
    for (int i = 0; i < 4; ++i)
    {
        CHECK(fa[static_cast<std::size_t>(i)].source == foods[static_cast<std::size_t>(i)]);
        CHECK(fa[static_cast<std::size_t>(i)].tag != 0);
        CHECK(fa[static_cast<std::size_t>(i)].tag == fa[0].tag);
        CHECK(fa[static_cast<std::size_t>(i)].ord == i);
    }
}

TEST_CASE("Cost fold F7 composes with F6: Oko Elks the YOUNGEST Food, the prefix eats the OLDEST")
{
    GameState s = FBase();
    FLands(s, 4, 60);
    FPutWalker(s, kOko, 20, 4);
    const std::vector<int> foods = FFoods(s, 3);
    const GameState p = WithProv(s);
    CHECK(FElkTargets(p, 20) == std::vector<int>{ foods.back() });
    const std::vector<FoodAct> fa = FFoodActs(p);
    REQUIRE(fa.size() == 3);
    CHECK(fa.back().source == foods.back());
    CHECK(fa.back().ord == 2);    // the Elk target is the LAST member: any k < n eats around it
    CHECK(fa.front().ord == 0);
}

TEST_CASE("Cost fold F7: Foods that differ are separate classes (made this turn, a counter)")
{
    GameState s = FBase();
    FLands(s, 4, 60);
    const std::vector<int> foods = FFoods(s, 4);
    for (Permanent& q : s.battlefield)
    {
        if (q.card.m_number == foods[0]) { q.entered_this_turn = true; }                                 // singleton
        if (q.card.m_number == foods[1]) { q.counters.Add(Counter{Counter::Type::PlusOnePlusOne, 1}); }  // singleton
    }
    const std::vector<FoodAct> fa = FFoodActs(WithProv(s));
    REQUIRE(fa.size() == 4);
    CHECK(fa[0].tag == 0);   // a class of one folds nothing (FinalizeFoldTags clears it)
    CHECK(fa[1].tag == 0);
    CHECK(fa[2].tag != 0);   // foods[2], foods[3]: still identical -> one class of two
    CHECK(fa[2].tag == fa[3].tag);
    CHECK(fa[2].ord == 0);
    CHECK(fa[3].ord == 1);
}

TEST_CASE("Cost fold F7: OFF while a Nicol Bolas, Planeswalker of ours could +3 our oldest Food")
{
    FDef("Nicol Bolas, Planeswalker");
    GameState s = FBase();
    FLands(s, 4, 60);
    FFoods(s, 3);
    s.players[0].hand.push_back(FCard("Nicol Bolas, Planeswalker", 40));
    for (const FoodAct& f : FFoodActs(WithProv(s))) { CHECK(f.tag == 0); }
    GameState b = FBase();
    FLands(b, 4, 60);
    FFoods(b, 3);
    FPutWalker(b, "Nicol Bolas, Planeswalker", 41, 5);
    for (const FoodAct& f : FFoodActs(WithProv(b))) { CHECK(f.tag == 0); }
}

TEST_CASE("Cost fold F7: a non-Food token is never admitted (the hook answers for Food only)")
{
    const PlaneswalkersProvider& prov = FProv();
    // F7's search wiring: the deck opts the search's own subset walk into the canonical-prefix fold (default ON).
    CHECK(prov.FoldSearchOdometerOptIn());
    GameState s = FBase();
    FFoods(s, 1);
    Permanent food = s.battlefield.back();
    CHECK(prov.TokenActivationSourceFoldAllowed(s, food));
    Permanent other = food;
    other.card = FCard("Forest", 70);   // same token flag, not a Food
    other.is_token = true;
    CHECK_FALSE(prov.TokenActivationSourceFoldAllowed(s, other));
    Permanent nontoken = food;
    nontoken.is_token = false;
    CHECK_FALSE(prov.TokenActivationSourceFoldAllowed(s, nontoken));
    Permanent opp = food;
    opp.controller_index = 1;
    CHECK_FALSE(prov.TokenActivationSourceFoldAllowed(s, opp));
}

// ---------------------------------------------------------------------------------------------------------------------
// Planeswalkers 5d claude-play sweep fixes (2026-12-28).

TEST_CASE("5d fix: an empty Vivid land keeps its OWN counter-free colour (not {U})")
{
    GameState s = FBase();
    const struct { const char* name; Color want; } lands[] = {
        { "Vivid Creek", Color::Blue }, { "Vivid Grove", Color::Green }, { "Vivid Crag", Color::Red },
        { "Vivid Marsh", Color::Black }, { "Vivid Meadow", Color::White }, { "Tendo Ice Bridge", Color::Colorless } };
    int num = 700;
    for (const auto& l : lands)
    {
        Permanent p;
        p.card = FCard(l.name, num++);
        p.controller_index = p.owner_index = 0;
        p.charge_counters = 0;
        CAPTURE(l.name);
        const std::vector<Color>& got = EffectiveProducesFor(s, 0, FDef(l.name), &p, false);
        CHECK(got == std::vector<Color>{ l.want });
    }
}

TEST_CASE("5d fix: an Elked Food has no activated ability left (no {T}/{2} paid for nothing)")
{
    GameState s = FBase();
    const std::vector<int> foods = FFoods(s, 1);
    REQUIRE(foods.size() == 1);
    CHECK(PermAbilitySourceLive(s, 0, foods[0], PermAbilityMode::TapLifegain));
    // What Oko's +1 does to the permanent (ApplyLoyaltyAbility's elk_transform): a rename drops the def.
    for (Permanent& q : s.battlefield)
    {
        if (q.card.m_number != foods[0]) { continue; }
        q.card.Rename("Elk");
        q.card.m_type_mask = 0;
        q.card.AddType(CardType::Creature);
        q.card.m_power = 3;
        q.card.m_toughness = 3;
    }
    CHECK_FALSE(PermAbilitySourceLive(s, 0, foods[0], PermAbilityMode::TapLifegain));
}

TEST_CASE("5d fix: Oko +1 offers a creature whose power >= 3 comes from counters (base power < 3)")
{
    struct ArmRestore
    {
        std::int8_t saved = heurarm::t_arm[heurarm::ELK_BASE_POWER];
        ~ArmRestore() { heurarm::t_arm[heurarm::ELK_BASE_POWER] = saved; }
    } restore;
    GameState s = FBase();
    FPutWalker(s, kOko, 20, 4);
    const int bi = FBirds(s, 31);
    s.battlefield[static_cast<std::size_t>(bi)].counters.Add(Counter{Counter::Type::PlusOnePlusOne, 6});   // a 6/7
    FPutBody(s, 32, 0, 3, 3);                                                                                 // base 3/3
    heurarm::t_arm[heurarm::ELK_BASE_POWER] = 0;
    CHECK_FALSE(FHas(FElkTargets(s, 20), 31)); // the inherited value gate reproduces the bug
    heurarm::t_arm[heurarm::ELK_BASE_POWER] = 1;
    const std::vector<int> t = FElkTargets(s, 20);   // no provider: the engine's candidate set
    CHECK(FHas(t, 31));          // Elk 3/3 + six counters = 9/9: an upgrade
    CHECK_FALSE(FHas(t, 32));    // base power 3: the Elk is no better
}

TEST_CASE("Planeswalkers compact action rows retain every eager plan and empty list")
{
    struct ArmRestore
    {
        std::int8_t saved = heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS];
        ~ArmRestore() { heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS] = saved; }
    } restore;
    HumanPlaySuppress autonomous;
    GameState s = WithProv(FBase());
    s.players[0].lands_played_this_turn = 1;
    int number = 1;
    for (const char* name : {"Mountain", "Mountain", "Forest", "Forest", "Island", "Plains"})
    {
        Permanent p;
        p.card = FCard(name, number++);
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    FPutWalker(s, "Ral Zarek", 20, 4);
    FPutWalker(s, "Oko, Thief of Crowns", 21, 4);
    FPutWalker(s, "Nissa, Voice of Zendikar", 22, 3);
    FBirds(s, 31);
    const int second_bird = FBirds(s, 32);
    s.battlefield[static_cast<std::size_t>(second_bird)].counters.Add(Counter{Counter::Type::PlusOnePlusOne, 1});
    // Different counter classes retain both legal Oko targets at the same base-power gain.
    FFoods(s, 2);
    FPutBody(s, kOpp + 1, 1, 2, 2);
    s.players[0].hand = {FCard("Gideon, Ally of Zendikar", 40)};

    heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS] = 0;
    auto baseline = TurnSolver::EnumerateMainPlansSeq(s, true);
    std::vector<TurnSolver::Plan> eager;
    TurnSolver::Plan storage;
    for (std::size_t i = 0; i < baseline.size(); ++i) { eager.push_back(baseline.At(i, storage)); }
    REQUIRE(eager.size() > 4);
    heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS] = 1;
    auto compact = TurnSolver::EnumerateMainPlansSeq(s, true);
    REQUIRE(compact.size() == eager.size());
    CHECK(compact.RealSize() < baseline.RealSize());
    bool cast_activation = false;
    for (std::size_t i = 0; i < eager.size(); ++i)
    {
        CAPTURE(i);
        const auto& p = compact.At(i, storage);
        CHECK(p == eager[i]);
        CHECK(compact.Shared(i).actions == eager[i].actions);
        for (const Action& a : p.actions)
        { cast_activation = cast_activation || (a.hand_index >= 0 && a.loyalty_ability >= 0); }
    }
    CHECK(cast_activation);
    // This base enumerator leaves idle-pass synthesis to its searched host.
    // Compaction must also preserve an empty base list without inventing a plan.
    GameState idle_state = WithProv(FBase());
    idle_state.players[0].lands_played_this_turn = 1;
    heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS] = 0;
    const auto idle_eager = TurnSolver::EnumerateMainPlansSeq(idle_state, true);
    heurarm::t_arm[heurarm::PW_COMPACT_ACTIONS] = 1;
    const auto idle_compact = TurnSolver::EnumerateMainPlansSeq(idle_state, true);
    CHECK(idle_eager.empty());
    CHECK(idle_compact.empty());
    CHECK_FALSE(GenericProvider{}.CompactMainPlanActions());
}

TEST_CASE("Planeswalkers buckets preserve Season and the mana floor before Oath of Liliana")
{
    GameState s = WithProv(FBase());
    s.battlefield.clear();
    s.turn_number = 1;
    int num = 1;
    for (const char* name : {"Forest", "Reflecting Pool", "Vivid Creek", "Birds of Paradise",
                             "Doubling Season", "Chandra Nalaar", "Oath of Liliana"})
    { s.players[0].hand.push_back(FCard(name, num++)); }
    const auto rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 7);
    CHECK(rank.front() == 6);
    CHECK(FProv().HasCleanupDiscardPolicy(s));
    CHECK(FProv().ShipsBucketBottoming(s));
    CHECK_FALSE(FProv().CleanupDiscardShedStable());
    CHECK(FProv().CleanupDiscardCandidates(s, nullptr) == std::vector<int>{6});
}

TEST_CASE("Planeswalkers buckets discard a stranded Pool before live walkers")
{
    GameState s = WithProv(FBase());
    s.players[0].hand = {FCard("Reflecting Pool", 1), FCard("Ral Zarek", 2), FCard("Doubling Season", 3),
                         FCard("Birds of Paradise", 4), FCard("Oath of Nissa", 5)};
    const auto rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 5);
    CHECK(rank.front() == 0); // Birds is not another LAND for Pool
}

TEST_CASE("Planeswalkers discard evidence fan retains every legal bucket candidate")
{
    struct ArmRestore
    {
        std::int8_t saved = heurarm::t_arm[heurarm::PW_DISCARD_FAN];
        ~ArmRestore() { heurarm::t_arm[heurarm::PW_DISCARD_FAN] = saved; }
    } restore;
    GameState s = WithProv(FBase());
    s.players[0].hand = {FCard("Oath of Liliana", 1), FCard("Ral Zarek", 2), FCard("Forest", 3)};
    s.players[0].hand[0].m_is_staged = true;
    const std::vector<std::string> required{"Ral Zarek"};
    const auto full = FProv().CleanupDiscardShedOrder(s, &required);
    REQUIRE(full.size() == 3);
    heurarm::t_arm[heurarm::PW_DISCARD_FAN] = 0;
    CHECK(FProv().CleanupDiscardCandidates(s, &required) == std::vector<int>{full.front()});
    heurarm::t_arm[heurarm::PW_DISCARD_FAN] = 1;
    const auto legal = FProv().CleanupDiscardCandidates(s, &required);
    CHECK(legal == std::vector<int>{2, 1}); // required Ral is legal but kept behind spare Forest.
    CHECK(std::find(legal.begin(), legal.end(), 0) == legal.end()); // staged Oath is in exile.
    CHECK(full.front() == 2); // staged Oath and the required Ral still use engine protection.
}

TEST_CASE("Planeswalkers bucket duplicates are live and stay ahead of surplus mana")
{
    GameState s = WithProv(FBase());
    for (int i = 1; i <= 6; ++i)
    {
        Permanent p; p.card = FCard("Forest", i); p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    FPutWalker(s, "Ral Zarek", 20, 4);
    Permanent oath; oath.card = FCard("Oath of Nissa", 21); oath.controller_index = oath.owner_index = 0;
    s.battlefield.push_back(oath);
    s.players[0].hand = {FCard("Ral Zarek", 30), FCard("Forest", 31), FCard("Oath of Nissa", 32),
                         FCard("Karn Liberated", 33)};
    const auto rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 4);
    CHECK(rank.front() == 1);
    CHECK(std::find(rank.begin(), rank.end(), 2) > rank.begin());
}

TEST_CASE("Planeswalkers buckets rank Ral first except a castable lethal Chandra")
{
    GameState s = WithProv(FBase());
    CHECK(PlaneswalkersProvider::BucketCardRank(s, FDef("Ral Zarek"))
          < PlaneswalkersProvider::BucketCardRank(s, FDef("Chandra Nalaar")));
    Permanent season; season.card = FCard("Doubling Season", 20); season.controller_index = season.owner_index = 0;
    s.battlefield.push_back(season);
    for (int i = 1; i <= 5; ++i)
    {
        Permanent p; p.card = FCard("Mountain", i); p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[1].life = 10;
    CHECK(PlaneswalkersProvider::BucketCardRank(s, FDef("Chandra Nalaar")) == 0);
    s.players[1].life = 11;
    CHECK(PlaneswalkersProvider::BucketCardRank(s, FDef("Ral Zarek"))
          < PlaneswalkersProvider::BucketCardRank(s, FDef("Chandra Nalaar")));
}

TEST_CASE("Planeswalkers bucket discard keeps staged and required-piece protections")
{
    GameState s = WithProv(FBase());
    s.players[0].hand = {FCard("Oath of Liliana", 1), FCard("Ral Zarek", 2), FCard("Forest", 3)};
    s.players[0].hand[0].m_is_staged = true;
    const auto staged = FProv().CleanupDiscardCandidates(s, nullptr);
    REQUIRE(staged.size() == 1);
    CHECK(staged.front() != 0);
    s.players[0].hand[0].m_is_staged = false;
    const std::vector<std::string> required{"Oath of Liliana"};
    const auto protected_pick = FProv().CleanupDiscardCandidates(s, &required);
    REQUIRE(protected_pick.size() == 1);
    CHECK(protected_pick.front() != 0);
}

TEST_CASE("Planeswalkers buckets keep unrestricted green beside Beacon")
{
    GameState s = WithProv(FBase());
    for (int i = 1; i <= 6; ++i)
    {
        Permanent p; p.card = FCard("Mountain", i); p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[0].hand = {FCard("Interplanar Beacon", 20), FCard("Forest", 21), FCard("Doubling Season", 22)};
    auto rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 3);
    CHECK(rank.front() == 0); // Beacon's coloured output cannot pay Season's G.
    s.players[0].hand[0] = FCard("Reflecting Pool", 20);
    s.players[0].hand[2] = FCard("Oath of Nissa", 22);
    Permanent beacon; beacon.card = FCard("Interplanar Beacon", 23); beacon.controller_index = beacon.owner_index = 0;
    s.battlefield.push_back(beacon);
    rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 3);
    CHECK(rank.front() == 1); // Pool reflects Beacon's colours as unrestricted mana.
    s.battlefield.pop_back();
    s.players[0].hand.push_back(FCard("Interplanar Beacon", 23));
    rank = PlaneswalkersProvider::BucketShedOrder(s);
    CHECK(std::find(rank.begin(), rank.end(), 3) < std::find(rank.begin(), rank.end(), 0));
}

TEST_CASE("Planeswalkers bucket overflow retains hand-duplicate classification")
{
    GameState s = WithProv(FBase());
    for (int i = 1; i <= 6; ++i)
    {
        Permanent p; p.card = FCard("Forest", i); p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    Permanent oath; oath.card = FCard("Oath of Nissa", 20); oath.controller_index = oath.owner_index = 0;
    s.battlefield.push_back(oath);
    s.players[0].hand = {FCard("Ral Zarek", 21), FCard("Ral Zarek", 22),
                         FCard("Teferi, Time Raveler", 23), FCard("Kaya, Orzhov Usurper", 24)};
    const auto rank = PlaneswalkersProvider::BucketShedOrder(s);
    REQUIRE(rank.size() == 4);
    CHECK(rank.front() == 1);
    CHECK(rank[1] == 3);
}

TEST_CASE("Planeswalkers lethal Chandra promotion uses Beacon's real spell bill")
{
    GameState s = WithProv(FBase());
    Permanent season; season.card = FCard("Doubling Season", 20); season.controller_index = season.owner_index = 0;
    s.battlefield.push_back(season);
    int num = 1;
    for (const char* name : {"Mountain", "Forest", "Forest", "Forest", "Interplanar Beacon"})
    {
        Permanent p; p.card = FCard(name, num++); p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    s.players[1].life = 10;
    CHECK(PlaneswalkersProvider::BucketCardRank(s, FDef("Chandra Nalaar")) == 0);
    s.battlefield.back().tapped = true;
    CHECK(PlaneswalkersProvider::BucketCardRank(s, FDef("Chandra Nalaar")) > 0);
}

TEST_CASE("Planeswalkers cutoff certificate excludes terminal exits and reachable extra turns")
{
    struct ArmRestore
    {
        std::int8_t saved = heurarm::t_arm[heurarm::PW_KILL_ONLY_LOCK_BOUND];
        ~ArmRestore() { heurarm::t_arm[heurarm::PW_KILL_ONLY_LOCK_BOUND] = saved; }
    } restore;
    heurarm::t_arm[heurarm::PW_KILL_ONLY_LOCK_BOUND] = 1;
    GameState s = WithProv(FBase());
    s.players[0].library = Library{};
    s.players[0].library.push_back(FCard("Ral Zarek", 50)); // fully reachable, entry4 cannot ultimate
    s.players[1].hand = {FCard("Forest", 51), FCard("Forest", 52),
                         FCard("Lightning Bolt", 53), FCard("Lightning Bolt", 54)};
    for (int i = 1; i <= 2; ++i)
    {
        Permanent p; p.card = FCard("Forest", i); p.controller_index = p.owner_index = 1;
        s.battlefield.push_back(p);
    }
    if (!FreeTurnsOn())
    {
        CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(s));
        return;
    }
    CHECK_FALSE(freeturn::LockReachableThisTurn(s));
    CHECK(FProv().FreeTurnImpossibleThisTurn(s));
    CHECK_FALSE(GenericProvider{}.FreeTurnImpossibleThisTurn(s));
    heurarm::t_arm[heurarm::PW_KILL_ONLY_LOCK_BOUND] = 0;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(s));
    heurarm::t_arm[heurarm::PW_KILL_ONLY_LOCK_BOUND] = 1;
    GameState q = s; q.opponent_plays_lands = false;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q));
    q = s; q.opponent_decked = true;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q));
    q = s; q.deck_has_free_turn = false;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q));
    q = s; q.pending_free_turn = true;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q));
    q = s; q.pending_extra_turns = 1;
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q));
    q = s; q.players[0].library.push_back(FCard("Lightning Bolt", 60));
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q)); // unknown-to-bound effect: fail closed
    q = s; FPutWalker(q, "Ral Zarek", 61, 7);
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q)); // reachable extra turn: bound fails closed
    q = s; FPutWalker(q, "Nicol Bolas, Dragon-God", 62, 5);
    CHECK_FALSE(FProv().FreeTurnImpossibleThisTurn(q)); // borrower: fail closed
}

#if !defined(_WIN32)
namespace
{
struct FKillOnlyArmPin
{
    heurarm::Slot slot;
    std::int8_t previous;
    FKillOnlyArmPin(heurarm::Slot s, int value) : slot(s), previous(heurarm::t_arm[s])
    { heurarm::t_arm[slot] = static_cast<std::int8_t>(value); }
    ~FKillOnlyArmPin() { heurarm::t_arm[slot] = previous; }
};
struct FKillOnlyVerifyScope
{
    FKillOnlyVerifyScope() { TurnSolver::SetKillOnlyVerifyForTest(true); }
    ~FKillOnlyVerifyScope() { TurnSolver::SetKillOnlyVerifyForTest(false); }
};
}

TEST_CASE("Planeswalkers cutoff certificate positively arms the exact fork oracle")
{
    FKillOnlyArmPin kill(heurarm::LEAF_KILL_ONLY, 1);
    FKillOnlyArmPin extra(heurarm::LEAF_KILL_ONLY_EXTRA, 1);
    FKillOnlyArmPin nom2(heurarm::LEAF_KILL_ONLY_NOM2, 1);
    GameState s = WithProv(FBase());
    s.deck_has_extra_turn = true;
    s.deck_free_turn_hand_intact = false;
    s.uses_second_main = false;
    s.players[0].lands_played_this_turn = 1;
    s.players[0].library = Library{}; // Remove FBase's deliberately unknown Lightning Bolt.
    s.opponent_library_dealt = true;
    for (int i = 0; i < 20; ++i)
    {
        s.players[0].library.push_back(FCard("Forest", 100 + i));
        s.players[1].library.push_back(FCard("Forest", 600 + i));
    }
    s.players[1].hand = {FCard("Forest", 502), FCard("Forest", 503),
                         FCard("Lightning Bolt", 504), FCard("Lightning Bolt", 505)};
    for (int i = 0; i < 2; ++i)
    {
        Permanent ours; ours.card = FCard("Forest", 1 + i);
        ours.controller_index = ours.owner_index = 0; s.battlefield.push_back(ours);
        Permanent theirs; theirs.card = FCard("Forest", 500 + i);
        theirs.controller_index = theirs.owner_index = 1; s.battlefield.push_back(theirs);
    }
    FPutWalker(s, "Ral Zarek", 10, 4); // Nonlethal +1/-2 choices, no reachable -7 today.
    REQUIRE(FreeTurnsOn());
    REQUIRE(freeturn::RuleArmed(s));
    REQUIRE(freeturn::FreeTurnMayFollow(s)); // The generic hand certificate must not bypass the PW gate.
    REQUIRE_FALSE(freeturn::LockReachableThisTurn(s));
    REQUIRE(M2FixModeFor(s) == 0);
    FKillOnlyArmPin rm2(heurarm::LEAF_KILL_ONLY_RM2, 1);   // the kill-only turn's parity with a per-turn (restricted) main 2
    REQUIRE(FProv().MayOpenRestrictedSecondMain() == PwM2RestrictOn());
    FKillOnlyVerifyScope verify;
    for (int enabled : {0, 1})
    {
        CAPTURE(enabled);
        FKillOnlyArmPin bound(heurarm::PW_KILL_ONLY_LOCK_BOUND, enabled);
        CHECK(FProv().FreeTurnImpossibleThisTurn(s) == (enabled != 0));
        TurnSolver::ClearPerGameCaches();
        TurnSolver::KillOnlyTally tally;
        const int result = TurnSolver::SimulateToEndForTest(s, 1, 8, s.turn_number, false, &tally);
        CHECK(result == 9);
        CHECK(tally.mismatches == 0);
        CHECK(tally.bound == 0);
        if (enabled != 0)
        {
            CHECK(tally.armed >= 1);
            CHECK(tally.skipped >= 1);
            CHECK(tally.verified >= 1);
        }
        else
        {
            CHECK(tally.armed == 0);
            CHECK(tally.verified == 0);
        }
    }
}
#endif

// ---- MTG_PW_M2_RESTRICT (2026-12-31): the per-turn main 2, and MTG_PW_ROUND_WIN_STOP ----
namespace
{
struct PwArm
{
    heurarm::Arm saved = heurarm::t_arm;
    PwArm& Set(heurarm::Slot slot, int v) { heurarm::t_arm[static_cast<int>(slot)] = static_cast<std::int8_t>(v); return *this; }
    ~PwArm() { heurarm::t_arm = saved; }
};
void FLands(GameState& s, const char* name, int count, int first)
{
    for (int i = 0; i < count; ++i)
    {
        Permanent p;
        p.card = FCard(name, first + i);
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
}
// The phase's menu with the restriction applied (post-combat collection).
std::vector<Action> FMain2(const GameState& s) { return TurnSolver::CollectActionsForTest(s, false); }
bool FOffers(const std::vector<Action>& acts, Action::Kind k, const char* name)
{
    for (const Action& a : acts) { if (a.kind == k && a.card_name.str() == name) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("Planeswalkers main 2: closed when nothing on board or in hand reads what this turn changed")
{
    PwArm arm;
    arm.Set(heurarm::PW_M2_RESTRICT, 1);
    HumanPlaySuppress autonomous;
    GameState s = FBase();
    FLands(s, "Forest", 6, 1);
    FPutWalker(s, "Chandra Nalaar", 20, 6);
    FPutWalker(s, "Karn Liberated", 21, 6, /*activated=*/true);
    s.players[0].hand = {FCard("Oko, Thief of Crowns", 40)};
    CHECK(FProv().MayOpenRestrictedSecondMain());
    CHECK_FALSE(FProv().RestrictedSecondMainLive(s));
    arm.Set(heurarm::PW_M2_RESTRICT, 0);
    CHECK_FALSE(FProv().MayOpenRestrictedSecondMain());
}

TEST_CASE("Planeswalkers main 2: the legend swap opens it, with only the namesake on the menu")
{
    PwArm arm;
    arm.Set(heurarm::PW_M2_RESTRICT, 1);
    HumanPlaySuppress autonomous;
    GameState s = WithProv(FBase());
    s.phase = Phase::PostCombatMain;
    FLands(s, "Plains", 4, 1);
    FLands(s, "Mountain", 4, 10);
    const int w = FPutWalker(s, "Ajani Vengeant", 20, 2, /*activated=*/true);
    s.players[0].hand = {FCard("Ajani Vengeant", 40), FCard("Gideon, Ally of Zendikar", 41)};
    REQUIRE(FProv().RestrictedSecondMainLive(s));
    const std::vector<Action> acts = FMain2(s);
    CHECK(FOffers(acts, Action::Kind::CastFromHand, "Ajani Vengeant"));
    CHECK_FALSE(FOffers(acts, Action::Kind::CastFromHand, "Gideon, Ally of Zendikar"));
    // Unactivated on board: main 1 could have used it first, and no swap is pending.
    s.battlefield[static_cast<std::size_t>(w)].loyalty_activated_this_turn = false;
    CHECK_FALSE(FProv().RestrictedSecondMainLive(s));
    // A namesake that died to its own activation is a swap too.
    s.battlefield.erase(s.battlefield.begin() + w);
    s.players[0].graveyard = {FCard("Ajani Vengeant", 20)};
    CHECK(FProv().RestrictedSecondMainLive(s));
}

TEST_CASE("Planeswalkers main 2: a board reader opens it only after another activation, an entrant or its own attack")
{
    PwArm arm;
    arm.Set(heurarm::PW_M2_RESTRICT, 1);
    HumanPlaySuppress autonomous;
    GameState s = FBase();
    FPutWalker(s, "Garruk, Primal Hunter", 20, 4);
    CHECK_FALSE(FProv().RestrictedSecondMainLive(s));
    GameState after = s;
    FPutWalker(after, "Nissa, Voice of Zendikar", 21, 3, /*activated=*/true);
    CHECK(FProv().RestrictedSecondMainLive(after));
    GameState entrant = s;
    const int b = FPutBody(entrant, 31, 0, 3, 3);
    CHECK_FALSE(FProv().RestrictedSecondMainLive(entrant));
    entrant.battlefield[static_cast<std::size_t>(b)].entered_this_turn = true;
    CHECK(FProv().RestrictedSecondMainLive(entrant));
    // Attack with the 4/4, then Elspeth -3.
    GameState wipe = FBase();
    FPutWalker(wipe, "Elspeth, Sun's Champion", 20, 4);
    FPutBody(wipe, 31, 0, 3, 3);
    CHECK_FALSE(FProv().RestrictedSecondMainLive(wipe));
    FPutBody(wipe, 32, 0, 4, 4);
    CHECK(FProv().RestrictedSecondMainLive(wipe));
}

TEST_CASE("Planeswalkers main 2: library readers wait for a look; a borrower keeps the whole menu")
{
    PwArm arm;
    arm.Set(heurarm::PW_M2_RESTRICT, 1);
    HumanPlaySuppress autonomous;
    GameState s = FBase();
    FPutWalker(s, "Narset, Parter of Veils", 20, 5);
    FPutWalker(s, "Karn Liberated", 21, 6, /*activated=*/true);
    CHECK_FALSE(FProv().RestrictedSecondMainLive(s));
    FPutWalker(s, "Jace, the Mind Sculptor", 22, 5, /*activated=*/true);
    CHECK(FProv().RestrictedSecondMainLive(s));
    GameState b = FBase();
    FPutWalker(b, kBolas, 20, 5, /*activated=*/true);
    CHECK(FProv().RestrictedSecondMainLive(b));
}

TEST_CASE("Planeswalkers main 2: every loyalty effect of the decklist's walkers is on the audited list")
{
    // An unlisted effect fails OPEN (the phase opens on an otherwise idle board). Jace -12 is unlisted on purpose.
    PwArm arm;
    arm.Set(heurarm::PW_M2_RESTRICT, 1);
    HumanPlaySuppress autonomous;
    for (const char* name : {"Gideon, Ally of Zendikar", "Oko, Thief of Crowns", "Garruk, Primal Hunter", "Ajani Vengeant",
             "Chandra Nalaar", "Ral Zarek", "Nissa, Voice of Zendikar", "Elspeth, Sun's Champion", "Sorin, Grim Nemesis",
             "Vraska the Unseen", "Karn Liberated", "Liliana of the Veil", "Narset, Parter of Veils"})
    {
        GameState s = FBase();
        FPutWalker(s, name, 20, 20);
        CHECK_MESSAGE(!FProv().RestrictedSecondMainLive(s), std::string(name));
    }
    GameState s = FBase();
    FPutWalker(s, "Jace, the Mind Sculptor", 20, 11);
    CHECK_FALSE(FProv().RestrictedSecondMainLive(s));
    s.battlefield.back().loyalty = 12;
    CHECK(FProv().RestrictedSecondMainLive(s));
}

TEST_CASE("Planeswalkers round-win stop: ON by default, =0 is the old order of work")
{
    PwArm arm;
    arm.Set(heurarm::PW_ROUND_WIN_STOP, 1);
    CHECK(FProv().NestedRoundWinStop());
    arm.Set(heurarm::PW_ROUND_WIN_STOP, 0);
    CHECK_FALSE(FProv().NestedRoundWinStop());
}

TEST_CASE("Greedy loyalty dominance: the horizon walk drops options and returns the same plan")
{
    HumanPlaySuppress autonomous;
    long long dropped = 0;
    for (int variant = 0; variant < 3; ++variant)
    {
        CAPTURE(variant);
        GameState s = WithProv(FBase());
        s.players[0].lands_played_this_turn = 1;
        FLands(s, "Mountain", 2, 1); FLands(s, "Forest", 2, 3); FLands(s, "Plains", 2, 5); FLands(s, "Island", 2, 7);
        FPutWalker(s, "Ral Zarek", 20, 4);
        FPutWalker(s, "Oko, Thief of Crowns", 21, 4);
        FPutWalker(s, "Nissa, Voice of Zendikar", 22, 3);
        if (variant >= 1) { FPutBody(s, kOpp + 1, 1, 2, 2); FPutBody(s, kOpp + 2, 1, 4, 4); }
        if (variant == 2) { FBirds(s, 31); s.players[1].life = 3; }
        s.players[0].hand = {FCard("Ajani Vengeant", 40), FCard("Gideon, Ally of Zendikar", 41)};
        PwArm arm;
        arm.Set(heurarm::GREEDY_LOYALTY_DOM, 1);
        const long long d0 = GreedyFoldTestCount(2);
        const TurnSolver::Plan folded = TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
        dropped += GreedyFoldTestCount(2) - d0;
        arm.Set(heurarm::GREEDY_LOYALTY_DOM, 0);
        const TurnSolver::Plan full = TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
        CHECK(folded.value == full.value);
        REQUIRE(folded.actions.size() == full.actions.size());
        for (std::size_t i = 0; i < folded.actions.size(); ++i)
        {
            CHECK(folded.actions[i].sac_source_id == full.actions[i].sac_source_id);
            CHECK(folded.actions[i].loyalty_ability == full.actions[i].loyalty_ability);
            CHECK(folded.actions[i].enchant_target == full.actions[i].enchant_target);
        }
    }
    CHECK(dropped > 0);
}
