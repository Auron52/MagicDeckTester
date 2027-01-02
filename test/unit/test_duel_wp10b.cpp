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
//   * Beginning of combat: Emrakul and Kalonian Hydra are offered before their attack triggers exist.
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
#include <utility>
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
    duelhook::PrioritySite site;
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

TEST_CASE("Duel M1: Force of Vigor at AfterCast offers each Remedy target set and each payment")
{
    Board b{ Fresh10(), Fresh10() };
    for (int n = 10; n < 14; ++n) { Put(b.own, "Forest", n); }
    b.own.players[0].hand.push_back(C10("Force of Vigor", 30));
    b.own.players[0].hand.push_back(C10("Force of Vigor", 31));
    b.own.players[0].hand.push_back(C10("Wild Growth", 32));
    Put(b.act, "Tainted Remedy", 50);
    Put(b.act, "Tainted Remedy", 51);
    ProjectOwn(b);
    const StackEntry aria = Spell("Aria of Flame", 60, {});
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &aria;
    const std::vector<duelresp::Option> m = Menu(b, site);
    const auto f = [&](int card, const std::string& payment, const std::string& targets)
    {
        for (const duelresp::Option& o : m)
        {
            if (o.spell_number == card && o.label.find(payment) != std::string::npos
                && o.label.find(targets) != std::string::npos) { return &o; }
        }
        return static_cast<const duelresp::Option*>(nullptr);
    };
    INFO(Labels(m));
    CHECK(f(30, "(mana)", "Tainted Remedy, Tainted Remedy") != nullptr);
    CHECK(f(31, "pitch Wild Growth", "Tainted Remedy, Tainted Remedy") != nullptr);
    CHECK(f(30, "pitch Force of Vigor", "Tainted Remedy, Tainted Remedy") != nullptr);
    const duelresp::Option* mana = f(30, "(mana)", "Tainted Remedy, Tainted Remedy");
    REQUIRE(mana != nullptr);
    CHECK(mana->spell_def == &D10("Force of Vigor"));
    CHECK(mana->counter == duelresp::Option::Counter::None);
    CHECK(mana->remap_spell_targets);
    GameState active = b.act, owner = b.own;
    mana->pay_active(active);
    mana->pay(owner);
    mana->resolve(active);
    CHECK(Idx(active, 50) < 0);
    CHECK(Idx(active, 51) < 0);
    CHECK(owner.players[0].graveyard.size() == 1);
    for (int n = 10; n < 14; ++n)
    {
        REQUIRE(At(active, kP + n) != nullptr);
        CHECK(At(active, kP + n)->tapped);
        REQUIRE(At(owner, n) != nullptr);
        CHECK(At(owner, n)->tapped);
    }
}

TEST_CASE("Duel M1: a countered pitched Force spends its cards; a later window sees only the other Force")
{
    Board b{ Fresh10(), Fresh10() };
    for (int n = 10; n < 14; ++n) { Put(b.own, "Forest", n); }
    b.own.players[0].hand.push_back(C10("Force of Vigor", 30));
    b.own.players[0].hand.push_back(C10("Force of Vigor", 31));
    b.own.players[0].hand.push_back(C10("Wild Growth", 32));
    Put(b.act, "Tainted Remedy", 50);
    Put(b.act, "Tainted Remedy", 51);
    ProjectOwn(b);
    const StackEntry aria = Spell("Aria of Flame", 60, {});
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &aria;
    const std::vector<duelresp::Option> first = Menu(b, site);
    const duelresp::Option* pitch = nullptr;
    for (const duelresp::Option& o : first)
    {
        if (o.spell_number == 30 && o.label.find("pitch Wild Growth") != std::string::npos
            && o.label.find("Tainted Remedy, Tainted Remedy") != std::string::npos)
        { pitch = &o; break; }
    }
    REQUIRE(pitch != nullptr);
    pitch->pay(b.own);   // the active side counters it, so resolve is skipped
    CHECK(Idx(b.act, 50) >= 0);
    CHECK(Idx(b.act, 51) >= 0);
    CHECK(InExile(b.own, 32));
    REQUIRE(b.own.players[0].graveyard.size() == 1);
    CHECK(b.own.players[0].graveyard[0].m_number == 30);
    const StackEntry justice = Spell("Fiery Justice", 61, {});
    site.spell = &justice;
    const std::vector<duelresp::Option> second = Menu(b, site);
    INFO(Labels(second));
    bool second_mana = false;
    for (const duelresp::Option& o : second)
    {
        CHECK(o.spell_number != 30);
        CHECK(o.label.find("pitch ") == std::string::npos);
        if (o.spell_number == 31 && o.label.find("(mana)") != std::string::npos) { second_mana = true; }
    }
    CHECK(second_mana);
}

// The 2026-12-18 K8 A/B (EE vs Anti-Lifegain): 14 of 27 after-cast Forces destroyed only EE's OWN permanents
// (K8__antilife__e011_g10n round 3: "Force of Vigor (pitch Utopia Sprawl) -> Oblivion Ring (opp)" on B's Tainted Remedy
// cast). The duel menu bypassed EnchantedEveningProvider::DestroyUpToArtEnchTargetOptions (the USER's own-target prune,
// 2026-11-29), and the window's scorer does not price our non-creature permanents, so noise picked them.
TEST_CASE("Duel M1: Force of Vigor at AfterCast never offers a set holding our own permanent; a human keeps them")
{
    Board b{ Fresh10(), Fresh10() };
    for (int n = 10; n < 14; ++n) { Put(b.own, "Forest", n); }
    Put(b.own, "Exploration", 15);
    Put(b.own, "Oblivion Ring", 16);
    b.own.players[0].hand.push_back(C10("Force of Vigor", 30));
    b.own.players[0].hand.push_back(C10("Wild Growth", 32));
    Put(b.act, "Tainted Remedy", 50);
    ProjectOwn(b);
    REQUIRE(At(b.act, kP + 15) != nullptr);
    REQUIRE(At(b.act, kP + 16) != nullptr);
    REQUIRE(DestroyUpToArtEnchTargetLegal(b.act, 1, *At(b.act, kP + 15), Card::Bit(Color::Green)));   // a legal target: only the prune drops it
    const StackEntry cutter = Spell("Skyshroud Cutter", 60, {});
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &cutter;
    auto forces = [](const std::vector<duelresp::Option>& m)
    {
        std::vector<const duelresp::Option*> f;
        for (const duelresp::Option& o : m) { if (o.spell_number == 30) { f.push_back(&o); } }
        return f;
    };
    auto names_own = [](const duelresp::Option& o)
    { return o.label.find("Exploration") != std::string::npos || o.label.find("Oblivion Ring") != std::string::npos; };

    // The engine responder: Tainted Remedy alone, by mana and by the pitch; nothing of ours.
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const auto f = forces(m);
    CHECK(f.size() == 2);
    for (const duelresp::Option* o : f)
    {
        CHECK_FALSE(names_own(*o));
        CHECK(o->label.find("-> Tainted Remedy") != std::string::npos);
        CHECK(o->label.find("(opp)") == std::string::npos);
    }

    // A HUMAN responder keeps every legal set (human play is never pruned), our own included.
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    std::vector<duelresp::Option> hm;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    mc.human = true;
    prov.DuelResponseMenu(mc, hm);
    INFO(Labels(hm));
    const auto hf = forces(hm);
    CHECK(hf.size() > f.size());
    CHECK(std::any_of(hf.begin(), hf.end(), [&](const duelresp::Option* o) { return names_own(*o); }));
}

TEST_CASE("Duel M1: Force reports a persisted target's departure, but not an indestructible survivor")
{
    GameState s = Fresh10();
    s.deck_has_type_statics = true;
    Put(s, "Enchanted Evening", 70);
    Put(s, "Kitchen Finks", 50);
    Put(s, "Tainted Remedy", 51);
    s.battlefield[static_cast<std::size_t>(Idx(s, 51))].card.AddKeyword(Keyword::Indestructible);
    RefreshTypeStatics(s);
    REQUIRE(DestroyUpToArtEnchTargetLegal(s, 0, *At(s, 50), Card::Bit(Color::Green)));
    REQUIRE(DestroyUpToArtEnchTargetLegal(s, 0, *At(s, 51), Card::Bit(Color::Green)));

    std::vector<int> departed;
    ResolveDestroyUpToArtEnch(s, 0, D10("Force of Vigor"), DestroyUpToArtEnchPin({ 50, 51 }), &departed);
    CHECK(At(s, 50) != nullptr);   // persist returned it under the same card number, but it is a new object
    CHECK(At(s, 51) != nullptr);   // indestructible: the original object survived
    CHECK(departed == std::vector<int>{ 50 });

    GameState image = Fresh10();
    image.deck_has_type_statics = true;
    Put(image, "Enchanted Evening", 70);
    Put(image, "Kitchen Finks", 50);
    image.battlefield[static_cast<std::size_t>(Idx(image, 50))].copy_printed_name = "Phantasmal Image";
    RefreshTypeStatics(image);
    departed.clear();
    ResolveDestroyUpToArtEnch(image, 0, D10("Force of Vigor"), DestroyUpToArtEnchPin({ 50 }), &departed);
    CHECK(departed == std::vector<int>{ 50 });   // the Image sacrificed itself when targeted
}

TEST_CASE("Duel WP10b: Sterling Grove -- its shroud is lifted by exiling it first; a targeted Grove may be sacrificed "
          "for its tutor (the spell then has no target)")
{
    Board b = MakeBoard(/*grove=*/true);
    ProjectOwn(b);
    {
        const StackEntry bolt = Spell("Lightning Bolt", 60, { Idx(b.act, kP + 3) });
        duelhook::PrioritySite site;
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
        duelhook::PrioritySite site;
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
    duelhook::PrioritySite site;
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
    duelhook::PrioritySite site;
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
    duelhook::PrioritySite site;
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
    duelhook::PrioritySite site;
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

TEST_CASE("Duel M1: a Wave can exile Emrakul or Kalonian Hydra before attack triggers")
{
    Board b = MakeBoard(false);
    b.own.battlefield.erase(b.own.battlefield.begin() + Idx(b.own, 1));   // no Opalescence loop
    RefreshTypeStatics(b.own);
    Put(b.act, "Emrakul, the Aeons Torn", 50);
    Put(b.act, "Kalonian Hydra", 51);
    b.act.battlefield[static_cast<std::size_t>(Idx(b.act, 51))].counters.Add(Counter::Type::PlusOnePlusOne, 4);
    Put(b.act, "Goblin Guide", 52);
    ProjectOwn(b);
    duelhook::PrioritySite site;
    site.window = duelhook::Window::BeginCombat;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    REQUIRE(m.size() == 2);
    for (const auto& [name, number] : std::vector<std::pair<std::string, int>>{
             { "Emrakul, the Aeons Torn", 50 }, { "Kalonian Hydra", 51 } })
    {
        const duelresp::Option* exile = Labelled(m, "exiles " + name + " before attackers", false);
        REQUIRE(exile != nullptr);
        GameState a = b.act, o = b.own;
        exile->resolve(a);
        exile->pay(o);
        CHECK(At(a, number) == nullptr);
        CHECK(InExile(a, number));
        CHECK(At(o, 2)->fade_counters == 4);
        CHECK(InExile(o, kP + number));
    }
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
    {   // without the Opalescence: WP10b's windows, plus (S12FIX-EE item 1, MTG_DUEL_EE_WAVE_ETB default ON) the
        // enters-trigger window, which a live plain Wave now answers (an ETB that benefits the other creatures).
        GameState o = b.own;
        o.battlefield.erase(o.battlefield.begin() + Idx(o, 1));
        RefreshTypeStatics(o);
        CHECK(prov.DuelResponseWindows(o)
              == (WindowBit(Window::AfterCast) | WindowBit(Window::AfterBlockers) | WindowBit(Window::BeginCombat)
                  | WindowBit(Window::AfterAttackers) | WindowBit(Window::EtbTrigger)));
    }
    GameState g = Fresh10();
    Put(g, "Sterling Grove", 5);
    CHECK(prov.DuelResponseWindows(g) == (WindowBit(Window::AfterCast) | WindowBit(Window::AfterBlockers)));
    CHECK(prov.DuelResponseWindows(Fresh10()) == 0u);
}

// ==== THE COMBO IS DEFENSIVE (USER 2026-12-12) ======================================================================
// "Removal cannot hit any enchantment creature with Parallax Wave and Opalescence out because you can exile in response
// and after exile parallax wave to bring it back. Even sweepers are not capable of fully wiping the board ... Also, with
// two Parallax wave one can defend the other." and "Searing Blaze can be confounded this way."
namespace
{
// A fixed-target burn spell as the duel burn providers cast it: its targets in the FIXED-BURN PIN (card numbers in
// tutor_target; SearchesFixedBurnTargets), not in StackEntry::targets. The caster is the active side (player 0).
StackEntry PinnedBurn(const std::string& name, int number, int first, int second = -2, int paired = -1)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = C10(name, number);
    e.controller_index = 0;
    e.tutor_target = EncodeFixedBurnPin(FixedBurnPin{ first, second, paired });
    return e;
}
duelhook::PrioritySite AfterCastSite(const StackEntry& e)
{
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &e;
    return site;
}
const duelresp::Option* LabelledExact(const std::vector<duelresp::Option>& m, const std::string& part, bool ties)
{
    for (const duelresp::Option& o : m)
    { if (o.label.find(part) != std::string::npos && o.wins_ties == ties) { return &o; } }
    return nullptr;
}
}  // namespace

TEST_CASE("Duel EE defence (a): a PINNED Lightning Bolt at our Opalescence creature is answered by the Wave")
{
    Board b = MakeBoard(/*grove=*/false);
    ProjectOwn(b);
    const StackEntry bolt = PinnedBurn("Lightning Bolt", 60, kP + 3);
    REQUIRE(bolt.targets.empty());   // the real cast's shape: nothing in StackEntry::targets
    const duelhook::PrioritySite site = AfterCastSite(bolt);
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Enchantress's Presence", false);
    const duelresp::Option* blink = Labelled(m, "Parallax Wave exiles Enchantress's Presence", true);
    REQUIRE(save != nullptr);
    REQUIRE(blink != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::Graveyard);   // its only target gone: it does not resolve
    CHECK(blink->counter == duelresp::Option::Counter::Graveyard);
    CHECK(blink->drop_spell_targets.empty());
    GameState a = b.act, o = b.own;
    blink->resolve(a);
    blink->pay(o);
    CHECK(At(a, kP + 3) != nullptr);
    CHECK(At(o, 3) != nullptr);
    CHECK(At(o, 2)->fade_counters == 5);
    // Bolt at the opponent's own face: nothing to save.
    const StackEntry face = PinnedBurn("Lightning Bolt", 61, 0);
    CHECK(Menu(b, AfterCastSite(face)).empty());
}

TEST_CASE("Duel EE defence (a'): removal at the Wave itself -- the Wave exiles itself in response and comes back fresh")
{
    Board b = MakeBoard(/*grove=*/false);
    b.own.battlefield[static_cast<std::size_t>(Idx(b.own, 2))].fade_counters = 2;
    ProjectOwn(b);
    const StackEntry bolt = PinnedBurn("Lightning Bolt", 60, kP + 2);
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(bolt));
    INFO(Labels(m));
    const duelresp::Option* self = Labelled(m, "Parallax Wave exiles itself (blink)", true);
    REQUIRE(self != nullptr);
    CHECK(self->counter == duelresp::Option::Counter::Graveyard);
    // No exile-only form: the Wave cannot stay and be safe.
    for (const duelresp::Option& o : m) { CHECK(o.label.find("(blink)") != std::string::npos); }
    GameState a = b.act, o = b.own;
    self->resolve(a);
    self->pay(o);
    REQUIRE(At(o, 2) != nullptr);
    CHECK(At(o, 2)->fade_counters == 5);
    REQUIRE(At(a, kP + 2) != nullptr);
    CHECK(At(a, kP + 2)->fade_counters == 5);
}

TEST_CASE("Duel EE defence (c): two Waves -- one defends the other from targeted removal")
{
    Board b = MakeBoard(/*grove=*/false);
    Put(b.own, "Parallax Wave", 7);
    b.own.battlefield[static_cast<std::size_t>(Idx(b.own, 2))].fade_counters = 0;   // Wave #2 cannot act
    RefreshTypeStatics(b.own);
    ProjectOwn(b);
    const StackEntry bolt = PinnedBurn("Lightning Bolt", 60, kP + 2);
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(bolt));
    INFO(Labels(m));
    const duelresp::Option* hold = Labelled(m, "Parallax Wave exiles Parallax Wave in response", false);
    const duelresp::Option* both = Labelled(m, "Parallax Wave exiles Parallax Wave then itself (blink)", true);
    REQUIRE(hold != nullptr);
    REQUIRE(both != nullptr);
    CHECK(hold->counter == duelresp::Option::Counter::Graveyard);
    {   // held by Wave #7 until it leaves, then back with five counters
        GameState o = b.own;
        hold->pay(o);
        CHECK(At(o, 2) == nullptr);
        CHECK(InExile(o, 2));
        CHECK(At(o, 7)->fade_counters == 4);
        ctrlinject::ApplyOwnerOp(o, ctrlinject::OwnerOp::Destroy, { 7 });
        REQUIRE(At(o, 2) != nullptr);
        CHECK(At(o, 2)->fade_counters == 5);
    }
    {   // the blink: both back at once, both with five
        GameState o = b.own, a = b.act;
        both->pay(o);
        both->resolve(a);
        REQUIRE(At(o, 2) != nullptr);
        REQUIRE(At(o, 7) != nullptr);
        CHECK(At(o, 2)->fade_counters == 5);
        CHECK(At(o, 7)->fade_counters == 5);
        CHECK(At(a, kP + 2) != nullptr);
        CHECK(At(a, kP + 7) != nullptr);
    }
}

TEST_CASE("Duel EE defence (b, c): a creature sweeper -- the Wave guards everything else, the other Wave included; "
          "Opalescence (no creature) is never at risk")
{
    Board b = MakeBoard(/*grove=*/false);
    Put(b.own, "Parallax Wave", 7);
    RefreshTypeStatics(b.own);
    ProjectOwn(b);
    StackEntry quake = Spell("Rolling Earthquake", 71, {});
    quake.chosen_x = 4;   // kills every creature of ours: both 4/4 Waves, Presence 3/3, Exploration 1/1
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(quake));
    INFO(Labels(m));
    const duelresp::Option* guard = nullptr;
    for (const duelresp::Option& o : m)
    {
        CHECK(o.label.find("Opalescence") == std::string::npos);
        CHECK(o.counter == duelresp::Option::Counter::None);   // a sweeper is not countered
        if (o.label.find("Parallax Wave exiles Parallax Wave") != std::string::npos
            && o.label.find("Enchantress's Presence") != std::string::npos
            && o.label.find("Exploration") != std::string::npos)
        { guard = &o; }
    }
    REQUIRE(guard != nullptr);
    // The sweeper then kills the acting Wave (a 4/4 creature): its leave trigger returns the rest, the other Wave with
    // five fresh counters. Only Opalescence stayed on the battlefield throughout.
    GameState o = b.own;
    guard->pay(o);
    int acting = At(o, 2) != nullptr ? 2 : 7;
    REQUIRE(At(o, acting) != nullptr);
    CHECK(At(o, 1) != nullptr);
    CHECK(At(o, 3) == nullptr);
    CHECK(At(o, 4) == nullptr);
    CHECK(At(o, acting == 2 ? 7 : 2) == nullptr);
    ctrlinject::ApplyOwnerOp(o, ctrlinject::OwnerOp::Destroy, { acting });
    CHECK(At(o, 3) != nullptr);
    CHECK(At(o, 4) != nullptr);
    REQUIRE(At(o, acting == 2 ? 7 : 2) != nullptr);
    CHECK(At(o, acting == 2 ? 7 : 2)->fade_counters == 5);
    CHECK(At(o, 1) != nullptr);
}

TEST_CASE("Duel EE defence: Searing Blaze -- the creature half is dodged, the player half still resolves (CR 608.2b)")
{
    Board b = MakeBoard(/*grove=*/false);
    ProjectOwn(b);
    const CardDefinition& blaze = D10("Searing Blaze");
    // At us (the active side's opponent: pin first 0) and our Presence (a creature we control: paired controller 1).
    const StackEntry e = PinnedBurn("Searing Blaze", 62, 0, kP + 3, 1);
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(e));
    INFO(Labels(m));
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Enchantress's Presence", false);
    const duelresp::Option* blink = Labelled(m, "Parallax Wave exiles Enchantress's Presence", true);
    REQUIRE(save != nullptr);
    REQUIRE(blink != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::None);   // not countered: it still has its player
    CHECK(blink->counter == duelresp::Option::Counter::None);
    REQUIRE(blink->drop_spell_targets == std::vector<int>{ kP + 3 });
    FixedBurnPin pin;
    {   // the blink: Presence is back under the same number, so the pin must drop it (a new object, CR 400.7)
        GameState a = b.act;
        blink->resolve(a);
        StackEntry s2 = e;
        duel::DropPinTargets(s2, blink->drop_spell_targets);
        REQUIRE(DecodeFixedBurnPin(s2.tutor_target, pin));
        CHECK(pin.first == 0);
        CHECK(pin.second == -2);
        const int life0 = a.players[1].life;
        CHECK(ResolveFixedBurnPin(a, 0, blaze, pin, 1));
        CHECK(a.players[1].life == life0 - 1);
        REQUIRE(At(a, kP + 3) != nullptr);
        CHECK(At(a, kP + 3)->damage == 0);
    }
    {   // without the drop the blinked Presence would still be hit: the defect the drop closes
        GameState a = b.act;
        blink->resolve(a);
        REQUIRE(DecodeFixedBurnPin(e.tutor_target, pin));
        (void)ResolveFixedBurnPin(a, 0, blaze, pin, 1);
        CHECK(At(a, kP + 3)->damage == 1);
    }
    {   // the exile alone: Presence is gone, so only the player is hit
        GameState a = b.act;
        save->resolve(a);
        REQUIRE(DecodeFixedBurnPin(e.tutor_target, pin));
        const int life0 = a.players[1].life;
        CHECK(ResolveFixedBurnPin(a, 0, blaze, pin, 1));
        CHECK(a.players[1].life == life0 - 1);
    }
}

TEST_CASE("Duel EE defence: with an opponent creature (always-sweep), every save is also offered after the loop sweep")
{
    Board b = MakeBoard(/*grove=*/false);
    Put(b.act, "Goblin Guide", 50);
    ProjectOwn(b);
    const StackEntry bolt = PinnedBurn("Lightning Bolt", 60, kP + 3);
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(bolt));
    INFO(Labels(m));
    REQUIRE(!m.empty());
    CHECK(m.front().wins_ties);   // the plain loop sweep: Bolt then resolves at Presence
    CHECK(m.front().counter == duelresp::Option::Counter::None);
    const duelresp::Option* combo = LabelledExact(m, ", then Parallax Wave exiles Enchantress's Presence then itself (blink)",
                                                  true);
    REQUIRE(combo != nullptr);
    CHECK(combo->counter == duelresp::Option::Counter::Graveyard);
    GameState a = b.act, o = b.own;
    combo->resolve(a);
    combo->pay(o);
    CHECK(At(a, 50) == nullptr);        // their creature exiled by the loop
    CHECK(At(a, kP + 3) != nullptr);    // ours back, a new object Bolt cannot reach
    CHECK(At(o, 3) != nullptr);
    CHECK(At(o, 2)->fade_counters == 5);
}

TEST_CASE("Duel EE defence: Auras are never Wave targets; an opponent's Aura falls off for good (CR 704.5m)")
{
    Board b = MakeBoard(/*grove=*/false);
    Put(b.act, "Goblin Guide", 50);
    Put(b.act, "Rancor", 51);
    b.act.battlefield[static_cast<std::size_t>(Idx(b.act, 51))].aura_attached_to = 50;
    // Our own land Aura (Utopia Sprawl on the Plains): Opalescence animates only OTHER NON-AURA enchantments.
    Put(b.own, "Utopia Sprawl", 8);
    b.own.battlefield[static_cast<std::size_t>(Idx(b.own, 8))].aura_attached_to = 6;
    RefreshTypeStatics(b.own);
    ProjectOwn(b);
    for (const int i : FadeExileLegalTargets(b.own, 0, 2, /*fold=*/false))
    { CHECK(b.own.battlefield[static_cast<std::size_t>(i)].card.m_name.str() != "Utopia Sprawl"); }
    for (const int i : FadeExileLegalTargets(b.act, 1, kP + 2, /*fold=*/false))
    { CHECK(b.act.battlefield[static_cast<std::size_t>(i)].card.m_name.str() != "Rancor"); }
    // The Wave (projection) exiles the enchanted Goblin Guide until it leaves: Rancor goes to the graveyard and stays
    // there when the Guide comes back.
    GameState a = b.act;
    REQUIRE(FadeExilePermanent(a, 1, kP + 2, "Parallax Wave", 50, /*linked=*/true));
    CHECK(At(a, 51) == nullptr);
    const auto in_gy = [&](const GameState& g)
    {
        for (const Card& c : g.players[0].graveyard) { if (c.m_number == 51) { return true; } }
        return false;
    };
    CHECK(in_gy(a));
    REQUIRE(FadeExilePermanent(a, 1, kP + 2, "Parallax Wave", kP + 2, /*linked=*/true));   // the Wave blinks
    CHECK(At(a, 50) != nullptr);
    CHECK(At(a, 51) == nullptr);
    CHECK(in_gy(a));
}

TEST_CASE("Duel EE defence (b): Reverent Silence (destroy all enchantments) -- the Wave still guards our creatures")
{
    Board b = MakeBoard(/*grove=*/false);
    ProjectOwn(b);
    const StackEntry silence = Spell("Reverent Silence", 72, {});
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(silence));
    INFO(Labels(m));
    // Opalescence is threatened too but is no creature: it is not a target, and its presence must not void the save.
    const duelresp::Option* save = Labelled(m, "Parallax Wave exiles Enchantress's Presence, Exploration", false);
    REQUIRE(save != nullptr);
    CHECK(save->counter == duelresp::Option::Counter::None);
    for (const duelresp::Option& o : m) { CHECK(o.label.find("Opalescence") == std::string::npos); }
}

TEST_CASE("Duel EE defence (b): Reverent Silence with NO Opalescence -- a threatened Grove (no creature) is still "
          "offered its sacrifice for the tutor")
{
    // The A/B regression of the creature-only threat list (EV vs BS, antilife e009_g06): with Opalescence out of play
    // nothing of ours is a creature, the Wave has nothing to save, and the Grove's own answer must survive.
    Board b = MakeBoard(/*grove=*/true);
    b.own.battlefield.erase(b.own.battlefield.begin() + Idx(b.own, 1));   // Opalescence gone
    RefreshTypeStatics(b.own);
    ProjectOwn(b);
    const StackEntry silence = Spell("Reverent Silence", 72, {});
    const std::vector<duelresp::Option> m = Menu(b, AfterCastSite(silence));
    INFO(Labels(m));
    const duelresp::Option* sac = Labelled(m, "Sterling Grove sacrificed (tutor", false);
    REQUIRE(sac != nullptr);
    CHECK(sac->counter == duelresp::Option::Counter::None);
    CHECK(Labelled(m, "Parallax Wave exiles", false) == nullptr);
}

// CY2 (docs/design/duel-threat-tiers-draft.md): the after-cast Force menu drops every set holding a target its destroy
// leaves in place (FoldSparedDestroyTargets): Heliod and an Ulamog under our Enchanted Evening are indestructible, so
// {Heliod, Remedy} is {Remedy}. A Phantasmal Image copy stays (targeting it sacrifices it). A human keeps every set.
TEST_CASE("Duel CY2: the after-cast Force menu folds indestructible targets; an Image copy stays; a human keeps them")
{
    Board b{ Fresh10(), Fresh10() };
    b.own.deck_has_type_statics = true;
    for (int n = 10; n < 14; ++n) { Put(b.own, "Forest", n); }
    Put(b.own, "Enchanted Evening", 17);
    b.own.players[0].hand.push_back(C10("Force of Vigor", 30));
    b.own.players[0].hand.push_back(C10("Wild Growth", 32));
    RefreshTypeStatics(b.own);
    Put(b.act, "Tainted Remedy", 50);
    Put(b.act, "Heliod, Sun-Crowned", 51);
    Put(b.act, "Ulamog, the Ceaseless Hunger", 52);
    Put(b.act, "Kitchen Finks", 53);
    b.act.battlefield[static_cast<std::size_t>(Idx(b.act, 53))].copy_printed_name = "Phantasmal Image";
    b.act.battlefield[static_cast<std::size_t>(Idx(b.act, 53))].card.AddKeyword(Keyword::Indestructible);
    b.act.deck_has_type_statics = true;
    duel::ArmCrossSide(b.act, { C10("Enchanted Evening", 91) });
    ProjectOwn(b);
    for (int n : { 50, 51, 53 }) { REQUIRE(DestroyUpToArtEnchTargetLegal(b.act, 1, *At(b.act, n), Card::Bit(Color::Green))); }
    const bool ulamog_legal = DestroyUpToArtEnchTargetLegal(b.act, 1, *At(b.act, 52), Card::Bit(Color::Green));   // only under EE
    CHECK(DestroyTargetSpared(b.act, *At(b.act, 51)));
    CHECK(DestroyTargetSpared(b.act, *At(b.act, 52)));
    CHECK_FALSE(DestroyTargetSpared(b.act, *At(b.act, 53)));   // the Image copy: targeting is observable
    const StackEntry cutter = Spell("Skyshroud Cutter", 60, {});
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &cutter;
    auto force_labels = [](const std::vector<duelresp::Option>& m)
    {
        std::vector<std::string> f;
        for (const duelresp::Option& o : m) { if (o.spell_number == 30) { f.push_back(o.label); } }
        return f;
    };
    auto any_has = [](const std::vector<std::string>& ls, const std::string& part)
    { return std::any_of(ls.begin(), ls.end(), [&](const std::string& l) { return l.find(part) != std::string::npos; }); };

    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    const std::vector<std::string> f = force_labels(m);
    CHECK_FALSE(any_has(f, "Heliod"));
    CHECK_FALSE(any_has(f, "Ulamog"));
    CHECK(any_has(f, "Tainted Remedy"));
    CHECK(any_has(f, "Kitchen Finks"));   // the Image copy (it keeps the copied card's name)
    // Remedy, Finks, Remedy + Finks; each by mana and by the Wild Growth pitch.
    CHECK(f.size() == 6);

    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    std::vector<duelresp::Option> hm;
    duelresp::MenuCtx mc;
    mc.window = site.window;
    mc.active = &b.act;
    mc.owner = &b.own;
    mc.site = &site;
    mc.human = true;
    prov.DuelResponseMenu(mc, hm);
    const std::vector<std::string> hf = force_labels(hm);
    CHECK(any_has(hf, "Heliod"));
    CHECK(any_has(hf, "Ulamog") == ulamog_legal);
    CHECK(hf.size() > f.size());

    // The off-turn Force windows' classes (FovTargetClasses): the same fold for the search, every target for a human.
    GameState a = b.act;
    a.active_player_index = 0;
    const auto folded = duel::FovTargetClasses(a, true, {}, /*fold_spared=*/true);
    const auto every = duel::FovTargetClasses(a, true, {}, /*fold_spared=*/false);
    auto holds = [](const std::vector<std::vector<int>>& cls, int n)
    {
        for (const auto& c : cls) { if (std::find(c.begin(), c.end(), n) != c.end()) { return true; } }
        return false;
    };
    CHECK(holds(folded, 50));
    CHECK(holds(folded, 53));
    CHECK_FALSE(holds(folded, 51));
    CHECK_FALSE(holds(folded, 52));
    CHECK(holds(every, 51));
    CHECK(holds(every, 52));
}

// WP-B item 1 (duel review set 1, cyclone-audit #2; CR 702.16b): Emrakul has protection from spells that are one or more
// colours, so a green Force of Vigor may never target it -- on the after-cast menu (the real Emrakul in the active
// state), in the owner's own-turn search (Emrakul as a PROJECTION, which has no definition: the snapshot bakes
// Keyword::ProtectionFromColoredSpells) and on the resolution re-check. Its abilities-only protection is not a thing:
// a colourless source or an ABILITY (the Wave) still may.
TEST_CASE("WP-B 1: Force of Vigor cannot target Emrakul under Enchanted Evening, real or projected")
{
    const std::uint32_t green = Card::Bit(Color::Green);
    Board b = MakeBoard(false);
    for (int n = 10; n < 14; ++n) { Put(b.own, "Forest", n); }
    Put(b.own, "Enchanted Evening", 17);
    b.own.players[0].hand.push_back(C10("Force of Vigor", 30));
    RefreshTypeStatics(b.own);
    Put(b.act, "Tainted Remedy", 50);
    Put(b.act, "Emrakul, the Aeons Torn", 52);
    b.act.deck_has_type_statics = true;
    duel::ArmCrossSide(b.act, { C10("Enchanted Evening", 91) });
    ProjectOwn(b);
    const Permanent* emr = At(b.act, 52);
    REQUIRE(emr != nullptr);
    REQUIRE(emr->card.IsEnchantment());   // under Enchanted Evening: otherwise the test proves nothing
    CHECK(DestroyUpToArtEnchTargetLegal(b.act, 1, *emr, /*colourless*/ 0));
    CHECK_FALSE(DestroyUpToArtEnchTargetLegal(b.act, 1, *emr, green));
    CHECK(DestroyUpToArtEnchTargetLegal(b.act, 1, *At(b.act, 50), green));
    for (const auto& set : DestroyUpToArtEnchOptions(b.act, 1, 2, green))
    { for (int bi : set) { CHECK(b.act.battlefield[static_cast<std::size_t>(bi)].card.m_number != 52); } }

    // The after-cast menu (EnchantedEveningDuel ForceMenuOptions) offers Remedy, never Emrakul.
    const StackEntry cutter = Spell("Skyshroud Cutter", 60, {});
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &cutter;
    const std::vector<duelresp::Option> m = Menu(b, site);
    INFO(Labels(m));
    bool remedy = false;
    for (const duelresp::Option& o : m)
    {
        if (o.spell_number != 30) { continue; }
        CHECK(o.label.find("Emrakul") == std::string::npos);
        remedy = remedy || o.label.find("Tainted Remedy") != std::string::npos;
    }
    CHECK(remedy);

    // A pinned resolution naming Emrakul anyway (CR 608.2b re-check) leaves it on the battlefield.
    GameState r = b.act;
    ResolveDestroyUpToArtEnch(r, 1, D10("Force of Vigor"), DestroyUpToArtEnchPin({ 52, 50 }));
    CHECK(At(r, 52) != nullptr);
    CHECK(At(r, 50) == nullptr);

    // The PROJECTION: Emrakul on the owner's side, seen from the other side's state.
    Board p = MakeBoard(false);
    Put(p.own, "Emrakul, the Aeons Torn", 40);
    ProjectOwn(p);
    const Permanent* proj = At(p.act, kP + 40);
    REQUIRE(proj != nullptr);
    CHECK(proj->def_absent);
    CHECK(proj->card.HasKeyword(Keyword::ProtectionFromColoredSpells));
    CHECK(ProtectedFromSource(*proj, green, /*is_spell=*/true));
    CHECK_FALSE(ProtectedFromSource(*proj, green, /*is_spell=*/false));   // an ability (the Wave) may target it
    CHECK_FALSE(ProtectedFromSource(*proj, 0, /*is_spell=*/true));        // a colourless spell may
    // A projection of an unprotected card carries no tag.
    CHECK_FALSE(At(p.act, kP + 1)->card.HasKeyword(Keyword::ProtectionFromColoredSpells));
}
