// The drafted keep-line discard policies of Panglacial Ramp and Flicker (src/ai/DiscardKeepLines.cpp; spec
// docs/design/discard-bucket-drafts-panglacial-flicker-grozoth.md). All four flags are DEFAULT OFF.
//
// Every expectation is derived by hand from the draft. Each position is checked with name-only hand cards, as a real
// game holds them, AND with full cards, and with the hand reversed: the three must agree.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfileIO.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Names = std::vector<std::string>;

const CardDefinition& KlDef(const std::string& name)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

GameState KlState(const Names& hand, const Names& board, const Names& opp, int opp_life, bool full)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = opp_life;
    int num = 1;
    for (const std::string& n : hand)
    {
        Card c;
        if (full) { c = KlDef(n).card; }
        else      { KlDef(n); c.m_name = n; c.RehashName(); }
        c.m_number = num++;
        s.players[0].hand.push_back(c);
    }
    for (int side = 0; side < 2; ++side)
    {
        for (const std::string& n : side == 0 ? board : opp)
        {
            Permanent p;
            p.card              = KlDef(n).card;
            p.card.m_number     = num++;
            p.controller_index  = p.owner_index = side;
            p.entered_this_turn = false;
            s.battlefield.push_back(p);
        }
    }
    return s;
}

// The whole shed order by name, first to go first; placeholder, full and reversed hands must agree.
template <class Provider>
Names Shed(Names hand, const Names& board = {}, const Names& opp = {}, int opp_life = 20)
{
    auto one = [&](bool full)
    {
        const GameState s = KlState(hand, board, opp, opp_life, full);
        Names out;
        for (int i : Provider::BucketShedOrder(s)) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
        return out;
    };
    const Names got = one(false);
    CHECK(got.size() == hand.size());
    CHECK(one(true) == got);
    std::reverse(hand.begin(), hand.end());
    CHECK(one(false) == got);
    return got;
}
const auto Pang = [](Names h, const Names& b = {}, int life = 20) { return Shed<PanglacialRampProvider>(std::move(h), b, {}, life); };
const auto Flick = [](Names h, const Names& b = {}, const Names& o = {}) { return Shed<FlickerProvider>(std::move(h), b, o); };

struct KlArms
{
    KlArms(std::initializer_list<heurarm::Slot> on) { for (heurarm::Slot x : on) { heurarm::t_arm[x] = 1; } }
    ~KlArms() { heurarm::Clear(); }
};

struct KlDeck
{
    const char* deck; const char* prof;
    heurarm::Slot discard, bottom;
};
const KlDeck kPang{ "decks/Panglacial Ramp/Panglacial Ramp.cod", "decks/Panglacial Ramp/Panglacial Ramp.profile.json",
                    heurarm::PANGLACIAL_BUCKET_DISCARD, heurarm::PANGLACIAL_BUCKET_BOTTOM };
const KlDeck kFlick{ "decks/Flicker/Flicker.cod", "decks/Flicker/Flicker.profile.json",
                     heurarm::FLICKER_BUCKET_DISCARD, heurarm::FLICKER_BUCKET_BOTTOM };

// A game set up from the real decklist with exactly this opening hand.
GameState KlOpening(const KlDeck& kd, const Names& hand)
{
    KlDef("Forest");
    GameState s = GoldFishRunner::SetupGame(DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kd.deck)), 77);
    Player& ap = s.ActivePlayer();
    ap.hand.clear();
    for (const std::string& n : hand)
    {
        auto it = std::find_if(ap.library.begin(), ap.library.end(), [&](const Card& c) { return c.m_name == n; });
        REQUIRE_MESSAGE(it != ap.library.end(), n);
        ap.hand.push_back(*it);
        ap.library.erase(it);
    }
    return s;
}

Names KlBottom(const KlDeck& kd, GameState s, int n, int& trials)
{
    const MulliganProfile prof = LoadDeckProfile(ResolveHeuristicDefaultsPath(kd.prof));
    const std::vector<Card> hand(s.ActivePlayer().hand.begin(), s.ActivePlayer().hand.end());
    AIEngine eng(prof, 1, 1);
    trials = 0;
    eng.SetBottomTrialObserver([&](const GameState&) { ++trials; });
    eng.TestBottomCards(s, n, 8);
    Names out;
    for (int num : eng.LastBottomedNumbers())
    { for (const Card& c : hand) { if (c.m_number == num) { out.push_back(c.m_name.str()); } } }
    return out;
}

// The draft's worked hands through the real bottoming route: no trial games, and these bottoms in this order.
void CheckWorked(const KlDeck& kd, const Names& hand, const Names& bottom2)
{
    const GameState s = KlOpening(kd, hand);
    const KlArms arms{ kd.discard, kd.bottom };
    REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
    int trials = 0;
    CHECK(KlBottom(kd, s, 1, trials) == Names{ bottom2[0] });
    CHECK(trials == 0);
    CHECK(KlBottom(kd, s, 2, trials) == bottom2);
    CHECK(trials == 0);
}

const std::string TG = "Temple Garden", OT = "Overgrown Tomb", BP = "Breeding Pool", KV = "Krosan Verge";
const std::string WH = "Windswept Heath", VC = "Verdant Catacombs", MR = "Misty Rainforest", AC = "Azorius Chancery";
const std::string F = "Forest", P = "Plains", S = "Swamp", I = "Island";
const std::string Wake = "Mirari's Wake", Debt = "Debt to the Deathless", Wurm = "Panglacial Wurm", Cult = "Cultivate";
const std::string Reach = "Kodama's Reach", Expl = "Exploration", Burg = "Burgeoning", Fare = "Farewell";
const std::string Birds = "Birds of Paradise", Herder = "Soulherder", Circle = "Teleportation Circle";
const std::string Thassa = "Thassa, Deep-Dwelling", Venser = "Venser, the Sojourner", Pan = "Panharmonicon";
const std::string Omens = "Wall of Omens", Bloss = "Wall of Blossoms", Mage = "Reflector Mage", Slime = "Acidic Slime";
const std::string Chan = "Aether Channeler", Tusk = "Thragtusk";
}   // namespace

TEST_CASE("Keep lines: the shed order lists every mainboard card exactly once")
{
    for (const auto& [kd, names] : { std::pair<KlDeck, Names>{ kPang, PanglacialRampProvider::BucketShedNames() },
                                     std::pair<KlDeck, Names>{ kFlick, FlickerProvider::BucketShedNames() } })
    {
        std::set<std::string> deck;
        for (const Card& c : DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kd.deck)).mainboard) { deck.insert(c.m_name.str()); }
        const std::set<std::string> listed(names.begin(), names.end());
        CHECK(listed.size() == names.size());
        CHECK(listed == deck);
    }
}

TEST_CASE("Keep lines: every flag is OFF by default, and off is the generic rule with trial-game bottoming")
{
    for (const KlDeck& kd : { kPang, kFlick })
    {
        const GameState s = KlOpening(kd, (kd.discard == kPang.discard
            ? Names{ F, WH, KV, Expl, Wake, Cult, Wurm } : Names{ I, P, Birds, Herder, Pan, Omens, Bloss }));
        const DecisionProvider& prov = ResolveProvider(s);
        const std::vector<int> generic = GenericProvider().CleanupDiscardCandidates(s, nullptr);
        CHECK_FALSE(prov.HasCleanupDiscardPolicy(s));
        CHECK_FALSE(prov.ShipsBucketBottoming(s));
        CHECK(prov.CleanupDiscardCandidates(s, nullptr) == generic);
        int trials = 0;
        KlBottom(kd, s, 1, trials);
        CHECK(trials > 0);
        { const KlArms bottom_only{ kd.bottom };       // no policy, no bottoming by it
          CHECK_FALSE(prov.ShipsBucketBottoming(s));
          CHECK(prov.CleanupDiscardCandidates(s, nullptr) == generic); }
        { const KlArms discard_only{ kd.discard };     // the cleanup follows the policy, bottoms stay trial games
          CHECK(prov.HasCleanupDiscardPolicy(s));
          CHECK_FALSE(prov.ShipsBucketBottoming(s));
          const std::vector<int> cand = prov.CleanupDiscardCandidates(s, nullptr);
          REQUIRE(cand.size() == 1);
          const std::string shed = s.ActivePlayer().hand[static_cast<std::size_t>(cand[0])].m_name.str();
          CHECK(shed == (kd.discard == kPang.discard ? Wurm : Pan));
          KlBottom(kd, s, 1, trials);
          CHECK(trials > 0); }
    }
}

TEST_CASE("Keep lines: the draft's worked hands")
{
    CheckWorked(kPang, { F, WH, KV, Expl, Wake, Cult, Wurm }, { Wurm, Expl });
    CheckWorked(kPang, { TG, VC, S, P, F, Burg, Debt }, { P, Debt });
    CheckWorked(kPang, { OT, F, Cult, Reach, Debt, Debt, Wake }, { Debt, Reach });
    CheckWorked(kFlick, { I, P, Birds, Herder, Pan, Omens, Bloss }, { Pan, Bloss });
    CheckWorked(kFlick, { MR, WH, P, Birds, Bloss, Circle, Venser }, { Venser, P });
    CheckWorked(kFlick, { TG, BP, F, AC, Tusk, Mage, Slime }, { Slime, F });
}

TEST_CASE("Panglacial keep lines: lands")
{
    CHECK(Pang({ KV, TG, F }) == Names{ KV, F, TG });                  // Verge has no colour: lines 1 and 2 pass it over
    CHECK(Pang({ P, S, Debt }, { TG, F }) == Names{ Debt, P, S });     // the first black before the second white
    CHECK(Pang({ F, F, Debt }, { TG, F, OT, F, F }) == Names{ F, F, Debt });   // board 5: lines 12 and 13 sit under Debt
    CHECK(Pang({ F, Debt }, { TG, F, OT, F, F, F, F }) == Names{ F, Debt });   // board 7: a land is surplus
}
TEST_CASE("Panglacial keep lines: ramp, extra-land enchantments, Wake")
{
    // Line 5 needs fewer than seven lands on board and in hand together.
    CHECK(Pang({ Cult, F, Fare }, { TG, F, OT, F, F }) == Names{ Fare, F, Cult });
    CHECK(Pang({ Cult, F, Fare }, { TG, F, OT, F, F, F }) == Names{ Fare, Cult, F });
    // Line 7 needs three kept lands, and a permanent in play fills it.
    CHECK(Pang({ TG, F, Expl, Debt }) == Names{ Expl, Debt, F, TG });
    CHECK(Pang({ TG, F, P, Expl, Debt }) == Names{ Debt, Expl, P, F, TG });
    CHECK(Pang({ TG, F, P, Expl, Burg, Debt }) == Names{ Burg, Debt, Expl, P, F, TG });
    CHECK(Pang({ TG, F, P, Expl, Debt }, { Burg }) == Names{ Expl, Debt, P, F, TG });
    // Line 4 takes the first Wake; with one in play a second has no line but is last in the shed order.
    CHECK(Pang({ Wake, Wake, Cult }) == Names{ Wake, Cult, Wake });
    CHECK(Pang({ Wake, Cult, Cult, Cult }, { Wake, F, F, F }) == Names{ Cult, Wake, Cult, Cult });
}
TEST_CASE("Panglacial keep lines: Wurm only with six mana in play")
{
    CHECK(Pang({ Wurm, Debt, Debt }, { F, F, TG, OT, F }) == Names{ Wurm, Debt, Debt });
    CHECK(Pang({ Wurm, Debt, Debt }, { F, F, TG, OT, F, F }) == Names{ Debt, Wurm, Debt });
    CHECK(Pang({ Wurm, Debt, Debt }, { F, TG, OT, Wake }) == Names{ Debt, Wurm, Debt });   // three doubled lands
}
TEST_CASE("Panglacial state rule: a Debt that kills next turn goes to the top")
{
    // Five lands and two Wakes: 15 mana, 18 with one more untapped land. 18 pays X = 14, 28 life.
    const Names board{ TG, OT, F, F, F, Wake, Wake };
    CHECK(Pang({ Debt, F, Cult }, board, 28) == Names{ F, Cult, Debt });
    CHECK(Pang({ Debt, F, Cult }, board, 29) == Names{ F, Debt, Cult });
    CHECK(Pang({ Debt, KV, Cult }, board, 28) == Names{ KV, Debt, Cult });       // Verge enters tapped
    // {B}{B} must come from somewhere: a held Swamp supplies it, a held Forest does not.
    const Names no_black{ TG, TG, F, F, F, Wake, Wake };
    CHECK(Pang({ Debt, F, Cult }, no_black, 20) == Names{ F, Debt, Cult });
    CHECK(Pang({ Debt, S, Cult }, no_black, 20) == Names{ S, Cult, Debt });
    // Two-Headed Giant: each opponent loses it, so the shared total falls twice as fast.
    gamesetup::t_setup.opponent_heads = 2;
    CHECK(Pang({ Debt, F, Cult }, board, 56) == Names{ F, Cult, Debt });
    CHECK(Pang({ Debt, F, Cult }, board, 57) == Names{ F, Debt, Cult });
    gamesetup::t_setup.opponent_heads = -1;
}

TEST_CASE("Flicker keep lines: lands")
{
    CHECK(Flick({ AC, F, P }) == Names{ AC, P, F });              // Chancery waits for the third land
    CHECK(Flick({ AC, F }) == Names{ AC, F });                    // unless nothing else is left
    CHECK(Flick({ P, I }, { F }) == Names{ I, P });               // white before blue
    CHECK(Flick({ F, Pan }, { TG, BP, F, P, I }) == Names{ F, Pan });   // five in play: surplus
}
TEST_CASE("Flicker keep lines: Birds")
{
    CHECK(Flick({ TG, BP, Birds, Birds, Pan }) == Names{ Pan, Birds, Birds, BP, TG });
    CHECK(Flick({ P, I, Birds, Circle }) == Names{ Birds, I, Circle, P });   // no green: line 7, under the third land
    // State rule: with five sources in play Birds goes right after the surplus lands.
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F }) == Names{ Pan, Pan, I, Herder, Birds });
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F, P }) == Names{ I, Birds, Pan, Pan, Herder });
    CHECK(Flick({ Birds, Pan, Pan, I, Herder }, { TG, BP, F, F, Birds }) == Names{ Birds, Pan, Pan, I, Herder });
}
TEST_CASE("Flicker keep lines: blinkers, net of the board")
{
    CHECK(Flick({ Venser, Circle, Thassa, Herder }) == Names{ Venser, Circle, Thassa, Herder });
    CHECK(Flick({ Circle, Thassa, Tusk }, { TG, Herder }) == Names{ Circle, Thassa, Tusk });
    CHECK(Flick({ Herder, Pan }, { Circle, Venser, Pan }) == Names{ Pan, Herder });
}
TEST_CASE("Flicker keep lines: creatures with an enter effect")
{
    CHECK(Flick({ TG, BP, Omens, Chan }) == Names{ Chan, Omens, BP, TG });        // two lands: a castable Wall first
    CHECK(Flick({ TG, BP, F, Omens, Chan }) == Names{ Omens, Chan, F, BP, TG });  // three lands: shed order
    CHECK(Flick({ F, F, Omens, Chan }) == Names{ Omens, Chan, F, F });            // no white: the Wall is not castable
    CHECK(Flick({ Tusk, Slime }) == Names{ Slime, Tusk });                        // nothing at three mana or less
    CHECK(Flick({ F, F, F, Mage, Bloss, Tusk }) == Names{ Tusk, Bloss, Mage, F, F, F });   // line 9: closest to castable
    CHECK(Flick({ Tusk, Pan }, { Bloss, Omens }) == Names{ Tusk, Pan });          // both lines filled by the board
}
TEST_CASE("Flicker state rule: lock in reach")
{
    const Names hand{ Slime, Mage, Tusk, Chan }, board{ TG, BP, F, P, Herder };
    const Names base{ Mage, Slime, Tusk, Chan };
    CHECK(Flick(hand, board) == base);
    CHECK(Flick(hand, board, { F, F }) == Names{ Mage, Tusk, Chan, Slime });
    CHECK(Flick(hand, board, { F, Bloss }) == Names{ Tusk, Chan, Mage, Slime });
    CHECK(Flick(hand, board, { F, Bloss, Bloss }) == Names{ Mage, Tusk, Chan, Slime });
    CHECK(Flick(hand, board, { F, F, F, Bloss }) == base);
    CHECK(Flick(hand, { TG, BP, F, P }, { F, F }) == base);   // no blinker out
}
