// W3-EOT (docs/design/duel-control-response-architecture.md sections 5 and 6; ai/duel/OwnInstantWindow.inc): our own
// instant-speed casts on the other side's turn -- the end-step own-state instant window (draw-go), the flash family
// with Teferi, Mage of Zhalfir's grant, and a resolution's look-take dig exposed as the driver's searched OwnerChoose.
// "Pass" is never listed by a menu: the driver always offers it. Filter: -tc='W3-EOT*'.
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/DuelHooks.h"     // W3-EOT review: t_offturn_own_cast
#include "core/GameLogger.h"    // W3-EOT review: TargetChooser / g_play_target_chooser
#include "core/FlashGrant.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"   // [P5] HasFlashbackGrant
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of ours in our own state, and its projection in the active state (controller 1 there).
void Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
    }
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const std::vector<int>* atk = nullptr)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.atk_idx = atk;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label == label) { return &o; } }
    return nullptr;
}

bool InZone(const std::vector<Card>& z, int number)
{ return std::any_of(z.begin(), z.end(), [&](const Card& c) { return c.m_number == number; }); }

// A chooser that records what it was asked and returns a fixed pick.
struct Pick
{
    int pick = 0;
    std::vector<std::string> asked;
    std::vector<int> ns;
    std::vector<std::string> described;
    duelresp::OwnerChooser fn;
    explicit Pick(int k) : pick(k)
    {
        fn = [this](const GameState&, const duelresp::OwnerChoice& c)
        {
            asked.push_back(c.what);
            ns.push_back(c.n);
            for (int i = 0; i < c.n; ++i) { described.push_back(c.describe ? c.describe(i) : std::string()); }
            return pick;
        };
    }
};
}  // namespace

TEST_CASE("W3-EOT Teferi's grant: a creature card without Flash is a flash option only while we control Teferi")
{
    Load();
    const CardDefinition* tef = CardDatabase::Instance().Lookup("Teferi, Mage of Zhalfir");
    REQUIRE(tef != nullptr);
    CHECK(tef->params.creature_cards_you_own_have_flash);
    CHECK(tef->card.HasKeyword(Keyword::Flash));
    const CardDefinition* siren = CardDatabase::Instance().Lookup("Siren Stormtamer");
    REQUIRE(siren != nullptr);
    REQUIRE_FALSE(siren->card.HasKeyword(Keyword::Flash));

    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Siren Stormtamer", 12));
    // No grant: the old (keyword-only) flash family -- no option, no window from this card.
    CHECK_FALSE(CreatureHasFlashNow(own, 0, *siren));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) == 0u);
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Siren Stormtamer (flash)") == nullptr);

    // Teferi on our battlefield: our creature cards have flash (the grant reads the CONTROLLER's permanents).
    Ours(own, X, "Teferi, Mage of Zhalfir", 40);
    CHECK(CreatureHasFlashNow(own, 0, *siren));
    CHECK_FALSE(CreatureHasFlashNow(own, 1, *siren));   // the other player's creature cards: no grant
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    CHECK((opresp::Windows(own) & WindowBit(Window::AfterAttackers)) != 0u);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Siren Stormtamer (flash)");
    REQUIRE(o != nullptr);
    CHECK(o->spell_def == siren);   // a spell: the active side's counters may answer it
    CHECK(o->spell_number == 12);
    // Resolved: it enters our state, and its projection enters the active state (resolve), tapping our Island there.
    GameState x2 = X;
    o->pay_active(x2);
    CHECK(x2.battlefield[static_cast<std::size_t>(Find(x2, kProjBase + 20))].tapped);
    o->resolve(x2);
    CHECK(Find(x2, kProjBase + 12) >= 0);
    GameState g = own;
    o->pay(g);
    REQUIRE(o->resolve_own);
    o->resolve_own(g);
    CHECK(Find(g, 12) >= 0);
    // Countered (R0): only `pay` runs -- the card is in our graveyard, nothing entered.
    GameState c = own;
    o->pay(c);
    CHECK(InZone(c.players[0].graveyard, 12));
    CHECK(Find(c, 12) < 0);
    // After attackers only when something attacked (the flash-blocker window).
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Siren Stormtamer (flash)") == nullptr);
}

TEST_CASE("W3-EOT Teferi in hand is itself a flash creature; the grant needs him on the battlefield")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int i = 0; i < 6; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(Real("Teferi, Mage of Zhalfir", 12));
    own.players[0].hand.push_back(Real("Siren Stormtamer", 13));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    CHECK(Labelled(menu, "Teferi, Mage of Zhalfir (flash)") != nullptr);
    CHECK(Labelled(menu, "Siren Stormtamer (flash)") == nullptr);
}

TEST_CASE("W3-EOT a flash creature's enter dig: the taken card is the chooser's (every distinct legal pick), the "
          "provider's front without a chooser")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Teferi, Mage of Zhalfir", 40);   // Staunch Crewmate has no Flash: the grant makes it castable
    own.players[0].hand.push_back(Real("Staunch Crewmate", 12));
    // Top four: a Pirate, a second copy of it (identical by name: one choice), an Island, an artifact.
    own.players[0].library.push_back(Real("Staunch Crewmate", 50));
    own.players[0].library.push_back(Real("Staunch Crewmate", 51));
    own.players[0].library.push_back(Real("Island", 52));
    own.players[0].library.push_back(Real("Aether Vial", 53));
    own.players[0].library.push_back(Real("Island", 54));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Staunch Crewmate (flash)");
    REQUIRE(o != nullptr);
    REQUIRE(o->resolve_own);

    // No chooser (the dry run, the scorer's leaf): the provider's front, the first legal look.
    GameState g = own;
    o->pay(g);
    o->resolve_own(g);
    CHECK(Find(g, 12) >= 0);
    CHECK(InZone(g.players[0].hand, 50));
    CHECK_FALSE(InZone(g.players[0].hand, 53));

    // With a chooser: ONE resolution choice, two candidates (the Crewmate copies folded), and the pick binds.
    Pick p(1);
    {
        const duelresp::OwnerChooserScope scope(&p.fn);
        GameState h = own;
        o->pay(h);
        o->resolve_own(h);
        CHECK(Find(h, 12) >= 0);
        CHECK(InZone(h.players[0].hand, 53));    // Aether Vial
        CHECK_FALSE(InZone(h.players[0].hand, 50));
        CHECK_FALSE(InZone(h.players[0].hand, 51));
    }
    REQUIRE(p.ns.size() == 1u);
    CHECK(p.ns[0] == 2);
    REQUIRE(p.described.size() == 2u);
    CHECK(p.described[0] == "take Staunch Crewmate");
    CHECK(p.described[1] == "take Aether Vial");

    // Candidate 0 with a chooser is exactly the no-chooser result (the default is the provider's front).
    Pick p0(0);
    const duelresp::OwnerChooserScope scope0(&p0.fn);
    GameState h0 = own;
    o->pay(h0);
    o->resolve_own(h0);
    CHECK(InZone(h0.players[0].hand, 50));
    CHECK(h0.players[0].library.size() == g.players[0].library.size());
}

TEST_CASE("W3-EOT a resolution with no dig is never swept: one plain resolution, no choice asked")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Teferi, Mage of Zhalfir", 40);
    own.players[0].hand.push_back(Real("Siren Stormtamer", 12));
    const Option* o = nullptr;
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    o = Labelled(menu, "Siren Stormtamer (flash)");
    REQUIRE(o != nullptr);
    Pick p(1);
    const duelresp::OwnerChooserScope scope(&p.fn);
    GameState g = own;
    o->pay(g);
    o->resolve_own(g);
    CHECK(p.ns.empty());
    CHECK(Find(g, 12) >= 0);
}

TEST_CASE("W3-EOT review: a cast trigger's optional bounce in our own state on the other side's turn declines, with or "
          "without a human target prompt (Hullbreaker Horror)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Hullbreaker Horror", 21);
    // The other side's creature as it stands in OUR state: a projection (controller 1). Bouncing it here would never
    // reach the active state.
    Permanent theirs;
    theirs.card = Real("Siren Stormtamer", kProjBase + 70);
    theirs.controller_index = 1;
    theirs.owner_index = 1;
    own.battlefield.push_back(theirs);
    own.players[0].hand.push_back(Real("Brainstorm", 12));
    for (int i = 0; i < 3; ++i) { own.players[0].library.push_back(Real("Island", 50 + i)); }
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Brainstorm");
    REQUIRE(o != nullptr);
    int asked = 0;
    TargetChooser choose = [&asked](const GameState& s, const CardDefinition&, int, int, int,
                                    const std::vector<ChosenTarget>&)
    {
        ++asked;
        for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
        {
            if (s.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
            { return std::vector<ChosenTarget>{ ChosenTarget{ 1, i, 0 } }; }
        }
        return std::vector<ChosenTarget>{};
    };
    TargetChooser* const saved = g_play_target_chooser;
    g_play_target_chooser = &choose;
    GameState g = own;
    o->pay(g);
    g_play_target_chooser = saved;
    CHECK(asked == 0);                        // no prompt: the decline binds on every thread
    CHECK(Find(g, kProjBase + 70) >= 0);      // the projection stays
    CHECK(Find(g, 21) >= 0);                  // and nothing of ours was returned
    CHECK(InZone(g.players[0].graveyard, 12));
    // Outside the responder's closure the flag is down (scoped).
    CHECK_FALSE(duelhook::t_offturn_own_cast);
}

TEST_CASE("W3-EOT review: Brinelin is not a flash option under Teferi's grant (its enter record is never drained by a "
          "put in our state)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int i = 0; i < 8; ++i) { Ours(own, X, "Island", 20 + i); }
    Ours(own, X, "Teferi, Mage of Zhalfir", 40);
    own.players[0].hand.push_back(Real("Brinelin, the Moon Kraken", 12));
    own.players[0].hand.push_back(Real("Siren Stormtamer", 13));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    CHECK(Labelled(menu, "Brinelin, the Moon Kraken (flash)") == nullptr);
    CHECK(Labelled(menu, "Siren Stormtamer (flash)") != nullptr);
}

TEST_CASE("W3-EOT TricksOf: a list holding Teferi counts every creature card as a potential flash blocker")
{
    Load();
    std::vector<Card> list{ Real("Siren Stormtamer", 1), Real("Island", 2) };
    CHECK(duel::TricksOf(list).empty());
    list.push_back(Real("Teferi, Mage of Zhalfir", 3));
    const duel::TrickList t = duel::TricksOf(list);
    CHECK(t.size() == 2u);   // Siren Stormtamer (granted) and Teferi (printed Flash); the Island is not a trick
}

// ---- light-up [W1-3]: these cases need wip/ctl-w1-3's cards (Peer Through Depths, Flow of Knowledge, Ire of Kaminari,
// Reach Through Mists) and land with that commit. -----------------------------------------------------------------------

TEST_CASE("W3-EOT [W1-3] Peer Through Depths at the end step: a spell, and the instant or sorcery taken is the chooser's")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    own.players[0].hand.push_back(Real("Peer Through Depths", 12));
    own.players[0].library.push_back(Real("Lightning Bolt", 50));
    own.players[0].library.push_back(Real("Island", 51));
    own.players[0].library.push_back(Real("Brainstorm", 52));
    own.players[0].library.push_back(Real("Island", 53));
    own.players[0].library.push_back(Real("Island", 54));
    own.players[0].library.push_back(Real("Island", 55));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    CHECK(Labelled(MenuAt(X, own, Window::AfterAttackers), "Peer Through Depths") == nullptr);   // end step only
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Peer Through Depths");
    REQUIRE(o != nullptr);
    CHECK(o->spell_def != nullptr);   // the active side may counter it
    REQUIRE(o->resolve_own);
    // Countered (R0): the card is in our graveyard and nothing was looked at.
    GameState c = own;
    o->pay(c);
    CHECK(InZone(c.players[0].graveyard, 12));
    CHECK(c.players[0].library.size() == 6u);
    // Resolved without a chooser: the provider's front (the first legal look).
    GameState g = own;
    o->pay(g);
    o->resolve_own(g);
    CHECK(InZone(g.players[0].hand, 50));
    CHECK(InZone(g.players[0].graveyard, 12));
    // With a chooser: two candidates (Bolt, Brainstorm); the pick binds.
    Pick p(1);
    const duelresp::OwnerChooserScope scope(&p.fn);
    GameState h = own;
    o->pay(h);
    o->resolve_own(h);
    REQUIRE(p.ns.size() == 1u);
    CHECK(p.ns[0] == 2);
    CHECK(InZone(h.players[0].hand, 52));
    CHECK_FALSE(InZone(h.players[0].hand, 50));
}

TEST_CASE("W3-EOT [W1-3] Flow of Knowledge at the end step: draws one per Island WE control, the discard pair is the "
          "chooser's")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int i = 0; i < 5; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(Real("Flow of Knowledge", 12));
    own.players[0].hand.push_back(Real("Mountain", 13));
    for (int i = 0; i < 8; ++i) { own.players[0].library.push_back(Real(i % 2 == 0 ? "Island" : "Lightning Bolt", 50 + i)); }
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Flow of Knowledge");
    REQUIRE(o != nullptr);
    REQUIRE(o->resolve_own);
    GameState g = own;
    o->pay(g);
    o->resolve_own(g);
    CHECK(g.players[0].library.size() == 3u);   // five Islands -> five draws
    CHECK(g.players[0].hand.size() == 4u);      // Mountain + 5 - 2 discarded
    CHECK(g.players[0].graveyard.size() == 3u); // Flow + the two discards
    Pick p(1);
    const duelresp::OwnerChooserScope scope(&p.fn);
    GameState h = own;
    o->pay(h);
    o->resolve_own(h);
    REQUIRE(p.ns.size() == 1u);
    CHECK(p.ns[0] >= 2);
    CHECK(h.players[0].hand.size() == 4u);
}

TEST_CASE("W3-EOT [W1-3] Ire of Kaminari at the end step: the live Arcane count of OUR graveyard; none -> not offered")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    for (int i = 0; i < 3; ++i) { Ours(own, X, "Island", 21 + i); }
    own.players[0].hand.push_back(Real("Ire of Kaminari", 12));
    CHECK(Labelled(MenuAt(X, own, Window::EndStep), "Ire of Kaminari -> face") == nullptr);   // 0 damage: dominated
    own.players[0].graveyard.push_back(Real("Reach Through Mists", 30));
    own.players[0].graveyard.push_back(Real("Reach Through Mists", 31));
    own.players[0].graveyard.push_back(Real("Island", 32));   // not Arcane
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Ire of Kaminari -> face");
    REQUIRE(o != nullptr);
    GameState x2 = X;
    o->pay_active(x2);
    o->resolve(x2);
    CHECK(x2.players[0].life == X.players[0].life - 2);
}

// ---- light-up [W1-1]: needs wip/ctl-w1's typecycling (cycling_search_subtype, TypecyclingResolve) and Lorien Revealed.

TEST_CASE("W3-EOT [W1-1] islandcycling at the end step searches (never draws); the Island-typed find is the chooser's")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Lórien Revealed", 12));
    own.players[0].library.push_back(Real("Lightning Bolt", 50));
    own.players[0].library.push_back(Real("Island", 51));
    own.players[0].library.push_back(Real("Zagoth Triome", 52));   // Swamp Forest Island: Island-typed
    own.players[0].library.push_back(Real("Mountain", 53));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "cycle Lórien Revealed");
    REQUIRE(o != nullptr);
    GameState g = own;
    o->pay(g);
    if (o->resolve_own) { o->resolve_own(g); }
    CHECK(InZone(g.players[0].graveyard, 12));
    REQUIRE(g.players[0].hand.size() == 1u);           // the find, not the top card
    CHECK_FALSE(InZone(g.players[0].hand, 50));       // the Bolt on top was NOT drawn
    CHECK(g.players[0].library.size() == 3u);
    Pick p(1);
    const duelresp::OwnerChooserScope scope(&p.fn);
    GameState h = own;
    o->pay(h);
    if (o->resolve_own) { o->resolve_own(h); }
    REQUIRE(p.ns.size() == 1u);
    CHECK(p.ns[0] == 2);                                // Island, Zagoth Triome
    REQUIRE(h.players[0].hand.size() == 1u);
    CHECK(h.players[0].hand[0].m_name.str() != g.players[0].hand[0].m_name.str());
}

// ---- light-up [P8]: needs wip/ctl-p8's Fact or Fiction (opp_separates_piles, core/OpponentChoice.h). -------------------

TEST_CASE("W3-EOT [P8] Fact or Fiction at the end step: the separation is the opponent model's, the pile is the "
          "chooser's (both piles, complementary)")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n < 24; ++n) { Ours(own, X, "Island", n); }
    own.players[0].hand.push_back(Real("Fact or Fiction", 12));
    const int lib[5] = { 50, 51, 52, 53, 54 };
    own.players[0].library.push_back(Real("Lightning Bolt", 50));
    own.players[0].library.push_back(Real("Island", 51));
    own.players[0].library.push_back(Real("Brainstorm", 52));
    own.players[0].library.push_back(Real("Island", 53));
    own.players[0].library.push_back(Real("Counterspell", 54));
    CHECK((opresp::Windows(own) & WindowBit(Window::EndStep)) != 0u);
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* o = Labelled(menu, "Fact or Fiction");
    REQUIRE(o != nullptr);
    CHECK(o->spell_def != nullptr);   // counterable
    REQUIRE(o->resolve_own);
    // Countered (R0): nothing revealed.
    GameState c = own;
    o->pay(c);
    CHECK(c.players[0].library.size() == 5u);
    // Each pick: every revealed card ends in our hand or graveyard; the two picks are complementary.
    std::vector<int> hand_of[2];
    for (int k = 0; k < 2; ++k)
    {
        Pick p(k);
        const duelresp::OwnerChooserScope scope(&p.fn);
        GameState h = own;
        o->pay(h);
        o->resolve_own(h);
        REQUIRE(p.ns.size() == 1u);
        CHECK(p.ns[0] == 2);
        CHECK(h.players[0].library.empty());
        for (int n : lib)
        {
            const bool in_hand = InZone(h.players[0].hand, n);
            CHECK(in_hand != InZone(h.players[0].graveyard, n));
            if (in_hand) { hand_of[k].push_back(n); }
        }
    }
    CHECK(hand_of[0].size() + hand_of[1].size() == 5u);
    for (int n : hand_of[0]) { CHECK(std::find(hand_of[1].begin(), hand_of[1].end(), n) == hand_of[1].end()); }
    // No chooser: the provider's default, pile 0.
    GameState g = own;
    o->pay(g);
    o->resolve_own(g);
    for (int n : hand_of[0]) { CHECK(InZone(g.players[0].hand, n)); }
}

// ---- light-up [P5]: needs wip/ctl-p5's Snapcaster Mage and Torrential Gearhulk. --------------------------------------

TEST_CASE("W3-EOT [P5] Snapcaster Mage is a flash body at the end step (its grant targets our graveyard); Torrential "
          "Gearhulk is not offered until its recast has an option")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    for (int n = 20; n < 26; ++n) { Ours(own, X, "Island", n); }
    own.players[0].hand.push_back(Real("Snapcaster Mage", 12));
    own.players[0].hand.push_back(Real("Torrential Gearhulk", 13));
    own.players[0].graveyard.push_back(Real("Brainstorm", 40));
    const std::vector<Option> menu = MenuAt(X, own, Window::EndStep);
    const Option* snap = Labelled(menu, "Snapcaster Mage (flash)");
    REQUIRE(snap != nullptr);
    REQUIRE(snap->resolve_own);
    CHECK(Labelled(menu, "Torrential Gearhulk (flash)") == nullptr);
    GameState g = own;
    snap->pay(g);
    snap->resolve_own(g);
    CHECK(Find(g, 12) >= 0);
    CHECK(HasFlashbackGrant(g, 0, 40));   // the grant lands in OUR state; it ends at our cleanup / untap
}
