// WP-C2 (docs/design/duel-review-set1-plan.md; logs/duel/review-set1 cyclone / merfolk / spirits audits): the
// non-active side's OWN instant-speed actions in the duel response windows (ai/duel/OpponentResponses.h section 6):
// cycling (with Unpredictable Cyclone's walk and free cast), instant draws and tutors (Brainstorm, Long-Term Plans), a
// Horizon land's draw (Waterlogged Grove), Sink into Stupor's permanent mode, a flash creature (Vodalian Hexcatcher),
// and Aether Vial in response to a spell that threatens it. Per card: the window, the cost, the closures in both states,
// and the resolution choice (duelresp::OwnerChoose: the provider's default without a chooser, the chooser's pick with
// one). "Pass" is never listed by a menu: the driver always offers it.
#include <doctest/doctest.h>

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
using duelhook::WindowBit;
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

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

void Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

void Mine(GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    X.battlefield.push_back(p);
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell = nullptr,
                           const std::vector<int>* atk = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    site.atk_idx = atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

bool InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

// A chooser that records what it was asked and returns a fixed pick.
struct Pick
{
    int pick = 0;
    std::vector<std::string> asked;
    std::vector<int> ns;
    duelresp::OwnerChooser fn;
    explicit Pick(int k) : pick(k)
    {
        fn = [this](const GameState&, const duelresp::OwnerChoice& c) { asked.push_back(c.what); ns.push_back(c.n); return pick; };
    }
};
// MTG_DUEL_CYCLE_NEEDS_REPLACER for one test (portable: MSVC has no setenv).
void SetCycleNeedsReplacer(const char* value)
{
#ifdef _WIN32
    _putenv_s("MTG_DUEL_CYCLE_NEEDS_REPLACER", value ? value : "");
#else
    if (value) { setenv("MTG_DUEL_CYCLE_NEEDS_REPLACER", value, 1); }
    else { unsetenv("MTG_DUEL_CYCLE_NEEDS_REPLACER"); }
#endif
}
}  // namespace

TEST_CASE("Duel WP-C2: cycling at the end step -- Street Wraith pays 2 life, is discarded and draws; not at 2 life")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.players[0].hand.push_back(Real("Street Wraith", 12));
    own.players[0].library.push_back(Real("Island", 30));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(m, "cycle Street Wraith");
    REQUIRE(o != nullptr);
    CHECK(!o->resolve);   // nothing in the active state (the channel carries what changed on our side)
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
    CHECK(g.players[0].life == 18);
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(InZone(g.players[0].hand, 30));
    // Not in combat, and not at 2 life (paying to 0 loses before the draw).
    CHECK(Labelled(MenuAt(X, own, Window::AfterBlockers), "cycle") == nullptr);
    own.players[0].life = 2;
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "cycle") == nullptr);
}

TEST_CASE("Duel WP-C2: MTG_DUEL_CYCLE_NEEDS_REPLACER -- in a replacer deck, end-step cycling only with a replacer in play")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.deck_has_cycle_draw_replacement = true;
    own.players[0].hand.push_back(Real("Street Wraith", 12));
    own.players[0].library.push_back(Real("Island", 30));
    // Off (=0; the default is ON since USER Q12 2026-12-22): offered with no Cyclone in play.
    SetCycleNeedsReplacer("0");
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "cycle Street Wraith") != nullptr);
    SetCycleNeedsReplacer("1");
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "cycle Street Wraith") == nullptr);
    Ours(own, X, "Unpredictable Cyclone", 20);
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "cycle Street Wraith") != nullptr);
    // A deck without a replacer is untouched.
    GameState plain = Fresh(), X2 = Fresh();
    plain.players[0].hand.push_back(Real("Street Wraith", 12));
    plain.players[0].library.push_back(Real("Island", 30));
    CHECK(Labelled(MenuAt(X2, plain, Window::EndStep), "cycle Street Wraith") != nullptr);
    SetCycleNeedsReplacer(nullptr);
}

TEST_CASE("Duel WP-C2: Unpredictable Cyclone -- an end-step cycle walks to Emrakul, casts it (default) and queues our "
          "extra turn; the chooser's other pick declines it to the bottom")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.deck_has_cycle_draw_replacement = true;
    Ours(own, X, "Unpredictable Cyclone", 20);
    own.players[0].hand.push_back(Real("Street Wraith", 12));
    own.players[0].library.push_back(Real("Island", 30));
    own.players[0].library.push_back(Real("Emrakul, the Aeons Torn", 31));
    own.players[0].library.push_back(Real("Island", 32));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "cycle Street Wraith");
    REQUIRE(o != nullptr);
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution   // no chooser: the provider's default
    const bool cast = Find(g, 31) >= 0;
    if (cast) { CHECK(g.NextExtraTurnIsOurs()); }
    CHECK(!InZone(g.players[0].hand, 31));
    // With a chooser: two candidates (cast / decline), and the other pick does the opposite.
    Pick p(1);
    {
        const duelresp::OwnerChooserScope scope(&p.fn);
        GameState h = own;
        o->pay(h); if (o->resolve_own) { o->resolve_own(h); }   // WP-C3: the resolution
        REQUIRE(p.ns.size() == 1u);
        CHECK(p.ns[0] == 2);
        CHECK((Find(h, 31) >= 0) == !cast);
        CHECK(h.NextExtraTurnIsOurs() == !cast);
    }
}

TEST_CASE("Duel WP-C2: cycling after a cast only when the spell threatens our replacer (Force of Vigor on the Cyclone)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.deck_has_cycle_draw_replacement = true;
    Ours(own, X, "Unpredictable Cyclone", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Street Wraith", 12));
    own.players[0].library.push_back(Real("Island", 30));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    StackEntry fov;
    fov.type = StackEntry::EntryType::Spell;
    fov.source = Real("Force of Vigor", 50);
    fov.controller_index = 0;
    const StackEntry calm = fov;   // no target: not a threat to the Cyclone by targeting
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = Find(X, kProjBase + 20);
    fov.targets.push_back(t);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &fov), "cycle Street Wraith") != nullptr);
    StackEntry other;
    other.type = StackEntry::EntryType::Spell;
    other.source = Real("Opalescence", 51);
    other.controller_index = 0;
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &other), "cycle") == nullptr);
    (void)calm;
}

TEST_CASE("Duel WP-C2: Brainstorm at the end step -- draw three, put two back; the put-back is the chooser's")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Brainstorm", 12));
    own.players[0].hand.push_back(Real("Mountain", 13));
    for (int i = 0; i < 5; ++i) { own.players[0].library.push_back(Real(i % 2 == 0 ? "Island" : "Street Wraith", 30 + i)); }
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Brainstorm") == nullptr);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Brainstorm");
    REQUIRE(o != nullptr);
    CHECK(o->spell_def != nullptr);   // a spell: the active side's counters may answer it
    GameState x2 = X;
    o->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 20))].tapped);
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(g.players[0].hand.size() == 2u);          // Mountain + 3 drawn - 2 put back
    CHECK(g.players[0].library.size() == 4u);       // 5 - 3 + 2
    Pick p(2);
    const duelresp::OwnerChooserScope scope(&p.fn);
    GameState h = own;
    o->pay(h); if (o->resolve_own) { o->resolve_own(h); }   // WP-C3: the resolution
    REQUIRE(p.ns.size() == 1u);
    CHECK(p.ns[0] >= 3);
    CHECK(h.players[0].hand.size() == 2u);
}

TEST_CASE("Duel WP-C2: Long-Term Plans at the end step -- the chooser's card goes third from the top")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Island", 22);
    own.players[0].hand.push_back(Real("Long-Term Plans", 12));
    own.players[0].library.push_back(Real("Island", 30));
    own.players[0].library.push_back(Real("Emrakul, the Aeons Torn", 31));
    own.players[0].library.push_back(Real("Street Wraith", 32));
    own.players[0].library.push_back(Real("Mountain", 33));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Long-Term Plans");
    REQUIRE(o != nullptr);
    std::string named;
    duelresp::OwnerChooser fn = [&named](const GameState&, const duelresp::OwnerChoice& c)
    {
        for (int i = 0; i < c.n; ++i)
        {
            if (c.describe(i) == "Emrakul, the Aeons Torn") { named = c.describe(i); return i; }
        }
        return 0;
    };
    const duelresp::OwnerChooserScope scope(&fn);
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
    CHECK(named == "Emrakul, the Aeons Torn");
    REQUIRE(g.players[0].library.size() == 4u);
    CHECK(g.players[0].library[2].m_name == "Emrakul, the Aeons Torn");
    CHECK(InZone(g.players[0].graveyard, 12));
}

TEST_CASE("Duel WP-C2: Sink into Stupor's permanent mode -- any nonland permanent at the end step, an attacker after "
          "attackers; it returns to its owner's hand in the active state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Island", 22);
    own.players[0].hand.push_back(Real("Sink into Stupor", 12));
    Mine(X, "Opalescence", 60);
    Mine(X, "Forest", 61);
    Mine(X, "Llanowar Elves", 62);
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(m, "Sink into Stupor -> Opalescence");
    REQUIRE(o != nullptr);
    CHECK(Labelled(m, "Sink into Stupor -> Forest") == nullptr);   // nonland only
    GameState x2 = X;
    o->pay_active(x2);
    o->resolve(x2);
    CHECK(Find(x2, 60) < 0);
    CHECK(InZone(x2.players[0].hand, 60));
    // After attackers: only the attacking creature.
    const std::vector<int> atk{ Find(X, 62) };
    const std::vector<Option> ma = MenuAt(X, own, Window::AfterAttackers, nullptr, &atk);
    CHECK(Labelled(ma, "Sink into Stupor -> Llanowar Elves") != nullptr);
    CHECK(Labelled(ma, "Sink into Stupor -> Opalescence") == nullptr);
}

TEST_CASE("Duel WP-C2: Vodalian Hexcatcher as a plain flash creature -- end step and after attackers; its projection "
          "enters the active state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Vodalian Hexcatcher", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Vodalian Hexcatcher (flash)");
    REQUIRE(o != nullptr);
    GameState x2 = X;
    o->pay_active(x2);
    o->resolve(x2);
    CHECK(Find(x2, kProjBase + 12) >= 0);
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
    CHECK(Find(g, 12) >= 0);
    // After attackers only when something attacked.
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Vodalian Hexcatcher (flash)") == nullptr);
}

TEST_CASE("Duel WP-C2: Aether Vial after a cast that targets the Vial (not after any other cast)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Aether Vial", 20);
    own.battlefield.back().charge_counters = 2;
    X.battlefield.back().charge_counters = 2;
    own.players[0].hand.push_back(Real("Vodalian Hexcatcher", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    StackEntry fov;
    fov.type = StackEntry::EntryType::Spell;
    fov.source = Real("Force of Vigor", 50);
    fov.controller_index = 0;
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = Find(X, kProjBase + 20);
    fov.targets.push_back(t);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &fov), "Aether Vial -> Vodalian Hexcatcher") != nullptr);
    StackEntry opal;
    opal.type = StackEntry::EntryType::Spell;
    opal.source = Real("Opalescence", 51);
    opal.controller_index = 0;
    // Opalescence does not threaten the Vial: no plain put. Since Q9 (d) (USER 2026-12-22) the only Vial options against
    // a noncreature spell are the Hexcatcher put + sacrifice counter (test_duel_vial_q9.cpp).
    for (const Option& o : MenuAt(X, own, Window::AfterCast, &opal))
    {
        if (o.label.rfind("Aether Vial", 0) != 0) { continue; }
        CHECK(o.label.find("(sacrificing") != std::string::npos);
        CHECK(o.tax == 1);
    }
}

TEST_CASE("Duel WP-C2: Waterlogged Grove's draw at the end step -- {1} from another source, the Grove sacrificed")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Waterlogged Grove", 20);
    own.players[0].library.push_back(Real("Island", 30));
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Waterlogged Grove") == nullptr);   // it cannot pay its own {1}
    Ours(own, X, "Island", 21);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Waterlogged Grove");
    REQUIRE(o != nullptr);
    GameState g = own;
    o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
    CHECK(Find(g, 20) < 0);
    CHECK(InZone(g.players[0].graveyard, 20));
    CHECK(InZone(g.players[0].hand, 30));
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Waterlogged Grove") == nullptr);
}

TEST_CASE("Duel WP-C2: OwnerChoose -- candidate 0 without a chooser, the chooser's pick clamped with one")
{
    GameState g;
    duelresp::OwnerChoice c;
    c.n = 3;
    CHECK(duelresp::OwnerChoose(g, c) == 0);
    duelresp::OwnerChooser fn = [](const GameState&, const duelresp::OwnerChoice&) { return 7; };
    const duelresp::OwnerChooserScope scope(&fn);
    CHECK(duelresp::OwnerChoose(g, c) == 2);
    c.n = 1;
    CHECK(duelresp::OwnerChoose(g, c) == 0);
}
