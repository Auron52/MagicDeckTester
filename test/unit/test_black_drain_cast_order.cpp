// Unit tests for Black Drain's USER cast order (approved 2026-12-04, docs/design/blackdrain-cast-order-2026-12-04.md
// rev 4; MTG_BLACKDRAIN_CAST_ORDER, heurarm BLACKDRAIN_CAST_ORDER, default ON): the total rank, the trailing-pass
// order of Liliana's abilities and Vito's lifelink activation, the main-2 placement (kill spells, Liliana -3 -X/-X,
// Toxic Deluge, Consuming Vapors with its two main-1 exceptions) and the =0 path (the PreventDamage answers).
// Every test loads cards.json itself (CdDef), so none depends on another test having run first.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"

#include <string>
#include <vector>

namespace
{

const CardDefinition& CdDef(const std::string& name)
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

// Pins the lever for one test and restores the env default (-1) on exit, even when a REQUIRE throws.
struct ArmScope
{
    explicit ArmScope(int v) { heurarm::t_arm[heurarm::BLACKDRAIN_CAST_ORDER] = v; }
    ~ArmScope() { heurarm::t_arm[heurarm::BLACKDRAIN_CAST_ORDER] = -1; }
};

int g_ncd = 31000;

GameState CdBoard()
{
    CdDef("Swamp");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    s.uses_second_main    = true;   // the deck's own flag (GoldFishRunner::DeckUsesSecondMain: own kill + undying)
    return s;
}
int CdPut(GameState& s, const std::string& name, int controller = 0, bool sick = false)
{
    Permanent p;
    p.card              = CdDef(name).card;
    p.card.m_number     = g_ncd++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
void CdHand(GameState& s, const std::string& name)
{
    Card c = CdDef(name).card; c.m_number = g_ncd++; s.players[0].hand.push_back(c);
}
Action CdCast(const std::string& name)
{
    const CardDefinition& d = CdDef(name);
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.def       = &d;
    a.card_name = d.card.m_name;
    a.cost      = d.card.m_mana_cost;
    return a;
}
// Liliana of the Dark Realms' loyalty ability whose effect is `effect`, with the -3 mode in chosen_x.
Action CdLiliana(const std::string& effect, int chosen_x = 0)
{
    const CardDefinition& d = CdDef("Liliana of the Dark Realms");
    Action a;
    a.kind      = Action::Kind::ActivateLoyalty;
    a.def       = &d;
    a.card_name = d.card.m_name;
    a.chosen_x  = chosen_x;
    for (int i = 0; i < static_cast<int>(d.params.loyalty_abilities.size()); ++i)
    { if (d.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == effect) { a.loyalty_ability = i; } }
    REQUIRE(a.loyalty_ability >= 0);
    return a;
}
int CastsNamed(const std::vector<Action>& acts, const std::string& name)
{
    int n = 0;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { ++n; } }
    return n;
}

} // namespace

TEST_CASE("Black Drain cast order: one rank per card, in the USER's order, name the final tie-break")
{
    ArmScope arm(1);
    const BlackDrainProvider bd;
    GameState s = CdBoard();
    // Spec items 3..28 (main 1 then main 2); each strictly after the one before.
    const std::vector<std::string> order = {
        "Dark Ritual", "Sol Ring", "Sanguine Bond", "Vito, Thorn of the Dusk Rose", "Exquisite Blood",
        "Tourach, Dread Cantor", "Thoughtseize", "Hymn to Tourach", "Phyrexian Arena", "Liliana of the Dark Realms",
        "Vampire Nighthawk", "Divinity of Pride", "Phyrexian Obliterator", "Geralf's Messenger", "Massacre Wurm",
        "Gray Merchant of Asphodel", "Go for the Throat", "Doom Blade", "Bloodchief's Thirst", "Consuming Vapors",
        "Toxic Deluge" };
    int prev = 0;
    for (const std::string& n : order)
    {
        const int r = bd.CastOrderRank(s, CdDef(n));
        CAPTURE(n);
        CHECK(r > prev);                                   // strictly increasing: no ties between different cards
        CHECK(bd.CastOrderTierName(r) != nullptr);         // every slot is labelled in --cast-order-report
        prev = r;
    }
    // A kicked face keeps its card's slot.
    CHECK(bd.CastOrderRank(s, CdDef("Tourach, Dread Cantor (Kicked)")) == bd.CastOrderRank(s, CdDef("Tourach, Dread Cantor")));
    CHECK(bd.CastOrderRank(s, CdDef("Bloodchief's Thirst (Kicked)")) == bd.CastOrderRank(s, CdDef("Bloodchief's Thirst")));
    // Gray Merchant after every other permanent the list casts; Vapors after Merchant (its main-1 exception, 21).
    CHECK(bd.CastOrderRank(s, CdDef("Gray Merchant of Asphodel")) > bd.CastOrderRank(s, CdDef("Massacre Wurm")));
    CHECK(bd.CastOrderRank(s, CdDef("Consuming Vapors")) > bd.CastOrderRank(s, CdDef("Gray Merchant of Asphodel")));
    CHECK(bd.CastOrderTotalByName());
    CHECK(bd.OrderOpaqueCastsByRank());
    CHECK(bd.LandDropCastOrderRank() == 0);                // the land drop first, before every cast
    CHECK(bd.CastOrderRank(s, CdDef("Dark Ritual")) > bd.LandDropCastOrderRank());
}

TEST_CASE("Black Drain cast order: trailing pass -- Liliana -6 < +1 < -3 +X < Vito's lifelink < -3 -X")
{
    ArmScope arm(1);
    const BlackDrainProvider bd;
    GameState s = CdBoard();
    const CardDefinition& li   = CdDef("Liliana of the Dark Realms");
    const CardDefinition& vito = CdDef("Vito, Thorn of the Dusk Rose");
    Action pump;
    pump.kind = Action::Kind::ActivatePump; pump.def = &vito; pump.card_name = vito.card.m_name;
    const int r6    = bd.ActivationOrderRankForAction(s, li, CdLiliana("emblem_swamps_tap_bbbb"));
    const int rp1   = bd.ActivationOrderRankForAction(s, li, CdLiliana("search_swamp_to_hand", 1));
    const int rpx   = bd.ActivationOrderRankForAction(s, li, CdLiliana("swamps_pump_or_shrink_target", 1));
    const int rvito = bd.ActivationOrderRankForAction(s, vito, pump);
    const int rmx   = bd.ActivationOrderRankForAction(s, li, CdLiliana("swamps_pump_or_shrink_target", 2));
    CHECK(r6 > 0);                                         // nonzero: OrderTrailingActivations sorts the pass
    CHECK(r6 < rp1);
    CHECK(rp1 < rpx);
    CHECK(rpx < rvito);
    CHECK(rvito < rmx);
}

TEST_CASE("Black Drain cast order: kill spells, Liliana -3 -X and Toxic Deluge are main 2 only")
{
    ArmScope arm(1);
    const BlackDrainProvider bd;
    GameState s = CdBoard();
    REQUIRE(bd.RestrictsCollectedActions());
    for (const char* n : { "Go for the Throat", "Doom Blade", "Bloodchief's Thirst", "Bloodchief's Thirst (Kicked)",
                           "Toxic Deluge" })
    {
        CAPTURE(n);
        CHECK_FALSE(bd.CollectedActionAllowed(s, CdCast(n), /*is_pre_combat=*/true));
        CHECK(bd.CollectedActionAllowed(s, CdCast(n), /*is_pre_combat=*/false));
    }
    CHECK_FALSE(bd.CollectedActionAllowed(s, CdLiliana("swamps_pump_or_shrink_target", 2), true));
    CHECK(bd.CollectedActionAllowed(s, CdLiliana("swamps_pump_or_shrink_target", 2), false));
    // Everything else stays in both mains: -3 +X (item 14), +1, -6, the bodies.
    CHECK(bd.CollectedActionAllowed(s, CdLiliana("swamps_pump_or_shrink_target", 1), true));
    CHECK(bd.CollectedActionAllowed(s, CdLiliana("search_swamp_to_hand", 1), true));
    CHECK(bd.CollectedActionAllowed(s, CdLiliana("emblem_swamps_tap_bbbb"), true));
    CHECK(bd.CollectedActionAllowed(s, CdCast("Gray Merchant of Asphodel"), true));
    CHECK(bd.CollectedActionAllowed(s, CdCast("Gray Merchant of Asphodel"), false));
    // A list that plays no second main keeps every main-1 cast (a refused cast would have nowhere to go).
    s.uses_second_main = false;
    CHECK(bd.CollectedActionAllowed(s, CdCast("Go for the Throat"), true));
}

TEST_CASE("Black Drain cast order: the collected menu -- Go for the Throat at our Messenger only after combat")
{
    ArmScope arm(1);
    const BlackDrainProvider bd;
    GameState s = CdBoard();
    s.m_provider = &bd;
    CdPut(s, "Swamp"); CdPut(s, "Swamp"); CdPut(s, "Swamp");
    CdPut(s, "Geralf's Messenger");                        // counterless: the removal prune's undying re-drain target
    CdHand(s, "Go for the Throat");
    CHECK(CastsNamed(TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true), "Go for the Throat") == 0);
    CHECK(CastsNamed(TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/false), "Go for the Throat") >= 1);
}

TEST_CASE("Black Drain cast order: Consuming Vapors -- main 2, main 1 only for Divinity's threshold or a Ritual's float")
{
    ArmScope arm(1);
    const BlackDrainProvider bd;
    const Action vapors = CdCast("Consuming Vapors");
    {   // No exception: main 2 only.
        GameState s = CdBoard();
        CdPut(s, "Sanguine Bond");
        CdHand(s, "Consuming Vapors");
        CHECK_FALSE(bd.CollectedActionAllowed(s, vapors, true));
        CHECK(bd.CollectedActionAllowed(s, vapors, false));
        CHECK_FALSE(bd.Main1PlanFoldLive(s));               // nothing to refine: main 1 never offered it
    }
    {   // (a) An attack-ready Divinity of Pride: 21 life + a 5-toughness victim (Obliterator) reaches 25.
        GameState s = CdBoard();
        s.players[0].life = 21;
        CdPut(s, "Divinity of Pride");
        CdPut(s, "Vampire Nighthawk");                     // toughness 3: 24, short
        CHECK_FALSE(bd.CollectedActionAllowed(s, vapors, true));
        CdPut(s, "Phyrexian Obliterator");                 // toughness 5: 26
        CHECK(bd.CollectedActionAllowed(s, vapors, true));
        s.players[0].life = 25;                            // already at the threshold: nothing to lift
        CHECK_FALSE(bd.CollectedActionAllowed(s, vapors, true));
    }
    {   // (a) A summoning-sick Divinity does not attack this turn: no exception.
        GameState s = CdBoard();
        s.players[0].life = 21;
        CdPut(s, "Divinity of Pride", 0, /*sick=*/true);
        CdPut(s, "Phyrexian Obliterator");
        CHECK_FALSE(bd.CollectedActionAllowed(s, vapors, true));
    }
    {   // (a) Sacrificing the Divinity herself never counts: she is the attacker the gain is for.
        GameState s = CdBoard();
        s.players[0].life = 21;
        CdPut(s, "Divinity of Pride");                     // toughness 4 would reach 25
        CHECK_FALSE(bd.CollectedActionAllowed(s, vapors, true));
    }
    {   // (b) Mana already floating (a continuation after the Ritual resolved).
        GameState s = CdBoard();
        s.floating_mana.black = 1;
        CHECK(bd.CollectedActionAllowed(s, vapors, true));
    }
    {   // (b) A Ritual in hand: the cast is collected, and the root fold keeps only plans that cast the Ritual too.
        GameState s = CdBoard();
        CdHand(s, "Consuming Vapors");
        CdHand(s, "Dark Ritual");
        CHECK(bd.CollectedActionAllowed(s, vapors, true));
        REQUIRE(bd.Main1PlanFoldLive(s));
        const Action ritual = CdCast("Dark Ritual");
        CHECK_FALSE(bd.Main1PlanAdmitted(s, { vapors }, ""));
        CHECK(bd.Main1PlanAdmitted(s, { ritual, vapors }, ""));
        CHECK(bd.Main1PlanAdmitted(s, { ritual }, ""));
        CHECK(bd.Main1PlanAdmitted(s, {}, "Swamp"));
        CHECK(bd.Main1PlanAdmitted(s, { CdCast("Gray Merchant of Asphodel") }, ""));
    }
}

TEST_CASE("Black Drain cast order: MTG_BLACKDRAIN_CAST_ORDER=0 gives the PreventDamage answer on every hook")
{
    ArmScope arm(0);
    const BlackDrainProvider bd;
    const PreventDamageProvider pd;
    GameState s = CdBoard();
    for (const char* n : { "Dark Ritual", "Sol Ring", "Sanguine Bond", "Vito, Thorn of the Dusk Rose", "Gray Merchant of Asphodel",
                           "Go for the Throat", "Consuming Vapors", "Liliana of the Dark Realms", "Toxic Deluge" })
    {
        CAPTURE(n);
        CHECK(bd.CastOrderRank(s, CdDef(n)) == pd.CastOrderRank(s, CdDef(n)));
    }
    CHECK(bd.CastOrderTotalByName() == pd.CastOrderTotalByName());
    CHECK(bd.OrderOpaqueCastsByRank() == pd.OrderOpaqueCastsByRank());
    CHECK(bd.LandDropCastOrderRank() == pd.LandDropCastOrderRank());
    CHECK(bd.RestrictsCollectedActions() == pd.RestrictsCollectedActions());
    const CardDefinition& li = CdDef("Liliana of the Dark Realms");
    const Action m6 = CdLiliana("emblem_swamps_tap_bbbb");
    CHECK(bd.ActivationOrderRankForAction(s, li, m6) == pd.ActivationOrderRankForAction(s, li, m6));
    CHECK(bd.CollectedActionAllowed(s, CdCast("Go for the Throat"), true));
    CHECK(bd.CollectedActionAllowed(s, CdLiliana("swamps_pump_or_shrink_target", 2), true));
    CdHand(s, "Consuming Vapors");
    CdHand(s, "Dark Ritual");
    CHECK_FALSE(bd.Main1PlanFoldLive(s));
}
