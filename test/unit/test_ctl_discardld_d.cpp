// Discard Land Destruction (2026-12-28), agent d: CONSUMING VAPORS.
//   "Target player sacrifices a creature of their choice. You gain life equal to that creature's toughness.
//    Rebound (If you cast this spell from your hand, exile it as it resolves. At the beginning of your next upkeep, you
//    may cast this card from exile without paying its mana cost.)"
// The edict (target_player_sacrifices_creature, Portal to Phyrexia's body factored into SacrificeCreaturesChosenBy),
// the last-known-toughness life gain (gain_life_sacrificed_toughness), the searched target player (the opponent base
// cast; the self target only when DecisionProvider::OffersEdictSelfTarget admits it) and REBOUND (rebound): the resolved
// hand cast is exiled into Player::suspended_cards flagged rebound, and the shared upkeep arrival path casts it free
// (CastOffRebound) on the searched per-arrival rank (the suspend-burn pin stream: 0 = cast at the opponent, self
// entries when admitted, DECLINE last).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProvider.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/CastLock.h"
#include "core/EffectHandler.h"
#include "core/EnvFlags.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelWire.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
void LoadD()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefD(const std::string& name)
{
    LoadD();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardD(const std::string& name, int number)
{
    Card c = DefD(name).card;
    c.m_number = number;
    return c;
}

Permanent& PutD(GameState& s, const std::string& name, int number, int ctrl, bool token = false)
{
    Permanent p;
    p.card = CardD(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.is_token = token;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

bool OnBf(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}

bool InCards(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

// A goldfish main phase: `swamps` untapped Swamps (the land drop made), 8 Swamps in the library.
GameState BaseD(int swamps)
{
    LoadD();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    for (int k = 0; k < swamps; ++k) { PutD(s, "Swamp", 700 + k, 0); }
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CardD("Swamp", 900 + k)); }
    return s;
}

// A pending rebound Vapors (number 800) due at our next upkeep, as ExileWithRebound leaves it.
void AddPendingVapors(GameState& s)
{
    SuspendedCard rb;
    rb.card = CardD("Consuming Vapors", 800);
    rb.arrive_turn = s.TurnSeq() + 1;
    rb.rebound = true;
    s.players[0].suspended_cards.push_back(rb);
}

// The executor's upkeep alone (GameEngine::UpkeepStep through the seam), on the NEXT turn (the untap's turn advance).
void ExecUpkeepNextTurnD(GameState& s, bool lock_us = false)
{
    s.turn_number += 1;
    s.spells_cast_this_turn = 0;
    s.phase = Phase::Beginning;
    if (lock_us) { ApplyCastLock(s, 0, false, false); }
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUpkeepStep(ge, s);
}

std::vector<Action> CastsD(const GameState& s)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Consuming Vapors") { out.push_back(a); } }
    return out;
}

// A provider that admits the edict's self target (a death-payoff / low-life list would).
class EdictSelfProvider : public GenericProvider
{
public:
    bool OffersEdictSelfTarget(const GameState&, const CardDefinition&) const override { return true; }
};
}   // namespace

TEST_CASE("DLD Vapors card data: the three params, the Rebound tag, and no other card carries them")
{
    const CardDefinition& v = DefD("Consuming Vapors");
    CHECK(v.params.target_player_sacrifices_creature == 1);
    CHECK(v.params.gain_life_sacrificed_toughness);
    CHECK(v.params.rebound);
    CHECK(v.params.targeting == Targeting::Player);
    CHECK(v.card.HasKeyword(Keyword::Rebound));
    CHECK(v.card.IsSorcery());
    CHECK(v.card.m_mana_cost.ManaValue() == 4);
    int carriers = 0;
    for (const std::string& n : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* c = CardDatabase::Instance().Lookup(n);
        if (c == nullptr) { continue; }
        if (c->params.target_player_sacrifices_creature > 0 || c->params.rebound || c->params.gain_life_sacrificed_toughness)
        { ++carriers; }
    }
    CHECK(carriers == 1);
}

// The opponent chooses (its fixed rule: tokens first), and the life is the victim's LAST-KNOWN toughness -- a +1/+1
// counter counts. FAIL-WITHOUT: the resolver, or the LKI read before the sacrifice (read after, the victim is gone).
TEST_CASE("DLD Vapors edict at the opponent: the opponent's pick, the last-known toughness as life")
{
    const CardDefinition& v = DefD("Consuming Vapors");
    GameState s = BaseD(0);
    PutD(s, "Llanowar Elves", 1500, 1, /*token=*/true);   // 1/1 token: the opponent's rule sacrifices it first
    PutD(s, "Goblin Guide", 1501, 1);
    GameState a = s;
    CHECK(ResolveTargetPlayerSacrificesCreatures(a, 0, v, /*player_target=*/1, /*self_pin=*/0) == 1);
    CHECK_FALSE(OnBf(a, 1500));
    CHECK(OnBf(a, 1501));
    CHECK(a.players[0].life == 21);
    CHECK(a.players[1].life == 20);

    GameState b = s;
    for (Permanent& p : b.battlefield) { if (p.card.m_number == 1500) { p.counters.Add(Counter::Type::PlusOnePlusOne, 2); } }
    CHECK(ResolveTargetPlayerSacrificesCreatures(b, 0, v, 1, 0) == 3);   // 3/3 as it last existed
    CHECK_FALSE(OnBf(b, 1500));
    CHECK(b.players[0].life == 23);

    // The executor (EffectHandler) resolves the same way.
    GameState e = s;
    StackEntry en;
    en.type = StackEntry::EntryType::Spell;
    en.source = CardD("Consuming Vapors", 800);
    en.controller_index = 0;
    en.player_target = 1;
    EffectHandler::Resolve(e, en, v);
    CHECK_FALSE(OnBf(e, 1500));
    CHECK(OnBf(e, 1501));
    CHECK(e.players[0].life == 21);
}

// No creature: nothing sacrificed, no life (the spell still resolves). The self target sacrifices OUR pinned creature
// and we gain its toughness; a planeswalker is never a victim. FAIL-WITHOUT: the self pin / creatures_only.
TEST_CASE("DLD Vapors edict: no creature, the self pin, creatures only")
{
    const CardDefinition& v = DefD("Consuming Vapors");
    GameState none = BaseD(0);
    CHECK(ResolveTargetPlayerSacrificesCreatures(none, 0, v, 1, 0) == 0);
    CHECK(none.players[0].life == 20);

    GameState s = BaseD(0);
    PutD(s, "Llanowar Elves", 5, 0);
    PutD(s, "Monastery Swiftspear", 6, 0);
    PutD(s, "Sorin the Mirthless", 7, 0);
    PutD(s, "Goblin Guide", 1501, 1);
    GameState a = s;
    CHECK(ResolveTargetPlayerSacrificesCreatures(a, 0, v, /*player_target=*/0, /*self_pin=*/6) == 2);
    CHECK_FALSE(OnBf(a, 6));
    CHECK(OnBf(a, 5));
    CHECK(OnBf(a, 1501));
    CHECK(a.players[0].life == 22);
    // Unpinned self (beyond the horizon only): the same fixed rule as the opponent's -- the smallest P+T (the Elves).
    GameState b = s;
    CHECK(ResolveTargetPlayerSacrificesCreatures(b, 0, v, 0, 0) == 1);
    CHECK_FALSE(OnBf(b, 5));

    const std::vector<int> victims = EdictVictimClasses(s, 0, /*fold=*/false, /*creatures_only=*/true);
    CHECK(victims == std::vector<int>{ 5, 6 });
    const std::vector<int> cruel = EdictVictimClasses(s, 0, /*fold=*/false);   // Cruel Reality: walkers count
    CHECK(std::find(cruel.begin(), cruel.end(), 7) != cruel.end());
}

// Portal to Phyrexia's edict still goes through the shared body unchanged (its own test, W1-8, pins it in full).
TEST_CASE("DLD Vapors: Portal to Phyrexia's edict is unchanged by the factoring")
{
    GameState s = BaseD(0);
    PutD(s, "Goblin Guide", 1501, 1);
    PutD(s, "Llanowar Elves", 1500, 1, true);
    PutD(s, "Monastery Swiftspear", 1502, 1);
    PutD(s, "Llanowar Elves", 5, 0);
    ResolveEachOpponentSacrificesCreaturesEtb(s, 0, 2);
    CHECK_FALSE(OnBf(s, 1500));    // the token first
    CHECK_FALSE(OnBf(s, 1502));    // then the smaller P+T (1/2 < 2/2)
    CHECK(OnBf(s, 1501));
    CHECK(OnBf(s, 5));             // never ours
    CHECK(s.players[0].life == 20);
}

// The cast's target is searched: the opponent base cast only under the prune (default ON, USER 2026-12-28; goldfish: no
// own death, no death payoff; MTG_EDICT_SELF_PRUNE=0 offers the self target), plus
// one self variant per own victim class when the provider admits it. FAIL-WITHOUT: the CollectActions post-pass.
TEST_CASE("DLD Vapors enumeration: the opponent base cast, self variants only when admitted")
{
    GameState s = BaseD(4);
    s.players[0].hand.push_back(CardD("Consuming Vapors", 800));
    PutD(s, "Llanowar Elves", 5, 0);
    PutD(s, "Monastery Swiftspear", 6, 0);
    // USER 2026-12-28: the prune is ON by default, so the goldfish (no own death, no death payoff) offers the opponent
    // base cast alone; MTG_EDICT_SELF_PRUNE=0 offers the self target too.
    const bool pruning = EnvOn("MTG_EDICT_SELF_PRUNE", true);
    const std::vector<Action> base = CastsD(s);
    if (pruning)
    {
        REQUIRE(base.size() == 1u);
        CHECK(base[0].player_target == 1);
    }
    else
    {
        CHECK(base.size() == 3u);
    }

    static const EdictSelfProvider selfp;
    GameState p = s;
    p.m_provider = &selfp;
    int opp = 0;
    std::set<int> self_victims;
    for (const Action& a : CastsD(p))
    {
        if (a.player_target != 0) { ++opp; }
        else { self_victims.insert(a.enchant_target); }
    }
    CHECK(opp == 1);
    CHECK(self_victims == std::set<int>{ 5, 6 });

    // Our life can lose the game (a duel side) and the spell gains life: the default admits the self target.
    GameState d = s;
    d.own_death_live = true;
    CHECK(CastsD(d).size() == 3u);
}

// REBOUND's zone, both worlds: a hand cast that resolves is exiled with rebound (due at TurnSeq() + 1), not filed in
// the graveyard; a spell not cast from hand goes to the graveyard. FAIL-WITHOUT: either redirect.
TEST_CASE("DLD Vapors rebound zone: executor and rollout exile the resolved hand cast with rebound")
{
    const CardDefinition& v = DefD("Consuming Vapors");
    GameState s = BaseD(4);
    s.players[0].hand.push_back(CardD("Consuming Vapors", 800));
    PutD(s, "Goblin Guide", 1501, 1);

    GameState ex = s;
    ex.players[0].hand.clear();   // the cast card is on the stack
    StackEntry en;
    en.type = StackEntry::EntryType::Spell;
    en.source = CardD("Consuming Vapors", 800);
    en.controller_index = 0;
    en.player_target = 1;
    EffectHandler::Resolve(ex, en, v);
    REQUIRE(ex.players[0].suspended_cards.size() == 1u);
    CHECK(ex.players[0].suspended_cards[0].rebound);
    CHECK(ex.players[0].suspended_cards[0].card.m_number == 800);
    CHECK(ex.players[0].suspended_cards[0].arrive_turn == ex.TurnSeq() + 1);
    CHECK_FALSE(InCards(ex.players[0].graveyard, 800));
    CHECK_FALSE(OnBf(ex, 1501));

    // Not cast from hand (a copy is never; a free cast from exile is the rebound cast itself): the graveyard.
    GameState nf = s;
    nf.players[0].hand.clear();
    StackEntry en2 = en;
    en2.cast_from_hand = false;
    EffectHandler::Resolve(nf, en2, v);
    CHECK(nf.players[0].suspended_cards.empty());
    CHECK(InCards(nf.players[0].graveyard, 800));

    int applied = 0;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        bool vap = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Consuming Vapors") { vap = true; } }
        if (!vap) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        REQUIRE(c.players[0].suspended_cards.size() == 1u);
        CHECK(c.players[0].suspended_cards[0].rebound);
        CHECK(c.players[0].suspended_cards[0].card.m_number == 800);
        CHECK(c.players[0].suspended_cards[0].arrive_turn == c.TurnSeq() + 1);
        CHECK_FALSE(InCards(c.players[0].graveyard, 800));
        CHECK_FALSE(OnBf(c, 1501));
        CHECK(c.players[0].life == 22);
        ++applied;
    }
    CHECK(applied == 1);
}

// The upkeep, LOCKSTEP: for each rank (0 = cast at the opponent, 1 = decline -- no own creature, so no self entries),
// the executor's UpkeepStep and the rollout's SimulateEndAndStartNextTurn give the same result and consume the pin.
// FAIL-WITHOUT: the ProcessSuspendArrivals rebound branch (the entry would be cast off suspend as a plain arrival).
TEST_CASE("DLD Vapors upkeep lockstep: cast or decline, executor and rollout agree")
{
    for (int pin : { 0, 1 })
    {
        CAPTURE(pin);
        GameState base = BaseD(4);
        base.phase = Phase::PostCombatMain;
        AddPendingVapors(base);
        PutD(base, "Goblin Guide", 1501, 1);
        TurnSolver::Plan plan;
        plan.suspend_burn_targets = { pin };
        TurnSolver::WritePostApplyStatePins(base, plan);
        CHECK(base.scripted_suspend_burn_targets == std::vector<int>{ pin });
        GameState roll = base;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
        GameState exec = base;
        ExecUpkeepNextTurnD(exec);
        for (const GameState* g : { &roll, &exec })
        {
            CHECK(g->players[0].suspended_cards.empty());
            CHECK(g->scripted_suspend_burn_targets.empty());
            if (pin == 0)
            {
                CHECK_FALSE(OnBf(*g, 1501));
                CHECK(g->players[0].life == 22);
                CHECK(InCards(g->players[0].graveyard, 800));
                CHECK_FALSE(InCards(g->exile, 800));
                CHECK(g->spells_cast_this_turn == 1);
            }
            else
            {
                CHECK(OnBf(*g, 1501));
                CHECK(g->players[0].life == 20);
                CHECK(InCards(g->exile, 800));
                CHECK_FALSE(InCards(g->players[0].graveyard, 800));
                CHECK(g->spells_cast_this_turn == 0);
            }
        }
    }
}

// A cast lock at the upkeep (Orim's Chant on us): the rebound cannot be cast, so it stays in exile for good.
TEST_CASE("DLD Vapors cast lock: a locked caster's rebound stays exiled")
{
    GameState s = BaseD(4);
    s.phase = Phase::PostCombatMain;
    AddPendingVapors(s);
    PutD(s, "Goblin Guide", 1501, 1);
    s.scripted_suspend_burn_targets = { 0 };   // even pinned to cast
    ExecUpkeepNextTurnD(s, /*lock_us=*/true);
    CHECK(s.players[0].suspended_cards.empty());
    CHECK(InCards(s.exile, 800));
    CHECK(OnBf(s, 1501));
    CHECK(s.spells_cast_this_turn == 0);
}

// The crossing FANS the rebound arrival on the shared per-arrival digit: rank 0 (cast at the opponent) first, decline
// last; with the self target admitted, one more crossing per own victim class. A pinned state crosses on its pin only.
// FAIL-WITHOUT: SuspendBurnUncoveredPending counting the rebound arrival (no fan: one unpinned crossing).
TEST_CASE("DLD Vapors fan: the rebound arrival is a searched crossing digit")
{
    GameState base = BaseD(4);
    base.phase = Phase::PostCombatMain;
    AddPendingVapors(base);
    PutD(base, "Goblin Guide", 1501, 1);
    const auto branches = TurnSolver::SuspendBurnBoundaryForTest(base);
    REQUIRE(branches.size() == 2u);
    CHECK(branches[0].first == std::vector<int>{ 0 });
    CHECK(branches[1].first == std::vector<int>{ 1 });
    CHECK_FALSE(OnBf(branches[0].second, 1501));
    CHECK(InCards(branches[0].second.players[0].graveyard, 800));
    CHECK(OnBf(branches[1].second, 1501));
    CHECK(InCards(branches[1].second.exile, 800));

    static const EdictSelfProvider selfp;
    GameState self = base;
    self.m_provider = &selfp;
    PutD(self, "Llanowar Elves", 5, 0);
    PutD(self, "Monastery Swiftspear", 6, 0);
    CHECK(TurnSolver::SuspendBurnBoundaryForTest(self).size() == 4u);   // opponent, Elves, Swiftspear, decline

    GameState pinned = base;
    pinned.scripted_suspend_burn_targets = { 1 };
    for (const auto& b : TurnSolver::SuspendBurnBoundaryForTest(pinned))
    {
        CHECK(b.first.empty());   // nothing left to decide
        CHECK(OnBf(b.second, 1501));
        CHECK(InCards(b.second.exile, 800));
    }

    // The executor's crossing node pins it on the state (a non-empty answer: the arrival has a choice).
    GameState node = base;
    const std::vector<int> chosen = TurnSolver::ChooseRealCrossingSuspendBurn(node, /*depth=*/1, /*max_turns=*/8,
                                                                               /*budget=*/nullptr, false);
    REQUIRE(chosen.size() == 1u);
    CHECK(node.scripted_suspend_burn_targets == chosen);
    GameState nothing = BaseD(4);
    CHECK(TurnSolver::ChooseRealCrossingSuspendBurn(nothing, 1, 8, nullptr, false).empty());
}

// The pending rebound is PUBLIC (an exiled card): it crosses the duel wire with its flag.
TEST_CASE("DLD Vapors duel wire: a rebound entry round-trips with its flag")
{
    GameState s = BaseD(0);
    AddPendingVapors(s);
    const duel::wire::PublicExport e = duel::wire::ExportOf(s, {}, "dld");
    const duel::wire::PublicExport w = duel::wire::ExportFromJson(duel::wire::ExportToJson(e));
    REQUIRE(w.seat[0].suspended.size() == 1u);
    CHECK(w.seat[0].suspended[0].rebound);
    CHECK(w.seat[0].suspended[0].card.m_number == 800);
    CHECK(w.seat[0].suspended[0].arrive_turn == s.TurnSeq() + 1);
}
