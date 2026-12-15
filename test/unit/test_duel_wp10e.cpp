// DUEL WP10e (docs/design/duel-audit-round2.md WP10): Enchanted Evening's Parallax Wave + Opalescence LOOP SWEEP in every
// window of the opponent's turn, the new EtbTrigger window, the sweep's tie order, and the own-turn loop macro.
//   * With the loop live, the sweep is the FIRST menu option at begin combat, after attackers, after blockers, after a
//     cast and at an enters trigger; it exiles every targetable creature of the active side for good and blinks the Wave
//     (five counters in both states). Never at the end step (WP9's sweep window), never without the loop (ruling 17).
//   * A spell whose every target the loop removes does not resolve (graveyard route); one whose targets it does not touch
//     keeps them (remap); the EtbTrigger option exiles the entering creature once its trigger resolved.
//   * SearchResponse: pass is always scored; a wins_ties option takes a tie from pass and from an unflagged option, and
//     loses to a strictly better one.
//   * The engine opens AfterCast, then EtbTrigger (only for a creature with its own enters trigger), and runs the chosen
//     after-resolve part once the creature has entered and its trigger resolved.
//   * Own turn: the loop macro (kWaveLoopSweepPin) is offered against a duel opponent's creature only, and sweeps.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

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
bool InExile(const GameState& s, int number)
{
    return std::any_of(s.exile.begin(), s.exile.end(), [&](const Card& c) { return c.m_number == number; });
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
// Our state: Opalescence (#1, unless `no_opal`), Parallax Wave (#2, `counters`), Exploration (#4), a Plains (#6). The
// active side's state: our board projected (cross-side type statics), its creatures put by the caller.
struct Board
{
    GameState own, act;
};
Board MakeBoard(bool no_opal = false, int counters = 5)
{
    Board b{ Fresh(), Fresh() };
    GameState& o = b.own;
    o.deck_has_type_statics = true;
    o.deck_has_wave_opal_sweep = true;
    if (!no_opal) { Put(o, "Opalescence", 1); }
    Put(o, "Parallax Wave", 2);
    o.battlefield.back().fade_counters = counters;
    Put(o, "Exploration", 4);
    Put(o, "Plains", 6);
    RefreshTypeStatics(o);
    duel::ArmCrossSide(b.act, { C("Opalescence", 90), C("Enchanted Evening", 91) });
    return b;
}
void ProjectOwn(Board& b)
{
    duel::Project(b.act, duel::Snapshot(b.own));
    RefreshTypeStatics(b.act);
}
std::vector<duelresp::Option> Menu(const Board& b, const duelhook::WindowSite& site)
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
const duelresp::Option* Loop(const std::vector<duelresp::Option>& m)
{
    for (const duelresp::Option& o : m) { if (o.label.find("Opalescence loop") != std::string::npos) { return &o; } }
    return nullptr;
}
std::string Labels(const std::vector<duelresp::Option>& m)
{
    std::string s;
    for (const duelresp::Option& o : m) { s += "[" + o.label + "] "; }
    return s;
}
StackEntry Spell(const std::string& name, int number, const std::vector<int>& target_idx)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = C(name, number);
    e.controller_index = 0;
    for (int i : target_idx)
    {
        Target t;
        t.type = Target::Type::Permanent;
        t.permanent_index = i;
        e.targets.push_back(t);
    }
    return e;
}
// The loop sweep's effect, checked in both states: their creatures 50 and 51 exiled for good; our Wave back with five.
void CheckSwept(const Board& b, const duelresp::Option& o)
{
    GameState a = b.act, w = b.own;
    if (o.pay_active) { o.pay_active(a); }
    REQUIRE(o.resolve);
    o.resolve(a);
    REQUIRE(o.pay);
    o.pay(w);
    CHECK(At(a, 50) == nullptr);
    CHECK(At(a, 51) == nullptr);
    CHECK(InExile(a, 50));
    REQUIRE(At(a, kP + 2) != nullptr);
    CHECK(At(a, kP + 2)->fade_counters == 5);
    REQUIRE(At(w, 2) != nullptr);
    CHECK(At(w, 2)->fade_counters == 5);
    CHECK(At(w, 4) != nullptr);   // Exploration untouched
}
}  // namespace

TEST_CASE("Duel WP10e: with the loop live, the sweep is the first option in every window of their turn but the end step")
{
    Board b = MakeBoard(false, /*counters=*/2);
    Put(b.act, "Goblin Guide", 50, 0);
    Put(b.act, "Llanowar Elves", 51, 0);
    ProjectOwn(b);
    std::vector<int> atk{ Idx(b.act, 50) };
    std::vector<std::vector<int>> blocks{ {} };
    const StackEntry bears = Spell("Goblin Guide", 60, {});
    const StackEntry finks = Spell("Kitchen Finks", 61, {});
    using duelhook::Window;
    for (Window w : { Window::BeginCombat, Window::AfterAttackers, Window::AfterBlockers, Window::AfterCast,
                      Window::EtbTrigger })
    {
        duelhook::WindowSite site;
        site.window = w;
        if (w == Window::AfterAttackers || w == Window::AfterBlockers) { site.atk_idx = &atk; site.declared_n = 1; }
        if (w == Window::AfterBlockers) { site.blocks = &blocks; }
        if (w == Window::AfterCast) { site.spell = &bears; }
        if (w == Window::EtbTrigger) { site.spell = &finks; }
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(duelhook::WindowName(w) << ": " << Labels(m));
        REQUIRE(!m.empty());
        const duelresp::Option* o = Loop(m);
        REQUIRE(o != nullptr);
        CHECK(o == &m.front());
        CHECK(o->wins_ties);
        CHECK(o->counter == duelresp::Option::Counter::None);
        CHECK(o->after_resolve.operator bool() == (w == Window::EtbTrigger));
        CheckSwept(b, *o);
    }
    duelhook::WindowSite end;
    end.window = Window::EndStep;
    CHECK(Loop(Menu(b, end)) == nullptr);   // WP9's end-step sweep window keeps the end step
}

TEST_CASE("Duel WP10e: no loop, no sweep (USER ruling 17) -- and the windows EE names follow the loop")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    using duelhook::Window;
    using duelhook::WindowBit;
    {
        Board b = MakeBoard(/*no_opal=*/true);
        Put(b.act, "Goblin Guide", 50, 0);
        ProjectOwn(b);
        duelhook::WindowSite site;
        site.window = Window::BeginCombat;
        CHECK(Menu(b, site).empty());
        CHECK((prov.DuelResponseWindows(b.own) & WindowBit(Window::BeginCombat)) == 0u);
        CHECK((prov.DuelResponseWindows(b.own) & WindowBit(Window::EtbTrigger)) == 0u);
    }
    {
        Board b = MakeBoard();
        const unsigned m = prov.DuelResponseWindows(b.own);
        CHECK((m & WindowBit(Window::BeginCombat)) != 0u);
        CHECK((m & WindowBit(Window::EtbTrigger)) != 0u);
        CHECK((m & WindowBit(Window::EndStep)) == 0u);
    }
    {   // the Opalescence left the active side's battlefield this turn: the loop is not live there
        Board b = MakeBoard();
        Put(b.act, "Goblin Guide", 50, 0);
        ProjectOwn(b);
        b.act.battlefield.erase(b.act.battlefield.begin() + Idx(b.act, kP + 1));
        RefreshTypeStatics(b.act);
        duelhook::WindowSite site;
        site.window = Window::BeginCombat;
        CHECK(Loop(Menu(b, site)) == nullptr);
    }
    {   // no creature of theirs: nothing to sweep, no option
        Board b = MakeBoard();
        ProjectOwn(b);
        duelhook::WindowSite site;
        site.window = Window::BeginCombat;
        CHECK(Loop(Menu(b, site)) == nullptr);
    }
}

TEST_CASE("Duel WP10e: a spell whose target the loop exiles does not resolve; one at our permanent keeps its target")
{
    Board b = MakeBoard();
    Put(b.act, "Goblin Guide", 50, 0);
    Put(b.act, "Llanowar Elves", 51, 0);
    ProjectOwn(b);
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterCast;
    const StackEntry pump = Spell("Fists of Flame", 60, { Idx(b.act, 50) });
    site.spell = &pump;
    {
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        const duelresp::Option* o = Loop(m);
        REQUIRE(o != nullptr);
        CHECK(o->counter == duelresp::Option::Counter::Graveyard);
        CHECK(!o->remap_spell_targets);
    }
    const StackEntry bolt = Spell("Lightning Bolt", 62, { Idx(b.act, kP + 4) });   // at our Exploration
    site.spell = &bolt;
    {
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        const duelresp::Option* o = Loop(m);
        REQUIRE(o != nullptr);
        CHECK(o->counter == duelresp::Option::Counter::None);
        CHECK(o->remap_spell_targets);
    }
    const StackEntry wave_bolt = Spell("Lightning Bolt", 63, { Idx(b.act, kP + 2) });   // at our Wave: it blinks
    site.spell = &wave_bolt;
    {
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        const duelresp::Option* o = Loop(m);
        REQUIRE(o != nullptr);
        CHECK(o->counter == duelresp::Option::Counter::Graveyard);   // the Wave is a new object (CR 400.7)
    }
}

TEST_CASE("Duel WP10e: the enters-trigger option exiles the entering creature after its trigger")
{
    Board b = MakeBoard();
    ProjectOwn(b);
    const StackEntry finks = Spell("Kitchen Finks", 61, {});
    duelhook::WindowSite site;
    site.window = duelhook::Window::EtbTrigger;
    site.spell = &finks;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* o = Loop(m);
    REQUIRE(o != nullptr);   // offered with no other creature: the entering one is its target
    REQUIRE(o->after_resolve);
    GameState a = b.act;
    o->resolve(a);
    Put(a, "Kitchen Finks", 61, 0);   // the spell resolved: the Finks entered (its trigger resolved inline)
    RefreshTypeStatics(a);
    o->after_resolve(a);
    CHECK(At(a, 61) == nullptr);
    CHECK(InExile(a, 61));
    // The flag the engine opens the window on (CardDefinition::self_etb_trigger, from the parameter keys).
    CHECK(D("Kitchen Finks").self_etb_trigger);
    CHECK(D("Ravenous Chupacabra").self_etb_trigger);
    CHECK(D("Silvergill Adept").self_etb_trigger);
    CHECK_FALSE(D("Goblin Guide").self_etb_trigger);
    CHECK_FALSE(D("Llanowar Elves").self_etb_trigger);
    CHECK_FALSE(D("Sacred Foundry").self_etb_trigger);   // a replacement (pay life or enter tapped), no trigger
}

TEST_CASE("Duel WP10e: Wave saves a small enchantment creature from Massacre Wurm's enters trigger")
{
    Board b = MakeBoard();
    Put(b.own, "Enchantress's Presence", 7);   // 3/3; the Wurm leaves it alive
    RefreshTypeStatics(b.own);
    ProjectOwn(b);
    const StackEntry wurm = Spell("Massacre Wurm", 61, {});
    REQUIRE(D("Massacre Wurm").self_etb_trigger);
    duelhook::WindowSite site;
    site.window = duelhook::Window::EtbTrigger;
    site.spell = &wurm;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* save = nullptr;
    const duelresp::Option* combined = nullptr;
    for (const duelresp::Option& o : m)
    {
        if (o.label.find("Parallax Wave exiles Exploration before Massacre Wurm") == 0) { save = &o; }
        if (o.label.find("Opalescence loop") != std::string::npos
            && o.label.find("then Parallax Wave exiles Exploration") != std::string::npos) { combined = &o; }
        CHECK(o.label.find("(blink)") == std::string::npos);
    }
    REQUIRE(save != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::None);
    REQUIRE(combined != nullptr);
    CHECK(combined->after_resolve);   // the combined sweep still exiles the entrant after its trigger
    {
        GameState swept = b.act, swept_own = b.own;
        REQUIRE(combined->resolve);
        REQUIRE(combined->pay);
        combined->resolve(swept);
        combined->pay(swept_own);
        CHECK(At(swept, kP + 4) == nullptr);
        Put(swept, "Massacre Wurm", 61, 0);
        RefreshTypeStatics(swept);
        FireOwnEtbTriggers(swept, 0, Idx(swept, 61));
        combined->after_resolve(swept);
        CHECK(At(swept, 61) == nullptr);
        CHECK(InExile(swept, 61));
    }
    GameState a = b.act, own = b.own;
    REQUIRE(save->resolve);
    REQUIRE(save->pay);
    save->resolve(a);
    save->pay(own);
    CHECK(At(a, kP + 4) == nullptr);
    CHECK(InExile(a, kP + 4));
    CHECK(At(own, 4) == nullptr);
    CHECK(InExile(own, 4));
    REQUIRE(At(a, kP + 2) != nullptr);
    CHECK(At(a, kP + 2)->fade_counters == 4);
    Put(a, "Massacre Wurm", 61, 0);
    RefreshTypeStatics(a);
    FireOwnEtbTriggers(a, 0, Idx(a, 61));
    CHECK(At(a, kP + 7) != nullptr);
    CHECK(At(a, kP + 4) == nullptr);   // it was absent when the debuff resolved
}

TEST_CASE("Duel WP10e: SearchResponse -- pass is always scored; a wins_ties option takes a tie and loses to a better one")
{
    GameState s = Fresh();
    // Scores by candidate y (0 = pass): the leaf's clock read as a plain key.
    auto run = [&](const std::vector<int>& score, const std::vector<bool>& ties)
    {
        return duel::SearchResponse(
            s, static_cast<int>(score.size()) - 1, [](int) { return 0; },
            [](GameState&, int, int, int) { return 0; },
            [&](GameState&, int, int y, int, int)
            {
                duel::FovScore f;
                f.won = score[static_cast<std::size_t>(y)];
                return f;
            },
            1, false, 1, [&](int y) { return ties[static_cast<std::size_t>(y)]; });
    };
    {   // all tied: the flagged option (2) wins over pass and over the unflagged option (1)
        const duel::RespSearchResult r = run({ 0, 0, 0 }, { false, false, true });
        CHECK(r.y == 2);
        CHECK(r.scored == 3);   // pass + both options
    }
    {   // unflagged: the tie keeps pass
        const duel::RespSearchResult r = run({ 0, 0, 0 }, { false, false, false });
        CHECK(r.y == 0);
    }
    {   // pass strictly better: pass
        const duel::RespSearchResult r = run({ 1, 0, 0 }, { false, false, true });
        CHECK(r.y == 0);
    }
    {   // an unflagged option strictly better than the flagged one: it wins
        const duel::RespSearchResult r = run({ 0, 2, 1 }, { false, false, true });
        CHECK(r.y == 1);
    }
    {   // the flagged option first and an unflagged one tying it later: the flagged keeps it
        const duel::RespSearchResult r = run({ 0, 1, 1 }, { false, true, false });
        CHECK(r.y == 1);
    }
}

TEST_CASE("Duel WP10e: the engine opens after-cast, then the enters-trigger window; the after-resolve part runs once "
          "the creature entered and its trigger resolved")
{
    (void)D("Kitchen Finks");
    AIEngine ai(MulliganProfile::DefaultProfile(), 1, 5);
    GameEngine eng(ai);
    for (const bool with_etb : { true, false })
    {
        GameState st = Fresh();
        st.active_player_index = 0;
        const std::string name = with_etb ? "Kitchen Finks" : "Goblin Guide";
        st.stack.push_back(Spell(name, 70, {}));
        static std::vector<duelhook::Window> seen;
        static int after_runs;
        static int life_at_after;
        static bool on_bf_at_after;
        static bool absent_at_window;
        seen.clear();
        after_runs = 0;
        life_at_after = 0;
        on_bf_at_after = false;
        absent_at_window = false;
        duelhook::t_window = [](GameState& s, duelhook::WindowSite& site) -> bool
        {
            seen.push_back(site.window);
            if (site.window != duelhook::Window::EtbTrigger) { return false; }
            absent_at_window = Idx(s, 70) < 0;
            site.after_resolve = [](GameState& g)
            {
                ++after_runs;
                life_at_after = g.players[0].life;
                on_bf_at_after = Idx(g, 70) >= 0;
            };
            return false;
        };
        eng.ResolveStackForDuelWindow(st);
        duelhook::t_window = nullptr;
        INFO(name);
        if (with_etb)
        {
            REQUIRE(seen.size() == 2);
            CHECK(seen[0] == duelhook::Window::AfterCast);
            CHECK(seen[1] == duelhook::Window::EtbTrigger);
            CHECK(absent_at_window);
            CHECK(after_runs == 1);
            CHECK(on_bf_at_after);
            CHECK(life_at_after == 22);   // Kitchen Finks' enters trigger (gain 2) resolved before
        }
        else
        {
            REQUIRE(seen.size() == 1);
            CHECK(seen[0] == duelhook::Window::AfterCast);
            CHECK(after_runs == 0);
        }
        CHECK_FALSE(duelhook::t_after_resolve.fn);
    }
}

TEST_CASE("Duel WP10e: our own turn -- the loop macro is offered against a duel opponent's creature, and sweeps")
{
    GameState s = Fresh();
    s.active_player_index = 0;
    s.deck_has_type_statics = true;
    s.deck_has_wave_opal_sweep = true;
    Put(s, "Opalescence", 1);
    Put(s, "Parallax Wave", 2);
    s.battlefield.back().fade_counters = 2;
    Put(s, "Plains", 6);
    Put(s, "Goblin Guide", kP + 50, 1);   // a duel opponent's creature (a projection)
    RefreshTypeStatics(s);
    const Permanent* w = At(s, 2);
    REQUIRE(w != nullptr);
    CHECK(WaveLoopSweepOffered(s, 0, *w));
    {   // no projection (a goldfish / control opponent's creature): not offered
        GameState g = s;
        g.battlefield[static_cast<std::size_t>(Idx(g, kP + 50))].card.m_number = GameState::kFirstOppSpawnNumber;
        CHECK_FALSE(WaveLoopSweepOffered(g, 0, *At(g, 2)));
    }
    {   // the opponent's turn (we are not active): not offered
        GameState g = s;
        g.active_player_index = 1;
        CHECK_FALSE(WaveLoopSweepOffered(g, 0, *At(g, 2)));
    }
    GameState g = s;
    ResolveFadeExileCreature(g, 0, 2, kWaveLoopSweepPin);
    CHECK(At(g, kP + 50) == nullptr);
    REQUIRE(At(g, 2) != nullptr);
    CHECK(At(g, 2)->fade_counters == 5);
}

// ALWAYS-SWEEP (USER 2026-12-11 Q2: "Always sweep makes sense for any opponent creatures."). The prune of the hold is
// Enchanted Evening's duel provider's (DuelAlwaysSweepsCreatures); every other provider, the deck's goldfish one included,
// leaves the sweep decisions searched. The trigger is a creature of the opponent's our Wave can TARGET
// (OpponentHasWaveTargetCreature), checked at the driver's windows (DuelRunner GenericWindow / SweepWindow) and in the
// lookahead (DuelChannel LookaheadOpponentCombat).
TEST_CASE("Duel always-sweep: Enchanted Evening's duel provider prunes the hold; no other provider does")
{
    duelprov::OpponentProfile opp;
    const EnchantedEveningDuel duel(opp);
    const EnchantedEveningProvider gold;
    CHECK(duel.DuelAlwaysSweepsCreatures());
    CHECK_FALSE(gold.DuelAlwaysSweepsCreatures());
    CHECK_FALSE(DefaultProvider().DuelAlwaysSweepsCreatures());
}

TEST_CASE("Duel always-sweep: the trigger is an opponent's creature our Wave can target")
{
    GameState s = Fresh();
    s.active_player_index = 0;
    s.deck_has_type_statics = true;
    s.deck_has_wave_opal_sweep = true;
    Put(s, "Opalescence", 1);
    Put(s, "Parallax Wave", 2);
    Put(s, "Plains", 6);
    Put(s, "Plains", kP + 40, 1);   // an opponent's land: no creature
    RefreshTypeStatics(s);
    CHECK_FALSE(OpponentHasWaveTargetCreature(s, 0));   // our own animated Wave / Opalescence do not count
    {
        GameState g = s;
        Put(g, "Slippery Bogle", kP + 41, 1);   // hexproof: the Wave cannot target it, so it forces nothing
        RefreshTypeStatics(g);
        CHECK_FALSE(OpponentHasWaveTargetCreature(g, 0));
        Put(g, "Goblin Guide", kP + 50, 1);
        CHECK(OpponentHasWaveTargetCreature(g, 0));
        // From the other side, our Wave (animated by our Opalescence: a creature without shroud or hexproof) is itself a
        // creature a Wave could target, so the trigger is true there too; the drivers ask it only for the sweeping side.
        CHECK(OpponentHasWaveTargetCreature(g, 1));
    }
    {
        GameState g = s;
        Put(g, "Sterling Grove", kP + 42, 1);   // an opponent's enchantment our Opalescence animates
        RefreshTypeStatics(g);
        CHECK(OpponentHasWaveTargetCreature(g, 0));
    }
}

TEST_CASE("Duel always-sweep: the lookahead sweeps the projected opponent's creatures before its attack")
{
    duelprov::OpponentProfile opp;
    const EnchantedEveningDuel duel(opp);
    const EnchantedEveningProvider gold;
    auto make = [](bool opal)
    {
        GameState s = Fresh();
        s.active_player_index = 0;
        s.deck_has_type_statics = true;
        s.deck_has_wave_opal_sweep = true;
        if (opal) { Put(s, "Opalescence", 1); }
        Put(s, "Parallax Wave", 2);
        Put(s, "Plains", 6);
        Put(s, "Goblin Guide", kP + 50, 1);   // a 2/2 haste attacker of the opponent's (a projection)
        RefreshTypeStatics(s);
        return s;
    };
    duel::t_lookahead = duel::LookaheadCfg{};
    duel::t_lookahead.blocks = duel::Blocks::None;
    {   // Enchanted Evening's duel provider, loop live: the Guide is exiled for good before it attacks
        GameState s = make(true);
        s.m_provider = &duel;
        CHECK(duel::LookaheadOpponentCombat(s));
        CHECK(s.players[0].life == 20);
        CHECK(At(s, kP + 50) == nullptr);
        REQUIRE(At(s, 2) != nullptr);
        CHECK(At(s, 2)->fade_counters == 5);   // the loop's blink: the Wave is back with five counters
    }
    {   // the goldfish provider: no sweep before the attack (its end step's ruled sweep is the rollout's, after this)
        GameState s = make(true);
        s.m_provider = &gold;
        CHECK(duel::LookaheadOpponentCombat(s));
        CHECK(s.players[0].life == 18);
        CHECK(At(s, kP + 50) != nullptr);
    }
    {   // no Opalescence: the loop is not live, nothing is swept
        GameState s = make(false);
        s.m_provider = &duel;
        CHECK(duel::LookaheadOpponentCombat(s));
        CHECK(s.players[0].life == 18);
        CHECK(At(s, kP + 50) != nullptr);
    }
    duel::t_lookahead = duel::LookaheadCfg{};
}

// LINKED-EXILE RELEASE (duel forensics M2, stompy gi2): Opalescence + a Wave at 1 counter holding an opponent's creature
// linked, no opposing creature on the battlefield. The sweep blinks the Wave (its leave trigger returns the creature as
// a new object, CR 607.2a / 400.7) and the fresh Wave exiles it for good, so the Wave no longer fades with it linked.
// A Wave holding one of OUR cards keeps the old rule (no top-up while linked).
TEST_CASE("Duel WP10e: the loop releases and re-exiles an opponent's creature the Wave holds linked")
{
    auto make = [](int victim_owner)
    {
        GameState s = Fresh();
        s.active_player_index = 0;
        s.deck_has_type_statics = true;
        s.deck_has_wave_opal_sweep = true;
        Put(s, "Opalescence", 1);
        Put(s, "Parallax Wave", 2);
        Put(s, "Plains", 6);
        Put(s, "Goblin Guide", victim_owner == 1 ? kP + 50 : 50, victim_owner);
        RefreshTypeStatics(s);
        REQUIRE(FadeExilePermanent(s, 0, 2, "Parallax Wave", victim_owner == 1 ? kP + 50 : 50, /*linked=*/true));
        s.battlefield[static_cast<std::size_t>(Idx(s, 2))].fade_counters = 1;
        REQUIRE(At(s, 2)->linked_exile_number != 0);
        return s;
    };
    auto linked_left = [](const GameState& s)
    { return std::count_if(s.exile.begin(), s.exile.end(), [](const Card& c) { return CardIsExileUntilLeaves(c); }); };
    auto on_bf = [](const GameState& s, const char* name)
    { return std::count_if(s.battlefield.begin(), s.battlefield.end(), [&](const Permanent& p) { return p.card.m_name.str() == name; }); };
    {
        GameState s = make(1);
        CHECK_FALSE(OpponentHasWaveTargetCreature(s, 0));
        CHECK(PerformWaveOpalSweep(s) > 0);
        CHECK(linked_left(s) == 0);                  // nothing left for a fading Wave to give back
        CHECK(on_bf(s, "Goblin Guide") == 0);        // exiled for good
        CHECK(std::any_of(s.exile.begin(), s.exile.end(), [](const Card& c) { return c.m_name.str() == "Goblin Guide"; }));
        REQUIRE(on_bf(s, "Parallax Wave") == 1);
        for (const Permanent& p : s.battlefield)
        { if (p.card.m_name.str() == "Parallax Wave") { CHECK(p.fade_counters == 5); CHECK(p.linked_exile_number == 0); } }
    }
    {   // our own card linked: the old rule (no release)
        GameState s = make(0);
        CHECK(PerformWaveOpalSweep(s) == 0);
        CHECK(linked_left(s) == 1);
        CHECK(At(s, 2)->fade_counters == 1);
    }
}
