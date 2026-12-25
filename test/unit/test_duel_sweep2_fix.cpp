// Fixes from the duel Claude-play sweep 2 (logs/duel/claude-play-sweep-2/*.md).
//   1. Stompy N1: a human defender's annihilator with N or fewer permanents asks nothing and records each victim once.
//   2. MBurn flag 1: a Phantasmal Image copy is sacrificed when a spell or ability targets it (PermanentBecomesTarget),
//      so burn and Grim Lavamancer do nothing to it, whatever its toughness; the rest of the effect still happens.
//   3. Cyclone N3 / MBurn flag 3: a human duel side declares its own attackers, each at the player or a planeswalker.
//   4. MBurn flag 2: planeswalker loyalty changes reach the human's public log.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"
#include "ai/AIEngine.h"
#include "ai/MulliganProfile.h"
#include "core/DamageReflection.h"
#include "duel/DuelView.h"
#include "duel/DuelHuman.h"
#include "duel/DuelRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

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

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE(d != nullptr);
    return *d;
}

// A Phantasmal Image (player 1's) that entered as a copy of `copied`.
void PutImageCopy(GameState& s, const std::string& copied, int number)
{
    Put(s, copied, number, 1);
    s.battlefield.back().copy_printed_name = "Phantasmal Image";
}

bool OnBf(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return true; } }
    return false;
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

// A human side that answers `pick` (clamped by the caller) and records every frame.
class CountingHuman final : public duel::HumanSide
{
public:
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const duel::HumanAsk& a) override
    {
        REQUIRE(!a.options.empty());
        types.push_back(a.type);
        sizes.push_back(static_cast<int>(a.options.size()));
        prompts.push_back(a.prompt);
        return pick;
    }
    int pick = 0;
    std::vector<std::string> types;
    std::vector<int> sizes;
    std::vector<std::string> prompts;
};
}  // namespace

TEST_CASE("Duel sweep 2 fix 1: a human annihilator with N or fewer permanents asks nothing and names each victim once")
{
    Load();
    GameState s;
    Put(s, "Elvish Mystic", 11, 1);
    Put(s, "Priest of Titania", 12, 1);
    Put(s, "Forest", 13, 0);   // the attacker's: never a victim
    CountingHuman h;
    std::vector<int> v = duel::HumanAnnihilatorPicks(h, s, 1, 6);
    CHECK(h.types.empty());   // no choice, no frame (the sweep saw "(4 left)" and "(3 left)" frames here)
    std::sort(v.begin(), v.end());
    CHECK(v == std::vector<int>{ 11, 12 });   // each once (the sweep recorded {11, 12, 11, 12})

    CountingHuman h2;
    std::vector<int> e = duel::HumanAnnihilatorPicks(h2, s, 1, 2);   // exactly N: still no choice
    CHECK(h2.types.empty());
    CHECK(e.size() == 2);
}

TEST_CASE("Duel sweep 2 fix 1: a human annihilator with more than N permanents asks once per sacrifice, distinct")
{
    Load();
    GameState s;
    for (int i = 0; i < 5; ++i) { Put(s, "Forest", 20 + i, 1); }
    CountingHuman h;
    h.pick = 99;   // out of range: clamped to the last option each time
    const std::vector<int> v = duel::HumanAnnihilatorPicks(h, s, 1, 3);
    REQUIRE(h.types.size() == 3);
    CHECK(h.sizes == std::vector<int>{ 5, 4, 3 });
    CHECK(h.prompts[0].find("(3 left to sacrifice)") != std::string::npos);
    CHECK(h.prompts[2].find("(1 left to sacrifice)") != std::string::npos);
    CHECK(std::set<int>(v.begin(), v.end()).size() == 3);
    CHECK(v == std::vector<int>{ 24, 23, 22 });
}

TEST_CASE("Duel sweep 2 fix 2: Lightning Bolt at a Phantasmal Image copy sacrifices it (executor stack entry)")
{
    Load();
    GameState s = Board();
    PutImageCopy(s, "Kumena's Speaker", 40);
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = Real("Lightning Bolt", 30);
    e.controller_index = 0;
    FixedBurnPin pin;
    pin.first = 40;
    e.tutor_target = EncodeFixedBurnPin(pin);
    EffectHandler::Resolve(s, e, Def("Lightning Bolt"));
    CHECK(!OnBf(s, 40));
    CHECK(s.players[1].life == 20);
    CHECK(s.players[0].life == 20);
}

TEST_CASE("Duel sweep 2 fix 2: Magma Jet's 2 damage does nothing to a big creature but sacrifices its Image copy")
{
    Load();
    GameState s = Board();
    Put(s, "Craterhoof Behemoth", 41, 1);
    PutImageCopy(s, "Craterhoof Behemoth", 42);
    FixedBurnPin real;
    real.first = 41;
    CHECK(ResolveFixedBurnPin(s, 0, Def("Magma Jet"), real, 2));
    CHECK(OnBf(s, 41));   // 5/5 with 2 damage: survives
    FixedBurnPin image;
    image.first = 42;
    CHECK(!ResolveFixedBurnPin(s, 0, Def("Magma Jet"), image, 2));   // its only target left: the spell did nothing
    CHECK(!OnBf(s, 42));
    CHECK(OnBf(s, 41));
}

TEST_CASE("Duel sweep 2 fix 2: Searing Blaze at an Image copy still deals its player half")
{
    Load();
    GameState s = Board();
    PutImageCopy(s, "Kumena's Speaker", 43);
    FixedBurnPin pin;
    pin.first = 0;               // the opponent
    pin.second = 43;             // its Image-Speaker
    pin.paired_controller = 1;
    CHECK(ResolveFixedBurnPin(s, 0, Def("Searing Blaze"), pin, 1));
    CHECK(!OnBf(s, 43));
    CHECK(s.players[1].life == 19);
}

TEST_CASE("Duel sweep 2 fix 2: a Grim Lavamancer activation at an Image copy sacrifices it; the cost stays paid")
{
    Load();
    GameState s = Board();
    Put(s, "Grim Lavamancer", 44, 0);
    PutImageCopy(s, "Master of the Pearl Trident", 45);
    s.players[0].graveyard.push_back(Real("Lightning Bolt", 46));
    s.players[0].graveyard.push_back(Real("Mountain", 47));
    int paid = 0;
    const MadnessPayFn payer = [&paid](GameState&, const ManaCost&) { ++paid; return true; };
    CHECK(ApplyGraveyardDamageAbility(s, 0, 44, GraveyardDamageFuelSpec("Lightning Bolt", "Mountain"), 45, payer));
    CHECK(!OnBf(s, 45));
    CHECK(paid == 1);
    CHECK(s.players[0].graveyard.empty());   // both exiled as the cost
    bool tapped = false;
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == 44) { tapped = p.tapped; } }
    CHECK(tapped);
    CHECK(s.players[1].life == 20);
}

namespace
{
// A human side answering from a script (in ask order) and recording each frame.
class ScriptedHuman final : public duel::HumanSide
{
public:
    void InstallOnThread(AIEngine&, GameState&) override {}
    void Bind(const GameState*, const GameState*) override {}
    int Ask(const duel::HumanAsk& a) override
    {
        REQUIRE(!a.options.empty());
        types.push_back(a.type);
        sizes.push_back(static_cast<int>(a.options.size()));
        defaults.push_back(a.default_index);
        const int k = next < answers.size() ? answers[next] : 0;
        ++next;
        return k;
    }
    std::vector<int> answers;
    std::size_t next = 0;
    std::vector<std::string> types;
    std::vector<int> sizes, defaults;
};

// The human (player 0, active) with Kumena's Speaker 50 and Lord of Atlantis 51; the opponent's Chandra 60 (loyalty 4).
GameState AttackBoard()
{
    GameState s = Board();
    Put(s, "Kumena's Speaker", 50, 0);
    Put(s, "Lord of Atlantis", 51, 0);
    Put(s, "Chandra, Torch of Defiance", 60, 1);
    s.battlefield.back().loyalty = 4;
    return s;
}
}  // namespace

TEST_CASE("Duel sweep 2 fix 3: the human attack declaration asks per creature (don't / player / each planeswalker)")
{
    Load();
    const GameState s = AttackBoard();
    ScriptedHuman h;
    h.answers = { 2, 0 };   // Speaker at Chandra; Lord stays home
    const std::vector<std::pair<int, int>> decl = duel::HumanAttackDeclaration(h, s, { 50 });
    REQUIRE(h.types.size() == 2);
    CHECK(h.types[0] == "duel_attack");
    CHECK(h.sizes == std::vector<int>{ 3, 3 });
    CHECK(h.defaults == std::vector<int>{ 1, 0 });   // the engine's own declaration: Speaker at the player
    REQUIRE(decl.size() == 1);
    CHECK(decl[0] == std::make_pair(50, 60));
}

TEST_CASE("Duel sweep 2 fix 3: AIEngine::DeclareAttackers takes the human's declaration and routes the walker attack")
{
    Load();
    GameState s = AttackBoard();
    ScriptedHuman h;
    h.answers = { 2, 1 };   // Speaker at Chandra; Lord at the player
    AIEngine eng(MulliganProfile::DefaultProfile(), 1, 5);
    duel::InstallHumanAttack(&h, &s);
    const std::vector<Permanent*> atk = eng.DeclareAttackers(s);
    duel::InstallHumanAttack(nullptr, nullptr);
    std::vector<int> nums;
    for (const Permanent* p : atk) { nums.push_back(p->card.m_number); }
    CHECK(nums == std::vector<int>{ 50, 51 });
    CHECK(dmgrx::AttackPwTarget(s, 50) == 60);
    CHECK(dmgrx::AttackPwTarget(s, 51) == 0);

    GameState other = AttackBoard();   // not the installed state: the engine's declaration, no frame
    ScriptedHuman h2;
    duel::InstallHumanAttack(&h2, &s);
    (void)eng.DeclareAttackers(other);
    duel::InstallHumanAttack(nullptr, nullptr);
    CHECK(h2.types.empty());
}

TEST_CASE("Duel sweep 2 fix 3: a human that declines every attack declares none")
{
    Load();
    GameState s = AttackBoard();
    ScriptedHuman h;
    h.answers = { 0, 0 };
    AIEngine eng(MulliganProfile::DefaultProfile(), 1, 5);
    duel::InstallHumanAttack(&h, &s);
    const std::vector<Permanent*> atk = eng.DeclareAttackers(s);
    duel::InstallHumanAttack(nullptr, nullptr);
    CHECK(h.types.size() == 2);
    CHECK(atk.empty());
}

TEST_CASE("Duel sweep 2 fix 4: planeswalker loyalty changes are logged on both sides")
{
    duelview::DuelPublicSnap a, b;
    a.bf = { { 60, "Chandra, Torch of Defiance" } };
    b.bf = a.bf;
    a.loy = { { 60, 4 } };
    b.loy = { { 60, 5 } };
    a.my_life = b.my_life = 20;
    a.my_bf = { { 7, "Chandra, Torch of Defiance" } };
    b.my_bf = a.my_bf;
    a.my_loy = { { 7, 6 } };
    b.my_loy = { { 7, 2 } };
    std::vector<std::string> out;
    duelview::PublicDiff(a, b, out);
    CHECK(std::find(out.begin(), out.end(), "Chandra, Torch of Defiance loyalty 4 -> 5") != out.end());
    CHECK(std::find(out.begin(), out.end(), "your Chandra, Torch of Defiance loyalty 6 -> 2") != out.end());
}
