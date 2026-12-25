// P24 (control decks batch 5, docs/design/control-decks-integration-plan-batch5.md section 2b): THE ONE "can't be
// countered" PREDICATE (E42) + Veil of Summer + the counter-with-extras rule (C3).
//   * E42: every counter-legality read goes through SpellUncounterableNow (core/Uncounterable.h) or its Action form
//     RemandXResolves (ai/TurnSolver.h); no raw `cant_be_countered` member read is left anywhere else in src/;
//   * byte-identity guard: with no turn lock the predicate is exactly the printed param, for every card in cards.json;
//   * C3: a counter with extras (Dismiss's draw) is offered against an uncounterable spell as a NON-counter (the spell
//     resolves, the draw happens); a counter with no extras is not (dominated by passing).
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/Uncounterable.h"
#include "duel/DuelChannel.h"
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

using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

GameState DuelFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card P24Card(const std::string& name, int number)
{
    Card c = P24Def(name).card;
    c.m_number = number;
    return c;
}

// A permanent of ours in our own state and its public projection in the active side's state (the Counterspells test
// file's helper).
void Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = P24Card(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

void PutOwn(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = P24Card(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

StackEntry SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = P24Card(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<Option> AnswersTo(const GameState& X, const std::string& name, int number)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &P24Def(name);
    f.spell_number = number;
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &X;
    cc.answering = &f;
    cc.payer_can_pay = [](int) { return false; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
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

// C3 FAIL-WITHOUT (the responder's side): before C3 the menu skipped every counter against a can't-be-countered spell,
// so Dismiss's draw was unreachable there. Now Dismiss is offered as a NON-counter (Counter::None: Abrupt Decay
// resolves) that draws on resolution; Counterspell (no extras) stays unoffered.
TEST_CASE("P24 C3: the responder offers a counter with a draw against an uncounterable spell, as a non-counter")
{
    GameState own = DuelFresh(), X = DuelFresh();
    for (int i = 0; i < 4; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(P24Card("Dismiss", 12));       // {2}{U}{U}: counter target spell, draw a card
    own.players[0].hand.push_back(P24Card("Counterspell", 13));  // {U}{U}: counter only
    own.players[0].library.push_back(P24Card("Island", 40));
    const StackEntry decay = SpellOf("Abrupt Decay", 50);        // "This spell can't be countered."
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &decay);
    const Option* d = Labelled(m, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK(d->counter == Option::Counter::None);                   // the spell is not countered
    CHECK(d->label.find("can't be countered") != std::string::npos);
    REQUIRE(static_cast<bool>(d->resolve_own));
    GameState after = own;
    const std::size_t hand_before = after.players[0].hand.size();
    d->resolve_own(after);
    CHECK(after.players[0].hand.size() == hand_before + 1);      // the draw happened
    CHECK(Labelled(m, "Counterspell") == nullptr);                // nothing to do: dominated by passing
    // Against a counterable spell the same Dismiss is a real counter (unchanged).
    const StackEntry bolt = SpellOf("Lightning Bolt", 51);
    const Option* d2 = Labelled(MenuAt(X, own, Window::AfterCast, &bolt), "Dismiss");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counter == Option::Counter::Graveyard);
}

// C3 (the active side's answer): our Dismiss answering the responder's uncounterable spell does not counter it (its
// resolve still runs: counters_answered false) and draws for us.
TEST_CASE("P24 C3: the active side's counter with a draw answers an uncounterable spell without countering it")
{
    GameState X = DuelFresh();
    for (int i = 0; i < 4; ++i) { PutOwn(X, "Island", 20 + i); }
    X.players[0].hand.push_back(P24Card("Dismiss", 12));
    X.players[0].hand.push_back(P24Card("Counterspell", 13));
    X.players[0].library.push_back(P24Card("Island", 40));
    const std::vector<Option> a = AnswersTo(X, "Abrupt Decay", 77);
    const Option* d = Labelled(a, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK_FALSE(d->counters_answered);
    CHECK(Labelled(a, "Counterspell") == nullptr);
    const Option* d2 = Labelled(AnswersTo(X, "Lightning Bolt", 78), "Dismiss");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counters_answered);
}
