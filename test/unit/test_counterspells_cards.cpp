// Counterspells, Tier 1/2 integration (docs/design/analysis-Counterspells.md, 2026-12-24): the shared work packages
//   WP-C1 caster-aware cost (EffectiveSpellCostFor at every duel response cast site; the graveyard-cast colour fix),
//   WP-C2 Memory Lapse as a duel counter (CtrKind::LibraryTop),
//   WP-C3 a responder's own-state RESOLUTION (Remand's draw, Brainstorm, a flash creature) skipped when countered,
// and the cards Sapphire Medallion, Dismiss, Spell Snare, Miscalculation, Mystic Sanctuary and Force of Will.
// "Pass" is never listed by a menu: the driver always offers it (GenericWindow / SearchResponse).
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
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

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell = nullptr)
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

// The active side's answers to a responder's spell `name` (card number `number` in the responder's state).
std::vector<Option> AnswersTo(const GameState& X, const std::string& name, int number, bool payer_can_pay = false)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &DefOf(name);
    f.spell_number = number;
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &X;
    cc.answering = &f;
    cc.payer_can_pay = [payer_can_pay](int) { return payer_can_pay; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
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
int TappedCount(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == ctrl && p.tapped) { ++n; } }
    return n;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// WP-C1: the caster-aware cost.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("Counterspells WP-C1: EffectiveSpellCostFor -- the CASTER's Sapphire Medallions discount its blue spells, "
          "whoever is the active player")
{
    Load();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Put(s, "Sapphire Medallion", 100, 0);
    const CardDefinition& dismiss = DefOf("Dismiss");
    const CardDefinition& cs = DefOf("Counterspell");
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 1);   // {2}{U}{U} -> {1}{U}{U}
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).blue == 2);
    Put(s, "Sapphire Medallion", 101, 0);
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 0);   // -> {U}{U}
    CHECK(EffectiveSpellCostFor(cs, s, 0).generic == 0);        // {U}{U}: no generic to reduce
    CHECK(EffectiveSpellCostFor(cs, s, 0).blue == 2);
    // Not a red spell, not the colourless Medallion itself.
    CHECK(EffectiveSpellCostFor(DefOf("Lightning Bolt"), s, 0).red == 1);
    CHECK(EffectiveSpellCostFor(DefOf("Sapphire Medallion"), s, 0).generic == 2);
    // The OTHER player's caster gets nothing from our Medallions.
    CHECK(EffectiveSpellCostFor(dismiss, s, 1).generic == 2);
    // THE POINT: with the OTHER player active (a response on its turn), the caster is still player 0.
    s.active_player_index = 1;
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 0);
    CHECK(EffectiveSpellCost(dismiss, s).generic == 2);          // the active-player reading: no discount
    // caster == active: EffectiveSpellCost exactly.
    s.active_player_index = 0;
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == EffectiveSpellCost(dismiss, s).generic);
}

TEST_CASE("Counterspells WP-C1: a duel counter on the other side's turn is priced with our Medallion (offered and paid "
          "at the discounted cost)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Remand", 12));   // {1}{U}
    const StackEntry opal = SpellOf("Opalescence", 50);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Remand") == nullptr);   // one Island: {1}{U} unpayable
    Ours(own, X, "Sapphire Medallion", 21);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    const Option* o = Labelled(m, "Remand");
    REQUIRE(o != nullptr);   // {U} on one Island
    GameState o2 = own;
    o->pay(o2);
    CHECK(TappedCount(o2, 0) == 1);   // exactly the Island
    CHECK(o->card_number == 12);      // W3-R45 / R5: the card is the driver's move (casting zone), not the closure's
    CHECK(InZone(o2.players[0].hand, 12));
    // An instant draw at the end step, likewise: Brainstorm is {U} anyway; Dismiss on 3 Islands + Medallion.
    GameState own3 = Fresh(), X3 = Fresh();
    Ours(own3, X3, "Island", 20);
    Ours(own3, X3, "Island", 21);
    Ours(own3, X3, "Island", 22);
    own3.players[0].hand.push_back(Real("Dismiss", 12));
    CHECK(Labelled(MenuAt(X3, own3, Window::AfterCast, &opal), "Dismiss") == nullptr);
    Ours(own3, X3, "Sapphire Medallion", 23);
    CHECK(Labelled(MenuAt(X3, own3, Window::AfterCast, &opal), "Dismiss") != nullptr);
}

TEST_CASE("Counterspells WP-C1: the active side's answer is priced with its own Medallion")
{
    Load();
    GameState X = Fresh();
    Put(X, "Island", 2);
    X.players[0].hand.push_back(Real("Remand", 3));
    CHECK(Labelled(AnswersTo(X, "Force of Vigor", 77), "Remand") == nullptr);
    Put(X, "Sapphire Medallion", 4);
    const std::vector<Option> a = AnswersTo(X, "Force of Vigor", 77);
    const Option* r = Labelled(a, "Remand");
    REQUIRE(r != nullptr);
    GameState x2 = X;
    r->pay_active(x2);
    CHECK(TappedCount(x2, 0) == 1);
}

TEST_CASE("Counterspells WP-C1: a graveyard cast's colour reducer reads the PRINTED colour, not the flashback cost's")
{
    Load();
    // A blue card with a red flashback cost (synthetic: no such card is in the pool, which is why the bug was latent).
    CardDefinition d = DefOf("Counterspell");
    d.card.m_mana_cost = ManaCost{};
    d.card.m_mana_cost.generic = 1;
    d.card.m_mana_cost.blue = 1;
    ManaCost fb;
    fb.generic = 2;
    fb.red = 1;
    d.params.flashback_cost = fb;
    GameState s;
    Put(s, "Sapphire Medallion", 100, 0);
    CHECK(GraveyardCastSpellCost(d, s).generic == 1);   // a blue spell: {2}{R} -> {1}{R}
    CHECK(GraveyardCastSpellCost(d, s).red == 1);
    GameState r;
    Put(r, "Ruby Medallion", 100, 0);
    CHECK(GraveyardCastSpellCost(d, r).generic == 2);   // not a red spell: no discount
}

// ---------------------------------------------------------------------------------------------------------------------
// WP-C3: the responder's own resolution is skipped when countered.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("Counterspells WP-C3: Remand's draw is its RESOLUTION (resolve_own), not its cost; the driver skips it when "
          "the active side counters Remand")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Remand", 12));
    own.players[0].library.push_back(Real("Island", 30));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    const Option* o = Labelled(m, "Remand");
    REQUIRE(o != nullptr);
    GameState paid = own;
    o->pay(paid);
    CHECK(o->card_number == 12);                // W3-R45 / R5: the driver moves the card (casting zone)
    CHECK(InZone(paid.players[0].hand, 12));
    CHECK(!InZone(paid.players[0].hand, 30));   // the cost alone draws nothing (it used to)
    REQUIRE(o->resolve_own);
    o->resolve_own(paid);
    CHECK(InZone(paid.players[0].hand, 30));    // the resolution draws
    // The driver's rule (a countering answer stops the resolution; no answer or a non-countering answer does not) is
    // the exchange's now: test_w3_r3.cpp "W3-R3 cap 2: a countered responder object runs neither resolve nor resolve_own".
}

TEST_CASE("Counterspells WP-C3: an end-step Brainstorm and a flashed creature resolve in resolve_own (a countered one "
          "draws nothing / never enters)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Brainstorm", 12));
    own.players[0].hand.push_back(Real("Vodalian Hexcatcher", 13));
    for (int i = 0; i < 5; ++i) { own.players[0].library.push_back(Real("Island", 30 + i)); }
    const std::vector<Option> m = MenuAt(X, own, Window::EndStep);
    const Option* b = Labelled(m, "Brainstorm");
    REQUIRE(b != nullptr);
    GameState g = own;
    b->pay(g);
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(g.players[0].library.size() == 5u);   // countered here: nothing drawn
    REQUIRE(b->resolve_own);
    b->resolve_own(g);
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(g.players[0].library.size() == 4u);   // 5 - 3 + 2
    const Option* h = Labelled(m, "Vodalian Hexcatcher (flash)");
    REQUIRE(h != nullptr);
    GameState f = own;
    h->pay(f);
    CHECK(Find(f, 13) < 0);                       // countered here: it never enters
    CHECK(InZone(f.players[0].graveyard, 13));
    REQUIRE(h->resolve_own);
    h->resolve_own(f);
    CHECK(Find(f, 13) >= 0);
    CHECK(!InZone(f.players[0].graveyard, 13));
    REQUIRE(h->resolve);                          // its projection in X's state, as before
    GameState x2 = X;
    h->resolve(x2);
    CHECK(Find(x2, kProjBase + 13) >= 0);
}

// ---------------------------------------------------------------------------------------------------------------------
// The cards.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("Counterspells cards: the cards.json params parse")
{
    Load();
    CHECK(DefOf("Sapphire Medallion").params.reduces_spell_color == "U");
    CHECK(DefOf("Dismiss").params.counters_target_spell_to_graveyard);
    CHECK(DefOf("Dismiss").params.draw == 1);
    CHECK(DefOf("Spell Snare").params.counter_target_spell_exact_mv == 2);
    CHECK(DefOf("Counterspell").params.counter_target_spell_exact_mv == -1);
    CHECK(DefOf("Miscalculation").params.counter_unless_pays == 2);
    CHECK(DefOf("Miscalculation").params.goldfish_inert);
    CHECK(DefOf("Miscalculation").params.cycling_cost.has_value());
    CHECK(DefOf("Memory Lapse").params.counters_target_spell_to_library_top);
    CHECK(DefOf("Mystic Sanctuary").params.checkland_min_count == 3);
    CHECK(DefOf("Rootbound Crag").params.checkland_min_count == 1);
    CHECK(DefOf("Mystic Sanctuary").params.etb_untapped_recur_to_top_types.size() == 2u);
    CHECK(DefOf("Force of Will").params.pitch_alt_cost_color == "U");
    CHECK(DefOf("Force of Will").params.pitch_alt_cost_life == 1);
}

TEST_CASE("Counterspells Dismiss: a hard counter that draws -- on resolution, as the responder and as the answer")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int i = 0; i < 4; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(Real("Dismiss", 12));
    own.players[0].library.push_back(Real("Island", 30));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    const Option* o = Labelled(m, "Dismiss");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    GameState g = own;
    o->pay(g);
    CHECK(TappedCount(g, 0) == 4);
    CHECK(!InZone(g.players[0].hand, 30));
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(InZone(g.players[0].hand, 30));
    // As the active side's answer: the draw is in its resolution.
    GameState A = Fresh();
    for (int i = 0; i < 4; ++i) { Put(A, "Island", 2 + i); }
    A.players[0].hand.push_back(Real("Dismiss", 8));
    A.players[0].library.push_back(Real("Island", 9));
    const std::vector<Option> a = AnswersTo(A, "Force of Vigor", 77);
    const Option* d = Labelled(a, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK(d->counters_answered);
    GameState a2 = A;
    d->pay_active(a2);
    REQUIRE(d->resolve);
    d->resolve(a2);
    CHECK(InZone(a2.players[0].hand, 9));
    // Three Islands: not offered.
    GameState own3 = Fresh(), X3 = Fresh();
    for (int i = 0; i < 3; ++i) { Ours(own3, X3, "Island", 20 + i); }
    own3.players[0].hand.push_back(Real("Dismiss", 12));
    CHECK(Labelled(MenuAt(X3, own3, Window::AfterCast, &opal), "Dismiss") == nullptr);
}

TEST_CASE("Counterspells Spell Snare: only a spell of mana value exactly 2 (duel menus and the goldfish rider)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Spell Snare", 12));
    const StackEntry mv2 = SpellOf("Counterspell", 50);
    const StackEntry mv1 = SpellOf("Lightning Bolt", 51);
    const StackEntry mv4 = SpellOf("Opalescence", 52);
    const Option* o = Labelled(MenuAt(X, own, Window::AfterCast, &mv2), "Spell Snare");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &mv1), "Spell Snare") == nullptr);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &mv4), "Spell Snare") == nullptr);
    // The answer: against the responder's Counterspell (MV 2) yes, its Force of Vigor (MV 4) no.
    GameState A = Fresh();
    Put(A, "Island", 2);
    A.players[0].hand.push_back(Real("Spell Snare", 3));
    CHECK(Labelled(AnswersTo(A, "Counterspell", 77), "Spell Snare") != nullptr);
    CHECK(Labelled(AnswersTo(A, "Force of Vigor", 77), "Spell Snare") == nullptr);
    // The goldfish self-target rider's legality predicate.
    GameState s;
    CHECK(CounterRiderCanTarget(s, 0, DefOf("Spell Snare"), DefOf("Sapphire Medallion")));
    CHECK(!CounterRiderCanTarget(s, 0, DefOf("Spell Snare"), DefOf("Dismiss")));
    CHECK(CounterRiderCanTarget(s, 0, DefOf("Counterspell"), DefOf("Dismiss")));
}

TEST_CASE("Counterspells WP-C2 Memory Lapse: a duel counter to the top of its owner's library, both directions")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Memory Lapse", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry opal = SpellOf("Opalescence", 50);
    const Option* o = Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Memory Lapse");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::LibraryTop);
    GameState x2 = X;
    (void)ctrlinject::MoveCounteredSpell(x2, opal, 2);   // the driver's move for LibraryTop
    REQUIRE(x2.players[0].library.size() >= 1u);
    CHECK(x2.players[0].library[0].m_number == 50);
    // Can't be countered: no Memory Lapse.
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &hull), "Memory Lapse") == nullptr);
    // The answer: the responder's spell goes from its graveyard (where its cast put it) to its library top.
    GameState A = Fresh();
    Put(A, "Island", 2);
    Put(A, "Island", 3);
    A.players[0].hand.push_back(Real("Memory Lapse", 4));
    const std::vector<Option> a = AnswersTo(A, "Force of Vigor", 77);
    const Option* ml = Labelled(a, "Memory Lapse");
    REQUIRE(ml != nullptr);
    CHECK(ml->counters_answered);
    GameState y = Fresh();
    y.players[0].graveyard.push_back(Real("Force of Vigor", 77));
    // W3-R45 / R5: the legacy move (the Force has no card_number) is on RESOLUTION, resolve_own (never when countered).
    CHECK(!ml->pay);
    REQUIRE(ml->resolve_own);
    ml->resolve_own(y);
    CHECK(!InZone(y.players[0].graveyard, 77));
    REQUIRE(y.players[0].library.size() >= 1u);
    CHECK(y.players[0].library[0].m_number == 77);
}

TEST_CASE("Counterspells Miscalculation: a hand tax counter (tax 2); as the answer only when the responder cannot pay")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Miscalculation", 12));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const Option* o = Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Miscalculation");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 2);
    CHECK(o->counter == Option::Counter::Graveyard);
    // One Island: not castable ({1}{U}).
    GameState own1 = Fresh(), X1 = Fresh();
    Ours(own1, X1, "Island", 20);
    own1.players[0].hand.push_back(Real("Miscalculation", 12));
    CHECK(Labelled(MenuAt(X1, own1, Window::AfterCast, &opal), "Miscalculation") == nullptr);
    // The answer (the USER-flagged default: only when the responder cannot pay {2}).
    GameState A = Fresh();
    Put(A, "Island", 2);
    Put(A, "Island", 3);
    A.players[0].hand.push_back(Real("Miscalculation", 4));
    CHECK(Labelled(AnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/true), "Miscalculation") == nullptr);
    CHECK(Labelled(AnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/false), "Miscalculation") != nullptr);
}

TEST_CASE("Counterspells Force of Will: the pitch alternative cost -- a separate option, 1 life paid once, the pitched "
          "card blue and never itself")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.players[0].hand.push_back(Real("Force of Will", 12));
    own.players[0].hand.push_back(Real("Counterspell", 13));
    const StackEntry opal = SpellOf("Opalescence", 50);
    std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Force of Will") == 1);   // tapped out: the pitch only
    const Option* o = Labelled(m, "Force of Will (pitch, 1 life)");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    CHECK(o->pitch_color == "U");
    CHECK(o->pitch_count == 1);
    CHECK(Labelled(m, "Counterspell") == nullptr);   // no mana
    GameState x2 = X;
    REQUIRE(o->pay_active);
    o->pay_active(x2);
    CHECK(x2.players[1].life == 19);                 // our life in X's view
    GameState g = own;
    o->pay(g);
    CHECK(o->card_number == 12);                     // W3-R45 / R5: the driver's CastToStack moves the card
    CHECK(InZone(g.players[0].hand, 12));
    CHECK(InZone(g.players[0].hand, 13));            // the pitch is the driver's searched op, not the closure's
    CHECK(g.players[0].life == 20);                  // not paid twice
    // Only a colourless card besides it: no pitch.
    GameState own2 = Fresh();
    own2.players[0].hand.push_back(Real("Force of Will", 12));
    own2.players[0].hand.push_back(Real("Island", 13));
    own2.players[0].hand.push_back(Real("Sapphire Medallion", 14));
    CHECK(Labelled(MenuAt(X, own2, Window::AfterCast, &opal), "Force of Will") == nullptr);
    // Two Forces: one pitch option (the other Force is the pitch).
    GameState own3 = Fresh();
    own3.players[0].hand.push_back(Real("Force of Will", 12));
    own3.players[0].hand.push_back(Real("Force of Will", 13));
    CHECK(CountLabelled(MenuAt(X, own3, Window::AfterCast, &opal), "Force of Will (pitch") == 1);
    // At 1 life: paying would lose at once -- not offered.
    GameState X1 = X;
    X1.players[1].life = 1;
    CHECK(Labelled(MenuAt(X1, own, Window::AfterCast, &opal), "Force of Will") == nullptr);
    // Five Islands: the hard cast too.
    GameState own5 = own, X5 = Fresh();
    for (int i = 0; i < 5; ++i) { Ours(own5, X5, "Island", 20 + i); }
    m = MenuAt(X5, own5, Window::AfterCast, &opal);
    CHECK(Labelled(m, "Force of Will -> ") != nullptr);
    CHECK(Labelled(m, "Force of Will (pitch") != nullptr);
    // Can't be countered: neither.
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    CHECK(Labelled(MenuAt(X5, own5, Window::AfterCast, &hull), "Force of Will") == nullptr);
}

TEST_CASE("Counterspells Force of Will: as our own turn's answer, one pitch option per blue name; life and card paid "
          "in our state")
{
    Load();
    GameState A = Fresh();
    A.players[0].hand.push_back(Real("Force of Will", 3));
    A.players[0].hand.push_back(Real("Counterspell", 4));
    A.players[0].hand.push_back(Real("Dismiss", 5));
    A.players[0].hand.push_back(Real("Island", 6));
    const std::vector<Option> a = AnswersTo(A, "Force of Vigor", 77);
    CHECK(CountLabelled(a, "Force of Will (pitch") == 2);
    const Option* o = Labelled(a, "Force of Will (pitch Counterspell, 1 life)");
    REQUIRE(o != nullptr);
    CHECK(o->counters_answered);
    GameState a2 = A;
    REQUIRE(duel::exch::CastToStack(a2, 0, o->card_number));   // W3-R45 / R5: the driver casts the card first (D2)
    o->pay_active(a2);
    CHECK(a2.players[0].life == 19);
    CHECK(o->card_number == 3);
    CHECK(InZone(a2.players[0].casting, 3));
    CHECK(InZone(a2.exile, 4));
    CHECK(InZone(a2.players[0].hand, 5));
}

TEST_CASE("Counterspells Mystic Sanctuary: a COUNTED check land (three other Islands); the default count stays one")
{
    Load();
    const CardDefinition& ms = DefOf("Mystic Sanctuary");
    GameState s;
    Put(s, "Island", 1);
    Put(s, "Island", 2);
    CHECK(LandWouldEnterTapped(s, ms, true, 0));
    Put(s, "Island", 3, 1);                          // the opponent's Island does not count
    CHECK(LandWouldEnterTapped(s, ms, true, 0));
    Put(s, "Mystic Sanctuary", 4);                   // another Sanctuary is an Island
    CHECK(!LandWouldEnterTapped(s, ms, true, 0));
    GameState c;
    Put(c, "Mountain", 1);
    CHECK(!LandWouldEnterTapped(c, DefOf("Rootbound Crag"), true, 0));   // one Mountain is enough, as before
    GameState n;
    Put(n, "Mountain", 1);
    Put(n, "Mountain", 2);
    Put(n, "Mountain", 3);
    CHECK(LandWouldEnterTapped(n, ms, true, 0));     // three lands, no Island
}

TEST_CASE("Counterspells Mystic Sanctuary: the untapped-entry trigger -- pins, decline, tapped entry, the fan")
{
    Load();
    const CardDefinition& ms = DefOf("Mystic Sanctuary");
    GameState s;
    for (int i = 0; i < 3; ++i) { Put(s, "Island", 1 + i); }
    s.players[0].graveyard.push_back(Real("Counterspell", 10));
    s.players[0].graveyard.push_back(Real("Sapphire Medallion", 11));   // not an instant or sorcery
    s.players[0].graveyard.push_back(Real("Brainstorm", 12));
    s.players[0].graveyard.push_back(Real("Counterspell", 13));
    s.players[0].library.push_back(Real("Island", 40));
    const std::vector<std::string> names = RecurToTopNames(s, 0, ms);
    REQUIRE(names.size() == 2u);
    CHECK(names[0] == "Counterspell");
    CHECK(names[1] == "Brainstorm");
    // The fan: every name, then decline.
    CHECK(RecurToTopPinsFor(s, 0, ms) == std::vector<int>{ 1, 2, 0 });
    CHECK(LandHasEntryPinChoice(ms));
    CHECK(!LandEntryPinAffectsMana(ms));
    // Pin 2: Brainstorm on top, known; the deliberate top-stack marker.
    GameState a = s;
    ResolveRecurToTopTrigger(a, 0, ms, /*entered_tapped=*/false, 2);
    CHECK(a.players[0].library[0].m_number == 12);
    CHECK(!InZone(a.players[0].graveyard, 12));
    CHECK(a.top_stacked_card_number == 12);
    // Pin 1: ONE Counterspell, the most recent copy.
    GameState b = s;
    ResolveRecurToTopTrigger(b, 0, ms, false, 1);
    CHECK(b.players[0].library[0].m_number == 13);
    CHECK(InZone(b.players[0].graveyard, 10));
    // Decline, and a tapped entry: nothing moves.
    GameState c = s;
    ResolveRecurToTopTrigger(c, 0, ms, false, 0);
    CHECK(c.players[0].graveyard.size() == 4u);
    GameState d = s;
    ResolveRecurToTopTrigger(d, 0, ms, /*entered_tapped=*/true, 2);
    CHECK(d.players[0].graveyard.size() == 4u);
    // Two Islands: it would enter tapped -- no fan.
    GameState t;
    Put(t, "Island", 1);
    Put(t, "Island", 2);
    t.players[0].graveyard = s.players[0].graveyard;
    CHECK(RecurToTopPinsFor(t, 0, ms).empty());
    // No instant or sorcery: no fan.
    GameState e;
    for (int i = 0; i < 3; ++i) { Put(e, "Island", 1 + i); }
    e.players[0].graveyard.push_back(Real("Sapphire Medallion", 11));
    CHECK(RecurToTopPinsFor(e, 0, ms).empty());
}
