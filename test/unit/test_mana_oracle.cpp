// The MANA COMPLETENESS ORACLE's mana table (manaoracle::MinimalPayments; docs/design/mana-completeness-oracle.md).
//
// The oracle's whole claim is that its payment enumeration is COMPLETE: every way to pay is listed. Its
// runtime self-check (I1, "the engine's own outcome is among the oracle's") catches a gap only on a board
// some game happens to reach, so the shapes that once escaped it are pinned here: a land Aura's bonus on a
// painland's painless {C} face, a fed filter whose feeder is also a payer, Generator Servant's
// haste-tagged {C} kept floating, and an optimistic cover whose real payment fails.
#include <random>
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaOracle.h"
#include "ai/TurnSolver.h"
#include "ai/ManaPayment.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"            // EnvPut -- portable setenv (MSVC has only _putenv_s)
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/SubtypeRegistry.h"

#include <algorithm>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace
{
void EnsureOracleCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

// A board of named permanents with DISTINCT ids (the oracle names each tap by Card::m_number).
GameState Board(const std::vector<std::string>& names)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    int num = 1;
    for (const std::string& n : names)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup(n);
        REQUIRE_MESSAGE(def != nullptr, "card not in cards.json: ", n);
        Permanent p;
        p.card              = def->card;
        p.card.m_number     = num++;
        p.controller_index  = 0;
        p.owner_index       = 0;
        s.battlefield.push_back(p);
    }
    return s;
}

ManaCost Cost(int generic, int w = 0, int u = 0, int b = 0, int r = 0, int g = 0)
{
    ManaCost c;
    c.generic = generic; c.white = w; c.blue = u; c.black = b; c.red = r; c.green = g;
    return c;
}

// "Name:FACE" for every tap of an option, sorted -- an order-free description to assert on.
std::vector<std::string> Taps(const manaoracle::PayOption& o)
{
    static const char kL[] = "WUBRGC";
    std::vector<std::string> v;
    for (const TurnSolver::PreTap& t : o.taps)
    {
        std::string f;
        if (!t.combo.empty()) { for (int c : t.combo) { f.push_back(kL[c]); } }
        else if (t.color >= 0) { f.push_back(kL[t.color]); }
        v.push_back(t.name + ":" + f);
    }
    std::sort(v.begin(), v.end());
    return v;
}

bool HasOption(const std::vector<manaoracle::PayOption>& opts, std::vector<std::string> want)
{
    std::sort(want.begin(), want.end());
    for (const manaoracle::PayOption& o : opts) { if (Taps(o) == want) { return true; } }
    return false;
}
} // namespace

TEST_CASE("mana oracle: a painland pays a {G} land Aura cast painlessly through its {C} face + the Aura's {G}")
{
    EnsureOracleCards();
    // Brushland enchanted by Wild Growth: {T}: {C} is painless, and Wild Growth adds {G}{G} on ANY tap
    // for mana -- so {G} is payable without the land's 1 damage. The EDF ORACLE-GAP of 2026-10-26
    // was this option missing (the Aura host was reserved by the engine's heuristic).
    GameState s = Board({ "Brushland", "Wild Growth" });
    s.battlefield[1].aura_attached_to = s.battlefield[0].card.m_number;
    const auto opts = manaoracle::MinimalPayments(s, Cost(0, 0, 0, 0, 0, 1), /*for_creature=*/false, nullptr);
    CHECK(HasOption(opts, { "Brushland:C" }));
}

TEST_CASE("mana oracle: ready land untappers contribute their legal projected mana")
{
    EnsureOracleCards();
    for (const char* untapper : { "Arbor Elf", "Voyaging Satyr" })
    {
        GameState s = Board({ "Forest", untapper });
        const TurnSolver::PreTap tap{ untapper, 2, static_cast<int>(Color::Green) };
        GameState paid = s;
        REQUIRE(ApplyEnginePreTap(paid, tap).empty());
        CHECK(paid.floating_mana.green == 1);
        CHECK(HasOption(manaoracle::MinimalPayments(s, Cost(0, 0, 0, 0, 0, 2), false, nullptr),
                        { "Forest:G", std::string(untapper) + ":G" }));

        s.battlefield[1].entered_this_turn = true;
        CHECK_FALSE(ApplyEnginePreTap(s, tap).empty());
        CHECK(manaoracle::MinimalPayments(s, Cost(0, 0, 0, 0, 0, 2), false, nullptr).empty());
    }

    GameState aura = Board({ "Forest", "Arbor Elf", "Wild Growth" });
    aura.battlefield[2].aura_attached_to = aura.battlefield[0].card.m_number;
    CHECK(HasOption(manaoracle::MinimalPayments(aura, Cost(0, 0, 0, 0, 0, 4), false, nullptr),
                    { "Forest:G", "Arbor Elf:G" }));

    for (const char* untapper : { "Arbor Elf", "Voyaging Satyr" })
    {
        GameState no_forest = Board({ "Island", untapper });
        CHECK_FALSE(ApplyEnginePreTap(no_forest,
            TurnSolver::PreTap{ untapper, 2, static_cast<int>(Color::Green) }).empty());
        CHECK(manaoracle::MinimalPayments(no_forest, Cost(0, 0, 0, 0, 0, 2), false, nullptr).empty());
    }
}

TEST_CASE("mana oracle: Lodge creature-untap burst is unknown until it has a replayable certificate")
{
    EnsureOracleCards();
    // Priest makes {G}{G}{G}; the two one-mana Elves plus Lodge's plain {C}
    // supply only six. Lodge can spend {G} to untap and re-tap Priest for
    // seven total. A PreTap script cannot name that target yet.
    const GameState s = Board({ "Wirewood Lodge", "Priest of Titania",
                                "Llanowar Elves", "Elvish Mystic" });
    GameState paid = s;
    REQUIRE(TapForCostDirect(paid, Cost(7), /*for_creature=*/false));
    std::vector<std::string> unknown;
    CHECK(manaoracle::MinimalPayments(s, Cost(7), false, &unknown).empty());
    CHECK(std::find_if(unknown.begin(), unknown.end(), [](const std::string& note)
        { return note.find("creature-untap burst on Wirewood Lodge") != std::string::npos; })
        != unknown.end());
}

TEST_CASE("mana oracle: an advance blue tap can fund the next creature after a two-white opener")
{
    EnsureOracleCards();
    // Spirits s30025459: the engine prepays Watery Grave's {U} beside the two
    // white taps for Millicent, then spends that float on White Orchid Phantom.
    // Every source yields one unit, so this is outside the minimal payment set.
    const GameState s = Board({ "Godless Shrine", "Hallowed Fountain", "Watery Grave" });
    const auto bare = manaoracle::MinimalPayments(s, Cost(0, 2), true, nullptr);
    CHECK_FALSE(HasOption(bare, { "Godless Shrine:W", "Hallowed Fountain:W", "Watery Grave:U" }));
    const auto ahead = manaoracle::MinimalPayments(s, Cost(0, 2), true, nullptr,
                                                    false, false, nullptr, nullptr, 0,
                                                    static_cast<std::size_t>(-1), 1);
    CHECK(HasOption(ahead, { "Godless Shrine:W", "Hallowed Fountain:W", "Watery Grave:U" }));
}

TEST_CASE("mana oracle: a fed filter whose feeder also pays is offered (the converter cannot be fed later)")
{
    EnsureOracleCards();
    // Island + Cascade Bluffs paying {U}: Island alone pays, but "Island feeds Bluffs -> {U}{U}" pays AND
    // floats a {U} -- and once the Island is tapped Bluffs has no feeder, so it is not "the same as tapping
    // Bluffs later". The NivMizzetCombo Ponder/Preordain ORACLE-GAP was this option missing.
    const GameState s = Board({ "Island", "Cascade Bluffs" });
    const auto opts = manaoracle::MinimalPayments(s, Cost(0, 0, 1), false, nullptr);
    CHECK(HasOption(opts, { "Island:U" }));
    CHECK(HasOption(opts, { "Island:U", "Cascade Bluffs:UU" }));
}

TEST_CASE("mana oracle: Generator Servant's haste-tagged {C} can be kept floating for a later creature spell")
{
    EnsureOracleCards();
    // Two haste-tagged {C} floating (a cracked Servant) and an Island; a noncreature {1}. Spending a
    // tagged {C} here costs a later creature its haste, so paying with the Island while BOTH stay
    // floating must be one of the options -- the NivMizzetCombo DOMINATED-HASTE shape.
    GameState s = Board({ "Island" });
    s.floating_mana.colorless = 2;
    s.floating_haste_c        = 2;
    const auto opts = manaoracle::MinimalPayments(s, Cost(1), false, nullptr);
    bool kept_both = false;
    for (const manaoracle::PayOption& o : opts)
    { if (Taps(o) == std::vector<std::string>{ "Island:U" } && o.stash_haste == 2) { kept_both = true; } }
    CHECK(kept_both);
    // ...and simply spending the float is one too.
    CHECK(HasOption(opts, {}));
}

TEST_CASE("mana oracle: every listed option really pays (verified), and none is listed twice")
{
    EnsureOracleCards();
    const GameState s = Board({ "Forest", "Forest", "Island", "Brushland" });
    const ManaCost c = Cost(1, 0, 0, 0, 0, 1);
    const auto opts = manaoracle::MinimalPayments(s, c, false, nullptr);
    REQUIRE(!opts.empty());
    for (const manaoracle::PayOption& o : opts)
    {
        GameState sc = s;
        for (const TurnSolver::PreTap& t : o.taps) { REQUIRE(ApplyHumanPreTap(sc, t).empty()); }
        manaoracle::t_float_only = true;
        const bool paid = TapForCostShared(sc, c, false, nullptr, true);
        manaoracle::t_float_only = false;
        CHECK(paid);
    }
    // The two Forests are one class: "Forest + Island" appears once, not once per Forest.
    int forest_island = 0;
    for (const manaoracle::PayOption& o : opts)
    { if (Taps(o) == std::vector<std::string>{ "Forest:G", "Island:U" }) { ++forest_island; } }
    CHECK(forest_island == 1);
}

// Found by the oracle (2026-10-27; docs/design/mana-completeness-oracle.md section 7.1): on an UNARMED
// board TapSourceIntoFloat used to treat every {C} tap of a land with a {C} mode as a painland's painless
// ability and never read tap_self_damage_any_mode, so the payment and the pre-tap took Ancient Tomb for
// free (a real Fungus game: tapped, life stays 20) while the search's plan application charged it -- the
// source of every Fungus DOMINATED-LIFE "+2 life". Both now go through dmgev::PainForTap.
TEST_CASE("mana oracle: a scripted Ancient Tomb tap deals its 2 damage, as the engine's own payment does")
{
    EnsureOracleCards();
    // Ancient Tomb hurts in EVERY mode (tap_self_damage_any_mode): its {C}{C} is not a painland's
    // separate painless {C}. A pre-tap that skipped the damage would make every oracle payment through
    // the Tomb look 2 life better than the engine's, i.e. a false DOMINATED-LIFE.
    GameState eng = Board({ "Ancient Tomb" });
    REQUIRE(TapForCostShared(eng, Cost(2), false, nullptr, true));
    GameState pre = Board({ "Ancient Tomb" });
    const TurnSolver::PreTap t{ "Ancient Tomb", 1, static_cast<int>(Color::Colorless) };
    REQUIRE(ApplyHumanPreTap(pre, t).empty());
    CHECK(eng.players[0].life == 18);
    CHECK(pre.players[0].life == eng.players[0].life);
}

namespace
{
// The EDF viewer game seed 3000, turn 4 board: Conservatory, Mariposa Military Base enchanted by Fertile
// Ground, Shivan Gorge, with Training Grounds ({U}) and Eldrazi Displacer ({2}{W}) in hand.
GameState Edf3000T4()
{
    static const EldraziFlickerProvider prov;
    GameState s = Board({ "Conservatory", "Mariposa Military Base", "Shivan Gorge", "Fertile Ground" });
    s.battlefield[3].aura_attached_to = 2;
    s.deck_has_land_aura = true;
    s.m_provider = &prov;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int n = 100;
    for (const char* nm : { "Training Grounds", "Eldrazi Displacer", "Cloud of Faeries", "Fertile Ground" })
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
    for (int i = 0; i < 20; ++i)
    { Card c = CardDatabase::Instance().Lookup("Brushland")->card; c.m_number = 300 + i; s.players[0].library.push_back(c); }
    return s;
}
Action CastAction(const GameState& s, const char* nm)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = d->card.m_name;
    a.def            = d;
    a.cost           = d->card.m_mana_cost;
    a.is_noncreature = !d->card.IsCreature();
    a.card_mv        = d->card.m_mana_cost.ManaValue();
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == nm) { a.hand_index = i; break; } }
    return a;
}
} // namespace

// THE VIEWER'S "CAN THE SEARCH FIND THIS LINE" (manaoracle::AuditLine). On this board the per-cast payment of
// "Training Grounds, then Eldrazi Displacer" drops the Displacer -- the backtracker over-tap spends Conservatory's {W}
// on the {U} -- while Mariposa's bonus {U} alone pays the Grounds and leaves Conservatory for the Displacer. Three
// per-cast levers pay it, each on its own: the give-back (MTG_PAY_SHRINK), the whole-turn prepay (MTG_PREPAY_COLOURS)
// and the per-payment refine (MTG_PAY_REFINE). With all three off, THE LINE PAYER re-chooses the Training Grounds
// payment and keeps the Displacer, so the engine's own apply casts the whole line. (This case once pinned the
// native payer's drop and the audit's report of it; the native payer is gone since 2026-12-27.)
TEST_CASE("viewer line check: with the per-cast levers off the line payer casts the EDF seed 3000 T4 line")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Training Grounds"), CastAction(s, "Eldrazi Displacer") };
    plan.land_decided = true;
    const std::int8_t saved    = heurarm::t_arm[heurarm::PAY_SHRINK];
    const std::int8_t saved_pc = heurarm::t_arm[heurarm::PREPAY_COLOURS];
    const std::int8_t saved_rf = heurarm::t_arm[heurarm::PAY_REFINE];
    heurarm::t_arm[heurarm::PAY_SHRINK]     = 0;
    heurarm::t_arm[heurarm::PREPAY_COLOURS] = 0;
    heurarm::t_arm[heurarm::PAY_REFINE]     = 0;
    heurarm::t_arm[heurarm::LINE_KEEP_CRIT] = 0;   // bookkeeping only now; off so the line payer alone pays it
    const manaoracle::LineAudit a = manaoracle::AuditLine(s, /*pre=*/true, plan);
    heurarm::t_arm[heurarm::PAY_SHRINK]     = saved;
    heurarm::t_arm[heurarm::PREPAY_COLOURS] = saved_pc;
    heurarm::t_arm[heurarm::PAY_REFINE]     = saved_rf;
    heurarm::t_arm[heurarm::LINE_KEEP_CRIT] = -1;
    REQUIRE(a.audited);
    CHECK(a.engine_full);
    CHECK(a.dropped.empty());
    // ...and nothing it did leaked: the board it was asked about is untouched.
    for (const Permanent& p : s.battlefield) { CHECK_FALSE(p.tapped); }
}

TEST_CASE("viewer line check: with the give-back the search's own payment casts the EDF seed 3000 T4 line")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Training Grounds"), CastAction(s, "Eldrazi Displacer") };
    plan.land_decided = true;
    const manaoracle::LineAudit a = manaoracle::AuditLine(s, /*pre=*/true, plan);
    REQUIRE(a.audited);
    CHECK(a.engine_full);
    CHECK(a.dropped.empty());
}

// THE ORACLE IS A CHECKER: play must be byte-identical with it on or off. It drives the engine's own
// enumeration and applies on copies, on the game's thread, so everything it touched in the engine's per-game
// caches (the plan memos, the breakpoint-continuation cache, the payable-mana cache, the route memos, the
// decision epoch, the work counters) used to stay behind for the play that followed. Mana-clean gate, Bruna
// seed 30003487 gi3487: the T4 main replayed a committed line's positional bp_choice, the bp-enum cache served
// a list a fresh derivation would not, and the oracle's 51st menu apply had changed that cache -- T5 win with
// the oracle off, T4 with it on. TurnSolver::ObserverIsolationScope now stashes all of it for the check's
// duration and puts it back.
TEST_CASE("mana oracle is checker-only: a line check leaves the engine's per-game caches exactly as it found them")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    // Warm the caches the way the search does at this decision: its menu, each entry applied once.
    const std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    REQUIRE_FALSE(menu.empty());
    for (const TurnSolver::Plan& p : menu) { GameState c = s; TurnSolver::ApplyPlan(c, p, /*is_pre_combat=*/true); }
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Training Grounds"), CastAction(s, "Eldrazi Displacer") };
    plan.land_decided = true;
    const std::uint64_t before = TurnSolver::PerGameCacheDigestForTest();
    for (const TurnSolver::Plan& p : menu) { (void)manaoracle::AuditLine(s, /*pre=*/true, p, &menu, 400, /*deep=*/true); }
    (void)manaoracle::AuditLine(s, /*pre=*/true, plan, &menu, 400, /*deep=*/true);
    CHECK(TurnSolver::PerGameCacheDigestForTest() == before);
}

TEST_CASE("observer isolation: the observer starts on empty caches, and closing the scope restores the game's")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    const std::vector<TurnSolver::Plan> menu = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    for (const TurnSolver::Plan& p : menu) { GameState c = s; TurnSolver::ApplyPlan(c, p, /*is_pre_combat=*/true); }
    const std::uint64_t before = TurnSolver::PerGameCacheDigestForTest();
    const std::uint64_t epoch  = TurnSolver::DecisionEpoch();
    {
        TurnSolver::ObserverIsolationScope iso;
        CHECK(TurnSolver::DecisionEpoch() != epoch);
        CHECK(TurnSolver::PerGameCacheDigestForTest() != before);
        {
            TurnSolver::ObserverIsolationScope nested;   // a no-op inside the outer scope
            const std::vector<TurnSolver::Plan> again = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
            CHECK(again.size() == menu.size());
            for (const TurnSolver::Plan& p : again) { GameState c = s; TurnSolver::ApplyPlan(c, p, /*is_pre_combat=*/true); }
        }
        TurnSolver::ClearPerGameCaches();   // even a wholesale clear inside the scope reaches only the observer's
    }
    CHECK(TurnSolver::DecisionEpoch() == epoch);
    CHECK(TurnSolver::PerGameCacheDigestForTest() == before);
}

// MTG_REAL_PAY_SCRIPT never pays a DROP: the search scored the plan by the engine's own apply, the drop included,
// so paying the dropped cast would play a line nobody evaluated (the A/B: 17 slower, 0 faster, 15 of them drops).
// The historical payer (the give-back, the joint colours and the refine off) drops Eldrazi Displacer here; no
// script is offered, and the fixed payer casts both on its own.
TEST_CASE("executor payment script: a dropped cast gets no script -- the drop is the search's apply to fix (MTG_REAL_PAY_SCRIPT)")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Training Grounds"), CastAction(s, "Eldrazi Displacer") };
    plan.land_decided = true;
    heurarm::t_arm[heurarm::PAY_SHRINK]     = 0;
    heurarm::t_arm[heurarm::PREPAY_COLOURS] = 0;
    heurarm::t_arm[heurarm::PAY_REFINE]     = 0;
    std::vector<manaoracle::PayOption> script;
    const bool got = manaoracle::PlanPaymentScript(s, plan, /*pre=*/true, script);
    heurarm::t_arm[heurarm::PAY_SHRINK]     = -1;
    heurarm::t_arm[heurarm::PREPAY_COLOURS] = -1;
    heurarm::t_arm[heurarm::PAY_REFINE]     = -1;
    CHECK_FALSE(got);
    CHECK_FALSE(manaoracle::PlanPaymentScript(s, plan, /*pre=*/true, script));
}

// MTG_REAL_PAY_SCRIPT's dominating script: a LINE-level over-tap the per-payment refine must refuse. Angels seed
// 1100025 gi 24 T2 (census DOMINATED-LAND): Remote Farm up, Seraph Sanctuary to play, Lightning Greaves {2}. The
// greedy pays Sanctuary's {C} and Farm's {W}{W}, floating a {W}; per payment that {W} is a resource the Sanctuary
// cannot re-make, so the refine keeps it -- but the line ends there and the {W} empties. The script pays Greaves
// off the Farm alone and the Sanctuary stays up.
TEST_CASE("executor payment script: a line that floats a unit away is paid by the oracle's dominating script (MTG_REAL_PAY_SCRIPT, Angels s1100025)")
{
    EnsureOracleCards();
    GameState s = Board({ "Remote Farm" });
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = 20;
    int n = 100;
    for (const char* nm : { "Seraph Sanctuary", "Lightning Greaves" })
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Lightning Greaves") };
    plan.land_decided = true;
    plan.land_to_play = "Seraph Sanctuary";
    auto sanctuary_tapped = [](const GameState& g)
    {
        for (const Permanent& p : g.battlefield) { if (p.card.m_name.str() == "Seraph Sanctuary") { return p.tapped; } }
        FAIL("no Seraph Sanctuary on the battlefield");
        return false;
    };
    auto greaves_in = [](const GameState& g)
    {
        for (const Permanent& p : g.battlefield) { if (p.card.m_name.str() == "Lightning Greaves") { return true; } }
        return false;
    };
    {
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        CHECK(greaves_in(g));
        CHECK(sanctuary_tapped(g));   // the line-level over-tap, pinned
    }
    std::vector<manaoracle::PayOption> script;
    std::string what;
    REQUIRE(manaoracle::PlanPaymentScript(s, plan, /*pre=*/true, script, &what));
    CHECK(what.find("dominates") != std::string::npos);
    GameState g = s;
    {
        manaoracle::RealPayScope rp(g, script);
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
    }
    CHECK(greaves_in(g));
    CHECK_FALSE(sanctuary_tapped(g));
}

TEST_CASE("viewer line check: a line the engine's own payment casts in full is search-findable, and nothing more is asked")
{
    EnsureOracleCards();
    const GameState s = Edf3000T4();
    TurnSolver::Plan plan;
    plan.actions      = { CastAction(s, "Eldrazi Displacer") };
    plan.land_decided = true;
    const manaoracle::LineAudit a = manaoracle::AuditLine(s, /*pre=*/true, plan);
    REQUIRE(a.audited);
    CHECK(a.engine_full);
    CHECK(a.dropped.empty());
    CHECK(a.pays.empty());
    CHECK(a.rollback.empty());
}

// THE USEFUL-COLOUR TABLE READS THE DEFINITIONS (EDF seed 3002 T3 ORACLE-GAP). In a game a card in hand
// carries only its name and number, so a table built off Card::m_mana_cost saw no colour but the bill's own,
// and {1}{G} off Conservatory + a Fertile Ground host never offered the Aura's {U} -- the colour a later
// Training Grounds needs. The hand here is built the way a game holds it: costs stripped.
TEST_CASE("mana oracle: a colour only a later card in hand can spend is still offered (costs read from the definitions)")
{
    EnsureOracleCards();
    GameState s = Board({ "Conservatory", "Adarkar Wastes", "Fertile Ground" });
    s.battlefield[2].aura_attached_to = 2;
    s.deck_has_land_aura = true;
    int n = 100;
    for (const char* nm : { "Living Wish", "Training Grounds" })
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number    = n++;
        c.m_mana_cost = ManaCost{};   // as a game holds it
        s.players[0].hand.push_back(c);
    }
    const auto opts = manaoracle::MinimalPayments(s, Cost(1, 0, 0, 0, 0, 1), /*for_creature=*/false, nullptr);
    bool floats_u = false;
    for (const manaoracle::PayOption& o : opts)
    {
        for (const TurnSolver::PreTap& t : o.taps)
        {
            if (t.name != "Adarkar Wastes") { continue; }
            for (int ac : t.aura_colors) { if (ac == static_cast<int>(Color::Blue)) { floats_u = true; } }
        }
    }
    CHECK(floats_u);
}

// A hand whose costs are stripped, as a game holds it: Training Grounds makes {U} a useful colour.
void BlueInHand(GameState& s)
{
    Card c = CardDatabase::Instance().Lookup("Training Grounds")->card;
    c.m_number    = 100;
    c.m_mana_cost = ManaCost{};
    s.players[0].hand.push_back(c);
}

// EDF seed 3353 T8 (an ORACLE-GAP): a tap set that makes more than its bill floats ANY of its units on, not
// the float-only payer's fixed pick. Forest + Wild Growth ({G}{G}) and Plains + Fertile Ground ({W} + any)
// make four for {3}; the WUBRG generic order spends {W} and the bonus before {G}, so without a set-aside
// of the new units the one left over is always a {G} -- never the {U} a later Training Grounds wants.
//
// Two arms. MTG_PAY_HAND_GENERIC (items C+I, default ON) makes the payer itself spend the colour the castable hand
// needs least, so its natural leftover from {G}{G}{W}{U} paying {3} is already the {U}: that payment is recorded with
// no set-aside (ExtendSurplus skips the split equal to the payer's own leftover, and the result key folds the two
// into one option). The property under test -- SOME two-tap payment leaves the {U} floating -- is checked on the
// paid result in both arms; the set-aside path itself (stash.blue == 1) is pinned in the lever-off arm, where the
// payer's leftover is still a {G} and only the set-aside can produce the {U}.
TEST_CASE("mana oracle: a payment that makes more than its bill can float any one of its units")
{
    EnsureOracleCards();
    for (const int lever : { 0, 1 })
    {
        CAPTURE(lever);
        const std::int8_t saved = heurarm::t_arm[heurarm::PAY_HAND_GENERIC];
        heurarm::t_arm[heurarm::PAY_HAND_GENERIC] = static_cast<std::int8_t>(lever);
        GameState s = Board({ "Forest", "Wild Growth", "Plains", "Fertile Ground" });
        s.battlefield[1].aura_attached_to = 1;
        s.battlefield[3].aura_attached_to = 3;
        s.deck_has_land_aura = true;
        BlueInHand(s);
        const auto opts = manaoracle::MinimalPayments(s, Cost(3), /*for_creature=*/false, nullptr);
        bool stashes_u = false;
        bool floats_u  = false;
        for (const manaoracle::PayOption& o : opts)
        {
            if (o.taps.size() != 2) { continue; }
            if (o.stash.blue == 1) { stashes_u = true; }
            // Pay it for real: the taps, the set-aside held out, the bill from what floats, the set-aside back.
            GameState paid = s;
            if (!manaoracle::PerformPayTaps(paid, o)) { continue; }
            ManaPool& f = paid.floating_mana;
            if (f.white < o.stash.white || f.blue < o.stash.blue || f.black < o.stash.black || f.red < o.stash.red
                || f.green < o.stash.green || f.colorless < o.stash.colorless)
            { continue; }
            f.white -= o.stash.white; f.blue -= o.stash.blue; f.black -= o.stash.black;
            f.red -= o.stash.red; f.green -= o.stash.green; f.colorless -= o.stash.colorless;
            if (!TapForCostDirect(paid, Cost(3), /*for_creature=*/false)) { continue; }
            f.white += o.stash.white; f.blue += o.stash.blue; f.black += o.stash.black;
            f.red += o.stash.red; f.green += o.stash.green; f.colorless += o.stash.colorless;
            if (f.blue == 1 && f.Total() == 1) { floats_u = true; }
        }
        CHECK(floats_u);
        if (lever == 0) { CHECK(stashes_u); }
        heurarm::t_arm[heurarm::PAY_HAND_GENERIC] = saved;
    }
}

TEST_CASE("mana oracle: Lake's on-demand crack is distinct from its ordinary black tap")
{
    EnsureOracleCards();
    GameState s = Board({ "Lake of the Dead", "Swamp" });
    s.deck_has_ondemand_sac = true;
    s.scripted_early_ondemand_crack = true;
    const auto opts = manaoracle::MinimalPayments(s, Cost(0, 0, 0, 4), false, nullptr);
    bool found_crack = false;
    for (const manaoracle::PayOption& o : opts)
    {
        if (o.taps.size() != 1 || !o.taps[0].sac_crack) { continue; }
        GameState paid = s;
        REQUIRE(manaoracle::PerformPayTaps(paid, o));
        CHECK(paid.floating_mana.black == 5);   // taps add {B}+{B}{B}{B}{B}; PerformPayTaps does not pay the bill
        CHECK(paid.battlefield.size() == 1);
        CHECK_FALSE(paid.scripted_early_ondemand_crack);
        found_crack = true;
    }
    CHECK(found_crack);

    GameState no_victim = Board({ "Lake of the Dead" });
    no_victim.deck_has_ondemand_sac = true;
    const auto none = manaoracle::MinimalPayments(no_victim, Cost(0, 0, 0, 4), false, nullptr);
    for (const manaoracle::PayOption& o : none)
        for (const TurnSolver::PreTap& t : o.taps) { CHECK_FALSE(t.sac_crack); }
}

TEST_CASE("mana oracle: a Lake crack may sacrifice one Swamp while its twin taps")
{
    EnsureOracleCards();
    GameState s = Board({ "Lake of the Dead", "Lake of the Dead", "Swamp", "Swamp" });
    s.deck_has_ondemand_sac = true;
    s.scripted_early_ondemand_crack = true;
    // Reaper from the Abyss costs {3}{B}{B}{B}. The crack taps Swamp #3
    // before sacrificing it; Swamp #4 remains available for the sixth mana.
    const auto opts = manaoracle::MinimalPayments(s, Cost(3, 0, 0, 3), true, nullptr);
    bool found = false;
    for (const manaoracle::PayOption& o : opts)
    {
        bool crack = false, survivor = false;
        for (const TurnSolver::PreTap& t : o.taps)
        {
            if (t.num == 1 && t.sac_crack) { crack = true; }
            if (t.num == 4 && t.name == "Swamp") { survivor = true; }
        }
        if (!crack || !survivor) { continue; }
        GameState paid = s;
        REQUIRE(manaoracle::PerformPayTaps(paid, o));
        CHECK(std::none_of(paid.battlefield.begin(), paid.battlefield.end(),
                           [](const Permanent& p) { return p.card.m_number == 3; }));
        const auto it = std::find_if(paid.battlefield.begin(), paid.battlefield.end(),
                                     [](const Permanent& p) { return p.card.m_number == 4; });
        REQUIRE(it != paid.battlefield.end());
        CHECK(it->tapped);
        found = true;
        break;
    }
    CHECK(found);
}

// EDF seed 3101 T4 (an ORACLE-GAP): a multi-unit source may pay part of a bill and float the rest when one
// more tap covers what that rest would have paid. Forest {G} + Plains/Fertile Ground {W}+any pays {2}{G}
// exactly, so the minimal search never taps Mariposa beside them; with Mariposa's {C} as well the Fertile
// Ground unit floats on (as {U}, the payer spending {C} and {W} on the generic).
TEST_CASE("mana oracle: one more tap beside a multi-unit source lets its surplus float to a later payment")
{
    EnsureOracleCards();
    GameState s = Board({ "Forest", "Plains", "Fertile Ground", "Mariposa Military Base" });
    s.battlefield[2].aura_attached_to = 2;
    s.deck_has_land_aura = true;
    BlueInHand(s);
    const auto opts = manaoracle::MinimalPayments(s, Cost(2, 0, 0, 0, 0, 1), /*for_creature=*/false, nullptr);
    bool superset = false;
    for (const manaoracle::PayOption& o : opts)
    {
        bool mariposa = false;
        for (const TurnSolver::PreTap& t : o.taps) { if (t.name == "Mariposa Military Base") { mariposa = true; } }
        if (mariposa && o.taps.size() == 3) { superset = true; }
    }
    CHECK(superset);
}

// LAZY STOP (lever (c), USER 2026-11-06): a capped caller asks for at most `max_opts` options, and gets exactly the
// first `max_opts` of the full enumeration, in order -- Realize applies that prefix and nothing past it.
TEST_CASE("mana oracle: a lazily stopped enumeration is a prefix of the full one")
{
    EnsureOracleCards();
    GameState s = Board({ "Forest", "Forest", "Plains", "Island", "Swamp", "Mountain" });
    const auto full = manaoracle::MinimalPayments(s, Cost(2), /*for_creature=*/false, nullptr);
    REQUIRE(full.size() >= 4);
    auto same = [](const manaoracle::PayOption& a, const manaoracle::PayOption& b)
    {
        if (a.taps.size() != b.taps.size() || a.stash.Total() != b.stash.Total()) { return false; }
        for (std::size_t i = 0; i < a.taps.size(); ++i)
        { if (a.taps[i].name != b.taps[i].name || a.taps[i].num != b.taps[i].num) { return false; } }
        return true;
    };
    for (std::size_t k = 1; k <= full.size() + 1; ++k)
    {
        std::vector<std::string> notes;
        const auto lazy = manaoracle::MinimalPayments(s, Cost(2), false, &notes, false, false, nullptr, nullptr, 0, k);
        REQUIRE(lazy.size() == std::min(k, full.size()));
        for (std::size_t i = 0; i < lazy.size(); ++i) { CHECK(same(lazy[i], full[i])); }
        // The stop is not an enumeration cap: no "payment enumeration capped" note.
        for (const std::string& n : notes) { CHECK(n != "payment enumeration capped"); }
    }
}

// Found by the oracle's rollback census (2026-10-27; EDF viewer game seed 3000 T4): a {U} whose only blue
// is Fertile Ground's any-colour bonus on Mariposa Military Base fails the greedy, and the backtracker's
// DFS -- which taps sources in battlefield order and accepts the FIRST covering tap set -- tapped
// Conservatory (G/W, useless for {U}) before reaching Mariposa, so a one-mana spell tapped two lands and
// floated {G}{C}. In the game, Training Grounds then left Eldrazi Displacer's {2}{W} without its {W}
// (APPLY-DROP, rollback depth 1). The per-cast give-back (MTG_PAY_SHRINK) now returns Conservatory.
TEST_CASE("payment: {U} off a Fertile Ground host taps the host alone, not a useless land before it")
{
    EnsureOracleCards();
    GameState s = Board({ "Conservatory", "Mariposa Military Base", "Shivan Gorge", "Fertile Ground" });
    s.battlefield[3].aura_attached_to = 2;   // Fertile Ground on Mariposa Military Base
    s.deck_has_land_aura = true;
    REQUIRE(TapForCostDirect(s, Cost(0, 0, 1), /*for_creature=*/false));
    CHECK_FALSE(s.battlefield[0].tapped);    // Conservatory: its {G}/{W} cannot pay {U}
    CHECK(s.battlefield[1].tapped);
    CHECK(s.floating_mana.Total() == 1);     // Mariposa's own {C}
}

// MTG_PAY_SHRINK=0: the backtracker's first covering tap set, Conservatory as well as the host -- unless the
// per-payment refine (MTG_PAY_REFINE, pinned on here) gives Conservatory back, which it does on its own in a deck
// with no same-phase untapper. EDF holds Cloud of Faeries and Peregrine Drake (deck_has_mana_untapper): there the
// floated unit is worth more than the untapped Conservatory, so the refine keeps the engine's payment (and
// MTG_PAY_SHRINK, default on, is what gives the over-tap back in play).
TEST_CASE("payment: MTG_PAY_SHRINK=0 keeps the backtracker's first covering tap set for a {U}")
{
    EnsureOracleCards();
    for (int refine : { 0, 1 })
    for (bool untapper : { false, true })
    {
        CAPTURE(refine);
        CAPTURE(untapper);
        GameState s = Board({ "Conservatory", "Mariposa Military Base", "Shivan Gorge", "Fertile Ground" });
        s.battlefield[3].aura_attached_to = 2;
        s.deck_has_land_aura = true;
        s.deck_has_mana_untapper = untapper;
        const std::int8_t saved = heurarm::t_arm[heurarm::PAY_SHRINK];
        heurarm::t_arm[heurarm::PAY_SHRINK] = 0;
        heurarm::t_arm[heurarm::PAY_REFINE] = static_cast<std::int8_t>(refine);
        const bool ok = TapForCostDirect(s, Cost(0, 0, 1), /*for_creature=*/false);
        heurarm::t_arm[heurarm::PAY_SHRINK] = saved;
        heurarm::t_arm[heurarm::PAY_REFINE] = -1;
        REQUIRE(ok);
        const bool kept = refine == 0 || untapper;
        CHECK(s.battlefield[0].tapped == kept);
        CHECK(s.battlefield[1].tapped);
        CHECK(s.floating_mana.Total() == (kept ? 2 : 1));
    }
}

// THE FRONTIER PRUNE KEYS A PERMANENT BY WHAT IS ATTACHED TO IT (EDF seed 3003 T5, nine ORACLE-GAPs). Aether Hub #1
// carries Wild Growth; no energy, so both Hubs tap for {C} alone. Fertile Ground onto Hub #1, Trace of Abundance onto
// Adarkar Wastes, then Eldrazi Displacer's {2}{C} blink: the engine pays Fertile Ground off Brushland {G} + Hub #7,
// Trace off Hub #1 (its {C}, Wild Growth's {G}, Fertile Ground's {W}), and the blink off the floating {C} + the Wastes
// carrying Trace's bonus -- seven mana from four lands. The prune read "Hub #1 untapped" (three mana) as covered by
// "Hub #7 untapped" (one), so the board after Fertile Ground's payment off Hub #1 itself -- a Brushland more, a life
// up -- discarded the engine's, and every line the oracle kept was a mana short of the blink.
TEST_CASE("mana oracle: an enchanted land is not its bare twin's equal in the frontier prune (EDF seed 3003 T5)")
{
    EnsureOracleCards();
    static const EldraziFlickerProvider prov;
    GameState s = Board({ "Aether Hub", "Wild Growth", "Brushland", "Eldrazi Displacer", "Adarkar Wastes",
                          "Emiel the Blessed", "Aether Hub", "Essence Depleter" });
    s.battlefield[1].aura_attached_to = 1;
    s.deck_has_land_aura = true;
    s.m_provider = &prov;
    s.turn_number = 5;
    s.players[0].life = 16;
    s.players[1].life = 20;
    int n = 100;
    for (const char* nm : { "Trace of Abundance", "Fertile Ground", "Brushland", "Trace of Abundance" })
    { Card c = CardDatabase::Instance().Lookup(nm)->card; c.m_number = n++; s.players[0].hand.push_back(c); }
    for (int i = 0; i < 20; ++i)
    { Card c = CardDatabase::Instance().Lookup("Brushland")->card; c.m_number = 300 + i; s.players[0].library.push_back(c); }
    Action fg = CastAction(s, "Fertile Ground");     fg.enchant_target = 1;
    Action tr = CastAction(s, "Trace of Abundance"); tr.enchant_target = 5;
    Action bl;
    bl.kind          = Action::Kind::ActivateBlink;
    bl.card_name     = CardDatabase::Instance().Lookup("Eldrazi Displacer")->card.m_name;
    bl.sac_source_id = 4;
    bl.sac_victim_id = 6;
    bl.chosen_x      = 1;
    bl.cost          = Cost(2);
    bl.cost.colorless = 1;
    TurnSolver::Plan plan;
    plan.actions      = { fg, tr, bl };
    plan.land_decided = true;
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// A combat-step Berserk holds the chosen attacker tapped only while its mana is paid, then
// releases it. At that payment frontier the board can look like a main-phase payment that
// tapped the same creature permanently. The latter's extra float must not prune the former:
// Morph seed 30000074 T2 pays Might with Forest and Berserk with Stomping Ground, keeping
// Ignoble Hierarch ready to attack.
TEST_CASE("mana oracle: a combat payment's temporary attacker hold survives frontier pruning")
{
    EnsureOracleCards();
    static const MorphProvider prov;
    GameState s = Board({ "Stomping Ground", "Ignoble Hierarch" });
    s.m_provider = &prov;
    s.turn_number = 2;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 18;
    s.players[1].life = 20;
    int n = 100;
    for (const char* name : { "Might of Old Krosa", "Berserk", "Forest", "Rootbound Crag", "Legion Leadership" })
    {
        Card c = CardDatabase::Instance().Lookup(name)->card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
    Action might = CastAction(s, "Might of Old Krosa");
    Action berserk = CastAction(s, "Berserk");
    might.enchant_target = 2;
    berserk.enchant_target = 2;
    TurnSolver::Plan plan;
    plan.actions = { might, berserk };
    plan.land_decided = true;
    plan.land_to_play = "Forest";
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan, /*scripted_only=*/true));
}

// ---- THE ENUM-GAP PASS'S FALSE POSITIVES (eg1 triage, 2026-10-29; docs/design/mana-completeness-oracle.md 13.5) ------
namespace
{
// Hand cards with distinct ids from 100 on, as a game holds them (costs stripped).
void Hand(GameState& s, const std::vector<std::string>& names)
{
    int n = 100 + static_cast<int>(s.players[0].hand.size());
    for (const std::string& nm : names)
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number    = n++;
        c.m_mana_cost = ManaCost{};
        s.players[0].hand.push_back(c);
    }
}
void SetLibrary(GameState& s, const std::vector<std::string>& names)
{
    int n = 200;
    for (const std::string& nm : names)
    { Card c = CardDatabase::Instance().Lookup(nm)->card; c.m_number = n++; s.players[0].library.push_back(c); }
}
int HandNum(const GameState& s, const char* nm)
{
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == nm) { return c.m_number; } }
    FAIL("not in hand: ", nm);
    return 0;
}
TurnSolver::Plan PlanOf(std::vector<Action> actions)
{
    TurnSolver::Plan p;
    p.actions      = std::move(actions);
    p.land_decided = true;
    return p;
}
} // namespace

// The replay of Supreme Phantom then Usher spends the Chancery's blue unit on
// Phantom's generic pip and leaves its white unit for Usher. The oracle must
// verify the first payment under that same remaining-line bill; otherwise its
// table assumes the white unit was spent and omits the engine's outcome.
TEST_CASE("Spirits: oracle keeps Chancery white floating for a later Usher")
{
    EnsureOracleCards();
    GameState s = Board({ "Island", "Azorius Chancery" });
    static const SpiritsProvider prov;
    s.m_provider = &prov;
    s.players[0].life = 20;
    s.players[1].life = 20;
    for (const char* name : { "Supreme Phantom", "Usher of the Fallen" })
    {
        Card c = CardDatabase::Instance().Lookup(name)->card;
        c.m_number = 100 + static_cast<int>(s.players[0].hand.size());
        s.players[0].hand.push_back(c);
    }
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Supreme Phantom"),
                                           CastAction(s, "Usher of the Fallen") });
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// Giada, Font of Hope: "{T}: Add {W}. Spend this mana only to cast an Angel spell." The oracle's restricted route once
// offered it to ANY creature spell, and paid Bishop of Wings (a Human Cleric) with it -- Angels eg1, two ENUM-GAPs no
// legal payment realises. The paying spell (the frontier's PayingSpellCard) now rides into the table.
TEST_CASE("mana oracle: Giada's Angel-only {W} pays an Angel spell, never another creature spell")
{
    EnsureOracleCards();
    const GameState s = Board({ "Plains", "Giada, Font of Hope" });
    const Card bishop   = CardDatabase::Instance().Lookup("Bishop of Wings")->card;     // {W}{W}, Human Cleric
    const Card valkyrie = CardDatabase::Instance().Lookup("Youthful Valkyrie")->card;   // {1}{W}, Angel
    CHECK(manaoracle::MinimalPayments(s, Cost(0, 2), /*for_creature=*/true, nullptr, false, false, &bishop).empty());
    const auto for_angel = manaoracle::MinimalPayments(s, Cost(1, 1), /*for_creature=*/true, nullptr, false, false, &valkyrie);
    CHECK(HasOption(for_angel, { "Plains:W", "Giada, Font of Hope:W" }));
}

// Generator Servant makes its {C}{C} only through a plan's own SacForMana action (both apply worlds crack it in the
// pre-pass; the payer never does). NivMizzetCombo eg1: 95 of 106 ENUM-GAPs cracked it mid-payment for a plan that
// does not hold the action. The plan WITH the action is the executable form, and is checked on its own.
TEST_CASE("ENUM-GAP: a plan payable only by cracking Generator Servant mid-payment is no gap; the plan with the crack is")
{
    EnsureOracleCards();
    GameState s = Board({ "Island", "Generator Servant" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Tandem Lookout" });
    const TurnSolver::Plan bare = PlanOf({ CastAction(s, "Tandem Lookout") });
    Action sac;
    sac.kind               = Action::Kind::SacForMana;
    sac.card_name          = CardDatabase::Instance().Lookup("Generator Servant")->card.m_name;
    sac.hand_index         = -1;
    sac.ritual_float       = 2;
    sac.chosen_float_color = "C";
    sac.sac_source_id      = 2;
    sac.is_noncreature     = true;
    const TurnSolver::Plan twin = PlanOf({ sac, CastAction(s, "Tandem Lookout") });
    const std::vector<TurnSolver::Plan> none;
    const std::vector<TurnSolver::Plan> observed{ twin };
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, bare, none, &observed).empty());
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, twin, none) == "ENUM-GAP");
}

// Sliver Hive's {5},{T}: create a Sliver. A payment that taps the Hive for the cast strands the activation, and the
// apply's trailing pass skips it without a drop (its source is tapped). Slivers eg1, 34 ENUM-GAPs: "cast Plated Sliver
// + make a token" realised as "cast Plated Sliver" -- a plan on the menu.
TEST_CASE("ENUM-GAP: a realisation that skipped a stale activation stands for the plan without it")
{
    EnsureOracleCards();
    GameState s = Board({ "Sliver Hive", "Sliver Hive", "Plated Sliver" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Plated Sliver" });
    const CardDefinition* hive = CardDatabase::Instance().Lookup("Sliver Hive");
    Action tok;
    tok.kind           = Action::Kind::TapForTokenPay;
    tok.card_name      = hive->card.m_name;
    tok.hand_index     = -1;
    tok.sac_source_id  = 1;
    tok.cost           = hive->params.tap_token_cost.value();
    tok.is_noncreature = true;
    const TurnSolver::Plan cast = PlanOf({ CastAction(s, "Plated Sliver") });
    const TurnSolver::Plan both = PlanOf({ CastAction(s, "Plated Sliver"), tok });
    // The token's {5} is unpayable off two Hives: every paying realisation is "the Hive paid the cast, the token
    // fizzled" -- the cast-only plan, which the enumeration holds (it is checked on its own, or is on the menu).
    const std::vector<TurnSolver::Plan> observed{ cast };
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, both, {}, &observed).empty());
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, both, { cast }).empty());
    // ...and only that: with the cast-only plan nowhere (not on the menu, not enumerated) it IS a lost option.
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, both, {}) == "ENUM-GAP");
}

// Genesis Wave: "reveal the top X, put the permanents onto the battlefield". Selesnya / Landfall eg1, 11 ENUM-GAPs:
// the follow-up cast paid with lands the Wave put onto the battlefield from the library -- payable only because the
// oracle knows the library's order. Five Forests pay the Wave for X = 2; Rampant Growth then needs the two it reveals.
TEST_CASE("ENUM-GAP: a follow-up paid by lands Genesis Wave revealed is HIDDEN-INFO, not a gap")
{
    EnsureOracleCards();
    auto make = [](int forests)
    {
        std::vector<std::string> bf(static_cast<std::size_t>(forests), "Forest");
        GameState s = Board(bf);
        s.players[0].life = 20;
        s.players[1].life = 20;
        Hand(s, { "Genesis Wave", "Rampant Growth" });
        std::vector<std::string> lib{ "Forest", "Forest" };
        for (int i = 0; i < 20; ++i) { lib.push_back(i % 2 ? "Forest" : "Plains"); }
        SetLibrary(s, lib);
        return s;
    };
    auto plan_of = [](const GameState& s)
    {
        Action wave = CastAction(s, "Genesis Wave");
        wave.chosen_x     = 2;
        wave.cost.generic = 2;
        return PlanOf({ wave, CastAction(s, "Rampant Growth") });
    };
    const GameState five = make(5);
    std::string why;
    CHECK(manaoracle::EnumGapVerdict(five, /*pre=*/true, plan_of(five), {}, nullptr, &why) == "HIDDEN-INFO");
    CHECK(why.find("Forest#200") != std::string::npos);
    // With two Forests more on the board the plan pays without the revealed ones: the search goes on past the
    // clairvoyant payments to that one, and it is a gap (nothing on the menu here).
    const GameState seven = make(7);
    CHECK(manaoracle::EnumGapVerdict(seven, /*pre=*/true, plan_of(seven), {}) == "ENUM-GAP");
}

// EDF seed 1100009 gi8 T2 (2 ENUM-GAPs): Wild Growth on the new Brushland, then Cloud of Faeries, pays only Cloud-first.
// The menu holds the same casts with Wild Growth on Adarkar Wastes, which ends with a land more untapped: Brushland's
// {G} pays the Aura, the Wastes' {U} plus its {G} pay Cloud, and Cloud untaps both. USER: "With Adarkar Wastes and
// Brushland you would play Wild Growth first ... I see no need to change the order for that case".
TEST_CASE("ENUM-GAP: a sibling with the land Aura on another host that ends with at least the resources covers the plan")
{
    EnsureOracleCards();
    static const EldraziFlickerProvider prov;
    GameState s = Board({ "Adarkar Wastes", "Brushland" });
    s.battlefield[1].entered_this_turn = true;
    s.players[0].lands_played_this_turn = 1;
    s.deck_has_land_aura = true;
    s.m_provider = &prov;
    s.turn_number = 2;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Wild Growth", "Cloud of Faeries" });
    SetLibrary(s, std::vector<std::string>(20, "Island"));
    auto plan_on = [&](int host)
    {
        Action wg = CastAction(s, "Wild Growth");
        wg.enchant_target = host;
        return PlanOf({ wg, CastAction(s, "Cloud of Faeries") });
    };
    const TurnSolver::Plan on_brushland = plan_on(2);
    std::string why;
    REQUIRE(manaoracle::EnumGapVerdict(s, /*pre=*/true, on_brushland, {}, nullptr, &why) == "ENUM-GAP");
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, on_brushland, { plan_on(1) }).empty());
}

// Colossus Hammer eg1 (4 ENUM-GAPs): Sigarda's Aid, then the Hammer -- whose entry trigger attaches it to the board's
// only creature -- then "equip {8}" onto that creature, which the apply skips as already done and never pays. The
// gate is right that {8} cannot be paid; the realisation is the menu's Aid + Hammer, paid another way.
TEST_CASE("ENUM-GAP: an equip the Equipment's own entry trigger already made stands for the plan without it")
{
    EnsureOracleCards();
    GameState s = Board({ "Mountain", "Plains", "Kor Duelist" });
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Sigarda's Aid", "Colossus Hammer" });
    SetLibrary(s, std::vector<std::string>(20, "Plains"));
    Action eq;
    eq.kind          = Action::Kind::Equip;
    eq.card_name     = CardDatabase::Instance().Lookup("Colossus Hammer")->card.m_name;
    eq.hand_index    = -1;
    eq.cost.generic  = 8;
    eq.sac_source_id = HandNum(s, "Colossus Hammer");
    eq.sac_victim_id = 3;
    const TurnSolver::Plan casts = PlanOf({ CastAction(s, "Sigarda's Aid"), CastAction(s, "Colossus Hammer") });
    const TurnSolver::Plan with_equip = PlanOf({ CastAction(s, "Sigarda's Aid"), CastAction(s, "Colossus Hammer"), eq });
    {
        // (the premise: the Aid really attaches the Hammer on its own)
        GameState g = s;
        TurnSolver::ApplyPlan(g, casts, /*is_pre_combat=*/true);
        bool attached = false;
        for (const Permanent& p : g.battlefield)
        { if (p.card.m_name.str() == "Colossus Hammer" && p.equipped_to == 3) { attached = true; } }
        REQUIRE(attached);
    }
    const std::vector<TurnSolver::Plan> observed{ casts };
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, with_equip, {}, &observed).empty());
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, with_equip, { casts }).empty());
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, with_equip, {}) == "ENUM-GAP");
}

namespace
{
// Angels, mana-clean pass 1 (seed 30010687 gi 10687 T3, APPLY-DROP x208 and the 1,794-flag family around it): Plains,
// Sol Ring, Remote Farm (two depletion counters) and Giada, Font of Hope #7 untapped; a second Giada and Serra the
// Benevolent in hand.
GameState AngelsGiadaSerraBoard()
{
    static const AngelsProvider prov;
    GameState s = Board({ "Plains", "Sol Ring", "Remote Farm", "Giada, Font of Hope" });
    s.turn_number = 3;
    s.m_provider  = &prov;
    s.players[0].life = 20;
    s.players[1].life = 20;
    PutDepletionCounters(s, s.battlefield[2], 2);
    int n = 100;
    for (const char* nm : { "Serra the Benevolent", "Giada, Font of Hope", "Lightstall Inquisitor" })
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
    for (int i = 0; i < 20; ++i)
    { Card c = CardDatabase::Instance().Lookup("Plains")->card; c.m_number = 300 + i; s.players[0].library.push_back(c); }
    return s;
}
} // namespace

TEST_CASE("payment: a {C} left over beside Giada's Angel-only {W} is Sol Ring's, so it floats unrestricted")
{
    EnsureOracleCards();
    GameState s = Board({ "Sol Ring", "Giada, Font of Hope" });
    s.turn_number = 3;
    const Card giada = CardDatabase::Instance().Lookup("Giada, Font of Hope")->card;
    ManaCost bill = giada.m_mana_cost;
    REQUIRE(bill.white == 1);
    REQUIRE(bill.generic == 1);
    {
        SpellSubtypePayScope ps(&giada);
        REQUIRE(TapForCostShared(s, bill, /*for_creature=*/true, nullptr, true));
    }
    CHECK(s.battlefield[0].tapped);
    CHECK(s.battlefield[1].tapped);
    // Giada makes only {W}, and the {W} pip took it: the {C} still floating can only be Sol Ring's.
    CHECK(s.floating_mana.colorless == 1);
    CHECK(s.floating_bigspell_mana.Total() == 0);
}

TEST_CASE("Angels s30010687 T3: Serra the Benevolent and a second Giada both pay (the Angel-only {W} goes to the Angel)")
{
    EnsureOracleCards();
    const GameState s = AngelsGiadaSerraBoard();
    for (int order = 0; order < 2; ++order)
    {
        TurnSolver::Plan plan = order == 0
            ? PlanOf({ CastAction(s, "Serra the Benevolent"), CastAction(s, "Giada, Font of Hope") })
            : PlanOf({ CastAction(s, "Giada, Font of Hope"), CastAction(s, "Serra the Benevolent") });
        const manaoracle::LineAudit a = manaoracle::AuditLine(s, /*pre=*/true, plan);
        INFO("order ", order, " dropped=", a.dropped, " rollback=", a.rollback);
        REQUIRE(a.audited);
        CHECK(a.engine_full);
        CHECK(a.dropped.empty());
    }
}

TEST_CASE("Angels s30001531 T2: Lightning Greaves' {2} off Sol Ring keeps Remote Farm's floating {W} for Lightstall Inquisitor")
{
    EnsureOracleCards();
    static const AngelsProvider prov;
    GameState s = Board({ "Remote Farm" });
    s.turn_number = 2;
    s.m_provider  = &prov;
    s.players[0].life = 20;
    s.players[1].life = 20;
    PutDepletionCounters(s, s.battlefield[0], 2);
    int n = 100;
    for (const char* nm : { "Lightning Greaves", "Lightstall Inquisitor", "Sol Ring" })
    {
        Card c = CardDatabase::Instance().Lookup(nm)->card;
        c.m_number = n++;
        s.players[0].hand.push_back(c);
    }
    for (int i = 0; i < 20; ++i)
    { Card c = CardDatabase::Instance().Lookup("Plains")->card; c.m_number = 300 + i; s.players[0].library.push_back(c); }
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Lightning Greaves"), CastAction(s, "Lightstall Inquisitor"),
                                           CastAction(s, "Sol Ring") });
    const manaoracle::LineAudit a = manaoracle::AuditLine(s, /*pre=*/true, plan);
    INFO("dropped=", a.dropped, " rollback=", a.rollback);
    REQUIRE(a.audited);
    CHECK(a.engine_full);
    CHECK(a.dropped.empty());
}

// A plain land's AGE is not part of the end board (Auras pass1, ORACLE-GAP x11,688 in 98,000 games, every one this
// shape). Seed 30000073 T3: Brushland and Horizon Canopy #2 in play, a second Canopy the land drop, Slippery Bogle and
// the searched Canopy dig. The engine pays the Bogle off the old Canopy and sacrifices the new one to dig, paying the
// {1} with Brushland's painless {C}; the oracle's frontier prune keeps only "new Canopy tapped, old one up" (the two
// frontiers hold the same resources), so its dig sacrifices the OLD copy. Both end on one tapped Canopy, Brushland
// tapped for {C}, a life down -- and differed only in whether the surviving Canopy entered this turn.
TEST_CASE("mana oracle: the surviving copy's age does not tell two end boards apart (Auras Horizon Canopy dig)")
{
    EnsureOracleCards();
    static const AurasProvider prov;
    GameState s = Board({ "Brushland", "Horizon Canopy", "Light-Paws, Emperor's Voice" });
    s.m_provider  = &prov;
    s.turn_number = 3;
    s.players[0].life = 19;
    s.players[1].life = 20;
    Hand(s, { "Horizon Canopy", "Slippery Bogle", "Armadillo Cloak" });
    SetLibrary(s, std::vector<std::string>(20, "Plains"));
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Slippery Bogle") });
    plan.land_to_play = "Horizon Canopy";
    plan.dig_choice   = 1;
    {
        // (the premise: the engine's line digs with the new Canopy and pays the {1} painlessly)
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        int canopies = 0;
        bool survivor_new = true;
        for (const Permanent& p : g.battlefield)
        { if (p.card.m_name.str() == "Horizon Canopy") { ++canopies; survivor_new = p.entered_this_turn; } }
        REQUIRE(canopies == 1);
        REQUIRE(g.players[0].life == 18);
        REQUIRE_FALSE(survivor_new);
    }
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// A breakpoint CONTINUATION's cast section owes its own line (TurnSolver.cpp cont_line_armed; Auras pass1, APPLY-DROP
// x25, every one this shape). Seed 30013411 T4: Forest, Plains, Branchloft Pathway, Kor Spiritdancer (Slippery Bogle
// and a Rancor in play); the land drop is a Pathway as Boulderloft {W}, the plan casts Rancor on Kor. Kor's draw
// re-solves to {Light-Paws, Rancor}. With the continuation unbound, the payer read the line as owing nothing more and
// paid Light-Paws' {1}{W} with Plains + the Branchloft's {G}, the board's last green, so the continuation's Rancor was
// dropped -- while Plains + Boulderloft pay Light-Paws and leave the {G} for it.
TEST_CASE("payment: a breakpoint continuation's first cast keeps the colour its later cast needs (Auras Kor draw)")
{
    EnsureOracleCards();
    static const AurasProvider prov;
    GameState s = Board({ "Forest", "Plains", "Kor Spiritdancer", "Branchloft Pathway", "Slippery Bogle", "Rancor" });
    s.m_provider  = &prov;
    s.turn_number = 4;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.battlefield[5].aura_attached_to = 3;   // Rancor on Kor Spiritdancer
    Hand(s, { "Rancor", "Rancor", "Light-Paws, Emperor's Voice", "Daybreak Coronet", "Branchloft Pathway" });
    SetLibrary(s, { "Horizon Canopy", "Horizon Canopy", "Ethereal Armor", "Plains", "Plains", "Plains", "Plains",
                    "Plains", "Plains", "Plains", "Plains", "Plains", "Plains", "Plains" });
    Action rancor = CastAction(s, "Rancor");
    rancor.enchant_target = 3;
    TurnSolver::Plan plan = PlanOf({ rancor });
    plan.land_to_play = "Branchloft Pathway";
    plan.land_face    = "back";
    GameState g = s;
    TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
    int rancors_in_hand = 0;
    bool light_paws = false;
    for (const Card& c : g.players[0].hand) { if (c.m_name.str() == "Rancor") { ++rancors_in_hand; } }
    for (const Permanent& p : g.battlefield) { if (p.card.m_name.str() == "Light-Paws, Emperor's Voice") { light_paws = true; } }
    REQUIRE(light_paws);              // (the premise: the continuation casts Light-Paws)
    CHECK(rancors_in_hand == 0);      // ...and its Rancor too
    const manaoracle::LineAudit au = manaoracle::AuditLine(s, /*pre=*/true, plan);
    CHECK(au.engine_full);
}

// ---- SLIVERS, mana-clean pass 1 (2026-11-03; docs/design/mana-completeness-oracle.md 13.12) -------------------------
namespace
{
Action AnimateAction(int num)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup("Mutavault");
    Action a;
    a.kind           = Action::Kind::AnimateLand;
    a.card_name      = d->card.m_name;
    a.hand_index     = -1;
    a.sac_source_id  = num;
    a.cost           = d->params.animate_cost.value();
    a.eval           = 1;
    a.is_noncreature = true;
    return a;
}
Action HiveTokenAction(int num)
{
    const CardDefinition* hive = CardDatabase::Instance().Lookup("Sliver Hive");
    Action a;
    a.kind           = Action::Kind::TapForTokenPay;
    a.card_name      = hive->card.m_name;
    a.hand_index     = -1;
    a.sac_source_id  = num;
    a.cost           = hive->params.tap_token_cost.value();
    a.eval           = 1;
    a.is_noncreature = true;
    return a;
}
std::string Joined(const std::vector<std::string>& v)
{
    std::string s;
    for (const std::string& c : v) { s += c + " "; }
    return s;
}
bool Has(const std::vector<std::string>& v, const char* c) { return std::find(v.begin(), v.end(), c) != v.end(); }
} // namespace

// Slivers s30001200 T4 (ORACLE-GAP x125, ~6,000 flags of the family): {animate Mutavault #1 + animate Mutavault #2}. The
// engine pays each animation with the land itself, so both end animated and tapped. The frontier's Pareto prune read
// "#2 pays for #1" and "#1 pays for itself" as one board (both leave one untapped Mutavault) and kept the first, after
// which #2 is tapped and its own animation has no source: the oracle never reproduced the engine (I1).
// The oracle keys a copy the plan names (t_plan_srcs) apart from its twins in the prune (the Vampires KeyedApart fix).
TEST_CASE("mana oracle: two Mutavaults each paying its own animation is among the oracle's outcomes")
{
    EnsureOracleCards();
    GameState s = Board({ "Mutavault", "Mutavault", "Galerider Sliver" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    SetLibrary(s, std::vector<std::string>(20, "Plated Sliver"));
    const TurnSolver::Plan plan = PlanOf({ AnimateAction(1), AnimateAction(2) });
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// Slivers s30001477 T4 (ORACLE-GAP x53): {cast Sinew Sliver + animate Mutavault #3}, the engine paying the Sliver off
// Secluded Courtyard + Mutavault #2 and the animation off #3 itself. The prune kept "#3 pays the Sliver" instead.
TEST_CASE("mana oracle: a Sliver paid off the other Mutavault, the animated one paying itself, is among the outcomes")
{
    EnsureOracleCards();
    GameState s = Board({ "Secluded Courtyard", "Mutavault", "Mutavault", "Plated Sliver" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Sinew Sliver" });
    SetLibrary(s, std::vector<std::string>(20, "Plated Sliver"));
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Sinew Sliver"), AnimateAction(3) });
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// Kithkin seed 30002411 T4: paying Figure's {R/W} ability when it is already
// a 2/2 changes no board field. The unpaid branch leaves more mana, but cannot
// stand in for the paid branch before a later Mutavault animation.
TEST_CASE("mana oracle: an unpaid effect-free Figure activation cannot prune the paid line")
{
    EnsureOracleCards();
    static const KithkinProvider prov;
    GameState s = Board({ "Plains", "Figure of Destiny", "Mutavault", "Metallic Mimic",
                          "Mutavault", "Adaptive Automaton" });
    s.m_provider = &prov;
    s.players[0].life = s.players[1].life = 20;
    s.battlefield[1].card.m_power = 2;
    s.battlefield[1].card.m_toughness = 2;
    s.battlefield[1].card.m_subtypes = { "Kithkin", "Spirit" };
    Hand(s, { "Wizened Cenn", "Plains", "Aether Vial", "Figure of Destiny" });
    SetLibrary(s, std::vector<std::string>(20, "Plains"));

    Action level;
    level.kind = Action::Kind::ActivatePermAbility;
    level.card_name = CardDatabase::Instance().Lookup("Figure of Destiny")->card.m_name;
    level.def = CardDatabase::Instance().Lookup("Figure of Destiny");
    level.sac_source_id = 2;
    level.ability_mode = Action::AbilityMode::FigureTwo;
    level.cost = *level.def->params.figure_two_cost;
    level.chosen_x = 1;
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Aether Vial"), CastAction(s, "Figure of Destiny"),
                                     level, AnimateAction(5) });
    plan.land_to_play = "Plains";
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
}

// Sliver Hive's "{5}, {T}: create a 1/1 Sliver" is an ACTIVATED ABILITY of a land: Ancient Ziggurat's mana ("only to
// cast a creature spell") cannot pay it, and Cavern of Souls pays it only with its {C} face (CR 106.6). Both apply worlds
// paid it as a creature spell (for_creature=true), so a Hive token was bought with Ziggurat mana -- 48 ENUM-GAPs whose
// "paying" realisation was illegal.
TEST_CASE("payment: a Sliver Hive token is never paid with creature-spell-only mana")
{
    EnsureOracleCards();
    {
        GameState s = Board({ "Sliver Hive", "Ancient Ziggurat", "Ancient Ziggurat", "Ancient Ziggurat",
                              "Ancient Ziggurat", "Cavern of Souls", "Plated Sliver" });
        s.players[0].life = 20;
        s.players[1].life = 20;
        const std::size_t before = s.battlefield.size();
        TurnSolver::ApplyPlan(s, PlanOf({ HiveTokenAction(1) }), /*is_pre_combat=*/true);
        CHECK(s.battlefield.size() == before);   // no token: only Cavern's {C} may pay
        CHECK_FALSE(s.battlefield[0].tapped);    // and the Hive is untapped again
    }
    {
        GameState s = Board({ "Sliver Hive", "Cavern of Souls", "Cavern of Souls", "Cavern of Souls",
                              "Unclaimed Territory", "Secluded Courtyard", "Plated Sliver" });
        s.players[0].life = 20;
        s.players[1].life = 20;
        const std::size_t before = s.battlefield.size();
        TurnSolver::ApplyPlan(s, PlanOf({ HiveTokenAction(1) }), /*is_pre_combat=*/true);
        CHECK(s.battlefield.size() == before + 1);   // the five {C} faces pay it
        for (const Permanent& p : s.battlefield) { if (p.card.IsLand()) { CHECK(p.tapped); } }
    }
}

// Slivers s30019665 T4 (APPLY-DROP x15, ~3,700 flags of the family): Hatchery Sliver on the battlefield grants
// replicate. The UNPINNED cast (replicate_count -1: copies made greedily at resolution) of Predatory Sliver spends the
// mana Plated Sliver needed, so {Predatory, Plated} realises as {Predatory + a copy}. The oracle pays both by overpaying
// Predatory (no copy affordable), leaving Mutavault up; the pinned-zero sibling pays Predatory off Mutavault + Cavern
// and leaves Secluded Courtyard up -- incomparable boards, but the sibling's OWN payments include the Mutavault-up one,
// and its own audit vouches for the payment the engine picks there: DROP-COVERED.
TEST_CASE("mana oracle: a replicate drop whose board a same-actions sibling reaches under its own payment is covered")
{
    EnsureOracleCards();
    GameState s = Board({ "Secluded Courtyard", "Sliver Hive", "Mutavault", "Cavern of Souls", "Hatchery Sliver" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Predatory Sliver", "Plated Sliver" });
    SetLibrary(s, std::vector<std::string>(20, "Plated Sliver"));
    const Action pred = CastAction(s, "Predatory Sliver");
    Action pred0 = pred;
    pred0.replicate_count = 0;
    const TurnSolver::Plan unpinned = PlanOf({ pred, CastAction(s, "Plated Sliver") });
    const TurnSolver::Plan pinned0  = PlanOf({ pred0, CastAction(s, "Plated Sliver") });
    // Alone on the menu, the drop is a lost line: a payment of this order realises both casts.
    const std::vector<std::string> alone = manaoracle::PlanVerdict(s, /*pre=*/true, unpinned, { unpinned });
    INFO("alone: ", Joined(alone));
    REQUIRE(Has(alone, "APPLY-DROP"));
    // Beside its pinned-zero sibling it is covered.
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, unpinned, { unpinned, pinned0 });
    INFO("with the sibling: ", Joined(v));
    CHECK_FALSE(Has(v, "APPLY-DROP"));
    CHECK(Has(v, "DROP-COVERED"));
}

TEST_CASE("mana oracle: repeated casts admit exactly bounded six-action order proofs")
{
    EnsureOracleCards();
    GameState s = Board({});
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Diabolic Intent", "Diabolic Intent", "Shadowborn Apostle", "Shadowborn Apostle",
              "Dark Ritual", "Thrumming Stone", "Sire of Insanity" });
    // No source can pay the first cast. The multiset has 6!/(2!2!) = 180 orders,
    // so a PHANTOM verdict requires the oracle to inspect every one.
    const TurnSolver::Plan bounded = PlanOf({ CastAction(s, "Diabolic Intent"), CastAction(s, "Shadowborn Apostle"),
                                               CastAction(s, "Dark Ritual"), CastAction(s, "Thrumming Stone"),
                                               CastAction(s, "Shadowborn Apostle"), CastAction(s, "Diabolic Intent") });
    const auto exact = manaoracle::PlanVerdict(s, true, bounded, { bounded });
    CHECK(Has(exact, "PHANTOM"));
    CHECK_FALSE(Has(exact, "UNMODELED"));

    // Replacing one duplicate leaves 6!/2! = 360 distinct orders: within the PHANTOM claim's bound
    // (kPhantomOrderBound, 5,040 -- the Shadowborn gate's ~1,650 "too many actions" were mostly 360 and 720).
    const TurnSolver::Plan wider = PlanOf({ CastAction(s, "Diabolic Intent"), CastAction(s, "Shadowborn Apostle"),
                                             CastAction(s, "Dark Ritual"), CastAction(s, "Thrumming Stone"),
                                             CastAction(s, "Sire of Insanity"), CastAction(s, "Diabolic Intent") });
    const auto wide = manaoracle::PlanVerdict(s, true, wider, { wider });
    CHECK(Has(wide, "PHANTOM"));
    CHECK_FALSE(Has(wide, "UNMODELED"));

    // Eight distinct casts are 40,320 orders, beyond the full walk's bound but exactly kPhantomClassBound fold
    // classes (no trailing activation, so every order is its own class): the class walk tries them all, PHANTOM.
    GameState s8 = Board({});
    s8.players[0].life = s8.players[1].life = 20;
    Hand(s8, { "Diabolic Intent", "Shadowborn Apostle", "Dark Ritual", "Thrumming Stone", "Sire of Insanity",
               "Culling the Weak", "Abhorrent Overlord", "Reaper from the Abyss", "Demonic Tutor" });
    const TurnSolver::Plan eight = PlanOf({ CastAction(s8, "Diabolic Intent"), CastAction(s8, "Shadowborn Apostle"),
                                             CastAction(s8, "Dark Ritual"), CastAction(s8, "Thrumming Stone"),
                                             CastAction(s8, "Sire of Insanity"), CastAction(s8, "Culling the Weak"),
                                             CastAction(s8, "Abhorrent Overlord"), CastAction(s8, "Reaper from the Abyss") });
    const auto classed = manaoracle::PlanVerdict(s8, true, eight, { eight });
    INFO("eight: ", Joined(classed));
    CHECK(Has(classed, "PHANTOM"));
    CHECK_FALSE(Has(classed, "UNMODELED"));

    // Nine distinct casts are 362,880 orders and classes, beyond both bounds: no NO claim, UNMODELED.
    TurnSolver::Plan beyond = eight;
    beyond.actions.push_back(CastAction(s8, "Demonic Tutor"));
    const auto partial = manaoracle::PlanVerdict(s8, true, beyond, { beyond });
    INFO("beyond: ", Joined(partial));
    CHECK(Has(partial, "UNMODELED"));
    CHECK_FALSE(Has(partial, "PHANTOM"));
}

TEST_CASE("mana oracle: a fixed hand sacrifice victim is not an alternate cast order")
{
    EnsureOracleCards();
    static const ShadowbornProvider provider;
    GameState s = Board({ "Lake of the Dead", "Reaper from the Abyss" });
    s.m_provider = &provider;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Shadowborn Apostle", "Culling the Weak" });
    Action culling = CastAction(s, "Culling the Weak");
    culling.soulfire_own_targets = 100; // the hand Apostle, which must be cast before Culling
    culling.trick_hand_target = "Shadowborn Apostle";
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Shadowborn Apostle"), culling });
    const auto verdict = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    INFO("verdict: ", Joined(verdict));
    CHECK_FALSE(Has(verdict, "APPLY-DROP-ORDER"));
    CHECK(Has(verdict, "PHANTOM"));
}

// THE EQUIP ROUTE'S TAPE (KittyEquipment mana-clean, 2026-11-04). The route's links go through RouteLinkApply: with no
// tape armed (all of play) it is ApplyPlan and nothing else; armed, it records the link -- the board before and after,
// the plan, the DFS frame -- and a DFS branch that does not win is rewound off it.
TEST_CASE("route tape: a link is ApplyPlan, recorded only while the oracle's tape is armed; the DFS rewind drops a branch")
{
    EnsureOracleCards();
    GameState s = Board({ "Plains", "Plains" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Bone Saw", "Accorder's Shield" });
    const TurnSolver::Plan saw    = PlanOf({ CastAction(s, "Bone Saw") });
    GameState plain = s, taped = s;
    REQUIRE(manaoracle::t_route_tape == nullptr);
    TurnSolver::ApplyPlan(plain, saw, /*is_pre_combat=*/true);
    GameState untaped = s;
    manaoracle::RouteLinkApply(untaped, saw, /*in_dfs=*/false);
    CHECK(untaped.battlefield.size() == plain.battlefield.size());
    CHECK(untaped.players[0].hand.size() == plain.players[0].hand.size());

    manaoracle::RouteTape tape;
    manaoracle::t_route_tape = &tape;
    manaoracle::RouteLinkApply(taped, saw, /*in_dfs=*/true);
    REQUIRE(tape.links.size() == 1);
    CHECK(tape.links[0].in_dfs);
    CHECK(tape.links[0].before.players[0].hand.size() == s.players[0].hand.size());
    CHECK(tape.links[0].after.battlefield.size() == plain.battlefield.size());
    CHECK(taped.battlefield.size() == plain.battlefield.size());
    const std::size_t mark = manaoracle::RouteTapeMark();
    const TurnSolver::Plan shield = PlanOf({ CastAction(taped, "Accorder's Shield") });
    manaoracle::RouteLinkApply(taped, shield, /*in_dfs=*/true);
    CHECK(tape.links.size() == 2);
    manaoracle::RouteTapeRewind(mark);
    CHECK(tape.links.size() == 1);
    {
        manaoracle::RouteTapeSuspend trial;   // a trial records nothing
        GameState probe = s;
        manaoracle::RouteLinkApply(probe, saw, /*in_dfs=*/false);
        CHECK(manaoracle::t_route_tape == nullptr);
    }
    CHECK(manaoracle::t_route_tape == &tape);
    CHECK(tape.links.size() == 1);
    manaoracle::t_route_tape = nullptr;
}

// The tap-ahead table (MTG_ORACLE_SCALED_AHEAD): while a cast's additional cost sacrifices an Elf, every scaled dork
// that counts it taps for one more BEFORE the sacrifice than after, and the surplus floats for the main's later casts.
// The plain table offers a paying set plus at most ONE further tap (ExtendSurplus) -- and every count of one class
// (the DFS), so two Priests beside Archdruid is already there. What it never offers is further taps of two DIFFERENT
// scaled classes beside a paying set: {Forest, Forest} paying Natural Order's {G}{G}-part with BOTH Archdruid and
// Priest tapped ahead of Elvish Mystic's sacrifice (three Elves each, six floating, where after the sacrifice they make
// two each). That is the table a re-pay of the earlier payment needs (handoff-stompy-mana.md, LINE_REPAY section).
TEST_CASE("mana oracle: scaled dorks counting the sacrifice victim can all tap ahead of the sacrifice")
{
    EnsureOracleCards();
    GameState s = Board({ "Forest", "Forest", "Elvish Mystic", "Elvish Archdruid", "Priest of Titania" });
    const int victim = s.battlefield[2].card.m_number;
    const std::vector<std::string> both = { "Forest:G", "Forest:G", "Elvish Archdruid:G", "Priest of Titania:G" };
    const auto plain = manaoracle::MinimalPayments(s, Cost(0, 0, 0, 0, 0, 2), false, nullptr);
    const auto ahead = manaoracle::MinimalPayments(s, Cost(0, 0, 0, 0, 0, 2), false, nullptr, false, false, nullptr, nullptr,
                                                   victim);
    CHECK_FALSE(HasOption(plain, both));
    CHECK(HasOption(ahead, both));
    // A victim no scaled dork counts (not an Elf) adds nothing.
    GameState t = Board({ "Forest", "Forest", "Craterhoof Behemoth", "Elvish Archdruid", "Priest of Titania" });
    const auto none = manaoracle::MinimalPayments(t, Cost(0, 0, 0, 0, 0, 2), false, nullptr, false, false, nullptr, nullptr,
                                                  t.battlefield[2].card.m_number);
    CHECK(none.size() == manaoracle::MinimalPayments(t, Cost(0, 0, 0, 0, 0, 2), false, nullptr).size());
}

// StompySurprise mana-clean (APPLY-DROP, seed 31000062 T3 {Elvish Mystic, Natural Order, Worldly Tutor}): Natural
// Order's {2}{G}{G} with its victim Elvish Mystic #2 untapped. The victim's mana is free (MTG_SAC_FODDER_PAYS):
// Mystic + Archdruid (three Elves) pay the bill and the Forest stays up for Worldly Tutor.
TEST_CASE("payment: Natural Order's victim pays before a land (sac-fodder first, scaled Archdruid beside it)")
{
    EnsureOracleCards();
    GameState s = Board({ "Forest", "Elvish Mystic", "Forest", "Elvish Archdruid", "Elvish Mystic" });
    s.deck_has_mana_untapper = false;   // StompySurprise has none: the payment refine may trade a float for a source
    s.battlefield[0].tapped = true;
    s.battlefield[4].entered_this_turn = true;
    Hand(s, { "Worldly Tutor" });
    bool ok = false;
    {
        PaySacVictimScope _psv(s.battlefield[1].card.m_number);
        ok = TapForCostDirect(s, Cost(2, 0, 0, 0, 0, 2), /*for_creature=*/false);
    }
    REQUIRE(ok);
    CHECK(s.battlefield[1].tapped);         // the victim
    CHECK(s.battlefield[3].tapped);         // Archdruid, three Elves
    CHECK_FALSE(s.battlefield[2].tapped);   // the Forest Worldly Tutor needs
}

// StompySurprise mana-clean (DOMINATED-CREATURE, seed 30004002 T3): {Elvish Mystic, Elvish Archdruid} on {Forest,
// Llanowar Elves, Elvish Archdruid}. The whole-turn prepay taps before the first cast resolves, so the Archdruid pays
// for two Elves and the batch's four mana takes all three sources. Mystic is food the Archdruid counts and the board
// without it cannot pay the batch, so the prepay declines (MTG_PREPAY_SCALER_GROWN) and the per-cast payer pays
// Mystic off the Forest, then the Archdruid alone (three Elves) pays {2}{G}: Llanowar Elves stays up to attack.
TEST_CASE("prepay: declines when the batch grows a scaled dork it needs")
{
    EnsureOracleCards();
    auto run = [](int arm, bool* prepaid) -> GameState
    {
        GameState s = Board({ "Forest", "Llanowar Elves", "Elvish Archdruid" });
        Card c1 = CardDatabase::Instance().Lookup("Elvish Mystic")->card;    c1.m_number = 11;
        Card c2 = CardDatabase::Instance().Lookup("Elvish Archdruid")->card; c2.m_number = 12;
        s.players[0].hand = { c1, c2 };
        const std::vector<Action> line = { CastAction(s, "Elvish Mystic"), CastAction(s, "Elvish Archdruid") };
        const std::int8_t saved = heurarm::t_arm[heurarm::PREPAY_SCALER_GROWN];
        heurarm::t_arm[heurarm::PREPAY_SCALER_GROWN] = static_cast<std::int8_t>(arm);
        *prepaid = TurnSolver::BatchPrepayMainCasts(s, line);
        heurarm::t_arm[heurarm::PREPAY_SCALER_GROWN] = saved;
        return s;
    };
    bool prepaid = true;
    const GameState on = run(1, &prepaid);
    CHECK_FALSE(prepaid);
    for (const Permanent& p : on.battlefield) { CHECK_FALSE(p.tapped); }   // a decline leaves the board untouched
    const GameState off = run(0, &prepaid);
    CHECK(prepaid);
    CHECK(off.battlefield[1].tapped);   // the old prepay: Llanowar Elves tapped with the rest
    // No food in the batch: the prepay runs as before.
    GameState t = Board({ "Forest", "Forest", "Llanowar Elves", "Elvish Archdruid" });
    Card w1 = CardDatabase::Instance().Lookup("Worldly Tutor")->card; w1.m_number = 21;
    Card w2 = CardDatabase::Instance().Lookup("Worldly Tutor")->card; w2.m_number = 22;
    t.players[0].hand = { w1, w2 };
    std::vector<Action> line2 = { CastAction(t, "Worldly Tutor"), CastAction(t, "Worldly Tutor") };
    line2[1].hand_index = 1;
    CHECK(TurnSolver::BatchPrepayMainCasts(t, line2));
}

// ---- §2b SAC-FOR-MANA FODDER (Goblins mana-clean gate claude-regate-20261118, 833 ORACLE-GAPs) -----------------------
// The engine's payer eats Goblins through Skirk Prospector ("Sacrifice a Goblin: Add {R}") when the board cannot pay
// otherwise (LiveSacPayOutlet, the fodder-last block). Siege-Gang Commander's "{1}{R}, Sacrifice a Goblin" with every
// land tapped is the gate's top signature: the engine eats two more Goblins for the {1}{R}; the oracle's table had no
// such source ("pay1[(no payment exists)]"). docs/design/goblins-sac-mana-oracle-2026-11-18.md.
namespace
{
GameState SkirkBoard()
{
    GameState s = Board({ "Mountain", "Skirk Prospector", "Siege-Gang Commander", "Goblin Lackey", "Goblin Piledriver" });
    s.deck_has_sac_mana_outlet   = true;
    s.deck_has_endstep_reanimate = false;   // both default true, and a death that pays keeps the payer OFF
    s.deck_has_upkeep_reanimate  = false;   // (SacOutletEatHasValue)
    s.battlefield[0].tapped = true;   // no land up: only bodies can pay
    s.battlefield[3].tapped = true;   // an attacker: a tapped body is still fodder
    s.players[0].life = 20;
    s.players[1].life = 20;
    SetLibrary(s, std::vector<std::string>(20, "Mountain"));
    return s;
}
Action SiegeGangShot(const GameState& s, int victim)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup("Siege-Gang Commander");
    Action a;
    a.kind           = Action::Kind::SacCreatureOutlet;
    a.card_name      = d->card.m_name;
    a.def            = d;
    a.hand_index     = -1;
    a.sac_source_id  = s.battlefield[2].card.m_number;
    a.sac_victim_id  = victim;
    a.is_noncreature = true;
    a.cost           = d->params.sac_creature_cost.value_or(ManaCost{});
    a.direct_damage  = d->params.sac_outlet_damage;
    return a;
}
} // namespace

TEST_CASE("mana oracle: Skirk Prospector's eaten Goblins pay Siege-Gang's {1}{R} (fodder in the audit's table)")
{
    EnsureOracleCards();
    GameState s = SkirkBoard();
    const int sgc = s.battlefield[2].card.m_number, pile = s.battlefield[4].card.m_number;
    // The activation's own source and baked victim are spent (g_pay_sac_spare, as the engine publishes it).
    PaySacSpareScope spare(sgc, pile);
    const ManaCost bill = Cost(1, 0, 0, 0, 1);
    // The payer's own refine / line keep tables (sac_fodder off): no body, so nothing pays.
    CHECK(manaoracle::MinimalPayments(s, bill, false, nullptr).empty());
    const auto opts = manaoracle::MinimalPayments(s, bill, false, nullptr, false, false, nullptr, nullptr, 0,
                                                  static_cast<std::size_t>(-1), 0, /*sac_fodder=*/true);
    // The only bodies left are the tapped Lackey and Skirk itself -- eaten LAST, or its own sacrifice ends the outlet.
    REQUIRE(opts.size() == 1);
    CHECK(HasOption(opts, { "Goblin Lackey:R", "Skirk Prospector:R" }));
    REQUIRE(opts[0].taps.size() == 2);
    CHECK(opts[0].taps[0].sac_fodder);
    CHECK(opts[0].taps[1].name == "Skirk Prospector");
    // Performing it really sacrifices both and floats {R}{R}.
    GameState t = s;
    REQUIRE(manaoracle::PerformPayTaps(t, opts[0]));
    CHECK(t.battlefield.size() == s.battlefield.size() - 2);
    CHECK(t.floating_mana.red == 2);
    CHECK(t.players[0].graveyard.size() == 2);
}

TEST_CASE("mana oracle: a manual pre-tap never eats a body (the fodder face is the oracle's alone)")
{
    EnsureOracleCards();
    GameState s = SkirkBoard();
    TurnSolver::PreTap t;
    t.name = "Goblin Lackey";
    t.num = s.battlefield[3].card.m_number;
    t.color = 3;
    t.sac_fodder = true;
    CHECK_FALSE(ApplyHumanPreTap(s, t).empty());
    CHECK(s.battlefield.size() == 5);
    CHECK(ApplyEnginePreTap(s, t).empty());
    CHECK(s.battlefield.size() == 4);
    CHECK(s.floating_mana.red == 1);
}

TEST_CASE("mana oracle: Siege-Gang's shot paid by eating Goblins is among the oracle's outcomes (Goblins s30125026 T2)")
{
    EnsureOracleCards();
    GameState s = SkirkBoard();
    // A second spare body, so the eaten pair is a CHOICE (Lackey, Lackey #2, Skirk).
    Permanent extra = s.battlefield[3];
    extra.card.m_number = 9;
    extra.tapped = false;
    extra.entered_this_turn = true;
    s.battlefield.push_back(extra);
    const TurnSolver::Plan plan = PlanOf({ SiegeGangShot(s, s.battlefield[4].card.m_number) });
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/false, plan));
}

// ---- THE GOAL FOLD (MTG_ORACLE_GOAL_FOLD; docs/design/goblins-oracle-eat-fold-2026-11-19.md) ---------------------------
// Two Siege-Gang shots paid by eating Goblins through Skirk: after the first {1}{R}, a frontier that ate a body the
// engine's line keeps can never end on the engine's board (the eaten card is in the graveyard for good), so it is not
// expanded -- and the plan's verdict is the unfolded one (covered, nothing to report).
TEST_CASE("mana oracle: the goal fold skips frontiers that ate a body the engine's line keeps (two Siege-Gang shots)")
{
    EnsureOracleCards();
    GameState s = Board({ "Mountain", "Skirk Prospector", "Siege-Gang Commander", "Goblin Lackey", "Goblin Piledriver",
                          "Goblin Lackey", "Goblin King", "Goblin Matron", "Goblin Chieftain" });
    s.deck_has_sac_mana_outlet   = true;
    s.deck_has_endstep_reanimate = false;
    s.deck_has_upkeep_reanimate  = false;
    s.deck_gy_readers            = 0;      // the fold's preconditions (GoalFoldAdmissible): stamped decks only
    s.deck_has_mana_untapper     = false;
    s.deck_has_tap_steal         = false;
    s.deck_has_transform         = false;
    s.battlefield[0].tapped = true;   // no land up: only bodies can pay
    s.battlefield[3].tapped = true;
    s.players[0].life = 20;
    s.players[1].life = 20;
    SetLibrary(s, std::vector<std::string>(20, "Mountain"));
    const TurnSolver::Plan plan = PlanOf({ SiegeGangShot(s, s.battlefield[4].card.m_number),
                                           SiegeGangShot(s, s.battlefield[6].card.m_number) });
    const long long folded0 = manaoracle::GoalFoldedFrontiers(), redo0 = manaoracle::GoalFoldRedos();
    const std::vector<std::string> got = manaoracle::PlanVerdict(s, /*pre=*/false, plan, { plan });
    CHECK(manaoracle::GoalFoldedFrontiers() > folded0);
    CHECK(manaoracle::GoalFoldRedos() == redo0);
    for (const std::string& c : got) { CHECK_MESSAGE(c.rfind("DOMINATED", 0) == 0, "unexpected flag ", c); }
}

TEST_CASE("pay refine: no-trade must retain a painless face even when every tap is needed")
{
    EnsureOracleCards();
    GameState pre = Board({ "Brushland", "Wild Growth" });
    pre.deck_has_mana_untapper = true;
    pre.deck_has_land_aura = true;
    pre.players[0].life = 20;
    pre.battlefield[1].aura_attached_to = pre.battlefield[0].card.m_number;
    // A legal but painful payment: Brushland's {G} plus Wild Growth's {G}
    // pays {1}{G}. Its painless {C} face pays the same bill and saves one life.
    // Both faces net two units, so ceiling == made does NOT imply no improvement.
    const ManaCost bill = Cost(1, 0, 0, 0, 0, 1);
    GameState post = pre;
    TurnSolver::PreTap tap;
    tap.name = "Brushland"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
    REQUIRE(ApplyEnginePreTap(post, tap).empty());
    REQUIRE(PayCostFromFloat(post, bill));
    REQUIRE(post.players[0].life == 19);
    REQUIRE(post.floating_mana.Total() == 0);
    manaoracle::ClearRefineMemoPerGame();
    manaoracle::PayOption option;
    REQUIRE(manaoracle::RefinePayment(pre, post, bill, false, false, option));
    CHECK(Taps(option) == std::vector<std::string>{ "Brushland:C" });
    GameState improved = pre;
    REQUIRE(manaoracle::PerformPayTaps(improved, option));
    REQUIRE(PayCostFromFloat(improved, bill));
    CHECK(improved.players[0].life == 20);
    CHECK(improved.floating_mana.Total() == 0);
}

TEST_CASE("pay refine: life-guard measurement is isolated in the pooled payment memo")
{
    EnsureOracleCards();
    struct RestoreArm
    {
        heurarm::Arm saved = heurarm::t_arm;
        ~RestoreArm() { heurarm::t_arm = saved; manaoracle::ClearRefineMemoPerGame(); }
    } restore;
    heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = 1;
    GameState pre = Board({ "Brushland", "Wild Growth" });
    pre.deck_has_mana_untapper = true;
    pre.deck_has_land_aura = true;
    pre.players[0].life = 20;
    pre.battlefield[1].aura_attached_to = 1;
    const ManaCost bill = Cost(1, 0, 0, 0, 0, 1);
    GameState post = pre;
    TurnSolver::PreTap tap;
    tap.name = "Brushland"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
    REQUIRE(ApplyEnginePreTap(post, tap).empty());
    REQUIRE(PayCostFromFloat(post, bill));
    REQUIRE(post.players[0].life == 19);
    struct Mode { int bound, life_guard, diagnostic; bool refines; };
    const std::array<Mode,6> modes{{ {1,1,0,true}, {1,0,0,false}, {1,1,0,true},
                                   {0,0,0,true}, {0,0,1,true}, {1,1,0,true} }};
    manaoracle::ClearRefineMemoPerGame();
    for (const Mode& mode : modes)
    {
        CAPTURE(mode.bound); CAPTURE(mode.life_guard); CAPTURE(mode.diagnostic);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND] = static_cast<std::int8_t>(mode.bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD] = static_cast<std::int8_t>(mode.life_guard);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG] = static_cast<std::int8_t>(mode.diagnostic);
        manaoracle::PayOption option;
        const bool found = manaoracle::RefinePayment(pre, post, bill, false, false, option);
        REQUIRE(found == mode.refines); // No memo clear between policy changes.
        if (found)
        {
            CHECK(Taps(option) == std::vector<std::string>{ "Brushland:C" });
            GameState improved = pre;
            REQUIRE(manaoracle::PerformPayTaps(improved, option));
            REQUIRE(PayCostFromFloat(improved, bill));
            CHECK(improved.players[0].life == 20);
        }
    }
}

TEST_CASE("pay refine: no-trade must retain an energy-free face even when every tap is needed")
{
    EnsureOracleCards();
    GameState pre = Board({ "Aether Hub", "Wild Growth" });
    pre.deck_has_mana_untapper = true;
    pre.deck_has_land_aura = true;
    pre.players[0].energy_counters = 1;
    pre.battlefield[1].aura_attached_to = 1;
    const ManaCost bill = Cost(1, 0, 0, 0, 0, 1);
    GameState post = pre;
    TurnSolver::PreTap tap;
    tap.name = "Aether Hub"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
    REQUIRE(ApplyEnginePreTap(post, tap).empty());
    REQUIRE(PayCostFromFloat(post, bill));
    REQUIRE(post.players[0].energy_counters == 0);
    manaoracle::ClearRefineMemoPerGame();
    manaoracle::PayOption option;
    REQUIRE(manaoracle::RefinePayment(pre, post, bill, false, false, option));
    CHECK(Taps(option) == std::vector<std::string>{ "Aether Hub:C" });
}

TEST_CASE("pay refine: resource guard preserves energy for the next blue payment")
{
    EnsureOracleCards();
    struct RestoreArm
    {
        heurarm::Arm saved = heurarm::t_arm;
        ~RestoreArm() { heurarm::t_arm = saved; manaoracle::ClearRefineMemoPerGame(); }
    } restore;
    heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG] = 0;
    for (int life_guard : { 0, 1 })
    for (int bound : { 0, 1 })
    {
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD] = static_cast<std::int8_t>(life_guard);
        INFO("resource-guarded no-trade bound = ", bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND] = static_cast<std::int8_t>(bound);
        GameState pre = Board({ "Aether Hub", "Wild Growth" });
        pre.deck_has_mana_untapper = true;
        pre.deck_has_land_aura = true;
        pre.players[0].energy_counters = 1;
        pre.battlefield[1].aura_attached_to = 1;
        const ManaCost first_bill = Cost(1, 0, 0, 0, 0, 1);
        GameState paid = pre;
        TurnSolver::PreTap tap;
        tap.name = "Aether Hub"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
        REQUIRE(ApplyEnginePreTap(paid, tap).empty());
        REQUIRE(PayCostFromFloat(paid, first_bill));
        REQUIRE(paid.players[0].energy_counters == 0);
        REQUIRE(paid.floating_mana.Total() == 0);
        manaoracle::ClearRefineMemoPerGame();
        manaoracle::PayOption option;
        const bool refined = manaoracle::RefinePayment(pre, paid, first_bill, false, false, option);
        REQUIRE(refined);
        if (refined)
        {
            CHECK(Taps(option) == std::vector<std::string>{ "Aether Hub:C" });
            paid = pre;
            REQUIRE(manaoracle::PerformPayTaps(paid, option));
            REQUIRE(PayCostFromFloat(paid, first_bill));
        }
        CHECK(paid.players[0].energy_counters == 1);
        CHECK(paid.floating_mana.Total() == 0);
        // The next turn untaps the Hub. No new source or energy arrives.
        // Use the actual shared payer: only the preserved energy can supply {U};
        // the free face and Wild Growth supply {C}{G}, which cannot pay it.
        ++paid.turn_number;
        paid.battlefield[0].tapped = false;
        CHECK(TapForCostDirect(paid, Cost(0, 0, 1), false));
    }
}

TEST_CASE("pay refine: zero-net conversion must stay untapped for the next colored payment")
{
    EnsureOracleCards();
    struct RestoreArm
    {
        heurarm::Arm saved = heurarm::t_arm;
        ~RestoreArm() { heurarm::t_arm = saved; manaoracle::ClearRefineMemoPerGame(); }
    } restore;
    for (int life_guard : { 0, 1 })
    for (int bound : { 0, 1, 2 })
    {
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_LIFE_GUARD] = static_cast<std::int8_t>(life_guard);
        INFO("resource/positive-source-guarded no-trade mode (OFF/ON/DIAG) = ", bound);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND] = static_cast<std::int8_t>(bound == 1);
        heurarm::t_arm[heurarm::PAY_REFINE_NOTRADE_BOUND_DIAG] = static_cast<std::int8_t>(bound == 2);
        GameState pre = Board({ "Forest", "Arcum's Astrolabe", "Forest", "Wild Growth" });
        pre.deck_has_mana_untapper = true;
        pre.deck_has_land_aura = true;
        pre.battlefield[3].aura_attached_to = 1;
        const ManaCost first_bill = Cost(1);
        GameState paid = pre;
        TurnSolver::PreTap tap;
        tap.name = "Forest"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
        REQUIRE(ApplyEnginePreTap(paid, tap).empty());
        tap.name = "Arcum's Astrolabe"; tap.num = 2; tap.color = static_cast<int>(Color::Blue);
        REQUIRE(ApplyEnginePreTap(paid, tap).empty());
        REQUIRE(PayCostFromFloat(paid, first_bill));
        REQUIRE(paid.floating_mana.Total() == 1);
        REQUIRE(paid.floating_mana.green == 1);
        // Two newly tapped sources and new surplus meet PayRefineAfter's
        // automatic trigger; this is not outside its current calling domain.
        REQUIRE(paid.battlefield[0].tapped);
        REQUIRE(paid.battlefield[1].tapped);
        REQUIRE(paid.floating_mana.Total() > pre.floating_mana.Total());
        REQUIRE(paid.players[0].life == pre.players[0].life);
        REQUIRE(paid.players[0].energy_counters == pre.players[0].energy_counters);
        manaoracle::ClearRefineMemoPerGame();
        manaoracle::PayOption option;
        const bool refined = manaoracle::RefinePayment(pre, paid, first_bill, false, false, option);
        REQUIRE(refined);
        if (refined)
        {
            CHECK(Taps(option) == std::vector<std::string>{ "Forest:G" });
            paid = pre;
            REQUIRE(manaoracle::PerformPayTaps(paid, option));
            REQUIRE(PayCostFromFloat(paid, first_bill));
        }
        CHECK_FALSE(paid.battlefield[1].tapped);
        // No turn boundary: green float or the other Forest feeds Astrolabe to pay
        // {U}. The conversion adds zero net mana, but preserving it matters.
        CHECK(TapForCostDirect(paid, Cost(0, 0, 1), false));
    }
}

TEST_CASE("pay refine: a legacy untapper payment can exceed the manual-face table's ceiling")
{
    EnsureOracleCards();
    GameState pre = Board({ "Forest", "Arbor Elf", "Wild Growth" });
    pre.deck_has_land_aura = true;
    pre.deck_has_mana_untapper = true;
    pre.battlefield[2].aura_attached_to = 1;
    // BuildSources asks the human offer: the literal untap is not a mana face.
    // ApplyEnginePreTap retains the legacy payer projection for existing decks.
    const HumanPreTapOffer offer = HumanPreTapOfferFor(pre, pre.battlefield[1]);
    CHECK(offer.free_faces.empty());
    CHECK(offer.fed_faces.empty());
    GameState post = pre;
    TurnSolver::PreTap tap;
    tap.name = "Forest"; tap.num = 1; tap.color = static_cast<int>(Color::Green);
    REQUIRE(ApplyEnginePreTap(post, tap).empty());
    CHECK(post.floating_mana.Total() == 2);
    tap.name = "Arbor Elf"; tap.num = 2;
    REQUIRE(ApplyEnginePreTap(post, tap).empty());
    REQUIRE(post.floating_mana.Total() == 4);
    const ManaCost bill = Cost(2);
    REQUIRE(PayCostFromFloat(post, bill));
    REQUIRE(post.floating_mana.Total() == 2);
    const auto options = manaoracle::MinimalPayments(pre, bill, false, nullptr);
    REQUIRE(!options.empty());
    // acc8fb996 (shared branch) models a ready land untapper as an oracle source, so Arbor Elf now has a projected
    // face of its own; the Forest-alone payment must still be offered and realise exactly the bill.
    bool forest_alone = false;
    for (const auto& option : options)
    {
        GameState trial = pre;
        REQUIRE(manaoracle::PerformPayTaps(trial, option));
        if (Taps(option) == std::vector<std::string>{ "Forest:G" })
        { forest_alone = true; CHECK(trial.floating_mana.Total() == 2); }
    }
    CHECK(forest_alone);
    manaoracle::ClearRefineMemoPerGame();
    manaoracle::PayOption option;
    CHECK_FALSE(manaoracle::RefinePayment(pre, post, bill, false, false, option));
}

// THE REFINE'S RELEASE BOUND (ManaOracle.cpp RefinePaymentImpl; Maze's End F5R). A whole-line {7}{G} over seven Gates --
// Baldur's Gate's {2},{T}: X of one colour, Talon Gates' {1},{T}: any colour -- that the payer pays with every Gate
// tapped. The eager enumeration spends most of its 4,096 probes on Talon / Baldur's fed extensions of sets whose release
// cannot win, so the cap cuts it. The release bound parks those extensions and stops growing sets that cannot win:
// where the eager enumeration finishes it returns the same option, and where it was capped the bound reaches at least
// as far. Measured on 708,515 game refines (MTG_PAY_REFINE_BOUND_VERIFY): 227 differed, each one an eager refine
// that was capped with nothing found and a bound refine that found a release.
// This board does NOT become order-free: the payer's own taps differ by order (six or seven Gates), and in several
// orders BOTH enumerations still reach the cap before any release (the paying sets here all need a fed converter, so
// no best is known for the bound to prune against). It pins "never worse than eager" in every order.
namespace
{
int RefineRelease(const GameState& pre, const ManaCost& bill, int& eager_rel, bool& paid)
{
    GameState post = pre;
    {
        heurarm::t_arm[heurarm::PAY_REFINE] = 0;
        paid = TapForCostShared(post, bill, /*for_creature=*/false, nullptr, /*honor_legacy_cco=*/true);
        heurarm::t_arm[heurarm::PAY_REFINE] = -1;
    }
    if (!paid) { return -1; }
    auto release = [&](const manaoracle::PayOption& o)
    {
        int n = 0;
        for (const Permanent& p : post.battlefield)
        {
            if (!p.tapped) { continue; }
            bool tapped_by_o = false;
            for (const TurnSolver::PreTap& t : o.taps) { if (t.num == p.card.m_number) { tapped_by_o = true; } }
            if (!tapped_by_o) { ++n; }
        }
        return n;
    };
    manaoracle::PayOption eo;
    heurarm::t_arm[heurarm::PAY_REFINE_LAZY] = 0;   // the eager enumeration (no release bound)
    heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = 0;
    eager_rel = manaoracle::RefinePayment(pre, post, bill, false, false, eo) ? release(eo) : 0;
    heurarm::t_arm[heurarm::PAY_REFINE_LAZY] = -1;
    manaoracle::PayOption o;
    const int rel = manaoracle::RefinePayment(pre, post, bill, false, false, o) ? release(o) : 0;
    heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = -1;
    return rel;
}
} // namespace

TEST_CASE("pay refine: the release bound never releases fewer Gates than the eager enumeration, in any battlefield order (Maze's End F5R)")
{
    EnsureOracleCards();
    const std::vector<std::string> gates = { "Planar Nexus", "Gond Gate", "Boros Guildgate", "Baldur's Gate",
                                             "Talon Gates of Madara", "Sea Gate", "Citadel Gate" };
    for (std::size_t r = 0; r < gates.size(); ++r)
    {
        std::vector<std::string> order;
        for (std::size_t k = 0; k < gates.size(); ++k) { order.push_back(gates[(r + k) % gates.size()]); }
        GameState s = Board(order);
        for (Permanent& p : s.battlefield)
        {
            if (p.card.m_name.str() == "Sea Gate") { p.chosen_color = static_cast<int8_t>(Color::Green); }
            if (p.card.m_name.str() == "Citadel Gate") { p.chosen_color = static_cast<int8_t>(Color::Black); }
        }
        // Every colour useful (the deck's spells span all five), as in the Maze's End games.
        for (const char* n : { "Guild Summit", "Gates Ablaze", "Sylvan Scrying", "Archdruid's Charm", "Manabond" })
        {
            const CardDefinition* d = CardDatabase::Instance().Lookup(n);
            REQUIRE(d != nullptr);
            Card c = d->card; c.m_number = 100 + static_cast<int>(s.players[0].library.size());
            s.players[0].library.push_back(c);
        }
        int eager = 0; bool paid = false;
        const int rel = RefineRelease(s, Cost(7, 0, 0, 0, 0, 1), eager, paid);
        MESSAGE("rotation ", r, ": paid ", paid, " bound release ", rel, ", eager release ", eager);
        REQUIRE(paid);
        CHECK(rel >= eager);
    }
}

// ---- MAZE'S END, mana-clean gate claude-queue-20261119i (2026-11-20; docs/design/maze-oracle-gate-2026-11-20.md) -------
// Guild Summit's ETB taps N Gates (N searched, WHICH by the provider's Gate order). The oracle could not drive that
// pick, so every outcome with a Summit resolution was "an engine tap outside any payment" and gave no verdict
// (139,000 of the gate's 139,380 Maze's End UNMODELED). The pick is now the oracle's scripted NON-MANA TAP CHOICE.
namespace
{
GameState SummitBoard()
{
    GameState s = Board({ "Azorius Guildgate", "Dimir Guildgate", "Golgari Guildgate", "Selesnya Guildgate",
                          "Izzet Guildgate", "Gruul Guildgate" });
    s.turn_number = 4;
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Guild Summit" });
    SetLibrary(s, std::vector<std::string>(12, "Forest"));
    return s;
}
TurnSolver::Plan SummitPlan(const GameState& s, int tap_n)
{
    Action summit = CastAction(s, "Guild Summit");
    summit.chosen_x = tap_n + 1;   // the ETB choice axis: N + 1 (TurnSolver CollectActions)
    TurnSolver::Plan plan = PlanOf({ summit });
    plan.land_to_play.clear();
    return plan;
}
int TappedGates(const GameState& g)
{
    int n = 0;
    for (const Permanent& p : g.battlefield) { if (p.card.IsLand() && p.tapped) { ++n; } }
    return n;
}
} // namespace

TEST_CASE("mana oracle: Guild Summit's choice of WHICH Gates to tap is driven, so its outcome is a verdict (Maze's End gate)")
{
    EnsureOracleCards();
    static const MazesEndProvider prov;
    GameState s = SummitBoard();
    s.m_provider = &prov;
    const TurnSolver::Plan plan = SummitPlan(s, 2);   // pay {2}{U} with three Gates, then tap two of the other three
    {
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(TappedGates(g) == 5);                   // (the premise: the ETB tapped two Gates)
        REQUIRE(g.players[0].cards_drawn_this_turn == 2);   // ...and drew two (the playout then plays a Forest)
    }
    // Every outcome the engine reaches is one the oracle reaches with nothing the engine chose on its own.
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan, /*scripted_only=*/true));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    CHECK(std::find(v.begin(), v.end(), "UNMODELED") == v.end());
    CHECK(std::find(v.begin(), v.end(), "ORACLE-GAP") == v.end());
}

TEST_CASE("mana oracle: a FORCED Summit tap (every untapped Gate) is the line's own, never an unscripted engine tap")
{
    EnsureOracleCards();
    static const MazesEndProvider prov;
    GameState s = SummitBoard();
    s.m_provider = &prov;
    const TurnSolver::Plan plan = SummitPlan(s, 3);   // the three Gates the payment leaves: no choice
    {
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        REQUIRE(TappedGates(g) == 6);
    }
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan, /*scripted_only=*/true));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    CHECK(std::find(v.begin(), v.end(), "UNMODELED") == v.end());
}

TEST_CASE("mana oracle: WHICH lands Hidden Strings untaps is driven, so its outcome is a verdict (Cipher)")
{
    EnsureOracleCards();
    // Two lands pay {1}{U}; three different lands are then tapped and two come back: a real pick the oracle left UNMODELED.
    GameState s = Board({ "Island", "Forest", "Breeding Pool" });
    s.turn_number = 4;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.battlefield[2].tapped = true;
    Hand(s, { "Hidden Strings" });
    SetLibrary(s, std::vector<std::string>(12, "Forest"));
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Hidden Strings") });
    plan.land_to_play.clear();
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan, /*scripted_only=*/true));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    CHECK(std::find(v.begin(), v.end(), "UNMODELED") == v.end());
    CHECK(std::find(v.begin(), v.end(), "ORACLE-GAP") == v.end());
}

TEST_CASE("Cipher: Hands of Binding and Hidden Strings go before a Reservoir only their untap can pay for")
{
    EnsureOracleCards();
    // Seed 7310026 gi25 T5: Reservoir first takes all four mana and both spells are dropped. Hands, then Strings untapping
    // the two Growth Chambers, then the Reservoir pays everything (USER 2026-12-24: the Strings move ahead when they pay).
    static const CipherProvider prov;
    GameState s = Board({ "Simic Growth Chamber", "Island", "Invisible Stalker", "Forest", "Simic Growth Chamber" });
    s.m_provider = &prov;
    s.turn_number = 5;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.battlefield[4].tapped = s.battlefield[4].entered_this_turn = true;
    Permanent opp;
    opp.card = CardDatabase::Instance().Lookup("Birds of Paradise")->card;
    opp.card.m_number = 900;
    opp.controller_index = opp.owner_index = 1;
    s.battlefield.push_back(opp);
    Hand(s, { "Aetherflux Reservoir", "Hands of Binding", "Hidden Strings" });
    SetLibrary(s, std::vector<std::string>(12, "Forest"));
    Action hands = CastAction(s, "Hands of Binding");
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Aetherflux Reservoir"), hands, CastAction(s, "Hidden Strings") });
    plan.land_to_play.clear();
    TurnSolver::ApplyPlan(s, plan, /*pre_combat=*/true);
    CHECK(s.players[0].hand.empty());
    bool reservoir = false;
    for (const Permanent& p : s.battlefield) { reservoir |= p.card.m_name.str() == "Aetherflux Reservoir"; }
    CHECK(reservoir);
}

TEST_CASE("Cipher: a Growth Chamber played before Hidden Strings counts when the cast order is chosen")
{
    EnsureOracleCards();
    // The order is chosen before the Chamber lands. Seed 7320016 gi15 T3: two Breeding Pools, the plan's Chamber returns one
    // (its mana floats), Hidden Strings untaps the other and the Chamber, and those pay Silhana Ledgewalker and Ponder.
    // Seed 7310026 gi25 T5: the same with Hands of Binding and an Aetherflux Reservoir. Both kept the creature / artifact first and
    // dropped the Strings (USER 2026-12-24: the Strings move ahead when their untap pays).
    struct Case { std::vector<std::string> board, hand, casts; };
    const std::vector<Case> cases = {
        { { "Breeding Pool", "Breeding Pool", "Invisible Stalker" },
          { "Silhana Ledgewalker", "Ponder", "Simic Growth Chamber", "Hidden Strings" },
          { "Silhana Ledgewalker", "Hidden Strings", "Ponder" } },
        { { "Simic Growth Chamber", "Island", "Invisible Stalker", "Forest" },
          { "Aetherflux Reservoir", "Hands of Binding", "Hidden Strings", "Simic Growth Chamber" },
          { "Aetherflux Reservoir", "Hands of Binding", "Hidden Strings" } },
    };
    static const CipherProvider prov;
    for (const Case& c : cases)
    {
        CAPTURE(c.casts.front());
        bool all_cast = false;
        for (int bounce = -1; bounce < 4; ++bounce)   // which land the Chamber returns is searched: one of them pays
        {
            GameState s = Board(c.board);
            s.m_provider = &prov;
            s.turn_number = 5;
            s.players[0].life = s.players[1].life = 20;
            Permanent opp;
            opp.card = CardDatabase::Instance().Lookup("Birds of Paradise")->card;
            opp.card.m_number = 900;
            opp.controller_index = opp.owner_index = 1;
            s.battlefield.push_back(opp);
            Hand(s, c.hand);
            SetLibrary(s, std::vector<std::string>(12, "Forest"));
            std::vector<Action> acts;
            for (const std::string& n : c.casts) { acts.push_back(CastAction(s, n.c_str())); }
            TurnSolver::Plan plan = PlanOf(acts);
            plan.land_decided  = true;
            plan.land_to_play  = "Simic Growth Chamber";
            plan.land_slot     = TurnSolver::KarooSlotBefore(1, /*every=*/false);
            plan.bounce_choice = bounce;
            TurnSolver::ApplyPlan(s, plan, /*pre_combat=*/true);
            bool left = false;
            for (const Card& h : s.players[0].hand)
            { left |= std::find(c.casts.begin(), c.casts.end(), h.m_name.str()) != c.casts.end(); }
            all_cast |= !left;
        }
        CHECK(all_cast);
    }
}

TEST_CASE("Cipher: two Hidden Strings and a two-drop off two lands are on the menu (each Strings untaps both)")
{
    EnsureOracleCards();
    static const CipherProvider prov;
    GameState s = Board({ "Botanical Sanctum", "Botanical Sanctum" });
    s.m_provider = &prov;
    s.turn_number = 2;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    Hand(s, { "Hidden Strings", "Silhana Ledgewalker", "Hidden Strings" });
    SetLibrary(s, std::vector<std::string>(12, "Forest"));
    bool all_three = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        int casts = 0;
        for (const Action& a : p.actions) { casts += a.kind == Action::Kind::CastFromHand; }
        all_three |= casts == 3;
    }
    CHECK(all_three);
}

TEST_CASE("line payer: Lotus Bloom is cracked early when its three mana pay two spells of the line (Wild Pair)")
{
    EnsureOracleCards();
    static const WildPairProvider prov;
    GameState s = Board({ "Rushwood Grove", "Subterranean Hangar", "Subterranean Hangar", "Lotus Bloom" });
    s.m_provider = &prov;
    s.turn_number = 4;
    s.players[0].life = s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    s.battlefield[0].storage_counters = 2;
    s.battlefield[1].storage_counters = 1;
    s.battlefield[2].storage_counters = 1;
    Hand(s, { "Rhonas the Indomitable", "Sterling Grove" });
    SetLibrary(s, std::vector<std::string>(12, "Hickory Woodlot"));
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Rhonas the Indomitable"), CastAction(s, "Sterling Grove") });
    plan.land_to_play.clear();
    TurnSolver::ApplyPlan(s, plan, /*pre_combat=*/true);
    CHECK(s.players[0].hand.empty());
}

TEST_CASE("Lotus Bloom: a real decision that cannot tell the two apart suspends it, and the hold stays on the menu (Wild Pair)")
{
    EnsureOracleCards();
    // Seed 20280408 gi407 (2HG): turn 1's suspend tied with holding the card, the hold was played, and the kill came a turn later.
    static const WildPairProvider prov;
    GameState s = Board({});
    s.m_provider = &prov;
    s.turn_number = 1;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Lotus Bloom", "Hickory Woodlot", "Wild Pair" });
    SetLibrary(s, std::vector<std::string>(12, "Hickory Woodlot"));
    const auto suspends = [](const TurnSolver::Plan& p)
    { return std::any_of(p.actions.begin(), p.actions.end(), [](const Action& a) { return a.kind == Action::Kind::Suspend; }); };
    bool hold = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true)) { hold |= !suspends(p); }
    CHECK(hold);
    CHECK(suspends(TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/2, /*max_turns=*/8)));
}

TEST_CASE("line payer: two plain lands feed Three Tree City under an early cast (Merfolk Turns)")
{
    EnsureOracleCards();
    // Seed 7310040 gi39 T6: the City's {2} has to be fed while the cheap spell is paid, because afterwards only one other
    // land is left. The payer tried one feeding land, never two, and dropped the last cast.
    GameState s = Board({ "Island", "Island", "Rogue's Passage", "Three Tree City", "Tidal Warrior", "Tidal Warrior",
                          "Tidal Warrior", "Stonybrook Banneret", "Silvergill Douser", "Silvergill Douser" });
    s.battlefield[3].chosen_subtype_id = SubtypeRegistry::Instance().Id("Merfolk");
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Stonybrook Banneret", "Deeproot Pilgrimage", "Wanderwine Prophets" });
    SetLibrary(s, std::vector<std::string>(8, "Island"));
    // Banneret {U}, Pilgrimage {1}{U}, Prophets {2}{U}{U} (two Bannerets): 7 mana; Island + (Island + Passage -> 7 blue).
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Stonybrook Banneret"), CastAction(s, "Deeproot Pilgrimage"),
                                     CastAction(s, "Wanderwine Prophets") });
    plan.searched_order = true;
    std::vector<std::string> drops;
    {
        PlayDropSinkScope sink(&drops, nullptr);
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    }
    CHECK(drops.empty());
}

TEST_CASE("line payer: two plain lands feed Three Tree City with Emperor Mihail II out (Merfolk Turns s7310040 T6)")
{
    EnsureOracleCards();
    GameState s = Board({ "Island", "Three Tree City", "Island", "Svyelun of Sea and Sky", "Emperor Mihail II", "Island",
                          "Tidal Warrior", "Rogue's Passage", "Stonybrook Banneret", "Wanderwine Prophets" });
    s.battlefield[1].chosen_subtype_id = SubtypeRegistry::Instance().Id("Merfolk");
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Deeproot Pilgrimage", "Wanderwine Prophets", "Seahunter", "Stonybrook Banneret" });
    SetLibrary(s, std::vector<std::string>(8, "Island"));
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Stonybrook Banneret"), CastAction(s, "Deeproot Pilgrimage"),
                                     CastAction(s, "Wanderwine Prophets") });
    plan.searched_order = true;
    std::vector<std::string> drops;
    {
        PlayDropSinkScope sink(&drops, nullptr);
        TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    }
    CHECK(drops.empty());
}

TEST_CASE("payment: Gemstone Mine never pays for free while charge counters are being spared (Wild Pair)")
{
    EnsureOracleCards();
    for (int counters : { 3, 1 })
    {
        CAPTURE(counters);
        GameState s = Board({ "Gemstone Mine" });
        s.battlefield[0].charge_counters = counters;
        s.players[0].life = s.players[1].life = 20;
        Hand(s, { "Sol Ring" });
        SetLibrary(s, std::vector<std::string>(8, "Forest"));
        TurnSolver::Plan plan = PlanOf({ CastAction(s, "Sol Ring") });
        plan.land_to_play.clear();
        TurnSolver::ApplyPlan(s, plan, /*pre_combat=*/true);
        int left = 0;
        for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Gemstone Mine") { left = p.charge_counters; } }
        CHECK(left == counters - 1);   // the last counter sacrifices the Mine: gone reads as 0
        bool mine = false, ring = false;
        for (const Permanent& p : s.battlefield)
        { mine |= p.card.m_name.str() == "Gemstone Mine"; ring |= p.card.m_name.str() == "Sol Ring"; }
        CHECK(ring);
        CHECK(mine == (counters > 1));
    }
}

TEST_CASE("mana oracle: a land Aura drawn mid-turn keeps its host apart from the host's twin (Cipher)")
{
    EnsureOracleCards();
    // Seed 7310010 gi9 T7: Last Thoughts draws Wild Growth. One Botanical Sanctum pays it, the other carries it and then
    // makes two mana for Hidden Strings, which untaps it and the Karoo for the Reservoir. The plan names only Last
    // Thoughts, so the two Sanctums were folded into one and the engine's own end board was an ORACLE-GAP.
    static const CipherProvider prov;
    GameState s = Board({ "Botanical Sanctum", "Botanical Sanctum", "Breeding Pool", "Forest", "Simic Growth Chamber" });
    s.m_provider = &prov;
    s.turn_number = 7;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Last Thoughts", "Aetherflux Reservoir", "Island", "Hidden Strings" });
    SetLibrary(s, { "Wild Growth", "Forest", "Forest", "Forest", "Forest", "Forest" });
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Last Thoughts") });
    plan.land_to_play = "Island";
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan, /*scripted_only=*/true));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    CHECK(std::find(v.begin(), v.end(), "ORACLE-GAP") == v.end());
}

// ---- Haven of the Spirit Dragon's "{2}, {T}, Sacrifice: return a Dragon" (GraveyardReturnAbility) ----------------------
// Dragons gate claude-queue-20261125a: 3,433 of the deck's 3,747 ORACLE-GAPs, every one a plan with this rebuy. Two
// defects, both on the oracle's side. (1) Its payment table offered the Haven ITSELF for the {2} ("Haven:C + Mountain"),
// after which the {T} is gone and the rebuy is a no-op; the payer holds the Haven (SelfTapSourceHoldBit), so the engine
// either pays with other sources or not at all, and the oracle's one "outcome" covered neither. (2) A rebuy that did not
// activate was never named to the act-drop sink, so the engine's realisation of an unpayable one read as "every action
// done". Both apply worlds now report it (NoteGraveyardReturnDrop) and the table leaves the source out
// (Hook::f_self_tap_src).
namespace
{
Action HavenReturnAction(int haven_num, const char* target)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup("Haven of the Spirit Dragon");
    Action a;
    a.kind           = Action::Kind::GraveyardReturnAbility;
    a.card_name      = d->card.m_name;
    a.hand_index     = -1;
    a.cost           = d->params.gy_return_cost.value();
    a.sac_source_id  = haven_num;
    a.tutor_target   = target;
    a.eval           = 2;
    a.is_noncreature = true;
    return a;
}
GameState HavenBoard(const std::vector<std::string>& names)
{
    static const DragonsProvider prov;
    GameState s = Board(names);   // Haven first: #1
    s.m_provider = &prov;
    s.players[0].life = s.players[1].life = 20;
    Card g = CardDatabase::Instance().Lookup("Glorybringer")->card;
    g.m_number = 200;
    s.players[0].graveyard.push_back(g);
    Hand(s, { "Lightning Bolt" });
    SetLibrary(s, std::vector<std::string>(20, "Mountain"));
    return s;
}
bool HandHas(const GameState& s, const char* nm)
{
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == nm) { return true; } }
    return false;
}
} // namespace

TEST_CASE("mana oracle: Haven's {2} rebuy is never paid with the Haven itself, and an unpayable rebuy is a reported drop")
{
    EnsureOracleCards();
    // Haven + one Mountain: the {2} has one legal source. Dragons s30097740 T8 (ORACLE-GAP x109).
    GameState s = HavenBoard({ "Haven of the Spirit Dragon", "Mountain" });
    const TurnSolver::Plan plan = PlanOf({ HavenReturnAction(1, "Glorybringer") });
    {
        GameState g = s;
        std::vector<std::string> drops;
        std::vector<std::string>* saved = g_act_drop_sink;
        g_act_drop_sink = &drops;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        g_act_drop_sink = saved;
        CHECK_FALSE(HandHas(g, "Glorybringer"));
        REQUIRE(drops.size() == 1);
        CHECK(drops[0].rfind("Haven of the Spirit Dragon", 0) == 0);
    }
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    INFO("verdict: ", Joined(v));
    CHECK_FALSE(Has(v, "ORACLE-GAP"));
    CHECK_FALSE(Has(v, "APPLY-DROP"));
}

TEST_CASE("mana oracle: Haven's rebuy paid by two other lands is among the oracle's outcomes (Bolt beside it)")
{
    EnsureOracleCards();
    GameState s = HavenBoard({ "Haven of the Spirit Dragon", "Mountain", "Mountain", "Mountain" });
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Lightning Bolt"), HavenReturnAction(1, "Glorybringer") });
    {
        GameState g = s;
        std::vector<std::string> drops;
        std::vector<std::string>* saved = g_act_drop_sink;
        g_act_drop_sink = &drops;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        g_act_drop_sink = saved;
        REQUIRE(drops.empty());
        CHECK(HandHas(g, "Glorybringer"));   // the premise: the engine realises the whole plan
    }
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    INFO("verdict: ", Joined(v));
    CHECK_FALSE(Has(v, "ORACLE-GAP"));
    CHECK_FALSE(Has(v, "APPLY-DROP"));
}

// Dragons s30096720 T4 (gate claude-queue-20261125a, 238 ORACLE-GAPs of this family): {Dragon Tempest + Mind Stone} beside
// a Mind Stone in play. Mind Stone off Gruul Turf, Tempest off Mountain + a stone, and the trailing Mind Stone dig taps
// the OTHER stone as its {T} and cannot pay its {1}, so it rolls back. Whether the old or the new stone paid, the frontier
// boards before the dig are one, and the two end boards differ only in which copy is left up -- a mana rock's age, which
// no rule reads (it has no summoning sickness). The end board forgets it now (AgeIsInert), as it does a plain land's.
TEST_CASE("mana oracle: which Mind Stone -- the one cast this turn or the old one -- is left up is not identity")
{
    EnsureOracleCards();
    static const DragonsProvider prov;
    GameState s = Board({ "Mountain", "Mind Stone", "Dragonspeaker Shaman", "Gruul Turf" });
    s.m_provider = &prov;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Inferno of the Star Mounts", "Lightning Greaves", "Dragon Tempest", "Mountain", "Mind Stone" });
    SetLibrary(s, std::vector<std::string>(20, "Mountain"));
    const TurnSolver::Plan plan = PlanOf({ CastAction(s, "Dragon Tempest"), CastAction(s, "Mind Stone") });
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    INFO("verdict: ", Joined(v));
    CHECK_FALSE(Has(v, "ORACLE-GAP"));
}

namespace
{
// One oracle lever pinned for a scope (the levers below are read per call), restored on exit.
struct OracleEnvPin
{
    const char* name;
    std::string saved;
    bool        had;
    OracleEnvPin(const char* n, const char* value) : name(n)
    {
        const char* e = std::getenv(n);
        had = e != nullptr;
        if (had) { saved = e; }
        EnvPut(n, value, /*overwrite=*/true);
    }
    ~OracleEnvPin()
    {
        if (had) { EnvPut(name, saved.c_str(), /*overwrite=*/true); return; }
#ifdef _WIN32
        _putenv_s(name, "");   // MSVC: an empty value removes the variable (there is no unsetenv)
#else
        unsetenv(name);
#endif
    }
};
// Treasure Hunt's T3 shape (s30100161, gate gi 100000-119999): three untapped Islands, two Treasure Hunts and two
// Islands in hand with Land's Edge, the drop open, a nonland on top. The pre-land pool (3) cannot pay both {1}{U}s, so
// a mana gate keeps {no land + Treasure Hunt + Treasure Hunt} off the menu. A paying realisation exists: the first
// Treasure Hunt off two Islands, an Island from hand played in its breakpoint, the second off that Island and the last
// one. The engine reaches that line only as the breakpoint's continuation {land=Island + Treasure Hunt}, which the
// provider's strict flood gate refuses (drop spent, no Land's Edge or Reliquary Tower out, no mana for the Edge).
// `th_provider` false: the deck's provider is left unset (GenericProvider, which casts every flood engine).
GameState ThTwoHunts(bool th_provider)
{
    static const TreasureHuntProvider prov;
    GameState s = Board({ "Island", "Island", "Island" });
    s.m_provider = th_provider ? &prov : nullptr;
    s.turn_number = 3;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Treasure Hunt", "Treasure Hunt", "Island", "Island", "Land's Edge" });
    SetLibrary(s, std::vector<std::string>(20, "Gideon, Ally of Zendikar"));
    return s;
}
TurnSolver::Plan TwoHunts(const GameState& s)
{
    Action a = CastAction(s, "Treasure Hunt");
    Action b = a;
    for (int i = a.hand_index + 1; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == "Treasure Hunt") { b.hand_index = i; break; } }
    TurnSolver::Plan p = PlanOf({ a, b });
    p.land_to_play.clear();   // "no land": the drop is left open past the first Treasure Hunt
    return p;
}
} // namespace

TEST_CASE("ENUM-GAP: a second Treasure Hunt paid by a land played after the first is the provider's prune, not a gap")
{
    EnsureOracleCards();
    const GameState s = ThTwoHunts(/*th_provider=*/true);
    const TurnSolver::Plan p = TwoHunts(s);
    std::string why;
    {
        OracleEnvPin off("MTG_ORACLE_EG_PROVIDER_PRUNE", "0");
        CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, p, {}, nullptr, &why) == "ENUM-GAP");
        INFO(why);
        CHECK(why.find("Island#") != std::string::npos);
    }
    CHECK(manaoracle::EnumGapVerdict(s, /*pre=*/true, p, {}).empty());
    // CONTROL: the same board under a provider that admits the second Treasure Hunt after the drop (GenericProvider
    // casts every flood engine). The rejection is the provider's answer, not the continuation land: a real gap
    // with the lever on as well as off.
    const GameState g = ThTwoHunts(/*th_provider=*/false);
    CHECK(manaoracle::EnumGapVerdict(g, /*pre=*/true, TwoHunts(g), {}) == "ENUM-GAP");
    {
        OracleEnvPin off("MTG_ORACLE_EG_PROVIDER_PRUNE", "0");
        CHECK(manaoracle::EnumGapVerdict(g, /*pre=*/true, TwoHunts(g), {}) == "ENUM-GAP");
    }
}

// (The "already won" DROP_WON case is not constructible any more: an already-lost root stops after its first cast,
// and the native payer whose over-tap the EDF fixture relied on was deleted 2026-12-27 (607d4109c). The case below
// covers DROP_WON with a live opponent.)
// MTG_ORACLE_DROP_WON also covers a drop when another menu entry wins immediately. Use a live opponent:
// an already-lost root stops after the first cast and never creates the replicate payment drop this tests.
// The Sliver line still drops Plated; the alternative life-paid Probe triggers Fiery Inscription for lethal.
TEST_CASE("mana oracle: a replicate drop beside an immediately winning menu entry is DROP-COVERED")
{
    EnsureOracleCards();
    GameState s = Board({ "Secluded Courtyard", "Sliver Hive", "Mutavault", "Cavern of Souls", "Hatchery Sliver",
                          "Fiery Inscription" });
    s.players[0].life = 20;
    s.players[1].life = 2;
    Hand(s, { "Predatory Sliver", "Plated Sliver", "Gitaxian Probe" });
    SetLibrary(s, std::vector<std::string>(20, "Plated Sliver"));
    const TurnSolver::Plan unpinned = PlanOf({ CastAction(s, "Predatory Sliver"), CastAction(s, "Plated Sliver") });
    Action probe = CastAction(s, "Gitaxian Probe");
    probe.phyrexian_life = 2;
    probe.cost = Cost(0);
    const TurnSolver::Plan win = PlanOf({ probe });
    GameState won = s;
    TurnSolver::ApplyPlan(won, win, /*is_pre_combat=*/true);
    REQUIRE(won.players[1].life == 0);
    REQUIRE(won.players[0].life == 18);
    // Without a winning alternative the dropped Sliver remains a real lost line.
    CHECK(Has(manaoracle::PlanVerdict(s, /*pre=*/true, unpinned, { unpinned }), "APPLY-DROP"));
    {
        OracleEnvPin off("MTG_ORACLE_DROP_WON", "0");
        const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, unpinned, { unpinned, win });
        INFO("off: ", Joined(v));
        CHECK(Has(v, "APPLY-DROP"));
    }
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, unpinned, { unpinned, win });
    INFO("on: ", Joined(v));
    CHECK_FALSE(Has(v, "APPLY-DROP"));
    CHECK(Has(v, "DROP-COVERED"));
}

// THE FRONTIER PAYMENT-TABLE MEMO (MTG_ORACLE_PAY_TABLE_MEMO, ManaOracle.cpp PayTableMemo). Ulamog, the Ceaseless
// Hunger's cast trigger exiles two target permanents, so the menu fans one cast over the trigger's target options
// (Plan::cast_trigger_target_choice). Every copy reaches the same first frontier -- {10} on the pre-cast board, the
// targets chosen only once the spell is cast -- and the memo enumerates that table once per decision (kept on its
// second enumeration, served from the third). Blood Sun seed 30000389 T4 m1 held 95 such copies of one plan. The memo
// shares only the TABLE: each copy is still realised and judged on its own, and every verdict is the one the
// unmemoised audit gives.
TEST_CASE("mana oracle: Ulamog's target-choice copies share one frontier payment table, with the same verdicts")
{
    EnsureOracleCards();
    GameState s = Board({ "Rakdos Carnarium", "Rakdos Carnarium", "Scorched Ruins", "Scorched Ruins", "City of Brass",
                          "Copperline Gorge", "Swamp", "Swamp", "Exploration" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Ulamog, the Ceaseless Hunger" });
    s.players[0].hand.back().m_mana_cost = CardDatabase::Instance().Lookup("Ulamog, the Ceaseless Hunger")->card.m_mana_cost;
    SetLibrary(s, std::vector<std::string>(20, "Swamp"));
    std::vector<TurnSolver::Plan> menu;
    for (int k = 1; k <= 4; ++k)
    {
        TurnSolver::Plan p = PlanOf({ CastAction(s, "Ulamog, the Ceaseless Hunger") });
        p.cast_trigger_target_choice = k;
        menu.push_back(p);
    }
    long long hits_on = 0, hits_off = 0;
    const std::vector<std::vector<std::string>> on  = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, true, &hits_on);
    const std::vector<std::vector<std::string>> off = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, false, &hits_off);
    CHECK(hits_off == 0);
    CHECK(hits_on >= 2);   // copies 3 and 4 at least (copy 2 keeps the table copy 1 enumerated)
    REQUIRE(on.size() == off.size());
    for (std::size_t i = 0; i < on.size(); ++i) { CHECK_MESSAGE(on[i] == off[i], "plan ", i); }
}

// ---- A CAST'S PINNED SACRIFICE IS THE PLAN'S OWN SOURCE (gate claude-queue-20261127a, triage row O1) -----------------
// 1 Drop Burn s30000228 T3 (ORACLE-GAP x298 of a ~4,200-flag family over 1 Drop Burn and Creature Burn):
// {land=Mountain + Fireblast + Lava Spike + ...}, Fireblast's alternative cost pinned to the two OLD Mountains
// ("fireblast:<n1>,<n2>"). The engine taps the pinned pair for {R}{R} before they are sacrificed and keeps the new
// Mountain up. The realiser's frontier prune read "the new Mountain taps" and "a pinned Mountain taps" as one resource
// (a land's age is folded, AgeIsInert), kept the new one, and the engine's own outcome was never among the oracle's.
// Realize now reads the pin into plan_srcs (InsertCostPinSources), as it reads sac_victim_id.
namespace
{
Action FireblastAlt(const GameState& s, int m1, int m2)
{
    Action a = CastAction(s, "Fireblast");
    a.cost          = ManaCost{};   // the alternative cost: no mana (TurnSolver's Fireblast menu entry)
    a.tutor_target  = "fireblast:" + std::to_string(m1) + "," + std::to_string(m2);
    a.direct_damage = 4;
    return a;
}
} // namespace

TEST_CASE("mana oracle: Fireblast's pinned Mountains pay before they are sacrificed, the new Mountain stays up")
{
    EnsureOracleCards();
    static const OneDropBurnProvider prov;
    GameState s = Board({ "Mountain", "Mountain" });   // #1, #2: the pinned pair
    s.m_provider = &prov;
    s.players[0].life = s.players[1].life = 20;
    Hand(s, { "Mountain", "Fireblast", "Lava Spike", "Lightning Bolt" });   // the land drop is #100
    SetLibrary(s, std::vector<std::string>(20, "Mountain"));
    TurnSolver::Plan plan = PlanOf({ FireblastAlt(s, 1, 2), CastAction(s, "Lava Spike"), CastAction(s, "Lightning Bolt") });
    plan.land_to_play = "Mountain";
    {
        // The premise: the engine realises the whole plan off the pinned pair, the new Mountain untapped.
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        bool new_up = false, pinned_left = false;
        for (const Permanent& p : g.battlefield)
        {
            if (p.card.m_number == 100) { new_up = !p.tapped; }
            if (p.card.m_number == 1 || p.card.m_number == 2) { pinned_left = true; }
        }
        CHECK_FALSE(pinned_left);
        CHECK(new_up);
        CHECK(g.players[0].hand.empty());
    }
    CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
    const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
    INFO("verdict: ", Joined(v));
    CHECK_FALSE(Has(v, "ORACLE-GAP"));
}

TEST_CASE("mana oracle: the leftover fold pays each colour face's shared leftovers once, with the same verdicts")
{
    // Two Lotus Fields and two Cities of Brass paying Ulamog's {10}: every colour assignment of the Fields' and the
    // Cities' faces is verified, and each one's leftover split floats leftovers the others float too. The fold makes
    // each (taps, leftover) once (LeftoverFold); the menu's verdicts must not move.
    EnsureOracleCards();
    GameState s = Board({ "Lotus Field", "Lotus Field", "City of Brass", "City of Brass", "Scorched Ruins",
                          "Rakdos Carnarium", "Copperline Gorge", "Swamp" });
    s.players[0].life = 20;
    s.players[1].life = 20;
    Hand(s, { "Ulamog, the Ceaseless Hunger", "Exploration" });
    for (Card& c : s.players[0].hand) { c.m_mana_cost = CardDatabase::Instance().Lookup(c.m_name.str())->card.m_mana_cost; }
    SetLibrary(s, std::vector<std::string>(20, "Swamp"));
    std::vector<TurnSolver::Plan> menu;
    TurnSolver::Plan u = PlanOf({ CastAction(s, "Ulamog, the Ceaseless Hunger") });
    u.cast_trigger_target_choice = 1;
    menu.push_back(u);
    TurnSolver::Plan eu = PlanOf({ CastAction(s, "Exploration"), CastAction(s, "Ulamog, the Ceaseless Hunger") });
    eu.cast_trigger_target_choice = 1;
    menu.push_back(eu);
    const long long bad0 = manaoracle::LeftoverFoldMismatches();
    manaoracle::LeftoverFoldOverrideForTest(0);
    const long long f0 = manaoracle::LeftoverFoldedProbes();
    const std::vector<std::vector<std::string>> off = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, false);
    const long long f1 = manaoracle::LeftoverFoldedProbes();
    manaoracle::LeftoverFoldOverrideForTest(1);
    const std::vector<std::vector<std::string>> on = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, false);
    const long long f2 = manaoracle::LeftoverFoldedProbes();
    manaoracle::LeftoverFoldOverrideForTest(-1);
    CHECK(f1 == f0);    // off: nothing folded
    CHECK(f2 > f1);     // on: shared leftovers folded
    CHECK(manaoracle::LeftoverFoldMismatches() == bad0);
    REQUIRE(on.size() == off.size());
    for (std::size_t i = 0; i < on.size(); ++i) { CHECK_MESSAGE(on[i] == off[i], "plan ", i); }

    // The table itself: the same options, in the same order, from the same representatives.
    ManaCost ten; ten.generic = 10;
    auto table = [&](int fold)
    {
        manaoracle::LeftoverFoldOverrideForTest(fold);
        std::vector<manaoracle::PayOption> t = manaoracle::MinimalPayments(s, ten, /*for_creature=*/true, nullptr);
        manaoracle::LeftoverFoldOverrideForTest(-1);
        return t;
    };
    const long long g0 = manaoracle::LeftoverFoldedProbes();
    const std::vector<manaoracle::PayOption> t_off = table(0);
    const std::vector<manaoracle::PayOption> t_on  = table(1);
    CHECK(manaoracle::LeftoverFoldedProbes() > g0);
    CHECK(manaoracle::LeftoverFoldMismatches() == bad0);
    REQUIRE(t_on.size() == t_off.size());
    CHECK(t_on.size() > 1);
    for (std::size_t i = 0; i < t_on.size(); ++i)
    {
        const manaoracle::PayOption& a = t_on[i];
        const manaoracle::PayOption& b = t_off[i];
        CHECK_MESSAGE(a.stash == b.stash, "option ", i);
        REQUIRE(a.taps.size() == b.taps.size());
        for (std::size_t j = 0; j < a.taps.size(); ++j)
        {
            CHECK_MESSAGE(a.taps[j].num == b.taps[j].num, "option ", i, " tap ", j);
            CHECK_MESSAGE(a.taps[j].color == b.taps[j].color, "option ", i, " tap ", j);
        }
    }
}

// Knights gate claude-queue-20261128b (543 ORACLE-GAPs, s30320293 T4 the first): {Plains, Acclaimed Contender, Dauntless
// Bodyguard} beside Unclaimed Territory and two Plains. The engine's payer taps all four lands at Contender's payment (the
// Territory's creature-only unit floats for the Bodyguard), so no land is untapped when Contender's dig resolves; the
// oracle's payment taps the Territory only for the Bodyguard. KnightsProvider::EtbDigCandidates (MTG_KN_ETBDIG_RANK) ranks
// a match castable off the untapped lands first, so the same pin takes the lord (Marshal of Zhalfir) in the engine's
// realisation and the one-drop (Venerable Knight) in the oracle's: equal mana, a different card in hand. The engine's
// board is the oracle's own payment under another dig pin, so it is covered (DigPinCovers), and no ORACLE-GAP.
TEST_CASE("mana oracle: Acclaimed Contender's ranked dig pick read off a tap-ahead board is no ORACLE-GAP (Knights)")
{
    EnsureOracleCards();
    static const KnightsProvider prov;
    GameState s = Board({ "Unclaimed Territory", "Venerable Knight", "Plains", "Inspiring Veteran", "Plains" });
    s.m_provider = &prov;
    s.players[0].life = s.players[1].life = 20;
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_name.str() == "Unclaimed Territory") { p.chosen_subtype_id = SubtypeRegistry::Instance().Id("Knight"); }
    }
    Hand(s, { "Acclaimed Contender", "Dauntless Bodyguard", "Plains" });
    SetLibrary(s, { "Venerable Knight", "Marshal of Zhalfir", "Plains", "Plains", "Plains",
                    "Plains", "Plains", "Plains", "Plains", "Plains", "Plains", "Plains" });
    TurnSolver::Plan plan = PlanOf({ CastAction(s, "Acclaimed Contender"), CastAction(s, "Dauntless Bodyguard") });
    plan.land_to_play = "Plains";
    for (int k = -1; k < 2; ++k)
    {
        plan.etbdig_choice = k;
        GameState g = s;
        TurnSolver::ApplyPlan(g, plan, /*is_pre_combat=*/true);
        std::string h;
        for (const Card& c : g.players[0].hand) { h += c.m_name.str() + ","; }
        int up = 0;
        for (const Permanent& p : g.battlefield) { if (p.card.IsLand() && !p.tapped) { ++up; } }
        INFO("pin ", k, " engine hand=", h, " untapped lands=", up);
        CHECK(up == 0);   // the engine's payer tapped every land before the dig resolved (the tap-ahead)
        {
            // The premise: without the dig-pin cover the oracle's payments do not reach the engine's board
            // (pins -1 and 0 take Marshal of Zhalfir in the engine's realisation, pin 1 Venerable Knight).
            OracleEnvPin off("MTG_ORACLE_DIG_PIN_COVER", "0");
            CHECK_FALSE(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
        }
        CHECK(manaoracle::CoversEngineOutcome(s, /*pre=*/true, plan));
        const std::vector<std::string> v = manaoracle::PlanVerdict(s, /*pre=*/true, plan, { plan });
        INFO("verdict: ", Joined(v));
        CHECK_FALSE(Has(v, "ORACLE-GAP"));
    }
}

// Breaching Dragonstorm s30233957 T6 (7 ORACLE-GAPs): the engine paid Sakashima's Protege's {4}{U}{U} with two Mountains,
// Svyelunite Temple and Ferrous Lake fed by a Mountain's {R}; the oracle's verify fed the Lake with the Temple's {U} (the
// float payer's fixed generic order), the bill came up a {U} short, and every option it kept tapped Remote Farm instead.
// The same shape on its smallest board: {1}{U}{U} off Mountain + Temple + Lake pays only when the Mountain's {R} feeds the
// Lake. The table must hold it, with the feed it paid with named (PreTap::feed_color).
TEST_CASE("mana oracle: Ferrous Lake's {1} feed is a choice -- the Mountain's {R}, not the Temple's {U} (Dragonstorm)")
{
    EnsureOracleCards();
    const GameState s = Board({ "Mountain", "Svyelunite Temple", "Ferrous Lake" });
    const std::vector<std::string> want = { "Mountain:R", "Svyelunite Temple:U", "Ferrous Lake:UR" };
    {
        // The premise: the payer's own feed alone never verifies this payment.
        OracleEnvPin off("MTG_ORACLE_FEED_COLOR", "0");
        CHECK_FALSE(HasOption(manaoracle::MinimalPayments(s, Cost(1, 0, 2), /*for_creature=*/true, nullptr), want));
    }
    const auto opts = manaoracle::MinimalPayments(s, Cost(1, 0, 2), /*for_creature=*/true, nullptr);
    REQUIRE(HasOption(opts, want));
    for (const manaoracle::PayOption& o : opts)
    {
        if (Taps(o) != std::vector<std::string>{ "Ferrous Lake:UR", "Mountain:R", "Svyelunite Temple:U" }) { continue; }
        for (const TurnSolver::PreTap& t : o.taps)
        {
            if (t.name == "Ferrous Lake") { CHECK(t.feed_color == static_cast<int>(Color::Red)); }
        }
        // The scripted apply pays the same feed: the taps leave {U}{U}{R}.
        GameState g = s;
        REQUIRE(manaoracle::PerformPayTaps(g, o));
        CHECK(g.floating_mana.blue == 2);
        CHECK(g.floating_mana.red == 1);
    }
}

// MTG_ORACLE_BP_RETAIN: inside the oracle's isolation scope the breakpoint continuation cache keeps its lists for the
// decision (ObserverBpCap entries) instead of churning at the play cap. The oracle re-applies a plan from the root once
// per payment script, so the children of a payment frontier re-reach their parent's breakpoint boards and look their
// continuation lists up again. Here two boards are looked up, then the first again: at a cap of one entry the repeat
// re-derives, at the default it is served (and under the check, re-derived and compared). The lists must be the same at
// either cap and outside the scope, and the oracle's verdicts on a menu must not depend on the cap.
// (The first form of this test drove ApplyPlan / MenuVerdicts and reached no derivation at all: a plan's apply on this
// board stops at no breakpoint, so the cache was never consulted -- d_keep was 0.)
TEST_CASE("mana oracle: the retained continuation cache serves repeated breakpoint boards, with the same verdicts")
{
    EnsureOracleCards();
    static const AurasProvider prov;
    GameState s = Board({ "Forest", "Plains", "Kor Spiritdancer", "Branchloft Pathway", "Slippery Bogle", "Rancor" });
    s.m_provider  = &prov;
    s.turn_number = 4;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.battlefield[5].aura_attached_to = 3;
    Hand(s, { "Rancor", "Rancor", "Light-Paws, Emperor's Voice", "Daybreak Coronet", "Branchloft Pathway" });
    SetLibrary(s, { "Horizon Canopy", "Horizon Canopy", "Ethereal Armor", "Plains", "Plains", "Plains", "Plains",
                    "Plains", "Plains", "Plains", "Plains", "Plains", "Plains", "Plains" });
    GameState s2 = s;   // a second breakpoint board: one Rancor fewer in hand
    Hand(s2, { "Rancor", "Light-Paws, Emperor's Voice", "Daybreak Coronet", "Branchloft Pathway" });
    Action rancor = CastAction(s, "Rancor");
    rancor.enchant_target = 3;
    TurnSolver::Plan plan = PlanOf({ rancor });
    plan.land_to_play = "Branchloft Pathway";
    plan.land_face    = "back";
    TurnSolver::Plan bare = PlanOf({ rancor });
    bare.land_decided = true;
    const std::vector<TurnSolver::Plan> menu = { plan, bare };
    using Lists = std::vector<std::vector<TurnSolver::Plan>>;
    // Fold ids (put-back / dig / bounce groups) are labels a derivation hands out: compare whether one is set, not its
    // value (the retain check itself compares them up to a consistent relabelling).
    auto unlabel = [](std::vector<TurnSolver::Plan> v)
    {
        for (TurnSolver::Plan& p : v)
        {
            p.putback_group = p.putback_group != 0 ? 1 : 0;
            p.dig_group     = p.dig_group != 0 ? 1 : 0;
            p.bounce_group  = p.bounce_group != 0 ? 1 : 0;
        }
        return v;
    };
    auto run = [&](std::size_t cap, bool check, long long* derived, Lists* lists)
    {
        TurnSolver::ClearPerGameCaches();
        manaoracle::ObserverBpCapOverrideForTest(cap);
        manaoracle::ObserverBpRetainCheckOverrideForTest(check ? 1 : 0);
        std::vector<std::vector<std::string>> v;
        {
            TurnSolver::ObserverIsolationScope iso;   // the oracle's scope: fresh caches, the retained cap
            const long long d0 = manaoracle::BpDerivationsForTest();
            for (const GameState* b : { &s, &s2, &s })
            { lists->push_back(TurnSolver::EnumerateBreakpointPlans(*b, /*is_pre_combat=*/true)); }
            *derived = manaoracle::BpDerivationsForTest() - d0;
            v = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, false);
        }
        manaoracle::ObserverBpCapOverrideForTest(0);
        manaoracle::ObserverBpRetainCheckOverrideForTest(-1);
        return v;
    };
    const long long bad0 = manaoracle::ObserverBpRetainMismatchesForTest();
    long long d_churn = 0, d_keep = 0, d_check = 0;
    Lists l_churn, l_keep, l_check;
    const std::vector<std::vector<std::string>> churn = run(1, false, &d_churn, &l_churn);
    const std::vector<std::vector<std::string>> keep  = run(0, false, &d_keep, &l_keep);
    const long long chk0 = manaoracle::ObserverBpRetainCheckedForTest();
    const std::vector<std::vector<std::string>> checked = run(0, true, &d_check, &l_check);
    const long long chk1 = manaoracle::ObserverBpRetainCheckedForTest();
    TurnSolver::ClearPerGameCaches();
    const std::vector<TurnSolver::Plan> plain_s = TurnSolver::EnumerateBreakpointPlans(s, true);
    const std::vector<TurnSolver::Plan> plain_s2 = TurnSolver::EnumerateBreakpointPlans(s2, true);
    const std::vector<std::vector<std::string>> plain = manaoracle::MenuVerdicts(s, /*pre=*/true, menu, false);
    CHECK(d_keep >= 2);        // (the premise: both boards derive a continuation list)
    CHECK(d_churn > d_keep);   // the repeat re-derives at a one-entry cap and is served at the default
    CHECK(chk1 > chk0);        // ...and under the check the served list was re-derived and compared
    CHECK(manaoracle::ObserverBpRetainMismatchesForTest() == bad0);
    REQUIRE(l_churn.size() == 3);
    REQUIRE(l_keep.size() == 3);
    REQUIRE(l_check.size() == 3);
    CHECK(!plain_s.empty());
    for (std::size_t i = 0; i < 3; ++i)
    {
        const std::vector<TurnSolver::Plan>& ref = (i == 1) ? plain_s2 : plain_s;
        CHECK_MESSAGE(unlabel(l_keep[i]) == unlabel(ref), "lookup ", i);
        CHECK_MESSAGE(unlabel(l_churn[i]) == unlabel(ref), "lookup ", i);
        CHECK_MESSAGE(unlabel(l_check[i]) == unlabel(ref), "lookup ", i);
    }
    REQUIRE(keep.size() == churn.size());
    REQUIRE(plain.size() == keep.size());
    REQUIRE(checked.size() == keep.size());
    for (std::size_t i = 0; i < keep.size(); ++i)
    {
        CHECK_MESSAGE(keep[i] == churn[i], "plan ", i);
        CHECK_MESSAGE(plain[i] == keep[i], "plan ", i);
        CHECK_MESSAGE(checked[i] == keep[i], "plan ", i);
    }
}

// MTG_ORACLE_PARETO_FAST: the frontier admission's cover test on interned, id-sorted tables with eight group sums gives
// the string-map walk's answer and strictness on every pair (random tables over a shared name pool, negative amounts
// included -- the opponent's life is a lower-is-better resource), and the screen passes every cover.
TEST_CASE("mana oracle: the fast Pareto cover test agrees with the map walk")
{
    std::mt19937 rng(20261128);
    const std::vector<std::string> names = { "untapped:Lotus Field", "untapped:City of Brass", "float:R", "float:G",
                                             "float:C", "hand:Blood Sun", "life", "opp_life", "untapped:Swamp#3",
                                             "untapped:Scorched Ruins", "lands_left", "bonus_drops" };
    for (int t = 0; t < 20000; ++t)
    {
        std::map<std::string, int> y, x;
        for (const std::string& n : names)
        {
            if (rng() % 3 != 0) { y[n] = static_cast<int>(rng() % 4) - (n == "opp_life" ? 3 : 0); }
            if (rng() % 3 != 0) { x[n] = static_cast<int>(rng() % 4) - (n == "opp_life" ? 3 : 0); }
        }
        if (t % 2 == 0) { x = y; for (auto& kv : x) { if (rng() % 4 == 0) { kv.second -= 1; } } }   // near covers
        REQUIRE(manaoracle::ParetoFastAgreesForTest(y, x));
        REQUIRE(manaoracle::ParetoFastAgreesForTest(x, y));
        REQUIRE(manaoracle::ParetoFastAgreesForTest(y, y));
    }
}

// THE REVEAL POINTS (manaoracle::RevealTrack; MTG_ORACLE_DOM_REVEAL_POINT). The DOMINATED verdict judges a payment made
// before a mid-line draw on the board of the first payment request after that draw. The tracker records exactly those
// boards: nothing before the first payment, a board after a draw or a card taken off the top, nothing after a search
// (a card taken from inside the library), and nothing for a payment on any other state object.
TEST_CASE("mana oracle: reveal points record the first payment board after a draw, not after a search")
{
    EnsureOracleCards();
    GameState s = Board({ "Forest", "Forest", "Forest", "Forest" });
    for (int i = 0; i < 6; ++i)
    {
        const CardDefinition* def = CardDatabase::Instance().Lookup("Forest");
        REQUIRE(def != nullptr);
        Card c = def->card;
        c.m_number = 100 + i;
        s.players[0].library.push_back(c);
    }
    manaoracle::RevealTrack rt;
    rt.target = &s;
    manaoracle::RevealTrack* const saved = manaoracle::t_reveal_track;
    manaoracle::t_reveal_track = &rt;
    REQUIRE(TapForCostDirect(s, Cost(1), false));          // the first request: nothing to compare with
    CHECK(rt.points.empty());
    REQUIRE(TapForCostDirect(s, Cost(1), false));          // nothing revealed since
    CHECK(rt.points.empty());
    s.players[0].hand.push_back(s.players[0].library.DrawTop());   // a draw
    ++s.players[0].cards_drawn_this_turn;
    GameState other = s;
    REQUIRE(TapForCostDirect(other, Cost(1), false));      // another state object: not tracked
    CHECK(rt.points.empty());
    REQUIRE(TapForCostDirect(s, Cost(1), false));
    REQUIRE(rt.points.size() == 1);
    int tapped = 0;
    for (const Permanent& p : rt.points[0].battlefield) { tapped += p.tapped ? 1 : 0; }
    CHECK(tapped == 2);                                     // the board as the request found it, before it paid
    // A search: a card from inside the library, then the shuffle every search ends with (TopTakenSet reads an
    // UNshuffled library that lost a card as one rotated by reveals, so the shuffle is part of the shape).
    {
        std::vector<Card> lib(s.players[0].library.begin(), s.players[0].library.end());
        lib.erase(lib.begin() + 2);
        std::reverse(lib.begin(), lib.end());
        s.players[0].library.assign(lib.begin(), lib.end());
    }
    s.battlefield[0].tapped = false;
    REQUIRE(TapForCostDirect(s, Cost(1), false));
    CHECK(rt.points.size() == 1);
    manaoracle::t_reveal_track = saved;
}
