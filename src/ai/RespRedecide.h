#pragma once
// RE-DECIDING A RESOLUTION-TIME CHOICE AFTER THE OPPONENT RESPONDED (s8fix-pin item 1; set8 review S8__Stompy__EE__02
// seq 21-24; logs/duel/s8fix-pin.md).
//
// The case. Stompy's vote played `Natural Order>Ghalta@GH1#60`: Natural Order fetches Ghalta, whose enters trigger HOLDS
// Worldspine Wurm (#60, class bit 0: GhaltaHoldbackClasses ranks by mana value) and puts Elvish Archdruid. It tied
// `@GH2#8` (put Worldspine, hold Archdruid) at T3 on all eight worlds, because with Sol Ring alive both lines kill on
// round 3 (Archdruid's mana reaches a second Natural Order for Craterhoof). Enchanted Evening answered the cast with a
// pitched Force of Vigor on Sol Ring. The pin was then executed EXACTLY as voted (the review read `@GH1#60` as "put
// #60"; the mask names what is HELD), but the board it was chosen for no longer existed: without Sol Ring the Archdruid
// line kills a round later, while the Worldspine put (12 + 15 trample against 16 life) still killed on round 3.
//
// What the rules allow. Natural Order's search and Ghalta's "put any number of creature cards" are both decided AT
// RESOLUTION (CR 608.2), i.e. after the response, by a player who has just seen it. The engine pins them at the cast
// (the plan's carrier on StackEntry::tutor_target / chosen_x) so the executor replays what the search scored; that is
// right while nothing changes between cast and resolution, and stale when an opponent's response changed our state.
// The window re-solve (AIEngine::WindowReSolveRequested) re-searches the REST of the phase, but the spell already on
// the stack resolved on its stale pin.
//
// The fix. GameEngine::ResolveStack notes when a duel window (AfterCast / EtbTrigger) on THIS spell changed our state
// and asks AIEngine::RedecideAfterResponse before resolving it. That re-decides the resolution-time Ghalta hold-back
// (a Ghalta cast, or a Natural Order-style put of Ghalta) by the blind OUTCOME chooser (BlindChooseOutcome: every option
// resolved on a copy, valued by the executor's own search on the same K joint samples; samples won, then the sum of win
// turns, ...). Option 0 is the plan's own pin, so an exact tie keeps it: the pin only moves when the post-response
// board makes another option measurably better. The option set is the one the main-phase enumeration offers (the
// provider's OffersPutSubset gate, the masks of TurnSolver's GHALTA HOLD-BACK post-pass), so nothing the provider
// pruned comes back. No response => nothing runs (the pin stands: the vote already chose it on the same information).
//
// Kind: a completeness / correctness fix of the executor (a resolution-time choice is made on the information the
// player has at resolution); a play change on duel real turns only. MTG_RESP_REDECIDE (DEFAULT ON, =0 = the old
// replay of the stale pin) is the A/B control arm. Not covered (stated): Natural Order's own TARGET (the tutor name /
// rank) is not re-decided here; nor are other resolution-time pins (Terastodon targets, Hulk chapter I).
#include "../core/EnvFlags.h"
#include "../core/SpellEffects.h"
#include <algorithm>
#include <string>
#include <vector>

namespace respredecide
{
inline bool On()
{
    static const bool on = EnvOn("MTG_RESP_REDECIDE", true);
    return on;
}

// The creature cards of `controller`'s hand that a Ghalta put with hold-back `kx` and physical pins `numbers` KEEPS in
// hand: the resolution's own rule (FireOwnEtbTriggersBody's Ghalta block), read without moving anything. kx <= 0 puts
// everything; 8 holds every creature; 1..7 hold the masked classes (by name, GhaltaHoldbackClasses) unless `numbers`
// pins the physical cards; 9 + ci holds one copy of class ci (the first found from the back of the hand). Sorted.
inline std::vector<int> GhaltaHeldSet(const GameState& state, int controller, int kx, const std::vector<int>& numbers)
{
    std::vector<int> held;
    const auto& hand = state.players[static_cast<std::size_t>(controller)].hand;
    const std::vector<std::string> classes = numbers.empty() && kx > 0 && kx < 12 && kx != 8
        ? GhaltaHoldbackClasses(state, controller) : std::vector<std::string>();
    bool held_one = false;
    for (int hi = static_cast<int>(hand.size()) - 1; hi >= 0; --hi)
    {
        const Card& raw = hand[static_cast<std::size_t>(hi)];
        if (raw.m_is_staged) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(raw);
        const Card& c = d ? d->card : raw;
        if (!c.IsCreature()) { continue; }
        bool h = kx == 8;
        if (!h && !numbers.empty())
        { h = std::find(numbers.begin(), numbers.end(), raw.m_number) != numbers.end(); }
        for (std::size_t ci = 0; !h && ci < classes.size(); ++ci)
        {
            if (kx < 8 && (kx & (1 << ci)) != 0 && c.m_name.str() == classes[ci]) { h = true; }
            else if (!held_one && kx == 9 + static_cast<int>(ci) && c.m_name.str() == classes[ci]) { h = held_one = true; }
        }
        if (h) { held.push_back(raw.m_number); }
    }
    std::sort(held.begin(), held.end());
    return held;
}

// The held set of the entry's CURRENT pin. A cast Ghalta reads its chosen_x (`kx_cast` > 0) with the carrier's numbers;
// a put Ghalta (kx_cast <= 0) reads the carrier's "@GH" suffix (the GhaltaPutChoiceScope the resolution installs).
inline std::vector<int> CurrentHeld(const GameState& state, int controller, int kx_cast, const std::string& carrier)
{
    std::string base;
    int mask = 0;
    std::vector<int> numbers;
    const bool split = SplitGhaltaPutChoice(carrier, base, mask, &numbers);
    if (kx_cast > 0) { return GhaltaHeldSet(state, controller, kx_cast, split ? numbers : std::vector<int>()); }
    return GhaltaHeldSet(state, controller, split ? mask : 0, split ? numbers : std::vector<int>());
}

struct GhaltaOpt
{
    int kx = 0;               // the hold-back (0 = put all); a cast Ghalta's chosen_x
    std::string carrier;      // the entry's tutor_target for this option (`base` + "@GH<kx>#numbers"; `base` for put-all)
    std::vector<int> held;    // what it keeps in hand on this state
};

// Every hold-back the main-phase enumeration offers (TurnSolver's GHALTA HOLD-BACK post-pass; OpponentResponses'
// VialImageGhaltaMasks): put all, each mask over the (at most three) classes, one held copy of a duplicated class, and
// hold-all when more classes exist than the mask covers. Options holding the SAME cards on this hand are one choice.
// The entry's current pin (`cur_kx`, `cur_carrier`, `cur_held`) is option 0, so an exact tie keeps it.
inline std::vector<GhaltaOpt> GhaltaPutOptions(const GameState& state, int controller, const std::string& base,
                                               int cur_kx, const std::string& cur_carrier,
                                               const std::vector<int>& cur_held)
{
    std::vector<GhaltaOpt> out;
    out.push_back(GhaltaOpt{ cur_kx, cur_carrier, cur_held });
    auto add = [&](int kx)
    {
        GhaltaOpt o;
        o.kx = kx;
        o.carrier = kx == 0 ? base : GhaltaPutChoicePin(base, kx, state, controller, -1);
        std::string b;
        int m = 0;
        std::vector<int> numbers;
        if (kx > 0) { SplitGhaltaPutChoice(o.carrier, b, m, &numbers); }
        o.held = GhaltaHeldSet(state, controller, kx, numbers);
        for (const GhaltaOpt& q : out) { if (q.held == o.held) { return; } }
        out.push_back(std::move(o));
    };
    int total = 0;
    const std::vector<std::string> classes = GhaltaHoldbackClasses(state, controller, -1, &total);
    add(0);
    for (int mask = 1; mask < (1 << classes.size()); ++mask) { add(mask); }
    for (std::size_t ci = 0; ci < classes.size(); ++ci)
    { if (GhaltaClassCount(state, controller, classes[ci]) >= 2) { add(9 + static_cast<int>(ci)); } }
    if (total > static_cast<int>(classes.size())) { add(8); }
    return out;
}
}   // namespace respredecide
