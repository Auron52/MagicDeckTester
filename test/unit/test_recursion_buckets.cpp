// Recursion I5 (2026-12-25): the USER's Recursion rules in RecursionProvider -- the discard buckets (tiers F / L, the
// Krovikan pairing, the RARE save, the graveyard order), Buried Alive's balanced all-return pick, Conflagrate's
// flashback X budget waves, the cast prune for the recurring creatures (the finishing situation), and main 2 =
// lethal Krovikan sacrifices only. Spec: docs/design/analysis-Recursion.md, "Discard buckets + cast prune (USER
// rulings 2026-12-25)" and the I5 section.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/SearchBudget.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/CastDiscard.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

extern std::vector<long long> CacheChargeDoneQuietForTest();   // src/ai/TurnSolver.cpp (Recursion I9)

namespace
{
const CardDefinition& BkDef(const std::string& name)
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
int g_bk = 700;
Card BkCard(const std::string& name)
{
    Card c = BkDef(name).card;
    c.m_number = g_bk++;
    return c;
}
const RecursionProvider& Rp()
{
    static const RecursionProvider p;
    return p;
}
const char* kK = "Krovikan Horror";
const char* kS = "Squee, Goblin Nabob";
const char* kM = "Master of Death";
const char* kCav = "Cavalier of Flame";

struct BkArm
{
    std::vector<std::pair<int, std::int8_t>> saved;
    void Set(int slot, bool on) { saved.emplace_back(slot, heurarm::t_arm[slot]); heurarm::t_arm[slot] = on ? 1 : 0; }
    ~BkArm() { for (auto it = saved.rbegin(); it != saved.rend(); ++it) { heurarm::t_arm[it->first] = it->second; } }
};

void BkPut(GameState& s, const std::string& name, bool sick = false)
{
    Permanent p;
    p.card = BkCard(name);
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
}
// `lands` on our battlefield (untapped), `hand`, `gy` (bottom first), opponent at `opp`, our life 20, land drop spent.
GameState BkBoard(const std::vector<std::string>& lands, const std::vector<std::string>& hand,
                  const std::vector<std::string>& gy = {}, int opp = 20, int salt = 0)
{
    BkDef("Mountain");
    g_bk = 700;
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 6;
    s.phase = Phase::PreCombatMain;
    s.game_seed = 7300 + salt;
    s.players[0].life = 20;
    s.players[1].life = opp;
    s.players[0].lands_played_this_turn = 1;
    for (const std::string& n : lands) { BkPut(s, n); }
    for (const std::string& n : hand) { s.players[0].hand.push_back(BkCard(n)); }
    for (const std::string& n : gy) { s.players[0].graveyard.push_back(BkCard(n)); }
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(BkCard("Mountain")); }
    s.deck_gy_readers = GyR_GraveyardOrder | GyR_CreatureNames;
    s.deck_reads_gy_order = true;
    s.deck_has_cast_discard = true;
    s.m_provider = &Rp();
    return s;
}
std::vector<std::string> Six(const char* n = "Mountain") { return std::vector<std::string>(6, n); }
// The bucket pick for n cards, as names bottom first.
std::vector<std::string> Pick(const GameState& s, int n, const std::vector<int>& excl = {}, const std::vector<std::string>& must = {})
{
    std::vector<int> bf;
    REQUIRE(Rp().DiscardBucketPick(s, 0, n, excl, must, bf));
    std::vector<std::string> out;
    for (int i : bf) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
std::vector<std::string> Sorted(std::vector<std::string> v) { std::sort(v.begin(), v.end()); return v; }
std::vector<std::string> Names(const std::vector<Card>& z)
{
    std::vector<std::string> o;
    for (const Card& c : z) { o.push_back(c.m_name.str()); }
    return o;
}
} // namespace

// ---- (1) THE DISCARD BUCKETS ----------------------------------------------------------------------------------------

TEST_CASE("Recursion buckets F1: Squee goes first; a single discard takes Squee")
{
    const GameState s = BkBoard(Six(), { "Fateful Showdown", kS, "Mountain", "Cathartic Reunion" });
    CHECK(Pick(s, 1) == std::vector<std::string>{ kS });
}

TEST_CASE("Recursion buckets F2 + graveyard order: Krovikan PAIRED with Squee, Krovikan at the bottom, Squee directly above")
{
    const GameState s = BkBoard(Six(), { "Fateful Showdown", kS, kK, "Cathartic Reunion", "Mountain" });
    CHECK(Pick(s, 2) == std::vector<std::string>{ kK, kS });
    // Master pairs when there is no Squee (our life above the floor).
    const GameState m = BkBoard(Six(), { "Fateful Showdown", kM, kK, "Cathartic Reunion", "Mountain" });
    CHECK(Pick(m, 2) == std::vector<std::string>{ kK, kM });
    // Squee directly above the top Krovikan even with a Master in the same discard.
    const GameState sm = BkBoard(Six(), { kM, kK, kS, "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(sm, 3) == std::vector<std::string>{ kK, kS, kM });
}

TEST_CASE("Recursion buckets: the two-card Krovikan cover keeps the spare Squee / Master (USER 2026-12-26); 3+ cards unchanged")
{
    BkArm arm;
    arm.Set(heurarm::RECURSION_KROV_COVER2, true);
    // Two Squees + a Krovikan, a two-card discard: Krovikan + ONE Squee on top; the spare Squee stays in hand.
    const GameState s = BkBoard(Six(), { kS, kS, kK, "Fateful Showdown", "Cathartic Reunion", "Mountain" });
    CHECK(Pick(s, 2) == std::vector<std::string>{ kK, kS });
    // Squee + Master + Krovikan: the Squee covers, the Master stays.
    const GameState sm = BkBoard(Six(), { kM, kS, kK, "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(sm, 2) == std::vector<std::string>{ kK, kS });
    // Master only, at the floor: no cover, so no Krovikan in a two-card discard (the general buckets decide the rest).
    GameState mf = BkBoard(Six(), { kM, kK, "Ivory Tower", "Fateful Showdown", "Cathartic Reunion" });
    mf.players[0].life = 1;
    const std::vector<std::string> pmf = Pick(mf, 2);
    CHECK(std::count(pmf.begin(), pmf.end(), std::string(kK)) == 0);
    // Three cards: the general buckets (every Squee, then the Krovikan under them).
    CHECK(Pick(s, 3) == std::vector<std::string>{ kK, kS, kS });
    // A single discard: Squee first (the cleanup rule).
    CHECK(Pick(s, 1) == std::vector<std::string>{ kS });
    // Lever off: the old two-card pick (the two Squees).
    {
        BkArm off;
        off.Set(heurarm::RECURSION_KROV_COVER2, false);
        CHECK(Pick(s, 2) == std::vector<std::string>{ kS, kS });
    }
}

TEST_CASE("Recursion buckets K4: a lone Krovikan is kept -- a 1-card discard cannot pair it")
{
    const GameState s = BkBoard(Six(), { kK, "Ivory Tower", "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(s, 1) == std::vector<std::string>{ "Ivory Tower" });
    // Cleanup: the provider's single candidate is the same answer.
    GameState c = BkBoard(Six(), { kK, "Ivory Tower", "Fateful Showdown", "Cathartic Reunion", "Buried Alive",
                                   "Faithless Looting", "Firestorm", "Collective Defiance" });
    const std::vector<int> cand = Rp().CleanupDiscardCandidates(c, nullptr);
    REQUIRE(cand.size() == 1u);
    CHECK(c.players[0].hand[static_cast<std::size_t>(cand[0])].m_name.str() == "Ivory Tower");
}

TEST_CASE("Recursion buckets: Conflagrate goes first on a single discard when its flashback next turn would be lethal")
{
    // Opponent at 4; hand after the discard 4 (+1 next turn) >= 4; two red sources.
    const GameState s = BkBoard(Six(), { kS, "Conflagrate", "Fateful Showdown", "Cathartic Reunion", "Mountain" }, {}, 4);
    CHECK(Pick(s, 1) == std::vector<std::string>{ "Conflagrate" });
    // Not lethal next turn: Squee first, Conflagrate is F4 behind it.
    const GameState t = BkBoard(Six(), { kS, "Conflagrate", "Fateful Showdown", "Cathartic Reunion", "Mountain" }, {}, 20);
    CHECK(Pick(t, 1) == std::vector<std::string>{ kS });
    CHECK(Sorted(Pick(t, 2)) == Sorted({ kS, "Conflagrate" }));
}

TEST_CASE("Recursion buckets F3: Master of Death only while our life stays at the floor after paying (2 with a fetch / shock pending)")
{
    GameState s = BkBoard(Six(), { kM, "Ivory Tower", "Fateful Showdown", "Cathartic Reunion" });
    s.players[0].life = 2;   // floor 1: 2 - 1 >= 1
    CHECK(Pick(s, 1) == std::vector<std::string>{ kM });
    GameState f = BkBoard(Six(), { kM, "Ivory Tower", "Fateful Showdown", "Cathartic Reunion", "Bloodstained Mire" });
    f.players[0].life = 2;   // a fetch in hand: floor 2 -> 2 - 1 < 2: the Master is held, Ivory Tower goes
    CHECK(Pick(f, 1) == std::vector<std::string>{ "Ivory Tower" });
}

TEST_CASE("Recursion buckets L1 / L2 / K2 / K3: Ivory Tower, then mana beyond 6; two cyclers and 4 mana are kept")
{
    // Board 4 mana; hand: 2 Ivory Towers, 3 Mountains, Showdown, Defiance, Reunion, Looting.
    GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain" },
                          { "Ivory Tower", "Ivory Tower", "Mountain", "Mountain", "Mountain", "Fateful Showdown",
                            "Collective Defiance", "Cathartic Reunion", "Faithless Looting" });
    CHECK(Sorted(Pick(s, 2)) == Sorted({ "Ivory Tower", "Ivory Tower" }));
    // 3: + one Mountain (mana beyond 6: board 4 + two kept lands = 6).
    CHECK(Sorted(Pick(s, 3)) == Sorted({ "Ivory Tower", "Ivory Tower", "Mountain" }));
    // 5: + the extra cyclers beyond K2 (Showdown and Reunion are kept): Looting, then Defiance.
    CHECK(Sorted(Pick(s, 5)) == Sorted({ "Ivory Tower", "Ivory Tower", "Mountain", "Faithless Looting", "Collective Defiance" }));
}

TEST_CASE("Recursion buckets L6 RARE save: no Squee / Master -> Cavalier (preferred) or another Krovikan on top of a Krovikan")
{
    // A hand Krovikan saved by the Cavalier in the same discard: Krovikan at the bottom, Cavalier above.
    const GameState c = BkBoard(Six(), { kK, kCav, "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(c, 2) == std::vector<std::string>{ kK, kCav });
    // A LONE Krovikan on top of the graveyard: the Cavalier alone covers it.
    const GameState g = BkBoard(Six(), { kCav, "Fateful Showdown", "Cathartic Reunion", "Buried Alive" }, { "Mountain", kK });
    CHECK(Pick(g, 1) == std::vector<std::string>{ kCav });
    // No Cavalier: one Krovikan given up to save another (K under K).
    const GameState k = BkBoard(Six(), { kK, kK, "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(k, 2) == std::vector<std::string>{ kK, kK });
}

TEST_CASE("Recursion buckets K1: one Buried Alive is kept while fewer than 4 recurring creatures; the second sheds first")
{
    const GameState s = BkBoard(Six(), { "Buried Alive", "Buried Alive", "Fateful Showdown", "Cathartic Reunion" });
    CHECK(Pick(s, 1) == std::vector<std::string>{ "Buried Alive" });
    // 4 recurring creatures (3 in the graveyard + a hand Krovikan... here 4 Squees in the graveyard): no BA kept.
    const GameState t = BkBoard(Six(), { "Buried Alive", "Fateful Showdown", "Cathartic Reunion", "Firestorm" },
                                { kS, kS, kS, kS });
    CHECK(Pick(t, 1) == std::vector<std::string>{ "Buried Alive" });
}

TEST_CASE("Recursion buckets: excluded cards and a pending flashback's forced copy")
{
    const GameState s = BkBoard(Six(), { kS, "Conflagrate", "Fateful Showdown", "Cathartic Reunion", "Mountain" });
    CHECK(Pick(s, 1, { 0 }) != std::vector<std::string>{ kS });          // Squee excluded (the plan uses it)
    CHECK(Pick(s, 1, {}, { "Conflagrate" }) == std::vector<std::string>{ "Conflagrate" });
}

TEST_CASE("Recursion buckets: the cast-discard axis offers ONE package per count (Cathartic Reunion, Firestorm X)")
{
    const GameState s = BkBoard(Six(), { "Cathartic Reunion", kS, kK, "Fateful Showdown", "Mountain", "Ivory Tower" });
    std::vector<std::string> pkgs;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || !p.land_to_play.empty()) { continue; }
        const Action& a = p.actions[0];
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Cathartic Reunion") { pkgs.push_back(a.pitch_name.str()); }
    }
    // Distinct packages: a plan may repeat one package across another axis (payment, order).
    std::sort(pkgs.begin(), pkgs.end());
    pkgs.erase(std::unique(pkgs.begin(), pkgs.end()), pkgs.end());
    REQUIRE(pkgs.size() == 1u);
    CHECK(castdiscard::Decode(pkgs[0]) == std::vector<std::string>{ kK, kS });
    // Lever off: the complete package fan comes back.
    BkArm arm;
    arm.Set(heurarm::RECURSION_DISCARD_BUCKETS, false);
    std::set<std::string> full;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (p.actions.size() != 1 || !p.land_to_play.empty()) { continue; }
        const Action& a = p.actions[0];
        if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Cathartic Reunion") { full.insert(a.pitch_name.str()); }
    }
    CHECK(full.size() > 1u);
}

TEST_CASE("Recursion buckets: Faithless Looting's discard resolves to the bucket pick (Krovikan bottom, Squee above, Looting on top)")
{
    GameState s = BkBoard(Six(), { "Faithless Looting", "Fateful Showdown", "Cathartic Reunion" });
    s.players[0].library.insert(s.players[0].library.begin(), BkCard(kS));
    s.players[0].library.insert(s.players[0].library.begin(), BkCard(kK));
    CHECK(Rp().PutBackSingleCandidate(s));
    // Resolve the draw-2 / discard-2 directly: hand = Showdown, Reunion + the drawn Krovikan, Squee.
    s.players[0].hand.erase(s.players[0].hand.begin());
    s.players[0].hand.push_back(s.players[0].library.front()); s.players[0].library.erase(s.players[0].library.begin());
    s.players[0].hand.push_back(s.players[0].library.front()); s.players[0].library.erase(s.players[0].library.begin());
    ResolvePutBackFromHand(s, 0, 2, "Faithless Looting", true);
    CHECK(Names(s.players[0].graveyard) == std::vector<std::string>{ kK, kS });
    CHECK(Sorted(Names(s.players[0].hand)) == Sorted({ "Fateful Showdown", "Cathartic Reunion" }));
}

TEST_CASE("Recursion graveyard order (USER Q24): non-creatures at the bottom, then Krovikans, then Squee / Master / the rest")
{
    const GameState s = BkBoard(Six(), {});
    auto arr = [&](const std::vector<Card>& gy, std::size_t start)
    {
        const std::vector<int> perm = Rp().GraveyardArrangement(s, gy, start);
        std::vector<std::string> names;
        for (int k : perm) { names.push_back(gy[start + static_cast<std::size_t>(k)].m_name.str()); }
        return names;
    };
    // "with non-creatures at the bottom, Krovikans next and finally the rest of the creatures"; Squee directly above
    // the top Krovikan (Master if no Squee).
    CHECK(arr({ BkCard("Mountain"), BkCard(kM), BkCard("Ivory Tower"), BkCard(kS), BkCard(kK) }, 1)
          == std::vector<std::string>{ "Ivory Tower", kK, kS, kM });
    CHECK(arr({ BkCard(kM), BkCard("Cathartic Reunion"), BkCard(kK), BkCard("Cavalier of Flame"), BkCard(kK) }, 0)
          == std::vector<std::string>{ "Cathartic Reunion", kK, kK, kM, "Cavalier of Flame" });
    // No other creature: the top Krovikan stays open (nothing lands on it from the batch).
    CHECK(arr({ BkCard(kK), BkCard("Mountain"), BkCard("Conflagrate") }, 0)
          == std::vector<std::string>{ "Mountain", "Conflagrate", kK });
    // An OPEN Krovikan already on top of the graveyard: the creature cards go first and cover it (the USER's first
    // order), the non-creatures last.
    CHECK(arr({ BkCard("Mountain"), BkCard(kK), BkCard("Ivory Tower"), BkCard(kS), BkCard(kK) }, 2)
          == std::vector<std::string>{ kK, kS, "Ivory Tower" });
    CHECK(arr({ BkCard(kK), BkCard("Ivory Tower"), BkCard("Mountain") }, 1)
          == std::vector<std::string>{ "Ivory Tower", "Mountain" });
}

TEST_CASE("Recursion graveyard order RULE (USER Q24, MTG_RECURSION_GY_ORDER_RULE default ON): every batch closes in the rule's order; no order site is searched")
{
    GameState s = BkBoard(Six(), { "Fateful Showdown", kS, "Mountain", kK, "Cathartic Reunion" }, { "Mountain" });
    CHECK(Rp().GraveyardOrderByRule(s));
    // One option at every searched order site.
    std::vector<Card> batch(s.players[0].hand.begin() + 1, s.players[0].hand.end());
    CHECK(castdiscard::ObservableArrangements(s, 0, batch, &s.players[0].hand[0]).size() == 1u);
    // The batch takes the rule's arrangement when it closes, whatever order it arrived in.
    {
        GyShuffleBatch gyb(s);
        for (int i = static_cast<int>(s.players[0].hand.size()) - 1; i >= 1; --i) { DiscardCardFromHand(s, 0, i, nullptr, "test"); }
    }
    CHECK(Names(s.players[0].graveyard) == std::vector<std::string>{ "Mountain", "Cathartic Reunion", "Mountain", kK, kS });
    // =0: the batch keeps its arrival order and the order is searched again.
    BkArm arm;
    arm.Set(heurarm::RECURSION_GY_ORDER_RULE, false);
    GameState o = BkBoard(Six(), { "Fateful Showdown", kS, "Mountain", kK, "Cathartic Reunion" }, { "Mountain" });
    CHECK_FALSE(Rp().GraveyardOrderByRule(o));
    std::vector<Card> b2(o.players[0].hand.begin() + 1, o.players[0].hand.end());
    CHECK(castdiscard::ObservableArrangements(o, 0, b2, &o.players[0].hand[0]).size() > 1u);
}

// ---- (2) BURIED ALIVE ---------------------------------------------------------------------------------------------------

namespace
{
GameState BaBoard(const std::vector<std::string>& hand, const std::vector<std::string>& gy, int kl, int sl, int ml)
{
    GameState s = BkBoard(Six(), hand, gy);
    s.players[0].library = Library();
    for (int i = 0; i < kl; ++i) { s.players[0].library.push_back(BkCard(kK)); }
    for (int i = 0; i < sl; ++i) { s.players[0].library.push_back(BkCard(kS)); }
    for (int i = 0; i < ml; ++i) { s.players[0].library.push_back(BkCard(kM)); }
    for (int i = 0; i < 8; ++i) { s.players[0].library.push_back(BkCard("Mountain")); }
    return s;
}
std::vector<std::string> Ba(const GameState& s)
{
    std::vector<std::string> out;
    REQUIRE(Rp().EntombPick(s, 0, 3, out));
    return out;
}
} // namespace

TEST_CASE("Recursion Buried Alive: balanced -> a pair plus one extra Squee; Krovikans at the bottom, all can return")
{
    CHECK(Ba(BaBoard({}, {}, 4, 4, 2)) == std::vector<std::string>{ kK, kS, kS });
}

TEST_CASE("Recursion Buried Alive: more Squee/Master than Krovikans -> more Krovikan; more Krovikans -> more Squee")
{
    CHECK(Ba(BaBoard({ kS, kS }, {}, 4, 4, 2)) == std::vector<std::string>{ kK, kK, kS });
    CHECK(Ba(BaBoard({ kK, kK }, {}, 4, 4, 2)) == std::vector<std::string>{ kS, kS, kS });
    // Graveyard counts too: a returnable graveyard Krovikan (a creature above it) and a graveyard Squee.
    CHECK(Ba(BaBoard({ kK }, { kK, kS }, 4, 4, 2)) == std::vector<std::string>{ kK, kS, kS });
}

TEST_CASE("Recursion Buried Alive: Master stands in for Squee only when no Squee is left; no recurring top -> no Krovikan")
{
    CHECK(Ba(BaBoard({}, {}, 4, 0, 2)) == std::vector<std::string>{ kK, kM, kM });
    CHECK(Ba(BaBoard({}, {}, 4, 1, 2)) == std::vector<std::string>{ kK, kS, kM });
    CHECK(Ba(BaBoard({}, {}, 4, 0, 0)).empty());   // fail to find: a Krovikan alone could never return
    // The axis / playout read the same single package.
    const GameState s = BaBoard({ "Buried Alive" }, {}, 4, 4, 2);
    const std::vector<std::string> pk = castdiscard::EntombPackages(s, 0, BkDef("Buried Alive"), s.players[0].hand[0].m_number);
    REQUIRE(pk.size() == 1u);
    CHECK(castdiscard::Decode(pk[0]) == std::vector<std::string>{ kK, kS, kS });
}

TEST_CASE("Recursion Buried Alive: a lone Krovikan on top of the graveyard counts once covered")
{
    // gy top = lone Krovikan: K = 1, S = 0 -> a Krovikan + two Squees balances 2 : 2.
    CHECK(Ba(BaBoard({}, { "Mountain", kK }, 4, 4, 2)) == std::vector<std::string>{ kK, kS, kS });
}

// ---- (3) CONFLAGRATE's FLASHBACK X WAVES ----------------------------------------------------------------------------------

namespace
{
std::set<int> FlashbackXs(const GameState& s)
{
    std::set<int> xs;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromGraveyard && a.card_name.str() == "Conflagrate") { xs.insert(a.chosen_x); } }
    }
    return xs;
}
} // namespace

TEST_CASE("Recursion Conflagrate waves: every X at an unlimited budget; X = lethal / X = whole hand once the budget is spent")
{
    BkArm cp;   // the waves are the count prune's predecessor: measure them with the prune off
    cp.Set(heurarm::RECURSION_COUNT_PRUNE, false);
    const std::vector<std::string> hand = { "Mountain", "Mountain", "Ivory Tower", "Ivory Tower", "Sol Ring" };
    // Opponent at 20: no lethal X; the whole hand (5) is wave 1.
    const GameState s = BkBoard(Six(), hand, { "Conflagrate" }, 20, 1);
    CHECK(FlashbackXs(s) == std::set<int>{ 0, 1, 2, 3, 4, 5 });
    SearchBudget spent(1);
    spent.Consume(10);
    REQUIRE(spent.Exhausted());
    SearchBudget* prev = TurnSolver::SwapDecisionBudgetForTest(&spent);
    const GameState s2 = BkBoard(Six(), hand, { "Conflagrate" }, 20, 2);
    const std::set<int> w = FlashbackXs(s2);
    // Opponent at 3: X = 3 is lethal (larger X are dominated and never offered).
    const GameState s3 = BkBoard(Six(), hand, { "Conflagrate" }, 3, 3);
    const std::set<int> w3 = FlashbackXs(s3);
    TurnSolver::SwapDecisionBudgetForTest(prev);
    CHECK(w == std::set<int>{ 5 });
    CHECK(w3 == std::set<int>{ 3 });
    // A budget that is NOT spent admits every X.
    SearchBudget fresh(1000000);
    prev = TurnSolver::SwapDecisionBudgetForTest(&fresh);
    const GameState s4 = BkBoard(Six(), hand, { "Conflagrate" }, 20, 4);
    const std::set<int> w4 = FlashbackXs(s4);
    TurnSolver::SwapDecisionBudgetForTest(prev);
    CHECK(w4 == std::set<int>{ 0, 1, 2, 3, 4, 5 });
}

// ---- (3b) THE LAND-OPTION WAVE (Recursion I12) ------------------------------------------------------------------------------

namespace
{
std::set<std::string> PlanLands(const GameState& s)
{
    std::set<std::string> ls;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { ls.insert(p.land_to_play); }
    return ls;
}
GameState LwBoard(int salt)
{
    GameState s = BkBoard({ "Mountain", "Mountain" }, { "Reliquary Tower", "Steam Vents", "Blood Crypt", "Rakdos Carnarium",
                                                       "Faithless Looting", "Cathartic Reunion" }, {}, 20, 40 + salt);
    s.players[0].lands_played_this_turn = 0;
    return s;
}
} // namespace

TEST_CASE("Recursion land-option wave: every land with the budget open or unlimited; two lands + the deferred drop once spent")
{
    BkArm arm;
    arm.Set(heurarm::LAND_OPTION_WAVE, true);
    const std::set<std::string> whole = PlanLands(LwBoard(1));   // no decision budget installed: unlimited
    REQUIRE(whole.count("") == 1);
    REQUIRE(whole.size() >= 4);                                  // the deferred drop + at least three land options
    SearchBudget fresh(1000000000LL);
    SearchBudget* prev = TurnSolver::SwapDecisionBudgetForTest(&fresh);
    const std::set<std::string> open = PlanLands(LwBoard(2));
    TurnSolver::SwapDecisionBudgetForTest(prev);
    CHECK(open == whole);
    SearchBudget spent(1);
    spent.Consume(10);
    REQUIRE(spent.Exhausted());
    prev = TurnSolver::SwapDecisionBudgetForTest(&spent);
    const std::set<std::string> waved = PlanLands(LwBoard(3));
    {
        BkArm off;
        off.Set(heurarm::LAND_OPTION_WAVE, false);
        const std::set<std::string> lever_off = PlanLands(LwBoard(4));
        CHECK(lever_off == whole);
    }
    TurnSolver::SwapDecisionBudgetForTest(prev);
    CHECK(waved.count("") == 1);                                 // the deferred drop is never cut
    CHECK(waved.size() == 3);                                    // two land representatives + the deferred drop
    for (const std::string& l : waved) { CHECK(whole.count(l) == 1); }
}

// ---- (4) THE CAST PRUNE ---------------------------------------------------------------------------------------------------

namespace
{
Action CastOf(const GameState& s, const std::string& name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = InternedName(name);
    a.def = &BkDef(name);
    for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
    { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name.str() == name) { a.hand_index = i; break; } }
    return a;
}
bool CastsSquee(const GameState& s)
{
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    { for (const Action& a : p.actions) { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == kS) { return true; } } }
    return false;
}
} // namespace

TEST_CASE("Recursion cast prune: recurring creatures are cast only in the finishing situation")
{
    // Finishing: opponent at 4, no engine card in hand, no flashback in the graveyard.
    GameState f = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain", "Mountain", "Mountain" }, { kM, kK }, {}, 4);
    CHECK(Rp().CollectedActionAllowed(f, CastOf(f, kM), true));
    CHECK(Rp().CollectedActionAllowed(f, CastOf(f, kK), true));
    // An engine card in hand -> not cast.
    GameState e = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kM, kK, "Faithless Looting" }, {}, 4);
    CHECK_FALSE(Rp().CollectedActionAllowed(e, CastOf(e, kM), true));
    CHECK_FALSE(Rp().CollectedActionAllowed(e, CastOf(e, kK), true));
    // A flashback card in the graveyard -> not cast.
    GameState g = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kM }, { "Faithless Looting" }, 4);
    CHECK_FALSE(Rp().CollectedActionAllowed(g, CastOf(g, kM), true));
    // The opponent above 6 -> not cast.
    GameState h = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kM }, {}, 7);
    CHECK_FALSE(Rp().CollectedActionAllowed(h, CastOf(h, kM), true));
    // Other casts are untouched.
    CHECK(Rp().CollectedActionAllowed(e, CastOf(e, "Faithless Looting"), true));
    // Lever off: everything castable.
    BkArm arm;
    arm.Set(heurarm::RECURSION_CAST_PRUNE, false);
    CHECK(Rp().CollectedActionAllowed(e, CastOf(e, kM), true));
}

TEST_CASE("Recursion cast prune: Squee only under its cheap gate (Krovikan out with {1} spare, or the attack reaches)")
{
    // Krovikan on the battlefield, 5 Mountains (3 for Squee + 1 spare), opponent at 4: admitted, and the enumerator offers it.
    GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { kS }, {}, 4);
    BkPut(s, kK);
    CHECK(Rp().CollectedActionAllowed(s, CastOf(s, kS), true));
    CHECK(CastsSquee(s));
    // No Krovikan and no attack that reaches: not offered.
    GameState n = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { kS }, {}, 4);
    CHECK_FALSE(Rp().CollectedActionAllowed(n, CastOf(n, kS), true));
    CHECK_FALSE(CastsSquee(n));
    // Krovikan but only 3 mana (no {1} after the cast) and 2 + 1 power < 4: not offered.
    GameState t = BkBoard({ "Mountain", "Mountain", "Mountain" }, { kS }, {}, 4);
    BkPut(t, kK);
    CHECK_FALSE(Rp().CollectedActionAllowed(t, CastOf(t, kS), true));
    // ...but at 3 life the next attack (Krovikan 2 + Squee 1) reaches: admitted.
    t.players[1].life = 3;
    CHECK(Rp().CollectedActionAllowed(t, CastOf(t, kS), true));
}

TEST_CASE("Recursion cast prune, Q22 amendment (MTG_RECURSION_CAST_PRUNE_ANY_LIFE, default OFF): no engine left -> Master / Krovikan at any life")
{
    // Seed 9104 gi 3's shape: opponent at 17, hand Mountain + Master + Krovikan, no flashback in the graveyard.
    GameState h = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain", "Mountain", "Mountain" }, { kM, kK, "Mountain" }, {}, 17);
    // Default (lever off): the USER's rule as written -- the opponent above 6 keeps them out.
    CHECK_FALSE(Rp().CollectedActionAllowed(h, CastOf(h, kM), true));
    CHECK_FALSE(Rp().CollectedActionAllowed(h, CastOf(h, kK), true));
    BkArm arm;
    arm.Set(heurarm::RECURSION_CAST_PRUNE_ANY_LIFE, true);
    CHECK(Rp().CollectedActionAllowed(h, CastOf(h, kM), true));
    CHECK(Rp().CollectedActionAllowed(h, CastOf(h, kK), true));
    // An engine card in hand still keeps them out.
    GameState e = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kM, kK, "Faithless Looting" }, {}, 17);
    CHECK_FALSE(Rp().CollectedActionAllowed(e, CastOf(e, kM), true));
    CHECK_FALSE(Rp().CollectedActionAllowed(e, CastOf(e, kK), true));
    // A flashback card in the graveyard (Looting or Conflagrate) still keeps them out.
    GameState g = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kM }, { "Conflagrate" }, 17);
    CHECK_FALSE(Rp().CollectedActionAllowed(g, CastOf(g, kM), true));
    GameState g2 = BkBoard({ "Blood Crypt", "Steam Vents", "Mountain" }, { kK }, { "Faithless Looting" }, 17);
    CHECK_FALSE(Rp().CollectedActionAllowed(g2, CastOf(g2, kK), true));
    // Squee's gate is unchanged: Krovikan out with mana to spare, but the opponent at 17 -> not cast.
    GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { kS }, {}, 17);
    BkPut(s, kK);
    CHECK_FALSE(Rp().CollectedActionAllowed(s, CastOf(s, kS), true));
    CHECK_FALSE(CastsSquee(s));
    s.players[1].life = 4;
    CHECK(Rp().CollectedActionAllowed(s, CastOf(s, kS), true));
    // The amendment only widens the cast prune: with the prune itself off everything is castable either way.
    arm.Set(heurarm::RECURSION_CAST_PRUNE, false);
    CHECK(Rp().CollectedActionAllowed(e, CastOf(e, kM), true));
}

TEST_CASE("Recursion cast prune: Firestorm never targets a hand creature whose cast the prune removed (I5b exact fold)")
{
    // Firestorm is an engine card, so Squee's cast is pruned: no plan can land Squee, and a Firestorm set naming its
    // hand card would fail FirestormTargetsLegal at apply (a dead variant; seed 9103 gi 2 fanned 511,164 of them at
    // one T7 node, the 4 GB abort). With the prune off Squee is castable and a plan casting it first may target it.
    const auto names_squee = [](const GameState& s)
    {
        const int squee = s.players[0].hand[1].m_number;
        int fs = 0;
        bool named = false;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            {
                if (a.card_name.str() != "Firestorm") { continue; }
                ++fs;
                std::vector<int> ts;
                castdiscard::DecodeTargets(a.tutor_target.str(), ts);
                if (std::find(ts.begin(), ts.end(), squee) != ts.end()) { named = true; }
            }
        }
        CHECK(fs > 0);
        return named;
    };
    const GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" },
                                { "Firestorm", kS, "Mountain", "Mountain" }, {}, 20);
    CHECK_FALSE(names_squee(s));
    BkArm arm;
    arm.Set(heurarm::RECURSION_CAST_PRUNE, false);
    CHECK(names_squee(s));
}

// ---- (5) MAIN 2 = LETHAL KROVIKAN SACRIFICES ONLY ---------------------------------------------------------------------

TEST_CASE("Recursion Horror re-solve (MTG_RECURSION_HORROR_RESOLVE, default OFF): an uncovered reader on top of the graveyard is a site-9 key")
{
    // Krovikan Horror on top of our graveyard (nothing above it): the board key appears only with the lever on.
    const GameState s = BkBoard({ "Mountain", "Mountain" }, { "Faithless Looting" }, { "Mountain", kK }, 20);
    const std::size_t off = TurnSolver::SnapshotActivatableAbilities(s).size();
    BkArm arm;
    arm.Set(heurarm::RECURSION_HORROR_RESOLVE, true);
    const std::size_t on = TurnSolver::SnapshotActivatableAbilities(s).size();
    CHECK(on == off + 1);
    // Covered by a creature card (Squee above it): returnable already, no key.
    const GameState c = BkBoard({ "Mountain", "Mountain" }, { "Faithless Looting" }, { kK, kS }, 20);
    const std::size_t c_on = TurnSolver::SnapshotActivatableAbilities(c).size();
    arm.Set(heurarm::RECURSION_HORROR_RESOLVE, false);
    CHECK(TurnSolver::SnapshotActivatableAbilities(c).size() == c_on);
}

TEST_CASE("Recursion main 2: Krovikan can sacrifice ITSELF and still deal its damage (last known information)")
{
    GameState s = BkBoard({ "Mountain" }, {}, {}, 4);
    BkPut(s, kK);
    const int horror = s.battlefield.back().card.m_number;
    ApplySacCreatureOutlet(s, 0, horror, horror);
    CHECK(s.players[1].life == 3);
    CHECK(Names(s.players[0].graveyard) == std::vector<std::string>{ kK });
}

TEST_CASE("Recursion main 2: opens only when the sacrifices can be lethal (an over-estimating bound)")
{
    GameState s = BkBoard({ "Mountain", "Mountain" }, {}, {}, 2);
    s.phase = Phase::PostCombatMain;
    BkPut(s, kK);
    BkPut(s, kS, true);
    CHECK(Rp().MayOpenRestrictedSecondMain());
    CHECK(Rp().RestrictedSecondMainLive(s));          // 2 bodies x 2 mana = 2 pings >= 2
    s.players[1].life = 3;
    CHECK_FALSE(Rp().RestrictedSecondMainLive(s));    // 2 < 3
    // Cavalier of Flame's death trigger counts (X = lands in our graveyard).
    GameState c = BkBoard({ "Mountain", "Mountain" }, {}, { "Mountain", "Mountain", "Mountain" }, 5);
    c.phase = Phase::PostCombatMain;
    BkPut(c, kK);
    BkPut(c, kCav);
    CHECK(Rp().RestrictedSecondMainLive(c));          // 2 pings + 3 (Cavalier) >= 5
    // No Krovikan: closed.
    GameState n = BkBoard({ "Mountain", "Mountain" }, {}, {}, 1);
    BkPut(n, kS);
    CHECK_FALSE(Rp().RestrictedSecondMainLive(n));
    // The menu: the damage sac activations only.
    Action sac;
    sac.kind = Action::Kind::SacCreatureOutlet;
    sac.card_name = InternedName(kK);
    sac.def = &BkDef(kK);
    CHECK(Rp().RestrictedSecondMainAdmits(s, sac));
    CHECK_FALSE(Rp().RestrictedSecondMainAdmits(s, CastOf(BkBoard({}, { "Firestorm" }), "Firestorm")));
}

TEST_CASE("Recursion main 2: the deck plays no FULL second main under the lever (the restricted one replaces it)")
{
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Recursion/Recursion.cod"));
    BkDef(kK);
    CHECK_FALSE(GoldFishRunner::DeckUsesSecondMain(deck));
    BkArm arm;
    arm.Set(heurarm::RECURSION_M2_KROVIKAN, false);
    CHECK(GoldFishRunner::DeckUsesSecondMain(deck));
}

TEST_CASE("Recursion finishing (USER example): opponent at 4, Krovikan out, 5 mana, Squee in hand -> attack, sacrifice Squee and Krovikan itself: win this turn")
{
    for (const int budget_ms : { 0, 50 })
    {
        CAPTURE(budget_ms);
        GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" }, { kS }, {}, 4, 10 + budget_ms);
        BkPut(s, kK);
        s.uses_second_main = false;   // MTG_RECURSION_M2_KROVIKAN: the restricted main 2
        AIEngine ai(MulliganProfile::DefaultProfile(), 2, budget_ms);
        ai.SetMaxTurns(8);
        GameEngine game(ai);
        MtgTestSeam::GeMainPhase(game, s, true);
        if (s.players[1].life > 0) { MtgTestSeam::GeCombatPhase(game, s); }
        if (s.players[1].life > 0) { MtgTestSeam::GeMainPhase(game, s, false); }
        CHECK(s.players[1].life <= 0);
    }
}

// ---- (6) I7: FIRESTORM's OPPONENT-CREATURE FOLD + THE DISCARD COUNT PRUNE ------------------------------------------------

namespace
{
// A passive goldfish spawn (GameState::opponent_spawns' token shape) or, with number < 500000, a real opposing creature.
void BkOppCreature(GameState& s, int number, const std::string& name)
{
    Permanent p;
    p.card.m_name = InternedName(name);
    p.card.AddType(CardType::Creature);
    p.card.m_power = 4;
    p.card.m_toughness = 4;
    p.card.m_number = number;
    p.controller_index = 1;
    p.owner_index = 1;
    s.battlefield.push_back(p);
}
template <class T> std::string SetStr(const std::set<T>& v)
{
    std::string r = "{";
    for (const T& x : v) { r += std::to_string(x) + ","; }
    return r + "}";
}
std::set<std::vector<int>> FsSets(const GameState& s, int x, bool opp_free)
{
    const std::vector<std::vector<int>> v = castdiscard::FirestormTargetSets(s, 0, BkDef("Firestorm"), x, true, nullptr, opp_free);
    return std::set<std::vector<int>>(v.begin(), v.end());
}
std::set<int> CastXs(const GameState& s, const std::string& name, bool from_gy)
{
    std::set<int> xs;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            const bool gy = a.kind == Action::Kind::CastFromGraveyard;
            if (gy == from_gy && (gy || a.kind == Action::Kind::CastFromHand) && a.card_name.str() == name) { xs.insert(a.chosen_x); }
        }
    }
    return xs;
}
} // namespace

TEST_CASE("Recursion I7 Firestorm fold: opponent creatures are one class; YOU is a target only once every opponent creature is")
{
    GameState s = BkBoard(Six(), { "Firestorm", "Mountain", "Mountain", "Mountain" });
    BkOppCreature(s, 500000, "4/4 Creature");
    BkOppCreature(s, 500001, "3/3 Creature");   // a different body: still interchangeable under the fold
    CHECK(castdiscard::OpponentBoardPassive(s, 0));
    // X = 2: unfolded {face, you} and the face + each creature class; folded only face + a creature.
    const auto u2 = FsSets(s, 2, false), f2 = FsSets(s, 2, true);
    CHECK(u2.count({ 0, -1 }) == 1u);
    CHECK(u2.size() == 3u);
    REQUIRE(f2.size() == 1u);
    CHECK(f2.begin()->size() == 2u);
    CHECK(std::find(f2.begin()->begin(), f2.begin()->end(), -1) == f2.begin()->end());
    // X = 3: face + both creatures only (you is dominated while a creature is free).
    const auto f3 = FsSets(s, 3, true);
    CHECK(f3 == std::set<std::vector<int>>{ { 0, 500000, 500001 } });
    // X = 4: every creature is used, so you are needed.
    const auto f4 = FsSets(s, 4, true);
    CHECK(f4 == std::set<std::vector<int>>{ { 0, -1, 500000, 500001 } });
    // The provider vouches it (lever on), not in human play; =0 hatch.
    CHECK(Rp().OpponentCreatureTargetsInert(s));
    BkArm arm;
    arm.Set(heurarm::RECURSION_FS_OPP_FREE, false);
    CHECK_FALSE(Rp().OpponentCreatureTargetsInert(s));
    // A real opposing creature (not a passive spawn): the board is not passive, the enumeration does not fold.
    GameState r = BkBoard(Six(), { "Firestorm", "Mountain" });
    BkOppCreature(r, 61, "Grizzly Bears");
    CHECK_FALSE(castdiscard::OpponentBoardPassive(r, 0));
}

TEST_CASE("Recursion I7 count prune: free = |F| (recurring), pitch = |F u L| (+ junk); the K buckets are kept")
{
    // Six lands out: hand mana is beyond 6 (L2). F = Squee + Krovikan (paired); L = two Ivory Towers + the Mountain;
    // K2 keeps Fateful Showdown and Cathartic Reunion.
    const GameState s = BkBoard(Six(), { kS, kK, "Ivory Tower", "Ivory Tower", "Fateful Showdown", "Cathartic Reunion", "Mountain" });
    int f = -1, fl = -1, fl_floor = 0;
    REQUIRE(Rp().DiscardCountPrune(s, 0, {}, f, fl, fl_floor));
    CHECK(f == 2);
    CHECK(fl == 5);
    // Excluding the Squee's slot (a cast card): the Krovikan alone is unpaired, so it is kept (K4).
    REQUIRE(Rp().DiscardCountPrune(s, 0, { 0 }, f, fl, fl_floor));
    CHECK(f == 0);
    CHECK(fl == 3);
    BkArm arm;
    arm.Set(heurarm::RECURSION_COUNT_PRUNE, false);
    CHECK_FALSE(Rp().DiscardCountPrune(s, 0, {}, f, fl, fl_floor));
}

TEST_CASE("Recursion I7 count prune: Firestorm X = |F| capped at the targets, plus the smallest lethal X")
{
    // Hand minus Firestorm: Squee + Krovikan (F = 2), Ivory Tower, Mountain. Targets: face + you = 2.
    const std::vector<std::string> hand = { "Firestorm", kS, kK, "Ivory Tower", "Mountain" };
    CHECK(CastXs(BkBoard(Six(), hand, {}, 20, 1), "Firestorm", false) == std::set<int>{ 2 });
    // Opponent at 1: X = 1 is the smallest lethal X (X = 2 is lethal too and wins no sooner: not offered).
    CHECK(SetStr(CastXs(BkBoard(Six(), hand, {}, 1, 2), "Firestorm", false)) == SetStr(std::set<int>{ 1 }));
    // No recurring card: X = 0 only (the junk is not pitched to a non-lethal cost).
    CHECK(CastXs(BkBoard(Six(), { "Firestorm", "Ivory Tower", "Mountain", "Mountain" }, {}, 20, 3), "Firestorm", false)
          == std::set<int>{ 0 });
    // A real opposing creature: every X stays searched (the future 1v1 board wipe).
    GameState r = BkBoard(Six(), hand, {}, 20, 4);
    BkOppCreature(r, 61, "Grizzly Bears");
    CHECK(CastXs(r, "Firestorm", false).size() > 1u);
    BkArm arm;
    arm.Set(heurarm::RECURSION_COUNT_PRUNE, false);
    CHECK(CastXs(BkBoard(Six(), hand, {}, 20, 5), "Firestorm", false) == std::set<int>{ 0, 1, 2 });
}

TEST_CASE("Recursion I7 count prune: the Conflagrate flashback X = the smallest lethal X and |F| only (no whole hand, no waves)")
{
    const std::vector<std::string> hand = { "Mountain", "Mountain", "Ivory Tower", "Ivory Tower", "Sol Ring" };
    CHECK(FlashbackXs(BkBoard(Six(), hand, { "Conflagrate" }, 20, 1)) == std::set<int>{ 0 });
    CHECK(FlashbackXs(BkBoard(Six(), hand, { "Conflagrate" }, 3, 2)) == std::set<int>{ 0, 3 });
    std::vector<std::string> h2 = hand;
    h2.push_back(kS);
    CHECK(FlashbackXs(BkBoard(Six(), h2, { "Conflagrate" }, 20, 3)) == std::set<int>{ 1 });
}

TEST_CASE("Recursion I7 count prune: Cavalier of Flame's ETB discard takes exactly |F u L|")
{
    // Lands: six out; hand: Cavalier, Squee, two Ivory Towers, Fateful Showdown. Minus the Cavalier: F = Squee,
    // L = two Towers -> one package of 3 cards. (A plan that casts an Ivory Tower first holds F u L = Squee + the other
    // Tower at the ETB: 2 cards, and so does one casting it later: a card the plan casts is not discardable. Each
    // hand gets exactly one count.)
    GameState s = BkBoard({ "Mountain", "Mountain", "Mountain", "Mountain", "Mountain", "Mountain" },
                          { kCav, kS, "Ivory Tower", "Ivory Tower", "Fateful Showdown" });
    std::set<std::size_t> sizes, after_tower;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int towers = 0;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Ivory Tower") { ++towers; } }
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == kCav)
            { (towers == 0 ? sizes : after_tower).insert(castdiscard::Decode(a.tutor_target.str()).size()); }
        }
    }
    REQUIRE_FALSE(sizes.empty());
    CHECK(SetStr(sizes) == SetStr(std::set<std::size_t>{ 3u }));
    if (!after_tower.empty()) { CHECK(SetStr(after_tower) == SetStr(std::set<std::size_t>{ 2u })); }
    BkArm arm;
    arm.Set(heurarm::RECURSION_COUNT_PRUNE, false);
    std::set<std::size_t> all;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == kCav)
            { all.insert(castdiscard::Decode(a.tutor_target.str()).size()); }
        }
    }
    CHECK(all.size() > 1u);
}

TEST_CASE("Recursion I7 count prune: a lethal Firestorm may target US for the missing target, only above the life floor")
{
    // No creatures anywhere: the targets are the opponent and us. Opponent at 2: X = 2 (face + us) is lethal.
    const std::vector<std::string> hand = { "Firestorm", "Mountain", "Mountain" };
    const GameState s = BkBoard(Six(), hand, {}, 2, 1);
    bool self_lethal = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() != "Firestorm" || a.chosen_x != 2) { continue; }
            std::vector<int> ts;
            REQUIRE(castdiscard::DecodeTargets(a.tutor_target.str(), ts));
            if (std::find(ts.begin(), ts.end(), -1) != ts.end() && std::find(ts.begin(), ts.end(), 0) != ts.end()) { self_lethal = true; }
            CHECK(castdiscard::FirestormTargetsLegal(s, 0, BkDef("Firestorm"), ts, 2));   // the controller is a legal target
        }
    }
    CHECK(self_lethal);
    // Our life 2: 2 - 2 = 0 is below the floor (1), so the self-targeting lethal X is not offered.
    GameState low = BkBoard(Six(), hand, {}, 2, 2);
    low.players[0].life = 2;
    CHECK(CastXs(low, "Firestorm", false).count(2) == 0u);
}

TEST_CASE("Recursion I8 return wave (MTG_RECURSION_RETURN_WAVE, default OFF): the return-axis codes wait once the budget is spent")
{
    // Master of Death in the graveyard arms the axis's Master bit (one non-default code per plan). With the lever on and
    // the decision budget Exhausted() a plan keeps the defaults; an unlimited budget (none installed) and a budget with
    // room keep every code, exactly as with the lever off.
    // The always-return prune (I9, default ON) removes the axis's codes outright; this test measures the wave under it OFF.
    BkArm arm;
    arm.Set(heurarm::RECURSION_ALWAYS_RETURN, false);
    const GameState s = BkBoard(Six(), { "Cathartic Reunion", "Mountain", "Ivory Tower" }, { kM });
    auto coded = [&]
    {
        TurnSolver::ClearPerGameCaches();
        int n = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { if (p.upkeep_gy_reanimate_choice > 0) { ++n; } }
        return n;
    };
    const int off = coded();
    REQUIRE(off > 0);
    arm.Set(heurarm::RECURSION_RETURN_WAVE, true);
    CHECK(coded() == off);   // no budget installed: unlimited, every code
    SearchBudget room(1000000000LL);
    SearchBudget* const prev = TurnSolver::SwapDecisionBudgetForTest(&room);
    CHECK(coded() == off);
    SearchBudget spent(1);
    spent.Consume(5);
    TurnSolver::SwapDecisionBudgetForTest(&spent);
    CHECK(coded() == 0);
    TurnSolver::SwapDecisionBudgetForTest(prev);
    TurnSolver::ClearPerGameCaches();
}

TEST_CASE("Recursion I9 always-return (MTG_RECURSION_ALWAYS_RETURN, USER-directed, default ON): Master / Krovikan / Squee always come back")
{
    // USER 2026-12-26: "Why have a return choice? Just heuristically prune that and always bring them back."
    // "Naturally we should not bring Master of Death back if it would kill us, but that is pretty much it."
    // "Same with Squee of course."
    auto count = [](const std::vector<Card>& z, const char* n)
    { int k = 0; for (const Card& c : z) { if (c.m_name.str() == n) { ++k; } } return k; };
    SUBCASE("the return axis emits no Master / Krovikan code; =0 restores it")
    {
        const GameState s = BkBoard(Six(), { "Cathartic Reunion", "Mountain", "Ivory Tower", kK }, { kM });
        auto coded = [&]
        {
            TurnSolver::ClearPerGameCaches();
            int n = 0;
            for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true)) { if (p.upkeep_gy_reanimate_choice > 0) { ++n; } }
            return n;
        };
        CHECK(Rp().AlwaysTakesSelfRecursionReturns(s));
        CHECK(coded() == 0);
        BkArm arm;
        arm.Set(heurarm::RECURSION_ALWAYS_RETURN, false);
        CHECK_FALSE(Rp().AlwaysTakesSelfRecursionReturns(s));
        CHECK(coded() > 0);
        TurnSolver::ClearPerGameCaches();
    }
    SUBCASE("Master: the decline bit is not read; at life 1 it stays (the USER's guard); =0 honours the bit")
    {
        GameState d = BkBoard(Six(), {}, { kM });
        d.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(1 << kRecursionPinMasterShift);
        PerformUpkeepSelfReturn(d, SnapshotUpkeepSelfReturn(d));
        CHECK(count(d.players[0].hand, kM) == 1);
        CHECK(d.players[0].life == 19);

        GameState low = BkBoard(Six(), {}, { kM });
        low.players[0].life = 1;
        PerformUpkeepSelfReturn(low, SnapshotUpkeepSelfReturn(low));
        CHECK(count(low.players[0].hand, kM) == 0);
        CHECK(low.players[0].life == 1);

        GameState two = BkBoard(Six(), {}, { kM });
        two.players[0].life = 2;   // paying leaves 1: returned
        PerformUpkeepSelfReturn(two, SnapshotUpkeepSelfReturn(two));
        CHECK(count(two.players[0].hand, kM) == 1);
        CHECK(two.players[0].life == 1);

        BkArm arm;
        arm.Set(heurarm::RECURSION_ALWAYS_RETURN, false);
        GameState off = BkBoard(Six(), {}, { kM });
        off.scripted_upkeep_gy_reanimate = static_cast<std::int16_t>(1 << kRecursionPinMasterShift);
        PerformUpkeepSelfReturn(off, SnapshotUpkeepSelfReturn(off));
        CHECK(count(off.players[0].hand, kM) == 0);
        CHECK(off.players[0].life == 20);
    }
    SUBCASE("Krovikan at OUR end step returns even when the cleanup discard follows; =0 keeps the default decline")
    {
        auto make = [&]
        {
            GameState s = BkBoard(Six(), {}, { kK, kS });
            for (int k = 0; k < 7; ++k) { s.players[0].hand.push_back(BkCard("Mountain")); }
            return s;
        };
        GameState on = make();
        PerformEndStepHorrorReturns(on, 0, SnapshotEndStepHorrorReturns(on, 0), /*our_end_step=*/true);
        CHECK(count(on.players[0].hand, kK) == 1);
        // No creature card directly above: not legal, so nothing returns.
        GameState top = BkBoard(Six(), {}, { kS, kK });
        CHECK(SnapshotEndStepHorrorReturns(top, 0).empty());

        BkArm arm;
        arm.Set(heurarm::RECURSION_ALWAYS_RETURN, false);
        GameState off = make();
        PerformEndStepHorrorReturns(off, 0, SnapshotEndStepHorrorReturns(off, 0), true);
        CHECK(count(off.players[0].hand, kK) == 0);
    }
    SUBCASE("Squee: always returned, with the lever on or off (it was already a dominance fold)")
    {
        for (const bool on : { true, false })
        {
            BkArm arm;
            arm.Set(heurarm::RECURSION_ALWAYS_RETURN, on);
            GameState s = BkBoard(Six(), {}, { kS });
            PerformUpkeepSelfReturn(s, SnapshotUpkeepSelfReturn(s));
            CHECK(count(s.players[0].hand, kS) == 1);
            CHECK(s.players[0].life == 20);
        }
    }
}

// Recursion I9: caches must not change units (USER 2026-10-30). A cacheable computation's own store test reads the
// decision budget QUIETLY: the counted Exhausted() bumped the bind counter the enclosing rollout m1 memo gates on, so
// with MTG_ENUM_MEMO on that memo dropped a solve it stored with the memo off (gi 6, count prune OFF: +102 units).
TEST_CASE("Recursion I9 cache bookkeeping: Scope::Done reads a spent budget without counting a bind")
{
    const std::vector<long long> r = CacheChargeDoneQuietForTest();
    REQUIRE(r.size() == 4);
    REQUIRE(r[0] == 1);    // MTG_CACHE_HIT_CHARGE on (the default)
    CHECK(r[1] == 0);      // no budget read counted
    CHECK(r[2] == 0);      // no bind counted
    CHECK(r[3] == 0);      // the entry itself is still refused (it charged a spent budget)
}
