// Unit tests for the Black Drain onboarding (2026-12-04), lane 2: the shared TARGETED DESTROY path (Go for the
// Throat, Doom Blade, Bloodchief's Thirst; Fatal Push's plan-signature fix) and Consuming Vapors (target-player
// edict + lifegain + REBOUND). Every number is a RULES number read off the cards' Oracle text:
//   * Go for the Throat: "Destroy target nonartifact creature."
//   * Doom Blade:        "Destroy target nonblack creature."
//   * Bloodchief's Thirst: "Kicker {2}{B} ... Destroy target creature or planeswalker with mana value 2 or less.
//                         If this spell was kicked, instead destroy target creature or planeswalker."
//   * Geralf's Messenger ({1}{B}{B}, 3/2): enters tapped; ETB "target opponent loses 2 life"; undying.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsRm()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefRm(const std::string& name)
{
    EnsureCardsRm();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState BoardRm()
{
    EnsureCardsRm();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    return s;
}

int g_nrm = 9000;
int PutRm(GameState& s, const std::string& name, int controller = 0)
{
    Permanent p;
    p.card              = DefRm(name).card;
    p.card.m_number     = g_nrm++;
    p.controller_index  = controller;
    p.owner_index       = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return p.card.m_number;
}
void HandRm(GameState& s, const std::string& name)
{
    Card c = DefRm(name).card; c.m_number = g_nrm++; s.players[0].hand.push_back(c);
}
int IdxRm(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[i].card.m_number == num) { return i; } }
    return -1;
}
const Permanent* FindRm(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return &p; } }
    return nullptr;
}
bool InGy(const GameState& s, const std::string& name)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_name.str() == name) { return true; } }
    return false;
}
// The cast actions of `spell` the autonomous enumeration offers: (kicked, enchant_target).
std::vector<std::pair<bool, int>> CastsOf(const GameState& s, const std::string& spell)
{
    std::vector<std::pair<bool, int>> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == spell)
        { out.emplace_back(a.kicked, a.enchant_target); }
    }
    return out;
}

} // namespace

TEST_CASE("Black Drain removal: params parsed; the kicked Thirst face is the uncapped destroy")
{
    EnsureCardsRm();
    const CardParams& g = DefRm("Go for the Throat").params;
    CHECK(IsTargetedDestroy(g));
    CHECK(g.destroy_target_nonartifact);
    CHECK(DefRm("Doom Blade").params.destroy_target_nonblack);
    const CardParams& t = DefRm("Bloodchief's Thirst").params;
    CHECK(t.destroy_target_creature_max_mv == 2);
    CHECK(t.destroy_target_also_planeswalker);
    CHECK_FALSE(t.destroy_target);
    const CardDefinition& k = DefRm("Bloodchief's Thirst (Kicked)");
    CHECK(k.params.destroy_target);
    CHECK(k.params.destroy_target_creature_max_mv == 0);
    CHECK(k.params.destroy_target_also_planeswalker);
    CHECK(k.card.m_mana_cost.ManaValue() == 4);   // {B} + kicker {2}{B}
    // Fatal Push and Drown in the Loch read the same predicate (no behaviour change for them here).
    CHECK(IsTargetedDestroy(DefRm("Fatal Push").params));
    CHECK_FALSE(DefRm("Fatal Push").params.destroy_target);
}

TEST_CASE("Go for the Throat on our own Geralf's Messenger: it dies, returns through undying and drains 2 (both worlds)")
{
    GameState s = BoardRm();
    PutRm(s, "Swamp"); PutRm(s, "Swamp");
    const int m = PutRm(s, "Geralf's Messenger");
    HandRm(s, "Go for the Throat");

    // The enumeration offers the own-target cast (no opponent creature exists).
    const auto casts = CastsOf(s, "Go for the Throat");
    REQUIRE(casts.size() == 1);
    CHECK(casts[0].second == m);

    // Rollout: the plan that casts it, through TurnSolver::ApplyPlan.
    GameState ro = s;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool casts_it = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Go for the Throat") { casts_it = true; } }
        if (!casts_it) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        found = true;
        break;
    }
    REQUIRE(found);
    const Permanent* rm = FindRm(ro, "Geralf's Messenger");
    REQUIRE(rm != nullptr);
    CHECK(PlusCountersOn(*rm) == 1);
    CHECK(rm->tapped);
    CHECK(ro.players[1].life == 18);
    CHECK(InGy(ro, "Go for the Throat"));

    // Executor: the stack entry the cast site builds, through EffectHandler::Resolve.
    GameState ex = s;
    const CardDefinition& def = DefRm("Go for the Throat");
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back();
    ex.players[0].hand.pop_back();
    e.controller_index = 0;
    Target t; t.type = Target::Type::Permanent; t.permanent_index = IdxRm(ex, m);
    e.targets.push_back(t);
    EffectHandler::Resolve(ex, e, def);
    const Permanent* em = FindRm(ex, "Geralf's Messenger");
    REQUIRE(em != nullptr);
    CHECK(PlusCountersOn(*em) == 1);
    CHECK(ex.players[1].life == 18);

    // A second Go for the Throat on the returned Messenger (it has a +1/+1 counter): it stays dead.
    const Permanent* back = FindRm(ex, "Geralf's Messenger");
    ResolveCreatureRemovalAt(ex, IdxRm(ex, back->card.m_number), def, 0, -1);
    CHECK(FindRm(ex, "Geralf's Messenger") == nullptr);
    CHECK(ex.players[1].life == 18);
}

TEST_CASE("Go for the Throat: an artifact creature is not a legal target")
{
    GameState s = BoardRm();
    PutRm(s, "Swamp"); PutRm(s, "Swamp");
    PutRm(s, "Ornithopter of Paradise");
    HandRm(s, "Go for the Throat");
    CHECK(CastsOf(s, "Go for the Throat").empty());
}

TEST_CASE("Doom Blade: no legal target against an all-black board; a nonblack creature is one")
{
    GameState s = BoardRm();
    PutRm(s, "Swamp"); PutRm(s, "Swamp");
    PutRm(s, "Geralf's Messenger");
    PutRm(s, "Blood Scrivener");
    HandRm(s, "Doom Blade");
    CHECK(CastsOf(s, "Doom Blade").empty());   // CR 601.2c: never cast

    const int boar = PutRm(s, "Flinthoof Boar", /*controller=*/1);
    const auto casts = CastsOf(s, "Doom Blade");
    REQUIRE(casts.size() == 1);
    CHECK(casts[0].second == boar);
}

TEST_CASE("Bloodchief's Thirst: unkicked cannot hit mana value 3; the kicked face can (and a planeswalker)")
{
    GameState s = BoardRm();
    for (int k = 0; k < 4; ++k) { PutRm(s, "Swamp"); }
    const int m = PutRm(s, "Geralf's Messenger");   // MV 3
    HandRm(s, "Bloodchief's Thirst");
    auto casts = CastsOf(s, "Bloodchief's Thirst");
    REQUIRE(casts.size() == 1);
    CHECK(casts[0].first);              // kicked only
    CHECK(casts[0].second == m);

    const int scriv = PutRm(s, "Blood Scrivener");   // MV 2: both faces reach it
    const int oko   = PutRm(s, "Oko, Thief of Crowns", /*controller=*/1);   // a planeswalker, MV 3
    casts = CastsOf(s, "Bloodchief's Thirst");
    auto has = [&](bool kicked, int tgt)
    { return std::find(casts.begin(), casts.end(), std::make_pair(kicked, tgt)) != casts.end(); };
    CHECK(has(false, scriv));
    CHECK_FALSE(has(false, m));
    CHECK_FALSE(has(false, oko));
    CHECK(has(true, m));
    CHECK(has(true, scriv));
    CHECK(has(true, oko));
    CHECK(casts.size() == 4);

    // The kicked face destroys the planeswalker through the shared cascade.
    GameState r = s;
    ResolveCreatureRemovalAt(r, IdxRm(r, oko), DefRm("Bloodchief's Thirst (Kicked)"), 0, -1);
    CHECK(IdxRm(r, oko) < 0);
    CHECK(IdxRm(r, m) >= 0);
}

TEST_CASE("Fatal Push: two different own creatures are two distinct plans; identical ones fold to one")
{
    GameState s = BoardRm();
    PutRm(s, "Swamp");
    const int a = PutRm(s, "Blood Scrivener");
    const int b = PutRm(s, "Flinthoof Boar");
    HandRm(s, "Fatal Push");
    std::vector<int> targets;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& x : p.actions)
        {
            if (x.kind == Action::Kind::CastFromHand && x.card_name.str() == "Fatal Push")
            { targets.push_back(x.enchant_target); }
        }
    }
    CHECK(std::count(targets.begin(), targets.end(), a) == 1);
    CHECK(std::count(targets.begin(), targets.end(), b) == 1);

    // Two IDENTICAL Scriveners: one victim class (an exact identity fold).
    GameState t = BoardRm();
    PutRm(t, "Swamp");
    PutRm(t, "Blood Scrivener");
    PutRm(t, "Blood Scrivener");
    HandRm(t, "Fatal Push");
    CHECK(CastsOf(t, "Fatal Push").size() == 1);
}

// ---- Consuming Vapors ------------------------------------------------------------------------------------------
//   "Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.
//    Rebound (If you cast this spell from your hand, exile it as it resolves. At the beginning of your next upkeep,
//    you may cast this card from exile without paying its mana cost.)"
namespace
{
bool Suspended(const GameState& s, const std::string& name)
{
    for (const SuspendedCard& sc : s.players[0].suspended_cards) { if (sc.card.m_name.str() == name) { return true; } }
    return false;
}
StackEntry VaporsEntry(GameState& ex, int player_target, int victim)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = ex.players[0].hand.back();
    ex.players[0].hand.pop_back();
    e.controller_index = 0;
    e.player_target  = player_target;
    e.enchant_target = victim;
    Target t; t.type = Target::Type::Player; t.player_index = player_target != 0 ? 1 : 0;
    e.targets.push_back(t);
    return e;
}
} // namespace

TEST_CASE("Consuming Vapors: the enumeration offers each own victim class and the opponent target")
{
    GameState s = BoardRm();
    for (int k = 0; k < 4; ++k) { PutRm(s, "Swamp"); }
    HandRm(s, "Consuming Vapors");
    auto vapors = [&]()
    {
        std::vector<std::pair<int, int>> v;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Consuming Vapors")
            { v.emplace_back(a.player_target, a.enchant_target); }
        }
        std::sort(v.begin(), v.end());
        return v;
    };
    // No creature anywhere: every target does nothing -> one cast (an exact fold).
    CHECK(vapors().size() == 1);
    const int boar = PutRm(s, "Flinthoof Boar");
    PutRm(s, "Blood Scrivener");
    const int scriv2 = PutRm(s, "Blood Scrivener");   // identical to the first: folds
    (void)scriv2;
    const auto v = vapors();
    REQUIRE(v.size() == 3);   // opponent, Boar, one Scrivener class
    CHECK(std::count(v.begin(), v.end(), std::make_pair(1, 0)) == 1);
    CHECK(std::count(v.begin(), v.end(), std::make_pair(0, boar)) == 1);
}

TEST_CASE("Consuming Vapors on ourselves with Sanguine Bond: gains the toughness, drains it; rebounds (both worlds)")
{
    GameState s = BoardRm();
    for (int k = 0; k < 4; ++k) { PutRm(s, "Swamp"); }
    PutRm(s, "Sanguine Bond");
    const int boar = PutRm(s, "Flinthoof Boar");   // 2/2
    HandRm(s, "Consuming Vapors");

    // Executor.
    GameState ex = s;
    StackEntry e = VaporsEntry(ex, /*player_target=*/0, boar);
    EffectHandler::Resolve(ex, e, DefRm("Consuming Vapors"));
    CHECK(IdxRm(ex, boar) < 0);
    CHECK(ex.players[0].life == 22);
    CHECK(ex.players[1].life == 18);
    CHECK(Suspended(ex, "Consuming Vapors"));
    CHECK_FALSE(InGy(ex, "Consuming Vapors"));

    // Rollout: the plan casting Vapors on ourselves with the Boar as the victim.
    GameState ro = s;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool hit = false;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Consuming Vapors"
                && a.player_target == 0 && a.enchant_target == boar) { hit = true; }
        }
        if (!hit) { continue; }
        TurnSolver::ApplyPlan(ro, p, true);
        found = true;
        break;
    }
    REQUIRE(found);
    CHECK(IdxRm(ro, boar) < 0);
    CHECK(ro.players[0].life == ex.players[0].life);
    CHECK(ro.players[1].life == ex.players[1].life);
    CHECK(Suspended(ro, "Consuming Vapors"));

    // The next upkeep: the rebound cast. Unpinned = the menu front = the opponent (no creature: nothing happens);
    // the card then goes to the graveyard and does not rebound again.
    GameState up = ex;
    up.turn_number += 1;
    const int victim2 = PutRm(up, "Flinthoof Boar");
    ProcessSuspendArrivals(up, 0);
    CHECK_FALSE(Suspended(up, "Consuming Vapors"));
    CHECK(InGy(up, "Consuming Vapors"));
    CHECK(IdxRm(up, victim2) >= 0);
    CHECK(up.players[1].life == 18);

    // Pinned to rank 1 (our Boar): the searched upkeep choice sacrifices it, gains 2, Bond drains 2.
    GameState up2 = ex;
    up2.turn_number += 1;
    const int victim3 = PutRm(up2, "Flinthoof Boar");
    up2.scripted_upkeep_land_search = 1;
    ProcessSuspendArrivals(up2, 0);
    CHECK(IdxRm(up2, victim3) < 0);
    CHECK(up2.players[1].life == 16);
    CHECK(InGy(up2, "Consuming Vapors"));
    CHECK(up2.players[0].suspended_cards.empty());
    CHECK(up2.scripted_upkeep_land_search == -1);
}

TEST_CASE("Consuming Vapors on our own Geralf's Messenger with Sanguine Bond: undying re-drain + the toughness drain")
{
    GameState s = BoardRm();
    PutRm(s, "Sanguine Bond");
    const int m = PutRm(s, "Geralf's Messenger");   // 3/2, no counter
    HandRm(s, "Consuming Vapors");
    GameState ex = s;
    StackEntry e = VaporsEntry(ex, 0, m);
    EffectHandler::Resolve(ex, e, DefRm("Consuming Vapors"));
    const Permanent* back = FindRm(ex, "Geralf's Messenger");
    REQUIRE(back != nullptr);
    CHECK(PlusCountersOn(*back) == 1);
    CHECK(ex.players[1].life == 20 - 2 - 2);   // undying ETB 2, then gain 2 -> Bond 2
    CHECK(ex.players[0].life == 22);
}

TEST_CASE("Consuming Vapors aimed at the opponent: it sacrifices its LOWEST-toughness creature")
{
    GameState s = BoardRm();
    const int big   = PutRm(s, "Geralf's Messenger", 1);   // toughness 2
    const int small = PutRm(s, "Blood Scrivener", 1);
    HandRm(s, "Consuming Vapors");
    const int st = CombatToughnessOf(s.battlefield[IdxRm(s, small)], s);
    const int bt = CombatToughnessOf(s.battlefield[IdxRm(s, big)], s);
    GameState ex = s;
    StackEntry e = VaporsEntry(ex, 1, 0);
    EffectHandler::Resolve(ex, e, DefRm("Consuming Vapors"));
    if (st < bt)
    {
        CHECK(IdxRm(ex, small) < 0);
        CHECK(IdxRm(ex, big) >= 0);
        CHECK(ex.players[0].life == 20 + st);
    }
    else
    {
        CHECK(ex.players[0].life == 20 + std::min(st, bt));
    }
}

// 5h (viewer audit, 2026-12-04): the auditor's sweep cast Vapors only at the opponent or with one creature of
// ours, so no `sacrifice` frame surfaced. The human choice exists exactly when WE are the target player and
// control two or more creatures: the shared resolver asks g_play_sacrifice_chooser with every one of them, the
// searched pin as the default, and the human's pick is the creature sacrificed.
TEST_CASE("Consuming Vapors on ourselves in human play: the sacrifice choice is surfaced with every creature")
{
    EnsureCardsRm();
    GameState s = BoardRm();
    const int boar = PutRm(s, "Flinthoof Boar");        // 2/2
    const int mess = PutRm(s, "Geralf's Messenger");    // 3/2
    HandRm(s, "Consuming Vapors");
    std::vector<std::vector<int>> asked;
    std::vector<int> dflts;
    BounceChooser fn = [&](const GameState& st, int, const std::string& src, const std::vector<int>& legal,
                           int dflt) -> int
    {
        CHECK(src == "Consuming Vapors");
        std::vector<int> nums;
        for (int i : legal) { nums.push_back(st.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        asked.push_back(nums);
        dflts.push_back(nums[static_cast<std::size_t>(dflt)]);
        for (std::size_t j = 0; j < nums.size(); ++j) { if (nums[j] == mess) { return static_cast<int>(j); } }
        return 0;
    };
    BounceChooser* const saved = g_play_sacrifice_chooser;
    g_play_sacrifice_chooser = &fn;
    GameState ex = s;
    StackEntry e = VaporsEntry(ex, /*player_target=*/0, /*searched pin=*/boar);
    EffectHandler::Resolve(ex, e, DefRm("Consuming Vapors"));
    g_play_sacrifice_chooser = saved;
    REQUIRE(asked.size() == 1);
    CHECK(asked[0].size() == 2);
    CHECK(std::find(asked[0].begin(), asked[0].end(), boar) != asked[0].end());
    CHECK(std::find(asked[0].begin(), asked[0].end(), mess) != asked[0].end());
    CHECK(dflts[0] == boar);                     // the searched pin is the offered default
    CHECK(IdxRm(ex, boar) >= 0);                 // the human's pick wins: the Boar survives...
    const Permanent* back = FindRm(ex, "Geralf's Messenger");
    REQUIRE(back != nullptr);                    // ...and the Messenger died and returned with undying
    CHECK(PlusCountersOn(*back) == 1);
}

// THE REMOVAL PRUNE (USER 2026-12-04; MTG_BLACKDRAIN_REMOVAL_PRUNE, default ON): kill spells only with Massacre
// Wurm out and never at our own permanents; Consuming Vapors only with Sanguine Bond / Vito on the battlefield or
// in hand; Liliana -3 never -X ours / +X theirs, -X theirs only with Wurm out.
TEST_CASE("Black Drain provider: removal prune -- kill spells need Wurm, Vapors needs Bond/Vito, Liliana -3 filtered")
{
    const BlackDrainProvider bd;
    const CardDefinition& gftt   = DefRm("Go for the Throat");
    const CardDefinition& vapors = DefRm("Consuming Vapors");
    GameState s = BoardRm();
    const int mine   = PutRm(s, "Geralf's Messenger");
    const int theirs = PutRm(s, "Flinthoof Boar", 1);
    const Permanent& my_p    = s.battlefield[static_cast<std::size_t>(IdxRm(s, mine))];
    const Permanent& their_p = s.battlefield[static_cast<std::size_t>(IdxRm(s, theirs))];
    // A counterless Geralf's Messenger is OURS: killing it is a real play (undying re-drain), so kill spells are
    // cast at it, Liliana may -X it, and Vapors may sacrifice it even without Bond / Vito.
    CHECK(bd.OffersCastNow(s, 0, gftt));
    CHECK(bd.OffersDestroyOwnTarget(s, gftt, my_p));
    CHECK(bd.OffersPumpShrinkTarget(s, my_p, /*shrink=*/false));
    CHECK(bd.OffersPumpShrinkTarget(s, my_p, true));
    CHECK(bd.OffersCastNow(s, 0, vapors));
    CHECK(bd.OffersSacrificeEdictTarget(s, vapors, &my_p));
    CHECK_FALSE(bd.OffersSacrificeEdictTarget(s, vapors, nullptr));   // the opponent target: no Wurm, no Bond
    // With a +1/+1 counter it would not return: no own target, no kill-spell cast, no Vapors.
    s.battlefield[static_cast<std::size_t>(IdxRm(s, mine))].counters.Add(Counter::Type::PlusOnePlusOne, 1);
    const Permanent& my_c = s.battlefield[static_cast<std::size_t>(IdxRm(s, mine))];
    REQUIRE(PlusCountersOn(my_c) == 1);
    CHECK_FALSE(bd.OffersCastNow(s, 0, gftt));
    CHECK_FALSE(bd.OffersDestroyOwnTarget(s, gftt, my_c));
    CHECK_FALSE(bd.OffersPumpShrinkTarget(s, my_c, true));
    CHECK(bd.OffersPumpShrinkTarget(s, my_c, false));
    CHECK_FALSE(bd.OffersPumpShrinkTarget(s, their_p, false));
    CHECK_FALSE(bd.OffersPumpShrinkTarget(s, their_p, true));
    // No Bond / Vito: Vapors is not cast. Bond in HAND (castable first): it is.
    CHECK_FALSE(bd.OffersCastNow(s, 0, vapors));
    HandRm(s, "Sanguine Bond");
    CHECK(bd.OffersCastNow(s, 0, vapors));
    // Wurm on our battlefield: kill spells are cast (at the opponent's creatures only), -X theirs is offered.
    PutRm(s, "Massacre Wurm");
    CHECK(bd.OffersCastNow(s, 0, gftt));
    CHECK_FALSE(bd.OffersDestroyOwnTarget(s, gftt, s.battlefield[static_cast<std::size_t>(IdxRm(s, mine))]));
    CHECK(bd.OffersSacrificeEdictTarget(s, vapors, nullptr));          // Bond in hand: every target
    CHECK(bd.OffersPumpShrinkTarget(s, s.battlefield[static_cast<std::size_t>(IdxRm(s, theirs))], true));
    // =0 restores every option.
    {
        heurarm::t_arm[heurarm::BLACKDRAIN_REMOVAL_PRUNE] = 0;   // the per-job arm, as a pooled A/B sets it
        GameState t = BoardRm();
        const int m2 = PutRm(t, "Geralf's Messenger");
        CHECK(bd.OffersCastNow(t, 0, gftt));
        CHECK(bd.OffersCastNow(t, 0, vapors));
        CHECK(bd.OffersDestroyOwnTarget(t, gftt, t.battlefield[static_cast<std::size_t>(IdxRm(t, m2))]));
        heurarm::t_arm[heurarm::BLACKDRAIN_REMOVAL_PRUNE] = -1;
    }
}

TEST_CASE("Black Drain provider: Consuming Vapors is offered while Divinity of Pride is below its 25-life threshold")
{
    // The prune A/B's 2 Vapors persists (std 7326086 gi85, 7333039 gi38): Vapors at the opponent lifts us over
    // Divinity of Pride's 25 (an 8/8 lifelink flier). Divinity ours (battlefield or hand) + life < 25 admits it.
    const BlackDrainProvider bd;
    const CardDefinition& vapors = DefRm("Consuming Vapors");
    const CardDefinition& gftt   = DefRm("Go for the Throat");
    GameState s = BoardRm();
    PutRm(s, "Flinthoof Boar", 1);
    s.players[0].life = 24;
    CHECK_FALSE(bd.OffersCastNow(s, 0, vapors));                         // no payoff yet
    HandRm(s, "Divinity of Pride");
    CHECK(bd.OffersCastNow(s, 0, vapors));                               // Divinity in hand, life 24 < 25
    CHECK(bd.OffersSacrificeEdictTarget(s, vapors, nullptr));            // ...at the opponent
    CHECK_FALSE(bd.OffersCastNow(s, 0, gftt));                           // kill spells gain no life: still pruned
    s.players[0].life = 25;
    CHECK_FALSE(bd.OffersCastNow(s, 0, vapors));                         // already over the threshold
    GameState b = BoardRm();
    PutRm(b, "Divinity of Pride");
    b.players[0].life = 20;
    CHECK(bd.OffersCastNow(b, 0, vapors));                               // on the battlefield too
}

TEST_CASE("Black Drain discard buckets: prune-dead cards shed first, Merchant and the first Ritual kept")
{
    // The prune A/B's 2 discard persists (7332065 gi64, 2HG 7812010 gi9): the inherited ladder shed Gray Merchant /
    // Dark Ritual while a card the prune makes uncastable sat in hand.
    const BlackDrainProvider bd;
    GameState s = BoardRm();
    for (int i = 0; i < 3; ++i) { PutRm(s, "Swamp"); }
    PutRm(s, "Flinthoof Boar", 1);
    s.players[0].hand.clear();
    for (const char* n : { "Gray Merchant of Asphodel", "Gray Merchant of Asphodel", "Dark Ritual", "Doom Blade",
                           "Thoughtseize", "Swamp", "Phyrexian Obliterator", "Sanguine Bond" })
    { HandRm(s, n); }
    auto name_at = [&](int i) { return s.players[0].hand[static_cast<std::size_t>(i)].m_name; };
    const std::vector<int> order = bd.CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(order.size() == 8);
    // Dead now: Doom Blade (no Wurm, no own undying) and Thoughtseize (no Tourach), by name.
    CHECK(name_at(order[0]) == "Doom Blade");
    CHECK(name_at(order[1]) == "Thoughtseize");
    // Then the threats (Obliterator below Merchant); the needed Swamp, the first Ritual and Bond are protected last.
    CHECK(name_at(order[2]) == "Phyrexian Obliterator");
    const std::vector<int> cand = bd.CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(cand.empty());
    CHECK(name_at(cand[0]) == "Doom Blade");
    for (int i : cand) { CHECK(name_at(i) != "Dark Ritual"); CHECK(name_at(i) != "Sanguine Bond"); }
    // Five lands out: the hand Swamp and Dark Ritual are surplus (after the dead cards). Tourach in hand makes
    // Thoughtseize live, so it moves behind the surplus mana; Doom Blade stays dead (no Wurm).
    PutRm(s, "Swamp"); PutRm(s, "Swamp");
    HandRm(s, "Tourach, Dread Cantor");
    const std::vector<int> o2 = bd.CleanupDiscardShedOrder(s, nullptr);
    // Revision 2: the surplus Ritual waits behind the EXTRA threat (Tourach: the key group holds Bond + the best
    // three threats, Merchant x2 and Obliterator).
    CHECK(name_at(o2[0]) == "Doom Blade");
    CHECK(name_at(o2[1]) == "Swamp");
    CHECK(name_at(o2[2]) == "Thoughtseize");
    CHECK(name_at(o2[3]) == "Tourach, Dread Cantor");
    CHECK(name_at(o2[4]) == "Dark Ritual");
    // =0: the inherited ladder (just a well-formed answer).
    heurarm::t_arm[heurarm::BLACKDRAIN_BUCKET_DISCARD] = 0;
    CHECK_FALSE(bd.CleanupDiscardCandidates(s, nullptr).empty());
    heurarm::t_arm[heurarm::BLACKDRAIN_BUCKET_DISCARD] = -1;
}

TEST_CASE("Black Drain discard buckets rev 2: Vito is the drain half, the key group holds 4, surplus mana before it")
{
    // USER 2026-12-04: "Vito is better than Sanguine Bond"; "I don't want us to discard threats when we have 5 lands
    // sol ring, dark ritual"; "2 threats is correct if we hold the combo ... it could be 3-4".
    const BlackDrainProvider bd;
    GameState s = BoardRm();
    for (int i = 0; i < 5; ++i) { PutRm(s, "Swamp"); }
    s.players[0].hand.clear();
    for (const char* n : { "Exquisite Blood", "Vito, Thorn of the Dusk Rose", "Sanguine Bond", "Gray Merchant of Asphodel",
                           "Geralf's Messenger", "Phyrexian Obliterator", "Sol Ring", "Dark Ritual" })
    { HandRm(s, n); }
    auto name_at = [&](int i) { return s.players[0].hand[static_cast<std::size_t>(i)].m_name; };
    const std::vector<int> order = bd.CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(order.size() == 8);
    CHECK(name_at(order[0]) == "Sanguine Bond");            // the second drain half: Vito holds the slot
    CHECK(name_at(order[1]) == "Phyrexian Obliterator");    // the third threat: both combo pieces leave room for 2
    CHECK(name_at(order[2]) == "Dark Ritual");              // surplus mana (five lands out), behind the extra threat
    CHECK(name_at(order[3]) == "Sol Ring");
    CHECK(name_at(order[4]) == "Geralf's Messenger");       // the key group: the two best threats, then the combo
    CHECK(name_at(order[5]) == "Gray Merchant of Asphodel");
    const std::vector<int> cand = bd.CleanupDiscardCandidates(s, nullptr);
    REQUIRE(cand.size() == 3);
    for (int i : cand)
    {
        CHECK(name_at(i) != "Vito, Thorn of the Dusk Rose"); CHECK(name_at(i) != "Exquisite Blood");
        CHECK(name_at(i) != "Gray Merchant of Asphodel");    CHECK(name_at(i) != "Geralf's Messenger");
    }
    // No threat in hand: surplus mana sheds ahead of live spells again.
    s.players[0].hand.clear();
    for (const char* n : { "Phyrexian Arena", "Sol Ring", "Dark Ritual" }) { HandRm(s, n); }
    const std::vector<int> o2 = bd.CleanupDiscardShedOrder(s, nullptr);
    CHECK(name_at(o2[0]) == "Dark Ritual");
    CHECK(name_at(o2[1]) == "Sol Ring");
    CHECK(name_at(o2[2]) == "Phyrexian Arena");
    // MANA LIGHT (USER): one Swamp out, none in hand -> every Dark Ritual and Sol Ring is protected.
    GameState m = BoardRm();
    PutRm(m, "Swamp");
    m.players[0].hand.clear();
    for (const char* n : { "Dark Ritual", "Dark Ritual", "Sol Ring", "Phyrexian Obliterator", "Gray Merchant of Asphodel",
                           "Massacre Wurm", "Geralf's Messenger", "Divinity of Pride" })
    { HandRm(m, n); }
    const std::vector<int> cm = bd.CleanupDiscardCandidates(m, nullptr);
    REQUIRE_FALSE(cm.empty());
    for (int i : cm)
    {
        const InternedName& nm = m.players[0].hand[static_cast<std::size_t>(i)].m_name;
        CHECK(nm != "Dark Ritual"); CHECK(nm != "Sol Ring");
    }
    // Squeezed (USER: "3 is the amount you keep when you are squeezed and 4 when you have a little space"): no combo
    // piece -> the key group is the best FOUR threats. Massacre Wurm (fifth) goes first, then the 4th key card
    // (Divinity), then the mana-light extra Ritual -- never one of the top three threats before it.
    const std::vector<int> om = bd.CleanupDiscardShedOrder(m, nullptr);
    auto nm_at = [&](int i) { return m.players[0].hand[static_cast<std::size_t>(i)].m_name; };
    CHECK(nm_at(om[0]) == "Massacre Wurm");
    CHECK(nm_at(om[1]) == "Divinity of Pride");
    CHECK(nm_at(om[2]) == "Dark Ritual");
    CHECK(nm_at(om[3]) == "Phyrexian Obliterator");
    // MANA SPOTS (4 when mana light: lands first, Rituals the rest, at least 2 Rituals).
    auto hand_of = [](GameState& g, std::initializer_list<const char*> ns)
    { g.players[0].hand.clear(); for (const char* n : ns) { HandRm(g, n); } };
    auto nm = [](const GameState& g, int i) { return g.players[0].hand[static_cast<std::size_t>(i)].m_name; };
    {   // One land in hand (two in total): 3 Rituals protected; the land outranks every Ritual.
        GameState a = BoardRm(); PutRm(a, "Swamp");
        hand_of(a, { "Swamp", "Dark Ritual", "Dark Ritual", "Dark Ritual", "Gray Merchant of Asphodel", "Phyrexian Arena" });
        const std::vector<int> oa = bd.CleanupDiscardShedOrder(a, nullptr);
        CHECK(nm(a, oa[0]) == "Phyrexian Arena");
        CHECK(nm(a, oa.back()) == "Swamp");
        for (int i : bd.CleanupDiscardCandidates(a, nullptr)) { CHECK(nm(a, i) != "Dark Ritual"); }
    }
    {   // Two lands in hand: 2 lands + 2 Rituals fill the spots; the third Ritual is surplus (no threat: early).
        GameState b = BoardRm();
        hand_of(b, { "Swamp", "Swamp", "Dark Ritual", "Dark Ritual", "Dark Ritual", "Phyrexian Arena" });
        const std::vector<int> ob = bd.CleanupDiscardShedOrder(b, nullptr);
        CHECK(nm(b, ob[0]) == "Dark Ritual");
        CHECK(nm(b, ob[1]) == "Phyrexian Arena");
    }
    {   // No land at all: the Rituals fill every spot -- all four protected.
        GameState c = BoardRm();
        hand_of(c, { "Dark Ritual", "Dark Ritual", "Dark Ritual", "Dark Ritual", "Phyrexian Arena" });
        const std::vector<int> cc = bd.CleanupDiscardCandidates(c, nullptr);
        REQUIRE_FALSE(cc.empty());
        for (int i : cc) { CHECK(nm(c, i) != "Dark Ritual"); }
    }
}

TEST_CASE("Black Drain provider: edict set-up -- kill the opponent's small creature so Consuming Vapors takes the big one")
{
    // 7511039 gi38: Thirst the 1/1 so the Vapors edict (lowest toughness) takes the 6/6, drained through Vito.
    const BlackDrainProvider bd;
    const CardDefinition& gftt = DefRm("Go for the Throat");
    GameState s = BoardRm();
    PutRm(s, "Vito, Thorn of the Dusk Rose");
    PutRm(s, "Flinthoof Boar", 1);                       // 2/2
    CHECK_FALSE(bd.OffersCastNow(s, 0, gftt));           // no Vapors pending
    HandRm(s, "Consuming Vapors");
    CHECK_FALSE(bd.OffersCastNow(s, 0, gftt));           // one opponent creature: nothing to move the edict onto
    PutRm(s, "Massacre Wurm", 1);                        // a bigger opponent creature (theirs, so no Wurm drain)
    CHECK(bd.OffersCastNow(s, 0, gftt));
    // Liliana -X on theirs is offered for the same reason; +X on theirs never.
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != 1 || !p.card.IsCreature()) { continue; }
        CHECK(bd.OffersPumpShrinkTarget(s, p, true));
        CHECK_FALSE(bd.OffersPumpShrinkTarget(s, p, false));
    }
    heurarm::t_arm[heurarm::BLACKDRAIN_EDICT_SETUP] = 0;
    CHECK_FALSE(bd.OffersCastNow(s, 0, gftt));
    heurarm::t_arm[heurarm::BLACKDRAIN_EDICT_SETUP] = -1;
    // No payoff (Vito gone): no set-up.
    GameState t = BoardRm();
    PutRm(t, "Flinthoof Boar", 1);
    PutRm(t, "Massacre Wurm", 1);
    HandRm(t, "Consuming Vapors");
    CHECK_FALSE(bd.OffersCastNow(t, 0, gftt));
}
