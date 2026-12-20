// Unit tests for the Shades cluster (mono-black Swamp doubling into Exsanguinate; 2026-12-14,
// docs/design/analysis-Shades.md):
//   * Crypt Ghast / Nirkana Revenant: land_tap_bonus on Swamps (you only), additive with Gauntlet of Power
//     on black and Liliana's -6 emblem; Nirkana's {B}: +1/+1 (firebreathing power AND toughness).
//   * Extort (Crypt Ghast's `extort`): one trigger per instance per spell cast, an optional {W/B} drain on
//     the shared Mihail pin; the searched extort axis.
//   * Exsanguinate (`x_drain_each_opponent`): X drain in 1v1 and 2HG, the X menu and its lethal fold.
//   * Increasing Ambition (`tutor_count_from_graveyard`): the two-card flashback package and its axis.
//   * Wayfarer's Bauble: the SacLandSearch activation on an artifact.
//   * In Garruk's Wake (`destroy_opp_creatures_planeswalkers`): opponents' creatures and walkers only.
//   * Routing: decks/Shades -> ShadesProvider; Black Drain and Hydras unchanged.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& ShDef(const char* name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, name);
    return *d;
}
Card ShCard(const char* name, int number)
{
    Card c = ShDef(name).card;
    c.m_number = number;
    return c;
}
int ShPut(GameState& s, const char* name, int number, int controller = 0)
{
    Permanent p;
    p.card = ShCard(name, number);
    p.controller_index = p.owner_index = controller;
    const CardDefinition& d = ShDef(name);
    if (d.params.loyalty_start > 0)
    {
        p.loyalty = d.params.loyalty_start;
        p.counters.Add(Counter::Type::Loyalty, p.loyalty);
    }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int ShPutBear(GameState& s, int number, int controller)
{
    Permanent p;
    p.card.m_name = "Test Bear";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = 2;
    p.card.m_toughness = 2;
    p.card.m_number = number;
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState ShBase(int swamps)
{
    ShDef("Swamp");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < swamps; ++k) { ShPut(s, "Swamp", 100 + k); }
    return s;
}
Permanent* ShByNum(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
void ShLibrary(GameState& s, const std::vector<const char*>& names, int first = 900)
{
    for (const char* n : names) { s.players[0].library.push_back(ShCard(n, first++)); }
}
template <class Zone>
int ShCount(const Zone& zone, const char* name)
{
    int n = 0;
    for (const Card& c : zone) { if (c.m_name.str() == name) { ++n; } }
    return n;
}
struct ShHeadsScope
{
    int saved = gamesetup::t_setup.opponent_heads;
    explicit ShHeadsScope(int h) { gamesetup::t_setup.opponent_heads = h; }
    ~ShHeadsScope() { gamesetup::t_setup.opponent_heads = saved; }
};
// The Shades provider with the USER's rules of 2026-12-17 (XM / EX / LL / TL) pinned OFF: the earlier tests of the
// folds those rules replace keep testing the fold machinery itself.
struct ShadesPreRules : ShadesProvider
{
    bool XAlwaysMaxRuleOn() const override { return false; }
    bool ExtortExcessRuleOn() const override { return false; }
    bool LilianaLethalOnlyRuleOn() const override { return false; }
    bool TutorLethalRuleOn() const override { return false; }
};
bool ShCasts(const TurnSolver::Plan& p, const char* name, Action::Kind kind = Action::Kind::CastFromHand)
{
    for (const Action& a : p.actions) { if (a.kind == kind && a.card_name.str() == name) { return true; } }
    return false;
}
}   // namespace

TEST_CASE("Shades cards: card data matches Scryfall and carries the modelled params")
{
    const CardDefinition& nr = ShDef("Nirkana Revenant");
    CHECK(nr.card.m_mana_cost.ManaValue() == 6);
    CHECK(nr.card.m_mana_cost.black == 2);
    CHECK(nr.card.m_power.value_or(0) == 4);
    CHECK(nr.card.m_toughness.value_or(0) == 4);
    CHECK(nr.params.land_tap_bonus == 1);
    CHECK(nr.params.land_tap_bonus_subtype == "Swamp");
    CHECK(nr.params.land_tap_bonus_you_only);
    CHECK(nr.params.firebreathing_cost.has_value());
    CHECK(nr.params.firebreathing_power == 1);
    CHECK(nr.params.firebreathing_tough == 1);
    const CardDefinition& cg = ShDef("Crypt Ghast");
    CHECK(cg.card.m_mana_cost.ManaValue() == 4);
    CHECK(cg.params.extort == 1);
    CHECK(cg.params.land_tap_bonus == 1);
    const CardDefinition& ex = ShDef("Exsanguinate");
    CHECK(ex.card.m_mana_cost.has_x);
    CHECK(ex.card.m_mana_cost.black == 2);
    CHECK(ex.params.x_drain_each_opponent);
    const CardDefinition& dt = ShDef("Diabolic Tutor");
    CHECK(dt.card.m_mana_cost.ManaValue() == 4);
    CHECK(dt.params.tutor_to_hand);
    const CardDefinition& ia = ShDef("Increasing Ambition");
    CHECK(ia.card.m_mana_cost.ManaValue() == 5);
    CHECK(ia.params.tutor_to_hand);
    CHECK(ia.params.flashback_cost.has_value());
    CHECK(ia.params.flashback_cost->ManaValue() == 8);
    CHECK(ia.params.tutor_count_from_graveyard == 2);
    const CardDefinition& wb = ShDef("Wayfarer's Bauble");
    CHECK(wb.card.m_mana_cost.ManaValue() == 1);
    CHECK(wb.params.land_search_activation_taps);
    CHECK(wb.params.land_search_activation_cost.has_value());
    CHECK(wb.params.land_search_activation_cost->ManaValue() == 2);
    CHECK(wb.params.land_search_basic_only);
    CHECK(wb.params.land_search_tapped);
    CHECK(wb.params.land_search_count == 1);
    const CardDefinition& gw = ShDef("In Garruk's Wake");
    CHECK(gw.card.m_mana_cost.ManaValue() == 9);
    CHECK(gw.params.destroy_opp_creatures_planeswalkers);
}

TEST_CASE("Nirkana Revenant's combat pump is +1/+1 per {B}, not +1/+0 (USER 2026-12-16, viewer)")
{
    // The shared combat converter used to add only firebreathing_power, so a pumped Nirkana showed as 5/4
    // in the viewer. Two {B} buy two activations: 6/6.
    GameState s = ShBase(0);
    s.phase = Phase::Combat;
    const int nr = ShPut(s, "Nirkana Revenant", 201);
    std::vector<int> atk{ nr };
    ManaPool pool;
    pool.black = 2;
    const int n = ApplyFirebreathing(s, 0, atk, pool);
    CHECK(n == 2);
    CHECK(ShByNum(s, 201)->temp_power_bonus == 2);
    CHECK(ShByNum(s, 201)->temp_tough_bonus == 2);
    CHECK(ShByNum(s, 201)->EffectivePower() == 6);
    CHECK(ShByNum(s, 201)->EffectiveToughness() == 6);
}

TEST_CASE("Swamp doubling: Ghast + Nirkana + Gauntlet on black + Liliana's emblem stack additively; you-only")
{
    GameState s = ShBase(2);
    const int opp_swamp = ShPut(s, "Swamp", 130, 1);
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Nirkana Revenant", 201);
    CHECK(AvailableManaPool(s).Total() == 6);   // two Swamps x (1 + Ghast + Nirkana)
    const int g = ShPut(s, "Gauntlet of Power", 202);
    s.battlefield[static_cast<std::size_t>(g)].chosen_color = static_cast<int8_t>(Color::Black);
    CHECK(LandAuraBonus(s, s.battlefield[0]) == 3);
    CHECK(AvailableManaPool(s).Total() == 8);
    CHECK(AvailableManaPool(s).black == 8);
    // The opponent's Swamp: Gauntlet is symmetric ("its controller"); the Ghast / Nirkana are "you tap".
    CHECK(LandAuraBonus(s, s.battlefield[static_cast<std::size_t>(opp_swamp)]) == 1);
    s.players[0].swamp_bbbb_emblem = true;
    CHECK(LandAuraBonus(s, s.battlefield[0]) == 6);   // +{B}{B}{B} from the emblem on top
    CHECK(AvailableManaPool(s).Total() == 14);
    // One real tap pays a 7-pip cost: the executor/rollout payer credits every bonus inside the tap.
    {
        GameState t = s;
        ManaCost c; c.black = 7;
        CHECK(TapForCostShared(t, c, false, nullptr, true));
        int tapped = 0;
        for (const Permanent& q : t.battlefield) { if (q.controller_index == 0 && q.tapped) { ++tapped; } }
        CHECK(tapped == 1);
    }
    // A Swamp in hand / a land-search pick is priced with every bonus too.
    CHECK(LandTapBonusForDef(s, 0, ShDef("Swamp")).black == 6);
    CHECK(LandTapBonusForDef(s, 1, ShDef("Swamp")).black == 1);
}

TEST_CASE("Extort: one trigger per Ghast per spell; pinned bits pay {W/B} and drain 1; unpinned declines")
{
    GameState s = ShBase(3);
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Crypt Ghast", 201);
    const CardDefinition& ritual = ShDef("Dark Ritual");
    // Unpinned inside the search window: both triggers decline (the base plan).
    {
        GameState t = s;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.scripted_mihail_trigger_ordinal == 2);
        CHECK(t.players[1].life == 20);
        CHECK(t.players[0].life == 20);
    }
    // Pay the second trigger only.
    {
        GameState t = s;
        t.scripted_mihail_pay_choice.Pin(2);
        t.scripted_mihail_pay_choice.bits[1] = 1;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.players[1].life == 19);
        CHECK(t.players[0].life == 21);
    }
    // Pay both.
    {
        GameState t = s;
        t.scripted_mihail_pay_choice.Pin(2);
        t.scripted_mihail_pay_choice.bits[0] = 1;
        t.scripted_mihail_pay_choice.bits[1] = 1;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.players[1].life == 18);
        CHECK(t.players[0].life == 22);
    }
    // 2HG: each opponent (head) loses 1 from the team pool; we gain the 2 lost.
    {
        ShHeadsScope heads(2);
        GameState t = s;
        t.scripted_mihail_pay_choice.Pin(2);
        t.scripted_mihail_pay_choice.bits[0] = 1;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.players[1].life == 18);
        CHECK(t.players[0].life == 22);
    }
    // No mana: a pinned payment cannot be made and drains nothing.
    {
        GameState t = s;
        for (Permanent& q : t.battlefield) { if (q.card.IsLand()) { q.tapped = true; } }
        t.scripted_mihail_pay_choice.Pin(2);
        t.scripted_mihail_pay_choice.bits[0] = 1;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.players[1].life == 20);
    }
    // An opponent's Ghast never triggers on our cast.
    {
        GameState t = ShBase(2);
        ShPut(t, "Crypt Ghast", 300, 1);
        t.scripted_mihail_pay_choice.Pin(1);
        t.scripted_mihail_pay_choice.bits[0] = 1;
        FireOnCastTriggers(t, ritual, 1);
        CHECK(t.scripted_mihail_trigger_ordinal == 0);
        CHECK(t.players[1].life == 20);
    }
}

TEST_CASE("Extort axis: the base declines; the latest-m variants are searched and apply the drain")
{
    GameState s = ShBase(2);
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Dark Ritual", 400));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    bool base = false, paid = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!ShCasts(p, "Dark Ritual")) { continue; }
        if (!p.mihail_pay_choice.IsPinned()) { base = true; continue; }
        REQUIRE(p.mihail_pay_choice.bits.size() == 1);
        if (p.mihail_pay_choice.bits[0] == 1 && !paid)
        {
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(ro.players[1].life == 19);
            CHECK(ro.players[0].life == 21);
            paid = true;
        }
    }
    CHECK(base);
    CHECK(paid);
}

TEST_CASE("Exsanguinate: X drain in 1v1 and 2HG (both worlds' shared helper)")
{
    GameState s = ShBase(0);
    CHECK(DrainEachOpponent(s, 0, 5, "test") == 5);
    CHECK(s.players[1].life == 15);
    CHECK(s.players[0].life == 25);
    CHECK(s.opponent_lost_life_this_turn);
    ShHeadsScope heads(2);
    GameState t = ShBase(0);
    CHECK(DrainEachOpponent(t, 0, 5, "test") == 10);
    CHECK(t.players[1].life == 10);
    CHECK(t.players[0].life == 30);
    CHECK(DrainEachOpponent(t, 0, 0, "test") == 0);
    CHECK(t.players[1].life == 10);
}

TEST_CASE("Exsanguinate: every X 0..max is a searched variant; the rollout drains X; lethal X folds to the smallest")
{
    GameState s = ShBase(4);
    s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    std::set<int> xs;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Exsanguinate") { xs.insert(a.chosen_x); }
    }
    CHECK(xs == std::set<int>{0, 1, 2});
    bool applied = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Exsanguinate" || a.chosen_x != 2) { continue; }
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(ro.players[1].life == 18);
            CHECK(ro.players[0].life == 22);
            applied = true;
        }
        if (applied) { break; }
    }
    CHECK(applied);
    // The lethal fold: at 1 life every X >= 1 wins, so only X = 1 (and the non-lethal X = 0) remain.
    GameState l = s;
    l.players[1].life = 1;
    std::set<int> lx;
    for (const Action& a : TurnSolver::CollectActionsForTest(l, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Exsanguinate") { lx.insert(a.chosen_x); }
    }
    CHECK(lx == std::set<int>{0, 1});
    // Doubled Swamps raise max X: a Ghast makes four Swamps eight mana -> X up to 6.
    GameState d = s;
    ShPut(d, "Crypt Ghast", 200);
    int dmax = -1;
    for (const Action& a : TurnSolver::CollectActionsForTest(d, true))
    {
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Exsanguinate") { dmax = std::max(dmax, a.chosen_x); }
    }
    CHECK(dmax == 6);
}

TEST_CASE("Increasing Ambition: the flashback two-card package -- options, the axis, and the resolution")
{
    GameState s = ShBase(8);
    s.players[0].graveyard.push_back(ShCard("Increasing Ambition", 450));
    ShLibrary(s, {"Exsanguinate", "Exsanguinate", "Diabolic Tutor", "Sol Ring"});
    const CardDefinition& ia = ShDef("Increasing Ambition");
    const auto opts = TutorMultisetOptions(s, 0, ia.params, 2);
    CHECK(opts.size() == 4);   // {E,E}, {E,D}, {E,S}, {D,S}: a name twice only with two copies
    bool has_ee = false;
    for (const auto& o : opts)
    {
        REQUIRE(o.size() == 2);
        if (o[0] == "Exsanguinate" && o[1] == "Exsanguinate") { has_ee = true; }
        CHECK_FALSE((o[0] == "Sol Ring" && o[1] == "Sol Ring"));
    }
    CHECK(has_ee);
    // The axis: one graveyard-cast variant per option (the base = option 0, unpinned).
    std::set<std::string> targets;
    const TurnSolver::Plan* pick = nullptr;
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    for (const TurnSolver::Plan& p : plans)
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromGraveyard || a.card_name.str() != "Increasing Ambition") { continue; }
            targets.insert(a.tutor_target.str());
            const std::vector<std::string> names = revpkg::DecodePackage(a.tutor_target.str());
            if (names.size() == 2 && names[0] != names[1] && pick == nullptr) { pick = &p; }
        }
    }
    CHECK(targets.size() == 4);   // "" + three packages
    REQUIRE(pick != nullptr);
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, *pick, true);
    CHECK(ro.players[0].library.size() == 2);
    CHECK(ro.players[0].hand.size() == 2);
    CHECK(ShCount(ro.players[0].graveyard, "Increasing Ambition") == 0);   // flashback: exiled
    // The shared resolver with an explicit package, and with none (option 0).
    GameState r = s;
    PerformTutorCountFromGraveyard(r, 0, ia, revpkg::EncodePackage(0, {"Diabolic Tutor", "Sol Ring"}));
    CHECK(ShCount(r.players[0].hand, "Diabolic Tutor") == 1);
    CHECK(ShCount(r.players[0].hand, "Sol Ring") == 1);
    CHECK(r.players[0].library.size() == 2);
    GameState u = s;
    PerformTutorCountFromGraveyard(u, 0, ia, std::string{});
    CHECK(u.players[0].hand.size() == 2);
    // One card left: it finds that one.
    GameState one = ShBase(0);
    ShLibrary(one, {"Sol Ring"});
    PerformTutorCountFromGraveyard(one, 0, ia, std::string{});
    CHECK(ShCount(one.players[0].hand, "Sol Ring") == 1);
}

TEST_CASE("Wayfarer's Bauble: {2},{T},sacrifice -- a basic land onto the battlefield tapped")
{
    GameState s = ShBase(2);
    const int bauble = 210;
    ShPut(s, "Wayfarer's Bauble", bauble);
    ShLibrary(s, {"Swamp", "Exsanguinate"});
    bool offered = false;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivatePermAbility && a.card_name.str() == "Wayfarer's Bauble") { offered = true; }
    }
    CHECK(offered);
    bool applied = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!ShCasts(p, "Wayfarer's Bauble", Action::Kind::ActivatePermAbility)) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(ShByNum(ro, bauble) == nullptr);
        CHECK(ShCount(ro.players[0].graveyard, "Wayfarer's Bauble") == 1);
        int swamps = 0, tapped_new = 0;
        for (const Permanent& q : ro.battlefield)
        {
            if (q.controller_index == 0 && q.card.m_name.str() == "Swamp") { ++swamps; }
            if (q.card.m_number == 900) { tapped_new += q.tapped ? 1 : 0; }
        }
        CHECK(swamps == 3);
        CHECK(tapped_new == 1);
        CHECK(ShCount(ro.players[0].library, "Swamp") == 0);
        applied = true;
        break;
    }
    CHECK(applied);
}

TEST_CASE("In Garruk's Wake: destroys every creature and planeswalker we don't control; ours survive")
{
    GameState s = ShBase(0);
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Liliana of the Dark Realms", 201);
    ShPutBear(s, 500000, 1);
    ShPutBear(s, 500001, 1);
    ShPut(s, "Liliana of the Dark Realms", 300, 1);
    ShPut(s, "Swamp", 301, 1);
    ResolveDestroyOppCreaturesPlaneswalkers(s, 0, ShDef("In Garruk's Wake"));
    CHECK(ShByNum(s, 200) != nullptr);
    CHECK(ShByNum(s, 201) != nullptr);
    CHECK(ShByNum(s, 500000) == nullptr);
    CHECK(ShByNum(s, 500001) == nullptr);
    CHECK(ShByNum(s, 300) == nullptr);
    CHECK(ShByNum(s, 301) != nullptr);   // a land is neither
}

TEST_CASE("Shades routing: decks/Shades -> ShadesProvider; Black Drain and Hydras keep theirs")
{
    (void)ShDef("Swamp");
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    const fs::path shades = root / "Shades" / "Shades.cod";
    REQUIRE_MESSAGE(fs::exists(shades), shades.string());
    CHECK(std::string(SelectDecisionProvider(DeckLoader::LoadFromFile(shades)).Name()) == "Shades");
    const std::vector<std::pair<std::string, std::string>> others = {
        { "Black Drain", "BlackDrain" }, { "Hydras", "Hydras" } };
    for (const auto& [folder, name] : others)
    {
        for (const auto& f : fs::directory_iterator(root / folder))
        {
            const std::string ext = f.path().extension().string();
            if (ext != ".cod" && ext != ".txt") { continue; }
            if (f.path().stem().string() != folder) { continue; }
            CHECK_MESSAGE(std::string(SelectDecisionProvider(DeckLoader::LoadFromFile(f.path())).Name()) == name, folder);
        }
    }
    const ShadesProvider prov;
    CHECK(prov.Certificate().state == CertState::NotAssessed);
}

TEST_CASE("Extort x-drain absorption: no extort variant pays a slot at or before the Exsanguinate")
{
    GameState s = ShBase(6);
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    bool ritual_only_paid = false, exs_plain = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const bool exs = ShCasts(p, "Exsanguinate");
        if (exs && !p.mihail_pay_choice.IsPinned()) { exs_plain = true; }
        if (exs && p.mihail_pay_choice.IsPinned())
        {
            // Only a cast AFTER the Exsanguinate may be paid; every paid bit must be past its own slots.
            std::size_t before = 0;
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand) { continue; }
                before += 1;   // one Ghast on the battlefield: one trigger per cast
                if (a.card_name.str() == "Exsanguinate") { break; }
            }
            for (std::size_t b = 0; b < before && b < p.mihail_pay_choice.bits.size(); ++b)
            { CHECK(p.mihail_pay_choice.bits[b] == 0); }
        }
        if (!exs && ShCasts(p, "Dark Ritual") && p.mihail_pay_choice.IsPinned()) { ritual_only_paid = true; }
    }
    CHECK(exs_plain);
    CHECK(ritual_only_paid);   // without an Exsanguinate the plain latest-m fold still pays
}

TEST_CASE("Extort segment fold: at low life a payment before a self loss is expressible")
{
    GameState s = ShBase(4);
    s.own_death_live = true;
    s.players[0].life = 2;
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    std::size_t both_variants = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!ShCasts(p, "Thoughtseize") || !ShCasts(p, "Dark Ritual") || !p.mihail_pay_choice.IsPinned()) { continue; }
        REQUIRE(p.mihail_pay_choice.bits.size() == 2);
        ++both_variants;
    }
    // Either one segment (the Ritual's slot before the Thoughtseize's: counts 1, 2) or two (Thoughtseize first:
    // (1,0), (0,1), (1,1)) -- never fewer than the latest-m pair, per target-player variant.
    CHECK(both_variants >= 2);
}

TEST_CASE("Shades provider: self-target discard only to bin a flashback card; one Exsanguinate per plan")
{
    const ShadesProvider prov;
    {
        GameState s = ShBase(3);
        s.m_provider = &prov;
        ShPut(s, "Crypt Ghast", 399);   // an extort trigger is live, so the cast at the opponent stays (opp-discard fold)
        s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
        s.players[0].hand.push_back(ShCard("Exsanguinate", 401));
        ShLibrary(s, {"Swamp", "Swamp"});
        bool any = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            {
                if (a.card_name.str() != "Thoughtseize") { continue; }
                any = true;
                CHECK(a.player_target == 1);   // no flashback card in hand: never at ourselves
            }
        }
        CHECK(any);
    }
    {
        GameState s = ShBase(3);
        s.m_provider = &prov;
        s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
        s.players[0].hand.push_back(ShCard("Exsanguinate", 401));
        s.players[0].hand.push_back(ShCard("Increasing Ambition", 402));
        ShLibrary(s, {"Swamp", "Swamp"});
        bool self_amb = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            {
                if (a.card_name.str() != "Thoughtseize" || a.player_target != 0) { continue; }
                CHECK(a.tutor_target.str() == "Increasing Ambition");
                self_amb = true;
            }
        }
        CHECK(self_amb);
    }
    {
        GameState s = ShBase(8);
        s.m_provider = &prov;
        s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
        s.players[0].hand.push_back(ShCard("Exsanguinate", 401));
        ShLibrary(s, {"Swamp", "Swamp"});
        bool single = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            int n = 0;
            for (const Action& a : p.actions) { if (a.card_name.str() == "Exsanguinate") { ++n; } }
            CHECK(n <= 1);   // every two-copy plan has its single-copy X = a + b + 2 sibling in the list
            if (n == 1) { single = true; }
        }
        CHECK(single);
    }
}

TEST_CASE("Extort affordability bound: no variant pays more triggers than the plan leaves mana for")
{
    // One Swamp under a Crypt Ghast taps for {B}{B}. Two Thoughtseizes spend both: that plan has two extort slots
    // but no spare mana, so it gets NO paying variant (a pinned payment would decline: the identity fold). One
    // Thoughtseize leaves {B}: its single slot is still a searched variant.
    GameState s = ShBase(1);
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Thoughtseize", 401));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    bool two_pinned = false, one_pinned = false, two_seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int n = 0;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Thoughtseize") { ++n; } }
        if (n == 2) { two_seen = true; if (p.mihail_pay_choice.IsPinned()) { two_pinned = true; } }
        if (n == 1 && p.mihail_pay_choice.IsPinned()) { one_pinned = true; }
    }
    CHECK(two_seen);
    CHECK_FALSE(two_pinned);
    CHECK(one_pinned);
}

TEST_CASE("Extort spare fold (Shades provider): one pay-when-spare variant; a tutor plan keeps the latest-m fan")
{
    const ShadesPreRules prov;   // the USER's rules of 2026-12-17 off: this tests the fold below them
    GameState s = ShBase(4);
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    s.players[0].hand.push_back(ShCard("Diabolic Tutor", 402));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    int spare = 0, pinned_plain = 0, pinned_tutor = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const bool tutor = ShCasts(p, "Diabolic Tutor");
        const bool plain = !tutor && ShCasts(p, "Thoughtseize") && ShCasts(p, "Dark Ritual");
        if (p.mihail_pay_choice.PaySpare() && !p.mihail_pay_choice.IsPinned())
        {
            CHECK_FALSE(tutor);   // a hand entry mid-line keeps the fan
            if (plain)
            {
                ++spare;
                GameState ro = s;
                TurnSolver::ApplyPlan(ro, p, true);
                CHECK(ro.players[1].life < 20);   // the spare variant really pays (8+ mana, 2 triggers)
            }
        }
        if (p.mihail_pay_choice.IsPinned()) { if (plain) { ++pinned_plain; } if (tutor) { ++pinned_tutor; } }
    }
    CHECK(spare >= 1);
    CHECK(pinned_plain == 0);
    CHECK(pinned_tutor >= 1);
}

// The extort wave's seam (TurnSolver.cpp, SubdecisionAxesUnderBudgetForTest): the sub-decision axes under a decision root
// whose budget is `budget`, with MTG_EXTORT_WAVE forced on (wave=1) or off (0).
extern std::vector<TurnSolver::Plan> SubdecisionAxesUnderBudgetForTest(const GameState& state, bool is_pre_combat,
                                                                       std::vector<TurnSolver::Plan> plans,
                                                                       SearchBudget* budget, int wave);

TEST_CASE("Extort wave: rank-major, billed per variant, rank >= 2 only while the budget is unspent; inert when unbound")
{
    // Two Ghasts: each cast fires two triggers, so a Tutor + Thoughtseize + Ritual line has six slots in one segment
    // (no reachable own death) and variants paying 1..6. Diabolic Tutor is a mid-line hand entry, so the Shades spare
    // fold leaves those plans their full latest-m fan; the tutor-free plans get one spare variant each.
    const ShadesPreRules prov;   // the USER's rules of 2026-12-17 off: this tests the fold below them
    GameState s = ShBase(6);
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Crypt Ghast", 201);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    s.players[0].hand.push_back(ShCard("Diabolic Tutor", 402));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp", "Swamp"});
    std::vector<TurnSolver::Plan> base;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!p.mihail_pay_choice.IsPinned() && !p.mihail_pay_choice.PaySpare()) { base.push_back(p); }
    }
    REQUIRE(!base.empty());
    auto paid = [](const TurnSolver::Plan& p)
    {
        std::size_t n = 0;
        for (std::size_t b = 0; b < p.mihail_pay_choice.bits.size(); ++b) { n += p.mihail_pay_choice.bits[b] ? 1 : 0; }
        return n;
    };
    // The pinned-variant histogram by rank (paid count), and the extort-axis output as a comparable sequence.
    auto hist = [&](const std::vector<TurnSolver::Plan>& v)
    {
        std::vector<std::size_t> h(16, 0);
        for (const TurnSolver::Plan& p : v) { if (p.mihail_pay_choice.IsPinned()) { ++h[std::min<std::size_t>(paid(p), 15)]; } }
        return h;
    };
    auto pins = [&](const std::vector<TurnSolver::Plan>& v)
    {
        std::vector<std::string> out;
        for (const TurnSolver::Plan& p : v)
        {
            std::string k = std::to_string(p.actions.size()) + (p.mihail_pay_choice.PaySpare() ? "s" : "") + ":";
            for (std::size_t b = 0; b < p.mihail_pay_choice.bits.size(); ++b) { k += p.mihail_pay_choice.bits[b] ? '1' : '0'; }
            out.push_back(std::move(k));
        }
        return out;
    };
    const std::vector<TurnSolver::Plan> off = SubdecisionAxesUnderBudgetForTest(s, true, base, nullptr, 0);
    const std::vector<std::size_t> h_off = hist(off);
    REQUIRE(h_off[1] >= 1);
    REQUIRE(h_off[2] >= 1);
    REQUIRE(h_off[3] >= 1);   // the six-slot tutor fan reaches rank 3+
    std::size_t n_spare = 0;
    for (const TurnSolver::Plan& p : off) { if (p.mihail_pay_choice.PaySpare() && !p.mihail_pay_choice.IsPinned()) { ++n_spare; } }
    std::size_t n_pinned = 0;
    for (std::size_t r = 0; r < h_off.size(); ++r) { n_pinned += h_off[r]; }

    SUBCASE("unlimited budget: inert (the wave reads no budget, bills nothing)")
    {
        const std::vector<TurnSolver::Plan> on = SubdecisionAxesUnderBudgetForTest(s, true, base, nullptr, 1);
        CHECK(pins(on) == pins(off));
    }
    SUBCASE("a budget the list does not bind: the same list, billed one unit per admitted variant")
    {
        SearchBudget big(1000000000LL);
        TurnSolver::ClearPerGameCaches();
        const std::vector<TurnSolver::Plan> on = SubdecisionAxesUnderBudgetForTest(s, true, base, &big, 1);
        CHECK(pins(on) == pins(off));
        CHECK(big.Used() >= static_cast<long long>(n_pinned + n_spare));
        SearchBudget big0(1000000000LL);
        TurnSolver::ClearPerGameCaches();
        const std::vector<TurnSolver::Plan> wave_off = SubdecisionAxesUnderBudgetForTest(s, true, base, &big0, 0);
        SearchBudget big1(1000000000LL);
        TurnSolver::ClearPerGameCaches();
        (void)SubdecisionAxesUnderBudgetForTest(s, true, base, &big1, 1);
        CHECK(pins(wave_off) == pins(off));
        // At least one unit per surviving variant (variants the axes build and a later filter drops are billed too).
        CHECK(big.Used() - big0.Used() >= static_cast<long long>(n_pinned + n_spare));
        CHECK(big1.Used() == big.Used());   // deterministic
    }
    SUBCASE("a spent budget: the base and every one-payment variant stay; rank >= 2 waits")
    {
        SearchBudget spent(10);
        spent.Consume(10);
        const std::vector<TurnSolver::Plan> on = SubdecisionAxesUnderBudgetForTest(s, true, base, &spent, 1);
        const std::vector<std::size_t> h = hist(on);
        CHECK(h[1] == h_off[1]);
        for (std::size_t r = 2; r < h.size(); ++r) { CHECK(h[r] == 0); }
        std::size_t spare = 0;
        for (const TurnSolver::Plan& p : on) { if (p.mihail_pay_choice.PaySpare() && !p.mihail_pay_choice.IsPinned()) { ++spare; } }
        CHECK(spare == n_spare);
        CHECK(on.size() == off.size() - (n_pinned - h_off[1]));   // only rank >= 2 variants are missing
    }
    SUBCASE("a budget that runs out mid-list: the admitted ranks are a rank-major prefix, monotone in the budget")
    {
        // Sweep the limit: every result is a rank-major prefix of the unbound histogram (ranks below R whole, rank R
        // partial, nothing above), a larger budget never admits less, and some limit cuts inside a wave >= 2.
        std::vector<std::size_t> prev(16, 0);
        bool partial = false, full = false;
        for (long long L = 1; L <= 400 && !full; ++L)
        {
            SearchBudget b(L);
            TurnSolver::ClearPerGameCaches();
            const std::vector<std::size_t> h = hist(SubdecisionAxesUnderBudgetForTest(s, true, base, &b, 1));
            CHECK(h[1] == h_off[1]);
            std::size_t R = 1;   // the first rank not fully admitted
            while (R < h.size() && h[R] == h_off[R]) { ++R; }
            for (std::size_t r = R + 1; r < h.size(); ++r) { CHECK(h[r] == 0); }
            for (std::size_t r = 0; r < h.size(); ++r) { CHECK(h[r] >= prev[r]); }
            if (R >= 2 && R < h.size() && h != h_off) { partial = true; }
            full = h == h_off;
            prev = h;
        }
        CHECK(partial);
        CHECK(full);   // a large enough budget reaches every rank
    }
}

namespace
{
std::vector<std::string> ShTutorTargets(const GameState& s, const char* tutor)
{
    std::vector<std::string> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() != tutor) { continue; }
            const std::string t = a.tutor_target.str();
            if (std::find(out.begin(), out.end(), t) == out.end()) { out.push_back(t); }
        }
    }
    return out;
}
bool ShTutorTargetsWithin(const std::vector<std::string>& targets, const std::set<std::string>& allowed)
{
    for (const std::string& t : targets)
    {
        if (t.empty()) { continue; }   // the unpinned base: the provider's front
        for (const std::string& nm : revpkg::DecodePackage(t).empty() ? std::vector<std::string>{t}
                                                                      : revpkg::DecodePackage(t))
        { if (allowed.count(nm) == 0) { return false; } }
    }
    return true;
}
}   // namespace

TEST_CASE("Shades tutor prune: Diabolic Tutor / Increasing Ambition fetch Exsanguinate, Nirkana, Crypt Ghast only")
{
    const ShadesPreRules prov;   // the USER's rules of 2026-12-17 off: this tests the fold below them
    const std::set<std::string> allowed = {"Exsanguinate", "Nirkana Revenant", "Crypt Ghast"};
    // RESTRICTED + ORDERED: Exsanguinate, then Nirkana before Crypt Ghast, whatever the library order.
    {
        GameState s = ShBase(8);
        s.m_provider = &prov;
        ShLibrary(s, {"Gauntlet of Power", "Crypt Ghast", "Liliana of the Dark Realms", "Sol Ring", "Nirkana Revenant",
                      "Exsanguinate", "Swamp"});
        const std::vector<std::string> c = prov.TutorCandidates(s, 0, ShDef("Diabolic Tutor").params);
        REQUIRE(c.size() == 3);
        CHECK(c[0] == "Exsanguinate");
        CHECK(c[1] == "Nirkana Revenant");
        CHECK(c[2] == "Crypt Ghast");
        CHECK(prov.TutorCandidates(s, 0, ShDef("Increasing Ambition").params) == c);
        // Applied where the variants are BUILT: the hand tutor's axis is an INDEX pin (Plan::tutor_choice) into this
        // ranked list, sized off it -- the base (the front, Exsanguinate) plus one variant per further name, 1..2.
        s.players[0].hand.push_back(ShCard("Diabolic Tutor", 400));
        std::set<int> dt;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Diabolic Tutor") { dt.insert(p.tutor_choice); break; } }
        }
        CHECK(dt.size() == 3);
        CHECK(*dt.rbegin() == 2);   // never an index past the restricted list
        // The flashback package: every multiset over the restricted names only.
        const auto opts = TutorMultisetOptions(s, 0, ShDef("Increasing Ambition").params, 2);
        CHECK(opts.size() == 3);   // {E,N}, {E,G}, {N,G}: one copy each
        for (const auto& o : opts) { for (const std::string& nm : o) { CHECK(allowed.count(nm) == 1); } }
        GameState g = s;
        g.players[0].hand.clear();
        g.players[0].graveyard.push_back(ShCard("Increasing Ambition", 450));
        const std::vector<std::string> pk = ShTutorTargets(g, "Increasing Ambition");
        CHECK(ShTutorTargetsWithin(pk, allowed));
        CHECK(pk.size() == 3);   // "" (option 0) + options 1, 2
    }
    // FALLBACK, hand tutor: none of the three in the library -> the unrestricted list (never uncastable).
    {
        GameState s = ShBase(8);
        s.m_provider = &prov;
        ShLibrary(s, {"Gauntlet of Power", "Liliana of the Dark Realms", "Sol Ring"});
        const std::vector<std::string> c = prov.TutorCandidates(s, 0, ShDef("Diabolic Tutor").params);
        CHECK(c.size() == 3);
        CHECK(std::find(c.begin(), c.end(), "Gauntlet of Power") != c.end());
        CHECK(std::find(c.begin(), c.end(), "Liliana of the Dark Realms") != c.end());
    }
    // FALLBACK, package: one restricted copy, a fetch of two -> restricted first, then every other name, so a full
    // two-card package exists; the hand tutor with the same library keeps the restriction (one copy is enough).
    {
        GameState s = ShBase(8);
        s.m_provider = &prov;
        ShLibrary(s, {"Sol Ring", "Exsanguinate", "Gauntlet of Power"});
        std::vector<std::string> c;
        {
            const int saved = tutorpin::t_fetch_count;
            tutorpin::t_fetch_count = 2;   // as inside TutorMultisetOptions (the flashback package finds two)
            c = prov.TutorCandidates(s, 0, ShDef("Increasing Ambition").params);
            tutorpin::t_fetch_count = saved;
        }
        REQUIRE(c.size() == 3);
        // A HAND-cast Increasing Ambition finds one card: the restriction holds, like Diabolic Tutor's.
        CHECK(prov.TutorCandidates(s, 0, ShDef("Increasing Ambition").params) == std::vector<std::string>{ "Exsanguinate" });
        CHECK(c[0] == "Exsanguinate");
        CHECK_FALSE(TutorMultisetOptions(s, 0, ShDef("Increasing Ambition").params, 2).empty());
        const std::vector<std::string> d = prov.TutorCandidates(s, 0, ShDef("Diabolic Tutor").params);
        REQUIRE(d.size() == 1);
        CHECK(d[0] == "Exsanguinate");
    }
}

TEST_CASE("Shades Liliana: entry-turn -3 only where it could be lethal; the idle pass is always offered")
{
    const ShadesProvider prov;
    const CardDefinition& lil = ShDef("Liliana of the Dark Realms");
    int minus3 = -1;
    for (int i = 0; i < static_cast<int>(lil.params.loyalty_abilities.size()); ++i)
    { if (lil.params.loyalty_abilities[static_cast<std::size_t>(i)].effect == "swamps_pump_or_shrink_target") { minus3 = i; } }
    REQUIRE(minus3 >= 0);
    auto scan = [&](const GameState& s, bool pre, bool& any_m3, bool& any_lil, bool& idle)
    {
        any_m3 = any_lil = false;
        // The pass is appended by the hosts, never by the enumerator (IdlePassWithAxes: element 0 is the pass).
        idle = !TurnSolver::IdlePassWithAxes(s).empty() && TurnSolver::IdlePassWithAxes(s)[0].actions.empty();
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, pre))
        {
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::ActivateLoyalty) { continue; }
                any_lil = true;
                if (a.loyalty_ability == minus3) { any_m3 = true; }
            }
        }
    };
    auto board = [&](bool lil_new, bool bear_new)
    {
        GameState s = ShBase(5);
        s.m_provider = &prov;
        ShLibrary(s, {"Swamp", "Swamp", "Sol Ring"});
        const int li = ShPut(s, "Liliana of the Dark Realms", 300);
        s.battlefield[static_cast<std::size_t>(li)].entered_this_turn = lil_new;
        const int bi = ShPutBear(s, 301, 0);
        s.battlefield[static_cast<std::size_t>(bi)].entered_this_turn = bear_new;
        return s;
    };
    bool m3 = false, any = false, idle = false;
    // Entry turn, an attacker, combat ahead: the -3 could be lethal -> kept.
    scan(board(true, false), true, m3, any, idle);
    CHECK(m3); CHECK(any); CHECK(idle);
    // Entry turn, the only creature entered this turn (no haste): the -3 cannot add damage -> pruned; +1 stays.
    scan(board(true, true), true, m3, any, idle);
    CHECK_FALSE(m3); CHECK(any); CHECK(idle);
    // Entry turn, after combat: pruned.
    scan(board(true, false), false, m3, any, idle);
    CHECK_FALSE(m3); CHECK(any); CHECK(idle);
    // A later turn, after combat: the -3 fold (MTG_SHADES_LILIANA_M3_FOLD) -- no -3 can add damage; the +1 stays.
    scan(board(false, false), false, m3, any, idle);
    CHECK_FALSE(m3); CHECK(any); CHECK(idle);
    // A later turn, before combat: only +X/+X on the creature that can attack (never -X/-X on our own, never a pump
    // on a creature that entered this turn).
    {
        GameState s = board(false, false);
        ShPutBear(s, 302, 0);
        s.battlefield.back().entered_this_turn = true;
        std::set<std::pair<int, int>> m3s;   // (target, mode)
        const std::vector<TurnSolver::Plan> pass = TurnSolver::IdlePassWithAxes(s);
        const bool saw_idle = !pass.empty() && pass[0].actions.empty();
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::ActivateLoyalty && a.loyalty_ability == minus3) { m3s.insert({a.enchant_target, a.chosen_x}); } }
        }
        CHECK(saw_idle);
        CHECK(m3s.size() == 1);
        CHECK(m3s.count({301, 1}) == 1);
    }
}

TEST_CASE("Shades Liliana: the end-of-turn fold turns an idle Liliana into her +1; activated or Generic: no change")
{
    const ShadesProvider prov;
    auto make = [&](const DecisionProvider* pv, bool activated)
    {
        GameState s = ShBase(5);
        s.m_provider = pv;
        ShLibrary(s, {"Swamp", "Sol Ring"});
        const int li = ShPut(s, "Liliana of the Dark Realms", 300);
        s.battlefield[static_cast<std::size_t>(li)].loyalty_activated_this_turn = activated;
        return s;
    };
    {
        GameState s = make(&prov, false);
        PerformEndOfTurnLoyaltyFold(s);
        const Permanent* l = ShByNum(s, 300);
        REQUIRE(l != nullptr);
        CHECK(l->loyalty == 4);
        CHECK(l->loyalty_activated_this_turn);
        CHECK(ShCount(s.players[0].hand, "Swamp") == 1);
        CHECK(ShCount(s.players[0].library, "Swamp") == 0);
    }
    {
        GameState s = make(&prov, true);
        PerformEndOfTurnLoyaltyFold(s);
        CHECK(ShByNum(s, 300)->loyalty == 3);
        CHECK(s.players[0].hand.empty());
    }
    {
        const GenericProvider gen;
        GameState s = make(&gen, false);
        PerformEndOfTurnLoyaltyFold(s);
        CHECK(ShByNum(s, 300)->loyalty == 3);
        CHECK(s.players[0].hand.empty());
    }
    // The rollout's end step applies it too (the lockstep twin of GameEngine::EndStep).
    {
        GameState s = make(&prov, false);
        s.phase = Phase::PostCombatMain;
        TurnSolver::SimulateEndAndStartNextTurnForTest(s);
        const Permanent* l = ShByNum(s, 300);
        REQUIRE(l != nullptr);
        CHECK(l->loyalty == 4);
    }
}

TEST_CASE("Shades Gauntlet colour fold: black only while the list proves no other colour matters; a non-black card opens the fan")
{
    const ShadesProvider prov;
    const CardDefinition& g = ShDef("Gauntlet of Power");
    const int black = static_cast<int>(Color::Black) + 1;
    {
        GameState s = ShBase(5);
        s.m_provider = &prov;
        ShLibrary(s, {"Crypt Ghast", "Nirkana Revenant", "Swamp", "Myriad Landscape", "Sol Ring"});
        CHECK(GenericProvider().EtbChoiceCandidates(s, 0, g).size() == 5);   // the fan the fold removes
        CHECK(prov.EtbChoiceCandidates(s, 0, g) == std::vector<int>{ black });
        // Applied where the variants are built: every Gauntlet cast in the plan list is pinned black.
        s.players[0].hand.push_back(ShCard("Gauntlet of Power", 410));
        int casts = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != "Gauntlet of Power") { continue; }
                ++casts;
                CHECK((a.chosen_x == black || a.chosen_x == 0));   // 0: the enumeration ran outside the decision space
            }
        }
        CHECK(casts >= 1);
    }
    // The proof is re-checked: a non-black basic land or a coloured non-black creature card anywhere -> the full fan.
    for (const char* breaker : {"Forest", "Llanowar Elves"})
    {
        GameState s = ShBase(5);
        s.m_provider = &prov;
        ShLibrary(s, {"Crypt Ghast", breaker});
        CHECK(prov.EtbChoiceCandidates(s, 0, g).size() == 5);
    }
}

TEST_CASE("Shades opponent-discard fold: Thoughtseize / Hymn at the opponent only with a Crypt Ghast in play at the cast")
{
    // USER 2026-12-17: "They are only castable with the Ghast prune in Goldfishing." The root hook keeps the variant
    // while a Ghast is ours or in hand; the plan list then keeps a discard-at-opponent plan only if a Ghast is in play
    // at the root or the same plan casts one (the cast-time state).
    const ShadesProvider prov;
    const CardDefinition& ts = ShDef("Thoughtseize");
    const CardDefinition& hy = ShDef("Hymn to Tourach");
    auto at_opp = [&](const GameState& s)
    {
        int n = 0;
        for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
        {
            if (a.kind == Action::Kind::CastFromHand && a.player_target == 1
                && (a.card_name.str() == "Thoughtseize" || a.card_name.str() == "Hymn to Tourach")) { ++n; }
        }
        return n;
    };
    auto base = [&](int swamps = 4)
    {
        GameState s = ShBase(swamps);
        s.m_provider = &prov;
        s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
        s.players[0].hand.push_back(ShCard("Hymn to Tourach", 401));
        ShLibrary(s, {"Swamp", "Crypt Ghast", "Sol Ring"});
        return s;
    };
    {   // nothing can extort this turn: dominated by not casting -> neither is offered at the opponent
        GameState s = base();
        CHECK_FALSE(prov.OffersDiscardSpellTarget(s, ts, true));
        CHECK_FALSE(prov.OffersDiscardSpellTarget(s, hy, true));
        CHECK(at_opp(s) == 0);
        CHECK(GenericProvider().OffersDiscardSpellTarget(s, ts, true));   // the shape the fold removes
    }
    {   // a Crypt Ghast on the battlefield: offered, and the plan list keeps the plans
        GameState s = base();
        ShPut(s, "Crypt Ghast", 300);
        CHECK(prov.OffersDiscardSpellTarget(s, ts, true));
        CHECK(at_opp(s) == 2);
        bool seize = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.card_name.str() == "Thoughtseize" && a.player_target == 1) { seize = true; } }
        }
        CHECK(seize);
    }
    {   // a Ghast in HAND: the root offers the variant; only plans that also cast the Ghast keep it, and
        // "cast Ghast, then Thoughtseize" in the same main stays findable
        GameState s = base(5);
        s.players[0].hand.push_back(ShCard("Crypt Ghast", 402));
        CHECK(prov.OffersDiscardSpellTarget(s, hy, true));
        CHECK(at_opp(s) == 2);
        bool both = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            bool disc = false;
            for (const Action& a : p.actions)
            {
                if ((a.card_name.str() == "Thoughtseize" || a.card_name.str() == "Hymn to Tourach") && a.player_target == 1)
                { disc = true; }
            }
            if (!disc) { continue; }
            CHECK(ShCasts(p, "Crypt Ghast"));
            if (ShCasts(p, "Crypt Ghast") && ShCasts(p, "Thoughtseize")) { both = true; }
        }
        CHECK(both);
    }
    {   // a tutor that could find a Ghast: folded at this root (the Ghast is cast only in the tutor's continuation,
        // whose enumeration asks again with the Ghast in hand)
        GameState s = base();
        s.players[0].hand.push_back(ShCard("Diabolic Tutor", 403));
        CHECK_FALSE(prov.OffersDiscardSpellTarget(s, ts, true));
        GameState g = base();
        g.players[0].graveyard.push_back(ShCard("Increasing Ambition", 404));
        CHECK_FALSE(prov.OffersDiscardSpellTarget(g, ts, true));
    }
}

TEST_CASE("Shades single-Exsanguinate fold: the life guard counts the plan's own life costs, not 3 per action")
{
    // At 3 life with own death live, the old "3 per action" bound (two casts: 6 >= 3) skipped every two-copy plan.
    // Neither cast costs life, so each double is dominated by its X = a + b + 2 single (2026-12-16, Stage 5f part 7).
    const ShadesProvider prov;
    GameState s = ShBase(8);
    s.m_provider = &prov;
    s.own_death_live = true;
    s.players[0].life = 3;
    s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
    s.players[0].hand.push_back(ShCard("Exsanguinate", 401));
    ShLibrary(s, {"Swamp", "Swamp"});
    bool single = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int n = 0;
        for (const Action& a : p.actions) { if (a.card_name.str() == "Exsanguinate") { ++n; } }
        CHECK(n <= 1);
        if (n == 1) { single = true; }
    }
    CHECK(single);
}

TEST_CASE("Shades always-land: pre-combat with the drop open every non-idle plan plays the land, unless Liliana or a tutor can bring a better one")
{
    const ShadesProvider prov;
    auto plans_without_land = [](GameState& s)
    {
        int n = 0, all = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            ++all;
            if (p.land_to_play.empty() && !p.actions.empty()) { ++n; }
        }
        CHECK(all > 0);
        return n;
    };
    auto base = [&](bool targets_left = true)
    {
        GameState s = ShBase(3);
        s.m_provider = &prov;
        s.players[0].lands_played_this_turn = 0;
        s.players[0].hand.push_back(ShCard("Myriad Landscape", 400));
        s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
        s.players[0].hand.push_back(ShCard("Crypt Ghast", 402));
        if (targets_left) { ShLibrary(s, {"Swamp", "Swamp", "Exsanguinate", "Crypt Ghast"}); }
        else { ShLibrary(s, {"Swamp", "Swamp", "Swamp"}); }   // no restricted tutor target left
        return s;
    };
    {
        GameState s = base();
        CHECK(plans_without_land(s) == 0);
    }
    {
        GameState s = base();
        s.players[0].hand.push_back(ShCard("Liliana of the Dark Realms", 403));   // her +1 can bring an untapped Swamp
        CHECK(plans_without_land(s) > 0);
    }
    {
        GameState s = base(false);
        s.players[0].hand.push_back(ShCard("Diabolic Tutor", 403));
        CHECK(plans_without_land(s) > 0);
    }
}

TEST_CASE("Shades always-land, Swamp in hand: Liliana no longer keeps the no-land plans (MTG_SHADES_ALWAYS_LAND_SWAMP)")
{
    // Liliana's +1 can only bring a basic Swamp, so with a basic Swamp already in hand the drop has nothing better to
    // wait for: every non-idle plan plays a land. Fails with MTG_SHADES_ALWAYS_LAND_SWAMP=0 (the Liliana clause then
    // keeps the no-land plans, as in the test above).
    const ShadesProvider prov;
    auto plans_without_land = [](GameState& s)
    {
        int n = 0, all = 0, idle = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            ++all;
            if (p.land_to_play.empty() && !p.actions.empty()) { ++n; }
            if (p.land_to_play.empty() && p.actions.empty()) { ++idle; }
        }
        CHECK(all > 0);
        return n;
    };
    auto base = [&](bool liliana_on_battlefield)
    {
        GameState s = ShBase(4);
        s.m_provider = &prov;
        s.players[0].lands_played_this_turn = 0;
        s.players[0].hand.push_back(ShCard("Swamp", 400));
        s.players[0].hand.push_back(ShCard("Myriad Landscape", 401));
        s.players[0].hand.push_back(ShCard("Wayfarer's Bauble", 402));
        if (liliana_on_battlefield) { ShPut(s, "Liliana of the Dark Realms", 404); }
        else { s.players[0].hand.push_back(ShCard("Liliana of the Dark Realms", 403)); }
        ShLibrary(s, {"Swamp", "Swamp", "Exsanguinate", "Crypt Ghast"});
        return s;
    };
    {
        GameState s = base(false);
        CHECK(plans_without_land(s) == 0);
    }
    {
        GameState s = base(true);
        CHECK(plans_without_land(s) == 0);
    }
    {
        // No basic Swamp in hand (only the Myriad): Liliana's +1 can still bring a better land, so the deferral stays.
        GameState s = base(false);
        auto& h = s.players[0].hand;
        h.erase(std::remove_if(h.begin(), h.end(), [](const Card& c) { return c.m_name == "Swamp"; }), h.end());
        CHECK(plans_without_land(s) > 0);
    }
}

TEST_CASE("Shades Myriad max: a Swamp-only land search keeps its leading maximal picks; any other shape keeps the fan")
{
    const ShadesProvider prov;
    GameState s = ShBase(3);
    s.m_provider = &prov;
    ShDef("Swamp");
    const std::vector<std::vector<std::string>> sorted = { {"Swamp", "Swamp"}, {"Swamp"}, {} };
    CHECK(prov.LandSearchPickWidth(s, 0, 2, 0, true, true, 0, sorted) == 1);
    const std::vector<std::vector<std::string>> unsorted = { {"Swamp"}, {"Swamp", "Swamp"}, {} };
    CHECK(prov.LandSearchPickWidth(s, 0, 2, 0, true, true, 0, unsorted) == 3);
    const std::vector<std::vector<std::string>> one = { {"Swamp"} };
    CHECK(prov.LandSearchPickWidth(s, 0, 1, 0, true, false, 0, one) == 1);
    CHECK(prov.LandSearchPickWidth(s, 0, 2, 1, true, true, 0, sorted) == 3);   // a to-hand pick: untouched
}

TEST_CASE("Shades max-X fold: an Exsanguinate plan keeps only its largest X unless a continuation could use the mana")
{
    // 2026-12-17 (USER ruling 3, "this seems too slow"): X = a is dominated by its X = a + 1 sibling when the mana kept
    // has no use the drain does not match. No hand entry: only the largest X of each plan survives.
    const ShadesProvider prov;
    auto xs_of = [](const GameState& s, bool with_tutor)
    {
        std::set<int> xs;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (ShCasts(p, "Diabolic Tutor") != with_tutor) { continue; }
            for (const Action& a : p.actions)
            { if (a.card_name.str() == "Exsanguinate") { xs.insert(a.chosen_x); } }
        }
        return xs;
    };
    {
        GameState s = ShBase(6);
        s.m_provider = &prov;
        s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
        ShLibrary(s, {"Swamp", "Swamp"});
        const std::set<int> xs = xs_of(s, false);
        REQUIRE(!xs.empty());
        CHECK(xs.size() == 1);
        CHECK(*xs.begin() == 4);   // six Swamps: {X}{B}{B} with X = 4
    }
    {   // a Diabolic Tutor in the plan: its continuation may cast the found card (Nirkana Revenant, 6) with the mana
        // the drain leaves, so the smaller X stay (the sound fold alone; the USER's X-always-max rule pinned off)
        const ShadesPreRules pre;
        GameState s = ShBase(12);
        s.m_provider = &pre;
        s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
        s.players[0].hand.push_back(ShCard("Diabolic Tutor", 401));
        ShLibrary(s, {"Swamp", "Nirkana Revenant", "Crypt Ghast", "Exsanguinate"});
        const std::set<int> xs = xs_of(s, true);
        CHECK(xs.size() > 1);
        CHECK(xs.count(0) == 1);
    }
}

// ---- THE USER's RULES OF 2026-12-17 (DecisionProviders.cpp "ShadesProvider: the USER's rules of 2026-12-17"). Each case
// below FAILS with its flag at 0 (MTG_SHADES_X_ALWAYS_MAX, _EXTORT_EXCESS, _LILIANA_LETHAL_ONLY, _TUTOR_LETHAL).

TEST_CASE("Shades USER rule XM: a cast Exsanguinate always takes its largest X, a tutor plan's too")
{
    const ShadesProvider prov;
    GameState s = ShBase(12);
    s.m_provider = &prov;
    s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
    s.players[0].hand.push_back(ShCard("Diabolic Tutor", 401));
    ShLibrary(s, {"Swamp", "Nirkana Revenant", "Crypt Ghast", "Exsanguinate"});
    std::set<int> with_tutor, alone;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() != "Exsanguinate") { continue; }
            (ShCasts(p, "Diabolic Tutor") ? with_tutor : alone).insert(a.chosen_x);
        }
    }
    CHECK(with_tutor == std::set<int>{ 6 });   // 12 - 4 (the tutor) - 2
    CHECK(alone == std::set<int>{ 10 });
}

TEST_CASE("Shades USER rule NP: Nirkana Revenant's {B} pump is never a searched main-phase action")
{
    const ShadesProvider prov;
    GameState s = ShBase(6);
    s.m_provider = &prov;
    ShPut(s, "Nirkana Revenant", 200);
    s.players[0].hand.push_back(ShCard("Dark Ritual", 400));
    ShLibrary(s, {"Swamp", "Swamp"});
    int plans = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        ++plans;
        for (const Action& a : p.actions) { CHECK(a.kind != Action::Kind::ActivatePump); }
    }
    CHECK(plans > 0);
}

TEST_CASE("Shades USER rule EX: one extort variant per plan, paying only mana the plan and its tutor fetch leave unspent")
{
    const ShadesProvider prov;
    GameState s = ShBase(4);   // four Swamps under a Ghast: 8 mana
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    s.players[0].hand.push_back(ShCard("Diabolic Tutor", 402));
    ShLibrary(s, {"Swamp", "Nirkana Revenant", "Crypt Ghast", "Exsanguinate"});
    int per_fetch = -1;
    REQUIRE(prov.ExtortExcessOnly(s, &per_fetch));
    CHECK(per_fetch == 6);   // the largest non-Exsanguinate find the tutor rule can offer here (Nirkana Revenant)
    int spare = 0, tutor_only = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        CHECK_FALSE(p.mihail_pay_choice.IsPinned());   // no fan
        bool cast = false;
        for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand) { cast = true; } }
        if (!cast) { continue; }
        CHECK(p.mihail_pay_choice.PaySpare());          // no decline-all base
        ++spare;
        const bool tutor = ShCasts(p, "Diabolic Tutor");
        if (tutor) { CHECK(p.mihail_pay_choice.SpareReserve().generic + p.mihail_pay_choice.SoftHoldSum() >= 6); }
        if (!tutor && ShCasts(p, "Thoughtseize") && ShCasts(p, "Dark Ritual"))
        {
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(ro.players[1].life < 20);   // spare mana pays
        }
        if (tutor && p.actions.size() == 1)
        {
            ++tutor_only;
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(ro.players[1].life == 20);   // 4 left after the tutor < the 6 held for the fetched Nirkana
        }
    }
    CHECK(spare > 0);
    CHECK(tutor_only > 0);
}

TEST_CASE("Shades USER rule LL: Liliana's -3 only where it could be lethal, every turn; +1 always, -6 at loyalty 6")
{
    const ShadesProvider prov;
    const CardDefinition& lil = ShDef("Liliana of the Dark Realms");
    int plus1 = -1, minus3 = -1, minus6 = -1;
    for (int i = 0; i < static_cast<int>(lil.params.loyalty_abilities.size()); ++i)
    {
        const std::string& e = lil.params.loyalty_abilities[static_cast<std::size_t>(i)].effect;
        if (e == "search_swamp_to_hand") { plus1 = i; }
        if (e == "swamps_pump_or_shrink_target") { minus3 = i; }
        if (e == "emblem_swamps_tap_bbbb") { minus6 = i; }
    }
    REQUIRE(minus3 >= 0);
    auto modes = [&](const GameState& s)
    {
        std::set<int> m;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        { for (const Action& a : p.actions) { if (a.kind == Action::Kind::ActivateLoyalty) { m.insert(a.loyalty_ability); } } }
        return m;
    };
    auto board = [&](int loyalty)
    {
        GameState s = ShBase(5);
        s.m_provider = &prov;
        ShLibrary(s, {"Swamp", "Swamp", "Sol Ring"});
        const int li = ShPut(s, "Liliana of the Dark Realms", 300);
        Permanent& l = s.battlefield[static_cast<std::size_t>(li)];
        l.counters.Add(Counter::Type::Loyalty, loyalty - l.loyalty);
        l.loyalty = loyalty;
        ShPutBear(s, 301, 0);
        s.battlefield.back().entered_this_turn = true;   // ours: cannot attack this turn
        ShPutBear(s, 302, 1);                             // an opposing creature: a -X/-X target
        return s;
    };
    {   // A later turn, before combat, no attacker of ours: the -3 cannot add damage -> not offered at all.
        const std::set<int> m = modes(board(3));
        CHECK(m.count(plus1) == 1);
        CHECK(m.count(minus3) == 0);
        CHECK(TurnSolver::IdlePassWithAxes(board(3))[0].actions.empty());   // the root's idle pass stays
    }
    {   // Loyalty 6: +1 and -6, still no -3.
        const std::set<int> m = modes(board(6));
        CHECK(m.count(plus1) == 1);
        CHECK(m.count(minus6) == 1);
        CHECK(m.count(minus3) == 0);
    }
    {   // An attacker of ours, combat ahead: the -3 could be lethal -> offered.
        GameState s = board(3);
        ShPutBear(s, 303, 0);
        CHECK(modes(s).count(minus3) == 1);
    }
}

TEST_CASE("Shades USER rule TL: the tutors fetch Exsanguinate only when lethal this turn or next, else Nirkana, else Nirkana/Ghast")
{
    // The ac88b02c7 reading (MTG_SHADES_TUTOR_NEXTTURN_NIRKANA=1), pinned.
    struct NextTurnNirkana : ShadesProvider { int TutorRuleReading() const override { return 2; } };
    const NextTurnNirkana prov;
    const CardParams& dt = ShDef("Diabolic Tutor").params;
    auto make = [&](int swamps, int opp_life)
    {
        GameState s = ShBase(swamps);
        s.m_provider = &prov;
        s.players[1].life = opp_life;
        ShLibrary(s, {"Exsanguinate", "Nirkana Revenant", "Crypt Ghast", "Swamp", "Sol Ring"});
        return s;
    };
    using V = std::vector<std::string>;
    // THIS turn: 7 Swamps, X = 5 >= 5.
    CHECK(prov.TutorCandidates(make(7, 5), 0, dt) == V{ "Exsanguinate" });
    // Not lethal this turn or next (X <= 5 vs 20); next turn's 7 mana casts Nirkana.
    CHECK(prov.TutorCandidates(make(7, 20), 0, dt) == V{ "Nirkana Revenant" });
    // Low on mana: Nirkana cannot be cast next turn -> both doublers, searched.
    CHECK(prov.TutorCandidates(make(3, 20), 0, dt) == V{ "Nirkana Revenant", "Crypt Ghast" });
    // NEXT turn: every Swamp tapped now, a Ghast that entered this turn doubles them next turn: 14 mana, X = 12, plus
    // the Ghast's 2 power = 14.
    {
        GameState s = make(7, 14);
        for (Permanent& q : s.battlefield) { q.tapped = true; }
        ShPut(s, "Crypt Ghast", 200);
        s.battlefield.back().entered_this_turn = true;
        CHECK(prov.TutorCandidates(s, 0, dt) == V{ "Exsanguinate" });
        s.players[1].life = 15;
        CHECK(prov.TutorCandidates(s, 0, dt) == V{ "Nirkana Revenant" });
    }
    // 2HG: each head loses X -> 2 x 5 = 10 team life is lethal; in 1v1 10 is not.
    {
        ShHeadsScope heads(2);
        CHECK(prov.TutorCandidates(make(7, 10), 0, dt) == V{ "Exsanguinate" });
    }
    CHECK(prov.TutorCandidates(make(7, 10), 0, dt) == V{ "Nirkana Revenant" });
    // The axis is built off the same list: a hand tutor at 7 Swamps vs 20 life has the one target.
    {
        GameState s = make(7, 20);
        s.players[0].hand.push_back(ShCard("Diabolic Tutor", 400));
        std::set<int> choices;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        { if (ShCasts(p, "Diabolic Tutor")) { choices.insert(p.tutor_choice); } }
        CHECK(choices.size() == 1);
    }
    // The two-card package with one Exsanguinate left: the rule's name first, then the other restricted names.
    {
        const int saved = tutorpin::t_fetch_count;
        tutorpin::t_fetch_count = 2;   // as inside TutorMultisetOptions
        const V c = prov.TutorCandidates(make(7, 5), 0, ShDef("Increasing Ambition").params);
        tutorpin::t_fetch_count = saved;
        REQUIRE(c.size() >= 2);
        CHECK(c[0] == "Exsanguinate");
    }
    // Fallback unchanged: none of the restricted names in the library -> the unrestricted list.
    {
        GameState s = ShBase(7);
        s.m_provider = &prov;
        ShLibrary(s, {"Gauntlet of Power", "Sol Ring"});
        CHECK(prov.TutorCandidates(s, 0, dt).size() == 2);
    }
}

TEST_CASE("Shades USER rule EX: a {T}-cost activation's mana source is not spare (Myriad crack after a Ghast cast)")
{
    // Held-out 2HG gi 334 (2026-12-17): the spare probe counted the untapped Myriad Landscape's {C}, paid extort with
    // the crack's {2}, and the crack failed -- so "Swamp + Crypt Ghast + crack Myriad", the line that wins T4 after
    // Diabolic Tutor fetches the second Ghast, had no variant that cracked the Myriad.
    const ShadesProvider prov;
    GameState s = ShBase(1);
    s.turn_number = 3;
    s.players[0].lands_played_this_turn = 0;
    s.players[0].life = 30;
    s.players[1].life = 28;
    s.m_provider = &prov;
    ShPut(s, "Sol Ring", 201);
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Myriad Landscape", 202);
    s.players[0].hand.push_back(ShCard("Crypt Ghast", 400));
    s.players[0].hand.push_back(ShCard("Swamp", 401));
    s.players[0].hand.push_back(ShCard("Exsanguinate", 402));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp", "Swamp", "Exsanguinate", "Swamp"});
    REQUIRE(prov.ExtortExcessOnly(s, nullptr));
    int found = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool crack = false;
        for (const Action& a : p.actions) { if (TurnSolver::IsLandSearchActivation(a)) { crack = true; } }
        if (!crack || !ShCasts(p, "Crypt Ghast") || p.land_to_play != "Swamp" || p.actions.size() != 2) { continue; }
        ++found;
        CHECK(p.mihail_pay_choice.PaySpare());
        CHECK(p.mihail_pay_choice.SpareReserve().generic >= 3);   // the crack's {2} + the Myriad's own {C}
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(ShCount(ro.players[0].graveyard, "Myriad Landscape") == 1);   // cracked
        int swamps = 0;
        for (const Permanent& q : ro.battlefield) { if (q.card.m_name.str() == "Swamp") { ++swamps; } }
        CHECK(swamps == 4);                     // the drop + the two fetched
        CHECK(ro.players[1].life == 28);        // nothing was spare: the trigger declined
    }
    CHECK(found == 1);
}

TEST_CASE("Shades discard-into-X fold: no plan casts Thoughtseize / Hymn at the opponent beside an Exsanguinate")
{
    // Three Swamps under a Crypt Ghast: 6 mana. Thoughtseize ({B}) + Exsanguinate X = 3 is dominated by Exsanguinate
    // X = 4 (the discard's mana is one more X point; its extort trigger buys at most what X buys).
    const ShadesProvider prov;
    GameState s = ShBase(3);
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].hand.push_back(ShCard("Hymn to Tourach", 401));
    s.players[0].hand.push_back(ShCard("Exsanguinate", 402));
    ShLibrary(s, {"Swamp", "Swamp", "Swamp"});
    auto census = [](const GameState& st, int* both, int* disc_only, int* x_only)
    {
        *both = *disc_only = *x_only = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(st, true))
        {
            bool disc = false, x = false;
            for (const Action& a : p.actions)
            {
                if (a.kind == Action::Kind::CastFromHand && a.player_target == 1
                    && (a.card_name.str() == "Thoughtseize" || a.card_name.str() == "Hymn to Tourach")) { disc = true; }
                if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Exsanguinate") { x = true; }
            }
            *both += disc && x; *disc_only += disc && !x; *x_only += x && !disc;
        }
    };
    int both = 0, disc_only = 0, x_only = 0;
    census(s, &both, &disc_only, &x_only);
    CHECK(both == 0);        // fails with MTG_SHADES_DISCARD_XDRAIN_FOLD=0
    CHECK(disc_only > 0);    // the discard alone (no Exsanguinate) stays a line
    CHECK(x_only > 0);       // the dominating Exsanguinate stays

    SUBCASE("an opposing gain land in hand: the discard can change the opponent's life -- no fold")
    {
        GameState g = s;
        g.opponent_plays_lands = true;
        g.players[1].hand.push_back(ShCard("Blossoming Sands", 500000));
        census(g, &both, &disc_only, &x_only);
        CHECK(both > 0);
    }
    SUBCASE("2HG (team life 30, two heads): an X point and an extort payment both drain every head -- the fold holds")
    {
        ShHeadsScope heads(2);
        GameState g = s;
        g.players[1].life = 30;
        census(g, &both, &disc_only, &x_only);
        CHECK(both == 0);
        CHECK(x_only > 0);
    }
    SUBCASE("lethal: the opponent at 4, every plan with a discard and an Exsanguinate folds onto the lethal X")
    {
        GameState g = s;
        g.players[1].life = 4;
        census(g, &both, &disc_only, &x_only);
        CHECK(both == 0);
        CHECK(x_only > 0);
    }
}

TEST_CASE("Shades USER rule EX: a plan with a continuation holds the mana its hand cards need (Liliana, then a Ghast)")
{
    // Regression d5 s3003 gi1, T4 (2026-12-17): three Swamps under a Crypt Ghast, Liliana and a second Ghast in hand.
    // "Liliana" (then her +1 finds a Swamp; the continuation plays it and casts the Ghast) paid extort from the third
    // Swamp's spare {B}, leaving 3 mana for the 4-mana Ghast. The extort trigger must decline there.
    const ShadesProvider prov;
    GameState s = ShBase(3);
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 0;
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    int k = 400;
    for (const char* n : {"Thoughtseize", "Increasing Ambition", "Crypt Ghast", "Liliana of the Dark Realms", "Exsanguinate"})
    { s.players[0].hand.push_back(ShCard(n, k++)); }
    ShLibrary(s, {"Swamp", "Nirkana Revenant", "Swamp", "Exsanguinate", "Swamp", "Crypt Ghast"});
    REQUIRE(prov.ExtortExcessOnly(s, nullptr));
    int lone = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || !ShCasts(p, "Liliana of the Dark Realms") || !p.land_to_play.empty()) { continue; }
        ++lone;
        CHECK(p.mihail_pay_choice.PaySpare());
        CHECK(p.mihail_pay_choice.SoftHoldSum() >= 4);   // at least the Ghast in hand
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(ro.players[1].life == 20);   // declined: the Swamp's {B}{B} stays for the continuation's Ghast
    }
    CHECK(lone > 0);
}

TEST_CASE("Shades USER rule EX: the hold is soft -- mana that buys no held card is excess (gi67 T4: Ghast + Ambition)")
{
    // Smoke d5 s1001 gi67, T4 (2026-12-17): four Swamps under a Crypt Ghast, Swamp + Crypt Ghast + Increasing Ambition
    // in hand. "Swamp + Crypt Ghast + Increasing Ambition" leaves 1 mana at the Ghast's trigger and 3-4 at Ambition's,
    // and held 6 for a fetched Nirkana (plus the cast Ghast's 4, mis-held by a hand-index match), so every trigger
    // declined; the T5 kill (Exsanguinate X = 13 + 4 combat) is exactly one drain short. The trigger must pay.
    const ShadesProvider prov;
    GameState s = ShBase(4);
    s.turn_number = 4;
    s.players[0].lands_played_this_turn = 0;
    s.players[0].life = 18;
    s.m_provider = &prov;
    ShPut(s, "Phyrexian Arena", 200);
    ShPut(s, "Crypt Ghast", 201);
    int k = 400;
    for (const char* n : {"Increasing Ambition", "Swamp", "Crypt Ghast"}) { s.players[0].hand.push_back(ShCard(n, k++)); }
    s.players[0].graveyard.push_back(ShCard("Dark Ritual", 450));
    s.players[0].graveyard.push_back(ShCard("Wayfarer's Bauble", 451));
    ShLibrary(s, {"Thoughtseize", "Swamp", "Exsanguinate", "Nirkana Revenant", "Swamp", "Crypt Ghast",
                  "Liliana of the Dark Realms", "Swamp", "Nirkana Revenant", "Sol Ring", "Swamp", "Diabolic Tutor"});
    REQUIRE(prov.ExtortExcessOnly(s, nullptr));
    int found = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (!ShCasts(p, "Crypt Ghast") || !ShCasts(p, "Increasing Ambition") || p.land_to_play != "Swamp"
            || p.actions.size() != 2 || p.tutor_choice != -1) { continue; }
        ++found;
        CHECK(p.mihail_pay_choice.PaySpare());
        CHECK(p.mihail_pay_choice.SpareReserve().generic == 0);   // the cast Ghast is not held (name match)
        CHECK(p.mihail_pay_choice.SoftHoldMin() >= 4);             // only a Ghast / Nirkana find is held
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        CHECK(ro.players[1].life < 20);   // paid: no held card is castable with what is left
    }
    CHECK(found == 1);
}

namespace
{
// The win-turn reading (MTG_SHADES_TUTOR_WINTURN=1; castable-now is the default).
struct ShWinTurnProv : ShadesProvider { int TutorRuleReading() const override { return 0; } };
}   // namespace

namespace
{
// The gi40 T4 resolution state (smoke d5 s1001 gi40, 2026-12-17): five Swamps under a Crypt Ghast, Increasing Ambition
// just cast (5 of the 10 mana spent), Exsanguinate in hand. The win-turn reading must keep Crypt Ghast: cast now with the
// 5 left, it makes next turn's Exsanguinate X = 13 + 4 combat lethal; a second Exsanguinate or a Nirkana kills later.
GameState ShGi40(const ShadesProvider& prov)
{
    GameState s = ShBase(5);
    s.turn_number = 4;
    s.m_provider = &prov;
    ShPut(s, "Crypt Ghast", 200);
    for (int i = 0; i < 3; ++i) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
    s.floating_mana.black = 1;
    s.players[0].hand.push_back(ShCard("Exsanguinate", 400));
    s.players[0].graveyard.push_back(ShCard("Wayfarer's Bauble", 451));
    ShLibrary(s, {"Thoughtseize", "Crypt Ghast", "Exsanguinate", "Nirkana Revenant", "Sol Ring", "Phyrexian Arena",
                  "Liliana of the Dark Realms", "Nirkana Revenant", "Diabolic Tutor"});
    return s;
}
}   // namespace

TEST_CASE("Shades USER rule TL (win-turn reading): the earliest-kill finds are kept, ties and all")
{
    const ShWinTurnProv prov;
    const CardDefinition& amb = ShDef("Increasing Ambition");
    SUBCASE("gi40: Crypt Ghast, castable now, is the earliest kill (and the old reading lost it)")
    {
        GameState s = ShGi40(prov);
        tutorpin::ResolvingScope res;
        const std::vector<std::string> c = prov.TutorCandidates(s, 0, amb.params);
        std::string all;
        for (const std::string& n : c) { all += n + ";"; }
        INFO(all);
        REQUIRE(c.size() == 1);
        CHECK(c[0] == "Crypt Ghast");
    }
    SUBCASE("lethal Exsanguinate now: Exsanguinate alone")
    {
        GameState s = ShGi40(prov);
        s.players[0].hand.clear();
        for (Permanent& q : s.battlefield) { q.tapped = false; }   // 10 mana: X = 8 + 2 combat
        s.players[1].life = 10;
        tutorpin::ResolvingScope res;
        const std::vector<std::string> c = prov.TutorCandidates(s, 0, amb.params);
        REQUIRE(c.size() == 1);
        CHECK(c[0] == "Exsanguinate");
    }
    SUBCASE("a tie keeps both: the opponent at 25 dies next turn to the fetched Exsanguinate or to a Nirkana's attack")
    {
        // Seven untapped Swamps under two Ghasts (21 mana), opponent at 25: Exsanguinate now is X = 19 + 4 = 23 (short);
        // Nirkana now (6) then next turn's 28 mana of pumps + 8 power, or Exsanguinate next turn X = 19 + 4 -- both T+1.
        GameState s = ShBase(7);
        s.turn_number = 5;
        s.m_provider = &prov;
        ShPut(s, "Crypt Ghast", 200);
        ShPut(s, "Crypt Ghast", 201);
        s.players[1].life = 25;
        ShLibrary(s, {"Crypt Ghast", "Exsanguinate", "Nirkana Revenant", "Swamp"});
        tutorpin::ResolvingScope res;
        const std::vector<std::string> c = prov.TutorCandidates(s, 0, amb.params);
        CHECK(std::find(c.begin(), c.end(), "Exsanguinate") != c.end());
        CHECK(std::find(c.begin(), c.end(), "Nirkana Revenant") != c.end());
    }
    SUBCASE("the ac88b02c7 reading on gi40 took Nirkana alone (next turn's 10 mana casts it): the Ghast line was unfindable")
    {
        struct NextTurnNirkana : ShadesProvider { int TutorRuleReading() const override { return 2; } };
        const NextTurnNirkana nn;
        GameState s = ShGi40(nn);
        tutorpin::ResolvingScope res;
        CHECK(nn.TutorCandidates(s, 0, amb.params) == std::vector<std::string>{ "Nirkana Revenant" });
    }
    SUBCASE("the castable-now reading (the default) on gi40: Nirkana is not castable with 5 left -> every name")
    {
        struct CastableNow : ShadesProvider { int TutorRuleReading() const override { return 1; } };
        const CastableNow cn;
        GameState s = ShGi40(cn);
        tutorpin::ResolvingScope res;
        CHECK(cn.TutorCandidates(s, 0, amb.params).size() == 3);
    }
    SUBCASE("no kill within the horizon: every (T) name")
    {
        GameState s = ShBase(1);
        s.turn_number = 2;
        s.m_provider = &prov;
        s.players[1].life = 200;
        ShLibrary(s, {"Crypt Ghast", "Exsanguinate", "Nirkana Revenant", "Swamp"});
        tutorpin::ResolvingScope res;
        CHECK(prov.TutorCandidates(s, 0, amb.params).size() == 3);
    }
    SUBCASE("a turn-start read (the axis's sizing) is the union, never fewer names than a resolution read")
    {
        GameState s = ShGi40(prov);
        const std::size_t at_sizing = prov.TutorCandidates(s, 0, amb.params).size();
        tutorpin::ResolvingScope res;
        CHECK(at_sizing >= prov.TutorCandidates(s, 0, amb.params).size());
    }
}

// Held-out d5 gi388 T4 (real resolution): Liliana of the Dark Realms in play with loyalty 3, Ambition fetching. The
// projection must see the library's Swamps (Liliana's +1 finds one each turn), and library Cards carry no subtypes
// until looked up: with swamps_lib = 0 it kept only Nirkana and lost a turn.
TEST_CASE("Shades USER rule TL (win-turn reading): Liliana's +1 finds a library Swamp (held-out gi388 T4)")
{
    const ShWinTurnProv prov;
    GameState s = ShBase(5);
    s.turn_number = 4;
    s.m_provider = &prov;
    for (int i = 0; i < 5; ++i) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
    s.floating_mana.black = 1;
    ShPut(s, "Crypt Ghast", 200);
    ShPut(s, "Liliana of the Dark Realms", 201);
    s.players[0].hand.push_back(ShCard("Thoughtseize", 400));
    s.players[0].graveyard.push_back(ShCard("Wayfarer's Bauble", 451));
    s.players[0].graveyard.push_back(ShCard("Increasing Ambition", 452));
    ShLibrary(s, {"Exsanguinate", "Nirkana Revenant", "Crypt Ghast", "Exsanguinate", "Swamp", "Swamp", "Nirkana Revenant"});
    tutorpin::ResolvingScope res;
    const std::vector<std::string> c = prov.TutorCandidates(s, 0, ShDef("Increasing Ambition").params);
    REQUIRE(c.size() == 1);
    CHECK(c[0] == "Exsanguinate");
}

// Held-out d5 gi144 T2 (the Diabolic Tutor resolving): two tapped Swamps, a Swamp still to drop, two Dark Rituals in
// hand. Nirkana is cast next turn off three Swamps + both rituals and kills on T5 (4 power + 6 pump, twice); an
// Exsanguinate or a Ghast does not kill within the horizon. The projection used to burn both rituals on this turn's
// land drop (a ritual was spent before checking the rituals could buy the deploy), so every target tied and the rule
// kept all three.
TEST_CASE("Shades USER rule TL (win-turn reading): a ritual is spent only when it buys the deploy (held-out gi144 T2)")
{
    const ShWinTurnProv prov;
    GameState s = ShBase(2);
    s.turn_number = 2;
    s.m_provider = &prov;
    for (int i = 0; i < 2; ++i) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 402));
    s.players[0].hand.push_back(ShCard("In Garruk's Wake", 403));
    s.players[0].hand.push_back(ShCard("Swamp", 404));
    s.players[0].graveyard.push_back(ShCard("Dark Ritual", 450));
    ShLibrary(s, {"Swamp", "Exsanguinate", "Nirkana Revenant", "Crypt Ghast", "Swamp", "Exsanguinate", "Swamp"});
    tutorpin::ResolvingScope res;
    const std::vector<std::string> c = prov.TutorCandidates(s, 0, ShDef("Diabolic Tutor").params);
    REQUIRE(c.size() == 1);
    CHECK(c[0] == "Nirkana Revenant");
}

TEST_CASE("Shades wipe fold: In Garruk's Wake with nothing to destroy is cast only for extort (MTG_SHADES_WIPE_FOLD)")
{
    // Nine Swamps pay {7}{B}{B}. With no opposing creature / planeswalker and no extort source, no plan casts the wipe;
    // with Crypt Ghast in hand only the plans that also cast the Ghast keep it; with Ghast in play or an opposing
    // creature on the battlefield the plain cast stays. Fails with MTG_SHADES_WIPE_FOLD=0 (the cast is always offered).
    const ShadesProvider prov;
    auto count = [](GameState& s, int* with_ghast)
    {
        int n = 0, g = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (!ShCasts(p, "In Garruk's Wake")) { continue; }
            ++n;
            if (ShCasts(p, "Crypt Ghast")) { ++g; }
        }
        if (with_ghast != nullptr) { *with_ghast = g; }
        return n;
    };
    auto base = [&]()
    {
        GameState s = ShBase(9);
        s.m_provider = &prov;
        s.players[0].hand.push_back(ShCard("In Garruk's Wake", 400));
        s.players[0].hand.push_back(ShCard("Wayfarer's Bauble", 401));
        ShLibrary(s, {"Swamp", "Swamp", "Exsanguinate"});
        return s;
    };
    {
        GameState s = base();
        CHECK(count(s, nullptr) == 0);
        CHECK(prov.OffersCastNow(s, 0, ShDef("In Garruk's Wake")) == false);
    }
    {
        GameState s = base();
        s.players[0].hand.push_back(ShCard("Crypt Ghast", 402));
        ShPut(s, "Swamp", 120);
        ShPut(s, "Swamp", 121);
        ShPut(s, "Swamp", 122);
        ShPut(s, "Swamp", 123);
        int with_ghast = 0;
        const int n = count(s, &with_ghast);
        CHECK(n > 0);
        CHECK(n == with_ghast);   // every surviving wipe plan casts the Ghast (first, in canonical order)
    }
    {
        GameState s = base();
        ShPut(s, "Crypt Ghast", 403);
        CHECK(count(s, nullptr) > 0);
    }
    {
        GameState s = base();
        ShPutBear(s, 404, 1);
        CHECK(count(s, nullptr) > 0);
        CHECK(prov.OffersCastNow(s, 0, ShDef("In Garruk's Wake")) == true);
    }
}

// Held-out d5 gi144 / gi26 T1 (d8 b0): every root plan read "no win by T9", and the tie-break committed "Swamp + Dark
// Ritual" -- the ritual cast into nothing. A ritual whose mana the plan never spends is dominated by the same plan
// without it (the ritual stays in hand), when that plan is in the list. One Swamp, no land drop in this list: "Ritual +
// Ritual" (5 mana, nothing to spend it on) folds onto "Ritual"; "Ritual + Ritual + Tutor" stays (the Tutor needs both).
TEST_CASE("Shades wasted-ritual fold: no plan casts a Dark Ritual its own line does not spend")
{
    const ShadesProvider prov;
    GameState s = ShBase(1);
    s.m_provider = &prov;
    s.players[0].hand.push_back(ShCard("Swamp", 400));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 401));
    s.players[0].hand.push_back(ShCard("Dark Ritual", 402));
    s.players[0].hand.push_back(ShCard("Diabolic Tutor", 403));
    s.players[0].hand.push_back(ShCard("In Garruk's Wake", 404));
    ShLibrary(s, {"Swamp", "Exsanguinate", "Nirkana Revenant", "Crypt Ghast", "Swamp"});
    auto census = [](const GameState& st, int* waste2, int* tutor)
    {
        *waste2 = *tutor = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(st, true))
        {
            int rituals = 0;
            bool tut = false;
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand) { continue; }
                if (a.card_name.str() == "Dark Ritual") { ++rituals; }
                if (a.card_name.str() == "Diabolic Tutor") { tut = true; }
            }
            *waste2 += rituals == 2 && !tut;
            *tutor += tut;
        }
    };
    int waste2 = 0, tutor = 0;
    census(s, &waste2, &tutor);
    CHECK(waste2 == 0);   // fails with MTG_SHADES_RITUAL_WASTE_FOLD=0 ("Dark Ritual + Dark Ritual")
    CHECK(tutor > 0);     // the rituals that pay the Tutor stay

    SUBCASE("a ritual that pays an ACTIVATION is not folded (held-out gi 5232 T1)")
    {
        // T1, the Swamp played: "Dark Ritual + Bauble" -- the ritual's {B}{B}{B} pays the Bauble and its {2} crack
        // (the crack is a plan field applied after the casts). Its ritual-free sibling "Bauble" is enumerated with the
        // same field, but its crack cannot be paid, so the ritual plan must survive. Failed before the Bauble guard
        // (0 such plans; the T1 land search was lost, T5 -> T6).
        GameState g = ShBase(1);   // the T1 Swamp already played
        g.m_provider = &prov;
        g.turn_number = 1;
        for (const char* nm : { "Wayfarer's Bauble", "Dark Ritual", "Crypt Ghast", "Myriad Landscape",
                                "Diabolic Tutor", "Thoughtseize" })
        { g.players[0].hand.push_back(ShCard(nm, 500 + static_cast<int>(g.players[0].hand.size()))); }
        ShLibrary(g, {"Swamp", "Swamp", "Dark Ritual", "Exsanguinate"});
        int ritual_bauble = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(g, true))
        { ritual_bauble += ShCasts(p, "Dark Ritual") && ShCasts(p, "Wayfarer's Bauble"); }
        CHECK(ritual_bauble > 0);
    }
    SUBCASE("a Crypt Ghast in play: a ritual's cast triggers extort -- no fold")
    {
        GameState g = s;
        ShPut(g, "Crypt Ghast", 200);
        census(g, &waste2, &tutor);
        CHECK(waste2 > 0);
    }
}

// THE USER's CLEANUP DISCARD ORDER (MTG_SHADES_DISCARD_KEEP, DEFAULT ON; ledger Checkpoint ruling 8 + amendments). Each
// case reads the SHED order (index 0 = discarded first). Several fail with MTG_SHADES_DISCARD_KEEP=0, where the generic
// rule sheds the highest mana value first (a Nirkana / In Garruk's Wake / Exsanguinate before a Thoughtseize).
namespace
{
std::vector<std::string> ShShedNames(const ShadesProvider& prov, const GameState& s)
{
    std::vector<std::string> out;
    for (int i : prov.CleanupDiscardCandidates(s, nullptr))
    { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
GameState ShHand(int swamps_on_board, int turn, const std::vector<const char*>& hand)
{
    GameState s = ShBase(swamps_on_board);
    s.turn_number = turn;
    s.phase = Phase::Ending;
    int num = 600;
    for (const char* n : hand) { s.players[0].hand.push_back(ShCard(n, num++)); }
    return s;
}
}   // namespace
TEST_CASE("Shades cleanup discard: the USER's keep order (MTG_SHADES_DISCARD_KEEP)")
{
    const ShadesProvider prov;
    CHECK_FALSE(prov.CleanupDiscardShedStable());   // re-asked after every shed

    SUBCASE("shed first: Wake > Hymn > Thoughtseize (highest mana value first)")
    {
        const GameState s = ShHand(3, 6, { "Thoughtseize", "Exsanguinate", "In Garruk's Wake", "Nirkana Revenant",
                                           "Hymn to Tourach", "Swamp", "Swamp", "Crypt Ghast", "Swamp" });
        const auto v = ShShedNames(prov, s);
        REQUIRE(v.size() == 9);
        CHECK(v[0] == "In Garruk's Wake");
        CHECK(v[1] == "Hymn to Tourach");
        CHECK(v[2] == "Thoughtseize");
        CHECK(v[3] == "Swamp");                 // late: the third Swamp is above the floor of 2
        CHECK(v.back() == "Exsanguinate");      // kept first
    }
    SUBCASE("doubler slot 2: Ghast beats a 2nd Nirkana")
    {
        const GameState s = ShHand(3, 6, { "Nirkana Revenant", "Nirkana Revenant", "Crypt Ghast", "Swamp", "Swamp",
                                           "Exsanguinate", "Dark Ritual", "Dark Ritual" });
        const auto v = ShShedNames(prov, s);
        // Late: one Ritual kept in the mana tier, the 2nd is overflow (kept over nothing but the shed group, empty here);
        // the 2nd Nirkana is overflow too and ranks ahead of the Ritual overflow.
        CHECK(v[0] == "Dark Ritual");
        CHECK(v[1] == "Nirkana Revenant");
        CHECK(v.back() == "Exsanguinate");
        CHECK(v[v.size() - 2] == "Nirkana Revenant");   // slot 1: one Nirkana, always
        CHECK(v[v.size() - 3] == "Crypt Ghast");        // slot 2
    }
    SUBCASE("no Ghast: Gauntlet beats the 2nd Nirkana below 6 mana, loses to it at 6+")
    {
        // Mana = 2 Swamps on board + 2 in hand = 4.
        GameState lo = ShHand(2, 6, { "Nirkana Revenant", "Gauntlet of Power", "Nirkana Revenant", "Swamp", "Swamp",
                                      "Exsanguinate", "Hymn to Tourach", "Thoughtseize" });
        auto v = ShShedNames(prov, lo);
        CHECK(v[0] == "Hymn to Tourach");
        CHECK(v[1] == "Thoughtseize");
        CHECK(v[2] == "Nirkana Revenant");      // the 2nd Nirkana goes before the Gauntlet
        // Mana = 2 + 2 + a Dark Ritual's net 2 = 6.
        GameState hi = ShHand(2, 6, { "Nirkana Revenant", "Gauntlet of Power", "Nirkana Revenant", "Swamp", "Swamp",
                                      "Exsanguinate", "Dark Ritual", "Thoughtseize" });
        v = ShShedNames(prov, hi);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Gauntlet of Power");     // at 6+ the 2nd Nirkana's 4/4 body wins
    }
    SUBCASE("doublers are counted net of the board")
    {
        GameState s = ShHand(4, 6, { "Nirkana Revenant", "Crypt Ghast", "Swamp", "Swamp", "Swamp", "Exsanguinate",
                                     "Dark Ritual", "Diabolic Tutor" });
        ShPut(s, "Nirkana Revenant", 300);
        ShPut(s, "Crypt Ghast", 301);
        const auto v = ShShedNames(prov, s);
        CHECK(v[0] == "Swamp");                 // late floor 2: the third Swamp sheds first
        // Both slots are filled by the board: the hand doublers are overflow, behind the kept tutor.
        const auto pos = [&](const char* nm) { return std::find(v.begin(), v.end(), nm) - v.begin(); };
        CHECK(pos("Nirkana Revenant") < pos("Diabolic Tutor"));
        CHECK(pos("Crypt Ghast") < pos("Diabolic Tutor"));
    }
    SUBCASE("a Ghast and Gauntlet on the board do not take the Nirkana's slot")
    {
        GameState s = ShHand(4, 6, { "Nirkana Revenant", "Swamp", "Swamp", "Swamp", "Exsanguinate", "Dark Ritual",
                                     "Thoughtseize", "Diabolic Tutor" });
        ShPut(s, "Crypt Ghast", 300);
        ShPut(s, "Gauntlet of Power", 301);
        const auto v = ShShedNames(prov, s);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Swamp");
        CHECK(v[v.size() - 2] == "Nirkana Revenant");
    }
    SUBCASE("late land floor: 1 with 2 Dark Ritual + Sol Ring, else 2; Myriad counts only when no Swamp fills it")
    {
        GameState one = ShHand(5, 6, { "Swamp", "Swamp", "Dark Ritual", "Dark Ritual", "Sol Ring", "Exsanguinate",
                                       "Nirkana Revenant", "Crypt Ghast" });
        auto v = ShShedNames(prov, one);
        CHECK(v[0] == "Swamp");                 // floor 1: the second Swamp is above it
        CHECK(v[1] == "Dark Ritual");           // late: one Ritual kept, the 2nd is overflow
        GameState myr = ShHand(5, 6, { "Myriad Landscape", "Swamp", "Myriad Landscape", "Exsanguinate",
                                       "Nirkana Revenant", "Crypt Ghast", "Dark Ritual", "Hymn to Tourach" });
        v = ShShedNames(prov, myr);
        CHECK(v[0] == "Hymn to Tourach");
        CHECK(v[1] == "Myriad Landscape");      // floor 2 = Swamp + one Myriad; the other Myriad sheds
        CHECK(std::find(v.begin(), v.begin() + 3, "Swamp") == v.begin() + 3);   // the Swamp is not among the first
    }
    SUBCASE("early: lands up to the kept doublers' mana value (at most 4), and 2 Dark Ritual")
    {
        // Turn 3, one Swamp on board, Nirkana (6) kept: lands to 6 - 1 = 5, capped at 4 -> all four Swamps kept.
        const GameState early = ShHand(1, 3, { "Swamp", "Nirkana Revenant", "Swamp", "Crypt Ghast", "Swamp", "Swamp",
                                               "Exsanguinate", "Dark Ritual", "Dark Ritual", "Thoughtseize" });
        auto v = ShShedNames(prov, early);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Dark Ritual");           // the mana tier keeps the lands up to the quota before the Rituals,
        CHECK(v[2] == "Dark Ritual");           // so the two (both kept early) are its last cards ...
        CHECK(v[3] == "Swamp");                 // ... and the 4th Swamp is inside the quota
        // The same hand late (turn 6): floor 2, one Ritual -- the extra Swamps and the 2nd Ritual shed first.
        GameState late = early;
        late.turn_number = 6;
        v = ShShedNames(prov, late);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Swamp");
        CHECK(v[2] == "Swamp");
        CHECK(v[3] == "Dark Ritual");
    }
    SUBCASE("a tutor fills the empty Exsanguinate slot; a 2nd Arena sheds before a land above the floor")
    {
        const GameState s = ShHand(4, 6, { "Phyrexian Arena", "Swamp", "Diabolic Tutor", "Swamp", "Phyrexian Arena",
                                           "Swamp", "Nirkana Revenant", "Crypt Ghast" });
        const auto v = ShShedNames(prov, s);
        CHECK(v[0] == "Phyrexian Arena");
        CHECK(v[1] == "Swamp");
        CHECK(v.back() == "Diabolic Tutor");
    }
    SUBCASE("early: the one Arena backs up an unfilled land quota, ahead of a tutor's own slot")
    {
        // Turn 2, one Swamp on board, Nirkana kept: land quota 4, one land in hand -> unfilled; the Arena is kept in the
        // mana tier, ahead of the second tutor (the tutor tier's one; the first fills the Exsanguinate slot).
        const GameState s = ShHand(1, 2, { "Diabolic Tutor", "Phyrexian Arena", "Nirkana Revenant", "Swamp",
                                           "Increasing Ambition", "Hymn to Tourach", "Crypt Ghast", "In Garruk's Wake" });
        const auto v = ShShedNames(prov, s);
        CHECK(v[0] == "In Garruk's Wake");
        CHECK(v[2] == "Increasing Ambition");
        CHECK(v[3] == "Phyrexian Arena");
        CHECK(v.back() == "Diabolic Tutor");    // the cheaper tutor fills the Exsanguinate slot
    }
    SUBCASE("a tutor fills an empty doubler slot, ahead of the mana")
    {
        const GameState s = ShHand(1, 2, { "Diabolic Tutor", "Phyrexian Arena", "Nirkana Revenant", "Swamp",
                                           "Increasing Ambition", "Hymn to Tourach", "Thoughtseize", "In Garruk's Wake" });
        const auto v = ShShedNames(prov, s);
        REQUIRE(v.size() == 8);
        CHECK(v[3] == "Phyrexian Arena");
        CHECK(v[4] == "Swamp");
        CHECK(v[5] == "Increasing Ambition");   // slot 2 has no doubler: the second tutor fills it
        CHECK(v[6] == "Nirkana Revenant");
    }
    SUBCASE("Liliana: a mana backup below 6 mana, extra space at 6+")
    {
        // Mana 2 + 2 = 4: she sits at the end of the mana tier, ahead of the tutor.
        GameState lo = ShHand(2, 6, { "Liliana of the Dark Realms", "Diabolic Tutor", "Swamp", "Swamp", "Exsanguinate",
                                      "Nirkana Revenant", "Crypt Ghast", "Thoughtseize" });
        auto v = ShShedNames(prov, lo);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Diabolic Tutor");
        // Mana 4 + 2 = 6: extra space, behind the tutor.
        GameState hi = ShHand(4, 6, { "Liliana of the Dark Realms", "Diabolic Tutor", "Swamp", "Swamp", "Exsanguinate",
                                      "Nirkana Revenant", "Crypt Ghast", "Thoughtseize" });
        v = ShShedNames(prov, hi);
        CHECK(v[0] == "Thoughtseize");
        CHECK(v[1] == "Liliana of the Dark Realms");
    }
}
