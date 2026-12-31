// Out-of-line bodies for the largest COLD helpers declared in SpellEffects.h.
//
// WHY. SpellEffects.h is included by 15 translation units, so every `inline` body in it is parsed
// and code-generated in all of them. Measured on this machine at -O3: moving 1429 of the header's
// 5348 lines out cut TurnSolver.cpp 18.2s -> 16.0s (-12%) and AIEngine.cpp 7.2s -> 6.2s (-14%).
// That refines the backlog's "the header is not the dominant cost": it is not dominant, but it is
// a solid eighth of the critical-path TU.
//
// WHICH functions move is a real trade-off, because this build has NO LTO (no
// INTERPROCEDURAL_OPTIMIZATION anywhere in CMakeLists.txt): an out-of-line body can no longer be
// inlined into a caller in another TU. So the rule is:
//
//   MAY move  -- helpers that run once per RESOLUTION of a specific card or effect. The ones here
//                are a tutor resolution, a Light-Paws attach, a Muxus reveal, an ETB dig, an
//                Expressive Iteration resolution, a Karoo bounce, and the mana backtracker (an
//                exponential FALLBACK the scarcity-first tap order is designed to avoid entering).
//   MAY NOT   -- the per-cast / per-death / per-combat helpers: FireOnCastTriggers,
//                ApplyFirebreathing, OnCreatureDies, FireEtbWatchers, TutorCandidates,
//                SelectCleanupDiscardIndex, FireCombatDamageCheatIntoPlay. Those fire on every
//                event of every rollout node, and this project is compute-bound.
//
// Verify any addition with a deterministic callgrind Ir A/B on a fixed workload. Do NOT reason
// about what looks hot: these helpers are fully inlined today, so they do not appear in a profile
// by name at all -- only the total Ir moves.
#include <functional>
#include <cstring>
#include "Tier1Ledger.h"
#include "Tier2Overflow.h"
#include "WorkCounters.h"
#include "SpellEffects.h"
#include "../ai/TurnSolver.h"   // MidTurnStateKeyOfPayment for life-sensitive payer memo
#include "MemBudget.h"
#include "RouteTape.h"
#include <bit>            // std::popcount -- portable replacement for __builtin_popcount (MSVC has no such builtin)
#include <memory>         // std::unique_ptr (MTG_MANA_CACHE_VERIFY_TAPS)
#include <map>           // MTG_TAP_DEPTH_TRACE board census
#include <unordered_map>

// core/WorkCounters.h: MTG_MUTE_NO_STORE (default ON; see the declaration).
bool workctr::MuteNoStoreOn()
{
    static const bool env = EnvOn("MTG_MUTE_NO_STORE", true);
    return heurarm::Flag(heurarm::MUTE_NO_STORE, env);   // per-job lever (the A/B control is =0)
}
// core/WorkCounters.h: MTG_DEAD_CROSS_PRICE (default ON; see kDeadCross there).
bool workctr::DeadCrossPriceOn()
{
    static const bool env = EnvOn("MTG_DEAD_CROSS_PRICE", true);   // DEFAULT ON (a price, inert unbudgeted); =0 counts nothing
    return env;
}
namespace { std::atomic<long long> g_refused_stores[workctr::kRefSites]; }
void workctr::NoteRefused(int site) { g_refused_stores[site].fetch_add(1, std::memory_order_relaxed); }
long long WorkctrRefusedStores(int site) { return g_refused_stores[site].load(std::memory_order_relaxed); }

// The live scry-watcher chain (Galadriel; see the SCRY WATCHERS block in SpellEffects.h).
thread_local ScryChainState g_scry_chain;

void QueueKeranosActualDraw(GameState& state, int player_index, bool card_is_land)
{
    if (!state.deck_has_turn_gods || player_index != state.active_player_index
        || state.compressed_opponent_upkeep || state.keranos_first_own_draw_seen)
    { return; }
    // Consume the marker before any trigger can itself draw. It also records an
    // earlier first draw when Keranos enters later that turn.
    state.keranos_first_own_draw_seen = true;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != player_index) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (!d || !d->params.keranos_first_draw) { continue; }
        if (card_is_land) { ++state.keranos_pending_land_draws; }
        else              { ++state.keranos_pending_nonland_hits; }
    }
}

// Native opponent mill is a library-to-graveyard event, not a death. Keep
// each physical card's owner and queue its entry trigger without resolving it
// in the middle of the mill. The legacy inline path remains unchanged.
int opponentdeck::detail::MillNativeToGraveyard(GameState& state, int n)
{
    auto& library = state.players[1].library;
    int milled = 0;
    while (milled < n && !library.empty())
    {
        Card card = library.DrawTop();
        EnterCardOwnersGraveyard(state,1,std::move(card));
        ++milled;
    }
    return milled;
}

// ---- Human-play tutor pick, asked at RESOLUTION off the LIVE zone -----------------------------
// Shared by both of PerformTutor's human routes: the no-baked-target route (an ETB off a PUT) and
// the CAST route (`human_repick`, below). Returns Chosen + `out` = the fetched name, Declined
// ("you MAY search"), or NoCandidates (nothing to offer -> the caller keeps its own behaviour).
//
// THE DEFAULT IS THE WHOLE REFERENCE-COMPATIBILITY STORY. A recording made before this frame
// existed replays through viewer_protocol_check's engine_default(), which answers an inserted frame
// from `heuristic_default`. So the default must reproduce exactly what the OLD engine did:
//   * baked target still in the zone  -> default = that target, i.e. the recorded fetch, exactly.
//   * baked target GONE (the 2nd cast of a wish whose singleton pool no longer holds it)
//                                     -> default = -1 DECLINE, which reproduces the old SILENT
//                                        WHIFF (PerformTutor's `idx < 0` early return) rather than
//                                        inventing a fetch the recorded line never made.
// Only the DEFAULT encodes history. The offered LIST is always the live one, so a human at the
// keyboard sees the real, already-shrunken pool instead of a stale plan-time grid.
enum class TutorAskResult { NoCandidates, Declined, Chosen };

// The provider's tutor candidates, restricted to what is legal AT RESOLUTION. Only Beseech the
// Queen's land-count cap differs between the two moments (enumeration lets it run one land ahead
// when the land drop is open -- see TutorLandCapOk), so this is the provider list verbatim for every
// other tutor (no copy, no walk).
static std::vector<std::string> LiveTutorCandidates(const GameState& state, int controller_index,
                                                    const CardParams& pp)
{
    std::vector<std::string> cands = RankedTutorCandidates(ResolveProvider(state), state, controller_index, pp);
    if (!pp.tutor_max_mv_is_lands) { return cands; }
    cands.erase(std::remove_if(cands.begin(), cands.end(), [&](const std::string& nm)
    {
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        return d == nullptr || !TutorLandCapOk(state, controller_index, d->card, pp);
    }), cands.end());
    return cands;
}

// The menu width of a suspended tutor's fetch at THIS resolution state: the distinct names PerformTutor's scripted
// index ranks over (LiveTutorCandidates, deduped in list order) -- every name, as on every tutor axis (no tutor
// width; the provider's candidate rule is the breadth). The cap at kLandSearchPinMask + 1 is the ENCODING limit of
// the packed pin (kLandSearchPinBits per ordinal), not a search width. Read only by the crossing's probe
// (BoundaryFan), never by play.
int SuspendTutorPickWidth(const GameState& state, int controller, const CardParams& pp)
{
    const std::vector<std::string> cands = LiveTutorCandidates(state, controller, pp);
    std::vector<std::string> uniq;
    for (const std::string& c : cands) { if (std::find(uniq.begin(), uniq.end(), c) == uniq.end()) { uniq.push_back(c); } }
    return std::max(1, std::min(static_cast<int>(uniq.size()), kLandSearchPinMask + 1));
}

std::vector<std::vector<std::string>> TutorMultisetOptions(const GameState& state, int controller,
                                                           const CardParams& pp, int count)
{
    std::vector<std::vector<std::string>> out;
    const Player& ap = state.players[static_cast<std::size_t>(controller)];
    const int n = std::min<int>(count, static_cast<int>(ap.library.size()));
    if (n <= 0) { return out; }
    std::vector<std::string> uniq;
    const int saved_count = tutorpin::t_fetch_count;
    tutorpin::t_fetch_count = n;
    for (const std::string& c : LiveTutorCandidates(state, controller, pp))
    { if (std::find(uniq.begin(), uniq.end(), c) == uniq.end()) { uniq.push_back(c); } }
    tutorpin::t_fetch_count = saved_count;
    std::vector<int> caps(uniq.size(), 0);
    for (std::size_t k = 0; k < uniq.size(); ++k)
    {
        for (const Card& c : ap.library) { if (c.m_name.str() == uniq[k]) { ++caps[k]; } }
    }
    std::vector<std::string> cur;
    std::function<void(std::size_t)> walk = [&](std::size_t from)
    {
        if (static_cast<int>(cur.size()) == n) { out.push_back(cur); return; }
        for (std::size_t k = from; k < uniq.size(); ++k)
        {
            int used = 0;
            for (const std::string& nm : cur) { if (nm == uniq[k]) { ++used; } }
            if (used >= caps[k]) { continue; }
            cur.push_back(uniq[k]);
            walk(k);
            cur.pop_back();
        }
    };
    walk(0);
    return out;
}

void PerformTutorCountFromGraveyard(GameState& state, int controller, const CardDefinition& def,
                                    const std::string& encoded)
{
    const int count = def.params.tutor_count_from_graveyard;
    std::vector<std::string> names = revpkg::DecodePackage(encoded);
    if (names.empty())
    {
        tutorpin::ResolvingScope _res;
        const std::vector<std::vector<std::string>> opts = TutorMultisetOptions(state, controller, def.params, count);
        if (!opts.empty()) { names = opts.front(); }
    }
    // MTG_TUTOR_CHOSEN_RANK (diagnostic, prints only): the package a REAL resolution fetches, beside PerformTutor's
    // one-card [tutor-chosen] line.
    if (g_real_resolution && EnvOn("MTG_TUTOR_CHOSEN_RANK"))
    {
        std::string pk;
        for (const std::string& nm : names) { pk += (pk.empty() ? "" : " + ") + nm; }
        std::fprintf(stderr, "[tutor-chosen] T%d src=%s package=%s%s%s\n", state.turn_number,
                     def.card.m_name.str().c_str(), pk.c_str(),
                     heurarm::t_job_name ? " ## job=" : "", heurarm::t_job_name ? heurarm::t_job_name : "");
    }
    // HUMAN PLAY: the dragon multi-pick over every library copy, the package preselected. "Search for two cards" has
    // no stated quality, so the search must find min(2, library) (CR 701.19b covers only a stated quality): a short
    // pick is topped up from the preselected package, in its order, skipping names the human already took. The
    // chooser is nulled for the package fetch so it is not asked twice. Nulled in every search / rollout scope.
    if (g_play_dragon_chooser != nullptr)
    {
        const Player& ap = state.players[static_cast<std::size_t>(controller)];
        const int need = std::min<int>(count, static_cast<int>(ap.library.size()));
        if (need > 0)
        {
            std::vector<Card> cands(ap.library.begin(), ap.library.end());
            std::stable_sort(cands.begin(), cands.end(),
                             [](const Card& a, const Card& b) { return a.m_name.str() < b.m_name.str(); });
            std::vector<int> heur;
            std::vector<bool> used(cands.size(), false);
            for (const std::string& nm : names)
            {
                for (std::size_t i = 0; i < cands.size(); ++i)
                {
                    if (!used[i] && cands[i].m_name.str() == nm) { used[i] = true; heur.push_back(static_cast<int>(i)); break; }
                }
            }
            const std::vector<int> picked = (*g_play_dragon_chooser)(
                state, controller, def.card.m_name.str() + ": exactly " + std::to_string(need) + " cards to HAND",
                cands, need, heur);
            std::vector<std::string> chosen;
            std::vector<bool> taken(cands.size(), false);
            for (int i : picked)
            {
                if (i < 0 || i >= static_cast<int>(cands.size()) || taken[static_cast<std::size_t>(i)]) { continue; }
                if (static_cast<int>(chosen.size()) >= need) { break; }
                taken[static_cast<std::size_t>(i)] = true;
                chosen.push_back(cands[static_cast<std::size_t>(i)].m_name.str());
            }
            for (int i : heur)
            {
                if (static_cast<int>(chosen.size()) >= need) { break; }
                if (!taken[static_cast<std::size_t>(i)]) { taken[static_cast<std::size_t>(i)] = true; chosen.push_back(cands[static_cast<std::size_t>(i)].m_name.str()); }
            }
            names = chosen;
        }
        DragonChooser* const saved = g_play_dragon_chooser;
        g_play_dragon_chooser = nullptr;
        PerformTutorPackageToHand(state, controller, def, count, revpkg::EncodePackage(0, names));
        g_play_dragon_chooser = saved;
        return;
    }
    PerformTutorPackageToHand(state, controller, def, count, revpkg::EncodePackage(0, names));
}

static TutorAskResult AskHumanTutorPick(GameState& state, int controller_index,
                                        const CardParams& pp, const std::string& source_name,
                                        const std::string& baked, std::string& out)
{
    // Offer each NAME once: TutorCandidates lists zone order, so a deck with three copies of a card
    // would otherwise show it three times, and picking any of them fetches the same first matching
    // card anyway. Dedup preserves first-occurrence order.
    const std::vector<std::string> cands =
        LiveTutorCandidates(state, controller_index, pp);
    std::vector<std::string> uniq;
    for (const std::string& c : cands)
    { if (std::find(uniq.begin(), uniq.end(), c) == uniq.end()) { uniq.push_back(c); } }

    // Is the baked target STILL fetchable? Read the same zone the fetch below will read (the
    // SIDEBOARD for a wish, else the library). Zone presence -- not membership of `cands` -- is the
    // ground truth the default must track, because a provider may narrow the candidate list.
    const Player& ap = state.players[controller_index];
    auto zone_has = [&](const std::string& nm) -> bool {
        if (nm.empty()) { return false; }
        if (pp.wish_from_sideboard)
        {
            for (const Card& c : ap.sideboard) { if (c.m_name == nm) { return true; } }
            return false;
        }
        if (pp.tutor_from_graveyard)
        {
            for (const Card& c : ap.graveyard) { if (c.m_name == nm && !c.IsTokenCard()) { return true; } }
            return false;
        }
        for (std::size_t i = 0; i < ap.library.size(); ++i)
        { if (ap.library[i].m_name == nm) { return true; } }
        return false;
    };
    const bool baked_live = zone_has(baked);
    // A baked target the provider narrowed OUT of `cands` must still be offerable, or the default
    // could not point at it and a recorded line would silently change under us.
    if (baked_live && std::find(uniq.begin(), uniq.end(), baked) == uniq.end())
    { uniq.push_back(baked); }
    if (uniq.empty()) { return TutorAskResult::NoCandidates; }

    // A viewer plan is enumerated with wide tutor gates. Its baked target can be
    // outside the shipped candidate set (Blood Sun s5: City of Brass with a Sun
    // already out). Preserve the human's full grid, but badge a shipped target.
    std::vector<std::string> ranked;
    {
        ExecutorMenuScope shipped;
        ranked = LiveTutorCandidates(state, controller_index, pp);
    }
    const bool baked_ranked = baked_live && std::find(ranked.begin(), ranked.end(), baked) != ranked.end();
    int def = -1;   // baked-but-gone -> DECLINE, reproducing the old silent whiff
    if (baked_ranked)
    {
        for (int k = 0; k < static_cast<int>(uniq.size()); ++k)
        { if (uniq[k] == baked) { def = k; break; } }
    }
    else if (baked.empty() || !ranked.empty())
    {
        // The badged "AI pick" must be the provider's RANKED pick, not uniq[0] (viewer issue #7).
        // --claude-play forces MTG_UNPRUNED, and an archetype TutorCandidates returns the UNRANKED
        // GenericProvider list under that gate -- so `cands` above is raw ZONE ORDER and the old
        // hard-coded default of 0 badged whatever happened to be first (Goblins s22: Stingscourger,
        // over Krenko / Muxus / every lord). The ExecutorMenuScope above closes
        // both the human-play and MTG_UNPRUNED gates to recover the real ranking.
        //
        // Only the DEFAULT INDEX changes -- the offered list keeps zone order. Reordering it would
        // silently re-point every `tutor_etb` index already recorded under references/ (s22 recorded
        // 11 = Goblin Chieftain), so the human still sees the same grid in the same places and only
        // the badge moves. If the executor has no target, recommend declining
        // this optional search instead of badging the first card in zone order.
        def = ranked.empty() ? -1 : 0;
        if (!ranked.empty())
        {
            auto it = std::find(uniq.begin(), uniq.end(), ranked.front());
            if (it != uniq.end()) { def = static_cast<int>(it - uniq.begin()); }
        }
    }

    // Worldfire's tutor plans in the human menu can carry a legal target that the
    // combo-piece rule would not choose (for example, a second Rift Bolt while one
    // is already in hand). The chooser calls this default the AI's pick, so use the
    // shipped provider ranking at the live resolution state. Keep the full menu and
    // its indices intact; the player can still choose the plan's baked target.
    if (std::strcmp(ResolveProvider(state).Name(), "Worldfire") == 0)
    {
        HumanPlaySuppress pruned;
        const std::vector<std::string> ranked =
            LiveTutorCandidates(state, controller_index, pp);
        if (!ranked.empty())
        {
            auto it = std::find(uniq.begin(), uniq.end(), ranked.front());
            if (it != uniq.end()) { def = static_cast<int>(it - uniq.begin()); }
        }
    }

    // SUGGESTED MARKS (USER 2026-10-06, Glittering Wish): when the provider narrows this tutor
    // (TutorMarksSuggested), mark the names its pruned set holds -- a badge only, the offered list
    // and its order are untouched (reference replays index into it). Marked only when the pruned set
    // is a strict subset, so a non-narrowing arm (MTG_WISH_FULL_WIDTH) marks nothing.
    std::vector<int> suggested;
    if (ResolveProvider(state).TutorMarksSuggested(pp))
    {
        ExecutorMenuScope pruned;   // close both the human and unpruned tutor gates
        const std::vector<std::string> narrowed =
            LiveTutorCandidates(state, controller_index, pp);
        for (int k = 0; k < static_cast<int>(uniq.size()); ++k)
        {
            if (std::find(narrowed.begin(), narrowed.end(), uniq[static_cast<std::size_t>(k)])
                != narrowed.end()) { suggested.push_back(k); }
        }
        if (suggested.size() >= uniq.size()) { suggested.clear(); }
    }
    int picked = (*g_play_tutor_chooser)(state, controller_index, source_name, uniq, def, suggested);
    // A REGROWTH is a TARGETED spell, not "you may search": its target was chosen as it was cast
    // (CR 601.2c), so there is nothing to decline -- a -1 takes the default (or the first card).
    if (picked < 0 && pp.tutor_from_graveyard) { picked = def >= 0 ? def : 0; }
    // Long-Term Plans' "search your library for A CARD" names no quality, so a non-empty library
    // always yields one (CR 701.19b lets a search fail only for a card "with a stated quality"):
    // a -1 takes the default, like the regrowth above. Scoped to the position tutor (the only such
    // card new here); Gamble's -1 keeps its recorded fail-to-find semantics (references replay it).
    if (picked < 0 && pp.tutor_library_position > 1 && pp.tutor_types.empty())
    { picked = def >= 0 ? def : 0; }
    if (picked < 0) { return TutorAskResult::Declined; }   // -1 = decline the optional search
    // Out of range keeps the CALLER's current pick rather than declining -- the exact prior
    // semantics of this path. Unreachable from the shipped harness (the --choices reader validates
    // the index and substitutes the heuristic default), so this is belt-and-braces only.
    if (picked >= static_cast<int>(uniq.size())) { return TutorAskResult::NoCandidates; }
    out = uniq[picked];
    return TutorAskResult::Chosen;
}

// Execute a tutor (Idyllic / Enlightened / Long-Term Plans): fetch `target_name` from the library and
// move it to hand (to_hand), the top of the library (to_top) or N-th from the top
// (tutor_library_position, after the shuffle). When target_name is empty, fall back to
// the heuristic's top candidate (TutorCandidates) -- so any path that doesn't carry a searched
// choice still plays the heuristic. The library is treated as already shuffled (the remaining
// order past the tutored card is a goldfish-irrelevant simplification that keeps the real game
// and rollout byte-consistent). Shared by EffectHandler (real) and ApplyPlanDirect (rollout).
//
// `human_repick` = "this tutor is resolving from a CAST in a committed plan". Set ONLY at the two
// cast-resolution sites (EffectHandler's spell resolution and ApplyPlanDirect's apply_one); it makes
// the human chooser fire even though the plan already baked a target. See the note at that branch.
// A human "-1" at a tutor's search is a FAIL TO FIND (CR 701.19b) for a library search the card
// requires ("search your library for ..., then shuffle": Steelshaper's Gift, Open the Armory), so the
// shuffle still happens. It is a true decline -- no search, no shuffle -- only for a "you MAY search"
// card (tutor_optional), and neither a wish (the sideboard is not searched) nor a regrowth (the
// graveyard) shuffles at all, matching the found-a-card path's `!wish && !regrow` gate below.
// Human play only: both callers sit behind g_play_tutor_chooser, which every search / rollout /
// autonomous scope nulls.
static bool HumanFailToFindShuffles(const CardParams& pp)
{
    return !pp.tutor_optional && !pp.wish_from_sideboard && !pp.tutor_from_graveyard;
}

// BRING TO LIGHT's search (header note at the declaration). The resolution-time cap is the cast's converge (the
// Transmute shape: a per-resolution CardParams). The plan's pin is the target NAME; human play asks the `tutor` dialog
// over every legal card with the pin as its default. Order: search, remove the card, shuffle (the card is gone before
// the shuffle, so the CRN ShuffleAfterSearch walks the same library in both worlds), reveal "(exiled)".
bool PerformTutorExileForFreeCast(GameState& state, int controller, const CardDefinition& def, int converge,
                                  const std::string& target, bool human_repick, Card& out)
{
    CardParams pp = def.params;
    pp.tutor_max_mv = std::max(0, converge);
    const std::string src = def.card.m_name.str();
    std::string want = target == kTutorDeclineTarget ? std::string{} : target;
    if (human_repick && g_play_tutor_chooser)
    {
        std::string chosen;
        const TutorAskResult r = AskHumanTutorPick(state, controller, pp, src, /*baked=*/want, chosen);
        if (r != TutorAskResult::Chosen) { WhiffShuffle(state, controller, src.c_str()); return false; }
        want = chosen;
    }
    else if (target == kTutorDeclineTarget) { WhiffShuffle(state, controller, src.c_str()); return false; }
    else if (want.empty())
    {
        const std::vector<std::string> cands = LiveTutorCandidates(state, controller, pp);
        if (cands.empty()) { WhiffShuffle(state, controller, src.c_str()); return false; }
        want = cands.front();
    }
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    int idx = -1;
    for (int i = 0; i < static_cast<int>(ap.library.size()); ++i)
    {
        if (ap.library[static_cast<std::size_t>(i)].m_name != want) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(ap.library[static_cast<std::size_t>(i)]);
        if (d != nullptr && TutorPutTargetMatches(d->card, pp)) { idx = i; }
        break;
    }
    // A pinned card no longer in the library or above the cap (the plan's state drifted): a fail to find.
    if (idx < 0) { WhiffShuffle(state, controller, src.c_str()); return false; }
    out = ap.library[static_cast<std::size_t>(idx)];
    ap.library.erase(ap.library.begin() + idx);
    ShuffleAfterSearch(state, controller);
    if (RevealVisible())
    {
        EmitReveal(state.turn_number, src + " (searched, converge " + std::to_string(pp.tutor_max_mv) + ")",
                   { out.m_number }, { out.m_name.str() }, { out.m_number }, {}, { std::string("exiled") });
    }
    return true;
}

void PerformTutor(GameState& state, int controller_index, const CardParams& pp,
                         const std::string& target_name,
                         const std::string& source_name,
                         bool human_repick)
{
    // Searched pick by INDEX (Plan::tutor_choice via ScriptedTutor, MTG_TUTOR_AXIS_RESOLVE=1).
    // Read-and-reset at entry so the FIRST tutor of the apply consumes it on every path (named
    // replay, whiff, scripted), mirroring g_scripted_etbdig_choice's consumed-once semantics.
    // A RIPPLE free tutor's searched pick (RippleNextFreeTutorTarget, Shadowborn INT-3): the target string
    // carries an INDEX into this resolution's candidate list (or the unpinned marker = the front) -- exactly
    // the scripted-pick path below, so re-enter through it with the index installed and no name. SAVED AND
    // RESTORED around it (INT-5): a free tutor resolves ABOVE the hard tutor whose chain cast it, so the
    // hard cast's own searched pick (the plan's tutor_choice, installed for the whole apply) must still be
    // there when the hard cast resolves -- the Profane Tutor upkeep path's discipline (CastOffSuspend).
    if (const int rk = RippleTutorRankOf(target_name); rk != -1)
    {
        const int saved = g_scripted_tutor_choice;
        g_scripted_tutor_choice = rk >= 0 ? rk : -1;
        PerformTutor(state, controller_index, pp, std::string{}, source_name, human_repick);
        g_scripted_tutor_choice = saved;
        return;
    }
    tutorpin::NoteRead();   // MTG_BP_TUTOR_PIN_ALIAS's witness (core/SpellEffects.h)
    const int scripted_pick = TutorChoiceIndex(g_scripted_tutor_choice);
    g_scripted_tutor_choice = -1;
    // THE ROUTE TAPE (core/RouteTape.h; MTG_AA_ROUTE_TAPE). RECORD: whatever this resolution fetches -- its
    // final name, or NoneName() on any return that fetches nothing -- is appended by the destructor. PLAY: the
    // recorded name is taken HERE, before anything can return, so a replay consumes exactly the events the
    // recording produced, and the ranking below (the context-sensitive part) is not consulted at all.
    struct TapeRec
    {
        bool on = routetape::Recording();
        std::string name = routetape::NoneName();
        ~TapeRec() { if (on && routetape::t_tutor_rec != nullptr) { routetape::t_tutor_rec->push_back(name); } }
    } tape_rec;
    bool taped = false;
    std::string taped_name;
    if (routetape::Playing())
    {
        if (routetape::t_tutor_play != nullptr && routetape::t_tutor_pos < routetape::t_tutor_play->size())
        {
            taped_name = (*routetape::t_tutor_play)[routetape::t_tutor_pos++];
            if (taped_name == routetape::NoneName()) { return; }
            if (taped_name == routetape::WhiffShuffledName())
            { WhiffShuffle(state, controller_index, "tutor"); return; }
            taped = true;
        }
        else { routetape::t_miss = true; }
    }
    // The human menu's named decline (kTutorDeclineTarget). After the read-and-reset above, so the
    // scripted pin is still consumed exactly once. Gated on tutor_optional like the index decline.
    if (!taped && pp.tutor_optional && target_name == kTutorDeclineTarget) { return; }
    std::string want = taped ? taped_name : target_name;
    // Beseech the Queen (tutor_max_mv_is_lands): the land-count cap is read HERE, at resolution.
    // A plan-baked target the board cannot reach now (enumeration offered it one land higher, for
    // the plan that plays a land first) is re-picked from the LIVE legal list below -- the real
    // player chooses on resolution, so a whiff would be the less faithful disposition.
    if (!taped && pp.tutor_max_mv_is_lands && !want.empty())
    {
        const CardDefinition* wd = CardDatabase::Instance().Lookup(want);
        if (wd == nullptr || !TutorLandCapOk(state, controller_index, wd->card, pp)) { want.clear(); }
    }
    if (!taped && want.empty())
    {
        std::vector<std::string> cands;
        { routetape::Suspend _rts; tutorpin::ResolvingScope _res; cands = LiveTutorCandidates(state, controller_index, pp); }   // not the link's own
        // Nothing legal to find. A required library search still shuffles (CR 701.19b; the fetch fix of
        // 2026-10-27, Q14) -- HumanFailToFindShuffles is exactly "a library was searched": not a "you MAY
        // search" (that one declines), not a wish (sideboard) or a regrowth (graveyard).
        if (cands.empty())
        {
            if (HumanFailToFindShuffles(pp))
            { tape_rec.name = routetape::WhiffShuffledName(); WhiffShuffle(state, controller_index, "tutor"); }
            return;
        }
        want = cands.front();
        // "You MAY search" declined by the SEARCH (kTutorDeclineChoice). Checked BEFORE the clamp
        // below, which would otherwise fold the sentinel onto the last candidate. Gated on
        // tutor_optional, so a card that must search is unaffected. This matters most for a
        // tutor_to_top like Giant Harbinger: it SPENDS the next draw step, so declining is a real
        // line in a way it is not for a to-hand fetch (where searching is pure gain).
        if (pp.tutor_optional && scripted_pick == kTutorDeclineChoice) { return; }
        if (scripted_pick >= 0)
        {
            // The ranking above ran on the TRUE resolution state -- the whole point of the index
            // axis. Dedup names in list order before indexing: fetching by name takes the first
            // matching library card, so three copies are ONE choice (same rule as the human chooser
            // below and MTG_TUTOR_CHOSEN_RANK). Clamped rather than dropped, because the enumerator
            // sized the axis off the turn-start state and the resolution-state list can be shorter
            // (the provider's cuts are state-dependent); clamping makes such a variant a duplicate
            // of the last candidate instead of a silent whiff.
            std::vector<std::string> uniq;
            for (const std::string& c : cands)
            { if (std::find(uniq.begin(), uniq.end(), c) == uniq.end()) { uniq.push_back(c); } }
            want = uniq[std::min<std::size_t>(static_cast<std::size_t>(scripted_pick),
                                              uniq.size() - 1)];
        }
        // Human play: a tutor resolving with NO searched target came from a PUT, not a cast (a Goblin
        // Lackey cheat, a Vial deploy, a Muxus reveal) -- there was no plan variant for the human to
        // pick in, so this used to search up cands.front() silently. Ask instead; -1 declines outright
        // ("you MAY search"). g_play_tutor_chooser is nulled by RevealLogPause for every
        // search/rollout/enumeration scope, so the search and every batch game keep taking the
        // heuristic front() and stay byte-identical. See GameLogger.h TutorChooser.
        if (g_play_tutor_chooser)
        {
            std::string chosen;
            const TutorAskResult r = AskHumanTutorPick(state, controller_index, pp, source_name,
                                                       /*baked=*/std::string{}, chosen);
            if (r == TutorAskResult::Declined)
            {
                // A "search ... then shuffle" the human FAILS TO FIND on still shuffles (CR 701.19b
                // lets the search come up empty; the printed shuffle is unconditional). Only a
                // "you MAY search" decline skips the search -- and with it the shuffle.
                if (HumanFailToFindShuffles(pp)) { ShuffleAfterSearch(state, controller_index); }
                return;
            }
            if (r == TutorAskResult::Chosen)   { want = chosen; }
        }
    }
    // CAST ROUTE (USER 2026-09-10, EDF seed 6 T4: "No dialog was provided for the second living
    // wish! It didn't let me choose"). A tutor cast from a committed plan carries a plan-baked
    // target, so the chooser above -- gated on an EMPTY target -- never fired for it, and the
    // human's only say was the plan-variant menu. That menu cannot express this decision:
    //
    //   * It bakes ONE target per cast at ENUMERATION time, against the pre-cast board. With TWO
    //     copies of the same tutor in one plan the enumeration handed BOTH casts the SAME name
    //     ("Living Wish -> Azorius Chancery, Living Wish -> Azorius Chancery"), and a wish pool is
    //     a SINGLETON pool -- so the second resolution found its target already gone and silently
    //     fetched NOTHING (the `idx < 0` guard below). One of the player's two spells evaporated.
    //   * Even with distinct names, the plan-time pick is made before the same-line casts resolve,
    //     so it cannot see what the earlier fetch took.
    //
    // Asking HERE fixes both at once: PerformTutor runs once per cast, in cast order, so each
    // instance gets its own frame, and each frame's candidate list is rebuilt from the LIVE zone --
    // the second wish is offered the pool the first one left behind. The plan's baked target is the
    // DEFAULT, which is what keeps every predating reference replaying its recorded line (see
    // AskHumanTutorPick). Chooser-gated, so search / rollout / autonomous play never reach it and
    // stay byte-identical.
    else if (!taped && human_repick && g_play_tutor_chooser)
    {
        std::string chosen;
        const TutorAskResult r = AskHumanTutorPick(state, controller_index, pp, source_name,
                                                   /*baked=*/want, chosen);
        if (r == TutorAskResult::Declined)   // declined, or the baked target is gone
        {
            if (HumanFailToFindShuffles(pp)) { ShuffleAfterSearch(state, controller_index); }   // CR 701.19b, as above
            return;
        }
        if (r == TutorAskResult::Chosen)   { want = chosen; }
    }
    // NAME-RESTRICTED WISH resolution guard (Legion Angel: "a card ... named Legion Angel").
    // TutorNumericFilterOk already enforces this at every ENUMERATION site, so this can only fire
    // if the two ever drift -- a future archetype provider overriding TutorCandidates without
    // consulting the helper, or a replayed reference carrying a stale baked target. Whiffing is
    // the right disposition, matching the `idx < 0` guard below: fetch nothing rather than fetch
    // the wrong card.
    if (!pp.wish_requires_name.empty() && want != pp.wish_requires_name) { return; }
    // MULTICOLORED-WISH resolution guard (Glittering Wish), the same drift guard: whiff rather than
    // fetch a card the restriction forbids. Read off the DEFINITION (a zone Card is a placeholder).
    if (pp.wish_requires_multicolored && !want.empty())
    {
        const CardDefinition* wd = CardDatabase::Instance().Lookup(want);
        if (wd == nullptr || !wd->card.IsMulticolored()) { return; }
    }
    tape_rec.name = want;   // the route tape's record of this resolution (see TapeRec above)
    // DIAGNOSTIC (MTG_TUTOR_CHOSEN_RANK, default off): where in the ranking did the SEARCH actually
    // land? Gated on g_real_resolution, so it reports only the target the engine commits to, never
    // the thousands of hypothetical tutors inside rollouts.
    //
    // This exists because the obvious instrument does not work. Forcing the tutor to rank k
    // (MTG_TUTOR_FORCE_RANK) and reading the resulting win turn CANNOT distinguish "the ranking put
    // the right card out of the window" from "restricting the axis changed which turn Matron is cast
    // in". Goblins s7007 gi371 is the proof: forced rank 6 and forced rank 10 both fetch a Goblin
    // Piledriver, but rank 6 casts Matron on T4 and rank 10 casts it on T3 -- different decisions,
    // different board states, so the rank labels refer to candidate lists that never coexist. Any
    // per-rank table built that way mislabels plan changes as ranking misses.
    //
    // Reading the committed choice has no such confound: see which rank the search commits to (the
    // axis scores every candidate since the tutor width was deleted, 2026-11-22). Ranks consistently
    // far down the list are a real ranking miss and the card names are trustworthy.
    //
    // Ranked over NAMES deduped in list order, because fetching by name always takes the first
    // matching library card -- three copies of Piledriver are one choice, not three, and counting
    // them separately would inflate every rank below them.
    if (g_real_resolution)
    {
        static const bool s_chosen_rank = EnvOn("MTG_TUTOR_CHOSEN_RANK");
        if (s_chosen_rank)
        {
            std::vector<std::string> cands = LiveTutorCandidates(state, controller_index, pp);
            std::vector<std::string> uniq;
            for (const std::string& c : cands)
            { if (std::find(uniq.begin(), uniq.end(), c) == uniq.end()) { uniq.push_back(c); } }
            int rank = -1;
            for (int i = 0; i < static_cast<int>(uniq.size()); ++i)
            { if (uniq[i] == want) { rank = i + 1; break; } }
            std::string top;
            for (int i = 0; i < static_cast<int>(uniq.size()) && i < 8; ++i)
            { top += (i ? " | " : "") + uniq[i]; }
            const std::string proof = TakeTutorProofSet();   // the provider's rule set (proof traces only)
            std::fprintf(stderr, "[tutor-chosen] T%d src=%s chose=%s rank=%d/%d :: %s%s%s%s%s\n",
                         state.turn_number, source_name.c_str(), want.c_str(),
                         rank, static_cast<int>(uniq.size()), top.c_str(),
                         proof.empty() ? "" : " ## rule=", proof.c_str(),
                         heurarm::t_job_name ? " ## job=" : "", heurarm::t_job_name ? heurarm::t_job_name : "");
        }
    }
    Player& ap = state.players[controller_index];
    // A WISH takes its card from OUTSIDE THE GAME (the sideboard), not the library. Each such card
    // is a SINGLETON, and erasing it here is what makes four Living Wishes see a shrinking pool
    // instead of fetching the same one-of four times.
    const bool wish = pp.wish_from_sideboard;
    // A REGROWTH (Auroral Procession / Reborn Hope): the zone is the GRAVEYARD. Like the wish it
    // searches no library, so it is exempt from the shuffle below for the same reason; the most
    // RECENT copy of a name is taken (any copy is the same card to every reader).
    const bool regrow = !wish && pp.tutor_from_graveyard;
    int idx = -1;
    if (wish)
    {
        for (int i = 0; i < static_cast<int>(ap.sideboard.size()); ++i)
        { if (ap.sideboard[i].m_name == want) { idx = i; break; } }
    }
    else if (regrow)
    {
        for (int i = static_cast<int>(ap.graveyard.size()) - 1; i >= 0; --i)
        {
            const Card& gc = ap.graveyard[static_cast<std::size_t>(i)];
            if (gc.m_name == want && !gc.IsTokenCard()) { idx = i; break; }   // a dead token is no card (CR 111.7)
        }
    }
    else
    {
        for (int i = 0; i < static_cast<int>(ap.library.size()); ++i)
        { if (ap.library[i].m_name == want) { idx = i; break; } }
    }
    if (idx < 0)   // chosen target no longer present (search/real drift guard): a fail-to-find
    {
        if (HumanFailToFindShuffles(pp))
        { tape_rec.name = routetape::WhiffShuffledName(); WhiffShuffle(state, controller_index, "tutor"); }
        return;
    }
    Card c = wish ? ap.sideboard[idx] : regrow ? ap.graveyard[static_cast<std::size_t>(idx)]
                                               : ap.library[idx];
    const int         fetched_num  = c.m_number;   // capture before the move into hand/library
    const std::string fetched_name = c.m_name;
    if (wish)        { ap.sideboard.erase(ap.sideboard.begin() + idx); }
    else if (regrow) { ap.graveyard.erase(ap.graveyard.begin() + idx); }
    else             { ap.library.erase(ap.library.begin() + idx); }
    // Searching the library shuffles it (CR 701.19) -- BEFORE a "put on top" placement
    // (you shuffle, then put the card on top). Deterministic + lockstep, ON BY DEFAULT
    // (opt-OUT is MTG_NO_SEARCH_SHUFFLE).
    //
    // A WISH IS EXEMPT, and this gate is REQUIRED rather than a nicety: a wish does not search a
    // library at all, so CR 701.19c never triggers -- and note the call is unconditional, NOT gated
    // on tutor_shuffle_after, so simply leaving that param false would not have skipped it. Letting
    // it run would shuffle a library nobody searched AND advance search_count, which seeds every
    // later fetch's deterministic reshuffle, so one wish would silently re-order every subsequent
    // fetch in the game.
    if (!wish && !regrow) { ShuffleAfterSearch(state, controller_index); }
    if (pp.tutor_to_hand)     { EnterHand(state, controller_index, std::move(c),
                                          regrow ? HandEntryReason::Recur
                                                 : HandEntryReason::Tutor); }
    else if (pp.tutor_to_top)
    {
        ap.library.insert(ap.library.begin(), std::move(c));
        // Intentional top-stack marker (see GameState::top_stacked_turn): the USER's gate for
        // every top-consumer model -- deliberate stacks only, never a coincidental known top.
        state.top_stacked_turn        = state.TurnSeq();
        state.top_stacked_card_number = fetched_num;   // identity, so a consumed stack self-invalidates
    }
    else if (pp.tutor_library_position > 1)
    {
        // Long-Term Plans: "then shuffle and put that card third from the top" -- AFTER the search
        // shuffle above. Ruling: "If there are fewer than 3 cards in your library, put the card on
        // the bottom", which is exactly this clamp (index N-1, or the end of a shorter library).
        // NOT a top stack: top_stacked_turn stays unset, so no next-draw consumer arms on it (the
        // top is a shuffled card). Shared by both worlds, so lockstep by construction.
        const std::size_t at = std::min<std::size_t>(
            static_cast<std::size_t>(pp.tutor_library_position - 1), ap.library.size());
        ap.library.insert(ap.library.begin() + static_cast<std::ptrdiff_t>(at), std::move(c));
    }

    // Record WHAT was searched up so the replay viewer shows it (real play only -- the reveal
    // logger is null during search/rollout, so this is byte-identical to the suite). Modelled as
    // a one-card reveal "kept" by the tutor (the fetched-to-hand/top card).
    if (RevealVisible())
    {
        // Disposition must match the tutor's actual placement: Enlightened/Idyllic Tutor put the
        // card on TOP of the library, not in hand (2026-08-06 claude-play sweep flag, seed 9005).
        EmitReveal(state.turn_number, source_name + (regrow ? " (returned from graveyard)"
                                                            : " (searched)"),
                   { fetched_num }, { fetched_name }, { fetched_num }, {},
                   /*dispositions*/ { pp.tutor_to_top ? std::string("to top")
                                      : pp.tutor_library_position == 2 ? std::string("2nd from top")
                                      : pp.tutor_library_position == 3 ? std::string("3rd from top")
                                      : pp.tutor_library_position > 3
                                          ? std::to_string(pp.tutor_library_position) + "th from top"
                                          : std::string("to hand") });
    }

    // Gamble: "then discard a card at random." Deterministic so the rollout and the real executor
    // pick the IDENTICAL victim -- the search resolves it clairvoyantly (the engine-wide
    // known-library simplification), but it can still hit the just-tutored card (the real Gamble
    // risk on a small hand). Only fires for to-hand tutors that set the flag; off everywhere else.
    //
    // The victim is an index into the hand AS STORED, so storage order IS part of the rollout/executor
    // lockstep contract. The one place the two worlds laid the hand out differently was staged cards:
    // the executor holds them out of hand between TakeTurn passes and re-appends them at each pass's
    // head, while the rollout kept them in place, so a card drawn in between sat on opposite sides of
    // them and the same index shed a different card (hinata overnight d5 s5005 gi13: the executor's
    // Gamble discarded a Reality Spasm the verified T5 line cast; realised T7). The rollout now
    // reproduces the executor's layout at every pass head (TurnSolver.cpp MergeStagedToHandEnd), and
    // over the hinata smoke + regression searched cells every executor Gamble discard (322) has a search
    // discard at the same hand, in the same order, shedding the same card. An earlier opt-in fix drew
    // over ascending m_number instead (MTG_CANON_TUTOR_DISCARD, deleted 2026-10-01): it hid the layout
    // difference rather than removing it, and it re-dealt every Gamble game. See
    // docs/design/rollout-executor-lockstep.md #5.
    //
    // ORDER OF FIXES MATTERS. Any index-based pick lands on a different card when the two hands differ
    // in CONTENT, however it is laid out. Two upstream fixes had to land first -- the rollout counting
    // staged cards toward the 7-card cleanup limit (SimulateEndAndStartNextTurn) and the rollout not
    // stamping a played land's per-copy m_number (PlayLandByName), which made a Karoo bounce hand the
    // rollout an unnumbered Island. See docs/design/rollout-executor-lockstep.md.
    if (pp.discard_random_after_tutor && pp.tutor_to_hand && !ap.hand.empty())
    {
        uint64_t mix = state.game_seed * 0x9E3779B97F4A7C15ull
                     + (static_cast<uint64_t>(state.TurnSeq()) + 1) * 0xD1B54A32D192ED03ull
                     + (state.search_count + 1) * 0xCA5A826395121157ull
                     + ap.hand.size();
        mix ^= mix >> 30; mix *= 0xBF58476D1CE4E5B9ull;
        mix ^= mix >> 27; mix *= 0x94D049BB133111EBull;
        mix ^= mix >> 31;
        mix = SaltSeed(mix, g_shuffle_eval ? state.shuffle_salt_search : state.shuffle_salt);   // shuffle-variance: a mid-game random event
        const int victim = static_cast<int>(mix % ap.hand.size());
        const int         victim_num  = ap.hand[victim].m_number;
        const std::string victim_name = ap.hand[victim].m_name;
        // Discard goes to the graveyard (CR 701.8 / a discarded card is put into its owner's
        // graveyard) -- the prior code erased it from hand without rezoning, so the card silently
        // left the game and never showed up in the graveyard zone. Inert for the search on every
        // current deck (no Gamble deck reads graveyard contents -- no retrace/delve/escape/
        // threshold), so this only restores the correct zone + surfaces the card to the viewer.
        static const bool dtrace = EnvOn("MTG_DISCARD_TRACE");
        if (dtrace)
        {
            std::string hs;
            for (const Card& hc : ap.hand)
            { hs += hc.m_name.str(); hs += "#"; hs += std::to_string(hc.m_number); hs += ","; }
            std::fprintf(stderr,
                         "[discard] real=%d T%d seed=%llu search_count=%llu handsize=%zu victim=%d(%s) hand=[%s]\n",
                         g_real_resolution ? 1 : 0, state.turn_number, static_cast<unsigned long long>(state.game_seed),
                         static_cast<unsigned long long>(state.search_count), ap.hand.size(),
                         victim, victim_name.c_str(), hs.c_str());
        }
        // THE SHARED DISCARD HOOK (Vampires A1); a madness card's trigger resolves after the spell.
        std::vector<MadnessPending> mq;
        DiscardCardFromHand(state, controller_index, victim, &mq, source_name);
        if (g_reveal_logger) { g_reveal_logger->LogDiscard(victim_num, victim_name); }
        ResolveEffectMadness(state, mq, source_name);
    }
}

// Light-Paws, Emperor's Voice: an Aura you CAST just resolved (mv = its mana value). For each
// Light-Paws you control, search your library for an Aura with mana value <= mv and a name different
// from every Aura you control (and whose own enchant restriction Light-Paws satisfies), put it onto
// the battlefield attached to that Light-Paws, then shuffle. WHICH aura is a heuristic pick (highest
// power contribution; disclosed 6a). The put does NOT re-trigger (it was not cast) -> bounded to one
// fetch per cast aura. Deterministic + lockstep (executor + rollout call it identically).
void PerformLightPawsAttach(GameState& state, int controller, int cast_aura_mv,
                                   const char* side)
{
    Player& ap = state.players[controller];
    // Light-Paws fetch/shuffle trace (MTG_LP_TRACE; DIAGNOSIS ONLY). `side` distinguishes the
    // rollout's committed-line replay (APPLY) from the real executor (EXEC) so the two fetch
    // sequences can be diffed -- how the legend-rule divergence below was found. Static: one getenv
    // for the process, so the off case is a predictable branch in this hot path.
    static const bool lp_trace = EnvOn("MTG_LP_TRACE");
    if (lp_trace)
    {
        int nlp = 0; std::string lpnums;
        for (const Permanent& q : state.battlefield)
        {
            const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
            if (qd && qd->params.aura_cast_tutor_attach && q.controller_index == controller)
            { ++nlp; lpnums += " #" + std::to_string(q.card.m_number); }
        }
        std::fprintf(stderr, "[lp:%s] turn=%d ENTER mv=%d search_count=%llu libsize=%zu lightpaws=%d[%s] top=%s\n",
                     side, state.turn_number, cast_aura_mv,
                     static_cast<unsigned long long>(state.search_count), ap.library.size(),
                     nlp, lpnums.c_str(),
                     ap.library.empty() ? "-" : ap.library[0].m_name.str().c_str());
    }
    // Names of every Aura the controller currently controls (the "different name than each Aura you
    // control" restriction). Recomputed per Light-Paws (a prior fetch adds a name).
    for (int li = 0; li < static_cast<int>(state.battlefield.size()); ++li)
    {
        const Permanent lp = state.battlefield[li];   // copy: library edits below don't touch it, but
        const CardDefinition* lpd = CardDatabase::Instance().LookupCached(lp.card);
        if (!lpd || !lpd->params.aura_cast_tutor_attach) { continue; }
        if (lp.controller_index != controller) { continue; }

        std::unordered_set<std::string> controlled_aura_names;
        for (const Permanent& p : state.battlefield)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.is_aura && p.controller_index == controller)
            { controlled_aura_names.insert(p.card.m_name); }
        }
        // Whether Light-Paws satisfies a candidate aura's own enchant restriction right now.
        auto lp_now = [&]() -> const Permanent& {
            for (Permanent& q : state.battlefield)
                if (q.card.m_number == lp.card.m_number && q.controller_index == controller) { return q; }
            return state.battlefield[li];
        };
        // Eligibility of a library Aura as a Light-Paws fetch: an Aura with MV <= the cast Aura's, a
        // name not already among the Auras you control, and whose own enchant restriction Light-Paws
        // itself satisfies right now. Shared by the heuristic pick and the human-play chooser view so
        // the two can never disagree on which Auras are fetchable.
        auto eligible = [&](int i, const CardDefinition* d) -> bool {
            if (!d || !d->params.is_aura) { return false; }
            if (d->card.m_mana_cost.ManaValue() > cast_aura_mv) { return false; }
            if (controlled_aura_names.count(ap.library[i].m_name)) { return false; }
            if (d->params.aura_enchant_requires == "another_aura" && !CreatureHasAura(lp_now(), state)) { return false; }
            if (d->params.aura_enchant_requires == "modified"     && !CreatureIsModified(lp_now(), state)) { return false; }
            return true;
        };
        // WHICH Aura to fetch is provider-owned (LightPawsAuraCandidates). This is a TUTOR, and it
        // was the one tutor in the engine that did not route through a provider. The base rule --
        // rank by the power the Aura would REALIZE if attached now, ties to higher MV -- is the
        // historical pick, so this is byte-identical. (A scaling Aura grants per matching permanent,
        // so on a wide board its true contribution dwarfs a flat +N; the old static coefficient
        // undervalued exactly those payoff Auras. MTG_LEGACY_LIGHTPAWS_STATIC restores it.)
        std::vector<int> lp_legal;
        for (int i = 0; i < static_cast<int>(ap.library.size()); ++i)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(ap.library[i]);
            if (eligible(i, d)) { lp_legal.push_back(i); }
        }
        if (lp_legal.empty()) { continue; }   // no eligible aura -> no put
        const std::vector<int> lp_ranked = ResolveProvider(state).LightPawsAuraCandidates(
            state, controller, lp_now(), lp_legal);
        if (lp_ranked.empty()) { continue; }   // provider declined the "may search"
        int best_idx = lp_ranked.front();

        // Human play (--claude-play/viewer): let the player choose WHICH Aura Light-Paws fetches (or
        // decline -- it is a "may search"). Nulled by RevealLogPause for every search/rollout scope, so
        // this fires only for the REAL resolution and autonomous play is byte-identical (chooser null ->
        // the heuristic best_idx path is untouched, no allocation). Show the whole library Aura pool (a
        // search reveals the library) with the fetchable ones flagged legal; the reply is an index into
        // that pool, or -1 to fetch nothing. Following the AI default (heur_pool_idx) reproduces best_idx.
        if (g_play_lightpaws_chooser)
        {
            std::vector<Card> pool; std::vector<int> pool_lib_index, legal;
            int heur_pool_idx = -1;
            for (int i = 0; i < static_cast<int>(ap.library.size()); ++i)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(ap.library[i]);
                if (!d || !d->params.is_aura) { continue; }
                int pi = static_cast<int>(pool.size());
                pool.push_back(ap.library[i]);
                pool_lib_index.push_back(i);
                if (eligible(i, d)) { legal.push_back(pi); }
                if (i == best_idx) { heur_pool_idx = pi; }
            }
            int picked = (*g_play_lightpaws_chooser)(state, controller, lp.card.m_name.str(),
                                                     pool, legal, heur_pool_idx);
            bool ok = (picked == -1);
            for (int li : legal) { if (li == picked) { ok = true; break; } }
            if (ok && picked == -1) { continue; }           // human declined the optional search
            if (ok) { best_idx = pool_lib_index[picked]; }   // else out-of-range reply -> keep heuristic
        }

        Card fetched = ap.library[best_idx];
        if (lp_trace)
        {
            // `rank` replaces the old `contrib` print: the ranking now lives in the provider, so the
            // engine no longer holds the winning score -- the position in the ranked list is the
            // equivalent diagnostic (0 = the provider's top pick).
            std::fprintf(stderr, "[lp:%s] turn=%d FETCH %s (idx=%d, rank=0/%zu)\n",
                         side, state.turn_number, fetched.m_name.str().c_str(), best_idx,
                         lp_ranked.size());
        }
        ap.library.erase(ap.library.begin() + best_idx);
        Permanent perm;
        const CardDefinition* fd = CardDatabase::Instance().LookupCached(fetched);
        perm.card              = fd ? fd->card : fetched;
        perm.card.m_number     = fetched.m_number;
        perm.controller_index  = controller;
        perm.owner_index       = controller;
        perm.entered_this_turn = true;
        perm.aura_attached_to  = lp.card.m_number;   // attached to Light-Paws
        state.battlefield.push_back(perm);
        // An entering Aura's own ETB (Colossification: tap enchanted creature). Main-phase cast
        // trigger -> the respond window applies. No-op for every Aura without aura_etb_tap_host.
        ResolveAuraEnterTapHost(state, static_cast<int>(state.battlefield.size()) - 1,
                                /*respond_window=*/true);
        ShuffleAfterSearch(state, controller);
        if (lp_trace)
        {
            std::fprintf(stderr, "[lp:%s] turn=%d POST-SHUFFLE search_count=%llu top=%s;%s;%s\n",
                         side, state.turn_number,
                         static_cast<unsigned long long>(state.search_count),
                         ap.library.size() > 0 ? ap.library[0].m_name.str().c_str() : "-",
                         ap.library.size() > 1 ? ap.library[1].m_name.str().c_str() : "-",
                         ap.library.size() > 2 ? ap.library[2].m_name.str().c_str() : "-");
        }
    }
}

// Muxus, Goblin Grandee: "reveal the top six cards; put all Goblin creature cards with mana value
// 5 or less onto the battlefield and the rest on the bottom of your library in a random order."
// Deterministic reveal order (the printed "random" bottom order is unobservable in goldfishing --
// same accepted collapse as etb_dig). Each put creature enters through FireOwnEtbTriggers, so a
// revealed Siege-Gang/Mogg fires its own ETB tokens (the cascade). Lockstep executor + rollout.
void PerformMuxusReveal(GameState& state, int controller, const CardParams& pp)
{
    Player& ap = state.players[controller];
    if (pp.etb_reveal_count <= 0 || ap.library.empty()) { return; }

    // Draw the top N off the library (removes them); DrawN caps at the library size.
    std::vector<Card> revealed;
    ap.library.DrawN(pp.etb_reveal_count, revealed);
    if (revealed.empty()) { return; }
    std::vector<int>         revealed_nums;
    std::vector<std::string> revealed_names;
    for (const Card& rc : revealed)
    { revealed_nums.push_back(rc.m_number); revealed_names.push_back(rc.m_name.str()); }

    auto matches_put = [&](const Card& raw) -> bool {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(raw);
        const Card& c = d ? d->card : raw;
        if (pp.etb_reveal_put_creatures_only && !c.IsCreature()) { return false; }
        if (pp.etb_reveal_put_max_mv > 0 && c.m_mana_cost.ManaValue() > pp.etb_reveal_put_max_mv)
        { return false; }
        for (const std::string& sub : pp.etb_reveal_put_subtypes)
        { if (CardHasSubtype(c, sub)) { return true; } }
        return pp.etb_reveal_put_subtypes.empty();
    };

    // Report WHAT MUXUS DID, not just what it saw: the old call passed empty kept/bottomed lists, so
    // the viewer history showed six revealed cards with no indication of which hit the battlefield and
    // which went to the bottom. The split is MANDATORY, not a choice -- the card reads "put ALL Goblin
    // creature cards with mana value 5 or less onto the battlefield and the rest on the bottom" -- so
    // this is pure reporting. Computed here, before the put loop mutates the battlefield, and gated on
    // g_reveal_logger (null in search/rollout), so play stays byte-identical.
    if (RevealVisible())
    {
        std::vector<int>         put_nums, bottom_nums;
        std::vector<std::string> labels;
        for (const Card& rc : revealed)
        {
            const bool put = matches_put(rc);
            (put ? put_nums : bottom_nums).push_back(rc.m_number);
            labels.push_back(put ? "\xE2\x86\x92 battlefield" : "\xE2\x86\x92 bottom of library");
        }
        EmitReveal(state.turn_number, "Muxus (reveal)", revealed_nums, revealed_names,
                   put_nums, bottom_nums, /*dispositions*/ labels);
    }

    // Put matching cards onto the battlefield (each fires its own ETB cascade); bottom the rest.
    for (const Card& raw : revealed)
    {
        if (matches_put(raw))
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(raw);
            Permanent perm;
            perm.card              = d ? d->card : raw;
            perm.card.m_number     = raw.m_number;
            perm.controller_index  = controller;
            perm.owner_index       = controller;
            perm.entered_this_turn = true;
            state.battlefield.push_back(perm);
            const int slot = static_cast<int>(state.battlefield.size()) - 1;
            FireEtbWatchers(state, controller, slot);      // others watching the entry
            FireOwnEtbTriggers(state, controller, slot);   // the put creature's own ETB triggers
        }
        else
        {
            ap.library.push_back(raw);   // to the bottom of the library
        }
    }
}

// Genesis Wave: "Reveal the top X cards of your library. You may put any number of permanent cards
// with mana value X or less from among them onto the battlefield. Then put all cards revealed this
// way that weren't put onto the battlefield into your graveyard." (reveal_x_put_permanents)
//
// `x` is the value the ENUMERATION scored, threaded through Action/StackEntry chosen_x. It gates the
// reveal depth AND the mana-value cap, and is clamped here to >= 0 so the executor's
// `entry.chosen_x.value_or(-1)` and the rollout's raw int reach the same resolution. NEVER re-derive
// X from the mana spent (the tutor_mv_max_is_x discipline).
//
// FIVE THINGS THIS FUNCTION GETS RIGHT ON PURPOSE:
//
//  1. SIMULTANEITY IS THE CARD, not a refinement. "Put ... onto the battlefield" is ONE event, so
//     every entrant's watchers are already live when any enter-TRIGGER resolves (the paired-Soul-
//     Warden ruling, CR 603.6d). Hence TWO passes: pass 1 appends every selected permanent, pass 2
//     fires the cascades in reveal order (CR 603.3b -- the controller orders their own simultaneous
//     triggers; reveal order is the disclosed, deterministic choice). Copying
//     PerformTutorToBattlefield's per-put sequential loop instead would silently UNDERCOUNT every
//     (watcher-entered-after-entrant) pair, and on this deck that IS the payoff: a Wave putting N
//     creatures with A Verdant Sun's Avatars live must gain life A x N times (each Avatar sees every
//     simultaneous entrant AND itself), and each of those is a separate life-gain EVENT (CR 119.10)
//     through the shared GainLife -- so a separate +1/+1 counter batch on each Ageless Entity and a
//     separate Nykthos Paragon look. PerformUpkeepSacTutor is the precedent; this is its shape.
//  2. PASS 2 RE-FINDS BY PER-COPY CARD NUMBER, never battlefield.back(): an earlier entrant's
//     cascade can append tokens or erase lower slots (a sweep, a Karoo bounce), so a cached index is
//     stale. A permanent that is GONE by its turn in pass 2 (a land its own neighbour's mandatory
//     Karoo bounce returned to hand) is skipped -- it did not stay.
//  3. LIBRARY CARDS ARE NAME-ONLY PLACEHOLDERS WITH EMPTY TYPE MASKS. Every type and mana-value
//     test goes through LookupCached (the ExileTop / ApplyRadMill trap). `raw.IsCreature()` here is
//     silently false for everything, which would make the Wave put nothing at all.
//  4. LANDS GO THROUGH EnterLand, NOT the land drop -- a land put by an effect is not PLAYED, so
//     lands_played_this_turn is untouched BY CONSTRUCTION. Their own triggered ETBs (Karoo bounce,
//     land lifegain) are deferred to PASS 2 via ResolveLandEnterEtbExtras for reason 1: Blossoming
//     Sands' 1 life must be seen by an Ageless Entity that entered alongside it. A put land DOES
//     trigger landfall (the trigger watches the zone change, not the land drop): EnterLand is told
//     not to fire it in pass 1, and PASS 3 fires it once per placed land after the enter triggers,
//     through the landfall chokepoint (OnLandEntered) with a pre-trigger target snapshot -- so every
//     landfall watcher on the battlefield, including one put by this same Wave, sees every land
//     (CR 603.6a). A put MDFC enters FRONT face up (CR 712.12): the library card IS the front.
//  5. NO SHUFFLE. This is not a search. Both neighbouring helpers (PerformTutorToBattlefield,
//     PerformUpkeepSacTutor) end in ShuffleAfterSearch; inheriting that would be a rules error AND
//     would scramble the library the clairvoyant search depends on.
void PerformGenesisWave(GameState& state, int controller, int x, const std::string& source_name)
{
    // `controller` is the ACTIVE player at both call sites (a Sorcery resolves on its controller's
    // own main phase: the executor passes entry.controller_index, the rollout state.active_player_index).
    // That matters for the land path: EnterLand builds its permanent under state.active_player_index,
    // so pass 2's re-find -- which matches on `controller` -- relies on the two being the same.
    x = std::max(0, x);   // see the header note: clamps the executor's value_or(-1)
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    if (x <= 0 || ap.library.empty()) { return; }

    // Reveal the top X (DrawN removes them and caps at the library size). The cards leave the
    // library regardless of the subset chosen below, so the post-Wave library is a function of x
    // alone -- identical in both worlds, and the clairvoyant top both of them read stays equal.
    std::vector<Card> revealed;
    ap.library.DrawN(x, revealed);
    if (revealed.empty()) { return; }

    // Legality, off the DEFINITION card: a permanent card (Card::IsPermanentCard) whose mana value
    // is <= x. Lands are mana value 0, so every land qualifies at any x >= 1 -- the Wave's floor is
    // "put your lands and dorks", never a whiff.
    std::vector<int>  legal_rev;   // indices into `revealed`
    std::vector<Card> candidates;  // the same cards, for the provider + the human chooser
    legal_rev.reserve(revealed.size());
    candidates.reserve(revealed.size());
    for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(revealed[static_cast<std::size_t>(i)]);
        if (d == nullptr) { continue; }
        if (!d->card.IsPermanentCard()) { continue; }
        if (d->card.m_mana_cost.ManaValue() > x) { continue; }
        legal_rev.push_back(i);
        candidates.push_back(revealed[static_cast<std::size_t>(i)]);
    }

    // "You may put ANY NUMBER" -- ONE provider call per resolution (never per entrant). Indices into
    // `candidates`. Not a searched axis: see DecisionProvider::GenesisWavePutPicks.
    std::vector<int> picks;
    if (!candidates.empty())
    { picks = ResolveProvider(state).GenesisWavePutPicks(state, controller, candidates, x); }

    // Human-play multi-pick, reusing the generic `dragon` chooser (already reused by Bilbo for "any
    // number of creature cards"). The provider's subset is a PRESELECTED DEFAULT, not a plan pin, so
    // an EMPTY reply STANDS (put nothing) and the engine never tops the selection back up. The
    // pointer is nulled by RevealLogPause for every search/rollout/enumeration scope, so autonomous
    // play and the search are byte-identical to the rule above.
    if (g_play_dragon_chooser != nullptr && !candidates.empty())
    {
        const int max_puts = static_cast<int>(candidates.size());   // "any number"
        std::vector<int> heur = picks;
        std::sort(heur.begin(), heur.end());
        heur.erase(std::unique(heur.begin(), heur.end()), heur.end());
        const std::string src = source_name.empty() ? std::string("Genesis Wave") : source_name;
        std::vector<int> chosen =
            (*g_play_dragon_chooser)(state, controller, src, candidates, max_puts, heur);
        std::sort(chosen.begin(), chosen.end());
        chosen.erase(std::unique(chosen.begin(), chosen.end()), chosen.end());
        picks.clear();
        for (int c : chosen)
        { if (c >= 0 && c < static_cast<int>(candidates.size())) { picks.push_back(c); } }
    }

    // Reveal-order put flags over `revealed` (the provider/human may return indices in any order).
    std::vector<bool> put_flag(revealed.size(), false);
    for (int c : picks)
    {
        if (c < 0 || c >= static_cast<int>(legal_rev.size())) { continue; }
        put_flag[static_cast<std::size_t>(legal_rev[static_cast<std::size_t>(c)])] = true;
    }

    // Report WHAT THE WAVE DID, with explicit per-card dispositions -- the Muxus precedent, and
    // MANDATORY rather than cosmetic: without the split the viewer history shows X cards revealed
    // with no indication of what happened to any of them. This is a public REVEAL (not Turntimber's
    // "look at"), so showing the human exactly these cards leaks nothing. Gated on RevealVisible()
    // (g_reveal_logger ALONE is wrong -- it is null in the mode a human is watching), and computed
    // before the puts mutate the battlefield.
    if (RevealVisible())
    {
        std::vector<int>         rev_nums, put_nums, gy_nums;
        std::vector<std::string> rev_names, labels;
        for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
        {
            const Card& rc = revealed[static_cast<std::size_t>(i)];
            rev_nums.push_back(rc.m_number);
            rev_names.push_back(rc.m_name.str());
            (put_flag[static_cast<std::size_t>(i)] ? put_nums : gy_nums).push_back(rc.m_number);
            labels.push_back(put_flag[static_cast<std::size_t>(i)]
                             ? "\xE2\x86\x92 battlefield" : "\xE2\x86\x92 graveyard");
        }
        EmitReveal(state.turn_number,
                   (source_name.empty() ? std::string("Genesis Wave") : source_name)
                       + " (reveal X=" + std::to_string(x) + ")",
                   rev_nums, rev_names, put_nums, gy_nums, /*dispositions*/ labels);
    }

    // ---- PASS 1: every selected permanent enters SIMULTANEOUSLY (no triggers yet) ----------------
    // Each land's enters-tapped condition is judged against the battlefield BEFORE any of the Wave's
    // permanents arrive (CR 614.12; the fastland ruling: lands entering at the same time are not
    // counted). Decided up front, in reveal order, then handed to EnterLand as a pre-decided answer.
    // Byte-identical for every land whose entry ignores the board (basics, plain tapped lands, Karoos,
    // pathways): their answer cannot depend on what else entered. LandEntersTapped's own side effect
    // (a shock land's life payment) still happens once per land, in the same order.
    std::vector<signed char> pre_tapped(revealed.size(), -1);   // -1 = not a put land
    for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
    {
        if (!put_flag[static_cast<std::size_t>(i)]) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(revealed[static_cast<std::size_t>(i)]);
        if (d == nullptr || !d->card.IsLand()) { continue; }
        pre_tapped[static_cast<std::size_t>(i)] = LandEntersTapped(state, *d) ? 1 : 0;
    }
    struct Placed { InternedName name; int number; const CardDefinition* def; bool is_land; };
    std::vector<Placed> placed;
    placed.reserve(picks.size());
    int n_put = 0;
    // As-enters +1/+1 counters (Mossborn Hydra) belong to THIS event, so they are applied here in
    // pass 1, at the doubler shift of the board BEFORE the event (CR 614.12), and the scope below
    // keeps FireEtbWatchers from applying them again -- so an earlier entrant's trigger in pass 2
    // (Primeval Titan's lands) already finds the Hydra grown. See EntersWithPreappliedScope.
    // The shift is read BEFORE the first push, and only when a selected card carries the param, so a
    // Wave that puts no such card reads nothing new.
    std::vector<int> enters_with_done;
    int enters_with_shift = 0;
    const std::size_t pre_event_board_size = state.battlefield.size();
    for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
    {
        if (!put_flag[static_cast<std::size_t>(i)]) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(revealed[static_cast<std::size_t>(i)]);
        if (d != nullptr && (d->params.enters_with_plus_counters > 0
            || !d->params.enters_with_plus_counters_per_other_subtype.empty()
            || d->params.vanishing_counters > 0))
        { enters_with_shift = DoublerShift(state, controller, /*for_tokens=*/false); break; }
    }
    // ONE event for every trigger pass below: a token made while it resolves (a Scute Swarm copy from the
    // first land's landfall) did not exist when the Wave's lands entered -- it neither triggers for them nor
    // is a target of their triggers (LandfallSimultaneousScope; the target snapshot below says the same).
    LandfallSimultaneousScope lf_event(state);
    for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
    {
        if (!put_flag[static_cast<std::size_t>(i)]) { continue; }
        const Card&           raw = revealed[static_cast<std::size_t>(i)];
        const CardDefinition* d   = CardDatabase::Instance().LookupCached(raw);
        if (d == nullptr) { continue; }
        if (d->card.IsLand())
        {
            // resolve_full_etb stays FALSE: the Karoo bounce and the land lifegain are TRIGGERED
            // abilities and belong in pass 2, with everything else's (see header note 4).
            // fire_landfall FALSE for the same reason: landfall is a trigger too, and it fires in
            // PASS 3 below, once every entrant is on the battlefield and their enter triggers have
            // resolved (header note 4).
            EnterLand(state, *d, raw.m_number, /*resolve_full_etb=*/false, /*fire_landfall=*/false,
                      pre_tapped[static_cast<std::size_t>(i)] == 1 ? LandEntryTap::PreDecidedTapped
                                                                     : LandEntryTap::PreDecidedUntapped);
        }
        else
        {
            Permanent perm;
            perm.card              = d->card;
            perm.card.m_number     = raw.m_number;
            perm.controller_index  = controller;
            perm.owner_index       = controller;
            perm.entered_this_turn = true;   // summoning sick: the Wave's board cannot attack today
            ApplyEntersWithOnPut(perm, *d, enters_with_shift, enters_with_done,
                                 state, pre_event_board_size);   // no-op unless the param
            state.battlefield.push_back(perm);
        }
        placed.push_back(Placed{ raw.m_name, raw.m_number, d, d->card.IsLand() });
        ++n_put;
    }
    // Over every trigger pass below: the copies pass 1 already gave their as-enters counters.
    EntersWithPreappliedScope enters_with_scope(enters_with_done.empty() ? g_enters_with_preapplied
                                                                         : &enters_with_done);

    // "Then put all cards revealed this way that weren't put onto the battlefield into your
    // graveyard" -- part of the SPELL's resolution, so before the enter-triggers resolve. Reveal
    // order. Nothing in this deck reads the graveyard, but the MILL is real: it removes cards the
    // clairvoyant search reads and bins our own Genesis Waves and Feed the Clans.
    int n_milled = 0;
    for (int i = 0; i < static_cast<int>(revealed.size()); ++i)
    {
        if (put_flag[static_cast<std::size_t>(i)]) { continue; }
        ap.graveyard.push_back(revealed[static_cast<std::size_t>(i)]);
        ++n_milled;
    }

    auto find_slot = [&](const Placed& pl) -> int {
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& q = state.battlefield[static_cast<std::size_t>(i)];
            if (q.controller_index == controller && !q.is_token
                && q.card.m_number == pl.number && q.card.m_name == pl.name)
            { return i; }
        }
        return -1;   // gone (e.g. a neighbour's mandatory Karoo bounce returned it to hand)
    };

    // ---- WHICH TRIGGER ORDER (CR 603.3b: the controller orders their own simultaneous triggers) ----
    // The Wave's own entrants' enter triggers, every landfall trigger the Wave's lands cause, and the
    // lands' own enter triggers all go on the stack together, and the ORDER is the controller's
    // choice. Two orders are used:
    //
    //   LEGACY (reveal order, interleaved) -- every game in which nothing can observe the difference:
    //   no landfall watcher is on the battlefield or among the entrants, and no entrant counts lands
    //   as its ETB resolves. Byte-identical to the pre-landfall Wave (SelesnyaLifegain).
    //
    //   LANDFALL ORDER -- otherwise, by a DOMINANCE argument rather than a heuristic (it can only
    //   move value one way for every trigger pair in the pool, against the passive goldfish):
    //     2a. every entrant's enter-watchers, then the OWN ETBs that create or count (Avenger's and
    //         Phylath's Plants, Baloths/Omnath bodies' watchers, ...) -- in reveal order;
    //     3.  LANDFALL, once per placed land: Avenger's "each Plant" counter now reaches the Plants
    //         2a just made (never fewer recipients than any earlier slot would give); tokens, life and
    //         quest counters commute with everything in 2a;
    //     2b. the ETBs that READ or SHRINK the board last: an own-permanent destroyer (Terastodon,
    //         Acidic Slime, Shriekmaw), Craterhoof's creature-count pump (the landfall Beasts and
    //         Elementals are on the battlefield to be counted and pumped), and each land's own
    //         triggers (the Karoo bounce, land lifegain). Removing a land AFTER the counting ETBs and
    //         after landfall can only raise those counts; it cannot un-trigger a landfall.
    //   The one class this ordering could put on the wrong side is a "first life gain each turn"
    //   reader (Nykthos Paragon) racing Courser's 1 life against a bigger gain -- not reachable by
    //   any list holding both today; disclosed (6a) rather than modelled.
    bool landfall_order = false;
    for (const Placed& pl : placed)
    {
        if (pl.def->landfall_watcher || pl.def->params.etb_tokens_per_land > 0) { landfall_order = true; break; }
    }
    if (!landfall_order)
    {
        for (const Permanent& q : state.battlefield)
        {
            if (q.controller_index != controller || q.def_absent) { continue; }
            const CardDefinition* qd = CardDatabase::Instance().LookupCached(q.card);
            if (qd != nullptr && qd->landfall_watcher) { landfall_order = true; break; }
        }
    }

    if (!landfall_order)
    {
        // ---- PASS 2 (LEGACY): the enter-triggers, in reveal order -----------------------------
        for (const Placed& pl : placed)
        {
            int slot = find_slot(pl);
            if (slot < 0) { continue; }
            // The universal cascade: Avatars see the entrant. fire_landfall FALSE -- a land placed by
            // pass 1 deferred its landfall (EnterLand), and with no watcher anywhere there is none.
            FireEtbWatchers(state, controller, slot, /*fire_landfall=*/false);
            slot = find_slot(pl);
            if (slot < 0) { continue; }
            // kEtbKxHeuristic: a PUT entry carries no searched destroy-K axis, so project K at
            // resolution (the Natural Order / Turntimber put convention).
            FireOwnEtbTriggers(state, controller, slot, std::string(), kEtbKxHeuristic);
            if (pl.is_land)
            {
                slot = find_slot(pl);
                if (slot < 0) { continue; }
                ResolveLandEnterEtbExtras(state, *pl.def, slot);
            }
        }
    }
    else
    {
        // LANDFALL TARGET SNAPSHOT (OnLandEntered's simultaneity rule). The event is complete --
        // every entrant is on the battlefield -- and no trigger has resolved yet, so THIS is the
        // board a targeted landfall trigger (Phylath) chooses its target from as it is put on the
        // stack (CR 603.3d). A Plant an Avenger put by this same Wave makes in 2a does not exist yet
        // and is therefore not a legal target for these triggers; with no Plant at all they are
        // removed and do nothing (no over-credit).
        std::vector<int> landfall_targets;
        landfall_targets.reserve(state.battlefield.size());
        for (const Permanent& q : state.battlefield)
        { if (q.controller_index == controller) { landfall_targets.push_back(q.card.m_number); } }

        // An own ETB that reads or shrinks the board belongs to 2b (see the order note above).
        auto late_own_etb = [](const CardParams& pp)
        {
            return pp.etb_destroy_own_noncreature_max > 0 || pp.etb_destroy_artifact_enchantment_land
                || pp.etb_destroy_artifact_enchantment   // Indrik Stomphowler
                || pp.etb_destroy_nonartifact_nonblack || pp.etb_team_pump_per_creature
                || pp.etb_other_creatures_pump_power != 0 || pp.etb_other_creatures_pump_tough != 0
                || pp.etb_other_creatures_grant_vigilance;   // End-Raze: pumps the simultaneous entrants too
        };

        // ---- PASS 2a: enter-watchers for every entrant, then the early own ETBs ---------------
        for (const Placed& pl : placed)
        {
            int slot = find_slot(pl);
            if (slot < 0) { continue; }
            FireEtbWatchers(state, controller, slot, /*fire_landfall=*/false);   // pass 3 fires it
            // A land's own FireOwnEtbTriggers runs here too, exactly as in the legacy pass (an
            // as-enters choice such as etb_choose_color lives there); only its bounce / lifegain
            // (ResolveLandEnterEtbExtras) waits for 2b.
            if (late_own_etb(pl.def->params)) { continue; }
            slot = find_slot(pl);
            if (slot < 0) { continue; }
            FireOwnEtbTriggers(state, controller, slot, std::string(), kEtbKxHeuristic);
        }

        // ---- PASS 3: LANDFALL, once per placed land, in reveal order --------------------------
        // Every landfall watcher on the battlefield fires for EVERY land this Wave put -- including
        // one that entered in this same Wave (CR 603.6a: simultaneous entrants see each other), so a
        // Rampaging Baloths put beside five lands makes five Beasts. Iterates the PLACED list, never
        // the surviving battlefield: a land that has already left (a neighbour's Karoo bounce, a
        // Terastodon) still triggered on entry, and the trigger still resolves (CR 603.2 / 603.3).
        // Before the legend rule below, so a legend-ruled duplicate's landfall triggers still fire.
        for (const Placed& pl : placed)
        {
            if (!pl.is_land) { continue; }
            OnLandEntered(state, controller, pl.number, &landfall_targets);
        }

        // ---- PASS 2b: the board-reading / board-shrinking own ETBs, then each land's own triggers --
        for (const Placed& pl : placed)
        {
            if (pl.is_land)
            {
                const int slot = find_slot(pl);
                if (slot >= 0) { ResolveLandEnterEtbExtras(state, *pl.def, slot); continue; }
                // GONE (another land's bounce already returned it). Its own enter triggers fired on
                // entry and still resolve: a Karoo's "return a land you control" with no self to
                // fall back on (-1), and its lifegain -- in ResolveLandEnterEtbExtras' order.
                // BLOOD SUN (G3): a land that entered under Blood Sun has no enter trigger to resolve.
                const CardDefinition& eff = EffectiveLandDef(state, *pl.def);
                if (eff.params.etb_bounce_land) { BounceKarooLand(state, controller, -1); }
                if (eff.params.etb_lifegain > 0) { GainLife(state, controller, eff.params.etb_lifegain); }
                continue;
            }
            if (!late_own_etb(pl.def->params)) { continue; }
            const int slot = find_slot(pl);
            if (slot < 0) { continue; }
            FireOwnEtbTriggers(state, controller, slot, std::string(), kEtbKxHeuristic);
        }
    }

    // A legend-rule event is possible in principle (two copies of one legendary name entering at
    // once, or one entering beside a live copy -- GenesisWavePutPicks PUTS a duplicate legend, since
    // the alternative is the same graveyard). Once, after the puts -- not per put (they entered
    // simultaneously, CR 704.5j).
    EnforceLegendRule(state, controller);

    // NO ShuffleAfterSearch -- see header note 5.

    if (g_play_event_sink != nullptr && !g_tap_speculating)
    {
        // kind "tutor" (an existing history class: cards moved from the library onto the
        // battlefield). The per-card dispositions ride the EmitReveal above.
        EmitPlayEvent(state.turn_number, "tutor",
                      (source_name.empty() ? std::string("Genesis Wave") : source_name)
                          + " (X=" + std::to_string(x) + "): " + std::to_string(n_put)
                          + " permanent(s) onto the battlefield, " + std::to_string(n_milled)
                          + " to the graveyard");
    }
}

// Replenish puts every enchantment card in the graveyard onto the battlefield in one
// event. The two passes are the Genesis Wave shape: a Purphoros returned second must
// still see a creature returned first. The cards are not CAST, so cast watchers do
// not fire. Aura attachment is an as-enters choice, not a spell target.
void PerformReplenish(GameState& state, int controller, const std::string& source_name)
{
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    struct ReturnCard { Card card; const CardDefinition* def; };
    std::vector<ReturnCard> regular, auras;
    for (const Card& raw : ap.graveyard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(raw);
        if (!def || !def->card.IsEnchantment()) { continue; }
        (def->params.is_aura ? auras : regular).push_back({raw, def});
    }
    if (regular.empty() && auras.empty()) { return; }

    struct Placed { InternedName name; int number; };
    std::vector<Placed> placed;
    placed.reserve(regular.size() + auras.size());
    std::vector<int> counters_done;
    const std::size_t pre_event_board_size = state.battlefield.size();
    int counter_shift = 0;
    for (const ReturnCard& item : regular)
    {
        if (item.def->params.enters_with_plus_counters > 0 || item.def->params.vanishing_counters > 0)
        { counter_shift = DoublerShift(state, controller, /*for_tokens=*/false); break; }
    }
    auto put = [&](const ReturnCard& item, int host_number)
    {
        Permanent p;
        p.card = item.def->card;
        p.card.m_number = item.card.m_number;
        p.controller_index = controller;
        p.owner_index = controller;
        p.entered_this_turn = true;
        p.aura_attached_to = host_number;
        ApplyEntersWithOnPut(p, *item.def, counter_shift, counters_done,
                             state, pre_event_board_size);
        state.battlefield.push_back(p);
        placed.push_back({item.card.m_name, item.card.m_number});
    };

    // Non-Auras are placed first so an Aura can enchant a creature entering in this
    // same event. None of the enter triggers has resolved yet.
    for (const ReturnCard& item : regular) { put(item, 0); }
    RefreshDevotionCreatures(state);
    RefreshTypeStatics(state);   // Enchanted Evening / Opalescence (layer 4 / 7b; retypes only)
    for (const ReturnCard& item : auras)
    {
        std::vector<int> legal;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& host = state.battlefield[static_cast<std::size_t>(i)];
            if (AuraCouldEnchant(state, item.def->params, host)) { legal.push_back(i); }
        }
        if (legal.empty()) { continue; } // an unattached Aura stays in the graveyard
        int host_pick = 0;
        if (g_play_loyalty_chooser != nullptr && legal.size() > 1)
        {
            const int chosen = (*g_play_loyalty_chooser)(state, controller,
                source_name + " (" + item.card.m_name.str() + ")",
                "enchanted by " + item.card.m_name.str(), legal, host_pick);
            if (chosen >= 0 && chosen < static_cast<int>(legal.size())) { host_pick = chosen; }
        }
        const int host_index = legal[static_cast<std::size_t>(host_pick)];
        put(item, state.battlefield[static_cast<std::size_t>(host_index)].card.m_number);
        RefreshDevotionCreatures(state);
        RefreshTypeStatics(state);   // Enchanted Evening / Opalescence (layer 4 / 7b; retypes only)
    }
    if (placed.empty()) { return; }

    // Move exactly the cards that entered. An unattachable Aura remains in the yard.
    for (std::size_t i = ap.graveyard.size(); i-- > 0;)
    {
        const Card& raw = ap.graveyard[i];
        const bool entered = std::any_of(placed.begin(), placed.end(), [&](const Placed& p)
        { return p.number == raw.m_number && p.name == raw.m_name; });
        if (entered) { ap.graveyard.erase(ap.graveyard.begin() + static_cast<std::ptrdiff_t>(i)); }
    }
    RefreshDevotionCreatures(state);
    RefreshTypeStatics(state);   // Enchanted Evening / Opalescence (layer 4 / 7b; retypes only)
    auto find_slot = [&](const Placed& item)
    {
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& q = state.battlefield[static_cast<std::size_t>(i)];
            if (q.controller_index == controller && !q.is_token && q.card.m_number == item.number
                && q.card.m_name == item.name) { return i; }
        }
        return -1;
    };
    EntersWithPreappliedScope counters_scope(counters_done.empty() ? g_enters_with_preapplied
                                                                     : &counters_done);
    GraveyardEnterScope graveyard_scope;
    GyEnterBatchScope batch_scope;
    for (const Placed& item : placed)
    {
        int slot = find_slot(item);
        if (slot < 0) { continue; }
        FireEtbWatchers(state, controller, slot);
        slot = find_slot(item);
        if (slot < 0) { continue; }
        ResolveAuraEnterTapHost(state, slot, /*respond_window=*/true);
        FireOwnEtbTriggers(state, controller, slot, std::string(), kEtbKxHeuristic);
    }
    EnforceLegendRule(state, controller);
    DrainPendingZeroToughness(state);
    SweepOrphanedAuras(state);
    if (g_play_event_sink && !g_tap_speculating)
    {
        EmitPlayEvent(state.turn_number, "return", source_name + ": "
                      + std::to_string(placed.size()) + " enchantment card(s) returned");
    }
}

// ETB library dig (Acclaimed Contender: "if you control another Knight, look at the top
// five, you may reveal a Knight and put it into your hand; put the rest on the bottom").
// `self` is the permanent that just entered (excluded from the "control another <subtype>"
// condition). Operates on `controller_index`'s library/hand. Deterministic: takes the
// FIRST library card (top-down) whose subtype is in etb_dig_subtypes into hand, then puts
// the other examined cards on the bottom in examined order (printed "random order" is
// unobservable in a goldfish). Returns true if a card was put into hand. Used identically
// by the real game (EffectHandler at resolution) and the rollout (ApplyPlanDirect) so both
// reach the same hand/library state; the dug card is cast on a later turn (no re-solve).
bool PerformEtbDig(GameState& state, int controller_index,
                          const CardParams& pp, const Permanent* self)
{
    if (pp.etb_dig_count <= 0) { return false; }

    // Condition: control another creature whose subtype is in etb_dig_requires_subtypes.
    if (!pp.etb_dig_requires_subtypes.empty())
    {
        bool have = false;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != controller_index) { continue; }
            if (&p == self)                              { continue; }
            if (!p.card.IsCreature())                    { continue; }
            for (const std::string& want : pp.etb_dig_requires_subtypes)
            {
                for (const std::string& cs : p.card.m_subtypes)
                {
                    if (cs == want) { have = true; break; }
                }
                if (have) { break; }
            }
            if (have) { break; }
        }
        if (!have) { return false; }
    }

    // Ignis Scientia's land-to-battlefield destination (CardParams::etb_dig_put_land_tapped) labels the human prompt.
    std::string src = self ? self->card.m_name.str() : std::string("dig");
    if (pp.etb_dig_put_land_tapped) { src += " (land onto the battlefield tapped)"; }
    return PerformLookTakeDig(state, controller_index, pp.etb_dig_count, pp.etb_dig_subtypes,
                              /*max_mv=*/-1, src, /*took_number=*/nullptr, pp.etb_dig_bottom_random,
                              pp.etb_dig_put_land_tapped);
}

bool PerformLookTakeDig(GameState& state, int controller_index, int count,
                        const std::vector<std::string>& types, int max_mv,
                        const std::string& src_name, int* took_number, bool bottom_random,
                        bool to_battlefield_tapped)
{
    if (count <= 0) { return false; }
    Player& ap = state.players[controller_index];

    std::vector<Card> examined;
    int n = std::min(count, static_cast<int>(ap.library.size()));
    for (int i = 0; i < n; ++i)
    {
        examined.push_back(ap.library.front());
        ap.library.erase(ap.library.begin());
    }

    // Legal candidates: every examined card whose subtype matches the dig filter (Knight). The
    // heuristic takes the FIRST; under --claude-play the human picks which one (or declines).
    std::vector<int> legal;
    for (int i = 0; i < static_cast<int>(examined.size()); ++i)
    {
        // Each filter name goes through CardMatchesTypeName on the PRINTED card: a card-TYPE name
        // ("Artifact" -- Staunch Crewmate's "artifact or Pirate card") tests the type, anything else
        // falls back to the subtype scan, so a subtype-only filter ("Knight", Acclaimed Contender)
        // matches exactly as before. Printed card, so a Metallic Mimic in the library is an
        // Artifact but NOT a Pirate (its chosen type exists only on the battlefield).
        const CardDefinition* d = CardDatabase::Instance().LookupCached(examined[i]);
        const Card& pc = d ? d->card : examined[i];
        bool match = false;
        for (const std::string& want : types)
        { if (CardMatchesTypeName(pc, want)) { match = true; break; } }
        // Recruitment Officer: "a creature card with mana value 3 or less" -- the PRINTED mana
        // value (a DFC in the library is its front face, CR 712.8). -1 = no filter (every ETB dig).
        if (match && max_mv >= 0 && pc.m_mana_cost.ManaValue() > max_mv) { match = false; }
        if (match) { legal.push_back(i); }
    }
    // WHICH match to take is provider-owned (EtbDigCandidates). The base rule is the historical
    // "first legal match in look order", so this is byte-identical; look order is library order, so
    // that rule is effectively an arbitrary pick among the matches and providers should override it.
    const std::vector<int> ranked =
        ResolveProvider(state).EtbDigCandidates(state, controller_index, examined, legal);
    int take = ranked.empty() ? -1 : ranked.front();

    // SEARCHED pick: a plan variant may pin an index into `ranked` (consumed by this dig). Clamped
    // rather than dropped, because the enumerator sizes the axis off the library as it stood at
    // enumeration time -- an earlier cantrip in the same plan can shift the top N, leaving a pinned
    // index past the end. Clamping makes that variant a duplicate of the last one (identical state
    // -> the search tie-breaks to the first, which is the heuristic) instead of a silent no-dig.
    if (g_scripted_etbdig_choice >= 0 && !ranked.empty())
    {
        const int k = g_scripted_etbdig_choice;
        take = ranked[std::min<std::size_t>(static_cast<std::size_t>(k), ranked.size() - 1)];
    }
    const int pin_seen = g_scripted_etbdig_choice;   // MTG_ETBDIG_CENSUS reads it below
    g_scripted_etbdig_choice = -1;   // consumed by this dig (see the header note)

    // MTG_ETBDIG_TRACE: DIAGNOSTIC (no play change). Sizes the decision -- how many legal matches the
    // dig actually chooses among. One match is forced (no decision to make); the arbitrary-pick
    // defect only bites when there are two or more, and the count is also the branching factor a
    // searched axis would cost.
    static const bool s_dig_trace = EnvOn("MTG_ETBDIG_TRACE");
    if (s_dig_trace)
    {
        std::fprintf(stderr, "[etbdig] turn=%d looked=%d legal=%d\n",
                     state.turn_number, static_cast<int>(examined.size()),
                     static_cast<int>(legal.size()));
    }
    // MTG_ETBDIG_CENSUS (DIAGNOSTIC, default OFF; no play change): the REAL game's digs (g_real_resolution is cleared
    // inside every search / rollout), with the census the provider-policy work needs
    // (docs/design/provider-heuristic-required.md): the matches in LOOK order, the provider's ranking, the searched pin,
    // and the card taken. Its own flag because MTG_ETBDIG_TRACE fires in every rollout.
    static const bool s_dig_census = EnvOn("MTG_ETBDIG_CENSUS");
    if (s_dig_census)
    {
        if (g_real_resolution && !legal.empty())
        {
            auto nm = [&](int i) { return examined[static_cast<std::size_t>(i)].m_name.str(); };
            std::string looks, ranks;
            for (int i : legal)  { looks += (looks.empty() ? "" : "|") + nm(i); }
            for (int i : ranked) { ranks += (ranks.empty() ? "" : "|") + nm(i); }
            int pos = -1;
            for (std::size_t r = 0; r < ranked.size(); ++r) { if (ranked[r] == take) { pos = static_cast<int>(r); } }
            const Player& tp = state.players[static_cast<std::size_t>(controller_index)];
            int lands = 0;
            for (const Permanent& q : state.battlefield)
            { if (q.controller_index == controller_index && q.card.IsLand()) { ++lands; } }
            std::fprintf(stderr, "[etbdig-real] job=%s turn=%d src=%s lands=%d hand=%d legal=%s ranked=%s pin=%d "
                                 "took=%s rank_pos=%d\n",
                         heurarm::t_job_name ? heurarm::t_job_name : "-", state.turn_number, src_name.c_str(), lands,
                         static_cast<int>(tp.hand.size()), looks.c_str(), ranks.c_str(), pin_seen,
                         take >= 0 ? nm(take).c_str() : "(none)", pos);
        }
    }

    // Human play: with at least one legal candidate, let the player choose WHICH match enters hand
    // (or take nothing). Nulled by RevealLogPause for search/rollout, so this never fires during
    // hypothetical scoring -- only the real ETB. An out-of-range reply falls back to the heuristic.
    if (!legal.empty() && g_play_dig_chooser)
    {
        int picked = (*g_play_dig_chooser)(state, controller_index, src_name, examined, legal, take);
        bool ok = (picked == -1);
        for (int li : legal) { if (li == picked) { ok = true; break; } }
        take = ok ? picked : take;
    }

    bool took = false;
    if (take >= 0 && to_battlefield_tapped)
    {
        // Ignis Scientia: the land enters the battlefield TAPPED (a put, not a land drop; no shock life is paid).
        if (took_number != nullptr) { *took_number = examined[take].m_number; }
        const CardDefinition* ld = CardDatabase::Instance().LookupCached(examined[take]);
        if (ld != nullptr && ld->card.IsLand())
        {
            EnterLand(state, *ld, examined[take].m_number, /*resolve_full_etb=*/true, /*fire_landfall=*/true,
                      LandEntryTap::ForcedTapped, controller_index);
            took = true;
        }
        else { take = -1; }   // (unreachable: the filter is "Land")
    }
    else if (take >= 0) { if (took_number != nullptr) { *took_number = examined[take].m_number; }
                     EnterHand(state, controller_index, examined[take], HandEntryReason::Dig);
                     took = true; }
    if (bottom_random)
    {
        // "Put the rest on the bottom of your library in a random order" (Garruk's Harbinger): the shared keyed
        // order, in every world at the same point (BottomInRandomOrder's lockstep contract).
        std::vector<Card> rest;
        rest.reserve(examined.size());
        for (int i = 0; i < static_cast<int>(examined.size()); ++i)
        { if (i != take) { rest.push_back(std::move(examined[i])); } }
        BottomInRandomOrder(state, controller_index, std::move(rest));
        return took;
    }
    for (int i = 0; i < static_cast<int>(examined.size()); ++i)
    {
        if (i == take) { continue; }
        ap.library.push_back(std::move(examined[i]));   // rest to the bottom
    }
    return took;
}

// ==== LOOK-N-TAKE-K (Dig Through Time: "Look at the top seven cards of your library. Put two of them into your hand
// and the rest on the bottom of your library in any order."; CardParams::dig_look / dig_take) ======================
// See the SpellEffects.h declaration note. Candidates: every distinct UNORDERED selection of `take` (<= 2) identity
// classes (card name; two copies of one card are the same play) among the looked cards, in the provider's ranking
// order (DecisionProvider::LookTakeRanking) -- candidate 0 = the two most wanted.
bool LookTakeFilterOk(const Card& looked, const CardParams& pp)
{
    if (!pp.dig_take_colorless) { return true; }
    return ZoneCard(looked).ColorCount() == 0;
}

std::vector<std::vector<int>> LookTakeCandidates(const GameState& state, const std::vector<Card>& looked, int take,
                                                 const CardParams* pp)
{
    std::vector<std::vector<int>> out;
    if (take <= 0 || looked.empty()) { return out; }
    if (pp != nullptr && (pp->dig_take_colorless || pp->dig_take_optional))
    {
        // Ancient Stirrings (take 1): the ranked FILTERED cards, one per distinct name; the empty pick when nothing
        // passes, and as an extra last option for a human.
        std::vector<int> rank = ResolveProvider(state).LookTakeRanking(state, looked);
        std::vector<std::size_t> seen;
        for (int a : rank)
        {
            if (!LookTakeFilterOk(looked[static_cast<std::size_t>(a)], *pp)) { continue; }
            const std::size_t k = static_cast<std::size_t>(looked[static_cast<std::size_t>(a)].m_name_hash);
            if (std::find(seen.begin(), seen.end(), k) != seen.end()) { continue; }
            seen.push_back(k);
            out.push_back({ a });
        }
        const int search_cap = ResolveProvider(state).LookTakeSearchCap(state);
        if (search_cap > 0 && static_cast<int>(out.size()) > search_cap) { out.resize(search_cap); }
        if (pp->dig_take_optional && (out.empty() || HumanPlayActive())) { out.push_back({}); }
        return out;
    }
    const std::vector<int> rank = ResolveProvider(state).LookTakeRanking(state, looked);
    const int search_cap = ResolveProvider(state).LookTakeSearchCap(state);
    std::vector<std::pair<std::size_t, std::size_t>> seen;   // sorted class-key pairs already emitted
    auto key = [&](int i) { return static_cast<std::size_t>(looked[static_cast<std::size_t>(i)].m_name_hash); };
    if (take == 1 || looked.size() == 1)
    {
        for (int a : rank)
        {
            const std::pair<std::size_t, std::size_t> k{ key(a), 0 };
            if (std::find(seen.begin(), seen.end(), k) != seen.end()) { continue; }
            seen.push_back(k);
            out.push_back({ a });
        }
        if (search_cap > 0 && static_cast<int>(out.size()) > search_cap) { out.resize(search_cap); }
        return out;
    }
    for (std::size_t x = 0; x < rank.size(); ++x)
    {
        for (std::size_t y = x + 1; y < rank.size(); ++y)
        {
            std::pair<std::size_t, std::size_t> k{ key(rank[x]), key(rank[y]) };
            if (k.first > k.second) { std::swap(k.first, k.second); }
            if (std::find(seen.begin(), seen.end(), k) != seen.end()) { continue; }
            seen.push_back(k);
            out.push_back({ rank[x], rank[y] });
        }
    }
    if (search_cap > 0 && static_cast<int>(out.size()) > search_cap) { out.resize(search_cap); }
    return out;
}

int LookTakeCandidateCount(const GameState& state, int controller, const CardParams& pp)
{
    const Player& pl = state.players[static_cast<std::size_t>(controller)];
    const int look = std::min(pp.dig_look, static_cast<int>(pl.library.size()));
    const int take = std::min(std::min(pp.dig_take, look), 2);
    if (take <= 0) { return 0; }
    if (pp.dig_take_colorless || pp.dig_take_optional)
    {
        // LookTakeCandidates' filtered rule, counted.
        std::vector<std::size_t> names;
        for (int i = 0; i < look; ++i)
        {
            const Card& c = pl.library[static_cast<std::size_t>(i)];
            if (!LookTakeFilterOk(c, pp)) { continue; }
            if (std::find(names.begin(), names.end(), c.m_name_hash) == names.end()) { names.push_back(c.m_name_hash); }
        }
        const int search_cap = ResolveProvider(state).LookTakeSearchCap(state);
        int n = static_cast<int>(names.size());
        if (search_cap > 0) { n = std::min(n, search_cap); }
        if (pp.dig_take_optional && (n == 0 || HumanPlayActive())) { ++n; }
        return n;
    }
    std::vector<std::size_t> keys;
    for (int i = 0; i < look; ++i) { keys.push_back(pl.library[static_cast<std::size_t>(i)].m_name_hash); }
    std::sort(keys.begin(), keys.end());
    std::vector<int> mult;
    for (std::size_t i = 0; i < keys.size(); ++i)
    { if (i == 0 || keys[i] != keys[i - 1]) { mult.push_back(1); } else { ++mult.back(); } }
    const int c = static_cast<int>(mult.size());
    const int search_cap = ResolveProvider(state).LookTakeSearchCap(state);
    if (take == 1) { return search_cap > 0 ? std::min(c, search_cap) : c; }
    int dup = 0;
    for (int m : mult) { if (m >= 2) { ++dup; } }
    const int count = c * (c - 1) / 2 + dup;
    return search_cap > 0 ? std::min(count, search_cap) : count;
}

void ResolveLookTakeN(GameState& state, int controller, const CardDefinition& def)
{
    Player& pl = state.players[static_cast<std::size_t>(controller)];
    const int look = std::min(def.params.dig_look, static_cast<int>(pl.library.size()));
    if (look <= 0) { return; }
    const int take = std::min(def.params.dig_take, look);
    std::vector<Card> looked;
    for (int i = 0; i < look; ++i)
    {
        looked.push_back(pl.library.front());
        pl.library.erase(pl.library.begin());
    }
    std::vector<int> pick;
    if (take > 2)
    {
        // No card takes more than two; the default (ranking order) without a searched axis.
        const std::vector<int> rank = ResolveProvider(state).LookTakeRanking(state, looked);
        pick.assign(rank.begin(), rank.begin() + take);
    }
    else if (take > 0)
    {
        const std::vector<std::vector<int>> cands = LookTakeCandidates(state, looked, take, &def.params);
        const int count = static_cast<int>(cands.size());
        int want = 0;
        if (g_scripted_looktake_choice >= 0)
        {
            want = g_scripted_looktake_choice;
            g_scripted_looktake_choice = -1;   // consumed by this resolution (the look-take axis's own pin)
        }
        const int at = std::min(want, count - 1);
        if (count > 0) { pick = cands[static_cast<std::size_t>(at)]; }
        const bool filtered = def.params.dig_take_colorless || def.params.dig_take_optional;
        if (g_play_dig_chooser != nullptr && !OpponentHasLost(state) && filtered && take == 1)
        {
            // HUMAN PLAY, Ancient Stirrings: the `dig` chooser over the looked cards, only the filter's cards legal;
            // "you may" -> -1 takes nothing (dig_take_optional), else the default's card.
            std::vector<int> legal;
            int def_ex = -1;
            for (int i = 0; i < look; ++i)
            {
                if (!LookTakeFilterOk(looked[static_cast<std::size_t>(i)], def.params)) { continue; }
                if (!pick.empty() && pick.front() == i) { def_ex = i; }
                legal.push_back(i);
            }
            if (!legal.empty())
            {
                int r = (*g_play_dig_chooser)(state, controller, def.card.m_name.str() + " (take up to 1)", looked,
                                              legal, def_ex < 0 ? legal.front() : def_ex);
                const bool ok = std::find(legal.begin(), legal.end(), r) != legal.end();
                if (ok) { pick = { r }; }
                else if (def.params.dig_take_optional) { pick.clear(); }
            }
        }
        else if (g_play_dig_chooser != nullptr && !OpponentHasLost(state))
        {
            // HUMAN PLAY: the shared `dig` chooser, once per card ("(take 1 of 2)", "(take 2 of 2)"), over the
            // looked cards not yet taken. Mandatory: -1 / out of range takes the default's card for that slot.
            std::vector<int> chosen;
            for (int slot = 0; slot < take; ++slot)
            {
                std::vector<Card> examined;
                std::vector<int>  look_of;
                for (int i = 0; i < look; ++i)
                {
                    if (std::find(chosen.begin(), chosen.end(), i) != chosen.end()) { continue; }
                    examined.push_back(looked[static_cast<std::size_t>(i)]);
                    look_of.push_back(i);
                }
                int def_ex = 0;
                for (std::size_t e = 0; e < look_of.size(); ++e)
                {
                    if (slot < static_cast<int>(pick.size()) && look_of[e] == pick[static_cast<std::size_t>(slot)])
                    { def_ex = static_cast<int>(e); break; }
                }
                // The default's other card may already have been chosen by the human: then the best-ranked rest.
                if (slot < static_cast<int>(pick.size())
                    && std::find(chosen.begin(), chosen.end(), pick[static_cast<std::size_t>(slot)]) != chosen.end())
                {
                    for (int r : ResolveProvider(state).LookTakeRanking(state, looked))
                    {
                        if (std::find(chosen.begin(), chosen.end(), r) != chosen.end()) { continue; }
                        for (std::size_t e = 0; e < look_of.size(); ++e) { if (look_of[e] == r) { def_ex = static_cast<int>(e); } }
                        break;
                    }
                }
                std::vector<int> legal(examined.size());
                for (std::size_t e = 0; e < legal.size(); ++e) { legal[e] = static_cast<int>(e); }
                const std::string src = def.card.m_name.str() + " (take " + std::to_string(slot + 1) + " of "
                                      + std::to_string(take) + ")";
                int r = (*g_play_dig_chooser)(state, controller, src, examined, legal, def_ex);
                if (r < 0 || r >= static_cast<int>(examined.size())) { r = def_ex; }
                chosen.push_back(look_of[static_cast<std::size_t>(r)]);
            }
            pick = chosen;
        }
    }
    std::string took, bottomed;
    for (int i : pick)
    {
        if (!took.empty()) { took += ", "; }
        took += looked[static_cast<std::size_t>(i)].m_name.str();
        EnterHand(state, controller, looked[static_cast<std::size_t>(i)], HandEntryReason::Dig);
    }
    // "the rest on the bottom of your library in any order": LOOK ORDER (PROVISIONAL deferral, USER sign-off pending
    // -- the bottom ~45 cards are never reached and any shuffle randomises them).
    int rest = 0;
    for (int i = 0; i < look; ++i)
    {
        if (std::find(pick.begin(), pick.end(), i) != pick.end()) { continue; }
        pl.library.push_back(std::move(looked[static_cast<std::size_t>(i)]));
        ++rest;
    }
    if (g_play_event_sink && !g_tap_speculating)
    {
        EmitPlayEvent(state.turn_number, "dig",
                      def.card.m_name.str() + ": looked at " + std::to_string(look) + ", took " + took
                      + ", " + std::to_string(rest) + " to the bottom");
    }
}

// Balan's attach-all (see the SpellEffects.h declaration note). Ids collected FIRST: ApplyEquip
// can erase (a Wargear re-host sacrifices its former host) and reallocate the battlefield.
void ApplyAttachAllEquipment(GameState& state, int controller, int balan_id)
{
    bool balan_ok = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index == controller && p.card.m_number == balan_id
            && (p.card.IsCreature() || p.is_animated)) { balan_ok = true; break; }
    }
    if (!balan_ok) { return; }
    std::vector<int> to_move;
    for (const Permanent& e : state.battlefield)
    {
        if (e.controller_index != controller || e.equipped_to == balan_id) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.card);
        if (d && d->params.is_equipment) { to_move.push_back(e.card.m_number); }
    }
    for (int id : to_move) { ApplyEquip(state, controller, id, balan_id); }
}

// Ardenn's beginning-of-combat attach (see the SpellEffects.h declaration note). One trigger per
// controlled source, in battlefield order (the approved trigger-order collapse; the legend rule has
// already run, so a legendary source fires once). Source numbers are collected FIRST and every piece
// is re-found by number before it moves: ApplyEquip can reallocate the battlefield.
void FireBeginCombatAttach(GameState& state, int controller, bool live)
{
    std::vector<int> sources;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d && d->params.begin_combat_attach_all) { sources.push_back(p.card.m_number); }
    }
    if (sources.empty()) { return; }
    for (int src_num : sources)
    {
        std::string src_name;
        bool src_here = false;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index == controller && p.card.m_number == src_num)
            { src_here = true; src_name = p.card.m_name.str(); break; }
        }
        if (!src_here) { continue; }   // left the battlefield mid-resolution
        // The legal TARGETS: controlled creatures (an animated land included), minus shroud -- this
        // trigger TARGETS (CR 702.18b), unlike Balan's attach-all. An opponent's permanent or a
        // player is a legal target on paper and never a useful one here: our Equipment on their
        // creature only helps them, and an Equipment on a non-creature or a player is illegal and
        // simply does not move (CR 301.5c; 2020-11-10 ruling) -- so the set is our creatures.
        std::vector<int> hosts;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& h = state.battlefield[i];
            if (h.controller_index != controller) { continue; }
            if (!h.card.IsCreature() && !h.is_animated) { continue; }
            if (CreatureHasShroud(h, state)) { continue; }
            hosts.push_back(i);
        }
        if (hosts.empty()) { continue; }
        const DecisionProvider& prov = ResolveProvider(state);
        DecisionProvider::BeginCombatAttachChoice ch =
            prov.BeginCombatAttach(state, controller, src_num, hosts, /*pinned_host_num=*/0);
        // HUMAN PLAY: the target through the same attach_host board-click Sigarda's Aid and the
        // Skyhunter attach use -- the full legal set, the provider's pick preselected, -1 declines
        // (the printed "may"). The pieces for a human-chosen host are the provider's selection FOR
        // THAT HOST (every piece whose move does not lower this combat's damage, loose pieces
        // included); the "any number" subset itself is not surfaced (disclosed). Nulled by
        // RevealLogPause, so rollouts never reach it, and `live` keeps the projection off it too.
        if (live && g_play_attach_host_chooser)
        {
            int heur = -1;
            for (int i = 0; i < static_cast<int>(hosts.size()); ++i)
            { if (state.battlefield[hosts[i]].card.m_number == ch.host_num) { heur = i; } }
            const int picked = (*g_play_attach_host_chooser)(state, controller, src_name, hosts, heur);
            if (picked == -1) { ch = DecisionProvider::BeginCombatAttachChoice{}; }
            else if (picked >= 0 && picked < static_cast<int>(hosts.size()))
            {
                const int hn = state.battlefield[hosts[picked]].card.m_number;
                if (hn != ch.host_num)
                { ch = prov.BeginCombatAttach(state, controller, src_num, hosts, hn); }
            }
        }
        if (ch.host_num == 0 || ch.piece_nums.empty()) { continue; }
        std::string host_name = "creature #" + std::to_string(ch.host_num);
        for (const Permanent& q : state.battlefield)
        {
            if (q.controller_index == controller && q.card.m_number == ch.host_num)
            { host_name = q.card.m_name.str(); break; }
        }
        int moved = 0;
        for (int pn : ch.piece_nums)
        {
            const CardDefinition* pd = nullptr;
            int pidx = -1;
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            {
                const Permanent& e = state.battlefield[i];
                if (e.controller_index == controller && e.card.m_number == pn)
                { pd = CardDatabase::Instance().LookupCached(e.card); pidx = i; break; }
            }
            if (pd == nullptr || pidx < 0) { continue; }
            if (pd->params.is_equipment)
            {
                const int before = state.battlefield[pidx].equipped_to;
                if (before == ch.host_num) { continue; }
                // The SHARED attach path: the min-power gate is re-checked there (defense in depth)
                // and Grafted Wargear's re-host sacrifice would fire as on any attach -- the planner
                // never selects an attached Wargear, so that branch is unreachable from here.
                ApplyEquip(state, controller, pn, ch.host_num);
                if (EquipmentAttachedTo(state, controller, pn, ch.host_num)) { ++moved; }
            }
            else if (pd->params.is_aura)
            {
                // "attach ... Auras": an Aura moved onto a permanent it cannot enchant does not
                // move (CR 701.3b). LegalEnchantTargets is the one enchant-legality oracle.
                const std::vector<int> legal = LegalEnchantTargets(state, controller, pd->params);
                if (std::find(legal.begin(), legal.end(), ch.host_num) == legal.end()) { continue; }
                Permanent& a = state.battlefield[pidx];
                if (a.aura_attached_to == ch.host_num) { continue; }
                a.aura_attached_to = ch.host_num;
                ++moved;
            }
        }
        if (live && moved > 0 && g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(state.turn_number, "trigger",
                          src_name + ": attach " + std::to_string(moved) + " -> " + host_name);
        }
    }
}

// The human-play "equip all free to X" bundle (see the SpellEffects.h declaration note). Shares
// Balan's collect-ids-first discipline for the same reason -- ApplyEquip can reallocate the
// battlefield -- but shares NOTHING of its cost handling: each piece is re-priced here and skipped
// unless it is genuinely {0}.
int ApplyAttachAllFreeEquipment(GameState& state, int controller, int host_id)
{
    const std::vector<std::pair<int, int>> to_attach =
        FreeAttachableEquipment(state, controller, host_id);
    int done = 0;
    for (const std::pair<int, int>& it : to_attach)
    {
        // RE-CHECK PER PIECE, on the LIVE board rather than the snapshot above. Three things can
        // have changed since it was taken, and all three are reachable: ApplyEquip reallocates the
        // battlefield; an earlier attach in this very loop can have sacrificed a permanent and so
        // flipped metalcraft off, un-freeing everything after it; and a co-selected `equip=` action
        // earlier in the plan can have claimed this piece already. Each failure just skips the
        // piece -- which costs nothing, because the activation it would have been was free.
        const Permanent* eq = nullptr;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index == controller && p.card.m_number == it.first)
            { eq = &p; break; }
        }
        if (!eq || eq->equipped_to != 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(eq->card);
        if (!d || !d->params.is_equipment) { continue; }
        if (EquipCostGenericNow(state, controller, *d, host_id) != 0) { continue; }
        if (!CanAttachEquip(state, controller, it.first, host_id))    { continue; }
        ApplyEquip(state, controller, it.first, host_id);
        ++done;
    }
    return done;
}

// Stoneforge Mystic's tap-put (see the SpellEffects.h declaration note).
// The put's legality (see the SpellEffects.h declaration): the source live and able to {T}, and a
// non-staged hand copy of `put_name` that the source's type riders admit. Returns that hand index, or -1.
int PutFromHandLegalIndex(const GameState& state, int controller, int source_id,
                          const std::string& put_name)
{
    const Permanent* src = nullptr;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index == controller && p.card.m_number == source_id) { src = &p; break; }
    }
    if (src == nullptr) { return -1; }
    const CardDefinition* source_def = CardDatabase::Instance().LookupCached(src->card);
    const bool bronze = source_def && source_def->params.bronze_put_cost.has_value();
    if (!bronze && (src->tapped || !CanTapNow(*src, state.battlefield))) { return -1; }
    const Player& ap = state.players[controller];
    int hi = -1;
    for (int h = 0; h < static_cast<int>(ap.hand.size()); ++h)
    {
        if (!ap.hand[h].m_is_staged && ap.hand[h].m_name == put_name) { hi = h; break; }
    }
    if (hi < 0) { return -1; }
    // The source's riders (Incandescent Soulstoke): "an Elemental CREATURE card". All false for
    // Stoneforge Mystic -> byte-identical there.
    const CardDefinition* sdef = CardDatabase::Instance().LookupCached(src->card);
    const CardDefinition* d    = CardDatabase::Instance().LookupCached(ap.hand[hi]);
    const Card& hc = d ? d->card : ap.hand[hi];
    if (bronze && !(hc.IsCreature() && (hc.HasColor(Color::Red) || hc.HasType(CardType::Artifact))))
    { return -1; }
    if (sdef && sdef->params.tap_put_from_hand_creature_only && !hc.IsCreature()) { return -1; }
    // ...and the type list itself (the enumeration's filter, re-checked here so a declared human line
    // naming a non-matching card is a no-op rather than an illegal put).
    if (sdef != nullptr && !sdef->params.tap_put_from_hand_types.empty())
    {
        bool match = false;
        for (const std::string& t : sdef->params.tap_put_from_hand_types)
        { if (CardMatchesTypeName(hc, t)) { match = true; break; } }
        if (!match) { return -1; }
    }
    return hi;
}

bool ApplyPutFromHand(GameState& state, int controller, int source_id,
                      const std::string& put_name, int champion_pick)
{
    const int hi = PutFromHandLegalIndex(state, controller, source_id, put_name);
    if (hi < 0) { return false; }
    Permanent* src = nullptr;
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index == controller && p.card.m_number == source_id) { src = &p; break; }
    }
    Player& ap = state.players[controller];
    const std::string src_name = src->card.m_name.str();
    // The source's riders (Incandescent Soulstoke): "that creature gains haste until end of turn",
    // "sacrifice it at the beginning of the next end step". All false for Stoneforge Mystic.
    const CardDefinition* sdef = CardDatabase::Instance().LookupCached(src->card);
    const bool put_haste         = sdef && sdef->params.tap_put_grants_haste;
    const bool put_sac_at_end    = sdef && (sdef->params.tap_put_sac_at_end_step
                                             || sdef->params.bronze_put_cost.has_value());
    const CardDefinition* d = CardDatabase::Instance().LookupCached(ap.hand[hi]);
    if (!(sdef && sdef->params.bronze_put_cost.has_value())) { src->tapped = true; }
    Card raw = ap.hand[hi];
    ap.hand.erase(ap.hand.begin() + hi);
    Permanent perm;
    perm.card              = d ? d->card : raw;
    perm.card.m_number     = raw.m_number;
    perm.controller_index  = controller;
    perm.owner_index       = controller;
    perm.entered_this_turn = true;
    // Set BEFORE the enter cascade, as the effect that put it there grants them: an enter trigger
    // that checks for haste (none today) or the delayed trigger's target must see the body as put.
    // The sacrifice is a delayed trigger, not a replacement -- swept at the end step
    // (PerformEndStepDelayedSacrifices), so its LTB / dies triggers fire then, not now.
    if (put_haste)      { perm.temp_haste      = true; }
    if (put_sac_at_end) { perm.sac_at_end_step = true; }
    state.battlefield.push_back(perm);   // may reallocate -- `src` is dead from here on
    const int slot = static_cast<int>(state.battlefield.size()) - 1;
    if (RevealVisible())
    {
        EmitReveal(state.turn_number, src_name + " (put)",
                   { raw.m_number }, { raw.m_name.str() }, { raw.m_number }, {},
                   /*dispositions*/ { "\xE2\x86\x92 battlefield (from hand)" });
    }
    FireEtbWatchers(state, controller, slot);   // universal cascade: Puresteel draw fires here
    const bool legendary = state.battlefield[slot].card.HasSupertype(Supertype::Legendary);
    {
        const ChampionPinScope _champ(raw.m_number, champion_pick);   // Nova Chaser put by Soulstoke
        FireOwnEtbTriggers(state, controller, slot);
    }
    // (a champion's enter trigger may have removed a permanent -- `slot` is stale from here on)
    if (legendary) { EnforceLegendRule(state, controller); }
    return true;
}

// Umezawa's Jitte non-combat modes (see the SpellEffects.h declaration note).
void ApplyJitteMode(GameState& state, int controller, int jitte_id, int mode, int target_id)
{
    Permanent* je = nullptr;
    for (Permanent& p : state.battlefield)
    {
        if (p.controller_index == controller && p.card.m_number == jitte_id) { je = &p; break; }
    }
    if (je == nullptr || je->charge_counters <= 0) { return; }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(je->card);
    if (d == nullptr) { return; }
    if (mode == 1)
    {
        int ti = -1;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& t = state.battlefield[i];
            if (t.card.m_number == target_id && (t.card.IsCreature() || t.is_animated))
            { ti = i; break; }
        }
        if (ti < 0) { return; }   // target left -> fizzle, counter kept
        je->charge_counters -= 1;
        Permanent& t = state.battlefield[ti];
        t.temp_power_bonus += d->params.charge_minus_power;   // signed: -1/-1 mode carries -1s
        t.temp_tough_bonus += d->params.charge_minus_tough;
        // Inline death check, shared by both worlds (the rollout runs no SBA loop between
        // main-phase actions): effective toughness + statics <= 0 -> the creature dies. The
        // realistic target is an opponent SPAWN token (plain P/T, no death triggers, tokens
        // cease -- CR 111.7); a nontoken card goes to its owner's graveyard.
        int tough = t.EffectiveToughness()
                  + ComputeLordBonus(t.card, state, t.controller_index,
                                     t.AnimatedAllTypes(), &t).second
                  + AuraBonusFor(t, state).second
                  + EquipBonusFor(t, state).second;
        // Unearth's replacement (CR 702.84a): an unearthed creature shrunk to 0 is exiled instead.
        if (tough <= 0 && !UnearthExileInstead(state, static_cast<std::size_t>(ti), "would die (0 toughness)"))
        {
            const PendingDeathDamage pending_death{t.controller_index, DeathTriggerDamageLki(t)};
            const int dead_num = t.card.m_number;
            const bool is_token = t.is_token;
            if (!is_token)
            { state.players[t.owner_index].graveyard.push_back(RevealedCard(t.card)); }
            state.battlefield.erase(state.battlefield.begin() + ti);
            for (Permanent& e : state.battlefield)
            {
                if (e.equipped_to      == dead_num) { e.equipped_to = 0; }
                if (e.aura_attached_to == dead_num) { e.aura_attached_to = 0; }
            }
            ResolvePendingDeathDamage(state, pending_death.controller, pending_death.head);
        }
    }
    else if (mode == 2)
    {
        je->charge_counters -= 1;
        GainLife(state, controller, d->params.charge_lifegain);   // one gain event (fires watchers)
    }
    else if (mode == 3)
    {
        // "Equipped creature gets +2/+2 until end of turn" -- the third mode of the same
        // counter-spend, activatable at any priority (no {T} in the cost), so it belongs in the main
        // phase alongside the other two rather than only inside the combat spend (USER 2026-08-24:
        // "Pump for Umezawa's Jitte should be handled like the others. I should be able to activate
        // them any time counters are present."). NOT a targeted mode -- "equipped creature" is not
        // "target creature" -- so no shroud/hexproof check, unlike mode 1. It does need a HOST: an
        // unattached Jitte's ability resolves with nothing to pump, which is why the enumeration
        // gates on equipped_to and why this fizzles (counter kept) rather than eating the counter.
        if (je->equipped_to <= 0) { return; }
        int hi = -1;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& h = state.battlefield[i];
            if (h.card.m_number == je->equipped_to && (h.card.IsCreature() || h.is_animated))
            { hi = i; break; }
        }
        if (hi < 0) { return; }   // host left the battlefield -> fizzle, counter kept
        je->charge_counters -= 1;
        state.battlefield[hi].temp_power_bonus += d->params.charge_pump_power;
        state.battlefield[hi].temp_tough_bonus += d->params.charge_pump_tough;
    }
}

// Armored Skyhunter's attack-trigger dig-and-attach (see the SpellEffects.h declaration note).
// One trigger per attacking permanent with attack_dig_attach_count, resolved in battlefield
// order (approved collapse of the controller's trigger-order choice; each dig sees the library
// as the previous one left it). Snapshots the triggering card numbers first: the puts below
// push_back onto the battlefield, and stale indices are the classic reallocation bug.
void FireAttackDigAttach(GameState& state, int controller, const std::vector<int>& atk_idx, int declared_n)
{
    if (atk_idx.empty()) { return; }
    Player& ap = state.players[controller];
    std::vector<int> trigger_nums;
    const int nsrc = DeclaredSpan(atk_idx, declared_n);   // DECLARED attackers only (CR 508.4)
    for (int k = 0; k < nsrc; ++k)
    {
        const int idx = atk_idx[static_cast<std::size_t>(k)];
        if (idx < 0 || idx >= static_cast<int>(state.battlefield.size())) { continue; }
        const Permanent& p = state.battlefield[idx];
        if (p.controller_index != controller) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d && d->params.attack_dig_attach_count > 0) { trigger_nums.push_back(p.card.m_number); }
    }
    for (int tn : trigger_nums)
    {
        const CardDefinition* sdef = nullptr;
        std::string src_name;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index == controller && p.card.m_number == tn)
            { sdef = CardDatabase::Instance().LookupCached(p.card); src_name = p.card.m_name.str(); break; }
        }
        if (sdef == nullptr) { continue; }   // source left the battlefield mid-resolution
        const int look = std::min(sdef->params.attack_dig_attach_count,
                                  static_cast<int>(ap.library.size()));
        if (look <= 0) { continue; }

        std::vector<Card> examined;
        for (int i = 0; i < look; ++i)
        {
            examined.push_back(ap.library.front());
            ap.library.erase(ap.library.begin());
        }
        // Legal puts: any Equipment; an Aura only if it has a legal enchant target RIGHT NOW (an
        // Aura enters attached, CR 303.4f -- no target means it cannot be put at all). The Aura
        // half is structurally dead in KittyEquipment (zero Auras) but stays faithful.
        std::vector<int> legal;
        for (int i = 0; i < static_cast<int>(examined.size()); ++i)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(examined[i]);
            if (d == nullptr) { continue; }
            if (d->params.is_equipment) { legal.push_back(i); continue; }
            if (d->params.is_aura
                && !AuraCouldEnchantHosts(state, controller, d->params).empty())   // a put: no target
            { legal.push_back(i); }
        }
        const std::vector<int> ranked = ResolveProvider(state).AttackDigPutCandidates(
            state, controller, examined, legal);
        int take = ranked.empty() ? -1 : ranked.front();
        // Human play: the put pick rides the existing DIG chooser shape (examined + legal
        // indices, -1 declines the "may"). Nulled by RevealLogPause during search/rollout.
        if (!legal.empty() && g_play_dig_chooser)
        {
            const DigRoleScope role("attack_dig");   // a bare-name source: the pick goes ONTO THE BATTLEFIELD
            int picked = (*g_play_dig_chooser)(state, controller, src_name, examined, legal, take);
            bool ok = (picked == -1);
            for (int li : legal) { if (li == picked) { ok = true; break; } }
            take = ok ? picked : take;
        }
        if (take >= 0)
        {
            Card raw = examined[take];
            const CardDefinition* d = CardDatabase::Instance().LookupCached(raw);
            Permanent perm;
            perm.card              = d ? d->card : raw;
            perm.card.m_number     = raw.m_number;
            perm.controller_index  = controller;
            perm.owner_index       = controller;
            perm.entered_this_turn = true;
            state.battlefield.push_back(perm);
            const int slot = static_cast<int>(state.battlefield.size()) - 1;
            if (RevealVisible())
            {
                EmitReveal(state.turn_number, src_name + " (attack dig)",
                           { raw.m_number }, { raw.m_name.str() }, { raw.m_number }, {},
                           /*dispositions*/ { "\xE2\x86\x92 battlefield (from library)" });
            }
            if (d != nullptr && d->params.is_equipment)
            {
                // WHICH creature it attaches to: provider's value-greedy attacker pick (0 =
                // leave unattached). The human may attach to ANY controlled creature (the
                // oracle allows non-attackers) or decline, via the attach-host chooser.
                int host_num = ResolveProvider(state).AttackDigAttachHost(
                    state, controller, raw, atk_idx);
                if (g_play_attach_host_chooser)
                {
                    std::vector<int> host_idx;
                    int heur = -1;
                    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
                    {
                        const Permanent& h = state.battlefield[i];
                        if (h.controller_index != controller) { continue; }
                        if (!h.card.IsCreature() && !h.is_animated) { continue; }
                        if (d->params.equip_min_power > 0
                            && EquipGatePowerOf(h, state) < d->params.equip_min_power) { continue; }
                        host_idx.push_back(i);
                        if (h.card.m_number == host_num) { heur = static_cast<int>(host_idx.size()) - 1; }
                    }
                    int picked = (*g_play_attach_host_chooser)(state, controller,
                                                               raw.m_name.str(), host_idx, heur);
                    if (picked == -1) { host_num = 0; }
                    else if (picked >= 0 && picked < static_cast<int>(host_idx.size()))
                    { host_num = state.battlefield[host_idx[picked]].card.m_number; }
                }
                if (host_num > 0) { ApplyEquip(state, controller, raw.m_number, host_num); }
            }
            else if (d != nullptr && d->params.is_aura)
            {
                // A PUT does not target (CR 303.4f), so a shrouded (Lightning Greaves) creature is
                // a legal host here -- the non-targeting host list, not LegalEnchantTargets.
                std::vector<int> tg = AuraCouldEnchantHosts(state, controller, d->params);
                if (!tg.empty())
                {
                    state.battlefield[slot].aura_attached_to = tg.front();
                    // Combat-time put: Colossification's ETB tap just taps (CR 506.4).
                    ResolveAuraEnterTapHost(state, slot, /*respond_window=*/false);
                }
            }
            FireEtbWatchers(state, controller, slot);   // universal cascade: Puresteel draw fires here
            FireOwnEtbTriggers(state, controller, slot);
            if (state.battlefield[slot].card.HasSupertype(Supertype::Legendary))
            { EnforceLegendRule(state, controller); }   // a second Shadowspear / Jitte
        }
        for (int i = 0; i < static_cast<int>(examined.size()); ++i)
        {
            if (i == take) { continue; }
            ap.library.push_back(std::move(examined[i]));   // rest to the bottom, examined order
        }
    }
}

// ---- Raubahn, Bull of Ala Mhigo: "Whenever Raubahn attacks, attach up to one target Equipment you
// control to target attacking creature." (see the SpellEffects.h declaration note) -------------------
//
// RULES (mtg-rules review, 2026-10-17):
//   * A declare-attackers trigger (CR 508.1m / 603.2): it fires only for a DECLARED Raubahn and resolves
//     before combat damage, so the moved Equipment pumps this combat.
//   * It TARGETS both objects (CR 115.1): the Equipment must be one we control and a legal target, the
//     creature an ATTACKING one that is a legal target -- shroud / protection exclude either
//     (AttachTargetEquipmentLegal, shared with Magnetic Theft; a creature Equipment only with
//     reconfigure; never the Equipment onto itself, CR 301.5c). "Up to one" -> attaching nothing is a
//     legal choice and always offered.
//   * "Attach" is not the Equip ability: no equip cost, no equip-activation (Player::
//     equip_activated_this_turn untouched, so Forge Anew's / Kili's first-equip waiver is neither spent
//     nor granted), but equip_min_power still binds ("can be attached only to ..."; ApplyEquip). An
//     attached Equipment MOVES. A pair whose attach would do nothing -- already attached there, or the
//     min-power gate refuses (2025-06-06 ruling: "the Equipment won't move", CR 701.3b) -- reaches the
//     board "attach nothing" reaches, so it is folded into that entry (a sound identity).
//   * Lizard Blades (an Equipment creature with reconfigure) is a legal target; once attached it stops
//     being a creature and is removed from combat (CR 506.4), and its own Equipment falls off
//     (CR 704.5n) -- ApplyEquip's RefreshReconfigureCreatures does both; `atk_idx` is repaired here.
// SOUND IDENTITY FOLDS, and only these: interchangeable Equipment (same name, same host, same
// counters -- and, for a creature piece, the same host class) and interchangeable attacking hosts
// (AttachHostClassKey: name, eligibility, tapped, until-EOT bonuses, counters, what it wears) reach the
// same board up to the identity of interchangeable permanents. No width heuristic: the provider only
// ORDERS (AttackAttachCandidates), and the search branches over every entry (Plan::attack_attach_choice).
// Legendary, so at most one trigger per combat; several would resolve in attacker order (the approved
// battlefield-order collapse), the pin consumed by the first.
void FireAttackAttachEquipment(GameState& state, int controller, std::vector<int>& atk_idx, bool live,
                               int* declared_n)
{
    if (!state.deck_has_attack_attach || atk_idx.empty()) { state.scripted_attack_attach = -1; return; }
    std::vector<int> sources;
    // Sources: the DECLARED attackers only (CR 508.4). The repair below may drop a declared body (an attached Lizard
    // Blades leaves combat), so the caller's declared count is recounted by number at the end.
    const std::vector<int> decl_nums = DeclaredNumbers(state, atk_idx, declared_n ? *declared_n : -1);
    for (int k = 0; k < DeclaredSpan(atk_idx, declared_n ? *declared_n : -1); ++k)
    {
        const int ai = atk_idx[static_cast<std::size_t>(k)];
        if (ai < 0 || ai >= static_cast<int>(state.battlefield.size())) { continue; }
        const Permanent& p = state.battlefield[static_cast<std::size_t>(ai)];
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.attack_attach_equipment) { sources.push_back(p.card.m_number); }
    }
    if (sources.empty()) { state.scripted_attack_attach = -1; return; }
    ++combatpin::t_reads;   // reads scripted_attack_attach (GameState.h, COMBAT-PIN READ WITNESS)
    using Cand = DecisionProvider::AttackAttachCand;
    for (const int src : sources)
    {
        std::string src_name;
        bool attacking = false;
        for (const int ai : atk_idx)
        {
            const Permanent& p = state.battlefield[static_cast<std::size_t>(ai)];
            if (p.card.m_number == src) { attacking = true; src_name = p.card.m_name.str(); break; }
        }
        if (!attacking) { continue; }   // left the battlefield / combat mid-resolution
        // The attacking creatures -- the legal "target attacking creature" set before the shroud test.
        std::vector<int> atk_now;
        for (const int ai : atk_idx)
        {
            const Permanent& h = state.battlefield[static_cast<std::size_t>(ai)];
            if (h.controller_index == controller && (h.card.IsCreature() || h.is_animated)) { atk_now.push_back(ai); }
        }
        // ---- the legal, identity-folded list: {attach nothing} + every pair that moves something ----
        std::vector<Cand> legal{ Cand{} };
        {
            std::unordered_set<std::string> seen;
            std::vector<std::string> host_key(atk_now.size());
            for (std::size_t j = 0; j < atk_now.size(); ++j)
            { host_key[j] = AttachHostClassKey(state, state.battlefield[static_cast<std::size_t>(atk_now[j])], controller); }
            for (const Permanent& e : state.battlefield)
            {
                if (e.controller_index != controller || e.def_absent) { continue; }
                const CardDefinition* ed = CardDatabase::Instance().LookupCached(e.card);
                if (ed == nullptr || !ed->params.is_equipment) { continue; }
                std::string ek = e.card.m_name.str() + "/@" + std::to_string(e.equipped_to)
                               + "/c" + e.counters.KeyFragment();
                if (e.card.IsCreature() || e.is_animated) { ek += "/" + AttachHostClassKey(state, e, controller); }
                for (std::size_t j = 0; j < atk_now.size(); ++j)
                {
                    const int hn = state.battlefield[static_cast<std::size_t>(atk_now[j])].card.m_number;
                    if (!AttachTargetEquipmentLegal(state, controller, e.card.m_number, hn)) { continue; }
                    if (EquipmentAttachedTo(state, controller, e.card.m_number, hn))   { continue; }   // no-op
                    if (!CanAttachEquip(state, controller, e.card.m_number, hn))        { continue; }   // no-op
                    if (!seen.insert(ek + "->" + host_key[j]).second)                  { continue; }   // identity
                    legal.push_back(Cand{ e.card.m_number, hn });
                }
            }
        }
        const DecisionProvider& prov = ResolveProvider(state);
        std::vector<Cand> ranked = legal.size() > 1
            ? prov.AttackAttachCandidates(state, controller, src, legal, atk_now) : legal;
        if (ranked.empty()) { ranked = legal; }
        const int pin = state.scripted_attack_attach;
        state.scripted_attack_attach = -1;   // consumed by the first trigger (the Tectonic convention)
        const int k = (pin >= 0 && pin < static_cast<int>(ranked.size())) ? pin : 0;
        Cand ch = ranked[static_cast<std::size_t>(k)];
        // PROOF / CENSUS INSTRUMENT (MTG_TRACE=attackattach; real resolutions only): the list width and
        // which rank the committed line took (k > 0 = the search beat the provider's front).
        if (TRACE_ON("attackattach") && g_real_resolution)
        {
            TRACE("attackattach", "seed=%llu T%d k=%d n=%zu took=%d->%d front=%d->%d",
                  static_cast<unsigned long long>(state.game_seed), state.turn_number, k, ranked.size(),
                  ch.equip_num, ch.host_num, ranked.front().equip_num, ranked.front().host_num);
        }
        // HUMAN PLAY: two attach_host board-clicks over the full RULES-legal targets (unfolded), the
        // searched pair preselected -- first the Equipment (-1 = attach nothing, ALWAYS asked when any
        // pair would move something: declining is a real choice), then the attacking creature (-1 also
        // attaches nothing). Nulled by RevealLogPause, so rollouts never reach it; `live` keeps the
        // projection off it too.
        if (live && g_play_attach_host_chooser != nullptr && legal.size() > 1)
        {
            std::vector<int> eq_idx;
            int heur = -1;
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            {
                const Permanent& e = state.battlefield[static_cast<std::size_t>(i)];
                if (e.controller_index != controller || e.def_absent) { continue; }
                bool any = false;
                for (const int hi : atk_now)
                {
                    if (AttachTargetEquipmentLegal(state, controller, e.card.m_number,
                                                   state.battlefield[static_cast<std::size_t>(hi)].card.m_number))
                    { any = true; break; }
                }
                if (!any) { continue; }
                if (e.card.m_number == ch.equip_num) { heur = static_cast<int>(eq_idx.size()); }
                eq_idx.push_back(i);
            }
            g_attach_host_pick = "equipment";
            const int picked = (*g_play_attach_host_chooser)(state, controller, src_name, eq_idx, heur);
            g_attach_host_pick = nullptr;
            if (picked == -1) { ch = Cand{}; }
            else if (picked >= 0 && picked < static_cast<int>(eq_idx.size()))
            {
                const Permanent& e = state.battlefield[static_cast<std::size_t>(eq_idx[static_cast<std::size_t>(picked)])];
                const int en = e.card.m_number;
                const std::string ename = e.card.m_name.str();
                std::vector<int> host_idx;
                std::vector<Cand> per_eq{ Cand{} };
                for (const int hi : atk_now)
                {
                    const int hn = state.battlefield[static_cast<std::size_t>(hi)].card.m_number;
                    if (!AttachTargetEquipmentLegal(state, controller, en, hn)) { continue; }
                    host_idx.push_back(hi);
                    if (!EquipmentAttachedTo(state, controller, en, hn) && CanAttachEquip(state, controller, en, hn))
                    { per_eq.push_back(Cand{ en, hn }); }
                }
                // The provider's best host FOR THIS Equipment (its order over this Equipment's moves).
                int best_host = ch.equip_num == en ? ch.host_num : 0;
                if (best_host == 0 && per_eq.size() > 1)
                {
                    for (const Cand& c : prov.AttackAttachCandidates(state, controller, src, per_eq, atk_now))
                    { if (c.equip_num != 0) { best_host = c.host_num; break; } }
                }
                int heur2 = host_idx.empty() ? -1 : 0;
                for (int j = 0; j < static_cast<int>(host_idx.size()); ++j)
                {
                    if (state.battlefield[static_cast<std::size_t>(host_idx[static_cast<std::size_t>(j)])].card.m_number == best_host)
                    { heur2 = j; break; }
                }
                g_attach_host_pick = "attacker";
                const int p2 = (*g_play_attach_host_chooser)(state, controller, ename, host_idx, heur2);
                g_attach_host_pick = nullptr;
                if (p2 == -1 || host_idx.empty()) { ch = Cand{}; }
                else
                {
                    const int j = (p2 >= 0 && p2 < static_cast<int>(host_idx.size())) ? p2 : std::max(heur2, 0);
                    ch = Cand{ en, state.battlefield[static_cast<std::size_t>(host_idx[static_cast<std::size_t>(j)])].card.m_number };
                }
            }
        }
        if (ch.equip_num == 0 || ch.host_num == 0) { continue; }
        // CR 608.2b re-check of the final pair (a no-op guard: nothing has resolved in between).
        if (!AttachTargetEquipmentLegal(state, controller, ch.equip_num, ch.host_num)) { continue; }
        std::string eq_name, host_name;
        for (const Permanent& q : state.battlefield)
        {
            if (q.controller_index != controller) { continue; }
            if (q.card.m_number == ch.equip_num) { eq_name = q.card.m_name.str(); }
            if (q.card.m_number == ch.host_num)  { host_name = q.card.m_name.str(); }
        }
        const bool was_there = EquipmentAttachedTo(state, controller, ch.equip_num, ch.host_num);
        std::vector<int> nums;
        nums.reserve(atk_idx.size());
        for (const int ai : atk_idx) { nums.push_back(state.battlefield[static_cast<std::size_t>(ai)].card.m_number); }
        ApplyEquip(state, controller, ch.equip_num, ch.host_num);   // indices are stale after this
        // Repair: re-found by number (a Wargear re-host sacrifice shifts the battlefield), and only
        // creatures stay in combat (an attached Lizard Blades is removed from combat, CR 506.4). A
        // permanent removed this way keeps the tap it took when it was declared (CR 508.1f -- this
        // engine applies that tap in ResolveCombatDamage, which it no longer reaches); becoming
        // attached neither taps nor untaps it (Lizard Blades ruling).
        std::vector<int> repaired;
        for (const int qi : RefindByNumberInOrder(state, nums))
        {
            Permanent& q = state.battlefield[static_cast<std::size_t>(qi)];
            if (q.card.IsCreature() || q.is_animated) { repaired.push_back(qi); }
            else
            {
                if (!(state.triad_rules_observable && q.declared_attack_member)
                    && !q.card.HasKeyword(Keyword::Vigilance)) { q.tapped = true; }
                q.declared_attack_member = false;
            }
        }
        atk_idx.swap(repaired);
        if (declared_n != nullptr) { *declared_n = RecountDeclared(state, atk_idx, decl_nums); }
        if (live && !was_there && EquipmentAttachedTo(state, controller, ch.equip_num, ch.host_num)
            && g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(state.turn_number, "trigger", src_name + ": attach " + eq_name + " -> " + host_name);
        }
    }
    // THIS combat's pin: consumed whether or not a trigger fired (the Bruna convention), so a pinned
    // variant whose trigger never fired leaves combat in its base plan's state (MTG_COMBAT_PIN_FOLD).
    state.scripted_attack_attach = -1;
}

// ---- Bruna, Light of Alabaster: "Whenever Bruna attacks ..., you may attach to it any number of
// Auras on the battlefield and you may put onto the battlefield attached to it any number of Aura
// cards that could enchant it from your graveyard and/or hand." ----------------------------------
//
// RULES (mtg-rules review, 2026-10-05):
//   * The attach and the put do NOT target (CR 701.3 / 303.4f), so Lightning Greaves' shroud does
//     not stop either; the enchant restriction does ("could enchant it" -> AuraCouldEnchant, which
//     excludes Wild Growth -- enchant land -- in every zone).
//   * Attaching an Aura already on the battlefield is not an enter: no ETB, no Colossification tap.
//   * A PUT Aura enters (CR 603.6a): its ETB fires -- Colossification taps Bruna, harmless on an
//     attacker (CR 506.4: a tapped attacker stays in combat and deals damage). It is not CAST: no
//     cast triggers.
//   * Both halves resolve in oracle order (attach first, then put) within the trigger's resolution.
//   * Orphaned Auras are already in the graveyard here (SweepOrphanedAuras at beginning of combat,
//     CR 704.5m), so the graveyard half sees them as cards -- no special case.
// WHICH Auras is the provider's ranked SUBSET list (BrunaGatherCandidates); the entry taken is the
// searched pin GameState::scripted_bruna_gather (Plan::bruna_gather_choice), consumed by the first
// gather. A human at the viewer picks each zone's subset with the reused `dragon` multi-pick.
// The "or blocks" half is goldfish-inert (the opponent never attacks) -- signed off 2026-10-05.
void FireAttackGatherAuras(GameState& state, int controller, const std::vector<int>& atk_idx, int declared_n)
{
    // Snapshot the gathering attackers by card number first: the puts below append to the
    // battlefield (indices stay valid) but a watcher cascade could reorder nothing else. DECLARED only (CR 508.4).
    std::vector<int> brunas;
    for (int k = 0; k < DeclaredSpan(atk_idx, declared_n); ++k)
    {
        const int ai = atk_idx[static_cast<std::size_t>(k)];
        if (ai < 0 || ai >= static_cast<int>(state.battlefield.size())) { continue; }
        const Permanent& p = state.battlefield[static_cast<std::size_t>(ai)];
        if (p.controller_index != controller || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.attack_gather_auras) { brunas.push_back(p.card.m_number); }
    }
    for (const int bnum : brunas)
    {
        int bi = -1;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        { if (state.battlefield[static_cast<std::size_t>(i)].card.m_number == bnum) { bi = i; break; } }
        if (bi < 0) { continue; }
        const std::string bname = state.battlefield[static_cast<std::size_t>(bi)].card.m_name.str();

        // ---- candidates, in a fixed zone order (battlefield, hand, graveyard) ----
        using Cand = DecisionProvider::AuraGatherCand;
        std::vector<Cand> cands;
        for (const Permanent& a : state.battlefield)
        {
            if (a.controller_index != controller || a.def_absent) { continue; }
            if (a.aura_attached_to == bnum) { continue; }   // already on Bruna
            const CardDefinition* ad = CardDatabase::Instance().LookupCached(a.card);
            if (ad == nullptr || !ad->params.is_aura) { continue; }
            if (!AuraCouldEnchant(state, ad->params, state.battlefield[static_cast<std::size_t>(bi)])) { continue; }
            cands.push_back({ 0, a.card.m_number, a.card.m_name.str() });
        }
        for (const Card& c : state.players[controller].hand)
        {
            if (c.m_is_staged) { continue; }
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
            if (cd == nullptr || !cd->params.is_aura) { continue; }
            if (!AuraCouldEnchant(state, cd->params, state.battlefield[static_cast<std::size_t>(bi)])) { continue; }
            cands.push_back({ 1, c.m_number, c.m_name.str() });
        }
        for (const Card& c : state.players[controller].graveyard)
        {
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
            if (cd == nullptr || !cd->params.is_aura) { continue; }
            if (!AuraCouldEnchant(state, cd->params, state.battlefield[static_cast<std::size_t>(bi)])) { continue; }
            cands.push_back({ 2, c.m_number, c.m_name.str() });
        }
        if (cands.empty()) { continue; }

        // ---- which subset: the provider's ranked list, the searched pin, the human ----
        const std::vector<std::vector<int>> ranked = ResolveProvider(state).BrunaGatherCandidates(
            state, controller, state.battlefield[static_cast<std::size_t>(bi)], cands);
        std::vector<int> chosen;
        if (!ranked.empty())
        {
            int k = 0;
            if (state.scripted_bruna_gather >= 0
                && state.scripted_bruna_gather < static_cast<int>(ranked.size()))
            { k = state.scripted_bruna_gather; }
            chosen = ranked[static_cast<std::size_t>(k)];
        }
        // PROOF INSTRUMENT (MTG_TRACE=gatherproof; real resolutions only): which ranked subset the
        // committed line took. Under the MTG_BRUNA_GATHER_FULL control arm a k > 0 is the search
        // preferring a subset the dominance collapse would never have offered -- the counterexample
        // the proof looks for.
        if (TRACE_ON("gatherproof") && g_real_resolution)
        {
            auto names = [&](const std::vector<int>& sub)
            { std::string t; for (int i : sub) { t += (t.empty() ? "" : ",") + cands[static_cast<std::size_t>(i)].name; } return t; };
            const int k = (state.scripted_bruna_gather >= 0
                           && state.scripted_bruna_gather < static_cast<int>(ranked.size()))
                        ? state.scripted_bruna_gather : 0;
            TRACE("gatherproof", "seed=%llu T%d k=%d n=%zu took={%s} top={%s}",
                  static_cast<unsigned long long>(state.game_seed), state.turn_number, k, ranked.size(),
                  names(chosen).c_str(), ranked.empty() ? "" : names(ranked.front()).c_str());
        }
        state.scripted_bruna_gather = -1;   // consumed by the first gather (the Tectonic convention)
        if (g_play_dragon_chooser != nullptr)
        {
            // Human play: one multi-pick per zone, the provider's subset preselected. The `dragon`
            // decision shows card IMAGES; a battlefield Aura's current host is named in the source
            // line so two same-named Auras on different creatures stay distinguishable.
            static const char* kZone[3] = { "attach Auras from the battlefield",
                                            "put Aura cards from your hand",
                                            "put Aura cards from your graveyard" };
            std::vector<int> picked;
            for (int z = 0; z < 3; ++z)
            {
                std::vector<int> zi;              // indices into cands
                std::vector<Card> shown;
                std::vector<int> heur;
                std::string hosts;
                for (int i = 0; i < static_cast<int>(cands.size()); ++i)
                {
                    if (cands[static_cast<std::size_t>(i)].zone != z) { continue; }
                    if (std::find(chosen.begin(), chosen.end(), i) != chosen.end())
                    { heur.push_back(static_cast<int>(zi.size())); }
                    zi.push_back(i);
                    Card c; c.m_name = InternedName(cands[static_cast<std::size_t>(i)].name);
                    c.RehashName(); c.m_number = cands[static_cast<std::size_t>(i)].number;
                    shown.push_back(c);
                    if (z == 0)
                    {
                        for (const Permanent& a : state.battlefield)
                        {
                            if (a.card.m_number != c.m_number) { continue; }
                            for (const Permanent& h : state.battlefield)
                            {
                                if (h.card.m_number != a.aura_attached_to) { continue; }
                                hosts += (hosts.empty() ? " (" : "; ") + c.m_name.str() + " on "
                                       + h.card.m_name.str();
                            }
                        }
                    }
                }
                if (zi.empty()) { continue; }
                if (!hosts.empty()) { hosts += ")"; }
                const std::vector<int> got = (*g_play_dragon_chooser)(
                    state, controller, bname + " \xE2\x80\x94 " + kZone[z] + hosts, shown,
                    static_cast<int>(shown.size()), heur);
                for (int g : got)
                { if (g >= 0 && g < static_cast<int>(zi.size())) { picked.push_back(zi[static_cast<std::size_t>(g)]); } }
            }
            chosen = picked;
        }
        if (chosen.empty()) { continue; }
        std::sort(chosen.begin(), chosen.end());

        // ---- resolve: attach first (no enter), then put (enters) ----
        std::string moved, entered;
        for (int ci : chosen)
        {
            const Cand& c = cands[static_cast<std::size_t>(ci)];
            if (c.zone != 0) { continue; }
            for (Permanent& a : state.battlefield)
            {
                if (a.card.m_number != c.number || a.controller_index != controller) { continue; }
                a.aura_attached_to = bnum;
                moved += (moved.empty() ? "" : ", ") + c.name;
                break;
            }
        }
        for (int ci : chosen)
        {
            const Cand& c = cands[static_cast<std::size_t>(ci)];
            if (c.zone == 0) { continue; }
            std::vector<Card>& zone = (c.zone == 1) ? state.players[controller].hand
                                                    : state.players[controller].graveyard;
            int zi = -1;
            for (int i = 0; i < static_cast<int>(zone.size()); ++i)
            { if (zone[static_cast<std::size_t>(i)].m_number == c.number) { zi = i; break; } }
            if (zi < 0) { continue; }
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(zone[static_cast<std::size_t>(zi)]);
            int hb = -1;
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            { if (state.battlefield[static_cast<std::size_t>(i)].card.m_number == bnum) { hb = i; break; } }
            if (cd == nullptr || hb < 0) { continue; }
            // Re-checked AT THIS MOMENT (an earlier put may have changed what could enchant it).
            if (!AuraCouldEnchant(state, cd->params, state.battlefield[static_cast<std::size_t>(hb)])) { continue; }
            Permanent perm;
            perm.card              = cd->card;
            perm.card.m_number     = c.number;
            perm.controller_index  = controller;
            perm.owner_index       = controller;
            perm.entered_this_turn = true;
            perm.aura_attached_to  = bnum;
            zone.erase(zone.begin() + zi);
            state.battlefield.push_back(perm);
            const int slot = static_cast<int>(state.battlefield.size()) - 1;
            // Its own ETB (Colossification: tap enchanted creature) -- in combat, no respond window.
            ResolveAuraEnterTapHost(state, slot, /*respond_window=*/false);
            FireEtbWatchers(state, controller, slot);
            FireOwnEtbTriggers(state, controller, slot);
            entered += (entered.empty() ? "" : ", ") + c.name
                     + (c.zone == 1 ? " (from hand)" : " (from graveyard)");
        }
        if (g_play_event_sink != nullptr && (!moved.empty() || !entered.empty()))
        {
            std::string t = bname + ": ";
            if (!moved.empty())   { t += "attaches " + moved; }
            if (!entered.empty()) { t += (moved.empty() ? "" : "; ") + std::string("puts ") + entered + " onto it"; }
            EmitPlayEvent(state.turn_number, "trigger", t);
        }
    }
    // The pin is THIS combat's: consumed whether or not a gather fired (no Bruna attacked, nothing to
    // gather), the ApplyCombatAuraSwap convention. Nothing reads it again before the next turn start
    // clears it anyway; consuming it here makes "a pinned variant whose gather never fired leaves
    // combat in its base plan's state" true by construction, which is what MTG_COMBAT_PIN_FOLD
    // compares (TurnSolver.cpp, CombatPinFoldOn).
    state.scripted_bruna_gather = -1;
}

// ---- Arcanum Wings: "Aura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura card in your hand.)"
bool ApplyAuraSwap(GameState& state, int controller, int wings_number, int hand_index,
                   bool respond_window)
{
    int wi = -1;
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    {
        const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
        if (p.card.m_number == wings_number && p.controller_index == controller) { wi = i; break; }
    }
    if (wi < 0) { return false; }
    const int host = state.battlefield[static_cast<std::size_t>(wi)].aura_attached_to;
    if (host == 0) { return false; }
    int hi = -1;
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    { if (state.battlefield[static_cast<std::size_t>(i)].card.m_number == host) { hi = i; break; } }
    std::vector<Card>& hand = state.players[controller].hand;
    if (hi < 0 || hand_index < 0 || hand_index >= static_cast<int>(hand.size())) { return false; }
    const CardDefinition* cd = CardDatabase::Instance().LookupCached(hand[static_cast<std::size_t>(hand_index)]);
    // Ruling: "If ... half the exchange can't be completed (such as if the only Aura in your hand
    // can't enchant the permanent), nothing happens."
    if (cd == nullptr || !cd->params.is_aura
        || !AuraCouldEnchant(state, cd->params, state.battlefield[static_cast<std::size_t>(hi)]))
    { return false; }
    const std::string wname = state.battlefield[static_cast<std::size_t>(wi)].card.m_name.str();
    const std::string hname = state.battlefield[static_cast<std::size_t>(hi)].card.m_name.str();
    // Simultaneous exchange. The incoming Aura leaves the hand first (index stable), then the swap
    // permanent leaves the battlefield and returns to hand as a NEW object (same per-copy number).
    const int in_number = hand[static_cast<std::size_t>(hand_index)].m_number;
    hand.erase(hand.begin() + hand_index);
    Card back = RevealedCard(state.battlefield[static_cast<std::size_t>(wi)].card);
    back.m_is_staged = false;
    back.m_def = nullptr;
    state.battlefield.erase(state.battlefield.begin() + wi);
    EnterHand(state, controller, std::move(back), HandEntryReason::Bounce);
    Permanent perm;
    perm.card              = cd->card;
    perm.card.m_number     = in_number;
    perm.controller_index  = controller;
    perm.owner_index       = controller;
    perm.entered_this_turn = true;
    perm.aura_attached_to  = host;
    state.battlefield.push_back(perm);
    const int slot = static_cast<int>(state.battlefield.size()) - 1;
    ResolveAuraEnterTapHost(state, slot, respond_window);
    FireEtbWatchers(state, controller, slot);
    FireOwnEtbTriggers(state, controller, slot);
    if (g_play_event_sink != nullptr)
    {
        EmitPlayEvent(state.turn_number, "ability",
                      wname + " \xE2\x87\x84 " + cd->card.m_name.str() + " on " + hname + " (aura swap)");
    }
    return true;
}

int AuraSwapPick(const GameState& state, int controller, int wings_number, bool host_attacking)
{
    int host = 0;
    for (const Permanent& p : state.battlefield)
    { if (p.card.m_number == wings_number && p.controller_index == controller) { host = p.aura_attached_to; break; } }
    if (host == 0) { return -1; }
    const Permanent* hp = nullptr;
    for (const Permanent& p : state.battlefield) { if (p.card.m_number == host) { hp = &p; break; } }
    if (hp == nullptr) { return -1; }
    std::vector<int> legal;
    const std::vector<Card>& hand = state.players[controller].hand;
    for (int i = 0; i < static_cast<int>(hand.size()); ++i)
    {
        if (hand[static_cast<std::size_t>(i)].m_is_staged) { continue; }
        const CardDefinition* cd = CardDatabase::Instance().LookupCached(hand[static_cast<std::size_t>(i)]);
        if (cd == nullptr || !cd->params.is_aura) { continue; }
        if (!AuraCouldEnchant(state, cd->params, *hp)) { continue; }
        legal.push_back(i);
    }
    if (legal.empty()) { return -1; }
    const std::vector<int> ranked = ResolveProvider(state).AuraSwapRanking(
        state, controller, wings_number, host, host_attacking, legal);
    return ranked.empty() ? -1 : ranked.front();
}

// The in-combat Aura swap window (see the declaration).
void ApplyCombatAuraSwap(GameState& state, int controller, std::vector<int>& atk_idx)
{
    const int pin = state.scripted_combat_aura_swap;
    // The FIXED Aura of a human-play deferred main-phase swap (TurnSolver::DeferHumanAuraSwapToCombat):
    // the human named it when committing the line, so it comes in here without being asked again.
    // -1 (every autonomous pin) = the damage-max pick, exactly as before.
    const int pin_in = state.scripted_combat_aura_swap_in;
    state.scripted_combat_aura_swap = -1;   // consumed whether or not it fires
    state.scripted_combat_aura_swap_in = -1;
    const bool human = g_play_dig_chooser != nullptr;
    if (pin < 0 && !human) { return; }
    // Which swap permanents to consider: the pinned one, or (human) every one we control.
    std::vector<int> wings_list;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != controller || p.def_absent || p.aura_attached_to == 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.aura_swap_cost.has_value()) { continue; }
        if (human || p.card.m_number == pin % kAuraSwapRankStride) { wings_list.push_back(p.card.m_number); }
    }
    // ATTACKERS ARE ALREADY TAPPED HERE (CR 508.1f: "The active player taps the chosen creatures" as
    // part of declaring attackers -- before attack triggers, and so before this window). The engine
    // taps them only at combat damage (ResolveCombatDamage), so without this an attacking Birds of
    // Paradise / Avacyn's Pilgrim paid the {2}{U} with mana it cannot make: an ILLEGAL combat swap,
    // offered to the human (the dig prompt's affordability probe) and scored by the search's combat
    // pin alike (found 2026-10-06 building the human swap timing; unit "CR 508.1f"). Vigilance keeps
    // a creature untapped, as at damage. Idempotent with ResolveCombatDamage's own tap. Shared by both
    // combat worlds, so lockstep. MTG_COMBAT_SWAP_TAPPED_ATTACKERS=0 restores the old payment.
    // Only when a swap window is really open (a Wings is attached): human play reaches this function
    // for EVERY deck (the dig chooser is always installed there), and nothing else here may change.
    static const bool s_tap_attackers = EnvOn("MTG_COMBAT_SWAP_TAPPED_ATTACKERS", true);
    if (s_tap_attackers && !wings_list.empty())
    {
        for (int ai : atk_idx)
        {
            if (ai < 0 || ai >= static_cast<int>(state.battlefield.size())) { continue; }
            Permanent& ap = state.battlefield[static_cast<std::size_t>(ai)];
            if (ap.controller_index == controller
                && !(state.triad_rules_observable && ap.declared_attack_member)
                && !CreatureHasVigilance(ap, state)) { ap.tapped = true; }
        }
    }
    for (const int wnum : wings_list)
    {
        int wi = -1;
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        { if (state.battlefield[static_cast<std::size_t>(i)].card.m_number == wnum) { wi = i; break; } }
        if (wi < 0) { continue; }
        const Permanent& w = state.battlefield[static_cast<std::size_t>(wi)];
        const CardDefinition* wd = CardDatabase::Instance().LookupCached(w.card);
        if (wd == nullptr || !wd->params.aura_swap_cost.has_value()) { continue; }
        const int host = w.aura_attached_to;
        bool host_attacking = false;
        for (int ai : atk_idx)
        {
            if (ai >= 0 && ai < static_cast<int>(state.battlefield.size())
                && state.battlefield[static_cast<std::size_t>(ai)].card.m_number == host) { host_attacking = true; }
        }
        int pick = -1;
        // The human's deferred swap: the named Aura, if it is still in hand and can still enchant
        // the host (a Bruna gather may have put it onto Bruna first). Not found -> the ordinary
        // window below (the human is asked; an autonomous pin takes the damage-max pick).
        bool fixed_pick = false;
        if (pin_in >= 0 && pin >= 0 && wnum == pin % kAuraSwapRankStride)
        {
            const Permanent* hp = nullptr;
            for (const Permanent& p : state.battlefield) { if (p.card.m_number == host) { hp = &p; break; } }
            const std::vector<Card>& hand = state.players[controller].hand;
            for (int i = 0; hp && i < static_cast<int>(hand.size()); ++i)
            {
                const Card& hc = hand[static_cast<std::size_t>(i)];
                if (hc.m_number != pin_in || hc.m_is_staged) { continue; }
                const CardDefinition* cd = CardDatabase::Instance().LookupCached(hc);
                if (cd && cd->params.is_aura && AuraCouldEnchant(state, cd->params, *hp)) { pick = i; fixed_pick = true; }
                break;
            }
        }
        if (fixed_pick) { }
        else if (!human)
        {
            const int rank = pin / kAuraSwapRankStride;
            if (rank == 0) { pick = AuraSwapPick(state, controller, wnum, host_attacking); }
            else
            {
                // Proof control arm (MTG_AURA_SWAP_BRANCH): the rank-th Aura of the same ranking.
                std::vector<int> legal;
                const Permanent* hp = nullptr;
                for (const Permanent& p : state.battlefield) { if (p.card.m_number == host) { hp = &p; break; } }
                const std::vector<Card>& hand = state.players[controller].hand;
                for (int i = 0; hp && i < static_cast<int>(hand.size()); ++i)
                {
                    const CardDefinition* cd = CardDatabase::Instance().LookupCached(hand[static_cast<std::size_t>(i)]);
                    if (cd && cd->params.is_aura && !hand[static_cast<std::size_t>(i)].m_is_staged
                        && AuraCouldEnchant(state, cd->params, *hp)) { legal.push_back(i); }
                }
                const std::vector<int> ranked = ResolveProvider(state).AuraSwapRanking(
                    state, controller, wnum, host, host_attacking, legal);
                if (rank < static_cast<int>(ranked.size())) { pick = ranked[static_cast<std::size_t>(rank)]; }
            }
        }
        else
        {
            // Human: offer the hand, legal = the Auras that could enchant the host, -1 declines.
            const Permanent* hp = nullptr;
            for (const Permanent& p : state.battlefield) { if (p.card.m_number == host) { hp = &p; break; } }
            const std::vector<Card>& hand = state.players[controller].hand;
            std::vector<int> legal;
            for (int i = 0; hp && i < static_cast<int>(hand.size()); ++i)
            {
                const CardDefinition* cd = CardDatabase::Instance().LookupCached(hand[static_cast<std::size_t>(i)]);
                if (cd && cd->params.is_aura && !hand[static_cast<std::size_t>(i)].m_is_staged
                    && AuraCouldEnchant(state, cd->params, *hp)) { legal.push_back(i); }
            }
            if (legal.empty() || hp == nullptr) { continue; }
            { GameState probe = state;   // only ask when the swap is affordable right now
              if (!TapForCostDirect(probe, *wd->params.aura_swap_cost, /*for_creature=*/false)) { continue; } }
            const int c = (*g_play_dig_chooser)(
                state, controller,
                w.card.m_name.str() + " \xE2\x80\x94 aura swap " + wd->params.aura_swap_cost->ToString()
                    + " in combat (on " + hp->card.m_name.str() + "): bring in which Aura? (decline = no swap)",
                hand, legal,
                // The AI's own pick for this window (Bruna sweep H): the damage-max Aura the
                // searched pin brings in -- the human default must show what the engine would swap,
                // not -1 ("no swap"), which read as the engine declining.
                /*heuristic_pick=*/AuraSwapPick(state, controller, wnum, host_attacking));
            if (c < 0 || std::find(legal.begin(), legal.end(), c) == legal.end()) { continue; }
            pick = c;
        }
        if (pick < 0) { continue; }
        // PROOF INSTRUMENT (MTG_TRACE=swapproof; real resolutions only): the committed in-combat swap
        // vs the damage-max pick. Under MTG_AURA_SWAP_BRANCH a rank > 0 is the search preferring a
        // non-damage-max Aura.
        if (TRACE_ON("swapproof") && g_real_resolution && !human)
        {
            const int top = AuraSwapPick(state, controller, wnum, host_attacking);
            const std::vector<Card>& hh = state.players[controller].hand;
            TRACE("swapproof", "seed=%llu T%d combat rank=%d took=%s top=%s attacking=%d",
                  static_cast<unsigned long long>(state.game_seed), state.turn_number,
                  pin / kAuraSwapRankStride, hh[static_cast<std::size_t>(pick)].m_name.str().c_str(),
                  top >= 0 ? hh[static_cast<std::size_t>(top)].m_name.str().c_str() : "-",
                  host_attacking ? 1 : 0);
        }
        // Pay {2}{U} from what is untapped now (the plan left it up). A swap that cannot be paid
        // does not happen -- the variant then scores like declining it.
        // MEASUREMENT (MTG_TRACE=swapatkpay): with MTG_COMBAT_SWAP_TAPPED_ATTACKERS=0 (the pre-fix
        // payment), report a combat swap that an ATTACKING creature's mana paid -- the illegal case
        // the fix removes. Lets a suite delta be attributed game by game.
        std::vector<char> atk_untapped;
        if (TRACE_ON("swapatkpay"))
        {
            for (int ai : atk_idx)
            {
                atk_untapped.push_back(ai >= 0 && ai < static_cast<int>(state.battlefield.size())
                                       && !state.battlefield[static_cast<std::size_t>(ai)].tapped);
            }
        }
        if (!TapForCostDirect(state, *wd->params.aura_swap_cost, /*for_creature=*/false))
        {
            TRACE("swapdefer", "T%d combat swap UNPAID (pin %d, real=%d)", state.turn_number, pin,
                  g_real_resolution ? 1 : 0);
            continue;
        }
        TRACE("swapdefer", "T%d combat swap paid (pin %d, real=%d)", state.turn_number, pin, g_real_resolution ? 1 : 0);
        if (!atk_untapped.empty())
        {
            std::string payers;
            for (std::size_t k = 0; k < atk_idx.size() && k < atk_untapped.size(); ++k)
            {
                const int ai = atk_idx[k];
                if (atk_untapped[k] && ai >= 0 && ai < static_cast<int>(state.battlefield.size())
                    && state.battlefield[static_cast<std::size_t>(ai)].tapped)
                { payers += state.battlefield[static_cast<std::size_t>(ai)].card.m_name.str() + ","; }
            }
            if (!payers.empty())
            {
                TRACE("swapatkpay", "seed=%llu T%d real=%d ATTACKER PAID the combat swap: %s",
                      static_cast<unsigned long long>(state.game_seed), state.turn_number,
                      g_real_resolution ? 1 : 0, payers.c_str());
            }
        }
        std::vector<int> atk_nums;
        for (int ai : atk_idx)
        {
            atk_nums.push_back((ai >= 0 && ai < static_cast<int>(state.battlefield.size()))
                               ? state.battlefield[static_cast<std::size_t>(ai)].card.m_number : -1);
        }
        const std::string in_name = state.players[controller].hand[static_cast<std::size_t>(pick)].m_name.str();
        ApplyAuraSwap(state, controller, wnum, pick, /*respond_window=*/false);
        if (fixed_pick && g_real_resolution)
        {
            EmitPlayEvent(state.turn_number, "aura_swap",
                          wd->card.m_name.str() + " \xE2\x87\x84 " + in_name
                              + ": your main-phase aura swap, applied in combat after attackers were declared"
                              + (host_attacking ? " (the host is attacking -- its ETB tap costs no damage)" : ""));
        }
        // REPAIR atk_idx: the swap erased the Wings permanent (the fb-paysac index-shift class).
        std::vector<int> fixed;
        for (int num : atk_nums)
        {
            if (num < 0) { continue; }
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            { if (state.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { fixed.push_back(i); break; } }
        }
        atk_idx = fixed;
    }
}


// Adaptive Omnitool's attack trigger: "Whenever equipped creature attacks, look at the top six
// cards of your library. You may reveal an artifact card from among them and put it into your hand.
// Put the rest on the bottom of your library in a random order."
//
// THE SHAPE DIFFERS FROM FireAttackDigAttach ABOVE IN EXACTLY ONE WAY, and it is the only new work:
// the param lives on the EQUIPMENT and fires when its HOST attacks, where Armored Skyhunter's lives
// on the attacker itself. So this reads attack_dig_hand_count off each Equipment whose
// `equipped_to` names a declared attacker, NOT off the attacker's own definition -- getting that
// backwards is the easy bug here and would silently never fire. Two attackers each carrying one
// Omnitool trigger twice; order is attacker order then attached-equipment battlefield order, the
// already-approved deterministic trigger-order collapse.
//
// The PAYLOAD is PerformLookTakeDig, unchanged -- the same shared body Acclaimed Contender's etb_dig
// and Recruitment Officer's activated_dig use, which already does the type filter, the provider
// ranking, the human chooser with -1 as the printed "may", EnterHand and the rest-to-bottom. So
// clause 2 is a new FIRE SITE, not new dig machinery, and it inherits the viewer wiring for free.
//
// Fired from BOTH worlds (GameEngine's combat and the rollout's SimulateCombat), beside
// FireAttackDigAttach, because a trigger fired in one world only is the [fd-diverge] defect class.
// NO projection addend is needed, and the reason is the mirror image of Dwalin's: a card entering
// HAND adds no power to any declared attacker, so PendingAttackDamage is already exact. (Dwalin's
// hone counters DO change this combat's damage, which is why they needed CountAttackHonePump.)
void FireAttackEquipDigHand(GameState& state, int controller, const std::vector<int>& atk_idx, int declared_n)
{
    if (atk_idx.empty()) { return; }
    // SNAPSHOT the (host, equipment) pairs before resolving any of them -- the FireAttackDigAttach
    // precedent. Each dig mutates the library and the hand, and a dug card entering hand can fire
    // further watchers, so the battlefield must not be walked lazily underneath the resolution.
    std::vector<int> equip_nums;
    for (int k = 0; k < DeclaredSpan(atk_idx, declared_n); ++k)   // "equipped creature attacks": DECLARED only
    {
        const int idx = atk_idx[static_cast<std::size_t>(k)];
        if (idx < 0 || idx >= static_cast<int>(state.battlefield.size())) { continue; }
        const Permanent& host = state.battlefield[idx];
        if (host.controller_index != controller) { continue; }
        for (const Permanent& e : state.battlefield)
        {
            if (e.equipped_to != host.card.m_number || e.controller_index != controller) { continue; }
            if (e.def_absent) { continue; }
            const CardDefinition* ed = CardDatabase::Instance().LookupCached(e.card);
            if (ed && ed->params.attack_dig_hand_count > 0) { equip_nums.push_back(e.card.m_number); }
        }
    }
    if (equip_nums.empty()) { return; }

    for (int en : equip_nums)
    {
        const CardDefinition* ed = nullptr;
        std::string src_name;
        for (const Permanent& e : state.battlefield)
        {
            if (e.controller_index == controller && e.card.m_number == en)
            { ed = CardDatabase::Instance().LookupCached(e.card); src_name = e.card.m_name.str(); break; }
        }
        if (ed == nullptr) { continue; }   // the equipment left the battlefield mid-resolution
        // Attack-step Equipment digs consume the first combat-dig ordinals;
        // Harbinger's damage-step digs consume the remaining ones. Both use
        // the same rank pin chosen in main 1, so a shifted library remains legal.
        const int rank = CombatDigRankAt(state.scripted_combat_dig, 0);
        state.scripted_combat_dig = CombatDigPinShift(state.scripted_combat_dig);
        ScriptedEtbDig this_trigger_pin(rank);
        int took = -1;
        PerformLookTakeDig(state, controller, ed->params.attack_dig_hand_count,
                           ed->params.attack_dig_hand_types, /*max_mv=*/-1,
                           src_name + " (attack dig)", &took);
        // RECORD THE COMBAT ARRIVAL for the restricted second main (GameState::combat_hand; the
        // predicate that reads it is DigSecondMainLive). Only the ACTIVE player's arrivals matter --
        // the post-combat main is theirs -- and in this goldfish only they ever attack, but the test
        // is explicit rather than assumed so a future attacking opponent cannot silently open our
        // second main.
        //
        // THIS IS THE LOCKSTEP POINT, and it is why the record is written here rather than at either
        // caller: GameEngine::CombatPhase and the rollout's SimulateCombat both route through this
        // one function, so the executor and every simulated turn of the search stamp the identical
        // value at the identical logical moment. A record written in one world only is the
        // [fd-diverge] defect class this file's trigger sites are repeatedly careful about.
        //
        // The turn guard is reset-free: stamping combat_hand_turn on first arrival of the turn makes
        // every earlier turn's record unreadable without a clearing pass anywhere (the m1_hand
        // pattern). Overflow past the cap is DROPPED, narrowing the admitted option set rather than
        // widening it -- a missed second-main option costs one deferred turn, an unsound one costs a
        // line the search never evaluated.
        if (took > 0 && took <= 0xFF && controller == state.active_player_index)
        {
            if (state.combat_hand_turn != static_cast<std::int16_t>(state.TurnSeq()))
            {
                state.combat_hand_turn = static_cast<std::int16_t>(state.TurnSeq());
                state.combat_hand.fill(0);
            }
            for (std::uint8_t& slot : state.combat_hand)
            { if (slot == 0) { slot = static_cast<std::uint8_t>(took); break; } }
        }
    }
}

// ==== BLOATED CONTAMINATOR's PROLIFERATE (Beasts G; see the SpellEffects.h declaration notes) ======================

static bool PermHasAnyCounter(const Permanent& q) { return q.loyalty > 0 || TotalCountersOn(q) > 0; }

std::vector<ProliferateCand> ProliferateCandidates(const GameState& state)
{
    std::vector<ProliferateCand> out;
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    { if (PermHasAnyCounter(state.battlefield[static_cast<std::size_t>(i)])) { out.push_back(ProliferateCand{ i, -1 }); } }
    for (int pi = 0; pi < 2; ++pi)
    {
        const Player& pl = state.players[static_cast<std::size_t>(pi)];
        if (pl.poison_counters > 0 || pl.rad_counters > 0 || pl.energy_counters > 0)
        { out.push_back(ProliferateCand{ -1, pi }); }
    }
    return out;
}

// Abyssal Persecutor's lock (core/GameState.h, PlayerCantWin / PlayerCantLose): does `p` control a permanent with
// CardParams::cant_win_opponents_cant_lose? Reached only behind GameState::deck_has_cant_lose_lock.
bool ControlsCantLoseLock(const GameState& s, int p)
{
    for (const Permanent& perm : s.battlefield)
    {
        if (perm.controller_index != p || perm.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(perm.card);
        if (d != nullptr && d->params.cant_win_opponents_cant_lose) { return true; }
    }
    return false;
}

// The closed table of PROVEN weakly-beneficial kinds (see DecisionProvider::ProliferateCollapse). Everything else --
// -1/-1, poison or depletion or coin on a permanent, charge / verse / lore / storage / ice / age / spore / fade / quest
// / hone, rad, our own poison, any counter on an opponent's permanent, energy on the opponent -- is NOT proven, so a
// candidate holding one is not beneficial and the dominance collapse is refused (the subsets are searched instead).
// OPPONENT PERMANENTS: the goldfish opponent's permanents never carry a counter today (lands, and the 1/1 spawns), so
// they never become candidates; one that did would be refused here, never auto-added.
bool ProliferateCandBeneficial(const GameState& s, int controller, const ProliferateCand& c)
{
    if (c.player >= 0)
    {
        const Player& pl = s.players[static_cast<std::size_t>(c.player)];
        if (pl.rad_counters > 0) { return false; }
        if (c.player == controller) { return pl.poison_counters == 0; }   // own energy only
        return pl.energy_counters == 0;                                    // the opponent's poison only
    }
    if (c.bf < 0 || c.bf >= static_cast<int>(s.battlefield.size())) { return false; }
    const Permanent& q = s.battlefield[static_cast<std::size_t>(c.bf)];
    if (q.controller_index != controller) { return false; }
    for (const Counter& k : q.counters)
    {
        if (k.count <= 0) { continue; }
        if (k.type != Counter::Type::PlusOnePlusOne && k.type != Counter::Type::Loyalty) { return false; }
    }
    bool other = false;
    ForEachDedicatedCounterField(q, [&other](const char* name, const int& v)
    { if (v != 0 && std::strcmp(name, "oil") != 0) { other = true; } });
    return !other;
}

std::vector<int> ProliferateDefaultSubset(const GameState& state, int controller,
                                          const std::vector<ProliferateCand>& cands)
{
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(cands.size()); ++i)
    { if (ProliferateCandBeneficial(state, controller, cands[static_cast<std::size_t>(i)])) { out.push_back(i); } }
    return out;
}

// Kinds a candidate holds = the counters one proliferate of it adds (the menu's secondary order).
static int ProliferateKindsOn(const GameState& state, const ProliferateCand& c)
{
    if (c.player >= 0)
    {
        const Player& pl = state.players[static_cast<std::size_t>(c.player)];
        return (pl.poison_counters > 0) + (pl.rad_counters > 0) + (pl.energy_counters > 0);
    }
    const Permanent& q = state.battlefield[static_cast<std::size_t>(c.bf)];
    int n = 0;
    bool mirror = false;
    for (const Counter& k : q.counters)
    {
        if (k.count <= 0) { continue; }
        ++n;
        if (k.type == Counter::Type::Loyalty) { mirror = true; }
    }
    if (q.loyalty > 0 && !mirror) { ++n; }
    ForEachDedicatedCounterField(q, [&n](const char*, const int& v) { if (v != 0) { ++n; } });
    return n;
}

std::vector<std::vector<int>> ProliferateMenu(const GameState& state, int controller,
                                              const std::vector<ProliferateCand>& cands)
{
    std::vector<std::vector<int>> out;
    const std::vector<int> dflt = ProliferateDefaultSubset(state, controller, cands);
    if (cands.empty() || ResolveProvider(state).ProliferateCollapse(state, controller, cands))
    { out.push_back(dflt); return out; }
    // Identity classes: permanents by controller + RemovalSelfTargetFoldKey (every per-permanent field, counters,
    // attachments, references), each player its own class.
    std::vector<std::vector<int>> classes;   // indices into cands, candidate order
    std::vector<std::string> keys;
    for (int i = 0; i < static_cast<int>(cands.size()); ++i)
    {
        const ProliferateCand& c = cands[static_cast<std::size_t>(i)];
        std::string k;
        if (c.player >= 0) { k = "P" + std::to_string(c.player); }
        else
        {
            const Permanent& q = state.battlefield[static_cast<std::size_t>(c.bf)];
            k = std::to_string(q.controller_index) + "#" + RemovalSelfTargetFoldKey(state, q);
        }
        const auto it = std::find(keys.begin(), keys.end(), k);
        if (it == keys.end()) { keys.push_back(k); classes.push_back({ i }); }
        else { classes[static_cast<std::size_t>(it - keys.begin())].push_back(i); }
    }
    std::vector<int> dflt_k(classes.size(), 0);
    for (std::size_t c = 0; c < classes.size(); ++c)
        for (int i : classes[c])
        { if (std::find(dflt.begin(), dflt.end(), i) != dflt.end()) { ++dflt_k[c]; } }
    struct Sub { std::vector<int> k; int added; bool is_default; };
    std::vector<Sub> subs;
    std::vector<int> k(classes.size(), 0);
    while (static_cast<int>(subs.size()) < kProlifMenuCap)
    {
        Sub sub{ k, 0, k == dflt_k };
        for (std::size_t c = 0; c < classes.size(); ++c)
            for (int j = 0; j < k[c]; ++j)
            { sub.added += ProliferateKindsOn(state, cands[static_cast<std::size_t>(classes[c][static_cast<std::size_t>(j)])]); }
        subs.push_back(std::move(sub));
        std::size_t c = 0;   // odometer over the per-class counts
        while (c < classes.size() && k[c] == static_cast<int>(classes[c].size())) { k[c] = 0; ++c; }
        if (c == classes.size()) { break; }
        ++k[c];
    }
    if (std::none_of(subs.begin(), subs.end(), [](const Sub& x) { return x.is_default; }))
    { subs.push_back(Sub{ dflt_k, 0, true }); }   // past the cap: the default is still offered (first)
    std::stable_sort(subs.begin(), subs.end(), [](const Sub& a, const Sub& b)
    { if (a.is_default != b.is_default) { return a.is_default; } return a.added > b.added; });
    out.reserve(subs.size());
    for (const Sub& sub : subs)
    {
        std::vector<int> pick;
        for (std::size_t c = 0; c < classes.size(); ++c)
            for (int j = 0; j < sub.k[c]; ++j) { pick.push_back(classes[c][static_cast<std::size_t>(j)]); }
        std::sort(pick.begin(), pick.end());
        out.push_back(std::move(pick));
    }
    return out;
}

void ApplyProliferate(GameState& state, int controller, const std::vector<ProliferateCand>& cands,
                      const std::vector<int>& chosen)
{
    (void)controller;
    for (int ci : chosen)
    {
        if (ci < 0 || ci >= static_cast<int>(cands.size())) { continue; }
        const ProliferateCand& c = cands[static_cast<std::size_t>(ci)];
        if (c.player >= 0)
        {
            Player& pl = state.players[static_cast<std::size_t>(c.player)];
            if (pl.poison_counters > 0) { ++pl.poison_counters; }   // the TEAM's one extra counter in 2HG (CR 701.34b)
            if (pl.rad_counters    > 0) { ++pl.rad_counters; }
            if (pl.energy_counters > 0) { ++pl.energy_counters; }
            continue;
        }
        if (c.bf < 0 || c.bf >= static_cast<int>(state.battlefield.size())) { continue; }
        Permanent& q = state.battlefield[static_cast<std::size_t>(c.bf)];
        // Snapshot the kinds first: one of EACH kind already there, never a kind a put below creates.
        const CounterList before = q.counters;
        const bool had_oil = q.oil_counters > 0;
        for (const Counter& k : before)
        {
            if (k.count <= 0) { continue; }
            switch (k.type)
            {
                case Counter::Type::PlusOnePlusOne: PutPlusCounters(state, q, 1); break;   // doubler-aware
                case Counter::Type::Loyalty:        break;                                  // below, with p.loyalty
                default:                            q.counters.Add(k.type, 1); break;
            }
        }
        if (q.loyalty > 0)
        {
            ++q.loyalty;
            bool mirrored = false;
            for (Counter& k : q.counters)
            { if (k.type == Counter::Type::Loyalty) { k.count = q.loyalty; mirrored = true; break; } }
            if (!mirrored) { q.counters.Add(Counter::Type::Loyalty, q.loyalty); }
        }
        ForEachDedicatedCounterField(q, [](const char* name, auto& v)
        { if (v > 0 && std::strcmp(name, "oil") != 0) { ++v; } });
        if (had_oil) { PutOilCounters(state, q, 1); }   // doubler-aware, int16-clamped
        AnnihilateCounters(q);                           // CR 704.5r (a -1/-1 beside a +1/+1)
        RefreshCounterThresholdKeywords(q);
        if ((q.card.IsCreature() || q.is_animated) && LethalToughness(q, state) <= 0)
        { g_pending_zero_toughness.push_back(q.card.m_number); }
    }
}

// The human chooser's per-candidate label ("Herald of Ilharg: 4 +1/+1" / "Opponent: 3 poison").
static std::string ProliferateCandLabel(const GameState& state, const ProliferateCand& c, int controller)
{
    if (c.player >= 0)
    {
        const Player& pl = state.players[static_cast<std::size_t>(c.player)];
        std::string out = c.player == controller ? "You" : "Opponent";
        std::string ks;
        auto add = [&ks](int n, const char* what)
        { if (n > 0) { ks += (ks.empty() ? "" : ", ") + std::to_string(n) + " " + what; } };
        add(pl.poison_counters, "poison"); add(pl.rad_counters, "rad"); add(pl.energy_counters, "energy");
        return out + ": " + ks;
    }
    const Permanent& q = state.battlefield[static_cast<std::size_t>(c.bf)];
    std::string d = DescribeCountersOn(q);
    if (q.loyalty > 0 && d.find("loyalty") == std::string::npos)
    { d += (d.empty() ? "" : ", ") + std::to_string(q.loyalty) + " loyalty"; }
    return q.card.m_name.str() + (q.controller_index != controller ? " (opponent's)" : "") + ": " + d;
}

void FireCombatDamageProliferate(GameState& state, int controller, const std::vector<int>& damaging_idx)
{
    if (!state.deck_has_combat_proliferate || damaging_idx.empty()) { return; }
    std::vector<std::string> trigs;   // the connecting sources' names, one per trigger, snapshotted first
    const int bf_size = static_cast<int>(state.battlefield.size());
    for (int idx : damaging_idx)
    {
        if (idx < 0 || idx >= bf_size) { continue; }
        const Permanent& src = state.battlefield[static_cast<std::size_t>(idx)];
        if (src.controller_index != controller || src.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(src.card);
        if (d == nullptr || !d->params.combat_damage_self_proliferate) { continue; }
        trigs.push_back(src.card.m_name.str());
    }
    for (const std::string& name : trigs)
    {
        // A lethal combat (life OR toxic poison) ends at the state-based-action check before its triggers resolve.
        if (OpponentHasLost(state) || state.players[static_cast<std::size_t>(controller)].life <= 0) { return; }
        const int rank = ProlifRankAt(state.scripted_combat_dig, 0);
        state.scripted_combat_dig = ProlifPinShift(state.scripted_combat_dig);
        const std::vector<ProliferateCand> cands = ProliferateCandidates(state);
        if (cands.empty()) { continue; }   // nothing has a counter: the proliferate does nothing
        std::vector<int> chosen;
        if (g_play_dragon_chooser && !g_tap_speculating)
        {
            // HUMAN PLAY: every candidate, every subset (the search's collapse never narrows the human). Preselected:
            // the pinned subset, else the dominant default. The reply REPLACES the selection; an empty reply stands.
            std::vector<int> heur = ProliferateDefaultSubset(state, controller, cands);
            if (rank > 0)
            {
                const std::vector<std::vector<int>> menu = ProliferateMenu(state, controller, cands);
                heur = menu[static_cast<std::size_t>(std::min<int>(rank, static_cast<int>(menu.size()) - 1))];
            }
            std::vector<Card> shown;
            std::string listing;
            for (std::size_t k = 0; k < cands.size(); ++k)
            {
                const ProliferateCand& c = cands[k];
                if (c.player >= 0)
                {
                    Card pc;
                    pc.m_name   = InternedName(c.player == controller ? "You" : "Opponent");
                    pc.m_number = -1 - c.player;   // a PLAYER tile (the viewer renders it as one)
                    shown.push_back(pc);
                }
                else { shown.push_back(state.battlefield[static_cast<std::size_t>(c.bf)].card); }
                listing += (listing.empty() ? "" : "; ") + std::to_string(k + 1) + ": "
                         + ProliferateCandLabel(state, c, controller);
            }
            const std::vector<int> got = (*g_play_dragon_chooser)(
                state, controller,
                name + " (proliferate) \xE2\x80\x94 choose any number of (" + listing
                    + "); each gets one more counter of each kind it has",
                shown, static_cast<int>(shown.size()), heur);
            for (int g : got)
            {
                if (g >= 0 && g < static_cast<int>(cands.size())
                    && std::find(chosen.begin(), chosen.end(), g) == chosen.end()) { chosen.push_back(g); }
            }
            std::sort(chosen.begin(), chosen.end());
        }
        else
        {
            const std::vector<std::vector<int>> menu = ProliferateMenu(state, controller, cands);
            const int r = std::clamp(rank, 0, static_cast<int>(menu.size()) - 1);
            chosen = menu[static_cast<std::size_t>(r)];
        }
        std::string narration;
        if (g_play_event_sink && !g_tap_speculating)
        {
            for (int ci : chosen)
            { narration += (narration.empty() ? "" : "; ") + ProliferateCandLabel(state, cands[static_cast<std::size_t>(ci)], controller); }
        }
        // A selected Garruk loyalty or Herald counter is a combat-created main-2
        // resource for Beasts. Decide from the pre-resolution candidate, then stamp
        // in this shared executor/rollout trigger rather than in either combat caller.
        if (controller == state.active_player_index)
        {
            for (int ci : chosen)
            {
                if (ci < 0 || ci >= static_cast<int>(cands.size())) { continue; }
                const ProliferateCand& c = cands[static_cast<std::size_t>(ci)];
                if (c.bf < 0 || c.bf >= static_cast<int>(state.battlefield.size())) { continue; }
                const Permanent& q = state.battlefield[static_cast<std::size_t>(c.bf)];
                if (q.controller_index != controller) { continue; }
                if ((q.card.m_name == "Garruk, Primal Hunter" && q.loyalty > 0)
                    || (q.card.m_name == "Herald of Ilharg" && PlusCountersOn(q) > 0))
                { state.combat_resource_turn = static_cast<std::int16_t>(state.TurnSeq()); break; }
            }
        }
        ApplyProliferate(state, controller, cands, chosen);
        if (g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(state.turn_number, "combat",
                          name + " proliferates: " + (narration.empty() ? std::string("nothing chosen") : narration)
                          + " (+1 each kind)"
                          + (OpponentHasLost(state) ? " -- the opponent has lost (poison)" : ""));
        }
    }
}

// Garruk's Harbinger's combat-damage dig (see the SpellEffects.h declaration note). The connectors are snapshotted
// (card number, count, filter, name) before any dig resolves: a dig mutates the library and the hand, and a card
// entering hand may fire watchers, so nothing is read lazily underneath a resolution. ONE trigger per connecting
// source per damage event (CR 603.2; a double striker's two steps reach here once each, from the two-step path).
// The pin is read per trigger and shifted (ordinal k = the k-th dig of the combat); the explicit ScriptedEtbDig scope
// both supplies this trigger's rank and keeps an INHERITED main-phase etb-dig pin from being consumed here.
//
// A card taken by this combat dig is recorded in combat_hand and opens Beasts' per-turn second main.
// Both writes happen here, shared by the executor and the rollout; the sim key folds them together.
void FireCombatDamageDig(GameState& state, int controller, const std::vector<int>& damaging_idx,
                         const std::vector<int>& damaging_pw)
{
    if (!state.deck_has_combat_damage_dig || damaging_idx.empty()) { return; }
    struct Trig { int count; const CardDefinition* def; std::string name; };
    std::vector<Trig> trigs;
    const int bf_size = static_cast<int>(state.battlefield.size());
    const std::size_t n = std::min(damaging_idx.size(), damaging_pw.size());
    for (std::size_t k = 0; k < n; ++k)
    {
        const int idx = damaging_idx[k];
        if (idx < 0 || idx >= bf_size || damaging_pw[k] <= 0) { continue; }
        const Permanent& src = state.battlefield[static_cast<std::size_t>(idx)];
        if (src.controller_index != controller || src.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(src.card);
        if (d == nullptr || d->params.combat_damage_dig_per_damage <= 0) { continue; }
        trigs.push_back({ damaging_pw[k] * d->params.combat_damage_dig_per_damage, d, src.card.m_name.str() });
    }
    if (trigs.empty()) { return; }
    for (const Trig& t : trigs)
    {
        // A lethal combat ends at the state-based-action check before its damage triggers resolve (the Prophets
        // gate): no dig, and in human play no dig dialog for a decision that cannot affect the game.
        if (OpponentHasLost(state) || state.players[static_cast<std::size_t>(controller)].life <= 0) { return; }
        const int rank = CombatDigRankAt(state.scripted_combat_dig, 0);
        state.scripted_combat_dig = CombatDigPinShift(state.scripted_combat_dig);
        ScriptedEtbDig this_trigger_pin(rank);   // -1 = the provider's front (no searching apply pinned it)
        int took = -1;
        PerformLookTakeDig(state, controller, t.count, t.def->params.combat_damage_dig_types, /*max_mv=*/-1,
                           t.name + " (combat damage dig)", &took, /*bottom_random=*/true);
        if (took > 0 && took <= 0xFF && controller == state.active_player_index)
        {
            state.combat_resource_turn = static_cast<std::int16_t>(state.TurnSeq());
            if (state.combat_hand_turn != static_cast<std::int16_t>(state.TurnSeq()))
            {
                state.combat_hand_turn = static_cast<std::int16_t>(state.TurnSeq());
                state.combat_hand.fill(0);
            }
            for (std::uint8_t& slot : state.combat_hand)
            { if (slot == 0) { slot = static_cast<std::uint8_t>(took); break; } }
        }
    }
}

// Expressive Iteration {U}{R}: "Look at the top three cards of your library. Put one into your hand,
// put one on the bottom of your library, and exile one. You may play the exiled card this turn."
// Model: look at the top 3, rank by ScryKeepOnTop (wanted first); the most-wanted goes to HAND
// (banked), the next is EXILED and STAGED playable THIS TURN ONLY (m_staged_expiry = turn_number),
// the least goes to the BOTTOM. Shared by the executor (ResolveDrawSpell) and the rollout -> lockstep.
// (NOT modelled as draw-2: the second card can only be played this turn, not banked -- the prior
// draw:2 + cast_scry:3 entry over-rated it.)
void ResolveExpressiveIteration(GameState& state)
{
    Player& ap = state.ActivePlayer();
    const int look = std::min(3, static_cast<int>(ap.library.size()));
    if (look == 0) { return; }

    std::vector<Card>        cards;
    std::vector<int>         seen_nums;
    std::vector<std::string> seen_names;
    const bool capture = (g_reveal_logger != nullptr);
    for (int i = 0; i < look; ++i)
    {
        Card c = ap.library.front();
        ap.library.erase(ap.library.begin());
        if (capture) { seen_nums.push_back(c.m_number); seen_names.push_back(c.m_name); }
        cards.push_back(std::move(c));
    }
    // Heuristic default split (most-wanted-first by the provider's situational ranking): the
    // best card -> HAND, the next -> EXILE (playable this turn), the least -> BOTTOM. Computed as
    // indices INTO `cards` (look order preserved) so the human chooser can reference the cards as
    // shown. For a provider without a situational override the rank is ScryKeepOnTop?1:0, so the
    // default order is byte-identical to the old binary; HinataProvider supplies the fine
    // combo-aware order. A stable sort of an index list keeps look order within a rank tier.
    std::vector<int> order(look);
    for (int i = 0; i < look; ++i) { order[i] = i; }
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return ResolveProvider(state).SituationalCardRank(state, cards[a])
             > ResolveProvider(state).SituationalCardRank(state, cards[b]);
    });
    int hand_idx   = order[0];
    int exile_idx  = (look >= 2) ? order[1] : -1;

    // Human play (claude-play): let the player choose WHICH looked card is banked to hand and
    // which is exiled to play this turn (the remaining one -> bottom). Nulled in search/rollout
    // (RevealLogPause) -> the heuristic split there, byte-identical. Validate the reply: distinct,
    // in range; fall back to the heuristic on anything malformed.
    if (g_play_ei_chooser && look >= 2)
    {
        std::pair<int,int> ch = (*g_play_ei_chooser)(state, cards, hand_idx, exile_idx);
        if (ch.first >= 0 && ch.first < look && ch.second >= 0 && ch.second < look
            && ch.first != ch.second)
        { hand_idx = ch.first; exile_idx = ch.second; }
    }

    // Apply the split. Move by index: hand_idx -> hand, exile_idx -> staged exile (this turn only),
    // the remaining index (if look == 3) -> bottom. Mark which indices are placed so the leftover
    // is unambiguous.
    std::vector<int> kept_nums, bottom_nums;
    kept_nums.push_back(cards[hand_idx].m_number);
    EnterHand(state, state.active_player_index, cards[hand_idx],
              HandEntryReason::Dig);                          // [hand_idx] -> hand (banked)
    if (exile_idx >= 0)
    {
        Card s = cards[exile_idx];
        s.m_is_staged     = true;
        s.m_staged_expiry = state.TurnSeq();   // this turn only (vs turn+1 for Light Up / Soulfire)
        kept_nums.push_back(s.m_number);
        EnterHand(state, state.active_player_index, std::move(s),
                  HandEntryReason::Stage);                    // [exile_idx] -> exiled, playable now
    }
    for (int i = 0; i < look; ++i)                            // the leftover -> bottom
    {
        if (i == hand_idx || i == exile_idx) { continue; }
        bottom_nums.push_back(cards[i].m_number);
        ap.library.push_back(cards[i]);
    }
    if (capture && !seen_nums.empty())
    {
        EmitReveal(state.turn_number, "Expressive Iteration", seen_nums, seen_names, kept_nums, bottom_nums);
    }
}

// Karoo bounce land ETB (Izzet Boilerworks): return one of `controller`'s lands to hand. The
// bounce is MANDATORY (CR -- "return a land you control"), so there is always a victim. Deterministic
// so the rollout and executor agree: prefer one of the controller's OTHER lands, tapped first
// (already spent this turn -> no mana lost) then the lowest-index other land; only if the karoo is
// the controller's ONLY land does it return ITSELF (self_index, the just-entered karoo, always the
// last-pushed battlefield element). A self-bounce nets no land in play AND consumes the land drop,
// so the land-selection search correctly avoids playing a Karoo as your only land -- the old code
// bounced NOTHING here, which masked that cost and let the AI play a lone Karoo (a rules-illegal
// free land; see Hinata seed 1009 T1).
int LotusSacrificePickCountFor(const GameState& s, int controller, const CardDefinition& def)
{
    return LotusSacrificePickCount(s, controller, def);
}

void BounceKarooLand(GameState& state, int controller, int self_index)
{
    // Depletion-sack timing parity (fd-diverge root cause, Mirrorwing 2026-08-11): the EXECUTOR
    // sacrifices an emptied depletion land immediately (CheckStateBasedActions after every cast),
    // but the ROLLOUT's ApplyPlanDirect sweeps only at END of plan -- so a mid-plan karoo bounce
    // saw a dead-but-still-tapped Sandstone Needle in the rollout (and bounced it, keeping Forest)
    // while the real game had already sacked it (and bounced the untapped Forest, stranding the
    // recorded chain's last cast: realized_win = predicted+1). The rules side with the executor
    // (the "no counters -> sacrifice" state trigger fires at once), so sack HERE, before the
    // candidate scan, in BOTH worlds: a no-op for the executor (already swept) and for every deck
    // without depletion lands or without karoos -- byte-identical outside the diverging case.
    // NB self_index indexes the just-entered karoo (the LAST battlefield slot in every caller);
    // erasing depleted lands below it would shift it, so re-locate the karoo by its slot surviving
    // the sweep: depleted lands are strictly earlier entries, so the karoo's index shifts down by
    // the number erased before it.
    {
        // Re-locate the karoo by IDENTITY after the sweep, not by counting erased slots: the
        // depletion sack now also runs the orphaned-Aura SBA (an Aura on the sacked land -- or any
        // other orphan earlier in the vector -- is erased too), so slot arithmetic over lands alone
        // would mis-index. The karoo is the LAST slot in every caller and is never erased here.
        const int  self_num   = (self_index >= 0 && self_index < static_cast<int>(state.battlefield.size()))
                              ? state.battlefield[self_index].card.m_number : 0;
        const bool self_token = (self_index >= 0 && self_index < static_cast<int>(state.battlefield.size()))
                              && state.battlefield[self_index].is_token;
        SacrificeDepletedLands(state);
        if (!self_token && self_num != 0)
        {
            for (int i = static_cast<int>(state.battlefield.size()) - 1; i >= 0; --i)
            {
                if (state.battlefield[i].card.m_number == self_num && !state.battlefield[i].is_token)
                { self_index = i; break; }
            }
        }
        else
        {
            self_index = std::min(self_index, static_cast<int>(state.battlefield.size()) - 1);
        }
    }
    // Choose which of our lands to return to hand. Preference, best first:
    //   (1) NEVER bounce another Karoo bounce land -- replaying it just triggers ANOTHER
    //       ETB bounce (a tempo-negative loop), so avoid it unless it is the only option;
    //   (2) prefer a land that is already TAPPED (spent this turn) so returning it costs no
    //       mana this turn -- the play-at-end timing (ApplyPlanDirect / AIEngine defer the
    //       Karoo until after the main casts) means the lands we needed are already tapped;
    //       under MTG_BOUNCE_UNTAPPED_FIRST an untapped land is tapped for mana IN RESPONSE
    //       (FloatKarooBouncedLand, below), so a floatable untapped land is no-loss as well and
    //       (3) decides -- the USER's "bounce the Orchard, not the Monastery";
    //   (3) among those, prefer a land that ENTERS UNTAPPED when replayed (a basic / untapped
    //       dual) over one that enters tapped (a tapland / another Karoo), so the forced
    //       replay gives mana immediately rather than wasting next turn's tempo.
    // Legal returnable lands (controller's lands other than the karoo). WHICH one is provider-owned
    // (BounceLandCandidates); the base rule is the historical avoid-karoo / prefer-tapped /
    // prefer-enters-untapped weighting, so this is byte-identical. The karoo itself is the forced
    // fallback when it is the only land (the bounce is mandatory).
    std::vector<int> legal;
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    {
        if (i == self_index) { continue; }
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != controller || !p.card.IsLand()) { continue; }
        legal.push_back(i);
    }
    // THE KAROO ITSELF UNDER AN UNTAPPER (Grozoth G1 D1, 2026-12-25). "Return a land you control" includes the
    // Karoo (the 2013-04-15 ruling forces it when it is the only land). Without an untapper the Karoo is
    // tapped at the bounce and returning it is dominated (the drop is spent and the Karoo replays tapped
    // again; returning any other land keeps the Karoo's two mana on the board), so the autonomous scan
    // leaves it out and those decks are unchanged. With an Amulet of Vigor the Karoo is UNTAPPED here (the
    // untap trigger resolves first), floats its bundle in response, and replays untapped with the next drop:
    // the Amulet engine's core loop, which was unfindable at any budget. Appended LAST so every other land
    // keeps its place in the provider's stable order; the provider ranks and narrows it
    // (BounceSearchCandidates).
    if (!legal.empty() && self_index >= 0 && self_index < static_cast<int>(state.battlefield.size())
        && EnteringTappedUntapperCount(state, controller) > 0)
    { legal.push_back(self_index); }
    int pick = -1;
    // THE SELF-LOOP PIN (Grozoth G1b F4; see kKarooLoopStride): n >= 1 iterations left -> return the Karoo ITSELF
    // (legal here only under an untapper, appended above) and hand PlayLandFromHand the replay with one iteration
    // fewer. The census / probes are not touched: they describe the loop's FINAL bounce (the plain pin k), which the
    // last replay resolves below. Outside the shared hand drop, or without the self option, the pin is its final k.
    if (g_scripted_bounce_choice >= kKarooLoopStride)
    {
        const int n = KarooLoopCount(g_scripted_bounce_choice);
        const int k = KarooLoopFinal(g_scripted_bounce_choice);
        const bool self_legal = std::find(legal.begin(), legal.end(), self_index) != legal.end();
        if (g_karoo_loop_ctx && self_legal && !HumanPlayActive())
        {
            g_karoo_loop_replay_number = state.battlefield[static_cast<std::size_t>(self_index)].card.m_number;
            g_karoo_loop_replay_pin    = KarooLoopPin(n - 1, k);
            g_scripted_bounce_choice   = -1;
            pick = self_index;
        }
        else { g_scripted_bounce_choice = k <= 0 ? -1 : k; }
    }
    if (pick < 0 && !legal.empty())
    {
        const std::vector<int> ranked =
            ResolveProvider(state).BounceLandCandidates(state, controller, self_index, legal);
        if (!ranked.empty()) { pick = ranked.front(); }
        // SEARCHED BOUNCE (MTG_BOUNCE_SEARCH): the plan's pin picks candidate k of the provider's
        // narrowed set ON THIS STATE (Plan::bounce_choice; see ScriptedBounceChoice). No pin (-1) is
        // the front -- the same land as the line above, so the d0 runner, the beyond-horizon playout
        // and the human prompt's default are unchanged. Human play never carries a pin (the
        // enumeration does not fan it; the person answers the prompt below).
        if (KarooBounceSearchOn() && !ranked.empty())
        {
            const bool census = bouncestats::Enabled() && g_bounce_searched_site;
            const bool probe  = g_bounce_probe.live;
            const bool put_probe = g_put_bounce_live;   // the put-bounce fold's probe (SpellEffects.h)
            const bool want   = g_scripted_bounce_choice >= 1 || census || probe || put_probe;
            if (want)
            {
                int why = -1;
                const std::vector<int> cands = ResolveProvider(state).BounceSearchCandidates(
                    state, controller, self_index, legal, &why);
                if (census) { bouncestats::Record(cands.size(), why, g_real_resolution); }
                if (put_probe)
                {
                    g_put_bounce_width = static_cast<int>(cands.size());
                    g_put_bounce_index = (g_scripted_bounce_choice >= 1 && !cands.empty())
                        ? std::min(g_scripted_bounce_choice, static_cast<int>(cands.size()) - 1) : 0;
                    g_put_bounce_live  = false;   // this bounce only
                }
                if (probe && !cands.empty())
                {
                    g_bounce_probe.width = static_cast<int>(cands.size());
                    g_bounce_probe.index = g_scripted_bounce_choice >= 1
                        ? std::min(g_scripted_bounce_choice, static_cast<int>(cands.size()) - 1) : 0;
                    g_bounce_probe.live  = false;   // this apply's own bounce only
                }
                if (g_scripted_bounce_choice >= 1 && !cands.empty())
                {
                    if (bouncestats::Enabled())
                    {
                        bouncestats::Pinned();
                        if (static_cast<std::size_t>(g_scripted_bounce_choice) >= cands.size())
                        { bouncestats::Clamped(); }
                    }
                    const std::size_t k = std::min<std::size_t>(
                        static_cast<std::size_t>(g_scripted_bounce_choice), cands.size() - 1);
                    pick = cands[k];
                }
            }
        }
        g_scripted_bounce_choice = -1;   // the first bounce of the apply consumes the pin
    }
    if (pick < 0) { pick = self_index; legal.push_back(self_index); }  // mandatory: only the karoo
    // HUMAN PLAY WIDENING: "return a land you control to its owner's hand" makes the karoo ITSELF a
    // legal choice, and the viewer must never narrow a legal one (the same rule that keeps the
    // Jitte's pruned modes open). The scan above deliberately excludes self because self-bouncing is
    // essentially always worse for the AI -- you surrender the land drop and replay a tapped karoo --
    // and that stays the autonomous heuristic, untouched. But it is a REAL line a person may want
    // (it keeps every other land untapped this turn), and the Dragons Stage-5d sweep flagged its
    // absence across many games. Gated on the chooser pointer, which RevealLogPause nulls for every
    // search/rollout, so the autonomous engine is byte-identical. Appended LAST so the heuristic
    // pick's position in `legal` (and thus `hidx` below) is unchanged.
    if (g_play_bounce_chooser && self_index >= 0
        && self_index < static_cast<int>(state.battlefield.size()))
    {
        bool has_self = false;
        for (int i : legal) { if (i == self_index) { has_self = true; break; } }
        if (!has_self) { legal.push_back(self_index); }
    }
    // Human play (claude-play): let the player choose which land to return. The chooser gets the
    // legal battlefield indices + the heuristic's pick (as an index INTO `legal`); RevealLogPause
    // nulls it for search/enumeration, so the autonomous heuristic above stands there.
    if (g_play_bounce_chooser && legal.size() > 1)
    {
        int hidx = 0;
        for (size_t i = 0; i < legal.size(); ++i) { if (legal[i] == pick) { hidx = static_cast<int>(i); break; } }
        const std::string src = (self_index >= 0 && self_index < static_cast<int>(state.battlefield.size()))
                              ? state.battlefield[self_index].card.m_name.str() : std::string("Bounce land");
        int chosen = (*g_play_bounce_chooser)(state, controller, src, legal, hidx);
        if (chosen >= 0 && chosen < static_cast<int>(legal.size())) { pick = legal[chosen]; }
    }
    if (pick < 0 || pick >= static_cast<int>(state.battlefield.size())) { return; }  // defensive
    // TAP IN RESPONSE (MTG_BOUNCE_UNTAPPED_FIRST, default OFF): before the trigger resolves, an
    // untapped free-tapping land being returned is tapped for mana into the float (CR 605.3a /
    // 106.4) -- see KarooBounceFloatable. On the FINAL pick, so the human's choice gets it too. Before
    // the attachment sweep below, so a land Aura's extra mana rides the tap. Off -> no-op.
    FloatKarooBouncedLand(state, controller, pick);
    Card c = RevealedCard(state.battlefield[pick].card);
    // ATTACHMENTS FALL OFF THE BOUNCED LAND (CR 704.5m / 301.5c) -- the same loop every other
    // "permanent leaves the battlefield" site runs (combat death, the legend-rule sweep, the
    // sacrifice paths). This one was MISSING, and it was not merely untidy: per-copy m_number is
    // STABLE, so the aura kept pointing at the bounced land's number, and replaying that very same
    // physical card RE-ATTACHED it for free. Traced end to end on a constructed board
    // (test/scenarios/karoo_bounce_drops_land_aura.json):
    //     T3  Forest#1 + Wild Growth#2 -> attachedTo:1
    //     T3  play Simic Growth Chamber -> Forest#1 bounced to HAND, Wild Growth still attachedTo:1
    //     T5  replay Forest#1           -> Wild Growth live again, two turns later, at no cost
    // The error favours the AI, so the search can learn to "bounce and rebuy" an aura it never
    // re-cast. USER-flagged 2026-09-17: "You need to be careful of bounce lands when there are land
    // enchantments out."
    //
    // Zeroing (not graveyarding) is deliberate: it is exactly what the sibling sites do, so this
    // stays consistent with the engine's existing model of a detached aura. Whether an orphaned
    // Aura should instead go to the graveyard is a real CR 704.5m question, but it is the SAME
    // question at all of those sites and is not this fix's business -- an aura at
    // aura_attached_to == 0 contributes nothing, so it is inert either way.
    {
        const int gone_num = state.battlefield[pick].card.m_number;
        for (Permanent& e : state.battlefield)
        {
            if (e.aura_attached_to == gone_num) { e.aura_attached_to = 0; }
            if (e.equipped_to      == gone_num) { e.equipped_to      = 0; }
        }
    }
    c.m_is_staged = false;
    c.m_def = nullptr;
    // A double-faced card is only "a face" while it is on the battlefield (CR 712.8a): a bounced
    // BACK face (Boulderloft Pathway, Legion Stronghold) returns to hand as its FRONT, keeping the
    // modal land-or-spell choice. RevealedCard above does it -- the same mapping every other
    // battlefield -> zone push uses (graveyard, exile, library), so this site is not special.
    EnterHand(state, controller, c, HandEntryReason::Bounce);
    if (state.battlefield[pick].controller_index == state.active_player_index)
    { state.permanent_left_under_control_this_turn = true; }
    state.battlefield.erase(state.battlefield.begin() + pick);
    // CR 704.5m right away (Bruna sweep C, seed 77001): an Aura on the bounced land (Wild Growth on
    // a Botanical Sanctum the Chancery returns) is put into the graveyard NOW, not at the next combat
    // / turn-start checkpoint. Shared by the executor and the rollout (both land-drop paths call this
    // function), and every caller re-locates by card number after it, so the erase is safe here.
    SweepOrphanedAuras(state);
    RefreshReconfigureCreatures(state);   // an animated-land host leaving frees a reconfigure piece
}

// ---- Flow-prune oracle (byte-identical infeasibility test) ------------------------------------
// Run ONCE at the top-level backtracker entry. The flat ManaPool::CanPay treats every flexible
// source as `wild` (any single pip), so an unpayable COLOUR pattern -- e.g. two {R/G} duals asked
// for {W}{W} -- slips the cheap affordability gate and drops to the exponential backtracker, which
// then spends ~2000 nodes PROVING the negative (measured: 97.5% of all backtracker nodes on the
// Creature Giving gen rollout are spent proving costs UNPAYABLE). This oracle proves such costs
// infeasible up front with a small max-flow (colours as a bipartite assignment), letting the worker
// return the SAME false without the proof -- byte-identical, since a failed payment leaves state
// unchanged either way and the DFS's first solution (when one exists) is never reached here.
//
// SAFETY: the oracle is a strict UNDER-approximation of feasibility. It models each untapped source
// as "one tap -> one mana of a fixed colour set" and each source's colour set as a SUPERSET of what
// it can really make (over-credit only). It prunes ONLY when even this generous model admits no
// assignment, and BAILS (never prunes) on any source it cannot model exactly this way (>1 mana per
// tap, filters, ramp-filters, domain, storage, scaled) or on a hybrid/{X} cost. So it can never
// prune a payable cost. Returns true => DEFINITELY infeasible (prune); false => feasible OR not
// modellable (fall through to the real backtracker).
//
// Flow graph (small, ~<=30 nodes, flow <= ManaValue): S -> src_i (cap 1) -> colour_c (cap 1) for
// each colour c the source may make; S -> colour_c (cap floating.c); S -> WILD (cap floating.wild)
// -> colour_c (cap INF, all six -- wild pays any pip incl {C}); colour_c -> T (cap strict demand:
// cost.white.. + colorless); colour_c -> GEN (cap INF; any colour pays a generic pip); GEN -> T
// (cap cost.generic). Feasible iff maxflow == cost.ManaValue().
// ---- The flow oracle's ASSIGNMENT, published for the tap-order hint ---------------------------
// A max-flow does not merely answer "is this cost payable" -- the saturating flow IS an assignment
// of sources to colour demands. The oracle used to compute one for every feasible top-level payment
// and throw it away, leaving the backtracker to rediscover the same answer by search. These two hold
// the assignment for the caller (bitmask of battlefield indices whose S->src edge carried flow).
// Indices >= 64 are simply absent: the oracle only runs when the failure memo is live (n <= 64).
static thread_local std::uint64_t g_flow_src_mask  = 0;
static thread_local bool          g_flow_src_valid = false;
// Per-battlefield-index colour bitmask: which colours the flow asked THIS source to make. The source
// set alone is not the useful half -- on a five-colour board the backtracker's fan-out is
// sources x colours, and the colour choice is the wider of the two dimensions.
static thread_local std::uint8_t  g_flow_col_mask[64] = {};
// True while a published assignment applies to the payment currently being solved. Set once at the
// top-level call and read by the recursion, so a nested node never consults a stale mask.
static thread_local bool          g_flow_order_live = false;

// ---- EXACT any-colour-filter feasibility (MTG_ACF_EXACT) ---------------------------------------
// The gross oracle below prices an any_color_filter ("{T}: Add {C}. {1},{T}: Add one mana of any
// color" -- Capital City, Crystal Grotto, Rumble Arena; Astrolabe without the free {C}) as a free
// RAINBOW source: it ignores the {1} the coloured mode eats. That over-credit is sound (it can only
// refuse to prune), but on a board whose colour comes from filters it means the oracle can NEVER prove
// a short-colour cost unpayable, and the DFS proves it instead -- the Galadriel deck walked 8-14
// MILLION nodes per failed Crackle with Power (X=5, {15}{R}{R}) on 15 lands + Sol Ring with one red
// land and three filters: the second {R} must come from a filter whose feed leaves 16 for 17.
//
// THE EXACT MODEL. A payment that uses k filters in their coloured mode consumes exactly k feed units
// (each one unit of mana of any colour, from any source or the float), and gets k units of any colour
// from those filters, which then make no {C}. So: for k = 0..F, keep the gross graph but (a) route a
// filter's coloured edges through a shared CONV node capped at k, (b) keep its free {C} edge, and (c)
// add k to the generic demand. The cost is payable only if SOME k saturates demand + k.
//   SOUND (never prunes a payable cost): a real payment with j conversions is a flow of the k=j graph
//     -- its j coloured filter units cross CONV, its j feeds are j units of extra generic.
//   Not claimed to be tight in the other direction, and it need not be: it only ever says INFEASIBLE.
// Every other source keeps its gross edges exactly as built above, so their over-credit carries over.
struct AcfSrc { std::uint8_t bits; int amt; int per_col; bool acf; };

static bool AcfExactEnabled()
{
    static const bool v = EnvOn("MTG_ACF_EXACT", true);
    return v;
}

static bool AcfExactInfeasible(const std::vector<AcfSrc>& srcs, const ManaCost& cost,
                               const ManaPool& floating, int n_acf)
{
    // Nodes: 0=S, 1=T, 2=GEN, 3=WILD, 4..9 = colours (W,U,B,R,G,C), 10=CONV (one unit per converting
    // filter in), 11=GATE (CONV -> GATE capped at k; GATE -> W..G), 12.. = sources.
    constexpr int S = 0, T = 1, GEN = 2, WILD = 3, COL0 = 4, CONV = 10, GATE = 11, FIRST_SRC = 12;
    constexpr int INF = 1 << 20;
    struct E { int to, cap; };
    static thread_local std::vector<E> edges;
    static thread_local std::vector<std::vector<int>> adj;
    static thread_local std::vector<int> prev_edge, q;
    const int m = static_cast<int>(srcs.size());
    const int N = FIRST_SRC + m;
    const int strict[6] = { cost.white, cost.blue, cost.black, cost.red, cost.green, cost.colorless };
    const int fl[6] = { floating.white, floating.blue, floating.black, floating.red, floating.green,
                        floating.colorless };
    const int cbit = static_cast<int>(Color::Colorless);
    for (int k = 0; k <= n_acf; ++k)
    {
        edges.clear();
        if (static_cast<int>(adj.size()) < N) { adj.resize(N); }
        for (int i = 0; i < N; ++i) { adj[i].clear(); }
        auto add = [&](int u, int v, int cap)
        {
            adj[u].push_back(static_cast<int>(edges.size())); edges.push_back({ v, cap });
            adj[v].push_back(static_cast<int>(edges.size())); edges.push_back({ u, 0 });
        };
        for (int c = 0; c < 6; ++c)
        {
            if (strict[c] > 0) { add(COL0 + c, T, strict[c]); }
            add(COL0 + c, GEN, INF);
            if (fl[c] > 0)     { add(S, COL0 + c, fl[c]); }
            add(WILD, COL0 + c, INF);
        }
        if (cost.generic + k > 0) { add(GEN, T, cost.generic + k); }   // + the k feeds
        if (floating.wild > 0)    { add(S, WILD, floating.wild); }
        if (k > 0)
        {
            add(CONV, GATE, k);
            for (int c = 0; c < 5; ++c) { add(GATE, COL0 + c, INF); }
        }
        for (int s = 0; s < m; ++s)
        {
            const AcfSrc& sc = srcs[s];
            add(S, FIRST_SRC + s, sc.amt);
            if (!sc.acf)
            {
                for (int c = 0; c < 6; ++c)
                { if (sc.bits & (1u << c)) { add(FIRST_SRC + s, COL0 + c, sc.per_col); } }
                continue;
            }
            if (sc.bits & (1u << cbit)) { add(FIRST_SRC + s, COL0 + cbit, 1); }   // free {C} mode
            if (k > 0)                  { add(FIRST_SRC + s, CONV, 1); }          // coloured (fed) mode
        }
        const int demand = cost.ManaValue() + k;
        int flow = 0;
        while (flow < demand)
        {
            prev_edge.assign(N, -1);
            q.clear(); q.push_back(S); prev_edge[S] = -2;
            for (std::size_t qi = 0; qi < q.size() && prev_edge[T] == -1; ++qi)
            {
                const int u = q[qi];
                for (int eid : adj[u])
                {
                    const E& e = edges[eid];
                    if (e.cap > 0 && prev_edge[e.to] == -1) { prev_edge[e.to] = eid; q.push_back(e.to); }
                }
            }
            if (prev_edge[T] == -1) { break; }
            int bott = INF;
            for (int v = T; v != S; )
            { const E& e = edges[prev_edge[v]]; bott = std::min(bott, e.cap); v = edges[prev_edge[v] ^ 1].to; }
            for (int v = T; v != S; )
            { edges[prev_edge[v]].cap -= bott; edges[prev_edge[v] ^ 1].cap += bott; v = edges[prev_edge[v] ^ 1].to; }
            flow += bott;
        }
        if (flow >= demand) { return false; }   // some k pays it -> not proven infeasible
    }
    return true;
}

// ---- PAINLESS-FIRST PASS (MTG_PAY_PAIN_LAST; Vampires sweep F) ------------------------------------
//
// The backtracker returns the FIRST assignment its DFS reaches, and its source order is battlefield
// order, so whether a coloured pip took Voldaren Estate's pay-1-life colour or a painless Swamp /
// Courtyard depended on which land entered first (s91007: the same T3 Stromkirk Captain cost one life
// or none by land order alone; s91016 T5: the whole-turn prepay's joint solve took the Estate's colour
// for {Pit Fighter, Stromkirk Captain} with a painless assignment on the board). No candidate ORDER
// fixes that in general: the DFS also over-taps (a rainbow land's generic-representative colour is
// explored before its useful one), so a painful source placed last is still reached after a useless
// tap. What does fix it is a second, restricted solve tried FIRST: while g_bt_painless_pass is set,
// every damaging COLOURED mode is withheld -- a painland keeps only its painless {C}, a source whose
// every coloured tap hurts (City of Brass, a horizon land) is skipped -- and only when that pass finds
// nothing does TapForCostBacktrackTop re-solve unrestricted (the historical solve, byte for byte).
// LOSSLESS by construction: the unrestricted pass is the old solver, so every cost it paid is still
// paid; the restricted pass can only choose WHICH of the old payable assignments is returned.
// Colourless pain (Ancient Tomb's {C}{C}) is not a coloured mode and is untouched, as is every armed
// board (Prevent Damage's dmgev policy owns pain there, deliberate pain included).
static thread_local bool g_bt_painless_pass = false;

// What the painless pass allows of source `d`: 0 = unaffected, 1 = its painless {C} mode only,
// 2 = nothing (skipped for the pass). Only a PLAIN source keeps a {C}-only shape; a painful source of
// any other shape (none in cards.json today) is simply skipped by the pass -- conservative, because
// the unrestricted pass behind it is complete.
// `state`: Blood Sun's G5 -- City of Brass's triggered ping is gone under it, so it is a painless source there.
static int BtPainlessMode(const GameState& state, const CardDefinition& d)
{
    if (!g_bt_painless_pass) { return 0; }
    // Wild Pair B5: the EFFECTIVE damage (Gisela / Elderscale through the funnel; EffectiveTapSelfDamage exactly on
    // every deck without the damage-replacement stamp).
    const int self_dmg = dmgev::TapSelfDamageNow(state, state.active_player_index, d);
    // MTG_PAY_ENERGY_LAST: an energy-paid colour (Aether Hub) is withheld like a damaging one; the source
    // keeps its free {C} mode (or is skipped when it has none).
    if (self_dmg <= 0 && d.params.energy_per_colored_tap > 0 && PayEnergyLastOn())
    {
        for (Color c : d.params.produces) { if (c == Color::Colorless) { return 1; } }
        return 2;
    }
    if (self_dmg <= 0) { return 0; }
    bool has_colour = false, has_c = false;
    for (Color c : d.params.produces)
    { if (c == Color::Colorless) { has_c = true; } else { has_colour = true; } }
    if (!has_colour) { return 0; }   // colourless-only pain (Ancient Tomb): not a coloured mode
    const bool plain = !d.params.is_filter && !d.params.ramp_filter && !d.params.any_color_filter
                    && !d.params.domain_mana && !d.params.storage_land && !d.params.reflecting
                    && !d.params.mana_colors_of_graveyard_legends && !d.params.untap_creature_cost.has_value()
                    && d.params.mana_colors_of_controlled_subtype.empty()
                    && !IsScaledManaDork(d) && !IsScaledManaLand(d);
    // The {C} mode is painless only as the painland model has it (PainlandCModeEnabled: activate()'s
    // `painless` branch) and only when the land does not hurt in every mode.
    return (plain && has_c && PainlandCModeEnabled() && !d.params.tap_self_damage_any_mode) ? 1 : 2;
}

// Does the controller have an untapped, unreserved source the painless pass would restrict? Only then
// is the extra pass worth running (it would otherwise re-run the identical solve).
static bool BoardHasPainfulColourSource(const GameState& state, std::uint64_t reserved_mask)
{
    const int active = state.active_player_index;
    const int n = static_cast<int>(state.battlefield.size());
    for (int i = 0; i < n; ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != active || p.tapped || p.def_absent) { continue; }
        if (i < 64 && (reserved_mask & (1ull << i))) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        if (dmgev::TapSelfDamageNow(state, active, *d) <= 0   // G5 (Blood Sun) + Wild Pair B5 (Gisela/Elderscale), = BtPainlessMode
            && !(d->params.energy_per_colored_tap > 0 && PayEnergyLastOn())) { continue; }   // MTG_PAY_ENERGY_LAST
        for (Color c : d->params.produces) { if (c != Color::Colorless) { return true; } }
    }
    return false;
}

static bool TapFlowInfeasible(const GameState& state, const ManaCost& cost, bool for_creature,
                              const ManaPool& floating, const std::vector<Color>* rp_colors,
                              std::uint64_t reserved_mask,
                              const std::vector<std::pair<int, const CardDefinition*>>& cands,
                              bool* out_bailed = nullptr)
{
    if (out_bailed) { *out_bailed = false; }
    // {X} and hybrid pips are outside this model (X is chosen elsewhere; hybrids need per-assignment
    // expansion) -> bail rather than risk an under-credit. cost.has_x with x_pips==0 is inert, but a
    // set has_x flag still signals an unresolved-X context, so stay conservative.
    // HYBRID still bails: Card.h bakes each hybrid pip into its FIRST colour, so the flat cost
    // demands a specific colour where either would do. Modelling that as written would OVER-constrain
    // the colour demand and could report infeasible for a payable cost -- an unsound prune. (It is
    // expressible in this graph -- one demand node per hybrid pip fed by both colours -- but that is
    // a separate change with its own proof.)
    //
    // {X} does NOT need to bail (2026-08-16). ManaValue() is generic + coloured pips and does NOT
    // include X (which lives in has_x/x_pips), so `demand` here is already the FIXED part -- a valid
    // LOWER bound on what the spell really costs, because X only ever adds generic. If the board
    // cannot satisfy the fixed part, no value of X can help, so proving infeasibility on it is sound.
    // This is exactly how the per-card emit ceiling already reasons ("EffectiveCost returns the FIXED
    // part -- if that alone is unaffordable, no value of X helps"). If a caller has already baked a
    // chosen X into `generic`, demand is the exact cost instead, which is sound too.
    if (cost.hybrid_count > 0) { if (out_bailed) { *out_bailed = true; } return false; }

    const int active = state.active_player_index;

    // Node layout: 0=S, 1=T, 2=GEN, 3=WILD, 4..9 = colour nodes (W,U,B,R,G,C = Color enum order),
    // 10.. = one per eligible untapped source. Colour node for Color c = 4 + int(c).
    constexpr int S = 0, T = 1, GEN = 2, WILD = 3, COL0 = 4, FIRST_SRC = 10;
    constexpr int INF = 1 << 20;

    struct FEdge { int to, cap, rev; };
    static thread_local std::vector<FEdge> g_edges;
    static thread_local std::vector<std::vector<int>> g_adj;
    g_edges.clear();
    // adjacency: reuse the outer vectors but clear each row we touch. Size to the max node count.
    auto ensure_nodes = [&](int n)
    {
        if (static_cast<int>(g_adj.size()) < n) { g_adj.resize(n); }
        for (int i = 0; i < n; ++i) { g_adj[i].clear(); }
    };
    auto add_edge = [&](int u, int v, int cap)
    {
        g_adj[u].push_back(static_cast<int>(g_edges.size())); g_edges.push_back({ v, cap, 0 });
        g_adj[v].push_back(static_cast<int>(g_edges.size())); g_edges.push_back({ u, 0, 0 });
    };

    // First pass: validate every eligible source fits the 1-tap->1-mana model and collect colour
    // sets. `rp_ready` mirrors the worker's lazy Reflecting-Pool union (computed once, aliased).
    // bits: colour c is reachable from this source. amt = TOTAL mana one tap yields (the S->src cap).
    // per_col = the most one tap can put into a SINGLE colour (the src->colour cap). They differ only
    // for a DOMAIN source: a normal source picks ONE colour and puts all `amt` there (per_col == amt),
    // whereas domain makes one of EACH colour in its set at once (amt == |set|, per_col == 1).
    // acf: an any_color_filter (Capital City / Crystal Grotto / Astrolabe), whose fed colour mode the
    // EXACT filter check below prices with its feed (see AcfExactInfeasible).
    struct SrcColset { std::uint8_t bits; int amt; int per_col; int bf; bool acf = false; };
    static thread_local std::vector<SrcColset> srcs;
    srcs.clear();
    bool rp_ready = (rp_colors != nullptr);
    for (const std::pair<int, const CardDefinition*>& cand : cands)
    {
        const int i = cand.first;
        if (state.battlefield[i].tapped) { continue; }
        // i >= 64 cannot be represented in the 64-bit reserved mask, so treat it as UNRESERVED
        // (shifting by >= the width is UB). Sound in the safe direction: crediting a source that is
        // actually reserved only ADDS supply, and this oracle only ever claims INFEASIBLE.
        if (i < 64 && (reserved_mask & (1ull << i))) { continue; }
        const CardDefinition* def = cand.second;
        const bool is_src = (def->tmpl == CardTemplate::BasicLand)
                         || (def->tmpl == CardTemplate::ManaDork && CanTapNow(state.battlefield[i], state.battlefield))
                         || def->params.mana_rock
                         || PaySacSpendableNow(state, state.battlefield[i], *def);   // §2a (fresh-hold aware, matching the payer)
        if (!is_src) { continue; }
        if (!RestrictedManaUsable(def->params, for_creature, 2)) { continue; }
        if (!StorageSourceLive(state.battlefield[i], *def)) { continue; }
        if (!dmgev::CanPayManaTapLife(state, active, *def)) { continue; }
        // Wild Pair B5: the DFS below refuses a lethal tap (dmgev::ManaTapKillsUs); lethal at the entry life means lethal
        // at every node of this payment (life only falls), so pricing it out here keeps the oracle's claim exact.
        if (dmgev::ManaTapKillsUs(state, active, *def)) { continue; }
        if (!GraveyardFuelLive(state, active, *def)) { continue; }
        if (!ManaSubtypeGateLive(state, active, *def)) { continue; }   // Arbor Elf: no Forest = dead
        // PAINLESS-FIRST PASS (see BtPainlessMode): the oracle prices exactly the sources the restricted
        // DFS may use, so a pass that cannot pay without pain is proven infeasible here in one flow
        // instead of by exhausting the restricted tree. 0 outside the pass -> unchanged.
        const int pmode = BtPainlessMode(state, *def);
        if (pmode == 2) { continue; }
        // SCALED MANA DORK (Priest of Titania / Elvish Archdruid): one tap bursts the live Elf
        // count into its ONE produces colour ({G}) -- per-permanent yield like a storage land.
        if (IsScaledManaDork(*def))
        {
            std::uint8_t ebits = 0;
            for (Color c : def->params.produces)
            { ebits |= static_cast<std::uint8_t>(1u << static_cast<int>(c)); }
            if (ebits == 0) { continue; }
            const int eburst = ScaledDorkCount(state, active, *def);
            if (eburst <= 0) { continue; }
            srcs.push_back({ ebits, eburst, eburst, i });
            continue;
        }
        // UNTAP-LAND BURST (Wirewood Lodge): one Lodge tap is worth up to (best scaled-Elf
        // yield - 1) of the feed colour via the net-cancellation model (UntapBurstBestYield), or
        // 1 {C} in its plain mode. Credit the larger into a {C} + feed-colour set -- a sound
        // over-credit (this oracle only ever claims INFEASIBLE). The target may be tapped or
        // untapped at snapshot time: an untapped one taps normally first (its own credit here)
        // and the burst reverses that tap during the real payment.
        if (def->params.untap_creature_cost.has_value())
        {
            // `reserved_mask`: an untapped Elf this payment may not tap is no burst target (the DFS
            // never taps it, so its burst branch never sees it tapped) -- TapBurstReserveExactEnabled.
            const int unet = UntapLandBurstNet(state, active, *def, reserved_mask);
            if (unet > 0)
            {
                std::uint8_t ub = static_cast<std::uint8_t>(1u << static_cast<int>(Color::Colorless));
                ub |= static_cast<std::uint8_t>(1u << static_cast<int>(*UntapBurstFeedColor(*def)));
                srcs.push_back({ ub, unet, unet, i });
                continue;
            }
            // burst dead -> fall through: the plain "{T}: Add {C}" source path below is exact
        }
        // SCALED MANA LAND (Three Tree City) is bounded by a SAFE CAP rather than bailed -- the user's
        // own second option, 2026-08-16: "it's okay to bail on three tree city or to bound it to some
        // safe cap. Goblins doesn't have huge issues with performance." Bounding is strictly better
        // than bailing here for the same reason it was for the filters: a bail turns the oracle off for
        // the WHOLE payment (74.4% of goblins' top-level entries, with pruned stuck at 0), whereas a
        // loose-but-sound cap still prunes everything the rest of the board rules out.
        //
        // "{2},{T}: choose a color, add N of it", N = creatures you control. The {2} feeder is a cost,
        // so like a filter it is a GAIN edge this graph cannot express -- ignore the feeder and credit
        // the gross N, which can only ADD supply. The colour is search-chosen, so the set is every
        // colour, plus Colorless for the basic "{T}: Add {C}" mode in `produces`. One tap puts the
        // whole N into the ONE chosen colour, so per_col == amt.
        //
        // The cap is deliberately loose (N mana of any colour from one land, with the {2} free), which
        // is why this is the LAST clause to have been worth writing rather than the first. Loose is
        // still sound: this oracle only ever claims INFEASIBLE.
        if (IsScaledManaLand(*def))
        {
            std::uint8_t nbits = 0;
            for (Color c : def->params.produces)
            { nbits |= static_cast<std::uint8_t>(1u << static_cast<int>(c)); }
            nbits |= static_cast<std::uint8_t>((1u << static_cast<int>(Color::White))
                                             | (1u << static_cast<int>(Color::Blue))
                                             | (1u << static_cast<int>(Color::Black))
                                             | (1u << static_cast<int>(Color::Red))
                                             | (1u << static_cast<int>(Color::Green)));
            // The scaled ability yields N; the basic {C} mode yields ManaProducedPerTap. Credit the
            // larger -- an N of zero (no creatures) leaves the plain land, which is exact.
            const int scaled = std::max(ScaledManaCreatureCount(state, &state.battlefield[i]),
                                        ManaProducedPerTap(*def));
            if (scaled <= 0) { continue; }
            srcs.push_back({ nbits, scaled, scaled, i });
            // ...and a LAND AURA on it is its own edge, exactly as for every other land below (the `continue` here
            // skipped it, so a Wild Growth on Nykthos was priced as absent and the oracle vetoed a fed {G}{G}{G}{G}
            // the DFS pays: devotion 3 + the Aura's {G}; Beasts F). An extra edge only ever adds supply.
            if (const int aura_units = LandAuraBonus(state, state.battlefield[i]); aura_units > 0)
            {
                if (const int am = LandAuraColorMask(state, state.battlefield[i]); am != 0)
                {
                    std::uint8_t abits = 0;
                    for (int ci = 0; ci < 5; ++ci) { if (am & (1 << ci)) { abits |= (1u << ci); } }
                    srcs.push_back({ abits, aura_units, aura_units, i });
                }
            }
            continue;
        }

        // STORAGE LANDS (Dwarven Hold, Mercadian Bazaar) are modelled EXACTLY, not bailed. The worker
        // bursts all `storage_counters` mana of its `produces` colour in one tap, so the
        // counter count is a tight cap on what this source can ever contribute -- and StorageSourceLive
        // above has already excluded an uncharged or held land, so the count is positive here. The
        // "{T}: put a storage counter" mode makes no mana and is dominated. This is a per-PERMANENT
        // yield rather than a per-CARD one, which is the only reason it needs its own branch.
        if (def->params.storage_land)
        {
            std::uint8_t sbits = 0;
            for (Color c : def->params.produces)
            { sbits |= static_cast<std::uint8_t>(1u << static_cast<int>(c)); }
            if (sbits == 0) { continue; }
            const int burst = PermanentManaYield(state, state.battlefield[i], *def);
            if (burst <= 0) { continue; }
            srcs.push_back({ sbits, burst, burst, i });   // one colour takes the whole burst
            continue;
        }

        // FILTERS (Cascade Bluffs is_filter; Ferrous Lake / Izzet Signet ramp_filter) are modelled by
        // their GROSS output with the input IGNORED (2026-08-16). A filter is a GAIN edge -- pay one
        // mana, get two -- and max-flow conserves flow, so its exact shape is not expressible in this
        // graph. Ignoring the feed can only ADD supply, and this oracle only ever claims INFEASIBLE,
        // so an over-credit is sound by construction: it can refuse to prune, never prune a payable
        // cost. They used to bail, which switched the ORACLE OFF for the whole payment -- on `th` that
        // was 95.3% of top-level entries, with `pruned` correspondingly at 0.1%.
        //
        // The tempting tighter model -- credit the NET +1 -- is UNSOUND, and the counterexample is
        // ordinary: Cascade Bluffs + Forest paying {U}{R}. Real play taps the Forest for {G}, feeds it
        // to the Bluffs, and takes {U}{R}. A net-1 model sees one unit from the Bluffs and a {G} that
        // reaches neither pip -> flow 1 < 2 -> it prunes a payable cost. The whole POINT of a filter is
        // that the fed mana's colour does not matter, and only the gross form expresses that.
        //
        // Yields are read off the worker's own branches below, never off the oracle text:
        //   is_filter   -- "feed 1, Add 2" adds exactly two mana and BOTH may be the same colour (the
        //                  c1/c2 double loop over `produces`), so amt = 2 AND per_col = 2. Its free
        //                  "{T}: Add {C}" mode is dominated by that except against a strict {C} pip,
        //                  so Colorless joins the colour set -- the one over-credit here that is not
        //                  forced, and it costs nothing on any deck in the suite (no {C} pips).
        //   ramp_filter -- "feed 1, Add one of each `produces` colour": amt = |produces|, per_col = 1.
        //                  Exactly the domain shape.
        //   any_color_filter -- "feed 1, Add ONE of any colour" (Capital City), plus a free
        //                  "{T}: Add {C}" mode. One tap yields at most one mana either way, so
        //                  amt = per_col = 1 over its colours WITH Colorless joined for the free
        //                  mode. This is the only conversion shape whose fed mode is mana-NEUTRAL,
        //                  and ignoring the feed is what makes it look like a rainbow land here --
        //                  sound for the same reason as the other two (over-supply cannot prune).
        if (IsManaConversionSource(def->params))
        {
            std::uint8_t fbits = 0;
            for (Color c : def->params.produces)
            { fbits |= static_cast<std::uint8_t>(1u << static_cast<int>(c)); }
            if (fbits == 0) { continue; }   // no colours -> this filter makes nothing usable
            if (def->params.any_color_filter)
            {
                // Astrolabe (filter_no_free_colorless): no free {C} mode -> Colorless is NOT
                // joined; the fed mode's colours are its whole reachable set.
                if (!def->params.filter_no_free_colorless)
                { fbits |= static_cast<std::uint8_t>(1u << static_cast<int>(Color::Colorless)); }
                srcs.push_back({ fbits, 1, 1, i, true });
            }
            else if (def->params.is_filter)
            {
                fbits |= static_cast<std::uint8_t>(1u << static_cast<int>(Color::Colorless));
                srcs.push_back({ fbits, 2, 2, i });
            }
            else
            {
                const int ftotal = std::popcount(static_cast<unsigned>(fbits));
                srcs.push_back({ fbits, ftotal, 1, i });
            }
            // A conversion land's tap also produces its attached land Aura's mana.
            // The ordinary-source branch below has a separate Aura edge, but this
            // early return skipped it. Flooded Grove + Overgrowth was therefore
            // priced two {G} short and the flow prune rejected a payable Lorthos.
            // The extra edge only adds supply to this infeasibility proof.
            static const bool s_filter_aura = EnvOn("MTG_TAP_FLOW_FILTER_AURA", true);
            if (s_filter_aura && state.battlefield[i].card.IsLand())
            {
                const int aura_units = LandAuraBonus(state, state.battlefield[i]);
                const int am = LandAuraColorMask(state, state.battlefield[i]);
                if (aura_units > 0 && am != 0)
                {
                    std::uint8_t abits = 0;
                    for (int ci = 0; ci < 5; ++ci) { if (am & (1 << ci)) { abits |= (1u << ci); } }
                    srcs.push_back({ abits, aura_units, aura_units, i });
                }
            }
            continue;
        }

        // DOMAIN (Bloom Tender / Faeburrow Elder) is modelled EXACTLY rather than bailed (USER
        // 2026-08-16). It used to sit in the bail list above because it breaks the one-tap-one-colour
        // shape -- but that made the oracle switch ITSELF OFF for any board holding one, which on
        // FiveColour is most boards from turn two: measured 45.2% of top-level entries bailing while
        // 44.3% of entries were unpayable and burned 51.2% of all backtracker nodes proving it. The
        // pruner was absent exactly where it was needed.
        //
        // The fix is a capacity shape, not an approximation. "{T}: for each color among permanents you
        // control, add one mana of that color" is not a CHOICE, so it is more constrained than a normal
        // source, not less: total yield = |domain set| (the S->src cap) with at most ONE mana into each
        // colour (the src->colour cap). With all five colours out -- typical here within a few turns --
        // that is exactly five mana, one of each. Never an under-credit, so the prune stays LOSSLESS:
        // it can only refuse to prune, never prune something payable.
        //
        // The domain set is EffectiveProduces (the colours-pass union), and it is invariant across a
        // payment because no permanent enters or leaves mid-tap-backtrack -- the same invariant this
        // function already relies on for Reflecting Pool's union just below.
        if (def->params.domain_mana)
        {
            std::uint8_t dbits = 0;
            for (Color c : EffectiveProduces(state, active, *def))
            { dbits |= static_cast<std::uint8_t>(1u << static_cast<int>(c)); }
            if (dbits == 0) { continue; }   // no colours among our permanents -> this tap makes nothing
            const int dtotal = std::popcount(static_cast<unsigned>(dbits));
            srcs.push_back({ dbits, dtotal, 1, i });
            continue;
        }
        const int amt = ManaProducedPerTap(*def);   // 1 for a normal land/dork/rock; 2 for a Karoo
        int bundle_per_col = 0, bundle_total = 0;   // >0 = an exactly-priced bundle (see below)

        // Colour set (SUPERSET, over-credit safe) -- mirror the worker's produces/reflecting/cco
        // handling. A drip land additionally offers a {C} mode, so add Colorless there.
        if (def->params.reflecting && !rp_ready)
        { rp_colors = &ReflectedColors(state, active, /*in_hand=*/false); rp_ready = true; }
        // ...and, like the worker below, a locked etb_choose_color permanent offers its ONE colour.
        // Still a superset of what the fixed worker can do (it is now exactly that), so the prune
        // stays lossless -- and without it the oracle would price a Snow board as five-colour while
        // the DFS it guards is two-colour, which is the one direction that costs nodes rather than
        // correctness. Param-gated on the single card that carries it -> byte-identical elsewhere.
        // The Grey Havens' graveyard-legend colours (EffectiveProduces' dynamic branch, inlined like
        // the reflecting one). COPIED: GraveyardLegendColors returns a thread_local buffer that a
        // deeper source's resolution would refill under this reference. Empty (no allocation) for
        // every other source.
        std::vector<Color> gl_cols;
        if (def->params.mana_colors_of_graveyard_legends)
        { gl_cols = GraveyardLegendColors(state, active, *def); }
        else if (!def->params.mana_colors_of_controlled_subtype.empty())   // Gond Gate (same shape)
        { gl_cols = ControlledSubtypeColors(state, active, *def); }
        const std::vector<Color>& produces =
              def->params.reflecting                                  ? *rp_colors
            : (def->params.mana_colors_of_graveyard_legends
               || !def->params.mana_colors_of_controlled_subtype.empty()) ? gl_cols
            : ((def->params.etb_choose_color && EtbBtLockEnabled())
                  || (BtPaySacColoursOn() && IsPaySacSource(*def))   // Treasure: any colour (see BtPaySacColoursOn)
                  || UntapperPaymentOwned(state, *def))              // Triad untapper: its hosts' base colours
                  ? EffectiveProducesFor(state, active, *def, &state.battlefield[i], /*in_hand=*/false)
                  : def->params.produces;
        std::uint8_t bits = 0;
        // ENERGY-GATED COLOURS (Aether Hub). This site INLINES its own produces resolution and so
        // bypasses EffectiveProduces entirely -- gating only there would leave the oracle claiming
        // a payment the DFS below cannot make. The bound stays a superset: the pool is a floor on
        // what is payable, so pricing the colours the CURRENT energy can buy never prunes a line
        // the solver could have found.
        if (def->params.energy_per_colored_tap > 0
            && state.players[active].energy_counters < def->params.energy_per_colored_tap)
        {
            bits |= (1u << static_cast<int>(Color::Colorless));   // only its free {C} mode survives
        }
        else if (def->params.colored_creature_only
                 && !CcoColoursUsable(*def, &state.battlefield[i], for_creature)   // typed Cavern: chosen type
                 && !(def->params.colored_creature_ability_ok && PayingCreatureAbility()))
        {
            bits |= (1u << static_cast<int>(Color::Colorless));   // only its {C} survives
        }
        else
        {
            for (Color c : produces) { bits |= (1u << static_cast<int>(c)); }
            if (bits == 0 && !def->params.reflecting)
            { bits |= (1u << static_cast<int>(Color::Colorless)); }   // {C}-only source (empty produces)
            if (def->params.tap_opponent_lifegain > 0)
            { bits |= (1u << static_cast<int>(Color::Colorless)); }   // drip land's {C} mode
            // KAROO / BUNDLE SOURCE, priced EXACTLY (MTG_TAP_BUNDLE_EXACT, default ON; =0 reverts).
            // "{T}: Add {G}{W}" is one mana of EACH colour, never two of either -- the backtracker's
            // bundle_src branch adds exactly `produces` (one unit per entry) and has NO single-colour
            // branch. Crediting `per_col = amt` here let this oracle believe a Selesnya Sanctuary
            // makes {W}{W}, so a {W}-short cost that is provably unpayable passed as FEASIBLE and the
            // DFS walked its whole tree to prove it (SelesnyaLifegain keep-gen tail: 921,025 nodes for
            // ONE failed {4}{W}{W}+... prepay, docs/design/selesnya-keepgen-tail.md). Byte-identical:
            // the edge caps now equal what the DFS can realise (per colour = that colour's multiplicity
            // in `produces`, total = produces.size()), so an infeasible verdict is still a proof; a
            // feasible cost is never cut. Same predicate as the DFS (bundle_src); drip lands, stripped
            // (energy / creature-only) and reflecting shapes are left on the old over-credit.
            // Not an any-combination source (Smokebraider): its `amt` units really can all be one
            // colour or split, which is exactly the default (non-bundle) edge model.
            if (BundleExactEnabled() && !LegacyKarooPay() && amt > 1 && produces.size() > 1
                && !IsSingleColorBurstSource(*def) && !def->params.reflecting
                && !def->params.produces_any_combination
                && def->params.tap_opponent_lifegain == 0)
            {
                int mult[6] = { 0, 0, 0, 0, 0, 0 }, per = 0;
                for (Color c : produces)
                {
                    const int ci = static_cast<int>(c);
                    if (ci >= 0 && ci < 6) { per = std::max(per, ++mult[ci]); }
                }
                bundle_per_col = per;
                bundle_total   = std::max(amt, static_cast<int>(produces.size()));
            }
        }
        // Painless pass: a plain painful source contributes its {C} mode only (BtPainlessMode == 1).
        if (pmode == 1)
        {
            bits &= static_cast<std::uint8_t>(1u << static_cast<int>(Color::Colorless));
            bundle_per_col = 0;
        }
        if (bits == 0) { continue; }   // solo Reflecting Pool etc.: makes nothing usable -> no supply
        // LAND AURAS. This oracle can declare a cost INFEASIBLE and short-circuit the payment
        // entirely, so being blind here is not a missed optimisation -- it vetoes lines the DFS
        // would have paid. `amt` is ManaProducedPerTap (the printed yield, no LandAuraBonus) and
        // `bits` is the host's own colours, so an enchanted land was priced as if unenchanted.
        // Credit the aura as its OWN edge: its units carry the AURA's colours, not the host's
        // (a Wild Growth on an Adarkar Wastes supplies {G}, which the Wastes can never make).
        const int aura_units = LandAuraBonus(state, state.battlefield[i]);
        if (aura_units > 0)
        {
            const int am = LandAuraColorMask(state, state.battlefield[i]);
            // A mirrored bonus (Mirari's Wake) on a land that can make {C} may itself be {C} (Krosan Verge: {C}{C}),
            // which the five-colour mask cannot say; leaving it out would declare payable costs infeasible.
            const bool mirror_c = (bits & (1u << static_cast<int>(Color::Colorless))) != 0
                && LandTapMirrorBonus(state, active, *def, &state.battlefield[i]) > 0;
            if (am != 0 || mirror_c)
            {
                std::uint8_t abits = mirror_c ? static_cast<std::uint8_t>(1u << static_cast<int>(Color::Colorless)) : 0;
                for (int ci = 0; ci < 5; ++ci) { if (am & (1 << ci)) { abits |= (1u << ci); } }
                srcs.push_back({ abits, aura_units, aura_units, i });
            }
        }
        // A Lens supplies a separate extra unit when this named land taps. It shares the land's
        // possible mana types, but is not snow mana (the Lens is the ability's source).
        const int lens_units = LensBonusCount(state, state.battlefield[i]);
        if (lens_units > 0)
        { srcs.push_back({ bits, lens_units, lens_units, i }); }
        if (bundle_per_col > 0) { srcs.push_back({ bits, bundle_total, bundle_per_col, i }); continue; }
        srcs.push_back({ bits, amt, amt, i });   // non-domain: one colour takes the whole tap
    }

    // SCARCITY-FIRST BIAS. Edmonds-Karp finds *a* max flow, and any of them proves feasibility --
    // but when the assignment is reused as a tap-order hint, WHICH one matters: spending a flexible
    // source on a pip a restrictive one could have paid leaves the board worse off for the rest of
    // the turn. The engine's greedy payment path already believes this (the "scarcity-first tap
    // order" this backtracker is the fallback for), so bias the flow the same way -- BFS explores
    // adjacency in order, so sorting the sources by how FEW colours they can make puts restrictive
    // sources on the first augmenting paths. Sound regardless: any max flow proves the same thing,
    // so the prune verdict cannot change, only the assignment it hands back.
    // MANA REFLECTION (TapManaMultiplier): every tap makes m times its mana. This oracle may only over-credit (an
    // infeasible verdict is a proof), so every source edge is scaled -- a land Aura / Lens edge included, a
    // disclosed over-credit (no doubler list has either).
    if (state.deck_has_tap_doubler)
    {
        const int tap_m = TapManaMultiplier(state, active);
        if (tap_m > 1) { for (SrcColset& sc : srcs) { sc.amt *= tap_m; sc.per_col *= tap_m; } }
    }
    const bool want_assign = FlowOrderEnabled();
    // Separates the scarcity bias from the flow order itself so all three arms come from ONE binary.
    // Default ON with the order; MTG_FLOW_SCARCITY=0 gives the bare (unbiased) order. Both levers are
    // PARKED -- see docs/design/flow-guided-tap-order.md for what was measured and where to resume.
    static const bool s_scarcity = EnvOn("MTG_FLOW_SCARCITY", true);
    if (want_assign && s_scarcity && srcs.size() > 1)
    {
        // ...EXCEPT where tapping is itself a BONUS. Anti-Lifegain wins through Grove of the
        // Burnwillows: its coloured tap gives the opponent life, which a Tainted Remedy / Plague
        // Drone turns into DAMAGE, so the deck WANTS that tap. Grove makes {R}, {G} and {C}, so a
        // naive scarcity rank calls it the least scarce source on the board and spends basics
        // instead -- throwing the drip away. Measured: that alone cost a hand-played reference its
        // turn-4 kill (references/Anti-Lifegain/claude_s5_gi4.json replayed T4 -> T5), which is
        // exactly what the reference gate exists to catch. Rank a live drip source as MAXIMALLY
        // scarce so the flow spends it first. The worker's own drip branch already asks the same
        // question (OpponentLifegainUseful) when choosing the {C} mode vs a coloured one; this
        // keeps the assignment consistent with it instead of fighting it.
        bool any_drip = false;
        for (const SrcColset& sc : srcs)
        {
            const Permanent& p = state.battlefield[sc.bf];
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.tap_opponent_lifegain > 0) { any_drip = true; break; }
        }
        const bool drip_useful = any_drip
            && ResolveProvider(state).OpponentLifegainUseful(state, active);
        auto rank = [&](const SrcColset& sc) -> int
        {
            if (drip_useful)
            {
                const CardDefinition* d =
                    CardDatabase::Instance().LookupCached(state.battlefield[sc.bf].card);
                if (d && d->params.tap_opponent_lifegain > 0) { return -1; }   // spend it FIRST
            }
            return std::popcount(static_cast<unsigned>(sc.bits));
        };
        std::stable_sort(srcs.begin(), srcs.end(),
                         [&](const SrcColset& a, const SrcColset& b) { return rank(a) < rank(b); });
    }

    const int m = static_cast<int>(srcs.size());
    const int demand = cost.ManaValue();
    if (demand == 0) { if (out_bailed) { *out_bailed = true; } return false; }   // nothing to pay (unreachable)

    ensure_nodes(FIRST_SRC + m);

    // Strict colour demand (colours that must be paid by their own colour, or by wild).
    const int strict[6] = { cost.white, cost.blue, cost.black, cost.red, cost.green, cost.colorless };
    const int fl[6] = { floating.white, floating.blue, floating.black, floating.red, floating.green,
                        floating.colorless };
    for (int c = 0; c < 6; ++c)
    {
        if (strict[c] > 0)  { add_edge(COL0 + c, T, strict[c]); }   // colour_c pays its own strict demand
        add_edge(COL0 + c, GEN, INF);                               // excess colour pays generic
        if (fl[c] > 0)      { add_edge(S, COL0 + c, fl[c]); }       // floating of colour c
        add_edge(WILD, COL0 + c, INF);                              // wild pays any colour
    }
    if (cost.generic > 0) { add_edge(GEN, T, cost.generic); }
    if (floating.wild > 0) { add_edge(S, WILD, floating.wild); }
    static thread_local std::vector<int> s_src_edge;   // forward edge id of each S->src
    s_src_edge.assign(static_cast<std::size_t>(m), -1);
    // The per-colour edge bookkeeping exists ONLY to publish the assignment for the tap-order hint.
    // The oracle itself is default-ON and on the hot path, so when the hint is disabled none of this
    // is recorded and the default build is exactly the pre-hint oracle.
    struct ColEdge { int s, c, eid; };
    static thread_local std::vector<ColEdge> s_col_edge;   // forward edge id of each src->colour
    s_col_edge.clear();
    for (int s = 0; s < m; ++s)
    {
        s_src_edge[static_cast<std::size_t>(s)] = static_cast<int>(g_edges.size());
        add_edge(S, FIRST_SRC + s, srcs[s].amt);   // one tap yields `amt` mana (1, or 2 for a Karoo)
        // per_col == amt for every ordinary source (byte-identical to the old single-cap form); it is
        // 1 for a domain source, which is what stops the flow sending all |set| mana into one colour.
        for (int c = 0; c < 6; ++c)
        {
            if (!(srcs[s].bits & (1u << c))) { continue; }
            if (want_assign) { s_col_edge.push_back({ s, c, static_cast<int>(g_edges.size()) }); }
            add_edge(FIRST_SRC + s, COL0 + c, srcs[s].per_col);
        }
    }

    // Edmonds-Karp: BFS augmenting paths until saturated or no path. demand is small (<= ~15).
    const int N = FIRST_SRC + m;
    static thread_local std::vector<int> prev_edge, bfsq;
    int flow = 0;
    while (flow < demand)
    {
        prev_edge.assign(N, -1);
        bfsq.clear();
        bfsq.push_back(S);
        prev_edge[S] = -2;   // visited marker for the source
        for (std::size_t qi = 0; qi < bfsq.size() && prev_edge[T] == -1; ++qi)
        {
            const int u = bfsq[qi];
            for (int eid : g_adj[u])
            {
                const FEdge& e = g_edges[eid];
                if (e.cap > 0 && prev_edge[e.to] == -1)
                { prev_edge[e.to] = eid; bfsq.push_back(e.to); }
            }
        }
        if (prev_edge[T] == -1) { break; }   // no augmenting path
        // Bottleneck along the path.
        int bott = INF;
        for (int v = T; v != S; )
        { const FEdge& e = g_edges[prev_edge[v]]; bott = std::min(bott, e.cap); v = g_edges[prev_edge[v] ^ 1].to; }
        for (int v = T; v != S; )
        { g_edges[prev_edge[v]].cap -= bott; g_edges[prev_edge[v] ^ 1].cap += bott; v = g_edges[prev_edge[v] ^ 1].to; }
        flow += bott;
    }
    // On a FEASIBLE verdict, publish which sources the flow used, for the tap-order hint.
    g_flow_src_valid = false;
    g_flow_src_mask  = 0;
    if (want_assign && flow >= demand)
    {
        for (int s = 0; s < m; ++s)
        {
            const int eid = s_src_edge[static_cast<std::size_t>(s)];
            if (eid < 0) { continue; }
            const int used = srcs[s].amt - g_edges[eid].cap;   // residual tells how much flow went
            if (used > 0 && srcs[s].bf >= 0 && srcs[s].bf < 64)
            { g_flow_src_mask |= (1ull << srcs[s].bf); g_flow_col_mask[srcs[s].bf] = 0; }
        }
        for (const ColEdge& ce : s_col_edge)
        {
            const int bf = srcs[ce.s].bf;
            if (bf < 0 || bf >= 64 || !((g_flow_src_mask >> bf) & 1ull)) { continue; }
            if (srcs[ce.s].per_col - g_edges[ce.eid].cap > 0)
            { g_flow_col_mask[bf] |= static_cast<std::uint8_t>(1u << ce.c); }
        }
        g_flow_src_valid = true;
    }
    // EXACT ANY-COLOUR-FILTER CHECK (MTG_ACF_EXACT, default ON; =0 reverts). Only consulted when the
    // gross model above says FEASIBLE, so the verdict and the published hint of every payable cost are
    // untouched -- this can only turn a would-be DFS failure into an immediate one (byte-identical play).
    if (flow >= demand && AcfExactEnabled())
    {
        int n_acf = 0;
        for (const SrcColset& sc : srcs) { if (sc.acf) { ++n_acf; } }
        if (n_acf > 0)
        {
            std::vector<AcfSrc> asrcs;
            asrcs.reserve(srcs.size());
            for (const SrcColset& sc : srcs) { asrcs.push_back({ sc.bits, sc.amt, sc.per_col, sc.acf }); }
            if (AcfExactInfeasible(asrcs, cost, floating, n_acf))
            {
                if (tapstats::Enabled()) { tapstats::g_acf_prune.fetch_add(1, std::memory_order_relaxed); }
                g_flow_src_valid = false;
                g_flow_src_mask  = 0;
                return true;
            }
        }
    }
    return flow < demand;   // could not saturate the full cost -> DEFINITELY infeasible
}

// Recursive worker. The public TapForCostBacktrack (below) is a thin wrapper so it can record the
// payable/unpayable OUTCOME split under MTG_TAP_STATS; the recursion calls the WORKER directly, so a
// wrapper call is always one top-level entry. Behaviour is identical to calling the worker directly.
// PREVENT DAMAGE: dmgev::PayWithPain for THIS top-level solve (does a generic pip on a painland take
// the damaging coloured mode?). Latched once by the public TapForCostBacktrack -- the answer is
// invariant within a payment by construction (see dmgev::PaymentPainSafe) -- so the DFS does not
// re-ask the provider per node, and so the mana cache can key it. False for every unarmed board.
static thread_local bool g_bt_pay_with_pain = false;
// CREATURE-ONLY UNITS IN THE DFS FLOAT (Somberwald Sage). Count of creature_mana_only sources tapped
// on the current DFS path. While > 0 the path's `floating` may hold restricted units, and a filter's
// feed is an activation cost of a MANA ABILITY, not a creature spell -- restricted mana may not pay it
// (CR 106.6 + the card's own restriction). The DFS cannot tell which units are restricted, so the
// fed-filter branches are skipped on such a path (conservative: the DFS still explores the orders
// that feed the filter BEFORE tapping the restricted source). Reset per top-level solve.
static thread_local int g_bt_restricted = 0;
// BIG-SPELL-ONLY units (Troyan) on the current DFS path: the same rule, but such a source is tapped
// for a QUALIFYING spell whether or not it is a creature, so the fed-filter skip below reads this
// counter on every payment rather than only on a creature one. 0 on every board without one.
static thread_local int g_bt_restricted_big = 0;
// RAMP-FILTER FEED CHOICE (MTG_RAMP_FEED_BRANCH, DEFAULT ON; =0 restores the single fixed pick). A ramp
// filter (Izzet Signet / Ferrous Lake: "{1},{T}: Add {U}{R}") is fed by ONE unit of the DFS float, and
// that unit used to be ConsumeFloatingAny's fixed pick ({C}, then W, U, B, R, G) -- never a branch.
// WHICH unit it eats can decide the payment: Island -> Signet ({U}{R}), then the {R} -- not the {U} --
// into Ferrous Lake is the only way that board pays {U}{U}{R}, and the fixed pick takes the {U}
// (NivMizzetCombo's four Signets chain the same way into Niv-Mizzet's {U}{U}{U}{R}{R}{R}). The any-
// colour filter branch already branches its feed for exactly this reason. FIRST PASS UNCHANGED: the DFS
// runs as it always did, and only when it FAILS after meeting a fixed pick that had an alternative
// (g_bt_ramp_feed_alt) does the public entry re-run it with every feed unit tried (g_bt_ramp_feed_branch,
// a fresh failure memo, its own mana-cache key). So every payment the old search found is found again,
// byte for byte, and the second pass can only ADD payments the fixed pick made unreachable -- a lossless
// widening of the oracle. Inert without a ramp filter.
static thread_local bool g_bt_ramp_feed_branch = false;
static thread_local bool g_bt_ramp_feed_alt    = false;
static bool RampFeedBranchOn()
{
    static const bool v = EnvOn("MTG_RAMP_FEED_BRANCH", true);   // DEFAULT ON; =0 disables
    return v;
}

// Interior feasibility cut state (see MTG_ACF_INTERIOR in the worker): per top-level payment.
static thread_local int  t_bt_nodes     = 0;
static thread_local bool t_bt_acf_board = false;
constexpr int kAcfInteriorAfter = 256;
static bool AcfInteriorEnabled()
{
    static const bool v = EnvOn("MTG_ACF_INTERIOR", true);
    return v;
}

// MTG_GRANT_DEFINED_PAY (DEFAULT ON; =0 -> tokens + equip hosts only). Brightcap Badger's grant reaches
// Fungus / Saproling CARDS with no mana ability (Thallid, Sporecrown Thallid, Shroofus Sproutsire,
// Utopia Mycon) as well as definition-less tokens. The greedy payer and the bounds always tapped them;
// the tap backtracker's source list and ManaCacheKey admitted only the tokens (and, since Paradise
// Mantle, equip hosts), so a payment that needed a Thallid's granted {G} failed in the backtracker
// while the greedy found it. docs/design/badger-grant-defined-fungi-backtracker-gap.md.
static bool GrantDefinedPayOn()
{
    static const bool on = EnvOn("MTG_GRANT_DEFINED_PAY", true);
    return heurarm::Flag(heurarm::GRANT_DEFINED_PAY, on);
}

// The colour order of a scaled mana land's fed tap (MTG_SCALED_FED_FLOAT; see the fed branch below): the bill's own
// pips first, then the line's owed pips, then the hand's, ties in WUBRG. A stable sort of the five colours.
static void ScaledFedColourOrder(const GameState& state, const ManaCost& cost, Color cols[5])
{
    const ManaCost& lu = g_line_unpaid_cost;
    const int own[5]  = { cost.white, cost.blue, cost.black, cost.red, cost.green };
    const int line[5] = { lu.white, lu.blue, lu.black, lu.red, lu.green };
    int hand[5] = { 0, 0, 0, 0, 0 };
    for (const Card& c : state.players[state.active_player_index].hand)
    {
        const ManaCost& m = c.m_mana_cost;
        hand[0] += m.white; hand[1] += m.blue; hand[2] += m.black; hand[3] += m.red; hand[4] += m.green;
    }
    std::stable_sort(cols, cols + 5, [&](Color a, Color b) {
        const int x = static_cast<int>(a), y = static_cast<int>(b);
        if (own[x] != own[y]) { return own[x] > own[y]; }
        if (line[x] != line[y]) { return line[x] > line[y]; }
        return hand[x] > hand[y];
    });
}

// GENERIC-SURPLUS helper: can one more unit of colour `c` still help pay `cost` from `floating`, given every generic pip
// is already covered? Only if the cost has a pip of `c` the pool does not yet hold, or `c` is in a hybrid pip (kept
// conservatively). Wild mana is not counted against the deficit, which only keeps more branches (never fewer).
static bool BtColourStillHelps(const ManaCost& cost, const ManaPool& floating, Color c, unsigned hybrid_mask)
{
    if (hybrid_mask & (1u << static_cast<int>(c))) { return true; }
    switch (c)
    {
        case Color::White:     return cost.white     > floating.white;
        case Color::Blue:      return cost.blue      > floating.blue;
        case Color::Black:     return cost.black     > floating.black;
        case Color::Red:       return cost.red       > floating.red;
        case Color::Green:     return cost.green     > floating.green;
        case Color::Colorless: return cost.colorless > floating.colorless;
        default:               return true;
    }
}

static bool TapForCostBacktrackWorker(GameState& state, const ManaCost& cost,
                                bool for_creature, ManaPool floating,
                                const std::vector<Color>* rp_colors,
                                TapBacktrackMemo* fail_memo,
                                ManaPool* out_leftover,
                                std::uint64_t tapped_mask,
                                int untapped_max,
                                std::uint64_t reserved_mask,
                                ManaPool* out_full_pool,
                                const std::vector<std::pair<int, const CardDefinition*>>* src_cands,
                                // PER-COLOUR capacity still extractable from the untapped sources,
                                // indexed by Color ordinal; nullptr at the top level = compute here
                                // and thread down (the same shape `untapped_max` uses). See
                                // TapColorGateEnabled / SourceColorCapLive.
                                const int* colcap = nullptr,
                                bool life_history_sensitive = false)
{
    TapSpeculationScope _spec;   // suppress phantom drip-land life events from speculative taps
    // MTG_TAP_DEPTH_TRACE (DIAGNOSTIC, default OFF; no play change): this worker recurses one level per tapped
    // source with ~15 KB frames, and a Coin Flip blind batch (2026-12-10) overflowed the 8 MB thread stack here.
    // Report the first descent past 300 levels per game (job, seed, turn, battlefield size, cost) to find the shape.
    static thread_local int t_depth = 0;
    static thread_local std::uint64_t t_reported_seed = ~0ull;
    struct DepthGuard { DepthGuard() { ++t_depth; } ~DepthGuard() { --t_depth; } } _depth_guard;
    if (t_depth == 300 && t_reported_seed != state.game_seed)
    {
        static const bool s_trace = EnvOn("MTG_TAP_DEPTH_TRACE");
        if (s_trace)
        {
            t_reported_seed = state.game_seed;
            std::map<std::string, std::pair<int, int>> census;   // name -> (tapped, untapped), active player's
            for (const Permanent& p : state.battlefield)
            {
                if (p.controller_index != state.active_player_index) { continue; }
                auto& c = census[p.card.m_name.str() + (p.pay_sac_eaten ? "(eaten)" : "") + (p.fresh_hold_exempt ? "(fresh)" : "")];
                (p.tapped ? c.first : c.second)++;
            }
            std::string cs;
            for (const auto& [nm, c] : census) { cs += " " + nm + "=" + std::to_string(c.first) + "t/" + std::to_string(c.second) + "u"; }
            std::fprintf(stderr, "[tap-depth] job=%s seed=%llu T%d depth=300 battlefield=%d cost=%s for_creature=%d "
                         "floating W%d U%d B%d R%d G%d C%d wild%d tot%d reserved=%llx real=%d ::%s\n",
                         heurarm::t_job_name ? heurarm::t_job_name : "-",
                         static_cast<unsigned long long>(state.game_seed), state.turn_number,
                         static_cast<int>(state.battlefield.size()), cost.ToString().c_str(), for_creature ? 1 : 0,
                         floating.white, floating.blue, floating.black, floating.red, floating.green, floating.colorless,
                         floating.wild, floating.Total(), static_cast<unsigned long long>(reserved_mask),
                         g_real_resolution ? 1 : 0, cs.c_str());
        }
    }
    if (floating.CanPay(cost))
    {
        // Surface the over-produced remainder (forced filter/depletion over-tap) so the
        // caller can float it for the rest of the main phase. SpendFloatingTowardCost drains
        // exactly the cost (CanPay is true), leaving the leftover in `lo`. nullptr -> no-op.
        //
        // KEEP THE FLEXIBLE MANA (MTG_KEEP_FLEXIBLE_FLOAT). This call is not a payment -- the tap
        // set is already chosen and the cost is already known payable. It only decides WHICH of the
        // produced mana counts as spent, and therefore what the rest of the main phase inherits. The
        // default wild-first order is exactly backwards for that question: it spends the one unit
        // that could pay any colour and banks the one that can pay almost nothing.
        //
        // USER-FOUND, EldraziDisplacerFlicker seed 1 turn 3, and it is what kills the hand-played
        // line. Aether Hub carrying a Wild Growth and a Trace of Abundance taps for {C}{G} + one
        // wild; Living Wish {1}{G} takes the {G} for its coloured pip and then took the WILD for
        // its generic, leaving {C}. With Mariposa's {C} that is two colourless against Cloud of
        // Faeries' {1}{U} -- unpayable, and the combo turn stops there. Spending the {C} instead
        // leaves the wild, which pays the {U} while Mariposa pays the {1}.
        //
        // Scoped to the LEFTOVER, deliberately: the wild-first order is load-bearing at the other
        // consumer (TapForCost's head, spending the turn reserve), where after a batch pre-pay
        // `wild` IS the batch's own generic requirement and draining it first is what stops an
        // earlier cast's generic pip from eating a later cast's pinned colour.
        if (out_leftover)
        {
            static const bool s_keep_flex = EnvOn("MTG_KEEP_FLEXIBLE_FLOAT", true);
            ManaPool lo = floating; ManaCost c = cost;
            SpendFloatingTowardCost(lo, c, /*keep_flexible=*/s_keep_flex);
            *out_leftover = lo;
        }
        // Whole-turn batch pre-payment (BatchPrepayMainCasts) wants the FULL produced pool at the
        // solution -- the concrete mana the chosen tap set makes -- so it can pre-load floating and
        // pay every main cast from it. nullptr on every hot path -> byte-identical there.
        if (out_full_pool) { *out_full_pool = floating; }
        return true;
    }
    const int active = state.active_player_index;
    const int n      = static_cast<int>(state.battlefield.size());

    // Upper bound on one source's net mana, state-aware for every board-scaled shape (scaled land /
    // scaled dork / untap-land burst / domain source / land aura) that the two static SourceMaxNet
    // overloads under-count -- each of those under-counts was a losslessness violation that pruned a
    // payable line. The body now lives in SpellEffects.h as SourceMaxNetLive, shared with the
    // payment-entry fail-fast (UntappedManaUpperBound) so the two bounds cannot drift apart.
    // `reserved_mask` is invariant down the recursion, so this per-tap subtraction and the top-level
    // UntappedManaUpperBound sum read the SAME bound (an untap burst never credits a reserved,
    // untapped target on either side -- TapBurstReserveExactEnabled). Mixing the two forms would
    // subtract more than was summed and under-count what remains: an unsound prune.
    auto source_max_net = [&](const Permanent& pp, const CardDefinition& dd) -> int
    { return SourceMaxNetLive(state, pp, dd, nullptr, reserved_mask); };

    // Failure-state memo. The backtracker explores tap ORDERINGS, and many orderings converge on the
    // same (tapped-source set, floating pool) state -- once such a state is proven to admit no legal
    // payment, every other ordering reaching it also fails, so re-exploring it is pure waste. Caching
    // PROVEN FAILURES (only) collapses the permutation explosion toward the powerset (the combo-turn
    // blowup was 54% self-time, almost all deep re-exploration). Byte-identical: failures never yield
    // a payment, so the FIRST solution the DFS finds -- and the exact sources it leaves tapped -- is
    // unchanged; we only short-circuit revisits that would have returned false anyway. The key is the
    // active player's tapped-source bitmask (complete: untapped sources = the remaining choices; cost,
    // for_creature and the RP union are invariant per top-level call) plus the packed floating pool;
    // stored as the full pair (not a lossy hash) so a hash collision can never cause a false prune.
    // Set up once at the top-level call and threaded down; disabled when the bitmask won't fit --
    // which is a bound on the SOURCE count, not the board size (see the gate below).
    const bool top_level = (fail_memo == nullptr);
    bool island_type_effect = false;
    if (top_level)
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.islandize_target != 0) { island_type_effect = true; break; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.land_aura_sets_island && p.aura_attached_to != 0)
            { island_type_effect = true; break; }
        }
    }

    // Structural mana-source list (the controller's BasicLand / ManaDork / mana_rock permanents +
    // their cached def), enumerated ONCE at the top-level call and threaded to every node. The
    // recursion then iterates ~sources instead of the whole battlefield and never re-runs the
    // LookupCached hash: a token-flooded OPPONENT board (Forbidden Orchard / Hunted Phantasm /
    // Varchild's) is skipped entirely instead of rescanned at each of the millions of nodes. This is
    // a SUPERSET of the per-node `is_src` structural test (ManaDork's CanTapNow check stays per-node),
    // and the battlefield is invariant during a payment, so it is byte-identical. thread_local buffer:
    // rebuilt at each top-level call, reused via the threaded pointer by that call's subtree (no nested
    // top-level backtrack exists within a subtree, so the buffer is never clobbered mid-iteration).
    // Built BEFORE the failure memo because the memo's fit test is `cands.size()`, not `n`.
    static thread_local std::vector<std::pair<int, const CardDefinition*>> s_src_cands_buf;
    if (top_level)
    {
        s_src_cands_buf.clear();
        const ManaGrant grant = LiveManaGrant(state, active);
        // BRIGHTCAP BADGER'S GRANT, with a CAP -- and the cap is the load-bearing half.
        //
        // The failure memo below switches off above 64 sources, and it is the guard against the
        // documented TapForCostBacktrackWorker blow-up (docs/design/tap-backtrack-blowup.md, a
        // 14-hour game). This deck already runs 22 lands + 27 Fungi and reaches 364 permanents in
        // rollouts, so admitting every granted Saproling would push essentially every mid-game
        // payment past 64 and turn the memo off exactly where it is most needed.
        //
        // The cap is LOSSLESS, for two reasons that must both hold:
        //   * a payment taps at most cost.ManaValue() sources, so admitting more granted tokens
        //     than that cannot change which costs are payable; and
        //   * granted SAPROLINGS are interchangeable -- identical 1/1 vanilla token bodies, no
        //     counters, all sharing one synthetic definition pointer, and the sick ones are already
        //     filtered by GrantedBodyCanTap. Any k of them pay the same costs as any other k.
        // Granted FUNGI are NOT capped: they are real cards with their own definitions and their
        // own other abilities, so tapping Utopia Mycon is not interchangeable with tapping a
        // Thallid. Admission is by ascending battlefield index so the DFS's prefix rule still holds.
        //
        // This is the payment-layer analogue of the adopted sac-outlet count pool: one axis over
        // identical outlets instead of a powerset over them.
        //
        // ...and "any k of them" holds only for tokens this solve may TAP. A RESERVED token (the caller's
        // hold mask -- the whole-turn prepay's hold ladder, an attacker hold) is refused by the DFS below,
        // so admitting it spent a cap slot on a source that can never pay and left an eligible token past
        // the cap: Fungus s30065330 T4 {Utopia Mycon + Brightcap Badger + the Burst's last fade activation}
        // (cost 5): the doomed-first rung held the two lasting 1/1s and offered the five doomed Burst
        // tokens, the cap admitted the held 1/1 #1000 plus four doomed ones, the rung read "unpayable",
        // and the next rung paid with a Forest -- so the fifth doomed token died untapped and the line's
        // later cast tapped the lasting 1/1 (DOMINATED-CREATURE). Skipping reserved tokens BEFORE the
        // count (the DFS's own test, below) restores the cap's losslessness under any hold.
        // MTG_GRANT_CAP_SKIP_RESERVED=0 restores the old count.
        static const bool s_cap_skip_reserved_env = EnvOn("MTG_GRANT_CAP_SKIP_RESERVED", true);
        const bool s_cap_skip_reserved = heurarm::Flag(heurarm::GRANT_CAP_SKIP_RESERVED, s_cap_skip_reserved_env);
        const int granted_cap = std::max(1, cost.ManaValue());
        int granted_taken = 0;
        // Coin Flip can make far more identical, free
        // Tavern Treasures than one payment can spend. Above 64 mana sources
        // the failure memo turns off, and the payer revisits their equivalent
        // subsets. A cost of C can sacrifice at most C one-mana Treasures;
        // every later plain copy can replace an unused earlier copy. Keep a
        // pinned sacrifice victim separately so its exact identity survives.
        // DEFAULT ON; =0 restores the uncapped source list for A/B.
        static const bool s_coin_treasure_cap = EnvOn("MTG_COIN_TREASURE_SRC_CAP", true);
        const bool coin_treasure_cap = s_coin_treasure_cap
            && std::strcmp(ResolveProvider(state).Name(), "CoinFlip") == 0;
        // ...AND THE OLD ONES (MTG_COIN_TREASURE_CAP_OLD, DEFAULT ON, sound; =0 -> the fresh-only cap). The cap
        // used to admit only fresh_hold_exempt Treasures, and the untap step clears that bit, so every Tavern
        // Treasure kept past its turn escaped it. 2026-12-10, seed 920184 gi 184: 300 carried-over Treasures
        // put ~310 sources in this list, the memo switched off, the DFS recursed one 15 KB frame per Treasure
        // and overflowed the 8 MB worker stack (and the same game, once that was fixed, took 1043 s on payment).
        // A plain Treasure from an earlier turn is interchangeable with every other one (no entered_this_turn,
        // spendable, same mana), so it is capped as its OWN class at the same C. The two classes stay separate
        // because a this-turn Treasure carries entered_this_turn and the board after the payment can tell them apart.
        static const bool s_coin_treasure_cap_old = EnvOn("MTG_COIN_TREASURE_CAP_OLD", true);
        int coin_treasures_taken = 0;
        int coin_old_treasures_taken = 0;
        const int coin_treasure_cap_n = std::max(1, cost.ManaValue());
        for (int i = 0; i < n; ++i)
        {
            const Permanent& p = state.battlefield[i];
            if (p.controller_index != active) { continue; }
            const CardDefinition* d = p.def_absent
                                    ? nullptr
                                    : CardDatabase::Instance().LookupCached(p.card);
            if (!d)
            {
                if (!GrantReaches(grant, p) || !GrantedBodyCanTap(grant, p, state.battlefield)) { continue; }
                if (s_cap_skip_reserved && (reserved_mask & (1ull << (i & 63)))) { continue; }
                if (granted_taken >= granted_cap) { continue; }
                ++granted_taken;
                s_src_cands_buf.push_back({ i, &GrantFaceFor(grant, p) });
                continue;
            }
            if (d->tmpl == CardTemplate::BasicLand || d->tmpl == CardTemplate::ManaDork
                || d->params.mana_rock || IsPaySacSource(*d))   // §2a
            {
                if (coin_treasure_cap && IsPaySacSource(*d) && p.is_token
                    && p.card.m_name == "Treasure Token"
                    && (p.fresh_hold_exempt || (s_coin_treasure_cap_old && !p.entered_this_turn))
                    && !p.tapped && !p.pay_sac_eaten && p.counters.empty()
                    && p.aura_attached_to == 0 && p.equipped_to == 0
                    && p.card.m_number != g_pay_sac_victim
                    && !(reserved_mask & (1ull << (i & 63)))
                    && PaySacSpendableNow(state, p, *d))
                {
                    int& taken = p.entered_this_turn ? coin_treasures_taken : coin_old_treasures_taken;
                    if (taken >= coin_treasure_cap_n) { continue; }
                    ++taken;
                }
                s_src_cands_buf.push_back({ i, d });
            }
            else if (GrantDefinedPayOn()
                     ? (GrantReaches(grant, p) && GrantedBodyCanTap(grant, p, state.battlefield))
                     : (EquipGrantReaches(grant, p) && GrantedBodyCanTap(grant, p, state.battlefield)))
            {
                // A REAL creature card with no mana ability of its own that a grant reaches: Paradise
                // Mantle's host (the any-colour face), or a Fungus / Saproling CARD under Brightcap
                // Badger (Thallid, Sporecrown Thallid, Shroofus Sproutsire, Utopia Mycon -- the grant's
                // second population, see ManaDefOf). Uncapped -- these are distinct cards, not
                // interchangeable tokens. Lockstep with ManaCacheKey below and with the greedy payer
                // (ManaPayment.cpp), which has always tapped them.
                s_src_cands_buf.push_back({ i, &GrantFaceFor(grant, p) });
            }
        }
        src_cands = &s_src_cands_buf;
        // Arm the interior feasibility cut (below) for this payment: a filter on the board, fresh count.
        t_bt_nodes = 0;
        t_bt_acf_board = false;
        for (const auto& sc : s_src_cands_buf)
        { if (sc.second->params.any_color_filter) { t_bt_acf_board = true; break; } }
        if (island_type_effect) { t_bt_acf_board = false; }
    }

    // Does the memo's 64-bit tapped-set bitmask fit? It indexes SOURCES (by position in the list
    // just built), so the source count is the bound. MTG_TAP_MEMO_BF_GATE=1 restores the old
    // board-size test for a one-binary A/B; see TapMemoBattlefieldGate() for the measurement.
    const bool memo_fits = top_level
        && (TapMemoBattlefieldGate() ? (n <= 64) : (s_src_cands_buf.size() <= 64));
    if (tapstats::Enabled())
    {
        tapstats::g_nodes.fetch_add(1, std::memory_order_relaxed);   // every recursion node
        if (top_level)
        {
            tapstats::g_backtrack_entries.fetch_add(1, std::memory_order_relaxed);
            if (!memo_fits) { tapstats::g_top_memo_off.fetch_add(1, std::memory_order_relaxed); }
            std::uint64_t prev = tapstats::g_max_n.load(std::memory_order_relaxed);
            while (static_cast<std::uint64_t>(n) > prev &&
                   !tapstats::g_max_n.compare_exchange_weak(prev, static_cast<std::uint64_t>(n),
                                                            std::memory_order_relaxed)) {}
            const std::uint64_t ns = static_cast<std::uint64_t>(s_src_cands_buf.size());
            std::uint64_t sprev = tapstats::g_max_src.load(std::memory_order_relaxed);
            while (ns > sprev && !tapstats::g_max_src.compare_exchange_weak(
                                     sprev, ns, std::memory_order_relaxed)) {}
        }
    }
    // Reuse the failure-memo's bucket allocation across the (hundreds of thousands of) top-level calls
    // instead of constructing/destructing a fresh unordered_set each time. clear() retains the bucket
    // array (libstdc++), so after warm-up there is no per-call bucket alloc/free and no rehash growth --
    // which the profile showed as a real slice (operator new/delete + _M_rehash) on a token-heavy deck
    // where the greedy strands ~400k times per rollout. Byte-identical: each top-level call sees an
    // empty memo and inserts exactly the same proven-failure keys, so every prune is unchanged. Safe as
    // thread_local (each gen worker has its own) because no nested top-level backtrack runs in a subtree.
    static thread_local TapBacktrackMemo s_memo_tl;
    if (memo_fits)
    {
        // ...but clear() also MEMSETS that retained bucket array, unconditionally, and the array never
        // shrinks. So the reuse above has a second-order cost the original change did not anticipate:
        // one degenerate payment (a domain dork -- Bloom Tender / Faeburrow Elder -- on a fixing board
        // inflates this memo enormously) permanently enlarges the array, and every LATER payment on
        // that thread pays a full-array memset, however cheap that payment is. A thread that ever saw
        // one bad hand carries the tax for the rest of the run, which is why it shows up worse under
        // the 12-thread generator than single-threaded.
        //
        // Two bounded fixes, BOTH byte-identical: a top-level call's only requirement is that it sees
        // an EMPTY memo, and neither which keys get inserted nor which proven failures get pruned can
        // depend on HOW the buckets were emptied (or on how many buckets there are -- the memo is
        // keyed by the full pair, never by bucket index, so there is no collision path either).
        //   * nothing was inserted  -> the array is already all-zero: skip the memset entirely.
        //   * the array outgrew the cap -> swap in a fresh, small table: one bounded allocation
        //     instead of an unbounded clear. A later degenerate hand simply re-grows it.
        // Kept as TWO independent levers, because they are not the same bet:
        //   MTG_TAP_MEMO_SKIP_EMPTY -- if this call's predecessor inserted nothing, the bucket array is
        //     already all-zero, so the memset is pure waste. No trade-off at all: strictly less work,
        //     and (measured on fc_d3) 26.7% of top-level calls are in exactly this state.
        //   MTG_TAP_MEMO_CAP -- past the cap, swap in a fresh small table rather than memset a huge one.
        //     This DOES trade: cheap payments stop paying for the big array, but a thread doing repeated
        //     degenerate payments must re-grow (rehash) each time instead of reusing the wide table. On
        //     a deck whose tail is degenerate payments that could cost more than it saves, so it is
        //     measured on its own rather than bundled into the free half.
        static const bool s_memo_skip_empty = EnvOn("MTG_TAP_MEMO_SKIP_EMPTY", true);
        static const bool s_memo_cap        = EnvOn("MTG_TAP_MEMO_CAP", true);
        const bool memo_was_empty = s_memo_tl.empty();
        if (tapstats::Enabled())
        {
            (memo_was_empty ? tapstats::g_memo_clear_empty : tapstats::g_memo_clear_full)
                .fetch_add(1, std::memory_order_relaxed);
        }
        // 1024 buckets = an 8 KB memset, about where clearing stops being cheap.
        constexpr std::size_t kMemoBucketCap = 1024;
        if (s_memo_cap && s_memo_tl.bucket_count() > kMemoBucketCap)
        {
            TapBacktrackMemo fresh;
            s_memo_tl.swap(fresh);
            if (tapstats::Enabled()) { tapstats::g_memo_reset.fetch_add(1, std::memory_order_relaxed); }
        }
        else if (!s_memo_skip_empty || !memo_was_empty) { s_memo_tl.clear(); }
        if (tapstats::Enabled())
        {
            const std::uint64_t bc = static_cast<std::uint64_t>(s_memo_tl.bucket_count());
            std::uint64_t prev = tapstats::g_memo_max_buckets.load(std::memory_order_relaxed);
            while (bc > prev && !tapstats::g_memo_max_buckets.compare_exchange_weak(
                                    prev, bc, std::memory_order_relaxed)) {}
        }
        fail_memo = &s_memo_tl;
    }

    // Cached flow-oracle verdict: with MTG_FLOW_ORDER the oracle runs early (to permute the source
    // list) and the prune block below reuses the answer instead of solving the same max-flow twice.
    bool flow_done = false, flow_infeasible = false, flow_bailed = false;
    if (top_level)
    {
        // FLOW-GUIDED TAP ORDER (MTG_FLOW_ORDER). Run the oracle HERE, once, while the candidate
        // list is still ours to permute, and put the sources its max-flow actually used at the
        // front -- stably, so the existing battlefield order survives within each group. The
        // backtracker then tries the assignment the flow already proved sufficient before anything
        // else, instead of rediscovering it by search (71.3 nodes per successful payment on
        // FiveColour, for an answer averaging 4.5 sources).
        //
        // Ordering here rather than later is deliberate: the identical-sibling dup-collapse chain
        // below is built OVER this list and its correctness argument is "an earlier chain member was
        // reached by this node's loop before ci", so the permutation must happen before the chain is
        // built, never after. The verdict is cached into flow_* and reused by the prune block further
        // down, so enabling this costs no extra max-flow.
        g_flow_order_live = false;
        if (!island_type_effect && fail_memo && FlowPruneEnabled() && FlowOrderEnabled())
        {
            flow_done = true;
            flow_infeasible = TapFlowInfeasible(state, cost, for_creature, floating, rp_colors,
                                                reserved_mask, s_src_cands_buf,
                                                tapstats::Enabled() ? &flow_bailed : nullptr);
            if (!flow_infeasible && g_flow_src_valid && g_flow_src_mask != 0)
            {
                g_flow_order_live = true;   // the hint is live for this whole payment subtree
                std::stable_partition(s_src_cands_buf.begin(), s_src_cands_buf.end(),
                    [](const std::pair<int, const CardDefinition*>& c)
                    { return c.first >= 0 && c.first < 64
                          && ((g_flow_src_mask >> c.first) & 1ull) != 0; });
            }
        }
    }
    // SPARE THE BODY (see TapSpareCreaturesEnabled). Sort mana creatures to the BACK of the
    // candidate list so the first solution this DFS finds spends the lands and reaches for a
    // creature only when the payment needs one. Stable, so battlefield order survives within each
    // group. Placed here for the same reason the flow permutation is: the identical-sibling
    // dup-collapse chain below is built OVER this list and its correctness argument is "an earlier
    // chain member was reached by this node's loop before ci", so any permutation must precede the
    // chain build, never follow it. Skipped while the flow hint is live -- that permutation is the
    // whole point of MTG_FLOW_ORDER and this one would undo it.
    if (top_level && !g_flow_order_live && s_src_cands_buf.size() > 1 && TapSpareCreaturesEnabled()
        && g_scripted_tapmode != 1)   // 1 == the searched "spend the dorks" branch (TapReserve)
    {
        auto first_body = std::stable_partition(s_src_cands_buf.begin(), s_src_cands_buf.end(),
            [](const std::pair<int, const CardDefinition*>& c)
            { return c.second->tmpl != CardTemplate::ManaDork; });
        // MTG_TAP_SCALED_LAST (A/B lever, default OFF): within the dork block, spend the SMALLEST
        // producer first -- plain 1-yield dorks, then scaled dorks ascending, biggest engine last.
        // The USER's ruling (2026-08-21, replacing a rejected big-first experiment): "playing more
        // elves increases the mana, so you want to ... tap them last." Operationally: whatever is
        // untapped AFTER the batch payment funds the trailing work (Call activations, the tutor-
        // loop continuation, next pass), and by then the turn's elves have landed -- an untapped
        // Priest is worth its grown yield where an untapped Llanowar is worth 1, so the engine is
        // the LAST thing a payment should reach for. Deterministic ascending-yield replaces the
        // battlefield-slot-order walk (which tapped whatever happened to sit first). The over-tap
        // this ordering still commits on margin-1 attack turns (tapping small dorks AND the scaler
        // the payment ends on) is what MTG_TAP_TRIM releases afterwards -- the pair, not this sort
        // alone, is the measured unit.
        static const bool s_scaled_last = EnvOn("MTG_TAP_SCALED_LAST");
        if (s_scaled_last)
        {
            auto dorks_begin = std::partition_point(s_src_cands_buf.begin(), s_src_cands_buf.end(),
                [](const std::pair<int, const CardDefinition*>& c)
                { return c.second->tmpl != CardTemplate::ManaDork; });
            std::stable_sort(dorks_begin, s_src_cands_buf.end(),
                [&state](const std::pair<int, const CardDefinition*>& a,
                         const std::pair<int, const CardDefinition*>& b)
            {
                auto yield = [&state](const std::pair<int, const CardDefinition*>& c) -> int
                {
                    if (IsScaledManaDork(*c.second))
                    {
                        const int ctl = (c.first >= 0
                                         && c.first < static_cast<int>(state.battlefield.size()))
                                      ? state.battlefield[c.first].controller_index
                                      : state.active_player_index;
                        return ScaledDorkCount(state, ctl, *c.second);
                    }
                    return 1;
                };
                return yield(a) < yield(b);
            });
        }
        // ...and WITHIN the body group, reach for the CHEAPEST body first (see
        // TapPowerOrderEnabled). Battlefield order alone makes the burned body a function of which
        // dork entered first, so a pumped attacker is spent in preference to an identical untouched
        // one. Stable, so battlefield order still breaks power ties (the historical pick).
        if (TapPowerOrderEnabled() && first_body != s_src_cands_buf.end())
        {
            const int bfn = static_cast<int>(state.battlefield.size());
            std::stable_sort(first_body, s_src_cands_buf.end(),
                [&state, bfn](const std::pair<int, const CardDefinition*>& a,
                              const std::pair<int, const CardDefinition*>& b)
                {
                    const int pa = (a.first >= 0 && a.first < bfn)
                                 ? state.battlefield[a.first].EffectivePower() : 0;
                    const int pb = (b.first >= 0 && b.first < bfn)
                                 ? state.battlefield[b.first].EffectivePower() : 0;
                    return pa < pb;
                });
        }
        // PUMP-TARGET LAST (g_tap_keep_last_card -- MTG_PUMP_TARGET_HOLD's core-side half): within
        // the body group, the projected pump target is the very LAST source a payment should reach
        // for -- it is the creature the plan's trick lands on, so burning it for a pip any other
        // body covers wastes the trick. Stable partition AFTER the yield/power sorts so it sits at
        // the back whatever they decided. 0 (lever off / no pump in plan) = untouched order.
        if (g_tap_keep_last_card != 0 && first_body != s_src_cands_buf.end())
        {
            const int bfn = static_cast<int>(state.battlefield.size());
            std::stable_partition(first_body, s_src_cands_buf.end(),
                [&state, bfn](const std::pair<int, const CardDefinition*>& c)
                {
                    return !(c.first >= 0 && c.first < bfn
                             && state.battlefield[c.first].card.m_number == g_tap_keep_last_card);
                });
        }
    }
    // PREVENT DAMAGE, pain-aware payment in its HARMFUL mode (a live cap, damage to be minimised):
    // try the sources in ascending PAIN order -- a source with a painless mode (a pain-0 land, a
    // painland's {C}) first -- so the first assignment the DFS finds under the cap is found early,
    // instead of after exhausting the painful branches the cap then prunes. Stable (the orders
    // above survive within a class) and, like them, placed before the dup-collapse chain is built
    // over this list. A live cap exists only on an armed board: every other deck is untouched.
    if (top_level && dmgev::t_pay_cap.live && !dmgev::t_pay_cap.pain_first
        && dmgev::t_pay_cap.cap < dmgev::kNoCap && s_src_cands_buf.size() > 1)
    {
        auto pain_class = [](const CardDefinition* d) -> int
        {
            const int p = d->params.tap_self_damage;
            if (p <= 0) { return 0; }
            bool has_c = false;
            for (Color c : d->params.produces) { if (c == Color::Colorless) { has_c = true; break; } }
            return (has_c && !d->params.tap_self_damage_any_mode) ? 1 : 1 + p;
        };
        std::stable_sort(s_src_cands_buf.begin(), s_src_cands_buf.end(),
            [&](const std::pair<int, const CardDefinition*>& a,
                const std::pair<int, const CardDefinition*>& b)
            { return pain_class(a.second) < pain_class(b.second); });
    }
    // PAY-SAC SOURCES LAST (see BtPaySacColoursOn). A Treasure is consumed by its tap, so the first
    // payment the DFS finds should crack one only when the reusable sources cannot cover the cost --
    // the greedy payer's own rank for it. Now that a Treasure can pay a coloured pip, leaving it in
    // battlefield order would let the DFS sacrifice Treasures in front of untapped lands. Stable, an
    // order only (every source is still tried), and placed before the dup-collapse chain is built.
    if (top_level && BtPaySacColoursOn() && s_src_cands_buf.size() > 1)
    {
        std::stable_partition(s_src_cands_buf.begin(), s_src_cands_buf.end(),
            [](const std::pair<int, const CardDefinition*>& c) { return !IsPaySacSource(*c.second); });
    }
    const std::vector<std::pair<int, const CardDefinition*>>& cands = *src_cands;

    // Identical-source sibling collapse. On a fanned-out board (a dozen Treasures from copied Gold
    // Rushes, a dork chain) the failure memo's per-permanent bitmask keys treat every same-named,
    // same-state source as distinct, so proving one unpayable cost walks C(k,j) masks per tapped
    // count -- the 14-hour TapForCostBacktrackWorker blow-up (docs/design/tap-backtrack-blowup.md).
    // But two sources with the same CardDefinition and the same payment-relevant permanent state
    // (counters, storage battery + hold flag; tap-eligibility folded into the chain below) have
    // ISOMORPHIC subtrees: tapping either yields states differing only in WHICH index bears the
    // tapped flag, and nothing in a payment reads that index except the (perf-only) memo mask. So at
    // any node, once the first such source has been explored and failed, its identical siblings must
    // fail identically -- skip them. This collapses the reachable tapped-set space from 2^k toward
    // (count+1) per identical class, byte-identically, by the colour-collapse argument above: only
    // subtrees isomorphic to PROVEN FAILURES are skipped (and failures restore all state), so the
    // first payment found -- and the exact sources it leaves tapped -- is unchanged.
    //
    // s_dup_of_buf[ci] chains candidate ci to the nearest EARLIER chain-eligible identical candidate
    // (-1 = none). At a node, a chain member that is currently UNTAPPED was reached by this node's
    // loop before ci (same order, and failed branches restore state between iterations), passed the
    // same def-and-sig-determined filters, and so was explored (or itself dup-skipped, which by
    // induction chains to an explored one) and FAILED -> skip ci. A member currently tapped is on
    // the DFS path (tapped by an ancestor, not explorable at THIS node) -> walk past it. Chain
    // eligibility (untapped at entry, unreserved, dork can tap) is computed ONCE here: CanTapNow is
    // invariant during a payment (haste grants never read `tapped`, no permanent enters or leaves),
    // and a source tapped at entry stays tapped throughout. MTG_NO_TAP_DUP_COLLAPSE=1 disables it
    // (standing A/B lever on one binary; output must be byte-identical either way).
    // PREVENT DAMAGE: per-candidate data for the harmful-mode DAMAGE B&B below (built at the top
    // level over the final candidate order, like the chain; only while a damage cap is live).
    struct PdCand { int painless_y = 0; std::uint8_t painless_cols = 0; int y = 0; bool land = false; };
    static thread_local std::vector<PdCand> s_pd_cand_buf;
    static thread_local double s_pd_min_ratio = 1e9;
    const bool pd_bnb = dmgev::t_pay_cap.live && !dmgev::t_pay_cap.pain_first
                        && dmgev::t_pay_cap.cap < dmgev::kNoCap;
    if (top_level && pd_bnb)
    {
        s_pd_cand_buf.assign(cands.size(), PdCand{});
        s_pd_min_ratio = 1e9;
        for (std::size_t cq = 0; cq < cands.size(); ++cq)
        {
            const Permanent& pq = state.battlefield[cands[cq].first];
            const CardDefinition& dq = *cands[cq].second;
            PdCand& pc = s_pd_cand_buf[cq];
            pc.y    = source_max_net(pq, dq);
            pc.land = pq.card.IsLand();
            const std::vector<Color>& prod = EffectiveProducesFor(state, active, dq, &pq);
            bool has_c = false;
            for (Color c : prod) { if (c == Color::Colorless) { has_c = true; break; } }
            const int pain = dq.params.tap_self_damage;
            if (pain <= 0 || (has_c && !dq.params.tap_self_damage_any_mode)) { pc.painless_y = pc.y; }
            if (pain <= 0)
            {
                for (Color c : prod)
                { const int ci = static_cast<int>(c); if (ci >= 0 && ci < 5) { pc.painless_cols |= (1u << ci); } }
            }
            else if (pc.y > 0) { s_pd_min_ratio = std::min(s_pd_min_ratio, static_cast<double>(pain) / pc.y); }
        }
    }
    static thread_local std::vector<int> s_dup_of_buf;
    if (top_level)
    {
        static const bool s_no_dup_collapse = EnvOn("MTG_NO_TAP_DUP_COLLAPSE");
        const std::size_t nc = cands.size();
        s_dup_of_buf.assign(nc, -1);
        if (!s_no_dup_collapse)
        {
            auto counters_equal = [](const CounterList& a, const CounterList& b)
            {
                if (a.size() != b.size()) { return false; }
                for (std::size_t k = 0; k < a.size(); ++k)
                { if (a[k].type != b[k].type || a[k].count != b[k].count) { return false; } }
                return true;
            };
            auto chain_eligible = [&](const std::pair<int, const CardDefinition*>& c) -> bool
            {
                const Permanent& p = state.battlefield[c.first];
                if (p.tapped) { return false; }                        // tapped at entry: never explorable
                if (reserved_mask & (1ull << c.first)) { return false; }
                if (c.second->tmpl == CardTemplate::ManaDork && !CanTapNow(p, state.battlefield))
                { return false; }
                return true;
            };
            for (std::size_t ci = 1; ci < nc; ++ci)
            {
                const Permanent& pa = state.battlefield[cands[ci].first];
                for (std::size_t cj = ci; cj-- > 0; )
                {
                    if (cands[cj].second != cands[ci].second || !chain_eligible(cands[cj]))
                    { continue; }
                    const Permanent& pb = state.battlefield[cands[cj].first];
                    if (pb.storage_counters != pa.storage_counters
                        || pb.storage_hold_this_turn != pa.storage_hold_this_turn
                        || !counters_equal(pb.counters, pa.counters)) { continue; }
                    s_dup_of_buf[ci] = static_cast<int>(cj);
                    break;
                }
            }
        }
    }

    // PER-COLOUR CAPACITY for the interior gate (see TapColorGateEnabled). Built at the top level
    // over the FINAL candidate order -- after the flow/spare-body permutations and beside the
    // dup-collapse chain, for the same reason that one is built here: index `ci` must mean the same
    // thing to this node's loop, to activate()'s decrement and to every deeper node. Thread-local
    // like s_dup_of_buf and read by the whole subtree through the same `cands` pointer; the running
    // totals travel as `colcap`, which activate() decrements by the tapped source's own share.
    static thread_local std::vector<std::pair<std::uint8_t, int>> s_colcap_src_buf;
    const bool colgate = TapColorGateEnabled() || TapColorProbeEnabled();
    int colcap_local[6] = { 0, 0, 0, 0, 0, 0 };
    if (colgate && top_level)
    {
        s_colcap_src_buf.assign(cands.size(), { 0, 0 });
        for (std::size_t cq = 0; cq < cands.size(); ++cq)
        {
            const Permanent& pc = state.battlefield[cands[cq].first];
            std::uint8_t m = 0; int a = 0;
            SourceColorCapLive(state, pc, *cands[cq].second, m, a, reserved_mask);
            s_colcap_src_buf[cq] = { m, a };
            // Already tapped or reserved -> contributes nothing to what is still extractable. Every
            // OTHER per-source filter the loop applies (RestrictedManaUsable, storage charge,
            // Deathrite fuel, Arbor Elf's Forest, a sick dork) is deliberately NOT applied: leaving
            // those sources in can only over-credit, which is the direction the bound must err in.
            if (pc.tapped) { continue; }
            if (reserved_mask & (1ull << cands[cq].first)) { continue; }
            for (int c = 0; c < 6; ++c)
            { if (m & (1u << c)) { colcap_local[c] += a; } }
        }
        colcap = colcap_local;
    }

    TapBacktrackMemoKey key{};
    if (fail_memo)
    {
        // key.first = the active player's tapped-source bitmask. Computed ONCE by scanning at the
        // top-level call, then maintained incrementally as `tapped_mask` threaded through the
        // recursion (each activate() ORs in the bit of the source it taps) -- so deeper nodes skip
        // the O(n) battlefield rescan that used to run per node. Byte-identical: the top-level scan
        // captures the same already-tapped permanents, and the recursion only ever taps active-player
        // sources by index, so the running mask equals what the per-node scan would have produced.
        //
        // INDEXED BY POSITION IN `cands`, not by battlefield index (2026-08-16). Why that is also
        // byte-identical: within one top-level call the mask is ONLY ever compared for equality
        // (fail_memo->count / insert), and every node's mask is
        //     {entry-tapped set}  U  {sources tapped by this node's ancestors}
        // where the first term is a constant of the call. An ancestor-tapped source was untapped at
        // entry (the loop skips tapped ones), so the two terms are disjoint under both indexings and
        // two nodes collide iff their ancestor-tapped SOURCE SETS are equal. Position-in-`cands` is a
        // bijection onto those sources, so exactly the same nodes collide and exactly the same proven
        // failures are pruned. The old mask additionally set bits for the active player's tapped
        // NON-source permanents; nothing enters or leaves the battlefield during a payment and the
        // recursion only taps sources, so those bits were constant within a call and dropping them
        // changes no comparison. What it buys: a board's Treasures, creatures and opposing permanents
        // no longer consume key space, so a 33-source board keeps its memo at any board size.
        if (top_level)
        {
            if (TapMemoBattlefieldGate())
            {
                for (int i = 0; i < n; ++i)
                {
                    if (state.battlefield[i].controller_index == active && state.battlefield[i].tapped)
                    { tapped_mask |= (1ull << i); }
                }
            }
            else
            {
                for (std::size_t cq = 0; cq < cands.size(); ++cq)
                {
                    if (state.battlefield[cands[cq].first].tapped)
                    { tapped_mask |= (1ull << (cq & 63)); }
                }
            }
        }
        key.first = tapped_mask;
        auto cl = [](int v) -> std::uint64_t
        { return static_cast<std::uint64_t>(v < 0 ? 0 : (v > 255 ? 255 : v)); };
        key.second = cl(floating.white) | (cl(floating.blue) << 8) | (cl(floating.black) << 16)
                   | (cl(floating.red) << 24) | (cl(floating.green) << 32)
                   | (cl(floating.colorless) << 40) | (cl(floating.wild) << 48);
        // PREVENT DAMAGE: under a damage cap the same (tapped set, float) can be reached with
        // different pain spent (a painland's coloured vs {C} mode), and only the one with less
        // pain spent may still have room -- so the damage room is part of the state. Bits 56-63
        // are free; 0 whenever no cap is live (every unarmed board), so those keys are unchanged.
        if (dmgev::t_pay_cap.live && dmgev::t_pay_cap.cap < dmgev::kNoCap)
        { key.second |= (dmgev::PaymentCapKey(state, active, &dmgev::t_bt_dmg) & 0xFFull) << 56; }
        // A lock sacrificed during this request changes later pain/life-cost
        // eligibility. Keep the latch after it leaves; the same mask/pool may
        // have arrived through a different actual life and pending-event history.
        if (life_history_sensitive)
        { key.payment_state = TurnSolver::MidTurnStateKeyOfPayment(state); }
        if (fail_memo->count(key)) { return false; }
    }

    // PREVENT DAMAGE harmful-mode DAMAGE B&B (lossless): the damage still to come is at least what
    // the untapped PAINLESS capacity cannot cover -- total, and per coloured pip -- times the least
    // pain per damaging mana, plus a Manabarbs hit per land still to be tapped. Over the cap from
    // here -> no assignment below this node fits: prune (and memo it, like the gates above). The
    // same floor PaymentDamageLowerBound applies to a whole payment, re-read per node.
    if (pd_bnb && !s_pd_cand_buf.empty())
    {
        const int need = cost.ManaValue() - floating.Total();
        if (need > 0)
        {
            int pl = 0, nl_y = 0, max_land_y = 0, pcol[5] = { 0, 0, 0, 0, 0 };
            for (std::size_t cq = 0; cq < cands.size() && cq < s_pd_cand_buf.size(); ++cq)
            {
                const int bi = cands[cq].first;
                if (state.battlefield[bi].tapped || (reserved_mask & (1ull << (bi & 63)))) { continue; }
                const PdCand& pc = s_pd_cand_buf[cq];
                pl += pc.painless_y;
                for (int c = 0; c < 5; ++c) { if (pc.painless_cols & (1u << c)) { pcol[c] += pc.y; } }
                if (pc.land) { max_land_y = std::max(max_land_y, pc.y); } else { nl_y += pc.y; }
            }
            int forced = need - pl;
            if (cost.hybrid_count == 0)
            {
                const int dem[5] = { cost.white, cost.blue, cost.black, cost.red, cost.green };
                const int fl[5]  = { floating.white, floating.blue, floating.black, floating.red, floating.green };
                for (int c = 0; c < 5; ++c) { forced = std::max(forced, dem[c] - fl[c] - floating.wild - pcol[c]); }
            }
            int more = 0;
            if (forced > 0 && s_pd_min_ratio < 1e8)
            { more += static_cast<int>(std::ceil(forced * s_pd_min_ratio - 1e-9)); }
            if (dmgev::t_pay_cap.barbs && dmgev::t_pay_cap.barb_total > 0 && max_land_y > 0)
            {
                const int land_need = need - nl_y;
                if (land_need > 0)
                { more += ((land_need + max_land_y - 1) / max_land_y) * dmgev::t_pay_cap.barb_total; }
            }
            if (more > 0 && dmgev::t_bt_dmg + more > dmgev::t_pay_cap.cap)
            {
                if (fail_memo) { fail_memo->insert(key); }
                return false;
            }
        }
    }

    // Branch-and-bound TOTAL-mana gate (lossless). `untapped_max` is an UPPER bound on the total
    // mana still extractable from the active player's untapped sources (SourceMaxNet summed).
    // Computed ONCE at the top-level call and threaded down -- activate() subtracts the tapped
    // source's bound, so every node's check is O(1). If floating + untapped_max cannot cover the
    // cost's total pips, NO tap ordering from here pays it, so prune the whole subtree now instead
    // of exploring it to prove failure. This targets the combo-turn tail directly: big-{X} probes
    // fail on TOTAL mana and otherwise walk the entire tree (why the fail-memo exists). Byte-
    // identical: an over-count only loosens the bound, so a payable cost is never pruned; on reject
    // we record the failure (like the loop's fall-through) so revisits short-circuit too.
    if (MaxManaGateEnabled())
    {
        // Top-level: sum the board's remaining max output once. The loop is UntappedManaUpperBound
        // in SpellEffects.h -- same source filter, same per-source bound -- shared with the
        // payment-entry fail-fast so the two can never disagree about what is provably unpayable.
        if (untapped_max < 0)
        { untapped_max = UntappedManaUpperBound(state, for_creature, reserved_mask); }
        if (floating.Total() + untapped_max < cost.ManaValue())
        {
            if (fail_memo) { fail_memo->insert(key); }
            return false;
        }
    }

    // ...and the COLOUR half of the same gate. The bound above asks "is there enough mana left"; this
    // asks "is there enough of the RIGHT mana left", which is the question a colour-constrained board
    // fails. Lossless by construction: SourceColorCapLive over-counts supply and MonoColorDemand
    // under-counts demand (hybrid/Phyrexian pips carry an alternative and are dropped), and `wild` is
    // credited against every colour, so a subtree that could have paid is never cut. Recording the
    // prune in the fail memo matches the B&B gate directly above -- a revisit of this exact
    // (tapped-set, floating) state is provably dead for the same reason.
    if (colgate && colcap != nullptr)
    {
        int need[6];
        MonoColorDemand(cost, need);
        const int fl[6] = { floating.white, floating.blue, floating.black,
                            floating.red,   floating.green, floating.colorless };
        bool dead = false;
        for (int c = 0; c < 6; ++c)
        {
            if (need[c] <= 0) { continue; }
            if (fl[c] + floating.wild + colcap[c] < need[c]) { dead = true; break; }
        }
        if (dead)
        {
            if (TapColorGateEnabled())
            {
                if (tapstats::Enabled())
                { tapstats::g_colgate_prune.fetch_add(1, std::memory_order_relaxed); }
                if (fail_memo) { fail_memo->insert(key); }
                return false;
            }
            if (tapstats::Enabled())
            { tapstats::g_colgate_probe.fetch_add(1, std::memory_order_relaxed); }
        }
    }

    // Reflecting Pool's colour union is INVARIANT during a tap-backtrack (no land enters or leaves
    // while paying mana) and SHARED by all of the controller's Reflecting Pools. Compute it ONCE
    // per top-level call -- lazily, only when the first reflecting source is actually reached --
    // then thread the pointer through the recursion so it is never rescanned per node. Without this
    // it was an O(battlefield) rescan per RP per recursion node, ~9x on a Reality-Spasm combo turn
    // with two RPs in play (seed-7000 game 53). Every non-RP deck never hits the branch -> 0 cost.
    // We alias ReflectedColors' thread_local buffer DIRECTLY rather than copying it into a local
    // vector: nothing inside this recursion subtree calls ReflectedColors/EffectiveProduces again
    // (deeper nodes are guarded by rp_ready, and activate/CanPay touch no mana-colour scan), so the
    // buffer stays valid for the whole call -- and we save a heap vector alloc per top-level call
    // (the stl_vector alloc churn in the combo-turn callgrind).
    bool rp_ready = (rp_colors != nullptr);

    // Flow-prune oracle: prove this cost contention-infeasible up front so we return the same false
    // without walking the exponential tree to prove it (byte-identical -- see TapFlowInfeasible). Run
    // at EVERY top-level call: it examines all untapped sources fresh and does not depend on the
    // failure memo. A deep node's partial-tap state is still left to the memo + B&B gate.
    //
    // DECOUPLED FROM THE MEMO 2026-08-16. This used to read `top_level && fail_memo && ...`, and
    // `fail_memo` is only installed when `n <= 64` -- so the n>64 guard, whose stated purpose is that
    // the memo's 64-bit source bitmask will not fit, was ALSO switching off the infeasibility oracle,
    // on exactly the boards that need it most. Measured on Mirrorwing mulligan generation (see
    // docs/design/tap-backtrack-mixed-class-sighting.md): a fanned-out board reaches n=70-80, 99.9% of
    // top-level entries ran with no memo AND no oracle, and proving a cost UNPAYABLE cost 3,692 then
    // 12,644 nodes per entry -- against 1.6 nodes/entry wherever the oracle is live. The oracle needs
    // nothing from the memo; its single `insert` below is documented as harmless and is now guarded.
    // A/B hatch for the decoupling itself: MTG_FLOW_PRUNE_MEMO_GATED=1 restores the old
    // (memo-gated) behaviour from ONE binary, so the fix can be measured without two builds.
    static const bool s_memo_gated = EnvOn("MTG_FLOW_PRUNE_MEMO_GATED");
    if (top_level && !island_type_effect && (fail_memo || !s_memo_gated) && FlowPruneEnabled())
    {
        bool bailed = flow_bailed;
        const bool infeasible = flow_done
            ? flow_infeasible
            : TapFlowInfeasible(state, cost, for_creature, floating, rp_colors,
                                reserved_mask, cands, tapstats::Enabled() ? &bailed : nullptr);
        if (infeasible)
        {
            if (tapstats::Enabled()) { tapstats::g_flow_prune.fetch_add(1, std::memory_order_relaxed); }
            if (fail_memo) { fail_memo->insert(key); }   // consistency with the B&B gate's prune (harmless at top level)
            return false;
        }
        if (tapstats::Enabled() && bailed) { tapstats::g_flow_bail.fetch_add(1, std::memory_order_relaxed); }
    }
    // INTERIOR FEASIBILITY CUT (MTG_ACF_INTERIOR, default ON; =0 reverts). The oracle above runs at the
    // TOP of a payment only, so once the DFS is inside the tree it proves every dead partial tap set by
    // exhausting it. On a filter board that is the whole cost: the Galadriel deck spent ~1.8M nodes per
    // PAYABLE {12}{R}{R} Crackle, wandering subtrees whose floating pool / remaining sources could no
    // longer pay. The same oracle (gross model + the exact filter check) reads the CURRENT tapped flags
    // and floating pool, so it is a valid infeasibility proof at any node: cut and memo the subtree.
    // LOSSLESS AND BYTE-IDENTICAL: it only cuts subtrees that would have failed (failures restore all
    // state), so the first payment found -- and every source it leaves tapped -- is unchanged.
    // CHEAP WHERE IT DOES NOT HELP: armed only on a board holding an any_color_filter, only after this
    // payment has already walked kAcfInteriorAfter nodes, and never while the flow-order hint is live
    // (TapFlowInfeasible would overwrite the published assignment the recursion reads).
    else if (!top_level && t_bt_acf_board && !g_flow_order_live && FlowPruneEnabled()
             && AcfInteriorEnabled() && ++t_bt_nodes > kAcfInteriorAfter)
    {
        if (TapFlowInfeasible(state, cost, for_creature, floating, rp_colors, reserved_mask, cands))
        {
            if (tapstats::Enabled()) { tapstats::g_acf_interior_prune.fetch_add(1, std::memory_order_relaxed); }
            if (fail_memo) { fail_memo->insert(key); }
            return false;
        }
    }

    // Colour-branch collapse. A multi-colour source (Birds of Paradise: W/U/B/R/G) spawns one recursion
    // per producible colour. But the `cost` is INVARIANT for the whole backtrack, so a produced colour
    // the cost never demands as a coloured pip can only ever be spent as GENERIC -- and one generic
    // mana is interchangeable with any other for every downstream CanPay of this fixed cost. Tapping
    // Birds for W vs U vs B vs R therefore explores identical subtrees (same success/failure at every
    // node, same set of sources left tapped -- colour choice is not stored on the permanent, and the
    // drip/self-damage side effects are colour-independent); only the floating pool's colour
    // composition differs -- and the first solution found is unchanged (the representative is the FIRST
    // generic-only colour in produces order, and an interchangeable colour's subtree is isomorphic:
    // identical success/failure at every node and the same set of sources left tapped, so the total
    // mana produced is identical, only recoloured). We fold all generic-only colours of each source
    // into a single representative branch and skip the rest -- cutting the branching factor on
    // Birds+flexible-land boards (the gen hotspot: 5^k tap orderings collapse toward the colours the
    // cost actually needs). `special_mask` marks the colours the cost DOES demand (a mono pip, a {C}
    // pip, or either half of a hybrid pip); those keep their own branch. Colorless is always special (a
    // {C}-only source produces a single colour anyway, so nothing to collapse -- and it keeps {C}-pip
    // payment exact).
    //
    // GUARD (out_leftover == nullptr). The recoloured pool is observable only through the surfaced-pool
    // outputs, so collapse is byte-identical exactly when no caller inspects a produced colour:
    //   * out_leftover (ManaPayment): the over-produced remainder is FLOATED and later drained
    //     colour-sensitively (a subsequent cast's coloured pip), so a recolour could diverge -- UNSAFE.
    //     (This path also gets ~0 benefit: its per-cast costs rarely leave Birds' colours generic-only.)
    //   * out_full_pool (TurnSolver batch prepay): the caller reads ONLY produced.wild (== 0 check;
    //     collapse never adds wild) and produced.Total() (unchanged by recolour) -- it rebuilds the
    //     floating pool from `combined`'s pinned pips + wild=Total-pinned and DISCARDS produced's
    //     colours entirely (TurnSolver.cpp ~6221-6232). SAFE, and this path is the whole win.
    // So collapse is enabled whenever out_leftover is null (covers both-null and full-pool-only); any
    // future out_full_pool caller that reads a per-colour count must keep this contract.
    // MTG_NO_COLOR_COLLAPSE=1 makes the collapse inert, for a standing A/B on ONE binary (the repo
    // rule: never let an A/B straddle a build.sh). Byte-identical either way -- the arms differ in
    // work done, not in the payment found -- so a digest diff between them is a bug, not a result.
    static const bool s_no_collapse = EnvOn("MTG_NO_COLOR_COLLAPSE");
    const bool collapse_colors = (out_leftover == nullptr) && !s_no_collapse;
    unsigned special_mask = 0;
    if (collapse_colors)
    {
        if (cost.white > 0) { special_mask |= 1u << static_cast<int>(Color::White); }
        if (cost.blue  > 0) { special_mask |= 1u << static_cast<int>(Color::Blue); }
        if (cost.black > 0) { special_mask |= 1u << static_cast<int>(Color::Black); }
        if (cost.red   > 0) { special_mask |= 1u << static_cast<int>(Color::Red); }
        if (cost.green > 0) { special_mask |= 1u << static_cast<int>(Color::Green); }
        special_mask |= 1u << static_cast<int>(Color::Colorless);   // {C} pips need colourless mana
        for (int h = 0; h < cost.hybrid_count; ++h)
        {
            special_mask |= 1u << (cost.hybrid_pair[h] >> 4);
            special_mask |= 1u << (cost.hybrid_pair[h] & 0xF);
        }
    }

    // GENERIC-SURPLUS PRUNE (MTG_BT_GENERIC_SURPLUS, sound fold, DEFAULT ON; =0 restores the old DFS). Once the floating
    // pool's TOTAL already reaches the cost's mana value, every generic pip is covered (each coloured / hybrid / {C} pip
    // takes exactly one unit), so CanPay can only still fail on a COLOUR the pool is short of. A branch that adds a colour
    // the pool is NOT short of (the cost does not name it, or the pool already holds every pip of it) cannot turn that
    // failure into a success: it is a dead branch, and on a Treasure board it is a DEEP one. Coin Flip seed 920184 gi 184 (d3 b10, 2026-12-10): paying {3}{U}{R}{R} with 300
    // Treasures, the DFS took each Treasure's first (white) branch 294 levels deep -- floating W294 U4 R0 -- before any
    // red, and overflowed the 8 MB worker stack (SIGSEGV in this function); skipping only UNNAMED colours moved it to
    // blue (floating U297 for a {U}{R}{R} cost), hence the per-colour deficit test (BtColourStillHelps). Excluded, because extra generic CAN help them:
    // a TWOBRID pip ({2/B} paid as two generic) and a SNOW pip (a snow source's unit counts toward {S}).
    unsigned cost_hybrid_mask = 0;   // colours in a hybrid pip: a unit of one may free the other half, so never skipped
    for (int h = 0; h < cost.hybrid_count; ++h)
    {
        cost_hybrid_mask |= 1u << (cost.hybrid_pair[h] >> 4);
        cost_hybrid_mask |= 1u << (cost.hybrid_pair[h] & 0xF);
    }
    static const bool s_generic_surplus = EnvOn("MTG_BT_GENERIC_SURPLUS", true);
    bool generic_covered = s_generic_surplus && cost.twobrid_count == 0 && cost.snow_pips == 0
                        && floating.Total() >= cost.ManaValue();
    // NO TREASURE CRACKED FOR A COLOUR THE BILL CANNOT USE (MTG_BT_GENERIC_EXCESS, sound fold, DEFAULT ON; =0 the
    // total test alone). "Total >= MV" is a sufficient test for "every generic pip is covered", not the exact one: the
    // generic is covered once the units the coloured / {C} pips do NOT need number at least `generic`. The total test
    // waits until the pool ALSO holds every coloured pip's worth of units, so until then the DFS takes the colour
    // collapse's generic-only representative (White, for a Treasure) once per coloured pip still missing, and its first
    // success carries those units as surplus. Mirrorwing Dragon s7 gi6 T4 (USER viewer report, 2026-12-24): the
    // whole-turn prepay's joint {G}{G} (Oracle's Restoration + Fortifying Draught) on five Treasures cracked FOUR --
    // W, W, then G, G -- and the two white floated where nothing in hand could spend them. The prepay's give-back
    // (MTG_PREPAY_SHRINK) finds an over-tap by the permanents the solve left TAPPED, index for index against the
    // pre-solve board; a cracked Treasure has left the battlefield, so the give-back never saw these four.
    // Proof (a FLAT cost, no wild units): a pool X pays it iff X_c >= need_c for every colour c (WUBRG + {C}) and
    // sum_c max(0, X_c - need_c) >= generic; with the second clause already true, adding a unit of a colour c with
    // X_c >= need_c changes neither clause for any later X, so its subtree pays exactly when the subtree without it does.
    // Limited to (a) flat costs: a hybrid pip's unit is counted in one colour but may be paid by the other; (b) wild-free
    // pools: a wild unit may be the one a deficit needs; (c) boards with no untapped float consumer (below), which could
    // convert a surplus unit into a missing colour and so UN-cover the generic; (d) PAY-SAC sources. (d) is deliberate:
    // every colour of a Treasure is free, while another source's generic-only representative is often its CHEAP mode
    // (Aether Hub's {C} before its energy {U}, a painland's {C}), and the DFS reaching a second source for the colour
    // after taking that cheap mode -- then the give-back returning the first -- is how those preferences are realised
    // (test_vampires_payer "payer energy (backtracker)"). A land tapped for nothing is given back; a Treasure is not.
    static const bool s_generic_excess = EnvOn("MTG_BT_GENERIC_EXCESS", true);
    bool excess_covered = false;
    if (s_generic_surplus && s_generic_excess && !generic_covered && cost.IsFlat() && floating.wild == 0)
    {
        const int excess = std::max(0, floating.white - cost.white) + std::max(0, floating.blue - cost.blue)
                         + std::max(0, floating.black - cost.black) + std::max(0, floating.red - cost.red)
                         + std::max(0, floating.green - cost.green)
                         + std::max(0, floating.colorless - cost.colorless);
        excess_covered = excess >= cost.generic;
    }
    // FLOAT CONSUMERS. A source still untapped at this node that SPENDS floating mana (the ConsumeFloating sites in
    // this worker: filter, ramp filter, any-colour filter, untap burst, fed scaled land) can turn a unit of a colour
    // the cost does not name into the colour it lacks, so that unit is not surplus. 2026-12-10, Windows CI red:
    // Nykthos fed for {R} off two Forests -- once the first Forest floats {G} the total covers {R}'s MV 1, and the
    // second Forest's {G} (the other half of the {2} feed) was pruned (test_beasts_cards "Nykthos: the payer branches
    // every colour"; test_merfolk_turns "A replaced Three Tree City").
    //  * A fed SCALED land can net NEGATIVE ({2} in, devotion out), so "total >= MV" no longer proves the generic
    //    covered: the prune is off at any node where one is untapped.
    //  * Every other consumer nets >= 0 and eats ONE unit per activation, so one more unit of colour c can only
    //    matter while the pool's surplus of c (beyond the cost's c pips) is below the number of untapped consumers
    //    that accept c; at or above it, the floating surplus already feeds every one of them. The colour-specific
    //    feeds (a strict filter's own colours, an untap burst's feed colour) count only toward their colours, so
    //    Coin Flip's Cascade Bluffs keeps U/R one unit deeper and leaves the 300-Treasure W/B/G/C branches pruned.
    int bt_feed_any = 0;
    int bt_feed_col[6] = { 0, 0, 0, 0, 0, 0 };   // indexed by Color
    if (generic_covered || excess_covered)
    {
        for (const auto& cand : cands)
        {
            const int i = cand.first;
            if (state.battlefield[i].tapped || (reserved_mask & (1ull << i))) { continue; }
            const CardParams& cp = cand.second->params;
            if (IsScaledManaLand(*cand.second) && cp.mana_per_creature_feeder_generic > 0)
            { generic_covered = false; excess_covered = false; break; }
            if (cp.is_filter)
            {
                if (FilterFeedStrictOn())
                {
                    for (Color c : cp.produces) { ++bt_feed_col[static_cast<int>(c)]; }
                    if (floating.wild > 0) { ++bt_feed_any; }   // conservative: a wild unit may feed it
                }
                else { ++bt_feed_any; }
            }
            else if (cp.ramp_filter || cp.any_color_filter) { ++bt_feed_any; }
            if (cp.untap_creature_cost.has_value())
            {
                const std::optional<Color> feed = UntapBurstFeedColor(*cand.second);
                if (feed.has_value()) { ++bt_feed_col[static_cast<int>(*feed)]; } else { ++bt_feed_any; }
            }
        }
        if (excess_covered)   // (c) above: any untapped consumer stands the excess test down
        {
            int feeds = bt_feed_any;
            for (int fc : bt_feed_col) { feeds += fc; }
            if (feeds > 0) { excess_covered = false; }
        }
    }
    auto bt_colour_still_helps = [&](Color c) -> bool
    {
        if (BtColourStillHelps(cost, floating, c, cost_hybrid_mask)) { return true; }
        const int cap = bt_feed_any + bt_feed_col[static_cast<int>(c)];
        if (cap == 0) { return false; }
        int have = 0, need = 0;
        switch (c)
        {
            case Color::White:     have = floating.white;     need = cost.white;     break;
            case Color::Blue:      have = floating.blue;      need = cost.blue;      break;
            case Color::Black:     have = floating.black;     need = cost.black;     break;
            case Color::Red:       have = floating.red;       need = cost.red;       break;
            case Color::Green:     have = floating.green;     need = cost.green;     break;
            case Color::Colorless: have = floating.colorless; need = cost.colorless; break;
            default:               return true;
        }
        return have - need < cap;
    };

    for (std::size_t ci = 0; ci < cands.size(); ++ci)
    {
        const std::pair<int, const CardDefinition*>& cand = cands[ci];
        const int i = cand.first;
        if (state.battlefield[i].tapped) { continue; }
        if (reserved_mask & (1ull << i)) { continue; }   // reservation audit: this source is held (not tappable)
        const CardDefinition* def = cand.second;   // hoisted: controller==active filter + LookupCached done once
        // CR 305.7: an Islandized land loses its printed rules text, including all
        // alternate mana modes, restrictions and tap costs. Use a plain blue source
        // for this payment branch; its live attached Aura bonus remains on the permanent.
        // A unique_ptr, NOT std::optional<CardDefinition>: GCC zero-fills an empty optional's ~10.8 KB
        // payload at construction, and this runs once per battlefield permanent per pip on every
        // payment (perf, Hydras seed 8781 gi 1774: memset 14% of the game). Built only for an
        // Islandized land; byte-identical.
        std::unique_ptr<CardDefinition> island_def;
        if (LandTypeChangedToIsland(state, state.battlefield[i]))
        {
            island_def = std::make_unique<CardDefinition>(*def);
            island_def->params = CardParams{};
            island_def->params.produces = { Color::Blue };
            island_def->tmpl = CardTemplate::BasicLand;
            def = island_def.get();
        }
        const bool is_src = (def->tmpl == CardTemplate::BasicLand)
                         || (def->tmpl == CardTemplate::ManaDork && CanTapNow(state.battlefield[i], state.battlefield))
                         || def->params.mana_rock
                         || PaySacSpendableNow(state, state.battlefield[i], *def);   // §2a (fresh-hold aware, matching the payer)
        if (!is_src) { continue; }
        if (!RestrictedManaUsable(def->params, for_creature, 3)) { continue; }
        if (!StorageSourceLive(state.battlefield[i], *def)) { continue; }   // uncharged storage: no mana
        if (!dmgev::CanPayManaTapLife(state, active, *def)) { continue; }
        // Wild Pair B5: never pay with a tap that kills us on an own-death deck (dmgev::ManaTapKillsUs, a sound fold;
        // false at its first test elsewhere). Read per NODE at the running life -- activate() below applies each tap's
        // damage to `state` -- and identical siblings at one node see one life, so the dup chain's premise holds.
        if (dmgev::ManaTapKillsUs(state, active, *def)) { continue; }
        if (!GraveyardFuelLive(state, active, *def)) { continue; }   // Deathrite: no gy land = no mana
        if (!ManaSubtypeGateLive(state, active, *def)) { continue; }   // Arbor Elf: no Forest = no mana
        // PAINLESS-FIRST PASS (MTG_PAY_PAIN_LAST; see BtPainlessMode): while the restricted pass runs, a
        // source whose every coloured tap hurts is skipped and a painland keeps only its {C} (stripped
        // below with the other payment-legality strips). Definition-determined, like every filter
        // above, so the identical-sibling chain's "passed the same filters" premise still holds.
        // Constant 0 outside the pass.
        const int pain_mode = BtPainlessMode(state, *def);
        if (pain_mode == 2) { continue; }

        // Identical-sibling collapse (see the s_dup_of_buf block above): an untapped chain member was
        // explored earlier at this node -- with the exact same def, permanent state and filters -- and
        // failed, so this candidate's subtree is isomorphic to a proven failure. Skip it. Members
        // currently tapped are on the DFS path (not explored at THIS node) -> walk past them.
        {
            bool dup = false;
            for (int j = s_dup_of_buf[ci]; j >= 0; j = s_dup_of_buf[j])
            {
                if (!state.battlefield[cands[j].first].tapped
                    && LandTypeChangedToIsland(state, state.battlefield[i])
                       == LandTypeChangedToIsland(state, state.battlefield[cands[j].first]))
                { dup = true; break; }
            }
            if (dup)
            {
                if (tapstats::Enabled()) { tapstats::g_dup_skips.fetch_add(1, std::memory_order_relaxed); }
                continue;
            }
        }

        // Reflecting Pool -> the shared, hoisted union (empty = solo RP = no mana); every other
        // source -> its static produces[]. (Inlined EffectiveProduces so the union is reused.)
        if (def->params.reflecting && !rp_ready)
        { rp_colors = &ReflectedColors(state, active, /*in_hand=*/false); rp_ready = true; }
        // ...and an etb_choose_color permanent (Coldsteel Heart) reports its LOCKED colour, not the
        // definition's five-colour menu -- the resolution the greedy payer has always done through
        // ProducesForPayment(.., &perm) and this fallback did not. See EtbBtLockEnabled: param-gated
        // on the one card in the database that carries it, so every other deck reads the raw vector
        // exactly as before. EffectiveProducesFor returns a function-local static for a locked
        // permanent and `def.params.produces` for an unlocked one, so the reference is stable for
        // the whole loop body (no thread_local aliasing -- the reflecting branch above is the only
        // buffer-returning shape and it is taken first).
        // The Grey Havens' graveyard-legend colours (EffectiveProduces' dynamic branch, inlined like
        // the reflecting one). COPIED: GraveyardLegendColors returns a thread_local buffer that a
        // deeper source's resolution would refill under this reference. Empty (no allocation) for
        // every other source.
        std::vector<Color> gl_cols;
        if (def->params.mana_colors_of_graveyard_legends)
        { gl_cols = GraveyardLegendColors(state, active, *def); }
        else if (!def->params.mana_colors_of_controlled_subtype.empty())   // Gond Gate (same shape)
        { gl_cols = ControlledSubtypeColors(state, active, *def); }
        const std::vector<Color>& produces_base =
              def->params.reflecting                                  ? *rp_colors
            : (def->params.mana_colors_of_graveyard_legends
               || !def->params.mana_colors_of_controlled_subtype.empty()) ? gl_cols
            : ((def->params.etb_choose_color && EtbBtLockEnabled())
                  || def->params.enters_with_mana_counters > 0
                  || (BtPaySacColoursOn() && IsPaySacSource(*def))   // Treasure: any colour (see BtPaySacColoursOn)
                  || UntapperPaymentOwned(state, *def))              // Triad untapper: its hosts' base colours
                  ? EffectiveProducesFor(state, active, *def, &state.battlefield[i], /*in_hand=*/false)
                  : def->params.produces;
        // colored_creature_only (Unclaimed Territory / Cavern of Souls): a non-creature spell may take
        // only {C} from this source (its coloured mana is creature-only). Strip the colours here so the
        // pip-matching below can pay a generic pip with {C} but never a coloured pip. Keeps the reflecting
        // hoist above (these lands are never reflecting). Identity for every other source -> byte-identical.
        static thread_local std::vector<Color> ccov;
        const std::vector<Color>* produces_ptr = &produces_base;
        // ...except Secluded Courtyard's ability clause (colored_creature_ability_ok) under the
        // creature-ability payment context -- exactly ProducesForPayment's rule, which the greedy payer
        // has always applied. Stripping it here too meant a creature source's ability paid with the
        // Courtyard's colour was payable by the greedy and REFUSED by this fallback, so any such payment
        // the greedy could not settle failed outright (an Incandescent Soulstoke put, a Minotaur pump).
        // A typed Cavern (colored_creature_chosen_type) strips the same way for a creature spell outside its type.
        if (def->params.colored_creature_only
            && !CcoColoursUsable(*def, &state.battlefield[i], for_creature)
            && !(def->params.colored_creature_ability_ok && PayingCreatureAbility()))
        {
            ccov.clear();
            for (Color c : produces_base) { if (c == Color::Colorless) { ccov.push_back(c); } }
            produces_ptr = &ccov;
        }
        // ENERGY-GATED COLOURS (Aether Hub), same strip shape. THIS is the site that decides what is
        // really payable -- it inlines its own produces resolution and bypasses EffectiveProduces,
        // so gating only there would leave the solver happily tapping three Hubs for three colours
        // off one energy. Read against the CURRENT energy, which the recursion decrements and
        // restores below, so a second coloured tap in the same line correctly sees the spent pool.
        static thread_local std::vector<Color> enrv;
        if (def->params.energy_per_colored_tap > 0
            && state.players[active].energy_counters < def->params.energy_per_colored_tap)
        {
            enrv.clear();
            for (Color c : *produces_ptr) { if (c == Color::Colorless) { enrv.push_back(c); } }
            produces_ptr = &enrv;
        }
        // PAINLESS PASS strip (pain_mode == 1, a plain painland): its painless {C} mode only. A constant,
        // not a scratch buffer: BtPainlessMode returns 1 only for a source whose produces holds {C}, and
        // neither strip above ever removes {C}, so the result is always exactly {C} -- and a constant
        // cannot be refilled under this node's colour loop by a deeper node.
        static const std::vector<Color> kPainlessC{ Color::Colorless };
        if (pain_mode == 1) { produces_ptr = &kPainlessC; }
        const std::vector<Color>& produces = *produces_ptr;
        // Undo across this source's options. `activate` only ever modifies THIS source (its
        // tapped flag + a depletion counter); deeper recursion taps OTHER sources but each level
        // self-restores on failure ("returns false => state unchanged", by induction over the
        // same activate-restore pattern), and the function never resizes the battlefield. So
        // snapshotting/restoring the single source permanent is byte-identical to snapshotting
        // the whole battlefield vector -- and avoids an O(battlefield) copy per recursion node
        // (this copy was ~59% of a combo-turn search; see hinata-profile-perf callgrind).
        // Narrower still: activate() mutates ONLY this source's `tapped` flag and (via
        // DecrementDepletionOnTap) at most one Depletion counter, so we snapshot just those --
        // avoiding even the single-Permanent copy (and its `counters` heap vector) per node. The
        // pre-tap `tapped` is always false here (the loop skips already-tapped sources). `counters`
        // is copied only when non-empty (depletion decks); a source with no counters -- every land
        // in a ritual-combo deck like Hinata -- restores with a plain bool assignment. Byte-identical.
        const bool tapped_snap = state.battlefield[i].tapped;
        const bool has_counters = !state.battlefield[i].counters.empty();
        CounterList counters_snap;
        if (has_counters) { counters_snap = state.battlefield[i].counters; }
        const int storage_snap = state.battlefield[i].storage_counters;   // burst zeroes it (undo below)
        const int charge_snap = state.battlefield[i].charge_counters;
        const int src_max_net  = source_max_net(state.battlefield[i], *def); // captured pre-tap (storage_snap-aware)
        const int life_snap = state.players[active].life;
        const std::uint8_t mark_snap = state.battlefield[i].mana_tap_mark;   // Prevent Damage (armed only)
        const int tap_loss_snap = state.battlefield[i].mana_tap_life_loss;
        const int opp_life_snap = state.players[1 - active].life;   // for tap_opponent_lifegain undo
        const bool oll_snap = state.opponent_lost_life_this_turn;
        const decltype(GameState::player_dealt_damage_this_turn) pdd_snap = state.player_dealt_damage_this_turn;   // rides with oll_snap

        // Physically tap source i, recurse with `next` floating, undo on failure. `drip_ok` is
        // false for a Grove-style drip land's painless "{T}: Add {C}" branch (a generic pip absent
        // a Remedy) so it does not pay the opponent life; its {R}/{G} branches leave it true.
        // `storage_burn` (> 0 only for a storage-counter land) is how many counters this tap removes:
        // all live counters, matching TapSourceIntoFloat and the card's burst ability.
        // ENERGY is paid as part of the ACTIVATION cost (Aether Hub's "{T}, Pay {E}"), so it is
        // spent here and restored on failure like the life/counter snapshots above. `energy_spend`
        // is nonzero only on a COLOURED branch of an energy-gated source -- its free "{T}: Add {C}"
        // mode costs nothing, which is what keeps a spent-out Hub a live {C} source.
        const int energy_snap = state.players[active].energy_counters;
        // `painless` is true only for a painland's own "{T}: Add {C}" branch (the per-colour loop
        // passes c == Colorless, and c ranges over `produces`, so the mode genuinely exists) --
        // the two abilities are separate and only the coloured one hurts, exactly the greedy
        // tap_source's guard (ManaPayment.cpp). Every other call site keeps the damage.
        auto activate = [&](const ManaPool& next, bool drip_ok = true, int storage_burn = 0,
                            int energy_spend = 0, bool painless = false,
                            bool mana_counter_spend = false) -> bool
        {
            // Creature-only source on this path (see g_bt_restricted). Restored on every failed
            // return below; a success unwinds straight out and the top-level solve resets it.
            struct RestrictedPath
            {
                bool on;
                explicit RestrictedPath(bool o) : on(o) { if (on) { ++g_bt_restricted; } }
                ~RestrictedPath() { if (on) { --g_bt_restricted; } }
            } _restricted_path(def->params.creature_mana_only);
            struct RestrictedBigPath
            {
                bool on;
                explicit RestrictedBigPath(bool o) : on(o) { if (on) { ++g_bt_restricted_big; } }
                ~RestrictedBigPath() { if (on) { --g_bt_restricted_big; } }
            } _restricted_big_path(BigSpellOnlySource(def->params));
            state.players[active].energy_counters -= energy_spend;
            state.battlefield[i].tapped = true;
            // FLEX LABEL (Permanent::mana_flex; the whole-turn prepay's MTG_PREPAY_WILD_TRUE booking): this tap's OWN
            // units (`next` minus `floating`, before any land Aura's bonus), all of one colour, could have been any
            // colour of the mode's offer -- `produces` here is already stripped of what this payment may not use (a
            // Cavern's colours for a noncreature spell, a spent-out Aether Hub) -- so they are mana of THAT set,
            // committed at spend (USER: no per-colour branching): a dual's {U} is {U,R}, a Birds' any colour. A
            // counter-gated source (Vivid Creek, Tendo Ice Bridge) offers its other colours only when it paid the
            // counter. Not labelled (fixed): a one-colour offer, a bundle (two colours at once: a Signet, a Karoo),
            // and a domain / any-combination source.
            if (t_bt_flex_collect && out_full_pool != nullptr)
            {
                std::uint8_t lab = 0;
                unsigned have = 0;
                for (Color pc : produces) { if (static_cast<int>(pc) < 5) { have |= 1u << static_cast<int>(pc); } }
                const bool counter_gated = def->params.enters_with_mana_counters > 0
                                        && !def->params.mana_counters_are_mining;
                if (PwtPop(have) >= 2 && (!counter_gated || mana_counter_spend)
                    && !def->params.produces_any_combination && !def->params.domain_mana
                    // A MIRRORED land (Mirari's Wake) makes 1 + n units of ONE colour. Its own unit alone re-coloured at
                    // spend would split the tap (a Temple Garden paying {G} and {W}), so it stays the colour it made.
                    && LandTapMirrorBonus(state, active, *def, &state.battlefield[i]) == 0)
                {
                    const int d[5] = { next.white - floating.white, next.blue - floating.blue,
                                       next.black - floating.black, next.red - floating.red,
                                       next.green - floating.green };
                    int k = 0, col = -1, n = 0;
                    for (int c = 0; c < 5; ++c) { if (d[c] > 0) { ++k; col = c; n = d[c]; } }
                    if (k == 1 && ((have >> col) & 1u)) { lab = BtFlexPack(n, col, have); }
                }
                state.battlefield[i].mana_flex = lab;
            }
            // CRACK FLAG on the BACKTRACKER path (see CommitPaySacSacrifices). A pay-sac source is
            // one of this DFS's candidates -- the two candidate-collection loops above admit it
            // explicitly (`|| IsPaySacSource(*d)`, §2a) -- so the solver cracks Treasures here,
            // without going through TapSourceIntoFloat.
            if (IsPaySacSource(*def)) { g_paysac_cracked = true; }
            DecrementDepletionOnTap(state.battlefield[i]);
            if (mana_counter_spend) { --state.battlefield[i].charge_counters; }
            if (def->params.storage_land) { state.battlefield[i].storage_counters -= storage_burn; }
            // A tap_self_damage_any_mode land (Ancient Tomb) hurts in its {C} mode too: the {C} is
            // its ONLY ability, not a painland's separate painless one (Wild Pair runs it unarmed).
            const bool hurts = EffectiveTapSelfDamage(state, *def) > 0   // G5: City of Brass under Blood Sun
                               && (!painless || def->params.tap_self_damage_any_mode);
            if (state.dmg_events_armed)
            {
                // PREVENT DAMAGE: pain + the Manabarbs land tap recorded on the permanent; the
                // payment's flush resolves them (core/DamageEvents.h). Undone below with the life.
                dmgev::ArmedManaTap(state, active, state.battlefield[i],
                                    hurts ? def->params.tap_self_damage : 0);
            }
            else if (hurts)
            {
                if (def->params.tap_is_life_payment)
                { (void)lifechange::PayNoEvents(state, active, def->params.tap_self_damage); }
                // Damage (Gisela's half prevention / Elderscale's floor -- identity on every other deck).
                else { dmgev::DamagePlayerNoEvents(state, active, def->params.tap_self_damage); }
            }
            // Deathrite Shaman: the tap exiles a graveyard land (eligibility guaranteed one).
            // Remember which slot so a failed branch re-inserts it exactly (byte-identical undo).
            // gy_exiled_card is lazy (std::optional): a plain `Card` here default-constructs an
            // InternedName on EVERY activate() -- calling InternedName::EmptyStr() 39.8M x in a
            // token-heavy rollout (~1.9% self-cost in callgrind) -- even though it is only ever used
            // on the Deathrite (gy_land_exile_mana) path below. optional constructs no Card until the
            // exile actually happens, so the common path pays nothing. Byte-identical.
            int gy_exiled_at = -1; std::optional<Card> gy_exiled_card;
            if (def->params.gy_land_exile_mana)
            {
                std::vector<Card>& gy = state.players[active].graveyard;
                for (std::size_t g = 0; g < gy.size(); ++g)
                {
                    // ZoneCard: a graveyard card is a name-only placeholder with an EMPTY type mask,
                    // so the raw gy[g].IsLand() here was always false -- this loop never exiled
                    // anything. The fuel gate (GraveyardFuelLive) said "live" and the tap took the
                    // mana, but the land stayed in the graveyard, so N Deathrites could all tap off
                    // ONE graveyard land in a single payment (this deck runs four). The pool builders
                    // were already correct (they cap credited sources at GraveyardLandFuel); only this
                    // inline copy of ExileGraveyardLandForMana had the raw read.
                    if (ZoneCard(gy[g]).IsLand())
                    {
                        gy_exiled_at = static_cast<int>(g);
                        gy_exiled_card = gy[g];
                        gy.erase(gy.begin() + static_cast<std::ptrdiff_t>(g));
                        break;
                    }
                }
            }
            // Grove of the Burnwillows drip (opponent gains -> loses with Remedy). Restored
            // below on failure alongside the active player's life.
            if (drip_ok && def->params.tap_opponent_lifegain > 0)
            {
                // Grove: "each opponent gains 1" -- once per head (2HG = x2). The mana-cache's
                // drip_life records the OBSERVED delta, so its replay needs no rescale.
                OpponentGainsLife(state, active,
                                  def->params.tap_opponent_lifegain * gamesetup::OpponentHeads());
            }
            // Zhur-Taa Druid's tap ping: raw opponent life + the lost-life flag, both restored below on
            // failure from opp_life_snap / oll_snap (ApplyTapManaPing's contract). The mana cache counts it
            // per tap and replays it per tap, apart from the drip (ManaCacheEntry::drip_life).
            ApplyTapManaPing(state, active, *def);
            // LAND AURAS ("Whenever enchanted land is tapped for mana, add an additional {G}").
            // Credited HERE, at the single choke point every tap branch funnels through, rather
            // than in each of the six places that build `next` -- one site cannot drift out of
            // step with the others, and a non-land source no-ops (LandAuraBonus gates on IsLand).
            //
            // This path ignored auras COMPLETELY: `amt` is ManaProducedPerTap (the PRINTED yield,
            // no LandAuraBonus) and each branch adds only the host's own colours, so an enchanted
            // land tapped for exactly what it prints. The greedy pool path (AddSourceToPool) has
            // always credited it, so the two payers DISAGREED -- a line the pool said was payable
            // could not be paid by the backtracking solver. Found while fixing the user's
            // 2026-09-03 viewer report; see LandAuraColorMask for the colour-gate half.
            // A PAYER-OWNED UNTAPPER (below) overwrites `next_with_aura` and `host_classes` for every host it tries,
            // so the class-0 credit and the host count read here are dead for it. Each was a fresh host-list build
            // (UntapLandHostsOf: every land x every permanent), four per node with the one below -- a third of a
            // Triple Triad untapper game's CPU (gi13 profile, 2026-12-20). Skipping them changes no value.
            const bool owned_untapper = !state.battlefield[i].card.IsLand() && UntapperPaymentOwned(state, *def);
            ManaPool next_with_aura = next;
            // MANA REFLECTION: this tap's own units (next - floating, before any Aura / Lens / host bonus) again,
            // (m-1) times, in the same types. The host-bonus branches below rebuild from `next`, so it is echoed
            // there too (echo_next).
            ManaPool echo_next = next;
            if (state.deck_has_tap_doubler)
            {
                TapManaEcho(echo_next, floating, TapManaMultiplier(state, active));
                next_with_aura = echo_next;
            }
            if (!owned_untapper && LandAuraBonus(state, state.battlefield[i]) > 0)
            {
                // `made`: what this very tap added (a mirrored bonus copies it -- Mirari's Wake); a real payment, so
                // never the `wild` projection.
                LandAuraAddToPool(next_with_aura, state, state.battlefield[i], nullptr,
                                  LandTapMadeColour(floating, next));
            }
            if (const int ln = owned_untapper ? 0 : LensBonusCount(state, state.battlefield[i]))
            {
                const auto& lp = EffectiveProducesFor(state, active, *def, &state.battlefield[i]);
                AddLensMana(next_with_aura, state, state.battlefield[i], *def,
                            lp.size() == 1 ? lp[0] : Color::Colorless, ln);
            }
            // ARBOR ELF re-tapping one of several INCOMPARABLE enchanted Forests (a blue Sprawl's {U}
            // vs a Wild Growth's {G}): which Forest is the payer's choice, so the child is tried once
            // per physical host (UntapLandHostsOf; host 0 is credited above). Equal or nested
            // numerical bonuses do not erase distinct physical identities.
            int host_classes = (state.battlefield[i].card.IsLand() || owned_untapper)
                ? 0 : UntapLandHostCount(state, state.battlefield[i]);
            // PAYER-OWNED UNTAPPER (Triad Arbor Elf / Voyaging Satyr; see UntapperPaymentOwned): the tap is one
            // more tap of ONE host, so its base unit (`next` minus `floating`, one unit of one colour) and the
            // bonus must come from the SAME host. Every host whose own colours include that unit is tried (the
            // dominated ones were removed when the list was built); a host that cannot make it is no branch.
            UntapLandHosts owned_hosts;
            int owned_base = -1;
            if (owned_untapper)
            {
                host_classes = UntapLandHostsOf(state, state.battlefield[i], owned_hosts);
                const int d[6] = { next.white - floating.white, next.blue - floating.blue,
                                   next.black - floating.black, next.red - floating.red,
                                   next.green - floating.green, next.colorless - floating.colorless };
                int k = 0;
                for (int c = 0; c < 6; ++c) { if (d[c] != 0) { ++k; owned_base = c; } }
                if (k != 1 || d[owned_base] != 1 || next.wild != floating.wild) { owned_base = -1; }
                if (owned_base < 0) { host_classes = 0; }   // not a single base unit: no legal re-tap
            }
            // Per-colour capacity for the child: this source is now tapped, so drop its whole share
            // from every colour it could have made. Mirrors the `untapped_max - src_max_net` subtract
            // on the line below, and stays an over-count for the same reason (one tap makes one
            // colour, but the bound credits `amt` to each -- removing all of them is exactly the
            // inverse and cannot under-credit what remains).
            int nextcap[6];
            const int* child_cap = colcap;
            if (colcap != nullptr && ci < s_colcap_src_buf.size())
            {
                const std::uint8_t m = s_colcap_src_buf[ci].first;
                const int a = s_colcap_src_buf[ci].second;
                for (int c = 0; c < 6; ++c)
                { nextcap[c] = colcap[c] - ((m & (1u << c)) ? a : 0); }
                child_cap = nextcap;
            }
            // PREVENT DAMAGE: a tap that takes this payment past the pain-aware policy's damage
            // cap (dmgev::PainAwarePay) is a dead branch -- undone below like any failed subtree.
            // A constant false unless a policy is live (armed boards only).
            const int dmg_delta = dmgev::t_pay_cap.live
                ? dmgev::TapDamageDelta(mark_snap, state.battlefield[i].mana_tap_mark) : 0;
            struct DmgRestore
            {
                int v;
                DmgRestore() : v(dmgev::t_bt_dmg) {}
                ~DmgRestore() { dmgev::t_bt_dmg = v; }
            } dmg_restore;
            dmgev::t_bt_dmg += dmg_delta;
            for (int hk = 0; hk < (owned_untapper ? host_classes : std::max(1, host_classes)); ++hk)
            {
            if (owned_untapper)
            {
                const UntapLandHosts::Host& h = owned_hosts.hosts[static_cast<std::size_t>(hk)];
                if (!(h.base_mask & (1u << owned_base))) { continue; }
                next_with_aura = echo_next;
                next_with_aura.AddPool(h.bonus);
                // The flex label (above) read the UNION of host colours; the unit is really any colour of
                // THIS host (same host, same bonus), so the label is narrowed to it.
                if (t_bt_flex_collect && out_full_pool != nullptr)
                {
                    const unsigned have = h.base_mask & 0x1Fu;
                    state.battlefield[i].mana_flex = (owned_base < 5 && PwtPop(have) >= 2)
                        ? BtFlexPack(1, owned_base, have) : std::uint8_t{0};
                }
            }
            else if (hk > 0)
            {
                next_with_aura = echo_next;
                UntapLandHostAddToPool(next_with_aura, state, state.battlefield[i], hk);
            }
            if (!(dmgev::t_pay_cap.live && dmgev::t_pay_cap.cap < dmgev::kNoCap
                  && dmgev::t_bt_dmg > dmgev::t_pay_cap.cap)
                && TapForCostBacktrackWorker(state, cost, for_creature, next_with_aura, rp_colors, fail_memo, out_leftover,
                                    // memo bit = this source's POSITION in `cands` (see key.first
                                    // above). The `& 63` keeps the shift defined when the mask is
                                    // unused anyway (memo not installed); wherever the memo IS live
                                    // the index is < 64 by the gate, so the value is unchanged.
                                    tapped_mask | (1ull << ((TapMemoBattlefieldGate()
                                                             ? static_cast<std::size_t>(i) : ci) & 63)),
                                    untapped_max < 0 ? -1 : untapped_max - src_max_net,
                                    reserved_mask, out_full_pool, src_cands, child_cap,
                                    life_history_sensitive)) { return true; }
            }
            state.battlefield[i].tapped = tapped_snap;   // only this source was touched at this level
            if (has_counters) { state.battlefield[i].counters = counters_snap; }
            state.battlefield[i].storage_counters = storage_snap;
            state.battlefield[i].charge_counters = charge_snap;
            if (gy_exiled_at >= 0)
            {
                std::vector<Card>& gy = state.players[active].graveyard;
                gy.insert(gy.begin() + static_cast<std::ptrdiff_t>(gy_exiled_at), *gy_exiled_card);
            }
            state.players[active].life = life_snap;
            state.battlefield[i].mana_tap_mark  = mark_snap;
            state.battlefield[i].mana_tap_life_loss = tap_loss_snap;
            state.players[1 - active].life      = opp_life_snap;
            state.opponent_lost_life_this_turn  = oll_snap;
            state.player_dealt_damage_this_turn = pdd_snap;
            state.players[active].energy_counters = energy_snap;
            return false;
        };

        if (def->params.is_filter)
        {
            { ManaPool f = floating; f.Add(Color::Colorless, 1); if (activate(f)) { return true; } }  // {T}: Add {C}
            if (floating.Total() >= 1 && !produces.empty() && !((for_creature && g_bt_restricted > 0) || g_bt_restricted_big > 0))                                            // feed 1, Add 2
            {
                if (FilterFeedStrictOn())
                {
                    // The feed cost is HYBRID in the filter's own colours (Cascade Bluffs is
                    // "{U/R},{T}: Add ..."), so only one of `produces` -- or a wild unit -- may pay
                    // it; ConsumeFloatingAny let any float (a Sol Ring {C}) feed it, which laundered
                    // an off-colour unit into two on-colour ones (gi164). Branch over the feed
                    // colour too: which unit pays the feed can decide a different pip's fate, and
                    // the DFS never revisits float choices within a node.
                    const int nfeeds = static_cast<int>(produces.size());
                    for (int fi = 0; fi <= nfeeds; ++fi)          // each produce colour, then wild
                    {
                        ManaPool base = floating;
                        if (fi < nfeeds) { if (!ConsumeFloating(base, produces[static_cast<std::size_t>(fi)])) { continue; } }
                        else             { if (base.wild <= 0) { continue; } --base.wild; }
                        for (Color c1 : produces) for (Color c2 : produces)
                        {
                            ManaPool f = base;
                            f.Add(c1, 1); f.Add(c2, 1);
                            if (activate(f)) { return true; }
                        }
                    }
                }
                else
                {
                    for (Color c1 : produces) for (Color c2 : produces)
                    {
                        ManaPool f = floating; Color took;
                        if (!ConsumeFloatingAny(f, took)) { break; }
                        f.Add(c1, 1); f.Add(c2, 1);
                        if (activate(f))
                        {
                            // MTG_FILTER_FEED_AUDIT (diagnosis only, default off): on the SUCCESS
                            // unwind only -- i.e. this feed is part of the payment actually taken --
                            // report a feed the strict model would refuse (the consumed unit is not
                            // one of the filter's own colours). Ground truth for adjudicating
                            // whether a lenient (=0) line's outcome rode the launder: decisive at
                            // d0, where there are no rollouts (562/563 d0 adoption-residue games
                            // audited off-colour this way); under search it also fires for rollout
                            // lines, so treat searched output as an upper bound only. (A reveal-
                            // logger gate was tried and reported nothing: the executor's batch
                            // prepay runs with the logger paused.)
                            static const bool s_ffa = EnvOn("MTG_FILTER_FEED_AUDIT");
                            if (s_ffa
                                && std::find(produces.begin(), produces.end(), took) == produces.end())
                            {
                                std::fprintf(stderr, "[feed-audit] T%d %s fed off-colour (%d)\n",
                                             state.turn_number, def->card.m_name.str().c_str(),
                                             static_cast<int>(took));
                            }
                            return true;
                        }
                    }
                }
            }
        }
        else if (def->params.ramp_filter)
        {
            if (floating.Total() >= 1 && !produces.empty() && !((for_creature && g_bt_restricted > 0) || g_bt_restricted_big > 0))   // {1},{T}: feed 1, Add one of each colour
            {
                ManaPool f = floating; Color took = Color::Colorless;
                const bool picked = ConsumeFloatingAny(f, took);
                if (picked)
                {
                    for (Color c : produces) { f.Add(c, 1); }
                    if (activate(f)) { return true; }
                }
                // Every OTHER feed unit (see g_bt_ramp_feed_branch): the second pass tries them; the
                // first only notes that one existed, so the public entry knows a retry can differ.
                static const Color kFeedKinds[] = { Color::Colorless, Color::White, Color::Blue,
                                                    Color::Black, Color::Red, Color::Green };
                for (Color fc : kFeedKinds)
                {
                    if (picked && fc == took) { continue; }
                    ManaPool g = floating;
                    if (!ConsumeFloating(g, fc)) { continue; }
                    if (!g_bt_ramp_feed_branch) { g_bt_ramp_feed_alt = true; break; }
                    for (Color c : produces) { g.Add(c, 1); }
                    if (activate(g)) { return true; }
                }
                if (floating.wild > 0)   // a wild unit pays the generic {1} too (the fixed pick never takes one)
                {
                    if (!g_bt_ramp_feed_branch) { g_bt_ramp_feed_alt = true; }
                    else
                    {
                        ManaPool g = floating;
                        --g.wild;
                        if (g.wild_c > g.wild) { g.wild_c = g.wild; }
                        for (Color c : produces) { g.Add(c, 1); }
                        if (activate(g)) { return true; }
                    }
                }
            }
        }
        else if (def->params.any_color_filter)
        {
            // Capital City: "{T}: Add {C}" (free), or "{1},{T}: Add one mana of any color".
            // The free mode first, so a board that only needs colourless never spends a feed.
            // Astrolabe (filter_no_free_colorless) has NO free mode -- fed branch only.
            if (!def->params.filter_no_free_colorless)
            { ManaPool f = floating; f.Add(Color::Colorless, 1); if (activate(f)) { return true; } }
            if (floating.Total() >= 1 && !produces.empty() && !((for_creature && g_bt_restricted > 0) || g_bt_restricted_big > 0))
            {
                // Branch over BOTH the feed unit and the output colour. The feed is GENERIC (any
                // float pays it, as for ramp_filter), but unlike ramp_filter the output is a
                // CHOICE, and net mana is zero -- so WHICH unit is eaten decides what the rest of
                // the payment has left. ConsumeFloatingAny's single fixed pick would strand
                // payments the deck really makes ({C}{C} + this land really does cast {1}{R}).
                static const Color kFeeds[] = { Color::White, Color::Blue,  Color::Black,
                                                Color::Red,   Color::Green, Color::Colorless };
                // COLOUR COLLAPSE FOR THE FILTER'S OWN TWO AXES (MTG_FILTER_COLOR_COLLAPSE, default
                // ON). The plain-source loop below already folds the colours a source can make that
                // the cost never demands as a coloured pip into ONE representative branch; this
                // branch was left out of it, and it is the WIDER of the two -- 7 feeds x 5 outputs
                // = 35 children per filter, against a 5-colour source's 5. The argument is the one
                // `collapse_colors` already states verbatim: such a colour can only ever be spent as
                // GENERIC, one generic mana is interchangeable with any other for every downstream
                // CanPay of this FIXED cost, so the subtrees are isomorphic -- same success/failure
                // at every node, same set of sources left tapped. Colorless stays special (it is in
                // special_mask unconditionally), so {C} pips are still paid exactly, and `wild` is
                // its own branch either way. Guarded by collapse_colors, i.e. out_leftover == null,
                // for the same reason: a surfaced leftover is later drained colour-sensitively.
                //
                // SOUND FOR AN any_color_filter SPECIFICALLY because its own feed is GENERIC -- the
                // loop right here tries every colour present plus wild -- so a recoloured float
                // feeds exactly the same set of later filters it would have. Deliberately NOT
                // extended to the is_filter branch above, whose feed under FilterFeedStrictOn must
                // be one of THAT filter's own colours: there a recolour really could refuse a feed.
                // Snow (4 Arcum's Astrolabe) is the deck this was written for; no deck in the repo
                // pairs an any-colour filter with a strict one.
                static const bool s_filter_collapse = EnvOn("MTG_FILTER_COLOR_COLLAPSE", true);
                const bool collapse_filter = collapse_colors && s_filter_collapse;
                bool feed_rep_done = false;
                for (int fi = 0; fi <= 6; ++fi)          // each concrete colour, then wild
                {
                    ManaPool base = floating;
                    if (fi < 6)
                    {
                        // Consume FIRST, collapse second: the representative has to be a feed colour
                        // actually present in the float, or a colour that was never there would
                        // consume the one slot and suppress the feeds that exist.
                        if (!ConsumeFloating(base, kFeeds[fi])) { continue; }
                        if (collapse_filter
                            && !(special_mask & (1u << static_cast<int>(kFeeds[fi]))))
                        {
                            if (feed_rep_done) { continue; }
                            feed_rep_done = true;
                        }
                    }
                    else { if (base.wild <= 0) { continue; } --base.wild; }
                    bool out_rep_done = false;   // per feed: the output choice is free at each one
                    for (Color out : produces)
                    {
                        if (collapse_filter && !(special_mask & (1u << static_cast<int>(out))))
                        {
                            if (out_rep_done) { continue; }
                            out_rep_done = true;
                        }
                        ManaPool f = base;
                        f.Add(out, 1);
                        if (activate(f)) { return true; }
                    }
                }
            }
        }
        else
        {
            // Storage-counter land: one tap releases all its counters. The unused mana remains
            // floating for later casts, exactly as in the greedy payer. Every other source uses
            // its static per-tap yield. `storage_burn` tells activate how many counters to remove.
            // (A deck whose activation amount is PlanExact settles it once the outermost payment
            // has paid -- StorageTrimToBill, ManaPayment.cpp -- not per spell here: a per-spell cut
            // floats less than the planner credited and drops legal casts.)
            const int storage_burn = def->params.storage_land ? state.battlefield[i].storage_counters : 0;
            // Domain source (Faeburrow / Bloom Tender): one tap yields one mana of EACH colour
            // among controlled permanents -- handled as its own branch (the single-colour loop
            // below would misprice it as amt-of-one-colour). MUST use the DYNAMIC domain
            // (EffectiveProduces -> DomainColors), not the static `produces` hint (WUBRG): the
            // static list both over-credits colours the board doesn't have (an illegal payment
            // the greedy path would never make) and diverges from tap_source/the enumeration.
            if (def->params.domain_mana)
            {
                const std::vector<Color>& dom = EffectiveProduces(state, active, *def);
                if (!dom.empty())
                {
                    ManaPool f = floating;
                    for (Color c : dom) { f.Add(c, 1); }
                    if (activate(f)) { return true; }
                }
                continue;
            }
            const int amt = def->params.storage_land ? storage_burn
                          // Priest of Titania / Elvish Archdruid: one tap bursts the live Elf count.
                          : IsScaledManaDork(*def) ? ScaledDorkCount(state, active, *def)
                          : ManaProducedPerTap(*def);
            if (produces.empty())
            {
                // Empty colours: a {C}-only source taps for colourless. A reflecting source with
                // no other land, though, produces NOTHING -- don't let a solo Reflecting Pool tap
                // for {C} (it would falsely pay a generic pip). Skip it entirely.
                if (!def->params.reflecting)
                { ManaPool f = floating; f.Add(Color::Colorless, amt); if (activate(f)) { return true; } }
            }
            else
            {
                // UNTAP-LAND BURST (Wirewood Lodge) -- tried FIRST (it strictly dominates the plain
                // {C} tap when live): consume one floating feed-colour mana ({G}), tap the Lodge,
                // and credit the best TAPPED scaled Elf's full yield -- the net-cancellation model
                // of "pay {G}, untap it, tap it again" (see UntapBurstBestYield). The Elf's tapped
                // state is unchanged, so the memo/undo machinery sees only THIS source's tap, like
                // any other; taps stay monotone, so termination and the failure memo are untouched.
                // Requires the target tapped AT THIS NODE: DFS orderings that tap the Elf earlier
                // reach here with it tapped and are explored like any other ordering. Falls through
                // to the plain modes below when dead (also the {C}-pip case, which G cannot pay).
                if (def->params.untap_creature_cost.has_value())
                {
                    const int by = UntapBurstBestYield(state, active, *def, /*require_tapped=*/true);
                    const std::optional<Color> feed = UntapBurstFeedColor(*def);
                    if (by >= 2 && feed.has_value())
                    {
                        ManaPool f = floating;
                        if (ConsumeFloating(f, *feed))
                        {
                            f.Add(*feed, by);
                            if (activate(f)) { return true; }
                        }
                    }
                }
                // Grove-style drip land: try the painless "{T}: Add {C}" mode FIRST (no drip) so a
                // GENERIC pip never pays the opponent life. A coloured pip falls through to the
                // {R}/{G} branches below (which drip -- the real cost of that colour). When the gift is
                // useful (OpponentLifegainUseful) the drip is +1 value, so skip {C} mode and keep only
                // the coloured branches (matches the TapDripLandsIfUseful sweep). Inert for non-drip lands.
                if (def->params.tap_opponent_lifegain > 0 && !ResolveProvider(state).OpponentLifegainUseful(state, active))
                { ManaPool f = floating; f.Add(Color::Colorless, amt); if (activate(f, /*drip_ok=*/false, storage_burn)) { return true; } }
                // FLOW-GUIDED COLOUR ORDER (MTG_FLOW_ORDER). The max-flow assigned this source a
                // colour; try that one first. This is the wider of the backtracker's two branching
                // dimensions -- ordering the SOURCE list alone measured as a wash (+0.4% nodes),
                // because a five-colour source still fans out over every colour it can make.
                // Stable: the flow's colours keep their `produces` order, then the rest in theirs.
                const std::vector<Color>* order_ptr = &produces;
                static thread_local std::vector<Color> s_col_order;
                if (g_flow_order_live && i >= 0 && i < 64 && g_flow_col_mask[i] != 0)
                {
                    const std::uint8_t fm = g_flow_col_mask[i];
                    s_col_order.clear();
                    for (Color c : produces)
                    { if (fm & (1u << static_cast<int>(c))) { s_col_order.push_back(c); } }
                    for (Color c : produces)
                    { if (!(fm & (1u << static_cast<int>(c)))) { s_col_order.push_back(c); } }
                    order_ptr = &s_col_order;
                }
                // PAINLAND {C}-mode FIRST (twin of the drip-land {C}-first branch above and of the
                // greedy's DripLandAnyPipColor painland guard): the colourless ability is separate
                // and painless, so a generic pip must not bleed life just because a colour sorts
                // first in `produces` -- and under collapse_colors the FIRST generic-interchangeable
                // colour is the only one explored, so ordering is what decides. Coloured pips are
                // untouched: they sit in special_mask and are explored regardless.
                // PREVENT DAMAGE: when the pain is USEFUL (dmgev::PayWithPain, latched once per
                // top-level solve in g_bt_pay_with_pain) the coloured, damaging mode keeps its
                // place in front -- the hoist is exactly what that deck does not want.
                static thread_local std::vector<Color> s_pain_order;
                if (PainlandCModeEnabled() && def->params.tap_self_damage > 0 && !g_bt_pay_with_pain
                    && !order_ptr->empty() && (*order_ptr)[0] != Color::Colorless)
                {
                    bool has_c = false;
                    for (Color c : *order_ptr) { if (c == Color::Colorless) { has_c = true; break; } }
                    if (has_c)
                    {
                        s_pain_order.clear();
                        s_pain_order.push_back(Color::Colorless);
                        for (Color c : *order_ptr)
                        { if (c != Color::Colorless) { s_pain_order.push_back(c); } }
                        order_ptr = &s_pain_order;
                    }
                }
                // ENERGY {C}-mode FIRST -- the exact twin of the painland hoist above, for the exact
                // same reason (see EnergyCModeEnabled in SpellEffects.h): Aether Hub's "{T}: Add {C}"
                // is a separate, FREE ability, so a generic pip must not burn {E} just because a
                // colour sorted first. Aether Hub's own `produces` already leads with {C}, so this
                // only bites when the flow-order reorder above has moved a colour in front of it --
                // which is why it is a hoist rather than a filter, and why every coloured branch is
                // still explored for a pip that genuinely needs one.
                static thread_local std::vector<Color> s_energy_order;
                if (EnergyCModeEnabled() && def->params.energy_per_colored_tap > 0
                    && !order_ptr->empty() && (*order_ptr)[0] != Color::Colorless)
                {
                    bool has_c = false;
                    for (Color c : *order_ptr) { if (c == Color::Colorless) { has_c = true; break; } }
                    if (has_c)
                    {
                        s_energy_order.clear();
                        s_energy_order.push_back(Color::Colorless);
                        for (Color c : *order_ptr)
                        { if (c != Color::Colorless) { s_energy_order.push_back(c); } }
                        order_ptr = &s_energy_order;
                    }
                }
                // KAROO / bundle source ("{T}: Add {W}{U}" -- Azorius Chancery, Izzet Boilerworks):
                // a per-tap yield > 1 across MULTIPLE colours is one mana of EACH, not `amt` of any
                // one. The per-colour loop below prices it as amt-of-one-colour, which offers a
                // payment the card cannot make -- a lone Azorius Chancery "paying" {U}{U}. Exactly
                // the mispricing the domain_mana branch above calls out, and the same rule
                // tap_source (ManaPayment.cpp) already applies on the greedy path; the backtracker
                // was the unfixed twin, so the greedy refused these and the fallback allowed them.
                // ...but Accomplished Alchemist is "Add X mana of any ONE color": amt > 1 across a
                // multi-colour produces that is NOT a bundle. It must fall through to the
                // per-colour loop, which prices exactly amt-of-one-colour. Twin of the same clause
                // in TapSourceIntoFloat -- fixing one payer and not the other is the split this
                // comment block records.
                const bool bundle_src = (amt > 1 && produces.size() > 1
                                         && !IsSingleColorBurstSource(*def)
                                         && !def->params.produces_any_combination);
                // ANY COMBINATION (Smokebraider: "Add two mana in any combination of colors"): one tap
                // makes `amt` units, EACH of any produced colour. Branch over the unordered colour
                // multisets, restricted to the colours this cost's pips name (special_mask) plus ONE
                // filler colour for the units that pay generic -- complete for this payment, since a
                // unit of a colour no pip names can only pay generic and any one such colour does that
                // equally. The colour a leftover unit was given is immaterial: commit_leftover
                // re-books this source's surplus as WILD (the colour was the player's choice at
                // activation). amt is 2 for every such card; larger yields fall to the one-colour loop
                // below (a legal subset of the real choices -- under-credit, never a phantom).
                if (def->params.produces_any_combination && amt == 2 && produces.size() > 1)
                {
                    // The cost's named colours, computed here rather than read off special_mask, which
                    // is only filled under collapse_colors (and out_leftover callers run without it).
                    unsigned named_mask = 0;
                    if (cost.white > 0) { named_mask |= 1u << static_cast<int>(Color::White); }
                    if (cost.blue  > 0) { named_mask |= 1u << static_cast<int>(Color::Blue); }
                    if (cost.black > 0) { named_mask |= 1u << static_cast<int>(Color::Black); }
                    if (cost.red   > 0) { named_mask |= 1u << static_cast<int>(Color::Red); }
                    if (cost.green > 0) { named_mask |= 1u << static_cast<int>(Color::Green); }
                    for (int h = 0; h < cost.hybrid_count; ++h)
                    {
                        named_mask |= 1u << (cost.hybrid_pair[h] >> 4);
                        named_mask |= 1u << (cost.hybrid_pair[h] & 0xF);
                    }
                    Color pick[6]; int np = 0; bool filler = false;
                    for (Color c : produces)
                    {
                        const bool named = (named_mask & (1u << static_cast<int>(c))) != 0;
                        if (!named) { if (filler) { continue; } filler = true; }
                        if (np < 6) { pick[np++] = c; }
                    }
                    for (int a1 = 0; a1 < np; ++a1)
                    {
                        for (int a2 = a1; a2 < np; ++a2)
                        {
                            CcoAuditTap(*def, pick[a1], for_creature, &state.battlefield[i]);
                            CcoAuditTap(*def, pick[a2], for_creature, &state.battlefield[i]);
                            ManaPool f = floating; f.Add(pick[a1], 1); f.Add(pick[a2], 1);
                            if (activate(f, /*drip_ok=*/true, storage_burn)) { return true; }
                        }
                    }
                    continue;   // every legal split was explored
                }
                if (bundle_src && !LegacyKarooPay())
                {
                    ManaPool f = floating;
                    for (Color c : produces) { CcoAuditTap(*def, c, for_creature, &state.battlefield[i]); f.Add(c, 1); }
                    if (activate(f, /*drip_ok=*/true, storage_burn)) { return true; }
                    continue;   // no single-colour branch exists for this source
                }
                bool generic_rep_done = false;   // collapse: explore one generic-only colour, skip the rest
                // A payer-owned untapper's colours belong to DIFFERENT hosts with different bonuses, so they are
                // not interchangeable for a generic pip: explore each (activate() keeps base and bonus on one host).
                const bool collapse_here = collapse_colors && !UntapperPaymentOwned(state, *def);
                // GENERIC-SURPLUS applies only when this tap's WHOLE yield is `amt` units of the branch colour:
                // activate() adds a land-aura bonus, lens mana or an untap-land host's mana on top, and that
                // extra unit may be the colour the cost still lacks (Mariposa Military Base under Fertile
                // Ground: its {C} branch carries the aura's {U}; test_mana_oracle "Fertile Ground host").
                const bool plain_yield = (generic_covered || (excess_covered && IsPaySacSource(*def)))
                    && LandAuraBonus(state, state.battlefield[i]) == 0
                    && LensBonusCount(state, state.battlefield[i]) == 0
                    && (state.battlefield[i].card.IsLand() || UntapLandHostCount(state, state.battlefield[i]) == 0);
                for (Color c : *order_ptr)
                {
                    if (plain_yield && !bt_colour_still_helps(c)) { continue; }   // see GENERIC-SURPLUS / FLOAT CONSUMERS
                    if (collapse_here && !(special_mask & (1u << static_cast<int>(c))))
                    {
                        if (generic_rep_done) { continue; }   // interchangeable generic mana already tried
                        generic_rep_done = true;
                    }
                    CcoAuditTap(*def, c, for_creature, &state.battlefield[i]);   // audit: `produces` is cco-stripped above
                    ManaPool f = floating; f.Add(c, amt);
                    // Aether Hub: a COLOURED tap pays {E}; the {C} mode is free. `produces` is
                    // already energy-stripped above, so reaching a coloured branch here means the
                    // energy is there to spend.
                    const int espend = (def->params.energy_per_colored_tap > 0 && c != Color::Colorless)
                                     ? def->params.energy_per_colored_tap : 0;
                    if (activate(f, /*drip_ok=*/true, storage_burn, espend,
                                 /*painless=*/PainlandCModeEnabled() && c == Color::Colorless,
                                 /*mana_counter_spend=*/def->params.enters_with_mana_counters > 0
                                    && (def->params.mana_counters_are_mining
                                        || c != def->params.produces.front())))
                    {
                        // ETB-COLOUR FORENSICS (MTG_ETB_BT_AUDIT, see EtbBtLockEnabled): the DFS is
                        // unwinding a SUCCESS, so this tap is part of the payment actually returned.
                        // A locked permanent tapped for a colour it cannot make is an illegal payment
                        // the greedy would have refused. Must read zero with the fix on.
                        if (EtbBtAuditOn() && def->params.etb_choose_color
                            && state.battlefield[i].chosen_color >= 0)
                        {
                            EtbBtAuditTaps().fetch_add(1, std::memory_order_relaxed);
                            if (static_cast<int>(c) != state.battlefield[i].chosen_color)
                            { EtbBtAuditViolations().fetch_add(1, std::memory_order_relaxed); }
                        }
                        // LEGACY-KAROO FORENSICS: this branch just took `amt` mana of ONE colour off a
                        // multi-colour bundle source, and the recursion found a full payment from it --
                        // so the accepted payment CONTAINS an illegal tap. Recorded (never in the fixed
                        // build, where bundle_src short-circuits above) so a per-game replay can prove
                        // whether an old line actually depended on one.
                        if (bundle_src) { NoteIllegalBundleTap(def->card.m_name.str(), static_cast<int>(c), amt); }
                        return true;
                    }
                }
            }
            // Three Tree City scaled mode: "{feeder},{T}: add N of a chosen colour" (N = creatures you
            // control). Offered IN ADDITION to the basic {C} tap above -- reached only if the basic tap
            // did not lead to a payment. Requires >= {feeder} already-produced floating (fed by prior
            // taps in this DFS ordering, like a ramp filter); consumes the {feeder} generic, then adds
            // N of ONE chosen colour (branch over all five). Net (N - feeder) mana. Empty subtype (every
            // non-scaled source) -> never entered, so byte-identical off Three Tree.
            if (IsScaledManaLand(*def))
            {
                const int feeder = def->params.mana_per_creature_feeder_generic;
                const int give   = ScaledManaCreatureCount(state, &state.battlefield[i]);
                if (give >= 1 && floating.Total() >= feeder && !((for_creature && g_bt_restricted > 0) || g_bt_restricted_big > 0))
                {
                    Color cols[5] = { Color::White, Color::Blue, Color::Black, Color::Red, Color::Green };
                    // MTG_SCALED_FED_FLOAT: the colour order is the DEMAND order, not WUBRG -- this bill's pips, then
                    // the line's owed pips (g_line_unpaid_cost), then the hand's -- so the X - feeder units the bill
                    // does not take float in a colour the line can spend. Order only: every colour is still tried.
                    // Maze's End s6 gi5 T5: the second Maze's End {3} fed Baldur's Gate for five WHITE, and Sylvan
                    // Scrying's {G} had nothing (ScaledFedFloatAfter's comment).
                    if (ScaledFedFloatOn()) { ScaledFedColourOrder(state, cost, cols); }
                    // Nykthos (Beasts F): N is the devotion to the colour being tried, so each colour adds its OWN
                    // count and a colour with no devotion is skipped (it would pay {feeder} for nothing). `give` above
                    // is the max over WUBRG, so the outer gate is unchanged. Every other scaled land: dev_land false,
                    // every colour adds `give` (byte-identical).
                    const bool dev_land = IsDevotionManaLand(*def);
                    int dev[5] = { give, give, give, give, give };
                    if (dev_land) { DevotionAllColors(state, state.battlefield[i].controller_index, dev); }
                    for (Color c : cols)
                    {
                        const int gc = dev[static_cast<int>(c)];
                        if (gc < 1) { continue; }
                        ManaPool f = floating; bool ok = true;
                        for (int k = 0; k < feeder; ++k) { Color took; if (!ConsumeFloatingAny(f, took)) { ok = false; break; } }
                        if (!ok) { break; }
                        f.Add(c, gc);
                        if (activate(f)) { return true; }
                    }
                }
            }
        }
    }
    // Every option from this (tapped-set, floating) state was exhausted without paying -> record the
    // proven failure so a different tap ordering reaching the same state short-circuits instead of
    // re-exploring. State is unchanged here (the invariant), so this is byte-identical.
    if (fail_memo) { fail_memo->insert(key); }
    return false;
}

// One top-level backtracking SOLVE: the painless-first pass (MTG_PAY_PAIN_LAST -- see BtPainlessMode),
// then, only if it found nothing, the unrestricted historical solve. Both are top-level worker calls
// (fail_memo == nullptr at the top), so each builds its own candidate list and starts from an empty
// failure memo -- a pass-1 proven failure is never read by pass 2. A failed worker leaves the state
// exactly as it found it, so pass 2 starts from the same board. The pass runs only when it can differ:
// lever on, an UNARMED board (Prevent Damage's policy owns pain on armed ones -- and g_bt_pay_with_pain
// is false there by construction), and an untapped, unreserved source with a damaging coloured mode.
// Shared by the real solve and the cache-verify re-solve, so the two cannot disagree.
static bool TapForCostBacktrackSolve(GameState& state, const ManaCost& cost, bool for_creature,
                                     const ManaPool& floating, const std::vector<Color>* rp_colors,
                                     TapBacktrackMemo* fail_memo, ManaPool* out_leftover,
                                     std::uint64_t tapped_mask, int untapped_max,
                                     std::uint64_t reserved_mask, ManaPool* out_full_pool,
                                     const std::vector<std::pair<int, const CardDefinition*>>* src_cands)
{
    // Inspect definitions, not LockedNow: a logically removed source can already
    // have stopped protecting life, but its earlier taps still determine history.
    // Both controllers count, with no initial deck-stamp gate. Passed explicitly
    // to every recursive child, so a later removal cannot turn this off.
    bool life_history_sensitive = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d && d->params.controller_life_cant_change)
        { life_history_sensitive = true; break; }
    }
    // Wild Pair B5: while a lethal-tap refusal can fire in this payment, a node's usable sources depend on the life it
    // was reached at, and one (tapped set, float) can be reached at two lives (a painland's coloured vs {C} mode) --
    // so the fail memo keys the payment state too. Off (keys unchanged) outside the lethal zone and on every deck
    // without own death (dmgev::PaymentLethalTapPossible).
    if (!life_history_sensitive && dmgev::PaymentLethalTapPossible(state, state.active_player_index))
    { life_history_sensitive = true; }
    if (fail_memo == nullptr && !g_bt_painless_pass && PayPainLastOn() && !state.dmg_events_armed
        && !g_bt_pay_with_pain && BoardHasPainfulColourSource(state, reserved_mask))
    {
        struct PainlessPass
        {
            PainlessPass()  { g_bt_painless_pass = true; }
            ~PainlessPass() { g_bt_painless_pass = false; }
        } _pass;
        if (TapForCostBacktrackWorker(state, cost, for_creature, floating, rp_colors, nullptr,
                                      out_leftover, tapped_mask, untapped_max, reserved_mask,
                                      out_full_pool, src_cands, nullptr, life_history_sensitive))
        { return true; }
    }
    return TapForCostBacktrackWorker(state, cost, for_creature, floating, rp_colors, fail_memo,
                                     out_leftover, tapped_mask, untapped_max, reserved_mask,
                                     out_full_pool, src_cands, nullptr, life_history_sensitive);
}

// ============================ PAYABLE MANA CACHE (MTG_MANA_CACHE) ============================
// Memoises the out_full_pool batch-prepay solve. Measured: within a rollout the search re-queries the
// SAME (source-config, cost) ~80% of the time, and each deep solve is 20-40 backtracker nodes -- so
// caching the first solution and replaying it skips the search on the repeats. The map holds the DFS's
// determining inputs -> {payable, produced pool, tap-set}; a hit re-taps the stored sources and returns
// the pool. BYTE-IDENTICAL by construction: the backtracker is a pure deterministic function of the key,
// so a hit reproduces the same first solution (128-bit key -> false-match prob ~2^-94; validated
// byte-identical across the full regression suite -- 50/50 digests, 0 play-changed, 184 refs 0 drift --
// before adoption). Default ON (MTG_MANA_CACHE=0 disables). Correctness gates:
//   * SHAPE: canonical batch-prepay only -- out_full_pool set, out_leftover/rp_colors null, empty
//     floating, at most 128 mana sources (two-word pre-tap snapshot; 64 with MTG_MANA_CACHE_SRC128=0).
//   * SCALING sources are HASHED, not skipped (2026-08-14). Reflecting Pool always was: its effective
//     colour set (a function of the other lands) goes into the key, so different reachable-colour
//     boards get distinct entries. Domain (colours among ALL permanents) and scaled (creature count)
//     now do the same -- the realised colour SET / creature COUNT is hashed once per key. Both are
//     invariant across a solve (payment only taps; nothing enters, leaves or changes colour), so the
//     value read at key-build time is the value every branch reads. Before this they DISABLED the
//     cache board-wide, which turned the single card that makes payment expensive into the card that
//     switched the memo off -- see McDomain/McScaled below for the measurement.
//   * STORE (McReplayable): a MISS's solution is cached only if every source it TAPS can be REPLAYED by
//     the hit path -- i.e. its tap effect is reproduced when we re-set .tapped. Simple lands/dorks/rocks
//     qualify; City of Brass qualifies (its tap_self_damage is replayed on the hit); a DEPLETION land
//     (Sandstone Needle) qualifies since 2026-08-12 -- its tap's only side effect is
//     DecrementDepletionOnTap, which the hit replays exactly (production is counter-independent, and
//     the decrement is relative, so no counter value needs to enter the key). Storage, drip
//     (tap_opponent_lifegain) and Deathrite (gy_land_exile_mana) lands do NOT -- storage/drip mutate
//     counters/opponent life the hit path does not reproduce, and Deathrite's tap EXILES a graveyard
//     land the hit path cannot replay from a tap-set alone -- so a solution tapping one is left
//     unstored (recomputed by the real DFS each time). Negative (unpayable) results are always
//     cacheable (no side effect). A cache MISS always runs the real DFS, so a non-storable solution is
//     still correct; it just is not memoised.
std::uint64_t PayContextDigest();        // ai/ManaPayment.cpp (MTG_MANA_CACHE_VERIFY's store-time context)
std::uint64_t CurrentPlanTraitsHash();   // ai/PlanContext.cpp
namespace {
inline bool ManaCacheEnabled() { static const bool v = EnvOn("MTG_MANA_CACHE", true); return v; }
// THE RAMP-FEED SIDE OUTPUT ON A HIT (MTG_MC_FEED_ALT, DEFAULT ON; =0 is the legacy hit, which drops it).
// MTG_RAMP_FEED_BRANCH runs the DFS twice: a first pass with each ramp filter fed by the fixed pick, and --
// only when that pass FAILS having met a fixed pick with an alternative (g_bt_ramp_feed_alt, set inside the
// DFS) -- a widened pass. The first pass's NEGATIVE was cached, but a hit on it returned before any DFS ran,
// so the flag stayed clear and the widened pass never ran: the same payment PAID on a miss and FAILED on
// every later hit of the same board. BreachingDragonstorm s2023 gi21 d0 T4: Sakashima's Protege {4}{U}{U}
// off {U}{U}{R}{R} floating + Mossfire Valley + Ferrous Lake pays only through the widened pass (one {R}
// into each filter); the executor's own payment missed, paid, and won T4. Under MTG_REAL_PAY_SCRIPT the
// payment script's probe (PlanPaymentScript's apply of the same plan on a copy) solved that board first,
// so the executor's payment was a HIT, failed, and the game cast nothing again (unwon). The search had the
// same hole on every repeated board. A hit now sets the flag the miss would have set.
inline bool McFeedAltOn() { static const bool v = EnvOn("MTG_MC_FEED_ALT", true); return v; }
// EVERY source is replayable (2026-08-14). The store gate used to reject any solution that tapped a
// storage, drip or Deathrite source, on the grounds that a tap-set alone cannot reproduce their side
// effects. That threw away half the work on a deck that plays one: 49.6% of FiveColour's cache misses
// solved a payment, paid for it, and then could not keep the answer (four Deathrite Shamans).
//
// A tap-set alone indeed cannot -- but a tap-set plus the two ORDER-DEPENDENT choices can, and the
// rest resolve themselves if the replay CALLS THE SAME FUNCTIONS the DFS called instead of storing
// deltas. The full side-effect surface of the DFS's activate() is: tapped, DecrementDepletionOnTap,
// storage counter burn, tap_self_damage, graveyard-land exile, opponent drip. Of those:
//   * storage BURN depends on the floating pool at that point in the tap ORDER -- not derivable, so
//     it is recorded per tap (as a counter DELTA, which is also how a partial burn stays partial).
//   * drip depends on which colour branch was taken ({C} mode does not drip) -- recorded as one
//     aggregate amount, exact because life arithmetic is order-independent and only drip moves the
//     opponent's life during a payment.
//   * the graveyard EXILE re-runs ExileGraveyardLandForMana on the hit, which picks the same
//     first-match the DFS's inline copy would pick ON THIS board. That is the point: the key hashes
//     the fuel COUNT, not the graveyard's contents, so two boards with the same count share an entry
//     -- and each replays ITS OWN first land, which is exactly what the DFS would have done to it.
//   * likewise the drip's SIGN: OpponentGainsLife re-reads RemedyActive, so a Tainted Remedy board
//     flips the gain to a loss on the hit path without the key ever having to see the enchantment.
// The rule this rests on: replay by CALLING, not by storing a delta. Anything a replayed function
// reads is then resolved against the state the hit is actually landing on.
struct ManaCacheTap
{
    std::uint64_t desc;   // canonical mode: the source's descriptor (0 in indexed mode)
    int idx;              // indexed mode: battlefield index. canonical mode: RANK within the group
    int storage_burn;     // counters this tap removed (0 for every non-storage source)
    // Prevent Damage: the Permanent::mana_tap_mark this tap recorded (land tap / pain / prevented),
    // replayed onto the hit so the payment's flush sees the same damage events. Per TAP because the
    // events are per tap (Dina drains per event). Always 0 on an unarmed board. The pain it records
    // depends on Purity and on the pay-with-pain mode, both hashed into the key when armed.
    std::uint8_t dmg_mark;
    int life_loss; // observed armed life loss; key admission requires no pre-existing marks
    // The tap's any-colour label (Permanent::mana_flex), replayed onto the hit (0 unless the prepay collects).
    std::uint8_t flex = 0;
};
// SCALING sources -- domain (Faeburrow Elder / Bloom Tender: one mana of each colour among ALL your
// permanents) and scaled (Three Tree City: N of one colour, N = creatures you control). Both read
// board state the per-source key loop below cannot see, because the quantity ranges over permanents
// that are not mana sources at all (a creature's colour, a creature's existence).
//
// This USED to return true from ManaCacheKey -- i.e. one Bloom Tender on the battlefield disabled the
// payment cache for the WHOLE board, every solve, for the rest of the game. That is backwards: a
// domain source is precisely the card that makes payment enumeration expensive (its tap yields 2-5
// mana at once, so it multiplies the orderings the DFS explores), and it was the card that turned the
// memo off. FiveColour's mulligan scout measured the consequence -- Bloom Tender appeared in 78.3% of
// the degenerate (>=30 s) rollouts, Faeburrow Elder its top co-occurrence, worst single rollout 31
// minutes -- and an independent `perf` profile of the depth-matrix tail put mana payment at the top
// of a flat profile from a completely different measurement path.
//
// The fix is the one `reflecting` already uses: don't bail, HASH THE REALISED QUANTITY. Both are
// invariant across a solve (a payment only TAPS permanents -- nothing enters, leaves or changes
// colour), so the value read at key-build time is the value every DFS branch will read, and two
// boards that differ in it get different keys. Everything else these paths touch is already covered:
// ScaledManaFeederMana reads only mana sources' (index, def, tapped) plus graveyard fuel.
// DEFAULT ON; MTG_MANA_CACHE_SCALING=0 restores the old bail-out (kept as the A/B arm that measured
// this, and as the escape hatch if a future scaling source is ever added whose yield is NOT invariant
// under tapping -- that one would have to bail, or hash whatever it does read).
inline bool McScalingHashed()
{ static const bool v = EnvOn("MTG_MANA_CACHE_SCALING", true); return v; }
inline bool McScaledDorkKeyed()
{ static const bool v = EnvOn("MTG_MANA_CACHE_SCALED_DORK", true); return v; }
// THE LENS KEY (MTG_MANA_CACHE_LENS_KEY, DEFAULT ON; =0 restores the unsound key, A/B hatch only). Extraplanar Lens adds
// one mana per matching land tap (LensBonusCount: every Lens whose imprinted name is that land's), but a Lens is no mana
// source, so the key never visited it: a board with one imprinting Lens and one with two (or a Lens not yet imprinted)
// shared a key while the DFS pays them differently. A stale hit is PHANTOM MANA. Extra Turns 25 games (seeds 34000050):
// MTG_MANA_CACHE_VERIFY measured 30,141 stale hits of 3.98M; the line-keep walk (MTG_LINE_KEEP_SEQ_WALK) then "paid"
// {Horn of Greed, Temporal Mastery, Walk the Aeons} (16) off 5 Snow-Covered Islands x 2 Lens (15) on 45 repairs -- a
// replayed Temporal Mastery payment left 3 floating where the board left 2. Folded per land into its descriptor, only
// when some permanent has an imprinted land, so every deck without a Lens keys byte-identically.
inline bool McLensKeyed()
{ static const bool v = EnvOn("MTG_MANA_CACHE_LENS_KEY", true); return v; }
inline bool McDomain(const CardDefinition* d)  { return d && d->params.domain_mana; }
inline bool McScaled(const CardDefinition* d)  { return d && IsScaledManaLand(*d); }

struct ManaCacheEntry
{
    std::uint64_t             verify;
    bool                      payable;
    ManaPool                  produced;    // out_full_pool: the concrete mana the tap set makes
    ManaPool                  leftover;    // out_leftover: the over-production surfaced for floating
    std::vector<ManaCacheTap> taps;
    int                       drip_life;   // total opponent-life amount the solve's drip taps applied
    int                       self_life;   // total tap_self_damage the solve applied (painland taps):
                                           // the OBSERVED delta, because a painland's {C}-mode tap is
                                           // painless and a per-tap replay cannot know which mode paid
    int                       energy_spent; // total {E} the solve's coloured energy-gated taps paid
                                           // (Aether Hub): same observed-delta shape as self_life --
                                           // the entry cannot know which MODE each tap took, and an
                                           // unspent replay would make the Hub an unmetered rainbow
                                           // source (the exact hole its card model warns about)
    // A NEGATIVE first-pass solve that met a ramp filter's fixed feed pick with an alternative
    // (g_bt_ramp_feed_alt). That flag is the solve's one SIDE OUTPUT -- it is what tells the public
    // entry (TapForCostBacktrack) to run the widened second pass -- so a hit must replay it exactly as it
    // replays the taps. See McFeedAltOn.
    bool                      feed_alt = false;
    // The payer's context (PayContextDigest) and the installed plan traits (CurrentPlanTraitsHash) when the
    // solve that filled the entry STARTED (read before the DFS, the same moment a lookup reads them). Set when
    // tier-2 overflow is on (a TIER-2 entry is served only under an identical pair -- see McT2CtxMatch) or under
    // MTG_MANA_CACHE_VERIFY (whose mismatch print says whether the context moved). Never part of the tier-1 key.
    std::uint64_t dbg_pay_ctx = 0, dbg_traits = 0;
    // The WORK the filling solve counted (workctr per-kind deltas: nested payments, state keys, ...). A TIER-2 hit
    // replays it, because with tier 2 absent that lookup is a recompute and the recompute counts it -- and the
    // priced budget / priced ceiling read workctr::t_priced. A tier-1 hit replays nothing (as before). work_known
    // is false when the solve ran under workctr::t_mute (it counted nothing, so the record is not the recompute's);
    // tier 2 refuses such an entry, which is exactly tier 2 being absent.
    std::uint32_t work[workctr::kKinds] = {};
    bool          work_known = true;
};
inline thread_local std::unordered_map<std::uint64_t, ManaCacheEntry> g_mana_cache;
// THE MUTE OVERLAY (Hydras P5). A solve under workctr::t_mute -- the plan caches' priced ledger recomputing what its
// deterministic virtual cache served or replayed, which happens only when the REAL plan cache missed, i.e. depending
// on the shared byte pool and the other workers -- must leave no trace in g_mana_cache: an entry it stored would be hit
// later by COUNTED work, which would then count fewer payments / state keys, so workctr::t_priced (the priced
// ceiling's input) would follow residency (the same batch moved gi 1979 by 148 units between --threads 32 and 8). So
// such a solve reads g_mana_cache, stores into this overlay instead (so the recompute still reuses its own solves),
// and the overlay is emptied when the outermost mute ends (ManaCacheMuteEnd). Never read outside a mute.
inline thread_local std::unordered_map<std::uint64_t, ManaCacheEntry> g_mana_mute;
// TIER-2 OVERFLOW (core/Tier2Overflow.h; MTG_TIER2_OVERFLOW, DEFAULT ON). When the fixed tier-1 allocation
// fills, the wholesale clear SPILLS every entry here instead of dropping it, and a tier-1 miss looks here
// before solving. A hit is PROMOTED back into tier 1 through the same store path a recompute would take, so
// tier-1 contents -- and with them every tier-1 hit and every later clear point -- are exactly what they would
// be had tier 2 refused the entry. Payment charges no units, but the SOLVE counts priced work (nested payments,
// state keys; workctr) that the priced budget and the priced ceiling read, so a tier-2 hit replays the work its
// solve recorded (ManaCacheEntry::work) and charges what the recompute would. (The old claim here -- "kPay is
// counted before the cache, so a hit and a recompute charge the same: nothing" -- missed the solve's own work:
// under MTG_PRICED_BUDGET, MTG_TIER2_OVERFLOW_KB=1 vs default moved 95 of 260 regression jobs, 2026-11-04.)
// THE ONE HAZARD is content: MTG_MANA_CACHE_VERIFY found colour-only differences between a tier-1 hit and a
// fresh solve when the payer context / plan traits had moved since the store (NivMizzetCombo seed 2085 gi83,
// 40 hits). Inside tier 1 that is deterministic; served from a machine-sized tier 2 it would make play depend
// on RAM. So a TIER-2 entry is served only when both context words match the lookup's (the
// MTG_MANA_CACHE_X_TRAITS / _X_PAYCTX folds, applied to tier-2 entries only -- the tier-1 key is untouched).
// USER 2026-11-03: the folds are "okay as long as it is truly isolated and doesn't cause any other changes".
inline long long McEntryBytes(const ManaCacheEntry& e)   // the tier-1 PORTABLE entry size (see the store)
{ return 160 + tier1::kMapNodeB + static_cast<long long>(e.taps.size()) * 24; }
inline thread_local tier2::Overflow<std::unordered_map<std::uint64_t, ManaCacheEntry>, &McEntryBytes>
    g_mana_t2(tier2::kMana);
// Empty tier 1 at its bound: spill into tier 2 when overflow is on, else the legacy wholesale clear.
inline void McTier1Clear()
{
    if (tier2::On()) { g_mana_t2.SpillAll(g_mana_cache); }
    g_mana_cache.clear();
}
// The tier-2 CONTEXT WORD: the payer's context plus the board inputs the tier-1 key is known to miss. A tier-2
// entry is served only when this word (and the plan traits) equal the lookup's. Known tier-1 key holes folded
// here (2026-11-03, MTG_MANA_CACHE_VERIFY on Snow regression d5 s3003 gi27: stored-negative / fresh-positive
// hits with identical payer context and traits):
//   * an ETB-chosen colour (Coldsteel Heart: etb_choose_color -> Permanent::chosen_color) decides what the
//     source can make, and the key's source descriptor does not carry it.
// MTG_TIER2_MANA_CTX (DEFAULT ON; =0 is a DIAGNOSTIC arm only): drop the payer-context and plan-traits halves of
// the match (the X_PAYCTX / X_TRAITS folds), keeping the board-hole folds -- the arm that measures whether those
// two folds are needed for tier-2 purity.
inline bool McT2CtxOn() { static const bool v = EnvOn("MTG_TIER2_MANA_CTX", true); return v; }
inline std::uint64_t McT2PayWord(const GameState& state)
{
    std::uint64_t h = McT2CtxOn() ? PayContextDigest() : 0x7E2ull;
    const int a = state.active_player_index;
    for (std::size_t i = 0; i < state.battlefield.size(); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != a || p.chosen_color < 0) { continue; }
        h ^= (static_cast<std::uint64_t>(i) << 8 | static_cast<std::uint64_t>(p.chosen_color)) + 0x9E3779B97F4A7C15ull
           + (h << 6) + (h >> 2);
        h *= 0xBF58476D1CE4E5B9ull;
    }
    return h;
}
// PER-THREAD BYTE CAP (2026-10-17, Galadriel value-leaf phase C RSS abort). The 500,000-entry bound
// below bounds nothing in BYTES: an entry carries its whole tap set, and a 40-land Galadriel board
// makes ~40 taps per entry (massif: this map + its tap vectors = 15% of one d5 game's heap).
// Per-thread so the clear point is a function of this thread's own game only (no cross-worker
// nondeterminism). MTG_MANA_CACHE_MB (0 = no byte cap); UNSET = min(48, an eighth of the per-worker
// budget).
inline thread_local long long g_mana_cache_bytes = 0;
inline long long ManaCacheByteCap()
{
    static const long long v = []{
        if (std::getenv("MTG_MANA_CACHE_MB") != nullptr)
        { return static_cast<long long>(std::max(0, EnvInt("MTG_MANA_CACHE_MB", 0))) << 20; }
        if (tier1::On()) { return tier1::AllocBytes(tier1::kMana); }   // fixed, machine-independent (Tier1Ledger.h)
        const long long per_worker_mb = membudget::BudgetMb() / std::max(1, membudget::Workers());
        const long long mb = per_worker_mb > 0 ? std::min<long long>(48, std::max<long long>(8, per_worker_mb / 8)) : 48;
        return mb << 20; }();
    return v;
}

// DEFAULT ON; MTG_MANA_CACHE_ALLSRC=0 restores the old McReplayable store gate (simple sources only).
// The A/B arm that measured the Deathrite/storage/drip extension, and the hatch if a future source
// gains a tap effect this replay does not cover.
inline bool McAllSources() { static const bool v = EnvOn("MTG_MANA_CACHE_ALLSRC", true); return v; }

// DEFAULT ON; MTG_MANA_CACHE_LEFTOVER=0 restricts the cache back to the batch-prepay shape only.
//
// The cache used to cover ONE of the engine's two payment questions. TurnSolver's batch prepay ("can
// I afford this whole plan?", out_full_pool) was cached; TapForCostSharedOnce's per-cast fallback
// ("pay this one cost, tell me the leftover", out_leftover, sometimes fed by a ritual's floating
// reserve) was not -- 17.9% of calls but 55% of all payment NODES, re-solved from scratch every time.
//
// Covering it is the right shape for a second reason (user, 2026-08-14): the alternative -- widening
// the batch prepay so it maps the whole turn -- pre-floats all the mana, and pre-floating is actively
// WRONG for a scaling source. Bloom Tender taps for one mana per colour you control, so tapping it up
// front banks TODAY's colour count and throws away the extra mana it would have made after the next
// cast resolves; the same pre-float also spends mana a later phase may want held. Memoising the
// per-cast solves keeps payment lazy and in-order -- each subset paid when it is actually due -- and
// makes the repeats free, which is what was actually expensive.
inline bool McLeftoverShape() { static const bool v = EnvOn("MTG_MANA_CACHE_LEFTOVER", true); return v; }

// ---- CANONICAL (type-multiset) keying -----------------------------------------------------------
// The key used to identify each mana source by BATTLEFIELD INDEX, so two untapped Mountains posed the
// same payment problem under two different keys and a wide board re-solved it once per permutation of
// which copy was which. Measured on FiveColour d3: keying by type instead lifts the hit rate 83.6% ->
// 94.0%, i.e. 2.73x fewer solves -- and since the leftover-shape fix, misses are 100% of payment
// nodes, so that is 2.73x off the payment DFS.
//
// The equivalence is NOT invented here: it is exactly the one the DFS's own identical-sibling collapse
// (s_dup_of_buf) uses -- same def, same chain-eligibility (untapped at entry, unreserved, a dork that
// can tap), same storage counters/hold, same full counters vector. Reusing it is what makes the
// realisation sound, because that collapse is also what guarantees the DFS explores a group's members
// in ASCENDING INDEX order: at any node only the lowest-index currently-untapped member is explorable
// (an earlier untapped member means ci is skipped; an earlier TAPPED member is on the DFS path and
// walked past). So any solution taps a PREFIX of each group.
//
// Realisation therefore needs no type-to-permanent search: sources are put in a canonical order
// (descriptor, then index), and the entry stores tap POSITIONS in that order rather than battlefield
// indices. Two boards sharing a canonical key have identical descriptor multisets, so position p names
// the same descriptor and the same rank within its group on both -- and rank-within-group ascending is
// exactly the prefix the DFS would have taken.
//
// HARD DEPENDENCY: this is only sound while the sibling collapse is ON. With MTG_NO_TAP_DUP_COLLAPSE=1
// the DFS may tap a non-prefix member, so canonical keying disables itself with it.
//
// *** SOUND NOW, BUT DEFAULT OFF: IT COSTS MORE THAN IT SAVES. ***
//
// ROOT CAUSE of the first version's divergence (found 2026-08-15): not the descriptor contents at all,
// but EXPLORATION ORDER. The DFS iterates candidates in battlefield-index order, so two boards with
// the same source MULTISET but a different interleaving explore differently and find different first
// solutions -- [Mountain@1, Island@2] tries the Mountain first, [Island@1, Mountain@2] tries the
// Island -- and for a cost either can pay, a tap-set cached from one is the wrong answer for the
// other. Rare by construction, which is why it showed as 6 diverged games in 1000 at treasure_hunt d0
// and passed a 1,300-game A/B on three other decks.
//
// The fix is to key on the ordered SEQUENCE of descriptors instead of the multiset: same sequence =>
// isomorphic search => same solution, expressed as ordinal positions in the source list. Absolute
// indices still drop out (which is the part that created spurious keys); the interleaving does not.
// Verified: treasure_hunt d0 seed 1001 divergences 6 -> 0, smoke 36/36 with 0 play-changed, and
// identical digests AND per-game logs across a 1,300-game six-config A/B.
//
// But the sequence key only cuts solve nodes -22% (6,584,731 -> 5,116,093), where the unsound multiset
// version cut 72%, and -22% of a ~10% slice does not pay for hashing a descriptor per source on every
// call. Best-of-two at 20 threads, indexed vs canonical: al_d5 -1.4%, fc_d3 +0.8%, ds_d3 +1.7%,
// ds_d5 +2.3%, fc_d5 +2.3%, al_d3 +4.5%. Consistently NEGATIVE.
//
// The 72% is still reachable, but only by canonicalising the DFS's OWN iteration order (sort candidates
// by descriptor rather than by index), which makes the multiset key sound. That changes which solution
// is found, so it is a play change needing a full A/B and a GT rebaseline -- not a byte-identical perf
// edit. Recorded in docs/design/fivecolour-mulligan-and-slow-atom.md section 5c.
//
// DEFAULT FLIPPED TO ON, 2026-09-24. The verdict above is correct for the tree it was taken in and
// STALE for this one: its whole cost side was "hashing a descriptor per source on every call", and
// on 2026-09-08 the caller's separate O(battlefield) source-ordinal pre-pass was folded INTO
// ManaCacheKey's own scan (see `out_ord` above), removing one of the two full battlefield walks from
// every cache HIT. The rejection was never retaken after that. Re-measured, single-threaded, total
// USER cpu, at each deck's own shipped regime -- the two decks the verdict rested on have gone from
// negative to free:
//     FiveColour  best-of-3  35.98s -> 35.62s  (-1.0%; was +0.8% d3 / +2.3% d5)
//     Dragonstorm             4.08s ->  4.06s  (-0.5%; was +1.7% d3 / +2.3% d5)
//     breaching / goblins / angels / antilife / slivers: within +-2%, i.e. run-to-run noise
//     whole smoke matrix, best-of-3 total cpu: 47.55s -> 47.13s
// So there is no longer a deck paying for it, and one deck gains a lot: SNOW, whose intractable
// games are ~50% mana payment because its board carries 13 mana sources of which most are
// interchangeable (4 Arcum's Astrolabe, 4 Coldsteel Heart, 4 Boreal Druid, many identical snow
// basics). Indexed keying gives every permutation of those its own entry, so the same question is
// re-asked under a different labelling. On the ledger's 2nd-worst game (s11011 gi26, d3 unbudgeted):
//     backtracker nodes 347,351,346 -> 141,305,618 (-59%), cache hit 80.5% -> 90.3%, 86.2s -> 69.3s
// -59% here rather than the -22% measured elsewhere, for the same reason: redundancy is a property
// of the BOARD, and Snow's is the most redundant in the suite.
//
// SAFE BY CONSTRUCTION, and verified rather than assumed: the key is sound (same descriptor sequence
// => isomorphic search => same first solution), so this is a pure perf change that cannot move play.
// Checked as digests, not aggregates -- 60/60 suite jobs across 11 decks byte-identical, plus 9/9
// FiveColour repeats. No GT rebaseline is implied; a GT diff from this flag would be a BUG.
//
// MTG_MANA_CACHE_CANON=0 restores indexed keying (the A/B arm that measured all of the above).
inline bool McCanonKey()
{
    static const bool v = EnvOn("MTG_MANA_CACHE_CANON", true);
    return v;
}
inline bool McSimpleTap(const CardDefinition* d)
{ return d && !d->params.storage_land && d->params.tap_opponent_lifegain == 0
           && !d->params.gy_land_exile_mana; }

// Scan the active player's mana sources ONCE: build the 128-bit key (k1,k2) AND the global gate.
// Returns false (caller skips the cache) if a state-dependent source is present.
//
// `out_ord` / `out_nsrc` (2026-09-08): the SOURCE-ORDINAL map the caller used to build in its own
// separate O(battlefield) pre-pass, with a LookupCached per permanent -- over the identical source
// predicate this loop already applies. On EldraziDisplacerFlicker that pre-pass ran 85.4M times per
// game (every greedy stranding enters the backtracker) and 99.8% of those were cache HITS that never
// needed the map at all: only a MISS reads it. Folding it into this scan removes one of the two
// full battlefield walks from every hit. nullptr -> not produced (the pre-pass's old callers).
inline bool ManaCacheKey(const GameState& state, const ManaCost& cost, bool for_creature,
                         std::uint64_t reserved_mask, int untapped_max,
                         bool want_leftover, bool want_full_pool, const ManaPool& floating,
                         std::uint64_t& k1, std::uint64_t& k2,
                         std::vector<std::uint64_t>* out_desc,
                         std::vector<int>* out_ord = nullptr, int* out_nsrc = nullptr)
{
    // A payment may carry an announced spell and a copied visibility latch.
    // This compact replay cache does not encode that transient rules state.
    if (state.casting_library_mask != 0) { return false; }
    // Old cached tap-set replay does not own current-combat source membership.
    // Decline all cache tiers until their source transitions carry that receipt.
    for (const auto& permanent : state.battlefield)
    { if (permanent.declared_attack_member) { return false; } }
    auto mix = [](std::uint64_t& h, std::uint64_t v){ h ^= v; h *= 1099511628211ull; h ^= h >> 29; };
    std::uint64_t h1 = 1469598103934665603ull, h2 = 14695981039346656037ull;
    // Entries carry observed life deltas. Locks are live controller state, even
    // on an unarmed board or for an Emperion stolen from the opponent.
    const auto locks = lifechange::Snapshot(state);
    if (locks.mask != 0)
    {
        mix(h1, 0x11FEC10C01ull ^ locks.mask);
        mix(h2, 0x11FEC10C02ull ^ locks.mask);
    }
    // A tap entry stores fresh event totals. Do not merge/replay a cached solve
    // into a payment that already carries historical damage and life loss.
    if (state.dmg_events_armed)
    {
        for (const Permanent& p : state.battlefield)
        { if (p.mana_tap_mark != 0 || p.mana_tap_life_loss != 0) { return false; } }
    }
    // Any flag that changes the BACKTRACKER'S ANSWER for the same board+cost must be hashed into
    // the key: the cache is thread_local and outlives a batch job switch, so in a mixed-arm pooled
    // batch (per-job heurarm flags) a worker would otherwise replay one arm's solve inside the
    // other arm's games -- measured 2026-09-01 as a NONDETERMINISTIC control-arm corruption the
    // moment MTG_FILTER_FEED_STRICT jobs shared a pool with control jobs (the statedump instrument
    // localised it: per-job inputs clean, results still moved). heurarm::Flag is per-thread and
    // per-job, so reading it here keys each job's entries to its own arm.
    mix(h1, FilterFeedStrictOn() ? 0x9e3779b97f4a7c15ull : 0ull);
    // Same rule for MTG_PAY_PAIN_LAST's painless-first pass: it picks WHICH payable assignment the solve
    // returns, so an arm's entries must not replay into the other arm's games. Folded only when ON, so
    // the =0 arm's keys are the historical ones bit for bit.
    if (PayPainLastOn()) { mix(h1, 0x5041494E4C415354ull); }
    // Same rule, second offender (2026-09-05, batch-pool-contamination.md sightings 3-5): a drip
    // land's stored solution records the OBSERVED opponent-life delta -- tap_opponent_lifegain x
    // gamesetup::OpponentHeads(), a PER-JOB global -- so an entry stored under one job's heads
    // replays the wrong gift in another job's games. The 2HG gate (2026-09-04) is what first put
    // heads=1 and heads=2 jobs of the SAME deck (identical board keys) in one pool; only antilife
    // flipped because only it plays drip lands in both configs. Constant within a job -> this fold
    // is byte-identical for every single-config run; mixed-heads pools stop sharing entries.
    mix(h2, 0xD21'4EAD5ull + static_cast<std::uint64_t>(gamesetup::OpponentHeads()));
    // BLOOD SUN (G7): the same board solves differently under it -- City of Brass's triggered ping is gone, so a
    // stored solve's self_life must not replay across a Blood Sun entering or leaving. Folded only under the deck
    // stamp, so every other deck's keys are the historical ones bit for bit.
    if (state.deck_has_land_ability_loss && LandNonManaAbilitiesSuppressed(state)) { mix(h1, 0xB100D5'00ull); }
    // LAYER-4 LAND-TYPE GRANT (Prismatic Omen / Urborg; LandTypeGrantMask): the grantor is not a mana source, so the
    // per-source walk below cannot see it, yet it changes every land's colours. Same board, same untapped Forests,
    // before and after an Omen resolves: different answers. The grant is uniform over the payer's lands, so the
    // controller's mask is the whole term. Folded only under the deck stamp: every other deck's keys are unchanged.
    if (state.deck_has_land_type_grant)
    {
        if (const int g = LandTypeGrantMask(state, state.active_player_index))
        { mix(h1, 0x1A2D7'9E00ull ^ static_cast<std::uint64_t>(g)); }
    }
    // PREVENT DAMAGE (armed only -- unarmed keys are unchanged). A stored solve records the OBSERVED
    // pain (self_life) and per-tap damage marks, and both depend on two things the source scan below
    // cannot see: whether Purity prevents the pain, and whether this solve paid generic pips with the
    // damaging mode (g_bt_pay_with_pain). Hash both. And a WON game (opponent dead, us alive) takes
    // no pain at all (the won-lock), so its solves must neither be stored nor replayed into a live
    // game: skip the cache there -- the cache is thread_local and outlives the game.
    if (state.dmg_events_armed)
    {
        if (dmgev::WonLocked(state)) { return false; }
        mix(h1, 0xDA3A6E0000ull
                | (dmgev::PurityProtects(state, state.active_player_index) ? 1ull : 0ull)
                | (g_bt_pay_with_pain ? 2ull : 0ull));
        // ...and the pain-aware policy's damage room (dmgev::PainAwarePay): the solve prunes on it.
        // 0 when no policy is live (the lever off), so those keys are exactly the historical ones.
        if (dmgev::t_pay_cap.live)
        { mix(h2, 0xCA9ull ^ (dmgev::PaymentCapKey(state, state.active_player_index) << 12)); }
    }
    // Canonical mode collects one descriptor per source and hashes the SORTED multiset; indexed mode
    // hashes the sequence as it stands. `canon` holds (descriptor, index) so the sort is stable on
    // index -- which is what makes position p mean "rank within its group" and match the DFS's
    // ascending-index prefix rule.
    // Canonical mode combines the per-source descriptors COMMUTATIVELY (two independent 64-bit sums),
    // so the multiset is order-free with no sort -- a sort here cost more than the solves it saved on
    // low-redundancy boards (Dragonstorm measured 2-3% SLOWER). `out_desc` receives one descriptor per
    // battlefield slot so the store/hit paths can rank a source within its group by a single scan.
    const bool canon = (out_desc != nullptr);
    if (canon) { out_desc->assign(state.battlefield.size(), 0ull); }
    const int active = state.active_player_index;
    const int n = static_cast<int>(state.battlefield.size());
    // LAND AURAS (Wild Growth / Overgrowth / Fertile Ground / Trace of Abundance): the DFS credits
    // an enchanted land's bonus when the host taps (activate()'s LandAuraAddToPool), so the host's
    // yield AND colours depend on what is attached -- state the per-source (index, def, tapped)
    // fields cannot see. That made the aura the last uncovered member of the "latent stale-hit
    // hole" list below: a speculative attach (SubsetPayableWithFilters' is_aura branch, CheckLine's
    // host retry, ApplyPlanDirect after an Aura cast resolves) changes the answer between two
    // solves that otherwise share a key. USER-found twice on EDF, 2026-09-07: s3 gi2 T2 "can't pay
    // {1}{G} for Living Wish" off an Adarkar Wastes carrying a fresh Trace (the aura-less pick-0
    // retry cached the negative), and s6 T3's committed Overgrowth cast silently DROPPED (turn 2
    // had cached "{2}{G} unpayable" on the pre-Fertile-Ground board; turn 3's key looked
    // identical). One pass collects a commutative per-host fold (attach order cannot matter -- the
    // bonus is additive); the source loop folds it into each land's descriptor below. Every
    // aura-less deck leaves the list empty and keys byte-identically (creature auras are filtered
    // by is_land_aura, and a bare permanent has aura_attached_to == 0).
    static thread_local std::vector<std::pair<int, std::uint64_t>> s_aura_fold;  // (host m_number, fold)
    s_aura_fold.clear();
    bool any_lens = false;   // THE LENS KEY (McLensKeyed): some permanent (either side) has imprinted a land
    for (int i = 0; i < n; ++i)
    {
        const Permanent& ap = state.battlefield[i];
        if (!ap.lens_imprinted_land.empty()) { any_lens = true; }
        if (ap.aura_attached_to == 0 || ap.pay_sac_eaten) { continue; }
        const CardDefinition* ad = CardDatabase::Instance().LookupCached(ap.card);
        if (!ad || !ad->params.is_land_aura || ad->params.land_aura_extra_mana <= 0) { continue; }
        std::uint64_t ah = 0xA02A'11ull
                         + static_cast<std::uint64_t>(ad->params.land_aura_extra_mana) * 131ull;
        // Per PERMANENT (LandAuraProducesFor): a U-locked and a G-locked Utopia Sprawl pay different
        // costs, so they must not share a cached verdict. Identical to the raw list for every other aura.
        const std::vector<Color>& aprod = LandAuraProducesFor(*ad, ap);
        if (aprod.empty()) { ah ^= 0x3F00ull; }   // "any colour" (wild)
        else
        {
            for (Color c : aprod)
            { ah ^= (0x100ull << (static_cast<int>(c) & 15)); }
        }
        ah *= 0x9E3779B97F4A7C15ull;
        bool merged = false;
        for (auto& e : s_aura_fold)
        { if (e.first == ap.aura_attached_to) { e.second += ah; merged = true; break; } }
        if (!merged) { s_aura_fold.push_back({ ap.aura_attached_to, ah }); }
    }
    // MANA REFLECTION (TapManaMultiplier): a doubled board pays what an undoubled one cannot, so every source's
    // descriptor carries m (below). 1 -- and no mix -- for every deck without a doubler.
    const int tap_m_key = state.deck_has_tap_doubler ? TapManaMultiplier(state, active) : 1;
    // GLOBAL LAND-TAP BONUSES (Vernal Bloom / Gauntlet of Power / Nissa's static): the same stale-hit
    // hole as the Auras above, from a permanent attached to nothing -- a pre-Bloom and a post-Bloom board
    // with the same untapped Forests would otherwise share a key and replay a cached "unpayable". Fold
    // each own land's TYPED bonus into that land's entry (distinct tag from the Aura terms). Every deck
    // without such a source (GameState::deck_has_land_tap_bonus clear) keys byte-identically.
    if (AnyLandTapBonusLive(state, active))
    {
        for (int i = 0; i < n; ++i)
        {
            const Permanent& q = state.battlefield[i];
            if (q.controller_index != active || !q.card.IsLand()) { continue; }
            ManaPool b;
            LandTapBonusAddToPool(b, state, q);
            if (b.Total() <= 0) { continue; }
            std::uint64_t th = 0x7A9B'0E05ull;
            th = th * 31ull + static_cast<std::uint64_t>(b.white);
            th = th * 31ull + static_cast<std::uint64_t>(b.blue);
            th = th * 31ull + static_cast<std::uint64_t>(b.black);
            th = th * 31ull + static_cast<std::uint64_t>(b.red);
            th = th * 31ull + static_cast<std::uint64_t>(b.green);
            // A mirrored bonus (Mirari's Wake) is not in the five colours on a land that chooses its type (`wild`) or
            // makes {C}: without these terms one Wake and two Wakes would share a key. Zero for every fixed-colour
            // source, so every other deck keys byte-identically.
            if (b.colorless > 0 || b.wild > 0)
            { th = (th * 31ull + static_cast<std::uint64_t>(b.colorless)) * 31ull + static_cast<std::uint64_t>(b.wild); }
            th *= 0x9E3779B97F4A7C15ull;
            bool merged = false;
            for (auto& e : s_aura_fold)
            { if (e.first == q.card.m_number) { e.second += th; merged = true; break; } }
            if (!merged) { s_aura_fold.push_back({ q.card.m_number, th }); }
        }
    }
    int gy_fuel = -1;       // lazy, hashed once on the first Deathrite-style source
    int energy_fuel = -1;   // lazy, hashed once on the first energy-gated source (Aether Hub)
    int drip_useful = -1;   // lazy, hashed once on the first drip source
    bool domain_done = false;   // lazy, hashed once on the first domain source (Elder / Bloom Tender)
    bool scaled_done = false;   // lazy, hashed once on the first scaled source (Three Tree City)
    bool devotion_done = false; // lazy, hashed once on the first devotion land (Nykthos; Beasts F)
    bool selfdmg_done = false;  // lazy, hashed once on the first damaging source (Wild Pair B5)
    if (out_ord) { out_ord->assign(state.battlefield.size(), -1); }
    int nsrc = 0;
    // Resolved once for the whole walk, the same shape the payer uses (and free for every deck
    // without a grant source -- GameState::deck_has_mana_grant).
    const ManaGrant grant = LiveManaGrant(state, active);
    // The legacy scaling bail-out (below) SETS this instead of returning immediately, so the source
    // ordinals the caller asked for are still counted over the whole board -- the pre-pass it
    // replaces had no such early exit. Hashing is skipped from that point on (the key is discarded
    // with the `false` return anyway), so the returned verdict is unchanged.
    bool scaling_bail = false;
    for (int i = 0; i < n; ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != active) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (!d)
        {
            // BRIGHTCAP BADGER'S GRANT -- must move in LOCKSTEP with the payer's predicate
            // (ManaPayment.cpp's source loop). This key hashes one entry per MANA SOURCE, so if the
            // payer learns to tap granted Saprolings and this walk does not, two boards that pay
            // differently collapse to the same key and the cache returns another board's answer.
            // No new hash TERM is needed: the granted bodies simply enter the hashed sequence,
            // carrying the synthetic face's stable pointer below.
            if (!GrantReaches(grant, p) || !GrantedBodyCanTap(grant, p, state.battlefield)) { continue; }
            d = &GrantFaceFor(grant, p);
        }
        else if (!IsBaselineManaSource(*d) && !IsPaySacSource(*d)
                 && (GrantDefinedPayOn() ? GrantReaches(grant, p) : EquipGrantReaches(grant, p))
                 && GrantedBodyCanTap(grant, p, state.battlefield))
        {
            // A granted real card (Paradise Mantle's host, a Badger-granted Fungus card) --
            // lockstep with the backtracker's source list above.
            d = &GrantFaceFor(grant, p);
        }
        if (!(d->tmpl == CardTemplate::BasicLand || d->tmpl == CardTemplate::ManaDork
              || d->params.mana_rock || IsPaySacSource(*d))) { continue; }   // §2a
        if (out_ord) { (*out_ord)[static_cast<std::size_t>(i)] = nsrc; }
        ++nsrc;
        // Domain source: its yield IS the colour domain -- the set of colours among every permanent
        // you control, most of which this loop never visits. Hash the realised SET (not a count: two
        // boards with two colours each pay different pips), once, exactly as `reflecting` does below.
        if ((McDomain(d) || McScaled(d)) && !McScalingHashed()) { scaling_bail = true; }  // legacy bail-out
        // The replay entry records tapped sources but not WHICH mode of a counter
        // land was used. A spent Tendo/Vivid still taps for its base colour, so
        // replaying a cached tap could remove a counter that the real payment kept.
        if (d->params.enters_with_mana_counters > 0) { scaling_bail = true; }
        // Target legality and the ordered physical host alternatives are not part
        // of the old tap-list replay key. Decline it for legacy untappers until
        // the complete mode/host transition is keyed and replayed.
        if (!d->params.mana_requires_land_subtype.empty() || d->params.untap_target_land)
        { scaling_bail = true; }
        if (scaling_bail) { if (!out_ord) { return false; } continue; }
        if (McDomain(d) && !domain_done)
        {
            domain_done = true;
            const std::vector<Color>& dom = DomainColors(state, active);
            mix(h1, 0xD0'A1'11ull); mix(h2, 0xD0'A1'22ull);
            for (Color c : dom)
            { mix(h1, static_cast<std::uint64_t>(c) + 1);
              mix(h2, (static_cast<std::uint64_t>(c) + 1) * 0xC2B2AE3D27D4EB4Full); }
        }
        // Scaled source: N = creatures you control, again mostly permanents this loop skips. The
        // feeder side (which sources can pay the {2}) is already keyed -- it reads only mana sources.
        // Nykthos (Beasts F): its yield is PER COLOUR (devotion to the chosen colour), so the max alone would let two
        // boards with the same best devotion but a different red (or white, ...) devotion share a key while the DFS
        // pays them differently -- every one of the five counts is hashed, once, on its own term. Param-gated: no
        // other scaled land is a devotion land, so its key below is unchanged.
        if (McScaled(d) && IsDevotionManaLand(*d) && !devotion_done)
        {
            devotion_done = true;
            int dev[5];
            DevotionAllColors(state, p.controller_index, dev);
            mix(h1, 0xDE'70'01ull); mix(h2, 0xDE'70'02ull);
            for (int c = 0; c < 5; ++c)
            {
                const std::uint64_t v = static_cast<std::uint64_t>(dev[c]) * 8 + static_cast<std::uint64_t>(c);
                mix(h1, 0xDE'70'10ull + v); mix(h2, (v + 1) * 0xC2B2AE3D27D4EB4Full);
            }
        }
        else if (McScaled(d) && !IsDevotionManaLand(*d) && !scaled_done)
        {
            scaled_done = true;
            const std::uint64_t nc = static_cast<std::uint64_t>(ScaledManaCreatureCount(state, &p));
            mix(h1, 0x5CA1'ED'01ull + nc); mix(h2, 0x5CA1'ED'02ull ^ (nc << 24));
        }
        const std::uint64_t di = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(d));
        // In canonical mode every per-source field below goes into a DESCRIPTOR instead of straight
        // into the running hash, and the index is deliberately excluded (that is the whole point).
        // `dh` shadows the h1/h2 writes so the two modes stay one code path.
        std::uint64_t dh = 1469598103934665603ull;
        auto smix = [&](std::uint64_t a, std::uint64_t b)
        { if (canon) { mix(dh, a); } else { mix(h1, a); mix(h2, b); } };
        if (!canon) { mix(h1, static_cast<std::uint64_t>(i)); mix(h2, static_cast<std::uint64_t>(i) * 0x9E3779B97F4A7C15ull); }
        smix(di, di ^ 0xD1B54A32D192ED03ull);
        if (tap_m_key > 1)
        { smix(0x7A9D'0B1Eull + static_cast<std::uint64_t>(tap_m_key), 0x7A9D'0B1Full ^ (static_cast<std::uint64_t>(tap_m_key) << 18)); }
        // A life-cost source's eligibility changes with life, and cached self-life deltas
        // must never replay a payment that was affordable only on another board.
        if (d->params.tap_is_life_payment)
        {
            const std::uint64_t life = static_cast<std::uint64_t>(state.players[active].life);
            smix(0x11FEC057ull ^ life, 0x11FEC057ull + life);
        }
        // WILD PAIR B5: a DAMAGING source's solve depends on more than the source list. Its stored self_life is the
        // OBSERVED delta, which Gisela's halving and Elderscale's floor (a non-source permanent; the floor reads our
        // life) shape, and on an own-death deck its payability reads our life (dmgev::ManaTapKillsUs). Hash
        // dmgev::PaymentSelfDamageContext once (0 -- nothing hashed, keys unchanged -- on every deck with neither own
        // death nor a replacement stamp, on an armed board, or with no untapped damaging source), and per damaging
        // source its EFFECTIVE damage on a type-protection deck (Serra's Emissary on Land makes Ancient Tomb free).
        if (d->params.tap_self_damage > 0 && !d->params.tap_is_life_payment)
        {
            if (!selfdmg_done)
            {
                selfdmg_done = true;
                const std::uint64_t w = dmgev::PaymentSelfDamageContext(state, active);
                if (w != 0) { mix(h1, 0x5E1FDA30ull ^ w); mix(h2, 0x5E1FDA31ull + w * 0x9E3779B97F4A7C15ull); }
            }
            if (state.deck_has_type_protection)
            {
                const std::uint64_t ed = static_cast<std::uint64_t>(EffectiveTapSelfDamage(state, *d)) + 1;
                smix(0x5E1FDA40ull ^ ed, 0x5E1FDA41ull + ed);
            }
        }
        smix(p.tapped ? 1ull : 2ull, p.tapped ? 3ull : 5ull);
        // SCALED MANA DORK YIELD (Priest of Titania / Elvish Archdruid: the live Elf count; Accomplished
        // Alchemist: life gained this turn). The DFS taps it for ScaledDorkCount, and the untap-burst
        // branch (Wirewood Lodge) re-reads that yield on a TAPPED one -- state outside (def, tapped):
        // a non-source Elf (Wellwisher, a Genesis Wave'd creature, an Elf that died in a line) or a
        // mid-turn life gain changes the answer without touching any source the key sees. Unfolded,
        // an entry stored at one count replayed at another -- MTG_MANA_CACHE_VERIFY measured 7,937
        // stale hits while playing ONE SelesnyaLifegain d3 game (e.g. stored "payable, 9-mana pool",
        // fresh UNPAYABLE). A stale positive is PHANTOM MANA, in the real game too: smoke d3 s1001
        // gi74 cast Ageless Entity + Elvish Archdruid (8) off a T4 board that makes at most 7. And
        // because the cache is thread_local and outlives a game and a batch job, which stale entries
        // a game met depended on which games had shared its worker: the pooled-suite-only Selesnya
        // play flicker (docs/design/analysis-Bruna.md, "flicker"). The burst also needs
        // the tapped dork to be able to tap again (CanTapNow; a sick one is skipped), which the
        // untapped-only eligibility fold below does not cover, so a TAPPED scaled dork folds it too.
        // Only scaled dorks reach this -> every deck without one keys byte-identically.
        // DEFAULT ON; MTG_MANA_CACHE_SCALED_DORK=0 restores the unsound key (A/B hatch only).
        if (McScaledDorkKeyed() && d->tmpl == CardTemplate::ManaDork && IsScaledManaDork(*d))
        {
            const std::uint64_t y = static_cast<std::uint64_t>(ScaledDorkCount(state, active, *d));
            smix(0x5CA1'ED'D0'01ull + y * 0x9E3779B97F4A7C15ull, 0x5CA1'ED'D0'02ull ^ (y << 20));
            if (p.tapped)
            {
                const bool ct = CanTapNow(p, state.battlefield);
                smix(ct ? 0x5CA1'ED'D0'11ull : 0x5CA1'ED'D0'12ull, ct ? 0x5CA1'ED'D0'13ull : 0x5CA1'ED'D0'15ull);
            }
        }
        // A fresh-hold-EXEMPT Treasure (MTG_ETB_TREASURE_SPEND) pays where a held fresh one does not
        // (PaySacSpendableNow), so the two must key apart. Mixed only when set -> byte-identical
        // keys for every deck that never makes an enter-trigger / Larcenist Treasure.
        if (p.fresh_hold_exempt) { smix(0xF4E5'01ull, 0xF4E5'02ull); }
        // Attached land Auras change this host's yield/colours (see the s_aura_fold pass above).
        if (!s_aura_fold.empty() && p.card.IsLand())
        {
            for (const auto& e : s_aura_fold)
            { if (e.first == p.card.m_number) { smix(e.second, e.second * 0xC2B2AE3D27D4EB4Full); break; } }
        }
        // ...and the Lens bonus this land's tap adds (see McLensKeyed).
        if (any_lens && p.card.IsLand() && McLensKeyed())
        {
            const std::uint64_t lb = static_cast<std::uint64_t>(LensBonusCount(state, p));
            if (lb > 0) { smix(0x1E45'01ull + lb * 0x9E3779B97F4A7C15ull, 0x1E45'02ull ^ (lb << 22)); }
        }
        // Chain-eligibility and the FULL counters vector -- the remaining two components of the
        // sibling collapse's equivalence. Counters matter because a tap DECREMENTS a depletion
        // counter: two Sandstone Needles on different counts are not interchangeable even though
        // production is counter-independent, and the indexed key never had to say so (same index =>
        // same permanent). Ineligible sources (tapped/reserved/sick dork) keep their own descriptor;
        // they are never tapped, so they only ever affect the key, never the tap-set.
        // CanTapNow is the single most expensive read in this loop, so compute it ONCE per source and
        // share it between the eligibility bit here and the dork-eligibility mix below. The first cut
        // called it twice per dork per key build, which is a large part of why canonical keying showed
        // no wall gain despite -22% solve nodes.
        int dork_elig = -1;   // -1 = not a dork / not needed
        if (canon)
        {
            if (!p.tapped && d->tmpl == CardTemplate::ManaDork)
            { dork_elig = CanTapNow(p, state.battlefield) ? 1 : 0; }
            const bool elig = !p.tapped && !((reserved_mask >> i) & 1ull) && dork_elig != 0;
            mix(dh, elig ? 0xE11Cull : 0xE11Dull);
            mix(dh, static_cast<std::uint64_t>(p.counters.size()));
            for (const Counter& ctr : p.counters)
            { mix(dh, static_cast<std::uint64_t>(ctr.type) * 1000003ull + static_cast<std::uint64_t>(ctr.count)); }
            mix(dh, static_cast<std::uint64_t>(p.storage_counters) * 2 + (p.storage_hold_this_turn ? 1ull : 0ull));
        }
        // Per-source DYNAMIC state the DFS reads that (i, def, tapped) does not capture. Each of
        // these was a latent stale-hit hole: two boards identical in (i, def, tapped) but differing
        // in one of the fields below solve DIFFERENTLY, so they must not share a key.
        if (!p.tapped)
        {
            // Dork tap-eligibility (summoning sickness / temp_haste / lord+equip haste): the worker's
            // is_src gates a ManaDork on CanTapNow, which an Expedite mid-turn or an untap-step
            // sickness flip changes without touching (def, tapped) -- the Mirrorwing case.
            if (d->tmpl == CardTemplate::ManaDork)
            {
                const bool elig = (dork_elig >= 0) ? (dork_elig != 0) : CanTapNow(p, state.battlefield);
                smix(elig ? 0xE119'01ull : 0xE119'02ull, elig ? 0xE119'03ull : 0xE119'05ull);
            }
            // Storage battery: burst amount = all counters, and StorageSourceLive gates on
            // counters>0 + the hold flag, so a charged vs uncharged (or held) Bazaar must key apart --
            // otherwise a stored negative goes stale when the battery charges.
            if (d->params.storage_land)
            {
                smix(0x570'1ull + static_cast<std::uint64_t>(p.storage_counters) * 2
                       + (p.storage_hold_this_turn ? 1ull : 0ull),
                     0x570'2ull ^ (static_cast<std::uint64_t>(p.storage_counters) << 8)
                       ^ (p.storage_hold_this_turn ? 0x100000ull : 0ull));
            }
        }
        // Deathrite (gy_land_exile_mana): production is gated on GraveyardLandFuel > 0, and each tap
        // consumes one fuel -- graveyard state the source loop cannot see. Hash the fuel count once.
        if (d->params.gy_land_exile_mana && gy_fuel < 0)
        {
            gy_fuel = GraveyardLandFuel(state, active);
            mix(h1, 0x6F'F1ull + static_cast<std::uint64_t>(gy_fuel));
            mix(h2, 0x6F'F2ull ^ (static_cast<std::uint64_t>(gy_fuel) << 16));
        }
        // Aether Hub (energy_per_colored_tap): exactly the Deathrite shape. The coloured mode is
        // gated on a PLAYER resource the source loop cannot see, and each coloured tap consumes
        // one -- so without this a cached solution would replay a coloured Hub tap on a board with
        // no energy left. Hashed once, on the first energy-gated source.
        if (d->params.energy_per_colored_tap > 0 && energy_fuel < 0)
        {
            energy_fuel = state.players[active].energy_counters;
            mix(h1, 0xE9'E71ull + static_cast<std::uint64_t>(energy_fuel));
            mix(h2, 0xE9'E72ull ^ (static_cast<std::uint64_t>(energy_fuel) << 16));
        }
        // Drip land (Grove of the Burnwillows): the worker's branch ORDER depends on the provider's
        // OpponentLifegainUseful(state) -- state outside (def, tapped) -- so the found solution (its
        // colour composition) can differ across boards that otherwise share a key. Hash the bit once.
        if (d->params.tap_opponent_lifegain > 0 && drip_useful < 0)
        {
            drip_useful = ResolveProvider(state).OpponentLifegainUseful(state, active) ? 1 : 0;
            mix(h1, drip_useful ? 0xD21'B1ull : 0xD21'B2ull);
            mix(h2, drip_useful ? 0xD21'B3ull : 0xD21'B5ull);
        }
        // Reflecting source (Reflecting Pool): its produces = union of the controller's OTHER lands'
        // colours (state-dependent). Hash that exact effective colour set so two boards where it can
        // make different colours get different keys -> byte-identical replay.
        // (The Grey Havens' graveyard-legend colours are state-dependent the same way.)
        if (d->params.reflecting || d->params.mana_colors_of_graveyard_legends
            || !d->params.mana_colors_of_controlled_subtype.empty())
        {
            const std::vector<Color>& rc = EffectiveProduces(state, active, *d);
            smix(0xEFEC71'11ull, 0xEFEC71'22ull);
            for (Color c : rc)
            { smix(static_cast<std::uint64_t>(c) + 1,
                   (static_cast<std::uint64_t>(c) + 1) * 0x9E3779B97F4A7C15ull); }
        }
        // ORDERED, not commutative -- and that is the whole correctness argument. The multiset version
        // was unsound: the DFS iterates candidates in BATTLEFIELD-INDEX order, so two boards with the
        // same source multiset but a different INTERLEAVING explore differently and find different
        // first solutions ([Mountain@1, Island@2] tries Mountain first; [Island@1, Mountain@2] tries
        // Island first), and a tap-set cached from one is simply the wrong answer for the other.
        // Hashing the SEQUENCE of descriptors keeps exploration order in the key while still dropping
        // the absolute indices, which is the part that was creating spurious keys.
        if (canon) { (*out_desc)[i] = dh; mix(h1, dh); mix(h2, dh * 0x9E3779B97F4A7C15ull); }
    }
    if (out_nsrc) { *out_nsrc = nsrc; }
    if (scaling_bail) { return false; }
    auto mixcost = [&](std::uint64_t& h){
        mix(h, static_cast<std::uint64_t>(cost.generic));
        mix(h, static_cast<std::uint64_t>(cost.white) | (static_cast<std::uint64_t>(cost.blue) << 16)
             | (static_cast<std::uint64_t>(cost.black) << 32) | (static_cast<std::uint64_t>(cost.red) << 48));
        mix(h, static_cast<std::uint64_t>(cost.green) | (static_cast<std::uint64_t>(cost.colorless) << 16));
        mix(h, static_cast<std::uint64_t>(cost.has_x ? 1 : 0) | (static_cast<std::uint64_t>(cost.x_pips) << 8)
             | (static_cast<std::uint64_t>(cost.hybrid_count) << 16));
        mix(h, static_cast<std::uint64_t>(cost.hybrid_pair[0]) | (static_cast<std::uint64_t>(cost.hybrid_pair[1]) << 8)
             | (static_cast<std::uint64_t>(cost.hybrid_pair[2]) << 16) | (static_cast<std::uint64_t>(cost.hybrid_pair[3]) << 24));
        mix(h, static_cast<std::uint64_t>(cost.hybrid_pair[4]) | (static_cast<std::uint64_t>(cost.hybrid_pair[5]) << 8));
        mix(h, for_creature ? 1ull : 0ull);
        // SUBTYPE-RESTRICTED MANA (Giada) -- the rule this file states in bold above: any flag that
        // changes the BACKTRACKER'S ANSWER for the same board+cost must be hashed into the key.
        // With an Angel-only source on the battlefield, "pay {W}{W}" is payable for an Angel and may
        // not be for a Human Cleric of the identical cost, so a solve cached while paying for one
        // must not replay for the other -- that would be a board-identical, cost-identical,
        // nondeterministic corruption of exactly the class already on record here.
        //
        // GATED TWICE, and the second gate is the one that matters. HasSubtypeRestrictedMana() is a
        // property of the loaded cards.json, which now CONTAINS Giada -- so it is true for EVERY
        // deck, and gating on it alone would re-key every deck's mana cache. That is not a slowdown
        // to shrug at: this memo's sharing pattern is load-bearing under a node budget, and the
        // repo has already measured a supposedly result-neutral cache flag that moved play. So the
        // fold additionally requires a restricted source to be ON THE BATTLEFIELD -- precisely when
        // the answer can differ -- leaving every board that has never seen one bit-for-bit
        // unchanged, Angels included until a Giada actually lands.
        bool board_has_restricted = false;
        // BIG-SPELL-ONLY MANA (Troyan) -- the same rule: with such a source on the battlefield the
        // answer for one board+cost differs between a 5+ spell and a small one (or an ability), so
        // the source's verdict for THIS payment is folded below. Found in the same walk; boards that
        // never hold one key exactly as before.
        const CardParams* board_big = nullptr;
        if (CardDatabase::Instance().HasSubtypeRestrictedMana())
        {
            for (const Permanent& bp : state.battlefield)
            {
                const CardDefinition* bd = CardDatabase::Instance().LookupCached(bp.card);
                if (bd == nullptr) { continue; }
                if (!bd->params.mana_only_subtype.empty()) { board_has_restricted = true; }
                if (board_big == nullptr && BigSpellOnlySource(bd->params)) { board_big = &bd->params; }
                if (board_has_restricted && board_big != nullptr) { break; }
            }
        }
        else
        {
            for (const Permanent& bp : state.battlefield)
            {
                const CardDefinition* bd = CardDatabase::Instance().LookupCached(bp.card);
                if (bd != nullptr && BigSpellOnlySource(bd->params)) { board_big = &bd->params; break; }
            }
        }
        if (board_big != nullptr)
        { mix(h, BigSpellManaUsable(*board_big, 3) ? 0xB16B16ull : 0xB16B17ull); }
        // SECLUDED COURTYARD'S ABILITY CLAUSE (colored_creature_ability_ok): since the backtracker
        // honours it under the creature-ability context (the greedy always did), a creature source's
        // ability and any other non-creature payment of the same cost can get different answers -- so
        // that context is part of the key. Mixed ONLY for a creature-ability payment with such a land
        // on the battlefield, so every other payment keys exactly as before.
        if (PayingCreatureAbility() && !for_creature)
        {
            for (const Permanent& bp : state.battlefield)
            {
                const CardDefinition* bd = CardDatabase::Instance().LookupCached(bp.card);
                if (bd != nullptr && bd->params.colored_creature_ability_ok)
                { mix(h, 0xC0A7Bull); break; }
            }
        }
        // A TYPED CAVERN (colored_creature_chosen_type with a stored chosen type): its colours pay a creature
        // spell of that type and not another of the same cost (Heliod, a God, vs a Cleric), so the per-Cavern
        // verdict for THIS payment joins the key. Only a land that STORED a type is examined (the identity fold
        // stores none), so every board without one -- every mono-tribal Cavern deck -- keys exactly as before.
        if (for_creature)
        {
            std::uint64_t cco_bits = 0;
            int cco_k = 0;
            for (const Permanent& bp : state.battlefield)
            {
                if (bp.chosen_subtype_id == SubtypeRegistry::kNone || !bp.card.IsLand()) { continue; }
                const CardDefinition* bd = CardDatabase::Instance().LookupCached(bp.card);
                if (bd == nullptr || !bd->params.colored_creature_chosen_type) { continue; }
                cco_bits |= (CcoChosenTypeOk(*bd, &bp) ? 1ull : 0ull) << (cco_k & 63);
                ++cco_k;
            }
            if (cco_k > 0) { mix(h, 0xCA7E5ull ^ (cco_bits * 0x9E3779B97F4A7C15ull)); }
        }
        if (board_has_restricted)
        {
            // The batch prepay's subtype verdict (SubtypeBatchState) decides before the identity does.
            if (SubtypeBatchState() >= 0) { mix(h, 0x5B7BA7C0ull + static_cast<std::uint64_t>(SubtypeBatchState())); }
            const Card* paying = PayingSpellCard();
            std::uint64_t sub_h = paying == nullptr ? 0ull : 1ull;
            if (paying != nullptr)
            {
                for (const std::string& s : paying->m_subtypes)
                { for (char ch : s) { sub_h = sub_h * 1099511628211ull ^ static_cast<unsigned char>(ch); } }
            }
            mix(h, sub_h);
            // ...and the ABILITY half (Smokebraider: "or activate abilities of Elementals"): with such
            // a source on the battlefield, "pay {1}{R}" is payable for an Elemental's ability and may
            // not be for a land's, so the ability SOURCE's subtypes join the key. Folded only when a
            // mana_only_subtype_abilities source is on the battlefield, so Giada's boards (and every
            // board without one) key exactly as before.
            bool board_has_ability_restricted = false;
            for (const Permanent& bp : state.battlefield)
            {
                const CardDefinition* bd = CardDatabase::Instance().LookupCached(bp.card);
                if (bd != nullptr && bd->params.mana_only_subtype_abilities)
                { board_has_ability_restricted = true; break; }
            }
            if (board_has_ability_restricted)
            {
                const Card* asrc = PayingAbilitySource();
                std::uint64_t ab_h = asrc == nullptr ? 0xAB50ull : 0xAB51ull;
                if (asrc != nullptr)
                {
                    for (const std::string& s : asrc->m_subtypes)
                    { for (char ch : s) { ab_h = ab_h * 1099511628211ull ^ static_cast<unsigned char>(ch); } }
                }
                mix(h, ab_h);
            }
        }
        mix(h, reserved_mask);
        mix(h, static_cast<std::uint64_t>(static_cast<std::int64_t>(untapped_max)));
        // OUTPUT MODE is part of the SEARCH, not just of what gets returned: `collapse_colors` is
        // gated on out_leftover == nullptr, because the leftover pool is floated and later drained
        // colour-sensitively, so the recolour that mode allows would be observable. The two modes can
        // therefore find DIFFERENT first solutions for the same board and cost, and must key apart --
        // sharing one entry between them would hand a collapsed-colour pool to the caller that reads
        // colours. (want_full_pool rides along: it costs a bit and keeps the modes fully disjoint.)
        mix(h, want_leftover ? 0x1EF7ull : 0x1EF8ull);
        mix(h, want_full_pool ? 0xF0011ull : 0xF0012ull);
        // The INCOMING floating pool (a ritual's reserve on the filter-feed retry). Empty on the batch
        // path, so every pre-existing entry keys identically.
        mix(h, static_cast<std::uint64_t>(floating.white) | (static_cast<std::uint64_t>(floating.blue) << 12)
             | (static_cast<std::uint64_t>(floating.black) << 24) | (static_cast<std::uint64_t>(floating.red) << 36));
        mix(h, static_cast<std::uint64_t>(floating.green) | (static_cast<std::uint64_t>(floating.colorless) << 16)
             | (static_cast<std::uint64_t>(floating.wild) << 32));
        // The widened ramp-feed pass (g_bt_ramp_feed_branch) can find payments the first cannot, so it
        // keys apart. Mixed only while it is on -> every first-pass key is exactly as before.
        if (g_bt_ramp_feed_branch) { mix(h, 0x5A3FEEDull); }
        // EXPERIMENT (diagnostic levers, default off): fold the payer's context / the installed plan traits.
        // OPEN (2026-11-03): on NivMizzetCombo seed 2085 gi83 MTG_MANA_CACHE_VERIFY reports 40 hits whose
        // produced/leftover pool COLOURS differ from a fresh solve (same totals, same verdict), every one with
        // both the payer context and the plan traits changed since the store; either lever alone takes it to 0.
        // That game's units do not move either way, so the key hole is real but its play cost is unmeasured.
        static const bool s_x_traits = EnvOn("MTG_MANA_CACHE_X_TRAITS");
        static const bool s_x_payctx = EnvOn("MTG_MANA_CACHE_X_PAYCTX");
        if (s_x_traits) { mix(h, CurrentPlanTraitsHash()); }
        if (s_x_payctx) { mix(h, PayContextDigest()); }
        // MTG_MANA_CACHE_CHOSEN_KEY (DEFAULT ON since 2026-11-03; =0 restores the hole for A/B only): close the
        // tier-1 key hole the tier-2 overflow found (see McT2PayWord). The source descriptor does not carry
        // Permanent::chosen_color, which decides what an etb_choose_color source (Coldsteel Heart, Utopia Sprawl) can
        // make, so a payment solved under one chosen colour is replayed under another: Snow regression d5 s3003 gi27,
        // MTG_MANA_CACHE_VERIFY, 48 tier-1 hits whose verdict or pool differ from a fresh solve. A correctness fix
        // (a hit must answer the state it is asked about). Held-out A/B, Snow + AccomplishedAlchemist regression
        // shapes at seed +7e6..+10e6, 2,900 games: 0 win-turn changes, 2 same-turn line changes, units +0.01%.
        static const bool s_chosen = EnvOn("MTG_MANA_CACHE_CHOSEN_KEY", true);
        if (s_chosen)
        {
            for (std::size_t i = 0; i < state.battlefield.size(); ++i)
            {
                const Permanent& p = state.battlefield[i];
                if (p.controller_index == state.active_player_index && p.chosen_color >= 0)
                { mix(h, 0xC405E0000ull ^ (static_cast<std::uint64_t>(i) << 8) ^ static_cast<std::uint64_t>(p.chosen_color)); }
            }
        }
    };
    mixcost(h1); mixcost(h2);
    k1 = h1; k2 = h2;
    return true;
}
} // namespace

// PER-GAME RESET (DEFAULT ON; MTG_LEGACY_MANA_CACHE_ACROSS_GAMES=1 restores cross-game retention).
// The cache is DESIGNED to be shareable across games -- an entry is a pure function of its key -- and
// where the key is complete, emptying it per game changes nothing but wall clock (payments are not
// metered, so not even units move). The reason to do it anyway is the cache's record: every key hole
// found so far (the MTG_FILTER_FEED_STRICT lever, the 2HG heads delta, the scaled-dork yield, the
// land-Aura fold; see ManaCacheKey) was a CROSS-GAME channel precisely because this thread_local
// outlives the game, so a stale entry's reach -- and, through the 500,000-entry wipe, its survival --
// depended on which games had shared the worker. Emptied here, a hole can still give a wrong answer,
// but the SAME wrong answer every time the game is played: reproducible, and caught by GT and by
// MTG_MANA_CACHE_VERIFY instead of surfacing as pool flicker. docs/design/batch-run-to-run-
// nondeterminism.md. A game whose result moves with this flag has found the next key hole.
// (Defined OUTSIDE the anonymous namespace above: it is the header's ::ManaCacheClearPerGame.)
void ManaCacheObserverSwap(bool restore)
{
    using Map = std::unordered_map<std::uint64_t, ManaCacheEntry>;
    static thread_local Map       s_map;
    static thread_local long long s_bytes = 0;
    static thread_local tier2::Overflow<Map, &McEntryBytes> s_t2(tier2::kMana);
    std::swap(g_mana_cache, s_map);
    std::swap(g_mana_cache_bytes, s_bytes);
    g_mana_t2.SwapContents(s_t2);
    if (restore) { s_map.clear(); s_bytes = 0; s_t2.Clear(); }
}

std::size_t ManaCacheSizeForTest() { return g_mana_cache.size(); }
void ManaCacheMuteEnd() { g_mana_mute.clear(); }

void ManaCacheClearPerGame()
{
    static const bool s_keep = EnvOn("MTG_LEGACY_MANA_CACHE_ACROSS_GAMES");
    if (!s_keep) { g_mana_cache.clear(); g_mana_cache_bytes = 0; tier1::Set(tier1::kMana, 0); g_mana_t2.Clear(); }
}


// Public entry: thin wrapper over the worker. Identical behaviour; under MTG_TAP_STATS it records the
// payable/unpayable OUTCOME of each top-level call and the nodes it consumed (the recursion calls the
// worker directly, so every call here is exactly one top-level entry). Diagnostic only -- when the flag
// is off it is a straight forward, so zero cost.
// PREVENT DAMAGE: the pain-aware payment policy (dmgev::PainAwarePay) for a top-level solve that is
// not already inside one -- i.e. the whole-turn batch prepay (the per-cast payer's backtracker runs
// under TapForCostShared's policy and only enforces the cap). Unarmed / lever off: a straight call.
static bool TapForCostBacktrackTop(GameState& state, const ManaCost& cost,
                         bool for_creature, ManaPool floating,
                         const std::vector<Color>* rp_colors,
                         TapBacktrackMemo* fail_memo,
                         ManaPool* out_leftover,
                         std::uint64_t tapped_mask,
                         int untapped_max,
                         std::uint64_t reserved_mask,
                         ManaPool* out_full_pool,
                         const std::vector<std::pair<int, const CardDefinition*>>* src_cands);
static bool TapForCostBacktrackPass(GameState& state, const ManaCost& cost,
                         bool for_creature, ManaPool floating,
                         const std::vector<Color>* rp_colors,
                         TapBacktrackMemo* fail_memo,
                         ManaPool* out_leftover,
                         std::uint64_t tapped_mask,
                         int untapped_max,
                         std::uint64_t reserved_mask,
                         ManaPool* out_full_pool,
                         const std::vector<std::pair<int, const CardDefinition*>>* src_cands);
// The public entry: the historical search, then -- only when it failed after a ramp filter's fixed feed
// pick had an alternative -- one more pass with every feed unit branched (see g_bt_ramp_feed_branch).
// A failed pass leaves the state exactly as it found it (every DFS level restores what it tapped), so
// the second pass starts from the same board.
bool TapForCostBacktrack(GameState& state, const ManaCost& cost,
                         bool for_creature, ManaPool floating,
                         const std::vector<Color>* rp_colors,
                         TapBacktrackMemo* fail_memo,
                         ManaPool* out_leftover,
                         std::uint64_t tapped_mask,
                         int untapped_max,
                         std::uint64_t reserved_mask,
                         ManaPool* out_full_pool,
                         const std::vector<std::pair<int, const CardDefinition*>>* src_cands)
{
    if (g_bt_ramp_feed_branch)   // already the widened pass (no nesting today) -- just run it
    {
        return TapForCostBacktrackPass(state, cost, for_creature, floating, rp_colors, fail_memo,
                                       out_leftover, tapped_mask, untapped_max, reserved_mask,
                                       out_full_pool, src_cands);
    }
    const bool saved_alt = g_bt_ramp_feed_alt;
    g_bt_ramp_feed_alt = false;
    bool ok = TapForCostBacktrackPass(state, cost, for_creature, floating, rp_colors, fail_memo,
                                      out_leftover, tapped_mask, untapped_max, reserved_mask,
                                      out_full_pool, src_cands);
    if (!ok && g_bt_ramp_feed_alt && RampFeedBranchOn())
    {
        g_bt_ramp_feed_branch = true;
        // The first pass's failure memo was proven WITHOUT the branch, so it must not prune this one.
        TapBacktrackMemo widened_memo;
        ok = TapForCostBacktrackPass(state, cost, for_creature, floating, rp_colors,
                                     fail_memo != nullptr ? &widened_memo : nullptr,
                                     out_leftover, tapped_mask, untapped_max, reserved_mask,
                                     out_full_pool, src_cands);
        g_bt_ramp_feed_branch = false;
    }
    g_bt_ramp_feed_alt = saved_alt;
    return ok;
}

static bool TapForCostBacktrackPass(GameState& state, const ManaCost& cost,
                         bool for_creature, ManaPool floating,
                         const std::vector<Color>* rp_colors,
                         TapBacktrackMemo* fail_memo,
                         ManaPool* out_leftover,
                         std::uint64_t tapped_mask,
                         int untapped_max,
                         std::uint64_t reserved_mask,
                         ManaPool* out_full_pool,
                         const std::vector<std::pair<int, const CardDefinition*>>* src_cands)
{
    // DIAGNOSTIC (MTG_TAP_STATS + MTG_TAP_SLOW_NODES=N): a top-level payment that walked more than N
    // backtracker nodes prints its cost, outcome and the untapped sources, so a blow-up can be read
    // off a concrete board. Off by default (no tapstats -> nothing counted, nothing printed).
    struct SlowDump
    {
        const GameState& s; const ManaCost& c; const ManaPool& f; std::uint64_t n0; bool on;
        bool ok = false;
        SlowDump(const GameState& st, const ManaCost& co, const ManaPool& fl)
            : s(st), c(co), f(fl), n0(tapstats::g_nodes.load(std::memory_order_relaxed)), on(tapstats::Enabled()) {}
        ~SlowDump()
        {
            static const long long thr = []{ const char* v = std::getenv("MTG_TAP_SLOW_NODES");
                                              return v ? std::atoll(v) : 0LL; }();
            if (!on || thr <= 0) { return; }
            const std::uint64_t dn = tapstats::g_nodes.load(std::memory_order_relaxed) - n0;
            if (dn < static_cast<std::uint64_t>(thr)) { return; }
            std::fprintf(stderr, "[tap-slow] nodes=%llu ok=%d turn=%d cost=%s x=%d float=W%dU%dB%dR%dG%dC%d*%d srcs:",
                         static_cast<unsigned long long>(dn), ok ? 1 : 0, s.turn_number, c.ToString().c_str(),
                         c.has_x ? 1 : 0, f.white, f.blue, f.black, f.red, f.green, f.colorless, f.wild);
            for (const Permanent& p : s.battlefield)
            {
                if (p.controller_index != s.active_player_index || p.tapped) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (!d || !(d->card.IsLand() || d->params.mana_rock || d->tmpl == CardTemplate::ManaDork)) { continue; }
                std::fprintf(stderr, " %s|", p.card.m_name.str().c_str());
            }
            std::fprintf(stderr, "\n");
        }
    } slow_dump(state, cost, floating);
    if (!state.dmg_events_armed || dmgev::t_pay_cap.live)
    {
        slow_dump.ok = TapForCostBacktrackTop(state, cost, for_creature, floating, rp_colors, fail_memo,
                                      out_leftover, tapped_mask, untapped_max, reserved_mask,
                                      out_full_pool, src_cands);
        return slow_dump.ok;
    }
    ManaPool leftover_best, full_best;
    // The whole-turn prepay (out_full_pool) must decline rather than commit a lethal batch.
    const bool ok = dmgev::PainAwarePay(state, nullptr, /*allow_lethal=*/out_full_pool == nullptr, [&]() -> bool
    {
        const bool r = TapForCostBacktrackTop(state, cost, for_creature, floating, rp_colors, fail_memo,
                                              out_leftover, tapped_mask, untapped_max,
                                              reserved_mask | dmgev::t_pay_hold,
                                              out_full_pool, src_cands);
        // The policy keeps the LAST successful attempt's state; keep its outputs in step.
        if (r)
        {
            if (out_leftover)  { leftover_best = *out_leftover; }
            if (out_full_pool) { full_best = *out_full_pool; }
        }
        return r;
    },
    [&](bool barbs, int barb_total) -> dmgev::PayFloor
    { return PaymentDamageFloor(state, cost, floating, barbs, barb_total, reserved_mask); },
    // The whole-turn prepay already pays the whole line in one assignment.
    [](bool) -> int { return -1; },
    // PAIN DEFERRAL (useful mode): the batch's casts are the pending amplifiers (PendingCastsScope).
    [&](dmgev::DeferPlan& q) { PainDeferQuery(state, cost, floating, reserved_mask, q); });
    if (ok)
    {
        if (out_leftover)  { *out_leftover = leftover_best; }
        if (out_full_pool) { *out_full_pool = full_best; }
    }
    return ok;
}

// MTG_MANA_CACHE_VERIFY=1 -- soundness gate for the payable-mana cache (DEFAULT OFF; diagnostic
// only, expensive). On every HIT, re-run the real backtracker on a COPY of the state and compare its
// verdict and produced/leftover pools with the stored entry. The cache claims to be a pure function
// of its key; a mismatch names an input the key does not fold -- and because the cache is
// thread_local and outlives a game AND a batch job switch, such a hole is a channel between games
// (and decks) that share a worker. Counts print at exit; the first few mismatches print the board.
namespace {
inline bool McVerifyOn() { static const bool v = EnvOn("MTG_MANA_CACHE_VERIFY"); return v; }
inline std::atomic<unsigned long long> g_mcv_checked{0}, g_mcv_mismatch{0};
inline std::atomic<unsigned long long> g_mcv_t2_checked{0}, g_mcv_t2_mismatch{0};   // hits served from TIER 2
struct McVerifyReport
{
    ~McVerifyReport()
    {
        if (!McVerifyOn()) { return; }
        std::fprintf(stderr, "=== MANA CACHE VERIFY: checked=%llu mismatches=%llu (tier-2 served: checked=%llu mismatches=%llu) ===\n",
                     g_mcv_checked.load(), g_mcv_mismatch.load(), g_mcv_t2_checked.load(), g_mcv_t2_mismatch.load());
    }
};
inline McVerifyReport g_mcv_report;
inline bool McPoolEq(const ManaPool& a, const ManaPool& b)
{
    return a.white == b.white && a.blue == b.blue && a.black == b.black && a.red == b.red
        && a.green == b.green && a.colorless == b.colorless && a.wild == b.wild
        && a.wild_c == b.wild_c && a.wild_phantom == b.wild_phantom && a.wild_conv == b.wild_conv
        && a.snow_units == b.snow_units;
}
} // namespace
// The tier-1 STORE, shared by a miss (after its solve) and a tier-2 hit's promotion, so both move the tier-1
// byte count and clear points identically. Byte-for-byte the store the cache always had; the only change is
// that the clear at the bound spills into tier 2 when overflow is on (McTier1Clear).
static std::unordered_map<std::uint64_t, ManaCacheEntry>::iterator
McTier1Insert(std::uint64_t mk1, ManaCacheEntry&& e)
{
    // Tier 1: PORTABLE size (counts x fixed constants, ~ the Linux sizeof()s), so the clear point
    // is the same on every platform; legacy: the allocator-shaped estimate.
    const long long eb = tier1::On()
        ? McEntryBytes(e)
        : static_cast<long long>(sizeof(ManaCacheEntry) + sizeof(std::uint64_t) + 32
                                 + e.taps.capacity() * sizeof(ManaCacheTap));
    const long long cap = ManaCacheByteCap();
    if (cap > 0 && g_mana_cache_bytes + eb > cap) { McTier1Clear(); g_mana_cache_bytes = 0; }
    g_mana_cache_bytes += eb;
    tier1::Set(tier1::kMana, g_mana_cache_bytes);
    return g_mana_cache.insert_or_assign(mk1, std::move(e)).first;
}

static void McVerifyHit(const GameState& state, const ManaCost& cost, bool for_creature,
                        const ManaPool& floating, const std::vector<Color>* rp_colors,
                        TapBacktrackMemo* fail_memo, ManaPool* out_leftover,
                        std::uint64_t tapped_mask, int untapped_max, std::uint64_t reserved_mask,
                        ManaPool* out_full_pool,
                        const std::vector<std::pair<int, const CardDefinition*>>* src_cands,
                        const ManaCacheEntry& e, GameState* out_vs = nullptr, bool* out_vok = nullptr)
{
    GameState vs = state;
    struct OutVs
    {
        GameState* dst; GameState& src;
        ~OutVs() { if (dst != nullptr) { *dst = src; } }
    } _out_vs{ out_vs, vs };
    const bool saved_crack = g_paysac_cracked;
    // ...and the ramp-feed side output (McFeedAltOn): the fresh solve raises it for itself, compared below.
    const bool saved_alt = g_bt_ramp_feed_alt;
    g_bt_ramp_feed_alt = false;
    TapBacktrackMemo vmemo;
    ManaPool vleft, vfull;
    const bool vok = TapForCostBacktrackSolve(vs, cost, for_creature, floating, rp_colors,
                                              fail_memo ? &vmemo : nullptr,
                                              out_leftover ? &vleft : nullptr, tapped_mask,
                                              untapped_max, reserved_mask,
                                              out_full_pool ? &vfull : nullptr, src_cands);
    // The live miss and hit paths both settle pay-sac sources before returning.
    // Compare the verifier copy at that same point, or tapped Treasures still
    // present in `vs` appear as false board differences against the replay.
    if (vok) { CommitPaySacSacrifices(vs, vs.active_player_index); }
    g_paysac_cracked = saved_crack;
    const bool valt = g_bt_ramp_feed_alt;
    g_bt_ramp_feed_alt = saved_alt;
    if (out_vok != nullptr) { *out_vok = vok; }
    g_mcv_checked.fetch_add(1, std::memory_order_relaxed);
    bool same = (vok == e.payable);
    // A negative whose fresh solve met a ramp-feed alternative must replay that flag (the widened pass hangs on it).
    if (same && !vok && !g_bt_ramp_feed_branch && valt != (e.feed_alt && McFeedAltOn())) { same = false; }
    if (same && vok)
    {
        if (out_full_pool && !McPoolEq(vfull, e.produced)) { same = false; }
        if (out_leftover && !McPoolEq(vleft, e.leftover))  { same = false; }
    }
    if (same) { return; }
    const unsigned long long k = g_mcv_mismatch.fetch_add(1, std::memory_order_relaxed);
    if (k >= static_cast<unsigned long long>(EnvInt("MTG_MANA_CACHE_VERIFY_DUMP", 8))) { return; }
    const int a = state.active_player_index;
    std::string board;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != a) { continue; }
        board += p.card.m_name.str();
        board += p.tapped ? "(T) " : " ";
    }
    std::fprintf(stderr,
                 "[mc-verify] MISMATCH T%d cost=%dG+W%d U%d B%d R%d G%d C%d x=%d full=%d left=%d | "
                 "stored ok=%d pool=%d/%d | fresh ok=%d pool=%d/%d | life_gained_this_turn=%d | pay_ctx %s traits %s | %s\n",
                 state.turn_number, cost.generic, cost.white, cost.blue, cost.black, cost.red,
                 cost.green, cost.colorless, cost.has_x ? 1 : 0, out_full_pool ? 1 : 0,
                 out_leftover ? 1 : 0, e.payable ? 1 : 0, e.produced.Total(), e.leftover.Total(),
                 vok ? 1 : 0, vfull.Total(), vleft.Total(),
                 state.players[a].life_gained_this_turn,
                 e.dbg_pay_ctx == McT2PayWord(state) ? "same" : "DIFF",
                 e.dbg_traits == CurrentPlanTraitsHash() ? "same" : "DIFF", board.c_str());
}

static bool TapForCostBacktrackTop(GameState& state, const ManaCost& cost,
                         bool for_creature, ManaPool floating,
                         const std::vector<Color>* rp_colors,
                         TapBacktrackMemo* fail_memo,
                         ManaPool* out_leftover,
                         std::uint64_t tapped_mask,
                         int untapped_max,
                         std::uint64_t reserved_mask,
                         ManaPool* out_full_pool,
                         const std::vector<std::pair<int, const CardDefinition*>>* src_cands)
{
    // PREVENT DAMAGE: latch the pay-with-pain mode for this top-level solve (see g_bt_pay_with_pain).
    // Saved/restored so a nested top-level call (none today) cannot leak it. Unarmed: stays false.
    struct PainLatch
    {
        bool prev;
        explicit PainLatch(bool v) : prev(g_bt_pay_with_pain) { g_bt_pay_with_pain = v; }
        ~PainLatch() { g_bt_pay_with_pain = prev; }
    } pain_latch(state.dmg_events_armed && dmgev::PayWithPain(state, state.active_player_index));
    // Seed the running damage the DFS tracks under a live cap (dmgev::t_bt_dmg); restored on exit.
    struct BtDmgSeed
    {
        int prev;
        BtDmgSeed(const GameState& s) : prev(dmgev::t_bt_dmg)
        {
            if (dmgev::t_pay_cap.live)
            { dmgev::t_bt_dmg = dmgev::PaymentDamage(s, s.active_player_index, dmgev::t_pay_cap.barbs); }
        }
        ~BtDmgSeed() { dmgev::t_bt_dmg = prev; }
    } bt_dmg_seed(state);

    // ---- PAYABLE MANA CACHE lookup (canonical batch-prepay shape only; see the block above) ----
    // SHAPE: rp_colors must be null (externally-supplied colours are not in the key) and the board must
    // fit the tap-set bitmask. The output mode and the incoming floating pool are KEYED rather than
    // excluded (see McLeftoverShape), so both payment questions are cacheable; =0 restores the old
    // batch-prepay-only reach.
    // SOURCE-ORDINAL INDEX SPACE (2026-08-16, same defect as the failure memo's n>64 gate). The only
    // thing the source-count limit protects is `pre_tapped`, whose sole consumer is the "newly
    // tapped by this solve" test in the store block -- a SOURCE-set quantity. Gating it on
    // battlefield.size() switched the whole payable-mana cache off on boards whose extra permanents
    // it would never index: Mirrorwing reaches 105 permanents against 33 mana sources, 63 of the
    // difference being Treasure tokens (sac-for-mana ACTIONS, absent from the source list entirely).
    // So the cache was disabled by exactly the tokens that made the turn expensive. `mc_ord` maps a
    // battlefield slot to its ordinal among the active player's mana sources (-1 = not a source),
    // which is the same ordinal the canonical key's tap records already use.
    // MTG_MANA_CACHE_BF_GATE=1 restores the old board-size gate from ONE binary (A/B hatch).
    //
    // THE ORDINAL MAP IS BUILT BY ManaCacheKey (2026-09-08), not by a pre-pass of its own. It used to
    // be a separate O(battlefield) walk with a LookupCached per permanent, applying exactly the source
    // predicate the key's own walk applies two lines later -- so every backtracker entry paid for the
    // same scan twice, and on EldraziDisplacerFlicker that is 85.4M entries per game of which 99.8%
    // are cache HITS that never read the map at all (only a miss does: `pre_tapped` and the store).
    // The only thing that had to move with it is `mc_fits`, which reads the source COUNT and so used
    // to have to precede the key build; it now reads the count the key build returns, and gates the
    // RESULT instead. Same verdict either way -- a board over the active source cap is skipped --
    // the only difference being that such a board now pays for a key it discards, which is exactly
    // the board where a wasted key is cheapest relative to the solve it would otherwise have done.
    static thread_local std::vector<int> mc_ord;
    int mc_nsrc = 0;
    static const bool s_mc_bf_gate = EnvOn("MTG_MANA_CACHE_BF_GATE");
    // Retain the original 64-source gate for same-binary fixed-seed A/B checks.
    static const bool s_mc_src128 = EnvOn("MTG_MANA_CACHE_SRC128", true);
    // Everything about the call SHAPE, which is all that can be known before the scan.
    bool island_mana_effect = false;
    for (const Permanent& p : state.battlefield)
    {
        if (p.islandize_target != 0) { island_mana_effect = true; break; }
        const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card);
        if (pd && pd->params.land_aura_sets_island && p.aura_attached_to != 0)
        { island_mana_effect = true; break; }
    }
    // The cache descriptor stores printed mana modes. Island text replacement changes
    // those modes dynamically, so take the exact payer until its key records live types.
    const bool mc_shape = !island_mana_effect && ManaCacheEnabled() && rp_colors == nullptr
                    && (McLeftoverShape()
                        || (out_full_pool != nullptr && out_leftover == nullptr && floating.Total() == 0));
    std::uint64_t mk1 = 0, mk2 = 0;
    std::uint64_t pre_tapped_lo = 0, pre_tapped_hi = 0; bool mc_active = false;
    std::uint64_t mc_ctx_pay = 0, mc_ctx_traits = 0;   // pre-solve context on a tier-1 miss (tier-2 overflow / verify)
    // Pre-solve snapshots, taken on a MISS only, so the store below can recover the two things the
    // final state does not spell out: how many storage counters each tap burned, and how much drip the
    // solve applied. Both are DELTAS against these. thread_local so a miss allocates nothing after
    // warm-up; only charged batteries are recorded, so it is empty on every deck without one.
    static thread_local std::vector<std::pair<int, int>> mc_storage_pre;   // (index, counters before)
    int mc_opp_life_pre = 0;
    int mc_life_pre = 0;   // active player's life pre-solve (self_life delta -- see ManaCacheEntry)
    int mc_energy_pre = 0; // active player's {E} pre-solve (energy_spent delta -- see ManaCacheEntry)
    // Canonical order for this board (empty in indexed mode). Entry taps are POSITIONS in it.
    static thread_local std::vector<std::uint64_t> mc_desc;
    const bool mc_canon = McCanonKey();
    bool mc_keyed = mc_shape && ManaCacheKey(state, cost, for_creature, reserved_mask, untapped_max,
                                             out_leftover != nullptr, out_full_pool != nullptr, floating,
                                             mk1, mk2, mc_canon ? &mc_desc : nullptr,
                                             &mc_ord, &mc_nsrc);
    // An entry carries each tap's any-colour label (Permanent::mana_flex) only if it was solved while the prepay was
    // collecting them (t_bt_flex_collect): key the two apart, so a collecting hit always replays a real label.
    if (mc_keyed && t_bt_flex_collect && out_full_pool != nullptr)
    { mk1 ^= 0x5F1E7A6B3C2D4E91ull; mk2 ^= 0xA3C59E1D7B6F2804ull; }
    const bool mc_fits = s_mc_bf_gate ? (state.battlefield.size() <= 64)
                                      : (mc_nsrc <= (s_mc_src128 ? 128 : 64));
    const bool mc = mc_shape && mc_fits;
    if (!mc_fits) { mc_keyed = false; }
    if (tapstats::Enabled() && !mc_keyed)
    { (mc ? tapstats::g_mc_skip_key : tapstats::g_mc_skip_shape).fetch_add(1, std::memory_order_relaxed); }
    if (mc_keyed)
    {
        auto it = g_mana_cache.find(mk1);
        // MTG_MANA_CACHE_HIT_MAX=N (diagnostic, default -1 = off): serve only the first N hits of the process,
        // run every later one as a miss -- bisects the first hit whose serving changes the game.
        // MTG_MANA_CACHE_HIT_DUMP=N prints the N-th hit's call.
        static const long long s_hit_max  = EnvInt("MTG_MANA_CACHE_HIT_MAX", -1);
        static const long long s_hit_dump = EnvInt("MTG_MANA_CACHE_HIT_DUMP", -1);
        static thread_local long long t_hit_n = 0;
        if (it != g_mana_cache.end() && it->second.verify == mk2 && (s_hit_max >= 0 || s_hit_dump >= 0))
        {
            ++t_hit_n;
            if (t_hit_n == s_hit_dump)
            {
                const int a = state.active_player_index;
                std::string board;
                for (const Permanent& p : state.battlefield)
                {
                    if (p.controller_index != a) { continue; }
                    board += p.card.m_name.str() + "#" + std::to_string(p.card.m_number) + (p.tapped ? "(T) " : " ");
                }
                std::fprintf(stderr, "[mc-hit-dump] hit %lld T%d cost=%dG W%d U%d B%d R%d G%d C%d full=%d left=%d float=%d"
                             " res=%llx umax=%d crt=%d src_cands=%d fail_memo=%d payable=%d taps=%zu | %s\n",
                             t_hit_n, state.turn_number, cost.generic, cost.white, cost.blue, cost.black, cost.red,
                             cost.green, cost.colorless, out_full_pool ? 1 : 0, out_leftover ? 1 : 0, floating.Total(),
                             static_cast<unsigned long long>(reserved_mask), untapped_max, for_creature ? 1 : 0,
                             src_cands ? 1 : 0, fail_memo ? 1 : 0, it->second.payable ? 1 : 0, it->second.taps.size(),
                             board.c_str());
                // ...and what the MISS would have done here: the real solve on a copy, with copies of the out
                // params seeded from the caller's current values.
                GameState vs = state;
                ManaPool vleft = out_leftover ? *out_leftover : ManaPool{}, vfull = out_full_pool ? *out_full_pool : ManaPool{};
                const bool crack0 = g_paysac_cracked;
                const bool alt0 = g_bt_ramp_feed_alt;
                g_bt_ramp_feed_alt = false;
                TapBacktrackMemo vmemo;
                const bool vok = TapForCostBacktrackSolve(vs, cost, for_creature, floating, rp_colors,
                                                          fail_memo ? &vmemo : nullptr, out_leftover ? &vleft : nullptr,
                                                          tapped_mask, untapped_max, reserved_mask,
                                                          out_full_pool ? &vfull : nullptr, src_cands);
                auto pool_s = [](const ManaPool& m)
                {
                    return "W" + std::to_string(m.white) + "U" + std::to_string(m.blue) + "B" + std::to_string(m.black)
                         + "R" + std::to_string(m.red) + "G" + std::to_string(m.green) + "C" + std::to_string(m.colorless)
                         + "*" + std::to_string(m.wild);
                };
                std::string bd;
                for (std::size_t i = 0; i < state.battlefield.size() && i < vs.battlefield.size(); ++i)
                {
                    if (state.battlefield[i].tapped != vs.battlefield[i].tapped)
                    { bd += " " + state.battlefield[i].card.m_name.str() + (vs.battlefield[i].tapped ? "(miss-tapped)" : "(miss-untapped)"); }
                }
                std::fprintf(stderr, "[mc-hit-dump]   miss: ok=%d ramp_alt=%d (entry %d) leftover %s -> %s full %s -> %s crack %d->%d life %d->%d board:%s\n",
                             vok ? 1 : 0, g_bt_ramp_feed_alt ? 1 : 0, it->second.feed_alt ? 1 : 0, out_leftover ? pool_s(*out_leftover).c_str() : "-", pool_s(vleft).c_str(),
                             out_full_pool ? pool_s(*out_full_pool).c_str() : "-", pool_s(vfull).c_str(),
                             crack0 ? 1 : 0, g_paysac_cracked ? 1 : 0, state.players[a].life, vs.players[a].life,
                             bd.empty() ? " (same)" : bd.c_str());
                g_paysac_cracked = crack0;
                g_bt_ramp_feed_alt = alt0;
            }
            if (s_hit_max >= 0 && t_hit_n > s_hit_max) { it = g_mana_cache.end(); }
        }
        // A tier-1 MISS reads the context the solve would start in (the tier-2 match words, and what the store
        // records), then looks in tier 2. A tier-2 hit is promoted into tier 1 exactly as a recompute's store
        // would be, and is then served by the ordinary hit path below.
        bool mc_from_t2 = false;
        if (!(it != g_mana_cache.end() && it->second.verify == mk2) && (tier2::On() || McVerifyOn()))
        {
            mc_ctx_pay = McT2PayWord(state);
            mc_ctx_traits = CurrentPlanTraitsHash();
            if (tier2::On() && g_mana_t2.Size() != 0 && workctr::StoresAllowedAt(workctr::kRefManaT2))   // a promotion is a tier-1 store
            {
                auto t2 = g_mana_t2.Find(mk1);
                if (t2 != g_mana_t2.End() && t2->second.verify == mk2 && t2->second.work_known)
                {
                    if (t2->second.dbg_pay_ctx == mc_ctx_pay && (!McT2CtxOn() || t2->second.dbg_traits == mc_ctx_traits))
                    {
                        g_mana_t2.NoteHit();
                        for (int k = 0; k < workctr::kKinds; ++k)
                        { if (t2->second.work[k] != 0) { workctr::Inc(k, t2->second.work[k]); } }
                        auto nh = g_mana_t2.Take(t2);
                        it = McTier1Insert(mk1, std::move(nh.mapped()));
                        mc_from_t2 = true;
                    }
                    else { g_mana_t2.NoteCtxMiss(); }
                }
            }
        }
        const ManaCacheEntry* mc_mute_hit = nullptr;   // the mute overlay's entry (see g_mana_mute)
        if (!(it != g_mana_cache.end() && it->second.verify == mk2) && workctr::t_mute != 0 && !g_mana_mute.empty())
        {
            const auto mt = g_mana_mute.find(mk1);
            if (mt != g_mana_mute.end() && mt->second.verify == mk2) { mc_mute_hit = &mt->second; }
        }
        if ((it != g_mana_cache.end() && it->second.verify == mk2) || mc_mute_hit != nullptr)
        {
            if (tapstats::Enabled()) { tapstats::g_mc_hit.fetch_add(1, std::memory_order_relaxed); }
            const ManaCacheEntry& e = mc_mute_hit != nullptr ? *mc_mute_hit : it->second;
            // MTG_MANA_CACHE_VERIFY_TAPS (diagnostic, needs MTG_MANA_CACHE_VERIFY): also compare the BOARD the
            // replay leaves with the board the real solve leaves (which permanents it tapped, counters, life).
            static const bool s_vtaps = EnvOn("MTG_MANA_CACHE_VERIFY_TAPS");
            std::unique_ptr<GameState> mcv_board;   // allocated only under the diagnostic (this is the hot hit path)
            bool mcv_vok = false;
            const bool mcv_cmp = McVerifyOn() && s_vtaps;
            if (mcv_cmp) { mcv_board = std::make_unique<GameState>(); }
            if (McVerifyOn())
            {
                const unsigned long long bad0 = g_mcv_mismatch.load(std::memory_order_relaxed);
                McVerifyHit(state, cost, for_creature, floating, rp_colors, fail_memo, out_leftover,
                            tapped_mask, untapped_max, reserved_mask, out_full_pool, src_cands, e,
                            mcv_board.get(), &mcv_vok);
                if (mc_from_t2)
                {
                    g_mcv_t2_checked.fetch_add(1, std::memory_order_relaxed);
                    if (g_mcv_mismatch.load(std::memory_order_relaxed) != bad0)
                    { g_mcv_t2_mismatch.fetch_add(1, std::memory_order_relaxed); }
                }
            }
            struct McBoardCmp
            {
                const GameState& hit; const GameState* fresh_p; bool fresh_ok;
                ~McBoardCmp()
                {
                    if (fresh_p == nullptr || !fresh_ok) { return; }
                    const GameState& fresh = *fresh_p;
                    std::string d;
                    const std::size_t n = std::min(hit.battlefield.size(), fresh.battlefield.size());
                    if (hit.battlefield.size() != fresh.battlefield.size()) { d += " bf-size"; }
                    for (std::size_t i = 0; i < n; ++i)
                    {
                        const Permanent& a = hit.battlefield[i];
                        const Permanent& b = fresh.battlefield[i];
                        if (a.tapped != b.tapped)
                        { d += " " + a.card.m_name.str() + "#" + std::to_string(a.card.m_number) + (a.tapped ? "(hit-tapped)" : "(fresh-tapped)"); }
                    }
                    for (int pi = 0; pi < 2; ++pi)
                    { if (hit.players[pi].life != fresh.players[pi].life) { d += " life" + std::to_string(pi); } }
                    if (d.empty()) { return; }
                    static std::atomic<int> s_n{0};
                    if (s_n.fetch_add(1) < 20) { std::fprintf(stderr, "[mc-verify] BOARD-DIFF T%d:%s\n", hit.turn_number, d.c_str()); }
                }
            } _mc_cmp{ state, mcv_board.get(), mcv_vok };
            if (!e.payable)
            {
                if (e.feed_alt && !g_bt_ramp_feed_branch && McFeedAltOn()) { g_bt_ramp_feed_alt = true; }
                return false;
            }
            const int hit_active = state.active_player_index;
            for (const ManaCacheTap& t : e.taps)
            {
                // Canonical mode stores (descriptor, RANK); indexed mode stores the index itself. The
                // key pins the descriptor multiset, so the rank-th member of a descriptor group names
                // the same source on this board as on the one that filled the entry -- and ascending
                // rank is exactly the prefix the sibling collapse makes the DFS take.
                int idx = t.idx;
                if (mc_canon)
                {
                    idx = -1;
                    for (int q = 0, seen = 0; q < static_cast<int>(mc_desc.size()); ++q)
                    { if (mc_desc[q] != 0ull && seen++ == t.idx) { idx = q; break; } }
                    // The descriptor is re-checked, not just the position: a mismatch means the key
                    // let through two boards whose source lists are not actually isomorphic, which is
                    // a bug rather than a miss -- fail closed to the real solve instead of tapping the
                    // wrong permanent.
                    if (idx < 0 || mc_desc[idx] != t.desc) { idx = -1; }
                    if (idx < 0) { break; }
                }
                Permanent& p = state.battlefield[idx];
                p.tapped = true;
                p.mana_tap_mark |= t.dmg_mark;   // Prevent Damage (0 unless armed)
                p.mana_tap_life_loss += t.life_loss;
                if (t_bt_flex_collect && out_full_pool != nullptr) { p.mana_flex = t.flex; }   // the prepay's label
                const CardDefinition* td = CardDatabase::Instance().LookupCached(p.card);
                if (!td) { continue; }
                // CRACK FLAG on the REPLAY path. A cache hit re-taps the stored tap-set here rather
                // than through TapForCostSharedOnce, so a cached solution that cracked a Treasure
                // would otherwise leave g_paysac_cracked clear and CommitPaySacSacrifices would skip
                // an erase it must perform. Found by MTG_PAYSAC_VERIFY on Mirrorwing, which is
                // exactly the deck whose Gold Rush / Twinflame Treasures make this path hot -- the
                // flag's first completeness argument named only TapSourceIntoFloat and was WRONG.
                if (IsPaySacSource(*td)) { g_paysac_cracked = true; }
                // tap_self_damage is NOT replayed per tap: a painland's {C}-mode tap is painless,
                // and which mode each tap took is not in the entry -- the aggregate e.self_life
                // (the solve's observed delta) is applied once, after this loop.
                // Depletion land (Sandstone Needle): replay the counter decrement the DFS's activate()
                // performs on the solution path. Relative (decrement whatever the current count is),
                // so the counter value never needs to be part of the key -- production is
                // counter-independent and a 0-count no-op replays as a no-op.
                if (td->params.enters_tapped_with_depletion > 0) { DecrementDepletionOnTap(p); }
                // Storage battery: replay the recorded full burst. The key hashes the counter
                // count, so the cached tap can only match a board with the same live yield.
                if (td->params.storage_land && t.storage_burn > 0) { p.storage_counters -= t.storage_burn; }
                // Deathrite Shaman: re-run the SHARED first-match exile rather than replaying a stored
                // index. The key hashes the graveyard-land COUNT, not its contents, so this board may
                // hold different lands than the one that filled the entry -- and running the picker is
                // precisely what the DFS would have done here. (Lockstep note: activate() keeps its own
                // inline copy of this scan because it also needs the slot for its undo; the two use the
                // same ZoneCard(...).IsLand() first-match predicate and must stay that way.)
                if (td->params.gy_land_exile_mana) { ExileGraveyardLandForMana(state, hit_active); }
                // Zhur-Taa Druid: its ping has no painless mode, so it replays per tap, exactly as
                // activate() applied it (the entry's drip_life excludes it -- see the store below).
                ApplyTapManaPing(state, hit_active, *td);
            }
            // Drip (Grove of the Burnwillows): one aggregate call -- order-independent, and going
            // through OpponentGainsLife re-reads RemedyActive, so a Tainted Remedy board flips the
            // gain to a loss (and sets opponent_lost_life_this_turn) exactly as the real solve would.
            if (e.drip_life > 0) { OpponentGainsLife(state, hit_active, e.drip_life); }
            // Painland tap damage, as the solve's aggregate (see the tap loop's note above).
            if (e.self_life > 0) { state.players[hit_active].life -= e.self_life; }
            // Aether Hub {E}: same aggregate replay -- without it a cached coloured-Hub tap never
            // paid its energy, leaving the Hub an unmetered rainbow source on the hit world.
            // MTG_ENERGY_REFUND=0 also suppresses this half (one-binary isolation hatch).
            static const bool s_energy_replay = EnvOn("MTG_ENERGY_REFUND", true);
            if (s_energy_replay && e.energy_spent > 0)
            { state.players[hit_active].energy_counters -= e.energy_spent; }
            if (out_full_pool) { *out_full_pool = e.produced; }
            if (out_leftover)  { *out_leftover  = e.leftover; }
            // §2a: a replayed Treasure tap is a SACRIFICE. After the entry is applied, never before
            // -- the entry's taps are battlefield INDICES and erasing would shift them. Inert when off.
            CommitPaySacSacrifices(state, hit_active);
            return true;
        }
        if (tapstats::Enabled()) { tapstats::g_mc_miss.fetch_add(1, std::memory_order_relaxed); }
        mc_active = true;
        const int active = state.active_player_index;
        const int n = static_cast<int>(state.battlefield.size());
        mc_storage_pre.clear();
        mc_opp_life_pre = state.players[1 - active].life;
        mc_life_pre     = state.players[active].life;
        mc_energy_pre   = state.players[active].energy_counters;
        for (int i = 0; i < n; ++i)
        { const Permanent& p = state.battlefield[i];
          if (p.controller_index != active) { continue; }
          // Bit = the SOURCE ORDINAL (see mc_ord above), so a token-flooded board cannot overflow
          // the mask. Under the A/B hatch the old battlefield-index bit is used instead.
          const int ob = s_mc_bf_gate ? i : mc_ord[static_cast<std::size_t>(i)];
          if (p.tapped && ob >= 0)
          {
              if (ob < 64) { pre_tapped_lo |= (1ull << ob); }
              else { pre_tapped_hi |= (1ull << (ob - 64)); }
          }
          if (p.storage_counters > 0) { mc_storage_pre.push_back({ i, p.storage_counters }); } }
    }

    // MTG_TAP_TRIM pre-solve snapshot: the battlefield indices of the active player's currently-
    // UNTAPPED mana-dork creatures. The board is invariant during a payment (no permanent enters
    // or leaves -- the dup-collapse chain's own precondition), so post-solve these indices name
    // the same permanents and "tapped now" means "tapped by THIS solve".
    static const bool s_tap_trim = EnvOn("MTG_TAP_TRIM");
    static thread_local std::vector<int> s_trim_pre_untapped;
    const bool trim_live = s_tap_trim && (out_leftover != nullptr || out_full_pool != nullptr)
                           && rp_colors == nullptr
                           && untapped_max < 0 && g_scripted_tapmode != 1;
    if (trim_live)
    {
        s_trim_pre_untapped.clear();
        for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
        {
            const Permanent& p = state.battlefield[i];
            if (p.controller_index != state.active_player_index || p.tapped) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->tmpl == CardTemplate::ManaDork) { s_trim_pre_untapped.push_back(i); }
        }
    }

    // ---- Run the real solve (preserving the MTG_TAP_STATS outcome accounting) ----
    // The ramp-feed flag THIS solve raises (McFeedAltOn), for the store: cleared across the solve and
    // OR-ed back, so the caller's view of g_bt_ramp_feed_alt is exactly what it was without the split.
    const bool mc_alt_outer = g_bt_ramp_feed_alt;
    if (mc_active) { g_bt_ramp_feed_alt = false; }
    long long mc_work0[workctr::kKinds];   // the solve's work, for the entry (ManaCacheEntry::work)
    const bool mc_mute0 = workctr::t_mute != 0;
    if (mc_active) { for (int k = 0; k < workctr::kKinds; ++k) { mc_work0[k] = workctr::t_n[k]; } }
    bool ok;
    if (!tapstats::Enabled())
    {
        ok = TapForCostBacktrackSolve(state, cost, for_creature, floating, rp_colors, fail_memo,
                                      out_leftover, tapped_mask, untapped_max, reserved_mask,
                                      out_full_pool, src_cands);
    }
    else
    {
        const std::uint64_t nodes0 = tapstats::g_nodes.load(std::memory_order_relaxed);
        // The [tap-big] dump marks a source tapped BEFORE this solve "(T)" and one this solve tapped
        // "(NEW)", so an over-tapping payment is visible (MTG_TAP_STATS only; how the Coin Flip
        // Treasure-as-{C} defect was found).
        static thread_local std::vector<char> s_pre_tapped_dbg;
        s_pre_tapped_dbg.assign(state.battlefield.size(), 0);
        for (std::size_t q = 0; q < state.battlefield.size(); ++q)
        { s_pre_tapped_dbg[q] = state.battlefield[q].tapped ? 1 : 0; }
        ok = TapForCostBacktrackSolve(state, cost, for_creature, floating, rp_colors, fail_memo,
                                      out_leftover, tapped_mask, untapped_max, reserved_mask,
                                      out_full_pool, src_cands);
        const std::uint64_t dn = tapstats::g_nodes.load(std::memory_order_relaxed) - nodes0;
        // MTG_TAP_BIG_DUMP=<nodes> (diagnostic, needs MTG_TAP_STATS=1, run single-threaded): print the
        // board of any ONE top-level solve that walked more than <nodes> DFS nodes. Off (0) by default.
        static const int s_big_dump = EnvInt("MTG_TAP_BIG_DUMP", 0);
        if (s_big_dump > 0 && dn > static_cast<std::uint64_t>(s_big_dump))
        {
            const int a = state.active_player_index;
            std::string board;
            for (const Permanent& p : state.battlefield)
            {
                if (p.controller_index != a) { continue; }
                board += p.card.m_name.str();
                {
                    const std::size_t q = static_cast<std::size_t>(&p - state.battlefield.data());
                    const bool pre = q < s_pre_tapped_dbg.size() && s_pre_tapped_dbg[q];
                    if (pre) { board += "(T)"; }
                    else if (p.tapped) { board += "(NEW)"; }
                    if (p.fresh_hold_exempt) { board += "[fx]"; }
                    if (p.pay_sac_eaten) { board += "[eaten]"; }
                }
                for (const Counter& c : p.counters)
                { board += "[" + std::to_string(static_cast<int>(c.type)) + ":" + std::to_string(c.count) + "]"; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d && (d->tmpl == CardTemplate::BasicLand || d->tmpl == CardTemplate::ManaDork))
                { board += "{" + std::to_string(SourceMaxNetLive(state, p, *d)) + (CanTapNow(p, state.battlefield) ? "" : "s") + "}"; }
                board += "; ";
            }
            std::fprintf(stderr,
                "[tap-big] nodes=%llu ok=%d T%d cost=gen%d W%d U%d B%d R%d G%d C%d hyb%d x=%d crt=%d "
                "float=%d res=%llx umax=%d full=%d left=%d rp=%d | %s\n",
                static_cast<unsigned long long>(dn), ok ? 1 : 0, state.turn_number, cost.generic,
                cost.white, cost.blue, cost.black, cost.red, cost.green, cost.colorless,
                cost.hybrid_count, cost.has_x ? 1 : 0, for_creature ? 1 : 0, floating.Total(),
                static_cast<unsigned long long>(reserved_mask), untapped_max,
                out_full_pool ? 1 : 0, out_leftover ? 1 : 0, rp_colors ? 1 : 0, board.c_str());
        }
        if (ok) { tapstats::g_entries_ok.fetch_add(1, std::memory_order_relaxed);
                  tapstats::g_nodes_ok.fetch_add(dn, std::memory_order_relaxed); }
        else    { tapstats::g_entries_fail.fetch_add(1, std::memory_order_relaxed);
                  tapstats::g_nodes_fail.fetch_add(dn, std::memory_order_relaxed); }
        // Same nodes, split by the cache's REACH instead of by outcome: a hit costs no nodes, so
        // everything here is either a miss (cacheable, not yet memoised) or a shape the cache skips.
        (mc_active ? tapstats::g_mc_nodes_miss : tapstats::g_mc_nodes_skip)
            .fetch_add(dn, std::memory_order_relaxed);
    }
    const bool mc_alt_here = g_bt_ramp_feed_alt;
    if (mc_active) { g_bt_ramp_feed_alt = mc_alt_outer || mc_alt_here; }

    // MTG_TAP_TRIM (A/B lever, default OFF): release any creature this solve tapped whose WHOLE
    // contribution still sits unspent in the leftover pool -- the payment provably did not need
    // it. This is the real fix for the first-solution prefix walk's over-tap: it taps candidates
    // in list order while need remains, so a 1-yield elf tapped just before the scaler that
    // finishes the payment is a body lost for nothing (measured: paying 16 for a 15 cost cost one
    // pumped attacker and the T4 kill on StompySurprise d0 gi106 -- 27 vs 19 damage on battlefield
    // permutation alone; same family as gi47/gi445). Releasing ONLY provably-unneeded taps keeps
    // the payment's pip coverage intact by construction, is slot-order-invariant, and -- unlike
    // the rejected big-dorks-first experiment -- never changes WHICH sources a payment prefers
    // (the USER's elves ruling: engines tap last, and body preservation only matters when slack
    // exists, exactly when this fires). Eligibility is conservative: plain single-colour dorks and
    // scaled dorks only -- no Deathrite (its tap exiled a graveyard land we cannot restore), no
    // Arbor Elf (its yield rides a Forest, not itself), no domain/storage/filter shapes. Runs
    // BEFORE the mana-cache store so a cached entry replays the trimmed tap-set + leftover
    // identically to the live solve (hit/miss lockstep). Smallest yield first = most bodies
    // released per point of slack.
    if (trim_live && ok)
    {
        struct TrimCand { int idx; int yld; Color col; };
        static thread_local std::vector<TrimCand> s_trim_cands;
        s_trim_cands.clear();
        for (int i : s_trim_pre_untapped)
        {
            Permanent& p = state.battlefield[i];
            if (!p.tapped) { continue; }                       // not spent by this solve
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (!d || d->tmpl != CardTemplate::ManaDork) { continue; }
            const CardParams& dp = d->params;
            if (dp.gy_land_exile_mana || dp.domain_mana || dp.storage_land
                || IsManaConversionSource(dp) || !dp.mana_requires_land_subtype.empty()) { continue; }
            const std::vector<Color>& prod = EffectiveProduces(state, state.active_player_index, *d);
            if (prod.size() != 1) { continue; }                // wild contributions are not traceable
            const int y = PermanentManaYield(state, p, *d);
            if (y <= 0) { continue; }
            s_trim_cands.push_back({ i, y, prod[0] });
        }
        std::stable_sort(s_trim_cands.begin(), s_trim_cands.end(),
                         [](const TrimCand& a, const TrimCand& b) { return a.yld < b.yld; });
        auto pool_slot = [](ManaPool& mp, Color c) -> int*
        {
            switch (c)
            {
                case Color::White:     return &mp.white;
                case Color::Blue:      return &mp.blue;
                case Color::Black:     return &mp.black;
                case Color::Red:       return &mp.red;
                case Color::Green:     return &mp.green;
                case Color::Colorless: return &mp.colorless;
            }
            return nullptr;
        };
        for (const TrimCand& c : s_trim_cands)
        {
            // Release test, on whichever accounting this caller asked for (both when both):
            //  * leftover mode -- the dork's whole contribution must still sit unspent in its
            //    colour's leftover slot (exact: the payment provably never consumed it);
            //  * full-pool mode (the batch prepay's shape) -- subtracting the contribution from
            //    the produced pool must leave a pool that still CanPay(cost) (the same aggregate
            //    pool-level bar the prepay itself applies to its solves).
            int* left = out_leftover ? pool_slot(*out_leftover, c.col) : nullptr;
            if (out_leftover && (left == nullptr || *left < c.yld)) { continue; }
            int* full = out_full_pool ? pool_slot(*out_full_pool, c.col) : nullptr;
            if (out_full_pool)
            {
                if (full == nullptr || *full < c.yld) { continue; }
                *full -= c.yld;
                if (!out_full_pool->CanPay(cost)) { *full += c.yld; continue; }
            }
            if (left != nullptr) { *left -= c.yld; }
            state.battlefield[c.idx].tapped = false;
        }
    }

    // ---- Store (negatives always; a positive records its tap-set + the two order-dependent deltas) --
    // Never inside a muted recompute (workctr::StoresAllowed): it stands in for a plan-cache hit that did not run.
    // Such a solve stores into the MUTE OVERLAY instead (g_mana_mute; emptied when the outermost mute ends), so a
    // long muted recompute still reuses its own solves while leaving no trace in g_mana_cache.
    const bool mc_store_real = mc_active && workctr::StoresAllowedAt(workctr::kRefMana);
    const bool mc_store_mute = mc_active && !mc_store_real && workctr::t_mute != 0;
    if (mc_store_real || mc_store_mute)
    {
        if (mc_store_real && g_mana_cache.size() > 500000) { McTier1Clear(); g_mana_cache_bytes = 0; tier1::Set(tier1::kMana, 0); }   // bound cross-rollout growth
        ManaCacheEntry e; e.verify = mk2; e.payable = ok; e.drip_life = 0; e.self_life = 0;
        e.energy_spent = 0;
        e.dbg_pay_ctx = mc_ctx_pay; e.dbg_traits = mc_ctx_traits;   // pre-solve context (0 unless overflow/verify)
        e.feed_alt = !ok && mc_alt_here;
        e.work_known = !mc_mute0 && workctr::t_mute == 0;
        for (int k = 0; k < workctr::kKinds && e.work_known; ++k)
        {
            const long long d = workctr::t_n[k] - mc_work0[k];
            if (d < 0 || d > 0xFFFFFFFFll) { e.work_known = false; break; }   // a game reset inside / overflow
            e.work[k] = static_cast<std::uint32_t>(d);
        }
        bool storable = true;
        if (ok)
        {
            if (out_full_pool) { e.produced = *out_full_pool; }
            if (out_leftover)  { e.leftover = *out_leftover; }
            const int active = state.active_player_index;
            const int n = static_cast<int>(state.battlefield.size());
            // Two things move the OPPONENT's life during a payment (tap_self_damage hits the active
            // player): the Grove drip and the Zhur-Taa ping. The ping is counted per tap in the loop below
            // (every mana tap of a ping dork pings, there is no painless mode) and REPLAYED per tap, so the
            // drip is the observed diff with the pings added back -- its magnitude is all the replay needs,
            // since OpponentGainsLife re-derives the sign. (Before the ping existed this was the bare diff,
            // which a Druid tap would have replayed as the opponent GAINING life.) Set after the loop.
            const int mc_opp_life_post = state.players[1 - active].life;
            int mc_ping_total = 0;
            // Painland self-damage: the observed active-life delta (taps are the only thing a solve
            // does to our life). Aggregate, because per-tap replay cannot see which MODE paid.
            e.self_life = mc_life_pre - state.players[active].life;
            // Aether Hub {E}: the observed energy delta, same aggregate argument.
            e.energy_spent = mc_energy_pre - state.players[active].energy_counters;
            for (int i = 0; i < n; ++i)
            {
                const Permanent& p = state.battlefield[i];
                if (p.controller_index != active) { continue; }
                // Same ordinal index space as the pre-scan above, and symmetric with it: a permanent
                // with no ordinal is not a mana source, and a payment only ever taps sources (the
                // backtracker iterates `cands`, which is exactly this predicate). The pre-scan sets
                // no bit for such a permanent, so this scan must not read one either -- otherwise an
                // ordinary tapped ATTACKER would read a foreign source's bit. Skipping them is what
                // the old battlefield-indexed code did in effect, since a pre-tapped non-source had
                // its own bit set and fell straight through this test.
                const int ob = s_mc_bf_gate ? i : mc_ord[static_cast<std::size_t>(i)];
                if (ob < 0) { continue; }
                const bool was_tapped = ob < 64 ? ((pre_tapped_lo >> ob) & 1ull) != 0
                                                : ((pre_tapped_hi >> (ob - 64)) & 1ull) != 0;
                if (p.tapped && !was_tapped)   // newly tapped by this solve
                {
                    const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card);
                    if (!McAllSources() && !McSimpleTap(pd)) { storable = false; break; }
                    if (pd) { mc_ping_total += pd->params.tap_mana_damage_each_opponent * gamesetup::OpponentHeads(); }
                    int burn = 0;
                    if (pd && pd->params.storage_land)
                    {
                        for (const std::pair<int, int>& s : mc_storage_pre)
                        { if (s.first == i) { burn = s.second - p.storage_counters; break; } }
                    }
                    std::uint64_t desc = 0; int slot = i;
                    if (mc_canon)
                    {
                        desc = (i < static_cast<int>(mc_desc.size())) ? mc_desc[i] : 0ull;
                        if (desc == 0ull) { storable = false; break; }   // tapped a source the key never saw
                        slot = 0;                                        // ORDINAL position in the source list
                        for (int q = 0; q < i; ++q) { if (mc_desc[q] != 0ull) { ++slot; } }
                    }
                    e.taps.push_back({ desc, slot, burn, p.mana_tap_mark, p.mana_tap_life_loss,
                                       t_bt_flex_collect ? p.mana_flex : std::uint8_t{0} });
                }
            }
            e.drip_life = std::abs(mc_opp_life_post - mc_opp_life_pre + mc_ping_total);
        }
        if (tapstats::Enabled() && !storable)
        { tapstats::g_mc_unstorable.fetch_add(1, std::memory_order_relaxed); }
        if (storable && mc_store_real) { McTier1Insert(mk1, std::move(e)); }
        else if (storable)
        {
            if (g_mana_mute.size() >= 65536) { g_mana_mute.clear(); }   // bound one long muted recompute
            g_mana_mute.insert_or_assign(mk1, std::move(e));
        }
    }
    // §2a: sacrifice the Treasures this solve cracked. AFTER the cache store above, so the stored
    // entry describes the same board the live solve produced (hit/miss lockstep). Done here rather
    // than only in TapForCostSharedOnce so the TurnSolver callers of this entry are covered too.
    if (ok) { CommitPaySacSacrifices(state, state.active_player_index); }
    return ok;
}

// Format the one aggregated life-watcher event for the play viewer (viewer issue #11). See the
// declaration in SpellEffects.h for why this is out-of-line: it runs only on a real human-play
// resolution (the event sink is nulled in every search/rollout), so it is cold by construction.
//
// `subject_index >= 0` names the creature that ENTERED (the enter-watcher case); -1 means the
// subject is a creature that DIED (the Massacre Wurm case -- the dead card has already left the
// battlefield, so there is no index left to name it by). Both read the same way in the history:
// what happened, which watchers saw it (with multiplicity), and the resulting life swing.
//
//   "<drop> 1/1 Spirit Token entered under the opponent -- Suture Priest x2: opponent -2 (12->10)"
//   "<drop> Birds of Paradise entered -- Essence Warden: you +1 (20->21)"
std::string DescribeLifeWatchers(const GameState& state, int subject_controller, int subject_index,
                                 const std::vector<std::pair<std::string, int>>& on_subject,
                                 const std::vector<std::pair<std::string, int>>& on_other,
                                 int life_before_subject, int life_before_other)
{
    auto who = [&](int idx) { return idx == state.active_player_index ? "you" : "opponent"; };
    auto list = [](const std::vector<std::pair<std::string, int>>& v)
    {
        std::string s;
        for (const auto& e : v)
        {
            if (!s.empty()) { s += ", "; }
            s += e.first;
            if (e.second > 1) { s += " \xC3\x97" + std::to_string(e.second); }   // " x2"
        }
        return s;
    };
    auto swing = [&](int idx, int before)
    {
        const int now = state.players[idx].life, d = now - before;
        return std::string(who(idx)) + " " + (d >= 0 ? "+" : "\xE2\x88\x92")   // U+2212 MINUS SIGN
             + std::to_string(std::abs(d)) + " (" + std::to_string(before)
             + "\xE2\x86\x92" + std::to_string(now) + ")";                     // U+2192 arrow
    };

    std::string head;
    if (subject_index >= 0 && subject_index < static_cast<int>(state.battlefield.size()))
    {
        head = state.battlefield[subject_index].card.m_name.str() + " entered";
        if (subject_controller != state.active_player_index) { head += " under the opponent"; }
    }
    else
    {
        head = std::string("a creature the ") + who(subject_controller) + " controlled died";
    }

    // One clause per side whose life actually moved, subject side first (that is the side the
    // event is ABOUT). A side with no watcher contributes nothing rather than a "+0".
    std::string body;
    if (!on_subject.empty())
    { body += list(on_subject) + ": " + swing(subject_controller, life_before_subject); }
    if (!on_other.empty())
    {
        if (!body.empty()) { body += "; "; }
        body += list(on_other) + ": " + swing(1 - subject_controller, life_before_other);
    }
    // Icon by what actually happened to the OPPONENT: a drain reads as blood, a pure lifegain
    // (Essence Warden / Suture Priest clause 1 off our own creature) reads as a heart -- matching
    // the lifegain/lifeloss split the ApplyOpponentLifegain event already uses.
    const int opp = 1 - state.active_player_index;
    const int opp_before = (opp == subject_controller) ? life_before_subject : life_before_other;
    const bool drained = state.players[opp].life < opp_before;
    return (drained ? "\xF0\x9F\xA9\xB8 " : "\xF0\x9F\x92\x9A ")   // U+1FA78 blood / U+1F49A heart
         + head + " \xE2\x80\x94 " + body;                          // em dash
}

static bool OrderedTutorMatches(const Card& card, const CardParams& pp)
{
    const CardDefinition* d = CardDatabase::Instance().LookupCached(card);
    const Card& printed = d ? d->card : card;
    if (!TutorNumericFilterOk(printed, pp)) { return false; }
    if (pp.tutor_types.empty()) { return true; }
    for (const std::string& type : pp.tutor_types)
    { if (CardMatchesTypeName(printed, type)) { return true; } }
    return false;
}

std::vector<std::string> OrderedTutorTopPackages(const GameState& state, int controller,
                                                const CardParams& pp)
{
    std::map<std::string, int> copies;
    for (const Card& c : state.players[static_cast<std::size_t>(controller)].library)
    { if (OrderedTutorMatches(c, pp)) { ++copies[c.m_name.str()]; } }
    if (!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    {
        const auto package = ResolveProvider(state).OrderedTutorTopSinglePackage(
            state, controller, pp, {copies.begin(),copies.end()});
        if (package && package->size() <= static_cast<std::size_t>(std::max(0,pp.tutor_top_count)))
        {
            auto remaining = copies;
            bool valid = true;
            for (const auto& name : *package)
            {
                const auto found = remaining.find(name);
                if (found == remaining.end() || found->second <= 0) { valid = false; break; }
                --found->second;
            }
            if (valid) { return {orderedtutor::Encode(*package)}; }
        }
    }
    std::vector<std::pair<std::string,int>> admitted{copies.begin(), copies.end()};
    if (!HumanPlayActive() && !DecisionUnpruned(UnprunedGate::Tutor))
    {
        auto filtered = admitted;
        ResolveProvider(state).OrderedTutorTopCandidateFilter(state, controller, pp, filtered);
        bool any = false;
        for (const auto& entry : filtered)
        {
            // Restriction only: a name/count the legal census lacks is ignored, never added.
            const auto found = copies.find(entry.first);
            if (found != copies.end() && entry.second > 0 && entry.second <= found->second) { any = true; }
            else { any = false; break; }
        }
        if (any) { admitted = std::move(filtered); }
    }
    std::vector<std::string> legal = orderedtutor::Enumerate(admitted, pp.tutor_top_count);
    const auto preferred = ResolveProvider(state).OrderedTutorTopPriorityPackages(state, controller, pp);
    if (preferred.empty()) { return legal; }
    std::unordered_map<std::string, std::size_t> legal_index;
    legal_index.reserve(legal.size());
    for (std::size_t i = 0; i < legal.size(); ++i) { legal_index.emplace(legal[i], i); }
    std::vector<bool> emitted(legal.size(), false);
    std::vector<std::string> ranked;
    ranked.reserve(legal.size());
    for (const auto& names : preferred)
    {
        const std::string pin = orderedtutor::Encode(names);
        const auto found = legal_index.find(pin);
        if (found == legal_index.end() || emitted[found->second]) { continue; }
        emitted[found->second] = true;
        ranked.push_back(legal[found->second]);
    }
    for (std::size_t i = 0; i < legal.size(); ++i)
    { if (!emitted[i]) { ranked.push_back(legal[i]); } }
    return ranked;
}

void PerformOrderedTutorToTop(GameState& state, int controller, const CardDefinition& def,
                               const std::string& encoded, bool human_repick)
{
    Player& ap = state.players[static_cast<std::size_t>(controller)];
    const int maximum = def.params.tutor_top_count;
    std::vector<std::string> names = orderedtutor::Decode(encoded);
    if (static_cast<int>(names.size()) > maximum) { names.resize(static_cast<std::size_t>(maximum)); }
    if (human_repick && g_play_sac_tutor_chooser)
    {
        std::vector<Card> candidates;
        for (const Card& c : ap.library)
        { if (OrderedTutorMatches(c, def.params)) { candidates.push_back(c); } }
        std::stable_sort(candidates.begin(), candidates.end(), [](const Card& a, const Card& b)
        { return a.m_name.str() < b.m_name.str(); });
        std::vector<int> suggested;
        std::vector<bool> used(candidates.size(), false);
        for (const std::string& name : names)
        {
            for (std::size_t i = 0; i < candidates.size(); ++i)
            {
                if (!used[i] && candidates[i].m_name.str() == name)
                { used[i] = true; suggested.push_back(static_cast<int>(i)); break; }
            }
        }
        const std::vector<int> picked = (*g_play_sac_tutor_chooser)(
            state, controller, def.card.m_name.str() + " (put on TOP)", candidates, maximum, suggested);
        names.clear();
        std::fill(used.begin(), used.end(), false);
        for (int i : picked)
        {
            if (i < 0 || i >= static_cast<int>(candidates.size()) || used[i]
                || static_cast<int>(names.size()) >= maximum) { continue; }
            used[i] = true;
            names.push_back(candidates[i].m_name.str());
        }
    }
    std::vector<Card> selected;
    for (const std::string& name : names)
    {
        for (std::size_t i = 0; i < ap.library.size(); ++i)
        {
            if (ap.library[i].m_name.str() != name || !OrderedTutorMatches(ap.library[i], def.params)) { continue; }
            selected.push_back(ap.library[i]);
            ap.library.erase(ap.library.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    if (RevealVisible() && !selected.empty())
    {
        // The revealed SET is public; the final top-first order is private.
        std::vector<Card> revealed = selected;
        std::stable_sort(revealed.begin(), revealed.end(), [](const Card& a, const Card& b)
        { return a.m_name.str() < b.m_name.str(); });
        std::vector<int> nums;
        std::vector<std::string> seen_names;
        for (const Card& c : revealed) { nums.push_back(c.m_number); seen_names.push_back(c.m_name.str()); }
        EmitReveal(state.turn_number, def.card.m_name.str() + " (searched)", nums, seen_names, nums, {},
                   std::vector<std::string>(nums.size(), "to top"));
    }
    // The shuffle is unconditional, including a fail-to-find, and precedes placement.
    ShuffleAfterSearch(state, controller);
    if (human_repick && g_play_top_chooser && selected.size() > 1)
    {
        const TopDisposition disp = (*g_play_top_chooser)(
            state, def.card.m_name.str(), selected, LookKind::ReorderNoShuffle);
        std::vector<Card> ordered;
        std::vector<bool> used(selected.size(), false);
        for (int i : disp.top_order)
        {
            if (i < 0 || i >= static_cast<int>(selected.size()) || used[i]) { continue; }
            used[i] = true;
            ordered.push_back(selected[i]);
        }
        for (std::size_t i = 0; i < selected.size(); ++i)
        { if (!used[i]) { ordered.push_back(selected[i]); } }
        selected = std::move(ordered);
    }
    for (auto it = selected.rbegin(); it != selected.rend(); ++it)
    { ap.library.insert(ap.library.begin(), *it); }
    if (!selected.empty())
    {
        state.top_stacked_turn = state.TurnSeq();
        state.top_stacked_card_number = selected.front().m_number;
    }
}

// Ranger of Eos: "search your library for up to two creature cards with mana value 1 or less,
// reveal them, put them into your hand, then shuffle." The etb_tutor_hand_count > 1 multi-tutor:
// resolved once, at the ETB, identically on the cast path and the Birthing Pod / Chord put path
// (there is no cast-time plan axis for the pair -- see the enumeration exclusion in TurnSolver).
// WHICH cards = DecisionProvider::TutorHandPutList (ordered, one entry per library COPY, so "two
// Carrion Feeders" is a legal pick); human play overrides through the existing sac_tutor
// multi-pick chooser. ONE ShuffleAfterSearch after every fetched card has left the library --
// a second call would burn a search_count ordinal and reseed every later fetch's reshuffle.
void PerformEtbTutorToHandMulti(GameState& state, int controller_index, const CardParams& pp,
                                const std::string& source_name)
{
    Player& ap = state.players[controller_index];
    const int want = pp.etb_tutor_hand_count;
    std::vector<std::string> list =
        ResolveProvider(state).TutorHandPutList(state, controller_index, pp, want);
    if (g_play_sac_tutor_chooser)
    {
        // Human play (--claude-play / viewer): surface the pair pick through the sac_tutor
        // multi-pick decision (candidates = every matching library copy, heuristic subset =
        // the provider list). Nulled by RevealLogPause during search/rollout -> byte-identical.
        std::vector<Card> cands;
        for (const Card& lc : ap.library)
        {
            const CardDefinition* d    = CardDatabase::Instance().LookupCached(lc);
            const Card&           card = d ? d->card : lc;
            bool type_ok = false;
            for (const std::string& t : pp.tutor_types)
            { if (CardMatchesTypeName(card, t)) { type_ok = true; break; } }
            if (type_ok && TutorNumericFilterOk(card, pp)) { cands.push_back(lc); }
        }
        std::vector<int> heur;
        std::vector<bool> used(cands.size(), false);
        for (const std::string& nm : list)
        {
            for (int i = 0; i < static_cast<int>(cands.size()); ++i)
            {
                if (!used[i] && cands[i].m_name.str() == nm)
                { used[i] = true; heur.push_back(i); break; }
            }
        }
        // "Any number" (Grozoth: etb_tutor_hand_count 999, a count that never binds): the human is offered
        // every matching copy, never "pick up to 999".
        const int ask = std::min(want, static_cast<int>(cands.size()));
        const std::vector<int> picked = (*g_play_sac_tutor_chooser)(
            state, controller_index, source_name + " (put in HAND)", cands, ask, heur);
        list.clear();
        for (int i : picked)
        {
            if (i >= 0 && i < static_cast<int>(cands.size()))
            { list.push_back(cands[i].m_name.str()); }
        }
    }
    int put = 0;
    for (const std::string& nm : list)
    {
        if (put >= want) { break; }
        for (int i = 0; i < static_cast<int>(ap.library.size()); ++i)
        {
            if (ap.library[i].m_name.str() == nm)
            {
                Card c = ap.library[i];
                ap.library.erase(ap.library.begin() + i);
                EnterHand(state, controller_index, std::move(c), HandEntryReason::Tutor);
                ++put;
                if (g_play_event_sink && !g_tap_speculating)
                {
                    EmitPlayEvent(state.turn_number, "tutor",
                                  "\xF0\x9F\x94\x8D " + nm + " -- searched to hand ("
                                  + source_name + ")");
                }
                break;
            }
        }
    }
    // Searching the library shuffles it (CR 701.19) -- unconditional like PerformTutor's, and
    // exactly ONCE for the whole multi-fetch.
    ShuffleAfterSearch(state, controller_index);
}

// ---- PAYER-OWNED UNTAPPERS: the exact host model (see UntapperPaymentOwned, SpellEffects.h) -------------------
// A host is a land the untapper may legally target (LiteralUntapLandTargetLegal: Arbor Elf a current Forest,
// Voyaging Satyr any land) whose mana ability is a PLAIN one: one unit of one of its own colours, no activation
// cost, no tap side effect, no spending restriction. Re-tapping it then makes exactly (one of its colours) +
// (everything its tap adds: land Auras, global land-tap bonuses -- LandAuraAddToPoolOfLand, the land's own tap
// credit). A land with any other shape is NOT a host here: the payer credits nothing for it, an under-credit
// (never a phantom). No such land is in a Triad list today; widen this predicate, with the recipe, if one is.
//
// ONE SCAN PER QUESTION (2026-12-31, exact). The per-land questions below used to rescan the battlefield for every
// land (LandHasShroud, LandTypeChangedToIsland three times, LandAuraAddToPoolOfLand). OwnedUntapScan walks it once and
// keeps what those scans look for: the land numbers under a shroud-granting land Aura, whether any land's type is set
// to Island, and the numbers that carry any land Aura. Decks with a wider source of shroud (Sterling Grove) take the
// unchanged functions. MTG_OWNED_UNTAP_SCAN=0 restores the per-land scans; MTG_OWNED_UNTAP_SCAN_VERIFY=1 runs both and
// aborts on a difference.
struct OwnedUntapScan
{
    static constexpr int kMax = 24;
    bool blocked = false;      // OwnedUntapBoardBlocksHosts
    bool islandized = false;   // some land's type is set to Island now: ask LandTypeChangedToIsland per land
    bool granted = false;      // a land-type grantor is on the battlefield (LandTypeGrantMask may be non-zero)
    bool full = false;         // a list overflowed: ask the unchanged functions
    int n_shroud = 0, n_aura = 0;
    int shroud[kMax];
    int aura[kMax];
    bool Shrouded(int num) const { for (int i = 0; i < n_shroud; ++i) { if (shroud[i] == num) { return true; } } return false; }
    bool HasAura(int num) const  { for (int i = 0; i < n_aura; ++i) { if (aura[i] == num) { return true; } } return false; }
    explicit OwnedUntapScan(const GameState& state)
    {
        // A land tap that is OBSERVABLE beyond its mana (Manabarbs-style damage on every land tap) would make the
        // re-tap a different event from "one more tap of the host's mana"; the payer does not model that.
        if (state.dmg_events_armed) { blocked = true; return; }
        for (const Permanent& p : state.battlefield)
        {
            if (p.islandize_target != 0) { islandized = true; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d == nullptr) { continue; }
            if (d->params.lands_you_control_all_basic_types || d->params.each_land_gains_basic_type_mask != 0)
            { granted = true; }
            if (p.aura_attached_to != 0 && d->params.land_aura_sets_island) { islandized = true; }
            if (d->params.land_tap_damage_each_player && !p.pay_sac_eaten && !p.def_absent) { blocked = true; return; }
            if (p.aura_attached_to == 0 || !d->params.is_land_aura) { continue; }
            if (n_aura == kMax) { full = true; continue; }
            aura[n_aura++] = p.aura_attached_to;
            if (d->params.land_aura_grants_shroud) { shroud[n_shroud++] = p.aura_attached_to; }
        }
    }
};
static bool OwnedUntapScanOn()
{ static const bool v = EnvOn("MTG_OWNED_UNTAP_SCAN", true); return v; }            // DEFAULT ON; =0 the per-land scans
static bool OwnedUntapScanVerify()
{ static const bool v = EnvOn("MTG_OWNED_UNTAP_SCAN_VERIFY"); return v; }           // DIAGNOSTIC, default off

// `scan`: the board's one walk (above), or null = ask the per-land functions.
static std::uint8_t OwnedUntapHostBaseMask(const GameState& state, int controller, const Permanent& q,
                                           const CardDefinition& sd, const OwnedUntapScan* scan)
{
    if (q.controller_index != controller || q.pay_sac_eaten || q.def_absent || !q.card.IsLand()) { return 0; }
    if (q.card.HasSupertype(Supertype::Snow)) { return 0; }
    // A land creature (an animated Forest that attacked) re-taps like any land, unless it may not tap for mana
    // now (summoning sick, CR 302.6).
    if ((q.card.IsCreature() || q.is_animated) && !CanTapNow(q, state.battlefield)) { return 0; }
    if (scan != nullptr && !scan->full && !state.deck_has_enchantment_shroud)
    {
        // LiteralUntapLandTargetLegal, term for term, for a land we control (hexproof stops only an opponent's).
        if (!sd.params.untap_target_land || scan->Shrouded(q.card.m_number)) { return 0; }
        const std::string& sub = sd.params.untap_target_land_subtype;
        if (!sub.empty() && !(scan->islandized ? LandHasSubtypeNow(state, q, sub)
                                               : LandHasSubtypeNotIslandized(state, q, sub))) { return 0; }
    }
    else if (!LiteralUntapLandTargetLegal(state, q, controller, sd)) { return 0; }
    const CardDefinition* ld = CardDatabase::Instance().LookupCached(q.card);
    if (ld == nullptr) { return 0; }
    const bool no_island = scan != nullptr && !scan->islandized;
    if (!no_island && LandTypeChangedToIsland(state, q)) { return 1u << static_cast<int>(Color::Blue); }
    const CardParams& k = ld->params;
    if (ld->tmpl != CardTemplate::BasicLand || IsForbiddenOrchard(ld) || ManaProducedPerTap(*ld) != 1
        || k.is_filter || k.any_color_filter || k.ramp_filter || k.storage_land || k.domain_mana
        || k.produces_any_combination || k.reflecting || k.mana_colors_of_graveyard_legends
        || !k.mana_colors_of_controlled_subtype.empty() || k.untap_creature_cost.has_value()
        || k.enters_with_mana_counters > 0 || k.energy_per_colored_tap > 0 || k.gy_land_exile_mana
        || k.tap_self_damage > 0 || EffectiveTapSelfDamage(state, *ld) > 0 || k.tap_is_life_payment
        || k.tap_opponent_lifegain > 0 || k.tap_mana_damage_each_opponent > 0
        || k.colored_creature_only || k.creature_mana_only || !k.mana_only_subtype.empty()
        || k.mana_only_spell_min_mv > 0 || k.mana_only_spell_or_x || IsScaledManaLand(*ld)
        || IsPaySacSource(*ld) || IsOnDemandSacDef(*ld) || DepletionCountersOn(q) > 0
        || !dmgev::CanPayManaTapLife(state, controller, *ld))
    { return 0; }
    std::uint8_t mask = 0;
    // (ld is a land, never an untapper: EffectiveProducesFor's first test is false.)
    for (Color c : no_island ? EffectiveProducesNotIslandized(state, controller, *ld, &q, /*in_hand=*/false)
                             : EffectiveProducesFor(state, controller, *ld, &q, /*in_hand=*/false))
    {
        const int ci = static_cast<int>(c);
        if (ci >= 0 && ci < 6) { mask |= static_cast<std::uint8_t>(1u << ci); }
    }
    return mask;
}

static std::uint8_t OwnedUntapUnionWalk(const GameState& state, int controller, const CardDefinition& sd,
                                        const OwnedUntapScan* scan, bool any_only)
{
    // A land whose every possible colour is in the mask already cannot add one: its printed colours, unless a chosen
    // colour, a type grant or an Island setting can make it produce another.
    const bool printed_only = scan != nullptr && !scan->islandized && !scan->granted;
    std::uint8_t mask = 0;
    for (const Permanent& q : state.battlefield)
    {
        if (q.controller_index != controller || !q.card.IsLand()) { continue; }
        if (printed_only && mask != 0)
        {
            const CardDefinition* ld = CardDatabase::Instance().LookupCached(q.card);
            if (ld != nullptr && !ld->params.etb_choose_color && !ld->params.reflecting)
            {
                std::uint8_t can = 0;
                for (Color c : ld->params.produces)
                { const int ci = static_cast<int>(c); if (ci >= 0 && ci < 6) { can |= static_cast<std::uint8_t>(1u << ci); } }
                if ((can & ~mask) == 0) { continue; }
            }
        }
        mask |= OwnedUntapHostBaseMask(state, controller, q, sd, scan);
        if (mask == 63u || (any_only && mask != 0)) { break; }
    }
    return mask;
}

static std::uint8_t OwnedUntapUnion(const GameState& state, int controller, const CardDefinition& sd, bool any_only)
{
    if (!sd.params.untap_target_land) { return 0; }
    const OwnedUntapScan scan(state);
    if (scan.blocked) { return 0; }
    if (!OwnedUntapScanOn()) { return OwnedUntapUnionWalk(state, controller, sd, nullptr, any_only); }
    const std::uint8_t mask = OwnedUntapUnionWalk(state, controller, sd, &scan, any_only);
    if (OwnedUntapScanVerify() && mask != OwnedUntapUnionWalk(state, controller, sd, nullptr, any_only))
    { std::fprintf(stderr, "[owned-untap-scan] UNION MISMATCH\n"); std::abort(); }
    return mask;
}
std::uint8_t OwnedUntapHostUnionMask(const GameState& state, int controller, const CardDefinition& sd)
{ return OwnedUntapUnion(state, controller, sd, /*any_only=*/false); }
bool OwnedUntapAnyHost(const GameState& state, int controller, const CardDefinition& sd)
{ return OwnedUntapUnion(state, controller, sd, /*any_only=*/true) != 0; }

// `a` makes at least everything `b` makes: a superset of base colours and at least as much of every kind of bonus
// mana. Then any payment reachable through `b` is reachable through `a` (more floating mana never blocks one), and
// the choice of physical host changes nothing else (its tapped state is the same after either), so `b` is no branch.
static bool OwnedUntapHostDominates(const UntapLandHosts::Host& a, const UntapLandHosts::Host& b)
{
    const ManaPool& x = a.bonus;
    const ManaPool& y = b.bonus;
    return (a.base_mask & b.base_mask) == b.base_mask
        && x.white >= y.white && x.blue >= y.blue && x.black >= y.black && x.red >= y.red
        && x.green >= y.green && x.colorless >= y.colorless && x.wild >= y.wild
        && x.wild_c == y.wild_c && x.wild_phantom == y.wild_phantom && x.wild_conv == y.wild_conv
        && x.snow_units == y.snow_units;
}

static std::uint8_t OwnedUntapHostsWalk(const GameState& state, int controller, const CardDefinition& sd,
                                        UntapLandHosts* out, const OwnedUntapScan* scan)
{
    if (out != nullptr) { out->hosts.clear(); }
    std::uint8_t mask = 0;
    for (const Permanent& q : state.battlefield)
    {
        if (q.controller_index != controller || !q.card.IsLand()) { continue; }
        const std::uint8_t m = OwnedUntapHostBaseMask(state, controller, q, sd, scan);
        if (m == 0) { continue; }
        mask |= m;
        if (out == nullptr) { continue; }
        UntapLandHosts::Host h{ q.card.m_number, ManaPool{}, m };
        // The host's own tap credit beyond its base unit: none without an Aura on it or a global land-tap bonus.
        if (scan == nullptr || scan->full || state.deck_has_land_tap_bonus || scan->HasAura(q.card.m_number))
        { LandAuraAddToPoolOfLand(h.bonus, state, q); }
        bool dominated = false;
        for (const UntapLandHosts::Host& o : out->hosts)
        { if (OwnedUntapHostDominates(o, h)) { dominated = true; break; } }
        if (dominated) { continue; }
        std::erase_if(out->hosts, [&](const UntapLandHosts::Host& o) { return OwnedUntapHostDominates(h, o); });
        out->hosts.push_back(h);
    }
    if (out != nullptr)
    {
        std::stable_sort(out->hosts.begin(), out->hosts.end(), [](const auto& a, const auto& b)
        { return a.bonus.Total() > b.bonus.Total(); });
    }
    return mask;
}

std::uint8_t OwnedUntapHostsBuild(const GameState& state, int controller, const CardDefinition& sd,
                                  UntapLandHosts* out)
{
    if (out != nullptr) { out->hosts.clear(); }
    if (!sd.params.untap_target_land) { return 0; }
    const OwnedUntapScan scan(state);
    if (scan.blocked) { return 0; }
    if (!OwnedUntapScanOn()) { return OwnedUntapHostsWalk(state, controller, sd, out, nullptr); }
    const std::uint8_t mask = OwnedUntapHostsWalk(state, controller, sd, out, &scan);
    if (OwnedUntapScanVerify())
    {
        UntapLandHosts old;
        bool same = OwnedUntapHostsWalk(state, controller, sd, out != nullptr ? &old : nullptr, nullptr) == mask;
        if (out != nullptr)
        {
            same = same && old.hosts.size() == out->hosts.size();
            for (std::size_t k = 0; same && k < old.hosts.size(); ++k)
            {
                same = old.hosts[k].number == out->hosts[k].number && old.hosts[k].base_mask == out->hosts[k].base_mask
                    && old.hosts[k].bonus == out->hosts[k].bonus;
            }
        }
        if (!same) { std::fprintf(stderr, "[owned-untap-scan] HOSTS MISMATCH\n"); std::abort(); }
    }
    return mask;
}
