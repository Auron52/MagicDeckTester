// W3-X (docs/design/control-decks-integration-plan-batch5.md, the W3-X row): end-of-turn X spells and the own-instant
// families the duel windows were missing (src/ai/duel/XSpellWindow.inc):
//   X draw / mill (Sphinx's Revelation, Stroke of Genius, Drown in Dreams), X burn (Comet Storm, Explosion), X sweep
//   (Starstorm), instant put-tutors (Whir of Invention, Chord of Calling), instant token makers (Sprout Swarm),
//   Karn's Bastion's end-step proliferate, own-state flashback at the end step (Mystical Teachings), Frantic Search's
//   untap set, the re-priority own actions at a deeper exchange node (E52), the window_x_op mill (Drown's opponent
//   mill) and RemandXResolves for Perplex's discard twin (W1-10 x P24).
// "Pass" is never listed by a menu: the driver always offers it (GenericWindow / SearchResponse).
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"
#include "duel/DuelXOp.h"

#include <algorithm>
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

const CardDefinition& DefOf(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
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
    Card c = DefOf(name).card;
    c.m_number = number;
    return c;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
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

// A permanent of player `ctrl` of `s`.
void Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
}

StackEntry SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = Real(name, number);
    e.controller_index = 0;
    return e;
}

// The window menu; `atk` = the attackers (X battlefield indices) of a combat window.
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

const Option* Exactly(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label == label) { return &o; } }
    return nullptr;
}

int CountLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    int n = 0;
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { ++n; } }
    return n;
}

bool InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

int Controlled(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == ctrl) { ++n; } }
    return n;
}

int TappedCount(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == ctrl && p.tapped) { ++n; } }
    return n;
}

void FillLibrary(GameState& s, int player, const std::string& name, int first, int n)
{ for (int i = 0; i < n; ++i) { s.players[static_cast<std::size_t>(player)].library.push_back(Real(name, first + i)); } }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// (1) X draw: Sphinx's Revelation / Stroke of Genius.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Sphinx's Revelation: an end-step X draw (X = the provider's set, at most our library), its life on "
          "our side of the active state; not offered during combat")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Plains", 20);
    for (int n = 21; n <= 24; ++n) { Ours(own, X, "Island", n); }   // {W}{U}{U} + X = 2 at most
    own.players[0].hand.push_back(Real("Sphinx's Revelation", 12));
    FillLibrary(own, 0, "Island", 30, 6);
    FillLibrary(X, 0, "Mountain", 80, 10);
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);

    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    REQUIRE(CountLabelled(m, "Sphinx's Revelation X=") >= 1);
    for (const Option& o : m)
    {
        if (o.label.rfind("Sphinx's Revelation X=", 0) != 0) { continue; }
        CHECK(o.spell_number == 12);
        CHECK(o.spell_x >= 1);
        CHECK(o.spell_x <= 2);
        CHECK(o.label.find("you draw") != std::string::npos);   // Sphinx targets no player
    }
    const Option* o = Labelled(m, "Sphinx's Revelation X=");
    const int x = o->spell_x;
    GameState g = own;
    REQUIRE(o->pay);
    o->pay(g);
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(g.players[0].library.size() == 6u);   // countered here: nothing drawn
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(g.players[0].library.size() == static_cast<std::size_t>(6 - x));
    REQUIRE(o->resolve);
    GameState x2 = X;
    o->resolve(x2);
    CHECK(x2.players[1].life == 20 + x);   // our life during X's turn is player 1 there

    // During combat (not lethal, not ours to hurry): nothing.
    const std::vector<Option> aa = MenuAt(X, own, Window::AfterAttackers);
    CHECK(CountLabelled(aa, "Sphinx's Revelation") == 0);
    // After a cast: nothing either.
    const StackEntry bolt = SpellOf("Lightning Bolt", 50);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &bolt), "Sphinx's Revelation") == 0);
}

TEST_CASE("W3-X Stroke of Genius: a draw that decks the active side NOW (its library + 1, CR 704.5b) is offered "
          "during combat; the goldfish's 'whole library' X waits for the end step")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 24; ++n) { Ours(own, X, "Island", n); }   // {2}{U} + X = 2 at most
    own.players[0].hand.push_back(Real("Stroke of Genius", 12));
    FillLibrary(own, 0, "Island", 30, 6);
    FillLibrary(X, 0, "Mountain", 80, 1);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0u);

    const std::vector<Option> aa = MenuAt(X, own, Window::AfterAttackers);
    const Option* kill = Exactly(aa, "Stroke of Genius X=2 (they draw 2)");
    REQUIRE(kill != nullptr);
    CHECK(Exactly(aa, "Stroke of Genius X=1 (they draw 1)") == nullptr);
    CHECK(CountLabelled(aa, "Stroke of Genius X=") == 1);   // no own draw during combat
    REQUIRE(kill->resolve);
    GameState x2 = X;
    kill->resolve(x2);
    CHECK(x2.players[0].library.empty());

    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    CHECK(Exactly(es, "Stroke of Genius X=1 (they draw 1)") != nullptr);
    CHECK(Exactly(es, "Stroke of Genius X=2 (they draw 2)") != nullptr);
    CHECK(Labelled(es, "Stroke of Genius X=1 (you draw") != nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// (2) X burn and (3) X sweep.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Comet Storm: the face and a lethal creature at the end step, a kicked two-target cast at its own "
          "max X; during combat only a lethal amount at an attacker or the face")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 24; ++n) { Ours(own, X, "Mountain", n); }
    own.players[0].hand.push_back(Real("Comet Storm", 12));
    Put(X, "Reclamation Sage", 60, 0);   // 2/1, X's
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);

    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    const Option* face = Exactly(es, "Comet Storm X=3 -> face");
    REQUIRE(face != nullptr);
    CHECK(Exactly(es, "Comet Storm X=3 -> Reclamation Sage") != nullptr);
    const Option* two = Exactly(es, "Comet Storm (kicked x1) X=2 -> face, Reclamation Sage");
    REQUIRE(two != nullptr);
    CHECK(two->spell_x == 2);
    CHECK(CountLabelled(es, "Comet Storm (kicked x2)") == 0);   // three targets: only two exist

    REQUIRE(face->resolve);
    GameState x2 = X;
    face->resolve(x2);
    CHECK(x2.players[0].life == 17);
    GameState x3 = X;
    REQUIRE(two->resolve);
    two->resolve(x3);
    CHECK(x3.players[0].life == 18);
    const int si = Find(x3, 60);
    CHECK((si < 0 || x3.battlefield[static_cast<std::size_t>(si)].damage >= 2));

    // After attackers with no attacker and 20 life: no target the window may hurry.
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Comet Storm") == 0);
    // ...but the attacking Sage is.
    const std::vector<int> atk{ Find(X, 60) };
    const std::vector<Option> aa = MenuAt(X, own, Window::AfterAttackers, nullptr, &atk);
    CHECK(Exactly(aa, "Comet Storm X=3 -> Reclamation Sage") != nullptr);
    CHECK(Exactly(aa, "Comet Storm X=3 -> face") == nullptr);
}

TEST_CASE("W3-X Starstorm: an X sweep after blockers (every X 1..max: the generic provider's sweeper set)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 23; ++n) { Ours(own, X, "Mountain", n); }   // {R}{R} + X = 2 at most
    own.players[0].hand.push_back(Real("Starstorm", 12));
    Put(X, "Reclamation Sage", 60, 0);
    const std::vector<int> atk{ Find(X, 60) };
    const std::vector<Option> ab = MenuAt(X, own, Window::AfterBlockers, nullptr, &atk);
    const Option* one = Exactly(ab, "Starstorm X=1 (each creature)");
    REQUIRE(one != nullptr);
    CHECK(Exactly(ab, "Starstorm X=2 (each creature)") != nullptr);
    REQUIRE(one->resolve);
    GameState x2 = X;
    one->resolve(x2);
    const int si = Find(x2, 60);
    CHECK((si < 0 || x2.battlefield[static_cast<std::size_t>(si)].damage >= 1));
    // Not at a cast.
    const StackEntry bolt = SpellOf("Lightning Bolt", 50);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &bolt), "Starstorm") == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// (4) Instant put-tutors.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Whir of Invention: an end-step put-tutor at X = the fetched artifact's mana value, improvised by an "
          "untapped artifact; the artifact's projection enters X's state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 23; ++n) { Ours(own, X, "Island", n); }
    Ours(own, X, "Lightning Greaves", 25);   // improvise: pays {1}
    own.players[0].hand.push_back(Real("Whir of Invention", 12));
    own.players[0].library.push_back(Real("Ratchet Bomb", 40));   // {2}
    FillLibrary(own, 0, "Island", 41, 3);

    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    const Option* o = Exactly(es, "Whir of Invention X=2 -> Ratchet Bomb");
    REQUIRE(o != nullptr);
    CHECK(o->spell_x == 2);
    GameState g = own;
    REQUIRE(o->pay);
    o->pay(g);
    const int gi = Find(g, 25);
    REQUIRE(gi >= 0);
    CHECK(g.battlefield[static_cast<std::size_t>(gi)].tapped);   // the improvise body
    CHECK(Find(g, 40) < 0);                                     // countered here: nothing fetched
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(Find(g, 40) >= 0);
    CHECK(!InZone(g.players[0].hand, 12));
    REQUIRE(o->resolve);
    GameState x2 = X;
    o->resolve(x2);
    CHECK(Find(x2, kProjBase + 40) >= 0);
    // An artifact fetch acts on nothing in X's turn: not during combat.
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Whir of Invention") == 0);
}

TEST_CASE("W3-X Chord of Calling: a creature fetched after attackers is a blocker (its projection in X's state)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 23; ++n) { Ours(own, X, "Forest", n); }   // {G}{G}{G} + X = 1
    own.players[0].hand.push_back(Real("Chord of Calling", 12));
    own.players[0].library.push_back(Real("Llanowar Elves", 40));
    FillLibrary(own, 0, "Forest", 41, 3);
    Put(X, "Reclamation Sage", 60, 0);
    const std::vector<int> atk{ Find(X, 60) };
    const std::vector<Option> aa = MenuAt(X, own, Window::AfterAttackers, nullptr, &atk);
    const Option* o = Exactly(aa, "Chord of Calling X=1 -> Llanowar Elves");
    REQUIRE(o != nullptr);
    REQUIRE(o->resolve);
    GameState x2 = X;
    o->resolve(x2);
    const int pi = Find(x2, kProjBase + 40);
    REQUIRE(pi >= 0);
    CHECK(x2.battlefield[static_cast<std::size_t>(pi)].controller_index == 1);
    // No attack: it waits for the end step.
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Chord of Calling") == 0);
    CHECK(Exactly(MenuAt(X, own, Window::EndStep), "Chord of Calling X=1 -> Llanowar Elves") != nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// (5) Instant token makers.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Sprout Swarm: a flash chump blocker after attackers; the buyback cast returns it to hand")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Forest", 20);
    Ours(own, X, "Forest", 21);
    own.players[0].hand.push_back(Real("Sprout Swarm", 12));
    Put(X, "Reclamation Sage", 60, 0);
    const std::vector<int> atk{ Find(X, 60) };
    const std::vector<Option> aa = MenuAt(X, own, Window::AfterAttackers, nullptr, &atk);
    const Option* o = Exactly(aa, "Sprout Swarm");
    REQUIRE(o != nullptr);
    CHECK(Exactly(aa, "Sprout Swarm (buyback)") == nullptr);   // {4}{G}: unaffordable
    const int before_x = Controlled(X, 1);
    REQUIRE(o->resolve);
    GameState x2 = X;
    o->resolve(x2);
    CHECK(Controlled(x2, 1) == before_x + 1);   // the Saproling's projection
    GameState g = own;
    o->pay(g);
    const int before = Controlled(g, 0);
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(Controlled(g, 0) == before + 1);
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Sprout Swarm") == 0);   // no attack: no blocker needed

    // The buyback, at the end step with five Forests.
    for (int n = 22; n <= 24; ++n) { Ours(own, X, "Forest", n); }
    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    const Option* b = Exactly(es, "Sprout Swarm (buyback)");
    REQUIRE(b != nullptr);
    CHECK(Exactly(es, "Sprout Swarm") != nullptr);
    GameState h = own;
    b->pay(h);
    CHECK(!InZone(h.players[0].hand, 12));
    REQUIRE(b->resolve_own);
    b->resolve_own(h);
    CHECK(InZone(h.players[0].hand, 12));
    CHECK(!InZone(h.players[0].graveyard, 12));
}

// ---------------------------------------------------------------------------------------------------------------------
// (6) Karn's Bastion.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Karn's Bastion: an end-step proliferate of the active side's poison (resolve, X's state); not during "
          "combat")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Karn's Bastion", 19);
    for (int n = 20; n <= 23; ++n) { Ours(own, X, "Island", n); }
    X.players[0].poison_counters = 3;
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    REQUIRE(CountLabelled(es, "Karn's Bastion: proliferate (") >= 1);
    const Option* o = nullptr;
    for (const Option& e : es) { if (e.label.rfind("Karn's Bastion: proliferate (", 0) == 0 && e.resolve) { o = &e; } }
    REQUIRE(o != nullptr);
    GameState g = own;
    REQUIRE(o->pay);
    o->pay(g);
    const int bi = Find(g, 19);
    REQUIRE(bi >= 0);
    CHECK(g.battlefield[static_cast<std::size_t>(bi)].tapped);
    CHECK(TappedCount(g, 0) == 5);   // {4} by the Islands, {T} by itself
    GameState x2 = X;
    o->resolve(x2);
    CHECK(x2.players[0].poison_counters == 4);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Karn's Bastion") == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// (7) Impulse, Frantic Search, Mystical Teachings' flashback.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X Impulse: a cast dig at the end step")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Impulse", 12));
    FillLibrary(own, 0, "Island", 30, 6);
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Impulse") != nullptr);
}

TEST_CASE("W3-X Frantic Search: one option per distinct untap set; its resolve untaps the same lands' projections in "
          "X's state; offered after a cast only while a counter is in hand")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 22; ++n) { Ours(own, X, "Island", n); }
    Ours(own, X, "Plains", 23, /*tapped=*/true);
    Ours(own, X, "Mountain", 24, /*tapped=*/true);
    own.players[0].hand.push_back(Real("Frantic Search", 12));
    FillLibrary(own, 0, "Island", 30, 6);
    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    REQUIRE(CountLabelled(es, "Frantic Search") >= 2);   // five tapped lands of three names, three untapped
    for (const Option& o : es)
    {
        if (o.label.rfind("Frantic Search", 0) != 0) { continue; }
        REQUIRE(o.resolve);
        REQUIRE(o.pay_active);
        GameState x2 = X;
        o.pay_active(x2);
        CHECK(TappedCount(x2, 1) == 5);
        o.resolve(x2);
        CHECK(TappedCount(x2, 1) == 2);   // three lands untapped
        GameState g = own;
        o.pay(g);
        REQUIRE(o.resolve_own);
        o.resolve_own(g);
        CHECK(TappedCount(g, 0) == 2);
    }
    // After a cast: only with a counter in hand (Frantic, then counter with the lands it untapped).
    const StackEntry bolt = SpellOf("Lightning Bolt", 50);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &bolt), "Frantic Search") == 0);
    own.players[0].hand.push_back(Real("Counterspell", 13));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &bolt), "Frantic Search") >= 1);
}

TEST_CASE("W3-X Mystical Teachings: an end-step flashback from the graveyard, exiled on resolution and when countered")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n <= 24; ++n) { Ours(own, X, "Island", n); }
    Ours(own, X, "Swamp", 25);   // {5}{B}
    own.players[0].graveyard.push_back(Real("Mystical Teachings", 12));
    own.players[0].library.push_back(Real("Brainstorm", 40));
    FillLibrary(own, 0, "Island", 41, 3);
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> es = MenuAt(X, own, Window::EndStep);
    const Option* o = Exactly(es, "Mystical Teachings (flashback)");
    REQUIRE(o != nullptr);
    GameState g = own;
    REQUIRE(o->pay);
    o->pay(g);
    CHECK(!InZone(g.players[0].graveyard, 12));
    CHECK(InZone(g.exile, 12));   // countered here: exiled
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(InZone(g.players[0].hand, 40));
    CHECK(InZone(g.exile, 12));
    CHECK(!InZone(g.players[0].graveyard, 12));
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterAttackers), "Mystical Teachings (flashback)") == 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// (8) Re-priority (E52) at a deeper exchange node.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X re-priority: at a deeper node with nothing live above the window, our own actions are offered again "
          "(on the tracked state); with a live object above, only answers")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Brainstorm", 14));
    FillLibrary(own, 0, "Island", 30, 6);
    duelresp::ExchangeCtx c;
    c.window = Window::EndStep;
    c.holder_is_active = false;
    c.active = &X;
    c.owner = &own;
    c.level = 2;   // Y acted, X answered; both resolved
    duelhook::PrioritySite site;
    site.window = Window::EndStep;
    c.site = &site;
    duelresp::ExchangeCtx::Item done;
    done.ordinal = 1;
    done.ctrl = 1;
    done.obj = Option::Obj::Spell;
    done.def = CardDatabase::Instance().Lookup("Impulse");
    done.number = 13;
    done.gone = true;
    done.label = "Impulse";
    c.stack = { done };
    std::vector<Option> out;
    opresp::ExchangeMenu(c, out);
    CHECK(Labelled(out, "Brainstorm") != nullptr);

    // A live object above the window (our own spell waiting): no own action at this node.
    c.stack[0].gone = false;
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(Labelled(out, "Brainstorm") == nullptr);

    // The active side holding priority: never our actions.
    c.stack[0].gone = true;
    c.holder_is_active = true;
    out.clear();
    opresp::ExchangeMenu(c, out);
    CHECK(Labelled(out, "Brainstorm") == nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// window_x_op: the mill (Drown in Dreams' opponent mill under the split).
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X window_x_op: a mill of the top k is Op::Mill (not unsupported), a draw is still Op::Draw; the codec "
          "round-trips the mill")
{
    Load();
    GameState s = Fresh();
    FillLibrary(s, 0, "Island", 30, 5);
    const std::vector<int> lib0 = duel::xop::LibNums(s);
    const std::vector<int> hand0 = duel::xop::HandNums(s);
    GameState milled = s;
    REQUIRE(MillPlayerLibrary(milled, 0, 2) == 2);
    std::vector<duel::xop::Op> ops;
    std::vector<int> sampled;
    REQUIRE(duel::xop::Classify(lib0, hand0, milled, ops, sampled));
    REQUIRE(ops.size() == 1u);
    CHECK(ops[0].kind == duel::xop::Op::Kind::Mill);
    CHECK(ops[0].n == 2);
    REQUIRE(sampled.size() == 2u);
    CHECK(sampled[0] == lib0[0]);
    CHECK(sampled[1] == lib0[1]);
    const duel::xop::Op back = duel::xop::OpFromJson(duel::xop::OpToJson(ops[0]));
    CHECK(back.kind == duel::xop::Op::Kind::Mill);
    CHECK(back.n == 2);

    GameState drew = s;
    TrickDraw(drew, 0, 2);
    REQUIRE(duel::xop::Classify(lib0, hand0, drew, ops, sampled));
    REQUIRE(ops.size() == 1u);
    CHECK(ops[0].kind == duel::xop::Op::Kind::Draw);

    // The real side's mill returns the milled cards, top first.
    GameState real = s;
    const std::vector<Card> got = duel::xop::ApplyReal(real, back);
    REQUIRE(got.size() == 2u);
    CHECK(got[0].m_number == lib0[0]);
    CHECK(real.players[0].graveyard.size() == 2u);
}

// ---------------------------------------------------------------------------------------------------------------------
// W1-10 x P24: Perplex's discard twin resolves X.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W3-X RemandXResolves: Perplex's 'discard your hand' twin (remand_discard) is the shape where X resolves")
{
    Load();
    Action a;
    a.def = &DefOf("Lightning Bolt");
    CHECK(!RemandXResolves(a));
    a.remand_discard = 1;
    CHECK(RemandXResolves(a));
}
