#include "EffectHandler.h"
#include "ai/ManaPayment.h"
#include "TriadPermissions.h"
#include "SpellEffects.h"
#include "CastDiscard.h"
#include "RolloutTouch.h"
#include "IndexCarry.h"
#include "GameLogger.h"   // g_real_resolution + heurarm::t_job_name (MTG_DRAWX_TRACE)
#include <algorithm>
#include "EnvFlags.h"
#include <mutex>
#include <set>
#include <cstdio>
#include <cstdint>
// dladdr() is POSIX; MSVC has no equivalent. MTG_HAVE_DLADDR gates the one diagnostic that
// uses it (NoteWholeLibraryReadSite below) -- see the note there for why this is guarded.
#if !defined(_MSC_VER) && (defined(__unix__) || defined(__APPLE__))
#define MTG_HAVE_DLADDR 1
#include <dlfcn.h>
#endif

// Bring to Light's resolution (defined beside ResolveHideawayFreeCast, below).
static void ResolveConvergeTutorSpell(GameState& state, const StackEntry& entry, const CardDefinition& def);

// Execution-trace instrumentation sink (off by default -> byte-identical). See RolloutTouch.h.
namespace rollout_touch { thread_local Sink* g_sink = nullptr; }

// Index-carry recorder sink (off by default -> byte-identical). See IndexCarry.h. Defined beside
// its sibling above because both are per-thread instrumentation hooks reached from header-inline
// code, and CMake lists sources explicitly (no glob), so a new .cpp would be a build-file change
// for one line of storage.
namespace indexcarry
{
thread_local Sink* t_sink = nullptr;

// See the declaration in IndexCarry.h. Off unless MTG_INDEX_CARRY_SITES; one line per distinct
// return address, first sighting only, so the output is a short list to feed addr2line rather than
// hundreds of thousands of duplicates.
// PRINT THE FILE-RELATIVE OFFSET, not the runtime address, and that distinction is the whole
// usefulness of this tool. The binary is a PIE, so a raw `%p` is only resolvable if you also know
// the load base -- which means guessing it, remembering to run under `setarch -R`, and getting `??`
// from addr2line the moment you resolve against a DIFFERENT build of the same source (Release traced,
// Profile resolved: the only build with line numbers is the one whose base you no longer know). The
// offset is base-independent, so the loop is just:
//
//     MTG_INDEX_CARRY=1 MTG_INDEX_CARRY_SITES=1 ./build/Profile/mtg --batch <probe> --threads 1
//     addr2line -f -C -i -e build/Profile/mtg <offset>
//
// dladdr's `dli_fbase` is the mapped base of the object the address lives in, so this is also
// correct for a site that ends up in a shared library rather than the executable.
//
// PLATFORM-GUARDED, and it is guarded because the UNGUARDED version of this exact diagnostic broke
// the Windows CI build once already: 9a22313b shipped a bare __builtin_return_address(0) and MSVC
// failed with C3861 (fixed in 73764342 by MTG_RETURN_ADDRESS). dladdr/<dlfcn.h> are POSIX and have
// no MSVC equivalent that is worth having here, so MSVC keeps the raw-pointer print. This whole
// function is diagnostic-only -- it returns before doing anything unless MTG_INDEX_CARRY_SITES is
// set -- so the platform split cannot affect play on either OS.
void NoteWholeLibraryReadSite(const void* ret)
{
    static const bool on = EnvOn("MTG_INDEX_CARRY_SITES");
    if (!on) { return; }
    static std::mutex              mu;
    static std::set<const void*>   seen;
    std::lock_guard<std::mutex>    lk(mu);
    if (!seen.insert(ret).second) { return; }
#if defined(MTG_HAVE_DLADDR)
    Dl_info info{};
    if (ret != nullptr && dladdr(ret, &info) != 0 && info.dli_fbase != nullptr)
    {
        const std::uintptr_t off = reinterpret_cast<std::uintptr_t>(ret)
                                 - reinterpret_cast<std::uintptr_t>(info.dli_fbase);
        std::fprintf(stderr,
                     "=== ICARRY whole-library read site: +0x%zx in %s   (addr2line -f -C -i -e "
                     "<binary> 0x%zx)%s%s ===\n",
                     static_cast<std::size_t>(off),
                     info.dli_fname ? info.dli_fname : "?",
                     static_cast<std::size_t>(off),
                     info.dli_sname ? "  sym=" : "",
                     info.dli_sname ? info.dli_sname : "");
        return;
    }
#endif
    std::fprintf(stderr, "=== ICARRY whole-library read site: %p (no dladdr -- resolve the load "
                         "base yourself, or run this probe on Linux) ===\n", ret);
}
}   // namespace indexcarry

// ---- Helpers ----

void EffectHandler::EnterBattlefield(GameState& state, const StackEntry& entry,
                                      const CardDefinition& def)
{
    RingScryPinScope ring_scry(def.params.etb_ring_tempts > 0 ? entry.scry_pin : -1);
    rollout_touch::Record(entry.source.m_name.str());   // execution-trace: permanent's code runs on the battlefield
    if (def.params.etb_ring_tempts > 0 || def.params.cast_trigger_instant_sorcery_damage_each_opponent > 0
        || !def.params.cast_token_keywords.empty()) { state.stack_rules_observable = true; }
    if (def.params.upkeep_triad_exile_free_play) { state.triad_rules_observable = true; }
    Permanent perm;
    perm.card              = def.card;
    perm.card.PreservePhysicalIdentityFrom(entry.source);
    perm.controller_index  = entry.controller_index;
    perm.owner_index       = CardOwnerPlayer(entry.source, entry.controller_index);
    perm.entered_this_turn = true;
    // Generator Servant: haste-tagged mana was spent on this creature spell -> "it gains haste until
    // end of turn" (the permanent it becomes; CR 611.2c). Lockstep twin: apply_one's creature-enter
    // branch (cast_haste_from_mana). false for every other entry -> byte-identical.
    if (entry.haste_from_mana) { perm.temp_haste = true; }
    // Myojin of Life's Web: "enters with a divinity counter on it if you cast it from your hand" -- an as-enters
    // replacement keyed on the CAST ZONE (a put never reaches here; a cast off the top / exile has cast_from_hand
    // false). Lockstep twin: apply_one's creature-enter branch.
    if (entry.cast_from_hand && def.params.cast_from_hand_enters_with_divinity_counters > 0)
    { perm.counters.Add(Counter::Type::Divinity, def.params.cast_from_hand_enters_with_divinity_counters); }
    // Sakashima's Protege: "You may have this creature enter as a copy of any permanent that
    // entered this turn." Replace the entering card with the chosen source's PRINTED card
    // (CR 706.2 copiable values -- no counters/attachments/temp pumps), keeping this cast's
    // m_number. The COPIED definition then drives enters-tapped/loyalty and, below, the enter
    // triggers -- so a copy of Breaching Dragonstorm re-fires its exile trigger. Lockstep twin:
    // apply_one's creature-enter branch makes the identical swap.
    const CardDefinition* edef = &def;
    if (def.params.enter_as_copy_of_entrant || def.params.enter_as_copy_of_creature)
    {
        // The searched pick rides entry.enchant_target (reused as the copy-source m_number, the
        // aura/trick precedent; -1 = searched decline, 0 = heuristic).
        const int src_bi = ChooseCopyEntrantIndex(state, entry.controller_index,
                                                  entry.enchant_target, def);
        if (src_bi >= 0)
        {
            perm.card          = state.battlefield[src_bi].card;
            perm.card.PreservePhysicalIdentityFrom(entry.source);
            if (def.params.enter_as_copy_of_creature)
            { perm.card.m_subtypes.push_back("Illusion"); }
            // Display provenance: the board now shows the COPIED card's name, so record the
            // printed one (viewer "printed" badge) and narrate the swap in the play history --
            // sink-guarded, so search/autonomous play is byte-identical. Lockstep: apply_one.
            perm.copy_printed_name = def.card.m_name;
            EmitPlayEvent(state.turn_number, "copy",
                          "\xF0\x9F\xAA\x9E " + def.card.m_name.str() + " enters as a copy of "
                          + perm.card.m_name.str());
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(perm.card);
            if (cd) { edef = cd; }
        }
    }
    if (!def.params.kicked_base_name.empty())
    {
        if (def.params.kicked_etb_target_land_island)
        { perm.islandize_target = SelectIslandLandTarget(state, entry.enchant_target); }
        perm.card = UnkickedSpellCard(def, perm.card);
        // Cragplate Baloth: "If this creature was kicked, it enters with four +1/+1 counters on it" -- an AS-ENTERS
        // replacement (CR 614.1c), so it sits in this pre-push window (the watchers see a 10/10), through
        // PutPlusCounters (doubler-aware). Lockstep twin: TurnSolver's apply_one creature-enter branch.
        if (def.params.kicked_enters_with_plus_counters > 0)
        { PutPlusCounters(state, perm, def.params.kicked_enters_with_plus_counters); }
    }
    // Fire Diamond: "This artifact enters tapped." enters_tapped was previously honored only on the
    // land-drop path, so a CAST permanent carrying it entered untapped and was tappable for mana
    // the same turn. Lands are played, not cast, so they never reach here -- no double-apply.
    // Lockstep with TurnSolver's rollout non-creature enter branch.
    if (edef->params.enters_tapped) { perm.tapped = true; }
    // Planeswalker: enters with its starting loyalty (dedicated int + a display-mirror counter
    // the existing viewer badge code picks up), DOUBLED per Doubling Season (PutEntryLoyalty: an
    // as-enters put, Scryfall ruling 2024-11-08). Mirrors the rollout's non-creature enter branch.
    if (edef->params.loyalty_start > 0) { PutEntryLoyalty(state, perm, *edef); }
    // FADING (CR 702.32, Saproling Burst): an ENTERS-WITH replacement, so it sits in this pre-push
    // window beside loyalty_start, and it goes through PutFadeCounters so Doubling Season doubles
    // it -- the same CR 121.6 / 614.1c rule devour relies on two clauses below. Lockstep with
    // TurnSolver's rollout enter branch.
    if (edef->params.fading_counters > 0)
    { PutFadeCounters(state, perm, edef->params.fading_counters); }
    // DEVOUR (CR 702.81, Mycoloth): an AS-ENTERS replacement, so it belongs in this pre-push window
    // beside loyalty_start and NOT in FireOwnEtbTriggers below -- the fodder must be gone and the
    // counters must be on before the watchers see the body. The victims' death triggers are held
    // back and fired after the enter cascade (see FireDeferredDevourDeaths below). The counters go
    // through PutPlusCounters, so Doubling Season doubles them (CR 121.6/614.1c -- counters a
    // permanent ENTERS WITH are doubled, the planeswalker double-loyalty ruling). Lockstep with
    // TurnSolver's apply_one creature-enter branch.
    // WALKING BALLISTA: "This creature enters with X +1/+1 counters on it" -- an AS-ENTERS replacement
    // (CR 614.1c) reading the X of THIS cast (CR 107.3m), in the same pre-push window as devour, through
    // PutPlusCounters (a put, CR 122.6). The stack entry records a positive chosen_x only, so X = 0
    // enters as the printed 0/0 (FireEtbWatchers records it doomed). Lockstep twin: apply_one.
    // Neverwinter Hydra rolls X d6 instead (EntersWithXCounterCount -- the one shared count).
    if (edef->params.enters_with_x_plus_counters && entry.chosen_x.value_or(0) > 0)
    { PutPlusCounters(state, perm, EntersWithXCounterCount(state, entry.controller_index, *edef, *entry.chosen_x)); }
    // MULTIKICKER (Joraga Warcaller, CR 702.33c): "enters with a +1/+1 counter on it for each time it was
    // kicked" -- the as-enters replacement off the "(Kicked xK)" face's kick_times (the printed card's
    // multikick_enter_counters names the payload). Lockstep twin: apply_one.
    if (def.params.kick_times > 0 && def.params.multikick_enter_counters)
    { PutPlusCounters(state, perm, def.params.kick_times); }
    std::vector<DevourDeath> devoured;
    if (edef->params.devour > 0 && entry.devour_count.value_or(0) > 0)
    {
        // Name passed through so the human's per-victim board prompt says WHICH devourer is eating
        // (a board can hold two Mycoloths). Inert in search/rollout -- the chooser is nulled there.
        const int ctrs = ApplyDevourAsEnters(state, entry.controller_index, edef->params,
                                             entry.devour_count.value_or(0), devoured,
                                             perm.card.m_name.str());
        PutPlusCounters(state, perm, ctrs);
    }
    const int entered_number = perm.card.m_number;
    state.battlefield.push_back(perm);

    // Dragonstorm kill-engine (executor side): a Dragon entering fires the shared cascade --
    // Scourge's ETB ping + Lathliss's 5/5 token. No-op for every non-Dragon permanent (early
    // subtype return) so all other decks are byte-identical. Mirrors the rollout's creature-enter
    // site in TurnSolver::ApplyPlanDirect (lockstep).
    {
        // Galvanic Alchemist's SEARCHED soulbond partner (the cast's chosen_x pin) -- lockstep with
        // TurnSolver's apply_one. 0 = no pin for every other card.
        SoulbondPartnerPinScope _spp(SoulbondPinForCast(edef->params, entry.chosen_x.value_or(0)));
        // Sin's searched harvest subset (StackEntry::tutor_target "@H..."), read ONLY by this entry -- lockstep
        // with TurnSolver's apply_one. Null for every other card.
        CounterHarvestPinScope _chp(perm.card.m_number,
                                    edef->params.as_enters_harvest_counters > 0 ? &entry.tutor_target : nullptr);
        FireEtbWatchers(state, entry.controller_index, static_cast<int>(state.battlefield.size()) - 1);
    }
    // WILD PAIR (Wild Pair B3): its cast-from-hand enter trigger, after the other enter watchers and before this
    // entrant's own ETB (the proven order fold; SpellEffects.h ResolveWildPairTriggers). Lockstep twin: apply_one's
    // creature and noncreature enter branches. One bit test for every deck without Wild Pair.
    ResolveWildPairTriggers(state, entry.controller_index, entered_number, SpellCastFromHand(entry));
    // Goblins tribal ETB cascade (self-tokens / ETB burn / Matron tutor / Muxus reveal). No-op for
    // every non-Goblin permanent (early param return). entry.tutor_target carries a search/human
    // Goblin Matron fetch target (empty -> the provider's pick).
    // CHAMPION (CardParams::champion_subtype): the searched exile pick rides Action::enchant_target ->
    // StackEntry::enchant_target into ResolveChampionEtb (lockstep twin: apply_one). 0 for every other card.
    const ChampionPinScope _champ(entry.source.m_number,
                                  edef->params.champion_subtype.empty() ? 0 : entry.enchant_target);
    // Enter watchers can append tokens (Scurry Oak's evolve is one example), so back() may
    // now name a token rather than the spell that entered. Resolve this card's own ETB on
    // its instance, in lockstep with the rollout path.
    for (int slot = 0; slot < static_cast<int>(state.battlefield.size()); ++slot)
    {
        if (state.battlefield[slot].card.m_number == entered_number)
        {
            FireOwnEtbTriggers(state, entry.controller_index, slot,
                               entry.tutor_target, entry.chosen_x.value_or(-1));
            break;
        }
    }
    // TOURACH, DREAD CANTOR: "When Tourach enters, if it was kicked, target opponent discards two cards at random."
    // Read on the "(Kicked)" face only (kicked_base_name set), after the entrant's own ETB triggers -- it is on the
    // battlefield, so its own discard watcher counts both cards. "Target opponent" = players[1], the head every
    // opponent-zone effect addresses (forced with one head). Lockstep twin: TurnSolver's apply_one.
    if (!def.params.kicked_base_name.empty() && def.params.kicked_etb_opponent_discards_random > 0)
    {
        OpponentDiscards(state, 1, def.params.kicked_etb_opponent_discards_random, ForcedDiscardMode::Random,
                         def.params.kicked_base_name);
    }
    // Devoured creatures' death triggers, per CR: the sacrifices happen as part of the enter, but
    // their triggers wait and resolve once the devouring creature is on the battlefield -- so
    // Tukatongue Thallid's replacement Saproling arrives too late to be devoured itself. No-op for
    // every non-devour cast. Lockstep with TurnSolver's apply_one.
    FireDeferredDevourDeaths(state, entry.controller_index, devoured);
    // SQUAD (Galadhrim Brigade): the entrant's "create that many token copies" trigger. Lockstep twin: apply_one.
    ResolveSquadCopies(state, entry.controller_index, entry.source.m_number, def);

    // EVOKE (Reveillark, CR 702.75): the evoke-cost cast self-sacrifices once its enter cascade
    // has fired -- through the SHARED cascade, so the LTB (return two power<=2 creatures) fires
    // exactly as on any other leave. Re-find by m_number: the cascade above may have moved the
    // vector. Lockstep twin: apply_one's creature-enter branch. Inert (flag false) elsewhere.
    // MORPH (StackEntry::face_up_on_resolve, Action::face_down == 2): the face-down cast is turned face
    // up as its enter cascade completes (cost paid in the cast's bill); entry.tutor_target pins Den
    // Protector's regrowth. Lockstep twin: apply_one's creature-enter branch.
    if (entry.face_up_on_resolve)
    {
        for (int bi = static_cast<int>(state.battlefield.size()) - 1; bi >= 0; --bi)
        {
            if (state.battlefield[bi].card.m_number == entry.source.m_number
                && state.battlefield[bi].controller_index == entry.controller_index)
            {
                const FaceUpRegrowPinScope _fu_pin(entry.tutor_target.empty() ? nullptr : &entry.tutor_target);
                TurnFaceDownPermanentUp(state, entry.controller_index, bi);
                break;
            }
        }
    }
    if (entry.evoke)
    {
        for (int bi = static_cast<int>(state.battlefield.size()) - 1; bi >= 0; --bi)
        {
            if (state.battlefield[bi].card.m_number == entry.source.m_number
                && state.battlefield[bi].controller_index == entry.controller_index)
            {
                EmitPlayEvent(state.turn_number, "trigger",
                              "\xF0\x9F\x95\xAF\xEF\xB8\x8F " + perm.card.m_name.str()
                              + " evoked -- sacrificed on entry");
                SacrificePermanentAt(state, entry.controller_index, bi);
                break;
            }
        }
    }
}

void EffectHandler::MoveToGraveyard(GameState& state, const StackEntry& entry)
{
    // A demonstrate COPY was never a card: it ceases to exist on resolution (CR 707.10),
    // leaving nothing in any zone.
    if (entry.is_copy) { return; }
    if (entry.cast_with_flashback)
    { state.exile.push_back(entry.source); return; }
    // CIPHER (CR 702.99a): exiled encoded on a creature instead. LOCKSTEP with apply_one's zone move.
    if (const CardDefinition* cd = CardDatabase::Instance().LookupCached(entry.source);
        cd != nullptr && cd->params.cipher && EncodeCipherCard(state, entry.controller_index, *cd, entry.source))
    { return; }
    // "Exile Living Wish": a self-exiling spell goes to EXILE instead. LOCKSTEP with the rollout's
    // instant/sorcery line in TurnSolver's apply_one. See CardParams::exiles_self_on_resolve for
    // why this is implemented rather than bracket-noted as inert.
    const CardDefinition* d = CardDatabase::Instance().LookupCached(entry.source);
    // ADVENTURE (CR 715): an adventure spell is exiled "on an adventure" rather than put into the
    // graveyard, and the creature half stays castable from there. entry.source is the ADVENTURE
    // face (the cast swapped the def in) carrying the physical card's m_number, so the parent
    // creature is staged under that same per-copy ID -- an adventure is one card, not two. LOCKSTEP
    // with the rollout's instant/sorcery line in TurnSolver's apply_one.
    if (d != nullptr
        && StageAdventureParent(state, entry.controller_index, *d, entry.source.m_number, &entry.source))
    { return; }
    // "Exile Living Wish": a self-exiling spell goes to EXILE instead.
    if (d != nullptr && d->params.exiles_self_on_resolve)
    { state.exile.push_back(entry.source); return; }
    if (d != nullptr && (IsWalkBuyback(*d, entry.tutor_target)
                      || IsManaBuyback(*d, entry.tutor_target)))
    {
        EnterCardOwnersHand(state, entry.controller_index, entry.source, HandEntryReason::Recur);
        return;
    }
    // Green Sun's Zenith: "Shuffle Green Sun's Zenith into its owner's library." LOCKSTEP with the
    // rollout's instant/sorcery line in TurnSolver's apply_one.
    if (d != nullptr && d->params.shuffles_self_into_library_on_resolve)
    { ShuffleSelfIntoLibrary(state, entry.controller_index, entry.source); return; }
    if (MaybeReplaceGraveyardWithLibraryShuffle(state, entry.controller_index, entry.source))
    { return; }
    // REBOUND (Consuming Vapors; CR 702.88a): cast from HAND, it is exiled as it resolves and cast again at the next
    // upkeep (ExileForRebound). LOCKSTEP with the rollout's instant/sorcery line in TurnSolver's apply_one.
    if (d != nullptr && d->params.rebound && entry.cast_from_hand && !entry.cast_with_flashback)
    {
        ExileForRebound(state, entry.controller_index, entry.source);
        return;
    }
    // KICKER (CR 702.33): entry.source is the "(Kicked)" face the cast swapped in, but the card that
    // goes to the graveyard is the printed spell card (CR 608.2m). LOCKSTEP with the rollout's
    // instant/sorcery line in TurnSolver's apply_one. Identity for every non-kicked resolution.
    EnterCardOwnersGraveyard(state, entry.controller_index,
        d != nullptr ? UnkickedSpellCard(*d, entry.source) : entry.source);
}

// ---- Public dispatch ----

bool EffectHandler::Resolve(GameState& state, const StackEntry& entry, const CardDefinition& def)
{
    // Ilharg's death "may" (StackEntry::dies_tuck, Boars I5b item 3): a legend-rule loser this resolution makes
    // reads the cast's searched pin. 0 arms nothing. Rollout twin: apply_one's scope over the inline resolution.
    DiesTuckPinScope _dies_tuck(state, entry.dies_tuck);
    // The CR 704.5j keep (StackEntry::legend_keep, Boars I5b item 4): which copy this resolution's legend rule keeps.
    LegendKeepPinScope _legend_keep(entry.legend_keep, def.card.m_name.str());
    // Own-death decks may pay their last life to activate a mana source. The
    // game ends at the priority boundary, before the paid spell/trigger resolves.
    if (SelfHasLostUnderModel(state)) { return false; }
    // THE EXECUTOR'S SPELL-RESOLUTION FLUSH for the Niv draw/damage loop (SpellEffects.h, "NIV-MIZZET
    // DRAW/DAMAGE LOOP"): every draw this resolution made pings once it has FINISHED (CR 603.3) --
    // after Brainstorm's put-back, Ponder's reorder. Rollout twin: apply_one's flush. One bool test
    // for every deck without the loop.
    DrawTriggerFlushScope _dtf(state);
    // Real-stack trigger entries (cascade / Breaching Dragonstorm ETB / demonstrate) dispatch
    // to their own resolvers -- they are abilities, not the spell itself, so none of the
    // spell machinery below (legend rule, graveyard placement inside ResolveImpl) applies.
    if (entry.type == StackEntry::EntryType::Triggered
        && entry.trigger_kind != StackEntry::TriggerKind::None)
    {
        return ResolveTriggered(state, entry, def);
    }

    if (entry.type == StackEntry::EntryType::Activated)
    {
        if (entry.activation_kind == StackEntry::ActivationKind::UntapLand)
        {
            ResolveLiteralUntapLand(state, entry.controller_index, def, entry.activation_target_number);
            return true; // the source need not remain on the battlefield
        }
        if (entry.activation_kind == StackEntry::ActivationKind::LandSearch)
        {
            if (entry.activation_search_pin == -1) { return false; } // no implicit searched choice
            const LandEntryPinScope entry_pin(entry.activation_entry_pin);
            const LandSearchShockChoiceScope shock(entry.activation_shock_choice);
            const LandEntryNoFloatScope no_float;
            PerformLandSearch(state, entry.controller_index, LandSearchSpecOf(def.params),
                              entry.source.m_name.str(), entry.activation_search_pin, nullptr, nullptr,
                              entry.activation_search_pin == -2);
            return true;
        }
        return false;
    }

    const bool ok = ResolveImpl(state, entry, def);
    // Legend rule (CR 704.5j) is a STATE-BASED ACTION: it is checked the moment the duplicate is on
    // the battlefield, NOT deferred. The executor used to enforce it only for Vial-deployed
    // creatures (AIEngine) and at the start of combat (GameEngine::CombatPhase), so a legendary CAST
    // from hand sat beside its twin for the whole main phase -- and anything that counts permanents
    // or triggers off them saw two. The rollout (TurnSolver::ApplyPlanDirect) always enforced it on
    // entry, so this was a rollout/executor DIVERGENCE, not just a rules gap.
    //
    // The pre-fix window ran from the duplicate ENTERING to the next begin-combat step -- those were
    // the only two executor sweep sites. For a duplicate entering in the second main that spans the
    // opponent's turn AND the whole of the next main phase. It could never ATTACK (the sweep precedes
    // DeclareAttackers), which is the one outcome the old placement did prevent; everything else --
    // static abilities, on-enter and on-cast triggers, anything counting permanents -- saw two.
    //
    // Measured on Auras seed 4227 gi223 (per-phase battlefield, pre-fix binary): a second
    // Light-Paws, Emperor's Voice cast on T3 left BOTH copies (#38, #39) on the board for the rest
    // of that main phase, and combat swept it back to one. Spirit Link therefore resolved with two
    // Light-Paws out and its Aura-tutor trigger fired TWICE, fetching an extra Aura and shuffling
    // the library an extra time; the realised draws then stopped matching the line the search had
    // proved (predicted win T4, realised T5 -- now T4). The same window let two Hinata,
    // Dawn-Crowned double-count a static cost discount, so the executor cast a Reality Spasm it
    // could not afford.
    //
    // NOTE if a legend-rule-off effect is ever added (Mirror Gallery), or a name-changing legend
    // (Sakashima): no such card exists in cards.json today, so enforcement is unconditional here.
    // Adding one means gating EVERY EnforceLegendRule site, not just this one.
    //
    // Placed AFTER the dispatch so it runs after the permanent has entered and its ETB effects have
    // resolved (dig, enter-watcher cascade), which is exactly the rollout's ordering -- and after, not
    // before, so an ETB dig's `battlefield.back()` self-pointer is never invalidated underneath it.
    // No-op for every deck with no legendary permanent.
    if (def.card.HasSupertype(Supertype::Legendary)
        // ...or a WORLD permanent (Concordant Crossroads, CR 704.5m: run by EnforceLegendRule's world pass)
        || def.card.HasSupertype(Supertype::World)
        // ...or the spell may have ENTERED as a legendary (Sakashima's Protege copying
        // Maelstrom Wanderer): the entering card is the copy's, not def's, so gate on the
        // param too. EnforceLegendRule is a no-op without a duplicate.
        || def.params.enter_as_copy_of_entrant || def.params.enter_as_copy_of_creature)
    {
        EnforceLegendRule(state, entry.controller_index);
    }

    // Drain pending enter triggers (Breaching Dragonstorm's exile-until-nonland) recorded by
    // FireOwnEtbTriggers during this resolution, as Triggered stack entries -- LIFO, so they
    // resolve next, after the permanent has entered and the legend rule has run (the trigger
    // fires even if the permanent itself was legend-ruled away, CR 603.3). Reversed push so
    // multiple simultaneous triggers resolve in the order they fired.
    if (!g_pending_etb_free_casts.empty())
    {
        std::vector<PendingEtbFreeCast> pend;
        pend.swap(g_pending_etb_free_casts);
        for (auto it = pend.rbegin(); it != pend.rend(); ++it)
        {
            StackEntry te;
            te.type             = StackEntry::EntryType::Triggered;
            te.trigger_kind     = StackEntry::TriggerKind::EtbExileFreeCast;
            te.source           = it->source;
            te.controller_index = it->controller;
            state.stack.push_back(std::move(te));
        }
    }
    // Self-bounce drain (Breaching Dragonstorm clause 2): a watched-subtype permanent entered
    // during this resolution (cast, put, token or copy -- FireEtbWatchers records them all).
    // Safe here: the resolution is complete, no saved battlefield indices are live. Rollout
    // twin: apply_one's DrainPendingSelfBounces calls. No-op (empty check) for every deck
    // without the param.
    DrainPendingSelfBounces(state);
    // ...and Brinelin's enter bounce (Sea Creatures I4): after the legend rule above (CR 704.3 / 603.3), where the
    // rollout drains it too (apply_one, right after its EnforceLegendRule). Empty check for every other deck.
    DrainPendingEtbBounces(state);
    // ...and a Walking Ballista that entered at 0 toughness (X = 0) dies now (CR 704.5f), its enter
    // watchers having already fired. Rollout twin: apply_one's DrainPendingZeroToughness calls.
    DrainPendingZeroToughness(state);
    // ...and any look-top trigger (Risen Reef) a WATCHER-ONLY entry recorded (a token / conjure made by
    // this resolution -- every full enter already drained at its own FireOwnEtbTriggers exit). Same
    // safety argument. Rollout twin: apply_one's drains. One empty() test without a look-top watcher.
    DrainPendingLookTop(state);
    // ...and a Saga that entered during this resolution takes its first lore counter here, firing
    // chapter I (CR 714.2a). Same safety argument: the resolution is complete, so chapter I may
    // append the creature it free-casts. Rollout twin: apply_one's DrainPendingSagaEnters calls.
    DrainPendingSagaEnters(state);
    // ...and the state-based-action deaths a DeferSpellDeaths resolution owes (Firestorm / Collective Defiance killing
    // our creatures: they land on top of the spell, in the searched order). Rollout twin: apply_one's instant/sorcery
    // zone move. One bool test otherwise.
    FlushDeferredSpellDeaths(state);
    // ...and Drop of Honey's no-creature state trigger: this resolution may have entered the enchantment onto an empty
    // board or killed the last creature. Rollout twins: apply_one's drains. One bool test without the card.
    DropOfHoneyStateCheck(state);
    return ok;
}

bool EffectHandler::ResolveImpl(GameState& state, const StackEntry& entry, const CardDefinition& def)
{
    // Execution-trace: this card's effect is about to run -> record it as touched (no-op when off).
    rollout_touch::Record(entry.source.m_name.str());
    switch (def.tmpl)
    {
        case CardTemplate::BasicLand:
        {
            // Lands do not use the stack (CR 305.1) — should not appear here.
            // If they do, enter the battlefield gracefully.
            EnterBattlefield(state, entry, def);
            return true;
        }

        case CardTemplate::VanillaCreature:
        {
            ResolveVanillaCreature(state, entry, def);
            return true;
        }

        case CardTemplate::ManaDork:
        {
            ResolveManaDork(state, entry, def);
            return true;
        }

        case CardTemplate::DirectDamage:
        {
            if (def.params.fiery_gambit)
            {
                // Krark's copy may have killed the creature targeted by the
                // original. Resolve by physical identity, not a shifted index;
                // an all-illegal-target spell does not flip or grant riders.
                int target_index = -1;
                for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
                {
                    const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
                    if (p.card.m_number == entry.enchant_target && p.card.IsCreature()
                        && SpellCanTargetPermanent(state, entry.controller_index, p))
                    { target_index = i; break; }
                }
                if (target_index < 0) { MoveToGraveyard(state, entry); return true; }
                StackEntry resolved = entry;
                resolved.targets.front().permanent_index = target_index;
                const int wins = ResolveFieryGambitFlips(
                    state, entry.controller_index, entry.source, entry.chosen_x.value_or(3));
                CardDefinition hit = def;
                hit.params.damage = wins >= 1 ? 3 : 0;
                ResolveDirectDamage(state, resolved, hit);
                ResolveFieryGambitRiders(state, entry.controller_index, wins);
            }
            else { ResolveDirectDamage(state, entry, def); }
            return true;
        }

        case CardTemplate::CounterSpell:
        {
            ResolveCounterSpell(state, entry, def);
            return true;
        }

        case CardTemplate::Removal:
        {
            ResolveRemoval(state, entry, def);
            return true;
        }

        case CardTemplate::DrawSpell:
        {
            ResolveDrawSpell(state, entry, def);
            return true;
        }

        case CardTemplate::DrawX:
        {
            ResolveDrawX(state, entry, def);
            return true;
        }

        case CardTemplate::PumpSpell:
        {
            ResolvePumpSpell(state, entry, def);
            return true;
        }

        case CardTemplate::LordEffect:
        {
            // Lord effects are static, not triggered — handled by the layer system.
            // The permanent still enters the battlefield.
            EnterBattlefield(state, entry, def);
            return true;
        }

        case CardTemplate::Haste:
        {
            EnterBattlefield(state, entry, def);
            return true;
        }

        case CardTemplate::DrawUntilNonland:
        {
            ResolveDrawUntilNonland(state, entry, def);
            return true;
        }

        default:
        {
            // Unknown or Tier 3 custom card — no built-in effect.
            // Move non-permanents to graveyard; permanents enter the battlefield.
            if (def.card.IsCreature() || def.card.HasType(CardType::Enchantment)
                || def.card.HasType(CardType::Artifact) || def.card.IsLand()
                || def.card.HasType(CardType::Planeswalker))
            {
                // An Aura whose chosen target is now illegal does not enter;
                // neither its own ETB nor Light-Paws can trigger (CR 608.2b).
                if (def.params.is_aura && !def.params.aura_is_bestow_face && !AuraSpellCastLegal(state,entry.controller_index,def,entry.enchant_target))
                { MoveToGraveyard(state,entry); return true; }
                EnterBattlefield(state, entry, def);
                // Aura (Bogles): attach to the searched creature (enchant_target), then fire
                // Light-Paws' tutor-attach. Set aura_attached_to on the JUST-entered permanent
                // (battlefield.back()) BEFORE PerformLightPawsAttach push_backs the fetched aura.
                // Lockstep with the rollout's apply_one enchantment-enter branch.
                if (def.params.is_aura && !state.battlefield.empty())
                {
                    state.battlefield.back().aura_attached_to =
                        ResolveEnchantTarget(state, entry.controller_index, entry.enchant_target,
                                             def.params.is_land_aura,
                                             static_cast<int>(state.battlefield.size()) - 1,
                                             &def.params, &def);
                    // Colossification's ETB tap, right after the attach (see ResolveAuraEnterTapHost
                    // for why it is not in FireOwnEtbTriggers). Main-phase cast -> respond window.
                    ResolveAuraEnterTapHost(state, static_cast<int>(state.battlefield.size()) - 1,
                                            /*respond_window=*/true);
                    PerformLightPawsAttach(state, entry.controller_index,
                                           def.card.m_mana_cost.ManaValue(), "EXEC");
                }
                // "Enchant player" Aura (Curses): attach to the searched player (entry.player_target), or ask the
                // human (ResolveCurseEnchantedPlayer). Found by the stack object's m_number, not back(): the enter
                // cascade may push permanents. Lockstep with the rollout's apply_one noncreature-permanent branch.
                if (def.params.enchant_player)
                {
                    for (int bi = static_cast<int>(state.battlefield.size()) - 1; bi >= 0; --bi)
                    {
                        if (state.battlefield[bi].card.m_number == entry.source.m_number
                            && state.battlefield[bi].controller_index == entry.controller_index)
                        { AttachCurseOnEnter(state, bi, def, entry.controller_index, entry.player_target); break; }
                    }
                }
                // ETB "each opponent gains N life" (Aria of Flame) -> reversed to damage by
                // a Tainted Remedy / Plague Drone via OpponentGainsLife. Once per head (2HG =
                // x2 on the shared pool -- and x2 Remedy damage).
                if (def.params.etb_opponent_lifegain > 0)
                {
                    OpponentGainsLife(state, entry.controller_index,
                                      def.params.etb_opponent_lifegain
                                          * gamesetup::OpponentHeads());
                }
            }
            else
            {
                // Non-permanent custom spell: tutor / destroy-all-enchantments / cascade,
                // then graveyard.
                if (def.params.bounce_target_permanent && !entry.targets.empty())
                {
                    int live_target = -1;
                    for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
                    {
                        if (state.battlefield[bi].card.m_number == entry.enchant_target
                            && SpellCanTargetPermanent(state, entry.controller_index,
                                                       state.battlefield[bi]))
                        { live_target = bi; break; }
                    }
                    if (live_target >= 0)
                    {
                        ReturnPermanentToOwnersHand(state, live_target, def.card.m_name.str());
                        SweepOrphanedAuras(state);
                    }
                    else
                    {
                        // The only target has become illegal. The spell fails to resolve, so
                        // paying buyback does not return it to hand (CR 608.2b / 702.27a).
                        state.players[entry.controller_index].graveyard.push_back(entry.source);
                        return true;
                    }
                }
                if (def.params.surgical_extraction)
                { ResolveSurgicalExtraction(state, entry.controller_index, entry.tutor_target); }
                if (entry.awaken && AwakenLandTargetIndex(state, entry.controller_index,
                                                         entry.enchant_target) < 0)
                {
                    // The awaken cast has one target. If it is illegal, the whole spell
                    // fails to resolve: no extra turn and no self-exile (CR 608.2b).
                    EnterCardOwnersGraveyard(state, entry.controller_index, entry.source);
                    return true;
                }
                if (entry.awaken)
                { ResolveAwakenLand(state, entry.controller_index, entry.enchant_target,
                                    def.params.awaken_counters); }
                if (def.params.expropriate_vote)
                { ResolveExpropriate(state, entry.controller_index,
                                     entry.chosen_x.value_or(0) != 0, entry.enchant_target); }
                if (def.params.boros_charm_modal)
                {
                    ApplyBorosCharm(state, entry.controller_index,
                                    entry.chosen_x.value_or(1), entry.enchant_target);
                }
                // Collective Defiance (Recursion I3): lockstep with apply_one. An unpinned cast (no mask) takes the
                // 3-to-the-opponent mode (the playout policy beyond the horizon; every searched cast carries its mask).
                if (def.params.collective_defiance_modal)
                {
                    castdiscard::ApplyCollectiveDefiance(state, entry.controller_index, def,
                                                         entry.chosen_x.value_or(4), entry.enchant_target, entry.tutor_target);
                }
                // Dimir Machinations (Blood Sun step 5): the look on the TARGET's library (lockstep with apply_one).
                if (def.params.look_top_target_player_exile_reorder > 0)
                {
                    int who = entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index;
                    for (const Target& t : entry.targets)
                    { if (t.type == Target::Type::Player) { who = t.player_index; break; } }
                    LookTopExileReorder(state, who, def.params.look_top_target_player_exile_reorder,
                                        def.card.m_name.str());
                }
                // Hymn to Tourach / Thoughtseize (Black Drain): the discard on the TARGET player (lockstep with
                // apply_one). The target is the cast's (AIEngine::CastSpellFromHand: the searched player_target or the
                // human's click); our own nonland pick is the searched tutor_target pin.
                if (IsDiscardTargetPlayerSpell(def.params))
                {
                    int who = entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index;
                    for (const Target& t : entry.targets)
                    { if (t.type == Target::Type::Player) { who = t.player_index; break; } }
                    ResolveDiscardTargetPlayerSpell(state, entry.controller_index, def, who, entry.tutor_target);
                }
                // Consuming Vapors (Black Drain): the edict on the TARGET player with the cast's own victim pin
                // (entry.enchant_target), through the shared resolver (lockstep with apply_one).
                if (def.params.cast_target_player_sacrifices_creature)
                {
                    int who = entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index;
                    for (const Target& t : entry.targets)
                    { if (t.type == Target::Type::Player) { who = t.player_index; break; } }
                    ResolveTargetPlayerSacrificeCreature(state, entry.controller_index, who, entry.enchant_target, def);
                }
                // Donate (Donate cluster): the cast's permanent pin (entry.enchant_target) to the TARGET player, through
                // the shared resolver (lockstep with apply_one).
                if (def.params.donate_own_permanent)
                {
                    int who = entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index;
                    for (const Target& t : entry.targets)
                    { if (t.type == Target::Type::Player) { who = t.player_index; break; } }
                    ResolveDonate(state, entry.controller_index, who, entry.enchant_target, def);
                }
                // Innocent Blood (Donate cluster): our searched victim rides entry.chosen_x (lockstep with apply_one).
                if (def.params.spell_each_player_sacrifice_creature)
                {
                    ResolveEachPlayerSacrificeCreatureEtb(state, entry.controller_index, /*entering_number=*/0,
                                                          entry.chosen_x.value_or(0), "Innocent Blood");
                }
                if (def.params.spell_mill_opponent > 0 || def.params.spell_exile_opponent_until_mv > 0)
                {
                    int mill_target = 1;
                    if (def.params.spell_mill_target_player)
                    {
                        mill_target = entry.player_target;
                        for (const Target& t : entry.targets)
                        { if (t.type == Target::Type::Player) { mill_target = t.player_index == entry.controller_index ? 0 : 1; break; } }
                    }
                    ResolveOpponentLibrarySpell(state, def.params.spell_mill_opponent,
                                                def.params.spell_exile_opponent_until_mv,
                                                entry.controller_index, def.params.spell_mill_target_player,
                                                mill_target, &def);
                }
                // "Create N tokens" as the spell's resolution (Fungus Frolic). Lockstep twin of
                // the rollout's apply_one ApplyCastCreatesTokens call.
                ApplyCastCreatesTokens(state, entry.controller_index, def);
                // "You gain N life" as an untargeted spell's resolution (Feed the Clan), with the
                // ferocious upgrade decided off the board AS IT RESOLVES. Lockstep twin of the
                // rollout's apply_one ApplyCastLifegain call -- same function, both worlds.
                ApplyCastLifegain(state, entry.controller_index, def, entry.player_target);
                // LAND SEARCH (Rampant Growth, Search for Tomorrow, Cultivate; core/LandSearch.h).
                // Lockstep twin of the rollout's apply_one call: same helper, same pin consumer
                // (the executor installs Plan::land_search_pins around the plan it is executing).
                // BURIED ALIVE (castdiscard::ResolveEntomb; lockstep with apply_one): the cast's package, the viewer
                // re-picks on the multi-pick when it has not chosen at resolution already.
                if (def.params.search_creatures_to_graveyard > 0)
                {
                    castdiscard::ResolveEntomb(state, entry.controller_index, def, entry.tutor_target,
                                               !entry.tutor_resolution_selected);
                }
                if (def.params.land_search_on_resolve && def.params.land_search_count > 0)
                {
                    // ...and the land-put credit the cast was enumerated with (StackEntry::
                    // land_put_credit; empty = unrestricted), the rollout twin's same pool.
                    const LibrarySearchCastScope _library_casts(entry.library_casts);
                    PerformLandSearch(state, entry.controller_index, LandSearchSpecOf(def.params),
                                      def.card.m_name.str(), ConsumeScriptedLandSearchPin(), nullptr,
                                      entry.land_put_credit.Total() > 0 ? &entry.land_put_credit
                                                                        : nullptr);
                }
                if (IsLibraryTutor(def.params))
                {
                    // Fetch the searched target carried on the stack entry (empty -> the
                    // heuristic's top pick), matching the rollout's ApplyPlanDirect.
                    // human_repick: this IS a cast resolving, so a human at the viewer re-picks
                    // here off the live zone with the plan's baked target as the default (one frame
                    // per cast instance, in cast order). Inert without a chooser installed.
                    // Diabolic Revelation (tutor_up_to_x): the cast's whole package, ONE shuffle (lockstep with
                    // apply_one; Blood Sun step 6). Param-gated: every other tutor is PerformTutor, unchanged.
                    // Increasing Ambition cast from the graveyard (tutor_count_from_graveyard; the executor's
                    // graveyard cast is the flashback cast, StackEntry::cast_with_flashback): the two-card package
                    // instead, lockstep with apply_one. Param-gated.
                    if (def.params.tutor_count_from_graveyard > 0 && entry.cast_with_flashback)
                    {
                        PerformTutorCountFromGraveyard(state, entry.controller_index, def, entry.tutor_target);
                    }
                    else if (def.params.tutor_top_count > 1)
                    { PerformOrderedTutorToTop(state, entry.controller_index, def, entry.tutor_target,
                                               !entry.tutor_resolution_selected); }
                    else if (def.params.tutor_up_to_x)
                    {
                        PerformTutorPackageToHand(state, entry.controller_index, def, entry.chosen_x.value_or(0),
                                                  entry.tutor_target);
                    }
                    else
                    PerformTutor(state, entry.controller_index, def.params, entry.tutor_target,
                                 def.card.m_name, /*human_repick=*/!entry.tutor_resolution_selected);
                    // Grim Tutor's "You lose 3 life" (Blood Sun step 5; lockstep with apply_one). Param-gated.
                    ApplyLoseLifeOnResolve(state, entry.controller_index, def);
                }
                if (def.params.return_up_to_gy_lands > 0)
                { ReturnTargetedGraveyardLands(state, entry.controller_index, entry.tutor_target,
                                               def.params.return_up_to_gy_lands); }
                // Crop Rotation: search a land card, put it onto the battlefield (the sacrifice-a-
                // land additional cost is handled by the shared sacrifice_land cast path). Target =
                // the searched tutor axis (entry.tutor_target). Lockstep with ApplyPlanDirect.
                if (def.params.tutor_land_to_battlefield)
                {
                    PerformLandTutorToBattlefield(state, entry.controller_index, def.params,
                                                  entry.tutor_target);
                }
                // Dragonstorm (Storm): put min(spells_cast_this_turn, Dragons-in-library) Dragons
                // onto the battlefield, each through the shared FireEtbWatchers cascade (Scourge ping
                // + Lathliss token), then shuffle. spells_cast_this_turn was incremented at THIS
                // spell's cast (CastSpellFromHand, before it went on the stack), so it already counts
                // Dragonstorm itself -> it equals (prior spells cast this turn) + 1 = storm copies +
                // the original = the number of Dragons to put. Lockstep with TurnSolver::apply_one.
                // Turntimber Symbiosis front: look at the top 7, put <= 1 creature from among
                // them onto the battlefield (+3 counters if mv <= 3), rest to the bottom.
                // entry.tutor_target = the searched/human pick ("TURNTIMBER_NONE" = put nothing).
                if (def.params.look_top_put_creature_count > 0)
                {
                    PerformLookTopPutCreature(state, entry.controller_index, def.params,
                                              entry.tutor_target, def.card.m_name.str());
                }
                // Genesis Wave: "Reveal the top X cards of your library. You may put any number of
                // permanent cards with mana value X or less from among them onto the battlefield.
                // Then put all cards revealed this way that weren't put onto the battlefield into
                // your graveyard." Lockstep with TurnSolver::apply_one -- ONE shared helper, so the
                // reveal, the put subset, the simultaneous enter cascades and the mill cannot drift.
                // value_or(-1) is safe ONLY because PerformGenesisWave clamps with std::max(0, x);
                // a chosen X of 0 reaches here as 0 because AIEngine's chosen_x gate lists this param.
                if (def.params.reveal_x_put_permanents)
                {
                    PerformGenesisWave(state, entry.controller_index, entry.chosen_x.value_or(-1),
                                       def.card.m_name.str());
                }
                if (def.params.replenish_enchantments)
                {
                    PerformReplenish(state, entry.controller_index, def.card.m_name.str());
                }
                // Unearth: "Return target creature card with mana value 3 or less from your
                // graveyard to the battlefield." Lockstep with TurnSolver::apply_one.
                if (def.params.reanimate_creature_max_mv > 0)
                {
                    PerformReanimateFromGraveyard(state, entry.controller_index,
                                                  def.params.reanimate_creature_max_mv,
                                                  def.card.m_name.str());
                }
                if (def.params.tooth_and_nail)
                {
                    ResolveToothAndNail(state, entry.controller_index,
                                        entry.chosen_x.value_or(0), entry.tutor_target);
                }
                if (def.params.finale_of_devastation)
                {
                    ResolveFinaleOfDevastation(state, entry.controller_index, def.params,
                                               entry.chosen_x.value_or(0), entry.tutor_target);
                }
                // Overwhelming Stampede: X read once at resolution, +X/+X to our creatures. Lockstep with
                // TurnSolver::apply_one (the same resolver).
                if (def.params.resolve_team_pump_greatest_power)
                {
                    ResolveTeamPumpGreatestPower(state, entry.controller_index, def.card.m_name.str());
                }
                if (def.params.tutor_to_battlefield_single)
                {
                    // Natural Order: search ONE matching (type + colour) creature and put it onto
                    // the battlefield. The additional-cost sacrifice was paid at cast time
                    // (CastSpellFromHand / ApplyPlan) -- costs precede resolution (CR 601.2h).
                    // entry.tutor_target carries the searched/human pick; empty -> the scripted
                    // tutor pin or the provider's front (inside PerformTutorToBattlefield).
                    std::vector<std::string> pref;
                    if (!entry.tutor_target.empty()) { pref.push_back(entry.tutor_target); }
                    PerformTutorToBattlefield(state, entry.controller_index, def.params,
                                              /*max_puts=*/1, pref, def.card.m_name.str(),
                                              /*require_mv=*/-1,
                                              def.params.tutor_mv_max_is_x
                                                  ? entry.chosen_x.value_or(-1) : -1);
                }
                else if (def.params.tutor_to_battlefield)
                {
                    // preferred = {} (empty): put in the provider's TutorCandidates order. Both this
                    // executor and the rollout (apply_one) pass empty, so they put the identical
                    // Dragons in the identical order (lockstep). The DragonstormProvider / viewer
                    // multi-pick (later steps) supply an explicit order via the `preferred` arg.
                    PerformTutorToBattlefield(state, entry.controller_index, def.params,
                                              state.spells_cast_this_turn, /*preferred=*/{},
                                              def.card.m_name.str());
                }
                // Apex of Power: "Exile the top seven cards of your library. Until end of turn, you may
                // cast spells from among them. If this spell was cast from your hand, add ten mana of any
                // one color." Exile impulse_exile cards as STAGED cards playable THIS turn (m_impulse_no_land
                // so their lands are non-playable); then, IFF cast from hand (not off another Apex's exile),
                // float impulse_float_amount of the searched colour. Staged into Player::staged_cards so the
                // AIEngine draw-breakpoint merges them into hand and re-solves to cast them (mirrors the
                // stages_cards DrawSpell). LOCKSTEP with TurnSolver::apply_one's impulse branch.
                if (def.params.impulse_exile > 0)
                {
                    Player& imp = state.players[entry.controller_index];
                    const int expiry = def.params.impulse_expiry_this_turn
                                     ? state.TurnSeq() : state.TurnSeq() + 1;
                    std::vector<Card> exiled = DrawTopAsImpulseStaged(
                        state, entry.controller_index, def.params.impulse_exile, expiry);
                    for (Card& ec : exiled)
                    {
                        StagedCard sc;
                        sc.card        = std::move(ec);
                        sc.expiry_turn = expiry;
                        imp.staged_cards.push_back(std::move(sc));
                    }
                    // "add ten mana of any one color" -- cast-from-hand only (withheld for Apex-off-Apex).
                    if (entry.cast_from_hand && def.params.impulse_float_amount > 0)
                    {
                        AddChosenColorFloat(state, entry.chosen_float_color,
                                            def.params.impulse_float_amount);
                    }
                }
                if (def.params.destroy_all_enchantments)
                {
                    DestroyAllEnchantments(state);
                }
                // Zada/Mirrorwing solo-target trick (Expedite / Fists of Flame / Ancestral Anger /
                // Gold Rush / Scale the Heights / Twinflame): shared resolver -- copy fan-out,
                // escalating payloads, strive extras -- in lockstep with the rollout's apply_one.
                // enchant_target carries the searched creature target (0 = up-to-one, untargeted);
                // soulfire_own_targets is reused as Twinflame's searched strive-extras count.
                if (IsSoloTargetTrick(def.params))
                {
                    // The cast's own searched scry (Action::scry_pin; Loran's Escape): the pin the search
                    // scored, consumed by the trick's ScryTop. Lockstep with apply_one's scope.
                    std::optional<ScriptedTopChoice> stc_pin;
                    if (entry.scry_pin >= 0) { stc_pin.emplace(entry.scry_pin); }
                    ResolveSoloTargetTrick(state, entry.controller_index, def,
                                           entry.enchant_target,
                                           entry.soulfire_own_targets.value_or(0),
                                           entry.chosen_x.value_or(0),
                                           entry.trick_redirect);
                }
                // Magnetic Theft ("Attach target Equipment to target creature"): the searched pair
                // (Equipment on entry.attach_equip_id, creature on entry.enchant_target) through the
                // SHARED resolver -- lockstep with the rollout's apply_one branch.
                if (def.params.attach_target_equipment)
                {
                    ResolveAttachTargetEquipment(state, entry.controller_index, def,
                                                 entry.attach_equip_id, entry.enchant_target);
                }
                // Unite the Coalition (user-approved collapse): the searched split S (on
                // chosen_x) of the five mode-picks -> S x damage-per-choice to the opponent
                // face + (N - S) draws. Lockstep with the rollout's apply_one modal branch.
                if (def.params.modal_choose_n > 0)
                {
                    const int sN  = entry.chosen_x.value_or(0);
                    const int dmg = sN * def.params.modal_damage_per_choice;
                    if (dmg > 0)
                    {
                        const int lost = -lifechange::ChangeNoEvents(state, 1 - entry.controller_index, -dmg);
                        if (lost > 0) { state.opponent_lost_life_this_turn = true; }
                        state.MarkPlayerDealtDamage(1 - entry.controller_index, dmg);
                        FireOppLifeLossWatchers(state, 1 - entry.controller_index, lost);   // Exquisite Blood
                    }
                    // The opponent's share of the draw picks (clamped like the rollout's twin).
                    const int opp_picks = std::clamp(entry.modal_opp_draw_picks, 0,
                                                     std::max(0, def.params.modal_choose_n - sN));
                    const int draws = (def.params.modal_choose_n - sN - opp_picks)
                                      * def.params.modal_draw_per_choice;
                    Player& mp = state.players[entry.controller_index];
                    std::size_t before = mp.hand.size();
                    // Counted per draw, not after the loop: the per-turn draw cap (core/DrawCap.h) reads
                    // the count before each draw. Same total. Lockstep twin: TurnSolver's modal draws.
                    for (int k = 0; k < draws && !mp.library.empty(); ++k)
                    {
                        [[maybe_unused]] const std::size_t mp_before = mp.hand.size();
                        // Actual draws only (DrawIntoHand's count): a dredge replacing the draw is not a draw, so it neither
                        // counts toward the per-turn draw cap nor toward any draw count (USER 2026-11-14).
                        mp.cards_drawn_this_turn += DrawIntoHand(state, entry.controller_index, 1, HandEntryReason::Draw);
                    }
                    if (g_play_draw_sink)
                    {
                        for (std::size_t hi = before; hi < mp.hand.size(); ++hi)
                        { g_play_draw_sink->push_back({ state.turn_number, mp.hand[hi].m_name.str() }); }
                    }
                    if (opp_picks > 0)
                    { opponentdeck::ForcedDraw(state, opp_picks * def.params.modal_draw_per_choice); }
                }
                // (Cascade is no longer resolved here: it is a CAST trigger -- CastSpellFromHand /
                // PushFreeCast push Triggered{Cascade} entries that resolve BEFORE this spell.)
                // Creative Technique: shuffle -> reveal until nonland -> exile it -> bottom the
                // rest -> free-cast (runs for the original AND its demonstrate copy).
                if (def.params.shuffle_reveal_freecast)
                {
                    ResolveShuffleRevealFreecast(state, entry, def);
                }
                // Call Forth the Tempest clause 2: damage each opponent creature by the total
                // MV of OTHER spells cast this turn (shared helper -- rollout twin in
                // apply_one's sorcery dispatch, lockstep).
                if (def.params.damage_opp_creatures_mv_cast)
                {
                    PerformMvCastDamageOppCreatures(state, entry.controller_index, def);
                }
                // Pyroclasm: "deals N damage to each creature" -- SYMMETRIC (shared helper;
                // rollout twin in apply_one's sorcery dispatch, lockstep). Chain Reaction's X is
                // counted here, at resolution (SweepDamageAmount).
                if (const int sweep = SweepDamageAmount(state, def); sweep > 0)
                {
                    PerformDamageAllCreatures(state, entry.controller_index, def, sweep);
                }
                // Whelming Wave: return every non-excepted creature to its owner's hand -- SYMMETRIC,
                // untargeted (shared helper; rollout twin in apply_one's sorcery dispatch, lockstep).
                if (def.params.bounce_all_creatures)
                {
                    PerformBounceAllCreaturesExcept(state, def.card.m_name.str(),
                                                    def.params.bounce_all_creatures_except_subtypes);
                }
                // Gates Ablaze: X to each creature, X = the Gates its controller controls AT
                // RESOLUTION (shared helper; rollout twin in apply_one's sorcery dispatch, lockstep).
                if (!def.params.damage_all_creatures_x_per_subtype.empty())
                {
                    const int x = CountControlledLandsWithSubtype(state, entry.controller_index,
                                                                  def.params.damage_all_creatures_x_per_subtype);
                    if (x > 0) { PerformDamageAllCreatures(state, entry.controller_index, def, x); }
                }
                // Last Stand: the five per-land-type clauses (shared resolver; rollout twin in apply_one's sorcery
                // dispatch, lockstep). The plan's creature target rides entry.enchant_target.
                if (PerLandTypeSpell(def.params))
                { ResolvePerLandTypeSpell(state, entry.controller_index, def, entry.enchant_target); }
                // Global Ruin: each player keeps one land per basic type (shared resolver; rollout twin in apply_one's
                // sorcery dispatch). Our searched keep set rides entry.tutor_target (GlobalRuinPin).
                if (GlobalRuinSpell(def.params))
                { ResolveGlobalRuin(state, entry.controller_index, def, entry.tutor_target); }
                // Bring to Light: search (cap = the cast's converge), exile, shuffle, then the free cast of the found card
                // during this resolution (rollout twin in apply_one's sorcery dispatch, lockstep).
                if (def.params.tutor_exile_may_cast_free)
                { ResolveConvergeTutorSpell(state, entry, def); }
                // Toxic Deluge: all creatures -X/-X, the SBA deaths at once (shared helper; rollout twin in
                // apply_one's sorcery dispatch, lockstep). The X life was paid at the cast (CastSpellFromHand).
                if (def.params.pay_x_life_all_creatures_minus_x)
                {
                    ResolveAllCreaturesMinusX(state, entry.controller_index, def, entry.chosen_x.value_or(0));
                }
                // Rolling Earthquake: X to each creature AND each player -- one damage event
                // (shared helper; rollout twin in apply_one's sorcery dispatch, lockstep).
                if (def.params.x_damage_each_creature_and_player)
                {
                    PerformDamageEachCreatureAndPlayer(state, entry.controller_index, def,
                                                       entry.chosen_x.value_or(0));
                }
                if (def.params.damage_each_creature_and_player > 0)
                {
                    PerformDamageEachCreatureAndPlayer(state, entry.controller_index, def,
                                                       def.params.damage_each_creature_and_player);
                }
                // Exsanguinate: each opponent loses X, we gain the life lost (shared helper; rollout twin in
                // apply_one's sorcery dispatch, lockstep). Param-gated.
                if (def.params.x_drain_each_opponent)
                {
                    DrainEachOpponent(state, entry.controller_index, XDrainPerHead(def, entry.chosen_x.value_or(0)),
                                      def.card.m_name.str() + " (X=" + std::to_string(entry.chosen_x.value_or(0)) + ")");
                }
                // Farewell / Merciless Eviction: exile everything of the chosen kinds (shared helper; chosen_x = the
                // mode mask; rollout twin beside apply_one's drain, lockstep). Param-gated.
                if (!def.params.exile_all_modes.empty())
                { ResolveExileAllModes(state, entry.controller_index, def, entry.chosen_x.value_or(0)); }
                // In Garruk's Wake: destroy every creature and planeswalker we don't control (shared helper;
                // rollout twin beside apply_one's Calming Verse call, lockstep). Param-gated.
                if (def.params.destroy_opp_creatures_planeswalkers)
                { ResolveDestroyOppCreaturesPlaneswalkers(state, entry.controller_index, def); }
                // Reality Spasm / Irencrag Feat -- mana RITUAL. On resolution, add its floating
                // mana to the turn-scoped reserve so a later same-turn cast (Crackle) can spend
                // it (the Hinata combo). Modelled as floating, NOT a literal untap, so this stays
                // EXACTLY in lockstep with the planner's ritual credit and the rollout's apply_one.
                if (IsManaRitual(def))
                {
                    // Desperate Ritual SPLICE: float (splice_count+1)*{R}{R}{R} (each spliced copy adds
                    // its own {R}{R}{R}; the copies themselves stay in hand). splice_count unset -> +1
                    // copy (a plain ritual) -> byte-identical for every non-splice deck.
                    ApplyRitualFloat(state, def, entry.chosen_x.value_or(0),
                                     entry.splice_count.value_or(0) + 1);
                }
                // Extra-turn sorceries grant the turn only on successful resolution.
                // A cast trigger (Emrakul) is handled separately above the spell.
                if (!def.params.extra_turn_requires_coin_win
                    || FlipCoin(state, entry.controller_index, entry.source))
                {
                    for (int k = 0; k < def.params.extra_turns_on_resolve; ++k)
                    { ResolveCastTriggerExtraTurn(state, def.card.m_name.str(),
                        entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index); }
                }
                // Worldfire: exile every permanent / hand / graveyard, then each life total becomes 1 --
                // the LAST effect before the spell itself moves to the (emptied) graveyard. Shared resolver;
                // rollout twin in apply_one just before its graveyard move (lockstep). Two param tests else.
                if (def.params.exile_all_permanents_hands_graveyards || def.params.each_player_life_becomes >= 0)
                { ResolveExileAllAndSetLife(state, def.params); }
                // Jokulhaups / Wildfire (Curses 2026-12-24): the shared resolvers; rollout twins in apply_one beside
                // its Worldfire call (lockstep). Wildfire's victim pin rides entry.chosen_x (k+1; 0 = the front).
                // Two param tests else.
                if (def.params.destroy_all_artifacts_creatures_lands)
                { ResolveDestroyAllArtifactsCreaturesLands(state, entry.controller_index, def); }
                if (def.params.each_player_sacrifices_lands > 0)
                { ResolveEachPlayerSacrificesLands(state, entry.controller_index, def, entry.chosen_x.value_or(0) - 1); }
                // Calming Verse / Force of Vigor (Enchanted Evening lock cluster steps 3 / 5): the shared resolvers,
                // the searched variant / target set on entry.tutor_target ("VK"/"VS", "FV<n>[,<m>]"). Rollout twin
                // in apply_one beside its Worldfire call (lockstep). Two param tests else.
                if (def.params.destroy_opp_enchantments_then_own_if_untapped_land)
                { ResolveCalmingVerse(state, entry.controller_index, def, entry.tutor_target); }
                if (def.params.destroy_up_to_artifacts_enchantments > 0)
                { ResolveDestroyUpToArtEnch(state, entry.controller_index, def, entry.tutor_target); }
                // Decimate / Merciless Eviction (Last Stand sideboard): the shared resolvers with the searched pin
                // on entry.tutor_target. Rollout twin in apply_one beside Force of Vigor's (lockstep).
                if (def.params.destroy_target_artifact_creature_enchantment_land)
                { ResolveDecimate(state, entry.controller_index, def, entry.tutor_target); }
                if (def.params.modal_exile_all_card_type && def.params.exile_all_modes.empty())
                {
                    int ev_mode = MercilessEvictionPinMode(entry.tutor_target);
                    if (ev_mode == 0)
                    { ev_mode = ResolveProvider(state).MercilessEvictionModePick(state, entry.controller_index); }
                    ResolveExileAllOfType(state, ev_mode);
                }
                // Hidden Strings / Stolen Identity / Hands of Binding (rollout twin in apply_one, lockstep).
                if (def.params.cipher)
                { ResolveCipherSpellEffect(state, entry.controller_index, def, entry.enchant_target); }
                MoveToGraveyard(state, entry);
            }
            return true;
        }
    }
}

// ---- Per-template resolvers ----

void EffectHandler::ResolveVanillaCreature(GameState& state, const StackEntry& entry,
                                            const CardDefinition& def)
{
    // A creature's own ETB surveil (Master of Death): the cast's searched disposition (CastRiders -> entry.scry_pin).
    // Rollout twin: apply_one's _creature_surveil_pin scope. Param-gated -> byte-identical elsewhere.
    std::optional<ScriptedTopChoice> stc_pin;
    if (entry.scry_pin >= 0 && def.params.etb_surveil > 0) { stc_pin.emplace(entry.scry_pin); }
    EnterBattlefield(state, entry, def);

    // ETB library dig (Acclaimed Contender): deterministic, identical to the rollout's
    // ApplyPlanDirect dig, so the realised hand/library matches the searched line. The
    // just-entered creature is the last on the battlefield; pass it as `self` so the
    // "control another Knight" condition excludes it.
    if (def.params.etb_dig_count > 0 && !state.battlefield.empty())
    {
        PerformEtbDig(state, entry.controller_index, def.params, &state.battlefield.back());
    }
}

void EffectHandler::ResolveManaDork(GameState& state, const StackEntry& entry,
                                     const CardDefinition& def)
{
    EnterBattlefield(state, entry, def);
    // Tap ability is handled by AIEngine::TapForCost — no ETB effect needed here.
}

void EffectHandler::ResolveDirectDamage(GameState& state, const StackEntry& entry,
                                         const CardDefinition& def)
{
    NoncombatTriggerScope noncombat_scope(state);
    const bool prior_no_gain = state.players_cant_gain_life_this_turn;
    const bool prior_no_prevent = state.damage_cant_be_prevented_this_turn;
    if (def.params.players_cant_gain_life_this_turn)
    { state.players_cant_gain_life_this_turn = true; }
    if (def.params.damage_cant_be_prevented_this_turn)
    { state.damage_cant_be_prevented_this_turn = true; }
    // An {X} burn deals its chosen X (carried on the stack entry; CR 202.3). A fixed-damage
    // burn uses params.damage, with the landfall boost if a land entered this turn.
    FixedBurnPin kaboom_pin;
    const bool kaboom_multi = def.params.damage_reveal_nonland_ordered
        && DecodeFixedBurnPin(entry.tutor_target, kaboom_pin) && kaboom_pin.second != -2;
    const bool kaboom_none = def.params.damage_reveal_nonland_ordered
        && kaboom_pin.first == -2;
    int damage;
    if (def.card.m_mana_cost.has_x)
    {
        // Crackle with Power: "deals five times X damage" -> chosen_x * x_damage_multiplier.
        int mult = def.params.x_damage_multiplier; if (mult < 1) { mult = 1; }
        damage = entry.chosen_x.value_or(0) * mult;
    }
    else
    {
        damage = def.params.damage;
        if (def.params.landfall_damage > 0
            && LandEnteredUnderControlThisTurn(state, entry.controller_index))   // played OR put
        {
            damage = def.params.landfall_damage;
        }
        // Skred: damage = the live snow-permanent count, computed on RESOLUTION (CR 608.2b).
        // Lockstep with CreatureBurnDamage (the rollout's amount).
        if (def.params.damage_equals_snow_permanents)
        {
            damage = SnowPermanentCount(state, entry.controller_index);
        }
        // Firestorm: X = the cards discarded as the cost (entry.chosen_x). Fateful Showdown: the non-staged hand count
        // on resolution. Lockstep twins: apply_one's DirectDamage branch.
        if (def.params.cast_discard_x) { damage = entry.chosen_x.value_or(0); }
        if (def.params.damage_equals_hand_size) { damage = castdiscard::NonStagedHandCount(state, entry.controller_index); }
        // Resolve the cast-time Soulfire declaration in its fixed positional order.
        // Payment-created creatures are not additional targets. The shared helper
        // stages each legal target's card and returns the face/self damage.
        if (def.params.damage_equals_top_mv)
        {
            SoulfireResult sr = SoulfireDig(state, entry.controller_index,
                                            entry.soulfire_own_targets.value_or(0), &def, "exec",
                                            entry.soulfire_targets ? &*entry.soulfire_targets : nullptr);
            damage = sr.face_damage;
            lifechange::ChangeNoEvents(state, entry.controller_index, -sr.self_damage);
            state.MarkPlayerDealtDamage(entry.controller_index, sr.self_damage);
        }
        if (def.params.damage_reveal_nonland_mv)
        { damage = RevealNonlandMvAndBottomRandom(state, entry.controller_index); }
        if (def.params.damage_reveal_nonland_ordered && !kaboom_multi && !kaboom_none)
        { damage = RevealNonlandMvAndBottomChosen(state, entry.controller_index); }
        if (def.params.damage_post_draw_discard_mv)
        {
            Player& cp = state.players[entry.controller_index];
            std::vector<std::pair<int, InternedName>> actual_draws;
            const DrawBatchResult draws = DrawIntoHandDetailed(
                state, entry.controller_index, def.params.cast_draw, HandEntryReason::Draw,
                g_reveal_logger ? &actual_draws : nullptr);
            cp.cards_drawn_this_turn += draws.drawn;
            if (draws.satisfied < def.params.cast_draw) { state.player_lost_on_draw = true; }
            if (g_reveal_logger != nullptr)
            { for (const auto& draw : actual_draws) { g_reveal_logger->LogDraw(draw.first, draw.second); } }
            ResolvePutBackFromHand(state, entry.controller_index, 1, def.card.m_name.str(),
                                   true, &damage);
        }
    }

    // A scaled divided-damage spell (Magma Opus) commits only the searched face level to the opponent's
    // face (carried on the stack via crackle_targets; the rest was spread onto inert targets to earn the
    // Hinata discount and is not simulated). Unset for a normal cast / the model off -> full damage.
    // Lockstep with the committed cost + ApplyPlanDirect.
    if (def.params.damage_divided && entry.crackle_targets.has_value())
    {
        damage = entry.crackle_targets.value();
    }

    // The main-phase rollout already exposes the X-count target chooser. An
    // upkeep instant resolves through this executor instead, so Comet Storm
    // needs the same mandatory K+1 target decision here for human play.
    bool comet_human_targets = false;
    std::vector<int> comet_targets;
    if (def.params.multikick_extra_damage_targets && g_play_target_chooser && damage > 0)
    {
        const int required = std::max(1, def.params.kick_times + 1);
        const std::vector<int> legal = CrackleTargetOrder(state, entry.controller_index, damage, def);
        std::vector<ChosenTarget> heuristic;
        for (int i = 0; i < required && i < static_cast<int>(legal.size()); ++i)
        {
            const int t = legal[static_cast<std::size_t>(i)];
            heuristic.push_back(t == CRACKLE_OPP_FACE  ? ChosenTarget{0, 1 - entry.controller_index, 0}
                              : t == CRACKLE_OPP_FACE2 ? ChosenTarget{0, 2, 0}
                              : t == CRACKLE_SELF_FACE ? ChosenTarget{0, entry.controller_index, 0}
                                                      : ChosenTarget{1, t, 0});
        }
        const std::vector<ChosenTarget> picked = (*g_play_target_chooser)(
            state, def, entry.controller_index, required, damage, heuristic);
        const auto decode = [&](const ChosenTarget& c)
        {
            if (c.kind == 1) { return c.index; }
            if (c.index == entry.controller_index) { return CRACKLE_SELF_FACE; }
            if (c.index == 2) { return CRACKLE_OPP_FACE2; }
            return CRACKLE_OPP_FACE;
        };
        const std::vector<ChosenTarget>& chosen = picked.empty() ? heuristic : picked;
        for (const ChosenTarget& c : chosen) { comet_targets.push_back(decode(c)); }
        std::vector<int> unique = comet_targets;
        std::sort(unique.begin(), unique.end());
        unique.erase(std::unique(unique.begin(), unique.end()), unique.end());
        if (comet_targets.size() != static_cast<std::size_t>(required)
            || unique.size() != comet_targets.size()
            || std::any_of(comet_targets.begin(), comet_targets.end(), [&](int t)
               { return std::find(legal.begin(), legal.end(), t) == legal.end(); }))
        {
            comet_targets.assign(legal.begin(), legal.begin() + std::min(required, static_cast<int>(legal.size())));
        }
        comet_human_targets = true;
    }

    int chain_hit_controller = -1;
    if (def.params.damage_per_nonbasic_land > 0)
    { ResolveNonbasicLandDamage(state, entry.controller_index, def.params.damage_per_nonbasic_land); }
    FixedBurnPin fixed_burn_pin;
    if (def.params.cast_discard_x)
    {
        // Firestorm: X to each of its exactly-X targets (the "@xt/" pin; human play / an unpinned rollout cast picks
        // here). Lockstep twin of apply_one's cast_discard_x branch.
        const int x = entry.chosen_x.value_or(0);
        std::vector<int> ts;
        if (!castdiscard::DecodeTargets(entry.tutor_target, ts))
        {
            if (HumanPlayActive() || g_play_target_chooser != nullptr)
            { ts = castdiscard::HumanFirestormTargets(state, entry.controller_index, def, x); }
            else
            {
                const auto sets = castdiscard::FirestormTargetSets(state, entry.controller_index, def, x, false);
                if (!sets.empty()) { ts = sets.front(); }
            }
        }
        castdiscard::ResolveFirestormTargets(state, entry.controller_index, def, ts, damage);
        chain_hit_controller = 1 - entry.controller_index;
    }
    else if (XBurnPinnable(def) && DecodeFixedBurnPin(entry.tutor_target, fixed_burn_pin))
    {
        // Fall of the Titans' pinned target set (XBurnTargetSets): X to each target still legal. Lockstep twin of
        // apply_one's xburn_pinned branch (both call ResolveXBurnPin). crackle_targets is -1, so the extra-target
        // pass below adds nothing.
        chain_hit_controller = BurnTargetController(state, entry.controller_index, fixed_burn_pin.first);
        ResolveXBurnPin(state, entry.controller_index, def, fixed_burn_pin, damage);
    }
    else if (kaboom_multi)
    {
        chain_hit_controller = BurnTargetController(state, entry.controller_index, kaboom_pin.first);
        ResolveKaboomPin(state, entry.controller_index, def, kaboom_pin);
    }
    else if (FixedTargetedBurn(def) && DecodeFixedBurnPin(entry.tutor_target, fixed_burn_pin))
    {
        chain_hit_controller = BurnTargetController(state, entry.controller_index, fixed_burn_pin.first);
        if (!ResolveFixedBurnPin(state, entry.controller_index, def, fixed_burn_pin, damage))
        {
            // CR 608.2b: with every target illegal, none of the spell resolves,
            // including Magma Jet's scry. Casting still happened; the spell goes to graveyard.
            state.players_cant_gain_life_this_turn = prior_no_gain;
            state.damage_cant_be_prevented_this_turn = prior_no_prevent;
            MoveToGraveyard(state, entry);
            return;
        }
    }
    else if (comet_human_targets)
    {
        if (CrackleApplyTargets(state, entry.controller_index, damage, comet_targets))
        { chain_hit_controller = 1 - entry.controller_index; }
    }
    else if (def.params.target_dealt_damage_this_turn && !entry.targets.empty()
             && entry.targets.front().type == Target::Type::Player
             && !DamagedThisTurnPinLegal(state, entry.controller_index,
                                         entry.targets.front().player_index == entry.controller_index ? -1 : 0))
    {
        // Needle Drop on the face-only route: its player target no longer qualifies (CR 608.2b) -- the
        // whole spell, draw included, does not resolve. Unreachable after the pre-payment gate
        // (DamagedTargetCastLegal); kept so resolution never deals damage to an illegal target.
        // Lockstep twin: apply_one's face branch.
        state.players_cant_gain_life_this_turn = prior_no_gain;
        state.damage_cant_be_prevented_this_turn = prior_no_prevent;
        MoveToGraveyard(state, entry);
        return;
    }
    else for (const Target& t : entry.targets)
    {
        if (t.type == Target::Type::Player)
        {
            chain_hit_controller = t.player_index;
            const int lost = -lifechange::ChangeNoEvents(state, t.player_index, -damage);
            RecordNoncombatDamageToPlayer(state, entry.controller_index, t.player_index, damage);
            if (t.player_index != entry.controller_index && lost > 0)
            {
                state.opponent_lost_life_this_turn = true;
            }
            // Exquisite Blood: the hit player lost life (a self-target only ever triggers an opponent's Blood).
            FireOppLifeLossWatchers(state, t.player_index, lost);
        }
        else if (t.type == Target::Type::Permanent)
        {
            if (t.permanent_index >= 0
                && t.permanent_index < static_cast<int>(state.battlefield.size()))
            {
                Permanent& target = state.battlefield[t.permanent_index];
                chain_hit_controller = target.controller_index;
                if (target.card.HasType(CardType::Planeswalker))
                {
                    target.loyalty -= damage;
                    for (Counter& c : target.counters)
                    { if (c.type == Counter::Type::Loyalty) { c.count = target.loyalty; } }
                    continue;
                }
                const int before = target.damage;
                target.damage += damage;

                // Delayed "when that creature dies" trigger (Searing Blood), accumulated so two copies
                // on one creature both fire when it dies. See ApplyBurnToCreature (shared lockstep).
                ApplyBurnToCreature(state, target, before, def.params.death_trigger_damage,
                                    entry.controller_index, &entry.source);
            }
        }
    }

    // Boltwave has no target. Apply the separate hit to every opponent head.
    if (def.params.damage_each_opponent && damage > 0)
    {
        const int total = damage * gamesetup::OpponentHeads();
        const int lost = -lifechange::ChangeNoEvents(state, 1 - entry.controller_index, -total);
        RecordNoncombatDamageToPlayer(state, entry.controller_index,
                                      1 - entry.controller_index, total);
        if (lost > 0)
        {
            state.opponent_lost_life_this_turn = true;
            FireOppLifeLossWatchersEachHead(state, 1 - entry.controller_index, damage);
        }   // Exquisite Blood
    }

    // The life-gain rider resolves only when the target remains legal.
    if (def.params.cast_lifegain > 0)
    { ApplyCastLifegain(state, entry.controller_index, def, entry.player_target); }

    // Crackle with Power: the declared extra targets (creatures/self) take 5X and die (SBA), so a
    // killed creature leaves the target pool for later spells. The opponent FACE damage was applied
    // by the target loop above (Targeting::Any sets only the opp-face target); this adds the extras.
    // Lockstep with ApplyPlanDirect (the rollout resolves the identical set from crackle_targets).
    if (IsXCountTargetSpell(def) && !comet_human_targets)   // autonomous extra targets; human Comet was resolved above
    {
        CrackleHitExtraTargets(state, entry.controller_index, damage, entry.crackle_targets.value_or(-1), def);
    }

    // Rider "target opponent gains N life" (Fiery Justice) -> reversed to damage by a
    // Tainted Remedy / Plague Drone via OpponentGainsLife.
    if (def.params.opponent_lifegain > 0)
    {
        OpponentGainsLife(state, entry.controller_index, def.params.opponent_lifegain);
    }

    // Magma Opus rider: "draw two cards." Drawn to hand on resolution; mirrors apply_one (lockstep).
    //
    // AND IT IS LOGGED, which it was not until 2026-09-10. The turn's draw step (GameEngine) and the
    // `draw_spell` template both call LogDraw; this rider did not, so Oracle's Restoration's draw was
    // invisible while Ponder's was recorded. That is not a cosmetic gap: `explain_game.py` compares
    // the two logged draw sequences with a naive zip-by-index, so ONE unlogged draw shifts a line's
    // stream by one, the tool then compares two different game MOMENTS, and it blames a shuffle.
    // It did exactly that on mirrorwing gi173 -- reported as "a fetch/shuffle resolved differently"
    // for a line containing no fetch, no tutor and no shuffle at all; the real story was the same
    // library consumed one card apart because this cantrip was cast a turn earlier.
    //
    // Logging it MOVES THE PLAY DIGEST (LogDraw folds "D" + card number), so this costs a
    // ground-truth rebaseline on every deck running such a card. That is the trade this codebase has
    // already ruled on, in EmitReveal's comment: a digest-free side channel added to dodge a
    // rebaseline "is the wrong way round -- it made the saved log strictly less informative than the
    // screen... Pay the rebaseline." Win turns are untouched: nothing in play reads the digest.
    if (def.params.cast_draw > 0 && !def.params.damage_post_draw_discard_mv)
    {
        Player& cp = state.players[entry.controller_index];
        std::vector<std::pair<int, InternedName>> actual_draws;
        const DrawBatchResult draws = DrawIntoHandDetailed(
            state, entry.controller_index, def.params.cast_draw, HandEntryReason::Draw,
            g_reveal_logger ? &actual_draws : nullptr);
        cp.cards_drawn_this_turn += draws.drawn;
        if (draws.satisfied < def.params.cast_draw) { state.player_lost_on_draw = true; }
        // g_reveal_logger is null in every search/rollout scope (RevealLogPause), so this fires only
        // for the REAL game's resolution -- the same guard every reveal site uses.
        if (g_reveal_logger != nullptr)
        {
            for (const auto& draw : actual_draws)
            { g_reveal_logger->LogDraw(draw.first, draw.second); }
        }
    }

    ContinueChainLightning(state, def, chain_hit_controller);
    // Fateful Showdown: discard the hand, then draw that many (reached only with a legal target). Lockstep twin of
    // apply_one.
    if (def.params.discard_hand_draw_that_many)
    { castdiscard::ResolveDiscardHandDrawThatMany(state, entry.controller_index, def.card.m_name.str(), entry.tutor_target); }
    if (def.params.cast_scry > 0)
    {
        // The burn's own searched scry (Action::scry_pin via CastRiders -> entry.scry_pin; Magma Jet): the pin the
        // search scored, consumed by this ScryTop. Lockstep with apply_one's DirectDamage branch.
        std::optional<ScriptedTopChoice> stc_pin;
        if (entry.scry_pin >= 0) { stc_pin.emplace(entry.scry_pin); }
        ScryTop(state, def.params.cast_scry, def.card.m_name);
    }
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolveCounterSpell(GameState& state, const StackEntry& entry,
                                         const CardDefinition& def)
{
    // In Phase 1 goldfishing the stack only ever contains the active player's
    // own spells, so CounterSpell has no target to counter.
    // TODO: Phase 2 — counter the top non-counter spell on the stack.
    (void)def;
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolveRemoval(GameState& state, const StackEntry& entry,
                                    const CardDefinition& def)
{
    // Path to Exile's land-search pin: a SELF-target cast (entry.enchant_target names our creature --
    // the searched variant) holds one in-plan land-search ordinal, consumed here whether it resolves
    // or fizzles, exactly as the rollout's Removal branch consumes it (the pin fan sizes one ordinal
    // per such cast). An opponent-target cast holds none. Inert for every other removal.
    const int ls_pin = RemovalSearchesForController(def) && entry.enchant_target > 0
                       ? ConsumeScriptedLandSearchPin() : -1;
    for (const Target& t : entry.targets)
    {
        if (t.type == Target::Type::Spell && def.params.bounce_target_spell)
        {
            BounceTargetSpellAt(state, t.stack_index);
            continue;
        }
        if (t.type == Target::Type::Permanent
            && t.permanent_index >= 0
            && t.permanent_index < static_cast<int>(state.battlefield.size()))
        {
            // Pump-then-Swords: redirect a free-alt Invigorate onto this creature before
            // capturing its power, so the exile life-loss is +power_bonus larger (autonomous AI
            // only). Shared with the rollout's Removal branch (TurnSolver) for lockstep. Called
            // before taking the `target` reference: FireOnCastTriggers may reallocate the
            // battlefield vector (appending tokens), which would dangle a held reference.
            TryPumpThenSwordsRedirect(state, entry.controller_index, t.permanent_index, def);
            Permanent& target = state.battlefield[t.permanent_index];
            if (def.params.bounce_opponent_nonland_permanent)
            {
                if (target.controller_index != entry.controller_index && !target.card.IsLand()
                    && SpellCanTargetPermanent(state, entry.controller_index, target))
                { BounceOpponentNonlandAt(state, t.permanent_index); }
                continue;
            }
            // Tuck removal (Unexpectedly Absent): put the target into its owner's library just
            // beneath the top X cards. A TOKEN (every opponent spawn) ceases to exist instead
            // (CR 111.7) -- faithful, not a simplification; a real card inserts at min(X, size).
            // Attachments fall off. No exile/graveyard, no lifegain rider. Mirrors the rollout.
            if (def.params.tuck_to_library)
            {
                // Unearth's replacement (CR 702.84a): exiled instead. Lockstep twin: the rollout's tuck.
                if (UnearthExileInstead(state, static_cast<std::size_t>(t.permanent_index),
                                        "put into its owner's library")) { continue; }
                const int  dead_num = target.card.m_number;
                const bool is_tok   = target.is_token;
                const Card tucked   = RevealedCard(target.card);
                const int  owner    = target.owner_index;
                state.battlefield.erase(state.battlefield.begin() + t.permanent_index);
            RefreshDevotionCreatures(state);   // an own white permanent leaving lowers devotion (Heliod)
            RefreshReconfigureCreatures(state);   // reconfigure (Lizard Blades): a departed host frees its piece -- RefreshReconfigureCreatures
                if (!is_tok)
                {
                    Library& lib = state.players[owner].library;
                    const int x   = std::max(0, entry.chosen_x.value_or(0));
                    const int pos = std::min<int>(x, static_cast<int>(lib.size()));
                    lib.insert(lib.begin() + pos, tucked);
                }
                for (Permanent& e : state.battlefield)
                {
                    if (e.equipped_to      == dead_num) { e.equipped_to = 0; }
                    if (e.aura_attached_to == dead_num) { e.aura_attached_to = 0; }
                }
                continue;
            }
            // Exile (damage > 0) or graveyard, the attachments fall off, then the riders: Swords'
            // controller-lifegain (OpponentGainsLife(1 - controller): a Tainted Remedy turns the
            // opponent's gain into damage equal to the power; on our own creature it gives US the
            // life) and Path's controller land search. ONE helper shared with the rollout's Removal
            // branch (TurnSolver apply_one) -- see ResolveCreatureRemovalAt (SpellEffects.h).
            (void)target;
            ResolveCreatureRemovalAt(state, t.permanent_index, def, entry.controller_index, ls_pin);
        }
    }
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolveDrawSpell(GameState& state, const StackEntry& entry,
                                      const CardDefinition& def)
{
    Player& controller = state.players[entry.controller_index];
    // The viewer's search-backed resolution default (HumanDrawSpellScope, SpellEffects.h): real human-play
    // resolutions under --search-defaults only. Rollout twin: apply_one's DrawSpell branch.
    std::optional<HumanDrawSpellScope> human_draw_snap;
    if (g_human_draw_spell_snapshots) { human_draw_snap.emplace(state, entry, def); }
    if (IsManaRitual(def))
    {
        std::optional<LineUnpaidCostScope> reservation;
        if (entry.ritual_line_rest) { reservation.emplace(*entry.ritual_line_rest); }
        ApplyRitualFloat(state, def, entry.chosen_x.value_or(0));
    }
    int n = SpellDrawCount(state, def.params);
    if (def.params.wheel_discard_hands_then_draw)
    { PerformWheelDiscardHands(state, entry.controller_index); }
    // BROWBEAT (opp_may_take_damage_instead_of_draw): the opponent's choice first -- taken, nothing is drawn.
    // Lockstep twin: the rollout's apply_one DrawSpell branch (both through ResolveDamageInsteadOfDraw).
    if (def.params.opp_may_take_damage_instead_of_draw > 0
        && ResolveDamageInsteadOfDraw(state, entry.controller_index, def, entry.browbeat_flip != 0))
    { n = 0; }

    // THE BLIND RESOLUTION CHOOSER (blind mode only; null otherwise => byte-identical): the put-back's pair /
    // Ponder's order is decided here, after the draw / the look, against what the resolution reveals.
    if (g_blind_draw_chooser != nullptr && !def.params.expressive_iteration && !def.params.stages_cards
        && (def.params.put_back_from_hand > 0 || def.params.cast_reorder > 0))
    {
        BlindDrawSpellChooser* ch = g_blind_draw_chooser;
        g_blind_draw_chooser = nullptr;   // the chooser's own trial resolutions take their pins
        const int r = ch->Choose(state, entry, def);
        g_blind_draw_chooser = ch;
        if (r >= 0)
        {
            if (def.params.put_back_from_hand > 0) { g_scripted_putback_choice = r; }
            else                                   { g_scripted_reorder_choice = r; }
        }
    }

    // Expressive Iteration: look 3 -> 1 hand / 1 exiled-staged-this-turn / 1 bottom (its own model,
    // not the normal draw/scry path). Mirrors the rollout's apply_one DrawSpell branch (lockstep).
    if (def.params.expressive_iteration)
    {
        ResolveExpressiveIteration(state);
        MoveToGraveyard(state, entry);
        return;
    }

    // Scry-then-draw (Preordain): bottom the unwanted, reorder the rest, before drawing.
    if (def.params.cast_scry > 0)
    {
        std::optional<ScriptedTopChoice> scry_pin;
        if (entry.scry_pin >= 0) { scry_pin.emplace(entry.scry_pin); }
        ScryTop(state, def.params.cast_scry, def.card.m_name);
    }
    // Reorder-or-shuffle-then-draw (Ponder): keep all on top in best order, or shuffle away.
    if (def.params.cast_reorder > 0)
    {
        int who = entry.controller_index;
        if (def.params.cast_reorder_target_player)
        {
            who = entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index;
            for (const Target& target : entry.targets)
            { if (target.type == Target::Type::Player) { who = target.player_index; break; } }
            if (!entry.player_target_announced)
            { who = HumanLookTargetPlayer(state, def, entry.controller_index, who); }
        }
        ReorderTopOrShuffle(state, def.params.cast_reorder, def.card.m_name,
                            entry.ponder_keep.value_or(-1), def.params.draw, who);
    }
    controller.pending_next_turn_draws += def.params.draw_next_turn_upkeep;

    if (def.params.stages_cards)
    {
        // Cards go to a staged exile zone; playable until end of the player's next turn.
        int expiry = state.TurnSeq() + 1;
        for (int i = 0; i < n && !controller.library.empty(); ++i)
        {
            StagedCard sc;
            sc.card        = controller.library.DrawTop();
            sc.expiry_turn = expiry;
            controller.staged_cards.push_back(sc);
        }
    }
    else
    {
        // Deck-out: if the library cannot supply all n, draw what is left and the drawing player
        // loses (CR 104.3c, drawing from an empty library). Routed through the same loss flag the
        // draw step uses, so PlayOut ends the game. Reachable on this combo deck once a deep
        // Soulfire/cantrip dig has emptied the library; harmless for decks that never deck out.
        // Inline resolutions (including cipher copies in combat) do not pass through
        // ApplyPlanDirect's draw reporting. Record the actual draws here as well;
        // RevealLogPause disables the viewer sink during speculative resolutions.
        std::vector<std::pair<int, InternedName>> actual_draws;
        const DrawBatchResult draws = DrawIntoHandDetailed(state, entry.controller_index,
                                                            n, HandEntryReason::Draw,
                                                            g_play_draw_sink ? &actual_draws : nullptr);
        if (g_play_draw_sink)
        {
            for (const auto& draw : actual_draws)
            { g_play_draw_sink->push_back({ state.turn_number, draw.second.str() }); }
        }
        controller.cards_drawn_this_turn += draws.drawn;
        if (draws.satisfied < n) { state.player_lost_on_draw = true; }
        // Brainstorm: "...then put two cards from your hand on top of your library in any order" --
        // PART OF THIS RESOLUTION, so it lands before any "whenever you draw" trigger (those wait for
        // the spell to finish resolving, CR 603.3). Lockstep twin: apply_one's DrawSpell branch.
        if (def.params.put_back_from_hand > 0)
        { ResolvePutBackFromHand(state, entry.controller_index, def.params.put_back_from_hand,
                                 def.card.m_name.str(), def.params.post_draw_discard > 0); }
        // Dig Through Time: look 7, put 2 into hand, rest to the bottom (the searched pick rides the put-back pin).
        // Lockstep twin: apply_one's DrawSpell branch.
        if (def.params.dig_take > 0) { ResolveLookTakeN(state, entry.controller_index, def); }
    }

    if (def.params.wheel_discard_hands_then_draw)
    {
        opponentdeck::ForcedDraw(state, n);
        opponentdeck::ForcedDrawSecondHead(state, n);
    }
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolveDrawX(GameState& state, const StackEntry& entry,
                                   const CardDefinition& def)
{
    // "Target player draws X cards". The target player is the SEARCHED Action::draw_target, stamped
    // onto entry.targets at the cast site (AIEngine::CastSpellFromHand, Targeting::Player); a card
    // without draw_target_player always draws for its controller. Resolved through the one shared
    // PerformDrawX, the rollout's twin (lockstep): the opponent half is the ForcedDraw deck-out, and a
    // self over-draw sets player_lost_on_draw (it used to draw what was left and carry on).
    bool at_opponent = false;
    if (def.params.draw_target_player)
    {
        for (const Target& t : entry.targets)
        {
            if (t.type == Target::Type::Player) { at_opponent = (t.player_index != entry.controller_index); break; }
        }
    }
    // MTG_DRAWX_TRACE (DIAGNOSTIC, default OFF; no play change): one stderr line per REAL draw-X resolution, so a
    // pooled A/B can pair the arms' Braingeyser sizes game by game (the Coin Flip non-clairvoyant keep-back study).
    if (g_real_resolution)
    {
        static const bool s_trace = EnvOn("MTG_DRAWX_TRACE");
        if (s_trace)
        {
            std::fprintf(stderr, "[drawx] job=%s seed=%llu T%d opp=%d X=%d lib=%d hand=%d\n",
                         heurarm::t_job_name ? heurarm::t_job_name : "-",
                         static_cast<unsigned long long>(state.game_seed), state.turn_number, at_opponent ? 1 : 0,
                         entry.chosen_x.value_or(0),
                         static_cast<int>(state.players[static_cast<std::size_t>(entry.controller_index)].library.size()),
                         static_cast<int>(state.players[static_cast<std::size_t>(entry.controller_index)].hand.size()));
        }
    }
    PerformDrawX(state, entry.controller_index, at_opponent, entry.chosen_x.value_or(0));
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolvePumpSpell(GameState& state, const StackEntry& entry,
                                      const CardDefinition& def)
{
    for (const Target& t : entry.targets)
    {
        if (t.type == Target::Type::Permanent
            && t.permanent_index >= 0
            && t.permanent_index < static_cast<int>(state.battlefield.size()))
        {
            Permanent& target = state.battlefield[t.permanent_index];
            // "+N/+M until end of turn" (Invigorate): temp bonuses, reset each cleanup step.
            target.temp_power_bonus += def.params.power_bonus;
            target.temp_tough_bonus += def.params.tough_bonus;
        }
    }
    MoveToGraveyard(state, entry);
}

void EffectHandler::ResolveDrawUntilNonland(GameState& state, const StackEntry& entry,
                                             const CardDefinition& def)
{
    Player& controller = state.players[entry.controller_index];
    // Reveal cards from the top until a nonland is found; put ALL revealed cards
    // (including the triggering nonland) into hand (CR oracle: "put all cards
    // revealed this way into your hand").
    // Capture the revealed -> hand cards for the replay viewer (real play only; the reveal
    // logger is paused during search/rollout, so this never fires off the real game's resolution).
    const bool capture = RevealVisible();   // log AND/or viewer (--claude-play attaches no GameLogger)
    std::vector<int>         revealed_nums;
    std::vector<std::string> revealed_names;
    while (!controller.library.empty())
    {
        Card c = controller.library.DrawTop();
        bool is_land = false;
        {
            auto cdef = CardDatabase::Instance().LookupCached(c);
            is_land = cdef ? cdef->card.IsLand() : c.IsLand();
        }
        if (capture) { revealed_nums.push_back(c.m_number); revealed_names.push_back(c.m_name); }
        EnterHand(state, entry.controller_index, std::move(c), HandEntryReason::Reveal);
        if (!is_land) { break; }
    }
    if (capture && !revealed_nums.empty())
    {
        // All revealed cards go to hand, so "kept" = every revealed card (the viewer labels a
        // Treasure-Hunt source as "to hand").
        EmitReveal(state.turn_number, def.card.m_name, revealed_nums, revealed_names,
                                   revealed_nums, /*bottomed*/ std::vector<int>{});
    }
    MoveToGraveyard(state, entry);
}

// ---- Real-stack trigger machinery (BreachingDragonstorm onboarding, 2026-09-03) ------------
// Cascade / demonstrate are CAST triggers pushed ABOVE their spell; Breaching Dragonstorm's
// exile walk is an ENTER trigger pushed by Resolve()'s pending-queue drain. All of them resolve
// through GameEngine::ResolveStack's ordinary LIFO loop, so nested chains (Wanderer -> cascade
// -> free-cast Altisaur -> its cascade -> ...) need no special-casing: each cast pushes its own
// triggers and the stack does the rest. Lockstep twin: TurnSolver::apply_one runs the same
// sequence inline (cascade walks before the spell's own effect, copy payload before the
// original's, ETB walk right after entry), so both worlds realise identical states.

void EffectHandler::PushCastTriggers(GameState& state, const CardDefinition& def, int controller,
                                     int number, int ascension_copies, int ascension_copy_limit)
{
    // Cast triggers go on the stack ABOVE the just-pushed spell entry (CR 601.2i / 603.3b),
    // so they resolve first. No-op for every card without a cast-trigger param.
    if (ascension_copy_limit >= 0)
    { ascension_copies = std::min(ascension_copies, ascension_copy_limit); }
    for (int i = 0; i < ascension_copies; ++i)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::AscensionCopy;
        te.source           = def.card;
        if (number >= 0) { te.source.m_number = number; }
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
    }
    if (def.params.demonstrate)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::Demonstrate;
        te.source           = def.card;
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
    }
    if (def.card.IsInstant() || def.card.IsSorcery())
    {
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != controller) { continue; }
            const CardDefinition* pd = CardDatabase::Instance().LookupCached(p.card);
            if (!pd || !pd->params.krark_cast_flip) { continue; }
            StackEntry te;
            te.type = StackEntry::EntryType::Triggered;
            te.trigger_kind = StackEntry::TriggerKind::KrarkCoin;
            te.source = def.card;
            te.source.m_number = number;
            te.controller_index = controller;
            te.enchant_target = p.card.m_number;
            state.stack.push_back(std::move(te));
        }
    }
    // Emrakul, the Aeons Torn: "When you cast this spell, take an extra turn after this one." One entry per
    // granted turn. Lockstep twin: apply_one's inline cast-trigger block. 0 for every other card.
    for (int i = 0; i < def.params.cast_trigger_extra_turns; ++i)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::ExtraTurn;
        te.source           = def.card;
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
    }
    // Decimator of the Provinces: "When you cast this spell, creatures you control get +2/+2 and gain trample
    // until end of turn." Untargeted; the affected set is fixed as it RESOLVES (above the spell, so the spell
    // itself is never pumped). Lockstep twin: apply_one's inline cast-trigger block. 0 for every other card.
    if (def.params.cast_trigger_team_pump_power > 0 || def.params.cast_trigger_team_pump_tough > 0)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::CastTeamPump;
        te.source           = def.card;
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
    }
    // Kozilek, Butcher of Truth: "When you cast this spell, draw four cards." Untargeted; resolves above the
    // spell. Lockstep twin: apply_one's inline cast-trigger block. 0 for every other card.
    if (def.params.cast_trigger_draw > 0)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::CastDraw;
        te.source           = def.card;
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
    }
    // The Ulamogs' TARGETED cast triggers: targets chosen NOW, as the trigger is put on the stack (CR
    // 603.3d), by the shared chooser (the searched rank policy); fewer legal targets than it needs ->
    // removed (not pushed). Lockstep twin: apply_one's inline block (same chooser, same board).
    const int n_exile   = def.params.cast_trigger_exile_target_permanents;
    const int n_destroy = def.params.cast_trigger_destroy_target_permanents;
    for (int which = 0; which < 2; ++which)
    {
        const int  n       = which == 0 ? n_exile : n_destroy;
        const bool destroy = which == 1;
        if (n <= 0) { continue; }
        const std::vector<int> nums =
            ChooseCastTriggerTargets(state, controller, n, destroy, def.card.m_name.str());
        if (nums.empty()) { continue; }
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = destroy ? StackEntry::TriggerKind::CastDestroyTarget
                                      : StackEntry::TriggerKind::CastExileTargets;
        te.source           = def.card;
        te.controller_index = controller;
        for (int num : nums)
        {
            Target t;
            t.type            = Target::Type::Permanent;
            t.permanent_index = num;   // the target's m_number (re-found on resolution, CR 608.2b)
            te.targets.push_back(t);
        }
        state.stack.push_back(std::move(te));
    }
    if (def.params.cascade_max_mv > 0)
    {
        // One entry per instance ("Cascade, cascade" = 2 -- cascade_count). The instances are
        // identical, so their relative order is moot (CR 603.3b makes it the controller's
        // choice); each resolves FULLY (walk + free cast) before the next pops, so the second
        // cascade sees the library the first one left.
        const int n = std::max(1, def.params.cascade_count);
        for (int i = 0; i < n; ++i)
        {
            StackEntry te;
            te.type             = StackEntry::EntryType::Triggered;
            te.trigger_kind     = StackEntry::TriggerKind::Cascade;
            te.source           = def.card;
            te.controller_index = controller;
            state.stack.push_back(std::move(te));
        }
    }
    // RIPPLE (Thrumming Stone; Shadowborn INT-3): one entry per instance -- the innate one plus one per
    // granter on the battlefield NOW (RippleInstanceNs; the legend rule leaves at most one Stone). Pushed
    // LAST, so a ripple resolves before the other cast triggers of the same spell (the rollout twin runs
    // its block after the cascade one -- no card in the pool carries both). `source` keeps the spell's
    // card NUMBER (the caller's `number`; def.card is the DATABASE card, number 0 -- the 2d review's finding
    // 2: with it every executor trigger read "not adjacent" while the rollout's read adjacent, so a
    // ripple_mask != 0 line played a different chain than the one the search valued): ResolveRippleTrigger
    // tests "directly above its own spell" (F2) by it.
    // deck_has_ripple false -> RippleInstanceNs returns at once: byte-identical for every other deck.
    const std::vector<int> rns = RippleInstanceNs(state, controller, def);
    for (int n : rns)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::Ripple;
        te.source           = def.card;
        if (number >= 0) { te.source.m_number = number; }
        te.controller_index = controller;
        te.enchant_target   = n;   // ripple N
        state.stack.push_back(std::move(te));
    }
}

bool EffectHandler::PushFreeCast(GameState& state, const Card& card, int controller, bool push_triggers,
                                 int sac_victim_id, const std::string& tutor_target, bool cast_copy)
{
    auto def = CardDatabase::Instance().LookupCached(card);
    if (!def) { return false; }
    // CR 601.2c: a spell that needs a target it cannot have is not cast -- the caller puts the card in
    // its walk's not-cast zone (cascade: the bottom). The shared test (SpellEffects.h), read by the
    // rollout's walks too; the callers below also skip the human prompt on it.
    if (!FreeCastHasLegalTargets(state, controller, *def)) { return false; }
    // Irencrag "one more spell" budget: a forbidden cast is not made -- the caller decides the
    // card's fallback zone (cascade bottoms it, Breaching Dragonstorm hands it, Creative
    // Technique strands it in exile). Inert (-1) for every deck without a max_casts_after card.
    if (state.casts_remaining_this_turn == 0) { return false; }
    // "Without paying its mana cost" waives the MANA cost only: an ADDITIONAL "sacrifice a creature" (the
    // readiness route -- Diabolic Intent, Culling the Weak) is still paid, at cast (CR 601.2h), and with no
    // creature the spell cannot be cast (the caller bottoms it). Rollout twin: the ripple handler's cast
    // step in apply_one. The legacy colour route (Natural Order) is unchanged; no deck free-casts it.
    if (SacCreatureCostFoldsByReadiness(def->params))
    {
        if (!SacReadinessVictimAvailable(state, controller)) { return false; }
        PerformSacrificeCreatureCost(state, def->card.m_name.str(), def->params.sac_additional_creature_color,
                                     sac_victim_id, /*readiness_route=*/true);
    }

    StackEntry e;
    e.type             = StackEntry::EntryType::Spell;
    e.source           = def->card;
    e.source.m_number  = card.m_number;   // preserve per-copy ID
    e.controller_index = controller;
    e.is_copy          = cast_copy;
    if (def->params.damage_equals_top_mv)
    {
        e.soulfire_targets = DeclareSoulfireTargets(state, controller, 0, *def, true);
        // SoulfireDig returns the combined opposing-face damage for the shared
        // direct-damage target loop, just as on a paid hand cast.
        Target face;
        face.type = Target::Type::Player;
        face.player_index = 1 - controller;
        e.targets.push_back(face);
    }
    // A free WALK cast (cascade / ripple / readiness / Cyclone / Mosswort Bridge / a Scepter copy) is not a cast FROM
    // HAND (CastOriginIsHand, GameState.h): a rebound spell cast this way is not exiled for rebound (CR 702.88a), an
    // Apex of Power cast this way adds no float, and Wild Pair does not trigger. (Before Wild Pair B3 this was gated on
    // the rebound param alone; the field's other readers -- Apex's float, the stack-entry fold -- now see the truth.)
    e.cast_from_hand = CastOriginIsHand(false, false, false, false, /*free_walk_cast=*/true);
    // Free targeted burn needs the same cast-time target selection as a hand cast.
    // Otherwise its empty stack-entry targets resolve no damage while the rollout's
    // recursive apply_one chooses a real target. Prepare before counting/firing CAST.
    if (FixedTargetedBurn(*def))
    {
        FixedBurnPin pin;
        if (!PrepareFixedBurnPin(state, controller, *def, "", pin)) { return false; }
        e.tutor_target = EncodeFixedBurnPin(pin);
    }
    if (!tutor_target.empty()) { e.tutor_target = tutor_target; }   // a ripple free tutor's pick

    // A free cast IS a cast (CR 601.2 / 702.85a): count it and fire cast-time abilities
    // exactly as CastSpellFromHand does -- lockstep with the rollout's apply_one free-cast
    // recursion, which runs the same increments. (This also closes the old executor-vs-rollout
    // storm-count divergence, where ResolveCascade pushed a bare StackEntry that no counter or
    // cast trigger ever saw.)
    ++state.spells_cast_this_turn;
    state.mv_cast_this_turn += PrintedSpellManaValue(*def);   // CFT damage accumulator (lockstep pair)
    const bool nullstone_countered = NoteNoncreatureCast(state, *def);   // Nullstone Gargoyle (applied below)
    if (state.casts_remaining_this_turn > 0) { --state.casts_remaining_this_turn; }
    if (def->params.max_casts_after >= 0)
    {
        state.casts_remaining_this_turn =
            (state.casts_remaining_this_turn < 0)
                ? def->params.max_casts_after
                : std::min(state.casts_remaining_this_turn, def->params.max_casts_after);
    }
    state.stack.push_back(std::move(e));
    if (SelfHasLostUnderModel(state)) { return true; }
    int ascension_copies = 0;
    FireOnCastTriggers(state, *def, /*mana_spent=*/0, &ascension_copies, true);   // "without paying its mana cost"
    FireProwess(state, *def);
    FlushNoncombatTriggersAtPriorityBoundary(state);
    if (SelfHasLostUnderModel(state)) { return true; }
    // ...including the free spell's OWN cast triggers, so cascade chains nest naturally -- unless the caller
    // pushes them itself after casting the rest of a reveal (ripple).
    if (push_triggers) { PushCastTriggers(state, *def, controller, card.m_number, ascension_copies); }
    // NULLSTONE GARGOYLE: a free cast is a cast -- the turn's first noncreature spell is countered (lockstep twin:
    // apply_one's free-cast recursion). The card goes to its owner's graveyard; a copy just ceases to exist.
    if (nullstone_countered)
    {
        for (auto sit = state.stack.end(); sit != state.stack.begin(); )
        {
            --sit;
            if (sit->type != StackEntry::EntryType::Spell || sit->source.m_number != card.m_number) { continue; }
            const bool copy = sit->is_copy;
            Card countered = sit->source;
            const int owner = sit->controller_index;
            state.stack.erase(sit);
            if (!copy) { EnterCardOwnersGraveyard(state, owner, std::move(countered)); }
            break;
        }
        if (g_play_event_sink)
        { EmitPlayEvent(state.turn_number, "counter", def->card.m_name.str() + " is countered (first noncreature spell this turn)"); }
    }
    return true;
}

bool ResolveScepterCastCopy(GameState& state, int controller, const Card& imprinted)
{
    // The ability can resolve even when its copy has no legal cast. Do not offer
    // a human an impossible cast choice (Searing Blaze without a creature target).
    const CardDefinition* imprinted_def = CardDatabase::Instance().LookupCached(imprinted);
    if (imprinted_def == nullptr || !FreeCastHasLegalTargets(state, controller, *imprinted_def)
        || state.casts_remaining_this_turn == 0) { return true; }
    // The copy's "you may cast" is NOT offered to a human (USER 2026-12-13: "the decision whether to
    // cast the spell should be disabled for the time being. The only case I can imagine wanting to
    // do that is if the board changed in between the activation and the cast. None is relevant to
    // goldfishing."). Nothing can change between activating and resolving here, and a legal cast was
    // just checked above, so the copy is always cast -- as the autonomous engine always did. References
    // that recorded the old "cast copy" answer replay through viewer_protocol_check's deletion skip.
    const std::size_t prior_stack = state.stack.size();
    if (!EffectHandler::PushFreeCast(state, imprinted, controller,
                                     /*push_triggers=*/true, /*sac_victim_id=*/0,
                                     std::string{}, /*cast_copy=*/true))
    { return true; }  // no legal target or cast permission: the copy ceases to exist
    while (state.stack.size() > prior_stack)
    {
        StackEntry entry = std::move(state.stack.back());
        state.stack.pop_back();
        const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
        if (def != nullptr) { EffectHandler::Resolve(state, entry, *def); }
        if (SelfHasLostUnderModel(state)) { break; }
    }
    return true;
}

// ==== CIPHER (CR 702.99; declarations and contracts in SpellEffects.h) =============================================

namespace
{
int BattlefieldIndexOf(const GameState& state, int number)
{
    for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
    { if (state.battlefield[static_cast<std::size_t>(bi)].card.m_number == number) { return bi; } }
    return -1;
}
bool HumanAsks() { return g_play_target_chooser != nullptr && !g_tap_speculating; }
// Ask the viewer over the engine's own legal list. Returns the picked battlefield indices (validated against it).
std::vector<int> AskCipherTargets(const GameState& state, const CardDefinition& def, int controller, int max_targets,
                                  const CipherPrompt& prompt, const std::vector<int>& dflt)
{
    struct Bind
    {
        const CipherPrompt* old = t_cipher_prompt;
        explicit Bind(const CipherPrompt* p) { t_cipher_prompt = p; }
        ~Bind() { t_cipher_prompt = old; }
    } bind(&prompt);
    std::vector<ChosenTarget> heur;
    for (int bi : dflt) { heur.push_back({ 1, bi, 0 }); }
    std::vector<int> out;
    for (const ChosenTarget& t : (*g_play_target_chooser)(state, def, controller, max_targets, 0, heur))
    {
        if (t.kind == 1 && std::find(prompt.legal.begin(), prompt.legal.end(), t.index) != prompt.legal.end())
        { out.push_back(t.index); }
    }
    return out;
}
void PruneCipherLinks(GameState& state)   // the encoding lasts only while the creature stays (CR 702.99c)
{
    std::erase_if(state.cipher_links, [&state](const GameState::CipherLink& l)
    { return BattlefieldIndexOf(state, l.host_number) < 0; });
}
}   // namespace

std::vector<CopyTokenCand> CopyTokenCandidates(const GameState& state, int controller, bool include_hand, int skip_number)
{
    std::vector<CopyTokenCand> out;
    // Identity classes: a token copies only the copiable values (CR 707.2), so same name + printed P/T is one option.
    auto add = [&out](const Card& c, int number, bool in_hand)
    {
        for (const CopyTokenCand& e : out)
        { if (e.card->m_name == c.m_name && e.card->m_power == c.m_power && e.card->m_toughness == c.m_toughness) { return; } }
        out.push_back({ number, &c, in_hand });
    };
    for (const Permanent& p : state.battlefield)
    {
        if (!p.card.IsCreature() && !p.is_animated && !p.card.HasType(CardType::Artifact)) { continue; }
        if (SpellCanTargetPermanent(state, controller, p)) { add(p.card, p.card.m_number, false); }
    }
    if (include_hand)
    {
        for (const Card& c : state.players[static_cast<std::size_t>(controller)].hand)
        {
            const Card& k = ZoneCard(c);   // a hand card is a name-only placeholder
            if (c.m_number == skip_number || k.IsLand()) { continue; }
            if (k.IsCreature() || k.HasType(CardType::Artifact)) { add(k, c.m_number, true); }
        }
    }
    if (!HumanPlayActive() && !DecisionUnpruned()) { ResolveProvider(state).RestrictCopyTokenTargets(state, controller, out); }
    return out;
}

void ResolveCipherSpellEffect(GameState& state, int controller, const CardDefinition& def, int target_number)
{
    const CardParams& pp = def.params;
    if (pp.etb_untap_lands > 0)
    {
        // Hidden Strings: "you may tap or untap target permanent, then ... another target permanent". Tapping is worth
        // nothing against a passive opponent and only our lands give anything untapped, so the engine untaps lands
        // (the shared highest-yield untap, whose mana the tap-ahead credits). A human picks any two permanents.
        if (HumanAsks())
        {
            CipherPrompt ask;
            std::vector<std::pair<int, int>> lands;   // (-yield, index)
            for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
            {
                const Permanent& p = state.battlefield[static_cast<std::size_t>(bi)];
                if (!SpellCanTargetPermanent(state, controller, p)) { continue; }
                ask.legal.push_back(bi);
                const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
                if (d && p.controller_index == controller && p.tapped && p.card.IsLand())
                { lands.emplace_back(-PermanentManaYield(state, p, *d), bi); }
            }
            ask.desc = "untapped if it is tapped, tapped if it is untapped";
            std::stable_sort(lands.begin(), lands.end());
            std::vector<int> dflt;
            for (const auto& l : lands) { if (static_cast<int>(dflt.size()) < pp.etb_untap_lands) { dflt.push_back(l.second); } }
            std::sort(dflt.begin(), dflt.end());
            const std::vector<int> picked = AskCipherTargets(state, def, controller, pp.etb_untap_lands, ask, dflt);
            for (int bi : picked)
            { Permanent& p = state.battlefield[static_cast<std::size_t>(bi)]; p.tapped = !p.tapped; }
        }
        else { EtbUntapLands(state, controller, pp.etb_untap_lands); }
    }
    if (pp.copy_token_target_artifact_creature)
    {
        int bi = target_number > 0 ? BattlefieldIndexOf(state, target_number) : -1;
        if (bi < 0 && target_number > 0)
        {
            // A same-plan hand target: the plan cast a copy of that NAME, not necessarily that card number.
            for (const Card& c : state.players[static_cast<std::size_t>(controller)].hand)
            {
                if (c.m_number != target_number) { continue; }
                for (int k = 0; k < static_cast<int>(state.battlefield.size()) && bi < 0; ++k)
                { if (state.battlefield[static_cast<std::size_t>(k)].card.m_name == c.m_name) { bi = k; } }
                break;
            }
        }
        if (bi < 0)
        {
            std::vector<CopyTokenCand> cands = CopyTokenCandidates(state, controller, /*include_hand=*/false, 0);
            // Human play lists every legal target; the prompt's default is still the provider's first pick.
            if (HumanPlayActive()) { ResolveProvider(state).RestrictCopyTokenTargets(state, controller, cands); }
            if (!cands.empty()) { bi = BattlefieldIndexOf(state, cands.front().number); }
        }
        if (bi >= 0 && HumanAsks())
        {
            CipherPrompt ask;
            ask.min_targets = 1;
            ask.desc = "copied: you create a token that's a copy of it";
            for (int k = 0; k < static_cast<int>(state.battlefield.size()); ++k)
            {
                const Permanent& p = state.battlefield[static_cast<std::size_t>(k)];
                if ((p.card.IsCreature() || p.is_animated || p.card.HasType(CardType::Artifact))
                    && SpellCanTargetPermanent(state, controller, p)) { ask.legal.push_back(k); }
            }
            const std::vector<int> picked = AskCipherTargets(state, def, controller, 1, ask, { bi });
            if (!picked.empty()) { bi = picked.front(); }
        }
        if (bi >= 0)
        {
            const Card src = state.battlefield[static_cast<std::size_t>(bi)].card;   // by value: the create reallocates
            if (g_play_event_sink)
            { EmitPlayEvent(state.turn_number, "token", def.card.m_name.str() + ": token copy of " + src.m_name.str()); }
            // Enter watchers fire; the token's OWN enter trigger does not (CreateTokenCopyOfCard). No target in the
            // Cipher deck has one -- a list that adds such a card owes FireOwnEtbTriggers here.
            CreateTokenCopyOfCard(state, controller, src);
        }
    }
    if (pp.tap_freeze_opponent_creature)
    {
        std::vector<int> legal;
        int best = -1;
        for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
        {
            const Permanent& p = state.battlefield[static_cast<std::size_t>(bi)];
            if (p.controller_index == controller || !(p.card.IsCreature() || p.is_animated)
                || !SpellCanTargetPermanent(state, controller, p)) { continue; }
            legal.push_back(bi);
            if (best < 0) { best = bi; }   // which one is inert: the goldfish opponent never attacks or blocks
        }
        if (best >= 0 && HumanAsks())
        {
            const CipherPrompt ask{ legal, "tapped, and it doesn't untap during its controller's next untap step", 1 };
            const std::vector<int> picked = AskCipherTargets(state, def, controller, 1, ask, { best });
            if (!picked.empty()) { best = picked.front(); }
        }
        if (best >= 0)
        {
            state.battlefield[static_cast<std::size_t>(best)].tapped = true;
            state.battlefield[static_cast<std::size_t>(best)].skip_next_untap = true;
        }
    }
}

bool EncodeCipherCard(GameState& state, int controller, const CardDefinition& def, const Card& physical)
{
    PruneCipherLinks(state);
    int host = ResolveProvider(state).CipherHost(state, controller);
    if (HumanAsks())
    {
        CipherPrompt ask;
        ask.desc = "encoded with " + def.card.m_name.str() + " (no target = the card goes to the graveyard)";
        for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
        {
            const Permanent& p = state.battlefield[static_cast<std::size_t>(bi)];
            if (p.controller_index == controller && (p.card.IsCreature() || p.is_animated)) { ask.legal.push_back(bi); }
        }
        if (ask.legal.empty()) { return false; }
        const std::vector<int> picked = AskCipherTargets(state, def, controller, 1, ask,
                                                         host >= 0 ? std::vector<int>{ host } : std::vector<int>{});
        host = picked.empty() ? -1 : picked.front();
    }
    if (host < 0) { return false; }
    const Permanent& h = state.battlefield[static_cast<std::size_t>(host)];
    if (g_play_event_sink)
    {
        EmitPlayEvent(state.turn_number, "cipher", def.card.m_name.str() + " exiled, encoded on " + h.card.m_name.str());
    }
    state.cipher_links.push_back({ physical, h.card.m_number });
    state.exile.push_back(physical);
    return true;
}

void FireCombatDamageCipher(GameState& state, int controller, const std::vector<int>& connectors)
{
    if (state.cipher_links.empty()) { return; }
    // The triggers of this damage event, taken before anything resolves: an encoding made while they resolve did not
    // trigger. The controller orders them (CR 603.3b): copy makers first -- a new Tower or Reservoir sees every later
    // cast, and a cipher copy never removes anything, so no other order gains -- then encode order.
    std::vector<Card> triggers;
    for (const bool makers : { true, false })
    {
        for (int bi : connectors)
        {
            if (bi < 0 || bi >= static_cast<int>(state.battlefield.size())) { continue; }
            const int host = state.battlefield[static_cast<std::size_t>(bi)].card.m_number;
            for (const GameState::CipherLink& l : state.cipher_links)
            {
                if (l.host_number != host) { continue; }
                const CardDefinition* d = CardDatabase::Instance().LookupCached(l.card);
                if (d != nullptr && d->params.copy_token_target_artifact_creature == makers) { triggers.push_back(l.card); }
            }
        }
    }
    for (const Card& encoded : triggers)
    {
        if (state.players[0].life <= 0 || state.players[1].life <= 0 || SelfHasLostUnderModel(state)) { return; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(encoded);
        // The searched target of a copied Stolen Identity: the next ordinal of the combat-time pin, a RANK into the
        // candidates as they stand now (Plan::combat_dig_choice; the dig triggers' convention). Always a legal cast is
        // made ("may"): every one is free, and no cast in this deck can hurt its caster.
        int target = 0;
        if (d->params.copy_token_target_artifact_creature)
        {
            const int rank = CombatDigRankAt(state.scripted_combat_dig, 0);
            state.scripted_combat_dig = CombatDigPinShift(state.scripted_combat_dig);
            std::vector<CopyTokenCand> cands = CopyTokenCandidates(state, controller, /*include_hand=*/false, 0);
            if (HumanPlayActive()) { ResolveProvider(state).RestrictCopyTokenTargets(state, controller, cands); }   // the prompt's default
            if (!cands.empty())
            {
                target = cands[static_cast<std::size_t>(std::clamp(rank, 0, static_cast<int>(cands.size()) - 1))].number;
            }
        }
        const std::size_t prior_stack = state.stack.size();
        if (!EffectHandler::PushFreeCast(state, encoded, controller, /*push_triggers=*/true, /*sac_victim_id=*/0,
                                         std::string{}, /*cast_copy=*/true))
        { continue; }   // no legal target: the copy is not cast (CR 601.2c)
        if (target > 0)
        {
            for (std::size_t i = prior_stack; i < state.stack.size(); ++i)
            { if (state.stack[i].type == StackEntry::EntryType::Spell) { state.stack[i].enchant_target = target; break; } }
        }
        while (state.stack.size() > prior_stack)
        {
            StackEntry entry = std::move(state.stack.back());
            state.stack.pop_back();
            const CardDefinition* ed = CardDatabase::Instance().LookupCached(entry.source);
            if (ed != nullptr) { EffectHandler::Resolve(state, entry, *ed); }
            if (SelfHasLostUnderModel(state)) { break; }
        }
    }
}

// MOSSWORT BRIDGE's free play of a hidden SPELL (ResolveHideawayPlay, SpellEffects.h, has checked the power condition,
// the cast's legality and the Irencrag budget; it owns the land half and the link). The card itself leaves exile and is
// CAST without paying its mana cost (CR 601: a real cast -- counted, FireOnCastTriggers + prowess inside PushFreeCast, so
// Forgotten Ancient's counter and Garruk, Caller of Beasts' emblem trigger), its searched pins ride its own stack entry
// (the free Aura's host, the ETB choice, Indrik Stomphowler's DA<n> pin -- unpinned = the resolution defaults, the
// beyond-horizon playout), and everything it put on the stack resolves inline, as the Scepter copy does. Returns false
// (the card back in exile at its place, the link kept) when the cast is refused after all.
bool ResolveHideawayFreeCast(GameState& state, int controller, int number, int enchant_target, int etb_kx,
                             const std::string& tutor_target)
{
    const auto it = std::find_if(state.exile.begin(), state.exile.end(),
                                 [number](const Card& c) { return c.m_number == number; });
    if (number <= 0 || it == state.exile.end()) { return false; }
    const Card card = *it;
    const std::ptrdiff_t pos = it - state.exile.begin();
    state.exile.erase(it);
    const std::size_t prior_stack = state.stack.size();
    if (!EffectHandler::PushFreeCast(state, card, controller, /*push_triggers=*/true, /*sac_victim_id=*/0, tutor_target))
    {
        state.exile.insert(state.exile.begin() + pos, card);
        return false;
    }
    for (std::size_t i = prior_stack; i < state.stack.size(); ++i)
    {
        StackEntry& se = state.stack[i];
        if (se.type != StackEntry::EntryType::Spell || se.source.m_number != number) { continue; }
        if (enchant_target > 0) { se.enchant_target = enchant_target; }
        if (etb_kx >= 1) { se.chosen_x = etb_kx; }
        break;
    }
    while (state.stack.size() > prior_stack)
    {
        StackEntry entry = std::move(state.stack.back());
        state.stack.pop_back();
        const CardDefinition* def = CardDatabase::Instance().LookupCached(entry.source);
        if (def != nullptr) { EffectHandler::Resolve(state, entry, *def); }
        if (SelfHasLostUnderModel(state)) { break; }
    }
    return true;
}

// BRING TO LIGHT (executor; rollout + human real path twin: apply_one's do_converge_tutor). The search
// (PerformTutorExileForFreeCast, cap = entry.converge, a free cast's -1 reading 0) exiles the found card; it is then
// CAST without paying its mana cost as part of this resolution (ruling 2015-08-25: timing ignored) when it can be
// (ConvergeTutorFoundCastable) and the pin takes (a pinned "|-" declines; unpinned = TakeFreeCast), else it stays
// exiled. The free spell carries the pin's inner tutor_target and Bring to Light's enchant_target / player_target,
// and everything it puts on the stack resolves inline (the ResolveHideawayFreeCast shape). The plan's index tutor pin
// (g_scripted_tutor_choice) is held aside across it: a nested Grim Tutor resolves on its own NAME pin.
static void ResolveConvergeTutorSpell(GameState& state, const StackEntry& entry, const CardDefinition& def)
{
    const int me = entry.controller_index;
    const ConvergeTutorPin pin = DecodeConvergeTutorPin(entry.tutor_target);
    Card found;
    if (!PerformTutorExileForFreeCast(state, me, def, std::max(0, entry.converge),
                                      pin.fail ? std::string(kTutorDeclineTarget) : pin.found,
                                      /*human_repick=*/true, found))
    { return; }
    const CardDefinition* fd = CardDatabase::Instance().LookupCached(found);
    // ...and a found Last Stand needs ITS planned creature target (CR 601.2c; PerLandTypeCastLegal -- lockstep with
    // the rollout's twin below, whose recursion would refuse it in apply_one's guard; review 2026-12-24).
    const bool castable = fd != nullptr && ConvergeTutorFoundCastable(state, me, *fd)
        && PerLandTypeCastLegal(state, me, fd->params, entry.enchant_target,
                                HumanPlayActive() || g_play_target_chooser != nullptr);
    bool take = castable && (pin.pinned ? !pin.decline : ResolveProvider(state).TakeFreeCast(state, me, *fd));
    if (castable && g_play_free_cast_chooser)
    {
        std::vector<Card> cands{ found };
        take = ((*g_play_free_cast_chooser)(state, me, def.card.m_name.str(), cands, take ? 0 : -1,
                                            std::vector<std::string>{}) == 0);
    }
    if (!take) { state.exile.push_back(found); return; }
    const int saved_pick = g_scripted_tutor_choice;
    g_scripted_tutor_choice = -1;
    const std::size_t prior_stack = state.stack.size();
    if (!EffectHandler::PushFreeCast(state, found, me, /*push_triggers=*/true, /*sac_victim_id=*/0, pin.inner))
    {
        state.exile.push_back(found);
        g_scripted_tutor_choice = saved_pick;
        return;
    }
    for (std::size_t i = prior_stack; i < state.stack.size(); ++i)
    {
        StackEntry& se = state.stack[i];
        if (se.type != StackEntry::EntryType::Spell || se.source.m_number != found.m_number) { continue; }
        se.enchant_target = entry.enchant_target;
        // An unpinned discard spell targets the opponent (the target it is printed for); a pin carries its own.
        se.player_target = (!pin.pinned && IsDiscardTargetPlayerSpell(fd->params)) ? 1 : entry.player_target;
        break;
    }
    while (state.stack.size() > prior_stack)
    {
        StackEntry e = std::move(state.stack.back());
        state.stack.pop_back();
        const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
        if (d != nullptr) { EffectHandler::Resolve(state, e, *d); }
        if (SelfHasLostUnderModel(state)) { break; }
    }
    g_scripted_tutor_choice = saved_pick;
}

std::optional<StackEntry> EffectHandler::MakeAscensionCopy(GameState& state,
    const StackEntry& original, const CardDefinition& def)
{
    const int controller = original.controller_index;
    if (g_play_free_cast_chooser)
    {
        const std::vector<Card> offered{original.source};
        const std::vector<std::string> walked;
        if ((*g_play_free_cast_chooser)(state, controller,
                "Pyromancer Ascension (copy spell)", offered, 0, walked) < 0)
        { return std::nullopt; }
    }
    StackEntry copy = original;
    copy.is_copy = true;  // put onto the stack; never cast
    copy.cast_from_hand = false;
    if (FixedTargetedBurn(def))
    {
        FixedBurnPin pin;
        if (!PrepareFixedBurnPin(state, controller, def, original.tutor_target, pin)
            && !PrepareFixedBurnPin(state, controller, def, "", pin))
        { return std::nullopt; }
        copy.tutor_target = EncodeFixedBurnPin(pin);
    }
    return copy;
}

bool EffectHandler::ResolveTriggered(GameState& state, const StackEntry& entry,
                                     const CardDefinition& def)
{
    switch (entry.trigger_kind)
    {
        case StackEntry::TriggerKind::InstantSorceryDamageEachOpponent:
        {
            const int index = BattlefieldIndexOfNumber(state,entry.source.m_number);
            const bool creature = index < 0 ? entry.chosen_x != 0
                : state.battlefield[index].card.IsCreature() || state.battlefield[index].is_animated;
            DealEachOpponentAbilityDamage(state, entry.controller_index, def,
                def.params.cast_trigger_instant_sorcery_damage_each_opponent, creature ? 1 : 0); return true;
        }
        case StackEntry::TriggerKind::RingTemptation:
            ResolveRingTemptation(state,{entry.controller_index,entry.source,InternedName(entry.tutor_target),entry.scry_pin}); return true;
        case StackEntry::TriggerKind::RingAttackLoot:
            ResolveRingAttackLoot(state,entry.controller_index,std::atoi(entry.tutor_target.c_str())); return true;
        case StackEntry::TriggerKind::RingScry:
        {
            const ScriptedTopChoice pin(entry.scry_pin);
            ScryTopForPlayer(state,entry.chosen_x.value_or(3),entry.source.m_name.str(),entry.controller_index); return true;
        }
        case StackEntry::TriggerKind::NextTurnUpkeepDraw:
            ResolveNextTurnUpkeepDraw(state, entry.controller_index); return true;
        case StackEntry::TriggerKind::InstantSorceryTokens:
        {
            auto keywords = def.params.cast_token_keywords;
            if (def.params.created_token_haste) { keywords.push_back("Haste"); }
            CreateTokens(state, entry.controller_index, def.params.cast_trigger_instant_sorcery_tokens,
                def.params.cast_token_power, def.params.cast_token_toughness, def.params.cast_token_subtypes,
                def.params.created_token_color, keywords, def.params.cast_token_name);
            return true;
        }
        case StackEntry::TriggerKind::UpkeepTriad:
            ResolveTriadUpkeepTrigger(state, entry);    return true;
        case StackEntry::TriggerKind::GraveyardShuffle:
            if (entry.player_target < 0 || entry.player_target > 2) { return false; }
            PerformGraveyardShuffle(state, entry.player_target); return true;
        case StackEntry::TriggerKind::DeclaredAnnihilator:
        case StackEntry::TriggerKind::DeclaredExileTop:
        {
            const int count = entry.chosen_x.value_or(-1);
            if (entry.controller_index != 0 || entry.source.m_number <= 0 || count <= 0) { return false; }
            const bool annihilator = entry.trigger_kind == StackEntry::TriggerKind::DeclaredAnnihilator;
            const DeclaredAttackTriggers captured{{entry.source,entry.player_target,
                annihilator ? count : 0,annihilator ? 0 : count}};
            if (!DeclaredAttackTriggerHeadsLegal(state,captured)) { return false; }
            if (annihilator)
            {
                std::vector<int> no_borrowed_attackers;
                ApplyAnnihilatorToDeclaredHeads(state,entry.controller_index,no_borrowed_attackers,captured);
            }
            else { ApplyDeclaredAttackExileDefenderTop(state,entry.controller_index,captured); }
            return true;
        }
        case StackEntry::TriggerKind::Cascade:
            ResolveCascadeTrigger(state, entry, def);   return true;
        case StackEntry::TriggerKind::Ripple:
            ResolveRippleTrigger(state, entry, def);    return true;
        case StackEntry::TriggerKind::EtbExileFreeCast:
            ResolveEtbExileFreeCast(state, entry, def); return true;
        case StackEntry::TriggerKind::Demonstrate:
            ResolveDemonstrate(state, entry, def);      return true;
        case StackEntry::TriggerKind::AscensionCopy:
        {
            // The trigger follows the spell object, not a card in a zone. If that spell left
            // the stack before this trigger resolved, there is nothing left to copy.
            const StackEntry* original = nullptr;
            for (auto it = state.stack.rbegin(); it != state.stack.rend(); ++it)
            {
                if (it->type == StackEntry::EntryType::Spell
                    && it->source.m_number == entry.source.m_number
                    && it->source.m_name == entry.source.m_name)
                { original = &*it; break; }
            }
            if (!original) { return true; }
            auto copy = MakeAscensionCopy(state, *original, def);
            if (copy) { state.stack.push_back(std::move(*copy)); }
            return true;
        }
        case StackEntry::TriggerKind::KrarkCoin:
        {
            Card krark;
            krark.m_name = "Krark, the Thumbless";
            krark.RehashName();
            krark.m_number = entry.enchant_target;
            const bool won = FlipCoin(state, entry.controller_index, krark);
            for (int i = static_cast<int>(state.stack.size()) - 1; i >= 0; --i)
            {
                StackEntry& original = state.stack[static_cast<std::size_t>(i)];
                if (original.type != StackEntry::EntryType::Spell || original.is_copy
                    || original.source.m_number != entry.source.m_number) { continue; }
                if (won)
                {
                    StackEntry copy = original;
                    copy.is_copy = true;
                    copy.casting_announcement = false;
                    // Krark permits new targets for the copy. Fiery Gambit is the
                    // creature-targeted spell in this deck; offer the live board.
                    if (def.params.fiery_gambit && g_play_target_chooser)
                    {
                        std::vector<ChosenTarget> suggested;
                        for (int bi = 0; bi < static_cast<int>(state.battlefield.size()); ++bi)
                        {
                            if (state.battlefield[static_cast<std::size_t>(bi)].card.m_number
                                == copy.enchant_target)
                            { suggested.push_back({1, bi, 0}); break; }
                        }
                        const auto picked = (*g_play_target_chooser)(state, def,
                            entry.controller_index, 1, 3, suggested);
                        if (!picked.empty() && picked[0].kind == 1
                            && picked[0].index >= 0
                            && picked[0].index < static_cast<int>(state.battlefield.size())
                            && state.battlefield[static_cast<std::size_t>(picked[0].index)].card.IsCreature())
                        {
                            copy.targets.clear();
                            Target t;
                            t.type = Target::Type::Permanent;
                            t.permanent_index = picked[0].index;
                            copy.targets.push_back(t);
                            copy.enchant_target = state.battlefield[static_cast<std::size_t>(picked[0].index)].card.m_number;
                        }
                    }
                    if (def.params.draw_target_player && g_play_target_chooser)
                    {
                        for (Target& t : copy.targets)
                        {
                            if (t.type != Target::Type::Player) { continue; }
                            const auto picked = (*g_play_target_chooser)(state, def,
                                entry.controller_index, 1, 0,
                                { ChosenTarget{ 0, t.player_index, 0 } });
                            if (!picked.empty() && picked[0].kind == 0
                                && (picked[0].index == entry.controller_index
                                    || picked[0].index == 1 - entry.controller_index))
                            { t.player_index = picked[0].index; }
                            break;
                        }
                    }
                    state.stack.push_back(std::move(copy));
                }
                else
                {
                    Card returned = original.source;
                    returned.m_is_staged = false;
                    state.stack.erase(state.stack.begin() + i);
                    EnterHand(state, entry.controller_index, returned, HandEntryReason::Bounce);
                }
                break;
            }
            return true;
        }
        case StackEntry::TriggerKind::ExtraTurn:
            ResolveCastTriggerExtraTurn(state, entry.source.m_name.str()); return true;
        case StackEntry::TriggerKind::CastTeamPump:
            ResolveCastTriggerTeamPump(state, entry.controller_index, def.params.cast_trigger_team_pump_power,
                                       def.params.cast_trigger_team_pump_tough, entry.source.m_name.str());
            return true;
        case StackEntry::TriggerKind::CastDraw:
            ResolveCastTriggerDraw(state, entry.controller_index, def.params.cast_trigger_draw, entry.source.m_name.str());
            return true;
        case StackEntry::TriggerKind::CastExileTargets:
        case StackEntry::TriggerKind::CastDestroyTarget:
        {
            std::vector<int> nums;
            for (const Target& t : entry.targets) { nums.push_back(t.permanent_index); }
            ResolveCastTriggerTargets(state, entry.controller_index, entry.source.m_name.str(), nums,
                                      entry.trigger_kind == StackEntry::TriggerKind::CastDestroyTarget);
            return true;
        }
        default:                                        return true;
    }
}

void EffectHandler::ResolveCascadeTrigger(GameState& state, const StackEntry& entry,
                                          const CardDefinition& def)
{
    std::vector<int> seen_nums; std::vector<std::string> seen_names;
    Card hit;
    const bool have = WalkCascadeExile(state, entry.controller_index,
                                       def.params.cascade_max_mv, hit,
                                       &seen_nums, &seen_names);
    // Viewer/log visibility: the exile walk + the hit (historically cascade emitted nothing,
    // which left the deck's core engine invisible in the play viewer). Non-hits = "bottomed".
    std::vector<int> kept;
    if (have) { kept.push_back(hit.m_number); }
    std::vector<int> bottomed;
    for (int n : seen_nums) { if (!have || n != hit.m_number) { bottomed.push_back(n); } }
    EmitReveal(state.turn_number, def.card.m_name.str() + " (cascade)",
               seen_nums, seen_names, kept, bottomed);
    if (!have) { return; }
    // "You may cast it": provider-owned default (DecisionProvider::TakeFreeCast, Generic =
    // always take -- disclosed in Stage 6a), human chooser overrides at real resolution. A
    // decline, or a cast a restriction forbids, bottoms the hit under the walked cards.
    // A hit that cannot be cast (FreeCastHasLegalTargets: no legal target, CR 601.2c) is not offered
    // and goes to the bottom with the walked cards, as a declined one (CR 702.85a).
    const CardDefinition* hd = CardDatabase::Instance().LookupCached(hit);
    const bool castable = hd != nullptr && FreeCastHasLegalTargets(state, entry.controller_index, *hd);
    bool take = castable && ResolveProvider(state).TakeFreeCast(state, entry.controller_index, *hd);
    if (castable && g_play_free_cast_chooser)
    {
        std::vector<Card> cands{ hit };
        take = ((*g_play_free_cast_chooser)(state, entry.controller_index,
                                            def.card.m_name.str() + " (cascade)", cands,
                                            take ? 0 : -1,
                                            WalkedNonHitNames(seen_nums, seen_names,
                                                              hit.m_number)) == 0);
    }
    if (!take || !PushFreeCast(state, hit, entry.controller_index))
    {
        state.players[entry.controller_index].library.push_back(hit);
    }
}

// RIPPLE (Thrumming Stone; Shadowborn INT-3) -- the executor's trigger. Every choice comes from the shared
// RippleResolveTrigger (SpellEffects.h "RIPPLE"), exactly as the rollout's handler takes them. The taken
// cards are ALL cast first (PushFreeCast with deferred triggers, additional costs paid, a free tutor's pick
// on its stack entry), then their own cast triggers are pushed in cast order -- so the stack reads
// [.., S2, S3, R2, R3] and every reveal of the new spells' chains happens before any of them resolves
// (the rollout realises the same order). A card that cannot be cast after all goes to the bottom.
void EffectHandler::ResolveRippleTrigger(GameState& state, const StackEntry& entry, const CardDefinition& def)
{
    // "Directly above its own spell" (F2): the entry now on top (this trigger has been popped) is the
    // spell that put it there -- same card number, a Spell.
    const bool adjacent = !state.stack.empty()
        && state.stack.back().type == StackEntry::EntryType::Spell
        && state.stack.back().source.m_number == entry.source.m_number;
    const int me = entry.controller_index;
    std::vector<Card> taken = RippleResolveTrigger(state, me, def, entry.enchant_target, adjacent);
    std::vector<std::pair<const CardDefinition*, int>> cast_defs;   // (definition, the cast copy's number)
    for (Card& c : taken)
    {
        const CardDefinition* md = CardDatabase::Instance().LookupCached(c);
        if (md == nullptr) { state.players[static_cast<std::size_t>(me)].library.push_back(c); continue; }
        const int victim = SacCreatureCostFoldsByReadiness(md->params) ? RippleNextFreeVictimId(state, me) : 0;
        const std::string tut = IsLibraryTutor(md->params) ? RippleNextFreeTutorTarget(state) : std::string{};
        if (!PushFreeCast(state, c, me, /*push_triggers=*/false, victim, tut))
        { state.players[static_cast<std::size_t>(me)].library.push_back(c); continue; }
        cast_defs.emplace_back(md, c.m_number);
        if (SelfHasLostUnderModel(state)) { return; }
    }
    for (const auto& cd : cast_defs) { PushCastTriggers(state, *cd.first, me, cd.second); }
}

void EffectHandler::ResolveEtbExileFreeCast(GameState& state, const StackEntry& entry,
                                            const CardDefinition& def)
{
    // Breaching Dragonstorm: exile until the first nonland (NO mana-value bound on the walk);
    // the walked LANDS stay in state.exile permanently (WalkExileUntilNonland).
    std::vector<int> seen_nums; std::vector<std::string> seen_names;
    Card found;
    const bool have = WalkExileUntilNonland(state, entry.controller_index, found,
                                            &seen_nums, &seen_names);
    std::vector<int> kept;
    if (have) { kept.push_back(found.m_number); }
    // Explicit dispositions: the walked lands are in NEITHER kept nor bottomed (they stay in
    // exile permanently -- this card's signature behaviour), which the default derivation
    // would render as a bare name. Say it outright in the history line.
    std::vector<std::string> disp;
    for (std::size_t i = 0; i < seen_nums.size(); ++i)
    { disp.push_back(have && seen_nums[i] == found.m_number ? "found" : "stays in exile"); }
    EmitReveal(state.turn_number, def.card.m_name.str() + " (exile until nonland)",
               seen_nums, seen_names, kept, std::vector<int>{}, disp);
    if (!have) { return; }
    const CardDefinition* fd = CardDatabase::Instance().LookupCached(found);
    const int mv = fd ? fd->card.m_mana_cost.ManaValue() : found.m_mana_cost.ManaValue();
    // The MV gate bounds only the free cast, not the walk (oracle constant, 8 here).
    bool take = (mv <= def.params.etb_exile_free_cast_max_mv);
    // ...and a hit with no legal target cannot be cast at all (FreeCastHasLegalTargets): to hand.
    if (take && fd)
    {
        take = FreeCastHasLegalTargets(state, entry.controller_index, *fd)
            && ResolveProvider(state).TakeFreeCast(state, entry.controller_index, *fd);
    }
    if (take && g_play_free_cast_chooser)
    {
        std::vector<Card> cands{ found };
        take = ((*g_play_free_cast_chooser)(state, entry.controller_index,
                                            def.card.m_name.str(), cands, 0,
                                            WalkedNonHitNames(seen_nums, seen_names,
                                                              found.m_number)) == 0);
    }
    // "If you don't, put that card into your hand."
    if (!take || !PushFreeCast(state, found, entry.controller_index))
    {
        EnterHand(state, entry.controller_index, found, HandEntryReason::Reveal);
    }
}

void EffectHandler::ResolveDemonstrate(GameState& state, const StackEntry& entry,
                                       const CardDefinition& def)
{
    // "You may copy this spell." Provider default (copy), human chooser overrides.
    bool copy = ResolveProvider(state).DemonstrateCopy(state, entry.controller_index, def);
    if (g_play_demonstrate_chooser)
    { copy = (*g_play_demonstrate_chooser)(state, entry.controller_index, def.card, copy); }
    if (!copy) { return; }
    // The copy is NOT cast (CR 707.10): no cast triggers, no cast counters. Pushed above the
    // original (this trigger sat above it), so it resolves first (2021-04-16 ruling), then
    // ceases to exist (StackEntry::is_copy -> MoveToGraveyard skips it).
    StackEntry ce;
    ce.type             = StackEntry::EntryType::Spell;
    ce.source           = entry.source;
    ce.controller_index = entry.controller_index;
    ce.is_copy          = true;
    state.stack.push_back(std::move(ce));
    // Opponent's half ("choose an opponent to also copy it" -- exactly one opponent exists).
    // Their copy walks THEIR library, so it is modelled only when they actually have one
    // (opponent_library_dealt; no current demonstrate deck deals one -- live machinery behind
    // an engine boundary, not a card gap). Pushed AFTER ours -> resolves FIRST (APNAP: the
    // active player's copy entered the stack first). Their free cast is DECLINED inside
    // ResolveShuffleRevealFreecast (the passive opponent has no casting machinery; the hit
    // stays exiled, the oracle's decline disposition) -- disclosed in the bracket note.
    // Rollout twin: apply_one's demonstrate block runs the same walk before the CT payload.
    if (state.opponent_library_dealt)
    {
        StackEntry oe;
        oe.type             = StackEntry::EntryType::Spell;
        oe.source           = entry.source;
        oe.controller_index = 1 - entry.controller_index;
        oe.is_copy          = true;
        state.stack.push_back(std::move(oe));
    }
}

void EffectHandler::ResolveShuffleRevealFreecast(GameState& state, const StackEntry& entry,
                                                 const CardDefinition& def)
{
    // "Shuffle your library" -- through the CRN reshuffle (ShuffleAfterSearch), NEVER an
    // ad-hoc Shuffle(): the ordinal-keyed CRN is what keeps executor and rollout on the same
    // library (and the rollout twin makes the identical call).
    ShuffleAfterSearch(state, entry.controller_index);
    std::vector<int> seen_nums; std::vector<std::string> seen_names;
    Card found;
    const bool have = WalkRevealUntilNonland(state, entry.controller_index, found,
                                             &seen_nums, &seen_names);
    std::vector<int> kept;
    if (have) { kept.push_back(found.m_number); }
    std::vector<int> bottomed;
    for (int n : seen_nums) { if (!have || n != found.m_number) { bottomed.push_back(n); } }
    EmitReveal(state.turn_number,
               def.card.m_name.str()
                   + (entry.controller_index != state.active_player_index
                          ? " (opponent copy reveal)" : " (reveal)"),
               seen_nums, seen_names, kept, bottomed);
    if (!have) { return; }
    // The OPPONENT's demonstrate copy (ResolveDemonstrate pushes it with their controller
    // index): the walk above already ran on THEIR library; the free cast is declined by the
    // model -- the passive opponent has no casting machinery -- so the hit stays exiled (the
    // oracle's decline disposition). No provider/chooser consult: neither speaks for the
    // opponent. Disclosed in Creative Technique's bracket note.
    if (entry.controller_index != state.active_player_index)
    {
        state.exile.push_back(found);
        return;
    }
    const CardDefinition* fd = CardDatabase::Instance().LookupCached(found);
    // A hit with no legal target cannot be cast (FreeCastHasLegalTargets): not offered, stays exiled.
    const bool castable = fd != nullptr && FreeCastHasLegalTargets(state, entry.controller_index, *fd);
    bool take = castable && ResolveProvider(state).TakeFreeCast(state, entry.controller_index, *fd);
    if (castable && g_play_free_cast_chooser)
    {
        std::vector<Card> cands{ found };
        take = ((*g_play_free_cast_chooser)(state, entry.controller_index,
                                            def.card.m_name.str(), cands,
                                            take ? 0 : -1,
                                            WalkedNonHitNames(seen_nums, seen_names,
                                                              found.m_number)) == 0);
    }
    // A declined (or forbidden) hit STAYS EXILED -- the oracle's only alternative disposition.
    if (!take || !PushFreeCast(state, found, entry.controller_index))
    {
        state.exile.push_back(found);
    }
}
