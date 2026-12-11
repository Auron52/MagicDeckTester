// The two-process duel's building blocks (src/duel/DuelProc.h): the frame channel with nested callbacks, and the
// scratch-state import from a public-state export.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelProc.h"
#include "duel/DuelRunner.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <thread>

#ifndef _WIN32
#include <unistd.h>

TEST_CASE("Duel proc: a call is answered, with a nested callback served while it waits")
{
    int a2b[2], b2a[2];
    REQUIRE(::pipe(a2b) == 0);
    REQUIRE(::pipe(b2a) == 0);
    duel::proc::FrameChannel driver(b2a[0], a2b[1]);
    duel::proc::FrameChannel server(a2b[0], b2a[1]);
    driver.Start();
    server.Start();
    std::thread srv([&]
    {
        const std::string sid = server.AcceptNewSession();
        CHECK(sid == "duel-7");
        duel::proc::WireSession s(server, sid);
        s.SetHandler([&](const std::string& t, const duel::wire::json& req) -> duel::wire::json
        {
            if (t == "turn")
            {
                // The turn's owner asks the other side for its blocks, mid-turn.
                const duel::wire::json r = s.Call("blocks", { { "atk", req.at("atk") } });
                return { { "msgs", duel::wire::json::array() }, { "blocked", r.at("plan") } };
            }
            if (t == "close") { return duel::wire::json::object(); }
            throw duel::wire::ProtocolGap("unknown type " + t);
        });
        while (s.Serve()) {}
    });
    duel::proc::WireSession d(driver, "duel-7");
    int blocks_asked = 0;
    d.SetHandler([&](const std::string& t, const duel::wire::json& req) -> duel::wire::json
    {
        if (t == "blocks") { ++blocks_asked; return { { "plan", duel::wire::json::array({ req.at("atk").size() }) } }; }
        throw duel::wire::ProtocolGap("unexpected " + t);
    });
    const duel::wire::json r = d.Call("turn", { { "atk", { 5, 6, 7 } } });
    CHECK(r.at("t") == "turn.ok");
    CHECK(r.at("blocked") == duel::wire::json::array({ 3 }));
    CHECK(blocks_asked == 1);
    // An unknown request comes back as a protocol gap.
    CHECK_THROWS_AS(d.Call("telepathy", {}), duel::wire::ProtocolGap);
    d.Call("close", {});
    srv.join();
    driver.CloseOutput();
    server.CloseOutput();
}
#endif

TEST_CASE("Duel proc: a scratch state rebuilt from an export keeps the public zones and the hidden sizes")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 21, 4);
    duel::PrepareDuelState(s);
    // SetupGame deals no hand (the opening hand is drawn by the mulligan step), so draw one here; without it the
    // hand.back() below read past an empty vector (the 2026-12-09 unit-run SIGSEGV).
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    // Three hand cards onto the battlefield, one library card into the graveyard.
    for (int i = 0; i < 3; ++i)
    {
        Permanent p;
        p.card = s.players[0].hand.back();
        p.tapped = i == 1;
        s.players[0].hand.pop_back();
        s.battlefield.push_back(p);
    }
    s.players[0].graveyard.push_back(s.players[0].library.DrawTop());
    // One library card staged (Light Up the Stage): a public out-of-play zone, NOT part of the hidden pool.
    s.players[0].staged_cards.push_back(StagedCard{ s.players[0].library.DrawTop(), 5 });
    s.next_token_number = GameState::kFirstTokenNumber + 7;
    s.boundary_dredge_active = true;
    s.pending_extra_turns = 1;
    s.extra_turns_taken = 2;
    s.in_extra_turn = true;
    s.deck_has_islandize = true;
    s.players[0].life = 9;
    s.turn_number = 4;
    // The engine refreshes the type statics after a permanent enters; ImportScratch does the same on its import.
    if (s.deck_has_type_statics) { RefreshTypeStatics(s); }
    const duel::wire::PublicExport e = duel::wire::ExportOf(s, ee.mainboard, "ee");
    {
        // The between-turns fields survive the wire.
        const duel::wire::PublicExport w = duel::wire::ExportFromJson(duel::wire::ExportToJson(e));
        CHECK(w.pending_extra_turns == 1);
        CHECK(w.extra_turns_taken == 2);
        CHECK(w.in_extra_turn);
        CHECK(w.islandize_seen);
        CHECK(w.sideboard == e.sideboard);
    }
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, ee, 21, 4, 99, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    // Card::m_def is a lazily resolved memo (CardDatabase::LookupCached) inside the defaulted operator==: a card fresh
    // off the wire has not resolved it yet. Resolve both sides, then every member must match.
    REQUIRE(r.battlefield.size() == s.battlefield.size());
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        const duel::wire::json rj = duel::wire::PermToJson(r.battlefield[i]);
        const duel::wire::json sj = duel::wire::PermToJson(s.battlefield[i]);
        CHECK_MESSAGE(rj == sj, rj.dump() << " vs " << sj.dump());
        (void)CardDatabase::Instance().LookupCached(r.battlefield[i].card);
        (void)CardDatabase::Instance().LookupCached(s.battlefield[i].card);
    }
    CHECK(r.battlefield == s.battlefield);
    CHECK(r.players[0].graveyard == s.players[0].graveyard);
    CHECK(r.players[0].hand.size() == s.players[0].hand.size());
    CHECK(r.players[0].library.size() == s.players[0].library.size());
    CHECK(r.players[0].life == 9);
    CHECK(r.turn_number == 4);
    CHECK(r.players[0].staged_cards == s.players[0].staged_cards);
    CHECK(r.next_token_number == s.next_token_number);
    CHECK(r.boundary_dredge_active);
    CHECK(r.pending_extra_turns == 1);
    CHECK(r.extra_turns_taken == 2);
    CHECK(r.in_extra_turn);
    CHECK(r.deck_has_islandize);
    // No hidden card duplicates a public one.
    for (const Card& h : r.players[0].hand)
    {
        for (const Permanent& p : r.battlefield) { CHECK(h.m_number != p.card.m_number); }
        CHECK(h.m_number != r.players[0].graveyard.front().m_number);
        CHECK(h.m_number != r.players[0].staged_cards.front().card.m_number);
    }
    for (std::size_t i = 0; i < r.players[0].library.size(); ++i)
    { CHECK(r.players[0].library.RawAt(i).m_number != r.players[0].staged_cards.front().card.m_number); }
}

TEST_CASE("Duel proc: a card a wish took from the sideboard is in the rebuilt hidden pool, not the sideboard")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist pd = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Prevent Damage/Prevent Damage.cod"));
    GameState s = GoldFishRunner::SetupGame(pd, 21, 4);
    duel::PrepareDuelState(s);
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    // Prevent Damage holds Living Wish, so its sideboard is dealt; a wish reveals one card and puts it into the hand.
    REQUIRE(!s.players[0].sideboard.empty());
    const int wished = s.players[0].sideboard.front().m_number;
    s.players[0].hand.push_back(s.players[0].sideboard.front());
    s.players[0].sideboard.erase(s.players[0].sideboard.begin());
    const duel::wire::PublicExport e =
        duel::wire::ExportFromJson(duel::wire::ExportToJson(duel::wire::ExportOf(s, pd.mainboard, "pd")));
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, pd, 21, 4, 99, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    CHECK(r.players[0].sideboard == s.players[0].sideboard);
    CHECK(r.players[0].hand.size() == s.players[0].hand.size());
    CHECK(r.players[0].library.size() == s.players[0].library.size());
    int found = 0;
    for (const Card& c : r.players[0].hand) { found += c.m_number == wished ? 1 : 0; }
    for (std::size_t i = 0; i < r.players[0].library.size(); ++i)
    { found += r.players[0].library.RawAt(i).m_number == wished ? 1 : 0; }
    CHECK(found == 1);
}

TEST_CASE("Duel proc: a card in no zone (the spell being cast, an expired staged card) is limbo, not hidden")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist pd = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Prevent Damage/Prevent Damage.cod"));
    GameState s = GoldFishRunner::SetupGame(pd, 21, 4);
    // The split's universe (SplitSetup): every number of the list right after the setup.
    std::vector<int> universe;
    for (const Card& c : s.players[0].hand) { universe.push_back(c.m_number); }
    for (const Card& c : s.players[0].library) { universe.push_back(c.m_number); }
    for (const Card& c : s.players[0].sideboard) { universe.push_back(c.m_number); }
    duel::PrepareDuelState(s);
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    // The spell being cast is off the stack while its window is open; an expired staged card was dropped.
    const int in_flight = s.players[0].hand.back().m_number;
    s.players[0].hand.pop_back();
    const int expired = s.players[0].library.DrawTop().m_number;
    const duel::wire::PublicExport e = duel::wire::ExportFromJson(
        duel::wire::ExportToJson(duel::wire::ExportOf(s, pd.mainboard, "pd", &universe)));
    std::vector<int> limbo = e.limbo;
    std::sort(limbo.begin(), limbo.end());
    std::vector<int> want{ in_flight, expired };
    std::sort(want.begin(), want.end());
    CHECK(limbo == want);
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, pd, 21, 4, 99, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    // The rebuilt hidden pool is exactly the real one (by number).
    auto hidden = [](const GameState& g)
    {
        std::vector<int> v;
        for (const Card& c : g.players[0].hand) { v.push_back(c.m_number); }
        for (const Card& c : g.players[0].library) { v.push_back(c.m_number); }
        std::sort(v.begin(), v.end());
        return v;
    };
    CHECK(hidden(r) == hidden(s));
}

TEST_CASE("Duel split: a window's state patch carries its change, and names what it cannot carry")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState pre = GoldFishRunner::SetupGame(ee, 21, 4);
    duel::PrepareDuelState(pre);
    REQUIRE(pre.players[0].library.DrawN(7, pre.players[0].hand) == 7);
    for (int i = 0; i < 3; ++i)
    {
        Permanent p;
        p.card = pre.players[0].hand.back();
        pre.players[0].hand.pop_back();
        pre.battlefield.push_back(p);
    }
    GameState post = pre;
    // A closure's typical work: a permanent tapped, one destroyed, a counter paid from the hand, life, a flag.
    post.battlefield[0].tapped = true;
    post.players[0].graveyard.push_back(post.battlefield[1].card);
    post.battlefield.erase(post.battlefield.begin() + 1);
    post.players[0].graveyard.push_back(post.players[0].hand.front());
    post.players[0].hand.erase(post.players[0].hand.begin());
    post.exile.push_back(post.players[0].graveyard.front());
    post.players[0].graveyard.erase(post.players[0].graveyard.begin());
    post.players[0].life -= 3;
    post.players[1].life = 17;
    post.spells_cast_this_turn = 2;
    CHECK(duel::WindowPatchCheck(pre, post, /*hand_known=*/true).empty());
    // The scratch's hand is a sample unless the real one was fetched: a hand change is then a gap, never carried.
    CHECK(duel::WindowPatchCheck(pre, post, /*hand_known=*/false).find("p0.hand") != std::string::npos);
    // The library is only ever sampled there: any change to it is a gap.
    GameState drew = post;
    drew.players[0].hand.push_back(drew.players[0].library.DrawTop());
    CHECK(duel::WindowPatchCheck(pre, drew, true).find("p0.library") != std::string::npos);
}

