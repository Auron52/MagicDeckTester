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

TEST_CASE("Duel proc: a face-down permanent imports as an unknown public 2/2")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist morph = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Morph/Morph.cod"));
    GameState s = GoldFishRunner::SetupGame(morph, 21, 4);
    duel::PrepareDuelState(s);
    Card real;
    std::vector<Card> remaining;
    for (const Card& c : s.players[0].library)
    {
        if (real.m_name.str().empty() && c.m_name.str() == "Den Protector") { real = c; }
        else { remaining.push_back(c); }
    }
    REQUIRE_FALSE(real.m_name.str().empty());
    s.players[0].library.assign(remaining.begin(), remaining.end());
    const CardDefinition* fd = CardDatabase::Instance().Lookup("Den Protector (Face-down)");
    REQUIRE(fd != nullptr);
    Permanent p;
    p.card = fd->card;
    p.card.m_number = real.m_number;
    s.battlefield.push_back(p);

    const duel::wire::json exp = duel::wire::ExportToJson(duel::wire::ExportOf(s, morph.mainboard, "morph"));
    CHECK(exp.at("perms").at(0).at("card").at("name") == "Face-down creature");
    const duel::wire::PublicExport e = duel::wire::ExportFromJson(exp);
    std::vector<std::string> fid;
    const GameState model = duel::proc::ImportScratch(e, morph, 21, 4, 99, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    REQUIRE(model.battlefield.size() == 1);
    CHECK(model.battlefield[0].card.m_name.str() == "Face-down creature");
    CHECK(model.battlefield[0].card.m_number == real.m_number);
    const CardDefinition* public_face = CardDatabase::Instance().LookupCached(model.battlefield[0].card);
    REQUIRE(public_face != nullptr);
    CHECK(public_face->card.m_power == 2);
    CHECK(public_face->card.m_toughness == 2);
    CHECK(s.battlefield[0].card.m_name.str() == "Den Protector (Face-down)");

    // The same physical card was revealed in hand before it was cast face down.
    s.battlefield[0].card.m_public_known = true;
    const duel::wire::json known_exp = duel::wire::ExportToJson(
        duel::wire::ExportOf(s, morph.mainboard, "morph"));
    CHECK(known_exp.at("perms").at(0).at("card").at("name") == "Den Protector (Face-down)");
    const duel::wire::PublicExport known_e = duel::wire::ExportFromJson(known_exp);
    fid.clear();
    const GameState known_model = duel::proc::ImportScratch(
        known_e, morph, 21, 4, 99, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    REQUIRE(known_model.battlefield.size() == 1);
    CHECK(known_model.battlefield[0].card.m_name.str() == "Den Protector (Face-down)");
    CHECK(bool(known_model.battlefield[0].card.m_public_known));
    CHECK(known_model.battlefield[0].card.m_power == 2);
    CHECK(known_model.battlefield[0].card.m_toughness == 2);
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
    // A spell can leave mana floating while an after-cast counter window is open. The remote responder must see it
    // to offer the active player the correct tax-payment answer (Hexcatcher vs Opalescence).
    post.floating_mana.green = 1;
    post.floating_creature_mana.blue = 2;
    post.floating_bigspell_mana.red = 3;
    CHECK(duel::WindowPatchCheck(pre, post, /*hand_known=*/true).empty());
    // The scratch's hand is a sample unless the real one was fetched: a hand change is then a gap, never carried.
    CHECK(duel::WindowPatchCheck(pre, post, /*hand_known=*/false).find("p0.hand") != std::string::npos);
    // The library is only ever sampled there: any change to it is a gap.
    GameState drew = post;
    drew.players[0].hand.push_back(drew.players[0].library.DrawTop());
    CHECK(duel::WindowPatchCheck(pre, drew, true).find("p0.library") != std::string::npos);
}


// NC PUBLIC CARD KNOWLEDGE over the split (docs/design/duel-nc.md 7.5; USER: "We do need the duel-viewer to act the same
// as normal play"): a scratch rebuilt from an export keeps the hand cards and the revealed top the other side knows, so
// every joint sample of the scratch equals the same sample of a copy of the real state, card number for card number.
// Without t_nc_known the import is the old one (the known cards are resampled like any hidden card).
TEST_CASE("Duel proc: the split's scratch keeps the public hand cards and top exactly as the in-process model does")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 33, 2);
    duel::PrepareDuelState(s);
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    s.players[0].hand[1].m_public_known = true;   // e.g. a bounced or tutored card
    s.players[0].hand[4].m_public_known = true;
    Card top = s.players[0].library.RawAt(3);      // a revealed tutor-to-top
    s.players[0].library.erase(s.players[0].library.begin() + 3);
    top.m_public_known = true;
    s.players[0].library.insert(s.players[0].library.begin(), top);
    REQUIRE(s.players[0].library.KnownTopRun() >= 1);
    const int k1 = s.players[0].hand[1].m_number, k4 = s.players[0].hand[4].m_number;
    const duel::wire::PublicExport e =
        duel::wire::ExportFromJson(duel::wire::ExportToJson(duel::wire::ExportOf(s, ee.mainboard, "ee")));
    REQUIRE(e.seat[0].known_hand.size() == 2u);
    REQUIRE(e.seat[0].known_top.size() == 1u);
    CHECK(bool(e.seat[0].known_hand[0].m_public_known));
    auto nums = [](const GameState& g, bool hand)
    {
        std::vector<int> v;
        if (hand) { for (const Card& c : g.players[0].hand) { v.push_back(c.m_number); } }
        else { for (std::size_t i = 0; i < g.players[0].library.size(); ++i) { v.push_back(g.players[0].library.RawAt(i).m_number); } }
        return v;
    };
    const bool canon0 = duel::t_nc_canon, known0 = duel::t_nc_known;
    duel::t_nc_canon = true;
    duel::t_nc_known = true;
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, ee, 33, 2, 77, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    REQUIRE(r.players[0].hand.size() == 7u);
    const std::vector<int> rh = nums(r, true);
    CHECK(std::find(rh.begin(), rh.end(), k1) != rh.end());
    CHECK(std::find(rh.begin(), rh.end(), k4) != rh.end());
    CHECK(r.players[0].library.RawAt(0).m_number == top.m_number);
    for (int k = 0; k < 4; ++k)
    {
        for (std::uint64_t seed : { 5ull, 606ull })
        {
            GameState a = s, b = r;
            duel::DeterminiseSample(a, 0, seed, k);
            duel::DeterminiseSample(b, 0, seed, k);
            CHECK(nums(a, true) == nums(b, true));
            CHECK(nums(a, false) == nums(b, false));
        }
    }
    // nc_known off: the import ignores the known cards (the old import, byte for byte).
    duel::t_nc_known = false;
    duel::wire::PublicExport plain = e;
    plain.seat[0].known_hand.clear();
    plain.seat[0].known_top.clear();
    const GameState off1 = duel::proc::ImportScratch(e, ee, 33, 2, 77, std::vector<Card>{}, nullptr);
    const GameState off2 = duel::proc::ImportScratch(plain, ee, 33, 2, 77, std::vector<Card>{}, nullptr);
    CHECK(nums(off1, true) == nums(off2, true));
    CHECK(nums(off1, false) == nums(off2, false));
    duel::t_nc_canon = canon0;
    duel::t_nc_known = known0;
}

// TELEPATHY over the split (docs/design/duel-nc.md 7.8; USER: "We do need the duel-viewer to act the same as normal
// play"): while the other side controls a Telepathy (in the exporter's state: its projection, controller 1), the
// exporter's WHOLE hand is public. The export carries it whole and in order (known_hand), the scratch import keeps it (its
// Determinise reads the imported battlefield), and every joint sample of the scratch equals the same sample of a copy of
// the real state -- including the hand cards never marked m_public_known (e.g. drawn on the other side's turn).
TEST_CASE("Duel proc: a revealed hand (Telepathy) crosses the split whole, as the in-process model keeps it")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 33, 2);
    duel::PrepareDuelState(s);
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    const CardDefinition* tp = CardDatabase::Instance().Lookup("Telepathy");
    REQUIRE(tp != nullptr);
    Permanent q;
    q.card = tp->card;
    q.card.m_number = 900;
    q.controller_index = 1;   // the other side's: it reveals player 0's hand
    q.owner_index = 1;
    s.battlefield.push_back(q);
    REQUIRE(duel::HandRevealed(s, 0));
    for (const Card& c : s.players[0].hand) { REQUIRE_FALSE(bool(c.m_public_known)); }
    std::vector<int> real_hand;
    for (const Card& c : s.players[0].hand) { real_hand.push_back(c.m_number); }
    const duel::wire::PublicExport e =
        duel::wire::ExportFromJson(duel::wire::ExportToJson(duel::wire::ExportOf(s, ee.mainboard, "ee")));
    REQUIRE(e.seat[0].known_hand.size() == 7u);
    auto nums = [](const GameState& g, bool hand)
    {
        std::vector<int> v;
        if (hand) { for (const Card& c : g.players[0].hand) { v.push_back(c.m_number); } }
        else { for (std::size_t i = 0; i < g.players[0].library.size(); ++i) { v.push_back(g.players[0].library.RawAt(i).m_number); } }
        return v;
    };
    const bool canon0 = duel::t_nc_canon, known0 = duel::t_nc_known;
    duel::t_nc_canon = true;
    duel::t_nc_known = true;
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, ee, 33, 2, 77, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    CHECK(nums(r, true) == real_hand);   // the import's own Determinise kept the revealed hand whole, in order
    for (int k = 0; k < 4; ++k)
    {
        for (std::uint64_t seed : { 5ull, 606ull })
        {
            GameState a = s, b = r;
            duel::DeterminiseSample(a, 0, seed, k);
            duel::DeterminiseSample(b, 0, seed, k);
            CHECK(nums(a, true) == real_hand);
            CHECK(nums(a, true) == nums(b, true));
            CHECK(nums(a, false) == nums(b, false));
        }
    }
    // The library view of a reader (HiddenLibrary; the split calls it on the real state in the owner's process, as
    // in-process): no hand card is dealt into it.
    {
        const std::vector<Card> va = duel::HiddenLibrary(s, 99);
        CHECK(va.size() == s.players[0].library.size());
        for (const Card& c : va) { CHECK(std::find(real_hand.begin(), real_hand.end(), c.m_number) == real_hand.end()); }
    }
    duel::t_nc_canon = canon0;
    duel::t_nc_known = known0;
}

// ...and when the revealer is the REQUESTER's and the exporter's state does not show it yet (the forecaster's own
// Telepathy before the exporter's first turn: the exporter holds the requester's board as of its own last turn). In-process,
// MakeForecast projects the forecaster's board and then determinises, so the hand is kept whole; the split's export is
// asked for it (`reveal_hand`, the requester's ViewRevealsHand) and the import keeps it whole. Without the request the hand
// is a sample (the 2026-12-13 K = 4 parity divergence, merfolk e001_g02: the first forecast of each Telepathy duel).
TEST_CASE("Duel proc: a hand revealed by the requester's board crosses the split whole before the exporter sees it")
{
    CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    GameState s = GoldFishRunner::SetupGame(ee, 34, 3);
    duel::PrepareDuelState(s);
    REQUIRE(s.players[0].library.DrawN(7, s.players[0].hand) == 7);
    REQUIRE_FALSE(duel::HandRevealed(s, 0));   // the exporter's state: no revealer
    const CardDefinition* tp = CardDatabase::Instance().Lookup("Telepathy");
    REQUIRE(tp != nullptr);
    // The requester's view of its own board: a Telepathy.
    duel::PublicView xv;
    duel::PubPerm pp;
    pp.perm.card = tp->card;
    pp.perm.card.m_number = 900;
    pp.perm.controller_index = 1;
    pp.perm.owner_index = 1;
    xv.perms.push_back(pp);
    CHECK(duel::ViewRevealsHand(xv));
    CHECK_FALSE(duel::ViewRevealsHand(duel::PublicView{}));
    std::vector<int> real_hand;
    for (const Card& c : s.players[0].hand) { real_hand.push_back(c.m_number); }
    auto hand = [](const GameState& g)
    {
        std::vector<int> v;
        for (const Card& c : g.players[0].hand) { v.push_back(c.m_number); }
        return v;
    };
    const bool canon0 = duel::t_nc_canon, known0 = duel::t_nc_known;
    duel::t_nc_canon = true;
    duel::t_nc_known = true;
    // Asked: the whole hand, flagged, and the import keeps it whole and in order.
    const duel::wire::PublicExport e =
        duel::wire::ExportFromJson(duel::wire::ExportToJson(duel::wire::ExportOf(s, ee.mainboard, "ee", nullptr, true)));
    CHECK(e.seat[0].hand_revealed);
    REQUIRE(e.seat[0].known_hand.size() == 7u);
    std::vector<std::string> fid;
    const GameState r = duel::proc::ImportScratch(e, ee, 34, 3, 78, std::vector<Card>{}, &fid);
    CHECK(fid.empty());
    CHECK(hand(r) == real_hand);
    // The scratch with the requester's Telepathy projected samples exactly as a copy of the real state does.
    GameState a = s, b = r;
    Permanent q = pp.perm;
    a.battlefield.push_back(q);
    b.battlefield.push_back(q);
    for (int k = 0; k < 3; ++k)
    {
        GameState a2 = a, b2 = b;
        duel::DeterminiseSample(a2, 0, 11, k);
        duel::DeterminiseSample(b2, 0, 11, k);
        CHECK(hand(a2) == real_hand);
        CHECK(hand(b2) == real_hand);
    }
    // Not asked (and no revealer in the exporter's state): only the public cards, and the import's hand is a sample.
    const duel::wire::PublicExport e0 =
        duel::wire::ExportFromJson(duel::wire::ExportToJson(duel::wire::ExportOf(s, ee.mainboard, "ee")));
    CHECK_FALSE(e0.seat[0].hand_revealed);
    CHECK(e0.seat[0].known_hand.empty());
    duel::t_nc_canon = canon0;
    duel::t_nc_known = known0;
}
