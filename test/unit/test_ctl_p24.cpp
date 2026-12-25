// P24 (control decks batch 5, docs/design/control-decks-integration-plan-batch5.md section 2b): THE ONE "can't be
// countered" PREDICATE (E42) + Veil of Summer + the counter-with-extras rule (C3).
//   * E42: every counter-legality read goes through SpellUncounterableNow (core/Uncounterable.h) or its Action form
//     RemandXResolves (ai/TurnSolver.h); no raw `cant_be_countered` member read is left anywhere else in src/;
//   * byte-identity guard: with no turn lock the predicate is exactly the printed param, for every card in cards.json;
//   * C3: a counter with extras (Dismiss's draw) is offered against an uncounterable spell as a NON-counter (the spell
//     resolves, the draw happens); a counter with no extras is not (dominated by passing).
// P25 (same file, batch-5 plan section 2b): Arcane Denial's PENDING NEXT-UPKEEP DRAWS -- the accumulating Player fields,
// one resolver at the next upkeep in both worlds (lockstep), the searched "may draw up to N" digit (ranks M..0), the
// keys, the C3 extras, the duel menus' resolution closures. Tests prefixed "P25 ".
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProviders.h"
#include "ai/Dominance.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameEngine.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/Uncounterable.h"
#include "duel/DuelChannel.h"
#include "mtg_test_seam.h"

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <vector>

namespace
{
const CardDefinition& P24Def(const std::string& name)
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

GameState DuelFresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card P24Card(const std::string& name, int number)
{
    Card c = P24Def(name).card;
    c.m_number = number;
    return c;
}

// A permanent of ours in our own state and its public projection in the active side's state (the Counterspells test
// file's helper).
void Ours(GameState& own, GameState& X, const std::string& name, int number)
{
    Permanent p;
    p.card = P24Card(name, number);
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

void PutOwn(GameState& s, const std::string& name, int number)
{
    Permanent p;
    p.card = P24Card(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    s.battlefield.push_back(p);
}

StackEntry SpellOf(const std::string& name, int number)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = P24Card(name, number);
    e.controller_index = 0;
    return e;
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, const StackEntry* spell)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    site.spell = spell;
    c.site = &site;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

std::vector<Option> AnswersTo(const GameState& X, const std::string& name, int number)
{
    static Option f;   // CounterCtx keeps a pointer
    f = Option{};
    f.label = name;
    f.spell_def = &P24Def(name);
    f.spell_number = number;
    duelresp::CounterCtx cc;
    cc.window = Window::EndStep;
    cc.active = &X;
    cc.answering = &f;
    cc.payer_can_pay = [](int) { return false; };
    std::vector<Option> a;
    opresp::Answers(cc, a);
    return a;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& prefix)
{
    for (const Option& o : m) { if (o.label.rfind(prefix, 0) == 0) { return &o; } }
    return nullptr;
}
}  // namespace

// E42 FAIL-WITHOUT: before the refactor ~30 raw reads sat in OpponentResponses / AIEngine / TurnSolver /
// DuelDefenderModel / DecisionProviders / ControlInject / main.cpp. A raw read added later is a counter that ignores
// Veil's lock (a silent duel mis-model), so this guard keeps the set closed: the only member reads allowed are the
// param's declaration and parse (CardDatabase), the predicate itself (Uncounterable.h) and its Action form
// (TurnSolver.h RemandXResolves).
TEST_CASE("P24 E42: no raw cant_be_countered read outside the one predicate")
{
    const std::filesystem::path src = ResolveHeuristicDefaultsPath("src");
    REQUIRE(std::filesystem::is_directory(src));
    const std::set<std::string> allowed = {
        "cards/CardDatabase.h", "cards/CardDatabase.cpp", "core/Uncounterable.h", "ai/TurnSolver.h",
    };
    const std::regex member_read(R"([.>]\s*cant_be_countered\b)");
    std::vector<std::string> hits;
    for (const auto& ent : std::filesystem::recursive_directory_iterator(src))
    {
        if (!ent.is_regular_file()) { continue; }
        const std::string ext = ent.path().extension().string();
        if (ext != ".h" && ext != ".cpp") { continue; }
        const std::string rel = std::filesystem::relative(ent.path(), src).generic_string();
        if (allowed.count(rel) != 0) { continue; }
        std::ifstream f(ent.path());
        std::string line;
        int ln = 0;
        while (std::getline(f, line))
        {
            ++ln;
            const std::size_t c = line.find("//");
            const std::string code = c == std::string::npos ? line : line.substr(0, c);
            if (std::regex_search(code, member_read)) { hits.push_back(rel + ":" + std::to_string(ln)); }
        }
    }
    std::string all;
    for (const std::string& h : hits) { all += h + " "; }
    CHECK_MESSAGE(hits.empty(), "raw cant_be_countered reads: ", all);
}

// BYTE-IDENTITY GUARD for every existing deck: with no turn lock (every state of every deck without a Veil-shaped
// card), the predicate is the printed param, for both players, for every card in the database.
TEST_CASE("P24 E42: with no lock the predicate is the printed param for every card")
{
    (void)P24Def("Niv-Mizzet, Parun");   // loads the DB
    GameState s;
    int uncounterable = 0;
    for (const std::string& n : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        if (d == nullptr) { continue; }
        CHECK(SpellUncounterableNow(s, *d, 0) == d->params.cant_be_countered);
        CHECK(SpellUncounterableNow(s, *d, 1) == d->params.cant_be_countered);
        if (d->params.cant_be_countered) { ++uncounterable; }
    }
    CHECK(uncounterable >= 6);   // Niv-Mizzet, Emrakul, Koma, Hullbreaker Horror, Cragplate Baloth, Abrupt Decay
}

// The Action form agrees with the state form at emission for a printed-uncounterable X, and its by-name fallback
// (an Action whose def pointer was not carried) gives the same answer as the raw read it replaced.
TEST_CASE("P24 E42: RemandXResolves is the printed param, with the by-name fallback")
{
    const CardDefinition& niv = P24Def("Niv-Mizzet, Parun");
    const CardDefinition& bolt = P24Def("Lightning Bolt");
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.remand_by = InternedName("Remand");
    a.def = &niv;
    a.card_name = niv.card.m_name;
    CHECK(RemandXResolves(a));
    a.def = nullptr;   // the fallback
    CHECK(RemandXResolves(a));
    a.def = &bolt;
    a.card_name = bolt.card.m_name;
    CHECK_FALSE(RemandXResolves(a));
}

// C3 FAIL-WITHOUT (the responder's side): before C3 the menu skipped every counter against a can't-be-countered spell,
// so Dismiss's draw was unreachable there. Now Dismiss is offered as a NON-counter (Counter::None: Abrupt Decay
// resolves) that draws on resolution; Counterspell (no extras) stays unoffered.
TEST_CASE("P24 C3: the responder offers a counter with a draw against an uncounterable spell, as a non-counter")
{
    GameState own = DuelFresh(), X = DuelFresh();
    for (int i = 0; i < 4; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(P24Card("Dismiss", 12));       // {2}{U}{U}: counter target spell, draw a card
    own.players[0].hand.push_back(P24Card("Counterspell", 13));  // {U}{U}: counter only
    own.players[0].library.push_back(P24Card("Island", 40));
    const StackEntry decay = SpellOf("Abrupt Decay", 50);        // "This spell can't be countered."
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &decay);
    const Option* d = Labelled(m, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK(d->counter == Option::Counter::None);                   // the spell is not countered
    CHECK(d->label.find("can't be countered") != std::string::npos);
    REQUIRE(static_cast<bool>(d->resolve_own));
    GameState after = own;
    const std::size_t hand_before = after.players[0].hand.size();
    d->resolve_own(after);
    CHECK(after.players[0].hand.size() == hand_before + 1);      // the draw happened
    CHECK(Labelled(m, "Counterspell") == nullptr);                // nothing to do: dominated by passing
    // Against a counterable spell the same Dismiss is a real counter (unchanged).
    const StackEntry bolt = SpellOf("Lightning Bolt", 51);
    const std::vector<Option> mb = MenuAt(X, own, Window::AfterCast, &bolt);   // named: d2 points into it
    const Option* d2 = Labelled(mb, "Dismiss");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counter == Option::Counter::Graveyard);
}

// C3 (the active side's answer): our Dismiss answering the responder's uncounterable spell does not counter it (its
// resolve still runs: counters_answered false) and draws for us.
TEST_CASE("P24 C3: the active side's counter with a draw answers an uncounterable spell without countering it")
{
    GameState X = DuelFresh();
    for (int i = 0; i < 4; ++i) { PutOwn(X, "Island", 20 + i); }
    X.players[0].hand.push_back(P24Card("Dismiss", 12));
    X.players[0].hand.push_back(P24Card("Counterspell", 13));
    X.players[0].library.push_back(P24Card("Island", 40));
    const std::vector<Option> a = AnswersTo(X, "Abrupt Decay", 77);
    const Option* d = Labelled(a, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK_FALSE(d->counters_answered);
    CHECK(Labelled(a, "Counterspell") == nullptr);
    const std::vector<Option> ab = AnswersTo(X, "Lightning Bolt", 78);   // named: d2 points into it
    const Option* d2 = Labelled(ab, "Dismiss");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counters_answered);
}

// ---------------------------------------------------------------------------------------------------------------------
// Veil of Summer.
// ---------------------------------------------------------------------------------------------------------------------

// The lock half: "Spells you control can't be countered this turn" -- for the CASTER only, read through the one
// predicate. FAIL-WITHOUT: SpellUncounterableNow ignoring turn_player_locks2.
TEST_CASE("P24 Veil: the resolved lock makes the caster's spells uncounterable, and only the caster's")
{
    const CardDefinition& veil = P24Def("Veil of Summer");
    const CardDefinition& bolt = P24Def("Lightning Bolt");
    CHECK(VeilShaped(veil.params));
    CHECK(veil.params.spells_cant_be_countered_this_turn);
    CHECK(veil.params.temp_hexproof_from_colors_mask == (Card::Bit(Color::Blue) | Card::Bit(Color::Black)));
    CHECK(veil.params.draw_if_opponent_cast_colors_mask == (Card::Bit(Color::Blue) | Card::Bit(Color::Black)));
    CHECK(veil.params.draw_if_opponent_cast_colors_count == 1);
    GameState s;
    CHECK_FALSE(SpellUncounterableNow(s, bolt, 0));
    ApplyVeilOfSummer(s, 0, veil.params, "Veil of Summer");
    CHECK(SpellUncounterableNow(s, bolt, 0));
    CHECK_FALSE(SpellUncounterableNow(s, bolt, 1));
    CHECK(SpellsUncounterableLockNow(s, 0));
}

// The lock as the duel responder sees it: X resolved Veil this turn, so X's later Lightning Bolt can't be countered --
// Counterspell is not offered, Dismiss is offered only as the C3 non-counter (its draw).
TEST_CASE("P24 Veil: the responder's counter menu reads the active side's lock")
{
    GameState own = DuelFresh(), X = DuelFresh();
    for (int i = 0; i < 4; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(P24Card("Dismiss", 12));
    own.players[0].hand.push_back(P24Card("Counterspell", 13));
    own.players[0].library.push_back(P24Card("Island", 40));
    const StackEntry bolt = SpellOf("Lightning Bolt", 51);
    REQUIRE(Labelled(MenuAt(X, own, Window::AfterCast, &bolt), "Counterspell") != nullptr);   // no lock: a counter
    ApplyVeilOfSummer(X, 0, P24Def("Veil of Summer").params, "Veil of Summer");
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &bolt);
    CHECK(Labelled(m, "Counterspell") == nullptr);
    const Option* d = Labelled(m, "Dismiss");
    REQUIRE(d != nullptr);
    CHECK(d->counter == Option::Counter::None);
}

// Hexproof from blue and black: the permanents the caster controls AT RESOLUTION gain it (CR 611.2c -- a later entrant
// does not), it stops only an OPPONENT's source of those colours, and the typed destroy route reads it.
TEST_CASE("P24 Veil: hexproof from blue and black on the caster's permanents at resolution")
{
    const CardDefinition& veil = P24Def("Veil of Summer");
    GameState s;
    PutOwn(s, "Island", 30);                 // ours, there at resolution
    Permanent theirs;
    theirs.card = P24Card("Island", 31);
    theirs.controller_index = theirs.owner_index = 1;
    s.battlefield.push_back(theirs);
    ApplyVeilOfSummer(s, 0, veil.params, "Veil of Summer");
    PutOwn(s, "Island", 32);                 // enters after resolution
    const Permanent& q0 = s.battlefield[0];
    const Permanent& q1 = s.battlefield[1];
    const Permanent& q2 = s.battlefield[2];
    CHECK(q0.TempHexproofFromMask() == (Card::Bit(Color::Blue) | Card::Bit(Color::Black)));
    CHECK(q1.TempHexproofFromMask() == 0u);  // the opponent's permanent: untouched
    CHECK(q2.TempHexproofFromMask() == 0u);  // CR 611.2c
    CHECK(HexproofFromColorsBlocks(q0, 1, Card::Bit(Color::Blue)));
    CHECK(HexproofFromColorsBlocks(q0, 1, Card::Bit(Color::Black) | Card::Bit(Color::Red)));
    CHECK_FALSE(HexproofFromColorsBlocks(q0, 1, Card::Bit(Color::Red)));   // not from red
    CHECK_FALSE(HexproofFromColorsBlocks(q0, 0, Card::Bit(Color::Blue)));  // our own source still targets it
    CHECK(s.players[0].hexproof_from_colors_this_turn == (Card::Bit(Color::Blue) | Card::Bit(Color::Black)));
    CHECK(PlayerHexproofFromBlocks(s, 0, 1, Card::Bit(Color::Black)));
    CHECK_FALSE(PlayerHexproofFromBlocks(s, 0, 0, Card::Bit(Color::Black)));
    CHECK_FALSE(PlayerHexproofFromBlocks(s, 1, 0, Card::Bit(Color::Blue)));
    // The typed destroy route: an opponent's black "destroy target nonland permanent" can't target our Island... (an
    // Island is a land, so use the spec's land type) -- a land-destroy spec from player 1, black source.
    DestroyTargetSpec spec;
    spec.type_mask = kDestroyTypeLand;
    CHECK_FALSE(DestroyTargetLegal(s, 1, q0, spec, Card::Bit(Color::Black)));
    CHECK(DestroyTargetLegal(s, 1, q0, spec, Card::Bit(Color::Red)));
    CHECK(DestroyTargetLegal(s, 1, q2, spec, Card::Bit(Color::Black)));
}

// The draw: only if an OPPONENT cast a blue or black spell this turn (goldfish: never -- the passive opponent casts
// nothing). FAIL-WITHOUT: an unconditional draw.
TEST_CASE("P24 Veil: draws only when an opponent cast a blue or black spell this turn")
{
    const CardDefinition& veil = P24Def("Veil of Summer");
    GameState s;
    s.players[0].library.push_back(P24Card("Island", 40));
    s.players[0].library.push_back(P24Card("Island", 41));
    ApplyVeilOfSummer(s, 0, veil.params, "Veil of Summer");
    CHECK(s.players[0].hand.empty());                                      // goldfish: no draw
    GameState t;
    t.players[0].library.push_back(P24Card("Island", 40));
    t.players[1].colors_cast_this_turn = static_cast<std::uint8_t>(Card::Bit(Color::Red));
    ApplyVeilOfSummer(t, 0, veil.params, "Veil of Summer");
    CHECK(t.players[0].hand.empty());                                      // red: no
    t.players[1].colors_cast_this_turn = static_cast<std::uint8_t>(Card::Bit(Color::Black));
    ApplyVeilOfSummer(t, 0, veil.params, "Veil of Summer");
    CHECK(t.players[0].hand.size() == 1);                                  // black: one card
    // Our own blue spell does not count (an OPPONENT's cast).
    GameState u;
    u.players[0].library.push_back(P24Card("Island", 40));
    u.players[0].colors_cast_this_turn = static_cast<std::uint8_t>(Card::Bit(Color::Blue));
    ApplyVeilOfSummer(u, 0, veil.params, "Veil of Summer");
    CHECK(u.players[0].hand.empty());
}

// The Action form follows the variant's stamped SHAPE (Action::remand_lock_resolves), and CastRiders carries it to
// apply_one.
TEST_CASE("P24 Veil: a rider variant stamped with the lock's resolving shape resolves X")
{
    const CardDefinition& bolt = P24Def("Lightning Bolt");
    Action a;
    a.kind = Action::Kind::CastFromHand;
    a.remand_by = InternedName("Remand");
    a.def = &bolt;
    a.card_name = bolt.card.m_name;
    CHECK_FALSE(RemandXResolves(a));
    a.remand_lock_resolves = true;
    CHECK(RemandXResolves(a));
    CHECK(CastRiders::Of(a).remand_lock_resolves);
}

// ---------------------------------------------------------------------------------------------------------------------
// P25: Arcane Denial -- pending next-upkeep draws.
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
// A goldfish board at our post-combat main: one Island, `library` Islands numbered 200.. (front = top).
GameState P25Goldfish(int library)
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PostCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    PutOwn(s, "Island", 10);
    for (int i = 0; i < library; ++i) { s.players[0].library.push_back(P24Card("Island", 200 + i)); }
    return s;
}

// The executor's upkeep alone (GameEngine::UpkeepStep through the seam).
void P25ExecUpkeep(GameState& s)
{
    s.phase = Phase::Beginning;
    AIEngine eng(MulliganProfile::DefaultProfile(), 0, 0);
    GameEngine ge(eng);
    MtgTestSeam::GeUpkeepStep(ge, s);
}
}  // namespace

// The card: a hard counter (to the graveyard) with no immediate draw, and the two delayed triggers' params. No other
// card carries either param, so every existing deck's states keep both Player fields at 0 (byte-identity by gating).
TEST_CASE("P25 Arcane Denial: card data, and no other card carries the delayed-draw params")
{
    const CardDefinition& d = P24Def("Arcane Denial");
    CHECK(d.params.counters_target_spell_to_graveyard);
    CHECK(d.params.draw == 0);
    CHECK(d.params.delayed_draw_next_upkeep == 1);
    CHECK(d.params.delayed_target_controller_may_draw_next_upkeep == 2);
    CHECK(d.card.m_mana_cost.ManaValue() == 2);
    int carriers = 0;
    for (const std::string& n : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* c = CardDatabase::Instance().Lookup(n);
        if (c == nullptr) { continue; }
        if (c->params.delayed_draw_next_upkeep > 0 || c->params.delayed_target_controller_may_draw_next_upkeep > 0)
        { ++carriers; }
    }
    CHECK(carriers == 1);
}

// Scheduling on RESOLUTION, through the goldfish self-target rider's one body (CastAndResolveRemand): nothing is drawn
// now, the fields ACCUMULATE across two resolutions, and a non-countering resolution (a can't-be-countered X, C3)
// schedules too. FAIL-WITHOUT: the ScheduleSelfTargetUpkeepDraws call in CastAndResolveRemand.
TEST_CASE("P25 Arcane Denial: each resolution owes the next upkeep's draws, and two resolutions accumulate")
{
    const CardDefinition& ad = P24Def("Arcane Denial");
    GameState s = P25Goldfish(6);
    s.phase = Phase::PreCombatMain;
    s.players[0].hand.push_back(P24Card("Arcane Denial", 30));
    s.players[0].hand.push_back(P24Card("Arcane Denial", 31));
    const Card x = P24Card("Lightning Bolt", 40);
    CastAndResolveRemand(s, 0, ad, /*post_combat=*/false, /*countered=*/true, x, nullptr);
    CHECK(s.players[0].pending_upkeep_draws == 1);
    CHECK(s.players[0].pending_upkeep_may_draw == 2);
    CHECK(s.players[0].hand.size() == 1u);           // nothing drawn now
    CHECK(s.players[0].library.size() == 6u);
    bool x_in_gy = false;
    for (const Card& c : s.players[0].graveyard) { if (c.m_number == 40) { x_in_gy = true; } }
    CHECK(x_in_gy);                                    // a hard counter: X to the graveyard
    CastAndResolveRemand(s, 0, ad, false, /*countered=*/false, x, nullptr);
    CHECK(s.players[0].pending_upkeep_draws == 2);
    CHECK(s.players[0].pending_upkeep_may_draw == 4);
    CHECK(s.players[0].hand.empty());
    CHECK(s.players[0].library.size() == 6u);
    // Saturating, never wrapping.
    Player p;
    AddPendingUpkeepDraws(p, 250, 250);
    AddPendingUpkeepDraws(p, 10, 10);
    CHECK(p.pending_upkeep_draws == 255);
    CHECK(p.pending_upkeep_may_draw == 255);
}

// LOCKSTEP: the executor's UpkeepStep and the rollout's SimulateEndAndStartNextTurn draw the same cards in the same
// order for each searched rank (rank r -> draw M - r of the "may"), consume the pin and clear the fields. The cards
// are NOT counted as drawn this turn (they belong to the opponent's turn between): the rollout's count equals a board
// that owed nothing. FAIL-WITHOUT: either call site, or the rank mapping.
TEST_CASE("P25 lockstep: executor and rollout resolve the delayed draws identically for every rank")
{
    GameState control = P25Goldfish(8);
    REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(control));
    for (int pin : { 0, 1, 2 })
    {
        CAPTURE(pin);
        GameState base = P25Goldfish(8);
        AddPendingUpkeepDraws(base.players[0], 1, 2);
        TurnSolver::Plan plan;
        plan.upkeep_may_draw_choice = static_cast<std::int8_t>(pin);
        TurnSolver::WritePostApplyStatePins(base, plan);
        CHECK(base.scripted_upkeep_may_draw == pin);
        GameState roll = base;
        REQUIRE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
        GameState exec = base;
        exec.players[0].cards_drawn_this_turn = 0;
        P25ExecUpkeep(exec);
        CHECK_FALSE(exec.player_lost_on_draw);
        const std::size_t drew = static_cast<std::size_t>(1 + (2 - pin));
        REQUIRE(exec.players[0].hand.size() == drew);
        REQUIRE(roll.players[0].hand.size() >= drew);   // + the rollout's own draw step
        CHECK(roll.players[0].hand.size() == control.players[0].hand.size() + drew);
        for (std::size_t i = 0; i < drew; ++i)
        {
            CHECK(exec.players[0].hand[i].m_number == 200 + static_cast<int>(i));
            CHECK(roll.players[0].hand[i].m_number == 200 + static_cast<int>(i));
        }
        CHECK(exec.players[0].cards_drawn_this_turn == 0);
        CHECK(roll.players[0].cards_drawn_this_turn == control.players[0].cards_drawn_this_turn);
        for (const GameState* g : { &roll, &exec })
        {
            CHECK(g->players[0].pending_upkeep_draws == 0);
            CHECK(g->players[0].pending_upkeep_may_draw == 0);
            CHECK(g->scripted_upkeep_may_draw == -1);   // consumed: no pin leaks into the turn
        }
    }
}

// Unpinned = beyond the horizon: the provider's default (draw the most). An extra turn's upkeep IS "this turn", so
// there the draws count.
TEST_CASE("P25 resolver: unpinned takes the provider default (the most); an extra turn counts the draws")
{
    GameState s = P25Goldfish(6);
    AddPendingUpkeepDraws(s.players[0], 1, 2);
    GameState e = s;
    P25ExecUpkeep(s);
    CHECK(s.players[0].hand.size() == 3u);
    CHECK(s.players[0].cards_drawn_this_turn == 0);
    e.in_extra_turn = true;
    e.scripted_upkeep_may_draw = 1;
    e.players[0].cards_drawn_this_turn = 0;
    CHECK(ResolvePendingUpkeepDraws(e));
    CHECK(e.players[0].hand.size() == 2u);
    CHECK(e.players[0].cards_drawn_this_turn == 2);
}

// The menu is M..0 with M = min(owed, library) (drawing past the library is a sound dominance fold: it only loses);
// an out-of-range rank clamps to the last entry (draw none); the width is reported to the crossing's probe.
TEST_CASE("P25 resolver: the may-draw menu is capped at the library, ranks clamp, the probe gets the width")
{
    GameState s = P25Goldfish(2);
    AddPendingUpkeepDraws(s.players[0], 0, 4);
    CHECK(UpkeepMayDrawMax(s, 0) == 2);
    CHECK(UpkeepMayDrawWidth(s, 0) == 3);   // the prune is default OFF: the full list 2, 1, 0
    GameState top = s;
    top.scripted_upkeep_may_draw = 0;
    int width = 0;
    int* prior = t_upkeep_may_draw_probe;
    t_upkeep_may_draw_probe = &width;
    CHECK(ResolvePendingUpkeepDraws(top));
    t_upkeep_may_draw_probe = prior;
    CHECK(width == 3);
    CHECK(top.players[0].hand.size() == 2u);   // the whole library, no loss
    CHECK(top.players[0].library.empty());
    GameState clamp = s;
    clamp.scripted_upkeep_may_draw = 5;
    CHECK(ResolvePendingUpkeepDraws(clamp));
    CHECK(clamp.players[0].hand.empty());
    CHECK(clamp.players[0].pending_upkeep_may_draw == 0);
    // Nothing owed: a no-op that still consumes a stray pin.
    GameState none = P25Goldfish(3);
    none.scripted_upkeep_may_draw = 1;
    CHECK(ResolvePendingUpkeepDraws(none));
    CHECK(none.players[0].hand.empty());
    CHECK(none.scripted_upkeep_may_draw == -1);
}

// The mandatory draw from an empty library loses in both worlds (the executor marks it, the rollout returns false).
TEST_CASE("P25 resolver: the mandatory delayed draw from an empty library loses, in both worlds")
{
    GameState s = P25Goldfish(0);
    AddPendingUpkeepDraws(s.players[0], 1, 2);
    GameState roll = s;
    CHECK_FALSE(TurnSolver::SimulateEndAndStartNextTurnForTest(roll));
    GameState exec = s;
    P25ExecUpkeep(exec);
    CHECK(exec.player_lost_on_draw);
    CHECK(exec.players[0].pending_upkeep_draws == 0);
}

// APNAP and the non-searching side: the NON-active player's delayed draws resolve with its projected (provider
// default) choice, never our pin; its empty library records no loss here.
TEST_CASE("P25 resolver: the non-active player's draws take the provider default and never read our pin")
{
    GameState s = P25Goldfish(4);
    for (int i = 0; i < 3; ++i) { s.players[1].library.push_back(P24Card("Island", 500 + i)); }
    AddPendingUpkeepDraws(s.players[1], 1, 2);
    s.scripted_upkeep_may_draw = 2;   // ours (we owe nothing): consumed, not applied to them
    CHECK(ResolvePendingUpkeepDraws(s));
    CHECK(s.players[1].hand.size() == 3u);
    CHECK(s.players[0].hand.empty());
    CHECK(s.scripted_upkeep_may_draw == -1);
    GameState dry = P25Goldfish(4);
    AddPendingUpkeepDraws(dry.players[1], 1, 0);
    CHECK(ResolvePendingUpkeepDraws(dry));
    CHECK_FALSE(dry.player_lost_on_draw);
    CHECK(dry.players[1].pending_upkeep_draws == 0);
}

// Human play asks (x_value code 6, max = M, default = the provider's), unless a pin already decides.
TEST_CASE("P25 resolver: the human is asked through the x-value chooser (code 6); a pin is not re-asked")
{
    GameState s = P25Goldfish(5);
    AddPendingUpkeepDraws(s.players[0], 0, 2);
    int asked = 0;
    XValueChooser choose = [&](const GameState&, int who, const std::string& src, int target, int max_x,
                               int default_x, int lethal_x) {
        ++asked;
        CHECK(who == 0);
        CHECK(target == 6);
        CHECK(max_x == 2);
        CHECK(default_x == 2);
        CHECK(lethal_x == 0);
        CHECK(src.find("may draw up to 2") != std::string::npos);
        return 1;
    };
    XValueChooser* prior = g_play_x_value_chooser;
    g_play_x_value_chooser = &choose;
    GameState pinned = s;
    pinned.scripted_upkeep_may_draw = 2;
    CHECK(ResolvePendingUpkeepDraws(s));
    CHECK(ResolvePendingUpkeepDraws(pinned));
    g_play_x_value_chooser = prior;
    CHECK(asked == 1);
    CHECK(s.players[0].hand.size() == 1u);
    CHECK(pinned.players[0].hand.empty());
}

// KEYS: the pending fields and the pin are state the next turn reads, so two states differing only there must not
// merge (dedup / breakpoint keys via BuildSimKey, the dominance snapshot's exact part). FAIL-WITHOUT: the folds.
TEST_CASE("P25 keys: pending draws, pending may-draws and the may-draw pin each separate states")
{
    const GameState a = P25Goldfish(6);
    GameState b = a;
    AddPendingUpkeepDraws(b.players[0], 1, 0);
    GameState c = a;
    AddPendingUpkeepDraws(c.players[0], 0, 2);
    GameState d = c;
    d.scripted_upkeep_may_draw = 1;
    GameState e = a;
    AddPendingUpkeepDraws(e.players[1], 0, 2);   // the opponent's owed draws are state too
    const std::uint64_t ka = TurnSolver::DedupKeyOf(a), kb = TurnSolver::DedupKeyOf(b), kc = TurnSolver::DedupKeyOf(c),
                        kd = TurnSolver::DedupKeyOf(d), ke = TurnSolver::DedupKeyOf(e);
    CHECK(kb != ka);
    CHECK(kc != ka);
    CHECK(kc != kb);
    CHECK(kd != kc);
    CHECK(ke != ka);
    auto snap = [](GameState g) { g.step = Step::Untap; return dominance::Build(g, DefaultProvider()); };
    const dominance::DomSnap sa = snap(a), sb = snap(b), sc = snap(c), sd = snap(d);
    if (sa.comparable && sb.comparable) { CHECK(sa.exact != sb.exact); }
    if (sa.comparable && sc.comparable) { CHECK(sa.exact != sc.exact); }
    if (sc.comparable && sd.comparable) { CHECK(sc.exact != sd.exact); }
}

// THE SEARCHED DIGIT: an in-window crossing into an upkeep that owes a may-draw fans the full menu, most first (rank 0
// = draw 2 = the provider's follow pick, then 1, then 0) -- never a default inside the window. Nothing owed, or a pin
// already covering the upkeep: one crossing, nothing recorded. FAIL-WITHOUT: the BoundaryFan digit or its probe.
TEST_CASE("P25 BoundaryFan: the may-draw digit crosses draw 2, 1, 0 in that order; dead when nothing is owed")
{
    GameState s = P25Goldfish(8);
    AddPendingUpkeepDraws(s.players[0], 1, 2);
    const auto cr = TurnSolver::MayDrawBoundaryForTest(s);
    REQUIRE(cr.size() == 3u);
    for (std::size_t i = 0; i < cr.size(); ++i)
    {
        CAPTURE(i);
        CHECK(cr[i].first == static_cast<int>(i));
        CHECK(cr[i].second == cr[0].second - static_cast<int>(i));
    }
    const auto dead = TurnSolver::MayDrawBoundaryForTest(P25Goldfish(8));
    REQUIRE(dead.size() == 1u);
    CHECK(dead[0].first == -2);
    GameState pinned = s;
    pinned.scripted_upkeep_may_draw = 1;
    const auto covered = TurnSolver::MayDrawBoundaryForTest(pinned);
    REQUIRE(covered.size() == 1u);
    CHECK(covered[0].first == -2);
    CHECK(covered[0].second == cr[1].second);   // the pin decides the crossing: draw 1
}

// The EXECUTOR's crossing node: a pin the committed line left open is searched before the real upkeep (ties keep rank
// 0, the provider's pick), left on the state; -2 and no pin when nothing is owed.
TEST_CASE("P25 crossing node: ChooseRealCrossingMayDraw searches an open may-draw and leaves the pin")
{
    GameState s = P25Goldfish(8);
    AddPendingUpkeepDraws(s.players[0], 1, 2);
    const int pin = TurnSolver::ChooseRealCrossingMayDraw(s, /*depth=*/1, /*max_turns=*/6, nullptr, false);
    CHECK(pin >= 0);
    CHECK(pin <= 2);
    CHECK(s.scripted_upkeep_may_draw == pin);
    GameState none = P25Goldfish(8);
    CHECK(TurnSolver::ChooseRealCrossingMayDraw(none, 1, 6, nullptr, false) == -2);
    CHECK(none.scripted_upkeep_may_draw == -1);
}

// DUEL C3 (the responder's side): Arcane Denial against an uncounterable spell is offered as a NON-counter whose
// resolution schedules both triggers -- ours in our own state (resolve_own), "its controller may draw up to two" in
// the active side's state (resolve, X's player 0); against a counterable spell it is a real counter to the graveyard
// with the same closures. A driver honouring WP-C3 runs neither when X's answer counters it. FAIL-WITHOUT: the
// CounterResolvesForExtras clauses (no offer) or the CounterOptions closures.
TEST_CASE("P25 C3: the responder's Arcane Denial schedules both delayed draws, also against an uncounterable spell")
{
    GameState own = DuelFresh(), X = DuelFresh();
    for (int i = 0; i < 4; ++i) { Ours(own, X, "Island", 20 + i); }
    own.players[0].hand.push_back(P24Card("Arcane Denial", 12));
    own.players[0].library.push_back(P24Card("Island", 40));
    const StackEntry decay = SpellOf("Abrupt Decay", 50);
    const std::vector<Option> m = MenuAt(X, own, Window::AfterCast, &decay);
    const Option* d = Labelled(m, "Arcane Denial");
    REQUIRE(d != nullptr);
    CHECK(d->counter == Option::Counter::None);
    CHECK(d->label.find("next upkeep: you draw 1, they may draw up to 2") != std::string::npos);
    REQUIRE(static_cast<bool>(d->resolve_own));
    REQUIRE(static_cast<bool>(d->resolve));
    GameState own2 = own, X2 = X;
    d->resolve_own(own2);
    d->resolve(X2);
    CHECK(own2.players[0].pending_upkeep_draws == 1);
    CHECK(own2.players[0].pending_upkeep_may_draw == 0);
    CHECK(X2.players[0].pending_upkeep_may_draw == 2);
    CHECK(X2.players[0].pending_upkeep_draws == 0);
    CHECK(own2.players[0].hand.size() == own.players[0].hand.size());   // nothing drawn now
    // Countered by X's answer: nothing is owed. Since W3-R3 the exchange runs `resolve` / `resolve_own` only when the
    // object RESOLVES (DuelExchange.cpp FinishResolve), so WP-C3's OwnResolutionRuns gate is gone (integration).
    // A counterable spell: a real hard counter.
    const StackEntry bolt = SpellOf("Lightning Bolt", 51);
    const std::vector<Option> mb = MenuAt(X, own, Window::AfterCast, &bolt);   // named: d2 points into it
    const Option* d2 = Labelled(mb, "Arcane Denial");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counter == Option::Counter::Graveyard);
    REQUIRE(static_cast<bool>(d2->resolve_own));
}

// DUEL C3 (the active side's answer): our Arcane Denial answering the responder's spell schedules our draw in our
// (active) state and the responder's may-draw in its own state (`resolve_own`: the answer's Y-side RESOLUTION since
// W3-R45 -- an answer is a counterable spell, so a countered Denial grants nothing; P25 first wrote `pay`). Against an
// uncounterable spell it is offered and does not counter. FAIL-WITHOUT: the AnswerOptions closures.
TEST_CASE("P25 C3: the active side's Arcane Denial answer schedules our draw and the responder's may-draw")
{
    GameState X = DuelFresh();
    for (int i = 0; i < 4; ++i) { PutOwn(X, "Island", 20 + i); }
    X.players[0].hand.push_back(P24Card("Arcane Denial", 12));
    X.players[0].library.push_back(P24Card("Island", 40));
    const std::vector<Option> a = AnswersTo(X, "Abrupt Decay", 77);
    const Option* d = Labelled(a, "Arcane Denial");
    REQUIRE(d != nullptr);
    CHECK_FALSE(d->counters_answered);
    REQUIRE(static_cast<bool>(d->resolve));
    REQUIRE(static_cast<bool>(d->resolve_own));
    GameState act = X, owner = DuelFresh();
    d->resolve(act);
    d->resolve_own(owner);
    CHECK(act.players[0].pending_upkeep_draws == 1);
    CHECK(act.players[0].pending_upkeep_may_draw == 0);
    CHECK(owner.players[0].pending_upkeep_may_draw == 2);
    CHECK(owner.players[0].pending_upkeep_draws == 0);
    const std::vector<Option> ab = AnswersTo(X, "Lightning Bolt", 78);   // named: d2 points into it
    const Option* d2 = Labelled(ab, "Arcane Denial");
    REQUIRE(d2 != nullptr);
    CHECK(d2->counters_answered);
}
