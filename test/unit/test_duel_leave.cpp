// DUEL WP3 (docs/design/duel-audit-round2.md R2-17, G10 part 1): channel LEAVE KINDS. A projection that leaves the
// active side's battlefield crosses to its owner by HOW it left (GameState::duel_leaves), not only by the zone it
// landed in: a sacrifice and a state-based death are not destroys (indestructible and umbra armor stop neither), and an
// exiled or bounced token is not a death (no dies trigger in the owner's state).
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

Permanent& Creature(GameState& s, const std::string& name, int number, int power, int toughness,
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

// An umbra-armor Aura (no definition) on the owner's permanent `host`.
void Umbra(GameState& s, int number, int host)
{
    Permanent a;
    a.card.m_name = "Test Umbra";
    a.card.RehashName();
    a.card.AddType(CardType::Enchantment);
    a.card.AddKeyword(Keyword::UmbraArmor);
    a.card.m_number = number;
    a.def_absent = true;
    a.controller_index = 0;
    a.owner_index = 0;
    a.aura_attached_to = host;
    s.battlefield.push_back(a);
}

GameState NewSide()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

int At(const GameState& s, int number)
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

bool InGraveyard(const GameState& s, int number)
{
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == number) { return true; } }
    return false;
}
}  // namespace

TEST_CASE("Duel leave kinds: an indestructible owner permanent that is SACRIFICED is gone")
{
    LoadCards();
    GameState a = NewSide(), b = NewSide();
    Creature(b, "Stubborn Wall", 5, 0, 4, { Keyword::Indestructible });
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    // Annihilator / an edict in the active side's state: the defender's projection is sacrificed.
    SacrificePermanentAt(a, 1, At(a, duel::kProjBase + 5));
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Sacrifice) == 1);
    CHECK(Kinds(m, duel::MsgKind::Destroy) == 0);
    CHECK(duel::Apply(b, m));
    CHECK(At(b, 5) < 0);
    CHECK(InGraveyard(b, 5));
    CHECK(b.creature_died_this_turn);

    // Control: the same permanent DESTROYED stays (CR 702.12b) -- the replay used to send exactly this.
    GameState c = NewSide();
    Creature(c, "Stubborn Wall", 5, 0, 4, { Keyword::Indestructible });
    CHECK_FALSE(duel::Apply(c, { duel::Msg{ duel::MsgKind::Destroy, 5, 0, "" } }));
    CHECK(At(c, 5) >= 0);
}

TEST_CASE("Duel leave kinds: an exiled or bounced opposing TOKEN crosses as exile / bounce, with no dies trigger")
{
    LoadCards();
    GameState a = NewSide(), b = NewSide();
    Creature(b, "Spirit Token", 1001, 1, 1).is_token = true;
    Creature(b, "Elephant Token", 1002, 3, 3).is_token = true;
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    CHECK(FadeExilePermanent(a, 0, 0, "Parallax Wave", duel::kProjBase + 1001, /*linked=*/false));
    CHECK(ReturnPermanentToOwnersHand(a, At(a, duel::kProjBase + 1002), std::string()));
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Exile) == 1);
    CHECK(Kinds(m, duel::MsgKind::Bounce) == 1);
    CHECK(Kinds(m, duel::MsgKind::Destroy) == 0);
    CHECK(duel::Apply(b, m));
    CHECK(At(b, 1001) < 0);
    CHECK(At(b, 1002) < 0);
    CHECK_FALSE(b.creature_died_this_turn);   // OnCreatureDies never ran: nothing died in the owner's state
}

TEST_CASE("Duel leave kinds: a state-based death (toughness 0) ignores indestructible and umbra armor")
{
    LoadCards();
    GameState a = NewSide(), b = NewSide();
    // The Enchanted Evening + Opalescence lock (or a -X/-X) takes the projection to 0 toughness in the active state.
    Creature(b, "Armored Land", 6, 0, 2, { Keyword::Indestructible });
    Umbra(b, 60, 6);
    const duel::Given g = duel::Project(a, duel::Snapshot(b));
    const int pi = At(a, duel::kProjBase + 6);
    REQUIRE(pi >= 0);
    a.battlefield[static_cast<std::size_t>(pi)].temp_tough_bonus = -2;
    CHECK(SweepZeroToughnessSba(a, "test") == 1);
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Dies) == 1);
    CHECK(Kinds(m, duel::MsgKind::Destroy) == 0);
    CHECK(duel::Apply(b, m));
    CHECK(At(b, 6) < 0);
    CHECK(InGraveyard(b, 6));
    CHECK(b.creature_died_this_turn);

    // Control: a DESTROY of the same (non-indestructible) host is absorbed by the umbra armor (CR 702.89a).
    GameState c = NewSide();
    Creature(c, "Armored Land", 6, 0, 2);
    Umbra(c, 60, 6);
    CHECK(duel::Apply(c, { duel::Msg{ duel::MsgKind::Destroy, 6, 0, "" } }));
    CHECK(At(c, 6) >= 0);
    CHECK(At(c, 60) < 0);
}

TEST_CASE("Duel leave kinds: lethal DAMAGE is still a destroy, and Project clears the turn's record")
{
    LoadCards();
    GameState a = NewSide(), b = NewSide();
    Creature(b, "Grizzly", 7, 2, 2);
    Creature(b, "Shrunk", 8, 1, 1);
    duel::Given g = duel::Project(a, duel::Snapshot(b));
    a.battlefield[static_cast<std::size_t>(At(a, duel::kProjBase + 7))].damage = 2;          // CR 704.5g
    a.battlefield[static_cast<std::size_t>(At(a, duel::kProjBase + 8))].temp_tough_bonus = -1; // CR 704.5f
    CHECK(SbaKillDeadCreatures(a, "test") == 2);
    const std::vector<duel::Msg> m = duel::Diff(a, g, duel::Channel::Full);
    CHECK(Kinds(m, duel::MsgKind::Destroy) == 1);
    CHECK(Kinds(m, duel::MsgKind::Dies) == 1);
    CHECK_FALSE(a.duel_leaves.empty());
    GameState b2 = NewSide();
    g = duel::Project(a, duel::Snapshot(b2));
    CHECK(a.duel_leaves.empty());

    // A goldfish state never records (no number reaches the projection base).
    GameState gf;
    Creature(gf, "Own Bear", 9, 2, 2);
    SacrificePermanentAt(gf, 0, At(gf, 9));
    CHECK(gf.duel_leaves.empty());
}
