// DUEL-CLASS WIDENINGS, WP18 part B + WP19d (docs/design/duel-audit-round2.md R2-52..R2-55, R2-59..R2-61, R2-64;
// duel-provider.md B.2 item 3). Each duel class only WIDENS what its goldfish provider restricts on a passive-opponent
// premise; the goldfish provider's answer is checked beside it, unchanged.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/CreatureGivingDuel.h"
#include "ai/duel/CritterLifegainDuel.h"
#include "ai/duel/MerfolkDuel.h"
#include "ai/duel/MillDuel.h"
#include "ai/duel/SpiritsDuel.h"
#include "ai/duel/StompyDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
void EnsureCardsLoadedW18()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefW(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardW(const std::string& name, int number)
{
    Card c = DefW(name).card;
    c.m_number = number;
    return c;
}

int PutW(GameState& s, const std::string& name, int controller, int number, bool tapped = false)
{
    Permanent p;
    p.card             = CardW(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

constexpr int kProj = GameState::kDuelProjectionBase;

GameState BaseW()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
}   // namespace

TEST_CASE("WP18 Mill duel: NeverCast lifted, Surgical's life-only pin lifted, ranking reads the real opponent list")
{
    EnsureCardsLoadedW18();
    const MillProvider gold;
    duelprov::OpponentProfile prof;
    prof.decklist = { { "Birds of Paradise", 1 }, { "Sylvan Scrying", 4 } };
    const MillDuel duel(prof);
    for (const char* n : { "Counterspell", "Drown in the Loch", "Fatal Push" })
    {
        CAPTURE(n);
        CHECK(gold.NeverCast(DefW(n)));
        CHECK_FALSE(duel.NeverCast(DefW(n)));
    }
    GameState s = BaseW();
    const CardDefinition& surgical = DefW("Surgical Extraction");
    CHECK(gold.LifeOnlyPhyrexianCast(s, surgical));
    CHECK_FALSE(duel.LifeOnlyPhyrexianCast(s, surgical));

    // A real duel state: the opponent's graveyard holds projections. Both names are legal now (one copy each in the
    // graveyard); the 4-of with one copy exposed is tier 0, so the pick follows the profile's copy counts.
    s.players[1].graveyard.push_back(CardW("Birds of Paradise", kProj + 3));
    s.players[1].graveyard.push_back(CardW("Sylvan Scrying", kProj + 4));
    auto pick = [&](const DecisionProvider& p)
    {
        std::vector<DecisionProvider::SurgicalTargetOption> t(2);
        t[0].owner = 1; t[0].name = "Birds of Paradise"; t[0].graveyard_copies = 1;
        t[1].owner = 1; t[1].name = "Sylvan Scrying";    t[1].graveyard_copies = 1;
        p.SurgicalTargetCandidates(s, t);
        REQUIRE(t.size() == 1);
        return t.front().name;
    };
    CHECK(pick(duel) == "Sylvan Scrying");
    duelprov::OpponentProfile prof2;
    prof2.decklist = { { "Birds of Paradise", 4 }, { "Sylvan Scrying", 1 } };
    const MillDuel duel2(prof2);
    CHECK(pick(duel2) == "Birds of Paradise");
}

TEST_CASE("WP18 Creature Giving duel: opponent-board and age-counter folds fail closed; War-Riders not free-gain; Orchard first")
{
    EnsureCardsLoadedW18();
    const CreatureGivingProvider gold;
    const CreatureGivingDuel duel(duelprov::OpponentProfile{});
    CHECK(gold.DominanceOpponentBoard() == DomDir::MoreDominates);
    CHECK(duel.DominanceOpponentBoard() == DomDir::EqualRequired);
    CHECK(gold.DominanceAxisDirection(DomAxis::AgeCounters) == DomDir::MoreDominates);
    CHECK(duel.DominanceAxisDirection(DomAxis::AgeCounters) == DomDir::EqualRequired);
    CHECK(duel.DominanceAxisDirection(DomAxis::PlusOnePlusOne) == gold.DominanceAxisDirection(DomAxis::PlusOnePlusOne));
    CHECK(gold.SacTutorFreeGainPut(DefW("Varchild's War-Riders")));
    CHECK_FALSE(duel.SacTutorFreeGainPut(DefW("Varchild's War-Riders")));
    CHECK(duel.SacTutorFreeGainPut(DefW("Suture Priest")) == gold.SacTutorFreeGainPut(DefW("Suture Priest")));

    GameState s = BaseW();
    s.players[0].library.push_back(CardW("Forbidden Orchard", 40));
    s.players[0].library.push_back(CardW("Forest", 41));
    s.players[0].library.push_back(CardW("Plains", 42));
    const CardParams& scry = DefW("Sylvan Scrying").params;
    const std::vector<std::string> g = gold.TutorCandidates(s, 0, scry);
    const std::vector<std::string> d = duel.TutorCandidates(s, 0, scry);
    REQUIRE(g.size() == 1);
    CHECK(g.front() == "Forbidden Orchard");
    REQUIRE(d.size() > 1);
    CHECK(d.front() == "Forbidden Orchard");
    CHECK(std::count(d.begin(), d.end(), std::string("Forbidden Orchard")) == 1);
    CHECK(std::find(d.begin(), d.end(), std::string("Forest")) != d.end());
}

TEST_CASE("WP18 Merfolk duel: kicked Tide Shaper targets every land, identical lands folded")
{
    EnsureCardsLoadedW18();
    const MerfolkProvider gold;
    const MerfolkDuel duel(duelprov::OpponentProfile{});
    GameState s = BaseW();
    PutW(s, "Island", 0, 1);
    PutW(s, "Forest", 1, kProj + 1);
    PutW(s, "Forest", 1, kProj + 2);              // field-identical to the first: folded
    PutW(s, "Forest", 1, kProj + 3, /*tapped=*/true);
    PutW(s, "Plains", 1, kProj + 4);
    PutW(s, "Island", 1, kProj + 5);
    CHECK(gold.KickedIslandizeTargets(s, 0).empty());   // an opposing Island exists: the goldfish offers none
    const std::vector<int> d = duel.KickedIslandizeTargets(s, 0);
    const std::set<int> got(d.begin(), d.end());
    CHECK(got == std::set<int>{ 1, kProj + 1, kProj + 3, kProj + 4, kProj + 5 });
}

TEST_CASE("WP18 Spirits duel: the post-combat main opens with the full menu in a real duel only")
{
    EnsureCardsLoadedW18();
    const SpiritsProvider gold;
    const SpiritsDuel duel(duelprov::OpponentProfile{});
    GameState s = BaseW();
    s.phase = Phase::PostCombatMain;
    PutW(s, "Plains", 0, 1);
    Action cast;
    cast.kind      = Action::Kind::CastFromHand;
    cast.card_name = "Mausoleum Wanderer";
    // Goldfish opponent (spawn numbers): neither class opens (no boast live).
    PutW(s, "Forest", 1, GameState::kFirstOppSpawnNumber);
    CHECK_FALSE(gold.RestrictedSecondMainLive(s));
    CHECK_FALSE(duel.RestrictedSecondMainLive(s));
    CHECK_FALSE(gold.RestrictedSecondMainAdmits(s, cast));
    // A real duel: the opponent's permanents are projections.
    PutW(s, "Forest", 1, kProj + 1);
    CHECK_FALSE(gold.RestrictedSecondMainLive(s));
    CHECK(duel.RestrictedSecondMainLive(s));
    CHECK(duel.RestrictedSecondMainAdmits(s, cast));
}

TEST_CASE("WP18 Stompy duel: no board-lethal short-circuit")
{
    EnsureCardsLoadedW18();
    const StompyProvider gold;
    const StompyDuel duel(duelprov::OpponentProfile{});
    CHECK(gold.UseLethalShortCircuit());
    CHECK_FALSE(duel.UseLethalShortCircuit());
}

TEST_CASE("WP19d Critter Lifegain duel: Heliod's lifelink target is searched over identity classes; the pin resolves")
{
    EnsureCardsLoadedW18();
    const CritterLifegainProvider gold;
    const CritterLifegainDuel duel(duelprov::OpponentProfile{});
    GameState s = BaseW();
    for (int k = 0; k < 4; ++k) { PutW(s, "Plains", 0, 20 + k); }
    PutW(s, "Heliod, Sun-Crowned", 0, 7);
    PutW(s, "Ajani's Pridemate", 0, 10);
    PutW(s, "Ajani's Pridemate", 0, 11);   // identical to #10: one class
    PutW(s, "Soul Warden", 0, 12);
    PutW(s, "Forest", 1, kProj + 1);       // a real duel
    auto lifelink_targets = [&](const DecisionProvider& p)
    {
        GameState t = s;
        t.m_provider = &p;
        std::multiset<int> out;
        for (const Action& a : TurnSolver::CollectActionsForTest(t, /*is_pre_combat=*/true))
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::GrantLifelink
                && a.chosen_x == 1)
            { out.insert(a.sac_victim_id); }
        }
        return out;
    };
    CHECK(lifelink_targets(gold) == std::multiset<int>{ 0 });
    CHECK(lifelink_targets(duel) == std::multiset<int>{ 10, 12 });
    CHECK(duel.SearchesLifelinkGrantTarget(s));
    CHECK_FALSE(gold.SearchesLifelinkGrantTarget(s));

    // The resolver: unpinned = the highest-power pick (a Pridemate); pinned = the named creature.
    {
        GameState t = s;
        ApplyPermAbility(t, 0, 7, PermAbilityMode::GrantLifelink);
        int granted = 0;
        for (const Permanent& p : t.battlefield) { if (p.temp_lifelink) { granted = p.card.m_number; } }
        CHECK(granted == 10);
    }
    {
        GameState t = s;
        const TapTargetPumpPinScope pin(12, 0);
        ApplyPermAbility(t, 0, 7, PermAbilityMode::GrantLifelink);
        int granted = 0;
        for (const Permanent& p : t.battlefield) { if (p.temp_lifelink) { granted = p.card.m_number; } }
        CHECK(granted == 12);
    }
}
