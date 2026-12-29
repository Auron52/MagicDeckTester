// EE FIX (logs/duel/ee-census-losses.md sections 3-4): the Enchanted Evening duel defects found by the stage-3 census.
//   F1 (D1): a Wave TARGETED by the active side's spell (Sink into Stupor) spends its counters on their creatures before
//       it leaves -- without Opalescence it cannot blink itself, and the menu used to offer nothing at all.
//   F3 (P): a card both players saw go onto the top of a library stays public when its owner draws it.
//   F2 (D2): WaveReserveAhead -- the counters a Wave must keep for the loop after an Opalescence in HAND is cast.
//   F4b (D4): the plan-trial ORDER puts a Parallax Wave line first while the board threatens lethal.
//   F9: an upkeep activation (no phase open) is written as a log-only ABILITY step; the digest does not move.
#include <doctest/doctest.h>

#include "ai/TurnSolver.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "cards/CardDatabase.h"
#include "core/DuelHooks.h"
#include "core/DuelResponseHooks.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HandEntry.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "duel/DuelChannel.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace
{
constexpr int kP = duel::kProjBase;

const CardDefinition& DefE(const std::string& name)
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

Card CardE(const std::string& name, int number)
{
    Card c = DefE(name).card;
    c.m_number = number;
    return c;
}

int IdxE(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}
const Permanent* AtE(const GameState& s, int number)
{
    const int i = IdxE(s, number);
    return i < 0 ? nullptr : &s.battlefield[static_cast<std::size_t>(i)];
}
bool InExileE(const GameState& s, int number)
{
    return std::any_of(s.exile.begin(), s.exile.end(), [&](const Card& c) { return c.m_number == number; });
}

void PutE(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = CardE(name, number);
    p.controller_index = p.owner_index = controller;
    if (DefE(name).params.fading_counters > 0) { p.fade_counters = DefE(name).params.fading_counters; }
    s.battlefield.push_back(p);
}

GameState FreshE()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 5;
    duel::PrepareDuelState(s);
    return s;
}

StackEntry SpellE(const std::string& name, int number, const std::vector<int>& target_idx)
{
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = CardE(name, number);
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

std::string LabelsE(const std::vector<duelresp::Option>& m)
{
    std::string s;
    for (const duelresp::Option& o : m) { s += "[" + o.label + "] "; }
    return s;
}

// Merfolk__EE__05 r4: our Parallax Wave (#2, five counters, NO Opalescence) and a Plains; their Cosi's Trickster,
// Merfolk Mistbinder and Master of the Pearl Trident; Sink into Stupor targets the Wave.
struct BoardE
{
    GameState own, act;
};
BoardE SinkBoard()
{
    BoardE b{ FreshE(), FreshE() };
    b.own.deck_has_wave_opal_sweep = true;
    PutE(b.own, "Parallax Wave", 2);
    PutE(b.own, "Plains", 6);
    PutE(b.act, "Cosi's Trickster", 50);
    PutE(b.act, "Merfolk Mistbinder", 51);
    PutE(b.act, "Master of the Pearl Trident", 52);
    duel::Project(b.act, duel::Snapshot(b.own));
    RefreshTypeStatics(b.act);
    return b;
}

std::vector<duelresp::Option> MenuE(const BoardE& b, const duelhook::PrioritySite& site)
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
}  // namespace

TEST_CASE("EE fix F1: Sink into Stupor on a lone Parallax Wave -- the Wave spends its counters on their creatures "
          "before it leaves; they return summoning-sick")
{
    BoardE b = SinkBoard();
    REQUIRE(AtE(b.act, kP + 2) != nullptr);
    const StackEntry sink = SpellE("Sink into Stupor", 60, { IdxE(b.act, kP + 2) });
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &sink;
    const std::vector<duelresp::Option> m = MenuE(b, site);
    INFO(LabelsE(m));
    // k = 3, 2, 1: the three creatures, biggest first; the spell still resolves (the Wave leaves).
    std::vector<const duelresp::Option*> spends;
    for (const duelresp::Option& o : m)
    { if (o.label.find("before it leaves in response to Sink into Stupor") != std::string::npos) { spends.push_back(&o); } }
    REQUIRE(spends.size() == 3);
    for (const duelresp::Option* o : spends) { CHECK(o->counter == duelresp::Option::Counter::None); }
    // s9fix-rules item 2: the spell still resolves, so its index targets must be re-found after the exile moved them.
    for (const duelresp::Option* o : spends) { CHECK(o->remap_spell_targets); }
    const duelresp::Option& all = *spends.front();
    CHECK(all.label.find("Cosi's Trickster") != std::string::npos);
    CHECK(all.label.find("Merfolk Mistbinder") != std::string::npos);
    CHECK(all.label.find("Master of the Pearl Trident") != std::string::npos);

    GameState a = b.act, o = b.own;
    all.resolve(a);
    all.pay(o);
    CHECK(AtE(a, 50) == nullptr);
    CHECK(AtE(a, 51) == nullptr);
    CHECK(AtE(a, 52) == nullptr);
    CHECK(InExileE(a, 50));
    REQUIRE(AtE(a, kP + 2) != nullptr);
    CHECK(AtE(a, kP + 2)->fade_counters == 2);
    REQUIRE(AtE(o, 2) != nullptr);
    CHECK(AtE(o, 2)->fade_counters == 2);
    // s9fix-rules item 2: the exile moved the Wave's projection, so Sink's ORIGINAL index no longer names it (the
    // reason remap_spell_targets is required; the driver re-finds the target by card number).
    CHECK(IdxE(a, kP + 2) != sink.targets.front().permanent_index);
    // Sink resolves: the Wave's projection leaves (bounced); its linked cards come back as new, summoning-sick objects.
    a.active_player_index = 0;
    const int wi = IdxE(a, kP + 2);
    REQUIRE(wi >= 0);
    const Card wave = a.battlefield[static_cast<std::size_t>(wi)].card;
    a.battlefield.erase(a.battlefield.begin() + wi);
    ReturnExiledUntilLeaves(a, wave);
    for (int n : { 50, 51, 52 })
    {
        const Permanent* q = AtE(a, n);
        REQUIRE(q != nullptr);
        CHECK(q->entered_this_turn);   // CR 302.6: it cannot attack this turn
    }
}

TEST_CASE("EE fix F1: a spell at their creature, or one at our non-Wave permanent, gets no leaving-Wave spend")
{
    BoardE b = SinkBoard();
    PutE(b.own, "Enchantress's Presence", 3);
    duel::Project(b.act, duel::Snapshot(b.own));
    RefreshTypeStatics(b.act);
    const StackEntry sink = SpellE("Sink into Stupor", 60, { IdxE(b.act, kP + 3) });
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterCast;
    site.spell = &sink;
    const std::vector<duelresp::Option> m = MenuE(b, site);
    INFO(LabelsE(m));
    for (const duelresp::Option& o : m) { CHECK(o.label.find("before it leaves") == std::string::npos); }
}

TEST_CASE("EE fix F3: a revealed tutor-to-top card stays public when drawn; a stale mark under a shuffle does not")
{
    DefE("Craterhoof Behemoth");
    const bool saved = duelhook::t_track_public;
    duelhook::t_track_public = true;
    {
        GameState s = FreshE();
        Player& p = s.players[0];
        p.library.push_back(CardE("Forest", 11));
        p.library.push_back(CardE("Forest", 12));
        Card hoof = CardE("Craterhoof Behemoth", 10);
        hoof.m_public_known = true;   // Worldly Tutor's reveal (SpellEffects tutor_to_top)
        p.library.insert(p.library.begin(), std::move(hoof));
        REQUIRE(p.library.KnownTopRun() >= 1);
        CHECK(DrawIntoHand(s, 0, 1, HandEntryReason::DrawStep) == 1);
        REQUIRE(!p.hand.empty());
        CHECK(p.hand.back().m_number == 10);
        CHECK(bool(p.hand.back().m_public_known));
        // The next (unknown) card is private.
        CHECK(DrawIntoHand(s, 0, 1, HandEntryReason::DrawStep) == 1);
        CHECK(!p.hand.back().m_public_known);
    }
    {
        // A marked card that is NOT a known top (its position forgotten): private when drawn.
        GameState s = FreshE();
        Player& p = s.players[0];
        Card hoof = CardE("Craterhoof Behemoth", 10);
        hoof.m_public_known = true;
        p.library.push_back(std::move(hoof));
        p.library.push_back(CardE("Forest", 11));
        REQUIRE(p.library.KnownTopRun() == 0);
        CHECK(DrawIntoHand(s, 0, 1, HandEntryReason::DrawStep) == 1);
        CHECK(p.hand.back().m_number == 10);
        CHECK(!p.hand.back().m_public_known);
    }
    duelhook::t_track_public = saved;
}

TEST_CASE("EE fix F2: WaveReserveAhead -- the Wave + Grove enablers + 1 for fading, with an Opalescence in hand")
{
    GameState s = FreshE();
    s.deck_has_wave_opal_sweep = true;
    PutE(s, "Parallax Wave", 2);
    for (int n = 10; n < 13; ++n) { PutE(s, "Plains", n); }
    // No Opalescence in hand: nothing to reserve for.
    CHECK(duel::WaveReserveAhead(s) == 0);
    s.players[0].hand.push_back(CardE("Opalescence", 30));
    // Three lands, no land in hand: Opalescence (4) not castable next turn.
    CHECK(duel::WaveReserveAhead(s) == 0);
    s.players[0].hand.push_back(CardE("Plains", 31));
    CHECK(duel::WaveReserveAhead(s) == 2);   // the Wave itself + 1 (fading)
    PutE(s, "Sterling Grove", 40);
    CHECK(duel::WaveReserveAhead(s) == 3);   // + the Grove exiled first
    PutE(s, "Sterling Grove", 41);
    CHECK(duel::WaveReserveAhead(s) == 0);   // two Groves shroud each other: no loop
    s.battlefield.pop_back();
    // Opalescence already on the battlefield: WaveLoopNeed's own case, not this one.
    PutE(s, "Opalescence", 42);
    CHECK(duel::WaveReserveAhead(s) == 0);
}

TEST_CASE("EE fix F4b: a Parallax Wave plan is tried first while their board threatens lethal; a Grove tutor for it "
          "when no Wave is held")
{
    const EnchantedEveningDuel prov{ duelprov::OpponentProfile{} };
    GameState s = FreshE();
    s.active_player_index = 0;
    s.players[0].life = 3;
    for (int n = 10; n < 15; ++n) { PutE(s, "Plains", n); }
    PutE(s, "Kumena's Speaker", 50, 1);
    PutE(s, "Vodalian Hexcatcher", 51, 1);
    PutE(s, "Tide Shaper", 52, 1);
    s.players[0].hand.push_back(CardE("Parallax Wave", 30));
    s.players[0].hand.push_back(CardE("Enchanted Evening", 31));
    Action wave;
    wave.kind = Action::Kind::CastFromHand;
    wave.card_name = InternedName("Parallax Wave");
    Action ee;
    ee.kind = Action::Kind::CastFromHand;
    ee.card_name = InternedName("Enchanted Evening");
    const std::vector<Action> cands{ wave, ee };
    int power = 0;
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index == 1) { power += std::max(0, CombatPowerOf(q, s)); } }
    INFO("their power " << power);
    REQUIRE(power >= 3);
    CHECK(prov.PlanMoveOrderFront(s, cands, { 0 }, false));
    CHECK(!prov.PlanMoveOrderFront(s, cands, { 1 }, false));
    // Not lethal: no front tier.
    s.players[0].life = 20;
    CHECK(!prov.PlanMoveOrderFront(s, cands, { 0 }, false));
    // No Wave held: the Grove's sorcery-speed tutor naming it is tried first.
    s.players[0].life = 3;
    s.players[0].hand.erase(s.players[0].hand.begin());
    Action grove;
    grove.kind = Action::Kind::ActivatePermAbility;
    grove.ability_mode = Action::AbilityMode::SacTutorTop;
    grove.card_name = InternedName("Sterling Grove");
    grove.tutor_target = InternedName("Parallax Wave");
    Action grove_other = grove;
    grove_other.tutor_target = InternedName("Opalescence");
    const std::vector<Action> cands2{ grove, grove_other, ee };
    CHECK(prov.PlanMoveOrderFront(s, cands2, { 0 }, false));
    CHECK(!prov.PlanMoveOrderFront(s, cands2, { 1 }, false));
    CHECK(!prov.PlanMoveOrderFront(s, cands2, { 2 }, false));
}

TEST_CASE("EE fix F9: an upkeep activation is written as an ABILITY step of the next phase; the digest is unchanged")
{
    const std::map<std::string, std::vector<int>> numbering;
    GameLogger with, without;
    with.StartGame("r", 1, "d", 7, numbering);
    without.StartGame("r", 1, "d", 7, numbering);
    with.NoteOffPhaseAbility(40, "Sterling Grove", "activated at upkeep (sacrificed): tutor Parallax Wave to the top");
    for (GameLogger* g : { &with, &without })
    {
        g->StartPhase(4, "DRAW");
        g->LogDraw(31, "Parallax Wave");
        g->CommitPhase(20, 20, {}, {});
    }
    CHECK(with.Digest() == without.Digest());
    const std::vector<std::string> lines = with.ActionLines();
    INFO([&] { std::string s; for (const auto& l : lines) { s += l + " | "; } return s; }());
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].find("ABILITY") != std::string::npos);
    CHECK(lines[0].find("Sterling Grove") != std::string::npos);
    CHECK(lines[1].find("DRAW") != std::string::npos);
    CHECK(without.ActionLines().size() == 1);
}
