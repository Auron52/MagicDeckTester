#include "EffectHandler.h"
#include "SpellEffects.h"
#include "OpponentDiscard.h"   // P20: the opponent-discard resolvers (lockstep with apply_one)
#include "ModalSpell.h"   // P4: ResolveModalSpell
#include "OpponentChoice.h"   // P8: Intuition / Gifts Ungiven / Fact or Fiction
#include "RolloutTouch.h"
#include "IndexCarry.h"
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
    rollout_touch::Record(entry.source.m_name.str());   // execution-trace: permanent's code runs on the battlefield
    Permanent perm;
    perm.card              = def.card;
    perm.card.m_number     = entry.source.m_number;  // preserve per-copy ID from cast
    perm.card.m_priv_hand = entry.source.m_priv_hand;   // nckeep: the same physical card (duel-nc.md 7.9.2)
    perm.card.m_public_known = entry.source.m_public_known;  // a revealed face-down spell stays known on entry
    perm.controller_index  = entry.controller_index;
    perm.owner_index       = entry.controller_index;
    perm.entered_this_turn = true;
    // Generator Servant: haste-tagged mana was spent on this creature spell -> "it gains haste until
    // end of turn" (the permanent it becomes; CR 611.2c). Lockstep twin: apply_one's creature-enter
    // branch (cast_haste_from_mana). false for every other entry -> byte-identical.
    if (entry.haste_from_mana) { perm.temp_haste = true; }
    // Sakashima's Protege: "You may have this creature enter as a copy of any permanent that
    // entered this turn." Replace the entering card with the chosen source's PRINTED card
    // (CR 706.2 copiable values -- no counters/attachments/temp pumps), keeping this cast's
    // m_number. The COPIED definition then drives enters-tapped/loyalty and, below, the enter
    // triggers -- so a copy of Breaching Dragonstorm re-fires its exile trigger. Lockstep twin:
    // apply_one's creature-enter branch makes the identical swap.
    const CardDefinition* edef = &def;
    if (def.params.EntersAsCopy())
    {
        // The searched pick rides entry.enchant_target (reused as the copy-source m_number, the
        // aura/trick precedent; -1 = searched decline, 0 = heuristic).
        const int src_bi = ChooseCopyEntrantIndex(state, entry.controller_index,
                                                  entry.enchant_target, def);
        if (src_bi >= 0)
        {
            // The shared swap (copiable card, E24's layer-4 strip, the Illusion exception, display provenance and the
            // sink-guarded history line). Lockstep: apply_one.
            ApplyEnterAsCopySwap(perm, state.battlefield[src_bi], def, entry.source.m_number, state.turn_number);
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(perm.card);
            if (cd) { edef = cd; }
        }
    }
    if (!def.params.kicked_base_name.empty())
    {
        if (def.params.kicked_etb_target_land_island)
        { perm.islandize_target = SelectIslandLandTarget(state, entry.enchant_target, entry.controller_index); }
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
    // the existing viewer badge code picks up). Mirrors the rollout's non-creature enter branch.
    if (edef->params.loyalty_start > 0)
    {
        perm.loyalty = edef->params.loyalty_start;
        perm.counters.Add(Counter{Counter::Type::Loyalty, edef->params.loyalty_start});
    }
    // FADING (CR 702.32, Saproling Burst): an ENTERS-WITH replacement, so it sits in this pre-push
    // window beside loyalty_start, and it goes through PutFadeCounters so Doubling Season doubles
    // it -- the same CR 121.6 / 614.1c rule devour relies on two clauses below. Lockstep with
    // TurnSolver's rollout enter branch.
    if (edef->params.fading_counters > 0)
    { PutFadeCounters(state, perm, edef->params.fading_counters); }
    // P14: an "Enchant player" Aura ENTERS ATTACHED to the cast's target player (CR 303.4a / 303.4f), so the
    // attachment is set in this pre-push window, before the enter cascade and the next SBA checkpoint read it
    // (Curse of Death's Hold's -1/-1 is live the instant it lands). StackEntry::player_target: 0 = the caster,
    // 1 = the opponent (AIEngine::CastSpellFromHand copies the plan's rider). Lockstep twin: apply_one's noncreature
    // enter branch. A player cannot become an illegal target in a two-player game short of the game ending, so the
    // CR 608.2b fizzle has no live case here. Inert for every other permanent.
    if (edef->params.enchant_player)
    { perm.chosen_player = static_cast<int8_t>(EnchantPlayerIndexForCast(entry.controller_index, entry.player_target)); }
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
    state.battlefield.push_back(perm);
    // CR 704.5m at the type change (a kicked Tide Shaper's Island, Harbinger of the Seas): the entrant stays last.
    // Rollout twin: apply_one's creature-enter branch.
    // NOT for an Aura (v12, S7__Merfolk__EE__02 r6 seq 91): an Aura is attached by the CALLER after this returns
    // (ResolveImpl's Aura branch, which runs this same sweep right after its attach, as the rollout's apply_one does).
    // Swept here, the still-unattached Spreading Seas was filed as an orphan by its own sweep, FireOwnEtbTriggers below
    // fired for whatever permanent was now last (no draw), and the caller attached THAT permanent (an opposing Parallax
    // Wave projection) to the Forest -- while the rollout, which never sweeps before the attach, had scored a resolved
    // Seas and its draw.
    if (!def.params.is_aura) { SweepAurasAfterLandTypeChange(state, def.params); }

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
        // XDECK-4: a hard-cast Scourge's searched ping target ("DP<n>", SpellEffects.h DragonPingPinScope) -- lockstep
        // with TurnSolver's apply_one. A ping may kill an OPPOSING creature here (an erase below the entrant's slot);
        // FireOwnEtbTriggers below re-reads the entrant as battlefield.size() - 1, which such an erase leaves in place.
        DragonPingPinScope _dpp(perm.card.m_number,
                                edef->params.dragon_ping_on_enter ? &entry.tutor_target : nullptr);
        FireEtbWatchers(state, entry.controller_index, static_cast<int>(state.battlefield.size()) - 1);
    }
    // Goblins tribal ETB cascade (self-tokens / ETB burn / Matron tutor / Muxus reveal). No-op for
    // every non-Goblin permanent (early param return). entry.tutor_target carries a search/human
    // Goblin Matron fetch target (empty -> the provider's pick).
    // CHAMPION (CardParams::champion_subtype): the searched exile pick rides Action::enchant_target ->
    // StackEntry::enchant_target into ResolveChampionEtb (lockstep twin: apply_one). 0 for every other card.
    const ChampionPinScope _champ(entry.source.m_number,
                                  edef->params.champion_subtype.empty() ? 0 : entry.enchant_target);
    // W1-1: the entrant's own-ETB look pin (Faerie Seer / Serum Visionary scry, Sage of Epityr reorder): the cast's
    // Action::scry_pin, stamped on the entry by AIEngine::CastSpellFromHand, read ONLY by this entrant's own look
    // (ResolveOwnEtbLook). -1 on every other permanent spell (the twin pass sets it only for such a look) -> inert.
    // Lockstep twin: apply_one's creature-enter branch.
    const EtbLookPinScope _elp(entry.source.m_number, edef->params, entry.scry_pin);   // per-instance digits (W1-1 E)
    FireOwnEtbTriggers(state, entry.controller_index, static_cast<int>(state.battlefield.size()) - 1,
                   entry.tutor_target,
                   CopyFaceEtbKx(def, *edef, entry.tutor_target, entry.chosen_x.value_or(-1)));
    // Devoured creatures' death triggers, per CR: the sacrifices happen as part of the enter, but
    // their triggers wait and resolve once the devouring creature is on the battlefield -- so
    // Tukatongue Thallid's replacement Saproling arrives too late to be devoured itself. No-op for
    // every non-devour cast. Lockstep with TurnSolver's apply_one.
    FireDeferredDevourDeaths(state, entry.controller_index, devoured);
    // SQUAD (Galadhrim Brigade): the entrant's "create that many token copies" trigger. Lockstep twin: apply_one.
    ResolveSquadCopies(state, entry.controller_index, entry.source.m_number, def);
    // Tourach, Dread Cantor: the kicked face's ETB random discard, AFTER the entry (its own opponent-discard watcher
    // counts the cards). No-op on every other face. Lockstep twin: apply_one's creature-enter branch.
    (void)oppdiscard::ResolveKickedEtbRandomDiscard(state, entry.controller_index, def);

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
    // ...and so does a CAST copy (Isochron Scepter, P13; CR 707.12 + 704.5e).
    if (entry.cast_copy) { return; }
    // P5: an aftermath face is exiled as its PHYSICAL card (UnkickedSpellCard maps "Memory" -> "Commit // Memory";
    // identity for every other card, so byte-identical there). Gearhulk's recast: exiled instead of the graveyard.
    if (entry.cast_with_flashback || entry.exile_if_to_graveyard)
    {
        const CardDefinition* fd = CardDatabase::Instance().LookupCached(entry.source);
        state.exile.push_back(fd != nullptr ? UnkickedSpellCard(*fd, entry.source) : entry.source);
        return;
    }
    // "Exile Living Wish": a self-exiling spell goes to EXILE instead. LOCKSTEP with the rollout's
    // instant/sorcery line in TurnSolver's apply_one. See CardParams::exiles_self_on_resolve for
    // why this is implemented rather than bracket-noted as inert.
    const CardDefinition* d = CardDatabase::Instance().LookupCached(entry.source);
    // REBOUND (CR 702.88a; Consuming Vapors): a spell cast FROM HAND is exiled as it resolves, due at its controller's
    // next upkeep (a Player::suspended_cards entry flagged rebound; CastOffRebound casts it there). Only the RESOLVED
    // path reaches here (a countered spell goes through the counter's own mover; Remand returns it to hand); a copy
    // returned above; a flashback / Gearhulk recast is not from hand. Rollout twin: apply_one's zone move (lockstep).
    if (d != nullptr && d->params.rebound && entry.cast_from_hand)
    { ExileWithRebound(state, entry.controller_index, UnkickedSpellCard(*d, entry.source)); return; }
    // ADVENTURE (CR 715): an adventure spell is exiled "on an adventure" rather than put into the
    // graveyard, and the creature half stays castable from there. entry.source is the ADVENTURE
    // face (the cast swapped the def in) carrying the physical card's m_number, so the parent
    // creature is staged under that same per-copy ID -- an adventure is one card, not two. LOCKSTEP
    // with the rollout's instant/sorcery line in TurnSolver's apply_one.
    if (d != nullptr
        && StageAdventureParent(state, entry.controller_index, *d, entry.source.m_number))
    { return; }
    // "Exile Living Wish": a self-exiling spell goes to EXILE instead.
    if (d != nullptr && d->params.exiles_self_on_resolve)
    { state.exile.push_back(entry.source); return; }
    // P1a: IsBuybackResolved = Walk the Aeons' Island buyback OR a mana buyback face (Shattering Pulse's "(Kicked)"
    // face, kicker_is_buyback), which returns the PRINTED card (UnkickedSpellCard; identity for Walk: byte-identical).
    if (d != nullptr && IsBuybackResolved(*d, entry.tutor_target))
    {
        EnterHand(state, entry.controller_index, UnkickedSpellCard(*d, entry.source), HandEntryReason::Recur);
        return;
    }
    // Green Sun's Zenith: "Shuffle Green Sun's Zenith into its owner's library." LOCKSTEP with the
    // rollout's instant/sorcery line in TurnSolver's apply_one.
    if (d != nullptr && d->params.shuffles_self_into_library_on_resolve)
    { ShuffleSelfIntoLibrary(state, entry.controller_index, entry.source); return; }
    if (MaybeReplaceGraveyardWithLibraryShuffle(state, entry.controller_index, entry.source))
    { return; }
    // KICKER (CR 702.33): entry.source is the "(Kicked)" face the cast swapped in, but the card that
    // goes to the graveyard is the printed spell card (CR 608.2m). LOCKSTEP with the rollout's
    // instant/sorcery line in TurnSolver's apply_one. Identity for every non-kicked resolution.
    state.players[entry.controller_index].graveyard.push_back(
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
    if (state.own_death_live && SelfHasLost(state)) { return false; }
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

    // P19 CR 608.2b over the spliced spell (host + spliced parts): a spell with targets, every one of them illegal now,
    // does not resolve at all -- none of its effects (the host's untargeted draw included) -- and the host goes to its
    // graveyard (a copy ceases to exist: MoveToGraveyard's is_copy test). Empty pack -> one empty() test.
    // Rollout twin: apply_one's test before its resolution chain.
    if (entry.type == StackEntry::EntryType::Spell && !entry.splice_pack.empty()
        && SpliceWholeSpellFizzles(state, entry.controller_index, def, entry.tutor_target, entry.splice_pack.str()))
    {
        if (g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(state.turn_number, "ability",
                          def.card.m_name.str() + ": every target is illegal -- the spliced spell does nothing");
        }
        MoveToGraveyard(state, entry);
        return true;
    }
    const bool ok = ResolveImpl(state, entry, def);
    // P19: the spliced parts, after the host's own effect (CR 702.47b), each skipped alone when its target is illegal.
    // The host card has already been filed by its template resolver; no modelled part reads the spell's zone, the
    // graveyard or the library order, so the rollout's position (just before its graveyard move) gives the same state.
    if (entry.type == StackEntry::EntryType::Spell && !entry.splice_pack.empty())
    { ResolveSplicedParts(state, entry.controller_index, def, entry.splice_pack.str()); }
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
        || def.params.EntersAsCopy())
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
            if (it->kind == PendingEtbFreeCast::kGyRecast)   // P5 Torrential Gearhulk: the searched recast pin
            {
                te.trigger_kind = StackEntry::TriggerKind::EtbGyFreeCast;
                te.tutor_target = it->pin;
            }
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
            ResolveDirectDamage(state, entry, def);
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
                // P7 reanimation Aura (Animate Dead / Dance of the Dead): the target card was fixed at the cast
                // (AIEngine converted the plan's rank to an exact "RN" pin); gone or illegal now -> the Aura spell does
                // not resolve (CR 608.2b) and goes to its owner's graveyard. Lockstep with apply_one.
                std::string ra_aura_exact;
                if (def.params.aura_reanimate)
                {
                    ra_aura_exact = ReanimationAuraTargetAtResolve(state, entry.controller_index, def,
                                                                   entry.tutor_target);
                    if (ra_aura_exact.empty())
                    {
                        state.players[entry.controller_index].graveyard.push_back(entry.source);
                        return true;
                    }
                }
                EnterBattlefield(state, entry, def);
                // Aura (Bogles): attach to the searched creature (enchant_target), then fire
                // Light-Paws' tutor-attach. Set aura_attached_to on the JUST-entered permanent
                // (battlefield.back()) BEFORE PerformLightPawsAttach push_backs the fetched aura.
                // Lockstep with the rollout's apply_one enchantment-enter branch.
                if (def.params.is_aura && !def.params.aura_reanimate && !state.battlefield.empty())
                {
                    state.battlefield.back().aura_attached_to =
                        ResolveEnchantTarget(state, entry.controller_index, entry.enchant_target,
                                             def.params.is_land_aura,
                                             static_cast<int>(state.battlefield.size()) - 1,
                                             &def.params);
                    // Colossification's ETB tap, right after the attach (see ResolveAuraEnterTapHost
                    // for why it is not in FireOwnEtbTriggers). Main-phase cast -> respond window.
                    ResolveAuraEnterTapHost(state, static_cast<int>(state.battlefield.size()) - 1,
                                            /*respond_window=*/true);
                    PerformLightPawsAttach(state, entry.controller_index,
                                           def.card.m_mana_cost.ManaValue(), "EXEC");
                    // CR 704.5m at the type change (Spreading Seas on a Sprawl's Forest). Rollout twin: apply_one.
                    SweepAurasAfterLandTypeChange(state, def.params);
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
                // P7: the reanimation Aura's ETB -- return the card under our control, attach by number, record the
                // leaves-the-battlefield sacrifice link. Lockstep with apply_one (after the Aura's own enter cascade).
                if (def.params.aura_reanimate)
                {
                    ResolveReanimationAuraEntered(state, entry.controller_index, entry.source.m_number, def,
                                                  ra_aura_exact);
                }
            }
            else
            {
                // Non-permanent custom spell: tutor / destroy-all-enchantments / cascade,
                // then graveyard.
                // P1a: THE TYPED DESTROY-TARGET SPELL (SpellEffects.h ResolveDestroyTarget; Ancient Grudge, Smash,
                // Shattering Pulse, Battle Display, Stone Rain, Molten Rain, Pillage, Roiling Terrain, Maelstrom Pulse,
                // Abrupt Decay): the searched pin on entry.tutor_target ("FV<n>"). Resolved -> its riders ran inside the
                // resolver, then the ordinary destination (MoveToGraveyard: flashback exile, adventure exile, buyback
                // hand, graveyard). NOT resolved (CR 608.2b: its only target gone or illegal) -> no rider, and the card
                // goes to the graveyard as the printed card (FizzledSpellCard: CR 715.4 / 702.27a), a flashback cast
                // to exile (CR 702.34a), a copy nowhere (CR 707.10). Rollout twin: apply_one's tail (lockstep). These
                // spells carry no other effect, so the branch returns here. One param test for every other spell.
                if (HasExactDestroyTarget(def.params))
                {
                    if (ResolveDestroyTarget(state, entry.controller_index, def, entry.tutor_target))
                    { MoveToGraveyard(state, entry); }
                    else if (!entry.is_copy)
                    {
                        if (entry.cast_with_flashback) { state.exile.push_back(entry.source); }
                        else
                        {
                            state.players[entry.controller_index].graveyard.push_back(
                                FizzledSpellCard(def, entry.source));
                        }
                    }
                    return true;
                }
                if (def.params.surgical_extraction)
                { ResolveSurgicalExtraction(state, entry.controller_index, entry.tutor_target); }
                if (entry.awaken && AwakenLandTargetIndex(state, entry.controller_index,
                                                         entry.enchant_target) < 0)
                {
                    // The awaken cast has one target. If it is illegal, the whole spell
                    // fails to resolve: no extra turn and no self-exile (CR 608.2b).
                    state.players[entry.controller_index].graveyard.push_back(entry.source);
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
                // P3 Everybody Lives! (rollout twin: apply_one beside ApplyBorosCharm).
                if (EverybodyLivesShaped(def.params)) { ApplyEverybodyLives(state, def.params, def.card.m_name.str()); }
                // P24 Veil of Summer (rollout twin: apply_one beside ApplyEverybodyLives).
                if (VeilShaped(def.params))
                { ApplyVeilOfSummer(state, entry.controller_index, def.params, def.card.m_name.str()); }
                // P4 MODAL MODE-MASK: the cast's searched plan (StackEntry::modal, stamped from the CastRiders rider),
                // resolved by the one shared body (lockstep twin: TurnSolver apply_one).
                if (!def.params.modal_modes.empty())
                {
                    // Austere Command: a chosen destroy-all mode's pre-float axis ("DF"/"DN" on tutor_target; P2's
                    // shape), before the modes resolve (rollout twin: apply_one).
                    ModalDestroyAllPrefloat(state, entry.controller_index, def, entry.modal, entry.tutor_target);
                    ResolveModalSpell(state, entry.controller_index, def, entry.modal, def.card.m_name.str(),
                                      0xFFu, entry.chosen_x.value_or(0));   // W1-6: the cast's X ({X} modes)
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
                // P20 OPPONENT DISCARD (Hymn to Tourach, Mind Twist, Thoughtseize, Inquisition of Kozilek): the target,
                // X and the searched pick ride the stack entry. ONE resolver, lockstep with apply_one.
                if (oppdiscard::IsTargetedDiscard(def.params))
                {
                    int pt = entry.player_target;
                    for (const Target& t : entry.targets)
                    { if (t.type == Target::Type::Player) { pt = t.player_index == entry.controller_index ? 0 : 1; break; } }
                    oppdiscard::ResolveTargetedDiscard(state, entry.controller_index, def, pt, entry.chosen_x.value_or(0),
                                                       entry.tutor_target);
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
                if (def.params.land_search_on_resolve && def.params.land_search_count > 0)
                {
                    // ...and the land-put credit the cast was enumerated with (StackEntry::
                    // land_put_credit; empty = unrestricted), the rollout twin's same pool.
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
                    if (def.params.tutor_up_to_x)
                    {
                        PerformTutorPackageToHand(state, entry.controller_index, def, entry.chosen_x.value_or(0),
                                                  entry.tutor_target);
                    }
                    // Increasing Ambition (W1-3): cast from a graveyard -> the fixed-size package (lockstep with apply_one).
                    else if (entry.cast_with_flashback && def.params.tutor_count_if_cast_from_graveyard > 0)
                    {
                        PerformTutorPackageToHand(state, entry.controller_index, def,
                                                  def.params.tutor_count_if_cast_from_graveyard, entry.tutor_target);
                    }
                    else
                    PerformTutor(state, entry.controller_index, def.params, entry.tutor_target,
                                 def.card.m_name, /*human_repick=*/true);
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
                    TeraPutChoiceScope tera_put_scope(entry.tutor_target);
                    GhaltaPutChoiceScope ghalta_put_scope(entry.tutor_target);
                    PerformLookTopPutCreature(state, entry.controller_index, def.params,
                                              TeraPutChoiceName(entry.tutor_target), def.card.m_name.str());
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
                // P7 Reanimate / Unburial Rites: the cast-time exact target (entry.tutor_target "RN<owner>.<number>",
                // AIEngine converted it), rechecked here (CR 608.2b), then the put and Reanimate's life loss.
                // Lockstep with TurnSolver::apply_one.
                if (def.params.reanimate_target_creature)
                {
                    ResolveReanimateSpell(state, entry.controller_index, def, entry.tutor_target);
                }
                // Unearth: "Return target creature card with mana value 3 or less from your
                // graveyard to the battlefield." Lockstep with TurnSolver::apply_one.
                // E31: the target is the cast's exact pin (AIEngine converted the plan's searched rank at the cast;
                // ReanimatePinAtCast passes an exact pin through and turns an empty one into the provider's front,
                // the legacy pick).
                if (def.params.reanimate_creature_max_mv > 0)
                {
                    PerformReanimateFromGraveyard(state, entry.controller_index,
                                                  def.params.reanimate_creature_max_mv,
                                                  def.card.m_name.str(),
                                                  ReanimatePinAtCast(state, entry.controller_index, def,
                                                                     entry.tutor_target));
                }
                if (def.params.tooth_and_nail)
                {
                    ResolveToothAndNail(state, entry.controller_index,
                                        entry.chosen_x.value_or(0), entry.tutor_target);
                }
                // P8 OPPONENT-CHOICE SPELLS (Intuition, Gifts Ungiven, Fact or Fiction; core/OpponentChoice.h): the
                // cast's package / pile pin rides entry.tutor_target; the opponent's choice is oppchoice::
                // OpponentChooses. Lockstep twin: apply_one's IsOppChoiceSpell branch (the same dispatcher). Param-gated.
                if (oppchoice::IsOppChoiceSpell(def.params))
                {
                    oppchoice::ResolveOppChoiceSpell(state, entry.controller_index, def, entry.tutor_target);
                }
                if (def.params.finale_of_devastation)
                {
                    ResolveFinaleOfDevastation(state, entry.controller_index, def.params,
                                               entry.chosen_x.value_or(0), entry.tutor_target);
                }
                if (def.params.tutor_to_battlefield_single)
                {
                    TeraPutChoiceScope tera_put_scope(entry.tutor_target);
                    GhaltaPutChoiceScope ghalta_put_scope(entry.tutor_target);
                    PutImprintChoiceScope imprint_put_scope(entry.tutor_target);   // W1-9 E39 (Whir -> Anvil)
                    // Natural Order: search ONE matching (type + colour) creature and put it onto
                    // the battlefield. The additional-cost sacrifice was paid at cast time
                    // (CastSpellFromHand / ApplyPlan) -- costs precede resolution (CR 601.2h).
                    // entry.tutor_target carries the searched/human pick; empty -> the scripted
                    // tutor pin or the provider's front (inside PerformTutorToBattlefield).
                    std::vector<std::string> pref;
                    const std::string name = TeraPutChoiceName(entry.tutor_target);
                    if (!name.empty()) { pref.push_back(name); }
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
                    // S1: the storm count fixed at the cast (every caster's spells; -1 = unstamped -> live).
                    PerformTutorToBattlefield(state, entry.controller_index, def.params,
                                              entry.storm_count >= 0 ? entry.storm_count : StormCount(state),
                                              /*preferred=*/{}, def.card.m_name.str());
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
                        LoseLife(state, 1 - entry.controller_index, dmg);
                        state.opponent_lost_life_this_turn = true; state.MarkPlayerDealtDamage(1 - entry.controller_index, dmg);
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
                // P23: Cyclonic Rift OVERLOADED (the "(Overloaded)" face): each nonland permanent an opponent controls
                // to its owner's hand -- untargeted (shared helper; rollout twin in apply_one's chain, lockstep). The
                // printed card is filed by MoveToGraveyard (UnkickedSpellCard via kicked_base_name).
                if (def.params.bounce_all_opp_nonland)
                {
                    PerformBounceAllOppNonland(state, entry.controller_index, def.card.m_name.str());
                }
                // Step Through: the searched PAIR of target creatures (shared helper; rollout twin in apply_one's
                // sorcery chain, lockstep).
                if (def.params.bounce_target_creatures > 0)
                {
                    ResolveBounceTargetCreatures(state, entry.controller_index, def, entry.enchant_target,
                                                 entry.tutor_target);
                }
                // Gates Ablaze: X to each creature, X = the Gates its controller controls AT
                // RESOLUTION (shared helper; rollout twin in apply_one's sorcery dispatch, lockstep).
                if (!def.params.damage_all_creatures_x_per_subtype.empty())
                {
                    const int x = CountControlledLandsWithSubtype(state, entry.controller_index,
                                                                  def.params.damage_all_creatures_x_per_subtype);
                    if (x > 0) { PerformDamageAllCreatures(state, entry.controller_index, def, x); }
                }
                // Toxic Deluge: all creatures -X/-X, the SBA deaths at once (shared helper; rollout twin in
                // apply_one's sorcery dispatch, lockstep). The X life was paid at the cast (CastSpellFromHand).
                if (def.params.pay_x_life_all_creatures_minus_x)
                {
                    ResolveAllCreaturesMinusX(state, entry.controller_index, def, entry.chosen_x.value_or(0));
                }
                // Mutilate (W1-3): -X/-X, X = the caster's Swamps AT RESOLUTION (shared sweep; rollout twin in
                // apply_one's sorcery dispatch, lockstep).
                if (!def.params.all_creatures_minus_x_per_land_subtype.empty())
                {
                    ResolveAllCreaturesMinusX(state, entry.controller_index, def,
                                              CountControlledLandsWithSubtype(state, entry.controller_index,
                                                  def.params.all_creatures_minus_x_per_land_subtype));
                }
                // Debt to the Deathless (W1-3): each opponent loses multiplier * X, we gain the total (shared resolver;
                // rollout twin in apply_one's sorcery dispatch, lockstep).
                if (def.params.drain_x_each_opponent_multiplier > 0)
                {
                    ResolveDrainXEachOpponent(state, entry.controller_index, def, entry.chosen_x.value_or(0));
                }
                // Rolling Earthquake: X to each creature AND each player -- one damage event
                // (shared helper; rollout twin in apply_one's sorcery dispatch, lockstep).
                if (def.params.x_damage_each_creature_and_player)
                {
                    PerformDamageEachCreatureAndPlayer(state, entry.controller_index, def,
                                                       entry.chosen_x.value_or(0));
                }
                // W1-6 Starstorm: X to each creature (the symmetric sweep at the cast's X; rollout twin in apply_one's
                // dispatch, lockstep).
                if (def.params.x_damage_all_creatures)
                {
                    PerformDamageAllCreatures(state, entry.controller_index, def, entry.chosen_x.value_or(0));
                }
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
                for (int k = 0; k < def.params.extra_turns_on_resolve; ++k)
                { ResolveCastTriggerExtraTurn(state, def.card.m_name.str(),
                    entry.player_target != 0 ? 1 - entry.controller_index : entry.controller_index); }
                // P11 Orim's Chant: the target player's cast lock (+ the kicked face's no-attack rider). Shared resolver;
                // rollout twin in apply_one beside its extra-turn call (lockstep). One param test else.
                if (def.params.target_player_cant_cast_spells_this_turn)
                { ResolveTargetPlayerCastLock(state, entry.controller_index, entry.player_target, def); }
                // Consuming Vapors: target player sacrifices a creature of their choice (+ the toughness as life). Shared
                // resolver; rollout twin in apply_one right after its Orim's Chant call (lockstep). One param test else.
                if (def.params.target_player_sacrifices_creature > 0)
                {
                    (void)ResolveTargetPlayerSacrificesCreatures(state, entry.controller_index, def, entry.player_target,
                                                                 entry.enchant_target);
                }
                // Worldfire: exile every permanent / hand / graveyard, then each life total becomes 1 --
                // the LAST effect before the spell itself moves to the (emptied) graveyard. Shared resolver;
                // rollout twin in apply_one just before its graveyard move (lockstep). Two param tests else.
                if (def.params.exile_all_permanents_hands_graveyards || def.params.each_player_life_becomes >= 0)
                { ResolveExileAllAndSetLife(state, def.params); }
                // Calming Verse / Force of Vigor (Enchanted Evening lock cluster steps 3 / 5): the shared resolvers,
                // the searched variant / target set on entry.tutor_target ("VK"/"VS", "FV<n>[,<m>]"). Rollout twin
                // in apply_one beside its Worldfire call (lockstep). Two param tests else.
                if (def.params.destroy_opp_enchantments_then_own_if_untapped_land)
                { ResolveCalmingVerse(state, entry.controller_index, def, entry.tutor_target); }
                if (def.params.destroy_up_to_artifacts_enchantments > 0)
                { ResolveDestroyUpToArtEnch(state, entry.controller_index, def, entry.tutor_target); }
                // Creeping Renaissance (W1-3): the searched type pin on entry.tutor_target (rollout twin beside its own
                // Calming Verse call, lockstep).
                if (def.params.gy_return_all_of_chosen_type)
                { ResolveReturnAllOfChosenType(state, entry.controller_index, def, entry.tutor_target); }
                // Pack Hunt (W1-3): the searched target pin (rollout twin beside its own Calming Verse call, lockstep).
                if (def.params.tutor_same_name_as_target_count > 0)
                { ResolvePackHunt(state, entry.controller_index, def, entry.tutor_target); }
                // Silundi Vision / Peer Through Depths (W1-3): the shared look-take dig, the CASTER's library (a duel
                // end-step cast is on the other side's turn); the searched pick is the plan's etb-dig pin (rollout twin
                // beside its own Calming Verse call, lockstep).
                // CARDS4: PerformCastDig dispatches the multi take (Dig Through Time: two of seven); a single take is the
                // PerformLookTakeDig call this site always made (W1-6 Impulse: a mandatory take).
                if (def.params.cast_dig_count > 0)
                { (void)PerformCastDig(state, entry.controller_index, def); }
                // P2 destroy all (Wrath of God, Day of Judgment, Jokulhaups, Ruination): the shared resolver with the
                // cast's pre-float pin ("DF"/"DN" on entry.tutor_target). Rollout twin in apply_one beside its Calming
                // Verse call (lockstep). One param test else.
                if (def.params.destroy_all_type_mask != 0)
                { ResolveDestroyAll(state, entry.controller_index, def, entry.tutor_target); }
                // Gorgons: Gaze of Granite -- the cast's X (entry.chosen_x) and pre-float pin (entry.tutor_target).
                // Rollout twin in apply_one beside its ResolveDestroyAll call (lockstep).
                if (def.params.destroy_each_nonland_mv_le_x)
                {
                    ResolveDestroyEachNonlandMvLeX(state, entry.controller_index, def, entry.chosen_x.value_or(0),
                                                   entry.tutor_target);
                }
                // P19 Psychic Puppetry: "You may tap or untap target permanent." -- the searched "@pup/<target>/<mode>"
                // pin. Rollout twin in apply_one beside its Force of Vigor call (lockstep).
                if (def.params.tap_or_untap_target_permanent)
                {
                    int pup_t = 0, pup_m = 0;
                    if (DecodePuppetPin(entry.tutor_target, pup_t, pup_m))
                    { ResolveTapOrUntapTarget(state, entry.controller_index, pup_t, pup_m, def); }
                }
                // Approach of the Second Sun (W1-3): the win, or the card seventh from the top INSTEAD of the graveyard
                // (shared resolver; rollout twin in apply_one before its graveyard move, lockstep). False -> the usual move.
                if (entry.is_copy
                    || !ResolveNamedRecastWin(state, entry.controller_index, def, entry.source,
                                              entry.cast_from_hand && !entry.cast_with_flashback))
                { MoveToGraveyard(state, entry); }
            }
            return true;
        }
    }
}

// ---- Per-template resolvers ----

void EffectHandler::ResolveVanillaCreature(GameState& state, const StackEntry& entry,
                                            const CardDefinition& def)
{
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
        // Skred (and every dynamic-amount burn): the live count for the CASTER, computed on RESOLUTION
        // (CR 608.2b). THE shared DynamicBurnAmount -- lockstep with the rollout's amount (E9).
        {
            const int dyn = DynamicBurnAmount(def, state, entry.controller_index);
            if (dyn >= 0) { damage = dyn; }
        }
        // Soulfire Eruption: bounded multi-target dig. Exile + STAGE the top N cards (opponent +
        // opp creatures + self-if-safe), the face takes the highest MV, the controller the lowest.
        // Mirrors ApplyPlanDirect (lockstep). `damage` = face damage, applied to the opp by the
        // target loop below; self-damage is applied here.
        if (def.params.damage_equals_top_mv)
        {
            SoulfireResult sr = SoulfireDig(state, entry.controller_index,
                                            entry.soulfire_own_targets.value_or(0), &def, "exec");
            damage = sr.face_damage;
            LoseLife(state, entry.controller_index, sr.self_damage);
            state.MarkPlayerDealtDamage(entry.controller_index, sr.self_damage);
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

    int chain_hit_controller = -1;
    if (def.params.damage_per_nonbasic_land > 0)
    { ResolveNonbasicLandDamage(state, entry.controller_index, def.params.damage_per_nonbasic_land); }
    FixedBurnPin fixed_burn_pin;
    if (def.params.multikick_extra_targets)
    {
        // W1-6 Comet Storm: X to each target of the cast's searched set (entry.tutor_target "CS..."), the shared
        // resolver (rollout twin: apply_one's DirectDamage branch). Every target illegal: nothing resolves (CR 608.2b).
        chain_hit_controller = 1 - entry.controller_index;
        if (!PerformMultiTargetXDamage(state, entry.controller_index, def, damage, entry.tutor_target))
        {
            state.players_cant_gain_life_this_turn = prior_no_gain;
            state.damage_cant_be_prevented_this_turn = prior_no_prevent;
            MoveToGraveyard(state, entry);
            return;
        }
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
    // The becomes-the-target point for every permanent target first (their triggers resolve before the spell): a
    // sacrificed Phantasmal Image copy takes nothing, and the survivors' indices are re-found (PermanentsBecomeTargets).
    // Lockstep twin: apply_one's DirectDamage branches.
    else if (const std::vector<Target> live_targets = [&]
             {
                 std::vector<Target> ts = entry.targets;
                 std::vector<int> idx;
                 for (const Target& x : ts) { idx.push_back(x.type == Target::Type::Permanent ? x.permanent_index : -1); }
                 if (PermanentsBecomeTargets(state, idx))
                 { for (std::size_t k = 0; k < ts.size(); ++k) { if (ts[k].type == Target::Type::Permanent) { ts[k].permanent_index = idx[k]; } } }
                 return ts;
             }();
             !DirectDamageAnyTargetLegal(state, live_targets))
    {
        // CR 608.2b, as the fixed-pin path above: a targeted spell whose every target is gone (a Phantasmal Image copy
        // sacrificed as it became the target, a creature a response removed) does not resolve at all -- no damage and
        // none of its riders (cast_lifegain, Crackle's extras, opponent_lifegain, Magma Opus's draw, Chain Lightning's
        // copy, a scry). A spell with no target (Boltwave) is not affected. Lockstep twin: apply_one's chooser branch.
        state.players_cant_gain_life_this_turn = prior_no_gain;
        state.damage_cant_be_prevented_this_turn = prior_no_prevent;
        MoveToGraveyard(state, entry);
        return;
    }
    else for (const Target& t : live_targets)
    {
        if (t.type == Target::Type::Player)
        {
            chain_hit_controller = t.player_index;
            LoseLife(state, t.player_index, damage);
            RecordNoncombatDamageToPlayer(state, entry.controller_index, t.player_index, damage);
            if (t.player_index != entry.controller_index && damage > 0)
            {
                state.opponent_lost_life_this_turn = true;
            }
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
                                    entry.controller_index);
            }
        }
    }

    // Boltwave has no target. Apply the separate hit to every opponent head.
    if (def.params.damage_each_opponent && damage > 0)
    {
        const int total = damage * gamesetup::OpponentHeads();
        LoseLife(state, 1 - entry.controller_index, total);
        RecordNoncombatDamageToPlayer(state, entry.controller_index,
                                      1 - entry.controller_index, total);
        state.opponent_lost_life_this_turn = true;
    }

    // The life-gain rider resolves only when the target remains legal.
    if (def.params.cast_lifegain > 0)
    { ApplyCastLifegain(state, entry.controller_index, def, entry.player_target); }
    // Consuming Corruption (W1-3): "... and you gain X life" -- the same X the damage used (the resolution-time
    // count). Reached only when the spell resolved (the fixed-burn pin's all-illegal case returned above).
    // Lockstep twin: apply_one's DirectDamage riders.
    if (def.params.cast_lifegain_equals_x && damage > 0) { GainLife(state, entry.controller_index, damage); }

    // Crackle with Power: the declared extra targets (creatures/self) take 5X and die (SBA), so a
    // killed creature leaves the target pool for later spells. The opponent FACE damage was applied
    // by the target loop above (Targeting::Any sets only the opp-face target); this adds the extras.
    // Lockstep with ApplyPlanDirect (the rollout resolves the identical set from crackle_targets).
    if (IsCrackleCountSpell(def))
    {
        CrackleHitExtraTargets(state, entry.controller_index, damage, entry.crackle_targets.value_or(-1));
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
    if (def.params.cast_draw > 0)
    {
        Player& cp = state.players[entry.controller_index];
        std::vector<std::pair<int, InternedName>> actual_draws;
        const DrawBatchResult draws = DrawIntoHandDetailed(
            state, entry.controller_index, def.params.cast_draw, HandEntryReason::Draw,
            g_reveal_logger ? &actual_draws : nullptr);
        cp.cards_drawn_this_turn += draws.drawn;
        if (draws.satisfied < def.params.cast_draw) { MarkLostOnDraw(state); }
        // g_reveal_logger is null in every search/rollout scope (RevealLogPause), so this fires only
        // for the REAL game's resolution -- the same guard every reveal site uses.
        if (g_reveal_logger != nullptr)
        {
            for (const auto& draw : actual_draws)
            { g_reveal_logger->LogDraw(draw.first, draw.second); }
        }
    }
    // W1-6 Explosion: "Target player draws X cards." -- the searched draw target (StackEntry::player_target, stamped from
    // Action::draw_target at the cast: 0 us, 1 the opponent), the one draw_x resolver. Lockstep with apply_one.
    if (def.params.cast_draw_equals_x)
    { (void)PerformDrawX(state, entry.controller_index, entry.player_target != 0, entry.chosen_x.value_or(0)); }

    ContinueChainLightning(state, def, chain_hit_controller);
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
            if (IsSingleTargetBounceSpell(def.params))
            {
                // Sink into Stupor / Boomerang: re-checked at resolution (CR 608.2b) by the shared rule.
                if (BounceTargetLegal(state, entry.controller_index, target, BounceScopeOf(def.params)))
                {
                    BounceOpponentNonlandAt(state, t.permanent_index);
                    if (def.params.bounce_target_permanent) { SweepOrphanedAuras(state); }   // CR 704.5m
                    // P22 Snap: "...Untap up to two lands." -- inside the legality branch: with its only target
                    // illegal the spell does not resolve (CR 608.2b) and untaps nothing. Rollout twin: apply_one's
                    // bounce branch (the same helper, the same pin).
                    if (def.params.untap_lands_on_resolve > 0)
                    {
                        ResolveUntapLandsOnResolve(state, entry.controller_index, def.params.untap_lands_on_resolve,
                                                   entry.untap_pin);
                    }
                }
                continue;
            }
            // Tuck removal (Unexpectedly Absent): put the target into its owner's library just
            // beneath the top X cards. A TOKEN (every opponent spawn) ceases to exist instead
            // (CR 111.7) -- faithful, not a simplification; a real card inserts at min(X, size).
            // Attachments fall off. No exile/graveyard, no lifegain rider. Mirrors the rollout.
            if (def.params.tuck_to_library)
            {
                // Unearth's replacement (CR 702.84a): exiled instead. Lockstep twin: the rollout's tuck.
                // The becomes-the-target point (a sacrificed Image copy is not tucked). Lockstep: the rollout's tuck.
                if (PermanentBecomesTarget(state, state.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number))
                { continue; }
                if (UnearthExileInstead(state, static_cast<std::size_t>(t.permanent_index),
                                        "put into its owner's library")) { continue; }
                // THE shared body (SpellEffects.h): a token ceases, a card goes min(X, size) deep, attachments
                // fall off, leave triggers fire (a tucked Wave / O-Ring returns its exiles), statics refresh.
                // P5 Commit: a FIXED depth ("second from the top" = 1 card above), else the chosen X.
                TuckPermanentIntoLibrary(state, t.permanent_index,
                                         def.params.tuck_fixed_depth > 0 ? def.params.tuck_fixed_depth
                                                                         : entry.chosen_x.value_or(0));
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
    // P5 Memory: the wheel's shuffles and the other player's draw come first; our N is this spell's own draw below.
    if (def.params.wheel_each_player_draw > 0)
    { PerformWheelEachPlayer(state, entry.controller_index, def.params.wheel_each_player_draw, def.card.m_name.str()); }
    int n = SpellDrawCount(state, def.params, entry.controller_index);   // W1-3: the caster's count
    // BROWBEAT (opp_may_take_damage_instead_of_draw): the opponent's choice first -- taken, nothing is drawn.
    // Lockstep twin: the rollout's apply_one DrawSpell branch (both through ResolveDamageInsteadOfDraw).
    if (def.params.opp_may_take_damage_instead_of_draw > 0
        && ResolveDamageInsteadOfDraw(state, entry.controller_index, def, entry.browbeat_flip != 0))
    { n = 0; }
    // P20 SYPHON MIND (each_other_player_discards + draw_per_card_discarded): each other player discards first, and the
    // draw count is the number actually discarded. Lockstep twin: apply_one's DrawSpell branch (the same resolver).
    if (def.params.each_other_player_discards > 0)
    {
        const int gone = oppdiscard::ResolveEachOtherPlayerDiscards(state, entry.controller_index, def);
        if (def.params.draw_per_card_discarded) { n = gone; }
    }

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
    // E6 (W1-1): the scry is SEARCHED -- the cast's Action::scry_pin (CastRiders -> entry.scry_pin), the disposition
    // the search scored, consumed by this ScryTop. Lockstep with apply_one's DrawSpell branch. -1 = unpinned.
    if (def.params.cast_scry > 0)
    {
        std::optional<ScriptedTopChoice> stc_pin;
        if (entry.scry_pin >= 0) { stc_pin.emplace(entry.scry_pin); }
        ScryTop(state, def.params.cast_scry, def.card.m_name);
    }
    // Reorder-or-shuffle-then-draw (Ponder): keep all on top in best order, or shuffle away.
    if (def.params.cast_reorder > 0) { ReorderTopOrShuffle(state, def.params.cast_reorder, def.card.m_name, entry.ponder_keep.value_or(-1), def.params.draw); }

    if (def.params.stages_cards)
    {
        // Cards go to a staged exile zone; playable until end of the player's next turn.
        int expiry = state.TurnSeq() + 1;
        std::vector<int> staged_nums;
        std::vector<std::string> staged_names;
        for (int i = 0; i < n && !controller.library.empty(); ++i)
        {
            StagedCard sc;
            sc.card        = controller.library.DrawTop();
            sc.expiry_turn = expiry;
            staged_nums.push_back(sc.card.m_number);
            staged_names.push_back(sc.card.m_name.str());
            controller.staged_cards.push_back(sc);
        }
        // set7 fix (burn group item 5; LOG ONLY, duel replay detail): Light Up the Stage's exiled cards appeared in the
        // replay's hand list with no step saying where they came from or until when they are playable. A REVEAL record
        // (never folded into the play digest; only on a logger recording the duel replay) names them.
        if (g_reveal_logger != nullptr && g_reveal_logger->ReplayDetail() && !staged_nums.empty())
        {
            const GameLogger::LogOnly log_only(g_reveal_logger);
            g_reveal_logger->LogReveal(def.card.m_name.str() + " (exiled, playable until the end of your next turn)",
                                       staged_nums, staged_names, staged_nums, {},
                                       std::vector<std::string>(staged_nums.size(), "exiled: may play"));
        }
    }
    else
    {
        // Deck-out: if the library cannot supply all n, draw what is left and the drawing player
        // loses (CR 104.3c, drawing from an empty library). Routed through the same loss flag the
        // draw step uses, so PlayOut ends the game. Reachable on this combo deck once a deep
        // Soulfire/cantrip dig has emptied the library; harmless for decks that never deck out.
        const DrawBatchResult draws = DrawIntoHandDetailed(state, entry.controller_index,
                                                            n, HandEntryReason::Draw);
        controller.cards_drawn_this_turn += draws.drawn;
        if (draws.satisfied < n) { MarkLostOnDraw(state); }
        // Brainstorm: "...then put two cards from your hand on top of your library in any order" --
        // PART OF THIS RESOLUTION, so it lands before any "whenever you draw" trigger (those wait for
        // the spell to finish resolving, CR 603.3). Lockstep twin: apply_one's DrawSpell branch.
        if (def.params.put_back_from_hand > 0)
        { ResolvePutBackFromHand(state, entry.controller_index, def.params.put_back_from_hand,
                                 def.card.m_name.str(), def.params.post_draw_discard > 0); }
    }
    // P22 Frantic Search: "Draw two cards, then discard two cards. Untap up to three lands." -- the last clause of
    // this resolution, after the discard (oracle order). Rollout twin: apply_one's DrawSpell branch, before its draw
    // breakpoint (so the re-solve over the drawn cards can spend the lands, as the executor's post-resolution
    // re-solve can). The same helper and pin in both worlds.
    if (def.params.untap_lands_on_resolve > 0)
    {
        ResolveUntapLandsOnResolve(state, entry.controller_index, def.params.untap_lands_on_resolve,
                                   entry.untap_pin);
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
    PerformDrawXSpell(state, entry.controller_index, def, at_opponent, entry.chosen_x.value_or(0));   // W1-6: + Revelation's life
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

void EffectHandler::PushCastTriggers(GameState& state, const CardDefinition& def, int controller, int number)
{
    // Cast triggers go on the stack ABOVE the just-pushed spell entry (CR 601.2i / 603.3b),
    // so they resolve first. No-op for every card without a cast-trigger param.
    if (def.params.demonstrate)
    {
        StackEntry te;
        te.type             = StackEntry::EntryType::Triggered;
        te.trigger_kind     = StackEntry::TriggerKind::Demonstrate;
        te.source           = def.card;
        te.controller_index = controller;
        state.stack.push_back(std::move(te));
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
                                 int sac_victim_id, const std::string& tutor_target, const ModalPlan& modal,
                                 bool exile_if_to_graveyard, int scry_pin, bool cast_copy)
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
    e.source.m_priv_hand = card.m_priv_hand;   // nckeep: the same physical card (duel-nc.md 7.9.2)
    e.controller_index = controller;
    // Free targeted burn needs the same cast-time target selection as a hand cast.
    // Otherwise its empty stack-entry targets resolve no damage while the rollout's
    // recursive apply_one chooses a real target. Prepare before counting/firing CAST.
    // E10 (P13): the caller's SEARCHED target, when it carries one ("@burn/" in tutor_target -- the Isochron
    // Scepter copy's plan variant). Without one, PrepareFixedBurnPin takes the front of the menu exactly as before
    // (DecodeFixedBurnPin fails on an empty or tutor token). Lockstep: the rollout's free cast hands the same token
    // to apply_one, whose DirectDamage branch calls PrepareFixedBurnPin with it.
    const bool burn_pinned = tutor_target.find("@burn/") != std::string::npos;
    if (FixedTargetedBurn(*def))
    {
        FixedBurnPin pin;
        if (!PrepareFixedBurnPin(state, controller, *def, burn_pinned ? tutor_target : std::string(), pin))
        { return false; }
        e.tutor_target = EncodeFixedBurnPin(pin);
    }
    if (!tutor_target.empty() && !burn_pinned) { e.tutor_target = tutor_target; }   // a ripple free tutor's pick
    // P5: a searched modal plan (Gearhulk's recast pin; an unpinned free cast keeps ResolveModalSpell's default) and
    // Gearhulk's "exile it if it would be put into your graveyard" (resolves, is countered or fizzles).
    if (!modal.Empty()) { e.modal = modal; }
    e.exile_if_to_graveyard = exile_if_to_graveyard;
    // E10: a burn's own searched scry (StackEntry::scry_pin is int16 since W1-1 E; PREMERGE: P13 cast to int8).
    if (scry_pin >= 0) { e.scry_pin = static_cast<std::int16_t>(scry_pin); }
    e.cast_copy = cast_copy;   // P13 Isochron Scepter: a cast COPY ceases to exist off the stack (CR 704.5e)

    // A free cast IS a cast (CR 601.2 / 702.85a): count it and fire cast-time abilities
    // exactly as CastSpellFromHand does -- lockstep with the rollout's apply_one free-cast
    // recursion, which runs the same increments. (This also closes the old executor-vs-rollout
    // storm-count divergence, where ResolveCascade pushed a bare StackEntry that no counter or
    // cast trigger ever saw.)
    ++state.spells_cast_this_turn;
    // S1 (duel-stage2-dragonstorm.md): a storm spell's count is fixed at its cast (StormCount; CastSpellFromHand's twin).
    if (def->params.tutor_to_battlefield) { e.storm_count = static_cast<std::int16_t>(std::min(StormCount(state), 32767)); }
    state.mv_cast_this_turn += PrintedSpellManaValue(*def);   // CFT damage accumulator (lockstep pair)
    if (state.casts_remaining_this_turn > 0) { --state.casts_remaining_this_turn; }
    if (def->params.max_casts_after >= 0)
    {
        state.casts_remaining_this_turn =
            (state.casts_remaining_this_turn < 0)
                ? def->params.max_casts_after
                : std::min(state.casts_remaining_this_turn, def->params.max_casts_after);
    }
    state.stack.push_back(std::move(e));
    if (state.own_death_live && SelfHasLost(state)) { return true; }
    FireOnCastTriggers(state, *def, /*mana_spent=*/0);   // "without paying its mana cost"
    FireProwess(state, *def);
    FlushNoncombatTriggersAtPriorityBoundary(state);
    if (state.own_death_live && SelfHasLost(state)) { return true; }
    // ...including the free spell's OWN cast triggers, so cascade chains nest naturally -- unless the caller
    // pushes them itself after casting the rest of a reveal (ripple).
    if (push_triggers) { PushCastTriggers(state, *def, controller, card.m_number); }
    return true;
}

bool EffectHandler::ResolveTriggered(GameState& state, const StackEntry& entry,
                                     const CardDefinition& def)
{
    switch (entry.trigger_kind)
    {
        case StackEntry::TriggerKind::Cascade:
            ResolveCascadeTrigger(state, entry, def);   return true;
        case StackEntry::TriggerKind::Ripple:
            ResolveRippleTrigger(state, entry, def);    return true;
        case StackEntry::TriggerKind::EtbExileFreeCast:
            ResolveEtbExileFreeCast(state, entry, def); return true;
        case StackEntry::TriggerKind::EtbGyFreeCast:   // P5
            ResolveEtbGyFreeCast(state, entry, def);    return true;
        case StackEntry::TriggerKind::Demonstrate:
            ResolveDemonstrate(state, entry, def);      return true;
        case StackEntry::TriggerKind::ExtraTurn:
            ResolveCastTriggerExtraTurn(state, entry.source.m_name.str()); return true;
        case StackEntry::TriggerKind::CastTeamPump:
            ResolveCastTriggerTeamPump(state, entry.controller_index, def.params.cast_trigger_team_pump_power,
                                       def.params.cast_trigger_team_pump_tough, entry.source.m_name.str(),
                                       def.params.cast_trigger_team_pump_trample ? CardParams::kEvTrample : 0);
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
        if (state.own_death_live && SelfHasLost(state)) { return; }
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

// P5 TORRENTIAL GEARHULK: "When this creature enters, you may cast target instant card from your graveyard without
// paying its mana cost. If that spell would be put into your graveyard, exile it instead." The searched pin
// (entry.tutor_target, EncodeGyRecastPin) names the instant AND its modal plan, so this resolution makes no choice the
// plan did not: ResolveGyRecastPick (ModalSpell.h) reads the pin against the live graveyard -- the rollout's
// drain_etb_free_casts kGyRecast branch reads the same function (lockstep). Only the UNPINNED base asks the provider
// (TakeFreeCast) and, in human play, the free-cast chooser over every castable copy. The cast is a REAL cast
// (PushFreeCast: counts, cast triggers) carrying the plan and the exile replacement (StackEntry::exile_if_to_graveyard:
// MoveToGraveyard and the countered-spell mover exile it; a Remand-style "return to hand" is not a graveyard move, so
// the card goes to hand). A cast that cannot be made leaves the card where it was.
void EffectHandler::ResolveEtbGyFreeCast(GameState& state, const StackEntry& entry, const CardDefinition& def)
{
    const int me = entry.controller_index;
    std::vector<Card>& gy = state.players[static_cast<std::size_t>(me)].graveyard;
    GyRecastPick pick = ResolveGyRecastPick(state, me, entry.tutor_target);
    if (!pick.pinned && pick.gy_index >= 0)
    {
        const CardDefinition* fd = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(pick.gy_index)]);
        bool take = fd != nullptr && ResolveProvider(state).TakeFreeCast(state, me, *fd);
        if (g_play_free_cast_chooser)
        {
            const std::vector<int> cands = GyRecastCastableNow(state, me);
            std::vector<Card> shown;
            int dflt = -1;
            for (std::size_t k = 0; k < cands.size(); ++k)
            {
                shown.push_back(ZoneCard(gy[static_cast<std::size_t>(cands[k])]));
                if (cands[k] == pick.gy_index) { dflt = static_cast<int>(k); }
            }
            const int c = (*g_play_free_cast_chooser)(state, me, def.card.m_name.str(), shown, take ? dflt : -1,
                                                      std::vector<std::string>{});
            take = c >= 0 && c < static_cast<int>(cands.size());
            if (take && cands[static_cast<std::size_t>(c)] != pick.gy_index)
            {
                pick.gy_index = cands[static_cast<std::size_t>(c)];
                const CardDefinition* cd = CardDatabase::Instance().LookupCached(gy[static_cast<std::size_t>(pick.gy_index)]);
                pick.plan = (cd != nullptr && !cd->params.modal_modes.empty()) ? ModalDefaultPlan(state, *cd, me)
                                                                                 : ModalPlan{};
            }
        }
        if (!take) { pick.gy_index = -1; }
    }
    if (pick.gy_index < 0 || pick.gy_index >= static_cast<int>(gy.size())) { return; }
    const Card card = gy[static_cast<std::size_t>(pick.gy_index)];
    gy.erase(gy.begin() + pick.gy_index);
    if (g_play_event_sink && !g_tap_speculating)
    {
        EmitPlayEvent(state.turn_number, "trigger", def.card.m_name.str() + ": casts " + card.m_name.str()
                      + " from the graveyard without paying its mana cost");
    }
    if (!PushFreeCast(state, card, me, /*push_triggers=*/true, /*sac_victim_id=*/0, std::string{}, pick.plan,
                      /*exile_if_to_graveyard=*/true))
    {
        gy.insert(gy.begin() + std::min<std::ptrdiff_t>(pick.gy_index, static_cast<std::ptrdiff_t>(gy.size())), card);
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
    // library (and the rollout twin makes the identical call). XDECK-2: a shuffle, not a search.
    ShuffleNotSearch(state, entry.controller_index);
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
