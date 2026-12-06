#pragma once
// DUEL PROVIDER SELECTION + the OPPONENT PROFILE (docs/design/duel-provider.md B.1 / B.3; duel-audit-round2.md WP11,
// G8). Reached only from the duel setup (BatchRunner's "duel" block, the unit tests): a goldfish, control or scenario
// game never calls into this file, so it keeps the goldfish provider SelectDecisionProvider stamps.
#include "OpponentProfile.h"
#include <string>

class DecisionProvider;
struct Decklist;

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

// Number of registered duel classes (the unit test checks every gauntlet deck has one).
int RegisteredDuelClasses();
}  // namespace duelprov
