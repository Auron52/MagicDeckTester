// Spell Pierce (Delver Counterspell, 2026-12-28): "Counter target noncreature spell unless its controller pays {2}."
// Data only: Miscalculation's tax counter (counter_unless_pays 2 -> OpponentResponses CtrKind::Tax) plus Unwind's
// noncreature target filter (counter_target_spell_types ["Card","-Creature"], the shared CounterTargetTypeOk at both
// counter legality predicates). Goldfish-inert (its only goldfish target would be our own spell). Also pins the routing
// of the new list: Delver Counterspell holds Counterspells' signature cards (Torrential Gearhulk, Sublime Epiphany)
// but routes to its OWN provider (test_ctl_routing.cpp holds the full table).
// "Pass" is never listed by a menu: the driver always offers it.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <filesystem>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void SpLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& SpDef(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}

GameState SpFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card SpReal(const std::string& name, int number)
{
    Card c = SpDef(name).card;
    c.m_number = number;
    return c;
}

// A permanent of the responder (player 0 of `own`) and its projection in X's state (controller 1).
void SpOurs(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = SpReal(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

void SpPut(GameState& s, const std::string& name, int number, int ctrl = 0)
{
    Permanent p;
    p.card = SpReal(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    s.battlefield.push_back(p);
}

StackEntry SpSpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = SpReal(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> SpMenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell)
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

std::vector<Option> SpAnswersTo(const GameState& X, const std::string& name, int number, bool payer_can_pay)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &SpDef(name);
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

const Option* SpLabelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}  // namespace

TEST_CASE("Spell Pierce: the data -- a {U} goldfish-inert tax-2 counter of a noncreature spell")
{
    SpLoad();
    const CardDefinition& d = SpDef("Spell Pierce");
    CHECK(d.card.m_mana_cost.blue == 1);
    CHECK(d.card.m_mana_cost.generic == 0);
    CHECK(d.params.counter_unless_pays == 2);
    CHECK(d.params.goldfish_inert);
    CHECK(!d.params.counters_target_spell_to_graveyard);
    REQUIRE(d.params.counter_target_spell_types.size() == 2u);
    CHECK(CounterTargetTypeOk(d.params, SpDef("Opalescence").card));          // enchantment
    CHECK(CounterTargetTypeOk(d.params, SpDef("Lightning Bolt").card));       // instant
    CHECK(!CounterTargetTypeOk(d.params, SpDef("Llanowar Elves").card));      // creature
    // Never discounted: no generic part (Sapphire Medallion reduces generic only).
    GameState s;
    SpPut(s, "Sapphire Medallion", 100, 0);
    CHECK(EffectiveSpellCostFor(d, s, 0).blue == 1);
    CHECK(EffectiveSpellCostFor(d, s, 0).generic == 0);
}

TEST_CASE("Spell Pierce: the duel after-cast menu taxes a noncreature spell, never a creature spell")
{
    SpLoad();
    GameState own = SpFresh(), X = SpFresh();
    SpOurs(own, X, "Island", 20);
    own.players[0].hand.push_back(SpReal("Spell Pierce", 12));
    const StackEntry opal = SpSpellOf("Opalescence", 50);
    const Option* o = SpLabelled(SpMenuAt(X, own, Window::AfterCast, &opal), "Spell Pierce");
    REQUIRE(o != nullptr);
    CHECK(o->tax == 2);
    CHECK(o->counter == Option::Counter::Graveyard);
    // A creature spell is not a legal target (CR 115.1 / 601.2c).
    const StackEntry elf = SpSpellOf("Llanowar Elves", 51);
    CHECK(SpLabelled(SpMenuAt(X, own, Window::AfterCast, &elf), "Spell Pierce") == nullptr);
    // No untapped Island: not castable.
    GameState own0 = SpFresh(), X0 = SpFresh();
    own0.players[0].hand.push_back(SpReal("Spell Pierce", 12));
    CHECK(SpLabelled(SpMenuAt(X0, own0, Window::AfterCast, &opal), "Spell Pierce") == nullptr);
}

TEST_CASE("Spell Pierce: as the active side's answer -- noncreature only, and only when the responder cannot pay {2}")
{
    SpLoad();
    GameState A = SpFresh();
    SpPut(A, "Island", 2);
    A.players[0].hand.push_back(SpReal("Spell Pierce", 4));
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/false), "Spell Pierce") != nullptr);
    CHECK(SpLabelled(SpAnswersTo(A, "Force of Vigor", 77, /*payer_can_pay=*/true), "Spell Pierce") == nullptr);
    // A flash creature response is not a target.
    CHECK(SpLabelled(SpAnswersTo(A, "Vodalian Hexcatcher", 78, /*payer_can_pay=*/false), "Spell Pierce") == nullptr);
}

TEST_CASE("Delver Counterspell routes to its OWN provider, not Counterspells', though it holds Counterspells' "
          "signature cards")
{
    SpLoad();
    const std::filesystem::path p =
        ResolveHeuristicDefaultsPath("decks/Delver Counterspell/Delver Counterspell.cod");
    REQUIRE(std::filesystem::exists(p));
    const Decklist dl = DeckLoader::LoadFromFile(p);
    CHECK(dl.mainboard.size() == 60u);
    CHECK(std::string(DetectDecisionProvider(dl).Name()) == "DelverCounterspell");
    const std::filesystem::path cs = ResolveHeuristicDefaultsPath("decks/Counterspells/Counterspells.cod");
    REQUIRE(std::filesystem::exists(cs));
    CHECK(std::string(DetectDecisionProvider(DeckLoader::LoadFromFile(cs)).Name()) == "Counterspells");
}
