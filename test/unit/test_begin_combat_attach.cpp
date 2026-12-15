// Unit tests for Ardenn, Intrepid Archaeologist's beginning-of-combat attach -- the shared
// FireBeginCombatAttach body (both worlds + the attack projection) and the provider's default
// BeginCombatAttach planner behind it.
//
// WHY THESE ARE UNIT TESTS. The trigger resolves inside combat, where the search has no plan-variant
// branching, so WHICH target and WHICH pieces are a provider decision -- and every one of those
// decisions is a rules or value question with a quiet failure mode: a piece that should have moved
// and did not costs damage silently; a piece that moved and should not have (Grafted Wargear off a
// host, which sacrifices the host) costs a body; a shroud host accepted as a target is an illegal
// attach; an O-Naginata judged on the host's power BEFORE the Bonesplitter in the same trigger is a
// phantom refusal. None of those crashes and none diverges between the two worlds (they share the
// body), so the lockstep harnesses cannot see them. The regression suite cannot either: no suite deck
// carries the card. These pin the behaviour directly, board by board.
//
// Every board here is read through FireBeginCombatAttach(..., live=false), the exact call the attack
// projection makes, so what the tests assert is what the search prices AND what the combat does.
#include <doctest/doctest.h>

#include "cards/CardDatabase.h"
#include "core/GameState.h"
#include "core/GameSetup.h"
#include "core/DuelResponseHooks.h"
#include "core/SpellEffects.h"
#include "core/HeuristicDefaults.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{

void EnsureCardsLoaded()
{
    static const bool loaded = []
    {
        const auto path = ResolveHeuristicDefaultsPath("src/cards/data/cards.json");
        CardDatabase::Instance().LoadFromJson(path);
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& Def(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int Put(GameState& s, const std::string& name, int number, bool sick = false)
{
    Permanent p;
    p.card              = Def(name).card;
    p.card.m_number     = number;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.entered_this_turn = sick;
    s.battlefield.push_back(p);
    RefreshDevotionCreatures(s);
    return number;
}

GameState Fresh()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 6;
    s.players[0].life     = gamesetup::StartingLife();
    s.players[1].life     = gamesetup::StartingLife();
    return s;
}

int AttachedTo(const GameState& s, int equip_number)
{
    for (const Permanent& p : s.battlefield)
    { if (p.card.m_number == equip_number) { return p.equipped_to; } }
    return -1;   // not on the battlefield at all (distinguishable from 0 = unattached)
}

void Attach(GameState& s, int equip_number, int host_number)
{
    for (Permanent& p : s.battlefield)
    { if (p.card.m_number == equip_number) { p.equipped_to = host_number; } }
}

std::vector<int> Attachments(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { v.push_back(p.equipped_to); }
    return v;
}

struct PriorityHookGuard
{
    duelhook::PriorityFn saved = duelhook::t_priority;
    ~PriorityHookGuard() { duelhook::t_priority = saved; }
};

}   // namespace

TEST_CASE("Duel S1: Ardenn's inline trigger exposes its chosen target and rechecks it after priority")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    const int ardenn = Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    const int duelist = Put(s, "Kor Duelist", 20);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Attach(s, hammer, ardenn);
    GameState plain = s;
    CHECK_FALSE(FireBeginCombatAttach(plain, 0, /*live=*/true));
    REQUIRE(AttachedTo(plain, hammer) == duelist);

    PriorityHookGuard guard;
    static int seen = 0;
    seen = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        CHECK(site.object->type == StackEntry::EntryType::Triggered);
        CHECK(site.object->source.m_number == 10);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].type == Target::Type::Permanent);
        CHECK(site.object->targets[0].permanent_index == 20);
        ++seen;
        auto& board = state.battlefield;
        board.erase(std::remove_if(board.begin(), board.end(), [](const Permanent& p)
        { return p.card.m_number == 20; }), board.end());
        return true;
    };
    CHECK(FireBeginCombatAttach(s, 0, /*live=*/true));
    CHECK(seen == 1);
    CHECK(AttachedTo(s, hammer) == ardenn); // target left; the ability fizzles
}

TEST_CASE("Duel S1: Ardenn response cannot erase a simultaneous Xenagos trigger")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10);
    Put(s, "Xenagos, God of Revels", 11);
    Put(s, "Stinkweed Imp", 20);
    s.scripted_combat_landfall_target = 1; // Ardenn, then Imp in Xenagos's legal set
    PriorityHookGuard guard;
    static int ardenn_seen = 0;
    static int xenagos_seen = 0;
    ardenn_seen = xenagos_seen = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        if (site.object->source.m_number == 10)
        {
            ++ardenn_seen;
            state.battlefield.erase(std::remove_if(state.battlefield.begin(), state.battlefield.end(),
                [](const Permanent& p) { return p.card.m_number == 11; }), state.battlefield.end());
            for (Permanent& p : state.battlefield)
            { if (p.card.m_number == 20) { p.temp_power_bonus += 2; } }
            return true;
        }
        CHECK(site.object->source.m_number == 11);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].permanent_index == 20);
        ++xenagos_seen;
        return false;
    };
    const auto ardenn = CaptureBeginCombatAttachTriggers(s, 0, true);
    const auto xenagos = CaptureXenagosCombatTriggers(s, 0, true);
    REQUIRE(ardenn.size() == 1);
    REQUIRE(xenagos.size() == 1);
    CHECK(xenagos[0].target_num == 20);
    CHECK(FireBeginCombatAttach(s, 0, true, &ardenn));
    CHECK_FALSE(FireXenagosCombat(s, 0, true, &xenagos));
    CHECK(ardenn_seen == 1);
    CHECK(xenagos_seen == 1);
    const auto imp = std::find_if(s.battlefield.begin(), s.battlefield.end(),
        [](const Permanent& p) { return p.card.m_number == 20; });
    REQUIRE(imp != s.battlefield.end());
    CHECK(imp->temp_power_bonus == 5); // response +2, then Xenagos uses the live 3 power
    CHECK(imp->temp_tough_bonus == 3);
    CHECK(imp->temp_haste);
}

TEST_CASE("Duel S1: a Xenagos target removed at Ardenn priority still gets its stack point")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10);
    Put(s, "Xenagos, God of Revels", 11);
    Put(s, "Stinkweed Imp", 20);
    s.scripted_combat_landfall_target = 1;
    PriorityHookGuard guard;
    static int xenagos_seen = 0;
    xenagos_seen = 0;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        if (site.object->source.m_number == 10)
        {
            state.battlefield.erase(std::remove_if(state.battlefield.begin(), state.battlefield.end(),
                [](const Permanent& p) { return p.card.m_number == 20; }), state.battlefield.end());
            return true;
        }
        CHECK(site.object->source.m_number == 11);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].permanent_index == 20);
        ++xenagos_seen;
        return false;
    };
    const auto ardenn = CaptureBeginCombatAttachTriggers(s, 0, true);
    const auto xenagos = CaptureXenagosCombatTriggers(s, 0, true);
    REQUIRE(xenagos.size() == 1);
    CHECK(xenagos[0].target_num == 20);
    CHECK(FireBeginCombatAttach(s, 0, true, &ardenn));
    CHECK_FALSE(FireXenagosCombat(s, 0, true, &xenagos));
    CHECK(xenagos_seen == 1); // targeted trigger exists, then fails to resolve
}

TEST_CASE("Duel S1: Xenagos uses power after Ardenn moves Equipment onto the captured target")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    Put(s, "Xenagos, God of Revels", 11);
    Put(s, "Kor Duelist", 20);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Attach(s, hammer, 10);
    s.scripted_combat_landfall_target = 1;
    PriorityHookGuard guard;
    duelhook::t_priority = [](GameState&, duelhook::PrioritySite&) -> bool { return false; };
    const auto ardenn = CaptureBeginCombatAttachTriggers(s, 0, true);
    const auto xenagos = CaptureXenagosCombatTriggers(s, 0, true);
    REQUIRE(ardenn.size() == 1);
    REQUIRE(xenagos.size() == 1);
    CHECK(ardenn[0].target_num == 20);
    CHECK(xenagos[0].target_num == 20);
    CHECK_FALSE(FireBeginCombatAttach(s, 0, true, &ardenn));
    CHECK(AttachedTo(s, hammer) == 20);
    CHECK_FALSE(FireXenagosCombat(s, 0, true, &xenagos));
    const auto duelist = std::find_if(s.battlefield.begin(), s.battlefield.end(),
        [](const Permanent& p) { return p.card.m_number == 20; });
    REQUIRE(duelist != s.battlefield.end());
    CHECK(duelist->temp_power_bonus == 11); // 1 base + 10 Hammer, not pre-Ardenn 1
    CHECK(duelist->temp_tough_bonus == 11);
}

TEST_CASE("Duel S1: Ardenn chooses attachment pieces on the resolution board")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    Put(s, "Kor Duelist", 20);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Attach(s, hammer, 10);
    PriorityHookGuard guard;
    duelhook::t_priority = [](GameState&, duelhook::PrioritySite&) -> bool { return false; };
    const auto captured = CaptureBeginCombatAttachTriggers(s, 0, true);
    REQUIRE(captured.size() == 1);
    REQUIRE(captured[0].target_num == 20);
    const int bonesplitter = Put(s, "Bonesplitter", 2); // arrived after target choice
    CHECK_FALSE(FireBeginCombatAttach(s, 0, true, &captured));
    CHECK(AttachedTo(s, hammer) == 20);
    CHECK(AttachedTo(s, bonesplitter) == 20);
}

TEST_CASE("Duel S1: Ardenn's trigger survives its source leaving before resolution")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    const int duelist = Put(s, "Kor Duelist", 20);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Attach(s, hammer, 10);
    PriorityHookGuard guard;
    duelhook::t_priority = [](GameState& state, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        CHECK(site.object->source.m_number == 10);
        auto& board = state.battlefield;
        board.erase(std::remove_if(board.begin(), board.end(), [](const Permanent& p)
        { return p.card.m_number == 10; }), board.end());
        return true;
    };
    CHECK(FireBeginCombatAttach(s, 0, /*live=*/true));
    CHECK(AttachedTo(s, hammer) == duelist);
}

TEST_CASE("Duel S1: Ardenn's zero-attachment trigger still opens its priority point")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10);
    PriorityHookGuard guard;
    static int seen = 0;
    seen = 0;
    duelhook::t_priority = [](GameState&, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].type == Target::Type::Player);
        CHECK(site.object->targets[0].player_index == 0);
        ++seen;
        return false;
    };
    CHECK_FALSE(FireBeginCombatAttach(s, 0, /*live=*/true));
    CHECK(seen == 1);
}

TEST_CASE("Duel S1: a human target stays on Ardenn's trigger when zero pieces are chosen")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10);
    Put(s, "Kor Duelist", 20);
    PriorityHookGuard hook_guard;
    struct ChooserGuard
    {
        BounceChooser* saved = g_play_attach_host_chooser;
        ~ChooserGuard() { g_play_attach_host_chooser = saved; }
    } chooser_guard;
    BounceChooser chooser = [](const GameState& state, int, const std::string&,
                               const std::vector<int>& legal, int) -> int
    {
        for (int i = 0; i < static_cast<int>(legal.size()); ++i)
        { if (state.battlefield[legal[i]].card.m_number == 20) { return i; } }
        return -1;
    };
    g_play_attach_host_chooser = &chooser;
    static int seen = 0;
    seen = 0;
    duelhook::t_priority = [](GameState&, duelhook::PrioritySite& site) -> bool
    {
        if (site.kind != duelhook::PrioritySite::Kind::InlineTrigger) { return false; }
        REQUIRE(site.object != nullptr);
        REQUIRE(site.object->targets.size() == 1);
        CHECK(site.object->targets[0].type == Target::Type::Permanent);
        CHECK(site.object->targets[0].permanent_index == 20);
        ++seen;
        return false;
    };
    CHECK_FALSE(FireBeginCombatAttach(s, 0, /*live=*/true));
    CHECK(seen == 1);
}

// ---- the card's reason to exist: the free re-attach before attackers are declared ----------------

TEST_CASE("Ardenn moves the Hammer off its own summoning-sick body onto the attacker, and brings the loose piece too")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // Ardenn was cast this turn carrying the Hammer (a Sigarda's Aid attach, say); it cannot attack.
    // Kor Duelist can. Hammer -> Duelist is (1+10)x2 = 22 over a bare 1; the loose Bone Saw then adds
    // (1+1+10)x2 - 22 = 2 more. Both move, in that order (biggest flat bonus first).
    const int ardenn  = Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    const int duelist = Put(s, "Kor Duelist", 20);
    const int hammer  = Put(s, "Colossus Hammer", 1);
    const int saw     = Put(s, "Bone Saw", 2);
    Attach(s, hammer, ardenn);
    REQUIRE(HasBeginCombatAttachSource(s, 0));
    REQUIRE(BeginCombatProjectedDamage(s, 0) == 1);          // only the bare Duelist swings

    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(AttachedTo(s, hammer) == duelist);
    CHECK(AttachedTo(s, saw)    == duelist);
    CHECK(BeginCombatProjectedDamage(s, 0) == 24);
}

TEST_CASE("two double strikers already split well: nothing moves (concentration is not dominant)")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // A: Duelist + Bone Saw = (1+1)x2 = 4. B: Duelist + Hammer = (1+10)x2 = 22. Ardenn (old) 2.
    // Saw -> B gains 2 and loses 3; Hammer -> A is a wash (+20/-20); everything -> Ardenn is 13+1+1.
    // No move adds damage, so the "may" is declined and the board is untouched.
    Put(s, "Ardenn, Intrepid Archaeologist", 10);
    const int a      = Put(s, "Kor Duelist", 20);
    const int b      = Put(s, "Kor Duelist", 21);
    const int saw    = Put(s, "Bone Saw", 2);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Attach(s, saw, a);
    Attach(s, hammer, b);
    REQUIRE(BeginCombatProjectedDamage(s, 0) == 28);

    const std::vector<int> before = Attachments(s);
    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(Attachments(s) == before);
    CHECK(AttachedTo(s, saw)    == a);
    CHECK(AttachedTo(s, hammer) == b);
}

TEST_CASE("a moved Lightning Greaves makes the summoning-sick Hammer carrier an attacker, and that beats moving the Hammer")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // The sick Duelist already wears the Hammer. Greaves -> Duelist: it attacks for (1+10)x2 = 22.
    // Hammer -> Ardenn instead: Ardenn swings for 12. The planner must read haste off the board the
    // move produces (CanAttackFull on the scratch board), not off the printed keyword.
    const int ardenn  = Put(s, "Ardenn, Intrepid Archaeologist", 10);
    const int duelist = Put(s, "Kor Duelist", 20, /*sick=*/true);
    const int hammer  = Put(s, "Colossus Hammer", 1);
    const int greaves = Put(s, "Lightning Greaves", 3);
    Attach(s, hammer, duelist);
    REQUIRE(BeginCombatProjectedDamage(s, 0) == 2);          // the Duelist cannot attack yet

    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(AttachedTo(s, greaves) == duelist);
    CHECK(AttachedTo(s, hammer)  == duelist);
    CHECK(AttachedTo(s, hammer)  != ardenn);
    CHECK(BeginCombatProjectedDamage(s, 0) == 24);           // 22 + Ardenn's own 2
}

// ---- the carve-outs ------------------------------------------------------------------------------

TEST_CASE("Grafted Wargear ON a host is never moved (its re-host sacrifices the host); a loose one is")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // The worn Wargear sits on a sick body, so this-combat arithmetic says "+3 for free" -- and the
    // board would pay a creature for it. The loose copy has no such price and goes to the attacker.
    const int ardenn = Put(s, "Ardenn, Intrepid Archaeologist", 10);
    const int sick   = Put(s, "Puresteel Paladin", 31, /*sick=*/true);
    const int worn   = Put(s, "Grafted Wargear", 4);
    const int loose  = Put(s, "Grafted Wargear", 5);
    Attach(s, worn, sick);

    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(AttachedTo(s, worn)  == sick);
    CHECK(AttachedTo(s, loose) == ardenn);
    CHECK(s.battlefield.size() == 4);                        // nobody was sacrificed
}

TEST_CASE("a shroud host is not a legal target -- the trigger TARGETS (CR 702.18b)")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // The Duelist wears Greaves: shroud. The Hammer would be worth (1+10)x2 = 22 there against 12 on
    // Ardenn, and it still may not go there. (Balan's attach-all does not target and would.)
    const int ardenn  = Put(s, "Ardenn, Intrepid Archaeologist", 10);
    const int duelist = Put(s, "Kor Duelist", 20);
    const int greaves = Put(s, "Lightning Greaves", 3);
    const int hammer  = Put(s, "Colossus Hammer", 1);
    Attach(s, greaves, duelist);
    REQUIRE(CreatureHasShroud(s.battlefield[1], s));

    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(AttachedTo(s, hammer)  == ardenn);
    CHECK(AttachedTo(s, greaves) == duelist);                // untouched
}

TEST_CASE("O-Naginata is admitted after the Bonesplitter that lifts the 1/1 over its power gate")
{
    EnsureCardsLoaded();
    GameState s = Fresh();
    // Judged on the board as it stands the Naginata is illegal on a 1/1 (power 3 required). The
    // planner re-reads the gate after each move it keeps, so the Bonesplitter (+2 -> power 3) goes
    // first and the Naginata follows; the realised attach (ApplyEquip) re-checks the same gate.
    Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    const int duelist  = Put(s, "Kor Duelist", 20);
    const int splitter = Put(s, "Bonesplitter", 6);
    const int naginata = Put(s, "O-Naginata", 7);
    REQUIRE_FALSE(CanAttachEquip(s, 0, naginata, duelist));

    FireBeginCombatAttach(s, 0, /*live=*/false);
    CHECK(AttachedTo(s, splitter) == duelist);
    CHECK(AttachedTo(s, naginata) == duelist);
    CHECK(BeginCombatProjectedDamage(s, 0) == 12);           // (1+2+3) x 2
}

TEST_CASE("declines cleanly when nothing gains, and is a no-op on a board without the source")
{
    EnsureCardsLoaded();
    {
        GameState s = Fresh();
        Put(s, "Ardenn, Intrepid Archaeologist", 10);
        const int duelist = Put(s, "Kor Duelist", 20);
        const int hammer  = Put(s, "Colossus Hammer", 1);
        Attach(s, hammer, duelist);                          // already on the best host, nothing loose
        const std::vector<int> before = Attachments(s);
        FireBeginCombatAttach(s, 0, /*live=*/false);
        CHECK(Attachments(s) == before);
    }
    {
        GameState s = Fresh();                               // no Ardenn: the gate is false and the
        Put(s, "Kor Duelist", 20);                           // body must not touch the board
        Put(s, "Colossus Hammer", 1);
        Put(s, "Puresteel Paladin", 30, /*sick=*/true);
        CHECK_FALSE(HasBeginCombatAttachSource(s, 0));
        const std::vector<int> before = Attachments(s);
        FireBeginCombatAttach(s, 0, /*live=*/false);
        CHECK(Attachments(s) == before);
    }
}

TEST_CASE("the provider pick is the projection's pick: the same board resolves identically twice")
{
    EnsureCardsLoaded();
    // The projection applies the trigger on a scratch copy and the combat applies it on the live
    // state; both go through the same body with the same provider, so the two boards must agree
    // attachment for attachment -- that is the lockstep this card leans on.
    GameState s = Fresh();
    Put(s, "Ardenn, Intrepid Archaeologist", 10, /*sick=*/true);
    Put(s, "Kor Duelist", 20);
    Put(s, "Puresteel Paladin", 30);
    const int hammer = Put(s, "Colossus Hammer", 1);
    Put(s, "Kite Shield", 2);
    Put(s, "Bone Saw", 3);
    Put(s, "Golem-Skin Gauntlets", 8);
    Attach(s, hammer, 30);                                   // the Paladin wears the Hammer; the Duelist is bare

    GameState projected = s;
    FireBeginCombatAttach(projected, 0, /*live=*/false);
    GameState realised = s;
    FireBeginCombatAttach(realised, 0, /*live=*/true);       // no chooser installed in a unit test
    CHECK(Attachments(projected) == Attachments(realised));
    CHECK(BeginCombatProjectedDamage(projected, 0) >= BeginCombatProjectedDamage(s, 0));
}
