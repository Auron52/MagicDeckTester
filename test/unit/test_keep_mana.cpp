// KEEP MANA (2026-12-03): mana retention (Kruphix / Horizon Stone / Omnath), the draw-step boundary, Wilderness
// Reclamation, Awakening, and the bank fold (MTG_BANK_FOLD, default ON; USER: bank "just before any untaps") --
// every cross-turn case in BOTH worlds (the rollout's SimulateEndAndStartNextTurn and the executor's end step ->
// first main) with the results compared.
#include <doctest/doctest.h>

#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"
#include "ai/TurnSolver.h"
#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "core/GameEngine.h"
#include <algorithm>

namespace
{
const CardDefinition* Def(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
    return CardDatabase::Instance().Lookup(name);
}
Card Physical(const char* name, int number)
{
    const CardDefinition* d = Def(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    c.m_def = d;
    return c;
}
Permanent OnBoard(const char* name, int number, bool tapped = false, int controller = 0)
{
    Permanent p;
    p.card = Physical(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.tapped = tapped;
    return p;
}
// A turn-2 state of ours with a library to draw from.
GameState Base()
{
    GameState s;
    s.turn_number = 2;
    // StampDeckTraits clears this for every deck without Burgeoning / Manabond; an unstamped state keeps the
    // conservative default (true), under which the fold stands down.
    s.deck_has_crossing_land_put = false;
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(Physical("Forest", 900 + i)); }
    return s;
}
struct Both { GameState rollout, executor; };
// Run `before` from our end step to the next turn's first main in both worlds.
Both CrossTurn(const GameState& before)
{
    Both b{ before, before };
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(b.rollout));
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    REQUIRE(engine.AdvanceToFirstMainForTest(b.executor));
    return b;
}
int TappedLands(const GameState& s)
{
    return static_cast<int>(std::count_if(s.battlefield.begin(), s.battlefield.end(),
                                          [](const Permanent& p) { return p.card.IsLand() && p.tapped; }));
}
const Permanent* Find(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}
}

TEST_CASE("Keep Mana: Horizon Stone converts every pool to colorless, like Kruphix")
{
    GameState s;
    s.battlefield.push_back(OnBoard("Horizon Stone", 10));
    s.floating_mana.red = 2;
    s.floating_mana.green = 1;
    s.floating_creature_mana.blue = 1;
    CrossManaBoundary(s, 0);
    CHECK(s.floating_mana.colorless == 3);
    CHECK(s.floating_mana.green == 0);
    CHECK(s.floating_creature_mana.colorless == 1);
    s.battlefield.clear();
    CrossManaBoundary(s, 0);
    CHECK(s.floating_mana.Total() == 0);
    CHECK(s.floating_creature_mana.Total() == 0);
}

TEST_CASE("Keep Mana: Omnath keeps green (and only green) across boundaries; its P/T tracks the pool")
{
    GameState s;
    s.battlefield.push_back(OnBoard("Omnath, Locus of Mana", 20));
    s.floating_mana.green = 3;
    s.floating_mana.blue = 1;
    s.floating_mana.wild = 1;
    CrossManaBoundary(s, 0);
    CHECK(s.floating_mana.green == 3);
    CHECK(s.floating_mana.Total() == 3);
    CHECK(ComputeLordBonus(s.battlefield[0].card, s, 0, false, &s.battlefield[0]) == std::make_pair(3, 3));
    // Beside a Kruphix-type converter: green stays green, the rest becomes colorless.
    s.battlefield.push_back(OnBoard("Kruphix, God of Horizons", 21));
    s.floating_mana.red = 2;
    s.floating_creature_mana.green = 1;
    CrossManaBoundary(s, 0);
    CHECK(s.floating_mana.green == 3);
    CHECK(s.floating_mana.colorless == 2);
    CHECK(s.floating_creature_mana.green == 1);
    CHECK(ComputeLordBonus(s.battlefield[0].card, s, 0, false, &s.battlefield[0]) == std::make_pair(4, 4));
    // An opponent's creature reads none of our pool.
    CHECK(ComputeLordBonus(s.battlefield[0].card, s, 1, false, &s.battlefield[0]) == std::make_pair(0, 0));
}

TEST_CASE("Keep Mana: Kruphix-banked mana survives the draw step into main 1 in both worlds (the pre-untap fold)")
{
    GameState before = Base();
    before.battlefield.push_back(OnBoard("Kruphix, God of Horizons", 30));
    before.battlefield.push_back(OnBoard("Forest", 31));                 // untapped: banked just before our untap
    before.battlefield.push_back(OnBoard("Forest", 32, /*tapped=*/true));
    before.floating_mana.green = 2;                                       // left over this turn
    const Both b = CrossTurn(before);
    for (const GameState* s : { &b.rollout, &b.executor })
    {
        CHECK(s->floating_mana.colorless == 3);
        CHECK(s->floating_mana.Total() == 3);
        CHECK(TappedLands(*s) == 0);                                      // our untap step untapped both
    }
}

TEST_CASE("Keep Mana: Wilderness Reclamation untaps at our end step and the fold banks before each untap")
{
    GameState before = Base();
    before.battlefield.push_back(OnBoard("Horizon Stone", 40));
    before.battlefield.push_back(OnBoard("Wilderness Reclamation", 41));
    before.battlefield.push_back(OnBoard("Wilderness Reclamation", 42));
    before.battlefield.push_back(OnBoard("Forest", 43));
    for (int i = 0; i < 3; ++i) { before.battlefield.push_back(OnBoard("Forest", 44 + i, /*tapped=*/true)); }
    const Both b = CrossTurn(before);
    // 1 (the untapped Forest, before the first Reclamation) + 4 (before the second) + 4 (before our untap step).
    CHECK(b.rollout.floating_mana.colorless == 9);
    CHECK(b.executor.floating_mana.colorless == 9);
    CHECK(b.rollout.floating_mana == b.executor.floating_mana);
}

TEST_CASE("Keep Mana: Reclamation without a retention permanent untaps and banks nothing")
{
    GameState before = Base();
    before.battlefield.push_back(OnBoard("Wilderness Reclamation", 50));
    for (int i = 0; i < 3; ++i) { before.battlefield.push_back(OnBoard("Forest", 51 + i, /*tapped=*/true)); }
    GameState s = before;
    PerformEndStepUntapAndBank(s);
    CHECK(TappedLands(s) == 0);
    CHECK(s.floating_mana.Total() == 0);
    // No Reclamation, no retainer: the end-step hook touches nothing at all.
    GameState plain = Base();
    plain.battlefield.push_back(OnBoard("Forest", 55, /*tapped=*/true));
    plain.battlefield.push_back(OnBoard("Forest", 56));
    GameState q = plain;
    PerformEndStepUntapAndBank(q);
    PerformUpkeepUntapAll(q, true);
    PerformPreUntapBank(q);
    PerformPreCombatGreenBank(q);
    CHECK(TappedLands(q) == 1);
    CHECK(q.floating_mana.Total() == 0);
    CHECK(BankFoldTapAll(q, false, false) == 0);
    const Both b = CrossTurn(plain);
    CHECK(b.rollout.floating_mana.Total() == 0);
    CHECK(b.executor.floating_mana.Total() == 0);
}

TEST_CASE("Keep Mana: Awakening banks-then-untaps at both upkeeps -- the opponent's is skipped on an extra turn")
{
    GameState before = Base();
    before.battlefield.push_back(OnBoard("Horizon Stone", 60));
    before.battlefield.push_back(OnBoard("Awakening", 61));
    for (int i = 0; i < 3; ++i) { before.battlefield.push_back(OnBoard("Forest", 62 + i, /*tapped=*/true)); }
    // Opponent's upkeep: bank (nothing untapped) then untap 3. Before our untap step: bank 3. Our upkeep: our
    // untap step untapped them, so Awakening's bank-then-untap taps them once more: 3. Total 6, lands untapped.
    const Both b = CrossTurn(before);
    CHECK(b.rollout.floating_mana.colorless == 6);
    CHECK(b.executor.floating_mana.colorless == 6);
    CHECK(TappedLands(b.rollout) == 0);
    CHECK(TappedLands(b.executor) == 0);

    GameState extra = before;
    extra.pending_extra_turns = 1;   // our extra turn next: the opponent takes no turn, so no upkeep of theirs
    const Both e = CrossTurn(extra);
    CHECK(e.rollout.floating_mana.colorless == 3);   // our upkeep's Awakening only
    CHECK(e.executor.floating_mana.colorless == 3);
}

TEST_CASE("Keep Mana: with Omnath alone the fold taps only green sources, choosing the {G} face")
{
    GameState s = Base();
    s.battlefield.push_back(OnBoard("Omnath, Locus of Mana", 70));
    s.battlefield.push_back(OnBoard("Forest", 71));
    s.battlefield.push_back(OnBoard("Breeding Pool", 72));
    s.battlefield.push_back(OnBoard("Myriad Landscape", 73));   // {C} only: nothing of it would survive
    CHECK(BankFoldTapAll(s, false, false) == 2);
    CHECK(s.floating_mana.green == 2);
    CHECK_FALSE(Find(s, 73)->tapped);
    CrossManaBoundary(s, 0);
    CHECK(s.floating_mana.green == 2);
}

TEST_CASE("Keep Mana: the pre-combat green fold feeds Omnath, never tapping creatures; a main 2 holds only a needed split-tap land")
{
    GameState s = Base();
    s.battlefield.push_back(OnBoard("Omnath, Locus of Mana", 80));
    s.battlefield.push_back(OnBoard("Forest", 81));
    s.battlefield.push_back(OnBoard("Simic Growth Chamber", 82));   // {G}{U} bundle: G kept, U lost at the boundary
    // A main 2 is coming (uses_second_main here; human / claude-play take the same branch through HumanPlayActive).
    // USER 2026-12-05: every {G} source banks as {G} -- Breeding Pool included -- and the split-tap Chamber is held
    // only when the attack is not lethal AND main 2 would pay something with it held and not with it banked.
    s.uses_second_main = true;
    GameState two = s;
    two.battlefield.push_back(OnBoard("Breeding Pool", 83));          // {G}/{U}: banks as {G} (USER ruling)
    two.battlefield.push_back(OnBoard("Boseiju, Who Endures", 84));   // {G} only, no other ability: banked
    {
        // Nothing in hand for main 2: the Chamber banks too (its {U} empties).
        GameState g = two;
        PerformPreCombatGreenBank(g);
        CHECK(g.floating_mana.green == 4);
        CHECK(g.floating_mana.blue == 1);
        CHECK(Find(g, 81)->tapped);
        CHECK(Find(g, 82)->tapped);
        CHECK(Find(g, 83)->tapped);
        CHECK(Find(g, 84)->tapped);
        CHECK_FALSE(Find(g, 80)->tapped);
        CrossManaBoundary(g, 0);   // main 1 -> combat -> main 2: only the green rides through
        CrossManaBoundary(g, 0);
        CHECK(g.floating_mana.green == 4);
        CHECK(g.floating_mana.Total() == 4);
    }
    {
        // Kruphix {3}{G}{U} in hand: held, main 2 has 3 {G} retained + the Chamber's {G}{U} = payable; banked, 4 {G}
        // and no {U} = not. Not lethal (Omnath 1 + 4 < 20). So the Chamber is held; the Pool still banks.
        GameState g = two;
        g.players[0].hand.push_back(Physical("Kruphix, God of Horizons", 85));
        PerformPreCombatGreenBank(g);
        CHECK(g.floating_mana.green == 3);
        CHECK(g.floating_mana.Total() == 3);
        CHECK(Find(g, 83)->tapped);
        CHECK_FALSE(Find(g, 82)->tapped);
    }
    s.uses_second_main = false;
    PerformPreCombatGreenBank(s);
    CHECK(s.floating_mana.green == 2);
    CHECK(s.floating_mana.blue == 1);
    CrossManaBoundary(s, 0);   // main 1 -> combat
    CHECK(s.floating_mana.green == 2);
    CHECK(s.floating_mana.Total() == 2);
    const Permanent& om = *Find(s, 80);
    CHECK(ComputeLordBonus(om.card, s, 0, false, &om) == std::make_pair(2, 2));
}

TEST_CASE("Keep Mana: under the fold the BankManaTap menu is gone (USER: no per-land banking choice)")
{
    GameState s = Base();
    s.battlefield.push_back(OnBoard("Kruphix, God of Horizons", 90));
    s.battlefield.push_back(OnBoard("Forest", 91));
    auto banks = [](const GameState& g) {
        const auto acts = TurnSolver::CollectActionsForTest(g, true);
        return std::count_if(acts.begin(), acts.end(),
                             [](const Action& a) { return a.kind == Action::Kind::BankManaTap; });
    };
    CHECK(banks(s) == 0);
    CHECK_FALSE(BankManaTapMenuOffered(s));
    // Even with a Karoo in hand (bank-then-bounce is the one known line the menu could find), per the USER ruling.
    s.players[0].hand.push_back(Physical("Simic Growth Chamber", 92));
    CHECK_FALSE(BankManaTapMenuOffered(s));
    CHECK(banks(s) == 0);
}

TEST_CASE("Keep Mana: the Emrakul extra-turn chain banks identically when the next turn is ours (both worlds)")
{
    // Kruphix + Wilderness Reclamation + Awakening + N untapped Forests, end of our turn.
    const int N = 4;
    GameState before = Base();
    before.battlefield.push_back(OnBoard("Kruphix, God of Horizons", 100));
    before.battlefield.push_back(OnBoard("Wilderness Reclamation", 101));
    before.battlefield.push_back(OnBoard("Awakening", 102));
    for (int i = 0; i < N; ++i) { before.battlefield.push_back(OnBoard("Forest", 110 + i)); }
    // Next turn is our EXTRA turn: bank before Reclamation's untap (N), before the extra turn's untap step (N),
    // before Awakening's untap at the extra turn's upkeep (N) -- no opponent upkeep in between.
    GameState extra = before;
    extra.pending_extra_turns = 1;
    const Both e = CrossTurn(extra);
    CHECK(e.rollout.floating_mana.colorless == 3 * N);
    CHECK(e.executor.floating_mana.colorless == 3 * N);
    CHECK(e.rollout.floating_mana == e.executor.floating_mana);
    CHECK(TappedLands(e.rollout) == 0);
    CHECK(TappedLands(e.executor) == 0);
    CHECK(e.executor.turn_number == e.rollout.turn_number);
    // A regular turn adds the opponent's upkeep Awakening (bank N before it untaps): 4N.
    const Both r = CrossTurn(before);
    CHECK(r.rollout.floating_mana.colorless == 4 * N);
    CHECK(r.executor.floating_mana.colorless == 4 * N);
}
