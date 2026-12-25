// P22 (control-decks batch 5, docs/design/control-decks-integration-plan-batch5.md section 2b) -- UNTAP LANDS ON RESOLVE
// (shared core C1: Rewind, Unwind, Snap, Frantic Search), plus W1-10's C2 COUNTER TYPE NEGATION (moved into P22 because
// Unwind needs it).
//   W1-10 C2 -- CounterTargetTypeOk reads counter_target_spell_types through DigFilterMatches, so "-Name" excludes:
//               ["Card","-Creature"] = any noncreature spell (an artifact creature spell is a creature spell).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProvider.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefOf(const std::string& name)
{
    Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// W1-10 C2: counter type negation.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-10 C2: [\"Card\",\"-Creature\"] admits every noncreature spell and refuses creature and artifact creature")
{
    CardParams non;   // Unwind's filter, built inline so this test needs no new card row
    non.counters_target_spell_to_graveyard = true;
    non.counter_target_spell_types = { "Card", "-Creature" };
    CHECK(CounterTargetTypeOk(non, DefOf("Brainstorm").card));           // instant
    CHECK(CounterTargetTypeOk(non, DefOf("Ponder").card));               // sorcery
    CHECK(CounterTargetTypeOk(non, DefOf("Sapphire Medallion").card));   // artifact
    CHECK(CounterTargetTypeOk(non, DefOf("Opalescence").card));          // enchantment
    CHECK(!CounterTargetTypeOk(non, DefOf("Vodalian Hexcatcher").card)); // creature
    REQUIRE(DefOf("Walking Ballista").card.HasType(CardType::Artifact));
    REQUIRE(DefOf("Walking Ballista").card.IsCreature());
    CHECK(!CounterTargetTypeOk(non, DefOf("Walking Ballista").card));    // artifact creature: a creature spell
    // The goldfish rider predicate reads the same filter.
    CardDefinition un = DefOf("Counterspell");
    un.params.counter_target_spell_types = { "Card", "-Creature" };
    GameState s;
    CHECK(CounterRiderCanTarget(s, 0, un, DefOf("Sapphire Medallion")));
    CHECK(!CounterRiderCanTarget(s, 0, un, DefOf("Walking Ballista")));
}

TEST_CASE("W1-10 C2: a list with no '-' entry is the old any-match (Muddle the Mixture byte-identical); empty = any")
{
    const CardParams& mud = DefOf("Muddle the Mixture").params;
    REQUIRE(mud.counter_target_spell_types == std::vector<std::string>{ "Instant", "Sorcery" });
    CHECK(CounterTargetTypeOk(mud, DefOf("Brainstorm").card));
    CHECK(CounterTargetTypeOk(mud, DefOf("Ponder").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Sapphire Medallion").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Walking Ballista").card));
    CHECK(CounterTargetTypeOk(DefOf("Counterspell").params, DefOf("Walking Ballista").card));   // empty list
    // Exclusion beats inclusion in either order.
    CardParams rev;
    rev.counter_target_spell_types = { "-Creature", "Artifact" };
    CHECK(CounterTargetTypeOk(rev, DefOf("Sapphire Medallion").card));
    CHECK(!CounterTargetTypeOk(rev, DefOf("Walking Ballista").card));
}
