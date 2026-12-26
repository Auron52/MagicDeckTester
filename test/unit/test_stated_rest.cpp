// THE VIEWER'S STATED REST (src/ai/HumanStatedRest.h; docs/design/viewer-partial-line-payment-2026-12-25.md, step 2).
// The human states what they plan behind the committing segment as `rest=` tokens; the line payer's one-cast demand
// (MTG_LINE_PAYER_ONECAST) pays the segment so that the rest stays payable. It is an OPTIONAL override: with nothing
// stated the payment is the engine's own, byte for byte. It reads no hidden information.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HumanStatedRest.h"
#include "ai/LinePayProbe.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
void EnsureCardsSR()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}
const CardDefinition& DefSR(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}
void PutSR(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = DefSR(name).card;
    p.card.m_number = number;
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}
// Boars claude_s8_gi7 T3 (logs/partial-line/measure-report.md, strand 5): Birds of Paradise x2, Forest, Stomping Ground,
// Zhur-Taa Druid; Raggadragga, Goreguts Boss {2}{R}{G} in hand. The human attacked with the Druid after casting it.
// `opp_land_num` >= 0: the opponent also holds three Forests, every one numbered `opp_land_num` (a legacy reference's
// passive opponent lands all carry number 0).
GameState BoarsBoard(const BoarsProvider& prov, bool other_library_order, int opp_land_num = -1)
{
    EnsureCardsSR();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &prov;
    PutSR(s, "Birds of Paradise", 2);
    PutSR(s, "Birds of Paradise", 3);
    PutSR(s, "Forest", 20);
    PutSR(s, "Stomping Ground", 47);
    PutSR(s, "Zhur-Taa Druid", 60);
    for (int k = 0; opp_land_num >= 0 && k < 3; ++k)
    {
        PutSR(s, "Forest", opp_land_num);
        s.battlefield.back().controller_index = 1;
        s.battlefield.back().owner_index = 1;
    }
    Card r = DefSR("Raggadragga, Goreguts Boss").card;
    r.m_number = 41;
    s.players[0].hand.push_back(r);
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefSR(k % 2 == (other_library_order ? 1 : 0) ? "Forest" : "Flinthoof Boar").card;
        c.m_number = 100 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
struct Paid
{
    bool applied = false, paid = false;
    std::vector<int> tapped;   // card numbers tapped after the payment
};
Paid PayRaggadragga(const std::vector<std::string>& ord, int nc, bool other_library_order = false, int opp_land_num = -1)
{
    static const BoarsProvider prov;
    struct Force
    {
        explicit Force(int n) { linepay::t_live_force = 1; linepay::t_onecast_force = 1; linepay::t_nc_force = n; }
        ~Force() { linepay::t_live_force = -1; linepay::t_onecast_force = -1; linepay::t_nc_force = -1; }
    } force(nc);
    GameState s = BoarsBoard(prov, other_library_order, opp_land_num);
    std::vector<Action> line;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = "Raggadragga, Goreguts Boss";
    a.def = &DefSR("Raggadragga, Goreguts Boss");
    a.cost = EffectiveSpellCost(DefSR("Raggadragga, Goreguts Boss"), s);
    line.push_back(a);
    const Card rg = s.players[0].hand[0];
    Paid out;
    {
        HumanStatedRestScope stated(ord);
        HumanStatedRestBoardScope board(s, /*human_plan=*/true);
        linepay::LiveScope live(false);                        // a one-cast plan: an apply that cannot restart
        linepay::FrameScope frame(s, /*is_pre_combat=*/true, nullptr);
        LineSeqScope lsq(line);
        NoteLineSeqCast(DefSR("Raggadragga, Goreguts Boss"));
        SpellSubtypePayScope sub(&rg);
        const ManaCost bill = EffectiveSpellCost(DefSR("Raggadragga, Goreguts Boss"), s);
        out.applied = linepay::OneCastPay(s, bill, /*for_creature=*/true, rg, 0, out.paid);
        if (!out.applied) { out.paid = TapForCostDirect(s, bill, /*for_creature=*/true); }
    }
    for (const Permanent& p : s.battlefield) { if (p.tapped) { out.tapped.push_back(p.card.m_number); } }
    std::sort(out.tapped.begin(), out.tapped.end());
    return out;
}
bool Tapped(const Paid& p, int num) { return std::find(p.tapped.begin(), p.tapped.end(), num) != p.tapped.end(); }
}   // namespace

TEST_CASE("Stated rest: the rest= token grammar")
{
    HumanStatedRestItem it;
    REQUIRE(ParseHumanStatedRestToken("rest=act/46/{3}{T}/Maze's End", it));
    CHECK(it.kind == 'a');
    CHECK(it.ref_num == 46);
    CHECK(it.ref_item == -1);
    CHECK(it.cost == "{3}{T}");
    CHECK(it.name == "Maze's End");
    REQUIRE(ParseHumanStatedRestToken("rest=cast///Raggadragga, Goreguts Boss", it));
    CHECK(it.kind == 'c');
    CHECK(it.ref_num == 0);
    CHECK(it.cost.empty());
    CHECK(it.name == "Raggadragga, Goreguts Boss");
    REQUIRE(ParseHumanStatedRestToken("rest=act/@2/{2}/Clue Token", it));
    CHECK(it.ref_item == 2);
    REQUIRE(ParseHumanStatedRestToken("rest=cast///Fire // Ice", it));   // a name may hold '/'
    CHECK(it.name == "Fire // Ice");
    REQUIRE(ParseHumanStatedRestToken("rest=atk/60//Zhur-Taa Druid", it));
    CHECK(it.kind == 'k');
    REQUIRE(ParseHumanStatedRestToken("rest=tok///Clue Token", it));
    CHECK(it.kind == 't');
    REQUIRE(ParseHumanStatedRestToken("rest=cycle//{U}/Curator of Mysteries", it));
    CHECK(it.kind == 'y');
    CHECK_FALSE(ParseHumanStatedRestToken("rest=hold///Gold Rush", it));   // no "hold" marker (USER: try without it)
    CHECK_FALSE(ParseHumanStatedRestToken("rest=cast/x//Gold Rush", it));
    CHECK_FALSE(ParseHumanStatedRestToken("rest=cast//Gold Rush", it));
    CHECK_FALSE(ParseHumanStatedRestToken("rest=cast///", it));
    CHECK_FALSE(ParseHumanStatedRestToken("need=G", it));
    // A scope with no rest token binds nothing: an empty stated rest is no stated rest.
    {
        HumanStatedRestScope none(std::vector<std::string>{ "**", "cast=Gold Rush", "need=G" });
        CHECK(g_human_stated_rest == nullptr);
    }
    {
        HumanStatedRestScope one(std::vector<std::string>{ "**", "cast=Gold Rush", "rest=atk///Llanowar Elves" });
        REQUIRE(g_human_stated_rest != nullptr);
        CHECK(g_human_stated_rest->size() == 1);
    }
    CHECK(g_human_stated_rest == nullptr);
}

TEST_CASE("Stated rest: an attack in the rest keeps the attacker untapped (Boars Raggadragga / Zhur-Taa Druid)")
{
    // Nothing stated: the engine's own payment, exactly. (The Boars rank spends the pinging Druid first.)
    const Paid none = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss" }, 0);
    REQUIRE(none.paid);
    CHECK_FALSE(none.applied);
    CHECK(Tapped(none, 60));
    // An empty rest is no rest: the same payment.
    const Paid empty = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss", "need=G" }, 0);
    CHECK(empty.tapped == none.tapped);
    CHECK_FALSE(empty.applied);
    // "attack with Zhur-Taa Druid" stated: Raggadragga is paid without the Druid (the Birds pay instead).
    const std::vector<std::string> atk{ "**", "cast=Raggadragga, Goreguts Boss", "rest=atk/60//Zhur-Taa Druid" };
    const Paid with = PayRaggadragga(atk, 0);
    REQUIRE(with.paid);
    CHECK(with.applied);
    CHECK_FALSE(Tapped(with, 60));
    CHECK(Tapped(with, 2));
    CHECK(Tapped(with, 3));
    // By name: the same.
    const Paid by_name = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss", "rest=atk///Zhur-Taa Druid" }, 0);
    CHECK(by_name.tapped == with.tapped);
    // Under the NC guard (the viewer) it pays the same, and the hidden library order changes nothing.
    const Paid nc = PayRaggadragga(atk, 1);
    CHECK(nc.tapped == with.tapped);
    const Paid nc_other = PayRaggadragga(atk, 1, /*other_library_order=*/true);
    CHECK(nc_other.tapped == with.tapped);
    // A rest the board cannot honour in full (the Druid AND both Birds attack: two lands are left for a four-mana spell)
    // is honoured as far as it goes, in order: the line payer realises the line up to its first strand, so the Druid's
    // attack is kept and the Birds pay. The demand never refuses the cast.
    const Paid part = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss", "rest=atk/60//Zhur-Taa Druid",
                                       "rest=atk/2//Birds of Paradise", "rest=atk/3//Birds of Paradise" }, 0);
    REQUIRE(part.paid);
    CHECK(part.tapped == with.tapped);
    // An item the board does not hold (no such permanent) adds no demand: the engine's own payment.
    const Paid absent = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss", "rest=atk///Llanowar Elves" }, 0);
    REQUIRE(absent.paid);
    CHECK_FALSE(absent.applied);
    CHECK(absent.tapped == none.tapped);
}

TEST_CASE("Stated rest: an activation's {T} keeps its source out of the payment")
{
    // "activate Zhur-Taa Druid's {T}" stands in for any activated ability whose cost taps a mana source (Maze's End's
    // {3}, {T}): the source must not pay the segment.
    const Paid act = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss", "rest=act/60/{T}/Zhur-Taa Druid" }, 0);
    REQUIRE(act.paid);
    CHECK(act.applied);
    CHECK_FALSE(Tapped(act, 60));
    // A stated rest is read only on the human's own apply board: another board (a search copy) pays as ever.
    static const BoarsProvider prov;
    GameState other = BoarsBoard(prov, false);
    HumanStatedRestScope stated(std::vector<std::string>{ "rest=atk/60//Zhur-Taa Druid" });
    HumanStatedRestBoardScope board(other, /*human_plan=*/false);
    CHECK_FALSE(HumanStatedRestOn(other));
}

TEST_CASE("Stated rest: the opponent's duplicate card numbers do not switch the line payer off")
{
    // A legacy reference's passive opponent lands all carry number 0. The payer never looks an opponent's permanent up by
    // number (LinePayProbe.cpp NumbersUnique), so the board is modelled: the stated attack keeps the Druid untapped, as on
    // the board without the opponent's lands, and the opponent's lands are untouched.
    const std::vector<std::string> atk{ "**", "cast=Raggadragga, Goreguts Boss", "rest=atk/60//Zhur-Taa Druid" };
    const Paid with = PayRaggadragga(atk, 0);
    const Paid dup = PayRaggadragga(atk, 0, false, /*opp_land_num=*/0);
    REQUIRE(dup.paid);
    CHECK(dup.applied);
    CHECK(dup.tapped == with.tapped);
    CHECK_FALSE(Tapped(dup, 0));
    // Nothing stated: still the engine's own payment.
    const Paid none = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss" }, 0);
    const Paid none_dup = PayRaggadragga({ "**", "cast=Raggadragga, Goreguts Boss" }, 0, false, 0);
    CHECK(none_dup.tapped == none.tapped);
    CHECK_FALSE(none_dup.applied);
    // An opponent permanent that shares a number with one of ours IS ambiguous (Find could reach either): still unmodelled,
    // so the engine's own payment stands.
    const Paid clash = PayRaggadragga(atk, 0, false, /*opp_land_num=*/60);
    REQUIRE(clash.paid);
    CHECK_FALSE(clash.applied);
    // The board-level check the walks use agrees.
    static const BoarsProvider prov;
    CHECK(linepay::BoardNumbersUnique(BoarsBoard(prov, false, 0)));
    CHECK_FALSE(linepay::BoardNumbersUnique(BoarsBoard(prov, false, 60)));
    GameState own_dup = BoarsBoard(prov, false);
    PutSR(own_dup, "Forest", 20);
    CHECK_FALSE(linepay::BoardNumbersUnique(own_dup));
}

namespace
{
// One cast of `spell` (in hand as #41) on `s`, paid by the one-cast demand under the stated rest `ord`, as
// PayRaggadragga does it.
Paid PayOneSR(GameState s, const std::string& spell, const std::vector<std::string>& ord)
{
    struct Force
    {
        Force() { linepay::t_live_force = 1; linepay::t_onecast_force = 1; linepay::t_nc_force = 0; }
        ~Force() { linepay::t_live_force = -1; linepay::t_onecast_force = -1; linepay::t_nc_force = -1; }
    } force;
    const CardDefinition& d = DefSR(spell);
    Card c = d.card;
    c.m_number = 41;
    s.players[0].hand.push_back(c);
    std::vector<Action> line;
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = spell;
    a.def = &d;
    a.cost = EffectiveSpellCost(d, s);
    line.push_back(a);
    const bool fc = d.card.IsCreature();
    Paid out;
    {
        HumanStatedRestScope stated(ord);
        HumanStatedRestBoardScope board(s, /*human_plan=*/true);
        linepay::LiveScope live(false);
        linepay::FrameScope frame(s, /*is_pre_combat=*/true, nullptr);
        LineSeqScope lsq(line);
        NoteLineSeqCast(d);
        SpellSubtypePayScope sub(&c);
        const ManaCost bill = EffectiveSpellCost(d, s);
        out.applied = linepay::OneCastPay(s, bill, fc, c, 0, out.paid);
        if (!out.applied) { out.paid = TapForCostDirect(s, bill, fc); }
    }
    for (const Permanent& p : s.battlefield) { if (p.tapped) { out.tapped.push_back(p.card.m_number); } }
    std::sort(out.tapped.begin(), out.tapped.end());
    return out;
}
GameState LandsBoard(const BoarsProvider& prov, const std::vector<std::pair<std::string, int>>& lands)
{
    EnsureCardsSR();
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 3;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.m_provider = &prov;
    for (const auto& [n, k] : lands) { PutSR(s, n, k); }
    for (int k = 0; k < 20; ++k)
    {
        Card c = DefSR("Swamp").card;
        c.m_number = 100 + k;
        s.players[0].library.push_back(c);
    }
    return s;
}
}   // namespace

TEST_CASE("Stated rest: a fixed-burst ritual in the rest floats its mana for the steps after it")
{
    // Swamp, Swamp, Mountain; Bonesplitter {1} now. The rest: Dark Ritual {B} (adds {B}{B}{B}), then a spell stated at
    // {B}{B}{B}{B}. Only "Bonesplitter from the Mountain" leaves it payable: one Swamp casts the Ritual, its BBB and the
    // other Swamp pay the four B. The engine's own payment (a Swamp) strands it; the demand re-chooses.
    static const BoarsProvider prov;
    const GameState b = LandsBoard(prov, { { "Swamp", 10 }, { "Swamp", 11 }, { "Mountain", 12 } });
    const Paid none = PayOneSR(b, "Bonesplitter", { "**", "cast=Bonesplitter" });
    REQUIRE(none.paid);
    CHECK_FALSE(Tapped(none, 12));   // the engine's own payment spends a Swamp
    const Paid rit = PayOneSR(b, "Bonesplitter", { "**", "cast=Bonesplitter", "rest=cast//{B}/Dark Ritual",
                                                    "rest=cast//{B}{B}{B}{B}/Colossus Hammer" });
    REQUIRE(rit.paid);
    CHECK(rit.applied);
    CHECK(Tapped(rit, 12));
    CHECK_FALSE(Tapped(rit, 10));
    CHECK_FALSE(Tapped(rit, 11));
    // The Ritual from hand (by number, its own cost): the same.
    GameState b2 = b;
    Card dr = DefSR("Dark Ritual").card;
    dr.m_number = 42;
    b2.players[0].hand.push_back(dr);
    const Paid rit2 = PayOneSR(b2, "Bonesplitter", { "**", "cast=Bonesplitter", "rest=cast/42//Dark Ritual",
                                                      "rest=cast//{B}{B}{B}{B}/Colossus Hammer" });
    CHECK(rit2.applied);
    CHECK(rit2.tapped == rit.tapped);
    // A spell that floats nothing in the Ritual's place: no payment keeps the rest payable, so no demand applies and the
    // engine's own payment stands. Likewise CYCLING the Ritual: only a cast resolves as the ritual.
    const Paid plain = PayOneSR(b, "Bonesplitter", { "**", "cast=Bonesplitter", "rest=cast//{B}/Bonesplitter",
                                                      "rest=cast//{B}{B}{B}{B}/Colossus Hammer" });
    REQUIRE(plain.paid);
    CHECK_FALSE(plain.applied);
    CHECK(plain.tapped == none.tapped);
    const Paid cyc = PayOneSR(b2, "Bonesplitter", { "**", "cast=Bonesplitter", "rest=cycle/42/{B}/Dark Ritual",
                                                     "rest=cast//{B}{B}{B}{B}/Colossus Hammer" });
    CHECK_FALSE(cyc.applied);
    CHECK(cyc.tapped == none.tapped);
}

