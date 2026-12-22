// The USER's Q4 / Q5 rulings (2026-12-22) on the duel threat order (docs/design/duel-open-questions-2026-12-22.md
// "Answered"; docs/design/duel-threat-tiers-draft.md "Q4 amendments"):
//   Q4 (E1A): the Parallax Wave VALUE against the remover, Opalescence always first while the Wave + Opalescence combo
//            is live (Sink into Stupor included), the temporary-answer order; the new consumers (Ulamog's cast
//            triggers, the Sink response menu).
//   Q5 (LANDHATE_NEED): land-hate ordered by the victim's colour NEED as the attacker sees it (ColourNeedView), MER4's
//            rule the tie-break.
// Every test pins its levers.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/HeuristicArm.h"
#include "ai/duel/DuelBase.h"
#include "ai/duel/DuelProviders.h"
#include "ai/duel/EnchantedEveningDuel.h"
#include "ai/duel/MerfolkDuel.h"
#include "cards/CardDatabase.h"
#include "core/GameSetup.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <string>
#include <vector>

namespace
{
const CardDefinition& QDef(const std::string& name)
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

// A permanent of `controller`; `proj` = a projection in the other side's state ("<name> (opp)", no definition).
int QPut(GameState& s, const std::string& name, int number, int controller, bool proj = false)
{
    Permanent p;
    p.card = QDef(name).card;
    p.card.m_number = number;
    if (proj)
    {
        p.card.m_name = name + " (opp)";
        p.card.RehashName();
        p.def_absent = true;
    }
    p.controller_index = p.owner_index = controller;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}

GameState QBoard()
{
    GameState s;
    s.active_player_index = 0;
    s.turn_number = 5;
    s.phase = Phase::PreCombatMain;
    s.step = Step::MainPhase;
    s.players[0].life = gamesetup::StartingLife();
    s.players[1].life = gamesetup::StartingLife();
    return s;
}

const Decklist& QDeck(const std::string& path)
{
    static std::deque<std::pair<std::string, Decklist>> cache;
    for (const auto& e : cache) { if (e.first == path) { return e.second; } }
    QDef("Island");
    cache.emplace_back(path, DeckLoader::LoadFromFile(ResolveHeuristicDefaultsPath(path)));
    return cache.back().second;
}
const char* const kEE = "decks/Enchanted Evening/Enchanted Evening.cod";
const char* const kMer = "decks/Merfolk/Merfolk.cod";
const char* const kSto = "decks/Stompy Surprise/Stompy Surprise.cod";
const char* const kCyc = "decks/Unpredictable Cyclone/Unpredictable Cyclone.cod";
const char* const kBurn = "decks/Midrange Burn/Midrange Burn.cod";

const DecisionProvider& DuelOf(const char* self, const char* opp)
{
    const Decklist& a = QDeck(self);
    const Decklist& b = QDeck(opp);
    return duelprov::SelectDuelProvider(DetectDecisionProvider(a), b, DetectDecisionProvider(b));
}

struct Lever
{
    heurarm::Slot slot;
    std::int8_t saved;
    Lever(heurarm::Slot s, bool on) : slot(s), saved(heurarm::t_arm[s]) { heurarm::t_arm[s] = on ? 1 : 0; }
    ~Lever() { heurarm::t_arm[slot] = saved; }
};

int Num(const GameState& s, int idx) { return s.battlefield[static_cast<std::size_t>(idx)].card.m_number; }

// The remover (player 0)'s library = its printed mainboard minus the named cards (its board / hand), in deck order.
void FillLibrary(GameState& s, const char* deck)
{
    int n = 500000;
    for (const Card& c : QDeck(deck).mainboard)
    {
        Card k = c;
        k.m_number = ++n;
        s.players[0].library.push_back(k);
    }
}

// A card of the remover's (owner 0) exiled with the Wave `wave_number` (the linked exile, CR 607.2a).
void HoldWithWave(GameState& s, const std::string& name, int number, int wave_number)
{
    Card c = QDef(name).card;
    c.m_number = number;
    c.m_staged_expiry = kExileUntilLeavesBase - (2 * wave_number + 0);
    s.exile.push_back(c);
}

constexpr int T = DecisionProvider::kThreatTierStep;

// The Wave's tier (from the remover's view) and EE's, as the remover `rem` (player 0) reads them.
struct WaveVsEe { int wave; int ench; int value; };
WaveVsEe Read(const GameState& s, int wave, int ench, const DecisionProvider& rem)
{
    const EnchantedEveningDuel ee{ duelprov::OpponentProfile{} };
    ThreatCtx ctx;
    ctx.remover = &rem;
    return { ee.ThreatTier(s, wave, ctx), ee.ThreatTier(s, ench, ctx),
             EnchantedEveningDuel::WaveThreatValue(s, wave, ctx) };
}
}  // namespace

TEST_CASE("Q4 (b): Opalescence is the always-first target while the Wave + Opalescence combo is live")
{
    Lever e1(heurarm::DUEL_THREAT_ORDER, true);
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    const EnchantedEveningDuel ee{ duelprov::OpponentProfile{} };
    GameState s = QBoard();   // Merfolk's state: EE's permanents are player 1 projections
    const int opal = QPut(s, "Opalescence", 900001, 1, true);
    const int ench = QPut(s, "Enchanted Evening", 900002, 1, true);
    const int wave = QPut(s, "Parallax Wave", 900003, 1, true);
    const int grove = QPut(s, "Sterling Grove", 900004, 1, true);
    s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 2;
    HoldWithWave(s, "Lord of Atlantis", 700001, 900003);
    ThreatCtx perm, temp;
    temp.temporary = true;
    CHECK(ee.ThreatTier(s, opal, perm) == 5 * T);
    CHECK(ee.ThreatTier(s, opal, temp) == 5 * T);   // "This applies to the Sink into Stupor case as well."
    for (int other : { ench, wave, grove })
    {
        CHECK(ee.ThreatTier(s, other, perm) < 5 * T);
        CHECK(ee.ThreatTier(s, other, temp) < 5 * T);   // above even the Wave holding the remover's lord (c)
    }
    // A Wave with no fade counter cannot flicker anything: the combo is not live.
    s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 0;
    CHECK(ee.ThreatTier(s, opal, perm) == 3 * T + 50);
    // Pre-Q4 (the A/B control): no always-first class.
    s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 2;
    Lever pre(heurarm::DUEL_THREAT_E1A, false);
    CHECK(ee.ThreatTier(s, opal, perm) == 3 * T + 50);
}

TEST_CASE("Q4 (c): the temporary-answer order (a bounce), where (b) does not override it")
{
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    const EnchantedEveningDuel ee{ duelprov::OpponentProfile{} };
    ThreatCtx temp;
    temp.temporary = true;
    GameState s = QBoard();
    const int opal = QPut(s, "Opalescence", 900001, 1, true);
    const int pres = QPut(s, "Enchantress's Presence", 900002, 1, true);
    const int oring = QPut(s, "Oblivion Ring", 900003, 1, true);
    QPut(s, "Sterling Grove", 900004, 1, true);
    QPut(s, "Sterling Grove", 900005, 1, true);
    HoldWithWave(s, "Merfolk Mistbinder", 700001, 900003);   // the O-Ring holds the remover's lord
    CHECK(ee.ThreatTier(s, opal, temp) == 2 * T + 10);       // unpaired: below Presence
    CHECK(ee.ThreatTier(s, pres, temp) == 2 * T + 20);
    CHECK(ee.ThreatTier(s, opal, temp) < ee.ThreatTier(s, pres, temp));
    CHECK(ee.ThreatTier(s, oring, temp) >= 4 * T + 50);      // the holder first: the lord comes back for good
    CHECK(ee.ThreatTier(s, opal, ThreatCtx{}) == 3 * T + 30);   // a permanent answer: T1 as before
    const int ench = QPut(s, "Enchanted Evening", 900006, 1, true);
    CHECK(ee.ThreatTier(s, ench, temp) == 3 * T + 45);       // paired with Opalescence: T1 again
    CHECK(ee.ThreatTier(s, opal, temp) == 3 * T + 50);
    s.battlefield.erase(s.battlefield.begin() + opal);
    const int ench2 = static_cast<int>(s.battlefield.size()) - 1;
    CHECK(ee.ThreatTier(s, ench2, temp) == 2 * T + 25);      // unpaired lock piece: T2
}

TEST_CASE("Q4 (a): the Parallax Wave value against each small-set remover (the documented worked cases)")
{
    Lever e1(heurarm::DUEL_THREAT_ORDER, true);
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    auto report = [](const char* name, const WaveVsEe& r)
    { std::printf("[q4-worked] %-34s W=%2d wave=%d ench=%d -> %s\n", name, r.value, r.wave, r.ench,
                  r.wave > r.ench ? "WAVE first" : "Enchanted Evening first"); };
    // Merfolk, a fresh Wave (5 counters), Enchanted Evening without Opalescence; five Merfolk on the board.
    {
        GameState s = QBoard();
        FillLibrary(s, kMer);
        QPut(s, "Lord of Atlantis", 101, 0);
        QPut(s, "Merfolk Mistbinder", 102, 0);
        QPut(s, "Silvergill Adept", 103, 0);
        QPut(s, "Kumena's Speaker", 104, 0);
        QPut(s, "Master of the Pearl Trident", 105, 0);
        const int ench = QPut(s, "Enchanted Evening", 900001, 1, true);
        const int wave = QPut(s, "Parallax Wave", 900002, 1, true);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 5;
        const WaveVsEe r = Read(s, wave, ench, DuelOf(kMer, kEE));
        report("Merfolk M1: 5 merfolk, f=5", r);
        CHECK(r.wave > r.ench);
        // M2: Opalescence joins (no Wave counters spent): Enchanted Evening paired (45); the combo is live, so
        // Opalescence is first and the Wave is valued with the loop (every creature).
        const int opal = QPut(s, "Opalescence", 900003, 1, true);
        const WaveVsEe r2 = Read(s, wave, ench, DuelOf(kMer, kEE));
        report("Merfolk M2: + Opalescence (combo)", r2);
        const EnchantedEveningDuel ee{ duelprov::OpponentProfile{} };
        CHECK(ee.ThreatTier(s, opal, ThreatCtx{}) == 5 * T);
    }
    // Merfolk, a 2-counter Wave already holding two lords; one Adept on the board; Enchanted Evening paired.
    {
        GameState s = QBoard();
        FillLibrary(s, kMer);
        QPut(s, "Silvergill Adept", 103, 0);
        const int ench = QPut(s, "Enchanted Evening", 900001, 1, true);
        const int wave = QPut(s, "Parallax Wave", 900002, 1, true);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 2;
        HoldWithWave(s, "Lord of Atlantis", 700001, 900002);
        HoldWithWave(s, "Master of the Pearl Trident", 700002, 900002);
        const WaveVsEe r = Read(s, wave, ench, DuelOf(kMer, kEE));
        report("Merfolk M3: holds 2 lords, f=2", r);
        CHECK(r.wave > r.ench);
    }
    // Stompy: three mana elves, fresh Wave; then Ghalta joins.
    {
        GameState s = QBoard();
        FillLibrary(s, kSto);
        QPut(s, "Llanowar Elves", 101, 0);
        QPut(s, "Elvish Mystic", 102, 0);
        QPut(s, "Elvish Archdruid", 103, 0);
        const int ench = QPut(s, "Enchanted Evening", 900001, 1, true);
        const int wave = QPut(s, "Parallax Wave", 900002, 1, true);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 5;
        const WaveVsEe r = Read(s, wave, ench, DuelOf(kSto, kEE));
        report("Stompy S1: 3 elves, f=5", r);
        CHECK(r.wave < r.ench);
        QPut(s, "Ghalta, Stampede Tyrant", 104, 0);
        const WaveVsEe r2 = Read(s, wave, ench, DuelOf(kSto, kEE));
        report("Stompy S2: + Ghalta, f=5", r2);
        CHECK(r2.wave > r2.ench);
    }
    // Unpredictable Cyclone: no creatures; then an Emrakul held by a 4-counter Wave.
    {
        GameState s = QBoard();
        FillLibrary(s, kCyc);
        const int ench = QPut(s, "Enchanted Evening", 900001, 1, true);
        const int wave = QPut(s, "Parallax Wave", 900002, 1, true);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 5;
        const WaveVsEe r = Read(s, wave, ench, DuelOf(kCyc, kEE));
        report("Cyclone C1: no creatures, f=5", r);
        CHECK(r.wave < r.ench);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 4;
        HoldWithWave(s, "Emrakul, the Aeons Torn", 700001, 900002);
        const WaveVsEe r2 = Read(s, wave, ench, DuelOf(kCyc, kEE));
        report("Cyclone C2: holds Emrakul, f=4", r2);
        CHECK(r2.wave < r2.ench);
    }
    // Midrange Burn: Swiftspear + Chandra's Incinerator, fresh Wave.
    {
        GameState s = QBoard();
        FillLibrary(s, kBurn);
        QPut(s, "Monastery Swiftspear", 101, 0);
        QPut(s, "Chandra's Incinerator", 102, 0);
        const int ench = QPut(s, "Enchanted Evening", 900001, 1, true);
        const int wave = QPut(s, "Parallax Wave", 900002, 1, true);
        s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 5;
        const WaveVsEe r = Read(s, wave, ench, DuelOf(kBurn, kEE));
        report("Midrange Burn B1: Swiftspear+Incin., f=5", r);
        CHECK(r.wave < r.ench);
    }
}

TEST_CASE("Q4 consumers: Sink into Stupor's searched targets read the tiers as a TEMPORARY answer")
{
    Lever e1(heurarm::DUEL_THREAT_ORDER, true);
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    const DecisionProvider& mer = DuelOf(kMer, kEE);
    GameState s = QBoard();   // Merfolk's state
    const int pres = QPut(s, "Enchantress's Presence", 900001, 1, true);
    const int opal = QPut(s, "Opalescence", 900002, 1, true);
    const int oring = QPut(s, "Oblivion Ring", 900003, 1, true);
    HoldWithWave(s, "Lord of Atlantis", 700001, 900003);
    std::vector<int> t{ pres, opal, oring };
    mer.ThreatOrderTargets(s, 0, t, /*temporary=*/true);
    CHECK(t == std::vector<int>{ oring, pres, opal });   // the holder, Presence, the unpaired Opalescence
    std::vector<int> p{ pres, opal, oring };
    mer.ThreatOrderTargets(s, 0, p, /*temporary=*/false);
    CHECK(p.front() == opal);                            // a permanent answer: Opalescence's T1 leads
}

TEST_CASE("Q4 consumers: the Sink response menu is ordered by the tiers (order only, other options in place)")
{
    Lever e1(heurarm::DUEL_THREAT_ORDER, true);
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    const auto* mer = dynamic_cast<const MerfolkDuel*>(&DuelOf(kMer, kEE));
    REQUIRE(mer != nullptr);
    GameState X = QBoard();   // EE's (the active side's) REAL state: EE is player 0, the responder 1
    const int wave = QPut(X, "Parallax Wave", 11, 0);
    QPut(X, "Enchanted Evening", 12, 0);
    QPut(X, "Opalescence", 13, 0);
    X.battlefield[static_cast<std::size_t>(wave)].fade_counters = 3;
    std::vector<duelresp::Option> out(4);
    out[0].label = "cycle";                                // not a targeted bounce: stays in slot 0
    out[1].label = "sink wave";  out[1].order_target = 11; out[1].order_temporary = true;
    out[2].label = "sink ee";    out[2].order_target = 12; out[2].order_temporary = true;
    out[3].label = "sink opal";  out[3].order_target = 13; out[3].order_temporary = true;
    duelresp::MenuCtx c;
    c.active = &X;
    mer->OrderBounceOptions(c, out);
    REQUIRE(out.size() == 4);
    CHECK(out[0].label == "cycle");
    CHECK(out[1].label == "sink opal");                   // the combo is live: Opalescence first
    {
        Lever pre(heurarm::DUEL_THREAT_E1A, false);
        std::vector<duelresp::Option> o2(out);
        std::swap(o2[1], o2[3]);
        const std::vector<std::string> before{ o2[0].label, o2[1].label, o2[2].label, o2[3].label };
        mer->OrderBounceOptions(c, o2);
        CHECK(std::vector<std::string>{ o2[0].label, o2[1].label, o2[2].label, o2[3].label } == before);
    }
}

TEST_CASE("Q4 consumers: Ulamog's cast-trigger targets put Opalescence first under the amended E1")
{
    Lever e1(heurarm::DUEL_THREAT_ORDER, true);
    const DecisionProvider& cyc = DuelOf(kCyc, kEE);
    GameState s = QBoard();   // Cyclone's state
    const int sprawl = QPut(s, "Utopia Sprawl", 900001, 1, true);
    const int opal = QPut(s, "Opalescence", 900002, 1, true);
    const int wave = QPut(s, "Parallax Wave", 900003, 1, true);
    s.battlefield[static_cast<std::size_t>(wave)].fade_counters = 3;
    QPut(s, "Island", 10, 0);
    std::vector<int> base;
    {
        Lever pre(heurarm::DUEL_THREAT_E1A, false);
        base = { 0, 1, 2, 3 };
        cyc.CastTriggerTargetOrder(s, 0, /*destroy=*/false, base);
        CHECK(base.front() != opal);                       // the base: smallest power first
    }
    Lever a(heurarm::DUEL_THREAT_E1A, true);
    std::vector<int> v{ 0, 1, 2, 3 };
    cyc.CastTriggerTargetOrder(s, 0, false, v);
    REQUIRE(v.size() == 4);
    CHECK(v.front() == opal);
    CHECK(v.back() == 3);                                  // our own Island last
    CHECK(std::find(v.begin(), v.end(), sprawl) != v.end());
}

TEST_CASE("Q5: land-hate takes the victim's lone colour source first (NEED as the attacker sees it)")
{
    const DecisionProvider& mer = DuelOf(kMer, kEE);
    GameState s = QBoard();   // Merfolk's state: EE's lands are real lands (projected numbers), player 1
    const int own = QPut(s, "Island", 10, 0);
    const int f1 = QPut(s, "Forest", 900001, 1);
    const int f2 = QPut(s, "Forest", 900002, 1);
    const int plains = QPut(s, "Plains", 900003, 1);
    QPut(s, "Opalescence", 900004, 1, true);
    s.players[1].hand.resize(5);
    const std::vector<int> engine{ Num(s, f1), Num(s, f2), Num(s, plains), Num(s, own) };
    {
        Lever off(heurarm::DUEL_LANDHATE_NEED, false);
        Lever m4(heurarm::DUEL_MER4, true);
        std::vector<int> v = engine;
        mer.IslandizeHostOrder(s, 0, v);
        CHECK(v == engine);                                 // MER4 alone: no Sprawl, no W dual -> no reorder
    }
    Lever on(heurarm::DUEL_LANDHATE_NEED, true);
    Lever m4(heurarm::DUEL_MER4, true);
    std::vector<int> v = engine;
    mer.IslandizeHostOrder(s, 0, v);
    CHECK(v.front() == Num(s, plains));                    // EE's only white source
    CHECK(v.back() == Num(s, own));                        // our own land after every opposing one
    // Ties fall back to MER4: a Sprawl on the second Forest (Auras are not in ColourNeedView's losses).
    const int sp = QPut(s, "Utopia Sprawl", 900005, 1, true);
    s.battlefield[static_cast<std::size_t>(sp)].aura_attached_to = Num(s, f2);
    std::vector<int> w = { Num(s, f1), Num(s, f2) };
    mer.IslandizeHostOrder(s, 0, w);
    CHECK(w.front() == Num(s, f2));
}
