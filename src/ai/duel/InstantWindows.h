#pragma once
// prunes-cyc item 4: THE SHARED INSTANT-WINDOW PRUNE CATEGORY (docs/design/duel-heuristic-prunes.md, "shared prune
// CATEGORIES, enabled per deck", USER 2026-12-30; USER 2026-12-31 prune item 12, verbatim: "Maybe on this, but it really
// depends. One of the cases where you don't want to hold back is when you think you can win now. Wraith should be cycled
// on our turn if we have a decent chance of hitting Emrakul with Cyclone so the opponent doesn't get to go again. etc.").
//
// PREMISE. On OUR turn, in a main phase, an INSTANT-SPEED card-flow use -- an instant draw / selection spell (the end-step
// window's own Draw class: Brainstorm, Brainsurge, ...) or a hand cycle -- is better made at the opponent's end step
// (the same mana untaps, we see their turn first, and mana held for a counter stays up), so the main-phase use is
// RESTRICTED away. Sorceries (Ponder) are out of scope: they have no other window.
// EXCEPTIONS (any one ADMITS the main-phase use; the search then still branches over it, the end-step option and the
// idle pass):
//   E1 win-now: the deck's own test says this use is part of a win attempt THIS turn (Cyclone: the go-off is this turn;
//      a creature cycle under a live Cyclone has a decent chance of walking into an extra-turn Eldrazi);
//   E2 land-drop dig: our land drop is open and no land is in hand (a main-phase draw can find this turn's land);
//   E3 floating mana: mana in our pool now (a ritual's) is gone by the end step;
//   E4 no end-step route: the opponent's end-step window would NOT offer this use (Cyclone's end-step cycling needs a
//      Cyclone on the battlefield, MTG_DUEL_CYCLE_NEEDS_REPLACER), so "defer" would mean "never".
// Responses (a cycle or instant in response to removal, at the opponent's casts) are separate windows and untouched.
// A lossy provider prune: each deck opts in (its provider calls AdmitOwnTurnUse from its own restriction hooks:
// OffersCastNow for the spells, SearchedCycleSources for the cycles) behind its own DEFAULT-OFF lever; never in human
// play. Cyclone is the first user (CycloneDuel, MTG_DUEL_INSTANT_WINDOWS).
struct GameState;
struct CardDefinition;

namespace instwin
{
enum class Use : unsigned char { InstantCast, Cycle };

// The deck's facts for one use (its provider fills them).
struct Facts
{
    bool win_now = false;          // E1
    bool end_step_offers = true;   // E4: false = the end step would not offer this use
};

// Is `d` in the category's scope for `u` (an instant end-step draw card; or a card with cycling)?
bool InScope(const CardDefinition& d, Use u);
// E2: our land drop is open and no land card is in hand.
bool LandDropDig(const GameState& s, int me);
// The premise + exceptions: true = the main-phase use stays a searched option. Out of scope or not our turn: always true.
// Called only from own-turn main-phase plan hooks.
bool AdmitOwnTurnUse(const GameState& s, int me, const CardDefinition& d, Use u, const Facts& f);

// THE WALK's HIT CHANCE (non-clairvoyant): the chance that the FIRST card from the top of `me`'s library passing `stop`
// (the walk stops there: for a creature cycler under Unpredictable Cyclone, the first creature) also passes `want`.
// Known library positions (Library::KnownAt) are read as known; at the first unknown position the answer is the share
// of `want` among the `stop` cards from there down (the library's CONTENTS are ours to know -- our decklist minus what
// is out -- only their order is hidden). 0 when no card passes `stop`.
double WalkHitChance(const GameState& s, int me, bool (*stop)(const CardDefinition&), bool (*want)(const CardDefinition&));
// The share the USER's "decent chance" is read at (an agent default, USER-owned).
constexpr double kDecentChance = 1.0 / 3.0;
// s12fix-levers #43 (set11 cIW, Stompy__Cyclone__00 r6 seq78 -> seq88/91): would the opponent's end-step window CAST this
// walk hit (opresp::WalkHitOffTurnCastable)? Both Ulamogs are not: their cast triggers act on the other side, so the
// window declines them to the bottom. A creature cycle under a live Cyclone whose walk may stop on such a hit therefore has
// NO equivalent end-step use (E4), and the main phase keeps it (where the Ulamog also gets its cast trigger and a blocker).
bool WalkHitEndStepCastable(const CardDefinition& d);
}  // namespace instwin
