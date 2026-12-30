// Grozoth G1 (2026-12-25): the Amulet of Vigor + bounce-land (Karoo) engine. The group-C draft
// (logs/grozoth/drafts/C-mana-engine.md, section 9) lists the lines that must be findable; each test pins one.
//
//  D1  under an untapper a Karoo may return ITSELF (it floats its bundle first) or another Karoo;
//  D2  a Gemstone Mine on its last counter is not "tapped in response" and returned (its tap sacrifices it);
//  D3  the bounce set keys a Mine by its mining counters (a spent Mine is a refresh line, not a Forest);
//  D4  a Karoo's own mana funds the turn's casts when an untapper untaps it;
//  D5  a shock land under an untapper declines the life (the trigger untaps it anyway);
//  R2  under an untapper the bounce set is not capped at kBounceSearchWidth (later candidates are a budget wave);
//  F4  the Fastbond + Amulet + Karoo loop stays tractable at an unlimited budget; G1b: the loop count is ONE plan
//      value (KarooLoopPin), and an Amulet cast this turn makes the Karoo's mana fund the turn.
//
// The new Grozoth cards (Azusa, Mana Reflection, ...) are G2's; these boards use Exploration for the extra drops
// and vanilla bodies for the payoff, so each line is the Karoo mechanics alone.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/EffectHandler.h"
#include "core/HeuristicDefaults.h"
#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/EngineFlags.h"
#include "ai/LandPlay.h"
#include "ai/TurnSolver.h"
#include "ai/SearchBudget.h"
#include "ai/HeuristicArm.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void LoadGz()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Dz(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_num = 100;

int PutZ(GameState& s, const std::string& name, bool tapped = false)
{
    Permanent p;
    p.card             = Dz(name).card;
    p.card.m_number    = ++g_num;
    p.controller_index = 0;
    p.owner_index      = 0;
    p.tapped           = tapped;
    if (Dz(name).params.enters_with_mana_counters > 0) { p.charge_counters = Dz(name).params.enters_with_mana_counters; }
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

void HandZ(GameState& s, const std::string& name)
{
    Card c = Dz(name).card;
    c.m_number = ++g_num;
    s.players[0].hand.push_back(c);
}

GameState FreshZ()
{
    LoadGz();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    // A library of bodies nothing on these boards can use this turn (the lookahead draws from it).
    for (int i = 0; i < 20; ++i)
    {
        Card c = Dz("Leatherback Baloth").card;
        c.m_number = 1000 + i;
        s.players[0].library.push_back(c);
        Card o = Dz("Leatherback Baloth").card;
        o.m_number = 2000 + i;
        s.players[1].library.push_back(o);
    }
    return s;
}

void ResolveAllZ(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

// The real turn: the executor's searched main phase at depth `depth`, budget 0 = UNLIMITED (the completeness bar).
GameState SearchedMainZ(const GameState& s, int depth, bool both_mains = false)
{
    TurnSolver::ClearPerGameCaches();
    AIEngine eng(MulliganProfile::DefaultProfile(), depth, 0);
    GameState t = s;
    eng.TakeTurn(t, true, ResolveAllZ);
    if (both_mains) { eng.TakeTurn(t, false, ResolveAllZ); }
    return t;
}

std::string DumpZ(const GameState& s)
{
    std::string o = "bf:";
    for (const Permanent& p : s.battlefield) { o += " " + p.card.m_name.str() + (p.tapped ? "(T)" : ""); }
    o += " | hand:";
    for (const Card& c : s.players[0].hand) { o += " " + c.m_name.str(); }
    o += " | life " + std::to_string(s.players[0].life) + " lands_played " + std::to_string(s.players[0].lands_played_this_turn)
       + " float " + std::to_string(s.floating_mana.Total());
    return o;
}

bool OnBfZ(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

int CountBfZ(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { ++n; } }
    return n;
}

// Play the hand copy of `name` as the land drop (the shared land-drop body both worlds use).
void PlayZ(GameState& s, const std::string& name)
{
    for (std::size_t i = 0; i < s.players[0].hand.size(); ++i)
    {
        if (s.players[0].hand[i].m_name.str() != name) { continue; }
        LandPlayOptions opts;
        REQUIRE(PlayLandFromHand(s, i, Dz(name), opts));
        return;
    }
    FAIL("land not in hand: " << name);
}

std::vector<int> LegalLandsZ(const GameState& s, int self)
{
    std::vector<int> legal;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        if (i == self || !s.battlefield[static_cast<std::size_t>(i)].card.IsLand()) { continue; }
        legal.push_back(i);
    }
    if (EnteringTappedUntapperCount(s, 0) > 0 && self >= 0) { legal.push_back(self); }   // BounceKarooLand's set
    return legal;
}

}   // namespace

TEST_CASE("Grozoth G1 D2: a Gemstone Mine on its last counter is not floatable; with two it is")
{
    GameState s = FreshZ();
    const int m = PutZ(s, "Gemstone Mine");
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 1;
    CHECK_FALSE(KarooBounceFloatable(s, s.battlefield[static_cast<std::size_t>(m)], Dz("Gemstone Mine")));
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 2;
    CHECK(KarooBounceFloatable(s, s.battlefield[static_cast<std::size_t>(m)], Dz("Gemstone Mine")));
}

TEST_CASE("Grozoth G1 D2: a Karoo bouncing a last-counter Mine floats nothing from it")
{
    GameState s = FreshZ();
    const int m = PutZ(s, "Gemstone Mine");
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 1;
    HandZ(s, "Simic Growth Chamber");
    PlayZ(s, "Simic Growth Chamber");   // the Mine is the only other land: it is the bounce
    CHECK(s.floating_mana.Total() == 0);
    bool mine_in_hand = false;
    for (const Card& c : s.players[0].hand) { if (c.m_name.str() == "Gemstone Mine") { mine_in_hand = true; } }
    CHECK(mine_in_hand);
}

TEST_CASE("Grozoth G1 D3: a spent Gemstone Mine is its own bounce candidate (a refresh), never folded with a Forest")
{
    // Under Amulet with a drop still open (the only board where replaying the Mine this turn is live; elsewhere the
    // USER rule returns the spent Forest, and it outranks a refresh by design). No land in hand, so the replay fold
    // is live: before the fix the spent Mine keyed "T*c" with the Forest and was folded away.
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    const int f = PutZ(s, "Forest", /*tapped=*/true);
    const int m = PutZ(s, "Gemstone Mine", /*tapped=*/true);
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 1;
    const int k = PutZ(s, "Simic Growth Chamber", /*tapped=*/false);
    s.players[0].lands_played_this_turn     = 1;
    s.players[0].bonus_land_drops_this_turn = 1;
    const std::vector<int> c = ResolveProvider(s).BounceSearchCandidates(s, 0, k, LegalLandsZ(s, k));
    CHECK(std::find(c.begin(), c.end(), m) != c.end());
    CHECK(std::find(c.begin(), c.end(), f) != c.end());
    CHECK(std::find(c.begin(), c.end(), k) != c.end());
    // A FRESH Mine (three counters) has nothing to refresh: it keys apart from the spent one by its counters.
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 3;
    const std::vector<int> c3 = ResolveProvider(s).BounceSearchCandidates(s, 0, k, LegalLandsZ(s, k));
    CHECK(c3.size() <= c.size());
}

TEST_CASE("Grozoth G1 D5: a shock land under Amulet of Vigor keeps the life and is untapped by the trigger")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    CHECK(LandWouldEnterTapped(s, Dz("Breeding Pool")));   // declines: enters tapped...
    CHECK(LandUsableOnEntry(s, Dz("Breeding Pool")));      // ...and is usable anyway
    HandZ(s, "Breeding Pool");
    PlayZ(s, "Breeding Pool");
    CHECK(s.players[0].life == 20);
    bool untapped = false;
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Breeding Pool") { untapped = !p.tapped; } }
    CHECK(untapped);
    // Without an untapper the payment is unchanged (pays when life allows).
    GameState t = FreshZ();
    CHECK_FALSE(LandWouldEnterTapped(t, Dz("Breeding Pool")));
}

TEST_CASE("Grozoth G1: two Amulets -- one Karoo entry floats its bundle and ends untapped")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Forest", /*tapped=*/true);
    HandZ(s, "Simic Growth Chamber");
    PlayZ(s, "Simic Growth Chamber");
    CHECK(s.floating_mana.Total() >= 2);
    CHECK(s.floating_mana.green >= 1);
    CHECK(s.floating_mana.blue >= 1);
}

TEST_CASE("Grozoth G1 D1: under Amulet the Karoo itself is a bounce candidate; a tapped same-name Karoo folds it")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    const int f = PutZ(s, "Forest", /*tapped=*/true);
    const int k = PutZ(s, "Simic Growth Chamber", /*tapped=*/false);   // untapped by the Amulet
    {
        const std::vector<int> c = ResolveProvider(s).BounceSearchCandidates(s, 0, k, LegalLandsZ(s, k));
        CHECK(std::find(c.begin(), c.end(), k) != c.end());
        CHECK(std::find(c.begin(), c.end(), f) != c.end());
    }
    // A tapped Simic Growth Chamber already out: returning it dominates returning the new one.
    GameState t = FreshZ();
    PutZ(t, "Amulet of Vigor");
    PutZ(t, "Forest", /*tapped=*/true);
    const int old_k = PutZ(t, "Simic Growth Chamber", /*tapped=*/true);
    const int new_k = PutZ(t, "Simic Growth Chamber", /*tapped=*/false);
    const std::vector<int> c = ResolveProvider(t).BounceSearchCandidates(t, 0, new_k, LegalLandsZ(t, new_k));
    CHECK(std::find(c.begin(), c.end(), new_k) == c.end());
    CHECK(std::find(c.begin(), c.end(), old_k) != c.end());
    // Without an untapper nothing changes: the Karoo is never its own candidate and another Karoo is excluded.
    GameState u = FreshZ();
    PutZ(u, "Forest", /*tapped=*/true);
    const int u_old = PutZ(u, "Selesnya Sanctuary", /*tapped=*/true);
    const int u_new = PutZ(u, "Simic Growth Chamber", /*tapped=*/true);
    const std::vector<int> cu = ResolveProvider(u).BounceSearchCandidates(u, 0, u_new, LegalLandsZ(u, u_new));
    CHECK(std::find(cu.begin(), cu.end(), u_new) == cu.end());
    CHECK(std::find(cu.begin(), cu.end(), u_old) == cu.end());
}

TEST_CASE("Grozoth G1 R2: under Amulet the bounce set is not capped at kBounceSearchWidth")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Forest", /*tapped=*/true);
    PutZ(s, "Selesnya Sanctuary", /*tapped=*/true);
    PutZ(s, "Azorius Chancery", /*tapped=*/true);
    const int m = PutZ(s, "Gemstone Mine", /*tapped=*/true);
    s.battlefield[static_cast<std::size_t>(m)].charge_counters = 1;
    const int k = PutZ(s, "Simic Growth Chamber", /*tapped=*/false);
    HandZ(s, "Island");   // a land in hand: no replay fold
    const std::vector<int> c = ResolveProvider(s).BounceSearchCandidates(s, 0, k, LegalLandsZ(s, k));
    CHECK(c.size() > DecisionProvider::kBounceSearchWidth);
}

TEST_CASE("Grozoth G1 D4: Forest + Amulet, hand Simic Growth Chamber + Kalonian Tusker -- the Karoo's mana casts the Tusker")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Forest");
    HandZ(s, "Simic Growth Chamber");
    HandZ(s, "Kalonian Tusker");
    s.players[1].life = 3;   // the Tusker cast now attacks for the kill next turn: casting it now is the faster line
    const GameState t = SearchedMainZ(s, 3, /*both_mains=*/true);
    INFO(DumpZ(t));
    CHECK(OnBfZ(t, "Kalonian Tusker"));
}

TEST_CASE("Grozoth G1 D1: Amulet + two Explorations + a Forest, hand Simic Growth Chamber -- the self-loop casts a six-drop")
{
    // SGC returns itself twice (floating {G}{U} each time) and the third play returns the Forest (floating {G}): seven
    // mana from three drops. Without the Karoo returning itself the most is four (the Forest's float, SGC, the Forest
    // replayed), so the Serpent ({4}{U}{U}) waits a turn.
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Exploration");
    PutZ(s, "Exploration");
    PutZ(s, "Forest");
    s.players[0].bonus_land_drops_this_turn = 2;   // the untap reset's fold of the two Explorations
    HandZ(s, "Simic Growth Chamber");
    HandZ(s, "Serpent of Yawning Depths");
    s.players[1].life = 6;   // a Serpent cast this turn kills next turn
    const GameState t = SearchedMainZ(s, 3, /*both_mains=*/true);
    INFO(DumpZ(t));
    CHECK(OnBfZ(t, "Serpent of Yawning Depths"));
}

TEST_CASE("Grozoth G1 F4: Fastbond + Amulet + Simic Growth Chamber loops at an unlimited budget, one damage per play after the first")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Fastbond");
    PutZ(s, "Forest", /*tapped=*/true);
    s.players[0].bonus_land_drops_this_turn = 64;   // Fastbond's unlimited drops (kUnlimitedDrops)
    s.own_death_live = true;   // StampDeckTraits arms it from Fastbond in a real game (G1b: it bounds the loop count)
    HandZ(s, "Simic Growth Chamber");
    HandZ(s, "Serpent of Yawning Depths");
    s.players[1].life = 6;
    const GameState t = SearchedMainZ(s, 2, /*both_mains=*/true);
    INFO(DumpZ(t));
    CHECK(OnBfZ(t, "Serpent of Yawning Depths"));
    const int plays = t.players[0].lands_played_this_turn;
    CHECK(plays >= 3);
    CHECK(t.players[0].life == 20 - (plays - 1));
}

TEST_CASE("Grozoth G1: under Amulet with a drop still open (no Fastbond damage) a Karoo leads the bounce order")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    const int f = PutZ(s, "Forest", /*tapped=*/true);
    const int k = PutZ(s, "Simic Growth Chamber", /*tapped=*/false);
    s.players[0].lands_played_this_turn     = 1;
    s.players[0].bonus_land_drops_this_turn = 1;   // an Exploration's drop is still open
    std::vector<int> r = ResolveProvider(s).BounceLandCandidates(s, 0, k, LegalLandsZ(s, k));
    REQUIRE_FALSE(r.empty());
    CHECK(r.front() == k);
    // The last drop of the turn: the Karoo stays on the battlefield (the spent Forest goes back).
    s.players[0].bonus_land_drops_this_turn = 0;
    r = ResolveProvider(s).BounceLandCandidates(s, 0, k, LegalLandsZ(s, k));
    CHECK(r.front() == f);
}

TEST_CASE("Grozoth G1 R1 / G1b F4: the five-play Fastbond + Amulet loop is ONE plan value -- found at the default levers")
{
    // Fastbond keeps the usual bounce order (each replay costs a life). Before the G1b loop fold the line that casts
    // Apex Altisaur this turn (SGC returns itself four times, then the Forest) was a NON-FRONT pick at each of five
    // site-10 drop occurrences, found only with MTG_BP_DEV_SEQ_DROP. With the fold it is one plan value at the first
    // drop (KarooLoopPin(4, k)), so the default arm finds it. Root solve at d3, unlimited budget, 7-turn horizon.
    // The ON arm is NOT run here: with the fold its compound slots multiply the loop axis at every occurrence and the
    // solve does not finish (see the ledger's G1b section; the lever's default is the USER's call).
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Fastbond");
    PutZ(s, "Forest", /*tapped=*/true);
    s.players[0].bonus_land_drops_this_turn = 64;
    s.own_death_live = true;   // as a real game with Fastbond (G1b: the loop count is bounded by the life total)
    HandZ(s, "Simic Growth Chamber");
    HandZ(s, "Apex Altisaur");
    s.players[1].life = 10;
    const heurarm::Arm saved = heurarm::t_arm;
    heurarm::t_arm[heurarm::BP_DEV_SEQ_DROP] = 0;
    TurnSolver::ClearPerGameCaches();
    int win = -1;
    (void)TurnSolver::SolveWithLookahead(s, true, 3, 7, nullptr, false, false, nullptr, &win);
    heurarm::t_arm = saved;
    CHECK(win == 5);   // cast now, attack next turn
}

// ---- G1b: the Karoo self-loop fold (F4) and an Amulet cast this turn ------------------------------------------------

TEST_CASE("Grozoth G1b F4: a loop pin returns the Karoo itself n times inside one drop, then resolves its final bounce")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Exploration");
    PutZ(s, "Exploration");
    PutZ(s, "Forest", /*tapped=*/true);
    s.players[0].bonus_land_drops_this_turn = 2;
    HandZ(s, "Simic Growth Chamber");
    {
        ScriptedBounceChoice pin(KarooLoopPin(2, 0));
        PlayZ(s, "Simic Growth Chamber");
    }
    INFO(DumpZ(s));
    CHECK(s.players[0].lands_played_this_turn == 3);   // the drop and two replays
    CHECK(s.floating_mana.Total() == 4);              // {G}{U} floated by each self-return
    CHECK(OnBfZ(s, "Simic Growth Chamber"));          // the last play's front bounce kept it (no drop left)
    CHECK_FALSE(OnBfZ(s, "Forest"));                  // ...and returned the spent Forest
    CHECK(g_karoo_loop_replay_number == 0);
}

TEST_CASE("Grozoth G1b F4: under Fastbond the loop stops before a replay that would kill (the Karoo stays in hand)")
{
    GameState s = FreshZ();
    PutZ(s, "Amulet of Vigor");
    PutZ(s, "Fastbond");
    PutZ(s, "Forest", /*tapped=*/true);
    s.players[0].bonus_land_drops_this_turn = 64;
    s.players[0].life = 3;
    HandZ(s, "Simic Growth Chamber");
    s.own_death_live = true;   // StampDeckTraits arms it from Fastbond in a real game
    {
        ScriptedBounceChoice pin(KarooLoopPin(10, 0));
        PlayZ(s, "Simic Growth Chamber");
    }
    INFO(DumpZ(s));
    // Plays 1 (free), 2 (life 2), 3 (life 1); a fourth would kill, so the third play's self-return ends the loop.
    CHECK(s.players[0].lands_played_this_turn == 3);
    CHECK(s.players[0].life == 1);
    CHECK(s.floating_mana.Total() == 6);
    CHECK_FALSE(OnBfZ(s, "Simic Growth Chamber"));
}

TEST_CASE("Grozoth G1b: Forest + hand Amulet, Simic Growth Chamber, Flinthoof Boar -- cast the Amulet, the Karoo pays the Boar")
{
    // Forest -> Amulet; Simic Growth Chamber enters untapped (the trigger), returns the spent Forest and taps for
    // {G}{U}: the Boar this turn, the kill next turn. Without the Amulet first the most is one mana.
    GameState s = FreshZ();
    PutZ(s, "Forest");
    HandZ(s, "Amulet of Vigor");
    HandZ(s, "Simic Growth Chamber");
    HandZ(s, "Flinthoof Boar");
    s.players[1].life = 2;
    const GameState t = SearchedMainZ(s, 3, /*both_mains=*/true);
    INFO(DumpZ(t));
    CHECK(OnBfZ(t, "Amulet of Vigor"));
    CHECK(OnBfZ(t, "Flinthoof Boar"));
}

// Grozoth G7 (2026-12-26): THE COMPLETENESS GUARD for any narrowing of the extra-drop half of the section window
// (TurnSolver::LandDropNewlyOpen). A Plan carries ONE land drop, so a second, DIFFERENT land from hand under
// Exploration is reachable only through that continuation, even though the land was in hand at the plan's root.
// Reading the bounce-land rule as "no extra-drop breakpoint when every land in hand was in hand at the root" would
// make this line unfindable at any budget. Both arms of MTG_BP_KAROO_CYCLE, d3 and d8, unlimited budget.
TEST_CASE("Grozoth G7 guard: Exploration, hand Forest + Breeding Pool + Kalonian Tusker -- both lands, then the Tusker")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        for (int depth : { 3, 8 })
        {
            heurarm::t_arm[heurarm::BP_KAROO_CYCLE] = static_cast<std::int8_t>(arm);
            GameState s = FreshZ();
            PutZ(s, "Exploration");
            s.players[0].bonus_land_drops_this_turn = 1;   // the untap reset's fold of the Exploration
            HandZ(s, "Forest");
            HandZ(s, "Breeding Pool");
            HandZ(s, "Kalonian Tusker");
            s.players[1].life = 3;   // a Tusker cast now attacks for the kill next turn
            const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
            heurarm::t_arm[heurarm::BP_KAROO_CYCLE] = -1;
            INFO("arm " << arm << " depth " << depth << " " << DumpZ(t));
            CHECK(OnBfZ(t, "Kalonian Tusker"));
            CHECK(t.players[0].lands_played_this_turn == 2);
        }
    }
}

// Grozoth G7: the Karoo lines under BOTH arms of the bounce-land cycle rule (MTG_BP_KAROO_CYCLE), at d3 and d8 with an
// unlimited budget: the rule may change how a line is reached, never whether it is found.
//  (a) Amulet + two Explorations, hand Forest + Simic Growth Chamber + Leatherback Baloth: the Forest played from hand,
//      the Karoo (untapped by the Amulet) returning it or itself, and a third drop make {G}{G}{G} this turn.
//  (b) G1 D1's self-loop board (Amulet + two Explorations + Forest, hand SGC + Serpent of Yawning Depths).
TEST_CASE("Grozoth G7: Karoo lines are found under both arms of the bounce-land cycle rule, d3 and d8, unlimited budget")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        for (int depth : { 3, 8 })
        {
            heurarm::t_arm[heurarm::BP_KAROO_CYCLE] = static_cast<std::int8_t>(arm);
            {
                GameState s = FreshZ();
                PutZ(s, "Amulet of Vigor");
                PutZ(s, "Exploration");
                PutZ(s, "Exploration");
                s.players[0].bonus_land_drops_this_turn = 2;
                HandZ(s, "Forest");
                HandZ(s, "Simic Growth Chamber");
                HandZ(s, "Leatherback Baloth");
                s.players[1].life = 4;   // a Baloth cast now attacks for the kill next turn
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("(a) arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Leatherback Baloth"));
            }
            {
                GameState s = FreshZ();
                PutZ(s, "Amulet of Vigor");
                PutZ(s, "Exploration");
                PutZ(s, "Exploration");
                PutZ(s, "Forest");
                s.players[0].bonus_land_drops_this_turn = 2;
                HandZ(s, "Simic Growth Chamber");
                HandZ(s, "Serpent of Yawning Depths");
                s.players[1].life = 6;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("(b) arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Serpent of Yawning Depths"));
            }
            heurarm::t_arm[heurarm::BP_KAROO_CYCLE] = -1;
        }
    }
}

// G8: the bounce-land rule's SOUNDNESS GUARD (TurnSolver::KarooCycleReadersAbsent, CardDefinition::land_return_inert).
// The rule keeps a land played from hand this section in the section snapshot, so its return is not a hand entry. That is
// sound only when nothing can use a land card in hand except as a land drop. With a discard outlet (Faithless Looting's
// discard, Brainstorm's put-back), a hand-size reader (Neheb), a land with a from-hand ability (Lonely Sandbar's
// cycling), a token (no definition) or a land that is a creature (Dryad Arbor: a creature card back in hand), the
// returned land IS new material, so the keep must not apply and the pre-rule reading (a hand entry) stands.
namespace
{
// A section snapshot holding `land` (played this section: on the battlefield now) and one card still in hand.
bool KeptAfterForget(GameState& s, int land_number)
{
    std::vector<int> snap = { land_number };
    for (const Card& c : s.players[0].hand) { snap.push_back(c.m_number); }
    TurnSolver::SectionForgetHandExits(snap, s, /*keep_played_lands=*/true);
    return std::find(snap.begin(), snap.end(), land_number) != snap.end();
}
}

TEST_CASE("Grozoth G8: every Grozoth card is land_return_inert; the hand readers and from-hand lands are not")
{
    LoadGz();
    for (const char* n : { "Apex Altisaur", "Breeding Pool", "Temple Garden", "Tooth and Nail", "Terastodon", "Grozoth",
                           "Iona, Shield of Emeria", "Blazing Archon", "Myojin of Life's Web", "Void Winnower",
                           "Nullstone Gargoyle", "Amulet of Vigor", "Trinket Mage", "Sol Ring", "Exploration", "Fastbond",
                           "Azusa, Lost but Seeking", "Simic Growth Chamber", "Azorius Chancery", "Selesnya Sanctuary",
                           "Mana Reflection", "Gemstone Mine", "Forest", "Windswept Heath", "Wooded Foothills",
                           "Ancient Stirrings", "Oboro, Palace in the Clouds" })
    {
        INFO(n);
        CHECK(Dz(n).land_return_inert);
    }
    for (const char* n : { "Brainstorm", "Faithless Looting", "Neheb, the Worthy", "Lonely Sandbar", "Dryad Arbor" })
    {
        INFO(n);
        CHECK_FALSE(Dz(n).land_return_inert);
    }
}

TEST_CASE("Grozoth G8 guard: a played land is kept only when no card in our zones can use a land card in hand")
{
    auto board = []
    {
        GameState s = FreshZ();
        PutZ(s, "Amulet of Vigor");
        PutZ(s, "Exploration");
        HandZ(s, "Simic Growth Chamber");
        return s;
    };
    {   // Grozoth's own cards only: the keep applies (the USER rule); off with the arm off
        GameState s = board();
        const int land = s.battlefield[PutZ(s, "Forest")].card.m_number;
        CHECK(KeptAfterForget(s, land));
        std::vector<int> snap = { land };
        TurnSolver::SectionForgetHandExits(snap, s, /*keep_played_lands=*/false);
        CHECK(snap.empty());
        CHECK(TurnSolver::KarooCycleReadersAbsent(s));
    }
    {   // Oboro returning itself (Mill's case): kept on an audited board
        GameState s = board();
        const int land = s.battlefield[PutZ(s, "Oboro, Palace in the Clouds")].card.m_number;
        CHECK(KeptAfterForget(s, land));
    }
    {   // a discard spell in hand: the returned land is fresh fodder
        GameState s = board();
        HandZ(s, "Faithless Looting");
        const int land = s.battlefield[PutZ(s, "Forest")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
    {   // a put-back draw in the GRAVEYARD still counts (every zone that could act is scanned)
        GameState s = board();
        Card c = Dz("Brainstorm").card;
        c.m_number = ++g_num;
        s.players[0].graveyard.push_back(c);
        const int land = s.battlefield[PutZ(s, "Forest")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
    {   // a hand-size reader on the battlefield
        GameState s = board();
        PutZ(s, "Neheb, the Worthy");
        const int land = s.battlefield[PutZ(s, "Forest")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
    {   // the returned land itself has an ability usable from hand (cycling)
        GameState s = board();
        const int land = s.battlefield[PutZ(s, "Lonely Sandbar")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
    {   // a token (no CardDefinition) fails closed
        GameState s = board();
        const int tok = PutZ(s, "Leatherback Baloth");
        s.battlefield[tok].is_token    = true;
        s.battlefield[tok].def_absent  = true;
        const int land = s.battlefield[PutZ(s, "Forest")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
    {   // a land that is a creature is a creature card back in hand (Myojin of Life's Web could put it): never kept
        GameState s = board();
        PutZ(s, "Myojin of Life's Web");
        const int land = s.battlefield[PutZ(s, "Dryad Arbor")].card.m_number;
        CHECK_FALSE(KeptAfterForget(s, land));
    }
}

// ---- Grozoth G9: MULTI-LAND PLANS (USER 2026-12-26; MTG_MULTI_LAND_PLANS, Plan::pre_lands) -------------------------
// "Are single plans not able to play multiple land drops? ... If we don't allow this then what is the reasoning and how
// to we avoid issues?" / "I can't see a great reason for the additional breakpoints on additional lands." With an extra
// drop open, a plan may play several (eligible) lands land-first, and the extra-drop half of site 10 stands down where
// the root list covers the next land (TurnSolver::MultiLandCoversDrop). Every line below must be found under BOTH arms
// (the lever on and off), at d3 and d8 with an UNLIMITED budget: the route may change, never what is findable.
// deck_has_landfall = false: the lever is deck-gated (static extra drops, no landfall) and an unstamped unit state
// defaults landfall to true.
namespace
{
GameState FreshMl()
{
    GameState s = FreshZ();
    s.deck_has_landfall = false;
    s.deck_has_static_land_drops = true;
    return s;
}
struct MlArm
{
    explicit MlArm(int arm) { heurarm::t_arm[heurarm::MULTI_LAND_PLANS] = static_cast<std::int8_t>(arm); }
    ~MlArm() { heurarm::t_arm[heurarm::MULTI_LAND_PLANS] = -1; }
};
bool CastsZ(const TurnSolver::Plan& p, const std::string& name)
{
    for (const Action& a : p.actions) { if (a.card_name.str() == name) { return true; } }
    return false;
}
}   // namespace

TEST_CASE("Grozoth G9: an open extra drop lists multi-land plans, one land order per pair of plain lands")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        MlArm _arm(arm);
        GameState s = FreshMl();
        PutZ(s, "Exploration");
        s.players[0].bonus_land_drops_this_turn = 1;
        HandZ(s, "Forest");
        HandZ(s, "Breeding Pool");
        HandZ(s, "Kalonian Tusker");
        s.phase = Phase::PreCombatMain;
        TurnSolver::ClearPerGameCaches();
        const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(s, true);
        int composite = 0, tusker_forest_first = 0, tusker_pool_first = 0;
        for (const TurnSolver::Plan& p : plans)
        {
            if (p.pre_lands.empty()) { continue; }
            ++composite;
            CHECK(p.pre_lands.size() == 1);
            if (!CastsZ(p, "Kalonian Tusker")) { continue; }
            if (p.pre_lands[0].name == "Forest" && p.land_to_play == "Breeding Pool") { ++tusker_forest_first; }
            if (p.pre_lands[0].name == "Breeding Pool" && p.land_to_play == "Forest") { ++tusker_pool_first; }
        }
        INFO("arm " << arm << " plans " << plans.size() << " composite " << composite);
        if (arm == 0) { CHECK(composite == 0); }
        else
        {
            CHECK(tusker_forest_first >= 1);   // both lands land-first, then {G}{G}: one plan
            CHECK(tusker_pool_first == 0);     // the twin order is folded (the two lands commute)
        }
    }
}

// G10: the cover is claimed only where the list REALLY holds the two-land line (Plan::ml_cover). A breadth cap on the
// post-X board or a group-wave tranche can leave a plan without its composite; this removes the composite by hand and
// checks the plan then keeps its extra-drop breakpoint (ml_cover false -> MultiLandCoversDropAtRoot false).
TEST_CASE("Grozoth G10: the multi-land cover is verified against the list, and refused when the composite is missing")
{
    MlArm _arm(1);
    GameState s = FreshMl();
    PutZ(s, "Exploration");
    s.players[0].bonus_land_drops_this_turn = 1;
    HandZ(s, "Forest");
    HandZ(s, "Breeding Pool");
    HandZ(s, "Kalonian Tusker");
    s.phase = Phase::PreCombatMain;
    TurnSolver::ClearPerGameCaches();
    std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(s, true);
    auto idle_forest = [](const TurnSolver::Plan& p)
    { return p.pre_lands.empty() && p.land_to_play == "Forest" && p.actions.empty() && p.land_slot == 0; };
    int covered = 0, bad = 0;
    for (const TurnSolver::Plan& p : plans)
    {
        if (!idle_forest(p)) { continue; }
        ++covered;
        CHECK(p.ml_cover);
        CHECK(TurnSolver::MultiLandCoversDropAtRoot(s, p));
    }
    REQUIRE(covered >= 1);
    // Drop every composite that plays Forest and Breeding Pool with no cast: the idle Forest plan's covered line.
    std::vector<TurnSolver::Plan> cut;
    for (const TurnSolver::Plan& p : plans)
    {
        const bool two_land_idle = p.pre_lands.size() == 1 && p.actions.empty()
            && ((p.pre_lands[0].name == "Forest" && p.land_to_play == "Breeding Pool")
                || (p.pre_lands[0].name == "Breeding Pool" && p.land_to_play == "Forest"));
        if (!two_land_idle) { cut.push_back(p); }
    }
    REQUIRE(cut.size() < plans.size());
    TurnSolver::MultiLandVerifyCoverForTest(s, cut);
    for (const TurnSolver::Plan& p : cut)
    {
        if (!idle_forest(p)) { continue; }
        if (p.ml_cover) { ++bad; }
        CHECK_FALSE(TurnSolver::MultiLandCoversDropAtRoot(s, p));
    }
    CHECK(bad == 0);
    // And the untouched list re-verifies to the same bits.
    std::vector<TurnSolver::Plan> again = plans;
    TurnSolver::MultiLandVerifyCoverForTest(s, again);
    for (std::size_t i = 0; i < plans.size(); ++i) { CHECK(again[i].ml_cover == plans[i].ml_cover); }
    // A list whose enumeration dropped breadth somewhere (a group cap, a condemnation, a truncation) covers nothing:
    // the post-plan board's continuations may hold a combination the post-X list did not.
    std::vector<TurnSolver::Plan> capped = plans;
    TurnSolver::MultiLandVerifyCoverForTest(s, capped, /*complete=*/false);
    for (const TurnSolver::Plan& p : capped) { CHECK_FALSE(p.ml_cover); CHECK_FALSE(TurnSolver::MultiLandCoversDropAtRoot(s, p)); }
}

TEST_CASE("Grozoth G9: two lands then the Tusker, and the Fastbond lands at low life, under both arms (d3, d8, b0)")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        MlArm _arm(arm);
        for (int depth : { 3, 8 })
        {
            {
                // The G7 guard board: Exploration, hand Forest + Breeding Pool + Kalonian Tusker.
                GameState s = FreshMl();
                PutZ(s, "Exploration");
                s.players[0].bonus_land_drops_this_turn = 1;
                HandZ(s, "Forest");
                HandZ(s, "Breeding Pool");
                HandZ(s, "Kalonian Tusker");
                s.players[1].life = 3;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("guard arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Kalonian Tusker"));
                CHECK(t.players[0].lands_played_this_turn == 2);
            }
            {
                // Fastbond at 3 life: three Forests (two damage) pay Leatherback Baloth; a fourth play would be lethal.
                GameState s = FreshMl();
                PutZ(s, "Fastbond");
                s.players[0].bonus_land_drops_this_turn = 64;   // Fastbond's unlimited drops (kUnlimitedDrops)
                s.own_death_live = true;
                s.players[0].life = 3;
                HandZ(s, "Forest");
                HandZ(s, "Forest");
                HandZ(s, "Forest");
                HandZ(s, "Forest");
                HandZ(s, "Leatherback Baloth");
                s.players[1].life = 4;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("fastbond arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Leatherback Baloth"));
                CHECK(t.players[0].life >= 1);
                CHECK(t.players[0].lands_played_this_turn >= 3);
            }
            {
                // A drop opener CAST mid-line: Forest, Fastbond, then three more Forests pay Leatherback Baloth AND the
                // Tusker (7 power: lethal next turn against 7 life; one land alone casts only one of them). (An
                // Exploration cast mid-line nets zero mana this turn -- it costs the mana its extra land makes -- so the
                // goldfish rightly ties "Forest, Exploration, Forest, Tusker" with "Forest, Tusker"; it cannot be the
                // decisive case.)
                GameState s = FreshMl();
                PutZ(s, "Forest");
                PutZ(s, "Forest");
                HandZ(s, "Fastbond");
                for (int k = 0; k < 4; ++k) { HandZ(s, "Forest"); }
                HandZ(s, "Leatherback Baloth");
                HandZ(s, "Kalonian Tusker");
                s.players[1].life = 7;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("fastbond-cast arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Fastbond"));
                CHECK(OnBfZ(t, "Leatherback Baloth"));
                CHECK(OnBfZ(t, "Kalonian Tusker"));
                CHECK(t.players[0].lands_played_this_turn >= 4);
            }
        }
    }
}

TEST_CASE("Grozoth G9: the Karoo lines (G7 (a), (b)) and the Amulet + Fastbond loop are found under both arms")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        MlArm _arm(arm);
        for (int depth : { 3, 8 })
        {
            {
                GameState s = FreshMl();
                PutZ(s, "Amulet of Vigor");
                PutZ(s, "Exploration");
                PutZ(s, "Exploration");
                s.players[0].bonus_land_drops_this_turn = 2;
                HandZ(s, "Forest");
                HandZ(s, "Simic Growth Chamber");
                HandZ(s, "Leatherback Baloth");
                s.players[1].life = 4;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("(a) arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Leatherback Baloth"));
            }
            {
                GameState s = FreshMl();
                PutZ(s, "Amulet of Vigor");
                PutZ(s, "Exploration");
                PutZ(s, "Exploration");
                PutZ(s, "Forest");
                s.players[0].bonus_land_drops_this_turn = 2;
                HandZ(s, "Simic Growth Chamber");
                HandZ(s, "Serpent of Yawning Depths");
                s.players[1].life = 6;
                const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
                INFO("(b) arm " << arm << " depth " << depth << " " << DumpZ(t));
                CHECK(OnBfZ(t, "Serpent of Yawning Depths"));
            }
        }
        {
            // G1 F4's Fastbond + Amulet + Karoo loop, plus a plain Forest in hand (an eligible prefix land), d2 b0.
            GameState s = FreshMl();
            PutZ(s, "Amulet of Vigor");
            PutZ(s, "Fastbond");
            PutZ(s, "Forest", /*tapped=*/true);
            s.players[0].bonus_land_drops_this_turn = 64;
            s.own_death_live = true;
            HandZ(s, "Forest");
            HandZ(s, "Simic Growth Chamber");
            HandZ(s, "Serpent of Yawning Depths");
            s.players[1].life = 6;
            const GameState t = SearchedMainZ(s, 2, /*both_mains=*/true);
            INFO("loop arm " << arm << " " << DumpZ(t));
            CHECK(OnBfZ(t, "Serpent of Yawning Depths"));
            CHECK(t.players[0].life == 20 - (t.players[0].lands_played_this_turn - 1));
        }
    }
}

// Grozoth G9, the MAZE'S END boards under both arms (the USER hopes the lever helps this deck): MultiDropBoard of
// test_mazes_end_i3.cpp (every Gate in HAND -- the multi-land plans' own case) and F7's s3 T4 shape (Guild Summit-free:
// two Sylvan Scryings tutor Maze's End and a Gate, both played after the tutors, then Maze's End fetches the tenth).
// The win must stay turn 5 under both arms at d3 (the I3 / F7 harness depth) and d8, unlimited budget.
#include "core/GameEngine.h"
namespace
{
const char* kMlGates[] = { "Azorius Guildgate", "Boros Guildgate", "Dimir Guildgate", "Golgari Guildgate",
                           "Gruul Guildgate", "Izzet Guildgate", "Orzhov Guildgate", "Rakdos Guildgate",
                           "Selesnya Guildgate", "Simic Guildgate" };
void PutMl(GameState& s, const char* name, int number)
{
    Permanent p;
    p.card = Dz(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
Card CMl(const char* name, int number) { Card c = Dz(name).card; c.m_number = number; return c; }
GameState MlBase()
{
    LoadGz();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.deck_has_landfall = false;
    s.deck_has_static_land_drops = true;
    return s;
}
GameState MlMultiDrop(int drops, int explorations)
{
    GameState s = MlBase();
    const int out = 10 - drops;
    for (int i = 0; i < out; ++i) { PutMl(s, kMlGates[i], 800 + i); }
    PutMl(s, "Amulet of Vigor", 850);
    for (int e = 0; e < explorations; ++e) { PutMl(s, "Exploration", 860 + e); }
    for (int i = out; i < 9; ++i) { s.players[0].hand.push_back(CMl(kMlGates[i], 870 + i)); }
    s.players[0].hand.push_back(CMl("Maze's End", 880));
    s.players[0].library.push_back(CMl(kMlGates[9], 890));
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(CMl("Forest", 900 + k)); }
    s.players[0].bonus_land_drops_this_turn = StaticExtraLandDrops(s, 0);
    return s;
}
GameState MlTutorThenTwoDrops()
{
    GameState s = MlBase();
    for (int i = 0; i < 8; ++i) { PutMl(s, kMlGates[i], 800 + i); }
    PutMl(s, "Amulet of Vigor", 850);
    PutMl(s, "Exploration", 860);
    s.players[0].hand.push_back(CMl("Sylvan Scrying", 870));
    s.players[0].hand.push_back(CMl("Sylvan Scrying", 871));
    s.players[0].library.push_back(CMl(kMlGates[8], 888));
    s.players[0].library.push_back(CMl("Maze's End", 880));
    s.players[0].library.push_back(CMl(kMlGates[9], 889));
    for (int k = 0; k < 12; ++k) { s.players[0].library.push_back(CMl("Forest", 900 + k)); }
    s.players[0].bonus_land_drops_this_turn = StaticExtraLandDrops(s, 0);
    return s;
}
int PlayOutMl(GameState& s, int depth)
{
    static const MazesEndProvider kMazeProv;
    s.m_provider = &kMazeProv;
    TurnSolver::ClearPerGameCaches();
    AIEngine eng(MulliganProfile::DefaultProfile(), depth, /*budget_ms=*/0);
    GameEngine ge(eng);
    return ge.PlayOutFrom(s, /*max_turns=*/7, GameEngine::ResumeAt::Main1);
}
}   // namespace

TEST_CASE("Grozoth G9: Maze's End two and three drops from hand, and F7's two drops after the tutors, both arms")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        MlArm _arm(arm);
        for (int depth : { 3, 8 })
        {
            { GameState s = MlMultiDrop(2, 1); INFO("2 drops arm " << arm << " d" << depth); CHECK(PlayOutMl(s, depth) == 5); }
            { GameState s = MlMultiDrop(3, 2); INFO("3 drops arm " << arm << " d" << depth); CHECK(PlayOutMl(s, depth) == 5); }
        }
        { GameState s = MlTutorThenTwoDrops(); INFO("F7 arm " << arm); CHECK(PlayOutMl(s, 3) == 5); }
    }
}

TEST_CASE("Grozoth G9: Maze's End F7 (two drops after the tutors) at d8, unlimited budget, both arms")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        MlArm _arm(arm);
        GameState s = MlTutorThenTwoDrops();
        INFO("F7 d8 arm " << arm);
        CHECK(PlayOutMl(s, 8) == 5);
    }
}

// ---- Grozoth G10: MULTI-LAND V2 (MTG_MULTI_LAND_V2): COMPOSABLE lands (CardDefinition::ml_commute_land) --------------
// The USER: "It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
// G9's lands were bpput non-readers only; Maze's End itself, the CLB colour Gates and the fastlands are readers there,
// so the Maze's End boards above never reached the multi-land route. Every line must be found under both v2 arms.
namespace
{
struct MlV2Arm
{
    explicit MlV2Arm(int arm) { heurarm::t_arm[heurarm::MULTI_LAND_V2] = static_cast<std::int8_t>(arm); }
    ~MlV2Arm() { heurarm::t_arm[heurarm::MULTI_LAND_V2] = -1; }
};
}   // namespace

TEST_CASE("Grozoth G10: the commute byte -- Maze's End, colour Gates, fastlands yes; Karoo, Lotus Vale, Plaza no")
{
    LoadGz();
    for (const char* n : { "Maze's End", "Sea Gate", "Gond Gate", "Baldur's Gate", "Blooming Marsh", "Graven Cairns",
                           "Thran Portal", "Azorius Guildgate", "City of Brass", "Forest" })
    { INFO(std::string(n)); CHECK(Dz(n).ml_commute_land); }
    for (const char* n : { "Golgari Rot Farm", "Simic Growth Chamber", "Lotus Vale", "Lotus Field", "Scorched Ruins",
                           "Gateway Plaza", "Windswept Heath", "Talon Gates of Madara" })
    { INFO(std::string(n)); CHECK_FALSE(Dz(n).ml_commute_land); }
}

TEST_CASE("Grozoth G10: with Maze's End in hand the multi-land plans exist only under v2, and the win stays turn 5")
{
    {
        MlArm _ml(1);
        for (int v2 = 0; v2 <= 1; ++v2)
        {
            MlV2Arm _v2(v2);
            GameState s = MlMultiDrop(2, 1);
            static const MazesEndProvider kMazeProv;
            s.m_provider = &kMazeProv;
            TurnSolver::ClearPerGameCaches();
            const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(s, true);
            int composite = 0, with_maze = 0;
            for (const TurnSolver::Plan& p : plans)
            {
                if (p.pre_lands.empty()) { continue; }
                ++composite;
                bool maze = p.land_to_play == "Maze's End";
                for (const TurnSolver::PreLand& pl : p.pre_lands) { maze = maze || pl.name == "Maze's End"; }
                if (maze) { ++with_maze; }
            }
            INFO("v2 " << v2 << " plans " << plans.size() << " composite " << composite);
            if (v2 == 0) { CHECK(composite == 0); }
            else { CHECK(with_maze >= 1); }
        }
    }
    for (int v2 = 0; v2 <= 1; ++v2)
    {
        MlArm _ml(1);
        MlV2Arm _v2(v2);
        for (int depth : { 3, 8 })
        {
            { GameState s = MlMultiDrop(2, 1); INFO("2 drops v2 " << v2 << " d" << depth); CHECK(PlayOutMl(s, depth) == 5); }
            { GameState s = MlMultiDrop(3, 2); INFO("3 drops v2 " << v2 << " d" << depth); CHECK(PlayOutMl(s, depth) == 5); }
        }
        { GameState s = MlTutorThenTwoDrops(); INFO("F7 v2 " << v2); CHECK(PlayOutMl(s, 3) == 5); }
    }
}

TEST_CASE("Grozoth G10: a fastland under Exploration -- both orders are lines (no fold), both lands then the Tusker")
{
    for (int v2 = 0; v2 <= 1; ++v2)
    {
        MlArm _ml(1);
        MlV2Arm _v2(v2);
        GameState s = FreshMl();
        PutZ(s, "Exploration");
        PutZ(s, "Forest");
        PutZ(s, "Forest");
        s.players[0].bonus_land_drops_this_turn = 1;
        HandZ(s, "Blooming Marsh");
        HandZ(s, "Forest");
        HandZ(s, "Kalonian Tusker");
        s.phase = Phase::PreCombatMain;
        TurnSolver::ClearPerGameCaches();
        const std::vector<TurnSolver::Plan> plans = TurnSolver::NcRootPlansForTest(s, true);
        int marsh_first = 0, forest_first = 0;
        for (const TurnSolver::Plan& p : plans)
        {
            if (p.pre_lands.size() != 1 || !p.actions.empty()) { continue; }
            if (p.pre_lands[0].name == "Blooming Marsh" && p.land_to_play == "Forest") { ++marsh_first; }
            if (p.pre_lands[0].name == "Forest" && p.land_to_play == "Blooming Marsh") { ++forest_first; }
        }
        INFO("v2 " << v2 << " marsh_first " << marsh_first << " forest_first " << forest_first);
        if (v2 == 0) { CHECK(marsh_first + forest_first == 0); }
        else { CHECK(marsh_first >= 1); CHECK(forest_first >= 1); }   // the fastland reads the land count: no fold
    }
}

// Grozoth G16: THE BOUNCED-LAND EXEMPTION (MTG_BP_BOUNCED_LAND, TurnSolver::BouncedLandsOnlyGain) and the widened readers
// audit (MTG_LAND_RET_WIDE, CardDefinition::land_return_inert_wide). Card numbers here are set below 128 by hand: the
// exemption's battlefield mask covers 1..127 (a deck's own numbers) and never exempts a higher one.
namespace
{
int SmallZ(GameState& s, int idx, int n) { s.battlefield[static_cast<std::size_t>(idx)].card.m_number = n; return n; }
// Move our battlefield permanent numbered `n` to hand (a Karoo's bounce, as the search sees its result).
void BounceZ(GameState& s, int n)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    {
        if (s.battlefield[i].card.m_number != n) { continue; }
        s.players[0].hand.push_back(s.battlefield[i].card);
        s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
        return;
    }
    FAIL("no permanent numbered " << n);
}
}

TEST_CASE("Grozoth G16: a land that started the section on the battlefield and is back in hand is no hand entry -- only with no drop open and no reader")
{
    auto board = []
    {
        GameState s = FreshZ();
        SmallZ(s, PutZ(s, "Amulet of Vigor"), 11);
        SmallZ(s, PutZ(s, "Forest"), 12);
        SmallZ(s, PutZ(s, "Simic Growth Chamber"), 13);   // the Karoo, played this turn
        s.players[0].lands_played_this_turn = 1;           // the only drop is spent
        return s;
    };
    {   // the plain case: Forest bounced, drop spent, Grozoth cards only -> exempt
        GameState s = board();
        const TurnSolver::BfLandMask m = TurnSolver::BattlefieldLandMask(s);
        CHECK(m.Has(12));
        CHECK(m.Has(13));
        CHECK_FALSE(m.Has(11));   // the Amulet is not a land
        const std::vector<int> before = TurnSolver::HandCardNumbers(s);   // empty hand at the section's open
        BounceZ(s, 12);
        CHECK(TurnSolver::SectionHandGainedACard(before, s));
        CHECK(TurnSolver::BouncedLandsOnlyGain(before, m, s, false));
        CHECK(TurnSolver::BouncedLandsOnlyGain(before, m, s, true));
    }
    {   // an open drop: the returned Forest is a land the root could not play -> breakpoint
        GameState s = board();
        s.players[0].lands_played_this_turn = 0;
        const TurnSolver::BfLandMask m = TurnSolver::BattlefieldLandMask(s);
        BounceZ(s, 12);
        CHECK_FALSE(TurnSolver::BouncedLandsOnlyGain({}, m, s, true));
    }
    {   // a land from the LIBRARY (not on the battlefield at the open) -> breakpoint
        GameState s = board();
        const TurnSolver::BfLandMask m = TurnSolver::BattlefieldLandMask(s);
        Card f = Dz("Forest").card;
        f.m_number = 20;
        s.players[0].hand.push_back(f);
        CHECK_FALSE(TurnSolver::BouncedLandsOnlyGain({}, m, s, true));
    }
    {   // the bounced land AND a drawn card -> breakpoint (every gained card must be a bounced land)
        GameState s = board();
        const TurnSolver::BfLandMask m = TurnSolver::BattlefieldLandMask(s);
        BounceZ(s, 12);
        Card k = Dz("Kalonian Tusker").card;
        k.m_number = 21;
        s.players[0].hand.push_back(k);
        CHECK_FALSE(TurnSolver::BouncedLandsOnlyGain({}, m, s, true));
    }
    {   // a reader in our zones (Faithless Looting in hand at the open) -> breakpoint
        GameState s = board();
        Card l = Dz("Faithless Looting").card;
        l.m_number = 22;
        s.players[0].hand.push_back(l);
        const std::vector<int> before = TurnSolver::HandCardNumbers(s);
        const TurnSolver::BfLandMask m = TurnSolver::BattlefieldLandMask(s);
        BounceZ(s, 12);
        CHECK(TurnSolver::SectionHandGainedACard(before, s));
        CHECK_FALSE(TurnSolver::BouncedLandsOnlyGain(before, m, s, true));
    }
}

TEST_CASE("Grozoth G16: the widened audit covers Blood Sun and Maze's End, never Talon Gates or the G8 readers")
{
    LoadGz();
    for (const char* n : { "Blood Sun", "Blooming Marsh", "Burgeoning", "City of Brass", "Copperline Gorge",
                           "Diabolic Revelation", "Dimir Machinations", "Emrakul, the Aeons Torn", "Graven Cairns",
                           "Grim Tutor", "Lotus Field", "Lotus Vale", "Scorched Ruins", "Time Warp",
                           "Ulamog, the Ceaseless Hunger", "Archdruid's Charm", "Baldur's Gate", "Basilisk Gate",
                           "Black Dragon Gate", "Gates Ablaze", "Gateway Plaza", "Gond Gate", "Guild Summit", "Heap Gate",
                           "Manabond", "Maze's End", "Planar Nexus", "The Black Gate", "Thran Portal" })
    {
        INFO(n);
        CHECK(Dz(n).land_return_inert_wide);
        CHECK_FALSE(Dz(n).land_return_inert);   // each carries a key only the G16 list audits
    }
    for (const char* n : { "Talon Gates of Madara", "Brainstorm", "Faithless Looting", "Neheb, the Worthy", "Lonely Sandbar",
                           "Dryad Arbor" })
    {
        INFO(n);
        CHECK_FALSE(Dz(n).land_return_inert_wide);
    }
    for (const char* n : { "Forest", "Simic Growth Chamber", "Grozoth", "Amulet of Vigor" })
    {
        INFO(n);
        CHECK(Dz(n).land_return_inert);
        CHECK(Dz(n).land_return_inert_wide);   // the wide byte implies the G8 one's cards
    }
}

// Completeness at an unlimited budget under both arms (d3, d8): the Karoo bounces the Forest that STARTED on the
// battlefield (no drop left) and its mana casts the Tusker -- the exemption may change how the line is reached, never
// whether it is found. Small card numbers so the exemption is live.
TEST_CASE("Grozoth G16: the Karoo-bounced Forest line is found under both arms of the bounced-land exemption, d3 and d8, b0")
{
    for (int arm = 0; arm <= 1; ++arm)
    {
        for (int depth : { 3, 8 })
        {
            heurarm::t_arm[heurarm::BP_BOUNCED_LAND] = static_cast<std::int8_t>(arm);
            GameState s = FreshZ();
            SmallZ(s, PutZ(s, "Amulet of Vigor"), 11);
            SmallZ(s, PutZ(s, "Forest"), 12);
            HandZ(s, "Simic Growth Chamber");
            s.players[0].hand.back().m_number = 13;
            HandZ(s, "Kalonian Tusker");
            s.players[0].hand.back().m_number = 14;
            s.players[1].life = 3;
            const GameState t = SearchedMainZ(s, depth, /*both_mains=*/true);
            INFO("arm " << arm << " depth " << depth << " " << DumpZ(t));
            CHECK(OnBfZ(t, "Kalonian Tusker"));
            heurarm::t_arm[heurarm::BP_BOUNCED_LAND] = -1;
        }
    }
}
