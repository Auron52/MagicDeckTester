// CARDS4 (control decks: the last four unimplemented cards). Dig Through Time (delve -- the shared P5 route -- and the
// multi-card cast look-take, CardParams::cast_dig_take), Embereth Shieldbreaker // Battle Display (the decklist alias),
// and Jaya, Fiery Negotiator (+1 Monk with prowess, -1 exile-two-play-one, -2 the attack-trigger mark, -8 the emblem).
#include <doctest/doctest.h>
#include "mtg_test_seam.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& C4Def(const std::string& name)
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
const GenericProvider& C4Gen()
{
    static const GenericProvider p;
    return p;
}
Card C4Card(const std::string& name, int number)
{
    Card c = C4Def(name).card;
    c.m_number = number;
    return c;
}
GameState C4Board()
{
    GameState s;
    s.m_provider          = &C4Gen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}
void C4Lib(GameState& s, const std::vector<std::string>& names, int base = 900)
{
    for (std::size_t k = 0; k < names.size(); ++k)
    { s.players[0].library.push_back(C4Card(names[k], base + static_cast<int>(k))); }
}
int C4Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = C4Def(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int C4Jaya(GameState& s, int number, int loyalty)
{
    const int i = C4Put(s, "Jaya, Fiery Negotiator", number, 0);
    s.battlefield[static_cast<std::size_t>(i)].loyalty = loyalty;
    return i;
}
const Permanent* C4Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
StackEntry C4Spell(const std::string& name, int number)
{
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = C4Card(name, number);
    e.controller_index = 0;
    return e;
}
std::set<int> C4HandNums(const GameState& s)
{
    std::set<int> out;
    for (const Card& c : s.players[0].hand) { out.insert(c.m_number); }
    return out;
}
const std::vector<std::string> kSeven = { "Island", "Mountain", "Forest", "Lightning Bolt", "Counterspell", "Brainstorm",
                                          "Pyroclasm" };
}   // namespace

// ================================================================================================================
// Card data
// ================================================================================================================

TEST_CASE("CARDS4 data: Dig Through Time delves and takes two of seven; Jaya's four abilities; the Embereth alias")
{
    const CardDefinition& dig = C4Def("Dig Through Time");
    CHECK(dig.params.delve);
    CHECK(dig.params.cast_dig_count == 7);
    CHECK(dig.params.cast_dig_take == 2);
    CHECK(dig.params.cast_dig_mandatory);
    CHECK(dig.card.IsInstant());
    CHECK(C4Def("Impulse").params.cast_dig_take == 1);   // every pre-CARDS4 cast dig keeps the single take

    const CardDefinition& jaya = C4Def("Jaya, Fiery Negotiator");
    REQUIRE(jaya.params.loyalty_abilities.size() == 4u);
    CHECK(jaya.params.loyalty_abilities[0].effect == "monk_token_11_prowess");
    CHECK(jaya.params.loyalty_abilities[0].delta == 1);
    CHECK(jaya.params.loyalty_abilities[1].effect == "impulse_exile_choose_one");
    CHECK(jaya.params.loyalty_abilities[1].delta == -1);
    CHECK(jaya.params.loyalty_abilities[2].effect == "attack_trigger_damage_target_creature");
    CHECK(jaya.params.loyalty_abilities[2].delta == -2);
    CHECK(jaya.params.loyalty_abilities[3].effect == "emblem_copy_red_instant_sorcery");
    CHECK(jaya.params.loyalty_abilities[3].delta == -8);

    CHECK(CardDatabase::Instance().CanonicalName("Embereth Shieldbreaker // Battle Display") == "Embereth Shieldbreaker");
    CHECK(CardDatabase::Instance().Lookup(
              CardDatabase::Instance().CanonicalName("Embereth Shieldbreaker // Battle Display")) != nullptr);
}

// ================================================================================================================
// Dig Through Time -- look at seven, put two into hand, the rest on the bottom
// ================================================================================================================

TEST_CASE("CARDS4 Dig: resolution takes two of the top seven (not draws), the other five go to the bottom in look order")
{
    GameState s = C4Board();
    C4Lib(s, kSeven);
    C4Lib(s, { "Island", "Island", "Island" }, 950);
    const int drawn0 = s.players[0].cards_drawn_this_turn;
    StackEntry e = C4Spell("Dig Through Time", 42);
    EffectHandler::Resolve(s, e, C4Def("Dig Through Time"));
    REQUIRE(s.players[0].hand.size() == 2u);
    CHECK(s.players[0].library.size() == 8u);
    CHECK(s.players[0].cards_drawn_this_turn == drawn0);
    // The three unlooked cards are now on top, the five looked-not-taken at the bottom in their look order.
    CHECK(s.players[0].library[0].m_number == 950);
    CHECK(s.players[0].library[2].m_number == 952);
    const std::set<int> took = C4HandNums(s);
    std::vector<int> expect_bottom;
    for (int k = 0; k < 7; ++k) { if (!took.count(900 + k)) { expect_bottom.push_back(900 + k); } }
    REQUIRE(expect_bottom.size() == 5u);
    for (std::size_t k = 0; k < 5; ++k) { CHECK(s.players[0].library[3 + k].m_number == expect_bottom[k]); }
}

TEST_CASE("CARDS4 Dig: candidates are every distinct pair; the pin picks a different pair; candidate 0 is the default")
{
    GameState s = C4Board();
    C4Lib(s, kSeven);
    std::vector<Card> examined(s.players[0].library.begin(), s.players[0].library.begin() + 7);
    const auto cands = LookTakeMultiCandidates(s, 0, examined, { "Card" }, 2);
    CHECK(cands.size() == 21u);   // 7 choose 2, all names distinct
    for (const auto& c : cands) { CHECK(c.size() == 2u); CHECK(c[0] != c[1]); }
    CHECK(LookTakeMultiCandidateCountNow(s, 0, 7, { "Card" }, 2) == 21u);

    // Unpinned = candidate 0; pin 1 = candidate 1, a different pair.
    GameState a = s, b = s;
    {
        const ScriptedEtbDig none(-1);
        REQUIRE(PerformLookTakeDigMulti(a, 0, 7, { "Card" }, 2, "Dig Through Time", false));
    }
    {
        const ScriptedEtbDig pin(1);
        REQUIRE(PerformLookTakeDigMulti(b, 0, 7, { "Card" }, 2, "Dig Through Time", false));
    }
    std::set<int> want0, want1;
    for (int i : cands[0]) { want0.insert(900 + i); }
    for (int i : cands[1]) { want1.insert(900 + i); }
    CHECK(C4HandNums(a) == want0);
    CHECK(C4HandNums(b) == want1);
    CHECK(C4HandNums(a) != C4HandNums(b));
}

TEST_CASE("CARDS4 Dig: same-name looks fold (4 Island + 3 Mountain = 3 picks); a short library takes what is there")
{
    GameState s = C4Board();
    C4Lib(s, { "Island", "Mountain", "Island", "Mountain", "Island", "Mountain", "Island" });
    CHECK(LookTakeMultiCandidateCountNow(s, 0, 7, { "Card" }, 2) == 3u);   // II, IM, MM

    GameState one = C4Board();
    C4Lib(one, { "Lightning Bolt" });
    CHECK(LookTakeMultiCandidateCountNow(one, 0, 7, { "Card" }, 2) == 1u);
    PerformLookTakeDigMulti(one, 0, 7, { "Card" }, 2, "Dig Through Time", false);
    CHECK(one.players[0].hand.size() == 1u);
    CHECK(one.players[0].library.empty());

    GameState none = C4Board();
    PerformLookTakeDigMulti(none, 0, 7, { "Card" }, 2, "Dig Through Time", false);
    CHECK(none.players[0].hand.empty());
}

TEST_CASE("CARDS4 Dig: delve reuses the shared route (the generic part shrinks by the exiled count)")
{
    const ManaCost base = C4Def("Dig Through Time").card.m_mana_cost;
    const ManaCost three = DelveReducedCost(base, 3);
    CHECK(three.generic == base.generic - 3);
    CHECK(three.blue == base.blue);   // the {U}{U} is never delved
    GameState s = C4Board();
    for (int k = 0; k < 6; ++k) { s.players[0].graveyard.push_back(C4Card("Island", 600 + k)); }
    CHECK(DelveMaxFor(base, DelveClasses(s, 0)) == 6);   // {6}{U}{U}: six generic, six cards to exile
}

// ================================================================================================================
// Jaya, Fiery Negotiator
// ================================================================================================================

TEST_CASE("CARDS4 Jaya +1: a 1/1 red Monk token with prowess; prowess pumps it on a noncreature spell")
{
    GameState s = C4Board();
    C4Jaya(s, 70, 4);
    const std::size_t bf0 = s.battlefield.size();
    ApplyLoyaltyAbility(s, 0, 70, 0);
    CHECK(C4Find(s, 70)->loyalty == 5);
    REQUIRE(s.battlefield.size() == bf0 + 1);
    Permanent& monk = s.battlefield.back();
    CHECK(monk.card.IsCreature());
    CHECK(monk.card.HasKeyword(Keyword::Prowess));
    CHECK(monk.card.HasColor(Color::Red));
    CHECK(monk.controller_index == 0);
    FireProwessFor(s, 0, C4Def("Lightning Bolt"));
    CHECK(s.battlefield.back().temp_power_bonus == 1);
    CHECK(s.battlefield.back().temp_tough_bonus == 1);
}

TEST_CASE("CARDS4 Jaya -1: exile two, the kept rank is staged playable this turn, the other stays exiled")
{
    std::set<int> kept;
    for (int rank = 0; rank < 2; ++rank)
    {
        GameState s = C4Board();
        C4Lib(s, { "Mountain", "Lightning Bolt", "Island" });
        C4Jaya(s, 70, 4);
        ApplyLoyaltyAbility(s, 0, 70, 1, 0, std::string(), /*cast_take=*/rank == 1);
        CHECK(C4Find(s, 70)->loyalty == 3);
        REQUIRE(s.players[0].hand.size() == 1u);
        const Card& k = s.players[0].hand[0];
        CHECK(k.m_is_staged);
        CHECK(k.m_staged_expiry == s.TurnSeq());
        kept.insert(k.m_number);
        CHECK(s.players[0].library.size() == 1u);
        CHECK(s.players[0].library[0].m_number == 902);
        REQUIRE(s.exile.size() == 1u);
        CHECK(s.exile[0].m_number != k.m_number);
        CHECK((s.exile[0].m_number == 900 || s.exile[0].m_number == 901));
    }
    CHECK(kept.size() == 2u);   // the two keep ranks are two different cards
}

TEST_CASE("CARDS4 Jaya -2: needs an opposing creature; marks it; each attack deals #attackers damage to it")
{
    // No opposing creature: not activatable (no loyalty paid).
    {
        GameState s = C4Board();
        C4Jaya(s, 70, 4);
        C4Put(s, "Llanowar Elves", 80, 0);   // own creature: not a legal target
        ApplyLoyaltyAbility(s, 0, 70, 2, /*elk_target=*/80);
        CHECK(C4Find(s, 70)->loyalty == 4);
        CHECK(s.jaya_attack_mark == 0);
    }
    GameState s = C4Board();
    C4Jaya(s, 70, 4);
    C4Put(s, "Wanderwine Prophets", 81, 1);
    ApplyLoyaltyAbility(s, 0, 70, 2, /*elk_target=*/81);
    CHECK(C4Find(s, 70)->loyalty == 2);
    CHECK(s.jaya_attack_mark == 81);
    // Two attackers: two damage to the 4/4; the attacker indices survive (repaired by card number).
    const int a1 = C4Put(s, "Llanowar Elves", 90, 0);
    const int a2 = C4Put(s, "Llanowar Elves", 91, 0);
    std::vector<int> atk{ a1, a2 };
    FireJayaAttackMark(s, 0, atk);
    REQUIRE(C4Find(s, 81) != nullptr);
    CHECK(C4Find(s, 81)->damage == 2);
    REQUIRE(atk.size() == 2u);
    CHECK(s.battlefield[static_cast<std::size_t>(atk[0])].card.m_number == 90);
    CHECK(s.battlefield[static_cast<std::size_t>(atk[1])].card.m_number == 91);
    // Second attack (another combat) this turn: two more, lethal.
    FireJayaAttackMark(s, 0, atk);
    CHECK(C4Find(s, 81) == nullptr);
    REQUIRE(atk.size() == 2u);
    CHECK(s.battlefield[static_cast<std::size_t>(atk[0])].card.m_number == 90);
    CHECK(s.battlefield[static_cast<std::size_t>(atk[1])].card.m_number == 91);
    // No attackers: nothing.
    GameState q = C4Board();
    C4Put(q, "Wanderwine Prophets", 81, 1);
    q.jaya_attack_mark = 81;
    std::vector<int> empty;
    FireJayaAttackMark(q, 0, empty);
    CHECK(C4Find(q, 81)->damage == 0);
}

TEST_CASE("CARDS4 Jaya -8: the emblem copies each red instant or sorcery twice per emblem; nothing else")
{
    GameState s = C4Board();
    C4Jaya(s, 70, 8);
    CHECK(JayaEmblemCopies(s, 0, C4Def("Lightning Bolt")) == 0);
    ApplyLoyaltyAbility(s, 0, 70, 3);
    CHECK(int(s.players[0].emblem_copy_red_is) == 1);   // a bit-field since int11
    CHECK(JayaEmblemCopies(s, 0, C4Def("Lightning Bolt")) == 2);
    CHECK(JayaEmblemCopies(s, 0, C4Def("Pyroclasm")) == 2);
    CHECK(JayaEmblemCopies(s, 0, C4Def("Counterspell")) == 0);   // blue
    CHECK(JayaEmblemCopies(s, 0, C4Def("Llanowar Elves")) == 0); // a creature spell
    CHECK(JayaEmblemCopies(s, 1, C4Def("Lightning Bolt")) == 0); // the opponent has no emblem
    s.players[0].emblem_copy_red_is = 2;
    CHECK(JayaEmblemCopies(s, 0, C4Def("Lightning Bolt")) == 4);
}

TEST_CASE("CARDS4 Jaya: the search enumerates both -1 keep ranks and one -2 per opposing creature")
{
    GameState s = C4Board();
    C4Lib(s, { "Mountain", "Lightning Bolt", "Island", "Island" });
    C4Jaya(s, 70, 4);
    C4Put(s, "Wanderwine Prophets", 81, 1);
    C4Put(s, "Llanowar Elves", 82, 1);
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true);
    int keep_variants = 0, marks = 0, plus = 0;
    std::set<int> mark_targets;
    for (const Action& a : acts)
    {
        if (a.kind != Action::Kind::ActivateLoyalty) { continue; }
        if (a.loyalty_ability == 0) { ++plus; }
        if (a.loyalty_ability == 1) { ++keep_variants; }
        if (a.loyalty_ability == 2) { ++marks; mark_targets.insert(a.enchant_target); }
    }
    CHECK(plus == 1);
    CHECK(keep_variants == 2);
    CHECK(marks == 2);
    CHECK(mark_targets == std::set<int>{ 81, 82 });
}
