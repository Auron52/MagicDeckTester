#pragma once
// DUEL PROVIDER SELECTION + the OPPONENT PROFILE (docs/design/duel-provider.md B.1 / B.3; duel-audit-round2.md WP11,
// G8). Reached only from the duel setup (BatchRunner's "duel" block, the unit tests): a goldfish, control or scenario
// game never calls into this file, so it keeps the goldfish provider SelectDecisionProvider stamps.
#include "OpponentProfile.h"
#include <string>
#include <vector>

class DecisionProvider;
struct Decklist;
struct GameState;
struct CardDefinition;

namespace duelprov
{
// The opponent profile of `opp`, from its mainboard's card data (OpponentProfile.h for the bits and thresholds).
// `opp_duel` = the opponent's own duel provider (or nullptr): it names the opponent's lock / combo pieces
// (DecisionProvider::IsLockOrComboPiece). Needs the card database loaded.
OpponentProfile DeriveOpponentProfile(const Decklist& opp, const DecisionProvider* opp_duel);

// The duel class registered for `goldfish`'s EXACT dynamic type (ModernRwBurn is not AntiLifegain), constructed with
// `opp`; nullptr when that provider has no duel class. Instances are interned per (class, profile): process lifetime,
// immutable, safe to share between threads and to point a GameState at.
const DecisionProvider* DuelProviderFor(const DecisionProvider& goldfish, const OpponentProfile& opp);

// A duel side's provider: `self_goldfish`'s duel class, with the profile of `opp_deck` (whose goldfish provider is
// `opp_goldfish`). Falls back to `self_goldfish` itself (one stderr note per provider) when there is no duel class.
// `profile_out`, when given, receives the profile used.
const DecisionProvider& SelectDuelProvider(const DecisionProvider& self_goldfish, const Decklist& opp_deck,
                                           const DecisionProvider& opp_goldfish, OpponentProfile* profile_out = nullptr);

// THE USER'S FETCH RULING IN DUELS (WP21, 2026-12-06, verbatim: "Fetch-land should be possible to prune in most cases.
// We only need to worry about life if we need the mana this turn, need more colours and are against a deck that
// threatens our life total in the early-mid game."). A PROVIDER prune of a USER-ruled kind over a fetch's ordered target
// list `cands` (NarrowOnPlayFetch, duelhook::t_fetch_mode == 3 "ruled", the default): every target stays searched only
// when all three hold -- (a) the land's mana is used this turn (`off_turn` false: the line cracks it now; a line that
// does not need it holds the fetch, DuelLandTimingFold, and it is cracked at the end of the opponent's turn with
// `off_turn` true), (b) a target supplies a needed colour (MissingColourRequirements) that no basic target does, (c)
// `pressured` (the opponent profile's pressures_life). Otherwise ONE target: (a) false -> the most-colours land
// (entering tapped: the end-step crack, so a shock costs no life); (b) false -> the basic meeting the most needs (the
// most-colours land when no basic is a target); (c) false -> the most-colours land (paid: the line uses its mana now).
// Ties keep the provider's order. Holding the fetch stays an option wherever it was one.
void RuledFetchPrune(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     bool pressured);
// The hand's colour requirements (a mask each; a hybrid pip is one mask of two colours) that no land `controller`
// controls can produce.
std::vector<int> MissingColourRequirements(const GameState& state, int controller);

// Number of registered duel classes (the unit test checks every gauntlet deck has one).
int RegisteredDuelClasses();

// TERASTODON'S OPPOSING TARGETS (2026-12-20; DecisionProvider::EtbDestroyOpposingOrder / EtbDestroyMenuPrune, DuelBase).
// TeraOpposingOrder: ORDER the opposing target classes (battlefield indices of each class's first member): the
// opponent's lock / combo pieces and a linked-exile source holding one of our cards first; then other nonland
// noncreature permanents (higher mana value first); then a land with an Aura on it or a bounceland (USER 2026-12-20:
// "This is especially worthwhile on Bouncelands or lands that have attached auras"); then a land Aura itself; then other
// nonbasic lands; then basics. Untapped before tapped within a tier. An order only.
void TeraOpposingOrder(const GameState& s, int controller, const OpponentProfile& opp, std::vector<int>& reps);
// TeraMenuPrune: the USER-suggested "is each target worth more or less than an Elephant" rule (2026-12-20; "A lot of
// the time you know exactly what to hit, but we can search the cases that are less obvious"). Fills `verdict`
// (+1 clearly hit, 0 uncertain, -1 clearly not) per opposing class and the own count range. Behind
// MTG_DUEL_TERA_PRUNE (default off) until the USER rules on its A/B. See logs/duel/terastodon/findings.md.
bool TeraMenuPrune(const GameState& s, int controller, const CardDefinition& def, const OpponentProfile& opp,
                   const std::vector<int>& reps, std::vector<int>& verdict, int& own_kmin, int& own_kmax);
}  // namespace duelprov
