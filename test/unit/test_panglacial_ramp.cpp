// Unit tests for the Panglacial Ramp cards other than Panglacial Wurm (2026-12-25,
// docs/design/analysis-Panglacial-Ramp.md):
//   * Mirari's Wake (land_tap_bonus_same_as_land + lord_effect): the added mana is a type THAT TAP made, in every
//     payer; the payability cache; the same-plan credit; the anthem.
//   * Debt to the Deathless (x_drain_multiplier): both worlds, both formats, the lethal fold.
//   * Farewell / Merciless Eviction (exile_all_modes): every legal set of modes, and the provider's decline.
//   * PanglacialRampProvider: routing, the total cast order, the off-turn shock land.
//   * Kodama's Reach, Indatha Triome, Krosan Verge and Burgeoning with this deck's lands.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/LandSearch.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <bit>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace
{
const char* const kWake   = "Mirari's Wake";
const char* const kDebt   = "Debt to the Deathless";
const char* const kShrine = "Godless Shrine";
const char* const kGarden = "Temple Garden";
const char* const kVerge  = "Krosan Verge";

const PanglacialRampProvider& PrProv() { static const PanglacialRampProvider p; return p; }
const GenericProvider&        PrGen()  { static const GenericProvider p; return p; }

const CardDefinition& PrDef(const std::string& name)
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
Card PrCard(const std::string& name, int number) { Card c = PrDef(name).card; c.m_number = number; return c; }

int g_pr_num = 100;
int PrPut(GameState& s, const std::string& name, int controller = 0)
{
    Permanent p;
    p.card = PrCard(name, g_pr_num++);
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void PrHand(GameState& s, const std::string& name) { s.players[0].hand.push_back(PrCard(name, g_pr_num++)); }

GameState PrBoard(const std::vector<std::string>& perms, const DecisionProvider& prov = PrProv())
{
    PrDef("Forest");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.game_seed           = 4242;
    s.players[0].lands_played_this_turn = 1;
    s.m_provider          = &prov;
    for (const std::string& n : perms) { PrPut(s, n); }
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(PrCard("Forest", 900 + k)); }
    return s;
}
ManaCost PrCost(int generic, int w, int b, int g)
{ ManaCost c; c.generic = generic; c.white = w; c.black = b; c.green = g; return c; }

// Every real payer on a copy of the board: all must agree with `want`.
void PrPayers(const GameState& s, const ManaCost& c, bool want)
{
    { GameState t = s; CHECK(TapForCostShared(t, c, false, nullptr, true) == want); }                          // executor
    { GameState t = s; ManaPool pool = AvailableManaPool(t); CHECK(TapForCostShared(t, c, false, &pool, false) == want); } // rollout
    { GameState t = s; CHECK(TapForCostBacktrack(t, c, false, ManaPool{}) == want); }
}
struct PrHeads
{
    int saved = gamesetup::t_setup.opponent_heads;
    explicit PrHeads(int h) { gamesetup::t_setup.opponent_heads = h; }
    ~PrHeads() { gamesetup::t_setup.opponent_heads = saved; }
};
const Action* PrCast(const TurnSolver::Plan& p, const std::string& name)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { return &a; } }
    return nullptr;
}
std::set<int> PrXs(const GameState& s, const std::string& name)
{
    std::set<int> xs;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { xs.insert(a.chosen_x); } }
    return xs;
}
int PrCount(const GameState& s, const std::string& name, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller && p.card.m_name.str() == name) { ++n; } }
    return n;
}
void PrResolve(GameState& s, const std::string& name, int x)
{
    const CardDefinition& def = PrDef(name);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = PrCard(name, 4343);
    e.controller_index = 0;
    e.chosen_x = x;
    EffectHandler::Resolve(s, e, def);
}
}

TEST_CASE("Panglacial Ramp: card data")
{
    CHECK(PrDef(kWake).card.m_mana_cost.ManaValue() == 5);
    CHECK(PrDef(kWake).params.land_tap_bonus == 1);
    CHECK(PrDef(kWake).params.land_tap_bonus_same_as_land);
    CHECK(PrDef(kWake).params.land_tap_bonus_you_only);
    CHECK(PrDef(kDebt).card.m_mana_cost.has_x);
    CHECK(PrDef(kDebt).card.m_mana_cost.white == 2);
    CHECK(PrDef(kDebt).card.m_mana_cost.black == 2);
    CHECK(PrDef(kDebt).params.x_drain_multiplier == 2);
    CHECK(PrDef("Exsanguinate").params.x_drain_multiplier == 1);
    CHECK(ExileAllModeMasks(PrDef("Farewell")).size() == 15);
    CHECK(ExileAllModeMasks(PrDef("Merciless Eviction")) == std::vector<int>{ 1, 2, 4, 8 });
    const CardParams& reach = PrDef("Kodama's Reach").params;
    const CardParams& cult  = PrDef("Cultivate").params;
    CHECK(reach.land_search_on_resolve == cult.land_search_on_resolve);
    CHECK(reach.land_search_count == cult.land_search_count);
    CHECK(reach.land_search_to_hand == cult.land_search_to_hand);
    CHECK(reach.land_search_tapped == cult.land_search_tapped);
    CHECK(PrDef("Indatha Triome").params.enters_tapped);
    CHECK(PrDef("Indatha Triome").params.cycling_cost.has_value());
}

TEST_CASE("Mirari's Wake: yields -- a basic, two Wakes, a colourless land, a fetchland, an opponent's land")
{
    GameState s = PrBoard({ "Forest", kVerge, "Windswept Heath", kWake });
    const int theirs = PrPut(s, "Forest", 1);
    CHECK(PermanentManaYield(s, s.battlefield[0], PrDef("Forest")) == 2);
    CHECK(LandAuraBonus(s, s.battlefield[1]) == 1);
    CHECK(LandAuraBonus(s, s.battlefield[2]) == 0);   // no mana ability
    CHECK(LandAuraBonus(s, s.battlefield[static_cast<std::size_t>(theirs)]) == 0);
    ManaPool b; LandAuraAddToPool(b, s, s.battlefield[0]);
    CHECK(b.green == 1); CHECK(b.Total() == 1);
    ManaPool v; LandAuraAddToPool(v, s, s.battlefield[1]);
    CHECK(v.colorless == 1); CHECK(v.Total() == 1);
    PrPut(s, kWake);
    CHECK(PermanentManaYield(s, s.battlefield[0], PrDef("Forest")) == 3);
    // {C}{C} from the Verge pays generic, never a colour.
    GameState c = PrBoard({ kVerge, kWake });
    PrPayers(c, PrCost(2, 0, 0, 0), true);
    PrPayers(c, PrCost(1, 0, 0, 1), false);
}

TEST_CASE("Mirari's Wake: a dual land's bonus is the colour it tapped for, in every payer")
{
    GameState g = PrBoard({ kGarden, kWake });
    PrPayers(g, PrCost(0, 2, 0, 0), true);
    PrPayers(g, PrCost(0, 0, 0, 2), true);
    PrPayers(g, PrCost(0, 1, 0, 1), false);   // never {G}{W} off one tap
    PrPayers(g, PrCost(0, 0, 1, 0), false);
    GameState h = PrBoard({ kShrine, kWake });
    PrPayers(h, PrCost(0, 1, 1, 0), false);
    PrPayers(h, PrCost(0, 0, 2, 0), true);
    // Six mana, but the Shrine is {W}{W} or {B}{B}: Debt's four pips are not payable.
    PrPayers(PrBoard({ kShrine, "Forest", "Forest", kWake }), PrCost(0, 2, 2, 0), false);
    PrPayers(PrBoard({ kShrine, "Plains", kWake }), PrCost(0, 2, 2, 0), true);
    // Two Wakes: three of ONE colour per tap.
    GameState two = PrBoard({ kShrine, kWake, kWake });
    PrPayers(two, PrCost(0, 0, 3, 0), true);
    PrPayers(two, PrCost(0, 1, 2, 0), false);
    PrPayers(PrBoard({ kShrine, kShrine, kWake, kWake }), PrCost(2, 2, 2, 0), true);
}

TEST_CASE("Mirari's Wake: many mirrored duals refuse nothing payable")
{
    for (int n : { 7, 8, 9 })
    {
        CAPTURE(n);
        std::vector<std::string> perms(static_cast<std::size_t>(n), kShrine);
        perms.push_back(kWake);
        PrPayers(PrBoard(perms), PrCost(2 * n - 4, 2, 2, 0), true);
        PrPayers(PrBoard(perms), PrCost(2 * n - 3, 2, 2, 0), false);
    }
}

TEST_CASE("Mirari's Wake: the payability cache separates none, one and two Wakes on dual and colourless lands")
{
    GameState s = PrBoard({ kShrine, kVerge });
    auto pays = [](const GameState& b, const ManaCost& c)
    { GameState t = b; return TapForCostBacktrack(t, c, false, ManaPool{}); };
    CHECK_FALSE(pays(s, PrCost(0, 0, 2, 0)));
    CHECK_FALSE(pays(s, PrCost(5, 0, 0, 0)));
    PrPut(s, kWake);
    CHECK(pays(s, PrCost(0, 0, 2, 0)));
    CHECK_FALSE(pays(s, PrCost(0, 0, 3, 0)));
    CHECK_FALSE(pays(s, PrCost(5, 0, 0, 0)));
    PrPut(s, kWake);
    CHECK(pays(s, PrCost(0, 0, 3, 0)));
    CHECK(pays(s, PrCost(6, 0, 0, 0)));
}

TEST_CASE("Mirari's Wake: the anthem, stacking, ours only")
{
    GameState s = PrBoard({ "Llanowar Elves", kWake });
    const int theirs = PrPut(s, "Llanowar Elves", 1);
    CHECK(ComputeLordBonus(s.battlefield[0].card, s, 0) == std::make_pair(1, 1));
    CHECK(ComputeLordBonus(s.battlefield[static_cast<std::size_t>(theirs)].card, s, 1) == std::make_pair(0, 0));
    PrPut(s, kWake);
    CHECK(ComputeLordBonus(s.battlefield[0].card, s, 0) == std::make_pair(2, 2));
}

TEST_CASE("Mirari's Wake then Debt to the Deathless off the lands kept untapped: enumerated, and the rollout pays it")
{
    GameState s = PrBoard({ "Swamp", "Plains", "Plains", "Plains", "Forest", "Forest", "Forest", "Forest" });
    PrHand(s, kWake);
    PrHand(s, kDebt);
    const ManaPool credit = SamePlanLandTapBonusCredit(s, 0, PrDef(kWake));
    CHECK(credit.Total() == 3);
    CHECK(credit.black == 1);
    CHECK(credit.white == 1);   // three Forests and two Plains pay {3}{G}{W}: one of each type stays up
    CHECK(credit.green == 1);
    bool wake_alone = false;
    int best = 20;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (PrCast(p, kWake) == nullptr) { continue; }
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        CHECK(PrCount(t, kWake) == 1);
        if (PrCast(p, kDebt) == nullptr) { wake_alone = true; continue; }
        best = std::min(best, t.players[1].life);
    }
    CHECK(wake_alone);        // a noncreature lord_effect is castable by itself
    CHECK(best == 16);        // X = 2, {W}{W}{B}{B} + 2 off Swamp + two Plains
}

TEST_CASE("Debt to the Deathless: executor and rollout drain two per X, per opponent")
{
    for (int heads : { 1, 2 })
    {
        CAPTURE(heads);
        PrHeads scope(heads);
        GameState s = PrBoard({ "Swamp", "Swamp", "Plains", "Plains", "Forest", "Forest", "Forest" });
        s.players[1].life = 30;
        PrHand(s, kDebt);
        GameState ex = s;
        PrResolve(ex, kDebt, 3);
        CHECK(ex.players[1].life == 30 - 6 * heads);
        CHECK(ex.players[0].life == 20 + 6 * heads);
        bool applied = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            const Action* a = PrCast(p, kDebt);
            if (a == nullptr || a->chosen_x != 3) { continue; }
            CHECK(a->direct_damage == 6 * heads);
            GameState ro = s;
            TurnSolver::ApplyPlan(ro, p, true);
            CHECK(ro.players[1].life == ex.players[1].life);
            CHECK(ro.players[0].life == ex.players[0].life);
            applied = true;
            break;
        }
        CHECK(applied);
    }
}

TEST_CASE("Debt to the Deathless: the X menu, its lethal fold in both formats, and the provider's X = 0 drop")
{
    std::vector<std::string> lands(7, "Swamp");
    lands.insert(lands.end(), 7, "Plains");   // 14 mana: X up to 10
    GameState s = PrBoard(lands);
    PrHand(s, kDebt);
    CHECK(PrXs(s, kDebt) == std::set<int>{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 });   // 20 life: 10 is exactly lethal
    GameState nine = s; nine.players[1].life = 9;
    CHECK(PrXs(nine, kDebt) == std::set<int>{ 1, 2, 3, 4, 5 });
    GameState gen = s; gen.players[1].life = 9; gen.m_provider = &PrGen();
    CHECK(PrXs(gen, kDebt) == std::set<int>{ 0, 1, 2, 3, 4, 5 });
    {
        PrHeads scope(2);
        GameState two = s; two.players[1].life = 30;
        const std::set<int> xs = PrXs(two, kDebt);
        CHECK(*xs.rbegin() == 8);
    }
}

TEST_CASE("Farewell: every nonempty set of modes, in the shared resolver")
{
    // Ours: an artifact, a creature, an enchantment, a land, a graveyard card. Theirs: a creature, a graveyard card.
    GameState base = PrBoard({ "Sol Ring", "Llanowar Elves", kWake, "Forest" });
    PrPut(base, "Llanowar Elves", 1);
    base.players[0].graveyard.push_back(PrCard("Cultivate", 700));
    base.players[1].graveyard.push_back(PrCard("Forest", 701));
    const CardDefinition& def = PrDef("Farewell");
    for (int m : ExileAllModeMasks(def))
    {
        CAPTURE(m);
        GameState s = base;
        ResolveExileAllModes(s, 0, def, m);
        CHECK(PrCount(s, "Sol Ring") == ((m & 1) ? 0 : 1));
        CHECK(PrCount(s, "Llanowar Elves", 0) == ((m & 2) ? 0 : 1));
        CHECK(PrCount(s, "Llanowar Elves", 1) == ((m & 2) ? 0 : 1));
        CHECK(PrCount(s, kWake) == ((m & 4) ? 0 : 1));
        CHECK(PrCount(s, "Forest") == 1);
        CHECK(s.players[0].graveyard.size() == ((m & 8) ? 0u : 1u));
        CHECK(s.players[1].graveyard.size() == ((m & 8) ? 0u : 1u));
        // The Wake's bonus ends with it.
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_name.str() == "Forest") { CHECK(LandAuraBonus(s, p) == ((m & 4) ? 0 : 1)); } }
    }
    // The executor reads the mask off the stack entry: same board.
    GameState ex = base;
    PrResolve(ex, "Farewell", 6);   // creatures + enchantments
    CHECK(PrCount(ex, "Sol Ring") == 1);
    CHECK(PrCount(ex, "Llanowar Elves", 1) == 0);
    CHECK(PrCount(ex, kWake) == 0);
}

TEST_CASE("Farewell: Exploration's drop is taken back, a token ceases, an artifact creature leaves once")
{
    GameState s = PrBoard({ "Exploration", "Stuffy Doll" });
    s.players[0].bonus_land_drops_this_turn = 1;
    Permanent tok;
    tok.card = PrDef("Llanowar Elves").card;
    tok.card.m_number = GameState::kFirstTokenNumber + 1;
    tok.is_token = true;
    s.battlefield.push_back(tok);
    ResolveExileAllModes(s, 0, PrDef("Farewell"), 1 | 2 | 4);
    CHECK(s.battlefield.empty());
    CHECK(s.players[0].LandDropsAvailable() == 1);
    CHECK(s.exile.size() == 2);   // Exploration and the Stuffy Doll; the token is gone
}

TEST_CASE("Farewell / Merciless Eviction: enumerated one variant per mode set; this deck's provider declines both")
{
    const std::vector<std::string> board = { "Plains", "Plains", "Plains", "Plains", "Swamp", "Swamp", "Swamp" };
    for (const auto& [name, modes] : std::vector<std::pair<std::string, std::size_t>>{ { "Farewell", 15 },
                                                                                       { "Merciless Eviction", 4 } })
    {
        CAPTURE(name);
        GameState g = PrBoard(board, PrGen());
        PrHand(g, name);
        CHECK(PrXs(g, name).size() == modes);
        GameState p = PrBoard(board);
        PrHand(p, name);
        CHECK(PrXs(p, name).empty());
        // Distinct modes stay distinct plans.
        std::set<int> planned;
        for (const TurnSolver::Plan& q : TurnSolver::EnumerateMainPlans(g, true))
        { if (const Action* a = PrCast(q, name)) { planned.insert(a->chosen_x); } }
        CHECK(planned.size() == modes);
    }
}

TEST_CASE("Panglacial Ramp routing: its own provider; Shades, Hydras and Anti-Lifegain keep theirs")
{
    (void)PrDef("Forest");
    namespace fs = std::filesystem;
    const fs::path root = fs::path(ResolveHeuristicDefaultsPath("decks"));
    auto provider_of = [&](const std::string& folder) -> std::string
    {
        for (const auto& f : fs::directory_iterator(root / folder))
        {
            const std::string ext = f.path().extension().string();
            if (ext == ".cod" || ext == ".txt") { return SelectDecisionProvider(DeckLoader::LoadFromFile(f.path())).Name(); }
        }
        return "no list";
    };
    CHECK(provider_of("Panglacial Ramp") == "PanglacialRamp");
    CHECK(provider_of("Shades") == "Shades");
    CHECK(provider_of("Hydras") == "Hydras");
    // Nobody else lands here.
    for (const auto& dir : fs::directory_iterator(root))
    {
        const std::string folder = dir.path().filename().string();
        if (!dir.is_directory() || folder == "Panglacial Ramp") { continue; }
        CHECK_MESSAGE(provider_of(folder) != "PanglacialRamp", folder);
    }
}

TEST_CASE("Panglacial Ramp cast order: one slot per card, never a tie")
{
    const GameState s = PrBoard({});
    int last = -1;
    for (const char* n : { "Exploration", "Burgeoning", kWake, "Cultivate", "Kodama's Reach", "Llanowar Elves", kDebt,
                           "Farewell", "Merciless Eviction" })
    {
        CAPTURE(n);
        const int r = PrProv().CastOrderRank(s, PrDef(n));
        CHECK(r > last);
        last = r;
    }
    CHECK(PrProv().CastOrderTotalByName());
}

TEST_CASE("Burgeoning with this deck's lands: a shock land enters tapped for free, a fetchland stays uncracked")
{
    for (const char* land : { kGarden, "Windswept Heath" })
    {
        CAPTURE(land);
        GameState s = PrBoard({ "Burgeoning" });
        s.deck_has_crossing_land_put = true;
        s.opponent_plays_lands       = true;
        s.phase                      = Phase::Ending;
        s.players[0].hand.push_back(PrCard(land, 80));
        s.players[1].hand.push_back(PrCard("Forest", 100730));
        GameState t = s;
        ResolvePassiveOpponentLandTurn(t);
        const Permanent* put = nullptr;
        for (const Permanent& p : t.battlefield) { if (p.card.m_number == 80) { put = &p; } }
        REQUIRE(put != nullptr);
        CHECK(t.players[0].life == 20);
        CHECK(put->tapped == (std::string(land) == kGarden));
        // Any other deck keeps the engine rule: pay 2, untapped.
        GameState g = s;
        g.m_provider = &PrGen();
        ResolvePassiveOpponentLandTurn(g);
        CHECK(g.players[0].life == (std::string(land) == kGarden ? 18 : 20));
    }
    // On our own turn the shock land still pays.
    GameState mine = PrBoard({});
    CHECK_FALSE(LandWouldEnterTapped(mine, PrDef(kGarden)));
}

TEST_CASE("Krosan Verge and Kodama's Reach: what the searches may find")
{
    GameState s = PrBoard({});
    const std::vector<Card> none;
    s.players[0].library.assign(none.begin(), none.end());
    int n = 600;
    for (const char* l : { "Forest", "Plains", "Swamp", "Overgrown Tomb", kShrine, "Indatha Triome" })
    { s.players[0].library.push_back(PrCard(l, n++)); }
    std::set<std::set<std::string>> verge;
    for (const auto& pick : LandSearchPicks(s, 0, LandSearchSpecOf(PrDef(kVerge).params)))
    { verge.insert(std::set<std::string>(pick.begin(), pick.end())); }
    CHECK(verge.count({ "Overgrown Tomb", kShrine }) == 1);
    CHECK(verge.count({ "Indatha Triome", "Plains" }) == 1);
    CHECK(verge.count({ "Forest", "Overgrown Tomb" }) == 0);
    CHECK(verge.count({ "Forest", "Swamp" }) == 0);
    for (const auto& pick : LandSearchPicks(s, 0, LandSearchSpecOf(PrDef("Kodama's Reach").params)))
    {
        for (const std::string& l : pick) { CHECK_MESSAGE((l == "Forest" || l == "Plains" || l == "Swamp"), l); }
    }
}

namespace
{
TurnSolver::Plan PrSolve(const GameState& s)
{ return TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0)); }
bool PrKills(const GameState& s, const TurnSolver::Plan& p)
{ GameState t = s; TurnSolver::ApplyPlan(t, p, true); return t.players[1].life <= 0; }
}

TEST_CASE("Mirari's Wake then a lethal Debt: the greedy finds it whatever order the lands are in")
{
    // Review A's board: the credit used to keep a Swamp, a Swamp and a Forest and lose the white.
    GameState s = PrBoard({ "Plains", "Plains", "Swamp", "Swamp", "Forest", "Forest", kVerge, kVerge });
    PrHand(s, kWake);
    PrHand(s, kDebt);
    s.players[1].life = 4;
    const TurnSolver::Plan p = PrSolve(s);
    CHECK(PrCast(p, kWake) != nullptr);
    CHECK(PrCast(p, kDebt) != nullptr);
    CHECK(PrKills(s, p));
}

TEST_CASE("Mirari's Wake then Debt: every mix of eight basics and Verges, both land orders, greedy and enumeration")
{
    // The opponent is at 4, so X = 2 kills. Two ways to make it:
    //  * Wake first: five lands pay {3}{G}{W} for one each, three make two each = 6 = {2}{W}{W}{B}{B}, when a Forest and
    //    a Plains can pay the Wake with a Plains and a Swamp left over: P >= 2, S >= 1, F >= 1 (the others cover {3}).
    //  * Debt alone: eight lands make 8 >= 6, when two Plains and two Swamps pay {W}{W}{B}{B}: P >= 2, S >= 2.
    int bad_solve = 0, bad_enum = 0;
    for (int P = 0; P <= 8; ++P) for (int S = 0; P + S <= 8; ++S) for (int F = 0; P + S + F <= 8; ++F)
    {
        std::vector<std::string> lands;
        lands.insert(lands.end(), static_cast<std::size_t>(P), "Plains");
        lands.insert(lands.end(), static_cast<std::size_t>(S), "Swamp");
        lands.insert(lands.end(), static_cast<std::size_t>(F), "Forest");
        lands.insert(lands.end(), static_cast<std::size_t>(8 - P - S - F), kVerge);
        const bool want = P >= 2 && ((S >= 1 && F >= 1) || S >= 2);
        for (int rev = 0; rev < 2; ++rev)
        {
            if (rev) { std::reverse(lands.begin(), lands.end()); }
            GameState s = PrBoard(lands);
            PrHand(s, kWake);
            PrHand(s, kDebt);
            s.players[1].life = 4;
            const bool solve = PrKills(s, PrSolve(s));
            bool en = false;
            for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
            { if (PrCast(p, kDebt) != nullptr && PrKills(s, p)) { en = true; break; } }
            if (solve != want) { ++bad_solve; MESSAGE("solve ", solve, " want ", want, " P", P, " S", S, " F", F, " rev", rev); }
            if (en != want)    { ++bad_enum;  MESSAGE("enum ", en, " want ", want, " P", P, " S", S, " F", F, " rev", rev); }
        }
    }
    CHECK(bad_solve == 0);
    CHECK(bad_enum == 0);
}

TEST_CASE("Every enumerated line casts everything it names (Wake-mirrored duals: joint prepay, line payer)")
{
    const std::vector<std::string> pool = { "Forest", "Plains", "Swamp", kGarden, "Overgrown Tomb", kShrine,
                                            "Indatha Triome", kVerge };
    const std::vector<std::string> spells = { "Exploration", "Burgeoning", "Cultivate", "Kodama's Reach", kWake, kDebt };
    unsigned rng = 20261225u;
    const auto roll = [&rng](int n) { rng = rng * 1103515245u + 12345u; return static_cast<int>((rng >> 16) % static_cast<unsigned>(n)); };
    int plans = 0, dropped = 0;
    for (int g = 0; g < 80; ++g)
    {
        std::vector<std::string> perms;
        for (int k = roll(3); k > 0; --k) { perms.push_back(kWake); }
        for (int k = 3 + roll(5); k > 0; --k) { perms.push_back(pool[static_cast<std::size_t>(roll(static_cast<int>(pool.size())))]); }
        GameState s = PrBoard(perms);
        std::vector<std::string> hand;
        for (int k = 2 + roll(3); k > 0; --k) { hand.push_back(spells[static_cast<std::size_t>(roll(static_cast<int>(spells.size())))]); }
        for (const std::string& h : hand) { PrHand(s, h); }
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            ++plans;
            GameState t = s;
            TurnSolver::ApplyPlan(t, p, true);
            bool all = true;
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand) { continue; }
                const int num = s.players[0].hand[static_cast<std::size_t>(a.hand_index)].m_number;
                for (const Card& c : t.players[0].hand) { if (c.m_number == num) { all = false; } }
            }
            if (all) { continue; }
            if (++dropped > 12) { continue; }
            std::string m = "board:";
            for (const std::string& x : perms) { m += " " + x + ","; }
            m += " hand:";
            for (const std::string& x : hand) { m += " " + x + ","; }
            m += " plan:";
            for (const Action& a : p.actions) { m += " " + a.card_name.str() + "/x" + std::to_string(a.chosen_x); }
            m += " land:" + p.land_to_play + (p.land_decided ? "(decided)" : "");
            GameState d = s;
            m += TapForCostDirect(d, p.actions.front().cost, false) ? " (the first cast alone pays)" : " (the first cast alone does not pay)";
            MESSAGE(m);
        }
    }
    MESSAGE("plans applied: ", plans, ", lines with a dropped cast: ", dropped);
    CHECK(plans > 500);
    CHECK(dropped == 0);
}

TEST_CASE("Kodama's Reach keeps the land a Debt in hand needs, wherever the lands stand")
{
    for (const std::vector<std::string>& lands : std::vector<std::vector<std::string>>{
             { kWake, "Plains", "Forest", "Forest" }, { kWake, "Forest", "Plains", "Forest" },
             { kWake, "Forest", "Forest", "Plains" }, { kWake, "Plains", "Forest", "Forest", "Forest" } })
    {
        GameState s = PrBoard(lands);
        PrHand(s, kDebt);
        CHECK(TapForCostDirect(s, PrCost(2, 0, 0, 1), false));
        for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Plains") { CHECK_FALSE(p.tapped); } }
    }
}
