// WP1 (docs/design/duel-audit-round2.md G1, R2-1 / R2-3 / R2-38): ONE opposing-target legality test,
// OpposingUntargetable (CR 702.11b hexproof, CR 702.18a shroud), read by every site that picks or lists an
// opponent's permanent as a target. In a duel the other side's Sterling Grove / Lightning Greaves protection
// arrives as a baked Keyword::Hexproof on the projection (DuelChannel Snapshot); an opposing permanent with a
// real attached Greaves is the computed-shroud case. Before WP1 the test existed only behind ctrlperm::Active
// (control mode), so these sites targeted Grove-shrouded Enchanted Evening permanents illegally in a duel.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadCards()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

// A real card from cards.json on `controller`'s side.
Permanent& PutCard(GameState& s, const std::string& name, int number, int controller, bool hexproof = false)
{
    Permanent p;
    p.card = Def(name).card;
    p.card.m_number = number;
    if (hexproof) { p.card.AddKeyword(Keyword::Hexproof); }
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A definition-less creature projection (the duel channel's shape for an opposing nonland permanent).
Permanent& PutBody(GameState& s, int number, int power, int toughness, int controller, bool hexproof)
{
    Permanent p;
    p.card.m_name = "Body (opp)";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    if (hexproof) { p.card.AddKeyword(Keyword::Hexproof); }
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

GameState Base()
{
    LoadCards();
    static const GenericProvider gp;
    GameState s;
    s.m_provider = &gp;
    s.active_player_index = 0;
    s.turn_number = 4;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    return s;
}

int Idx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool OnField(const GameState& s, int number) { return Idx(s, number) >= 0; }
}  // namespace

TEST_CASE("WP1 OpposingUntargetable: opposing hexproof and computed shroud; never our own permanents")
{
    GameState s = Base();
    PutBody(s, 10, 2, 2, /*controller=*/0, /*hexproof=*/true);    // ours: hexproof does not stop us
    PutBody(s, 11, 2, 2, 1, true);                                 // a baked-hexproof projection
    PutBody(s, 12, 2, 2, 1, false);                                // a plain opposing creature
    PutCard(s, "Goblin Guide", 13, 1);
    Permanent& g = PutCard(s, "Lightning Greaves", 14, 1);         // the opponent's own Greaves on it
    g.equipped_to = 13;
    CHECK_FALSE(OpposingUntargetable(s, s.battlefield[0], 0));
    CHECK(OpposingUntargetable(s, s.battlefield[1], 0));
    CHECK_FALSE(OpposingUntargetable(s, s.battlefield[2], 0));
    CHECK(OpposingUntargetable(s, s.battlefield[static_cast<std::size_t>(Idx(s, 13))], 0));   // computed shroud
    // The opponent's view of the same board: our hexproof body is now the opposing one.
    CHECK(OpposingUntargetable(s, s.battlefield[0], 1));
    CHECK_FALSE(OpposingUntargetable(s, s.battlefield[1], 1));
}

TEST_CASE("WP1 the duel channel's Greaves projection is untargetable on the other side")
{
    LoadCards();
    GameState owner;
    owner.players[0].life = 20;
    owner.players[1].life = 20;
    owner.turn_number = 3;
    duel::PrepareDuelState(owner);
    PutCard(owner, "Goblin Guide", 41, 0);
    Permanent& g = PutCard(owner, "Lightning Greaves", 42, 0);
    g.equipped_to = 41;
    PutCard(owner, "Goblin Guide", 43, 0);
    GameState other = Base();
    duel::PrepareDuelState(other);
    duel::Project(other, duel::Snapshot(owner));
    const int shrouded = Idx(other, duel::kProjBase + 41), plain = Idx(other, duel::kProjBase + 43);
    REQUIRE(shrouded >= 0);
    REQUIRE(plain >= 0);
    CHECK(OpposingUntargetable(other, other.battlefield[static_cast<std::size_t>(shrouded)], 0));
    CHECK_FALSE(OpposingUntargetable(other, other.battlefield[static_cast<std::size_t>(plain)], 0));
    // Searing Blood's pick and the first-opponent-creature removal pick skip the Greaves'd attacker.
    CHECK(FindBurnKillTarget(other, 0, 2) == Idx(other, duel::kProjBase + 43));
    CHECK(RemovalOpponentTargetIndex(other, 0) == Idx(other, duel::kProjBase + 43));
}

TEST_CASE("Duel Drogskol Captain: live hexproof follows other Spirits in both real and projected boards")
{
    GameState owner = Base();
    duel::PrepareDuelState(owner);
    PutCard(owner, "Drogskol Captain", 41, 0);
    PutCard(owner, "Mausoleum Wanderer", 42, 0);
    PutCard(owner, "Goblin Guide", 43, 0);
    auto owns = [&](int number) -> const Permanent&
    { return owner.battlefield[static_cast<std::size_t>(Idx(owner, number))]; };
    CHECK_FALSE(OpposingUntargetable(owner, owns(41), 1));   // one Captain cannot grant itself hexproof
    CHECK(OpposingUntargetable(owner, owns(42), 1));
    CHECK_FALSE(OpposingUntargetable(owner, owns(42), 0));   // its controller may still target it
    CHECK_FALSE(OpposingUntargetable(owner, owns(43), 1));

    GameState other = Base();
    duel::PrepareDuelState(other);
    duel::Project(other, duel::Snapshot(owner));
    auto projected = [&](int number) -> const Permanent&
    { return other.battlefield[static_cast<std::size_t>(Idx(other, duel::kProjBase + number))]; };
    CHECK_FALSE(projected(41).def_absent);   // the live twin carries the grant, but no P/T bonus
    CHECK(OpposingUntargetable(other, projected(42), 0));
    CHECK_FALSE(BurnPermanentTargetLegal(other, 0, projected(42)));
    CHECK_FALSE(OpposingUntargetable(other, projected(43), 0));

    PutCard(owner, "Drogskol Captain", 44, 0);
    CHECK(OpposingUntargetable(owner, owns(41), 1));   // two Captains grant each other hexproof
    CHECK(OpposingUntargetable(owner, owns(44), 1));
    duel::Project(other, duel::Snapshot(owner));
    CHECK(OpposingUntargetable(other, projected(41), 0));
    CHECK(OpposingUntargetable(other, projected(44), 0));
    other.battlefield.erase(other.battlefield.begin() + Idx(other, duel::kProjBase + 44));
    CHECK_FALSE(OpposingUntargetable(other, projected(41), 0));
    CHECK(OpposingUntargetable(other, projected(42), 0));
    other.battlefield.erase(other.battlefield.begin() + Idx(other, duel::kProjBase + 41));
    CHECK_FALSE(OpposingUntargetable(other, projected(42), 0));
    CHECK(BurnPermanentTargetLegal(other, 0, projected(42)));

    owner.battlefield.erase(owner.battlefield.begin() + Idx(owner, 44));
    CHECK_FALSE(OpposingUntargetable(owner, owns(41), 1));
    owner.battlefield.erase(owner.battlefield.begin() + Idx(owner, 41));
    CHECK_FALSE(OpposingUntargetable(owner, owns(42), 1));
}

TEST_CASE("WP1 creature-target picks: Searing Blood, removal, steal, Soulfire, Crackle skip a hexproof projection")
{
    GameState s = Base();
    PutBody(s, 20, 1, 1, 1, /*hexproof=*/true);    // killable by 2, but illegal
    PutBody(s, 21, 3, 3, 1, false);                // legal, not killable by 2
    // Searing Blood: killable-first would take 20; the only LEGAL target is 21.
    CHECK(FindBurnKillTarget(s, 0, 2) == Idx(s, 21));
    CHECK(RemovalOpponentTargetIndex(s, 0) == Idx(s, 21));
    CHECK_FALSE(StealTargetLegal(s, s.battlefield[static_cast<std::size_t>(Idx(s, 20))], 0));
    CHECK(StealTargetLegal(s, s.battlefield[static_cast<std::size_t>(Idx(s, 21))], 0));
    const std::vector<int> sf = SoulfireOppCreatureOrder(s, 0);
    CHECK(sf == std::vector<int>{ Idx(s, 21) });
    const std::vector<int> cr = CrackleExtraTargetOrder(s, 0, 1);
    CHECK(std::find(cr.begin(), cr.end(), Idx(s, 20)) == cr.end());
    CHECK(std::find(cr.begin(), cr.end(), Idx(s, 21)) != cr.end());
    // With only the hexproof creature left, a creature-targeting spell has no legal target (uncastable).
    s.battlefield.erase(s.battlefield.begin() + Idx(s, 21));
    CHECK(FindBurnKillTarget(s, 0, 2) == -1);
    CHECK(RemovalOpponentTargetIndex(s, 0) == -1);
}

TEST_CASE("WP1 Grim Lavamancer cannot ping a hexproof projection; a plain one it can")
{
    GameState s = Base();
    PutCard(s, "Grim Lavamancer", 30, 0);
    PutBody(s, 31, 1, 1, 1, /*hexproof=*/true);
    PutBody(s, 32, 1, 1, 1, false);
    for (int i = 0; i < 4; ++i)
    {
        Card c = Def("Lightning Bolt").card;
        c.m_number = 300 + i;
        s.players[0].graveyard.push_back(c);
    }
    const MadnessPayFn pay = [](GameState&, const ManaCost&) { return true; };
    const std::string fuel = "Lightning Bolt\nLightning Bolt";
    CHECK_FALSE(ApplyGraveyardDamageAbility(s, 0, 30, fuel, 31, pay));
    CHECK(OnField(s, 31));
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(Idx(s, 30))].tapped);   // nothing was paid
    CHECK(ApplyGraveyardDamageAbility(s, 0, 30, fuel, 32, pay));
    const int i32 = Idx(s, 32);
    CHECK((i32 < 0 || s.battlefield[static_cast<std::size_t>(i32)].damage >= 1));

}

TEST_CASE("WP1 Ulamog's cast trigger: an opposing hexproof permanent is not a target class; Cyclone's take fold counts legal ones")
{
    GameState s = Base();
    PutCard(s, "Forest", 40, 0);
    PutCard(s, "Temple Garden", 41, 1, /*hexproof=*/true);   // a Grove-shrouded EE land, as projected
    PutBody(s, 42, 2, 2, 1, /*hexproof=*/true);              // a Grove-shrouded Opalescence body, as projected
    PutCard(s, "Forest", 43, 1);
    std::vector<std::vector<int>> classes;
    CastTriggerTargetClasses(s, 0, /*destroy=*/false, classes);
    std::vector<int> listed;
    for (const auto& c : classes) { for (int i : c) { listed.push_back(i); } }
    CHECK(std::find(listed.begin(), listed.end(), Idx(s, 41)) == listed.end());
    CHECK(std::find(listed.begin(), listed.end(), Idx(s, 42)) == listed.end());
    CHECK(std::find(listed.begin(), listed.end(), Idx(s, 43)) != listed.end());
    CHECK(std::find(listed.begin(), listed.end(), Idx(s, 40)) != listed.end());   // our own: still legal

    const CardDefinition& ulamog = Def("Ulamog, the Ceaseless Hunger");
    const CycloneProvider uc;
    // One legal opposing permanent (43) for a two-target trigger: the take is NOT dominated.
    CHECK_FALSE(uc.FreeCastTakeDominated(s, 0, ulamog));
    CHECK_FALSE(uc.TakeFreeCast(s, 0, ulamog));
    PutCard(s, "Forest", 44, 1);   // two legal opposing permanents
    CHECK(uc.FreeCastTakeDominated(s, 0, ulamog));
}

TEST_CASE("WP1 land targets: Spreading Seas, Tide Shaper, White Orchid, Fulminator skip a Grove-shrouded land")
{
    GameState s = Base();
    PutCard(s, "Island", 50, 0);
    PutCard(s, "Temple Garden", 51, 1, /*hexproof=*/true);
    // Spreading Seas: the host list and the resolution.
    const CardDefinition& seas = Def("Spreading Seas");
    std::vector<int> hosts = LegalEnchantTargets(s, 0, seas.params);
    CHECK(std::find(hosts.begin(), hosts.end(), 51) == hosts.end());
    CHECK(ResolveEnchantTarget(s, 0, 51, /*land_aura=*/true, -1, &seas.params) != 51);
    // Kicked Tide Shaper: the generic target list, Merfolk's narrowed list, and the resolution.
    const std::vector<int> gen = GenericProvider().KickedIslandizeTargets(s, 0);
    CHECK(std::find(gen.begin(), gen.end(), 51) == gen.end());
    CHECK(std::find(gen.begin(), gen.end(), 50) != gen.end());
    CHECK(MerfolkProvider().KickedIslandizeTargets(s, 0).empty());   // no legal opposing land
    CHECK(SelectIslandLandTarget(s, 51, 0) == 0);
    // Fulminator Mage: no legal nonbasic land, and the resolver destroys nothing.
    CHECK_FALSE(AnyNonbasicLand(s, 0));
    ResolveDestroyTargetNonbasicLand(s, 0, "Fulminator Mage");
    CHECK(OnField(s, 51));
    // White Orchid Phantom's optional destroy: nothing legal, nothing destroyed.
    ResolveEtbDestroyNonbasicLandOptional(s, 0, "", "White Orchid Phantom");
    CHECK(OnField(s, 51));
    // A plain opposing nonbasic IS a target for all of them.
    PutCard(s, "Temple Garden", 52, 1);
    hosts = LegalEnchantTargets(s, 0, seas.params);
    CHECK(std::find(hosts.begin(), hosts.end(), 52) != hosts.end());
    CHECK(MerfolkProvider().KickedIslandizeTargets(s, 0) == std::vector<int>{ 52 });
    CHECK(SelectIslandLandTarget(s, 52, 0) == 52);
    CHECK(AnyNonbasicLand(s, 0));
    ResolveDestroyTargetNonbasicLand(s, 0, "Fulminator Mage");
    CHECK_FALSE(OnField(s, 52));
    CHECK(OnField(s, 51));
}

// Follow-up B to the Drogskol Captain fix (4f0d34795): control mode's "the opponent has a targetable artifact or
// enchantment" gate (ctrlperm::OppHasArtEnchTarget, which lifts two provider prunes) reads the LIVE test, so a
// Captain-protected enchantment Spirit is not a target; without the Captain it is.
TEST_CASE("Control OppHasArtEnchTarget: a Drogskol Captain-protected enchantment Spirit is not a target")
{
    GameState s = Base();
    s.ctrl_perms = 1;
    PutCard(s, "Spirit of the Labyrinth", 51, 1);
    PutCard(s, "Drogskol Captain", 52, 1);
    CHECK_FALSE(ctrlperm::OppHasArtEnchTarget(s, 0));
    s.battlefield.erase(s.battlefield.begin() + Idx(s, 52));
    CHECK(ctrlperm::OppHasArtEnchTarget(s, 0));
    s.ctrl_perms = 0;
    CHECK_FALSE(ctrlperm::OppHasArtEnchTarget(s, 0));   // inert outside control mode
}
