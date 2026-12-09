// The two-process duel's building blocks (src/duel/DuelProc.h): the frame channel with nested callbacks, and the
// scratch-state import from a public-state export.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelProc.h"
#include "runner/GoldFishRunner.h"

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
    s.players[0].life = 9;
    s.turn_number = 4;
    const duel::wire::PublicExport e = duel::wire::ExportOf(s, ee.mainboard, "ee");
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, ee, 21, 4, 99, &fid);
    CHECK(fid.empty());
    CHECK(r.battlefield == s.battlefield);
    CHECK(r.players[0].graveyard == s.players[0].graveyard);
    CHECK(r.players[0].hand.size() == s.players[0].hand.size());
    CHECK(r.players[0].library.size() == s.players[0].library.size());
    CHECK(r.players[0].life == 9);
    CHECK(r.turn_number == 4);
    // No hidden card duplicates a public one.
    for (const Card& h : r.players[0].hand)
    {
        for (const Permanent& p : r.battlefield) { CHECK(h.m_number != p.card.m_number); }
        CHECK(h.m_number != r.players[0].graveyard.front().m_number);
    }
}
