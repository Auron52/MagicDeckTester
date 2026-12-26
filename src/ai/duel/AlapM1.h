#pragma once
// THE DUEL AS-LATE-AS-POSSIBLE MAIN-1 PRUNE: its premise check (docs/design/duel-main2-alap.md).
//
// USER 2026-12-22 (verbatim, the rule): "later is always better if it has no negative effects both because we get more
// information and because it is usually easier to cast them off guard ... You do it as late as possible while still
// casting it where you are allowed to and not missing out on any benefits." -- and its shape: "I don't think we need to
// do greedy to prune this. We can prune the earlier timings after verifying that they are worse. This is not actually a
// greedy decision, just a provider heuristic that we can test ... where this can go south is if we miss a benefit for
// the opponent or a detriment for us from waiting or on the other end overcorrect for a perceived benefit/detriment and
// cast too early."
// USER 2026-12-26 (X-1, verbatim): "For searched main 2 actually in 1v1 you kind of want to cast only stuff in the first
// main when it actually impacts combat ... The reason is that you want to force the opponent to decide how to handle
// your combat before giving them any other information ... This is basically an extension of my cast as late as possible
// rule."
//
// A PRUNE, never a pick: DuelBase::MainPhaseOverride answers Main2 for a hand cast whose premise check finds no early
// benefit, so the engine's pre-combat phase filter (TurnSolver::CollectActions, MainPhaseFilterActive) drops its MAIN-1
// timing for the search, the rollout and the executor alike. The post-combat main still offers it, every other option
// stays searched, and "do nothing more" is never pruned (the filter removes casts only). Lever MTG_DUEL_ALAP_M1
// (EngineFlags.h DuelAlapM1On), DEFAULT OFF.
//
// THE PREMISE LIST (keep the main-1 timing when ANY holds; side-agnostic: it reads the ACTIVE player's view of the
// state, so either duel side asks the same question). The card's own bits come from CardDefinition::alap_m1 (audited
// raw-key whitelists, CardDatabase.cpp); a card with any unaudited key keeps main 1.
//   unlisted   -- a template, parameter key or keyword not yet audited (fail-safe).
//   dig        -- a draw / look / tutor / scry: drawing early informs this turn's attack and main-1 plays (USER: the
//                 human "plays cantrip draw effects before any of the other spells ... to solidify the plan").
//   activate   -- a permanent whose own ability is usable the turn it arrives (a planeswalker's loyalty, a costed
//                 noncreature activation): cast in main 2 it gets one window, cast in main 1 two (and pre-combat).
//   protect    -- protects our permanents from a response during this combat.
//   watch      -- on our battlefield, makes every later cast this turn matter (a cast-draw or cast-pump engine).
//   board-watch-- OUR battlefield holds such a watcher: this cast triggers it now (a draw or a pump before combat).
//   mana-now   -- floating mana that empties at the end of the phase.
//   haste      -- the creature (or its token) can attack this turn: its own haste, a lord's / equipment's haste grant.
//   attack     -- a pump / lord / anthem / evasion or walk enabler / equipment / aura, while one of our creatures can
//                 attack this turn (a creature on board that can attack, or a haste creature in hand to cast with it).
//   animate    -- makes non-creature permanents creatures while we hold one that could attack (Opalescence, Evening).
//   interact   -- removal / bounce / tap / fight / steal / "can't block" / discard, while one of ours can attack and the
//                 opponent has a nonland permanent: it can change this combat (a blocker, a combat-relevant permanent,
//                 a combat trick in hand).
//   removal    -- a noncreature spell that can target a creature or permanent (Lightning Bolt), under interact's
//                 condition; face-only burn waits (X-1: the opponent decides combat first).
//   mana       -- mana now and not later (a rock, a ritual, a land aura, an extra land drop, a cost reducer) while
//                 another nonland card waits in hand: it may enable a main-1 cast.
//   deck-rule  -- the deck's own provider would refuse this cast in main 2 (RestrictsMain2Casts / a main-2-only
//                 CollectedActionAllowed refusal): pruning main 1 would delete the cast (DuelBase checks it).
// Not modelled (stated, so the verification looks for them): a cast that changes what the OPPONENT may do during this
// combat beyond the items above; hand-size readers in combat; combat damage triggers that read a permanent count.
#include <cstdint>

struct GameState;
struct CardDefinition;
class DecisionProvider;
class GameLogger;

namespace duelprov
{
// nullptr = no early benefit found (the main-1 timing may be pruned); otherwise the premise item that keeps it.
const char* AlapM1KeepReason(const GameState& s, const CardDefinition& def);
// The deck-rule item: true when `prov` (the side's provider, most-derived dispatch) refuses this cast in main 2 but not in
// main 1 (RestrictsMain2Casts / Main2CastAllowed, RestrictsCollectedActions / CollectedActionAllowed), judged on the
// main-1 state: pruning the main-1 timing would delete the cast.
bool AlapM1DeckRuleKeeps(const DecisionProvider& prov, const GameState& s, const CardDefinition& def);

// DUEL CAST CENSUS (MTG_DUEL_ALAP_CENSUS=1 / =2; diagnostic only, never read by play): the verification's real-cast
// tally. DuelRunner installs it on each duel side's thread; GameLogger::LogCastSpell reports every real cast.
struct AlapCensus
{
    const GameState* st = nullptr;   // the side's real state (read only)
    const void* log = nullptr;       // the side's real logger: a cast reported by any other logger is not counted
    const char* side = "?";
    const char* job = "-";
    long long m1_keep = 0, m1_prune = 0, m2_keep = 0, m2_prune = 0, other = 0;
    long long m1_by[16] = {};        // main-1 casts by keep reason (AlapReasonIndex)
};
int AlapReasonIndex(const char* reason);        // 0 = prune, 1.. = the reasons in AlapReasonName order
const char* AlapReasonName(int idx);
void AlapCensusCast(void* ctx, const GameLogger& log, int card_num, const char* card_name, const char* mana_paid);   // GameLogger's hook
void AlapCensusReport(const AlapCensus& c);     // one [alap-census] stderr line
}  // namespace duelprov
