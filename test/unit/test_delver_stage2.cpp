// Delver Counterspell stage 2 (docs/design/duel-stage2-delver.md):
//   * C1 -- Torrential Gearhulk flashed in on the other side's turn with its graveyard recast as searched options
//     (OpponentResponses.cpp GearhulkFlashOptions; MTG_DUEL_GEARHULK_FLASH, DEFAULT OFF);
//   * DC-3 -- Mystic Sanctuary's top-set ORDER with an unflipped Delver (DelverCounterspellDuel; MTG_DELVER_SANCTUARY_ORDER,
//     DEFAULT OFF);
//   * C2 -- modal counters (Cryptic Command, Sublime Epiphany) at the exchange's deeper nodes, spells and abilities
//     (OpponentResponses.cpp ExchangeModalCounters; MTG_EXCH_MODAL_COUNTERS, DEFAULT ON).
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
    CHECK(D2InZone(h.exile, 14));        // Gearhulk's rider: exiled, not to the graveyard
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
    CHECK(D2InZone(g.exile, 13));   // the recast Counterspell is exiled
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

// ---- C2: modal counters in a counter war (OpponentResponses.cpp ExchangeModalCounters; MTG_EXCH_MODAL_COUNTERS, ON) ----
namespace
{
duelresp::ExchangeCtx::Item D2Item(int ord, int ctrl, const std::string& name, int num, int target,
                                   Option::Obj obj = Option::Obj::Spell)
{
    duelresp::ExchangeCtx::Item it;
    it.ordinal = ord;
    it.ctrl = ctrl;
    it.obj = obj;
    it.def = obj == Option::Obj::Spell ? &D2Def(name) : nullptr;
    it.number = num;
    it.target = target;
    it.label = name;
    return it;
}

int D2CountAt(const std::vector<Option>& m, const std::string& prefix, int target)
{
    int n = 0;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0 && o.counter_target == target) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("stage2-delver C2: the responder's Cryptic Command counters the active side's counter at level 3, every "
          "plan holding the counter mode, the card through the casting zone")
{
    // X cast Opalescence (object 0); Y Counterspelled it (object 1); X Counterspelled back (object 2). Y holds Cryptic
    // Command (#14) with four untapped Islands.
    GameState own = D2Duel(), X = D2Duel();
    for (int n : { 20, 21, 22, 23 }) { D2Ours(own, X, "Island", n); }
    own.players[0].hand.push_back(D2Card("Cryptic Command", 14));
    duelresp::ExchangeCtx c;
    c.window = Window::AfterCast;
    c.holder_is_active = false;
    c.active = &X;
    c.owner = &own;
    c.level = 2;
    c.stack = { D2Item(0, 0, "Opalescence", 50, -1), D2Item(1, 1, "Counterspell", 12, 0),
                D2Item(2, 0, "Counterspell", 60, 1) };
    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    const int at2 = D2CountAt(out, "Cryptic Command", 2);
    CHECK(at2 >= 3);   // counter + bounce (one Island target by identity), counter + tap, counter + draw
    CHECK(D2CountAt(out, "Cryptic Command", 1) == 0);   // our own Counterspell is not a target
    bool draw_plan = false;
    for (const Option& o : out)
    {
        if (o.label.rfind("Cryptic Command", 0) != 0) { continue; }
        CHECK(o.counter == Option::Counter::Graveyard);
        CHECK(o.card_number == 14);
        CHECK(o.spell_def == &D2Def("Cryptic Command"));
        CHECK(static_cast<bool>(o.pay));
        CHECK(static_cast<bool>(o.pay_active));
        if (o.counter_target == 2 && o.resolve_own && !o.resolve) { draw_plan = true; }
    }
    CHECK(draw_plan);   // counter + draw: the draw in our own state only

    // Its pay taps the four Islands in our state and never moves the card (the driver does).
    const Option* any = D2Labelled(out, "Cryptic Command");
    REQUIRE(any != nullptr);
    GameState paid = own;
    any->pay(paid);
    CHECK(D2InZone(paid.players[0].hand, 14));
    int tapped = 0;
    for (const Permanent& p : paid.battlefield) { if (p.tapped) { ++tapped; } }
    CHECK(tapped == 4);

    // Three Islands: Cryptic is not castable, nothing is offered.
    GameState poor = own;
    poor.battlefield.pop_back();
    c.owner = &poor;
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(D2CountLabelled(out, "Cryptic Command") == 0);
}

TEST_CASE("stage2-delver C2: the active side's Cryptic Command counters the responder's counter at a deeper node")
{
    GameState X = D2Duel();
    for (int n : { 30, 31, 32, 33 }) { D2Put(X, "Island", n, 0); }
    X.players[0].hand.push_back(D2Card("Cryptic Command", 34));
    duelresp::ExchangeCtx c;
    c.window = Window::AfterCast;
    c.holder_is_active = true;
    c.active = &X;
    c.level = 3;
    c.stack = { D2Item(0, 0, "Opalescence", 50, -1), D2Item(1, 1, "Counterspell", 12, 0),
                D2Item(2, 0, "Counterspell", 60, 1), D2Item(3, 1, "Counterspell", 13, 2) };
    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    CHECK(D2CountAt(out, "Cryptic Command", 1) >= 3);
    CHECK(D2CountAt(out, "Cryptic Command", 3) >= 3);
    CHECK(D2CountAt(out, "Cryptic Command", 0) == 0);
    CHECK(D2CountAt(out, "Cryptic Command", 2) == 0);
    for (const Option& o : out)
    {
        if (o.label.rfind("Cryptic Command", 0) != 0) { continue; }
        CHECK(o.card_number == 34);
        CHECK(static_cast<bool>(o.pay_active));
        CHECK_FALSE(static_cast<bool>(o.pay));
        CHECK(static_cast<bool>(o.resolve));
    }
}

TEST_CASE("stage2-delver C2: Sublime Epiphany's counter-ability mode targets an opposing ability object, a hand "
          "Counterspell never does, and an S1 trigger point needs a counterable site")
{
    GameState own = D2Duel(), X = D2Duel();
    for (int n : { 20, 21, 22, 23, 24, 25 }) { D2Ours(own, X, "Island", n); }
    own.players[0].hand.push_back(D2Card("Sublime Epiphany", 14));
    own.players[0].hand.push_back(D2Card("Counterspell", 15));
    duelresp::ExchangeCtx c;
    c.window = Window::AfterCast;
    c.holder_is_active = false;
    c.active = &X;
    c.owner = &own;
    c.level = 2;
    c.stack = { D2Item(0, 0, "Opalescence", 50, -1), D2Item(1, 1, "Memory Lapse", 12, 0),
                D2Item(2, 0, "Aether Vial", 0, -1, Option::Obj::Activated) };
    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    CHECK(D2CountAt(out, "Sublime Epiphany", 2) >= 1);   // counter target activated ability
    CHECK(D2CountAt(out, "Counterspell", 2) == 0);       // a counterspell targets spells only
    CHECK(D2CountAt(out, "Sublime Epiphany", 0) >= 1);   // and the spell mode at X's Opalescence
    for (const Option& o : out)
    {
        if (o.label.rfind("Sublime Epiphany", 0) == 0 && o.counter_target == 2)
        { CHECK(o.label.find("counter target ability") != std::string::npos); }
    }

    // THE S1 ROOT (GenericWindowY's item: the trigger at object 0, level 0). A non-counterable site offers nothing.
    StackEntry trig = D2SpellOf("Opalescence", 50);
    trig.type = StackEntry::EntryType::Triggered;
    duelhook::PrioritySite site;
    site.kind = duelhook::PrioritySite::Kind::CastTrigger;
    site.object = &trig;
    site.counterable = false;
    duelresp::ExchangeCtx s1;
    s1.site = &site;
    s1.holder_is_active = false;
    s1.active = &X;
    s1.owner = &own;
    s1.stack = { D2Item(0, 0, "Opalescence", 50, -1, Option::Obj::Triggered) };
    out.clear();
    opresp::ExchangeMenu(s1, out);
    CHECK(D2CountLabelled(out, "Sublime Epiphany") == 0);
    site.counterable = true;
    out.clear();
    opresp::ExchangeMenu(s1, out);
    CHECK(D2CountAt(out, "Sublime Epiphany", 0) >= 1);
    CHECK(D2CountLabelled(out, "Counterspell") == 0);
    // Our own trigger is not the active side's: nothing to counter there.
    trig.controller_index = 1;
    out.clear();
    opresp::ExchangeMenu(s1, out);
    CHECK(D2CountLabelled(out, "Sublime Epiphany") == 0);
}

// ---- C3: the S1 trigger points open for a castable counter-ability card (TriggerResponses.inc; ON) --------------------
TEST_CASE("stage2-delver C3: TriggerWindowKinds names both trigger kinds only for a castable Sublime Epiphany")
{
    GameState own = D2Duel();
    for (int n : { 20, 21, 22, 23, 24 }) { D2Put(own, "Island", n, 0); }
    own.players[0].hand.push_back(D2Card("Counterspell", 13));
    own.players[0].hand.push_back(D2Card("Cryptic Command", 14));
    CHECK(opresp::TriggerWindowKinds(own) == 0u);   // counters of spells only: no trigger point opens
    own.players[0].hand.push_back(D2Card("Sublime Epiphany", 15));
    CHECK(opresp::TriggerWindowKinds(own) == 0u);   // five lands: Sublime is not castable on the coming turn
    D2Put(own, "Island", 25, 0);
    CHECK(opresp::TriggerWindowKinds(own) == duelresp::kTrigKindsMask);
    own.battlefield.back().tapped = true;           // a tapped land stays tapped through the other side's turn
    CHECK(opresp::TriggerWindowKinds(own) == 0u);
}

// ---- C4: R7-lite -- the Gearhulk's recast as its own follow-up object (MTG_DUEL_GEARHULK_OBJECTS, OFF) ----------------
namespace
{
struct GearhulkObjectsEnv
{
    GearhulkObjectsEnv() { setenv("MTG_DUEL_GEARHULK_FLASH", "1", 1); setenv("MTG_DUEL_GEARHULK_OBJECTS", "1", 1); }
    ~GearhulkObjectsEnv() { unsetenv("MTG_DUEL_GEARHULK_FLASH"); unsetenv("MTG_DUEL_GEARHULK_OBJECTS"); }
};
}  // namespace

TEST_CASE("stage2-delver C4: one Gearhulk option, no counter; its resolution pushes the recasts as our choice, each a "
          "spell object through the casting zone that is exiled on leaving")
{
    const GearhulkObjectsEnv env;
    GameState own = D2Duel(), X = D2Duel();
    D2GearhulkBoard(own, X);

    // AFTER-CAST: one Gearhulk option (the creature spell only); the follow-ups are the counter recasts.
    const StackEntry opal = D2SpellOf("Opalescence", 50);
    const std::vector<Option> ac = D2MenuAt(X, own, Window::AfterCast, &opal);
    REQUIRE(D2CountLabelled(ac, "Torrential Gearhulk") == 1);
    const Option* gh = D2Labelled(ac, "Torrential Gearhulk (flash; the recast is a follow-up)");
    REQUIRE(gh != nullptr);
    CHECK(gh->counter == Option::Counter::None);
    CHECK(gh->push_may);
    CHECK(gh->push_decider == -1);
    REQUIRE(static_cast<bool>(gh->on_resolve_push));

    GameState g = own;   // our state after the Gearhulk resolved (its pay, then its resolve_own)
    gh->pay(g);
    gh->resolve_own(g);
    CHECK(D2OnBattlefield(g, 11));
    const std::vector<Option> fu = gh->on_resolve_push(X, &g);
    REQUIRE_FALSE(fu.empty());
    const Option* cs = D2Labelled(fu, "Torrential Gearhulk recast Counterspell");
    REQUIRE(cs != nullptr);
    CHECK(cs->counter == Option::Counter::Graveyard);
    CHECK(cs->counter_target == 0);
    CHECK(cs->card_number == 13);
    CHECK(cs->spell_def == &D2Def("Counterspell"));   // a spell: the other side may counter it
    CHECK(cs->leave == Option::Leave::ExileIfGraveyard);
    for (const Option& o : fu)
    {
        CHECK(o.counter != Option::Counter::None);    // after a cast: the counter recasts only (C1's set)
        CHECK(o.label.find("decline") == std::string::npos);   // decline is the node's own "may"
    }
    GameState h = g;
    cs->pay(h);   // cast from the graveyard: into the casting zone (the driver exiles it as it leaves)
    CHECK_FALSE(D2InZone(h.players[0].graveyard, 13));
    CHECK(D2InZone(h.players[0].casting, 13));

    // END STEP: the non-counter Cryptic plans as follow-ups; the tap + draw plan draws in our state, taps in X's.
    const std::vector<Option> es = D2MenuAt(X, own, Window::EndStep);
    const Option* gh2 = D2Labelled(es, "Torrential Gearhulk (flash; the recast is a follow-up)");
    REQUIRE(gh2 != nullptr);
    CHECK(D2CountLabelled(es, "Torrential Gearhulk") == 1);
    GameState g2 = own;
    gh2->pay(g2);
    gh2->resolve_own(g2);
    const std::vector<Option> fu2 = gh2->on_resolve_push(X, &g2);
    CHECK(fu2.size() == 3u);   // {bounce Elves, tap}, {bounce Elves, draw}, {tap, draw}
    CHECK(D2Labelled(fu2, "Torrential Gearhulk recast Counterspell") == nullptr);
    for (const Option& o : fu2) { CHECK(o.counter == Option::Counter::None); CHECK(o.card_number == 14); }
}
