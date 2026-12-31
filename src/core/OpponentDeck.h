#pragma once
// THE passive opponent's library and opening hand.
//
// Before this existed, `GoldFishRunner::SetupGame` gave the opponent exactly one thing -- a life
// total. `players[1].library` was empty from turn 0 and never filled, the opponent never became the
// active player so no draw step ever ran for them, and nothing anywhere in src/ wrote to
// `players[1]` except `.life`. That silently deleted a whole class of win condition: milling or
// decking the opponent could not win and could not even be ATTEMPTED, because there was no draw for
// them to fail. See docs/design/passive-opponent-no-library.md for how that presented -- a deck
// whose intended kill was "deck the opponent" measured 2.5 turns slower than the user expected,
// with nothing in any report pointing at why.
//
// Decks that observe opponent land development choose a real 60-card mainboard
// by seed % 50 from the frozen primary decklist pool. Other decks with opponent
// zone effects retain the established fixed list. The opponent stays passive.
// Every library card is a name-only placeholder; read its types from CardDatabase at use time.
#include "EnvFlags.h"
#include "GameState.h"
#include "DrawCap.h"
#include "OpponentDeckPool.h"
#include "LandAbilityLoss.h"
#include "../cards/CardDatabase.h"
#include "../ai/EngineFlags.h"   // FreeTurnHurdlesOn: the free-turn rule's cleanup floor
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace opponentdeck {

inline const DeckSpec& Selected(uint64_t seed) { return Pool()[seed % Pool().size()]; }
// The pool slot of the list named `name` (DeckSpec::name, e.g. "White Knights"), or -1.
inline int SlotOfList(const std::string& name)
{
    for (std::size_t i = 0; i < Pool().size(); ++i)
    { if (name == Pool()[i].name) { return static_cast<int>(i); } }
    return -1;
}
// The list actually dealt to players[1] (2HG may pick the second slot; see Deal).
inline const DeckSpec& Selected(const GameState& state) { return Pool()[state.opponent_slot % Pool().size()]; }

inline constexpr std::uint8_t kNoOpponentSlot = 0xFF;

// A pool list's total printed mana value (lands count 0). 2HG's targeted head is the list with the
// LOWER total (USER 2026-11-17: "mill should just target one opponent, probably the one that has
// cheaper cards in deck (lower total MV)"). Unknown names count 0. Computed once per slot.
inline int ListTotalManaValue(std::size_t slot)
{
    static const std::vector<int> kTotals = [] {
        std::vector<int> totals;
        for (const DeckSpec& spec : Pool())
        {
            int total = 0;
            for (const std::pair<const char*, int>& e : spec.cards)
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
                if (d != nullptr && !d->card.IsLand()) { total += e.second * d->card.m_mana_cost.ManaValue(); }
            }
            totals.push_back(total);
        }
        return totals;
    }();
    return slot < kTotals.size() ? kTotals[slot] : 0;
}

// 2HG's second list: a distinct slot drawn off a salted seed (the first is seed % 50, as for a
// single opponent).
inline std::size_t SecondSlot(uint64_t seed)
{
    const std::size_t n = Pool().size();
    const std::size_t a = seed % n;
    return (a + 1 + SaltSeed(seed, 0x2EADull) % (n - 1)) % n;
}
inline const std::vector<std::pair<const char*, int>>& FixedList()
{
    static const std::vector<std::pair<const char*, int>> kList = {
        {"Mountain", 8}, {"Forest", 8}, {"Island", 4}, {"Plains", 4},
        {"Birds of Paradise", 4}, {"Monastery Swiftspear", 4},
        {"Sinew Sliver", 4}, {"Venerable Knight", 4}, {"Goblin Guide", 4},
        {"Lightning Bolt", 4}, {"Swords to Plowshares", 4},
        {"Ponder", 4}, {"Sol Ring", 4},
    };
    return kList;
}
inline const std::vector<std::pair<const char*, int>>& List(uint64_t seed,
                                                             bool use_diverse_pool = false)
{ return use_diverse_pool ? Selected(seed).cards : FixedList(); }

// Cards drawn into the opponent's opening hand. Seven, like anybody else's; its
// deterministic land policy does not include mulligans.
inline constexpr int kOpeningHandSize = 7;

// Numbers assigned to the opponent's cards, offset far above any deck's own numbering so an
// opponent card can never be confused with ours in a log, a reveal, or a viewer click. Player 0's
// numbering is per-deck and dense from 1; nothing in the engine numbers past a few hundred.
inline constexpr int kNumberBase = 100000;
static_assert(kNumberBase == Card::kFirstCardBandNumber, "Card::IsTokenNumber's card band starts at the opponent deck");
// 2HG's second head: its own band, still >= kNumberBase so every "is an opponent card" test holds.
inline constexpr int kNumberBase2 = 110000;

// Deal the library and opening hand. No-op for decks that neither touch those
// zones nor observe the opponent's land development.
//
// The shuffle takes a DERIVED seed through a dedicated salt, and that detail is what makes this a
// non-event for existing decks: Library::Shuffle takes an EXPLICIT seed rather than drawing from a
// shared RNG stream, so dealing a second library cannot perturb player 0's permutation by a single
// card. (Had it been a shared stream this change would have moved every deck's baseline and cost a
// full three-tier GT rebaseline.)
//
// heads >= 2 (2HG, pool decks only): a second list goes to the land-only second head
// (GameState::opponent2_*), and players[1] -- the head every library/hand effect addresses -- holds
// whichever of the two has the lower total mana value (ListTotalManaValue). heads == 1 is exactly
// the single-opponent deal.
//
// slot_override / slot2_override (>= 0, pool decks only) pin the dealt list(s) instead of deriving them
// from the seed; the seed still drives the shuffles, and the 2HG lower-total-MV rule still decides which
// pinned list is the targeted head. Only the scenario harness pins (a fixture's `opponent_list`): a real
// game always takes its lists from the seed.
inline void Deal(GameState& state, bool needed, uint64_t seed, bool use_diverse_pool = false,
                 int heads = 1, int slot_override = -1, int slot2_override = -1)
{
    if (!needed) { return; }

    Player& opp = state.players[1];
    int number  = kNumberBase;
    const std::size_t n_pool = Pool().size();
    std::size_t slot = (use_diverse_pool && slot_override >= 0)
        ? static_cast<std::size_t>(slot_override) % n_pool : seed % n_pool;
    const bool two_heads = use_diverse_pool && heads >= 2;
    std::size_t slot2 = !two_heads ? slot
        : slot2_override >= 0 ? static_cast<std::size_t>(slot2_override) % n_pool
        : slot_override >= 0 ? (slot + 1 + SaltSeed(seed, 0x2EADull) % (n_pool - 1)) % n_pool
        : SecondSlot(seed);
    if (two_heads && ListTotalManaValue(slot2) < ListTotalManaValue(slot)) { std::swap(slot, slot2); }
    state.opponent_slot = static_cast<std::uint8_t>(slot);
    const std::vector<std::pair<const char*, int>>& list
        = use_diverse_pool ? Pool()[slot].cards : FixedList();
    for (const std::pair<const char*, int>& entry : list)
    {
        for (int i = 0; i < entry.second; ++i)
        {
            Card c;
            c.m_name = entry.first;
            c.RehashName();
            c.m_number = number++;
            opp.library.push_back(c);
        }
    }

    // 0xDEC7 ("deck"): any nonzero constant works -- what matters is that it is NOT the opening
    // salt, so the two shuffles are independent realisations of the same game seed.
    opp.library.Shuffle(SaltSeed(seed, 0xDEC7ull));

    // A flat 7. Their deterministic policy does not mulligan; the hand exists
    // for land plays and discard effects.
    for (int i = 0; i < kOpeningHandSize && !opp.library.empty(); ++i)
    {
        opp.hand.push_back(opp.library.front());
        opp.library.erase(opp.library.begin());
    }

    // SET LAST, AND ONLY HERE. The flag means "a library was actually dealt", so the ONLY code that
    // may raise it is the code that fills the zone. This is not tidiness -- it closes the
    // empty-is-not-absent trap structurally. It was previously set by StampDeckTraits, and the
    // scenario harness calls StampDeckTraits WITHOUT calling SetupGame: every EDF fixture came up
    // with the flag true and the library empty, so the very first end-of-turn draw decked the
    // opponent and two fixtures that assert "no win" reported wins on turns 3 and 5. Any future
    // caller that builds a GameState by hand now simply gets the old, safe model.
    state.opponent_library_dealt = true;
    state.opponent_plays_lands = use_diverse_pool;

    if (two_heads)
    {
        // The second head's own library, numbered in its own band, on its own salted shuffle.
        int number2 = kNumberBase2;
        for (const std::pair<const char*, int>& entry : Pool()[slot2].cards)
        {
            for (int i = 0; i < entry.second; ++i)
            {
                Card c;
                c.m_name = entry.first;
                c.RehashName();
                c.m_number = number2++;
                state.opponent2_library.push_back(c);
            }
        }
        state.opponent2_library.Shuffle(SaltSeed(seed, 0x2EAD2ull));
        for (int i = 0; i < kOpeningHandSize && !state.opponent2_library.empty(); ++i)
        {
            state.opponent2_hand.push_back(state.opponent2_library.front());
            state.opponent2_library.erase(state.opponent2_library.begin());
        }
        state.opponent2_slot = static_cast<std::uint8_t>(slot2);
    }
}

inline bool HasSecondHead(const GameState& state) { return state.opponent2_slot != kNoOpponentSlot; }

struct LandPlayResult
{
    bool played = false;
    bool searched = false;
    std::string land_name;
    std::string fetched_name;
    // What the land's entry did, in order, for the play-event sink ("enters as Turntimber, Serpentine
    // Wood (tapped)", "returns Forest to hand", "sacrifices Swamp", "gains 2 life"). Empty for a plain land.
    std::vector<std::string> notes;
    std::vector<std::string> fetched_notes;   // the same, for the land a fetch put onto the battlefield
    // ETB life gains (source name, amount) the caller applies through OpponentGainsLife after its events.
    std::vector<std::pair<std::string, int>> life_gains;
};

// 2HG HEAD OWNERSHIP. Both heads' permanents sit on the shared battlefield under controller 1; which
// head a card belongs to is its card-number band (Deal numbers head 1 from kNumberBase, head 2 from
// kNumberBase2). Anything else under controller 1 (a card of ours they gained, an untracked token, a
// hand-built test card) counts as head 1's: the targeted head that every single-opponent effect addresses.
inline constexpr int kHeadBandWidth = 10000;
inline int HeadOfNumber(int number)
{ return (number >= kNumberBase2 && number < kNumberBase2 + kHeadBandWidth) ? 2 : 1; }
inline bool HeadControls(const Permanent& p, int head)
{ return p.controller_index == 1 && HeadOfNumber(p.card.m_number) == head; }
// A nontoken land that head controls.
inline bool HeadControlsLand(const Permanent& p, int head)
{ return !p.is_token && p.card.IsLand() && HeadControls(p, head); }

// ORDER-CANONICAL PLACEMENT (MTG_OPP_LANDS_FRONT, DEFAULT ON; =0 restores push_back). The
// opponent's lands enter as ONE block at the FRONT of the shared battlefield, in their own arrival
// order, ahead of all of ours: the layout the legacy three-land board always had. push_back
// interleaved each opponent land between our permanents by the TURN we happened to cast them, so two
// lines reaching the same position ("cast X and Y on T2" vs "X on T2, Y on T3") differed in
// battlefield ORDER, and every order-exact consumer (FsOrderSig: the SimulateToEnd TT, FSL win lines,
// bp-enum plans, enumeration dedup) stopped sharing them. jumbo_regression_d5_s30001 gi11 (budget 0):
// the T1 decision's rollout work rose 3.2x over the legacy board. This is an identity fold, not a
// narrowing: each side's permanents keep their relative order, the board's contents are unchanged,
// and nothing holds a battlefield index across the opponent's turn (attachments, targets and linked
// exiles name card numbers), so only the interleave -- which no rule reads -- moves.
inline bool OpponentLandsFrontOn()
{
    static const bool v = EnvOn("MTG_OPP_LANDS_FRONT", true);   // DEFAULT ON; =0 disables
    return v;
}

// PlayLeftmostLandFrom / PlayLeftmostLand -- the land policy itself -- live in SpellEffects.h, beside
// ResolvePassiveOpponentLandTurn: a land's entry (an MDFC's land face, a Karoo bounce, Lake of the Dead's
// replacement, an enters-tapped condition, an ETB life gain) reads the shared land helpers defined there.

// The opponent's DRAW, simulated at the end of each of OUR turns.
//
// There is no opponent turn to hang it on: the goldfish takes every turn and the opponent never
// becomes the active player, so GameEngine::DrawStep never runs for them. End-of-our-turn is the
// faithful slot either way -- on the play, their turn N follows our turn N; on the draw, their turn
// N+1 follows our turn N, and their turn 1 (where THEY are on the play) correctly draws nothing.
//
// It is also what makes the win turn come out right, with no special-casing anywhere. The user's
// rule (2026-09-02): "the win turn for the case where the opponent decks out should be listed as
// your last turn ... because the user doesn't get any main phases." Firing here sets
// opponent_decked while state.turn_number is still OUR turn, so the caller's ordinary win check
// reports that turn.
//
// Called from BOTH worlds -- the executor's end step and the rollout's turn boundary. A draw the
// rollout does not simulate is a deck-out the search cannot SEE, which leaves an executor that
// recognises a win it never steers toward: the Dragonstorm go-off failure exactly.
// 2HG's second head draws for its notional turn too. Running ITS library out is a loss for the
// team as well (CR 810.8a: a team loses when either player loses), on the same next-draw rule as
// head 1. Draw caps and Howling Mine address players[1] only (a stated limit of the land-only head).
inline void SecondHeadDraw(GameState& state)
{
    if (!HasSecondHead(state) || state.opponent_decked) { return; }
    if (state.opponent2_library.empty()) { state.opponent_decked = true; return; }
    state.opponent2_hand.push_back(state.opponent2_library.front());
    state.opponent2_library.erase(state.opponent2_library.begin());
}

inline void EndOfTurnDrawHead1(GameState& state);
inline void EndOfTurnDraw(GameState& state)
{
    EndOfTurnDrawHead1(state);
    SecondHeadDraw(state);
}

inline void EndOfTurnDrawHead1(GameState& state)
{
    if (!state.opponent_library_dealt || state.opponent_decked) { return; }
    // The per-turn draw cap (core/DrawCap.h): this is the first draw of THEIR turn (drawcap::TurnBoundary
    // opened it), so it never binds today; tested first because an ignored draw is no deck-out.
    if (drawcap::Blocks(state, 1)) { return; }
    Player& opp = state.players[1];
    if (opp.library.empty())
    {
        // CR 104.3c: a player who would draw from an empty library loses the game the next time a
        // player would receive priority. Nothing here can respond, so it is immediate.
        //
        // NOTE the asymmetry with TakeFromTop below: running the library OUT is not the loss, being
        // ASKED to draw from it is. So the last card is drawn normally and the deck-out lands on the
        // NEXT draw -- one turn later. Do not "simplify" these two into one empty-check.
        state.opponent_decked = true;
        return;
    }
    opp.hand.push_back(opp.library.front());
    opp.library.erase(opp.library.begin());
    // Counted for the cap only (a Howling Mine draw that follows on their turn is their second). Deck-gated:
    // every other deck leaves the opponent's count untouched, exactly as before.
    if (state.deck_has_draw_cap) { ++opp.cards_drawn_this_turn; }
}

// The passive opponent's cleanup, after all of its notional draws and end-step effects.
// It makes no discard decisions: repeatedly move the first card in hand to its graveyard.
// Keeping this separate from EndOfTurnDraw also covers extra draws such as Howling Mine.
//
// THE HAND'S TWO SIDES under the free-turn rule (USER 2026-11-22: "I guess a MDFC that is both should count as
// whatever you have less of."). Shared by the lock (core/FreeTurns.h HeadLocked), the opening-hand hurdles and the
// cleanup floor below, so the three can never disagree. Every card that is not a spell//land MDFC counts by its
// front face; then each MDFC joins whichever side is SMALLER at that point, a TIE going to NONLAND (agent reading,
// reported to the USER 2026-11-22: an opponent with lands out would cast the spell side, so a tie read as a land
// could lock an opponent that is not locked; read as a nonland it never can). So an MDFC fills an empty side:
// {Bolt, MDFC} is 1 land + 1 nonland; {Mountain, MDFC} likewise; a hand holding only {MDFC} is 0 lands + 1 nonland
// (the tie).
struct HandSides { int lands = 0; int nonlands = 0; };
// A spell//land modal double-faced card: a nonland front whose back face is a land (Turntimber Symbiosis).
inline bool IsSpellLandMdfc(const CardDefinition* def)
{
    if (def == nullptr || def->card.IsLand() || def->params.mdfc_back_name.empty()) { return false; }
    const CardDefinition* back = CardDatabase::Instance().Lookup(def->params.mdfc_back_name);
    return back != nullptr && back->card.IsLand();
}
inline bool HandCardIsLandFront(const Card& c)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
    return d != nullptr ? d->card.IsLand() : c.IsLand();
}
// skip: an index to leave out (the cleanup's "what if this card were shed"), or -1.
inline HandSides CountHandSides(const std::vector<Card>& hand, int skip = -1)
{
    HandSides h;
    int mdfcs = 0;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        if (i == skip) { continue; }
        const Card& c = hand[static_cast<std::size_t>(i)];
        if (IsSpellLandMdfc(CardDatabase::Instance().LookupCached(c))) { ++mdfcs; }
        else if (HandCardIsLandFront(c)) { ++h.lands; }
        else { ++h.nonlands; }
    }
    for (; mdfcs > 0; --mdfcs) { if (h.lands < h.nonlands) { ++h.lands; } else { ++h.nonlands; } }
    return h;
}

// ---- IONA, SHIELD OF EMERIA: "Your opponents can't cast spells of the chosen color." (Wild Pair; USER 2026-12-25) ----
// USER, VERBATIM: "Actually I disagree on Iona. I think we need to model her blocking the opponents cards of a particular
// colour. If that locks them fully, then it is a true lock." and then "For Iona I don't think we need to search her
// colour. You can choose the best one against the opponent based on cards in their deck and call it a day. Anything else
// is clairvoyance and okay to skip."
// THE PICK is therefore ONE colour, a pure function of the dealt opponent DECKLIST(S) -- never of the hand, the library
// order or the board (that would be clairvoyance): the colour that blocks the most NONLAND copies in the list (a
// multicoloured card counts for each of its colours, CR 105.2; a colourless card for none; a card the database does not
// know counts for none), ties W, U, B, R, G. 2HG: both heads' lists summed (Iona stops every opponent). Since the lists are
// fixed for the game, the pick is the same whenever an Iona enters: nothing is stored, searched, or folded. -1 = no pick
// (no dealt pool list: the fixed list never reaches the lock, LockHolds needs opponent_plays_lands).
inline const std::array<int, 5>& NonlandColourCopies(std::size_t slot)
{
    static const std::vector<std::array<int, 5>> kCounts = [] {
        std::vector<std::array<int, 5>> out;
        for (const DeckSpec& spec : Pool())
        {
            std::array<int, 5> n{};
            for (const std::pair<const char*, int>& e : spec.cards)
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(std::string(e.first));
                if (d == nullptr || d->card.IsLand()) { continue; }
                for (int k = 0; k < 5; ++k)
                { if (d->card.HasColor(static_cast<Color>(k))) { n[static_cast<std::size_t>(k)] += e.second; } }
            }
            out.push_back(n);
        }
        return out;
    }();
    static const std::array<int, 5> kNone{};
    return slot < kCounts.size() ? kCounts[slot] : kNone;
}
inline int OpponentCastBlockPickColor(const GameState& state)
{
    if (!state.opponent_plays_lands) { return -1; }
    std::array<int, 5> n = NonlandColourCopies(state.opponent_slot);
    if (HasSecondHead(state))
    {
        const std::array<int, 5>& m = NonlandColourCopies(state.opponent2_slot);
        for (std::size_t k = 0; k < 5; ++k) { n[k] += m[k]; }
    }
    int best = 0;
    for (int k = 1; k < 5; ++k) { if (n[static_cast<std::size_t>(k)] > n[static_cast<std::size_t>(best)]) { best = k; } }
    return best;
}
// The colour mask (Card::Bit) the opponent cannot cast RIGHT NOW: the pick while WE control a permanent with
// opponents_cant_cast_chosen_color (Iona), else 0. Read only where the free-turn rule asks what the opponent could cast.
inline std::uint32_t OpponentCastBlockedMask(const GameState& state)
{
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.opponents_cant_cast_chosen_color) { continue; }
        const int k = OpponentCastBlockPickColor(state);
        return k >= 0 ? Card::Bit(static_cast<Color>(k)) : 0u;
    }
    return 0u;
}
// The mask a deck MAY impose this game: the pick whenever the deck holds such a card at all
// (GameState::deck_has_opp_cast_color_block), whether or not it is on the battlefield yet -- for the reachable-lock
// certificate, which must hold for the rest of our turn (an Iona cast later this turn blocks the colour by the time the
// opponent's turn ends). Conservative: it can only remove nonlands from the certificate's evidence.
inline std::uint32_t OpponentCastMayBlockMask(const GameState& state)
{
    if (!state.deck_has_opp_cast_color_block) { return 0u; }
    const int k = OpponentCastBlockPickColor(state);
    return k >= 0 ? Card::Bit(static_cast<Color>(k)) : 0u;
}
// Is this opponent card's (front-face) spell blocked by `mask`? A land front never is (playing a land is not casting).
inline bool CastBlockedBy(const CardDefinition* d, std::uint32_t mask)
{
    return mask != 0 && d != nullptr && !d->card.IsLand() && (d->card.m_color_mask & mask) != 0;
}
// CountHandSides under a cast block: a plain nonland the block stops is not a castable nonland (it is left out); a
// spell//land MDFC whose spell face is blocked can still be PLAYED as its land face, so it counts as a land. mask 0 ==
// CountHandSides exactly.
inline HandSides CountHandSidesUnderBlock(const std::vector<Card>& hand, std::uint32_t mask)
{
    if (mask == 0) { return CountHandSides(hand); }
    HandSides h;
    int mdfcs = 0;
    for (const Card& c : hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (IsSpellLandMdfc(d)) { if (CastBlockedBy(d, mask)) { ++h.lands; } else { ++mdfcs; } }
        else if (HandCardIsLandFront(c)) { ++h.lands; }
        else if (!CastBlockedBy(d, mask)) { ++h.nonlands; }
    }
    for (; mdfcs > 0; --mdfcs) { if (h.lands < h.nonlands) { ++h.lands; } else { ++h.nonlands; } }
    return h;
}

// THE FREE-TURN FAIRNESS CHECKS' MANA (core/FreeTurns.h SireDeployablePermanent; AnnihilatorWouldKeepPermanent below).
// One head's lands on the battlefield (its card-number band; a land token counts, a land is a land) and, per colour,
// how many of them produce it. A card is castable with that when its mana value <= the land count and each coloured
// pip is covered by that many lands producing the colour (an X is 0; a hybrid pip counts its first colour, as
// ManaCost stores it). A CHECK only, for a passive opponent that never casts.
struct HeadMana { int lands = 0; std::array<int, 5> sources{}; };
inline HeadMana HeadManaOf(const GameState& state, int head)
{
    HeadMana m;
    for (const Permanent& p : state.battlefield)
    {
        if (!HeadControls(p, head) || !p.card.IsLand()) { continue; }
        ++m.lands;
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        for (Color c : d->params.produces)
        {
            const int k = static_cast<int>(c);
            if (k >= 0 && k < 5) { ++m.sources[static_cast<std::size_t>(k)]; }
        }
    }
    return m;
}
inline bool CastableWith(const CardDefinition* d, const HeadMana& m)
{
    if (d == nullptr) { return false; }
    const ManaCost& c = d->card.m_mana_cost;
    if (c.ManaValue() > m.lands) { return false; }
    return c.white <= m.sources[0] && c.blue <= m.sources[1] && c.black <= m.sources[2] && c.red <= m.sources[3]
        && c.green <= m.sources[4];
}
// MTG_FREE_TURN_ANNIHILATOR_FAIR (USER 2026-11-22: "apply the same rule to Annihilator if even just to check if it
// would make enough sacrifice targets to keep a permanent"). Called by ApplyAnnihilator BEFORE the sacrifice, with
// the annihilator total: does the sacrifice take EVERY opposing permanent (real <= total), while a real opponent that
// had cast the nonland PERMANENT cards in its hand it could afford (CastableWith its head's lands; MDFCs by their
// front face, the placeholder sorcery never) would have had more than `total` permanents, so kept one? Both heads
// (2HG: the defending team's shared board; each hand on its own head's lands). A check only: no state changes.
inline bool AnnihilatorWouldKeepPermanent(const GameState& state, int total, int defender_head = 0)
{
    int real = 0;
    for (const Permanent& p : state.battlefield)
    { if (defender_head == 0 ? p.controller_index == 1 : HeadControls(p,defender_head)) { ++real; } }
    if (real > total) { return false; }   // it keeps a real permanent: the lock check reads the board as usual
    int virt = 0;
    const std::uint32_t block = OpponentCastBlockedMask(state);   // Iona: a blocked colour could not have been cast
    auto count_hand = [&](const std::vector<Card>& hand, int head) {
        const HeadMana m = HeadManaOf(state, head);
        for (const Card& c : hand)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || d->card.IsLand() || !d->card.IsPermanentCard()) { continue; }
            if (CastableWith(d, m) && !CastBlockedBy(d, block)) { ++virt; }
        }
    };
    if (defender_head == 0 || defender_head == 1) { count_hand(state.players[1].hand, 1); }
    if ((defender_head == 0 || defender_head == 2) && HasSecondHead(state))
    { count_hand(state.opponent2_hand, 2); }
    return real + virt > total;
}

// UNDER THE FREE-TURN RULE (FreeTurnHurdlesOn AND the deck's lock trait, GameState::deck_has_free_turn) the cleanup
// discards the MORE COMMON kind (USER 2026-11-22: "The opponent should discard whichever is more common between lands
// and nonlands including hand and field I suppose. (not counting the creature tokens) That should avoid any weirdness
// as we will try to keep the thing we might be missing."). Before EVERY discard: count lands vs nonlands over the
// head's hand AND its battlefield (creature tokens excluded); an MDFC in hand joins the smaller side (CountHandSides'
// rule, ties to nonland). Discard the OLDEST hand card of the more common kind; an exact tie discards a LAND (agent
// default, the earlier lands-first order; surfaced to the USER). A kind with no plain card in hand falls to the oldest
// MDFC, then to the oldest card. Replaces the two-nonland floor (a46be7cb2) and the lands-first order (9791b0c70).
// Plain oldest-first shed the opening hand's nonlands once one of OUR cards grew the opponent's hand past seven
// (Goblin Guide's reveal, Howling Mine), so a land-heavy list kept a hand of lands only and "locked" with no lock card
// in play (Burn s3664 gi661). Off the rule, and for every deck without the lock trait: oldest first, as ever.
// The KIND the by-kind rule sheds for `head` (true = a land): the count over its hand AND battlefield described above.
// Split out of CleanupShedIndex (Planeswalkers batch D, a pure refactor) so an effect-forced choice that may also take a
// PERMANENT (Nicol Bolas, Dragon-God +1) reads the same kind.
inline bool CleanupShedsLand(const GameState& state, const std::vector<Card>& hand, int head)
{
    int lands = 0, nonlands = 0, mdfcs = 0;
    for (const Card& c : hand)
    {
        if (IsSpellLandMdfc(CardDatabase::Instance().LookupCached(c))) { ++mdfcs; }
        else if (HandCardIsLandFront(c)) { ++lands; }
        else { ++nonlands; }
    }
    for (const Permanent& p : state.battlefield)
    {
        if (!HeadControls(p, head)) { continue; }
        if (p.card.IsLand()) { ++lands; }
        else if (p.is_token && p.card.IsCreature()) { continue; }   // "not counting the creature tokens"
        else { ++nonlands; }
    }
    for (; mdfcs > 0; --mdfcs) { if (lands < nonlands) { ++lands; } else { ++nonlands; } }
    return lands >= nonlands;   // tie -> a land (agent default)
}
inline int CleanupShedIndex(const GameState& state, const std::vector<Card>& hand, int head, bool by_kind)
{
    if (!by_kind || hand.empty()) { return 0; }
    const bool shed_land = CleanupShedsLand(state, hand, head);
    int mdfc_at = -1;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        const Card& c = hand[static_cast<std::size_t>(i)];
        if (IsSpellLandMdfc(CardDatabase::Instance().LookupCached(c))) { if (mdfc_at < 0) { mdfc_at = i; } continue; }
        if (HandCardIsLandFront(c) == shed_land) { return i; }
    }
    return mdfc_at >= 0 ? mdfc_at : 0;
}
// Returns the number of cards discarded (both heads): each one is an opponent DISCARD (CR 514.1, 701.8), so both
// callers (GameEngine's opponent turn and its rollout twin) hand the count to FireOpponentDiscardWatchers (Tourach,
// Dread Cantor). Kept here rather than calling the watcher: this header must not include SpellEffects.h.
inline int EndOfTurnCleanup(GameState& state)
{
    if (!state.opponent_library_dealt || state.opponent_decked) { return 0; }
    Player& opp = state.players[1];
    const bool by_kind = FreeTurnHurdlesOn() && state.deck_has_free_turn;
    int shed = 0;
    while (opp.hand.size() > 7)
    {
        const int at = CleanupShedIndex(state, opp.hand, 1, by_kind);
        opp.graveyard.push_back(opp.hand[static_cast<std::size_t>(at)]);
        opp.hand.erase(opp.hand.begin() + at);
        ++shed;
    }
    // The second head discards the same way (into no modelled zone: nothing reads it).
    while (state.opponent2_hand.size() > 7)
    {
        const int at = CleanupShedIndex(state, state.opponent2_hand, 2, by_kind);
        state.opponent2_hand.erase(state.opponent2_hand.begin() + at);
        ++shed;
    }
    return shed;
}

// Legacy decks project a library emptied during our turn as a win on the
// opponent's imminent draw. Native Triad permits extra turns and foreign-owner
// graveyard refills before that draw, so only an actually failed draw is a loss.
inline bool ProjectsEmptyLibraryLoss(const GameState& state)
{ return !state.triad_rules_observable; }

// THE mill / exile-from-library primitive: take `n` cards off the top of the opponent's library
// into the shared exile zone (CR 406.1). Returns the number actually taken.
//
// Every effect that removes cards from the opponent's library must go through here, because of the
// second half: emptying the library **immediately** sets `opponent_decked`.
//
// For legacy non-Triad states this is a same-turn projection, not the CR rule
// (running out is not a loss; being asked to draw from empty is). It is exact under that old model, and the difference matters enormously to the search. Our turn always ends
// with their draw, and nothing can refill the zone, so a library emptied at any point during turn T
// loses them the game at the end of turn T -- the same win turn either way. Setting the flag at
// empty-time is what lets the SEARCH see it: `wins_this_turn`, the go-off short-circuit and every
// mid-turn OpponentHasLost check run before that end-of-turn draw, so deferring the flag would make
// a mill kill invisible to every within-turn win check and the search would never steer toward it.
// Native Triad states do not apply that projection (see ProjectsEmptyLibraryLoss).
// That is precisely the Dragonstorm go-off that executed as a kill zero times.
inline int TakeFromHeadTop(GameState& state, int n, int head)
{
    if (!state.opponent_library_dealt || n <= 0
        || (head != 1 && !(head == 2 && HasSecondHead(state)))) { return 0; }
    auto& library = head == 2 ? state.opponent2_library : state.players[1].library;
    int taken = 0;
    for (; taken < n && !library.empty(); ++taken)
    {
        state.exile.push_back(library.front());
        library.erase(library.begin());
    }
    if (library.empty() && ProjectsEmptyLibraryLoss(state)) { state.opponent_decked = true; }
    return taken;
}
inline int TakeFromTop(GameState& state, int n)
{ return TakeFromHeadTop(state,n,1); }

// Literal mill: cards move from the opponent's library into their graveyard.
// Keep the same immediate deck-out projection as TakeFromTop: the passive
// opponent's next draw is unavoidable before our next turn.
namespace detail {
// Defined beside the owned graveyard-entry dispatcher, without importing
// SpellEffects.h into this passive-opponent header.
int MillNativeToGraveyard(GameState& state, int n);
}
inline int MillToGraveyard(GameState& state, int n)
{
    if (!state.opponent_library_dealt || n <= 0) { return 0; }
    if (state.triad_rules_observable) { return detail::MillNativeToGraveyard(state,n); }
    Player& opp = state.players[1];
    int milled = 0;
    for (; milled < n && !opp.library.empty(); ++milled)
    {
        opp.graveyard.push_back(opp.library.front());
        opp.library.erase(opp.library.begin());
    }
    if (opp.library.empty() && ProjectsEmptyLibraryLoss(state)) { state.opponent_decked = true; }
    return milled;
}

// THE forced-draw primitive: the opponent draws `n` cards ("Target player draws X cards" aimed at
// them -- Stroke of Genius). Returns the number actually drawn. Called from BOTH worlds through the
// one shared resolver (PerformDrawX, SpellEffects.h), never open-coded.
//
// Two ways this decks them, and both set `opponent_decked` HERE, at resolution:
//   * n > library: they are asked to draw from an empty library, which is the rules loss itself
//     (CR 121.4 / 104.3c, checked as a state-based action, CR 704.5b, the next time a player would
//     receive priority -- i.e. immediately after this spell resolves).
//   * n == library: the library is EMPTY but nobody has drawn from it yet. That is not the CR loss,
//     but under this model it is the SAME win on the SAME turn, for exactly TakeFromTop's reason:
//     our turn always ends with EndOfTurnDraw, nothing can refill the zone, so the loss lands at the
//     end of THIS turn -- and the reported win turn is this turn either way (EndOfTurnDraw fires
//     while turn_number is still ours). Setting the flag now is what lets every within-turn win
//     check (wins_this_turn, the go-off short-circuit, the rollout's OpponentHasLost) SEE the kill.
//     So the minimal lethal X is max(1, library) -- one card less than "library + 1".
// Native Triad requires the first case: n == library alone is not a failed draw.
// n <= 0 (an X = 0 cast) draws nothing and decks nobody, even against an empty library: no draw was
// asked for. Inert when no library was dealt (the empty-is-not-absent trap, see Deal).
inline int ForcedDraw(GameState& state, int n)
{
    if (!state.opponent_library_dealt || n <= 0) { return 0; }
    // The per-turn draw cap (core/DrawCap.h): draws past it are IGNORED, so they neither fill the hand nor
    // ask for a card from an empty library. n is the identity for every deck without a cap card.
    n = drawcap::Allowed(state, 1, n);
    if (n <= 0) { return 0; }
    Player& opp = state.players[1];
    int drawn = 0;
    for (; drawn < n && !opp.library.empty(); ++drawn)
    {
        opp.hand.push_back(opp.library.front());
        opp.library.erase(opp.library.begin());
    }
    if (state.deck_has_draw_cap) { opp.cards_drawn_this_turn += drawn; }
    if (drawn < n || (opp.library.empty() && ProjectsEmptyLibraryLoss(state)))
    { state.opponent_decked = true; }
    return drawn;
}

// Wheel of Fortune says each player draws, so the second 2HG head draws too.
// Its hand and library are separate from the targeted head's zones.
inline int ForcedDrawSecondHead(GameState& state, int n)
{
    if (!HasSecondHead(state) || n <= 0) { return 0; }
    int drawn = 0;
    for (; drawn < n && !state.opponent2_library.empty(); ++drawn)
    {
        state.opponent2_hand.push_back(state.opponent2_library.front());
        state.opponent2_library.erase(state.opponent2_library.begin());
    }
    if (state.opponent2_library.empty()) { state.opponent_decked = true; }
    return drawn;
}

// The smallest X that decks the opponent through ForcedDraw this turn, or 0 when no X can (no
// library dealt, or they are already decked). Shared by the enumerator's lethal-X sizing and the
// provider's prune, so the two cannot disagree about what "lethal" means.
inline int ForcedDrawLethalX(const GameState& state)
{
    if (!state.opponent_library_dealt || state.opponent_decked) { return 0; }
    const int lib = static_cast<int>(state.players[1].library.size());
    // Under a per-turn draw cap only the draws they may still make this turn count: no X decks them
    // when the library holds more than that (ForcedDraw ignores the rest).
    const int lethal = ProjectsEmptyLibraryLoss(state) ? std::max(1, lib) : lib + 1;
    if (drawcap::Allowed(state, 1, lethal) < lethal) { return 0; }
    return lethal;
}

} // namespace opponentdeck
