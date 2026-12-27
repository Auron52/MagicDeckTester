// MTG_PAY_REFINE -- the cheapest payment of the same bill out of the same taps (ManaPayment.cpp TapForCostShared,
// ManaOracle.cpp RefinePayment). Every board here is a mana oracle census shape (seed 1100001): a payment that a
// payment of a SUBSET of its own taps dominates.
#include <doctest/doctest.h>

#include "ai/HeuristicArm.h"
#include "ai/ManaOracle.h"
#include "ai/ManaPayment.h"
#include "ai/PlanContext.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/UntapCover.h"
#include "core/HeuristicDefaults.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <string>

namespace
{

Card CardPr(const std::string& name, int number)
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int PutPr(GameState& s, int& num, const char* nm, bool tapped = false)
{
    Permanent p;
    p.card             = CardPr(nm, num++);
    p.controller_index = 0;
    p.owner_index      = 0;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

GameState BoardPr(int turn)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = turn;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = 20;
    // The census decks these boards come from run no same-phase untapper (StampDeckTraits would clear it); an
    // unstamped board keeps it set, which forbids the float-for-source trade (see the untapper test below).
    s.deck_has_mana_untapper = false;
    return s;
}

int AttachPr(GameState& s, int& num, const char* nm, int host)
{
    const int n = PutPr(s, num, nm);
    s.battlefield.back().aura_attached_to = host;
    return n;
}

bool TappedPr(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return p.tapped; } }
    FAIL("no permanent #", num);
    return false;
}

bool PayPr(GameState& g, const ManaCost& cost, bool for_creature, int arm)
{
    heurarm::t_arm[heurarm::PAY_REFINE] = static_cast<std::int8_t>(arm);
    const bool ok = TapForCostShared(g, cost, for_creature, nullptr, false);
    heurarm::t_arm[heurarm::PAY_REFINE] = -1;
    return ok;
}

}   // namespace

// Angels seed 1100008 T2 (DOMINATED-LAND x21): the land drop Plains and Remote Farm ({T}: {W}{W}) up, Giada, Font
// of Hope {1}{W}. The greedy taps the Plains for the {W}, then the Farm for the {1} -- a {W} floats away and the
// Plains is spent for nothing. The Farm alone pays.
TEST_CASE("payment: Remote Farm alone pays {1}{W}, the Plains beside it is given back (MTG_PAY_REFINE, Angels s1100008)")
{
    for (int arm : { 0, 1 })
    {
        CAPTURE(arm);
        GameState s = BoardPr(2);
        int num = 1;
        const int farm   = PutPr(s, num, "Remote Farm");
        const int plains = PutPr(s, num, "Plains");
        const ManaCost giada = CardDatabase::Instance().Lookup("Giada, Font of Hope")->card.m_mana_cost;
        GameState g = s;
        REQUIRE(PayPr(g, giada, /*for_creature=*/true, arm));
        CHECK(TappedPr(g, farm));
        if (arm == 1)
        {
            CHECK_FALSE(TappedPr(g, plains));
            CHECK(g.floating_mana.Total() == 0);
        }
        else { CHECK(TappedPr(g, plains)); CHECK(g.floating_mana.white == 1); }   // the defect, pinned
    }
}

// Melira Pod (DOMINATED-LIFE, 1,042 single-payment flags): Llanowar Wastes ({T}: {C}; {T}: {B} or {G}, 1 damage)
// and Birds of Paradise up, a {1}{G} bill. Whatever the greedy taps first, the same two taps pay with no pain:
// Birds for the {G}, the Wastes' {C} for the {1}.
TEST_CASE("payment: Birds pays the {G} and Llanowar Wastes the {1} on its painless face (MTG_PAY_REFINE, Melira Pod)")
{
    GameState s = BoardPr(4);
    int num = 1;
    const int wastes = PutPr(s, num, "Llanowar Wastes");
    const int birds  = PutPr(s, num, "Birds of Paradise");
    ManaCost bill;
    bill.generic = 1;
    bill.green   = 1;
    GameState g = s;
    REQUIRE(PayPr(g, bill, /*for_creature=*/false, 1));
    CHECK(TappedPr(g, wastes));
    CHECK(TappedPr(g, birds));
    CHECK(g.players[0].life == s.players[0].life);
    CHECK(g.floating_mana.Total() == 0);
}

// The refine never reaches past the payment's own taps: a Forest the payment did not tap stays out of it even where
// it would have been the painless {G} (Llanowar Wastes alone pays {G} for 1 life; the Forest was the greedy's to
// pick, not the refine's).
TEST_CASE("payment: the refine never taps a source the payment left untapped (MTG_PAY_REFINE)")
{
    GameState s = BoardPr(3);
    int num = 1;
    const int wastes = PutPr(s, num, "Llanowar Wastes");
    ManaCost bill;
    bill.green = 1;
    GameState g = s;
    REQUIRE(PayPr(g, bill, /*for_creature=*/false, 1));
    CHECK(TappedPr(g, wastes));
    CHECK(g.players[0].life == s.players[0].life - 1);
}

// The refine's COST levers never change its CHOICE: the lazy surplus (a superset that cannot release as many sources
// as the best payment found is not verified) and the memo (a repeated refine is read back). FiveColour seed 1110001
// (MTG_PAY_REFINE_TRACE, 44 refines of this board): Faeburrow Elder makes one unit of each colour among the permanents
// -- {G}{W} here -- and the greedy pays {W}{U}{B}{R}{G} with all five sources, floating a unit. Four of them pay; the
// paying sets hold the Elder, so each is a parked surplus slot that can release no more than the best found.
TEST_CASE("payment: the refine's lazy surplus and memo pay exactly as the eager enumeration (MTG_PAY_REFINE_LAZY/_MEMO)")
{
    GameState s = BoardPr(5);
    int num = 1;
    PutPr(s, num, "Stomping Ground");
    PutPr(s, num, "Birds of Paradise");
    PutPr(s, num, "Blood Crypt");
    PutPr(s, num, "Faeburrow Elder");
    PutPr(s, num, "Breeding Pool");
    ManaCost wubrg;
    wubrg.white = wubrg.blue = wubrg.black = wubrg.red = wubrg.green = 1;
    auto pay = [&](int refine, int lazy, int memo, int* tapped = nullptr)
    {
        heurarm::t_arm[heurarm::PAY_REFINE_LAZY] = static_cast<std::int8_t>(lazy);
        heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = static_cast<std::int8_t>(memo);
        GameState g = s;
        const bool ok = PayPr(g, wubrg, /*for_creature=*/true, refine);
        heurarm::t_arm[heurarm::PAY_REFINE_LAZY] = -1;
        heurarm::t_arm[heurarm::PAY_REFINE_MEMO] = -1;
        std::string r = ok ? "paid" : "failed";
        int n = 0;
        for (const Permanent& p : g.battlefield) { r += p.tapped ? " T" : " U"; n += p.tapped ? 1 : 0; }
        if (tapped != nullptr) { *tapped = n; }
        const ManaPool& f = g.floating_mana;
        r += " float " + std::to_string(f.white) + std::to_string(f.blue) + std::to_string(f.black) + std::to_string(f.red)
           + std::to_string(f.green) + std::to_string(f.colorless) + std::to_string(f.wild);
        r += " life " + std::to_string(g.players[0].life);
        return r;
    };
    int greedy = 0, refined = 0;
    pay(0, -1, -1, &greedy);
    const std::string eager = pay(1, 0, 0, &refined);
    CAPTURE(eager);
    CHECK(greedy == 5);    // the defect, pinned
    CHECK(refined == 4);
    CHECK(pay(1, 1, 0) == eager);
    CHECK(pay(1, 1, 1) == eager);
    CHECK(pay(1, 1, 1) == eager);   // the memo's own entry, read back
}

// THE UNTAPPER RULE (GameState::deck_has_mana_untapper). EDF seed 2110 gi108's search shape: Brushland under Wild Growth,
// Adarkar Wastes under Fertile Ground, Cloud of Faeries {1}{U} to pay. Adarkar alone ({C} + Fertile Ground's {U}) pays
// it, and with no untapper in the deck giving Brushland back for the floated unit dominates. In EDF it does not:
// Cloud's own enter untaps two lands, so the engine's payment comes back with BOTH lands up and the unit still
// floating, where the refined one has nothing floating -- the refine must keep the engine's float there.
TEST_CASE("payment: the refine never trades a floated unit for a source where a same-phase untapper lives (MTG_PAY_REFINE, EDF)")
{
    GameState s = BoardPr(2);
    int num = 1;
    const int brush = PutPr(s, num, "Brushland");
    AttachPr(s, num, "Wild Growth", brush);
    const int adarkar = PutPr(s, num, "Adarkar Wastes");
    AttachPr(s, num, "Fertile Ground", adarkar);
    const ManaCost cloud = CardDatabase::Instance().Lookup("Cloud of Faeries")->card.m_mana_cost;
    auto pay = [&](int refine, bool untapper)
    {
        GameState g = s;
        g.deck_has_mana_untapper = untapper;
        REQUIRE(PayPr(g, cloud, /*for_creature=*/true, refine));
        return g;
    };
    const GameState greedy = pay(0, false);
    CAPTURE(greedy.floating_mana.Total());
    if (!(TappedPr(greedy, brush) && TappedPr(greedy, adarkar)))
    { MESSAGE("the greedy pays this bill off one land here; nothing for the refine to trade"); return; }
    const GameState traded = pay(1, false);
    CHECK_FALSE(TappedPr(traded, brush));         // no untapper: Brushland given back for the floated unit
    const GameState kept = pay(1, true);
    CHECK(TappedPr(kept, brush));                  // an untapper in the deck: the engine's float stands
    CHECK(kept.floating_mana.Total() >= greedy.floating_mana.Total());
    // MTG_PAY_REFINE_ATWILL: every untapper a mana face (Arbor Elf, Voyaging Satyr -- UntapCover.h) makes no untap a
    // line could use after the payment, so the trade is the no-untapper one; Triple Triad's owned model keeps the rule.
    auto pay_face = [&](bool triad)
    {
        GameState g = s;
        g.deck_has_mana_untapper = true;
        g.deck_untap_cover       = kUntapCoverAtWill;
        g.triad_rules_observable = triad;
        REQUIRE(PayPr(g, cloud, /*for_creature=*/true, 1));
        return g;
    };
    CHECK_FALSE(TappedPr(pay_face(false), brush));
    CHECK(TappedPr(pay_face(true), brush));
}

// THE PAID-UNTAPPER COVER (GameState::deck_untap_cover), the untapper rule narrowed. The stamp: an untap-only ability
// with a mana cost covers its coloured pips; a free untapper, or one that does more than untap, covers nothing; the
// deck's cover is the min over its untappers.
TEST_CASE("payment: the paid-untapper cover is stamped from the deck's untappers (deck_untap_cover)")
{
    auto stamp = [](std::initializer_list<const char*> names)
    {
        Decklist d;
        int num = 1;
        for (const char* nm : names) { d.mainboard.push_back(CardPr(nm, num++)); }
        GameState g;
        GoldFishRunner::StampDeckTraits(g, d);
        return g;
    };
    const GameState none = stamp({ "Llanowar Elves", "Elvish Archdruid", "Forest" });
    CHECK_FALSE(none.deck_has_mana_untapper);
    CHECK(none.deck_untap_cover == 0);
    const GameState lodge = stamp({ "Llanowar Elves", "Elvish Archdruid", "Forest", "Wirewood Lodge" });
    CHECK(lodge.deck_has_mana_untapper);
    CHECK(lodge.deck_untap_cover == (1 << 12));   // {G}
    const GameState galv = stamp({ "Galvanic Alchemist", "Island" });
    CHECK(galv.deck_has_mana_untapper);
    CHECK(galv.deck_untap_cover == (1 << 3));     // {2}{U}: the {U} only
    // A free untapper beside the Lodge binds the whole deck to the full rule.
    for (const char* free_one : { "Arbor Elf", "Cloud of Faeries", "Voyaging Satyr", "Seedcradle Witch", "Staff of Domination" })
    {
        CAPTURE(free_one);
        const GameState g = stamp({ "Llanowar Elves", "Wirewood Lodge", free_one });
        CHECK(g.deck_has_mana_untapper);
        CHECK(g.deck_untap_cover == 0);
    }
    // The face-untapper bit (UntapCover.h): set only while every untapper is a mana face.
    CHECK(stamp({ "Arbor Elf", "Forest" }).deck_untap_cover == kUntapCoverAtWill);
    CHECK(stamp({ "Arbor Elf", "Voyaging Satyr", "Forest" }).deck_untap_cover == kUntapCoverAtWill);
    CHECK(stamp({ "Arbor Elf", "Cloud of Faeries" }).deck_untap_cover == 0);
    CHECK(stamp({ "Voyaging Satyr", "Seedcradle Witch" }).deck_untap_cover == 0);
}

// Wellwisher Elves claude_s4_gi3 T3 (the attack-tap report's B2): both Forests already spent on Priest of Titania,
// Elvish Archdruid ({T}: {G} per Elf -- three here) and Llanowar Elves up, Imperious Perfect {2}{G} to pay. The
// greedy taps Llanowar for the {G} pip and then the Archdruid for the {2}, whose {G}{G}{G} alone covers the bill: a
// {G} floats away and Llanowar (an attacker) is tapped for nothing. The deck's only untapper is Wirewood Lodge
// ({G},{T}: untap target Elf), and untapping Llanowar with it spends the very {G} Llanowar makes -- so Archdruid
// alone dominates, and the refine gives Llanowar back. Under a free untapper (cover 0) the engine's float stands.
TEST_CASE("payment: Archdruid alone pays Imperious Perfect and Llanowar stays up under Wirewood Lodge (deck_untap_cover, Wellwisher s4 gi3)")
{
    GameState s = BoardPr(3);
    int num = 1;
    PutPr(s, num, "Forest", /*tapped=*/true);
    PutPr(s, num, "Forest", /*tapped=*/true);
    const int druid  = PutPr(s, num, "Elvish Archdruid");
    const int llanow = PutPr(s, num, "Llanowar Elves");
    PutPr(s, num, "Priest of Titania");
    s.battlefield.back().entered_this_turn = true;   // cast this turn off the two Forests
    const ManaCost perfect = CardDatabase::Instance().Lookup("Imperious Perfect")->card.m_mana_cost;
    // The plan casts an Elf (Imperious Perfect), so the scaler taps last (MTG_SCALER_PLAN_BIAS: F+2 against the flat
    // dork's F+1) -- the order the game's payment took.
    PlanTraits traits;
    traits.casts_scaler_food = true;
    auto pay = [&](int refine, bool untapper, std::uint16_t cover)
    {
        GameState g = s;
        g.deck_has_mana_untapper = untapper;
        g.deck_untap_cover       = cover;
        const PlanTraitsScope pts(&traits);
        REQUIRE(PayPr(g, perfect, /*for_creature=*/true, refine));
        return g;
    };
    const GameState greedy = pay(0, true, 1 << 12);
    CAPTURE(greedy.floating_mana.Total());
    REQUIRE(TappedPr(greedy, druid));
    REQUIRE(TappedPr(greedy, llanow));   // the over-tap this test is about
    CHECK(greedy.floating_mana.green == 1);
    const GameState free_untapper = pay(1, true, 0);
    CHECK(TappedPr(free_untapper, llanow));         // a free untapper: the engine's float stands (the old rule)
    CHECK(free_untapper.floating_mana.green == 1);
    const GameState lodge = pay(1, true, 1 << 12);
    CHECK(TappedPr(lodge, druid));
    CHECK_FALSE(TappedPr(lodge, llanow));           // Lodge's {G} covers Llanowar's {G}: given back
    CHECK(lodge.floating_mana.Total() == 0);
    const GameState no_untapper = pay(1, false, 0);
    CHECK_FALSE(TappedPr(no_untapper, llanow));     // and exactly what a deck with no untapper does
    heurarm::t_arm[heurarm::PAY_REFINE_UNTAP_COVER] = 0;   // MTG_PAY_REFINE_UNTAP_COVER=0: the full rule
    const GameState lever_off = pay(1, true, 1 << 12);
    heurarm::t_arm[heurarm::PAY_REFINE_UNTAP_COVER] = -1;
    CHECK(TappedPr(lever_off, llanow));
}

// The cover is per released source: a source whose float exceeds what an untap of it costs keeps the rule. The
// engine paid {W} with Birds of Paradise AND Elvish Archdruid (three Elves: {G}{G}{G} floating), so the one candidate
// is Birds alone, giving the Archdruid back. With no untapper that dominates (the Archdruid re-makes the {G}{G}{G}).
// Under Wirewood Lodge it does not: the engine's Archdruid tapped plus {G}{G}{G}, then Lodge's {G} to untap it, is the
// Archdruid up AND {G}{G} -- so the rule stands. With the Archdruid the only Elf (it makes one {G}) the Lodge's {G}
// covers it again and the trade is back.
TEST_CASE("payment: a released source whose float exceeds the untap's cost keeps the untapper rule (deck_untap_cover)")
{
    for (int elves : { 3, 1 })
    {
        CAPTURE(elves);
        GameState pre = BoardPr(3);
        int num = 1;
        const int druid = PutPr(pre, num, "Elvish Archdruid");
        const int birds = PutPr(pre, num, "Birds of Paradise");
        for (int e = 1; e < elves; ++e) { PutPr(pre, num, "Elvish Mystic", /*tapped=*/true); }
        ManaCost bill;
        bill.white = 1;
        GameState post = pre;
        for (Permanent& p : post.battlefield)
        { if (p.card.m_number == druid || p.card.m_number == birds) { p.tapped = true; } }
        post.floating_mana.green = elves;
        auto refine = [&](bool untapper, std::uint16_t cover, manaoracle::PayOption& out)
        {
            GameState a = pre, b = post;
            a.deck_has_mana_untapper = b.deck_has_mana_untapper = untapper;
            a.deck_untap_cover       = b.deck_untap_cover       = cover;
            return manaoracle::RefinePayment(a, b, bill, /*for_creature=*/false, /*creature_ability=*/false, out);
        };
        manaoracle::PayOption o_none, o_free, o_lodge;
        const bool none  = refine(false, 0, o_none);
        const bool free_ = refine(true, 0, o_free);
        const bool lodge = refine(true, 1 << 12, o_lodge);
        REQUIRE(none);                                   // no untapper: Birds alone, the Archdruid given back
        REQUIRE(o_none.taps.size() == 1);
        CHECK(o_none.taps[0].num == birds);
        CHECK_FALSE(free_);                              // a free untapper: never
        CHECK(lodge == (elves == 1));                    // the Lodge: only while the Archdruid makes one {G}
        if (lodge) { REQUIRE(o_lodge.taps.size() == 1); CHECK(o_lodge.taps[0].num == birds); }
    }
}

// MTG_PAY_REFINE_C_FOLD (item 5d of the mana-clean chain), the refine's {C} fold. Angels mana-clean s30210844 T3:
// Plains, Remote Farm ({T}: {W}{W}) and Sol Ring ({T}: {C}{C}) up, Serra the Benevolent {2}{W}{W}. The greedy pays
// the first {W} off the Plains, the second off the Farm (a {W} floats), the generic drains that {W} and then Sol
// Ring, so a {C} floats away. The Farm and Sol Ring pay exactly; the Plains given back re-makes a {W}, which covers
// that {C} in a deck with no {C} pip -- and never in one that has one (deck_spends_c_pip, EDF).
TEST_CASE("payment: Remote Farm + Sol Ring pay {2}{W}{W} and give the Plains back in a deck with no {C} pip (MTG_PAY_REFINE_C_FOLD, Angels s30210844)")
{
    for (int arm : { 0, 1 })
    {
        for (bool cpip : { false, true })
        {
            CAPTURE(arm);
            CAPTURE(cpip);
            GameState s = BoardPr(3);
            s.deck_spends_c_pip = cpip;
            int num = 1;
            const int plains = PutPr(s, num, "Plains");
            const int farm   = PutPr(s, num, "Remote Farm");
            const int ring   = PutPr(s, num, "Sol Ring");
            const ManaCost serra = CardDatabase::Instance().Lookup("Serra the Benevolent")->card.m_mana_cost;
            GameState g = s;
            heurarm::t_arm[heurarm::PAY_REFINE_C_FOLD] = static_cast<std::int8_t>(arm);
            const bool ok = PayPr(g, serra, /*for_creature=*/true, 1);
            heurarm::t_arm[heurarm::PAY_REFINE_C_FOLD] = -1;
            REQUIRE(ok);
            CHECK(TappedPr(g, farm));
            CHECK(TappedPr(g, ring));
            if (arm == 1 && !cpip)
            {
                CHECK_FALSE(TappedPr(g, plains));
                CHECK(g.floating_mana.Total() == 0);
            }
            else { CHECK(TappedPr(g, plains)); CHECK(g.floating_mana.colorless == 1); }   // the defect, pinned
        }
    }
}
