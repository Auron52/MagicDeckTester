// Tezzeret, Betrayer of Flesh ({2}{U}{U}, loyalty 4; Indestructible Control, 2026-12-28).
//   * +1 draw_two_discard_two_unless_artifact: draw two, then discard ONE artifact card or TWO cards. The discard is
//     SEARCHED: one ActivateLoyalty variant per candidate rank (Action::chosen_x = rank + 1) into TezLootCandidates
//     of the post-draw hand (identity classes; artifact singles first, then unordered pairs).
//   * -2 animate_target_artifact_base_44: target artifact becomes an artifact creature, base 4/4 unless a Vehicle
//     (Permanent::tez_animated_44 through the P15 type-statics refresh); permanent; one variant per target class.
//   * -6 emblem_artifact_tapped_draw: Player::emblem_artifact_tap_draw; a draw per artifact tapped for mana in a
//     committed payment (TapForCostShared) or by attacking (ResolveCombatDamage).
//   * The static ("first artifact activated ability each turn costs {2} less") is DEFERRED (cards.json bracket note):
//     no test, by design.
// Both worlds resolve through the one ApplyLoyaltyAbility / TapForCostShared / ResolveCombatDamage, so every resolution
// test below covers the executor and the rollout alike.
#include <doctest/doctest.h>

#include "ai/Combat.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
const char* const kTez    = "Tezzeret, Betrayer of Flesh";
const char* const kRing   = "Sol Ring";
const char* const kThopt  = "Ornithopter of Paradise";
const char* const kFurn   = "Great Furnace";
const char* const kWrath  = "Wrath of God";

const CardDefinition& TzDef(const std::string& name)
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

Card TzCard(const std::string& name, int number)
{
    Card c = TzDef(name).card;
    c.m_number = number;
    return c;
}

int TzPut(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = TzCard(name, number);
    p.controller_index = p.owner_index = controller;
    if (TzDef(name).card.HasType(CardType::Planeswalker)) { p.loyalty = TzDef(name).params.loyalty_start; }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState TzBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.step                = Step::MainPhase;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(TzCard("Plains", 900 + k)); }
    for (int k = 0; k < 8; ++k) { s.players[1].library.push_back(TzCard("Plains", 100900 + k)); }
    return s;
}

Permanent* TzFind(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int TzIndex(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

bool InGraveyard(const GameState& s, int number)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}

std::vector<Action> TezActs(const GameState& s, int ability)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, true))
    {
        if (a.kind == Action::Kind::ActivateLoyalty && a.card_name.str() == kTez && a.loyalty_ability == ability)
        { out.push_back(a); }
    }
    return out;
}

// Hand index -> card number, for reading a candidate.
int HandNum(const GameState& s, int i) { return s.players[0].hand[static_cast<std::size_t>(i)].m_number; }
}   // namespace

TEST_CASE("Tezzeret data: loyalty 4, the three loyalty effects, the P15 layer stamp")
{
    const CardDefinition& d = TzDef(kTez);
    CHECK(d.card.HasType(CardType::Planeswalker));
    CHECK(d.params.loyalty_start == 4);
    REQUIRE(d.params.loyalty_abilities.size() == 3);
    CHECK(d.params.loyalty_abilities[0].delta == 1);
    CHECK(d.params.loyalty_abilities[0].effect == "draw_two_discard_two_unless_artifact");
    CHECK(d.params.loyalty_abilities[1].delta == -2);
    CHECK(d.params.loyalty_abilities[1].effect == "animate_target_artifact_base_44");
    CHECK(d.params.loyalty_abilities[2].delta == -6);
    CHECK(d.params.loyalty_abilities[2].effect == "emblem_artifact_tapped_draw");
    CHECK((CtlLayerBits(d.params) & GameState::kCtlLayerArtifact) != 0);
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    CHECK(TzFind(s, 70)->loyalty == 4);
}

TEST_CASE("Tezzeret +1 candidates: one artifact alone first, then every unordered pair; edge hands")
{
    GameState s = TzBoard();
    // Ring, Island, Plains, Plains: classes Ring / Island / Plains(x2).
    s.players[0].hand.push_back(TzCard(kRing, 11));
    s.players[0].hand.push_back(TzCard("Island", 12));
    s.players[0].hand.push_back(TzCard("Plains", 13));
    s.players[0].hand.push_back(TzCard("Plains", 14));
    const std::vector<std::vector<int>> c = TezLootCandidates(s, 0);
    REQUIRE(c.size() == 5);   // Ring alone + {R,I} {R,P} {I,P} {P,P}
    REQUIRE(c[0].size() == 1);
    CHECK(HandNum(s, c[0][0]) == 11);
    std::vector<std::pair<int, int>> pairs;
    for (std::size_t k = 1; k < c.size(); ++k)
    {
        REQUIRE(c[k].size() == 2);
        CHECK(c[k][0] != c[k][1]);
        int a = HandNum(s, c[k][0]), b = HandNum(s, c[k][1]);
        if (a == 14) { a = 13; }   // the two Plains are one class
        if (b == 14) { b = 13; }
        pairs.emplace_back(std::min(a, b), std::max(a, b));
    }
    std::sort(pairs.begin(), pairs.end());
    const std::vector<std::pair<int, int>> want = { { 11, 12 }, { 11, 13 }, { 12, 13 }, { 13, 13 } };
    CHECK(pairs == want);
    std::vector<const Card*> cards;
    for (const Card& h : s.players[0].hand) { cards.push_back(&h); }
    CHECK(TezLootCandidateCount(s, cards) == 5);

    // No artifact: the only class of answer is "discard two".
    GameState n = TzBoard();
    n.players[0].hand.push_back(TzCard("Island", 12));
    n.players[0].hand.push_back(TzCard("Plains", 13));
    const std::vector<std::vector<int>> cn = TezLootCandidates(n, 0);
    REQUIRE(cn.size() == 1);
    CHECK(cn[0].size() == 2);
    // One card: discard it. Empty hand: nothing.
    GameState o = TzBoard();
    o.players[0].hand.push_back(TzCard("Island", 12));
    const std::vector<std::vector<int>> co = TezLootCandidates(o, 0);
    REQUIRE(co.size() == 1);
    CHECK(co[0] == std::vector<int>{ 0 });
    GameState e = TzBoard();
    CHECK(TezLootCandidates(e, 0).empty());
    CHECK(TezLootCandidateCount(e, {}) == 0);
}

TEST_CASE("Tezzeret +1 resolves: draws two; rank 0 discards the artifact alone, rank 1 two cards; loyalty +1")
{
    for (int rank = 0; rank <= 1; ++rank)
    {
        CAPTURE(rank);
        GameState s = TzBoard();
        TzPut(s, kTez, 70);
        s.players[0].hand.push_back(TzCard(kRing, 11));
        s.players[0].hand.push_back(TzCard("Island", 12));
        const std::size_t lib = s.players[0].library.size();
        ApplyLoyaltyAbility(s, 0, 70, 0, 0, std::string(), false, rank);
        CHECK(s.players[0].library.size() == lib - 2);
        CHECK(TzFind(s, 70)->loyalty == 5);
        if (rank == 0)
        {
            CHECK(s.players[0].hand.size() == 3);
            CHECK(s.players[0].graveyard.size() == 1);
            CHECK(InGraveyard(s, 11));
        }
        else
        {
            CHECK(s.players[0].hand.size() == 2);
            CHECK(s.players[0].graveyard.size() == 2);
        }
    }
    // Empty hand before the draw: the two drawn Plains are both discarded (no artifact to offer).
    GameState e = TzBoard();
    TzPut(e, kTez, 70);
    ApplyLoyaltyAbility(e, 0, 70, 0, 0, std::string(), false, 0);
    CHECK(e.players[0].hand.empty());
    CHECK(e.players[0].graveyard.size() == 2);
    // One card left in the library: draw it, then discard it.
    GameState one = TzBoard();
    TzPut(one, kTez, 70);
    one.players[0].library = Library();
    one.players[0].library.push_back(TzCard("Plains", 900));
    ApplyLoyaltyAbility(one, 0, 70, 0, 0, std::string(), false, 0);
    CHECK(one.players[0].hand.empty());
    CHECK(one.players[0].graveyard.size() == 1);
}

TEST_CASE("Tezzeret +1 is searched: one variant per candidate of the projected post-draw hand")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    s.players[0].hand.push_back(TzCard(kRing, 11));
    s.players[0].hand.push_back(TzCard("Island", 12));
    // Post-draw: Ring, Island, Plains, Plains -> 5 candidates.
    const std::vector<Action> acts = TezActs(s, 0);
    REQUIRE(acts.size() == 5);
    std::vector<int> xs;
    for (const Action& a : acts) { xs.push_back(a.chosen_x); }
    std::sort(xs.begin(), xs.end());
    CHECK(xs == std::vector<int>{ 1, 2, 3, 4, 5 });
}

TEST_CASE("Tezzeret +1 human play: the mode is asked, then each card through the discard chooser")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    s.players[0].hand.push_back(TzCard(kRing, 11));
    s.players[0].hand.push_back(TzCard("Island", 12));
    int mode_calls = 0, card_calls = 0;
    TutorChooser mode = [&](const GameState&, int, const std::string&, const std::vector<std::string>& choices, int,
                            const std::vector<int>&) -> int
    {
        ++mode_calls;
        CHECK(choices == std::vector<std::string>{ "Discard an artifact card", "Discard two cards" });
        return 1;   // discard two
    };
    DiscardChooser pick = [&](const GameState& st, int, const std::vector<int>& legal, int) -> int
    {
        ++card_calls;
        for (int i : legal)
        { if (st.players[0].hand[static_cast<std::size_t>(i)].m_number == 12) { return i; } }   // the Island first
        return legal.front();
    };
    TutorChooser* st = g_play_tutor_chooser;
    DiscardChooser* sd = g_play_discard_chooser;
    g_play_tutor_chooser = &mode;
    g_play_discard_chooser = &pick;
    ApplyLoyaltyAbility(s, 0, 70, 0, 0, std::string(), false, 0);
    g_play_tutor_chooser = st;
    g_play_discard_chooser = sd;
    CHECK(mode_calls == 1);
    CHECK(card_calls == 2);
    CHECK(s.players[0].graveyard.size() == 2);
    CHECK(InGraveyard(s, 12));
    CHECK(s.players[0].hand.size() == 2);
}

TEST_CASE("Tezzeret -2: a Sol Ring becomes a permanent 4/4 artifact creature")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    TzPut(s, kRing, 71);
    ApplyLoyaltyAbility(s, 0, 70, 1, 71);
    Permanent* r = TzFind(s, 71);
    REQUIRE(r != nullptr);
    CHECK(r->card.IsCreature());
    CHECK(r->card.HasType(CardType::Artifact));
    CHECK(r->EffectivePower() == 4);
    CHECK(r->EffectiveToughness() == 4);
    CHECK(TzFind(s, 70)->loyalty == 2);
    // Not "until end of turn" / "until your next turn": both turn-start expiries leave it.
    ExpireMvAnimations(s, 1);
    ExpireMvAnimations(s, 0);
    RefreshTypeStatics(s);
    CHECK(TzFind(s, 71)->card.IsCreature());
    CHECK(TzFind(s, 71)->EffectivePower() == 4);
}

TEST_CASE("Tezzeret -2: an artifact land stays a land, is a 4/4, and is summoning-sick when it entered this turn")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    const int fi = TzPut(s, kFurn, 72);
    s.battlefield[static_cast<std::size_t>(fi)].entered_this_turn = true;
    CHECK_FALSE(LandTapSick(s, s.battlefield[static_cast<std::size_t>(fi)]));
    ApplyLoyaltyAbility(s, 0, 70, 1, 72);
    Permanent* f = TzFind(s, 72);
    REQUIRE(f != nullptr);
    CHECK(f->card.IsLand());
    CHECK(f->card.IsCreature());
    CHECK(f->card.HasType(CardType::Artifact));
    CHECK(f->EffectivePower() == 4);
    CHECK(f->EffectiveToughness() == 4);
    CHECK(LandTapSick(s, *f));
    f->entered_this_turn = false;
    CHECK_FALSE(LandTapSick(s, *f));
}

TEST_CASE("Tezzeret -2: an existing artifact creature gets base 4/4 and keeps its abilities")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    TzPut(s, kThopt, 73);
    CHECK(TzFind(s, 73)->EffectivePower() == 0);
    ApplyLoyaltyAbility(s, 0, 70, 1, 73);
    Permanent* t = TzFind(s, 73);
    REQUIRE(t != nullptr);
    CHECK(t->card.IsCreature());
    CHECK(t->EffectivePower() == 4);
    CHECK(t->EffectiveToughness() == 4);
    CHECK(t->HasKeyword(Keyword::Flying));
}

TEST_CASE("Tezzeret -2: a Vehicle becomes an artifact creature with its printed power and toughness")
{
    // No Vehicle is in cards.json: a Sol Ring re-typed as a 3/2 Vehicle stands in.
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    const int vi = TzPut(s, kRing, 74);
    Card& vc = s.battlefield[static_cast<std::size_t>(vi)].card;
    vc.m_subtypes.push_back("Vehicle");
    vc.m_power     = 3;
    vc.m_toughness = 2;
    ApplyLoyaltyAbility(s, 0, 70, 1, 74);
    Permanent* v = TzFind(s, 74);
    REQUIRE(v != nullptr);
    CHECK(v->card.IsCreature());
    CHECK(v->EffectivePower() == 3);
    CHECK(v->EffectiveToughness() == 2);
}

TEST_CASE("Tezzeret -2: an indestructible 4/4 survives Wrath of God; a plain animated artifact does not")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    const int ri = TzPut(s, kRing, 75);
    s.battlefield[static_cast<std::size_t>(ri)].card.AddKeyword(Keyword::Indestructible);
    TzPut(s, kRing, 76);
    ApplyLoyaltyAbility(s, 0, 70, 1, 75);
    TzFind(s, 70)->loyalty_activated_this_turn = false;
    TzFind(s, 70)->loyalty = 4;
    ApplyLoyaltyAbility(s, 0, 70, 1, 76);
    REQUIRE(TzFind(s, 75)->card.IsCreature());
    REQUIRE(TzFind(s, 76)->card.IsCreature());
    ResolveDestroyAll(s, 0, TzDef(kWrath), std::string());
    REQUIRE(TzFind(s, 75) != nullptr);
    CHECK(TzFind(s, 75)->card.IsCreature());
    CHECK(TzFind(s, 75)->EffectivePower() == 4);
    CHECK(TzFind(s, 76) == nullptr);
    CHECK(InGraveyard(s, 76));
}

TEST_CASE("Tezzeret -2 is searched per target class, has no zero-target variant, and needs a target")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    TzPut(s, kRing, 71);    // two plain identical Sol Rings: one class
    TzPut(s, kRing, 72);
    TzPut(s, kThopt, 73);   // an artifact creature: its own class
    TzPut(s, "Island", 74); // not an artifact
    const std::vector<Action> acts = TezActs(s, 1);
    REQUIRE(acts.size() == 2);
    int rings = 0, thopt = 0;
    for (const Action& a : acts)
    {
        CHECK(a.enchant_target != 0);
        if (a.enchant_target == 71 || a.enchant_target == 72) { ++rings; }
        if (a.enchant_target == 73) { ++thopt; }
    }
    CHECK(rings == 1);
    CHECK(thopt == 1);

    GameState n = TzBoard();
    TzPut(n, kTez, 70);
    TzPut(n, "Island", 74);
    CHECK(TezActs(n, 1).empty());
    ApplyLoyaltyAbility(n, 0, 70, 1, 0);
    CHECK(TzFind(n, 70)->loyalty == 4);   // no legal target: not activated, nothing paid
}

TEST_CASE("Tezzeret -6: the emblem; an artifact tapped for mana draws a card, a basic land does not")
{
    GameState s = TzBoard();
    const int wi = TzPut(s, kTez, 70);
    s.battlefield[static_cast<std::size_t>(wi)].loyalty = 6;
    ApplyLoyaltyAbility(s, 0, 70, 2, 0);
    CHECK(int(s.players[0].emblem_artifact_tap_draw) == 1);   // a bit-field since int11

    GameState a = TzBoard();
    a.players[0].emblem_artifact_tap_draw = 1;
    TzPut(a, kRing, 71);
    ManaCost two;
    two.generic = 2;
    REQUIRE(TapForCostShared(a, two, false, nullptr, true));
    CHECK(TzFind(a, 71)->tapped);
    CHECK(a.players[0].hand.size() == 1);

    GameState b = TzBoard();
    b.players[0].emblem_artifact_tap_draw = 1;
    TzPut(b, "Plains", 77);
    ManaCost w;
    w.white = 1;
    REQUIRE(TapForCostShared(b, w, false, nullptr, true));
    CHECK(TzFind(b, 77)->tapped);
    CHECK(b.players[0].hand.empty());

    // No emblem: the Sol Ring's tap draws nothing.
    GameState c = TzBoard();
    TzPut(c, kRing, 71);
    REQUIRE(TapForCostShared(c, two, false, nullptr, true));
    CHECK(c.players[0].hand.empty());
}

TEST_CASE("Tezzeret -6: an animated artifact that attacks draws a card")
{
    GameState s = TzBoard();
    TzPut(s, kTez, 70);
    TzPut(s, kRing, 71);
    ApplyLoyaltyAbility(s, 0, 70, 1, 71);
    s.players[0].emblem_artifact_tap_draw = 1;
    s.phase = Phase::Combat;
    const int life = s.players[1].life;
    ResolveCombatDamage(s, { TzIndex(s, 71) }, /*exalted_bonus=*/0, /*collect_descs=*/false);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.players[1].life == life - 4);
}
