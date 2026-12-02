// Cavern of Souls' CHOSEN creature type (colored_creature_chosen_type, Clerics 2026-12-02).
//
// "As this land enters, choose a creature type. ... Spend this mana only to cast a creature spell of the chosen
// type." Every earlier Cavern deck was mono-tribal, so the type was folded to "any creature". Clerics breaks it:
// Heliod, Sun-Crowned is a God, so a Cavern naming Cleric may not pay Heliod's {W}. These cases pin:
//   1. the type is chosen at the land drop and at the put path (the provider's pick: the deck's dominant type);
//   2. the IDENTITY FOLD: a deck whose every creature card carries the type stores nothing (byte-identity);
//   3. the executor's payer, the rollout's payer and the batch prepay refuse Cavern colour for an off-type creature,
//      and still use it for an on-type one;
//   4. human play's `creature_type` menu (offered only when some type is not an identity) and its pick;
//   5. Merfolk Turns: Cavern naming Merfolk cannot pay Seahunter's {U} (a Human Mercenary).
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/LandPlay.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/GameLogger.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"

#include "mtg_test_seam.h"

#include <string>
#include <vector>

namespace
{

void EnsureCardsCv()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefCv(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

int g_ncv = 31000;

// A library of the named creature cards (the deck the type choice reads), plus `extra` copies of each extra card.
GameState BoardCv(const std::vector<std::string>& library)
{
    EnsureCardsCv();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    for (const std::string& n : library)
    {
        Card c = DefCv(n).card;
        c.m_number = g_ncv++;
        s.players[0].library.push_back(c);
    }
    return s;
}

// The Clerics creature mix: Cleric is the dominant type (Voice of the Blessed is a Spirit Cleric, Soul Warden a
// Human Cleric), Heliod the one God.
GameState ClericsBoard()
{
    return BoardCv({ "Soul Warden", "Soul Warden", "Soul Warden", "Voice of the Blessed", "Voice of the Blessed",
                     "Voice of the Blessed", "Speaker of the Heavens", "Heliod, Sun-Crowned" });
}

int PutCv(GameState& s, const std::string& name, bool tapped = false)
{
    Permanent p;
    p.card              = DefCv(name).card;
    p.card.m_number     = g_ncv++;
    p.controller_index  = 0;
    p.owner_index       = 0;
    p.tapped            = tapped;
    s.battlefield.push_back(p);
    return p.card.m_number;
}

int HandCv(GameState& s, const std::string& name)
{
    Card c = DefCv(name).card;
    c.m_number = g_ncv++;
    s.players[0].hand.push_back(c);
    return c.m_number;
}

const Permanent* ByNumCv(const GameState& s, int num)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == num) { return &p; } }
    return nullptr;
}

// Land-drop the Cavern from hand (the real LandPlay path both worlds share); returns its card number.
int DropCavern(GameState& s)
{
    const int num = HandCv(s, "Cavern of Souls");
    std::size_t idx = 0;
    for (std::size_t i = 0; i < s.players[0].hand.size(); ++i) { if (s.players[0].hand[i].m_number == num) { idx = i; } }
    REQUIRE(PlayLandFromHand(s, idx, DefCv("Cavern of Souls"), LandPlayOptions{}));
    REQUIRE(ByNumCv(s, num) != nullptr);
    return num;
}

uint16_t Sub(const char* n) { return SubtypeRegistry::Instance().Id(n); }

struct PayCv { bool ok = false; GameState after; };
PayCv ExecPayCv(const GameState& board, const std::string& spell)
{
    const CardDefinition& d = DefCv(spell);
    SpellSubtypePayScope scope(&d.card);
    PayCv r; r.after = board;
    AIEngine eng;
    ManaPool avail = AvailableManaPool(r.after);
    r.ok = MtgTestSeam::TapForCost(eng, r.after, d.card.m_mana_cost, avail, d.card.IsCreature());
    return r;
}
PayCv RollPayCv(const GameState& board, const std::string& spell)
{
    const CardDefinition& d = DefCv(spell);
    SpellSubtypePayScope scope(&d.card);
    PayCv r; r.after = board;
    r.ok = TapForCostDirect(r.after, d.card.m_mana_cost, d.card.IsCreature());
    return r;
}

std::vector<Action> HandCastsCv(const GameState& s, const std::vector<std::string>& names)
{
    std::vector<Action> acts;
    for (const std::string& n : names)
    {
        const CardDefinition& d = DefCv(n);
        Action a;
        a.kind = Action::Kind::CastFromHand;
        a.card_name = d.card.m_name;
        a.def = &d;
        a.cost = d.card.m_mana_cost;
        for (int i = 0; i < static_cast<int>(s.players[0].hand.size()); ++i)
        { if (s.players[0].hand[static_cast<std::size_t>(i)].m_name == d.card.m_name) { a.hand_index = i; break; } }
        acts.push_back(a);
    }
    return acts;
}

// RAII: install a human creature-type chooser that records its menu and answers `pick_name` (or the default).
struct TypeChooserCv
{
    CreatureTypeChooser fn;
    CreatureTypeChooser* saved;
    std::vector<std::string> menu;
    int dflt = -2;
    int calls = 0;
    explicit TypeChooserCv(std::string pick_name)
        : saved(g_play_creature_type_chooser)
    {
        fn = [this, pick_name](const GameState&, int, const std::string&, const std::vector<std::string>& m, int d)
        {
            ++calls; menu = m; dflt = d;
            for (std::size_t k = 0; k < m.size(); ++k) { if (m[k] == pick_name) { return static_cast<int>(k); } }
            return d;
        };
        g_play_creature_type_chooser = &fn;
    }
    ~TypeChooserCv() { g_play_creature_type_chooser = saved; }
};

}   // namespace

TEST_CASE("Cavern of Souls (Clerics): the land drop names the deck's dominant type, Cleric")
{
    GameState s = ClericsBoard();
    const int cav = DropCavern(s);
    CHECK(ByNumCv(s, cav)->chosen_subtype_id == Sub("Cleric"));
    CHECK(DominantCreatureSubtypeId(s, 0) == Sub("Cleric"));
}

TEST_CASE("Cavern of Souls (Clerics): the put path (EnterLand) makes the same choice")
{
    GameState s = ClericsBoard();
    const int num = g_ncv++;
    EnterLand(s, DefCv("Cavern of Souls"), num);
    const Permanent* p = ByNumCv(s, num);
    REQUIRE(p != nullptr);
    CHECK(p->chosen_subtype_id == Sub("Cleric"));
}

TEST_CASE("Cavern of Souls: IDENTITY FOLD -- every creature card carries the type, nothing is stored")
{
    // A Slivers-shaped deck: every creature is a Sliver. Naming Sliver is "any creature" exactly.
    GameState s = BoardCv({ "Sinew Sliver", "Sinew Sliver", "Muscle Sliver", "Muscle Sliver" });
    const int cav = DropCavern(s);
    CHECK(ByNumCv(s, cav)->chosen_subtype_id == SubtypeRegistry::kNone);
    const int num = g_ncv++;
    EnterLand(s, DefCv("Cavern of Souls"), num);
    CHECK(ByNumCv(s, num)->chosen_subtype_id == SubtypeRegistry::kNone);
    // A sideboard creature outside the type breaks the identity (a wish reaches it).
    GameState t = BoardCv({ "Sinew Sliver", "Muscle Sliver" });
    Card sb = DefCv("Soul Warden").card; sb.m_number = g_ncv++;
    t.players[0].sideboard.push_back(sb);
    const int cav_t = DropCavern(t);
    CHECK(ByNumCv(t, cav_t)->chosen_subtype_id == Sub("Sliver"));
}

TEST_CASE("Cavern of Souls (Clerics): its colour pays a Cleric, never Heliod (a God) -- executor and rollout")
{
    GameState s = ClericsBoard();
    PutCv(s, "Island"); PutCv(s, "Island");
    const int cav = DropCavern(s);
    REQUIRE(ByNumCv(s, cav)->chosen_subtype_id == Sub("Cleric"));
    // Heliod {2}{W}: the only white source is the Cavern, whose colour may not pay a God.
    CHECK_FALSE(ExecPayCv(s, "Heliod, Sun-Crowned").ok);
    CHECK_FALSE(RollPayCv(s, "Heliod, Sun-Crowned").ok);
    // Soul Warden {W}, a Human Cleric: payable off the Cavern in both worlds.
    const PayCv ew = ExecPayCv(s, "Soul Warden");
    const PayCv rw = RollPayCv(s, "Soul Warden");
    CHECK(ew.ok);
    CHECK(rw.ok);
    CHECK(ByNumCv(ew.after, cav)->tapped);
    CHECK(ByNumCv(rw.after, cav)->tapped);
    // The {C} mode still pays Heliod's generic: Plains + Island + Cavern({C}).
    GameState u = ClericsBoard();
    PutCv(u, "Plains"); PutCv(u, "Island");
    DropCavern(u);
    CHECK(ExecPayCv(u, "Heliod, Sun-Crowned").ok);
    CHECK(RollPayCv(u, "Heliod, Sun-Crowned").ok);
}

TEST_CASE("Cavern of Souls (Clerics): the whole-turn batch prepay declines a batch with an off-type creature")
{
    GameState s = ClericsBoard();
    PutCv(s, "Plains"); PutCv(s, "Island"); PutCv(s, "Island");
    const int cav = DropCavern(s);
    HandCv(s, "Soul Warden"); HandCv(s, "Heliod, Sun-Crowned");
    const std::vector<Action> acts = HandCastsCv(s, { "Soul Warden", "Heliod, Sun-Crowned" });
    GameState t = s;
    CHECK_FALSE(TurnSolver::BatchPrepayMainCasts(t, acts));
    CHECK_FALSE(ByNumCv(t, cav)->tapped);
    CHECK(t.floating_mana.Total() == 0);
    CHECK(t.floating_creature_mana.Total() == 0);
    // The same batch with an UNTYPED Cavern (the old model) is jointly payable -- the decline is the type's.
    GameState u = s;
    for (Permanent& p : u.battlefield) { if (p.card.m_number == cav) { p.chosen_subtype_id = SubtypeRegistry::kNone; } }
    CHECK(TurnSolver::BatchPrepayMainCasts(u, acts));
}

TEST_CASE("Cavern of Souls (Clerics): human play offers the deck's types; naming God pays Heliod, not Warden")
{
    GameState s = ClericsBoard();
    PutCv(s, "Island"); PutCv(s, "Island");
    int cav = 0;
    {
        TypeChooserCv ch("God");
        cav = DropCavern(s);
        CHECK(ch.calls == 1);
        REQUIRE(!ch.menu.empty());
        CHECK(ch.menu[static_cast<std::size_t>(ch.dflt)] == "Cleric");   // the provider's pick is the default
        bool has_god = false;
        for (const std::string& m : ch.menu) { has_god = has_god || m == "God"; }
        CHECK(has_god);
    }
    REQUIRE(ByNumCv(s, cav)->chosen_subtype_id == Sub("God"));
    CHECK(ExecPayCv(s, "Heliod, Sun-Crowned").ok);
    CHECK(RollPayCv(s, "Heliod, Sun-Crowned").ok);
    CHECK_FALSE(ExecPayCv(s, "Soul Warden").ok);
    CHECK_FALSE(RollPayCv(s, "Soul Warden").ok);
}

TEST_CASE("Cavern of Souls: a mono-tribal deck is not asked (every listed type is an identity)")
{
    GameState s = BoardCv({ "Sinew Sliver", "Muscle Sliver" });
    TypeChooserCv ch("Sliver");
    const int cav = DropCavern(s);
    CHECK(ch.calls == 0);
    CHECK(ByNumCv(s, cav)->chosen_subtype_id == SubtypeRegistry::kNone);
}

TEST_CASE("Cavern of Souls: --legacy-cavern-type replays the old any-creature model (no type, no prompt)")
{
    GameState s = ClericsBoard();
    PutCv(s, "Island"); PutCv(s, "Island");
    const bool saved = g_play_legacy_cavern_type;
    g_play_legacy_cavern_type = true;
    int cav = 0;
    {
        TypeChooserCv ch("God");
        cav = DropCavern(s);
        CHECK(ch.calls == 0);
    }
    g_play_legacy_cavern_type = saved;
    CHECK(ByNumCv(s, cav)->chosen_subtype_id == SubtypeRegistry::kNone);
    CHECK(ExecPayCv(s, "Heliod, Sun-Crowned").ok);   // the historical (unfaithful) answer
}

TEST_CASE("Cavern of Souls (Merfolk Turns): naming Merfolk cannot pay Seahunter's {U} (a Human Mercenary)")
{
    GameState s = BoardCv({ "Merfolk Sovereign", "Merfolk Sovereign", "Silvergill Douser", "Seahunter" });
    PutCv(s, "Island"); PutCv(s, "Plains"); PutCv(s, "Plains");
    const int cav = DropCavern(s);
    REQUIRE(ByNumCv(s, cav)->chosen_subtype_id == Sub("Merfolk"));
    // Seahunter {2}{U}{U}: one Island, so the second {U} could only be the Cavern's -- refused.
    CHECK_FALSE(ExecPayCv(s, "Seahunter").ok);
    CHECK_FALSE(RollPayCv(s, "Seahunter").ok);
    // Merfolk Sovereign {1}{U}{U}: Island + Cavern({U}) + Plains -- legal.
    CHECK(ExecPayCv(s, "Merfolk Sovereign").ok);
    CHECK(RollPayCv(s, "Merfolk Sovereign").ok);
}
