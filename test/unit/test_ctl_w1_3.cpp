// Control decks W1-3 (2026-12-24): spell resolvers + engine fixes E8 / E9 / E15 / E30.
// Every TEST_CASE name starts with "W1-3 " so the integrator can run `mtg-test -tc='W1-3*'`.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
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
    CHECK(rend.params.destroy_target_non_subtype == "Spirit");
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
