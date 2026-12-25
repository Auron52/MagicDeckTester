// WP18a (docs/design/duel-audit-round2.md): duel-class soundness / completeness restorations, widen-only.
//   R2-40 / R2-51  the opposing fixed-burn target axis for Burn, 1 Drop Burn, Modern RW Burn, Dragons, Giants; Shard
//                  Volley's hold never holds a Volley used as removal (exception (d), by construction).
//   R2-46          Anti-Lifegain's free Reverent Silence is offered as REMOVAL with no Tainted Remedy.
//   R2-49          DuelBase: the opposing ETB-removal target is searched (OT<n> pins) and the unpinned pick takes the
//                  removal-value order; Bilbo's Slime exclusion lifted while the Slime has an opposing target.
//   R2-65          DuelBase keeps the EOT dominance prune off.
// Every goldfish provider keeps today's answer (the goldfish arm of each test).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <deque>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& W18Def(const std::string& name)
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

Card W18Card(const std::string& name, int number)
{
    Card c = W18Def(name).card;
    c.m_number = number;
    return c;
}

int W18Put(GameState& s, const std::string& name, int number, int controller = 0, bool tapped = false)
{
    Permanent p;
    p.card = W18Card(name, number);
    p.controller_index = p.owner_index = controller;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// A vanilla opposing creature body (an Opalescence-animated enchantment stands in fine: P/T only).
int W18Body(GameState& s, int pw, int number, int controller = 1)
{
    Card c;
    c.m_name = "Body " + std::to_string(number);
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = pw;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState W18Board(Phase ph = Phase::PreCombatMain)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = ph;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(W18Card("Mountain", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(W18Card("Plains", 100900 + k)); }
    return s;
}

const Decklist& W18Deck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;   // deque: emplace_back never moves a returned entry
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    W18Def("Mountain");   // cards loaded
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}

const char* const kEEPath = "decks/Enchanted Evening/Enchanted Evening.cod";

// The duel class `deck` plays with against Enchanted Evening, and its goldfish provider.
const DecisionProvider& Duel(const std::string& deck)
{
    const Decklist& d  = W18Deck(deck);
    const Decklist& ee = W18Deck(kEEPath);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(d), ee, DetectDecisionProvider(ee));
}
const DecisionProvider& Gold(const std::string& deck) { return DetectDecisionProvider(W18Deck(deck)); }

std::vector<std::string> PinsOf(const std::vector<TurnSolver::Plan>& plans, const std::string& name)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.insert(a.tutor_target.str()); } }
    }
    return std::vector<std::string>(out.begin(), out.end());
}

std::optional<TurnSolver::Plan> SinglePlan(const std::vector<TurnSolver::Plan>& plans, const std::string& name,
                                           const std::string& pin, int alt = -1)
{
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() != 1) { continue; }
        const Action& a = p.actions.front();
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != name || a.tutor_target.str() != pin) { continue; }
        if (alt >= 0 && a.alt_cost != (alt == 1)) { continue; }
        return p;
    }
    return std::nullopt;
}

std::string PlanDump(const std::vector<TurnSolver::Plan>& plans)
{
    std::string out;
    int n = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (++n > 40) { out += " ..."; break; }
        out += "\n  [";
        for (const Action& a : p.actions)
        {
            out += a.card_name.str() + "{k" + std::to_string(static_cast<int>(a.kind)) + (a.alt_cost ? ",alt" : "")
                 + (a.tutor_target.str().empty() ? "" : "," + a.tutor_target.str()) + "} ";
        }
        out += "]";
    }
    return out;
}

const Permanent* Find(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
}  // namespace

TEST_CASE("WP18a R2-65: every duel class keeps the EOT dominance prune off; goldfish providers keep it")
{
    for (const char* deck : { "decks/Burn/Burn.txt", "decks/Anti-Lifegain/Anti-Lifegain.cod",
                              "decks/Prevent Damage/Prevent Damage.cod", "decks/Giants/Giants.cod" })
    {
        CAPTURE(deck);
        CHECK(Gold(deck).DominancePruneSound());
        CHECK_FALSE(Duel(deck).DominancePruneSound());
        CHECK_FALSE(Gold(deck).SearchesOpposingEtbTargets());
        CHECK(Duel(deck).SearchesOpposingEtbTargets());
    }
}

TEST_CASE("WP18a R2-40: the five burn duel classes open the OPPOSING fixed-burn axis; goldfish stays face-only")
{
    for (const char* deck : { "decks/Burn/Burn.txt", "decks/1 Drop Burn/1 Drop Burn.cod",
                              "decks/Modern RW Burn/Modern RW Burn.cod", "decks/Dragons/Dragons.cod",
                              "decks/Giants/Giants.cod" })
    {
        CAPTURE(deck);
        CHECK_FALSE(Gold(deck).SearchesFixedBurnTargets());
        CHECK(Duel(deck).SearchesFixedBurnTargets());
        CHECK(Duel(deck).PrunesOwnFixedBurnTargets());
    }
    // Not on the burn list: unchanged.
    CHECK_FALSE(Duel("decks/Anti-Lifegain/Anti-Lifegain.cod").SearchesFixedBurnTargets());

    GameState s = W18Board();
    for (int k = 0; k < 2; ++k) { W18Put(s, "Mountain", 101 + k); }
    W18Put(s, "Monastery Swiftspear", 201);
    W18Body(s, 3, 600001);
    s.players[0].hand.push_back(W18Card("Lightning Bolt", 30));
    const std::string bolt_creature = WithFixedBurnPin("", FixedBurnPin{ 600001, -2, -1 });
    const std::string bolt_face     = WithFixedBurnPin("", FixedBurnPin{ 0, -2, -1 });

    s.m_provider = &Gold("decks/Burn/Burn.txt");
    {
        const std::vector<std::string> pins = PinsOf(TurnSolver::EnumerateMainPlans(s, true), "Lightning Bolt");
        CHECK(std::find(pins.begin(), pins.end(), bolt_creature) == pins.end());   // goldfish: face only
    }
    s.m_provider = &Duel("decks/Burn/Burn.txt");
    const std::vector<FixedBurnPin> cands = FixedBurnCandidates(s, 0, W18Def("Lightning Bolt"), true);
    bool opp_face = false, opp_body = false, own = false;
    for (const FixedBurnPin& p : cands)
    {
        if (p.first == 0) { opp_face = true; }
        if (p.first == 600001) { opp_body = true; }
        if (p.first == -1 || p.first == 201) { own = true; }
    }
    CHECK(opp_face);
    CHECK(opp_body);
    CHECK_FALSE(own);   // the own half stays pruned: only the opposing axis opens
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::vector<std::string> pins = PinsOf(plans, "Lightning Bolt");
    INFO("plans:" << PlanDump(plans));
    CHECK(std::find(pins.begin(), pins.end(), bolt_creature) != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), bolt_face) != pins.end());
    const std::optional<TurnSolver::Plan> kill = SinglePlan(plans, "Lightning Bolt", bolt_creature);
    REQUIRE(kill.has_value());
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *kill, true);
    CHECK(Find(roll, 600001) == nullptr);
    CHECK(roll.players[1].life == gamesetup::StartingLife());
}

TEST_CASE("WP18a R2-51: Shard Volley's hold drops a face Volley but never one aimed at a creature (exception d)")
{
    GameState s = W18Board();
    for (int k = 0; k < 3; ++k) { W18Put(s, "Mountain", 101 + k); }
    W18Body(s, 3, 600001);
    s.players[0].hand.push_back(W18Card("Shard Volley", 31));
    s.m_provider = &Duel("decks/Burn/Burn.txt");
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    std::optional<Action> at_body, at_face;
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Shard Volley") { continue; }
            FixedBurnPin pin;
            if (!DecodeFixedBurnPin(a.tutor_target.str(), pin)) { continue; }
            if (pin.first == 600001) { at_body = a; }
            if (pin.first == 0) { at_face = a; }
        }
    }
    REQUIRE(at_body.has_value());
    CHECK(at_body->direct_damage == 0);
    const DecisionProvider& prov = ResolveProvider(s);
    const std::vector<Action> body_only{ *at_body };
    CHECK_FALSE(prov.HoldsSacLandBurn(s, body_only, { 0 }, nullptr));   // removal: never held
    Action face = *at_body;
    face.tutor_target = WithFixedBurnPin("", FixedBurnPin{ 0, -2, -1 });
    face.direct_damage = 3;
    const std::vector<Action> face_only{ face };
    CHECK(prov.HoldsSacLandBurn(s, face_only, { 0 }, nullptr));         // face, no exception: held as before
    (void)at_face;
}

TEST_CASE("WP18a R2-46: Anti-Lifegain's duel class casts Reverent Silence as removal with no Tainted Remedy")
{
    const std::string al = "decks/Anti-Lifegain/Anti-Lifegain.cod";
    GameState s = W18Board(Phase::PostCombatMain);
    for (int k = 0; k < 4; ++k) { W18Put(s, "Forest", 101 + k); }
    W18Put(s, "Opalescence", 100001, 1);
    W18Put(s, "Parallax Wave", 100002, 1);
    s.players[0].hand.push_back(W18Card("Reverent Silence", 40));

    // Goldfish: no Remedy -> neither mode is offered (today's rule).
    s.m_provider = &Gold(al);
    CHECK(PinsOf(TurnSolver::EnumerateMainPlans(s, false), "Reverent Silence").empty());
    CHECK_FALSE(Gold(al).OffersUnbackedAltWipe(s, 0, W18Def("Reverent Silence")));

    s.m_provider = &Duel(al);
    CHECK(Duel(al).OffersUnbackedAltWipe(s, 0, W18Def("Reverent Silence")));
    CHECK(Duel(al).ShouldEmitRiskyAltPayload(s, 0, W18Def("Reverent Silence"), /*at_cast_time=*/true));
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, false);
    const std::optional<TurnSolver::Plan> free_cast = SinglePlan(plans, "Reverent Silence", "", 1);
    const std::optional<TurnSolver::Plan> hard_cast = SinglePlan(plans, "Reverent Silence", "", 0);
    INFO("plans:" << PlanDump(plans));
    REQUIRE(free_cast.has_value());
    CHECK(hard_cast.has_value());
    CHECK(free_cast->actions.front().direct_damage == 0);   // the payload is the opponent's +6, not damage
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *free_cast, true);
    CHECK(Find(roll, 100001) == nullptr);
    CHECK(Find(roll, 100002) == nullptr);
    CHECK(roll.players[1].life == gamesetup::StartingLife() + 6);
    int untapped = 0;
    for (const Permanent& p : roll.battlefield) { if (p.controller_index == 0 && !p.tapped) { ++untapped; } }
    CHECK(untapped == 4);   // free

    // No opposing enchantment: the unbacked wipe stays pruned in the duel too.
    GameState t = W18Board(Phase::PostCombatMain);
    for (int k = 0; k < 4; ++k) { W18Put(t, "Forest", 101 + k); }
    W18Body(t, 2, 600001);
    t.players[0].hand.push_back(W18Card("Reverent Silence", 40));
    t.m_provider = &Duel(al);
    CHECK_FALSE(Duel(al).OffersUnbackedAltWipe(t, 0, W18Def("Reverent Silence")));
    CHECK(PinsOf(TurnSolver::EnumerateMainPlans(t, false), "Reverent Silence").empty());
}

TEST_CASE("WP18a R2-49: the opposing ETB-removal target is searched in a duel; the unpinned pick is the value order")
{
    const std::string pd = "decks/Prevent Damage/Prevent Damage.cod";
    GameState s = W18Board();
    for (int k = 0; k < 5; ++k) { W18Put(s, "Forest", 101 + k); }
    const int land = W18Put(s, "Plains", 100001, 1, /*tapped=*/true);
    const int opal = W18Put(s, "Opalescence", 100002, 1);
    s.players[0].hand.push_back(W18Card("Acidic Slime", 50));

    // The resolution picks over the both-sides legal set (indices into `legal`).
    const std::vector<int> legal{ land, opal };
    CHECK(Gold(pd).EtbDestroyTargetPick(s, 0, legal) == 0);   // goldfish key: the tapped land
    CHECK(Duel(pd).EtbDestroyTargetPick(s, 0, legal) == 1);   // duel value order: Opalescence
    std::vector<int> order{ land, opal };
    Duel(pd).OpponentTargetOrder(s, 0, W18Def("Acidic Slime"), order);
    CHECK(order.front() == opal);

    // E4 (P1a): the goldfish now SEARCHES the mandatory target too -- one pin per both-sides identity class (the
    // opponent's two permanents and our Forests as one class), the unpinned live-board base kept.
    s.m_provider = &Gold(pd);
    {
        const std::vector<std::string> gpins = PinsOf(TurnSolver::EnumerateMainPlans(s, true), "Acidic Slime");
        CHECK(std::find(gpins.begin(), gpins.end(), OpposingEtbPin(100001)) != gpins.end());
        CHECK(std::find(gpins.begin(), gpins.end(), OpposingEtbPin(100002)) != gpins.end());
        CHECK(std::find(gpins.begin(), gpins.end(), std::string()) != gpins.end());
        int own = 0;
        for (const std::string& p : gpins) { const int n = OpposingEtbPinTarget(p); own += (n >= 101 && n <= 105) ? 1 : 0; }
        CHECK(own == 1);                                   // the five untapped Forests: one class
    }

    s.m_provider = &Duel(pd);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    const std::vector<std::string> pins = PinsOf(plans, "Acidic Slime");
    CHECK(std::find(pins.begin(), pins.end(), OpposingEtbPin(100001)) != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), OpposingEtbPin(100002)) != pins.end());
    CHECK(std::find(pins.begin(), pins.end(), std::string()) != pins.end());   // the unpinned base stays
    const std::optional<TurnSolver::Plan> hit_land = SinglePlan(plans, "Acidic Slime", OpposingEtbPin(100001));
    REQUIRE(hit_land.has_value());
    GameState a = s;
    TurnSolver::ApplyPlan(a, *hit_land, true);
    CHECK(Find(a, 100001) == nullptr);
    CHECK(Find(a, 100002) != nullptr);
    const std::optional<TurnSolver::Plan> base = SinglePlan(plans, "Acidic Slime", "");
    REQUIRE(base.has_value());
    GameState b = s;
    TurnSolver::ApplyPlan(b, *base, true);
    CHECK(Find(b, 100002) == nullptr);   // unpinned: the value order's front
    CHECK(Find(b, 100001) != nullptr);

    // Identity fold: two field-identical opposing Plains are one variant.
    GameState f = W18Board();
    for (int k = 0; k < 5; ++k) { W18Put(f, "Forest", 101 + k); }
    W18Put(f, "Plains", 100001, 1, true);
    W18Put(f, "Plains", 100003, 1, true);
    W18Put(f, "Opalescence", 100002, 1);
    f.players[0].hand.push_back(W18Card("Acidic Slime", 50));
    f.m_provider = &Duel(pd);
    const std::vector<std::string> fp = PinsOf(TurnSolver::EnumerateMainPlans(f, true), "Acidic Slime");
    const bool p1 = std::find(fp.begin(), fp.end(), OpposingEtbPin(100001)) != fp.end();
    const bool p3 = std::find(fp.begin(), fp.end(), OpposingEtbPin(100003)) != fp.end();
    CHECK(p1 != p3);
}

TEST_CASE("WP18a R2-49: Bilbo's put list includes Acidic Slime once the opponent offers it a target")
{
    const std::string pd = "decks/Prevent Damage/Prevent Damage.cod";
    GameState s = W18Board();
    s.players[0].library = Library{};
    s.players[0].library.push_back(W18Card("Acidic Slime", 70));
    s.players[0].library.push_back(W18Card("Shriekmaw", 71));
    auto has_slime = [](const std::vector<std::string>& v)
    { return std::find(v.begin(), v.end(), "Acidic Slime") != v.end(); };
    CHECK_FALSE(has_slime(Gold(pd).PutCreaturesFromLibraryPicks(s, 0)));
    CHECK_FALSE(has_slime(Duel(pd).PutCreaturesFromLibraryPicks(s, 0)));   // no opposing target: still excluded
    W18Put(s, "Opalescence", 100002, 1);
    CHECK_FALSE(has_slime(Gold(pd).PutCreaturesFromLibraryPicks(s, 0)));
    CHECK(has_slime(Duel(pd).PutCreaturesFromLibraryPicks(s, 0)));
}
