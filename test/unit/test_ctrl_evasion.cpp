// EVASION for control-mode BLOCKING (ai/Blocking.h EvasionOf; CardParams::kEv*; Permanent::temp_evasion). One case per
// mechanism: the six existing params wired into blocking, the new cards.json evasion params (Auras, Equipment, lords,
// a creature's own static evasion, the until-end-of-turn grants), the ctrl_block gate on every until-EOT write and on
// the Merfolk Turns "never blocks" prunes. Rules: mtg-rules skill, CR 509.1b-c (restrictions on the whole
// declaration), 702.14c (landwalk), 702.16b (protection: can't be blocked by), 702.19 (trample), 702.111b (menace).
#include <doctest/doctest.h>
#include "ai/Blocking.h"
#include "ai/Combat.h"
#include "ai/DecisionProviders.h"
#include "cards/CardDatabase.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "runner/GoldFishRunner.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace {

void EvLoadDb()
{
    static const bool loaded = [] {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

GameState EvFresh(std::uint8_t ctrl_block = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::None))
{
    EvLoadDb();
    Decklist deck;
    const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
    REQUIRE(forest != nullptr);
    for (int i = 0; i < 40; ++i) { deck.mainboard.push_back(forest->card); }
    GameState s = GoldFishRunner::SetupGame(deck, 8, 0);
    s.players[0].hand.clear();
    s.players[1].hand.clear();
    s.battlefield.clear();
    s.opponent_spawns = nullptr;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.ctrl_block = ctrl_block;
    return s;
}

int EvBody(GameState& s, const std::string& name, int pw, int tg, int number, int controller,
           std::initializer_list<Keyword> kws = {}, std::initializer_list<const char*> subtypes = {})
{
    Card c;
    c.m_name = "EV " + name;
    c.RehashName();
    c.AddType(CardType::Creature);
    c.m_power = pw;
    c.m_toughness = tg;
    c.m_number = number;
    for (Keyword k : kws) { c.AddKeyword(k); }
    for (const char* st : subtypes) { c.m_subtypes.push_back(st); }
    Permanent p;
    p.card = c;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

int EvReal(GameState& s, const std::string& name, int number, int controller)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "not in cards.json: ", name);
    Permanent p;
    p.card = d->card;
    p.card.m_number = number;
    p.controller_index = controller;
    p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

const Permanent& EvAt(const GameState& s, int idx) { return s.battlefield[static_cast<std::size_t>(idx)]; }
const Permanent* EvFind(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}
bool Has(const GameState& s, int idx, std::uint16_t bit) { return (ctrlblock::EvasionOf(s, EvAt(s, idx)) & bit) != 0; }

CombatDamageResult EvCombat(GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    ctrlblock::ForcePlanForTest(&plan);
    const CombatDamageResult r = ResolveCombatDamage(s, atk_idx, 0, false);
    ctrlblock::ForcePlanForTest(nullptr);
    return r;
}

bool Legal(const GameState& s, const std::vector<int>& atk_idx, const std::vector<std::vector<int>>& blocks)
{
    ctrlblock::Plan plan;
    plan.by_atk = blocks;
    return ctrlblock::LegalDeclaration(s, atk_idx, plan);
}

}  // namespace

TEST_CASE("evasion: an Aura's trample tramples over a chump (Rancor; Audacity is its identity twin)")
{
    for (const char* aura : { "Rancor", "Audacity", "Armadillo Cloak", "Unflinching Courage", "Prodigious Growth" })
    {
        GameState s = EvFresh();
        const int a = EvBody(s, "host", 3, 3, 101, 0);
        const int r = EvReal(s, aura, 301, 0);
        s.battlefield[static_cast<std::size_t>(r)].aura_attached_to = 101;
        EvBody(s, "chump", 1, 1, 201, 1);
        CHECK_MESSAGE(Has(s, a, CardParams::kEvTrample), aura);
        const int life = s.players[1].life;
        const int pw = CombatPowerOf(EvAt(s, a), s);
        EvCombat(s, { a }, { { 201 } });
        CHECK_MESSAGE(s.players[1].life == life - (pw - 1), aura);   // 1 lethal to the 1/1, the rest tramples over
    }
    // The same host without the Aura deals nothing through the chump.
    GameState s = EvFresh();
    const int a = EvBody(s, "host", 5, 3, 101, 0);
    EvBody(s, "chump", 1, 1, 201, 1);
    CHECK_FALSE(Has(s, a, CardParams::kEvTrample));
    const int life = s.players[1].life;
    EvCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life);
}

TEST_CASE("evasion: Aura flying / protection from creatures / at most one blocker (Gryff's Boon, Spirit Mantle, Alpha Authority)")
{
    {
        GameState s = EvFresh();
        const int a = EvBody(s, "host", 2, 2, 101, 0);
        const int b = EvReal(s, "Gryff's Boon", 301, 0);
        s.battlefield[static_cast<std::size_t>(b)].aura_attached_to = 101;
        const int g = EvBody(s, "ground", 2, 2, 201, 1);
        const int r = EvBody(s, "reach", 2, 2, 202, 1, { Keyword::Reach });
        CHECK(ctrlblock::HasFlying(EvAt(s, a), s));
        CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, g), EvAt(s, a)));
        CHECK(ctrlblock::CanBlock(s, EvAt(s, r), EvAt(s, a)));
    }
    {
        GameState s = EvFresh();
        const int a = EvBody(s, "host", 2, 2, 101, 0);
        const int m = EvReal(s, "Spirit Mantle", 301, 0);
        s.battlefield[static_cast<std::size_t>(m)].aura_attached_to = 101;
        const int f = EvBody(s, "flyer", 5, 5, 201, 1, { Keyword::Flying });
        CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, f), EvAt(s, a)));   // CR 702.16b: no creature can block it
    }
    {
        GameState s = EvFresh();
        const int a = EvBody(s, "host", 4, 4, 101, 0);
        const int m = EvReal(s, "Alpha Authority", 301, 0);
        s.battlefield[static_cast<std::size_t>(m)].aura_attached_to = 101;
        EvBody(s, "b1", 2, 2, 201, 1);
        EvBody(s, "b2", 2, 2, 202, 1);
        CHECK(ctrlblock::MaxOneBlocker(s, EvAt(s, a)));
        CHECK(Legal(s, { a }, { { 201 } }));
        CHECK_FALSE(Legal(s, { a }, { { 201, 202 } }));
        int total = 0;
        const std::vector<ctrlblock::Plan> c = ctrlblock::EnumerateDeclarations(s, { a }, 64, &total);
        CHECK(total == 3);   // no block, b1 alone, b2 alone
    }
}

TEST_CASE("evasion: Steel of the Godhead's blue clause makes its host unblockable; a white host is not (AuraColorBonus::unblockable)")
{
    GameState s = EvFresh();
    const int u = EvBody(s, "blue host", 2, 2, 101, 0);
    s.battlefield[static_cast<std::size_t>(u)].card.AddColor(Color::Blue);
    const int w = EvBody(s, "white host", 2, 2, 102, 0);
    s.battlefield[static_cast<std::size_t>(w)].card.AddColor(Color::White);
    const int s1 = EvReal(s, "Steel of the Godhead", 301, 0);
    s.battlefield[static_cast<std::size_t>(s1)].aura_attached_to = 101;
    const int s2 = EvReal(s, "Steel of the Godhead", 302, 0);
    s.battlefield[static_cast<std::size_t>(s2)].aura_attached_to = 102;
    const int b = EvBody(s, "blocker", 1, 1, 201, 1);
    CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, u)));
    CHECK(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, w)));
}

TEST_CASE("evasion: Equipment trample (Chariot of Victory, Loxodon Warhammer, Shadowspear)")
{
    for (const char* eq : { "Chariot of Victory", "Loxodon Warhammer", "Shadowspear" })
    {
        GameState s = EvFresh();
        const int a = EvBody(s, "host", 2, 2, 101, 0);
        const int e = EvReal(s, eq, 301, 0);
        s.battlefield[static_cast<std::size_t>(e)].equipped_to = 101;
        CHECK_MESSAGE(Has(s, a, CardParams::kEvTrample), eq);
        s.battlefield[static_cast<std::size_t>(e)].equipped_to = 0;
        CHECK_FALSE_MESSAGE(Has(s, a, CardParams::kEvTrample), eq);
    }
}

TEST_CASE("evasion: lords -- 'other creatures you control' trample, typed grants, self-inclusive Sliver flying, Iroas menace")
{
    {
        GameState s = EvFresh();
        const int ny = EvReal(s, "Nylea, God of the Hunt", 301, 0);   // devotion short: not a creature, grant still on
        const int a = EvBody(s, "ours", 2, 2, 101, 0);
        const int o = EvBody(s, "theirs", 2, 2, 201, 1);
        CHECK(Has(s, a, CardParams::kEvTrample));
        CHECK_FALSE(Has(s, o, CardParams::kEvTrample));                 // "you control"
        CHECK_FALSE(Has(s, ny, CardParams::kEvTrample));                // "other"
    }
    {
        GameState s = EvFresh();
        const int sov = EvReal(s, "Sunrise Sovereign", 301, 0);
        const int giant = EvBody(s, "giant", 3, 3, 101, 0, {}, { "Giant" });
        const int elf = EvBody(s, "elf", 1, 1, 102, 0, {}, { "Elf" });
        CHECK(Has(s, giant, CardParams::kEvTrample));
        CHECK_FALSE(Has(s, elf, CardParams::kEvTrample));
        CHECK_FALSE(Has(s, sov, CardParams::kEvTrample));
    }
    {
        GameState s = EvFresh();
        const int gal = EvReal(s, "Galerider Sliver", 301, 0);
        const int cs = EvReal(s, "Cloudshredder Sliver", 302, 0);
        const int sl = EvBody(s, "sliver", 2, 2, 101, 0, {}, { "Sliver" });
        const int g = EvBody(s, "ground", 3, 3, 201, 1);
        CHECK(ctrlblock::HasFlying(EvAt(s, sl), s));
        CHECK(ctrlblock::HasFlying(EvAt(s, gal), s));
        CHECK(ctrlblock::HasFlying(EvAt(s, cs), s));
        CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, g), EvAt(s, sl)));
    }
    {
        GameState s = EvFresh();
        EvReal(s, "Iroas, God of Victory", 301, 0);
        const int a = EvBody(s, "ours", 3, 3, 101, 0);
        EvBody(s, "b1", 1, 1, 201, 1);
        EvBody(s, "b2", 1, 1, 202, 1);
        CHECK(ctrlblock::HasMenace(EvAt(s, a), s));
        CHECK_FALSE(Legal(s, { a }, { { 201 } }));
        CHECK(Legal(s, { a }, { { 201, 202 } }));
    }
}

TEST_CASE("evasion: landwalk lords (Lord of Atlantis = Master of the Pearl Trident islandwalk, Goblin King mountainwalk)")
{
    for (const char* lord : { "Lord of Atlantis", "Master of the Pearl Trident" })
    {
        GameState s = EvFresh();
        EvReal(s, lord, 301, 0);
        const int m = EvBody(s, "merfolk", 2, 2, 101, 0, {}, { "Merfolk" });
        const int b = EvBody(s, "blocker", 2, 2, 201, 1);
        CHECK_MESSAGE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, m)), lord);   // no Island on their side
        EvReal(s, "Island", 401, 1);
        CHECK_FALSE_MESSAGE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, m)), lord);
    }
    GameState s = EvFresh();
    EvReal(s, "Goblin King", 301, 0);
    const int g = EvBody(s, "goblin", 1, 1, 101, 0, {}, { "Goblin" });
    const int b = EvBody(s, "blocker", 2, 2, 201, 1);
    EvReal(s, "Forest", 401, 1);
    CHECK(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, g)));
    EvReal(s, "Mountain", 402, 1);
    CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, g)));
}

TEST_CASE("evasion: Serpent of Yawning Depths -- its types can be blocked only by Krakens, Leviathans, Octopuses, Serpents")
{
    GameState s = EvFresh();
    const int sp = EvReal(s, "Serpent of Yawning Depths", 301, 0);
    const int kr = EvBody(s, "kraken", 5, 5, 101, 0, {}, { "Kraken" });
    const int fish = EvBody(s, "fish", 2, 2, 102, 0, {}, { "Fish" });
    const int plain = EvBody(s, "plain blocker", 3, 3, 201, 1);
    const int oct = EvBody(s, "octopus blocker", 3, 3, 202, 1, {}, { "Octopus" });
    CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, plain), EvAt(s, kr)));
    CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, plain), EvAt(s, sp)));   // the Serpent itself is a Serpent
    CHECK(ctrlblock::CanBlock(s, EvAt(s, oct), EvAt(s, kr)));
    CHECK(ctrlblock::CanBlock(s, EvAt(s, plain), EvAt(s, fish)));
}

TEST_CASE("evasion: a creature's own static evasion (Hunted Phantasm, Questing Beast, Den Protector, Primordial Hydra, Serra Ascendant)")
{
    {
        GameState s = EvFresh();
        const int h = EvReal(s, "Hunted Phantasm", 101, 0);
        const int b = EvBody(s, "blocker", 5, 5, 201, 1, { Keyword::Flying, Keyword::Reach });
        CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, h)));
    }
    for (const char* name : { "Questing Beast", "Brushfire Elemental" })
    {
        GameState s = EvFresh();
        const int q = EvReal(s, name, 101, 0);
        const int p2 = EvBody(s, "2-power", 2, 6, 201, 1);
        const int p3 = EvBody(s, "3-power", 3, 1, 202, 1);
        CHECK_FALSE_MESSAGE(ctrlblock::CanBlock(s, EvAt(s, p2), EvAt(s, q)), name);
        CHECK_MESSAGE(ctrlblock::CanBlock(s, EvAt(s, p3), EvAt(s, q)), name);
    }
    {
        GameState s = EvFresh();
        const int d = EvReal(s, "Den Protector", 101, 0);   // 2/1
        const int p1 = EvBody(s, "1-power", 1, 6, 201, 1);
        const int p2 = EvBody(s, "2-power", 2, 1, 202, 1);
        CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, p1), EvAt(s, d)));
        CHECK(ctrlblock::CanBlock(s, EvAt(s, p2), EvAt(s, d)));
        // The face-down 2/2 has no abilities.
        const CardDefinition* fd = CardDatabase::Instance().Lookup("Den Protector (Face-down)");
        REQUIRE(fd != nullptr);
        s.battlefield[static_cast<std::size_t>(d)].card = fd->card;
        s.battlefield[static_cast<std::size_t>(d)].card.m_number = 101;
        CHECK(ctrlblock::CanBlock(s, EvAt(s, p1), EvAt(s, d)));
    }
    {
        GameState s = EvFresh();
        const int h = EvReal(s, "Primordial Hydra", 101, 0);
        s.battlefield[static_cast<std::size_t>(h)].counters.Add(Counter{ Counter::Type::PlusOnePlusOne, 9 });
        CHECK_FALSE(Has(s, h, CardParams::kEvTrample));
        s.battlefield[static_cast<std::size_t>(h)].counters.Add(Counter{ Counter::Type::PlusOnePlusOne, 1 });
        CHECK(Has(s, h, CardParams::kEvTrample));
    }
    {
        GameState s = EvFresh();
        const int a = EvReal(s, "Serra Ascendant", 101, 0);
        s.players[0].life = 29;
        CHECK_FALSE(ctrlblock::HasFlying(EvAt(s, a), s));
        s.players[0].life = 30;
        CHECK(ctrlblock::HasFlying(EvAt(s, a), s));
    }
}

TEST_CASE("evasion: until-EOT grants are written ONLY in a control replay (GrantTempEvasion; goldfish byte-identical)")
{
    {
        GameState s = EvFresh(0);
        const int a = EvBody(s, "a", 2, 2, 101, 0);
        GrantTempEvasion(s, s.battlefield[static_cast<std::size_t>(a)], CardParams::kEvTrample | CardParams::kEvUnblockable);
        CHECK(EvAt(s, a).temp_evasion == 0);
        ResolveCastTriggerTeamPump(s, 0, 2, 2, "Decimator of the Provinces", CardParams::kEvTrample);
        CHECK(EvAt(s, a).temp_evasion == 0);
        CHECK(EvAt(s, a).temp_power_bonus == 2);
    }
    {
        // Policy::None (bodies out, never blocking): the grant is inert as in goldfish, so it is not written either.
        GameState n = EvFresh();
        const int a = EvBody(n, "a", 2, 2, 101, 0);
        ResolveCastTriggerTeamPump(n, 0, 2, 2, "Decimator of the Provinces", CardParams::kEvTrample);
        CHECK(EvAt(n, a).temp_evasion == 0);
    }
    // A blocking policy WITH a possible blocker (a defender creature): the grants are written.
    GameState s = EvFresh(1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule));
    const int a = EvBody(s, "a", 2, 2, 101, 0);
    const int b = EvBody(s, "b", 2, 2, 102, 0);
    EvBody(s, "blocker", 1, 1, 201, 1);
    ResolveCastTriggerTeamPump(s, 0, 2, 2, "Decimator of the Provinces", CardParams::kEvTrample);   // Decimator
    CHECK(Has(s, a, CardParams::kEvTrample));
    CHECK(Has(s, b, CardParams::kEvTrample));
    // Raggadragga's +7/+7 and trample on one target.
    GameState r = EvFresh(1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule));
    const int t = EvBody(r, "t", 1, 1, 101, 0);
    const int o = EvBody(r, "other", 1, 1, 102, 0);
    EvBody(r, "blocker", 1, 1, 201, 1);
    ResolveUntapPumpTarget(r, 0, "Raggadragga, Goreguts Boss", 101, 7, 7, CardParams::kEvTrample);
    CHECK(Has(r, t, CardParams::kEvTrample));
    CHECK_FALSE(Has(r, o, CardParams::kEvTrample));
    // A temp grant never gives anything but the four until-EOT kinds.
    GrantTempEvasion(r, r.battlefield[static_cast<std::size_t>(o)], CardParams::kEvIslandwalk | CardParams::kEvMenace);
    CHECK(EvAt(r, o).temp_evasion == CardParams::kEvMenace);
}

TEST_CASE("evasion: an until-EOT 'can't be blocked' (Merfolk Sovereign's activation) is unblockable, and trample counts in damage")
{
    GameState s = EvFresh();
    const int a = EvBody(s, "pumped", 4, 4, 101, 0);
    const int b = EvBody(s, "blocker", 1, 1, 201, 1);
    CHECK(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, a)));
    s.battlefield[static_cast<std::size_t>(a)].temp_evasion = CardParams::kEvUnblockable;
    CHECK_FALSE(ctrlblock::CanBlock(s, EvAt(s, b), EvAt(s, a)));
    s.battlefield[static_cast<std::size_t>(a)].temp_evasion = CardParams::kEvTrample;
    const int life = s.players[1].life;
    EvCombat(s, { a }, { { 201 } });
    CHECK(s.players[1].life == life - 3);
}

TEST_CASE("evasion: Hornet Queen's Insect tokens fly and have deathtouch (etb_created_token_keywords)")
{
    GameState s = EvFresh();
    const int q = EvReal(s, "Hornet Queen", 101, 0);
    FireOwnEtbTriggers(s, 0, q, std::string(), -1);
    int insects = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (!p.is_token) { continue; }
        ++insects;
        CHECK(p.card.HasKeyword(Keyword::Flying));
        CHECK(p.card.HasKeyword(Keyword::Deathtouch));
    }
    CHECK(insects == 4);
}

TEST_CASE("evasion: Merfolk Turns' 'the opponent never blocks' prunes hold unless the opponent blocks")
{
    // 0 = goldfish, 1 = Policy::None (bodies out, never blocking: the premise holds), 2 = Policy::Rule with a defender
    // creature (a possible blocker: the premise is false), 3 = Policy::Rule with NO possible blocker (the premise
    // holds again: CtrlBlockerPossible).
    for (int mode : { 0, 1, 2, 3 })
    {
        GameState s = EvFresh(static_cast<std::uint8_t>(mode == 3 ? 2 : mode));
        const int passage = EvReal(s, "Rogue's Passage", 301, 0);
        const int m = EvBody(s, "merfolk", 2, 2, 101, 0, {}, { "Merfolk" });
        if (mode == 2) { EvBody(s, "blocker", 1, 1, 201, 1); }
        MerfolkTurnsProvider prov;
        std::vector<int> targets{ m };
        prov.TapTargetPumpTargets(s, EvAt(s, passage), true, targets);
        if (mode != 2) { CHECK(targets.empty()); }
        else           { CHECK(targets.size() == 1); }
    }
}

TEST_CASE("evasion: no possible blocker this turn keeps the 'never blocks' folds under a blocking policy (BlockerPossibleThisTurn)")
{
    const std::uint8_t rule = 1 + static_cast<std::uint8_t>(ctrlblock::Policy::Rule);
    {
        // The Forest deck is stamped: it holds no card that can give the opponent a creature.
        GameState s = EvFresh(rule);
        CHECK_FALSE(static_cast<bool>(s.deck_may_gift_creature));
        CHECK_FALSE(ctrlblock::BlockerPossibleThisTurn(s));
        CHECK_FALSE(CtrlBlockerPossible(s));
        // The grant is not written: nothing can read it before cleanup.
        const int a = EvBody(s, "a", 2, 2, 101, 0);
        GrantTempEvasion(s, s.battlefield[static_cast<std::size_t>(a)], CardParams::kEvUnblockable);
        CHECK(EvAt(s, a).temp_evasion == 0);
        // A goldfish spawn never blocks; a land of the defender is no blocker either.
        Permanent spawn;
        spawn.card.m_name = "1/1 Creature";
        spawn.card.RehashName();
        spawn.card.AddType(CardType::Creature);
        spawn.card.m_power = 1;
        spawn.card.m_toughness = 1;
        spawn.card.m_number = GameState::kFirstOppSpawnNumber;
        spawn.controller_index = 1;
        spawn.owner_index = 1;
        spawn.def_absent = true;
        s.battlefield.push_back(spawn);
        EvReal(s, "Forest", 401, 1);
        CHECK_FALSE(ctrlblock::BlockerPossibleThisTurn(s));
        // Our own creatures are not the defender's.
        EvBody(s, "ours", 3, 3, 102, 0);
        CHECK_FALSE(ctrlblock::BlockerPossibleThisTurn(s));
    }
    {
        // A defender creature, TAPPED: still a possible blocker (something could untap it: Merrow Reejerey).
        GameState s = EvFresh(rule);
        const int b = EvBody(s, "tapped body", 1, 1, 201, 1);
        s.battlefield[static_cast<std::size_t>(b)].tapped = true;
        CHECK(ctrlblock::BlockerPossibleThisTurn(s));
        CHECK(CtrlBlockerPossible(s));
    }
    {
        // A non-land, non-creature permanent of the defender: treated as one that could become a creature.
        GameState s = EvFresh(rule);
        EvReal(s, "Rogue's Passage", 402, 1);   // a land: no
        CHECK_FALSE(ctrlblock::BlockerPossibleThisTurn(s));
        EvReal(s, "Deeproot Pilgrimage", 403, 1);   // an enchantment: yes
        CHECK(ctrlblock::BlockerPossibleThisTurn(s));
    }
    {
        // A defender card exiled until a source of ours leaves comes back mid-turn the moment it does.
        GameState s = EvFresh(rule);
        Card c;
        c.m_name = "EV exiled body";
        c.RehashName();
        c.AddType(CardType::Creature);
        c.m_power = 2;
        c.m_toughness = 2;
        c.m_number = 450;
        c.m_staged_expiry = kExileUntilLeavesBase - (2 * 101 + 1);   // source 101, owner 1 (the defender)
        s.exile.push_back(c);
        CHECK(CardIsExileUntilLeaves(c));
        CHECK(ExileUntilLeavesOwner(c) == 1);
        CHECK(ctrlblock::BlockerPossibleThisTurn(s));
        s.exile.back().m_staged_expiry = kExileUntilLeavesBase - (2 * 101 + 0);   // ours: returns to us
        CHECK_FALSE(ctrlblock::BlockerPossibleThisTurn(s));
    }
    {
        // An unstamped state (default true) and a deck that CAN give the opponent a creature keep the premise false.
        GameState s = EvFresh(rule);
        s.deck_may_gift_creature = true;
        CHECK(ctrlblock::BlockerPossibleThisTurn(s));
        for (const char* gifter : { "Forbidden Orchard", "Hunted Phantasm", "Varchild's War-Riders",
                                    "Skyclave Apparition", "Pharika, God of Affliction" })
        {
            Decklist deck;
            const CardDefinition* forest = CardDatabase::Instance().Lookup("Forest");
            const CardDefinition* g = CardDatabase::Instance().Lookup(gifter);
            REQUIRE_MESSAGE(g != nullptr, gifter);
            for (int i = 0; i < 39; ++i) { deck.mainboard.push_back(forest->card); }
            deck.sideboard.push_back(g->card);   // a sideboard card counts (a wish reaches it)
            GameState t = GoldFishRunner::SetupGame(deck, 8, 0);
            CHECK_MESSAGE(static_cast<bool>(t.deck_may_gift_creature), gifter);
        }
    }
    {
        // Merfolk Sovereign's same-plan fold: a held Merfolk is folded away only while no blocker is possible.
        for (bool blocker : { false, true })
        {
            GameState s = EvFresh(rule);
            const int sov = EvReal(s, "Merfolk Sovereign", 301, 0);
            if (blocker) { EvBody(s, "blocker", 1, 1, 201, 1); }
            MerfolkTurnsProvider prov;
            std::vector<int> hand_targets{ 0 };
            prov.TapTargetPumpSamePlanTargets(s, EvAt(s, sov), true, hand_targets);
            CHECK(hand_targets.empty() == !blocker);
        }
    }
}
