// THE PER-BOARD COMBAT-FACT MEMO (ai/BlockingMemo.h, ctrlblock::FactMemoScope; duel speed 2026-12-31). The memo must be
// an IDENTITY: every block-rule, enumeration, staging, hold-back and block-search result is the one the unmemoised code
// gives, on boards with lords (Lord of Atlantis, Master of the Pearl Trident, Merfolk Mistbinder, Elvish Archdruid), a
// Phantasmal Image copy of a lord, Opalescence-animated enchantments under Enchanted Evening (Parallax Wave), a
// Craterhoof-style until-end-of-turn pump and marked damage. Each case computes the same queries with the memo OFF
// (SetFactMemoForTest(0): every fact computed at every query, the pre-memo path) and ON, and compares. Then the
// invalidation rule: nothing survives a closed scope, and a board copy made inside a scope misses.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/BlockingMemo.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& FmDef(const std::string& name)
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
const GenericProvider& FmGen()
{
    static const GenericProvider p;
    return p;
}
Card FmCard(const std::string& name, int number)
{
    Card c = FmDef(name).card;
    c.m_number = number;
    return c;
}
int FmPut(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = FmCard(name, number);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
int FmFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// The scope helper restores the env default (-1) whatever the case does.
struct FmMode
{
    explicit FmMode(int m) { ctrlblock::SetFactMemoForTest(m); }
    ~FmMode() { ctrlblock::SetFactMemoForTest(-1); }
};

// Merfolk (player 0, active, attacking) against an Elf / Enchanted Evening board (player 1).
GameState FmBoard()
{
    GameState s;
    s.m_provider          = &FmGen();
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.phase               = Phase::Combat;
    s.players[0].life     = 20;
    s.players[1].life     = 9;
    s.ctrl_block          = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule);
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(FmCard("Island", 900 + k)); }
    for (int k = 0; k < 10; ++k) { s.players[1].library.push_back(FmCard("Forest", 1900 + k)); }
    // Player 0: three lords, two Adepts, a Kumena's Speaker; lands for the Speaker's condition.
    FmPut(s, "Island", 1, 0);
    FmPut(s, "Island", 2, 0);
    FmPut(s, "Lord of Atlantis", 10, 0);
    FmPut(s, "Master of the Pearl Trident", 11, 0);
    FmPut(s, "Merfolk Mistbinder", 12, 0);
    FmPut(s, "Merfolk Mistbinder", 13, 0);
    FmPut(s, "Silvergill Adept", 14, 0);
    FmPut(s, "Silvergill Adept", 15, 0);
    FmPut(s, "Kumena's Speaker", 16, 0);
    // Player 1: Elvish Archdruid and elves; Enchanted Evening + Opalescence animate its enchantments (Parallax Wave).
    FmPut(s, "Forest", 101, 1);
    FmPut(s, "Forest", 102, 1);
    FmPut(s, "Elvish Archdruid", 110, 1);
    FmPut(s, "Llanowar Elves", 111, 1);
    FmPut(s, "Llanowar Elves", 112, 1);
    FmPut(s, "Enchanted Evening", 120, 1);
    FmPut(s, "Opalescence", 121, 1);
    FmPut(s, "Parallax Wave", 122, 1);
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 122) { p.fade_counters = 3; } }
    RefreshTypeStatics(s);
    // A Phantasmal Image copying Lord of Atlantis (player 0's copy rules: EffectHandler, the pin names the original).
    {
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = FmCard("Phantasmal Image", 17);
        e.controller_index = 0;
        e.enchant_target = 10;
        REQUIRE(EffectHandler::Resolve(s, e, FmDef("Phantasmal Image")));
    }
    // Craterhoof-style until-end-of-turn pump on one Mistbinder (+3/+3 and trample), marked damage on an Adept and
    // an Elf, a +1/+1 counter on the other Mistbinder.
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_number == 12) { p.temp_power_bonus += 3; p.temp_tough_bonus += 3; p.temp_evasion |= CardParams::kEvTrample; }
        if (p.card.m_number == 13) { p.counters.Add(Counter::Type::PlusOnePlusOne, 1); }
        if (p.card.m_number == 14) { p.damage = 1; }
        if (p.card.m_number == 111) { p.damage = 1; }
    }
    return s;
}

std::vector<int> CreaturesOf(const GameState& s, int controller)
{
    std::vector<int> v;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index == controller && (p.card.IsCreature() || p.is_animated)) { v.push_back(i); }
    }
    return v;
}

// Every memoised query, as one flat vector of numbers (one run = one fingerprint).
std::vector<long long> Fingerprint(const GameState& s, int att)
{
    std::vector<long long> out;
    const int def = 1 - att;
    const std::vector<int> atk = CreaturesOf(s, att);
    const std::vector<int> blk = CreaturesOf(s, def);
    {
        const ctrlblock::FactMemoScope scope(s);
        for (const Permanent& p : s.battlefield)
        {
            for (int rep = 0; rep < 2; ++rep)   // the second read is a memo hit when on
            {
                out.push_back(ctrlblock::EvasionOf(s, p));
                out.push_back(ctrlblock::SurvivesCombatDeath(s, p) ? 1 : 0);
                out.push_back(ctrlblock::KillsByDamage(s, p) ? 1 : 0);
                out.push_back(ctrlblock::CantBlock(s, p) ? 1 : 0);
                out.push_back(ctrlblock::UnblockedDamage(s, p));
            }
        }
        for (int a : atk)
        {
            for (int b : blk)
            {
                const Permanent& ap = s.battlefield[static_cast<std::size_t>(a)];
                const Permanent& bp = s.battlefield[static_cast<std::size_t>(b)];
                out.push_back(ctrlblock::CanBlock(s, bp, ap) ? 1 : 0);
                const ctrlblock::Duel d = ctrlblock::OneOnOne(s, bp, ap);
                out.insert(out.end(), { d.a_dies ? 1 : 0, d.b_dies ? 1 : 0, d.to_player, d.stopped, d.b_dealt });
            }
        }
    }
    // The rule, the kills, the enumeration and IncomingDamage over every declaration (the staging's query), the
    // hold-back of the attacking team and the duel block search (its plan and leaf).
    const ctrlblock::Plan rule = ctrlblock::RulePlan(s, atk);
    for (const std::vector<int>& v : rule.by_atk) { out.push_back(-1); out.insert(out.end(), v.begin(), v.end()); }
    for (int n : ctrlblock::RuleKills(s, atk)) { out.push_back(n); }
    int total = 0;
    const std::vector<ctrlblock::Plan> all = ctrlblock::EnumerateDeclarations(s, atk, ctrlblock::kEnumerateStagePool, &total);
    out.push_back(total);
    out.push_back(static_cast<long long>(all.size()));
    {
        const ctrlblock::FactMemoScope scope(s);
        for (const ctrlblock::Plan& pl : all) { out.push_back(ctrlblock::IncomingDamage(s, atk, pl)); }
    }
    out.push_back(ctrlblock::MatchDeclaration(s, atk, all, rule));
    for (int n : ctrlblock::TeamHeldAmong(s, att, atk, {})) { out.push_back(1000 + n); }
    for (int a : atk) { out.push_back(ctrlblock::Threatened(s, s.battlefield[static_cast<std::size_t>(a)]) ? 1 : 0); }
    duel::LeafScore sc;
    const ctrlblock::Plan best = duel::SearchBlocks(s, atk, 0, static_cast<int>(atk.size()), /*unlimited=*/false,
                                                    nullptr, nullptr, nullptr, &sc);
    for (const std::vector<int>& v : best.by_atk) { out.push_back(-2); out.insert(out.end(), v.begin(), v.end()); }
    out.insert(out.end(), { sc.tier, sc.clock, sc.clock2, sc.board, sc.life, sc.safe });
    const duel::LeafScore leaf = duel::DefenderLeaf(s, nullptr);
    out.insert(out.end(), { leaf.tier, leaf.clock, leaf.clock2, leaf.board, leaf.life });
    return out;
}
}  // namespace

TEST_CASE("fact memo: the board is what the case claims (lords, the Image copy, Opalescence animation, the pump)")
{
    const GameState s = FmBoard();
    const int img = FmFind(s, 17);
    REQUIRE(img >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(img)].card.m_name.str().find("Lord of Atlantis") != std::string::npos);
    const int wave = FmFind(s, 122);
    REQUIRE(wave >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(wave)].card.IsCreature());   // Opalescence animates the Wave
    // The lords pump: an Adept is 2/2 printed, and here gets +1/+1 x2 (Lord of Atlantis and its copy), Master +1/+1, two
    // Mistbinders +1/+1 each.
    const int adept = FmFind(s, 15);
    REQUIRE(adept >= 0);
    CHECK(CombatPowerOf(s.battlefield[static_cast<std::size_t>(adept)], s) > 4);
    CHECK(CreaturesOf(s, 1).size() >= 5);
}

TEST_CASE("fact memo: every block query is identical with the memo off and on, both attack directions")
{
    for (int att = 0; att < 2; ++att)
    {
        GameState s = FmBoard();
        s.active_player_index = att;
        std::vector<long long> off, on;
        ctrlblock::FactMemoCounts c0, c1;
        {
            const FmMode m(0);
            c0 = ctrlblock::FactMemoCountsNow();
            off = Fingerprint(s, att);
            c1 = ctrlblock::FactMemoCountsNow();
            CHECK(c1.hits == c0.hits);       // off: no scope opens, nothing is read back
            CHECK(c1.scopes == c0.scopes);
        }
        {
            const FmMode m(1);
            c0 = ctrlblock::FactMemoCountsNow();
            on = Fingerprint(s, att);
            c1 = ctrlblock::FactMemoCountsNow();
            CHECK(c1.hits > c0.hits);        // on: the memo is exercised
            CHECK(c1.scopes > c0.scopes);
        }
        CHECK(off.size() == on.size());
        CHECK(off == on);
    }
}

TEST_CASE("fact memo: nothing survives a closed scope; the next scope sees the changed board (lord gone, counters, Wave exile)")
{
    const FmMode m(1);
    GameState s = FmBoard();
    const std::vector<int> atk = CreaturesOf(s, 0);
    auto rule_and_damage = [&](const GameState& g, const std::vector<int>& a)
    {
        std::vector<long long> v;
        const ctrlblock::Plan p = ctrlblock::RulePlan(g, a);
        for (const std::vector<int>& b : p.by_atk) { v.push_back(-1); v.insert(v.end(), b.begin(), b.end()); }
        v.push_back(ctrlblock::IncomingDamage(g, a, p));
        for (int i : a) { v.push_back(ctrlblock::UnblockedDamage(g, g.battlefield[static_cast<std::size_t>(i)])); }
        return v;
    };
    const std::vector<long long> before = rule_and_damage(s, atk);
    // Change the board in place between scopes: Lord of Atlantis leaves, the Image gets two +1/+1 counters, the Wave
    // exiles an Elf (it leaves the battlefield), the defender's life drops.
    s.battlefield.erase(s.battlefield.begin() + FmFind(s, 10));
    for (Permanent& p : s.battlefield) { if (p.card.m_number == 17) { p.counters.Add(Counter::Type::PlusOnePlusOne, 2); } }
    s.battlefield.erase(s.battlefield.begin() + FmFind(s, 112));
    s.players[1].life = 4;
    const std::vector<int> atk2 = CreaturesOf(s, 0);
    const std::vector<long long> after_on = rule_and_damage(s, atk2);
    std::vector<long long> after_off;
    {
        const FmMode off(0);
        after_off = rule_and_damage(s, atk2);
    }
    CHECK(after_on == after_off);
    CHECK(before != after_on);   // the change is visible (the lord's +1/+1 is gone from every Merfolk)
}

TEST_CASE("fact memo: a board copy made inside a scope misses (its own facts), the bound board hits")
{
    const FmMode m(1);
    const GameState s = FmBoard();
    const int a = FmFind(s, 12), b = FmFind(s, 110);
    REQUIRE(a >= 0);
    REQUIRE(b >= 0);
    const ctrlblock::FactMemoScope scope(s);
    const ctrlblock::Duel d0 = ctrlblock::OneOnOne(s, s.battlefield[static_cast<std::size_t>(b)],
                                                   s.battlefield[static_cast<std::size_t>(a)]);
    GameState g = s;   // same contents, another address
    for (Permanent& p : g.battlefield) { if (p.card.m_number == 12) { p.temp_power_bonus = 0; p.temp_tough_bonus = 0; p.temp_evasion = 0; } }
    const ctrlblock::Duel dg = ctrlblock::OneOnOne(g, g.battlefield[static_cast<std::size_t>(b)],
                                                   g.battlefield[static_cast<std::size_t>(a)]);
    ctrlblock::Duel dg_off;
    {
        const FmMode off(0);
        dg_off = ctrlblock::OneOnOne(g, g.battlefield[static_cast<std::size_t>(b)], g.battlefield[static_cast<std::size_t>(a)]);
    }
    CHECK(dg.to_player == dg_off.to_player);
    CHECK(dg.a_dies == dg_off.a_dies);
    CHECK(dg.b_dies == dg_off.b_dies);
    CHECK(dg.b_dealt == dg_off.b_dealt);
    // The pumped Mistbinder tramples over the Archdruid on the bound board; unpumped on the copy it does not.
    CHECK(d0.to_player != dg.to_player);
}
