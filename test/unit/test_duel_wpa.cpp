// DUEL REVIEW SET 1, WP-A (ai/DuelDefenderModel.h): the defender's visible answers in the active side's own-turn search.
//   * The rollout combat (TurnSolver SimulateCombat, through RolloutSimulateCombat) applies the DEFENDING side's public
//     Parallax Wave projection: one exile per fade counter, the defender's best response (the creature whose leaving
//     removes the most damage: a lord first), counters spent. A "kill" the Wave breaks is no kill.
//   * With the Wave + Opalescence loop live on the defender's side every attacker is exiled and no counter is spent.
//   * Inert outside a duel side's state (goldfish byte-identity) and with the control arm (MTG_DUEL_WAVE_MODEL=0).
//   * MTG_DUEL_HEX_TAX_ORDER: a plan that taps out into a public Vodalian Hexcatcher is ordered after its peers.
#include <doctest/doctest.h>

#include "ai/Blocking.h"
#include "ai/DuelDefenderModel.h"
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr int kProj = GameState::kDuelProjectionBase;

const CardDefinition& Wd(const std::string& name)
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

GameState WaFresh(bool duel)
{
    Decklist deck;
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(Wd("Forest").card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.players[1].life = 20;
    s.ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None);   // no blocks: the Wave alone answers
    s.duel_hex_search = duel;                                                // duel::PrepareDuelState's stamp
    return s;
}

void Ours(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = Wd(name).card;
    p.card.m_number = number;
    p.controller_index = p.owner_index = 0;
    s.battlefield.push_back(p);
}

// The other side's permanent as duel::Snapshot projects it: "<name> (opp)", no definition (a cross-side card such as
// Opalescence keeps its own name and definition).
void Theirs(GameState& s, const std::string& name, int number, int fade = 0, bool cross = false)
{
    Permanent p;
    Card c = Wd(name).card;
    if (!cross) { c.m_name = name + " (opp)"; c.RehashName(); }
    c.m_number = kProj + number;
    p.card = c;
    p.def_absent = !cross;
    p.controller_index = p.owner_index = 1;
    p.fade_counters = fade;
    s.battlefield.push_back(p);
}

bool Exiled(const GameState& s, int number)
{
    return std::any_of(s.exile.begin(), s.exile.end(), [&](const Card& c) { return c.m_number == number; });
}
int WaveCounters(const GameState& s)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == kProj + 50) { return p.fade_counters; } }
    return -1;
}

// Lord of Atlantis (2/2, other Merfolk +1/+1) and two Silvergill Adepts (2/1 -> 3/2): 8 damage.
void MerfolkAttack(GameState& s)
{
    Ours(s, "Lord of Atlantis", 11);
    Ours(s, "Silvergill Adept", 12);
    Ours(s, "Silvergill Adept", 13);
}

struct ArmScope
{
    explicit ArmScope(int slot, int v) { heurarm::t_arm[static_cast<std::size_t>(slot)] = static_cast<std::int8_t>(v); }
    ~ArmScope() { heurarm::Clear(); }
};
}   // namespace

TEST_CASE("Duel WP-A: the defender's public Parallax Wave exiles the attackers that matter most, one per counter")
{
    GameState s = WaFresh(true);
    MerfolkAttack(s);
    Theirs(s, "Parallax Wave", 50, /*fade=*/2);
    const dueldef::ExileAnswer a = dueldef::DefenderAttackerExile(s);
    CHECK(a.capacity == 2);
    CHECK(!a.loop);
    CHECK(dueldef::DefenderShowsAnswer(s));
    RolloutSimulateCombat(s);
    // The lord first (its leaving removes 4: itself 2 and +1 on each Adept), then an Adept (2 left each).
    CHECK(Exiled(s, 11));
    CHECK((Exiled(s, 12) != Exiled(s, 13)));
    CHECK(WaveCounters(s) == 0);
    CHECK(s.players[1].life == 18);   // one 2/1 Adept connects
}

TEST_CASE("Duel WP-A: a this-turn kill the Wave breaks is no kill; the control arm and a goldfish state keep the old combat")
{
    {
        GameState s = WaFresh(true);
        MerfolkAttack(s);
        Theirs(s, "Parallax Wave", 50, /*fade=*/1);
        s.players[1].life = 8;
        RolloutSimulateCombat(s);
        CHECK(Exiled(s, 11));
        CHECK(s.players[1].life == 4);
        CHECK(!s.players[1].HasLost());
    }
    {
        ArmScope off(heurarm::DUEL_WAVE_MODEL, 0);   // the A/B control arm: the projection has no abilities
        GameState s = WaFresh(true);
        MerfolkAttack(s);
        Theirs(s, "Parallax Wave", 50, /*fade=*/5);
        s.players[1].life = 8;
        RolloutSimulateCombat(s);
        CHECK(s.exile.empty());
        CHECK(WaveCounters(s) == 5);
        CHECK(s.players[1].life <= 0);
    }
    {
        GameState s = WaFresh(false);   // not a duel side's state: byte-identical goldfish combat
        MerfolkAttack(s);
        Theirs(s, "Parallax Wave", 50, /*fade=*/5);
        CHECK(!dueldef::DefenderShowsAnswer(s));
        RolloutSimulateCombat(s);
        CHECK(s.exile.empty());
        CHECK(s.players[1].life == 12);
    }
}

TEST_CASE("Duel WP-A: with the Wave + Opalescence loop live every attacker is exiled for good and no counter is spent")
{
    GameState s = WaFresh(true);
    MerfolkAttack(s);
    Theirs(s, "Parallax Wave", 50, /*fade=*/1);
    Theirs(s, "Opalescence", 60, 0, /*cross=*/true);
    const dueldef::ExileAnswer a = dueldef::DefenderAttackerExile(s);
    CHECK(a.loop);
    CHECK(a.capacity == dueldef::kUnbounded);
    RolloutSimulateCombat(s);
    CHECK(Exiled(s, 11));
    CHECK(Exiled(s, 12));
    CHECK(Exiled(s, 13));
    CHECK(WaveCounters(s) == 1);
    CHECK(s.players[1].life == 20);
}

TEST_CASE("Duel WP-A: two Sterling Groves make the loop impossible; one needs a counter for itself")
{
    GameState s = WaFresh(true);
    Theirs(s, "Parallax Wave", 50, /*fade=*/1);
    Theirs(s, "Opalescence", 60, 0, /*cross=*/true);
    Theirs(s, "Sterling Grove", 61);
    CHECK(!dueldef::DefenderAttackerExile(s).loop);   // 1 counter: Grove + self need 2
    s.battlefield[0].fade_counters = 2;
    CHECK(dueldef::DefenderAttackerExile(s).loop);
    Theirs(s, "Sterling Grove", 62);
    CHECK(!dueldef::DefenderAttackerExile(s).loop);
    CHECK(dueldef::DefenderAttackerExile(s).capacity == 2);
}

TEST_CASE("Duel WP-A: MTG_DUEL_HEX_TAX_ORDER -- a plan that taps out into a public Hexcatcher is ordered last")
{
    GameState s = WaFresh(true);
    for (int i = 0; i < 4; ++i) { Ours(s, "Forest", 20 + i); }
    Theirs(s, "Vodalian Hexcatcher", 70);
    std::vector<Action> cands(2);
    cands[0].kind = Action::Kind::CastFromHand;
    cands[0].card_name = "Opalescence";
    cands[0].cost.generic = 2;
    cands[0].cost.white = 2;
    cands[1].kind = Action::Kind::CastFromHand;
    cands[1].card_name = "Wild Growth";
    cands[1].cost.green = 1;
    CHECK(!dueldef::TapsOutIntoHexTax(s, cands, { 0 }));   // DEFAULT OFF
    ArmScope on(heurarm::DUEL_HEX_TAX_ORDER, 1);
    CHECK(dueldef::TapsOutIntoHexTax(s, cands, { 0 }));     // 4 of 4: no {1} for the tax
    CHECK(!dueldef::TapsOutIntoHexTax(s, cands, { 1 }));    // 1 of 4
    CHECK(dueldef::TapsOutIntoHexTax(s, cands, { 0, 1 }));
    Ours(s, "Forest", 24);
    CHECK(!dueldef::TapsOutIntoHexTax(s, cands, { 0 }));    // 4 of 5: the {1} is up
    s.battlefield.erase(s.battlefield.end() - 1);
    std::vector<Action> elf(1);
    elf[0].kind = Action::Kind::CastFromHand;
    elf[0].card_name = "Silvergill Adept";
    elf[0].cost.generic = 1;
    elf[0].cost.blue = 1;
    elf[0].cost.green = 2;   // a creature spell is never Hexcatcher's target, whatever it costs
    CHECK(!dueldef::TapsOutIntoHexTax(s, elf, { 0 }));
    GameState g = WaFresh(true);   // no Hexcatcher on the other side
    for (int i = 0; i < 4; ++i) { Ours(g, "Forest", 20 + i); }
    CHECK(!dueldef::TapsOutIntoHexTax(g, cands, { 0 }));
}

TEST_CASE("Duel WP-A: MTG_DUEL_WAVE_LOOP_HOLD -- an attacker the defender's live loop can target is held")
{
    GameState s = WaFresh(true);
    MerfolkAttack(s);
    Theirs(s, "Parallax Wave", 50, /*fade=*/1);
    const Permanent& lord = s.battlefield[0];
    CHECK(!dueldef::LoopHoldsAttacker(s, lord));   // DEFAULT OFF
    ArmScope on(heurarm::DUEL_WAVE_LOOP_HOLD, 1);
    CHECK(!dueldef::LoopHoldsAttacker(s, s.battlefield[0]));   // a Wave alone: no loop
    Theirs(s, "Opalescence", 60, 0, /*cross=*/true);
    CHECK(dueldef::LoopHoldsAttacker(s, s.battlefield[0]));
    s.battlefield[0].card.AddKeyword(Keyword::Hexproof);       // the Wave cannot target it: it attacks
    CHECK(!dueldef::LoopHoldsAttacker(s, s.battlefield[0]));
    GameState g = s;
    g.duel_hex_search = false;                                 // not a duel side's state
    CHECK(!dueldef::LoopHoldsAttacker(g, g.battlefield[1]));
}
