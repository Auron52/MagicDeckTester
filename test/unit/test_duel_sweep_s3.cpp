// DUEL CLAUDE-PLAY SWEEP, work package S3 (docs/design/duel-claude-play-sweep-triage.md flags 8-14): the human duel
// side's decision state, public log and labels -- what the play viewer shows the USER when they play these decks.
#include <doctest/doctest.h>

#include "ai/MulliganProfile.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHuman.h"
#include "duel/DuelRunner.h"
#include "duel/DuelView.h"

#include <algorithm>
#include <memory>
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
Permanent& Put(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card = C(name, number);
    p.controller_index = p.owner_index = controller;
    if (D(name).params.fading_counters > 0) { p.fade_counters = D(name).params.fading_counters; }
    s.battlefield.push_back(p);
    return s.battlefield.back();
}
const Permanent* At(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool Has(const std::vector<Card>& z, int number)
{
    return std::any_of(z.begin(), z.end(), [number](const Card& c) { return c.m_number == number; });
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
// Restores the thread's play-event sink and the sticky hooks flag a test installs.
struct SinkScope
{
    std::vector<PlayEvent>* prev = g_play_event_sink;
    bool prev_hooks = g_play_hooks_installed;
    explicit SinkScope(std::vector<PlayEvent>& ev) { g_play_event_sink = &ev; g_play_hooks_installed = true; }
    ~SinkScope() { g_play_event_sink = prev; g_play_hooks_installed = prev_hooks; }
};
bool AnyEvent(const std::vector<PlayEvent>& ev, const std::string& needle)
{
    return std::any_of(ev.begin(), ev.end(), [&](const PlayEvent& e) { return e.text.find(needle) != std::string::npos; });
}
}  // namespace

TEST_CASE("Duel sweep 8: IdleSideNow brings the idle side's public part up to date from the active state")
{
    // The idle side (the human on the opponent's turn): Llanowar Elves #1, Forest #2, Elvish Mystic #3, and a Saproling
    // token #1001 -- all projected into the active state at its half's start -- plus Fyndhorn Elves #4, which is not in the
    // baseline (it came after the projection: not the active side's to report).
    GameState idle = Fresh();
    Put(idle, "Llanowar Elves", 1);
    Put(idle, "Forest", 2);
    Put(idle, "Elvish Mystic", 3);
    Put(idle, "Llanowar Elves", 1001).is_token = true;
    Put(idle, "Fyndhorn Elves", 4);
    duel::Given given;
    for (int n : { 1, 2, 3, 1001 }) { given.perms.emplace_back(kP + n, false); }
    // The active state now: the Elves tapped and damaged, the Mystic dead (its projection card in player 1's graveyard),
    // the Forest bounced, the token gone; the human at 16; a 3/3 Elephant given to the human (a controller-1 token
    // without a projection number).
    GameState act = Fresh();
    act.players[1].life = 16;
    Permanent& elves = Put(act, "Llanowar Elves", kP + 1, 1);
    elves.tapped = true;
    elves.damage = 1;
    act.players[1].graveyard.push_back(C("Elvish Mystic", kP + 3));
    act.players[1].hand.push_back(C("Forest", kP + 2));
    Put(act, "Llanowar Elves", 1500, 1).is_token = true;   // the gift (any token name will do)

    const GameState now = duelview::IdleSideNow(idle, act, &given);
    CHECK(now.players[0].life == 16);
    REQUIRE(At(now, 1) != nullptr);
    CHECK(At(now, 1)->tapped);
    CHECK(At(now, 1)->damage == 1);
    CHECK(At(now, 3) == nullptr);
    CHECK(Has(now.players[0].graveyard, 3));
    CHECK(At(now, 2) == nullptr);
    CHECK(Has(now.players[0].hand, 2));
    CHECK(At(now, 1001) == nullptr);                 // a token that left is gone, in no zone
    CHECK_FALSE(Has(now.players[0].graveyard, 1001));
    REQUIRE(At(now, 4) != nullptr);                  // not in the baseline: kept as the idle state holds it
    REQUIRE(At(now, 1500) != nullptr);               // the gift, under the idle side's control
    CHECK(At(now, 1500)->controller_index == 0);
    // Without a baseline every idle permanent counts as projected, so the late Fyndhorn would read as gone.
    CHECK(At(duelview::IdleSideNow(idle, act, nullptr), 4) == nullptr);
    // The real idle state is untouched (a frame's view only).
    CHECK(idle.players[0].life == 20);
    CHECK(At(idle, 3) != nullptr);
}

TEST_CASE("Duel sweep 8: RefreshOpponentView rebuilds a stale projection from the opponent's real board")
{
    GameState human = Fresh();
    Put(human, "Forest", 1);
    Put(human, "Goblin Guide", kP + 7, 1);   // the stale projection: the Guide died on the opponent's turn
    human.players[1].life = 20;
    GameState opp = Fresh();
    opp.active_player_index = 0;
    opp.players[0].life = 17;
    Put(opp, "Monastery Swiftspear", 9);
    duelview::RefreshOpponentView(human, opp);
    CHECK(human.players[1].life == 17);
    CHECK(At(human, kP + 7) == nullptr);
    REQUIRE(At(human, kP + 9) != nullptr);
    CHECK(At(human, kP + 9)->controller_index == 1);
    CHECK(At(human, 1) != nullptr);   // the human's own board is left alone
}

TEST_CASE("Duel sweep 9: the public log reports what the opponent's half did to the human's side")
{
    GameState act = Fresh();
    act.players[1].life = 20;
    Put(act, "Llanowar Elves", kP + 1, 1);
    Put(act, "Forest", kP + 2, 1);
    duelview::DuelPublicSnap before = duelview::SnapPublic(act);
    duelview::SnapMineFromActive(before, act);
    CHECK(before.my_bf.size() == 2);
    CHECK(before.my_bf[0].second == "Llanowar Elves");   // the projection's " (opp)" never reaches the log
    act.players[1].life = 13;
    act.battlefield.erase(act.battlefield.begin());       // annihilator took the Elves
    duelview::DuelPublicSnap after = duelview::SnapPublic(act);
    duelview::SnapMineFromActive(after, act);
    std::vector<std::string> lines;
    duelview::PublicDiff(before, after, lines);
    CHECK(std::find(lines.begin(), lines.end(), "your Llanowar Elves left the battlefield") != lines.end());
    CHECK(std::find(lines.begin(), lines.end(), "your life 20 -> 13") != lines.end());
    // A snapshot that does not track the human's side logs nothing about it.
    std::vector<std::string> quiet;
    duelview::PublicDiff(duelview::SnapPublic(act), after, quiet);
    CHECK(quiet.empty());
}

namespace
{
// A human that never acts, and records what the duel driver tells it: the live halves, the public notes, and -- at each
// block question -- whether the frame's `me` view (IdleSideNow from the asking state) matches the live state.
class WatchingHuman final : public duel::HumanSide
{
public:
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState* own, const GameState* opp) override { m_own = own; m_opp = opp; }
    int Ask(const duel::HumanAsk& a) override
    {
        if (a.active != nullptr && std::string(a.type) == "duel_block")
        {
            ++blocks;
            live_ok = live_ok && m_act == m_opp;   // the opponent's half is the live one, in its REAL state
            const GameState me = duelview::IdleSideNow(*m_own, *a.active, m_given);
            life_ok = life_ok && me.players[0].life == a.active->players[1].life;
            for (const duel::HumanOption& o : a.options)
            {
                std::string l = o.label;
                duelview::RelabelOwnProjections(l);
                opp_tag = opp_tag || l.find(" (opp)") != std::string::npos;
            }
            std::string q = a.prompt;
            duelview::RelabelOwnProjections(q);
            yours = yours || q.find(" (yours)") != std::string::npos;
        }
        return 0;
    }
    void HalfLive(const GameState* act, const duel::Given* given) override
    {
        if (act != nullptr) { ++opened; paired = paired && m_act == nullptr; }
        else { ++closed; paired = paired && m_act != nullptr; }
        m_act = act;
        m_given = given;
    }
    void NotePublic(const GameState&, const std::string& line) override { notes.push_back(line); }

    int opened = 0, closed = 0, blocks = 0;
    bool paired = true, live_ok = true, life_ok = true, opp_tag = false, yours = false;
    std::vector<std::string> notes;

private:
    const GameState* m_own = nullptr;
    const GameState* m_opp = nullptr;
    const GameState* m_act = nullptr;
    const duel::Given* m_given = nullptr;
};
}  // namespace

TEST_CASE("Duel sweep 8/9/11: a human side is told each live half, hears the attack, and its own blocker is 'yours'")
{
    (void)D("Kitchen Finks");
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Giants/Giants.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    WatchingHuman h;
    duel::DuelConfig c;
    c.a.name = "A"; c.a.deck = &ee; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 11;
    c.b.name = "B"; c.b.deck = &opp; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 111;
    c.a.human = &h;
    c.a.develop = false;
    c.a.start_perms = { "Kitchen Finks" };
    c.b.start_perms = { "Sunrise Sovereign" };
    c.game_index = 0;
    c.max_turns = 1;
    c.job = "unit-duel-sweep-s3";
    (void)duel::RunDuel(c);
    CHECK(h.opened > 0);
    CHECK(h.opened == h.closed);
    CHECK(h.paired);
    REQUIRE(h.blocks > 0);
    CHECK(h.live_ok);
    CHECK(h.life_ok);
    CHECK_FALSE(h.opp_tag);
    CHECK(h.yours);   // "Block with Kitchen Finks (yours) 3/2?"
    CHECK(std::any_of(h.notes.begin(), h.notes.end(),
                      [](const std::string& l) { return l.rfind("attacks with Sunrise Sovereign", 0) == 0; }));
}

TEST_CASE("Duel sweep 10: the sweep window's probe writes nothing into the human's event stream")
{
    GameState o = Fresh();
    o.active_player_index = 0;
    o.deck_has_type_statics = true;
    o.deck_has_wave_opal_sweep = true;
    Put(o, "Opalescence", 1);
    Put(o, "Parallax Wave", 2);
    Put(o, "Plains", 6);
    Put(o, "Goblin Guide", kP + 7, 1);   // an opposing creature: the sweep exiles it and the Wave blinks itself
    RefreshTypeStatics(o);
    std::vector<PlayEvent> ev;
    {
        SinkScope sink(ev);
        CHECK(duel::SweepChanges(o));   // the probe's sweep does something ...
    }
    CHECK_FALSE(AnyEvent(ev, "returned to the battlefield"));   // ... on its copy, silently
    CHECK(ev.empty());
    CHECK(At(o, 2) != nullptr);
    CHECK(At(o, kP + 7) != nullptr);
    // The test has power: the same sweep run for real under the sink does emit the Wave's return.
    std::vector<PlayEvent> real;
    {
        SinkScope sink(real);
        GameState g = o;
        CHECK(PerformWaveOpalSweep(g) > 0);
    }
    CHECK(AnyEvent(real, "returned to the battlefield"));
}

TEST_CASE("Duel sweep 11: event texts name what happened")
{
    std::vector<PlayEvent> ev;
    {
        SinkScope sink(ev);
        // World War Hulk's chapter I casts the creature (modelled as a put): not a "return".
        GameState s = Fresh();
        {
            const PutEventVerbScope verb("cast without paying its mana cost");
            (void)PutCardOntoBattlefield(s, 0, C("Kitchen Finks", 30), "World War Hulk");
        }
        (void)PutCardOntoBattlefield(s, 0, C("Llanowar Elves", 31), "Parallax Wave");
        // A spell's lethal damage names the spell, not "ability damage".
        Put(s, "Elvish Mystic", kP + 5, 1);
        (void)DealPermanentAbilityDamage(s, 0, D("Chain Lightning"), 3, kP + 5, false);
    }
    CHECK(AnyEvent(ev, "Kitchen Finks -- cast without paying its mana cost (World War Hulk)"));
    CHECK(AnyEvent(ev, "Llanowar Elves -- returned to the battlefield (Parallax Wave)"));   // the default verb stays
    CHECK(AnyEvent(ev, "dies (lethal damage from Chain Lightning)"));
    CHECK_FALSE(AnyEvent(ev, "lethal ability damage"));
    std::string l = "Vodalian Hexcatcher (sacrificing Master of the Pearl Trident (opp)) -> Brainsurge";
    duelview::RelabelOwnProjections(l);
    CHECK(l == "Vodalian Hexcatcher (sacrificing Master of the Pearl Trident (yours)) -> Brainsurge");
}
