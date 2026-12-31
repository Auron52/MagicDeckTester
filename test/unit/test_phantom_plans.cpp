// PHANTOM menu plans (2026-12-28 mana-oracle census): plans the menu offered that no order or payment realises.
// The three sound folds / bounds that remove them at the site that admits them:
//   * SubsetRitualPhantom (MTG_RITUAL_PHANTOM_FOLD): a ritual no order can fund, or whose fixed float colour cannot
//     pay the subset's other pips;
//   * SubsetDamageGatePhantom (MTG_DAMAGE_GATE_PHANTOM_FOLD): a Needle Drop with no damaged target and nothing to
//     deal damage first;
//   * the companion "fee + cast" compound's coloured-pip lower bound (MTG_COMPANION_PIP_BOUND).
// Each case checks the phantom is offered with the lever off, folded with it on, and that a payable twin stays.
#include <doctest/doctest.h>
#include "ai/HeuristicArm.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace {
const CardDefinition& PPDef(const std::string& name)
{
    static const bool loaded = [] { CardDatabase::Instance().LoadFromJson(
        ResolveHeuristicDefaultsPath("src/cards/data/cards.json")); return true; }();
    REQUIRE(loaded);
    const auto* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}
Card PPCard(const std::string& name, int id) { Card c = PPDef(name).card; c.m_number = id; return c; }
void PPPut(GameState& s, const std::string& name, int id)
{
    Permanent p; p.card = PPCard(name, id); p.controller_index = 0; p.owner_index = 0;
    p.entered_this_turn = false; s.battlefield.push_back(p);
}
struct PPSearched
{
    bool saved;
    PPSearched() : saved(g_searched_play) { TurnSolver::SetSearchedPlay(true); }
    ~PPSearched() { TurnSolver::SetSearchedPlay(saved); }
};
struct PPArm
{
    heurarm::Slot slot; std::int8_t saved;
    PPArm(heurarm::Slot s, int v) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = static_cast<std::int8_t>(v); }
    ~PPArm() { heurarm::t_arm[slot] = saved; }
};
GameState PPBoard(std::initializer_list<const char*> lands, std::initializer_list<const char*> hand,
                  std::initializer_list<const char*> library)
{
    GameState s; s.active_player_index = 0; s.turn_number = 3; s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;   // the drop is spent: the menu is the casts on this board
    int id = 10;
    for (const char* l : lands) { PPPut(s, l, id++); }
    for (const char* h : hand) { s.players[0].hand.push_back(PPCard(h, id++)); }
    for (const char* c : library) { s.players[0].library.push_back(PPCard(c, id++)); }
    return s;
}
// Plans casting every name in `all` (each at least once).
int PPCasting(const GameState& s, std::initializer_list<const char*> all)
{
    int n = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool every = true;
        for (const char* want : all)
        {
            every = every && std::any_of(p.actions.begin(), p.actions.end(), [&](const Action& a)
                { return a.kind == Action::Kind::CastFromHand && a.card_name.str() == want; });
        }
        if (every) { ++n; }
    }
    return n;
}
}   // namespace

TEST_CASE("phantom plans: the mana-inert whitelist reads cantrips as inert and mana makers as not")
{
    CHECK(PPDef("Brainstorm").ritual_fold_inert);
    CHECK(PPDef("Ponder").ritual_fold_inert);
    CHECK(PPDef("Curator of Mysteries").ritual_fold_inert);
    CHECK_FALSE(PPDef("Seething Song").ritual_fold_inert);        // a ritual
    CHECK_FALSE(PPDef("Sol Ring").ritual_fold_inert);             // a rock
    CHECK_FALSE(PPDef("Exploration").ritual_fold_inert);          // an extra land drop
    CHECK_FALSE(PPDef("Thrumming Stone").ritual_fold_inert);      // ripple casts from the library
    CHECK_FALSE(PPDef("Unpredictable Cyclone").ritual_fold_inert);// a free cast from the library
    CHECK_FALSE(PPDef("Gamble").ritual_fold_inert);               // may discard a graveyard shuffler, then draw a funder
    CHECK_FALSE(PPDef("Island").ritual_fold_inert);               // a land
}

TEST_CASE("phantom plans: Seething Song on one land is folded; on three it stays")
{
    PPSearched sp;
    // Cyclone seed 7310002 gi1 T1's shape: one land, Song + Brainstorm. The library's own Song costs 3 and cannot be
    // reached either, and the drop is spent, so no drawn card can fund the Song.
    const GameState one = PPBoard({ "Steam Vents" }, { "Seething Song", "Brainstorm" },
                                  { "Island", "Seething Song", "Island", "Island" });
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        CHECK(PPCasting(one, { "Seething Song" }) > 0);
    }
    CHECK(PPCasting(one, { "Seething Song" }) == 0);
    // Three lands pay the Song: it stays, alone and with Brainstorm paid from its own Island.
    const GameState three = PPBoard({ "Mountain", "Mountain", "Island", "Steam Vents" }, { "Seething Song", "Brainstorm" },
                                    { "Island", "Island", "Island" });
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(three, { "Seething Song", "Brainstorm" });
    }
    CHECK(off_n > 0);
    CHECK(PPCasting(three, { "Seething Song", "Brainstorm" }) == off_n);
}

TEST_CASE("phantom plans: a red float cannot pay Curator's blue pips; with blue left over the pair stays")
{
    PPSearched sp;
    // Cyclone seed 7310001 gi0 T3: three sources; the Song takes all three and floats red only.
    const GameState three = PPBoard({ "Island", "Island", "Steam Vents" }, { "Seething Song", "Curator of Mysteries" },
                                    { "Island", "Island" });
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        CHECK(PPCasting(three, { "Seething Song", "Curator of Mysteries" }) > 0);
    }
    CHECK(PPCasting(three, { "Seething Song", "Curator of Mysteries" }) == 0);
    // Five sources: the Song from Mountain, Mountain, Vents; Curator's {U}{U} from the Islands, its {2} from the red.
    const GameState five = PPBoard({ "Island", "Island", "Steam Vents", "Mountain", "Mountain" },
                                   { "Seething Song", "Curator of Mysteries" }, { "Island", "Island" });
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(five, { "Seething Song", "Curator of Mysteries" });
    }
    CHECK(off_n > 0);
    CHECK(PPCasting(five, { "Seething Song", "Curator of Mysteries" }) == off_n);
}

TEST_CASE("phantom plans: with the land drop open a drawn land could fund the Song, so the fold declines")
{
    PPSearched sp;
    // Two lands, Song + Brainstorm in hand, lands in the library. With the drop spent no drawn card can make mana, so
    // the Song ({2}{R}) is folded. With the drop OPEN, Brainstorm could draw a land the continuation plays: the fold
    // must decline and keep exactly the unfolded menu.
    GameState two = PPBoard({ "Steam Vents", "Mountain" }, { "Seething Song", "Brainstorm" }, { "Mountain", "Island" });
    CHECK(PPCasting(two, { "Seething Song", "Brainstorm" }) == 0);
    two.players[0].lands_played_this_turn = 0;   // the drop is open and the library holds lands
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(two, { "Seething Song", "Brainstorm" });
    }
    CHECK(PPCasting(two, { "Seething Song", "Brainstorm" }) == off_n);
}

TEST_CASE("phantom plans: an untapped filter land declines the ritual amount bound")
{
    PPSearched sp;
    // Cascade Bluffs can consume a ritual's floating red and return two mana, one more than its flat pool unit.
    const GameState s = PPBoard({ "Steam Vents", "Cascade Bluffs" },
                                { "Seething Song", "Brainstorm" }, { "Island" });
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(s, { "Seething Song", "Brainstorm" });
    }
    CHECK(off_n > 0);
    CHECK(PPCasting(s, { "Seething Song", "Brainstorm" }) == off_n);
}

TEST_CASE("phantom plans: a land untapper makes the snapshot pool unsafe as a ritual bound")
{
    PPSearched sp;
    // Voyaging Satyr can untap a tapped Lotus Field, yielding three red mana for Song, while Steam Vents pays
    // Brainstorm's blue pip. AvailableManaPool sees only Vents + Satyr (two units), since Field and Forest start
    // tapped. The ritual subset must stay in the menu for the literal untap route to realise it.
    GameState s = PPBoard({ "Steam Vents", "Forest", "Lotus Field" },
                          { "Seething Song", "Brainstorm" }, { "Island" });
    PPPut(s, "Voyaging Satyr", 30);
    for (Permanent& p : s.battlefield)
    { if (p.card.m_name.str() == "Forest" || p.card.m_name.str() == "Lotus Field") { p.tapped = true; } }
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(s, { "Seething Song", "Brainstorm" });
    }
    CHECK(off_n > 0);
    CHECK(PPCasting(s, { "Seething Song", "Brainstorm" }) == off_n);
}

TEST_CASE("phantom plans: a domain mana dork can grow after an inert cast")
{
    PPSearched sp;
    // Bloom Tender initially makes {R}{G} from Matron and itself. Casting the blue Sliver from Island
    // adds {U} to its next tap, which can then fund Seething Song's {2}{R}. A bound taken from the
    // starting board would count only three mana and incorrectly fold the pair as needing four.
    GameState s = PPBoard({ "Island" }, { "Galerider Sliver", "Seething Song" }, { "Island" });
    PPPut(s, "Goblin Matron", 30);
    PPPut(s, "Bloom Tender", 31);
    int off_n = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        off_n = PPCasting(s, { "Galerider Sliver", "Seething Song" });
    }
    CHECK(off_n > 0);
    CHECK(PPCasting(s, { "Galerider Sliver", "Seething Song" }) == off_n);
}

TEST_CASE("phantom plans: a graveyard shuffler or sacrifice ritual declines the start-library bound")
{
    PPSearched sp;
    // A shuffler already on the battlefield can die during the line and put an earlier funder back into the library.
    GameState board = PPBoard({ "Steam Vents" }, { "Seething Song", "Brainstorm" }, { "Island" });
    PPPut(board, "Emrakul, the Aeons Torn", 30);
    int board_off = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        board_off = PPCasting(board, { "Seething Song", "Brainstorm" });
    }
    CHECK(board_off > 0);
    CHECK(PPCasting(board, { "Seething Song", "Brainstorm" }) == board_off);

    // A creature sacrificed to Culling the Weak may be a shuffler cast earlier in the same plan.
    GameState sacrifice = PPBoard({ "Swamp", "Island", "Island" },
                                  { "Culling the Weak", "Curator of Mysteries" },
                                  { "Emrakul, the Aeons Torn", "Island" });
    PPPut(sacrifice, "Shield Sphere", 31);
    int sac_off = 0;
    {
        PPArm off(heurarm::RITUAL_PHANTOM_FOLD, 0);
        sac_off = PPCasting(sacrifice, { "Culling the Weak", "Curator of Mysteries" });
    }
    CHECK(sac_off > 0);
    CHECK(PPCasting(sacrifice, { "Culling the Weak", "Curator of Mysteries" }) == sac_off);
}

TEST_CASE("phantom plans: Needle Drop with no damaged target is folded; after damage it stays")
{
    PPSearched sp;
    GameState s = PPBoard({ "Mountain" }, { "Needle Drop" }, { "Mountain", "Mountain" });
    {
        PPArm off(heurarm::DAMAGE_GATE_PHANTOM_FOLD, 0);
        CHECK(PPCasting(s, { "Needle Drop" }) > 0);
    }
    CHECK(PPCasting(s, { "Needle Drop" }) == 0);
    s.player_dealt_damage_this_turn[1] = GameState::kDealtDamage;   // the opponent was dealt damage: a legal target exists
    CHECK(PPCasting(s, { "Needle Drop" }) > 0);
    // With a burn spell beside it the pair stays (the Bolt deals damage first).
    GameState b = PPBoard({ "Mountain", "Mountain" }, { "Needle Drop", "Lightning Bolt" }, { "Mountain" });
    CHECK(PPCasting(b, { "Needle Drop", "Lightning Bolt" }) > 0);
}

TEST_CASE("phantom plans: Kaheera's fee + cast carries the printed coloured pips")
{
    PPSearched sp;
    auto compound = [](int forests)
    {
        GameState s; s.active_player_index = 0; s.turn_number = 4; s.players[1].life = 20;
        s.players[0].lands_played_this_turn = 1;
        for (int i = 0; i < forests; ++i) { PPPut(s, "Forest", 10 + i); }
        s.players[0].sideboard.push_back(PPCard("Kaheera, the Orphanguard", 300000));
        for (int i = 0; i < 4; ++i) { s.players[0].library.push_back(PPCard("Forest", 40 + i)); }
        int fee_cast = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            for (const Action& a : p.actions)
            { if (a.kind == Action::Kind::CompanionToHand && a.chosen_x == 1) { ++fee_cast; } }
        }
        return fee_cast;
    };
    {
        PPArm off(heurarm::COMPANION_PIP_BOUND, 0);
        CHECK(compound(4) > 0);   // the fee-only bound offers fee + cast on four mana
    }
    CHECK(compound(4) == 0);      // {3} + {G/W}{G/W} is five mana at the least
    CHECK(compound(6) > 0);       // six Forests pay the fee and the whole cast
}
