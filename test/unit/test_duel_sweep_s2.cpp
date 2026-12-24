// WP-S2 of the duel Claude-play sweep (docs/design/duel-claude-play-sweep-triage.md, flags 4-7): a HUMAN responder's
// decisions and options in the duel response windows.
//   4. A spell the human casts from a window resolves with ONE prompt that binds (OwnerChoose), read with human-play
//      semantics on whichever thread applies it; the resolution's own human tutor re-pick does not ask again. The
//      human defender chooses its annihilator sacrifices.
//   5. End-step cycling is offered to a human even where the engine responder's replacer prune withholds it.
//   6. Burn: a human may aim at the face (Fireblast's two Mountains included) and at any legal creature.
//   7. Force of Vigor: a lock-entrant target set names an illegal target on a board without the entrant.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/MulliganProfile.h"
#include "ai/duel/DuelResponse.h"
#include "ai/duel/OpponentResponses.h"
#include "cards/CardDatabase.h"
#include "core/DuelResponseHooks.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "duel/DuelChannel.h"
#include "duel/DuelHuman.h"
#include "duel/DuelRunner.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelresp::Option;

void Load()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState Fresh()
{
    GameState s;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.turn_number = 3;
    duel::PrepareDuelState(s);
    return s;
}

Card Real(const std::string& name, int number)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    Card c = d->card;
    c.m_number = number;
    return c;
}

int Find(const GameState& s, int number)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == number) { return i; } }
    return -1;
}

// A permanent of ours (the responder: player 0 of `own`) and its projection in X's state (controller 1).
void Ours(GameState& own, GameState& X, const std::string& name, int number, bool tapped = false)
{
    Permanent p;
    p.card = Real(name, number);
    p.controller_index = 0;
    p.owner_index = 0;
    p.tapped = tapped;
    own.battlefield.push_back(p);
    const duel::PublicView v = duel::Snapshot(own);
    for (const duel::PubPerm& pp : v.perms)
    {
        if (pp.perm.card.m_number != kProjBase + number) { continue; }
        X.battlefield.push_back(pp.perm);
        X.battlefield.back().tapped = tapped;
    }
}

// X's own creature (player 0 of X's state).
void Theirs(GameState& X, const std::string& name, int number, int power, int toughness)
{
    Permanent p;
    p.card.m_name = name;
    p.card.RehashName();
    p.card.AddType(CardType::Creature);
    p.card.m_power = power;
    p.card.m_toughness = toughness;
    p.card.m_number = number;
    p.def_absent = true;
    p.controller_index = 0;
    p.owner_index = 0;
    X.battlefield.push_back(p);
}

std::vector<Option> MenuAt(const GameState& X, const GameState& own, Window w, bool human)
{
    duelresp::MenuCtx c;
    c.window = w;
    c.active = &X;
    c.owner = &own;
    duelhook::PrioritySite site;
    site.window = w;
    c.site = &site;
    c.human = human;
    std::vector<Option> out;
    opresp::Menu(c, out);
    return out;
}

const Option* Labelled(const std::vector<Option>& m, const std::string& label)
{
    for (const Option& o : m) { if (o.label == label) { return &o; } }
    return nullptr;
}

std::string Labels(const std::vector<Option>& m)
{
    std::string s;
    for (const Option& o : m) { s += o.label + "; "; }
    return s;
}

void SetCycleNeedsReplacer(const char* value)
{
#ifdef _WIN32
    _putenv_s("MTG_DUEL_CYCLE_NEEDS_REPLACER", value ? value : "");
#else
    if (value) { setenv("MTG_DUEL_CYCLE_NEEDS_REPLACER", value, 1); }
    else { unsetenv("MTG_DUEL_CYCLE_NEEDS_REPLACER"); }
#endif
}

// A human side that records every frame and answers option 0 (or the last option when `act`).
class RecordingHuman final : public duel::HumanSide
{
public:
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const duel::HumanAsk& a) override
    {
        REQUIRE(!a.options.empty());
        asked.push_back(a.type);
        sizes.push_back(static_cast<int>(a.options.size()));
        return 0;
    }
    std::vector<std::string> asked;
    std::vector<int> sizes;
};
}  // namespace

TEST_CASE("Duel sweep S2 flag 4: a human's end-step Long-Term Plans asks ONCE (the owner choice binds; no tutor "
          "re-pick at resolution) and reads human play on the calling thread")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Island", 20);
    Ours(own, X, "Island", 21);
    Ours(own, X, "Island", 22);
    own.players[0].hand.push_back(Real("Long-Term Plans", 12));
    own.players[0].library.push_back(Real("Island", 30));
    own.players[0].library.push_back(Real("Emrakul, the Aeons Torn", 31));
    own.players[0].library.push_back(Real("Street Wraith", 32));
    own.players[0].library.push_back(Real("Mountain", 33));
    int tutor_asks = 0;
    TutorChooser tutor = [&tutor_asks](const GameState&, int, const std::string&, const std::vector<std::string>&,
                                       int heuristic_index, const std::vector<int>&)
    { ++tutor_asks; return heuristic_index; };   // keeps the baked (owner-chosen) card
    TutorChooser* const saved_tutor = g_play_tutor_chooser;
    for (const bool human : { true, false })
    {
        CAPTURE(human);
        const std::vector<Option> menu = MenuAt(X, own, Window::EndStep, human);
        const Option* o = Labelled(menu, "Long-Term Plans");
        REQUIRE(o != nullptr);
        int owner_asks = 0;
        bool thread_human = false;
        duelresp::OwnerChooser fn = [&](const GameState&, const duelresp::OwnerChoice& c)
        {
            ++owner_asks;
            thread_human = g_human_play_thread;
            for (int i = 0; i < c.n; ++i) { if (c.describe(i) == "Emrakul, the Aeons Torn") { return i; } }
            return 0;
        };
        tutor_asks = 0;
        g_play_tutor_chooser = &tutor;   // a human-play thread's resolution chooser (the main-phase tutor_etb frame)
        {
            const duelresp::OwnerChooserScope scope(&fn);
            GameState g = own;
            o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
            REQUIRE(g.players[0].library.size() == 4u);
            CHECK(g.players[0].library[2].m_name == "Emrakul, the Aeons Torn");
        }
        g_play_tutor_chooser = saved_tutor;
        CHECK(owner_asks == 1);
        CHECK(thread_human == human);   // the human's resolution reads human play on any thread
        CHECK(!g_human_play_thread);    // ...and the scope restores it
        // A human: the owner choice is the one prompt. The engine responder's path is unchanged (on its own thread no
        // tutor chooser is ever installed; here one is, so the old re-ask shows).
        if (human) { CHECK(tutor_asks == 0); }
        else { CHECK(tutor_asks == 1); }
    }
}

TEST_CASE("Duel sweep S2 flag 4: a human's end-step Brainstorm asks its put-back over EVERY legal choice, past the "
          "provider's plan filter, and puts back the picked cards")
{
    Load();
    // The sweep's game (PLAY__Cyclone__EE, opp T4 end step): Unpredictable Cyclone's put-back plans (CantripPlanFilter)
    // narrowed the provider's list to ONE candidate, so the owner choice never asked and the AI's put-back stood.
    static const CycloneProvider cyclone;
    GameState own = Fresh(), X = Fresh();
    own.m_provider = &cyclone;
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Brainstorm", 12));
    own.players[0].hand.push_back(Real("Remand", 13));
    own.players[0].hand.push_back(Real("Curator of Mysteries", 14));
    own.players[0].hand.push_back(Real("Curator of Mysteries", 15));
    own.players[0].hand.push_back(Real("Street Wraith", 16));
    own.players[0].library.push_back(Real("Street Wraith", 30));
    own.players[0].library.push_back(Real("Blood Crypt", 31));
    own.players[0].library.push_back(Real("Curator of Mysteries", 32));
    own.players[0].library.push_back(Real("Emrakul, the Aeons Torn", 33));
    own.players[0].library.push_back(Real("Island", 34));
    int engine_n = 0;
    for (const bool human : { false, true })
    {
        CAPTURE(human);
        const std::vector<Option> menu = MenuAt(X, own, Window::EndStep, human);
        INFO(Labels(menu));
        const Option* o = Labelled(menu, "Brainstorm");
        REQUIRE(o != nullptr);
        int owner_asks = 0, n = 0;
        std::string what, last;
        duelresp::OwnerChooser fn = [&](const GameState&, const duelresp::OwnerChoice& c)
        {
            ++owner_asks;
            n = c.n;
            what = c.what;
            last = c.describe(c.n - 1);
            return c.n - 1;   // the last candidate: not the provider's default
        };
        GameState g = own;
        {
            const duelresp::OwnerChooserScope scope(&fn);
            o->pay(g); if (o->resolve_own) { o->resolve_own(g); }   // WP-C3: the resolution
        }
        REQUIRE(g.players[0].hand.size() == 5u);   // 5 - Brainstorm + 3 drawn - 2 put back
        if (!human) { engine_n = owner_asks == 0 ? 1 : n; continue; }
        CHECK(owner_asks == 1);
        CHECK(what == "Brainstorm put-back");
        // Four classes after the draws (Remand, Curator x3, Street Wraith x2, Blood Crypt): the 12 ordered pairs of
        // distinct classes, plus Curator twice and Street Wraith twice.
        CHECK(n > engine_n);
        CHECK(n == 14);
        REQUIRE(g.players[0].library.size() == 4u);
        CHECK(last == "put back " + g.players[0].library[0].m_name.str() + ", " + g.players[0].library[1].m_name.str()
                      + " (first on top)");
    }
}

TEST_CASE("Duel sweep S2 flag 4: a human defender chooses its own annihilator sacrifices (one frame per sacrifice)")
{
    Load();
    const Decklist ee = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Enchanted Evening/Enchanted Evening.cod"));
    const Decklist opp = DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath("decks/Unpredictable Cyclone/Unpredictable Cyclone.cod"));
    auto prof = std::make_shared<const MulliganProfile>(MulliganProfile::DefaultProfile());
    RecordingHuman h;
    duel::DuelConfig c;
    c.a.name = "A"; c.a.deck = &ee; c.a.profile = prof; c.a.depth = 1; c.a.budget_ms = 5; c.a.seed = 11;
    c.b.name = "B"; c.b.deck = &opp; c.b.profile = prof; c.b.depth = 1; c.b.budget_ms = 5; c.b.seed = 111;
    c.a.human = &h;
    c.a.develop = false;
    c.game_index = 0;
    c.max_turns = 1;
    c.job = "unit-duel-sweep-s2-annihilator";
    c.a.start_perms = { "Forest", "Forest", "Forest", "Forest", "Plains", "Plains", "Plains", "Plains" };
    c.b.start_perms = { "Emrakul, the Aeons Torn" };
    const duel::DuelResult res = duel::RunDuel(c);
    std::string asked;
    for (std::size_t i = 0; i < h.asked.size(); ++i) { asked += h.asked[i] + "(" + std::to_string(h.sizes[i]) + ") "; }
    INFO("asked: " << asked << " a_on_play=" << res.a_on_play << " round=" << res.round);
    int frames = 0;
    for (std::size_t i = 0; i < h.asked.size(); ++i)
    {
        if (h.asked[i] != "duel_annihilator") { continue; }
        ++frames;
        CHECK(h.sizes[i] >= 3);   // every permanent the human still controls (8+ start permanents, 6 to sacrifice)
    }
    CHECK(frames == 6);
}

TEST_CASE("Duel sweep S2 flag 5: a human responder is offered end-step cycling where the replacer prune withholds it")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    own.deck_has_cycle_draw_replacement = true;   // an Unpredictable Cyclone deck, no Cyclone in play
    Ours(own, X, "Island", 20);
    own.players[0].hand.push_back(Real("Street Wraith", 12));
    own.players[0].hand.push_back(Real("Curator of Mysteries", 13));
    own.players[0].library.push_back(Real("Island", 30));
    SetCycleNeedsReplacer("1");
    const std::vector<Option> engine = MenuAt(X, own, Window::EndStep, false);
    INFO(Labels(engine));
    CHECK(Labelled(engine, "cycle Street Wraith") == nullptr);   // the engine responder: the USER's prune (Q12)
    const std::vector<Option> human = MenuAt(X, own, Window::EndStep, true);
    INFO(Labels(human));
    CHECK(Labelled(human, "cycle Street Wraith") != nullptr);
    CHECK(Labelled(human, "cycle Curator of Mysteries") != nullptr);   // {U} from the Island
    SetCycleNeedsReplacer(nullptr);
}

TEST_CASE("Duel sweep S2 flag 6: a human's burn may hit the face in any window (Fireblast's two Mountains included) "
          "and any legal creature")
{
    Load();
    GameState own = Fresh(), X = Fresh();
    Ours(own, X, "Mountain", 20);
    Ours(own, X, "Mountain", 21);
    own.players[0].hand.push_back(Real("Fireblast", 12));
    Theirs(X, "Big", 1, 6, 6);   // Fireblast's 4 does not kill it
    const std::vector<Option> engine = MenuAt(X, own, Window::EndStep, false);
    INFO(Labels(engine));
    CHECK(Labelled(engine, "Fireblast (sacrificing two Mountains) -> face") == nullptr);   // the sac-land hold
    CHECK(Labelled(engine, "Fireblast (sacrificing two Mountains) -> Big") == nullptr);    // not lethal
    const std::vector<Option> human = MenuAt(X, own, Window::EndStep, true);
    INFO(Labels(human));
    const Option* face = Labelled(human, "Fireblast (sacrificing two Mountains) -> face");
    REQUIRE(face != nullptr);
    CHECK(Labelled(human, "Fireblast (sacrificing two Mountains) -> Big") != nullptr);
    GameState x2 = X, own2 = own;
    if (face->pay_active) { face->pay_active(x2); }
    if (face->resolve) { face->resolve(x2); }
    face->pay(own2);
    CHECK(x2.players[0].life == 16);
    CHECK(Find(own2, 20) < 0);
    CHECK(Find(own2, 21) < 0);
    // Lightning Bolt after attackers: the face for a human, never for the engine responder (its end-step rule).
    GameState own3 = Fresh(), X3 = Fresh();
    Ours(own3, X3, "Mountain", 20);
    own3.players[0].hand.push_back(Real("Lightning Bolt", 12));
    CHECK(Labelled(MenuAt(X3, own3, Window::AfterAttackers, false), "Lightning Bolt -> face") == nullptr);
    CHECK(Labelled(MenuAt(X3, own3, Window::AfterAttackers, true), "Lightning Bolt -> face") != nullptr);
}

TEST_CASE("Duel sweep S2 flag 7: a Force of Vigor pin naming a creature or land is illegal without Enchanted Evening")
{
    Load();
    GameState s = Fresh();
    auto put = [&s](const std::string& name, int number, int controller)
    {
        Permanent p;
        p.card = Real(name, number);
        p.controller_index = controller;
        p.owner_index = controller;
        s.battlefield.push_back(p);
    };
    put("Aether Vial", 1, 1);
    put("Merfolk Mistbinder", 2, 1);
    put("Island", 3, 1);
    put("Forest", 4, 0);
    const CardDefinition* fov = CardDatabase::Instance().Lookup("Force of Vigor");
    REQUIRE(fov != nullptr);
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV"));
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV2"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1,2"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV3"));
    CHECK(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV4"));
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV99"));   // not on the battlefield: ignored
    // Under Enchanted Evening every permanent is an enchantment: the same sets are legal.
    s.deck_has_type_statics = true;
    put("Enchanted Evening", 5, 0);
    RefreshTypeStatics(s);
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV1,2"));
    CHECK_FALSE(DestroyUpToArtEnchPinIllegalOn(s, 0, *fov, "FV3"));
}
