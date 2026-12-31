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
struct Card;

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
// THE UNTAPPED AXIS (duel-fetchfix 2026-12-28): on our turn, when that most-colours land CANNOT enter untapped (a tapped
// triome), it comes with every untapped-capable target that no other target covers on every axis -- colours, untapped,
// land types, and life only while `pressured` -- since a tapped land does not dominate a target whose mana this turn
// may cast a spell in hand (CEN__EE__Cyclone__00 gi7020: Tarn -> Xander's Lounge only, Toxic Deluge stranded).
// Ties keep the provider's order. Holding the fetch stays an option wherever it was one.
// `fetch` (optional) is the fetchland being cracked: DUEL-FETCH (below) does not count it as a remaining fetch.
// `basics_first` (THE BASICS RULE, BasicsRuleLive below; an ORDER, never a restriction): before (a)-(c) the basic
// target whose LandNeedScore is the best of all targets moves to the FRONT (BestBasicFirst), and a one-target outcome
// of (a)-(c) or DUEL-FETCH keeps that basic beside its own pick (basic first), so the WP21 prune -- whose single picks
// price only the shock's life, not a nonbasic punisher -- never removes the basic the rule ranks first, and the basics
// rule never removes a nonbasic. The LAND NEED lever (DuelLandNeedOn) also refines (b): the basic it keeps is the one
// meeting the most needs, then the highest need score, and (b) applies only when that basic's need score is the best
// (else the dual stays in the choice).
void RuledFetchPrune(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn,
                     bool pressured, const CardDefinition* fetch = nullptr, bool basics_first = false);

// ---- LAND NEED AND THE BASICS RULE (set6 fix A, 2026-12-26; ORDER-ONLY since 2026-12-28) ---------------------------
// THE BASICS RULE. USER 2026-12-26, verbatim: "Yes, against burn we should be using basics whenever possible. (as long
// as it doesn't mess up our mana)". USER 2026-12-28 clarification, verbatim: "When I say basics against burn I mean for
// fetch lands and even then it is not a hard prune as we need to fill in our colours. [...] For regular non-basics you
// play them whenever it is convenient, taking advantage of cases where we don't need the mana in particular. (this is
// also a case where we may fetch nonbasics vs burn) In a deck with shock lands we may choose to be a bit cautious, but
// it would be rare to hold back on casting things to avoid the 2 damage. Either way the search can make the decision as
// to whether we should hold back to save the life as the damage should be taken exactly when we need to take it to play
// our spells."
// So: a PROVIDER ORDER (never a restriction), duel sides only, live when the opponent's decklist holds a nonbasic
// punisher (OpponentProfile::punishes_nonbasics: Price of Progress, read off card data). MTG_DUEL_BASICS_VS_PUNISHER
// (heurarm DUEL_BASICS_VS_PUNISHER), DEFAULT ON; =0 off. It now means "order basics first for fetches vs a punisher":
//   * a fetch's targets (RuledFetchPrune `basics_first`, BestBasicFirst; DuelBase::FetchSearchCandidates adds back the
//     basics a goldfish doctrine's width cut): the basic with the best need score FIRST; every other target the other
//     prunes keep stays searched, a nonbasic included;
//   * a land search's pick order (DuelBase::LandSearchFetchPickOrder / LandSearchPickOrder via DuelLandPickOrder): such
//     a basic pick first; the width keeps every pick the deck's own width kept (never narrowed to the basic).
//   * NOT the land drop: there is no rule on playing a nonbasic non-fetch land (the 2026-12-26 land-drop prune,
//     BasicDominatesLandDrop, was deleted 2026-12-28 per the clarification); the search decides.
// "Doesn't mess up our mana" = LandNeedScore: the basic pays as many of the hand's coloured pips (a simultaneous
// matching against our mana sources, one pip per source) as the best target, and meets the same land-Aura host need.
bool BasicsVsPunisherOn();
bool BasicsRuleLive(const OpponentProfile& opp);
// LAND NEED (set6 review: EE's fetch took a third Forest with one white source for two Opalescences; Myriad Landscape
// took Islands with RR Cyclones and one red source). MTG_DUEL_LAND_NEED (heurarm DUEL_LAND_NEED), DEFAULT ON: on a duel
// side's real decisions (duelhook::t_land_life) a fetch's pick list is ORDERED by need (DuelLandPickOrder), and the
// ruled prune's basic choice reads need (above). ORDER only beyond the ruled prune: every pick stays searched.
bool DuelLandNeedOn();
bool DuelLandOrderLive();   // t_land_life && DuelLandNeedOn() && !ColourNeedLive() (COLOUR NEED replaces it)
bool IsBasicLandDef(const CardDefinition& d);
// The need score of putting `lands` onto our battlefield: 4 x the maximum matching of the hand's nonland coloured pips
// (hybrid = either colour) against our mana sources plus these lands (one pip per source; a battlefield fetchland makes
// no mana), + 2 x the hand's distinct colour demands some such source meets, + 1 when they add a land Aura's missing
// host subtype (Utopia Sprawl: a Forest). Higher = pays more.
int LandNeedScore(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands);
// The score without its short-colour tie-break (the low 3 bits). The basics rule compares a basic with a nonbasic on
// this: the tie-break ranks basics among themselves, and a dual making the short colour too must not out-rank a basic
// that pays as much (Temple Garden over Forest when W is short but the hand needs G now).
inline int LandNeedCoarse(int score) { return score >> 3; }
int LandNeedScoreOf(const GameState& state, int controller, const std::vector<std::string>& names);
// LandNeedScore with next turn's land drop added: the best single land in hand as one more source (a fetch counts as
// the basic types it finds). For the off-turn crack, whose land is next turn's mana.
int LandNeedScoreNext(const GameState& state, int controller, const std::vector<const CardDefinition*>& lands);
// The fetch-target half of the basics rule, an ORDER: when some basic in `cands` has the best LandNeedScore (coarse) of
// all of them and `cands` holds a nonbasic, move the best such basic (the short colour's, by the full score; then the
// first) to the FRONT -- the rest keep their order, nothing is dropped -- and return true; else leave `cands` alone and
// return false. `off_turn` (the end-of-opponent's-turn crack: the land is next turn's mana): the scores count next
// turn's land drop too (LandNeedScoreNext), so a basic now plus a fetch in hand for the other colour beats a dual now.
bool BestBasicFirst(const GameState& state, int controller, std::vector<std::string>& cands, bool off_turn = false);
// Move `name` to the front of `cands`, inserting it when absent (the basics rule's basic after a later prune).
void PutFirst(std::vector<std::string>& cands, const std::string& name);
// ORDER `picks` (each a list of land names): with `basics_first`, an all-basic pick with the best need score first; then
// (`by_need`) by need score, higher first; ties keep the given order. Never drops or adds a pick.
// `by_need` false: only the basics rule's move (the rest keeps the given order).
void DuelLandPickOrder(const GameState& state, int controller, bool basics_first, bool by_need,
                       std::vector<std::vector<std::string>>& picks);
// DuelBase's land-search ORDER -> WIDTH handshake (LandSearch.h calls the width right after the order, same thread):
// the deck's own order before NEED moved it, so the deck's narrowing is judged on the list it was written for.
inline thread_local bool t_land_reordered = false;
inline thread_local std::vector<std::vector<std::string>> t_land_doctrine;
inline thread_local int t_land_fetch_width = -1;   // LandSearchFetchPickWidth already applied FetchLandSearchPickWidth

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
// S11FIX-LETHAL item 3: an own land whose land type lets an opposing creature landwalk past every blocker (an Island --
// printed or made one, LandTypeChangedToIsland -- under opposing islandwalk; a Swamp / Mountain under swampwalk /
// mountainwalk) is ranked first, ahead of the Forests, while one exists (every other victim moves one class back).
int TeraOwnVictimClass(const GameState& s, int controller, const Permanent& q);
bool TeraLandwalkEnabler(const GameState& s, int controller, const Permanent& q);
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
// s9fix-rules item 6 (DuelBase::IslandizeNoOpLast): "Enchanted land is an Island" changes nothing on `land` -- it is
// islandized already (LandTypeChangedToIsland), or a basic whose only land type is Island.
bool IslandizeIsNoOp(const GameState& s, const Permanent& land);

// ---- THE END-OF-OPPONENT'S-TURN FETCH RULE (s10fix-cyc2 item 1; DecisionProvider::DuelEotFetchHold) ---------------
// USER 2026-12-31, verbatim: "Cracking at the end of the opponent's turn makes sense when we don't use the mana. To be
// clear here, though. I'm not suggesting that we search such things. I'm suggesting that we don't search and just simply
// crack it as late as we can prior to needing the mana. We should only hold beyond the end of the opponents turn if we
// need the landfall." Addendum: "(or I guess if we can't afford to pay the life we may also hold it)" / "(but that would
// be rare)". Known top: "A top that we know and care about should also have an exception, but we should use heuristics
// as much as possible to mitigate any costs from that."
// A held instant-speed fetch that reaches the opponent's end step (the last point before our untap) was not needed for
// any cast in that turn's windows (each window offers it as held-up mana, OpponentResponses.cpp FetchPayMenu, cracked
// AT PAYMENT). So it is CRACKED there (into a tapped land: no shock life), unless one of three HOLD exceptions applies,
// checked in this order:
//   kEotHoldLandfall -- we have a LANDFALL payoff that wants the land entering on our turn (LandfallPayoffHeld);
//   kEotHoldLife     -- we cannot afford the 1 life (FetchLifeUnaffordable);
//   kEotHoldKnownTop -- we know cards on top of our library and care about them (MTG_FETCH_HOLD_KNOWN_TOP, DEFAULT ON
//                       by the USER's ruling; DecisionProvider::KnownTopWorthHolding on EotNextTurnView).
// A ONE-OPTION PRUNE of the crack-vs-hold choice in the provider layer; WHICH land is still searched among the ruled
// targets (RuledFetchPrune's order: basics first vs a nonbasic punisher, USER 2026-12-28 "not a hard prune").
enum EotFetchHold : int { kEotCrack = 0, kEotHoldLandfall = 1, kEotHoldLife = 2, kEotHoldKnownTop = 3 };
const char* EotFetchHoldName(int why);
bool EotFetchRuleOn();       // MTG_DUEL_EOT_FETCH_RULE, DEFAULT ON (the USER's rule); =0 -> the searched crack-vs-hold
bool FetchHoldKnownTopOn();  // MTG_FETCH_HOLD_KNOWN_TOP, DEFAULT ON (USER 2026-12-31); =0 -> no known-top exception
int EotFetchHoldOf(const GameState& s, int me, const OpponentProfile& opp, const DecisionProvider& prov);
// The landfall exception: a permanent `me` controls with a landfall TRIGGER (DefHasLandfallTrigger), or a card in hand
// that is one, or a spell whose effect reads a land having entered this turn (Searing Blaze's landfall_damage, the
// cast_lifegain_landfall condition) -- a payoff the fetched land feeds only if it enters on OUR turn.
bool LandfallPayoffHeld(const GameState& s, int me);
// The life exception, defined from the duel's public danger signals (kept narrow: the USER expects it to be rare).
// After paying, our life L-1 must stay ABOVE the opponent's visible reach on its next turn: OpposingBoardReach (every
// creature / animated permanent it controls attacks unblocked -- by its turn all are past summoning sickness --
// at CombatPowerOf, doubled for double strike; a tap-pinger counts its ping instead when larger) plus, while its deck
// pressures our life (OpponentProfile::pressures_life: Burn), kEotBurnAllowance for one burn spell from hand. Holding
// when L-1 <= reach + allowance. (A fetch at L <= 1 is never cracked: paying would lose.)
constexpr int kEotBurnAllowance = 3;   // one Lightning Bolt (the agent's constant, reported)
// s11fix-repro: OpposingBoardReach also counts a graveyard pinger (Grim Lavamancer, while its controller's graveyard holds
// two cards) and a planeswalker's face-damage loyalty ability (Chandra, Torch of Defiance's +1). FetchLifeUnaffordable:
// within the visible board's reach it always holds; in the burn allowance band only while holding can save the point
// (MTG_DUEL_EOT_LIFE_SAVE_ONLY, DEFAULT ON: not when a card in hand needs this fetch's mana on our coming turn --
// FetchManaNeededNextTurn, a count of our other sources + the land drop, colours not read).
int OpposingBoardReach(const GameState& s, int me);
bool EotLifeSaveOnlyOn();
bool FetchManaNeededNextTurn(const GameState& s, int me);
bool FetchLifeUnaffordable(const GameState& s, int me, const OpponentProfile& opp);
// Every card at a KNOWN position of `me`'s library (Library::KnownAt, the top 32; top first): what the owner placed.
std::vector<Card> KnownLibraryTop(const GameState& s, int me);
// The view of `me`'s coming turn the known-top heuristic reads: `me` active, its permanents untapped, its land drop open
// (the end-of-turn state still carries the last turn's land count and taps).
void EotNextTurnView(const GameState& s, int me, GameState& out);
}  // namespace duelprov
