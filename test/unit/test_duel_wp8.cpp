// DUEL WP8 (docs/design/duel-audit-round2.md G10 part 2: R2-20, R2-21, R2-16, R2-49's aura-host bit): owner-side land
// verbs. Spreading Seas on an EE land makes it an Island in EE's OWN state (its mana is {U}, an "Enchant Forest" Aura on
// it falls off, a Seas'd fetch no longer fetches); White Orchid Phantom's "its controller may search for a basic" runs in
// EE's state (no placeholder in the destroyer's); EE's library searches reach the other side as the PublicView's
// `searched` bit, which makes Archive Trap free on that side's next turn.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"
#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int Count(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}

const duel::Msg* First(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    for (const duel::Msg& x : m) { if (x.kind == k) { return &x; } }
    return nullptr;
}

bool InGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

ManaPool TapFor(const GameState& s, int number)
{
    ManaPool pool;
    const Permanent& p = s.battlefield[static_cast<std::size_t>(Find(s, number))];
    AddSourceToPool(pool, s, *CardDatabase::Instance().LookupCached(p.card), -1, &p);
    return pool;
}
}  // namespace

TEST_CASE("Duel WP8 (R2-20): Spreading Seas on EE's Temple Garden strips Utopia Sprawl and the G/W mana in EE's state")
{
    LoadCards();
    GameState ee = Fresh();
    Real(ee, "Temple Garden", 3);
    Permanent& sprawl = Real(ee, "Utopia Sprawl", 4);
    sprawl.aura_attached_to = 3;
    Real(ee, "Wooded Foothills", 5);
    CHECK(TapFor(ee, 3).blue == 0);

    GameState mer = Fresh();
    const duel::Given g = duel::Project(mer, duel::Snapshot(ee));
    REQUIRE(Find(mer, duel::kProjBase + 3) >= 0);
    // R2-49's aura-host bit: the projected Sprawl knows its land.
    {
        bool hosted = false;
        for (const Permanent& p : mer.battlefield)
        { if (p.card.m_number == duel::kProjBase + 4) { hosted = p.aura_attached_to == duel::kProjBase + 3; } }
        CHECK(hosted);
    }
    // Merfolk enchants the Garden and the Foothills with Spreading Seas.
    Real(mer, "Spreading Seas", 50).aura_attached_to = duel::kProjBase + 3;
    Real(mer, "Spreading Seas", 51).aura_attached_to = duel::kProjBase + 5;
    const std::vector<duel::Msg> m = duel::Diff(mer, g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Island) == 2);
    CHECK(First(m, duel::MsgKind::Island)->amount == 1);

    CHECK(duel::Apply(ee, m));
    const int gi = Find(ee, 3);
    REQUIRE(gi >= 0);
    CHECK(LandTypeChangedToIsland(ee, ee.battlefield[static_cast<std::size_t>(gi)]));
    CHECK_FALSE(LandHasSubtypeNow(ee, ee.battlefield[static_cast<std::size_t>(gi)], "Forest"));
    CHECK(Find(ee, 4) < 0);            // Utopia Sprawl: attached to an illegal object (CR 704.5m)
    CHECK(InGraveyard(ee, 0, 4));
    const ManaPool pool = TapFor(ee, 3);
    CHECK(pool.blue == 1);
    CHECK(pool.green + pool.white + pool.wild == 0);
    // The Seas'd Foothills has lost its fetch ability (CR 305.7).
    CHECK_FALSE(PermAbilitySourceLive(ee, 0, 5, PermAbilityMode::SacLandSearch));

    // EE's next turn: the projected Seas carries the link from now on (the Apply mark is replaced).
    const duel::Given ge = duel::Project(ee, duel::Snapshot(mer));
    (void)ge;
    CHECK(ee.battlefield[static_cast<std::size_t>(Find(ee, 3))].islandize_target == 0);
    CHECK(LandTypeChangedToIsland(ee, ee.battlefield[static_cast<std::size_t>(Find(ee, 3))]));
    // The Seas leaves Merfolk's battlefield on EE's turn (EE destroys its projection): the Garden is a Garden again.
    ee.battlefield.erase(ee.battlefield.begin() + Find(ee, duel::kProjBase + 50));
    CHECK_FALSE(LandTypeChangedToIsland(ee, ee.battlefield[static_cast<std::size_t>(Find(ee, 3))]));
}

TEST_CASE("Duel WP8 (R2-20): a Seas that leaves on Merfolk's own turn sends Island off")
{
    LoadCards();
    GameState ee = Fresh();
    Real(ee, "Forest", 3);
    GameState mer = Fresh();
    (void)duel::Project(mer, duel::Snapshot(ee));
    Real(mer, "Spreading Seas", 50).aura_attached_to = duel::kProjBase + 3;
    // Merfolk's next turn: the Seas is already there at the projection, then it goes: Island off.
    const duel::Given g = duel::Project(mer, duel::Snapshot(ee));
    REQUIRE(g.island.size() == 1);
    mer.battlefield.erase(mer.battlefield.begin() + Find(mer, 50));
    const std::vector<duel::Msg> m = duel::Diff(mer, g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Island) == 1);
    CHECK(First(m, duel::MsgKind::Island)->amount == 0);
    ee.battlefield[static_cast<std::size_t>(Find(ee, 3))].islandize_target = 3;   // as an earlier "on" left it
    ee.deck_has_islandize = true;
    duel::Apply(ee, m);
    CHECK_FALSE(LandTypeChangedToIsland(ee, ee.battlefield[static_cast<std::size_t>(Find(ee, 3))]));
}

TEST_CASE("Duel WP8 (R2-21): White Orchid Phantom gives EE a tapped basic and a shuffle; no placeholder on Spirits' side")
{
    LoadCards();
    GameState ee = Fresh();
    Real(ee, "Temple Garden", 3);
    ee.players[0].library.push_back(CardOf("Forest", 20));
    ee.players[0].library.push_back(CardOf("Enchanted Evening", 21));
    ee.players[0].library.push_back(CardOf("Plains", 22));
    const std::size_t lib0 = ee.players[0].library.size();
    const std::uint64_t sc0 = ee.search_count;

    GameState spi = Fresh();
    const duel::Given g = duel::Project(spi, duel::Snapshot(ee));
    ResolveEtbDestroyNonbasicLandOptional(spi, 0, "", "White Orchid Phantom");
    CHECK(Find(spi, duel::kProjBase + 3) < 0);
    for (const Permanent& p : spi.battlefield) { CHECK(p.card.m_name.str() != "Opponent Basic Land"); }
    const std::vector<duel::Msg> m = duel::Diff(spi, g, duel::Channel::Full);
    REQUIRE(Count(m, duel::MsgKind::Destroy) == 1);
    REQUIRE(Count(m, duel::MsgKind::SearchBasic) == 1);

    CHECK(duel::Apply(ee, m));
    CHECK(Find(ee, 3) < 0);
    CHECK(InGraveyard(ee, 0, 3));
    CHECK(ee.players[0].library.size() == lib0 - 1);
    int basics = 0;
    for (const Permanent& p : ee.battlefield)
    {
        if (p.controller_index != 0 || !p.card.IsLand()) { continue; }
        CHECK(p.card.m_number < duel::kProjBase);
        CHECK(p.tapped);
        ++basics;
    }
    CHECK(basics == 1);
    CHECK(ee.search_count > sc0);   // the shuffle (and so the searched bit for Spirits' view)
}

TEST_CASE("Duel WP8 (R2-16): Archive Trap is free on Mill's turn after EE searched its library; not otherwise")
{
    LoadCards();
    const CardDefinition* trap = CardDatabase::Instance().Lookup("Archive Trap");
    REQUIRE(trap != nullptr);
    AIEngine   eng{ MulliganProfile::DefaultProfile(), 3, 20 };
    GameEngine ge{ eng };

    GameState ee = Fresh();
    Real(ee, "Wooded Foothills", 5);
    ee.players[0].library.push_back(CardOf("Forest", 20));
    ee.players[0].library.push_back(CardOf("Plains", 22));
    const std::uint64_t seen = ee.search_count;   // what the driver recorded when Mill last viewed EE
    // EE cracks the fetch (its own turn, or the end of Mill's).
    const CardDefinition* fh = CardDatabase::Instance().Lookup("Wooded Foothills");
    ee.battlefield.erase(ee.battlefield.begin() + Find(ee, 5));
    PerformFetch(ee, 0, fh->params, "Forest", LandEntryTap::ForcedTapped);
    REQUIRE(ee.search_count != seen);

    duel::PublicView v = duel::Snapshot(ee);
    v.searched = ee.search_count != seen;   // the driver's bit
    GameState mill = Fresh();
    (void)duel::Project(mill, v);
    CHECK(mill.duel_opp_searched);
    MtgTestSeam::GeUntapStep(ge, mill);
    CHECK(mill.opponent_searched_library_this_turn);
    CHECK_FALSE(mill.duel_opp_searched);
    CHECK(IsArchiveTrapAlternative(*trap, mill, "archive_trap_zero"));
    // The turn after (no new search): full price again.
    v.searched = false;
    (void)duel::Project(mill, v);
    MtgTestSeam::GeUntapStep(ge, mill);
    CHECK_FALSE(IsArchiveTrapAlternative(*trap, mill, "archive_trap_zero"));
}
