// DUEL WP6 (docs/design/duel-audit-round2.md G7: R2-26, R2-27, R2-28, R2-29): cross-side triggers. A projection of a
// card whose every ability watches the OTHER player's events keeps its definition in the other side's state
// (CardDefinition::duel_cross_side, a scan of the card's parameter keys), so the watcher fires there against the active
// side's own events, and the channel carries the result to the owner:
//   * Massacre Wurm drains EE when EE's OWN creature dies on EE's turn (and, on its owner's turn, when an EE projection
//     dies by a state-based action);
//   * Pyrohemia is checked at EE's end step too, and its sacrifice crosses as a Sacrifice;
//   * the enter watchers (Auriok Champion, Soul Warden, Suture Priest, Hamletback Goliath) see EE's creatures enter;
//   * a Phantasmal Image copy is sacrificed when EE's Wave / O-Ring / Force of Vigor targets it.
// Every event counts ONCE: a projection watches only the active player's events, and duel::Apply's replays are quiet.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelRunner.h"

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

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Permanent& Body(GameState& s, const std::string& name, int number, int power, int toughness, int controller = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Card CardOf(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& Real(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardOf(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

int Kinds(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == k) { ++n; } }
    return n;
}

int LifeDelta(const std::vector<duel::Msg>& m)
{
    int n = 0;
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Life) { n += x.amount; } }
    return n;
}

bool InGraveyard(const GameState& s, int player, int number)
{
    for (const Card& c : s.players[static_cast<std::size_t>(player)].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("Duel WP6: the parameter-key scan admits exactly the cross-side watchers")
{
    LoadCards();
    const CardDatabase& db = CardDatabase::Instance();
    for (const char* n : { "Massacre Wurm", "Pyrohemia", "Auriok Champion", "Soul Warden", "Essence Warden",
                           "Soul's Attendant", "Suture Priest", "Hamletback Goliath", "Manabarbs", "Spellshock",
                           "Eidolon of the Great Revel", "Spirit of the Labyrinth",
                           "Reaper of the Wilds" })   // Gorgons: its death watcher counts in the other state
    {
        const CardDefinition* d = db.Lookup(std::string(n));
        REQUIRE_MESSAGE(d != nullptr, n);
        CHECK_MESSAGE(duel::CrossSideCard(*d), n);
    }
    // A card with any other ability stays a vanilla projection.
    for (const char* n : { "Parallax Wave", "Phantasmal Image", "Tectonic Giant", "Oblivion Ring" })
    {
        const CardDefinition* d = db.Lookup(std::string(n));
        REQUIRE_MESSAGE(d != nullptr, n);
        CHECK_FALSE_MESSAGE(duel::CrossSideCard(*d), n);
    }
}

TEST_CASE("Duel WP6 (R2-26): Massacre Wurm drains EE when EE's own creature dies on EE's turn")
{
    LoadCards();
    GameState ee = Fresh(), cg = Fresh();
    Real(cg, "Massacre Wurm", 10);
    const duel::Given g = duel::Project(ee, duel::Snapshot(cg));
    const int wi = Find(ee, duel::kProjBase + 10);
    REQUIRE(wi >= 0);
    CHECK_FALSE(ee.battlefield[static_cast<std::size_t>(wi)].def_absent);
    CHECK(ee.battlefield[static_cast<std::size_t>(wi)].card.m_name.str() == "Massacre Wurm");
    // An EE creature dies at 0 toughness on EE's turn (a land under Enchanted Evening + Opalescence, say).
    Body(ee, "Animated Land", 5, 0, 1).temp_tough_bonus = -1;
    CHECK(SweepZeroToughnessSba(ee, "test") == 1);
    CHECK(ee.players[0].life == 18);
    // EE's own life is EE's own state: nothing crosses for it.
    CHECK(Kinds(duel::Diff(ee, g, duel::Channel::Full), duel::MsgKind::Life) == 0);

    // Two Wurms drain twice; a death of the Wurm's own side's creature drains nothing.
    GameState ee2 = Fresh(), cg2 = Fresh();
    Real(cg2, "Massacre Wurm", 10);
    Real(cg2, "Massacre Wurm", 11);
    Body(cg2, "Bear", 12, 2, 2);
    duel::Project(ee2, duel::Snapshot(cg2));
    Body(ee2, "Elf", 6, 1, 1);
    {
        // EE's own spell destroys EE's creature (Calming Verse's second half).
        std::vector<DestroyedTogether> gone;
        std::vector<Permanent> unearth_left;
        DestroyRemoveTogether(ee2, { 6 }, "Calming Verse", gone, unearth_left);
        DestroyFireTogether(ee2, 0, gone, unearth_left);
    }
    CHECK(ee2.players[0].life == 16);
    ee2.battlefield[static_cast<std::size_t>(Find(ee2, duel::kProjBase + 12))].temp_tough_bonus = -2;
    CHECK(SweepZeroToughnessSba(ee2, "test") == 1);
    CHECK(ee2.players[0].life == 16);
    CHECK(ee2.players[1].life == 20);
}

TEST_CASE("Duel WP6 (R2-26): on the Wurm's own turn an EE projection's SBA death drains EE once; the replay is quiet")
{
    LoadCards();
    GameState cg = Fresh(), ee = Fresh();
    Real(cg, "Massacre Wurm", 10);
    Body(ee, "Blocker", 7, 2, 2);
    // EE's state holds CG's Wurm projection from EE's last turn (stale, def-present).
    duel::Project(ee, duel::Snapshot(cg));
    const duel::Given g = duel::Project(cg, duel::Snapshot(ee));
    // CG's turn: EE's projected blocker takes lethal combat damage.
    const int bi = Find(cg, duel::kProjBase + 7);
    REQUIRE(bi >= 0);
    cg.battlefield[static_cast<std::size_t>(bi)].damage = 2;
    CHECK(SbaKillDeadCreatures(cg, "lethal damage") == 1);
    CHECK(cg.players[1].life == 18);
    const std::vector<duel::Msg> m = duel::Diff(cg, g, duel::Channel::Full);
    CHECK(LifeDelta(m) == -2);
    CHECK(Kinds(m, duel::MsgKind::Dies) + Kinds(m, duel::MsgKind::Destroy) == 1);
    // EE applies CG's turn: its blocker dies, and its stale Wurm projection does NOT drain again.
    CHECK(duel::Apply(ee, m));
    CHECK(Find(ee, 7) < 0);
    CHECK(ee.players[0].life == 18);
}

TEST_CASE("Duel WP6 (R2-27): Pyrohemia is sacrificed at EE's end step with no creature out, and crosses as a sacrifice")
{
    LoadCards();
    GameState pd = Fresh(), ee = Fresh();
    Real(pd, "Pyrohemia", 30);
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    const int pi = Find(ee, duel::kProjBase + 30);
    REQUIRE(pi >= 0);
    CHECK_FALSE(ee.battlefield[static_cast<std::size_t>(pi)].def_absent);
    PerformEndStepNoCreatureSacrifice(ee);
    CHECK(Find(ee, duel::kProjBase + 30) < 0);
    const std::vector<duel::Msg> m = duel::Diff(ee, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Sacrifice) == 1);
    CHECK(Kinds(m, duel::MsgKind::Destroy) == 0);
    CHECK(duel::Apply(pd, m));
    CHECK(Find(pd, 30) < 0);
    CHECK(InGraveyard(pd, 0, 30));

    // Control: a creature on EE's side keeps it.
    GameState pd2 = Fresh(), ee2 = Fresh();
    Real(pd2, "Pyrohemia", 30);
    duel::Project(ee2, duel::Snapshot(pd2));
    Body(ee2, "Elf", 6, 1, 1);
    PerformEndStepNoCreatureSacrifice(ee2);
    CHECK(Find(ee2, duel::kProjBase + 30) >= 0);
}

TEST_CASE("Duel WP6 (R2-28): Auriok Champion, Soul Warden and Suture Priest see EE's creature enter; Hamletback grows")
{
    LoadCards();
    GameState cl = Fresh(), ee = Fresh();
    Real(cl, "Auriok Champion", 40);
    Real(cl, "Soul Warden", 41);
    Real(cl, "Suture Priest", 42);
    Real(cl, "Hamletback Goliath", 43);
    const duel::Given g = duel::Project(ee, duel::Snapshot(cl));
    duel::ArmCrossSide(ee, { CardOf("Auriok Champion", 40), CardOf("Hamletback Goliath", 43) });
    CHECK(ee.deck_has_creature_enter_watcher);
    // An EE creature (3 power) enters on EE's turn.
    CreateToken(ee, 0, 3, 3, { "Beast" });
    CHECK(ee.players[1].life == 22);   // Auriok + Soul Warden
    CHECK(ee.players[0].life == 19);   // Suture Priest's drain; its own-creature half never fires here
    const std::vector<duel::Msg> m = duel::Diff(ee, g, duel::Channel::Full);
    CHECK(LifeDelta(m) == 2);
    REQUIRE(Kinds(m, duel::MsgKind::Counters) == 1);
    CHECK(duel::Apply(cl, m));
    CHECK(cl.players[0].life == 22);
    CHECK(PlusCountersOn(cl.battlefield[static_cast<std::size_t>(Find(cl, 43))]) == 3);

    // A creature entering under the WATCHERS' side in EE's state (a token EE makes for them) is replayed in the owner's
    // state, where the real watchers see it: the projections here stay quiet.
    const int life1 = ee.players[1].life, life0 = ee.players[0].life;
    CreateToken(ee, 1, 1, 1, { "Spirit" });
    CHECK(ee.players[1].life == life1);
    CHECK(ee.players[0].life == life0);
}

TEST_CASE("Duel WP6 (R2-28): a gift the creator's watchers already saw is quiet in the receiver; its 0/0 death drains")
{
    LoadCards();
    GameState ee = Fresh(), cg = Fresh();
    Real(cg, "Soul Warden", 41);
    Real(cg, "Massacre Wurm", 10);
    duel::Project(ee, duel::Snapshot(cg));   // EE's state holds CG's watchers (stale, def-present)
    // CG's turn gave EE a 0/0 token (EE's Enchanted Evening + Opalescence would make it so): the Warden's gain on its
    // entry was CG's state's to count; its death happens only in EE's state, so the Wurm drains EE here.
    duel::Msg gift{ duel::MsgKind::Gift, 1001, 0, "Goblin" };
    gift.gift.card.m_name = "Goblin Token";
    gift.gift.card.RehashName();
    gift.gift.card.AddType(CardType::Creature);
    gift.gift.card.m_power = 0;
    gift.gift.card.m_toughness = 0;
    gift.gift.is_token = true;
    gift.gift.def_absent = true;
    CHECK(duel::Apply(ee, { gift }));
    CHECK(ee.players[1].life == 20);   // no Soul Warden gain replayed
    SweepZeroToughnessSba(ee, "test");
    CHECK(ee.players[0].life == 18);   // the Wurm drains for the death
}

TEST_CASE("Duel WP6 (R2-29): EE's Wave targeting a Phantasmal Image copy sacrifices it; the counter stays spent")
{
    LoadCards();
    GameState mer = Fresh(), ee = Fresh();
    Permanent& img = Real(mer, "Silvergill Adept", 50);   // an Image that entered as a copy of Silvergill Adept
    img.card.m_subtypes.push_back("Illusion");
    img.copy_printed_name = InternedName(std::string("Phantasmal Image"));
    Real(mer, "Silvergill Adept", 51);
    const duel::Given g = duel::Project(ee, duel::Snapshot(mer));
    Permanent& wave = Real(ee, "Parallax Wave", 20);
    wave.fade_counters = 5;
    ResolveFadeExileCreature(ee, 0, 20, duel::kProjBase + 50);
    CHECK(Find(ee, duel::kProjBase + 50) < 0);
    CHECK(ee.battlefield[static_cast<std::size_t>(Find(ee, 20))].fade_counters == 4);
    bool exiled = false;
    for (const Card& c : ee.exile) { if (c.m_number == duel::kProjBase + 50) { exiled = true; } }
    CHECK_FALSE(exiled);
    // Control: the real Adept is exiled, linked.
    ResolveFadeExileCreature(ee, 0, 20, duel::kProjBase + 51);
    const std::vector<duel::Msg> m = duel::Diff(ee, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Sacrifice) == 1);
    CHECK(Kinds(m, duel::MsgKind::Exile) == 1);
    CHECK(duel::Apply(mer, m));
    CHECK(Find(mer, 50) < 0);
    CHECK(InGraveyard(mer, 0, 50));
    CHECK(Find(mer, 51) < 0);
}

TEST_CASE("Duel WP6 (R2-29): Oblivion Ring and Force of Vigor targeting an Image copy: sacrificed, nothing exiled")
{
    LoadCards();
    GameState s = Fresh();
    Permanent& img = Real(s, "Silvergill Adept", 50, 1);
    img.card.m_subtypes.push_back("Illusion");
    img.copy_printed_name = InternedName(std::string("Phantasmal Image"));
    Real(s, "Oblivion Ring", 60);
    ResolveEtbExileNonlandUntilLeaves(s, 0, 60, "Oblivion Ring", "OR50");
    CHECK(Find(s, 50) < 0);
    CHECK(InGraveyard(s, 1, 50));
    CHECK(s.exile.empty());

    GameState t = Fresh();
    Permanent& img2 = Real(t, "Silvergill Adept", 50, 1);
    img2.card.m_subtypes.push_back("Illusion");
    img2.card.AddType(CardType::Enchantment);   // Enchanted Evening
    img2.copy_printed_name = InternedName(std::string("Phantasmal Image"));
    const CardDefinition* fov = CardDatabase::Instance().Lookup(std::string("Force of Vigor"));
    REQUIRE(fov != nullptr);
    ResolveDestroyUpToArtEnch(t, 0, *fov, DestroyUpToArtEnchPin({ 50 }));
    CHECK(Find(t, 50) < 0);
    CHECK(InGraveyard(t, 1, 50));
}
