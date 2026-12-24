// Control decks P20 -- opponent discard (docs/design/control-decks-integration-plan.md section 5, row P20):
// Hymn to Tourach (2 at random), Mind Twist (X at random), Thoughtseize (reveal, caster picks a nonland card, caster
// loses 2 life), Inquisition of Kozilek (reveal, nonland with mana value <= 3) and Syphon Mind (each other player
// discards a card, draw one per card discarded). Resolver + search axes: src/core/OpponentDiscard.h.
#include <doctest/doctest.h>

#include "ai/DecisionProviders.h"
#include "ai/TurnSolver.h"
#include "cards/CardDatabase.h"
#include "core/EffectHandler.h"
#include "core/FreeTurns.h"
#include "core/GameState.h"
#include "core/HeuristicDefaults.h"
#include "core/OpponentDiscard.h"
#include "core/SpellEffects.h"
#include "deck/DeckLoader.h"
#include "runner/GoldFishRunner.h"

#include <algorithm>
#include <set>
#include <string>
#include <vector>

namespace
{

void EnsureCardsP20()
{
    static const bool loaded = []
    {
        CardDatabase::Instance().LoadFromJson(ResolveHeuristicDefaultsPath("src/cards/data/cards.json"));
        return true;
    }();
    REQUIRE(loaded);
}

const CardDefinition& DefP20(const std::string& name)
{
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    REQUIRE_MESSAGE(d != nullptr, "card not in cards.json: ", name);
    return *d;
}

Card CardP20(const std::string& name, int number)
{
    Card c = DefP20(name).card;
    c.m_number = number;
    return c;
}

void PutP20(GameState& s, const std::string& name, int number, int controller = 0)
{
    Permanent p;
    p.card             = CardP20(name, number);
    p.controller_index = controller;
    p.owner_index      = controller;
    s.battlefield.push_back(p);
}

// Our main phase, `swamps` untapped Swamps, the land drop already made (the menu is the casts alone).
GameState BaseP20(int swamps, int life = 20)
{
    EnsureCardsP20();
    GameState s;
    s.active_player_index = 0;
    s.turn_number         = 4;
    s.phase               = Phase::PreCombatMain;
    s.players[0].life     = life;
    s.players[1].life     = 20;
    s.game_seed           = 12345;
    for (int k = 0; k < swamps; ++k) { PutP20(s, "Swamp", 700 + k); }
    s.players[0].lands_played_this_turn = 1;
    for (int k = 0; k < 8; ++k) { s.players[0].library.push_back(CardP20("Swamp", 900 + k)); }
    return s;
}

void GiveOpp(GameState& s, const std::vector<std::string>& names, int base = 100001)
{
    for (std::size_t k = 0; k < names.size(); ++k)
    { s.players[1].hand.push_back(CardP20(names[k], base + static_cast<int>(k))); }
}

std::multiset<int> HandNumbers(const GameState& s, int who)
{
    std::multiset<int> out;
    for (const Card& c : s.players[static_cast<std::size_t>(who)].hand) { out.insert(c.m_number); }
    return out;
}

// The casts of `name` in the action menu.
std::vector<Action> Casts(const GameState& s, const std::string& name)
{
    std::vector<Action> out;
    for (const Action& a : TurnSolver::CollectActionsForTest(s, /*is_pre_combat=*/true))
    { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == name) { out.push_back(a); } }
    return out;
}

// A provider that admits the self target (a madness / discard-payoff list would).
class SelfDiscardProvider : public GenericProvider
{
public:
    bool OffersDiscardSelfTarget(const GameState&, const CardDefinition&) const override { return true; }
};

struct ForceFreeTurns
{
    ForceFreeTurns()  { freeturn::t_force = 1; }
    ~ForceFreeTurns() { freeturn::t_force = -1; }
};

StackEntry SpellEntry(const std::string& name, int number, int player_target, const std::string& pin = {},
                      int x = 0)
{
    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = CardP20(name, number);
    e.controller_index = 0;
    e.player_target    = player_target;
    e.tutor_target     = pin;
    if (x > 0) { e.chosen_x = x; }
    return e;
}

}   // namespace

TEST_CASE("P20 card params as drafted")
{
    EnsureCardsP20();
    const CardParams& hy = DefP20("Hymn to Tourach").params;
    CHECK(hy.discard_target_player);
    CHECK(hy.opp_discard_random == 2);
    CHECK(hy.targeting == Targeting::Player);
    const CardParams& mt = DefP20("Mind Twist").params;
    CHECK(mt.discard_target_player);
    CHECK(mt.opp_discard_random_x);
    CHECK(DefP20("Mind Twist").card.m_mana_cost.has_x);
    const CardParams& ts = DefP20("Thoughtseize").params;
    CHECK(ts.reveal_hand_choose_discard);
    CHECK(ts.reveal_hand_choose_nonland);
    CHECK(ts.reveal_hand_choose_max_mv == -1);
    CHECK(ts.lose_life_on_resolve == 2);
    const CardParams& ik = DefP20("Inquisition of Kozilek").params;
    CHECK(ik.reveal_hand_choose_discard);
    CHECK(ik.reveal_hand_choose_nonland);
    CHECK(ik.reveal_hand_choose_max_mv == 3);
    CHECK(ik.lose_life_on_resolve == 0);
    const CardParams& sm = DefP20("Syphon Mind").params;
    CHECK(sm.each_other_player_discards == 1);
    CHECK(sm.draw_per_card_discarded);
    CHECK_FALSE(sm.discard_target_player);
    for (const char* nm : { "Hymn to Tourach", "Mind Twist", "Thoughtseize", "Inquisition of Kozilek", "Syphon Mind" })
    { CHECK_MESSAGE(oppdiscard::IsOpponentDiscardCard(DefP20(nm).params), nm); }
    CHECK_FALSE(oppdiscard::IsOpponentDiscardCard(DefP20("Lightning Bolt").params));
}

TEST_CASE("P20 hymn: two at random, deterministic, independent of the hand's storage order")
{
    GameState s = BaseP20(2);
    GiveOpp(s, { "Forest", "Lightning Bolt", "Counterspell", "Shivan Dragon", "Llanowar Elves" });
    const CardDefinition& hymn = DefP20("Hymn to Tourach");

    GameState a = s;
    CHECK(oppdiscard::ResolveTargetedDiscard(a, 0, hymn, /*player_target=*/1, 0, "") == 2);
    CHECK(a.players[1].hand.size() == 3);
    CHECK(a.players[0].hand.empty());

    // Same game, same turn: the same two cards, whatever order the hand is stored in (canonical draw by card number).
    GameState b = s;
    std::reverse(b.players[1].hand.begin(), b.players[1].hand.end());
    oppdiscard::ResolveTargetedDiscard(b, 0, hymn, 1, 0, "");
    CHECK(HandNumbers(a, 1) == HandNumbers(b, 1));

    // Repeatable.
    GameState c = s;
    oppdiscard::ResolveTargetedDiscard(c, 0, hymn, 1, 0, "");
    CHECK(HandNumbers(a, 1) == HandNumbers(c, 1));

    // A hand of one loses that card; an empty hand loses nothing.
    GameState one = BaseP20(2);
    GiveOpp(one, { "Counterspell" });
    CHECK(oppdiscard::ResolveTargetedDiscard(one, 0, hymn, 1, 0, "") == 1);
    CHECK(one.players[1].hand.empty());
    CHECK(oppdiscard::ResolveTargetedDiscard(one, 0, hymn, 1, 0, "") == 0);

    // Different seeds spread over the hand (not a fixed pick): over 40 seeds more than one pair is taken.
    std::set<std::multiset<int>> seen;
    for (int k = 0; k < 40; ++k)
    {
        GameState d = s;
        d.game_seed = 1000 + static_cast<uint64_t>(k);
        oppdiscard::ResolveTargetedDiscard(d, 0, hymn, 1, 0, "");
        seen.insert(HandNumbers(d, 1));
    }
    CHECK(seen.size() > 1);
}

TEST_CASE("P20 hymn: the search offers the opponent target; self only when the provider admits it; none on an empty hand")
{
    GameState s = BaseP20(2);
    s.players[0].hand.push_back(CardP20("Hymn to Tourach", 800));
    s.players[0].hand.push_back(CardP20("Lightning Bolt", 801));   // something of ours a self target could take
    GiveOpp(s, { "Counterspell", "Forest" });

    int opp_t = 0, self_t = 0;
    for (const Action& a : Casts(s, "Hymn to Tourach")) { (a.player_target != 0 ? opp_t : self_t)++; }
    CHECK(opp_t == 1);
    CHECK(self_t == 0);   // OffersDiscardSelfTarget defaults false (the provider prune)

    static const SelfDiscardProvider selfp;
    GameState p = s;
    p.m_provider = &selfp;
    opp_t = 0; self_t = 0;
    for (const Action& a : Casts(p, "Hymn to Tourach")) { (a.player_target != 0 ? opp_t : self_t)++; }
    CHECK(opp_t == 1);
    CHECK(self_t == 1);

    // No-op fold: an empty opposing hand -> no opponent variant (in a duel side's state the hand is not projected).
    GameState e = s;
    e.players[1].hand.clear();
    CHECK(Casts(e, "Hymn to Tourach").empty());
    e.m_provider = &selfp;
    const std::vector<Action> self_only = Casts(e, "Hymn to Tourach");
    REQUIRE(self_only.size() == 1);
    CHECK(self_only[0].player_target == 0);
}

TEST_CASE("P20 mind twist: X searched over 1..min(hand, affordable), X = 0 folded out, X above the hand folded")
{
    GameState s = BaseP20(4);   // {X}{B}: X <= 3
    s.players[0].hand.push_back(CardP20("Mind Twist", 800));
    GiveOpp(s, { "Counterspell", "Forest" });
    std::set<int> xs;
    for (const Action& a : Casts(s, "Mind Twist"))
    {
        CHECK(a.player_target == 1);
        CHECK(a.cost.ManaValue() == 1 + a.chosen_x);
        xs.insert(a.chosen_x);
    }
    CHECK(xs == std::set<int>{ 1, 2 });

    // Bigger hand: capped by mana.
    GameState b = s;
    GiveOpp(b, { "Shivan Dragon", "Llanowar Elves", "Lightning Bolt" }, 100100);
    xs.clear();
    for (const Action& a : Casts(b, "Mind Twist")) { xs.insert(a.chosen_x); }
    CHECK(xs == std::set<int>{ 1, 2, 3 });

    // Empty opposing hand: nothing to take, no cast.
    GameState e = s;
    e.players[1].hand.clear();
    CHECK(Casts(e, "Mind Twist").empty());

    // The helper: human play is never narrowed (0..max).
    CHECK(oppdiscard::RandomXCandidates(s, 1, -1, 3, /*human=*/true) == std::vector<int>{ 0, 1, 2, 3 });
    CHECK(oppdiscard::RandomXCandidates(s, 1, -1, 3, /*human=*/false) == std::vector<int>{ 2, 1 });

    // Resolution: X = 2 takes the whole two-card hand.
    GameState r = s;
    CHECK(oppdiscard::ResolveTargetedDiscard(r, 0, DefP20("Mind Twist"), 1, 2, "") == 2);
    CHECK(r.players[1].hand.empty());
}

TEST_CASE("P20 thoughtseize / inquisition: one variant per distinct eligible name, never a land; IoK caps mana value 3")
{
    GameState s = BaseP20(1);
    s.players[0].hand.push_back(CardP20("Thoughtseize", 800));
    s.players[0].hand.push_back(CardP20("Inquisition of Kozilek", 801));
    GiveOpp(s, { "Forest", "Shivan Dragon", "Counterspell", "Counterspell", "Llanowar Elves" });

    std::vector<std::string> ts;
    for (const Action& a : Casts(s, "Thoughtseize"))
    {
        CHECK(a.player_target == 1);
        CHECK(oppdiscard::IsPickPin(a.tutor_target.str()));
        ts.push_back(oppdiscard::PickName(a.tutor_target.str()));
    }
    // The provider's default ORDER: highest mana value first, ties by name. Every name is offered (never narrowed).
    CHECK(ts == std::vector<std::string>{ "Shivan Dragon", "Counterspell", "Llanowar Elves" });

    std::set<std::string> ik;
    for (const Action& a : Casts(s, "Inquisition of Kozilek")) { ik.insert(oppdiscard::PickName(a.tutor_target.str())); }
    CHECK(ik == std::set<std::string>{ "Counterspell", "Llanowar Elves" });

    // A hand of lands only: nothing to choose, so neither is offered.
    GameState l = s;
    l.players[1].hand.clear();
    GiveOpp(l, { "Forest", "Forest" });
    CHECK(Casts(l, "Thoughtseize").empty());
    CHECK(Casts(l, "Inquisition of Kozilek").empty());
    // Only an MV > 3 spell: Inquisition has nothing, Thoughtseize does.
    GameState big = s;
    big.players[1].hand.clear();
    GiveOpp(big, { "Shivan Dragon", "Forest" });
    CHECK(Casts(big, "Inquisition of Kozilek").empty());
    CHECK(Casts(big, "Thoughtseize").size() == 1);
}

TEST_CASE("P20 thoughtseize resolution: the pinned name's lowest-numbered copy, then the caster loses 2 life")
{
    GameState s = BaseP20(1);
    s.players[1].hand.push_back(CardP20("Counterspell", 100007));
    s.players[1].hand.push_back(CardP20("Shivan Dragon", 100003));
    s.players[1].hand.push_back(CardP20("Counterspell", 100002));
    s.players[1].hand.push_back(CardP20("Forest", 100001));
    const CardDefinition& tsz = DefP20("Thoughtseize");

    GameState a = s;
    CHECK(oppdiscard::ResolveTargetedDiscard(a, 0, tsz, 1, 0, oppdiscard::PickPin("Counterspell")) == 1);
    CHECK(HandNumbers(a, 1) == std::multiset<int>{ 100001, 100003, 100007 });
    CHECK(a.players[0].life == 18);
    CHECK(a.player_dealt_damage_this_turn[0] == 0);   // life LOSS, not damage

    // Unpinned (or a pin no longer in the hand): the provider's front (the highest mana value).
    GameState b = s;
    oppdiscard::ResolveTargetedDiscard(b, 0, tsz, 1, 0, oppdiscard::PickPin("Llanowar Elves"));
    CHECK(HandNumbers(b, 1) == std::multiset<int>{ 100001, 100002, 100007 });

    // The executor (EffectHandler) resolves the same way.
    GameState ex = s;
    EffectHandler::Resolve(ex, SpellEntry("Thoughtseize", 800, 1, oppdiscard::PickPin("Counterspell")), tsz);
    CHECK(HandNumbers(ex, 1) == HandNumbers(a, 1));
    CHECK(ex.players[0].life == 18);

    // Inquisition never takes an MV 6 card even when pinned to it: falls back to an eligible one.
    GameState q = s;
    oppdiscard::ResolveTargetedDiscard(q, 0, DefP20("Inquisition of Kozilek"), 1, 0, oppdiscard::PickPin("Shivan Dragon"));
    CHECK(HandNumbers(q, 1) == std::multiset<int>{ 100001, 100003, 100007 });
    CHECK(q.players[0].life == 20);
}

TEST_CASE("P20 thoughtseize at 2 life with own death live is not offered autonomously")
{
    GameState s = BaseP20(1, /*life=*/2);
    s.own_death_live = true;
    s.players[0].hand.push_back(CardP20("Thoughtseize", 800));
    GiveOpp(s, { "Counterspell" });
    CHECK(CastLoseLifeWouldKill(s, 0, DefP20("Thoughtseize")));
    CHECK(Casts(s, "Thoughtseize").empty());
    GameState ok = s;
    ok.players[0].life = 3;
    CHECK(Casts(ok, "Thoughtseize").size() == 1);
}

TEST_CASE("P20 lockstep: the rollout's plan apply and the executor take the same cards")
{
    GameState s = BaseP20(2);
    s.players[0].hand.push_back(CardP20("Hymn to Tourach", 800));
    GiveOpp(s, { "Forest", "Lightning Bolt", "Counterspell", "Shivan Dragon", "Llanowar Elves" });

    GameState ex = s;
    ex.players[0].hand.clear();   // the cast card is on the stack
    EffectHandler::Resolve(ex, SpellEntry("Hymn to Tourach", 800, 1), DefP20("Hymn to Tourach"));

    int applied = 0;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        bool hymn = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Hymn to Tourach") { hymn = true; } }
        if (!hymn) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(HandNumbers(c, 1) == HandNumbers(ex, 1));
        ++applied;
    }
    CHECK(applied == 1);

    // Thoughtseize: every pick plan, applied, takes exactly its pinned name (and the executor agrees).
    GameState t = BaseP20(1);
    t.players[0].hand.push_back(CardP20("Thoughtseize", 800));
    GiveOpp(t, { "Forest", "Shivan Dragon", "Counterspell", "Llanowar Elves" });
    std::set<std::string> picked;
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(t, /*is_pre_combat=*/true))
    {
        std::string pin;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Thoughtseize") { pin = a.tutor_target.str(); } }
        if (pin.empty()) { continue; }
        GameState c = t;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        GameState e = t;
        e.players[0].hand.clear();
        EffectHandler::Resolve(e, SpellEntry("Thoughtseize", 800, 1, pin), DefP20("Thoughtseize"));
        CHECK(HandNumbers(c, 1) == HandNumbers(e, 1));
        CHECK(c.players[0].life == 18);
        CHECK(c.players[1].hand.size() == 3);
        for (const Card& k : c.players[1].hand) { CHECK(k.m_name.str() != oppdiscard::PickName(pin)); }
        picked.insert(oppdiscard::PickName(pin));
    }
    CHECK(picked == std::set<std::string>{ "Shivan Dragon", "Counterspell", "Llanowar Elves" });
}

TEST_CASE("P20 syphon mind: the opponent discards by its own policy and we draw one per card discarded")
{
    GameState s = BaseP20(4);
    s.players[0].hand.push_back(CardP20("Syphon Mind", 800));
    GiveOpp(s, { "Counterspell", "Forest" });
    CHECK(Casts(s, "Syphon Mind").size() == 1);

    GameState ex = s;
    ex.players[0].hand.clear();
    const std::size_t lib = ex.players[0].library.size();
    EffectHandler::Resolve(ex, SpellEntry("Syphon Mind", 800, 0), DefP20("Syphon Mind"));
    CHECK(ex.players[1].hand.size() == 1);
    CHECK(ex.players[0].hand.size() == 1);
    CHECK(ex.players[0].library.size() == lib - 1);

    // The rollout agrees.
    for (TurnSolver::Plan p : TurnSolver::EnumerateMainPlans(s, /*is_pre_combat=*/true))
    {
        bool cast = false;
        for (const Action& a : p.actions)
        { if (a.kind == Action::Kind::CastFromHand && a.card_name.str() == "Syphon Mind") { cast = true; } }
        if (!cast) { continue; }
        GameState c = s;
        TurnSolver::ApplyPlanWithRecordsForTest(c, p, /*is_pre_combat=*/true);
        CHECK(HandNumbers(c, 1) == HandNumbers(ex, 1));
        CHECK(c.players[0].hand.size() == 1);
    }

    // An empty opposing hand: the cast does nothing (no discard, no draw) and is not offered.
    GameState e = s;
    e.players[1].hand.clear();
    CHECK(Casts(e, "Syphon Mind").empty());
    GameState r = e;
    r.players[0].hand.clear();
    EffectHandler::Resolve(r, SpellEntry("Syphon Mind", 800, 0), DefP20("Syphon Mind"));
    CHECK(r.players[0].hand.empty());
}

TEST_CASE("P20 free turns (USER Q6 default): the deck trait is IN, and a discarded castable permanent vetoes the lock")
{
    EnsureCardsP20();
    Decklist d;
    for (int k = 0; k < 4; ++k) { d.mainboard.push_back(DefP20("Hymn to Tourach").card); }
    for (int k = 0; k < 20; ++k) { d.mainboard.push_back(DefP20("Swamp").card); }
    CHECK(GoldFishRunner::DeckMayLockOpponent(d));
    CHECK_FALSE(GoldFishRunner::DeckLockNeedsLandStrip(d));
    Decklist plain;
    for (int k = 0; k < 4; ++k) { plain.mainboard.push_back(DefP20("Dark Ritual").card); }
    for (int k = 0; k < 20; ++k) { plain.mainboard.push_back(DefP20("Swamp").card); }
    CHECK_FALSE(GoldFishRunner::DeckMayLockOpponent(plain));

    const ForceFreeTurns on;
    GameState s = BaseP20(2);
    s.deck_has_free_turn   = true;
    s.opponent_plays_lands = true;
    PutP20(s, "Forest", 100050, /*controller=*/1);
    GiveOpp(s, { "Llanowar Elves", "Forest" });   // Hymn takes both: Elves is castable off the opponent's Forest

    GameState a = s;
    oppdiscard::ResolveTargetedDiscard(a, 0, DefP20("Hymn to Tourach"), 1, 0, "");
    CHECK(a.discard_lock_veto);
    CHECK_FALSE(freeturn::LockHolds(a));
    freeturn::NoteOpponentTurnEnd(a);
    CHECK_FALSE(a.discard_lock_veto);   // consumed by that turn's lock check

    // A card it could NOT have cast (Shivan Dragon off one Forest) does not veto; neither does a land.
    GameState b = BaseP20(2);
    b.deck_has_free_turn   = true;
    b.opponent_plays_lands = true;
    PutP20(b, "Forest", 100050, 1);
    GiveOpp(b, { "Shivan Dragon", "Forest" });
    oppdiscard::ResolveTargetedDiscard(b, 0, DefP20("Hymn to Tourach"), 1, 0, "");
    CHECK_FALSE(b.discard_lock_veto);

    // Rule not armed for the deck: never set.
    GameState c = s;
    c.deck_has_free_turn = false;
    oppdiscard::ResolveTargetedDiscard(c, 0, DefP20("Hymn to Tourach"), 1, 0, "");
    CHECK_FALSE(c.discard_lock_veto);
}
