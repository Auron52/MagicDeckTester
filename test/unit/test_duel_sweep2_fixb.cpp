// Fixes from the duel Claude-play sweep 2, second batch (logs/duel/claude-play-sweep-2/*.md).
//   EE N1: a Force of Vigor plan never targets a permanent that enters earlier in the same plan (a fetched land) unless
//          it would be a legal target there.
//   Merfolk G1-F3: a Return message names the exiler's source that left (and whether it came back: the Wave's blink),
//          so the owner's side shows the step its own state never sees (display only; both routes, via the wire).
//   Hexcatcher 4e: the search's Hexcatcher counter prediction (GameState::duel_hex_search) is never applied to the active
//          side's REAL state (duelhook::t_real); a plan applied there opens the real after-cast window instead.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "core/ControlInject.h"
#include "core/DuelResponseHooks.h"

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"
#include "core/GameLogger.h"
#include "duel/DuelChannel.h"
#include "duel/DuelWire.h"

#include <algorithm>
#include <string>

namespace
{
void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

void Put(GameState& s, const std::string& name, int number, int controller)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
}

GameState Board()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.active_player_index = 0;
    s.turn_number = 3;
    return s;
}
// The Hexcatcher board: we (player 0) hold Lava Spike with exactly one Mountain, so after paying {R} we cannot pay {1};
// the other side's projections show Vodalian Hexcatcher and a tapped Silvergill Adept (the prediction's fodder).
GameState HexBoard()
{
    GameState s = Board();
    s.players[0].lands_played_this_turn = 1;
    Put(s, "Mountain", 1, 0);
    Put(s, "Vodalian Hexcatcher", 50, 1);
    Put(s, "Silvergill Adept", 51, 1);
    s.battlefield.back().tapped = true;
    s.players[0].hand.push_back(Real("Lava Spike", 20));
    for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(Real("Mountain", 100 + k)); }
    s.duel_hex_search = true;   // duel::PrepareDuelState's stamp
    return s;
}

TurnSolver::Plan SpikePlan(const GameState& s)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup("Lava Spike");
    REQUIRE(d != nullptr);
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.card_name = d->card.m_name;
    a.def = d;
    a.cost = EffectiveSpellCost(*d, s, 1);
    a.hand_index = 0;
    TurnSolver::Plan p;
    p.actions.push_back(a);
    return p;
}

bool OnBattlefield(const GameState& s, int number)
{
    return std::any_of(s.battlefield.begin(), s.battlefield.end(),
                       [number](const Permanent& p) { return p.card.m_number == number; });
}

bool InGraveyard(const GameState& s, const std::string& name)
{
    return std::any_of(s.players[0].graveyard.begin(), s.players[0].graveyard.end(),
                       [&name](const Card& c) { return c.m_name.str() == name; });
}

int g_windows = 0;
bool g_counter = false;
std::string g_spell;
bool StubWindow(GameState& s, duelhook::PrioritySite& site)
{
    if (site.window != duelhook::Window::AfterCast || site.spell == nullptr) { return false; }
    ++g_windows;
    g_spell = site.spell->source.m_name.str();
    if (!g_counter) { return false; }
    (void)ctrlinject::MoveCounteredSpell(s, *site.spell, 0);
    site.countered = true;
    return true;
}

struct HookScope
{
    HookScope(const GameState* real, duelhook::PriorityFn fn)
    {
        duelhook::t_real = real; duelhook::t_priority = fn;
        g_windows = 0; g_counter = false; g_spell.clear();
    }
    ~HookScope() { duelhook::t_real = nullptr; duelhook::t_priority = nullptr; }
};
}  // namespace

TEST_CASE("Duel sweep 2 fixb EE N1: a Force of Vigor pin naming a land still in the library is illegal")
{
    Load();
    GameState s = Board();
    Put(s, "Aether Vial", 1, 1);
    Put(s, "Wooded Foothills", 2, 0);
    s.players[0].library.push_back(Real("Forest", 19));
    s.players[0].library.push_back(Real("Temple Garden", 44));
    s.players[0].hand.push_back(Real("Enchanted Evening", 30));
    s.players[0].hand.push_back(Real("Wild Growth", 31));
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    // The plan's Wooded Foothills fetches Forest #19 / Temple Garden #44: neither is an artifact or an enchantment.
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV19"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV44"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1,19"));
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1"));
    // An enchantment the plan casts first is a legal target (Wild Growth from the hand).
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV31"));
    // A number found in no zone is still ignored.
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV99"));
    // With Enchanted Evening already out, the fetched land enters as an enchantment: legal.
    s.deck_has_type_statics = true;
    Put(s, "Enchanted Evening", 5, 0);
    RefreshTypeStatics(s);
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV19"));
}

// s9fix-rules item 4 (S9__Stompy__EE__01 seq 89-97): "Oblivion Ring + Force of Vigor>FV<Sol Ring>" -- O-Ring's
// mandatory enters trigger exiled the Sol Ring first and the Force was cast for {2}{G}{G} on nothing. A pinned target
// that is no longer on the battlefield cannot be chosen (CR 601.2c): the pinned cast is not made, nothing is paid and
// the card stays in hand (the empty set "FV" is its own variant). Both apply worlds read DestroyUpToArtEnchCastLegal.
TEST_CASE("s9fix-rules item 4: a Force of Vigor pinned to a permanent that left is not cast")
{
    Load();
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    auto board = []
    {
        GameState s = Board();
        s.players[0].lands_played_this_turn = 1;
        for (int k = 0; k < 4; ++k) { Put(s, "Forest", 1 + k, 0); }
        Put(s, "Sol Ring", 46, 1);
        s.players[0].hand.push_back(Real("Force of Vigor", 20));
        for (int k = 0; k < 10; ++k) { s.players[0].library.push_back(Real("Forest", 100 + k)); }
        return s;
    };
    auto plan = [&](const GameState& s, const std::string& pin)
    {
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = fov->card.m_name;
        a.def = fov;
        a.cost = EffectiveSpellCost(*fov, s, 1);
        a.hand_index = 0;
        a.tutor_target = pin;
        TurnSolver::Plan p;
        p.actions.push_back(a);
        return p;
    };
    GameState s = board();
    CHECK(DestroyUpToArtEnchCastLegal(s, *fov, "FV46"));
    CHECK(DestroyUpToArtEnchCastLegal(s, *fov, "FV"));
    CHECK_FALSE(DestroyUpToArtEnchCastLegal(s, *fov, "FV46,99"));
    CHECK(DestroyUpToArtEnchCastLegal(s, *CardDatabase::Instance().Lookup("Lava Spike"), "FV99"));   // not a Force
    // Control: the Sol Ring is there -- the Force is cast and destroys it.
    {
        GameState g = board();
        TurnSolver::ApplyPlan(g, plan(g, "FV46"), /*is_pre_combat=*/true);
        CHECK_FALSE(OnBattlefield(g, 46));
        CHECK(InGraveyard(g, "Force of Vigor"));
    }
    // The Sol Ring left first (exiled, as O-Ring's trigger did): the pinned Force stays in hand, its mana unspent.
    {
        GameState g = board();
        Permanent ring = g.battlefield.back();
        g.battlefield.pop_back();
        g.exile.push_back(ring.card);
        CHECK_FALSE(DestroyUpToArtEnchCastLegal(g, *fov, "FV46"));
        TurnSolver::ApplyPlan(g, plan(g, "FV46"), /*is_pre_combat=*/true);
        CHECK_FALSE(InGraveyard(g, "Force of Vigor"));
        REQUIRE(g.players[0].hand.size() == 1);
        CHECK(g.players[0].hand[0].m_name.str() == "Force of Vigor");
        CHECK(std::none_of(g.battlefield.begin(), g.battlefield.end(), [](const Permanent& p) { return p.tapped; }));
    }
}

TEST_CASE("Duel sweep 2 fixb Hexcatcher 4e: the counter prediction runs on a search copy, never on the real state")
{
    Load();
    // A copy (no real state named): the prediction counters the spell and the other side sacrifices a Merfolk.
    {
        GameState s = HexBoard();
        HookScope h(nullptr, &StubWindow);
        TurnSolver::ApplyPlan(s, SpikePlan(s), /*is_pre_combat=*/true);
        CHECK(InGraveyard(s, "Lava Spike"));
        CHECK(s.players[1].life == 20);
        CHECK_FALSE(OnBattlefield(s, 51));   // the tapped Adept is the fodder
        CHECK(OnBattlefield(s, 50));
        CHECK(g_windows == 0);               // no real window on a copy
    }
    // The real state with the window hook unset: no prediction; the spell resolves.
    {
        GameState s = HexBoard();
        HookScope h(&s, nullptr);
        TurnSolver::ApplyPlan(s, SpikePlan(s), /*is_pre_combat=*/true);
        CHECK(s.players[1].life == 17);
        CHECK(OnBattlefield(s, 50));
        CHECK(OnBattlefield(s, 51));
    }
    // The real state: the real after-cast window opens once; the other side passes, so the spell resolves.
    {
        GameState s = HexBoard();
        HookScope h(&s, &StubWindow);
        TurnSolver::ApplyPlan(s, SpikePlan(s), /*is_pre_combat=*/true);
        CHECK(g_windows == 1);
        CHECK(g_spell == "Lava Spike");
        CHECK(s.players[1].life == 17);
        CHECK(OnBattlefield(s, 51));
    }
    // The real state: the window counters it -- the card is moved by the window, once, and nothing resolves. No Merfolk
    // is sacrificed here (the real responder pays its cost in its own state).
    {
        GameState s = HexBoard();
        HookScope h(&s, &StubWindow);
        g_counter = true;
        TurnSolver::ApplyPlan(s, SpikePlan(s), /*is_pre_combat=*/true);
        CHECK(g_windows == 1);
        CHECK(s.players[1].life == 20);
        CHECK(std::count_if(s.players[0].graveyard.begin(), s.players[0].graveyard.end(),
                            [](const Card& c) { return c.m_name.str() == "Lava Spike"; }) == 1);
        CHECK(OnBattlefield(s, 50));
        CHECK(OnBattlefield(s, 51));
    }
}

namespace
{
// The E10 pair (test_duel.cpp WaveSetup): a's Parallax Wave #30 exiled b's Bear #1 until it leaves; b holds the link.
struct G1F3Pair { GameState a, b; duel::Given ga; };
G1F3Pair G1F3Setup()
{
    Load();
    G1F3Pair w;
    for (GameState* s : { &w.a, &w.b })
    {
        *s = Board();
        duel::PrepareDuelState(*s);
    }
    Permanent q;
    q.card = Real("Parallax Wave", 30);
    q.controller_index = 0;
    q.owner_index = 0;
    q.fade_counters = 5;
    w.a.battlefield.push_back(q);
    Permanent bear;
    bear.card.m_name = "Bear";
    bear.card.RehashName();
    bear.card.AddType(CardType::Creature);
    bear.card.m_power = 2;
    bear.card.m_toughness = 2;
    bear.card.m_number = 1;
    bear.def_absent = true;
    bear.controller_index = 0;
    bear.owner_index = 0;
    w.b.battlefield.push_back(bear);
    duel::Project(w.b, duel::Snapshot(w.a));
    w.ga = duel::Project(w.a, duel::Snapshot(w.b));
    REQUIRE(FadeExilePermanent(w.a, 0, 30, "Parallax Wave", duel::kProjBase + 1, /*linked=*/true));
    REQUIRE(duel::Apply(w.b, duel::Diff(w.a, w.ga, duel::Channel::Full)));
    // b's turn passes; a's next projection keeps its linked copy of the Bear.
    w.ga = duel::Project(w.a, duel::Snapshot(w.b));
    REQUIRE(w.ga.linked.size() == 1);
    return w;
}
const duel::Msg* FindReturn(const std::vector<duel::Msg>& m)
{
    for (const duel::Msg& x : m) { if (x.kind == duel::MsgKind::Return) { return &x; } }
    return nullptr;
}
}  // namespace

TEST_CASE("Duel sweep 2 fixb Merfolk G1-F3: the Wave's own blink on the exiler's turn is shown to the owner")
{
    G1F3Pair w = G1F3Setup();
    // a's own turn: the Wave exiles itself (Opalescence loop); its leave returns the Bear and the Wave itself.
    REQUIRE(FadeExilePermanent(w.a, 0, 30, "Parallax Wave", 30, /*linked=*/true));
    bool wave_back = false;
    for (const Permanent& p : w.a.battlefield) { if (p.card.m_number == 30 && p.controller_index == 0) { wave_back = true; } }
    REQUIRE(wave_back);
    const std::vector<duel::Msg> m = duel::Diff(w.a, w.ga, duel::Channel::Full);
    const duel::Msg* r = FindReturn(m);
    REQUIRE(r != nullptr);
    CHECK(r->left_src == 30);
    CHECK(r->left_name == "Parallax Wave");
    CHECK(r->left_back);
    CHECK(r->link == 0);   // the Exile link field is untouched (Apply's per-side log stays as it was)
    CHECK(r->name.empty());

    // The split route: the fields cross the wire.
    const duel::Msg rr = duel::wire::MsgFromJson(nlohmann::json::parse(duel::wire::MsgToJson(*r).dump()));
    CHECK(rr.left_src == 30);
    CHECK(rr.left_name == "Parallax Wave");
    CHECK(rr.left_back);

    // The owner's Apply: one line for the source, BEFORE the Bear's return line; the per-side log is unchanged.
    std::vector<PlayEvent> ev;
    std::vector<std::string> log;
    g_play_event_sink = &ev;
    CHECK(duel::Apply(w.b, duel::wire::MsgsFromJson(duel::wire::MsgsToJson(m)), &log));
    g_play_event_sink = nullptr;
    std::size_t line = ev.size(), ret = ev.size();
    for (std::size_t i = 0; i < ev.size(); ++i)
    {
        if (ev[i].text.find("Parallax Wave (opp) left the battlefield and came back (blinked)") != std::string::npos
            && line == ev.size()) { line = i; }
        if (ev[i].text.find("Bear") != std::string::npos && ev[i].text.find("returned") != std::string::npos) { ret = i; }
    }
    CHECK(line < ev.size());
    CHECK(ret < ev.size());
    CHECK(line < ret);
    CHECK(ev[line].text == duel::LeftSourceLine(*r));
    REQUIRE(!log.empty());
    CHECK(log.front() == "return #1 Bear");
    bool bear_back = false;
    for (const Permanent& p : w.b.battlefield) { if (p.card.m_number == 1) { bear_back = true; } }
    CHECK(bear_back);
}

TEST_CASE("Duel sweep 2 fixb Merfolk G1-F3: a Wave that died names itself as gone, not back; no sink, no line")
{
    G1F3Pair w = G1F3Setup();
    REQUIRE(ctrlinject::ApplyOwnerOp(w.a, ctrlinject::OwnerOp::Destroy, { 30 }) == 1);
    const std::vector<duel::Msg> m = duel::Diff(w.a, w.ga, duel::Channel::Full);
    const duel::Msg* r = FindReturn(m);
    REQUIRE(r != nullptr);
    CHECK(r->left_src == 30);
    CHECK(r->left_name == "Parallax Wave");
    CHECK_FALSE(r->left_back);
    CHECK(duel::LeftSourceLine(*r).find("left the battlefield: the cards it exiled return") != std::string::npos);
    // No sink (engine-vs-engine, search): Apply behaves exactly as before.
    REQUIRE(g_play_event_sink == nullptr);
    CHECK(duel::Apply(w.b, m));
    bool bear_back = false;
    for (const Permanent& p : w.b.battlefield) { if (p.card.m_number == 1) { bear_back = true; } }
    CHECK(bear_back);
}
