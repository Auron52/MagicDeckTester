// Unit tests for the Planeswalkers deck, batch E (2026-12-26): the USER's rulings 12-17 and the list correction.
//   * The list runs Nicol Bolas, Planeswalker (ruling 17), re-reviewed for today's engine: +3 searched at opponent
//     noncreature permanents, -2 searched at every opponent creature (no value gate), -9 = 7 damage + discard seven +
//     sacrifice seven with the passive opponent's choices; the Doubling Season cast + -9 variant.
//   * Liliana of the Veil -6: the opponent keeps a MIXED pile (a land and a creature), else more lands (ruling 13); no
//     self option (ruling 14).
//   * freeturn::LockReachableThisTurn (rulings 15 / 16) and the provider's lock-close gate on Chandra -X / Sorin -X /
//     Vraska -3 at opponent permanents and Jace +2 at the opponent.
//   * The free-turn trait audit for Bolas, Planeswalker.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/FreeTurns.h"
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
constexpr const char* kBolasPw = "Nicol Bolas, Planeswalker";
const CardDefinition& EDef(const char* name)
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
Card ECard(const char* name, int number)
{
    Card c = EDef(name).card;
    c.m_number = number;
    return c;
}
int EPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = ECard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int EPutWalker(GameState& s, const char* name, int number, int loyalty)
{
    const int i = EPut(s, name, number);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    s.battlefield[static_cast<std::size_t>(i)].counters.Add(Counter{Counter::Type::Loyalty, loyalty});
    return i;
}
int EPutBody(GameState& s, int number, int controller, int power, int toughness)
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
GameState EBase()
{
    EDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 1226;
    return s;
}
// The free-turn rule armed with a real opponent (what a Planeswalkers game stamps).
GameState EArmed()
{
    GameState s = EBase();
    s.deck_has_free_turn   = true;
    s.opponent_plays_lands = true;
    return s;
}
const Permanent* EFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int EAbility(const CardDefinition& d, const char* effect)
{
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { return i; } }
    return -1;
}
std::vector<Action> EActs(const GameState& s, int walker_number, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.sac_source_id == walker_number && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}
const PlaneswalkersProvider& EProv()
{
    static const PlaneswalkersProvider prov;
    return prov;
}
int OppLands(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsLand()) { ++n; } }
    return n;
}
int OppCreatures(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ++n; } }
    return n;
}
constexpr int kOpp = opponentdeck::kNumberBase;   // the opponent's card band
}  // namespace

TEST_CASE("Planeswalkers batch E: the list runs Nicol Bolas, Planeswalker; his card data")
{
    const Decklist d = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    int pw = 0, dg = 0, total = 0;
    for (const Card& c : d.mainboard)
    {
        ++total;
        if (c.m_name == kBolasPw) { ++pw; }
        if (c.m_name == "Nicol Bolas, Dragon-God") { ++dg; }
    }
    CHECK(total == 60);
    CHECK(pw == 1);
    CHECK(dg == 0);
    EDef("Nicol Bolas, Dragon-God");   // still a card (a later screen)
    const CardDefinition& b = EDef(kBolasPw);
    CHECK(b.card.m_mana_cost.ManaValue() == 8);
    CHECK(b.params.loyalty_start == 5);
    REQUIRE(b.params.loyalty_abilities.size() == 3);
    CHECK(b.params.loyalty_abilities[0].effect == "destroy_target_noncreature_permanent");
    CHECK(b.params.loyalty_abilities[1].effect == "gain_control_target_creature");
    CHECK(b.params.loyalty_abilities[2].effect == "damage_target_player_discard_sacrifice");
    CHECK(b.params.loyalty_abilities[2].amount == 7);
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[0]) == "+3: destroy target noncreature permanent");
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[1]) == "-2: gain control of target creature");
    CHECK(LoyaltyAbilityText(b.params.loyalty_abilities[2]).find("discards 7 cards") != std::string::npos);
}

TEST_CASE("Bolas, Planeswalker +3: searched at opponent noncreature permanents (identity-folded); a stale pin fizzles")
{
    const int plus3 = EAbility(EDef(kBolasPw), "destroy_target_noncreature_permanent");
    GameState s = EBase();
    EPutWalker(s, kBolasPw, 20, 5);
    EPut(s, "Forest", 21);                 // ours: never an autonomous target
    EPut(s, "Forest", kOpp + 1, 1);
    EPut(s, "Forest", kOpp + 2, 1);        // the same class as kOpp + 1
    EPut(s, "Island", kOpp + 3, 1);
    EPutBody(s, kOpp + 4, 1, 0, 1);        // a creature: not a target
    const std::vector<Action> acts = EActs(s, 20, plus3);
    REQUIRE(acts.size() == 2);
    for (const Action& a : acts) { CHECK(a.enchant_target >= kOpp); CHECK(a.enchant_target != kOpp + 4); }
    ApplyLoyaltyAbility(s, 0, 20, plus3, kOpp + 3);
    CHECK(EFind(s, kOpp + 3) == nullptr);
    CHECK(EFind(s, 20)->loyalty == 8);
    CHECK(EFind(s, 21) != nullptr);
    // A stale pin destroys nothing (CR 608.2b) -- never re-aimed at another permanent.
    GameState t = EBase();
    EPutWalker(t, kBolasPw, 20, 5);
    EPut(t, "Forest", 21);
    EPut(t, "Forest", kOpp + 1, 1);
    ApplyLoyaltyAbility(t, 0, 20, plus3, kOpp + 99);
    CHECK(EFind(t, kOpp + 1) != nullptr);
    CHECK(EFind(t, 21) != nullptr);
    // With no opponent noncreature permanent the +3 is not offered autonomously (own targets: human play only).
    GameState u = EBase();
    EPutWalker(u, kBolasPw, 20, 5);
    EPut(u, "Forest", 21);
    EPutBody(u, kOpp + 1, 1, 0, 1);
    CHECK(EActs(u, 20, plus3).empty());
}

TEST_CASE("Bolas, Planeswalker -2: every opponent creature class, a 0/1 spawn included; the stolen body is summoning sick")
{
    const int minus2 = EAbility(EDef(kBolasPw), "gain_control_target_creature");
    GameState s = EBase();
    EPutWalker(s, kBolasPw, 20, 5);
    EPutBody(s, kOpp + 1, 1, 0, 1);
    EPutBody(s, kOpp + 2, 1, 6, 6);
    EPutBody(s, 30, 0, 2, 2);              // ours: never a target
    const std::vector<Action> acts = EActs(s, 20, minus2);
    REQUIRE(acts.size() == 2);
    bool zero_power = false;
    for (const Action& a : acts) { if (a.enchant_target == kOpp + 1) { zero_power = true; } CHECK(a.enchant_target != 30); }
    CHECK(zero_power);
    ApplyLoyaltyAbility(s, 0, 20, minus2, kOpp + 1);
    const Permanent* got = EFind(s, kOpp + 1);
    REQUIRE(got != nullptr);
    CHECK(got->controller_index == 0);
    CHECK(got->gained_control_this_turn);
    CHECK(EFind(s, 20)->loyalty == 3);
    CHECK(OppCreatures(s) == 1);
}

TEST_CASE("Bolas, Planeswalker -9: 7 damage, the opponent discards seven, sacrifices seven keeping a land AND a creature")
{
    const int minus9 = EAbility(EDef(kBolasPw), "damage_target_player_discard_sacrifice");
    GameState s = EBase();
    EPutWalker(s, kBolasPw, 20, 9);
    for (int i = 0; i < 5; ++i) { s.players[1].hand.push_back(ECard(i % 2 ? "Forest" : "Lightning Bolt", kOpp + 50 + i)); }
    for (int i = 0; i < 6; ++i) { EPut(s, "Forest", kOpp + 1 + i, 1); }
    EPutBody(s, kOpp + 10, 1, 0, 1);
    EPutBody(s, kOpp + 11, 1, 0, 1);
    EPutBody(s, kOpp + 12, 1, 0, 1);
    ApplyLoyaltyAbility(s, 0, 20, minus9, 0);
    CHECK(s.players[1].life == 13);
    CHECK(s.players[1].hand.empty());
    // Nine permanents, seven sacrificed: it keeps the mix -- one land and one creature (USER ruling 13).
    CHECK(OppLands(s) == 1);
    CHECK(OppCreatures(s) == 1);
    // Loyalty 0: state-based actions put him in the graveyard (CR 704.5i) if they ran; never a negative count.
    const Permanent* bolas_after = EFind(s, 20);
    CHECK((bolas_after == nullptr || bolas_after->loyalty == 0));

    // Eight permanents: it keeps ONE -- no mix is possible, so a land ("keep more lands").
    GameState t = EBase();
    EPutWalker(t, kBolasPw, 20, 10);
    for (int i = 0; i < 6; ++i) { EPut(t, "Forest", kOpp + 1 + i, 1); }
    EPutBody(t, kOpp + 10, 1, 0, 1);
    EPutBody(t, kOpp + 11, 1, 0, 1);
    ApplyLoyaltyAbility(t, 0, 20, minus9, 0);
    CHECK(OppLands(t) == 1);
    CHECK(OppCreatures(t) == 0);

    // A hand of nine: seven go, each by the opponent's cleanup rule; two stay.
    GameState u = EBase();
    EPutWalker(u, kBolasPw, 20, 9);
    for (int i = 0; i < 9; ++i) { u.players[1].hand.push_back(ECard(i < 4 ? "Forest" : "Lightning Bolt", kOpp + 50 + i)); }
    ApplyLoyaltyAbility(u, 0, 20, minus9, 0);
    CHECK(u.players[1].hand.size() == 2);
}

TEST_CASE("Doubling Season: Bolas, Planeswalker enters at 10 and the cast + -9 variant resolves the turn he lands")
{
    const int minus9 = EAbility(EDef(kBolasPw), "damage_target_player_discard_sacrifice");
    GameState s = EBase();
    s.m_provider = &EProv();
    EPut(s, "Doubling Season", 30);
    EPut(s, "Island", 31);
    EPut(s, "Swamp", 32);
    EPut(s, "Swamp", 33);
    EPut(s, "Mountain", 34);
    for (int i = 0; i < 4; ++i) { EPut(s, "Forest", 35 + i); }
    s.players[0].hand.push_back(ECard(kBolasPw, 40));
    s.players[1].hand.push_back(ECard("Lightning Bolt", kOpp + 50));
    EPut(s, "Forest", kOpp + 1, 1);
    CHECK(EntryLoyalty(s, 0, EDef(kBolasPw)) == 10);
    const Action* ult = nullptr;
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name == kBolasPw && a.loyalty_ability == minus9) { ult = &a; }
    }
    REQUIRE(ult != nullptr);
    TurnSolver::Plan plan;
    plan.actions.push_back(*ult);
    GameState r = s;
    TurnSolver::ApplyPlan(r, plan, true);
    CHECK(r.players[1].life == 13);
    CHECK(r.players[1].hand.empty());
    CHECK(OppLands(r) == 0);
    const Permanent* bolas = EFind(r, 40);
    REQUIRE(bolas != nullptr);
    CHECK(bolas->loyalty == 1);
}

TEST_CASE("Liliana of the Veil -6: the opponent keeps a MIXED pile (ruling 13); no self option (ruling 14)")
{
    const CardDefinition& lili = EDef("Liliana of the Veil");
    const int piles = EAbility(lili, "separate_piles_target_player_sacrifices");
    // Pile A = 2 lands, pile B = 1 land + the creature: the old rule kept A (more lands); the mix rule keeps B.
    GameState s = EBase();
    EPutWalker(s, "Liliana of the Veil", 20, 6);
    EPut(s, "Forest", kOpp + 1, 1);
    EPut(s, "Forest", kOpp + 2, 1);
    EPut(s, "Forest", kOpp + 3, 1);
    EPutBody(s, kOpp + 4, 1, 0, 1);
    ApplyLoyaltyAbility(s, 0, 20, piles, 0, std::string(), false, /*count=*/2 * 64 + 0, 1);
    CHECK(OppLands(s) == 1);
    CHECK(OppCreatures(s) == 1);
    // No mixed pile (A = the lands, B = the creature): it keeps more lands.
    GameState t = EBase();
    EPutWalker(t, "Liliana of the Veil", 20, 6);
    EPut(t, "Forest", kOpp + 1, 1);
    EPutBody(t, kOpp + 4, 1, 0, 1);
    ApplyLoyaltyAbility(t, 0, 20, piles, 0, std::string(), false, /*count=*/1 * 64 + 0, 1);
    CHECK(OppLands(t) == 1);
    CHECK(OppCreatures(t) == 0);
    // The helper itself.
    CHECK(SeparatePilesOpponentKeepsA(1, 1, 1, 2, 0, 0));    // A mixed, B not: A
    CHECK_FALSE(SeparatePilesOpponentKeepsA(2, 0, 0, 1, 1, 1));
    CHECK(SeparatePilesOpponentKeepsA(2, 0, 0, 1, 1, 0));    // a land + a NONCREATURE nonland is not a mix: more lands
    CHECK(SeparatePilesOpponentKeepsA(1, 1, 1, 1, 0, 0));    // both rules agree
    // No self option is emitted, even with no provider routed (the engine's own option list; ruling 14).
    GameState u = EBase();
    EPutWalker(u, "Liliana of the Veil", 20, 6);
    EPut(u, "Forest", kOpp + 1, 1);
    for (const Action& a : EActs(u, 20, piles)) { CHECK(a.player_target == 1); }
    CHECK_FALSE(EActs(u, 20, piles).empty());
}

TEST_CASE("freeturn::LockReachableThisTurn: the bound proves 'not this turn' and fails closed")
{
    // (0) Not armed / no real opponent: no lock can be credited.
    GameState n = EBase();
    CHECK_FALSE(freeturn::LockReachableThisTurn(n));
    n.deck_has_free_turn = true;
    CHECK_FALSE(freeturn::LockReachableThisTurn(n));   // opponent_plays_lands false
    // Locked already (no land, no hand, no creature): TRUE.
    GameState a = EArmed();
    CHECK(freeturn::LockReachableThisTurn(a) == FreeTurnsOn());
    if (!FreeTurnsOn()) { return; }   // the rest needs the rule armed
    // (1) The certificate survives: the opponent holds two sure lands and two plain nonlands; we can strip no hand card.
    GameState b = EArmed();
    EPutWalker(b, "Chandra Nalaar", 20, 6);
    for (int i = 0; i < 3; ++i) { EPut(b, "Forest", kOpp + 1 + i, 1); }
    b.players[1].hand = { ECard("Forest", kOpp + 50), ECard("Island", kOpp + 51), ECard("Lightning Bolt", kOpp + 52),
                          ECard("Lightning Bolt", kOpp + 53) };
    CHECK_FALSE(freeturn::LockReachableThisTurn(b));
    // ... a Liliana in hand (one discard) still leaves one sure land and one nonland ... but only with mana for her.
    b.players[0].hand.push_back(ECard("Liliana of the Veil", 60));
    CHECK_FALSE(freeturn::LockReachableThisTurn(b));   // mana bound 0 + 2 < 3
    // (1) No sure land in hand and Ajani at 7 (every land): the land route is open; the creature condition decides.
    GameState c = EArmed();
    EPutWalker(c, "Ajani Vengeant", 20, 7);
    EPutWalker(c, "Chandra Nalaar", 21, 6);
    for (int i = 0; i < 3; ++i) { EPut(c, "Forest", kOpp + 1 + i, 1); }
    c.players[1].hand = { ECard("Lightning Bolt", kOpp + 52), ECard("Lightning Bolt", kOpp + 53) };
    EPutBody(c, kOpp + 10, 1, 0, 1);
    CHECK(freeturn::LockReachableThisTurn(c));          // creature capacity 2 (Ajani -2, Chandra -X) >= 1
    EPutBody(c, kOpp + 11, 1, 0, 1);
    EPutBody(c, kOpp + 12, 1, 0, 1);
    CHECK_FALSE(freeturn::LockReachableThisTurn(c));    // (2) capacity 2 < 3 creatures
    // Bolas, Planeswalker in the LIBRARY: castable only with mana for him; under a Season he -9s on arrival.
    GameState d = EArmed();
    EPut(d, "Doubling Season", 30);
    for (int i = 0; i < 6; ++i) { EPut(d, "Forest", 31 + i); }
    for (int i = 0; i < 3; ++i) { EPut(d, "Forest", kOpp + 1 + i, 1); }
    d.players[1].hand = { ECard("Forest", kOpp + 50), ECard("Island", kOpp + 51), ECard("Lightning Bolt", kOpp + 52),
                          ECard("Lightning Bolt", kOpp + 53) };
    d.players[0].library.push_back(ECard(kBolasPw, 70));
    CHECK(freeturn::LockReachableThisTurn(d));          // 6 lands + 2 = 8 mana: Bolas at 10, -9 strips 7 of everything
    for (Permanent& p : d.battlefield) { if (p.card.m_number == 36) { p.tapped = true; } }
    CHECK_FALSE(freeturn::LockReachableThisTurn(d));    // 7 mana: no Bolas this turn
    // Fail closed: an unclassified nonland card in our hand.
    GameState e = EArmed();
    e.players[0].hand.push_back(ECard("Lightning Bolt", 60));
    CHECK(freeturn::LockReachableThisTurn(e));
    GameState f = b;
    f.players[0].hand.push_back(ECard("Lightning Bolt", 61));
    CHECK(freeturn::LockReachableThisTurn(f));
    // Fail closed: an extra turn this turn (Ral Zarek at 7) or queued.
    GameState g = b;
    EPutWalker(g, "Ral Zarek", 22, 7);
    CHECK(freeturn::LockReachableThisTurn(g));
    GameState h = b;
    h.pending_extra_turns = 1;
    CHECK(freeturn::LockReachableThisTurn(h));
}

TEST_CASE("The lock-close gate: Chandra -X / Sorin -X / Vraska -3 at opponent permanents and Jace +2 at the opponent")
{
    if (!FreeTurnsOn()) { return; }
    const int chx = EAbility(EDef("Chandra Nalaar"), "damage_x_target_creature");
    const int vr3 = EAbility(EDef("Vraska the Unseen"), "destroy_target_nonland_permanent");
    // Not close: the opponent holds a sure land and a plain nonland twice over and we strip no hand card.
    GameState s = EArmed();
    s.m_provider = &EProv();
    EPutWalker(s, "Chandra Nalaar", 20, 6);
    EPutWalker(s, "Vraska the Unseen", 21, 5);
    for (int i = 0; i < 3; ++i) { EPut(s, "Forest", kOpp + 1 + i, 1); }
    s.players[1].hand = { ECard("Forest", kOpp + 50), ECard("Island", kOpp + 51), ECard("Lightning Bolt", kOpp + 52),
                          ECard("Lightning Bolt", kOpp + 53) };
    EPutBody(s, kOpp + 10, 1, 1, 1);
    REQUIRE_FALSE(freeturn::LockReachableThisTurn(s));
    CHECK(EActs(s, 20, chx).empty());
    CHECK(EActs(s, 21, vr3).empty());
    CHECK_FALSE(EProv().OffersLoyaltyTargetPlayer(s, EDef("Jace, the Mind Sculptor"), 0, 1));
    // Without the provider the engine offers them (the gate is a provider prune).
    GameState raw = s;
    raw.m_provider = nullptr;
    CHECK_FALSE(EActs(raw, 20, chx).empty());
    CHECK_FALSE(EActs(raw, 21, vr3).empty());
    // Close: the opponent's hand holds no nonland (its land is on the battlefield) -- the hand route is open, and Chandra /
    // Vraska can clear the creature: every option is back.
    GameState t = s;
    t.players[1].hand = { ECard("Forest", kOpp + 50) };
    REQUIRE(freeturn::LockReachableThisTurn(t));
    CHECK_FALSE(EActs(t, 20, chx).empty());
    CHECK_FALSE(EActs(t, 21, vr3).empty());
    CHECK(EProv().OffersLoyaltyTargetPlayer(t, EDef("Jace, the Mind Sculptor"), 0, 1));
}

TEST_CASE("Planeswalkers batch E: the free-turn trait audit for Nicol Bolas, Planeswalker")
{
    const Decklist pw = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Planeswalkers/Planeswalkers.cod"));
    CHECK(GoldFishRunner::DeckMayLockOpponent(pw));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(pw));
    CHECK(std::string(DetectDecisionProvider(pw).Name()) == "Planeswalkers");
    // Bolas alone: +3 (a land) and -9 (hand + permanents) put him IN the trait, and -9 takes the hand certificate away.
    Decklist only;
    for (int i = 0; i < 4; ++i) { only.mainboard.push_back(ECard(kBolasPw, 1 + i)); }
    CHECK(GoldFishRunner::DeckMayLockOpponent(only));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(only));
    // Five Colour runs him: it carries the lock trait from batch E on (the +3 was an audit hole since 2026-11-17).
    const Decklist five = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Five Colour/Five Colour.cod"));
    CHECK(GoldFishRunner::DeckMayLockOpponent(five));
}
