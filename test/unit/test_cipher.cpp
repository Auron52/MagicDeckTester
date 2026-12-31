// CIPHER (decks/Cipher, 2026-12-24): the encode link, the copies cast from combat damage, Sentinel Tower's count,
// Aetherflux Reservoir's gain and its 50-life kill, and the provider's copy-target restriction.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "ai/TurnSolver.h"

#include <string>
#include <vector>

namespace
{
const CardDefinition& CiDef(const std::string& name)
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
int g_nci = 100;
Card CiCard(const std::string& name) { Card c = CiDef(name).card; c.m_number = g_nci++; return c; }
int CiPut(GameState& s, const std::string& name, int controller = 0, bool fresh = false)
{
    Permanent p;
    p.card = CiCard(name);
    p.controller_index = p.owner_index = controller;
    p.entered_this_turn = fresh;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
GameState CiState()
{
    CiDef("Island");
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.players[0].life = s.players[1].life = 20;
    s.is_casts_this_turn = 0;
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(CiCard("Island")); }
    return s;
}
void CiCast(GameState& s, const std::string& name) { ++s.spells_cast_this_turn; FireOnCastTriggers(s, CiDef(name), 1); }
int CiCount(const GameState& s, const std::string& name)
{ int n = 0; for (const Permanent& p : s.battlefield) { n += p.card.m_name.str() == name; } return n; }
}   // namespace

TEST_CASE("Sentinel Tower counts only instants and sorceries cast before the spell")
{
    GameState s = CiState();
    CiPut(s, "Sentinel Tower");
    CiCast(s, "Ponder");              // 1
    CHECK(s.players[1].life == 19);
    CiCast(s, "Invisible Stalker");   // a creature: neither triggers nor counts
    CHECK(s.players[1].life == 19);
    CiCast(s, "Ponder");              // 1 + 1
    CHECK(s.players[1].life == 17);
    CiPut(s, "Sentinel Tower");
    CiCast(s, "Ponder");              // two Towers, 1 + 2 each
    CHECK(s.players[1].life == 11);
}

TEST_CASE("Aetherflux Reservoir gains per spell and kills only when the payment is survivable")
{
    GameState s = CiState();
    CiPut(s, "Aetherflux Reservoir");
    CiCast(s, "Wild Growth");
    CiCast(s, "Ponder");
    CHECK(s.players[0].life == 23);   // 1 + 2
    CHECK(s.players[1].life == 20);
    s.players[0].life = 47;
    CiCast(s, "Ponder");              // +3 = exactly 50: paying would lose first
    CHECK(s.players[0].life == 50);
    CHECK(s.players[1].life == 20);
    CiCast(s, "Ponder");              // +4 = 54
    CHECK(s.players[0].life == 4);
    CHECK(s.players[1].life <= 0);
}

TEST_CASE("Encoding: attack-ready host first, exile + key change, and no creature means the graveyard")
{
    GameState s = CiState();
    const Card spell = CiCard("Last Thoughts");
    CHECK_FALSE(EncodeCipherCard(s, 0, CiDef("Last Thoughts"), spell));
    CHECK(s.cipher_links.empty());
    CiPut(s, "Venomthrope", 0, /*fresh=*/true);
    const int ready = CiPut(s, "Invisible Stalker");
    const std::uint64_t before = s.CipherKey();
    REQUIRE(EncodeCipherCard(s, 0, CiDef("Last Thoughts"), spell));
    REQUIRE(s.cipher_links.size() == 1);
    CHECK(s.cipher_links[0].host_number == s.battlefield[ready].card.m_number);
    CHECK(s.exile.size() == 1);
    CHECK(s.CipherKey() != before);
}

TEST_CASE("Combat damage casts a copy of every encoded card; the cards stay encoded")
{
    GameState s = CiState();
    CiPut(s, "Sentinel Tower");
    const int host = CiPut(s, "Invisible Stalker");
    const int other = CiPut(s, "Silhana Ledgewalker");
    REQUIRE(EncodeCipherCard(s, 0, CiDef("Last Thoughts"), CiCard("Last Thoughts")));
    REQUIRE(EncodeCipherCard(s, 0, CiDef("Stolen Identity"), CiCard("Stolen Identity")));
    FireCombatDamageCipher(s, 0, { other });   // not the host: nothing
    CHECK(s.players[1].life == 20);
    FireCombatDamageCipher(s, 0, { host });
    // Stolen Identity first (one Tower: 1), copying the Tower; then Last Thoughts under two Towers (2 each).
    CHECK(CiCount(s, "Sentinel Tower") == 2);
    CHECK(s.players[1].life == 15);
    CHECK(s.players[0].hand.size() == 1);
    CHECK(s.spells_cast_this_turn == 2);
    CHECK(s.cipher_links.size() == 2);          // a copy is not a card: never encoded, never filed
    CHECK(s.exile.size() == 2);
    CHECK(s.players[0].graveyard.empty());
    CHECK(s.stack.empty());
}

TEST_CASE("Cipher: a fourth encoded Stolen Identity copy has its own searched target")
{
    GameState s = CiState();
    const CipherProvider prov;
    s.m_provider = &prov;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[1].life = 1000; // Keep all four copy triggers live despite Tower damage.
    const int host = CiPut(s, "Invisible Stalker");
    CiPut(s, "Sentinel Tower");
    CiPut(s, "Aetherflux Reservoir");
    for (int i = 0; i < 4; ++i)
    { REQUIRE(EncodeCipherCard(s, 0, CiDef("Stolen Identity"), CiCard("Stolen Identity"))); }
    REQUIRE(s.cipher_links.size() == 4);
    GameState default_line = s, chosen_line = s;

    const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
    bool fourth_target_offered = false;
    for (const TurnSolver::Plan& p : plans)
    {
        if (CombatDigRankAt(p.combat_dig_choice, 3) == 1)
        { fourth_target_offered = true; break; }
    }
    CHECK(fourth_target_offered);

    const int ranks[4] = { 0, 0, 0, 1 }; // Three Tower copies, then a Reservoir copy.
    s.phase = Phase::Combat;
    s.step = Step::CombatDamage;
    s.scripted_combat_dig = CombatDigPackRanks(ranks, 4);
    CHECK(CombatDigRankAt(s.scripted_combat_dig, 3) == 1);
    FireCombatDamageCipher(s, 0, { host });
    CHECK(CiCount(s, "Sentinel Tower") == 4);
    CHECK(CiCount(s, "Aetherflux Reservoir") == 2);
    CHECK(s.spells_cast_this_turn == 4);
    CHECK(s.scripted_combat_dig == -1);

    // With a later Last Thoughts copy, the fourth Reservoir is a same-combat win;
    // the default fourth Tower is not. The newly offered rank changes a real outcome.
    for (GameState* line : { &default_line, &chosen_line })
    {
        REQUIRE(EncodeCipherCard(*line, 0, CiDef("Last Thoughts"), CiCard("Last Thoughts")));
        line->phase = Phase::Combat;
        line->step = Step::CombatDamage;
        line->players[0].life = 34;
        line->players[1].life = 60;
    }
    chosen_line.scripted_combat_dig = CombatDigPackRanks(ranks, 4);
    FireCombatDamageCipher(default_line, 0, { host });
    FireCombatDamageCipher(chosen_line, 0, { host });
    CHECK(default_line.players[1].life > 0);
    CHECK(chosen_line.players[1].life <= 0);
}

TEST_CASE("Hidden Strings untaps two lands; Hands of Binding needs an opposing creature")
{
    GameState s = CiState();
    for (int k = 0; k < 3; ++k) { s.battlefield[static_cast<std::size_t>(CiPut(s, "Island"))].tapped = true; }
    ResolveCipherSpellEffect(s, 0, CiDef("Hidden Strings"), 0);
    int tapped = 0;
    for (const Permanent& p : s.battlefield) { tapped += p.tapped; }
    CHECK(tapped == 1);
    CiPut(s, "Invisible Stalker");
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, CiDef("Hands of Binding")));
    const int foe = CiPut(s, "Venomthrope", 1);
    CHECK_FALSE(FreeCastHasLegalTargets(s, 0, CiDef("Hands of Binding")));   // hexproof
    s.battlefield[static_cast<std::size_t>(foe)].card = CiCard("Llanowar Elves");
    REQUIRE(FreeCastHasLegalTargets(s, 0, CiDef("Hands of Binding")));
    ResolveCipherSpellEffect(s, 0, CiDef("Hands of Binding"), 0);
    CHECK(s.battlefield[static_cast<std::size_t>(foe)].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(foe)].skip_next_untap);
}

TEST_CASE("Hands of Binding: the frozen creature misses exactly one of the opponent's untap steps")
{
    GameState s = CiState();
    s.opponent_plays_lands = true;   // the passive opponent takes its simplified turn, untap step included
    const int foe = CiPut(s, "Llanowar Elves", 1);
    const int other = CiPut(s, "Llanowar Elves", 1);
    ResolveCipherSpellEffect(s, 0, CiDef("Hands of Binding"), 0);
    const std::size_t frozen = static_cast<std::size_t>(s.battlefield[static_cast<std::size_t>(foe)].tapped ? foe : other);
    REQUIRE(s.battlefield[frozen].tapped);
    s.battlefield[static_cast<std::size_t>(foe)].tapped = s.battlefield[static_cast<std::size_t>(other)].tapped = true;
    ResolvePassiveOpponentLandTurn(s);
    CHECK(s.battlefield[frozen].tapped);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(foe + other) - frozen].tapped);
    ResolvePassiveOpponentLandTurn(s);
    CHECK_FALSE(s.battlefield[frozen].tapped);
}

TEST_CASE("The untap's tap-ahead never takes mana from a held fetchland")
{
    GameState s = CiState();
    const int fetch = CiPut(s, "Misty Rainforest");
    const int island = CiPut(s, "Island");
    EtbUntapTapAheadIntoFloat(s, 0, 2);
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(fetch)].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(island)].tapped);
    CHECK(s.floating_mana.Total() == 1);
}

TEST_CASE("Copy targets: the artifacts, and the largest creature only when no artifact is in play")
{
    GameState s = CiState();
    const CipherProvider prov;
    s.m_provider = &prov;
    CiPut(s, "Invisible Stalker");
    const int big = CiPut(s, "Venomthrope");
    const auto only = CopyTokenCandidates(s, 0, false, 0);
    REQUIRE(only.size() == 1);
    CHECK(only[0].number == s.battlefield[static_cast<std::size_t>(big)].card.m_number);
    CiPut(s, "Aetherflux Reservoir");
    CiPut(s, "Sentinel Tower");
    CiPut(s, "Sentinel Tower");
    const auto c = CopyTokenCandidates(s, 0, false, 0);
    REQUIRE(c.size() == 2);
    CHECK(c[0].card->m_name.str() == "Sentinel Tower");
    CHECK(c[1].card->m_name.str() == "Aetherflux Reservoir");
}

TEST_CASE("Cast order: one slot per card")
{
    const GameState s = CiState();
    const CipherProvider prov;
    const std::vector<std::string> want = { "Aetherflux Reservoir", "Wild Growth", "Invisible Stalker",
        "Silhana Ledgewalker", "Venomthrope", "Sentinel Tower", "Stolen Identity", "Hidden Strings", "Ponder",
        "Last Thoughts", "Hands of Binding" };
    CHECK(prov.CastOrderTotalByName());
    for (std::size_t i = 1; i < want.size(); ++i)
    {
        const int a = prov.CastOrderRank(s, CiDef(want[i - 1])), b = prov.CastOrderRank(s, CiDef(want[i]));
        CHECK_MESSAGE((a < b || (a == b && want[i - 1] < want[i])), want[i - 1], " before ", want[i]);
    }
}

TEST_CASE("The second main opens only when an encoded Hidden Strings could attack")
{
    GameState s = CiState();
    s.deck_has_attack_untap = true;   // StampDeckTraits sets it for a deck running Hidden Strings
    const int host = CiPut(s, "Invisible Stalker");
    s.battlefield[static_cast<std::size_t>(host)].tapped = true;   // it attacked
    CHECK_FALSE(UntapSecondMainLive(s));
    const int num = s.battlefield[static_cast<std::size_t>(host)].card.m_number;
    s.cipher_links.push_back({ CiCard("Last Thoughts"), num });
    CHECK_FALSE(UntapSecondMainLive(s));
    s.cipher_links.push_back({ CiCard("Hidden Strings"), num });
    CHECK(UntapSecondMainLive(s));
    s.battlefield[static_cast<std::size_t>(host)].entered_this_turn = true;   // summoning sick: it could not attack
    CHECK_FALSE(UntapSecondMainLive(s));
}

TEST_CASE("Copy targets: with no creature of our own, the opponent's largest creature, not an artifact")
{
    GameState s = CiState();
    const CipherProvider prov;
    s.m_provider = &prov;
    CiPut(s, "Sentinel Tower");
    REQUIRE(CopyTokenCandidates(s, 0, false, 0).size() == 1);   // nothing else to copy: the Tower
    for (const int pw : { 1, 6 })   // opposing bodies as the spawn schedule makes them
    {
        const int bi = CiPut(s, "Invisible Stalker", 1);
        Card body;
        body.m_name = InternedName(std::to_string(pw) + "/" + std::to_string(pw) + " Creature");
        body.RehashName();
        body.AddType(CardType::Creature);
        body.m_power = body.m_toughness = pw;
        body.m_number = g_nci++;
        s.battlefield[static_cast<std::size_t>(bi)].card = body;
    }
    const auto c = CopyTokenCandidates(s, 0, false, 0);
    REQUIRE(c.size() == 1);
    CHECK(c[0].card->m_power.value_or(0) == 6);
    CiPut(s, "Silhana Ledgewalker");   // now we have a host: artifacts only
    const auto d = CopyTokenCandidates(s, 0, false, 0);
    REQUIRE(d.size() == 1);
    CHECK(d[0].card->m_name.str() == "Sentinel Tower");
}

TEST_CASE("The second main also opens for a playable card an encoded Last Thoughts drew in combat")
{
    GameState s = CiState();
    s.deck_has_attack_untap = true;
    const int host = CiPut(s, "Invisible Stalker");
    const int land = CiPut(s, "Island");
    s.cipher_links.push_back({ CiCard("Last Thoughts"), s.battlefield[static_cast<std::size_t>(host)].card.m_number });
    s.players[0].hand.push_back(CiCard("Ponder"));
    s.hand_size_at_combat = 1;
    CHECK_FALSE(UntapSecondMainLive(s));              // nothing drawn: Ponder was castable in main 1
    s.players[0].hand.push_back(CiCard("Ponder"));
    CHECK(UntapSecondMainLive(s));                    // drawn, and an Island is untapped
    s.battlefield[static_cast<std::size_t>(land)].tapped = true;
    CHECK_FALSE(UntapSecondMainLive(s));              // no mana left
    s.players[0].hand.back() = CiCard("Forest");
    CHECK(UntapSecondMainLive(s));                    // a drawn land with the drop unused
    s.players[0].lands_played_this_turn = 1;
    CHECK_FALSE(UntapSecondMainLive(s));
}
