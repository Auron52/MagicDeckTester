// STAGE-2 MILL (docs/design/duel-stage2-mill.md): the Mill deck's duel-specific card behaviours.
//   M-C1 a mill of a REAL library fires the milled cards' graveyard triggers (Emrakul / Ulamog, the Infinite Gyre:
//        graveyard into library; Worldspine Wurm: itself into library) -- duel/DuelMill.h MillRealLibrary;
//   M-C2 Archive Trap at the other side's end step: free after that side searched, else the printed cost;
//   M-C3 Fractured Sanity's cycle trigger mills the active side's REAL library when cycled on its turn;
//   M-C4 Fatal Push / Drown in the Loch's destroy mode in the off-turn removal windows (Push: base cap off-turn);
//   M-C5 the early-land punisher answer for Archive Trap ("are we fetching").
// "Pass" is never listed by a menu: the driver always offers it. Filter: -tc='S2-MILL*'.
#include <doctest/doctest.h>

#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/MillDuel.h"
#include "ai/duel/OpponentProfile.h"
#include "ai/duel/OffTurnLanded.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelMill.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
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

void Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Put(own, name, number, 0);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

// X's library: `n` Islands numbered from `base` (index 0 = top).
void FillLibrary(GameState& X, int n, int base)
{
    for (int i = 0; i < n; ++i) { X.players[0].library.push_back(Real("Island", base + i)); }
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, int searched = -1)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    const std::vector<int> atk;
    site.atk_idx = &atk;
    c.site = &site;
    c.active_searched = searched;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Prefixed(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

bool InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }
bool InLibrary(const Library& l, int number)
{
    for (std::size_t i = 0; i < l.size(); ++i) { if (l.RawAt(i).m_number == number) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("S2-MILL M-C1 a milled Emrakul shuffles the whole graveyard (milled cards included) into the library")
{
    Load();
    GameState s = Fresh();
    s.players[0].graveyard.push_back(Real("Forest", 900));
    s.players[0].graveyard.push_back(Real("Forest", 901));
    s.players[0].library.push_back(Real("Island", 10));
    s.players[0].library.push_back(Real("Emrakul, the Aeons Torn", 11));
    s.players[0].library.push_back(Real("Island", 12));
    for (int i = 0; i < 5; ++i) { s.players[0].library.push_back(Real("Island", 20 + i)); }
    const std::size_t total = s.players[0].library.size() + s.players[0].graveyard.size();
    GameState raw = s;
    CHECK(duel::MillRealLibrary(s, 0, 3) == 3);
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.players[0].library.size() == total);
    CHECK(InLibrary(s.players[0].library, 11));
    CHECK(InLibrary(s.players[0].library, 900));
    // The raw move (triggers = false, the =0 arm): three cards in the graveyard, Emrakul among them.
    CHECK(duel::MillRealLibrary(raw, 0, 3, /*triggers=*/false) == 3);
    CHECK(raw.players[0].graveyard.size() == 5);
    CHECK(InZone(raw.players[0].graveyard, 11));
    CHECK(raw.players[0].library.size() == 5);
}

TEST_CASE("S2-MILL M-C1 a milled Worldspine Wurm goes into the library; the rest of the mill stays in the graveyard")
{
    Load();
    GameState s = Fresh();
    s.players[0].library.push_back(Real("Worldspine Wurm", 30));
    s.players[0].library.push_back(Real("Forest", 31));
    s.players[0].library.push_back(Real("Forest", 32));
    CHECK(duel::MillRealLibrary(s, 0, 2) == 2);
    CHECK(InZone(s.players[0].graveyard, 31));
    CHECK_FALSE(InZone(s.players[0].graveyard, 30));
    CHECK(InLibrary(s.players[0].library, 30));
    CHECK(s.players[0].library.size() == 2);
    // A mill that empties a library with no trigger card leaves it empty (the E8 deck-out check then fires).
    GameState e = Fresh();
    e.players[0].library.push_back(Real("Forest", 40));
    CHECK(duel::MillRealLibrary(e, 0, 13) == 1);
    CHECK(e.players[0].library.empty());
}

TEST_CASE("S2-MILL M-C2 Archive Trap at the end step: printed cost, free after a search, not before the end step")
{
    Load();
    REQUIRE(opresp::EotArchiveTrapOn());
    GameState X = Fresh();
    GameState own = Fresh();
    FillLibrary(X, 20, 100);
    own.players[0].hand.push_back(Real("Archive Trap", 50));
    // No lands: only the free cast is possible.
    {
        const std::vector<Option> none = MenuAt(X, own, Window::EndStep, /*searched=*/0);
        CHECK(Prefixed(none, "Archive Trap") == nullptr);
        const std::vector<Option> unknown = MenuAt(X, own, Window::EndStep, /*searched=*/-1);
        CHECK(Prefixed(unknown, "Archive Trap") == nullptr);
        const std::vector<Option> free_m = MenuAt(X, own, Window::EndStep, /*searched=*/1);
        const Option* f = Prefixed(free_m, "Archive Trap (free: they searched)");
        REQUIRE(f != nullptr);
        REQUIRE(f->spell_def != nullptr);   // X's counters may answer it
        REQUIRE(static_cast<bool>(f->resolve));
        GameState x2 = X;
        f->resolve(x2);
        CHECK(x2.players[0].library.size() == 7);
        CHECK(x2.players[0].graveyard.size() == 13);
        GameState o2 = own;
        REQUIRE(static_cast<bool>(f->pay));
        f->pay(o2);
        CHECK(o2.players[0].hand.empty());
        CHECK(InZone(o2.players[0].graveyard, 50));
    }
    // Five Islands: the printed {3}{U}{U} at the end step; not at an after-cast window (the window rule).
    for (int i = 0; i < 5; ++i) { Ours(own, X, "Island", 60 + i); }
    {
        const std::vector<Option> paid = MenuAt(X, own, Window::EndStep, /*searched=*/0);
        const Option* p = Prefixed(paid, "Archive Trap -> mill 13");
        REQUIRE(p != nullptr);
        GameState o2 = own;
        p->pay(o2);
        int tapped = 0;
        for (const Permanent& q : o2.battlefield) { tapped += q.tapped ? 1 : 0; }
        CHECK(tapped == 5);
        // Free: only the free option (the paid one is the same cast for more mana).
        const std::vector<Option> free_m = MenuAt(X, own, Window::EndStep, /*searched=*/1);
        CHECK(Prefixed(free_m, "Archive Trap (free: they searched)") != nullptr);
        CHECK(Prefixed(free_m, "Archive Trap -> mill") == nullptr);
        const std::vector<Option> early = MenuAt(X, own, Window::AfterAttackers, /*searched=*/1);
        CHECK(Prefixed(early, "Archive Trap") == nullptr);
    }
}

TEST_CASE("S2-MILL M-C3 Fractured Sanity cycled at the end step mills the active side's REAL library by four")
{
    Load();
    GameState X = Fresh();
    GameState own = Fresh();
    FillLibrary(X, 10, 200);
    own.players[0].library.push_back(Real("Island", 70));   // the cycle's draw
    own.players[0].hand.push_back(Real("Fractured Sanity", 71));
    Ours(own, X, "Island", 72);
    Ours(own, X, "Island", 73);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    const Option* o = Prefixed(m, "cycle Fractured Sanity");
    REQUIRE(o != nullptr);
    if (opresp::CycleMillCrossOn())
    {
        REQUIRE(static_cast<bool>(o->resolve));
        GameState x2 = X;
        o->resolve(x2);
        CHECK(x2.players[0].library.size() == 6);
        CHECK(x2.players[0].graveyard.size() == 4);
    }
}

TEST_CASE("S2-MILL M-C4 Fatal Push and Drown in the Loch's destroy mode in the off-turn removal windows")
{
    Load();
    REQUIRE(opresp::OffTurnPushDrownOn());
    GameState X = Fresh();
    GameState own = Fresh();
    Put(X, "Llanowar Elves", 80, 0);      // MV 1
    Put(X, "Elvish Archdruid", 81, 0);    // MV 3
    Ours(own, X, "Swamp", 90);
    Ours(own, X, "Island", 91);
    own.players[0].hand.push_back(Real("Fatal Push", 92));
    own.players[0].hand.push_back(Real("Drown in the Loch", 93));
    auto has = [](const std::vector<Option>& m, const std::string& spell, const std::string& target)
    {
        for (const Option& o : m)
        { if (o.label.rfind(spell + " -> ", 0) == 0 && o.label.find(target) != std::string::npos) { return true; } }
        return false;
    };
    // X's graveyard: 2 cards -> Drown reaches MV <= 2 only.
    X.players[0].graveyard.push_back(Real("Forest", 300));
    X.players[0].graveyard.push_back(Real("Forest", 301));
    {
        const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
        CHECK(has(m, "Fatal Push", "Llanowar Elves"));
        CHECK_FALSE(has(m, "Fatal Push", "Elvish Archdruid"));
        CHECK(has(m, "Drown in the Loch", "Llanowar Elves"));
        CHECK_FALSE(has(m, "Drown in the Loch", "Elvish Archdruid"));
    }
    // A third card in X's graveyard: Drown reaches the Archdruid. X's own "a permanent left" does not give OUR Push revolt.
    X.players[0].graveyard.push_back(Real("Forest", 302));
    X.permanent_left_under_control_this_turn = true;
    {
        const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
        CHECK(has(m, "Drown in the Loch", "Elvish Archdruid"));
        CHECK_FALSE(has(m, "Fatal Push", "Elvish Archdruid"));
    }
}

TEST_CASE("S2-MILL M-C5 Archive Trap punishes a land drop only while a fetch is in hand")
{
    Load();
    GameState s = Fresh();
    s.players[0].hand.push_back(Real("Island", 1));
    CHECK(duelland::ArchiveTrapPunish(s) == duelland::Punish::None);
    s.players[0].hand.push_back(Real("Polluted Delta", 2));
    CHECK(duelland::ArchiveTrapPunish(s) == duelland::Punish::Unknown);
}

TEST_CASE("S2-MILL M-P1 the duel fetch list is the generic one (the goldfish's one-name Watery Grave pick is lifted)")
{
    Load();
    duelprov::OpponentProfile opp;
    const MillDuel prov(opp);
    const CardDefinition* delta = CardDatabase::Instance().Lookup("Polluted Delta");
    REQUIRE(delta != nullptr);
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    s.players[0].library.push_back(Real("Watery Grave", 10));
    s.players[0].library.push_back(Real("Island", 11));
    s.players[0].library.push_back(Real("Swamp", 12));
    const std::vector<std::string> gold = prov.FetchCandidates(s, 0, delta->params);   // no duel projection: goldfish rule
    // A duel state: the other side's permanent is a projection.
    Put(s, "Forest", GameState::kDuelProjectionBase + 5, 1);
    const std::vector<std::string> duel_list = prov.FetchCandidates(s, 0, delta->params);
    MESSAGE("goldfish " << gold.size() << " duel " << duel_list.size());
    CHECK(gold.size() <= 1);
    CHECK(duel_list.size() > gold.size());
    CHECK(std::find(duel_list.begin(), duel_list.end(), "Island") != duel_list.end());
}
