// S8FIX-WAVE (set8 duel review, logs/duel/set8-review/EE-Stompy.md finding 1; record logs/duel/s8fix-wave.md):
// the finite-budget Parallax Wave search's survival stage (duel::StageWaveSubsets / SearchWaveBlocks),
// S8__Stompy__EE__00 seq 97-100: EE at 10 with a fresh 5-counter Wave against Ghalta -> Craterhoof (+8) and six attackers.
// The old cut scored the first 16 subsets (fewest exiles first: 1 + 6 + 9, two exiles at most), all lethal, so EE
// exiled nothing and took 63. Exiling Elvish Archdruid, Craterhoof and three elves leaves one 9-power elf: EE lives at 1.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "cards/CardDatabase.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadS8w()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState FreshS8w()
{
    GameState s;
    s.players[0].life = 17;
    s.players[1].life = 20;
    s.turn_number = 13;
    duel::PrepareDuelState(s);
    return s;
}

int FindS8w(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A REAL card (its definition: the Archdruid's lord bonus) of player 0 of its own state, with Craterhoof's until-end-of-
// turn pump already on it.
void PutS8w(GameState& s, const std::string& name, int number, int pump, bool trample)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    p.temp_power_bonus = pump;
    p.temp_tough_bonus = pump;
    if (trample) { p.temp_evasion = static_cast<std::uint8_t>(p.temp_evasion | CardParams::kEvTrample); }
    s.battlefield.push_back(p);
}

// A vanilla creature (no definition) of player 0 of its own state: the defender's blocker, projected.
void BodyS8w(GameState& s, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
}

constexpr int kLlanowar = 3, kFyndA = 28, kFyndB = 29, kArchdruid = 7, kMystic = 11, kHoof = 50;

// Stompy's attack in S8__Stompy__EE__00 round 7, in Stompy's (the attacker's) state: Llanowar, Fyndhorn x2, Elvish
// Archdruid, Elvish Mystic and Craterhoof (X = 8: +8/+8 and trample to the team), attack order as the trace; EE at 10.
// `trample` false and `ee_blocker` > 0 give the hypothetical board of the blocker test.
struct Seq97
{
    GameState a = FreshS8w();
    std::vector<int> atk;
    explicit Seq97(bool trample = true, int ee_blocker = 0)
    {
        GameState ee = FreshS8w();
        PutS8w(a, "Llanowar Elves", kLlanowar, 8, trample);
        PutS8w(a, "Fyndhorn Elves", kFyndA, 8, trample);
        PutS8w(a, "Fyndhorn Elves", kFyndB, 8, trample);
        PutS8w(a, "Elvish Archdruid", kArchdruid, 8, trample);
        PutS8w(a, "Elvish Mystic", kMystic, 8, trample);
        PutS8w(a, "Craterhoof Behemoth", kHoof, 8, trample);
        if (ee_blocker > 0) { BodyS8w(ee, "Wall", ee_blocker, 1, 1); }
        ee.players[0].life = 10;
        duel::Project(a, duel::Snapshot(ee));
        for (int n : { kLlanowar, kFyndA, kFyndB, kArchdruid, kMystic, kHoof }) { atk.push_back(FindS8w(a, n)); }
    }
    // The pool SearchWaveBlocks enumerates here: the targets biggest first (Craterhoof 13, then the five 10s in attack
    // order), subsets by size, each size in lexicographic order.
    std::vector<std::vector<int>> Pool(int kmax) const
    {
        const std::vector<int> tg{ kHoof, kLlanowar, kFyndA, kFyndB, kArchdruid, kMystic };
        const int n = static_cast<int>(tg.size());
        std::vector<std::vector<int>> out;
        for (int k = 0; k <= kmax; ++k)
        {
            std::vector<int> c(static_cast<std::size_t>(k));
            for (int j = 0; j < k; ++j) { c[static_cast<std::size_t>(j)] = j; }
            for (;;)
            {
                std::vector<int> w;
                for (int j : c) { w.push_back(tg[static_cast<std::size_t>(j)]); }
                out.push_back(std::move(w));
                int j = k - 1;
                while (j >= 0 && c[static_cast<std::size_t>(j)] == n - k + j) { --j; }
                if (j < 0) { break; }
                ++c[static_cast<std::size_t>(j)];
                for (int q = j + 1; q < k; ++q) { c[static_cast<std::size_t>(q)] = c[static_cast<std::size_t>(q - 1)] + 1; }
            }
        }
        return out;
    }
    // The estimate after removing W (as StageWaveSubsets does).
    int DamageAfter(const std::vector<int>& w) const
    {
        GameState e = a;
        for (int num : w) { const int b = FindS8w(e, num); if (b >= 0) { e.battlefield.erase(e.battlefield.begin() + b); } }
        std::vector<int> nums{ kLlanowar, kFyndA, kFyndB, kArchdruid, kMystic, kHoof };
        std::vector<int> atk2;
        int decl2 = 0;
        duel::RebuildAttackers(e, nums, static_cast<int>(nums.size()), atk2, decl2);
        return duel::WaveSurvivalDamage(e, atk2, 0);
    }
};

bool Has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace

TEST_CASE("S8 wave: every surviving exile set lies past the old first-16 cut; the survival stage admits them")
{
    LoadS8w();
    Seq97 c;
    REQUIRE(c.a.players[1].life == 10);
    // Preconditions of the board: the Archdruid pumps the other elves; taking it away drops them to 9.
    REQUIRE(CombatPowerOf(c.a.battlefield[static_cast<std::size_t>(FindS8w(c.a, kLlanowar))], c.a) == 10);
    REQUIRE(CombatPowerOf(c.a.battlefield[static_cast<std::size_t>(FindS8w(c.a, kArchdruid))], c.a) == 10);
    REQUIRE(CombatPowerOf(c.a.battlefield[static_cast<std::size_t>(FindS8w(c.a, kHoof))], c.a) == 13);
    CHECK(c.DamageAfter({}) == 63);

    const std::vector<std::vector<int>> pool = c.Pool(5);
    REQUIRE(pool.size() == 63);   // 1 + 6 + 15 + 20 + 15 + 6
    int survivors = 0, first = -1;
    for (int i = 0; i < static_cast<int>(pool.size()); ++i)
    {
        const std::vector<int>& w = pool[static_cast<std::size_t>(i)];
        if (c.DamageAfter(w) < 10)
        {
            ++survivors;
            if (first < 0) { first = i; }
            CHECK(w.size() == 5);           // only Archdruid + Craterhoof + three elves leaves a single 9-power elf
            CHECK(Has(w, kArchdruid));
            CHECK(Has(w, kHoof));
            CHECK(c.DamageAfter(w) == 9);
        }
    }
    CHECK(survivors == 4);
    CHECK(first >= duel::kWaveSubsetCap);   // THE DEFECT: the old cut (two exiles at most here) kept none of them

    std::vector<std::vector<int>> staged = pool;
    duel::StageWaveSubsets(c.a, c.atk, static_cast<int>(c.atk.size()), 0, staged);
    REQUIRE(static_cast<int>(staged.size()) == duel::kWaveSubsetCap);
    CHECK(staged[0].empty());   // no exile is always first
    int kept = 0;
    for (const std::vector<int>& w : staged) { if (c.DamageAfter(w) < 10) { ++kept; } }
    CHECK(kept == 4);
    // Enumeration order is kept (ties still go to the earlier subset, fewer exiles): sizes never fall.
    for (std::size_t i = 1; i < staged.size(); ++i) { CHECK(staged[i - 1].size() <= staged[i].size()); }

    // A pool of at most kWaveSubsetCap is left exactly as it was.
    std::vector<std::vector<int>> small = c.Pool(1);   // 7 subsets
    const std::vector<std::vector<int>> small0 = small;
    duel::StageWaveSubsets(c.a, c.atk, static_cast<int>(c.atk.size()), 0, small);
    CHECK(small == small0);
}

TEST_CASE("S8 wave: SearchWaveBlocks finds the five-exile defence at a finite budget, and at unlimited")
{
    LoadS8w();
    Seq97 c;
    const duel::WaveChoice w = duel::SearchWaveBlocks(c.a, c.atk, 0, static_cast<int>(c.atk.size()), /*wave_left=*/5,
                                                      /*unlimited=*/false, nullptr, /*real_exile=*/false);
    CHECK(w.subsets == duel::kWaveSubsetCap);   // the price is unchanged: 16 scored
    CHECK(w.score.tier >= 1);                   // alive (set8: 0, no exile into 63)
    CHECK(w.exile.size() == 5);
    CHECK(Has(w.exile, kArchdruid));
    CHECK(Has(w.exile, kHoof));
    const duel::WaveChoice u = duel::SearchWaveBlocks(c.a, c.atk, 0, static_cast<int>(c.atk.size()), 5,
                                                      /*unlimited=*/true, nullptr, false);
    // Every subset at an unlimited budget (no 16 cap there): 63, or 47 under MTG_DUEL_WAVE_TWIN_FOLD (default on), which
    // scores one subset per multiset -- the two Fyndhorn Elves are interchangeable: 3 * 2^4 = 48 multisets, less the full
    // six-exile set (5 counters).
    CHECK(u.subsets == (EnvOn("MTG_DUEL_WAVE_TWIN_FOLD", true) ? 47 : 63));
    CHECK(u.score.tier >= 1);
    CHECK(u.exile == w.exile);                  // same order, so the same (earliest) best subset
    // Too few counters for any defence: nothing survives, the stage is the enumeration order and no exile ties first.
    const duel::WaveChoice f = duel::SearchWaveBlocks(c.a, c.atk, 0, static_cast<int>(c.atk.size()), 4, false, nullptr, false);
    CHECK(f.score.tier == 0);
}

TEST_CASE("S8 wave: the survival estimate counts the defender's blockers (exile first, then block with what is left)")
{
    LoadS8w();
    // A hypothetical board without Craterhoof's trample and with one EE 1/1 at home: exiling Archdruid, Craterhoof and
    // two elves leaves two 9-power elves (18); the 1/1 chumps one, 9 comes through, EE lives at 1.
    Seq97 c(/*trample=*/false, /*ee_blocker=*/90);
    const std::vector<int> four{ kHoof, kLlanowar, kFyndA, kArchdruid };
    CHECK(c.DamageAfter(four) == 9);
    // Without the blocker the same four exiles are lethal.
    Seq97 nb(/*trample=*/false, 0);
    CHECK(nb.DamageAfter(four) == 18);
    // The search finds a surviving pair (exile + block) at a finite budget.
    const duel::WaveChoice w = duel::SearchWaveBlocks(c.a, c.atk, 0, static_cast<int>(c.atk.size()), 5, false, nullptr, false);
    CHECK(w.score.tier >= 1);
    CHECK(w.exile.size() >= 4);   // three exiles leave three attackers: one chumped, 18+ through
}
