// Unit tests for the Planeswalkers deck, batch D (2026-12-24): Nicol Bolas, Dragon-God.
//   * The static: Bolas has every loyalty ability of every OTHER planeswalker on the battlefield -- borrowed abilities
//     enumerated on Bolas (encoded in Action::loyalty_ability, one lender per name), the cost paid from Bolas's loyalty,
//     one activation per turn for Bolas while the lender keeps its own, self-references meaning Bolas.
//   * +1 draw a card, each opponent exiles a card from hand or a permanent (the opponent's cleanup-rule choice).
//   * -3 destroy target creature or planeswalker (opponent targets searched, identity-folded).
//   * -8 each opponent without a legendary creature or planeswalker loses the game (won_by_effect), including the
//     Doubling Season line: Bolas enters at 8 and -8s the turn he lands (the cast + activate variant).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDeck.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr const char* kBolas = "Nicol Bolas, Dragon-God";
const CardDefinition& DDef(const char* name)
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
Card DCard(const char* name, int number)
{
    Card c = DDef(name).card;
    c.m_number = number;
    return c;
}
int DPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = DCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int DPutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = DPut(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
int DPutBody(GameState& s, int number, int controller, int power, int toughness, bool legendary = false)
{
    Permanent p;
    p.card.m_name = "Test Body " + std::to_string(power) + "/" + std::to_string(toughness);
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    if (legendary) { p.card.AddSupertype(Supertype::Legendary); }
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState DBase()
{
    DDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 2412;
    return s;
}
const Permanent* DFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int DAbility(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> DWalkerActions(const GameState& s, int walker_number)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number) { out.push_back(a); } }
    return out;
}
std::vector<Action> DWith(const std::vector<Action>& acts, int code)
{
    std::vector<Action> out;
    for (const Action& a : acts) { if (a.loyalty_ability == code) { out.push_back(a); } }
    return out;
}
const PlaneswalkersProvider& DProv()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
constexpr int kOpp = opponentdeck::kNumberBase;   // the opponent's card band
}  // namespace

TEST_CASE("Nicol Bolas, Dragon-God: card data, ability text, lender keys")
{
    const CardDefinition& b = DDef(kBolas);
    CHECK(b.card.m_mana_cost.ManaValue() == 5);
    CHECK(b.card.m_mana_cost.blue == 1);
    CHECK(b.card.m_mana_cost.black == 3);
    CHECK(b.card.m_mana_cost.red == 1);
    CHECK(b.card.HasType(CardType::Planeswalker));
    CHECK(b.card.HasSupertype(Supertype::Legendary));
    CHECK(b.params.loyalty_start == 4);
    CHECK(b.params.has_other_walkers_loyalty_abilities);
    REQUIRE(b.params.loyalty_abilities.size() == 3);
    CHECK(b.params.loyalty_abilities[0].delta == 1);
    CHECK(b.params.loyalty_abilities[1].delta == -3);
    CHECK(b.params.loyalty_abilities[2].delta == -8);
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[0]).find("draw a card") != std::string::npos);
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[1]).find("creature or planeswalker") != std::string::npos);
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[2]).find("loses the game") != std::string::npos);
    // Bolas is not a lender (a second borrower lends only its printed abilities -- its own); Karn is.
    CHECK_FALSE(LoyaltyLenderDef(&b));
    CHECK(LoyaltyLenderDef(&DDef("Karn Liberated")));
    // No two lender names in the database share a key (a collision would fail closed).
    int collisions = -1;
    LoyaltyLenderDefByKey(0, &collisions);
    CHECK(collisions == 0);
    const int code = EncodeBorrowedLoyalty("Karn Liberated", 0);
    CHECK(IsBorrowedLoyalty(code));
    CHECK_FALSE(IsBorrowedLoyalty(2));
    CHECK(BorrowedLoyaltyIndex(code) == 0);
    const CardDefinition* src = nullptr;
    const CardParams::LoyaltyAbilityParam* ab = LoyaltyAbilityOf(&b, code, &src);
    REQUIRE(ab != nullptr);
    CHECK(src == &DDef("Karn Liberated"));
    CHECK(ab->effect == "target_player_exiles_hand_card");
    // A non-borrower never resolves a code (fail closed).
    CHECK(LoyaltyAbilityOf(&DDef("Karn Liberated"), code) == nullptr);
    CHECK(LoyaltyActionLabel(kBolas, code).find("Karn Liberated") != std::string::npos);
}

TEST_CASE("Bolas borrows every other walker's abilities: one lender per name, cost from Bolas, one activation a turn")
{
    const CardDefinition& karn = DDef("Karn Liberated");
    const int plus4 = EncodeBorrowedLoyalty("Karn Liberated", DAbility(karn, "target_player_exiles_hand_card"));
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    DPutWalker(s, "Karn Liberated", 21, 6);
    DPutWalker(s, "Karn Liberated", 22, 6);   // a second Karn lends the same abilities: no duplicate actions
    s.players[1].hand.push_back(DCard("Forest", kOpp + 50));
    s.players[0].hand.push_back(DCard("Forest", 7));
    const std::vector<Action> bolas = DWalkerActions(s, 20);
    const std::vector<Action> borrowed_plus4 = DWith(bolas, plus4);
    CHECK_FALSE(borrowed_plus4.empty());
    std::vector<Action> borrowed;
    for (const Action& a : bolas) { if (IsBorrowedLoyalty(a.loyalty_ability)) { borrowed.push_back(a); } }
    std::vector<Action> karn21 = DWalkerActions(s, 21);
    // Bolas's borrowed list mirrors ONE Karn's own list (the -14 is never enumerated on either).
    CHECK(borrowed.size() == karn21.size());
    // -3 needs 3 loyalty: Bolas at 4 can pay it; the -14 never appears.
    CHECK(DWith(bolas, EncodeBorrowedLoyalty("Karn Liberated", 2)).empty());

    // Borrow Karn's +4 at the opponent: Bolas goes to 8, Karn untouched and still free to activate.
    GameState a = s;
    ApplyLoyaltyAbility(a, 0, 20, plus4, 0, std::string(), false, -1, /*player_target=*/1);
    CHECK(DFind(a, 20)->loyalty == 8);
    CHECK(DFind(a, 20)->loyalty_activated_this_turn);
    CHECK(DFind(a, 21)->loyalty == 6);
    CHECK_FALSE(DFind(a, 21)->loyalty_activated_this_turn);
    CHECK(a.players[1].hand.empty());
    CHECK(DWalkerActions(a, 20).empty());          // Bolas's one activation is spent
    CHECK_FALSE(DWalkerActions(a, 21).empty());    // Karn keeps his own
    // A second activation of Bolas this turn is a no-op (own or borrowed).
    GameState b = a;
    ApplyLoyaltyAbility(b, 0, 20, 0);
    CHECK(DFind(b, 20)->loyalty == 8);

    // The lender gone: the borrowed ability no longer exists (no-op, nothing spent).
    GameState c = DBase();
    DPutWalker(c, kBolas, 20, 4);
    ApplyLoyaltyAbility(c, 0, 20, plus4, 0, std::string(), false, -1, 1);
    CHECK(DFind(c, 20)->loyalty == 4);
    CHECK_FALSE(DFind(c, 20)->loyalty_activated_this_turn);
    for (const Action& x : DWalkerActions(c, 20)) { CHECK_FALSE(IsBorrowedLoyalty(x.loyalty_ability)); }
}

TEST_CASE("A borrowed Gideon +1 animates BOLAS (the lender's 5/5), Gideon stays a planeswalker")
{
    const CardDefinition& gid = DDef("Gideon, Ally of Zendikar");
    const int plus1 = EncodeBorrowedLoyalty("Gideon, Ally of Zendikar", DAbility(gid, "animate_self_typed"));
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    DPutWalker(s, "Gideon, Ally of Zendikar", 21, 4);
    ApplyLoyaltyAbility(s, 0, 20, plus1);
    const Permanent* b = DFind(s, 20);
    REQUIRE(b != nullptr);
    CHECK(b->is_animated);
    CHECK(b->loyalty == 5);
    CHECK(CombatPowerOf(*b, s) == 5);
    CHECK(CombatToughnessOf(*b, s) == 5);
    CHECK(b->card.HasType(CardType::Planeswalker));
    CHECK_FALSE(DFind(s, 21)->is_animated);
    CHECK(DFind(s, 21)->loyalty == 4);
}

TEST_CASE("A borrowed target-player ability keeps the player axis (and the lender's provider prune)")
{
    const CardDefinition& ch = DDef("Chandra Nalaar");
    const int li = DAbility(ch, "damage_target_player");
    const int code = EncodeBorrowedLoyalty("Chandra Nalaar", li);
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    DPutWalker(s, "Chandra Nalaar", 21, 6);
    // No provider: both players.
    std::vector<Action> acts = DWith(DWalkerActions(s, 20), code);
    REQUIRE(acts.size() == 2);
    CHECK(acts[0].player_target == 1);
    CHECK(acts[1].player_target == 0);
    // The Planeswalkers provider prunes the self target of a damage ability -- keyed on the LENDER's effect.
    GameState p = s;
    p.m_provider = &DProv();
    acts = DWith(DWalkerActions(p, 20), code);
    REQUIRE(acts.size() == 1);
    CHECK(acts[0].player_target == 1);
    ApplyLoyaltyAbility(s, 0, 20, code, 0, std::string(), false, -1, 1);
    CHECK(s.players[1].life == 19);
    CHECK(DFind(s, 20)->loyalty == 5);
    CHECK(DFind(s, 21)->loyalty == 6);
}

TEST_CASE("A borrowed -X is paid from Bolas: Sorin -X at an opponent creature")
{
    const CardDefinition& so = DDef("Sorin, Grim Nemesis");
    const int code = EncodeBorrowedLoyalty("Sorin, Grim Nemesis", DAbility(so, "damage_x_creature_or_walker_gain_life"));
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    DPutWalker(s, "Sorin, Grim Nemesis", 21, 6);
    DPutBody(s, kOpp + 1, 1, 3, 3);
    // X ranges over BOLAS's loyalty (1..4), not Sorin's (6).
    const std::vector<Action> acts = DWith(DWalkerActions(s, 20), code);
    CHECK(acts.size() == 4);
    for (const Action& a : acts) { CHECK(a.enchant_target == kOpp + 1); CHECK(a.chosen_x - 1 <= 4); }
    ApplyLoyaltyAbility(s, 0, 20, code, kOpp + 1, std::string(), false, /*count=X*/ 3);
    CHECK(DFind(s, 20)->loyalty == 1);
    CHECK(DFind(s, 21)->loyalty == 6);
    CHECK(DFind(s, kOpp + 1) == nullptr);
    CHECK(s.players[0].life == 23);
}

TEST_CASE("Bolas +1: draw, then each opponent exiles a hand card -- or a permanent when its hand is empty")
{
    const int plus = DAbility(DDef(kBolas), "draw_then_opponents_exile_hand_or_permanent");
    REQUIRE(plus == 0);
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    s.players[0].library.push_back(DCard("Island", 5));
    s.players[1].hand.push_back(DCard("Forest", kOpp + 50));
    DPut(s, "Forest", kOpp + 51, 1);
    ApplyLoyaltyAbility(s, 0, 20, plus);
    CHECK(DFind(s, 20)->loyalty == 5);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[1].hand.empty());
    CHECK(DFind(s, kOpp + 51) != nullptr);   // the hand card went, not the land
    CHECK(OwnedExileCount(s, 1) == 1);
    // Empty hand: a permanent it controls.
    GameState t = DBase();
    DPutWalker(t, kBolas, 20, 4);
    t.players[0].library.push_back(DCard("Island", 5));
    DPut(t, "Forest", kOpp + 51, 1);
    ApplyLoyaltyAbility(t, 0, 20, plus);
    CHECK(DFind(t, kOpp + 51) == nullptr);
    CHECK(t.players[0].hand.size() == 1);
}

TEST_CASE("Bolas -3 at opponent creatures / planeswalkers (identity-folded); own targets human play only")
{
    const int minus3 = DAbility(DDef(kBolas), "destroy_target_creature_or_planeswalker");
    REQUIRE(minus3 == 1);
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 4);
    DPutBody(s, 30, 0, 2, 2);                     // ours: never targeted autonomously
    DPutBody(s, kOpp + 1, 1, 1, 1);
    DPutBody(s, kOpp + 2, 1, 1, 1);               // one class with kOpp+1
    DPutBody(s, kOpp + 3, 1, 4, 4);
    DPut(s, "Forest", kOpp + 4, 1);               // a land: never
    const std::vector<Action> acts = DWith(DWalkerActions(s, 20), minus3);
    CHECK(acts.size() == 2);
    for (const Action& a : acts) { CHECK(a.enchant_target != 30); CHECK(a.enchant_target != kOpp + 4); }
    ApplyLoyaltyAbility(s, 0, 20, minus3, kOpp + 3);
    CHECK(DFind(s, kOpp + 3) == nullptr);
    CHECK(DFind(s, kOpp + 1) != nullptr);
    CHECK(DFind(s, 30) != nullptr);
    CHECK(DFind(s, 20)->loyalty == 1);
    GameState t = DBase();
    DPutWalker(t, kBolas, 20, 4);
    DPutBody(t, 30, 0, 2, 2);
    CHECK(DWith(DWalkerActions(t, 20), minus3).empty());
}

TEST_CASE("Bolas -8: an opponent without a legendary creature or planeswalker loses (won_by_effect)")
{
    const int minus8 = DAbility(DDef(kBolas), "opponents_without_legend_creature_or_walker_lose");
    REQUIRE(minus8 == 2);
    GameState s = DBase();
    DPutWalker(s, kBolas, 20, 8);
    DPutBody(s, kOpp + 1, 1, 1, 1);
    CHECK(DWith(DWalkerActions(s, 20), minus8).size() == 1);
    ApplyLoyaltyAbility(s, 0, 20, minus8);
    CHECK(s.won_by_effect);
    CHECK(OpponentHasLost(s));
    CHECK(DFind(s, 20) == nullptr);   // loyalty 0: Bolas goes to the graveyard
    // An opponent controlling a legendary creature does not lose.
    GameState t = DBase();
    DPutWalker(t, kBolas, 20, 8);
    DPutBody(t, kOpp + 1, 1, 1, 1, /*legendary=*/true);
    ApplyLoyaltyAbility(t, 0, 20, minus8);
    CHECK_FALSE(t.won_by_effect);
    // 2HG (CR 810.8a): each head is checked, and one head losing loses the team. Head 1 holds a legendary
    // creature, head 2 holds none -> the team loses; a legend on each head -> nobody does.
    GameState h = DBase();
    h.opponent2_slot = 0;
    DPutWalker(h, kBolas, 20, 8);
    DPutBody(h, kOpp + 1, 1, 1, 1, /*legendary=*/true);
    DPutBody(h, opponentdeck::kNumberBase2 + 1, 1, 1, 1);
    ApplyLoyaltyAbility(h, 0, 20, minus8);
    CHECK(h.won_by_effect);
    GameState h2 = DBase();
    h2.opponent2_slot = 0;
    DPutWalker(h2, kBolas, 20, 8);
    DPutBody(h2, kOpp + 1, 1, 1, 1, /*legendary=*/true);
    DPutBody(h2, opponentdeck::kNumberBase2 + 1, 1, 1, 1, /*legendary=*/true);
    ApplyLoyaltyAbility(h2, 0, 20, minus8);
    CHECK_FALSE(h2.won_by_effect);
    // Seven loyalty cannot pay it.
    GameState u = DBase();
    DPutWalker(u, kBolas, 20, 7);
    CHECK(DWith(DWalkerActions(u, 20), minus8).empty());
}

TEST_CASE("Doubling Season: Bolas enters at 8 and the cast + -8 variant wins the turn he lands")
{
    const int minus8 = DAbility(DDef(kBolas), "opponents_without_legend_creature_or_walker_lose");
    GameState s = DBase();
    s.m_provider = &DProv();
    DPut(s, "Doubling Season", 30);
    DPut(s, "Island", 31);
    DPut(s, "Swamp", 32);
    DPut(s, "Swamp", 33);
    DPut(s, "Swamp", 34);
    DPut(s, "Mountain", 35);
    s.players[0].hand.push_back(DCard(kBolas, 40));
    CHECK(EntryLoyalty(s, 0, DDef(kBolas)) == 8);
    const Action* win = nullptr;
    std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name == kBolas && a.loyalty_ability == minus8) { win = &a; }
    }
    REQUIRE(win != nullptr);
    TurnSolver::Plan plan;
    plan.actions.push_back(*win);
    GameState r = s;
    TurnSolver::ApplyPlan(r, plan, true);
    CHECK(r.won_by_effect);
    CHECK(OpponentHasLost(r));
}

TEST_CASE("Bolas cast variants borrow from walkers already on the battlefield")
{
    const CardDefinition& karn = DDef("Karn Liberated");
    const int plus4 = EncodeBorrowedLoyalty("Karn Liberated", DAbility(karn, "target_player_exiles_hand_card"));
    GameState s = DBase();
    s.m_provider = &DProv();
    DPutWalker(s, "Karn Liberated", 21, 6);
    DPut(s, "Island", 31);
    DPut(s, "Swamp", 32);
    DPut(s, "Swamp", 33);
    DPut(s, "Swamp", 34);
    DPut(s, "Mountain", 35);
    s.players[0].hand.push_back(DCard(kBolas, 40));
    s.players[1].hand.push_back(DCard("Forest", kOpp + 50));
    bool found = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name == kBolas && a.loyalty_ability == plus4
            && a.player_target == 1) { found = true; }
    }
    CHECK(found);
}

TEST_CASE("Planeswalkers batch D: routing and the free-turn trait audit")
{
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(std::string(DetectDecisionProvider(d).Name()) == "Planeswalkers");
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(d));
    Decklist only;
    for (int i = 0; i < 4; ++i) { only.mainboard.push_back(DCard(kBolas, 1 + i)); }
    CHECK(GoldFishRunner::DeckMayLockOpponent(only));
    CHECK(std::string(DetectDecisionProvider(only).Name()) == "Planeswalkers");
}
