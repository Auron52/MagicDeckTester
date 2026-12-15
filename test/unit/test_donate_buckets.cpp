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
#include "ai/TurnSolver.h"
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
    // Illusions plus Donate wins on the opponent's upkeep. Shed the spare Persecutor first:
    // if we cast and retained it, its lock would instead prevent that opponent loss.
    GameState td = DbBoard(3, { "Illusions of Grandeur", "Donate", "Abyssal Persecutor" });
    r = DonateBucketRank(td, 0);
    CHECK(HandBucket(r, 2) == kFodder);
    CHECK(ShedOrder(r).front() == 2);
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
        DbArm off{{heurarm::DONATE_KEEP_BUCKETS, 0}, {heurarm::DONATE_PUTBACK_BUCKETS, 0},
                  {heurarm::DONATE_BRAINSTORM_DISCARD, 0}};
        generic = prov.PutBackRanking(s, 0);
        CHECK_FALSE(prov.PutBackRankingPerCard(s));
    }
    {
        DbArm b{{heurarm::DONATE_KEEP_BUCKETS, 1}, {heurarm::DONATE_PUTBACK_BUCKETS, 0},
                {heurarm::DONATE_BRAINSTORM_DISCARD, 0}};
        CHECK(prov.PutBackRanking(s, 0) == generic);
    }
    DbArm pb{{heurarm::DONATE_PUTBACK_BUCKETS, 1}, {heurarm::DONATE_BRAINSTORM_DISCARD, 0}};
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

TEST_CASE("Donate buckets: MTG_DONATE_FETCH_FIRST -- a fetch takes the land slot first; a looked fetch never displaces a held land")
{
    // 4 lands out: ONE land slot left (bucket 3: min(5, 4+2) - 4 = 1).
    GameState s = DbBoard(4, { "Island", "Polluted Delta" });
    {
        DbArm off{{heurarm::DONATE_FETCH_FIRST, 0}};
        const Rank r = DonateBucketRank(s, 0);
        CHECK(HandBucket(r, 0) == kLandsFirst);   // pool order: the Island first
        CHECK(HandBucket(r, 1) == kFodder);
        CHECK(ShedOrder(r).front() == 1);
    }
    DbArm on{{heurarm::DONATE_FETCH_FIRST, 1}};
    const Rank r = DonateBucketRank(s, 0);
    CHECK(HandBucket(r, 1) == kLandsFirst);       // the fetch takes the slot
    CHECK(HandBucket(r, 0) == kFodder);
    CHECK(ShedOrder(r).front() == 0);             // the Island is shed first
    // Inside one bucket the fetch keys above the basic (2 slots: both lands keep, the Island sheds first).
    GameState t = DbBoard(3, { "Polluted Delta", "Island" });
    const Rank rt = DonateBucketRank(t, 0);
    CHECK(HandBucket(rt, 0) == kLandsFirst);
    CHECK(HandBucket(rt, 1) == kLandsFirst);
    CHECK(ShedOrder(rt).front() == 1);
    // A looked fetch does not displace a held land: hand cards take the slot first.
    GameState u = DbBoard(4, { "Island" });
    const std::vector<Card> look = DbLook({ "Flooded Strand" });
    const Rank ru = DonateBucketRank(u, 0, &look);
    CHECK(HandBucket(ru, 0) == kLandsFirst);
    CHECK(LookBucket(ru, 0) == kFodder);
}

TEST_CASE("Donate buckets: MTG_DONATE_FETCH_FIRST -- a fetch counts toward the delve fuel")
{
    // Graveyard 0, two cantrips: unfuelled (2 < 4) without the lever; + two fetches = 4 with it.
    GameState s = DbBoard(1, { "Dig Through Time", "Brainstorm", "Ponder", "Polluted Delta", "Flooded Strand" });
    {
        DbArm off{{heurarm::DONATE_FETCH_FIRST, 0}};
        CHECK(HandBucket(DonateBucketRank(s, 0), 0) == kFodder);
    }
    DbArm on{{heurarm::DONATE_FETCH_FIRST, 1}};
    CHECK(HandBucket(DonateBucketRank(s, 0), 0) == kDelve);
}

TEST_CASE("Donate Illusions pay prune: our cumulative upkeep is offered PAY only; the first-upkeep fallback keeps decline")
{
    const CardDefinition& il = DbDef("Illusions of Grandeur");
    const CardDefinition& is = DbDef("Island");
    // The pure verdict.
    CHECK_FALSE(IllusionsDeclineOffered(il, 1, 1, false));
    CHECK_FALSE(IllusionsDeclineOffered(il, 1, 0, true));    // our only copy
    CHECK_FALSE(IllusionsDeclineOffered(il, 2, 1, true));    // not its first upkeep
    CHECK(IllusionsDeclineOffered(il, 1, 1, true));
    CHECK(IllusionsDeclineOffered(is, 3, 0, false));          // not an Illusions: untouched
    // Through the echo axis's boundary fan: an Illusions we cast this turn, another one in hand.
    DonateProvider prov;
    GameState s = DbBoard(4, { "Illusions of Grandeur" });
    s.m_provider = &prov;
    DbPut(s, "Illusions of Grandeur");
    s.battlefield.back().entered_this_turn = true;
    const std::vector<int> both{ EchoPinPack(1, 0), EchoPinPack(1, 1) };
    const std::vector<int> pay{ EchoPinPack(1, 0) };
    const bool unpruned = DecisionUnpruned();   // process-static; the normal unit run: false
    {
        DbArm off{{heurarm::ECHO_AXIS, 1}, {heurarm::DONATE_ILLUSIONS_PAY, 0}};
        CHECK_FALSE(prov.EchoInvertRestrictLive(s));
        CHECK(TurnSolver::EchoBoundaryPinsForTest(s) == both);
    }
    {
        DbArm on{{heurarm::ECHO_AXIS, 1}, {heurarm::DONATE_ILLUSIONS_PAY, 1}};
        CHECK(prov.EchoInvertRestrictLive(s) == !unpruned);
        CHECK(TurnSolver::EchoBoundaryPinsForTest(s) == (unpruned ? both : pay));
    }
    {
        DbArm first{{heurarm::ECHO_AXIS, 1}, {heurarm::DONATE_ILLUSIONS_PAY, 1}, {heurarm::DONATE_ILLUSIONS_DECLINE_FIRST, 1}};
        CHECK(TurnSolver::EchoBoundaryPinsForTest(s) == both);   // first upkeep, a copy in hand
        GameState only = s;
        only.players[0].hand.clear();
        CHECK(TurnSolver::EchoBoundaryPinsForTest(only) == (unpruned ? both : pay));   // our only copy
        GameState aged = s;
        aged.battlefield.back().age_counters = 1;   // its next upkeep is its second
        CHECK(TurnSolver::EchoBoundaryPinsForTest(aged) == (unpruned ? both : pay));
    }
    // A main-1 plan that CASTS the Illusions: the enumeration-time fan follows the same verdict.
    GameState m = DbBoard(4, { "Illusions of Grandeur" });
    m.m_provider = &prov;
    auto casts_pins = [&](const GameState& g)
    {
        std::vector<int> pins;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(g, true))
        {
            bool casts = false;
            for (const Action& a : p.actions) { if (a.card_name.str() == "Illusions of Grandeur") { casts = true; } }
            if (casts && std::find(pins.begin(), pins.end(), p.echo_choice) == pins.end()) { pins.push_back(p.echo_choice); }
        }
        std::sort(pins.begin(), pins.end());
        return pins;
    };
    {
        DbArm off{{heurarm::ECHO_AXIS, 1}, {heurarm::DONATE_ILLUSIONS_PAY, 0}};
        CHECK(casts_pins(m) == both);
    }
    {
        DbArm on{{heurarm::ECHO_AXIS, 1}, {heurarm::DONATE_ILLUSIONS_PAY, 1}};
        CHECK(casts_pins(m) == (unpruned ? both : pay));
    }
}

TEST_CASE("Donate section 5: the land drop AFTER Brainstorm / Ponder is already a searched position (no new axis)")
{
    // The USER: "We just might want to play the land after brainstorm or ponder." Donate has no LandOrderMatters, so
    // every land plan plays its land FIRST -- but the no-land ("defer") family is enumerated beside them, and a cantrip's
    // draw opens the hand-entry breakpoint whose continuation re-solves the rest of the main, land drop included. So
    // "Brainstorm, then play and crack the fetch" is reachable today; this pins the half that lives in the root list:
    // the cantrip is offered both after a land (land-first) and with the drop still open (no land).
    DonateProvider prov;
    GameState s = DbBoard(1, { "Polluted Delta", "Brainstorm", "Ponder" });
    s.m_provider = &prov;
    bool bs_land = false, bs_open = false, pd_land = false, pd_open = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.card_name.str() == "Brainstorm") { (p.land_to_play.empty() ? bs_open : bs_land) = true; }
            if (a.card_name.str() == "Ponder")     { (p.land_to_play.empty() ? pd_open : pd_land) = true; }
        }
    }
    CHECK(bs_land);
    CHECK(bs_open);
    CHECK(pd_land);
    CHECK(pd_open);
}

// THE HUMAN'S STATIC CANTRIP DEFAULTS (USER 2026-12-15, asked "Donate tie fallback: generic rule vs keep buckets?":
// "Is this just for the viewer? If so, yes we should use the keep buckets."). The play viewer's / claude-play's
// Ponder and Preordain frames default to the bucket disposition whatever MTG_DONATE_KEEP_BUCKETS says (that lever
// governs autonomous play and stays OFF); each case pins the generic rule's different answer beside it. A Brainstorm
// second put-back whose default card the human already put on top falls back along the bucket ranking.
TEST_CASE("Donate human cantrip defaults: Ponder / Preordain frames show the keep buckets; Brainstorm's second slot falls back along them")
{
    DonateProvider prov;
    DbArm off{{heurarm::DONATE_KEEP_BUCKETS, 0}, {heurarm::DONATE_PONDER_KEEP_SHUFFLE, 0}};
    TopDisposition d;
    // Ponder over Thoughtseize, Illusions, Island (1 Island out, Donate + two Islands held): the buckets keep in bucket
    // order (Illusions = bucket 1, the Island = lands, Thoughtseize = fodder); the generic rule keeps in look order.
    GameState s = DbBoard(1, { "Donate", "Island", "Island" });
    const std::vector<Card> look = DbLook({ "Thoughtseize", "Illusions of Grandeur", "Island" });
    REQUIRE(prov.HumanLookDefault(s, look, LookKind::Reorder, d));
    CHECK_FALSE(d.shuffle);
    CHECK(d.top_order == std::vector<int>{ 1, 2, 0 });
    const TopDisposition g = prov.TopDispositionPick(s, look, LookKind::Reorder, -1);
    CHECK_FALSE(g.shuffle);
    CHECK(g.top_order == std::vector<int>{ 0, 1, 2 });
    // ...the same as the buckets' own autonomous pick when the lever is on.
    {
        DbArm on{{heurarm::DONATE_KEEP_BUCKETS, 1}};
        CHECK(prov.TopDispositionPick(s, look, LookKind::Reorder, -1).top_order == d.top_order);
    }
    // Nothing fills an open bucket -> the human default shuffles; the generic rule keeps all three.
    const std::vector<Card> dead = DbLook({ "Thoughtseize", "Memory Lapse", "Donate" });
    REQUIRE(prov.HumanLookDefault(s, dead, LookKind::Reorder, d));
    CHECK(d.shuffle);
    CHECK_FALSE(prov.TopDispositionPick(s, dead, LookKind::Reorder, -1).shuffle);
    // Preordain over Thoughtseize, Island (2 lands out, Illusions + Donate held): the buckets keep the Island (a land
    // slot) and bottom Thoughtseize; the generic rule keeps the nonland and bottoms the land.
    GameState t = DbBoard(2, { "Illusions of Grandeur", "Donate" });
    const std::vector<Card> two = DbLook({ "Thoughtseize", "Island" });
    REQUIRE(prov.HumanLookDefault(t, two, LookKind::Scry, d));
    CHECK(d.top_order == std::vector<int>{ 1 });
    CHECK(prov.TopDispositionPick(t, two, LookKind::Scry, -1).top_order == std::vector<int>{ 0 });
    // Preordain over Ponder, Illusions with only Donate held: both fill a bucket, the win piece above the cantrip.
    GameState u = DbBoard(2, { "Donate" });
    const std::vector<Card> pi = DbLook({ "Ponder", "Illusions of Grandeur" });
    REQUIRE(prov.HumanLookDefault(u, pi, LookKind::Scry, d));
    CHECK(d.top_order == std::vector<int>{ 1, 0 });
    // Other look kinds keep the engine's rule.
    CHECK_FALSE(prov.HumanLookDefault(s, look, LookKind::Surveil, d));
    // The generic provider never overrides the human default.
    GenericProvider gen;
    CHECK_FALSE(gen.HumanLookDefault(s, look, LookKind::Reorder, d));
    CHECK_FALSE(gen.HumanPutBackRankedFallback(s));

    // BRAINSTORM: hand after the draws Illusions, Thoughtseize, Donate, Gitaxian Probe, Island (2 Islands out). The
    // rule puts back Thoughtseize (fodder) deepest and Gitaxian Probe on top. The human puts Thoughtseize on TOP; the
    // second slot used to default to the first card in hand (Illusions) and now to the most expendable left (Probe).
    REQUIRE(prov.HumanPutBackRankedFallback(s));
    GameState b = DbBoard(2, { "Illusions of Grandeur", "Thoughtseize", "Donate", "Gitaxian Probe", "Island" });
    b.players[1].life = 20;
    b.m_provider = &prov;   // the deck's provider (ResolveProvider reads it)
    std::vector<std::string> defaults;
    DigChooser dc = [&defaults](const GameState&, int, const std::string&, const std::vector<Card>& ex,
                                const std::vector<int>&, int hp) -> int
    {
        defaults.push_back(ex[static_cast<std::size_t>(hp)].m_name.str());
        if (defaults.size() == 1)   // the top slot: put Thoughtseize there
        { for (std::size_t e = 0; e < ex.size(); ++e) { if (ex[e].m_name.str() == "Thoughtseize") { return static_cast<int>(e); } } }
        return hp;
    };
    {
        struct Scope { DigChooser* prev; explicit Scope(DigChooser* c) : prev(g_play_dig_chooser) { g_play_dig_chooser = c; }
                       ~Scope() { g_play_dig_chooser = prev; } } scope(&dc);
        ResolvePutBackFromHand(b, 0, 2, "Brainstorm");
    }
    REQUIRE(defaults.size() == 2);
    CHECK(defaults[0] == "Gitaxian Probe");
    CHECK(defaults[1] == "Gitaxian Probe");
    REQUIRE(b.players[0].library.size() >= 2);
    CHECK(b.players[0].library.front().m_name.str() == "Thoughtseize");
    CHECK(b.players[0].library[1].m_name.str() == "Gitaxian Probe");
}
