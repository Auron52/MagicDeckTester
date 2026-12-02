// CONTROL-EFFECT INJECTION (core/ControlInject.h; docs/design/control-inject-harness.md): every effect kind, the
// grammar, the zone-change routes (dies / leave triggers, indestructible, umbra armor, hexproof), the counters'
// destinations (graveyard / hand / library top, flashback, a copy, "can't be countered"), the tax and life fields,
// and the `skip` round (an opponent's extra turn: TurnSeq does not advance, the goldfisher neither untaps nor draws,
// the opponent still takes its turn).
#include <doctest/doctest.h>
#include "core/OwnRound.h"

#include "ai/AIEngine.h"
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/GameEngine.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace {

void CiLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card CiCard(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

Permanent& CiPerm(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CiCard(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

Decklist CiForests()
{
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    return deck;
}

GameState CiFresh(int round = 3)
{
    CiLoadDb();
    GameState s = GoldFishRunner::SetupGame(CiForests(), 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = round;
    return s;
}

struct CiArm
{
    CiArm(const std::string& spec, const GameState& s, bool record = false)
    { ctrlinject::Install(ctrlinject::Parse(spec), record, "unit", 0, s); }
    ~CiArm() { ctrlinject::Clear(); }
};

int CiFind(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

bool CiIn(const std::vector<Card>& zone, int number)
{
    for (const Card& c : zone) { if (c.m_number == number) { return true; } }
    return false;
}

StackEntry CiSpell(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CiCard(name, number);
    e.controller_index = 0;
    return e;
}

} // namespace

TEST_CASE("ctrl_inject: the grammar, its aliases and its refusals")
{
    using namespace ctrlinject;
    const Spec sp = Parse("land:3:1; bigcrt:4; sweep:2; skip:5-6; exile_until:3:creature:0:ret=6; "
                          "tax:2-4:1:noncreature; life:3:5; counter_to_top:4:mv>=3; counter:2:name=Lightning Bolt; "
                          "discard:2:nonland:big; tap:3:land:all; counter_to_hand:3; bounce:4:creature:2");
    REQUIRE(sp.size() == 13);
    CHECK((sp[0].kind == Kind::Destroy && sp[0].cls == Class::Land && sp[0].sel == Sel::Index && sp[0].index == 1
           && sp[0].from == 3 && sp[0].to == 3));
    CHECK((sp[1].kind == Kind::Destroy && sp[1].cls == Class::Creature && sp[1].sel == Sel::Big));
    CHECK((sp[2].kind == Kind::Destroy && sp[2].cls == Class::Creature && sp[2].sel == Sel::All));
    CHECK((sp[3].kind == Kind::Skip && sp[3].from == 5 && sp[3].to == 6));
    CHECK((sp[4].kind == Kind::ExileUntil && sp[4].cls == Class::Creature && sp[4].index == 0 && sp[4].ret == 6));
    CHECK((sp[5].kind == Kind::Tax && sp[5].amount == 1 && sp[5].tax_class == TaxClass::Noncreature
           && sp[5].from == 2 && sp[5].to == 4));
    CHECK((sp[6].kind == Kind::Life && sp[6].amount == 5));
    CHECK((sp[7].kind == Kind::CounterToTop && sp[7].sel == Sel::MvAtLeast && sp[7].mv == 3));
    CHECK((sp[8].kind == Kind::Counter && sp[8].sel == Sel::Name && sp[8].name == "Lightning Bolt"));
    CHECK((sp[9].kind == Kind::Discard && sp[9].cls == Class::Nonland && sp[9].sel == Sel::Big));
    CHECK((sp[10].kind == Kind::Tap && sp[10].cls == Class::Land && sp[10].sel == Sel::All));
    CHECK((sp[11].kind == Kind::CounterToHand && sp[11].sel == Sel::Index && sp[11].index == 0));
    CHECK((sp[12].kind == Kind::Bounce && sp[12].cls == Class::Creature && sp[12].index == 2));
    CHECK(Parse("").empty());
    CHECK_THROWS(Parse("blah:3"));
    CHECK_THROWS(Parse("exile_until:3:creature:0"));        // no return round
    CHECK_THROWS(Parse("exile_until:3-5:creature:0:ret=5")); // return inside its own range
    CHECK_THROWS(Parse("counter:3:big"));                   // the round's later spells are unknown
    CHECK_THROWS(Parse("skip:0"));
    CHECK_THROWS(Parse("skip:3:1"));
    CHECK_THROWS(Parse("tax:3"));
    CHECK_THROWS(Parse("land:4-3"));
    CHECK_THROWS(Parse("destroy:3:creature:wat"));
}

TEST_CASE("ctrl_inject: destroy goes through the dies cascade -- persist returns Kitchen Finks; indestructible stays")
{
    GameState s = CiFresh();
    CiPerm(s, "Forest", 1);
    CiPerm(s, "Kitchen Finks", 2);
    CiPerm(s, "Slippery Bogle", 3);
    CiPerm(s, "Ulamog, the Ceaseless Hunger", 4);
    const int life0 = s.players[0].life;
    {
        CiArm arm("creature:3:0", s);   // targeted: the hexproof Bogle is no candidate, so index 0 = Finks
        const ctrlinject::RoundStart rs = ctrlinject::OnRoundStart(s);
        CHECK(rs.changed);
        CHECK_FALSE(rs.skip);
    }
    const int fi = CiFind(s, 2);
    REQUIRE(fi >= 0);                                            // persist: it died and came back
    CHECK(MinusCountersOn(s.battlefield[static_cast<std::size_t>(fi)]) == 1);
    CHECK(s.players[0].life == life0 + 2);                       // ...and its ETB fired again
    {
        // The persisted Finks re-entered at the end of the battlefield, so the targetable creatures are now
        // [Ulamog, Finks] and index 1 is Finks again.
        CiArm arm("creature:3:1", s);
        ctrlinject::OnRoundStart(s);
    }
    // It already carries a -1/-1 counter, so persist does not return it this time.
    CHECK(CiFind(s, 2) < 0);
    CHECK(CiIn(s.players[0].graveyard, 2));
    {
        CiArm arm("sweep:3", s);        // untargeted: the Bogle dies, Ulamog is indestructible
        ctrlinject::OnRoundStart(s);
    }
    CHECK(CiFind(s, 3) < 0);
    CHECK(CiIn(s.players[0].graveyard, 3));
    CHECK(CiFind(s, 4) >= 0);
    CHECK(CiFind(s, 1) >= 0);
}

TEST_CASE("ctrl_inject: umbra armor destroys the Aura instead (CR 702.89a)")
{
    GameState s = CiFresh();
    CiPerm(s, "Slippery Bogle", 3);
    Permanent& u = CiPerm(s, "Hyena Umbra", 5);
    u.aura_attached_to = 3;
    {
        CiArm arm("sweep:3", s);
        ctrlinject::OnRoundStart(s);
    }
    CHECK(CiFind(s, 3) >= 0);
    CHECK(CiFind(s, 5) < 0);
    CHECK(CiIn(s.players[0].graveyard, 5));
}

TEST_CASE("ctrl_inject: exile_until returns the card as a new object at its round; a token never returns")
{
    GameState s = CiFresh(3);
    CiPerm(s, "Llanowar Elves", 10).tapped = true;
    Permanent& tok = CiPerm(s, "Llanowar Elves", 11);
    tok.is_token = true;
    CiArm arm("exile_until:3:creature:all:ret=5", s);
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 10) < 0);
    CHECK(CiFind(s, 11) < 0);
    CHECK(CiIn(s.exile, 10));
    CHECK_FALSE(CiIn(s.exile, 11));
    CHECK(ctrlinject::BenefitPending(s));
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 10) < 0);
    s.turn_number = 5;
    const ctrlinject::RoundStart rs = ctrlinject::OnRoundStart(s);
    CHECK(rs.changed);
    const int bi = CiFind(s, 10);
    REQUIRE(bi >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(bi)].entered_this_turn);   // a new object (the untap clears it)
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(bi)].tapped);        // ...untapped, not the old object
    CHECK_FALSE(CiIn(s.exile, 10));
    CHECK(CiFind(s, 11) < 0);
    CHECK_FALSE(ctrlinject::BenefitPending(s));
}

TEST_CASE("ctrl_inject: bounce, tap, discard and life")
{
    GameState s = CiFresh(3);
    CiPerm(s, "Forest", 1);
    CiPerm(s, "Forest", 2);
    CiPerm(s, "Llanowar Elves", 10);
    s.players[0].hand = { CiCard("Lightning Bolt", 20), CiCard("Mountain", 21), CiCard("Light Up the Stage", 22) };
    const int opp0 = s.Opponent().life;
    {
        CiArm arm("bounce:3:creature:0; bigdisc:3; life:3:4", s);
        CHECK(ctrlinject::OnRoundStart(s).changed);
    }
    CHECK(CiFind(s, 10) < 0);
    CHECK(CiIn(s.players[0].hand, 10));
    CHECK(CiIn(s.players[0].graveyard, 22));   // the highest mana value nonland: Light Up the Stage (MV 3)
    CHECK_FALSE(CiIn(s.players[0].hand, 22));
    CHECK(s.Opponent().life == opp0 + 4);
    {
        CiArm arm("discard:3:name=Lightning Bolt; tap:3:land:1", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiIn(s.players[0].graveyard, 20));
        CHECK(ctrlinject::OnAfterUntap(s));
        CHECK_FALSE(ctrlinject::OnAfterUntap(s));   // once per round
    }
    CHECK_FALSE(s.battlefield[static_cast<std::size_t>(CiFind(s, 1))].tapped);
    CHECK(s.battlefield[static_cast<std::size_t>(CiFind(s, 2))].tapped);
}

TEST_CASE("ctrl_inject: tax -- every class sums, priced through EffectiveSpellCost, ends after its last round")
{
    GameState s = CiFresh(3);
    const CardDefinition* bolt = CardDatabase::Instance().Lookup("Lightning Bolt");
    const CardDefinition* elves = CardDatabase::Instance().Lookup("Llanowar Elves");
    REQUIRE(bolt != nullptr);
    REQUIRE(elves != nullptr);
    const int bolt0 = EffectiveSpellCost(*bolt, s).ManaValue();
    const int elves0 = EffectiveSpellCost(*elves, s).ManaValue();
    CiArm arm("tax:3-4:2:noncreature; tax:3:1", s);
    ctrlinject::OnRoundStart(s);
    CHECK(EffectiveSpellCost(*bolt, s).ManaValue() == bolt0 + 3);
    CHECK(EffectiveSpellCost(*elves, s).ManaValue() == elves0 + 1);
    CHECK(ctrlinject::BenefitPending(s));
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);
    CHECK(EffectiveSpellCost(*bolt, s).ManaValue() == bolt0 + 2);
    CHECK(EffectiveSpellCost(*elves, s).ManaValue() == elves0);
    s.turn_number = 5;
    CHECK(ctrlinject::OnRoundStart(s).changed);
    CHECK(EffectiveSpellCost(*bolt, s).ManaValue() == bolt0);
    CHECK(s.ctrl_tax_all == 0);
    CHECK(s.ctrl_tax_split == 0);
    CHECK_FALSE(ctrlinject::BenefitPending(s));
}

TEST_CASE("ctrl_inject: counters -- by index, mv>= and name; graveyard, hand, library top")
{
    GameState s = CiFresh(3);
    {
        CiArm arm("counter:3:1", s);   // the SECOND spell to reach resolution this round
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 30)));
        CHECK(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 31)));
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 32)));
        CHECK(CiIn(s.players[0].graveyard, 31));
        CHECK_FALSE(CiIn(s.players[0].graveyard, 30));
    }
    {
        CiArm arm("counter_to_hand:3:mv>=3", s);
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 33)));
        CHECK(ctrlinject::OnSpellResolving(s, CiSpell("Light Up the Stage", 34)));
        CHECK(CiIn(s.players[0].hand, 34));
    }
    {
        CiArm arm("counter_to_top:3:name=Lightning Bolt", s);
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Light Up the Stage", 35)));
        CHECK(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 36)));
        REQUIRE(s.players[0].library.size() > 0);
        CHECK(s.players[0].library.RawAt(0).m_number == 36);
        CHECK(s.players[0].library.KnownAt(0));
    }
    {
        CiArm arm("counter:4", s);     // another round: nothing this round
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 37)));
    }
    {
        CiArm arm("counter:3", s);     // an ability is never a candidate, nor a spell of the other player
        StackEntry ab = CiSpell("Lightning Bolt", 38);
        ab.type = StackEntry::EntryType::Triggered;
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, ab));
        StackEntry theirs = CiSpell("Lightning Bolt", 39);
        theirs.controller_index = 1;
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, theirs));
        CHECK(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 40)));
    }
}

TEST_CASE("ctrl_inject: a countered flashback spell is exiled, a copy ceases to exist, an uncounterable spell resolves")
{
    GameState s = CiFresh(3);
    {
        CiArm arm("counter_to_hand:3:0", s);
        StackEntry fb = CiSpell("Faithless Looting", 50);
        fb.cast_with_flashback = true;
        CHECK(ctrlinject::OnSpellResolving(s, fb));
        CHECK(CiIn(s.exile, 50));                     // CR 702.34a beats Remand's "to hand"
        CHECK_FALSE(CiIn(s.players[0].hand, 50));
    }
    {
        CiArm arm("counter:3:0", s);
        StackEntry cp = CiSpell("Lightning Bolt", 51);
        cp.is_copy = true;
        CHECK(ctrlinject::OnSpellResolving(s, cp));
        CHECK_FALSE(CiIn(s.players[0].graveyard, 51));
        CHECK_FALSE(CiIn(s.exile, 51));
    }
    {
        CiArm arm("counter:3:0", s);                  // an index counter is spent on the uncounterable spell
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Niv-Mizzet, Parun", 52)));
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 53)));
    }
    {
        CiArm arm("counter:3:mv>=1", s);              // a policy counter waits for the next legal spell
        CHECK_FALSE(ctrlinject::OnSpellResolving(s, CiSpell("Niv-Mizzet, Parun", 54)));
        CHECK(ctrlinject::OnSpellResolving(s, CiSpell("Lightning Bolt", 55)));
    }
}

TEST_CASE("ctrl_inject: skip -- the round advances, TurnSeq does not; no untap, no draw; the opponent's turn happens")
{
    GameState s = CiFresh(2);
    s.on_the_play = true;
    CiPerm(s, "Forest", 1).tapped = true;
    StagedCard sc;
    sc.card = CiCard("Lightning Bolt", 60);
    sc.expiry_turn = s.TurnSeq() + 1;             // Light Up the Stage cast this turn: "until the end of your NEXT turn"
    s.players[0].staged_cards.push_back(sc);
    // The opponent's creature scheduled for round 3 still arrives in the skipped round (its side of the round).
    static const std::vector<OpponentSpawn> spawns = { OpponentSpawn{ 3, 4, 4 } };
    s.opponent_spawns = &spawns;
    CiPerm(s, "Forest", 2, /*controller=*/1);   // an opponent land (the spawn land requirement, if armed)
    const int seq0 = s.TurnSeq();
    const std::size_t hand0 = s.players[0].hand.size();
    const std::size_t lib0 = s.players[0].library.size();
    const std::size_t opp_lib0 = s.players[1].library.size();
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    {
        CiArm arm("skip:3", s);
        MtgTestSeam::GeRunTurn(engine, s);
    }
    CHECK(s.turn_number == 3);
    CHECK(static_cast<int>(s.ctrl_skipped_turns) == 1);
    CHECK(s.TurnSeq() == seq0);
    CHECK(OwnRound(s) == 2);   // the heuristics' clock: the round advanced, the goldfisher's own round did not
    CHECK(s.battlefield[static_cast<std::size_t>(CiFind(s, 1))].tapped);   // no untap step
    CHECK(s.players[0].hand.size() == hand0);                              // no draw step
    CHECK(s.players[0].library.size() == lib0);
    int opp_creatures = 0;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == 1 && p.card.IsCreature()) { ++opp_creatures; } }
    CHECK(opp_creatures == 1);
    if (opp_lib0 > 0) { CHECK(s.players[1].library.size() == opp_lib0 - 1); }   // its turn: its notional draw
    GameState next = s;
    next.AdvanceTurnCounter();
    CHECK(next.turn_number == 4);
    CHECK(next.TurnSeq() == seq0 + 1);
    CHECK(OwnRound(next) == 3);   // its next turn is valued as the unskipped game's round 3
    CHECK(sc.expiry_turn >= next.TurnSeq());   // the staged card is still playable on the goldfisher's NEXT turn

    // Control arm: the same turn unarmed untaps, draws and advances TurnSeq.
    GameState u = CiFresh(2);
    u.on_the_play = true;
    CiPerm(u, "Forest", 1).tapped = true;
    const int useq0 = u.TurnSeq();
    const std::size_t ulib0 = u.players[0].library.size();
    MtgTestSeam::GeRunTurn(engine, u);
    CHECK(u.turn_number == 3);
    CHECK(u.TurnSeq() == useq0 + 1);
    CHECK(u.ctrl_skipped_turns == 0);
    CHECK(OwnRound(u) == u.turn_number);   // no skip: the heuristics' clock IS the round (byte-identical)
    CHECK(u.players[0].library.size() == ulib0 - 1);
}

TEST_CASE("ctrl_inject: the record sees the opponent's own turns -- their life change and a kill there")
{
    // Mogis, God of Slaughter deals 2 at each opponent upkeep (no creature to sacrifice): the passive opponent's
    // own turn moves its life, which the analytic skip check must read as an opponent-turn effect, not a search
    // difference. A skipped round is all opponent turn.
    AIEngine ai(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine engine(ai);
    {
        GameState s = CiFresh(2);
        s.on_the_play = true;
        s.deck_has_turn_gods = true;
        s.dmg_events_armed = true;   // the damage-event deck gate a real Gods game arms
        CiPerm(s, "Mogis, God of Slaughter", 5);
        const int life0 = s.players[1].life;
        CiArm arm("skip:3", s, /*record=*/true);
        MtgTestSeam::GeRunTurn(engine, s);
        CHECK(s.players[1].life == life0 - 2);
        CHECK(ctrlinject::OppTurnLife(3) == -2);
        CHECK_FALSE(ctrlinject::KillOnOppTurn());
    }
    {
        GameState s = CiFresh(2);
        s.on_the_play = true;
        s.deck_has_turn_gods = true;
        s.dmg_events_armed = true;   // the damage-event deck gate a real Gods game arms
        CiPerm(s, "Mogis, God of Slaughter", 5);
        s.players[1].life = 2;
        CiArm arm("skip:3", s, /*record=*/true);
        MtgTestSeam::GeRunTurn(engine, s);
        CHECK(s.players[1].life <= 0);
        CHECK(ctrlinject::KillOnOppTurn());   // the opponent lost during its own turn of round 3
    }
    {
        // Recording alone (no effect) sees it too: the baseline's regular opponent turn.
        GameState s = CiFresh(2);
        s.on_the_play = true;
        s.deck_has_turn_gods = true;
        s.dmg_events_armed = true;   // the damage-event deck gate a real Gods game arms
        CiPerm(s, "Mogis, God of Slaughter", 5);
        CiArm arm("", s, /*record=*/true);
        MtgTestSeam::GeRunTurn(engine, s);
        CHECK(ctrlinject::OppTurnLife(3) == -2);
    }
}

// ---- S10 / S11 / S9 (USER 11-28): the beginning-of-combat point, the zero_toughness lock, the `wave` ----------------
namespace {
int CiLibTotal(const GameState& s) { return static_cast<int>(s.players[0].library.size() + s.players[1].library.size()); }
bool CiPlayLand(GameState& s, const std::string& name, int number)
{
    s.players[0].hand.push_back(CiCard(name, number));
    s.players[0].lands_played_this_turn = 0;
    LandPlayOptions o;
    return PlayLandFromHand(s, s.players[0].hand.size() - 1, *CardDatabase::Instance().Lookup(name), o);
}
} // namespace

TEST_CASE("ctrl_inject: grammar of at=, zero_toughness and wave")
{
    const ctrlinject::Spec sp = ctrlinject::Parse(
        "exile:3-15:creature:all:at=start+combat;zero_toughness:3-15;zero_toughness:4:perm:mv<=0;"
        "wave:5;wave:6:counters=inf:ret=9;wave:7:counters=3:policy=reserve1");
    REQUIRE(sp.size() == 6);
    CHECK(sp[0].at_start);
    CHECK(sp[0].at_combat);
    CHECK(sp[1].kind == ctrlinject::Kind::ZeroToughness);
    CHECK(sp[1].cls == ctrlinject::Class::Land);
    CHECK(sp[1].mv_max == -1);
    CHECK(sp[2].cls == ctrlinject::Class::Perm);
    CHECK(sp[2].mv_max == 0);
    CHECK(sp[3].kind == ctrlinject::Kind::Wave);
    CHECK(sp[3].counters == 5);
    CHECK(sp[3].policy == ctrlinject::WavePolicy::Greedy);
    CHECK(sp[4].counters == -1);
    CHECK(sp[4].ret == 9);
    CHECK(sp[5].counters == 3);
    CHECK(sp[5].policy == ctrlinject::WavePolicy::Reserve1);
    CHECK(ctrlinject::Parse("exile:3:creature:0:at=combat")[0].at_start == false);
    CHECK_THROWS(ctrlinject::Parse("tap:3:land:0:at=combat"));
    CHECK_THROWS(ctrlinject::Parse("zero_toughness:3:land:0"));
    CHECK_THROWS(ctrlinject::Parse("wave:3-5"));
    CHECK_THROWS(ctrlinject::Parse("wave:3:policy=hold"));
    CHECK_THROWS(ctrlinject::Parse("wave:3:ret=3"));
}

TEST_CASE("ctrl_inject S10: a haste creature cast in a looped round is exiled at the beginning of combat; its ETB resolved")
{
    GameState s = CiFresh(3);
    CiArm arm("exile:3:creature:all:at=start+combat", s);
    ctrlinject::OnRoundStart(s);
    const int life0 = s.Opponent().life;
    PutCardOntoBattlefield(s, 0, CiCard("Keldon Champion", 20), "unit", 0, false, 0);
    CHECK(s.Opponent().life == life0 - 3);                       // its ETB (3 damage to target player) resolved
    const int bi = CiFind(s, 20);
    REQUIRE(bi >= 0);
    CHECK(CanAttackFull(s.battlefield[static_cast<std::size_t>(bi)], s.battlefield, 0));   // haste: it could attack
    CHECK(ctrlinject::OnBeginCombat(s));
    CHECK(CiFind(s, 20) < 0);
    CHECK(CiIn(s.exile, 20));
    // A start-only effect does nothing at combat.
    CiArm arm2("exile:3:creature:all", s);
    PutCardOntoBattlefield(s, 0, CiCard("Keldon Champion", 21), "unit", 0, false, 0);
    CHECK_FALSE(ctrlinject::OnBeginCombat(s));
    CHECK(CiFind(s, 21) >= 0);
}

TEST_CASE("ctrl_inject S11: zero_toughness -- a land dies as it enters, a fetch is never cracked, indestructible dies, landfall triggers")
{
    GameState s = CiFresh(3);
    Permanent& f = CiPerm(s, "Forest", 1);
    f.card.AddKeyword(Keyword::Indestructible);                  // not destroy: indestructible does not save it
    CiPerm(s, "Ruin Crab", 2);
    CiPerm(s, "Llanowar Elves", 3);
    s.deck_has_landfall = true;                                  // SetupGame derives it from the deck; this one has no landfall card
    CiArm arm("zero_toughness:3-5", s);
    const ctrlinject::RoundStart rs = ctrlinject::OnRoundStart(s);
    CHECK(rs.changed);
    CHECK(CiFind(s, 1) < 0);
    CHECK(CiIn(s.players[0].graveyard, 1));
    CHECK(CiFind(s, 2) >= 0);                                    // the lock's class is `land`
    CHECK(CiFind(s, 3) >= 0);
    // A land played into the lock: it entered (Ruin Crab's landfall mills three) and died before it could tap.
    const int lib0 = CiLibTotal(s);
    REQUIRE(CiPlayLand(s, "Forest", 10));
    CHECK(CiFind(s, 10) < 0);
    CHECK(CiIn(s.players[0].graveyard, 10));
    CHECK(CiLibTotal(s) == lib0 - 3);
    CHECK(s.players[0].lands_played_this_turn == 1);
    // A fetchland: it dies; nothing is fetched (no land enters, the library is not searched).
    const int lib1 = CiLibTotal(s);
    REQUIRE(CiPlayLand(s, "Wooded Foothills", 11));
    CHECK(CiFind(s, 11) < 0);
    CHECK(CiIn(s.players[0].graveyard, 11));
    int lands = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand()) { ++lands; } }
    CHECK(lands == 0);
    CHECK(CiLibTotal(s) == lib1 - 3);                            // only Ruin Crab's mill (one landfall)
    CHECK(ctrlinject::BenefitPending(s));                        // the lock ends at round 5
    s.turn_number = 6;
    ctrlinject::OnRoundStart(s);
    CHECK(s.ctrl_zt == 0);
    REQUIRE(CiPlayLand(s, "Forest", 12));
    CHECK(CiFind(s, 12) >= 0);                                   // after the lock a land stays
}

TEST_CASE("ctrl_inject S11: zero_toughness perm:mv<=0 also kills a mana-value-0 token")
{
    GameState s = CiFresh(3);
    Permanent& t = CiPerm(s, "0/1 Eldrazi Spawn Token", 5);
    t.is_token = true;
    CiPerm(s, "Llanowar Elves", 6);
    CiPerm(s, "Forest", 7);
    CiArm arm("zero_toughness:3:perm:mv<=0", s);
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 5) < 0);
    CHECK(CiFind(s, 7) < 0);
    CHECK(CiFind(s, 6) >= 0);
}

TEST_CASE("ctrl_inject S9: a wave exiles a haste creature before it attacks; out of counters it is sacrificed and all return")
{
    GameState s = CiFresh(3);
    CiPerm(s, "Llanowar Elves", 10);
    Permanent& tok = CiPerm(s, "Llanowar Elves", 11);
    tok.is_token = true;
    CiArm arm("wave:3:counters=3", s);
    ctrlinject::OnRoundStart(s);                                 // enters with 3; the start point exiles both
    CHECK(CiFind(s, 10) < 0);
    CHECK(CiFind(s, 11) < 0);
    CHECK(CiIn(s.exile, 10));
    CHECK_FALSE(CiIn(s.exile, 11));                              // a token ceases to exist
    PutCardOntoBattlefield(s, 0, CiCard("Keldon Champion", 20), "unit", 0, false, 0);
    CHECK(ctrlinject::OnBeginCombat(s));                         // the last counter: the haste creature
    CHECK(CiFind(s, 20) < 0);
    CHECK(CiIn(s.exile, 20));
    PutCardOntoBattlefield(s, 0, CiCard("Keldon Champion", 21), "unit", 0, false, 0);
    CHECK_FALSE(ctrlinject::OnBeginCombat(s));                   // no counter left
    CHECK(CiFind(s, 21) >= 0);
    CHECK(ctrlinject::BenefitPending(s));
    const int life0 = s.Opponent().life;
    s.turn_number = 4;
    ctrlinject::OnRoundStart(s);                                 // the control upkeep: no counter -> sacrificed
    const int e10 = CiFind(s, 10);
    const int e20 = CiFind(s, 20);
    REQUIRE(e10 >= 0);
    REQUIRE(e20 >= 0);
    CHECK(s.battlefield[static_cast<std::size_t>(e10)].entered_this_turn);   // new objects
    CHECK(s.Opponent().life == life0 - 3);                       // Keldon Champion's ETB fires again
    CHECK(CiFind(s, 11) < 0);                                    // the token does not return
    CHECK_FALSE(CiIn(s.exile, 10));
    CHECK_FALSE(ctrlinject::BenefitPending(s));
}

TEST_CASE("ctrl_inject S9: wave policies, upkeep counters, ret= and targeting")
{
    GameState s = CiFresh(3);
    CiPerm(s, "Llanowar Elves", 10);
    CiPerm(s, "Keldon Champion", 11);
    CiPerm(s, "Slippery Bogle", 12);                             // hexproof: never a target
    {
        CiArm arm("wave:3:counters=2:policy=reserve1", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 11) < 0);                                // the largest power first
        CHECK(CiFind(s, 10) >= 0);                               // the last counter is held
        CHECK(CiFind(s, 12) >= 0);
        s.turn_number = 4;
        ctrlinject::OnRoundStart(s);                             // upkeep: 1 -> 0, the Wave stays
        CHECK(CiFind(s, 11) < 0);
        s.turn_number = 5;
        ctrlinject::OnRoundStart(s);                             // no counter: sacrificed, Champion back
        CHECK(CiFind(s, 11) >= 0);
    }
    s.turn_number = 3;
    {
        CiArm arm("wave:3:policy=biggest:ret=4", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 11) < 0);                                // one exile per point: the largest
        CHECK(CiFind(s, 10) >= 0);
        CHECK(ctrlinject::OnBeginCombat(s));                     // the combat point: the Elves could attack
        CHECK(CiFind(s, 10) < 0);
        CHECK(CiFind(s, 12) >= 0);
        s.turn_number = 4;
        ctrlinject::OnRoundStart(s);                             // ret=4: the real game's Wave left; both return
        CHECK(CiFind(s, 11) >= 0);
        CHECK(CiFind(s, 10) >= 0);
    }
}

// ---- the Wave's threat ranking and the targeted loop (USER 11-29 S9 policy rule; USER 12-02 re-ranking) -----------
namespace {
Permanent& CiFresh0(GameState& s, const std::string& name, int number)   // entered this turn (summoning sick)
{
    Permanent& p = CiPerm(s, name, number);
    p.entered_this_turn = true;
    return p;
}
int CiGoblinTokens(GameState& s, int n)   // definition-less 1/1 Goblin tokens, controlled since the turn began
{
    for (int i = 0; i < n; ++i) { CreateToken(s, 0, 1, 1, { "Goblin" }, "R", {}); }
    int made = 0;
    for (Permanent& p : s.battlefield) { if (p.is_token) { p.entered_this_turn = false; ++made; } }
    return made;
}
int CiOnBoard(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}
} // namespace

TEST_CASE("ctrl_inject S9 rank: the haste granter goes first, and the Wave re-ranks after every exile")
{
    // Breaching's turn 3 (stage-2 report 14.7): Maelstrom Wanderer grants haste to two Annoyed Altisaurs; Boarding
    // Party has its own. Ranked by power ONCE, reserve2's three counters went to Wanderer and both Altisaurs -- which
    // cannot attack once Wanderer is gone -- and Boarding Party attacked. Re-ranked: Wanderer (it prevents 7 + 6 + 6),
    // then Boarding Party; the Altisaurs then prevent nothing and keep the counters.
    GameState s = CiFresh(3);
    CiArm arm("wave:3:policy=reserve2", s);
    ctrlinject::OnRoundStart(s);                                  // empty board: nothing at the start point
    CiFresh0(s, "Annoyed Altisaur", 21);
    CiFresh0(s, "Annoyed Altisaur", 22);
    CiFresh0(s, "Maelstrom Wanderer", 20);
    CiFresh0(s, "Boarding Party", 23);
    REQUIRE(CanAttackFull(s.battlefield[static_cast<std::size_t>(CiFind(s, 21))], s.battlefield, 0));
    CHECK(ctrlinject::OnBeginCombat(s));
    CHECK(CiFind(s, 20) < 0);
    CHECK(CiFind(s, 23) < 0);
    CHECK(CiFind(s, 21) >= 0);
    CHECK(CiFind(s, 22) >= 0);
    CHECK_FALSE(CanAttackFull(s.battlefield[static_cast<std::size_t>(CiFind(s, 21))], s.battlefield, 0));
    // Two counters were spent, three are left: a third creature with haste is still affordable (reserve2: 3 - 2 = 1).
    CiFresh0(s, "Keldon Champion", 24);
    CHECK(ctrlinject::OnBeginCombat(s));
    CHECK(CiFind(s, 24) < 0);
    CiFresh0(s, "Keldon Champion", 25);
    CHECK_FALSE(ctrlinject::OnBeginCombat(s));                    // two left = the reserve: held (not lethal)
    CHECK(CiFind(s, 25) >= 0);
}

TEST_CASE("ctrl_inject S9 rank: a lord is credited with what it gives the others")
{
    // Goblin King (2/2, other Goblins +1/+1) over five Goblin tokens prevents 2 + 5 = 7; the Altisaur only its own 6.
    GameState s = CiFresh(3);
    CiPerm(s, "Goblin King", 30);
    CiPerm(s, "Annoyed Altisaur", 31);
    REQUIRE(CiGoblinTokens(s, 5) == 5);
    CiArm arm("wave:3:counters=3:policy=reserve2", s);            // one counter to spend
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 30) < 0);
    CHECK(CiFind(s, 31) >= 0);
    CHECK(CiOnBoard(s, "Goblin King") == 0);
}

TEST_CASE("ctrl_inject S9 rank: a holding policy breaks its reserve only to stop lethal")
{
    // USER 11-29: "The only exception would be to prevent lethal." Three 3-power hasty attackers: at 20 life reserve2's
    // one spendable counter takes one; at 5 life it keeps going (9 >= 5, then 6 >= 5) and stops once 3 < 5.
    for (const int life : { 20, 5 })
    {
        GameState s = CiFresh(3);
        s.players[1].life = life;
        CiPerm(s, "Keldon Champion", 40);
        CiPerm(s, "Keldon Champion", 41);
        CiPerm(s, "Keldon Champion", 42);
        CiArm arm("wave:3:counters=3:policy=reserve2", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiOnBoard(s, "Keldon Champion") == (life == 20 ? 2 : 1));
    }
    // biggest (one exile per point) follows the same exception.
    GameState s = CiFresh(3);
    s.players[1].life = 5;
    CiPerm(s, "Keldon Champion", 40);
    CiPerm(s, "Keldon Champion", 41);
    CiPerm(s, "Keldon Champion", 42);
    CiArm arm("wave:3:policy=biggest", s);
    ctrlinject::OnRoundStart(s);
    CHECK(CiOnBoard(s, "Keldon Champion") == 1);
}

TEST_CASE("ctrl_inject S9 rank: a vanilla 1/1 token is not worth a held counter; greedy and lethal still take it")
{
    // USER 11-29: "some creatures (1/1s with no abilities that are not pumped or buffed as an example) are typically
    // not worth the exile at all until Opalescence is online."
    {
        GameState s = CiFresh(3);
        REQUIRE(CiGoblinTokens(s, 2) == 2);
        CiPerm(s, "Llanowar Elves", 50);                          // a 1/1 CARD: its ability is real, never vanilla
        CiArm arm("wave:3:policy=reserve1", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiOnBoard(s, "Llanowar Elves") == 0);
        CHECK(CiGoblinTokens(s, 0) == 2);                         // both tokens held
    }
    {
        GameState s = CiFresh(3);
        REQUIRE(CiGoblinTokens(s, 2) == 2);
        CiArm arm("wave:3:policy=greedy", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiGoblinTokens(s, 0) == 0);                         // greedy: every candidate
    }
    {
        GameState s = CiFresh(3);
        s.players[1].life = 2;                                    // two 1/1s are lethal
        REQUIRE(CiGoblinTokens(s, 2) == 2);
        CiArm arm("wave:3:policy=reserve1", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiGoblinTokens(s, 0) == 1);                         // one exile stops lethal; the other is held
    }
    {
        GameState s = CiFresh(3);                                 // a buffed token is not vanilla
        CiPerm(s, "Goblin King", 30);
        REQUIRE(CiGoblinTokens(s, 1) == 1);
        CiArm arm("wave:3:counters=4:policy=reserve2", s);        // two to spend; the King prevents 2 + 1, first
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 30) < 0);
        CHECK(CiGoblinTokens(s, 0) == 1);                         // once the King is gone it is a vanilla 1/1: held
    }
}

TEST_CASE("ctrl_inject S10 loop: every legal Wave target -- hexproof, shroud and protection from everything stay; 0 power and summoning sick go")
{
    GameState s = CiFresh(3);
    CiPerm(s, "Slippery Bogle", 60);                              // hexproof (CR 702.11b)
    CiPerm(s, "Progenitus", 61);                                  // protection from everything (CR 702.16b)
    CiPerm(s, "Llanowar Elves", 62);
    Permanent& g = CiPerm(s, "Lightning Greaves", 63);            // equipped: shroud (CR 702.18a)
    g.equipped_to = 62;
    CiPerm(s, "Taunting Elf", 64);                                // 0 power: the loop takes it anyway
    CiFresh0(s, "Annoyed Altisaur", 65);                          // cannot attack this turn: taken anyway
    {
        const ctrlinject::Spec sp = ctrlinject::Parse("exile:3-15:creature:loop:at=start+combat:via=wave");
        CHECK(sp[0].loop);
        CHECK(sp[0].via_wave);
        CHECK(sp[0].sel == ctrlinject::Sel::All);
        CHECK_THROWS(ctrlinject::Parse("exile:3:perm:loop"));
        CHECK_THROWS(ctrlinject::Parse("exile:3:creature:loop:0"));
        CHECK_THROWS(ctrlinject::Parse("exile:3:creature:all:via=wave"));
        CHECK_THROWS(ctrlinject::Parse("destroy:3:creature:loop"));
    }
    CiArm arm("exile:3:creature:loop:at=start+combat", s);
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 60) >= 0);
    CHECK(CiFind(s, 61) >= 0);
    CHECK(CiFind(s, 62) >= 0);
    CHECK(CiFind(s, 64) < 0);
    CHECK(CiFind(s, 65) < 0);
    // The untargeted `all` still takes everything (a sweeper does not target).
    CiArm arm2("exile:3:creature:all", s);
    ctrlinject::OnRoundStart(s);
    CHECK(CiFind(s, 60) < 0);
    CHECK(CiFind(s, 61) < 0);
    CHECK(CiFind(s, 62) < 0);
}

TEST_CASE("ctrl_inject S10 loop via=wave: the replay's own Wave must be alive with a counter; it stops fading while looping")
{
    // Greedy empties a 2-counter Wave on round 3; it is sacrificed at the round-4 upkeep, so the loop never starts
    // (stage-2 S9 caveat: the loop used to start anyway) and both exiled creatures come back and stay.
    {
        GameState s = CiFresh(3);
        CiPerm(s, "Keldon Champion", 11);
        CiPerm(s, "Kitchen Finks", 12);
        CiArm arm("wave:3:counters=2;exile:4-6:creature:loop:at=start+combat:via=wave", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 11) < 0);
        CHECK(CiFind(s, 12) < 0);
        s.turn_number = 4;
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 11) >= 0);
        CHECK(CiFind(s, 12) >= 0);
        CHECK_FALSE(ctrlinject::OnBeginCombat(s));
    }
    // A Wave with counters left starts the loop: it exiles itself, its earlier exile comes back as a new object (its
    // ETB fires again: Keldon Champion's 3) and the loop exiles it for good with everything else it can target.
    {
        GameState s = CiFresh(3);
        CiPerm(s, "Keldon Champion", 11);
        CiArm arm("wave:3:policy=biggest;exile:4-6:creature:loop:at=start+combat:via=wave", s);
        ctrlinject::OnRoundStart(s);                              // biggest: Champion only (4 counters left)
        CHECK(CiFind(s, 11) < 0);
        CiPerm(s, "Kitchen Finks", 12);
        const int life0 = s.Opponent().life;
        s.turn_number = 4;
        ctrlinject::OnRoundStart(s);
        CHECK(s.Opponent().life == life0 - 3);
        CHECK(CiFind(s, 11) < 0);
        CHECK(CiFind(s, 12) < 0);
        CHECK(CiIn(s.exile, 11));
        CHECK_FALSE(ctrlinject::BenefitPending(s));               // exiled for good: nothing is due back
    }
    // Looping, the Wave does not fade: a 2-counter Wave loops rounds 4-6 and is still alive (fresh counters) at 7.
    {
        GameState s = CiFresh(3);
        CiArm arm("wave:3:counters=2:policy=biggest;exile:4-6:creature:loop:at=start+combat:via=wave", s);
        for (int r = 3; r <= 7; ++r) { s.turn_number = r; ctrlinject::OnRoundStart(s); }
        CiPerm(s, "Keldon Champion", 13);
        CHECK(ctrlinject::OnBeginCombat(s));                      // the Wave alone again, one exile per point
        CHECK(CiFind(s, 13) < 0);
    }
    // Without a `wave` in the spec the loop is a fresh Wave: it runs.
    {
        GameState s = CiFresh(4);
        CiPerm(s, "Keldon Champion", 11);
        CiArm arm("exile:4-6:creature:loop:at=start+combat:via=wave", s);
        ctrlinject::OnRoundStart(s);
        CHECK(CiFind(s, 11) < 0);
    }
}
