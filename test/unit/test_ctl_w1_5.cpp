// W1-5, the counter follow-ups after Counterspells I1 (docs/design/control-decks-integration-plan.md, 2026-12-24):
//   Muddle the Mixture  -- counter_target_spell_types (an instant-or-sorcery target filter on both counter predicates);
//   Foil                -- the DISCARD pitch (pitch_alt_cost_discard: one duel option per legal card set);
//   Academy Ruins       -- the graveyard -> library-top activation (PermAbilityMode::TapGyToTop, one plan variant per
//                          artifact name, pinned in both worlds);
//   W0c Witch's Cottage -- Mystic Sanctuary's counted check land + recur-to-top, type-generic (Swamps / Creature);
//   W0c Jwari Disruption -- a hand tax counter of 1 on a spell//land MDFC (its land face is NOT goldfish-inert).
// "Pass" is never listed by a menu: the driver always offers it (GenericWindow / SearchResponse).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProvider.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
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
    Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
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

const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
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

// ---- goldfish boards (the Elves-test shape: the rollout's ApplyPlan and the executor's committed plan) ----------------
GameState GBase()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.game_seed = 777;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop in these boards
    for (int i = 0; i < 6; ++i) { s.players[0].library.push_back(Real("Island", 900 + i)); }
    return s;
}
void GResolveAll(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}
void GBoth(const GameState& s, const TurnSolver::Plan& plan, GameState& roll, GameState& real)
{
    roll = s;
    TurnSolver::ApplyPlan(roll, plan, /*is_pre_combat=*/true);
    real = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    eng.TakeTurn(real, true, GResolveAll);
}
bool IsRuins(const Action& a)
{ return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapGyToTop; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The cards.json rows.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 cards: the cards.json params parse; Jwari Ruins is synthesized as a clean tapped blue land")
{
    const CardParams& mud = DefOf("Muddle the Mixture").params;
    CHECK(mud.counters_target_spell_to_graveyard);
    CHECK(mud.counter_target_spell_types == std::vector<std::string>{ "Instant", "Sorcery" });
    CHECK(mud.transmute_cost.has_value());
    const CardParams& foil = DefOf("Foil").params;
    CHECK(foil.pitch_alt_cost_discard);
    CHECK(foil.pitch_alt_cost_count == 2);
    CHECK(foil.pitch_alt_cost_subtype == "Island");
    CHECK(foil.pitch_alt_cost_subtype_count == 1);
    CHECK(foil.pitch_alt_cost_color.empty());
    CHECK(DefOf("Force of Will").params.pitch_alt_cost_discard == false);   // the exile pitch is unchanged
    const CardParams& ruins = DefOf("Academy Ruins").params;
    REQUIRE(ruins.gy_to_top_activation_cost.has_value());
    CHECK(ruins.gy_to_top_activation_cost->generic == 1);
    CHECK(ruins.gy_to_top_activation_cost->blue == 1);
    CHECK(ruins.gy_to_top_types == std::vector<std::string>{ "Artifact" });
    const CardParams& cot = DefOf("Witch's Cottage").params;
    CHECK(cot.checkland_min_count == 3);
    CHECK(cot.etb_untapped_recur_to_top_types == std::vector<std::string>{ "Creature" });
    CHECK(CardMatchesTypeName(DefOf("Witch's Cottage").card, "Swamp"));
    const CardDefinition& jw = DefOf("Jwari Disruption");
    CHECK(jw.params.counter_unless_pays == 1);
    CHECK(jw.params.goldfish_inert);
    CHECK(jw.params.mdfc_back_name == "Jwari Ruins");
    const CardDefinition& jr = DefOf("Jwari Ruins");
    CHECK(jr.card.IsLand());
    CHECK(!jr.card.IsInstant());
    CHECK(jr.params.enters_tapped);
    CHECK(jr.params.produces == std::vector<Color>{ Color::Blue });
    CHECK(!jr.params.goldfish_inert);
    CHECK(jr.params.counter_unless_pays == 0);
    CHECK(!CardMatchesTypeName(jr.card, "Island"));   // "Land" only: no Island subtype
}

// ---------------------------------------------------------------------------------------------------------------------
// Muddle the Mixture.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 Muddle the Mixture: only an instant or sorcery spell -- the shared filter and the goldfish rider")
{
    const CardParams& mud = DefOf("Muddle the Mixture").params;
    CHECK(CounterTargetTypeOk(mud, DefOf("Brainstorm").card));
    CHECK(CounterTargetTypeOk(mud, DefOf("Counterspell").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Sapphire Medallion").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Vodalian Hexcatcher").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Opalescence").card));
    // An empty list: every spell (every counter before W1-5).
    CHECK(CounterTargetTypeOk(DefOf("Counterspell").params, DefOf("Sapphire Medallion").card));
    GameState s;
    CHECK(!CounterRiderCanTarget(s, 0, DefOf("Muddle the Mixture"), DefOf("Sapphire Medallion")));
    CHECK(CounterRiderCanTarget(s, 0, DefOf("Counterspell"), DefOf("Sapphire Medallion")));
}

TEST_CASE("W1-5 Muddle the Mixture: the duel counter and answer menus respect the instant-or-sorcery target")
{
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Muddle the Mixture", 12));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    const StackEntry bolt = SpellOf("Lightning Bolt", 50);
    const StackEntry opal = SpellOf("Opalescence", 51);
    const StackEntry hex = SpellOf("Vodalian Hexcatcher", 52);
    const Option* o = Labelled(MenuAt(X, own, Window::AfterCast, &bolt), "Muddle the Mixture");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Muddle the Mixture") == nullptr);
    CHECK(Labelled(MenuAt(X, own, Window::AfterCast, &hex), "Muddle the Mixture") == nullptr);
    // The answer: against the responder's Counterspell (an instant) yes, its flashed Hexcatcher no.
    GameState A = Fresh();
    Put(A, "Island", 2);
    Put(A, "Island", 3);
    A.players[0].hand.push_back(Real("Muddle the Mixture", 4));
    const Option* a = Labelled(AnswersTo(A, "Counterspell", 77), "Muddle the Mixture");
    REQUIRE(a != nullptr);
    CHECK(a->counters_answered);
    CHECK(Labelled(AnswersTo(A, "Vodalian Hexcatcher", 77), "Muddle the Mixture") == nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// Foil.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 Foil: the discard pitch -- one option per legal card set (an Island card and another card)")
{
    GameState X = Fresh();
    const StackEntry opal = SpellOf("Opalescence", 50);
    // Tapped out, Island + Medallion: exactly one set.
    GameState own = Fresh();
    own.players[0].hand.push_back(Real("Foil", 12));
    own.players[0].hand.push_back(Real("Island", 13));
    own.players[0].hand.push_back(Real("Sapphire Medallion", 14));
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterCast)) != 0u);
    std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Foil") == 1);
    const Option* o = Labelled(m, "Foil (discard Island, Sapphire Medallion)");
    REQUIRE(o != nullptr);
    CHECK(o->counter == Option::Counter::Graveyard);
    CHECK(o->pitch_color.empty());   // not the driver's exile pitch: the set IS the option
    // No mana, no life: nothing changes in X's view. (Menu wraps every noncreature spell's pay_active with the prowess
    // hook, so the closure exists; applying it must leave X's view of us untouched.)
    {
        GameState xv = X;
        if (o->pay_active) { o->pay_active(xv); }
        CHECK(xv.players[1].life == X.players[1].life);
        CHECK(xv.battlefield.size() == X.battlefield.size());
        for (const Permanent& p : xv.battlefield) { CHECK(!p.tapped); }
    }
    GameState g = own;
    o->pay(g);
    CHECK(g.players[0].hand.empty());
    CHECK(InZone(g.players[0].graveyard, 12));
    CHECK(InZone(g.players[0].graveyard, 13));
    CHECK(InZone(g.players[0].graveyard, 14));
    CHECK(g.players[0].cards_cycled_or_discarded_this_turn == 2);
    // No Island card: an Azorius Chancery is not an Island, nor is a blue spell.
    GameState n = Fresh();
    n.players[0].hand.push_back(Real("Foil", 12));
    n.players[0].hand.push_back(Real("Azorius Chancery", 13));
    n.players[0].hand.push_back(Real("Counterspell", 14));
    CHECK(Labelled(MenuAt(X, n, Window::AfterCast, &opal), "Foil") == nullptr);
    // Only one other card: no pitch (Foil never discards itself).
    GameState one = Fresh();
    one.players[0].hand.push_back(Real("Foil", 12));
    one.players[0].hand.push_back(Real("Island", 13));
    CHECK(Labelled(MenuAt(X, one, Window::AfterCast, &opal), "Foil") == nullptr);
    // A second Foil is "another card"; a Hallowed Fountain is an Island card.
    GameState two = Fresh();
    two.players[0].hand.push_back(Real("Foil", 12));
    two.players[0].hand.push_back(Real("Hallowed Fountain", 13));
    two.players[0].hand.push_back(Real("Foil", 14));
    m = MenuAt(X, two, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Foil (discard") == 1);
    CHECK(Labelled(m, "Foil (discard Hallowed Fountain, Foil)") != nullptr);
    // Two Islands + Counterspell + Brainstorm: {Island, Island}, {Island, Counterspell}, {Island, Brainstorm} -- never
    // {Counterspell, Brainstorm} (no Island card), and the two Islands are one name (the identity fold).
    GameState w = Fresh();
    w.players[0].hand.push_back(Real("Foil", 12));
    w.players[0].hand.push_back(Real("Island", 13));
    w.players[0].hand.push_back(Real("Counterspell", 14));
    w.players[0].hand.push_back(Real("Island", 15));
    w.players[0].hand.push_back(Real("Brainstorm", 16));
    m = MenuAt(X, w, Window::AfterCast, &opal);
    CHECK(CountLabelled(m, "Foil (discard") == 3);
    CHECK(Labelled(m, "Foil (discard Island, Island)") != nullptr);
    CHECK(Labelled(m, "Foil (discard Island, Counterspell)") != nullptr);
    CHECK(Labelled(m, "Foil (discard Island, Brainstorm)") != nullptr);
    CHECK(Labelled(m, "Foil (discard Counterspell") == nullptr);
    // Four Islands on the battlefield: the hard cast too, beside the pitch.
    GameState own4 = own, X4 = Fresh();
    for (int i = 0; i < 4; ++i) { Ours(own4, X4, "Island", 20 + i); }
    m = MenuAt(X4, own4, Window::AfterCast, &opal);
    CHECK(Labelled(m, "Foil -> ") != nullptr);
    CHECK(Labelled(m, "Foil (discard") != nullptr);
    // Can't be countered: neither.
    const StackEntry hull = SpellOf("Hullbreaker Horror", 51);
    CHECK(Labelled(MenuAt(X4, own4, Window::AfterCast, &hull), "Foil") == nullptr);
}

TEST_CASE("W1-5 Foil: as our own turn's answer, one option per legal set; the cards discarded in our state")
{
    GameState A = Fresh();
    A.players[0].hand.push_back(Real("Foil", 3));
    A.players[0].hand.push_back(Real("Island", 4));
    A.players[0].hand.push_back(Real("Brainstorm", 5));
    A.players[0].hand.push_back(Real("Sapphire Medallion", 6));
    const std::vector<Option> a = AnswersTo(A, "Counterspell", 77);
    CHECK(CountLabelled(a, "Foil (discard") == 2);   // Island + Brainstorm, Island + Medallion
    const Option* o = Labelled(a, "Foil (discard Island, Brainstorm)");
    REQUIRE(o != nullptr);
    CHECK(o->counters_answered);
    GameState a2 = A;
    REQUIRE(o->pay_active);
    o->pay_active(a2);
    CHECK(a2.players[0].life == 20);
    CHECK(InZone(a2.players[0].graveyard, 3));
    CHECK(InZone(a2.players[0].graveyard, 4));
    CHECK(InZone(a2.players[0].graveyard, 5));
    CHECK(InZone(a2.players[0].hand, 6));
    CHECK(a2.players[0].cards_cycled_or_discarded_this_turn == 2);
}

// ---------------------------------------------------------------------------------------------------------------------
// W0c Jwari Disruption.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 Jwari Disruption: a hand tax counter of 1 ({1}); as the answer only when the responder cannot pay")
{
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);   // {1}{U}
    own.players[0].hand.push_back(Real("Jwari Disruption", 12));
    const StackEntry opal = SpellOf("Opalescence", 50);
    const Option* o = Labelled(MenuAt(X, own, Window::AfterCast, &opal), "Jwari Disruption");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 1);
    CHECK(o->counter == Option::Counter::Graveyard);
    // One Island: not castable ({1}{U}).
    GameState own1 = Fresh(), X1 = Fresh();
    Ours(own1, X1, "Island", 20);
    own1.players[0].hand.push_back(Real("Jwari Disruption", 12));
    CHECK(Labelled(MenuAt(X1, own1, Window::AfterCast, &opal), "Jwari Disruption") == nullptr);
    GameState A = Fresh();
    Put(A, "Island", 2);
    Put(A, "Island", 3);
    A.players[0].hand.push_back(Real("Jwari Disruption", 4));
    CHECK(Labelled(AnswersTo(A, "Counterspell", 77, /*payer_can_pay=*/true), "Jwari Disruption") == nullptr);
    CHECK(Labelled(AnswersTo(A, "Counterspell", 77, /*payer_can_pay=*/false), "Jwari Disruption") != nullptr);
}

// ---------------------------------------------------------------------------------------------------------------------
// W0c Witch's Cottage.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 Witch's Cottage: a counted check land (three other Swamps)")
{
    const CardDefinition& wc = DefOf("Witch's Cottage");
    GameState s;
    Put(s, "Swamp", 1);
    Put(s, "Swamp", 2);
    CHECK(LandWouldEnterTapped(s, wc, true, 0));
    Put(s, "Island", 3);                             // not a Swamp
    CHECK(LandWouldEnterTapped(s, wc, true, 0));
    Put(s, "Swamp", 4, 1);                           // the opponent's Swamp does not count
    CHECK(LandWouldEnterTapped(s, wc, true, 0));
    Put(s, "Watery Grave", 5);                       // an Island Swamp counts
    CHECK(!LandWouldEnterTapped(s, wc, true, 0));
    GameState c;
    Put(c, "Swamp", 1);
    Put(c, "Swamp", 2);
    Put(c, "Witch's Cottage", 3);                    // another Cottage is a Swamp
    CHECK(!LandWouldEnterTapped(c, wc, true, 0));
}

TEST_CASE("W1-5 Witch's Cottage: the untapped-entry trigger reads Creature -- pins, decline, tapped entry, the fan")
{
    const CardDefinition& wc = DefOf("Witch's Cottage");
    GameState s;
    for (int i = 0; i < 3; ++i) { Put(s, "Swamp", 1 + i); }
    s.players[0].graveyard.push_back(Real("Llanowar Elves", 10));
    s.players[0].graveyard.push_back(Real("Counterspell", 11));          // not a creature
    s.players[0].graveyard.push_back(Real("Vodalian Hexcatcher", 12));
    s.players[0].library.push_back(Real("Swamp", 40));
    const std::vector<std::string> names = RecurToTopNames(s, 0, wc);
    REQUIRE(names.size() == 2u);
    CHECK(names[0] == "Llanowar Elves");
    CHECK(names[1] == "Vodalian Hexcatcher");
    CHECK(RecurToTopPinsFor(s, 0, wc) == std::vector<int>{ 1, 2, 0 });
    CHECK(LandHasEntryPinChoice(wc));
    CHECK(!LandEntryPinAffectsMana(wc));
    GameState a = s;
    ResolveRecurToTopTrigger(a, 0, wc, /*entered_tapped=*/false, 2);
    CHECK(a.players[0].library[0].m_number == 12);
    CHECK(!InZone(a.players[0].graveyard, 12));
    CHECK(a.top_stacked_card_number == 12);
    GameState d = s;
    ResolveRecurToTopTrigger(d, 0, wc, false, 0);                        // decline
    CHECK(d.players[0].graveyard.size() == 3u);
    GameState t = s;
    ResolveRecurToTopTrigger(t, 0, wc, /*entered_tapped=*/true, 1);      // a tapped entry: no trigger
    CHECK(t.players[0].graveyard.size() == 3u);
    // Mystic Sanctuary's reading is unchanged by the shared walk: instants and sorceries, never the creatures.
    const std::vector<std::string> ms = RecurToTopNames(s, 0, DefOf("Mystic Sanctuary"));
    REQUIRE(ms.size() == 1u);
    CHECK(ms[0] == "Counterspell");
}

// ---------------------------------------------------------------------------------------------------------------------
// Academy Ruins.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 Academy Ruins: the resolver -- the pinned artifact goes on top; a gone pin is not live")
{
    GameState s = GBase();
    Put(s, "Academy Ruins", 1);
    Put(s, "Island", 2);
    Put(s, "Island", 3);
    s.players[0].graveyard.push_back(Real("Sapphire Medallion", 10));
    s.players[0].graveyard.push_back(Real("Sol Ring", 11));
    s.players[0].graveyard.push_back(Real("Opalescence", 12));            // an enchantment: not a target
    s.players[0].graveyard.push_back(Real("Sapphire Medallion", 13));
    const std::vector<std::string> names = GraveyardTypeNames(s, 0, DefOf("Academy Ruins").params.gy_to_top_types);
    CHECK(names == std::vector<std::string>{ "Sapphire Medallion", "Sol Ring" });
    {
        const std::string want = "Sol Ring";
        const SacNamedPinScope pin(0, &want);
        REQUIRE(PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapGyToTop, nullptr));
        GameState g = s;
        ApplyPermAbility(g, 0, 1, PermAbilityMode::TapGyToTop);
        CHECK(g.players[0].library[0].m_number == 11);
        CHECK(!InZone(g.players[0].graveyard, 11));
        CHECK(g.top_stacked_card_number == 11);
    }
    {
        const std::string want = "Sapphire Medallion";   // the most recent copy
        const SacNamedPinScope pin(0, &want);
        GameState g = s;
        ApplyPermAbility(g, 0, 1, PermAbilityMode::TapGyToTop);
        CHECK(g.players[0].library[0].m_number == 13);
        CHECK(InZone(g.players[0].graveyard, 10));
    }
    {
        const std::string want = "Opalescence";          // not an artifact: no such target
        const SacNamedPinScope pin(0, &want);
        CHECK(!PermAbilitySourceLive(s, 0, 1, PermAbilityMode::TapGyToTop, nullptr));
        GameState g = s;
        ApplyPermAbility(g, 0, 1, PermAbilityMode::TapGyToTop);       // a stale plan: a clean no-op
        CHECK(g.players[0].graveyard.size() == 4u);
    }
    GameState e = s;
    e.players[0].graveyard.clear();
    e.players[0].graveyard.push_back(Real("Opalescence", 12));
    CHECK(!PermAbilitySourceLive(e, 0, 1, PermAbilityMode::TapGyToTop, nullptr));
}

TEST_CASE("W1-5 Academy Ruins: one plan variant per artifact name, the pin carried into BOTH worlds")
{
    GameState s = GBase();
    Put(s, "Academy Ruins", 1);
    Put(s, "Island", 2);
    Put(s, "Island", 3);
    s.players[0].graveyard.push_back(Real("Sapphire Medallion", 10));
    s.players[0].graveyard.push_back(Real("Sol Ring", 11));
    s.players[0].graveyard.push_back(Real("Opalescence", 12));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::set<std::string> targets;
    const TurnSolver::Plan* ring = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (!IsRuins(a)) { continue; }
            targets.insert(a.tutor_target.str());
            if (p.actions.size() == 1 && a.tutor_target.str() == "Sol Ring") { ring = &p; }
        }
    }
    CHECK(targets == std::set<std::string>{ "Sapphire Medallion", "Sol Ring" });
    REQUIRE(ring != nullptr);
    GameState roll, real;
    GBoth(s, *ring, roll, real);
    for (const GameState* g : { &roll, &real })
    {
        REQUIRE(!g->players[0].library.empty());
        CHECK(g->players[0].library[0].m_number == 11);   // Sol Ring on top, in both worlds
        CHECK(!InZone(g->players[0].graveyard, 11));
        CHECK(Find(*g, 1)->tapped);                       // the {T}
        CHECK(Find(*g, 2)->tapped);                       // the {1}{U}: both Islands
        CHECK(Find(*g, 3)->tapped);
    }
    // One Island: the Ruins cannot pay its own {1} (its {T} is the cost) -- no activation.
    GameState t = GBase();
    Put(t, "Academy Ruins", 1);
    Put(t, "Island", 2);
    t.players[0].graveyard = s.players[0].graveyard;
    bool any = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(t, true))
    { for (const Action& a : p.actions) { any = any || IsRuins(a); } }
    CHECK(!any);
    // No artifact in the graveyard: no activation.
    GameState u = s;
    u.players[0].graveyard.clear();
    u.players[0].graveyard.push_back(Real("Opalescence", 12));
    any = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(u, true))
    { for (const Action& a : p.actions) { any = any || IsRuins(a); } }
    CHECK(!any);
}

// ---------------------------------------------------------------------------------------------------------------------
// E25: the active side's answer reads the answered spell's X.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-5 E25: the answer menu reads the answered spell's own X (Spell Snare vs an {X}{U} spell at X = 1)")
{
    GameState A = Fresh();
    Put(A, "Island", 2);
    A.players[0].hand.push_back(Real("Spell Snare", 3));
    auto answers = [&A](int x)
    {
        static Option f;   // CounterCtx keeps a pointer
        f = Option{};
        f.label = "Icy Blast";
        f.spell_def = &DefOf("Icy Blast");   // {X}{U}: mana value 1 + X on the stack
        f.spell_number = 77;
        f.spell_x = x;
        duelresp::CounterCtx cc;
        cc.window = Window::EndStep;
        cc.active = &A;
        cc.answering = &f;
        cc.payer_can_pay = [](int) { return false; };
        std::vector<Option> a;
        opresp::Answers(cc, a);
        return a;
    };
    CHECK(Labelled(answers(0), "Spell Snare") == nullptr);   // mana value 1
    CHECK(Labelled(answers(1), "Spell Snare") != nullptr);   // mana value 2 (it read 1 before E25)
    CHECK(Labelled(answers(2), "Spell Snare") == nullptr);   // mana value 3
}
