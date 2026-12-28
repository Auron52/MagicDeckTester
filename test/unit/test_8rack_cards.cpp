// 8 Rack (USER control deck, 2026-12-28): the nine missing main-deck cards (logs/control-decks/8 Rack/*.json; plan
// docs/design/analysis-8 Rack.md). Packages R8-0 Dakmor Salvage, R8-H Dismember, R8-G Pack Rat, R8-C the retrace land
// as a searched axis, R8-B owner-choice discard (Raven's Crime, Wrench Mind), routing.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/Combat.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameLogger.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace
{

void R8Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& R8Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card R8Card(const std::string& name, int number)
{
    Card c = R8Def(name).card;
    c.m_number = number;
    return c;
}

int R8Put(GameState& s, const std::string& name, int number, int ctrl = 0, bool sick = false)
{
    Permanent p;
    p.card              = R8Card(name, number);
    p.controller_index  = ctrl;
    p.owner_index       = ctrl;
    p.entered_this_turn = sick;
    if (R8Def(name).params.loyalty_start > 0) { p.loyalty = R8Def(name).params.loyalty_start; }
    s.battlefield.push_back(p);
    return number;
}

void R8Hand(GameState& s, const std::string& name, int number, int who = 0)
{ s.players[static_cast<std::size_t>(who)].hand.push_back(R8Card(name, number)); }

// Our main phase 1, `swamps` untapped Swamps, the land drop made.
GameState R8Base(int swamps, int life = 20)
{
    R8Load();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.game_seed           = 777;
    for (int k = 0; k < swamps; ++k) { R8Put(s, "Swamp", 700 + k); }
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(R8Card("Swamp", 900 + k)); }
    return s;
}

int R8Count(const std::vector<Card>& zone, const std::string& name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}

int R8Rats(const GameState& s)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 0 && p.card.m_name.str() == "Pack Rat") { ++n; } }
    return n;
}

std::vector<Action> R8Acts(const GameState& s)
{ return TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true); }

std::multiset<int> R8HandNums(const GameState& s, int who)
{
    std::multiset<int> out;
    for (const Card& c : s.players[static_cast<std::size_t>(who)].hand) { out.insert(c.m_number); }
    return out;
}

StackEntry R8Spell(const std::string& name, int number, int player_target, const std::string& pin = {})
{
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = R8Card(name, number);
    e.controller_index = 0;
    e.player_target    = player_target;
    e.tutor_target     = pin;
    return e;
}

}   // namespace

// ---- card data ------------------------------------------------------------------------------------------------------

TEST_CASE("8RACK card data as drafted (packages R8-0 / R8-H / R8-G / R8-B)")
{
    R8Load();
    const CardDefinition& dk = R8Def("Dakmor Salvage");
    CHECK(dk.card.IsLand());
    CHECK(dk.params.enters_tapped);
    CHECK(dk.params.dredge == 2);
    const CardDefinition& dm = R8Def("Dismember");
    CHECK(dm.card.IsInstant());
    CHECK(dm.card.m_mana_cost.phyrexian_count == 2);
    CHECK(dm.card.m_mana_cost.ManaValue() == 3);
    CHECK(dm.params.spell_target_minus_tough == 5);
    CHECK(dm.params.destroy_target_creature_max_mv == CardParams::kDestroyAnyManaValue);   // rides the family's route
    const CardDefinition& pr = R8Def("Pack Rat");
    REQUIRE(pr.params.tap_discard_abilities.size() == 1);
    CHECK(pr.params.tap_discard_abilities[0].no_tap);
    CHECK(pr.params.tap_discard_abilities[0].effect == "token_copy_self");
    CHECK(TapDiscardAllNoTap(&pr));
    CHECK(!ActionAbilityTaps(PermAbilityMode::TapDiscardAbility, &pr));
    CHECK(ActionAbilityTaps(PermAbilityMode::TapDiscardAbility, &R8Def("Plargg, Dean of Chaos")));   // {T} stays
    const CardParams& rc = R8Def("Raven's Crime").params;
    CHECK(rc.retrace);
    CHECK(rc.target_player_discards_owner_choice == 1);
    CHECK(oppdiscard::IsTargetedDiscard(rc));
    CHECK(oppdiscard::IsOpponentDiscardCard(rc));
    const CardParams& wm = R8Def("Wrench Mind").params;
    CHECK(wm.target_player_discards_owner_choice == 2);
    CHECK(wm.discard_owner_choice_unless_artifact);
}

// ---- Dakmor Salvage (R8-0) -------------------------------------------------------------------------------------------

TEST_CASE("8RACK Dakmor Salvage: dredge 2 on a LAND replaces the draw and returns the land to hand")
{
    GameState s = R8Base(1);
    s.players[0].graveyard.push_back(R8Card("Dakmor Salvage", 50));
    struct PickDakmor final : DredgeChooser
    {
        int Choose(const GameState&, int, const std::vector<int>&) override { return 1; }   // 0 = draw; 1 = the dredger
    } picks;
    DredgeChooser* previous = g_dredge_chooser;
    g_dredge_chooser = &picks;
    const std::size_t lib = s.players[0].library.size();
    const DrawAttemptResult r = AttemptDrawIntoHand(s, 0, HandEntryReason::DrawStep);
    g_dredge_chooser = previous;
    CHECK(r.satisfied);
    CHECK_FALSE(r.drew);
    CHECK(r.card_number == 50);
    CHECK(R8Count(s.players[0].hand, "Dakmor Salvage") == 1);
    CHECK(s.players[0].library.size() == lib - 2);
    CHECK(R8Count(s.players[0].graveyard, "Swamp") == 2);
}

// ---- Dismember (R8-H) -----------------------------------------------------------------------------------------------

TEST_CASE("8RACK Dismember: -5/-5 kills a 5-toughness indestructible creature; a 6/6 survives as 1/1")
{
    GameState s = R8Base(3);
    R8Put(s, "Llanowar Elves", 61, 1);
    s.battlefield.back().card.m_power = 5; s.battlefield.back().card.m_toughness = 5;
    s.battlefield.back().temp_indestructible = true;
    R8Put(s, "Llanowar Elves", 62, 1);
    s.battlefield.back().card.m_power = 6; s.battlefield.back().card.m_toughness = 6;
    const CardDefinition& dm = R8Def("Dismember");
    auto bi_of = [&](int num)
    {
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
        return -1;
    };
    REQUIRE(MillRemovalTargetLegal(s, 0, dm, s.battlefield[static_cast<std::size_t>(bi_of(61))]));
    ResolveCreatureRemovalAt(s, bi_of(61), dm, 0, -1);
    CHECK(bi_of(61) < 0);   // toughness 0: an SBA death, indestructible does not apply (CR 704.5f)
    CHECK(R8Count(s.players[1].graveyard, "Llanowar Elves") == 1);
    ResolveCreatureRemovalAt(s, bi_of(62), dm, 0, -1);
    REQUIRE(bi_of(62) >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(bi_of(62))].EffectiveToughness() == 1);
    CHECK(s.battlefield[static_cast<std::size_t>(bi_of(62))].EffectivePower() == 1);
}

TEST_CASE("8RACK Dismember: the cast fans one variant per life-paid pip count, life-gated")
{
    auto lives_of = [](GameState g)
    {
        g.players[0].hand.push_back(R8Card("Dismember", 10));
        R8Put(g, "Llanowar Elves", 61, 1);
        std::set<int> lives;
        for (const Action& a : R8Acts(g))
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Dismember" && a.enchant_target == 61)
            { lives.insert(a.phyrexian_life); }
        }
        return lives;
    };
    CHECK(lives_of(R8Base(3)) == std::set<int>{ 0, 2, 4 });
    CHECK(lives_of(R8Base(3, 4)) == std::set<int>{ 0, 2 });   // paying 4 at 4 life is death: not offered
}

// ---- Pack Rat (R8-G) ------------------------------------------------------------------------------------------------

TEST_CASE("8RACK Pack Rat: P/T = Rats we control; an animated Mutavault is a Rat")
{
    GameState s = R8Base(0);
    const int r1 = R8Put(s, "Pack Rat", 20);
    const CardDefinition& pr = R8Def("Pack Rat");
    CHECK(DynamicBasePower(pr, s, 0) == 1);
    R8Put(s, "Pack Rat", 21);
    CHECK(DynamicBasePower(pr, s, 0) == 2);
    const int mv = R8Put(s, "Mutavault", 22);
    (void)mv;
    CHECK(DynamicBasePower(pr, s, 0) == 2);   // an unanimated land is no creature
    Permanent& m = s.battlefield.back();
    m.is_animated = true;
    m.animated_printed_types = false;   // "all creature types"
    CHECK(DynamicBasePower(pr, s, 0) == 3);
    CHECK(DynamicBaseToughness(pr, s, 0) == 3);
    (void)r1;
}

TEST_CASE("8RACK Pack Rat: activation without {T} -- offered while summoning-sick and tapped; K block with multiset pins")
{
    GameState s = R8Base(6);
    const int rat = R8Put(s, "Pack Rat", 20, 0, /*sick=*/true);
    s.battlefield.back().tapped = true;
    R8Put(s, "Pack Rat", 21, 0, true);   // a second Rat: the family is emitted from ONE canonical source
    R8Hand(s, "Swamp", 10);
    R8Hand(s, "Swamp", 11);
    R8Hand(s, "Thoughtseize", 12);
    std::set<std::string> pins;
    std::set<int> sources;
    std::string seen;   // every emitted pin (diagnostic on failure)
    for (const Action& a : R8Acts(s))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapDiscardAbility) { continue; }
        std::vector<std::string> picks = SplitMultiDiscardPin(a.discard_name.str());
        std::sort(picks.begin(), picks.end());
        std::string key;
        for (const std::string& n : picks) { key += n + "+"; }
        seen += key + "(mv" + std::to_string(a.cost.ManaValue()) + ") ";
        // The emission bound is OPTIMISTIC (CollectOptimisticTurnMana credits a land drop for a land in hand even after
        // the drop was made: 6 + 3 here), so a K = 3 block (9 mana) is emitted too and dropped by the real payment
        // later; the six Swamps afford K <= 2.
        if (a.cost.ManaValue() > 6) { continue; }
        pins.insert(key);
        sources.insert(a.sac_source_id);
        CHECK(a.cost.ManaValue() == 3 * static_cast<int>(picks.size()));
    }
    CHECK(sources == std::set<int>{ rat });
    const std::string sep(1, kMultiDiscardSep);
    // 6 mana, 3 cards: K = 1..2; K = 1 {Swamp}, {Thoughtseize}; K = 2 {Swamp+Swamp}, {Swamp+Thoughtseize}.
    INFO("emitted: " << seen);
    CHECK(pins == std::set<std::string>{ "Swamp+", "Thoughtseize+", "Swamp+Swamp+", "Swamp+Thoughtseize+" });

    // Apply a K = 2 pin: two discards, two token copies, the tapped source stays tapped (no {T} paid).
    const std::string enc = [] { TapDiscardPin tp; tp.ability = 0; return EncodeTapDiscardPin(tp); }();
    const std::string dpin = "Swamp" + sep + "Thoughtseize";
    {
        const TapDiscardPinScope pin(&enc);
        REQUIRE(PermAbilitySourceLive(s, 0, rat, PermAbilityMode::TapDiscardAbility, &dpin));
        const ActivationDiscardPinScope dscope(&dpin);
        const MadnessHostScope host(&RolloutMadnessPayer(), MadnessPin{});
        ApplyPermAbility(s, 0, rat, PermAbilityMode::TapDiscardAbility);
    }
    CHECK(R8Rats(s) == 4);
    CHECK(R8Count(s.players[0].hand, "Swamp") == 1);
    CHECK(R8Count(s.players[0].graveyard, "Thoughtseize") == 1);
    int tokens = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.card.m_name.str() != "Pack Rat") { continue; }
        if (p.is_token) { ++tokens; }
    }
    CHECK(tokens == 2);
    CHECK(DynamicBasePower(R8Def("Pack Rat"), s, 0) == 4);
    // A multiset pin the hand cannot pay is not live (two Thoughtseizes, one held).
    const std::string bad = "Thoughtseize" + sep + "Thoughtseize";
    R8Hand(s, "Thoughtseize", 13);
    const TapDiscardPinScope pin2(&enc);
    CHECK(!PermAbilitySourceLive(s, 0, rat, PermAbilityMode::TapDiscardAbility, &bad));
}

TEST_CASE("8RACK Pack Rat: no activation with an empty hand (the discard is a cost)")
{
    GameState s = R8Base(6);
    R8Put(s, "Pack Rat", 20);
    for (const Action& a : R8Acts(s))
    { CHECK(!(a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapDiscardAbility)); }
}

TEST_CASE("8RACK Pack Rat: a K = 2 activation plan applies in the rollout (two tokens, two discards)")
{
    GameState s = R8Base(6);
    R8Put(s, "Pack Rat", 20);
    R8Hand(s, "Swamp", 10);
    R8Hand(s, "Dismember", 11);
    int applied = 0;
    std::string acts, plans;   // diagnostic on failure
    for (const Action& a : R8Acts(s))
    {
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::TapDiscardAbility) { continue; }
        std::string d = a.discard_name.str();
        std::replace(d.begin(), d.end(), kMultiDiscardSep, '+');
        acts += d + "(mv" + std::to_string(a.cost.ManaValue()) + ") ";
    }
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        std::string pin;
        plans += "[";
        for (const Action& a : p.actions)
        {
            std::string d = a.discard_name.str();
            std::replace(d.begin(), d.end(), kMultiDiscardSep, '+');
            plans += std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str() + (d.empty() ? "" : "/" + d) + " ";
            if (a.ability_mode == Action::AbilityMode::TapDiscardAbility && a.kind == Action::Kind::ActivatePermAbility) { pin = a.discard_name.str(); }
        }
        plans += "] ";
        if (SplitMultiDiscardPin(pin).size() != 2) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(R8Rats(c) == 3);
        CHECK(c.players[0].hand.empty());
        ++applied;
    }
    INFO("actions: " << acts);
    INFO("plans: " << plans);
    CHECK(applied >= 1);
}

// ---- Retrace land axis (R8-C) ---------------------------------------------------------------------------------------

TEST_CASE("8RACK retrace: one Raven's Crime graveyard cast per distinct land name; the pinned land is the one discarded")
{
    GameState s = R8Base(2);
    s.players[0].graveyard.push_back(R8Card("Raven's Crime", 30));
    R8Hand(s, "Swamp", 10);
    R8Hand(s, "Swamp", 11);
    R8Hand(s, "Dakmor Salvage", 12);
    R8Hand(s, "Mutavault", 13);
    R8Hand(s, "Lightning Bolt", 101, 1);
    R8Hand(s, "Forest", 102, 1);
    std::set<std::string> lands;
    for (const Action& a : R8Acts(s))
    {
        if (a.kind != Action::Kind::CastFromGraveyard || a.card_name.str() != "Raven's Crime") { continue; }
        CHECK(a.discard_lands == 1);
        CHECK(a.player_target == 1);   // the opponent (8 Rack's self target needs the EightRack provider)
        lands.insert(a.discard_name.str());
    }
    CHECK(lands == std::set<std::string>{ "Swamp", "Dakmor Salvage", "Mutavault" });

    // Apply each: exactly the pinned land leaves our hand; the opponent discards one card; Raven's Crime is back in the
    // graveyard (retrace).
    int applied = 0;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        std::string land;
        int n = 0;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromGraveyard) { land = a.discard_name.str(); ++n; } }
        if (n != 1 || p.actions.size() != 1) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(R8Count(c.players[0].graveyard, land) == 1);
        CHECK(R8Count(c.players[0].graveyard, "Raven's Crime") == 1);
        CHECK(c.players[1].hand.size() == 1);
        ++applied;
    }
    CHECK(applied == 3);
}

// ---- Owner-choice discard (R8-B) ------------------------------------------------------------------------------------

TEST_CASE("8RACK Raven's Crime: the opponent target is one variant (its model chooses); the executor agrees with the rollout")
{
    GameState s = R8Base(1);
    R8Hand(s, "Raven's Crime", 10);
    R8Hand(s, "Swamp", 11);
    R8Hand(s, "Lightning Bolt", 101, 1);
    R8Hand(s, "Forest", 102, 1);
    R8Hand(s, "Counterspell", 103, 1);
    int opp_v = 0, self_v = 0;
    for (const Action& a : R8Acts(s))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Raven's Crime") { (a.player_target ? opp_v : self_v)++; } }
    CHECK(opp_v == 1);
    CHECK(self_v == 0);   // the generic provider prunes the self target

    GameState ex = s;
    ex.players[0].hand.erase(ex.players[0].hand.begin());
    EffectHandler::Resolve(ex, R8Spell("Raven's Crime", 10, 1), R8Def("Raven's Crime"));
    CHECK(ex.players[1].hand.size() == 2);
    int applied = 0;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        bool crime = false;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Raven's Crime") { crime = true; } }
        if (!crime) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(R8HandNums(c, 1) == R8HandNums(ex, 1));
        ++applied;
    }
    CHECK(applied >= 1);
}

TEST_CASE("8RACK Raven's Crime / Wrench Mind at OURSELVES (the EightRack provider): searched name multisets")
{
    static const EightRackProvider er;
    GameState s = R8Base(2);
    s.m_provider = &er;
    R8Hand(s, "Wrench Mind", 10);
    R8Hand(s, "Swamp", 11);
    R8Hand(s, "Swamp", 12);
    R8Hand(s, "Sol Ring", 13);   // an artifact: the alternative
    R8Hand(s, "Forest", 101, 1);
    std::set<std::string> self_pins;
    for (const Action& a : R8Acts(s))
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Wrench Mind" || a.player_target != 0) { continue; }
        self_pins.insert(a.tutor_target.str());
    }
    const std::string sep(1, kMultiDiscardSep);
    CHECK(self_pins == std::set<std::string>{ oppdiscard::OwnerPickPin({ "Swamp", "Swamp" }, false),
                                              oppdiscard::OwnerPickPin({ "Swamp", "Sol Ring" }, false),
                                              oppdiscard::OwnerPickPin({ "Sol Ring" }, true) });
    // Resolve the artifact alternative at ourselves: only The Rack leaves.
    GameState r = s;
    r.players[0].hand.erase(r.players[0].hand.begin());
    EffectHandler::Resolve(r, R8Spell("Wrench Mind", 10, 0, oppdiscard::OwnerPickPin({ "Sol Ring" }, true)), R8Def("Wrench Mind"));
    CHECK(R8Count(r.players[0].hand, "Sol Ring") == 0);
    CHECK(R8Count(r.players[0].hand, "Swamp") == 2);
    // Two Swamps.
    GameState t = s;
    t.players[0].hand.erase(t.players[0].hand.begin());
    EffectHandler::Resolve(t, R8Spell("Wrench Mind", 10, 0, oppdiscard::OwnerPickPin({ "Swamp", "Swamp" }, false)), R8Def("Wrench Mind"));
    CHECK(R8Count(t.players[0].hand, "Swamp") == 0);
    CHECK(R8Count(t.players[0].hand, "Sol Ring") == 1);
}

TEST_CASE("8RACK Wrench Mind at the opponent: two cards; with an artifact the model discards only the artifact")
{
    GameState s = R8Base(2);
    R8Hand(s, "Forest", 101, 1);
    R8Hand(s, "Lightning Bolt", 102, 1);
    R8Hand(s, "Counterspell", 103, 1);
    GameState a = s;
    EffectHandler::Resolve(a, R8Spell("Wrench Mind", 10, 1), R8Def("Wrench Mind"));
    CHECK(a.players[1].hand.size() == 1);
    GameState b = s;
    R8Hand(b, "Sol Ring", 104, 1);
    EffectHandler::Resolve(b, R8Spell("Wrench Mind", 10, 1), R8Def("Wrench Mind"));
    CHECK(b.players[1].hand.size() == 3);
    CHECK(R8Count(b.players[1].hand, "Sol Ring") == 0);
    GameState c = s;
    c.players[1].hand.resize(1);
    EffectHandler::Resolve(c, R8Spell("Wrench Mind", 10, 1), R8Def("Wrench Mind"));
    CHECK(c.players[1].hand.empty());   // fewer than two: all it has
}

// ---- routing -------------------------------------------------------------------------------------------------------

TEST_CASE("8RACK routing: decks/8 Rack routes to EightRack and its duel class EightRackDuel")
{
    R8Load();
    const std::filesystem::path p = ResolveHeuristicDefaultsPath("decks/8 Rack/8 Rack.cod");
    REQUIRE(std::filesystem::exists(p));
    const Decklist dl = DeckLoader::LoadFromFile(p);
    const DecisionProvider& gold = DetectDecisionProvider(dl);
    CHECK(std::string(gold.Name()) == "EightRack");
    const DecisionProvider* duel = duelprov::DuelProviderFor(gold, duelprov::OpponentProfile{});
    REQUIRE(duel != nullptr);
    CHECK(std::string(duel->DuelName()) == "EightRackDuel");
}

// ---- Liliana of the Veil (R8-L) -------------------------------------------------------------------------------------

namespace
{
std::vector<Action> R8Loyalty(const GameState& s, int ability)
{
    std::vector<Action> out;
    for (const Action& a : R8Acts(s))
    { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == ability) { out.push_back(a); } }
    return out;
}
int R8Loy(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p.loyalty; } }
    return -1;
}
void R8ApplyLoyalty(GameState& s, const Action& a)
{
    const bool tda = a.tutor_target.str().rfind("@tda/", 0) == 0;
    std::optional<TapDiscardPinScope> pin;
    std::optional<ActivationDiscardPinScope> dpin;
    std::optional<MadnessHostScope> mh;
    if (tda)
    {
        pin.emplace(&a.tutor_target.str());
        dpin.emplace(&a.discard_name.str());
        mh.emplace(&RolloutMadnessPayer(), MadnessPin{});
    }
    ApplyLoyaltyAbility(s, 0, a.sac_source_id, a.loyalty_ability, a.enchant_target, a.tutor_target.str());
}
}   // namespace

TEST_CASE("8RACK Liliana +1: empty hand -- one variant; loyalty 4; the opponent discards its own card")
{
    GameState s = R8Base(0);
    const int lili = R8Put(s, "Liliana of the Veil", 40);
    R8Hand(s, "Forest", 101, 1);
    R8Hand(s, "Lightning Bolt", 102, 1);
    const std::vector<Action> v = R8Loyalty(s, 0);
    REQUIRE(v.size() == 1);
    CHECK(v[0].discard_name.empty());
    R8ApplyLoyalty(s, v[0]);
    CHECK(R8Loy(s, lili) == 4);
    CHECK(s.players[1].hand.size() == 1);
    CHECK(s.players[1].graveyard.size() + s.exile.size() >= 1);
}

TEST_CASE("8RACK Liliana +1: our discard is searched -- one variant per distinct name; the pinned card goes in both worlds")
{
    GameState s = R8Base(0);
    R8Put(s, "Liliana of the Veil", 40);
    R8Hand(s, "Swamp", 10);
    R8Hand(s, "Dismember", 11);
    R8Hand(s, "Forest", 101, 1);
    std::set<std::string> names;
    for (const Action& a : R8Loyalty(s, 0))
    {
        names.insert(a.discard_name.str());
        GameState ex = s;
        R8ApplyLoyalty(ex, a);
        CHECK(R8Count(ex.players[0].graveyard, a.discard_name.str()) == 1);
        CHECK(ex.players[0].hand.size() == 1);
        CHECK(ex.players[1].hand.empty());
    }
    CHECK(names == std::set<std::string>{ "Swamp", "Dismember" });
    // The rollout keeps the two lines apart (the plan signature keys the pin) and applies each like the executor.
    std::set<std::string> rolled;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (p.actions.size() != 1 || p.actions[0].kind != Action::Kind::ActivateLoyalty || p.actions[0].loyalty_ability != 0) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(R8Count(c.players[0].graveyard, p.actions[0].discard_name.str()) == 1);
        CHECK(c.players[1].hand.empty());
        rolled.insert(p.actions[0].discard_name.str());
    }
    CHECK(rolled == names);
}

TEST_CASE("8RACK Liliana -2: the opponent's victim is its own (the token goes); no self target under the prune")
{
    // The self-target prune is ON by default (USER 2026-12-28; MTG_EDICT_SELF_PRUNE=0 turns it off); this case pins a
    // pruning provider so it reads the opponent-only menu under either setting.
    struct EdictPrune final : GenericProvider
    { bool OffersEdictSelfTarget(const GameState&, const CardDefinition&) const override { return false; } };
    static const EdictPrune prov;
    GameState s = R8Base(0);
    s.m_provider = &prov;
    const int lili = R8Put(s, "Liliana of the Veil", 40);
    R8Put(s, "Llanowar Elves", 61, 1);
    s.battlefield.back().card.m_power = 3; s.battlefield.back().card.m_toughness = 3;
    R8Put(s, "Llanowar Elves", 62, 1);
    s.battlefield.back().is_token = true;
    R8Put(s, "Llanowar Elves", 63, 0);   // ours: never offered as a victim by default
    const std::vector<Action> v = R8Loyalty(s, 1);
    REQUIRE(v.size() == 1);
    CHECK(v[0].enchant_target == 0);
    R8ApplyLoyalty(s, v[0]);
    CHECK(R8Loy(s, lili) == 1);
    bool tok = false, three = false, ours = false;
    for (const Permanent& p : s.battlefield)
    { tok |= p.card.m_number == 62; three |= p.card.m_number == 61; ours |= p.card.m_number == 63; }
    CHECK_FALSE(tok);
    CHECK(three);
    CHECK(ours);
}

TEST_CASE("8RACK Liliana -2 / -6 self targets: offered only by a provider that admits them; our victim is searched")
{
    struct EdictSelf final : GenericProvider
    { bool OffersEdictSelfTarget(const GameState&, const CardDefinition&) const override { return true; } };
    static const EdictSelf prov;
    GameState s = R8Base(0);
    s.m_provider = &prov;
    R8Put(s, "Liliana of the Veil", 40);
    R8Put(s, "Llanowar Elves", 63, 0);
    R8Put(s, "Pack Rat", 64, 0);
    std::set<std::string> self_pins;
    for (const Action& a : R8Loyalty(s, 1)) { if (a.enchant_target == kAbilitySelfTarget) { self_pins.insert(a.tutor_target.str()); } }
    CHECK(self_pins == std::set<std::string>{ "@edict/63", "@edict/64" });
    GameState r = s;
    Action pick;
    for (const Action& a : R8Loyalty(s, 1)) { if (a.tutor_target.str() == "@edict/64") { pick = a; } }
    R8ApplyLoyalty(r, pick);
    CHECK(R8Count(r.players[0].graveyard, "Pack Rat") == 1);
    CHECK(R8Count(r.players[0].graveyard, "Llanowar Elves") == 0);
}

TEST_CASE("8RACK Liliana -2: the self target is PRUNED by default (USER 2026-12-28); MTG_EDICT_SELF_PRUNE=0 offers it")
{
    static const EightRackProvider er;
    GameState s = R8Base(0);
    s.m_provider = &er;
    R8Put(s, "Liliana of the Veil", 40);
    R8Put(s, "Llanowar Elves", 61, 1);
    R8Put(s, "Llanowar Elves", 63, 0);
    bool opp = false, self = false;
    for (const Action& a : R8Loyalty(s, 1)) { opp |= a.enchant_target == 0; self |= a.enchant_target == kAbilitySelfTarget; }
    CHECK(opp);
    CHECK(self == !EnvOn("MTG_EDICT_SELF_PRUNE", true));
}

TEST_CASE("8RACK Liliana -6: splits over identity classes, (A,B) = (B,A) folded; the opponent keeps the better pile")
{
    // Opponent-target splits only: pin the self-target prune (default ON since USER 2026-12-28, see the -2 case).
    struct EdictPrune final : GenericProvider
    { bool OffersEdictSelfTarget(const GameState&, const CardDefinition&) const override { return false; } };
    static const EdictPrune prov;
    GameState s = R8Base(0);
    s.m_provider = &prov;
    const int lili = R8Put(s, "Liliana of the Veil", 40);
    for (Permanent& p : s.battlefield) { if (p.card.m_number == lili) { p.loyalty = 6; } }
    R8Put(s, "Forest", 81, 1);
    R8Put(s, "Forest", 82, 1);
    R8Put(s, "Forest", 83, 1);
    R8Put(s, "Llanowar Elves", 84, 1);
    std::set<std::string> pins;
    for (const Action& a : R8Loyalty(s, 2)) { CHECK(a.enchant_target == 0); pins.insert(a.tutor_target.str()); }
    // Members in battlefield order: F F F E (bits 0..3). Kept count vectors (forests in A, elves in A): (0,0) (0,1)
    // (1,0) (1,1) -- (2,x) and (3,x) are the complements of those.
    CHECK(pins == std::set<std::string>{ LilianaPilePin(0x0, -1), LilianaPilePin(0x8, -1), LilianaPilePin(0x1, -1),
                                         LilianaPilePin(0x9, -1) });
    auto board_after = [&](std::uint64_t mask)
    {
        GameState r = s;
        Action a;
        for (const Action& x : R8Loyalty(s, 2)) { if (x.tutor_target.str() == LilianaPilePin(mask, -1)) { a = x; } }
        R8ApplyLoyalty(r, a);
        std::multiset<std::string> left;
        for (const Permanent& p : r.battlefield) { if (p.controller_index == 1) { left.insert(p.card.m_name.str()); } }
        return left;
    };
    // {Elves} vs {3 Forests} (2 vs 6): it sacrifices the Elves.
    CHECK(board_after(0x8) == std::multiset<std::string>{ "Forest", "Forest", "Forest" });
    // {Forest, Elves} vs {Forest, Forest} (4 vs 4, 2 vs 2): it keeps the pile holding its first permanent.
    CHECK(board_after(0x9) == std::multiset<std::string>{ "Forest", "Llanowar Elves" });
    // Nothing vs everything: it sacrifices the empty pile.
    CHECK(board_after(0x0).size() == 4);
    // -6 from 6 pays Liliana to 0 loyalty: the walker goes to the graveyard (CR 704.5i; ApplyLoyaltyAbility's tail).
    GameState r = s;
    R8ApplyLoyalty(r, R8Loyalty(s, 2).front());
    CHECK(R8Loy(r, lili) == -1);
    CHECK(R8Count(r.players[0].graveyard, "Liliana of the Veil") == 1);
}

// ---- The Rack / Shrieking Affliction (R8-R) -------------------------------------------------------------------------

TEST_CASE("8RACK The Rack / Shrieking Affliction: the opponent's upkeep -- X = 3 - hand damage; <= 1 card loses 3")
{
    R8Load();
    CHECK(R8Def("The Rack").duel_cross_side);
    CHECK(R8Def("Shrieking Affliction").duel_cross_side);
    auto life_after = [](int opp_hand, bool rack, bool affl)
    {
        GameState s = R8Base(0);
        s.deck_has_player_auras = true;
        if (rack) { R8Put(s, "The Rack", 50); s.battlefield.back().chosen_player = 1; }
        if (affl) { R8Put(s, "Shrieking Affliction", 51); }
        for (int k = 0; k < opp_hand; ++k) { R8Hand(s, "Forest", 200 + k, 1); }
        PerformOpponentUpkeepCurses(s);
        return s.players[1].life;
    };
    CHECK(life_after(0, true, false) == 17);
    CHECK(life_after(1, true, false) == 18);
    CHECK(life_after(3, true, false) == 20);
    CHECK(life_after(1, false, true) == 17);
    CHECK(life_after(2, false, true) == 20);
    CHECK(life_after(0, true, true) == 14);
    // Our own upkeep: neither fires on us (The Rack chose the opponent; the Affliction watches OPPONENTS only).
    GameState s = R8Base(0);
    s.deck_has_player_auras = true;
    R8Put(s, "The Rack", 50); s.battlefield.back().chosen_player = 1;
    R8Put(s, "Shrieking Affliction", 51);
    PerformEnchantedPlayerUpkeepCurses(s, 0, nullptr, false);
    CHECK(s.players[0].life == 20);
}

TEST_CASE("8RACK The Rack: as it enters the opponent is chosen (Stuffy Doll's route, unpinned = the opponent)")
{
    GameState s = R8Base(0);
    R8Put(s, "The Rack", 50);
    dmgrx::EtbChoosePlayer(s, 0, static_cast<int>(s.battlefield.size()) - 1, R8Def("The Rack"), 0);
    CHECK(s.battlefield.back().chosen_player == 1);
}

// ---- Ensnaring Bridge (R8-E) ----------------------------------------------------------------------------------------

TEST_CASE("8RACK Ensnaring Bridge: power > the Bridge controller's hand can't attack -- both sides, every declaration")
{
    GameState s = R8Base(0);
    s.turn_number = 6;
    R8Put(s, "Pack Rat", 20);
    R8Put(s, "Pack Rat", 21);   // each is 2/2
    R8Put(s, "Llanowar Elves", 22);   // 1/1
    R8Put(s, "Ensnaring Bridge", 30);
    R8Hand(s, "Swamp", 10);   // hand 1
    auto declared = [](const GameState& g)
    {
        std::set<int> out;
        for (const int i : DeclareAttackerIndices(g)) { out.insert(g.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        return out;
    };
    const std::set<int> d1 = declared(s);
    CHECK(d1.count(20) == 0);
    CHECK(d1.count(21) == 0);
    CHECK(BridgeForbidsAttack(s, s.battlefield[0]));          // a 2/2 Rat vs hand 1
    CHECK_FALSE(BridgeForbidsAttack(s, s.battlefield[2]));    // the 1/1 Elves
    GameState two = s;
    R8Hand(two, "Swamp", 11);   // hand 2: the Rats may attack
    CHECK_FALSE(BridgeForbidsAttack(two, two.battlefield[1]));
    // The opposing creature is bound too (our hand 1): a 3/3 cannot attack, a 1/1 can.
    R8Put(s, "Llanowar Elves", 61, 1);
    s.battlefield.back().card.m_power = 3; s.battlefield.back().card.m_toughness = 3;
    CHECK(BridgeForbidsAttack(s, s.battlefield.back()));
    R8Put(s, "Llanowar Elves", 62, 1);
    CHECK_FALSE(BridgeForbidsAttack(s, s.battlefield.back()));
    // No Bridge on the battlefield: nothing forbidden.
    GameState none = R8Base(0);
    R8Put(none, "Pack Rat", 20);
    R8Put(none, "Pack Rat", 21);
    CHECK_FALSE(BridgeForbidsAttack(none, none.battlefield[1]));
    // The stamp gates the walk: a deck without a Bridge (stamped false) never forbids.
    GameState off = s;
    off.deck_has_attack_statics = false;
    CHECK_FALSE(BridgeForbidsAttack(off, off.battlefield[1]));
}
