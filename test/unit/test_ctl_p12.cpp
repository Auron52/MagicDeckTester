// Control-deck package P12 (logs/control-decks): SPELL COPY, both rules concepts.
//   * "CAST A COPY" (CR 707.12 -- fires cast triggers): Isochron Scepter's generic route. Every instant / sorcery
//     imprint is copy-castable; the copy's choices are the hand cast's own variant fan (TurnSolver::CastCopyVariants),
//     one ImprintCopyCast activation per variant, encoded "#CC ..." (TurnSolver::EncodeCastCopyOption); the executor
//     casts it through CastSpellFromHand (CastRiders::cast_copy), the rollout through the apply_one free recursion.
//     Additional costs (kicker ...) join the activation cost (CastCopyAdditionalManaCost).
//   * "COPY A SPELL, NEW TARGETS" (CR 707.10 -- not cast): replicate on a spell (CardParams::spell_replicate_cost,
//     Shattering Spree) -- SplitReplicatePins, PushSpellCopies, ReplicateTargetSets, ReplicateClassMembers, the cost
//     in both apply worlds.
//   * The P13 fix: ImprintCopyCast variants are distinct plans (both plan-signature builders key tutor_target).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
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

void LoadP12()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP12(const std::string& name)
{
    LoadP12();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP12(const std::string& name, int number)
{
    Card c = DefP12(name).card;
    c.m_number = number;
    return c;
}

Permanent& PutP12(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = CardP12(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int CountName(const std::vector<Card>& zone, const std::string& name)
{
    return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                          [&name](const Card& c) { return c.m_name.str() == name; }));
}

int TappedOwn(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 0 && p.tapped && p.card.m_name.str() == name) { ++n; } }
    return n;
}

void ResolveAllP12(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState BaseP12()
{
    LoadP12();
    GameState s;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}

GameState RunExecutorP12(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveAllP12);
    return exec;
}

TurnSolver::Plan PlanOfP12(const Action& a)
{
    TurnSolver::Plan p;
    p.actions.push_back(a);
    p.land_decided = true;
    return p;
}

std::vector<Action> ScepterActsP12(const std::vector<Action>& acts)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::ImprintCopyCast)
        { out.push_back(a); }
    }
    return out;
}

// A Scepter (number 1) imprinting `imprint`, over `mountains` untapped Mountains (numbers 20..).
GameState ScepterBoard(const std::string& imprint, int mountains)
{
    GameState s = BaseP12();
    for (int i = 0; i < mountains; ++i) { PutP12(s, "Mountain", 20 + i); }
    PutP12(s, "Isochron Scepter", 1).lens_imprinted_land = DefP12(imprint).card.m_name;
    return s;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// "Cast a copy": the option encoding.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P12 cast-copy option: encode / decode round-trips every field a copy carries")
{
    LoadP12();
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = std::string("Boros Charm");
    a.hand_index = 0;
    a.tutor_target = std::string("@burn/x \"quoted\"");
    a.chosen_x = 3;
    a.enchant_target = 41;
    a.soulfire_own_targets = 2;
    a.kicked = true;
    a.kick_count = 2;
    a.replicate_count = 1;
    a.scry_pin = 5;
    a.player_target = 1;
    a.draw_target = 1;
    a.browbeat_flip = 1;
    a.attach_equip_id = 77;
    a.dies_tuck = 1;
    a.legend_keep = 2;
    const std::string enc = TurnSolver::EncodeCastCopyOption(a);
    CHECK(TurnSolver::IsCastCopyOption(enc));
    CHECK_FALSE(TurnSolver::IsCastCopyOption("@burn/0"));
    const Action b = TurnSolver::DecodeCastCopyOption(enc);
    REQUIRE(b.kind == Action::Kind::CastFromHand);
    CHECK(b.card_name.str() == "Boros Charm");
    CHECK(b.def == &DefP12("Boros Charm"));
    CHECK(b.hand_index == 0);
    CHECK(b.tutor_target.str() == a.tutor_target.str());
    CHECK(b.chosen_x == 3);
    CHECK(b.enchant_target == 41);
    CHECK(b.soulfire_own_targets == 2);
    CHECK(b.kicked);
    CHECK(b.kick_count == 2);
    CHECK(b.replicate_count == 1);
    CHECK(b.scry_pin == 5);
    CHECK(b.player_target == 1);
    CHECK(b.draw_target == 1);
    CHECK(b.browbeat_flip == 1);
    CHECK(b.attach_equip_id == 77);
    CHECK(b.dies_tuck == 1);
    CHECK(b.legend_keep == 2);
    // Malformed / truncated -> no cast: the default Action (its kind is CastFromHand, the enum's first value, so the
    // sentinel is the EMPTY card name and null def; every caller also requires card_name == the imprinted card's).
    for (const char* bad : { "#CC \"Boros Charm\"", "garbage" })
    {
        const Action d = TurnSolver::DecodeCastCopyOption(bad);
        CHECK(d.card_name.empty());
        CHECK(d.def == nullptr);
    }
}

TEST_CASE("P12 CastCopyAdditionalManaCost: kicker, multikicker, spell replicate and strive -- nothing else")
{
    const ManaCost none = CastCopyAdditionalManaCost(DefP12("Boros Charm"), false, 0, -1, 0);
    CHECK(none.ManaValue() == 0);
    const ManaCost kick = CastCopyAdditionalManaCost(DefP12("Saproling Migration"), true, 0, -1, 0);
    CHECK(kick.generic == 4);
    CHECK(kick.ManaValue() == 4);
    CHECK(CastCopyAdditionalManaCost(DefP12("Saproling Migration"), false, 0, -1, 0).ManaValue() == 0);
    const ManaCost rep = CastCopyAdditionalManaCost(DefP12("Shattering Spree"), false, 0, 2, 0);
    CHECK(rep.red == 2);
    CHECK(rep.ManaValue() == 2);
}

// ---------------------------------------------------------------------------------------------------------------
// "Cast a copy": the generic Scepter route.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P12 Isochron generic route: a Boros Charm imprint offers one activation per hand-cast variant")
{
    GameState s = ScepterBoard("Boros Charm", 2);
    const std::vector<Action> variants = TurnSolver::CastCopyVariants(s, 0, DefP12("Boros Charm"), true);
    REQUIRE(variants.size() >= 2);   // at least the 4-damage mode and the indestructible mode
    std::set<int> modes;
    for (const Action& v : variants)
    {
        CHECK(v.kind == Action::Kind::CastFromHand);
        CHECK(v.hand_index == 0);
        CHECK_FALSE(v.free_cast);
        CHECK(v.cost.ManaValue() == 0);
        modes.insert(v.chosen_x);
    }
    CHECK(modes.count(1) == 1);   // the damage mode
    CHECK(modes.count(2) == 1);   // the indestructible mode
    const std::vector<Action> acts = ScepterActsP12(TurnSolver::CollectActionsForTest(s, true));
    REQUIRE(acts.size() == variants.size());
    std::set<std::string> pins;
    for (const Action& a : acts)
    {
        CHECK(TurnSolver::IsCastCopyOption(a.tutor_target.str()));
        CHECK(a.cost.ManaValue() == 2);   // the {2}; Boros Charm has no additional cost
        pins.insert(a.tutor_target.str());
    }
    CHECK(pins.size() == acts.size());
    // {2} unaffordable -> nothing.
    s.battlefield[0].tapped = true;
    CHECK(ScepterActsP12(TurnSolver::CollectActionsForTest(s, true)).empty());
}

TEST_CASE("P12 Isochron generic route: every Boros Charm copy variant plays out identically in both worlds")
{
    const GameState s = ScepterBoard("Boros Charm", 2);
    const std::vector<Action> acts = ScepterActsP12(TurnSolver::CollectActionsForTest(s, true));
    REQUIRE_FALSE(acts.empty());
    bool four = false;
    for (const Action& a : acts)
    {
        const Action inner = TurnSolver::DecodeCastCopyOption(a.tutor_target.str());
        INFO("variant: mode ", inner.chosen_x, " target ", inner.enchant_target);
        const TurnSolver::Plan plan = PlanOfP12(a);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        const GameState exec = RunExecutorP12(s, plan);
        CHECK(roll.players[1].life == exec.players[1].life);
        CHECK(roll.players[0].life == exec.players[0].life);
        CHECK(roll.spells_cast_this_turn == 1);                  // the copy was CAST (CR 707.12)
        CHECK(exec.spells_cast_this_turn == 1);
        CHECK(roll.next_token_number == exec.next_token_number); // one minted copy in each world
        for (const GameState* g : std::vector<const GameState*>{ &roll, &exec })
        {
            CHECK(CountName(g->players[0].graveyard, "Boros Charm") == 0);   // the copy ceased to exist
            CHECK(CountName(g->players[0].hand, "Boros Charm") == 0);
            CHECK(g->stack.empty());
            CHECK(TappedOwn(*g, "Mountain") == 2);                          // the {2}, nothing for the copy
            CHECK(TappedOwn(*g, "Isochron Scepter") == 1);
        }
        if (inner.chosen_x == 1 && inner.enchant_target == 0 && roll.players[1].life == 16) { four = true; }
    }
    CHECK(four);   // the 4-damage mode is among the variants and deals 4
}

TEST_CASE("P12 Isochron generic route: a kicker is an additional cost the copy still pays")
{
    // Saproling Migration ({1}{G} sorcery, kicker {4}): the unkicked copy costs the {2}; the kicked one {2} + {4}.
    {
        const GameState s = ScepterBoard("Saproling Migration", 3);
        const std::vector<Action> acts = ScepterActsP12(TurnSolver::CollectActionsForTest(s, true));
        REQUIRE_FALSE(acts.empty());
        for (const Action& a : acts)
        { CHECK_FALSE(TurnSolver::DecodeCastCopyOption(a.tutor_target.str()).kicked); }   // {6} unaffordable
    }
    const GameState s = ScepterBoard("Saproling Migration", 6);
    const std::vector<Action> acts = ScepterActsP12(TurnSolver::CollectActionsForTest(s, true));
    const Action* kicked = nullptr;
    for (const Action& a : acts)
    { if (TurnSolver::DecodeCastCopyOption(a.tutor_target.str()).kicked) { kicked = &a; } }
    REQUIRE(kicked != nullptr);
    CHECK(kicked->cost.ManaValue() == 6);
    const TurnSolver::Plan plan = PlanOfP12(*kicked);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = RunExecutorP12(s, plan);
    for (const GameState* g : std::vector<const GameState*>{ &roll, &exec })
    {
        INFO("world: ", g == &roll ? "rollout" : "executor");
        CHECK(TappedOwn(*g, "Mountain") == 6);
        CHECK(g->battlefield.size() == s.battlefield.size() + 4);   // the kicked copy's four Saprolings
        CHECK(CountName(g->players[0].graveyard, "Saproling Migration") == 0);
    }
    CHECK(roll.next_token_number == exec.next_token_number);
}

TEST_CASE("P12 Isochron generic route: an {X} imprint's copy has X = 0; a counterspell imprint offers nothing")
{
    GameState s = ScepterBoard("Unexpectedly Absent", 2);
    PutP12(s, "Mind Stone", 40, /*ctrl=*/1);
    for (const Action& v : TurnSolver::CastCopyVariants(s, 0, DefP12("Unexpectedly Absent"), true))
    { CHECK(v.chosen_x == 0); }   // CR 107.3b
    for (const Action& a : ScepterActsP12(TurnSolver::CollectActionsForTest(s, true)))
    { CHECK(TurnSolver::DecodeCastCopyOption(a.tutor_target.str()).chosen_x == 0); }

    GameState c = ScepterBoard("Counterspell", 2);
    CHECK(TurnSolver::CastCopyVariants(c, 0, DefP12("Counterspell"), true).empty());
    CHECK(ScepterActsP12(TurnSolver::CollectActionsForTest(c, true)).empty());
}

TEST_CASE("P12 P13 fix: Isochron copy variants are distinct plans (the plan signature keys the variant)")
{
    const GameState s = ScepterBoard("Boros Charm", 2);
    const std::size_t want = ScepterActsP12(TurnSolver::CollectActionsForTest(s, true)).size();
    REQUIRE(want >= 2);
    std::set<std::string> seen;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::ImprintCopyCast)
            { seen.insert(a.tutor_target.str()); }
        }
    }
    // Before the fix every variant folded into ONE plan. (>= 2, not == want: an outcome-identical pair -- the
    // indestructible and double-strike modes with no creature to receive them -- may still meet some other,
    // board-keyed dedup; the 4-damage mode never does.)
    CHECK(seen.size() >= 2);
    CHECK(seen.size() <= want);
}

// ---------------------------------------------------------------------------------------------------------------
// "Copy a spell, new targets": the helpers.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P12 SplitReplicatePins: an FV set splits per copy; any other pin is kept by every copy")
{
    const std::vector<std::string> a = SplitReplicatePins("FV5,7,9", 2);
    REQUIRE(a.size() == 3);
    CHECK(a[0] == "FV5");
    CHECK(a[1] == "FV7");
    CHECK(a[2] == "FV9");
    const std::vector<std::string> b = SplitReplicatePins("FV5", 2);
    REQUIRE(b.size() == 3);
    CHECK(b[0] == "FV5");
    CHECK(b[1].empty());
    CHECK(b[2].empty());
    const std::vector<std::string> c = SplitReplicatePins("@burn/0", 1);
    REQUIRE(c.size() == 2);
    CHECK(c[0] == "@burn/0");
    CHECK(c[1] == "@burn/0");
    CHECK(SplitReplicatePins("", 0).size() == 1);
}

TEST_CASE("P12 ReplicateTargetSets: distinct sets of 2..max, members of a class taken in order")
{
    const std::vector<std::vector<int>> classes = { { 1, 2 }, { 3 } };
    const std::vector<std::vector<int>> sets = ReplicateTargetSets(classes, 3);
    REQUIRE(sets.size() == 3);
    CHECK(sets[0] == std::vector<int>{ 1, 2 });
    CHECK(sets[1] == std::vector<int>{ 1, 3 });
    CHECK(sets[2] == std::vector<int>{ 1, 2, 3 });
    CHECK(ReplicateTargetSets(classes, 1).empty());          // size 1 is the plain cast
    CHECK(ReplicateTargetSets(classes, 9).size() == 3);      // bounded by the targets that exist
    CHECK(ReplicateTargetSets({ { 4 } }, 5).empty());        // one target: no copy can take a new one
}

TEST_CASE("P12 ReplicateClassMembers: the representative first, then its identical twins only")
{
    GameState s = BaseP12();
    PutP12(s, "Mind Stone", 40, 1);
    PutP12(s, "Goblin Guide", 41, 1);
    PutP12(s, "Mind Stone", 42, 1);
    const std::vector<int> cls = ReplicateClassMembers(s, 40);
    REQUIRE_FALSE(cls.empty());
    CHECK(cls.front() == 40);
    CHECK(std::find(cls.begin(), cls.end(), 41) == cls.end());
    CHECK(std::find(cls.begin(), cls.end(), 42) != cls.end());
    CHECK(ReplicateClassMembers(s, 999).empty());
}

TEST_CASE("P12 PushSpellCopies: k copies above the original, each a never-cast copy with its own pin")
{
    GameState s = BaseP12();
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CardP12("Shattering Spree", 7);
    e.controller_index = 0;
    e.tutor_target = std::string("FV40");
    e.cast_from_hand = true;
    s.stack.push_back(e);
    PushSpellCopies(s, 0, { "FV41", "FV42" });
    REQUIRE(s.stack.size() == 3);
    CHECK_FALSE(s.stack[0].is_copy);
    CHECK(s.stack[0].tutor_target == "FV40");
    for (std::size_t i = 1; i < 3; ++i)
    {
        CHECK(s.stack[i].is_copy);
        CHECK_FALSE(s.stack[i].cast_copy);
        CHECK_FALSE(s.stack[i].cast_from_hand);
        CHECK(s.stack[i].source.m_number == 7);
    }
    CHECK(s.stack[1].tutor_target == "FV41");
    CHECK(s.stack[2].tutor_target == "FV42");   // top of the stack: resolves first
    CHECK(s.spells_cast_this_turn == 0);                // copies are not cast
}

// ---------------------------------------------------------------------------------------------------------------
// "Copy a spell, new targets": Shattering Spree's replicate in both apply worlds.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P12 Shattering Spree: the spell replicate cost is validated at load and read into the params")
{
    const CardDefinition& d = DefP12("Shattering Spree");
    REQUIRE(d.params.spell_replicate_cost.has_value());
    CHECK(d.params.spell_replicate_cost->red == 1);
    CHECK(d.params.spell_replicate_cost->ManaValue() == 1);
    CHECK(d.card.IsSorcery());
}

TEST_CASE("P12 Shattering Spree executor: a pinned replicate x2 pays {R}{R}{R} and pushes two copies")
{
    GameState s = BaseP12();
    for (int i = 0; i < 3; ++i) { PutP12(s, "Mountain", 20 + i); }
    PutP12(s, "Mind Stone", 40, 1);
    PutP12(s, "Mind Stone", 41, 1);
    PutP12(s, "Mind Stone", 42, 1);
    s.players[0].hand.push_back(CardP12("Shattering Spree", 7));
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    ManaPool avail = AvailableManaPool(s);
    MtgTestSeam::CastReplicatedFromHand(eng, s, s.players[0].hand.back(), avail, "FV40,41,42", 2);
    CHECK(TappedOwn(s, "Mountain") == 3);
    CHECK(s.spells_cast_this_turn == 1);
    int originals = 0, copies = 0;
    std::set<std::string> pins;
    for (const StackEntry& e : s.stack)
    {
        if (e.source.m_name.str() != "Shattering Spree") { continue; }
        (e.is_copy ? copies : originals) += 1;
        pins.insert(e.tutor_target);
    }
    CHECK(originals == 1);
    CHECK(copies == 2);
    CHECK(pins == std::set<std::string>{ "FV40", "FV41", "FV42" });
    ResolveAllP12(s);
    CHECK(CountName(s.players[0].graveyard, "Shattering Spree") == 1);   // only the card; the copies ceased
}

TEST_CASE("P12 Shattering Spree: the replicate cost and the copies are in lockstep in both worlds")
{
    GameState s = BaseP12();
    for (int i = 0; i < 3; ++i) { PutP12(s, "Mountain", 20 + i); }
    PutP12(s, "Mind Stone", 40, 1);
    PutP12(s, "Mind Stone", 41, 1);
    PutP12(s, "Mind Stone", 42, 1);
    s.players[0].hand.push_back(CardP12("Shattering Spree", 7));
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = std::string("Shattering Spree");
    a.def = &DefP12("Shattering Spree");
    a.hand_index = 0;
    a.tutor_target = std::string("FV40,41,42");
    a.replicate_count = 2;
    a.cost.red = 3;
    a.is_noncreature = true;
    const TurnSolver::Plan plan = PlanOfP12(a);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = RunExecutorP12(s, plan);
    for (const GameState* g : std::vector<const GameState*>{ &roll, &exec })
    {
        INFO("world: ", g == &roll ? "rollout" : "executor");
        CHECK(TappedOwn(*g, "Mountain") == 3);
        CHECK(g->spells_cast_this_turn == 1);
        CHECK(CountName(g->players[0].graveyard, "Shattering Spree") == 1);
        CHECK(CountName(g->players[0].hand, "Shattering Spree") == 0);
        CHECK(g->stack.empty());
    }
    CHECK(roll.next_token_number == exec.next_token_number);
    // INTEGRATOR (P1a): with ResolveDestroyTarget wired, add: all three Mind Stones destroyed in both worlds.
}
