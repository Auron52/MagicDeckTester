// Control-deck package P19 (logs/control-decks; docs/design/splice-p19.md): SPLICE ONTO ARCANE, the cross-card pack.
//   * core/Splice.h: the pack encoding (canonical order, round trip).
//   * SpellEffects.h: IsArcaneSpell / IsPackSpliceSource / SplicePartKindOf, SplicePackRevealable, SplicePackCastLegal,
//     SpliceWholeSpellFizzles (CR 608.2b over host + parts), ResolveSplicedParts, ResolveTapOrUntapTarget (Psychic
//     Puppetry), AscensionCopyTriggers / AscensionCopiesAccepted (Pyromancer Ascension), FireOnCastTriggers' quest
//     counter.
//   * ManaPayment: EffectiveSpellCostSpliced (the pack's splice costs join the raw cost).
//   * TurnSolver::CollectActions: the pack fan (identical copies counted, never subset-enumerated), Puppetry's pinned
//     target fan, the Ascension copy-count fan, Evermind never cast, Desperate Ritual's legacy route untouched.
//   * Lockstep: a spliced cast and an Ascension copy play out identically in the executor and the rollout.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "core/Splice.h"
#include "mtg_test_seam.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

void LoadP19()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP19(const std::string& name)
{
    LoadP19();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP19(const std::string& name, int number)
{
    Card c = DefP19(name).card;
    c.m_number = number;
    return c;
}

Permanent& PutP19(GameState& s, const std::string& name, int number, int ctrl = 0, bool tapped = false)
{
    Permanent p;
    p.card = CardP19(name, number);
    p.controller_index = ctrl;
    p.owner_index = ctrl;
    p.tapped = tapped;
    s.battlefield.push_back(p);
    return s.battlefield.back();
}

int CountNameP19(const std::vector<Card>& zone, const std::string& name)
{
    return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                          [&name](const Card& c) { return c.m_name.str() == name; }));
}

bool HasNumberP19(const std::vector<Card>& zone, int number)
{
    return std::any_of(zone.begin(), zone.end(), [number](const Card& c) { return c.m_number == number; });
}

const Permanent* FindP19(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return &p; } }
    return nullptr;
}

void ResolveAllP19(GameState& st)
{
    while (!st.stack.empty())
    {
        const StackEntry e = st.stack.back();
        st.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(st, e, *d); }
    }
}

GameState BaseP19()
{
    LoadP19();
    GameState s;
    s.turn_number = 4;
    s.active_player_index = 0;
    s.players[0].life = 20;
    s.players[1].life = 20;
    s.players[0].lands_played_this_turn = 1;
    return s;
}

void LibraryP19(GameState& s, int n, int first_number = 60)
{
    for (int i = 0; i < n; ++i) { s.players[0].library.push_back(CardP19("Island", first_number + i)); }
}

GameState RunExecutorP19(const GameState& s, const TurnSolver::Plan& plan)
{
    AIEngine eng(MulliganProfile::DefaultProfile(), 3, 20);
    MtgTestSeam::CommitPhasePlan(eng, plan, true);
    GameState exec = s;
    eng.TakeTurn(exec, true, ResolveAllP19);
    return exec;
}

TurnSolver::Plan PlanOfP19(const Action& a)
{
    TurnSolver::Plan p;
    p.actions.push_back(a);
    p.land_decided = true;
    return p;
}

std::vector<Action> CastsOfP19(const std::vector<Action>& acts, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : acts)
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

// The hand-slot-0 cast of `name` carrying exactly `pack` (and, if given, the Ascension pin).
const Action* FindCastP19(const std::vector<Action>& acts, const std::string& name, const std::string& pack,
                          int asc = -2)
{
    for (const Action& a : acts)
    {
        if (a.kind != Action::Kind::CastFromHand || a.card_name.str() != name || a.hand_index != 0) { continue; }
        if (a.splice_pack.str() != pack) { continue; }
        if (asc != -2 && a.asc_copies != asc) { continue; }
        return &a;
    }
    return nullptr;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------
// Encoding and card data.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 SplicePack: canonical encoding round-trips and ignores listing order")
{
    SplicePack a;
    a.parts.push_back({ "Glacial Ray", 0, 0 });
    a.parts.push_back({ "Evermind", 0, 0 });
    a.parts.push_back({ "Psychic Puppetry", 23, 1 });
    SplicePack b;
    b.parts.push_back({ "Psychic Puppetry", 23, 1 });
    b.parts.push_back({ "Glacial Ray", 0, 0 });
    b.parts.push_back({ "Evermind", 0, 0 });
    const std::string ka = EncodeSplicePack(a);
    CHECK(ka == EncodeSplicePack(b));
    CHECK(ka == "Evermind|0|0;Glacial Ray|0|0;Psychic Puppetry|23|1");
    const SplicePack d = DecodeSplicePack(ka);
    REQUIRE(d.parts.size() == 3);
    CHECK(d.parts[2].name == "Psychic Puppetry");
    CHECK(d.parts[2].target == 23);
    CHECK(d.parts[2].mode == 1);
    CHECK(d.CountOf("Glacial Ray") == 1);
    CHECK(DecodeSplicePack("").empty());
    CHECK(EncodeSplicePack(SplicePack{}).empty());
}

TEST_CASE("P19 card data: splice sources, Arcane hosts, part kinds and no_mana_cost")
{
    const CardDefinition& ray = DefP19("Glacial Ray");
    const CardDefinition& pup = DefP19("Psychic Puppetry");
    const CardDefinition& ever = DefP19("Evermind");
    const CardDefinition& wear = DefP19("Wear Away");
    const CardDefinition& asc = DefP19("Pyromancer Ascension");
    const CardDefinition& desp = DefP19("Desperate Ritual");
    CHECK(IsArcaneSpell(ray));
    CHECK(IsArcaneSpell(pup));
    CHECK(IsArcaneSpell(ever));
    CHECK(IsArcaneSpell(wear));
    CHECK(IsArcaneSpell(desp));
    CHECK_FALSE(IsArcaneSpell(DefP19("Lightning Bolt")));
    CHECK_FALSE(IsArcaneSpell(asc));
    CHECK(IsPackSpliceSource(ray));
    CHECK(IsPackSpliceSource(pup));
    CHECK(IsPackSpliceSource(ever));
    CHECK(IsPackSpliceSource(wear));
    CHECK_FALSE(IsPackSpliceSource(desp));   // the legacy same-name route keeps Desperate Ritual
    CHECK(SplicePartKindOf(ray) == SplicePartKind::Damage);
    CHECK(SplicePartKindOf(ever) == SplicePartKind::Draw);
    CHECK(SplicePartKindOf(pup) == SplicePartKind::TapUntap);
    CHECK(SplicePartKindOf(wear) == SplicePartKind::None);   // P1 hook: until the typed destroy route lands
    CHECK(ever.params.no_mana_cost);
    CHECK(ever.card.HasColor(Color::Blue));
    CHECK(DefP19("Lotus Bloom").params.no_mana_cost);
    CHECK(DefP19("Profane Tutor").params.no_mana_cost);
    CHECK_FALSE(ray.params.no_mana_cost);
    CHECK_FALSE(DefP19("Island").params.no_mana_cost);
    CHECK(pup.params.tap_or_untap_target_permanent);
    CHECK(asc.params.cast_quest_counter_same_name_gy == 1);
    CHECK(asc.params.cast_copy_spell_min_quest == 2);
    CHECK(SpliceCostOf(wear).green == 1);
    CHECK(SpliceCostOf(wear).generic == 3);
    CHECK(SpliceCostOf(pup).blue == 1);
    CHECK(SpliceCostOf(pup).ManaValue() == 1);
}

TEST_CASE("P19 cost: a pack's splice costs join the host's raw cost")
{
    GameState s = BaseP19();
    const CardDefinition& ray = DefP19("Glacial Ray");
    const ManaCost plain = EffectiveSpellCostSpliced(ray, s, 1, std::string());
    CHECK(plain.red == 1);
    CHECK(plain.generic == 1);
    const ManaCost one = EffectiveSpellCostSpliced(ray, s, 1, "Evermind|0|0");
    CHECK(one.red == 1);
    CHECK(one.blue == 1);
    CHECK(one.generic == 2);
    const ManaCost three = EffectiveSpellCostSpliced(ray, s, 1, "Evermind|0|0;Glacial Ray|0|0;Psychic Puppetry|20|1");
    CHECK(three.red == 2);
    CHECK(three.blue == 2);
    CHECK(three.generic == 3);
    CHECK(SplicePackRawCost("Glacial Ray|0|0;Glacial Ray|0|0").ManaValue() == 4);
}

TEST_CASE("P19 reveal: a spliced card must be another card still in hand (the host excluded, staged excluded)")
{
    GameState s = BaseP19();
    s.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    const SplicePack one_ray = DecodeSplicePack("Glacial Ray|0|0");
    CHECK_FALSE(SplicePackRevealable(s, 0, 1, one_ray));   // the host cannot reveal itself
    s.players[0].hand.push_back(CardP19("Glacial Ray", 2));
    CHECK(SplicePackRevealable(s, 0, 1, one_ray));
    CHECK_FALSE(SplicePackRevealable(s, 0, 1, DecodeSplicePack("Glacial Ray|0|0;Glacial Ray|0|0")));
    s.players[0].hand.back().m_is_staged = true;
    CHECK_FALSE(SplicePackRevealable(s, 0, 1, one_ray));
    s.players[0].hand.back().m_is_staged = false;
    CHECK(SplicePackCastLegal(s, 0, 1, "Glacial Ray|0|0"));
    CHECK_FALSE(SplicePackCastLegal(s, 0, 1, "Glacial Ray|50|0"));   // no permanent 50: an illegal target
    PutP19(s, "Llanowar Elves", 50, /*ctrl=*/1);
    CHECK(SplicePackCastLegal(s, 0, 1, "Glacial Ray|50|0"));
}

// ---------------------------------------------------------------------------------------------------------------
// CR 608.2b over host + parts.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 CR 608.2b: the spliced spell does nothing only when EVERY target is illegal")
{
    GameState s = BaseP19();
    const CardDefinition& desp = DefP19("Desperate Ritual");   // an untargeted Arcane host
    const CardDefinition& ray = DefP19("Glacial Ray");
    CHECK(SpliceWholeSpellFizzles(s, 0, desp, std::string(), "Glacial Ray|50|0"));
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, desp, std::string(), "Glacial Ray|0|0"));
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, desp, std::string(), "Evermind|0|0"));   // no target at all
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, desp, std::string(), "Glacial Ray|0|0;Glacial Ray|50|0"));
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, desp, std::string(), std::string()));
    // A targeted host whose own target is gone: a spliced untargeted draw does not save it...
    const std::string gone = EncodeFixedBurnPin(FixedBurnPin{ 50, -2, -1 });
    CHECK(SpliceWholeSpellFizzles(s, 0, ray, gone, "Evermind|0|0"));
    // ...a legal spliced target does (the spell resolves; only the host's own part does nothing).
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, ray, gone, "Evermind|0|0;Glacial Ray|0|0"));
    PutP19(s, "Llanowar Elves", 50, /*ctrl=*/1);
    CHECK_FALSE(SpliceWholeSpellFizzles(s, 0, ray, gone, "Evermind|0|0"));
}

TEST_CASE("P19 executor resolution: a fizzled spliced Desperate Ritual adds nothing; a live one adds its mana and kills")
{
    for (const bool creature_there : { false, true })
    {
        INFO("creature on the battlefield: ", creature_there);
        GameState s = BaseP19();
        if (creature_there) { PutP19(s, "Llanowar Elves", 50, /*ctrl=*/1); }
        s.players[0].hand.push_back(CardP19("Glacial Ray", 2));
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = CardP19("Desperate Ritual", 1);
        e.controller_index = 0;
        e.splice_pack = InternedName(std::string("Glacial Ray|50|0"));
        const int red_before = s.floating_mana.red;
        EffectHandler::Resolve(s, e, DefP19("Desperate Ritual"));
        CHECK(HasNumberP19(s.players[0].graveyard, 1));       // the host is filed either way
        CHECK(HasNumberP19(s.players[0].hand, 2));            // the spliced Ray never leaves the hand
        if (creature_there)
        {
            CHECK(s.floating_mana.red == red_before + 3);
            CHECK(FindP19(s, 50) == nullptr);                 // 2 damage killed the 1/1
        }
        else
        {
            CHECK(s.floating_mana.red == red_before);         // CR 608.2b: none of its effects
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Psychic Puppetry.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 Psychic Puppetry: untap a tapped land; an untapped one floats its mana first; tap an opposing creature")
{
    GameState s = BaseP19();
    PutP19(s, "Island", 20, 0, /*tapped=*/true);
    PutP19(s, "Island", 21, 0, /*tapped=*/false);
    PutP19(s, "Llanowar Elves", 50, /*ctrl=*/1);
    const CardDefinition& pup = DefP19("Psychic Puppetry");
    const int blue0 = s.floating_mana.blue;
    ResolveTapOrUntapTarget(s, 0, 20, 1, pup);
    CHECK_FALSE(FindP19(s, 20)->tapped);
    CHECK(s.floating_mana.blue == blue0);
    ResolveTapOrUntapTarget(s, 0, 21, 1, pup);
    CHECK_FALSE(FindP19(s, 21)->tapped);
    CHECK(s.floating_mana.blue == blue0 + 1);           // tapped for {U} in response, then untapped
    ResolveTapOrUntapTarget(s, 0, 50, 2, pup);
    CHECK(FindP19(s, 50)->tapped);
    ResolveTapOrUntapTarget(s, 0, 20, 0, pup);          // the "may" declined: nothing
    CHECK_FALSE(FindP19(s, 20)->tapped);
    ResolveTapOrUntapTarget(s, 0, 99, 1, pup);          // gone: nothing (and no crash)
}

TEST_CASE("P19 Psychic Puppetry enumeration: one pinned variant per own mana-source class, plus the unpinned cast")
{
    GameState s = BaseP19();
    PutP19(s, "Island", 20, 0, true);
    PutP19(s, "Island", 21, 0, true);    // same class as 20 (folded)
    PutP19(s, "Island", 22, 0, false);
    PutP19(s, "Mountain", 23, 0, false);
    PutP19(s, "Mountain", 24, 0, false); // same class as 23 (folded)
    s.players[0].hand.push_back(CardP19("Psychic Puppetry", 1));
    const std::vector<Action> casts = CastsOfP19(TurnSolver::CollectActionsForTest(s, true), "Psychic Puppetry");
    std::set<std::string> pins;
    for (const Action& a : casts) { pins.insert(a.tutor_target.str()); }
    CHECK(pins.size() == 4);   // "" (the may declined) + (Island,tapped) + (Island,untapped) + (Mountain,untapped)
    CHECK(pins.count(std::string()) == 1);
    int untaps = 0;
    for (const std::string& p : pins)
    {
        int t = 0, m = 0;
        if (!DecodePuppetPin(p, t, m)) { continue; }
        CHECK(m == 1);
        ++untaps;
    }
    CHECK(untaps == 3);
    for (const Action& a : casts) { CHECK(a.splice_pack.empty()); }   // a lone splice card has nothing to splice
}

// ---------------------------------------------------------------------------------------------------------------
// The pack fan.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 pack fan: identical copies are counted once, each affordable pack offered once, Evermind never cast")
{
    GameState s = BaseP19();
    for (int i = 0; i < 4; ++i) { PutP19(s, "Mountain", 20 + i); }
    for (int i = 0; i < 2; ++i) { PutP19(s, "Island", 24 + i); }
    s.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    s.players[0].hand.push_back(CardP19("Glacial Ray", 2));
    s.players[0].hand.push_back(CardP19("Evermind", 3));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    CHECK(CastsOfP19(acts, "Evermind").empty());   // CR 202.1b
    std::set<std::string> packs;
    int slot0_one_ray = 0;
    for (const Action& a : CastsOfP19(acts, "Glacial Ray"))
    {
        packs.insert(a.splice_pack.str());
        if (a.hand_index == 0 && a.splice_pack.str() == "Glacial Ray|0|0") { ++slot0_one_ray; }
        if (!a.splice_pack.empty())
        { CHECK(a.cost.ManaValue() == EffectiveSpellCostSpliced(DefP19("Glacial Ray"), s, 1, a.splice_pack.str()).ManaValue()); }
    }
    CHECK(packs.size() == 4);
    CHECK(packs.count(std::string()) == 1);
    CHECK(packs.count("Glacial Ray|0|0") == 1);
    CHECK(packs.count("Evermind|0|0") == 1);
    CHECK(packs.count("Evermind|0|0;Glacial Ray|0|0") == 1);
    CHECK(slot0_one_ray == 1);   // one host slot, one "splice a Ray" variant -- never one per Ray copy
    // Five lands: the 6-mana pack is unaffordable and is not offered (lossless gate).
    s.battlefield.pop_back();
    std::set<std::string> packs5;
    for (const Action& a : CastsOfP19(TurnSolver::CollectActionsForTest(s, true), "Glacial Ray"))
    { packs5.insert(a.splice_pack.str()); }
    CHECK(packs5.count("Evermind|0|0;Glacial Ray|0|0") == 0);
    CHECK(packs5.count("Glacial Ray|0|0") == 1);
}

TEST_CASE("P19 lockstep: Glacial Ray + spliced Glacial Ray + spliced Evermind -- executor == rollout")
{
    GameState s = BaseP19();
    for (int i = 0; i < 4; ++i) { PutP19(s, "Mountain", 20 + i); }
    for (int i = 0; i < 2; ++i) { PutP19(s, "Island", 24 + i); }
    s.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    s.players[0].hand.push_back(CardP19("Glacial Ray", 2));
    s.players[0].hand.push_back(CardP19("Evermind", 3));
    LibraryP19(s, 6);
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const Action* a = FindCastP19(acts, "Glacial Ray", "Evermind|0|0;Glacial Ray|0|0");
    REQUIRE(a != nullptr);
    const TurnSolver::Plan plan = PlanOfP19(*a);
    GameState roll = s;
    TurnSolver::ApplyPlan(roll, plan, true);
    const GameState exec = RunExecutorP19(s, plan);
    for (const GameState* g : std::vector<const GameState*>{ &roll, &exec })
    {
        CHECK(g->players[1].life == 16);                          // host 2 + spliced Ray 2
        CHECK(HasNumberP19(g->players[0].hand, 2));               // the revealed Ray stays in hand
        CHECK(HasNumberP19(g->players[0].hand, 3));               // ...and so does Evermind
        CHECK(HasNumberP19(g->players[0].graveyard, 1));          // the host is filed
        CHECK(CountNameP19(g->players[0].hand, "Island") == 1);   // Evermind's draw
    }
    CHECK(roll.players[0].hand.size() == exec.players[0].hand.size());
    CHECK(roll.players[0].library.size() == exec.players[0].library.size());
}

TEST_CASE("P19 rollout: a stale pack (the revealed card has left the hand) is refused, nothing paid or dealt")
{
    GameState s = BaseP19();
    for (int i = 0; i < 4; ++i) { PutP19(s, "Mountain", 20 + i); }
    s.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    s.players[0].hand.push_back(CardP19("Glacial Ray", 2));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const Action* a = FindCastP19(acts, "Glacial Ray", "Glacial Ray|0|0");
    REQUIRE(a != nullptr);
    GameState stale = s;
    stale.players[0].hand.pop_back();   // the second Ray is gone before the cast
    // (The executor's twin gate is SplicePackCastLegal in CastSpellFromHand -- covered by the reveal case above; a
    // committed executor plan that fails re-solves, so its end state is not a clean probe of the gate.)
    const TurnSolver::Plan plan = PlanOfP19(*a);
    GameState roll = stale;
    TurnSolver::ApplyPlan(roll, plan, true);
    CHECK(HasNumberP19(roll.players[0].hand, 1));
    CHECK(roll.players[1].life == 20);
    CHECK_FALSE(SplicePackCastLegal(stale, 0, 1, "Glacial Ray|0|0"));
}

// ---------------------------------------------------------------------------------------------------------------
// Pyromancer Ascension.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 Pyromancer Ascension: the quest counter needs a same-name card in the graveyard; the copy reads N+ before")
{
    GameState s = BaseP19();
    PutP19(s, "Pyromancer Ascension", 10);
    const CardDefinition& ray = DefP19("Glacial Ray");
    FireOnCastTriggers(s, ray, 2);
    CHECK(FindP19(s, 10)->quest_counters == 0);
    s.players[0].graveyard.push_back(CardP19("Glacial Ray", 5));
    FireOnCastTriggers(s, ray, 2);
    CHECK(FindP19(s, 10)->quest_counters == 1);
    CHECK(AscensionCopyTriggers(s, 0, ray) == 0);
    FireOnCastTriggers(s, ray, 2);
    CHECK(AscensionCopyTriggers(s, 0, ray) == 1);
    CHECK(AscensionCopyTriggers(s, 0, DefP19("Pyromancer Ascension")) == 0);   // not an instant / sorcery
    CHECK(AscensionCopyTriggers(s, 1, ray) == 0);                              // not ours
    CHECK(AscensionCopiesAccepted(2, -1) == 2);
    CHECK(AscensionCopiesAccepted(2, 0) == 0);
    CHECK(AscensionCopiesAccepted(2, 1) == 1);
    CHECK(AscensionCopiesAccepted(0, 3) == 0);
}

TEST_CASE("P19 Pyromancer Ascension: copy / decline are searched and play out identically in both worlds")
{
    GameState s = BaseP19();
    PutP19(s, "Pyromancer Ascension", 10).quest_counters = 2;
    PutP19(s, "Mountain", 20);
    PutP19(s, "Mountain", 21);
    s.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    const std::vector<Action> acts = TurnSolver::CollectActionsForTest(s, true);
    const Action* copy = FindCastP19(acts, "Glacial Ray", std::string(), 1);
    const Action* decline = FindCastP19(acts, "Glacial Ray", std::string(), 0);
    REQUIRE(copy != nullptr);
    REQUIRE(decline != nullptr);
    for (const Action* a : { copy, decline })
    {
        const int want = a->asc_copies == 1 ? 16 : 18;
        INFO("asc_copies ", static_cast<int>(a->asc_copies));
        const TurnSolver::Plan plan = PlanOfP19(*a);
        GameState roll = s;
        TurnSolver::ApplyPlan(roll, plan, true);
        const GameState exec = RunExecutorP19(s, plan);
        CHECK(roll.players[1].life == want);
        CHECK(exec.players[1].life == want);
        CHECK(CountNameP19(roll.players[0].graveyard, "Glacial Ray") == 1);   // the copy never reaches a zone
        CHECK(CountNameP19(exec.players[0].graveyard, "Glacial Ray") == 1);
    }
    // No Ascension able to reach 2 counters -> no copy axis.
    GameState q = BaseP19();
    PutP19(q, "Pyromancer Ascension", 10).quest_counters = 0;
    PutP19(q, "Mountain", 20);
    PutP19(q, "Mountain", 21);
    q.players[0].hand.push_back(CardP19("Glacial Ray", 1));
    for (const Action& a : CastsOfP19(TurnSolver::CollectActionsForTest(q, true), "Glacial Ray"))
    { CHECK(a.asc_copies == -1); }
}

// ---------------------------------------------------------------------------------------------------------------
// Desperate Ritual (Dragonstorm) keeps the legacy route byte for byte.
// ---------------------------------------------------------------------------------------------------------------
TEST_CASE("P19 identity: Desperate Ritual's same-name splice is the legacy splice_count route, never a pack")
{
    GameState s = BaseP19();
    for (int i = 0; i < 4; ++i) { PutP19(s, "Mountain", 20 + i); }
    s.players[0].hand.push_back(CardP19("Desperate Ritual", 1));
    s.players[0].hand.push_back(CardP19("Desperate Ritual", 2));
    const std::vector<Action> casts = CastsOfP19(TurnSolver::CollectActionsForTest(s, true), "Desperate Ritual");
    REQUIRE_FALSE(casts.empty());
    std::set<int> ks;
    for (const Action& a : casts)
    {
        CHECK(a.splice_pack.empty());
        CHECK(a.asc_copies == -1);
        CHECK(a.tutor_target.empty());
        ks.insert(a.splice_count);
    }
    CHECK(ks.count(0) == 1);
    CHECK(ks.count(1) == 1);
    // The pack-aware cost is EffectiveSpellCost exactly when the pack is empty.
    const ManaCost legacy = EffectiveSpellCost(DefP19("Desperate Ritual"), s, 2);
    const ManaCost via = EffectiveSpellCostSpliced(DefP19("Desperate Ritual"), s, 2, std::string());
    CHECK(legacy.generic == via.generic);
    CHECK(legacy.red == via.red);
    CHECK(legacy.ManaValue() == via.ManaValue());
}
