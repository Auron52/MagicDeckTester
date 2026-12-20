// Unit tests for the AccomplishedAlchemist chunk-A cards (2026-10-18). Every new param is checked in
// the shared helper that BOTH worlds call, and -- where the param reaches the search -- through the
// rollout's own enumeration + ApplyPlan, so the executor and the rollout cannot disagree silently.
//
//  * Nourish            cast_lifegain 6 -- one event, bumps life_gained_this_turn.
//  * Weather the Storm  storm: max(1, spells_cast_this_turn) instances, ONE GainLife EVENT EACH; the
//                       rollout's apply counts its own cast; a non-storm spell ignores the count.
//  * Scholar of Athreos drain_each_opponent: x OpponentHeads on the loss AND the gain (one event);
//                       the rollout's drain action credits the per-head loss.
//  * Brindle Boar       sac_outlet_lifegain: ONE gain event in ApplySacCreatureOutlet; the self-only
//                       outlet is offered only while the gain is READ, and bakes ITSELF as the victim.
//  * Elvish Harbinger   tutor_to_top an Elf + five-colour mana_dork.
//  * Eternal Witness    etb_return_gy_to_hand (searched graveyard pick).
//  * Ezuri              team pump +3/+3 to Elves only, at combat (ApplyFirebreathing).
//  * deck_reads_lifegain_in_play also scans a WISH-REACHABLE sideboard.
//  * Stroke of Genius   (chunk B) draw_target_player: ForcedDraw deck-out boundaries, the searched
//                       (target, X) variants, executor == rollout, and the opponent-library trait.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/EffectHandler.h"
#include "core/EnvFlags.h"
#include "core/GameState.h"
#include "core/OpponentDeck.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsAa()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefAa(const std::string& name)
{
    EnsureCardsAa();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_aa_num = 7000;

int PutAa(GameState& s, const std::string& name, bool sick = false)
{
    Permanent p;
    p.card              = DefAa(name).card;
    p.card.m_number     = g_aa_num++;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

void HandAa(GameState& s, const std::string& name)
{
    Card c = DefAa(name).card; c.m_number = g_aa_num++; s.players[0].hand.push_back(c);
}

void LibAa(GameState& s, const std::string& name)
{
    Card c = DefAa(name).card; c.m_number = g_aa_num++; s.players[0].library.push_back(c);
}

const Permanent* ByNumAa(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int PlusCountersAa(const Permanent& p)
{
    int n = 0;
    for (const Counter& c : p.counters)
    { if (c.type == Counter::Type::PlusOnePlusOne) { n += c.count; } }
    return n;
}

GameState FreshAa()
{
    EnsureCardsAa();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    s.players[0].lands_played_this_turn = 1;   // no land drop: keeps the plan space small
    for (int k = 0; k < 10; ++k) { LibAa(s, "Forest"); }
    return s;
}

struct ScopedHeadsAa
{
    int saved;
    explicit ScopedHeadsAa(int n) : saved(gamesetup::t_setup.opponent_heads)
    { gamesetup::t_setup.opponent_heads = n; }
    ~ScopedHeadsAa() { gamesetup::t_setup.opponent_heads = saved; }
};

bool CastsOnlyAa(const TurnSolver::Plan& p, const std::string& name)
{
    int casts = 0; bool hit = false;
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand) { continue; }
        if (a.kind != Action::Kind::CastFromHand) { return false; }
        ++casts;
        if (a.card_name.str() == name) { hit = true; }
    }
    return casts == 1 && hit;
}

}   // namespace

TEST_CASE("Nourish: one 6-life event through the shared resolver")
{
    GameState s = FreshAa();
    const int pm = PutAa(s, "Ajani's Pridemate");          // +1/+1 counter per life-gain EVENT
    ApplyCastLifegain(s, 0, DefAa("Nourish"));
    CHECK(s.players[0].life == 26);
    CHECK(s.players[0].life_gained_this_turn == 6);
    CHECK(PlusCountersAa(*ByNumAa(s, pm)) == 1);
}

TEST_CASE("Weather the Storm: storm = one instance per spell cast this turn, each its own event")
{
    GameState s = FreshAa();
    const int pm = PutAa(s, "Ajani's Pridemate");
    const CardDefinition& wts = DefAa("Weather the Storm");
    CHECK(wts.params.storm);
    CHECK(wts.params.cast_lifegain == 3);
    // Cast as the turn's THIRD spell: the counter (++'d at its own cast) reads 3 -> original + 2 copies.
    s.spells_cast_this_turn = 3;
    ApplyCastLifegain(s, 0, wts);
    CHECK(s.players[0].life_gained_this_turn == 9);
    CHECK(s.players[0].life == 29);
    CHECK(PlusCountersAa(*ByNumAa(s, pm)) == 3);           // three separate events, not one of 9
    // The first spell of the turn: no copies.
    GameState t = FreshAa();
    t.spells_cast_this_turn = 1;
    ApplyCastLifegain(t, 0, wts);
    CHECK(t.players[0].life_gained_this_turn == 3);
    // A NON-storm cast_lifegain spell ignores the count entirely.
    GameState u = FreshAa();
    u.spells_cast_this_turn = 4;
    ApplyCastLifegain(u, 0, DefAa("Nourish"));
    CHECK(u.players[0].life_gained_this_turn == 6);
}

TEST_CASE("Weather the Storm: the rollout's apply counts its own cast (lockstep with the executor)")
{
    GameState s = FreshAa();
    PutAa(s, "Forest");
    PutAa(s, "Forest");
    HandAa(s, "Weather the Storm");
    s.spells_cast_this_turn = 2;                           // two spells already cast this turn
    bool seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!CastsOnlyAa(p, "Weather the Storm")) { continue; }
        seen = true;
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        CHECK(t.spells_cast_this_turn == 3);
        CHECK(t.players[0].life_gained_this_turn == 9);   // 3 instances x 3
    }
    CHECK(seen);
}

TEST_CASE("Scholar of Athreos: 'each opponent' scales loss AND gain by heads; one gain event")
{
    const CardDefinition& sch = DefAa("Scholar of Athreos");
    CHECK(sch.params.drain_each_opponent);
    CHECK_FALSE(DefAa("Essence Depleter").params.drain_each_opponent);
    {
        GameState s = FreshAa();
        const int sc = PutAa(s, "Scholar of Athreos");
        const int pm = PutAa(s, "Ajani's Pridemate");
        ApplyPermAbility(s, 0, sc, PermAbilityMode::Drain);
        CHECK(s.players[1].life == 19);
        CHECK(s.players[0].life == 21);
        CHECK(s.players[0].life_gained_this_turn == 1);
        CHECK(PlusCountersAa(*ByNumAa(s, pm)) == 1);
        CHECK(DrainLossPerActivation(sch.params) == 1);
    }
    {
        ScopedHeadsAa heads(2);
        GameState s = FreshAa();
        s.players[1].life = 30;                            // the shared 2HG pool
        const int sc = PutAa(s, "Scholar of Athreos");
        const int pm = PutAa(s, "Ajani's Pridemate");
        ApplyPermAbility(s, 0, sc, PermAbilityMode::Drain);
        CHECK(s.players[1].life == 28);                    // each of two heads loses 1
        CHECK(s.players[0].life_gained_this_turn == 2);    // "equal to the life lost this way"
        CHECK(PlusCountersAa(*ByNumAa(s, pm)) == 1);       // ...as ONE event
        CHECK(DrainLossPerActivation(sch.params) == 2);
        CHECK(DrainGainPerActivation(sch.params) == 2);
        // Essence Depleter's "TARGET opponent" stays x1 under two heads.
        CHECK(DrainLossPerActivation(DefAa("Essence Depleter").params) == 1);
    }
}

TEST_CASE("Scholar of Athreos: the rollout's drain action credits the per-head loss")
{
    ScopedHeadsAa heads(2);
    GameState s = FreshAa();
    s.players[1].life = 30;
    PutAa(s, "Scholar of Athreos");
    PutAa(s, "Elvish Harbinger");                          // any colour: the {B}
    PutAa(s, "Forest");
    PutAa(s, "Forest");
    bool seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::Drain)
            { continue; }
            seen = true;
            CHECK(a.direct_damage == 2 * a.chosen_x);
            GameState t = s;
            TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
            CHECK(t.players[1].life <= 28);
            CHECK(t.players[0].life_gained_this_turn == 30 - t.players[1].life);
        }
    }
    CHECK(seen);
}

TEST_CASE("Brindle Boar: sacrifice itself for ONE 4-life event")
{
    GameState s = FreshAa();
    const int bb = PutAa(s, "Brindle Boar");
    const int pm = PutAa(s, "Ajani's Pridemate");
    ApplySacCreatureOutlet(s, 0, bb, bb);
    CHECK(ByNumAa(s, bb) == nullptr);
    CHECK(s.players[0].life == 24);
    CHECK(s.players[0].life_gained_this_turn == 4);
    CHECK(PlusCountersAa(*ByNumAa(s, pm)) == 1);
    CHECK(s.players[0].graveyard.size() == 1);
}

TEST_CASE("Brindle Boar: offered only while the gain is read; bakes ITSELF as the victim")
{
    // Nothing reads life: the sacrifice only costs a 2/2 -> dominated, not offered.
    {
        GameState s = FreshAa();
        // An unstamped GameState keeps deck_reads_life_total at its safe default TRUE (Martyr of Sands,
        // 2026-10-27: a life-TOTAL reader keeps the outlet), so "nothing reads life" must say so.
        s.deck_reads_life_total = false;
        PutAa(s, "Brindle Boar");
        PutAa(s, "Arbor Elf");
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
        {
            for (const Action& a : p.actions) { CHECK(a.kind != Action::Kind::SacCreatureOutlet); }
        }
    }
    // An Alchemist deck reads life_gained_this_turn: offered, with the Boar as its own victim even
    // though a cheaper body (Arbor Elf) is on the board, and the rollout's apply gains the 4.
    GameState s = FreshAa();
    s.deck_reads_lifegain_in_play = true;
    const int bb = PutAa(s, "Brindle Boar");
    PutAa(s, "Arbor Elf");
    PutAa(s, "Accomplished Alchemist");
    bool seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::SacCreatureOutlet) { continue; }
            seen = true;
            CHECK(a.sac_source_id == bb);
            CHECK(a.sac_victim_id == bb);
            GameState t = s;
            TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
            CHECK(ByNumAa(t, bb) == nullptr);
            CHECK(t.players[0].life_gained_this_turn == 4);
        }
    }
    CHECK(seen);
}

TEST_CASE("deck_reads_lifegain_in_play: a wish-reachable sideboard Alchemist counts")
{
    EnsureCardsAa();
    Decklist wish;
    wish.mainboard.push_back(DefAa("Living Wish").card);
    wish.mainboard.push_back(DefAa("Forest").card);
    wish.sideboard.push_back(DefAa("Accomplished Alchemist").card);
    GameState a;
    GoldFishRunner::StampDeckTraits(a, wish);
    CHECK(a.deck_reads_lifegain_in_play);
    // No wish in the main: the sideboard is unreachable and the stamp stays off.
    Decklist nowish;
    nowish.mainboard.push_back(DefAa("Forest").card);
    nowish.sideboard.push_back(DefAa("Accomplished Alchemist").card);
    GameState b;
    GoldFishRunner::StampDeckTraits(b, nowish);
    CHECK_FALSE(b.deck_reads_lifegain_in_play);
}

TEST_CASE("Elvish Harbinger: five-colour dork; the ETB stacks a searched Elf on top")
{
    const CardDefinition& eh = DefAa("Elvish Harbinger");
    CHECK(eh.tmpl == CardTemplate::ManaDork);
    CHECK(eh.params.produces.size() == 5);
    GameState s = FreshAa();
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Elvish Harbinger");
    LibAa(s, "Accomplished Alchemist");
    LibAa(s, "Ezuri, Renegade Leader");
    // The tutor axis is SEARCHED (resolve mode: one plan per fetch choice); every Elf is reachable.
    // (Library order: ten Forests first, then the two Elves -- so a fetched Elf on top is the tutor.)
    std::set<std::string> tops;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!CastsOnlyAa(p, "Elvish Harbinger")) { continue; }
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        REQUIRE_FALSE(t.players[0].library.empty());
        tops.insert(t.players[0].library.front().m_name.str());
    }
    CHECK(tops.count("Accomplished Alchemist") == 1);
    CHECK(tops.count("Ezuri, Renegade Leader") == 1);
    // "You MAY search" (tutor_optional): the DECLINE is its own searched variant, leaving the
    // library's own top card (a Forest) where it was.
    CHECK(tops.count("Forest") == 1);
}

TEST_CASE("Eternal Witness: the ETB returns a searched graveyard card to hand")
{
    GameState s = FreshAa();
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Eternal Witness");
    Card gone = DefAa("Nourish").card; gone.m_number = g_aa_num++;
    s.players[0].graveyard.push_back(gone);
    bool seen = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!CastsOnlyAa(p, "Eternal Witness")) { continue; }
        seen = true;
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        bool in_hand = false;
        for (const Card& c : t.players[0].hand) { if (c.m_name.str() == "Nourish") { in_hand = true; } }
        CHECK(in_hand);
        CHECK(t.players[0].graveyard.empty());
    }
    CHECK(seen);
}

TEST_CASE("Ezuri: {2}{G}{G}{G} gives attacking ELVES +3/+3, not other creatures")
{
    GameState s = FreshAa();
    const int ez = PutAa(s, "Ezuri, Renegade Leader");
    const int ae = PutAa(s, "Arbor Elf");
    const int bb = PutAa(s, "Brindle Boar");
    std::vector<int> atk;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i) { atk.push_back(i); }
    ManaPool pool;
    pool.green = 5;
    const int acts = ApplyFirebreathing(s, 0, atk, pool);
    CHECK(acts == 1);
    CHECK(ByNumAa(s, ez)->EffectivePower() == 5);
    CHECK(ByNumAa(s, ez)->EffectiveToughness() == 5);
    CHECK(ByNumAa(s, ae)->EffectivePower() == 4);
    CHECK(ByNumAa(s, bb)->EffectivePower() == 2);
}

TEST_CASE("Ezuri combat pump cannot spend mana from its declared attackers")
{
    GameState s = FreshAa();
    for (int i = 0; i < 4; ++i) { PutAa(s, "Forest"); }
    const int elf = PutAa(s, "Arbor Elf");
    const int alchemist = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Ezuri, Renegade Leader");
    std::vector<int> attackers;
    for (int i = 4; i < static_cast<int>(s.battlefield.size()); ++i) { attackers.push_back(i); }
    AIEngine ai;
    ai.Firebreathe(s, attackers);
    CHECK(ByNumAa(s, elf)->tapped);
    CHECK(ByNumAa(s, alchemist)->tapped);
    CHECK(ByNumAa(s, elf)->EffectivePower() == 1);
    CHECK(ByNumAa(s, alchemist)->EffectivePower() == 2);
}

TEST_CASE("Crab Umbra chooses Accomplished Alchemist over an attacking Harbinger")
{
    // The Umbra-on-Alchemist rank is the deck provider's rule (CreatureAuraHostRank, MTG_AA_UMBRA_HOST),
    // so the board carries the Alchemist provider (AaProv() is defined later in this file).
    static const AccomplishedAlchemistProvider aa_prov;
    GameState s = FreshAa();
    s.m_provider = &aa_prov;
    s.deck_reads_lifegain_in_play = true;
    PutAa(s, "Elvish Harbinger");
    const int alchemist = PutAa(s, "Accomplished Alchemist", /*sick=*/true);
    PutAa(s, "Crab Umbra");
    const int aura = static_cast<int>(s.battlefield.size()) - 1;
    CHECK(AuraCastHostByRank(s, 0, aura) == alchemist);
}


// ===================================================================================== chunk B
namespace
{
// An opponent library of `n` placeholder cards, dealt (opponent_library_dealt) -- the fixture shape.
void DealOppAa(GameState& s, int n)
{
    s.opponent_library_dealt = true;
    for (int k = 0; k < n; ++k)
    {
        Card c = DefAa("Forest").card; c.m_number = opponentdeck::kNumberBase + k;
        s.players[1].library.push_back(c);
    }
}

const Action* StrokeCastAa(const TurnSolver::Plan& p)
{
    if (!CastsOnlyAa(p, "Stroke of Genius")) { return nullptr; }
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand) { return &a; } }
    return nullptr;
}
}   // namespace

TEST_CASE("ForcedDraw: deck-out boundaries (n = L-1, L, L+1; empty before; X = 0; no library)")
{
    EnsureCardsAa();
    {   // n < L: draws, no deck-out
        GameState s; DealOppAa(s, 5);
        CHECK(opponentdeck::ForcedDraw(s, 4) == 4);
        CHECK(s.players[1].library.size() == 1);
        CHECK(s.players[1].hand.size() == 4);
        CHECK_FALSE(s.opponent_decked);
        CHECK_FALSE(OpponentHasLost(s));
    }
    {   // n == L: the library is emptied -> decked NOW (their end-of-turn draw is certain this turn)
        GameState s; DealOppAa(s, 5);
        CHECK(opponentdeck::ForcedDraw(s, 5) == 5);
        CHECK(s.players[1].library.empty());
        CHECK(s.opponent_decked);
        CHECK(OpponentHasLost(s));
    }
    {   // n > L: asked to draw from an empty library -- the CR 704.5b loss itself
        GameState s; DealOppAa(s, 5);
        CHECK(opponentdeck::ForcedDraw(s, 6) == 5);
        CHECK(s.opponent_decked);
    }
    {   // library ALREADY empty: any draw decks them; X = 0 asks for no draw and decks nobody
        GameState s; DealOppAa(s, 0);
        CHECK(opponentdeck::ForcedDraw(s, 0) == 0);
        CHECK_FALSE(s.opponent_decked);
        CHECK(opponentdeck::ForcedDraw(s, 1) == 0);
        CHECK(s.opponent_decked);
    }
    {   // no library dealt: empty is not absent -- a forced draw is inert, never a spurious win
        GameState s;
        CHECK(opponentdeck::ForcedDraw(s, 3) == 0);
        CHECK_FALSE(s.opponent_decked);
        CHECK(opponentdeck::ForcedDrawLethalX(s) == 0);
    }
    {   // the lethal X the enumerator sizes from
        GameState s; DealOppAa(s, 7);
        CHECK(opponentdeck::ForcedDrawLethalX(s) == 7);
        GameState e; DealOppAa(e, 0);
        CHECK(opponentdeck::ForcedDrawLethalX(e) == 1);
    }
}

TEST_CASE("PerformDrawX: a self over-draw is a loss; within the library it is a plain draw")
{
    GameState s = FreshAa();                       // 10 Forests in our library
    CHECK(PerformDrawX(s, 0, /*target_opponent=*/false, 4) == 4);
    CHECK(s.players[0].hand.size() == 4);
    CHECK(s.players[0].cards_drawn_this_turn == 4);
    CHECK_FALSE(s.player_lost_on_draw);
    CHECK(PerformDrawX(s, 0, false, 7) == 6);      // only 6 left
    CHECK(s.player_lost_on_draw);
}

TEST_CASE("Braingeyser: collected floating mana sizes the max-only Coin X exactly once")
{
    GameState s = FreshAa();
    static const CoinFlipProvider provider;
    s.m_provider = &provider;
    REQUIRE(FloatLeftoverManaEnabled());
    PutAa(s, "Island");
    PutAa(s, "Island");
    const int orchard = PutAa(s, "Forbidden Orchard");
    for (Permanent& p : s.battlefield)
    { if (p.card.m_number == orchard) { p.tapped = true; } }
    s.floating_mana.red = 1;   // Orchard already tapped: two Islands + one banked unit.
    HandAa(s, "Braingeyser");
    REQUIRE(AvailableManaPool(s).Total() == 3);
    std::set<int> offered;
    bool realised = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand || a.card_name != "Braingeyser"
                || a.draw_target != 0) { continue; }
            offered.insert(a.chosen_x);
            GameState played = s;
            TurnSolver::ApplyPlan(played, p, true);
            realised = played.players[0].hand.size() == 1
                && played.players[0].hand.front().m_name == "Forest"
                && played.players[0].library.size() == 9;
        }
    }
    CHECK(offered == std::set<int>{1});   // {U}{U}+X=1; the phantom X=2 must not replace it.
    CHECK(realised);
}

TEST_CASE("Stroke of Genius: a FLOATING pool funds the opponent's lethal X once, in the search AND the human menu")
{
    // The Crab Umbra loop banks its mana in floating_mana, and the kill is Stroke at the opponent off
    // that float. The enumerator counts the float once (AvailableManaPool); the human menu used to take
    // the float back out to undo an older double count, so after ae57f73e7 it subtracted it twice and the
    // lethal representative vanished (Accomplished_Alchemist claude_s12345681_gi12345680 play-drift).
    // MTG_HUMAN_PLAY is process-static: this asserts the search's menu in the normal unit run; run it
    // again under MTG_HUMAN_PLAY=1 for the viewer's one-representative menu. Both read X = 9 here.
    GameState s = FreshAa();
    REQUIRE(FloatLeftoverManaEnabled());
    PutAa(s, "Island"); PutAa(s, "Island");
    s.floating_mana.blue = 10;              // 12 mana: {2}{U} + X up to 9
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 9);                        // lethal X = 9, affordable exactly
    REQUIRE(AvailableManaPool(s).Total() == 12);
    std::set<int> opp_x;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* a = StrokeCastAa(p);
        if (a != nullptr && a->draw_target != 0) { opp_x.insert(a->chosen_x); }
    }
    CHECK(opp_x == std::set<int>{ 9 });
}

TEST_CASE("Stroke of Genius: the search is offered BOTH targets; the opponent variant is the lethal X")
{
    GameState s = FreshAa();
    for (int k = 0; k < 7; ++k) { PutAa(s, "Island"); }   // 7 mana: base {2}{U} + X up to 4
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 4);                                      // lethal X = 4, affordable exactly
    std::set<int> self_x; std::set<int> opp_x;
    bool opp_kills = false, self_draws = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        const Action* a = StrokeCastAa(p);
        if (a == nullptr) { continue; }
        (a->draw_target != 0 ? opp_x : self_x).insert(a->chosen_x);
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        if (a->draw_target != 0 && a->chosen_x == 4)
        {
            opp_kills = OpponentHasLost(t) && t.players[1].hand.size() == 4;
            CHECK(t.players[0].hand.empty());             // nothing reached OUR hand
        }
        if (a->draw_target == 0 && a->chosen_x == 4)
        {
            self_draws = (t.players[0].hand.size() == 4) && !OpponentHasLost(t)
                      && t.players[1].library.size() == 4;
        }
    }
    CHECK(opp_x == std::set<int>{ 4 });                   // the minimal lethal X only (provider prune)
    CHECK(self_x == std::set<int>{ 1, 2, 3, 4 });         // cap (4), half (2), 1..3 -- searched, not picked
    CHECK(opp_kills);
    CHECK(self_draws);

    // One mana short of lethal: the opponent is offered only the MAX-affordable X (chunk C2b: the
    // two-turn split deck-out the minimal-lethal-only prune made unfindable); self still is offered.
    GameState u = FreshAa();
    for (int k = 0; k < 6; ++k) { PutAa(u, "Island"); }
    HandAa(u, "Stroke of Genius");
    DealOppAa(u, 4);
    std::set<int> u_opp_x;
    bool any_self = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(u, true))
    {
        const Action* a = StrokeCastAa(p);
        if (a == nullptr) { continue; }
        if (a->draw_target != 0) { u_opp_x.insert(a->chosen_x); } else { any_self = true; }
    }
    CHECK(u_opp_x == std::set<int>{ 3 });                 // 6 mana - {2}{U} = X 3 < lethal 4
    CHECK(any_self);
}

TEST_CASE("Stroke of Genius: the executor's ResolveDrawX and the rollout reach the same state")
{
    for (int target : { 0, 1 })
    {
        GameState s = FreshAa();
        DealOppAa(s, 6);
        const CardDefinition& def = DefAa("Stroke of Genius");
        // Executor: the stack entry the cast site builds (Player target = the rider's draw_target).
        GameState ex = s;
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card; e.source.m_number = 4242;
        e.controller_index = 0;
        e.chosen_x = 6;
        Target t; t.type = Target::Type::Player; t.player_index = target;
        e.targets.push_back(t);
        EffectHandler::Resolve(ex, e, def);   // public dispatch -> ResolveDrawX
        // Rollout twin: the one shared resolver.
        GameState ro = s;
        PerformDrawX(ro, 0, target != 0, 6);
        CHECK(ex.players[0].hand.size() == ro.players[0].hand.size());
        CHECK(ex.players[1].hand.size() == ro.players[1].hand.size());
        CHECK(ex.players[0].library.size() == ro.players[0].library.size());
        CHECK(ex.players[1].library.size() == ro.players[1].library.size());
        CHECK(ex.opponent_decked == ro.opponent_decked);
        CHECK(ex.opponent_decked == (target == 1));
        CHECK(ex.player_lost_on_draw == ro.player_lost_on_draw);
    }
}

TEST_CASE("Stroke of Genius and Braingeyser can draw out the opponent")
{
    EnsureCardsAa();
    CHECK(DefAa("Stroke of Genius").params.draw_target_player);
    CHECK(DefAa("Braingeyser").params.draw_target_player);
    Decklist with;
    with.mainboard.push_back(DefAa("Forest").card);
    with.sideboard.push_back(DefAa("Stroke of Genius").card);   // the sideboard counts too (Living Wish)
    CHECK(GoldFishRunner::DeckTouchesOpponentZones(with));
    Decklist with_braingeyser;
    with_braingeyser.mainboard.push_back(DefAa("Forest").card);
    with_braingeyser.mainboard.push_back(DefAa("Braingeyser").card);
    CHECK(GoldFishRunner::DeckTouchesOpponentZones(with_braingeyser));
    Decklist without;
    without.mainboard.push_back(DefAa("Forest").card);
    CHECK_FALSE(GoldFishRunner::DeckTouchesOpponentZones(without));
    // The real deck file: dealt.
    Decklist aa = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(
        "decks/Accomplished Alchemist/Accomplished Alchemist.cod"));
    CHECK(GoldFishRunner::DeckTouchesOpponentZones(aa));
}

// ---- chunk C1 (2026-10-18): Utopia Sprawl, Trufflesnout, the ETB CHOICE AXIS ----------------------

namespace
{
const Permanent* SprawlAa(const GameState& s)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Utopia Sprawl") { return &p; } }
    return nullptr;
}
const Permanent* SnoutAa(const GameState& s)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == "Trufflesnout") { return &p; } }
    return nullptr;
}
const Action* CastOfAa(const TurnSolver::Plan& p, const std::string& name)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { return &a; } }
    return nullptr;
}
bool IsForestAa(const GameState& s, int num)
{
    const Permanent* p = ByNumAa(s, num);
    return p != nullptr && p->card.m_name.str() == "Forest";
}
}   // namespace

TEST_CASE("Utopia Sprawl: Enchant Forest -- the (sideboard) Island is never a host")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    const int island = PutAa(s, "Island");
    const int forest = PutAa(s, "Forest");
    const CardParams& sp = DefAa("Utopia Sprawl").params;
    CHECK(sp.is_land_aura);
    CHECK(sp.etb_choose_color);
    CHECK(sp.land_aura_host_subtype == "Forest");
    // The enumerator's legal set.
    CHECK(LegalEnchantTargets(s, 0, sp) == std::vector<int>{ forest });
    // Resolution: a stale/illegal Island target falls back to the Forest; the fallback never picks it.
    CHECK(ResolveEnchantTarget(s, 0, island, /*land_aura=*/true, -1, &sp) == forest);
    CHECK(ResolveEnchantTarget(s, 0, 0, /*land_aura=*/true, -1, &sp) == forest);
    // The non-targeting attach (Bruna-style) honours it too.
    CHECK_FALSE(AuraCouldEnchant(s, sp, *ByNumAa(s, island)));
    CHECK(AuraCouldEnchant(s, sp, *ByNumAa(s, forest)));
    // Wild Growth ("Enchant land") is unaffected: both lands.
    CHECK(LegalEnchantTargets(s, 0, DefAa("Wild Growth").params).size() == 2);
    // With ONLY an Island out the card is uncastable (no plan casts it).
    GameState u = FreshAa();
    PutAa(u, "Island"); PutAa(u, "Island");
    HandAa(u, "Utopia Sprawl");
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(u, true))
    { CHECK(CastOfAa(p, "Utopia Sprawl") == nullptr); }
}

TEST_CASE("Utopia Sprawl: every colour variant is searched, only Forest hosts, executor == rollout")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    PutAa(s, "Island");
    PutAa(s, "Forest"); PutAa(s, "Forest");
    HandAa(s, "Utopia Sprawl");
    std::set<int> colours;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = CastOfAa(p, "Utopia Sprawl");
        if (a == nullptr) { continue; }
        CHECK(IsForestAa(s, a->enchant_target));
        colours.insert(a->chosen_x);
        // The rollout resolves the pinned colour onto the Forest.
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        const Permanent* sp = SprawlAa(t);
        REQUIRE(sp != nullptr);
        CHECK(sp->chosen_color == a->chosen_x - 1);
        CHECK(IsForestAa(t, sp->aura_attached_to));
    }
    // Generic provider: the whole five-colour menu (W U B R G -> 1..5), each its own plan.
    CHECK(colours == std::set<int>{ 1, 2, 3, 4, 5 });

    // The executor's stack entry (positive chosen_x recorded by CastSpellFromHand) locks the same colour.
    const CardDefinition& def = DefAa("Utopia Sprawl");
    for (int col : { static_cast<int>(Color::Blue), static_cast<int>(Color::Green) })
    {
        GameState ex = s;
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card; e.source.m_number = 4343;
        e.controller_index = 0;
        e.chosen_x = col + 1;
        int forest = 0;
        for (const Permanent& p : ex.battlefield) { if (p.card.m_name.str() == "Forest") { forest = p.card.m_number; break; } }
        e.enchant_target = forest;
        EffectHandler::Resolve(ex, e, def);
        const Permanent* sp = SprawlAa(ex);
        REQUIRE(sp != nullptr);
        CHECK(sp->chosen_color == col);
        CHECK(sp->aura_attached_to == forest);
    }
}

TEST_CASE("Utopia Sprawl: the locked colour is the ONLY colour credited (U pays {U}, G does not)")
{
    for (int col : { static_cast<int>(Color::Blue), static_cast<int>(Color::Green) })
    {
        GameState s = FreshAa();
        s.deck_has_land_aura = true;
        const int forest = PutAa(s, "Forest");
        const int sprawl = PutAa(s, "Utopia Sprawl");
        for (Permanent& p : s.battlefield)
        {
            if (p.card.m_number != sprawl) { continue; }
            p.aura_attached_to = forest;
            p.chosen_color = static_cast<int8_t>(col);
        }
        const Permanent& host = *ByNumAa(s, forest);
        ManaPool pool;
        LandAuraAddToPool(pool, s, host);
        CHECK(pool.Total() == 1);
        CHECK(pool.wild == 0);                               // typed, never wild
        CHECK(LandAuraColorMask(s, host) == (1 << col));
        ManaCost u; u.blue = 1;
        GameState t = s;
        CHECK(TapForCostShared(t, u, /*for_creature=*/false, nullptr, true) == (col == static_cast<int>(Color::Blue)));
        // {G}{U} off ONE Forest: only the U-locked Sprawl does it.
        ManaCost gu; gu.green = 1; gu.blue = 1;
        GameState w = s;
        CHECK(TapForCostShared(w, gu, false, nullptr, true) == (col == static_cast<int>(Color::Blue)));
    }
}

TEST_CASE("AccomplishedAlchemistProvider: Sprawl's colours restricted to G/U/W/B (searched, not picked)")
{
    EnsureCardsAa();
    GameState s = FreshAa();
    const std::vector<int> c = AccomplishedAlchemistProvider().EtbChoiceCandidates(s, 0, DefAa("Utopia Sprawl"));
    CHECK(std::set<int>(c.begin(), c.end())
          == std::set<int>{ static_cast<int>(Color::Green) + 1, static_cast<int>(Color::Blue) + 1,
                            static_cast<int>(Color::White) + 1, static_cast<int>(Color::Black) + 1 });
    // Trufflesnout's two modes are untouched by the restriction.
    CHECK(AccomplishedAlchemistProvider().EtbChoiceCandidates(s, 0, DefAa("Trufflesnout")) == std::vector<int>{ 1, 2 });
}

TEST_CASE("Trufflesnout: both modes are searched and resolve identically in executor and rollout")
{
    GameState s = FreshAa();
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Trufflesnout");
    std::set<int> modes;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = CastOfAa(p, "Trufflesnout");
        if (a == nullptr) { continue; }
        modes.insert(a->chosen_x);
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        const Permanent* sn = SnoutAa(t);
        REQUIRE(sn != nullptr);
        if (a->chosen_x == 1) { CHECK(PlusCountersAa(*sn) == 1); CHECK(t.players[0].life == 20); }
        if (a->chosen_x == 2)
        {
            CHECK(PlusCountersAa(*sn) == 0);
            CHECK(t.players[0].life == 24);
            CHECK(t.players[0].life_gained_this_turn == 4);
        }
    }
    CHECK(modes == std::set<int>{ 1, 2 });

    const CardDefinition& def = DefAa("Trufflesnout");
    for (int mode : { 1, 2 })
    {
        GameState ex = s;
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = def.card; e.source.m_number = 4444;
        e.controller_index = 0;
        e.chosen_x = mode;
        EffectHandler::Resolve(ex, e, def);
        const Permanent* sn = SnoutAa(ex);
        REQUIRE(sn != nullptr);
        CHECK(PlusCountersAa(*sn) == (mode == 1 ? 1 : 0));
        CHECK(ex.players[0].life == (mode == 2 ? 24 : 20));
        CHECK(ex.players[0].life_gained_this_turn == (mode == 2 ? 4 : 0));
    }
}

// ==== chunk C2a: the activated untappers + the lifegain breakpoint ================================
//  * Crab Umbra / Galvanic grant / Staff untap-target / Seedcradle Witch: Action::Kind::ActivateUntap,
//    ONE resolver (ApplyActivatedUntap) both worlds call; searched TARGET + searched COUNT.
//  * Staff of Domination: "{1}: Untap this artifact" interleaved by the resolver (untap-creature,
//    untap-self, untap-creature as ONE action) and ahead of each repeat of a {T} PermAbility mode.
//  * Galvanic Alchemist: the soulbond PARTNER is a searched ETB-choice axis (+ decline).
//  * Site 9's lifegain route: a tappable Alchemist's grown yield is a new key.
#include "mtg_test_seam.h"

namespace
{

void ResolveStackAa(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

Permanent* MutAa(GameState& s, int number)
{
    for (Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

int AttachAa(GameState& s, const std::string& aura, int host)
{
    const int n = PutAa(s, aura);
    MutAa(s, n)->aura_attached_to = host;
    return n;
}

int UntappedNamedAa(const GameState& s, const std::string& name)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == 0 && !p.tapped && p.card.m_name.str() == name) { ++n; } }
    return n;
}

const Action* OnlyActionAa(const TurnSolver::Plan& p, Action::Kind k)
{
    const Action* hit = nullptr;
    for (const Action& a : p.actions)
    {
        if (a.kind == Action::Kind::PlayLand) { continue; }
        if (a.kind != k || hit != nullptr) { return nullptr; }
        hit = &a;
    }
    return hit;
}

}   // namespace

TEST_CASE("Crab Umbra on an Alchemist with 5 life gained: K activations net mana through the shared resolver")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Island"); }
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    MutAa(s, alch)->tapped = true;
    s.players[0].life_gained_this_turn = 5;

    // Iteration 1 pays {2}{U} off the Islands and untaps it; iterations 2 and 3 tap it for 5 blue
    // first (the only reason an untap of an untapped creature is not a no-op), pay 3, untap it again.
    GameState t = s;
    CHECK(ApplyActivatedUntap(t, 0, kUntapEnchanted, umbra, alch, 3) == 3);
    CHECK_FALSE(ByNumAa(t, alch)->tapped);
    CHECK(UntappedNamedAa(t, "Island") == 0);
    CHECK(t.floating_mana.Total() == 4);          // 3 + 5 + 5 - 9: the loop NETS mana at X >= 4
    CHECK(t.floating_mana.blue == 4);             // one colour per Alchemist tap

    // At X = 2 an activation costs more than the untap returns: the second cannot be paid, so the
    // loop stops there -- nothing is paid for an activation that does not happen.
    GameState u = s;
    u.players[0].life_gained_this_turn = 2;
    CHECK(ApplyActivatedUntap(u, 0, kUntapEnchanted, umbra, alch, 3) == 1);

    // An untapped NON-mana target is a no-op: refused without paying.
    GameState v = s;
    const int galv = PutAa(v, "Galvanic Alchemist");
    MutAa(v, umbra)->aura_attached_to = galv;
    CHECK(ApplyActivatedUntap(v, 0, kUntapEnchanted, umbra, galv, 1) == 0);
    CHECK(UntappedNamedAa(v, "Island") == 3);
}

TEST_CASE("Crab Umbra: the search offers the untap with a searched count; executor == rollout")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Island"); }
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 5;
    std::set<int> ks;
    TurnSolver::Plan pick;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(p, Action::Kind::ActivateUntap);
        if (a == nullptr) { continue; }
        CHECK(a->sac_source_id == umbra);
        CHECK(a->sac_victim_id == alch);
        CHECK(a->gy_exile_mode == kUntapEnchanted);
        ks.insert(a->chosen_x);
        // The BASE plan (bp_choice < 0): its site-9 continuation variants (MTG_BP_UNTAP_FLOAT) share the action
        // list and would replay a continuation after the untaps, which is not what this test asserts.
        if (a->chosen_x == 2 && p.bp_choice < 0) { pick = p; found = true; }
    }
    CHECK(ks == std::set<int>{ 1, 2 });     // affordable = (3 Islands + the Alchemist's 5) / 3
    REQUIRE(found);

    GameState ro = s;
    TurnSolver::ApplyPlan(ro, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, ResolveStackAa);
    for (const GameState* g : { &ro, &ex })
    {
        // The Alchemist started UNTAPPED, so each activation taps it for 5 blue first and pays out of
        // that: the Islands are never needed, and it ends untapped.
        CHECK_FALSE(ByNumAa(*g, alch)->tapped);
        CHECK(UntappedNamedAa(*g, "Island") == 3);
    }
    CHECK(ro.floating_mana.Total() == 4);   // 5 + 5 - 2 x 3
}

TEST_CASE("Staff of Domination: the untap TARGET is searched; dominated and opponent targets are not offered")
{
    GameState s = FreshAa();
    const int staff = PutAa(s, "Staff of Domination");
    for (int k = 0; k < 6; ++k) { PutAa(s, "Forest"); }
    const int alch  = PutAa(s, "Accomplished Alchemist");
    MutAa(s, alch)->tapped = true;
    const int elf   = PutAa(s, "Arbor Elf");                 // untapped, a live mana creature
    const int galv  = PutAa(s, "Galvanic Alchemist");         // untapped, no mana / {T} ability
    Permanent opp;
    opp.card = DefAa("Galvanic Alchemist").card; opp.card.m_number = g_aa_num++;
    opp.controller_index = 1; opp.owner_index = 1; opp.tapped = true;
    s.battlefield.push_back(opp);
    std::set<int> staff_targets;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::ActivateUntap || a.sac_source_id != staff) { continue; }
            CHECK(a.gy_exile_mode == kUntapStaffTarget);
            staff_targets.insert(a.sac_victim_id);
        }
    }
    CHECK(staff_targets == std::set<int>{ alch, elf });       // one variant per target, no auto-pick
    CHECK(staff_targets.count(galv) == 0);
    CHECK(staff_targets.count(opp.card.m_number) == 0);

    // Seedcradle Witch's pump is never a no-op, so every OWN creature is a target (itself included).
    GameState w = s;
    const int witch = PutAa(w, "Seedcradle Witch");
    for (int k = 0; k < 4; ++k) { PutAa(w, "Plains"); }
    std::set<int> witch_targets;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(w, true))
    {
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::ActivateUntap && a.sac_source_id == witch) { witch_targets.insert(a.sac_victim_id); } }
    }
    CHECK(witch_targets == std::set<int>{ alch, elf, galv, witch });
}

TEST_CASE("Staff of Domination: untap-creature, untap-self, untap-creature again is ONE action")
{
    GameState s = FreshAa();
    const int staff = PutAa(s, "Staff of Domination");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    const int alch = PutAa(s, "Accomplished Alchemist");
    MutAa(s, alch)->tapped = true;
    s.players[0].life_gained_this_turn = 6;

    // {3},{T} off the Forests; then the Alchemist taps for 6 green, {1} untaps the Staff and {3},{T}
    // untaps the Alchemist again: 2 left floating, Staff tapped, Alchemist untapped.
    GameState t = s;
    CHECK(ApplyActivatedUntap(t, 0, kUntapStaffTarget, staff, alch, 2) == 2);
    CHECK(ByNumAa(t, staff)->tapped);
    CHECK_FALSE(ByNumAa(t, alch)->tapped);
    CHECK(t.floating_mana.Total() == 2);

    // A TAPPED Staff pays its {1} first: {1}+{3} = 4 > 3 Forests -> unpayable, nothing spent, the
    // Staff stays tapped.
    GameState u = s;
    MutAa(u, staff)->tapped = true;
    CHECK(ApplyActivatedUntap(u, 0, kUntapStaffTarget, staff, alch, 1) == 0);
    CHECK(ByNumAa(u, staff)->tapped);
    CHECK(UntappedNamedAa(u, "Forest") == 3);
    PutAa(u, "Forest");
    CHECK(ApplyActivatedUntap(u, 0, kUntapStaffTarget, staff, alch, 1) == 1);
    CHECK(UntappedNamedAa(u, "Forest") == 0);
}

TEST_CASE("Staff of Domination: {2},{T}: gain 1 life repeats with the {1} self-untap; executor == rollout")
{
    GameState s = FreshAa();
    PutAa(s, "Staff of Domination");
    for (int k = 0; k < 5; ++k) { PutAa(s, "Forest"); }
    std::set<int> ks;
    TurnSolver::Plan pick;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(p, Action::Kind::ActivatePermAbility);
        if (a == nullptr || a->ability_mode != Action::AbilityMode::TapLifegain) { continue; }
        ks.insert(a->chosen_x);
        if (a->chosen_x == 2) { pick = p; found = true; }
    }
    CHECK(ks == std::set<int>{ 1, 2 });     // 5 mana: {2} + ({1}+{2}) -- a third would need 8
    REQUIRE(found);
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, pick, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, pick, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, ResolveStackAa);
    for (const GameState* g : { &ro, &ex })
    {
        CHECK(g->players[0].life == 22);
        CHECK(g->players[0].life_gained_this_turn == 2);   // two separate 1-life events
        CHECK(UntappedNamedAa(*g, "Forest") == 0);
        CHECK(UntappedNamedAa(*g, "Staff of Domination") == 0);
    }
}

TEST_CASE("Galvanic Alchemist: the soulbond partner is searched (+ decline); executor == rollout")
{
    GameState s = FreshAa();
    for (int k = 0; k < 3; ++k) { PutAa(s, "Island"); }
    const int alch = PutAa(s, "Accomplished Alchemist");
    const int elf  = PutAa(s, "Arbor Elf");
    HandAa(s, "Galvanic Alchemist");
    std::set<int> pins;
    TurnSolver::Plan to_alch;
    bool found = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = CastOfAa(p, "Galvanic Alchemist");
        if (a == nullptr) { continue; }
        pins.insert(a->chosen_x);
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, true);
        const Permanent* g = nullptr;
        for (const Permanent& q : t.battlefield) { if (q.card.m_name.str() == "Galvanic Alchemist") { g = &q; } }
        REQUIRE(g != nullptr);
        if (a->chosen_x == kSoulbondDeclinePin) { CHECK(g->paired_with == 0); }
        else                                    { CHECK(g->paired_with == a->chosen_x); }
        if (a->chosen_x == alch)
        {
            to_alch = p; found = true;
            // Both halves of the pair now carry "{2}{U}: Untap this creature".
            std::vector<UntapAbilityRef> refs;
            CollectCreatureUntapAbilities(t, 0, *ByNumAa(t, alch), refs);
            bool self = false;
            for (const UntapAbilityRef& r : refs) { if (r.shape == kUntapSoulbondSelf && r.source_id == alch) { self = true; } }
            CHECK(self);
            CHECK(SoulbondGrantedUntapCost(t, *g).has_value());
        }
    }
    CHECK(pins == std::set<int>{ alch, elf, kSoulbondDeclinePin });
    REQUIRE(found);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, to_alch, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, ResolveStackAa);
    const Permanent* g = nullptr;
    for (const Permanent& q : ex.battlefield) { if (q.card.m_name.str() == "Galvanic Alchemist") { g = &q; } }
    REQUIRE(g != nullptr);
    CHECK(g->paired_with == alch);

    // Silverblade Paladin (soulbond WITHOUT an ability grant) is not fanned: its cast stays unpinned.
    GameState w = FreshAa();
    for (int k = 0; k < 3; ++k) { PutAa(w, "Plains"); }
    PutAa(w, "Arbor Elf");
    HandAa(w, "Silverblade Paladin");
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(w, true))
    {
        const Action* a = CastOfAa(p, "Silverblade Paladin");
        if (a != nullptr) { CHECK(a->chosen_x == 0); }
    }
}

TEST_CASE("Lifegain breakpoint: a tappable Alchemist's grown yield is a NEW site-9 key")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    const std::vector<uint64_t> pre = TurnSolver::SnapshotActivatableAbilities(s);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(s, pre));
    GameState t = s;
    GainLife(t, 0, 6);
    CHECK(TurnSolver::PostEntryActivationPending(t, pre));          // yield 1 -> 6: re-plan
    GameState u = t;
    MutAa(u, alch)->tapped = true;
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(u, pre));    // tapped: nothing new to spend
    // Gained BEFORE the plan started and nothing more since: the same key, no re-plan (a declined
    // tap is never re-opened).
    const std::vector<uint64_t> pre6 = TurnSolver::SnapshotActivatableAbilities(t);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(t, pre6));
    // A summoning-sick Alchemist cannot tap: no key.
    GameState v = FreshAa();
    PutAa(v, "Accomplished Alchemist", /*sick=*/true);
    const std::vector<uint64_t> prev = TurnSolver::SnapshotActivatableAbilities(v);
    GainLife(v, 0, 6);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(v, prev));
}

TEST_CASE("Accomplished Alchemist pays a TWO-colour cost only with a second source (single-colour burst)")
{
    // Seedcradle Witch's {2}{G}{W}: X mana of ONE colour cannot supply both {G} and {W}. The pool
    // credits the burst as wild (enumerate-optimistic); the exact payer refuses (apply-validates).
    GameState s = FreshAa();
    PutAa(s, "Accomplished Alchemist");
    s.players[0].life_gained_this_turn = 6;
    ManaCost c; c.generic = 2; c.green = 1; c.white = 1;
    GameState t = s;
    CHECK_FALSE(TapForCostDirect(t, c, false));
    PutAa(s, "Forest");
    GameState u = s;
    CHECK(TapForCostDirect(u, c, false));
}

// ==== Chunk C2b: the closed-form untap loop and its payoffs ==========================================
namespace
{
const Action* LoopActionAa(const TurnSolver::Plan& p)
{
    for (const Action& a : p.actions)
    { if (a.kind == Action::Kind::ActivateUntap && a.chosen_x >= kUntapLoopToNeed) { return &a; } }
    return nullptr;
}

ManaCost StrokeNeedAa(int x)
{
    ManaCost c; c.generic = x + 2; c.blue = 1; return c;
}

const AccomplishedAlchemistProvider& AaProv()
{
    static const AccomplishedAlchemistProvider p;
    return p;
}
}   // namespace

TEST_CASE("Untap loop: Crab Umbra on a 6-life Alchemist loops until the float pays Stroke's lethal X")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Island");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 6;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();

    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayStroke);
    CHECK(need.count == 40);
    CHECK(need.cost.ManaValue() == 43);

    // The resolver: 6 - 3 = 3 net blue per iteration; it stops the moment the float pays {42}{U}.
    GameState t = s;
    const int n = ApplyUntapLoop(t, 0, kUntapEnchanted, umbra, alch);
    CHECK(n > 0);
    CHECK(t.floating_mana.CanPay(StrokeNeedAa(40)));
    CHECK(t.floating_mana.Total() < 43 + 6);          // EXACT need: stopped within one iteration of it
    CHECK_FALSE(ByNumAa(t, alch)->tapped);             // the loop leaves its creature untapped

    // The search is offered it as ONE more searched variant (the generic 1..3 are still there).
    std::set<int> ks;
    TurnSolver::Plan pick;
    bool offered = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(p, Action::Kind::ActivateUntap);
        if (a == nullptr) { continue; }
        ks.insert(a->chosen_x);
        if (a->chosen_x == kUntapLoopToNeed) { offered = true; pick = p; }
    }
    CHECK(ks.count(1) == 1);
    REQUIRE(offered);

    // executor == rollout: the ONE dispatch (ApplyUntapAction) in both worlds, and the loop's continuation
    // (kActUntapLoopFunded, site 9 -- folded to the proven kill) casts Stroke X = 40 off the float in BOTH.
    bool both_win = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(p, Action::Kind::ActivateUntap);
        if (a == nullptr || a->chosen_x != kUntapLoopToNeed) { continue; }
        GameState ro = s;
        TurnSolver::ApplyPlan(ro, p, true);
        AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
        MtgTestSeam::CommitPhasePlan(eng, p, true);
        GameState ex = s;
        eng.TakeTurn(ex, true, ResolveStackAa);
        CHECK(OpponentHasLost(ro) == OpponentHasLost(ex));
        if (OpponentHasLost(ro) && OpponentHasLost(ex)) { both_win = true; }
    }
    CHECK(both_win);
    (void)pick;
}

namespace
{
// Apply `p` in BOTH worlds from `s`: the rollout (TurnSolver::ApplyPlan, continuations included) and the
// executor (AIEngine::TakeTurn on the committed plan).
std::pair<GameState, GameState> BothWorldsAa(const GameState& s, const TurnSolver::Plan& p)
{
    GameState ro = s;
    TurnSolver::ApplyPlan(ro, p, true);
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, p, true);
    GameState ex = s;
    eng.TakeTurn(ex, true, ResolveStackAa);
    return { ro, ex };
}

// Every plan whose only action is the closed-form loop: the base plan and its site-9 continuation
// variants (bp_choice >= 0 -- the wave's fan-out of what the loop's re-plan does with the float).
std::vector<TurnSolver::Plan> LoopPlansAa(const GameState& s)
{
    std::vector<TurnSolver::Plan> out;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool only = true; const Action* hit = nullptr;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::PlayLand) { continue; }
            if (a.kind == Action::Kind::ActivateUntap && a.chosen_x >= kUntapLoopToNeed && hit == nullptr) { hit = &a; }
            else { only = false; }
        }
        if (hit != nullptr && only) { out.push_back(p); }
    }
    return out;
}

bool FindLoopPlanAa(const GameState& s, TurnSolver::Plan& out)
{
    const std::vector<TurnSolver::Plan> v = LoopPlansAa(s);
    if (v.empty()) { return false; }
    out = v.front();
    return true;
}

// Does SOME loop plan (a continuation variant) satisfy `ok` in BOTH worlds? Returns it via `out`.
template <class F>
bool LoopPlanBothAa(const GameState& s, F ok, TurnSolver::Plan* out = nullptr)
{
    for (const TurnSolver::Plan& p : LoopPlansAa(s))
    {
        const auto both = BothWorldsAa(s, p);
        if (ok(both.first) && ok(both.second)) { if (out) { *out = p; } return true; }
    }
    return false;
}

int PowerAa(const GameState& s, int num) { return CombatPowerOf(*ByNumAa(s, num), s); }
}   // namespace

TEST_CASE("Untap loop thresholds: Umbra X = 3 is not a loop, X = 4 is; the Staff bootstrap's minimal P")
{
    // The pure search: Umbra/Galvanic ({2}{U}, no Staff to gain with) -- net X - 3.
    CHECK(UntapLoopBootOp(10, 3, false, false, false, 3, 0, false, 0) == -1);
    CHECK(UntapLoopBootOp(10, 4, false, false, false, 3, 0, false, 0) == 0);
    CHECK(UntapLoopBootOp(2, 4, false, true, false, 3, 0, false, 0) == -1);   // tapped, cannot pay the first untap
    CHECK(UntapLoopBootOp(3, 4, false, true, false, 3, 0, false, 0) == 3);    // ...three can: untap first
    // The Staff ({3},{T} + {1}: untap Staff) needs X >= 5; "{2},{T}: gain 1 life" buys X. Minimal other
    // mana P per starting X (docs/design/alchemist-untap-loop.md: 2, 5, 8 for X = 4, 3, 2).
    CHECK(UntapLoopBootOp(1, 4, false, false, true, 3, 1, true, 2) == -1);
    CHECK(UntapLoopBootOp(2, 4, false, false, true, 3, 1, true, 2) >= 1);
    CHECK(UntapLoopBootOp(4, 3, false, false, true, 3, 1, true, 2) == -1);
    CHECK(UntapLoopBootOp(5, 3, false, false, true, 3, 1, true, 2) >= 1);
    CHECK(UntapLoopBootOp(7, 2, false, false, true, 3, 1, true, 2) == -1);
    CHECK(UntapLoopBootOp(8, 2, false, false, true, 3, 1, true, 2) >= 1);
    CHECK(UntapLoopBootOp(0, 5, false, false, true, 3, 1, true, 2) == 0);     // X = 5 is already unbounded

    // ...and the provider does NOT offer a net-zero loop: Umbra at X = 3, no lifegain in hand.
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Island");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 3;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();
    TurnSolver::Plan none;
    CHECK_FALSE(FindLoopPlanAa(s, none));
    s.players[0].life_gained_this_turn = 4;
    CHECK(FindLoopPlanAa(s, none));
}

TEST_CASE("Untap loop: the boot op's P counts the floating reserve once")
{
    // Crab Umbra ({2}{U}) on a TAPPED Alchemist at X = 4: the first op must untap it, so it needs P >= 3
    // (UntapLoopBootOp(3, 4, ..., tapped) == 3, (2, ...) == -1 above). One Forest + one banked {G} is P = 2:
    // AvailableManaPool already credits the float, and adding it again read 3 and picked an op the real
    // payment refuses.
    REQUIRE(FloatLeftoverManaEnabled());
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Forest");
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    for (Permanent& p : s.battlefield) { if (p.card.m_number == alch) { p.tapped = true; } }
    s.players[0].life_gained_this_turn = 4;
    s.floating_mana.green = 1;
    const int si = UntapLoopFindNum(s, umbra, 0, true);
    const int ti = UntapLoopFindNum(s, alch, 0, false);
    REQUIRE(si >= 0);
    REQUIRE(ti >= 0);
    REQUIRE(AvailableManaPool(s, &s.battlefield[static_cast<std::size_t>(ti)]).Total() == 2);
    CHECK(UntapLoopNextOp(s, 0, kUntapEnchanted, si, ti, nullptr) == -1);
    // A second Forest makes the real P = 3: the untap-first op.
    PutAa(s, "Forest");
    CHECK(UntapLoopNextOp(s, 0, kUntapEnchanted, si, ti, nullptr) == 3);
}

TEST_CASE("Untap loop: a payoff is not 'already funded' by a floating pool counted twice")
{
    // Stroke at the opponent's 40-card library costs {42}{U} (43). The Alchemist (X = 6) + four lands + 20 banked
    // blue is 30: short, so the loop still buys the kill and is offered. Counting the bank twice read 50 and
    // called the payoff funded, so the loop was not offered.
    REQUIRE(FloatLeftoverManaEnabled());
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Island");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 6;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();
    s.floating_mana.blue = 20;
    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    REQUIRE(need.payoff == kLoopPayStroke);
    const ManaPool have = AvailableManaPool(s, nullptr);
    INFO("pool=", have.Total(), " need=", need.cost.ManaValue());
    REQUIRE_FALSE(have.CanPay(need.cost));
    ManaPool twice = have;
    twice.AddPool(s.floating_mana);
    REQUIRE(twice.CanPay(need.cost));          // the old double count would have called it funded
    CHECK(UntapLoopWorthOffering(s, 0, kUntapEnchanted, umbra, alch));
}

TEST_CASE("Untap loop: the team pump's payer pool counts the float once; no loop -> an unfunded pump stays unfunded")
{
    REQUIRE(FloatLeftoverManaEnabled());
    GameState s = FreshAa();
    PutAa(s, "Forest");
    PutAa(s, "Forest");
    s.floating_mana.green = 3;
    CHECK(TeamPumpPayersPool(s).Total() == 5);
    ManaCost six; six.generic = 6;
    // No untap loop on this board: 2 lands + 3 banked = 5 cannot pay {6} (the double count read 8 and said yes).
    GameState t = s;
    CHECK_FALSE(FundTeamPumpByLoop(t, 0, six, 1));
    ManaCost five; five.generic = 5;
    CHECK(FundTeamPumpByLoop(t, 0, five, 1));
}

TEST_CASE("Untap loop: Staff of Domination bootstraps X with its own lifegain, then loops; executor == rollout")
{
    GameState s = FreshAa();
    const int staff = PutAa(s, "Staff of Domination");
    const int alch  = PutAa(s, "Accomplished Alchemist");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    PutAa(s, "Island");                                  // P = 5 other mana: exactly the X = 3 minimum
    s.players[0].life_gained_this_turn = 3;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 12);
    s.m_provider = &AaProv();

    GameState t = s;
    CHECK(ApplyUntapLoop(t, 0, kUntapStaffTarget, staff, alch) > 0);
    INFO("float=", t.floating_mana.Total(), " U=", t.floating_mana.blue, " gained=", t.players[0].life_gained_this_turn,
         " staffT=", ByNumAa(t, staff)->tapped, " alchT=", ByNumAa(t, alch)->tapped);
    CHECK(t.players[0].life_gained_this_turn >= 5);     // two {2},{T}: gain 1 life bought X to 5
    CHECK(t.floating_mana.CanPay(StrokeNeedAa(12)));
    CHECK_FALSE(ByNumAa(t, alch)->tapped);
    CHECK_FALSE(ByNumAa(t, staff)->tapped);              // {1} out of the float leaves the Staff usable

    // A continuation variant of the loop plan casts Stroke X = 12 off the float, in both worlds.
    CHECK(LoopPlanBothAa(s, [](const GameState& g) { return OpponentHasLost(g); }));

    // One mana less and the bootstrap is unreachable: no loop variant.
    GameState u = FreshAa();
    PutAa(u, "Staff of Domination");
    PutAa(u, "Accomplished Alchemist");
    for (int k = 0; k < 3; ++k) { PutAa(u, "Forest"); }
    PutAa(u, "Island");
    u.players[0].life_gained_this_turn = 3;
    HandAa(u, "Stroke of Genius");
    DealOppAa(u, 12);
    u.m_provider = &AaProv();
    TurnSolver::Plan q;
    CHECK_FALSE(FindLoopPlanAa(u, q));
}

TEST_CASE("Untap loop: a Galvanic pair drains with Scholar of Athreos to lethal; black floated; executor == rollout")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    const int galv = PutAa(s, "Galvanic Alchemist");
    MutAa(s, alch)->paired_with = galv;
    MutAa(s, galv)->paired_with = alch;
    PutAa(s, "Scholar of Athreos");
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 6;
    s.players[1].life = 8;
    s.m_provider = &AaProv();

    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayDrain);
    CHECK(need.count == 8);
    GameState t = s;
    CHECK(ApplyUntapLoop(t, 0, kUntapSoulbondSelf, alch, alch) > 0);
    CHECK(t.floating_mana.black >= 8);                   // the colour plan floated the drains' {B}s

    // A continuation variant drains 8 times off the float, in both worlds.
    CHECK(LoopPlanBothAa(s, [](const GameState& g) { return OpponentHasLost(g); }));
}

TEST_CASE("Untap loop: Ezuri's main-phase pump sized to lethal off the float (mode 2 adds toughness too)")
{
    GameState s = FreshAa();
    const int alch  = PutAa(s, "Accomplished Alchemist");
    const int ezuri = PutAa(s, "Ezuri, Renegade Leader");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 7;
    s.m_provider = &AaProv();

    // Attackers: Alchemist 2 + Ezuri 2 = 4 of 20 -> 16 short, 2 Elves x 3 = 6 per pump -> 3 pumps.
    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayPump);
    CHECK(need.count == 3);

    // The float is what the main-phase hook reads (empty -> nothing; combat converter's job).
    CHECK(AaProv().MainPhaseTeamPumpCounts(s, *ByNumAa(s, ezuri), 10).empty());
    GameState t = s;
    t.floating_mana.green = 15;
    CHECK(AaProv().MainPhaseTeamPumpCounts(t, *ByNumAa(t, ezuri), 3) == std::vector<int>{ 3 });

    // A continuation variant pumps 3 times off the float, in both worlds; the loop leaves the Alchemist
    // untapped to attack.
    CHECK(LoopPlanBothAa(s, [&](const GameState& g)
    {
        return PowerAa(g, alch) == 2 + 9 && PowerAa(g, ezuri) == 2 + 9
            && ByNumAa(g, ezuri)->temp_tough_bonus == 9 && !ByNumAa(g, alch)->tapped;
    }));
}

TEST_CASE("Untap loop: Seedcradle Witch alternates G/W taps, and its own +3/+3 is the kill")
{
    GameState s = FreshAa();
    const int alch  = PutAa(s, "Accomplished Alchemist");
    const int witch = PutAa(s, "Seedcradle Witch");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    PutAa(s, "Plains");
    s.players[0].life_gained_this_turn = 6;
    s.m_provider = &AaProv();

    // No mana payoff anywhere: the Witch loop buys power. Attackers: Alchemist 2 (Witch is sick? no --
    // staged unsick) + Witch 1 = 3; 17 short at +3 per iteration -> 6 iterations.
    CHECK(UntapLoopPumpIterations(s, 0, kUntapPumpTarget, witch, alch) == 6);
    GameState t = s;
    CHECK(ApplyUntapLoop(t, 0, kUntapPumpTarget, witch, alch) == 6);
    CHECK(PowerAa(t, alch) == 2 + 18);
    CHECK_FALSE(ByNumAa(t, alch)->tapped);

    TurnSolver::Plan p;
    REQUIRE(FindLoopPlanAa(s, p));
    const auto [ro, ex] = BothWorldsAa(s, p);
    CHECK(PowerAa(ro, alch) == PowerAa(ex, alch));
    CHECK(PowerAa(ro, alch) >= 2 + 18);
}

TEST_CASE("Untap loop: the Staff draws TO FIND Stroke inside the loop, then the loop funds it")
{
    GameState s = FreshAa();
    s.players[0].library = Library{};
    for (int k = 0; k < 2; ++k) { LibAa(s, "Forest"); }
    LibAa(s, "Stroke of Genius");                        // depth 3
    for (int k = 0; k < 6; ++k) { LibAa(s, "Forest"); }
    const int alch  = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Staff of Domination");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 7;
    DealOppAa(s, 10);
    s.m_provider = &AaProv();

    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayDraw);
    CHECK(need.count == 3);
    // Drew 3 inside the loop; a continuation variant cast the drawn Stroke off the float -- both worlds.
    CHECK(LoopPlanBothAa(s, [](const GameState& g) { return OpponentHasLost(g) && g.players[0].library.size() == 6; }));
}

// ---- chunk P (2026-10-18): the two SOUND identity folds the branch census priced on this deck ----------------
//  * MTG_HAND_COPY_CLASS_FOLD -- identical hand copies of ANY card (not just creature Auras) are one odometer
//    class: the copies' option lists must match member for member, so "copy #1 X, copy #2 Y" and its mirror are
//    one position;
//  * MTG_LAND_AURA_HOST_CLASS_FOLD -- a land carrying only land Auras gets a (name, tapped, attachments) class
//    instead of its own slot, and the odometer keeps only positions whose used hosts are a PREFIX of their class.
// Each case compares the folded enumeration with the unfolded one as a set of plans CANONICALISED over the very
// symmetry the fold claims (which physical copy / which identical land), and shows the fold actually armed.
#include "ai/HeuristicArm.h"
namespace
{
// Both arms also keep every land-Aura host a DISTINCT plan in the dedup (MTG_EDF_AURA_HOST_SIG_KAROO=0, the
// unconditional host signature): the shipped autonomous dedup folds hosts by name, which would hide exactly the
// host axis these cases compare.
struct CopyFoldArmsAa
{
    std::int8_t ph, pl, pk;
    explicit CopyFoldArmsAa(bool on)
        : ph(heurarm::t_arm[heurarm::HAND_COPY_CLASS_FOLD]), pl(heurarm::t_arm[heurarm::LAND_AURA_HOST_CLASS_FOLD]),
          pk(heurarm::t_arm[heurarm::EDF_AURA_HOST_SIG_KAROO])
    {
        heurarm::t_arm[heurarm::HAND_COPY_CLASS_FOLD]      = on ? 1 : 0;
        heurarm::t_arm[heurarm::LAND_AURA_HOST_CLASS_FOLD] = on ? 1 : 0;
        heurarm::t_arm[heurarm::EDF_AURA_HOST_SIG_KAROO]   = 0;
    }
    ~CopyFoldArmsAa()
    {
        heurarm::t_arm[heurarm::HAND_COPY_CLASS_FOLD]      = ph;
        heurarm::t_arm[heurarm::LAND_AURA_HOST_CLASS_FOLD] = pl;
        heurarm::t_arm[heurarm::EDF_AURA_HOST_SIG_KAROO]   = pk;
    }
};

// A plan as the multiset of its casts, with every host relabelled by its CLASS label (`cls` maps a host number
// to a class string; a host not in the map keeps its number) and the class members renamed to the
// lexicographically least assignment -- i.e. the plan modulo "which identical land".
std::string CanonPlanAa(const TurnSolver::Plan& p, const std::map<int, std::string>& cls)
{
    std::vector<int> hosts;
    for (const Action& a : p.actions)
    {
        for (int n : { a.enchant_target, a.sac_source_id })
        {
            if (n > 0 && cls.count(n) && std::find(hosts.begin(), hosts.end(), n) == hosts.end()) { hosts.push_back(n); }
        }
    }
    std::sort(hosts.begin(), hosts.end());
    std::string best;
    bool first = true;
    do
    {
        std::map<int, std::string> lab;
        std::map<std::string, int> next;
        for (int h : hosts) { const std::string& c = cls.at(h); lab[h] = c + "#" + std::to_string(next[c]++); }
        std::vector<std::string> parts;
        for (const Action& a : p.actions)
        {
            std::string k = std::to_string(static_cast<int>(a.kind)) + ":" + a.card_name.str()
                          + ":x" + std::to_string(a.chosen_x) + ":d" + std::to_string(a.draw_target);
            if (a.enchant_target > 0)
            { k += ":h" + (lab.count(a.enchant_target) ? lab[a.enchant_target] : std::to_string(a.enchant_target)); }
            if (a.sac_source_id > 0)
            { k += ":s" + (lab.count(a.sac_source_id) ? lab[a.sac_source_id] : std::to_string(a.sac_source_id)); }
            k += ":v" + std::to_string(a.sac_victim_id) + ":m" + std::to_string(static_cast<int>(a.ability_mode));
            parts.push_back(k);
        }
        std::sort(parts.begin(), parts.end());
        std::string s;
        for (const std::string& x : parts) { s += x + ";"; }
        if (first || s < best) { best = s; first = false; }
    } while (std::next_permutation(hosts.begin(), hosts.end()));
    return best;
}

std::set<std::string> CanonPlansAa(const std::vector<TurnSolver::Plan>& plans, const std::map<int, std::string>& cls)
{
    std::set<std::string> out;
    for (const TurnSolver::Plan& p : plans) { out.insert(CanonPlanAa(p, cls)); }
    return out;
}
}   // namespace

TEST_CASE("Hand-copy class fold: two Stroke of Genius (a searched (target, X) axis) -- the same plans, folded or not")
{
    GameState s = FreshAa();
    for (int k = 0; k < 6; ++k) { PutAa(s, "Island"); }
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Stroke of Genius");
    HandAa(s, "Stroke of Genius");
    HandAa(s, "Nourish");
    HandAa(s, "Nourish");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();
    const std::map<int, std::string> no_cls;
    std::vector<TurnSolver::Plan> on, off;
    long long built = 0;
    {
        CopyFoldArmsAa a(true);
        const long long b0 = CopyHostFoldTestCount(0);
        on = TurnSolver::EnumerateMainPlans(s, true);
        built = CopyHostFoldTestCount(0) - b0;
    }
    { CopyFoldArmsAa a(false); off = TurnSolver::EnumerateMainPlans(s, true); }
    CHECK(built > 0);                                   // the Stroke class (and the Nourish class) armed
    CHECK(on.size() > 1);
    CHECK(CanonPlansAa(on, no_cls) == CanonPlansAa(off, no_cls));
    // A copy another candidate NAMES by number is refused: Galvanic Alchemist's soulbond partner pin names a
    // creature card in HAND, so two Scholars in hand with a Galvanic stay two groups -- and still the same plans.
    GameState g = FreshAa();
    for (int k = 0; k < 8; ++k) { PutAa(g, "Island"); }
    for (int k = 0; k < 4; ++k) { PutAa(g, "Plains"); }
    HandAa(g, "Galvanic Alchemist");
    HandAa(g, "Scholar of Athreos");
    HandAa(g, "Scholar of Athreos");
    g.m_provider = &AaProv();
    std::vector<TurnSolver::Plan> gon, goff;
    { CopyFoldArmsAa a(true);  gon  = TurnSolver::EnumerateMainPlans(g, true); }
    { CopyFoldArmsAa a(false); goff = TurnSolver::EnumerateMainPlans(g, true); }
    CHECK(CanonPlansAa(gon, no_cls) == CanonPlansAa(goff, no_cls));
}

TEST_CASE("Land-Aura host prefix: Sprawl + Wild Growth over four bare Forests -- stack AND spread survive, mirrors do not")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    std::map<int, std::string> cls;
    for (int k = 0; k < 4; ++k) { cls[PutAa(s, "Forest")] = "F"; }
    HandAa(s, "Utopia Sprawl");
    HandAa(s, "Wild Growth");
    s.m_provider = &AaProv();
    std::vector<TurnSolver::Plan> on, off;
    long long armed = 0, rejected = 0;
    {
        CopyFoldArmsAa a(true);
        const long long f0 = CopyHostFoldTestCount(1), r0 = CopyHostFoldTestCount(2);
        on = TurnSolver::EnumerateMainPlans(s, true);
        armed = CopyHostFoldTestCount(1) - f0;
        rejected = CopyHostFoldTestCount(2) - r0;
    }
    { CopyFoldArmsAa a(false); off = TurnSolver::EnumerateMainPlans(s, true); }
    CHECK(armed > 0);
    CHECK(rejected > 0);
    CHECK(on.size() < off.size());                      // "Sprawl on Forest #2 alone" etc. are gone...
    CHECK(CanonPlansAa(on, cls) == CanonPlansAa(off, cls));   // ...and every distinct line is still there
    // Both the STACK and the SPREAD of the two Auras are offered (the fold never collapses one onto the other).
    bool stacked = false, spread = false;
    for (const TurnSolver::Plan& p : on)
    {
        const Action* sp = CastOfAa(p, "Utopia Sprawl");
        const Action* wg = CastOfAa(p, "Wild Growth");
        if (sp == nullptr || wg == nullptr) { continue; }
        if (sp->enchant_target == wg->enchant_target) { stacked = true; } else { spread = true; }
    }
    CHECK(stacked);
    CHECK(spread);
}

TEST_CASE("Land-Aura host class: identically-decorated Forests are one class; a differently-locked colour is not")
{
    auto board = [](int colour_a, int colour_b, std::map<int, std::string>& cls, std::vector<int>& deco)
    {
        GameState s = FreshAa();
        s.deck_has_land_aura = true;
        const int fa = PutAa(s, "Forest");
        const int fb = PutAa(s, "Forest");
        cls[PutAa(s, "Forest")] = "bare";
        MutAa(s, AttachAa(s, "Utopia Sprawl", fa))->chosen_color = static_cast<int8_t>(colour_a);
        MutAa(s, AttachAa(s, "Utopia Sprawl", fb))->chosen_color = static_cast<int8_t>(colour_b);
        cls[fa] = "deco" + std::to_string(colour_a);
        cls[fb] = "deco" + std::to_string(colour_b);
        deco = { fa, fb };
        HandAa(s, "Wild Growth");
        s.m_provider = &AaProv();
        return s;
    };
    auto hosts_of = [](const std::vector<TurnSolver::Plan>& plans)
    {
        std::set<int> h;
        for (const TurnSolver::Plan& p : plans)
        { if (const Action* a = CastOfAa(p, "Wild Growth")) { h.insert(a->enchant_target); } }
        return h;
    };
    const int blue = static_cast<int>(Color::Blue), green = static_cast<int>(Color::Green);
    {   // two blue-locked Sprawls: one decorated class + the bare Forest = two hosts (three unfolded)
        std::map<int, std::string> cls; std::vector<int> deco;
        const GameState s = board(blue, blue, cls, deco);
        std::vector<TurnSolver::Plan> on, off;
        { CopyFoldArmsAa a(true);  on  = TurnSolver::EnumerateMainPlans(s, true); }
        { CopyFoldArmsAa a(false); off = TurnSolver::EnumerateMainPlans(s, true); }
        CHECK(hosts_of(on).size() == 2);
        CHECK(hosts_of(off).size() == 3);
        CHECK(CanonPlansAa(on, cls) == CanonPlansAa(off, cls));
    }
    {   // a blue and a green Sprawl are different hosts: nothing folds between them
        std::map<int, std::string> cls; std::vector<int> deco;
        const GameState s = board(blue, green, cls, deco);
        std::vector<TurnSolver::Plan> on;
        { CopyFoldArmsAa a(true); on = TurnSolver::EnumerateMainPlans(s, true); }
        const std::set<int> h = hosts_of(on);
        CHECK(h.size() == 3);
        CHECK(h.count(deco[0]) == 1);
        CHECK(h.count(deco[1]) == 1);
    }
}

TEST_CASE("Activation-source copy classes: two identical Staffs of Domination -- the same plans, folded or not")
{
    GameState s = FreshAa();
    std::map<int, std::string> cls;
    cls[PutAa(s, "Staff of Domination")] = "staff";
    cls[PutAa(s, "Staff of Domination")] = "staff";
    PutAa(s, "Accomplished Alchemist");
    for (int k = 0; k < 7; ++k) { PutAa(s, "Forest"); }
    s.m_provider = &AaProv();
    std::vector<TurnSolver::Plan> on, off;
    long long built = 0;
    {
        CopyFoldArmsAa a(true);
        const long long b0 = CopyHostFoldTestCount(3);
        on = TurnSolver::EnumerateMainPlans(s, true);
        built = CopyHostFoldTestCount(3) - b0;
    }
    { CopyFoldArmsAa a(false); off = TurnSolver::EnumerateMainPlans(s, true); }
    CHECK(built > 0);
    CHECK(on.size() > 1);
    CHECK(CanonPlansAa(on, cls) == CanonPlansAa(off, cls));
    // The greedy pick (the rollout leaf's walk, where the class matters most) is the same line up to which Staff.
    TurnSolver::Plan gon, goff;
    { CopyFoldArmsAa a(true);  gon  = TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0)); }
    { CopyFoldArmsAa a(false); goff = TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0)); }
    CHECK(CanonPlanAa(gon, cls) == CanonPlanAa(goff, cls));
}

// ---- Arbor Elf: "{T}: Untap target Forest" re-taps the BEST Forest, land-Aura bonuses included ---------
namespace
{
// Attach land Aura `aura` to `host`; `col` >= 0 locks a Utopia Sprawl's colour.
void AttachAa(GameState& s, int aura, int host, int col = -1)
{
    for (Permanent& p : s.battlefield)
    {
        if (p.card.m_number != aura) { continue; }
        p.aura_attached_to = host;
        if (col >= 0) { p.chosen_color = static_cast<int8_t>(col); }
    }
}
void TapAa(GameState& s, int num) { for (Permanent& p : s.battlefield) { if (p.card.m_number == num) { p.tapped = true; } } }
}   // namespace

TEST_CASE("Arbor Elf: a plain Forest -- the re-tap is {G}, exactly as before")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    const int f = PutAa(s, "Forest");
    TapAa(s, f);
    const int arbor = PutAa(s, "Arbor Elf");
    const Permanent& a = *ByNumAa(s, arbor);
    CHECK(LandAuraBonus(s, a) == 0);
    CHECK(PermanentManaYield(s, a, DefAa("Arbor Elf")) == 1);
    CHECK(AvailableManaPool(s).Total() == 1);
    ManaCost gg; gg.green = 2;
    GameState t = s;
    CHECK_FALSE(TapForCostShared(t, gg, false, nullptr, true));
    ManaCost g; g.green = 1;
    GameState w = s;
    CHECK(TapForCostShared(w, g, false, nullptr, true));
    // No Forest at all: still a dead source.
    GameState n = FreshAa();
    n.deck_has_land_aura = true;
    const int arb2 = PutAa(n, "Arbor Elf");
    CHECK(PermanentManaYield(n, *ByNumAa(n, arb2), DefAa("Arbor Elf")) == 0);
}

TEST_CASE("Arbor Elf + Wild Growth Forest: 4 mana on the T2 board; the Alchemist is enumerated and paid in both worlds")
{
    // T2 of seed 80020: Forest A enchanted with Wild Growth (cast off Forest B, now tapped), Arbor Elf
    // from T1. Forest A {G}{G} + Arbor re-tapping A {G}{G} = 4 -> Accomplished Alchemist {3}{G}.
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    const int fa = PutAa(s, "Forest");
    const int fb = PutAa(s, "Forest");
    TapAa(s, fb);
    const int wg = PutAa(s, "Wild Growth");
    AttachAa(s, wg, fa);
    const int arbor = PutAa(s, "Arbor Elf");
    HandAa(s, "Accomplished Alchemist");
    s.m_provider = &AaProv();
    const Permanent& a = *ByNumAa(s, arbor);
    CHECK(LandAuraBonus(s, a) == 1);
    CHECK(PermanentManaYield(s, a, DefAa("Arbor Elf")) == 2);
    const ManaPool pool = AvailableManaPool(s);
    CHECK(pool.Total() == 4);
    CHECK(pool.green == 4);
    ManaCost c; c.generic = 3; c.green = 1;   // Accomplished Alchemist {3}{G}
    { GameState t = s; CHECK(TapForCostShared(t, c, true, nullptr, true)); }
    { GameState t = s; CHECK(TapForCostDirect(t, c, true)); }
    { GameState t = s; CHECK(TapForCostBacktrack(t, c, true, ManaPool{})); }
    // Five is one too many.
    ManaCost c5; c5.generic = 4; c5.green = 1;
    { GameState t = s; CHECK_FALSE(TapForCostShared(t, c5, true, nullptr, true)); }
    // The search offers the cast, and both worlds resolve it.
    bool offered = false, both = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (CastOfAa(p, "Accomplished Alchemist") == nullptr) { continue; }
        offered = true;
        const auto w = BothWorldsAa(s, p);
        auto has = [](const GameState& g)
        { for (const Permanent& q : g.battlefield) { if (q.card.m_name.str() == "Accomplished Alchemist") { return true; } } return false; };
        if (has(w.first) && has(w.second)) { both = true; break; }
    }
    CHECK(offered);
    CHECK(both);
    // TWO Arbor Elves may both re-tap the same Wild Growth Forest: +{G}{G} each.
    GameState d = s;
    const int arbor2 = PutAa(d, "Arbor Elf");
    CHECK(PermanentManaYield(d, *ByNumAa(d, arbor2), DefAa("Arbor Elf")) == 2);
    CHECK(AvailableManaPool(d).Total() == 6);
    ManaCost c6; c6.generic = 5; c6.green = 1;
    { GameState t = d; CHECK(TapForCostShared(t, c6, true, nullptr, true)); }
}

TEST_CASE("Arbor Elf + Utopia Sprawl (blue) Forest: the re-tap is {G}{U} and pays a {U} pip")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    const int f = PutAa(s, "Forest");
    TapAa(s, f);                                   // the Forest already tapped once
    const int sp = PutAa(s, "Utopia Sprawl");
    AttachAa(s, sp, f, static_cast<int>(Color::Blue));
    const int arbor = PutAa(s, "Arbor Elf");
    const Permanent& a = *ByNumAa(s, arbor);
    CHECK(LandAuraColorMask(s, a) == (1 << static_cast<int>(Color::Blue)));
    ManaPool bonus;
    LandAuraAddToPool(bonus, s, a);
    CHECK(bonus.blue == 1);
    CHECK(bonus.Total() == 1);
    const ManaPool pool = AvailableManaPool(s);
    CHECK(pool.green == 1);
    CHECK(pool.blue == 1);
    ManaCost gu; gu.green = 1; gu.blue = 1;
    { GameState t = s; CHECK(TapForCostShared(t, gu, false, nullptr, true)); }
    { GameState t = s; CHECK(TapForCostBacktrack(t, gu, false, ManaPool{})); }
    ManaCost uu; uu.blue = 2;
    { GameState t = s; CHECK_FALSE(TapForCostShared(t, uu, false, nullptr, true)); }
}

TEST_CASE("Arbor Elf facing incomparable Forests ({U} Sprawl vs {G} Wild Growth): the payer picks the Forest")
{
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    const int fu = PutAa(s, "Forest");
    const int fg = PutAa(s, "Forest");
    const int fp = PutAa(s, "Forest");            // plain: dominated by both, never a class
    TapAa(s, fu); TapAa(s, fg); TapAa(s, fp);
    const int sp = PutAa(s, "Utopia Sprawl");
    AttachAa(s, sp, fu, static_cast<int>(Color::Blue));
    const int wg = PutAa(s, "Wild Growth");
    AttachAa(s, wg, fg);
    const int arbor = PutAa(s, "Arbor Elf");
    const Permanent& a = *ByNumAa(s, arbor);
    CHECK(UntapLandHostCount(s, a) == 2);
    CHECK(LandAuraBonus(s, a) == 1);
    CHECK(LandAuraColorMask(s, a)
          == ((1 << static_cast<int>(Color::Blue)) | (1 << static_cast<int>(Color::Green))));
    // Projection: the over-approximation (one wild beside the {G}).
    const ManaPool pool = AvailableManaPool(s);
    CHECK(pool.Total() == 2);
    // Either class pays its own cost (the greedy's class 0 is the Sprawl Forest; {G}{G} needs class 1,
    // reached by the backtracker's per-class branch).
    ManaCost gu; gu.green = 1; gu.blue = 1;
    ManaCost gg; gg.green = 2;
    ManaCost uu; uu.blue = 2;
    { GameState t = s; CHECK(TapForCostShared(t, gu, false, nullptr, true)); }
    { GameState t = s; CHECK(TapForCostShared(t, gg, false, nullptr, true)); }
    { GameState t = s; CHECK(TapForCostBacktrack(t, gg, false, ManaPool{})); }
    { GameState t = s; CHECK_FALSE(TapForCostShared(t, uu, false, nullptr, true)); }
    // A larger bonus sorts first; both physical hosts remain choices.
    GameState d = s;
    const int wg2 = PutAa(d, "Wild Growth");
    AttachAa(d, wg2, fu);
    CHECK(UntapLandHostCount(d, *ByNumAa(d, arbor)) == 2);
    CHECK(LandAuraBonus(d, *ByNumAa(d, arbor)) == 2);
}

// ---- chunk E1 (2026-10-19): the claude-play sweep's fix list ----------------------------------------------------
//  * CHAINED loop payoffs: a drain / team-pump creature cast from HAND (or a drain creature WISHED from the
//    sideboard) is a this-turn kill once site 9 RE-OPENS for the ability that cast made activatable;
//  * the shortest chain is preferred (a one-step kill wins the need);
//  * two Living Wishes never name the one sideboard copy twice;
//  * the Staff's {5},{T}: draw is offered standalone;
//  * "non-lethal opponent Stroke + the loop" in one plan is dominated and dropped;
//  * an unreachable loop does nothing at all (scored identical to the plan without it).
namespace
{
void SideAa(GameState& s, const std::string& name)
{
    Card c = DefAa(name).card; c.m_number = g_aa_num++; s.players[0].sideboard.push_back(c);
}
int CountKindAa(const TurnSolver::Plan& p, Action::Kind k)
{
    int n = 0;
    for (const Action& a : p.actions) { if (a.kind == k) { ++n; } }
    return n;
}
}   // namespace

TEST_CASE("Chained loop payoff: Scholar of Athreos from HAND -- loop, cast it, the re-opened site 9 drains")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 6;
    s.players[1].life = 6;
    HandAa(s, "Scholar of Athreos");
    s.m_provider = &AaProv();

    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayCastDrain);
    CHECK(need.count == 6);
    CHECK(need.n_pre == 1);
    CHECK(need.cost.ManaValue() == 3 + 6 * 3);
    GameState t = s;
    CHECK(ApplyUntapLoop(t, 0, kUntapEnchanted, umbra, alch) > 0);
    CHECK(UntapLoopFloatPays(t.floating_mana, need));
    CHECK(t.floating_mana.white >= 1);
    CHECK(t.floating_mana.black >= 6);

    // Some loop plan (its uniform continuation variant: cast Scholar at occurrence 0, drain at the
    // re-opened occurrence 1) wins THIS turn in both worlds.
    CHECK(LoopPlanBothAa(s, [](const GameState& g) { return OpponentHasLost(g); }));
}

TEST_CASE("Chained loop payoff: Living Wish for the sideboard Scholar, cast it, drain -- both worlds")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 6;
    s.players[1].life = 5;
    HandAa(s, "Living Wish");
    SideAa(s, "Scholar of Athreos");
    SideAa(s, "Brindle Boar");
    s.m_provider = &AaProv();

    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayWishDrain);
    CHECK(need.card == InternedName("Scholar of Athreos"));
    CHECK(need.n_pre == 2);
    CHECK(LoopPlanBothAa(s, [](const GameState& g) { return OpponentHasLost(g); }));
}

TEST_CASE("Chained loop payoff: Ezuri from HAND is cast off the float and pumps the team in the same main")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Elvish Harbinger");
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 7;
    HandAa(s, "Ezuri, Renegade Leader");
    s.m_provider = &AaProv();

    // Attackers: Alchemist 2 + Harbinger 1 = 3 of 20; 17 short at 2 Elves x 3 = 6 per pump -> 3 pumps.
    const UntapLoopNeed need = ComputeUntapLoopNeed(s, 0);
    CHECK(need.payoff == kLoopPayCastPump);
    CHECK(need.count == 3);
    // Both worlds end the main with Ezuri out and the attackers pumped to lethal (+9/+9 each).
    CHECK(LoopPlanBothAa(s, [&](const GameState& g)
    {
        bool ezuri = false;
        for (const Permanent& p : g.battlefield) { if (p.card.m_name.str() == "Ezuri, Renegade Leader") { ezuri = true; } }
        return ezuri && PowerAa(g, alch) == 2 + 9 && !ByNumAa(g, alch)->tapped;
    }));
}

TEST_CASE("Chained loop payoffs yield to a one-step kill: Stroke in hand wins the need over Scholar")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 6;
    s.players[1].life = 2;                       // the chained drain would be CHEAPER (3 + 2x3) ...
    HandAa(s, "Scholar of Athreos");
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);                            // ... than Stroke X = 40, and Stroke still wins the need
    s.m_provider = &AaProv();
    CHECK(ComputeUntapLoopNeed(s, 0).payoff == kLoopPayStroke);
}

TEST_CASE("Living Wish singletons: two wishes in one plan fetch two DIFFERENT sideboard cards (both worlds)")
{
    // Autonomous play binds no name at collection (MTG_TUTOR_AXIS_RESOLVE): each wish ranks the LIVE
    // sideboard at its own resolution, so the second wish cannot re-name the singleton the first took.
    // (Human play names the targets on the menu; the AppendSubdecisionAxes singleton pass drops a plan
    // naming one sideboard copy twice -- MTG_HUMAN_PLAY is process-static, so that half is covered by
    // the code path, not this case.)
    GameState s = FreshAa();
    for (int k = 0; k < 6; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Living Wish");
    HandAa(s, "Living Wish");
    SideAa(s, "Accomplished Alchemist");
    SideAa(s, "Scholar of Athreos");
    SideAa(s, "Forest");
    s.m_provider = &AaProv();
    int checked = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        int wishes = 0;
        for (const Action& a : p.actions)
        {
            if (a.kind != Action::Kind::CastFromHand) { continue; }
            if (a.card_name.str() != "Living Wish") { wishes = -99; break; }
            ++wishes;
        }
        if (wishes != 2 || p.bp_choice >= 0) { continue; }
        const auto [ro, ex] = BothWorldsAa(s, p);
        for (const GameState* g : { &ro, &ex })
        {
            std::set<std::string> got;
            for (const Card& c : g->players[0].hand) { got.insert(c.m_name.str()); }
            CHECK(g->players[0].sideboard.size() == 1);
            CHECK(got.size() == 2);   // two distinct fetched names
        }
        if (++checked >= 3) { break; }
    }
    CHECK(checked > 0);
}

TEST_CASE("Staff of Domination: {5},{T}: draw is offered standalone (no loop needed)")
{
    GameState s = FreshAa();
    PutAa(s, "Staff of Domination");
    for (int k = 0; k < 5; ++k) { PutAa(s, "Forest"); }
    s.m_provider = &AaProv();
    bool standalone = false;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(p, Action::Kind::ActivatePermAbility);
        if (a && a->ability_mode == Action::AbilityMode::TapDraw) { standalone = true; }
    }
    CHECK(standalone);
}

TEST_CASE("Non-lethal opponent Stroke + the loop in one plan is dominated and dropped (the loop-only and Stroke-only plans stay)")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Island");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    s.players[0].life_gained_this_turn = 6;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();
    bool loop_only = false, small_only = false, combined = false;
    const int lx = opponentdeck::ForcedDrawLethalX(s);
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool loop = LoopActionAa(p) != nullptr, small = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.draw_target == 1 && a.chosen_x < lx) { small = true; } }
        if (loop && small) { combined = true; }
        if (loop && !small && CountKindAa(p, Action::Kind::CastFromHand) == 0) { loop_only = true; }
        if (small && !loop) { small_only = true; }
    }
    CHECK_FALSE(combined);
    CHECK(loop_only);
    CHECK(small_only);
}

TEST_CASE("An unreachable loop does nothing: no payment, no tap, no float (scored identical to the plan without it)")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    MutAa(s, alch)->tapped = true;               // tapped, and nothing to pay the first {2}{U} untap with
    AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 6;
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 40);
    s.m_provider = &AaProv();
    GameState t = s;
    CHECK(ApplyUntapLoop(t, 0, kUntapEnchanted, alch, alch) == 0);
    CHECK(t.floating_mana.Total() == 0);
    CHECK(ByNumAa(t, alch)->tapped);
    CHECK(t.players[0].life == s.players[0].life);
}

TEST_CASE("Loop colour: cast Staff off the Alchemist, then the Umbra untap still finds its {U} (both worlds)")
{
    GameState s = FreshAa();
    const int alch = PutAa(s, "Accomplished Alchemist");
    AttachAa(s, "Crab Umbra", alch);
    PutAa(s, "Forest");
    s.players[0].life_gained_this_turn = 6;
    HandAa(s, "Staff of Domination");
    s.m_provider = &AaProv();
    // Any plan that casts the Staff AND activates the Umbra untap once must realise the untap in BOTH worlds:
    // the Alchemist's 6 have to come out blue (or the Forest pays the Staff), never all white.
    int seen = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        bool staff = false; const Action* un = nullptr;
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Staff of Domination") { staff = true; }
            if (a.kind == Action::Kind::ActivateUntap && a.chosen_x == 1) { un = &a; }
        }
        if (!staff || un == nullptr || p.bp_choice >= 0) { continue; }
        ++seen;
        const auto [ro, ex] = BothWorldsAa(s, p);
        CHECK_MESSAGE(!ByNumAa(ro, alch)->tapped, "rollout left the Alchemist tapped");
        CHECK_MESSAGE(!ByNumAa(ex, alch)->tapped, "executor left the Alchemist tapped");
    }
    CHECK(seen > 0);
}

// ---- Greedy-walk branching folds (2026-10-20): the same greedy plan with each fold on and off ----------------
namespace
{
struct GreedyFoldArmsAa
{
    std::int8_t pk, ph;
    GreedyFoldArmsAa(bool kdom, bool host)
        : pk(heurarm::t_arm[heurarm::GREEDY_UNTAP_K_DOM]), ph(heurarm::t_arm[heurarm::GREEDY_AURA_HOST_LATE])
    {
        heurarm::t_arm[heurarm::GREEDY_UNTAP_K_DOM]    = kdom ? 1 : 0;
        heurarm::t_arm[heurarm::GREEDY_AURA_HOST_LATE] = host ? 1 : 0;
    }
    ~GreedyFoldArmsAa()
    {
        heurarm::t_arm[heurarm::GREEDY_UNTAP_K_DOM]    = pk;
        heurarm::t_arm[heurarm::GREEDY_AURA_HOST_LATE] = ph;
    }
};
// Everything the apply worlds read off the greedy's chosen plan.
std::string GreedyPlanTextAa(const TurnSolver::Plan& p)
{
    std::string o = "v" + std::to_string(p.value) + (p.wins_this_turn ? "W" : "") + " land=" + p.land_to_play + ":";
    for (const Action& a : p.actions)
    {
        o += " " + a.card_name.str() + "/k" + std::to_string(static_cast<int>(a.kind)) + "/x" + std::to_string(a.chosen_x)
           + "/s" + std::to_string(a.sac_source_id) + "/v" + std::to_string(a.sac_victim_id)
           + "/t" + std::to_string(a.enchant_target) + "/m" + std::to_string(a.gy_exile_mode)
           + "/a" + std::to_string(static_cast<int>(a.ability_mode));
    }
    return o;
}
TurnSolver::Plan GreedyAa(const GameState& s, bool kdom, bool host)
{
    GreedyFoldArmsAa arms(kdom, host);
    return TurnSolver::Solve(s, true, TurnSolver::GreedyPermit(TurnSolver::GreedySite::HorizonLeaf, 0));
}
}   // namespace

TEST_CASE("Greedy untap-count dominance: the greedy walk picks the same plan with every K or only the top K")
{
    // Boards that put an untapper's (target, K) family in the greedy walk: a Staff on a tapped Alchemist
    // with life gained, a Crab Umbra on it, both, and two Staffs. The dominated K are dropped (the hook
    // counts them) and the chosen plan is byte-for-byte the plan of the unfolded walk.
    long long dropped_total = 0;
    for (int board = 0; board < 6; ++board)
    {
        GameState s = FreshAa();
        s.m_provider = &AaProv();
        const int alch = PutAa(s, "Accomplished Alchemist");
        MutAa(s, alch)->tapped = true;
        s.players[0].life_gained_this_turn = 3 + board;
        for (int k = 0; k < 4 + (board % 3); ++k) { PutAa(s, "Forest"); }
        PutAa(s, "Island");
        if (board != 1) { PutAa(s, "Staff of Domination"); }
        if (board >= 1) { AttachAa(s, "Crab Umbra", alch); }
        if (board >= 4) { PutAa(s, "Staff of Domination"); }
        if (board % 2 == 0) { PutAa(s, "Arbor Elf"); }
        if (board == 5) { HandAa(s, "Nourish"); HandAa(s, "Elvish Harbinger"); }
        const long long d0 = GreedyFoldTestCount(0);
        const TurnSolver::Plan on  = GreedyAa(s, true, false);
        dropped_total += GreedyFoldTestCount(0) - d0;
        const TurnSolver::Plan off = GreedyAa(s, false, false);
        CHECK_MESSAGE(GreedyPlanTextAa(on) == GreedyPlanTextAa(off), "board ", board);
    }
    CHECK(dropped_total > 0);
}

TEST_CASE("Greedy Crab Umbra host collapse: one host in the walk, the re-pointing still picks over every host")
{
    long long dropped_total = 0;
    for (int board = 0; board < 4; ++board)
    {
        GameState s = FreshAa();
        s.m_provider = &AaProv();
        for (int k = 0; k < 5; ++k) { PutAa(s, "Forest"); }
        for (int k = 0; k < 2; ++k) { PutAa(s, "Island"); }
        PutAa(s, "Arbor Elf");
        const int h1 = PutAa(s, "Elvish Harbinger");
        PutAa(s, "Elvish Harbinger", board % 2 == 1);
        const int alch = PutAa(s, "Accomplished Alchemist", board >= 2);
        if (board == 3) { MutAa(s, h1)->tapped = true; MutAa(s, alch)->tapped = true; }
        s.players[0].life_gained_this_turn = board;
        HandAa(s, "Crab Umbra");
        if (board >= 1) { HandAa(s, "Nourish"); }
        const long long d0 = GreedyFoldTestCount(1);
        const TurnSolver::Plan on  = GreedyAa(s, false, true);
        dropped_total += GreedyFoldTestCount(1) - d0;
        const TurnSolver::Plan off = GreedyAa(s, false, false);
        CHECK_MESSAGE(GreedyPlanTextAa(on) == GreedyPlanTextAa(off), "board ", board);
        bool umbra = false;
        for (const Action& a : on.actions) { if (a.card_name.str() == "Crab Umbra") { umbra = true; } }
        CHECK_MESSAGE(umbra, "board ", board, ": the greedy should cast the Umbra here");
    }
    CHECK(dropped_total > 0);
}

TEST_CASE("Late-bound Crab Umbra host (searched walk): the same plan list as walking every host")
{
    // The dedup keeps ONE member per name-keyed class -- the best host key -- so binding that host at plan
    // build must reproduce the unfolded enumeration's list: same plans, same hosts (no key ties on these
    // boards: the hosts differ in tapped / sick / mana-dork state), same order.
    struct Arm
    {
        std::int8_t p;
        explicit Arm(bool on) : p(heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND]) { heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND] = on ? 1 : 0; }
        ~Arm() { heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND] = p; }
    };
    auto text = [](const std::vector<TurnSolver::Plan>& v)
    {
        std::vector<std::string> o;
        for (const TurnSolver::Plan& p : v) { o.push_back(GreedyPlanTextAa(p)); }
        return o;
    };
    // AaProv ranks the Umbra onto the Alchemist (CreatureAuraHostRank), so these boards also pin the late-bound
    // walk's fast path to the provider's tier: it must bind what the full key would.
    long long dropped = 0;
    for (int board = 0; board < 4; ++board)
    {
        GameState s = FreshAa();
        s.m_provider = &AaProv();
        for (int k = 0; k < 5; ++k) { PutAa(s, "Forest"); }
        for (int k = 0; k < 2; ++k) { PutAa(s, "Island"); }
        PutAa(s, "Arbor Elf");
        const int alch = PutAa(s, "Accomplished Alchemist", board == 1);
        if (board >= 2) { MutAa(s, alch)->tapped = true; s.players[0].life_gained_this_turn = 4; }
        PutAa(s, "Galvanic Alchemist");
        HandAa(s, "Crab Umbra");
        HandAa(s, "Elvish Harbinger");                    // a same-turn hand host
        if (board == 3) { HandAa(s, "Crab Umbra"); HandAa(s, "Accomplished Alchemist"); }
        std::vector<TurnSolver::Plan> on, off;
        const long long d0 = AuraLateBindTestCount();
        { Arm a(true);  on  = TurnSolver::EnumerateMainPlans(s, true); }
        dropped += AuraLateBindTestCount() - d0;
        { Arm a(false); off = TurnSolver::EnumerateMainPlans(s, true); }
        CHECK_MESSAGE(text(on) == text(off), "board ", board);
    }
    CHECK(dropped > 0);
}

// ---- THE USER'S LIVING WISH BUCKETS (2026-10-20, MTG_AA_WISH_BUCKETS) ------------------------------------------
// AccomplishedAlchemistProvider::TutorCandidates offers a wish only the sideboard cards of the buckets (Mana,
// Accomplished Alchemist, Lifegain, Untap, Wincon/Draw) that our hand + battlefield lack, in that order;
// Trufflesnout and Eternal Witness never. Under the Tutor unprune gate (human play / MTG_UNPRUNED) the
// full list stands -- these cases expect it whenever the gate is open, so they hold in either process.
namespace
{
const std::vector<std::string> kAaSide = { "Accomplished Alchemist", "Galvanic Alchemist", "Trufflesnout",
                                           "Scholar of Athreos", "Forest", "Island", "Eternal Witness",
                                           "Arbor Elf", "Brindle Boar" };
GameState WishAa()
{
    GameState s = FreshAa();
    HandAa(s, "Living Wish");
    for (const std::string& n : kAaSide) { SideAa(s, n); }
    s.m_provider = &AaProv();
    return s;
}
std::vector<std::string> WishCandsAa(const GameState& s)
{
    return AaProv().TutorCandidates(s, 0, DefAa("Living Wish").params);
}
// The narrowed expectation, or the whole sideboard when the Tutor gate is open.
void ExpectWishAa(const GameState& s, const std::vector<std::string>& want)
{
    const std::vector<std::string> full = AaProv().GenericProvider::TutorCandidates(s, 0, DefAa("Living Wish").params);
    const std::vector<std::string> got = WishCandsAa(s);
    std::string shown;
    for (const std::string& n : got) { shown += (shown.empty() ? "" : ", ") + n; }
    CHECK_MESSAGE(got == (DecisionUnpruned(UnprunedGate::Tutor) ? full : want), "got {", shown, "}");
}
struct WishArmAa
{
    std::int8_t saved;
    explicit WishArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_WISH_BUCKETS])
    { heurarm::t_arm[heurarm::AA_WISH_BUCKETS] = static_cast<std::int8_t>(v); }
    ~WishArmAa() { heurarm::t_arm[heurarm::AA_WISH_BUCKETS] = saved; }
};
// MTG_AA_WISH_WITCH_WIN (USER 2026-10-21, default ON): a held Seedcradle Witch fills Untap AND Wincon/Draw.
struct WishWitchArmAa
{
    std::int8_t saved;
    explicit WishWitchArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_WISH_WITCH_WIN])
    { heurarm::t_arm[heurarm::AA_WISH_WITCH_WIN] = static_cast<std::int8_t>(v); }
    ~WishWitchArmAa() { heurarm::t_arm[heurarm::AA_WISH_WITCH_WIN] = saved; }
};
}   // namespace

TEST_CASE("Wish buckets: nothing held -> every bucket, in the USER's order; never Trufflesnout / Eternal Witness")
{
    const GameState s = WishAa();
    // ONE land (MTG_AA_WISH_ONE_LAND, USER 2026-11-12): no Forest held yet -> the Forest, not the Island.
    ExpectWishAa(s, { "Arbor Elf", "Forest", "Accomplished Alchemist", "Brindle Boar",
                      "Galvanic Alchemist", "Scholar of Athreos" });
}

TEST_CASE("Wish buckets: ALCHEMIST -- offered only while none is in hand or in play")
{
    GameState h = WishAa();
    for (int k = 0; k < 4; ++k) { PutAa(h, "Forest"); }
    HandAa(h, "Nourish"); HandAa(h, "Crab Umbra"); HandAa(h, "Stroke of Genius");
    GameState p = h;
    ExpectWishAa(h, { "Accomplished Alchemist" });           // only the Alchemist is lacking
    HandAa(h, "Accomplished Alchemist");
    ExpectWishAa(h, { "Scholar of Athreos" });               // nothing lacking -> Scholar
    PutAa(p, "Accomplished Alchemist");
    ExpectWishAa(p, { "Scholar of Athreos" });               // in play fills the bucket too
}

TEST_CASE("Wish buckets: held Staff makes missing Alchemist urgent at three mana")
{
    GameState s = WishAa();
    HandAa(s, "Staff of Domination");
    PutAa(s, "Forest"); PutAa(s, "Forest");
    // Two mana (MTG_AA_WISH_ALCH_FIRST_AT2, USER-ADOPTED 2026-11-11): the lacking Alchemist alone leads the mana
    // bucket; Lifegain stays behind it. (Alchemist held at two mana -> the mana bucket leads: the COMBO FIRST case.)
    // One land (two Forests held), and with no land Aura it leads the Elf (MTG_AA_WISH_LAND_FIRST_AT2).
    ExpectWishAa(s, { "Accomplished Alchemist", "Island", "Arbor Elf", "Brindle Boar" });
    PutAa(s, "Forest");
    // Three mana: every lacking combo bucket (Alchemist, then Lifegain) ahead of the mana bucket.
    // At three mana the land leads the Elf (MTG_AA_WISH_LAND_FIRST_AT3), and only one land is offered.
    ExpectWishAa(s, { "Accomplished Alchemist", "Brindle Boar", "Island", "Arbor Elf" });
}

// USER 2026-11-11: the viewer marks the rule's narrowed set as "searched" -- Living Wish and Elvish Harbinger opt in.
TEST_CASE("Wish buckets: the viewer marks the searched set for Living Wish and Elvish Harbinger only")
{
    CHECK(AaProv().TutorMarksSuggested(DefAa("Living Wish").params));
    CHECK(AaProv().TutorMarksSuggested(DefAa("Elvish Harbinger").params));
    CHECK_FALSE(AaProv().TutorMarksSuggested(DefAa("Nourish").params));
}

// another player's viewer report relayed 2026-11-11, AA seed 23742 T2: "Living Wish suggested getting Arbor Elf instead of a combo piece".
// Two Forests + Wild Growth (3 mana), Alchemist and two Staffs in hand: the Boar ranks ahead of the Elf.
TEST_CASE("Wish buckets: COMBO FIRST at three mana -- seed 23742 T2, the Boar ahead of Arbor Elf")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Staff of Domination"); HandAa(s, "Staff of Domination");
    const int f = PutAa(s, "Forest");
    PutAa(s, "Forest");
    AttachAa(s, "Wild Growth", f);
    ExpectWishAa(s, { "Brindle Boar", "Arbor Elf" });
    // Every land TAPPED (the Wish took the last {G}): the Elf would be stranded in hand, so the land comes back and
    // leads at 3 mana (MTG_AA_WISH_STRANDED_ELF, USER 2026-11-12: "an elf stranded in hand is pretty bad. I would
    // rather a land if that can get us to 4 mana next turn.").
    GameState tapped = s;
    for (Permanent& p : tapped.battlefield) { if (p.card.IsLand()) { p.tapped = true; } }
    ExpectWishAa(tapped, { "Brindle Boar", "Island", "Arbor Elf" });
    GameState two = WishAa();                            // two mana: the mana bucket still leads, the land first
    HandAa(two, "Accomplished Alchemist"); HandAa(two, "Staff of Domination");
    PutAa(two, "Forest"); PutAa(two, "Forest");
    ExpectWishAa(two, { "Island", "Arbor Elf", "Brindle Boar" });
}

// another player's viewer report relayed 2026-11-11, AA seed 23742 T5: "suggested getting Scholar of Atheros instead of Galvanic Alchemist".
// Staff of Domination's untap loop ({3} + its own {1}) is mana-neutral at X = 4 (Brindle Boar), so it does not
// fill Untap there; Galvanic Alchemist's {2}{U} nets +1. With 6 life (Nourish) the Staff nets and Scholar stands.
TEST_CASE("Wish buckets: a mana-neutral Staff loop leaves Untap lacking -- seed 23742 T5, Galvanic not Scholar")
{
    GameState s = WishAa();
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    PutAa(s, "Accomplished Alchemist");
    HandAa(s, "Staff of Domination");
    GameState boar = s;
    PutAa(boar, "Brindle Boar");
    ExpectWishAa(boar, { "Galvanic Alchemist" });
    GameState umbra = boar;                              // Crab Umbra's {2}{U} nets at 4: Untap filled
    HandAa(umbra, "Crab Umbra");
    ExpectWishAa(umbra, { "Scholar of Athreos" });
    GameState nour = s;
    HandAa(nour, "Nourish");                             // 6 life: the Staff's 4-mana loop nets +2
    ExpectWishAa(nour, { "Scholar of Athreos" });
    GameState wea = s;                                   // USER 2026-11-11: "At 5 mana Staff + Weather does the
    HandAa(wea, "Weather the Storm");                    // trick" -- Weather at storm 1 gains 6
    ExpectWishAa(wea, { "Scholar of Athreos" });
}

TEST_CASE("Wish buckets: MANA -- < 4 projected mana; hand lands count; Island only without a blue source")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    // 3 mana (Utopia Sprawl in hand is not counted as mana; it IS a blue source) -> Forest + Elf, no Island. At 3
    // mana the land leads the Elf (MTG_AA_WISH_LAND_FIRST_AT3, USER 2026-11-12).
    GameState sprawl = s;
    HandAa(sprawl, "Utopia Sprawl");
    ExpectWishAa(sprawl, { "Forest", "Arbor Elf" });
    // 3 mana, no blue source -> ONE land (MTG_AA_WISH_ONE_LAND); with two Forests already held it is the Island
    // (USER 2026-11-12: "We need at least 2 forests the way I see it. After that you can freely pick the Island").
    ExpectWishAa(s, { "Island", "Arbor Elf" });
    // One Forest held -> the one land is the Forest.
    GameState nb = WishAa();
    HandAa(nb, "Accomplished Alchemist"); HandAa(nb, "Nourish"); HandAa(nb, "Staff of Domination");
    PutAa(nb, "Forest");
    ExpectWishAa(nb, { "Arbor Elf", "Forest" });
    // Two Forests in play + a Forest in HAND (3 projected mana), drop unused: the held land drops now, the wished
    // one next turn -> the land still leads (USER 2026-11-12: "A wished land beats the elf handily when it can be
    // dropped for free this turn or next turn.").
    GameState hl3 = WishAa();
    HandAa(hl3, "Accomplished Alchemist"); HandAa(hl3, "Nourish"); HandAa(hl3, "Staff of Domination");
    HandAa(hl3, "Forest");
    PutAa(hl3, "Forest"); PutAa(hl3, "Forest");
    hl3.players[0].lands_played_this_turn = 0;           // FreshAa spends the drop; this case needs it open
    ExpectWishAa(hl3, { "Island", "Arbor Elf" });
    // ... drop already used this turn: the held land takes next turn's drop, the wished one would wait -> the Elf.
    GameState used = hl3;
    used.players[0].lands_played_this_turn = 1;
    ExpectWishAa(used, { "Arbor Elf", "Island" });
    // An Island in play is a blue source (and the 4th mana) -> not lacking.
    GameState isl = s;
    PutAa(isl, "Island");
    ExpectWishAa(isl, { "Scholar of Athreos" });
    // A land in HAND is the 4th mana.
    GameState hl = s;
    HandAa(hl, "Forest");
    ExpectWishAa(hl, { "Scholar of Athreos" });
    // A dork in play is the 4th mana.
    GameState dk = s;
    PutAa(dk, "Elvish Harbinger");
    ExpectWishAa(dk, { "Scholar of Athreos" });
}

TEST_CASE("Wish buckets: MANA -- Arbor Elf ALONE when it re-taps a land-Aura Forest for more than one mana")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    const int f = PutAa(s, "Forest");
    PutAa(s, "Forest");
    AttachAa(s, "Wild Growth", f);                       // 3 mana, and the Elf would make 2
    ExpectWishAa(s, { "Arbor Elf" });
    // The Elf already fetched: a land comes back -- ONE land (MTG_AA_WISH_ONE_LAND), and with two Forests held it is
    // the Island (USER 2026-11-12: "We need at least 2 forests ... After that you can freely pick the Island").
    GameState gone = s;
    auto& sb = gone.players[0].sideboard;
    sb.erase(std::remove_if(sb.begin(), sb.end(), [](const Card& c) { return c.m_name.str() == "Arbor Elf"; }), sb.end());
    ExpectWishAa(gone, { "Island" });
}

// USER 2026-11-12 (MTG_AA_WISH_LAND_FIRST_AT2): "Land before Arbor Elf makes sense at 2 if we don't have a land
// enchantment. Presumably we have no land for next turn, so it would be best to have a land."
TEST_CASE("Wish buckets: MANA at two -- the land leads the Elf unless a land Aura is held")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    GameState plain = s;
    PutAa(plain, "Forest"); PutAa(plain, "Forest");
    ExpectWishAa(plain, { "Island", "Arbor Elf" });
    GameState aura = s;                                  // a Wild Growth Forest: 2 mana, the Elf re-taps it for 2
    const int f = PutAa(aura, "Forest");
    AttachAa(aura, "Wild Growth", f);
    ExpectWishAa(aura, { "Arbor Elf" });                 // "the elf preferred"
    GameState stranded = aura;                           // ... no {G} left for it: a land comes back, behind the Elf
    for (Permanent& p : stranded.battlefield) { if (p.card.IsLand()) { p.tapped = true; } }
    ExpectWishAa(stranded, { "Arbor Elf", "Forest" });
}

TEST_CASE("Wish buckets: LIFEGAIN -- Brindle Boar only with no lifegain held; the Staff's gain-1 is not lifegain")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectWishAa(s, { "Brindle Boar" });
    GameState st = s;
    PutAa(st, "Staff of Domination");                    // untap + draw, but not lifegain for this test
    ExpectWishAa(st, { "Brindle Boar" });
    for (const char* g : { "Nourish", "Feed the Clan", "Weather the Storm", "Trufflesnout" })
    {
        GameState h = s;
        HandAa(h, g);
        ExpectWishAa(h, { "Scholar of Athreos" });
    }
    GameState bp = s;
    PutAa(bp, "Brindle Boar");                           // an unspent Boar in play is held lifegain
    ExpectWishAa(bp, { "Scholar of Athreos" });
}

TEST_CASE("Wish buckets: UNTAP -- Galvanic only with no Crab Umbra / Staff / Galvanic held")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectWishAa(s, { "Galvanic Alchemist" });
    for (const char* u : { "Crab Umbra", "Staff of Domination", "Galvanic Alchemist" })
    {
        GameState h = s;
        HandAa(h, u);
        ExpectWishAa(h, { "Scholar of Athreos" });
    }
}

TEST_CASE("Wish buckets: Staff of Domination fills BOTH Untap and Wincon/Draw")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectWishAa(s, { "Galvanic Alchemist", "Scholar of Athreos" });
    GameState st = s;
    HandAa(st, "Staff of Domination");
    ExpectWishAa(st, { "Scholar of Athreos" });          // nothing lacking -> Scholar ("need nothing else")
    GameState sp = s;
    PutAa(sp, "Staff of Domination");
    ExpectWishAa(sp, { "Scholar of Athreos" });
}

TEST_CASE("Wish buckets: Seedcradle Witch fills Untap whatever the held lifegain -- the 4 life rule is gone (USER 2026-10-21)")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Stroke of Genius"); HandAa(s, "Seedcradle Witch");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    GameState big = s;
    HandAa(big, "Nourish");                              // 6
    GameState boar = s;
    HandAa(boar, "Brindle Boar");                        // 4: the Witch's untap is mana-neutral, but pumps +3/+3
    GameState two = boar;
    HandAa(two, "Weather the Storm");                    // 4 + 3 = 7
    {
        WishWitchArmAa on(1);                            // the USER's reading: the Witch untaps at any gain
        ExpectWishAa(big, { "Scholar of Athreos" });
        ExpectWishAa(boar, { "Scholar of Athreos" });    // no Galvanic beside a Witch, even on a Boar's 4
        ExpectWishAa(two, { "Scholar of Athreos" });
    }
    {
        WishWitchArmAa off(0);                           // =0: the 2026-10-20 reading (the 4 life rule)
        ExpectWishAa(big, { "Scholar of Athreos" });     // 6 >= 5: the Witch loops -> no Galvanic
        ExpectWishAa(boar, { "Galvanic Alchemist" });    // 4 < 5: only a Boar -> Galvanic allowed
        ExpectWishAa(two, { "Scholar of Athreos" });     // 7 >= 5 -> the Witch counts again
    }
    ExpectWishAa(boar, { "Scholar of Athreos" });        // the default is the USER's reading
}

TEST_CASE("Wish buckets: a held Seedcradle Witch (hand or battlefield) fills Wincon/Draw (USER 2026-10-21)")
{
    GameState s = WishAa();
    HandAa(s, "Nourish"); HandAa(s, "Crab Umbra");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectWishAa(s, { "Accomplished Alchemist", "Scholar of Athreos" });
    GameState h = s;
    HandAa(h, "Seedcradle Witch");
    GameState p = s;
    PutAa(p, "Seedcradle Witch");
    {
        WishWitchArmAa on(1);
        ExpectWishAa(h, { "Accomplished Alchemist" });   // Wincon held: no Scholar while a bucket is lacking
        ExpectWishAa(p, { "Accomplished Alchemist" });
        GameState n = h;
        HandAa(n, "Accomplished Alchemist");
        ExpectWishAa(n, { "Scholar of Athreos" });       // nothing lacking -> Scholar ("if we need nothing else")
    }
    {
        WishWitchArmAa off(0);                           // =0: the Witch is not a wincon
        ExpectWishAa(h, { "Accomplished Alchemist", "Scholar of Athreos" });
        ExpectWishAa(p, { "Accomplished Alchemist", "Scholar of Athreos" });
    }
    ExpectWishAa(h, { "Accomplished Alchemist" });       // default ON
}

TEST_CASE("Wish buckets: ONE Seedcradle Witch fills BOTH Untap and Wincon/Draw (\"it can fit in both buckets\")")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Seedcradle Witch");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    { WishWitchArmAa on(1); ExpectWishAa(s, { "Brindle Boar" }); }   // only Lifegain is lacking
    // =0: no lifegain held (0 < 5), so the Witch fills neither -> Untap and Wincon are lacking as well.
    { WishWitchArmAa off(0); ExpectWishAa(s, { "Brindle Boar", "Galvanic Alchemist", "Scholar of Athreos" }); }
}

TEST_CASE("Wish buckets: WINCON -- Scholar only with no Stroke / Staff / Scholar held, or with nothing else lacking")
{
    GameState s = WishAa();
    HandAa(s, "Nourish"); HandAa(s, "Crab Umbra");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectWishAa(s, { "Accomplished Alchemist", "Scholar of Athreos" });
    GameState st = s;
    HandAa(st, "Stroke of Genius");
    ExpectWishAa(st, { "Accomplished Alchemist" });      // a lacking bucket elsewhere: no Scholar
    GameState sc = s;
    HandAa(sc, "Scholar of Athreos");
    ExpectWishAa(sc, { "Accomplished Alchemist" });
}

TEST_CASE("Wish buckets: nothing admitted -> the whole legal list (a wish is never made unfetchable)")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    auto& sb = s.players[0].sideboard;
    sb.erase(std::remove_if(sb.begin(), sb.end(), [](const Card& c) { return c.m_name.str() == "Scholar of Athreos"; }), sb.end());
    std::vector<std::string> rest;
    for (const std::string& n : kAaSide) { if (n != "Scholar of Athreos") { rest.push_back(n); } }
    CHECK(WishCandsAa(s) == rest);
}

namespace
{
struct HarbArmAa
{
    std::int8_t saved;
    explicit HarbArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_HARBINGER_BUCKETS])
    { heurarm::t_arm[heurarm::AA_HARBINGER_BUCKETS] = static_cast<std::int8_t>(v); }
    ~HarbArmAa() { heurarm::t_arm[heurarm::AA_HARBINGER_BUCKETS] = saved; }
};
}   // namespace

TEST_CASE("Wish buckets: =0 restores every name; a non-wish tutor is untouched")
{
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist");
    {
        WishArmAa off(0);
        CHECK(WishCandsAa(s) == kAaSide);
    }
    {
        WishArmAa on(1);
        // Elvish Harbinger's library Elf tutor is not a wish: the generic list (its own rule pinned off).
        HarbArmAa hoff(0);
        GameState h = FreshAa();
        LibAa(h, "Accomplished Alchemist"); LibAa(h, "Arbor Elf");
        h.m_provider = &AaProv();
        const CardParams& hp = DefAa("Elvish Harbinger").params;
        CHECK(AaProv().TutorCandidates(h, 0, hp) == AaProv().GenericProvider::TutorCandidates(h, 0, hp));
    }
}

TEST_CASE("Wish buckets: human play / the Tutor unprune gate keeps the whole list, the rule's pick ranked first")
{
    // MTG_HUMAN_PLAY / MTG_UNPRUNED are process-static, so this case asserts the gate's contract in
    // whichever process runs it (run it once under MTG_UNPRUNE=tutor to exercise the open branch).
    GameState s = WishAa();
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    if (DecisionUnpruned(UnprunedGate::Tutor)) { CHECK(WishCandsAa(s) == kAaSide); }
    else { CHECK(WishCandsAa(s) == std::vector<std::string>{ "Scholar of Athreos" }); }
}

TEST_CASE("Wish buckets, PROPOSED amendments (default OFF): blue as its own need; Trufflesnout beside the Boar")
{
    struct Arm2
    {
        std::int8_t b, t;
        Arm2(int blue, int truf) : b(heurarm::t_arm[heurarm::AA_WISH_BLUE]), t(heurarm::t_arm[heurarm::AA_WISH_TRUFFLE])
        { heurarm::t_arm[heurarm::AA_WISH_BLUE] = static_cast<std::int8_t>(blue);
          heurarm::t_arm[heurarm::AA_WISH_TRUFFLE] = static_cast<std::int8_t>(truf); }
        ~Arm2() { heurarm::t_arm[heurarm::AA_WISH_BLUE] = b; heurarm::t_arm[heurarm::AA_WISH_TRUFFLE] = t; }
    };
    // 4 mana (not short), Stroke in hand needs {U}, no blue source: the USER's rule offers no land.
    GameState s = WishAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Nourish"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    { Arm2 a(0, 0); ExpectWishAa(s, { "Scholar of Athreos" }); }
    { Arm2 a(1, 0); ExpectWishAa(s, { "Island", "Scholar of Athreos" }); }
    // A dork in HAND is not a firm blue source under the amendment; a blue land in hand is.
    GameState h = s;
    HandAa(h, "Elvish Harbinger");
    { Arm2 a(1, 0); ExpectWishAa(h, { "Island", "Scholar of Athreos" }); }
    GameState sp = s;
    HandAa(sp, "Utopia Sprawl");
    { Arm2 a(1, 0); ExpectWishAa(sp, { "Scholar of Athreos" }); }
    // Trufflesnout joins the Boar only while lifegain is lacking.
    GameState g = WishAa();
    HandAa(g, "Accomplished Alchemist"); HandAa(g, "Crab Umbra"); HandAa(g, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(g, "Forest"); }
    PutAa(g, "Island");
    { Arm2 a(0, 0); ExpectWishAa(g, { "Brindle Boar" }); }
    { Arm2 a(0, 1); ExpectWishAa(g, { "Trufflesnout", "Brindle Boar" }); }
}

// ---- THE USER'S ELVISH HARBINGER RULE (2026-10-20, MTG_AA_HARBINGER_BUCKETS) ---------------------------------
// The ETB Elf tutor: Accomplished Alchemist alone while none is held; else Seedcradle (Untap lacking), Ezuri
// (Wincon lacking), Arbor Elf (Mana lacking); never Harbinger; fallback {Seedcradle, Ezuri, Arbor} in the
// library, then {} (the decline). The Tutor unprune gate (human play / MTG_UNPRUNED) keeps the library list.
namespace
{
GameState HarbAa(bool alch_in_lib = true)
{
    GameState s = FreshAa();
    for (const char* n : { "Elvish Harbinger", "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }) { LibAa(s, n); }
    if (alch_in_lib) { LibAa(s, "Accomplished Alchemist"); }
    s.m_provider = &AaProv();
    return s;
}
std::vector<std::string> HarbCandsAa(const GameState& s)
{
    return AaProv().TutorCandidates(s, 0, DefAa("Elvish Harbinger").params);
}
void ExpectHarbAa(const GameState& s, const std::vector<std::string>& want)
{
    const std::vector<std::string> full =
        AaProv().GenericProvider::TutorCandidates(s, 0, DefAa("Elvish Harbinger").params);
    CHECK(HarbCandsAa(s) == (DecisionUnpruned(UnprunedGate::Tutor) ? full : want));
}
// MTG_AA_HARB_WITCH_WIN (USER 2026-10-21, default ON): the Witch is a win condition too.
struct HarbWitchArmAa
{
    std::int8_t saved;
    explicit HarbWitchArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN])
    { heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN] = static_cast<std::int8_t>(v); }
    ~HarbWitchArmAa() { heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN] = saved; }
};
}   // namespace

TEST_CASE("Harbinger rule: no Alchemist held and one in the library -> the Alchemist alone")
{
    HarbArmAa on(1);
    ExpectHarbAa(HarbAa(), { "Accomplished Alchemist" });
    GameState s = HarbAa();                                  // the other buckets full: still the auto-pick
    HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectHarbAa(s, { "Accomplished Alchemist" });
}

TEST_CASE("Harbinger rule: Alchemist held -> the missing pieces in the USER's order; never another Harbinger")
{
    HarbArmAa on(1);
    GameState h = HarbAa();
    HandAa(h, "Accomplished Alchemist");
    ExpectHarbAa(h, { "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" });   // everything lacking
    GameState p = HarbAa();
    PutAa(p, "Accomplished Alchemist");                      // in play fills the bucket too
    for (int k = 0; k < 4; ++k) { PutAa(p, "Forest"); }
    ExpectHarbAa(p, { "Seedcradle Witch", "Ezuri, Renegade Leader" });   // 4 mana: no Arbor Elf
    if (!DecisionUnpruned(UnprunedGate::Tutor)) { for (const std::string& n : HarbCandsAa(p)) { CHECK(n != "Elvish Harbinger"); } }
}

TEST_CASE("Harbinger rule: UNTAP -- Seedcradle only with no Crab Umbra / Staff / Galvanic / Witch held")
{
    HarbArmAa on(1);
    GameState s = HarbAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectHarbAa(s, { "Seedcradle Witch" });
    for (const char* u : { "Crab Umbra", "Staff of Domination", "Galvanic Alchemist", "Seedcradle Witch" })
    {
        GameState h = s;
        HandAa(h, u);
        // Nothing lacking: the fallback, the Witch after Ezuri (the weakest wincon, USER 2026-10-21).
        ExpectHarbAa(h, { "Ezuri, Renegade Leader", "Seedcradle Witch", "Arbor Elf" });
        HarbWitchArmAa off(0);                               // =0: the 2026-10-20 order
        ExpectHarbAa(h, { "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" });
    }
}

TEST_CASE("Harbinger rule: WINCON -- Ezuri, then the Witch, only with no Stroke / Staff / Scholar / Ezuri / Witch held")
{
    HarbArmAa on(1);
    GameState s = HarbAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Crab Umbra");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectHarbAa(s, { "Ezuri, Renegade Leader", "Seedcradle Witch" });
    { HarbWitchArmAa off(0); ExpectHarbAa(s, { "Ezuri, Renegade Leader" }); }   // =0: Ezuri alone
    for (const char* w : { "Stroke of Genius", "Staff of Domination", "Scholar of Athreos", "Ezuri, Renegade Leader",
                           "Seedcradle Witch" })
    {
        GameState h = s;
        PutAa(h, w);
        ExpectHarbAa(h, { "Ezuri, Renegade Leader", "Seedcradle Witch", "Arbor Elf" });   // nothing lacking: fallback
    }
}

TEST_CASE("Harbinger rule: Seedcradle Witch is a win condition (USER 2026-10-21) -- FIRST when it fills both, LAST among wincons otherwise")
{
    HarbArmAa on(1);
    // Untap AND Wincon lacking: one Witch fills both buckets -> first, ahead of Ezuri (the same under =0, where the
    // Witch was first as the untapper).
    GameState b = HarbAa();
    PutAa(b, "Accomplished Alchemist");
    for (int k = 0; k < 4; ++k) { PutAa(b, "Forest"); }
    ExpectHarbAa(b, { "Seedcradle Witch", "Ezuri, Renegade Leader" });
    { HarbWitchArmAa off(0); ExpectHarbAa(b, { "Seedcradle Witch", "Ezuri, Renegade Leader" }); }
    // Only Wincon lacking (Crab Umbra held): Ezuri first, the Witch LAST ("much worse than the actual win-cons").
    GameState w = b;
    HandAa(w, "Crab Umbra");
    ExpectHarbAa(w, { "Ezuri, Renegade Leader", "Seedcradle Witch" });
    { HarbWitchArmAa off(0); ExpectHarbAa(w, { "Ezuri, Renegade Leader" }); }
    // Only Untap lacking (Stroke held): the Witch, the only untapper an Elf tutor reaches.
    GameState u = b;
    HandAa(u, "Stroke of Genius");
    ExpectHarbAa(u, { "Seedcradle Witch" });
    // A HELD Witch fills both, so Ezuri is no longer wanted for Wincon. The deck plays one Witch, so none is left in
    // the library here.
    for (const bool in_play : { false, true })
    {
        GameState h = FreshAa();
        LibAa(h, "Elvish Harbinger"); LibAa(h, "Ezuri, Renegade Leader"); LibAa(h, "Arbor Elf");
        LibAa(h, "Accomplished Alchemist");
        h.m_provider = &AaProv();
        HandAa(h, "Accomplished Alchemist");
        if (in_play) { PutAa(h, "Seedcradle Witch"); } else { HandAa(h, "Seedcradle Witch"); }
        for (int k = 0; k < 3; ++k) { PutAa(h, "Forest"); }  // 3 mana (the Witch is no dork) -> Mana lacking
        ExpectHarbAa(h, { "Arbor Elf" });
        { HarbWitchArmAa off(0); ExpectHarbAa(h, { "Ezuri, Renegade Leader", "Arbor Elf" }); }
        GameState h4 = h;
        PutAa(h4, "Forest");                                 // 4 mana: nothing lacking -> the fallback, Ezuri first
        ExpectHarbAa(h4, { "Ezuri, Renegade Leader", "Arbor Elf" });
        { HarbWitchArmAa off(0); ExpectHarbAa(h4, { "Ezuri, Renegade Leader" }); }
    }
}

TEST_CASE("Harbinger rule: MANA -- Arbor Elf only below 4 projected mana")
{
    HarbArmAa on(1);
    GameState s = HarbAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Crab Umbra"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    ExpectHarbAa(s, { "Arbor Elf" });
    PutAa(s, "Elvish Harbinger");                            // the entering Harbinger itself is the 4th mana
    ExpectHarbAa(s, { "Ezuri, Renegade Leader", "Seedcradle Witch", "Arbor Elf" });
}

TEST_CASE("Harbinger rule: fallback -- lacking pieces absent from the library; then the decline only")
{
    HarbArmAa on(1);
    // Untap lacking, but no Witch in the library -> the remaining {Ezuri, Arbor Elf}, never Harbinger.
    GameState s = FreshAa();
    LibAa(s, "Elvish Harbinger"); LibAa(s, "Ezuri, Renegade Leader"); LibAa(s, "Arbor Elf");
    s.m_provider = &AaProv();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Stroke of Genius");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    ExpectHarbAa(s, { "Ezuri, Renegade Leader", "Arbor Elf" });
    // Only Harbinger (+ a second Alchemist while one is held) left -> {}: PerformTutor fetches nothing.
    GameState d = FreshAa();
    LibAa(d, "Elvish Harbinger"); LibAa(d, "Accomplished Alchemist");
    d.m_provider = &AaProv();
    HandAa(d, "Accomplished Alchemist");
    ExpectHarbAa(d, {});
    // No Alchemist anywhere: the union as usual.
    GameState n = HarbAa(/*alch_in_lib=*/false);
    ExpectHarbAa(n, { "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" });
}

TEST_CASE("Harbinger rule: =0 restores the generic library list; the wish is untouched")
{
    GameState s = HarbAa();
    {
        HarbArmAa off(0);
        CHECK(HarbCandsAa(s) == AaProv().GenericProvider::TutorCandidates(s, 0, DefAa("Elvish Harbinger").params));
    }
    GameState w = WishAa();
    std::vector<std::string> a, b;
    { HarbArmAa off(0); a = WishCandsAa(w); }
    { HarbArmAa on(1);  b = WishCandsAa(w); }
    CHECK(a == b);
}

TEST_CASE("Harbinger rule: human play / the Tutor unprune gate keeps the whole library list")
{
    HarbArmAa on(1);
    const GameState s = HarbAa();
    if (DecisionUnpruned(UnprunedGate::Tutor))
    { CHECK(HarbCandsAa(s) == AaProv().GenericProvider::TutorCandidates(s, 0, DefAa("Elvish Harbinger").params)); }
    else { CHECK(HarbCandsAa(s) == std::vector<std::string>{ "Accomplished Alchemist" }); }
}

TEST_CASE("Harbinger rule: the searched plans fetch only the rule's pick, and the decline survives")
{
    HarbArmAa on(1);
    GameState s = HarbAa();
    for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Elvish Harbinger");
    std::set<std::string> tops;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        if (!CastsOnlyAa(p, "Elvish Harbinger")) { continue; }
        GameState t = s;
        TurnSolver::ApplyPlan(t, p, /*is_pre_combat=*/true);
        REQUIRE_FALSE(t.players[0].library.empty());
        tops.insert(t.players[0].library.front().m_name.str());
    }
    if (DecisionUnpruned(UnprunedGate::Tutor)) { CHECK(tops.count("Ezuri, Renegade Leader") == 1); }
    else { CHECK(tops == std::set<std::string>{ "Accomplished Alchemist", "Forest" }); }
}
// ---- THE USER'S CLEANUP-DISCARD BUCKETS (2026-10-20, MTG_AA_BUCKET_DISCARD) ------------------------------------
// "You keep the best of each bucket and lands etc. for the rest. Living Wish can fill any gaps and Staff can fill
// both." AccomplishedAlchemistProvider::CleanupDiscardShedOrder: the best hand card of each bucket (Alchemist,
// Lifegain, Untap, Wincon/Draw) the battlefield has not filled, one Living Wish per remaining gap, mana for the
// rest; spare bucket cards and spare Wishes shed first, then the lowest mana card.
namespace
{
struct DiscArmAa
{
    std::int8_t b, f;
    DiscArmAa(int on, int fan) : b(heurarm::t_arm[heurarm::AA_BUCKET_DISCARD]), f(heurarm::t_arm[heurarm::AA_DISCARD_FAN])
    { heurarm::t_arm[heurarm::AA_BUCKET_DISCARD] = static_cast<std::int8_t>(on);
      heurarm::t_arm[heurarm::AA_DISCARD_FAN] = static_cast<std::int8_t>(fan); }
    ~DiscArmAa() { heurarm::t_arm[heurarm::AA_BUCKET_DISCARD] = b; heurarm::t_arm[heurarm::AA_DISCARD_FAN] = f; }
};
GameState DiscAa(const std::vector<std::string>& hand)
{
    GameState s = FreshAa();
    s.players[0].hand.clear();
    for (const std::string& n : hand) { HandAa(s, n); }
    s.m_provider = &AaProv();
    return s;
}
// The rule's shed order as names (most expendable first).
std::vector<std::string> ShedNamesAa(const GameState& s)
{
    DiscArmAa on(1, -1);
    std::vector<std::string> out;
    for (int i : AaProv().CleanupDiscardShedOrder(s, nullptr)) { out.push_back(s.players[0].hand[static_cast<std::size_t>(i)].m_name.str()); }
    return out;
}
std::string ShedOneAa(const GameState& s)
{
    DiscArmAa on(1, 0);
    const std::vector<int> c = AaProv().CleanupDiscardCandidates(s, nullptr);
    REQUIRE(c.size() == 1);
    return s.players[0].hand[static_cast<std::size_t>(c[0])].m_name.str();
}
// MTG_AA_DISCARD_MANA_CAP (USER 2026-10-21, default ON): mana counts up to 6; then a second real wincon / untapper.
struct DiscManaArmAa
{
    std::int8_t saved;
    explicit DiscManaArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_DISCARD_MANA_CAP])
    { heurarm::t_arm[heurarm::AA_DISCARD_MANA_CAP] = static_cast<std::int8_t>(v); }
    ~DiscManaArmAa() { heurarm::t_arm[heurarm::AA_DISCARD_MANA_CAP] = saved; }
};
// MTG_AA_DISCARD_WITCH_WIN (USER 2026-10-21, default ON): the Witch is in Untap AND Wincon/Draw, last in Wincon.
struct DiscWitchArmAa
{
    std::int8_t saved;
    explicit DiscWitchArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_DISCARD_WITCH_WIN])
    { heurarm::t_arm[heurarm::AA_DISCARD_WITCH_WIN] = static_cast<std::int8_t>(v); }
    ~DiscWitchArmAa() { heurarm::t_arm[heurarm::AA_DISCARD_WITCH_WIN] = saved; }
};
}   // namespace

TEST_CASE("Discard buckets: the best of each bucket is kept; the spare in a filled bucket sheds first, ONE index")
{
    // Untap: Crab Umbra > Staff; Wincon: Stroke > Staff -> the Staff is the best of neither, a spare.
    const GameState s = DiscAa({ "Accomplished Alchemist", "Nourish", "Staff of Domination", "Crab Umbra",
                                 "Stroke of Genius", "Forest", "Forest", "Forest" });
    CHECK(ShedOneAa(s) == "Staff of Domination");
    // Lifegain: Nourish > Feed the Clan > Weather the Storm; the worst spare first.
    const GameState g = DiscAa({ "Accomplished Alchemist", "Feed the Clan", "Weather the Storm", "Nourish",
                                 "Crab Umbra", "Stroke of Genius", "Forest", "Forest" });
    const std::vector<std::string> o = ShedNamesAa(g);
    CHECK(o[0] == "Weather the Storm");
    CHECK(o[1] == "Feed the Clan");
    CHECK(o[2] == "Forest");                                  // then the lowest mana card
    CHECK(o.back() == "Accomplished Alchemist");              // the kept bucket cards go last
    // Untap order: Galvanic > Seedcradle Witch; Wincon: Scholar > Ezuri.
    const GameState u = DiscAa({ "Seedcradle Witch", "Galvanic Alchemist", "Ezuri, Renegade Leader",
                                 "Scholar of Athreos", "Forest" });
    std::vector<std::string> ou = ShedNamesAa(u);
    CHECK(ou[0] == "Seedcradle Witch");                       // mana cap: Ezuri is the second (real) wincon
    CHECK(ou[1] == "Ezuri, Renegade Leader");
    DiscManaArmAa off(0);
    ou = ShedNamesAa(u);
    CHECK(ou[0] == "Ezuri, Renegade Leader");                 // =0: rank 3 spares, Wincon before Untap
    CHECK(ou[1] == "Seedcradle Witch");
}

TEST_CASE("Discard buckets: Staff of Domination in hand fills BOTH Untap and Wincon/Draw")
{
    // No Umbra, no Stroke: the Staff is both buckets' best, so Galvanic and Scholar are spares and no gap
    // is left for the Wish.
    const GameState s = DiscAa({ "Accomplished Alchemist", "Nourish", "Staff of Domination", "Galvanic Alchemist",
                                 "Scholar of Athreos", "Living Wish", "Forest", "Forest", "Forest" });
    std::vector<std::string> o = ShedNamesAa(s);
    CHECK(o[0] == "Living Wish");                             // no gap -> the Wish is a spare
    CHECK(o[1] == "Scholar of Athreos");                      // the second wincon and untapper (equal rank: Wincon first)
    CHECK(o[2] == "Galvanic Alchemist");
    CHECK(o[3] == "Forest");
    DiscManaArmAa off(0);
    o = ShedNamesAa(s);
    CHECK(o[0] == "Scholar of Athreos");                      // =0: rank 2 spare (Wincon) before Galvanic (Untap)
    CHECK(o[1] == "Galvanic Alchemist");
    CHECK(o[2] == "Living Wish");
    CHECK(o[3] == "Forest");
}

TEST_CASE("Discard buckets: a Living Wish fills one empty bucket each; Wishes past the gaps are spares")
{
    // Untap and Wincon empty -> both Wishes kept; the shed is a land.
    const GameState two = DiscAa({ "Accomplished Alchemist", "Nourish", "Living Wish", "Living Wish",
                                   "Forest", "Forest", "Forest", "Forest" });
    CHECK(ShedOneAa(two) == "Forest");
    // Only Untap empty -> one Wish kept, the other shed before any land.
    const GameState one = DiscAa({ "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Living Wish",
                                   "Living Wish", "Forest", "Forest", "Forest" });
    const std::vector<std::string> o = ShedNamesAa(one);
    CHECK(o[0] == "Living Wish");
    CHECK(o[1] == "Forest");
    CHECK(std::count(o.end() - 4, o.end(), std::string("Living Wish")) == 1);   // the gap-filler is kept
}

TEST_CASE("Discard buckets: net of board -- a bucket filled on the battlefield owes no hand card")
{
    // An Alchemist in play: the hand's Alchemist is a spare.
    GameState a = DiscAa({ "Accomplished Alchemist", "Nourish", "Crab Umbra", "Stroke of Genius",
                           "Forest", "Forest", "Forest", "Forest" });
    PutAa(a, "Accomplished Alchemist");
    CHECK(ShedOneAa(a) == "Accomplished Alchemist");
    // A Staff in play fills Untap AND Wincon: the Umbra and the Stroke are spares.
    GameState st = DiscAa({ "Accomplished Alchemist", "Nourish", "Crab Umbra", "Stroke of Genius",
                            "Forest", "Forest", "Forest", "Forest" });
    PutAa(st, "Staff of Domination");
    std::vector<std::string> o = ShedNamesAa(st);
    CHECK(((o[0] == "Crab Umbra" && o[1] == "Stroke of Genius") || (o[0] == "Stroke of Genius" && o[1] == "Crab Umbra")));
    // A Seedcradle Witch in play fills Untap AND Wincon/Draw (USER 2026-10-21, like a Staff); a Brindle Boar in play
    // fills Lifegain. So the Stroke, the Umbra and the Nourish are all spares (equal rank 0: Wincon, Untap, Lifegain).
    GameState w = DiscAa({ "Accomplished Alchemist", "Nourish", "Crab Umbra", "Stroke of Genius", "Forest" });
    PutAa(w, "Seedcradle Witch"); PutAa(w, "Brindle Boar");
    o = ShedNamesAa(w);
    CHECK(o[0] == "Nourish");                                 // the mana cap keeps a second real wincon / untapper
    CHECK(o[1] == "Stroke of Genius");                        // over the other spares
    CHECK(o[2] == "Crab Umbra");
    {
        DiscManaArmAa cap_off(0);
        o = ShedNamesAa(w);
        CHECK(o[0] == "Stroke of Genius");
        CHECK(o[1] == "Crab Umbra");
        CHECK(o[2] == "Nourish");
        DiscWitchArmAa off(0);                                // and =0: the Witch in play fills Untap only
        o = ShedNamesAa(w);
        CHECK(o[0] == "Crab Umbra");
        CHECK(o[1] == "Nourish");
    }
    // ... and with the Untap bucket filled by the board, a lone Wish has one fewer gap to fill.
    GameState g = DiscAa({ "Accomplished Alchemist", "Nourish", "Living Wish", "Forest", "Forest" });
    PutAa(g, "Crab Umbra");
    CHECK(ShedNamesAa(g).front() == "Forest");                // Wincon is still empty: the Wish fills it
}

TEST_CASE("Discard buckets: Seedcradle Witch fills BOTH Untap and Wincon/Draw, ranked LAST in Wincon (USER 2026-10-21)")
{
    // The only untapper AND the only wincon in hand: the Witch is both buckets' best, so it fills both with one
    // card and the Living Wish has no gap left -- a spare, shed first. (=0: Wincon is a gap the Wish fills, so the
    // shed is a land.)
    const GameState both = DiscAa({ "Accomplished Alchemist", "Nourish", "Seedcradle Witch", "Living Wish",
                                    "Forest", "Forest", "Forest" });
    CHECK(ShedOneAa(both) == "Living Wish");
    { DiscWitchArmAa off(0); CHECK(ShedOneAa(both) == "Forest"); }
    // Crab Umbra fills Untap; the Witch is the only wincon, so it is KEPT for Wincon (=0: a spare Untap card).
    const GameState win = DiscAa({ "Accomplished Alchemist", "Nourish", "Crab Umbra", "Seedcradle Witch",
                                   "Forest", "Forest", "Forest" });
    CHECK(ShedOneAa(win) == "Forest");
    { DiscWitchArmAa off(0); CHECK(ShedOneAa(win) == "Seedcradle Witch"); }
    // LAST in Wincon: any real wincon in hand is kept over it -- Stroke, Staff, Scholar and Ezuri.
    for (const char* w : { "Stroke of Genius", "Staff of Domination", "Scholar of Athreos", "Ezuri, Renegade Leader" })
    {
        const GameState g = DiscAa({ "Accomplished Alchemist", "Nourish", "Crab Umbra", "Seedcradle Witch", w,
                                     "Forest", "Forest", "Forest" });
        CHECK(ShedOneAa(g) == "Seedcradle Witch");
    }
    // Untap AND Wincon both owed, Witch + Ezuri in hand: both kept (each a bucket's best), and among the kept cards
    // Ezuri goes before the Witch, which alone still covers both buckets.
    const GameState ez = DiscAa({ "Accomplished Alchemist", "Nourish", "Seedcradle Witch", "Ezuri, Renegade Leader",
                                  "Forest", "Forest" });
    const std::vector<std::string> o = ShedNamesAa(ez);
    REQUIRE(o.size() == 6);
    CHECK(o[0] == "Forest"); CHECK(o[1] == "Forest");
    CHECK(o[2] == "Ezuri, Renegade Leader");
    CHECK(o[3] == "Seedcradle Witch");
}

TEST_CASE("Discard buckets, the USER's mana cap (2026-10-21): a Witch in play + a spare Stroke -- lands to 6 first, then the Stroke")
{
    // The Witch in play fills Untap and Wincon, so the Stroke in hand is a spare. "Lands up to 6 and then ... another
    // win-con": with board + hand mana within 6 the Stroke goes before any land; past 6, the surplus lands go first.
    const std::vector<std::string> hand = { "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Forest", "Forest" };
    GameState under = DiscAa(hand);
    PutAa(under, "Seedcradle Witch");
    for (int k = 0; k < 3; ++k) { PutAa(under, "Forest"); }       // 3 + 2 = 5 mana
    std::vector<std::string> o = ShedNamesAa(under);
    CHECK(o[0] == "Stroke of Genius");
    CHECK(o[1] == "Forest");
    GameState at6 = under;
    PutAa(at6, "Forest");                                          // 4 + 2 = 6: still all useful
    CHECK(ShedOneAa(at6) == "Stroke of Genius");
    GameState over = DiscAa({ "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Forest", "Forest", "Forest" });
    PutAa(over, "Seedcradle Witch");
    for (int k = 0; k < 5; ++k) { PutAa(over, "Forest"); }        // 5 + 3 = 8: the 7th and 8th are surplus
    o = ShedNamesAa(over);
    CHECK(o[0] == "Forest"); CHECK(o[1] == "Forest");
    CHECK(o[2] == "Stroke of Genius");
    CHECK(o[3] == "Forest");                                       // the 6th, useful
    CHECK(o.back() == "Accomplished Alchemist");
    { DiscManaArmAa off(0); CHECK(ShedOneAa(over) == "Stroke of Genius"); }   // =0: every spare before any mana
}

TEST_CASE("Discard buckets, mana cap: sources are valued (land Aura bonus, Arbor Elf on a Sprawl'd Forest, dorks)")
{
    // Board: two Forests (one with Utopia Sprawl) + Arbor Elf = 1 + 2 + (1 + 1) = 5. One hand Forest reaches 6.
    GameState b = DiscAa({ "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Forest", "Forest" });
    PutAa(b, "Seedcradle Witch");
    const int f = PutAa(b, "Forest");
    PutAa(b, "Forest");
    AttachAa(b, "Utopia Sprawl", f);
    PutAa(b, "Arbor Elf");
    std::vector<std::string> o = ShedNamesAa(b);
    CHECK(o[0] == "Forest");                                       // surplus
    CHECK(o[1] == "Stroke of Genius");
    // Hand sources: 3 Forests in play; Sprawl +1 (4), Arbor Elf on the Sprawl'd Forest +2 (6) -> Harbinger is surplus.
    GameState h = DiscAa({ "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Utopia Sprawl", "Arbor Elf",
                           "Elvish Harbinger" });
    PutAa(h, "Seedcradle Witch");
    for (int k = 0; k < 3; ++k) { PutAa(h, "Forest"); }
    o = ShedNamesAa(h);
    CHECK(o[0] == "Elvish Harbinger");
    CHECK(o[1] == "Stroke of Genius");
    CHECK(o[2] == "Arbor Elf");
    CHECK(o[3] == "Utopia Sprawl");
}

TEST_CASE("Discard buckets, mana cap: the land Auras lead Arbor Elf unless an Aura is in play / kept AND board mana >= 4")
{
    // "the land enchantments are better than Arbor Elf in a lot of cases. The only cases the elf is better are where
    // you already have an enchantment in play or hand and can afford the tempo loss." (USER 2026-10-21)
    const std::vector<std::string> keep = { "Accomplished Alchemist", "Nourish" };
    auto with = [&](std::vector<std::string> extra) { std::vector<std::string> h = keep; h.insert(h.end(), extra.begin(), extra.end()); return DiscAa(h); };
    // Default: no Aura in play and only 2 board mana -> Sprawl (3) > Wild Growth (4) > Arbor Elf (+2 on the
    // Sprawl'd Forest: 6) > Harbinger (surplus).
    GameState d = with({ "Utopia Sprawl", "Wild Growth", "Arbor Elf", "Elvish Harbinger" });
    PutAa(d, "Forest"); PutAa(d, "Forest");
    std::vector<std::string> o = ShedNamesAa(d);
    CHECK(o[0] == "Elvish Harbinger"); CHECK(o[1] == "Arbor Elf"); CHECK(o[2] == "Wild Growth"); CHECK(o[3] == "Utopia Sprawl");
    // EXCEPTION, an Aura in play and 4 board mana: Arbor Elf (+2 -> 6) ahead of the extra Wild Growth (surplus).
    GameState b = with({ "Wild Growth", "Arbor Elf" });
    const int f = PutAa(b, "Forest");
    PutAa(b, "Forest"); PutAa(b, "Forest");
    AttachAa(b, "Utopia Sprawl", f);                                   // 3 Forests + Sprawl = 4
    o = ShedNamesAa(b);
    CHECK(o[0] == "Wild Growth"); CHECK(o[1] == "Arbor Elf");
    // ... but below 4 board mana the tempo is not affordable: the Aura stays ahead (Wild Growth 4, Arbor Elf 6).
    GameState t = with({ "Wild Growth", "Arbor Elf" });
    const int g = PutAa(t, "Forest");
    PutAa(t, "Forest");
    AttachAa(t, "Utopia Sprawl", g);                                   // 2 Forests + Sprawl = 3
    o = ShedNamesAa(t);
    CHECK(o[0] == "Arbor Elf"); CHECK(o[1] == "Wild Growth");
    // EXCEPTION, an Aura KEPT in hand and 4 board mana: Sprawl (5), then Arbor Elf (+2 -> 7), the extra Wild Growth
    // is surplus.
    GameState k = with({ "Utopia Sprawl", "Wild Growth", "Arbor Elf" });
    for (int i = 0; i < 4; ++i) { PutAa(k, "Forest"); }
    o = ShedNamesAa(k);
    CHECK(o[0] == "Wild Growth"); CHECK(o[1] == "Arbor Elf"); CHECK(o[2] == "Utopia Sprawl");
}

TEST_CASE("Discard buckets, mana cap: Arbor Elf counts +2 on a Forest with a land Aura, otherwise +1")
{
    // A Witch in play makes the Stroke a second-tier spare, so where the Harbinger lands relative to it shows whether
    // the Harbinger is still within the 6.
    const std::vector<std::string> hand = { "Accomplished Alchemist", "Nourish", "Stroke of Genius", "Forest",
                                            "Arbor Elf", "Elvish Harbinger" };
    GameState bare = DiscAa(hand);
    PutAa(bare, "Seedcradle Witch");
    for (int i = 0; i < 3; ++i) { PutAa(bare, "Forest"); }            // 3, Forest 4, Elf +1 = 5, Harbinger 6
    CHECK(ShedOneAa(bare) == "Stroke of Genius");
    GameState ench = DiscAa(hand);
    PutAa(ench, "Seedcradle Witch");
    const int f = PutAa(ench, "Forest");
    PutAa(ench, "Forest"); PutAa(ench, "Forest");
    AttachAa(ench, "Utopia Sprawl", f);                                // 4, Forest 5, Elf +2 = 7: the Harbinger is surplus
    const std::vector<std::string> o = ShedNamesAa(ench);
    CHECK(o[0] == "Elvish Harbinger");
    CHECK(o[1] == "Stroke of Genius");
}

TEST_CASE("Discard buckets, mana cap: ONE second wincon and ONE second untapper, real ones only (not the Witch)")
{
    // A Witch in play fills both buckets: Stroke is the second wincon and Crab Umbra the second untapper; Scholar and
    // Galvanic are "everything else" (shed first, Wincon before Untap at equal rank).
    GameState s = DiscAa({ "Accomplished Alchemist", "Nourish", "Scholar of Athreos", "Stroke of Genius",
                           "Galvanic Alchemist", "Crab Umbra", "Forest", "Forest" });
    PutAa(s, "Seedcradle Witch");
    std::vector<std::string> o = ShedNamesAa(s);
    CHECK(o[0] == "Scholar of Athreos"); CHECK(o[1] == "Galvanic Alchemist");
    CHECK(o[2] == "Stroke of Genius");   CHECK(o[3] == "Crab Umbra");
    CHECK(o[4] == "Forest");
    // One spare Staff is both the second wincon and the second untapper.
    GameState st = DiscAa({ "Accomplished Alchemist", "Nourish", "Staff of Domination", "Scholar of Athreos",
                            "Galvanic Alchemist", "Forest" });
    PutAa(st, "Seedcradle Witch");
    o = ShedNamesAa(st);
    CHECK(o[0] == "Scholar of Athreos"); CHECK(o[1] == "Galvanic Alchemist");
    CHECK(o[2] == "Staff of Domination"); CHECK(o[3] == "Forest");
    // A spare Witch is NOT a second-tier card: a Staff in play fills both buckets; the Witch goes after the surplus
    // land but before the useful ones.
    GameState w = DiscAa({ "Accomplished Alchemist", "Nourish", "Seedcradle Witch", "Forest", "Forest" });
    PutAa(w, "Staff of Domination");
    for (int k = 0; k < 5; ++k) { PutAa(w, "Forest"); }            // 5 + 2: the second hand Forest is surplus
    o = ShedNamesAa(w);
    CHECK(o[0] == "Forest");
    CHECK(o[1] == "Seedcradle Witch");
    CHECK(o[2] == "Forest");
}

TEST_CASE("Discard buckets: mana keeps lands first, then Sprawl > Arbor Elf > Wild Growth > Harbinger; Island when {U} is owed")
{
    const GameState s = DiscAa({ "Elvish Harbinger", "Wild Growth", "Arbor Elf", "Utopia Sprawl", "Forest", "Forest",
                                 "Eternal Witness" });
    // The mana cap's order (USER 2026-10-21): Sprawl > Wild Growth > Arbor Elf > Harbinger; 1 + 1 + 1 + 1 + 2 = 6, so
    // the Harbinger is surplus (it sheds first either way).
    CHECK(ShedNamesAa(s) == std::vector<std::string>{ "Eternal Witness", "Elvish Harbinger", "Arbor Elf", "Wild Growth",
                                                      "Utopia Sprawl", "Forest", "Forest" });
    {
        DiscManaArmAa off(0);                                          // =0: Sprawl > Arbor Elf > Wild Growth > Harbinger
        CHECK(ShedNamesAa(s) == std::vector<std::string>{ "Eternal Witness", "Elvish Harbinger", "Wild Growth",
                                                          "Arbor Elf", "Utopia Sprawl", "Forest", "Forest" });
    }
    // A kept Crab Umbra needs {U}, nothing on the battlefield makes it: the Island is the last land shed.
    GameState b = DiscAa({ "Crab Umbra", "Forest", "Forest", "Island" });
    PutAa(b, "Forest");
    std::vector<std::string> ob = ShedNamesAa(b);
    CHECK(ob[0] == "Forest"); CHECK(ob[1] == "Forest"); CHECK(ob[2] == "Island");
    // With an Island already in play the hand's lands keep hand order: the Island, last in hand, sheds first.
    GameState c = DiscAa({ "Crab Umbra", "Forest", "Forest", "Island" });
    PutAa(c, "Island");
    CHECK(ShedNamesAa(c)[0] == "Island");
}

TEST_CASE("Discard buckets: =0 restores the inherited SelesnyaLifegain policy; the fan lever returns the whole order")
{
    const GameState s = DiscAa({ "Accomplished Alchemist", "Nourish", "Feed the Clan", "Crab Umbra",
                                 "Stroke of Genius", "Forest", "Forest", "Forest" });
    {
        DiscArmAa off(0, -1);
        CHECK(AaProv().CleanupDiscardCandidates(s, nullptr)
              == AaProv().SelesnyaLifegainProvider::CleanupDiscardCandidates(s, nullptr));
        CHECK(AaProv().CleanupDiscardShedStable() == AaProv().SelesnyaLifegainProvider::CleanupDiscardShedStable());
    }
    {
        DiscArmAa fan(1, 1);
        const std::vector<int> all = AaProv().CleanupDiscardCandidates(s, nullptr);
        CHECK(all.size() == s.players[0].hand.size());
        CHECK(s.players[0].hand[static_cast<std::size_t>(all[0])].m_name.str() == "Feed the Clan");
        CHECK(AaProv().CleanupDiscardShedStable());
    }
}

TEST_CASE("Discard buckets, PROPOSED amendment (default OFF): Staff of Domination ahead of Crab Umbra in Untap")
{
    struct StaffArm
    {
        std::int8_t v;
        explicit StaffArm(int on) : v(heurarm::t_arm[heurarm::AA_DISCARD_STAFF_FIRST])
        { heurarm::t_arm[heurarm::AA_DISCARD_STAFF_FIRST] = static_cast<std::int8_t>(on); }
        ~StaffArm() { heurarm::t_arm[heurarm::AA_DISCARD_STAFF_FIRST] = v; }
    };
    // Umbra + Staff + Stroke: the rule keeps Umbra (Untap) and Stroke (Wincon), the Staff is the spare; under the
    // amendment the Staff is the Untap keep and the Umbra is the spare.
    const GameState s = DiscAa({ "Accomplished Alchemist", "Nourish", "Staff of Domination", "Crab Umbra",
                                 "Stroke of Genius", "Forest", "Forest", "Forest" });
    { StaffArm a(0); CHECK(ShedOneAa(s) == "Staff of Domination"); }
    { StaffArm a(1); CHECK(ShedOneAa(s) == "Crab Umbra"); }
}

TEST_CASE("Harbinger rule, PROPOSED (default OFF, env-only): MTG_AA_HARB_WITCH_FALLBACK_FIRST keeps the Witch first in the fallback")
{
    // Nothing lacking (a Staff fills Untap and Wincon): the USER's 2026-10-21 rule lists Ezuri first; the proposed
    // amendment keeps the 2026-10-20 order there. Env-only and process-static, so this asserts whichever arm the
    // process runs (run it once with MTG_AA_HARB_WITCH_FALLBACK_FIRST=1 to exercise the ON branch).
    HarbArmAa on(1);
    GameState s = HarbAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Staff of Domination");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    if (EnvOn("MTG_AA_HARB_WITCH_FALLBACK_FIRST"))
    { ExpectHarbAa(s, { "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }); }
    else { ExpectHarbAa(s, { "Ezuri, Renegade Leader", "Seedcradle Witch", "Arbor Elf" }); }
    { HarbWitchArmAa off(0); ExpectHarbAa(s, { "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }); }
    // Only the fallback moves: a lacking Wincon still ranks the Witch after Ezuri.
    GameState w = HarbAa();
    HandAa(w, "Accomplished Alchemist"); HandAa(w, "Crab Umbra");
    for (int k = 0; k < 4; ++k) { PutAa(w, "Forest"); }
    ExpectHarbAa(w, { "Ezuri, Renegade Leader", "Seedcradle Witch" });
}

TEST_CASE("Harbinger rule: the Witch for a lacking wincon (USER 2026-10-21, default ON); the Alchemist as the default (PROPOSED, OFF)")
{
    struct Arm2
    {
        std::int8_t w, a;
        Arm2(int ww, int ad) : w(heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN]), a(heurarm::t_arm[heurarm::AA_HARB_ALCH_DEFAULT])
        { heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN] = static_cast<std::int8_t>(ww);
          heurarm::t_arm[heurarm::AA_HARB_ALCH_DEFAULT] = static_cast<std::int8_t>(ad); }
        ~Arm2() { heurarm::t_arm[heurarm::AA_HARB_WITCH_WIN] = w; heurarm::t_arm[heurarm::AA_HARB_ALCH_DEFAULT] = a; }
    };
    HarbArmAa on(1);
    // Untap held (Crab Umbra), wincon lacking: the 2026-10-20 rule offers Ezuri; WITCH_WIN adds the Witch AFTER it
    // (the 2026-10-20 PROPOSED version put it first; the USER's 2026-10-21 decision ranks it the weakest wincon).
    GameState s = HarbAa();
    HandAa(s, "Accomplished Alchemist"); HandAa(s, "Crab Umbra");
    for (int k = 0; k < 4; ++k) { PutAa(s, "Forest"); }
    { Arm2 a(0, 0); ExpectHarbAa(s, { "Ezuri, Renegade Leader" }); }
    { Arm2 a(1, 0); ExpectHarbAa(s, { "Ezuri, Renegade Leader", "Seedcradle Witch" }); }
    // No Alchemist held: alone under the rule; first of every non-Harbinger Elf under the amendment (Untap lacking
    // here, so the Witch leads the rest as the untapper in either WITCH_WIN arm).
    const GameState n = HarbAa();
    { Arm2 a(0, 0); ExpectHarbAa(n, { "Accomplished Alchemist" }); }
    { Arm2 a(0, 1); ExpectHarbAa(n, { "Accomplished Alchemist", "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }); }
    { Arm2 a(1, 1); ExpectHarbAa(n, { "Accomplished Alchemist", "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }); }
    // ... and with Untap held, Ezuri leads the rest under WITCH_WIN.
    GameState nu = HarbAa();
    HandAa(nu, "Crab Umbra");
    { Arm2 a(1, 1); ExpectHarbAa(nu, { "Accomplished Alchemist", "Ezuri, Renegade Leader", "Seedcradle Witch", "Arbor Elf" }); }
    { Arm2 a(0, 1); ExpectHarbAa(nu, { "Accomplished Alchemist", "Seedcradle Witch", "Ezuri, Renegade Leader", "Arbor Elf" }); }
}

// ---- The Combo Off route's replay lands on the board it was proven on (2026-10-21) ----------------------------

TEST_CASE("sim key: a permanent's chosen colour is part of the state (MTG_KEY_CHOSEN_COLOR)")
{
    // Two boards differing ONLY in Utopia Sprawl's colour used to share every key built on BuildSimKey -- the
    // TT, the plan caches, the Combo Off route's memo -- and one colour's ComboRoute replayed as a no-op on the
    // other (seed 96046 gi45). Equal colours must still share the key.
    GameState a = FreshAa();
    const int forest = PutAa(a, "Forest");
    const int sprawl = PutAa(a, "Utopia Sprawl");
    for (Permanent& p : a.battlefield)
    { if (p.card.m_number == sprawl) { p.aura_attached_to = forest; p.chosen_color = static_cast<int8_t>(Color::Blue); } }
    GameState b = a;
    for (Permanent& p : b.battlefield)
    { if (p.card.m_number == sprawl) { p.chosen_color = static_cast<int8_t>(Color::Green); } }
    GameState c = a;
    CHECK(TurnSolver::MidTurnStateKeyOf(a) != TurnSolver::MidTurnStateKeyOf(b));
    CHECK(TurnSolver::MidTurnStateKeyOf(a) == TurnSolver::MidTurnStateKeyOf(c));
}

TEST_CASE("route tape: a recorded tutor resolution is played back by NAME, not re-ranked (MTG_AA_ROUTE_TAPE)")
{
    // RECORD: whatever PerformTutor fetches is appended to the link's tape. PLAY: the tape's name is fetched
    // even when the live ranking would pick something else -- the replay lands where the proof did.
    const CardDefinition& wish = DefAa("Living Wish");
    GameState s = FreshAa();
    s.players[0].sideboard.push_back(DefAa("Brindle Boar").card);
    s.players[0].sideboard.push_back(DefAa("Galvanic Alchemist").card);

    std::vector<std::string> tape;
    TurnSolver::RouteBpTape bps;
    GameState rec = s;
    {
        TurnSolver::RouteTapeScope scope(1, &bps, &tape);
        PerformTutor(rec, 0, wish.params, "", "Living Wish");
    }
    REQUIRE(tape.size() == 1);
    const std::string fetched = tape.front();
    REQUIRE((fetched == "Brindle Boar" || fetched == "Galvanic Alchemist"));

    // Play back the OTHER card: the replay must fetch the taped name, consume the whole tape, and stay clean.
    const std::string other = fetched == "Brindle Boar" ? "Galvanic Alchemist" : "Brindle Boar";
    std::vector<std::string> forced{ other };
    GameState play = s;
    {
        TurnSolver::RouteTapeScope scope(2, &bps, &forced);
        PerformTutor(play, 0, wish.params, "", "Living Wish");
        CHECK(scope.Clean());
    }
    bool has_other = false, has_fetched = false;
    for (const Card& c : play.players[0].hand)
    {
        if (c.m_name.str() == other)   { has_other = true; }
        if (c.m_name.str() == fetched) { has_fetched = true; }
    }
    CHECK(has_other);
    CHECK_FALSE(has_fetched);

    // Mode 0 (the tape off) records nothing and plays nothing: the live ranking decides, as before.
    std::vector<std::string> none;
    GameState off = s;
    {
        TurnSolver::RouteTapeScope scope(0, &bps, &none);
        PerformTutor(off, 0, wish.params, "", "Living Wish");
    }
    CHECK(none.empty());
}

// ---- THE PROPOSED DECK CAST ORDER (2026-10-21, MTG_AA_CAST_ORDER, DEFAULT OFF pending the USER's review) --------
// ON: one position per card of the 75, strictly increasing in the proposed order, the land drop before all of them,
// an unlisted card after all of them in its generic tier order, ties by name. OFF (and unset): the generic tiers,
// byte for byte, through the shared comparator both apply worlds sort with.
namespace
{
struct CastOrderArmAa
{
    std::int8_t saved;
    explicit CastOrderArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_CAST_ORDER])
    { heurarm::t_arm[heurarm::AA_CAST_ORDER] = static_cast<std::int8_t>(v); }
    ~CastOrderArmAa() { heurarm::t_arm[heurarm::AA_CAST_ORDER] = saved; }
};

// MTG_AA_CAST_ORDER_V2 is DEFAULT ON (USER 2026-11-19) and takes precedence over every older order arm, so a test of
// the generic tiers or of an older arm pins it OFF for its whole body.
struct V2OffAa
{
    std::int8_t saved;
    V2OffAa() : saved(heurarm::t_arm[heurarm::AA_CAST_ORDER_V2]) { heurarm::t_arm[heurarm::AA_CAST_ORDER_V2] = 0; }
    ~V2OffAa() { heurarm::t_arm[heurarm::AA_CAST_ORDER_V2] = saved; }
};

const std::vector<std::string>& AaProposedOrder()
{
    static const std::vector<std::string> v = {
        "Living Wish", "Utopia Sprawl", "Wild Growth", "Elvish Harbinger", "Arbor Elf", "Accomplished Alchemist",
        "Ezuri, Renegade Leader", "Scholar of Athreos", "Nourish", "Feed the Clan", "Trufflesnout", "Brindle Boar",
        "Eternal Witness", "Weather the Storm", "Crab Umbra", "Galvanic Alchemist", "Seedcradle Witch",
        "Staff of Domination", "Stroke of Genius" };
    return v;
}

Action CastActAa(const std::string& name)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def       = &DefAa(name);
    return a;
}

std::vector<std::string> SortedCastsAa(const GameState& s, const std::vector<std::string>& hand_order)
{
    std::vector<Action> acts;
    for (const std::string& n : hand_order) { acts.push_back(CastActAa(n)); }
    std::vector<int> ord;
    for (int i = 0; i < static_cast<int>(acts.size()); ++i) { ord.push_back(i); }
    std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    std::vector<std::string> out;
    for (int i : ord) { out.push_back(acts[i].card_name.str()); }
    return out;
}
}   // namespace

TEST_CASE("Cast order, PROPOSED (MTG_AA_CAST_ORDER=1): one position per card, in the proposed order")
{
    const V2OffAa v2off;
    CastOrderArmAa on(1);
    const GameState s = FreshAa();
    const AccomplishedAlchemistProvider& p = AaProv();
    int prev = p.LandDropCastOrderRank();
    CHECK(prev == 0);                                       // the land drop before every cast
    int pos = 0;
    for (const std::string& n : AaProposedOrder())
    {
        CAPTURE(n);
        const int r = p.CastOrderRank(s, DefAa(n));
        CHECK(r > prev);
        CHECK(r % 64 == 0);
        CHECK(r / 64 == ++pos);                             // its OWN position: no two cards share one
        CHECK(p.CastOrderTierName(r) != nullptr);
        prev = r;
    }
    CHECK(p.CastOrderTotalByName());
    // An unlisted card follows every listed one, keeping its generic tier order (rock 5 < creature 10 < spell 20).
    const int rock = p.CastOrderRank(s, DefAa("Sol Ring"));
    const int elf  = p.CastOrderRank(s, DefAa("Llanowar Elves"));
    const int bolt = p.CastOrderRank(s, DefAa("Lightning Bolt"));
    CHECK(rock > prev);
    CHECK(rock < elf);
    CHECK(elf < bolt);
    CHECK(p.CastOrderTierName(elf) != nullptr);
    // The shared comparator (executor + rollout) realises it from any hand order.
    std::vector<std::string> rev(AaProposedOrder().rbegin(), AaProposedOrder().rend());
    GameState g = FreshAa();
    g.m_provider = &p;
    CHECK(SortedCastsAa(g, rev) == AaProposedOrder());
    // Copies keep plan order between them; a different card never ties.
    CHECK(SortedCastsAa(g, { "Stroke of Genius", "Nourish", "Weather the Storm", "Nourish", "Living Wish" })
          == std::vector<std::string>{ "Living Wish", "Nourish", "Nourish", "Weather the Storm", "Stroke of Genius" });
}

TEST_CASE("Cast order, PROPOSED: =0 (and unset) is the generic tiering, byte for byte")
{
    const V2OffAa v2off;
    const GameState s = FreshAa();
    const AccomplishedAlchemistProvider& p = AaProv();
    const GenericProvider generic;
    auto expect_generic = [&]()
    {
        for (const std::string& n : AaProposedOrder())
        {
            CAPTURE(n);
            CHECK(p.CastOrderRank(s, DefAa(n)) == generic.CastOrderRank(s, DefAa(n)));
            CHECK(p.CastOrderTierName(p.CastOrderRank(s, DefAa(n))) == nullptr);
        }
        CHECK(p.LandDropCastOrderRank() == -1);
        CHECK_FALSE(p.CastOrderTotalByName());
        // The generic tiers this deck plays today: land Auras 5, creatures 10, every other noncreature 20.
        CHECK(p.CastOrderRank(s, DefAa("Utopia Sprawl")) == 5);
        CHECK(p.CastOrderRank(s, DefAa("Seedcradle Witch")) == 10);
        CHECK(p.CastOrderRank(s, DefAa("Living Wish")) == 20);
        GameState g = FreshAa();
        g.m_provider = &p;
        // Plan order within a tier: Stroke before Nourish, Witch before the Alchemist, as the hand had them.
        CHECK(SortedCastsAa(g, { "Stroke of Genius", "Nourish", "Seedcradle Witch", "Wild Growth",
                                 "Accomplished Alchemist", "Living Wish" })
              == std::vector<std::string>{ "Wild Growth", "Seedcradle Witch", "Accomplished Alchemist",
                                           "Stroke of Genius", "Nourish", "Living Wish" });
    };
    { CastOrderArmAa off(0); expect_generic(); }
    if (!EnvOn("MTG_AA_CAST_ORDER")) { CastOrderArmAa unset(-1); expect_generic(); }
}

TEST_CASE("Cast order, PROPOSED: the two amendment arms (DEFAULT OFF) move only their own card; inert with the order off")
{
    const V2OffAa v2off;
    struct AmendArmAa
    {
        std::int8_t a, w;
        AmendArmAa(int af, int wl) : a(heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST]),
                                     w(heurarm::t_arm[heurarm::AA_CAST_ORDER_WEATHER_LAST])
        { heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST]  = static_cast<std::int8_t>(af);
          heurarm::t_arm[heurarm::AA_CAST_ORDER_WEATHER_LAST] = static_cast<std::int8_t>(wl); }
        ~AmendArmAa() { heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST] = a;
                        heurarm::t_arm[heurarm::AA_CAST_ORDER_WEATHER_LAST] = w; }
    };
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const std::vector<std::string>& base = AaProposedOrder();
    std::vector<std::string> rev(base.rbegin(), base.rend());
    auto moved = [&](const std::string& card, const std::string& after)
    {
        std::vector<std::string> v = base;
        v.erase(std::find(v.begin(), v.end(), card));
        v.insert(std::find(v.begin(), v.end(), after) + 1, card);
        return v;
    };
    CastOrderArmAa on(1);
    { AmendArmAa a(0, 0); CHECK(SortedCastsAa(g, rev) == base); }
    { AmendArmAa a(1, 0); CHECK(SortedCastsAa(g, rev) == moved("Living Wish", "Wild Growth")); }
    { AmendArmAa a(0, 1); CHECK(SortedCastsAa(g, rev) == moved("Weather the Storm", "Staff of Domination")); }
    {
        AmendArmAa a(1, 1);
        std::vector<std::string> both = moved("Living Wish", "Wild Growth");
        both.erase(std::find(both.begin(), both.end(), "Weather the Storm"));
        both.insert(std::find(both.begin(), both.end(), "Staff of Domination") + 1, "Weather the Storm");
        CHECK(SortedCastsAa(g, rev) == both);
        // Still one position per card, and every rank still names its tier.
        for (const std::string& n : base)
        {
            CAPTURE(n);
            const int r = AaProv().CastOrderRank(g, DefAa(n));
            CHECK(r % 64 == 0);
            CHECK(AaProv().CastOrderTierName(r) != nullptr);
        }
    }
    // Inert while the order itself is off.
    CastOrderArmAa off(0);
    const GenericProvider generic;
    AmendArmAa a(1, 1);
    for (const std::string& n : base) { CAPTURE(n); CHECK(AaProv().CastOrderRank(g, DefAa(n)) == generic.CastOrderRank(g, DefAa(n))); }
}

TEST_CASE("Cast order, PROPOSED: {Wild Growth, Living Wish} on two Forests -- realised only with the Aura before the Wish")
{
    const V2OffAa v2off;
    // A MECHANISM PROBE (ledger, "Proposed cast order (2026-10-21)"). Two untapped Forests, Wild Growth {G} + Living
    // Wish {1}{G} in hand: three mana of cost, and the third is Wild Growth's own extra {G} -- payable ONLY with the
    // Aura cast first, onto a Forest not yet tapped. The plan is enumerated in every arm (the land-Aura bound credit);
    // what the order decides is whether both worlds REALISE it.
    GameState s = FreshAa();
    s.deck_has_land_aura = true;
    for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
    HandAa(s, "Wild Growth");
    HandAa(s, "Living Wish");
    for (const std::string& n : kAaSide) { SideAa(s, n); }
    s.m_provider = &AaProv();
    // -1 = no such plan; else the number of worlds (rollout, executor) in which BOTH cards left the hand.
    auto realised = [&]()
    {
        int best = -1;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (CastOfAa(p, "Wild Growth") == nullptr || CastOfAa(p, "Living Wish") == nullptr || p.bp_choice >= 0) { continue; }
            const auto [ro, ex] = BothWorldsAa(s, p);
            int n = 0;
            for (const GameState* g : { &ro, &ex })
            {
                bool held = false;
                for (const Card& c : g->players[0].hand)
                { if (c.m_name.str() == "Wild Growth" || c.m_name.str() == "Living Wish") { held = true; } }
                if (!held) { ++n; }
            }
            best = std::max(best, n);
        }
        return best;
    };
    struct AfArm
    {
        std::int8_t v;
        explicit AfArm(int x) : v(heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST])
        { heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST] = static_cast<std::int8_t>(x); }
        ~AfArm() { heurarm::t_arm[heurarm::AA_CAST_ORDER_AURAS_FIRST] = v; }
    };
    struct DomainArm
    {
        std::int8_t v;
        explicit DomainArm(int x) : v(heurarm::t_arm[heurarm::PO_LAND_AURA_DOMAIN])
        { heurarm::t_arm[heurarm::PO_LAND_AURA_DOMAIN] = static_cast<std::int8_t>(x); }
        ~DomainArm() { heurarm::t_arm[heurarm::PO_LAND_AURA_DOMAIN] = v; }
    };
    int off = 0, on = 0, on_nodomain = 0, af = 0;
    { CastOrderArmAa o(0); off = realised(); }
    { CastOrderArmAa o(1); AfArm a(0); on = realised(); }
    { CastOrderArmAa o(1); AfArm a(0); DomainArm d(0); on_nodomain = realised(); }
    { CastOrderArmAa o(1); AfArm a(1); af = realised(); }
    MESSAGE("realised in worlds: off=" << off << " on=" << on << " on(domain off)=" << on_nodomain << " af=" << af);
    CHECK(off == 2);   // generic: land Aura (5) before the Wish (20)
    // PROPOSED, without the land-Aura payable-order domain (MTG_PO_LAND_AURA_DOMAIN=0): the Wish pays off both
    // Forests first and strands Wild Growth, in BOTH worlds -- the mechanism this probe was written to show.
    CHECK(on_nodomain == 0);
    // ...and with it (the default since docs/design/land-aura-main1-line.md): the rank order does not pay, so the
    // payable-order decider realises the plan Aura first in both worlds. The plan's casts are unchanged.
    CHECK(on == 2);
    CHECK(af == 2);    // AURAS_FIRST: the Aura first again
}

namespace
{
// All four amendment arms of the PROPOSED order at once (-1 unset, 0 off, 1 on).
struct AaOrderArmsAa
{
    std::int8_t saved[5];
    static constexpr heurarm::Slot kSlots[5] = { heurarm::AA_CAST_ORDER, heurarm::AA_CAST_ORDER_AURAS_FIRST,
                                                 heurarm::AA_CAST_ORDER_WISH_AFTER_LIFE,
                                                 heurarm::AA_CAST_ORDER_LIFE_FIRST,
                                                 heurarm::AA_CAST_ORDER_WEATHER_LAST };
    AaOrderArmsAa(int on, int af, int wal, int lf, int wl)
    {
        const int v[5] = { on, af, wal, lf, wl };
        for (int i = 0; i < 5; ++i) { saved[i] = heurarm::t_arm[kSlots[i]]; heurarm::t_arm[kSlots[i]] = static_cast<std::int8_t>(v[i]); }
    }
    ~AaOrderArmsAa() { for (int i = 0; i < 5; ++i) { heurarm::t_arm[kSlots[i]] = saved[i]; } }
};
}   // namespace

TEST_CASE("Cast order, PROPOSED: WISH_AFTER_LIFE and LIFE_FIRST (DEFAULT OFF) -- the lifegain ahead of the Wish")
{
    const V2OffAa v2off;
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const std::vector<std::string>& base = AaProposedOrder();
    std::vector<std::string> rev(base.rbegin(), base.rend());
    {
        AaOrderArmsAa a(1, 0, 1, 0, 0);
        std::vector<std::string> v = base;
        v.erase(std::find(v.begin(), v.end(), "Living Wish"));
        v.insert(std::find(v.begin(), v.end(), "Brindle Boar") + 1, "Living Wish");
        CHECK(SortedCastsAa(g, rev) == v);
    }
    const std::vector<std::string> life_first = {
        "Utopia Sprawl", "Wild Growth", "Nourish", "Feed the Clan", "Trufflesnout", "Brindle Boar", "Living Wish",
        "Elvish Harbinger", "Arbor Elf", "Accomplished Alchemist", "Ezuri, Renegade Leader", "Scholar of Athreos",
        "Eternal Witness", "Weather the Storm", "Crab Umbra", "Galvanic Alchemist", "Seedcradle Witch",
        "Staff of Domination", "Stroke of Genius" };
    { AaOrderArmsAa a(1, 0, 0, 1, 0); CHECK(SortedCastsAa(g, rev) == life_first); }
    {
        AaOrderArmsAa a(1, 0, 0, 1, 1);
        std::vector<std::string> v = life_first;
        v.erase(std::find(v.begin(), v.end(), "Weather the Storm"));
        v.insert(std::find(v.begin(), v.end(), "Staff of Domination") + 1, "Weather the Storm");
        CHECK(SortedCastsAa(g, rev) == v);
        for (const std::string& n : base)
        {
            CAPTURE(n);
            const int r = AaProv().CastOrderRank(g, DefAa(n));
            CHECK(r % 64 == 0);
            CHECK(AaProv().CastOrderTierName(r) != nullptr);
        }
    }
    // Inert with the order off.
    const GenericProvider generic;
    AaOrderArmsAa off(0, 1, 1, 1, 1);
    for (const std::string& n : base) { CAPTURE(n); CHECK(AaProv().CastOrderRank(g, DefAa(n)) == generic.CastOrderRank(g, DefAa(n))); }
}

TEST_CASE("Cast order, PROPOSED: an Alchemist turn's two-card bootstrap (Nourish, then the Wish off the Alchemist) survives every arm")
{
    // A MECHANISM PROBE (ledger, "Proposed cast order (2026-10-21)"), recorded because its answer narrowed the root
    // cause. An untapped, non-sick Accomplished Alchemist and two Forests; Nourish {G}{G} + Living Wish {1}{G} in hand.
    // The only line casting both is Nourish off the Forests, then the Wish off the Alchemist's six. It is realised in
    // EVERY arm -- the Wish-first order included -- because the gain opens the lifegain breakpoint (site 9) and the
    // Wish is cast in that continuation, not ranked inside one cast list with Nourish. So the WISH_AFTER_LIFE /
    // LIFE_FIRST gains come from larger cast lists and from what the order does to the search's valuations, not from
    // this two-card shape. Counts, over every enumerated plan, the worlds (rollout, executor) in which both left hand.
    auto realised = [](bool wish_first_in_hand)
    {
        GameState s = FreshAa();
        s.deck_reads_lifegain_in_play = true;
        PutAa(s, "Accomplished Alchemist");
        for (int k = 0; k < 2; ++k) { PutAa(s, "Forest"); }
        if (wish_first_in_hand) { HandAa(s, "Living Wish"); HandAa(s, "Nourish"); }
        else                    { HandAa(s, "Nourish"); HandAa(s, "Living Wish"); }
        for (const std::string& n : kAaSide) { SideAa(s, n); }
        s.m_provider = &AaProv();
        int best = -1;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (CastOfAa(p, "Nourish") == nullptr) { continue; }
            const auto [ro, ex] = BothWorldsAa(s, p);
            int n = 0;
            for (const GameState* w : { &ro, &ex })
            {
                bool held = false;
                for (const Card& c : w->players[0].hand)
                { if (c.m_name.str() == "Nourish" || c.m_name.str() == "Living Wish") { held = true; } }
                if (!held) { ++n; }
            }
            best = std::max(best, n);
        }
        return best;
    };
    int gen_wf = 0, gen_nf = 0, on = 0, wal = 0, lf = 0;
    { AaOrderArmsAa a(0, 0, 0, 0, 0); gen_wf = realised(true); gen_nf = realised(false); }
    { AaOrderArmsAa a(1, 1, 0, 0, 1); on = realised(true); }      // the proposed order (+ both earlier amendments)
    { AaOrderArmsAa a(1, 1, 1, 0, 1); wal = realised(true); }
    { AaOrderArmsAa a(1, 0, 0, 1, 1); lf = realised(true); }
    MESSAGE("both cast, worlds: generic wish-first-in-hand=" << gen_wf << " generic nourish-first=" << gen_nf
            << " proposed(af+wl)=" << on << " wish_after_life=" << wal << " life_first=" << lf);
    CHECK(gen_wf == 2);
    CHECK(gen_nf == 2);
    CHECK(on == 2);
    CHECK(wal == 2);
    CHECK(lf == 2);
}

// ---- LOCKSTEP #19 (MTG_CANON_CONT_TRAITS): a canon continuation is paid under the traits of what it APPLIES ----
//
// AccomplishedAlchemist s160426 gi425 T5 (d8 b0 and the d5 play setting): the committed line's deferred Living
// Wish continuation was the unbranched canon [cast Arbor Elf, Seedcradle Witch: untap ...]. A canon applies its
// casts only (MTG_CANON_CONT_NOACTS), so the Witch's {2}{G}{W} is owed by nothing -- but built from the whole
// list, the act-line hold held a green provider for it, and the rollout paid Arbor Elf with Elvish Harbinger
// where the executor's record replay (the canon's casts only) tapped the pumped Alchemist: proven T5, realised T7.
// End to end: test/scenarios/aa_canon_cont_traits_g425_t5.json.
TEST_CASE("canon continuation traits: an unapplied Witch untap holds no mana (LOCKSTEP #19, s160426 gi425 T5)")
{
    GameState s = FreshAa();
    s.m_provider = &AaProv();
    const int witch = PutAa(s, "Seedcradle Witch");
    const int alch  = PutAa(s, "Accomplished Alchemist");
    PutAa(s, "Elvish Harbinger");
    HandAa(s, "Arbor Elf");
    const CardDefinition& wd = DefAa("Seedcradle Witch");
    REQUIRE(wd.params.untap_pump_cost.has_value());

    Action cast;
    cast.kind      = Action::Kind::CastFromHand;
    cast.card_name = "Arbor Elf";
    cast.cost      = DefAa("Arbor Elf").card.m_mana_cost;
    Action untap;
    untap.kind          = Action::Kind::ActivateUntap;
    untap.card_name     = "Seedcradle Witch";
    untap.sac_source_id = witch;
    untap.sac_victim_id = alch;
    untap.cost          = *wd.params.untap_pump_cost;
    TurnSolver::Plan cont;
    cont.actions = { cast, untap };

    auto pips = [](const PlanTraits& t)
    { return t.act_pips[0] + t.act_pips[1] + t.act_pips[2] + t.act_pips[3] + t.act_pips[4]; };

    // A SEARCHED continuation applies its activation, so the activation's pips are owed and held -- exactly
    // ComputePlanTraits over the list, as before.
    const PlanTraits searched = TurnSolver::ComputeContinuationTraits(s, cont);
    const PlanTraits whole    = TurnSolver::ComputePlanTraits(s, cont.actions);
    CHECK(searched.act_pips[0] == 1);   // {W}
    CHECK(searched.act_pips[4] == 1);   // {G}
    CHECK(pips(searched) == pips(whole));
    CHECK(searched.mana_casts == 1);

    // The CANON applies the cast only: nothing is owed, nothing is held; the cast's own traits are unchanged.
    cont.cont_canon = true;
    const PlanTraits canon = TurnSolver::ComputeContinuationTraits(s, cont);
    CHECK(pips(canon) == 0);
    CHECK(canon.act_src_count == 0);
    CHECK(canon.mana_casts == 1);
    CHECK(canon.cast_pips[4] == searched.cast_pips[4]);
    // ...which is what the committed-line replay derives from the canon's RECORDS (its casts).
    const PlanTraits records = TurnSolver::ComputePlanTraits(s, std::vector<Action>{ cast });
    CHECK(pips(records) == pips(canon));
    CHECK(records.own_board_hazard == canon.own_board_hazard);

    // =0 restores the whole-list traits for the canon too (the pre-fix rollout).
    {
        struct Off
        {
            Off()  { heurarm::t_arm[heurarm::CANON_CONT_TRAITS] = 0; }
            ~Off() { heurarm::t_arm[heurarm::CANON_CONT_TRAITS] = -1; }
        } off;
        const PlanTraits old = TurnSolver::ComputeContinuationTraits(s, cont);
        CHECK(old.act_pips[0] == 1);
        CHECK(old.act_pips[4] == 1);
    }

    // A ComboRoute in a canon list is not dispatched either (no canon reaches a trailing pass), so it adds no
    // own-board hazard; in a searched list it still does.
    Action route;
    route.kind      = Action::Kind::ComboRoute;
    route.card_name = "Combo Off";
    TurnSolver::Plan rc;
    rc.actions = { cast, route };
    CHECK(TurnSolver::ComputeContinuationTraits(s, rc).own_board_hazard);
    rc.cont_canon = true;
    CHECK_FALSE(TurnSolver::ComputeContinuationTraits(s, rc).own_board_hazard);
}

// ---- MTG_AA_CAST_ORDER_WISH_LATE and MTG_AA_GENERIC_WEATHER_LAST (2026-10-22; both DEFAULT OFF, measurement only) ----
// Ledger, "Proposed cast order", "Re-measurement on current play (2026-10-22)". WISH_LATE: Living Wish after Staff of
// Domination (behind the lifegain AND the pieces it fetches or needs), before Weather (with WEATHER_LAST) and Stroke;
// applied last, so it overrides every other arm's Wish move. GENERIC_WEATHER_LAST: with the order OFF, the generic
// tiers with Weather the Storm then Stroke of Genius after every other card; inert while the order is on.
namespace
{
// Every cast-order slot at once (-1 unset, 0 off, 1 on).
struct AaAllOrderArmsAa
{
    static constexpr int kN = 7;
    std::int8_t saved[kN];
    static constexpr heurarm::Slot kSlots[kN] = { heurarm::AA_CAST_ORDER, heurarm::AA_CAST_ORDER_AURAS_FIRST,
                                                  heurarm::AA_CAST_ORDER_WISH_AFTER_LIFE,
                                                  heurarm::AA_CAST_ORDER_LIFE_FIRST,
                                                  heurarm::AA_CAST_ORDER_WEATHER_LAST,
                                                  heurarm::AA_CAST_ORDER_WISH_LATE,
                                                  heurarm::AA_GENERIC_WEATHER_LAST };
    AaAllOrderArmsAa(int on, int af, int wal, int lf, int wl, int late, int gen)
    {
        const int v[kN] = { on, af, wal, lf, wl, late, gen };
        for (int i = 0; i < kN; ++i)
        { saved[i] = heurarm::t_arm[kSlots[i]]; heurarm::t_arm[kSlots[i]] = static_cast<std::int8_t>(v[i]); }
    }
    ~AaAllOrderArmsAa() { for (int i = 0; i < kN; ++i) { heurarm::t_arm[kSlots[i]] = saved[i]; } }
};

// The "wlate" arm in full: MTG_AA_CAST_ORDER=1 + _WISH_LATE + _WEATHER_LAST.
const std::vector<std::string>& AaWishLateOrder()
{
    static const std::vector<std::string> v = {
        "Utopia Sprawl", "Wild Growth", "Elvish Harbinger", "Arbor Elf", "Accomplished Alchemist",
        "Ezuri, Renegade Leader", "Scholar of Athreos", "Nourish", "Feed the Clan", "Trufflesnout", "Brindle Boar",
        "Eternal Witness", "Crab Umbra", "Galvanic Alchemist", "Seedcradle Witch", "Staff of Domination",
        "Living Wish", "Weather the Storm", "Stroke of Genius" };
    return v;
}

std::vector<std::string> MovedAfterAa(std::vector<std::string> v, const std::string& card, const std::string& after)
{
    v.erase(std::find(v.begin(), v.end(), card));
    v.insert(std::find(v.begin(), v.end(), after) + 1, card);
    return v;
}
}   // namespace

TEST_CASE("Cast order, WISH_LATE (DEFAULT OFF): every card's position, with and without WEATHER_LAST")
{
    const V2OffAa v2off;
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const AccomplishedAlchemistProvider& p = AaProv();
    const std::vector<std::string>& base = AaProposedOrder();
    std::vector<std::string> rev(base.rbegin(), base.rend());
    // wlate = order + WISH_LATE + WEATHER_LAST: every card at its OWN position, 1..19, in the listed order.
    {
        AaAllOrderArmsAa a(1, 0, 0, 0, 1, 1, 0);
        int pos = 0;
        for (const std::string& n : AaWishLateOrder())
        {
            CAPTURE(n);
            const int r = p.CastOrderRank(g, DefAa(n));
            CHECK(r % 64 == 0);
            CHECK(r / 64 == ++pos);
            CHECK(p.CastOrderTierName(r) != nullptr);
        }
        CHECK(p.LandDropCastOrderRank() == 0);
        CHECK(p.CastOrderTotalByName());
        // The shared comparator realises it from the reversed proposed order and from the hand of g700's T3.
        CHECK(SortedCastsAa(g, rev) == AaWishLateOrder());
        CHECK(SortedCastsAa(g, { "Living Wish", "Feed the Clan", "Galvanic Alchemist" })
              == std::vector<std::string>{ "Feed the Clan", "Galvanic Alchemist", "Living Wish" });
        CHECK(SortedCastsAa(g, { "Living Wish", "Weather the Storm", "Staff of Domination", "Stroke of Genius" })
              == std::vector<std::string>{ "Staff of Domination", "Living Wish", "Weather the Storm", "Stroke of Genius" });
    }
    // WISH_LATE alone: the Wish after Staff; Weather keeps its proposed slot (after Witness, before Crab Umbra).
    { AaAllOrderArmsAa a(1, 0, 0, 0, 0, 1, 0); CHECK(SortedCastsAa(g, rev) == MovedAfterAa(base, "Living Wish", "Staff of Domination")); }
    // It overrides every other arm's Wish move (applied last): AURAS_FIRST / WISH_AFTER_LIFE leave wlate unchanged...
    { AaAllOrderArmsAa a(1, 1, 0, 0, 1, 1, 0); CHECK(SortedCastsAa(g, rev) == AaWishLateOrder()); }
    { AaAllOrderArmsAa a(1, 0, 1, 0, 1, 1, 0); CHECK(SortedCastsAa(g, rev) == AaWishLateOrder()); }
    { AaAllOrderArmsAa a(1, 1, 1, 0, 1, 1, 0); CHECK(SortedCastsAa(g, rev) == AaWishLateOrder()); }
    // ...and LIFE_FIRST keeps its lifegain move but loses its Wish move.
    {
        AaAllOrderArmsAa a(1, 0, 0, 1, 1, 1, 0);
        const std::vector<std::string> want = {
            "Utopia Sprawl", "Wild Growth", "Nourish", "Feed the Clan", "Trufflesnout", "Brindle Boar",
            "Elvish Harbinger", "Arbor Elf", "Accomplished Alchemist", "Ezuri, Renegade Leader", "Scholar of Athreos",
            "Eternal Witness", "Crab Umbra", "Galvanic Alchemist", "Seedcradle Witch", "Staff of Domination",
            "Living Wish", "Weather the Storm", "Stroke of Genius" };
        CHECK(SortedCastsAa(g, rev) == want);
    }
    // Every one of the 32 arm combinations keeps one position per card (a permutation of 1..19).
    for (int m = 0; m < 32; ++m)
    {
        CAPTURE(m);
        AaAllOrderArmsAa a(1, (m >> 1) & 1, (m >> 2) & 1, (m >> 3) & 1, m & 1, (m >> 4) & 1, 0);
        std::vector<int> seen;
        for (const std::string& n : base) { seen.push_back(p.CastOrderRank(g, DefAa(n)) / 64); }
        std::sort(seen.begin(), seen.end());
        for (int i = 0; i < static_cast<int>(seen.size()); ++i) { CHECK(seen[i] == i + 1); }
    }
}

TEST_CASE("Cast order, WISH_LATE: inert with the order off (=0 and unset)")
{
    const V2OffAa v2off;
    const GameState s = FreshAa();
    const AccomplishedAlchemistProvider& p = AaProv();
    const GenericProvider generic;
    for (int on : { 0, -1 })
    {
        if (on == -1 && EnvOn("MTG_AA_CAST_ORDER")) { continue; }
        AaAllOrderArmsAa a(on, 1, 1, 1, 1, 1, 0);
        for (const std::string& n : AaProposedOrder())
        {
            CAPTURE(n);
            CHECK(p.CastOrderRank(s, DefAa(n)) == generic.CastOrderRank(s, DefAa(n)));
            CHECK(p.CastOrderTierName(p.CastOrderRank(s, DefAa(n))) == nullptr);
        }
        CHECK(p.LandDropCastOrderRank() == -1);
        CHECK_FALSE(p.CastOrderTotalByName());
    }
}

TEST_CASE("Cast order, GENERIC_WEATHER_LAST (DEFAULT OFF): the generic tiers with Weather, then Stroke, last")
{
    const V2OffAa v2off;
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const AccomplishedAlchemistProvider& p = AaProv();
    const GenericProvider generic;
    // Off (=0, and unset when the env leaves it unset): the generic tiers byte for byte.
    {
        AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 0);
        CHECK(p.CastOrderRank(g, DefAa("Weather the Storm")) == 20);
        CHECK(p.CastOrderRank(g, DefAa("Stroke of Genius")) == 20);
    }
    // On: Weather 21, Stroke 22; every other card keeps its generic rank; ties stay in plan order (no name tie).
    {
        AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 1);
        for (const std::string& n : AaProposedOrder())
        {
            CAPTURE(n);
            const int r = p.CastOrderRank(g, DefAa(n));
            if (n == "Weather the Storm")     { CHECK(r == 21); CHECK(p.CastOrderTierName(r) != nullptr); }
            else if (n == "Stroke of Genius") { CHECK(r == 22); CHECK(p.CastOrderTierName(r) != nullptr); }
            else                              { CHECK(r == generic.CastOrderRank(g, DefAa(n))); }
        }
        CHECK(p.LandDropCastOrderRank() == -1);
        CHECK_FALSE(p.CastOrderTotalByName());
        // g42 / g837's shape: Weather first in hand, then the Wish -- the Wish is now cast first (one more storm copy).
        CHECK(SortedCastsAa(g, { "Weather the Storm", "Living Wish" })
              == std::vector<std::string>{ "Living Wish", "Weather the Storm" });
        CHECK(SortedCastsAa(g, { "Stroke of Genius", "Weather the Storm", "Staff of Domination", "Nourish",
                                 "Seedcradle Witch", "Living Wish", "Wild Growth" })
              == std::vector<std::string>{ "Wild Growth", "Seedcradle Witch", "Staff of Domination", "Nourish",
                                           "Living Wish", "Weather the Storm", "Stroke of Genius" });
    }
    // Inert while the order is on: every card's rank equals the order's own (alone and as walwl / wlate).
    for (int late : { 0, 1 })
    for (int wal : { 0, 1 })
    for (int wl : { 0, 1 })
    {
        CAPTURE(late); CAPTURE(wal); CAPTURE(wl);
        std::vector<int> want;
        { AaAllOrderArmsAa a(1, 0, wal, 0, wl, late, 0); for (const std::string& n : AaProposedOrder()) { want.push_back(p.CastOrderRank(g, DefAa(n))); } }
        AaAllOrderArmsAa a(1, 0, wal, 0, wl, late, 1);
        int i = 0;
        for (const std::string& n : AaProposedOrder()) { CAPTURE(n); CHECK(p.CastOrderRank(g, DefAa(n)) == want[i++]); }
    }
}

TEST_CASE("Cast order, WISH_LATE: {Living Wish, Galvanic Alchemist} off an Alchemist turn -- the mechanism probe")
{
    // A MECHANISM PROBE (ledger, "Re-measurement on current play (2026-10-22)", g700 T3), recorded because its answer
    // NARROWED the root cause, like the bootstrap probe above. An untapped, non-sick Accomplished Alchemist with 6 life
    // gained this turn and `forests` untapped Forests; Living Wish {1}{G} + Galvanic Alchemist {2}{U} in hand, the Wish
    // first in hand; the only blue is the Alchemist's one-colour tap. A plan holding BOTH is realised in every arm, the
    // Wish-first walwl included (the payment keeps the tap blue even with one Forest), so walwl's g700 / g937 loss is
    // not a payment failure inside one cast list: it is in the longer turn (Nourish, Wish -> Galvanic, then a second
    // Wish ranked ahead of the fetched Galvanic in the continuation) and in how that re-prices the search's choices.
    // Counts, over every enumerated plan, the worlds (rollout, executor) in which BOTH left the hand.
    auto realised = [](int forests)
    {
        GameState s = FreshAa();
        s.deck_reads_lifegain_in_play = true;
        s.players[0].life_gained_this_turn = 6;
        PutAa(s, "Accomplished Alchemist");
        for (int k = 0; k < forests; ++k) { PutAa(s, "Forest"); }
        HandAa(s, "Living Wish");
        HandAa(s, "Galvanic Alchemist");
        for (const std::string& n : kAaSide) { SideAa(s, n); }
        s.m_provider = &AaProv();
        int best = -1;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (CastOfAa(p, "Living Wish") == nullptr || CastOfAa(p, "Galvanic Alchemist") == nullptr) { continue; }
            const auto [ro, ex] = BothWorldsAa(s, p);
            int n = 0;
            for (const GameState* w : { &ro, &ex })
            {
                bool held = false;
                for (const Card& c : w->players[0].hand)
                { if (c.m_name.str() == "Living Wish" || c.m_name.str() == "Galvanic Alchemist") { held = true; } }
                if (!held) { ++n; }
            }
            best = std::max(best, n);
        }
        return best;
    };
    for (int forests : { 2, 1 })
    {
        int gen = 0, walwl = 0, wlate = 0;
        { AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 0); gen = realised(forests); }
        { AaAllOrderArmsAa a(1, 0, 1, 0, 1, 0, 0); walwl = realised(forests); }
        { AaAllOrderArmsAa a(1, 0, 0, 0, 1, 1, 0); wlate = realised(forests); }
        MESSAGE("forests=" << forests << " both cast, worlds: generic=" << gen << " walwl=" << walwl << " wlate=" << wlate);
        CHECK(gen == 2);     // generic: the creature (10) before the Wish (20)
        CHECK(walwl == 2);   // walwl: the Wish first, and still realised -- see above
        CHECK(wlate == 2);   // WISH_LATE: Galvanic before the Wish
    }
}

TEST_CASE("Cast order, GENERIC_WEATHER_ONLY_LAST (DEFAULT OFF): the generic tiers with Weather alone last; Stroke stays")
{
    const V2OffAa v2off;
    struct GwArmAa
    {
        std::int8_t saved;
        explicit GwArmAa(int v) : saved(heurarm::t_arm[heurarm::AA_GENERIC_WEATHER_ONLY_LAST])
        { heurarm::t_arm[heurarm::AA_GENERIC_WEATHER_ONLY_LAST] = static_cast<std::int8_t>(v); }
        ~GwArmAa() { heurarm::t_arm[heurarm::AA_GENERIC_WEATHER_ONLY_LAST] = saved; }
    };
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const AccomplishedAlchemistProvider& p = AaProv();
    const GenericProvider generic;
    // Off (=0, and unset when the env leaves it unset): the generic tiers byte for byte.
    for (int v : { 0, -1 })
    {
        if (v == -1 && EnvOn("MTG_AA_GENERIC_WEATHER_ONLY_LAST")) { continue; }
        AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 0);
        GwArmAa w(v);
        for (const std::string& n : AaProposedOrder())
        { CAPTURE(n); CHECK(p.CastOrderRank(g, DefAa(n)) == generic.CastOrderRank(g, DefAa(n))); }
    }
    // On: Weather 21; Stroke keeps 20; every other card keeps its generic rank; ties stay in plan order.
    {
        AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 0);
        GwArmAa w(1);
        for (const std::string& n : AaProposedOrder())
        {
            CAPTURE(n);
            const int r = p.CastOrderRank(g, DefAa(n));
            if (n == "Weather the Storm") { CHECK(r == 21); CHECK(p.CastOrderTierName(r) != nullptr); }
            else                          { CHECK(r == generic.CastOrderRank(g, DefAa(n))); }
        }
        CHECK(p.CastOrderRank(g, DefAa("Stroke of Genius")) == 20);
        CHECK(p.CastOrderTierName(22) == nullptr);
        CHECK(p.LandDropCastOrderRank() == -1);
        CHECK_FALSE(p.CastOrderTotalByName());
        CHECK(SortedCastsAa(g, { "Weather the Storm", "Living Wish" })
              == std::vector<std::string>{ "Living Wish", "Weather the Storm" });
        CHECK(SortedCastsAa(g, { "Weather the Storm", "Stroke of Genius" })
              == std::vector<std::string>{ "Stroke of Genius", "Weather the Storm" });
        // Stroke stays where the hand had it among the noncreatures (here first); only Weather moves.
        CHECK(SortedCastsAa(g, { "Stroke of Genius", "Weather the Storm", "Staff of Domination", "Nourish",
                                 "Seedcradle Witch", "Living Wish", "Wild Growth" })
              == std::vector<std::string>{ "Wild Growth", "Seedcradle Witch", "Stroke of Genius", "Staff of Domination",
                                           "Nourish", "Living Wish", "Weather the Storm" });
    }
    // Both generic arms on: GENERIC_WEATHER_LAST (the superset) wins -- Stroke 22.
    {
        AaAllOrderArmsAa a(0, 0, 0, 0, 0, 0, 1);
        GwArmAa w(1);
        CHECK(p.CastOrderRank(g, DefAa("Weather the Storm")) == 21);
        CHECK(p.CastOrderRank(g, DefAa("Stroke of Genius")) == 22);
    }
    // Inert while the order is on: every card's rank equals the order's own (alone, walwl, wlate).
    for (int late : { 0, 1 })
    for (int wal : { 0, 1 })
    for (int wl : { 0, 1 })
    {
        CAPTURE(late); CAPTURE(wal); CAPTURE(wl);
        std::vector<int> want;
        {
            AaAllOrderArmsAa a(1, 0, wal, 0, wl, late, 0);
            GwArmAa w(0);
            for (const std::string& n : AaProposedOrder()) { want.push_back(p.CastOrderRank(g, DefAa(n))); }
        }
        AaAllOrderArmsAa a(1, 0, wal, 0, wl, late, 0);
        GwArmAa w(1);
        int i = 0;
        for (const std::string& n : AaProposedOrder()) { CAPTURE(n); CHECK(p.CastOrderRank(g, DefAa(n)) == want[i++]); }
    }
}

// ---- THE USER'S WEATHER RULE (2026-10-22): MTG_AA_GENERIC_WEATHER_FLEX (DEFAULT OFF) / MTG_AA_CAST_ORDER_V2 (DEFAULT ON, USER 2026-11-19) ----
// USER: "Weather the Storm needs to be flexible. For example, a common play would be spell, Weather the Storm + tap
// alchemist for 6 using that to play Staff of Domination and untap Alchemist. You cannot do that with it just at the
// end. I would say the untappers should be possible to do before or after it (depending on mana)." Ledger, "Round 3".
namespace
{
struct FlexArmsAa
{
    static constexpr int kN = 4;
    std::int8_t saved[kN];
    static constexpr heurarm::Slot kSlots[kN] = { heurarm::AA_CAST_ORDER, heurarm::AA_GENERIC_WEATHER_ONLY_LAST,
                                                  heurarm::AA_GENERIC_WEATHER_FLEX, heurarm::AA_CAST_ORDER_V2 };
    FlexArmsAa(int order, int gw, int gwf, int v2)
    {
        const int v[kN] = { order, gw, gwf, v2 };
        for (int i = 0; i < kN; ++i)
        { saved[i] = heurarm::t_arm[kSlots[i]]; heurarm::t_arm[kSlots[i]] = static_cast<std::int8_t>(v[i]); }
    }
    ~FlexArmsAa() { for (int i = 0; i < kN; ++i) { heurarm::t_arm[kSlots[i]] = saved[i]; } }
};

Action PaidCastAa(const std::string& name)
{
    Action a;
    a.kind      = Action::Kind::CastFromHand;
    a.card_name = name;
    a.def       = &DefAa(name);
    a.cost      = DefAa(name).card.m_mana_cost;
    return a;
}

// The realised order of a cast list: the shared comparator, then the deck's arrangement -- what both apply
// worlds do (ApplyPlanDirect / AIEngine::TakeTurn).
std::vector<std::string> ArrangedCastsAa(const GameState& s, const std::vector<std::string>& hand_order)
{
    std::vector<Action> acts;
    for (const std::string& n : hand_order) { acts.push_back(PaidCastAa(n)); }
    std::vector<int> ord;
    for (int i = 0; i < static_cast<int>(acts.size()); ++i) { ord.push_back(i); }
    std::stable_sort(ord.begin(), ord.end(), [&](int x, int y) { return CastOrderLess(s, acts[x], acts[y]); });
    ApplyDeckCastArrangement(s, acts, ord);
    std::vector<std::string> out;
    for (int i : ord) { out.push_back(acts[i].card_name.str()); }
    return out;
}

int WalkAa(const GameState& s, const std::vector<std::string>& order, bool* early)
{
    std::vector<Action> acts;
    std::vector<int> ord;
    for (const std::string& n : order) { ord.push_back(static_cast<int>(acts.size())); acts.push_back(PaidCastAa(n)); }
    return LifeScaledOrderWalk(s, acts, ord, early);
}

// 3 Forests + an untapped, unsick Accomplished Alchemist: the USER's "spell, Weather" board.
GameState FlexBoardAa(int forests)
{
    GameState s = FreshAa();
    for (int k = 0; k < forests; ++k) { PutAa(s, "Forest"); }
    PutAa(s, "Accomplished Alchemist");
    s.m_provider = &AaProv();
    return s;
}
}   // namespace

TEST_CASE("Weather flex: the exact walk credits the Alchemist late, for the life gained by then (storm copies included)")
{
    // Crab Umbra {U} on three Forests: only the Alchemist makes blue.
    GameState s = FlexBoardAa(3);
    bool early = false;
    // Umbra ahead of Weather: the Alchemist taps for 1 blue BEFORE the life -- pays, but early.
    CHECK(WalkAa(s, { "Arbor Elf", "Crab Umbra", "Weather the Storm" }, &early) < 0);
    CHECK(early);
    // Umbra behind Weather: Arbor Elf + Weather off the Forests (storm 2 -> 6 life), the Alchemist taps for six blue.
    CHECK(WalkAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" }, &early) < 0);
    CHECK_FALSE(early);
    // Staff of Domination {3}: payable ONLY off the Alchemist's six (Forests 3: Arbor 1 + Weather 2).
    CHECK(WalkAa(s, { "Arbor Elf", "Weather the Storm", "Staff of Domination" }, &early) < 0);
    CHECK_FALSE(early);
    CHECK(WalkAa(s, { "Arbor Elf", "Staff of Domination", "Weather the Storm" }, &early) >= 0);   // Alchemist 1 + 2 Forests, Weather short
    // Weather ALONE first: storm 1 -> X = 3 -> Staff exactly; two Forests left over for nothing.
    {
        GameState t = FlexBoardAa(2);
        CHECK(WalkAa(t, { "Weather the Storm", "Staff of Domination" }, &early) < 0);
        CHECK_FALSE(early);
        CHECK(WalkAa(t, { "Weather the Storm", "Galvanic Alchemist" }, &early) < 0);   // X = 3 blue: {2}{U}
        CHECK(WalkAa(t, { "Weather the Storm", "Stroke of Genius" }, &early) < 0);     // printed {2}{U} (X = 0)
    }
    // Life already gained this turn counts, and a plain lifegain spell adds to it: Nourish (6) + Weather (storm 2:
    // 6) = 12 -> Staff (3) and Galvanic (3) both off one tap.
    {
        GameState t = FlexBoardAa(4);
        CHECK(WalkAa(t, { "Nourish", "Weather the Storm", "Staff of Domination", "Galvanic Alchemist" }, &early) < 0);
        CHECK_FALSE(early);
    }
    // No Alchemist on the board: the walk is the plain exact walk (nothing is held, nothing credited).
    {
        GameState t = FreshAa();
        for (int k = 0; k < 3; ++k) { PutAa(t, "Forest"); }
        t.m_provider = &AaProv();
        CHECK(WalkAa(t, { "Arbor Elf", "Weather the Storm", "Crab Umbra" }, &early) >= 0);
        CHECK_FALSE(early);
    }
    // A SICK Alchemist cannot tap: held nowhere, credited nowhere.
    {
        GameState t = FreshAa();
        for (int k = 0; k < 3; ++k) { PutAa(t, "Forest"); }
        PutAa(t, "Accomplished Alchemist", /*sick=*/true);
        t.m_provider = &AaProv();
        CHECK(WalkAa(t, { "Arbor Elf", "Weather the Storm", "Crab Umbra" }, &early) >= 0);
    }
}

TEST_CASE("Weather flex (DEFAULT OFF): Weather preferred last; an untapper moves behind it only when the mana needs it")
{
    // Off / gw: the plain ranks. gw puts Crab Umbra ahead of Weather and the Alchemist burns for one blue.
    {
        GameState s = FlexBoardAa(3);
        FlexArmsAa a(0, 1, 0, 0);
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Crab Umbra", "Weather the Storm" });
    }
    // gwf: the same rank (Weather 21) ...
    {
        GameState s = FlexBoardAa(3);
        FlexArmsAa a(0, 0, 1, 0);
        CHECK(AaProv().CastOrderRank(s, DefAa("Weather the Storm")) == 21);
        CHECK(AaProv().CastOrderRank(s, DefAa("Crab Umbra")) == 20);
        CHECK(AaProv().CastOrderTierName(21) != nullptr);
        // ... and the ladder: Umbra needs the Alchemist's blue, so it goes behind Weather and is paid from its six.
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Weather the Storm", "Crab Umbra" });
        CHECK(ArrangedCastsAa(s, { "Crab Umbra", "Weather the Storm", "Arbor Elf" })
              == std::vector<std::string>{ "Arbor Elf", "Weather the Storm", "Crab Umbra" });
        // Galvanic Alchemist (a creature, generic tier 10: ahead of Weather in EVERY generic arm) the same way.
        GameState g = FlexBoardAa(5);
        CHECK(ArrangedCastsAa(g, { "Arbor Elf", "Weather the Storm", "Galvanic Alchemist" })
              == std::vector<std::string>{ "Arbor Elf", "Weather the Storm", "Galvanic Alchemist" });
    }
    // gwf, the mana is THERE (an Island pays the Umbra): the preferred order stands -- Umbra stays a storm copy.
    {
        GameState s = FlexBoardAa(3);
        PutAa(s, "Island");
        FlexArmsAa a(0, 0, 1, 0);
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Crab Umbra", "Weather the Storm" });
    }
    // gwf, two untappers, only ONE needs the Alchemist: the fewest move. Staff {3} off Forests, Umbra off the six.
    {
        GameState s = FlexBoardAa(6);
        FlexArmsAa a(0, 0, 1, 0);
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Staff of Domination", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Staff of Domination", "Weather the Storm", "Crab Umbra" });
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra", "Staff of Domination" })
              == std::vector<std::string>{ "Arbor Elf", "Staff of Domination", "Weather the Storm", "Crab Umbra" });
    }
    // gwf, no Alchemist: nothing to fund, nothing moves.
    {
        GameState s = FreshAa();
        for (int k = 0; k < 3; ++k) { PutAa(s, "Forest"); }
        s.m_provider = &AaProv();
        FlexArmsAa a(0, 0, 1, 0);
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Crab Umbra", "Weather the Storm" });
    }
    // Inert with gwf off (=0 and unset) and v2 explicitly off (=0; v2 is DEFAULT ON since the USER's 2026-11-19
    // adoption, so "unset" no longer means off for it): the arrangement is the identity, the walk hook off.
    for (int v : { 0, -1 })
    {
        if (v == -1 && EnvOn("MTG_AA_GENERIC_WEATHER_FLEX")) { continue; }
        GameState s = FlexBoardAa(3);
        FlexArmsAa a(0, 1, v, 0);
        CHECK(ArrangedCastsAa(s, { "Arbor Elf", "Weather the Storm", "Crab Umbra" })
              == std::vector<std::string>{ "Arbor Elf", "Crab Umbra", "Weather the Storm" });
        CHECK_FALSE(AaProv().LifeScaledManaInOrderWalk());
        CHECK_FALSE(AaProv().ExactOrderWalk());
    }
}

TEST_CASE("Weather flex: the USER's line realised as ONE cast list -- spell, Weather, the Alchemist's six blue for Crab Umbra, then the loop kills (both worlds)")
{
    // 3 Forests + Alchemist; hand Arbor Elf, Weather, Crab Umbra, Stroke; the opponent's library is 30. The plan
    // {Arbor Elf, Weather, Umbra -> Alchemist} is enumerated in every arm (3 Forests + the Alchemist's 1 = 4 mana).
    // gw realises Umbra first (the Alchemist burns for one blue before the life): no loop, no kill this turn.
    // gwf realises Weather first (storm 2 -> 6 life), the Alchemist taps for six blue, Umbra resolves on it with five
    // floating, and the site-9 continuation loops the Umbra to Stroke's lethal X -- in BOTH worlds.
    GameState s = FlexBoardAa(3);
    HandAa(s, "Arbor Elf");
    HandAa(s, "Weather the Storm");
    HandAa(s, "Crab Umbra");
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 30);
    auto wins = [&](int& n_plans) -> int
    {
        int best = 0;
        n_plans = 0;
        for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
        {
            if (CastOfAa(p, "Arbor Elf") == nullptr || CastOfAa(p, "Weather the Storm") == nullptr
                || CastOfAa(p, "Crab Umbra") == nullptr) { continue; }
            bool route = false;
            for (const Action& a : p.actions) { if (a.kind == Action::Kind::ComboRoute) { route = true; } }
            if (route) { continue; }   // the cast LIST's own line, not the Combo Off route's walk
            ++n_plans;
            const auto [ro, ex] = BothWorldsAa(s, p);
            best = std::max(best, (OpponentHasLost(ro) ? 1 : 0) + (OpponentHasLost(ex) ? 1 : 0));
        }
        return best;
    };
    int n_gw = 0, n_gwf = 0;
    int gw = 0, gwf = 0;
    { FlexArmsAa a(0, 1, 0, 0); gw = wins(n_gw); }
    { FlexArmsAa a(0, 0, 1, 0); gwf = wins(n_gwf); }
    MESSAGE("plans " << n_gw << "/" << n_gwf << " worlds won: gw=" << gw << " gwf=" << gwf);
    REQUIRE(n_gw > 0);
    REQUIRE(n_gwf > 0);
    CHECK(gw == 0);
    CHECK(gwf == 2);
}

TEST_CASE("Cast order V2 (DEFAULT OFF): one list of casts and activations, the land drop first, Scholar at the finish")
{
    GameState g = FreshAa();
    g.m_provider = &AaProv();
    const AccomplishedAlchemistProvider& p = AaProv();
    // The SETUP casts, positions 2..20 (USER 2026-11-18: Scholar of Athreos moved to the finish).
    const std::vector<std::string> setup = {
        "Utopia Sprawl", "Wild Growth", "Arbor Elf", "Elvish Harbinger", "Accomplished Alchemist", "Galvanic Alchemist",
        "Seedcradle Witch", "Ezuri, Renegade Leader", "Trufflesnout", "Brindle Boar", "Living Wish",
        "Nourish", "Feed the Clan", "Eternal Witness", "Stroke of Genius", "Crab Umbra", "Staff of Domination",
        "Weather the Storm" };
    std::vector<std::string> v2 = setup;
    v2.push_back("Scholar of Athreos");
    {
        FlexArmsAa a(0, 0, 0, 1);
        CHECK(p.LandDropCastOrderRank() == 64);
        int pos = 1;
        for (const std::string& n : setup)
        {
            CAPTURE(n);
            const int r = p.CastOrderRank(g, DefAa(n));
            CHECK(r == ++pos * 64);
            CHECK(p.CastOrderTierName(r) != nullptr);
        }
        // Then the board activations (positions 20..25), Stroke at the opponent (26), Scholar's cast (27), its drain.
        const int weather = p.CastOrderRank(g, DefAa("Weather the Storm"));
        const int scholar = p.CastOrderRank(g, DefAa("Scholar of Athreos"));
        CHECK(scholar == 27 * 64);
        CHECK(scholar > weather);
        CHECK(p.CastOrderTierName(scholar) != nullptr);
        CHECK(p.CastOrderTotalByName());
        std::vector<std::string> rev(v2.rbegin(), v2.rend());
        CHECK(SortedCastsAa(g, rev) == v2);
        // V2 overrides the PROPOSED order and the generic arms.
        { FlexArmsAa b(1, 1, 1, 1); CHECK(SortedCastsAa(g, rev) == v2); }
        // Stroke at the opponent: the kill, after every setup cast (Weather included), before Scholar's cast; as a
        // dig, its own slot.
        Action dig = PaidCastAa("Stroke of Genius");
        Action kill = dig;
        kill.draw_target = 1;
        const int stroke = p.CastOrderRank(g, DefAa("Stroke of Genius"));
        CHECK(p.CastOrderActionRank(g, dig, stroke) == stroke);
        CHECK(p.CastOrderActionRank(g, kill, stroke) == 26 * 64);
        CHECK(p.CastOrderActionRank(g, kill, stroke) > weather);
        CHECK(p.CastOrderActionRank(g, kill, stroke) < scholar);
        CHECK(p.CastOrderTierName(26 * 64) != nullptr);
    }
    // Off: the generic tiers, and the action rank untouched.
    {
        FlexArmsAa a(0, 0, 0, 0);
        const GenericProvider generic;
        for (const std::string& n : v2) { CAPTURE(n); CHECK(p.CastOrderRank(g, DefAa(n)) == generic.CastOrderRank(g, DefAa(n))); }
        Action kill = PaidCastAa("Stroke of Genius");
        kill.draw_target = 1;
        CHECK(p.CastOrderActionRank(g, kill, 20) == 20);
        CHECK(p.LandDropCastOrderRank() == -1);
    }
}

TEST_CASE("Cast order V2: the board activations -- life, then untap the Alchemist cheapest first, then finish, then combat pumps")
{
    GameState s = FreshAa();
    s.m_provider = &AaProv();
    const int alch = PutAa(s, "Accomplished Alchemist");
    const int harb = PutAa(s, "Elvish Harbinger");
    auto act = [&](const std::string& card, Action::Kind k, int shape, int target, Action::AbilityMode m)
    {
        Action a;
        a.kind          = k;
        a.card_name     = card;
        a.def           = &DefAa(card);
        a.gy_exile_mode = shape;
        a.sac_victim_id = target;
        a.ability_mode  = m;
        return a;
    };
    using K = Action::Kind;
    using M = Action::AbilityMode;
    const Action boar   = act("Brindle Boar", K::SacCreatureOutlet, 0, 0, M::None);
    const Action sgain  = act("Staff of Domination", K::ActivatePermAbility, 0, 0, M::TapLifegain);
    const Action umbra  = act("Crab Umbra", K::ActivateUntap, 1, alch, M::None);
    const Action galv   = act("Galvanic Alchemist", K::ActivateUntap, 2, alch, M::None);
    const Action suntap = act("Staff of Domination", K::ActivateUntap, 3, alch, M::None);
    const Action witch  = act("Seedcradle Witch", K::ActivateUntap, 4, alch, M::None);
    const Action wpump  = act("Seedcradle Witch", K::ActivateUntap, 4, harb, M::None);
    const Action drain  = act("Scholar of Athreos", K::ActivatePermAbility, 0, 0, M::Drain);
    const Action sdraw  = act("Staff of Domination", K::ActivatePermAbility, 0, 0, M::TapDraw);
    const Action ezuri  = act("Ezuri, Renegade Leader", K::ActivatePump, 0, 0, M::None);
    const AccomplishedAlchemistProvider& p = AaProv();
    auto r = [&](const Action& a) { return p.ActivationOrderRankForAction(s, *a.def, a); };
    {
        FlexArmsAa on(0, 0, 0, 1);
        // Their steps of the ONE list (after Weather the Storm at 20): Scholar's cast (27) sits between Stroke at
        // the opponent (26) and its drain.
        CHECK(r(boar) == 20);
        CHECK(r(sgain) == 21);
        CHECK(r(umbra) == 22);
        CHECK(r(galv) == 23);
        CHECK(r(suntap) == 24);
        CHECK(r(witch) == 25);
        CHECK(r(drain) == 28);
        CHECK(r(sdraw) == 29);
        CHECK(r(ezuri) == 30);
        CHECK(r(wpump) == 31);
        // Both trailing passes sort by it (one shared definition): a shuffled pass comes out in the numbering.
        std::vector<Action> pass = { wpump, ezuri, sdraw, drain, witch, suntap, galv, umbra, sgain, boar };
        TurnSolver::OrderTrailingActivations(s, pass);
        std::vector<int> got;
        for (const Action& a : pass) { got.push_back(r(a)); }
        CHECK(std::is_sorted(got.begin(), got.end()));
    }
    {
        FlexArmsAa off(0, 0, 0, 0);
        for (const Action* a : { &boar, &sgain, &umbra, &galv, &suntap, &witch, &wpump, &drain, &sdraw, &ezuri })
        { CHECK(r(*a) == 0); }
    }
}

TEST_CASE("Weather flex: the Alchemist's six float the colour of the untapper the line casts (Galvanic + an Island, both worlds)")
{
    // 4 Forests + an Island + the Alchemist; hand Arbor Elf, Weather, Galvanic Alchemist, Stroke; the opponent's
    // library is 30. The ladder casts Galvanic after Weather; the payer pays its {U} with the Island and its {2} with
    // a Forest and the Alchemist's six. Before the fix the surplus floated WHITE (prod[0]) and the granted {2}{U}
    // untap had no blue: no loop. Now the burst floats the colour Galvanic's untap needs, and the plan kills this
    // turn in BOTH worlds.
    GameState s = FlexBoardAa(4);
    PutAa(s, "Island");
    HandAa(s, "Arbor Elf");
    HandAa(s, "Weather the Storm");
    HandAa(s, "Galvanic Alchemist");
    HandAa(s, "Stroke of Genius");
    DealOppAa(s, 30);
    FlexArmsAa a(0, 0, 1, 0);
    int n = 0, best = 0;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        if (CastOfAa(p, "Arbor Elf") == nullptr || CastOfAa(p, "Weather the Storm") == nullptr
            || CastOfAa(p, "Galvanic Alchemist") == nullptr) { continue; }
        bool route = false;
        for (const Action& x : p.actions) { if (x.kind == Action::Kind::ComboRoute) { route = true; } }
        if (route) { continue; }
        ++n;
        const auto [ro, ex] = BothWorldsAa(s, p);
        best = std::max(best, (OpponentHasLost(ro) ? 1 : 0) + (OpponentHasLost(ex) ? 1 : 0));
    }
    REQUIRE(n > 0);
    CHECK(best == 2);
}

// ---- THE ACTIVATED UNTAP'S REFUND (MTG_BP_UNTAP_FLOAT; 2026-11-19, docs/design/aa-staff-in-hand-loop-cast-draw.md) ----
// A GENERIC self-funding untap (no provider loop need, GenericProvider): Crab Umbra on an Alchemist at X = 4 nets
// +1 per activation, but every cast of a plan is applied BEFORE its trailing activations, so the mana an untap
// refunds was spendable by nothing -- and with no new activation key the site-9 delta rule never re-planned
// onto it. The refund float is that key now: "untap once, then cast a 5-drop off the float + a fresh Alchemist
// tap" is a searched line where the pre-loop pool (4) pays no 5-drop at all.
namespace
{
struct UntapFloatArmAa
{
    std::int8_t prev;
    explicit UntapFloatArmAa(bool on) : prev(heurarm::t_arm[heurarm::BP_UNTAP_FLOAT])
    { heurarm::t_arm[heurarm::BP_UNTAP_FLOAT] = on ? 1 : 0; }
    ~UntapFloatArmAa() { heurarm::t_arm[heurarm::BP_UNTAP_FLOAT] = prev; }
};

GameState UntapFloatBoardAa(int* alch_out, int* umbra_out)
{
    GameState s = FreshAa();
    const int alch  = PutAa(s, "Accomplished Alchemist");
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 4;   // X = 4 against {2}{U}: +1 per activation
    HandAa(s, "Kalonian Hydra");              // {3}{G}{G} -- one more than the pre-loop pool
    s.m_provider = nullptr;                   // GenericProvider: no loop need, no kUntapLoopToNeed
    if (alch_out)  { *alch_out = alch; }
    if (umbra_out) { *umbra_out = umbra; }
    return s;
}

bool HasPermanentAa(const GameState& s, const std::string& name)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_name.str() == name) { return true; } }
    return false;
}

// Does any site-9 continuation of the single-untap base plan cast the Hydra in BOTH worlds?
bool UntapThenHydraBothAa(const GameState& s)
{
    for (const TurnSolver::Plan& base : TurnSolver::EnumerateMainPlans(s, true))
    {
        const Action* a = OnlyActionAa(base, Action::Kind::ActivateUntap);
        if (a == nullptr || a->chosen_x != 1 || base.bp_choice >= 0) { continue; }
        for (int k = 0; k < 16; ++k)
        {
            TurnSolver::Plan p = base;
            p.bp_choice = k;
            p.bp_at     = 0;
            const auto both = BothWorldsAa(s, p);
            if (HasPermanentAa(both.first, "Kalonian Hydra") && HasPermanentAa(both.second, "Kalonian Hydra"))
            { return true; }
        }
    }
    return false;
}
}   // namespace

TEST_CASE("Untap refund float: an activated untap's net mana is a NEW site-9 key (generic, no loop need)")
{
    int alch = 0, umbra = 0;
    const GameState s = UntapFloatBoardAa(&alch, &umbra);
    CHECK(ComputeUntapLoopNeed(s, 0).payoff == kLoopPayNone);
    const std::vector<uint64_t> pre = TurnSolver::SnapshotActivatableAbilities(s);
    GameState t = s;
    REQUIRE(ApplyActivatedUntap(t, 0, kUntapEnchanted, umbra, alch, 1) == 1);
    CHECK(t.floating_mana.Total() == 1);
    CHECK_FALSE(ByNumAa(t, alch)->tapped);
    {
        UntapFloatArmAa on(true);
        CHECK(TurnSolver::PostEntryActivationPending(t, pre));             // the refund: re-plan
        const std::vector<uint64_t> pre1 = TurnSolver::SnapshotActivatableAbilities(t);
        CHECK_FALSE(TurnSolver::PostEntryActivationPending(t, pre1));      // the same float: nothing new
        GameState u = t;
        REQUIRE(ApplyActivatedUntap(u, 0, kUntapEnchanted, umbra, alch, 1) == 1);
        CHECK(TurnSolver::PostEntryActivationPending(u, pre1));            // a further refund: re-plan again
        GameState v = t;
        MutAa(v, alch)->tapped = true;
        CHECK_FALSE(TurnSolver::PostEntryActivationPending(v, pre));       // tapped: no live loop to refund
    }
    {
        UntapFloatArmAa off(false);
        CHECK_FALSE(TurnSolver::PostEntryActivationPending(t, pre));       // =0: the pre-2026-11-19 gate
    }
}

TEST_CASE("Untap refund float: untap once, then the continuation casts a 5-drop off the float -- both worlds")
{
    const GameState s = UntapFloatBoardAa(nullptr, nullptr);
    {
        UntapFloatArmAa on(true);
        CHECK(UntapThenHydraBothAa(s));
    }
    {
        UntapFloatArmAa off(false);
        CHECK_FALSE(UntapThenHydraBothAa(s));   // the hole: no continuation, so the refund was never spendable
    }
}

TEST_CASE("Untap refund float: the key stops at the dearest thing the float could buy (a self-funding loop ends)")
{
    // Nothing to buy (empty hand, no mana-costed ability): a refund arms nothing, so a self-funding loop does not
    // re-open site 9 on every activation (it used to: ~100 re-opens to MTG_SITE9_REOPEN's ceiling, float 202).
    GameState s = FreshAa();
    const int alch  = PutAa(s, "Accomplished Alchemist");
    const int umbra = AttachAa(s, "Crab Umbra", alch);
    s.players[0].life_gained_this_turn = 4;
    s.m_provider = nullptr;
    UntapFloatArmAa on(true);
    const std::vector<uint64_t> pre = TurnSolver::SnapshotActivatableAbilities(s);
    GameState t = s;
    REQUIRE(ApplyActivatedUntap(t, 0, kUntapEnchanted, umbra, alch, 1) == 1);
    CHECK(t.floating_mana.Total() == 1);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(t, pre));

    // With a 5-drop in hand: each refund below 5 re-plans; at 5 the float buys everything it ever could, so a
    // sixth mana arms nothing.
    int a2 = 0, u2 = 0;
    GameState h = UntapFloatBoardAa(&a2, &u2);
    REQUIRE(ApplyActivatedUntap(h, 0, kUntapEnchanted, u2, a2, 5) == 5);
    CHECK(h.floating_mana.Total() == 5);
    const std::vector<uint64_t> pre5 = TurnSolver::SnapshotActivatableAbilities(h);
    GameState h6 = h;
    REQUIRE(ApplyActivatedUntap(h6, 0, kUntapEnchanted, u2, a2, 1) == 1);
    CHECK_FALSE(TurnSolver::PostEntryActivationPending(h6, pre5));
}

// ---- THE UMBRA GOES ON THE ALCHEMIST (USER 2026-11-20; AccomplishedAlchemistProvider::CreatureAuraHostRank) -------
// "Just have a heuristic specific to the deck and we are done. Obviously in this deck Accomplished Alchemist is the
// target." The deck's provider ranks an untap Aura on a life-scaled mana creature first (AuraHostKey::combo); every
// consumer of the shared ranking reads it, including the late-bound host walk's fast path, which used to read only
// the dork tie-break -- so before, no plan put the Umbra on the Alchemist (seed 12345681 T3).
namespace
{
struct LateBindArmAa
{
    std::int8_t prev;
    explicit LateBindArmAa(bool on) : prev(heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND])
    { heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND] = on ? 1 : 0; }
    ~LateBindArmAa() { heurarm::t_arm[heurarm::AURA_HOST_LATE_BIND] = prev; }
};
// The hosts of the base plans that cast the Umbra and exactly `n` actions in all.
std::set<int> UmbraHostsAa(const std::vector<TurnSolver::Plan>& plans, std::size_t n)
{
    std::set<int> hosts;
    for (const TurnSolver::Plan& p : plans)
    {
        if (p.bp_choice >= 0 || p.actions.size() != n) { continue; }
        const Action* a = CastOfAa(p, "Crab Umbra");
        if (a != nullptr) { hosts.insert(a->enchant_target); }
    }
    return hosts;
}
}   // namespace

TEST_CASE("Crab Umbra host: the deck's provider puts it on the Alchemist; the generic ranking does not")
{
    GameState s = FreshAa();
    PutAa(s, "Island");
    const int alch = PutAa(s, "Accomplished Alchemist");     // the loop host
    const int elf  = PutAa(s, "Arbor Elf");                  // a mana creature
    PutAa(s, "Galvanic Alchemist");                          // a non-dork body: the generic ranking's pick
    s.players[0].life_gained_this_turn = 4;
    HandAa(s, "Crab Umbra");
    for (int lb = 0; lb < 2; ++lb)
    {
        LateBindArmAa arm(lb == 1);
        s.m_provider = &AaProv();
        CHECK_MESSAGE(UmbraHostsAa(TurnSolver::EnumerateMainPlans(s, true), 1) == std::set<int>{ alch }, "late-bind ", lb);
        s.m_provider = nullptr;                              // GenericProvider: the USER's 2026-10-06 ranking alone
        const std::set<int> g = UmbraHostsAa(TurnSolver::EnumerateMainPlans(s, true), 1);
        CHECK_MESSAGE(g.size() == 1, "late-bind ", lb);
        CHECK_MESSAGE(g.count(alch) == 0, "late-bind ", lb);
        CHECK_MESSAGE(g.count(elf) == 0, "late-bind ", lb);  // "fewer Auras on creature mana sources"
    }
}

TEST_CASE("Crab Umbra host: an Alchemist cast earlier in the same plan takes it; otherwise the generic ranking")
{
    GameState s = FreshAa();
    s.m_provider = &AaProv();
    for (int k = 0; k < 5; ++k) { PutAa(s, "Forest"); }
    PutAa(s, "Island");
    PutAa(s, "Galvanic Alchemist");                          // the generic ranking's pick (not a mana creature)
    HandAa(s, "Crab Umbra");
    HandAa(s, "Accomplished Alchemist");
    const int hand_alch = s.players[0].hand.back().m_number;
    for (int lb = 0; lb < 2; ++lb)
    {
        LateBindArmAa arm(lb == 1);
        const std::vector<TurnSolver::Plan> plans = TurnSolver::EnumerateMainPlans(s, true);
        bool both = false;
        for (const TurnSolver::Plan& p : plans)
        {
            if (p.bp_choice >= 0 || p.actions.size() != 2 || CastOfAa(p, "Accomplished Alchemist") == nullptr) { continue; }
            const Action* u = CastOfAa(p, "Crab Umbra");
            if (u == nullptr) { continue; }
            both = true;
            CHECK_MESSAGE(u->enchant_target == hand_alch, "late-bind ", lb);
        }
        CHECK_MESSAGE(both, "late-bind ", lb);
        const std::set<int> alone = UmbraHostsAa(plans, 1);  // no Alchemist in the plan: the generic ranking
        CHECK_MESSAGE(alone.size() == 1, "late-bind ", lb);
        CHECK_MESSAGE(alone.count(hand_alch) == 0, "late-bind ", lb);
    }
}
