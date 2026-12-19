#include <doctest/doctest.h>
#include "ai/TurnSolver.h"
#include "deck/DeckLoader.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "core/OrderedTutorPackages.h"
#include "core/OrderedTutorChoices.h"
#include "core/OrderedTutorFrontier.h"
#include "core/SpellEffects.h"
#include <set>

namespace
{
const CardDefinition& OrderedDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card OrderedCard(const std::string& name, int number)
{
    Card c = OrderedDef(name).card;
    c.m_number = number;
    return c;
}
GameState OrderedState()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.players[0].library.push_back(OrderedCard("Arbor Elf", 10));
    s.players[0].library.push_back(OrderedCard("Arbor Elf", 11));
    s.players[0].library.push_back(OrderedCard("Voyaging Satyr", 12));
    s.players[0].library.push_back(OrderedCard("Forest", 13));
    s.players[0].library.push_back(OrderedCard("Worldly Tutor", 14));
    return s;
}
struct OrderedChoosers
{
    SacTutorChooser* saved_set = g_play_sac_tutor_chooser;
    TopChooser* saved_order = g_play_top_chooser;
    ~OrderedChoosers()
    { g_play_sac_tutor_chooser = saved_set; g_play_top_chooser = saved_order; }
};
}

TEST_CASE("ordered tutor: every shorter selection and permutation respects physical multiplicity")
{
    const auto packages = orderedtutor::Enumerate({{"A", 2}, {"B", 1}}, 3);
    std::set<std::string> actual(packages.begin(), packages.end());
    CHECK(actual.size() == packages.size());
    // Empty; A,B; AA,AB,BA; AAB,ABA,BAA.
    CHECK(actual.size() == 9);
    for (const std::vector<std::string>& names : std::vector<std::vector<std::string>>{
             {}, {"A"}, {"B"}, {"A","A"}, {"A","B"}, {"B","A"},
             {"A","A","B"}, {"A","B","A"}, {"B","A","A"}})
    { CHECK(actual.count(orderedtutor::Encode(names)) == 1); }
    CHECK_FALSE(revpkg::IsPackage(orderedtutor::Encode({"A"})));
}

TEST_CASE("Congregation: reveal and remove copies, shuffle once, then place known top-first order")
{
    GameState s = OrderedState();
    const auto before = s.search_count;
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = OrderedCard("Congregation at Dawn", 20);
    e.controller_index = 0;
    e.tutor_target = orderedtutor::Encode({"Arbor Elf", "Voyaging Satyr", "Arbor Elf"});
    EffectHandler::Resolve(s, e, OrderedDef("Congregation at Dawn"));
    REQUIRE(s.players[0].library.size() == 5);
    CHECK(s.search_count == before + 1);
    CHECK(s.players[0].library[0].m_number == 10);
    CHECK(s.players[0].library[1].m_number == 12);
    CHECK(s.players[0].library[2].m_number == 11);
    CHECK(s.players[0].library.KnownTopRun() == 3);
    CHECK(s.top_stacked_turn == s.TurnSeq());
    CHECK(s.top_stacked_card_number == 10);
    CHECK(s.players[0].hand.empty());
}

TEST_CASE("Congregation: fail-to-find still shuffles; stale or illegal names cannot fetch noncreatures")
{
    GameState s = OrderedState();
    const auto before = s.search_count;
    PerformOrderedTutorToTop(s, 0, OrderedDef("Congregation at Dawn"), orderedtutor::Encode({}));
    CHECK(s.search_count == before + 1);
    CHECK(s.players[0].library.KnownTopRun() == 0);
    PerformOrderedTutorToTop(s, 0, OrderedDef("Congregation at Dawn"),
                            orderedtutor::Encode({"Forest", "Worldly Tutor", "Emrakul, the Aeons Torn"}));
    CHECK(s.search_count == before + 2);
    CHECK(s.players[0].library.size() == 5);
    CHECK(s.players[0].library.KnownTopRun() == 0);
}

TEST_CASE("Congregation: viewer chooses copies then their order, with shuffle disabled")
{
    const OrderedChoosers restore;
    GameState s = OrderedState();
    int sets = 0, orders = 0;
    SacTutorChooser set = [&](const GameState&, int, const std::string&, const std::vector<Card>& cards,
                             int maximum, const std::vector<int>&) -> std::vector<int>
    {
        ++sets;
        REQUIRE(cards.size() == 3);
        CHECK(maximum == 3);
        return {0, 2, 0};   // duplicate index cannot select the same physical card twice
    };
    TopChooser order = [&](const GameState& now, const std::string&, const std::vector<Card>& cards, LookKind kind)
    {
        ++orders;
        CHECK(now.search_count == s.search_count);
        CHECK(kind == LookKind::ReorderNoShuffle);
        CHECK(cards.size() == 2);
        TopDisposition d;
        d.top_order = {1, 0};
        d.shuffle = true;   // invalid reply cannot add a second shuffle
        return d;
    };
    g_play_sac_tutor_chooser = &set;
    g_play_top_chooser = &order;
    const auto before = s.search_count;
    PerformOrderedTutorToTop(s, 0, OrderedDef("Congregation at Dawn"), {});
    CHECK(sets == 1);
    CHECK(orders == 1);
    CHECK(s.search_count == before + 1);
    CHECK(s.players[0].library[0].m_number == 12);
    CHECK(s.players[0].library[1].m_number == 10);
}

TEST_CASE("Congregation: cast emitter preserves all ordered packages instead of a single tutor axis")
{
    GameState s = OrderedState();
    s.players[0].hand.push_back(OrderedCard("Congregation at Dawn", 20));
    std::set<std::string> emitted;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.card_name.str() != "Congregation at Dawn") { continue; }
        if (HumanPlayActive()) { CHECK(a.tutor_target.empty()); }
        else { REQUIRE(orderedtutor::IsPackage(a.tutor_target.str())); }
        emitted.insert(a.tutor_target.str());
    }
    if (HumanPlayActive())
    {
        CHECK(emitted == std::set<std::string>{std::string()});
        CHECK(OrderedTutorTopPackages(s,0,OrderedDef("Congregation at Dawn").params)
            == orderedtutor::Enumerate({{"Arbor Elf",2},{"Voyaging Satyr",1}},3));
    }
    else { CHECK(emitted.size() == 9); }
}


TEST_CASE("Congregation: two copies retain both package resolution orders")
{
    GameState s = OrderedState();
    s.players[0].hand.push_back(OrderedCard("Congregation at Dawn", 20));
    s.players[0].hand.push_back(OrderedCard("Congregation at Dawn", 21));
    for (int i = 0; i < 6; ++i)
    {
        Permanent p;
        p.card = OrderedCard(i < 4 ? "Forest" : "Plains", 30 + i);
        p.controller_index = 0;
        s.battlefield.push_back(p);
    }
    if (HumanPlayActive())
    {
        bool two_unbound = false;
        for (const auto& plan : TurnSolver::EnumerateMainPlans(s,true))
        {
            int casts = 0;
            for (const Action& action : plan.actions)
            {
                if (action.card_name != "Congregation at Dawn") { continue; }
                CHECK(action.tutor_target.empty()); ++casts;
            }
            two_unbound = two_unbound || casts == 2;
        }
        CHECK(two_unbound);
        const OrderedChoosers restore;
        g_play_top_chooser = nullptr;
        for (bool reverse : {false,true})
        {
            GameState resolved = OrderedState();
            const std::vector<std::string> choices = reverse
                ? std::vector<std::string>{"Voyaging Satyr","Arbor Elf"}
                : std::vector<std::string>{"Arbor Elf","Voyaging Satyr"};
            int picked = 0;
            SacTutorChooser choose = [&](const GameState&,int,const std::string&,
                const std::vector<Card>& candidates,int maximum,const std::vector<int>&)
            {
                CHECK(maximum == 3); REQUIRE(picked < 2);
                const auto found = std::find_if(candidates.begin(),candidates.end(),[&](const Card& card)
                { return card.m_name == choices[picked]; });
                REQUIRE(found != candidates.end()); ++picked;
                return std::vector<int>{static_cast<int>(found-candidates.begin())};
            };
            g_play_sac_tutor_chooser = &choose;
            const int searches = resolved.search_count;
            for (int number : {20,21})
            {
                StackEntry entry; entry.source = OrderedCard("Congregation at Dawn",number);
                entry.controller_index = 0;
                EffectHandler::Resolve(resolved,entry,OrderedDef("Congregation at Dawn"));
            }
            CHECK(picked == 2); CHECK(resolved.search_count == searches+2);
            REQUIRE(!resolved.players[0].library.empty());
            CHECK(resolved.players[0].library[0].m_name == choices.back());
        }
        return;
    }
    const std::string a = orderedtutor::Encode({"Arbor Elf"});
    const std::string b = orderedtutor::Encode({"Voyaging Satyr"});
    bool ab = false, ba = false;
    for (const auto& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        std::vector<std::string> packages;
        for (const Action& act : p.actions)
        { if (act.card_name.str() == "Congregation at Dawn") { packages.push_back(act.tutor_target.str()); } }
        if (packages == std::vector<std::string>{a, b}) { ab = true; }
        if (packages == std::vector<std::string>{b, a}) { ba = true; }
    }
    CHECK(ab);
    CHECK(ba);
}


TEST_CASE("ordered tutor: provider priority reorders the full legal menu without adding or dropping packages")
{
    struct Priority : GenericProvider
    {
        std::vector<std::vector<std::string>> OrderedTutorTopPriorityPackages(
            const GameState&, int, const CardParams&) const override
        {
            return {{"Voyaging Satyr", "Arbor Elf"}, {"Forest"},
                    {"Voyaging Satyr", "Arbor Elf"}, {"Arbor Elf", "Arbor Elf", "Arbor Elf"}};
        }
    } priority;
    GameState s = OrderedState();
    const CardParams& pp = OrderedDef("Congregation at Dawn").params;
    const auto canonical = OrderedTutorTopPackages(s, 0, pp);
    s.m_provider = &priority;
    const auto ranked = OrderedTutorTopPackages(s, 0, pp);
    REQUIRE(ranked.size() == canonical.size());
    CHECK(ranked.front() == orderedtutor::Encode({"Voyaging Satyr", "Arbor Elf"}));
    CHECK(std::set<std::string>(ranked.begin(), ranked.end())
          == std::set<std::string>(canonical.begin(), canonical.end()));
}

TEST_CASE("ordered tutor pins: absent is distinct from explicit fail-to-find")
{
    const orderedtutor::Source source{0, 20, "Congregation at Dawn"};
    const std::vector<std::string> legal{orderedtutor::Encode({}), orderedtutor::Encode({"A"})};
    const std::vector<orderedtutor::Pin> missing;
    orderedtutor::Offer offer;
    orderedtutor::Cursor unbound(missing, &offer);
    CHECK(unbound.Read(source, legal).status == orderedtutor::PinStatus::Unbound);
    REQUIRE(offer.pending);
    CHECK(offer.packages == legal);
    const std::vector<orderedtutor::Pin> pins{{source, orderedtutor::Encode({})}};
    orderedtutor::Cursor bound(pins);
    const auto read = bound.Read(source, legal);
    REQUIRE(read.status == orderedtutor::PinStatus::Bound);
    REQUIRE(read.package != nullptr);
    CHECK(*read.package == orderedtutor::Encode({}));
    CHECK(bound.next == 1);
}

TEST_CASE("ordered tutor pins: literal package and source must match the live resolution")
{
    const orderedtutor::Source source{0, 20, "Congregation at Dawn"};
    const std::vector<orderedtutor::Pin> pins{{source, orderedtutor::Encode({"A", "B"})}};
    orderedtutor::Cursor gone(pins);
    CHECK(gone.Read(source, {orderedtutor::Encode({"A"})}).status == orderedtutor::PinStatus::Stale);
    CHECK(gone.next == 0);
    orderedtutor::Cursor other(pins);
    CHECK(other.Read({0, 21, source.name}, {pins[0].package}).status == orderedtutor::PinStatus::Stale);
    orderedtutor::Cursor bad_resume(pins);
    bad_resume.next = pins.size() + 1;
    CHECK(bad_resume.Read(source, {pins[0].package}).status == orderedtutor::PinStatus::Stale);
}

TEST_CASE("ordered tutor pins: nested scopes and muted recomputes preserve the caller cursor")
{
    const orderedtutor::Source source{0, 20, "Congregation at Dawn"};
    const std::vector<orderedtutor::Pin> pins{{source, orderedtutor::Encode({"A"})}};
    const std::vector<orderedtutor::Pin> missing;
    orderedtutor::Offer offer;
    orderedtutor::Cursor outer(pins, &offer), inner(missing);
    const auto mark = outer.Save();
    {
        orderedtutor::Scope outer_scope(outer);
        REQUIRE(orderedtutor::CurrentCursor() == &outer);
        CHECK(outer.Read(source, {pins[0].package}).status == orderedtutor::PinStatus::Bound);
        {
            orderedtutor::Scope inner_scope(inner);
            CHECK(orderedtutor::CurrentCursor() == &inner);
            CHECK(inner.Read(source, {pins[0].package}).status == orderedtutor::PinStatus::Unbound);
        }
        CHECK(orderedtutor::CurrentCursor() == &outer);
        CHECK(outer.Read(source, {pins[0].package}).status == orderedtutor::PinStatus::Unbound);
        CHECK(offer.pending);
        outer.Restore(mark);
        CHECK(outer.next == 0);
        CHECK_FALSE(offer.pending);
    }
    CHECK(orderedtutor::CurrentCursor() == nullptr);
}

TEST_CASE("ordered tutor pins: full strings and arbitrary resolution counts retain exact identity")
{
    std::vector<std::string> legal;
    for (int i = 0; i < 33; ++i) { legal.push_back(orderedtutor::Encode({"Creature " + std::to_string(i)})); }
    std::vector<orderedtutor::Pin> pins;
    for (int i = 0; i < 20; ++i) { pins.push_back({{0, 20 + i, "Congregation at Dawn"}, legal[32]}); }
    orderedtutor::Cursor cursor(pins);
    for (const auto& pin : pins)
    {
        const auto read = cursor.Read(pin.source, legal);
        REQUIRE(read.status == orderedtutor::PinStatus::Bound);
        CHECK(*read.package == legal[32]);
    }
    CHECK(cursor.next == pins.size());
    auto other = pins;
    other.back().package = legal[31];
    CHECK(orderedtutor::PinIdentity(pins) != orderedtutor::PinIdentity(other));
    CHECK(orderedtutor::PinIdentity(pins, 0) != orderedtutor::PinIdentity(pins, 1));
}

namespace
{
// A small live model: each search puts its selected card on top, then a draw consumes it.
// The second resolution must therefore enumerate the library AFTER the first choice/draw.
orderedtutor::ProbeResult OrderedLivePairProbe(const std::vector<orderedtutor::Pin>& pins)
{
    std::vector<std::string> library{"A", "B"};
    orderedtutor::Offer offer;
    orderedtutor::Cursor cursor(pins, &offer);
    for (int event = 0; event < 2; ++event)
    {
        std::vector<std::pair<std::string, int>> counts;
        for (const auto& name : library) { counts.push_back({name, 1}); }
        const auto legal = orderedtutor::Enumerate(counts, 1);
        const auto read = cursor.Read({0, 20 + event, "Congregation at Dawn"}, legal);
        if (read.status != orderedtutor::PinStatus::Bound)
        { return orderedtutor::ResultOfProbe(cursor, offer, false); }
        const auto selected = orderedtutor::Decode(*read.package);
        if (!selected.empty())
        { library.erase(std::find(library.begin(), library.end(), selected.front())); }
    }
    return orderedtutor::ResultOfProbe(cursor, offer, false);
}
std::set<std::string> OrderedPairReference()
{
    std::set<std::string> out;
    for (const std::string& first : {std::string{}, std::string("A"), std::string("B")})
    {
        for (const std::string& second : {std::string{}, std::string("A"), std::string("B")})
        {
            if (!first.empty() && first == second) { continue; }
            const auto package = [](const std::string& s)
            { return orderedtutor::Encode(s.empty() ? std::vector<std::string>{} : std::vector<std::string>{s}); };
            out.insert(orderedtutor::PinIdentity({{{0,20,"Congregation at Dawn"},package(first)},
                                                 {{0,21,"Congregation at Dawn"},package(second)}}));
        }
    }
    return out;
}
}

TEST_CASE("ordered tutor frontier: live rebasing matches exhaustive choice/draw outcomes")
{
    orderedtutor::Frontier frontier;
    std::vector<orderedtutor::Pin> pins;
    std::set<std::string> actual;
    auto admit = [](orderedtutor::FrontierWork) { return true; };
    for (;;)
    {
        const auto status = frontier.Next(pins, OrderedLivePairProbe, admit);
        if (status == orderedtutor::FrontierStatus::Exhausted) { break; }
        REQUIRE(status == orderedtutor::FrontierStatus::Yielded);
        actual.insert(orderedtutor::PinIdentity(pins));
    }
    CHECK(actual == OrderedPairReference());
    CHECK(actual.size() == 7); // empty/empty and all legal distinct one-card selections
}

TEST_CASE("ordered tutor frontier: charged budget stop retains unvisited live siblings")
{
    orderedtutor::Frontier frontier;
    std::vector<orderedtutor::Pin> pins;
    SearchBudget first_allowance(1);
    auto first_charge = [&](orderedtutor::FrontierWork)
    {
        if (first_allowance.Exhausted()) { return false; }
        TurnSolver::ChargeDecisionUnits(&first_allowance, 1);
        return true;
    };
    CHECK(frontier.Next(pins, OrderedLivePairProbe, first_charge)
          == orderedtutor::FrontierStatus::BudgetStopped);
    CHECK(pins.empty());
    CHECK(first_allowance.Used() == 1);
    // A test-controlled next work allowance, not a production retry budget. The first
    // allowance remains spent; resume must neither lose its pending menu nor refund work.
    SearchBudget next_allowance(100);
    auto next_charge = [&](orderedtutor::FrontierWork)
    {
        if (next_allowance.Exhausted()) { return false; }
        TurnSolver::ChargeDecisionUnits(&next_allowance, 1);
        return true;
    };
    std::set<std::string> actual;
    for (;;)
    {
        const auto status = frontier.Next(pins, OrderedLivePairProbe, next_charge);
        if (status == orderedtutor::FrontierStatus::Exhausted) { break; }
        REQUIRE(status == orderedtutor::FrontierStatus::Yielded);
        actual.insert(orderedtutor::PinIdentity(pins));
    }
    CHECK(actual == OrderedPairReference());
    CHECK(first_allowance.Used() == 1);
    CHECK(next_allowance.Used() > 0);
}

TEST_CASE("ordered tutor frontier: stopped or stale replay cannot yield a completed tape")
{
    orderedtutor::Frontier frontier;
    std::vector<orderedtutor::Pin> pins;
    bool stop = true;
    auto probe = [&](const std::vector<orderedtutor::Pin>& prefix)
    {
        if (stop) { return orderedtutor::ProbeResult{orderedtutor::ProbeStatus::BudgetStopped, {}}; }
        return OrderedLivePairProbe(prefix);
    };
    auto admit = [](orderedtutor::FrontierWork) { return true; };
    CHECK(frontier.Next(pins, probe, admit) == orderedtutor::FrontierStatus::BudgetStopped);
    CHECK(pins.empty());
    stop = false;
    CHECK(frontier.Next(pins, probe, admit) == orderedtutor::FrontierStatus::Yielded);
    const std::vector<orderedtutor::Pin> stale{{{0,20,"Congregation at Dawn"}, orderedtutor::Encode({"C"})}};
    orderedtutor::Frontier invalid(stale);
    CHECK(invalid.Next(pins, OrderedLivePairProbe, admit) == orderedtutor::FrontierStatus::Invalid);
    CHECK(pins.empty());
}

TEST_CASE("Triple provider: finishing package is one direct legal copy-count choice with a third Emrakul allowed")
{
    TripleTriadProvider provider;
    const auto& params = OrderedDef("Congregation at Dawn").params;
    for (const char* enabler : {"Triple Triad","One with the Multiverse"})
    {
        GameState state; state.m_provider = &provider; state.opponent2_slot = 0;
        Permanent source; source.card = OrderedCard(enabler,51); state.battlefield.push_back(source);
        state.players[0].library.push_back(OrderedCard("Emrakul, the Aeons Torn",11));
        state.players[0].library.push_back(OrderedCard("Emrakul, the Aeons Torn",12));
        state.players[0].library.push_back(OrderedCard("Arbor Elf",13));
        state.players[0].library.push_back(OrderedCard("Voyaging Satyr",14));
        const auto packages = OrderedTutorTopPackages(state,0,params);
        if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor))
        { CHECK(packages == orderedtutor::Enumerate({{"Arbor Elf",1},{"Emrakul, the Aeons Torn",2},{"Voyaging Satyr",1}},3)); }
        else
        {
            REQUIRE(packages.size() == 1);
            CHECK(orderedtutor::Decode(packages.front()) == (std::vector<std::string>{
                "Emrakul, the Aeons Torn","Arbor Elf","Emrakul, the Aeons Torn"}));
        }
        state.players[0].library = Library{};
        for (int id : {11,12,13})
        { state.players[0].library.push_back(OrderedCard("Emrakul, the Aeons Torn",id)); }
        const auto triple = OrderedTutorTopPackages(state,0,params);
        if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor))
        { CHECK(triple == orderedtutor::Enumerate({{"Emrakul, the Aeons Torn",3}},3)); }
        else
        {
            REQUIRE(triple.size() == 1);
            CHECK(orderedtutor::Decode(triple.front()) == (std::vector<std::string>(3,"Emrakul, the Aeons Torn")));
        }
    }
}

TEST_CASE("Triple provider: finishing restriction retains full early menus and validates proposed copy multiplicity")
{
    TripleTriadProvider provider;
    GameState state; state.m_provider = &provider;
    state.players[0].library.push_back(OrderedCard("Emrakul, the Aeons Torn",11));
    state.players[0].library.push_back(OrderedCard("Emrakul, the Aeons Torn",12));
    state.players[0].library.push_back(OrderedCard("Arbor Elf",13));
    const auto& params = OrderedDef("Congregation at Dawn").params;
    CHECK(OrderedTutorTopPackages(state,0,params).size() > 1); // no established enabler: useful early curves remain
    Permanent source; source.card = OrderedCard("Triple Triad",51); source.controller_index = 1;
    state.battlefield.push_back(source);
    CHECK(OrderedTutorTopPackages(state,0,params).size() > 1); // opponent's enabler grants no permission
    state.battlefield.back().controller_index = 0;
    state.players[0].library.erase(state.players[0].library.begin());
    CHECK(OrderedTutorTopPackages(state,0,params).size() > 1); // only one Emrakul cannot supply both endpoints
    struct Invalid : GenericProvider
    {
        std::optional<std::vector<std::string>> OrderedTutorTopSinglePackage(
            const GameState&,int,const CardParams&,const std::vector<std::pair<std::string,int>>&) const override
        { return std::vector<std::string>(3,"Emrakul, the Aeons Torn"); }
    } invalid;
    state.m_provider = &invalid;
    const auto packages = OrderedTutorTopPackages(state,0,params);
    CHECK(packages.size() > 1); // invalid provider proposal does not replace the legal menu
    CHECK(std::none_of(packages.begin(),packages.end(),[](const auto& pin)
    { return orderedtutor::Decode(pin) == std::vector<std::string>(3,"Emrakul, the Aeons Torn"); }));
}

TEST_CASE("Triple provider: own deck signature outranks shared ramp and tutor policies")
{
    Decklist deck;
    for (const char* name : {"Triple Triad","One with the Multiverse","Arbor Elf","Overgrowth","Worldly Tutor"})
    { deck.mainboard.push_back(OrderedDef(name).card); }
    CHECK(std::string(DetectDecisionProvider(deck).Name()) == "TripleTriad");
}


TEST_CASE("Triple provider: single tutors prioritize absent Triad and established threat access")
{
    TripleTriadProvider provider;
    GameState state; state.m_provider = &provider; state.turn_number = 3;
    const char* names[] = {"Triple Triad","One with the Multiverse","Platinum Emperion",
        "Wild Growth","Arbor Elf","Emrakul, the Aeons Torn","Terastodon"};
    int number = 10;
    for (const char* name : names) { state.players[0].library.push_back(OrderedCard(name, number++)); }
    const auto& enlightened = OrderedDef("Enlightened Tutor").params;
    const auto& worldly = OrderedDef("Worldly Tutor").params;
    auto check = [&](const CardParams& params, std::vector<std::string> expected)
    {
        const auto actual = provider.TutorCandidates(state,0,params);
        if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor))
        { CHECK(actual == GenericProvider().TutorCandidates(state,0,params)); }
        else { CHECK(actual == expected); }
    };
    // USER 2026-12-18: no Triad or One with the Multiverse -> get one; One with the Multiverse rides along
    // when its colours are easier (two blue pips short against Triad's three red with no mana out).
    check(enlightened, {"Triple Triad","One with the Multiverse"});
    state.players[0].hand.push_back(OrderedCard("Triple Triad",30));
    // Triad held, not castable: the mana Auras, plus One with the Multiverse on the colour rule.
    check(enlightened, {"Wild Growth","One with the Multiverse"});
    state.players[0].hand.clear();
    Permanent triad; triad.card = OrderedCard("Triple Triad",51); state.battlefield.push_back(triad);
    check(enlightened, {"One with the Multiverse","Platinum Emperion"});
    state.players[0].hand.push_back(OrderedCard("Emrakul, the Aeons Torn",31));
    check(enlightened, {"One with the Multiverse"});
    check(worldly, {"Emrakul, the Aeons Torn"});
    state.battlefield.front().card = OrderedCard("One with the Multiverse",51);
    check(worldly, {"Emrakul, the Aeons Torn"});
    state.players[0].hand.clear();
    auto& library = state.players[0].library;
    const auto emrakul = std::find_if(library.begin(), library.end(), [](const Card& card)
    { return card.m_name == "Emrakul, the Aeons Torn"; });
    REQUIRE(emrakul != library.end());
    library.erase(emrakul);
    check(worldly, {"Terastodon"});   // USER: Emperion only when nothing else powerful is left
    state.battlefield.front().controller_index = 1;
    CHECK(provider.TutorCandidates(state,0,worldly) == GenericProvider().TutorCandidates(state,0,worldly));
    state.battlefield.clear(); state.players[0].hand.clear(); state.turn_number = 1;
    check(worldly, {"Arbor Elf"});
    state.players[0].hand.push_back(OrderedCard("Arbor Elf",32));
    CHECK(provider.TutorCandidates(state,0,worldly) == GenericProvider().TutorCandidates(state,0,worldly));
}

TEST_CASE("Triple provider: live exile pieces count as held while expired permissions do not")
{
    TripleTriadProvider provider;
    GameState state; state.m_provider = &provider; state.turn_number = 3;
    state.players[0].library.push_back(OrderedCard("Triple Triad",10));
    state.players[0].library.push_back(OrderedCard("One with the Multiverse",11));
    state.players[0].library.push_back(OrderedCard("Wild Growth",12));
    const auto& params = OrderedDef("Enlightened Tutor").params;
    state.exile.push_back(OrderedCard("Triple Triad",100007));
    state.exile_play_permissions.push_back({100007,0,state.TurnSeq(),true});
    const std::vector<std::string> fetch_one{"Triple Triad","One with the Multiverse"};
    if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(provider.TutorCandidates(state,0,params) == GenericProvider().TutorCandidates(state,0,params)); }
    else { CHECK(provider.TutorCandidates(state,0,params) == std::vector<std::string>{"Wild Growth","One with the Multiverse"}); }
    state.exile_play_permissions.front().expiry_turn_seq = state.TurnSeq()-1;
    if (HumanPlayActive() || DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(provider.TutorCandidates(state,0,params) == GenericProvider().TutorCandidates(state,0,params)); }
    else { CHECK(provider.TutorCandidates(state,0,params) == fetch_one); }
    state.exile_play_permissions.front().expiry_turn_seq = state.TurnSeq();
    state.exile_play_permissions.front().caster_index = 1;
    if (!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(provider.TutorCandidates(state,0,params) == fetch_one); }
    state.exile_play_permissions.front().caster_index = 0;
    state.exile_play_permissions.front().mana_cost_waived = false;
    if (!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(provider.TutorCandidates(state,0,params) == fetch_one); }
    state.exile_play_permissions.front().mana_cost_waived = true; state.exile.clear();
    if (!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(provider.TutorCandidates(state,0,params) == fetch_one); }
}
