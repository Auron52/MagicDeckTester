// DONATE: THE KEEP BUCKETS AND THE CONTROL-SPELL PRUNE (USER 2026-12-09; docs/design/donate-keep-buckets.md).
//   * donatebuckets::DonateBucketRank -- every bucket and substitute, the caps counting the battlefield, the
//     lands-vs-cantrips swap on whether both pieces are held, the delve fuel and the kill-spell condition;
//   * the control-spell prune (offered / not offered, and the human-play / unpruned bypass);
//   * the consumers: Ponder's keep / shuffle and order, Preordain's top / bottom split, verdicts and kept order,
//     the cleanup discard (restricted vs ordering only), Brainstorm's put-back and Dig's take ranking.
// Every negative case has a positive control arm.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace
{
const CardDefinition& DbDef(const std::string& name)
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

int g_ndb = 71000;
Card DbCard(const std::string& name)
{
    Card c = DbDef(name).card;
    c.m_number = g_ndb++;
    return c;
}
void DbPut(GameState& s, const std::string& name, int controller = 0)
{
    Permanent p;
    p.card             = DbCard(name);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
}
void DbToken(GameState& s, int controller)
{
    Permanent p;
    p.card.m_name = "1/1 Token";
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power     = 1;
    p.card.m_toughness = 1;
    p.card.m_number    = g_ndb++;
    p.is_token         = true;
    p.def_absent       = true;
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
}
GameState DbBoard(int islands, std::initializer_list<const char*> hand)
{
    DbDef("Island");
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (int k = 0; k < islands; ++k) { DbPut(s, "Island"); }
    for (const char* n : hand) { s.players[0].hand.push_back(DbCard(n)); }
    for (int k = 0; k < 6; ++k) { s.players[0].library.push_back(DbCard("Island")); }
    return s;
}
std::vector<Card> DbLook(std::initializer_list<const char*> names)
{
    std::vector<Card> v;
    for (const char* n : names) { v.push_back(DbCard(n)); }
    return v;
}
int HandBucket(const donatebuckets::Rank& r, int hand_index)
{
    for (const donatebuckets::Entry& e : r.entries) { if (e.hand_index == hand_index) { return e.bucket; } }
    return -1;
}
int LookBucket(const donatebuckets::Rank& r, int look_index)
{
    for (const donatebuckets::Entry& e : r.entries) { if (e.look_index == look_index) { return e.bucket; } }
    return -1;
}
std::string HandName(const GameState& s, int i) { return s.players[0].hand[static_cast<std::size_t>(i)].m_name.str(); }

// Per-job lever overrides for one test scope (the batch's mechanism), cleared on exit.
struct DbArm
{
    explicit DbArm(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (const auto& [slot, on] : v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(on); } }
    ~DbArm() { heurarm::Clear(); }
};
}   // namespace

using namespace donatebuckets;

TEST_CASE("Donate buckets: each bucket, the order inside the cantrips, fodder; both pieces held merges lands into bucket 3")
{
    // 1 Island out: the next two drops are bucket 3 (min(5, 1+2) - 1 = 2), one more is bucket 7 (up to 5).
    GameState s = DbBoard(1, { "Illusions of Grandeur", "Donate", "Island", "Island", "Island", "Gitaxian Probe",
                               "Preordain", "Ponder", "Brainstorm", "Thoughtseize", "Memory Lapse" });
    const Rank r = DonateBucketRank(s, 0);
    CHECK(r.win_filled);
    CHECK(r.exchange_filled);
    CHECK(r.pieces);
    CHECK_FALSE(r.persecutor_win);
    CHECK(HandBucket(r, 0) == kWin);
    CHECK(HandBucket(r, 1) == kExchange);
    CHECK(HandBucket(r, 2) == kLandsFirst);
    CHECK(HandBucket(r, 3) == kLandsFirst);
    CHECK(HandBucket(r, 4) == kLandsRest);
    for (int i = 5; i <= 8; ++i) { CHECK(HandBucket(r, i) == kCantrip); }
    CHECK(HandBucket(r, 9) == kFodder);
    CHECK(HandBucket(r, 10) == kFodder);
    // Shed order: the two dead spells, then the cantrips Probe < Preordain < Ponder < Brainstorm, then the lands
    // (bucket 7 merged into 3 with both pieces held: the later Island goes first), Donate, Illusions last.
    const std::vector<int> shed = ShedOrder(r);
    REQUIRE(shed.size() == 11);
    CHECK(((HandName(s, shed[0]) == "Memory Lapse" && HandName(s, shed[1]) == "Thoughtseize")
           || (HandName(s, shed[0]) == "Thoughtseize" && HandName(s, shed[1]) == "Memory Lapse")));
    CHECK(HandName(s, shed[2]) == "Gitaxian Probe");
    CHECK(HandName(s, shed[3]) == "Preordain");
    CHECK(HandName(s, shed[4]) == "Ponder");
    CHECK(HandName(s, shed[5]) == "Brainstorm");
    CHECK(shed[6] == 4);
    CHECK(HandName(s, shed[9]) == "Donate");
    CHECK(HandName(s, shed[10]) == "Illusions of Grandeur");
}

TEST_CASE("Donate buckets: a piece missing -> cantrips rank ahead of lands beyond the next 2")
{
    // No Donate (and no Puca): bucket 2 is empty, so the third Island (bucket 7) sheds before any cantrip.
    GameState s = DbBoard(1, { "Illusions of Grandeur", "Island", "Island", "Island", "Gitaxian Probe" });
    const Rank r = DonateBucketRank(s, 0);
    CHECK(r.win_filled);
    CHECK_FALSE(r.exchange_filled);
    CHECK_FALSE(r.pieces);
    CHECK(HandBucket(r, 3) == kLandsRest);
    const std::vector<int> shed = ShedOrder(r);
    CHECK(shed.front() == 3);                          // the bucket-7 Island
    CHECK(HandName(s, shed[1]) == "Gitaxian Probe");   // then the cantrip, ahead of the next-two lands
    // Control: with Donate added both pieces are held and the Probe sheds before every land.
    GameState t = DbBoard(1, { "Illusions of Grandeur", "Island", "Island", "Island", "Gitaxian Probe", "Donate" });
    const std::vector<int> shed2 = ShedOrder(DonateBucketRank(t, 0));
    CHECK(HandName(t, shed2.front()) == "Gitaxian Probe");
}

TEST_CASE("Donate buckets: the caps count the battlefield")
{
    // An Illusions we control fills bucket 1: the hand copy is fodder.
    GameState s = DbBoard(2, { "Illusions of Grandeur", "Donate" });
    DbPut(s, "Illusions of Grandeur");
    Rank r = DonateBucketRank(s, 0);
    CHECK(r.win_filled);
    CHECK(HandBucket(r, 0) == kFodder);
    CHECK(HandBucket(r, 1) == kExchange);
    // Control: without it the hand copy is the win piece.
    GameState c = DbBoard(2, { "Illusions of Grandeur", "Donate" });
    CHECK(HandBucket(DonateBucketRank(c, 0), 0) == kWin);
    // Five lands out: every hand land is fodder (beyond 5).
    GameState f = DbBoard(5, { "Island", "Swamp" });
    r = DonateBucketRank(f, 0);
    CHECK(HandBucket(r, 0) == kFodder);
    CHECK(HandBucket(r, 1) == kFodder);
    // Four out: one more land (bucket 3), the second is beyond 5.
    GameState g = DbBoard(4, { "Island", "Swamp" });
    r = DonateBucketRank(g, 0);
    CHECK(HandBucket(r, 0) == kLandsFirst);
    CHECK(HandBucket(r, 1) == kFodder);
    // None out: two in bucket 3, three more in bucket 7, the sixth is fodder.
    GameState h = DbBoard(0, { "Island", "Island", "Island", "Island", "Island", "Island" });
    r = DonateBucketRank(h, 0);
    CHECK(HandBucket(r, 0) == kLandsFirst);
    CHECK(HandBucket(r, 1) == kLandsFirst);
    CHECK(HandBucket(r, 2) == kLandsRest);
    CHECK(HandBucket(r, 4) == kLandsRest);
    CHECK(HandBucket(r, 5) == kFodder);
}

TEST_CASE("Donate buckets: the substitutes (Persecutor for Illusions; Puca's Mischief for Donate only with a target)")
{
    // No Illusions anywhere: the Persecutor holds bucket 1; a second copy is fodder.
    GameState s = DbBoard(3, { "Abyssal Persecutor", "Abyssal Persecutor" });
    Rank r = DonateBucketRank(s, 0);
    CHECK(r.persecutor_win);
    CHECK(HandBucket(r, 0) == kWin);
    CHECK(HandBucket(r, 1) == kFodder);
    // An Illusions in hand: the Persecutor is not a substitute.
    GameState t = DbBoard(3, { "Abyssal Persecutor", "Illusions of Grandeur" });
    r = DonateBucketRank(t, 0);
    CHECK_FALSE(r.persecutor_win);
    CHECK(HandBucket(r, 0) == kFodder);
    CHECK(HandBucket(r, 1) == kWin);
    // A Persecutor we control (no Illusions): bucket 1 is filled from the battlefield.
    GameState u = DbBoard(3, { "Abyssal Persecutor" });
    DbPut(u, "Abyssal Persecutor");
    r = DonateBucketRank(u, 0);
    CHECK(r.win_filled);
    CHECK(r.persecutor_win);
    CHECK(HandBucket(r, 0) == kFodder);
    // Puca's Mischief: fodder while the opponent has no nonland permanent...
    GameState p = DbBoard(3, { "Puca's Mischief" });
    r = DonateBucketRank(p, 0);
    CHECK_FALSE(r.exchange_filled);
    CHECK(HandBucket(r, 0) == kFodder);
    // ...bucket 2 once it has one...
    DbToken(p, 1);
    r = DonateBucketRank(p, 0);
    CHECK(r.exchange_filled);
    CHECK(HandBucket(r, 0) == kExchange);
    // ...and fodder beside a Donate.
    GameState q = DbBoard(3, { "Puca's Mischief", "Donate" });
    DbToken(q, 1);
    r = DonateBucketRank(q, 0);
    CHECK(HandBucket(r, 0) == kFodder);
    CHECK(HandBucket(r, 1) == kExchange);
}

TEST_CASE("Donate buckets: one delve spell when graveyard + cantrips >= 4; one kill spell only with a Persecutor")
{
    GameState s = DbBoard(3, { "Dig Through Time", "Brainstorm" });
    Rank r = DonateBucketRank(s, 0);
    CHECK(HandBucket(r, 0) == kFodder);   // 0 + 1 < 4
    for (int k = 0; k < 3; ++k) { s.players[0].graveyard.push_back(DbCard("Island")); }
    r = DonateBucketRank(s, 0);
    CHECK(HandBucket(r, 0) == kDelve);    // 3 + 1 >= 4
    s.players[0].hand.push_back(DbCard("Treasure Cruise"));
    r = DonateBucketRank(s, 0);
    CHECK(HandBucket(r, 2) == kFodder);   // the second delve spell
    // Kill spells: fodder with no Persecutor...
    GameState k = DbBoard(3, { "Innocent Blood", "Illusions of Grandeur" });
    CHECK(HandBucket(DonateBucketRank(k, 0), 0) == kFodder);
    // ...bucket 6 while a Persecutor holds bucket 1 (no Illusions), one copy only...
    GameState m = DbBoard(3, { "Innocent Blood", "Toxic Deluge", "Abyssal Persecutor" });
    r = DonateBucketRank(m, 0);
    CHECK(HandBucket(r, 0) == kKill);
    CHECK(HandBucket(r, 1) == kFodder);
    // ...and while we control a Persecutor even with an Illusions holding bucket 1.
    GameState n = DbBoard(3, { "Innocent Blood", "Illusions of Grandeur" });
    DbPut(n, "Abyssal Persecutor");
    CHECK(HandBucket(DonateBucketRank(n, 0), 0) == kKill);
}

TEST_CASE("Donate control-spell prune: Thoughtseize / Memory Lapse never, Innocent Blood only with our Persecutor")
{
    GameState s = DbBoard(3, {});
    const CardDefinition& ts = DbDef("Thoughtseize");
    const CardDefinition& ml = DbDef("Memory Lapse");
    const CardDefinition& ib = DbDef("Innocent Blood");
    const CardDefinition& dn = DbDef("Donate");
    const CardDefinition& pd = DbDef("Ponder");
    // The prune LIVE.
    CHECK_FALSE(ControlCastOffered(s, 0, ts, true));
    CHECK_FALSE(ControlCastOffered(s, 0, ml, true));
    CHECK_FALSE(ControlCastOffered(s, 0, ib, true));
    CHECK(ControlCastOffered(s, 0, dn, true));
    CHECK(ControlCastOffered(s, 0, pd, true));
    // Not live (lever off, human play, unpruned): everything offered.
    CHECK(ControlCastOffered(s, 0, ts, false));
    CHECK(ControlCastOffered(s, 0, ml, false));
    CHECK(ControlCastOffered(s, 0, ib, false));
    // Innocent Blood with our Persecutor out; an OPPONENT's Persecutor does not count.
    GameState o = DbBoard(3, {});
    DbPut(o, "Abyssal Persecutor", 1);
    CHECK_FALSE(ControlCastOffered(o, 0, ib, true));
    DbPut(s, "Abyssal Persecutor");
    CHECK(ControlCastOffered(s, 0, ib, true));
    CHECK_FALSE(ControlCastOffered(s, 0, ts, true));
    // Through the provider: the lever decides (outside human play / the unpruned audit).
    DonateProvider prov;
    GameState t = DbBoard(3, {});
    {
        DbArm off{{heurarm::DONATE_CONTROL_PRUNE, 0}};
        CHECK(prov.OffersCastNow(t, 0, ts));
        CHECK(prov.OffersCastNow(t, 0, ib));
    }
    {
        DbArm on{{heurarm::DONATE_CONTROL_PRUNE, 1}};
        const bool bypass = HumanPlayActive() || DecisionUnpruned();   // process-static; the normal unit run: false
        CHECK(prov.OffersCastNow(t, 0, ts) == bypass);
        CHECK(prov.OffersCastNow(t, 0, ib) == bypass);
        CHECK(prov.OffersCastNow(t, 0, dn));
        CHECK(prov.OffersCastNow(s, 0, ib));   // Persecutor out
    }
}

TEST_CASE("Donate buckets: Ponder keeps in bucket order or shuffles; the restriction prunes its fan to that pick")
{
    DonateProvider prov;
    // 1 Island out, two in hand (the next two drops): a looked Island is bucket 7; with the looked Illusions and the
    // held Donate both pieces are present, so it ranks as bucket 3, ahead of nothing but behind the Illusions.
    GameState s = DbBoard(1, { "Donate", "Island", "Island" });
    const std::vector<Card> look = DbLook({ "Thoughtseize", "Illusions of Grandeur", "Island" });
    const bool unpruned = HumanPlayActive() || DecisionUnpruned();
    {
        DbArm off{{heurarm::DONATE_KEEP_BUCKETS, 0}};
        CHECK_FALSE(prov.ReorderSingleCandidate(s));
    }
    DbArm on{{heurarm::DONATE_KEEP_BUCKETS, 1}};
    const Rank r = DonateBucketRank(s, 0, &look);
    CHECK(LookBucket(r, 0) == kFodder);
    CHECK(LookBucket(r, 1) == kWin);
    CHECK(LookBucket(r, 2) == kLandsRest);
    TopDisposition d = prov.TopDispositionPick(s, look, LookKind::Reorder, -1);
    CHECK_FALSE(d.shuffle);
    CHECK(d.top_order == std::vector<int>{ 1, 2, 0 });
    CHECK(prov.KeepReorderTop(s, look));
    // A forced shuffle is honoured (the searched keep-vs-shuffle pin).
    CHECK(prov.TopDispositionPick(s, look, LookKind::Reorder, 0).shuffle);
    // Nothing fills an open bucket -> shuffle (and a forced keep still orders them).
    const std::vector<Card> dead = DbLook({ "Thoughtseize", "Memory Lapse", "Donate" });
    CHECK(prov.TopDispositionPick(s, dead, LookKind::Reorder, -1).shuffle);
    CHECK_FALSE(prov.KeepReorderTop(s, dead));
    d = prov.TopDispositionPick(s, dead, LookKind::Reorder, 1);
    CHECK_FALSE(d.shuffle);
    CHECK(d.top_order.size() == 3);
    // The restriction (ON under the buckets) prunes the fan; =0 is ordering only.
    CHECK(prov.ReorderSingleCandidate(s) == !unpruned);
    {
        DbArm ord{{heurarm::DONATE_KEEP_BUCKETS, 1}, {heurarm::DONATE_BUCKET_RESTRICT, 0}};
        CHECK_FALSE(prov.ReorderSingleCandidate(s));
        CHECK(prov.TopDispositionPick(s, look, LookKind::Reorder, -1).top_order == std::vector<int>{ 1, 2, 0 });
    }
}

TEST_CASE("Donate buckets: Preordain keeps the bucket fillers on top in bucket order; firm verdicts and kept order")
{
    DonateProvider prov;
    // Two lands out, Illusions + Donate held: a looked Island fills bucket 3; Thoughtseize is fodder.
    GameState s = DbBoard(2, { "Illusions of Grandeur", "Donate" });
    const std::vector<Card> look = DbLook({ "Thoughtseize", "Island" });
    const Card ts = look[0], isl = look[1];
    const bool unpruned = HumanPlayActive() || DecisionUnpruned();
    {
        DbArm off{{heurarm::DONATE_KEEP_BUCKETS, 0}};
        CHECK(prov.ScryVerdict(s, ts) == -1);
        std::vector<int> kept{ 0, 1 };
        CHECK_FALSE(prov.ScryKeptOrder(s, look, kept));
    }
    DbArm on{{heurarm::DONATE_KEEP_BUCKETS, 1}};
    TopDisposition d = prov.TopDispositionPick(s, look, LookKind::Scry, -1);
    CHECK_FALSE(d.shuffle);
    CHECK(d.top_order == std::vector<int>{ 1 });
    if (!unpruned)
    {
        CHECK(prov.ScryVerdict(s, ts) == 0);
        CHECK(prov.ScryVerdict(s, isl) == 1);
        // A held Illusions makes a looked one fodder (cap 1, counting the hand).
        CHECK(prov.ScryVerdict(s, DbCard("Illusions of Grandeur")) == 0);
        // The kept order is the buckets': the win piece above a cantrip.
        const std::vector<Card> two = DbLook({ "Ponder", "Illusions of Grandeur" });
        GameState t = DbBoard(2, { "Donate" });
        std::vector<int> kept{ 0, 1 };
        CHECK(prov.ScryKeptOrder(t, two, kept));
        CHECK(kept == std::vector<int>{ 1, 0 });
        CHECK(prov.TopDispositionPick(t, two, LookKind::Scry, -1).top_order == std::vector<int>{ 1, 0 });
    }
    // Ordering only: no firm verdict, no firm order -- the pick is still the buckets'.
    DbArm ord{{heurarm::DONATE_KEEP_BUCKETS, 1}, {heurarm::DONATE_BUCKET_RESTRICT, 0}};
    CHECK(prov.ScryVerdict(s, ts) == -1);
    std::vector<int> kept{ 0, 1 };
    CHECK_FALSE(prov.ScryKeptOrder(s, look, kept));
    CHECK(prov.TopDispositionPick(s, look, LookKind::Scry, -1).top_order == std::vector<int>{ 1 });
}

TEST_CASE("Donate buckets: the cleanup discard sheds fodder first; one candidate under the restriction")
{
    DonateProvider prov;
    GameState s = DbBoard(2, { "Ponder", "Island", "Thoughtseize", "Illusions of Grandeur", "Donate", "Brainstorm",
                               "Island", "Island", "Preordain" });
    const bool unpruned = HumanPlayActive() || DecisionUnpruned();
    DbArm on{{heurarm::DONATE_KEEP_BUCKETS, 1}};
    std::vector<int> c = prov.CleanupDiscardCandidates(s, nullptr);
    REQUIRE_FALSE(c.empty());
    CHECK(HandName(s, c.front()) == "Thoughtseize");
    CHECK(c.size() == (unpruned ? s.players[0].hand.size() : 1u));
    CHECK_FALSE(prov.CleanupDiscardShedStable());
    const std::vector<int> order = prov.CleanupDiscardShedOrder(s, nullptr);
    REQUIRE(order.size() == s.players[0].hand.size());
    CHECK(HandName(s, order[0]) == "Thoughtseize");
    CHECK(HandName(s, order.back()) == "Illusions of Grandeur");
    // Ordering only: the full order is the candidate set.
    DbArm ord{{heurarm::DONATE_KEEP_BUCKETS, 1}, {heurarm::DONATE_BUCKET_RESTRICT, 0}};
    c = prov.CleanupDiscardCandidates(s, nullptr);
    CHECK(c.size() == s.players[0].hand.size());
    CHECK(HandName(s, c.front()) == "Thoughtseize");
}

TEST_CASE("Donate buckets: Brainstorm's put-back and Dig's take follow the buckets only under their own lever")
{
    DonateProvider prov;
    GameState s = DbBoard(2, { "Illusions of Grandeur", "Thoughtseize", "Donate", "Gitaxian Probe", "Island" });
    // The buckets alone leave the put-back on the GENERIC shed order (each lever moves its own consumer).
    std::vector<int> generic;
    {
        DbArm off{{heurarm::DONATE_KEEP_BUCKETS, 0}, {heurarm::DONATE_PUTBACK_BUCKETS, 0}};
        generic = prov.PutBackRanking(s, 0);
        CHECK_FALSE(prov.PutBackRankingPerCard(s));
    }
    {
        DbArm b{{heurarm::DONATE_KEEP_BUCKETS, 1}, {heurarm::DONATE_PUTBACK_BUCKETS, 0}};
        CHECK(prov.PutBackRanking(s, 0) == generic);
    }
    DbArm pb{{heurarm::DONATE_PUTBACK_BUCKETS, 1}};
    const std::vector<int> rk = prov.PutBackRanking(s, 0);
    REQUIRE(rk.size() == 5);
    CHECK(HandName(s, rk[0]) == "Thoughtseize");
    CHECK(HandName(s, rk[1]) == "Gitaxian Probe");
    CHECK(HandName(s, rk[4]) == "Illusions of Grandeur");
    CHECK(prov.PutBackRankingPerCard(s));
    // Dig Through Time's take: the seven ranked best first over hand + look (a held Illusions makes a looked one
    // fodder; the Donate is missing from this hand).
    GameState t = DbBoard(2, { "Illusions of Grandeur" });
    const std::vector<Card> look = DbLook({ "Thoughtseize", "Illusions of Grandeur", "Ponder", "Donate", "Island",
                                            "Memory Lapse", "Brainstorm" });
    const std::vector<int> take = prov.LookTakeRanking(t, look);
    REQUIRE(take.size() == 7);
    CHECK(take[0] == 3);   // Donate (bucket 2)
    CHECK(take[1] == 4);   // Island (bucket 3: the next two drops)
    CHECK(take[2] == 6);   // Brainstorm
    CHECK(take[3] == 2);   // Ponder
}
