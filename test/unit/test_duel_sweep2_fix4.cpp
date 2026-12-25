// DUEL CLAUDE-PLAY SWEEP 2, fix package 4: the adversarial review of the sweep-2 fixes.
//   1. Phantasmal Image's "becomes the target" sacrifice happens when the targeting spell is CAST, not when it resolves:
//      a countered Bolt at an Image still sacrifices it (SpellTargetsBecomeTargets at the stack; Option::target_numbers
//      for a duel response, run before the active side's answer).
//   2. A ResolveDirectDamage spell whose every target is gone does not resolve its riders (CR 608.2b).
//   3. A fizzled Chain Lightning copy reports that it did not resolve (opresp::t_chain_copy_resolved), so the window
//      passes the chain to nobody.
//   4. An Image's copy of a creature cast EARLIER in the same plan is a searched pin (CopyEntrantSameLineEntrants); the
//      unpinned copy-at-resolution variant is gone from the search.
//   7. A discard forced on the NON-active player ranks that player's own hand.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const CardDefinition& F4Def(const std::string& name)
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
Card F4Card(const std::string& name, int number)
{
    Card c = F4Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& F4Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = F4Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
// A creature that entered as a Phantasmal Image copy of `copied`.
Permanent& F4Image(GameState& s, const std::string& copied, int number, int controller)
{
    Permanent& p = F4Put(s, copied, number, controller);
    p.card.m_subtypes.push_back("Illusion");
    p.copy_printed_name = F4Def("Phantasmal Image").card.m_name;
    return p;
}
const Permanent* F4Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool F4InGraveyard(const GameState& s, int player, int number)
{
    const auto& gy = s.players[static_cast<std::size_t>(player)].graveyard;
    return std::any_of(gy.begin(), gy.end(), [number](const Card& c) { return c.m_number == number; });
}
GameState F4Fresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    return s;
}
}  // namespace

TEST_CASE("Sweep 2 fix 4 (1): a Bolt at an Image sacrifices it at the stack, so countering the Bolt does not save it")
{
    GameState s = F4Fresh();
    F4Image(s, "Lord of Atlantis", 70, /*controller=*/1);
    F4Put(s, "Silvergill Adept", 71, 1);
    const CardDefinition& bolt = F4Def("Lightning Bolt");
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = F4Card("Lightning Bolt", 5);
    e.controller_index = 0;
    FixedBurnPin pin;
    pin.first = 70;
    e.tutor_target = WithFixedBurnPin(std::string(), pin);
    REQUIRE(FixedTargetedBurn(bolt));

    // The commit-time point (GameEngine::ResolveStack runs it before the after-cast window / counter injection).
    SpellTargetsBecomeTargets(s, e, bolt);
    CHECK(F4Find(s, 70) == nullptr);            // sacrificed by its own trigger
    CHECK(F4InGraveyard(s, 1, 70));
    CHECK(F4Find(s, 71) != nullptr);            // nothing else touched
    FixedBurnPin after;
    REQUIRE(DecodeFixedBurnPin(e.tutor_target, after));
    CHECK(after.first == -3);                   // the target slot is illegal now (CR 608.2b)
    // The Bolt is then COUNTERED: it never resolves, and the Image stays in the graveyard. Had it resolved, it fizzles
    // for that target: nobody takes damage.
    const int life1 = s.players[1].life;
    StackEntry resolved = e;
    (void)EffectHandler::Resolve(s, resolved, bolt);
    CHECK(s.players[1].life == life1);
    CHECK(F4Find(s, 71) != nullptr);

    // An index target is re-found by card number after the sacrifice shifts the battlefield.
    GameState t = F4Fresh();
    F4Image(t, "Lord of Atlantis", 80, 1);
    F4Put(t, "Silvergill Adept", 81, 1);
    StackEntry sink;
    sink.type = StackEntry::EntryType::Spell;
    sink.source = F4Card("Sink into Stupor", 6);
    sink.controller_index = 0;
    Target a; a.type = Target::Type::Permanent; a.permanent_index = 0;   // the Image
    Target b; b.type = Target::Type::Permanent; b.permanent_index = 1;   // the Adept
    sink.targets = { a, b };
    SpellTargetsBecomeTargets(t, sink, F4Def("Sink into Stupor"));
    CHECK(F4Find(t, 80) == nullptr);
    CHECK(sink.targets[0].permanent_index == -1);
    REQUIRE(sink.targets[1].permanent_index >= 0);
    CHECK(t.battlefield[static_cast<std::size_t>(sink.targets[1].permanent_index)].card.m_number == 81);
}

TEST_CASE("Sweep 2 fix 4 (2): an unpinned direct-damage spell whose only target is gone resolves none of its riders")
{
    const CardDefinition& helix = F4Def("Lightning Helix");
    REQUIRE(helix.params.cast_lifegain > 0);
    auto run = [&](bool target_gone) -> GameState
    {
        GameState s = F4Fresh();
        F4Put(s, "Silvergill Adept", 90, 1);
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = F4Card("Lightning Helix", 7);
        e.controller_index = 0;
        Target t; t.type = Target::Type::Permanent; t.permanent_index = target_gone ? -1 : 0;
        e.targets = { t };   // no fixed-burn pin: the StackEntry::targets path
        (void)EffectHandler::Resolve(s, e, helix);
        return s;
    };
    const GameState gone = run(true);
    CHECK(gone.players[0].life == gamesetup::StartingLife());   // no lifegain rider (CR 608.2b)
    CHECK(F4InGraveyard(gone, 0, 7));                          // the spell still goes to the graveyard
    const GameState live = run(false);
    CHECK(live.players[0].life == gamesetup::StartingLife() + helix.params.cast_lifegain);
    CHECK(DirectDamageAnyTargetLegal(live, {}));   // a spell with no target is unaffected
}

TEST_CASE("Sweep 2 fix 4 (3): a Chain Lightning copy at an Image fizzles and reports it, so it hands on no copy")
{
    const CardDefinition& chain = F4Def("Chain Lightning");
    GameState own = F4Fresh();   // the responder (Burn), player 0 in its own state
    duel::PrepareDuelState(own);
    F4Put(own, "Mountain", 60);
    F4Put(own, "Mountain", 61);
    GameState X = F4Fresh();     // the active side (Merfolk), with an Image copy
    duel::PrepareDuelState(X);
    F4Image(X, "Lord of Atlantis", 50, 0);
    duel::Project(X, duel::Snapshot(own));
    duelresp::MenuCtx c;
    c.window = duelhook::Window::ChainCopy;
    c.active = &X;
    c.owner = &own;
    std::vector<duelresp::Option> menu;
    opresp::ChainCopyMenu(c, chain, menu);
    const duelresp::Option* at_image = nullptr;
    for (const duelresp::Option& o : menu)
    { if (std::find(o.target_numbers.begin(), o.target_numbers.end(), 50) != o.target_numbers.end()) { at_image = &o; } }
    REQUIRE(at_image != nullptr);
    CHECK(at_image->chain_hit == 0);   // it would hand the chain to the active side
    // The driver's apply: the becomes-the-target point before any answer, then the copy resolves -- and fizzles.
    GameState g = X;
    for (int n : at_image->target_numbers) { (void)PermanentBecomesTarget(g, n); }
    CHECK(F4Find(g, 50) == nullptr);
    opresp::t_chain_copy_resolved = -1;
    at_image->resolve(g);
    CHECK(opresp::t_chain_copy_resolved == 0);   // GenericWindow: y_copy_fizzled -> chain_next = -1, no copy back
    // A copy at the face resolves and reports so.
    for (const duelresp::Option& o : menu)
    {
        if (!o.target_numbers.empty()) { continue; }
        GameState h = X;
        opresp::t_chain_copy_resolved = -1;
        o.resolve(h);
        CHECK(opresp::t_chain_copy_resolved == 1);
        break;
    }
}

TEST_CASE("Sweep 2 fix 4 (4): an Image pins a creature cast earlier in the same plan; no unpinned copy is offered")
{
    static const MerfolkProvider prov;
    GameState s = F4Fresh();
    s.m_provider = &prov;
    for (int k = 0; k < 4; ++k) { F4Put(s, "Island", 300 + k); }
    s.players[0].hand.push_back(F4Card("Phantasmal Image", 13));
    s.players[0].hand.push_back(F4Card("Lord of Atlantis", 14));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(F4Card("Island", 900 + k)); }
    std::vector<int> pins;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Phantasmal Image") { continue; }
        pins.push_back(a.enchant_target);
    }
    auto has = [&](int v) { return std::find(pins.begin(), pins.end(), v) != pins.end(); };
    // W1-4 E3 (the integrated design, superseding this fix's named hand pin ec1410249): a same-plan entrant is a
    // same-line RANK pin -- CopyRankPin(0) copies the newest distinct name, the Lord cast earlier in the plan.
    CHECK(has(CopyRankPin(0)));   // the same-plan Lord
    CHECK(has(-1));    // decline
    CHECK(!has(0));    // the unpinned provider-picked copy is folded away

    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* img = nullptr;
        bool lord = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Phantasmal Image") { img = &a; }
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Lord of Atlantis") { lord = true; }
        }
        if (img == nullptr || img->enchant_target != CopyRankPin(0)) { continue; }
        GameState after = s;
        TurnSolver::ApplyPlan(after, p, /*is_pre_combat=*/true);
        const Permanent* copy = F4Find(after, 13);
        REQUIRE(copy != nullptr);
        // W1-4 E3's admission is LIBERAL by design: CopySameLineBonus gives every copy card one entrant no selected
        // action names (a land drop, a landfall token), so rank 0 is admitted even without the Lord. With no entrant the
        // rank DECLINES (enters as the printed Image: a duplicate of the -1 variant, never a pick).
        if (!lord)
        {
            CHECK(copy->copy_printed_name.empty());
            CHECK(copy->card.m_name == "Phantasmal Image");
            continue;
        }
        CHECK(copy->copy_printed_name == "Phantasmal Image");
        if (copy->card.m_name == "Lord of Atlantis") { found = true; }   // the Image followed the Lord's cast and copied it
    }
    CHECK(found);
}

TEST_CASE("Sweep 2 fix 4 (7): a discard forced on the non-active player ranks that player's own hand")
{
    GameState s = F4Fresh();
    s.active_player_index = 0;
    s.players[0].hand = { F4Card("Lightning Bolt", 20), F4Card("Mountain", 21) };
    s.players[1].hand = { F4Card("Mountain", 30), F4Card("Lightning Bolt", 31) };
    // What the ranking says for each hand when its owner is the active player.
    const std::vector<int> r0 = ResolveProvider(s).CleanupDiscardCandidates(s, nullptr);
    GameState v = s;
    v.active_player_index = 1;
    const std::vector<int> r1 = ResolveProvider(v).CleanupDiscardCandidates(v, nullptr);
    REQUIRE(!r0.empty());
    REQUIRE(!r1.empty());
    REQUIRE(r0.front() != r1.front());   // the mirrored hands make the old (active-hand) answer wrong for player 1
    CHECK(ChooseNonCleanupDiscardIndex(s, 1, "test") == r1.front());
    CHECK(ChooseNonCleanupDiscardIndex(s, 0, "test") == r0.front());   // the active path is unchanged
}
