// WP10d (docs/design/duel-audit-round2.md WP10 10d, R2-15, round-1 E2): counterspells and their kin in the duel response
// windows (ai/duel/OpponentResponses.h section 5). Per card: Counterspell, Drown in the Loch, Remand, Sink into Stupor,
// Vodalian Hexcatcher, Mausoleum Wanderer, Boros Charm, Ranger-Captain of Eos -- legal targets, mana, "can't be
// countered", where the countered spell goes, the closures in both states; the active side's answers to the other
// side's spell (Remand vs a Force of Vigor); the tax counter's "pay" helpers; Ranger-Captain's lock and its window.
// "Pass" is never listed by a menu: the driver always offers it (GenericWindow / SearchResponse, WP10a's units).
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

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
Permanent& Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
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
    return own.battlefield.back();
}

// A permanent of the active side (player 0 of X's state).
Permanent& Mine(GameState& X, const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    X.battlefield.push_back(p);
    return X.battlefield.back();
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
}  // namespace

TEST_CASE("Duel WP10d: Counterspell -- {U}{U} at the after-cast window only, against any spell that can be countered; "
          "the lands are tapped in both states and the card goes to the graveyard")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Counterspell", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry opal = SpellOf("Opalescence", 50);
    // One Island: not payable.
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Counterspell") == nullptr);
    Ours(own, X, "Island", 21);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    const Option* o = Labelled(m, "Counterspell");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    CHECK(o->tax == 0);
    CHECK(o->answerable);
    // Not at another window (nothing on the stack to target).
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Counterspell") == nullptr);
    // pay_active taps both Island projections; pay moves the card and taps the lands.
    GameState x2 = X;
    o->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 20))].tapped);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 21))].tapped);
    GameState o2 = own;
    // W3-R45 / R5 (D2): the driver casts the card (hand -> casting) and moves it on when it leaves the stack.
    CHECK(o->card_number == 12);
    REQUIRE(duel::exch::CastToStack(o2, 0, o->card_number));
    o->pay(o2); if (o->resolve_own) { o->resolve_own(o2); }   // WP-C3: the resolution
    REQUIRE(duel::exch::LeaveCasting(o2, 0, o->card_number, duel::exch::kGraveyard));
    CHECK(InZone(o2.players[0].graveyard, 12));
    CHECK(!InZone(o2.players[0].hand, 12));
    // "This spell can't be countered" (Hullbreaker Horror): no counter.
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &hull), "Counterspell") == nullptr);
    // A countered spell goes to its owner's graveyard (the driver's move).
    GameState x3 = X;
    (void)ctrlinject::MoveCounteredSpell(x3, opal, 0);
    CHECK(InZone(x3.players[0].graveyard, 50));
}

TEST_CASE("Duel WP10d: Drown in the Loch -- counters only a spell of mana value at most the caster's graveyard size")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Swamp", 21);
    own.players[0].hand.push_back(Real("Drown in the Loch", 12));
    const StackEntry opal = SpellOf("Opalescence", 50);   // mana value 4
    for (int i = 0; i < 3; ++i) { X.players[0].graveyard.push_back(Real("Forest", 60 + i)); }
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Drown in the Loch") == nullptr);
    X.players[0].graveyard.push_back(Real("Forest", 63));
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);   // named: `o` points into it
    const Option* o = Labelled(m, "Drown in the Loch");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
}

TEST_CASE("Duel WP10d: Remand -- {1}{U}, the spell returns to its owner's hand and Remand's caster draws a card")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Remand", 12));
    own.players[0].library.push_back(Real("Island", 30));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const Option* o = nullptr;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    o = Labelled(m, "Remand");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Hand);
    GameState o2 = own;
    REQUIRE(duel::exch::CastToStack(o2, 0, o->card_number));   // W3-R45 / R5: the driver's move (D2)
    o->pay(o2); if (o->resolve_own) { o->resolve_own(o2); }   // WP-C3: the resolution
    REQUIRE(duel::exch::LeaveCasting(o2, 0, o->card_number, duel::exch::kGraveyard));
    CHECK(InZone(o2.players[0].graveyard, 12));
    CHECK(InZone(o2.players[0].hand, 30));   // the draw
    GameState x2 = X;
    (void)ctrlinject::MoveCounteredSpell(x2, opal, 1);
    CHECK(InZone(x2.players[0].hand, 50));
    CHECK(!InZone(x2.players[0].graveyard, 50));
    // Can't be countered (P24 C3, CR 101.2): Remand still TARGETS it and still resolves -- it counters nothing and
    // its "Draw a card" happens -- so it is offered as a NON-counter (Counter::None) whose draw is resolve_own.
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    const std::vector<Option> mh = MenuAt(X, own, Window::AfterCast, &hull);
    const Option* rh = Labelled(mh, "Remand");
    REQUIRE(rh != nullptr);
    CHECK(rh->counter == Option::Counter::None);
    CHECK(rh->label.find("can't be countered") != std::string::npos);
    CHECK(static_cast<bool>(rh->resolve_own));
}

TEST_CASE("Duel WP10d: Sink into Stupor's spell mode returns even a spell that can't be countered")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Island", 22);
    own.players[0].hand.push_back(Real("Sink into Stupor", 12));
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    const Option* o = nullptr;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &hull);
    o = Labelled(m, "Sink into Stupor");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Hand);
}

TEST_CASE("Duel WP10d: Vodalian Hexcatcher -- sacrifice a Merfolk (one per name, tapped first), noncreature spells only, "
          "a tax of {1}; the sacrificed projection leaves the active state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Vodalian Hexcatcher", 20);
    Ours(own, X, "Lord of Atlantis", 21, /*tapped=*/false);
    Ours(own, X, "Lord of Atlantis", 22, /*tapped=*/true);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry opal = SpellOf("Opalescence", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Vodalian Hexcatcher") == 2);   // Hexcatcher itself, one Lord (the tapped one)
    const Option* lord = Labelled(m, "Vodalian Hexcatcher (sacrificing Lord");
    REQUIRE(lord != nullptr);
    CHECK(lord->tax == 1);
    CHECK(lord->counter == Option::Counter::Graveyard);
    GameState x2 = X;
    lord->pay_active(x2);
    CHECK(Find(x2, kProjBase + 22) < 0);   // the tapped Lord went
    CHECK(Find(x2, kProjBase + 21) >= 0);
    GameState o2 = own;
    lord->pay(o2);
    CHECK(Find(o2, 22) < 0);
    // A creature spell: no Hexcatcher counter.
    const StackEntry elf = SpellOf("Llanowar Elves", 52);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &elf), "Vodalian Hexcatcher") == 0);
}

TEST_CASE("Duel WP10d: Vodalian Hexcatcher has flash -- cast from hand ({1}{U}) then sacrifice it or another Merfolk; "
          "only when none is on the battlefield")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Lord of Atlantis", 22);
    own.players[0].hand.push_back(Real("Vodalian Hexcatcher", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry opal = SpellOf("Opalescence", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Vodalian Hexcatcher (flash") == 2);
    const Option* keep = Labelled(m, "Vodalian Hexcatcher (flash; sacrificing Lord");
    REQUIRE(keep != nullptr);
    GameState x2 = X;
    keep->pay_active(x2);
    CHECK(Find(x2, kProjBase + 22) < 0);
    CHECK(Find(x2, kProjBase + 12) >= 0);   // the flashed Hexcatcher stays, projected
    GameState o2 = own;
    keep->pay(o2);
    CHECK(Find(o2, 12) >= 0);
    CHECK(Find(o2, 22) < 0);
    // With a Hexcatcher already out, no flash option.
    Ours(own, X, "Vodalian Hexcatcher", 23);
    CHECK(CountLabelled(MenuAt(X, own, Window::AfterCast, &opal), "Vodalian Hexcatcher (flash") == 0);
}

TEST_CASE("Duel WP10d: Mausoleum Wanderer -- instants and sorceries only, the tax is its power")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mausoleum Wanderer", 20);
    const StackEntry tutor = SpellOf("Idyllic Tutor", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &tutor);
    const Option* o = Labelled(m, "Mausoleum Wanderer");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 1);
    const StackEntry opal = SpellOf("Opalescence", 51);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Mausoleum Wanderer") == nullptr);
    // A pumped Wanderer (its projection's power in X's state) taxes more.
    X.battlefield[static_cast<std::size_t>(Find(X, kProjBase + 20))].temp_power_bonus = 2;
    const Option* o3 = nullptr;
    const std::vector<Option> m3 = MenuAt(X, own, Window::AfterCast, &tutor);
    o3 = Labelled(m3, "Mausoleum Wanderer");
    REQUIRE(o3 != nullptr);
    CHECK(o3->tax == 3);
}

TEST_CASE("Duel WP10d: Boros Charm's indestructible mode answers a destroy spell, and gives our projections "
          "indestructible in the active state")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Plains", 21);
    Ours(own, X, "Eidolon of the Great Revel", 22);
    own.players[0].hand.push_back(Real("Boros Charm", 12));
    const StackEntry verse = SpellOf("Calming Verse", 50);
    const Option* o = nullptr;
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &verse);
    o = Labelled(m, "Boros Charm (indestructible)");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::None);
    GameState x2 = X;
    o->resolve(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 22))].temp_indestructible);
    const StackEntry opal = SpellOf("Opalescence", 51);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Boros Charm (indestructible)") == nullptr);
}

TEST_CASE("Duel WP10d: Ranger-Captain of Eos -- the sacrifice at the draw step locks the active side's noncreature "
          "spells for the turn (priced out of reach), not its creature spells; the lock ends at the untap step")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Ranger-Captain of Eos", 20);
    const unsigned w = opresp::Windows(own);
    CHECK((w & WindowBit(Window::DrawStep)) != 0u);
    CHECK((w & WindowBit(Window::BeginCombat)) != 0u);
    CHECK((w & WindowBit(Window::AfterCast)) != 0u);
    const std::vector<Option> m = MenuAt(X, own, Window::DrawStep);
    const Option* o = Labelled(m, "Ranger-Captain of Eos");
    REQUIRE(o != nullptr);
    GameState x2 = X;
    o->pay_active(x2);
    CHECK(Find(x2, kProjBase + 20) < 0);
    o->resolve(x2);
    CHECK(x2.noncreature_cast_lock);
    const CardDefinition* opal = CardDatabase::Instance().Lookup("Opalescence");
    const CardDefinition* elf = CardDatabase::Instance().Lookup("Llanowar Elves");
    REQUIRE(opal != nullptr);
    REQUIRE(elf != nullptr);
    CHECK(EffectiveSpellCost(*opal, x2).generic >= 99);
    CHECK(EffectiveSpellCost(*elf, x2).generic == EffectiveSpellCost(*elf, X).generic);
    CHECK(EffectiveSpellCost(*opal, X).generic == opal->card.m_mana_cost.generic);
    // Once locked, not offered again.
    CHECK(Labelled(MenuAt(x2, own, Window::DrawStep), "Ranger-Captain of Eos") == nullptr);
}

TEST_CASE("Duel WP10d: the active side answers the responder's spell -- Remand on a Force of Vigor returns it to the "
          "responder's hand; a Hexcatcher tax counter only when the responder cannot pay")
{
    Load();
    GameState X = Fresh();
    Mine(X, "Island", 1);
    Mine(X, "Island", 2);
    X.players[0].hand.push_back(Real("Remand", 3));
    X.players[0].library.push_back(Real("Island", 4));
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    Option f;
    f.label = "Force of Vigor";
    f.spell_def = fov;
    f.spell_number = 77;
    duelresp::CounterCtx cc;
    cc.window = Window::AfterAttackers;
    cc.active = &X;
    cc.answering = &f;
    std::vector<Option> a;
    opresp::Answers(cc, a);
    const Option* r = Labelled(a, "Remand");
    REQUIRE(r != nullptr);
    CHECK(r->counters_answered);
    CHECK(r->counter == Option::Counter::Hand);   // W3-R45 / R5: a card-numbered target goes to its owner's hand
    GameState x2 = X;
    REQUIRE(duel::exch::CastToStack(x2, 0, r->card_number));   // W3-R45 / R5: the driver's move (D2)
    r->pay_active(x2);
    r->resolve(x2);
    REQUIRE(duel::exch::LeaveCasting(x2, 0, r->card_number, duel::exch::kGraveyard));
    CHECK(InZone(x2.players[0].graveyard, 3));
    CHECK(InZone(x2.players[0].hand, 4));   // Remand's draw
    GameState y = Fresh();
    y.players[0].graveyard.push_back(Real("Force of Vigor", 77));
    // The Force has no card_number (its cost op moved it): the legacy move, on resolution (resolve_own).
    CHECK(!r->pay);
    REQUIRE(r->resolve_own);
    r->resolve_own(y);
    CHECK(InZone(y.players[0].hand, 77));
    // An ability or a put (no spell_def): nothing to counter.
    Option wave;
    wave.label = "Parallax Wave";
    a.clear();
    cc.answering = &wave;
    opresp::Answers(cc, a);
    CHECK(a.empty());
    // Hexcatcher: offered only when the responder cannot pay {1}.
    GameState X2 = Fresh();
    Mine(X2, "Vodalian Hexcatcher", 5);
    cc.active = &X2;
    cc.answering = &f;
    a.clear();
    cc.payer_can_pay = [](int) { return true; };
    opresp::Answers(cc, a);
    CHECK(Labelled(a, "Vodalian Hexcatcher") == nullptr);
    a.clear();
    cc.payer_can_pay = [](int) { return false; };
    opresp::Answers(cc, a);
    const Option* h = Labelled(a, "Vodalian Hexcatcher");
    REQUIRE(h != nullptr);
    GameState x3 = X2;
    h->pay_active(x3);
    CHECK(Find(x3, 5) < 0);
}

TEST_CASE("Duel WP10d: the tax payment helpers -- the active side pays {N} from its untapped sources")
{
    Load();
    GameState X = Fresh();
    Mine(X, "Island", 1);
    CHECK(opresp::CanPayGenericActive(X, 1));
    CHECK(!opresp::CanPayGenericActive(X, 2));
    CHECK(opresp::PayGenericActive(X, 1));
    CHECK(X.battlefield[static_cast<std::size_t>(Find(X, 1))].tapped);
    CHECK(!opresp::CanPayGenericActive(X, 1));
    // The responder's payability reads its sources still usable at the window (a projection tapped in X's state is not).
    GameState own = Fresh(), Xa = Fresh();
    Ours(own, Xa, "Island", 20);
    CHECK(opresp::CanPayGeneric(Xa, own, 1));
    Xa.battlefield[static_cast<std::size_t>(Find(Xa, kProjBase + 20))].tapped = true;
    CHECK(!opresp::CanPayGeneric(Xa, own, 1));
}

TEST_CASE("Duel WP10d: a deck with none of these cards names no counter window and lists no counter")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Forest", 20);
    own.players[0].hand.push_back(Real("Llanowar Elves", 12));
    CHECK(opresp::CounterMenuWindows(own) == 0u);
    const StackEntry opal = SpellOf("Opalescence", 50);
    CHECK(MenuAt(X, own, Window::AfterCast, &opal).empty());
}

bool DuelFcHexCountsOn();   // ManaPayment.cpp (S12FIX-FC item 9; not in ManaPayment.h)

TEST_CASE("Duel cand11-fix: the own-turn Hexcatcher model reads only a Hexcatcher on the other side's REAL board, never "
          "one the opponent forecast added to the lookahead (GameState::duel_fc_hex)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    CHECK_FALSE(DuelOtherSideShowsHexcatcher(X));
    CHECK(DuelHexcatcherFodderIndex(X) < 0);
    Ours(own, X, "Vodalian Hexcatcher", 20);
    Ours(own, X, "Lord of Atlantis", 21, /*tapped=*/true);
    CHECK(DuelIsHexcatcher(X.battlefield[static_cast<std::size_t>(Find(X, kProjBase + 20))].card));   // "<name> (opp)"
    CHECK(DuelOtherSideShowsHexcatcher(X));
    CHECK(DuelHexcatcherFodderIndex(X) == Find(X, kProjBase + 21));   // a non-Hexcatcher Merfolk, tapped first
    // The forecast added this one. S12FIX-FC item 9 (MTG_DUEL_FC_HEX_COUNTS, default ON) REVERSES the cand11 exclusion on
    // purpose: under the NC-K vote each world's forecast is that world's own sample, so its Hexcatcher counts on our later
    // turns. =0 restores the cand11 model (not real).
    X.duel_fc_hex = 1;
    if (DuelFcHexCountsOn())
    {
        CHECK(DuelOtherSideShowsHexcatcher(X));
        CHECK(DuelHexcatcherFodderIndex(X) == Find(X, kProjBase + 21));
    }
    else
    {
        CHECK_FALSE(DuelOtherSideShowsHexcatcher(X));
        CHECK(DuelHexcatcherFodderIndex(X) < 0);
    }
    // A real one beside a forecast one: live.
    Ours(own, X, "Vodalian Hexcatcher", 23);
    CHECK(DuelOtherSideShowsHexcatcher(X));
}

// ---- THE EXACT PAYMENT (duel Claude-play sweep 2, N1/N2, 2026-12-25) ----------------------------------------------------
// The flat pool (AvailableManaPool) credits a dual as one `wild` that pays any pip, and a colored_creature_only land as
// coloured mana for any spell. The menus read it as payability, so they offered (and Remand's closure, ignoring the
// payer's failure, RESOLVED) responses the real payer cannot pay. Every responder's menu, engine or human, now asks the
// real payer, and an option whose simulated payment fails is not offered.

TEST_CASE("Duel sweep 2 N1: Remand is not offered with only Mountain + Blood Crypt untapped (no blue source); an "
          "untapped Island makes it payable again")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    // The keep_37 board: three Islands and a Mountain tapped (our own turn and the first Remand), Blood Crypt and a
    // Mountain untapped.
    Ours(own, X, "Island", 19, /*tapped=*/true);
    Ours(own, X, "Island", 20, /*tapped=*/true);
    Ours(own, X, "Island", 21, /*tapped=*/true);
    Ours(own, X, "Mountain", 25, /*tapped=*/true);
    Ours(own, X, "Blood Crypt", 1);
    Ours(own, X, "Mountain", 26);
    own.players[0].hand.push_back(Real("Remand", 38));
    own.players[0].library.push_back(Real("Island", 40));
    const StackEntry ee = SpellOf("Enchanted Evening", 4);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &ee), "Remand") == nullptr);
    // The responder's own Island untapped (and its projection): payable, and paying taps the Island.
    GameState own2 = own, X2 = X;
    Ours(own2, X2, "Island", 22);
    const std::vector<Option> m = MenuAt(X2, own2, Window::AfterCast, &ee);
    const Option* r = Labelled(m, "Remand");
    REQUIRE(r != nullptr);
    GameState o2 = own2;
    REQUIRE(duel::exch::CastToStack(o2, 0, r->card_number));   // W3-R45 / R5: the driver's move (D2)
    r->pay(o2);
    CHECK(o2.battlefield[static_cast<std::size_t>(Find(o2, 22))].tapped);
    REQUIRE(static_cast<bool>(r->resolve_own));
    r->resolve_own(o2);                                         // WP-C3: the draw is the resolution's
    REQUIRE(duel::exch::LeaveCasting(o2, 0, r->card_number, duel::exch::kGraveyard));
    CHECK(InZone(o2.players[0].graveyard, 38));
    CHECK(InZone(o2.players[0].hand, 40));   // Remand's draw
}

TEST_CASE("Duel sweep 2 N2: cycling Curator of Mysteries ({U}) is not offered at the end step with only Blood Crypt "
          "untapped")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 19, /*tapped=*/true);
    Ours(own, X, "Blood Crypt", 1);
    own.players[0].hand.push_back(Real("Curator of Mysteries", 13));
    own.players[0].library.push_back(Real("Island", 40));
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "cycle Curator of Mysteries") == nullptr);
    GameState own2 = own, X2 = X;
    Ours(own2, X2, "Island", 22);
    const std::vector<Option> m = MenuAt(X2, own2, Window::EndStep);
    const Option* cyc = Labelled(m, "cycle Curator of Mysteries");
    REQUIRE(cyc != nullptr);
    GameState o2 = own2;
    cyc->pay(o2);
    CHECK(!InZone(o2.players[0].hand, 13));
    CHECK(InZone(o2.players[0].hand, 40));   // the cycling draw
}

TEST_CASE("Duel sweep 2: creature-only lands pay Vodalian Hexcatcher's flash but not Sink into Stupor")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    // One Island and two lands whose coloured mana only casts creatures: {1}{U} for a creature, never {U}{U}.
    Ours(own, X, "Island", 20);
    Ours(own, X, "Unclaimed Territory", 21);
    Ours(own, X, "Secluded Courtyard", 22);
    own.players[0].hand.push_back(Real("Sink into Stupor", 12));
    own.players[0].hand.push_back(Real("Vodalian Hexcatcher", 13));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(Labelled(m, "Sink into Stupor") == nullptr);
    CHECK(Labelled(m, "Vodalian Hexcatcher (flash") != nullptr);
    // The permanent mode at the end step (X has a nonland permanent to bounce): not payable either.
    Mine(X, "Opalescence", 51);
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Sink into Stupor") == nullptr);
    // A second Island pays {1}{U}{U} (Island, Island and a creature-only land's {C}).
    Ours(own, X, "Island", 23);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Sink into Stupor") != nullptr);
}

TEST_CASE("Duel sweep 2: the active side's Remand answer is not offered with only Mountain + Blood Crypt untapped")
{
    Load();
    GameState X = Fresh();
    Mine(X, "Mountain", 1);
    Mine(X, "Blood Crypt", 2);
    X.players[0].hand.push_back(Real("Remand", 3));
    X.players[0].library.push_back(Real("Island", 4));
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    Option f;
    f.label = "Force of Vigor";
    f.spell_def = fov;
    f.spell_number = 77;
    duelresp::CounterCtx cc;
    cc.window = Window::AfterAttackers;
    cc.active = &X;
    cc.answering = &f;
    std::vector<Option> a;
    opresp::Answers(cc, a);
    CHECK(Labelled(a, "Remand") == nullptr);
    Mine(X, "Island", 5);
    a.clear();
    opresp::Answers(cc, a);
    CHECK(Labelled(a, "Remand") != nullptr);
}

// S10FIX-RULES item 3 (S10__Merfolk__MBurn__00 seq 52-54). Burn Searing Blazed Merfolk's attacking Phantasmal Image
// copying Vodalian Hexcatcher. The Image's "becomes the target" sacrifice is a TRIGGER above the Blaze (CR 603.3), so
// Merfolk may answer while the Image is still there and sacrifice the doomed Image to its real Hexcatcher's ability:
// Blaze countered, nothing else lost. The exchange resolved the trigger at the cast, and the answer menu folded the
// Image and the real Hexcatcher by name, so the real Hexcatcher paid and both died.
namespace
{
Permanent& ImageOf(GameState& X, const std::string& copied, int number, bool tapped)
{
    Permanent& p = Mine(X, copied, number, tapped);
    p.copy_printed_name = Real("Phantasmal Image", 0).m_name;
    return p;
}
struct S10Space final : duel::exch::Space
{
    std::vector<Option> ys, xs;
    void Menu(const GameState&, const GameState*, const duel::exch::Node& n, std::vector<duel::exch::OptPtr>& out) override
    {
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(duel::exch::Ref(o)); } }
        else if (n.holder == 0 && n.acts == 1) { for (const Option& o : xs) { out.push_back(duel::exch::Ref(o)); } }
    }
    duel::FovScore Leaf(const GameState&, const GameState*, const duel::exch::Node&) override { return {}; }
    void Sba(GameState&, GameState*, const duel::exch::Node&) override {}
};
duel::exch::Cand ActC(int k)
{
    duel::exch::Cand c;
    c.act = k;
    return c;
}
}  // namespace

TEST_CASE("S10FIX-RULES 3: the Hexcatcher answer offers the targeted Image-Hexcatcher apart from the real one")
{
    Load();
    GameState X = Fresh();
    Mine(X, "Vodalian Hexcatcher", 54, /*tapped=*/true);   // the real one, attacking
    ImageOf(X, "Vodalian Hexcatcher", 33, /*tapped=*/true);  // the Image copy, attacking, targeted
    ImageOf(X, "Vodalian Hexcatcher", 32, /*tapped=*/false); // a second Image copy (new), not targeted
    Option blaze;
    blaze.label = "Searing Blaze -> face + Vodalian Hexcatcher #33";
    blaze.spell_def = CardDatabase::Instance().Lookup("Searing Blaze");
    REQUIRE(blaze.spell_def != nullptr);
    blaze.spell_number = 56;
    blaze.target_numbers = { 33 };
    duelresp::CounterCtx cc;
    cc.window = Window::AfterAttackers;
    cc.active = &X;
    cc.answering = &blaze;
    cc.payer_can_pay = [](int) { return false; };   // Burn tapped out
    std::vector<Option> a;
    opresp::Answers(cc, a);
    // One option per kind of object: the real Hexcatcher, the targeted Image, the untargeted Image (was: one by name).
    CHECK(CountLabelled(a, "Vodalian Hexcatcher (sacrificing") == 3);
    bool image_paid = false;
    for (const Option& o : a)
    {
        if (o.label.rfind("Vodalian Hexcatcher (sacrificing", 0) != 0) { continue; }
        GameState x2 = X;
        o.pay_active(x2);
        if (Find(x2, 33) < 0 && Find(x2, 54) >= 0 && Find(x2, 32) >= 0) { image_paid = true; }
    }
    CHECK(image_paid);
}

TEST_CASE("S10FIX-RULES 3: an Image's becomes-the-target trigger waits above the spell; the answer can sacrifice it")
{
    Load();
    GameState X = Fresh();
    Mine(X, "Vodalian Hexcatcher", 54, /*tapped=*/true);
    ImageOf(X, "Vodalian Hexcatcher", 33, /*tapped=*/true);
    Mine(X, "Island", 60);   // a target that is no Image: no trigger queued for it
    CHECK(TargetTriggerPending(X, 33));
    CHECK_FALSE(TargetTriggerPending(X, 54));
    CHECK_FALSE(TargetTriggerPending(X, 60));
    S10Space sp;
    Option blaze;
    blaze.label = "Searing Blaze -> face + Image";
    blaze.target_numbers = { 33 };
    sp.ys = { blaze };
    Option sac_image;
    sac_image.label = "Vodalian Hexcatcher (sacrificing the Image) -> Searing Blaze";
    sac_image.counters_answered = true;
    sac_image.pay_active = [](GameState& g)
    {
        const int i = Find(g, 33);
        if (i >= 0) { SacrificePermanentAt(g, 0, i); }
    };
    sp.xs = { sac_image };
    duel::exch::Exchange xc(sp, duel::exch::Limits::Uncapped());
    GameState s = X;
    duel::exch::Node n = duel::exch::RootNode();
    xc.Apply(s, nullptr, n, ActC(0));   // Burn casts the Blaze
    CHECK(Find(s, 33) >= 0);            // the trigger is on the stack, not resolved
    xc.Apply(s, nullptr, n, duel::exch::Cand{});   // Burn passes: Merfolk holds priority
    REQUIRE(n.holder == 0);
    // (a) Merfolk answers by sacrificing the Image: only the Image is lost.
    {
        GameState a = s;
        duel::exch::Node na = n;
        xc.Apply(a, nullptr, na, ActC(0));
        CHECK(Find(a, 33) < 0);
        xc.Follow(a, nullptr, na, {});   // everyone passes: the answer, the (empty) trigger, then the Blaze's fate
        CHECK(na.leaf);
        CHECK(Find(a, 54) >= 0);   // the real Hexcatcher survives
    }
    // (b) Merfolk passes: the trigger resolves (the Image is sacrificed) and Merfolk gets priority again with the Blaze
    // still on the stack.
    {
        GameState b = s;
        duel::exch::Node nb = n;
        xc.Apply(b, nullptr, nb, duel::exch::Cand{});
        CHECK(Find(b, 33) < 0);
        CHECK_FALSE(nb.leaf);
        CHECK(nb.holder == 0);
        CHECK(nb.st.objs.size() == 2);   // object 0 + the Blaze
        CHECK(nb.fin.remap);
    }
}
