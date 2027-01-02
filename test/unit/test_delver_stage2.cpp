// Delver Counterspell stage 2 (docs/design/duel-stage2-delver.md):
//   * C1 -- Torrential Gearhulk flashed in on the other side's turn with its graveyard recast as searched options
//     (OpponentResponses.cpp GearhulkFlashOptions; MTG_DUEL_GEARHULK_FLASH, DEFAULT OFF);
//   * DC-3 -- Mystic Sanctuary's top-set ORDER with an unflipped Delver (DelverCounterspellDuel; MTG_DELVER_SANCTUARY_ORDER,
//     DEFAULT OFF).
// "Pass" is never listed by a duel menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DelverCounterspellDuel.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void D2Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& D2Def(const std::string& name)
{
    D2Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card D2Card(const std::string& name, int number)
{
    Card c = D2Def(name).card;
    c.m_number = number;
    return c;
}

void D2Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = D2Card(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}

GameState D2Duel()
{
    D2Load();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void D2Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    D2Put(own, name, number, 0);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

StackEntry D2SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = D2Card(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> D2MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* D2Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

int D2CountLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}

bool D2InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

bool D2OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}

struct GearhulkEnv
{
    explicit GearhulkEnv(const char* v) { if (v) { setenv("MTG_DUEL_GEARHULK_FLASH", v, 1); } else { unsetenv("MTG_DUEL_GEARHULK_FLASH"); } }
    ~GearhulkEnv() { unsetenv("MTG_DUEL_GEARHULK_FLASH"); }
};

// Six Islands, Torrential Gearhulk in hand, Cryptic Command + Counterspell in the graveyard, a library to draw from; the
// active side has a Llanowar Elves.
void D2GearhulkBoard(GameState& own, GameState& X)
{
    for (int i = 0; i < 6; ++i) { D2Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(D2Card("Torrential Gearhulk", 11));
    own.players[0].graveyard.push_back(D2Card("Counterspell", 13));
    own.players[0].graveyard.push_back(D2Card("Cryptic Command", 14));
    for (int k = 0; k < 4; ++k) { own.players[0].library.push_back(D2Card("Island", 40 + k)); }
    D2Put(X, "Llanowar Elves", 60, 0);
}
}  // namespace

TEST_CASE("Stage2 Delver C1: the Gearhulk stays unoffered with the lever off (byte-identical menus)")
{
    const GearhulkEnv env(nullptr);
    GameState own = D2Duel(), X = D2Duel();
    D2GearhulkBoard(own, X);
    CHECK(D2CountLabelled(D2MenuAt(X, own, Window::EndStep), "Torrential Gearhulk") == 0);
    const StackEntry opal = D2SpellOf("Opalescence", 50);
    CHECK(D2CountLabelled(D2MenuAt(X, own, Window::AfterCast, &opal), "Torrential Gearhulk") == 0);
}

TEST_CASE("Stage2 Delver C1: end step -- decline (a flash 5/6) and the non-counter Cryptic recasts; no counter recast")
{
    const GearhulkEnv env("1");
    GameState own = D2Duel(), X = D2Duel();
    D2GearhulkBoard(own, X);
    CHECK((opresp::Windows(own) & duelhook::WindowBit(Window::EndStep)) != 0);
    const std::vector<Option> m = D2MenuAt(X, own, Window::EndStep);
    // Cryptic's non-counter pairs the split carries: {bounce Elves, tap}, {bounce Elves, draw}, {tap, draw} (our own
    // permanents are not bounce targets of the recast), plus the decline. Counterspell has no target here.
    CHECK(D2CountLabelled(m, "Torrential Gearhulk (flash;") == 4);
    CHECK(D2Labelled(m, "Torrential Gearhulk (flash; recast Counterspell") == nullptr);
    for (const Option& o : m)
    {
        if (o.label.rfind("Torrential Gearhulk", 0) == 0) { CHECK(o.counter == Option::Counter::None); }
    }
    const Option* dec = D2Labelled(m, "Torrential Gearhulk (flash; decline the recast)");
    REQUIRE(dec != nullptr);
    REQUIRE(dec->pay);
    REQUIRE(dec->resolve_own);
    GameState g = own;
    dec->pay(g);
    CHECK_FALSE(D2InZone(g.players[0].hand, 11));
    dec->resolve_own(g);
    CHECK(D2OnBattlefield(g, 11));
    CHECK(g_pending_etb_free_casts.empty());   // the recorded recast is dropped: no drain reaches it in a window
    CHECK(D2InZone(g.players[0].graveyard, 14));   // declined: Cryptic stays

    const Option* ty = D2Labelled(m, "Torrential Gearhulk (flash; recast Cryptic Command (tap all opposing creatures + draw 1))");
    REQUIRE(ty != nullptr);
    GameState h = own;
    ty->pay(h);
    const std::size_t hand0 = h.players[0].hand.size();
    ty->resolve_own(h);
    CHECK(D2OnBattlefield(h, 11));
    CHECK(h.players[0].hand.size() == hand0 + 1);   // the recast's draw
    CHECK_FALSE(D2InZone(h.players[0].graveyard, 14));
    CHECK(D2InZone(h.players[0].exile, 14));        // Gearhulk's rider: exiled, not to the graveyard
    REQUIRE(ty->resolve);
    GameState x2 = X;
    ty->resolve(x2);
    bool elves_tapped = false, gearhulk_projected = false;
    for (const Permanent& p : x2.battlefield)
    {
        if (p.card.m_number == 60) { elves_tapped = p.tapped; }
        if (p.card.m_number == kProjBase + 11 && p.controller_index == 1) { gearhulk_projected = true; }
    }
    CHECK(elves_tapped);
    CHECK(gearhulk_projected);
}

TEST_CASE("Stage2 Delver C1: after-cast -- the counter recasts only (Counterspell, Cryptic's counter pairs), each "
          "countering the window's spell")
{
    const GearhulkEnv env("1");
    GameState own = D2Duel(), X = D2Duel();
    D2GearhulkBoard(own, X);
    const StackEntry opal = D2SpellOf("Opalescence", 50);
    const std::vector<Option> m = D2MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(D2Labelled(m, "Torrential Gearhulk (flash; decline the recast)") == nullptr);
    const Option* cs = D2Labelled(m, "Torrential Gearhulk (flash; recast Counterspell) -> Opalescence");
    REQUIRE(cs != nullptr);
    CHECK(cs->counter == Option::Counter::Graveyard);
    const Option* cd = D2Labelled(m, "Torrential Gearhulk (flash; recast Cryptic Command (counter target spell + draw 1))");
    REQUIRE(cd != nullptr);
    CHECK(cd->counter == Option::Counter::Graveyard);
    for (const Option& o : m)
    {
        if (o.label.rfind("Torrential Gearhulk", 0) == 0) { CHECK(o.counter != Option::Counter::None); }
    }
    GameState g = own;
    cs->pay(g);
    cs->resolve_own(g);
    CHECK(D2OnBattlefield(g, 11));
    CHECK(D2InZone(g.players[0].exile, 13));   // the recast Counterspell is exiled
    CHECK(D2InZone(g.players[0].graveyard, 14));   // Cryptic untouched
}

TEST_CASE("Stage2 Delver DC-3: Sanctuary order helpers -- the DC-2 counter order, and only an UNFLIPPED Delver counts")
{
    D2Load();
    CHECK(delverduel::SanctuaryTopRank("Counterspell") < delverduel::SanctuaryTopRank("Cryptic Command"));
    CHECK(delverduel::SanctuaryTopRank("Cryptic Command") < delverduel::SanctuaryTopRank("Memory Lapse"));
    CHECK(delverduel::SanctuaryTopRank("Memory Lapse") < delverduel::SanctuaryTopRank("Dismiss"));
    CHECK(delverduel::SanctuaryTopRank("Dismiss") < delverduel::SanctuaryTopRank("Spell Pierce"));
    CHECK(delverduel::SanctuaryTopRank("Spell Pierce") < delverduel::SanctuaryTopRank("Fact or Fiction"));
    CHECK(delverduel::SanctuaryTopRank("Sublime Epiphany") < delverduel::SanctuaryTopRank("Brainstorm"));
    GameState s;
    D2Put(s, "Delver of Secrets", 5, 0);
    CHECK(delverduel::ControlsUnflippedDelver(s, 0));
    CHECK_FALSE(delverduel::ControlsUnflippedDelver(s, 1));
    GameState t;
    D2Put(t, "Insectile Aberration", 5, 0);
    CHECK_FALSE(delverduel::ControlsUnflippedDelver(t, 0));
}

TEST_CASE("Stage2 Delver DC-3: with the lever on and an unflipped Delver, Sanctuary's candidates are reordered, "
          "decline last, the same set")
{
    setenv("MTG_DELVER_SANCTUARY_ORDER", "1", 1);   // read once (static): set before the first call in this binary
    D2Load();
    GameState s;
    s.turn_number = 5;
    for (int i = 0; i < 3; ++i) { D2Put(s, "Island", 20 + i, 0); }
    D2Put(s, "Delver of Secrets", 5, 0);
    s.players[0].graveyard.push_back(D2Card("Fact or Fiction", 30));
    s.players[0].graveyard.push_back(D2Card("Dismiss", 31));
    s.players[0].graveyard.push_back(D2Card("Counterspell", 32));
    const CardDefinition& sanctuary = D2Def("Mystic Sanctuary");
    duelprov::OpponentProfile opp;
    const DelverCounterspellDuel p(opp);
    const std::vector<int> base = RecurToTopPinsFor(s, 0, sanctuary);
    const std::vector<int> v = p.LandEntryPinCandidates(s, 0, sanctuary);
    REQUIRE(base.size() == 4);   // three names, then decline (0)
    REQUIRE(v.size() == base.size());
    CHECK(std::is_permutation(v.begin(), v.end(), base.begin()));
    CHECK(v.back() == 0);
    const std::vector<std::string> names = RecurToTopNames(s, 0, sanctuary);
    REQUIRE(names.size() == 3);
    CHECK(names[static_cast<std::size_t>(v[0] - 1)] == "Counterspell");
    CHECK(names[static_cast<std::size_t>(v[1] - 1)] == "Dismiss");
    CHECK(names[static_cast<std::size_t>(v[2] - 1)] == "Fact or Fiction");
    unsetenv("MTG_DELVER_SANCTUARY_ORDER");
}
