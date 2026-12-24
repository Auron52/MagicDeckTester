// Control decks W1-4 (2026-12-24): enter-as-copy engine fixes and the type-filtered copy cards.
//   * E3: an UNPINNED enter-as-copy cast (copy_target 0) resolved to the highest-EffectivePower candidate -- a greedy
//     pick inside the search window. In the decision space the unpinned cast is replaced by SAME-LINE RANK variants
//     (CopyRankPin: the r-th distinct name, newest first); a NAMED source gone at resolution declines.
//   * E24: an enter-as-copy copied the source's layer-4 type-static grants (Card::m_ts_mask) -- a layer leak.
//   * Copy Artifact / Sculpting Steel: enter_as_copy_of_types (+ copy_adds_types), the Image machinery with a type filter.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& CDef(const std::string& name)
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
const GenericProvider& CGen()
{
    static const GenericProvider p;
    return p;
}
Card CCard(const std::string& name, int number)
{
    Card c = CDef(name).card;
    c.m_number = number;
    return c;
}
void CPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CCard(name, number);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
}
GameState CBoard()
{
    GameState s;
    s.m_provider          = &CGen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(CCard("Island", 900 + k)); }
    return s;
}
const Permanent* CFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
std::vector<Action> CastsOf(const std::vector<Action>& acts, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name == name) { out.push_back(a); } }
    return out;
}
void ResolveCopy(GameState& s, const std::string& card, int number, int pin)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CCard(card, number);
    e.controller_index = 0;
    e.enchant_target = pin;
    REQUIRE(EffectHandler::Resolve(s, e, CDef(card)));
}
}  // namespace

TEST_CASE("W1-4 E3: the rank pin copies the r-th distinct name, newest first; past the end declines")
{
    GameState s = CBoard();
    CPut(s, "Lord of Atlantis", 10);       // oldest
    CPut(s, "Silvergill Adept", 11);
    CPut(s, "Silvergill Adept", 12);       // same name as 11: one rank
    CPut(s, "Kumena's Speaker", 13);       // newest
    const CardDefinition& img = CDef("Phantasmal Image");
    auto num = [&](int pin) { const int bi = ChooseCopyEntrantIndex(s, 0, pin, img);
                              return bi < 0 ? -1 : s.battlefield[static_cast<std::size_t>(bi)].card.m_number; };
    CHECK(num(CopyRankPin(0)) == 13);
    CHECK(num(CopyRankPin(1)) == 12);      // the newest Adept represents the name
    CHECK(num(CopyRankPin(2)) == 10);
    CHECK(num(CopyRankPin(3)) == -1);      // past the candidates: decline (a duplicate of -1)
    CHECK(num(-1) == -1);
    CHECK(num(11) == 11);                  // a named pin is still honoured
    CHECK(CopyPinIsRank(CopyRankPin(0)));
    CHECK_FALSE(CopyPinIsRank(kTrickBestOwnTarget));
    CHECK_FALSE(CopyPinIsRank(-1));
}

TEST_CASE("W1-4 E3: a NAMED copy source that left declines instead of falling to the power heuristic")
{
    GameState s = CBoard();
    CPut(s, "Lord of Atlantis", 10);
    // Pinned to 77, which is not on the battlefield: before E3 this fell through to the highest-power candidate.
    CHECK(ChooseCopyEntrantIndex(s, 0, 77, CDef("Phantasmal Image")) == -1);
    // Unpinned (0) keeps the playout's heuristic (beyond the horizon only).
    CHECK(ChooseCopyEntrantIndex(s, 0, 0, CDef("Phantasmal Image")) == 0);
}

TEST_CASE("W1-4 E3: the decision space has no unpinned Image cast; it fans the same-line rank variants")
{
    GameState s = CBoard();
    CPut(s, "Island", 1); CPut(s, "Island", 2); CPut(s, "Island", 3);
    CPut(s, "Lord of Atlantis", 10);
    s.players[0].hand.push_back(CCard("Phantasmal Image", 20));
    s.players[0].hand.push_back(CCard("Silvergill Adept", 21));
    const std::vector<Action> casts = CastsOf(TurnSolver::CollectActionsForTest(s, true), "Phantasmal Image");
    REQUIRE_FALSE(casts.empty());
    int named = 0, decline = 0, ranks = 0, unpinned = 0;
    for (const Action& a : casts)
    {
        if (!a.remand_by.empty()) { continue; }
        if (a.enchant_target == 0) { ++unpinned; }
        else if (a.enchant_target == -1) { ++decline; }
        else if (CopyPinIsRank(a.enchant_target)) { ++ranks; }
        else if (a.enchant_target > 0) { ++named; }
    }
    CHECK(unpinned == 0);          // fails before E3: the ordinary cast stayed unpinned
    CHECK(named >= 1);             // the Lord
    CHECK(decline == 1);
    CHECK(ranks >= 2);             // the Adept cast first, and its own name budget
}

TEST_CASE("W1-4 E3: a same-line rank copy is ordered after the plan's other entrants")
{
    const CardDefinition& img = CDef("Phantasmal Image");
    const CardDefinition& adept = CDef("Silvergill Adept");
    std::vector<Action> acts(2);
    acts[0].kind = Action::Kind::CastFromHand; acts[0].card_name = img.card.m_name; acts[0].def = &img;
    acts[0].enchant_target = CopyRankPin(0);
    acts[1].kind = Action::Kind::CastFromHand; acts[1].card_name = adept.card.m_name; acts[1].def = &adept;
    std::vector<int> order{0, 1};
    ApplyAttachSpellDependencyOrder(acts, order);
    CHECK(order == std::vector<int>{1, 0});
    acts[0].enchant_target = 0;    // an unpinned (playout) cast keeps its place
    std::vector<int> order2{0, 1};
    ApplyAttachSpellDependencyOrder(acts, order2);
    CHECK(order2 == std::vector<int>{0, 1});
}

TEST_CASE("W1-4 E24: an enter-as-copy does not copy the source's layer-4 type-static grants")
{
    GameState s = CBoard();
    s.deck_has_type_statics = true;
    CPut(s, "Enchanted Evening", 30);
    CPut(s, "Lord of Atlantis", 10);
    RefreshTypeStatics(s);
    REQUIRE(CFind(s, 10)->card.IsEnchantment());                 // EE's layer-4 grant on the source
    REQUIRE(CFind(s, 10)->card.m_ts_mask != 0);
    Permanent copy;
    copy.controller_index = copy.owner_index = 0;
    ApplyEnterAsCopySwap(copy, *CFind(s, 10), CDef("Phantasmal Image"), 12, s.turn_number);
    CHECK(copy.card.m_name == "Lord of Atlantis");
    CHECK(copy.card.m_number == 12);
    CHECK(CardHasSubtype(copy.card, "Illusion"));
    CHECK(copy.card.m_ts_mask == 0);                              // fails before E24: the mask came along
    CHECK_FALSE(copy.card.IsEnchantment());                       // ...and with it a printed-looking Enchantment
    // On the battlefield, the next refresh grants it EE's type like any other permanent.
    s.battlefield.push_back(copy);
    RefreshTypeStatics(s);
    CHECK(CFind(s, 12)->card.IsEnchantment());
}

TEST_CASE("W1-4 copy plumbing: CopySourceEligible -- creature, type filter on the CURRENT card, this-turn entrant")
{
    GameState s = CBoard();
    CPut(s, "Sol Ring", 10, /*controller=*/1);     // an opposing artifact: either side
    CPut(s, "Lord of Atlantis", 11);
    CardParams art;
    art.enter_as_copy_of_types = {"Artifact"};
    CHECK(art.EntersAsCopy());
    CHECK(CopySourceEligible(s.battlefield[0], art));
    CHECK_FALSE(CopySourceEligible(s.battlefield[1], art));
    s.battlefield[1].card.AddType(CardType::Artifact);   // a granted type (Lattice / Coating) counts
    CHECK(CopySourceEligible(s.battlefield[1], art));
    CHECK(CopySourceEligible(s.battlefield[1], CDef("Phantasmal Image").params));
    CHECK_FALSE(CopySourceEligible(s.battlefield[0], CDef("Phantasmal Image").params));
    CardParams none;
    CHECK_FALSE(none.EntersAsCopy());
}
