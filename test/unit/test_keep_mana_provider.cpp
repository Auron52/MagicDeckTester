// Keep Mana provider play changes (2026-12-04; KeepManaProvider, DecisionProviders.cpp):
//   (D) MTG_KEEPMANA_DISCARD_BUCKETS (DEFAULT ON): the USER's discard KEEP buckets -- Mana, a threat or threat
//       searcher, untappers, one mana keeper; quotas net of the board; the overflow is shed first.
//   (M) MTG_KEEPMANA_M2_DEFER_OMNATH (DEFAULT ON, USER-adopted 2026-12-05): on turns an Omnath of ours can attack, the
//       chosen main-1 plan's Eldrazi casts, Eye of Ugin tutor and untappers execute after combat -- a timing rule on
//       the one plan (TurnSolver::SplitPostCombatTail), main 1's plan set unchanged.
//   (C) The pre-combat bank's split-tap rule (ManaPayment.cpp PreCombatHoldSplitTapLands; USER 2026-12-05).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr const char* kEye     = "Eye of Ugin";
constexpr const char* kEmrakul = "Emrakul, the Aeons Torn";
constexpr const char* kKozilek = "Kozilek, Butcher of Truth";
constexpr const char* kUlamog  = "Ulamog, the Ceaseless Hunger";
constexpr const char* kKruphix = "Kruphix, God of Horizons";
constexpr const char* kOmnath  = "Omnath, Locus of Mana";
constexpr const char* kPool    = "Breeding Pool";
constexpr const char* kForest  = "Forest";

const CardDefinition& PDef(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    (void)loaded;
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
Card PCard(const std::string& name, int number)
{
    Card c = PDef(name).card;
    c.m_number = number;
    return c;
}
Permanent& PPut(GameState& s, const std::string& name, int number, bool sick = false)
{
    Permanent p;
    p.card = PCard(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Decklist& PDeck()
{
    static const Decklist d = [] {
        (void)PDef(kEye);
        return DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Keep Mana/Keep Mana.cod"));
    }();
    return d;
}
GameState PBase(int turn, Phase phase = Phase::PreCombatMain)
{
    GameState s;
    GoldFishRunner::StampDeckTraits(s, PDeck());
    s.m_provider = &SelectDecisionProvider(PDeck());
    s.active_player_index = 0;
    s.turn_number = turn;
    s.on_the_play = true;
    s.phase = phase;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    for (int i = 0; i < 20; ++i) { s.players[0].library.push_back(PCard(kForest, 900 + i)); }
    for (int i = 0; i < 20; ++i) { s.players[1].library.push_back(PCard(kForest, 100900 + i)); }
    return s;
}
struct Arm
{
    heurarm::Arm saved = heurarm::t_arm;
    Arm& set(heurarm::Slot slot, int v) { heurarm::t_arm[slot] = static_cast<std::int8_t>(v); return *this; }
    ~Arm() { heurarm::t_arm = saved; }
};
std::vector<std::string> ShedNames(const GameState& s)
{
    std::vector<std::string> out;
    for (int i : ResolveProvider(s).CleanupDiscardCandidates(s, s.m_required_pieces))
    { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
void Hand(GameState& s, const std::vector<std::string>& names)
{
    int n = 600;
    for (const std::string& nm : names) { s.players[0].hand.push_back(PCard(nm, n++)); }
}
bool Offers(const std::vector<Action>& acts, const char* name, Action::Kind kind)
{
    return std::any_of(acts.begin(), acts.end(),
                       [&](const Action& a) { return a.kind == kind && a.card_name.str() == name; });
}
bool OffersCast(const std::vector<Action>& acts, const char* name) { return Offers(acts, name, Action::Kind::CastFromHand); }
bool OffersEye(const std::vector<Action>& acts)
{
    return std::any_of(acts.begin(), acts.end(), [](const Action& a)
    { return a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut; });
}
}   // namespace

TEST_CASE("Keep Mana provider: two heurarm slots; buckets and the main-2 deferral both DEFAULT ON")
{
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_DISCARD_BUCKETS") == heurarm::KEEPMANA_DISCARD_BUCKETS);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_M2_DEFER_OMNATH") == heurarm::KEEPMANA_M2_DEFER_OMNATH);
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_M2_DEFER") == heurarm::COUNT);         // the every-turn variant is deleted
    CHECK(heurarm::SlotOf("MTG_KEEPMANA_M2_DEFER_UNTAP") == heurarm::COUNT);   // untappers: always deferred
    CHECK(keepmanaprune::DiscardBucketsOn());
    CHECK(keepmanaprune::M2DeferOn());
    GameState s = PBase(5);
    CHECK(std::string(ResolveProvider(s).Name()) == "KeepMana");
    CHECK_FALSE(ResolveProvider(s).MayOpenRestrictedSecondMain());
    CHECK_FALSE(ResolveProvider(s).RestrictsCollectedActions());
    CHECK(ResolveProvider(s).MayDeferToPostCombat());
    CHECK_FALSE(keepmanaprune::M2DeferTurn(s));                   // no Omnath of ours: not a deferral turn
}

TEST_CASE("Keep Mana buckets: a second Emrakul and the lands beyond two drops go first; generic sheds Emrakul")
{
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kEmrakul, kForest, kForest, "Awakening", kEmrakul, kForest, kOmnath, kForest, "Search for Tomorrow" });
    const std::vector<std::string> shed = ShedNames(s);
    REQUIRE(shed.size() == 9);
    CHECK(shed[0] == kEmrakul);                       // the extra Emrakul copy
    CHECK(shed[1] == kForest);                        // lands 3 and 4 (quota 2 + 0 Explorations)
    CHECK(shed[2] == kForest);
    CHECK(shed[3] == "Search for Tomorrow");          // quota ramp (lands < 7)
    CHECK(shed[4] == kForest);                        // the second kept land
    CHECK(shed[5] == kOmnath);                        // the keeper (none in play)
    CHECK(shed[6] == kEmrakul);                       // the threat
    CHECK(shed[7] == kForest);                        // the first land
    CHECK(shed[8] == "Awakening");                    // untappers last
    // Exploration in play raises the land quota to 3.
    {
        GameState t = s;
        PPut(t, "Exploration", 30);
        const std::vector<std::string> sx = ShedNames(t);
        CHECK(sx[1] == kForest);
        CHECK(sx[2] == "Search for Tomorrow");
    }
    // =0: the generic highest-MV rule (Emrakul, MV 15, first -- the first copy).
    Arm arm;
    arm.set(heurarm::KEEPMANA_DISCARD_BUCKETS, 0);
    CHECK(ShedNames(s).front() == kEmrakul);
    CHECK(ResolveProvider(s).CleanupDiscardCandidates(s, s.m_required_pieces).front() == 0);
}

TEST_CASE("Keep Mana buckets: dead legends first; keepers net of the board; one threat, Emrakul > Kozilek > Ulamog")
{
    GameState s = PBase(5);
    PPut(s, kEye, 19);
    PPut(s, kOmnath, 18);                             // a keeper in play: the keeper quota is 0
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kUlamog, "Horizon Stone", kEye, kKozilek, kOmnath, kForest, "Wilderness Reclamation", kForest });
    const std::vector<std::string> shed = ShedNames(s);
    REQUIRE(shed.size() == 8);
    CHECK(shed[0] == kEye);                           // dead: an Eye of ours is in play
    CHECK(shed[1] == kOmnath);                        // dead: an Omnath of ours is in play
    CHECK(shed[2] == "Horizon Stone");                // an extra keeper (one is in play)
    CHECK(shed[3] == kUlamog);                        // the unkept threat (Kozilek is the kept one)
    CHECK(shed[4] == kForest);                        // quota lands: the second, then
    CHECK(shed[5] == kKozilek);                       // the threat
    CHECK(shed[6] == kForest);                        // the first land
    CHECK(shed[7] == "Wilderness Reclamation");
    // With an Emrakul in hand it is the kept threat and Kozilek sheds after Ulamog.
    GameState t = s;
    t.players[0].hand.push_back(PCard(kEmrakul, 700));
    const std::vector<std::string> st = ShedNames(t);
    const auto pos = [&](const char* nm) { return std::find(st.begin(), st.end(), nm) - st.begin(); };
    CHECK(pos(kUlamog) < pos(kKozilek));
    CHECK(pos(kKozilek) < pos(kEmrakul));
}

TEST_CASE("Keep Mana buckets: a blue source is kept while Kruphix is in hand and none is ours; ramp is overflow at 7 lands")
{
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kForest, kForest, kPool, kKruphix, kEmrakul, "Awakening", "Awakening", "Nature's Lore" });
    std::vector<std::string> shed = ShedNames(s);
    CHECK(shed[0] == kForest);                        // the Pool and one Forest are the two kept lands
    CHECK(std::find(shed.begin(), shed.end(), kPool) > std::find(shed.begin(), shed.end(), "Nature's Lore"));
    // Without Kruphix in hand the Pool is just a land (ranked below a basic Forest).
    GameState t = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(t, kForest, 20 + i); }
    Hand(t, { kForest, kForest, kPool, kEmrakul, "Awakening", "Awakening", "Nature's Lore", "Horizon Stone" });
    CHECK(ShedNames(t).front() == kPool);
    // Seven lands in play: every ramp spell is overflow (it goes before the quota lands and the keeper).
    GameState u = PBase(7);
    for (int i = 0; i < 7; ++i) { PPut(u, kForest, 20 + i); }
    Hand(u, { kForest, "Nature's Lore", "Search for Tomorrow", kEmrakul, "Awakening", kOmnath, kForest, kForest, kForest });
    const std::vector<std::string> su = ShedNames(u);
    CHECK(su[0] == kForest);                          // the land beyond the two drops
    CHECK(su[1] == kForest);
    CHECK((su[2] == "Nature's Lore" || su[2] == "Search for Tomorrow"));
    CHECK((su[3] == "Nature's Lore" || su[3] == "Search for Tomorrow"));
}

// ---- The USER's bucket amendment (2026-12-05): the only path (the lever that gated it is deleted) ---------------------
namespace
{
std::ptrdiff_t PosOf(const std::vector<std::string>& v, const std::string& nm)
{
    return std::find(v.begin(), v.end(), nm) - v.begin();
}
constexpr const char* kAwak   = "Awakening";
constexpr const char* kWRec   = "Wilderness Reclamation";
constexpr const char* kMyriad = "Myriad Landscape";
}   // namespace

TEST_CASE("Keep Mana bucket amendment: threat Emrakul > Eye > Kozilek > Ulamog (3 lands + 2 Forests: the Eye is a threat only)")
{
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kForest, kUlamog, kEye, kKozilek, kForest });
    // The USER's case: 3 lands in play + 2 Forests in hand -> both Forests are kept, the Eye goes by the threat bucket.
    const std::vector<std::string> sh = ShedNames(s);
    REQUIRE(sh.size() == 5);
    CHECK(sh[0] == kUlamog);                          // unkept Ulamog, then
    CHECK(sh[1] == kKozilek);                         // unkept Kozilek (the Eye is the kept threat)
    CHECK(sh[2] == kForest);                          // the second land
    CHECK(sh[3] == kEye);                             // the threat
    CHECK(sh[4] == kForest);                          // the first land
    // With Emrakul in hand Emrakul is the threat; the unkept Eye sheds after Kozilek.
    GameState t = s;
    t.players[0].hand.push_back(PCard(kEmrakul, 700));
    const std::vector<std::string> st = ShedNames(t);
    CHECK(PosOf(st, kUlamog) < PosOf(st, kKozilek));
    CHECK(PosOf(st, kKozilek) < PosOf(st, kEye));
    CHECK(PosOf(st, kEye) < PosOf(st, kEmrakul));
}

TEST_CASE("Keep Mana bucket amendment: the Eye fills a land slot only as our 6th land or later")
{
    // The USER's case: 4 lands in play + 1 Forest in hand -> the Forest is kept, then the Eye (in the land quota).
    GameState s = PBase(5);
    for (int i = 0; i < 4; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kEye, kForest, kKozilek, kEmrakul });
    const std::vector<std::string> sh = ShedNames(s);
    REQUIRE(sh.size() == 4);
    CHECK(sh[0] == kKozilek);                         // the unkept threat (Emrakul is the threat)
    CHECK(sh[1] == kEye);                             // the land past the first (the 6th land)
    CHECK(sh[2] == kEmrakul);                         // the threat
    CHECK(sh[3] == kForest);                          // the first land
    // Two Forests in hand: Forest, then the Eye, take the two slots; the second Forest is overflow.
    GameState t = PBase(5);
    for (int i = 0; i < 4; ++i) { PPut(t, kForest, 20 + i); }
    Hand(t, { kForest, kEye, kForest, kEmrakul });
    const std::vector<std::string> st = ShedNames(t);
    CHECK(st[0] == kForest);
    CHECK(st[1] == kEye);
    // Five non-Eye lands in play: the Eye is the first land kept.
    GameState u = PBase(6);
    for (int i = 0; i < 5; ++i) { PPut(u, kForest, 20 + i); }
    Hand(u, { kForest, kForest, kEye, kEmrakul });
    const std::vector<std::string> su = ShedNames(u);
    CHECK(su[0] == kForest);                          // the third land (overflow)
    CHECK(su.back() == kEye);                         // the first land
    // An Eye of ours in play: the hand Eye is dead (shed first) whatever the land count.
    GameState w = u;
    PPut(w, kEye, 40);
    CHECK(ShedNames(w).front() == kEye);
    // Exploration (3 slots): 3 lands in play + 2 Forests -> the Eye is the third kept land (non-Eye lands reach 5).
    GameState x = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(x, kForest, 20 + i); }
    PPut(x, "Exploration", 30);
    Hand(x, { kEye, kForest, kForest, kUlamog, kKozilek });
    const std::vector<std::string> sx = ShedNames(x);
    CHECK(sx[0] == kUlamog);
    CHECK(sx[1] == kEye);                             // the third land, the first quota card to go
    CHECK(PosOf(sx, kKozilek) > PosOf(sx, kEye));     // Kozilek is the threat
}

TEST_CASE("Keep Mana bucket amendment: untapper quota 2 net of the board, Awakening kept before Reclamation")
{
    // Awakening in play: the quota is 1, and the Awakening in hand is the one kept (USER: "Awakening should actuallly
    // be top priority and kept over Wilderness Reclamation").
    GameState s = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    PPut(s, kAwak, 30);
    Hand(s, { kWRec, kAwak, kWRec, kForest, kEmrakul });
    const std::vector<std::string> sh = ShedNames(s);
    REQUIRE(sh.size() == 5);
    CHECK(sh[0] == kWRec);                            // both Reclamations are overflow
    CHECK(sh[1] == kWRec);
    CHECK(sh[2] == kEmrakul);                         // the threat
    CHECK(sh[3] == kForest);                          // the first land
    CHECK(sh[4] == kAwak);                            // the kept untapper, last
    // Reclamation in play, Awakening + Reclamation in hand: quota 1 -> the Awakening is kept.
    GameState r = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(r, kForest, 20 + i); }
    PPut(r, kWRec, 30);
    Hand(r, { kWRec, kForest, kAwak });
    const std::vector<std::string> sr = ShedNames(r);
    CHECK(sr.front() == kWRec);
    CHECK(sr.back() == kAwak);
    // Nothing in play, two of each: both Awakenings are kept; the Reclamations go first.
    GameState t = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(t, kForest, 20 + i); }
    Hand(t, { kWRec, kAwak, kWRec, kAwak, kForest });
    const std::vector<std::string> st = ShedNames(t);
    REQUIRE(st.size() == 5);
    CHECK(st[0] == kWRec);
    CHECK(st[1] == kWRec);
    CHECK(st[2] == kForest);
    CHECK(st[3] == kAwak);
    CHECK(st[4] == kAwak);
    // Overflow untappers go after overflow ramp (7 lands) and before an extra keeper (Omnath in play).
    GameState u = PBase(7);
    for (int i = 0; i < 7; ++i) { PPut(u, kForest, 20 + i); }
    PPut(u, kOmnath, 40);
    Hand(u, { "Horizon Stone", kAwak, kWRec, kAwak, "Nature's Lore", kEmrakul });
    const std::vector<std::string> su = ShedNames(u);
    CHECK(su[0] == "Nature's Lore");
    CHECK(su[1] == kWRec);                            // the untapper beyond 2 (the two Awakenings are kept)
    CHECK(su[2] == "Horizon Stone");                  // the extra keeper
    // Two untappers in play: every one in hand is overflow.
    GameState w = PBase(5);
    for (int i = 0; i < 3; ++i) { PPut(w, kForest, 20 + i); }
    PPut(w, kAwak, 30);
    PPut(w, kWRec, 31);
    Hand(w, { kForest, kWRec, kEmrakul });
    CHECK(ShedNames(w).front() == kWRec);
}

TEST_CASE("Keep Mana bucket amendment: Myriad Landscape first among lands below 5 lands or while untappers are short")
{
    GameState s = PBase(4);
    for (int i = 0; i < 3; ++i) { PPut(s, kForest, 20 + i); }
    PPut(s, kAwak, 30);
    PPut(s, kWRec, 31);                               // the untapper quota is filled: only the land count matters
    Hand(s, { kPool, kMyriad, kForest, kEmrakul });
    std::vector<std::string> sh = ShedNames(s);
    CHECK(sh[0] == kPool);                            // Myriad + Forest are the two kept lands
    CHECK(sh.back() == kMyriad);                      // ... and Myriad is the first land
    // After the Kruphix blue-source rule: the Pool first, Myriad second, the Forest is overflow.
    GameState k = s;
    k.players[0].hand.push_back(PCard(kKruphix, 700));
    const std::vector<std::string> sk = ShedNames(k);
    CHECK(sk[0] == kForest);
    CHECK(PosOf(sk, kMyriad) < PosOf(sk, kPool));
    // Five lands in play and two untappers ours: Myriad is the worst land again.
    GameState t = PBase(6);
    for (int i = 0; i < 5; ++i) { PPut(t, kForest, 20 + i); }
    PPut(t, kAwak, 30);
    PPut(t, kWRec, 31);
    Hand(t, { kPool, kMyriad, kForest, kEmrakul });
    CHECK(ShedNames(t).front() == kMyriad);
    // Five lands, but untappers short (one in play, none in hand): Myriad keeps its early-first rank.
    GameState v = PBase(6);
    for (int i = 0; i < 5; ++i) { PPut(v, kForest, 20 + i); }
    PPut(v, kAwak, 30);
    Hand(v, { kPool, kMyriad, kForest, kEmrakul });
    const std::vector<std::string> sv = ShedNames(v);
    CHECK(sv.front() == kPool);
    CHECK(sv.back() == kMyriad);
    // One in play + one in hand fills the quota: Myriad is last again.
    GameState x = v;
    x.players[0].hand.push_back(PCard(kWRec, 701));
    CHECK(ShedNames(x).front() == kMyriad);
}

namespace
{
Action CastAct(const GameState& s, const char* name)
{
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def = &PDef(name);
    a.cost = EffectiveSpellCost(PDef(name), s, 1);
    return a;
}
Action EyeAct(const std::vector<Action>& m1)
{
    for (const Action& a : m1)
    { if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::TapTutorPut) { return a; } }
    FAIL("no Eye activation offered");
    return Action{};
}
std::vector<std::string> Names(const std::vector<Action>& v)
{
    std::vector<std::string> out;
    for (const Action& a : v) { out.push_back(a.card_name.str()); }
    return out;
}
bool OnBattlefield(const GameState& s, const char* name)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [&](const Permanent& p) { return p.card.m_name.str() == name; });
}
bool IsTapped(const GameState& s, const char* name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return p.tapped; } }
    FAIL("not on the battlefield: ", name);
    return false;
}
}   // namespace

TEST_CASE("Keep Mana main-2 deferral: main 1's plan set is single-main's; the plan's deferred actions split to the tail")
{
    GameState s = PBase(5);
    PPut(s, kOmnath, 18);                             // can attack: a deferral turn
    PPut(s, kEye, 19);
    for (int i = 0; i < 14; ++i) { PPut(s, kForest, 20 + i); }
    s.players[0].library.insert(s.players[0].library.begin(), PCard(kEmrakul, 899));
    Hand(s, { kKozilek, kKruphix, "Awakening" });
    const std::vector<Action> off = TurnSolver::CollectActionsForTest(s, true);
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions = { CastAct(s, kKruphix), CastAct(s, kKozilek), EyeAct(off), CastAct(s, "Awakening") };
    TurnSolver::Plan head, tail;
    {
        Arm off;
        off.set(heurarm::KEEPMANA_M2_DEFER_OMNATH, 0);
        CHECK_FALSE(TurnSolver::SplitPostCombatTail(s, plan, head, tail));   // =0: nothing moves
    }
    CHECK(ResolveProvider(s).MayDeferToPostCombat());
    CHECK_FALSE(ResolveProvider(s).RestrictsCollectedActions());
    CHECK_FALSE(ResolveProvider(s).MayOpenRestrictedSecondMain());       // no searched post-combat frame
    // The plan set is unchanged: main 1 still offers the Eldrazi cast and the Eye.
    const std::vector<Action> on = TurnSolver::CollectActionsForTest(s, true);
    CHECK(OffersCast(on, kKozilek));
    CHECK(OffersEye(on));
    CHECK(Names(on) == Names(off));
    REQUIRE(TurnSolver::SplitPostCombatTail(s, plan, head, tail));
    CHECK(tail.land_decided);
    CHECK(tail.land_to_play.empty());
    // The untappers join the Eldrazi and the Eye in the tail; Kruphix stays in main 1.
    CHECK(Names(head.actions) == std::vector<std::string>{ kKruphix });
    CHECK(Names(tail.actions) == std::vector<std::string>{ kKozilek, kEye, "Awakening" });
    CHECK(keepmanaprune::IsUntapperDef(PDef("Wilderness Reclamation")));
    CHECK_FALSE(keepmanaprune::IsUntapperDef(PDef(kKruphix)));
}

TEST_CASE("Keep Mana main-2 deferral: the tail executes after combat, Omnath attacks with the green; Kozilek draws there")
{
    GameState s = PBase(5);
    PPut(s, kOmnath, 18);
    for (int i = 0; i < 12; ++i) { PPut(s, kForest, 20 + i); }
    s.players[0].lands_played_this_turn = 0;
    s.players[1].life = 40;
    {
        const Card top[] = { PCard(kForest, 890), PCard(kForest, 891), PCard(kForest, 892), PCard(kForest, 893) };
        for (int i = 3; i >= 0; --i) { s.players[0].library.insert(s.players[0].library.begin(), top[i]); }
    }
    Hand(s, { kKozilek });
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions = { CastAct(s, kKozilek) };
    TurnSolver::ApplyPlan(s, plan, /*is_pre_combat=*/true);
    CHECK_FALSE(OnBattlefield(s, kKozilek));            // main 1 applied the head only
    REQUIRE(s.m2_tail != nullptr);
    CHECK(ProviderSecondMainLive(s));                   // the executor's main 2 opens for it
    RolloutSimulateCombat(s);                           // bank (12 {G}), Omnath 13/13 attacks, then the tail
    CHECK(s.players[1].life == 40 - 13);
    CHECK(OnBattlefield(s, kKozilek));
    CHECK(s.players[0].cards_drawn_this_turn == 4);
    CHECK(s.m2_tail == nullptr);
    CHECK_FALSE(ProviderSecondMainLive(s));
    // Single-main reference: the same plan with the lever off casts Kozilek before combat -> Omnath 3/3.
    Arm off;
    off.set(heurarm::KEEPMANA_M2_DEFER_OMNATH, 0);
    GameState r = PBase(5);
    PPut(r, kOmnath, 18);
    for (int i = 0; i < 12; ++i) { PPut(r, kForest, 20 + i); }
    r.players[1].life = 40;
    Hand(r, { kKozilek });
    TurnSolver::ApplyPlan(r, plan, true);
    CHECK(OnBattlefield(r, kKozilek));
    CHECK(r.m2_tail == nullptr);
    RolloutSimulateCombat(r);
    CHECK(r.players[1].life == 40 - 3);
}

TEST_CASE("Keep Mana split-tap rule: Pool banks; Chamber held for a tail that needs it, banked when lethal or unneeded")
{
    auto board = [](int opp_life)
    {
        GameState s = PBase(5);
        PPut(s, kOmnath, 18);
        for (int i = 0; i < 7; ++i) { PPut(s, kForest, 20 + i); }
        PPut(s, "Simic Growth Chamber", 30);
        PPut(s, kPool, 31);
        s.players[1].life = opp_life;
        Hand(s, { kKozilek });
        return s;
    };
    auto with_tail = [](GameState& s)
    {
        TurnSolver::Plan t;
        t.land_decided = true;
        t.actions = { CastAct(s, kKozilek) };            // {10}
        TurnSolver::AttachPostCombatTail(s, std::move(t));
    };
    SUBCASE("nothing after combat: everything banks (Pool and Chamber as {G})")
    {
        GameState s = board(40);
        PerformPreCombatGreenBank(s);
        CHECK(IsTapped(s, kPool));
        CHECK(IsTapped(s, "Simic Growth Chamber"));
        CHECK(s.floating_mana.green == 9);
    }
    SUBCASE("a tail Kozilek that needs the Chamber's second mana, no lethal: Chamber held, Pool banked")
    {
        GameState s = board(40);
        with_tail(s);   // banked: 9 {G} post-combat (< 10); held: 8 {G} + the Chamber's 2 = 10
        PerformPreCombatGreenBank(s);
        CHECK(IsTapped(s, kPool));
        CHECK_FALSE(IsTapped(s, "Simic Growth Chamber"));
        CHECK(s.floating_mana.green == 8);
    }
    SUBCASE("a tail payable either way: the Chamber is held when its {U} pays the tail's generic (one more {G} carries)")
    {
        // 8 Forests: banked = 10 {G}, Kozilek's {10} leaves 0; held = 9 {G} + the Chamber's {G}{U}, leaves 1 {G}
        // (d5 seed 85101 gi 100: banked, the tail Awakening ate the Chamber's {G}, a mana short of the T5 Emrakul).
        GameState s = board(40);
        PPut(s, kForest, 27);
        with_tail(s);
        PerformPreCombatGreenBank(s);
        CHECK(IsTapped(s, kPool));
        CHECK_FALSE(IsTapped(s, "Simic Growth Chamber"));
        CHECK(s.floating_mana.green == 9);
    }
    SUBCASE("lethal with the Chamber banked: it banks even with the tail (Omnath 1 + 9 = 10 >= 10)")
    {
        GameState s = board(10);
        with_tail(s);
        PerformPreCombatGreenBank(s);
        CHECK(IsTapped(s, "Simic Growth Chamber"));
    }
    SUBCASE("a real main 2 coming (uses_second_main): the Pool banks as {G} anyway (USER 2026-12-05)")
    {
        GameState s = board(40);
        s.uses_second_main = true;
        PerformPreCombatGreenBank(s);
        CHECK(IsTapped(s, kPool));
    }
}

TEST_CASE("Keep Mana main-2 deferral: only while an Omnath of ours can attack this turn (summoning sickness only)")
{
    GameState s = PBase(5);
    for (int i = 0; i < 10; ++i) { PPut(s, kForest, 20 + i); }
    Hand(s, { kKozilek });
    TurnSolver::Plan plan;
    plan.land_decided = true;
    plan.actions = { CastAct(s, kKozilek) };
    TurnSolver::Plan head, tail;
    CHECK(keepmanaprune::M2DeferOn());
    CHECK_FALSE(keepmanaprune::M2DeferTurn(s));       // no Omnath: main 1 keeps the cast
    CHECK_FALSE(TurnSolver::SplitPostCombatTail(s, plan, head, tail));
    {
        GameState t = s;
        PPut(t, kOmnath, 18, /*sick=*/true);           // cast this turn: cannot attack
        CHECK_FALSE(keepmanaprune::M2DeferTurn(t));
        CHECK_FALSE(TurnSolver::SplitPostCombatTail(t, plan, head, tail));
    }
    PPut(s, kOmnath, 18);
    CHECK(keepmanaprune::M2DeferTurn(s));
    CHECK(TurnSolver::SplitPostCombatTail(s, plan, head, tail));
    CHECK(head.actions.empty());
    // After combat Omnath is TAPPED (it attacked): still the same deferral turn.
    GameState p = s;
    p.phase = Phase::PostCombatMain;
    p.battlefield.back().tapped = true;
    CHECK(keepmanaprune::M2DeferTurn(p));
}

TEST_CASE("Keep Mana main-2 deferral: the Emrakul loop still wins in round 5, both worlds (Eye tutor after combat)")
{
    struct GameStart
    {
        bool saved;
        GameStart() : saved(g_searched_play) { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(true); }
        ~GameStart() { TurnSolver::ClearPerGameCaches(); TurnSolver::SetSearchedPlay(saved); }
    } game;
    GameState s = PBase(5);
    s.players[0].library = Library{};
    // 85 life: Omnath's attacks (it holds the green) add to Emrakul's, so 45 died after ONE extra turn. Measured
    // 2026-12-05 on this board: 70-105 life needs exactly two extra turns (110+ three), all won in round 5 -- the
    // legend rule bins the tutored Emrakul, its trigger shuffles it back, and the post-combat Eye finds it again.
    s.players[1].life = 85;
    PPut(s, kEmrakul, 10);
    PPut(s, kEye, 11);
    PPut(s, "Awakening", 12);
    PPut(s, kKruphix, 13);
    PPut(s, kOmnath, 14);                             // can attack: every turn here is a deferral turn
    for (int i = 0; i < 10; ++i) { PPut(s, kForest, 20 + i); }
    s.floating_mana.colorless = 10;
    s.players[0].library.push_back(PCard(kEmrakul, 40));
    for (int i = 0; i < 20; ++i) { s.players[0].library.push_back(PCard(kForest, 400 + i)); }
    GameState e = s;
    AIEngine eng(MulliganProfile::DefaultProfile(), /*depth=*/1, /*budget_ms=*/0);
    GameEngine ge(eng);
    CHECK(ge.PlayOutFrom(e, /*max_turns=*/8, GameEngine::ResumeAt::Main1) == 5);
    CHECK(e.extra_turns_taken >= 2);
    TurnSolver::ClearPerGameCaches();
    CHECK(TurnSolver::SimulateToEndForTest(s, 1, 8, 9, false) == 5);
}

// The executor's tail re-entry stamp (AIEngine::TakeTurn, t_tail_m2_owner / t_tail_m2_turn) opens main 2 for the rest
// of the post-combat main a tail ran in. It must die at the engine's next main 1: a static thread-local keyed by the
// engine's address outlived its game, so a later game whose engine reused the address opened a main-2 solve at the
// same TurnSeq with no tail pending (2026-12-05: extra units on a base game after the same seed under the deferral,
// the cross-job leak; a post-combat Myriad crack in a game with no Omnath, d3 seed 84015 gi 14).
TEST_CASE("Keep Mana main-2 deferral: the executor's tail re-entry stamp dies at the engine's next main 1")
{
    auto resolve = [](GameState& st)
    {
        while (!st.stack.empty())
        {
            const StackEntry e = st.stack.back();
            st.stack.pop_back();
            const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
            if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
        }
    };
    auto post_combat = [](bool kozilek_in_hand)
    {
        GameState s = PBase(5, Phase::PostCombatMain);
        PPut(s, kOmnath, 18);
        for (int i = 0; i < 12; ++i) { PPut(s, kForest, 20 + i); }
        s.players[1].life = 40;
        if (kozilek_in_hand) { Hand(s, { kKozilek }); }
        return s;
    };
    AIEngine eng(MulliganProfile::DefaultProfile(), 1, 20);
    {
        GameState g1 = post_combat(true);
        TurnSolver::Plan t;
        t.land_decided = true;
        t.actions = { CastAct(g1, kKozilek) };
        TurnSolver::AttachPostCombatTail(g1, std::move(t));
        eng.TakeTurn(g1, /*is_pre_combat_main=*/false, resolve);   // the tail runs; the stamp is set
        CHECK(OnBattlefield(g1, kKozilek));
    }
    // Lever off from here (a base job). The same post-combat main, re-entered: main 2 is open (the stamp's purpose).
    Arm off;
    off.set(heurarm::KEEPMANA_M2_DEFER_OMNATH, 0);
    GameState g2 = post_combat(true);
    eng.TakeTurn(g2, false, resolve);
    CHECK(OnBattlefield(g2, kKozilek));
    // A main 1 on the engine (the next turn / the next game), then a post-combat main at the same TurnSeq with no tail:
    // main 2 stays closed, as on a fresh engine.
    GameState m1 = PBase(5);
    PPut(m1, kOmnath, 18);
    eng.TakeTurn(m1, /*is_pre_combat_main=*/true, resolve);
    GameState g3 = post_combat(true);
    eng.TakeTurn(g3, false, resolve);
    CHECK_FALSE(OnBattlefield(g3, kKozilek));
    AIEngine fresh(MulliganProfile::DefaultProfile(), 1, 20);
    GameState g4 = post_combat(true);
    fresh.TakeTurn(g4, false, resolve);
    CHECK_FALSE(OnBattlefield(g4, kKozilek));
}
