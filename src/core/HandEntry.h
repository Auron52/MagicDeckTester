#pragma once
#include "GameState.h"
#include "../cards/CardDatabase.h"
#include "DrawCap.h"
#include "EnvFlags.h"
#include "DuelHooks.h"
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

// ================================================================================================
// ONE CHOKE POINT FOR EVERY CARD THAT ENTERS A HAND
// ================================================================================================
//
// WHY THIS EXISTS. A breakpoint exists so the turn can be re-decided once new castable material
// appears. The engine used to decide whether to arm one by asking **"what card was CAST?"** -- a
// hand-maintained taxonomy of CAUSES, one bit per card class (DrawUntilNonland, cascade_max_mv,
// stages_cards, impulse_exile, tutor_to_hand, etb_dig_count, ...). The thing it approximates -- "a
// card became available mid-phase" -- is an EFFECT. Every time the two drift apart a line becomes
// unreachable at ANY depth or budget, and the failure is SILENT: the game still plays a sensible
// turn, and no win-turn average says "we drew a card with mana open and did not cast it."
//
// USER, 2026-09-19: *"So that way there is no question about when the breakpoints should open. It
// is exactly when there are NEW OPTIONS TO CONSIDER"* -- *"either hand status or ability status has
// changed"*. This header is the HAND half of that rule. (The ability half is the delta rule in
// TurnSolver::PostEntryActivationPending, MTG_BP_ABILITY_DELTA.)
//
// THE STRUCTURAL REASON THE TAXONOMY DRIFTED, and what this fixes: `hand.push_back(...)` was
// open-coded at 30 sites and no `EnterHand()` helper existed, so there was nowhere for the question
// to be asked once. Every new card that put a card in hand by a new route needed a human to
// remember to extend a whitelist in two files. Routing every site through here means the observation
// happens whether or not anyone remembered.
//
// SEE docs/design/breakpoints-should-key-on-hand-entry.md for the audit that motivates it -- all 30
// sites enumerated and classified, and the live instances (Goblin Lackey putting a Goblin Matron
// into play, whose ETB tutors into a hand nothing was watching).
//
// ------------------------------------------------------------------------------------------------
// WHAT THIS HEADER IS AND IS NOT
// ------------------------------------------------------------------------------------------------
//
// It is an OBSERVER, not a policy. `EnterHand` appends the card exactly as the open-coded
// `push_back` did -- the two overloads below preserve move-vs-copy at every call site, so this step
// is byte-identical on its own -- and additionally bumps a thread-local sequence number. Deciding
// what to DO about a hand entry stays where it already lives (TurnSolver's arming sites, AIEngine's
// second pass); this only makes the fact observable from one place.
//
// It does NOT live in GameState. The sequence is deliberately thread-local and outside the state:
// folding it into the state would change every state key, every dominance fold and every sim-key
// digest, for an instrument that no rule reads.
//
// ------------------------------------------------------------------------------------------------
// HOW THE SEQUENCE IS MEANT TO BE CONSUMED -- read this before writing a new consumer
// ------------------------------------------------------------------------------------------------
//
// `g_hand_entry_seq` is a MONOTONE COUNTER, and the only sound question to ask of it is
// *"is it the same value it was at point S?"*. Two properties make that safe and one makes the
// obvious stronger reading unsafe:
//
//   SOUND  -- `seq == seq_at_S` proves NO new material entered the active player's hand on this
//             thread since S. So it is a valid CHEAP PRE-FILTER in front of the exact test.
//   UNSOUND-- `seq != seq_at_S` does NOT prove this state's hand gained a card. The rollout
//             speculates on COPIES of GameState on the same thread, and an entry into a copy bumps
//             the same counter. So a changed sequence means "ask the exact question", never "arm".
//
// The exact question is `TurnSolver::HandGainedACard(before, state)`, a CONTENT diff on the live
// state, which is immune to speculation by construction because it reads the state object it was
// snapshotted from. The pairing is deliberate: the counter makes the common no-entry case O(1)
// instead of O(hand x snapshot), and the diff keeps the answer exact. Do not "optimise" the diff
// away.
//
// ------------------------------------------------------------------------------------------------
// WHICH ENTRIES COUNT AS NEW MATERIAL
// ------------------------------------------------------------------------------------------------
//
// Three reasons are deliberately excluded from the sequence, because arming on them would be arming
// where the option set did not change:
//
//   Opening     -- the opening hand and every mulligan redraw are game setup: there is no plan yet
//                  to re-decide. Routed anyway so the inventory of hand-entry routes is complete
//                  and auditable in one place, which is the whole point of a choke point.
//   DrawStep    -- the turn's draw happens BEFORE the main phase, so every plan is already
//                  enumerated against the drawn card. Arming here would re-solve a turn nobody had
//                  begun. (The audit's table has always had this row as "n/a".)
//   StagedMerge -- `staged_cards -> hand` at the top of a phase is BOOKKEEPING, not acquisition.
//                  The card was already castable as a staged card on the turn it was staged; moving
//                  it between two representations of the same availability is not a new option.
//
// Every other reason is new material. The enum is for the census and for future provider pruning
// (USER: *"Activated ability breakpoints could potentially be pruned by a provider heuristic"*);
// the arming decision reads only the `IsNewMaterial` split, so adding a reason cannot silently
// change play.
//
// ONLY THE ACTIVE PLAYER'S HAND bumps the sequence. `HandGainedACard` reads the active player's
// hand, so counting an opponent-side entry would create a pre-filter miss with no matching exact
// test -- a false "ask again", harmless but pointless. The goldfish opponent never reaches these
// routes today; the guard is so that it stays correct if one ever does.
// ================================================================================================

enum class HandEntryReason : uint8_t
{
    Opening,       // the opening hand / a mulligan redraw -- game setup; NOT new material
    DrawStep,      // the turn's draw step (CR 121) -- precedes the main phase; NOT new material
    Draw,          // a CR-121 draw during a phase: a cantrip, a cycle/sac dig, an ETB draw
    Reveal,        // reveal-and-put-into-hand (Treasure Hunt, Scrying Sheets, a declined free cast)
    Tutor,         // searched out of the library into hand
    Dig,           // look at the top N, take one (the rest bottomed / exiled)
    Stage,         // impulse / staged exile that lives in `hand` flagged m_is_staged
    Bounce,        // a permanent returned to its owner's hand
    Recur,         // graveyard to hand
    StagedMerge,   // bookkeeping: staged_cards -> hand at a phase boundary; NOT new material
    Countered,     // a spell countered to its owner's hand (Remand) -- the card left the hand when
                   // it was cast, so it is back, not new; the arming diff (HandGainedACard) sees its
                   // number in the pre-cast snapshot and does not call it new
    Count
};

inline const char* HandEntryReasonName(HandEntryReason r)
{
    switch (r)
    {
        case HandEntryReason::Opening:     return "opening     (opening hand / mulligan -- excluded)";
        case HandEntryReason::DrawStep:    return "draw_step   (the turn's draw -- excluded)";
        case HandEntryReason::Draw:        return "draw        (cantrip / dig / ETB draw)";
        case HandEntryReason::Reveal:      return "reveal      (Treasure Hunt / snow / free-cast decline)";
        case HandEntryReason::Tutor:       return "tutor       (library -> hand)";
        case HandEntryReason::Dig:         return "dig         (look at top N, take one)";
        case HandEntryReason::Stage:       return "stage       (impulse / staged exile)";
        case HandEntryReason::Bounce:      return "bounce      (permanent -> owner's hand)";
        case HandEntryReason::Recur:       return "recur       (graveyard -> hand)";
        case HandEntryReason::StagedMerge: return "staged_merge(bookkeeping -- excluded)";
        case HandEntryReason::Countered:   return "countered   (spell countered to hand -- Remand)";
        case HandEntryReason::Count:       break;
    }
    return "?";
}

// See "WHICH ENTRIES COUNT AS NEW MATERIAL" above. This is the ONLY thing the arming path reads
// off the reason, deliberately -- so adding a reason cannot change play by accident.
inline bool HandEntryIsNewMaterial(HandEntryReason r)
{
    return r != HandEntryReason::Opening
        && r != HandEntryReason::DrawStep
        && r != HandEntryReason::StagedMerge;
}

// THE SEQUENCE. Thread-local; see the consumption rules above. Never folded into a state key.
inline thread_local uint32_t g_hand_entry_seq = 0;

namespace handentry
{
    // MTG_HAND_ENTRY_CENSUS=1 -- "size the hole first" (the design doc's own discipline): how often
    // each route actually fires, per deck, so the scope of the arming change is a number rather
    // than an argument. Diagnostic only; the counters are atomics read by nothing but the report.
    inline bool CensusOn()
    {
        static const bool on = EnvOn("MTG_HAND_ENTRY_CENSUS");
        return on;
    }

    // Nesting depth of cast applies on this thread; see HandEntryCastScope below.
    inline thread_local int g_in_cast_apply = 0;

    struct Census
    {
        std::atomic<uint64_t> n[static_cast<int>(HandEntryReason::Count)]{};
        std::atomic<uint64_t> in_cast[static_cast<int>(HandEntryReason::Count)]{};
        ~Census()
        {
            if (!CensusOn()) { return; }
            uint64_t total = 0, material = 0, mat_in = 0;
            for (int i = 0; i < static_cast<int>(HandEntryReason::Count); ++i)
            {
                const uint64_t v = n[i].load(std::memory_order_relaxed);
                total += v;
                if (HandEntryIsNewMaterial(static_cast<HandEntryReason>(i)))
                { material += v; mat_in += in_cast[i].load(std::memory_order_relaxed); }
            }
            if (total == 0) { return; }
            std::fprintf(stderr,
                         "[hand-entry] %llu entries; %llu new material, of which %llu inside a cast"
                         " apply and %llu OUTSIDE it (%.2f%% -- the unarmed hole)\n",
                         static_cast<unsigned long long>(total),
                         static_cast<unsigned long long>(material),
                         static_cast<unsigned long long>(mat_in),
                         static_cast<unsigned long long>(material - mat_in),
                         material ? 100.0 * static_cast<double>(material - mat_in)
                                          / static_cast<double>(material) : 0.0);
            std::fprintf(stderr, "[hand-entry] %-52s %12s %12s %12s\n",
                         "route", "total", "in-cast", "OUTSIDE");
            for (int i = 0; i < static_cast<int>(HandEntryReason::Count); ++i)
            {
                const uint64_t v = n[i].load(std::memory_order_relaxed);
                if (v == 0) { continue; }
                const uint64_t c = in_cast[i].load(std::memory_order_relaxed);
                std::fprintf(stderr, "[hand-entry]   %-50s %12llu %12llu %12llu\n",
                             HandEntryReasonName(static_cast<HandEntryReason>(i)),
                             static_cast<unsigned long long>(v),
                             static_cast<unsigned long long>(c),
                             static_cast<unsigned long long>(v - c));
            }
        }
    };
    inline Census g_census;

    inline void Note(const GameState& state, int player_index, HandEntryReason why)
    {
        if (player_index == state.active_player_index && HandEntryIsNewMaterial(why))
        { ++g_hand_entry_seq; }
        if (CensusOn())
        {
            g_census.n[static_cast<int>(why)].fetch_add(1, std::memory_order_relaxed);
            if (g_in_cast_apply > 0)
            { g_census.in_cast[static_cast<int>(why)].fetch_add(1, std::memory_order_relaxed); }
        }
    }

    inline void NoteFirstDraw(GameState& state, int player_index, const Card& card,
                              HandEntryReason why)
    {
        if (!state.deck_has_miracle
            || (why != HandEntryReason::Draw && why != HandEntryReason::DrawStep)) { return; }
        Player& p = state.players[player_index];
        if (p.first_draw_card_number_this_turn != 0) { return; }
        p.first_draw_card_number_this_turn = card.m_number;
        // The trigger is inspected only after the enclosing draw effect finishes.
        p.pending_miracle_card_number = card.m_number;
    }
}

// THE SPLIT THAT SIZES THE HOLE. Today's arming can only see a hand entry that happens INSIDE a
// cast's apply window: both the param-keyed sites and the general site-10 rule hang off a
// before/after comparison bracketing one cast (`hand_at_cast` in the rollout, `rdb_hand` in the
// executor). An entry outside that window -- a combat-damage trigger, an activated ability, a death
// trigger, an upkeep put -- arms NOTHING, at any depth or budget.
//
// So `total - in_cast` is the size of the remaining hole, per route, per deck, and it is the number
// that decides how much of step 2 is worth building. The design doc asks for exactly this before
// the refactor ("Size the hole first ... a counter at the unarmed routes, run over all suite decks,
// says which of them actually fire and how often. That decides whether this is a Goblins fix or an
// everything fix"). Diagnostic only, and gated, so a ship config never touches the counter.
struct HandEntryCastScope
{
    const bool on;
    HandEntryCastScope() : on(handentry::CensusOn()) { if (on) { ++handentry::g_in_cast_apply; } }
    ~HandEntryCastScope()                            { if (on) { --handentry::g_in_cast_apply; } }
    HandEntryCastScope(const HandEntryCastScope&) = delete;
    HandEntryCastScope& operator=(const HandEntryCastScope&) = delete;
};

// THE CHOKE POINT. Two overloads rather than a by-value parameter so that a call site that moved
// still moves and one that copied still copies -- this step has to be byte-identical AND free.
// PUBLIC CARD KNOWLEDGE (duel NC only; duelhook::t_track_public): a card that enters the hand by a public route is known
// to the other side (Card::m_public_known); a private entry clears the mark. Tutor counts as public: every to-hand tutor
// in the gauntlet reveals (Idyllic Tutor, Beseech the Queen, Sylvan Scrying, Ranger-Captain, Living Wish, Cultivate).
inline void NotePublicEntry(Card& c, HandEntryReason why)
{
    if (!duelhook::t_track_public) { return; }
    switch (why)
    {
        case HandEntryReason::Reveal: case HandEntryReason::Tutor: case HandEntryReason::Stage:
        case HandEntryReason::Bounce: case HandEntryReason::Recur: case HandEntryReason::Countered:
        case HandEntryReason::StagedMerge:
            c.m_public_known = true; break;
        default:
            c.m_public_known = false; break;
    }
}
// MULLIGAN-KEEP EVIDENCE (duel NC, docs/design/duel-nc.md 7.9; duelhook::t_track_keep only): a private entry after the
// kept hand (a draw, a dig) is stamped Card::m_priv_hand and counted in Player::nc_priv_draws (the count is public: the
// other side sees each draw). An opening-hand entry is stamped later, only for the KEPT hand (StampKeptHand), so a
// rejected or bottomed card never carries the mark; a public entry clears it (the card is known, not sampled).
// A RETURN KEEPS ITS STAMP (set8 review G3 seq 29; MTG_NCKEEP_RETURN_STAMP, DEFAULT ON, =0 restores the clear). A card
// that comes BACK to the hand publicly -- countered to hand (Remand), a permanent bounced, a card recurred from the
// graveyard -- keeps whatever m_priv_hand it carried: the stamp is the card's provenance (it entered the hand privately
// once, and that entry is counted in n_open + d), and duel-nc.md 7.9.3's accounting counts "private-entry cards now known
// in hand" in m. Clearing it dropped the card from M, so the sampler invented a phantom put-back (x + 1), and it broke
// common random numbers across a window's candidates: Remand's leaf (the spell back in the known hand, unstamped) drew a
// different hidden hand from pass's leaf (the spell on the stack, stamped) in every determinisation, so the comparison
// was sampling noise. A card that never entered privately carries no stamp and is unchanged. Fresh public entries
// (reveal, tutor, stage) still clear it.
inline bool NcKeepReturnStampOn()
{
    static const bool on = EnvOn("MTG_NCKEEP_RETURN_STAMP", true);   // DEFAULT ON; =0 disables
    return on;
}
inline void NoteKeepEvidence(Player& p, Card& c, HandEntryReason why)
{
    if (!duelhook::t_track_keep) { return; }
    switch (why)
    {
        case HandEntryReason::Opening: c.m_priv_hand = false; return;
        case HandEntryReason::Bounce: case HandEntryReason::Recur: case HandEntryReason::Countered:
            if (!NcKeepReturnStampOn()) { c.m_priv_hand = false; }
            return;
        case HandEntryReason::Reveal: case HandEntryReason::Tutor: case HandEntryReason::Stage:
        case HandEntryReason::StagedMerge:
            c.m_priv_hand = false; return;
        default:
            c.m_priv_hand = true;
            if ((p.nc_keep_info & 0x80u) != 0 && p.nc_priv_draws < 255) { ++p.nc_priv_draws; }
            return;
    }
}
// The kept opening hand (the duel calls this once per side, after the mulligan): every hand card is stamped private and
// the public facts of the keep are recorded (mulligans taken, on the play).
inline void StampKeptHand(Player& p, int mulligans, bool on_the_play)
{
    if (!duelhook::t_track_keep) { return; }
    for (Card& c : p.hand) { c.m_priv_hand = !(c.m_public_known || c.m_is_staged); }
    p.nc_keep_info = static_cast<std::uint8_t>(0x80u | (on_the_play ? 0x40u : 0u)
                                             | static_cast<unsigned>(std::min(std::max(mulligans, 0), 15)));
    p.nc_priv_draws = 0;
    p.nc_landmiss = 0;
    p.nc_unspent = 0;
}
// The end of one of `p`'s own turns (GameEngine::RunDuelTurn): no land was played while cards were in hand -- the
// evidence for the missed-land-drop factor (duel-nc.md 7.6 / 7.9.6). Only the LATEST miss is kept: a land still in hand
// now that was already in hand at an earlier miss was also in hand at the latest one.
inline void NoteTurnEndLandMiss(Player& p)
{
    if (!duelhook::t_track_keep || (p.nc_keep_info & 0x80u) == 0) { return; }
    if (p.lands_played_this_turn != 0 || p.hand.empty()) { return; }
    p.nc_landmiss = static_cast<std::uint8_t>(std::min<int>(255, p.nc_priv_draws + 1));
}
// The end of one of `p`'s own turns (GameEngine::RunDuelTurn), idea-worlds A (docs/design/duel-idea-worlds.md): the mana
// p's untapped sources could still produce (`unspent`, computed by the caller on the real state) and the private-entry
// count then, packed as Player::nc_unspent documents. Only the LATEST turn end is kept (a fresh turn end overwrites: the
// evidence of an older turn end is weaker -- the cards held then are a subset of those held at the later one only when
// nothing was cast -- and one byte holds one event). 0 when nothing was unspent or the draws overflow the 5-bit field.
inline void NoteTurnEndUnspent(Player& p, int unspent)
{
    if (!duelhook::t_track_unspent || (p.nc_keep_info & 0x80u) == 0) { return; }
    const int d1 = p.nc_priv_draws + 1;
    if (unspent <= 0 || d1 > 31) { p.nc_unspent = 0; return; }
    p.nc_unspent = static_cast<std::uint8_t>((d1 << 3) | std::min(unspent, 7));
}

inline void EnterHand(GameState& state, int player_index, Card&& card, HandEntryReason why)
{
    handentry::Note(state, player_index, why);
    state.players[player_index].hand.push_back(std::move(card));
    NotePublicEntry(state.players[player_index].hand.back(), why);
    NoteKeepEvidence(state.players[player_index], state.players[player_index].hand.back(), why);
    handentry::NoteFirstDraw(state, player_index, state.players[player_index].hand.back(), why);
}

inline void EnterHand(GameState& state, int player_index, const Card& card, HandEntryReason why)
{
    handentry::Note(state, player_index, why);
    state.players[player_index].hand.push_back(card);
    NotePublicEntry(state.players[player_index].hand.back(), why);
    NoteKeepEvidence(state.players[player_index], state.players[player_index].hand.back(), why);
    handentry::NoteFirstDraw(state, player_index, state.players[player_index].hand.back(), why);
}

// THE SECOND ROUTE, and the reason the design doc's audit undercounted: `Library::DrawN` appends
// straight into the destination vector, so `p.library.DrawN(n, p.hand)` puts cards in a hand
// WITHOUT ever writing `hand.push_back`. A grep for the append therefore misses it -- and it is not
// a rare shape: it is how nearly every cast_draw / ETB-draw / trigger-draw in the engine draws.
// Any future hand-entry route must land in one of these two functions or it is invisible again.
//
// Returns what DrawN returns (cards actually drawn -- fewer than n on an empty library), because
// several call sites add it to cards_drawn_this_turn.
// Each attempted draw has its own replacement choice. The option list is rebuilt after
// every attempt: a dredge can mill another dredger for the next card of a multi-draw.
// Index zero is the ordinary draw; remaining indices refer to the supplied graveyard
// card numbers in order. The chooser is also the human-play decision hook.
struct DredgeChooser
{
    virtual ~DredgeChooser() = default;
    virtual int Choose(const GameState&, int player_index,
                       const std::vector<int>& graveyard_card_numbers) = 0;
};
// The search calls the deck provider at the live draw state. A human chooser
// still receives the complete graveyard menu below.
std::vector<int> DredgeSearchChoices(const GameState&, int, const std::vector<int>&);
bool DredgeSearchSingletonPolicy(const GameState&);
inline thread_local DredgeChooser* g_dredge_chooser = nullptr;
struct ScriptedDredge;
inline thread_local ScriptedDredge* g_scripted_dredge = nullptr;
struct DredgeDrawStepProbe
{
    int rank = 0; // live menu rank: 0 normal, 1..n physical dredgers
    std::vector<int> offered_numbers;
    int selected_number = 0;
};
inline thread_local DredgeDrawStepProbe* g_dredge_draw_step_probe = nullptr;
// BoundaryFan replays a prefix and asks for the first newly reached draw menu.
// Later unpinned draws on that probe take the ordinary draw; the next replay
// branches them after this first menu is fixed.
inline thread_local std::vector<int>* g_dredge_boundary_first_offer = nullptr;

// A searched plan records one answer for each draw that actually offers dredge.
// Card numbers are used instead of menu ranks so the answer remains tied to the
// physical graveyard card when an earlier replacement mills another dredger.
struct ScriptedDredge final : DredgeChooser
{
    DredgeChooser* previous = nullptr;
    ScriptedDredge* previous_script = nullptr;
    const std::vector<int>& pins;
    std::size_t cursor = 0;
    std::vector<int>* first_unpinned = nullptr;
    std::vector<int>* singleton_record = nullptr;

    explicit ScriptedDredge(const std::vector<int>& choices,
                            std::vector<int>* first_offer = nullptr,
                            std::vector<int>* record = nullptr)
        : previous(g_dredge_chooser), previous_script(g_scripted_dredge),
          pins(choices), first_unpinned(first_offer), singleton_record(record)
    { g_dredge_chooser = this; g_scripted_dredge = this; }
    ~ScriptedDredge() override
    { g_dredge_chooser = previous; g_scripted_dredge = previous_script; }

    int Choose(const GameState& state, int player_index,
               const std::vector<int>& numbers) override
    {
        if (cursor < pins.size())
        {
            const int card_number = pins[cursor++];
            if (card_number == 0) { return 0; }
            for (std::size_t i = 0; i < numbers.size(); ++i)
            { if (numbers[i] == card_number) { return static_cast<int>(i + 1); } }
            return 0; // a stale pin cannot select a different physical card
        }
        if (first_unpinned != nullptr && first_unpinned->empty())
        {
            *first_unpinned = DredgeSearchChoices(state, player_index, numbers);
        }
        ++cursor;
        if (singleton_record != nullptr && DredgeSearchSingletonPolicy(state))
        {
            const std::vector<int> choice = DredgeSearchChoices(state, player_index, numbers);
            if (choice.size() == 1)
            {
                singleton_record->push_back(choice.front());
                if (choice.front() == 0) { return 0; }
                for (std::size_t i = 0; i < numbers.size(); ++i)
                { if (numbers[i] == choice.front()) { return static_cast<int>(i + 1); } }
            }
        }
        return previous != nullptr && first_unpinned == nullptr
            ? previous->Choose(state, player_index, numbers) : 0;
    }
};

// Rule observers (Keranos's first actual draw, for example) receive only real
// library draws. They may queue triggers; they must not resolve a trigger before
// the enclosing spell or ability has finished resolving.
struct ActualDrawObserver
{
    virtual ~ActualDrawObserver() = default;
    // first_this_turn includes draws earlier in this unresolved multi-draw effect.
    virtual void OnActualDraw(GameState&, int player_index, const Card&,
                              bool first_this_turn) = 0;
};
inline thread_local ActualDrawObserver* g_actual_draw_observer = nullptr;
void QueueKeranosActualDraw(GameState& state, int player_index, bool card_is_land);

struct DrawAttemptResult
{
    bool satisfied = false; // a draw or successful replacement occurred
    bool drew = false;      // only an actual draw fires draw triggers/counts
    int card_number = 0;
    InternedName card_name;
    bool card_is_land = false;
    struct ActualCard { int number; InternedName name; bool is_land; };
    int drawn_count = 0;
    // Empty on the ordinary one-card path. A replacement that draws several
    // cards records all of them in order for counters, logs and dig decisions.
    std::vector<ActualCard> replacement_draws;
};

template<class Fn>
inline void ForEachActualDraw(const DrawAttemptResult& result, Fn&& fn)
{
    if (!result.replacement_draws.empty())
    {
        for (const auto& card : result.replacement_draws)
        { fn(card.number, card.name, card.is_land); }
    }
    else if (result.drew)
    { fn(result.card_number, result.card_name, result.card_is_land); }
}

// The NC draw probe's continuous-reveal test (Library::NoteActualDraw / UnknownDrawScope::SeenAtDecision): does a
// permanent of `player_index` show him his library's top (Courser of Kruphix's reveal, a play-lands-from-top source)?
inline bool NcLibraryTopRevealed(const GameState& state, int player_index)
{
    for (const Permanent& perm : state.battlefield)
    {
        if (perm.controller_index != player_index || perm.def_absent) { continue; }
        const CardDefinition* pd = CardDatabase::Instance().LookupCached(perm.card);
        if (pd != nullptr && (pd->params.library_top_revealed || pd->params.play_lands_from_library_top))
        { return true; }
    }
    return false;
}

// REVEAL FIX G1 (duel-nc.md 7.9.1; duelhook::t_reveal_fix only): the other side SAW player's library top -- revealed
// there (a tutor-to-top, Goblin Guide's nonland, Galadriel's nonland: the card is m_public_known and the position known)
// or shown continuously (Courser of Kruphix). A card taken from that top into the hand stays known: the other side saw
// which card it was and saw it go to the hand.
inline bool NcTopSeenByOther(const GameState& state, int player_index)
{
    if (!duelhook::t_reveal_fix) { return false; }
    const Player& p = state.players[static_cast<std::size_t>(player_index)];
    if (p.library.empty()) { return false; }
    if (p.library.KnownTopRun() >= 1 && p.library.RawAt(0).m_public_known) { return true; }
    return NcLibraryTopRevealed(state, player_index);
}

inline DrawAttemptResult AttemptOneDrawIntoHand(GameState& state, int player_index,
                                                HandEntryReason why, int prior_batch_draws)
{
    Player& p = state.players[player_index];
    // THE PER-TURN DRAW CAP (Spirit of the Labyrinth; core/DrawCap.h). A draw past the cap is IGNORED:
    // satisfied (no deck-out -- nothing was drawn from the library), not drawn (no count, no trigger), and
    // tested BEFORE dredge because a replacement cannot replace a draw that cannot happen. Deck-gated.
    if ((why == HandEntryReason::Draw || why == HandEntryReason::DrawStep)
        && drawcap::Blocks(state, player_index, prior_batch_draws))
    {
        DrawAttemptResult ignored;
        ignored.satisfied = true;
        return ignored;
    }
    if (state.deck_has_dredge
        && (why == HandEntryReason::Draw || why == HandEntryReason::DrawStep))
    {
        std::vector<std::size_t> eligible;
        std::vector<int> numbers;
        for (std::size_t i = 0; i < p.graveyard.size(); ++i)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(p.graveyard[i]);
            if (def == nullptr || def->params.dredge <= 0
                || p.library.size() < static_cast<std::size_t>(def->params.dredge)) { continue; }
            eligible.push_back(i);
            numbers.push_back(p.graveyard[i].m_number);
        }
        int pick = 0;
        if (state.boundary_dredge_active && !eligible.empty())
        {
            if (state.scripted_boundary_dredge_cursor < state.scripted_boundary_dredge.size())
            {
                const int card_number = state.scripted_boundary_dredge[
                    state.scripted_boundary_dredge_cursor++];
                for (std::size_t i = 0; i < numbers.size(); ++i)
                { if (numbers[i] == card_number) { pick = static_cast<int>(i + 1); break; } }
            }
            else if (g_dredge_boundary_first_offer != nullptr
                     && g_dredge_boundary_first_offer->empty())
            {
                *g_dredge_boundary_first_offer = DredgeSearchChoices(state, player_index, numbers);
            }
            else if (g_dredge_chooser != nullptr && g_dredge_boundary_first_offer == nullptr)
            { pick = g_dredge_chooser->Choose(state, player_index, numbers); }
        }
        else if (why == HandEntryReason::DrawStep && state.scripted_draw_dredge >= 0)
        {
            const int card_number = state.scripted_draw_dredge;
            state.scripted_draw_dredge = -1;
            for (std::size_t i = 0; i < numbers.size(); ++i)
            { if (numbers[i] == card_number) { pick = static_cast<int>(i + 1); break; } }
        }
        else if (why == HandEntryReason::DrawStep && g_dredge_draw_step_probe != nullptr)
        {
            DredgeDrawStepProbe& probe = *g_dredge_draw_step_probe;
            probe.offered_numbers = numbers;
            pick = probe.rank > 0 && probe.rank <= static_cast<int>(numbers.size()) ? probe.rank : 0;
            probe.selected_number = pick > 0 ? numbers[static_cast<std::size_t>(pick - 1)] : 0;
        }
        else if (!eligible.empty() && g_dredge_chooser != nullptr)
        { pick = g_dredge_chooser->Choose(state, player_index, numbers); }
        if (pick > 0 && pick <= static_cast<int>(eligible.size()))
        {
            const std::size_t gy_index = eligible[static_cast<std::size_t>(pick - 1)];
            const CardDefinition* def = CardDatabase::Instance().LookupCached(p.graveyard[gy_index]);
            const int mill = def->params.dredge;
            for (int i = 0; i < mill; ++i) { p.graveyard.push_back(p.library.DrawTop()); }
            Card returned = std::move(p.graveyard[gy_index]);
            p.graveyard.erase(p.graveyard.begin() + static_cast<std::ptrdiff_t>(gy_index));
            const int number = returned.m_number;
            const InternedName name = returned.m_name;
            const CardDefinition* returned_def = CardDatabase::Instance().LookupCached(returned);
            const bool is_land = returned_def ? returned_def->card.IsLand() : returned.IsLand();
            EnterHand(state, player_index, std::move(returned), HandEntryReason::Recur);
            return {true, false, number, name, is_land};
        }
    }
    if (p.library.empty()) { return {}; }
    if (p.library.WatchingActualDraw())
    {
        // A continuous top-card reveal is known to the player even though the REAL library
        // mask tracks only placed cards; ShuffleUnseenFuture marks it on its search copy.
        p.library.NoteActualDraw(NcLibraryTopRevealed(state, player_index));
    }
    // F3 (ee-census-losses defect P; duel NC only): a card BOTH players saw go onto the top of the library (a revealed
    // tutor-to-top: Worldly / Enlightened Tutor, Sterling Grove; a graveyard-to-top move; a Memory Lapse) is still
    // known to the other side when its owner draws it -- the draw takes exactly that card. NotePublicEntry clears the
    // mark for every private entry, so it is carried across here. The known-top bit guards against a stale mark: any
    // shuffle forgets the known positions (Library KNOWN LIBRARY INFORMATION), so a card whose mark survived a shuffle
    // is not taken for the top. Inert outside a duel NC side (t_track_public).
    // MTG_KNOWN_TOP_DRAW_PUBLIC (default ON; =0 restores the pre-F3 information model, for an A/B control arm and the
    // F4 base-position diagnostic only -- the old behaviour forgets a card both players saw).
    static const bool s_known_top_public = EnvOn("MTG_KNOWN_TOP_DRAW_PUBLIC", true);
    const bool public_top = s_known_top_public && duelhook::t_track_public && p.library.KnownTopRun() >= 1
                         && p.library.RawAt(0).m_public_known;
    // MTG_DUEL_NC_REVEALFIX (duel-nc.md 7.9.1) widens the same mark to every top the other side saw (Courser etc.);
    // int10: the union keeps both fixes (F3 alone when REVEALFIX is off, REVEALFIX alone when F3 is =0).
    const bool seen_top = public_top || NcTopSeenByOther(state, player_index);
    Card drawn = p.library.DrawTop();
    const int number = drawn.m_number;
    const InternedName name = drawn.m_name;
    const CardDefinition* drawn_def = CardDatabase::Instance().LookupCached(drawn);
    const bool is_land = drawn_def ? drawn_def->card.IsLand() : drawn.IsLand();
    EnterHand(state, player_index, std::move(drawn), why);
    if (seen_top) { p.hand.back().m_public_known = true; }
    if (why == HandEntryReason::Draw || why == HandEntryReason::DrawStep)
    {
        QueueKeranosActualDraw(state, player_index, is_land);
        drawemblem::OnActualDraw(state);   // W1-2 Ob Nixilis -8 emblem (no-op without one)
        cursedraw::OnActualDraw(state, player_index);   // P26 Curse of Fool's Wisdom (no-op without a player Aura)
    }
    if ((why == HandEntryReason::Draw || why == HandEntryReason::DrawStep)
        && g_actual_draw_observer != nullptr)
    { g_actual_draw_observer->OnActualDraw(state, player_index, p.hand.back(),
                                          p.cards_drawn_this_turn + prior_batch_draws == 0); }
    return {true, true, number, name, is_land};
}

inline DrawAttemptResult AttemptDrawReplacementChain(GameState& state, int player_index,
                                                     HandEntryReason why, int prior_batch_draws,
                                                     int remaining_scriveners)
{
    Player& p = state.players[player_index];
    if (remaining_scriveners > 0 && p.hand.empty()
        && !drawcap::Blocks(state, player_index, prior_batch_draws))
    {
        // One replacement changes this draw into two NEW draw events followed
        // by one life loss. The same Scrivener cannot reapply to either event;
        // each remaining copy may apply while the hand is still empty.
        DrawAttemptResult out;
        out.satisfied = true;
        for (int i = 0; i < 2; ++i)
        {
            DrawAttemptResult part = AttemptDrawReplacementChain(
                state, player_index, why, prior_batch_draws + out.drawn_count,
                remaining_scriveners - 1);
            out.satisfied = out.satisfied && part.satisfied;
            if (part.drew && !out.drew)
            {
                out.drew = true;
                out.card_number = part.card_number;
                out.card_name = part.card_name;
                out.card_is_land = part.card_is_land;
            }
            out.drawn_count += part.drawn_count;
            if (part.replacement_draws.empty())
            {
                if (part.drew)
                { out.replacement_draws.push_back({part.card_number, part.card_name, part.card_is_land}); }
            }
            else
            {
                out.replacement_draws.insert(out.replacement_draws.end(),
                    part.replacement_draws.begin(), part.replacement_draws.end());
            }
        }
        --p.life;
        return out;
    }
    DrawAttemptResult one = AttemptOneDrawIntoHand(state, player_index, why, prior_batch_draws);
    one.drawn_count = one.drew ? 1 : 0;
    return one;
}

// W1-4 ALHAMMARRET'S ARCHIVE (CardParams::draw_doubler): "If you would draw a card except the first one you draw in
// each of your draw steps, draw two cards instead." A replacement (CR 614.11): the draw becomes TWO new draw events,
// each of which another Archive may replace in turn (CR 616.1 -- the Scrivener chain's shape; the legend rule keeps one
// per controller anyway). Applies to HandEntryReason::Draw only: the draw step's draws (DrawStep) are exempt -- exact for
// the draw step's single draw, and a disclosed simplification for an extra draw-step draw (no list holds one beside an
// Archive). Gated on dmg_events_armed (the Archive's lifegain_multiplier arms it), so every deck without a
// lifegain-replacement / damage-event card pays one bool test, and a deck that has one but no Archive is byte-identical.
inline int DrawDoublersOf(const GameState& state, int player_index)
{
    if (!state.dmg_events_armed) { return 0; }
    int n = 0;
    for (const Permanent& permanent : state.battlefield)
    {
        if (permanent.controller_index != player_index || permanent.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(permanent.card);
        if (d && d->params.draw_doubler) { ++n; }
    }
    return n;
}
inline DrawAttemptResult AttemptDrawDoubledChain(GameState& state, int player_index, HandEntryReason why,
                                                 int prior_batch_draws, int remaining_doublers)
{
    if (remaining_doublers > 0 && !drawcap::Blocks(state, player_index, prior_batch_draws))
    {
        DrawAttemptResult out;
        out.satisfied = true;
        for (int i = 0; i < 2; ++i)
        {
            DrawAttemptResult part = AttemptDrawDoubledChain(state, player_index, why,
                                                             prior_batch_draws + out.drawn_count, remaining_doublers - 1);
            out.satisfied = out.satisfied && part.satisfied;
            if (part.drew && !out.drew)
            {
                out.drew = true;
                out.card_number = part.card_number;
                out.card_name = part.card_name;
                out.card_is_land = part.card_is_land;
            }
            out.drawn_count += part.drawn_count;
            if (part.replacement_draws.empty())
            {
                if (part.drew)
                { out.replacement_draws.push_back({part.card_number, part.card_name, part.card_is_land}); }
            }
            else
            {
                out.replacement_draws.insert(out.replacement_draws.end(),
                    part.replacement_draws.begin(), part.replacement_draws.end());
            }
        }
        return out;
    }
    DrawAttemptResult one = AttemptOneDrawIntoHand(state, player_index, why, prior_batch_draws);
    one.drawn_count = one.drew ? 1 : 0;
    return one;
}

inline DrawAttemptResult AttemptDrawIntoHand(GameState& state, int player_index,
                                             HandEntryReason why, int prior_batch_draws = 0)
{
    if (state.deck_has_empty_hand_draw_replacement
        && (why == HandEntryReason::Draw || why == HandEntryReason::DrawStep)
        && state.players[player_index].hand.empty()
        && !drawcap::Blocks(state, player_index, prior_batch_draws))
    {
        int scriveners = 0;
        for (const Permanent& permanent : state.battlefield)
        {
            if (permanent.controller_index != player_index || permanent.def_absent) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(permanent.card);
            if (d && d->params.empty_hand_draw_two_lose_one) { ++scriveners; }
        }
        if (scriveners > 0)
        { return AttemptDrawReplacementChain(state, player_index, why, prior_batch_draws, scriveners); }
    }
    if (why == HandEntryReason::Draw)   // W1-4 Alhammarret's Archive (see DrawDoublersOf)
    {
        const int doublers = DrawDoublersOf(state, player_index);
        if (doublers > 0) { return AttemptDrawDoubledChain(state, player_index, why, prior_batch_draws, doublers); }
    }
    DrawAttemptResult one = AttemptOneDrawIntoHand(state, player_index, why, prior_batch_draws);
    one.drawn_count = one.drew ? 1 : 0;
    return one;
}

struct DrawBatchResult
{
    int satisfied = 0;
    int drawn = 0;
};
inline DrawBatchResult DrawIntoHandDetailed(GameState& state, int player_index,
                                             int n, HandEntryReason why,
                                             std::vector<std::pair<int, InternedName>>* actual_draws = nullptr)
{
    DrawBatchResult batch;
    for (int i = 0; i < n; ++i)
    {
        const DrawAttemptResult result = AttemptDrawIntoHand(state, player_index, why, batch.drawn);
        batch.drawn += result.drawn_count;
        if (actual_draws != nullptr)
        {
            if (!result.replacement_draws.empty())
            {
                for (const auto& card : result.replacement_draws)
                { actual_draws->push_back({card.number, card.name}); }
            }
            else if (result.drew)
            { actual_draws->push_back({result.card_number, result.card_name}); }
        }
        if (!result.satisfied) { break; }
        ++batch.satisfied;
    }
    return batch;
}

// Compatibility wrapper for sites that need the count of actual draws. A site
// that tests deck-out must use DrawIntoHandDetailed::satisfied instead.
inline int DrawIntoHand(GameState& state, int player_index, int n, HandEntryReason why)
{
    return DrawIntoHandDetailed(state, player_index, n, why).drawn;
}
