// W3-CC (control batch 5, docs/design/control-decks-integration-plan-batch5.md): the duel control-change core. It EXTENDS
// W3-MODAL's C8 (MsgKind::Steal) instead of a new wire: the sub-kinds BACK_TO_RECEIVER / BACK_TO_SENDER / ENTER (wire
// version 5), the one control-change core (SpellEffects.h ApplyControlChange: a taken projection is hydrated, our own
// lent card taken back is ours again), the owner's state holding its lent card's view as the REAL card (Project), the
// closed P27 deferral seam (Confusion in the Ranks exchanges across sides), Curse of Unbinding's duel steal (Steal ENTER),
// the non-active side's exchange choice (duelhook::t_exchange_choice / duel::SearchExchangeChoice), quiet replays, the
// Confusion cross-side cards and the artifact-land entrant.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;

void CcLoad()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& CcDef(const std::string& name)
{
    CcLoad();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CcCard(const std::string& name, int number)
{
    Card c = CcDef(name).card;
    c.m_number = number;
    return c;
}

void CcPut(GameState& s, const std::string& name, int number, int ctrl, int owner = -1)
{
    Permanent p;
    p.card = CcCard(name, number);
    p.controller_index = ctrl;
    p.owner_index = owner < 0 ? ctrl : owner;
    s.battlefield.push_back(p);
}

GameState CcDuel()
{
    CcLoad();
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    s.active_player_index = 0;
    duel::PrepareDuelState(s);
    return s;
}

int CcBf(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i) { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

const Permanent& CcPerm(const GameState& s, int number)
{
    const int i = CcBf(s, number);
    REQUIRE(i >= 0);
    return s.battlefield[static_cast<std::size_t>(i)];
}

std::vector<duel::Msg> CcSteals(const std::vector<duel::Msg>& ms, int sub = -1)
{
    std::vector<duel::Msg> out;
    for (const duel::Msg& m : ms) { if (m.kind == duel::MsgKind::Steal && (sub < 0 || m.amount == sub)) { out.push_back(m); } }
    return out;
}

int CcCount(const std::vector<Card>& z, int number)
{ return static_cast<int>(std::count_if(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; })); }

void CcStamp(GameState& s) { s.deck_ctl_layers |= GameState::kCtlExchangeWatcher; }

// The installed non-active chooser hook for one scope.
struct CcChooserScope
{
    explicit CcChooserScope(const duelhook::ExchangeChooser& c) : saved(duelhook::t_exchange_choice) { duelhook::t_exchange_choice = c; }
    ~CcChooserScope() { duelhook::t_exchange_choice = saved; }
    CcChooserScope(const CcChooserScope&) = delete;
    CcChooserScope& operator=(const CcChooserScope&) = delete;
    duelhook::ExchangeChooser saved;
};
int CcPickLast(const GameState&, int, int, const std::vector<int>& cands) { return cands.empty() ? -1 : cands.back(); }
}  // namespace

TEST_CASE("W3-CC wire: the Steal sub-kinds round-trip, and the wire version is 5")
{
    CcLoad();
    CHECK(duel::wire::kVersion >= 6);   // Gorgons (Xathrid) bumped it to 7: the kinds here still round-trip
    for (const int sub : { duel::kStealTake, duel::kStealGive, duel::kStealBackToReceiver, duel::kStealBackToSender,
                           duel::kStealEnter })
    {
        duel::Msg m{ duel::MsgKind::Steal, 60, sub, "Llanowar Elves" };
        m.gift.card = CcCard("Llanowar Elves", 60);
        m.gift.controller_index = 1;
        m.gift.tapped = true;
        const duel::Msg r = duel::wire::MsgFromJson(duel::wire::MsgToJson(m));
        CHECK(r.kind == duel::MsgKind::Steal);
        CHECK(r.number == 60);
        CHECK(r.amount == sub);
        CHECK(r.gift.card.m_number == 60);
        CHECK(r.gift.tapped);
    }
}

TEST_CASE("W3-CC the control-change core hydrates a taken projection and gives back our own lent card at once")
{
    GameState x = CcDuel();
    // A vanilla projection of the other side's creature, as Snapshot makes it ("<name> (opp)", no definition).
    Permanent v;
    v.card = CcCard("Llanowar Elves", kProjBase + 60);
    v.card.m_name = "Llanowar Elves (opp)";
    v.card.RehashName();
    v.card.m_power = 3;   // an observed P/T (counters baked in)
    v.card.m_toughness = 3;
    v.def_absent = true;
    v.controller_index = 1;
    v.owner_index = 1;
    x.battlefield.push_back(v);
    CHECK(ApplyControlChange(x, CcBf(x, kProjBase + 60), 0, /*untap=*/false));
    const Permanent& t = CcPerm(x, kProjBase + 60);
    CHECK(t.controller_index == 0);
    CHECK(t.owner_index == 1);
    CHECK_FALSE(t.def_absent);
    CHECK(t.card.m_name.str() == "Llanowar Elves");
    CHECK(t.card.m_power == 3);   // the observed P/T is kept
    CHECK(t.gained_control_this_turn);
    // Our own card, lent (the other side controls it), shown here as its view: taken back (Kiora III's route).
    Permanent lent;
    lent.card = CcCard("Monastery Swiftspear", 12);
    lent.controller_index = 1;
    lent.owner_index = 0;
    x.duel_lent.push_back(lent);
    Permanent view = lent;
    view.card.m_name = "Monastery Swiftspear (opp)";
    view.card.RehashName();
    view.def_absent = true;
    view.owner_index = 1;
    x.battlefield.push_back(view);
    GainControlOfPermanent(x, CcBf(x, 12), 0, /*untap=*/true, "Kiora Bests the Sea God");
    const Permanent& b = CcPerm(x, 12);
    CHECK(b.controller_index == 0);
    CHECK(b.owner_index == 0);
    CHECK_FALSE(b.def_absent);
    CHECK(b.card.m_name.str() == "Monastery Swiftspear");
    CHECK(x.duel_lent.empty());
    // Outside a duel nothing extra happens (byte identity): a plain number keeps its card.
    GameState g;
    CcPut(g, "Llanowar Elves", 40, 1);
    CHECK(ApplyControlChange(g, 0, 0, false));
    CHECK(g.battlefield[0].card.m_name.str() == "Llanowar Elves");
    CHECK(g.battlefield[0].owner_index == 1);
}

TEST_CASE("W3-CC protocol: an exchange on the active side's turn crosses as ONE batch (Steal TAKE + Steal GIVE), "
          "atomic in the other process; the owner's reply makes the taken card real")
{
    GameState x = CcDuel(), y = CcDuel();
    CcPut(x, "Llanowar Elves", 11, 0);
    CcPut(y, "Monastery Swiftspear", 60, 0);
    (void)duel::Project(y, duel::Snapshot(x));   // y's view of x's Elves (kProjBase + 11)
    const duel::Given gx = duel::Project(x, duel::Snapshot(y));
    REQUIRE(CcBf(x, kProjBase + 60) >= 0);
    CHECK(CcPerm(x, kProjBase + 60).def_absent);   // vanilla projection before the exchange
    REQUIRE(ExchangeControl(x, 11, kProjBase + 60, "Confusion in the Ranks"));
    CHECK(CcPerm(x, 11).controller_index == 1);
    CHECK(CcPerm(x, kProjBase + 60).controller_index == 0);
    CHECK_FALSE(CcPerm(x, kProjBase + 60).def_absent);   // hydrated for the rest of x's turn
    const std::vector<duel::Msg> d = duel::Diff(x, gx, duel::Channel::Full);
    const std::vector<duel::Msg> take = CcSteals(d, duel::kStealTake);
    const std::vector<duel::Msg> give = CcSteals(d, duel::kStealGive);
    REQUIRE(take.size() == 1);
    REQUIRE(give.size() == 1);
    CHECK(take[0].number == 60);
    CHECK(give[0].number == 11);
    std::vector<std::string> log;
    std::vector<duel::Msg> reply;
    (void)duel::Apply(y, d, &log, &reply);
    // Both halves are done after ONE Apply: y lent its Swiftspear and controls x's Elves.
    CHECK(CcBf(y, 60) < 0);
    REQUIRE(y.duel_lent.size() == 1);
    CHECK(y.duel_lent[0].card.m_number == 60);
    CHECK(CcPerm(y, kProjBase + 11).controller_index == 0);
    CHECK(CcPerm(y, kProjBase + 11).owner_index == 1);
    CHECK_FALSE(CcPerm(y, kProjBase + 11).def_absent);
    REQUIRE(CcSteals(reply, duel::kStealGive).size() == 1);
    (void)duel::Apply(x, reply);
    CHECK(CcPerm(x, kProjBase + 60).controller_index == 0);
    CHECK_FALSE(CcPerm(x, kProjBase + 60).def_absent);
    REQUIRE(x.duel_lent.size() == 1);   // the reply's Apply lent x's Elves (LendGiven)
    CHECK(x.duel_lent[0].card.m_number == 11);
    // No "unsupported" note anywhere in this exchange.
    std::vector<std::string> notes;
    (void)duel::Diff(x, gx, duel::Channel::Full, &notes);
    for (const std::string& n : notes) { CHECK(n.find("unsupported") == std::string::npos); }
}

TEST_CASE("W3-CC protocol: swapping back crosses as BACK_TO_SENDER + BACK_TO_RECEIVER; both owners have their cards, "
          "no leave reply, no lent entry left")
{
    GameState x = CcDuel(), y = CcDuel();
    CcPut(x, "Llanowar Elves", 11, 0);
    CcPut(y, "Monastery Swiftspear", 60, 0);
    (void)duel::Project(y, duel::Snapshot(x));
    const duel::Given gx = duel::Project(x, duel::Snapshot(y));
    REQUIRE(ExchangeControl(x, 11, kProjBase + 60, "Confusion in the Ranks"));
    std::vector<duel::Msg> reply;
    (void)duel::Apply(y, duel::Diff(x, gx, duel::Channel::Full), nullptr, &reply);
    (void)duel::Apply(x, reply);
    // y's turn: its view shows its lent Swiftspear as its REAL card controlled by x.
    const duel::Given gy = duel::Project(y, duel::Snapshot(x));
    const Permanent& lv = CcPerm(y, 60);
    CHECK(lv.controller_index == 1);
    CHECK(lv.owner_index == 0);
    CHECK_FALSE(lv.def_absent);
    CHECK(lv.card.m_name.str() == "Monastery Swiftspear");
    REQUIRE(std::find(gy.stolen.begin(), gy.stolen.end(), kProjBase + 11) != gy.stolen.end());
    // A second exchange (y's Confusion) swaps them back.
    REQUIRE(ExchangeControl(y, kProjBase + 11, 60, "Confusion in the Ranks"));
    CHECK(CcPerm(y, 60).controller_index == 0);
    CHECK(y.duel_lent.empty());   // ours again at once
    const std::vector<duel::Msg> d2 = duel::Diff(y, gy, duel::Channel::Full);
    const std::vector<duel::Msg> to_sender = CcSteals(d2, duel::kStealBackToSender);
    const std::vector<duel::Msg> to_receiver = CcSteals(d2, duel::kStealBackToReceiver);
    REQUIRE(to_sender.size() == 1);
    REQUIRE(to_receiver.size() == 1);
    CHECK(to_sender[0].number == 60);
    CHECK(to_receiver[0].number == 11);
    std::vector<duel::Msg> reply2;
    (void)duel::Apply(x, d2, nullptr, &reply2);
    CHECK(CcBf(x, kProjBase + 60) < 0);               // dropped: the owner has it
    CHECK(CcPerm(x, 11).controller_index == 0);        // our Elves back, off duel_lent
    CHECK(CcPerm(x, 11).owner_index == 0);
    CHECK(x.duel_lent.empty());
    CHECK(CcSteals(reply2).empty());
    for (const duel::Msg& m : reply2) { CHECK_FALSE(m.kind == duel::MsgKind::Destroy); }   // a control change is no leave
}

TEST_CASE("W3-CC protocol: our Glitterfang the other side controls comes home at OUR end step; the taker drops its "
          "copy and its reply finds it already home (one card, no lent entry)")
{
    GameState x = CcDuel(), y = CcDuel();
    // x controls y's Glitterfang (C8's state after a steal): real in x under its projection number; lent in y.
    Permanent st;
    st.card = CcCard("Glitterfang", kProjBase + 70);
    st.controller_index = 0;
    st.owner_index = 1;
    x.battlefield.push_back(st);
    Permanent lent;
    lent.card = CcCard("Glitterfang", 70);
    lent.controller_index = 1;
    lent.owner_index = 0;
    y.duel_lent.push_back(lent);
    y.deck_has_endstep_self_sac = true;
    const duel::Given gy = duel::Project(y, duel::Snapshot(x));
    REQUIRE(CcBf(y, 70) >= 0);
    CHECK_FALSE(CcPerm(y, 70).def_absent);
    CHECK(CcPerm(y, 70).owner_index == 0);
    PerformEndStepSelfBounces(y, /*end_step_player=*/0);   // "each" end step
    CHECK(CcBf(y, 70) < 0);
    CHECK(CcCount(y.players[0].hand, 70) == 1);
    const std::vector<duel::Msg> d = duel::Diff(y, gy, duel::Channel::Full);
    bool bounce = false;
    for (const duel::Msg& m : d) { if (m.kind == duel::MsgKind::Bounce && m.number == kProjBase + 70) { bounce = true; } }
    CHECK(bounce);
    std::vector<duel::Msg> reply;
    (void)duel::Apply(x, d, nullptr, &reply);
    CHECK(CcBf(x, kProjBase + 70) < 0);
    (void)duel::Apply(y, reply);
    CHECK(CcCount(y.players[0].hand, 70) == 1);   // never a second copy
    CHECK(y.duel_lent.empty());
}

TEST_CASE("W3-CC Curse of Unbinding resolves in the ENCHANTED side's process; the creature crosses as Steal ENTER and "
          "enters the taker's state through its cascade")
{
    GameState y = CcDuel(), x = CcDuel();
    y.players[0].library.push_back(CcCard("Island", 81));
    y.players[0].library.push_back(CcCard("Llanowar Elves", 80));
    {
        duel::DuelLifeScope real(y);   // y's REAL state
        EpuResolveUnbinding(y, "Curse of Unbinding", /*controller=*/1, /*enchanted=*/0);
    }
    const Permanent& e = CcPerm(y, 80);
    CHECK(e.controller_index == 1);
    CHECK(e.owner_index == 0);
    CHECK(y.DuelLeaveOf(80) == static_cast<int>(GameState::DuelLeave::ControlEnter));
    CHECK(CcCount(y.players[0].graveyard, 81) == 1);
    const std::vector<duel::Msg> d = duel::Diff(y, duel::Given{}, duel::Channel::Full);
    const std::vector<duel::Msg> enter = CcSteals(d, duel::kStealEnter);
    REQUIRE(enter.size() == 1);
    CHECK(enter[0].number == 80);
    CHECK(CcSteals(d, duel::kStealGive).empty());
    (void)duel::Apply(x, d);
    const Permanent& t = CcPerm(x, kProjBase + 80);
    CHECK(t.controller_index == 0);
    CHECK(t.owner_index == 1);
    CHECK(t.entered_this_turn);
    CHECK_FALSE(t.def_absent);
    // The owner lends it at its next Apply.
    (void)duel::Apply(y, std::vector<duel::Msg>{});
    CHECK(CcBf(y, 80) < 0);
    REQUIRE(y.duel_lent.size() == 1);
    // Outside the real state (a lookahead copy) it is not recorded as a control enter.
    GameState c = CcDuel();
    c.players[0].library.push_back(CcCard("Llanowar Elves", 90));
    EpuResolveUnbinding(c, "Curse of Unbinding", 1, 0);
    CHECK(c.DuelLeaveOf(90) == 0);
}

TEST_CASE("W3-CC the NON-active chooser decides through duelhook::t_exchange_choice on the real state only; a copy "
          "keeps the provider's forecast")
{
    GameState x = CcDuel();
    CcStamp(x);
    CcPut(x, "Confusion in the Ranks", 20, 0);
    CcPut(x, "Sol Ring", 15, 0);
    CcPut(x, "Ancient Den", 16, 0);
    GameState copy = x;
    {
        const CcChooserScope hook(duelhook::ExchangeChooser{ &x, &CcPickLast, nullptr });
        CreatePowerstoneToken(x, /*controller=*/1, /*tapped=*/true);   // the destroyed permanent's controller's Powerstone
        CreatePowerstoneToken(copy, 1, true);
    }
    // The real state: the chooser's own pick (the last legal target, the Den).
    CHECK(CcPerm(x, 16).controller_index == 1);
    CHECK(CcPerm(x, 15).controller_index == 0);
    // The copy: the provider's front (the nonland artifact first).
    CHECK(CcPerm(copy, 15).controller_index == 1);
    CHECK(CcPerm(copy, 16).controller_index == 0);
    // The Powerstone is ours now (a token: nothing crosses for it); the Den crosses as Steal GIVE.
    const std::vector<duel::Msg> d = duel::Diff(x, duel::Given{}, duel::Channel::Full);
    REQUIRE(CcSteals(d, duel::kStealGive).size() == 1);
    CHECK(CcSteals(d, duel::kStealGive)[0].number == 16);
}

TEST_CASE("W3-CC a replayed Gift is quiet for the exchange watcher (it resolved in the creator's state)")
{
    GameState y = CcDuel();
    CcStamp(y);
    CcPut(y, "Confusion in the Ranks", 20, 0);
    CcPut(y, "Sol Ring", 15, 0);
    CcPut(y, "Sol Ring", kProjBase + 77, 1);   // the other side's artifact: a target the replay would otherwise take
    Permanent tok;
    tok.card.m_name = "Powerstone Token";
    tok.card.RehashName();
    tok.card.AddType(CardType::Artifact);
    tok.is_token = true;
    tok.tapped = true;
    duel::Msg g{ duel::MsgKind::Gift, 500, 0, "Powerstone Token" };
    g.gift = tok;
    (void)duel::Apply(y, std::vector<duel::Msg>{ g });
    CHECK(CcPerm(y, 15).controller_index == 0);   // no exchange in the replay
    CHECK(CcPerm(y, kProjBase + 77).controller_index == 1);
    bool tok_ours = false;
    for (const Permanent& p : y.battlefield) { if (p.is_token && p.controller_index == 0) { tok_ours = true; } }
    CHECK(tok_ours);
}

TEST_CASE("W3-CC SearchExchangeChoice: the chooser's model takes the target that is best for it; -1 when it does not apply")
{
    GameState x = CcDuel();
    CcPut(x, "Monastery Swiftspear", 11, 0);
    CcPut(x, "Severance Priest", 12, 0);
    CcPut(x, "Llanowar Elves", 50, 1);   // the entrant, controlled by the non-active side
    const std::vector<int> cands{ CcBf(x, 11), CcBf(x, 12) };
    const int pick = duel::SearchExchangeChoice(x, 1, 50, cands, nullptr);
    REQUIRE(pick >= 0);
    CHECK(x.battlefield[static_cast<std::size_t>(pick)].card.m_number == 12);   // the 3/3 over the 1/2
    CHECK(duel::SearchExchangeChoice(x, 0, 50, cands, nullptr) == -1);
    CHECK(duel::SearchExchangeChoice(x, 1, 50, std::vector<int>{}, nullptr) == -1);
    CHECK(CcPerm(x, 12).controller_index == 0);   // scored on copies only
}

TEST_CASE("W3-CC the Confusion cross-side cards: Genesis Chamber, Norin, Glitterfang keep their definition across; the "
          "controller-only cards do not; ArmCrossSide stamps their gates")
{
    CHECK(duel::CrossSideCard(CcDef("Confusion in the Ranks")));
    CHECK(duel::CrossSideCard(CcDef("Genesis Chamber")));
    CHECK(duel::CrossSideCard(CcDef("Norin the Wary")));
    CHECK(duel::CrossSideCard(CcDef("Glitterfang")));
    CHECK_FALSE(duel::CrossSideCard(CcDef("Fleeting Effigy")));
    CHECK_FALSE(duel::CrossSideCard(CcDef("The Great Henge")));
    GameState s = CcDuel();
    s.deck_ctl_layers = 0;
    s.deck_has_endstep_self_sac = false;
    duel::ArmCrossSide(s, std::vector<Card>{ CcCard("Norin the Wary", 1), CcCard("Fleeting Effigy", 2),
                                             CcCard("Confusion in the Ranks", 3) });
    CHECK((s.deck_ctl_layers & GameState::kCtlNorinWatch) != 0);
    CHECK((s.deck_ctl_layers & GameState::kCtlExchangeWatcher) != 0);
    CHECK(s.deck_has_endstep_self_sac);
}

TEST_CASE("W3-CC the artifact-land entrant: Great Furnace is in Karn's -2 pool, and entering in a duel state it takes "
          "the other side's land")
{
    GameState s = CcDuel();
    s.players[0].sideboard.push_back(CcCard("Great Furnace", 900));
    const std::vector<std::string> pins = KarnWishPins(s, 0);
    CHECK(std::find(pins.begin(), pins.end(), std::string("Great Furnace")) != pins.end());
    CcStamp(s);
    CcPut(s, "Confusion in the Ranks", 20, 0);
    Permanent forest;   // the other side's land, as Snapshot projects it (a real land card)
    forest.card = CcCard("Forest", kProjBase + 30);
    forest.controller_index = 1;
    forest.owner_index = 1;
    s.battlefield.push_back(forest);
    CcPut(s, "Great Furnace", 31, 0);
    FireExchangeWatchersFor(s, 31);
    CHECK(CcPerm(s, 31).controller_index == 1);
    CHECK(CcPerm(s, kProjBase + 30).controller_index == 0);
    CHECK(CcPerm(s, kProjBase + 30).card.IsLand());
}
