// W1-1 sub-batch E ("Naban + per-instance ETB pins", control-deck Wizards).
//
//  * Naban, Dean of Iteration  etb_trigger_doubler_subtype "Wizard": "If a Wizard you control entering causes a
//                              triggered ability of a permanent you control to trigger, that ability triggers an
//                              additional time." The entering Wizard's OWN enter triggers run once more per Naban
//                              (EtbTriggerReps / FireOwnEtbTriggerRepeat; PerformEtbDig repeats the dig); an as-enters
//                              replacement (CR 614) and a non-Wizard entrant are NOT doubled.
//  * PER-INSTANCE ETB PINS     every instance makes its OWN searched choice: Action::scry_pin (int16) and the modal
//                              chosen_x carry one digit per instance (group 0 = the entrant, group g = the g-th
//                              Archmage of Echoes token copy), Plan::etbdig_choice a resolution-order queue. Executor ==
//                              rollout under every pin.
//
// Every TEST_CASE name starts with "W1-1 " (the integrator's filter: -tc='W1-1*').
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/MulliganProfile.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

const char* const kNaban      = "Naban, Dean of Iteration";
const char* const kAsEntersWz = "W1-1 Test As-Enters Wizard";   // synthetic: enters with counters + gains life

void EnsureCardsNb()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        // A Wizard with an AS-ENTERS replacement (two +1/+1 counters, CR 614.1c) AND an enter TRIGGER (gain 3 life).
        // No real card carries both; a unique name, so no decklist and no other test can meet it.
        const CardDefinition* base = CardDatabase::Instance().Lookup("Faerie Seer");
        if (base != nullptr)
        {
            const CardDefinition copy = *base;
            CardDatabase::Instance().Register(kAsEntersWz, [copy]()
            {
                CardDefinition d = copy;
                d.card.m_name = InternedName(std::string(kAsEntersWz));
                d.card.RehashName();
                d.card.m_def  = nullptr;
                d.params.etb_scry                  = 0;
                d.params.enters_with_plus_counters = 2;
                d.params.etb_self_lifegain         = 3;
                return d;
            });
        }
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefNb(const std::string& name)
{
    EnsureCardsNb();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardNb(const std::string& name, int number)
{
    Card c = DefNb(name).card;
    c.m_number = number;
    c.m_def    = nullptr;
    return c;
}

int g_nb_num = 9700;

int PutNb(GameState& s, const std::string& name, int controller = 0)
{
    Permanent p;
    p.card             = CardNb(name, g_nb_num++);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

int HandNb(GameState& s, const std::string& name)
{
    const Card c = CardNb(name, g_nb_num++);
    s.players[0].hand.push_back(c);
    return c.m_number;
}

// A main phase with the land drop used, `islands` Islands, `hand_card` in hand (6110), the library = `top` (6120..)
// then eight Mountains (6130..).
GameState BoardNb(int islands, const std::string& hand_card, const std::vector<std::string>& top)
{
    EnsureCardsNb();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < islands; ++i)
    {
        Permanent p;
        p.card             = CardNb("Island", 6101 + i);
        p.controller_index = 0;
        p.owner_index      = 0;
        s.battlefield.push_back(p);
    }
    if (!hand_card.empty()) { s.players[0].hand.push_back(CardNb(hand_card, 6110)); }
    for (std::size_t i = 0; i < top.size(); ++i)
    { s.players[0].library.push_back(CardNb(top[i], 6120 + static_cast<int>(i))); }
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(CardNb("Mountain", 6130 + i)); }
    return s;
}

void ResolveStackNb(GameState& s)
{
    while (!s.stack.empty())
    {
        const StackEntry e = s.stack.back();
        s.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(s, e, *d); }
    }
}

const Action* ActNb(const TurnSolver::Plan& p, Action::Kind k, const std::string& name)
{
    for (const Action& a : p.actions) { if (a.kind == k && a.card_name.str() == name) { return &a; } }
    return nullptr;
}

// Rollout (TurnSolver::ApplyPlan) and executor (AIEngine::TakeTurn on the committed plan) from `initial`.
std::pair<GameState, GameState> PlayBothWorldsNb(const GameState& initial, const TurnSolver::Plan& p)
{
    GameState roll = initial;
    TurnSolver::ApplyPlan(roll, p, true);
    GameState exec = initial;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    eng.TakeTurn(exec, true, ResolveStackNb);
    return { roll, exec };
}

std::vector<int> LibraryNumbersNb(const GameState& s)
{
    std::vector<int> v;
    for (const Card& c : s.players[0].library) { v.push_back(c.m_number); }
    return v;
}

std::multiset<int> HandNumbersNb(const GameState& s)
{
    std::multiset<int> h;
    for (const Card& c : s.players[0].hand) { h.insert(c.m_number); }
    return h;
}

std::vector<std::string> HandNamesNb(const GameState& s)
{
    std::vector<std::string> v;
    for (const Card& c : s.players[0].hand) { v.push_back(c.m_name.str()); }
    std::sort(v.begin(), v.end());
    return v;
}

std::vector<std::string> BattlefieldNamesNb(const GameState& s)
{
    std::vector<std::string> v;
    for (const Permanent& p : s.battlefield) { v.push_back(p.card.m_name.str() + (p.is_token ? "#t" : "")); }
    std::sort(v.begin(), v.end());
    return v;
}

int BirdsNb(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.is_token && p.controller_index == 0 && p.card.HasKeyword(Keyword::Flying) && p.card.m_power == 1) { ++n; }
    }
    return n;
}

int SlotOfNb(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// The full enter cascade of a permanent already pushed onto the battlefield (as CreateTokenCopyOfSpellEntering does).
void EnterNb(GameState& s, int number, int controller = 0)
{
    int slot = SlotOfNb(s, number);
    REQUIRE(slot >= 0);
    FireEtbWatchers(s, controller, slot);
    slot = SlotOfNb(s, number);
    REQUIRE(slot >= 0);
    FireOwnEtbTriggers(s, controller, slot);
}

int PlusCountersNb(const Permanent& p)
{
    int n = 0;
    for (const Counter& c : p.counters) { if (c.type == Counter::Type::PlusOnePlusOne) { n += c.count; } }
    return n;
}

// Resolve a creature spell (already removed from the hand) through the executor's EffectHandler, chosen_x on the entry.
void ExecResolveNb(GameState& s, const std::string& name, int num, int chosen_x)
{
    const CardDefinition& def = DefNb(name);
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = def.card;
    e.source.m_number  = num;
    e.controller_index = 0;
    e.chosen_x         = chosen_x;
    EffectHandler::Resolve(s, e, def);
}

}   // namespace

// =====================================================================================================================
// Naban: who is doubled
// =====================================================================================================================

TEST_CASE("W1-1 Naban: the card data, and EtbTriggerReps counts only our Wizards entering under our Naban")
{
    const CardDefinition& nb = DefNb(kNaban);
    CHECK(nb.params.etb_trigger_doubler_subtype == "Wizard");
    CHECK(nb.card.HasSupertype(Supertype::Legendary));
    CHECK(nb.card.m_power == 2);
    CHECK(nb.card.m_toughness == 1);

    GameState s = BoardNb(0, "", {});
    const int seer  = PutNb(s, "Faerie Seer");
    const int coatl = PutNb(s, "Ice-Fang Coatl");
    const int opp   = PutNb(s, "Faerie Seer", /*controller=*/1);
    auto reps = [&](int number, int controller)
    { return EtbTriggerReps(s, controller, s.battlefield[static_cast<std::size_t>(SlotOfNb(s, number))]); };
    CHECK(reps(seer, 0) == 1);   // no Naban yet
    PutNb(s, kNaban);
    CHECK(reps(seer, 0) == 2);    // a Wizard we control
    CHECK(reps(coatl, 0) == 1);   // a Snake: not a Wizard
    CHECK(reps(opp, 1) == 1);     // the opponent's Wizard: Naban says "a Wizard YOU control"
    // An opponent's Naban does not double our Wizard.
    GameState t = BoardNb(0, "", {});
    const int seer2 = PutNb(t, "Faerie Seer");
    PutNb(t, kNaban, /*controller=*/1);
    CHECK(EtbTriggerReps(t, 0, t.battlefield[static_cast<std::size_t>(SlotOfNb(t, seer2))]) == 1);
    // The deck-stamp gate: a clear bit proves no doubler exists (one bool test per enter for every other deck).
    s.deck_has_etb_doubler = false;
    CHECK(reps(seer, 0) == 1);
}

TEST_CASE("W1-1 Naban: a non-Wizard's enter trigger is not doubled; a Wizard's is")
{
    // Ice-Fang Coatl (a Snake, etb_self_draw 1) under Naban draws ONE card.
    {
        GameState s = BoardNb(0, "", { "Counterspell", "Browbeat" });
        PutNb(s, kNaban);
        const int coatl = PutNb(s, "Ice-Fang Coatl");
        EnterNb(s, coatl);
        CHECK(s.players[0].hand.size() == 1);
    }
    // Serum Visionary (a Wizard: draw a card, then scry 2) under Naban draws TWO (and scries twice).
    {
        GameState s = BoardNb(0, "", { "Counterspell", "Browbeat" });
        const std::size_t lib0 = s.players[0].library.size();
        PutNb(s, kNaban);
        const int vis = PutNb(s, "Serum Visionary");
        EnterNb(s, vis);
        CHECK(s.players[0].hand.size() == 2);
        CHECK(s.players[0].library.size() == lib0 - 2);
    }
    // And without Naban, once.
    {
        GameState s = BoardNb(0, "", { "Counterspell", "Browbeat" });
        const int vis = PutNb(s, "Serum Visionary");
        EnterNb(s, vis);
        CHECK(s.players[0].hand.size() == 1);
    }
}

TEST_CASE("W1-1 Naban: an \"as enters\" replacement is not doubled; the same Wizard's enter trigger is")
{
    const CardDefinition& wz = DefNb(kAsEntersWz);
    REQUIRE(wz.params.enters_with_plus_counters == 2);
    REQUIRE(wz.params.etb_self_lifegain == 3);
    REQUIRE(CardHasSubtype(wz.card, "Wizard"));
    for (const bool naban : { false, true })
    {
        INFO("naban ", naban);
        GameState s = BoardNb(0, "", {});
        if (naban) { PutNb(s, kNaban); }
        const int w = PutNb(s, kAsEntersWz);
        EnterNb(s, w);
        const int slot = SlotOfNb(s, w);
        REQUIRE(slot >= 0);
        CHECK(PlusCountersNb(s.battlefield[static_cast<std::size_t>(slot)]) == 2);   // CR 614: never doubled
        CHECK(s.players[0].life == (naban ? 26 : 23));                               // the trigger: twice under Naban
    }
}

TEST_CASE("W1-1 Naban: the deck stamp's self-guard list holds every unrepeated own-ETB trigger, never a replacement")
{
    CHECK(NabanUnrepeatedEtbTrigger(DefNb("Faerie Seer").params) == nullptr);
    CHECK(NabanUnrepeatedEtbTrigger(DefNb("Serum Visionary").params) == nullptr);
    CHECK(NabanUnrepeatedEtbTrigger(DefNb("Sea Gate Oracle").params) == nullptr);
    CHECK(NabanUnrepeatedEtbTrigger(DefNb("Aether Channeler").params) == nullptr);
    CHECK(NabanUnrepeatedEtbTrigger(DefNb(kAsEntersWz).params) == nullptr);   // enters-with counters: a replacement
    CardParams p;
    p.etb_damage_any = 2;
    CHECK(NabanUnrepeatedEtbTrigger(p) != nullptr);
}

// =====================================================================================================================
// Per-instance pins: Faerie Seer's scry (two looks), Aether Channeler's modal (two modes), Sea Gate Oracle's dig
// =====================================================================================================================

TEST_CASE("W1-1 Naban + Faerie Seer: each of the two scries is its own searched digit; executor == rollout")
{
    GameState initial = BoardNb(1, "Faerie Seer", { "Browbeat", "Goblin Fireslinger", "Lightning Bolt", "Counterspell" });
    PutNb(initial, kNaban);
    std::set<int> pins;
    std::set<std::vector<int>> outcomes;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* seer = ActNb(p, Action::Kind::CastFromHand, "Faerie Seer");
        if (seer == nullptr) { continue; }
        pins.insert(seer->scry_pin);
        INFO("scry_pin ", static_cast<int>(seer->scry_pin));
        const auto [roll, exec] = PlayBothWorldsNb(initial, p);
        CHECK(SlotOfNb(roll, 6110) >= 0);
        CHECK(SlotOfNb(exec, 6110) >= 0);
        REQUIRE(roll.players[0].library.size() == initial.players[0].library.size());
        CHECK(LibraryNumbersNb(roll) == LibraryNumbersNb(exec));
        CHECK(HandNumbersNb(roll) == HandNumbersNb(exec));
        outcomes.insert(LibraryNumbersNb(roll));
    }
    // Digit radix 5 (a scry 2's five dispositions), digit 0 = the first scry, digit 1 = Naban's: the base plus the 24
    // other (first, second) pairs. Without the doubling (or without the per-instance pin) only {-1, 1..4} exist.
    std::set<int> want{ -1 };
    for (int v = 1; v < 25; ++v) { want.insert(v); }
    CHECK(pins == want);
    // The second scry really chooses: far more than the five one-scry layouts.
    CHECK(outcomes.size() >= 10);
}

TEST_CASE("W1-1 Naban + Aether Channeler: each instance's mode is its own searched digit; executor == rollout")
{
    const CardParams& cp = DefNb("Aether Channeler").params;
    REQUIRE(cp.etb_modal_modes.size() == 3);
    REQUIRE(EtbModalPinRadix(cp) == 4);
    GameState s = BoardNb(3, "Aether Channeler", { "Counterspell", "Browbeat", "Lightning Bolt" });
    PutNb(s, kNaban);   // also the other nonland permanent that makes the bounce mode legal
    std::set<int> xs;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = ActNb(p, Action::Kind::CastFromHand, "Aether Channeler");
        if (a == nullptr || p.actions.size() != 1 || p.cast_trigger_target_choice >= 0 || p.bp_choice >= 0) { continue; }
        xs.insert(a->chosen_x);
        INFO("chosen_x ", a->chosen_x);
        const int m0 = EtbPinDigit(a->chosen_x, 4, 0);
        const int m1 = EtbPinDigit(a->chosen_x, 4, 1);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState ex = s;
        const int num = ex.players[0].hand.back().m_number;
        ex.players[0].hand.pop_back();
        ExecResolveNb(ex, "Aether Channeler", num, a->chosen_x);
        CHECK(HandNamesNb(roll) == HandNamesNb(ex));
        CHECK(BattlefieldNamesNb(roll) == BattlefieldNamesNb(ex));
        CHECK(LibraryNumbersNb(roll) == LibraryNumbersNb(ex));
        if (m0 != 2 && m1 != 2)   // no bounce: the two instances' tokens and draws are exactly the digits'
        {
            const int birds = (m0 == 1 ? 1 : 0) + (m1 == 1 ? 1 : 0);
            const int draws = (m0 == 3 ? 1 : 0) + (m1 == 3 ? 1 : 0);
            CHECK(BirdsNb(roll) == birds);
            CHECK(BirdsNb(ex) == birds);
            CHECK(static_cast<int>(ex.players[0].hand.size()) == draws);
        }
    }
    // Every (first, second) pair of the three legal modes: m0 + 4 * m1. Without the per-instance pin the repeat would
    // take the provider's mode and only {1, 2, 3} would be fanned.
    CHECK(xs == std::set<int>{ 5, 6, 7, 9, 10, 11, 13, 14, 15 });
}

TEST_CASE("W1-1 Naban + Sea Gate Oracle: two digs, each pick a queue entry of the plan's pin; executor == rollout")
{
    GameState s = BoardNb(3, "Sea Gate Oracle", { "Counterspell", "Llanowar Elves", "Lightning Bolt", "Browbeat" });
    PutNb(s, kNaban);
    std::set<int> pins;
    std::set<std::vector<std::string>> hands;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (ActNb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") == nullptr) { continue; }
        pins.insert(p.etbdig_choice);
        INFO("etbdig_choice ", p.etbdig_choice);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, p, true);
        GameState ex = s;
        const int num = ex.players[0].hand.back().m_number;
        ex.players[0].hand.pop_back();
        {
            ScriptedEtbDig k(p.etbdig_choice);
            ExecResolveNb(ex, "Sea Gate Oracle", num, 0);
        }
        CHECK(ex.players[0].hand.size() == 2);   // two digs, one card each
        CHECK(HandNamesNb(roll) == HandNamesNb(ex));
        CHECK(LibraryNumbersNb(roll) == LibraryNumbersNb(ex));
        hands.insert(HandNamesNb(ex));
    }
    // The queue: (first, second) = (1, 0) -> 1 | 1 << 8, (0, 1) -> 0 | 2 << 8, (1, 1) -> 1 | 2 << 8; the base -1.
    CHECK(pins == std::set<int>{ -1, 257, 512, 513 });
    CHECK(hands.size() == 4);   // every pair reaches its own hand
}

TEST_CASE("W1-1 per-instance pin carriers: digit / group decode and the etb-dig queue round trip")
{
    // A one-instance value is digit 0 alone, unchanged (every deck without Naban / Archmage).
    CHECK(EtbPinDigit(3, 5, 0) == 3);
    CHECK(EtbPinDigit(-1, 5, 0) == -1);
    CHECK(EtbPinDigit(3 + 5 * 4, 5, 1) == 4);
    CHECK(EtbPinGroup(-1, 5, 1) == -1);
    CHECK(EtbPinGroup(7, 5, 0) == 7);
    CHECK(EtbPinGroup(2 + 25 * 3, 5, 1) == 3);   // group 1 starts at digit kEtbInstMaxReps
    CHECK(OwnEtbLookRadix(DefNb("Faerie Seer").params) == 5);
    CHECK(OwnEtbLookRadix(DefNb("Sage of Epityr").params) == 24);
    // A card with no look radix keeps the raw value on its first instance.
    CHECK(EtbLookPinDigitOf(DefNb("Island").params, 9, 0) == 9);
    CHECK(EtbLookPinDigitOf(DefNb("Island").params, 9, 1) == -1);
    // The dig queue: a one-pick value leaves exactly the old "consumed" -1 behind.
    CHECK(EtbDigPinPack({ 0 }) == -1);
    CHECK(EtbDigPinPack({ 1 }) == 1);
    {
        ScriptedEtbDig k(1);
        CHECK(TakeEtbDigPin() == 1);
        CHECK(TakeEtbDigPin() == -1);
    }
    {
        ScriptedEtbDig k(EtbDigPinPack({ 0, 1, 0, 2 }));
        CHECK(TakeEtbDigPin() == 0);
        CHECK(TakeEtbDigPin() == 1);
        CHECK(TakeEtbDigPin() == 0);
        CHECK(TakeEtbDigPin() == 2);
        CHECK(TakeEtbDigPin() == -1);
    }
}

// =====================================================================================================================
// Archmage of Echoes: the token copy's own ETB look is searched (it enters before the spell resolves)
// =====================================================================================================================

TEST_CASE("W1-1 Archmage of Echoes: the token copy's ETB scry is pinned from the CAST; executor == rollout")
{
    GameState initial = BoardNb(1, "Faerie Seer", { "Browbeat", "Goblin Fireslinger", "Lightning Bolt", "Counterspell" });
    PutNb(initial, "Archmage of Echoes");
    std::set<int> pins;
    std::set<std::vector<int>> outcomes;
    for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
    {
        const Action* seer = ActNb(p, Action::Kind::CastFromHand, "Faerie Seer");
        if (seer == nullptr) { continue; }
        pins.insert(seer->scry_pin);
        INFO("scry_pin ", static_cast<int>(seer->scry_pin));
        const auto [roll, exec] = PlayBothWorldsNb(initial, p);
        CHECK(BattlefieldNamesNb(roll) == BattlefieldNamesNb(exec));
        int copies = 0;
        for (const Permanent& q : roll.battlefield) { if (q.is_token && q.card.m_name.str() == "Faerie Seer") { ++copies; } }
        CHECK(copies == 1);
        CHECK(LibraryNumbersNb(roll) == LibraryNumbersNb(exec));
        CHECK(HandNumbersNb(roll) == HandNumbersNb(exec));
        outcomes.insert(LibraryNumbersNb(roll));
    }
    // The spell's look is digit 0, the copy's is group 1 (digit kEtbInstMaxReps = 2, i.e. x25): every (spell, copy)
    // pair but the base. Without the copy's pin its scry would be the provider's at every node: {-1, 1..4} only.
    std::set<int> want{ -1 };
    for (int a = 0; a < 5; ++a)
    {
        for (int b = 0; b < 5; ++b) { if (a != 0 || b != 0) { want.insert(a + 25 * b); } }
    }
    CHECK(pins == want);
    CHECK(outcomes.size() >= 10);
}

TEST_CASE("W1-1 Archmage of Echoes: CreateTokenCopyOfSpellEntering reads its group's look digit from the cast scope")
{
    // Library top: two nonlands. The copy's digit 1 = "both to the bottom" (EnumerateTopDispositions' {} after the
    // provider's candidate 0); without a scope the copy keeps both on top (the provider).
    for (const bool scoped : { false, true })
    {
        INFO("scoped ", scoped);
        GameState s = BoardNb(0, "", { "Browbeat", "Goblin Fireslinger" });
        PutNb(s, "Archmage of Echoes");
        const CardDefinition& seer = DefNb("Faerie Seer");
        {
            const CastCopyEtbPinScope ccp(scoped ? &seer : nullptr, /*look=*/0 + 25 * 1, /*kx=*/-1);
            FireOnCastTriggers(s, seer, 1);
        }
        const auto lib = LibraryNumbersNb(s);
        REQUIRE(lib.size() == 10);
        if (scoped)
        {
            CHECK(lib[0] == 6130);
            CHECK(lib[8] == 6120);
            CHECK(lib[9] == 6121);
        }
        else
        {
            CHECK(lib[0] == 6120);
            CHECK(lib[1] == 6121);
        }
    }
}

// =====================================================================================================================
// Byte-identity guard: a deck without Naban / Archmage fans exactly what it always did
// =====================================================================================================================

TEST_CASE("W1-1 per-instance pins: without Naban or Archmage every fan is the one-instance fan")
{
    {
        const GameState initial = BoardNb(1, "Faerie Seer", { "Browbeat", "Goblin Fireslinger" });
        std::set<int> pins;
        for (const auto& p : TurnSolver::EnumerateMainPlans(initial, true))
        {
            const Action* seer = ActNb(p, Action::Kind::CastFromHand, "Faerie Seer");
            if (seer != nullptr) { pins.insert(seer->scry_pin); }
        }
        CHECK(pins == std::set<int>{ -1, 1, 2, 3, 4 });
    }
    {
        GameState s = BoardNb(3, "Aether Channeler", { "Counterspell" });
        PutNb(s, "Sea Gate Oracle");
        std::set<int> xs;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const Action* a = ActNb(p, Action::Kind::CastFromHand, "Aether Channeler");
            if (a == nullptr || p.actions.size() != 1 || p.cast_trigger_target_choice >= 0 || p.bp_choice >= 0) { continue; }
            xs.insert(a->chosen_x);
        }
        CHECK(xs == std::set<int>{ 1, 2, 3 });
    }
    {
        GameState s = BoardNb(3, "Sea Gate Oracle", { "Counterspell", "Llanowar Elves" });
        std::set<int> pins;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (ActNb(p, Action::Kind::CastFromHand, "Sea Gate Oracle") != nullptr) { pins.insert(p.etbdig_choice); }
        }
        CHECK(pins == std::set<int>{ -1, 1 });
    }
    // A Naban in the deck list but stamped off (the gate): one instance, even with Naban on the battlefield.
    {
        GameState s = BoardNb(0, "", { "Counterspell", "Browbeat" });
        s.deck_has_etb_doubler = false;
        PutNb(s, kNaban);
        const int vis = PutNb(s, "Serum Visionary");
        EnterNb(s, vis);
        CHECK(s.players[0].hand.size() == 1);
    }
}

// THE FAN CAP IS A PRICE, NOT A CUT (parent's ruling on W1-1 handoff Q3, 2026-12-24; CLAUDE.md completeness rule).
// Past kEtbInstFanCap (128) per-instance combinations, a finite budget admits each instance alone first, then the joint
// deviations one priced unit at a time while the budget lasts; no budget (or Unlimited) emits the full cross product.
std::vector<std::vector<int>> EtbInstanceTuplesForTest(const std::vector<int>& w, SearchBudget* budget);   // TurnSolver.cpp

TEST_CASE("W1-1 per-instance pins: the 128 fan cap is budget-staged -- full cross product at unlimited budget")
{
    const std::vector<int> w = { 3, 3, 3, 3, 3 };   // 243 combinations: past the cap
    auto singles_first = [](const std::vector<std::vector<int>>& out, std::size_t n_single)
    {
        for (std::size_t i = 0; i < n_single && i < out.size(); ++i)
        {
            int nz = 0;
            for (int x : out[i]) { if (x != 0) { ++nz; } }
            if (nz != 1) { return false; }
        }
        return true;
    };
    // Unlimited (no budget, and an Unlimited object): every non-zero tuple, each exactly once.
    const auto full = EtbInstanceTuplesForTest(w, nullptr);
    CHECK(full.size() == 242);
    CHECK(std::set<std::vector<int>>(full.begin(), full.end()).size() == 242);
    CHECK(singles_first(full, 10));
    SearchBudget unlimited;   // default: Unlimited()
    CHECK(EtbInstanceTuplesForTest(w, &unlimited).size() == 242);
    // A large finite budget admits every joint line too (monotone in budget), charging one unit per joint tuple.
    SearchBudget big(1LL << 40);
    const auto all = EtbInstanceTuplesForTest(w, &big);
    CHECK(all.size() == 242);
    CHECK(big.Used() >= 232);
    // A spent budget admits the stage-1 singles only (the old one-axis-at-a-time list: the admission order).
    SearchBudget spent(1);
    spent.Consume(5);
    const auto only_singles = EtbInstanceTuplesForTest(w, &spent);
    CHECK(only_singles.size() == 10);
    CHECK(singles_first(only_singles, 10));
    // Under the cap the budget is never read: the full product either way.
    const std::vector<int> small = { 3, 3, 3 };
    CHECK(EtbInstanceTuplesForTest(small, nullptr).size() == 26);
    CHECK(EtbInstanceTuplesForTest(small, &spent).size() == 26);
}
