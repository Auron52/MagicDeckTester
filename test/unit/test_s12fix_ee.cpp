// s12fix-ee (logs/duel/s12fix-ee.md): Enchanted Evening fixes from the set-11 review.
//   * item 1: a plain Parallax Wave (no Opalescence loop) answers an enters trigger that benefits the other creatures
//     (Craterhoof Behemoth) and a spell that puts a creature from the library (Natural Order): the k most dangerous
//     creatures, k = counters down to 1, and (at the enters trigger) the entering creature itself, whose exile after
//     the trigger takes the one point of X it would not have counted. Other enters triggers get nothing.
//   * item 8: Force of Vigor's pitch is restricted to the card the bucket hand policy loses least by exiling.
//   * item 3: land Aura hosts are ordered fewest-Auras first (basic before nonbasic for Utopia Sprawl).
//   * item 10 (the known-top main-phase crack) lives in TurnSolver's DuelLandTimingFold (static); its predicate is the
//     provider's KnownTopWorthHolding, checked here for Enchanted Evening on top.
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/EeHandEval.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr int kP = duel::kProjBase;

const CardDefinition& D(const std::string& name)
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
Card C(const std::string& name, int number)
{
    Card c = D(name).card;
    c.m_number = number;
    return c;
}
int Idx(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
const Permanent* At(const GameState& s, int number)
{
    const int i = Idx(s, number);
    return i < 0 ? nullptr : &s.battlefield[static_cast<std::size_t>(i)];
}
void Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = C(name, number);
    p.controller_index = p.owner_index = controller;
    if (D(name).params.fading_counters > 0) { p.fade_counters = D(name).params.fading_counters; }
    s.battlefield.push_back(p);
}
GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}
struct Board { GameState own, act; };
// Our state: Parallax Wave (#2, `counters`), a Plains (#6); no Opalescence (no loop). The active side: the caller's.
Board MakeBoard(int counters)
{
    Board b{ Fresh(), Fresh() };
    b.own.deck_has_type_statics = true;
    b.own.deck_has_wave_opal_sweep = true;
    Put(b.own, "Parallax Wave", 2);
    b.own.battlefield.back().fade_counters = counters;
    Put(b.own, "Plains", 6);
    RefreshTypeStatics(b.own);
    duel::ArmCrossSide(b.act, { C("Opalescence", 90), C("Enchanted Evening", 91) });
    return b;
}
void ProjectOwn(Board& b)
{
    duel::Project(b.act, duel::Snapshot(b.own));
    RefreshTypeStatics(b.act);
}
std::vector<duelresp::Option> Menu(const Board& b, const duelhook::PrioritySite& site)
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    std::vector<duelresp::Option> out;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    prov.DuelResponseMenu(mc, out);
    return out;
}
std::string Labels(const std::vector<duelresp::Option>& m)
{
    std::string s;
    for (const duelresp::Option& o : m) { s += "[" + o.label + "] "; }
    return s;
}
StackEntry Spell(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = C(name, number);
    e.controller_index = 0;
    return e;
}
int CountWith(const std::vector<duelresp::Option>& m, const std::string& needle)
{
    int n = 0;
    for (const duelresp::Option& o : m) { if (o.label.find(needle) != std::string::npos) { ++n; } }
    return n;
}
}  // namespace

TEST_CASE("s12fix-ee item 1: a plain Wave answers Craterhoof's enters trigger (the k most dangerous, and the Hoof)")
{
    Board b = MakeBoard(/*counters=*/4);
    Put(b.act, "Hornet Queen", 50, 0);
    Put(b.act, "Llanowar Elves", 51, 0);
    Put(b.act, "Elvish Mystic", 52, 0);
    Put(b.act, "Priest of Titania", 53, 0);
    b.act.battlefield.back().entered_this_turn = true;   // summoning sick: it cannot attack, so it is exiled last
    ProjectOwn(b);
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    CHECK((prov.DuelResponseWindows(b.own) & duelhook::WindowBit(duelhook::Window::EtbTrigger)) != 0u);

    const StackEntry hoof = Spell("Craterhoof Behemoth", 60);
    duelhook::PrioritySite site;
    site.window = duelhook::Window::EtbTrigger;
    site.spell = &hoof;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    // k = 4..1 of their creatures, plus the Hoof with k = 3..0 others.
    REQUIRE(m.size() == 8u);
    CHECK(CountWith(m, "and Craterhoof Behemoth") == 3);
    CHECK(CountWith(m, "exiles Craterhoof Behemoth") == 1);
    for (const duelresp::Option& o : m) { CHECK(o.counter == duelresp::Option::Counter::None); }
    // The first option exiles the four creatures (Hornet Queen first: it can attack and has the most power), now.
    {
        GameState a = b.act;
        REQUIRE(m[0].resolve);
        m[0].resolve(a);
        for (int n : { 50, 51, 52, 53 }) { CHECK(At(a, n) == nullptr); }
        REQUIRE(At(a, kP + 2) != nullptr);
        CHECK(At(a, kP + 2)->fade_counters == 0);
        GameState w = b.own;
        REQUIRE(m[0].pay);
        m[0].pay(w);
        CHECK(At(w, 2)->fade_counters == 0);
    }
    // The one-creature option takes Hornet Queen, not the summoning-sick Priest.
    {
        const duelresp::Option& one = m[3];
        CHECK(one.label.find("Hornet Queen") != std::string::npos);
        CHECK(one.label.find("Priest") == std::string::npos);
    }
    // "Hornet Queen and Craterhoof": HQ exiled now; once the Hoof entered and its trigger pumped (X = 4 with HQ gone:
    // Hoof, Llanowar, Mystic, Priest), the after-resolve exiles the Hoof and takes the point of X it counted.
    const duelresp::Option* hq_hoof = nullptr;
    for (const duelresp::Option& o : m)
    {
        if (o.label.find("exiles Hornet Queen and Craterhoof") != std::string::npos) { hq_hoof = &o; }
    }
    REQUIRE(hq_hoof != nullptr);
    REQUIRE(hq_hoof->after_resolve);
    GameState a = b.act;
    hq_hoof->resolve(a);
    CHECK(At(a, 50) == nullptr);
    Put(a, "Craterhoof Behemoth", 60, 0);
    for (Permanent& p : a.battlefield)
    {
        if (p.controller_index == 0 && p.card.IsCreature()) { p.temp_power_bonus += 4; p.temp_tough_bonus += 4; }
    }
    hq_hoof->after_resolve(a);
    CHECK(At(a, 60) == nullptr);
    REQUIRE(At(a, 51) != nullptr);
    CHECK(At(a, 51)->temp_power_bonus == 3);   // X = 3 without the Hoof
    CHECK(At(a, 51)->temp_tough_bonus == 3);
    CHECK(At(a, kP + 2)->fade_counters == 2);  // 4 - HQ - Hoof
    GameState w = b.own;
    hq_hoof->pay(w);
    CHECK(At(w, 2)->fade_counters == 2);
}

TEST_CASE("s12fix-ee item 1: an ordinary enters trigger opens no Wave option; Natural Order gets the exile options")
{
    Board b = MakeBoard(/*counters=*/3);
    Put(b.act, "Hornet Queen", 50, 0);
    Put(b.act, "Llanowar Elves", 51, 0);
    ProjectOwn(b);
    {
        const StackEntry finks = Spell("Kitchen Finks", 61);
        duelhook::PrioritySite site;
        site.window = duelhook::Window::EtbTrigger;
        site.spell = &finks;
        CHECK(Menu(b, site).empty());
    }
    {
        const StackEntry no = Spell("Natural Order", 62);
        duelhook::PrioritySite site;
        site.window = duelhook::Window::AfterCast;
        site.spell = &no;
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        REQUIRE(m.size() == 2u);   // k = 2 (both creatures), k = 1 (Hornet Queen)
        CHECK(m[0].label.find("in response to Natural Order") != std::string::npos);
        CHECK(m[1].label.find("Hornet Queen") != std::string::npos);
        for (const duelresp::Option& o : m)
        {
            CHECK(o.counter == duelresp::Option::Counter::None);
            CHECK_FALSE(o.after_resolve);
        }
    }
}

TEST_CASE("s12fix-ee item 8: the Force of Vigor pitch is the card the bucket policy loses least by exiling")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    GameState s = Fresh();
    Put(s, "Forest", 20);
    Put(s, "Temple Garden", 21);
    Put(s, "Plains", 22);
    s.players[0].hand = { C("Enchantress's Presence", 10), C("Calming Verse", 11), C("Opalescence", 12) };
    {
        std::vector<int> cands{ 10, 11 };   // the green cards (Opalescence is white)
        prov.DuelPitchRestrict(s, 0, cands);
        REQUIRE(cands.size() == 1u);
        CHECK(cands[0] == 11);   // Calming Verse: no opposing enchantment to hit
        const std::vector<double> loss = eehand::RemovalLoss(s.players[0].hand, {}, eehand::OppTerms{});
        REQUIRE(loss.size() == 3u);
        CHECK(loss[1] < loss[0]);
    }
    // The second Force of Vigor is a duplicate answer: pitched before the ramp Aura and the card engine.
    s.players[0].hand = { C("Force of Vigor", 13), C("Wild Growth", 14), C("Enchantress's Presence", 15) };
    {
        std::vector<int> cands{ 14, 15, 13 };
        prov.DuelPitchRestrict(s, 0, cands);
        REQUIRE(!cands.empty());
        CHECK(std::find(cands.begin(), cands.end(), 15) == cands.end());   // never the engine here
    }
    // One candidate: untouched.
    {
        std::vector<int> cands{ 15 };
        prov.DuelPitchRestrict(s, 0, cands);
        CHECK(cands == std::vector<int>{ 15 });
    }
}

TEST_CASE("s12fix-ee item 3: land Aura hosts are ordered fewest Auras first (a basic Forest first for Utopia Sprawl)")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    GameState s = Fresh();
    Put(s, "Forest", 20);
    Put(s, "Temple Garden", 21);
    Put(s, "Forest", 22);
    Put(s, "Wild Growth", 30);
    s.battlefield.back().aura_attached_to = 20;
    {
        std::vector<int> hosts{ 20, 21, 22 };
        prov.LandAuraHostOrder(s, 0, D("Wild Growth"), hosts);
        CHECK(hosts == std::vector<int>{ 21, 22, 20 });
    }
    {
        std::vector<int> hosts{ 20, 21, 22 };
        prov.LandAuraHostOrder(s, 0, D("Utopia Sprawl"), hosts);
        CHECK(hosts == std::vector<int>{ 22, 21, 20 });
    }
}

TEST_CASE("s12fix-ee item 10: Enchanted Evening on top is a known top the deck holds (the fold's predicate)")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    GameState s = Fresh();
    Put(s, "Forest", 20);
    CHECK(prov.KnownTopWorthHolding(s, 0, { C("Enchanted Evening", 5) }));
}
