// MTG_PAY_SUM_PRETEST (TurnSolver.cpp PaySumProvablyShort): the whole subset's bill paid once with every land Aura of the
// subset already attached. It must never prove short a subset the payment walk pays, and must leave anything outside its
// audited cards (CardDefinition::pay_sum_audited) to the walk. docs/design/triple-triad-cost-20261231.md.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& DefPsp(const char* name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
struct BoardPsp
{
    GameState s;
    std::vector<Action> acts;
    BoardPsp()
    {
        s.active_player_index = 0;
        s.turn_number = 4;
        s.players[0].life = s.players[1].life = 20;
    }
    void Perm(const char* name, int number)
    {
        Permanent p;
        p.card = DefPsp(name).card;
        p.card.m_number = number;
        p.controller_index = p.owner_index = 0;
        s.battlefield.push_back(p);
    }
    Action& Cast(const char* name, int host = 0, int x = 0)
    {
        const CardDefinition& d = DefPsp(name);
        Card c = d.card;
        c.m_number = 100 + static_cast<int>(acts.size());
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = d.card.m_name;
        a.def = &d;
        a.cost = d.card.m_mana_cost;
        a.hand_index = static_cast<int>(s.players[0].hand.size());
        a.enchant_target = host;
        a.chosen_x = x;
        s.players[0].hand.push_back(c);
        acts.push_back(a);
        return acts.back();
    }
    // (proved short, the walk pays) for the whole candidate list
    std::pair<bool, bool> Ask()
    {
        std::vector<int> sel;
        for (std::size_t i = 0; i < acts.size(); ++i) { sel.push_back(static_cast<int>(i)); }
        bool pays = false;
        const int v = TurnSolver::PaySumShortForTest(s, acts, sel, &pays);
        return { v == 1, pays };
    }
};
}   // namespace

TEST_CASE("Pay-sum pretest: the audit admits the Triple Triad list and refuses mana effects it does not model")
{
    for (const char* n : { "Triple Triad", "Wild Growth", "Utopia Sprawl", "Overgrowth", "Arbor Elf", "Voyaging Satyr",
                           "Enlightened Tutor", "Emrakul, the Aeons Torn", "One with the Multiverse", "Stomping Ground" })
    { CHECK_MESSAGE(DefPsp(n).pay_sum_audited, n); }
    for (const char* n : { "Sol Ring", "Seething Song", "Concordant Crossroads", "Peregrine Drake", "Vernal Bloom" })
    { CHECK_MESSAGE(!DefPsp(n).pay_sum_audited, n); }
}

TEST_CASE("Pay-sum pretest: a colour no source makes is proved short, and the walk agrees")
{
    BoardPsp b;
    for (int i = 0; i < 6; ++i) { b.Perm("Forest", i + 1); }
    b.Cast("Triple Triad");
    const auto [is_short, pays] = b.Ask();
    CHECK(is_short);
    CHECK_FALSE(pays);
}

TEST_CASE("Pay-sum pretest: a line paid through its own land Auras is never proved short")
{
    BoardPsp b;
    for (int i = 0; i < 3; ++i) { b.Perm("Forest", i + 1); }
    b.Cast("Utopia Sprawl", 2, 1);        // {G}; then the enchanted Forest makes {G}{W}
    b.Cast("Enlightened Tutor");          // {W}
    b.Cast("Wild Growth", 3);             // {G}
    const auto [is_short, pays] = b.Ask();
    CHECK(pays);
    CHECK_FALSE(is_short);
}

TEST_CASE("Pay-sum pretest: a free cast adds nothing to the bill")
{
    BoardPsp b;
    b.Perm("Forest", 1);
    b.Cast("Emrakul, the Aeons Torn").free_cast = true;
    b.Cast("Wild Growth", 1);
    CHECK_FALSE(b.Ask().first);
}

TEST_CASE("Pay-sum pretest: a member or a permanent outside the audit goes to the walk")
{
    BoardPsp member;
    member.Perm("Forest", 1);
    member.Cast("Sol Ring");
    member.Cast("Triple Triad");
    CHECK_FALSE(member.Ask().first);

    BoardPsp board;
    board.Perm("Forest", 1);
    board.Perm("Vernal Bloom", 2);
    board.Cast("Triple Triad");
    CHECK_FALSE(board.Ask().first);
}
