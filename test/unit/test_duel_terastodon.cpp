// TERASTODON'S OPPOSING TARGETS in a duel (2026-12-20). USER: "Removing crucial targets like that, Parallax
// Wave/Opalescence/Enchanted Evening or other key engine cards is extremely powerful." Before this, autonomous play could
// only ever destroy Terastodon's OWNER's permanents (DefaultEtbDestroyVictimClass). Covered here:
//   * the duel search fans (opposing target set, own count K) with |S| + K <= 3 -- every count 0..3, own-only,
//     opposing-only, mixed; the goldfish provider keeps the single projected cast (byte-identity's precondition);
//   * legality on CURRENT characteristics: under Opalescence the animated Parallax Wave is a creature and not a target,
//     a lone Opalescence is not animated and is a target;
//   * the resolution: the opponent's Elephant goes to the OPPONENT, ours to us; an indestructible target survives and
//     makes no Elephant; a land's Aura goes to the graveyard with it (CR 704.5m);
//   * the "worth more or less than an Elephant" prune's verdicts (MTG_DUEL_TERA_PRUNE's rule, called directly).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/EffectHandler.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& TDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card TCard(const std::string& name, int number)
{
    Card c = TDef(name).card;
    c.m_number = number;
    return c;
}
int TPut(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = TCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
const Decklist& TDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    TDef("Forest");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kStompy = "decks/Stompy Surprise/Stompy Surprise.cod";
const char* const kEE     = "decks/Enchanted Evening/Enchanted Evening.cod";
const DecisionProvider& StompyVsEE()
{
    const Decklist& st = TDeck(kStompy);
    const Decklist& ee = TDeck(kEE);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(st), ee, DetectDecisionProvider(ee));
}
const DecisionProvider& StompyGold() { return DetectDecisionProvider(TDeck(kStompy)); }
const DecisionProvider& StompyVsMerfolk()
{
    const Decklist& st = TDeck(kStompy);
    const Decklist& mer = TDeck("decks/Merfolk/Merfolk.cod");
    return duelprov::SelectDuelProvider(DetectDecisionProvider(st), mer, DetectDecisionProvider(mer));
}

// Our side: nine untapped Forests (Terastodon's {6}{G}{G} castable), Terastodon in hand. The opponent: Opalescence,
// Parallax Wave (animated by the Opalescence -> a creature, not a target), a Forest wearing Wild Growth, two
// identical untapped Plains (one class).
GameState Board()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(TCard("Forest", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(TCard("Plains", 100900 + k)); }
    for (int k = 0; k < 9; ++k) { TPut(s, "Forest", 101 + k); }
    TPut(s, "Opalescence", 100001, 1);
    TPut(s, "Parallax Wave", 100002, 1);
    TPut(s, "Forest", 100003, 1);
    const int wg = TPut(s, "Wild Growth", 100004, 1);
    s.battlefield[static_cast<std::size_t>(wg)].aura_attached_to = 100003;
    TPut(s, "Plains", 100005, 1);
    TPut(s, "Plains", 100006, 1);
    s.players[1].hand.push_back(TCard("Calming Verse", 100050));
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    RefreshTypeStatics(s);
    return s;
}
const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
int Elephants(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.is_token && p.controller_index == controller && CardHasSubtype(p.card, "Elephant")) { ++n; } }
    return n;
}
int OwnForests(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 0 && p.card.IsLand()) { ++n; } }
    return n;
}
// Every (pin, K) Terastodon cast variant in the single-cast plans.
std::set<std::pair<std::string, int>> TeraVariants(const std::vector<TurnSolver::Plan>& plans)
{
    std::set<std::pair<std::string, int>> out;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Terastodon")
            { out.insert({ a.tutor_target.str(), a.chosen_x }); }
        }
    }
    return out;
}
int Slot(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
// Put Terastodon onto our battlefield and fire its ETB with (pin, K).
void EnterTera(GameState& s, const std::string& pin, int k)
{
    s.players[0].hand.clear();
    TPut(s, "Terastodon", 50);
    FireOwnEtbTriggers(s, 0, static_cast<int>(s.battlefield.size()) - 1, pin, k);
}

std::set<std::string> PutVariants(const GameState& s, const std::string& spell)
{
    std::set<std::string> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == spell)
        { out.insert(a.tutor_target.str()); }
    }
    return out;
}
std::set<int> GhaltaMasks(const GameState& s)
{
    std::set<int> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Ghalta, Stampede Tyrant")
        { out.insert(a.chosen_x); }
    }
    return out;
}

void ResolvePutSpell(GameState& s, const std::string& spell, const std::string& choice)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = TCard(spell, 51);
    e.controller_index = 0;
    e.tutor_target = choice;
    REQUIRE(EffectHandler::Resolve(s, e, TDef(spell)));
}
struct UnpinnedCallProvider : GenericProvider
{
    bool SearchesOpposingEtbTargets() const override { return true; }
    void EtbDestroyOpposingPick(const GameState&, int, const CardDefinition&,
                                std::vector<int>& out) const override
    { out.push_back(100001); }
};
}  // namespace

TEST_CASE("Terastodon duel put: Natural Order searches opposing target and own count")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Natural Order", 51));
    s.players[0].library.push_back(TCard("Terastodon", 50));
    TPut(s, "Llanowar Elves", 60);
    const std::string chosen = TeraPutChoicePin("Terastodon", TeraOppPin({ 100001 }), 2);
    const auto variants = PutVariants(s, "Natural Order");
    CHECK(variants.count(chosen) == 1);
    CHECK(variants.count(TeraPutChoicePin("Terastodon", "TD", 3)) == 1);

    // The additional-cost sacrifice is made before this resolution entry.
    s.battlefield.erase(s.battlefield.begin() + Slot(s, 60));
    ResolvePutSpell(s, "Natural Order", chosen);
    CHECK(Find(s, 50) != nullptr);
    CHECK(Find(s, 100001) == nullptr);
    CHECK(Elephants(s, 1) == 1);
    CHECK(Elephants(s, 0) == 2);

}

TEST_CASE("Terastodon duel put: Turntimber searches the same target set")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Turntimber Symbiosis", 51));
    s.players[0].library = {};
    s.players[0].library.push_back(TCard("Terastodon", 50));
    const std::string chosen = TeraPutChoicePin("Terastodon", TeraOppPin({ 100001 }), 2);
    const auto variants = PutVariants(s, "Turntimber Symbiosis");
    CHECK(variants.count(chosen) == 1);
    ResolvePutSpell(s, "Turntimber Symbiosis", chosen);
    CHECK(Find(s, 50) != nullptr);
    CHECK(Find(s, 100001) == nullptr);
    CHECK(Elephants(s, 1) == 1);
    CHECK(Elephants(s, 0) == 2);
}

TEST_CASE("Terastodon duel put: Ghalta's simultaneous entrants consume one pin")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Ghalta, Stampede Tyrant", 51));
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    for (int i = 0; i < 5; ++i) { TPut(s, "Forest", 300 + i); }
    const std::string chosen = TeraPutChoicePin("", TeraOppPin({ 100001 }), 2);
    const auto variants = PutVariants(s, "Ghalta, Stampede Tyrant");
    CHECK(variants.count(chosen) == 1);

    s.players[0].hand.erase(s.players[0].hand.begin());  // casting Ghalta has moved it to the stack
    TPut(s, "Ghalta, Stampede Tyrant", 51);
    FireOwnEtbTriggers(s, 0, Slot(s, 51), chosen);
    CHECK(Find(s, 50) != nullptr);
    CHECK(Find(s, 100001) == nullptr);
    CHECK(Elephants(s, 1) == 1);
    CHECK(Elephants(s, 0) == 2);
}

TEST_CASE("Ghalta duel: hold-back masks are offered only against a sweeper and fold same-name cards")
{
    GameState s = Board();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Ghalta, Stampede Tyrant", 51));
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    s.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    s.players[0].hand.push_back(TCard("Llanowar Elves", 61));
    s.m_provider = &StompyVsEE();
    CHECK((GhaltaMasks(s) == std::set<int>{ 0, 1, 2, 3, 10 }));
    int held_tera_options = 0;
    bool searched_tera_when_deployed = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Ghalta, Stampede Tyrant")
        { continue; }
        if (a.chosen_x == 1) { ++held_tera_options; }
        if (a.chosen_x == 10 && a.tutor_target.str().find("@TD") != std::string::npos)
        { searched_tera_when_deployed = true; }
    }
    CHECK(held_tera_options == 1);               // held Terastodon has no target-set axis
    CHECK(searched_tera_when_deployed);           // holding one Elf still puts Terastodon
    s.m_provider = &StompyVsMerfolk();
    CHECK(GhaltaMasks(s) == std::set<int>{ 0 });
    s.m_provider = &StompyGold();
    CHECK(GhaltaMasks(s) == std::set<int>{ 0 });

    GameState search = Board();
    search.m_provider = &StompyVsEE();
    search.players[0].hand.clear();
    search.players[0].hand.push_back(TCard("Ghalta, Stampede Tyrant", 51));
    search.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    std::set<int> searched_masks;
    for (const TurnSolver::Plan& plan : TurnSolver::EnumerateMainPlans(search, true))
    {
        for (const Action& a : plan.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Ghalta, Stampede Tyrant")
            { searched_masks.insert(a.chosen_x); }
        }
    }
    CHECK(searched_masks.count(0) == 1);
    CHECK(searched_masks.count(1) == 1);   // the plan dedup retained the held-card line

    GameState held = Board();
    held.players[0].hand.clear();
    held.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    held.players[0].hand.push_back(TCard("Llanowar Elves", 61));
    held.players[0].hand.push_back(TCard("Hornet Queen", 62));
    TPut(held, "Ghalta, Stampede Tyrant", 51);
    FireOwnEtbTriggers(held, 0, Slot(held, 51), std::string(), 2);  // hold both Elves, put Queen
    CHECK(Find(held, 60) == nullptr);
    CHECK(Find(held, 61) == nullptr);
    CHECK(Find(held, 62) != nullptr);
    CHECK(held.players[0].hand.size() == 2);

    GameState one = Board();
    one.players[0].hand.clear();
    one.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    one.players[0].hand.push_back(TCard("Llanowar Elves", 61));
    one.players[0].hand.push_back(TCard("Hornet Queen", 62));
    TPut(one, "Ghalta, Stampede Tyrant", 51);
    FireOwnEtbTriggers(one, 0, Slot(one, 51), std::string(), 10);  // hold one Elf
    CHECK((Find(one, 60) == nullptr) != (Find(one, 61) == nullptr));
    CHECK(one.players[0].hand.size() == 1);

    GameState no_put = Board();
    no_put.players[0].hand.clear();
    no_put.players[0].hand.push_back(TCard("Terastodon", 50));
    no_put.players[0].hand.push_back(TCard("Hornet Queen", 62));
    no_put.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    no_put.players[0].hand.push_back(TCard("Elvish Mystic", 63));
    TPut(no_put, "Ghalta, Stampede Tyrant", 51);
    FireOwnEtbTriggers(no_put, 0, Slot(no_put, 51), std::string(), 8);  // more than 3 classes: hold all
    CHECK(no_put.players[0].hand.size() == 4);
    CHECK(Find(no_put, 50) == nullptr);
}

TEST_CASE("Ghalta duel put: Natural Order and Turntimber carry the subset through the trigger")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Natural Order", 51));
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    s.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    s.players[0].library.push_back(TCard("Ghalta, Stampede Tyrant", 52));
    TPut(s, "Llanowar Elves", 70);   // Natural Order's additional-cost sacrifice
    const std::string held = GhaltaPutChoicePin("Ghalta, Stampede Tyrant", 1, s, 0, -1);
    const std::string combined = GhaltaPutChoicePin(
        TeraPutChoicePin("Ghalta, Stampede Tyrant", TeraOppPin({ 100001 }), 2), 2, s, 0, -1);
    const auto variants = PutVariants(s, "Natural Order");
    CHECK(variants.count(held) == 1);
    CHECK(variants.count(combined) == 1);
    CHECK(TeraPutChoiceName(combined) == "Ghalta, Stampede Tyrant");

    GameState h = s;
    h.battlefield.erase(h.battlefield.begin() + Slot(h, 70));
    ResolvePutSpell(h, "Natural Order", held);
    CHECK(Find(h, 52) != nullptr);
    CHECK(Find(h, 50) == nullptr);    // Terastodon remains in hand
    CHECK(Find(h, 60) != nullptr);
    CHECK(Find(h, 100001) != nullptr);

    GameState d = s;
    d.battlefield.erase(d.battlefield.begin() + Slot(d, 70));
    ResolvePutSpell(d, "Natural Order", combined);
    CHECK(Find(d, 52) != nullptr);
    CHECK(Find(d, 50) != nullptr);
    CHECK(Find(d, 60) == nullptr);    // the Elf is held instead
    CHECK(Find(d, 100001) == nullptr);
    CHECK(Elephants(d, 1) == 1);

    GameState t = Board();
    t.m_provider = &StompyVsEE();
    t.players[0].hand.clear();
    t.players[0].hand.push_back(TCard("Turntimber Symbiosis", 51));
    t.players[0].hand.push_back(TCard("Terastodon", 50));
    t.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    t.players[0].library = Library{};
    t.players[0].library.push_back(TCard("Ghalta, Stampede Tyrant", 52));
    CHECK(PutVariants(t, "Turntimber Symbiosis").count(held) == 1);
    ResolvePutSpell(t, "Turntimber Symbiosis", held);
    CHECK(Find(t, 52) != nullptr);
    CHECK(Find(t, 50) == nullptr);
    CHECK(Find(t, 60) != nullptr);
}

TEST_CASE("Ghalta duel: a watcher draw cannot move a held mask to a new card")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Ghalta, Stampede Tyrant", 51));
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    s.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    s.players[0].library = Library{};
    s.players[0].library.push_back(TCard("Worldspine Wurm", 80));
    TPut(s, "Vaultborn Tyrant", 70);
    s.deck_has_creature_enter_watcher = true;

    std::string pin;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Ghalta, Stampede Tyrant"
            && a.chosen_x == 1 && a.tutor_target.str().find("@TD") == std::string::npos)
        { pin = a.tutor_target.str(); break; }
    }
    REQUIRE(pin.find("@GH1#50") != std::string::npos);

    s.players[0].hand.erase(s.players[0].hand.begin());
    TPut(s, "Ghalta, Stampede Tyrant", 51);
    FireEtbWatchers(s, 0, Slot(s, 51));
    REQUIRE(s.players[0].hand.size() == 3);   // Tyrant drew Worldspine before Ghalta's trigger
    FireOwnEtbTriggers(s, 0, Slot(s, 51), pin, 1);
    CHECK(Find(s, 50) == nullptr);             // the searched physical Terastodon is still held
    CHECK(Find(s, 80) != nullptr);              // the newly drawn higher-MV creature is deployed
    CHECK(Find(s, 100001) != nullptr);          // held Terastodon never fires its target trigger
}

TEST_CASE("Ghalta duel put: Call's reveal consumes the Ghalta subset and leaves a held Terastodon")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].hand.push_back(TCard("Terastodon", 50));
    s.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    s.players[0].library = Library{};
    s.players[0].library.push_back(TCard("Ghalta, Stampede Tyrant", 52));
    TPut(s, "Call of the Wild", 70);
    const std::string choice = GhaltaPutChoicePin("", 1, s, 0, -1);
    bool offered = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.tutor_target.str() == choice)
        { offered = true; break; }
    }
    CHECK(offered);
    {
        GhaltaPutChoiceScope ghalta(choice);
        REQUIRE(ApplyRevealTopDeploy(s, 0));
    }
    CHECK(Find(s, 52) != nullptr);
    CHECK(Find(s, 50) == nullptr);
    CHECK(Find(s, 60) != nullptr);
    CHECK(Find(s, 100001) != nullptr);

    GameState deployed = Board();
    deployed.m_provider = &StompyVsEE();
    deployed.players[0].hand.clear();
    deployed.players[0].hand.push_back(TCard("Terastodon", 50));
    deployed.players[0].hand.push_back(TCard("Llanowar Elves", 60));
    deployed.players[0].library = Library{};
    deployed.players[0].library.push_back(TCard("Ghalta, Stampede Tyrant", 52));
    TPut(deployed, "Call of the Wild", 70);
    const std::string deploy_tera = GhaltaPutChoicePin("", 2, deployed, 0, -1);
    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(deployed, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.tutor_target.str() == deploy_tera
            && a.chosen_x == 1) { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    CHECK(base.actions.front().tutor_target.str().find("@TD") == std::string::npos);
    const auto options = TurnSolver::SubdecisionAxesForTest(deployed, true, { base });
    REQUIRE(!options.empty());
    bool hit_opalescence = false;
    for (const TurnSolver::Plan& plan : options)
    {
        CHECK(plan.call_tera_choices.size() == 1);
        GameState after = deployed;
        TurnSolver::ApplyPlan(after, plan, true);
        CHECK(Find(after, 50) != nullptr);
        CHECK(Find(after, 60) == nullptr); // Ghalta held the Elf
        if (Find(after, 100001) == nullptr && Elephants(after, 1) == 1)
        { hit_opalescence = true; }
    }
    CHECK(hit_opalescence);
}

TEST_CASE("Terastodon duel put: Call chooses targets after each reveal and put")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].library.insert(s.players[0].library.begin(), TCard("Terastodon", 50));
    TPut(s, "Call of the Wild", 60);
    Action call;
    bool found = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind != Action::Kind::ActivateRevealTop || a.chosen_x != 1) { continue; }
        CHECK(a.tutor_target.str().find("@TD") == std::string::npos);
        call = a; found = true;
    }
    REQUIRE(found);
    TurnSolver::Plan base;
    base.actions.push_back(call);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    CHECK(options.size() <= StompyVsEE().EtbDestroyMenuLimit());
    bool offered = false;
    for (const TurnSolver::Plan& p : options)
    {
        CHECK(p.call_tera_choices.size() == 1);
        GameState copy = s;
        TurnSolver::ApplyPlan(copy, p, true);
        if (Find(copy, 50) != nullptr && Find(copy, 100001) == nullptr
            && Elephants(copy, 1) == 1 && Elephants(copy, 0) == 2)
        { offered = true; }
    }
    CHECK(offered);

    // A preceding noncreature reveal creates no target choice. The later
    // Terastodon is the first trigger ordinal, after its own put.
    GameState late = Board();
    late.m_provider = &StompyVsEE();
    late.players[0].hand.clear();
    late.players[0].library = {};
    late.players[0].library.push_back(TCard("Forest", 49));
    late.players[0].library.push_back(TCard("Terastodon", 50));
    TPut(late, "Call of the Wild", 60);
    bool k2_offered = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(late, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.chosen_x == 2)
        {
            CHECK(a.tutor_target.str().find("@TD") == std::string::npos);
            call = a; k2_offered = true;
        }
    }
    REQUIRE(k2_offered);
    base.actions = { call };
    const auto late_options = TurnSolver::SubdecisionAxesForTest(late, true, { base });
    bool late_offered = false;
    for (const TurnSolver::Plan& p : late_options)
    {
        CHECK(p.call_tera_choices.size() == 1);
        GameState copy = late;
        TurnSolver::ApplyPlan(copy, p, true);
        if (Find(copy, 50) != nullptr && Find(copy, 100001) == nullptr
            && Elephants(copy, 1) == 1) { late_offered = true; }
    }
    CHECK(late_offered);

    // Upkeep Call has no main-phase search. Its unpinned trigger still uses the
    // duel rule's clearly valuable targets in priority order.
    GameState upkeep = Board();
    upkeep.m_provider = &StompyVsEE();
    upkeep.players[0].hand.clear();
    upkeep.players[0].library = {};
    upkeep.players[0].library.push_back(TCard("Terastodon", 50));
    std::vector<int> fallback;
    StompyVsEE().EtbDestroyOpposingPick(upkeep, 0, TDef("Terastodon"), fallback);
    REQUIRE(fallback.size() == 2);
    CHECK(fallback[0] == 100001);  // lock piece before the enchanted land
    CHECK(fallback[1] == 100003);
    REQUIRE(ApplyRevealTopDeploy(upkeep, 0));
    CHECK(Find(upkeep, 50) != nullptr);
    CHECK(Find(upkeep, 100001) == nullptr);
    CHECK(Find(upkeep, 100003) == nullptr);
    CHECK(Elephants(upkeep, 1) == 2);
}

TEST_CASE("Terastodon duel put: Call targets after an enter watcher draws a costly follow-up")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].library = {};
    s.players[0].library.push_back(TCard("Terastodon", 50));
    Card followup;
    followup.m_name = "Worldspine Wurm";
    followup.RehashName();
    followup.m_number = 51; // dealt/drawn cards are name-only in production
    s.players[0].library.push_back(followup);
    s.players[1].life = 40; // the Elephant cannot create a next-attack lethal exception
    TPut(s, "Vaultborn Tyrant", 61);
    s.deck_has_creature_enter_watcher = true;
    TPut(s, "Call of the Wild", 70);
    const auto before = TurnSolver::CallTerastodonMenu(s, 0, TDef("Terastodon"));
    CHECK(std::find(before.begin(), before.end(), std::make_pair(std::string("TD"), 3)) != before.end());

    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.chosen_x == 1)
        { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    REQUIRE(!options.empty());
    for (const TurnSolver::Plan& plan : options)
    {
        REQUIRE(plan.call_tera_choices.size() == 1);
        GameState after = s;
        TurnSolver::ApplyPlan(after, plan, true);
        CHECK(Find(after, 50) != nullptr);
        CHECK(std::any_of(after.players[0].hand.begin(), after.players[0].hand.end(),
                          [](const Card& c) { return c.m_name == "Worldspine Wurm"; }));
        CHECK(OwnForests(after) == 9);
        CHECK(Elephants(after, 0) == 0);
    }
}

TEST_CASE("Terastodon duel put: an unpinned Call uses the provider's trigger pick")
{
    UnpinnedCallProvider provider;
    GameState s = Board();
    s.m_provider = &provider;
    s.players[0].hand.clear();
    s.players[0].library = {};
    s.players[0].library.push_back(TCard("Terastodon", 50));
    TPut(s, "Call of the Wild", 70);
    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.chosen_x == 1)
        { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    CHECK(base.call_tera_choices.empty());
    TurnSolver::ApplyPlan(s, base, true);
    CHECK(Find(s, 50) != nullptr);
    CHECK(Find(s, 100001) == nullptr);
    CHECK(Elephants(s, 1) == 1);
}

TEST_CASE("Terastodon duel put: a Call burst records both Terastodon trigger choices")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].hand.clear();
    s.players[0].library = {};
    s.players[0].library.push_back(TCard("Terastodon", 50));
    s.players[0].library.push_back(TCard("Terastodon", 51));
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                      [](const Permanent& q) { return q.controller_index == 1; }),
                        s.battlefield.end());
    for (int n = 0; n < 6; ++n) { TPut(s, "Plains", 120000 + n, 1); }
    TPut(s, "Call of the Wild", 60);
    RefreshTypeStatics(s);
    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.chosen_x == 2)
        { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    REQUIRE(!options.empty());
    for (const TurnSolver::Plan& p : options)
    {
        CHECK(p.call_tera_choices.size() == 2);
        GameState copy = s;
        TurnSolver::ApplyPlan(copy, p, true);
        CHECK(Find(copy, 50) != nullptr);
        CHECK(Find(copy, 51) != nullptr);
    }
}

TEST_CASE("Terastodon goldfish put: Call keeps the unpinned resolution path")
{
    GameState s = Board();
    s.m_provider = &StompyGold();
    s.players[0].hand.clear();
    s.players[0].library = {};
    s.players[0].library.push_back(TCard("Terastodon", 50));
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                      [](const Permanent& q) { return q.controller_index == 1; }),
                        s.battlefield.end());
    TPut(s, "Call of the Wild", 60);
    TurnSolver::Plan base;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateRevealTop && a.chosen_x == 1)
        { base.actions.push_back(a); break; }
    }
    REQUIRE(base.actions.size() == 1);
    const auto options = TurnSolver::SubdecisionAxesForTest(s, true, { base });
    REQUIRE(!options.empty());
    for (const TurnSolver::Plan& p : options)
    {
        CHECK(p.call_tera_choices.empty());
        GameState copy = s;
        TurnSolver::ApplyPlan(copy, p, true);
        CHECK(Find(copy, 50) != nullptr);
    }
}

TEST_CASE("Terastodon duel: legality reads current characteristics (Opalescence animates the Wave, not itself)")
{
    GameState s = Board();
    REQUIRE(Find(s, 100002) != nullptr);
    CHECK(Find(s, 100002)->card.IsCreature());                     // the Wave is a 4/4 under Opalescence
    CHECK_FALSE(TeraOppTargetLegal(s, 0, *Find(s, 100002)));
    CHECK(TeraOppTargetLegal(s, 0, *Find(s, 100001)));             // a lone Opalescence is not a creature
    CHECK(TeraOppTargetLegal(s, 0, *Find(s, 100004)));             // an Aura
    CHECK(TeraOppTargetLegal(s, 0, *Find(s, 100003)));             // a land
    CHECK_FALSE(TeraOppTargetLegal(s, 0, *Find(s, 101)));          // our own: the goldfish rule's side
    s.m_provider = &StompyVsEE();
    std::vector<std::vector<int>> classes;
    TeraOppTargetClasses(s, 0, classes);
    CHECK(classes.size() == 4);   // Opalescence, the Wild Growth Forest, Wild Growth, the two Plains as ONE class
    REQUIRE(!classes.empty());
    CHECK(s.battlefield[static_cast<std::size_t>(classes.front().front())].card.m_number == 100001);   // lock piece first
    bool plains2 = false;
    for (const auto& c : classes) { if (c.size() == 2) { plains2 = true; } }
    CHECK(plains2);
}

TEST_CASE("Terastodon duel: the search prunes weak target sets and keeps goldfish unchanged")
{
    GameState g = Board();
    g.m_provider = &StompyGold();
    const auto gv = TeraVariants(TurnSolver::EnumerateMainPlans(g, true));
    REQUIRE(!gv.empty());
    for (const auto& v : gv) { CHECK(v.first.empty()); CHECK(v.second == kEtbKxHeuristic); }

    GameState s = Board();
    s.m_provider = &StompyVsEE();
    const auto dv = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    CHECK(dv.size() <= 8);        // bounded across all 0..3-target combinations
    CHECK(dv.count({ "TD", 0 }) == 0);
    CHECK(dv.count({ "TD", 3 }) == 1);                                                  // expendable own mana
    CHECK(dv.count({ TeraOppPin({ 100001 }), 0 }) == 0);
    CHECK(dv.count({ TeraOppPin({ 100001 }), 2 }) == 1);                               // mixed
    CHECK(dv.count({ TeraOppPin({ 100001 }), 3 }) == 0);                               // never more than three
    CHECK(dv.count({ TeraOppPin({ 100001, 100003 }), 1 }) == 1);
    bool three_opp = false, wave = false, both_plains = false;
    for (const auto& v : dv)
    {
        std::vector<int> nums;
        REQUIRE(TeraOppPinTargets(v.first, nums));
        if (nums.size() == 3) { three_opp = true; }
        if (std::find(nums.begin(), nums.end(), 100002) != nums.end()) { wave = true; }
        if (std::count_if(nums.begin(), nums.end(), [](int n) { return n == 100005 || n == 100006; }) == 2)
        { both_plains = true; }
        CHECK(static_cast<int>(nums.size()) + v.second <= 3);
    }
    CHECK(three_opp);
    CHECK_FALSE(wave);         // the animated Wave is a creature
    CHECK_FALSE(both_plains);  // middling Plains no longer displace the enchanted land
}

TEST_CASE("Terastodon duel: land value orders targets and protects our productive lands")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    const int woodlot = TPut(s, "Hickory Woodlot", 100007, 1, true);
    const int coast = TPut(s, "Yavimaya Coast", 100008, 1);
    std::vector<int> reps = { coast, woodlot };
    REQUIRE(StompyVsEE().DuelOpponent() != nullptr);
    duelprov::TeraOpposingOrder(s, 0, *StompyVsEE().DuelOpponent(), reps);
    CHECK(reps.front() == woodlot);  // two mana outranks one mana within the nonbasic-land tier

    const int own_enchanted = TPut(s, "Forest", 110);
    const int growth = TPut(s, "Wild Growth", 111);
    s.battlefield[static_cast<std::size_t>(growth)].aura_attached_to = 110;
    CHECK(duelprov::TeraOwnVictimClass(s, 0, s.battlefield[static_cast<std::size_t>(own_enchanted)]) == 2);
    CHECK(duelprov::TeraOwnVictimClass(s, 0, *Find(s, 101)) == 0);
    const auto victims = TeraOwnVictims(s, 0, 3);
    CHECK(std::find(victims.begin(), victims.end(), 110) == victims.end());
}

TEST_CASE("Terastodon duel: a crowded board still offers a bounded search menu")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    const char* extras[] = { "Sol Ring", "Izzet Signet", "Ruby Medallion", "Lightning Greaves",
        "Bonesplitter", "Colossus Hammer", "Shadowspear", "Mind Stone", "Birthing Pod",
        "Staff of Domination", "Howling Mine", "Worn Powerstone" };
    int number = 200000;
    for (const char* name : extras) { TPut(s, name, number++, 1); }
    RefreshTypeStatics(s);
    const auto variants = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    CHECK(variants.size() <= 8);
    CHECK(variants.count({ TeraOppPin({ 100001, 100003 }), 1 }) == 1);
    CHECK(variants.count({ "TD", 3 }) == 1);
    bool three_opposing = false;
    for (const auto& v : variants)
    {
        std::vector<int> targets;
        REQUIRE(TeraOppPinTargets(v.first, targets));
        if (targets.size() == 3) { three_opposing = true; }
    }
    CHECK(three_opposing);
}

TEST_CASE("Terastodon duel: weak opposing lands leave a very small search menu")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                      [](const Permanent& q) { return q.controller_index == 1; }),
                        s.battlefield.end());
    for (int n = 0; n < 6; ++n) { TPut(s, "Plains", 120000 + n, 1); }
    RefreshTypeStatics(s);
    const auto weak = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    REQUIRE(weak.size() == 1);
    CHECK(weak.count({ "TD", 3 }) == 1);

    s.battlefield.erase(std::remove_if(s.battlefield.begin(), s.battlefield.end(),
                                      [](const Permanent& q) { return q.controller_index == 1; }),
                        s.battlefield.end());
    for (int n = 0; n < 2; ++n) { TPut(s, "Plains", 121000 + n, 1); }
    RefreshTypeStatics(s);
    const auto marginal = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    // set7 tera-1: an uncertain class gets one slot per opposing count it can fill (here 1 and 2 Plains), so the
    // menu is the own line plus one per count -- still tiny.
    CHECK(marginal.size() <= 3);
    CHECK(marginal.count({ "TD", 3 }) == 1);
}

TEST_CASE("Terastodon duel: a narrow desperate menu retains opposing target counts")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    s.players[0].life = 4;
    s.players[0].hand.push_back(TCard("Worldspine Wurm", 51));
    const auto variants = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    REQUIRE(!variants.empty());
    CHECK(variants.size() <= StompyVsEE().EtbDestroyMenuLimit());
    CHECK(variants.count({ "TD", 0 }) == 1);
    std::set<std::size_t> opposing_counts;
    for (const auto& [pin, k] : variants)
    {
        std::vector<int> targets;
        REQUIRE(TeraOppPinTargets(pin, targets));
        CHECK(static_cast<int>(targets.size()) + k <= 3);
        opposing_counts.insert(targets.size());
    }
    const std::set<std::size_t> expected = { 0, 1, 2, 3 };
    CHECK(opposing_counts == expected);
}

TEST_CASE("Terastodon duel resolution: Elephants go to each destroyed permanent's controller")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    const int forests = OwnForests(s);
    EnterTera(s, TeraOppPin({ 100001 }), 1);
    CHECK(Find(s, 100001) == nullptr);                 // Opalescence destroyed
    CHECK(OwnForests(s) == forests - 1);               // one of our Forests
    CHECK(Elephants(s, 1) == 1);                       // the opponent's Elephant
    CHECK(Elephants(s, 0) == 1);                       // ours
    REQUIRE(Find(s, 100002) != nullptr);
    CHECK_FALSE(Find(s, 100002)->card.IsCreature());   // the Wave is no longer animated

    // A land with an Aura: the Aura goes too (CR 704.5m), one Elephant for the land only.
    GameState a = Board();
    a.m_provider = &StompyVsEE();
    EnterTera(a, TeraOppPin({ 100003 }), 0);
    CHECK(Find(a, 100003) == nullptr);
    CHECK(Find(a, 100004) == nullptr);
    CHECK(Elephants(a, 1) == 1);
    CHECK(Elephants(a, 0) == 0);

    // Indestructible: targeted, survives, no Elephant.
    GameState i = Board();
    i.m_provider = &StompyVsEE();
    i.battlefield[static_cast<std::size_t>(Slot(i, 100001))].temp_indestructible = true;
    EnterTera(i, TeraOppPin({ 100001, 100005 }), 0);
    CHECK(Find(i, 100001) != nullptr);
    CHECK(Find(i, 100005) == nullptr);
    CHECK(Elephants(i, 1) == 1);

    // "TD" with K: own-only, the goldfish victim rule.
    GameState o = Board();
    o.m_provider = &StompyVsEE();
    EnterTera(o, "TD", 2);
    CHECK(OwnForests(o) == forests - 2);
    CHECK(Elephants(o, 0) == 2);
    CHECK(Elephants(o, 1) == 0);
}

TEST_CASE("Terastodon duel: Enchanted Evening and a lone Parallax Wave are targets when not animated")
{
    GameState s = Board();
    s.battlefield.erase(s.battlefield.begin() + Slot(s, 100001));   // no Opalescence
    TPut(s, "Enchanted Evening", 100007, 1);
    RefreshTypeStatics(s);
    s.m_provider = &StompyVsEE();
    REQUIRE(Find(s, 100002) != nullptr);
    CHECK(TeraOppTargetLegal(s, 0, *Find(s, 100002)));
    CHECK(TeraOppTargetLegal(s, 0, *Find(s, 100007)));
    EnterTera(s, TeraOppPin({ 100002, 100007 }), 0);
    CHECK(Find(s, 100002) == nullptr);
    CHECK(Find(s, 100007) == nullptr);
    CHECK(Elephants(s, 1) == 2);
}

TEST_CASE("Terastodon duel prune (MTG_DUEL_TERA_PRUNE's rule): lock pieces in, a land Aura out, own lands kept for follow-ups")
{
    GameState s = Board();
    s.m_provider = &StompyVsEE();
    const duelprov::OpponentProfile* opp = StompyVsEE().DuelOpponent();
    REQUIRE(opp != nullptr);
    CHECK(std::find(opp->lock_piece_names.begin(), opp->lock_piece_names.end(), "Opalescence")
          != opp->lock_piece_names.end());
    std::vector<std::vector<int>> classes;
    TeraOppTargetClasses(s, 0, classes);
    std::vector<int> reps;
    for (const auto& c : classes) { reps.push_back(c.front()); }
    std::vector<int> verdict;
    int kmin = -1, kmax = -1;
    REQUIRE(duelprov::TeraMenuPrune(s, 0, TDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    REQUIRE(verdict.size() == reps.size());
    for (std::size_t i = 0; i < reps.size(); ++i)
    {
        const int n = s.battlefield[static_cast<std::size_t>(reps[i])].card.m_number;
        if (n == 100001) { CHECK(verdict[i] == 1); }    // Opalescence: lock piece
        if (n == 100003) { CHECK(verdict[i] == 1); }    // the Wild Growth Forest, opponent still developing
        if (n == 100004) { CHECK(verdict[i] == -1); }   // Wild Growth itself: its host is the better target
    }
    // The opponent's hand is NOT an input (a duel side's state never holds it): an empty hand changes no verdict.
    {
        GameState e = s;
        e.players[1].hand.clear();
        std::vector<int> v2;
        int a = -1, b = -1;
        REQUIRE(duelprov::TeraMenuPrune(e, 0, TDef("Terastodon"), *opp, reps, v2, a, b));
        CHECK(v2 == verdict);
    }
    // Nine Forests and nothing else to cast: the follow-up need is the 4-mana floor, so three Forests are clearly
    // spare (collapsed in), and not desperate -> nothing beyond.
    CHECK(kmin == 3);
    CHECK(kmax == kmin);
    // A Craterhoof (MV 8) in hand: only one Forest is spare; the other two would cost the follow-up.
    s.players[0].hand.push_back(TCard("Craterhoof Behemoth", 51));
    REQUIRE(duelprov::TeraMenuPrune(s, 0, TDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    CHECK(kmin == 1);
    CHECK(kmax == 1);
    // Real dealt hand cards are name-only placeholders. Their own mana costs
    // are {0}, so the definition must still protect Craterhoof's eight mana.
    auto placeholder = [](const std::string& name, int number)
    {
        Card c;
        c.m_name = name;
        c.RehashName();
        c.m_number = number;
        return c;
    };
    s.players[0].hand = { placeholder("Terastodon", 50),
                          placeholder("Craterhoof Behemoth", 51),
                          placeholder("Forest", 52) };
    REQUIRE(duelprov::TeraMenuPrune(s, 0, TDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    CHECK(kmin == 1);
    CHECK(kmax == 1);
    const auto followup_menu = TeraVariants(TurnSolver::EnumerateMainPlans(s, true));
    CHECK(followup_menu.count({ "TD", 1 }) == 1);
    CHECK(followup_menu.count({ "TD", 3 }) == 0);
    // Desperate (life 4): the rest go to the searched margin.
    s.players[0].life = 4;
    REQUIRE(duelprov::TeraMenuPrune(s, 0, TDef("Terastodon"), *opp, reps, verdict, kmin, kmax));
    CHECK(kmax == 3);

    // Five mana elves still make Call of the Wild's mana yield look disposable (zero).
    // It is an engine permanent, so the own-target prune must protect it.
    GameState engine = Board();
    engine.m_provider = &StompyVsEE();
    engine.battlefield.erase(std::remove_if(engine.battlefield.begin(), engine.battlefield.end(),
        [](const Permanent& q) { return q.controller_index == 0 && q.card.IsLand(); }),
        engine.battlefield.end());
    for (int i = 0; i < 5; ++i) { TPut(engine, "Llanowar Elves", 300 + i); }
    TPut(engine, "Call of the Wild", 60);
    std::vector<std::vector<int>> engine_classes;
    TeraOppTargetClasses(engine, 0, engine_classes);
    std::vector<int> engine_reps;
    for (const auto& c : engine_classes) { engine_reps.push_back(c.front()); }
    REQUIRE(duelprov::TeraMenuPrune(engine, 0, TDef("Terastodon"), *opp, engine_reps, verdict, kmin, kmax));
    CHECK(kmin == 0);
    CHECK(kmax == 0);

    // A Forest needed for a later Craterhoof is usually protected, but its
    // Elephant can be the 3 power that makes next turn lethal. Search that margin.
    GameState lethal = Board();
    lethal.m_provider = &StompyVsEE();
    lethal.players[0].hand.push_back(TCard("Craterhoof Behemoth", 51));
    lethal.players[1].life = 12;
    lethal.battlefield.erase(std::remove_if(lethal.battlefield.begin(), lethal.battlefield.end(),
        [](const Permanent& q) { return q.controller_index == 0 && q.card.IsLand() && q.card.m_number > 105; }),
        lethal.battlefield.end());
    std::vector<std::vector<int>> lethal_classes;
    TeraOppTargetClasses(lethal, 0, lethal_classes);
    std::vector<int> lethal_reps;
    for (const auto& c : lethal_classes) { lethal_reps.push_back(c.front()); }
    REQUIRE(duelprov::TeraMenuPrune(lethal, 0, TDef("Terastodon"), *opp, lethal_reps, verdict, kmin, kmax));
    CHECK(kmin == 0);
    CHECK(kmax >= 1);

    // Spare Forests are normally taken as a group of three; preserve the one-Elephant
    // lethal line when one Elephant is already enough.
    GameState one = Board();
    one.m_provider = &StompyVsEE();
    one.players[1].life = 12;
    std::vector<std::vector<int>> one_classes;
    TeraOppTargetClasses(one, 0, one_classes);
    std::vector<int> one_reps;
    for (const auto& c : one_classes) { one_reps.push_back(c.front()); }
    REQUIRE(duelprov::TeraMenuPrune(one, 0, TDef("Terastodon"), *opp, one_reps, verdict, kmin, kmax));
    CHECK(kmin == 1);
    CHECK(kmax == 3);
    const auto one_variants = TeraVariants(TurnSolver::EnumerateMainPlans(one, true));
    CHECK(one_variants.count({ "TD", 1 }) == 1);
    CHECK(one_variants.size() <= 8);
}
