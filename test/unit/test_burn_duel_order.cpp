// The USER's answers on the Burn cast order (2026-12-20, duel review set 1; logs/duel/cast-order/task2-drafts.md
// section 4; docs/design/duel-review-set1-plan.md (the USER answers B1-B3)). Three default-OFF levers on BurnProvider, each checked ON and OFF (the
// OFF arm is the control that must differ), plus the B3 line's findability in a real duel position:
//   B1 MTG_BURN_BLOOD_FIRST_NARROW  -- "if there is one high-value or only target that has 5 or less toughness hitting
//                                      with both, blood first makes sense"; the split ("hit different targets with blood
//                                      and blaze and kill them both") stays offered.
//   B2 MTG_BURN_LUTS_BEFORE_BLAZE   -- main 2, spectacle live, no land entered and none in hand: Light Up before Blaze.
//   B3 MTG_BURN_RETURN_HASTE_FIRST  -- the burn that kills an Opalescence-animated Oblivion Ring holding our haste
//                                      creature goes first; and the line itself (Bolt the Ring, the creature returns
//                                      and attacks) is found by the search.
#include <doctest/doctest.h>

#include "mtg_test_seam.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <deque>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& BoDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card BoCard(const std::string& name, int number)
{
    Card c = BoDef(name).card;
    c.m_number = number;
    return c;
}

const char* kBolt  = "Lightning Bolt";
const char* kBlaze = "Searing Blaze";
const char* kBlood = "Searing Blood";
const char* kSkull = "Skullcrack";
const char* kLuts  = "Light Up the Stage";
const char* kEid   = "Eidolon of the Great Revel";
const char* kGG    = "Goblin Guide";
const char* kSS    = "Monastery Swiftspear";
const char* kMtn   = "Mountain";
const char* kOpal  = "Opalescence";
const char* kRing  = "Oblivion Ring";

struct Pin
{
    heurarm::Slot s;
    Pin(heurarm::Slot slot, bool on) : s(slot) { heurarm::t_arm[slot] = on ? 1 : 0; }
    ~Pin() { heurarm::t_arm[s] = -1; }
};

const BurnProvider& Gold()
{
    static const BurnProvider p;
    return p;
}

const Decklist& BoDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    BoDef(kMtn);
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kEEPath   = "decks/Enchanted Evening/Enchanted Evening.cod";
const char* const kBurnPath = "decks/Burn/Burn.txt";

// BurnDuel against Enchanted Evening (its OpponentProfile names EE's lock pieces).
const DecisionProvider& BurnVsEE()
{
    const Decklist& b  = BoDeck(kBurnPath);
    const Decklist& ee = BoDeck(kEEPath);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(b), ee, DetectDecisionProvider(ee));
}

void PutOwn(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = BoCard(name, number);
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

// An opposing vanilla body (a projection stands in fine: P/T and name only).
int Opp(GameState& s, const std::string& name, int number, int pt)
{
    Card c;
    c.m_name = name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pt;
    c.m_toughness = pt;
    c.m_number = number;
    Permanent p;
    p.card = c;
    p.def_absent = true;
    p.controller_index = p.owner_index = 1;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

// `lands` untapped Mountains, `hand` in hand; land_played sets the drop (landfall live) or leaves it open.
GameState BoState(const DecisionProvider& prov, const std::vector<std::string>& hand, int lands, bool land_played,
                  int salt, Phase ph = Phase::PreCombatMain)
{
    BoDef(kMtn);
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = ph;
    s.step = Step::MainPhase;
    s.m_provider = &prov;
    s.players[0].life = 20 + salt;
    s.players[1].life = 20;
    s.uses_second_main = true;
    int num = 1;
    for (const std::string& n : hand) { s.players[0].hand.push_back(BoCard(n, num++)); }
    for (int k = 0; k < lands; ++k) { PutOwn(s, kMtn, 40 + k); }
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(BoCard(kMtn, 100 + k)); }
    for (int k = 0; k < 12; ++k) { s.players[1].library.push_back(BoCard("Plains", 100100 + k)); }
    s.players[0].lands_played_this_turn = land_played ? 1 : 0;
    return s;
}

Action CastOf(const std::string& name, int hand_index, const std::string& pin = std::string())
{
    const CardDefinition& d = BoDef(name);
    Action a;
    a.kind           = Action::Kind::CastFromHand;
    a.card_name      = name;
    a.hand_index     = hand_index;
    a.def            = &d;
    a.cost           = d.card.m_mana_cost;
    a.has_spectacle  = d.params.spectacle_cost.has_value();
    a.is_noncreature = !d.card.IsCreature();
    if (!pin.empty()) { a.tutor_target = pin; }
    return a;
}

std::vector<std::string> Realised(const GameState& s, const std::vector<Action>& acts)
{
    TurnSolver::Plan p;
    p.actions = acts;
    return TurnSolver::PlanCastOrderNames(s, p);
}
using Names = std::vector<std::string>;

int FindNum(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
bool InExile(const GameState& s, int number)
{
    for (const Card& c : s.exile) { if (c.m_number == number) { return true; } }
    return false;
}
}  // namespace

// ---- B1 ------------------------------------------------------------------------------------------------------------

TEST_CASE("burn B1 MTG_BURN_BLOOD_FIRST_NARROW: Blood first only for the only / one high-value target that Blood + Blaze kill")
{
    Pin o(heurarm::BURN_ORDER, true);
    Pin bf(heurarm::BURN_BLOOD_FIRST, true);
    const Names blaze_first = { kBlaze, kBlood };
    const Names blood_first = { kBlood, kBlaze };
    auto order = [&](const GameState& s) { return Realised(s, { CastOf(kBlaze, 0), CastOf(kBlood, 1) }); };
    const DecisionProvider& gold = Gold();
    {   // ONE opposing 3/3, landfall live: both forms -> Blood first.
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 1);
        Opp(s, "Body A", 900, 3);
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false); CHECK(order(s) == blood_first); }
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);  CHECK(order(s) == blood_first); }
    }
    {   // TWO 3/3s, neither high-value: the old form moves Blood first; the narrowed form keeps the USER's list.
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 2);
        Opp(s, "Body A", 900, 3);
        Opp(s, "Body B", 901, 3);
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false); CHECK(order(s) == blood_first); }
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);  CHECK(order(s) == blaze_first); }
    }
    {   // the only target is a 6/6: Blood + Blaze (2 + 3) cannot kill it -> the list.
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 3);
        Opp(s, "Body A", 900, 6);
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false); CHECK(order(s) == blood_first); }
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);  CHECK(order(s) == blaze_first); }
    }
    {   // NO landfall this turn (drop made by nothing, no land in hand): Blaze deals 1, so the cap is 3.
        GameState s3 = BoState(gold, { kBlaze, kBlood }, 4, false, 4);
        Opp(s3, "Body A", 900, 3);
        GameState s4 = BoState(gold, { kBlaze, kBlood }, 4, false, 5);
        Opp(s4, "Body A", 900, 4);
        Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);
        CHECK(order(s3) == blood_first);
        CHECK(order(s4) == blaze_first);
        // ...but a land in hand with the drop open: the land goes before Blaze (landfall 3), so a 4/4 qualifies.
        GameState s5 = BoState(gold, { kBlaze, kBlood, kMtn }, 4, false, 6);
        Opp(s5, "Body A", 900, 4);
        CHECK(order(s5) == blood_first);
    }
    {   // the only target is a 4/4 already dealt 2 this turn: Blood kills it ALONE (remaining toughness) -> Blaze first.
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 7);
        s.battlefield[static_cast<std::size_t>(Opp(s, "Body A", 900, 4))].damage = 2;
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false); CHECK(order(s) == blood_first); }   // the old test: toughness 4 > 2
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);  CHECK(order(s) == blaze_first); }
    }
    {   // a 2/2: Blood kills it alone -> Blaze first in both forms (the split / prowess case, unchanged).
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 8);
        Opp(s, "Body A", 900, 2);
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false); CHECK(order(s) == blaze_first); }
        { Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);  CHECK(order(s) == blaze_first); }
    }
    {   // the lever is a sub-lever: with MTG_BURN_BLOOD_FIRST off it changes nothing.
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 9);
        Opp(s, "Body A", 900, 3);
        Pin off(heurarm::BURN_BLOOD_FIRST, false);
        Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);
        CHECK(order(s) == blaze_first);
    }
}

TEST_CASE("burn B1 alternative MTG_BURN_BLOOD_FIRST_CAP: the toughness cap without the only / high-value clause")
{
    Pin o(heurarm::BURN_ORDER, true);
    Pin bf(heurarm::BURN_BLOOD_FIRST, true);
    const Names blaze_first = { kBlaze, kBlood };
    const Names blood_first = { kBlood, kBlaze };
    auto order = [&](const GameState& s) { return Realised(s, { CastOf(kBlaze, 0), CastOf(kBlood, 1) }); };
    const DecisionProvider& gold = Gold();
    Pin cap(heurarm::BURN_BLOOD_FIRST_CAP, true);
    {   // TWO 3/3s, neither high-value: the cap keeps Blood first (the +3 trigger line the literal narrowing drops)...
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 60);
        Opp(s, "Body A", 900, 3);
        Opp(s, "Body B", 901, 3);
        CHECK(order(s) == blood_first);
        Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);   // ...and _NARROW wins when both are set
        CHECK(order(s) == blaze_first);
    }
    {   // a 6/6: beyond Blood + Blaze -> the list (the old rule moved Blood first here)
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 61);
        Opp(s, "Body A", 900, 6);
        CHECK(order(s) == blaze_first);
    }
    {   // a 4/4 already dealt 2: Blood kills it alone -> Blaze first
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, true, 62);
        s.battlefield[static_cast<std::size_t>(Opp(s, "Body A", 900, 4))].damage = 2;
        CHECK(order(s) == blaze_first);
    }
    {   // no landfall: the cap is 3, so a 4/4 -> the list
        GameState s = BoState(gold, { kBlaze, kBlood }, 4, false, 63);
        Opp(s, "Body A", 900, 4);
        CHECK(order(s) == blaze_first);
    }
}

TEST_CASE("burn B1 in the duel: EE's lock piece is the high-value target -- Blood picks it and goes first")
{
    Pin o(heurarm::BURN_ORDER, true);
    Pin bf(heurarm::BURN_BLOOD_FIRST, true);
    const DecisionProvider& prov = BurnVsEE();
    REQUIRE(prov.DuelOpponent() != nullptr);
    const std::vector<std::string>& lock = prov.DuelOpponent()->lock_piece_names;
    CHECK(std::find(lock.begin(), lock.end(), std::string("Parallax Wave")) != lock.end());
    CHECK(std::find(lock.begin(), lock.end(), std::string("Enchanted Evening")) != lock.end());
    // A 3/3 Presence first in battlefield order, then the 4/4 Wave (both Opalescence bodies, P/T = mana value).
    GameState s = BoState(prov, { kBlaze, kBlood }, 4, true, 10);
    Opp(s, "Enchantress's Presence (opp)", duel::kProjBase + 31, 3);
    const int wave = Opp(s, "Parallax Wave (opp)", duel::kProjBase + 32, 4);
    auto order = [&]() { return Realised(s, { CastOf(kBlaze, 0), CastOf(kBlood, 1) }); };
    {
        Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, false);
        CHECK(FindBurnKillTarget(s, 0, 2) != wave);            // the base pick: the first creature
        CHECK(order() == Names({ kBlood, kBlaze }));
    }
    Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, true);
    CHECK(FindBurnKillTarget(s, 0, 2) == wave);                // the high-value creature first
    CHECK(order() == Names({ kBlood, kBlaze }));
    // Two high-value bodies: no single focus -> the list.
    GameState t = s;
    Opp(t, "Enchanted Evening (opp)", duel::kProjBase + 33, 5);
    CHECK(Realised(t, { CastOf(kBlaze, 0), CastOf(kBlood, 1) }) == Names({ kBlaze, kBlood }));
}

TEST_CASE("burn B1 in the duel: the split -- Blood and Blaze on two creatures, both die -- is offered under both forms")
{
    Pin o(heurarm::BURN_ORDER, true);
    Pin bf(heurarm::BURN_BLOOD_FIRST, true);
    const DecisionProvider& prov = BurnVsEE();
    for (int narrow = 0; narrow <= 1; ++narrow)
    {
        Pin n(heurarm::BURN_BLOOD_FIRST_NARROW, narrow != 0);
        GameState s = BoState(prov, { kBlaze, kBlood }, 4, true, 20 + narrow);
        const int a_num = duel::kProjBase + 34, b_num = duel::kProjBase + 32;
        Opp(s, "Sterling Grove (opp)", a_num, 2);         // Blood kills it alone
        Opp(s, "Parallax Wave (opp)", b_num, 3);          // Blaze (landfall 3) kills it alone
        bool found = false;
        // The EXHAUSTIVE menu (every group-wave tranche, unlimited budget). Before 2026-12-21 this failed in BOTH forms:
        // the plan signature did not key a Searing Blaze (Multi) pin, so "Blaze on the Wave" shared a signature with
        // "Blaze on the Grove" and the dedup kept the higher static plan value (PlanSignatureFast, #BT).
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlansExhaustive(s, /*is_pre_combat=*/true, nullptr, nullptr))
        {
            bool blood = false, blaze = false;
            for (const Action& a : p.actions)
            {
                if (a.kind != Action::Kind::CastFromHand) { continue; }
                if (a.card_name.str() == kBlood) { blood = true; }
                if (a.card_name.str() == kBlaze) { blaze = true; }
            }
            if (!blood || !blaze) { continue; }
            GameState r = s;
            TurnSolver::ApplyPlan(r, p, true);
            if (FindNum(r, a_num) < 0 && FindNum(r, b_num) < 0) { found = true; break; }
        }
        INFO("narrow=" << narrow);
        CHECK(found);
    }
}

// ---- B2 ------------------------------------------------------------------------------------------------------------

TEST_CASE("burn B2 MTG_BURN_LUTS_BEFORE_BLAZE: main 2, spectacle live, no land entered, none in hand -> Light Up first")
{
    Pin o(heurarm::BURN_ORDER, true);
    const DecisionProvider& gold = Gold();
    auto order = [&](const GameState& s) { return Realised(s, { CastOf(kBlaze, 0), CastOf(kLuts, 1) }); };
    const Names list = { kBlaze, kLuts }, b2 = { kLuts, kBlaze };
    auto m2 = [&](int salt)
    {
        GameState s = BoState(gold, { kBlaze, kLuts }, 3, false, salt, Phase::PostCombatMain);
        s.opponent_lost_life_this_turn = true;
        return s;
    };
    {
        const GameState s = m2(30);
        { Pin b(heurarm::BURN_LUTS_BEFORE_BLAZE, false); CHECK(order(s) == list); }
        { Pin b(heurarm::BURN_LUTS_BEFORE_BLAZE, true);  CHECK(order(s) == b2); }
        // Eidolon stays last behind both.
        Pin b(heurarm::BURN_LUTS_BEFORE_BLAZE, true);
        GameState e = s;
        e.players[0].hand.push_back(BoCard(kEid, 62));
        CHECK(Realised(e, { CastOf(kEid, 2), CastOf(kBlaze, 0), CastOf(kLuts, 1) }) == Names({ kLuts, kBlaze, kEid }));
    }
    Pin b(heurarm::BURN_LUTS_BEFORE_BLAZE, true);
    {   // main 1: the list
        GameState s = m2(31);
        s.phase = Phase::PreCombatMain;
        CHECK(order(s) == list);
    }
    {   // spectacle not live: Blaze first (it turns spectacle on)
        GameState s = m2(32);
        s.opponent_lost_life_this_turn = false;
        CHECK(order(s) == list);
    }
    {   // a land entered this turn: Blaze already has landfall
        GameState s = m2(33);
        s.players[0].lands_played_this_turn = 1;
        CHECK(order(s) == list);
    }
    {   // a land in hand: it is played before Blaze anyway
        GameState s = m2(34);
        s.players[0].hand.push_back(BoCard(kMtn, 60));
        CHECK(order(s) == list);
    }
    {   // no Searing Blaze in hand: nothing moves (Skullcrack keeps its place before Light Up)
        GameState s = m2(35);
        s.players[0].hand.erase(s.players[0].hand.begin());
        s.players[0].hand.push_back(BoCard(kSkull, 61));
        CHECK(Realised(s, { CastOf(kSkull, 1), CastOf(kLuts, 0) }) == Names({ kSkull, kLuts }));
    }
}

// ---- B3 ------------------------------------------------------------------------------------------------------------
namespace
{
// A real duel position, built through the channel: Enchanted Evening has Opalescence and an Oblivion Ring that exiled
// our `creature` (number 5); Burn's state holds the creature parked linked to the Ring's projection (#700030), and sees
// the Ring as a 3/3 Opalescence body.
GameState RingHolds(const std::string& creature, const std::vector<std::string>& hand, int lands, int opp_life, int salt)
{
    const DecisionProvider& prov = BurnVsEE();
    GameState burn = BoState(prov, hand, lands, true, salt);
    burn.players[1].life = opp_life;
    duel::PrepareDuelState(burn);
    duel::ArmCrossSide(burn, BoDeck(kEEPath).mainboard);
    PutOwn(burn, creature, 5);

    const Decklist& eedeck = BoDeck(kEEPath);
    GameState ee;
    ee.active_player_index = 0;
    ee.turn_number = 4;
    ee.m_provider = &duelprov::SelectDuelProvider(DetectDecisionProvider(eedeck), BoDeck(kBurnPath),
                                                  DetectDecisionProvider(BoDeck(kBurnPath)));
    duel::PrepareDuelState(ee);
    duel::ArmCrossSide(ee, BoDeck(kBurnPath).mainboard);
    ee.deck_has_type_statics = true;
    {
        Permanent p;
        p.card = BoCard(kOpal, 54);
        p.controller_index = p.owner_index = 0;
        ee.battlefield.push_back(p);
        p.card = BoCard(kRing, 30);
        ee.battlefield.push_back(p);
    }
    const duel::Given g = duel::Project(ee, duel::Snapshot(burn));
    ResolveEtbExileNonlandUntilLeaves(ee, 0, 30, kRing, ExileUntilLeavesPin(duel::kProjBase + 5));
    REQUIRE(FindNum(ee, duel::kProjBase + 5) < 0);
    REQUIRE(duel::Apply(burn, duel::Diff(ee, g, duel::Channel::Full)));
    RefreshTypeStatics(ee);
    duel::Project(burn, duel::Snapshot(ee));
    REQUIRE(FindNum(burn, 5) < 0);
    REQUIRE(InExile(burn, 5));
    const int ri = FindNum(burn, duel::kProjBase + 30);
    REQUIRE(ri >= 0);
    REQUIRE(burn.battlefield[static_cast<std::size_t>(ri)].card.IsCreature());
    REQUIRE(LethalToughness(burn.battlefield[static_cast<std::size_t>(ri)], burn) == 3);
    return burn;
}
const std::string kRingPin = EncodeFixedBurnPin({ duel::kProjBase + 30, -2, -1 });
}  // namespace

TEST_CASE("burn B3: the Opalescence-animated Oblivion Ring is a legal burn target; Bolting it returns Goblin Guide")
{
    Pin o(heurarm::BURN_ORDER, true);
    const GameState s = RingHolds(kGG, { kBolt }, 1, 4, 40);
    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true);
    const TurnSolver::Plan* ring = nullptr;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.actions.size() == 1 && p.actions[0].card_name.str() == kBolt && p.actions[0].tutor_target.str() == kRingPin)
        { ring = &p; break; }
    }
    REQUIRE(ring != nullptr);   // offered (BurnDuel's opposing fixed-burn axis)
    // The rollout world: the Ring dies, Goblin Guide comes back under us as a new, hasty permanent.
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, *ring, true);
    CHECK(FindNum(roll, duel::kProjBase + 30) < 0);
    const int gi = FindNum(roll, 5);
    REQUIRE(gi >= 0);
    CHECK(roll.battlefield[static_cast<std::size_t>(gi)].controller_index == 0);
    CHECK(roll.battlefield[static_cast<std::size_t>(gi)].card.HasKeyword(Keyword::Haste));
    CHECK_FALSE(InExile(roll, 5));
    // The executor world (the real GameEngine resolution), same plan.
    AIEngine eng(MulliganProfile::DefaultProfile(), 2, 50);
    MtgTestSeam::CommitPhasePlan(eng, *ring, true);
    GameEngine ge(eng);
    GameState exec = s;
    eng.TakeTurn(exec, true, [&ge](GameState& st) { MtgTestSeam::GeResolveStack(ge, st); });
    CHECK(FindNum(exec, duel::kProjBase + 30) < 0);
    CHECK(FindNum(exec, 5) >= 0);
}

TEST_CASE("burn B3: the search FINDS Bolt-the-Ring at a modest budget (the returned Goblin Guide wins next turn)")
{
    // EE at 4, one Bolt, all-Mountain library. Bolt to the face leaves EE at 1 with nothing left to deal the last
    // point; Bolting the Ring returns Goblin Guide, which attacks now (4 -> 2) and next turn (2 -> 0).
    Pin o(heurarm::BURN_ORDER, true);
    for (int lever = 0; lever <= 1; ++lever)
    {
        Pin b(heurarm::BURN_RETURN_HASTE_FIRST, lever != 0);   // an ORDER lever: the single-cast line is found either way
        const GameState s = RingHolds(kGG, { kBolt }, 1, 4, 41 + lever);
        TurnSolver::ClearPerGameCaches();
        SearchBudget budget = SearchBudget::FromVirtualMs(40);
        const TurnSolver::Plan p = TurnSolver::SolveWithLookahead(s, /*is_pre_combat=*/true, /*depth=*/3, /*max_turns=*/12,
                                                                  &budget, true, true, nullptr);
        bool bolt_ring = false;
        for (const Action& a : p.actions)
        { if (a.card_name.str() == kBolt && a.tutor_target.str() == kRingPin) { bolt_ring = true; } }
        INFO("lever=" << lever);
        CHECK(bolt_ring);
    }
}

TEST_CASE("burn B3 MTG_BURN_RETURN_HASTE_FIRST: the burn that kills the Ring holding our haste creature is cast first")
{
    Pin o(heurarm::BURN_ORDER, true);
    // Swiftspear under the Ring; Bolt at the face and Searing Blaze (landfall 3) at the Ring.
    const GameState s = RingHolds(kSS, { kBolt, kBlaze }, 3, 20, 50);
    const std::string blaze_ring = EncodeFixedBurnPin({ 0, duel::kProjBase + 30, 1 });
    const std::string bolt_face  = EncodeFixedBurnPin({ 0, -2, -1 });
    const std::vector<Action> acts = { CastOf(kBolt, 0, bolt_face), CastOf(kBlaze, 1, blaze_ring) };
    { Pin b(heurarm::BURN_RETURN_HASTE_FIRST, false); CHECK(Realised(s, acts) == Names({ kBolt, kBlaze })); }
    { Pin b(heurarm::BURN_RETURN_HASTE_FIRST, true);  CHECK(Realised(s, acts) == Names({ kBlaze, kBolt })); }
    Pin b(heurarm::BURN_RETURN_HASTE_FIRST, true);
    {   // Blaze without landfall deals 1: it does not kill the Ring -> the list.
        GameState t = RingHolds(kSS, { kBolt, kBlaze }, 3, 20, 51);
        t.players[0].lands_played_this_turn = 0;
        CHECK(Realised(t, acts) == Names({ kBolt, kBlaze }));
    }
    {   // the Ring holds an Eidolon (no haste; returning it early only taxes our later spells) -> the list.
        const GameState t = RingHolds(kEid, { kBolt, kBlaze }, 3, 20, 52);
        CHECK(Realised(t, acts) == Names({ kBolt, kBlaze }));
    }
    {   // the haste creatures in HAND still go first (rank 11 < 21).
        GameState t = RingHolds(kSS, { kBolt, kBlaze, kGG }, 3, 20, 53);
        const std::vector<Action> a3 = { CastOf(kBolt, 0, bolt_face), CastOf(kBlaze, 1, blaze_ring), CastOf(kGG, 2) };
        CHECK(Realised(t, a3) == Names({ kGG, kBlaze, kBolt }));
    }
}
