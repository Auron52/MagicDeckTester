// Control decks W1-3 (2026-12-24): spell resolvers + engine fixes E8 / E9 / E15 / E30.
// Every TEST_CASE name starts with "W1-3 " so the integrator can run `mtg-test -tc='W1-3*'`.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/RevelationPackages.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& W3Def(const std::string& name)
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
const GenericProvider& W3Gen()
{
    static const GenericProvider p;
    return p;
}
GameState W3Board(int library = 10, const std::string& filler = "Island")
{
    GameState s;
    s.m_provider          = &W3Gen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < library; ++k)
    {
        Card c = W3Def(filler).card;
        c.m_number = 900 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
int W3Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card             = W3Def(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int W3Index(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
int W3CountNamed(const GameState& s, const std::string& name, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && p.card.m_name.str() == name) { ++n; } }
    return n;
}
int W3CountSubtype(const GameState& s, const std::string& sub, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && CardHasSubtype(p.card, sub)) { ++n; } }
    return n;
}
Card W3Card(const std::string& name, int number)
{
    Card c = W3Def(name).card;
    c.m_number = number;
    return c;
}
}   // namespace

// ================================================================================================================
// E15 -- ResolveCreatureRemovalAt fires the dies cascade (destroy) and the leave triggers (exile)
// ================================================================================================================

TEST_CASE("W1-3 E15: Fatal Push destroying a creature runs its dies trigger (Tukatongue Thallid -> Saproling)")
{
    GameState s = W3Board();
    const int bi = W3Put(s, "Tukatongue Thallid", 11);
    REQUIRE(W3CountSubtype(s, "Saproling") == 0);
    ResolveCreatureRemovalAt(s, bi, W3Def("Fatal Push"), /*caster=*/0, /*pin=*/-1);
    CHECK(W3Index(s, 11) < 0);
    CHECK(s.creature_died_this_turn);                    // morbid: set only by the dies cascade
    CHECK(W3CountSubtype(s, "Saproling") == 1);          // the dies trigger made its token
    bool in_gy = false;
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == 11) { in_gy = true; } }
    CHECK(in_gy);
}

TEST_CASE("W1-3 E15: Swords to Plowshares exiling a creature fires its leave trigger (Keldon Marauders' 1 damage)")
{
    GameState s = W3Board();
    const int bi = W3Put(s, "Keldon Marauders", 12);
    ResolveCreatureRemovalAt(s, bi, W3Def("Swords to Plowshares"), /*caster=*/0, /*pin=*/-1);
    CHECK(W3Index(s, 12) < 0);
    CHECK(s.players[1].life == 19);                      // the LTB ping hit the opponent's face
    CHECK_FALSE(s.creature_died_this_turn);              // exiled, not dead
    CHECK(s.players[0].life == 20 + 3);                  // Swords' rider: its controller (us) gains its power
}

// ================================================================================================================
// E9 -- a dynamic burn amount counts the CASTER's permanents, not the active player's
// ================================================================================================================

TEST_CASE("W1-3 E9: Skred cast on the other side's turn counts its CASTER's snow permanents")
{
    GameState s = W3Board();
    s.active_player_index = 1;                           // the opponent's turn: we cast Skred at instant speed
    W3Put(s, "Snow-Covered Island", 21, 0);
    W3Put(s, "Snow-Covered Island", 22, 0);
    W3Put(s, "Snow-Covered Mountain", 23, 0);
    W3Put(s, "Snow-Covered Forest", 24, 1);              // the opponent's single snow land
    const CardDefinition& skred = W3Def("Skred");
    CHECK(DynamicBurnAmount(skred, s, 0) == 3);
    CHECK(DynamicBurnAmount(skred, s, 1) == 1);
    CHECK(CreatureBurnDamage(skred, s, 0) == 3);
    CHECK(CreatureBurnDamage(skred, s) == 1);            // the default caster is the active player
    CHECK(DynamicBurnAmount(W3Def("Lightning Bolt"), s, 0) == -1);   // a fixed-amount burn

    // The executor resolves the amount for entry.controller_index: 3 damage kills a 3-toughness creature.
    W3Put(s, "Keldon Marauders", 31, 1);                 // 3/3 under the opponent
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Skred", 41);
    e.controller_index = 0;
    Target t;
    t.type            = Target::Type::Permanent;
    t.permanent_index = W3Index(s, 31);
    e.targets.push_back(t);
    EffectHandler::Resolve(s, e, skred);
    const int bi = W3Index(s, 31);
    CHECK((bi < 0 || s.battlefield[static_cast<std::size_t>(bi)].damage == 3));
}

// ================================================================================================================
// E8 -- Skred's target is a searched fixed-burn pin (one plan variant per legal creature, either side)
// ================================================================================================================

TEST_CASE("W1-3 E8: Skred fans one plan variant per legal creature; no player pin; resolution hits the pinned one")
{
    GameState s = W3Board();
    W3Put(s, "Snow-Covered Mountain", 21, 0);
    W3Put(s, "Snow-Covered Island", 22, 0, /*tapped=*/true);
    W3Put(s, "Keldon Marauders", 31, 1);
    W3Put(s, "Tukatongue Thallid", 32, 1);
    W3Put(s, "Tukatongue Thallid", 33, 0);
    s.players[0].hand.push_back(W3Card("Skred", 41));
    const CardDefinition& skred = W3Def("Skred");
    CHECK(CreatureOnlyDynamicBurn(skred));
    CHECK(FixedTargetedBurn(skred));
    CHECK(FixedBurnSearchEnabled(s, skred));             // never provider-gated

    const std::vector<FixedBurnPin> legal = FixedBurnCandidates(s, 0, skred);
    std::set<int> firsts;
    for (const FixedBurnPin& p : legal) { firsts.insert(p.first); CHECK(p.second == -2); }
    CHECK(firsts == std::set<int>{ 31, 32, 33 });        // no 0 (opponent) / -1 (self) player pin

    std::set<int> planned;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Skred") { continue; }
            FixedBurnPin bp;
            REQUIRE(DecodeFixedBurnPin(a.tutor_target.str(), bp));
            planned.insert(bp.first);
        }
    }
    CHECK(planned == std::set<int>{ 31, 32, 33 });

    // Resolution (the shared ResolveFixedBurnPin both worlds call): 2 snow permanents -> 2 damage to the pin.
    GameState r = s;
    const FixedBurnPin to_marauders{ 31, -2, -1 };
    CHECK(ResolveFixedBurnPin(r, 0, skred, to_marauders, DynamicBurnAmount(skred, r, 0)));
    CHECK(r.battlefield[static_cast<std::size_t>(W3Index(r, 31))].damage == 2);
    // A player pin is not a legal Skred target.
    GameState r2 = s;
    CHECK_FALSE(ResolveFixedBurnPin(r2, 0, skred, FixedBurnPin{ 0, -2, -1 }, 2));
    CHECK(r2.players[1].life == 20);
}

// ================================================================================================================
// Go for the Throat / Rend Flesh -- the Fatal Push family with restrictions instead of an MV cap
// ================================================================================================================

TEST_CASE("W1-3 Go for the Throat / Rend Flesh: no MV cap; nonartifact / non-Spirit restrictions; searched target")
{
    const CardDefinition& gftt = W3Def("Go for the Throat");
    const CardDefinition& rend = W3Def("Rend Flesh");
    CHECK(gftt.params.destroy_target_creature_max_mv == CardParams::kDestroyAnyManaValue);
    CHECK(gftt.params.destroy_target_nonartifact);
    CHECK(rend.params.destroy_target_non_subtype == std::vector<std::string>{ "Spirit" });
    CHECK(CardHasSubtype(rend.card, "Arcane"));

    GameState s = W3Board();
    W3Put(s, "Azami, Lady of Scrolls", 31, 1);           // MV 5, nonartifact, not a Spirit
    W3Put(s, "Ornithopter of Paradise", 32, 1);          // an artifact creature
    W3Put(s, "Hinata, Dawn-Crowned", 33, 1);             // a Spirit
    auto legal = [&](const CardDefinition& d, int num)
    { return MillRemovalTargetLegal(s, 0, d, s.battlefield[static_cast<std::size_t>(W3Index(s, num))]); };
    CHECK(legal(gftt, 31));
    CHECK_FALSE(legal(gftt, 32));
    CHECK(legal(gftt, 33));
    CHECK(legal(rend, 31));
    CHECK(legal(rend, 32));
    CHECK_FALSE(legal(rend, 33));
    CHECK_FALSE(legal(W3Def("Fatal Push"), 31));         // the family's MV cap still binds Push

    // Resolution: the shared ResolveCreatureRemovalAt destroys a legal target and refuses an illegal one.
    GameState r = s;
    ResolveCreatureRemovalAt(r, W3Index(r, 32), gftt, 0, -1);
    CHECK(W3Index(r, 32) >= 0);                          // artifact: stays
    ResolveCreatureRemovalAt(r, W3Index(r, 31), gftt, 0, -1);
    CHECK(W3Index(r, 31) < 0);                           // destroyed
}

// ================================================================================================================
// Consuming Corruption / Ire of Kaminari -- dynamic amounts for the caster
// ================================================================================================================

TEST_CASE("W1-3 Consuming Corruption: X = Swamps the caster controls; creature-or-walker pins; gain X on resolution")
{
    const CardDefinition& cc = W3Def("Consuming Corruption");
    GameState s = W3Board();
    W3Put(s, "Swamp", 21, 0);
    W3Put(s, "Swamp", 22, 0);
    W3Put(s, "Swamp", 23, 0);
    W3Put(s, "Swamp", 24, 1);                            // the opponent's Swamp does not count
    W3Put(s, "Island", 25, 0);
    // A trigger-free 3/3 (CI fix: Keldon Marauders' ltb_damage_any pinged the caster when it died, so the life check
    // read 22, not the gain).
    W3Put(s, "Linvala, Shield of Sea Gate", 31, 1);
    W3Put(s, "Gideon, Ally of Zendikar", 32, 1);
    CHECK(DynamicBurnAmount(cc, s, 0) == 3);
    CHECK(CreatureOnlyDynamicBurn(cc));
    std::set<int> firsts;
    for (const FixedBurnPin& p : FixedBurnCandidates(s, 0, cc)) { firsts.insert(p.first); }
    CHECK(firsts == std::set<int>{ 31, 32 });            // the creature and the walker; no player

    // Executor resolution with the plan's pin: 3 damage to the Marauders, we gain 3.
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Consuming Corruption", 41);
    e.controller_index = 0;
    e.tutor_target     = EncodeFixedBurnPin(FixedBurnPin{ 31, -2, -1 });
    GameState r = s;
    EffectHandler::Resolve(r, e, cc);
    CHECK(W3Index(r, 31) < 0);                           // 3 damage on a 3/3: dead
    CHECK(r.players[0].life == 23);
    // An illegal target on resolution: nothing resolves, no life.
    GameState g = s;
    g.battlefield.erase(g.battlefield.begin() + W3Index(g, 31));
    EffectHandler::Resolve(g, e, cc);
    CHECK(g.players[0].life == 20);
}

TEST_CASE("W1-3 Ire of Kaminari: damage = Arcane cards in the caster's graveyard")
{
    const CardDefinition& ire = W3Def("Ire of Kaminari");
    GameState s = W3Board();
    s.players[0].graveyard.push_back(W3Card("Lava Spike", 51));
    s.players[0].graveyard.push_back(W3Card("Desperate Ritual", 52));
    s.players[0].graveyard.push_back(W3Card("Lightning Bolt", 53));    // not Arcane
    s.players[1].graveyard.push_back(W3Card("Lava Spike", 54));        // the opponent's: not counted
    CHECK(DynamicBurnAmount(ire, s, 0) == 2);
    CHECK(DynamicBurnAmount(ire, s, 1) == 1);
    CHECK_FALSE(CreatureOnlyDynamicBurn(ire));
    CHECK(FixedTargetedBurn(ire));
    // Executor, the face route (goldfish default): 2 to the opponent.
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Ire of Kaminari", 41);
    e.controller_index = 0;
    Target t;
    t.type         = Target::Type::Player;
    t.player_index = 1;
    e.targets.push_back(t);
    EffectHandler::Resolve(s, e, ire);
    CHECK(s.players[1].life == 18);
}

// ================================================================================================================
// Mutilate -- symmetric -X/-X, X = the caster's Swamps at resolution
// ================================================================================================================

TEST_CASE("W1-3 Mutilate: every creature gets -X/-X (X = the caster's Swamps); executor and rollout agree")
{
    const CardDefinition& mut = W3Def("Mutilate");
    GameState s = W3Board();
    W3Put(s, "Swamp", 21, 0);
    W3Put(s, "Swamp", 22, 0);
    W3Put(s, "Swamp", 23, 0);
    W3Put(s, "Swamp", 24, 0);
    W3Put(s, "Swamp", 25, 1);                            // the opponent's Swamp does not count
    W3Put(s, "Keldon Marauders", 31, 1);                 // 3/3: dies at -4
    W3Put(s, "Tukatongue Thallid", 32, 0);               // ours too (symmetric)
    W3Put(s, "Azami, Lady of Scrolls", 33, 1);           // 0/2? whatever its toughness, <= 4 dies
    s.players[0].hand.push_back(W3Card("Mutilate", 41));

    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Mutilate", 41);
    e.controller_index = 0;
    GameState ex = s;
    ex.players[0].hand.clear();
    EffectHandler::Resolve(ex, e, mut);
    CHECK(W3Index(ex, 31) < 0);
    CHECK(W3Index(ex, 32) < 0);
    CHECK(W3CountSubtype(ex, "Saproling") == 1);         // the Thallid's dies trigger (the token enters after)

    // The rollout's apply of the same cast.
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Mutilate") { continue; }
        found = true;
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        CHECK(W3Index(ro, 31) < 0);
        CHECK(W3Index(ro, 32) < 0);
        CHECK(W3CountSubtype(ro, "Saproling") == 1);
        break;
    }
    CHECK(found);
}

// ================================================================================================================
// Flow of Knowledge -- draw per Island the caster controls, then the searched discard-two fan
// ================================================================================================================

TEST_CASE("W1-3 Flow of Knowledge: draws one per Island the CASTER controls, then discards two; the fan is searched")
{
    const CardDefinition& flow = W3Def("Flow of Knowledge");
    CHECK(flow.params.put_back_from_hand == 2);          // the loader routes post_draw_discard onto the put-back fan
    GameState s = W3Board(12, "Mountain");
    for (int k = 0; k < 5; ++k) { W3Put(s, "Island", 21 + k, 0); }
    W3Put(s, "Island", 30, 1);                           // the opponent's Island does not count
    CHECK(SpellDrawCount(s, flow.params, 0) == 5);
    CHECK(SpellDrawUpperBound(s, flow.params, 0) == 6);
    s.active_player_index = 1;
    CHECK(SpellDrawCount(s, flow.params, 0) == 5);       // off-turn: the caster's Islands
    CHECK(SpellDrawCount(s, flow.params) == 1);          // the default reads the active player
    s.active_player_index = 0;

    s.players[0].hand.push_back(W3Card("Lightning Bolt", 61));
    s.players[0].hand.push_back(W3Card("Fatal Push", 62));
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Flow of Knowledge", 41);
    e.controller_index = 0;
    GameState r = s;
    const std::size_t lib0 = r.players[0].library.size();
    EffectHandler::Resolve(r, e, flow);
    CHECK(r.players[0].library.size() == lib0 - 5);
    CHECK(r.players[0].hand.size() == 2 + 5 - 2);
    CHECK(r.players[0].graveyard.size() == 2 + 1);       // the two discards + Flow itself

    // The search fans WHICH two are discarded (several putback_choice variants for the Flow cast).
    s.players[0].hand.push_back(W3Card("Flow of Knowledge", 41));
    std::set<int> choices;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        { if (a.card_name.str() == "Flow of Knowledge") { choices.insert(p.putback_choice); } }
    }
    CHECK(choices.size() > 1);
}

// ================================================================================================================
// Timely Reinforcements -- two independent resolution-time conditions
// ================================================================================================================

TEST_CASE("W1-3 Timely Reinforcements: life only when behind on life, Soldiers only when behind on creatures")
{
    const CardDefinition& tr = W3Def("Timely Reinforcements");
    auto resolve = [&](GameState g)
    {
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = W3Card("Timely Reinforcements", 41);
        e.controller_index = 0;
        EffectHandler::Resolve(g, e, tr);
        return g;
    };
    GameState s = W3Board();
    s.players[0].life = 12;
    W3Put(s, "Keldon Marauders", 31, 1);                 // they have 1 creature, we have 0
    GameState a = resolve(s);
    CHECK(a.players[0].life == 18);
    CHECK(W3CountSubtype(a, "Soldier") == 3);

    GameState even = s;
    even.players[0].life = 20;                           // equal life: no gain
    W3Put(even, "Tukatongue Thallid", 32, 0);            // equal creatures: no tokens
    GameState b = resolve(even);
    CHECK(b.players[0].life == 20);
    CHECK(W3CountSubtype(b, "Soldier") == 0);

    // The rollout's helper is the same function: ApplyCastCreatesTokens.
    GameState c = s;
    ApplyCastCreatesTokens(c, 0, tr);
    CHECK(c.players[0].life == 18);
    CHECK(W3CountSubtype(c, "Soldier") == 3);
}

// ================================================================================================================
// Approach of the Second Sun -- the per-game cast count, the win on a second cast from hand, else 7th from the top
// ================================================================================================================

TEST_CASE("W1-3 Approach of the Second Sun: the cast is counted, cast #1 goes 7th from the top (+7), cast #2 from hand wins")
{
    const CardDefinition& ap = W3Def("Approach of the Second Sun");
    REQUIRE(ap.params.win_on_named_recast_from_hand);
    auto resolve = [&](GameState g, bool from_hand)
    {
        StackEntry e;
        e.type             = StackEntry::EntryType::Spell;
        e.source           = W3Card("Approach of the Second Sun", 41);
        e.controller_index = 0;
        e.cast_from_hand   = from_hand;
        EffectHandler::Resolve(g, e, ap);
        return g;
    };
    auto lib_index = [](const GameState& g, int num)
    {
        for (std::size_t i = 0; i < g.players[0].library.size(); ++i)
        { if (g.players[0].library[i].m_number == num) { return static_cast<int>(i); } }
        return -1;
    };
    auto in_gy = [](const GameState& g, int num)
    {
        for (const Card& c : g.players[0].graveyard) { if (c.m_number == num) { return true; } }
        return false;
    };

    GameState s = W3Board(10);
    CHECK(s.players[0].named_recast_casts == 0);
    FireOnCastTriggers(s, ap, 7);                        // the cast chokepoint counts it (before it resolves)
    CHECK(s.players[0].named_recast_casts == 1);
    FireOnCastTriggers(s, W3Def("Mutilate"), 4);         // another name: not counted
    CHECK(s.players[0].named_recast_casts == 1);

    // Cast #1 resolves: seventh from the top (index 6), not the graveyard; +7 life; no win.
    GameState a = resolve(s, true);
    CHECK_FALSE(a.won_by_effect);
    CHECK(lib_index(a, 41) == 6);
    CHECK_FALSE(in_gy(a, 41));
    CHECK(a.players[0].life == 27);
    CHECK(a.players[0].library.size() == 11);

    // Fewer than six cards below: the bottom (ruling).
    GameState shortlib = W3Board(3);
    shortlib.players[0].named_recast_casts = 1;
    GameState sb = resolve(shortlib, true);
    CHECK(lib_index(sb, 41) == 3);

    // Cast #2 from hand: the count shows another cast this game -> we win.
    GameState two = s;
    two.players[0].named_recast_casts = 2;
    GameState w = resolve(two, true);
    CHECK(w.won_by_effect);
    CHECK(OpponentHasLost(w));

    // ...but not when this cast was not from hand.
    GameState nh = resolve(two, false);
    CHECK_FALSE(nh.won_by_effect);
    CHECK(lib_index(nh, 41) == 6);

    // The dominance snapshot sees the count (a state with one prior cast is not the one with none).
    GameState k0 = W3Board(10);
    k0.step = Step::Untap;
    GameState k1 = k0;
    k1.players[0].named_recast_casts = 1;
    const dominance::DomSnap d0 = dominance::Build(k0, W3Gen());
    const dominance::DomSnap d1 = dominance::Build(k1, W3Gen());
    if (d0.comparable && d1.comparable) { CHECK(d0.exact != d1.exact); }

    // The rollout's apply of the same cast: counted at the cast, then 7th from the top.
    GameState r = W3Board(10, "Plains");
    for (int k = 0; k < 7; ++k) { W3Put(r, "Plains", 21 + k, 0); }
    r.players[0].hand.push_back(W3Card("Approach of the Second Sun", 41));
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Approach of the Second Sun") { continue; }
        found = true;
        GameState ro = r;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        CHECK(ro.players[0].named_recast_casts == 1);
        CHECK(lib_index(ro, 41) == 6);
        CHECK_FALSE(in_gy(ro, 41));
        CHECK(ro.players[0].life == 27);
        CHECK_FALSE(ro.won_by_effect);
        GameState ro2 = r;
        ro2.players[0].named_recast_casts = 1;           // a previous Approach this game
        TurnSolver::ApplyPlan(ro2, p, /*is_pre_combat=*/true);
        CHECK(ro2.won_by_effect);
        break;
    }
    CHECK(found);
}

// ================================================================================================================
// Imperial Recruiter -- ETB tutor to hand for a creature with power 2 or less; the pick is the searched tutor axis
// ================================================================================================================

TEST_CASE("W1-3 Imperial Recruiter: power filter on printed power; the cast fans one variant per legal name")
{
    const CardDefinition& ir = W3Def("Imperial Recruiter");
    CHECK(ir.params.tutor_max_power == 2);
    CHECK(TutorNumericFilterOk(W3Def("Tukatongue Thallid").card, ir.params));      // 0/1
    CHECK(TutorNumericFilterOk(W3Def("Recruiter of the Guard").card, ir.params));  // 1/1
    CHECK_FALSE(TutorNumericFilterOk(W3Def("Keldon Marauders").card, ir.params));  // 3/3
    CHECK_FALSE(TutorNumericFilterOk(W3Def("Mutilate").card, ir.params));          // no power at all

    GameState s = W3Board(0);
    const char* lib[] = { "Keldon Marauders", "Tukatongue Thallid", "Island", "Recruiter of the Guard" };
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(W3Card(lib[k], 900 + k)); }
    for (int k = 0; k < 3; ++k) { W3Put(s, "Mountain", 21 + k, 0); }
    s.players[0].hand.push_back(W3Card("Imperial Recruiter", 41));
    // The legal names: exactly the two power <= 2 creatures (the provider's ranked list, deduplicated).
    std::set<std::string> picks;
    for (const std::string& c : RankedTutorCandidates(ResolveProvider(s), s, 0, ir.params)) { picks.insert(c); }
    CHECK(picks.count("Tukatongue Thallid") == 1);
    CHECK(picks.count("Recruiter of the Guard") == 1);
    CHECK(picks.count("Keldon Marauders") == 0);   // power 3: not a legal pick
    CHECK(picks.count("Island") == 0);
    CHECK(picks.size() == 2);
    // The cast fans the generic index tutor axis (Plan::tutor_choice, a rank into that list resolved at the plan's own
    // state; -1 = the front): one plan per legal name. (CI fix: the pick rides tutor_choice, not Action::tutor_target.)
    std::set<int> choices;
    std::string seen_plans;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Imperial Recruiter") { continue; }
        choices.insert(p.tutor_choice);
        seen_plans += " [tc=" + std::to_string(p.tutor_choice) + " tt=" + p.actions[0].tutor_target.str() + "]";
    }
    INFO("Imperial Recruiter plans:", seen_plans);
    CHECK(choices == std::set<int>{ -1, 1 });
}

// ================================================================================================================
// Debt to the Deathless -- drain 2X, gain the total; X is a searched axis over the whole range
// ================================================================================================================

TEST_CASE("W1-3 Debt to the Deathless: each opponent loses 2X, we gain it; every X 1..max is a cast variant")
{
    const CardDefinition& debt = W3Def("Debt to the Deathless");
    CHECK(debt.params.drain_x_each_opponent_multiplier == 2);
    GameState s = W3Board(10);
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = W3Card("Debt to the Deathless", 41);
    e.controller_index = 0;
    e.chosen_x         = 3;
    GameState a = s;
    EffectHandler::Resolve(a, e, debt);
    CHECK(a.players[1].life == 14);
    CHECK(a.players[0].life == 26);
    CHECK(a.opponent_lost_life_this_turn);

    // X = 0 is a no-op.
    GameState z = s;
    ResolveDrainXEachOpponent(z, 0, debt, 0);
    CHECK(z.players[1].life == 20);
    CHECK(z.players[0].life == 20);

    // The provider admits the whole range (not the generic single max-X value).
    const std::vector<int> xs = W3Gen().XCandidates(s, debt, 4);
    CHECK(xs == std::vector<int>{ 1, 2, 3, 4 });

    // The cast fans one variant per X: 7 lands = {W}{W}{B}{B} + X up to 3.
    GameState r = W3Board(10);
    for (int k = 0; k < 4; ++k) { W3Put(r, "Plains", 21 + k, 0); }
    for (int k = 0; k < 3; ++k) { W3Put(r, "Swamp", 31 + k, 0); }
    r.players[0].hand.push_back(W3Card("Debt to the Deathless", 41));
    std::set<int> seen;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Debt to the Deathless") { continue; }
        seen.insert(p.actions[0].chosen_x);
        if (p.actions[0].chosen_x == 3)
        {
            GameState ro = r;
            TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
            CHECK(ro.players[1].life == 14);
            CHECK(ro.players[0].life == 26);
        }
    }
    CHECK(seen == std::set<int>{ 1, 2, 3 });
}

// ================================================================================================================
// Increasing Ambition -- one card from hand; a flashback cast fetches a searched two-card package
// ================================================================================================================

TEST_CASE("W1-3 Increasing Ambition: the flashback cast fans one variant per two-card package and fetches it")
{
    const CardDefinition& ia = W3Def("Increasing Ambition");
    CHECK(ia.params.tutor_count_if_cast_from_graveyard == 2);
    auto in_hand = [](const GameState& g, const std::string& nm)
    {
        for (const Card& c : g.players[0].hand) { if (c.m_name.str() == nm) { return true; } }
        return false;
    };
    auto in_exile = [](const GameState& g, int num)
    {
        for (const Card& c : g.exile) { if (c.m_number == num) { return true; } }
        return false;
    };
    GameState s = W3Board(0);
    const char* lib[] = { "Mutilate", "Keldon Marauders", "Tukatongue Thallid" };
    for (int k = 0; k < 3; ++k) { s.players[0].library.push_back(W3Card(lib[k], 900 + k)); }

    // Executor: a flashback-cast entry carrying a package fetches both, then the spell is exiled.
    {
        GameState g = s;
        StackEntry e;
        e.type                = StackEntry::EntryType::Spell;
        e.source              = W3Card("Increasing Ambition", 41);
        e.controller_index    = 0;
        e.cast_with_flashback = true;
        e.tutor_target        = revpkg::EncodePackage(0, { "Keldon Marauders", "Mutilate" });
        EffectHandler::Resolve(g, e, ia);
        CHECK(in_hand(g, "Keldon Marauders"));
        CHECK(in_hand(g, "Mutilate"));
        CHECK_FALSE(in_hand(g, "Tukatongue Thallid"));
        CHECK(g.players[0].library.size() == 1);
        CHECK(in_exile(g, 41));
    }

    // Rollout: the graveyard cast fans every 2-multiset of the three classes (3), each fetching its package.
    GameState r = s;
    for (int k = 0; k < 8; ++k) { W3Put(r, "Swamp", 21 + k, 0); }   // {7}{B}
    r.players[0].graveyard.push_back(W3Card("Increasing Ambition", 41));
    std::set<std::string> emitted;
    for (const Action& a : TurnSolver::CollectActionsForTest(r, /*is_pre_combat=*/true))
    {
        if (a.kind != Action::Kind::CastFromGraveyard || a.card_name.str() != "Increasing Ambition") { continue; }
        CHECK(revpkg::IsPackage(a.tutor_target.str()));
        emitted.insert(a.tutor_target.str());
    }
    CHECK(emitted.size() == 3);                          // the emitter: every 2-subset of the three classes
    std::set<std::string> pkgs;
    std::string ia_plans;                                // every plan holding an Ambition graveyard cast (diagnostic)
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromGraveyard)
            {
                ia_plans += " [n=" + std::to_string(p.actions.size()) + " tt=" + a.tutor_target.str()
                          + " tc=" + std::to_string(p.tutor_choice) + " bp=" + std::to_string(p.bp_choice) + "]";
            }
        }
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::CastFromGraveyard) { continue; }
        const std::string enc = p.actions[0].tutor_target.str();
        REQUIRE(revpkg::IsPackage(enc));
        pkgs.insert(enc);
        const std::vector<std::string> names = revpkg::DecodePackage(enc);
        REQUIRE(names.size() == 2);
        GameState ro = r;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        CHECK(in_hand(ro, names[0]));
        CHECK(in_hand(ro, names[1]));
        CHECK(in_exile(ro, 41));
    }
    INFO("plans with a graveyard cast:", ia_plans);
    CHECK(pkgs.size() == 3);
}

// ================================================================================================================
// Creeping Renaissance -- the chosen permanent type is a searched pin; everything of that type returns
// ================================================================================================================

TEST_CASE("W1-3 Creeping Renaissance: one variant per owned permanent type (+ none), each returns that type")
{
    const CardDefinition& cr = W3Def("Creeping Renaissance");
    REQUIRE(cr.params.gy_return_all_of_chosen_type);
    GameState s = W3Board(3, "Forest");
    s.players[0].graveyard.push_back(W3Card("Tukatongue Thallid", 61));
    s.players[0].graveyard.push_back(W3Card("Forest", 62));
    s.players[0].graveyard.push_back(W3Card("Keldon Marauders", 63));
    s.players[0].graveyard.push_back(W3Card("Mutilate", 64));          // a sorcery: never returned

    const std::vector<std::string> menu = ChosenTypePinMenu(s, 0);
    CHECK(std::find(menu.begin(), menu.end(), "CR:Creature") != menu.end());
    CHECK(std::find(menu.begin(), menu.end(), "CR:Land") != menu.end());
    CHECK(std::find(menu.begin(), menu.end(), "CR:Battle") == menu.end());   // folded into CR:-
    CHECK(std::find(menu.begin(), menu.end(), "CR:-") != menu.end());

    auto hand_count = [](const GameState& g) { return static_cast<int>(g.players[0].hand.size()); };
    GameState a = s;
    ResolveReturnAllOfChosenType(a, 0, cr, "CR:Creature");
    CHECK(hand_count(a) == 2);
    CHECK(a.players[0].graveyard.size() == 2);
    GameState b = s;
    ResolveReturnAllOfChosenType(b, 0, cr, "CR:Land");
    CHECK(hand_count(b) == 1);
    GameState c = s;
    ResolveReturnAllOfChosenType(c, 0, cr, "CR:-");
    CHECK(hand_count(c) == 0);

    // Executor resolution reads the pin on the entry.
    GameState e = s;
    StackEntry en;
    en.type             = StackEntry::EntryType::Spell;
    en.source           = W3Card("Creeping Renaissance", 41);
    en.controller_index = 0;
    en.tutor_target     = "CR:Creature";
    EffectHandler::Resolve(e, en, cr);
    CHECK(hand_count(e) == 2);

    // Rollout: the hand cast fans one variant per menu entry; no unpinned cast is left.
    GameState r = s;
    for (int k = 0; k < 5; ++k) { W3Put(r, "Forest", 21 + k, 0); }
    r.players[0].hand.push_back(W3Card("Creeping Renaissance", 41));
    std::set<std::string> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Creeping Renaissance") { continue; }
        pins.insert(p.actions[0].tutor_target.str());
        if (p.actions[0].tutor_target.str() == "CR:Creature")
        {
            GameState ro = r;
            TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
            int creatures = 0;
            for (const Card& h : ro.players[0].hand) { if (ZoneCardHasType(h, CardType::Creature)) { ++creatures; } }
            CHECK(creatures == 2);
        }
    }
    CHECK(pins.count("") == 0);
    CHECK(pins.count("CR:Creature") == 1);
    CHECK(pins.count("CR:Land") == 1);
    CHECK(pins.count("CR:-") == 1);
}

// ================================================================================================================
// Pack Hunt -- the target creature (by name class) is a searched pin; all same-name library copies (up to 3) to hand
// ================================================================================================================

TEST_CASE("W1-3 Pack Hunt: one variant per creature name class; fetches up to three copies; fizzles without its target")
{
    const CardDefinition& ph = W3Def("Pack Hunt");
    CHECK(ph.params.tutor_same_name_as_target_count == 3);
    GameState s = W3Board(0);
    for (int k = 0; k < 4; ++k) { s.players[0].library.push_back(W3Card("Tukatongue Thallid", 900 + k)); }
    s.players[0].library.push_back(W3Card("Forest", 950));
    W3Put(s, "Tukatongue Thallid", 31, 0);
    W3Put(s, "Tukatongue Thallid", 32, 0);          // same name: one class
    W3Put(s, "Keldon Marauders", 33, 1);            // the opponent's creature is a legal target too
    const std::vector<std::string> pins = PackHuntTargetPins(s);
    CHECK(pins.size() == 2);
    CHECK(std::find(pins.begin(), pins.end(), "PH31") != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), "PH33") != pins.end());

    GameState a = s;
    ResolvePackHunt(a, 0, ph, "PH31");
    CHECK(a.players[0].hand.size() == 3);           // up to three of the four copies
    CHECK(a.players[0].library.size() == 2);

    GameState none = s;
    ResolvePackHunt(none, 0, ph, "PH33");           // no Marauders in our library: a pure shuffle
    CHECK(none.players[0].hand.empty());

    GameState gone = s;
    gone.battlefield.erase(gone.battlefield.begin() + W3Index(gone, 31));
    ResolvePackHunt(gone, 0, ph, "PH31");           // target gone: nothing happens
    CHECK(gone.players[0].hand.empty());
    CHECK(gone.players[0].library.size() == 5);

    // Rollout: the cast fans one variant per class, each fetching its name.
    GameState r = s;
    for (int k = 0; k < 4; ++k) { W3Put(r, "Forest", 21 + k, 0); }
    r.players[0].hand.push_back(W3Card("Pack Hunt", 41));
    std::set<std::string> seen;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Pack Hunt") { continue; }
        seen.insert(p.actions[0].tutor_target.str());
        if (p.actions[0].tutor_target.str() == "PH31")
        {
            GameState ro = r;
            TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
            int thallids = 0;
            for (const Card& h : ro.players[0].hand) { if (h.m_name.str() == "Tukatongue Thallid") { ++thallids; } }
            CHECK(thallids == 3);
        }
    }
    CHECK(seen == std::set<std::string>{ "PH31", "PH33" });
}

// ================================================================================================================
// Silundi Vision / Peer Through Depths -- the cast look-take dig; the pick is the searched etb-dig axis
// ================================================================================================================

TEST_CASE("W1-3 Silundi Vision: takes a legal instant/sorcery from the top six, rest to the bottom; every pick searched")
{
    const CardDefinition& sv = W3Def("Silundi Vision");
    CHECK(sv.params.cast_dig_count == 6);
    CHECK(sv.params.cast_dig_bottom_random);
    CHECK(W3Def("Peer Through Depths").params.cast_dig_count == 5);
    auto lib = [](GameState& g)
    {
        const char* top[] = { "Island", "Mutilate", "Keldon Marauders", "Flow of Knowledge", "Island", "Island", "Swamp" };
        for (int k = 0; k < 7; ++k) { g.players[0].library.push_back(W3Card(top[k], 900 + k)); }
    };
    GameState s = W3Board(0);
    lib(s);

    // Executor: one of the two legal cards to hand; the other five looked-at cards to the bottom (Swamp now on top).
    GameState e = s;
    StackEntry en;
    en.type             = StackEntry::EntryType::Spell;
    en.source           = W3Card("Silundi Vision", 41);
    en.controller_index = 0;
    EffectHandler::Resolve(e, en, sv);
    REQUIRE(e.players[0].hand.size() == 1);
    const std::string took = e.players[0].hand[0].m_name.str();
    CHECK((took == "Mutilate" || took == "Flow of Knowledge"));
    CHECK(e.players[0].library.size() == 6);
    CHECK(e.players[0].library[0].m_name.str() == "Swamp");

    // Rollout: the cast fans one plan per legal pick (the etb-dig axis), each taking a different card.
    GameState r = s;
    for (int k = 0; k < 3; ++k) { W3Put(r, "Island", 21 + k, 0); }
    r.players[0].hand.push_back(W3Card("Silundi Vision", 41));
    std::set<std::string> taken;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(r, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].card_name.str() != "Silundi Vision") { continue; }
        GameState ro = r;
        TurnSolver::ApplyPlan(ro, p, /*is_pre_combat=*/true);
        for (const Card& h : ro.players[0].hand)
        { if (h.m_name.str() == "Mutilate" || h.m_name.str() == "Flow of Knowledge") { taken.insert(h.m_name.str()); } }
    }
    CHECK(taken == std::set<std::string>{ "Mutilate", "Flow of Knowledge" });
}
