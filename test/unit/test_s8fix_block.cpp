// S8FIX-BLOCK (set8 duel review, logs/duel/set8-review/Merfolk-Stompy.md; record logs/duel/s8fix-block.md):
//   1. the finite-budget block search's survival stage (duel::StageBlockCandidates / SearchBlocks), S8__Merfolk__Stompy__01
//      seq 54: four untapped 4/4s at 8 life against Ghalta 12/12 trample, a 5/5 and two 2/2s;
//   2. the leaf's exposure key (LeafScore::safe, MTG_DUEL_LEAF_EXPOSURE, DEFAULT OFF), S8__Stompy__Merfolk__00 seq 31;
//   3. Cosi's Trickster gets its counter when the other side shuffles in ITS OWN state (the projection's name).
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <string>
#include <vector>

namespace
{
void LoadS8b()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState FreshS8b()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 4;
    duel::PrepareDuelState(s);
    return s;
}

// A vanilla creature (no card definition) of player 0 of its own state.
Permanent& BodyS8b(GameState& s, const std::string& name, int number, int power, int toughness,
                   std::initializer_list<Keyword> kws = {})
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    for (Keyword k : kws) { p.card.AddKeyword(k); }
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int FindS8b(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int Blockers(const ctrlblock::Plan& p)
{
    int n = 0;
    for (const std::vector<int>& v : p.by_atk) { n += static_cast<int>(v.size()); }
    return n;
}

// Stompy's attack in S8__Merfolk__Stompy__01 round 4 (A's state = the attacker's): Ghalta 12/12 trample, Craterhoof 5/5
// (its trample ended at Stompy's T3 cleanup), Priest 2/2, Llanowar 2/2 into Merfolk at 8 with Mistbinder 4/4 x3 and
// Cosi's Trickster 4/4, all untapped.
struct Seq54
{
    GameState a = FreshS8b();
    std::vector<int> atk;
    Seq54()
    {
        GameState m = FreshS8b();
        BodyS8b(a, "Ghalta", 1, 12, 12, { Keyword::Trample });
        BodyS8b(a, "Hoof", 2, 5, 5);
        BodyS8b(a, "Priest", 3, 2, 2);
        BodyS8b(a, "Llanowar", 4, 2, 2);
        for (int k = 0; k < 3; ++k) { BodyS8b(m, "Mistbinder", 10 + k, 4, 4); }
        BodyS8b(m, "Trickster", 13, 4, 4);
        m.players[0].life = 8;
        duel::Project(a, duel::Snapshot(m));
        for (int n = 1; n <= 4; ++n) { atk.push_back(FindS8b(a, n)); }
    }
};
}  // namespace

TEST_CASE("S8 block 1: every surviving declaration lies past the old first-64 cut; the survival stage admits them")
{
    LoadS8b();
    Seq54 c;
    int total = 0;
    const std::vector<ctrlblock::Plan> all =
        ctrlblock::EnumerateDeclarations(c.a, c.atk, ctrlblock::kEnumerateCountLimit, &total);
    REQUIRE(total == 175);   // 3 interchangeable Mistbinders over 5 options x the Trickster over 5: C(7,4) * 5
    REQUIRE(static_cast<int>(all.size()) == 175);
    int survivors = 0, first_survivor = -1;
    for (int i = 0; i < 175; ++i)
    {
        if (ctrlblock::IncomingDamage(c.a, c.atk, all[static_cast<std::size_t>(i)]) < 8)
        {
            ++survivors;
            if (first_survivor < 0) { first_survivor = i; }
            CHECK(Blockers(all[static_cast<std::size_t>(i)]) == 4);   // only the whole team stops 14 of the 21
        }
    }
    REQUIRE(survivors > 0);
    CHECK(first_survivor >= ctrlblock::kEnumerateCap);   // THE DEFECT: the old cut kept none of them
    CHECK(first_survivor >= 95);                         // 1 + 8 + 26 + 60 declarations use 3 blockers or fewer

    // The stage: no block first, then every survivor, then the rest -- kEnumerateCap kept, in enumeration order.
    std::vector<ctrlblock::Plan> staged = all;
    int rule_at = -1;
    duel::StageBlockCandidates(c.a, c.atk, staged, rule_at);
    CHECK(static_cast<int>(staged.size()) == ctrlblock::kEnumerateCap);
    CHECK(rule_at == -1);
    CHECK(Blockers(staged[0]) == 0);
    int kept_survivors = 0;
    for (const ctrlblock::Plan& p : staged) { if (ctrlblock::IncomingDamage(c.a, c.atk, p) < 8) { ++kept_survivors; } }
    CHECK(kept_survivors == std::min(survivors, ctrlblock::kEnumerateCap - 1));
    // Enumeration order is kept (the search's ties still go to the earlier declaration): blocker counts never fall.
    for (std::size_t i = 1; i < staged.size(); ++i) { CHECK(Blockers(staged[i - 1]) <= Blockers(staged[i])); }

    // The rule's declaration rides on top of the kEnumerateCap slots, wherever it was.
    std::vector<ctrlblock::Plan> staged2 = all;
    int rule2 = 174;
    duel::StageBlockCandidates(c.a, c.atk, staged2, rule2);
    REQUIRE(rule2 >= 0);
    CHECK(static_cast<int>(staged2.size()) >= ctrlblock::kEnumerateCap);
    CHECK(ctrlblock::MatchDeclaration(c.a, c.atk, { staged2[static_cast<std::size_t>(rule2)] }, all[174]) == 0);

    // A pool within the cap is left alone.
    std::vector<ctrlblock::Plan> small(all.begin(), all.begin() + 10);
    int rule3 = 3;
    duel::StageBlockCandidates(c.a, c.atk, small, rule3);
    CHECK(small.size() == 10);
    CHECK(rule3 == 3);
}

TEST_CASE("S8 block 1: at a FINITE budget the searched declaration now survives (it was no block into 21)")
{
    LoadS8b();
    Seq54 c;
    std::string info;
    const ctrlblock::Plan p = duel::SearchBlocks(c.a, c.atk, 0, -1, /*unlimited=*/false, &info);
    CHECK(ctrlblock::IncomingDamage(c.a, c.atk, p) < 8);
    CHECK(Blockers(p) == 4);
    CHECK(info.find("tier=0") == std::string::npos);
    // Unlimited: everything is scored, as before -- the same survival.
    const ctrlblock::Plan u = duel::SearchBlocks(c.a, c.atk, 0, -1, /*unlimited=*/true);
    CHECK(ctrlblock::IncomingDamage(c.a, c.atk, u) < 8);
}

TEST_CASE("S8 block 2: the exposure key ranks after the clocks and before the board")
{
    duel::LeafScore keep_board, keep_life;
    keep_board.tier = keep_life.tier = 1;
    keep_board.clock = keep_life.clock = 2;
    keep_board.clock2 = keep_life.clock2 = -1000;
    keep_board.board = -11;
    keep_life.board = -15;
    CHECK(keep_life < keep_board);   // both 0 (the lever off): the board decides, as before
    keep_life.safe = 1;
    CHECK(keep_board < keep_life);   // surviving an unblocked swing beats the material
    keep_board.clock = 3;            // ...but never a slower death
    CHECK(keep_life < keep_board);
}

TEST_CASE("S8 block 2: S8__Stompy__Merfolk__00 seq 31 -- block and no block tie on the race; exposure tells them apart")
{
    LoadS8b();
    const GenericProvider generic;
    // Merfolk (the attacker, player 0 of its state): Kumena's Speaker 4/3 and Master 3/3 attacked, Master #2 3/3 stays.
    // Stompy at 17: Elvish Archdruid 2/2 untapped, Llanowar 2/2 tapped. After the combat:
    //   no block -> Stompy at 10, both elves alive;   Archdruid blocks Master -> Stompy at 13, the Archdruid dead.
    auto after = [](int life, bool archdruid)
    {
        GameState a = FreshS8b(), st = FreshS8b();
        BodyS8b(a, "Speaker", 1, 4, 3).tapped = true;
        BodyS8b(a, "Master", 2, 3, 3).tapped = true;
        BodyS8b(a, "Master2", 3, 3, 3);
        if (archdruid) { BodyS8b(st, "Archdruid", 10, 2, 2); }
        BodyS8b(st, "Llanowar", 11, 2, 2).tapped = true;
        st.players[0].life = life;
        duel::Project(a, duel::Snapshot(st));
        return a;
    };
    const duel::LeafScore no_block = duel::DefenderLeaf(after(10, true), &generic);
    const duel::LeafScore block = duel::DefenderLeaf(after(13, false), &generic);
    // THE TIE (the mechanism): both lose the race on the same clock, so the old order fell to the board.
    CHECK(no_block.tier == 1);
    CHECK(block.tier == 1);
    CHECK(no_block.clock == block.clock);
    CHECK(no_block.clock2 == block.clock2);
    CHECK(block.board < no_block.board);
    if (duel::LeafExposureOn())
    {
        CHECK(no_block.safe == 0);   // 4 + 3 + 3 unblocked = 10 >= 10
        CHECK(block.safe == 1);      // 10 < 13
        CHECK(no_block < block);
    }
    else
    {
        CHECK(no_block.safe == 0);
        CHECK(block.safe == 0);
        CHECK(block < no_block);
    }
    // Without the defender's provider (fetch timing, pitch, gifts, Devil) the key is never set.
    CHECK(duel::DefenderLeaf(after(13, false)).safe == 0);
}

TEST_CASE("S8 block 3: the other side's own-turn search shuffle reaches our Cosi's Trickster through its projection")
{
    LoadS8b();
    const CardDefinition* td = CardDatabase::Instance().Lookup("Cosi's Trickster");
    REQUIRE(td != nullptr);
    GameState merfolk = FreshS8b(), stompy = FreshS8b();
    Permanent t;
    t.card = td->card;
    t.card.m_number = 30;
    t.controller_index = 0;
    t.owner_index = 0;
    t.entered_this_turn = false;
    merfolk.battlefield.push_back(t);
    for (int k = 0; k < 6; ++k)
    {
        Card f = CardDatabase::Instance().Lookup("Forest")->card;
        f.m_number = 900 + k;
        stompy.players[0].library.push_back(f);
    }
    const duel::Given g = duel::Project(stompy, duel::Snapshot(merfolk));
    const int pi = FindS8b(stompy, duel::kProjBase + 30);
    REQUIRE(pi >= 0);
    CHECK(stompy.battlefield[static_cast<std::size_t>(pi)].card.m_name.str() == "Cosi's Trickster (opp)");
    CHECK(stompy.battlefield[static_cast<std::size_t>(pi)].def_absent);
    // Its controller's own shuffle (player 1 here) does nothing.
    ShuffleAfterSearch(stompy, 1);
    CHECK(PlusCountersOn(stompy.battlefield[static_cast<std::size_t>(pi)]) == 0);
    // Stompy's Natural Order / Worldly Tutor / fetch shuffle in its own state: the projection gets the counter...
    ShuffleAfterSearch(stompy, 0);
    CHECK(PlusCountersOn(stompy.battlefield[static_cast<std::size_t>(pi)]) == 1);
    // ...which crosses as COUNTERS and lands on the real Trickster.
    const std::vector<duel::Msg> m = duel::Diff(stompy, g, duel::Channel::Full);
    int counters = 0;
    for (const duel::Msg& x : m)
    {
        if (x.kind != duel::MsgKind::Counters) { continue; }
        ++counters;
        CHECK(x.number == 30);
        CHECK(x.amount == 1);
    }
    REQUIRE(counters == 1);
    CHECK(duel::Apply(merfolk, m));
    const int ti = FindS8b(merfolk, 30);
    REQUIRE(ti >= 0);
    CHECK(PlusCountersOn(merfolk.battlefield[static_cast<std::size_t>(ti)]) == 1);
}
