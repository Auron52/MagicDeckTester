// Triple Triad: the cleanup-discard BUCKETS (MTG_TRIPLE_BUCKET_DISCARD, USER-ruled 2026-12-27: the draft in
// docs/design/discard-bucket-drafts-curses-pw-triple.md, revision 1's Eldrazi rule (Q7) and mana quotas (Q8); DEFAULT ON)
// and their shipped pre-keep-table bottoming (MTG_TRIPLE_BUCKET_BOTTOM, DEFAULT ON). Pins: =0 is the generic ranking
// byte-for-byte; ON returns ONE index; the draft's three worked examples ("Bottom 1", "Bottom 2" on the empty pre-game
// board, "Cleanup, mid-game"); the Eldrazi rule with no route, an Enlightened Tutor route and a One with the Multiverse
// route; the Enlightened Tutor kept past the Triad proxy; the mana quota order (Triad's 6 / RRR before One with the
// Multiverse's 8 / UU); a weak One with the Multiverse; the stacked-top promotion; opponent permanents ignored (1v1 / 2HG,
// either seat); the bottoming route on the real deck. Every expectation is derived by hand in the comments from the rules
// above TripleTriadProvider::BucketDiscardOn (DecisionProviders.cpp).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/BottomKeepTarget.h"
#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace
{
void EnsureCardsTtd()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card PhTtd(const std::string& name, int number)
{
    REQUIRE_MESSAGE(CardDatabase::Instance().Lookup(name) != nullptr, "card not in cards.json: ", name);
    Card c;
    c.m_name = name;
    c.RehashName();
    c.m_number = number;
    return c;
}

// A board entry: name, controller, and (for a land Aura) the index into the same board list of its host.
struct BoardTtd { std::string name; int controller = 0; int host = -1; };

GameState MakeTtd(const std::vector<std::string>& hand, const std::vector<BoardTtd>& board, int me = 0)
{
    EnsureCardsTtd();
    GameState s;
    s.active_player_index = me;
    s.turn_number         = 5;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    int num = 1;
    for (const std::string& n : hand) { s.players[static_cast<std::size_t>(me)].hand.push_back(PhTtd(n, num++)); }
    std::vector<int> numbers;
    for (const BoardTtd& b : board)
    {
        Permanent p;
        p.card              = CardDatabase::Instance().Lookup(b.name)->card;
        p.card.m_number     = num++;
        p.controller_index  = b.controller;
        p.owner_index       = b.controller;
        p.entered_this_turn = false;
        if (b.host >= 0) { p.aura_attached_to = numbers[static_cast<std::size_t>(b.host)]; }
        numbers.push_back(p.card.m_number);
        s.battlefield.push_back(p);
    }
    return s;
}

std::vector<int> Ttd(const GameState& s, int arm)
{
    heurarm::t_arm[heurarm::TRIPLE_BUCKET_DISCARD] = static_cast<std::int8_t>(arm);
    std::vector<int> v = TripleTriadProvider().CleanupDiscardCandidates(s, nullptr);
    heurarm::t_arm[heurarm::TRIPLE_BUCKET_DISCARD] = -1;
    return v;
}

std::vector<std::string> ShedTtd(const GameState& s)
{
    std::vector<std::string> out;
    const Player& ap = s.players[static_cast<std::size_t>(s.active_player_index)];
    for (int i : TripleTriadProvider::BucketShedOrder(s)) { out.push_back(ap.hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}

void CheckPermutationTtd(const GameState& s)
{
    std::vector<int> sorted = TripleTriadProvider::BucketShedOrder(s);
    std::sort(sorted.begin(), sorted.end());
    std::vector<int> want;
    const int n = static_cast<int>(s.players[static_cast<std::size_t>(s.active_player_index)].hand.size());
    for (int i = 0; i < n; ++i) { want.push_back(i); }
    CHECK(sorted == want);
}

using Names = std::vector<std::string>;

const char* kTriad   = "Triple Triad";
const char* kOwtm    = "One with the Multiverse";
const char* kET      = "Enlightened Tutor";
const char* kCong    = "Congregation at Dawn";
const char* kWorldly = "Worldly Tutor";
const char* kEmrakul = "Emrakul, the Aeons Torn";
const char* kKozilek = "Kozilek, Butcher of Truth";
const char* kUlamog  = "Ulamog, the Ceaseless Hunger";
const char* kTera    = "Terastodon";
const char* kEmp     = "Platinum Emperion";
const char* kForest  = "Forest";
const char* kStomp   = "Stomping Ground";   // R/G, a Forest (shock)
const char* kFoundry = "Sacred Foundry";    // R/W, not a Forest (shock)
const char* kPool    = "Breeding Pool";     // G/U, a Forest (shock)
const char* kTemple  = "Temple Garden";     // G/W, a Forest (shock)
const char* kGarden  = "Jetmir's Garden";   // R/G/W, a Forest, enters tapped
const char* kHeath   = "Windswept Heath";   // fetch: a Forest host, any colour (AGENT READING (c))
const char* kElf     = "Arbor Elf";         // needs a Forest-typed host
const char* kSprawl  = "Utopia Sprawl";     // needs a Forest-typed host; names any colour
const char* kWG      = "Wild Growth";       // +1 G
const char* kOG      = "Overgrowth";        // +2 G

// The mid-game board shared by several cases: Triple Triad out; Stomping Ground (Overgrowth on it), Sacred Foundry, two
// Breeding Pools, Arbor Elf. Sources 4 lands + Overgrowth 2 + Elf 1 = 7; red 2 (Stomping, Foundry); blue 2 (the Pools).
std::vector<BoardTtd> MidBoard()
{
    return { {kTriad}, {kStomp}, {kFoundry}, {kPool}, {kPool}, {kOG, 0, 1}, {kElf} };
}
}   // namespace

TEST_CASE("Triple Triad discard buckets: =0 is the generic ranking byte-for-byte; unset is ON; ON returns ONE index")
{
    const GameState s = MakeTtd({kEmrakul, kUlamog, kForest, kGarden, kCong, kWorldly, kWG, kOwtm, kET}, MidBoard());
    const std::vector<int> gen = GenericProvider().CleanupDiscardCandidates(s, nullptr);
    CHECK(Ttd(s, 0) == gen);
    const char* env = std::getenv("MTG_TRIPLE_BUCKET_DISCARD");
    if (env == nullptr || std::string(env) != "0") { CHECK(Ttd(s, -1) == Ttd(s, 1)); }
    const std::vector<int> on = Ttd(s, 1);
    REQUIRE(on.size() == 1);
    CHECK(on.front() == TripleTriadProvider::BucketShedOrder(s).front());
    // The generic max-MV ranking sheds Emrakul (MV 15); the buckets shed Jetmir's Garden (below).
    CHECK(on != gen);
    CheckPermutationTtd(s);
    heurarm::t_arm[heurarm::TRIPLE_BUCKET_DISCARD] = 1;
    CHECK_FALSE(TripleTriadProvider().CleanupDiscardShedStable());
    CHECK(TripleTriadProvider().HasCleanupDiscardPolicy(s));
    heurarm::t_arm[heurarm::TRIPLE_BUCKET_DISCARD] = 0;
    CHECK(TripleTriadProvider().CleanupDiscardShedStable());
    CHECK_FALSE(TripleTriadProvider().HasCleanupDiscardPolicy(s));
    CHECK_FALSE(TripleTriadProvider().ShipsBucketBottoming(s));   // no policy -> no bucket bottoming
    heurarm::t_arm[heurarm::TRIPLE_BUCKET_DISCARD] = -1;
}

TEST_CASE("Triple Triad discard buckets: draft 'Cleanup, mid-game' -- Jetmir's Garden, then Wild Growth; the Eldrazi stay")
{
    // Hand (9): 0 Emrakul, 1 Ulamog, 2 Forest, 3 Jetmir's Garden, 4 Congregation, 5 Worldly, 6 Wild Growth, 7 One with the
    // Multiverse, 8 Enlightened Tutor. Board MidBoard(): sources 7, red 2, blue 2, Triad out.
    // LAND FLOOR: 4 board lands but no hand land kept -> one: Forest vs Garden tie on every need (a Forest is out; red is
    //   not 0; Triad is out so no red-cover preference, AGENT READING (f)) -> untapped -> Forest. Sources 8.
    // TRIAD MANA: met (Triad out). OWTM MANA: sources 8 >= 8 and blue 2 -> met. Overflow: Garden (class 0: enters
    //   tapped), Wild Growth (class 5: accelerant).
    // ENGINE: Triad out -> none. Enlightened Tutor: the free-drop stacker (AGENT READING (g)) -> a threat line.
    // One with the Multiverse: blue 2 -> strong; castable next turn (7 + a land drop = 8 sources, blue 2) -> PROMOTED.
    // Threats (best first): One with the Multiverse, Emrakul, Ulamog, Enlightened Tutor, Worldly.
    // Shed: Garden, Wild Growth | threats reversed: Worldly, Enlightened Tutor, Ulamog, Emrakul, One with the Multiverse |
    //   Congregation | the floor: Forest.
    const GameState s = MakeTtd({kEmrakul, kUlamog, kForest, kGarden, kCong, kWorldly, kWG, kOwtm, kET}, MidBoard());
    CHECK(ShedTtd(s) == Names{kGarden, kWG, kWorldly, kET, kUlamog, kEmrakul, kOwtm, kCong, kForest});
    CHECK(Ttd(s, 1) == std::vector<int>{3});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: draft 'Bottom 1' on the empty pre-game board -- Emrakul (no route to One with the Multiverse)")
{
    // Hand: 0 Stomping Ground, 1 Windswept Heath, 2 Arbor Elf, 3 Utopia Sprawl, 4 Triple Triad, 5 Emrakul, 6 Congregation.
    // Empty board (turn 1, nothing in play: the London bottom state).
    // LAND FLOOR: Stomping (Forest 2 + red 1 = 3) ties the Heath (a fetch: Forest + any colour = 3); both cover red; both
    //   untapped -> the fixed keep order: Windswept Heath (6) before Stomping Ground (8). Then Stomping. Sources 2, red 2.
    // TRIAD MANA (sources < 6): Utopia Sprawl covers the missing red pip (it names any colour) -> first; then Arbor Elf
    //   (its Forest host is the Stomping Ground / Heath in hand). Sources 4.
    // ENGINE Triad; CONGREGATION one. Emrakul: no One with the Multiverse anywhere and no Enlightened Tutor -> tier 2.
    // Shed: Emrakul | Congregation | Triad mana reversed: Arbor Elf, Utopia Sprawl | Triad | floor reversed: Stomping, Heath.
    const GameState s = MakeTtd({kStomp, kHeath, kElf, kSprawl, kTriad, kEmrakul, kCong}, {});
    CHECK(ShedTtd(s) == Names{kEmrakul, kCong, kElf, kSprawl, kTriad, kStomp, kHeath});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: draft 'Bottom 2' on the empty pre-game board -- Emperion, then Enlightened Tutor #2")
{
    // Hand: 0 Forest, 1 Sacred Foundry, 2 Wild Growth, 3 Overgrowth, 4 Enlightened Tutor, 5 Enlightened Tutor,
    // 6 Platinum Emperion. Empty board.
    // LAND FLOOR: Forest (adds the missing Forest: 2) before Foundry (adds the missing red: 1); then Foundry. Sources 2.
    // TRIAD MANA: no red cover in hand; accelerants by yield: Overgrowth (2), Wild Growth (1). Sources 5 (< 6: all kept).
    // ENGINE: no Triad -> Enlightened Tutor #1 (index 4) is the proxy. No Eldrazi, no Triad out -> #2 is extra (tier 3).
    // Shed: Emperion | Enlightened Tutor #2 | Wild Growth, Overgrowth | Enlightened Tutor #1 | Foundry, Forest.
    const GameState s = MakeTtd({kForest, kFoundry, kWG, kOG, kET, kET, kEmp}, {});
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{6, 5, 2, 3, 4, 1, 0});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: the Eldrazi rule (Q7) -- shed only with NO route to One with the Multiverse")
{
    // Board: Stomping Ground x2, Sacred Foundry, Breeding Pool x2, Forest with Overgrowth. Sources 6 + 2 = 8, red 3, blue 2.
    const std::vector<BoardTtd> board = { {kStomp}, {kStomp}, {kFoundry}, {kPool}, {kPool}, {kForest}, {kOG, 0, 5} };
    // (a) An Enlightened Tutor in hand is the route (Q7: "If we have Enlightened Tutor to put One with the Multiverse on top
    //     for Triple Triad certainly not"). Hand: 0 Ulamog, 1 Enlightened Tutor, 2 Forest, 3 Temple Garden, 4 Triad,
    //     5 Congregation, 6 Wild Growth, 7 Emrakul.
    //     LAND FLOOR: one hand land: Forest vs Temple Garden tie on needs -> keep order: Temple Garden (11) before Forest (12).
    //     Sources 9. TRIAD MANA met (9 >= 6, red 3); OWTM MANA met (9 >= 8, blue 2). Overflow: Forest (basic, class 1),
    //     Wild Growth (class 5). ENGINE Triad. The Enlightened Tutor is the route (Eldrazi held, no One with the
    //     Multiverse) -> a threat line. Threats: Enlightened Tutor, Emrakul, Ulamog.
    //     Shed: Forest, Wild Growth | Ulamog, Emrakul, Enlightened Tutor | Congregation | Triad | Temple Garden.
    const GameState with_et = MakeTtd({kUlamog, kET, kForest, kTemple, kTriad, kCong, kWG, kEmrakul}, board);
    CHECK(ShedTtd(with_et) == Names{kForest, kWG, kUlamog, kEmrakul, kET, kCong, kTriad, kTemple});
    CheckPermutationTtd(with_et);
    // (b) The same hand with Worldly Tutor in the Enlightened Tutor's place: no route -> the Eldrazi are the first sheds,
    //     Emrakul (shuffles back, MV 15) before Ulamog (no shuffle). Then the mana overflow, Worldly, Congregation, ...
    const GameState no_route = MakeTtd({kUlamog, kWorldly, kForest, kTemple, kTriad, kCong, kWG, kEmrakul}, board);
    CHECK(ShedTtd(no_route) == Names{kEmrakul, kUlamog, kForest, kWG, kWorldly, kCong, kTriad, kTemple});
    CheckPermutationTtd(no_route);
    // (c) One with the Multiverse in hand is a route too. Blue 2 on the board -> strong; 8 board sources + a land drop and
    //     blue 2 -> castable next turn -> PROMOTED: threats One with the Multiverse, Emrakul, Ulamog.
    //     Shed: Forest, Wild Growth | Ulamog, Emrakul, One with the Multiverse | Congregation | Triad | Temple Garden.
    const GameState with_owtm = MakeTtd({kUlamog, kOwtm, kForest, kTemple, kTriad, kCong, kWG, kEmrakul}, board);
    CHECK(ShedTtd(with_owtm) == Names{kForest, kWG, kUlamog, kEmrakul, kOwtm, kCong, kTriad, kTemple});
    CheckPermutationTtd(with_owtm);
}

TEST_CASE("Triple Triad discard buckets: an Enlightened Tutor is kept past the Triad proxy while it is the Eldrazi's route")
{
    // Hand: 0 Enlightened Tutor, 1 Enlightened Tutor, 2 Emrakul, 3 Forest, 4 Stomping Ground, 5 Arbor Elf, 6 Emperion.
    // Empty board. LAND FLOOR: Stomping (Forest 2 + red 1) then Forest. TRIAD MANA: Arbor Elf (hosted by the Forests).
    // ENGINE: no Triad -> Enlightened Tutor #1 the proxy. Emrakul held, no One with the Multiverse -> Enlightened Tutor #2
    // is the route (Q7: "kept even past the Triad-proxy quota"), and the route keeps Emrakul.
    // Shed: Emperion | threats reversed: Emrakul, Enlightened Tutor #2 | Arbor Elf | Enlightened Tutor #1 | Forest, Stomping.
    // (Contrast 'Bottom 2', with no Eldrazi: Enlightened Tutor #2 is the second shed, straight after Emperion.)
    const GameState s = MakeTtd({kET, kET, kEmrakul, kForest, kStomp, kElf, kEmp}, {});
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{6, 2, 1, 5, 0, 3, 4});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: mana quotas (Q8) -- Triad's 6 sources / RRR before One with the Multiverse's 8 / UU")
{
    // Board: Forest, Stomping Ground x2. Sources 3, red 2, blue 0.
    // Hand (9): 0 Triad, 1 Congregation, 2 Sacred Foundry, 3 Breeding Pool, 4 Breeding Pool, 5 Overgrowth, 6 Forest,
    // 7 Worldly, 8 Emperion.
    // LAND FLOOR (one hand land): Sacred Foundry covers Triad's missing third red -> kept. Sources 4, red 3.
    // TRIAD MANA (sources < 6): the accelerant Overgrowth (2) -> sources 6. Met.
    // OWTM MANA (sources < 8, blue 0): the Breeding Pools cover UU -> both (sources 8, blue 2). Met: the Forest overflows.
    // Shed: Emperion | Forest | the Pools (reverse pick) | Worldly | Congregation | Overgrowth | Triad | Sacred Foundry.
    // The red source (Triad's RRR) outranks the blue ones (One with the Multiverse's UU, "if hand space permits"), which
    // outrank a plain Forest once Triad's mana is met.
    const GameState s = MakeTtd({kTriad, kCong, kFoundry, kPool, kPool, kOG, kForest, kWorldly, kEmp},
                                { {kForest}, {kStomp}, {kStomp} });
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{8, 6, 4, 3, 7, 1, 5, 0, 2});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: a WEAK One with the Multiverse (UU uncovered, Triad kept) sheds after the mana overflow")
{
    // Board: Forest, Stomping Ground x2, Sacred Foundry. Sources 4, red 3, blue 0.
    // Hand: 0 Triad, 1 One with the Multiverse, 2 Terastodon, 3 Forest, 4 Forest, 5 Overgrowth, 6 Wild Growth,
    // 7 Congregation.
    // LAND FLOOR: Forest #1 (index 3; the copies are identical). Sources 5. TRIAD MANA: Overgrowth -> 7 (>= 6, red 3: met).
    // OWTM MANA (7 < 8): Wild Growth (an accelerant over a land) -> 8; then no blue anywhere -> met. Overflow: Forest #2.
    // One with the Multiverse: blue 0 on board + hand, Triad kept -> WEAK (tier 5). Not promoted -> Terastodon tier 6.
    // Shed: Forest #2 | One with the Multiverse | Terastodon | Wild Growth | Congregation | Overgrowth | Triad | Forest #1.
    const GameState s = MakeTtd({kTriad, kOwtm, kTera, kForest, kForest, kOG, kWG, kCong},
                                { {kForest}, {kStomp}, {kStomp}, {kFoundry} });
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{4, 1, 2, 6, 7, 5, 0, 3});
    CheckPermutationTtd(s);
}

TEST_CASE("Triple Triad discard buckets: a deliberately stacked top -- the shuffling Eldrazi lose their cheap-shed status")
{
    // Hand (9): 0 Triad, 1 Emrakul, 2 Ulamog, 3 Kozilek, 4 Forest, 5 Stomping Ground, 6 Arbor Elf, 7 Congregation,
    // 8 Congregation. Empty board; no route. LAND FLOOR: Stomping, Forest. TRIAD MANA: Arbor Elf.
    // Unstacked: tier 2 Emrakul, Kozilek, Ulamog (shufflers first, then MV); tier 3 Congregation #2; then Congregation,
    //   Arbor Elf, Triad, Forest, Stomping.
    GameState s = MakeTtd({kTriad, kEmrakul, kUlamog, kKozilek, kForest, kStomp, kElf, kCong, kCong}, {});
    s.players[0].library.push_back(PhTtd(kTera, 100));
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{1, 3, 2, 8, 7, 6, 0, 4, 5});
    // Stacked (the tutored card is still on top): Ulamog alone in tier 2; Emrakul and Kozilek move behind every other
    // overflow card (tier 7: their shuffle would destroy the stack).
    s.top_stacked_card_number = 100;
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{2, 8, 1, 3, 7, 6, 0, 4, 5});
    CheckPermutationTtd(s);
    // A stamp whose card is no longer on top is not a stack.
    s.top_stacked_card_number = 99;
    CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{1, 3, 2, 8, 7, 6, 0, 4, 5});
}

TEST_CASE("Triple Triad discard buckets: opponent permanents never count (1v1 / 2HG), from either seat")
{
    // The 'Bottom 2' hand with the OPPONENT holding One with the Multiverse, Triple Triad, lands and an Overgrowth: none of
    // it is ours, so Emperion still sheds first (no One with the Multiverse of OURS), the Enlightened Tutor is still the
    // Triad proxy, and the order is 'Bottom 2''s exactly.
    const std::vector<std::string> hand = {kForest, kFoundry, kWG, kOG, kET, kET, kEmp};
    for (int me = 0; me < 2; ++me)
    {
        INFO("active seat " << me);
        const int opp = 1 - me;
        const std::vector<BoardTtd> board = { {kOwtm, opp}, {kTriad, opp}, {kForest, opp}, {kPool, opp}, {kOG, opp, 2},
                                              {kEmrakul, opp}, {kElf, opp} };
        const GameState s = MakeTtd(hand, board, me);
        CHECK(TripleTriadProvider::BucketShedOrder(s) == std::vector<int>{6, 5, 2, 3, 4, 1, 0});
        CHECK(Ttd(s, 1) == std::vector<int>{6});
        CheckPermutationTtd(s);
    }
    // An empty hand: the generic path (no crash).
    const GameState e = MakeTtd({}, { {kOwtm, 1} });
    CHECK(Ttd(e, 1).empty());
}

// ---- the shipped bucket bottoming on the real deck ---------------------------------------------------------------------
namespace
{
const char* kTtDeck = "decks/Triple Triad/Triple Triad.cod";

struct ArmScopeTtd
{
    ArmScopeTtd(std::initializer_list<std::pair<heurarm::Slot, int>> v)
    { for (const auto& p : v) { heurarm::t_arm[p.first] = static_cast<std::int8_t>(p.second); } }
    ~ArmScopeTtd() { heurarm::Clear(); }
};

GameState OpeningTtd(const Decklist& deck, std::uint64_t seed)
{
    GameState s = GoldFishRunner::SetupGame(deck, seed);
    DrawIntoHand(s, s.active_player_index, 7, HandEntryReason::Opening);
    return s;
}

// The provider's sequential cleanup picks on the pre-game state (what BottomCards does via the buckets).
std::vector<int> SequentialPicksTtd(GameState s, const MulliganProfile& prof, int n)
{
    std::vector<int> out;
    const ScopedBottomKeepTarget target(static_cast<int>(s.ActivePlayer().hand.size()) - n);
    for (int i = 0; i < n; ++i)
    {
        const GameState pre = AIEngine::BottomPreGameState(s);
        CHECK(pre.turn_number == 1);
        const std::vector<int> cand = ResolveProvider(pre).CleanupDiscardCandidates(pre, &prof.required_pieces);
        REQUIRE(cand.size() == 1);
        Player& ap = s.ActivePlayer();
        out.push_back(ap.hand[static_cast<std::size_t>(cand.front())].m_number);
        ap.hand.erase(ap.hand.begin() + cand.front());
    }
    return out;
}
}   // namespace

TEST_CASE("Ship opt-in: Triple Triad with no keep table bottoms via its buckets by default (no trial games)")
{
    EnsureCardsTtd();
    const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(kTtDeck));
    const MulliganProfile prof = MulliganProfile::DefaultProfile();
    REQUIRE_FALSE(prof.HasExhaustiveKeep());
    for (std::uint64_t seed = 84101; seed < 84104; ++seed)
    {
        const GameState s = OpeningTtd(deck, seed);
        REQUIRE(std::string(ResolveProvider(s).Name()) == "TripleTriad");
        REQUIRE(ResolveProvider(s).HasCleanupDiscardPolicy(s));
        REQUIRE(ResolveProvider(s).ShipsBucketBottoming(s));
        { ArmScopeTtd arm{{heurarm::TRIPLE_BUCKET_BOTTOM, 0}}; CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
        { ArmScopeTtd arm{{heurarm::TRIPLE_BUCKET_DISCARD, 0}};
          CHECK_FALSE(ResolveProvider(s).HasCleanupDiscardPolicy(s));
          CHECK_FALSE(ResolveProvider(s).ShipsBucketBottoming(s)); }
        // The other decks' ship levers are independent of this one.
        { ArmScopeTtd arm{{heurarm::WILDPAIR_BUCKET_BOTTOM, 0}, {heurarm::CANTRIPS_BUCKET_BOTTOM, 0}};
          CHECK(ResolveProvider(s).ShipsBucketBottoming(s)); }
        for (int n = 1; n <= 3; ++n)
        {
            INFO("Triple Triad seed " << seed << " N = " << n);
            AIEngine eng(prof, 1, 1);
            int trials = 0;
            eng.SetBottomTrialObserver([&](const GameState&) { ++trials; });
            GameState t = s;
            eng.TestBottomCards(t, n, 8);
            CHECK(trials == 0);   // the buckets decide: no trial games
            CHECK(eng.LastBottomedNumbers() == SequentialPicksTtd(s, prof, n));
            CHECK(static_cast<int>(t.ActivePlayer().hand.size()) == 7 - n);
        }
    }
}
