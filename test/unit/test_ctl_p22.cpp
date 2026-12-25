// P22 (control-decks batch 5, docs/design/control-decks-integration-plan-batch5.md section 2b) -- UNTAP LANDS ON RESOLVE
// (shared core C1: Rewind, Unwind, Snap, Frantic Search), plus W1-10's C2 COUNTER TYPE NEGATION (moved into P22 because
// Unwind needs it).
//   W1-10 C2 -- CounterTargetTypeOk reads counter_target_spell_types through DigFilterMatches, so "-Name" excludes:
//               ["Card","-Creature"] = any noncreature spell (an artifact creature spell is a creature spell).
//   P22      -- CardParams::untap_lands_on_resolve, the ONE refund predicate LandUntapRefund (and the action-level
//               CastLandUntapRefund), the shared resolution ResolveUntapLandsOnResolve (a searched untap set folded by
//               SacLandTwins identity classes), Snap's AnyCreature scope, and the four card rows.
#include <doctest/doctest.h>

#include "ai/AIEngine.h"
#include "ai/DecisionProvider.h"
#include "ai/DecisionProviders.h"
#include "ai/ManaPayment.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/SpellEffects.h"
#include "mtg_test_seam.h"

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

const CardDefinition& DefOf(const std::string& name)
{
    Load();
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

const GenericProvider& Gen()
{
    static const GenericProvider p;
    return p;
}
GameState Board()
{
    GameState s;
    s.m_provider          = &Gen();
    s.active_player_index = 0;
    s.turn_number         = 5;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = 20;
    s.players[1].life     = 20;
    return s;
}
int Put(GameState& s, const std::string& name, int number, bool tapped, int controller = 0)
{
    Permanent p;
    p.card             = DefOf(name).card;
    p.card.m_number    = number;
    p.controller_index = controller;
    p.owner_index      = controller;
    p.tapped           = tapped;
    s.battlefield.push_back(p);
    return static_cast<int>(s.battlefield.size()) - 1;
}
void Hand(GameState& s, const std::string& name, int number)
{
    Card c = DefOf(name).card;
    c.m_number = number;
    s.players[0].hand.push_back(c);
}
void Lib(GameState& s, const std::string& name, int number)
{
    Card c = DefOf(name).card;
    c.m_number = number;
    s.players[0].library.push_back(c);
}
bool Tapped(const GameState& s, int number)
{
    for (const Permanent& p : s.battlefield) { if (p.card.m_number == number) { return p.tapped; } }
    FAIL("no permanent numbered ", number);
    return false;
}
int UntappedLands(const GameState& s, int controller = 0)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    { if (p.controller_index == controller && p.card.IsLand() && !p.tapped) { ++n; } }
    return n;
}
bool InGy(const GameState& s, int num, int who = 0)
{
    for (const Card& c : s.players[who].graveyard) { if (c.m_number == num) { return true; } }
    return false;
}
// Island 1, Island 2, Watery Grave 3, Breeding Pool 4, Hallowed Fountain 5 -- four identity classes (the Islands are
// SacLandTwins twins), every per-tap yield 1, so the yield order is battlefield order.
GameState FiveLands(bool tapped)
{
    GameState s = Board();
    Put(s, "Island", 1, tapped);
    Put(s, "Island", 2, tapped);
    Put(s, "Watery Grave", 3, tapped);
    Put(s, "Breeding Pool", 4, tapped);
    Put(s, "Hallowed Fountain", 5, tapped);
    return s;
}
// The set of land numbers left TAPPED.
std::vector<int> StillTapped(const GameState& s)
{
    std::vector<int> v;
    for (const Permanent& p : s.battlefield) { if (p.card.IsLand() && p.tapped) { v.push_back(p.card.m_number); } }
    std::sort(v.begin(), v.end());
    return v;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// W1-10 C2: counter type negation.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("W1-10 C2: [\"Card\",\"-Creature\"] admits every noncreature spell and refuses creature and artifact creature")
{
    CardParams non;   // Unwind's filter, built inline so this test needs no new card row
    non.counters_target_spell_to_graveyard = true;
    non.counter_target_spell_types = { "Card", "-Creature" };
    CHECK(CounterTargetTypeOk(non, DefOf("Brainstorm").card));           // instant
    CHECK(CounterTargetTypeOk(non, DefOf("Ponder").card));               // sorcery
    CHECK(CounterTargetTypeOk(non, DefOf("Sapphire Medallion").card));   // artifact
    CHECK(CounterTargetTypeOk(non, DefOf("Opalescence").card));          // enchantment
    CHECK(!CounterTargetTypeOk(non, DefOf("Vodalian Hexcatcher").card)); // creature
    REQUIRE(DefOf("Walking Ballista").card.HasType(CardType::Artifact));
    REQUIRE(DefOf("Walking Ballista").card.IsCreature());
    CHECK(!CounterTargetTypeOk(non, DefOf("Walking Ballista").card));    // artifact creature: a creature spell
    // The goldfish rider predicate reads the same filter.
    CardDefinition un = DefOf("Counterspell");
    un.params.counter_target_spell_types = { "Card", "-Creature" };
    GameState s;
    CHECK(CounterRiderCanTarget(s, 0, un, DefOf("Sapphire Medallion")));
    CHECK(!CounterRiderCanTarget(s, 0, un, DefOf("Walking Ballista")));
}

TEST_CASE("W1-10 C2: a list with no '-' entry is the old any-match (Muddle the Mixture byte-identical); empty = any")
{
    const CardParams& mud = DefOf("Muddle the Mixture").params;
    REQUIRE(mud.counter_target_spell_types == std::vector<std::string>{ "Instant", "Sorcery" });
    CHECK(CounterTargetTypeOk(mud, DefOf("Brainstorm").card));
    CHECK(CounterTargetTypeOk(mud, DefOf("Ponder").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Sapphire Medallion").card));
    CHECK(!CounterTargetTypeOk(mud, DefOf("Walking Ballista").card));
    CHECK(CounterTargetTypeOk(DefOf("Counterspell").params, DefOf("Walking Ballista").card));   // empty list
    // Exclusion beats inclusion in either order.
    CardParams rev;
    rev.counter_target_spell_types = { "-Creature", "Artifact" };
    CHECK(CounterTargetTypeOk(rev, DefOf("Sapphire Medallion").card));
    CHECK(!CounterTargetTypeOk(rev, DefOf("Walking Ballista").card));
}

// ---------------------------------------------------------------------------------------------------------------------
// P22: the cards and the one refund predicate.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P22 cards: the four rows parse; LandUntapRefund reads either untap param; Snap is a creature-scoped bounce")
{
    const CardParams& rw = DefOf("Rewind").params;
    CHECK(rw.counters_target_spell_to_graveyard);
    CHECK(rw.untap_lands_on_resolve == 4);
    CHECK(rw.etb_untap_lands == 0);
    const CardParams& uw = DefOf("Unwind").params;
    CHECK(uw.untap_lands_on_resolve == 3);
    CHECK(uw.counter_target_spell_types == std::vector<std::string>{ "Card", "-Creature" });
    CHECK(CounterTargetTypeOk(uw, DefOf("Brainstorm").card));
    CHECK(!CounterTargetTypeOk(uw, DefOf("Walking Ballista").card));
    const CardParams& sn = DefOf("Snap").params;
    CHECK(sn.untap_lands_on_resolve == 2);
    CHECK(IsSingleTargetBounceSpell(sn));
    CHECK(BounceScopeOf(sn) == BounceScope::AnyCreature);
    CHECK(BounceScopeOf(DefOf("Boomerang").params) == BounceScope::AnyPermanent);   // unchanged (NonlandPermanent)
    const CardParams& fs = DefOf("Frantic Search").params;
    CHECK(fs.draw == 2);
    CHECK(fs.post_draw_discard == 2);
    CHECK(fs.put_back_from_hand == 2);   // the loader's Careful Study mapping
    CHECK(fs.untap_lands_on_resolve == 3);
    CHECK(LandUntapRefund(rw) == 4);
    CHECK(LandUntapRefund(uw) == 3);
    CHECK(LandUntapRefund(sn) == 2);
    CHECK(LandUntapRefund(fs) == 3);
    CHECK(LandUntapRefund(DefOf("Cloud of Faeries").params) == 2);
    CHECK(LandUntapRefund(DefOf("Peregrine Drake").params) == 5);
}

TEST_CASE("P22 census byte-identity: for every card before P22 the refund predicate IS etb_untap_lands")
{
    Load();
    int with_resolve = 0;
    for (const std::string& n : CardDatabase::Instance().AllNames())
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(n);
        if (d == nullptr) { continue; }
        const CardParams& p = d->params;
        if (p.untap_lands_on_resolve > 0) { ++with_resolve; CHECK(p.etb_untap_lands == 0); continue; }
        CHECK(LandUntapRefund(p) == p.etb_untap_lands);
        // The action-level form with no rider is the card's own refund.
        CHECK(CastLandUntapRefund(d, InternedName{}, InternedName{}, false) == p.etb_untap_lands);
    }
    CHECK(with_resolve >= 4);   // Rewind, Unwind, Snap, Frantic Search (+ any later card)
}

TEST_CASE("P22 CastLandUntapRefund: a rider counters its base (no base refund) and adds its own untap")
{
    const CardDefinition& fs = DefOf("Frantic Search");
    const InternedName rewind("Rewind");
    const InternedName counterspell("Counterspell");
    const InternedName none;
    CHECK(CastLandUntapRefund(&fs, none, none, false) == 3);
    CHECK(CastLandUntapRefund(&fs, rewind, none, false) == 4);          // Frantic countered: Rewind's 4 only
    CHECK(CastLandUntapRefund(&fs, counterspell, none, false) == 0);    // countered, and Counterspell untaps nothing
    CHECK(CastLandUntapRefund(&DefOf("Brainstorm"), rewind, none, false) == 4);
    CHECK(CastLandUntapRefund(&fs, counterspell, rewind, false) == 3);  // Remand-on-Remand shape: the base resolves
    CardDefinition unc = fs;                                     // a base that can't be countered still resolves
    unc.params.cant_be_countered = true;
    CHECK(CastLandUntapRefund(&unc, rewind, none, false) == 7);
    // P24 E42: the turn lock's resolving shape (Veil of Summer earlier in the plan) resolves the base like the printed text.
    CHECK(CastLandUntapRefund(&fs, rewind, none, true) == 7);
}

// ---------------------------------------------------------------------------------------------------------------------
// P22: the searched untap set and its identity fold.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P22 identity classes: clean same-name lands are twins; a differing land stands alone")
{
    GameState s = FiveLands(true);
    std::vector<std::vector<int>> cl = UntapLandClasses(s, 0, /*tapped_only=*/true);
    REQUIRE(cl.size() == 4);
    CHECK(cl[0] == std::vector<int>{ 0, 1 });   // the two Islands
    s.battlefield[1].skip_next_untap = true;     // a field SacLandTwins reads: no longer interchangeable
    cl = UntapLandClasses(s, 0, true);
    CHECK(cl.size() == 5);
    s.battlefield[1].skip_next_untap = false;
    s.battlefield[1].tapped = false;              // tapped_only drops it
    CHECK(UntapLandClasses(s, 0, true).size() == 4);
    CHECK(UntapLandClasses(s, 0, false).size() == 4);
}

TEST_CASE("P22 ResolveUntapLandsOnResolve: pin 0 is the yield-order pick; each pin a different class set; clamps")
{
    // Untap 4 of 5 tapped lands = choose which one class member stays tapped: Fountain (the yield-order pick: all
    // yields tie, battlefield order), Pool, Grave, or one Island -- 4 sets; the two Islands are ONE choice (twins).
    std::vector<std::vector<int>> outcomes;
    for (int pin = 0; pin <= 6; ++pin)
    {
        GameState s = FiveLands(true);
        ResolveUntapLandsOnResolve(s, 0, 4, pin, /*log_ledger=*/false);
        CHECK(UntappedLands(s) == 4);
        outcomes.push_back(StillTapped(s));
    }
    CHECK(outcomes[0] == std::vector<int>{ 5 });   // == EtbUntapLands
    {
        GameState e = FiveLands(true);
        EtbUntapLands(e, 0, 4, false);
        CHECK(StillTapped(e) == outcomes[0]);
    }
    CHECK(outcomes[1] == std::vector<int>{ 4 });   // canonical order: (2,1,0,1)
    CHECK(outcomes[2] == std::vector<int>{ 3 });   // (2,0,1,1)
    CHECK(outcomes[3] == std::vector<int>{ 2 });   // (1,1,1,1): the second Island stays tapped
    CHECK(outcomes[4] == outcomes[3]);              // past the last alternative: clamped (a duplicate, never lost)
    CHECK(outcomes[6] == outcomes[3]);
    // Deterministic: the executor and the rollout call this same body with the same pin and get the same board.
    GameState a = FiveLands(true), b = FiveLands(true);
    ResolveUntapLandsOnResolve(a, 0, 4, 2, false);
    ResolveUntapLandsOnResolve(b, 0, 4, 2, false);
    CHECK(StillTapped(a) == StillTapped(b));
    // Fewer tapped lands than the count: every one untaps, whatever the pin.
    GameState f = FiveLands(false);
    f.battlefield[2].tapped = true;
    f.battlefield[4].tapped = true;
    ResolveUntapLandsOnResolve(f, 0, 4, 3, false);
    CHECK(UntappedLands(f) == 5);
    // The opponent's tapped land is never untapped.
    GameState o = FiveLands(true);
    Put(o, "Island", 9, true, /*controller=*/1);
    ResolveUntapLandsOnResolve(o, 0, 4, 1, false);
    CHECK(Tapped(o, 9));
}

TEST_CASE("P22 UntapOnResolveAltCount: the enumeration width over our lands plus the hand's land names")
{
    GameState s = FiveLands(false);
    CHECK(UntapOnResolveAltCount(s, 0, 4) == 3);   // sizes {2,1,1,1}, n 4 -> 4 sets
    CHECK(UntapOnResolveAltCount(s, 0, 3) == 6);   // n 3 -> 7 sets
    CHECK(UntapOnResolveAltCount(s, 0, 2) == 6);   // n 2 -> 7 sets
    CHECK(UntapOnResolveAltCount(s, 0, 5) == 0);   // the untap covers every land
    GameState isl = Board();
    Put(isl, "Island", 1, false);
    Put(isl, "Island", 2, false);
    Put(isl, "Island", 3, false);
    CHECK(UntapOnResolveAltCount(isl, 0, 2) == 0);   // one class: nothing to choose (the identity fold)
    Hand(isl, "Island", 10);
    CHECK(UntapOnResolveAltCount(isl, 0, 2) == 0);
    Hand(isl, "Watery Grave", 11);                    // the land drop could add a second class
    CHECK(UntapOnResolveAltCount(isl, 0, 2) == 1);   // sizes {4,1}, n 2 -> {2,0},{1,1}
}

// ---------------------------------------------------------------------------------------------------------------------
// P22: the three resolution sites.
// ---------------------------------------------------------------------------------------------------------------------

TEST_CASE("P22 Rewind rider: CastAndResolveRemand counters X to the graveyard, then untaps four (pin honoured)")
{
    for (int pin : { 0, 1 })
    {
        GameState s = FiveLands(true);
        Hand(s, "Rewind", 20);
        Card x = DefOf("Brainstorm").card;
        x.m_number = 21;
        Card rw;
        CastAndResolveRemand(s, 0, DefOf("Rewind"), /*post_combat=*/false, /*countered=*/true, x, &rw, pin);
        CHECK(InGy(s, 21));
        CHECK(InGy(s, 20));
        CHECK(rw.m_number == 20);
        CHECK(UntappedLands(s) == 4);
        CHECK(StillTapped(s) == std::vector<int>{ pin == 0 ? 5 : 4 });
    }
    // An uncounterable X: the counter does nothing, Rewind still resolves and untaps.
    GameState u = FiveLands(true);
    Hand(u, "Rewind", 20);
    Card x = DefOf("Brainstorm").card;
    x.m_number = 21;
    CastAndResolveRemand(u, 0, DefOf("Rewind"), false, /*countered=*/false, x, nullptr, 0);
    CHECK(!InGy(u, 21));
    CHECK(UntappedLands(u) == 4);
    // Byte-identity guard: a rider without the param untaps nothing.
    GameState c = FiveLands(true);
    Hand(c, "Counterspell", 20);
    CastAndResolveRemand(c, 0, DefOf("Counterspell"), false, true, x, nullptr, 1);
    CHECK(UntappedLands(c) == 0);
}

TEST_CASE("P22 Snap: the executor's bounce untaps two only when its creature target is legal (CR 608.2b)")
{
    const CardDefinition& snap = DefOf("Snap");
    {
        GameState s = FiveLands(true);
        const int ci = Put(s, "Vodalian Hexcatcher", 30, false, /*controller=*/1);
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = snap.card; e.source.m_number = 31;
        e.controller_index = 0;
        Target t; t.type = Target::Type::Permanent; t.permanent_index = ci;
        e.targets.push_back(t);
        EffectHandler::Resolve(s, e, snap);
        bool still = false;
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == 30) { still = true; } }
        CHECK(!still);
        CHECK(UntappedLands(s) == 2);
    }
    {
        GameState s = FiveLands(true);
        StackEntry e;
        e.type = StackEntry::EntryType::Spell;
        e.source = snap.card; e.source.m_number = 31;
        e.controller_index = 0;
        Target t; t.type = Target::Type::Permanent; t.permanent_index = 0;   // an Island: not a creature
        e.targets.push_back(t);
        EffectHandler::Resolve(s, e, snap);
        CHECK(UntappedLands(s) == 0);
        bool island = false;
        for (const Permanent& p : s.battlefield) { if (p.card.m_number == 1) { island = true; } }
        CHECK(island);   // not bounced either
    }
}

TEST_CASE("P22 Frantic Search: the executor draws two, discards two, then untaps three")
{
    const CardDefinition& fs = DefOf("Frantic Search");
    GameState s = FiveLands(true);
    Hand(s, "Island", 40);
    Hand(s, "Counterspell", 41);
    Lib(s, "Brainstorm", 42);
    Lib(s, "Ponder", 43);
    Lib(s, "Island", 44);
    const std::size_t hand0 = s.players[0].hand.size();
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = fs.card; e.source.m_number = 45;
    e.controller_index = 0;
    EffectHandler::Resolve(s, e, fs);
    CHECK(s.players[0].hand.size() == hand0);            // +2 -2
    CHECK(InGy(s, 45));                                  // Frantic Search itself
    CHECK(UntappedLands(s) == 3);
}

TEST_CASE("P22 the search fans the untap set: a Frantic Search cast is twinned once per alternative class set")
{
    GameState s = FiveLands(false);
    Hand(s, "Frantic Search", 50);
    for (int i = 0; i < 6; ++i) { Lib(s, "Island", 60 + i); }
    std::set<int> pins;
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(s, true))
    {
        for (const Action& a : p.actions)
        {
            if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Frantic Search")
            { pins.insert(static_cast<int>(a.untap_pin)); }
        }
    }
    // sizes {2,1,1,1}, untap 3 -> 7 sets: candidate 0 plus 6 alternatives (UntapOnResolveAltCount). Which of them
    // survive into a whole plan is the enumerator's business; without P22 only pin 0 can exist.
    REQUIRE(!pins.empty());
    CHECK(pins.count(0) == 1);
    CHECK(pins.count(1) == 1);
    CHECK(*pins.rbegin() <= 6);
    // Cloud of Faeries (etb_untap_lands) is not fanned: byte-identical enumeration.
    GameState c = FiveLands(false);
    Hand(c, "Cloud of Faeries", 51);
    for (const TurnSolver::Plan& p : TurnSolver::EnumerateMainPlans(c, true))
    {
        for (const Action& a : p.actions) { CHECK(a.untap_pin == 0); }
    }
}
