// DUEL CLAUDE-PLAY SWEEP 2, fix package 3 (logs/duel/claude-play-sweep-2/Merfolk.md).
//   * N2: a Phantasmal Image put by Aether Vial never branched on its copy target. The search's Vial put took
//     ChooseCopyEntrantIndex(..., 0, ...) -- the provider's front candidate -- at every depth, a greedy pick inside the
//     search window. In the Stompy probe the heuristic copied Master of the Pearl Trident while a copy of the opponent's
//     Craterhoof Behemoth won on the spot. The Vial put now emits one variant per copy target plus a decline, exactly
//     as the hand cast does, and both worlds read the pin.
//   * N1: the human menu's full-order expansion offered "Master of the Pearl Trident, Silvergill Adept" with no other
//     Merfolk left in hand for the Adept's reveal; executing it cast Master only but tapped every land for both casts
//     (Waterlogged Grove's life included) and floated the rest. The ordering is no longer offered
//     (TurnSolver::RevealStrandedCasts), and an explicit-order plan never prepays for a cast it strands.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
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
const CardDefinition& F3Def(const std::string& name)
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
Card F3Card(const std::string& name, int number)
{
    Card c = F3Def(name).card;
    c.m_number = number;
    return c;
}
Permanent& F3Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false,
                 int charge = 0)
{
    Permanent p;
    p.card = F3Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    p.charge_counters = charge;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* F3Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
GameState F3Fresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 3;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    duel::PrepareDuelState(s);
    return s;
}

// The Stompy probe (Merfolk T3): Kumena's Speaker and Master of the Pearl Trident ready, Aether Vial on 2, Phantasmal
// Image in hand and NO untapped land (only the Vial can deploy it); the opponent's tapped Craterhoof Behemoth projected
// in. Copying the Hoof pumps the team by 3 and gives a hasty 8/8: 6 + 5 + 8 = 19. Copying Master makes 4 + 3 = 7.
GameState StompyProbe(int opp_life)
{
    static const MerfolkProvider prov;
    GameState stompy = F3Fresh();
    F3Put(stompy, "Craterhoof Behemoth", 40, 0, /*tapped=*/true);
    GameState mer = F3Fresh();
    mer.m_provider = &prov;
    F3Put(mer, "Kumena's Speaker", 10);
    F3Put(mer, "Master of the Pearl Trident", 11);
    F3Put(mer, "Aether Vial", 12, 0, false, /*charge=*/2);
    F3Put(mer, "Island", 300, 0, /*tapped=*/true);
    F3Put(mer, "Island", 301, 0, /*tapped=*/true);
    mer.players[0].hand.push_back(F3Card("Phantasmal Image", 13));
    for (int k = 0; k < 10; ++k) { mer.players[0].library.push_back(F3Card("Island", 900 + k)); }
    duel::Project(mer, duel::Snapshot(stompy));
    for (Permanent& p : mer.battlefield)
    { if (p.card.m_number == duel::kProjBase + 40) { p.tapped = true; } }
    mer.players[1].life = opp_life;
    return mer;
}
const Action* VialImageAction(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::ActivateVial && a.card_name.str() == "Phantasmal Image") { return &a; } }
    return nullptr;
}
}  // namespace

TEST_CASE("Duel sweep 2 N2: a Vial-put Phantasmal Image offers one put per copy target and a decline, no unpinned put")
{
    const GameState s = StompyProbe(15);
    const int hoof = duel::kProjBase + 40;
    REQUIRE(F3Find(s, hoof) != nullptr);
    std::vector<int> pins;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateVial && a.card_name.str() == "Phantasmal Image") { pins.push_back(a.enchant_target); }
    }
    auto has = [&](int v) { return std::find(pins.begin(), pins.end(), v) != pins.end(); };
    CHECK(has(hoof));   // the opponent's Craterhoof
    CHECK(has(10));     // Kumena's Speaker
    CHECK(has(11));     // Master of the Pearl Trident
    CHECK(has(-1));     // decline: enter as the printed card
    CHECK(!has(0));     // no unpinned put (sweep-2 fix 4: a same-plan entrant is a pin of its own, so it folded away)

    // Each pinned put survives the plan dedup as its own plan, and applying the Hoof one makes the Hoof.
    bool hoof_plan = false, master_plan = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* v = VialImageAction(p);
        if (v == nullptr) { continue; }
        if (v->enchant_target == 11) { master_plan = true; }
        if (v->enchant_target != hoof) { continue; }
        hoof_plan = true;
        GameState after = s;
        TurnSolver::ApplyPlan(after, p, /*is_pre_combat=*/true);
        const Permanent* copy = F3Find(after, 13);
        REQUIRE(copy != nullptr);
        CHECK(copy->controller_index == 0);
        CHECK(copy->card.m_name == "Craterhoof Behemoth");
        CHECK(copy->copy_printed_name == "Phantasmal Image");
        CHECK(F3Find(after, 12)->tapped);   // the Vial paid for it
    }
    CHECK(hoof_plan);
    CHECK(master_plan);
}

TEST_CASE("Duel sweep 2 N2: the search finds the lethal Vial-put Image copy of the opponent's Craterhoof")
{
    // What the heuristic alone would copy (the pre-fix put): not the Hoof, which is why this needs the branch.
    {
        GameState h = StompyProbe(15);
        const int bi = ChooseCopyEntrantIndex(h, 0, 0, F3Def("Phantasmal Image"));
        REQUIRE(bi >= 0);
        INFO("heuristic copy target: " << h.battlefield[static_cast<std::size_t>(bi)].card.m_name.str());
    }
    const GameState s = StompyProbe(15);
    const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/15);
    const Action* v = VialImageAction(p);
    REQUIRE(v != nullptr);
    // W1-4 E3b: the Hoof is reached by its named pin OR by the same-line rank pin CopyRankPin(0) (the newest distinct
    // name; the projection entered last). Both copy the printed Hoof, so the property is the copy itself.
    INFO("copy pin: " << v->enchant_target);
    CHECK((v->enchant_target == duel::kProjBase + 40 || v->enchant_target == CopyRankPin(0)));
    GameState after = s;
    TurnSolver::ApplyPlan(after, p, /*is_pre_combat=*/true);
    const Permanent* copy = F3Find(after, 13);
    REQUIRE(copy != nullptr);
    CHECK(copy->card.m_name == "Craterhoof Behemoth");
}

TEST_CASE("Duel sweep 2 N1: a strict reveal cast is stranded only after the last other card of its subtype leaves")
{
    GameState s = F3Fresh();
    s.players[0].hand.push_back(F3Card("Master of the Pearl Trident", 20));
    s.players[0].hand.push_back(F3Card("Silvergill Adept", 21));
    auto cast = [](const std::string& name, int hand_index, bool kicked = false)
    {
        Action a;
        a.kind       = Action::Kind::CastFromHand;
        a.card_name  = name;
        a.hand_index = hand_index;
        a.def        = &F3Def(name);
        a.kicked     = kicked;
        return a;
    };
    std::vector<int> out;
    // "Master, Adept": nothing left to reveal for the Adept.
    TurnSolver::RevealStrandedCasts(s, { cast("Master of the Pearl Trident", 0), cast("Silvergill Adept", 1) }, out);
    CHECK(out == std::vector<int>{ 1 });
    // "Adept, Master": the Adept reveals Master.
    TurnSolver::RevealStrandedCasts(s, { cast("Silvergill Adept", 1), cast("Master of the Pearl Trident", 0) }, out);
    CHECK(out.empty());
    // The kicked Adept pays {3} instead of revealing.
    TurnSolver::RevealStrandedCasts(s, { cast("Master of the Pearl Trident", 0), cast("Silvergill Adept", 1, true) }, out);
    CHECK(out.empty());
    // A card drawn earlier in the line may be the Merfolk: a kicked Adept draws before the second Adept, so no verdict.
    s.players[0].hand.push_back(F3Card("Silvergill Adept", 22));
    TurnSolver::RevealStrandedCasts(s, { cast("Master of the Pearl Trident", 0), cast("Silvergill Adept", 1, true),
                                         cast("Silvergill Adept", 2) }, out);
    CHECK(out.empty());
    // ...while two plain Adepts after Master: the first reveals the second, the second has nothing left.
    TurnSolver::RevealStrandedCasts(s, { cast("Master of the Pearl Trident", 0), cast("Silvergill Adept", 1),
                                         cast("Silvergill Adept", 2) }, out);
    CHECK(out.size() <= 1);   // the first plain Adept draws on entry, which voids any later verdict
}

TEST_CASE("Duel sweep 2 N1: an explicit 'Master, Adept' line casts Master and taps for Master only")
{
    static const MerfolkProvider prov;
    GameState s = F3Fresh();
    s.m_provider = &prov;
    for (int k = 0; k < 4; ++k) { F3Put(s, "Island", 300 + k); }
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(F3Card("Island", 900 + k)); }
    s.players[0].hand.push_back(F3Card("Master of the Pearl Trident", 20));
    s.players[0].hand.push_back(F3Card("Silvergill Adept", 21));

    TurnSolver::Plan p;
    p.land_decided   = true;   // no land this turn
    p.searched_order = true;   // the declared order is played as given
    for (const std::string& name : { std::string("Master of the Pearl Trident"), std::string("Silvergill Adept") })
    {
        Action a;
        a.kind       = Action::Kind::CastFromHand;
        a.card_name  = name;
        a.def        = &F3Def(name);
        a.cost       = F3Def(name).card.m_mana_cost;
        a.hand_index = name == "Silvergill Adept" ? 1 : 0;
        a.card_mv    = F3Def(name).card.m_mana_cost.ManaValue();
        p.actions.push_back(a);
    }
    TurnSolver::ApplyPlan(s, p, /*is_pre_combat=*/true);
    CHECK(F3Find(s, 20) != nullptr);   // Master resolved
    CHECK(F3Find(s, 21) == nullptr);   // the Adept was refused...
    REQUIRE(s.players[0].hand.size() == 1);
    CHECK(s.players[0].hand[0].m_number == 21);   // ...and stays in hand
    int tapped = 0;
    for (const Permanent& q : s.battlefield) { if (q.card.IsLand() && q.tapped) { ++tapped; } }
    CHECK(tapped == 2);                             // Master's {U}{U}, nothing for the refused Adept
    CHECK(s.floating_mana.Total() == 0);
}
