// P24 (control decks batch 5, docs/design/control-decks-integration-plan-batch5.md section 2b): THE ONE "can't be
// countered" PREDICATE (E42) + Veil of Summer + the counter-with-extras rule (C3).
//   * E42: every counter-legality read goes through SpellUncounterableNow (core/Uncounterable.h) or its Action form
//     RemandXResolves (ai/TurnSolver.h); no raw `cant_be_countered` member read is left anywhere else in src/;
//   * byte-identity guard: with no turn lock the predicate is exactly the printed param, for every card in cards.json.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/Uncounterable.h"
#include "mtg_test_seam.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& P24Def(const std::string& name)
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
}  // namespace

// E42 FAIL-WITHOUT: before the refactor ~30 raw reads sat in OpponentResponses / AIEngine / TurnSolver /
// DuelDefenderModel / DecisionProviders / ControlInject / main.cpp. A raw read added later is a counter that ignores
// Veil's lock (a silent duel mis-model), so this guard keeps the set closed: the only member reads allowed are the
// param's declaration and parse (CardDatabase), the predicate itself (Uncounterable.h) and its Action form
// (TurnSolver.h RemandXResolves).
TEST_CASE("P24 E42: no raw cant_be_countered read outside the one predicate")
{
    const std::filesystem::path src = ResolveHeuristicDefaultsPath("src");
    REQUIRE(std::filesystem::is_directory(src));
    const std::set<std::string> allowed = {
        "cards/CardDatabase.h", "cards/CardDatabase.cpp", "core/Uncounterable.h", "ai/TurnSolver.h",
    };
    const std::regex member_read(R"([.>]\s*cant_be_countered\b)");
    std::vector<std::string> hits;
    for (const auto& ent : std::filesystem::recursive_directory_iterator(src))
    {
        if (!ent.is_regular_file()) { continue; }
        const std::string ext = ent.path().extension().string();
        if (ext != ".h" && ext != ".cpp") { continue; }
        const std::string rel = std::filesystem::relative(ent.path(), src).generic_string();
        if (allowed.count(rel) != 0) { continue; }
        std::ifstream f(ent.path());
        std::string line;
        int ln = 0;
        while (std::getline(f, line))
        {
            ++ln;
            const std::size_t c = line.find("//");
            const std::string code = c == std::string::npos ? line : line.substr(0, c);
            if (std::regex_search(code, member_read)) { hits.push_back(rel + ":" + std::to_string(ln)); }
        }
    }
    std::string all;
    for (const std::string& h : hits) { all += h + " "; }
    CHECK_MESSAGE(hits.empty(), "raw cant_be_countered reads: ", all);
}

// BYTE-IDENTITY GUARD for every existing deck: with no turn lock (every state of every deck without a Veil-shaped
// card), the predicate is the printed param, for both players, for every card in the database.
TEST_CASE("P24 E42: with no lock the predicate is the printed param for every card")
{
    (void)P24Def("Niv-Mizzet, Parun");   // loads the DB
    GameState s;
    int uncounterable = 0;
    for (const std::string& n : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        if (d == nullptr) { continue; }
        CHECK(SpellUncounterableNow(s, *d, 0) == d->params.cant_be_countered);
        CHECK(SpellUncounterableNow(s, *d, 1) == d->params.cant_be_countered);
        if (d->params.cant_be_countered) { ++uncounterable; }
    }
    CHECK(uncounterable >= 6);   // Niv-Mizzet, Emrakul, Koma, Hullbreaker Horror, Cragplate Baloth, Abrupt Decay
}

// The Action form agrees with the state form at emission for a printed-uncounterable X, and its by-name fallback
// (an Action whose def pointer was not carried) gives the same answer as the raw read it replaced.
TEST_CASE("P24 E42: RemandXResolves is the printed param, with the by-name fallback")
{
    const CardDefinition& niv = P24Def("Niv-Mizzet, Parun");
    const CardDefinition& bolt = P24Def("Lightning Bolt");
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.remand_by = InternedName("Remand");
    a.def = &niv;
    a.card_name = niv.card.m_name;
    CHECK(RemandXResolves(a));
    a.def = nullptr;   // the fallback
    CHECK(RemandXResolves(a));
    a.def = &bolt;
    a.card_name = bolt.card.m_name;
    CHECK_FALSE(RemandXResolves(a));
}
