// DUEL WP7 (docs/design/duel-audit-round2.md G9: R2-25, R2-6, round 1's CL lifelink blockers and Elderscale floor):
// structured Life messages. The active side's REAL state records each life event that touches the other side (a damage
// to it, a gain by it, a damage dealt by one of its noncreature sources), the Life message carries the events, and the
// owner replays them through its own primitives (GainLife with Rhox Faithmender's doubling and the lifegain watchers,
// Tamanoa, Purity, Elderscale Wurm's floor). The drains the replay causes (Vito, Dina) go back to the sender as Apply's
// reply in the same exchange.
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

const duel::Msg* LifeMsg(const std::vector<duel::Msg>& m)
{
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Life) { return &x; } }
    return nullptr;
}

// PD's lifegain engine: Manabarbs, Tamanoa, Rhox Faithmender, Vito. Armed as PD's own deck stamp arms it.
GameState PdBoard()
{
    GameState pd = Fresh();
    pd.dmg_events_armed = true;
    Real(pd, "Manabarbs", 10);
    Real(pd, "Tamanoa", 11);
    Real(pd, "Rhox Faithmender", 12);
    Real(pd, "Vito, Thorn of the Dusk Rose", 13);
    return pd;
}
}  // namespace

TEST_CASE("Duel WP7 (R2-25): EE taps 5 lands under PD's Manabarbs with Tamanoa + Rhox + Vito: EE loses 15, PD gains 10")
{
    LoadCards();
    GameState pd = PdBoard();
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    duel::ArmCrossSide(ee, { CardOf("Manabarbs", 10) });
    REQUIRE(ee.dmg_events_armed);
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        for (int k = 0; k < 5; ++k) { Real(ee, "Forest", 30 + k); }
        for (int k = 0; k < 5; ++k)
        {
            Permanent& land = ee.battlefield[static_cast<std::size_t>(Find(ee, 30 + k))];
            land.tapped = true;
            dmgev::ArmedManaTap(ee, 0, land, 0);
        }
        dmgev::FlushDamageEvents(ee);
        CHECK(ee.players[0].life == 15);   // five Manabarbs events: the damage is dealt in EE's own state
        CHECK(ee.players[1].life == 20);   // PD's Tamanoa is a def-absent projection here: nothing gained in EE's state
        const std::vector<DuelLifeEv> ev_ee = duel::RealLifeEvents(ee.duel_life);   // S10FIX-RULES: order markers stripped
        REQUIRE(ev_ee.size() == 5);
        for (const DuelLifeEv& e : ev_ee) { CHECK(e.kind == DuelLifeEv::SourceDealt); CHECK(e.amount == 1); }
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    const duel::Msg* life = LifeMsg(m);
    REQUIRE(life != nullptr);
    CHECK(life->amount == 0);
    CHECK(life->life_ev.size() == 5);
    CHECK(life->src_life == 15);
    std::vector<duel::Msg> reply;
    std::vector<std::string> log;
    CHECK(duel::Apply(pd, m, &log, &reply));
    // Each event: Tamanoa gains 1, Faithmender doubles it to 2, Vito drains EE 2.
    CHECK(pd.players[0].life == 30);
    CHECK(pd.players[1].life == 5);
    const duel::Msg* back = LifeMsg(reply);
    REQUIRE(back != nullptr);
    CHECK(back->amount == -10);
    CHECK(back->life_ev.empty());   // a drain is a plain loss: nothing for EE to replay
    CHECK(duel::Apply(ee, reply));
    CHECK(ee.players[0].life == 5);    // 5 damage + 10 drained: the hand-computed total
    CHECK(pd.duel_life.empty());
}

TEST_CASE("Duel WP7 (R2-25 / round 1 CL): a lifelink blocker's gain on EE's turn is doubled by Rhox and drains via Vito")
{
    LoadCards();
    GameState pd = PdBoard();
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    const int rhox = Find(ee, duel::kProjBase + 12);
    REQUIRE(rhox >= 0);
    CHECK(CreatureHasLifelink(ee.battlefield[static_cast<std::size_t>(rhox)], ee));   // the projection keeps lifelink
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        // Rhox (1/5 lifelink) blocks an EE attacker: the blockers' lifelink site (Combat.cpp FinishBlockStep).
        OpponentGainsLife(ee, 0, 1, "lifelink");
        CHECK(ee.players[1].life == 21);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    const duel::Msg* life = LifeMsg(m);
    REQUIRE(life != nullptr);
    REQUIRE(life->life_ev.size() == 1);
    CHECK(life->life_ev[0].kind == DuelLifeEv::Gain);
    std::vector<duel::Msg> reply;
    duel::Apply(pd, m, nullptr, &reply);
    CHECK(pd.players[0].life == 22);   // doubled
    REQUIRE(LifeMsg(reply) != nullptr);
    CHECK(LifeMsg(reply)->amount == -2);
    duel::Apply(ee, reply);
    CHECK(ee.players[0].life == 18);
}

TEST_CASE("Duel WP7 (round 1 CL): a CL blocker's lifelink gain grows Ajani's Pridemate in CL's own state")
{
    LoadCards();
    GameState cl = Fresh();
    Real(cl, "Ajani's Pridemate", 20);
    Real(cl, "Ocelot Pride", 21);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(cl));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        OpponentGainsLife(ee, 0, 1, "lifelink");
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    std::vector<duel::Msg> reply;
    duel::Apply(cl, m, nullptr, &reply);
    CHECK(cl.players[0].life == 21);
    CHECK(PlusCountersOn(cl.battlefield[static_cast<std::size_t>(Find(cl, 20))]) == 1);
    CHECK(reply.empty());
}

TEST_CASE("Duel WP7 (round 1 STO): Elderscale Wurm's floor holds STO at 7 against EE's combat damage")
{
    LoadCards();
    GameState sto = Fresh();
    sto.players[0].life = 12;
    Real(sto, "Elderscale Wurm", 40);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(sto));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        ee.players[1].life -= 10;
        ee.MarkPlayerDealtDamage(1, 10, /*combat=*/true);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    REQUIRE(duel::HasLifeEvents(m));
    duel::Apply(sto, m);
    CHECK(sto.players[0].life == 7);
    // At exactly 7 the floor still holds ("as long as you have 7 or more life"): 3 more damage leaves STO at 7.
    auto hit = [&](int n)
    {
        GameState ee2 = Fresh();
        const duel::Given g2 = duel::Project(ee2, duel::Snapshot(sto));
        {
            duel::DuelLifeScope rec(ee2);
            ee2.players[1].life -= n;
            ee2.MarkPlayerDealtDamage(1, n, true);
            m = duel::Diff(ee2, g2, duel::Channel::Full);
        }
        duel::Apply(sto, m);
    };
    hit(3);
    CHECK(sto.players[0].life == 7);
    // Below 7 the floor no longer applies: 6 - 3 = 3.
    sto.players[0].life = 6;
    hit(3);
    CHECK(sto.players[0].life == 3);
}

TEST_CASE("Duel WP7: Purity prevents a noncombat damage event in its owner's state and gains that much")
{
    LoadCards();
    GameState pd = Fresh();
    pd.dmg_events_armed = true;
    Real(pd, "Purity", 50);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        ee.players[1].life -= 3;
        ee.MarkPlayerDealtDamage(1, 3, /*combat=*/false);
        ee.players[1].life -= 2;
        ee.MarkPlayerDealtDamage(1, 2, /*combat=*/true);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    duel::Apply(pd, m);
    CHECK(pd.players[0].life == 21);   // +3 (Purity) - 2 (combat)
}

TEST_CASE("Duel WP7 (R2-6): a Scourge of Valkas ping is a damage event to the other side")
{
    LoadCards();
    GameState drg = Fresh();
    GameState ee = Fresh();
    const duel::Given g = duel::Project(drg, duel::Snapshot(ee));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(drg);
        Real(drg, "Scourge of Valkas", 60);
        FireEtbWatchers(drg, 0, Find(drg, 60), false);
        CHECK(drg.players[1].life == 19);
        const std::vector<DuelLifeEv> ev_drg = duel::RealLifeEvents(drg.duel_life);   // S10FIX-RULES: order markers stripped
        REQUIRE(ev_drg.size() == 1);
        CHECK(ev_drg[0].kind == DuelLifeEv::Damage);
        CHECK((ev_drg[0].flags & DuelLifeEv::kCombat) == 0);
        m = duel::Diff(drg, g, duel::Channel::Full);
    }
    duel::Apply(ee, m);
    CHECK(ee.players[0].life == 19);
}

TEST_CASE("Duel WP7: nothing is recorded outside the duel driver's real state; such a Life message stays raw")
{
    LoadCards();
    GameState pd = PdBoard();
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    GameState copy = ee;
    {
        duel::DuelLifeScope rec(ee);   // the real state is `ee`: a search copy records nothing
        copy.players[1].life -= 4;
        copy.MarkPlayerDealtDamage(1, 4, true);
        OpponentGainsLife(copy, 0, 1, "lifelink");
        CHECK(copy.duel_life.empty());
    }
    ee.players[1].life -= 4;
    ee.MarkPlayerDealtDamage(1, 4, true);   // no scope: a goldfish / control game
    CHECK(ee.duel_life.empty());
    const std::vector<duel::Msg> m = duel::Diff(ee, g, duel::Channel::Full);
    REQUIRE(LifeMsg(m) != nullptr);
    CHECK(LifeMsg(m)->life_ev.empty());
    std::vector<duel::Msg> reply;
    duel::Apply(pd, m, nullptr, &reply);
    CHECK(pd.players[0].life == 16);
    CHECK(reply.empty());
}

TEST_CASE("Duel WP7: a cross-side Soul Warden's gain is applied ONCE in the owner's state (projection + replay, no double)")
{
    LoadCards();
    GameState pd = Fresh();
    pd.dmg_events_armed = true;   // the Faithmender owner's deck stamp arms its replacement (as PdBoard)
    Real(pd, "Soul Warden", 41);
    Real(pd, "Rhox Faithmender", 42);
    Real(pd, "Ajani's Pridemate", 43);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    duel::ArmCrossSide(ee, { CardOf("Soul Warden", 41) });
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        CreateToken(ee, 0, 3, 3, { "Beast" });   // EE's creature enters: the projected Warden (definition kept) gains 1
        // The projected Faithmender is vanilla in EE's state: the gain is NOT doubled there.
        CHECK(ee.players[1].life == 21);
        const std::vector<DuelLifeEv> ev_ee = duel::RealLifeEvents(ee.duel_life);   // S10FIX-RULES: order markers stripped
        REQUIRE(ev_ee.size() == 1);
        CHECK(ev_ee[0].kind == DuelLifeEv::Gain);
        CHECK(ev_ee[0].amount == 1);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    const duel::Msg* life = LifeMsg(m);
    REQUIRE(life != nullptr);
    CHECK(life->amount == 1);
    std::vector<std::string> log;
    std::vector<duel::Msg> reply;
    duel::Apply(pd, m, &log, &reply);
    // One gain event, doubled ONCE by the owner's Faithmender: +2 (not +3 = replay + raw, not +4 = doubled twice), and the
    // owner's own Warden does not fire (the creature entered EE's battlefield, not PD's).
    CHECK(pd.players[0].life == 22);
    CHECK(PlusCountersOn(pd.battlefield[static_cast<std::size_t>(Find(pd, 43))]) == 1);   // one lifegain event
    bool rest = false;
    for (const std::string& l : log) { if (l.find(" rest") != std::string::npos) { rest = true; } }
    CHECK_FALSE(rest);   // the events account for the whole delta: nothing also crosses raw
    CHECK(reply.empty());
    CHECK(pd.duel_life.empty());
}

TEST_CASE("Duel WP7: a zero-net batch of Tamanoa events with no Tamanoa in the owner's state is a no-op (Apply false)")
{
    LoadCards();
    GameState pd = Fresh();
    pd.dmg_events_armed = true;
    Real(pd, "Manabarbs", 10);   // no Tamanoa
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(pd));
    duel::ArmCrossSide(ee, { CardOf("Manabarbs", 10) });
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        Real(ee, "Forest", 30);
        Permanent& land = ee.battlefield[static_cast<std::size_t>(Find(ee, 30))];
        land.tapped = true;
        dmgev::ArmedManaTap(ee, 0, land, 0);
        dmgev::FlushDamageEvents(ee);
        CHECK(ee.players[0].life == 19);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    REQUIRE(duel::OnlyLifeEvents(m));
    std::vector<duel::Msg> reply;
    std::vector<std::string> log;
    CHECK_FALSE(duel::Apply(pd, m, &log, &reply));   // nothing changed: the owner's committed line stays live
    CHECK(pd.players[0].life == 20);
    CHECK(reply.empty());
    REQUIRE(log.size() == 1);
    CHECK(log[0].find("(no effect)") != std::string::npos);
}

// WP7b: the reply (and the life sync) no longer need a Life message in the batch. DRG e116's shape: EE's Parallax Wave
// leaves, the batch to DRG is a lone Return, DRG's real Scourge of Valkas comes back and its enter trigger pings EE.
// Before WP7b that ping hit only DRG's copy of EE's life and was lost; now it crosses back as the reply, once.
TEST_CASE("Duel WP7b (e116): a Scourge of Valkas returned by an event-free batch pings EE, and the ping crosses back once")
{
    LoadCards();
    GameState drg = Fresh();
    GameState ee = Fresh();
    ee.players[0].life = 17;   // EE's real life; DRG's state still has a stale 20
    Real(drg, "Scourge of Valkas", 60);
    // EE's Wave (EE's own source #5) exiled Scourge until it leaves.
    duel::Apply(drg, { duel::Msg{ duel::MsgKind::Exile, 60, 0, "", {}, 5 } });
    REQUIRE(Find(drg, 60) < 0);
    const std::vector<duel::Msg> ret{ duel::Msg{ duel::MsgKind::Return, 60, 0, "" } };
    REQUIRE_FALSE(duel::HasLifeEvents(ret));
    std::vector<duel::Msg> reply;
    CHECK(duel::Apply(drg, ret, nullptr, &reply, ee.players[0].life));
    CHECK(Find(drg, 60) >= 0);
    CHECK(drg.players[1].life == 16);   // synced to 17, then the ping (one Dragon: X = 1)
    CHECK(drg.duel_life.empty());       // the recording ends with Apply
    REQUIRE(reply.size() == 1);
    REQUIRE(LifeMsg(reply) != nullptr);
    CHECK(LifeMsg(reply)->amount == -1);
    REQUIRE(LifeMsg(reply)->life_ev.size() == 1);
    CHECK(LifeMsg(reply)->life_ev[0].kind == DuelLifeEv::Damage);
    CHECK((LifeMsg(reply)->life_ev[0].flags & DuelLifeEv::kCombat) == 0);
    // EE replays the ping through its own damage path: one point, no raw remainder, nothing bounces back.
    std::vector<duel::Msg> back;
    std::vector<std::string> log;
    duel::Apply(ee, reply, &log, &back, drg.players[0].life);
    CHECK(ee.players[0].life == 16);
    CHECK(back.empty());
    REQUIRE(log.size() == 1);
    CHECK(log[0].find("rest") == std::string::npos);
}

TEST_CASE("Duel WP7b: an event-free batch whose replay leaves the sender's life alone sends no reply; the sync is not a change")
{
    LoadCards();
    GameState drg = Fresh();
    Real(drg, "Shivan Dragon", 61);
    std::vector<duel::Msg> reply;
    // A Tap of a real permanent: nothing about EE's life moves, only the sync (20 -> 9) happens.
    CHECK(duel::Apply(drg, { duel::Msg{ duel::MsgKind::Tap, 61, 0, "" } }, nullptr, &reply, 9));
    CHECK(drg.players[1].life == 9);
    CHECK(reply.empty());
    // An empty batch is still a no-op even with the sync.
    CHECK_FALSE(duel::Apply(drg, {}, nullptr, &reply, 8));
    CHECK(reply.empty());
}

// S10FIX-RULES item 1 (S10__Merfolk__Stompy__01 seq 61-66): the channel sends a side's removals and life events in the
// order they HAPPENED. Apex Altisaur's fight made Merfolk's Phantasmal Image-Elderscale sacrifice itself in main 1, then
// 57 combat damage came in; the Life message used to be replayed FIRST, so the floor (gone by then) held Merfolk at 7.
namespace
{
// In the active side's real state: the owner's projection `num` leaves as a sacrifice (as SacrificePermanentAt notes it).
void SacProjection(GameState& s, int num)
{
    const int i = Find(s, num);
    REQUIRE(i >= 0);
    s.NoteDuelLeave(num, GameState::DuelLeave::Sacrifice);
    s.players[1].graveyard.push_back(s.battlefield[static_cast<std::size_t>(i)].card);
    s.battlefield.erase(s.battlefield.begin() + i);
}
void HitOwner(GameState& s, int n)
{
    s.players[1].life -= n;
    s.MarkPlayerDealtDamage(1, n, /*combat=*/true);
}
int IndexOf(const std::vector<duel::Msg>& m, duel::MsgKind k)
{
    for (int i = 0; i < static_cast<int>(m.size()); ++i) { if (m[static_cast<std::size_t>(i)].kind == k) { return i; } }
    return -1;
}
}  // namespace

TEST_CASE("S10FIX-RULES 1: an Elderscale sacrificed BEFORE the damage does not floor it (removal crosses first)")
{
    LoadCards();
    GameState sto = Fresh();
    sto.players[0].life = 18;
    Real(sto, "Elderscale Wurm", 40);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(sto));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        SacProjection(ee, duel::kProjBase + 40);   // main 1: the fight's target trigger
        HitOwner(ee, 57);                          // combat
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    const int sac = IndexOf(m, duel::MsgKind::Sacrifice), life = IndexOf(m, duel::MsgKind::Life);
    REQUIRE(sac >= 0);
    REQUIRE(life >= 0);
    CHECK(sac < life);
    REQUIRE(m[static_cast<std::size_t>(life)].life_ev.size() == 1);   // the order markers never cross
    CHECK(m[static_cast<std::size_t>(life)].amount == -57);
    duel::Apply(sto, m);
    CHECK(Find(sto, 40) < 0);
    CHECK(sto.players[0].life == 18 - 57);   // dead: no floor was on the battlefield when the damage was dealt
}

TEST_CASE("S10FIX-RULES 1: an Elderscale removed AFTER the damage still floored it (the old layout is kept)")
{
    LoadCards();
    GameState sto = Fresh();
    sto.players[0].life = 18;
    Real(sto, "Elderscale Wurm", 40);
    GameState ee = Fresh();
    const duel::Given g = duel::Project(ee, duel::Snapshot(sto));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        HitOwner(ee, 57);
        SacProjection(ee, duel::kProjBase + 40);   // main 2
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    CHECK(IndexOf(m, duel::MsgKind::Life) < IndexOf(m, duel::MsgKind::Sacrifice));
    duel::Apply(sto, m);
    CHECK(Find(sto, 40) < 0);
    CHECK(sto.players[0].life == 7);
}

TEST_CASE("S10FIX-RULES 1: a removal BETWEEN two damages splits the Life message around it")
{
    LoadCards();
    GameState sto = Fresh();
    sto.players[0].life = 12;
    Real(sto, "Elderscale Wurm", 40);
    GameState ee = Fresh();
    ee.players[0].life = 15;
    const duel::Given g = duel::Project(ee, duel::Snapshot(sto));
    std::vector<duel::Msg> m;
    {
        duel::DuelLifeScope rec(ee);
        HitOwner(ee, 4);                           // 12 -> 8 (the floor is there; not reached)
        SacProjection(ee, duel::kProjBase + 40);
        HitOwner(ee, 4);                           // 8 -> 4 with no floor (the old replay floored it at 7)
        // The recorded vector carries the markers; the real events are just the two damages.
        CHECK(duel::RealLifeEvents(ee.duel_life).size() == 2);
        CHECK(duel::LifeEventsBeforeLeave(ee.duel_life, duel::kProjBase + 40) == 1);
        m = duel::Diff(ee, g, duel::Channel::Full);
    }
    REQUIRE(m.size() >= 3);
    CHECK(m[0].kind == duel::MsgKind::Life);
    CHECK(m[0].life_ev.size() == 1);
    CHECK(m[0].amount == -4);
    CHECK(m[0].src_life == 15);
    CHECK(m[1].kind == duel::MsgKind::Sacrifice);
    CHECK(m[2].kind == duel::MsgKind::Life);
    CHECK(m[2].life_ev.size() == 1);
    CHECK(m[2].amount == -4);
    CHECK(m[2].src_life == duel::kNoSenderLife);   // a continuation: never re-syncs the sender
    duel::Apply(sto, m);
    CHECK(Find(sto, 40) < 0);
    CHECK(sto.players[0].life == 4);
    CHECK(sto.players[1].life == 15);   // synced once, from the first fragment
}

// S10FIX-RULES item 2 (S10__EE__Merfolk__00 seq 90-91; CR 400.7): a projection's baked +1/+1 counters do not survive a
// zone change in the receiving state. Merfolk's Cosi's Trickster (1/1, two counters) came back from EE's Parallax Wave
// as a 3/3-printed 4/4 in EE's state; it is a new object there too: printed 1/1.
TEST_CASE("S10FIX-RULES 2: a countered projection returns from a Parallax Wave at its printed P/T")
{
    LoadCards();
    GameState mf = Fresh();
    Real(mf, "Cosi's Trickster", 5).counters.Add(Counter::Type::PlusOnePlusOne, 2);
    GameState ee = Fresh();
    duel::Project(ee, duel::Snapshot(mf));
    const int ti = Find(ee, duel::kProjBase + 5);
    REQUIRE(ti >= 0);
    CHECK(ee.battlefield[static_cast<std::size_t>(ti)].card.m_power == 3);   // baked: printed 1 + 2 counters
    Real(ee, "Parallax Wave", 60);
    REQUIRE(FadeExilePermanent(ee, 0, 60, "Parallax Wave", duel::kProjBase + 5, /*linked=*/true));
    REQUIRE(Find(ee, duel::kProjBase + 5) < 0);
    ReturnExiledUntilLeaves(ee, CardOf("Parallax Wave", 60));
    const int back = Find(ee, duel::kProjBase + 5);
    REQUIRE(back >= 0);
    const Permanent& r = ee.battlefield[static_cast<std::size_t>(back)];
    CHECK(r.card.m_power == 1);
    CHECK(r.card.m_toughness == 1);
    CHECK(r.counters.empty());
    CHECK(r.controller_index == 1);
    // An own card is never touched by the reset (number-gated).
    Card own = CardOf("Cosi's Trickster", 7);
    own.m_power = 5;
    ResetProjectionToPrinted(own);
    CHECK(own.m_power == 5);
}
