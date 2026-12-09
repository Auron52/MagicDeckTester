// DUEL WP10b (docs/design/duel-audit-round2.md WP10 / R2-13): Enchanted Evening's response menu on the opponent's turn.
//   * After a cast that targets only our permanents: Parallax Wave exiles each target (one fade counter each) so the
//     spell loses every target and does not resolve (the window's graveyard route); the blink form then exiles the Wave
//     itself, so the targets and the Wave (five fresh counters) come back at once. Sterling Grove's shroud is lifted by
//     exiling it first. A targeted Grove may be sacrificed for its tutor instead.
//   * After a target-less sweeper (Pyroclasm): only the permanents it would kill are offered for the Wave, the most
//     valuable first; a threatened Grove may be sacrificed (alone, or with the Wave saving the rest).
//   * After a cast that targets only the active side's creatures (a pump): the Wave exiles them; parked linked in ours.
//   * After blockers: a blocker of ours that its attacker would kill is offered for the Wave.
//   * After attackers: a non-attacking lord whose leaving shrinks the attack is offered for the Wave.
//   * The windows named before the turn follow our board (a Wave with counters, a Grove).
#include <doctest/doctest.h>

#include "ai/duel/DuelResponse.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"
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

const CardDefinition& D10(const std::string& name)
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

Card C10(const std::string& name, int number)
{
    Card c = D10(name).card;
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
    p.card = C10(name, number);
    p.controller_index = p.owner_index = controller;
    if (D10(name).params.fading_counters > 0) { p.fade_counters = D10(name).params.fading_counters; }
    s.battlefield.push_back(p);
}

GameState Fresh10()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

// Our state (Enchanted Evening, player 0): Opalescence (#1), Parallax Wave (#2, five counters), Enchantress's Presence
// (#3, 3/3 under Opalescence), Exploration (#4, 1/1), a Plains (#6) and -- `grove` -- Sterling Grove (#5, 2/2). The
// library holds enchantments for the Grove's tutor. The active side's state: our board projected (with the cross-side
// type statics), its creatures put by the caller.
struct Board
{
    GameState own, act;
};
Board MakeBoard(bool grove)
{
    Board b{ Fresh10(), Fresh10() };
    GameState& o = b.own;
    o.deck_has_type_statics = true;
    o.deck_has_enchantment_shroud = grove;
    o.deck_has_wave_opal_sweep = true;
    Put(o, "Opalescence", 1);
    Put(o, "Parallax Wave", 2);
    Put(o, "Enchantress's Presence", 3);
    Put(o, "Exploration", 4);
    if (grove) { Put(o, "Sterling Grove", 5); }
    Put(o, "Plains", 6);
    o.players[0].library.push_back(C10("Enchanted Evening", 20));
    o.players[0].library.push_back(C10("Plains", 21));
    o.players[0].library.push_back(C10("Plains", 22));
    RefreshTypeStatics(o);
    duel::ArmCrossSide(b.act, { C10("Opalescence", 90), C10("Enchanted Evening", 91) });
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

const duelresp::Option* Labelled(const std::vector<duelresp::Option>& m, const std::string& part, bool blink)
{
    for (const duelresp::Option& o : m)
    {
        const bool is_blink = o.label.find("(blink)") != std::string::npos;
        if (o.label.find(part) != std::string::npos && is_blink == blink) { return &o; }
    }
    return nullptr;
}

std::string Labels(const std::vector<duelresp::Option>& m)
{
    std::string s;
    for (const duelresp::Option& o : m) { s += "[" + o.label + "] "; }
    return s;
}

// WP10e: on these boards the Wave + Opalescence loop is live and an opponent creature is present, so the loop sweep is
// the one option left where WP10b itself offers nothing.
bool OnlyLoopSweep(const std::vector<duelresp::Option>& m)
{
    return m.size() == 1 && m[0].label.find("Opalescence loop") != std::string::npos;
}

StackEntry Spell(const std::string& name, int number, const std::vector<int>& target_idx)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = C10(name, number);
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
}  // namespace

TEST_CASE("Duel WP10b: a burn spell at our Opalescence creature -- the Wave exiles it (the spell has no target), or "
          "blinks it back with a fresh Wave")
{
    Board b = MakeBoard(/*grove=*/false);
    Put(b.act, "Goblin Guide", 50);
    ProjectOwn(b);
    REQUIRE(At(b.act, kP + 3) != nullptr);
    const StackEntry bolt = Spell("Lightning Bolt", 60, { Idx(b.act, kP + 3) });
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &bolt;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Enchantress's Presence", false);
    const duelresp::Option* blink = Labelled(m, "Parallax Wave exiles Enchantress's Presence", true);
    REQUIRE(save != nullptr);
    REQUIRE(blink != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::Graveyard);
    CHECK(blink->counter == duelresp::Option::Counter::Graveyard);
    CHECK(save->answerable);
    {   // exile alone: gone in both states, linked, one counter off the Wave and its projection
        GameState a = b.act, o = b.own;
        save->resolve(a);
        save->pay(o);
        CHECK(At(a, kP + 3) == nullptr);
        CHECK(InExile(a, kP + 3));
        REQUIRE(At(a, kP + 2) != nullptr);
        CHECK(At(a, kP + 2)->fade_counters == 4);
        CHECK(At(o, 3) == nullptr);
        CHECK(InExile(o, 3));
        REQUIRE(At(o, 2) != nullptr);
        CHECK(At(o, 2)->fade_counters == 4);
        // The Wave leaving returns it (CR 610.3c).
        ctrlinject::ApplyOwnerOp(o, ctrlinject::OwnerOp::Destroy, { 2 });
        CHECK(At(o, 3) != nullptr);
    }
    {   // blink: both come back at once, the Wave with five counters
        GameState a = b.act, o = b.own;
        const int t_before = LethalToughness(*At(a, kP + 3), a);
        CHECK(t_before == 3);   // Enchantress's Presence, mana value 3, under the projected Opalescence
        blink->resolve(a);
        blink->pay(o);
        // The returned projection is the same 3/3 creature in the active state (it can block again this turn).
        REQUIRE(At(a, kP + 3) != nullptr);
        CHECK((At(a, kP + 3)->card.IsCreature() || At(a, kP + 3)->is_animated));
        CHECK(LethalToughness(*At(a, kP + 3), a) == t_before);
        CHECK(At(o, 3) != nullptr);
        REQUIRE(At(o, 2) != nullptr);
        CHECK(At(o, 2)->fade_counters == 5);
        CHECK(At(a, kP + 3) != nullptr);
        REQUIRE(At(a, kP + 2) != nullptr);
        CHECK(At(a, kP + 2)->fade_counters == 5);
    }
    // A Bolt at the opponent's face: nothing to answer.
    StackEntry face = Spell("Lightning Bolt", 61, {});
    Target pl;
    pl.type = Target::Type::Player;
    pl.player_index = 1;
    face.targets.push_back(pl);
    site.spell = &face;
    INFO(Labels(Menu(b, site)));
    CHECK(OnlyLoopSweep(Menu(b, site)));
}

TEST_CASE("Duel WP10b: Sterling Grove -- its shroud is lifted by exiling it first; a targeted Grove may be sacrificed "
          "for its tutor (the spell then has no target)")
{
    Board b = MakeBoard(/*grove=*/true);
    ProjectOwn(b);
    {
        const StackEntry bolt = Spell("Lightning Bolt", 60, { Idx(b.act, kP + 3) });
        duelhook::WindowSite site;
        site.window = duelhook::Window::AfterCast;
        site.spell = &bolt;
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Sterling Grove, Enchantress's Presence", false);
        REQUIRE(save != nullptr);
        GameState o = b.own;
        save->pay(o);
        CHECK(InExile(o, 5));
        CHECK(InExile(o, 3));
        CHECK(At(o, 2)->fade_counters == 3);
    }
    {
        const StackEntry bolt = Spell("Lightning Bolt", 60, { Idx(b.act, kP + 5) });
        duelhook::WindowSite site;
        site.window = duelhook::Window::AfterCast;
        site.spell = &bolt;
        const std::vector<duelresp::Option> m = Menu(b, site);
        INFO(Labels(m));
        const duelresp::Option* sac = Labelled(m, "Sterling Grove sacrificed (tutor Enchanted Evening)", false);
        REQUIRE(sac != nullptr);
        CHECK(sac->counter == duelresp::Option::Counter::Graveyard);
        GameState a = b.act, o = b.own;
        sac->pay_active(a);
        CHECK(At(a, kP + 5) == nullptr);
        CHECK(At(a, kP + 6)->tapped);   // the Plains paid {1}
        sac->pay(o);
        CHECK(At(o, 5) == nullptr);
        CHECK(At(o, 6)->tapped);
        REQUIRE(!o.players[0].library.empty());
        CHECK(o.players[0].library.RawAt(0).m_name.str() == "Enchanted Evening");
        // With the Plains already tapped the Grove cannot be paid for: no sacrifice offered.
        Board t = b;
        At(t.own, 6) != nullptr ? void(t.own.battlefield[static_cast<std::size_t>(Idx(t.own, 6))].tapped = true) : void();
        CHECK(Labelled(Menu(t, site), "Sterling Grove sacrificed", false) == nullptr);
    }
}

TEST_CASE("Duel WP10b: a sweeper -- only what it would kill is offered for the Wave; a threatened Grove may be sacrificed")
{
    Board b = MakeBoard(/*grove=*/true);
    ProjectOwn(b);
    const StackEntry clasm = Spell("Pyroclasm", 70, {});
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &clasm;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    // Grove 2/2 and Exploration 1/1 die to 2 damage; Presence 3/3 and the Wave 4/4 do not.
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Sterling Grove, Exploration", false);
    REQUIRE(save != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::None);
    for (const duelresp::Option& o : m) { CHECK(o.label.find("Presence") == std::string::npos); }
    CHECK(Labelled(m, "Sterling Grove sacrificed (tutor Enchanted Evening) in response", false) != nullptr);
    const duelresp::Option* both = Labelled(m, "Sterling Grove sacrificed (tutor Enchanted Evening), Parallax Wave exiles "
                                               "Exploration", false);
    REQUIRE(both != nullptr);
    GameState o = b.own;
    both->pay(o);
    CHECK(At(o, 5) == nullptr);
    CHECK(InExile(o, 4));
    CHECK(At(o, 2)->fade_counters == 4);
    // Nothing threatened (no Grove, a 1-damage sweep would kill only Exploration): a sweep of 0 offers nothing.
    Board n = MakeBoard(false);
    ProjectOwn(n);
    StackEntry quake = Spell("Rolling Earthquake", 71, {});
    quake.chosen_x = 0;
    site.spell = &quake;
    CHECK(Menu(n, site).empty());
}

TEST_CASE("Duel WP10b: a pump on the active side's creature -- the Wave exiles it (no target left), parked linked in ours")
{
    Board b = MakeBoard(false);
    Put(b.act, "Goblin Guide", 50);
    ProjectOwn(b);
    const StackEntry pump = Spell("Invigorate", 62, { Idx(b.act, 50) });
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &pump;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* ex = Labelled(m, "Parallax Wave exiles Goblin Guide", false);
    REQUIRE(ex != nullptr);
    CHECK(ex->counter == duelresp::Option::Counter::Graveyard);
    GameState a = b.act, o = b.own;
    ex->resolve(a);
    ex->pay(o);
    CHECK(At(a, 50) == nullptr);
    CHECK(InExile(a, 50));
    CHECK(At(a, kP + 2)->fade_counters == 4);
    CHECK(At(o, 2)->fade_counters == 4);
    CHECK(InExile(o, kP + 50));   // parked linked to our Wave (E10)
}

TEST_CASE("Duel WP10b: after blockers -- a blocker of ours its attacker would kill is offered for the Wave")
{
    Board b = MakeBoard(false);
    Put(b.act, "Goblin Guide", 50);
    ProjectOwn(b);
    std::vector<int> atk{ Idx(b.act, 50) };
    std::vector<std::vector<int>> rows{ { kP + 4 } };   // Exploration (1/1) blocks the 2/2
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterBlockers;
    site.atk_idx = &atk;
    site.declared_n = 1;
    site.blocks = &rows;
    std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Exploration after blockers", false);
    REQUIRE(save != nullptr);
    GameState a = b.act;
    save->resolve(a);
    CHECK(At(a, kP + 4) == nullptr);
    // Presence (3/3) blocking the 2/2 is not threatened: nothing offered.
    rows = { { kP + 3 } };
    INFO(Labels(Menu(b, site)));
    CHECK(OnlyLoopSweep(Menu(b, site)));
}

TEST_CASE("Duel WP10b: after attackers -- a non-attacking lord that pumps the attack is offered for the Wave")
{
    Board b = MakeBoard(false);
    Put(b.act, "Lord of Atlantis", 50);
    Put(b.act, "Silvergill Adept", 51);
    Put(b.act, "Goblin Guide", 52);   // not pumped by anything: never offered
    ProjectOwn(b);
    std::vector<int> atk{ Idx(b.act, 51) };
    duelhook::WindowSite site;
    site.window = duelhook::Window::AfterAttackers;
    site.atk_idx = &atk;
    site.declared_n = 1;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    // WP10e: the loop is live on this board (Opalescence + Wave), so the loop sweep comes first.
    REQUIRE(m.size() == 2);
    CHECK(m[0].label.find("Opalescence loop") != std::string::npos);
    CHECK(m[1].label.find("Lord of Atlantis") != std::string::npos);
}

TEST_CASE("Duel WP10b: the windows EE names before the opponent's turn follow its board")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    using duelhook::Window;
    using duelhook::WindowBit;
    Board b = MakeBoard(false);
    // WP10e: the loop is live on this board, so begin combat and the enters-trigger window are named too.
    CHECK(prov.DuelResponseWindows(b.own)
          == (WindowBit(Window::AfterCast) | WindowBit(Window::AfterBlockers) | WindowBit(Window::AfterAttackers)
              | WindowBit(Window::BeginCombat) | WindowBit(Window::EtbTrigger)));
    {   // without the Opalescence: WP10b's windows only
        GameState o = b.own;
        o.battlefield.erase(o.battlefield.begin() + Idx(o, 1));
        RefreshTypeStatics(o);
        CHECK(prov.DuelResponseWindows(o)
              == (WindowBit(Window::AfterCast) | WindowBit(Window::AfterBlockers) | WindowBit(Window::AfterAttackers)));
    }
    GameState g = Fresh10();
    Put(g, "Sterling Grove", 5);
    CHECK(prov.DuelResponseWindows(g) == (WindowBit(Window::AfterCast) | WindowBit(Window::AfterBlockers)));
    CHECK(prov.DuelResponseWindows(Fresh10()) == 0u);
}
