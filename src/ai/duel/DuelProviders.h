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
struct Permanent;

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
// `danger` (optional): the opponent's measured life-danger curve (LifeDanger.h), carried in the profile.
const DecisionProvider& SelectDuelProvider(const DecisionProvider& self_goldfish, const Decklist& opp_deck,
                                           const DecisionProvider& opp_goldfish, OpponentProfile* profile_out = nullptr,
                                           const LifeDanger* danger = nullptr);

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
// `fetch` (optional) is the fetchland being cracked: DUEL-FETCH (below) does not count it as a remaining fetch.
void RuledFetchPrune(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     bool pressured, const CardDefinition* fetch = nullptr);

// DUEL-FETCH (USER rulings 2026-12-20, verbatim: (1) "That isn't entirely correct. Sometimes you want the dual for future
// turns." (2) "But, if you already have the other colours you need in hand or board or additional fetchlands that can
// get them we can defer it as needed." (3) "As long as we don't need them all at once anyway." (4) "In decks with more
// than 2 colours you much more often need to get multiple shocks taking 6 or more damage." (5) Five Colour: "goldfish
// should maintain the existing one and five colour should occasionally grab basics to minimize life loss.").
// The goldfish fetch ranks (MTG_FETCH_RANK_PIPS, the Boars shock-first rule, Five Colour's doctrine) carry no life term
// ("Even if you pay every fetch + shock cost you will still have remaining life"), which does not hold in a duel.
// A PROVIDER heuristic (RESTRICT/ORDER only), duel sides only, behind MTG_DUEL_FETCH_DEFER (heurarm DUEL_FETCH_DEFER,
// DEFAULT OFF: adoption needs an A/B and the USER's per-deck approval).
bool DuelFetchDeferOn();
// The index in `cands` of the basic to take INSTEAD of the shock dual `cands[dual]`, or -1 to take the dual now. A basic
// qualifies when BOTH hold:
//  (1) COVERAGE -- every colour the dual adds over the basic that a hand spell asks for is made by a source we already
//      have besides this fetch: a mana permanent we control, a land in hand, or a remaining fetchland (held or in hand)
//      that can still reach a library land of that colour;
//  (2) SIMULTANEOUS NEED, ONE LAND PER TURN -- for every set of the hand's nonland spells, at the turn it first becomes
//      castable on land mana (k = its total mana value minus the mana we will have this turn; k future land drops, each
//      one hand land or one hand fetch, a held fetch available now; past the known lands at most one UNKNOWN draw, a land
//      of one hand-asked colour, scored at its WORST colour for the plan), the maximum simultaneous matching of its coloured pips against the sources (one pip per
//      source; a fetch is one source that becomes one specific library land, copies counted) is as large with the
//      basic now as with the dual now. A spell set the dual pays more of then (a 3+ colour deck's usual case) keeps
//      the dual.
// Ties between qualifying basics: the most hand-needed colours covered, then `cands` order. `fetch_types` (optional)
// names the cracking fetch's land types, so that copy is not counted as a remaining fetch (a held one first). Returns
// -1 when the dual is not a pay-life shock (a basic saves no life against it) or the inputs exceed the small caps
// (more than 10 nonland spells in hand, more than 7 future land drops): the dual stands.
int DuelFetchDeferBasic(const GameState& state, int controller, const std::vector<std::string>& cands, int dual,
                        const std::vector<std::string>* fetch_types);
// The provider-ranked fetch route (Five Colour's doctrine, FiveColourDuel::FetchCandidates): on a duel side, lever on,
// on our own turn's crack (not duelhook::t_fetch_off_turn), a shock dual at the FRONT of `ranked` gives way to the
// qualifying basic (moved to the front; the rest keep their order). Nothing else changes.
void DuelFetchDeferFront(const GameState& state, int controller, const std::vector<std::string>& fetch_types,
                         std::vector<std::string>& ranked);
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
// Duel own-land order: keep a boosted or flexible land until the cheaper land victims are exhausted.
int TeraOwnVictimClass(const GameState& s, int controller, const Permanent& q);
// TeraMenuPrune: the USER-suggested "is each target worth more or less than an Elephant" rule (2026-12-20; "A lot of
// the time you know exactly what to hit, but we can search the cases that are less obvious"). Fills `verdict`
// (+1 clearly hit, 0 uncertain, -1 clearly not) per opposing class and the own count range. Behind
// MTG_DUEL_TERA_PRUNE (default on by USER ruling 2026-12-22); =0 restores the full menu.
bool TeraMenuPrune(const GameState& s, int controller, const CardDefinition& def, const OpponentProfile& opp,
                   const std::vector<int>& reps, std::vector<int>& verdict, int& own_kmin, int& own_kmax);
// Outside a searched choice window (including Call at upkeep), hit only clearly valuable opposing
// targets. The same verdict and target order as the searched menu decide this fallback.
void TeraDefaultOpposingPick(const GameState& s, int controller, const CardDefinition& def,
                             const OpponentProfile& opp, std::vector<int>& out);
}  // namespace duelprov
