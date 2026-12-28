// W3-ZN (control decks batch 5, docs/design/control-decks-integration-plan-batch5.md "W3-ZN"): opponent zones and
// defender choices on the duel wire, extending W3-LDF's wire v2 (DuelChannel.h "OPPONENT ZONES ON THE WIRE").
//  * the zone view is armed for the opponent-zone cards (ZoneReadsOf: Relic of Progenitus, The Stone Brain, Portal to
//    Phyrexia, and the existing Reanimate, Tormod's Crypt, Farewell);
//  * Relic's two modes, The Stone Brain's graveyard + hand + library search, and a reanimation from the opponent's
//    graveyard cross to the owner's REAL zones (GraveExile, HandExile, LibExile, ShuffleDraw, Steal sub-kind kStealReanimate);
//  * the defender's choices (Portal's triple edict, Relic's graveyard exile) are the DEFENDER's (duelhook::t_defender_pick:
//    DefenderPickChoice in its own process), never the active side's pick.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace
{
void EnsureCardsLoadedZn()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

constexpr int kPZ = duel::kProjBase;

GameState FreshZn()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card CardZn(const std::string& name, int number, bool known = false)
{
    Card c;
    if (const CardDefinition* d = CardDatabase::Instance().Lookup(name)) { c = d->card; }
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    c.m_public_known = known;
    return c;
}

// A def-absent permanent (the LDF tests' shape): enough for the owner's board and for its projections.
Permanent& PutZn(GameState& s, const std::string& name, int number, CardType type, int power = 0, int toughness = 0,
                 int controller = 0)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(type);
    if (type == CardType::Creature)
    {
        p.card.m_power = power;
        p.card.m_toughness = toughness;
    }
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = controller;
    p.owner_index = controller;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

// A real permanent of ours from cards.json (Relic, The Stone Brain), at `number`; returns its index.
int PutRealZn(GameState& s, const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = false;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

bool InZoneZn(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; });
}
bool OnBfZn(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_number == number; });
}

// The defender's process, stubbed: answers for the installed real state only (DefenderPickHook's `&s != real` guard).
const GameState* g_zn_real = nullptr;
std::vector<int> g_zn_answer;
int g_zn_calls = 0;
int g_zn_kind = 0;
bool StubDefenderPick(GameState& s, int defender, int kind, int n, std::vector<int>& picks)
{
    (void)n;
    if (&s != g_zn_real || defender != 1) { return false; }
    ++g_zn_calls;
    g_zn_kind = kind;
    picks = g_zn_answer;
    return true;
}

int g_zn_gaps = 0;
void CountGapZn(const char*) { ++g_zn_gaps; }
}  // namespace

TEST_CASE("W3-ZN ZoneReadsOf arms the zone view for the opponent-zone cards (and only them)")
{
    EnsureCardsLoadedZn();
    auto bits = [](const char* name)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(name);
        REQUIRE(d != nullptr);
        return static_cast<int>(duel::ZoneReadsOf(*d));
    };
    CHECK(bits("Relic of Progenitus") == duel::kZoneGraveyard);
    CHECK(bits("The Stone Brain") == (duel::kZoneGraveyard | duel::kZoneHand));
    CHECK(bits("Portal to Phyrexia") == duel::kZoneGraveyard);
    CHECK(bits("Reanimate") == duel::kZoneGraveyard);
    CHECK(bits("Tormod's Crypt") == duel::kZoneGraveyard);
    CHECK(bits("Farewell") == duel::kZoneGraveyard);
    CHECK(bits("Lightning Bolt") == 0);   // every other card: the duel stays byte-identical
    CHECK(bits("Forest") == 0);

    // The OWNER is stamped from the OTHER side's list (ArmCrossSide), so its turn view carries the zones.
    GameState owner = FreshZn();
    duel::ArmCrossSide(owner, { CardZn("Lightning Bolt", 1) });
    CHECK(owner.duel_send_zones == 0);
    duel::ArmCrossSide(owner, { CardZn("The Stone Brain", 2) });
    CHECK((owner.duel_send_zones & duel::kZoneGraveyard) != 0);
    CHECK((owner.duel_send_zones & duel::kZoneHand) != 0);
}

TEST_CASE("W3-ZN wire version 6: the new messages and the Steal reanimate sub-kind (5) round-trip")
{
    EnsureCardsLoadedZn();
    CHECK(duel::wire::kVersion >= 6);   // Gorgons (Xathrid) bumped it to 7: the kinds here still round-trip
    for (const duel::MsgKind k : { duel::MsgKind::HandExile, duel::MsgKind::LibExile, duel::MsgKind::ShuffleDraw })
    {
        duel::Msg m;
        m.kind = k;
        m.number = 9;
        m.amount = 2;
        m.name = "Lightning Bolt";
        const duel::Msg r = duel::wire::MsgFromJson(duel::wire::json::parse(duel::wire::MsgToJson(m).dump()));
        CHECK(r.kind == k);
        CHECK(r.number == 9);
        CHECK(r.amount == 2);
        CHECK(r.name == m.name);
        CHECK(std::string(duel::MsgKindName(k)) != "?");
    }
    duel::Msg st;
    st.kind = duel::MsgKind::Steal;
    st.number = 11;
    st.amount = duel::kStealReanimate;
    st.name = "Llanowar Elves";
    st.gift.card = CardZn("Llanowar Elves", kPZ + 11);
    st.gift.controller_index = 0;
    st.gift.owner_index = 1;
    const duel::Msg sr = duel::wire::MsgFromJson(duel::wire::json::parse(duel::wire::MsgToJson(st).dump()));
    CHECK(sr.kind == duel::MsgKind::Steal);
    CHECK(sr.amount == duel::kStealReanimate);
    CHECK(sr.number == 11);
    CHECK(sr.gift.card.m_name.str() == "Llanowar Elves");
}

// The graveyard is public: the owner's turn view carries it (JSON round trip), the active side projects it, Relic's
// "{1}, Exile: exile all graveyards, draw" resolves there, and each projected card crosses back as GraveExile.
TEST_CASE("W3-ZN graveyard projection round trip: Relic's exile-all reaches the owner's real graveyard")
{
    EnsureCardsLoadedZn();
    GameState o = FreshZn();
    o.players[0].graveyard = { CardZn("Lightning Bolt", 11), CardZn("Forest", 12) };
    duel::ArmCrossSide(o, { CardZn("Relic of Progenitus", 1) });
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    const duel::PublicView w = duel::wire::ViewFromJson(duel::wire::json::parse(duel::wire::ViewToJson(v).dump()));
    REQUIRE(w.has_zones);
    GameState r = FreshZn();
    const duel::Given g = duel::Project(r, w);
    CHECK(InZoneZn(r.players[1].graveyard, kPZ + 11));
    CHECK(InZoneZn(r.players[1].graveyard, kPZ + 12));
    CHECK(r.players[1].hand.empty());   // graveyard only: no hand view for a graveyard reader

    r.players[0].library.push_back(CardZn("Forest", 30));   // Relic draws a card
    r.players[0].graveyard.push_back(CardZn("Mountain", 31));
    const int idx = PutRealZn(r, "Relic of Progenitus", 40);
    const CardDefinition* relic = CardDatabase::Instance().Lookup("Relic of Progenitus");
    ResolveRelicExileAll(r, 0, idx, *relic);
    CHECK(r.players[1].graveyard.empty());
    CHECK(InZoneZn(r.exile, 31));   // our own graveyard too

    const std::vector<duel::Msg> msgs = duel::Diff(r, g, duel::Channel::Full);
    int gex = 0;
    for (const duel::Msg& m : msgs) { if (m.kind == duel::MsgKind::GraveExile) { ++gex; } }
    CHECK(gex == 2);
    CHECK(duel::Apply(o, msgs));
    CHECK(o.players[0].graveyard.empty());
    CHECK(InZoneZn(o.exile, 11));
    CHECK(InZoneZn(o.exile, 12));
}

// Relic's {T}: "Target player exiles a card from their graveyard." The target player picks: on the real state the
// defender's process answers (here: the Bolt, not the fixed rule's Forest); elsewhere the fixed rule predicts.
TEST_CASE("W3-ZN Relic {T}: the defender picks the card it exiles, in its own process")
{
    EnsureCardsLoadedZn();
    GameState o = FreshZn();
    o.players[0].graveyard = { CardZn("Forest", 11), CardZn("Lightning Bolt", 12), CardZn("Lightning Bolt", 13) };
    o.duel_send_zones = duel::kZoneGraveyard;
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshZn();
    const duel::Given g = duel::Project(r, v);
    const CardDefinition* relic = CardDatabase::Instance().Lookup("Relic of Progenitus");
    REQUIRE(relic != nullptr);

    // The defender's identity classes: the two Bolts are one class; lands first (the goldfish rule's order).
    const std::vector<std::vector<int>> classes = duel::DefenderGraveyardClasses(r);
    REQUIRE(classes.size() == 2);
    CHECK(classes[0] == std::vector<int>{ kPZ + 11 });
    CHECK(classes[1].size() == 2);
    // The defender's searched choice: every class scored by DefenderLeaf (which sees no graveyard), ties to the earlier
    // candidate -- the Forest. One card, a member of its graveyard.
    int cands = 0;
    const std::vector<int> pick = duel::DefenderPickChoice(r, o, static_cast<int>(duelhook::DefenderPick::GraveyardExile),
                                                           1, nullptr, /*unlimited=*/true, nullptr, 24, &cands);
    REQUIRE(pick.size() == 1);
    CHECK(cands == 2);   // two classes, not three cards: the identity fold
    CHECK(pick[0] == kPZ + 11);

    // Not the real state: the fixed rule (land first).
    {
        GameState t = r;
        g_zn_real = nullptr;
        g_zn_answer = { kPZ + 12 };
        duelhook::t_defender_pick = &StubDefenderPick;
        ResolveRelicTap(t, 0, *relic, 1, "");
        CHECK(InZoneZn(t.exile, kPZ + 11));
        CHECK(g_zn_calls == 0);
    }
    // The real state: the defender's answer.
    g_zn_real = &r;
    g_zn_calls = 0;
    ResolveRelicTap(r, 0, *relic, 1, "");
    duelhook::t_defender_pick = nullptr;
    g_zn_real = nullptr;
    CHECK(g_zn_calls == 1);
    CHECK(g_zn_kind == static_cast<int>(duelhook::DefenderPick::GraveyardExile));
    CHECK(InZoneZn(r.exile, kPZ + 12));
    CHECK(InZoneZn(r.players[1].graveyard, kPZ + 11));

    std::vector<duel::Msg> out;
    duel::DiffZones(r, g, out, nullptr);
    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == duel::MsgKind::GraveExile);
    CHECK(out[0].number == 12);
    CHECK(duel::Apply(o, out));
    CHECK(InZoneZn(o.exile, 12));
    CHECK(InZoneZn(o.players[0].graveyard, 11));
}

// Portal to Phyrexia's ETB: "each opponent sacrifices three creatures of their choice". On the real state the defender
// answers through the hook (its own searched choice); the sacrifices cross as the existing leave messages and the owner
// sacrifices exactly those cards. Without the hook (lookahead, goldfish) the fixed rule is the prediction.
TEST_CASE("W3-ZN Portal's edict: the defender's choice crosses the wire; the attacker never picks for it")
{
    EnsureCardsLoadedZn();
    GameState o = FreshZn();
    PutZn(o, "Llanowar Elves", 21, CardType::Creature, 1, 1);
    PutZn(o, "Fyndhorn Elves", 22, CardType::Creature, 1, 1);
    PutZn(o, "Big Beast", 23, CardType::Creature, 5, 5);
    PutZn(o, "Bigger Beast", 24, CardType::Creature, 6, 6);
    PutZn(o, "Forest", 25, CardType::Land);
    const duel::PublicView v = duel::Snapshot(o);
    GameState r = FreshZn();
    const duel::Given g = duel::Project(r, v);

    // The defender's searched choice (DefenderPickChoice: SearchAnnihilator outside combat, creatures only).
    {
        int cands = 0;
        const std::vector<int> pick = duel::DefenderPickChoice(r, o, static_cast<int>(duelhook::DefenderPick::EdictCreatures),
                                                               2, nullptr, /*unlimited=*/true, nullptr, 24, &cands);
        REQUIRE(pick.size() == 2);
        CHECK(std::find(pick.begin(), pick.end(), kPZ + 25) == pick.end());   // never the land: creatures only
        CHECK(cands >= 2);
        // DefenderLeaf's verdict: the two 1/1s are the cheapest pair to lose.
        CHECK(std::find(pick.begin(), pick.end(), kPZ + 21) != pick.end());
        CHECK(std::find(pick.begin(), pick.end(), kPZ + 22) != pick.end());
    }
    // A lookahead copy: the fixed rule (the two 1/1s, then the 5/5).
    {
        GameState t = r;
        g_zn_real = &r;
        g_zn_answer = { kPZ + 24, kPZ + 23, kPZ + 21 };
        duelhook::t_defender_pick = &StubDefenderPick;
        g_zn_calls = 0;
        ResolveEachOpponentSacrificesCreaturesEtb(t, 0, 3);
        CHECK(g_zn_calls == 0);
        CHECK(!OnBfZn(t, kPZ + 21));
        CHECK(!OnBfZn(t, kPZ + 22));
        CHECK(!OnBfZn(t, kPZ + 23));
        CHECK(OnBfZn(t, kPZ + 24));
    }
    // The real state: the defender's answer (not the fixed rule's).
    ResolveEachOpponentSacrificesCreaturesEtb(r, 0, 3);
    duelhook::t_defender_pick = nullptr;
    g_zn_real = nullptr;
    CHECK(g_zn_calls == 1);
    CHECK(g_zn_kind == static_cast<int>(duelhook::DefenderPick::EdictCreatures));
    CHECK(!OnBfZn(r, kPZ + 21));
    CHECK(OnBfZn(r, kPZ + 22));
    CHECK(!OnBfZn(r, kPZ + 23));
    CHECK(!OnBfZn(r, kPZ + 24));
    CHECK(OnBfZn(r, kPZ + 25));

    const std::vector<duel::Msg> msgs = duel::Diff(r, g, duel::Channel::Full);
    std::vector<int> sac;
    for (const duel::Msg& m : msgs) { if (m.kind == duel::MsgKind::Sacrifice) { sac.push_back(m.number); } }
    std::sort(sac.begin(), sac.end());
    CHECK(sac == std::vector<int>{ 21, 23, 24 });
    CHECK(duel::Apply(o, msgs));
    CHECK(!OnBfZn(o, 21));
    CHECK(OnBfZn(o, 22));
    CHECK(!OnBfZn(o, 23));
    CHECK(!OnBfZn(o, 24));
    CHECK(OnBfZn(o, 25));
}

// A short or stale reply never makes the mandatory sacrifice smaller: the fixed rule completes it.
TEST_CASE("W3-ZN Portal's edict: a short defender reply is completed (the sacrifice is mandatory)")
{
    EnsureCardsLoadedZn();
    GameState r = FreshZn();
    PutZn(r, "A", kPZ + 21, CardType::Creature, 1, 1, 1);
    PutZn(r, "B", kPZ + 22, CardType::Creature, 2, 2, 1);
    PutZn(r, "C", kPZ + 23, CardType::Creature, 3, 3, 1);
    PutZn(r, "D", kPZ + 24, CardType::Creature, 4, 4, 1);
    for (Permanent& p : r.battlefield) { p.owner_index = 1; }
    g_zn_real = &r;
    g_zn_answer = { kPZ + 24, 12345 };   // one live pick, one stale number
    duelhook::t_defender_pick = &StubDefenderPick;
    ResolveEachOpponentSacrificesCreaturesEtb(r, 0, 3);
    duelhook::t_defender_pick = nullptr;
    g_zn_real = nullptr;
    CHECK(!OnBfZn(r, kPZ + 24));   // the defender's pick
    CHECK(!OnBfZn(r, kPZ + 21));   // then the fixed rule
    CHECK(!OnBfZn(r, kPZ + 22));
    CHECK(OnBfZn(r, kPZ + 23));
}

// The Stone Brain on the real state: the graveyard part crosses as GraveExile, the hand part under the real-hand scope
// (revealed: HandExile + RevealHand), the library part as LibExile, then ShuffleDraw; the owner applies all of them to
// its REAL zones and draws one card for the hand exile.
TEST_CASE("W3-ZN The Stone Brain: graveyard + hand + library by name, the reveal, and the owner's shuffle and draw")
{
    EnsureCardsLoadedZn();
    GameState o = FreshZn();
    o.game_seed = 91;
    o.players[0].hand = { CardZn("Lightning Bolt", 5, true), CardZn("Forest", 6), CardZn("Mountain", 7) };
    o.players[0].library.push_back(CardZn("Forest", 8));
    o.players[0].library.push_back(CardZn("Lightning Bolt", 9));
    o.players[0].library.push_back(CardZn("Forest", 10));
    o.players[0].graveyard = { CardZn("Lightning Bolt", 11) };
    duel::ArmCrossSide(o, { CardZn("The Stone Brain", 1) });
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshZn();
    const duel::Given g = duel::Project(r, v);
    REQUIRE((r.duel_send_zones & duel::kZoneRecvHand) != 0);

    std::vector<Card> real = { CardZn("Lightning Bolt", kPZ + 5, true), CardZn("Forest", kPZ + 6),
                               CardZn("Mountain", kPZ + 7) };
    duel::t_opp_real_hand = &real;
    g_duel_life_real = &r;
    duel::t_zone_gap = &CountGapZn;
    g_zn_gaps = 0;
    const int idx = PutRealZn(r, "The Stone Brain", 40);
    const CardDefinition* brain = CardDatabase::Instance().Lookup("The Stone Brain");
    REQUIRE(brain != nullptr);
    ResolveStoneBrain(r, 0, idx, *brain, StoneBrainTakeCode(/*g=*/1, /*l=*/1, /*h=*/1), "NAME:Lightning Bolt");
    g_duel_life_real = nullptr;
    duel::t_opp_real_hand = nullptr;

    REQUIRE(r.duel_zone_ops.size() == 4);
    CHECK(r.duel_zone_ops[0] == ((5 << 16) | 9));   // the library Bolt
    CHECK(r.duel_zone_ops[1] == ((4 << 16) | 5));   // the hand Bolt: an EXILE, not a discard
    CHECK(r.duel_zone_ops[2] == (3 << 16));         // the hand was revealed (searched)
    CHECK(r.duel_zone_ops[3] == ((6 << 16) | 1));   // shuffle, then draw one
    CHECK(InZoneZn(r.exile, kPZ + 11));
    CHECK(InZoneZn(r.exile, kPZ + 9));
    CHECK(InZoneZn(r.exile, kPZ + 5));

    std::vector<duel::Msg> out;
    std::vector<std::string> notes;
    duel::DiffZones(r, g, out, &notes);
    CHECK(notes.empty());   // no LDF-HAND-UNSCOPED: every departure is recorded
    CHECK(g_zn_gaps == 0);
    REQUIRE(out.size() == 5);
    CHECK(out[0].kind == duel::MsgKind::GraveExile);
    CHECK(out[0].number == 11);
    CHECK(out[1].kind == duel::MsgKind::LibExile);
    CHECK(out[1].number == 9);
    CHECK(out[1].name == "Lightning Bolt");
    CHECK(out[2].kind == duel::MsgKind::HandExile);
    CHECK(out[2].number == 5);
    CHECK(out[3].kind == duel::MsgKind::RevealHand);
    CHECK(out[4].kind == duel::MsgKind::ShuffleDraw);
    CHECK(out[4].amount == 1);

    const std::vector<duel::Msg> back = duel::wire::MsgsFromJson(duel::wire::MsgsToJson(out));
    std::vector<std::string> log;
    CHECK(duel::Apply(o, back, &log));
    CHECK(InZoneZn(o.exile, 11));
    CHECK(InZoneZn(o.exile, 9));
    CHECK(InZoneZn(o.exile, 5));
    CHECK(!InZoneZn(o.players[0].hand, 5));
    CHECK(o.players[0].hand.size() == 3);    // 3 - 1 exiled + 1 drawn
    CHECK(o.players[0].library.size() == 1);
    CHECK(o.players[0].graveyard.empty());

    // A stale library number falls back to the name; neither: a named gap.
    duel::Msg stale;
    stale.kind = duel::MsgKind::LibExile;
    stale.number = 999;
    stale.name = "Forest";
    GameState o2 = o;
    const std::size_t lib0 = o2.players[0].library.size();
    const bool had_forest = lib0 > 0 && o2.players[0].library.RawAt(0).m_name.str() == "Forest";
    CHECK(duel::ApplyZoneMsg(o2, stale, nullptr) == had_forest);
    stale.name = "No Such Card";
    std::vector<std::string> mlog;
    CHECK(!duel::ApplyZoneMsg(o2, stale, &mlog));
    REQUIRE(!mlog.empty());
    CHECK(mlog.back().find("ZN-LIB-EXILE-MISSING") != std::string::npos);
    duel::t_zone_gap = nullptr;
}

// Reanimating the OPPONENT's graveyard card (Portal's upkeep; Reanimate / Animate Dead on either graveyard): our
// permanent is the real card, and the owner lends its graveyard card (Steal sub-kind kStealReanimate, no reply). When it dies here,
// the leave message returns it to the owner's graveyard.
TEST_CASE("W3-ZN a reanimated opposing card crosses as a lend, and comes home when it leaves")
{
    EnsureCardsLoadedZn();
    GameState o = FreshZn();
    o.players[0].graveyard = { CardZn("Llanowar Elves", 11) };
    o.duel_send_zones = duel::kZoneGraveyard;
    duel::PublicView v;
    v.life = 20;
    duel::FillZoneView(o, v);
    GameState r = FreshZn();
    const duel::Given g = duel::Project(r, v);
    const CardDefinition* portal = CardDatabase::Instance().Lookup("Portal to Phyrexia");
    REQUIRE(portal != nullptr);
    REQUIRE(ResolveUpkeepReanimate(r, 0, kPZ + 11, "Portal to Phyrexia", portal->params));
    const Permanent* mine = nullptr;
    for (const Permanent& p : r.battlefield) { if (p.card.m_number == kPZ + 11) { mine = &p; } }
    REQUIRE(mine != nullptr);
    CHECK(mine->controller_index == 0);
    CHECK(mine->owner_index == 1);

    std::vector<duel::Msg> out;
    std::vector<std::string> notes;
    duel::DiffZones(r, g, out, &notes);
    CHECK(notes.empty());   // was the named gap LDF-FOREIGN-REANIMATE
    REQUIRE(out.size() == 1);
    CHECK(out[0].kind == duel::MsgKind::Steal);
    CHECK(out[0].amount == duel::kStealReanimate);
    CHECK(out[0].number == 11);

    std::vector<duel::Msg> reply;
    std::vector<std::string> log;
    CHECK(duel::Apply(o, duel::wire::MsgsFromJson(duel::wire::MsgsToJson(out)), &log, &reply));
    CHECK(reply.empty());   // no Steal 1: our permanent is already the real card
    CHECK(o.players[0].graveyard.empty());
    REQUIRE(o.duel_lent.size() == 1);
    CHECK(o.duel_lent[0].card.m_number == 11);

    duel::Msg dies;
    dies.kind = duel::MsgKind::Dies;
    dies.number = 11;
    CHECK(duel::Apply(o, { dies }, &log));
    CHECK(o.duel_lent.empty());
    CHECK(InZoneZn(o.players[0].graveyard, 11));
}

// Q-B5-6 (USER ruling: "Stone Brain may use the decklist plus cards seen via reveals, returns, etc."): in the duel the
// name menu reads the zone view only -- the projected graveyard, the known + sampled hand and the unseen pool -- which is,
// as a set of names, the owner's open list minus its public-only zones. It is the same before and after the K-sample
// chance node re-deals the hidden part (ResampleOpponentHidden), and the same whichever real cards the hidden hand holds:
// the menu never reads the real hand (no clairvoyance), and the hand reveal adds nothing the decklist did not hold.
TEST_CASE("W3-ZN Q-B5-6: The Stone Brain's duel name menu is the decklist names, invariant under the hidden re-deal")
{
    EnsureCardsLoadedZn();
    auto menu_of = [](const GameState& owner, int k)
    {
        duel::PublicView v;
        v.life = 20;
        duel::FillZoneView(owner, v);
        const duel::PublicView w = duel::wire::ViewFromJson(duel::wire::json::parse(duel::wire::ViewToJson(v).dump()));
        REQUIRE(w.has_zones);
        GameState r = FreshZn();
        (void)duel::Project(r, w);
        REQUIRE((r.duel_send_zones & duel::kZoneRecvHand) != 0);
        duel::ResampleOpponentHidden(r, k);
        std::vector<std::string> m = StoneBrainNameMenu(r, 0);
        std::sort(m.begin(), m.end());
        return m;
    };
    GameState o = FreshZn();
    o.players[0].hand = { CardZn("Lightning Bolt", 11, /*known=*/true), CardZn("Counterspell", 12), CardZn("Forest", 13) };
    for (const auto& [nm, n] : std::vector<std::pair<std::string, int>>{
             { "Island", 21 }, { "Mountain", 22 }, { "Brainstorm", 23 }, { "Forest", 24 } })
    { o.players[0].library.push_back(CardZn(nm, n)); }
    o.players[0].graveyard = { CardZn("Ponder", 31) };
    PutZn(o, "Swamp", 41, CardType::Land);            // public only (battlefield): not a Stone Brain zone
    o.exile.push_back(CardZn("Llanowar Elves", 42));  // public only (exile)
    duel::ArmCrossSide(o, { CardZn("The Stone Brain", 1) });
    REQUIRE((o.duel_send_zones & duel::kZoneHand) != 0);

    std::vector<std::string> want = { "", "Brainstorm", "Counterspell", "Forest", "Island", "Lightning Bolt", "Mountain",
                                      "Ponder" };
    std::sort(want.begin(), want.end());
    const std::vector<std::string> m0 = menu_of(o, 0);
    CHECK(m0 == want);
    for (int k = 1; k <= 4; ++k) { CHECK(menu_of(o, k) == m0); }   // the chance node re-deals; the names stand

    // A different REAL hidden hand with the same open list (Counterspell in the library, Island in hand): same menu.
    GameState o2 = o;
    o2.players[0].hand[1] = CardZn("Island", 12);
    o2.players[0].library = Library{};
    for (const auto& [nm, n] : std::vector<std::pair<std::string, int>>{
             { "Counterspell", 21 }, { "Mountain", 22 }, { "Brainstorm", 23 }, { "Forest", 24 } })
    { o2.players[0].library.push_back(CardZn(nm, n)); }
    CHECK(menu_of(o2, 0) == m0);
    CHECK(menu_of(o2, 3) == m0);
}
