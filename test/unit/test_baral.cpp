// Baral, Chief of Compliance (Delver Counterspell, 2026-12-28):
//   clause 1 -- "Instant and sorcery spells you cast cost {1} less to cast.": clause (5) of the one spell-cost reducer
//               walk (CardParams::reduces_spell_type_mask), caster-aware, in the P13 predicate family;
//   clause 2 -- "Whenever a spell or ability you control counters a spell, you may draw a card. If you do, discard a
//               card.": the duel exchange's counter block (exch::Exchange::FinishResolve) opens a follow-up choice node
//               of the counter's controller (decline / the trigger), whose resolution draws and then searches the discard
//               (opresp::CounterLootFollowUps).
// "Pass" is never listed by a menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/ManaPayment.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "duel/DuelChannel.h"
#include "duel/DuelExchange.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace
{
namespace ex = duel::exch;
using duel::FovScore;
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

const char* const kBaral = "Baral, Chief of Compliance";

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

// A permanent of player `ctrl` of `s`.
void Put(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number == kProjBase + number) { X.battlefield.push_back(pp.perm); }
    }
}

StackEntry SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = Real(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell)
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

std::vector<Option> AnswersTo(const GameState& X, const std::string& name, int number)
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
    cc.payer_can_pay = [](int) { return false; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}

bool InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

// ---- the exchange fixture (the W3-R9 units' Space shape) ----------------------------------------------------------
struct BSpace final : ex::Space
{
    std::vector<Option> ys;                    // Y's root menu
    std::vector<Option> xs;                    // X's answers on top of Y's root act
    bool obj0_spell = true;                    // object 0 is the cast spell (an AfterCast window)
    bool can_pay = true;
    void Menu(const GameState&, const GameState*, const ex::Node& n, std::vector<ex::OptPtr>& out) override
    {
        if (n.holder == 1 && n.acts == 0) { for (const Option& o : ys) { out.push_back(ex::Ref(o)); } return; }
        if (n.holder == 0 && n.acts == 1) { for (const Option& o : xs) { out.push_back(ex::Ref(o)); } }
    }
    FovScore Leaf(const GameState&, const GameState*, const ex::Node&) override { return FovScore{}; }
    void Sba(GameState&, GameState*, const ex::Node&) override {}
    bool XCanPay(const GameState&, int) const override { return can_pay; }
    void XPay(GameState&, int) const override {}
    bool Obj0IsSpell() const override { return obj0_spell; }
};

ex::Cand Act(int k)
{
    ex::Cand c;
    c.act = k;
    return c;
}

// Y's counter of object 0 (Counterspell's shape: a spell, to the graveyard).
Option YCounter(int tax = 0)
{
    Option o;
    o.label = "Counterspell -> the spell";
    o.spell_def = &DefOf("Counterspell");
    o.counter = Option::Counter::Graveyard;
    o.tax = tax;
    return o;
}

int IndexOfLabel(const std::vector<ex::Cand>& cs, const std::string& needle)
{
    for (int i = 0; i < static_cast<int>(cs.size()); ++i)
    { if (cs[static_cast<std::size_t>(i)].label.find(needle) != std::string::npos) { return i; } }
    return -1;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// Clause 1: the card-type cost reducer.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("Baral: the card data -- a clause (5) generic reducer of instants and sorceries, and the counter loot")
{
    Load();
    const CardDefinition& b = DefOf(kBaral);
    CHECK(b.params.reduces_spell_type_mask == (Card::Bit(CardType::Instant) | Card::Bit(CardType::Sorcery)));
    CHECK(ReducesSpellByCardType(b.params));
    CHECK(IsGenericSpellCostReducer(b.params));   // every same-turn credit / bail / gate keyed on the family
    CHECK(IsSpellCostReducer(b.params));          // the deck stamp (GameState::deck_has_cost_reducer)
    CHECK(GenericSpellReductionCeiling(b.params) == 1);
    CHECK(b.params.counters_spell_may_loot);
    CHECK(b.card.IsCreature());
    CHECK_FALSE(SpellMatchesTypeMask(b.params.reduces_spell_type_mask, b.card));   // never discounts itself
}

TEST_CASE("Baral: instants and sorceries cost {1} less GENERIC; Counterspell, creatures and the opponent's spells do "
          "not; it stacks with Sapphire Medallion")
{
    Load();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    const CardDefinition& dismiss = DefOf("Dismiss");          // {2}{U}{U}
    const CardDefinition& fof = DefOf("Fact or Fiction");      // {3}{U}
    const CardDefinition& lapse = DefOf("Memory Lapse");       // {1}{U}
    const CardDefinition& cs = DefOf("Counterspell");          // {U}{U}
    const CardDefinition& deluge = DefOf("Toxic Deluge");      // {2}{B} sorcery
    const CardDefinition& hulk = DefOf("Torrential Gearhulk"); // {4}{U}{U} creature
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 2);
    Put(s, kBaral, 100, 0);
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 1);
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).blue == 2);
    CHECK(EffectiveSpellCostFor(fof, s, 0).generic == 2);
    CHECK(EffectiveSpellCostFor(lapse, s, 0).generic == 0);
    CHECK(EffectiveSpellCostFor(lapse, s, 0).blue == 1);
    CHECK(EffectiveSpellCostFor(deluge, s, 0).generic == 1);   // a sorcery of another colour too
    CHECK(EffectiveSpellCostFor(cs, s, 0).generic == 0);       // no generic to reduce
    CHECK(EffectiveSpellCostFor(cs, s, 0).blue == 2);          // coloured pips never reduced
    CHECK(EffectiveSpellCostFor(hulk, s, 0).generic == 4);     // a creature spell: not an instant / sorcery
    CHECK(EffectiveSpellCostFor(DefOf(kBaral), s, 0).generic == 1);
    // The OTHER player's caster gets nothing from our Baral; the opponent's Baral gives us nothing.
    CHECK(EffectiveSpellCostFor(dismiss, s, 1).generic == 2);
    GameState t;
    Put(t, kBaral, 100, 1);
    CHECK(EffectiveSpellCostFor(dismiss, t, 0).generic == 2);
    // Stacks with Sapphire Medallion under the one floor: Dismiss -> {U}{U}.
    Put(s, "Sapphire Medallion", 101, 0);
    CHECK(EffectiveSpellCostFor(dismiss, s, 0).generic == 0);
    CHECK(EffectiveSpellCostFor(fof, s, 0).generic == 1);
    // A response on the other side's turn: the caster is still player 0.
    s.active_player_index = 1;
    CHECK(EffectiveSpellCostFor(fof, s, 0).generic == 1);
}

TEST_CASE("Baral: a duel counter held up on the opponent's turn is offered at the discounted cost (responder and "
          "active side)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Island", 22);
    own.players[0].hand.push_back(Real("Dismiss", 12));   // {2}{U}{U}: 4 mana, 3 Islands
    const StackEntry opal = SpellOf("Opalescence", 50);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Dismiss") == nullptr);
    Ours(own, X, kBaral, 23);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Dismiss") != nullptr);   // {1}{U}{U}

    GameState A = Fresh();
    Put(A, "Island", 2);
    Put(A, "Island", 3);
    Put(A, "Island", 4);
    A.players[0].hand.push_back(Real("Dismiss", 5));
    CHECK(Labelled(AnswersTo(A, "Force of Vigor", 77), "Dismiss") == nullptr);
    Put(A, kBaral, 6);
    CHECK(Labelled(AnswersTo(A, "Force of Vigor", 77), "Dismiss") != nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// Clause 2: the counter loot (duel).
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("Baral loot: the responder's counter lands -> its follow-up node (decline / the trigger); the trigger draws and "
          "the discard is the responder's choice")
{
    Load();
    BSpace sp;
    sp.ys = { YCounter() };
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState x = Fresh();
    Put(x, kBaral, kProjBase + 7, 1);   // Y's Baral, as its projection in X's state
    ex::Node n = ex::RootNode();
    xc.Apply(x, nullptr, n, Act(0));
    xc.Forward(x, nullptr, n);
    CHECK(n.fin.countered);
    REQUIRE(n.pend.kind == ex::Pending::Kind::Follow);
    CHECK(ex::Decider(n) == 1);
    const std::vector<ex::Cand> cs = xc.Cands(x, nullptr, n);
    REQUIRE(cs.size() == 2);
    CHECK(cs[0].label == "decline");            // the "may": declining is offered (and is candidate 0)
    CHECK(cs[1].label.find("Baral") != std::string::npos);

    // Declined: nothing more happens.
    {
        GameState x2 = x;
        ex::Node d = n;
        xc.Apply(x2, nullptr, d, cs[0]);
        xc.Forward(x2, nullptr, d);
        CHECK(d.leaf);
        GameState y = Fresh();
        y.players[0].library.push_back(Real("Memory Lapse", 50));
        for (const ex::YOp& op : d.yops) { sp.ApplyOwner(y, op); }
        CHECK(y.players[0].library.size() == 1u);
    }

    // Taken: the trigger resolves after both pass; Y draws, then discards the card ITS chooser picks.
    xc.Apply(x, nullptr, n, cs[1]);
    xc.Forward(x, nullptr, n);
    CHECK(n.leaf);
    GameState y = Fresh();
    y.players[0].hand.push_back(Real("Island", 40));
    y.players[0].hand.push_back(Real("Counterspell", 41));
    y.players[0].library.push_back(Real("Memory Lapse", 50));
    std::vector<std::string> offered;
    const duelresp::OwnerChooser pick_lapse = [&offered](const GameState&, const duelresp::OwnerChoice& c)
    {
        int k = 0;
        for (int i = 0; i < c.n; ++i)
        {
            offered.push_back(c.describe(i));
            if (c.describe(i) == "discard Memory Lapse") { k = i; }
        }
        return k;
    };
    {
        const duelresp::OwnerChooserScope scope(&pick_lapse);
        for (const ex::YOp& op : n.yops) { sp.ApplyOwner(y, op); }
    }
    CHECK(offered.size() == 3u);                   // every distinct hand card after the draw
    CHECK(y.players[0].library.empty());           // drew it
    CHECK(InZone(y.players[0].hand, 40));
    CHECK(InZone(y.players[0].hand, 41));
    CHECK_FALSE(InZone(y.players[0].hand, 50));
    CHECK(InZone(y.players[0].graveyard, 50));     // the searched discard (a recursion target for Gearhulk)
}

TEST_CASE("Baral loot: no trigger when the tax is PAID, when Y controls no Baral, or when object 0 is not a spell")
{
    Load();
    // A tax counter (Spell Pierce / Miscalculation shape): X pays -> not countered -> no loot; X declines -> loot.
    {
        BSpace sp;
        sp.ys = { YCounter(2) };
        ex::Exchange xc(sp, ex::Limits::Cap2());
        GameState x = Fresh();
        Put(x, kBaral, kProjBase + 7, 1);
        ex::Node n = ex::RootNode();
        xc.Apply(x, nullptr, n, Act(0));
        xc.Forward(x, nullptr, n);
        const std::vector<ex::Cand> cs = xc.Cands(x, nullptr, n);   // X: [pass = do not pay, pay {2}]
        const int pay = IndexOfLabel(cs, "pay {2}");
        REQUIRE(pay > 0);
        GameState xp = x;
        ex::Node np = n;
        xc.Apply(xp, nullptr, np, cs[static_cast<std::size_t>(pay)]);
        xc.Forward(xp, nullptr, np);
        CHECK_FALSE(np.fin.countered);
        CHECK(np.leaf);
        CHECK(np.pend.kind == ex::Pending::Kind::None);
        xc.Apply(x, nullptr, n, cs[0]);   // not paid
        xc.Forward(x, nullptr, n);
        CHECK(n.fin.countered);
        CHECK(n.pend.kind == ex::Pending::Kind::Follow);
    }
    // No Baral: the counter lands, nothing follows.
    {
        BSpace sp;
        sp.ys = { YCounter() };
        ex::Exchange xc(sp, ex::Limits::Cap2());
        GameState x = Fresh();
        Put(x, kBaral, 9, 0);   // X's Baral: not the counter's controller
        ex::Node n = ex::RootNode();
        xc.Apply(x, nullptr, n, Act(0));
        xc.Forward(x, nullptr, n);
        CHECK(n.fin.countered);
        CHECK(n.leaf);
    }
    // Object 0 is an ability (an S1 trigger point: Sublime Epiphany's "counter target ... triggered ability").
    {
        BSpace sp;
        sp.ys = { YCounter() };
        sp.obj0_spell = false;
        ex::Exchange xc(sp, ex::Limits::Cap2());
        GameState x = Fresh();
        Put(x, kBaral, kProjBase + 7, 1);
        ex::Node n = ex::RootNode();
        xc.Apply(x, nullptr, n, Act(0));
        xc.Forward(x, nullptr, n);
        CHECK(n.fin.countered);
        CHECK(n.leaf);
    }
}

TEST_CASE("Baral loot: the ACTIVE side's counter of the responder's counter loots for X (its discard a resolution "
          "choice); the countered counter loots nothing")
{
    Load();
    BSpace sp;
    sp.ys = { YCounter() };
    Option xc_opt;
    xc_opt.label = "Counterspell -> Counterspell";
    xc_opt.counters_answered = true;
    sp.xs = { xc_opt };
    ex::Exchange xc(sp, ex::Limits::Cap2());
    GameState x = Fresh();
    Put(x, kBaral, 8, 0);                 // X's own Baral
    Put(x, kBaral, kProjBase + 7, 1);     // ...and Y's (whose counter is countered: no loot for Y)
    x.players[0].hand.push_back(Real("Island", 60));
    x.players[0].hand.push_back(Real("Counterspell", 61));
    x.players[0].library.push_back(Real("Fact or Fiction", 62));
    ex::Node n = ex::RootNode();
    xc.Apply(x, nullptr, n, Act(0));      // Y counters object 0
    std::vector<ex::Cand> cs = xc.Cands(x, nullptr, n);
    if (cs.size() == 1) { xc.Apply(x, nullptr, n, cs[0]); cs = xc.Cands(x, nullptr, n); }   // Y's own pass
    const int ans = IndexOfLabel(cs, "Counterspell -> Counterspell");
    REQUIRE(ans >= 0);
    xc.Apply(x, nullptr, n, cs[static_cast<std::size_t>(ans)]);
    xc.Forward(x, nullptr, n);
    REQUIRE(n.pend.kind == ex::Pending::Kind::Follow);
    CHECK(ex::Decider(n) == 0);           // X's trigger
    cs = xc.Cands(x, nullptr, n);
    REQUIRE(cs.size() == 2);
    xc.Apply(x, nullptr, n, cs[1]);
    xc.Forward(x, nullptr, n);
    REQUIRE(n.pend.kind == ex::Pending::Kind::Res);   // X's discard, after the draw (3 distinct cards)
    CHECK(ex::Decider(n) == 0);
    cs = xc.Cands(x, nullptr, n);
    REQUIRE(cs.size() == 3);
    const int fof = IndexOfLabel(cs, "discard Fact or Fiction");
    REQUIRE(fof >= 0);
    xc.Apply(x, nullptr, n, cs[static_cast<std::size_t>(fof)]);
    xc.Forward(x, nullptr, n);
    CHECK(n.leaf);                        // Y's countered counter is gone: no follow-up for Y
    CHECK_FALSE(n.fin.countered);         // object 0 was never countered
    CHECK(x.players[0].library.empty());
    CHECK(InZone(x.players[0].hand, 60));
    CHECK(InZone(x.players[0].hand, 61));
    CHECK(InZone(x.players[0].graveyard, 62));
}

TEST_CASE("Baral loot: with the responder's state tracked, its discard is a SEARCHED choice node (every distinct card)")
{
    Load();
    BSpace sp;
    sp.ys = { YCounter() };
    ex::Exchange xc(sp, ex::Limits::Uncapped());
    GameState x = Fresh();
    Put(x, kBaral, kProjBase + 7, 1);
    GameState y = Fresh();
    y.players[0].hand.push_back(Real("Island", 40));
    y.players[0].hand.push_back(Real("Counterspell", 41));
    y.players[0].library.push_back(Real("Memory Lapse", 50));
    ex::Node n = ex::RootNode();
    xc.Apply(x, &y, n, Act(0));
    xc.Forward(x, &y, n);
    REQUIRE(n.pend.kind == ex::Pending::Kind::Follow);
    std::vector<ex::Cand> cs = xc.Cands(x, &y, n);
    REQUIRE(cs.size() == 2);
    xc.Apply(x, &y, n, cs[1]);
    xc.Forward(x, &y, n);
    cs = xc.Cands(x, &y, n);
    // The discard node, flattened into Y's pass (Y holds priority as the trigger resolves): pass = discard candidate 0
    // (the provider's default), then the other two distinct cards -- three candidates, each its own search child.
    REQUIRE(cs.size() == 3u);
    CHECK(std::count_if(cs.begin(), cs.end(), [](const ex::Cand& c) { return c.label.rfind("discard ", 0) == 0; }) == 2);
    int lapse = IndexOfLabel(cs, "discard Memory Lapse");
    if (lapse < 0) { lapse = 0; }   // it is candidate 0 (behind "pass")
    xc.Apply(x, &y, n, cs[static_cast<std::size_t>(lapse)]);
    xc.Forward(x, &y, n);
    CHECK(n.leaf);
    CHECK(y.players[0].library.empty());
    CHECK(InZone(y.players[0].graveyard, 50));
    CHECK(InZone(y.players[0].hand, 40));
    CHECK(InZone(y.players[0].hand, 41));
}
