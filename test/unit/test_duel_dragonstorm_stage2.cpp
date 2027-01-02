// Dragonstorm stage 1 -> 2 (docs/design/duel-stage2-dragonstorm.md):
//   S1  storm counts every caster's spells (CR 702.40a): GameState::duel_exch_casts_this_turn, StormCount, the exchange's
//       NoteExchangeCast, the count fixed at the cast (StackEntry::storm_count) and carried on the wire.
//   S2  a countered storm spell's copies still resolve (ResolveStormCopiesOfCountered).
//   DS-P1 / DS-P2  DragonstormDuel's declarations (combo pieces, threat tiers).
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/duel/DragonstormDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelExchange.h"
#include "duel/DuelWire.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& DsDef(const std::string& name)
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

Card DsCard(const std::string& name, int number)
{
    Card c = DsDef(name).card;
    c.m_number = number;
    return c;
}

// A permanent of `controller`; `proj` = as a projection in the other side's state ("<name> (opp)").
int DsPut(GameState& s, const std::string& name, int number, int controller, bool proj = false)
{
    Permanent p;
    p.card = DsDef(name).card;
    p.card.m_number = number;
    if (proj)
    {
        p.card.m_name = name + " (opp)";
        p.card.RehashName();
        p.def_absent = true;
    }
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const DragonstormProvider& DsProv()
{
    static const DragonstormProvider p;
    return p;
}

GameState DsBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.players[0].life = s.players[1].life = gamesetup::StartingLife();
    s.m_provider = &DsProv();
    return s;
}

int NontokenDragons(const GameState& s, int controller)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index == controller && !p.is_token && p.card.IsCreature() && CardHasSubtype(p.card, "Dragon"))
        { ++n; }
    }
    return n;
}
}  // namespace

TEST_CASE("S1 StormCount: the shared cast sites' count plus the duel exchange's casts")
{
    GameState s = DsBoard();
    CHECK(StormCount(s) == 0);
    s.spells_cast_this_turn = 3;
    CHECK(StormCount(s) == 3);   // goldfish: exactly spells_cast_this_turn
    s.duel_exch_casts_this_turn = 2;
    CHECK(StormCount(s) == 5);   // two spells the other side cast in response this turn
}

TEST_CASE("S1 NoteExchangeCast: a response SPELL counts for storm; an ability, a put or a copy does not")
{
    GameState x = DsBoard();
    x.spells_cast_this_turn = 2;
    duelresp::Option bolt;
    bolt.spell_def = &DsDef("Lightning Bolt");
    CHECK(duel::exch::NoteExchangeCast(x, bolt));
    CHECK(x.duel_exch_casts_this_turn == 1);
    CHECK(x.spells_cast_this_turn == 2);        // the shared count (and every reader of it) is untouched
    CHECK(x.casts_remaining_this_turn == -1);   // the Irencrag budget is untouched
    duelresp::Option composite;                 // a flash Hexcatcher cast-and-sacrifice: cast_def only
    composite.cast_def = &DsDef("Lightning Bolt");
    CHECK(duel::exch::NoteExchangeCast(x, composite));
    CHECK(x.duel_exch_casts_this_turn == 2);
    duelresp::Option ability;                   // Aether Vial's put, a mana ability, a copy: neither definition set
    CHECK_FALSE(duel::exch::NoteExchangeCast(x, ability));
    CHECK(x.duel_exch_casts_this_turn == 2);
    CHECK(StormCount(x) == 4);
}

TEST_CASE("S1 wire: the storm count fixed at the cast and the exchange count travel")
{
    GameState s = DsBoard();
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = DsCard("Dragonstorm", 41);
    e.controller_index = 0;
    const duel::wire::json plain = duel::wire::StackEntryToJson(s, e);
    CHECK_FALSE(plain.contains("storm"));       // unstamped: nothing new on the wire
    CHECK(duel::wire::StackEntryFromJson(s, plain).storm_count == -1);
    e.storm_count = 4;
    const duel::wire::json j = duel::wire::StackEntryToJson(s, e);
    CHECK(j.value("storm", -1) == 4);
    CHECK(duel::wire::StackEntryFromJson(s, j).storm_count == 4);

    duel::wire::PublicExport pe;
    pe.spells_cast = 3;
    pe.exch_casts = 1;
    const duel::wire::PublicExport back = duel::wire::ExportFromJson(duel::wire::ExportToJson(pe));
    CHECK(back.spells_cast == 3);
    CHECK(back.exch_casts == 1);
    duel::wire::PublicExport none;
    CHECK_FALSE(duel::wire::ExportToJson(none).contains("exch_casts"));
}

TEST_CASE("S2 a countered Dragonstorm at storm 3 still puts its two copies' Dragons")
{
    GameState s = DsBoard();
    int num = 100;
    for (const char* n : { "Lathliss, Dragon Queen", "Scourge of Valkas", "Scourge of Valkas", "Utvara Hellkite" })
    { s.players[0].library.push_back(DsCard(n, num++)); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(DsCard("Mountain", 200 + k)); }
    const CardDefinition& storm = DsDef("Dragonstorm");
    CHECK(ResolveStormCopiesOfCountered(s, 0, storm, 3));
    CHECK(NontokenDragons(s, 0) == 2);          // the original's Dragon is the one the counter cost
    // storm 1: the original alone, nothing survives the counter
    GameState t = DsBoard();
    t.players[0].library.push_back(DsCard("Scourge of Valkas", 300));
    CHECK_FALSE(ResolveStormCopiesOfCountered(t, 0, storm, 1));
    CHECK(NontokenDragons(t, 0) == 0);
    // a spell without storm: nothing
    CHECK_FALSE(ResolveStormCopiesOfCountered(t, 0, DsDef("Seething Song"), 5));
    CHECK(NontokenDragons(t, 0) == 0);
}

TEST_CASE("DS-P1 DragonstormDuel names Dragonstorm, Lotus Bloom and Ruby Medallion as combo pieces")
{
    const DragonstormDuel ds{ duelprov::OpponentProfile{} };
    CHECK(ds.IsLockOrComboPiece(DsDef("Dragonstorm")));
    CHECK(ds.IsLockOrComboPiece(DsDef("Lotus Bloom")));
    CHECK(ds.IsLockOrComboPiece(DsDef("Ruby Medallion")));
    CHECK_FALSE(ds.IsLockOrComboPiece(DsDef("Seething Song")));
    CHECK_FALSE(ds.IsLockOrComboPiece(DsDef("Scourge of Valkas")));
}

TEST_CASE("DS-P2 DragonstormDuel threat tiers, read from the remover's state (projections)")
{
    const DragonstormDuel ds{ duelprov::OpponentProfile{} };
    constexpr int T = DecisionProvider::kThreatTierStep;
    GameState s = DsBoard();   // the remover is player 0; our permanents are player 1's projections
    const int utvara = DsPut(s, "Utvara Hellkite", 11, 1, true);
    const int medallion = DsPut(s, "Ruby Medallion", 12, 1, true);
    const int bazaar = DsPut(s, "Mercadian Bazaar", 13, 1, true);
    const int mountain = DsPut(s, "Mountain", 14, 1, true);
    CHECK(ds.ThreatTier(s, utvara, ThreatCtx{}) == 3 * T + 30);    // Utvara alone
    const int scourge = DsPut(s, "Scourge of Valkas", 15, 1, true);
    CHECK(ds.ThreatTier(s, utvara, ThreatCtx{}) == 4 * T);         // Utvara beside another Dragon: T0
    CHECK(ds.ThreatTier(s, scourge, ThreatCtx{}) == 3 * T + 50);
    CHECK(ds.ThreatTier(s, medallion, ThreatCtx{}) == 3 * T + 4);
    CHECK(ds.ThreatTier(s, bazaar, ThreatCtx{}) == 0);             // an empty storage land: untagged
    s.battlefield[static_cast<std::size_t>(bazaar)].storage_counters = 3;
    CHECK(ds.ThreatTier(s, bazaar, ThreatCtx{}) == 1 * T + 30);
    CHECK(ds.ThreatTier(s, mountain, ThreatCtx{}) == 0);
    const int token = DsPut(s, "Scourge of Valkas", 16, 1, true);
    s.battlefield[static_cast<std::size_t>(token)].is_token = true;
    CHECK(ds.ThreatTier(s, token, ThreatCtx{}) >= 2 * T);
    CHECK(ds.ThreatTier(s, token, ThreatCtx{}) < 3 * T);
    CHECK(ds.ThreatTier(s, 99, ThreatCtx{}) == 0);                 // out of range
}
