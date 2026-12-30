// set6 fix A (land choice, 2026-12-26): THE BASICS RULE (USER 2026-12-26, verbatim: "Yes, against burn we should be
// using basics whenever possible. (as long as it doesn't mess up our mana)"; ORDER-ONLY since the USER's 2026-12-28
// clarification: "When I say basics against burn I mean for fetch lands and even then it is not a hard prune as we need
// to fill in our colours. [...] For regular non-basics you play them whenever it is convenient, taking advantage of
// cases where we don't need the mana in particular.") and LAND NEED (pip-level colour need in a duel side's fetch /
// land-search choice). ai/duel/DuelProviders.h: LandNeedScore, BestBasicFirst, DuelLandPickOrder,
// RuledFetchPrune(basics_first); DuelBase.h: the provider wiring.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "ai/duel/OpponentProfile.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/SubtypeRegistry.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void LoadCardsLc()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
int g_num = 1000;
Card CardL(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = ++g_num;
    return c;
}
const CardDefinition& DefL(const std::string& n)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(n);
    REQUIRE(d != nullptr);
    return *d;
}
GameState BaseL()
{
    LoadCardsLc();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.own_death_live = true;
    return s;
}
void Board(GameState& s, const std::string& name)
{
    Permanent p;
    p.card = CardL(name);
    p.controller_index = 0;
    s.battlefield.push_back(p);
}
void Hand(GameState& s, const std::string& name) { s.players[0].hand.push_back(CardL(name)); }
using V = std::vector<std::string>;
using P = std::vector<std::vector<std::string>>;
// Duel-thread hooks for a scope, restored after.
struct DuelThread
{
    bool ll = duelhook::t_land_life;
    int fm = duelhook::t_fetch_mode;
    DuelThread() { duelhook::t_land_life = true; duelhook::t_fetch_mode = 3; }
    ~DuelThread() { duelhook::t_land_life = ll; duelhook::t_fetch_mode = fm; }
};
struct ArmScope
{
    heurarm::Arm saved = heurarm::t_arm;
    ~ArmScope() { heurarm::t_arm = saved; }
};
}  // namespace

TEST_CASE("LAND NEED: EE's fetch takes the second white source for {W}{W}, not a third Forest (set6 item 4)")
{
    // Board Temple Garden + Forest; hand Opalescence ({2}{W}{W}). No colour is MISSING (Temple Garden makes W), so the
    // colour-level rule (b) kept the first basic, Forest. Plains pays the second W pip.
    GameState s = BaseL();
    Board(s, "Temple Garden");
    Board(s, "Forest");
    Hand(s, "Opalescence");
    CHECK(duelprov::LandNeedScoreOf(s, 0, V{ "Plains" }) > duelprov::LandNeedScoreOf(s, 0, V{ "Forest" }));
    CHECK(duelprov::LandNeedScoreOf(s, 0, V{ "Plains" }) == duelprov::LandNeedScoreOf(s, 0, V{ "Temple Garden" }));
    for (bool pressured : { true, false })
    {
        V c{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, c, false, pressured);
        CHECK(c == V{ "Plains" });
    }
    {   // the lever off: the colour-level rule, as before (Forest)
        ArmScope a;
        heurarm::t_arm[heurarm::DUEL_LAND_NEED] = 0;
        V c{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, c, false, true);
        CHECK(c == V{ "Forest" });
    }
}

TEST_CASE("BASICS RULE: a fetch ORDERS first the basic that pays what the dual pays; the nonbasic stays a target")
{
    {   // board Forest, hand Sterling Grove ({G}{W}): Plains pays the W exactly as Temple Garden does -> Plains first,
        // and Forest and Temple Garden stay, in their order (an ORDER, never a restriction: USER 2026-12-28)
        GameState s = BaseL();
        Board(s, "Forest");
        Hand(s, "Sterling Grove");
        V c{ "Forest", "Plains", "Temple Garden" };
        CHECK(duelprov::BestBasicFirst(s, 0, c));
        CHECK(c == V{ "Plains", "Forest", "Temple Garden" });
        // ...the end-of-turn crack: rule (a) alone takes Temple Garden (the most colours, tapped); vs a punisher the
        // basic leads and Temple Garden is still offered (fetching a nonbasic vs burn stays findable)
        V d{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, d, true, true, nullptr, true);
        CHECK(d == V{ "Plains", "Temple Garden" });
        V e{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, e, true, true, nullptr, false);
        CHECK(e == V{ "Temple Garden" });
        // ...our turn: WP21's own rule (b) (no needed colour the dual gives that a basic does not -- a USER-ruled prune
        // independent of the basics rule) keeps the basic, with or without the basics rule
        V f{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, f, false, true, nullptr, true);
        CHECK(f == V{ "Plains" });
        V g{ "Forest", "Plains", "Temple Garden" };
        duelprov::RuledFetchPrune(s, 0, g, false, true, nullptr, false);
        CHECK(g == V{ "Plains" });
    }
    {   // no lands yet: a basic leaves one of Grove's two colours uncastable -- that messes up our mana: no reorder
        GameState s = BaseL();
        Hand(s, "Sterling Grove");
        V c{ "Forest", "Plains", "Temple Garden" };
        CHECK_FALSE(duelprov::BestBasicFirst(s, 0, c));
        CHECK(c == V{ "Forest", "Plains", "Temple Garden" });
    }
    {   // no Plains among the targets: Forest does not pay W, so Temple Garden is not moved behind it
        GameState s = BaseL();
        Board(s, "Forest");
        Hand(s, "Sterling Grove");
        V c{ "Temple Garden", "Forest" };
        CHECK_FALSE(duelprov::BestBasicFirst(s, 0, c));
        CHECK(c == V{ "Temple Garden", "Forest" });
    }
    {   // EE vs Midrange Burn game 1 (set6 re-run): Temple Garden + Wild Growth in play, hand Opalescence, Sterling Grove,
        // Idyllic Tutor, Enchantress's Presence, Wild Growth: both basics tie on matched pips; W is the colour short
        GameState s = BaseL();
        Board(s, "Temple Garden");
        Hand(s, "Opalescence");
        Hand(s, "Sterling Grove");
        Hand(s, "Idyllic Tutor");
        Hand(s, "Enchantress's Presence");
        Hand(s, "Wild Growth");
        CHECK(duelprov::LandNeedScoreOf(s, 0, V{ "Plains" }) > duelprov::LandNeedScoreOf(s, 0, V{ "Forest" }));
        V c{ "Forest", "Plains" };
        // all basic: BestBasicFirst leaves it to the ruled prune / search
        CHECK_FALSE(duelprov::BestBasicFirst(s, 0, c));
        CHECK(c == V{ "Forest", "Plains" });
        V d{ "Forest", "Plains", "Temple Garden" };
        CHECK(duelprov::BestBasicFirst(s, 0, d, true));
        CHECK(d == V{ "Plains", "Forest", "Temple Garden" });
    }
    {   // EE vs Midrange Burn game 0 (set6 re-run), our turn: Plains in play, hand Forest x2, Opalescence x2, Sterling
        // Grove, Force of Vigor, Enchanted Evening. W is the short colour, so Temple Garden's tie-break beats Forest's --
        // but Forest pays as much (coarse score): the basics rule puts Forest first, and the shock stays a target
        GameState s = BaseL();
        Board(s, "Plains");
        for (const char* n : { "Forest", "Forest", "Opalescence", "Opalescence", "Sterling Grove", "Force of Vigor",
                               "Enchanted Evening" })
        { Hand(s, n); }
        V c{ "Forest", "Plains", "Temple Garden" };
        CHECK(duelprov::BestBasicFirst(s, 0, c));
        CHECK(c == V{ "Forest", "Plains", "Temple Garden" });   // Forest already leads; nothing dropped
    }
    {   // the end-of-turn crack with a second fetch in hand (EE vs Midrange Burn, set6): next turn's Heath finds the other
        // colour, so a basic now does not mess up the mana -- but on our turn (the mana is needed now) no basic leads
        GameState s = BaseL();
        Hand(s, "Sterling Grove");
        Hand(s, "Windswept Heath");
        V c{ "Forest", "Plains", "Temple Garden" };
        CHECK(duelprov::BestBasicFirst(s, 0, c, true));
        CHECK(c.size() == 3);
        CHECK(c.front() != "Temple Garden");
        CHECK(std::find(c.begin(), c.end(), "Temple Garden") != c.end());
        V d{ "Forest", "Plains", "Temple Garden" };
        CHECK_FALSE(duelprov::BestBasicFirst(s, 0, d, false));
        CHECK(d == V{ "Forest", "Plains", "Temple Garden" });
    }
    {   // all basic: nothing for the rule to order
        GameState s = BaseL();
        V c{ "Forest", "Plains" };
        CHECK_FALSE(duelprov::BestBasicFirst(s, 0, c));
    }
    {   // PutFirst: moves a present name to the front (the rest in order), inserts an absent one
        V c{ "Forest", "Temple Garden", "Plains" };
        duelprov::PutFirst(c, "Plains");
        CHECK(c == V{ "Plains", "Forest", "Temple Garden" });
        V d{ "Temple Garden" };
        duelprov::PutFirst(d, "Plains");
        CHECK(d == V{ "Plains", "Temple Garden" });
    }
}

TEST_CASE("LAND NEED: Myriad Landscape's two Mountains come first when the hand needs red (set6 item 2)")
{
    GameState s = BaseL();
    Board(s, "Blood Crypt");
    Board(s, "Island");
    Hand(s, "Unpredictable Cyclone");
    Hand(s, "Unpredictable Cyclone");
    P picks{ { "Island", "Island" }, { "Mountain", "Mountain" } };
    duelprov::DuelLandPickOrder(s, 0, false, true, picks);
    CHECK(picks == P{ { "Mountain", "Mountain" }, { "Island", "Island" } });
    P same{ { "Island", "Island" }, { "Mountain", "Mountain" } };
    duelprov::DuelLandPickOrder(s, 0, false, false, same);   // neither lever: the given order
    CHECK(same == P{ { "Island", "Island" }, { "Mountain", "Mountain" } });
}

TEST_CASE("BASICS RULE: the opponent profile reads Price of Progress off card data")
{
    LoadCardsLc();
    struct Want { const char* path; bool punisher; };
    const Want want[] = {
        { "decks/Midrange Burn/Midrange Burn.cod",                 true },
        { "decks/Stompy Surprise/Stompy Surprise.cod",             false },
        { "decks/Enchanted Evening/Enchanted Evening.cod",         false },
        { "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod", false },
    };
    for (const Want& w : want)
    {
        CAPTURE(w.path);
        const Decklist deck = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(w.path));
        const duelprov::OpponentProfile p = duelprov::DeriveOpponentProfile(
            deck, duelprov::DuelProviderFor(DetectDecisionProvider(deck), duelprov::OpponentProfile{}));
        CHECK(p.punishes_nonbasics == w.punisher);
    }
}

TEST_CASE("BASICS RULE + LAND NEED: wired through the duel provider only, on a duel side's real decisions")
{
    LoadCardsLc();
    const Decklist cyc = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"));
    const DecisionProvider& gold = DetectDecisionProvider(cyc);
    duelprov::OpponentProfile burn, calm;
    burn.punishes_nonbasics = true;
    const DecisionProvider* d_burn = duelprov::DuelProviderFor(gold, burn);
    const DecisionProvider* d_calm = duelprov::DuelProviderFor(gold, calm);
    REQUIRE(d_burn != nullptr);
    REQUIRE(d_calm != nullptr);
    GameState s = BaseL();
    Hand(s, "Mountain");
    Hand(s, "Steam Vents");
    Hand(s, "Lightning Bolt");
    const CardDefinition& vents = DefL("Steam Vents");
    {   // NO land-drop rule (USER 2026-12-28: "For regular non-basics you play them whenever it is convenient"): Steam
        // Vents is offered against a punisher even though the Mountain in hand pays the Bolt as well; the search decides
        DuelThread t;
        CHECK(d_burn->LandPlayOffered(s, 0, vents));
        CHECK(d_calm->LandPlayOffered(s, 0, vents));
        CHECK(gold.LandPlayOffered(s, 0, vents));
        CHECK(d_burn->GreedyLandHonoursOffer() == gold.GreedyLandHonoursOffer());   // the deck's greedy, unchanged
    }
    CHECK(d_burn->LandPlayOffered(s, 0, vents));
    // The fetch: the end-of-turn crack vs a punisher (board Forest, hand Sterling Grove) offers Plains FIRST and Temple
    // Garden too; without a punisher, WP21's rule (a) alone (the most-colours land, tapped).
    GameState f = BaseL();
    Board(f, "Forest");
    Hand(f, "Sterling Grove");
    {
        DuelThread t;
        V c{ "Forest", "Plains", "Temple Garden" };
        d_burn->DuelFetchTargets(f, 0, c, true, nullptr);
        CHECK(c == V{ "Plains", "Temple Garden" });
        V d{ "Forest", "Plains", "Temple Garden" };
        d_calm->DuelFetchTargets(f, 0, d, true, nullptr);
        CHECK(d == V{ "Temple Garden" });
    }
    {   // the lever off: as without a punisher
        DuelThread t;
        ArmScope a;
        heurarm::t_arm[heurarm::DUEL_BASICS_VS_PUNISHER] = 0;
        V c{ "Forest", "Plains", "Temple Garden" };
        d_burn->DuelFetchTargets(f, 0, c, true, nullptr);
        CHECK(c == V{ "Temple Garden" });
    }
    // Myriad Landscape (count 2, basic only, sharing a type) short on red with two Cyclones in hand: the Mountains lead
    // and the Cyclone doctrine's two searched picks both stay.
    GameState m = BaseL();
    Board(m, "Blood Crypt");
    Board(m, "Island");
    Hand(m, "Unpredictable Cyclone");
    Hand(m, "Unpredictable Cyclone");
    {
        DuelThread t;
        P picks{ { "Island", "Island" }, { "Mountain", "Mountain" } };
        d_calm->LandSearchPickOrder(m, 0, 2, 0, true, true, SubtypeRegistry::kNone, picks);
        CHECK(picks.front() == V{ "Mountain", "Mountain" });
        CHECK(d_calm->LandSearchPickWidth(m, 0, 2, 0, true, true, SubtypeRegistry::kNone, picks) == 2);
    }
    {   // goldfish: the doctrine's order
        P picks{ { "Island", "Island" }, { "Mountain", "Mountain" } };
        gold.LandSearchPickOrder(m, 0, 2, 0, true, true, SubtypeRegistry::kNone, picks);
        CHECK(picks.front() == V{ "Island", "Island" });
    }
}

namespace
{
// Our side (player 0 in our own state): a held Windswept Heath (#5) and a Forest (#6); the library holds a Plains, a
// Forest and a Temple Garden. Projected into the active side's state (we are player 1 there).
struct FetchBoard
{
    GameState own, act;
};
FetchBoard MakeFetchBoard()
{
    LoadCardsLc();
    FetchBoard b;
    for (GameState* g : { &b.own, &b.act })
    {
        g->players[0].life = 20;
        g->players[1].life = 20;
        g->turn_number = 5;
        duel::PrepareDuelState(*g);
    }
    for (const char* n : { "Windswept Heath", "Forest" })
    {
        Permanent p;
        p.card = CardL(n);
        p.card.m_number = std::string(n) == "Forest" ? 6 : 5;
        p.controller_index = p.owner_index = 0;
        b.own.battlefield.push_back(p);
    }
    b.own.players[0].library.push_back(CardL("Plains"));
    b.own.players[0].library.push_back(CardL("Forest"));
    b.own.players[0].library.push_back(CardL("Temple Garden"));
    duel::Project(b.act, duel::Snapshot(b.own));
    return b;
}
int BfIdx(const GameState& g, int num)
{
    for (std::size_t i = 0; i < g.battlefield.size(); ++i) { if (g.battlefield[i].card.m_number == num) { return static_cast<int>(i); } }
    return -1;
}
std::vector<duelresp::Option> FetchMenu(const FetchBoard& b, const StackEntry& spell)
{
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &spell;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    std::vector<duelresp::Option> out;
    opresp::FetchResponseMenu(mc, out);
    return out;
}
}  // namespace

TEST_CASE("FETCH RESPONSE: a held fetch is cracked in response to a spell that takes it (set6 item 5)")
{
    FetchBoard b = MakeFetchBoard();
    CHECK((opresp::FetchResponseWindows(b.own) & duelhook::WindowBit(duelhook::Window::AfterCast)) != 0);
    const int heath = BfIdx(b.act, duel::kProjBase + 5);
    REQUIRE(heath >= 0);
    StackEntry seas;
    seas.type = StackEntry::EntryType::Spell;
    seas.source = CardL("Spreading Seas");
    seas.controller_index = 0;
    Target t;
    t.type = Target::Type::Permanent;
    t.permanent_index = heath;
    seas.targets.push_back(t);
    const std::vector<duelresp::Option> m = FetchMenu(b, seas);
    REQUIRE(!m.empty());
    for (const duelresp::Option& o : m)
    {
        CHECK(o.label.find("Windswept Heath cracked in response") != std::string::npos);
        CHECK(o.remap_spell_targets);
        REQUIRE(o.drop_spell_targets.size() == 1);
        CHECK(o.drop_spell_targets[0] == duel::kProjBase + 5);
    }
    // Applied in the active state: the Heath's projection leaves, we pay 1 life, the fetched land's projection enters.
    GameState x = b.act;
    const std::size_t n0 = x.battlefield.size();
    m[0].pay_active(x);
    CHECK(BfIdx(x, duel::kProjBase + 5) < 0);
    CHECK(x.players[1].life == 19);
    m[0].resolve(x);
    CHECK(x.battlefield.size() == n0);
    // ...and in our own state, after the turn: the Heath sacrificed, a land fetched (1 life).
    GameState g = b.own;
    m[0].pay(g);
    m[0].resolve_own(g);
    CHECK(BfIdx(g, 5) < 0);
    CHECK(g.players[0].life == 19);
    CHECK(g.battlefield.size() == 2);
    // Targeting the Forest instead: no crack option (nothing takes the fetch).
    StackEntry seas2 = seas;
    seas2.targets[0].permanent_index = BfIdx(b.act, duel::kProjBase + 6);
    CHECK(FetchMenu(b, seas2).empty());
    // Terastodon (its enters trigger destroys noncreature permanents): the crack is offered on the creature spell.
    StackEntry tera;
    tera.type = StackEntry::EntryType::Spell;
    tera.source = CardL("Terastodon");
    tera.controller_index = 0;
    CHECK(!FetchMenu(b, tera).empty());
    // s9fix-rules item 5 (S9__Stompy__EE__02 seq 30-32): a Natural Order that PUTS Terastodon (directly, or through
    // Ghalta) carries Terastodon's searched targets on its put carrier. Naming our Heath: the crack is offered; naming
    // only the Forest: not; an unpinned Terastodon put: offered (its targets are picked at resolution).
    StackEntry order;
    order.type = StackEntry::EntryType::Spell;
    order.source = CardL("Natural Order");
    order.controller_index = 0;
    order.tutor_target = TeraPutChoicePin("Ghalta, Stampede Tyrant", TeraOppPin({ duel::kProjBase + 5 }), 0);
    CHECK(!FetchMenu(b, order).empty());
    order.tutor_target = TeraPutChoicePin("Terastodon", TeraOppPin({ duel::kProjBase + 6 }), 0);
    CHECK(FetchMenu(b, order).empty());
    order.tutor_target = std::string("Terastodon");
    CHECK(!FetchMenu(b, order).empty());
    order.tutor_target = std::string("Craterhoof Behemoth");
    CHECK(FetchMenu(b, order).empty());
    // nowindow (int13e repro of item 5): under nc the responder's menu reads the spell's PUBLIC copy, whose put choice
    // is cleared (wire::ClearPrivateStackRiders: empty tutor_target). Item 5's carrier read then never fired. The public
    // rule decides from the caster's hidden cards: no enters-destroy creature among them -> no option; a Terastodon in
    // the library (Natural Order finds it) -> offered; a Terastodon in HAND with a Ghalta in the library (Natural Order
    // -> Ghalta -> Terastodon) -> offered; a Ghalta CAST with a hidden Terastodon -> offered.
    {
        StackEntry pub = order;
        pub.tutor_target.clear();
        FetchBoard nb = MakeFetchBoard();
        nb.act.players[0].library.push_back(CardL("Llanowar Elves"));
        CHECK(FetchMenu(nb, pub).empty());
        nb.act.players[0].library.push_back(CardL("Terastodon"));
        CHECK(!FetchMenu(nb, pub).empty());
        FetchBoard gh = MakeFetchBoard();
        gh.act.players[0].hand.push_back(CardL("Terastodon"));
        gh.act.players[0].library.push_back(CardL("Ghalta, Stampede Tyrant"));
        CHECK(!FetchMenu(gh, pub).empty());
        StackEntry ghalta;
        ghalta.type = StackEntry::EntryType::Spell;
        ghalta.source = CardL("Ghalta, Stampede Tyrant");
        ghalta.controller_index = 0;
        CHECK(!FetchMenu(gh, ghalta).empty());
        FetchBoard none = MakeFetchBoard();
        CHECK(FetchMenu(none, ghalta).empty());
    }
    // At 1 life the crack cannot be paid.
    FetchBoard low = MakeFetchBoard();
    low.own.players[0].life = 1;
    CHECK(FetchMenu(low, seas).empty());
}

// THE UNTAPPED AXIS (duel-fetchfix, 2026-12-28): WP21's one-target outcomes keep "the most-colours land (paid: the line
// uses its mana now)". A land that cannot enter untapped breaks that premise, so it no longer stands alone against an
// untapped-capable target it does not dominate. CEN__EE__Cyclone__00 gi7020 round 6 (int10): Cyclone (Island, Steam
// Vents, Mountain in play; no black source) held Toxic Deluge ({2}{B}) facing an animated Exploration, Sterling Grove and
// Parallax Wave; the only Scalding Tarn target offered was the TAPPED Xander's Lounge, so Deluge (X = 4) off an untapped
// Watery Grave / Blood Crypt was unfindable. Card facts (cards.json): Xander's Lounge U/B/R, Island Swamp Mountain,
// enters_tapped; Watery Grave U/B and Blood Crypt B/R, etb_pay_life_to_untap 2; Toxic Deluge {2}{B}.
TEST_CASE("UNTAPPED AXIS: a tapped most-colours fetch target keeps the untapped-capable targets it does not dominate")
{
    GameState s = BaseL();
    Board(s, "Island");
    Board(s, "Steam Vents");
    Board(s, "Mountain");
    Hand(s, "Toxic Deluge");
    const V all{ "Island", "Mountain", "Steam Vents", "Watery Grave", "Blood Crypt", "Xander's Lounge" };
    {   // our turn, no pressure (rule (c)): the Lounge first, then every untapped-capable target no other target covers
        // on every axis (colours, untapped, land types; life is no axis unpressured) -- the black shocks are offered.
        // Island and Mountain go: Steam Vents covers both (it is a basic type superset, makes both colours, untaps).
        V c = all;
        duelprov::RuledFetchPrune(s, 0, c, false, false);
        CHECK(c == V{ "Xander's Lounge", "Steam Vents", "Watery Grave", "Blood Crypt" });
        CHECK(std::find(c.begin(), c.end(), "Watery Grave") != c.end());   // the Deluge line is findable
    }
    {   // the end-of-opponent's-turn crack (rule (a)): nothing is cast off it this turn -- the Lounge alone, as before
        V c = all;
        duelprov::RuledFetchPrune(s, 0, c, true, false);
        CHECK(c == V{ "Xander's Lounge" });
    }
    {   // pressured, on our turn, black missing (all three WP21 conditions hold): the whole fan, as before
        V c = all;
        duelprov::RuledFetchPrune(s, 0, c, false, true);
        CHECK(c == all);
    }
    {   // the kept land CAN enter untapped (no Lounge left): it dominates on the open axes -- one target, as before
        V c{ "Island", "Mountain", "Steam Vents", "Watery Grave", "Blood Crypt" };
        duelprov::RuledFetchPrune(s, 0, c, false, false);
        CHECK(c == V{ "Watery Grave" });
    }
    {   // at 2 life a shock cannot be paid (it would enter tapped): the untapped rivals are the basics
        GameState t = s;
        t.players[0].life = 2;
        V c = all;
        duelprov::RuledFetchPrune(t, 0, c, false, false);
        CHECK(c == V{ "Xander's Lounge", "Island", "Mountain" });
    }
    {   // vs a nonbasic punisher (the basics rule fronts a basic): the basic, the Lounge, then the untapped rivals
        V c = all;
        duelprov::RuledFetchPrune(s, 0, c, false, false, nullptr, true);
        REQUIRE(!c.empty());
        CHECK(std::find(c.begin(), c.end(), "Xander's Lounge") != c.end());
        CHECK(std::find(c.begin(), c.end(), "Watery Grave") != c.end());
        CHECK(std::find(c.begin(), c.end(), "Blood Crypt") != c.end());
    }
}
