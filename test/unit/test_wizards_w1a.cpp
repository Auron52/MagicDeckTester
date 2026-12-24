// W1-1 sub-batch A ("scry / look"): the Wizards deck's own-ETB looks on NONLAND creatures.
//
//   * Faerie Seer      -- "When this creature enters, scry 2."                        (etb_scry 2)
//   * Serum Visionary  -- "When this creature enters, draw a card, then scry 2."      (etb_self_draw 1 + etb_scry 2)
//   * Sage of Epityr   -- "When this creature enters, look at the top four cards of your library, then put them back
//                          in any order."                                            (etb_self_reorder 4)
//
// Before W1-1, etb_scry fired only for LANDS (LandPlay / EnterLand) and nothing modelled an own-ETB reorder. The look
// now fires from FireOwnEtbTriggersBody (ResolveOwnEtbLook) on every enter route, and -- no greedy pick in the search
// window -- its disposition is SEARCHED: the cast AND the Aether Vial put are twinned per disposition on
// Action::scry_pin (CollectActions' cast-scry twin pass, sized off the look COUNT only), and both worlds install the pin
// around the enter cascade (EtbLookPinScope), taken only by that entrant's own look.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <functional>
#include <set>
#include <string>
#include <vector>

namespace
{

const CardDefinition& DefW1a(const std::string& name)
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

Card CardW1a(const std::string& name, int number)
{
    Card c = DefW1a(name).card;
    c.m_number = number;
    return c;
}

void ResolveStackW1a(GameState& s)
{
    while (!s.stack.empty())
    {
        const StackEntry e = s.stack.back();
        s.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(s, e, *d); }
    }
}

void AddPermanentW1a(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card             = CardW1a(name, number);
    p.controller_index = 0;
    p.owner_index      = 0;
    s.battlefield.push_back(p);
}

// `lands` untapped Islands, the land drop used, `hand_card` in hand; the library is `top` then eight Mountains.
GameState LookBoard(int lands, const std::string& hand_card, const std::vector<std::string>& top)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 2;
    s.phase               = Phase::PreCombatMain;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < lands; ++i) { AddPermanentW1a(s, "Island", 6101 + i); }
    if (!hand_card.empty()) { s.players[0].hand.push_back(CardW1a(hand_card, 6110)); }
    for (std::size_t i = 0; i < top.size(); ++i)
    { s.players[0].library.push_back(CardW1a(top[i], 6120 + static_cast<int>(i))); }
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(CardW1a("Mountain", 6130 + i)); }
    return s;
}

const Action* FindAction(const TurnSolver::Plan& p, const std::string& name, Action::Kind kind)
{
    for (const Action& a : p.actions) { if (a.card_name.str() == name && a.kind == kind) { return &a; } }
    return nullptr;
}

// Play `p` in BOTH worlds from `initial`: the rollout (TurnSolver::ApplyPlan) and the executor (AIEngine::TakeTurn on
// the committed plan). Returns {rollout, executor}.
std::pair<GameState, GameState> PlayBothWorlds(const GameState& initial, const TurnSolver::Plan& p)
{
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, p, true);
    GameState exec = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    eng.TakeTurn(exec, true, ResolveStackW1a);
    return { roll, exec };
}

void CheckSameLibraryAndHand(const GameState& roll, const GameState& exec)
{
    const auto& rl = roll.players[0].library;
    const auto& el = exec.players[0].library;
    REQUIRE(rl.size() == el.size());
    for (std::size_t i = 0; i < rl.size(); ++i) { CHECK(rl[i].m_number == el[i].m_number); }
    std::multiset<int> rh, eh;
    for (const Card& c : roll.players[0].hand) { rh.insert(c.m_number); }
    for (const Card& c : exec.players[0].hand) { eh.insert(c.m_number); }
    CHECK(rh == eh);
}

bool OnBattlefield(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
}

// The scry-2 layout of a look at [6120, 6121] (two NONLANDS: GenericProvider keeps both in look order), per pin -- the
// whole fan in EnumerateTopDispositions order with the provider's {0,1} first: {}, {0}, {1}, {1,0}. `n` = library size.
void CheckScryTwoLayout(const Library& lib, int pin)
{
    const std::size_t n = lib.size();
    switch (pin)
    {
    case -1: CHECK(lib[0].m_number == 6120); CHECK(lib[1].m_number == 6121); break;
    case 1:  CHECK(lib[0].m_number == 6130); CHECK(lib[n - 2].m_number == 6120); CHECK(lib[n - 1].m_number == 6121); break;
    case 2:  CHECK(lib[0].m_number == 6120); CHECK(lib[1].m_number == 6130); CHECK(lib[n - 1].m_number == 6121); break;
    case 3:  CHECK(lib[0].m_number == 6121); CHECK(lib[1].m_number == 6130); CHECK(lib[n - 1].m_number == 6120); break;
    case 4:  CHECK(lib[0].m_number == 6121); CHECK(lib[1].m_number == 6120); break;
    default: FAIL("unexpected scry_pin ", pin);
    }
}

struct FakeBlindChooser : BlindOutcomeChooser
{
    int asked_n = -1;
    std::string site;
    int pick = 0;
    int Choose(const GameState&, int n, const std::function<void(int, GameState&)>&,
               const std::function<void(GameState&)>&, const char* s) override
    {
        asked_n = n;
        site    = s != nullptr ? s : "";
        return pick;
    }
};

}   // namespace

TEST_CASE("W1-1 Faerie Seer: the cast's ETB scry 2 is twinned per disposition and both worlds realise the pin")
{
    const GameState initial = LookBoard(1, "Faerie Seer", { "Browbeat", "Goblin Fireslinger" });
    std::set<int> pins;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* seer = FindAction(p, "Faerie Seer", Action::Kind::CastFromHand);
        if (seer == nullptr) { continue; }
        pins.insert(seer->scry_pin);
        INFO("scry_pin ", static_cast<int>(seer->scry_pin));
        const auto [roll, exec] = PlayBothWorlds(initial, p);
        CHECK(OnBattlefield(roll, 6110));
        CHECK(OnBattlefield(exec, 6110));
        REQUIRE(roll.players[0].library.size() == initial.players[0].library.size());
        CheckSameLibraryAndHand(roll, exec);
        CheckScryTwoLayout(roll.players[0].library, seer->scry_pin);
    }
    // A two-card look: the base plus four pinned twins, sized off the look COUNT alone.
    CHECK(pins == std::set<int>{ -1, 1, 2, 3, 4 });
}

TEST_CASE("W1-1 Faerie Seer: an Aether Vial put is twinned too and both worlds realise the pin")
{
    GameState initial = LookBoard(0, "Faerie Seer", { "Browbeat", "Goblin Fireslinger" });
    AddPermanentW1a(initial, "Aether Vial", 6150);
    initial.battlefield.back().charge_counters = 1;
    std::set<int> pins;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* put = FindAction(p, "Faerie Seer", Action::Kind::ActivateVial);
        if (put == nullptr) { continue; }
        pins.insert(put->scry_pin);
        INFO("scry_pin ", static_cast<int>(put->scry_pin));
        const auto [roll, exec] = PlayBothWorlds(initial, p);
        CHECK(OnBattlefield(roll, 6110));
        CHECK(OnBattlefield(exec, 6110));
        CheckSameLibraryAndHand(roll, exec);
        CheckScryTwoLayout(roll.players[0].library, put->scry_pin);
    }
    CHECK(pins == std::set<int>{ -1, 1, 2, 3, 4 });
}

TEST_CASE("W1-1 Serum Visionary: draw a card THEN scry 2, searched, in lockstep across the site-10 re-solve")
{
    // Three Islands (all spent on the Visionary, so the breakpoint after its draw has nothing to cast). Three lands in
    // play: GenericProvider bottoms a land and keeps a nonland. The draw takes 6120 (Browbeat); the scry looks at 6121
    // (Fireslinger) and 6130 (a Mountain). Scry-before-draw would instead look at Browbeat + Fireslinger, keep both,
    // and draw Browbeat -- leaving 6130 second from the top, not on the bottom.
    const GameState initial = LookBoard(3, "Serum Visionary", { "Browbeat", "Goblin Fireslinger" });
    std::set<int> pins;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* vis = FindAction(p, "Serum Visionary", Action::Kind::CastFromHand);
        if (vis == nullptr) { continue; }
        pins.insert(vis->scry_pin);
        INFO("scry_pin ", static_cast<int>(vis->scry_pin));
        const auto [roll, exec] = PlayBothWorlds(initial, p);
        CheckSameLibraryAndHand(roll, exec);
        bool drew = false;
        for (const Card& c : roll.players[0].hand) { drew |= c.m_number == 6120; }
        CHECK(drew);
        const Library& lib = roll.players[0].library;
        const std::size_t n = lib.size();
        REQUIRE(n == initial.players[0].library.size() - 1);
        // Candidate 0 = the provider's {Fireslinger}; then {}, {Mountain}, {Fireslinger, Mountain}, {Mountain, Fireslinger}.
        switch (vis->scry_pin)
        {
        case -1: CHECK(lib[0].m_number == 6121); CHECK(lib[1].m_number == 6131); CHECK(lib[n - 1].m_number == 6130); break;
        case 1:  CHECK(lib[0].m_number == 6131); CHECK(lib[n - 2].m_number == 6121); CHECK(lib[n - 1].m_number == 6130); break;
        case 2:  CHECK(lib[0].m_number == 6130); CHECK(lib[1].m_number == 6131); CHECK(lib[n - 1].m_number == 6121); break;
        case 3:  CHECK(lib[0].m_number == 6121); CHECK(lib[1].m_number == 6130); break;
        case 4:  CHECK(lib[0].m_number == 6130); CHECK(lib[1].m_number == 6121); break;
        default: FAIL("unexpected scry_pin ", static_cast<int>(vis->scry_pin));
        }
    }
    CHECK(pins == std::set<int>{ -1, 1, 2, 3, 4 });
}

TEST_CASE("W1-1 Sage of Epityr: the reorder of four is searched (24 twins, folded by NAME at resolution) in lockstep")
{
    // Top four: Browbeat, Fireslinger, Browbeat, Lightning Bolt -- one duplicated name, so 4!/2! = 12 distinct orders.
    const GameState initial = LookBoard(1, "Sage of Epityr",
                                        { "Browbeat", "Goblin Fireslinger", "Browbeat", "Lightning Bolt" });
    std::set<int> pins;
    std::set<std::vector<std::string>> outcomes;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* sage = FindAction(p, "Sage of Epityr", Action::Kind::CastFromHand);
        if (sage == nullptr) { continue; }
        pins.insert(sage->scry_pin);
        INFO("scry_pin ", static_cast<int>(sage->scry_pin));
        const auto [roll, exec] = PlayBothWorlds(initial, p);
        CheckSameLibraryAndHand(roll, exec);
        const Library& lib = roll.players[0].library;
        REQUIRE(lib.size() == initial.players[0].library.size());
        std::vector<std::string> top;
        std::multiset<int> top_numbers;
        for (std::size_t i = 0; i < 4; ++i) { top.push_back(lib[i].m_name.str()); top_numbers.insert(lib[i].m_number); }
        CHECK(top_numbers == std::multiset<int>{ 6120, 6121, 6122, 6123 });   // nothing bottomed, nothing shuffled
        CHECK(lib[4].m_number == 6130);
        outcomes.insert(top);
    }
    // Sized off the COUNT: 4! = 24 orders -> the base + 23 twins.
    std::set<int> want{ -1 };
    for (int k = 1; k <= 23; ++k) { want.insert(k); }
    CHECK(pins == want);
    // Every distinct NAME order is reachable; twins past the folded list clamp onto its last candidate.
    CHECK(outcomes.size() == 12);
}

TEST_CASE("W1-1 ReorderNoShuffle candidates fold same-NAME orders (sound identity fold)")
{
    GameState s = LookBoard(1, "", {});
    std::vector<Card> dup{ CardW1a("Browbeat", 1), CardW1a("Goblin Fireslinger", 2), CardW1a("Browbeat", 3),
                           CardW1a("Lightning Bolt", 4) };
    std::vector<Card> distinct{ CardW1a("Browbeat", 1), CardW1a("Goblin Fireslinger", 2), CardW1a("Counterspell", 3),
                                CardW1a("Lightning Bolt", 4) };
    std::vector<Card> islands{ CardW1a("Island", 1), CardW1a("Island", 2), CardW1a("Island", 3), CardW1a("Island", 4) };
    CHECK(TopDispositionCandidates(s, dup, LookKind::ReorderNoShuffle).size() == 12);
    CHECK(TopDispositionCandidates(s, distinct, LookKind::ReorderNoShuffle).size() == 24);
    CHECK(TopDispositionCandidates(s, islands, LookKind::ReorderNoShuffle).size() == 1);
    // Candidate 0 is the provider's order (the unpinned look is unchanged).
    CHECK(TopDispositionCandidates(s, dup, LookKind::ReorderNoShuffle)[0].top_order
          == HeuristicTopDisposition(s, dup, LookKind::ReorderNoShuffle).top_order);
}

TEST_CASE("W1-1 non-clairvoyant play decides Sage's order at the reveal and marks the four positions known")
{
    GameState s = LookBoard(1, "", { "Browbeat", "Goblin Fireslinger", "Browbeat", "Lightning Bolt" });
    FakeBlindChooser chooser;
    chooser.pick = 5;
    BlindOutcomeChooser* const saved = g_blind_outcome_chooser;
    g_blind_outcome_chooser = &chooser;
    std::vector<Card> looked;
    for (std::size_t i = 0; i < 4; ++i) { looked.push_back(s.players[0].library[i]); }
    const std::vector<TopDisposition> cands = TopDispositionCandidates(s, looked, LookKind::ReorderNoShuffle);
    // The plan's pin (here 9) is consumed and IGNORED: it was chosen against a sampled library.
    ResolveOwnEtbLook(s, 0, DefW1a("Sage of Epityr"), 9);
    g_blind_outcome_chooser = saved;
    CHECK(chooser.asked_n == 12);
    CHECK(chooser.site == "reorder");
    REQUIRE(cands.size() == 12);
    const TopDisposition& want = cands[5];
    const Library& lib = s.players[0].library;
    for (std::size_t i = 0; i < want.top_order.size(); ++i)
    { CHECK(lib[i].m_number == looked[static_cast<std::size_t>(want.top_order[i])].m_number); }
    for (std::size_t i = 0; i < 4; ++i) { CHECK(lib.KnownAt(i)); }
}

TEST_CASE("W1-1 a land's etb_scry still fires only from LandPlay / EnterLand (no second scry from the ETB cascade)")
{
    // Three lands in play: GenericProvider would BOTTOM a Mountain on a scry. The own-ETB cascade on a Temple must
    // leave the library untouched -- the land drop's own scry is LandPlay's.
    GameState s = LookBoard(3, "", { "Mountain", "Browbeat" });
    const GameState before = s;
    AddPermanentW1a(s, "Temple of Epiphany", 6160);
    FireOwnEtbTriggers(s, 0, static_cast<int>(s.battlefield.size()) - 1);
    REQUIRE(s.players[0].library.size() == before.players[0].library.size());
    for (std::size_t i = 0; i < s.players[0].library.size(); ++i)
    { CHECK(s.players[0].library[i].m_number == before.players[0].library[i].m_number); }
}

TEST_CASE("W1-1 the own-ETB look pin is taken only by its entrant, and per instance (the Naban shape)")
{
    {
        const EtbLookPinScope scope(6110, 3, 1);
        CHECK(TakeEtbLookPin(6999) == -1);   // another entrant never sees it
        CHECK(TakeEtbLookPin(0) == -1);      // a token (number 0) never matches
        CHECK(TakeEtbLookPin(6110) == 3);    // the first look instance
        CHECK(TakeEtbLookPin(6110) == 1);    // a second instance rides its own pin
        CHECK(TakeEtbLookPin(6110) == -1);
    }
    CHECK(TakeEtbLookPin(6110) == -1);       // restored on exit
    {
        const EtbLookPinScope outer(6110, 2);
        {
            const EtbLookPinScope unpinned(6111, -1);   // an unpinned nested entry leaves the outer pin in place
            CHECK(TakeEtbLookPin(6111) == -1);
        }
        CHECK(TakeEtbLookPin(6110) == 2);
    }
}

TEST_CASE("W1-1 Mirri's Guile's upkeep reorder stays unsearched (byte-identity guard)")
{
    // The upkeep reorder is NOT routed through ChooseTopDisposition: an outstanding scry pin is neither read nor consumed.
    GameState s = LookBoard(1, "", { "Browbeat", "Goblin Fireslinger", "Lightning Bolt" });
    std::vector<Card> looked;
    for (std::size_t i = 0; i < 3; ++i) { looked.push_back(s.players[0].library[i]); }
    const TopDisposition h = HeuristicTopDisposition(s, looked, LookKind::ReorderNoShuffle);
    const ScriptedTopChoice pin(4);
    ReorderTopNoShuffle(s, 3, "Mirri's Guile");
    CHECK(g_scripted_top_choice == 4);
    for (std::size_t i = 0; i < h.top_order.size(); ++i)
    { CHECK(s.players[0].library[i].m_number == looked[static_cast<std::size_t>(h.top_order[i])].m_number); }
}

// ---- E6 (W1-1): Preordain's own scry was a greedy in-window pick ---------------------------------------------------
// "Scry 2, then draw a card." Nothing pinned the look: the cast-scry twin pass covered DirectDamage (Magma Jet) and the
// solo-target trick fan Loran's Escape; Plan::scry_choice is the land drop's, Plan::ponder_choice / the blind draw
// chooser are Ponder's and Brainstorm's. So EffectHandler::ResolveDrawSpell and apply_one's DrawSpell branch both took
// the provider's one disposition at every node. Now every Preordain cast is twinned per disposition (sized off the
// look COUNT) and both worlds consume the pin.
TEST_CASE("W1-1 E6 Preordain: the cast's scry 2 is twinned per disposition and both worlds realise the pin")
{
    const GameState initial = LookBoard(1, "Preordain", { "Browbeat", "Goblin Fireslinger" });
    std::set<int> pins;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* pre = FindAction(p, "Preordain", Action::Kind::CastFromHand);
        if (pre == nullptr) { continue; }
        pins.insert(pre->scry_pin);
        INFO("scry_pin ", static_cast<int>(pre->scry_pin));
        const auto [roll, exec] = PlayBothWorlds(initial, p);
        CheckSameLibraryAndHand(roll, exec);
        // After the scry, the TOP card is drawn: the expected draw and the library left, per disposition (the scry-2
        // layout of CheckScryTwoLayout with its top card drawn).
        const Library& lib = roll.players[0].library;
        const std::size_t n = lib.size();
        REQUIRE(n == initial.players[0].library.size() - 1);
        const std::vector<Card>& hand = roll.players[0].hand;   // (a lambda does not capture the binding itself)
        auto drew = [&hand](int number)
        {
            bool found = false;
            for (const Card& c : hand) { found |= c.m_number == number; }
            return found;
        };
        switch (pre->scry_pin)
        {
        case -1: CHECK(drew(6120)); CHECK(lib[0].m_number == 6121); break;
        case 1:  CHECK(drew(6130)); CHECK(lib[n - 2].m_number == 6120); CHECK(lib[n - 1].m_number == 6121); break;
        case 2:  CHECK(drew(6120)); CHECK(lib[0].m_number == 6130); CHECK(lib[n - 1].m_number == 6121); break;
        case 3:  CHECK(drew(6121)); CHECK(lib[0].m_number == 6130); CHECK(lib[n - 1].m_number == 6120); break;
        case 4:  CHECK(drew(6121)); CHECK(lib[0].m_number == 6120); break;
        default: FAIL("unexpected scry_pin ", static_cast<int>(pre->scry_pin));
        }
    }
    CHECK(pins == std::set<int>{ -1, 1, 2, 3, 4 });
}

TEST_CASE("W1-1 E6 Preordain: the executor's ResolveDrawSpell consumes the stack entry's scry pin")
{
    // Pin 1 = "bottom both": the draw then takes the first Mountain. Unpinned (the provider keeps both nonlands) it
    // draws Browbeat. Fails before E6 (ResolveDrawSpell ignored entry.scry_pin).
    for (int pin : { -1, 1 })
    {
        GameState s = LookBoard(1, "", { "Browbeat", "Goblin Fireslinger" });
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = CardW1a("Preordain", 6110);
        e.controller_index = 0;
        e.scry_pin         = static_cast<std::int8_t>(pin);
        EffectHandler::Resolve(s, e, DefW1a("Preordain"));
        REQUIRE(s.players[0].hand.size() == 1);
        CHECK(s.players[0].hand[0].m_number == (pin < 0 ? 6120 : 6130));
    }
}
