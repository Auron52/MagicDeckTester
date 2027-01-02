#pragma once
#ifndef MTG_DECISION_PROVIDERS_H
#define MTG_DECISION_PROVIDERS_H

// Concrete DecisionProvider implementations + per-deck selection.
//
// GenericProvider is the DEFAULT and the single source of truth for today's behavior:
// its hooks reproduce the param-driven heuristics verbatim (in Stage 0 by forwarding to
// the shared free functions in SpellEffects.h; later stages move the bodies here). Every
// existing deck routes through Generic until the archetype subclasses land, so the
// refactor stays byte-identical. Archetype subclasses (AntiLifegain / TreasureHunt /
// Vial) will subclass GenericProvider and override ONLY the hooks they customize,
// delegating the rest.

#include "DecisionProvider.h"
#include "HeuristicArm.h"   // per-job A/B levers read inline by the provider hooks below
#include "../core/EnvFlags.h"   // EnvOn -- the env_default half of a per-job lever

#include <algorithm>
#include <array>
#include <bitset>
#include <vector>

struct Decklist;

// Standing unpruned-vs-pruned A/B switch (MTG_UNPRUNED). When set, every
// search-narrowing heuristic returns its MAXIMALLY-PERMISSIVE value so the general
// search explores the full branch space the heuristics would otherwise prune --
// the audit tool for "are our heuristics costing us lines?". Declared here so the
// shared tutor/fetch candidate functions in SpellEffects.h can honour it too.
// Default off => byte-identical. Defined in DecisionProviders.cpp.
bool DecisionUnpruned();

// Shared land-drop policy, read by both plan enumeration and its executor.
bool FetchResolvesOnPlay(const GameState& state, const CardDefinition& land);
// The immediate-crack variants offered BESIDE a kept hold (see the .cpp), and the apply's test for one.
bool FetchCrackOnPlayOffered(const GameState& state, const CardDefinition& land);
bool FetchCrackOnPlayPinned(const GameState& state, const CardDefinition& land, const std::string& target);
// PANGLACIAL WURM: may a fetchland stay uncracked past its land drop? (See the .cpp; the root ConsiderFetchHold's
// answer.) True only WITHIN a turn by default: an uncracked one is cracked at the end of our turn
// (PerformEndOfTurnFetchCrack, LandSearch.h) unless LibrarySearchCarryFetch keeps it.
bool LibrarySearchFetchHold(const GameState& state, const CardDefinition& fetch);
// ...and whether an autonomous land drop's plan names that hold (Plan::fetch_target == kFetchHoldTarget).
bool LibrarySearchHoldNamed(const GameState& state, const CardDefinition& land);
// The wider policy, MTG_PANGLACIAL_CARRY_FETCH (DEFAULT OFF): keep it for our next turn.
bool LibrarySearchCarryFetch(const GameState& state, const CardDefinition* playing);
// HUMAN PLAY: this fetchland's land drop also gets a kFetchHoldTarget (play it uncracked) variant beside
// its per-target on-play variants. False outside human play and on a legacy-rule replay.
bool HumanFetchHoldVariant(const GameState& state, const CardDefinition& land);
// HUMAN PLAY's on-play fetch fan: `cands` (the provider's FetchCandidates, in its order) widened with every
// other legal target (distinct library land names of a fetched subtype, library order), so the human --
// not the provider -- picks what the land drop fetches. A no-op outside human play and on a legacy
// immediate-fetch replay (a recording made before the hold model, when the provider's list was the menu).
void WidenHumanFetchTargets(const GameState& state, int controller, const CardParams& fetch_pp,
                            std::vector<std::string>& cands);
// THE ON-PLAY FETCH TARGETS (USER 2026-11-14: "We should obviously use the same heuristic that just grabs Stomping
// Ground"). A BATTLEFIELD-model fetchland (land_search_activation_cost) resolving at its land drop takes its targets,
// in order, from the SAME list its activation searches -- LandSearchPicksMemo(LandSearchSpecOf(params)), ordered by
// the provider's LandSearchFetchPickOrder and (autonomous play only) narrowed by LandSearchFetchPickWidth -- so
// the two routes cannot disagree. A legacy immediate-model fetchland (no activation params, or a
// --legacy-fetch-immediate replay) keeps FetchCandidates. Human play widens either list to every legal target
// (WidenHumanFetchTargets). OnPlayFetchCandidates is the full ordered list; NarrowOnPlayFetch applies the
// search's width to it (FetchSearchCandidates for the legacy model; the battlefield list is already narrowed).
std::vector<std::string> OnPlayFetchCandidates(const GameState& state, int controller, const CardDefinition& land);
void NarrowOnPlayFetch(const GameState& state, int controller, const CardDefinition& land,
                       std::vector<std::string>& cands);

// GRANULAR un-pruning: the global MTG_UNPRUNED opens EVERY branch-narrowing gate at once,
// which explodes the search (the full 100-game d5 audit does not finish in hours because a
// few gates -- tutor/fetch full enumeration, dig, search-ordering -- each multiply the tree).
// To isolate WHICH heuristic costs a line, MTG_UNPRUNE=<comma/space list of gate names> opens
// ONLY the named gates. Each DecisionUnpruned() callsite names the gate it belongs to below.
//
// Invariants that keep this byte-identical to before:
//   * MTG_UNPRUNED set  -> DecisionUnpruned(any gate) is true (global opens all) == today.
//   * neither env set   -> always false == today.
// Only the NEW MTG_UNPRUNE=<subset> mode depends on a callsite's gate label; the two knobs
// above ignore it. Gate names (case-insensitive) accepted in MTG_UNPRUNE: altpayload, tutor,
// fetch, dig, xspell, ponder, groupcap, comboline, searchorder, redirect, drawengine.
// "all" == every gate.
enum class UnprunedGate
{
    AltPayload,   // alt-cost payload cast enumeration + its auto-fire suppression (Invigorate/Reverent)
    Tutor,        // tutor candidate set: every legal target instead of the narrowed pick
    Fetch,        // fetchland candidate set + TurnSolver's fetch-target search cap
    Dig,          // consider a dig whenever a dig source exists (Treasure Hunt)
    XSpell,       // X-spell: full 1..max_affordable range instead of the single max-X pick
    Ponder,       // cast_reorder / scry-keep: the searched 2-way keep/bottom branch
    GroupCap,     // plan enumeration group cap (breadth policy) disabled
    ComboLine,    // ritual finisher combo-line cut disabled (search finds it unaided)
    SearchOrder,  // cast/resolve ordering search enabled
    Redirect,     // pump-then-Swords redirect heuristic disabled (search owns the target)
    DrawEngine,   // draw-engine (flood) cast gate ungated -- always a cast choice
    SacColor,     // Lotus Bloom SacForMana / Apex colour: open ALL five colours instead of the
                  // deck's spell-cost colours (the narrowed default candidate set)
    AccelPrefix,  // Dragonstorm acceleration-prefix collapse disabled: enumerate the full 2^K ritual-
                  // accelerant powerset instead of only the K+1 cheapest-first prefixes (DragonstormProvider)
    PayoffPrune,  // Dragonstorm payoff-prune disabled: keep the ritual-accelerant subsets that cast no
                  // payoff (Dragon/Dragonstorm/Apex) instead of dropping them
                  // (DragonstormProvider::PrunesAcceleratorWithoutPayoff)
    SpliceCollapse, // Dragonstorm Desperate Ritual splice-count collapse disabled: enumerate the full
                  // k=0..N-1 splice fan-out per copy instead of only the bare + max-chain families
                  // (DragonstormProvider::UseSpliceCollapse)
    SacLandHold,  // burn's sac-land burn hold disabled: keep the plans that cast Shard Volley before the
                  // winning turn (BurnProvider::HoldsSacLandBurn)
    TrickTarget,  // Mirrorwing/Zada solo-target trick target set opened to EVERY legal creature
                  // (battlefield + hand) instead of MirrorwingProvider::TrickTargetCandidates'
                  // narrowed set (magnets + best attacker + haste/copy extras)
    TreasureTrickCast, // Gold Rush cast gate disabled: enumerate the magnetless "bank a Treasure
                  // nothing wants" cast (MirrorwingProvider::TrickCastSensible; USER doctrine
                  // 2026-08-12 -- magnetless GR is 2 mana for 1 Treasure, a ramp/screw-mitigation
                  // play toward the magnet, never a this-turn mana play)
    BlinkTarget,  // blink ("exile another target creature, then return it") target set opened to
                  // EVERY legal creature instead of EldraziFlickerProvider::BlinkTargetCandidates'
                  // payload+attacker pair
    LandAuraHost, // "Enchant land" aura host set opened to every land you control instead of
                  // EldraziFlickerProvider::LandAuraHostCandidates' best two
    EquipHost,    // Equip host candidate set opened: every legal (equipment, host) pair instead of
                  // the width-capped benefit ranking (KittyEquipment; also forced by HumanPlayActive
                  // so the viewer surfaces every legal host -- the pre-existing narrowing gap found
                  // during that deck's onboarding)
    JitteMode,    // Umezawa's Jitte non-combat modes (-1/-1 / gain 2) re-enumerated in autonomous
                  // search (USER doctrine 2026-08-14: "always use it for +2/+2 in goldfishing" --
                  // the modes are pruned by default; human play always keeps them)
    UACast,       // Unexpectedly Absent hand-cast re-enumerated in autonomous search (USER doctrine
                  // 2026-08-14: "just not cast for now" -- pruned by default; human play keeps it).
                  // ALSO the removal-cast family's other prune (2026-10-17): Path to Exile's OPPONENT
                  // target refused by DecisionProvider::OffersRemovalCast (ColossusHammer). Shared
                  // rather than a new gate because the 32-bit gate masks are full (_Count == 32).
    TapReserve,   // the mana-CREATURE hold opened as a searched branch instead of a default: the
                  // enumeration emits a second variant of each plan that spends its dorks rather
                  // than sparing them, so the search scores hold-vs-tap per line instead of taking
                  // the static "spare the body" rule on faith (USER doctrine 2026-08-17: "general
                  // rules themselves lose to situational awareness"; the oracle-first audit
                  // docs/design/mana-source-reservation.md has prescribed since 2026-07)
    MainPhase,    // main-phase classification filter disabled: enumerate every cast in the
                  // pre-combat main instead of deferring Main2-classified casts to the post-combat
                  // main (USER design 2026-08-14, docs/design/main-phase-classification.md;
                  // human play always keeps the full pre-combat set)
    TeraK,        // Terastodon ETB destroy-K narrowing opened: enumerate the full K = 0..cap fan
                  // instead of the USER's lethality-window K-set (2026-08-20: K=0 only when a real
                  // threat can drop, the K that kills next turn, the K that kills the turn after,
                  // K=max when a team-pump haste finisher (Craterhoof) is also in hand; human play
                  // always keeps the full fan)
    Replicate,    // REPLICATE COUNT opened as a searched plan dimension: enumerate one cast variant
                  // per k (extra token copies, priced into the cast's cost) instead of leaving the
                  // count to the greedy-max sink at resolution. Pruned by default because the sink
                  // is already budget-correct (SinkCostWithLineHold) and the fan multiplies every
                  // Sliver in hand; human play always keeps the full fan, so the person -- not a
                  // greedy at resolution time -- decides how many copies the turn's mana buys
    DigResolve,   // the dig loop's nested BREAKPOINT RE-SOLVE opened: re-solve on every nonland
                  // drawn, instead of only when something in hand is actually castable with the
                  // mana available (FluctuatorProvider::DigResolveOnlyWhenCastable). This is a
                  // 5f PERFORMANCE gate, not a quality one -- see the hook's comment for the
                  // soundness argument. Default (pruned) is the cheap form for the one deck that
                  // opts in; every other deck never queries it.
    DigChain,     // the dig loop's two TREASURE HUNT stopping conditions lifted: the hard 16-dig
                  // per-turn guard (DecisionProvider::MaxDigsPerTurn) and the `break` taken right
                  // after the nested re-solve deploys the card just drawn
                  // (DecisionProvider::DigContinueAfterResolve). Unlike most gates these WIDEN
                  // rather than narrow -- opening them reaches strictly more states -- so the
                  // callsites read `unpruned || provider-opts-in`, the inverse of DigResolve's
                  // `provider-opts-in && !unpruned`. On Fluctuator the 16-cap alone makes a T3 kill
                  // arithmetically impossible with one Drannith Stinger (16 pings < 20 life).
    DevourCount,  // devour (CR 702.81) count fan restored to the full k = 0..(own creatures) instead
                  // of DecisionProvider::DevourCountCandidates' short list. The candidates are points
                  // on ONE nested ladder (DevourRankOrder), so opening this adds back the rungs
                  // between them -- the fodder the provider argued is strictly worse kept. Human
                  // play always keeps the full fan, so a person picks the count themselves.
    KarooBounce,  // Karoo bounce (Plan::bounce_choice) candidate set opened to every returnable land
                  // instead of DecisionProvider::BounceSearchCandidates' narrowed set (the easy-case
                  // dominance folds). Human play never fans it: the human answers the bounce prompt.
    LandPick,     // land-search pick PRUNE lifted: the search branches every pick of a land search
                  // instead of DecisionProvider::LandSearchPickWidth's leading entries (Landfall's
                  // colour-sequence rule prunes a basic search to ONE pick, USER 2026-10-16). Human
                  // play never prunes: the human answers the tutor_etb prompts.
    CounterPing,  // Walking Ballista's counter pings (2026-10-27): the per-target ping COUNT and the
                  // face-ping offer opened to the generic full set instead of the deck provider's
                  // CounterPingCounts narrowing (LifegainHeliodComboProvider, MTG_LHC_PING_PRUNE). The
                  // 33rd gate: the masks were widened to 64 bits for it. Human play always sees every ping.
    FixedBurnTarget, // fixed direct-damage targets/pairs: full rules-legal axis (also Grim Lavamancer's ping
                     // targets, DecisionProvider::GraveyardDamageTargetCandidates -- the gate masks are full)
    FireblastPair,   // Midrange Burn: restore every legal Mountain pair for Fireblast's alternative cost
    FireblastPaid,   // Midrange Burn: restore the printed-cost cast below its optimistic mana ceiling
    LavamancerFuel,  // Midrange Burn: restore every graveyard fuel pair for Grim Lavamancer
    EtbColor,        // Hydras: Gauntlet of Power's searched colour fan opened to its whole menu instead of
                     // HydrasProvider::EtbChoiceCandidates' green-only dominance prune
    EtbFight,        // Hydras: Voracious Hydra's fight-mode targets restored (HydrasProvider::EtbFightTargets
                     // prunes every one: a fight can only damage our Hydra vs the passive opponent)
    CounterDestroy,  // Hydras: Steelbane Hydra's destroy targets restored to every legal artifact/enchantment
                     // (HydrasProvider::CounterDestroyArtEnchTargets' dominance prune drops our own); Beasts E:
                     // also Migloz, Maze Crusher's oil-costed destroy (the root DecisionProvider's heuristic prune
                     // of our own targets, USER 2026-11-21)
    SurgicalSubset,  // Mill: restore every optional-copy subset for Surgical Extraction
    SurgicalTarget,  // Mill: restore every speculative Surgical target name
    SurgicalCost,    // Mill: restore Surgical's black-mana cast beside the life-paid cast
    MillControl,     // Mill: restore Counterspell, Drown in the Loch and Fatal Push casts
    OboroBounce,     // Mill: restore Oboro's self-bounce when another land is in hand
    HedronZeroTrigger, // Mill: retain all 16 Hedron policies on plans with no possible trigger
    HedronUnusedBits, // Mill: retain all 16 masks even when fewer than four trigger bits can be read
    Champion,        // Red Elementals: CHAMPION's exile pick restored to every candidate + the decline
                     // (RedElementalsProvider::PruneChampionCandidates' doomed-attacker prune)
    ChampionMain2,   // Red Elementals: a no-haste champion card's PRE-combat hardcast restored
    PeaksTarget,     // Creature Burn: Teetering Peaks' pump target restored to every class
                     // (CreatureBurnProvider::LandEtbPumpTargetOrder's plain-attacker prune)
                     // (RedElementalsProvider::CollectedActionAllowed, the USER's Nova Chaser main-2 rule)
    SeaWave,         // Sea Creatures: Whelming Wave's cast restored (SeaCreaturesProvider::NeverCast, USER 2026-11-16)
    SeaBounce,       // Sea Creatures: Hullbreaker Horror's / Brinelin's bounce-trigger targets restored (SeaCreaturesProvider::BounceTriggerDeclineOnly, USER 2026-11-16)
    SagaSteal,       // Kiora Bests the Sea God III: the full steal-target list (DecisionProvider::RestrictSagaStealCandidates' sound folds lifted)
    SeaSin,          // Sea Creatures: Sin's searched counter-harvest subsets restored (SeaCreaturesProvider::CounterHarvestSearchSubsets, USER 2026-11-17)
    SeaGorger,       // Sea Creatures: Trench Gorger's full exile menu restored (SeaCreaturesProvider::RestrictExileLibraryLandsMenu, USER 2026-11-16)
    GorgerZero,      // Trench Gorger: the "search and exile 0" entry restored (DecisionProvider::RestrictExileLibraryLandsMenu's 0/0 prune)
    ReflectTarget,   // damage reflection (core/DamageReflection.h): a reflection trigger's target set
                     // restored to every legal target -- the engine's sound own-face fold (F1) and the
                     // provider's ReflectTargetCandidates restriction both lifted
    RedirectWindow,  // Stuffy Doll (step 9b): en-Kor pulls / {0} shields offered in EVERY damage event instead of
                     // StuffyDollProvider::RedirectWindowAdmitted's our-sweeper-only prune (USER 2026-11-17)
    GcHost,          // Stuffy Doll (step 9b): Guilty Conscience's host set restored to every legal host instead of
                     // StuffyDollProvider::DamageBackAuraHostCandidates' one-host (split case: two) prune (USER)
    EscapeTarget,    // Stuffy Doll (step 9b): Loran's Escape's target set restored to the engine's folded list
                     // instead of StuffyDollProvider::IndestructibleGrantTargetCandidates' one-target prune (USER)
    StuffyScry,      // Stuffy Doll (step 9d): Loran's Escape's searched scry keeps BOTH dispositions instead of
                     // StuffyDollProvider::ScryVerdict's firm keep / bottom prune (USER 2026-11-17 ~23:25)
    ExtraTurnTarget, // Extra Turns: Time Warp's / Walk the Aeons' OPPONENT target restored (DecisionProvider::OffersExtraTurnOpponentTarget, USER 2026-11-18)
    HeuristicRequired, // "a provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): every deck's policy for a registered
                       // decision is LIFTED to the engine's searched default where the engine site reads
                       // RequiredHeuristicPolicyLive. Measurement only.
    OpponentDraw,    // the OPPONENT target of Garth One-Eye's conjured Braingeyser and of Unite the Coalition's draw
                     // mode opened to every count, lethal or not (DecisionProvider::OpponentDrawCandidates prunes it
                     // to the minimal lethal count; USER 2026-11-17)
    AttackChooseLife, // Elder Gargaroth: the "gain N life" mode restored to the searched mode list
                      // (DecisionProvider::AttackChooseOneModes' life-inert fold; USER 2026-11-21)
    OilGrant,         // Migloz, Maze Crusher: its "{1}, remove an oil counter: vigilance and menace" offered to the
                      // search (DecisionProvider::OffersOilVigilanceMenace's heuristic prune; USER 2026-11-21).
                      // (Migloz's destroy reuses CounterDestroy: the same route, the same "own targets" restore.)
    Proliferate,      // Bloated Contaminator: the combat-damage proliferate's full searched SUBSET menu restored instead of
                      // DecisionProvider::ProliferateCollapse's one-option dominance collapse (Beasts G, 2026-11-22)
    ChannelerOpp,     // Aether Channeler (Flicker int#4): the bounce mode's OPPONENT targets restored to the searched
                      // option list (EtbChooseOneOptions' provisional drop of the passive opponent's permanents)
    ChannelerBounce,  // Aether Channeler (Flicker int#4d): the whole BOUNCE mode restored to the searched option list (USER
                      // ruling 2026-12-18: the search tests only Draw and Bird; the human viewer always offers all three)
    VenserEmblem,     // Venser, the Sojourner's -8 emblem offered to the search (DecisionProvider::OffersVenserEmblem's
                      // goldfish prune; USER ruling 2026-12-19, Flicker item 28)
    VenserTiming,     // Venser, the Sojourner's +2 TIMING rule (DecisionProvider::VenserPlus2PostCombat, Flicker item 17):
                      // every +2 target offered BOTH precombat and post-combat (the rule's A/B arm and completeness backstop)
    BlinkFungible,    // Flicker perf 3 (USER 2026-12-19): the end-step blink's FUNGIBLE identity fold (CardDefinition::
                      // blink_fungible_sig: Wall of Blossoms == Wall of Omens) restored to the name/MV/PT class key
    BlinkOrder,       // Flicker perf 3 (USER 2026-12-19): the end-step blink MULTISET fold (interchangeable triggers take
                      // their classes in one canonical order) restored to every ordered sequence
    FlickerTier,      // Flicker perf 3 (USER 2026-12-19): the flicker-target TIER prune (DecisionProvider::
                      // FlickerTargetTier: low-value Reflector Mage / Birds, worst Soulherder) restored to every target
    ChannelerBird,    // Flicker perf 8 (USER 2026-12-18 / 12-19): Aether Channeler's Bird mode at the end step offered even
                      // when it cannot move the visible clock (DecisionProvider::EtbChooseTokenAdmits), and the Channeler
                      // end-step blink target it drops restored
    _Count
};
// The gate masks are a std::bitset (widened from a uint64_t on 2026-11-21, Beasts E: OilGrant was the 65th gate).
constexpr int kUnprunedGateBits = 128;
using UnprunedGateMask = std::bitset<kUnprunedGateBits>;
static_assert(static_cast<int>(UnprunedGate::_Count) <= kUnprunedGateBits, "UnprunedGate masks are 128-bit");

// True if `g` should be un-pruned for this run: the global MTG_UNPRUNED opens all gates,
// else MTG_UNPRUNE=<list> opens the named subset. Same human-play suppression as the no-arg
// form. Default (neither env) => false.
bool DecisionUnpruned(UnprunedGate g);
// MTG_FLICKER_LOCK_CARVE (DEFAULT ON; =0 off): the free-turn LOCK carve-out of the flicker-target tier prune and of
// Aether Channeler's bounce restriction (USER 2026-12-19; DecisionProvider::FlickerTargetTier).
bool FlickerLockCarveOn();

// DecisionProvider::OpponentDrawCandidates' default body with its two process-static reads (MTG_UNPRUNE
// and HumanPlayActive) passed in, so a unit test can pin every branch. See the virtual's comment.
std::vector<int> OpponentDrawCandidatesFor(const GameState& s, const CardDefinition& def, int max_picks,
                                           int draws_per_pick, bool unpruned, bool human);

// DecisionProvider::AttackChooseOneModes' default body with MTG_UNPRUNE passed in (unit-testable): order token,
// draw, life; drop life when s.deck_life_inert && !s.own_death_live && !unpruned. See the virtual's comment.
void RestrictAttackChooseOneModesFor(const GameState& s, std::vector<int>& modes, bool unpruned);

// DecisionProvider::CounterDestroyArtEnchTargets' default body with MTG_UNPRUNE passed in (unit-testable): every
// legal target, except that an OIL-costed source (Migloz, Maze Crusher: remove_counter_destroy_art_ench_oil > 0) is
// never offered one of our OWN permanents unless `unpruned` (USER 2026-11-21 heuristic prune). See the virtual.
std::vector<int> RestrictCounterDestroyTargetsFor(const GameState& s, int controller, const Permanent& src,
                                                  const std::vector<int>& legal, bool unpruned);

// DecisionProvider::ProliferateCollapse's default body with MTG_UNPRUNE passed in (unit-testable): true (collapse the
// proliferate menu to the one dominant subset, ProliferateDefaultSubset) iff !unpruned and EVERY candidate is
// ProliferateCandBeneficial. See the virtual's comment.
bool ProliferateCollapseFor(const GameState& s, int controller, const std::vector<ProliferateCand>& cands,
                            bool unpruned);

// A/B gate for the learned mid-game evaluator (MTG_EVAL_MODEL). Default OFF: even when a deck ships
// an eval sidecar, the learned plan ranking is used only when this is set, so every existing ground
// truth stays byte-identical until an eval model is deliberately enabled. Reads the env once (mirrors
// DecisionUnpruned). See docs/design/learned-d0-policy.md.
bool UseLearnedEval();

// Gate for the learned leaf VALUE model (MTG_VALUE_MODEL). ADOPTED default-ON 2026-07-11
// (06e6ebe7): when a deck ships a value sidecar the learned estimate replaces the horizon rollout
// unless MTG_VALUE_MODEL=0. See UseValueModel() in the .cpp for the adoption record. Reads env once.
bool UseValueModel();

// Gate probe: run a deck once with the probe ON, then read QueriedGatesMask() to learn which gates
// have a live decision point for that deck. A gate NOT in the mask has no reachable callsite (no
// matching cards / rituals / dig source), so opening it provably changes nothing -- skip sweeping it.
// The mask accumulates across all threads/games since SetGateProbe(true). GateName maps enum->name.
void        SetGateProbe(bool on);
UnprunedGateMask QueriedGatesMask();
const char* GateName(UnprunedGate g);
// Is the probe armed RIGHT NOW? Read by anything that would otherwise skip a DecisionUnpruned
// callsite as provably-dead work: the probe measures REACHABILITY, so a skipped query would show
// up as a gate with no live decision point and be dropped from a sweep. Callers that consult this
// disarm their own short-circuit while probing (TurnSolver's SubsetFilterPre is the one caller).
bool        GateProbeArmed();

// The tutor candidate list every engine site uses. Autonomous play: exactly the provider's
// TutorCandidates. HUMAN play runs with the Tutor gate unpruned so the player sees every legal card,
// and most providers answer that with the raw LIBRARY order -- so the viewer's "AI pick" (the first
// candidate, baked into the first plan variant) was an arbitrary card: Hinata seed 2 offered Gamble ->
// Distorting Wake, a card the deck's own ranking calls inert (USER 2026-10-06). Here the full list is
// kept, but the provider's SHIPPED ranking (the pruned answer, computed with the unpruned gates handed
// back) goes first. Nothing is removed; only the order changes, and only in human play.
class DecisionProvider;
// PROOF INSTRUMENT (diagnostic only): a provider whose candidate rule prints a proof trace at a REAL tutor
// resolution (Bruna: MTG_TRACE=wishproof / armoryproof) also stashes the rule's set here (thread-local), and
// MTG_TUTOR_CHOSEN_RANK's [tutor-chosen] line appends it -- one line per resolution carrying BOTH the
// committed fetch and the rule's set, so a control arm's fetch is attributable inside a pooled batch.
// Empty unless such a trace is on; reading it clears it. Never read by play.
std::string TakeTutorProofSet();
std::vector<std::string> RankedTutorCandidates(const DecisionProvider& prov, const GameState& s,
                                               int controller, const CardParams& pp);

// ---- discard_dist: the shared distance-to-castable model for the cleanup-discard buckets ----------
// docs/design/discard-distance-model.md. USER 2026-10-10: "For Distance to castable I think it makes
// sense to have a smarter model if we can." Replaces the fixed P(play)-by-sources-short table (1.0 / 0.70
// / 0.35 / 0.10 / 0.03) with: the board's mana, the KEPT hand lands played one per turn, and lands drawn
// from the library at its actual land / colour density (counts only -- never order), discounted per turn
// of delay. A deck combines the factor with its own value: EV = CastFactor x value.
namespace discard_dist
{
constexpr int    kHorizon = 4;      // our next 4 turns: draw 1, then at most one land drop, each
constexpr double kGamma   = 0.75;   // value kept per turn of delay (a goldfish deck closes on T4-6)

// The board and library, read once per CleanupDiscardCandidates call. Colours are W U B R G (Color order).
struct Census
{
    int board_mana = 0;                 // next turn: lands + mana rocks + mana creatures we control
    std::array<int, 5> board_src{};     // per colour: how many of those can make it (a dual counts for both)
    int lib_n = 0, lib_lands = 0;       // library size and lands in it
    std::array<int, 5> lib_src{};       // per colour: library lands that can make it
};
Census BuildCensus(const GameState& s, int me);

// One kept hand land: what it adds the turn after it is played (the same turn unless it enters tapped).
struct LandDrop { int mana = 1; unsigned colours = 0; bool tapped = false; };
LandDrop LandDropOf(const CardDefinition* d);

// P(X >= k), X ~ Hypergeometric(population N, K successes, n draws). Fixed-order products of small
// integer ratios: bit-identical on every platform (no std::pow / lgamma -- the Windows parity rule).
double HyperAtLeast(int N, int K, int n, int k);

// P(castable by our t-th next turn), t = 1..kHorizon, monotone. `mana` is the cost AFTER the caller's
// reductions (and cumulative for a duplicate); `pips` its coloured pips (W U B R G); `kept` the hand
// lands the bucket rule keeps; `extra[t-1]` mana the caller adds by turn t (a dork it will cast, ...);
// `extra_src[t-1]` the coloured sources among that mana (W U B R G), when it has a colour.
using ColourCredit = std::array<std::array<int, 5>, kHorizon>;
std::array<double, kHorizon> CastProbByTurn(const Census& c, int mana, const std::array<int, 5>& pips,
                                            const std::vector<LandDrop>& kept,
                                            const std::array<int, kHorizon>* extra = nullptr,
                                            const ColourCredit* extra_src = nullptr);
// sum_t (P(t) - P(t-1)) x kGamma^(t-1), plus a floor of 0.02 x kGamma^kHorizon for the stranded mass.
double CastFactor(const std::array<double, kHorizon>& p_by_turn);
// Convenience: the factor for a card at its printed cost (or `mana_override` >= 0 after reductions).
double CastFactorFor(const Census& c, const CardDefinition& d, const std::vector<LandDrop>& kept,
                     int mana_override = -1, const std::array<int, kHorizon>* extra = nullptr,
                     const ColourCredit* extra_src = nullptr);
}   // namespace discard_dist

class GenericProvider : public DecisionProvider
{
public:
    bool FetchLineRankEnabled(const GameState& s) const override;
    std::array<int, 6> FetchLineRankKey(const GameState& s, int controller,
                                       const std::vector<Action>& actions,
                                       const std::string& target) const override;
    bool TakeFreeCast(const GameState&, int, const CardDefinition&) const override;

    const char* Name() const override { return "Generic"; }
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    std::vector<std::string> FetchCandidates(const GameState&, int, const CardParams&) const override;
    bool        CanAutoFireAltPayload(const GameState&, int, const CardDefinition&) const override;
    bool        HasAnyDigSource (const GameState&) const override;
    bool        ShouldConsiderDig(const GameState&) const override;
    std::string SelectDigSource (const GameState&, const ManaPool&, bool&) const override;
    // DigDecisionSearched is DELIBERATELY LEFT AT THE BASE'S `false` for the generic provider, and
    // that is a reversal worth recording because the obvious reading of the standing directive
    // (USER 2026-08-28: "we can certainly have a heuristic to help make the decision... but it
    // should be searched otherwise") points the other way. It was implemented as `true` first.
    //
    // USER 2026-09-29, on cycling a Basri to find a better threat: *"that would be mostly just when
    // using clairvoyance. I believe a non-clairvoyant engine would not want to do so (or only very
    // rarely)."* That is the objection, and it is specific to THIS axis rather than a general
    // suspicion of search. The rollout knows the draw order. A dig is the one decision whose entire
    // payoff IS the next card, so a clairvoyant rollout will cycle exactly when it can see the
    // top card is better -- manufacturing a gain no real game can reproduce. It is the same effect
    // treasure_hunt's flood-engine adoption measured and discounted: non-clairvoyant play better by
    // -0.034/-0.123, clairvoyant "better" by +0.11..+0.125 of FAKE known-draw speed.
    //
    // The 2026-08-28 directive stands where it was given -- Auras, Fluctuator and Dragons opt in on
    // their own measured evidence, and none of them is affected by this line. What generalises to
    // every OTHER deck is the heuristic, which is why ShouldConsiderDig carries the judgement and
    // the searched fan-out is left to providers that have shown it pays. It also happens to cost
    // nothing: no dig axis means no per-plan fan-out and no budget churn (USER, same day: "If there
    // are losses due to budget churn you can feel free to restrict the usage").
    //
    // 2026-10-13 -- WHAT `false` NO LONGER MEANS. With no axis, every plan's apply DUG whenever the
    // gate passed: the search was never offered "don't" (FiveColour gi1106's T2 Triome cycle starved
    // the main-2 Faeburrow). USER: "'Main 1's automatic cycle' ... It shouldn't be automatic." Under
    // MTG_DIG_SEARCHED_CHOICE (default ON) each base plan gets a NO-DIG TWIN, so the gate below still
    // RESTRICTS (no gate, no dig) but where it passes the search chooses. Still no dig-while-affordable
    // variant -- that half of the 2026-09-29 ruling stands. docs/design/generic-dig-gate.md.
    int         LandsEdgeFireCount(const GameState&, int) const override;
    bool        WantVialCharge(const GameState&, const Permanent&) const override;
    bool        ScryKeepOnTop(const GameState&, const Card&) const override;
    bool        CastEnablerFirst(const GameState&, const std::string&) const override;
    bool        DiscardLandsFirst(const GameState&) const override;
    bool        ShouldEmitRiskyAltPayload(const GameState&, int, const CardDefinition&, bool) const override;
    bool        ShouldStageSpectacleDraw(const GameState&, int, const CardDefinition&) const override;
    bool        ShouldCastDrawEngine(const GameState&, int, const CardDefinition&) const override;
    std::string PostDrawKeepLandName(const GameState&, int) const override;
    bool        HasExtraLethalModel() const override;
    int         ExtraLethalDamage(const GameState&, const std::vector<const CardDefinition*>&) const override;
    bool        ArchetypeCardValue(const GameState&, const CardDefinition&, int, int&) const override;
    bool        ShouldAttackWith(const GameState&, const Permanent&) const override;
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    std::vector<int> XCandidates(const GameState&, const CardDefinition&, int) const override;
    int         ManaSourceRank(const GameState&, const CardDefinition&) const override;
    // Attack-turn body order (MTG_ATTACK_BODY_TAP_ORDER): see DecisionProvider::ManaSourceHoldValue.
    int         ManaSourceHoldValue(const GameState&, const Permanent&, const CardDefinition&) const override;
    int         EtbChosenColor(const GameState&, int controller,
                               const CardDefinition&) const override;
    double      NcLandDropTempoBonus(const GameState&, int) const override;
};

// =============================================================================================
// DeckProvider -- the base EVERY deck-specific provider derives from.
//
// USER DIRECTIVE 2026-09-18: *"Can we stop allowing decks to be lazy about providers? ... even
// better would probably be to always create a new provider and just derive from a different one if
// there is code to reuse."*
//
// THIS REVERSES THE OLD DOCTRINE, which was written into SelectDecisionProvider a dozen times as
// "a deck earns its own provider only once it has a MEASURED hook to hold, and until then it gets
// no narrowing at all". That rule was protecting a real property -- do not bolt unmeasured
// heuristics onto a deck -- but it conflated two different things and paid for it:
//
//   * a JUDGEMENT hook (tutor width, cast order, discard buckets) genuinely must be measured
//     before it is adopted, because a wrong one silently plays worse; but
//   * `ProvenWinlessThisTurn` is NOT a judgement. It is a PROOF, its contract is one-sided, and a
//     correct one cannot change play or labels at all -- it can only make the search cheaper.
//
// Routing a deck to GenericProvider to decline the first silently also declined the second, because
// the generic certificate is `return false`. Measured cost on Fungus: the certificate fired 0 times
// in 13,212 checks while 93.7% of enumerated plans sat at horizon-edge nodes that are 99.98%
// no-win. Implementing it was a 1.9x label speedup with byte-identical labels
// (docs/design/fungus-token-search-cost.md). The deck had been "correctly" lazy for months.
//
// So: an empty derivation costs NOTHING -- it inherits every judgement hook byte-for-byte, which is
// exactly the no-narrowing property the old rule wanted -- while giving the deck a PLACE for a
// proof and a NAME in the audit. Laziness now has to be declared rather than defaulted into.
//
// The pure virtual below is the enforcement: a new deck provider does not compile until somebody
// answers the certificate question. `scripts/provider_audit.py --check` closes the other half (a
// provider that inherits an ANSWER from another deck's provider, which the compiler cannot catch).
// =============================================================================================

enum class CertState
{
    Implemented,   // ProvenWinlessThisTurn is overridden here and proves something
    NotAssessed,   // nobody has looked yet. Legal, but it is now VISIBLE instead of implicit
    Inapplicable,  // looked, and this deck cannot support a sound certificate -- `why` says why
};

struct CertStance
{
    CertState   state;
    const char* why;   // never null: for NotAssessed say what would have to be checked
};

class DeckProvider : public GenericProvider
{
public:
    // Every deck-specific provider must answer this. See the block above for why it is pure.
    virtual CertStance Certificate() const = 0;
};

// Cantrip chains with instant/sorcery cast payoffs. The bucket prototype is
// UNADOPTED: provider policy only, with independent pooled A/B restoration.
class CantripsProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Cantrips"; }
    // The USER-reviewed complete cast order (2026-12-27), MTG_CANTRIPS_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    std::vector<int> CleanupDiscardCandidates(const GameState&, const std::vector<std::string>*) const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;   // cantripsbuckets::On()
    bool ShipsBucketBottoming(const GameState&) const override;      // MTG_CANTRIPS_BUCKET_BOTTOM && buckets on
    KeepGuard KeepFloor(const std::vector<Card>&, int, bool) const override;   // MTG_CANTRIPS_KAROO_MULL
    std::vector<int> CleanupDiscardShedOrder(const GameState&, const std::vector<std::string>*) const override;
    bool CleanupDiscardShedStable() const override;
    std::vector<int> PutBackRanking(const GameState&, int) const override;
    bool PutBackRankingPerCard(const GameState&) const override;
    bool PutBackSingleCandidate(const GameState&) const override;
    std::vector<int> LookTakeRanking(const GameState&, const std::vector<Card>&) const override;
    int LookTakeSearchCap(const GameState&) const override;
    bool ReorderKeepShuffleOnly(const GameState&) const override;
    bool ReorderSingleCandidate(const GameState&) const override;
    bool ScrySingleCandidate(const GameState&) const override;
    bool SearchesNonBurnCastScry(const GameState&) const override { return true; }   // Opt / Preordain twins (its analysis)
    bool ScryKeptOrder(const GameState&, const std::vector<Card>&, std::vector<int>&) const override;
    TopDisposition TopDispositionPick(const GameState&, const std::vector<Card>&, LookKind, int) const override;
    bool OffersOpponentLookTarget(const GameState&, const CardDefinition&) const override;
    bool LifeOnlyPhyrexianCast(const GameState&, const CardDefinition&) const override;
    bool OffersPriorityInstantCast(const GameState&, const Action&) const override;
    bool OffersAnyPriorityInstantCast(const GameState&) const override;
    CertStance Certificate() const override
    { return {CertState::NotAssessed,
        "Cast damage, token production, mana bursts and Ring combat require a reachable-state bound."}; }
};

// Triple's policies start from the neutral deck surface, without Stompy's
// creature tutor, cast-tier or cleanup assumptions.
class TripleTriadProvider : public DeckProvider
{
public:
    const char* Name() const override { return "TripleTriad"; }
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // USER 2026-12-18: "in this deck I would only consider holding if we have a topdeck setup that we don't
    // want to disturb". MTG_TRIPLE_FETCH_HOLD_TOP (DEFAULT ON): hold only while the deliberately stacked card
    // (a tutor-to-top) is still on top; =0 restores always-hold.
    bool ConsiderFetchHold(const GameState&, const CardDefinition&) const override;
    // USER fetch doctrine (2026-12-18, see docs/design/triple-preparation-branching-20261218-claude.md):
    // Forests first (2), then the colour of the likely first drop (Triple Triad: red), white second, blue
    // rarely early. MTG_TRIPLE_FETCH_RANK (DEFAULT ON): the order + a width of 1 (2 when the top pick enters
    // tapped and the next does not); =0 restores the generic order and full width.
    void LandSearchFetchPickOrder(const GameState&, int, int, int, bool, bool, std::uint16_t, std::uint16_t,
                                  std::vector<std::vector<std::string>>&) const override;
    int LandSearchFetchPickWidth(const GameState&, int, int, int, bool, bool, std::uint16_t, std::uint16_t,
                                 const std::vector<std::vector<std::string>>&) const override;
    bool LandSearchPickOrderKey(const GameState&, int, std::uint64_t&) const override;
    // USER 2026-12-18: "the land enchantments should be stacked on a forest (preferably a stomping ground or
    // the like) to get the best use of untaps." MTG_TRIPLE_AURA_STACK (DEFAULT ON); =0 no narrowing.
    std::vector<int> LandAuraHostCandidates(const GameState&, int) const override;
    // USER 2026-12-18 on Enlightened/Worldly fail-to-find: "The find nothing option is worse than not
    // casting except because of clairvoyance. Arguably you could say because of cards you know about on
    // top, but this deck doesn't run Brainstorm or other cards that like to stick junk on top."
    // MTG_TRIPLE_TUTOR_NO_WHIFF (default on) drops the whiff whenever a legal pick exists.
    bool TutorFailToFindSearched(const GameState&, const CardDefinition&) const override
    { static const bool s_on = EnvOn("MTG_TRIPLE_TUTOR_NO_WHIFF", true); return !s_on; }
    // USER 2026-12-18: "But most redundant search-to-top effects should just be used to drop something for
    // free with Triple Triad." An empty TutorCandidates list (e.g. Enlightened with Triad held and already
    // castable) means HOLD the tutor, not cast it to whiff. Under MTG_TRIPLE_ET_HELD (default on).
    bool TutorNeedsCandidate(const GameState&, int, const CardParams&) const override
    { static const bool s_on = EnvOn("MTG_TRIPLE_ET_HELD", true); return s_on; }
    CertStance Certificate() const override
    { return {CertState::NotAssessed, "Extra turns, upkeep exile and free top/hand casts require reachable-state verification."}; }
    // USER 2026-12-18 (Worldly, and by the same doctrine Congregation): "it should always get something
    // powerful that will end the game earlier if we can drop something for free. The whole creature list
    // would be a poor choice." With Triad / One with the Multiverse out, Congregation's package is built
    // from the threats only. MTG_TRIPLE_WORLDLY_ELDRAZI (DEFAULT ON).
    void OrderedTutorTopCandidateFilter(const GameState&, int, const CardParams&,
                                        std::vector<std::pair<std::string,int>>&) const override;
    // USER 2026-12-18 on Congregation at Dawn before an enabler: "I essentially always hold it, but I could
    // see an argument in the situation where you know you can bring the engine online in the next couple of
    // turns." / "So it would be a hold unless you have a setup in mind." MTG_TRIPLE_CONG_SETUP (DEFAULT ON).
    bool OrderedTutorTopHold(const GameState&, int, const CardParams&) const override;
    std::optional<std::vector<std::string>> OrderedTutorTopSinglePackage(
        const GameState&, int, const CardParams&,
        const std::vector<std::pair<std::string,int>>&) const override;
    // MTG_TRIPLE_LAZY_CTT (DEFAULT ON, exact): Ulamog's cast-trigger target fan held lazily, as Blood Sun's.
    bool LazyCastTriggerTargetFan() const override;
    // CAST ORDER -- the USER-approved FULL order (2026-12-27, docs/design/cast-order-drafts-cantrips-pw-triple.md, "Triple
    // Triad (15 nonland names)": "Cantrips and Triple orders OK as drafted"; answer 13: the tutor order is a don't-care).
    // One distinct rank per card, keyed off card params: Utopia Sprawl 10, Wild Growth 20, Overgrowth 30, Arbor Elf 40,
    // Voyaging Satyr 50, One with the Multiverse 60, Triple Triad 70, Kozilek 80, Emrakul 90, Ulamog 100, Platinum Emperion
    // 110, Terastodon 120, Enlightened Tutor 130, Worldly Tutor 140, Congregation at Dawn 150; an off-list card (a screening
    // arm) lands by its generic tier (200 + generic). MTG_TRIPLE_CAST_ORDER (DEFAULT ON, heurarm slot); =0 -> generic.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    const char* CastOrderTierName(int rank) const override;
    // THE TUTOR-STACK PRUNE (USER 2026-12-27, MTG_TRIPLE_TUTOR_NO_BURY, DEFAULT ON by USER ruling: "Yes, it should be on by
    // default. As usual we should test it out, but I expect there to be no issues beyond the odd clairvoyance seeing
    // different draws."). No search-to-top tutor while a card an earlier tutor stacked is still unconsumed on top
    // (StackedTopUnconsumed), nor in response to our own tutor-to-top on the stack (its card would be shuffled away by the
    // one below before any consumer acts); and no base plan whose tutor-to-top casts would bury a stacked card with no
    // consumer in the plan (PlanListAdmit). RESTRICTION only; the pass / do-nothing plan is never touched.
    bool OffersPriorityInstantCast(const GameState&, const Action&) const override;
    bool PlanListFilterLive(const GameState&) const override;
    void PlanListAdmit(const GameState&, const std::vector<PlanView>&, std::vector<char>&) const override;
    bool PlanListAdmitReadsLazyViews(const GameState&) const override { return true; }   // reads actions only
    bool PlanListAdmitActionsOnly(const GameState&) const override { return true; }      // one verdict per lazy fan
    static bool TutorNoBuryOn();
    // The tutor-to-TOP reset while a One with the Multiverse is ours (MTG_TRIPLE_TOP_RESOLVE, DEFAULT ON, completeness).
    bool TopResolveOptInAt(const GameState&) const override;
    static bool StackedTopUnconsumed(const GameState& s);
    // THE CLEANUP-DISCARD BUCKETS (USER-ruled 2026-12-27: docs/design/discard-bucket-drafts-curses-pw-triple.md, "Triple
    // Triad" + revision 1's Eldrazi rule (Q7) and mana quotas (Q8); VERBATIM above TripleTriadProvider::BucketDiscardOn).
    // Quota-first, board netted first: a land floor (3 lands board + hand, one hand land, a Forest and a red source); ONE
    // Triple Triad (or one Enlightened Tutor as its proxy); mana toward Triad (6 sources, RRR); one Congregation; the threat
    // lines (One with the Multiverse, the route / stacker Enlightened Tutor, one Worldly Tutor, the Eldrazi while a route to
    // One with the Multiverse exists; promoted with One with the Multiverse out or castable next turn); mana toward One with
    // the Multiverse (8 sources, UU) last. Emperion, route-less Eldrazi, extra tutors and the mana overflow shed first.
    // ONE index through CleanupDiscardRankingWithOrder. MTG_TRIPLE_BUCKET_DISCARD (heurarm TRIPLE_BUCKET_DISCARD), DEFAULT
    // ON (USER-directed); =0 -> the generic max-MV ranking. Not prefix-stable while on (the quotas read the hand).
    static bool BucketDiscardOn();
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // London bottoming by the buckets (docs/design/bucket-bottoming-test-lever.md): every quota counts hand + OUR
    // battlefield, so on the empty pre-game board they measure the hand alone (test_triple_discard.cpp pins the draft's
    // "Bottom 1" / "Bottom 2" examples there). A policy switched off has no policy to bottom by.
    bool HasCleanupDiscardPolicy(const GameState&) const override { return BucketDiscardOn(); }
    // SHIPPED pre-keep-table bucket bottoming (MTG_TRIPLE_BUCKET_BOTTOM && the buckets on); see the definition.
    bool ShipsBucketBottoming(const GameState& s) const override;
    // The full shed order (most expendable first; staged cards omitted), before the engine's protections. Exposed for
    // the unit tests.
    static std::vector<int> BucketShedOrder(const GameState& s);
};

// Zombies starts with the generic search policy. Its own provider gives future
// deck-specific pruning and certificates a distinct, auditable home.
class ZombiesProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Zombies"; }
    // The USER-reviewed complete cast order (2026-12-31), MTG_ZOMBIES_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    bool CleanupDiscardShedStable() const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Gravecrawler recursion and Gray Merchant devotion need a deck-specific upper bound." }; }
};

class TreefolkProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Treefolk"; }
    bool CyclesAreSearched() const override { return true; }
    std::vector<std::string> SearchedCycleSources(const GameState& s) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Forestcycling and upkeep free casts need a deck-specific upper bound." }; }
};

// Mill's own provider keeps its decisions on the Generic surface. The signature
// is gated on library-mill effects, not on fetch lands shared by other decks.
// Hedron's searched four-trigger periodic target policy is the deck's explicit
// search narrowing (TurnSolver::AppendSubdecisionAxes). It spans all 16 mixed
// patterns and repeats, since held fetchlands can make many trigger choices.
class MillProvider : public DeckProvider
{
public:
    // Mill's Watery Grave preference is its own fetch rule.
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    const char* Name() const override { return "Mill"; }
    // The USER-reviewed complete cast order, MTG_MILL_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): its periodic Hedron Crab target policy (HedronMillTargetPolicyPeriod 4) is this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::HedronMillTarget; }
    std::vector<std::string> FetchCandidates(const GameState&, int,
        const CardParams&) const override;
    // Hedron/Ruin landfall can use a fetchland's second entry later in the turn.
    bool ConsiderFetchHold(const GameState&, const CardDefinition&) const override { return true; }
    bool PreferFetchHoldWhenCastUnaffected(const GameState&) const override { return true; }
    int HedronMillTargetPolicyPeriod() const override { return 4; }
    bool FoldsZeroTriggerHedronPolicies() const override
    { return !DecisionUnpruned(UnprunedGate::HedronZeroTrigger); }
    bool FoldsUnusedHedronPolicyBits() const override
    { return !DecisionUnpruned(UnprunedGate::HedronUnusedBits); }
    bool NarrowsSurgicalSubset(int copy_count) const override
    { return copy_count >= 1 && !DecisionUnpruned(UnprunedGate::SurgicalSubset); }
    void SurgicalTargetCandidates(const GameState&,
        std::vector<SurgicalTargetOption>&) const override;
    bool DefersSurgicalTarget() const override;
    std::string SurgicalCastTarget(const GameState&, const std::string& pin) const override;
    bool LifeOnlyPhyrexianCast(const GameState&, const CardDefinition& def) const override
    { return def.params.surgical_extraction && !DecisionUnpruned(UnprunedGate::SurgicalCost); }
    bool NeverCast(const CardDefinition& def) const override;
    bool OffersSelfBounce(const GameState& state, const CardDefinition& def) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Library depletion and Tasha exile can win this turn; prove a bound over both effects before pruning." }; }
};

// =============================================================================================
// MorphProvider -- the Morph deck (R/G morph-pump aggro; ledger docs/design/analysis-Morph.md).
// Stage 4a (INT-1, 2026-11-11): the deck owns its provider from day one.
//
// DERIVES FROM DeckProvider (the Generic surface), NOT from the provider the list rode before this
// branch existed: AntiLifegainProvider, reached only because Wooded Foothills' fetch sets the `anti`
// signature. None of that provider's hooks is about this deck (lifegain->loss enablers, Reverent
// Silence payloads, its tutor/discard buckets, main-phase condemnation, the fetch-hold-OFF
// FetchCandidates) -- so they are deliberately NOT inherited, and the change of provider is a play
// change that needs its own measurement (reported to the USER). The ONE behaviour kept is the shared
// exalted-aware attack hold (ExaltedAwareShouldAttack, the MirrorwingProvider precedent): this list
// runs 4x Ignoble Hierarch, and a 0-power dork swinging beside the real attacker cancels exalted.
//
// What it adds, every item a SOUND DOMINANCE FOLD (see each definition for the argument):
//   * CastOrderRank + OrderOpaqueCastsByRank: permanents < additive pumps < doublers / double strike.
//   * TrickTargetsAttackersOnly: no trick on a creature that cannot attack this turn.
// The cast order is USER-OWNED: it is reported, never adopted silently.
//
// SIGNATURE (DetectDecisionProvider's `morph`): params carried by no other deck, OR-ed across SEVERAL
// cards so one deckbuilding swap cannot lose the routing -- Wild Defiance's watcher, the power
// doublers (Berserk, Legion Leadership), Temur Battle Rage's temp double strike, Might's main-phase
// pump, Vines' kicked pump, Spellskite's redirect -- and (INT-2) the morph params: morph_cost /
// megamorph_cost, endstep_sacrifice_self, combat_damage_self_may_draw, turned_face_up_return_gy_to_hand.
// =============================================================================================
class MorphProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    bool ShouldAttackWith(const GameState& s, const Permanent& p) const override;
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool OrderOpaqueCastsByRank() const override { return true; }
    bool TrickTargetsAttackersOnly(const GameState& s, const CardDefinition& def) const override;
    bool EndStepSacFaceUpDeadAfterCombat(const GameState& s, const CardDefinition& real) const override;
    // INT-6 USER RULE (2026-11-12): every solo-target trick goes on the LARGEST ATTACKING CREATURE, picked at
    // CAST time (one kTrickBestOwnTarget variant; see the definition). MTG_MORPH_LARGEST_TRICK_TARGET=0 -> the
    // per-creature variants again (A/B arm).
    void TrickTargetCandidates(const GameState& s, const CardDefinition& def,
                               std::vector<int>& out) const override;
    std::vector<int> OwnPumpTargetCandidates(const GameState& s, int controller,
                                             const std::vector<int>& own_attackers) const override;
    // INT-8 (USER rulings R7-R10, 2026-11-12; see each definition). Every one is an EnvOn lever, DEFAULT ON:
    // MTG_MORPH_VINES_KICKED_ONLY (A), MTG_MORPH_CAST_ORDER_R8 (B) + MTG_MORPH_DEN_FLIP_INLINE (C),
    // MTG_MORPH_REDIRECT_GROUP (D), MTG_MORPH_BERSERK_FIRST (E).
    int  TrickKickModes(const GameState& s, const CardDefinition& def) const override;
    bool RedirectTargetedPumpsAsGroup() const override;
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                            const std::vector<int>& sel, bool projected_lethal) const override;
    // INT-9 (USER 2026-11-12, Wooded Foothills: "goldfish can just always get stomping ground"):
    // MTG_MORPH_FETCH_RULE, DEFAULT ON -- crack on play, the dual first.
    bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const override;
    std::vector<std::string> FetchCandidates(const GameState& s, int controller,
                                             const CardParams& fetch_pp) const override;
    // EXISTING PROVIDER PRUNE, PENDING USER REVIEW (2026-11-14): the search fans only the top pick (Stomping Ground
    // under INT-9). This was the base default until the USER ruled the default should search every target ("why do
    // we only try the first candidate by default? ... It's a different story if we have an intentional prune");
    // kept explicit so Morph's play is byte-identical, in both MTG_MORPH_FETCH_RULE arms.
    std::vector<std::string> FetchSearchCandidates(const GameState&, int, const CardParams&,
                                                   const std::vector<std::string>& ranked) const override
    { return FetchTopPickOnly(ranked); }
    // The battlefield fetchland's pick list ranked by THIS provider's FetchCandidates, narrowed to its
    // FetchSearchCandidates (top-1: an existing provider prune, pending USER review), so its activation and its
    // on-play land drop read ONE list (USER 2026-11-14). The order reads hand / board / library order, so the
    // pick-list memo is declined (LandSearchPickOrderKey = false). DecisionProviders.cpp, after GenericProvider.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    void FaceUpRegrowOrder(const GameState& s, std::vector<std::string>& names) const override;
    bool FaceUpTrailFlipAfterTargetCast() const override;
    // R11-R13: MTG_MORPH_WATCHER_IN_PLAN, MTG_MORPH_TBR_OTHER, MTG_MORPH_TIE_NONMANA (each DEFAULT ON).
    bool TrickWatcherVariantsNeedWatcherInPlan() const override;
    bool DoubleStrikeGrantAvoidsDoubleStrikers() const override;
    bool TrickTargetTieAvoidsManaProducers() const override;
    // INT-15: MTG_MORPH_SAMETURN_HARD_CAST (USER P4, heuristic) + MTG_MORPH_TBR_DEAD_FOLD (sound fold), DEFAULT ON.
    bool SameTurnFaceUpPrefersHardCast(const GameState& s, const CardDefinition& real) const override;
    bool DeadDoubleStrikeGrantFold() const override;
    // Morph INT-2d: the playout / d0 pump policy (beyond the horizon only; see the base declaration).
    // MTG_MORPH_GREEDY_TRICK_HOLD=0 restores the cast-every-trick greedy for an A/B.
    bool GreedyHoldsCombatTricksForLethal() const override
    { static const bool on = EnvOn("MTG_MORPH_GREEDY_TRICK_HOLD", true); return on; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A sound winless-turn bound must price the whole pump stack (Wild Defiance "
               "+3/+3 per targeting, Spellskite redirects, doublers, double strike, exalted) on every "
               "attacker that can still swing -- including a face-down creature turned face up with "
               "haste (Blistering Firecat) once morph lands -- before claiming no line wins." }; }
    const char* Name() const override { return "Morph"; }
};

// =============================================================================================
// BoarsProvider -- the Boars deck (R/G Boar ramp-tribal; ledger docs/design/analysis-Boars.md). Created by Boars
// I1 (2026-11-13) because Herald's Horn's creature-type choice is a provider decision.
//
// DERIVES FROM DeckProvider (the Generic surface), NOT from the provider the list rode before this branch:
// AntiLifegainProvider, reached only because the fetchlands' fetch_land_types set the `anti` signature (the
// Morph precedent, word for word). None of that provider's hooks is about this deck, so they are deliberately
// not inherited; the change of provider is a play change for a deck with no ground truth yet. The ONE
// behaviour kept is the shared exalted-aware attack hold (3x Ignoble Hierarch; ExaltedAwareShouldAttack).
//
// What it adds:
//   * ChosenCreatureSubtypeId: Herald's Horn names BOAR. A PROVISIONAL one-option provider prune (Boars D4,
//     surfaced to the USER): Boar is not provably the best type in every state (a Human-heavy remainder would
//     favour Human for Somberwald Sage / Zhur-Taa Druid / Raggadragga), so the choice is a narrowing, not a
//     fold. Human play is offered every creature type the deck carries (the `creature_type` decision).
//
// SIGNATURE (DetectDecisionProvider's `boars`): params carried by no other deck. TODAY: Flinthoof Boar's
// self_haste_cost (I1), Zhur-Taa Druid's tap_mana_damage_each_opponent (I2a), Herald of Ilharg's
// creature_cast_trigger_plus_counters (I2b), End-Raze Forerunners' etb_other_creatures_grant_vigilance (I3a),
// Raggadragga's lord_affects_mana_ability_creatures / attack_untap_mana_ability_attackers /
// cast_trigger_untap_pump_target_min_spent (I3b), Decimator of the Provinces' emerge_cost /
// cast_trigger_team_pump_power (I4), Ilharg, the Raze-Boar's attack_put_creature_from_hand (I5a).
// Herald's Horn's
// upkeep_look_top_chosen_type_to_hand is deliberately EXCLUDED: the Horn is a colourless tribal staple any tribal
// deck may add (the Lightning Greaves / Metallic Mimic exclusion). OWED (I3-I5): OR in each new Boars-only param
// -- Raggadragga's, Decimator's emerge/cast pump, Ilharg's attack put -- so one deckbuilding swap cannot lose the
// routing.
// =============================================================================================
class BoarsProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState& s) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller,
        const CardParams& fetch_pp, const std::vector<std::string>& ranked) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand,
                                  bool basic_only, bool share_land_type, std::uint16_t subtype,
                                  std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand,
                                 bool basic_only, bool share_land_type, std::uint16_t subtype,
                                 std::uint16_t subtype_alt,
                                 const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    bool ShouldAttackWith(const GameState& s, const Permanent& p) const override;
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    bool WantsEmergeVictimRank(const GameState& s, const CardDefinition& spell) const override;
    int EmergeVictimRank(const GameState& s, const CardDefinition& spell,
                         const EmergeVictimRankMetrics& metrics) const override;
    uint16_t ChosenCreatureSubtypeId(const GameState& state, int controller,
                                     const CardDefinition& entering) const override;
    // MTG_BOARS_CAST_ORDER (heurarm BOARS_CAST_ORDER, DEFAULT ON -- AI-drafted, USER-approved 2026-11-14,
    // docs/design/boars-cast-order-2026-11-14.md): Herald's Horn > Lightning Greaves > Herald of Ilharg > the
    // creatures of mana value <= 4 cheapest first > the other 5+ creatures (Ilharg) > End-Raze Forerunners >
    // Decimator of the Provinces; ties by NAME. =0 -> DeckProvider's rank byte-for-byte.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    const char* CastOrderTierName(int rank) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A sound winless-turn bound must price every attacker that can still swing this "
               "turn -- Flinthoof's {R} haste, Lightning Greaves, Ilharg's tapped-and-attacking put, Herald of "
               "Ilharg's counters, End-Raze / Decimator team pumps, Raggadragga's anthem on mana creatures, exalted "
               "and Zhur-Taa Druid's tap pings -- plus the mana a turn can make (Somberwald Sage's creature-only "
               "burst, Gruul Turf), before claiming no line wins." }; }
    const char* Name() const override { return "Boars"; }
};

// Beasts has its own combat-time decisions and post-combat resources. Its signature uses
// mechanics unique to the list, rather than Herald of Ilharg's Boars-shared cast trigger.
class BeastsProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Beasts"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    int LandDropCastOrderRank() const override;
    bool OrderOpaqueCastsByRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
        const CardDefinition& def) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainLive(const GameState& s) const override;
    // Combat damage and toxic/proliferate resolve before this phase. The list has
    // no post-combat burn, drain, mill, extra combat or instant-win action, so a
    // horizon turn that only asks whether main 2 kills can skip that search.
    bool PostCombatCannotKillOptIn() const override { return true; }
    std::vector<int> EtbDigCandidates(const GameState& s, int controller,
        const std::vector<Card>& examined, const std::vector<int>& legal) const override;
    bool OffersOilVigilanceMenace(const GameState& s, const CardDefinition& src) const override;
    std::vector<int> CounterDestroyArtEnchTargets(const GameState& s, int controller,
        const Permanent& src, const std::vector<int>& legal) const override;
    long long NoWinLeafProgress(const GameState& s) const override;
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;
    CertStance Certificate() const override
    { return { CertState::Implemented, "Only an empty action state without poison reach proves this turn winless." }; }
};

// =============================================================================================
// SeaCreaturesProvider -- the Sea Creatures deck (G/U land-Aura ramp into Krakens / Leviathans / Serpents; ledger
// docs/design/analysis-Sea Creatures.md). Created by Sea Creatures I1 (2026-11-16) for the USER's fetch and
// Utopia Sprawl rulings.
//
// DERIVES FROM DeckProvider (the Generic surface), NOT from the provider the list rode before this branch:
// AntiLifegainProvider, reached only because the fetchlands' fetch_land_types set the `anti` signature (the
// Morph / Boars precedent). None of that provider's hooks is about this deck.
//
// What it adds (each a provider prune, default ON with its own =0 lever; human play and MTG_UNPRUNED /
// MTG_UNPRUNE=fetch,landpick,etbcolor keep every legal option):
//   * THE ONE-OPTION FETCH PRUNE (USER 2026-11-16: "misty rainforest should automatically get Breeding Pool, kind
//     of like how Boars gets Stomping Ground", then "These should be heuristically pruned. Though we might want to
//     prioritize Island over forest once the breeding pools are gone"). Every fetch in the list (Misty Rainforest,
//     Windswept Heath, Flooded Strand) searches ONE target: Breeding Pool while one remains, else Island, else
//     Forest, else Hedge Maze (Q2, agent default PROVISIONAL), else the rest by name. MTG_SEA_FETCH_PRUNE=0 restores
//     the full searched set (and the land drop's full fan, OnPlayFetchWidth 0); MTG_SEA_FETCH_ISLAND_FIRST=0 puts
//     Forest before Island (the USER's "might", a Stage 5 A/B). Hooks: FetchLineRankEnabled (off: the reviewed rule
//     owns both routes), LandSearchFetchPickOrder (the order -- one list for the battlefield activation, the on-play
//     land drop AND, through GenericProvider::FetchCandidates, the legacy immediate route), LandSearchFetchPickWidth
//     (the battlefield prune), FetchSearchCandidates (the legacy route's prune), OnPlayFetchWidth,
//     LandSearchPickOrderKey (bits 5-7). The Boars low-life rule is copied: at <= 3 life the width is the full
//     list (a held crack still searches every target -- a Pool would then enter tapped).
//     LOSSY by construction and USER-ruled, the status of the Boars / Morph / FiveColour fetch prunes.
//   * UTOPIA SPRAWL ALWAYS BLUE (USER 2026-11-16: "Utopia sprawl should prioritize blue as well. Green is a minor
//     colour in the deck." and "In fact, we should try a prune to always use blue."). EtbChoiceCandidates returns
//     {U}; MTG_SEA_SPRAWL_BLUE=0 searches the SOUND {U, G} fold (every coloured pip in the list is U or G, so a
//     W/B/R Sprawl is dominated -- re-checked at runtime, SeaListSpendsNonGU). EtbChosenColor (the unpinned
//     entries: rollout leaves, puts, d0) agrees. Exception E1 (USER: "if we need to build an exception for a
//     specific case we probably can just do that rather than dropping the prune"), MTG_SEA_SPRAWL_GREEN_NEED,
//     DEFAULT OFF pending the USER (Q3): green is admitted as a SECOND searched branch when the controller has at
//     most one green-producing permanent and the hand holds two or more other {G} pips.
//
//   * WHELMING WAVE IS NEVER CAST (I2; USER 2026-11-16: "Yes, I would heuristically skip Whelming Wave. Neither of
//     Hullbreaker's abilities are useful in Goldfish, so we can opt out heuristically as well."). NeverCast drops
//     every bounce_all_creatures spell from CollectActions (search, breakpoint continuations, rollouts) with no
//     Hullbreaker exception: in this list every creature we can own is a Kraken / Leviathan / Octopus / Serpent,
//     so the bounce only removes opponent spawns (payoff <= 0) and its one upside, a cast for Hullbreaker
//     Horror's trigger, is itself declined. MTG_SEA_WAVE_NEVER=0 searches the cast again; human play and
//     MTG_UNPRUNE=seawave always offer it.
//   * HULLBREAKER HORROR'S AND BRINELIN'S BOUNCE TRIGGERS ARE ALWAYS DECLINED (I4; USER 2026-11-16: "Neither of
//     Hullbreaker's abilities are useful in Goldfish, so we can opt out heuristically as well." and "Brinelin is
//     the same deal. Unless you can come up with a counterexample I would prune it."). BounceTriggerDeclineOnly is
//     a ONE-OPTION PRUNE per source: Hullbreaker's cast trigger (both modes; mode 1's legal set is always empty)
//     under MTG_SEA_HULLBREAKER_DECLINE, Brinelin's ETB and MV>=6 cast trigger under MTG_SEA_BRINELIN_DECLINE,
//     each default ON; =0 restores the engine's searched per-instance target digit (decline + every legal
//     class). The two candidate counterexamples (re-buy a tapped Sol Ring; bounce a Saga past chapter I and recast
//     it) are the Stage 5 A/B's to find. Human play and MTG_UNPRUNE=seabounce always offer every target.
//   * THE MAIN-PHASE SHAPE (USER, ADOPTED 2026-11-17, MTG_SEA_MAIN1_KRAKEN_ONLY default ON): a full searched main 2
//     EVERY turn; main 1 is used only by a plan that casts Spawning Kraken (plus its land drop and mana that pays back
//     this turn), and on a Kraken turn main 2 does not reconsider what main 1 held (Main1PlanAdmitted /
//     Main1LandDropFolded / Main2CastAllowed). With =0 the I3 shape below applies instead:
//   * (=0 only) A PER-TURN POST-COMBAT MAIN ON SUMMON: LEVIATHAN'S DRAW TURNS (I3; ledger Q12 -- superseded by the
//     USER's rule above). Cards drawn at declare-attackers by Leviathan II / III (GameState::
//     eot_attack_draw_n) are a combat-generated resource (2c-bis) castable only after combat. Instead of a deck-wide
//     second main (DeckUsesSecondMain, which would solve a post-combat main on EVERY turn -- 1.6-4x in measured
//     decks, against the 3x-Hinata gate), RestrictedSecondMainLive opens one exactly while an instance is live, with
//     the FULL menu (RestrictedSecondMainAdmits is the base "admit everything": a land drawn in combat makes old
//     hand cards castable too, so no admit-list restriction is sound without the Omnitool's land carve-out). Every
//     other turn has no combat-generated resource in this list, so main 1 dominates there (the engine-wide no-M2
//     argument). A pure function of the post-combat state (the field is folded into every key): lockstep by
//     construction. The every-turn arm for the USER's measurement is MTG_FORCE_USES_M2=1.
//   * SIN, UNENDING CATACLYSM STRIPS THE SAGAS (I5; USER 2026-11-17: "We should search in the engine for sin, but
//     heuristically prune so that it strips sagas. I don't think there are any other counters in the deck, but if
//     anything else shows up I guess we can leave it?"). The engine searches every harvest subset (the live-probe
//     fan, identity-folded); CounterHarvestSearchSubsets is a ONE-OPTION PRUNE to the subset "every Saga with lore,
//     no non-Saga permanent" (any other counter is left where it is), under MTG_SEA_SIN_STRIP_SAGAS, default ON;
//     =0 restores the engine's full searched list. CounterHarvestDefault (the playout beyond the horizon, puts, the
//     human preselection) is the same rule. Human play and MTG_UNPRUNE=seasin always offer every candidate.
//   * TRENCH GORGER TAKES ALL THE LANDS (I6; USER 2026-11-16: "Trench Gorger is likely a "take all lands" type of
//     effect since it is at the top of the curve, but we'll have to do some testing." / "The idea is to increase its
//     size and also increase the chance of drawing gas." / "If we had only a few lands left (less than 7) it wouldn't
//     be worth it, but I'm not sure how likely that is to occur." then "Actually I guess less than 6.").
//     RestrictExileLibraryLandsMenu is a ONE-OPTION PRUNE read at resolution off the live library: >= 6 land cards ->
//     exile every one of them; < 6 -> decline (stay the printed 6/6, no shuffle). MTG_SEA_GORGER_ALL, default ON;
//     =0 restores the engine's searched menu (decline + the keep menu, the 0/0 entry still root-pruned). The front
//     (the playout beyond the horizon, the d0 runner) is the same one option. Human play and MTG_UNPRUNE=seagorger
//     always see every choice.
// ConsiderFetchHold is NOT overridden: the root default (false, USER 2026-11-14) cracks on play, which is the
// reviewed answer for this list (analysis ledger, fetch_hold_review).
//
// SIGNATURE (DetectDecisionProvider's `sea`). Params no other card in cards.json carries, OR-ed across FIVE cards:
// Spawning Kraken's combat_damage_watch_subtypes naming Kraken, Koma's self-scoped Serpent combat tokens, Whelming
// Wave's mass bounce sparing Krakens, Summon: Leviathan's chapter-I bounce / until-EOT attack draw, Kiora Bests the
// Sea God's chapter-III steal (I3). The three I1 interim STAPLE terms (an enters-tapped two-mana rock, a G/U filter
// land, a Forest Island surveil land -- the archetype-neutral misroute class) were DELETED at I3, as planned.
// =============================================================================================
class SeaCreaturesProvider : public DeckProvider
{
public:
    // USER-approved full cast order (2026-12-30), DEFAULT OFF pending paired validation. The main-1 Kraken and
    // main-2 phase gates still decide which casts are offered in each phase; land play stays with those gates.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    const char* CastOrderTierName(int rank) const override;
    bool FetchLineRankEnabled(const GameState& s) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller,
        const CardParams& fetch_pp, const std::vector<std::string>& ranked) const override;
    int OnPlayFetchWidth(const GameState& s, const CardDefinition& fetch) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand,
                                  bool basic_only, bool share_land_type, std::uint16_t subtype,
                                  std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand,
                                 bool basic_only, bool share_land_type, std::uint16_t subtype,
                                 std::uint16_t subtype_alt,
                                 const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                         const CardDefinition& def) const override;
    int EtbChosenColor(const GameState& s, int controller, const CardDefinition& def) const override;
    bool NeverCast(const CardDefinition& def) const override;
    // Hullbreaker Horror / Brinelin: every bounce trigger declined autonomously (I4; see the class note).
    bool BounceTriggerDeclineOnly(const GameState& s, int controller, const CardDefinition& src) const override;
    // Sin, Unending Cataclysm: strip the Sagas, leave everything else (I5; USER 2026-11-17, see the class note).
    std::vector<int> CounterHarvestDefault(const GameState& s, int controller,
                                           const std::vector<int>& cands) const override;
    std::vector<std::string> CounterHarvestSearchSubsets(const GameState& s, int controller,
                                                         const std::vector<int>& cands,
                                                         const std::vector<std::string>& all) const override;
    // Trench Gorger: exile ALL lands when the library holds >= 6 of them, else decline (I6; USER 2026-11-16).
    void RestrictExileLibraryLandsMenu(const GameState& s, int controller, const std::vector<int>& copies,
                                       std::vector<std::vector<int>>& keep, bool& decline_offered) const override;
    // ...which is the REQUIRED provider heuristic for Trench Gorger (ProviderHeuristicRequired.h; USER 2026-11-18).
    // MTG_SEA_GORGER_ALL=0 / MTG_UNPRUNE=seagorger lift the policy for MEASUREMENT (the engine's searched menu) -- the
    // same thing the global unpruned route does for a deck with no policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::ExileLibraryLands; }
    // The per-turn post-combat main on the turns Summon: Leviathan's attack draws are live (I3; see the class note).
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    // MTG_SEA_MAIN1_KRAKEN_ONLY (USER 2026-11-17): main 1 casts only for Spawning Kraken (+ mana that pays back this
    // turn); everything else is folded to main 2, which the deck then plays every turn (DeckUsesSecondMain).
    bool Main1PlanFoldLive(const GameState& s) const override;
    bool Main1LandDropFolded(const GameState& s) const override;
    // ...and main 2 does not reconsider, on a Kraken turn, the Kraken / payback mana held since main 1 (USER 2026-11-17:
    // "we don't need to reconsider lands we didn't draw (or any other mana card)").
    bool RestrictsMain2Casts() const override;
    bool Main2CastAllowed(const GameState& s, const Action& a) const override;
    bool Main1PlanAdmitted(const GameState& s, const std::vector<Action>& actions,
                           const std::string& land_to_play) const override;
    // Kiora III steals a creature with 8+ mana (lands stay searched below 8, or beside 1/1s); MTG_SEA_STEAL_CREATURE.
    void RestrictSagaStealCandidates(const GameState& s, int controller, std::vector<int>& cands) const override;
    // The USER's cleanup-discard buckets (2026-11-18; docs/design/sea-creatures-discard-policy-proposal.md): MANA vs
    // THREATS, 5 + 2 until the kept threats are castable off board + 4 mana cards, then 4 + 3. MTG_SEA_BUCKET_DISCARD
    // (default ON); =0 restores the generic max-MV ranking. Not prefix-stable while on (re-ranked per shed).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A sound winless-turn bound must price every sea creature that can still swing this "
               "turn and the mana a turn can make (Utopia Sprawl / Wild Growth / Overgrowth on any host, Sol Ring, "
               "Worn Powerstone, a fed Flooded Grove), plus Spawning Kraken's and Koma's combat-damage tokens and "
               "the Sagas' attack draws, before claiming no line wins." }; }
    const char* Name() const override { return "SeaCreatures"; }
};

// Extra Turns starts with the generic decision surface. Its own provider gives the
// deck an explicit routing and certificate stance before any pruning is measured.
class ExtraTurnsProvider : public DeckProvider
{
public:
    bool PreferIdleTappedFirstOpeningLand(const GameState& state) const override;
    bool LandEntrySpotsRule(const GameState& state) const override;
    int CastOrderRank(const GameState& state, const CardDefinition& def) const override;
    void ArrangeCastOrder(const GameState& state, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    bool ComboCardValue(const GameState& state, const CardDefinition& def,
                        int dmg_unit, int& out) const override;
    bool ArchetypeCardValue(const GameState& state, const CardDefinition& def,
                            int dmg_unit, int& out) const override;
    bool ExtraTurnChainWalkEnabled() const override { return true; }
    bool ExtraTurnPreferMyriadNow(const GameState& state) const override;
    bool OffersExtraTurnOpponentTarget(const GameState& state, const CardDefinition& def) const override;
    bool ExtraTurnChainFinisherPlanAllowed(const GameState& state, bool casts_emrakul,
                                           bool casts_ulamog, bool casts_turn_spell) const override;
    int WalkBuybackValueBonus(const GameState& state, const CardDefinition& def) const override;
    int LensImprintValueBonus(const GameState& state, const Permanent& land) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& state, const std::vector<std::string>* required_pieces) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Check extra-turn chains, buyback, miracle and Lens mana "
               "before claiming a sound winless-turn proof." }; }
    const char* Name() const override { return "ExtraTurns"; }
};

// Kithkin's Vial charge rule is the root default. Its own provider prevents this
// list from inheriting VialProvider's Sliver-specific cleanup policy.
class KithkinProvider : public DeckProvider
{
public:
    uint16_t ChosenCreatureSubtypeId(const GameState& state, int controller,
                                      const CardDefinition& entering) const override;
    bool ArchetypeCardValue(const GameState& state, const CardDefinition& def,
                            int dmg_unit, int& out) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Price Figure's persistent activations and Militia's Pride's "
               "optional combat tokens before deriving a sound winless-turn bound." }; }
    const char* Name() const override { return "Kithkin"; }
    // The USER-reviewed complete cast order (2026-12-31), MTG_KITHKIN_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
};

// ---------------------------------------------------------------------------------------------
// The three decks that were riding somebody else's provider when the always-own-a-provider rule
// landed (2026-09-18). Each is an EMPTY derivation on purpose: it inherits every judgement hook
// byte-for-byte from the provider it already rode, so routing to it is provably play-neutral --
// verified by the smoke audit's play-changed=0 and by each deck's own invariance run. What they add
// is a PLACE to put a proof and a NAME in the audit, which is the whole point of the rule.
//
// Do NOT "helpfully" derive one of these from a thematically-related deck's provider (Breaching
// Dragonstorm from DragonstormProvider, say). That would import unmeasured narrowing heuristics and
// is exactly the misroute class scripts/provider_audit.py exists to catch. Derive from the provider
// the deck ACTUALLY ROUTES TO TODAY; change that only with a measurement.

// Giants (mono-red Giant tribal: Inferno Titan / Sunrise Sovereign / Hamletback Goliath).
// Derives from DeckProvider (== Generic behaviour) -- GenericProvider is what this deck WOULD have
// ridden had its signature not collided with somebody else's -- and holds ONE judgement hook:
//   * CleanupDiscardCandidates -- the USER-settled cleanup-discard buckets (2026-10-09,
//     docs/design/giants-discard-policy-proposal.md; MTG_GIANTS_BUCKET_DISCARD, default ON, =0
//     restores the generic max-MV ranking). See the .cpp block.
// (Its old COVERAGE fix, a tutor width of 7 for Giant Harbinger's seven Giant names, went with the
// tutor width itself on 2026-11-22: the axis now searches every name.)
// Every other hook inherits GenericProvider byte-for-byte. (Until 2026-10-09 this was an EMPTY
// derivation, play-neutral by construction.)
//
// It exists because Giants is the SEVENTH deck to hit the archetype-neutral misroute class
// documented in DetectDecisionProvider (after Mirrorwing, StompySurprise, Minotaur, Dragons,
// Melira Pod and Fungus). Two independent params send it somewhere it does not belong:
//   * Stinkdrinker Daredevil's `reduces_spell_subtype` ("Giant spells cost {2} less") ALONE sets
//     the `goblin` signature -- the same param that misrouted Dragons via Dragonspeaker Shaman.
//   * Giant Harbinger's `tutor_to_top` ALONE sets the `anti` signature.
// So removing either card would not fix it; the deck must be routed ABOVE both branches.
// The harm was not hypothetical: GoblinsProvider narrowed its tutor axis (a width, deleted
// 2026-11-22), and this deck has SEVEN distinct Giant names for Giant Harbinger to find, so a
// Goblin-tuned ranking would have silently decided which Giant was unreachable.
class GiantsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life? It is NOT -- "
               "Inferno Titan's enters/attacks trigger, Tectonic Giant's mode-A and Surtland "
               "Flinger's fling all deal damage outside the combat-damage step, and Lightning "
               "Greaves grants haste, so a winless-this-turn proof must model all four. See "
               "SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Giants"; }
    bool NeverCast(const CardDefinition& def) const override;   // Pyroclasm is a blank here (MTG_BLANK_SWEEP_SKIP)
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    int LandDropCastOrderRank() const override;
    // The USER-settled cleanup-discard buckets (2026-10-09): mana 6 (4 with a Daredevil in play) + a
    // soft 7th, Daredevil 2/1/0, Giants 2 + a soft 3rd in the USER's order discounted by distance to
    // castable, Greaves 1, Bolt 1 + a soft 2nd, Pyroclasm a blank. MTG_GIANTS_BUCKET_DISCARD=0
    // restores the generic max-MV ranking (A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // Not prefix-stable while the buckets are on: the mana reach counts hand lands, so shedding a
    // surplus Mountain can move a Giant's distance-discounted value (review 2026-10-09). Re-rank per shed.
    bool CleanupDiscardShedStable() const override;
};

// Prevent Damage (Manabarbs / painlands / Tamanoa / Rhox Faithmender / Vito / Dina). Onboarded
// 2026-09-27. Derives from DeckProvider (== Generic behaviour). Before this class existed the list
// tripped the `anti` signature through Living Wish's / Beseech the Queen's tutor_to_hand, and (once
// Dina's sac outlet lands) the `goblin` one -- the archetype-neutral misroute class again -- so it
// is routed at the TOP of DetectDecisionProvider, above every neutral term, and it never rode
// either provider in a measurement: nothing measured is being taken away.
//
// Hooks held (everything else inherits Generic byte-for-byte):
//   * Certificate -- NotAssessed (see the body).
//   * SelfDamageUseful -- a JUDGEMENT: our own damage is useful whenever a gain engine is out
//     (Tamanoa pays it back, Purity turns it into lifegain). The engine separately bounds it by
//     RULES safety (dmgev::PaymentPainSafe / the sweep's per-tap check), so this hook never has to
//     reason about dying. PROVISIONAL until Stage 5 measures the coloured-mode preference.
//   * CleanupDiscardCandidates -- the authored analyze-deck 5i BUCKET shed policy
//     (MTG_PD_BUCKET_DISCARD, default ON, PROVISIONAL pending user review).
class PreventDamageProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life? It is NOT -- "
               "every land tap with Manabarbs out, every painland / Ancient Tomb / City of Brass "
               "tap, Spellshock, Pyrohemia and Rolling Earthquake are damage events that Tamanoa "
               "turns into lifegain, and Vito / Dina turn every lifegain event into opponent life "
               "LOSS at any point in the turn (Pyrohemia is repeatable, so the count is unbounded "
               "by cards in hand). A winless-this-turn proof must bound total lifegain events x "
               "the Faithmender / Bilbo replacement chain x the drain watchers on board and in "
               "reach, and our own death, before it can be sound." }; }
    const char* Name() const override { return "PreventDamage"; }
    bool SelfDamageUseful(const GameState& s, int controller) const override;
    // Keep a red pip per Rolling Earthquake already in hand (up to two) when another
    // payment has a proven alternative. The armed payer checks this target against
    // the same line-repair survival and mana-feasibility rules as a named cast.
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override;
    // Our life is this deck's fuel (every tap and cast can cost it), so a no-win leaf that ties on
    // opponent life prefers the line that kept more of it. MTG_PD_LEAF_OWN_LIFE; see the base hook.
    bool NoWinLeafPricesOwnLife() const override;
    // Manabarbs / Earthquake suicide guards (MTG_PD_SELF_LETHAL_GUARD, default ON): see the base
    // hook and XCandidates. Rules-derived dominance prunes, not judgement.
    bool GuardsSelfLethalPayment() const override;
    // A second Vito / Dina dies to the legend rule on resolution. The generic prune only covers the
    // enter-inert TEMPLATES, and both are `custom`, so a duplicate was always offered -- including to
    // the greedy rollout, which took it (measured, Stage 5b s14001 gi196: {2}{B} + Spellshock 2 +
    // Citadel 3 + Ancient Tomb 2 = 7 life for a card that died at once, 8 -> 1 life, then locked out
    // of every cast for three turns). The cast is dominated unless the CAST itself pays: a damaging
    // cast trigger (Spellshock) turned into a lifegain event by a gain engine (Tamanoa / Purity) --
    // counted on board OR in hand, generously, since this plan may cast them first -- or the entry /
    // death has upside (the base helper). MTG_PD_DUP_LEGEND (default ON; =0 = generic only).
    bool OfferDuplicateLegendCast(const GameState& s, int controller,
                                  const CardDefinition& def) const override;
    // The generic list, NONLANDS FIRST (library order within each half). The axis's base target is
    // the list's front, and library order is shuffle order -- so without this a Beseech's default
    // pick was whichever card happened to sit highest, frequently a land. A provider ORDERING only:
    // every legal name is still a searched variant (the tutor axis has no width).
    // Living Wish is then re-ranked (MTG_PD_WISH_RANK, DEFAULT ON) by the board-aware ENGINE ROLE of
    // the user's 2026-09-29 doctrine (Tamanoa / Vito first, Dina / Rhox backups, lands, the rest) --
    // see PdRankEngineTutor in the .cpp.
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // Green Sun's Zenith fetch narrowing (USER 2026-09-29): no Dina while one is already ours --
    // on the battlefield, or in hand and castable. MTG_PD_ZENITH_SKIP_DINA, default ON. Search only.
    PutPolicy PutTargetPolicy(const GameState& s, int controller) const override;
    bool      PutTargetOk(const PutPolicy& pol, const CardDefinition& d) const override;
    // The USER's cast order, default ON. MTG_PD_REVIEWED_ORDER stages the later
    // reviewed GSZ target slot and Vito/Dina ordering search, default OFF.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    int  CastOrderActionRank(const GameState&, const Action&, int rank) const override;
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState&, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
    // If the preferred order cannot pay every cast at low life, move only
    // visible Rolling Earthquakes earlier, choosing the nearest payable order.
    void ArrangeCastOrder(const GameState&, const std::vector<Action>&,
                          std::vector<int>&) const override;
    // Rolling Earthquake: the generic 0..max range, minus X = 0 unless a cast trigger that DEALS
    // DAMAGE (Spellshock) is out -- without one an X = 0 cast deals nothing, triggers nothing, and
    // costs a card, {R} and possibly pain: dominated by not casting it (or discarding it). A
    // provider narrowing, lossless for this list.
    std::vector<int> XCandidates(const GameState&, const CardDefinition&, int) const override;
    // Pyrohemia's ping count (MTG_PD_PYRO_NO_OVERKILL): the generic 1..max_affordable, less every
    // count past our creatures' survival ceiling unless the pings alone kill the opponent -- the
    // XCandidates NO_OVERKILL rule for the repeatable {R} ping. Other modes: the generic menu.
    std::vector<int> ManaSinkActivationCounts(const GameState& s, const Permanent& source,
                                              PermAbilityMode mode, int max_affordable) const override;
    // MTG_PD_ALL_M2 (USER 2026-09-29, measurement lever, default OFF): every hand cast is Main2 --
    // attack first, then cast (a sweeper no longer throws away the attack of the bodies it kills,
    // and no creature here has haste or feeds combat when cast). Activations stay in main 1.
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    bool ClassifiesMainPhases() const override;
    bool PhaseFilterRootTurnOnly() const override;     // MTG_PD_M2_ROOT_ONLY (diagnostic)
    // A fail-to-find Green Sun's Zenith at X = 0 is a real line under Spellshock + a gain engine
    // (the cast trigger is the payoff) -- the twin of the Rolling Earthquake X = 0 rule above.
    bool OfferFailToFindPut(const GameState&, const CardDefinition&) const override;
    // Tap order with NO gain engine out: the Generic rank, pushed back by the source's pain (x5 per
    // point), so the greedy payer reaches a painless source (Reflecting Pool, a basic) before a
    // Tarnished Citadel / City of Brass / painland for a coloured pip. A COST lever for the
    // pain-aware payment policy (dmgev::PainAwarePay), which enforces the minimum either way: the
    // greedy's pick is only kept when it already sits at the proven floor, so a better first pick
    // saves the backtracker retry. With a gain engine out, the Generic rank unchanged.
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // Dina, Soul Steeper ("{1}, Sacrifice another creature: Dina gets +X/+0"). The payload is a
    // POWER pump on Dina only, so it is worth anything only if Dina still attacks this turn --
    // with Dina tapped or summoning-sick the sacrifice just throws away a body (Purity's shuffle
    // back into the library is the only other effect, and nothing in the list profits from it).
    // And (MTG_PD_DINA_LETHAL_GATE, default ON) only when an optimistic bound says the pump can
    // close the game THIS turn -- the MeliraPod "lethal exception" shape; measured reason at the
    // definition. A provider JUDGEMENT on the autonomous search only (human play keeps every
    // variant, the enumeration's own carve-out). PROVISIONAL -- Stage 5 measures it.
    bool FodderSacUseful(const GameState& s, const Permanent& src,
                         const CardDefinition& sd) const override;
    // Shriekmaw / Acidic Slime own-side victim (see DecisionProvider::EtbDestroyTargetPick): an
    // opponent permanent first; then, on our side, NEVER one of the deck's engines while anything
    // else is legal -- a lifegain/prevention engine (Tamanoa, Faithmender, Purity, Bilbo), a drain
    // (Vito, Dina) or a damage source (Manabarbs, Spellshock, Pyrohemia) ranks last; among the rest a
    // TAPPED land first (its mana is already spent this turn), then the base order. PROVISIONAL
    // (a reviewed ranking, not a measured one).
    int EtbDestroyTargetPick(const GameState& s, int controller,
                             const std::vector<int>& legal) const override;
    // Authored bucket cleanup-shed policy (analyze-deck 5i; docs/design/prevent-damage-discard-policy-
    // proposal.md): GAIN / DRAIN / AMP / FUEL / DIG / MANA quotas net of board, interleaved keep
    // ladder, every hand card named. MTG_PD_BUCKET_DISCARD (default ON; =0 ->
    // GenericProvider::CleanupDiscardCandidates, the max-MV fallback). PROVISIONAL (user review).
    // MTG_PD_SHED_UNPLAYED_LAND (default ON, PROVISIONAL): at a cleanup with the land drop unused and
    // a live land in hand, that land sheds FIRST -- a deterrent against declining the drop.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// BLACK DRAIN (Stage 4a, 2026-12-04). Mono-black drain: Gray Merchant / Geralf's Messenger life loss,
// Exquisite Blood + Sanguine Bond / Vito loop, Tourach's opponent-discard counters. Before this class the
// list rode PreventDamageProvider through Vito / Sanguine Bond's lifegain_target_opp_loses_that_much, so it
// DERIVES from that provider (the analyze-deck 4a rule: derive from what the deck actually routes to) and
// inherits every hook byte-for-byte. Its own judgement hooks (discard buckets, 5i) are still to author.
// The one override is a SOUND FOLD, not a judgement:
//   * OffersDiscardSpellTarget -- Hymn to Tourach / Thoughtseize. At OURSELVES: never (nothing in this
//     list rewards our own discard or life loss; Divinity of Pride and Phyrexian Arena make the life loss
//     worse). At the OPPONENT: only while one of our opponent_discard_plus_counters permanents (Tourach,
//     Dread Cantor) is on the battlefield -- without a watcher the cast spends a card, mana and (Thoughtseize)
//     2 life and shrinks the opponent's hand, which only removes later cleanup-discard counters, so holding
//     the card weakly dominates casting it. MTG_UNPRUNED re-opens both; human play never asks the hook.
class BlackDrainProvider : public PreventDamageProvider
{
public:
    const char* Name() const override { return "BlackDrain"; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life? It is NOT -- Gray "
               "Merchant and Geralf's Messenger (also re-entering through undying, off Go for the Throat / "
               "Bloodchief's Thirst / Consuming Vapors / Liliana -X) drain outside combat, Sanguine Bond / Vito "
               "turn every lifegain event into loss, and Exquisite Blood with either is an unbounded loop. "
               "A winless-this-turn proof must bound devotion x Merchants in reach, undying re-entries, and "
               "the lifegain events available before it can be sound." }; }
    bool OffersDiscardSpellTarget(const GameState& s, const CardDefinition& spell, bool at_opponent) const override;
    // THE REMOVAL PRUNE (USER 2026-12-04; MTG_BLACKDRAIN_REMOVAL_PRUNE, DEFAULT ON). The USER's words: "I think we
    // should heuristically prune this. Realistically we should prune killing the opponents creatures as well
    // unless there is an actual benefit. I don't think there is in Goldfishing."; "the spells that gain life like
    // Consuming Vapors should be allowed when we have or are casting something that takes advantage like Sanguine
    // Bond or Vito."; "with Wurm out we could allow kill spells as well." A HEURISTIC prune (lossy by design:
    // "killing Geralfs may be a real play to consider." A HEURISTIC prune (lossy by design). THE EXCEPTION
    // everywhere: an own creature that dies into an undying return (a counterless Geralf's Messenger) is a real
    // target -- it returns and drains again.
    //   * kill spells (IsTargetedDestroy: Go for the Throat, Doom Blade, Bloodchief's Thirst) are cast only while
    //     an opp_dies_life_loss permanent of ours (Massacre Wurm) is on the battlefield or an undying re-drain
    //     target is ours; at our own permanents only that re-drain target;
    //   * Consuming Vapors (a sacrifice edict that gains life): with a lifegain -> opponent-loss watcher (Sanguine
    //     Bond, Vito) ours on the battlefield or in hand, every target; otherwise only our undying re-drain victim
    //     (or the opponent target with Wurm out);
    //   * Liliana -3: +X/+X on ours; -X/-X on ours only the undying re-drain; -X/-X on theirs only with Wurm out;
    //     never +X/+X on theirs;
    //   * Toxic Deluge (pay X life, all creatures -X/-X): cast only with Massacre Wurm on OUR battlefield AND an
    //     opponent creature on the battlefield. USER 2026-12-04: "Toxic Deluge could be worth it with Wurm and
    //     opponent creatures, but that is the only case I can think of." X itself is searched (the sound fold in
    //     AllCreaturesMinusXCandidates); with the prune off (=0, human play, MTG_UNPRUNED) it is freely castable.
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    // Toxic Deluge is goldfish_inert for every other deck (Unpredictable Cyclone's USER ruling); this deck CASTS it
    // (its sweep is modelled: CardParams::pay_x_life_all_creatures_minus_x). A capability, not a prune.
    bool CastsModelledInertCard(const CardDefinition& def) const override
    { return def.params.pay_x_life_all_creatures_minus_x; }
    bool OffersDestroyOwnTarget(const GameState& s, const CardDefinition& spell, const Permanent& victim) const override;
    bool OffersSacrificeEdictTarget(const GameState& s, const CardDefinition& spell,
                                    const Permanent* victim) const override;
    bool OffersPumpShrinkTarget(const GameState& s, const Permanent& victim, bool shrink) const override;
    // The cleanup-discard BUCKET policy (analysis-Black Drain.md 5i DRAFT, group 4 tightened to the removal prune):
    // prune-dead cards first, surplus mana, live removal / discard, Arena, Liliana, ranked threats; combo pieces and
    // needed mana protected. A PRUNE (top-3 distinct names) + the full shed order. MTG_BLACKDRAIN_BUCKET_DISCARD
    // (DEFAULT ON pending the USER's approval; =0 -> PreventDamageProvider's ladder). Definitions in DecisionProviders.cpp.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // THE USER'S CAST ORDER (approved 2026-12-04, docs/design/blackdrain-cast-order-2026-12-04.md rev 4;
    // MTG_BLACKDRAIN_CAST_ORDER, heurarm BLACKDRAIN_CAST_ORDER, DEFAULT ON; =0 -> every hook below gives the
    // PreventDamage answer, byte-identical). A TOTAL order: one rank per card, keyed on params (the spec's item
    // number x 10), the card NAME the final tie-break (CastOrderTotalByName) -- never hand order (caveat C). The
    // land drop first (LandDropCastOrderRank 0). The loyalty abilities and Vito's lifelink activation are board
    // activations, so they run in the TRAILING pass after every cast of the plan; ActivationOrderRankForAction
    // orders them there (-6, +1, -3 +X, Vito, -3 -X). DecisionProviders.cpp, "Black Drain cast order".
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    bool        OrderOpaqueCastsByRank() const override;
    int         LandDropCastOrderRank() const override;
    int         ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // MAIN 2 (the same lever; USER 2026-12-04: "I think that our kill spells could at the end and arguably second
    // main? That way if there is any benefit to killing or shrinking our own creatures it doesn't affect combat. I
    // guess the only exception would be a Consuming Vapors to gain life which could put Divinity of Pride above its
    // threshold or to avoid losing floating mana."). A RESTRICTION of main 1's collected options (the deck plays a
    // full searched second main -- GoldFishRunner::DeckUsesSecondMain's own-kill + undying clause -- so every refused
    // cast is re-offered there): kill spells, Liliana -3 -X/-X, Toxic Deluge, and Consuming Vapors outside its two
    // exceptions. Main1PlanFoldLive / Main1PlanAdmitted narrow exception (b) at the root main-1 enumeration to plans
    // that also cast the ritual whose float Vapors spends. Human play and MTG_UNPRUNE keep both mains.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // The same placement as the classifier's per-card answer (kill spells and Toxic Deluge Main2, Consuming Vapors
    // Both), so --cast-order-report's main column reads what play does. Inert in play on this deck: the classifier
    // filter is opt-in (ClassifiesMainPhases stays PreventDamage's MTG_PD_ALL_M2), and its other readers
    // (SecondMainNeedsDeferredCast, CondemnsPassedMainPhase, MTG_ORDER_M1_FIRST's tie key) are off here.
    std::optional<MainPhase> MainPhaseOverride(const GameState& s, const CardDefinition& def) const override;
    bool Main1PlanFoldLive(const GameState& s) const override;
    bool Main1PlanAdmitted(const GameState& s, const std::vector<Action>& actions,
                           const std::string& land_to_play) const override;
};

// Angels (Giada / Lyra / Righteous Valkyrie lifegain-angels). Rode GenericProvider until its first
// judgement hook, the USER's cleanup-discard buckets below; every other heuristic is still Generic.
class AngelsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat looks like the only route to the "
               "opponent's life, but Lightning Greaves GRANTS HASTE -- so the Snow/Fungus 'this "
               "turn's attackers are exactly CanAttackFull now' shortcut does NOT hold here and a "
               "certificate must price the equip." }; }
    const char* Name() const override { return "Angels"; }
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // The USER's cleanup-discard design (2026-10-09, docs/design/angels-discard-policy-proposal.md
    // "Angels: SETTLED"): MANA (4 sources counting the board, >= 2 white, a 5th soft; Sol Ring and
    // one Giada protected outside the ladder) / ENABLERS (Bishop of Wings, 1) / ANGELS (3-5, variety
    // first), interleaved keep ladder, every hand card named. MTG_ANGELS_BUCKET_DISCARD (default ON;
    // =0 -> GenericProvider::CleanupDiscardCandidates, the max-MV fallback). Inside the USER's Angel
    // tiers the order is EV = discard_dist CastFactor x value (MTG_DISCARD_DIST_MODEL, USER 2026-10-10).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // False while the buckets AND the distance model are on: the model's LandDrops are the ladder's
    // kept lands, which the tail sheds among the Angels they priced. Re-rank per shed.
    bool CleanupDiscardShedStable() const override;
    // THE USER'S CAST ORDER (approved 2026-10-14, docs/design/angels-cast-order-2026-10-14.md;
    // MTG_ANGELS_ORDER, heurarm ANGELS_ORDER). A TOTAL order: every slot is keyed on card PARAMS,
    // a sub-key orders a slot's members (mana value / the base slot of a duplicate legend), and the
    // card NAME is the final tie-break -- never plan or hand order (USER cross-deck ruling 2026-10-14:
    // "Let's fully order the cards in each list inasmuch as possible. I don't like the randomness of
    // choosing the order."). ArrangeCastOrder carries the two USER caveats a scalar rank cannot see
    // (they need the cast SET) plus a second same-name legend in the set. All main 1.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    void        ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    // THE NARROW GIADA SECOND MAIN (USER 2026-10-14; MTG_ANGELS_GIADA_M2, heurarm ANGELS_GIADA_M2):
    // "It would be only exactly cases where Giada can attack and we would use her mana where it would
    // be considered ... always only to be one spell maximum." Opens only when a vigilant Giada that
    // could attack this turn is still untapped after combat AND an Angel spell in hand is payable with
    // her Angel-only {W} but not without it; admits only such Angel casts (two are never payable: her
    // one {W} can fund one of them, and neither is payable without it). Everything else stays main 1.
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // PROPOSED (MTG_ANGELS_GIADA_SEARCH, default OFF -- the order is the USER's): when Giada and an Angel
    // the USER's order puts ahead of her (Righteous Valkyrie, Archangel of Thune, Lyra AoD) are cast in
    // the same set, the search tries BOTH orders -- the USER's (canonical, first) and Giada moved ahead of
    // them -- and keeps the better end state. Neither order dominates (counters vs life thresholds); see
    // docs/design/angels-cast-order-2026-10-14.md. Every other set keeps the canonical order unsearched.
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
};

// Bruna, Light of Alabaster (Bant Auras/Equipment voltron, Glittering Wish sideboard; onboarded
// 2026-10-05). Its OWN provider from day one, routed at the TOP of DetectDecisionProvider by Bruna's
// own `attack_gather_auras` param. Without that it is the TENTH instance of the archetype-neutral
// misroute class: Open the Armory's and Glittering Wish's `tutor_to_hand` each set `anti` alone, and
// AntiLifegainProvider's TutorCandidates resolves to the free ::TutorCandidates, which (no
// lifegain_to_loss / verse_damage card here) returns ONE candidate -- the first matching card in
// SHUFFLED library order -- a greedy shuffle-chosen tutor pick inside the search window.
// Derived from GenericProvider (via DeckProvider): every judgement hook is the Generic one.
class BrunaProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the only route to the opponent's "
               "life, but Lightning Greaves GRANTS HASTE and Bruna's attack trigger / Arcanum "
               "Wings' in-combat aura swap add power AFTER attackers are declared, so a bound must "
               "price every Aura that can reach an attacker this combat." }; }
    const char* Name() const override { return "Bruna"; }
    // The USER-reviewed complete cast order (2026-12-31), MTG_BRUNA_FULL_ORDER; ReviewedCastOrders.cpp.
    static bool FullOrderOn();
    int  FullOrderRank(const GameState& s, const CardDefinition& def) const;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // (No tutor width -- its old 32 was a COVERAGE bound: Open the Armory's seven names and
    // Glittering Wish's eleven, plus the zone-order graveyard regrowths. The axis now searches every
    // name the candidate rules below return, so it needs no bound.)
    // GLITTERING WISH CANDIDATE RULE (USER spec 2026-10-06 + USER refinements 2026-10-07;
    // docs/design/glittering-wish-heuristic.md): the wish's 11-name pool narrows to a few CONDITIONAL roles
    // and the SEARCH chooses among them -- Bruna (none owned; not when lethal is already deliverable on a
    // creature we have), the highest-power Aura (not when the hand already holds enough for lethal),
    // Linvala (nothing can carry the Auras and Bruna cannot come down next turn; Vexing Shusher is OUT),
    // Troyan (only when mana is short for something we mean to cast), a cheap second Aura (no cheat path,
    // or lethal now), a regrowth that restores the Arcanum Wings cheat path. Nothing missing -> ONE name.
    // OPEN THE ARMORY CANDIDATE RULE (USER spec 2026-10-07): at most four CONDITIONAL roles --
    // Colossification (the deck's best payload Aura) unless one is in hand / on our battlefield, Arcanum
    // Wings unless one is, Wild Growth only when mana is short (the SAME test as Troyan's, BrunaManaShort),
    // Lightning Greaves when no haste Equipment is owned, no gatherer can already attack, and a creature
    // that would attack at once is COMING (Bruna in hand or through a Glittering Wish in hand, a non-dork
    // creature card in hand, a non-dork creature that entered this turn). Eldrazi Conscription, Mythic
    // Proportions and Prodigious Growth are excluded. The regrowths keep GenericProvider's list.
    // MTG_WISH_FULL_WIDTH=1 / MTG_ARMORY_FULL_WIDTH=1 (heurarm slots) are the full-width PROOF CONTROLS;
    // MTG_UNPRUNED and human play keep every legal name (the human chooser MARKS each set,
    // TutorMarksSuggested).
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    bool TutorMarksSuggested(const CardParams& pp) const override;
    // MTG_BRUNA_ORDER -- a PROPOSED cast order (analyze-deck Stage 4, 2026-10-05), DEFAULT OFF: cast
    // order is USER-OWNED (docs/design/analysis-Bruna.md, "Stage 4 -- proposed cast order"). Off =>
    // DeckProvider (Generic) byte-for-byte.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // Cleanup discard: the analyze-deck 5i BUCKET policy (MANA / KILL / overflow), AI-AUTHORED
    // 2026-10-05, PENDING USER REVIEW (docs/design/bruna-discard-policy-proposal.md).
    // MTG_BRUNA_BUCKET_DISCARD=0 restores GenericProvider's max-MV fallback (the A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // Lightning Greaves is this deck's only Equipment, and no card in the main deck or the 11-card
    // sideboard reads an Equipment's attachment except through haste and shroud (checked against
    // cards.json 2026-10-10: no upkeep_tokens_per_equipment, double_strike_*_equipped/_equipment,
    // equip_scale_*, hone_counters_on_enter_or_attack, or aura_enchant_requires "modified" in the
    // list). Re-check if the list gains an Equipment-matters card.
    bool FoldsInertHasteShroudEquips() const override { return true; }
    // Board-lethal short-circuit (MTG_BRUNA_LETHAL_SHORTCIRCUIT, default ON): when the board's attack
    // already kills, attack without enumerating casts. Sound -- winning this turn is the minimum win
    // turn -- and it stops a cast that taps an attacker (an Aura that taps its host, a dork paying for
    // a cast) being ranked over a sure lethal by a projection that missed the tap.
    bool UseLethalShortCircuit() const override;
};

// CLERICS (mono-white Cleric lifegain; Clerics C, 2026-12). Derives from DeckProvider (Generic behaviour):
// the full list would otherwise ride SoldiersProvider (Glowrider's Thalia tax), whose judgement hooks are
// that deck's and unmeasured here. Holds the deck's restricted post-combat main (Speaker of the Heavens'
// shared helper + Ancestor's Prophet, MTG_CLERICS_PROPHET_M2, PROVISIONAL). DecisionProviders.cpp,
// "ClericsProvider".
class ClericsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the only route to the opponent's life (no "
               "burn, no drain), but a winless-this-turn bound must price Voice of the Blessed's counters "
               "(+1/+1 per life-gain EVENT, flying + vigilance at 4, indestructible at 10) and Heliod's "
               "per-gain counter on top of every gain this turn can still make before combat (Soul Warden / "
               "Attendant / Champion triggers on each creature cast, Ancestor's Prophet's +10 per five "
               "untapped Clerics, Heliod's {1}{W} lifelink grant), plus Westvale Abbey's 9/7 Ormendahl "
               "(transform untaps it; haste)." }; }
    const char* Name() const override { return "Clerics"; }
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // CAST ORDER (MTG_CLERICS_WATCHER_ORDER, heurarm CLERICS_WATCHER_ORDER; DEFAULT ON, PROVISIONAL -- the
    // deck's cast order is the USER's call): an enter-lifegain watcher casts before the creatures it watches.
    // DecisionProviders.cpp, "ClericsProvider cast order".
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
};

// Colossus Hammer (R/W "cheat the equip {8}" voltron: Colossus Hammer onto a double striker via
// Sigarda's Aid / Magnetic Theft / Forge Anew / Raubahn / Ardenn; onboarded 2026-10-17). Its OWN
// provider from day one, routed near the TOP of DetectDecisionProvider by the three attach routes no
// other deck carries (Raubahn's attack_attach_equipment, Magnetic Theft's attach_target_equipment,
// Lizard Blades' reconfigure_cost). Without that it would land on KittyEquipment's
// EquipmentProvider -- Kor Duelist, Sigarda's Aid and Ardenn each set the `equipment` signature
// alone -- and inherit that deck's USER-settled cast order, discard buckets, equip-host width 2,
// consolidation doctrine and NeverCast(Removal), none of which was ever measured on this list.
// Derived from DeckProvider (== Generic): every judgement hook is the Generic one. The attach-host
// hooks this list leans on (EquipmentEtbAttachHost, BeginCombatAttach, AttackDigAttachHost) are
// BASE-class hooks, so the cards work without borrowing anything from EquipmentProvider.
class ColossusHammerProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the only route to the opponent's "
               "life and nothing in the pool grants haste, but power is added AFTER attackers are "
               "declared (Ardenn's begin-combat attach, Raubahn's attack attach) and Colossus Hammer "
               "is +10/+10 on a double striker, so a bound must price every Equipment that can reach "
               "an attacker this combat." }; }
    const char* Name() const override { return "ColossusHammer"; }
    // SPEAKER OF THE HEAVENS' NARROW SECOND MAIN (MTG_SPEAKER_M2, heurarm SPEAKER_M2; default ON,
    // PROVISIONAL -- main-1 vs main-2 is the USER's call per deck). The Angels Giada shape: the
    // deck plays no second main, but lifelink (Colossus Hammer / Loxodon Warhammer on a Speaker or
    // a double striker) gains the life IN COMBAT, so "attack with the vigilant Speaker, THEN tap it
    // for a 4/4 Angel" was unfindable at any budget. Opens only when, after combat, some controlled
    // source with a RELATIVE life gate (CardParams::tap_token_min_life_above_start > 0) passes
    // TapTokenSourceLive (untapped, not summoning sick, life >= StartingLife() + N); admits ONLY
    // that TapForTokenPay activation. The main-1 activation stays enumerated (no main-1 prune).
    // Implementation + soundness argument: DecisionProviders.cpp, "ColossusHammerProvider".
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // PATH TO EXILE: the autonomous search offers only the SELF-target casts (exile our own creature,
    // fetch a tapped basic); the opponent-target cast is refused -- it exiles a spawn that never
    // attacks or blocks, and nothing in this list pays off on casting a spell or reads the opponent's
    // board, so it spends {W} and a card for no effect (a sound prune; PROVISIONAL until the USER
    // signs it off). Human play and MTG_UNPRUNE=uacast still see it. DecisionProviders.cpp.
    bool OffersRemovalCast(const GameState& s, const CardDefinition& def, bool self_target) const override;
    // SIGARDA'S AID HOST: a USER-AUTHORISED heuristic pick (USER 2026-10-17: "Prefer doublestrike and
    // creatures without summoning sickness." / "And just drop it on something." / "It can be done
    // heuristically."): double-strike potential, then can-attack-this-turn, then resulting power, then
    // card number; always attaches, except Lizard Blades entering onto nothing that gains double strike
    // from it. DecisionProviders.cpp, "Sigarda's Aid host".
    int EquipmentEtbAttachHost(const GameState& s, int controller, const Card& equip_card,
                               const std::vector<int>& candidate_bf_indices) const override;
    // CAST ORDER: the USER-ADOPTED full order (docs/design/colossus-hammer-cast-order.md; AI-drafted
    // 2026-10-17, adopted 2026-10-18 with the equip abilities in it), behind MTG_COLOSSUS_ORDER (heurarm
    // COLOSSUS_ORDER), DEFAULT ON -- =0 returns every hook below to the generic answer. The casts carry
    // one position per card; the activations run after every cast, in the order ActivationOrderRankFor
    // gives them. DecisionProviders.cpp, "Cast order".
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    bool        OrderOpaqueCastsByRank() const override;
    int         LandDropCastOrderRank() const override;
    int         ActivationOrderRankFor(const GameState& s, const CardDefinition& d, int act_class) const override;
    // PATH TO EXILE IS NEVER CAST (USER 2026-10-18: "Path to Exile can be excluded entirely via a
    // heuristic for goldfishing"; MTG_COLOSSUS_NO_PATH, default ON) -- the KittyEquipment Swords shape.
    // Human play and MTG_UNPRUNE=uacast still offer it. With it on, OffersRemovalCast above is never
    // reached for this deck.
    bool NeverCast(const CardDefinition& def) const override;
    // EQUIPMENT TUTORS (Steelshaper's Gift, Open the Armory): Colossus Hammer ALWAYS and FIRST; Lizard
    // Blades only with no creature to carry it, or no double striker and no cheap attach; Loxodon
    // Warhammer / Dragonfire Blade only with no cheap attach (MTG_COLOSSUS_TUTOR_OTHERS, default ON; =0
    // never). USER 2026-10-18; MTG_COLOSSUS_TUTOR_HAMMER (default ON). DecisionProviders.cpp, "Equipment tutors".
    std::vector<std::string>
    TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // CLEANUP DISCARD: the AI-DRAFTED 5i buckets (docs/design/colossus-hammer-discard-policy-proposal.md),
    // behind MTG_COLOSSUS_BUCKET_DISCARD (heurarm COLOSSUS_BUCKET_DISCARD), DEFAULT OFF until the USER
    // reviews them. ONE index; re-asked after every shed while on.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};

// Breaching Dragonstorm (cascade / free-cast pile). Rode GenericProvider -- it trips no other
// signature, so this routing is additive.
class BreachingDragonstormProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Kills off free-cast chains (cascade, "
               "Creative Technique) and Maelstrom Wanderer GRANTS HASTE, so a bound must cover "
               "cards cast this turn off the top -- the hardest shape on the list." }; }
    const char* Name() const override { return "BreachingDragonstorm"; }
    // Cleanup discard: the USER-settled bucket policy (2026-10-09,
    // docs/design/breaching-dragonstorm-discard-policy-proposal.md "BreachingDragonstorm: SETTLED") --
    // KEEP the only red source > enabler 1 > mana to 5 (flat, counting the board) > enabler 2 > a
    // colour-payable payoff > a 2nd one. MTG_BREACH_BUCKET_DISCARD=0 restores GenericProvider's max-MV
    // fallback (the A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // NOT prefix-stable while the buckets are on (the land tie-break reads the HELD payoffs, and a filter
    // loses its feeder when the last other land goes), so a multi-card cleanup is re-ranked per shed.
    bool CleanupDiscardShedStable() const override;
    // MTG_BREACH_ORDER -- the USER-APPROVED TOTAL cast order (2026-10-14, docs/design/cast-order-review-
    // 2026-10-14.md "BreachingDragonstorm -- SETTLED"; measured in docs/design/soldiers-breaching-cast-
    // order-2026-10-15.md): land > Breaching Dragonstorm > Boarding Party > Annoyed Altisaur > Maelstrom
    // Wanderer > Creative Technique > Call Forth the Tempest > Sakashima's Protege, all main 1. Every
    // nonland card here is ORDER-OPAQUE (cascade, Creative Technique, Breaching Dragonstorm's walk), so
    // the rank is read only because OrderOpaqueCastsByRank opts in; a rank tie between two different
    // cards goes to the NAME. DEFAULT ON; =0 => DeckProvider (plan = hand order) byte-for-byte.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        OrderOpaqueCastsByRank() const override;
    bool        CastOrderTotalByName() const override;
};

// Anti-Lifegain combo (Tainted Remedy / Plague Drone / Aria / Reverent Silence): the
// deck whose damage flows through opponent-lifegain flipped to loss. Overrides the
// tutor/fetch/alt-payload/enabler-ordering hooks; inherits Generic for the rest.
class AntiLifegainProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. This deck kills by damage flows through opponent LIFEGAIN flipped to loss, so the bound is over lifegain sources" }; }
    const char* Name() const override { return "AntiLifegain"; }
    bool ArchetypeCardValue(const GameState&, const CardDefinition&, int, int&) const override;
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    std::vector<std::string> FetchCandidates(const GameState&, int, const CardParams&) const override;
    // EXISTING PROVIDER PRUNE, PENDING USER REVIEW (2026-11-14): one fetch target searched. FetchCandidates here
    // already returns the single best pick; ModernRwBurnProvider inherits this override, and its own list can hold
    // more than one name (the fallback when neither Sacred Foundry nor Mountain is left). Explicit since the base
    // default became EVERY target (USER 2026-11-14), so both decks' play is byte-identical.
    std::vector<std::string> FetchSearchCandidates(const GameState&, int, const CardParams&,
                                                   const std::vector<std::string>& ranked) const override
    { return FetchTopPickOnly(ranked); }
    // The battlefield fetchland's pick list ranked by THIS provider's FetchCandidates, narrowed to its
    // FetchSearchCandidates (top-1: an existing provider prune, pending USER review), so its activation and its
    // on-play land drop read ONE list (USER 2026-11-14). The order reads hand / board / library order, so the
    // pick-list memo is declined (LandSearchPickOrderKey = false). DecisionProviders.cpp, after GenericProvider.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    bool ConsiderFetchHold(const GameState&, const CardDefinition&) const override { return false; }
    bool CanAutoFireAltPayload(const GameState&, int, const CardDefinition&) const override;
    // CastEnablerFirst: no override -- enabler-first is the generic param-derived ENABLES tier
    // now (lifegain_to_loss -> rank 0, card-dependency-map).
    // CastOrderRank / MainPhaseOverride: the USER's 2026-08-18 review of this deck's order --
    // Swords after Invigorate, Skyshroud Cutter down with the m2 group, Reverent Silence Main2
    // and last. MTG_AL_TUTOR_LAND_ORDER completes the USER's 2026-10-14 review with
    // Enlightened Tutor after Idyllic Tutor and a declared land-first slot.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    int LandDropCastOrderRank() const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    // The REAL m1/m2 split (USER ruling 2026-08-21: "There should be a real split between the
    // two, not a re-evaluation") -- opt this deck into the pre-combat Main2 filter, and scope the
    // searched interior second main to the split being live, exactly the FiveColour package.
    // Both gated default-OFF pending measurement + the user's classification review.
    bool ClassifiesMainPhases() const override;
    // The ROLLOUT site's playout policy (the branch site is unconditionally searched engine-wide
    // since 2026-09-05; searched-second-main-unconditional.md). AL DECLINES the searched rollout
    // on measurement. See the .cpp note.
    bool PhaseFilterRootTurnOnly() const override;

    // The FiveColour condemnation doctrine, AL arm (USER 2026-08-21: one condemnation across a
    // turn's phases and breakpoints; AL first). MTG_AL_CONDEMN / MTG_AL_BP_CONDEMN, both
    // default OFF pending measurement, both scoped to the split (see the .cpp notes -- the
    // breakpoint half is PREDICTED unsafe: Idyllic Tutor is a value-changing acquisition).
    bool CondemnsPassedMainPhase() const override;
    bool CondemnsConsideredAtBreakpoint() const override;
    bool ShouldEmitRiskyAltPayload(const GameState&, int, const CardDefinition&, bool) const override;
    // Tainted Remedy and Plague Drone are the SAME role (opponent lifegain -> loss) and you only
    // need one at a time, so holding one makes the other a redundant required piece rather than a
    // protected "last copy" (user 2026-08-07).
    const std::vector<std::string>* InterchangeableRequiredGroup(const std::string&) const override;
    // Cleanup discard: USER-AUTHORED bucket policy (2026-08-07) -- keep 1 enabler + enough mana,
    // maximize payoffs. State-dependent (board mana, enabler status, opponent creatures), so it
    // lives here rather than in a profile discard_order. MTG_AL_BUCKET_DISCARD=0 -> generic base.
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // Seeking the Grove drip is useful exactly when a lifegain->loss enabler (Tainted Remedy / Plague
    // Drone) is active -- it reverses the opponent's "gain 1" into 1 damage. Drives the two drip rules
    // (colours-not-{C}, and the end-of-main sweep); default false in the base provider.
    bool OpponentLifegainUseful(const GameState&, int) const override;
    // Exalted-aware attack declaration: a 0-power, no-attack-trigger dork must NOT swing alongside a
    // real attacker (it deals nothing and breaks the lone-attacker Exalted bonus from Ignoble
    // Hierarch); it attacks only as the sole eligible creature (to switch Exalted on / carry an
    // Invigorate pump). Required for mana-source reservation to be lossless here (a HELD dork that
    // then pointlessly attacked would forfeit Exalted).
    bool ShouldAttackWith(const GameState&, const Permanent&) const override;
    // Mana-hungry combo (dorks + on-curve enabler deploy) with NO land-as-resource mechanic -> the NC
    // search should ALWAYS develop mana, not just while establishing the base. Aggressive (ungated).
    double NcLandDropTempoBonus(const GameState&, int) const override;
    // (No tutor width. Its old 2 was EXHAUSTIVE, not a prune: both tutors here fetch from a pool of
    // exactly two distinct names -- Tainted Remedy and Aria of Flame -- so play digests were
    // byte-identical from width 2 to 12.)
};

// ---- DIG OFFER UTILITIES (DecisionProvider::DigOfferAt; USER 2026-10-14) -----------------------------------
// SearchedDigOffer -- THE SEARCHED DIG CHOICE (MTG_DIG_SEARCHED_CHOICE, default ON; USER 2026-10-13 "It
// shouldn't be automatic"): a no-dig twin for every plan that can reach a dig source -- every plan when a
// source exists now, else only a plan whose own drop is a sac-draw land -- plus the dig-while-affordable
// variant when `while_affordable` (an opt-in deck's axis). The provider's gate still restricts the base
// plan's own dig, so the twin is "don't" beside the gate's "do". With the lever off: the legacy axis only
// (`while_affordable` decks whose source the PRE-CAST pool can pay), byte-identical to before.
DigOffer SearchedDigOffer(const DecisionProvider& prov, const GameState& s, bool while_affordable);
// DigOfferPrunedToGate -- THE DECK'S ONE-OPTION PRUNE: the dig decision is restricted to the provider's
// gate -- the plan digs exactly where its ShouldConsiderDig passes, nothing where it fails -- and no sibling
// world is offered. For a deck that WANTS its dig (measured: the no-dig twin near-pure cost); a provider
// heuristic restricting an option, never logic in the search.
DigOffer DigOfferPrunedToGate();

// Treasure Hunt + Land's Edge: dig-when-stuck, Land's Edge fire count, deck-aware
// scry/surveil keep, and land-first discard. Inherits Generic for the rest.
class TreasureHuntProvider : public DeckProvider
{
public:
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    bool        OrderOpaqueCastsByRank() const override;
    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9830 at d3/b10 and 0.9437 at d5/b20, quality
    // 0 and -2 (BETTER) games of 800 in the two cells. ms 0.949 vs null 0.991.
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. This deck kills by a dig/ramp shell -- establish the kill route before assuming combat" }; }
    const char* Name() const override { return "TreasureHunt"; }
    bool        HasAnyDigSource (const GameState&) const override;
    bool        ShouldConsiderDig(const GameState&) const override;
    std::string SelectDigSource (const GameState&, const ManaPool&, bool&) const override;
    DigOffer    DigOfferAt(const GameState&) const override;
    int         LandsEdgeFireCount(const GameState&, int) const override;
    bool        DiscardLandsFirst(const GameState&) const override;
    bool        ScryKeepOnTop(const GameState&, const Card&) const override;
    bool        ShouldCastDrawEngine(const GameState&, int, const CardDefinition&) const override;
    // The depth-0 "Treasure Hunt before the land drop" rule (moved here from AIEngine 2026-10-14).
    bool        LandDropAfterDrawEngine(const GameState&, int) const override;
    std::string PostDrawKeepLandName(const GameState&, int) const override;
    bool        HoldDeferredDropForLethal(const GameState&, int) const override;
    bool        HoldDeferredDropForFurtherDig(const GameState&, int) const override;
    bool        HasExtraLethalModel() const override;
    int         ExtraLethalDamage(const GameState&, const std::vector<const CardDefinition*>&) const override;
    bool        ArchetypeCardValue(const GameState&, const CardDefinition&, int, int&) const override;
    KeepGuard   KeepFloor(const std::vector<Card>&, int, bool) const override;
    // Cleanup discard: THE deck that makes this decision. Per 400 d0 games it discards 336 times;
    // every other deck in the suite is under 40 and five are at zero. The base rule sheds "the first
    // non-staged land in hand order", which for this deck is a choice among 4-22 lands spanning 13
    // distinct names -- a Reliquary Tower, three cyclers, a sac-to-draw, two depletion/storage
    // lands, two ETB-scry lands and four duals. Those are different cards, not copies of "a land".
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // The SHED ORDER is the untruncated ranking: the top-1 narrowing above bounds the executor's
    // searched fan, and this deck's cleanups shed many cards, not one.
    std::vector<int> CleanupDiscardShedOrder(
        const GameState&, const std::vector<std::string>*) const override;
    // NOT prefix-stable: the ranking bands SPARE copies first, so shedding the duplicate Land's Edge
    // makes the survivor the only outlet and moves it to the back. Verified against the per-shed
    // loop (MTG_DISCARD_SHED_VERIFY) -- batching this rule sheds both outlets.
    bool CleanupDiscardShedStable() const override { return false; }
    // The FULL keep-set ranking (every hand index, preference order) behind the hook above. The
    // hook returns only the TOP pick -- the ranking IS the decision, so the searched pass has
    // nothing to fan over (user design 2026-08-06) -- but the multi-card consumers (Land's Edge
    // pitch, Throes retrace cost) need the whole ordering and call this directly.
    std::vector<int> CleanupDiscardFullRanking(
        const GameState&, const std::vector<std::string>*) const;
    // The only deck that opts into branching the ROLLOUT's cleanup shed. MTG_TH_DISCARD_WIDTH
    // overrides for the sweep; see the definition for the measured value.
    int CleanupDiscardSearchWidth() const override;
    // Throes of Chaos' retrace cost is "discard a land" -- the SAME question the cleanup shed and
    // the Land's Edge pitch ask, so it gets the same answer rather than a third opinion. The base
    // rule was first-land-in-hand-order, which this deck has now measured twice as the wrong way
    // to choose among 13 distinct lands.
    std::vector<int> RetraceDiscardCandidates(
        const GameState&, int, const std::vector<int>&) const override;
};

// Aether Vial decks (Slivers, Knights): the hand-aware vial charge policy.
class VialProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    // The hand-aware charge policy this class existed for is now the ROOT default
    // (GenericProvider::WantVialCharge, adopted 2026-08-18) -- an archetype opt-in was the very thing
    // that let Goblins/Minotaur silently lose their Vial. The class stays so routing and the batch
    // [play] line still name the archetype; what it holds now is the Knights cast order below and
    // slivers_vial's cleanup-discard rule (the only deck that resolves here directly).
    const char* Name() const override { return "Vial"; }
    // MTG_KNIGHTS_ORDER (USER-reviewed Knights cast order, 2026-08-19): the cast-trigger
    // watcher (Worthy Knight) before the tribe, the gated ETB digger (Acclaimed Contender)
    // early when its board condition already holds and late otherwise. PARAM-derived tests
    // only -- no sliver carries cast_trigger_* or etb_dig_* params, so the shared provider
    // stays byte-identical for slivers_vial (verified against cards.json 2026-08-19).
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // The USER-settled slivers_vial cleanup-discard buckets (2026-10-09,
    // docs/design/slivers-vial-discard-policy-proposal.md): the shared 3-turn CURVE FILL with LORDS
    // FIRST, an interleaved land / anthem / unique-grant keep ladder, Vial surplus after turn 1.
    // MTG_SLIVERS_BUCKET_DISCARD (default ON; =0 -> GenericProvider's max-MV ranking). Every deck
    // that RESOLVES to this class directly is slivers_vial (checked 2026-10-09: Knights, WhiteKnights
    // and Soldiers derive from it and override this hook; Goblins, Minotaur and Pirates route to their
    // own providers), and the land targets are DERIVED from the deck's dominant creature mana value
    // (GameState::vial_target_mv), so no land constant sits on this shared base.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // NOT prefix-stable while the slivers rule is on: shedding the soft 4th re-shapes the fill, and
    // shedding the first Cloudshredder / Hatchery makes the 2nd copy live -- so a multi-card cleanup
    // re-asks after each shed. =0 (the generic ranking) keeps the batched path. Subclasses with their
    // own discard rule declare their own (Knights, WhiteKnights; Soldiers pins true).
    bool CleanupDiscardShedStable() const override;
};

// slivers_vial (2026-11-03). An empty derivation of VialProvider -- the deck keeps every Vial hook it played
// with, the cleanup-discard rule included -- plus the two Slivers-only rules below. Routed on a mainboard
// signature only Slivers carry (grants_replicate_to_subtypes or affinity_for_subtype) above `vial`.
// Name() stays "Vial", the archetype the deck has always reported.
class SliversProvider : public VialProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Slivers' Vial, replicate, and affinity lines need a deck-specific winless proof." }; }
    // MTG_SLIVERS_ORDER -- the TOTAL cast order, USER-APPROVED 2026-11-03 with every card in its own row
    // (docs/design/cast-order-drafts-2026-10-14/slivers_vial.md section 3): Hatchery Sliver first, Thrumming
    // Hivepool last. DEFAULT ON; =0 => VialProvider::CastOrderRank byte-for-byte. A rank tie between two
    // different cards goes to the NAME (CastOrderTotalByName).
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    // MTG_SLIVERS_REPLICATE_TOPK -- the USER's replicate prune (2026-11-03): one count per replicate cast,
    // the most copies the plan's leftover mana pays (DecisionProvider::ReplicateTopCountOnly). DEFAULT ON.
    bool        ReplicateTopCountOnly(const GameState&) const override;
};

// Knights (Aether Vial knight tribal). Rode VialProvider and STILL DOES -- it derives from it, so
// the Vial charge/drop policy this deck was measured with is inherited unchanged. This is the
// "derive from a different one if there is code to reuse" case in the user's directive.
class KnightsProvider : public VialProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the likely sole route, but Aether "
               "Vial puts a creature onto the battlefield at instant speed and Kinsbaile Cavalier "
               "grants DOUBLE STRIKE -- both have to be priced before any bound is sound." }; }
    const char* Name() const override { return "Knights"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    int LandDropCastOrderRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // The USER-settled Knights cleanup-discard rule (2026-10-09,
    // docs/design/knights-discard-policy-proposal.md): lands to 3 (4 with a 4-drop held), Vial
    // surplus after turn 1, and ONE creature pool kept by a 3-turn CURVE FILL (most creatures cast,
    // then more lords, then value). MTG_KNIGHTS_BUCKET_DISCARD (default ON; =0 -> GenericProvider's
    // max-MV ranking, not whatever VialProvider holds). Declared HERE, on KnightsProvider, so Knights
    // can never inherit a rule placed on the shared VialProvider base (the proposal's section 0).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // NOT prefix-stable while the rule is on: shedding the held 4-drop lowers the land target to 3
    // (a kept 4th land turns surplus), and shedding the off-colour card releases the fixer it was
    // holding -- so a multi-card cleanup must re-ask after each shed. The generic fallback (=0) is
    // prefix-stable, so it keeps the batched path.
    bool CleanupDiscardShedStable() const override;
    // ACCLAIMED CONTENDER'S DIG -- the deck policy (MTG_KN_ETBDIG_RANK, DEFAULT ON since 2026-11-20 -- the parent's
    // default, the USER may overrule: it played identically to the searched default on all 6000 paired A/B games at
    // ~1.6-1.8% fewer units; docs/design/provider-heuristic-required.md). =0: the deck carries the provider-policy RED
    // FLAG and plays the engine's searched default (every legal match, library order). WhiteKnights inherits it.
    // On: same-NAME copies folded onto the first (exact,
    // the PiratesProvider precedent), the rest RANKED -- castable now with the untapped lands (site 10 can deploy it
    // this turn), then lord value on the current board (power_bonus x own creatures it pumps), then castable next turn,
    // then mana value -- and the axis keeps EVERY ranked match (an ORDER, not a cut; the rank decides the playout's
    // pick beyond the horizon and the search's tie-break / budget order).
    std::vector<int> EtbDigCandidates(const GameState& s, int controller, const std::vector<Card>& examined,
                                      const std::vector<int>& legal) const override;
    int EtbDigSearchWidth() const override;
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override;
};

// WhiteKnights (2026-09-25) -- mono-white Knight tribal on Aether Vial, a DIFFERENT shipping list
// from Knights above. A derivation of KnightsProvider: it inherits every judgement hook
// byte-for-byte (the Vial charge policy from VialProvider, the USER-reviewed MTG_KNIGHTS_ORDER cast
// order, and the root defaults for everything else) EXCEPT the cleanup discard, which since
// 2026-10-09 is its own USER-settled rule (the Knights rule plus extras; see below). It exists for
// the reasons the every-deck-owns-a-provider rule gives -- a name in scripts/provider_audit.py and a
// place to hold a certificate -- and NOT to narrow anything.
//
// WHY IT IS NEEDED AT ALL: both lists trip the `knights` signature (both mainboards run Knight
// Exemplar, Worthy Knight and Acclaimed Contender), so without this they would SHARE a provider and
// provider_audit.py --check would fail. Routed ABOVE the knights branch.
//
// HOW THE TWO ARE TOLD APART, stated plainly because it is the fragile part: the WhiteKnights
// signature is OR-ed over battle_cry_power / soulbond / team_pump_grants_double_strike -- four
// different cards (Accorder Paladin, Hero of Bladehold, Silverblade Paladin, Valiant Knight) across
// three params, all new and gated, so no other shipped deck's MAINBOARD sets any of them. But note
// that `Knights` lists Accorder Paladin, Hero of Bladehold and Valiant Knight in its SIDEBOARD, and
// the signature scan reads deck.mainboard only. So the discrimination survives a swap within
// WhiteKnights, and would break if one of those three were moved into Knights' MAINBOARD.
//
// That fragility is bounded, and it is worth saying why: because this is an EMPTY derivation, a
// misroute between these two providers is PLAY-NEUTRAL -- WhiteKnights running on KnightsProvider
// behaves identically, since there is no hook here to lose. The cost of getting it wrong is the
// audit name and the certificate, not the deck's play. If either list ever earns a measured hook,
// that stops being true and the signature needs a sturdier discriminator.
// (2026-10-09: it HAS stopped being true for the cleanup discard -- the USER-settled WhiteKnights
// rule below is the Knights rule PLUS extras keyed on params Knights' mainboard does not carry
// (removal, a mana rock), so a misroute would now cost WhiteKnights those extras.)
class WhiteKnightsProvider : public KnightsProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED, and this list is HARDER to bound than Knights, "
               "not easier. Combat looks like the sole route (no burn, no drain), but three separate "
               "things have to be priced first: Aether Vial puts a creature onto the battlefield at "
               "instant speed; Valiant Knight's {3}{W}{W} grants the whole team DOUBLE STRIKE, so a "
               "board's reach can double at will for mana already counted; and Silverblade Paladin's "
               "soulbond doubles one more body for free. Lightning Greaves also grants HASTE, so a "
               "creature's damage is not deferred to the next turn. Any 'provably winless this turn' "
               "bound that ignores the double-strike activation is simply wrong." }; }
    const char* Name() const override { return "WhiteKnights"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    int SoulbondPartner(const GameState& s, int controller, const Permanent& source,
                        const std::vector<int>& candidate_bf_indices) const override;
    // The USER-settled WhiteKnights cleanup-discard rule (2026-10-09,
    // docs/design/whiteknights-discard-policy.md): the Knights curve rule plus the extras -- Swords /
    // Unexpectedly Absent shed first, Sol Ring and Remote Farm count as mana (one source each toward the
    // land quota, their 2-mana output in the fill), duplicate legends shed early. MTG_WK_BUCKET_DISCARD (default ON; =0 -> GenericProvider's max-MV ranking,
    // independent of MTG_KNIGHTS_BUCKET_DISCARD). This is the first judgement hook this class holds,
    // so the "misroute between the two Knight providers is play-neutral" note above no longer holds
    // for the cleanup discard: the two rules differ by the extras.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;   // false while the rule is on (see Knights)
};


// Soldiers (2026-10-04) -- W/x Human Soldiers on Aether Vial. Stage 4a: before this class the deck
// rode VialProvider, SHARED with slivers_vial, which provider_audit.py --check rejects. An EMPTY
// derivation of VialProvider -- what the deck actually routed to -- so it inherits every judgement
// hook byte-for-byte (VialProvider's MTG_KNIGHTS_ORDER cast-order clauses key on
// cast_trigger_creates_tokens / etb_dig_requires_subtypes, which no Soldiers card carries, so they
// fall through to the generic rank; everything else is the root default). It exists for the
// every-deck-owns-a-provider rule: a name in the audit, a certificate, and the home for any
// deck-specific hook that is later MEASURED and USER-ADOPTED (the cast order below, USER-approved
// 2026-10-14, is the first).
class SoldiersProvider : public VialProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat looks like the only route to the "
               "opponent's life (no burn, no drain), but three things must be priced before any "
               "winless-this-turn bound is sound: Aether Vial puts creatures onto the battlefield at "
               "instant speed (Cathar Commando also has flash); Fortified Beachhead's {5}+{T} team "
               "pump and Harbin's 5-Soldier attack pump add power after the board is read; and Rick's "
               "anthem switches on mid-turn once a fourth Human is controlled." }; }
    const char* Name() const override { return "Soldiers"; }
    // MTG_SOLDIERS_ORDER -- the TOTAL cast order: agent-authored (analyze-deck 4a/5e, 2026-10-04),
    // USER-APPROVED 2026-10-14 with Thalia's Lieutenant moved to 4th (docs/design/cast-order-rankings.md,
    // "Soldiers"; docs/design/soldiers-breaching-cast-order-2026-10-15.md). DEFAULT ON; =0 =>
    // VialProvider::CastOrderRank byte-for-byte. Role slots by params, the order-free block cheapest
    // first, and a rank tie between two different cards goes to the NAME (CastOrderTotalByName).
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    // Authored cleanup-discard BUCKET policy (analyze-deck 5i; docs/design/soldiers-discard-policy-
    // proposal.md): MANA (lands net of board, quota 4) / THREATS (catch-all, param-derived value,
    // distance-to-playable) / VIAL (one, early only), every hand card named.
    // MTG_SOLDIERS_BUCKET_DISCARD (default ON per the authoring brief; =0 ->
    // GenericProvider::CleanupDiscardCandidates, the max-MV fallback). PROVISIONAL (user review).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // PINNED to the class default (batched multi-shed path). VialProvider declares its slivers rule
    // unstable (2026-10-09), and Soldiers must not inherit that: its own rule above has always run
    // batched, so this keeps it byte-identical.
    bool CleanupDiscardShedStable() const override { return true; }
};

// VAMPIRES (B/R/W Vampire tribal on Aether Vial, onboarding 2026-10-18; analyze-deck Stage 4a).
// DERIVES FROM VialProvider -- the provider this deck ROUTES TO TODAY on its non-accidental signature
// (Aether Vial is the only signature-bearing card it held before this onboarding, the Knights /
// Soldiers precedent). Its other routes are the archetype-NEUTRAL misroute class: Falkenrath Pit
// Fighter's sac_creature_outlet would set `goblin` (GoblinsProvider's sac-outlet deferral) and Markov
// Baron's convoke (cluster A1) would set `melira_pod` (MeliraPodProvider's persist-combo rules) -- so the
// deck has its own signature, routed at the top of the chain (see `vampires` in DetectDecisionProvider),
// OR'd across several Vampires-only params from DIFFERENT cards (Pit Fighter, Stromkirk Condemned,
// Voldaren Estate, Bloodghast; the madness / combat / transform params are OR'd in by later
// integrators) so no single deckbuilding swap can lose it.
//
// INHERITED BYTE-FOR-BYTE from VialProvider: the root Vial charge policy, the Knights cast order
// (param-gated, inert here) and -- USER QUESTION OPEN -- slivers_vial's cleanup-discard buckets
// (MTG_SLIVERS_BUCKET_DISCARD), which this deck rode before it had a provider. Discard buckets are
// USER-owned; nothing here changes them.
//
// HOLDS (AGENT-DRAFTED 2026-10-18, design_A2 §8 -- PENDING USER REVIEW; MTG_VAMP_DRAFT_ORDERS, default
// ON, =0 restores the inherited/base orders): three ORDERING hooks for the A2 activations. Each ORDERS
// the candidates the engine emits and never removes one -- inside the search window every variant is
// still branched; the order decides move ordering and the beyond-horizon (depth <= 0) pick only:
//   * ActivationDiscardCandidates -- which hand card an outlet discards: a graveyard-landfall card
//     (Bloodghast) while a land in hand will bring it back -> lands beyond the curve's need -> the
//     highest-MV card the board cannot cast this turn -> the inherited ranking for the rest;
//   * SacOutletVictimCandidates -- which Vampire Falkenrath Pit Fighter eats: a returnable Bloodghast ->
//     a summoning-sick low-power body -> the Pit Fighter itself -> tokens -> other bodies -> lords last;
//   * ActivationOrderRank -- the trailing pass: Blood creation (it reads the Vampire count) -> Stromkirk
//     Condemned's pump -> Blood cracks -> Falkenrath Pit Fighter (it LOWERS the Vampire count).
class VampiresProvider : public VialProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the main route to the opponent's "
               "life, but several things must be priced before any winless-this-turn bound is sound: "
               "Aether Vial and madness put creatures onto the battlefield at instant speed, Stromkirk "
               "Condemned pumps the team after the board is read, Bloodghast returns with haste on a "
               "land drop, and Drana / Stromkirk Captain change combat damage (first strike)." }; }
    const char* Name() const override { return "Vampires"; }
    std::vector<std::string> ActivationDiscardCandidates(
        const GameState& s, const CardDefinition& src_def, const std::vector<std::string>& names) const override;
    std::vector<int> SacOutletVictimCandidates(
        const GameState& s, const Permanent& src, const std::vector<int>& reps) const override;
    int ActivationOrderRank(const GameState& s, const CardDefinition& d) const override;
    // The post-combat discard-pump dominance fold (Vampires perf 2026-10-18, docs/design/
    // vampires-search-cost.md): the deck's half of the proof, checked card by card against the list
    // (Vampire.cod, 2026-10-18). (a) No post-combat power/toughness reader: the only power readers are
    // combat ones (Drana's first-strike counters, the lords, Captain's first strike) and Pit Fighter /
    // Blood / steal / transform / Voldaren Estate read counts and creature types, never power. (b) No
    // graveyard or discard reader but Bloodghast's own graveyard landfall (engine-exempt) and madness
    // (Falkenrath Gorger's grant, Markov Baron / Asylum Visitor's own; a madness CAST is never folded,
    // the decline is a plain discard). The hand-size readers (Asylum Visitor's hellbent upkeep draw, the
    // cleanup's seven) are the engine's half. A card added to the list that reads the graveyard,
    // power after combat, or a discard must revisit this.
    bool PostCombatPumpDiscardFoldOptIn() const override { return true; }
    // MTG_KO_M2_NO_REACH (Vampires search-cost round 2, docs/design/vampires-search-cost-2.md): the deck's
    // vouch, checked card by card against Vampire.cod's MAINBOARD (2026-10-21): the opponent loses life only
    // to combat damage. Lifelink (Vampire of the Dire Moon, Markov Baron) gains OUR life (Mavren Fein left the list);
    // Asylum Visitor's upkeep loss and Voldaren Estate's pay-1-life are OURS; Pit Fighter / Blood / Anje-less
    // loot draw; Captivating Vampire steals; Bloodline Keeper makes tokens; nothing mills or poisons the
    // opponent and nothing grants an extra combat. The sideboard (Anje Falkenrath, Anje's Ravager,
    // Worldfire) is not reachable in a game (no wish) -- and Worldfire would set life to 1, not 0. A card
    // added to the list with any non-combat reach must revisit this.
    bool PostCombatCannotKillOptIn() const override { return true; }
    // The USER's play rules (2026-10-21), restrictions of the collected options in every world but human
    // play (DecisionProvider::RestrictsCollectedActions):
    //   MTG_VAMP_NO_STEAL (heurarm VAMP_NO_STEAL, DEFAULT ON): *"Heuristically it isn't worthwhile to use
    //     Captivating Vampire's ability."* -- the steal is never offered.
    //   MTG_VAMP_SOCIALITE_M2 (heurarm VAMP_SOCIALITE_M2, DEFAULT ON): *"Vampire Socialite should always be
    //     cast in main 2, so it can benefit from the damage dealt."* -- no pre-combat hand cast or Aether
    //     Vial put of a card with Socialite's opp-lost-life clauses.
    bool RestrictsCollectedActions() const override;
    // MTG_VAMP_ALWAYS_LAND (heurarm VAMP_ALWAYS_LAND, PROPOSED 2026-10-21, DEFAULT OFF, for the USER): the census
    // put 48% of the deck's units under plans that hold a land with the drop open. Always make the land drop in
    // main 1 -- except while a Bloodghast is in hand or on the battlefield (a main-2 discard or Pit Fighter
    // sacrifice puts it in the graveyard, and a land played after that returns it).
    bool OffersLandDeferral(const GameState& s) const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // Vampires A1 (AGENT-DRAFTED, same lever): the madness default -- the base dominance rule (cast the
    // cheapest max-free option) except a graveyard-landfall card (Bloodghast) in a MAIN phase while this
    // turn's land drop is open and a land is in hand: DECLINE (it returns from the graveyard on that
    // land, haste permitting, for free -- design_A1 §3.4). Reached only beyond the horizon, at depth 0,
    // as the human preselect, and as the FRONT of the searched fan (the fan still holds every option).
    int MadnessCastDefault(const GameState& s, int controller, const CardDefinition& def,
                           const std::vector<MadnessOption>& opts, MadnessWindow w) const override;

    // ---- AI-DRAFTED 2026-10-18, PENDING THE USER: the cast order and the discard buckets ------------
    // docs/design/vampires-cast-order-2026-10-18.md. Both are USER-OWNED decisions; both ship DEFAULT
    // OFF and =0 / unset is byte-identical to the inherited VialProvider behaviour.
    //
    // MTG_VAMPIRES_ORDER (heurarm VAMPIRES_ORDER): the TOTAL cast order, by params --
    //   Vampire Socialite > Falkenrath Gorger > the three static lords (Stromkirk Captain > Legion
    //   Lieutenant > Captivating Vampire) > every other creature, cheapest first, then by NAME >
    //   Markov Baron (convoke: after every body this main can tap for it) > Aether Vial (its {1} is the
    //   one cost every land in the list can pay, so the creatures' restricted pips choose first).
    //   MainPhaseOverride carries the drafted main-1 / main-2 VIEW. It is DISPLAY-ONLY for this deck
    //   (the --cast-order-report): VampiresProvider opts into neither ClassifiesMainPhases nor
    //   CondemnsPassedMainPhase, so play still searches both mains for every card.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    //
    // MTG_VAMPIRES_BUCKET_DISCARD (heurarm VAMPIRES_BUCKET_DISCARD): the analyze-deck 5i buckets --
    // FREE sheds first (at CLEANUP, a creature card madness can cast right now from the untapped mana; a
    // Bloodghast with a land in hand to bring it back), then DEAD cards, then lands past FOUR counting the board,
    // a late Vial, threats past a floor of two by castability x value (discard_dist), an early Vial,
    // the floor, the kept lands. ONE index per consultation (5i rule 5); a multi-card cleanup re-asks.
    // The same buckets ORDER the searched discard pins of Stromkirk Condemned / Falkenrath Pit Fighter /
    // the Blood token (ActivationDiscardCandidates) -- ordering only, every name is still a variant; there
    // the madness promotion is off (the plan's own casts spend the pre-plan mana it would read).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};

// Mono-red Burn (Searing Blaze's landfall damage is the deck's signature): once it has enough
// lands in play (its curve tops at mana value 2), it BANKS further land drops so a future
// topdecked Searing Blaze has a land to play for its landfall (3-to-face instead of 1). Its other
// judgement hook is the USER's cleanup-discard buckets (below); everything else inherits Generic.
class BurnProvider : public DeckProvider
{
public:
    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9850 at d3/b10 and 0.9274 at d5/b20, quality
    // 0 and 0 games of 800 in the two cells. ms 0.926 vs null 0.994.
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. This deck kills by direct damage, so a certificate must bound burn reach in hand+library, not just combat" }; }
    const char* Name() const override { return "Burn"; }
    bool PreferHoldLandDrop(const GameState&, int) const override;
    // Shard Volley is the deck's only sacrifice-a-land spell, and every land it could sacrifice is a
    // Mountain (no utility land whose loss is free) -- so holding it until it wins the game or unlocks
    // Spectacle is a pure gain in available mana. The rule, its exceptions and the measurement are at
    // the definition (DecisionProviders.cpp).
    bool HoldsSacLandBurn(const GameState& s, const std::vector<Action>& cands,
                          const std::vector<int>& sel, bool* rescued_by_exception) const override;
    // The USER's cleanup-discard buckets (2026-10-09, docs/design/burn-discard-policy-proposal.md
    // "burn: SETTLED"): 2nd Eidolon > dead Blaze/Blood > lands past 3 (+1 with a Blaze) > a Volley
    // with no land > burn beyond lethal > a 2nd Light Up the Stage > spare creatures > the keep
    // ladder. MTG_BURN_BUCKET_DISCARD (default ON; =0 -> GenericProvider::CleanupDiscardCandidates,
    // the max-MV fallback, with every required piece protected as before).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // Eidolon of the Great Revel is a mulligan.required_piece; its DISCARD protection is waived unless
    // the USER's single-Eidolon keep condition holds (same flag). Goblin Guide / Swiftspear stay
    // protected.
    bool CleanupDiscardProtectionWaived(const GameState& s, const Card& c) const override;
    // The bucket arm is not prefix-stable (a shed can move the Blaze land, the Volley land count or
    // the lethal walk), so a multi-card cleanup is re-ranked per shed; =0 keeps the default true.
    bool CleanupDiscardShedStable() const override;
    // THE USER'S CAST ORDER (2026-10-14, MTG_BURN_ORDER; docs/design/burn-cast-order-2026-10-15.md):
    // land > Goblin Guide > Monastery Swiftspear > Lightning Bolt > Shard Volley > Searing Blaze >
    // Searing Blood > Skullcrack > Light Up the Stage > Eidolon of the Great Revel. Ranks come from
    // PARAMS (haste creature / burn by mana value / spectacle / on-cast self-damage); an equal rank is
    // broken by NAME (CastOrderTotalByName, the shared comparator), so the order is total and never falls
    // to hand order. Shard Volley joins the burn (SacLandCastsInOrder); sets holding Light Up sort by
    // rank (OrderOpaqueCastsByRank). The land drop's two exceptions are LandPlanTieKey (the search) and
    // LandDropAfterDrawEngine (d0).
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool CastOrderTotalByName() const override;
    // MTG_BURN_BLOOD_FIRST (USER landfall rule): Searing Blood before Searing Blaze once a land entered this turn.
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool OrderOpaqueCastsByRank() const override;
    bool SacLandCastsInOrder() const override;
    int  LandPlanTieKey(const GameState& s, const std::vector<Action>& acts, bool plays_land,
                        bool provider_hold) const override;
    bool LandDropAfterDrawEngine(const GameState& s, int controller) const override;
    bool HeldDropOpensDrawContinuation() const override;
    // THE USER'S MAIN-2 RULE (2026-10-14, MTG_BURN_M2_RULE): main 2 casts only Light Up the Stage,
    // Eidolon, and Searing Blaze while no land has entered this turn -- plus what is played off a
    // main-2 Light Up (MTG_BURN_M2_NARROW picks the narrower reading). A provider restriction of the
    // post-combat options; main 1 stays fully searched.
    bool RestrictsMain2Casts() const override;
    bool Main2CastAllowed(const GameState& s, const Action& a) const override;
    // Once Eidolon resolves, it is the turn's last cast across both mains.
    // A main-1 Eidolon remains legal when nothing follows it this turn.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
};

// Creatureless Burn routes through BurnProvider because it plays Searing Blaze.
// Review the inherited search rules on this list before adopting a play profile.
class CreaturelessBurnProvider : public BurnProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. A winless bound must account for copied burn, Wheel draws, and Scepter casts" }; }
    const char* Name() const override { return "CreaturelessBurn"; }
    // Burn's post-combat restriction was measured for its creature/spectacle list. This
    // list has neither; Wheel, Ascension and Scepter must remain searchable in main 2.
    bool RestrictsMain2Casts() const override { return false; }
    int ScepterImprintValueBonus(const GameState&, const CardDefinition&) const override;
};

// Fetchland search routes this list through AntiLifegain before the Burn branch.
// Its own fetch choice uses the Boros mana needs instead of that four-colour policy.
class ModernRwBurnProvider : public AntiLifegainProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Bound Boros Charm's modes, burn, and combat before claiming a winless turn" }; }
    const char* Name() const override { return "ModernRwBurn"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool OrderOpaqueCastsByRank() const override;
    bool ShouldConsiderDig(const GameState& s) const override;
    bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const override;
    std::vector<std::string> FetchCandidates(const GameState& s, int controller,
                                             const CardParams& fetch_pp) const override;
};

// Midrange Burn uses the common baseline: the original Burn list's low-curve land
// banking and main-2 restrictions are invalid for Chandra and Incinerator.
// No Burn-specific judgement hooks are inherited; future narrowing belongs here.
class MidrangeBurnProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Bound direct burn, suspend, planeswalker "
        "abilities, Grim Lavamancer activations and combat before claiming a winless turn" }; }
    const char* Name() const override { return "MidrangeBurn"; }
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override;
    bool PrunesPassiveBurnTargets() const override;
    void FireblastMountainPairCandidates(
        const GameState& s, std::vector<std::pair<int, int>>& pairs) const override;
    void GraveyardDamageFuelCandidates(
        const GameState& s, std::vector<std::string>& pairs) const override;
    void GraveyardDamageTargetCandidates(const GameState& s, std::vector<int>& targets) const override;
    bool OffersPaidFireblastCast(const GameState& s) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    int CastOrderRank(const GameState&, const CardDefinition&) const override;
    bool OrderOpaqueCastsByRank() const override;
    int LegendKeepIndex(const GameState&, int, const std::vector<int>&) const override;
    // THE BURN SCRY (Magma Jet's scry 2; burnscry in DecisionProviders.cpp, USER 2026-11-22): candidate 0 by impact and
    // castability, two firm verdicts, and the order prune. Shared with CreatureBurnProvider.
    TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                      LookKind kind, int keep_decision) const override;
    int  ScryVerdict(const GameState& s, const Card& card) const override;
    bool ScryKeptOrder(const GameState& s, const std::vector<Card>& looked, std::vector<int>& kept) const override;
};

// 1 Drop Burn (onboarding 2026-11-17, Stage 4a): its OWN provider, an empty DeckProvider derivation of
// the Generic provider it routed to before (play-neutral by construction). Routed by the two params only
// this list carries: Needle Drop's target_dealt_damage_this_turn and Vexing Devil's
// etb_opp_may_take_damage_to_sac. Without them it carries Grim Lavamancer (midrange_burn) and Boltwave /
// Sunbaked Canyon (modern_rw_burn) but neither conjunct's `burn` / `anti`, so it fell to Generic.
// It owns the cast order (CastOrderRank below: the Needle Drop tier, and the USER-review full order) and
// the sound Fireblast-pair / Lavamancer-fuel / paid-Fireblast folds shared with Midrange Burn.
class OneDropBurnProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Bound direct burn (incl. Fireblast's free "
        "alternative cost and Skewer's spectacle), Vexing Devil's ETB 4, Needle Drop, Grim Lavamancer "
        "activations, Rift Bolt's suspend and haste/prowess combat before claiming a winless turn" }; }
    const char* Name() const override { return "OneDropBurn"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // THE PROPOSED FULL ORDER (MTG_ONEDROPBURN_ORDER, default OFF -- a USER review item, 2026-11-17; see
    // the definition and docs/design/analysis-1 Drop Burn.md). Off -> the tier-29 Needle Drop order only.
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    const char* CastOrderTierName(int rank) const override;
    // Sound folds shared with Midrange Burn (MTG_ONEDROPBURN_FIREBLAST_PAIR / _LAVAMANCER_FUEL /
    // _FIREBLAST_PAID, default ON): see the definitions.
    void FireblastMountainPairCandidates(
        const GameState& s, std::vector<std::pair<int, int>>& pairs) const override;
    void GraveyardDamageFuelCandidates(
        const GameState& s, std::vector<std::string>& pairs) const override;
    void GraveyardDamageTargetCandidates(const GameState& s, std::vector<int>& targets) const override;
    bool OffersPaidFireblastCast(const GameState& s) const override;
    // THE USER'S MAIN-2 RULE (2026-11-18), part of MTG_ONEDROPBURN_ORDER: main 2 casts only Needle Drop /
    // Skewer the Critics when COMBAT is the opponent's only damage source this turn, plus the card(s) a
    // main-2 Needle Drop draws. A restriction of the post-combat options; main 1 stays fully searched.
    bool RestrictsMain2Casts() const override;
    bool Main2CastAllowed(const GameState& s, const Action& a) const override;
    bool Main2StagerSnapshotsHand() const override { return true; }
    bool Main2RuleReadsNoncombatDamage() const override;
    // The USER's held-card clause (2026-11-19, MTG_ONEDROPBURN_M2_HELD): see Main2CastAllowed.
    bool Main2SnapshotsLands() const override;
    // THE USER'S ACTIVATION RULES (2026-11-18), part of MTG_ONEDROPBURN_ORDER: Grim Lavamancer's ping runs
    // before Needle Drop / Skewer (HoistsFaceGraveyardDamage) and in main 1 only (CollectedActionAllowed);
    // Sunbaked Canyon's sacrifice-draw in main 1 only (ShouldConsiderDig / DigOfferAt).
    bool HoistsFaceGraveyardDamage(const GameState& s) const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    bool ShouldConsiderDig(const GameState& s) const override;
    DigOffer DigOfferAt(const GameState& s) const override;
};

// Hinata, Dawn-Crowned (UR Crackle / cost-reduction combo). Its spells slash their cost by
// Hinata's "{1} less per target", which the deck maximises by targeting extra/own/opponent
// permanents -- so its goldfish opponent must present real targets. Layer 2 grows this provider
// with the board-aware multi-target discount and the Reality-Spasm -> Crackle mana ritual.
class HinataProvider : public DeckProvider
{
public:
    bool UsesAutomaticOrchardPreparations() const override;
    bool UsesPlanOwnedOrchardPreparation() const override;
    bool PlanOwnedOrchardPreparation(const GameState& s, bool pre,
        const std::vector<Action>& legal, std::vector<Action>& taps,
        std::vector<int>& payoffs) const override;
    bool MayOfferAutomaticOrchardSetup(const GameState& s, bool pre) const override;
    void AutomaticOrchardSetupActions(const GameState& s, bool pre,
        const std::vector<Action>& legal, std::vector<Action>& out,
        bool first_setup = false) const override;
    bool AutomaticOrchardSetupTailAllowed(const GameState& s,
        const std::vector<Action>& actions, bool pre) const override;

    bool RestrictsSelectedPrefixActions() const override;
    bool SelectedPrefixActionsAllowed(const GameState& prefix, const std::vector<Action>& cands,
        const std::vector<int>& sel, bool is_pre_combat) const override;
    bool CollectedOrchardTailAllowed(const GameState& prefix,
        const std::vector<Action>& tail, bool is_pre_combat) const override;
    bool AutomaticOrchardPreparations(const GameState& s, bool is_pre_combat,
        const Card& payoff, const std::vector<Action>& legal_taps,
        std::vector<std::vector<Action>>& preparations) const override;
    int BankManaTapEval(const GameState& s, const Permanent& source,
                       const CardDefinition* def, bool is_pre_combat) const override;
    bool HasGreedyPrefixValueAdjustment() const override;
    int GreedyPrefixValueAdjustment(const GameState& before, const GameState& prefix,
                                     const std::vector<Action>& cands,
                                     const std::vector<int>& sel, bool is_pre_combat) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Hinata"; }
    bool RestrictsCollectedActions() const override { return true; }
    bool CollectedActionAllowed(const GameState& s, const Action& a,
                                bool is_pre_combat) const override;
    // The Irencrag waste gate (MTG_IRENCRAG_WASTE + the MTG_IRENCRAG_* rule arms): see the definition.
    bool RestrictorSubsetWasted(const GameState& s, const std::vector<Action>& cands,
                                const std::vector<int>& sel, int j, int pool_total,
                                const std::vector<int>* arranged) const override;
    // The USER's settled order (MTG_HINATA_ORDER_FULL, 2026-10-14) beyond the scalar rank: TOTAL (a tie
    // breaks by name), BINDING inside cantrip plans (OrderOpaqueCastsByRank), and Irencrag Feat placed
    // SECOND LAST, right before the plan's last payoff (ArrangeCastOrder, MTG_HINATA_IREN_SECOND_LAST),
    // with both subset walks counting its follower in that arranged order (RestrictorFollowsArrangement).
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    bool RestrictorFollowsArrangement(const GameState& s) const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // Gamble's slot relative to the cantrips, SEARCHED (MTG_HINATA_GAMBLE_SEARCHED; the StompySurprise
    // dual-slot shape): the arranged order first, then Gamble after the cantrips. See the .cpp.
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
    // M2 FIXPOINT OPT-IN, mode 2 (ADOPTED 2026-09-06; USER approved the per-deck opt-in and
    // the 18-deck sweep found hinata the only converter). Evidence, both tiers + quiet box:
    // train smoke d0 -0.012/1000g; held-out regression net -12 game-turns (d0 -0.010, d3/d5
    // s3003 -0.01 each, one grading-variance counter-game); battery fix vs base 1/0/99 at
    // -4.5% units; CPU ~+1-8% on this deck only. Mode 2 over mode 1: same base-play behaviour
    // (0/0/100), strictly ahead on held-out (-12 vs -5) and rescues non-projecting kills in
    // the split doctrine. docs/design/searched-second-main-unconditional.md is the record.
    int M2FixpointOptIn() const override { return 2; }
    // EVERYTHING IS A SECOND-MAIN CAST (USER, 2026-08-29: "Everything can be classified as 2nd
    // main in Hinata. This is because the only attacker is Hinata itself and there are no pumps
    // [or haste or anything else of that type]"). The classification question is "does this help
    // THIS turn's attack?", and on this list nothing does: the only body that attacks is Hinata
    // herself (summoning-sick the turn she lands), Ornithopter of Paradise is a 0/2 mana dork,
    // and there is no pump, anthem, haste or haste-granter in the 60. The X payoffs and the
    // cantrips are all strictly >= as good after combat, which is the dominance the Main2 class
    // asserts.
    //
    // WHY THIS FAILED BEFORE, AND WHY IT IS DIFFERENT NOW. MTG_PHASE_CLASSIFY was measured as
    // "hinata's blocker" (+0.1331, 12 win->losses, classify-stack 2026-08-16) and the recorded
    // root cause was NOT the phase split: with cantrips classified Main2 the pre-combat main
    // collapsed to land-drops-only, but this deck's cantrips are what FIND the land and the drop
    // was MAIN-1-ONLY -- base played a land every turn T1-T6, the lever made 3 drops in 8 turns
    // (exemplar hinata_regression_d3_s2002 gi=188). That missing dependency edge is exactly what
    // Main2DropEnabled (MTG_MAIN2_DROP, EngineFlags.h) was built to close -- it was added for
    // this deck ("a deck can draw into a land in main 2 and must be able to play it", hinata
    // gi=99). So this arm is only meaningful WITH MTG_MAIN2_DROP=1, and measuring it without is
    // measuring the 2026-08-16 bug again.
    //
    // MEASURED AND REJECTED AS-IS, 2026-09-05 (the A/B this lever waited for -- it sat un-run
    // for a week; do not let a built lever idle unmeasured again). Pooled 6-arm sweep over
    // hinata's seven suite GT cells, 900 games/arm (logs/hinata_m2cap): RED ON ALL SEVEN CELLS
    // in both variants -- split+MTG_MAIN2_DROP 6.188 vs base 5.701 (+0.49/game), split under the
    // default-ON M2_RECONSIDER drop 6.029 (+0.33).
    //
    // WHY IT IS RED -- corrected 2026-09-06 by the unit profile (logs/hinata_cost). A first
    // write-up here blamed "interior-m2 spend amplification"; the measurement says the OPPOSITE:
    // the split is 42% CHEAPER (4.36M -> 2.52M units/100g; fs_pre collapses 4x, fs_main2
    // halves) and loses quality anyway. The mechanism is a CAPABILITY asymmetry, not spend:
    // fs_bp_wave goes 149,753 -> 0 -- FSLineTail (the m2 plan loop) HAS NO BREAKPOINT WAVE
    // PHASE (its group-cap comment: dropped groups are "unreachable at ANY budget"), so
    // classifying this cantrip deck's whole hand into Main2 moves every draw-continuation chain
    // into the one loop that cannot wave-walk it. The USER's doctrine is not refuted; the m2
    // loop is weaker than the m1 loop. The blanket-drop variant stays out regardless (it
    // re-bloats to 5.96M units for no quality gain).
    //
    // HALF-RESCUED 2026-09-06 (logs/hinata_m2axes): the wave walker was built (MTG_M2_WAVES, unconditional since
    // 2026-10-02) and measured NULL -- the missing lines were never EMITTED, because the searched
    // sub-decision AXES (ponder keep-vs-shuffle, tutor, etb-dig...) were M1-HOST-ONLY
    // (AppendSubdecisionAxes in TurnSolver.cpp, the ROOT CAUSE FOUND section of
    // searched-second-main-unconditional.md). With MTG_M2_AXES giving the m2 hosts the same
    // fan-out, this split goes +0.29 -> +0.15/game vs base (15 recovered / 6 new-worse; the
    // traced gi=88 Ponder game recovers its base win turn exactly) at 3.06M units -- still 30%
    // cheaper than base. The residual 18-game red is characterized (gi=66: six untapped
    // sources and lethal in hand at end of m2, at ANY budget): the split FORFEITS THE FREE
    // INTER-MAIN RE-SOLVE -- base's m2 solve is a second full-width decision that catches
    // cards drawn by an m1 chain, and the one committed m2 plan has no mechanism reaching a
    // trailing draw-breakpoint continuation. Fix sketch (m2 fixpoint re-solve, search+executor
    // in lockstep) in searched-second-main-unconditional.md; this lever stays a two-flag arm
    // (with MTG_M2_AXES) until that lands.
    //
    // DEFAULT OFF -> byte-identical.
    bool ClassifiesMainPhases() const override;
    bool PlaysOnlySecondMain() const override;
    bool Main1LandDropFolded(const GameState&) const override;
    // ...and the per-card doctrine that makes "everything" literal, rather than leaving it to the
    // base template classifier (which sends Draw* to Both and Tier-3 `None` to Main1-by-doubt).
    std::optional<MainPhase> MainPhaseOverride(const GameState&,
                                              const CardDefinition&) const override;
    // Cleanup discard: the deck's USER-AUTHORED KEEP PRIORITY (2026-08-07), assigned as ranks
    // and shed in reverse. Keep hardest -> shed first: Hinata #1, Reality Spasm #1, Crackle #1,
    // Sol Ring (never shed), Spasm #2 or Irencrag, mana up to 5 with colours (2U/1R/1W,
    // counting the board), Soulfire with Hinata, cantrips while pieces are missing (2 without
    // Hinata, 1 otherwise), Soulfire without Hinata, Magma Opus, extra mana or cantrips, extra
    // Crackle, anything else, inert spells (Distorting Wake / Icy Blast / Memory Lapse /
    // Remand -- always shed if available). Cantrip and Soulfire ranks move with the board, so
    // this is a rank assignment, not a static order. Derived from searched trial tables via the
    // discard-analysis stage; the priority list itself is the user's.
    // MTG_HINATA_DISCARD_ORDER=0 -> generic base (A/B hatch);
    // MTG_HINATA_CANTRIP_FIRST=1 -> the 1-mana-cantrip-above-mana arm (keeps a 2-source floor).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // Gamble (and any unrestricted tutor) is narrowed combo-aware: while no Hinata is in play
    // or hand, fetch Hinata (a no-Hinata hand is a dead hand); once she is online, the search
    // picks among the NEEDED names (SituationalCardRank above the cantrips: missing pieces, rituals,
    // Sol Ring, a land while screwed), else the ScryKeepOnTop line, else everything -- a merit rule,
    // no count. Honours MTG_UNPRUNED.
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // Combo-aware scry/dig: a no-Hinata hand is a dead hand (the payoffs are uncastable at full
    // price), so while no Hinata is in play or hand the dig HUNTS her -- keep Hinata, keep only
    // the lands/ramp/cantrips that cast or continue finding her, and bottom the dead payoffs.
    bool ScryKeepOnTop(const GameState&, const Card&) const override;
    // Ponder reorder keep-vs-shuffle (KeepReorderTop): Hinata is in a class of her own -- while she is not
    // in play or hand the combo (and even an affordable Soulfire) is out of reach, so a top set is
    // only worth keeping if it advances toward her: it contains Hinata, OR a dig/tutor toward her
    // plus at least one other useful card. Otherwise shuffle and dig fresh. Once she is online, keep
    // iff any card is wanted (the generic rank-threshold behaviour).
    bool KeepReorderTop(const GameState&, const std::vector<Card>&) const override;
    // Situational "what do I need THIS turn" ranking (SituationalCardRank): drives EI / Ponder / Preordain
    // card selection deterministically. ScryKeepOnTop above is re-expressed as a threshold on this
    // rank, so the keep/bottom gate and the ordering share one source of truth.
    int  SituationalCardRank(const GameState&, const Card&) const override;
    // CastOrderRank -- the USER's FULL (total) cast order (settled 2026-10-14; first reviewed 2026-08-26),
    // behind MTG_HINATA_ORDER_FULL. OFF => the GENERIC card-parameter tiering below.
    //
    // Why this deck needed one. The generic tiering puts SEVEN live cards on rank 20 -- every
    // cantrip, the tutor and all three payoffs -- and ties are what make breakpoint condemnation
    // inert (a tie cannot be a decline). Hinata does not even opt into CondemnsConsideredAtBreakpoint,
    // correctly: TurnSolver's order-aware rule notes soundness "is CONDITIONAL on the deck's cast
    // order encoding draws-before-deploys", which the generic order does not establish here.
    //
    // "Cast a mana RITUAL (Reality Spasm / Irencrag Feat) before the payoff so its float funds the
    // same-turn Crackle" -- Hinata (creature, 10) -> ritual (15) -> Crackle (20) -- is the GENERIC
    // card-parameter tiering, shared with every ritual deck, and the full order preserves it.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    // The RANGE half of the order (MTG_HINATA_RANGE; see the .cpp for the per-tier table and
    // DecisionProvider::CastOrderRankLatest for the contract). Evidence: the 5 deleted-line games
    // of 2026-08-30 -- this deck's win turns interleave the engine and find tiers across
    // breakpoint draws, so a nominal-rank condemnation falsely reads them as declined.
    int  CastOrderRankLatest(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // The LAND DROP as slot 0 (USER 2026-08-28: "Land should be placed at the start"; "If we find a
    // better land with cantrips we can play that. Otherwise we can play whatever we have in hand to
    // start."). See DecisionProvider::LandDropCastOrderRank for the two conditions and the check.
    int  LandDropCastOrderRank() const override;
    // Archetype gates relocated out of the solver (audit B1/B2): the untap-ritual cast variant and
    // Soulfire's own-target branch only earn their keep with Hinata's discount online.
    bool ShouldEmitUntapRitual(const GameState&) const override;
    std::vector<LiteralManaTapPins> UntapRitualTapChoices(const GameState&,
        const std::vector<LiteralManaTapSource>&) const override;
    bool BranchSoulfireOwnTargets(const GameState&) const override;
    // Hold mana dorks back from combat: a 0-power, no-trigger creature (Ornithopter of Paradise)
    // deals nothing when it swings and only taps itself -- forfeiting the mana that the (now
    // second-main) Crackle wants. In a goldfish there are no blockers and Hinata has no Exalted, so
    // such a dork has ZERO reason to attack. Keep it untapped to fund the post-combat payoff.
    bool ShouldAttackWith(const GameState&, const Permanent&) const override;
    // Hold a LONE Crackle with Power as a combo piece (XCandidates): casting a single
    // non-lethal Crackle for chip damage throws away the Reality-Spasm -> big-Crackle lethal the
    // shallow search cannot see past its horizon (the combo pays off several turns later). Default:
    // HOLD the lone Crackle unless casting it wins THIS turn (5X + optimistic attack >= opp life) or
    // a second copy is already in hand. Off-switch MTG_NO_HINATA_HOLD_CRACKLE. Deterministic on the
    // GameState, so lockstep across the search enumeration, the rollout, and the executor.
    // MTG_HINATA_HOLD_LETHAL_BURN (default ON): the "wins THIS turn" half moves to the subset walks
    // (HoldCastUnlessLethal), which count every co-cast's damage on a payable subset; XCandidates then
    // offers the X and the walks drop every non-winning subset that casts the held Crackle.
    std::vector<int> XCandidates(const GameState&, const CardDefinition&, int) const override;
    bool HoldCastUnlessLethal(const GameState&, const CardDefinition&) const override;
    // Magma Opus scaled-cast (face-damage) variants (ScaledCastVariants): the deck-specific cost model. More
    // face damage = fewer distinct spread/tap targets = less Hinata discount = more mana. ADOPTED
    // default-ON (2026-07-21); MTG_LEGACY_MAGMA -> {} -> byte-identical over-count path. See the .cpp.
    std::vector<ScaledCastVariant>
    ScaledCastVariants(const GameState&, const CardDefinition&) const override;
    // Main-phase doctrine (USER, 2026-08-14, verbatim): "everything in Hinata is second main.
    // The reason is because there is literally no attacking creature beyond Hinata herself and
    // she never gets haste or is pumped. So, by my rule everything should be cast second main
    // including all draw." NOT special-cased here (USER: "I would rather not have to specify a
    // special rule for decks like Hinata"): the collapse is DERIVED --
    // GoldFishRunner::DeckFeedsCombat finds no attack-feeding card in this deck, and with
    // GameState::deck_feeds_combat false the base classifier sends draws, card-flow riders and
    // every doubt-class custom to Main2 by itself (verified digest-identical to the explicit
    // total override it replaced). Corollary, also per the USER: "if we are considering main 1
    // for Hinata, there is a bug" -- a game measuring worse under the filter is an ENGINE
    // defect in the post-combat path (see main-phase-classification.md round 2).
    // TUTOR BREADTH: Gamble's axis searches every name TutorCandidates above returns (the tutor width,
    // and with it the base 6 this deck rode, was deleted 2026-11-22 -- USER: "It should just search
    // all options unless the heuristic says otherwise and the heuristic should have full control of
    // how many it returns."). History: w2 vs w6 was a held-out wash (+0.0009), and both seed sets
    // measured w12 as this deck's worst arm; the full list measured +44 turns / 1900 games against
    // w6, so the narrowing lives in TutorCandidates' need-line merit rule, never in a count.

    // THE USER'S HINATA KAROO RULE (MTG_HINATA_BOUNCE_RULE; USER 2026-10-08): "In the Hinata case, I
    // would say you are probably pretty happy to remove any come-into-play-untapped land, but starting
    // with the ones that produce fewer colours and that you have more of. So if you have 2 islands 1
    // mountain and 1 forbidden orchard, an island would go first." + "I meant 1 island and 1 mountain,
    // the mountain would go." Among the returnable lands that RE-ENTER UNTAPPED (tapped, or untapped
    // and floatable -- its mana floats on the return), never an enchanted one: FEWEST colours, then
    // MOST copies on our battlefield, then the colour the deck's spells need LESS (pip counts from the
    // deck; Mountain before Island on this list), then the base order. None qualifies -> the base rule.
    bool BounceUserRuleActive() const override;
    int BounceUserRulePick(const GameState& s, int controller, const std::vector<int>& legal,
                           const std::vector<int>& order, int* qualifying_names = nullptr) const override;
};

// Dragonstorm (mono-red ritual-storm combo): a {8}{R} Storm sorcery puts min(storm+1, Dragons
// left) Dragons onto the battlefield, each firing its ETB (Scourge ping / Lathliss token) and, with
// a haste-Dragon out, swinging the same turn. The headline override is the tutor-to-battlefield put
// ORDER + SELECTION heuristic (Lathliss-first / Scourge-second, haste-Dragon reserved for the alpha
// strike); the engine keeps the put + reshuffle mechanism and MTG_UNPRUNED(tutor) reverts to the
// full library-order enumeration. The search opt-ins, the go-off lethal model and the USER's
// cleanup-discard buckets are listed below; everything else is inherited from Generic.
class DragonstormProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. This deck kills by a storm combo, so the bound is over ritual mana and copy count, not attackers" }; }
    // NOTE (2026-08-23): this deck used to OPT OUT of the horizon-honest no-win tie-break
    // (GradesNoWinLeaf) on the strength of s5005 gi227 -- "truncates a 13-spell turn-6 chain, turn-8
    // win -> LOSS, survives 20x budget". Re-tested against both adoption gates, that game supports
    // neither claim: at this deck's PLAY setting (d5/20) both arms win T7, so it does not regress at
    // the configuration we ship, and at d3 it recovers fully at 100x budget (LOSS, LOSS, T6, T6, T6
    // as budget goes 10 -> 100 -> 1,000 -> 100,000) -- recoverable, not a valuation error. "20x" was
    // simply not unlimited. Measured overall at play settings the tie-break is ~inert here and mildly
    // positive: -10 turns over 100,000 paired games, 0.029% binding. The opt-out was removed.
    // See docs/design/horizon-honest-leaf.md.

    const char* Name() const override { return "Dragonstorm"; }
    // Storage activation amount: ALL counters (USER 2026-12-04, VERBATIM): "In Dragonstorm you would just bring out all
    // of it assuming that you either win or need a lot of mana." and "I'm particularly thinking about apex of power for
    // dragonstorm. I guess we could hold it if we are just casting dragonstorm itself, though in that case I would
    // probably just hold back a ritual instead. Actually I guess you wouldn't for the storm, so that is a consideration,
    // but just using all of the storage mana is fine for dragonstorm. The spell almost always wins and apex always uses
    // a lot of extra mana."
    StorageAmount StorageActivationAmount(const GameState&) const override { return StorageAmount::All; }
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): its Lathliss-first / Scourge-second put order (TutorToBattlefieldPutOrder) is this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::TutorToBattlefieldPut; }
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    std::vector<std::string>
    TutorToBattlefieldPutOrder(const GameState&, int, const CardParams&, int) const override;

    // THE USER'S CAST ORDER (MTG_DRAGONSTORM_USER_ORDER, default ON; =0 -> the GENERIC card-parameter
    // tiers -- rituals 15, Ruby Medallion 16, Irencrag 18, payoff 20, creatures 10 -- byte-identical).
    // USER 2026-10-10: "We should do things in the order I said, once they become available, so after
    // the breakpoint the cast order should follow my order." The order (docs/design/dragonstorm-search-
    // pruning.md "Canonical go-off cast order", dragonstorm-cast-order-search.md, gi22-durdle-and-
    // irencrag-apex.md, and the 2026-10-10 Medallion ruling):
    //   Ruby Medallion -- as EARLY as it can be paid while the whole line still pays (USER: "It should
    //     be cast as early as possible while still maintaining the line. It has to be cast later if
    //     cost does not allow it to be earlier."), never after Irencrag;
    //   Rite of Flame < Pyretic Ritual < Desperate Ritual (no splice) < Seething Song < Desperate
    //     Ritual (spliced);
    //   Apex of Power -- an ENABLER: after the rituals, BEFORE Irencrag (Irencrag -> Apex is the trap);
    //   a hard-cast Dragon -- the fallback closer: after the enablers, before Irencrag when Dragonstorm
    //     closes, the spell after Irencrag when it does not;
    //   Irencrag Feat -- second-to-last, before the closer;  Dragonstorm -- last.
    // The rank carries what a per-card scalar can; CastOrderActionRank moves a SPLICED Desperate after
    // Seething; ArrangeCastOrder places the Medallion at its earliest payable slot, keeps the splice
    // legal (a revealed copy must still be in hand) and puts Irencrag before a lone Dragon closer;
    // ExactOrderWalk makes the payable-order fallback judge with the same exact walk.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    int  CastOrderActionRank(const GameState&, const Action&, int rank) const override;
    void ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    bool ExactOrderWalk() const override;
    // The searched orderings follow the same order: the canonical arranged order (Medallion at its
    // earliest payable slot) plus the USER's splice fallback (rule 5: "individual-before is the
    // fallback. Needs search.") -- in place of the engine's generator (DragonstormCastOrderings in
    // TurnSolver.cpp), which tried every Medallion slot earliest-first and kept a raw identity order,
    // so an unpayable Medallion-first slot won any score tie.
    bool CastOrderingCandidates(const GameState&, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
    // ...and every distinct order of the set's hard-cast Dragons on each of those bases (the USER's order
    // does not rank one Dragon against another; MTG_DRAGONSTORM_DRAGON_ORDER, default ON).
    void AddDragonOrders(const GameState&, const std::vector<Action>& reorder,
                         std::vector<std::vector<int>>& out) const;
    // After Irencrag resolves, only the CLOSER takes the one remaining slot -- Dragonstorm, or a Dragon
    // (USER: Irencrag second-to-last, only before Dragonstorm; Irencrag -> Dragon a kept low-value
    // line; never Irencrag -> Apex; the Medallion never after Irencrag). With the cap spent, nothing.
    bool CastUnderCastCap(const GameState&, const CardDefinition&) const override;
    // A subset whose Apex can only be paid after Irencrag (the trap), or whose splice only by revealing
    // a copy already cast, is not a line in the USER's order.
    bool OrderedSubsetRealisable(const GameState&, const std::vector<Action>& cands,
                                 const std::vector<int>& sel) const override;
    // The lever (heurarm slot DRAGONSTORM_USER_ORDER).
    static bool UserOrderOn();
    // After an Apex of Power breakpoint, the interrupted list's remaining casts are ordered TOGETHER with
    // the continuation (MTG_DRAGONSTORM_BP_LEFTOVERS) -- USER: "after the breakpoint the cast order should
    // follow my order"; a leftover Dragon or Irencrag no longer lands after the continuation's Dragonstorm.
    bool MergesBreakpointLeftovers(const CardDefinition& site) const override;
    //
    // OrderOpaqueCastsByRank: that order also governs an ORDER-OPAQUE set (MTG_DRAGONSTORM_ORDER_OPAQUE,
    // default ON). Apex of Power is a re-solve breakpoint card, so without the opt-in a plan holding
    // it was cast in RAW plan (= hand) order and Apex could precede the rituals that pay for it
    // (dragonstorm_smoke_d0_s1001 gi533, docs/design/executor-ritual-payable-order.md).
    bool OrderOpaqueCastsByRank() const override;

    // Opt in to the acceleration-prefix collapse (UseAccelPrefixCollapse): the go-off hand's ritual
    // accelerants are enumerated cheapest-first prefix-only rather than powerset. HEURISTIC,
    // MTG_UNPRUNED(AccelPrefix)- openable. See docs/design/dragonstorm-search-pruning.md (Step 2).
    bool UseAccelPrefixCollapse() const override { return true; }

    // Opt in to the Desperate Ritual splice-count collapse (UseSpliceCollapse): emit only the bare +
    // max-chain splice families per copy and keep prefix selections, taming the splice-count powerset that
    // dominates the go-off rollout after the accel/Lotus prefix collapses. HEURISTIC,
    // MTG_UNPRUNED(SpliceCollapse)-openable. See docs/design/dragonstorm-search-pruning.md.
    bool UseSpliceCollapse() const override { return true; }

    // Opt in to the cast-ORDERING search (WantsCastOrderingSearch): let the search FIND the best cast order
    // for a combo turn instead of the fixed CastOrderRank bucket. The fixed order is needed for
    // search/executor lockstep + human play, but it reorders ~12 combos into worse lines AND leaves broad
    // value on the table; searching the order recovers it (regression d3 5.56->4.95, d5 5.36->4.82). See
    // docs/design/dragonstorm-cast-order-search.md.
    bool WantsCastOrderingSearch() const override { return true; }

    // Payoff-prune (PrunesAcceleratorWithoutPayoff): allow plans that cast a Dragon / Dragonstorm / Apex;
    // prune the other one-turn ritual-accelerant lines (their float has no same-turn sink here). Default ON
    // for Dragonstorm; the callsites gate it with !DecisionUnpruned(UnprunedGate::PayoffPrune), so the
    // standing MTG_UNPRUNED / MTG_UNPRUNE=payoffprune audit reverts to the full (unpruned) branch set.
    // Measured (train+held-out): ~-0.055 turns, -42% rollout calls. See
    // docs/design/dragonstorm-payoff-prune.md.
    bool PrunesAcceleratorWithoutPayoff() const override { return true; }
    // CastCheapestFirstWithinTier: NOT overridden -- cheapest-first among same-tier accelerants is now
    // the ROOT default (DecisionProvider::CastCheapestFirstWithinTier), shared with every ritual deck.

    // Cleanup discard: NO spare-copy rule for this deck, ever. Recorded because it was MEASURED,
    // not assumed: the 2026-08-06 adoption gate ran dragonstorm with a shed-duplicates-first band
    // and got 11/12 overnight cells worse (+0.063 net, 0 better) -- a storm deck consumes ritual
    // copies CUMULATIVELY (storm count + float), so a "spare" Rite of Flame is next turn's mana
    // and storm. The discard-analysis labels agree (band 85.8% optimal vs the base MV rule's 99%
    // over 401 decisions). See docs/design/per-deck-discard-analysis-phase.md.
    // (The USER's 2026-10-09 bucket design below keeps that: every ritual copy is kept, unlimited.)
    //
    // Cleanup discard: the USER-settled bucket policy (2026-10-09,
    // docs/design/dragonstorm-discard-policy-proposal.md "Dragonstorm: SETTLED") -- fast mana over
    // Apex and Dragons, exactly ONE of {Dragonstorm, Apex} hard-protected (Dragonstorm if held), one
    // cheap Dragon only when mana is very limited or no payoff is held. MTG_DRAGONSTORM_BUCKET_DISCARD=0
    // restores GenericProvider's max-MV fallback AND the profile's last-copy-of-EACH protection.
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // The protection half of that design: required_pieces [Apex of Power, Dragonstorm] protect the last
    // hand copy of EACH; the USER wants one OR the other ("We only must keep one or the other,
    // prioritizing dragonstorm"), so Apex's protection is waived while a Dragonstorm is in hand.
    bool CleanupDiscardProtectionWaived(const GameState&, const Card&) const override;
    // NOT prefix-stable while the buckets are on (a shed Rite of Flame raises the surviving Rite's
    // graveyard credit), so a multi-card cleanup is re-ranked per shed; true when =0 (generic).
    bool CleanupDiscardShedStable() const override;

    // Float-colour collapse (Hook: ImpulseFloatColorRedOnly / RestrictSacColorsToHasteAndRed). Apex of
    // Power floats RED only; Lotus Bloom floats RED unless a HASTE Dragon (Karrthus {4}{B}{R}{G} /
    // Kolaghan {4}{B}{R}) is castable this turn (in hand or Apex-staged). Collapses the per-colour
    // Lotus/Apex cast fan-out (the top branch-stats driver, ~590k plans/node) to ~1 on most turns.
    // HEURISTIC -- validated on avg-win-turn, not byte-identical. See docs/design + the branch-stats capture.
    bool ImpulseFloatColorRedOnly()       const override { return true; }
    bool RestrictSacColorsToHasteAndRed() const override { return true; }

    // Go-off lethal model (HasExtraLethalModel / ExtraLethalDamage). The Dragonstorm storm go-off (rituals ->
    // Dragonstorm -> N Dragons -> Scourge ETB pings) IS this turn's lethal, but Dragonstorm the spell has
    // direct_damage 0 and its dragons resolve later, so the engine's generic win-check (attack + direct)
    // never sees it. Without this the greedy/rollout `wins` check misses every go-off, so each leaf casts
    // Dragonstorm late by board-dev and the search can't tell a T3 kill from a T5 durdle (flat win-turn
    // signal). This projects the storm-put Dragons' ETB burst so `wins` fires for real go-offs; execution
    // stays the arbiter (an over-projection only STEERS the pick, never fabricates a win). See
    // docs/design/dragonstorm-goff-lethal-recognition.md.
    bool HasExtraLethalModel() const override;   // default ON; off-switch MTG_NO_DRAGONSTORM_GOFF
    int  ExtraLethalDamage(const GameState&,
                           const std::vector<const CardDefinition*>&) const override;
};

// Goblins (aggro tribal: Krenko / Skirk / Siege-Gang / Warchief / Lackey / Aether Vial). The one
// override defers the creature-sac VALUE outlets (and haste-gates Skirk's sac-for-mana) out of the
// pre-combat cast-subset enumeration -- the wide-board branch explosion that dominates the deep
// rollout. Inherits Generic for everything else. Off-switch MTG_NO_GOBLIN_SAC_2ND (default ON).
class GoblinsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Goblins"; }
    bool DeferSacOutletPreCombat(const GameState&, const Permanent&, bool) const override;
    // Goblin Matron tutors for "a Goblin card" out of ~16 distinct Goblin names. The axis searches
    // EVERY name TutorCandidates returns (the tutor width was deleted 2026-11-22; this deck shipped 6,
    // and before that 4, 12 and 9 -- see docs/design/searched-action-subdecisions.md and
    // docs/design/goblins-enabler-worse-games.md for the width history). TutorCandidates still RANKS
    // (value x deploy-discount), which orders the base pick and the variants; a narrowing, if this
    // deck needs one, belongs in that rule on the targets' merits, never in a count.
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // WITHDRAWN, and left here only as the hook's one implementation: "turns 1-2, play a Mountain if
    // one is in hand, without branching over the alternatives". Reachable ONLY under
    // MTG_FORCED_EARLY_LAND=1 (default off) -- see TurnSolver's s_forced_early_land.
    //
    // The argument still looks sound (on turns 1-2 both singleton utility lands are dominated by a
    // Mountain: Cavern of Souls is colored_creature_only so it cannot pay Lightning Bolt, and Three
    // Tree City's scaled mode is unreachable before turn 3), and the hook correctly returns "" when
    // the hand holds no Mountain, so it never removes an option a Mountain does not dominate.
    //
    // What did NOT hold was the measurement. The claimed "-3.72% rollout calls at identical win
    // turn" came from seed bases 9001-9006, which OVERLAP: the per-game seed is base+gi, so 6 bases
    // x 1000 games share 999 of every 1000 games. On disjoint bases the prune is +1.87% rollout
    // calls -- WORSE, not better, because the branch units it saves on turns 1-2 move to turn 3,
    // where the cast-subset multiplier is larger. See
    // docs/design/searched-design-audit-blind-spots.md ("Method trap: overlapping seed bases").
    std::string ForcedEarlyLandName(const GameState& s, int controller) const override;
    // Opt in to the board-lethal search short-circuit (win-turn-invariant; see UseLethalShortCircuit). Kept
    // Goblins-only so the other suite decks' play digests stay byte-identical -- Goblins re-accepts its GT
    // for the sac-deferral heuristic anyway, so absorbing this cut's play-digest change costs nothing extra.
    bool UseLethalShortCircuit() const override { return true; }
    // (A per-turn enumeration breadth cap was evaluated here and REJECTED: even a gentle top-6 cap skewed
    // the rollout win-turn (+0.0025 at cap6, +0.085 at cap4), which would corrupt the depth-matrix's
    // heuristic-arm reference. Goblin card value is too deep for a static SituationalCardRank. See
    // analysis-goblins.md. Goblins therefore inherit GenericProvider's EnumGroupCap (12; never fires here).)
    // Mogg War Marshal echo keep-exception: pay to keep the body (instead of the default decline) when the
    // live attacker is needed -- it is lethal THIS turn (the death token would be summoning-sick) or there
    // is no other castable spell ("no gas"), so the banked mana buys nothing. Off-switch MTG_NO_GOBLIN_ECHO.
    bool PayEchoToKeep(const GameState&, const Permanent&) const override;
    // The USER-settled cleanup-discard buckets (2026-10-09; docs/design/goblins-discard-policy-
    // proposal.md, "Goblins: SETTLED"): MANA 3 sources net of board (flat) / ENGINES 1 (Lackey >
    // Warchief > Skirk; Aether Vial only at the end of turn 1) / MULTIPLIERS capped by crowd 0/1/2 /
    // CREATURES by EV = P(play) x value, with Muxus's one-in-hand and no-route rules. Every hand card
    // named. MTG_GOBLIN_BUCKET_DISCARD (default ON; =0 -> GenericProvider's max-MV ranking).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;   // false while the bucket rule is on (re-rank per shed)
    // (A Goblin Matron tutor-target exclusion list was evaluated + REJECTED. The +0.0025 rollout regression
    // was NOT a clairvoyance artifact -- per-game diff (2026-07-31) showed the two slower games were the
    // "lone Lackey" exclusion misfiring: with a bomb IN HAND (Muxus/Krenko/Warchief), fetching Lackey to
    // cheat it into play via combat is the genuinely fast line and needs no future knowledge. Lackey's value
    // depends on what's in hand to cheat -- exactly the depth a static list lacks -- so Goblins inherit
    // GenericProvider's full-candidate TutorCandidates. See analysis-goblins.md.)
};

// Creature Giving (gift-the-opponent drain: Suture Priest / Massacre Wurm / Defense of the
// Heart / Forbidden Orchard). One override, USER-DIRECTED (2026-08-06, "0 exceptions -- these
// live in the provider"): the deck's LAND tutors (Sylvan Scrying to-hand, Crop Rotation
// to-battlefield) always fetch Forbidden Orchard while a copy remains in the library -- the
// Orchard's per-turn Spirit gift is the drain engine's fuel and the Defense of the Heart
// trigger enabler, so it strictly dominates the fixing any other land offers. A single
// candidate means the tutor emits ONE cast variant (no search axis); MTG_UNPRUNED remains
// the standing full-list A/B lever. With no Orchard left the full Generic list returns
// (search picks). Non-land tutors (Enlightened Tutor) are untouched. Inherits Generic for
// everything else, including the root SacTutorPutList burst scorer.
class CreatureGivingProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "CreatureGiving"; }
    int BankManaTapEval(const GameState&, const Permanent&, const CardDefinition*, bool) const override;
    bool RestrictsCollectedActions() const override { return true; }
    bool CollectedActionAllowed(const GameState&, const Action&, bool) const override;
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // The USER's cleanup-discard buckets (2026-10-09, docs/design/creature-giving-discard-policy-
    // proposal.md "Creature Giving: SETTLED"): MANA 5 sources / Suture Priest / Birds / Defense /
    // land tutor / fuel, Wardens shed before spare lands. MTG_CG_BUCKET_DISCARD (default ON; =0 ->
    // the Defense-of-the-Heart-last patch that shipped 2026-08-06, so the A/B has three arms).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // The bucket arm is not prefix-stable (a shed can move the colour cover / land liveness / fuel
    // distance), so a multi-card cleanup is re-ranked per shed; =0 keeps the default true.
    bool CleanupDiscardShedStable() const override;

    // EOT dominance: the two axes this deck inverts relative to the generic table (USER,
    // 2026-08-14 -- the archetype declares what is deck-dependent; see DecisionProvider.h).
    //
    // The opponent's board is this deck's RESOURCE, not a threat: the drain watchers (Suture
    // Priest / the Wardens) bill per enemy body entering and dying, and Defense of the Heart's
    // intervening-if wants the opponent at three or more creatures. Vs the passive goldfish
    // opponent (never attacks, never blocks) an extra enemy creature has no downside at all, so
    // MORE dominates.
    DomDir DominanceOpponentBoard() const override { return DomDir::MoreDominates; }

    // Varchild's War-Riders' cumulative-upkeep age counters are generically a COST -- one more
    // upkeep payment per counter -- which is why the default table fails them closed. Here the
    // payment IS the payoff: PerformUpkeepCumulativeGifts gifts `age_counters` Survivors to the
    // opponent every upkeep and nothing is ever sacrificed for it, so a higher age is strictly
    // more fuel every turn from now on.
    DomDir DominanceAxisDirection(DomAxis a) const override
    {
        if (a == DomAxis::AgeCounters) { return DomDir::MoreDominates; }
        return GenericProvider::DominanceAxisDirection(a);
    }

    // The USER-reviewed 2026-08-19 order is default ON under MTG_CG_ORDER.
    // MTG_CG_CROP_ORDER trials Q88-Q90 separately: Scrying before Crop,
    // watchers before Crop when payable, and Crop in the ranked sequence.
    // The existing put-permanent site-10 breakpoint re-solves after Crop
    // fetches a land, so that land may fund a later cast this main.
    int CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool SacLandCastsInOrder() const override;
    // "Sylvan Scrying is the one card that can go before the Land drop" (USER, 2026-08-19):
    // defer the d0 drop when a hand-land tutor is payable from the mana already on board, so
    // the fetched Orchard can be the drop. Gated with MTG_CG_ORDER.
    bool LandDropAfterHandLandTutor(const GameState&, int) const override;
    // Forbidden Orchard ahead of a fetchland in the greedy land ranker (OrchardBeforeFetchIndex).
    int GreedyLandFirst(const GameState& s, int controller) const override;

    // THE SEARCHED DEFENSE OF THE HEART MENU's folds (MTG_DOTH_AXIS / MTG_DOTH_FOLDS), proven card by card for
    // THIS pool against the passive goldfish opponent (docs/design/searched-doth-put.md, "The folds"). A
    // creature outside the proven pool gets no fold at all, so adding a creature to the list can only widen
    // the menu, never make a line unfindable.
    //   COMMUTE: of the pool, only Hunted Phantasm (ETB: the opponent makes five 1/1s) and Massacre Wurm (ETB:
    //     -2/-2 sweep) fire an own enter trigger; the other puts' entries fire only our lifegain watchers, which
    //     neither ETB touches -- so two puts commute unless BOTH are those two.
    //   FREE-GAIN: Suture Priest, Soul Warden, Essence Warden, Birds of Paradise, Varchild's War-Riders -- no
    //     enter trigger and nothing on the battlefield that can cost us vs the goldfish, so on the stable shuffle
    //     the put weakly dominates leaving the copy in the library (the mimic argument in the doc).
    bool CanRespondToSacTutor(const GameState&, const GameState::UpkeepSacTutorTrigger&) const override;
    std::vector<int> SacTutorResponseTaps(const GameState&,
        const GameState::UpkeepSacTutorTrigger&, bool,
        const std::vector<std::string>&) const override;
    bool SacTutorPutsCommute(const CardDefinition& a, const CardDefinition& b) const override;
    bool SacTutorFreeGainPut(const CardDefinition& d) const override;
};

// FiveColour (5-colour domain/goodstuff): eleven fetchlands feeding six shocks, two triomes and
// three basics, with two dynamic domain sources (Faeburrow Elder / Bloom Tender) and Deathrite's
// any-colour tap. Its ONLY archetype-specific decision is which land a fetch pulls, and the
// generic "return every legal target" default is wrong for it in both directions: it branches the
// search over up to eight targets on a deck that is already the most expensive in the suite, and
// it applies no colour reasoning at all.
//
// Before this provider existed the deck rode AntiLifegainProvider by accident -- `fetch_land_types`
// alone sets the `anti` signature in SelectDecisionProvider, and FiveColour carries no other
// archetype marker -- so its fetches were ranked by tiebreaks tuned to a 4-colour anti-lifegain
// shell (which needs black exactly once and white twice). Third deck to hit that trap after
// Goblins and Creature Giving. See docs/design/fivecolour-search-cost.md section 6.
//
// The fetch policy is USER-DIRECTED (2026-08-07): "prioritize getting the colours to cast early
// acceleration or other spells while aiming to have all 5 colours spread out over different
// sources; once we have this, aim to be able to generate 2 of each colour." Encoded as a strict
// lexicographic key in FetchCandidates -- coverage first (weighted by what the hand actually wants
// to cast, accelerants first), then redundancy toward two sources per colour.
class FiveColourProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "FiveColour"; }
    // A second Jared stays over the spent one (the playout / d0 answer; the search branches on it). MTG_FIVECOLOUR_LEGEND_KEEP.
    int LegendKeepIndex(const GameState&, int, const std::vector<int>&) const override;
    bool RestrictsCollectedActions() const override { return true; }
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    std::vector<std::string> FetchCandidates(const GameState&, int, const CardParams&) const override;
    bool ConsiderFetchHold(const GameState&, const CardDefinition&) const override { return false; }
    // Fetch search breadth: TOP ENTRY ONLY, this deck's reviewed policy (USER 2026-08-21, "I meant for our
    // heuristic to be used with just the top entry"). It was the base-class default until 2026-11-14, when the
    // USER made the default every target; explicit since then (byte-identical). Evidence that top-1 is right
    // here: the wide fan's
    // coupled-metric edge (+0.034 held-out 8/8 keys) was proven 100% CLAIRVOYANCE by the
    // MTG_SHUFFLE_SALT_SEARCH decouple ensemble (salts 1-4, 2,400 games: uncap 5.0558 WORST in
    // every salt vs top-1 5.0317) -- the extra targets only "won" by pre-seeing the deterministic
    // post-fetch shuffle. See docs/design/fivecolour-gen-leaf-cost-wallclock.md RESOLUTION.
    // MTG_FIVECOLOUR_TRIOME_BESIDE (DEFAULT OFF, USER "give it a try" 2026-11-17): when an enters-tapped land (Zagoth
    // Triome, Jetmir's Garden) wins the top slot, the best UNTAPPED pick is searched beside it (width 2) -- the
    // "subsequent step" case RULE 6 cannot see (it reads the current hand only). Off: top-1, byte-identical.
    std::vector<std::string> FetchSearchCandidates(const GameState&, int, const CardParams&,
                                                   const std::vector<std::string>& ranked) const override;
    // The land drop's width: a cap of 2 under MTG_FIVECOLOUR_TRIOME_BESIDE (the list already carries the pick
    // width: 1, or 2 beside a tapped top pick); 1 (the base default) otherwise.
    int OnPlayFetchWidth(const GameState& s, const CardDefinition& fetch) const override;
    // The battlefield fetchland's pick list ranked by THIS provider's FetchCandidates, narrowed to its
    // FetchSearchCandidates (top-1: an existing provider prune, pending USER review), so its activation and its
    // on-play land drop read ONE list (USER 2026-11-14). The order reads hand / board / library order, so the
    // pick-list memo is declined (LandSearchPickOrderKey = false). DecisionProviders.cpp, after GenericProvider.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    void ModalSplitCandidates(const GameState&, const CardDefinition&,
                              std::vector<int>&) const override;
    // Hold a live UTILITY mana dork (Deathrite Shaman / Bloom Tender / Birds) out of combat when
    // its tap is worth more than its chip damage -- see the .cpp note. Vigilant sources (Faeburrow
    // Elder) still always attack: attacking never costs them their tap.
    bool ShouldAttackWith(const GameState& s, const Permanent& attacker) const override;
    // Main-phase doctrine (USER design 2026-08-14): the Tier-3 customs the base template rules
    // keep pre-combat by doubt but that provably cannot feed this turn's attack -- Unite the
    // Coalition (the USER's named example: vigilant Faeburrow attacks, THEN Unite spends its
    // mana), Nicol Bolas (face-damage walker; loyalty is a separate un-filtered action and fires
    // once per turn from either main), Mana Cannons (cast-trigger damage, timing-neutral), Oko
    // (a cast-turn Oko can never produce an attacker: +2 makes a sick-irrelevant Food, +1 needs
    // a Food that does not exist yet). NOT active until ClassifiesMainPhases()/MTG_PHASE_CLASSIFY.
    std::optional<MainPhase> MainPhaseOverride(const GameState& s,
                                               const CardDefinition& def) const override;
    // MTG_5C_ORDER (USER-reviewed Five Colour cast order, 2026-08-19 prototype): Cannons before
    // every multicolored cast, Cornucopia/Greaves/Unite next, mana creatures EARLY iff Greaves
    // is live (battlefield or hand -- one copy in deck, so hand ~= plan) with the scaling dorks
    // (Bloom/Faeburrow) additionally gated on all five colors already on the field, LATE
    // otherwise (the late slot self-corrects: the 5-color bodies resolve before it). Bodies:
    // CHEAPEST FIRST (rank 10 + mv -- USER: cheap colorful bodies widen the domain the scaling
    // dorks read); the middle order is otherwise not load-bearing and adds no search cost.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // The scaling dork's two USER-ruled positions in preference order (ideal
    // completer-adjacent slot, then the front) -- the funding ladder walks between them on
    // payability, exactly the Gold Rush machinery. Non-empty only in the Greaves-live
    // below-5-colors situation.
    std::vector<int> CastOrderFallbackRanks(const GameState&, const CardDefinition&) const override;
    // MTG_5C_PHASE: per-deck opt-in to the pre-combat Main2 filter (this deck actually plays a
    // second main), activating the override above with the USER's 2026-08-19 phase rules.
    bool        ClassifiesMainPhases() const override;
    // MTG_5C_CONDEMN: the order-condemnation post-combat filter (base hook note) -- main 2
    // continues with main 1's condemnation list instead of re-litigating the whole hand.
    // Measurement lever, default OFF pending the per-deck A/B.
    bool        CondemnsPassedMainPhase() const override;
    // Nicol Bolas +3 is "destroy target NONCREATURE permanent" -- it REQUIRES a target, and with a
    // land-less opponent the only legal ones were ours. The shared passive opponent now has
    // three lands in every game, so its +3 can target one of those lands.
    // MTG_5C_BUCKET_DISCARD: USER-reviewed bucket cleanup-shed policy (2026-08-21) -- quota-first
    // keep set (colour coverage / land drops / acceleration / threat floor / Cannons / Greaves),
    // single-index return. See the .cpp comment for the full design + evidence.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // The bucket rule's whole shed ORDER; the hook above is that order narrowed to one candidate
    // for the searched fan.
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// Mirrorwing/Zada spell-copy swarm: overrides ONLY the trick-target narrowing (a 5f perf prune --
// the per-target variant group was the measured top branching driver on a swarm board). Every
// other decision resolves through GenericProvider exactly as before.
class MirrorwingProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Mirrorwing"; }
    void TrickTargetCandidates(const GameState&, const CardDefinition&,
                               std::vector<int>&) const override;
    // Gold Rush cast gate (USER doctrine 2026-08-12): magnetless GR is 2 mana for 1 Treasure --
    // never a this-turn mana play. Sensible only as (a) magnet fan-out, (b) a pump that could
    // matter for THIS turn's lethal, (c) ramp / mana-screw mitigation toward mana-constrained
    // gas in hand ("drop a Zada or Mirrorwing a turn or more earlier", incl. colour-fixing), or
    // (d) redundancy (>=2 GR in hand + a board: "no point holding back").
    // MTG_UNPRUNE=treasuretrickcast opens it for audit.
    bool TrickCastSensible(const GameState&, int, const CardDefinition&) const override;
    // (The copy-magnet ReserveCreatureHold and the bodies-are-multipliers SpendOneShotsFreely
    // overrides that used to live here were generalised into the DecisionProvider base on
    // 2026-09-02 -- both conditions are param-keyed and deck-agnostic, so any magnet deck now
    // gets them; byte-identical for this deck and inert for magnet-less ones.)
    // Exalted-aware attack declaration (shared with AntiLifegainProvider): hold back a 0-power,
    // no-trigger mana dork rather than swinging it next to the real attacker -- it deals nothing and
    // cancels Ignoble Hierarch's lone-attacker bonus. Became load-bearing when the whole-turn dork
    // reservation started leaving those dorks untapped. MTG_NO_EXALTED_ATTACK reverts.
    bool ShouldAttackWith(const GameState& s, const Permanent& attacker) const override;
    // Enumeration breadth: a post-fan-out hand holds 10-12 castable groups x ~5 trick-target
    // options each -- the full product is computationally infeasible (a single node measured a
    // 4 GiB digit store / billions of positions; see analysis-mirrorwing-dragon.md). The generic
    // cap of 12 groups never binds there; 8 keeps the worst node ~=400k positions. Same gated
    // breadth-policy shape as the base hook (MTG_UNPRUNED / MTG_NO_GROUP_CAP opens it).
    int EnumGroupCap() const override { return 8; }
    // Board-lethal short-circuit (USER 2026-08-16: "any line that produces that many treasures is
    // guaranteed to win on attack"; "you literally only need to attack with the magnet"). When the
    // CURRENT board's attack-all damage already kills, attacking wins now, so the cast-subset
    // odometer is skippable -- win-turn-invariant, so the suite's avg fingerprint cannot move, only
    // which equally-winning plan is recorded.
    //
    // This deck is the shape the cut exists for. Zada/Mirrorwing copy a trick once per creature, so
    // a Gold Rush chain leaves every creature at +2/+2 PER TREASURE: the measured go-off boards run
    // the opponent to -566, -303, -293 life -- 25x lethal -- and the enumerator is meanwhile facing
    // 63 fungible Treasures (a 3^63 group product) deciding which to crack for mana it cannot spend.
    // The pathology was never a game failing to convert (Treasures and the kill land on the SAME
    // turn); it is pure enumeration cost on a turn already won, which is exactly what this cut ends.
    bool UseLethalShortCircuit() const override { return true; }
    // Legend-rule keep with the user's Twinflame exception (Stage 6 directive, analysis ledger):
    // keep the hasty exile-at-end COPY over a summoning-sick original iff attacking with the copy
    // wins THIS turn and attacking without it does not. Decided by simulating combat both ways.
    int LegendKeepIndex(const GameState&, int,
                        const std::vector<int>&) const override;
    // Cleanup discard: the USER-AUTHORED keep policy (Stage 6 review, refined 2026-08-13) -- one
    // magnet enabler, >=4 weighted bodies (Instigator counts 2), mana for the kept enabler with a
    // >=2 red + >=2 green floor (untapped drop when next turn is the cast turn), then spells:
    // Gold Rush (EVERY copy -- GR outranks any other pump) / ONE Twinflame / Fists kept,
    // Anger > Expedite > Scale, different pumps over
    // copies. Board coverage nets each bucket. The FULL decision, heuristic, never searched.
    // MTG_MW_BUCKET_DISCARD=0 -> generic base ranking (A/B lever).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // Zada and Mirrorwing fill ONE role (the copy magnet): redundancy is counted across the pair
    // so the last-copy veto cannot protect both (the antilife enabler-group lesson).
    const std::vector<std::string>* InterchangeableRequiredGroup(const std::string&) const override;
    // Twinflame strive counts: only K=0 and the max affordable K (user, Stage-6 round 3: strive
    // is cast "for lethal on the highest power creature(s)" -- intermediate counts are
    // mana-coupling corners the lethal line never wants). Gated with the tricktarget family.
    bool StriveCountMaxOnly(const GameState&, const CardDefinition&) const override;
    // Go-off order (user round 3): magnets (5) before Twinflame (8) before the pump tricks --
    // the fan-out target must exist before the token doubler, the doubler before the pumps.
    // Consumed by the opaque apply path's enabler sort in both worlds. Under MTG_MW_ORDERED the
    // body camp gains Luxurious Libation (its token is one more copy target for everything after)
    // and LOSES Gold Rush, whose position becomes the funding ladder below.
    bool CastEnablerFirst(const GameState&, const std::string&) const override;
    // The FULL reviewed order (USER, 2026-08-18): magnets(5) -> creatures(10) -> Libation(11) ->
    // Twinflame(12) -> draws(14) -> Gold Rush(15, ladder) -> Fists(16) -> Draught(18). Gated on
    // MTG_MW_ORDERED; off -> the pre-review ranks (magnet 5 / doubler 12 / treasures 15).
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    // Cantrip promotion: measured a consistent win on THIS deck and a loss on Hinata, so it lives
    // here rather than at the root. Default off (MTG_MW_CANTRIP_ORDER) -- see the definition.
    // SUPERSEDED by the USER's reviewed order when MTG_MW_ORDERED is on: bodies (magnets,
    // creatures, Libation, Twinflame) come BEFORE the draws -- each body is one more copy of the
    // mass-draw itself -- so the draws-first promotion this hook awarded is the wrong shape.
    bool PromoteCantripsInCastOrder() const override;
    // MTG_MW_ORDERED: the whole reviewed order replaces search ownership of the trick order
    // (USER: "We need to order everything, not have search own the order in order to avoid high
    // expenses"). Default off -> byte-identical.
    bool OrderOpaqueCastsByRank() const override;
    // Gold Rush is the one order-searched card left, as a deterministic FALLBACK not a fan-out
    // (USER: "might need more searching unless we have a lot of mana up"): prefer after the draws
    // (15), walk to after-Twinflame (13), then after-magnets (6), only while the line cannot pay.
    std::vector<int> CastOrderFallbackRanks(const GameState&, const CardDefinition&) const override;
    // Review-artifact labels for the reviewed tiers (the generic table's names for 14/15/16/18
    // mean unrelated things).
    const char* CastOrderTierName(int rank) const override;
    // THE LAND DROP GOES FIRST (USER, 2026-08-27: "Land drop can go first in this deck. Because we
    // can always play a drawn land later (there is no cost to this). And no real advantage to
    // deferring as a clairvoyant."). Rank 0 -- before the magnets at 5, so it precedes every
    // breakpoint site this deck has. See DecisionProvider::LandDropCastOrderRank.
    int LandDropCastOrderRank() const override;
    // Luxurious Libation's {X} (user, 2026-08-17): search exactly X=0 and the X that MAXIMISES
    // ATTACKING BOARD POWER, spending mana dorks only where spending them actually raises that
    // total. The generic prune's single {max_affordable} is "tap every land AND every dork",
    // which wastes each tapped dork's attack and its own +X/+X -- measured, it lost 172 of 172
    // casts to X=0, so the card's late "close the game" role never fired. Other {X} cards keep
    // the generic prune; MTG_UNPRUNED opens the full range.
    std::vector<int> XCandidates(const GameState&, const CardDefinition&, int) const override;
};

// Equipment aggro (KittyEquipment). Detection keys on the equipment-deck gated params
// (attack_dig_attach_count, equip_combat_damage_charges, tap_put_from_hand_cost, ...) which no
// other deck carries; it must WIN OVER anti in the routing order because Stoneforge Mystic's
// tutor_to_hand sets the anti-lifegain signature on its own (the exact Goblin-Matron misroute
// class -- without this the deck ran under AntiLifegainProvider, whose discard/tutor heuristics
// hunt lifegain_to_loss enablers this deck does not play).
class EquipmentProvider : public DeckProvider
{
public:
    // Removal is never cast (USER 2026-10-04: Swords to Plowshares and Unexpectedly Absent "aren't
    // relevant for Goldfishing"). The opponent has no creatures that block or attack and no permanent
    // worth answering, so a removal cast only spends mana and a card. Dropped at the enumeration
    // choke point (CollectActions), so it is never searched -- the Snow / Skred shape.
    bool NeverCast(const CardDefinition& def) const override
    { return def.tmpl == CardTemplate::Removal; }
    // The land drop FIRST; in the trailing pass (after every cast) the other abilities, then the equip
    // / attach abilities, then Jitte's counter modes LAST (USER 2026-10-04: "land goes first and
    // equipment equip abilities go last", "Stoneforge mystic ability comes after the equipment",
    // "Jitte's ability ... needs to go after the other abilities"). Declaring the drop's slot also
    // arms the land half of condemnation. Gated with the order.
    int LandDropCastOrderRank() const override;
    int ActivationOrderRankFor(const GameState& s, const CardDefinition& d, int act_class) const override;

    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9755 at d3/b10 and 0.9804 at d5/b20, quality
    // 0 and 0 games of 800 in the two cells. this provider serves KittyEquipment alone ("no other deck carries the equipment gated params").
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    // CANONICAL-PREFIX FOLD ON THE SEARCH'S OWN SUBSET WALK (DecisionProvider::FoldSearchOdometerOptIn,
    // MTG_FOLD_SEARCH_ODO). ADOPTED 2026-10-10 on this deck.
    //
    // WHY HERE: the branching census over 64 captured slow keep rollouts showed the search fold site
    // being called 6,954,270,539 times with `from_odometer=0  with_tag=0  rejected=0` -- i.e. doing
    // nothing at all -- while the search walk scored 1,033,256,261 subsets, 26x the greedy walk's
    // 39,284,721. The fold was only ever opted into by Snow, so on this deck the single widest walk
    // in the census was unfolded.
    //
    // COST, measured on the TAIL rather than a median bench (the earlier 0.956x came from
    // MTG_KEEP_BENCH, which stride-samples the ordinary floor and so is blind to the ~1.5% of
    // rollouts holding ~72% of generation compute): 0.942x over 64 captured slow rollouts, and
    // 0.915x stacked with the equip price at its saturation point. The stack also has the BEST
    // worst-case of any arm measured (246.1 s vs 263.3 s base), which matters more than the
    // aggregate here because the worst rollout is what holds the generation pool's barrier.
    //
    // QUALITY on that sample: 0 of 64 win turns moved, aggregate label identical.
    //
    // SOUNDNESS -- the user's bar, checked at runtime rather than argued. This fold's failure mode is
    // deleting a line outright when the canonical twin is not enumerable (it cost
    // knights_regression_d0_s2002 gi497 a turn-4 kill). `MTG_FOLD_VERIFY` on this deck reports
    // `recoverable=11,424,464  UNRECOVERABLE=0` (search=11,379,949): every one of 11.4M rejected
    // selections had a legal, enumerable twin. See docs/design/search-recoverability-audit.md.
    //
    // NOT INERT -- the 36,000-game fleet screen has this deck at 0.997, so adoption MOVED PLAY (the
    // kittyv2 rows it was measured on were superseded by kittyv3 on 2026-10-14; kittyv3's GT carries it).
    // `MTG_FOLD_SEARCH_ODO=0` hard-disables it here, which is how the A/B control survives adoption.
    bool FoldSearchOdometerOptIn() const override { return true; }
    // THE EQUIP-CHAIN GO-OFF is emitted for this deck only (EquipRouteTrial). This deck is where
    // the engine lives -- Sram, Senior Edificer draws on an Equipment CAST, Puresteel Paladin draws
    // on an Equipment ETB and grants metalcraft equip {0} -- so a free Equipment is two cards and a
    // free attachment, and the chain is self-feeding. The gate is the provider rather than a card
    // check so the scan cost is zero on every other deck, exactly as ComboRouteEnabled does it.
    bool EquipRouteEnabled() const override { return true; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Equipment"; }
    // Haste-equip host width 2 (base default 1, the measured FiveColour trade-off): the gi=39
    // T5 kill needs "equip Greaves -> the Balan cast in this same subset", and the width-1
    // ranking's top host hides it. 100-game d3 A/B: width2 == MTG_EQUIP_ALL_HOSTS == unpruned
    // (5.02, sole diff gi=39 T6->T5), zero nonconv. MTG_EQUIP_HOST_WIDTH still overrides.
    int EquipHostWidth() const override { return 2; }
    // USER equip-consolidation doctrine (2026-08-14) -- see the base hook's comment for the full
    // policy (single consolidation host; ds-vs-Kemba searched; move rule; Greaves exemptions).
    bool ConsolidatesEquips() const override { return true; }
    // Breakpoint condemnation: don't re-offer, in the continuation, a cast this section already
    // considered and passed on. Safe HERE specifically -- this deck has exactly ONE breakpoint class
    // (the Puresteel equipment-ETB draw, site 6) and had zero before it existed, so the filter can
    // only ever touch a site-6 continuation; the global lever is measured harmful on decks whose
    // breakpoints are cantrip/staging chains (see the base hook). Worth 44-61% of site 6's search
    // cost for byte-identical play: held-out +32.9% -> +18.3% and train +217% -> +84% over baseline,
    // same -0.1533/-0.1200 delta and the same 24/18 games faster, 1/0 slower (1800-game sweep,
    // logs/kitty_shape). Inert until MTG_EQUIP_DRAW_BP arms the class at all.
    // >>> DROPPED 2026-08-25, and the reason is worth reading before re-proposing it. The opt-in
    // above was justified entirely by a COST saving (44-61% of site 6's search work for "byte-
    // identical play"). Both halves of that turn out to be artefacts of the d3 GATE CELLS it was
    // measured on; neither survives at the settings the deck actually plays at (d5/b20).
    //
    // Measured 2026-08-25 with the class armed on both sides -- which required MTG_KE_CONDEMN,
    // because the global MTG_BP_CLASSIFY only ORs the filter IN and cannot subtract it, so
    // "condemnation on vs off" had never been an askable question:
    //   * NOT play-neutral. All 20 job digests differ and 18 of 10,000 paired win turns move. The
    //     "every shape plays IDENTICALLY" finding does not hold here.
    //   * WRONG SIGN. Condemnation OFF vs ON: -16 turns, **17 games better : 1 worse, +3.77 sigma**.
    //   * NO SAVING. Deterministic GameWorkMeter units over 2,000 paired games: condemnation is
    //     cheaper in 859 games and dearer in 109, but the 109 swamp the rest -- total work +0.09%.
    //     Once the filter changes the LINE (see the first bullet) some games simply run longer, so
    //     it is not the pure cost filter the design assumed.
    // Returning false puts KittyEquipment back on the base behaviour every deck but AntiLifegain and
    // FiveColour already has. MTG_KE_CONDEMN=1 restores it per-job for re-measurement.
    //
    // >>> RE-MEASURED 2026-08-25 (second pass), AFTER three fixes, and the verdict CHANGED from
    // "harmful" to "inert". Do not quote the WRONG SIGN bullet above as a live result: it was
    // measured on a broken filter. The fixes were (1) order-awareness, (2) rank TIES, (3) a
    // mana-source exemption -- see BpSlotIsAfterSite in TurnSolver.cpp for the two reachability
    // bugs and the games that pinned them. With all three in, over 10,000 PAIRED games across two
    // modes (mode 2 = d5/b40, mode 3 = d7/b10000; train and hold blocks, 2,500 each):
    //   * QUALITY EXACTLY NEUTRAL. 0 games better, 0 worse, in all four cells. Every block average
    //     is byte-identical to baseline. Only 5-6 games per cell play differently at all, and none
    //     of them changes a win turn.
    //   * IT DOES DO LESS WORK -- but only an UNBUDGETED run can see it. At the shipped budgets the
    //     units read +0.21% / -0.11% / -1.14% / +3.13% (net +0.72%), which looks like "no saving".
    //     That number is measuring HOW THE BUDGET WAS SPENT, not what the prune costs. A budgeted
    //     search does not RETURN a saving: SearchBudget is denominated in the very units being
    //     counted, and the iterative-deepening start gate reinvests anything freed into BEGINNING
    //     another pass, so total units stay pinned near the allowance and tail noise sets the sign.
    //     The same dynamic is documented for the m2 search memo ("a hit skips the nested search's
    //     budget consumption, so the outer deepening fits more passes").
    //     Re-measured at depth 5 with budget_ms=0 (UNLIMITED), where a prune has nowhere to
    //     reinvest: 1,500 paired games, **250 cheaper : 3 dearer : 1,247 identical**, mean ratio
    //     0.9969 +/- 0.0005. So it is a genuine prune; the total is only -0.11% because the filter
    //     touches ~17% of games at all. The original 44-61% claim remains a d3 gate-cell artefact.
    // So a CORRECT condemnation is play-safe and genuinely cheaper per search, but on THIS deck the
    // effect is too small to surface as either wall time or quality: the budget converts it into
    // more search at equal cost, and that extra search measures 0/0.
    // The remaining argument for turning it ON is doctrinal, not empirical -- the USER's "within a
    // turn all breakpoints and phases are one decision" framing that AntiLifegain encodes -- and
    // that is a USER call, recorded in docs/design/breakpoint-condemnation-status.md.
    //
    // The env_default is EnvOn(), not a literal `false`, and that is not cosmetic. A literal makes
    // the lever MANIFEST-ONLY: MTG_KE_CONDEMN=1 on the command line silently does nothing, so a
    // single-game repro of a batch divergence runs the BASELINE while reading as the arm. That cost
    // a diagnosis cycle on 2026-08-25 (hold gi=1325 refused to reproduce until the repro was
    // rebuilt as a one-job manifest). Unset, EnvOn is false, so this is behaviour-identical to the
    // literal -- it only restores the env route the comment above already advertises.
    //
    // >>> ADOPTED ON 2026-10-07 BY THE USER, and the empirical picture is BETTER than the "too small
    // to surface" reading above, which was measured in UNITS. Units are the wrong instrument here:
    // SearchBudget is denominated in them and the deepening gate reinvests anything freed, so they
    // stay pinned near the allowance by construction (the paragraph above says exactly this). Wall
    // time is not pinned, because the prune removes EXPENSIVE units and the reinvestment buys cheap
    // ones. Measured in ms over 3,000 paired games POOLED INTO ONE BATCH so both arms share the same
    // contention (d5/b20, seed 960000, logs/kittyv2_swaps/levers/condemn.*):
    //   * WALL 0.949x (-5.1%). The off arm reproduced base's digest 98c00c1ec6d7a8a9 exactly, which
    //     is a free determinism control on the pooling itself.
    //   * QUALITY a wash at this sample: 2,996 identical, 1 better, 1 worse, net +1 game-turn --
    //     consistent with the 0/0 over 10,000 paired games recorded above.
    //   * THE ONE LOSS IS ROOT-CAUSED, per the user's instruction not to treat a loss as automatically
    //     disqualifying. gi=1554 goes 6->8, but it is a knife-edge game that ALSO flips under seven
    //     other work-removing levers (route price 1/2/4, TOPMAIN, and both stacks), and at
    //     --depth 8 --budget-ms 0 condemnation on/off are BYTE-IDENTICAL (both win turn 6, digest
    //     58422dfc82a78d9e, 22,084 vs 22,119 units). Same digest, not merely the same turn: the
    //     filter removed no capability in that game. So the mechanism is budget-allocation
    //     sensitivity in one fragile game, NOT the condemnation order -- no order fix is indicated.
    // Note this lever is GATE-SHAPED (a filter consulted at every budget), so unlike a per-link price
    // it gets no free inertness argument from the completeness rule in CLAUDE.md and had to earn it:
    // the d5/budget_ms=0 prune (250 cheaper : 3 dearer : 1,247 identical) plus the recovery above is
    // that proof. All six correctness fixes it depends on are default ON.
    bool CondemnsConsideredAtBreakpoint() const override
    {
        static const bool env = EnvOn("MTG_KE_CONDEMN", true);
        return heurarm::Flag(heurarm::KE_CONDEMN, env);
    }
    // The reasoned fetch ranking (MTG_KE_TUTOR_RANK, default off; USER 2026-08-21: "narrow the list to a
    // small number and potentially only choose one most to all of the time in a heuristic").
    std::vector<std::string> TutorCandidates(const GameState& s, int controller,
                                             const CardParams& pp) const override;
    // Board-lethal search short-circuit (the Goblins-proven wide-board cut): when attack-all
    // damage already kills this turn, skip the cast-subset odometer and just attack. Win-turn-
    // invariant. This deck's late boards are exactly the pathological shape -- Kemba cats +
    // creatures + 5-8 equipment whose metalcraft {0} equips the mana bound cannot prune, so a
    // rollout-leaf Solve walks ~1M subsets and a d5 game hit 40+ min on one seed (300003 gi=2)
    // once the rollout learned Puresteel draws (enter-cascade fix). Off-switch MTG_NO_LETHAL_CUT.
    bool UseLethalShortCircuit() const override { return true; }
    // The USER's cast order (2026-10-04 one order for every list, 10-05 Dwalin, 10-15 "split the
    // equipment"; docs/design/cast-order-rankings.md has the rulings verbatim). Gated on MTG_KE_ORDER,
    // DEFAULT ON; =0 restores the generic order. A param class, then cheapest mana value first, then
    // the card NAME (CastOrderTotalByName) -- one slot per card, never hand order.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    bool CastOrderTotalByName() const override;
    // "Order everything, not have search own the order" -- the same opaque-set adoption Mirrorwing
    // took, on the same lever.
    bool OrderOpaqueCastsByRank() const override;
    // Draw watchers (Sram, Puresteel) Main1 (USER 2026-10-15: "Sram should be main 1 like
    // Puresteel."); Swords / Unexpectedly Absent, never cast, Main2.
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    // Review-artifact labels: the class decoded from the composite rank (class * 4096 + mv * 256).
    const char* CastOrderTierName(int rank) const override;
    // BUCKETED cleanup discard, to the USER's design (2026-08-22, verbatim): "bucket creatures
    // (max 2, preferably Puresteel Paladin and Kor Duelist, or alternatively another enabler
    // (Armored Skyhunter, Kemba, Stoneforge) and a doublestriker or Kemba if none are available),
    // mana sources (up to 3-4 mana, no more than 3 sources and always keep sol ring) and equipment
    // (at least 2 if not 3, preferring high-impact like Colossus Hammer if we have a way to cheat
    // equip it and otherwise look for cheap equipment like bonesplitter and o-naginata)". Same
    // shape as AntiLifegainProvider's bucketed rule. Hatch MTG_KE_BUCKET_DISCARD=0.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // Enumeration breadth (Mirrorwing's lever on this deck's shape) -- MTG_KE_GROUP_CAP, default
    // OFF -> the generic 12. See the definition for the measured cost/quality dial.
    int EnumGroupCap() const override;
};

// Martyr Lifegain (onboarding 2026-11-10) -- mono-white Martyr of Sands / Serra Ascendant lifegain
// with a Lurrus graveyard-recast engine and Umezawa's Jitte. A derivation of
// EquipmentProvider, the provider it ROUTED TO before this class existed (Jitte's
// equip_combat_damage_charges alone sets the `equipment` signature). It therefore inherits every
// judgement hook byte-for-byte -- KittyEquipment's removal NeverCast (Swords / Unexpectedly Absent),
// its land-first / equip-last activation order, its cleanup-discard buckets, the equip-route trial,
// the fold opt-ins -- so the routing itself was play-neutral (smoke play-changed=0, 6bbc57216). It
// exists for the every-deck-owns-a-provider rule: a name in scripts/provider_audit.py and a place
// for a certificate and for this deck's own hooks once they are MEASURED and the USER rules on them
// (second main for the sacrifice outlets; Enduring Innocence cast order; discard buckets). Its one
// hook so far is Speaker's narrow second main (below), shared with ColossusHammerProvider.
// Routed ABOVE `equipment` on a signature OR-ed over four different cards' new gated params.
class MartyrLifegainProvider : public EquipmentProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is the main route, but Speaker of the "
               "Heavens makes a 4/4 flier at instant speed and Serra Ascendant jumps to 6/6 at 30 life "
               "mid-turn (Martyr / Lurrus loops), so any bound has to price the life total first." }; }
    const char* Name() const override { return "MartyrLifegain"; }
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): its Ranger of Eos / Squadron Hawk fetch rule (TutorHandPutList) is this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::TutorHandPut; }
    // SPEAKER OF THE HEAVENS' NARROW SECOND MAIN -- ColossusHammerProvider's lever, shared body
    // (MTG_SPEAKER_M2; default ON, PROVISIONAL: main 1 vs main 2 is the USER's call). Opens after combat
    // only when a live Speaker passes its life gate; admits only that activation -- or (MTG_MARTYR_SPEAKER_M2_JITTE,
    // default ON) while a gated Speaker is below its gate and Jitte's gain reaches it, also that gain mode.
    // DecisionProviders.cpp.
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // UMEZAWA'S JITTE "you gain 2 life" (MTG_MARTYR_JITTE_GAIN, heurarm MARTYR_JITTE_GAIN; DEFAULT
    // ON since the USER ruling of 2026-11-11, "Jitte-gain makes sense if it can hit breakpoints"; it
    // relaxes the 2026-08-14 "+2/+2 only" doctrine for this deck). Opens the gain mode ALONE while the
    // deck reads its life total, and (MTG_MARTYR_JITTE_GAIN_GATE, default ON) only while the counters'
    // gain can reach a life threshold an own card reads. DecisionProviders.cpp.
    bool OffersJitteGainMode(const GameState& s) const override;
    // THE 1-DROP TUTOR PRUNE (MTG_MARTYR_TUTOR_PRUNE, heurarm MARTYR_TUTOR_PRUNE; DEFAULT ON, USER 2026-11-11).
    // Ranger-Captain of Eos's searched MV<=1 fetch offers only Serra Ascendant, Martyr of Sands (while none is in
    // hand or on the battlefield and life is below the highest own life threshold) and Speaker of the Heavens,
    // ranked in that order; Ranger of Eos's resolution-time pair ranks the same way. DecisionProviders.cpp.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    std::vector<std::string> TutorHandPutList(const GameState& s, int controller, const CardParams& pp,
                                              int max_puts) const override;
    // THE USER'S MAIN-PHASE RULINGS OF 2026-11-10, as a provider RESTRICTION of the collected options in
    // either main (applied at CollectActions' tail: search, rollout, d0 runner and executor alike; human
    // play keeps the full set). Two levers, one hook. DecisionProviders.cpp has the rules and the record.
    //   MTG_MARTYR_PRUNE_SACS (heurarm MARTYR_PRUNE_SACS; DEFAULT ON, USER-approved): never offer Kami of
    //     False Hope's self-sacrifice, nor Curious Farm Animals' while life >= 30 (MTG_MARTYR_PRUNE_FARM_AT30,
    //     USER 2026-11-11).
    //   MTG_MARTYR_MAIN_SPLIT (heurarm MARTYR_MAIN_SPLIT; DEFAULT OFF, an EXPERIMENT the USER decides):
    //     main 1 keeps only the "white cards to hand" fetchers and the Serra-pumping Martyr; every other
    //     cast moves to the full searched second main GoldFishRunner::DeckUsesSecondMain opens for it.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // MARTYR SAC FIRST (MTG_MARTYR_SAC_FIRST, heurarm MARTYR_SAC_FIRST; DEFAULT ON). USER 2026-11-13: "If Martyr is
    // already out we should for sure. If it isn't the question is much more difficult as I discussed with the
    // original agent." A Martyr of Sands out since the turn began reveals and sacrifices before the plan's white
    // casts when that order pays; one cast this turn keeps the searched positions.
    bool RevealOutletFirstWhenOut() const override;   // DecisionProviders.cpp
};

// MTG_MARTYR_MAIN_SPLIT's ONE reader (env default OFF + the heurarm slot), shared by the provider's main-1
// restriction AND GoldFishRunner::DeckUsesSecondMain's whitelist entry: a per-job flag that reached only one
// half would refuse the casts in main 1 with no second main to catch them -- DELETING them, not moving them.
bool MartyrMainSplitOn();
// MTG_SEA_MAIN1_KRAKEN_ONLY (env + heurarm slot): read by GoldFishRunner::DeckUsesSecondMain for Sea Creatures.
bool SeaMain1KrakenOnlyOn();
// MTG_CB_BROWBEAT_M2_RESTRICT's ONE reader (env default OFF + the heurarm slot), shared by
// CreatureBurnProvider::RestrictedSecondMainLive AND GoldFishRunner::DeckUsesSecondMain's Browbeat entry: a per-job
// flag that reached only the whitelist would drop the every-turn main 2 with no per-turn phase to replace it --
// DELETING the main-2 Browbeat ("attack, then Browbeat"), not folding it.
bool CbBrowbeatM2RestrictOn();

// The new Jumbo Cactuar and Surrak mechanics identify this deck without
// inheriting another archetype's judgement hooks.
class JumboCactuarProvider : public DeckProvider
{
public:
    const char* Name() const override { return "JumboCactuar"; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Verify the turn-win certificate for the Jumbo Cactuar deck." }; }
    std::vector<int> LandAuraHostCandidates(const GameState& s, int controller) const override;
    PutPolicy PutTargetPolicy(const GameState& s, int controller) const override;
    bool PutTargetOk(const PutPolicy& pol, const CardDefinition& d) const override;
    bool PostCreatureTutorBreakpoint(const GameState& s, const CardDefinition& d) const override;
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int CastOrderActionRank(const GameState& s, const Action& a, int base_rank) const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    int ActivationOrderRankForAction(const GameState& s, const CardDefinition& d,
                                     const Action& a) const override;
    bool ToothAndNailCandidateOk(const GameState& s, int controller, int mode,
                                 const std::vector<std::string>& library_picks,
                                 const std::vector<std::string>& hand_puts) const override;
    // Utopia Sprawl's colour: GREEN only. Every coloured symbol in the 75 is {G}, so a non-green Sprawl
    // pays only generic, which green pays as well -- dominated, never a line (the permitted prune).
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                         const CardDefinition& def) const override;
};

// StompySurprise (mono-green elf ramp). Detection keys on the deck's gated params (see the
// stompy flag in DetectDecisionProvider); every hook except the one below stays Generic, so
// routing this deck here instead of g_generic changes nothing but the cleanup-discard ranking.
class StompyProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Stompy"; }
    // Board-lethal search short-circuit (win-turn-invariant; see EquipmentProvider's note). This
    // deck's late boards are the pathological wide shape it exists for -- elf swarm + Hornet
    // tokens + a hoof pump that makes everything lethal at once. Also NOT a behaviour change:
    // until the 2026-08-21 routing fix this deck silently ran under GoblinsProvider, which has
    // the short-circuit on -- dropping to Generic would have silently removed it.
    bool UseLethalShortCircuit() const override { return true; }
    // Tutor target ordering (Worldly Tutor / Natural Order). Generic returns candidates in
    // LIBRARY (shuffle) order, and the width-6 axis window then scores a RANDOM six of this
    // deck's eleven distinct creature names -- the closers themselves fall out of the window.
    // That cost a measured +0.03 avg win turn at d3 when the misroute fix moved the deck off
    // GoblinsProvider's power-ranked list (5.0550 -> 5.0850, both seeds; d5 unmoved). See the
    // definition for the authored order. Honors MTG_UNPRUNE=tutor as the escape hatch.
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // The CANDIDATE LIST is the branching control (user 2026-08-21, "I hate the width idea in
    // general") -- TutorCandidates emits the decided pick alone when the lethality calculation is
    // certain and the serious contenders when it is not. (The tutor width itself was deleted
    // 2026-11-22.) MTG_UNPRUNE=tutor restores the full untruncated list.
    // Cleanup discard: USER-AUTHORED bucket policy (2026-08-21) -- <mana> <threats> <enablers>,
    // shed in that order. Hand THREATS are spares in this deck ("many threats are not played
    // from hand... you can fetch to top of deck with Worldly Tutor and drop it off the top"),
    // so the library-deploy ENABLERS are the precious hand cards -- the exact inverse of the
    // generic highest-MV rule, which pitches the fatties' neighbours and keeps flood. See the
    // definition for the full bucket rules. MTG_STOMPY_BUCKET_DISCARD=0 -> generic base (A/B).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // Cast order: the USER's tiers (2026-08-21), as amended by the 2026-10-14 draft the USER
    // approved ("Let's try out your stompy suggestion") and made TOTAL ("Let's fully order the
    // cards in each list inasmuch as possible"): 1-mana elves, Sol Ring, Priest, Archdruid, Call of
    // the Wild, Turntimber (before / after the tutor), Natural Order early, Worldly Tutor mid,
    // Vaultborn, Ghalta, World War Hulk early, the fatties (Hornet Queen, Elderscale, Apex,
    // Worldspine, Terastodon), Natural Order late, Hulk late, Craterhoof, Worldly Tutor late.
    // MTG_STOMPY_ORDER (see the definition; =0 -> the generic tiers). The four "either location"
    // cards take their slot from the PLAN (ArrangeCastOrder) and the other slot is SEARCHED
    // (CastOrderingCandidates). Verbatim rulings: docs/design/cast-order-rankings.md §StompySurprise.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    int         CastOrderRankLatest(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    void        ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    bool        WantsCastOrderingSearch() const override;
    bool        CastOrderingCandidates(const GameState&, const std::vector<Action>& plan_actions,
                                       const std::vector<Action>& reorder,
                                       std::vector<std::vector<int>>& out) const override;
    // The tutor-to-top reset (MTG_TOP_RESOLVE) ships WITH the order: the USER's "Worldly Tutor
    // resets Call of the Wild Activations and Turntimber" is the order's loop half.
    // MTG_STOMPY_TOP_RESOLVE=0 keeps the order without it; MTG_STOMPY_ORDER=0 drops both.
    bool        TopResolveOptIn() const override;

    // The dual-position slots of one cast set (see ArrangeCastOrder): which side of its two the
    // set's Worldly Tutor / Turntimber / Natural Order / World War Hulk takes.
    struct OrderSlots
    {
        bool wt_mid    = false;   // Worldly Tutor mid (a Turntimber in the plan takes its card) vs late
        bool tt_after  = false;   // Turntimber after the tutor vs on the current top
        bool no_early  = false;   // Natural Order before the mid tutor vs late
        bool hulk_late = false;   // World War Hulk after every body vs before the fatties
    };
    OrderSlots CanonicalOrderSlots(const GameState&, const std::vector<Action>& acts,
                                   const std::vector<int>& order) const;
    int        SlotRank(const GameState&, const CardDefinition&, const OrderSlots&) const;
    // `order` stable-sorted into the order the slots give (rank, then the fixed key).
    void       SortBySlots(const GameState&, const std::vector<Action>& acts, std::vector<int>& order,
                           const OrderSlots&) const;
    // Tutor-top combo lethality (the d0 half of the MTG_TOP_RESOLVE reset): project the tutored
    // Craterhoof arriving through a still-affordable top-consumer (Call activation / spare
    // Turntimber) into the greedy's plan-lethality check, so depth 0 holds the consumer and takes
    // the combo line the deferred continuation then realises. Gated on TopResolveEnabled().
    bool HasExtraLethalModel() const override;
    int  ExtraLethalDamage(const GameState&, const std::vector<const CardDefinition*>&) const override;
};

// Modern Auras owns an independent provider so its decisions and search policy can be audited
// without inheriting the Light-Paws-specific hooks of the separate Auras deck.
class ModernAurasProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "Not assessed: prove that combat is the only route to opponent life and that no same-turn haste route exists." }; }
    const char* Name() const override { return "ModernAuras"; }
    bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const override;
    KeepGuard KeepFloor(const std::vector<Card>& hand, int mulligan_count,
                        bool on_the_play) const override;
    bool HasAnyDigSource(const GameState& s) const override;
    bool ShouldConsiderDig(const GameState& s) const override;
    std::string SelectDigSource(const GameState& s, const ManaPool& pool, bool& out_is_sac) const override;
    bool DigDecisionSearched() const override { return true; }
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand,
                                  bool basic_only, bool share_land_type, std::uint16_t subtype,
                                  std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    // MTG_MODERN_AURAS_BUCKET_DISCARD is on by default (=0 restores generic).
    // MTG_MODERN_AURAS_DISCARD_FAN=1 exposes the full ranked order for searched labels.
    // MTG_MODERN_AURAS_BUCKET_BOTTOM (DEFAULT ON): the same policy chooses the bottoms before a keep table.
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
        const std::vector<std::string>* required_pieces = nullptr) const override;
    bool CleanupDiscardShedStable() const override;
};

// Bogle Auras (hexproof voltron): signature is Light-Paws' aura_cast_tutor_attach (unique to
// this deck). Created to give the deck the DIG hooks: it runs 4x Horizon Canopy
// ("{1}, {T}, Sacrifice: draw a card") and GenericProvider's dig gate is a hard false, so the
// autonomous search structurally could not consider the sac-draw the deck is built around --
// found by the reference bench (auras s21/gi20: the human sacs Canopy on T4 AND T5, finds
// Ethereal Armor + Light-Paws, wins T5; the search sat on both Canopies and won T6).
// Since 2026-10-09 it also holds the USER's cleanup-discard buckets (CleanupDiscardCandidates).
class AurasProvider : public DeckProvider
{
public:
    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9692 at d3/b10 and 0.9144 at d5/b20, quality
    // 0 and 0 games of 800 in the two cells. ms 0.873 against a null arm at 0.938, the only cell here where ms clears its own null outright.
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Auras"; }
    bool        HasAnyDigSource (const GameState& s) const override;
    bool        ShouldConsiderDig(const GameState& s) const override;
    std::string SelectDigSource(const GameState& s, const ManaPool& pool, bool& out_is_sac) const override;
    // The dig is a SEARCHED decision here (USER 2026-08-28): ShouldConsiderDig is only the
    // default/horizon heuristic; the enumerator fans dig/no-dig variants and the rollout decides.
    bool        DigDecisionSearched() const override { return true; }
    // Cleanup discard: the USER-settled buckets (2026-10-09,
    // docs/design/auras-discard-policy-proposal.md "Auras: SETTLED") -- keep 3 lands (net of board,
    // W+G covered) > 1 creature > Light-Paws while none is in play > every USEFUL Aura (live power
    // per mana) > the 4th land > Kor > a spare plain creature; dead / blank / stranded cards shed
    // first. See the definition. MTG_AURA_BUCKET_DISCARD=0 -> the generic max-MV ranking.
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // True (the default) unless the proposed MTG_AURA_RATE_MARGINAL amendment is on: its marginal
    // credit reads the hand's kept Auras, so a multi-card cleanup is re-ranked per shed.
    bool CleanupDiscardShedStable() const override;
    // Cast order: the USER-approved order (2026-10-14, "Otherwise the auras order seems okay"),
    // TOTAL and UNCONDITIONAL -- the same on every turn, whether or not a Light-Paws is in play:
    // Light-Paws > Kor > the other creatures (hybrid cost first -- Bogle > Scout, the USER's list -- then
    // by name) > plain Auras (highest mana value first,
    // weakest power first within one mana value, then by name) > scalers (highest mana value first)
    // > restricted Auras ("enchant modified creature" before "another Aura attached"). Keyed on
    // params; the name is only the final tie-break, so no two different cards ever compare equal.
    // MTG_AURAS_ORDER (default ON; =0 -> GenericProvider's rank, byte-identical to ff3e205b).
    // docs/design/auras-cast-order-2026-10-14.md.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // MTG_AURAS_ORDER_SEARCH (default OFF -- the USER's open question Q19): search the Aura order on a
    // Light-Paws turn. Opens the engine's cast-ordering search for this deck, and CastOrderingCandidates
    // hands it every distinct Aura order (approved order first) of a plan holding 2+ Auras on a turn
    // with a Light-Paws in play or in the plan -- every other plan is left exactly as it was.
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState&, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
};

// Fluctuator cycling combo. This provider exists for a reason none of the others do: it does not
// NARROW the search, it TURNS THE DECK ON. GenericProvider returns false/empty from all three dig
// hooks (see its definitions), and cycling in this engine is reachable only through those hooks --
// so a Fluctuator deck routed to Generic would never cycle a single card, i.e. would never play its
// own game. That is a capability-narrowing DEFAULT, not a deck heuristic, and this class is where
// it gets switched back on.
//
// It holds three hooks:
//   * HasAnyDigSource  -- the shared "is there a cycler in hand" precondition, ungated.
//   * ShouldConsiderDig -- the generic gate's "don't strand yourself on mana" land floor is
//     meaningless once a Fluctuator makes cycling FREE, so a free cycle is always considered; with
//     no Fluctuator out, a cycle really does cost {2} and the shared gate applies unchanged.
//   * SelectDigSource  -- a deck-aware ranking replacing the shared helper's "first affordable
//     cycler in HAND ORDER", which is exactly the arbitrary enumeration-order pick the core
//     invariant forbids: here it would cheerfully cycle away the deck's only Fluctuator.
// The dig itself stays a SEARCHED axis (DigDecisionSearched) -- these hooks supply the default and
// the horizon behaviour, and the rollout scores dig/no-dig per plan.
class FluctuatorProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. This deck kills by a cycling combo, so the bound is over reachable cycling chains" }; }
    const char* Name() const override { return "Fluctuator"; }
    bool        HasAnyDigSource (const GameState& s) const override;
    bool        ShouldConsiderDig(const GameState& s) const override;
    std::string SelectDigSource(const GameState& s, const ManaPool& pool, bool& out_is_sac) const override;
    bool        DigDecisionSearched() const override { return true; }
    // 5f perf: skip the dig loop's nested re-solve when nothing in hand is castable anyway.
    // MTG_FLUCT_DIG_RESOLVE=0 (or MTG_UNPRUNE=digresolve) restores the re-solve-always form for
    // the standing A/B. See DecisionProvider::DigResolveOnlyWhenCastable.
    bool        DigResolveOnlyWhenCastable() const override;
    // The rebuy line (cycle Stinger -> Unearth) must re-solve the moment the Stinger hits the
    // graveyard, whatever the next draw is -- every pingless draw before the Unearth resolves is
    // a card the kill will not have. See DecisionProvider::DigResolveEvenOnLand.
    bool        DigResolveEvenOnLand(const GameState& s) const override;
    // Hold up {B} while Unearth is in hand and {1}{R} while Drannith Stinger is (both, else Unearth's, else the
    // Stinger's): the turn's cycles can make either castable after a payment made before them (USER 2026-11-03).
    // See DecisionProvider::PaymentHoldUp.
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override;
    // A land the chain DRAWS can be the drop (USER 2026-10-14). MTG_FLUCT_DRAWN_LAND (default ON;
    // =0 -> byte-identical to 16dfb7e4). See DecisionProvider::DigUsesDrawnLandDrop.
    bool        DigUsesDrawnLandDrop(const GameState& s) const override;
    // THE USER'S TOTAL ORDER (2026-10-14): land > Unearth > Enlightened Tutor > Drannith Stinger >
    // Fluctuator > Hollow One > a SECOND Fluctuator > CYCLING. Ranked by params; a second
    // Fluctuator on the battlefield ranks after Hollow One here, and one earlier in the SAME cast
    // set is moved there by ArrangeCastOrder, which also makes the card NAME the final tie-break so
    // no two different cards ever fall to plan/hand order. Cycling is not a rank: every dig runs
    // after every cast of its window (see the .cpp table). MTG_FLUCT_ORDER=0 -> generic wholesale.
    int         CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        OrderOpaqueCastsByRank() const override;
    // The canonical name tie-break (DecisionProvider::CastOrderTotalByName) under the same flag.
    bool        CastOrderTotalByName() const override;
    void        ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                                 std::vector<int>& order) const override;
    // Single main (uses_second_main=no): every cast is Main1, so the report's column matches play.
    // Inert in play -- this deck opts into no phase classification.
    std::optional<MainPhase> MainPhaseOverride(const GameState& s, const CardDefinition& def) const override;
    // The combo turn is ONE long chain, so neither Treasure-Hunt stopping condition applies: the
    // 16-dig guard caps a single-Stinger kill at 16 damage vs 20 life (a T3 win is arithmetically
    // impossible under it), and the post-re-solve `break` ends the turn at the first payoff the
    // chain deploys. MTG_FLUCT_DIG_CHAIN=0 restores both legacy stops for the standing A/B.
    // See DecisionProvider::MaxDigsPerTurn / DigContinueAfterResolve.
    int         MaxDigsPerTurn() const override;
    bool        DigContinueAfterResolve() const override;
    // Fluctuator and Enlightened Tutor fill ONE role (the enabler): the Tutor's only job in this
    // deck is to find Fluctuator, so holding either is "on plan" and the second is redundant.
    const std::vector<std::string>* InterchangeableRequiredGroup(const std::string&) const override;
    // "Don't play any fuel once you are going off. Just cycle everything." (USER, 2026-09-05.)
    // See DecisionProvider::HoldFuelWhileComboing for the argument; the exceptions the user named
    // -- library too short to finish, or no Stinger on board yet -- are exactly when this is false.
    bool        HoldFuelWhileComboing(const GameState& s, int controller) const override;
    // The USER's cleanup-discard buckets (2026-10-09, docs/design/fluctuator-discard-policy-proposal.md
    // "Fluctuator: SETTLED"): ENABLER one (Fluctuator > Enlightened Tutor, none once a Fluctuator is
    // in play) > Stinger > Unearth > R + B source > Hollow One > lands to 3 (4 with no enabler) >
    // 2nd Stinger / 2nd Unearth under close-out failure > W source while the Tutor is kept; every hand
    // card named. MTG_FLUCT_BUCKET_DISCARD (default ON; =0 -> GenericProvider::CleanupDiscardCandidates
    // with the profile's scope-All protection untouched).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // USER: "exactly ONE of {Fluctuator, Enlightened Tutor} protected, Fluctuator first, and NONE once
    // a Fluctuator is in play". The profile's required_pieces (scope All) protects every copy and also
    // gates the mulligan, so the discard half is waived here instead. Same flag as the buckets.
    bool CleanupDiscardProtectionWaived(const GameState& s, const Card& c) const override;
    // FALSE while the buckets are on: the Hollow One clause reads `reach` (lands on board + in hand),
    // so shedding a surplus land can flip it -- re-rank after every shed, exactly as the executor's
    // per-card cleanup loop does. =0 -> the generic (stable) ranking.
    bool CleanupDiscardShedStable() const override;
};

// Firebreathing ramp: Braid upkeep mana, X burn and Phyrexian-life pumps have
// different sequencing from the Dragons tribal list. It canonicalizes
// interchangeable Snow Mountain taps during autonomous upkeep search.
class FirebreathingProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Firebreathing"; }
    bool NeverCast(const CardDefinition& def) const override;   // Pyroclasm is a blank here (MTG_BLANK_SWEEP_SKIP)
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int LandDropCastOrderRank() const override;
    bool UpkeepManaSourceSearched(const GameState& s, const Permanent& source) const override;
    bool UpkeepFirebreathSearched(const GameState& s, const Permanent& source) const override;
    // THE USER'S KEEP ORDER (2027-01-01; DiscardKeepLines.cpp): MTG_FIREBREATHING_BUCKET_DISCARD = the cleanup discard,
    // MTG_FIREBREATHING_BUCKET_BOTTOM = London bottoming before a keep table. Both DEFAULT ON.
    static bool BucketDiscardOn();
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "Braid upkeep casts and life-paid pumps require reachable-state proof before pruning." }; }
};

// Cipher (UG; decks/Cipher, 2026-12-24): evasive two-drops carrying encoded sorceries, Sentinel Tower and Aetherflux
// Reservoir paying off each copied cast. Routed on `cipher` or Tower's params, ABOVE EldraziFlicker, whose untap-lands
// signature Hidden Strings would otherwise set.
class CipherProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Cipher"; }
    // The deck's TOTAL cast order (MTG_CIPHER_ORDER, DEFAULT ON). See the definition's header.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    void RestrictCopyTokenTargets(const GameState& s, int controller, std::vector<CopyTokenCand>& cands) const override;
    bool ComboCardValue(const GameState& s, const CardDefinition& def, int dmg_unit, int& out) const override;
    // THE USER-REVIEWED KEEP ORDER (2027-01-01; DiscardKeepLines.cpp): MTG_CIPHER_BUCKET_DISCARD = the cleanup discard,
    // MTG_CIPHER_BUCKET_BOTTOM = London bottoming before a keep table. Both DEFAULT ON.
    static bool BucketDiscardOn();
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "Combat-time free casts and per-cast damage need a reachable-damage bound first." }; }
};

// Mono-red Dragons ramp. Exists to hold ONE measured hook: the cleanup-discard bucket policy.
// Everything else inherits Generic -- the deck was routed to GenericProvider when its
// GoblinsProvider misroute was fixed precisely because it had no measured heuristic of its own,
// and a bucket policy is exactly such a heuristic.
class DragonsProvider : public DeckProvider
{
public:
    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9885 at d3/b10 and 0.9613 at d5/b20, quality
    // 0 and 0 games of 800 in the two cells. ms 0.955 vs null 0.978; note this is DragonsProvider, NOT DragonstormProvider -- the chain arm is load-bearing on Dragonstorm and that deck is deliberately untouched.
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Dragons"; }
    // CastOrderRank -- the USER's reviewed TOTAL order for this deck (2026-09-04, second
    // revision): land, then the rocks, then Dragon Tempest, reducers, Lathliss, Scourge, the
    // dragons cheapest-first, Greaves, Bolt -- EVERY card on its own slot, no ties anywhere
    // ("we would also want a full order where all cards are separate"). See the .cpp table.
    // MTG_DRAGONS_ORDER=0 restores generic wholesale (A/B hatch).
    int CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    // The adopted-full-order marker (report semantics: ranks ARE the order, no draw promotion).
    // Currently inert in play -- nothing in this deck is order-opaque (no cast-draw, no staging)
    // -- but a future opaque addition stays under the authored order rather than the search.
    bool OrderOpaqueCastsByRank() const override;
    // Mind Stone's cash-in ({1},{T},Sac: draw a card) -- USER 2026-09-04: "Mind Stone's draw
    // could come up. I would try it out just in case." The deck's only dig source; without
    // these overrides the generic `false` gates meant the MODELED ability could never fire in
    // autonomous play (a capability-narrowing default). Wired the Auras way: the searched axis
    // decides (dig/no-dig variants per base plan, rollout-scored); ShouldConsiderDig stays the
    // generic "never", so rollout tails and the d0 greedy path keep the old behaviour --
    // sacking a mana rock for a card is a judgement the search prices per game, not a default.
    // MTG_DRAGONS_DIG=0 restores the digless engine (A/B hatch).
    // The recorded follow-up ("the dig apply is is_pre_combat-gated, so a main-2 cash-in is
    // inexpressible") is CLOSED AS MOOT 2026-09-04: with the Utvara m2 rule retired this deck is
    // single-main, so no m2 solve exists to dig in. The gate in TurnSolver's dig loop is shared
    // with Treasure Hunt / Auras and stays; it only becomes a live capability-narrowing decision
    // if a dig-capable deck ever adopts uses_second_main.
    bool        HasAnyDigSource(const GameState&) const override;
    std::string SelectDigSource(const GameState&, const ManaPool&, bool&) const override;
    bool        DigDecisionSearched() const override;
    // PINNED FALSE 2026-09-29, and this pin is what the paragraph above ALREADY DECIDED -- it only
    // needed writing down once the generic default stopped being "never". This deck's dig source is
    // MIND STONE, a mana rock, and the whole point of the wiring above is that sacrificing it is
    // priced by the search per game rather than taken as a default. The generic empty-of-gas
    // heuristic gets that exactly backwards on a ramp deck: a hand of uncastable fatties IS the
    // empty-of-gas state, and the response it prescribes -- sacrifice a mana source -- makes the
    // fatties later still. Measured when this was briefly left inherited: dragons d0 6.0420 ->
    // 6.0760, the largest single regression in that smoke run, and slower at d3/d5 too.
    bool        ShouldConsiderDig(const GameState&) const override { return false; }
    // The generic fallback is DESCENDING MANA VALUE, which on this deck sheds Utvara Hellkite (8),
    // then Lathliss/Inferno (6), then Glorybringer/Scourge (5) -- the payoffs in almost exactly
    // descending order of importance -- while keeping Lightning Bolt and Sol Ring. That is not
    // merely arbitrary here (the skill's word for it), it is INVERTED: on this deck the expensive
    // cards ARE the deck. MTG_DRAGONS_BUCKET_DISCARD=0 -> generic base (A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
};

// Snow (Marit Lage's Slumber / Abominable Treefolk snow-count midrange). ONE measured hook, no
// narrowing: the horizon-honest no-win tie-break OPT OUT (5c2, 2026-09-06 -- 24,000 games at play
// settings, the lever RAISES this deck's average on both halves, +8 net turns / 12,000 paired,
// 0.950% binding; docs/design/horizon-honest-leaf.md). The named failure mode fits exactly:
// opponent life at the horizon is a damage-race proxy, and this deck's value is STORED (snow
// permanents accumulated toward the Treefolk CDA and the Slumber threshold) -- enablers lower
// nobody's life on the turn they land, so the tie-break prices the build-up at zero. Every other
// decision inherits Generic untouched.
class SnowProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented, "ProvenWinlessThisTurn is overridden below" }; }
    const char* Name() const override { return "Snow"; }
    bool GradesNoWinLeaf() const override { return false; }
    // CHARGE THE GREEDY WALK, one unit per 16 subset visits (see
    // DecisionProvider::SolveChargeWeightOptIn, and docs/design/snow-cost-2026-10-01.md for the
    // measurements). This deck is why the lever exists: ~45% of its CPU is mana payment, there is
    // one payment per scored subset, and the walk that scores them was not billed against the
    // budget at all -- so 63.6% of its decisions ran past their allowance and 36.4% ran past 10x it.
    //
    // 16 is chosen from the held-out sweep (800 games per arm per cell, seeds 1305000+1000i,
    // bottoming pinned off on both arms), which prices the whole exchange rate:
    //
    //   N     core-ms vs uncharged      quality cost (avg winning turn)
    //   1     0.476x                    +0.0137  = +33 games of 2400
    //   4     0.575x                    +0.0092  = +22 games
    //   8     0.662x                    +0.0054  = +13 games
    //   16    0.742x                    +0.0012  = +3 games  <-- one quantum; d2 and d3 are 0
    //
    // i.e. the trade is real and monotone in N at every weight -- a 128-game read of this said
    // "zero cost at every N", which was the metric's own quantum hiding 33 games. 16 is the point
    // where the cost column reaches that quantum while still paying for the completeness fix
    // (MTG_ACT_LINE_HOLD, re-measured at 1.288x): 1.288 x 0.742 = 0.956, so Snow ends up faster
    // than it was BEFORE that fix landed rather than 29% slower. Going to 8 or 4 buys a further
    // 8-17pp of CPU for 10-19 more games in 2400, which is a judgement about this deck's
    // speed-vs-play balance and belongs to the user, not to this constant.
    int SolveChargeWeightOptIn() const override { return 16; }
    // ...and the lever that COMPOSES with it: the canonical-prefix fold on the search's own subset
    // walk. See DecisionProvider::FoldSearchOdometerOptIn for the defect (35.2% of this deck's base
    // plans differ from another base plan only in which interchangeable Scrying Sheets / Frost
    // Augur they touch, and the fold that exists to collapse exactly that reached 20.3% of the
    // search's selections), and for why the charge is what finally makes it pay.
    //
    // ADOPTED 2026-10-01 on held-out seeds, 3,200 games over d3/b10 + d5/b20 against a null arm
    // that read 1.002 core-ms / units 1.000: core-ms 0.923, units 0.916, quality a NULL -- the two
    // independent 1,600-game samples disagree in sign (-6.0 and +2.0 games), which is the metric's
    // quantum, not an effect. On the HEAVY TAIL the census named (12 worst games, paired per seed)
    // it is core-ms 0.854 / units 0.757, with units down on 12 of 12 and the worst game 0.682 while
    // winning a turn SOONER -- the tail being the population the value-leaf and mulligan
    // generations actually pay for. Lossless: MTG_FOLD_VERIFY recoverable=210,097 UNRECOVERABLE=0.
    bool FoldSearchOdometerOptIn() const override { return true; }
    // ...and STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (see
    // DecisionProvider::BpChainSlotOptIn). The arm reserves a slot for the continuation that
    // CONTINUES the chain -- which on Snow is 0.20% of its applies (`past_w`); the other 99.8% land
    // inside wave 0's own window and reach a state a sibling variant already scored.
    //
    // ADOPTED 2026-10-01 on held-out seeds (1705000+1000i, 1,600 games per arm per cell over
    // d3/b10 + d5/b20, arms innermost, null arm per cell):
    //
    //   cell     core-ms   null    units    avg turns        games
    //   d3/b10   0.971     0.994   0.9731   6.0488 both      +0.0
    //   d5/b20   1.013     1.006   0.9860   6.0450 both      +0.0
    //
    // units -1.93% pooled (the train-seed run read -1.88%, so it replicates), `cand_scored`
    // -12.93% (293,350 -> 255,427 on a paired 20-game counter read; train read -10.72%), and the
    // quality cost is EXACTLY ZERO -- identical average winning turn to four decimals in both
    // cells, on 1,600 games each. core-ms is deliberately NOT claimed: pooled 0.9943 against a null
    // arm spanning +-0.6%, i.e. a null. What is claimed is deterministic work removed at no cost,
    // which is `optimization-vs-estimand-change`: same result, less work.
    //
    // WHY THIS IS PER DECK AND NEVER GLOBAL: the arm is load-bearing on Dragonstorm, where
    // claude_s1_gi0 and claude_s26_gi25 both regress T4 -> T5 without it, bisected to a
    // rank-32-of-47 continuation. `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is
    // how the A/B control survives the adoption.
    //
    // AND NOTE WHAT WAS *NOT* ADOPTED: MTG_BP_W0_CHAIN_COLLAPSE, which removes this arm's DUPLICATE
    // applies soundly and is worth -0.03% units. Collapsing duplicates inside an arm that almost
    // never pays off is optimising the wrong thing by 60x -- the apply that discovers a duplicate
    // has already been paid for. See docs/design/snow-cost-2026-10-01.md §12.3.
    int BpChainSlotOptIn() const override { return 0; }
    // Scrying Sheets holds its tap for the {1}{S} look ability while the board can still PAY that
    // ability without it -- the plain ladder ranks a {C}-only land 5 ("spend it FIRST"), which is
    // exactly backwards for a land whose tap has a second, better use. USER 2026-09-08, found while
    // hand-playing references. Liveness-gated and provider-scoped; see the definition.
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // Coldsteel Heart's locked colour: GREEN or BLUE only. USER 2026-09-08 -- "Technically the deck
    // has red, but there is no point in worrying about that until Skred is active. This is a
    // deferral for phase 2." The generic rule would admit Red (4x Skred is genuine {R} demand in
    // the decklist), but Skred is goldfish-inert -- no blocking is modelled, so its removal does
    // nothing and its {R} is demand for a spell that cannot matter. See the definition.
    int EtbChosenColor(const GameState& s, int controller,
                       const CardDefinition& def) const override;
    // Skred is never cast (USER 2026-10-03). It is goldfish-inert: the opponent's creatures never
    // block or attack, it has no face-damage rider, and it is not a permanent, so it does not raise
    // the snow count either -- casting it only spends mana that Coldsteel Heart or an Astrolabe
    // could use. s2002 gi56 lost a turn exactly that way: the T5 line spent {R} on Skred and the
    // Treefolk swung for 10 into 11. Dropped at the enumeration choke point, so it is never searched.
    bool NeverCast(const CardDefinition& def) const override
    { return def.params.damage_equals_snow_permanents; }

    // SCRY KEEP (Marit Lage's Slumber's triggered scry 1 -- the deck's only scry). USER 2026-10-06:
    // "Scry should be optionally searched, but I think we should be able to design a heuristic for
    // it as well." The generic rule bottoms EVERY land once two are in play, which is backwards on a
    // deck whose lands are snow permanents. MTG_SNOW_SCRY selects the rule (0 = generic); see the
    // definition for the variants and their anchor in the user's discard buckets.
    bool ScryKeepOnTop(const GameState& s, const Card& top_card) const override;
    // The USER rule's firm calls (MTG_SNOW_SCRY_USER): prune the searched scry. See the definition.
    int ScryVerdict(const GameState& s, const Card& card) const override;

    // "STUCK -- PASS THE TURN" CERTIFICATE. Admissible: proves no line wins THIS turn, so the
    // unbounded label / depth-matrix search can drop the node without enumerating its plan space.
    // Snow is an unusually clean case for it -- combat damage is the deck's ONLY route to the
    // opponent's life total, and nothing in the pool grants haste -- so the bound is a closed sum
    // over the creatures that can already attack. Measured motivation: on a Snow label game 92.5%
    // of all enumerated plans sit at horizon-EDGE nodes, and only 7 of 6,943 of those can win.
    // See the implementation's contract block in DecisionProviders.cpp.
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;

    // ---- CAST ORDER (USER 2026-09-15) --------------------------------------------------------
    //
    //   *"We can make a really basic ordering like land -> cheapest to most expensive -> draw."*
    //   *"The idea in this deck would be to put other spells before our draw. That way, new spells
    //     that are drawn can be played, but existing ones cannot after the breakpoint."*
    //
    // DRAW LAST IS THE LOAD-BEARING HALF, and it is what makes condemnation MEAN something here.
    // Condemnation's premise is that a card was offered at its slot in the order and declined; put
    // the draw last and that premise is true by construction -- everything else in hand reached its
    // slot before the breakpoint, so declining it is a real decision, while the card the draw
    // PRODUCES is new and stays playable (the drawn-card exemption). Put the draw first and nothing
    // has been offered yet, so there is nothing to condemn.
    //
    // The generic order does the OPPOSITE of that, which is why condemnation measured inert on this
    // deck (12,857 consultations, 19 drops). GenericProvider ranks a noncreature mana_rock 5 and a
    // creature 10, so Arcum's Astrolabe -- a DRAW source -- casts FIRST of all, and Ice-Fang Coatl
    // (the other draw) ties with the real threats, while Slumber / Kaldring / Skred sit at 20,
    // AFTER both draws.
    //
    // Ranking Astrolabe late costs no mana, which is the one thing that could have argued against
    // it: it is `any_color_filter` + `filter_no_free_colorless` ({1},{T}: add one of any colour), a
    // FIXER and not ramp, so holding it back strands nothing the rest of the line needed.
    //
    // Cheapest-first among the commitments is the USER's stated rule and suits the deck: every snow
    // permanent that lands feeds the Treefolk CDA and the Slumber threshold, so more-permanents is
    // the right greedy, and a cheap one never blocks an expensive one it could have funded.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;

    // ...and the LAND DROP declared FIRST (generic default is -1 = "no declared slot", which is
    // itself why the land half of condemnation could never fire). See the definition.
    int LandDropCastOrderRank() const override;

    // SCRYING SHEETS BEFORE FROST AUGUR (USER 2026-09-15). Both are {T} tap-draws gated on a SNOW
    // card being on top, so they do NOT commute -- whichever resolves first changes what the second
    // sees. Until now nothing decided it: the trailing pass ran them in battlefield-index order.
    // See the definition for the param-derived discriminator.
    int ActivationOrderRank(const GameState& s, const CardDefinition& def) const override;

    // MTG_SNOW_CONDEMN -- the other half of the cast-order design above.
    //
    // THE ZERO-DROP MEASUREMENT WAS A BUG, NOT A VERDICT. Observed on the 18-game label manifest
    // with the order on (MTG_BP_CONDEMN_WHYNOT):
    //     bp_condemn_seen=13490  drops=0
    //     notdecision=10101  managrew=2678  PEER=711  reached=0
    // notdecision removes the rollout-leaf consultations (BY DESIGN -- a drop in the leaf prunes
    // nothing), leaving 3,389 in the decision space, and managrew + PEER = 3,389 EXACTLY. Every
    // decision-space consultation blocked, `reached` a clean zero: the shape of a mechanism that
    // CANNOT fire, not one that fires and finds nothing. USER 2026-09-15: *"I disagree on
    // condemnation. That sounds like a bug."* Two earlier conclusions here -- "dig chains make this
    // a quality prune" and "condemnation is a dead lever on this deck" -- were both wrong, and are
    // named only so neither gets re-derived.
    //
    // Three defects were found and fixed, all in the breakpoint apparatus rather than in this deck:
    //
    //  1. PEER (711) -- BpSlotIsAfterSite positioned an ACTIVATION-sourced site by its CAST rank.
    //     Snow's breakpoints are site 8, the tap-draw of Scrying Sheets / Frost Augur, activated
    //     from the battlefield in the TRAILING PASS, after every cast. They compared at ~103 and
    //     111, near the FRONT of the commit band, so nearly every card in hand ranked at-or-after
    //     the site and was exempted as a peer -- the exact inverse of the design, which puts the
    //     draw LAST so everything else is genuinely offered-and-declined. The scope now records the
    //     ROUTE (cast vs activation), because a permanent can be both in one turn.
    //  2. MANAGREW (2,678) -- these were not this turn's decisions at all. The scope is RAII over
    //     the continuation's whole Solve, so nodes at LATER simulated turns were being asked "was
    //     this card declined?" against turn T's hand and order; BpTurnManaSettled happened to
    //     re-admit them because a projected turn usually plays a land. A turn that makes no drop
    //     had no such accident, which is the hole. Closed by BpCondemnSameTurnEnabled.
    //  3. LOCKSTEP -- the executor bound a CantripOrderScope at site 8 and the search bound none,
    //     so with the filter live the two worlds enumerated different continuations (played !=
    //     scored). The search now binds the twin, and the executor's snapshot is the PRE-ACTIVATION
    //     hand rather than the hand before the turn's last cast.
    //
    // ADOPTED 2026-09-16, DEFAULT ON. 2,000 paired games at play settings (d5/b20, seed block
    // 930000): 2 games better, ZERO worse, -0.0010 avg turn-to-win, and cost-neutral (-0.03% units
    // once the soundness guard is in; see below). USER: *"if performance is not better, but quality
    // is that is still a positive"* -- and with no game made worse the direction is unambiguous even
    // though the magnitude is small and not significant. Zero regressions also means there is no
    // candidate unrecoverable loss to adjudicate at the budget-0/depth-8 bar.
    //
    // This required BpSiteAddedAPayableOption. Condemnation WITHOUT it regressed gi=487, 1357 and
    // 1553; gi=1357 is the exact mechanism (a goldfish-inert Skred occupying the exclusive
    // continuation slot so a freshly-drawn Rimefeather Owl cannot tap a Druid out of a 7-damage
    // exact-lethal attack). Do not enable this hook on a build that lacks that guard.
    //
    // WHY THE COST WIN IS ~NOTHING ON THIS DECK, measured so it is not re-derived a third time (it
    // has been mis-read twice). Three multiplicative limits, 200 games at play settings:
    //   * REACH -- the breakpoint sites (la_bp_wave + fs_bp_wave) are 17.4% of all units, and the
    //     filter cannot touch the other 82.6% (la_cand 35%, rollout_step 24%, greedy_fallback 23%).
    //     Structural, not a depth artefact: the share is 16.3/17.2/15.8% at d3/d5/d7.
    //   * YIELD -- of 3,335,374 consultations only 24% reach the dominance test at all; the largest
    //     blocker is "the plan cast nothing, so it declined nothing" at 38%, which is soundness and
    //     not slack. 46% of those that do reach are unpayable anyway.
    //   * THE GUARD -- on Snow it spares 85% of drops (280,095 -> 40,618), because site 8 IS a
    //     tap-draw: "the site put a new payable card in hand" is true almost every time it fires.
    // And PEER=0 with a census ceiling of 1x today, so the filter is already extracting everything
    // available to it here -- a finer cast order would add nothing, because an ACTIVATED site ranks
    // after every card in hand and nothing is ever peer-blocked.
    //
    // Per-JOB overridable (heurarm) so base and condemned arms pool into ONE batch.
    bool CondemnsConsideredAtBreakpoint() const override
    {
        static const bool v = EnvOn("MTG_SNOW_CONDEMN", true);
        return heurarm::Flag(heurarm::SNOW_CONDEMN, v);
    }

    // NEW-ONLY BREAKPOINT CONTINUATIONS were staged here as a per-deck route (MTG_SNOW_BP_NEW_ONLY)
    // while Snow measured them: -0.0070 +/- 0.0022 at d5/b20 (17 / 3), -0.0010 +/- 0.0022 at d3/b10
    // (11 / 9), 0.45x / 0.90x / 0.93x units at d2 / d3 / d5 (docs/design/bp-new-only-continuations.md).
    // The rule is GLOBAL and default ON since 2026-09-22 (TurnSolver's BpNewOnlyEnabled; per-job via
    // the BP_NEW_ONLY heurarm slot), so this provider no longer carries a switch for it.

    // Cleanup discard: USER-AUTHORED bucket policy (2026-09-23, verbatim) -- "bucket land,
    // acceleration, draw and threats. Generally you would want to keep multiple threats if you can.
    // You always would want to keep some land, since the deck loves playing more permanents every
    // turn. So maybe 2 land (and 3 if we have none on board) 1-2 accelerants 2 threats and draw
    // filling in whatever remains if any."
    //
    // Refined by the user the same day, and the two clarifications pull in opposite directions, so
    // both are recorded: "Draw is just the last bucket to fill... and we might not fill it if we
    // don't have the space in hand" (FILL order -- draw takes the slack, or nothing when the three
    // hard buckets already reach seven), against "Once you have filled a bucket you move on, so if
    // the bucket is full of lands those would be behind draw... The additional ones" (SHED order --
    // a bucket protects nothing past its quota, so the EXTRA lands rank below a kept draw spell).
    // Filling first does not mean surviving longest; see the implementation's own header.
    //
    // WHY THIS DECK NEEDS ONE, and why `real == 0` is not a reason to skip it. Snow overrode no
    // discard hook, so it fell through to the shared base ranking, whose only live tier here is
    // tier B -- DESCENDING MANA VALUE. With no land outlet (DiscardLandsFirst is false) and no
    // required_pieces in the profile, tiers A and C never fire, so the rule was exactly "shed the
    // biggest spell": Rimefeather Owl, Rimescale Dragon, Marit Lage's Slumber and Abominable
    // Treefolk go before any land, accelerant or cantrip. That is the deck's whole payoff suite,
    // and it is the precise inverse of the policy above.
    //
    // MEASURED REACH (MTG_SHED_STATS, 2026-09-23): real=1 shed per 50 games, but rollout=157,392 --
    // and index 0 of this ranking decides every one of those with no search above it, because the
    // searched alternatives are both inert on this deck (the out-of-band trial pass is retired by
    // MTG_DISCARD_NODE, and the in-search axis needs CleanupDiscardSearchWidth() > 1, which is the
    // default 1 here). So the ranking is not a tie-break under a search -- on Snow it IS the
    // decision, ~157k times per 50 games, and it shapes which lines the search believes are good.
    //
    // NOT A PERFORMANCE CHANGE, and it must not be sold as one: the shed path was priced at
    // 0.011%-0.11% of CPU across budgeted play and two unbudgeted tail games (0.160s of 145.05s;
    // 0.179s of 473.85s; 0.017s of 148.85s). This is a play-quality hook.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// Fungus (Thallid / Saproling spore-token swarm). EXISTS FOR ONE HOOK: the winless certificate.
//
// The deck was deliberately routed to GenericProvider -- "Fungus has no measured deck heuristic to
// hold yet" -- and that is still true of every JUDGEMENT hook. But `ProvenWinlessThisTurn` is not a
// judgement, it is the one hook on the interface whose contract is a PROOF, and routing a deck to
// Generic silently gives it the no-certificate path (the generic is `return false`). Measured cost
// of that on the label path (docs/design/fungus-token-search-cost.md, ROOT CAUSE #3):
//
//     WINLESS CERT[m1]: checks=13212 fired=0 (0.0%)
//     CERT scope: plans all=873680 label=866773 edge=811799     <- 93.7% of plans at EDGE nodes
//     WINLESS SEED:    tries=15809 wins=3 (0.0%)                <- and they are 99.98% no-win
//
// So the labeller proved "no win on turn 7" by applying 300-1,100 plans at each of 13,209 nodes.
// This is the same shape the Snow certificate was built for (Snow: 92.5% edge plans, 7 winnable of
// 6,943) and the deck is, if anything, a cleaner case -- see the implementation's contract block.
//
// (That was its FIRST hook. It has since gained the measured / USER-ruled hooks declared below --
// the sac-outlet rules, the devour ladder, the main-phase split and, 2026-10-09, the USER's
// cleanup-discard buckets -- so "everything else is Generic" no longer holds.)
// Decline attribution for the certificate below (MTG_WINLESS_STATS). Printed at exit AND on each
// [progress] tick -- a straggler that never exits is exactly the game whose declines you need to
// read, which is the same reason winlesscert's own counters grew a periodic dump.
void FungusCertReasonReport();

class FungusProvider : public DeckProvider
{
public:
    // STOP EMITTING THE BREAKPOINT CHAIN ARM (DecisionProvider::BpChainSlotOptIn). The arm reserves
    // a slot for the j-th continuation that itself opens a FURTHER breakpoint, for the case where
    // that continuation ranks PAST the wave width and no rank variant can reach it. On this
    // archetype it is enormously active and almost never that case: MTG_DEDUP_CENSUS at d1/b3 reads
    // 98,933 chain applies in 25 games on the candidate-B list (~188x the shipped list per game) of
    // which 99.5% are duplicates -- 68.9% `covered` (the rank arm already scored that exact entry)
    // and 29.3% `empty` (nothing chainable), against 1.80% `past_W`.
    //
    // ADOPTED 2026-10-01. Measured on BOTH lists this provider serves, at three cells, and it is
    // PLAY-IDENTICAL at every one of them -- zero digests moved out of 3,600+ games:
    //
    //   list          cell            units/ms   quality   digests moved
    //   shipped       d3/b10          0.9922     +0.0      0/8
    //   candidate-B   d1/b3 (gen)     0.990      +0.0      0/12   (and 0/8 in a first sample)
    //   candidate-B   d3/b10          0.9945     +0.0      0/8
    //
    // PLAY-IDENTITY IS THE POINT HERE, not the ~1%. candidate-B's MULLIGAN GENERATION runs at d1/b3
    // (its sidecar's mull_gen_depth / mull_gen_budget_ms) and takes DAYS, so 1% is tens of minutes --
    // but more importantly a lever that cannot change the play cannot invalidate a keep table being
    // fitted to that play, so unlike the greedy-walk charge (0.915x at W=16 but 12/12 digests moved)
    // this one is safe to switch on in the MIDDLE of a generation. See
    // docs/design/fungus-candidate-b-generation-cost.md.
    //
    // Note `past_W` is 1.80% rather than the 0.00% that justified the other per-deck opt-outs, so the
    // arm does sometimes find its case here -- it just never changed the committed line at any cell
    // measured. `MTG_BP_CHAIN_SLOT=1` restores the fleet default and keeps the A/B control alive.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::Implemented, "ProvenWinlessThisTurn is overridden below" }; }
    const char* Name() const override { return "Fungus"; }
    // Callers use it ONLY where the search is unbounded (the offline label ladder / unbounded
    // depth-matrix cells), so it cannot change play -- see TurnSolver's WinlessCertificateActive.
    // A correct certificate leaves LABELS identical too: it declines only lines that provably
    // cannot win this turn. Gated by MTG_FUNGUS_CERT for the A/B.
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;

    // USER 2026-09-18: *"Sacrifice this saproling for a card when the creature doesn't move up our
    // clock and keep it when it does."* Gates ONLY the Psychotrope Thallid DRAW outlet -- the hook
    // is consulted from the non-mana branch alone, so Utopia Mycon's sac-for-MANA is untouched and
    // stays with the search, which is the right split: the mana sac's payoff is fully determined
    // inside the plan ("this lets me cast X"), while the DRAW's payoff is only revealed by the card
    // that comes up. Fungus runs no shuffle effects, so its library is a fixed permutation from
    // setup and the search's simulated draws come from that same permutation -- i.e. the draw
    // decision is STRUCTURALLY CLAIRVOYANT and no existing flag decouples it
    // (MTG_SHUFFLE_SALT_SEARCH salts mid-game RESHUFFLES, of which this deck has none).
    // Behind heurarm FUNGUS_SAC_DRAW_CLOCK, default OFF -> byte-identical.
    // ALSO carries the SHRINK-ONLY rule (Deathspore Thallid) behind FUNGUS_SHRINK_SAC_PAYER --
    // see the definition; the two can never both fire for one card.
    bool FodderSacUseful(const GameState& s, const Permanent& src,
                         const CardDefinition& def) const override;

    // USER 2026-09-25: *"we should move this into the second main along with Mycoloth"* -- the
    // shrink-only sac outlet spends a body, and a body spent BEFORE combat forfeits both its attack
    // and its Beastmaster Ascension quest counter. That is the identical argument the user already
    // made for Mycoloth's devour (*"you want to attack with existing creatures and then sacrifice
    // them"*, 2026-09-23), which is why this deck has a second main at all.
    //
    // GUARDED ON s.uses_second_main, and that guard is load-bearing rather than defensive: without
    // a post-combat main the base hook does not MOVE an outlet, it DELETES it -- the exact failure
    // that made GoblinsProvider's default-on version of this hook so harmful when Fungus misrouted
    // to it (see the routing comment in DecisionProviders.cpp). Fungus's second main exists only
    // because of the devour whitelist entry, so a Fungus-shaped list with no devour card would have
    // no second main and must keep the outlet pre-combat.
    // Behind heurarm FUNGUS_SHRINK_SAC_PAYER, default OFF -> byte-identical.
    bool DeferSacOutletPreCombat(const GameState& s, const Permanent& src,
                                 bool is_mana_outlet) const override;

    // USER 2026-09-18: *"Heuristically, we know that the source of the saproling does not matter in
    // this deck, so we can safely choose any of them that has enough counters to be the first
    // one."* The deck's five spore outlets (Thallid, Thallid Shell-Dweller, Sporesower Thallid,
    // Utopia Mycon, Psychotrope Thallid -- 17 bodies) carry a BYTE-IDENTICAL spore payload in
    // cards.json: cost 3 counters, one 1/1 green Saproling. So the only thing "which body pays"
    // decides is where the residual counters sit, which is what the ruling above waives.
    // Behind heurarm FUNGUS_SPORE_POOL, default OFF -> byte-identical until the A/B is accepted.
    bool FoldSporeSourceIdentity() const override { return true; }
    // The land-Aura host heuristic is THIS deck's rule (USER 2026-10-01: "In this deck the
    // deduplication and heuristics should be relatively easy ... The rest of the lands are a tie").
    // Fungus's 2x Wild Growth over 19 Forest + 3 Simic Growth Chamber is the shape it was stated
    // for. Still gated by MTG_LAND_AURA_HOST_PICK, which is default OFF (it moves GT).
    bool UsesLandAuraHostHeuristic() const override { return true; }

    // USER RULING 2026-09-23 (quoted in full in docs/design/fungus-token-search-cost.md Round 9):
    // *"Saprolings are a pretty safe bet. Thallid and extra Utopia Mycons also, Tukatongue, Thallid
    // Shell-Dweller and Essence Warden are also easy targets. ... Psychotrope and Sporecrown are
    // worth searching as they may be better to keep on-board. The only potential case where you may
    // want to keep the extra one-drop bodies in goldfishing is with multiple Sporecrown out."* and
    // *"Sporesower Thallid would be fine to just leave on board, since it is a 4/4. You want to
    // remove 1/1's without a key ability (like 1 Utopia Mycon) because Mycoloth gets +2/+2 for each
    // and produces extra saprolings."*
    //
    // THE DOMINANCE ARGUMENT, which is what licenses the prune: devour 2 puts TWO +1/+1 counters
    // per body and upkeep_tokens_per_plus_one_counter makes a Saproling per counter, so each
    // devoured body is +2/+2 AND 2 SAPROLINGS AT EVERY LATER UPKEEP (4 and 8 with a Doubling Season
    // out -- it doubles the counters placed and the tokens created). Keeping a vanilla 1/1 buys one
    // point of clock, once. Eating it buys +2 permanent clock plus two recurring bodies a turn,
    // which are themselves fodder. No board state makes the vanilla body the better half of that
    // trade, which is the "cannot be better" Rule 0b asks for.
    //
    // SUPERSEDED ON ONE POINT (2026-09-23, same day): "Sporecrown searched, Sporesower exempt" is
    // NOT EXPRESSIBLE. A devour count takes a PREFIX of DevourRankOrder, which defers the scaling
    // lord hardest -- Sporecrown (rank 1002) sits ABOVE Sporesower (rank 4), so reaching the lord
    // means eating the 4/4 first. The USER reopened it rather than have the ranking bent for one
    // deck: *"It is possible that both should be exempt or possibly that both should be searched.
    // We can test it out."* Both of THOSE are prefixes. Measured (Round 10d): searching both is
    // lossless on 600 games; exempting both costs a turn on 8 of 480 held-out games for a further
    // 3.2% of wall. Hence the default searches both, and MTG_FUNGUS_DEVOUR_BIG_EXEMPT keeps the
    // other mode measurable.
    //
    // AND ONE ADDITION: BEASTMASTER ASCENSION IS WHY A VANILLA 1/1 IS NOT ALWAYS FODDER. USER:
    // *"If we need x critters next turn, we should leave that many up."* Quest counters come from
    // DECLARED ATTACKERS and the anthem applies to the combat that crossed the threshold, so a body
    // eaten precombat is a counter removed from this combat -- repaid only as summoning-sick
    // Saprolings next upkeep. The reserve is counted over THIS turn and NEXT and no further
    // (*"since the turn after the sapros are active"*), from hand and battlefield only -- a library
    // copy is discounted as clairvoyance (*"I'm okay being slower in the clairvoyant draw of
    // beastmaster case"*). It ADDS rungs; it never caps the ladder.
    //
    // THE LAST UTOPIA MYCON IS SEARCHED, NOT KEPT. USER: *"I still think a single utopia mycon
    // should be searchable ... it becomes a very powerful source of mana the next turn. Since we
    // can sacrifice a bunch of the extra saprolings produced as needed."* Its value depends on the
    // size of the Saproling board next upkeep, which is itself a function of how many bodies THIS
    // devour ate -- so a rule either way prices a quantity the plan has not computed. Surplus
    // copies stay fodder: a second Mycon adds no mana the first cannot already make on a wide board.
    std::vector<int> DevourCountCandidates(const GameState& s, const CardDefinition& def,
                                           int own) const override;

    // ONLY MYCOLOTH DEFERS. USER 2026-09-23: *"Only Mycoloth should go in the second main in my
    // understanding. Everything else can be skipped."* + *"doing mycoloth in the second main is
    // important, because you want to attack with existing creatures and then sacrifice them."*
    //
    // Devour pays its cost as the creature ENTERS, so a pre-combat Mycoloth eats bodies that have
    // not attacked yet -- forfeiting their damage AND their Beastmaster quest counters. Post-combat
    // it eats the same bodies after they have swung: strictly more, in a goldfish where nothing
    // blocks. So the devour creature is Main2 and everything else is pinned Main1, which is both
    // the user's rule and the cheap one -- the base template classifier would otherwise send this
    // deck's sick 1/1 bodies to Main2 as well and pay for a second main it has no use for.
    //
    // Requires DeckUsesSecondMain to fire (devour is on that whitelist behind the same lever): the
    // filter only MOVES a cast, so without a post-combat main it would DELETE Mycoloth outright.
    // Both halves are gated on MTG_FUNGUS_M2_DEVOUR so the arm is one switch.
    //
    // ...BUT THE PIN IS NOT UNCONDITIONAL, and it was a defect that it ever was (USER 2026-10-13:
    // *"it should be playable before combat iff we have a haste provider"*, *"The problem is that
    // you would want to try it in both spots when haste is available"*). The argument above --
    // "post-combat eats the same bodies after they have swung: strictly more" -- holds only while
    // the fresh Mycoloth cannot attack. Give it haste and the pre-combat line gets the 4/4 plus
    // every devour counter swinging THIS turn, which a 16/16 makes decisive, and the ledger stops
    // being one-sided. So on a haste turn the answer is `Both` and the search decides; see
    // MTG_FUNGUS_M2_HASTE and FungusHasteRouteForEntrant.
    bool ClassifiesMainPhases() const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    bool SecondMainNeedsDeferredCast() const override;
    // ...and the THIRD cost arm: defer only where a real decision is being made. A projected future
    // turn inside a rollout is played by the greedy tail, which gains nothing from the split (it
    // devours whatever the ladder hands it either way) but pays a whole extra post-combat solve per
    // projected turn. Priced separately because AL measured this same hook's quality effect as a
    // REJECTION there (mixed semantics: filtered root candidates scored by unfiltered futures).
    bool PhaseFilterRootTurnOnly() const override;

    // USER-reviewed v3 order (2026-11-13): funding first, Season before token/counter
    // events, then each remaining cast in a named slot. The adventure and kicked
    // modes have their own slots even though they share a card with another mode.
    int CastOrderRank(const GameState&, const CardDefinition&) const override;
    int CastOrderActionRank(const GameState&, const Action&, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    const char* CastOrderTierName(int rank) const override;

    // Cleanup discard: THE USER'S BUCKETS (2026-09-24) + the gaps the USER settled 2026-10-09
    // (docs/design/fungus-cleanup-discard.md sections 5-6) -- MANA to 5 total counting the board
    // (<= 3 lands, <= 1 accelerator, the 5 includes it), ENABLERS 1 Doubling Season + 1 Beastmaster,
    // THREATS a mix around a core of one Sporecrown / Sporesower / Fungus 1-drop (Mycon preferred) /
    // Mycoloth. The Season and its param-keyed combo partners (devour, fade-counter tokens) are kept
    // TOGETHER above Beastmaster and the rest of the core unless the board + every kept mana card
    // cannot make 5 (integrator reading, 2026-10-09).
    // Behind MTG_FUNGUS_BUCKET_DISCARD (heurarm FUNGUS_BUCKET_DISCARD), default ON; =0 -> generic.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// CritterLifegain (mono-white "whenever you gain life" aggro: Soul Warden / Soul's Attendant /
// Auriok Champion / Daxos feeding Ajani's Pridemate / Voice of the Blessed / Archangel of Thune /
// Heliod, Sun-Crowned / Serra Ascendant, with Ocelot Pride as the token engine and ONE Ajani,
// Strength of the Pride -- the v2 list; v1, archived under decks/CritterLifegain/v1-thune4-basilica/,
// ran three Ajani). Exists FIRST for routing correctness:
// Ranger-Captain of Eos alone carries sac_creature_outlet (the Goblins signature) AND tutor_to_hand
// (the anti-lifegain signature) -- the recorded misroute class -- so the deck needs its own
// signature, OR-ed across the three lifegain-watcher params (Pridemate/Voice, Thune, Heliod), none
// of which any other deck sets. Its hooks: the walker-aware legend keep, same-turn walker
// activation, the mined watcher-first cast order, and the USER's cleanup-discard buckets.
// Everything else is Generic -- no narrowing, full search.
class CritterLifegainProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "CritterLifegain"; }
    // Legend rule, written for v1's three Ajani, Strength of the Pride: keep the copy with the MOST
    // loyalty (tie: the one that can still activate this turn, then the oldest). On the v2 list (one
    // Ajani) it only ever sees Heliod x2, both at loyalty 0, which falls through to keep-oldest.
    // Tried as the generic
    // default first and REJECTED there: fivecolour smoke d0 gi=15 moved 6->7 (the kept fresh
    // Bolas spent its +3 in main 2 on our own permanent and cost the winning cast), so the
    // refinement lives with the deck that wants it. MTG_LEGEND_KEEP_LOYALTY=0 restores oldest.
    int LegendKeepIndex(const GameState&, int, const std::vector<int>&) const override;
    // The USER's cleanup-discard design (2026-10-09, docs/design/critterlifegain-discard-policy-
    // proposal.md "CritterLifegain: SETTLED", Angels-style): MANA (3 lands counting the board, 4 while
    // holding a 4+ drop) / ENABLERS (watchers, 2 counting the board) / CREATURES (payoffs, Ocelot
    // Prides, Ranger-Captain, Ajani; variety first), interleaved keep ladder, every hand card named.
    // MTG_CRITTER_BUCKET_DISCARD (default ON; =0 -> GenericProvider::CleanupDiscardCandidates).
    // Payoff slots fill from the hand (USER 2026-10-10: creature quotas do not net the board); inside
    // the USER tiers the order is EV = discard_dist CastFactor x value (MTG_DISCARD_DIST_MODEL).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // False while the buckets AND the distance model are on: the core lands feed the payoffs' EV and
    // the tail sheds land 3 before the payoffs it priced. Re-rank per shed.
    bool CleanupDiscardShedStable() const override;
    // Same-turn "cast Ajani + activate" plan variants (see DecisionProvider). DEFAULT ON here;
    // MTG_WALKER_CAST_ACTIVATE=0 restores the cast-only enumeration for the A/B.
    bool SearchesWalkerCastActivation() const override
    { return EnvOn("MTG_WALKER_CAST_ACTIVATE", true); }
    // THE USER-SETTLED TOTAL CAST ORDER (2026-10-14; MTG_CRITTER_ORDER, heurarm CRITTER_ORDER,
    // DEFAULT ON). Every hook below reads card PARAMS, never names; the full order, the reasoning
    // and the measurement are in docs/design/critterlifegain-cast-order-2026-10-14.md:
    //   land > enter-WATCHERS (Soul Warden, Soul's Attendant, Auriok Champion, Daxos) > TEAM payoff
    //   (Archangel of Thune) > UNIT payoffs, more white pips first (Voice of the Blessed, then Ajani's
    //   Pridemate) > the walker cast carrying its PRIDEMATE-TOKEN loyalty ability (Ajani -2) > the
    //   DEVOTION god (Heliod, placed by ArrangeCastOrder) > other BODIES (Ocelot Pride, Serra
    //   Ascendant, Ranger-Captain of Eos) > the walker cast for its +1 or with no activation > the
    //   rest (Unexpectedly Absent). Within a slot: cheapest first, then by NAME (CastOrderTiesByName).
    //   THE FLIP (draft section 3): with 2+ more watchers than payoffs on the board and no team payoff
    //   there, the payoff block (Thune, Voice, Pridemate, Ajani -2, Heliod) moves ahead of the new
    //   watchers. MTG_CRITTER_ORDER=0 restores the 2026-09-08 mined order (MTG_CRITTER_WATCHER_ORDER:
    //   watchers 8, Pridemate/Voice 9, Generic for the rest) byte-for-byte.
    int CastOrderRank(const GameState&, const CardDefinition&) const override;
    // Heliod's range runs to the end of the creature block (ArrangeCastOrder walks it there), so a
    // breakpoint inside that range never condemns it as already passed.
    int CastOrderRankLatest(const GameState&, const CardDefinition&) const override;
    // The Ajani split: a cast whose loyalty_ability makes the Pridemate token ranks right after the
    // unit payoffs; +1 and the plain cast keep the walker's late slot.
    int CastOrderActionRank(const GameState&, const Action&, int rank) const override;
    // The total order (rank, then name) at every apply site, then Heliod's devotion walk.
    void ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    bool CastOrderTiesByName() const override;
    const char* CastOrderTierName(int rank) const override;
    // Single-main deck (uses_second_main=no): every cast is a main-1 cast (play-inert; the report
    // stops showing m2 for Serra Ascendant and Heliod).
    std::optional<MainPhase> MainPhaseOverride(const GameState&, const CardDefinition&) const override;
    // Heliod's two-way case is SEARCHED (FIRST vs after the creatures): the cast-ordering expansion
    // is opened for this deck, and CastOrderingCandidates offers the two orderings ONLY for a plan
    // in that case (canonical = after the creatures first); every other plan is left untouched.
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
    // Diagnostic (MTG_USER_ORDER_TRACE): Heliod's placement case and the flip, per realised list.
    std::string CastOrderTraceNote(const GameState&, const std::vector<Action>&,
                                   const std::vector<int>&) const override;
};

// LifegainHeliodCombo (2026-10-27) -- mono-white "whenever you gain life" aggro sharing the CritterLifegain
// shell (Soul Warden / Soul's Attendant / Auriok Champion into Ajani's Pridemate / Voice of the Blessed /
// Serra Ascendant / Ajani, Strength of the Pride), plus the Heliod, Sun-Crowned + Walking Ballista combo,
// Martyr of Sands, Abiding Grace and Emeria, the Sky Ruin. The USER asked for its own provider ("even if it
// is a derived or something of that nature"). It DERIVES FROM CritterLifegainProvider because that is what
// the list ROUTED TO before this class existed (Pridemate / Voice / Heliod set the critter signature) --
// the analyze-deck 4a rule: derive from what the deck actually routes to, never from a thematically related
// provider it did not ride. So every CritterLifegain judgement hook (the USER-settled total cast order, the
// cleanup-discard buckets, the walker-aware legend keep, same-turn walker activation, Heliod's searched
// two-way placement) is inherited byte-for-byte; the cast order and the discard buckets are the USER's to
// settle for THIS deck (disclosed in docs/design/analysis-LifegainHeliodCombo.md, not decided here).
// USER on the combo: "the deck often wins without the combo. It is not that reliant on it" -- "(but when
// the combo is the right line we should take it nonetheless)". The combo is found by the search as an
// execution-verified PingLoop action (SpellEffects.h) that exists only while the loop is live. The deck's own
// cast order, Martyr placement, Ballista X / activation rules and discard rule are the USER's (reviewed
// 2026-10-28; docs/design/lifegainheliodcombo-order-and-discard-proposal.md).
// Its own hooks: Abiding Grace's dominance folds (LifegainGraceFolds, MTG_GRACE_RETURN_DOMINATES).
class LifegainHeliodComboProvider : public CritterLifegainProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat is NOT the only route to the opponent's "
               "life: Walking Ballista pings (counter reach, post-combat finish) and the Heliod lifelink "
               "loop deal unbounded non-combat damage, so any winless bound must price ping reach and treat "
               "a live loop as a kill." }; }
    const char* Name() const override { return "LifegainHeliodCombo"; }
    // Abiding Grace: the deck-pool folds (B1 return dominates gain-1 while an unfiltered enter-lifegain
    // watcher is out; B4 identical-behaviour cards are one option). Proven for THIS pool only -- see
    // LifegainGraceFolds. MTG_GRACE_RETURN_DOMINATES=0 restores the ordering-only base list.
    void GraceOptions(const GameState& s, int controller, std::vector<int>& opts) const override;
    // Walking Ballista's face pings, narrowed with THIS pool's argument (MTG_LHC_PING_PRUNE, default ON):
    // a non-lifelinked main-phase face ping is dropped. Creature targets keep the generic kill count.
    std::vector<int> CounterPingCounts(const GameState& s, const Permanent& source, int target,
                                       int max_counters) const override;
    // Heliod's counter onto a one-counter Ballista whose loop it turns on (MTG_LHC_BUMP_TARGET, default
    // ON); -1 (the generic pick) otherwise.
    int LifegainCounterTarget(const GameState& s, int controller) const override;
    // ---- The USER-reviewed rules of 2026-10-28 (docs/design/lifegainheliodcombo-order-and-discard-proposal.md),
    // one lever each, every one =0 -> the inherited CritterLifegain behaviour.
    // The cast order (MTG_LHC_ORDER): Abiding Grace first, Martyr first when it enables Serra Ascendant else at
    // the head of the bodies, Ranger-Captain first body, Walking Ballista right after Heliod and never before it.
    int  CastOrderRank(const GameState&, const CardDefinition&) const override;
    int  CastOrderRankLatest(const GameState&, const CardDefinition&) const override;
    int  CastOrderActionRank(const GameState&, const Action&, int rank) const override;
    void ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                const std::vector<Action>& reorder,
                                std::vector<std::vector<int>>& out) const override;
    const char* CastOrderTierName(int rank) const override;
    // Martyr of Sands' reveal PINNED, not searched (MTG_LHC_MARTYR_PIN / MTG_LHC_MARTYR_SERRA).
    bool RevealOutletPinned() const override;
    int  RevealOutletPin(const GameState& s, const std::vector<Action>& plan_actions) const override;
    int  ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // Walking Ballista: X is the max the plan leaves, or the loop's reserve (MTG_LHC_BALLISTA_X); its {4} and
    // its pings wait until they can make lethal (MTG_LHC_BALLISTA_WAIT; pings: CounterPingCounts above).
    bool XCastBelowMax(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                       int j, int pool_total) const override;
    std::vector<int> ManaSinkActivationCounts(const GameState& s, const Permanent& source,
                                              PermAbilityMode mode, int max_affordable) const override;
    // The cleanup-discard rule (MTG_LHC_BUCKET_DISCARD): CritterLifegain's ladder + the partner-gated COMBO bucket.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// SelesnyaLifegain (GW "whenever you gain life" ramp-into-fatties: Wellwisher / Blighted Steppe /
// Blossoming Sands / Feed the Clan / Verdant Sun's Avatar generating the life, Ageless Entity and
// Nykthos Paragon converting it into +1/+1 counters, Accomplished Alchemist converting it into
// mana, Genesis Wave and Craterhoof Behemoth closing). Exists FIRST for routing correctness, and it
// had to clear TWO existing signatures, not one:
//   * `stompy` -- Craterhoef's etb_team_pump_per_creature AND Elvish Archdruid's creature-side
//     mana_per_creature_subtype EACH set it alone, so this deck rode StompyProvider from the moment
//     its first card was implemented, inheriting another deck's cast order and cleanup-discard
//     buckets. Measured, not theorised: provider_audit reported Stompy for this decklist.
//   * `critter` -- the mono-white lifegain deck's signature, which a naive modelling of Ageless
//     Entity ("put that many +1/+1 counters on this creature") or Nykthos Paragon ("...on each
//     creature you control") would have set via lifegain_self_counters /
//     lifegain_each_own_creature_counters. Avoided at the SOURCE as well as here: both cards got
//     their own explicit `*_that_many` params instead of the legacy ints, so the critter signature
//     is never set in the first place. Belt and braces, because the two mitigations fail
//     differently -- a future card reaching for the legacy int would be caught by this branch.
// That is the archetype-NEUTRAL-param misroute class, now on its eighth and ninth occurrences
// (Mirrorwing, StompySurprise, Minotaur, Dragons, Melira Pod, Pirates, Knights, + these two).
//
// Signature = OR-ed across NINE params from EIGHT different cards, every one new in the 2026-09-29
// onboarding and carried by no other card in cards.json, so no single deckbuilding swap can
// silently lose the routing. Deliberately EXCLUDES the archetype-neutral terms this deck also
// carries: own_creature_enters_lifegain_toughness and creature_enters_includes_self (Righteous
// Valkyrie and Vaultborn Tyrant already carry them -- keying on those would capture Angels),
// etb_lifegain / etb_bounce_land (gain-lands and Karoos are staples of many decks),
// mana_per_creature_subtype / mana_per_creature_count_all (Elf-ramp staples -- that is precisely
// the term that mis-captured this deck into Stompy), and etb_team_pump_per_creature (Craterhoof is
// a green finisher any list may add -- the Lightning Greaves exclusion).
//
// Held NO judgement hook until 2026-10-09: an EMPTY DeckProvider derivation, so every heuristic was
// byte-for-byte the Generic one and play-neutral by construction (verified by smoke play-changed=0).
// Its FIRST judgement hook is the USER-settled cleanup-discard buckets declared below
// (MTG_SELESNYA_BUCKET_DISCARD, default ON; =0 restores the Generic ranking exactly). Deriving from
// CritterLifegainProvider or StompyProvider was considered and REJECTED -- the skill forbids deriving
// from a thematically related deck's provider, because that imports unmeasured narrowing, which is
// the very thing this class exists to undo. Candidates for its next hooks, all deliberately left
// UNMEASURED for now and disclosed in Stage 6a: Accomplished Alchemist's ManaSourceRank (tap the
// life-scaled dork LAST, since its yield can only grow within the turn), a CastOrderRank putting
// the lifegain ENGINE (Verdant Sun's Avatar) before the PAYOFFS (Ageless Entity / Nykthos Paragon)
// the way CritterLifegainProvider's measured order does, LifegainCountersSpendCount (the Paragon's
// once-each-turn "you may" -- the greedy default's one systematic loss is a 1-life gain-land
// eating all four uses on a big-gain turn), and Genesis Wave's pass-2 trigger ORDER.
class SelesnyaLifegainProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? Note this deck answers NO to the second half -- Craterhoof Behemoth grants itself haste and Wirewood Lodge untaps an Elf -- so a winless-this-turn bound must price a same-turn Craterhoof (team +X/+X where X is the creature count) and the Lodge's extra activation. See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "SelesnyaLifegain"; }

    // Cleanup discard: THE USER-SETTLED buckets (2026-10-09, docs/design/
    // selesnyalifegain-discard-policy.md) -- LANDS 3 counting the board (two W sources while holding
    // a Paragon; a dead Sanctuary first), ELVES as the primary mana toward the mana target (Priest >
    // Archdruid > Llanowar = Mystic > Alchemist), LIFEGAIN 1 while a lifegain payoff is held or in
    // play, PAYOFFS 2 + a soft 3rd ranked by castability x enablement (ties Bogbeast > Paragon >
    // Craterhoof > Ageless > Avatar; Genesis Wave only with 8+ mana within 2 turns). Behind
    // MTG_SELESNYA_BUCKET_DISCARD (heurarm SELESNYA_BUCKET_DISCARD), default ON; =0 -> generic.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // FALSE while that policy is on: "held" is read literally (an unreachable Paragon in hand still
    // keeps its Feed the Clan), so shedding one card can change the answer for another -- the engine
    // re-asks after every shed. TRUE under the =0 hatch (the Generic ranking is prefix-stable).
    bool CleanupDiscardShedStable() const override;
};

// ==== THE SHARED ELVES BASELINE: ElvesBaseProvider -- ONE BODY OF CODE, TWO DECKS =================================
// ElvesBaseProvider holds every Elves judgement hook: the scaling-sink rule (PlanListAdmitAt -> ElvesScalingAdmit),
// Genesis Wave's X menu (XCandidates) and put policy (GenesisWavePutPicks), the tap order (ManaSourceRank) and the
// cleanup-discard buckets. TWO thin deck providers derive from it and add ONLY their name, their certificate and
// (in DetectDecisionProvider) their routing signature: ElvesProvider (decks/Elves) and WellwisherElvesProvider
// (decks/Wellwisher Elves). USER 2026-12-06: "Maybe it would be preferable to have some shared baseline code rather
// than just inheriting one from the other. That way it would be obvious if you are changing both."
// SO: A CHANGE TO ANY HOOK OF ElvesBaseProvider CHANGES BOTH DECKS' PLAY, and every MTG_ELVES_* lever switches both.
// Measure both decks before adopting one, and re-derive the POOL arguments below (the put-all dominance fold, the
// Wave X cap's "nothing adds to the library / reads X") against BOTH lists. A hook that should differ per deck goes
// on that deck's own subclass, never as a deck-name branch in here.
//
// ELVES (mono-green Elf ramp into stacked lords + scaling mana sinks; onboarded 2026-11-26,
// docs/design/analysis-Elves.md). Its OWN provider (Stage 4a). Before this branch the deck rode
// SelesnyaLifegainProvider: Genesis Wave's reveal_x_put_permanents is a term of the `selesnya`
// signature. So it DERIVES FROM SelesnyaLifegainProvider -- what it routed to -- and inherits every
// judgement hook byte-for-byte, INCLUDING SelesnyaLifegain's USER-settled cleanup-discard buckets
// (Elves as primary mana, Genesis Wave as a payoff); disclosed in the ledger, kept until this deck's own
// discard rule is settled.
//
// Signature (DetectDecisionProvider, `elves`): params of SEVEN different cards, each carried by no
// other card in cards.json (checked 2026-11-26): Joraga Warcaller's lord_per_own_plus_counter,
// Immaculate Magistrate's tap_target_counters_per_subtype "Elf", Allosaurus Shepherd's team_base_pt
// (subtype Elf), Leaf-Crowned Visionary's cast_subtype_pay_draw_cost, Marwyn's mana_per_own_power, and
// multikicker_cost / squad_cost ONLY on an Elf card (the bare mechanic params would capture any deck that
// adds Everflowing Chalice, a colourless multikicker staple).
//
// THE USER'S SCALING-SINK RULE (2026-11-26, verbatim): "There are multiple scaling effects like Genesis
// Wave's X and Joraga Warcaller, but generally you want to pick just one of those and scale it up fully,
// minus perhaps a few 1-mana producing attackers. So there might be a couple different relevant options,
// (i.e. do I tap this Llanowar Elves to scale it further or keep it as an attacker, which can either be
// searched or heuristically pruned depending on the situation) but we shouldn't try every possibility."
// Built as a PLAN-LIST restriction (PlanListAdmitAt) plus Genesis Wave's X menu widened to every X
// (XCandidates) so "Wave for the rest after the plan's other casts" exists to be kept; the rule, the
// hold-back count and the lines it can miss are at ElvesScalingAdmit in the .cpp. MTG_ELVES_SCALING_PRUNE
// (heurarm ELVES_SCALING_PRUNE, default ON; =0 -> every count and split searched); MTG_UNPRUNED, and
// MTG_UNPRUNE=replicate (the multikick count gate) or =xspell, lift it; human play never sees it.
bool ElvesScalingPruneOn();
// MTG_ELVES_CAST_ORDER (heurarm ELVES_CAST_ORDER): the shared Elves cast order (ElvesBaseProvider::ArrangeCastOrder).
// The default is PER DECK: ON for Wellwisher Elves (met the adoption bar 2026-12-06), OFF for Elves; =0/=1 pins both.
bool ElvesCastOrderOn(bool wellwisher);
// The order ladder's payability projection (see the .cpp): does `order` (indices into `acts`, hand casts) pay in full,
// cast by cast, on this board -- scaled dorks tapped LAST at their grown count, a hasted (Concordant Crossroads) mana
// creature joining the sources as it resolves? -- and then the line's trailing activations (the non-cast actions of
// `acts` that `order` does not place), with a Wirewood Lodge's untap burst re-tapping the largest scaled dork? -1 unknown (an action or cost the walk does not model), 0 no, 1 yes.
int ElvesOrderPays(const GameState& s, const std::vector<Action>& acts, const std::vector<int>& order);
// THE ENGINE PAY CHECK (MTG_ELVES_ENGINE_PAY, default ON under the cast order): the line `acts`, its casts realised in
// `order`, applied on a COPY of `s` through the engine's own plan apply (TurnSolver::ApplyPlan: the whole-turn
// prepay, the shared payer, the pay-draw pins, the trailing activations and the Wirewood Lodge untap) -- the number
// of the line's steps the apply DROPS (a cast it could not pay, an activation it could not pay or whose {T} a cast's
// payment took). Memoised per (board, line, order). Diagnostic and test use; the ladder calls it itself.
int ElvesOrderShortfall(const GameState& s, const std::vector<Action>& acts, const std::vector<int>& order);
bool ElvesEnginePayOn();
// Genesis Wave's X menu capped at max(library, largest library permanent MV) -- see ElvesProvider::XCandidates.
bool ElvesWaveXCapOn();
// The rule itself, a free function so a unit test can drive it with an explicit phase.
void ElvesScalingAdmit(const GameState& s, bool is_pre_combat,
                       const std::vector<DecisionProvider::PlanView>& plans, std::vector<char>& admit);
// The hold-back band: every untapped mana creature of ours that can attack this turn (pre-combat only), with its
// live one-tap yield; ElvesHoldBackMana is the mana leaving all of them untapped frees (scaled yields grown by the
// plan's other Elf casts).
struct ElvesHoldBackSource { int yield = 0; bool scaled = false; };
std::vector<ElvesHoldBackSource> ElvesHoldBackSources(const GameState& s, bool is_pre_combat);
int ElvesHoldBackMana(const std::vector<ElvesHoldBackSource>& src, int plan_elf_casts);
// The mana holding back only the UNSCALED attack-capable dorks frees (Llanowar / Mystic: the entries with scaled =
// false). Read only by the chosen census (its `normal` category: top - h_normal).
int ElvesHoldBackNormalMana(const std::vector<ElvesHoldBackSource>& src);
// MTG_ELVES_CHOSEN_CENSUS=1 (DIAGNOSTIC ONLY): the executor's chosen main-phase plan, classified (see the .cpp).
void ElvesChosenCensus(const GameState& s, const void* chosen_plan, bool is_pre_combat);   // a TurnSolver::Plan (PlanView's convention)
// THE SHARED BASE (see the banner above): abstract -- Certificate() and Name() belong to each deck's subclass.
// Everything declared here is BOTH decks' play.
class ElvesBaseProvider : public SelesnyaLifegainProvider
{
public:
    // RE-ABSTRACTED (pure again) so the base can never be routed to, and can never silently hand SelesnyaLifegain's
    // name or certificate answer to a deck: each derived deck must answer both itself (provider_audit.py treats a
    // class declaring `Certificate() const override = 0` as a shared ABSTRACT base, not a deck).
    CertStance Certificate() const override = 0;
    const char* Name() const override = 0;
    // Genesis Wave: every X 1..max (the base gives max only, which leaves no Wave in a plan that also casts
    // something). The plan-list rule below keeps, per plan, the X the rest of the plan leaves.
    std::vector<int> XCandidates(const GameState& s, const CardDefinition& def, int max_affordable) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmitAt(const GameState& s, bool is_pre_combat, const std::vector<PlanView>& plans,
                         std::vector<char>& admit) const override;
    // The scaling rule groups plans by everything but the counts, and every sub-decision axis fans the count
    // variants of one line identically (an axis reads the casts, the board and the hand, never a kick count or
    // Wave X), so the rule's verdict on an axis variant is its verdict on the base: apply it before the fan too.
    // A memory bound (see the base hook); play-neutral by that argument and measured digest-identical.
    bool PlanListFilterBeforeAxes(const GameState&) const override { return true; }
    bool PlanListAdmitReadsLazyViews(const GameState&) const override { return true; }   // ElvesScalingAdmit: CopyPlanView
    // MTG_ELVES_TAP_ORDER (default ON, =0 hatch): what a payment preserves -- attackers on a sink turn; see the .cpp.
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // THE ELVES CAST ORDER (USER 2026-12-06, the USER-REVIEWED LIST; MTG_ELVES_CAST_ORDER, heurarm ELVES_CAST_ORDER --
    // see the .cpp): one shared list, one item per line, as DATA (kElvesUserOrder) with per-deck applicability, plus
    // the two "ideal, else earliest payable" ladders -- Marwyn first if the line can pay for her there, else as soon
    // as it can; with Concordant Crossroads, the scaled dorks earlier when cheapest-first cannot pay the line.
    // Placement + the ladders are ArrangeCastOrder; a card's rank is ElvesOrderKey; ability items rank the trailing
    // activation pass (ActivationOrderRankForAction).
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions, std::vector<int>& order) const override;
    bool PayDrawSourceGoesAheadOf(const GameState& s, const Action& a) const override;   // the 1-mana Elves (lines 2-4)
    int  ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // ONE ITEM PER LINE: `rank` = the USER's line number x 10 (lower = earlier); `ability` = the card's board
    // activation (the trailing pass), not its cast; `decks` = the decks the line applies to (kElvesDeckE / W).
    static constexpr unsigned kElvesDeckE = 1u, kElvesDeckW = 2u;
    struct ElvesOrderItem { const char* name; int rank; bool ability; unsigned decks; };
    static const std::vector<ElvesOrderItem>& ElvesExplicitOrder();
    // Which deck this provider is (kElvesDeckE / kElvesDeckW): selects the list lines that apply.
    virtual unsigned ElvesDeckBit() const = 0;
    // The cast-order key of one cast (the list's rank; an unlisted card by its cost band). Exposed for the unit tests.
    int ElvesOrderKey(const GameState& s, const Action& a) const;
    // The USER's cleanup-discard buckets (2026-11-27: "a discard policy that just buckets mana and threats", amended:
    // "feel free to add more mana as long as we have 1-2 scaling threats"): DEAD first; with a scaling threat (a mana
    // sink) in hand keep the best 2 sinks and favour MANA over every other threat; with none keep up to 3 threats
    // ahead of the mana past the land floor + 2. MTG_ELVES_BUCKET_DISCARD (default ON); =0 restores the inherited
    // SelesnyaLifegain buckets. Prefix-stable while on (see the implementation note).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // The buckets' PER-LIST card classification (USER 2026-12-06: "The approximate idea of the discard heuristic is
    // probably okay, but we will likely need to make some tweaks, at the minimum for new cards."): the shape above is
    // shared; a threat's value rank (higher = kept longer, 0 = a plain body shed first) and whether it is a SCALING
    // threat are each list's own. Defaults = decks/Elves' readings (ElvesThreatValue / ElvesScalingThreat in the .cpp).
    // Must stay prefix-stable inputs: a pure function of the card definition.
    virtual int  DiscardThreatValue(const CardDefinition& d) const;
    virtual bool DiscardScalingThreat(const CardDefinition& d) const;
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): Genesis Wave's put subset. THIS DECK'S POLICY IS
    // "PUT EVERY LEGAL REVEAL", a SOUND DOMINANCE FOLD for this pool, not a judgement (2026-11-26, the coordinator):
    // an unpicked reveal is MILLED, and every permanent card in the Elves list is weakly better on the battlefield --
    // a land (Forest, Cavern of Souls, Wirewood Lodge: no drawback, none bounces), an Elf creature (no enter-trigger
    // that destroys or sacrifices one of ours, no upkeep cost; every put Elf feeds Marwyn's counter and the scaled
    // dorks' counts), or Concordant Crossroads. A duplicate legend (Marwyn, Ezuri) dies to the legend rule, which keeps
    // the OLDEST copy (EnforceLegendRule), so the put copy only ADDS: its entry still triggers the surviving Marwyn.
    // A second Crossroads: the world rule keeps one, the same state as "put one, mill the other". Nothing in the pool
    // prices a thinner library or punishes an own creature entering or dying. So no subset beats "all", and this
    // equals the engine's disclosed default on this pool (no etb_destroy_* creature) -- byte-identical play.
    // RE-DERIVED FOR THE WELLWISHER ELVES POOL (2026-12-06), which shares this hook: its permanents are Forest and
    // Wirewood Lodge (no drawback, none bounces) and Elf creatures only -- Llanowar / Fyndhorn Elves, Elvish Mystic,
    // Priest of Titania, Elvish Archdruid, Imperious Perfect, Taunting Elf, Elvish Clancaller, Wellwisher, Pelt
    // Collector (a put Elf can only GROW it), Joraga Warcaller (put unkicked: a 1/1 Elf lord with no counters, still
    // a body and an Elf for every count), Allosaurus Shepherd, Reclamation Sage (its ETB is an optional destroy
    // with no target in this pool) and the singleton legends Ezuri and Dwynen (one copy each, so no legend-rule
    // death). No enter drawback, no upkeep, nothing reads the library's size: "all" is still the weak dominator.
    // Re-derive if EITHER list gains a permanent with a drawback on entry. Human play still picks freely.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::GenesisWavePut; }
    std::vector<int> GenesisWavePutPicks(const GameState&, int, const std::vector<Card>& candidates, int) const override
    {
        std::vector<int> all(candidates.size());
        for (std::size_t i = 0; i < all.size(); ++i) { all[i] = static_cast<int>(i); }
        return all;
    }
};

// decks/Elves -- a THIN deck provider over the shared ElvesBaseProvider: name + certificate only. Every judgement
// hook (and every inherited SelesnyaLifegain one) is the base's, so it is shared with WellwisherElvesProvider.
class ElvesProvider : public ElvesBaseProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through combat only (no "
               "burn, no drain), but a winless-this-turn bound must price the same-turn haste of Concordant "
               "Crossroads (every Elf cast this turn attacks), the lord stack read live (Clancaller / Visionary "
               "/ squad-copy lords, Joraga Warcaller's per-counter lord), Allosaurus Shepherd's 5/5 base set, "
               "Ezuri's repeatable +3/+3 at combat from leftover mana, Wirewood Lodge's untap and Genesis "
               "Wave's X-deep put of a whole board (with Crossroads, all of it attacks)." }; }
    const char* Name() const override { return "Elves"; }
    unsigned ElvesDeckBit() const override { return kElvesDeckE; }
};

// WELLWISHER ELVES (mono-green Elf ramp + lords + Wellwisher lifegain; onboarded 2026-12-06,
// docs/design/analysis-Wellwisher Elves.md) -- its OWN provider (Stage 4a), a THIN deck provider over the shared
// ElvesBaseProvider. Before it existed the list rode ElvesProvider (Joraga Warcaller's lord_per_own_plus_counter and
// multikicker-on-an-Elf, Allosaurus Shepherd's Elf team_base_pt set the `elves` signature), so deriving from the
// shared base is what it routed to, byte-for-byte: every hook below the banner -- the USER's scaling-sink rule, the
// tap order, the cleanup-discard buckets, the Wave X cap and put-all -- applies to this list BY INHERITANCE. Those are
// USER-owned policies settled for decks/Elves; for this list they are the default, not a decision (disclosed in the
// ledger as open USER decisions). The pool arguments (put-all, the X cap) were re-derived for this list (above).
//
// Signature (DetectDecisionProvider, `wwelves`, routed ABOVE `elves`): params of two different cards of this list,
// each carried by no other card in cards.json (checked 2026-12-06): Imperious Perfect's tap_token_cost making an ELF
// token, and Dwynen, Gilt-Leaf Daen's attack_lifegain_per_attacking_subtype "Elf". Deliberately EXCLUDES Pelt
// Collector (a green aggro staple: Stompy may run it), Wellwisher (SelesnyaLifegain runs it) and every card shared
// with decks/Elves. NOTE: an Elves list that adds Imperious Perfect or Dwynen would route HERE -- re-check routing
// (test_pirates_provider.cpp's every-deck table pins both) whenever either list changes.
class WellwisherElvesProvider : public ElvesBaseProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through combat only (no "
               "burn, no drain), but a winless-this-turn bound must price the lord stack read live (Imperious "
               "Perfect, Dwynen, Elvish Clancaller, Elvish Archdruid, Joraga Warcaller's per-counter lord), "
               "Imperious Perfect's token bodies, Pelt Collector's counters, Allosaurus Shepherd's 5/5 base set, "
               "Ezuri's repeatable +3/+3 at combat from leftover mana, Wirewood Lodge's untap and Genesis Wave's "
               "X-deep put of a whole board." }; }
    const char* Name() const override { return "WellwisherElves"; }
    unsigned ElvesDeckBit() const override { return kElvesDeckW; }
    // This list's discard classification (a DRAFT for the USER; the reasons per card are in the .cpp): Pelt Collector
    // is a rank-1 threat (it grows), not a plain body; every other card keeps the shared reading.
    // MTG_WWELVES_DISCARD_DRAFT (default ON; =0 -> decks/Elves' reading, the A/B arm).
    int DiscardThreatValue(const CardDefinition& d) const override;
    // Wellwisher's "{T}: You gain 1 life for each Elf on the battlefield" is FOLDED out of the autonomous menu (a
    // SOUND dominance fold for this pool; the argument is at the .cpp). MTG_WWELVES_WELLWISHER_FOLD (default ON; =0
    // restores it). Human play keeps it (CollectActions skips the restriction under HumanPlayActive).
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
};

// AccomplishedAlchemist (mono-green lifegain -> Accomplished Alchemist mana -> untappers -> Stroke of
// Genius at the opponent; Living Wish sideboard; onboarded 2026-10-18). Its OWN provider (Stage 4a).
// Before this branch the deck rode SelesnyaLifegainProvider: Accomplished Alchemist's
// mana_per_life_gained is a term of the `selesnya` signature (measured: test_pirates_provider pinned
// AccomplishedAlchemist -> SelesnyaLifegain at chunk A). So it DERIVES FROM SelesnyaLifegainProvider
// -- what it routes to today -- and is play-neutral by construction: every judgement hook, INCLUDING
// SelesnyaLifegain's USER-settled cleanup-discard buckets (CleanupDiscardCandidates /
// CleanupDiscardShedStable, MTG_SELESNYA_BUCKET_DISCARD), is inherited byte-for-byte. Those buckets
// were settled for ANOTHER deck's cards (Paragon / Ageless / Bogbeast / Genesis Wave roles keyed on
// params); for this list most cards fall into no role and shed by the keep-ladder tail. That is the
// one inherited narrowing the USER must see (disclosed in analysis-AccomplishedAlchemist.md) -- it
// is kept, not changed, until this deck's own discard rule is measured/settled.
//
// Signature = OR-ed params from different cards of THIS deck, each carried by no other card in
// cards.json (checked 2026-10-18): Stroke of Genius's draw_target_player (x4), Weather the Storm's
// storm. Chunk C2 adds the untappers' params (Crab Umbra, Staff of Domination, Galvanic Alchemist,
// Seedcradle Witch). Deliberately EXCLUDES mana_per_life_gained (shared with SelesnyaLifegain -- the
// term that captured it), Utopia Sprawl's land_aura_host_subtype (a green ramp staple), Elvish
// Harbinger's tutor_optional (Giant Harbinger / Forerunner carry it), Arbor Elf's
// mana_requires_land_subtype, and the sideboard (the scan is mainboard only).
//
// Tutor breadth: every name the candidate rule returns (no tutor width since 2026-11-22). Elvish
// Harbinger has five Elf names (Alchemist, Harbinger, Ezuri, Seedcradle Witch, Arbor Elf).
class AccomplishedAlchemistProvider : public SelesnyaLifegainProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through combat, "
               "Ezuri's +3/+3 Elf pump, Scholar of Athreos' drain and -- the deck's kill -- Stroke of "
               "Genius at the opponent (a deck-out, opponentdeck::ForcedDraw). A winless-this-turn bound "
               "must price the Alchemist's mana as life gained THIS turn (it rises mid-turn with every "
               "Nourish / Feed the Clan / Weather the Storm / Trufflesnout gain), the untap loops (Crab "
               "Umbra / Staff / Galvanic Alchemist / Seedcradle Witch -- unbounded at X >= 4 or 5), and "
               "Living Wish's sideboard reach." }; }
    const char* Name() const override { return "AccomplishedAlchemist"; }
    // Utopia Sprawl's colour: the SEARCHED axis is restricted to the colours this list can spend --
    // G (the deck), U (Stroke of Genius, Crab Umbra's untap, Galvanic Alchemist), W (Seedcradle Witch,
    // Scholar of Athreos' cast), B (Scholar's drain). Red has no consumer in the 75. A restriction,
    // never a pick: the search still branches over all four.
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                         const CardDefinition& def) const override;
    // THE CLOSED-FORM UNTAP LOOP (chunk C2b): the generic 1..3 counts PLUS kUntapLoopToNeed whenever
    // the untapper is aimed at a mana_per_life_gained creature, the loop is reachable (bootstrap
    // included -- UntapLoopNextOp, the resolver's own search) and it buys a payoff the board cannot
    // already pay for (UntapLoopWorthOffering). One more searched variant, never a replacement.
    std::vector<int> UntapActivationCounts(const GameState& s, const Permanent& source,
                                           const Permanent& target, int shape,
                                           int max_affordable) const override;
    // The loop's payoffs, sized against the post-loop float: Scholar of Athreos' drain to LETHAL
    // (the EldraziFlicker finish count) and Staff of Domination's draw TO FIND a payoff (the first
    // payoff card's depth, never the last card). Added to the generic 1..3, never replacing it.
    std::vector<int> ManaSinkActivationCounts(const GameState& s, const Permanent& source,
                                              PermAbilityMode mode, int max_affordable) const override;
    // Ezuri's main-phase pump to lethal, only while FLOATING mana funds it (see the base hook).
    std::vector<int> MainPhaseTeamPumpCounts(const GameState& s, const Permanent& source,
                                             int max_affordable) const override;
    // THE USER'S LIVING WISH BUCKETS (2026-10-20): "everything divides into buckets Mana, Accomplished
    // Alchemist, Lifegain, Untap, Wincon/Draw and we only need to search for buckets where our current
    // hand is lacking." A provider RESTRICTION of the wish's searched target axis (and an ORDER: the
    // buckets in the user's order); every admitted name is still a searched variant. Trufflesnout and
    // Eternal Witness are never offered. MTG_AA_WISH_BUCKETS (heurarm AA_WISH_BUCKETS), default ON;
    // =0 -> every legal sideboard name in sideboard order, exactly as before. Human play / MTG_UNPRUNED
    // (the Tutor gate) keeps the full list. See the .cpp for the reading of each bucket.
    std::vector<std::string> TutorCandidates(const GameState&, int, const CardParams&) const override;
    // HUMAN PLAY: mark the Living Wish / Elvish Harbinger rule's narrowed set as "searched" in the viewer, the AI pick
    // as "recommended" (USER 2026-11-11: "show which options are searched and the top one as the recommendation. That
    // way the user knows that, even if their preferred option is not "recommended", that it is picked up by the
    // search."). A badge only: the offered list and its order are untouched.
    bool TutorMarksSuggested(const CardParams& pp) const override;
    // THE COMBO OFF RULE TABLE (2026-10-20; USER: "We should use the combo off logic for this deck. It is
    // very much the type of deck that needs it."). Named conjunctions over board + hand inventory (+ the
    // sideboard Living Wish reaches), in the USER's three stages LIFE -> LOOP -> FINISH; exact (mana) via
    // the loop's own bootstrap search (UntapLoopBootOp). See the .cpp for every rule.
    bool ComboOffPossible(const GameState& s, int controller, std::string* rule) const override;
    // The mechanical untap-loop go-off (AlchemistComboRouteOffer / Apply) -- MTG_AA_COMBO_ROUTE.
    bool UntapLoopRouteEnabled() const override;
    // The search's COMBO OFF queries are ON for this deck by default (USER 2026-10-20).
    bool ComboOffSearchDefault() const override { return true; }
    // THE USER'S CLEANUP-DISCARD BUCKETS (2026-10-20): "You keep the best of each bucket and lands etc. for the
    // rest. Living Wish can fill any gaps and Staff can fill both." -- the wish rule's buckets (Alchemist,
    // Lifegain, Untap, Wincon/Draw), net of board, the best hand card of each owed bucket kept, a Wish per
    // remaining gap, MANA for the rest; spares shed first. ONE index (MTG_AA_DISCARD_FAN=1, testing only: the
    // whole order). MTG_AA_BUCKET_DISCARD (heurarm AA_BUCKET_DISCARD), default ON; =0 -> the inherited
    // SelesnyaLifegain policy. See the .cpp for the within-bucket orders.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // TRUE while the rule is on (no card's verdict reads a card that sheds before it); =0 -> Selesnya's answer.
    bool CleanupDiscardShedStable() const override;
    // THE PROPOSED DECK CAST ORDER (2026-10-21, MTG_AA_CAST_ORDER, heurarm AA_CAST_ORDER) -- DEFAULT OFF, pending
    // the USER's review: land drop, Living Wish, Utopia Sprawl, Wild Growth, Elvish Harbinger, Arbor Elf,
    // Accomplished Alchemist, Ezuri, Scholar of Athreos, Nourish, Feed the Clan, Trufflesnout, Brindle Boar,
    // Eternal Witness, Weather the Storm, Crab Umbra, Galvanic Alchemist, Seedcradle Witch, Staff of Domination,
    // Stroke of Genius; any unlisted card after them in its generic order. TOTAL (a tie between two different
    // cards falls to the name). Keyed on params through the AaIs* roles -- see the .cpp. =0 -> the generic tiers
    // (land Auras 5, creatures 10, other noncreatures 20), byte-identical. Five amendment arms, DEFAULT OFF:
    // MTG_AA_CAST_ORDER_AURAS_FIRST (Living Wish after the land Auras), _WISH_AFTER_LIFE (Living Wish after the
    // lifegain), _LIFE_FIRST (the lifegain right after the land Auras, then the Wish), _WEATHER_LAST (Weather the
    // Storm after the untappers), _WISH_LATE (Living Wish after Staff of Domination, before Weather / Stroke). One
    // arm read with the order OFF, DEFAULT OFF: MTG_AA_GENERIC_WEATHER_LAST (the generic tiers, Weather the Storm
    // then Stroke of Genius after every other card); MTG_AA_GENERIC_WEATHER_ONLY_LAST (the same, Weather alone --
    // Stroke keeps its generic tier).
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    int         LandDropCastOrderRank() const override;
    // THE USER'S WEATHER RULE (2026-10-22) -- MTG_AA_GENERIC_WEATHER_FLEX and MTG_AA_CAST_ORDER_V2, both DEFAULT
    // OFF: Weather the Storm is preferred LAST; when the list cannot pay with the untappers ahead of it without
    // tapping an Accomplished Alchemist before the list's last lifegain, the fewest untappers (latest first) move
    // to right after Weather, paid from the Alchemist's X. Judged by the exact order walk crediting the
    // Alchemist exactly (LifeScaledManaInOrderWalk). See the .cpp.
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    bool ExactOrderWalk() const override;
    bool LifeScaledManaInOrderWalk() const override;
    // THE ALCHEMIST TAPS LAST (MTG_AA_ALCH_TAP_LAST, DEFAULT ON; heurarm AA_ALCH_TAP_LAST; 2026-11-20, seed 12345681
    // T3). A life-scaled source (mana_per_life_gained) ranks behind every other mana source, the whole creature band
    // included: its yield can only grow within the turn, and once tapped its {T} is gone until an untapper pays for
    // it. Payment ORDER only (the standing mana-payment exemption); a cost that needs the Alchemist still taps it.
    // =0 -> the inherited rank. See the .cpp.
    int  ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // MTG_AA_CAST_ORDER_V2: ONE list of casts and board activations (kAaV2List; USER-amended 2026-11-18: Scholar of
    // Athreos's cast at the finish, before its drain); Stroke of Genius at the opponent after every setup cast; the
    // board activations life -> untap loop (cheapest first) -> finish -> combat pumps.
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    int  ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // THE UMBRA GOES ON THE ALCHEMIST (USER 2026-11-20: "Just have a heuristic specific to the deck and we are
    // done. Obviously in this deck Accomplished Alchemist is the target."). An Aura that untaps its host
    // (untap_enchanted_cost: Crab Umbra) ranks a life-scaled mana creature (mana_per_life_gained: Accomplished
    // Alchemist) first whenever one is a legal host -- on our battlefield or cast earlier in the same plan; the
    // USER's 2026-10-06 ranking decides otherwise. MTG_AA_UMBRA_HOST (DEFAULT ON; =0 -> the generic ranking).
    bool RanksCreatureAuraHosts() const override;
    int  CreatureAuraHostRank(const GameState& s, const CardDefinition& aura, const CardDefinition& host) const override;
};

// Landfall (mono-green ramp into landfall payoffs with a red splash: Avenger of Zendikar, Primeval
// Titan, Rampaging Baloths, Omnath, Phylath, Khalni Heart Expedition, Courser of Kruphix, Genesis
// Wave; onboarded 2026-10-15). Its OWN provider from day one (Stage 4a). Without it the deck is the
// ELEVENTH instance of the archetype-neutral misroute class: Genesis Wave's reveal_x_put_permanents
// alone sets the SelesnyaLifegain signature, which was "carried by NO other card" until this list
// ran two Waves. SelesnyaLifegainProvider is an EMPTY DeckProvider derivation, so this one is too --
// play-neutral by construction (every judgement hook is the Generic one); what it adds is a place
// for a certificate and a name in scripts/provider_audit.py.
// NivMizzetCombo (Niv-Mizzet draw/ping loop: Curiosity / Tandem Lookout on a Niv + any draw;
// onboarded 2026-10-17). Its OWN provider from day one (Stage 4a): before this the deck rode
// GenericProvider (the NivMizzetCombo pin in test_pirates_provider.cpp). An EMPTY DeckProvider
// derivation (== Generic behaviour) -- play-neutral by construction; no judgement is added here until
// one is measured (cast order / discard buckets are the USER's to author).
class NivMizzetComboProvider : public DeckProvider
{
public:
    // Preordain's scry follows the USER's buckets alone (ScryKeepOnTop below), not a searched twin: USER 2027-01-01, "why do
    // we not want to prune them?". Costs +0.075 turns/game with the library visible (600 pairs, se 0.014) for 0.59x the work.
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through combat (the "
               "4/4 and 5/5 flying Nivs, 2/1 Lookouts and Generator Servants) AND off every draw: each "
               "card drawn with a Niv out deals 1 per Niv, and a Niv carrying Curiosity or paired with a "
               "Tandem Lookout turns ANY draw into a loop bounded only by the library. A winless-this-turn "
               "bound must price combat plus every draw source this turn (the draw step, cantrips, "
               "Brainstorm's 3, Firemind's {T}, Parun's cast triggers incl. a self-Remand) times the "
               "Nivs out, and must call a live loop lethal whenever the library holds at least the "
               "opponent's remaining life." }; }
    const char* Name() const override { return "NivMizzetCombo"; }
    // The USER's bucket categories (2026-10-22), one classifier shared by three consumers (see the
    // NivMizzetCombo block in DecisionProviders.cpp): Preordain's keep/bottom and Ponder's
    // keep/shuffle + order (MTG_NIV_CANTRIP_RULES), Ponder's search prune to that pick
    // (MTG_NIV_PONDER_SINGLE), and the cleanup discard (MTG_NIV_BUCKET_DISCARD). The rules and the bucket
    // discard are ADOPTED DEFAULT ON (2026-10-23); PONDER_SINGLE stays OFF.
    bool ScryKeepOnTop(const GameState& s, const Card& top_card) const override;
    int SituationalCardRank(const GameState& s, const Card& card) const override;
    bool KeepReorderTop(const GameState& s, const std::vector<Card>& top) const override;
    TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                      LookKind kind, int keep_decision) const override;
    bool ReorderSingleCandidate(const GameState& s) const override;
    // Ponder searched as keep-in-the-rule's-order vs shuffle (MTG_NIV_PONDER_KEEP_SHUFFLE, ADOPTED DEFAULT ON).
    bool ReorderKeepShuffleOnly(const GameState& s) const override;
    // Brainstorm's put-back by the same buckets (MTG_NIV_BRAINSTORM_RULE) and its one-option prune
    // (MTG_NIV_BRAINSTORM_SINGLE). Both ADOPTED DEFAULT ON (2026-10-23), inert unless MTG_NIV_CANTRIP_RULES is on.
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;
    bool PutBackRankingPerCard(const GameState& s) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // Tandem Lookout pairs only with a Niv (MTG_NIV_LOOKOUT_NIV_ONLY, DEFAULT OFF): an ORDER of the
    // pairing default; the searched twin inverts it (see the definition).
    int SoulbondPartner(const GameState& s, int controller, const Permanent& source,
                        const std::vector<int>& candidate_bf_indices) const override;
    // ...and the USER's pairing rule (MTG_NIV_LOOKOUT_RULE2, DEFAULT OFF): which boards prune the twin.
    bool SoulbondTwinPruned(const GameState& s) const override;
    // The USER's Generator Servant rule (2026-10-22; MTG_NIV_SERVANT_FIREMIND_ONLY, DEFAULT ON): a
    // Servant sacrifice the line does not need for mana is searched only beside a Niv-Mizzet, the
    // Firemind cast. See the .cpp.
    bool SacForManaOnlyIfNeeded(const GameState& s, const std::vector<Action>& cands,
                                const std::vector<int>& sel, int j) const override;
    // The USER's cast order (2026-10-31; MTG_NIV_CAST_ORDER, DEFAULT ON). See the definition's header.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState& s, const CardDefinition& def) const override;
};

// Galadriel (Galadriel of Lothlorien + 52 scry lands + Sol Ring, Crackle with Power as the finisher;
// onboarded 2026-10-17). Its OWN provider from day one (Stage 4a): before this branch the deck rode
// GenericProvider. An EMPTY DeckProvider derivation (== Generic behaviour) -- play-neutral by
// construction. The deck's one big decision, the Galadriel reveal chain, is SEARCHED in the engine
// (ScryChainCandidates, core/SpellEffects.h); its default (candidate 0) is the inherited
// ScryKeepOnTop expressed as a skip count, so no judgement is added here until one is measured.
class GaladrielProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through Galadriel's "
               "3/3 attack and Crackle with Power (5X to the face, one target in a 1-head game). A "
               "winless-this-turn bound must price the reveal chain: a land drop with Galadriel out "
               "can put a dozen TAPPED lands in, which cannot pay for anything this turn but fund a "
               "Crackle next turn -- so the bound is this turn's untapped mana + Sol Ring against "
               "3X+2 for Crackle, plus Galadriel's combat damage." }; }
    const char* Name() const override { return "Galadriel"; }
    // THE DECK'S SCRY POLICY (USER 2026-10-17: "Realistically we will want some smart scry
    // heuristics"). A DEFAULT, never a narrowing: every per-look scry is still searched on the land
    // drop (Plan::scry_choice), and a reveal chain's candidate 0 is this rule walked as a skip count,
    // with every other k still enumerated (ScryChainCandidates). Behind MTG_GALADRIEL_SCRY (default
    // ON; =0 -> the Generic rule). See the .cpp for the rule.
    bool ScryKeepOnTop(const GameState& s, const Card& top_card) const override;
    // ...and a FIRM verdict on every land-drop scry, so the search does not branch on it
    // (MTG_GALADRIEL_SCRY_PRUNE, default ON; USER 2026-10-18). See the .cpp.
    int ScryVerdict(const GameState& s, const Card& card) const override;
    // The USER's chain rule is a one-option prune of the reveal chain (MTG_GALADRIEL_CHAIN_PRUNE).
    bool ScryChainSingleCandidate(const GameState& s) const override;
    // The USER's turn order (2026-10-17): "the typical order should have Galadriel before lands and
    // Crackle after". Galadriel is the deck's only land-entry watcher, so the land right after her
    // cast is the preferred spot (the Crackle cast follows the land); the land-first plan stays
    // searched. MTG_GALADRIEL_SPOTS (default ON).
    bool LandEntrySpotsRule(const GameState& s) const override;
    bool D0LandAfterWatcher(const GameState& s, int controller) const override;
};

// LandfallElementals (R/G/u Elemental landfall tribal: Akoum Hellhound, Brushfire Elemental, Mossborn
// Hydra, Risen Reef, Flamekin Harbinger, Smokebraider, Incandescent Soulstoke, Fury; onboarded
// 2026-10-18). Its OWN provider from day one (Stage 4a). Without the `lfe` signature the deck would
// route by an archetype-neutral accident: Flamekin Harbinger's tutor_to_top sets `anti`, Aether Vial's
// upkeep_adds_charge sets `vial`. Thematically close to LandfallProvider, but deliberately NOT derived
// from it (its fetch / Titan / bounce / cast-order / discard rules are the USER's rules for THAT list).
// An EMPTY DeckProvider derivation (== Generic behaviour): play-neutral by construction, no judgement
// hook until one is measured.
class LandfallElementalsProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage is combat only: Akoum Hellhound and "
               "Brushfire Elemental (haste) get +2/+2 per land entering this turn, Mossborn Hydra "
               "doubles its +1/+1 counters per land entering, Incandescent Soulstoke adds +1/+1 to "
               "other Elementals and puts an Elemental (Fury: double strike) in with haste. A "
               "winless-this-turn bound must count EVERY land entry still reachable this turn -- the "
               "land drop, Terramorphic Expanse / Myriad Landscape cracks, a Gruul Turf replay, and a "
               "Risen Reef look per Elemental entering (a land on top goes in tapped) -- times every "
               "landfall attacker that can attack, plus the haste sources." }; }
    const char* Name() const override { return "LandfallElementals"; }
    // THE FETCH RULE (USER 2026-10-23, MTG_LFE_FETCH_ORDER, default ON): Terramorphic Expanse / Myriad
    // Landscape fetch the first colour the battlefield still lacks in the order Red -> Green -> Blue ->
    // second Red -> second Green -> Red thereafter; Myriad (two basics sharing a type) skips Blue. An
    // ORDER plus a PRUNE to that one pick, so the search no longer branches over which basic to fetch.
    // Human play and MTG_UNPRUNE=landpick keep the full fan (LandSearchPickPruned).
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    // The fetch-shaped spec reads this provider's own LandSearchPickOrder, never the base fetch ranking
    // (MTG_FETCH_RANK_PIPS); DecisionProviders.cpp, MTG_FETCH_PICKS_PLAIN.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                             bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                             bool share_land_type, std::uint16_t subtype,
                             const std::vector<std::vector<std::string>>& picks) const override;
    // THE HARBINGER RULE (USER 2026-10-23, MTG_LFE_HARBINGER_RULE, default ON): Flamekin Harbinger's tutor is
    // restricted to the USER's short list (Hydra / Brushfire / Soulstoke / Smokebraider by their conditions)
    // and searched over it; MTG_UNPRUNE=tutor and human play keep every legal Elemental.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // FULMINATOR MAGE (USER 2026-12-24: "I would just prune that in Landfall Elementals. It has no ability to lock the
    // opponent."): the self-sacrifice destroy against an OPPONENT's nonbasic land (admitted by SelfSacOutletUseful
    // since the Last Stand group-E fix) is not an option in autonomous play -- this list has no free-turn lock, so
    // the activation only trades a 2/2 for one opponent land. MTG_LFE_PRUNE_FULMINATOR_DESTROY (DEFAULT ON); human
    // play and MTG_UNPRUNED keep it. Restores the list's pre-group-E play.
    bool SelfSacDestroyOpponentOffered(const GameState& s, const CardParams& outlet) const override;
};

// RED ELEMENTALS (mono-red hasty one-shot Elementals re-bought from the graveyard: Spark / Hellspark /
// Ball Lightning / Blistering Firecat, Thunderkin Awakener, Incandescent Soulstoke, Nova Chaser, Legion
// Leadership; onboarded 2026-11-14, ledger docs/design/analysis-Red Elementals.md). Its OWN provider
// (Stage 4a). Before it the deck rode MorphProvider BY ACCIDENT: Spark / Ball Lightning / Hellspark /
// Firecat's endstep_sacrifice_self, Firecat's morph_cost and Legion Leadership's trick_double_power are
// all terms of the `morph` signature, which routes first. Morph's hooks encode the USER's rules for THAT
// list and premises stated "for THIS list" -- e.g. EndStepSacFaceUpDeadAfterCombat assumes nothing reads a
// creature dying or sitting in the graveyard, which Thunderkin's attack return and Nova's champion both do
// here -- so it is NOT derived from: DeckProvider (== Generic) is the base, and the move off Morph is a
// play change measured in the ledger's Stage 4a A/B.
//
// SIGNATURE (DetectDecisionProvider's `redelem`): params carried by no other card in cards.json, OR-ed
// across THREE cards -- Nova Chaser's champion_subtype, Thunderkin Awakener's attack_trigger_reanimate,
// Hellspark Elemental's unearth_cost on an ELEMENTAL card. Deliberately EXCLUDES Incandescent Soulstoke's
// tap_put_from_hand_* and Metallic Mimic (Landfall Elementals runs both), the end-step-sacrifice bodies and
// Firecat (Morph), Legion Leadership (Morph), Flamekin Bladewhirl's reveal_or_pay_subtype (Kithkin / Pirates
// carry the param) and Sunspine Lynx (a red staple any burn list may add). Routed ABOVE `morph`.
//
// HOOKS (each a provider heuristic, Stage 6a disclosure in the ledger):
//   * OrderChampionCandidates  -- ORDERING (USER: "I think we could have a heuristic that orders targets for
//     champion most likely."): doomed first, then spent, then smallest power, then lowest card number.
//   * PruneChampionCandidates  -- PRUNING (USER: "No, the provider can prune other options."),
//     MTG_CHAMPION_DOOMED_PRUNE (default ON): a doomed-and-spent candidate is admitted alone.
//   * AttackReanimateTargets   -- ORDERING (Thunderkin): printed power descending, then a card without a
//     graveyard ability of its own first.
//   * RestrictsCollectedActions / CollectedActionAllowed -- RESTRICTION (USER: "Note that Nova Chaser should
//     be cast main 2 if it is hardcast, but it might also be dropped in main 1 via Incandescent Soulstoke."),
//     MTG_REDELEM_NOVA_MAIN2 (heurarm REDELEM_NOVA_MAIN2, default ON): a champion card with no haste access
//     is not HARDCAST in the pre-combat main; the Soulstoke put stays in both mains. MTG_UNPRUNE=championmain2
//     and human play offer both.
//   * OrderOpaqueCastsByRank   -- CAST ORDER (USER-owned, surfaced): rank-sort an order-opaque cast set (the
//     solo-target trick Legion Leadership and the casts around it) by the GENERIC CastOrderRank, so the doubler
//     follows the bodies it doubles. MTG_REDELEM_OPAQUE_ORDER (heurarm, default ON). It is the ONE Morph hook the
//     Stage 4a A/B showed this deck was living on (every slower game of the bare DeckProvider derivation is
//     recovered by it alone); Morph's own tiered CastOrderRank is NOT taken.
//   * TrickTargetsAttackersOnly / TrickTargetCandidates -- SOUND DOMINANCE FOLD (Stage 5f), MTG_REDELEM_TRICK_FOLD
//     (heurarm, default ON): Legion Leadership is not aimed at a creature that cannot attack this turn and is not cast
//     once combat is over. The proof (both premises, for THIS list) is at the definition.
class RedElementalsProvider : public DeckProvider
{
public:
    void OrderChampionCandidates(const GameState& s, int controller, std::vector<int>& idx) const override;
    void PruneChampionCandidates(const GameState& s, int controller, std::vector<int>& idx, bool& others) const override;
    void AttackReanimateTargets(const GameState& s, int controller, std::vector<int>& cand_numbers) const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    bool OrderOpaqueCastsByRank() const override;
    bool TrickTargetsAttackersOnly(const GameState& s, const CardDefinition& def) const override;
    void TrickTargetCandidates(const GameState& s, const CardDefinition& def, std::vector<int>& out) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Damage is combat plus Lightning Bolt (3) and Sunspine Lynx's ETB (1 per opponent "
               "nonbasic). A winless-this-turn bound must price every hasty body still castable or "
               "Soulstoke-puttable this turn (Spark / Ball Lightning / Hellspark / Firecat, unearth from the "
               "graveyard), each Thunderkin attack trigger's tapped-and-attacking return of an Elemental with "
               "toughness below the Awakener's from the graveyard, the Soulstoke +1/+1 lord, Metallic Mimic counters, Legion "
               "Leadership's power doubling on the largest attacker, trample, and the Bolts in hand." }; }
    const char* Name() const override { return "RedElementals"; }
};

// CREATURE BURN (mono-R creature burn: tap pingers, Keldon Champion / Marauders, Browbeat, Teetering Peaks; Stage 4a,
// 2026-11-20). The deck rode RedElementalsProvider (Hellspark Elemental's unearth_cost on an Elemental sets `redelem`
// alone), so this DERIVES from it: every judgement hook it lived on is inherited byte-for-byte (play is unchanged at
// the split). Signature = gated params no other card carries, OR-ed across FIVE cards (Goblin Fireslinger / Vulshok
// Sorcerer / Cinder Pyromancer's tap_ping_damage, Keldon Marauders' vanishing_counters + ltb_damage_any, Teetering
// Peaks' etb_target_creature_pump_power), routed ABOVE `redelem`. Browbeat's opp_may_take_damage_instead_of_draw is
// NOT in it (a generic red burn staple another burn list could add).
// One addition:
//   * LandEtbPumpTargetOrder -- ORDER + a tested PRUNE (MTG_CB_PEAKS_PLAIN_FOLD, DEFAULT ON; =0 keeps every class):
//     Teetering Peaks' +2/+0 on a PLAIN attacker (no tap ping) is worth exactly +2 combat damage whichever plain
//     attacker carries it, because the engine attacks with every able plain creature and the goldfish never blocks.
//     So one plain class stands for all of them (the first, battlefield order), and the pingers keep their own
//     classes after it (a pumped 0/1 Pyromancer attacks for 2 but gives up its ping). Human play and
//     MTG_UNPRUNE=peakstarget see every class (the human board-clicks the full legal set regardless).
//   * RestrictedSecondMainLive -- the PER-TURN post-combat main (MTG_CB_BROWBEAT_M2_RESTRICT, heurarm, DEFAULT OFF;
//     =1 replaces the every-turn full main 2 Browbeat opens through GoldFishRunner::DeckUsesSecondMain, which reads
//     the SAME reader, CbBrowbeatM2RestrictOn). The phase opens only on a turn a Browbeat is in hand AFTER combat and
//     castable there, with the FULL menu (RestrictedSecondMainAdmits is the base "admit everything"). Designed as an
//     identity fold, MEASURED NOT ONE (2026-11-21: it also stands down the phase filter and the greedy playout's main 2;
//     net +9 / +22 turns at d3 b10 / d5 b20, and d5 b0 win turns differ), so it ships OFF (STATUS at the definition).
class CreatureBurnProvider : public RedElementalsProvider
{
public:
    void LandEtbPumpTargetOrder(const GameState& s, int controller, std::vector<int>& class_reps) const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;
    // THE BURN SCRY (Magma Jet's scry 2; burnscry in DecisionProviders.cpp, USER 2026-11-22): candidate 0 by impact and
    // castability, two firm verdicts, and the order prune. Shared with MidrangeBurnProvider.
    TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                      LookKind kind, int keep_decision) const override;
    int  ScryVerdict(const GameState& s, const Card& card) const override;
    bool ScryKeptOrder(const GameState& s, const std::vector<Card>& looked, std::vector<int>& kept) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    // SOUND DOMINANCE FOLD shared with Midrange Burn / 1 Drop Burn (MTG_CB_FIREBLAST_PAIR, DEFAULT ON): Fireblast's
    // Mountain pairs fold to the one keeping the most untapped Mountains (definition note).
    void FireblastMountainPairCandidates(
        const GameState& s, std::vector<std::pair<int, int>>& pairs) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Damage is combat (hasty bodies: Ball Lightning, Spark / Hellspark Elemental with unearth, "
               "Keldon Champion; Figure of Destiny's pumps; Teetering Peaks' +2/+0), the burn in hand (Lightning Bolt, "
               "Rift Bolt off suspend, Magma Jet, Flame Javelin, Searing Blaze's landfall 3, Fireblast's free 4, Price of "
               "Progress), Keldon Champion's ETB 3 and Marauders' 1 + 1, every ready tap pinger's 1 (Fireslinger, "
               "Vulshok, Cinder Pyromancer re-untapped per red cast), and Browbeat's 5 under the USER-ruled opponent "
               "policy. A winless-this-turn bound must price all of them against the life and the mana left." }; }
    const char* Name() const override { return "CreatureBurn"; }
};

// STUFFY DOLL (damage reflection into a sweeper; docs/design/damage-reflection-pipeline.md section 8,
// step 10). The deck rode ModernRwBurnProvider BY ACCIDENT (Arid Mesa's fetch_land_types sets `anti`, the
// NAME "Inspiring Vantage" sets `modern_rw_burn`). DeckProvider (== Generic) plus three things:
//   * ReflectTargetCandidates: the SOUND folds F2 / F3 of design 4.1 (stated at the definition), the
//     opponent-creature restriction behind MTG_STUFFY_OPP_CREATURE_PRUNE (a HEURISTIC narrowing, default
//     ON -- ADOPTED by the USER 2026-11-20 after the held-out A/B), and the ORDER "indestructible Guilty
//     Conscience host first" (the infinite amplifier; only the FRONT is read, and only where a one-shot
//     policy is permitted -- beyond the horizon and in the depth-0 runner). MTG_UNPRUNE=reflecttarget and
//     human play (the engine does not consult the hook there) see every legal target.
//   * ExtraLethalDamage (design section 5): a sweeper deals 0 to the face directly, so the greedy picker's
//     lethal sum could not see that an Act into a reflector wins. Optimistic by contract; execution decides.
//   * Certificate() = NotAssessed (design section 8's bound is a later, separately measured step).
// Cast order is the GENERIC default (USER-OWNED, Q-U5: no ranking is authored here).
class StuffyDollProvider : public DeckProvider
{
public:
    int BankManaTapEval(const GameState& s, const Permanent& source,
                       const CardDefinition* def, bool is_pre_combat) const override;
    bool HasGreedyPrefixValueAdjustment() const override;
    int GreedyPrefixValueAdjustment(const GameState& before, const GameState& prefix,
                                    const std::vector<Action>& cands, const std::vector<int>& sel,
                                    bool is_pre_combat) const override;
    bool CollectedOrchardTailAllowed(const GameState& prefix, const std::vector<Action>& tail,
                                    bool is_pre_combat) const override;
    void ReflectTargetCandidates(const GameState& s, int src_number, int controller, int amount, int kind,
                                 std::vector<int>& io) const override;
    // Step 9b, USER-approved HEURISTIC prunes (restrict-only; lifted by MTG_UNPRUNE=redirectwindow / gchost /
    // escapetarget and by human play). Rationale = the USER rulings quoted in design section 14, step 9b.
    bool RedirectWindowAdmitted(const GameState& s, int controller, int window, int src_controller) const override;
    void DamageBackAuraHostCandidates(const GameState& s, const CardDefinition& aura, std::vector<int>& io) const override;
    void IndestructibleGrantTargetCandidates(const GameState& s, const CardDefinition& def, int inert_rep,
                                             std::vector<int>& io) const override;
    // Step 9d: Loran's Escape's searched scry -- the provider's firm verdict prunes it (definition note); the keep
    // default agrees with every firm verdict, so a firm card leaves one candidate.
    int  ScryVerdict(const GameState& s, const Card& card) const override;
    bool ScryKeepOnTop(const GameState& s, const Card& top_card) const override;
    // Step 9c: the USER's order -- Guilty Conscience before Loran's Escape (definition note).
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    // Step 9e: a Guilty-Conscience-enchanted, non-indestructible creature may stay home (definition note).
    bool MayDeclineAttack(const GameState& s, const Permanent& attacker) const override;
    // Step 11 (USER 2026-11-17 ~21:48 / 2026-11-18 00:45-01:00; DecisionProviders.cpp has the rulings verbatim).
    //   MTG_STUFFY_MAIN_SPLIT (heurarm STUFFY_MAIN_SPLIT, DEFAULT ON): main 1 refuses the creature-sweeper casts
    //     (damage_all_creatures family); they are cast in the full searched second main DeckUsesSecondMain opens
    //     through the SAME reader. Every other card stays castable in both mains.
    //   MTG_STUFFY_CAST_ORDER (sub-flag, DEFAULT ON within the split): the USER's total order (no ties), the
    //     Escape-before-sweeper order fixed, and Mind Stone's sac-draw only at the end of main 1.
    //   MTG_STUFFY_ESCAPE_SCRY_PRUNE (arm P, DEFAULT OFF, LOSSY): CollectedActionAllowed also refuses a Loran's Escape
    //     cast whose grant cannot matter this turn (a bare scry 1). MTG_STUFFY_ESCAPE_SCRY_LAST (arm W, DEFAULT OFF):
    //     those plans stay searched but are move-ordered LAST (PlanMoveOrderBack). Definitions hold the USER rulings.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    bool RestrictsSelectedPrefixActions() const override;
    bool SelectedPrefixActionsAllowed(const GameState& prefix, const std::vector<Action>& cands,
                                       const std::vector<int>& sel, bool is_pre_combat) const override;
    bool PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands,
                           const std::vector<int>& sel, bool projected_lethal) const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool OrderOpaqueCastsByRank() const override;
    bool FixesTrickBeforeSweeperOrder() const override;
    bool HasAnyDigSource(const GameState& s) const override;
    bool HasExtraLethalModel() const override { return true; }
    int  ExtraLethalDamage(const GameState& s, const std::vector<const CardDefinition*>& casting) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A sweeper (Blasphemous Act 13, Chain Reaction = creatures at resolution) is multiplied "
               "by every reflector it hits (Spiteful Sliver instances stack), every en-Kor shield forwards its own "
               "share, every affordable Shaman pull adds a creature's share, and a Guilty Conscience on an "
               "indestructible reflector (Stuffy Doll, a Loran's Escape target) is an unbounded loop. Design "
               "section 8 gives a one-sided bound; it is a separate, measured step (12)." }; }
    const char* Name() const override { return "StuffyDoll"; }
    // Forbidden Orchard ahead of a fetchland in the greedy land ranker (OrchardBeforeFetchIndex).
    int GreedyLandFirst(const GameState& s, int controller) const override;
};

// BLOOD SUN (docs/design/blood-sun-pipeline.md 10.3; step 3 = the SKELETON). The deck routed to GenericProvider
// (no signature of its own tripped); it gets its own class NOW, in the first step that adds one of its params, so it
// never measures under a borrowed provider -- and step 5's Grim Tutor / Diabolic Revelation (tutor_to_hand) would
// otherwise move it to AntiLifegainProvider. Signature: Blood Sun's lands_lose_nonmana_abilities (carried by no other
// card), routed in the top block beside `stuffy`, ABOVE `anti` and every tutor-keyed signature.
// DeckProvider (== Generic) unchanged for now; later steps add the go-off packages (step 6-7), the tutor width / cast
// time axis, the chain walk (step 8), the Machinations order, and the effective-enters_tapped keep / discard ranks.
// Cast order is the GENERIC default (USER-OWNED: authored and presented at Stage 5, never adopted here).
class CmcBurnProvider : public DeckProvider
{
public:
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesKaboomZeroTarget() const override { return true; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "A round-aware no-win certificate needs a proof that includes the library reveal damage, "
               "Emrakul extra turns, and the changing hand after Blast of Genius." }; }
    const char* Name() const override { return "CmcBurn"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
};

class BloodSunProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. The turn-scoped certificate is inapplicable under deck_has_extra_turn (Time Warp, "
               "Emrakul's extra turn: a win this ROUND can come on an extra turn), and Diabolic Revelation's "
               "package axis makes the reachable damage depend on the library. ProvenNoWinThisRound (one-sided, "
               "round-aware) is design step 9." }; }
    const char* Name() const override { return "BloodSun"; }
    // The USER's B14 buckets also choose London bottoms before a keep table: MTG_BLOODSUN_BUCKET_BOTTOM (DEFAULT ON).
    // One full order without ties (DiscardKeepLines.cpp).
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override;
    // GRIM TUTOR (design §9.1): every TutorCandidates name is searched by the per-cast named axis.
    // Diabolic Revelation (tutor_up_to_x) is NOT a single-target tutor: its package rides its own cast-time axis.
    bool TutorCastTimeAxis(const CardParams& p) const override
    { return p.tutor_to_hand && !p.wish_from_sideboard && !p.tutor_up_to_x; }
    // Diabolic Revelation's ORDINARY package order (design §5.4; ORDER only, every package is still enumerated):
    // lands by the mana they add (net of what they cost to put out), drop-makers, Revelation, Time Warp, Blood Sun
    // (when none is out), Emrakul, the other tutors, Ulamog, Worldfire last.
    void RevelationClassOrder(const GameState& s, const std::vector<const CardDefinition*>& class_defs,
                              std::vector<int>& order) const override;
    std::vector<std::vector<std::string>> RevelationPriorityPackages(const GameState& s, int xmax) const override;
    bool RevelationXPruneActive() const override;
    bool RevelationXAdmitted(const GameState& s, int x, int xmax, int mana_xmax) const override;
    // ---- STEP 6c: the USER's RESTRICTIONS (ledger B3 / B4, USER 2026-11-20), one lever MTG_BLOODSUN_USER_PRUNE
    // (heurarm BLOODSUN_USER_PRUNE, DEFAULT ON; =0 -> the unrestricted step-6b search). Restrict / order only; every
    // hook answers the default in human play and under the unpruned gate.
    //  (a) Revelation: X >= 1 always (F-R4); when X = 1 is the largest X the mana affords (6 mana), only with another
    //      Revelation in hand (RevelationPackageRestrict; step 7: the rule is scoped to 6 mana, USER B3).
    //  (b) tutor targets: BloodSunTutorTargetCap (Revelation classes, Grim Tutor's and the transmute's names); the
    //      Lotus twins are one class under any Blood Sun (RevelationTwinFoldForced).
    //  (c) pre-Blood Sun land plays / Burgeoning puts (LandPlayOffered).
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool TutorNeedsCandidate(const GameState& s, int controller, const CardParams& pp) const override;
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    // Step 6d: the playout's greedy drop honours (c) as well (LandPlayOffered answers true with the lever off).
    bool GreedyLandHonoursOffer() const override { return true; }
    // Step 7: Overgrown Tomb's pay-2-or-tapped is a searched land option (own death is live in this deck, B1).
    bool SearchesShockLandPay() const override { return true; }
    void RevelationPackageRestrict(const GameState& s, int hand_index,
                                   const std::vector<const CardDefinition*>& class_defs,
                                   std::vector<int>& caps, int& x_min, int x_afford) const override;
    // Step 6d item 3: the red-source exception's two names form ONE group of cap 1 per package.
    void RevelationPackageGroups(const GameState& s, const std::vector<const CardDefinition*>& class_defs,
                                 std::vector<int>& group, std::vector<int>& group_cap) const override;
    bool RevelationTwinFoldForced(const GameState& s) const override;
    // ---- STEP 6e (ledger B5 / B8, USER 2026-11-21), under the same lever:
    //  B8: at most ONE Diabolic Revelation per package (RevelationPackageRestrict), no package that is only Revelation
    //      (RevelationPackageRefused); X = 0 never (fold F-R4, every arm).
    //  B5: Dimir Machinations is never cast at the opponent (OffersOpponentLookTarget); its SELF-target cast is not
    //      offered either while the sub-lever MTG_BLOODSUN_PRUNE_MACHINATIONS_CAST (DEFAULT ON, provisional) is on
    //      (NeverCast). The transmute is untouched (its own emitter, not the hand-cast loop).
    bool RevelationPackageRefused(const GameState& s, const std::vector<const CardDefinition*>& class_defs,
                                  const std::vector<int>& counts) const override;
    bool OffersOpponentLookTarget(const GameState& s, const CardDefinition& def) const override;
    bool NeverCast(const CardDefinition& def) const override;
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    // MTG_BLOODSUN_ROUND_WIN_STOP (DEFAULT ON, a sound identity fold): see DecisionProvider::NestedRoundWinStop.
    bool NestedRoundWinStop() const override;
    // MTG_BLOODSUN_LAZY_CTT (DEFAULT ON, exact): see DecisionProvider::LazyCastTriggerTargetFan.
    bool LazyCastTriggerTargetFan() const override;
    // MTG_BLOODSUN_ULAMOG_OPP_ONLY (DEFAULT ON; legacy hatch): prune own exile targets after the
    // current decision root already has Blood Sun, or on its current turn.
    bool CastTriggerTargetsOpponentOnly(const GameState& s, int controller, bool destroy,
                                        bool untap_pump) const override;
    // MTG_BLOODSUN_PLAN_PRICE (DEFAULT OFF; it moves budgeted play): see DecisionProvider::PlanListPricePer.
    int PlanListPricePer() const override;
    // THE GO-OFF FRONT ("Combo Off", design §5, step 8; MTG_BLOODSUN_GOOFF, DEFAULT ON): ORDER only -- a plan whose
    // extra-turn chain this round is projected to deal the opponent's life (or that fetches the Emrakul it can still
    // hard-cast this turn) is tried first; nothing is removed, the nested round-win stop then ends the list.
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                            bool projected_lethal) const override;
    // B14: USER-authored cleanup keep buckets, recalculated after each discard.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // B13 (MTG_BLOODSUN_LOTUS_SAC_PRUNE, DEFAULT ON, USER-decided): the Lotus sacrifice menu collapses to ONE pair.
    void LotusSacrificeRestrict(const GameState& s, int controller, const CardDefinition& def,
                                int self_index, std::vector<std::vector<int>>& picks) const override;
};
// MTG_BLOODSUN_USER_PRUNE's ONE reader (env DEFAULT ON + the heurarm slot) and its Exploration A/B arm
// MTG_BLOODSUN_EXPLORATION_ANYLIFE (DEFAULT OFF; inert while the prune is off).
bool BloodSunUserPruneOn();
bool BloodSunExplorationAnyLifeOn();
// MTG_BLOODSUN_PRUNE_MACHINATIONS_CAST (heurarm BLOODSUN_PRUNE_MACHINATIONS_CAST; DEFAULT ON; inert while the prune is off).
bool BloodSunMachinationsCastPruneOn();
// The USER's tutor-target rule (B3) for one card: the most copies of it a tutor may fetch now (0 = not a target;
// a large number = unlimited). `transmute` = Dimir Machinations' transmute search (Grim Tutor is a target there only).
int BloodSunTutorTargetCap(const GameState& s, int controller, const CardDefinition& def, bool transmute);
// MTG_BLOODSUN_GRIM_PRUNE (heurarm BLOODSUN_GRIM_PRUNE; ledger B12; DEFAULT OFF until measured; inert while the prune is off) and its
// rule for one B3-admitted card: is it one of Grim Tutor's own targets now (Blood Sun / Revelation when missing, the red
// source, the big lands below 7 land mana)?
bool BloodSunGrimPruneOn();
bool BloodSunGrimTargetAdmitted(const GameState& s, int controller, const CardDefinition& def);
// The Grim prune's three AMENDMENT ARMS (perf part 6; DEFAULT OFF; inert while MTG_BLOODSUN_GRIM_PRUNE is off), read inside
// BloodSunGrimTargetAdmitted: MTG_BLOODSUN_GRIM_LAND_DROP (a big land at any mana while a land play is open this turn),
// MTG_BLOODSUN_GRIM_LAND_BOARD (the 7-mana test counts battlefield lands only), MTG_BLOODSUN_GRIM_TW_ANY (Time Warp
// whenever none is in hand).
bool BloodSunGrimLandDropOn();
bool BloodSunGrimLandBoardOn();
bool BloodSunGrimTwAnyOn();
// MTG_BLOODSUN_GRIM_AMEND_LATE (DEFAULT OFF, ORDER only): amendment-only Grim targets rank after the base B12 ones.
bool BloodSunGrimAmendLateOn();
// MTG_BLOODSUN_GRIM_REV_GATE (heurarm BLOODSUN_GRIM_REV_GATE; B12's second gate; DEFAULT OFF until measured): Grim Tutor is not cast
// while a Revelation is in hand and BloodSunTurnManaEstimate >= MTG_BLOODSUN_GRIM_REV_MANA (default 8). DEFAULT OFF.
bool BloodSunGrimRevGateOn();
int  BloodSunTurnManaEstimate(const GameState& s, int controller);
bool BloodSunGrimRevGateHolds(const GameState& s, int controller);
// B12 clarification: Grim Tutor then Time Warp both castable this turn (colours included) -> Time Warp stays a Grim target.
bool BloodSunGrimTimeWarpCastable(const GameState& s, int controller, const CardDefinition& time_warp);
// The go-off front's test for one plan (BloodSunProvider::PlanMoveOrderFront; exposed for unit tests): 0 = not a go-off,
// 1 = a stage-1 fetch (a Revelation package holding Emrakul with 15 left to cast it), 2 = a projected kill this round.
int  BloodSunGoOffRank(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel);
bool BloodSunGoOffOn();
// MTG_BLOODSUN_LOTUS_SAC_PRUNE (heurarm BLOODSUN_LOTUS_SAC_PRUNE; ledger B13; DEFAULT ON; inert while the prune is off).
bool BloodSunLotusSacPruneOn();

// MTG_STUFFY_MAIN_SPLIT's ONE reader (env DEFAULT ON + the heurarm slot), shared by StuffyDollProvider's main-1
// restriction AND GoldFishRunner::DeckUsesSecondMain's whitelist entry: a per-job flag that reached only one half
// would refuse the sweepers in main 1 with no second main to catch them -- DELETING the casts, not moving them.
bool StuffyMainSplitOn();
// MTG_STUFFY_CAST_ORDER (heurarm STUFFY_CAST_ORDER, DEFAULT ON) AND the split: the step-11 cast order is live.
bool StuffyCastOrderOn();
// MTG_STUFFY_SPLIT_LETHAL_M1 (heurarm STUFFY_SPLIT_LETHAL_M1, DEFAULT ON -- amendment ADOPTED by the USER 2026-11-20)
// AND the split: main 1 admits a sweeper whose own reflection is projected lethal now.
bool StuffySplitLethalM1On();
// A creature sweeper by PARAM (never by name): "deals N damage to each creature" (Blasphemous Act) or "deals X
// damage to each creature, X = creatures at resolution" (Chain Reaction).
bool StuffyIsCreatureSweeper(const CardDefinition& def);

// UNPREDICTABLE CYCLONE (cycling into Eldrazi; onboarding 2026-10-26). The deck rode
// AntiLifegainProvider BY ACCIDENT: Scalding Tarn's fetch_land_types sets `anti` alone (pinned from a
// probe in test_pirates_provider.cpp, never decided). EMPTY derivation of DeckProvider (== Generic),
// NOT of AntiLifegain: the deck was never measured on AL (not in the suite, no GT), so nothing is
// preserved by inheriting its width-2 tutor, single-pick fetch or cleanup buckets. Signature: see
// DetectDecisionProvider's `cyclone` flag (Cyclone-only params OR-ed across three cards; the deck
// routes here once the phase 2/3 card entries carry them).
// Gods (dredge into Replenish). Its measured search reductions live here;
// Mystic Retrieval's tutor would otherwise route this deck to the unrelated
// AntiLifegainProvider.
class GodsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented, "Own land-only board with fewer than four possible mana and more than three opposing library cards cannot win this turn." }; }
    const char* Name() const override { return "Gods"; }
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    int LandDropCastOrderRank() const override;
    bool OrderOpaqueCastsByRank() const override;
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override;
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;
    std::vector<std::string> TutorCandidates(
        const GameState& s, int controller, const CardParams& pp) const override;
    std::vector<int> DredgeSearchCandidates(
        const GameState& s, int controller, const std::vector<int>& numbers) const override;
    bool DredgeSearchAlwaysSingleton() const override;
    int DredgeHumanDefault(const GameState& s, int controller,
                            const std::vector<int>& numbers) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;
    bool PutBackRankingPerCard(const GameState& s) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
    std::vector<std::string> LoamTargetSearchCandidates(
        const GameState& s, int controller, int maximum) const override;
    std::uint64_t EnumerationContextKey(const GameState& s) const override;
    bool KeranosDamageFaceOnly(const GameState& s) const override;
    bool UpkeepOnlyTapDraw(const GameState& s, const CardDefinition& source) const override;
    bool PrunesGodTargetAxes() const override;
    bool UsesPhenaxGodMassMill() const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    bool ComboCardValue(const GameState& s, const CardDefinition& def,
                        int dmg_unit, int& out) const override;
    int XenagosCombatTargetRank(const GameState& s, int controller,
                               const std::vector<int>& legal) const override;
    int AthreosCoinTargetRank(const GameState& s, int controller,
                             const std::vector<int>& legal) const override;
};

// HYDRAS (mono-green X-Hydras + Forest mana doublers; onboarding 2026-11-10). Its own provider per the
// always-own-a-provider rule (analyze-deck Stage 4a). Before it the deck routed to Generic (pinned by a
// measurement in test_pirates_provider.cpp); this is a DeckProvider derivation, so every hook it does
// not override inherits Generic byte-for-byte. It holds ONE sound prune today: Gauntlet of Power's
// colour fan restricted to green (EtbChoiceCandidates; proof at the definition). Routed FIRST in
// DetectDecisionProvider, above every archetype-neutral branch a Hydras card's params could trip
// (see the `hydras` flag there).
class HydrasProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage is combat only (X-Hydras sized by the "
               "turn's mana, Kalonian Hydra doubling every own creature's +1/+1 counters on attack, "
               "Gargos 8/7, Garruk's Beast/Wurms, Nissa's 3/3 haste lands), against a passive "
               "opponent whose creatures never block. A winless-this-turn bound must cap the turn's "
               "mana INCLUDING every Vernal Bloom / Gauntlet / Nissa bonus (up to 8 per Forest tap) and "
               "the same-plan doublers and land-puts, the largest X each Hydra in hand can reach at "
               "that mana (after Gargos's reduction), Kalonian's doubling of the attackers' counters, "
               "and the haste sources (Lightning Greaves, Nissa's lands); the hasteless bodies cast "
               "this turn do not attack." }; }
    const char* Name() const override { return "Hydras"; }
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                         const CardDefinition& def) const override;
    // The X Hydras' X axis (definitions carry the proofs / USER rulings): X = 0 dropped for a 0/0 body that
    // would die on entry (sound); Neverwinter Hydra always at the maximum affordable X (USER); every other
    // X Hydra too under MTG_HYDRAS_MAX_X (USER-requested narrowing, DEFAULT ON since the USER adopted it
    // 2026-11-11: "Max x sounds good. Honestly, almost anything that measures better and is cheaper is a good
    // option."; =0 -> the full X range).
    std::vector<int> XCandidates(const GameState& s, const CardDefinition& def,
                                 int max_affordable) const override;
    bool XCastBelowMax(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                       int j, int pool_total) const override;
    // Voracious Hydra's fight mode: never offered to the search (proof at the definition).
    std::vector<int> EtbFightTargets(const GameState& s, int controller, const CardDefinition& def,
                                     const std::vector<int>& legal) const override;
    // Steelbane Hydra's destroy: only opponent-controlled targets are offered (proof at the definition).
    std::vector<int> CounterDestroyArtEnchTargets(const GameState& s, int controller, const Permanent& src,
                                                  const std::vector<int>& legal) const override;
    // MTG_HYDRAS_CAST_ORDER -- the USER's cast order (2026-11-10: "Doublers and Gargos should be before the
    // Hydras"): Vernal Bloom, Gauntlet / Nissa, the land fetches, Gargos, Greaves, Garruk, Kalonian, the X
    // Hydras last. ArrangeCastOrder moves one fetch before the last doubler only when the ranked line
    // cannot pay and the moved line can. DEFAULT ON; =0 => generic ranking. Ties go to the NAME.
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    void        ArrangeCastOrder(const GameState&, const std::vector<Action>&, std::vector<int>&) const override;
    // MTG_HYDRAS_BUCKET_DISCARD -- the authored cleanup-discard BUCKET policy (analyze-deck 5i, 2026-11-11):
    // LANDS / RAMP / DOUBLERS / Gargos / Greaves / THREATS, quota-first and net of board, every hand card named
    // (an ORDER, not a narrowing: the executor's searched cleanup still trials the whole hand). DEFAULT ON since
    // 2026-11-11: a clean win (-0.0004 t, 0 slower, 0.986x cost over 2400 paired games; reproduces the USER's own
    // shed in claude_s5_gi4), adopted under the USER's "measures better and is cheaper" rule and reported to the
    // USER, whose call discard buckets remain. =0 -> the generic max-MV ranking.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// LAST STAND (five-colour Last Stand / land-type grants; onboarding 2026-12-24, docs/design/analysis-Last Stand.md).
// Its own provider per the always-own-a-provider rule. Signature: Last Stand's per_land_type_damage_target_creature_
// subtype (the creature-target clause), carried by no other card, so it routes FIRST. A DeckProvider derivation, so
// every hook it does not override inherits Generic byte-for-byte. USER rulings it carries (autonomous play only;
// human play keeps every legal option):
//   * MAIN 2 ONLY (USER 2026-12-24: "do not use the first main"): PlaysOnlySecondMain -> ProviderMain2Only; the land
//     drop moves to main 2 as well (Main1LandDropFolded). The deck plays the post-combat main always
//     (GoldFishRunner::DeckUsesSecondMain: Last Stand's creature target, the Indrik shape).
//   * Ignis Scientia / Farseek always take the land (USER: "Yes, you always take the land"): EtbDigCandidates RANKS
//     the land matches (most basic land types first) -- an ORDER of the searched ETB-dig axis, never a prune.
// RECURSION (decks/Recursion, 2026-12-25): Squee / Krovikan Horror / Master of Death graveyard recursion feeding
// hand-size burn (Fateful Showdown, Conflagrate, Firestorm). Its OWN provider from day one (the misroute class: the
// fetchlands' fetch_land_types would route it to AntiLifegainProvider, Krovikan's sac_creature_outlet to
// GoblinsProvider). Generic behaviour -- nothing about this deck has been measured -- and ONLY sound default-ON folds
// (today none beyond the engine's own: the per-victim / lethal-ping fan and the order key live in the engine).
// SIGNATURE (DetectDecisionProvider's `recursion`): params carried by no other card in cards.json, OR-ed across the
// three recursion creatures -- Krovikan Horror's endstep_return_self_gy_if_creature_above and Squee / Master of
// Death's upkeep_return_self_gy_to_hand. I2 adds Firestorm / Fateful Showdown / Conflagrate's params when they land.
// Routed at the TOP of the chain (it must beat `goblin` and `anti`; the signature is carried by no other deck).
class RecursionProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED (Stage 4a owes it): hand-size burn (Showdown, Conflagrate X, Firestorm X) and Krovikan pings "
               "are reach a turn-scoped certificate must count." }; }
    const char* Name() const override { return "Recursion"; }
    // THE PLAN-LIST PRICE (Recursion I3; the Shades shape, DecisionProvider::PlanListPricePer): one unit per FOUR
    // materialised plans, and the cast-discard package axis bills its variants at the same rate, so a package fan
    // that would outgrow the decision budget turns it Exhausted() while it is built and the rest of the fan waits for
    // a larger budget. A RE-PRICING only: inert at an unlimited budget (MTG_RECURSION_PLAN_PRICE=0 bills nothing;
    // MTG_RECURSION_PLAN_PRICE_PER overrides the rate).
    int PlanListPricePer() const override;
    // THE LAND-OPTION WAVE (Recursion I12, DecisionProvider::LandOptionWave; MTG_LAND_OPTION_WAVE, heurarm, DEFAULT ON):
    // with the decision budget spent, a list keeps the first two land representatives and the deferred drop.
    bool LandOptionWave() const override;
    // THE PASS BUDGET STOP (Recursion I16, DecisionProvider::PassBudgetStopOptIn; MTG_PASS_BUDGET_STOP unset -> ON here):
    // a deeper ladder pass stops at the spent budget and the decision keeps the last completed pass.
    bool PassBudgetStopOptIn() const override;
    // Collective Defiance's 4 damage on an OPPONENT creature: NOT offered. SOUND (dominance) for this list: the goldfish
    // opponent's creatures never attack or block, and nothing in the 60 reads an opponent creature's damage, death or
    // graveyard, so {4 to an opponent creature} adds nothing to any mode set but {1} of escalate, and alone it is
    // dominated by {3 to the opponent} at the same cost. MTG_RECURSION_DEFIANCE_OPP_CREATURE=1 offers them.
    bool OffersOpponentCreatureDamageTarget(const GameState& s) const override;
    // Firestorm's target sets (Recursion I7, MTG_RECURSION_FS_OPP_FREE, DEFAULT ON; =0 the unfolded sets): the same
    // dominance argument as above -- an opponent creature is a free target slot, so "you" is a target only once every
    // opponent creature is already one. SOUND (dominance), autonomous play only.
    bool OpponentCreatureTargetsInert(const GameState& s) const override;

    // ---- THE USER's RECURSION RULES (2026-12-25; ledger "Discard buckets + cast prune (USER rulings 2026-12-25)"
    // and the I5 section). Autonomous play only (human play and MTG_UNPRUNED keep every option); each behind its own
    // EnvOn lever with a heurarm slot, DEFAULT ON (USER-directed). Mechanisms keyed on card params, scoped by this
    // provider.
    // (1) THE DISCARD BUCKETS (MTG_RECURSION_DISCARD_BUCKETS): WHICH cards every discard throws away -- cleanup,
    //     Faithless Looting, Cathartic Reunion, Firestorm X, Conflagrate flashback X, Cavalier's ETB -- is the ONE
    //     bucket answer (RecursionDiscardPick in DecisionProviders.cpp: tier F, tier L with the RARE Krovikan save,
    //     keep buckets K1-K6, lethal promotion), placed in the bucket graveyard order (Krovikan at the bottom, Squee
    //     directly above, Master if no Squee). HOW MANY stays searched.
    bool DiscardBucketPick(const GameState& s, int controller, int n, const std::vector<int>& excluded,
                           const std::vector<std::string>& must, std::vector<int>& bottom_first) const override;
    // These buckets shed FIRST the cards the deck wants in its graveyard (recurring creatures, flashback). A London
    // bottom puts them in the library instead, so the discard order does not transfer and HasCleanupDiscardPolicy stays
    // false. THE BOTTOM ORDER (DiscardKeepLines.cpp, docs/design/bottom-order-recursion.md) is its own rule, read
    // by the London bottom only: MTG_RECURSION_BUCKET_BOTTOM, DEFAULT ON (the USER's order, 2027-01-02).
    static bool BucketBottomOn();
    static const std::vector<std::string>& BottomShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BottomShedOrder(const GameState& s);     // hand indices, first to go first
    bool ShipsBucketBottoming(const GameState&) const override;
    std::vector<int> LondonBottomCandidates(const GameState& pre, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardCandidates(const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> GraveyardArrangement(const GameState& s, const std::vector<Card>& gy, std::size_t start) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;   // Faithless Looting: the bucket answer only
    // (2) BURIED ALIVE (MTG_RECURSION_ENTOMB_RESTRICT): the ONE balanced, all-return package.
    bool EntombPick(const GameState& s, int controller, int max_count, std::vector<std::string>& bottom_first) const override;
    // (3) CONFLAGRATE's FLASHBACK X WAVES (MTG_RECURSION_CONFLAG_WAVES): a re-pricing, complete at an unlimited budget.
    bool FlashbackDiscardXWaves(const GameState& s) const override;
    // (7) ALWAYS RETURN (MTG_RECURSION_ALWAYS_RETURN, Recursion I9, USER 2026-12-26): Master / Krovikan / Squee always
    //     come back when legal; Master not at life 1 (the USER's only guard). Supersedes MTG_RECURSION_RETURN_WAVE.
    bool AlwaysTakesSelfRecursionReturns(const GameState& s) const override;
    // (8) THE GRAVEYARD ORDER RULE (MTG_RECURSION_GY_ORDER_RULE, USER 2026-12-26 Q24, DEFAULT ON): every simultaneous
    //     batch in our graveyard takes the USER's arrangement (GraveyardArrangement); no order site is searched.
    bool GraveyardOrderByRule(const GameState& s) const override;
    // (6) THE DISCARD COUNT PRUNE (MTG_RECURSION_COUNT_PRUNE, Recursion I7, USER 2026-12-25, revision 2): free = |F|,
    //     pitch = |F u L|.
    bool DiscardCountPrune(const GameState& s, int controller, const std::vector<int>& excluded, int& free_n,
                           int& pitch_n, int& self_floor) const override;
    // (4) THE CAST PRUNE (MTG_RECURSION_CAST_PRUNE): Squee / Master / Krovikan only in the finishing situation.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // (5) MAIN 2 = LETHAL KROVIKAN SACRIFICES ONLY (MTG_RECURSION_M2_KROVIKAN): the deck no longer plays a full second
    //     main (GoldFishRunner::DeckUsesSecondMain skips its Krovikan clause for this provider); the restricted
    //     post-combat main opens only when an over-estimating bound says the sacrifices can kill this turn.
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override;
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
};
// Recursion lever readers (env + heurarm slot; see RecursionProvider above). Shared with GoldFishRunner.
bool RecursionDiscardBucketsOn();
bool RecursionEntombRestrictOn();
bool RecursionConflagWavesOn();
bool RecursionCastPruneOn();
bool RecursionM2KrovikanOn();
bool RecursionCastPruneAnyLifeOn();
bool RecursionFsOppFreeOn();
bool RecursionCountPruneOn();
bool RecursionAlwaysReturnOn();
bool RecursionGyOrderRuleOn();

// GROZOTH (decks/Grozoth, 2026-12-25; docs/design/analysis-Grozoth.md, integrator G3). Amulet of Vigor + bounce lands +
// extra land drops ramping into Tooth and Nail, Grozoth's mana-value-9 search, Myojin of Life's Web and the nine-drop
// bodies. Its OWN provider (the misroute class: the fetchlands' fetch_land_types routed it to AntiLifegainProvider, whose
// fetch / tutor / discard hooks hunt lifegain enablers). A DeckProvider derivation, so every hook it does not override
// inherits Generic byte-for-byte.
// SIGNATURE (DetectDecisionProvider's `grozoth`): params carried by no other card in cards.json -- Grozoth's
// tutor_exact_mv / self_lose_defender_cost, OR two of {Myojin's divinity put, Mana Reflection's tap_mana_doubler,
// Nullstone Gargoyle's counter_first_noncreature_spell_each_turn, Ancient Stirrings' dig_take_colorless} -- so a
// deck-screening swap that drops Grozoth keeps the route, and one stray Gargoyle in another list does not take it.
// Never keyed on Amulet (Maze's End), Exploration / Fastbond, Tooth and Nail (Jumbo Cactuar), Terastodon, a Karoo,
// Gemstone Mine, Sol Ring or the fetches. Routed at the TOP of the chain (the signature is carried by no other deck).
// What it holds (autonomous play only; human play keeps every legal option):
//   * the CERTIFICATE (ProvenWinlessThisTurn, a proof);
//   * Grozoth's ETB pick (TutorHandPut, USER Q3: the full count);
//   * the fetch policy (USER Q7: one target, hand-aware; no hold);
//   * SOUND folds, each default ON behind its own lever with a heurarm slot: Tooth and Nail's put/entwine dominance
//     (MTG_GROZOTH_TN_FOLD) plus the USER's Q5 body fold on its library picks (MTG_POWER_ONLY_BODY_FOLD); the
//     land-entry commutation class (MTG_GROZOTH_LAND_ORDER, read by the adopted MTG_FOLD_LAND_ORDER_SEEN dedup); a
//     second Azusa (MTG_GROZOTH_REDUNDANT_LEGEND); the two interchangeable fetches (MTG_GROZOTH_FETCH_FOLD).
class GrozothProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented, "ProvenWinlessThisTurn is overridden below (combat-only reach: the power of our "
                                       "creatures that are not summoning-sick < the opponent's life; audited card pool)" }; }
    const char* Name() const override { return "Grozoth"; }
    // THE CERTIFICATE. This list has no haste, no noncombat damage, no pump, no counters on creatures, no poison and no
    // mill, and nothing untaps or animates a creature: the only way to lower the opponent's life this turn is combat by a
    // creature that was under our control since the turn began. So the summed power of our non-summoning-sick creatures
    // (every one counted, tapped, defender or not -- Grozoth's {4} is ignored, an over-estimate) bounds the turn's reach;
    // proof iff that sum < the opponent's life. Guarded on an AUDITED pool: every card we hold, control, or can reach
    // (hand, library, graveyard, sideboard, staged, suspended) is one of the 26 names of this list, and every
    // definition-less permanent of ours is a vanilla token (Terastodon's Elephants; summoning-sick when they arrive this
    // turn). An edited list gets no proof until it is reviewed. MTG_GROZOTH_WINLESS_CERT=0 disables (default ON).
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;
    // THE KILL-ONLY TURN CERTIFICATE FOLD (G4; DecisionProvider::KillOnlyCertFold): a rollout's kill-only turn that the
    // certificate above proves winless returns its no-win at once (identity). MTG_GROZOTH_KO_CERT_FOLD=0 plays the turn
    // out (default ON; heurarm GROZOTH_KO_CERT_FOLD).
    bool KillOnlyCertFold() const override;
    // THE CERTIFIED-FLOOR WAVE SKIP (G4; DecisionProvider::CertFloorWaveFold): a certified node whose best already wins
    // by turn + 1 walks no strictly-better-only wave (identity). MTG_GROZOTH_WAVE_FLOOR_FOLD=0 walks them (default ON;
    // heurarm GROZOTH_WAVE_FLOOR_FOLD).
    bool CertFloorWaveFold() const override;
    // THE POST-COMBAT AND HORIZON VOUCHES (G4; the state-aware forms, DecisionProvider::PostCombatCannotKillHere etc.).
    // Checked card by card against the 26-name pool (GrozothKnownCard): nothing after combat deals damage, drains, makes a
    // player lose life, poisons, mills or wins (Apex Altisaur fights only a creature we do not control; Terastodon
    // destroys noncreature permanents; Myojin and Tooth and Nail put creatures, which are summoning-sick; no extra
    // combat), and nothing grants haste or pumps. So with an AUDITED pool (GrozothPoolAudited at `s`): no post-combat
    // kill (MTG_KO_M2_NO_REACH, MTG_FSL_EDGE_NO_REACH), and on the horizon turn no post-combat plan moves the life-only
    // grade (MTG_HORIZON_M2_NO_REACH). The horizon MAIN 1 vouch (MTG_HORIZON_M1_NO_REACH) holds when, in addition, no
    // creature of ours that can attack this turn has Grozoth's "{4}: loses defender" -- the one pre-combat action in the
    // pool that adds damage; every other main-1 action only adds summoning-sick bodies. MTG_GROZOTH_POSTCOMBAT_INERT=0
    // withdraws all three (default ON; heurarm GROZOTH_POSTCOMBAT_INERT). Off in human play and under MTG_UNPRUNED.
    bool PostCombatCannotKillHere(const GameState& s) const override;
    bool HorizonM2GradeInertHere(const GameState& s) const override { return PostCombatCannotKillHere(s); }
    bool HorizonM1GradeInertHere(const GameState& s) const override;
    // Grozoth's "search your library for any number of cards that have mana value 9" (USER Q3: the full count). Every
    // legal copy, in library order -- the base list at its uncapped count, stated here as this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override { return h == RequiredHeuristic::TutorHandPut; }
    std::vector<std::string> TutorHandPutList(const GameState& s, int controller, const CardParams& pp,
                                              int max_puts) const override;
    // THE FETCH POLICY (USER Q7 default: width 1, hand-aware; Stage 1 fetch-hold review: no state earns the hold, so
    // ConsiderFetchHold stays the base false). Targets in this library: Breeding Pool, Temple Garden, Forest.
    // Order: (1) a colour the hand demands more of than our sources make (U: Grozoth UUU / transmute UU / Trinket Mage;
    // W: Iona / Blazing Archon WWW), the larger deficit first; (2) with Fastbond out, no untapper, and no colour
    // deficit, the Forest (it enters untapped for free; a shock costs 2 life or a tapped land); (3) Breeding Pool, then
    // Temple Garden, then the Forest (U is the deck's second colour); (4) name. The battlefield-fetch picks read the
    // same list (LandSearchFetchPickOrder / Width). One target searched: FetchTopPickOnly.
    std::vector<std::string> FetchCandidates(const GameState& s, int controller, const CardParams& fetch_pp) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState&, int, const CardParams&,
                                                   const std::vector<std::string>& ranked) const override
    { return FetchTopPickOnly(ranked); }
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    // TOOTH AND NAIL (MTG_GROZOTH_TN_FOLD, default ON; heurarm GROZOTH_TN_FOLD). Two SOUND dominance folds on the
    // searched (mode, library pair, put pair) tuple:
    //   F1  entwined with nothing put == the search mode alone plus {2}: dropped (that tuple is enumerated).
    //   F4  a put set smaller than two while an UNCONTESTED creature card is available (hand, or found by the entwined
    //       search) and not put: dropped -- the tuple that also puts it is enumerated. A put body is a free body; a held
    //       one's only uses here are to be cast (the put gives the same ETB for nothing), Grozoth's transmute (its ETB
    //       takes every MV-9 card, the transmute one) or a later put. CONTESTED (searched in/out): PutFromHandContested
    //       (Nullstone Gargoyle, Myojin's cast-only counter, ...), Terastodon (its ETB K is the USER's projection, not
    //       searched on a put), a legend we control or already put, and any card outside the audited list.
    //   plus the USER's Q5 fold (MTG_POWER_ONLY_BODY_FOLD): a library pick of an ability-less body is dropped while a
    //   body that dominates it (PowerOnlyBodyDominatedBy: no less power, no harder to cast) has an unpicked library copy
    //   -- the substituted tuple is enumerated; only which body stays in the library differs.
    // Entwine and every mode stay searched. Human play and MTG_UNPRUNED=Tutor bypass the hook (TurnSolver).
    bool ToothAndNailCandidateOk(const GameState& s, int controller, int mode, const std::vector<std::string>& lib,
                                 const std::vector<std::string>& put) const override;
    // F3 THE LAND-ENTRY COMMUTATION CLASS (C 6.3; MTG_GROZOTH_LAND_ORDER, default ON; heurarm GROZOTH_LAND_ORDER). Read
    // by the adopted first-reached dedup (MTG_FOLD_LAND_ORDER_SEEN, TurnSolver SeenKey) -- an identity on post-apply
    // states equal up to the positions of same-class lands. Class 0: the Forest and Gemstone Mine (enter untapped, no
    // choice, no trigger), and a shock under EXACTLY one untapper (the autonomous decline is fixed, Amulet untaps it,
    // nothing floats). -1 (order-sensitive): a Karoo, a fetch, a shock with a live pay choice (no untapper), a shock
    // under two or more untappers (its extra untaps float a CHOSEN colour), and any land outside the audited list.
    int LandEntryOrderClass(const GameState& s, int controller, const CardDefinition& def) const override;
    // F6 EQUIVALENT FETCHES (MTG_GROZOTH_FETCH_FOLD, default ON; heurarm GROZOTH_FETCH_FOLD). Two fetchlands with the same
    // costs whose findable sets agree on EVERY land card in our library are the same land forever (nothing here puts a
    // card into the library), so with both in hand only the name-first is offered as the drop. Windswept Heath and
    // Wooded Foothills in this library (every target is a Forest). Identity fold.
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    // F5 THE REDUNDANT SECOND AZUSA (MTG_GROZOTH_REDUNDANT_LEGEND, default ON; heurarm GROZOTH_REDUNDANT_LEGEND). Azusa,
    // Lost but Seeking is a vanilla body plus a static (two extra land drops); a second copy dies to the legend rule
    // and the drops stay two. In the audited pool nothing watches a creature cast (Nullstone counts noncreature
    // spells), an entry, a death or the graveyard, and nothing rewards mana spent or a smaller hand, so not casting
    // weakly dominates. Both halves (a copy in play; two copies in hand) via DuplicateLegendDominated.
    bool DuplicateLegendDominated(const GameState& s, int controller, const CardDefinition& def) const override;
    // TERASTODON'S VICTIM ORDER -- a PROPOSAL arm only (USER Q4: the USER's Forests-first order stays the default).
    // MTG_GROZOTH_TERA_ORDER, DEFAULT OFF (heurarm GROZOTH_TERA_ORDER): spent land engines, surplus Amulets, the Forest,
    // Gemstone Mine and the shocks before the Karoos, Sol Ring and Mana Reflection. See the .cpp.
    int EtbDestroyVictimClass(const GameState& s, int controller, const Permanent& q) const override;
};

class LastStandProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented,
               "IMPLEMENTED 2026-12-24 (slow-games work): opponent life > every creature's power + exalted + Last Stand's "
               "drain (2 x Swamps) x the Last Stands the turn's mana can resolve, over a reviewed 75." }; }
    // THE WINLESS CERTIFICATE (DecisionProvider::ProvenWinlessThisTurn). Over the REVIEWED 75 (any other card in our
    // zones -> no claim) the opponent loses life only to combat and to Last Stand's "loses 2 life for each Swamp"; no
    // haste, no pump, no burn, no mill, no poison, no alternate win. Bound: the power of every creature we control
    // (tapped or sick included) + one per exalted permanent, plus R x per-Swamp x S over R = 0 .. M/5 Last Stand
    // resolutions (every route -- hard cast, Bring to Light's free cast, a wish / tutor / Treasured Find first -- costs
    // >= 5 of the turn's mana M = untapped lands + unused land drops + floating mana) with S = our lands + unused drops
    // + (M - 5R) (every land beyond a drop -- Nature's Lore, Farseek, Krosan Verge, Dryad's extra drop, Ignis -- costs
    // >= 1 net mana). The opponent's library must still hold a card (a deck-out at its next draw is credited to this
    // round).
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;
    // THE FREE-TURN REACH CERTIFICATE (DecisionProvider::OpponentLockUnreachableThisTurn; MTG_LS_LOCK_REACH, heurarm
    // slot, DEFAULT ON). Mind Sludge reaches the opponent's hand, so the engine's hand-reading certificate never applies
    // to this deck and every turn-edge prune stood down at every node. Over the reviewed 75 the only cards that can
    // lock are Global Ruin (lands) and Mind Sludge (hand), each resolution >= 5 of the M mana left this turn
    // (Decimate needs an artifact, and nothing in the 75 makes one; Qasali / Eviction / Pulse / Decay touch no plain
    // land). Head 1 is proven to end its coming turn controlling a land AND holding a nonland when:
    //   * M >= 10 with both reachable: a land with a PRINTED basic type (Global Ruin keeps one per type) and a nonland
    //     that outlasts every discard (its next draw -- nothing here touches its library -- or plain nonlands in hand
    //     beyond R = M/5 Mind Sludges x a land-count bound);
    //   * otherwise at most one resolves, and BOTH cases hold: (A) Global Ruin, hand intact -- a typed land or a SURE
    //     land in hand (the engine's own rule: its drop refills an empty board), and any nonland in hand or on top;
    //     (B) no Global Ruin -- any plain land of head 1 survives (or, with no discard, the sure land), and a nonland
    //     outlasts the discards.
    // Checked by MTG_FREE_TURN_REACH_AUDIT (UNSOUND must be 0).
    bool OpponentLockUnreachableThisTurn(const GameState& s) const override;
    const char* Name() const override { return "LastStand"; }
    bool PlaysOnlySecondMain() const override { return true; }
    bool Main1LandDropFolded(const GameState& s) const override;
    std::vector<int> EtbDigCandidates(const GameState& s, int controller, const std::vector<Card>& examined,
                                      const std::vector<int>& legal) const override;
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    // Provider-owned narrowing of land-search pins. The full menu is restored by
    // MTG_LS_LAND_SEARCH_ONE=0 and remains available to human play / MTG_UNPRUNE=landpick.
    int LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                            bool basic_only, bool share_land_type, std::uint16_t subtype,
                            const std::vector<std::vector<std::string>>& picks) const override;
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::EtbDigPick; }
    // GROUP E (the Glittering Wish sideboard) SELF-HARM FOLDS, autonomous only (human play never asks these hooks).
    // SOUND dominance folds, DEFAULT ON (MTG_LS_SELF_HARM_FOLD=0 restores the full menu): nothing in this 75 rewards
    // one of our permanents dying, leaving or reaching the graveyard (no death / leave watcher; Treasured Find returning
    // a permanent we destroyed is dominated by never destroying it), so a removal spent on our own permanent is
    // dominated by not casting / activating it.
    //   * OffersDestroyOwnTarget: no own victim for Abrupt Decay / Maelstrom Pulse (destroy_target_nonland_permanent)
    //     or for Qasali Pridemage's searched target (sac_outlet_destroy_artifact_enchantment).
    //   * MercilessEvictionModeOffered: a mode whose exiled set holds no opponent permanent is withheld.
    // NOT folded: Decimate (it always takes one of our enchantments but also opponent land / creature -- a real trade).
    // RE-VERIFY on any list change that adds a death / leave / graveyard payoff.
    bool OffersDestroyOwnTarget(const GameState& s, const CardDefinition& spell, const Permanent& victim) const override;
    bool MercilessEvictionModeOffered(const GameState& s, int controller, int mode) const override;
    // THE LOCK PIECES (group B). Mind Sludge at OURSELVES is never offered (SOUND: nothing in the 75 rewards our own
    // discard -- no madness, no discard payoff; Treasured Find rebuying a discarded card is dominated by keeping it).
    // Global Ruin keeps only inclusion-MAXIMAL sets (SOUND: a kept land dominates the same land sacrificed -- it still
    // gives this turn's mana, every later turn's, and one more count to Last Stand; no land here has a drawback).
    // LOCK-ONLY (USER 2026-12-24, lossy, MTG_LS_LOCK_ONLY default ON, A/B owed): Global Ruin is cast only where it can
    // strip every opponent land (GlobalRuinCanLock), Mind Sludge at the opponent only where its discards can empty the
    // opponent's nonland hand (MindSludgeCanLock, an optimistic Swamp count).
    bool OffersDiscardSpellTarget(const GameState& s, const CardDefinition& spell, bool at_opponent) const override;
    bool OffersGlobalRuinCast(const GameState& s, const CardDefinition& spell) const override;
    void RestrictGlobalRuinKeeps(const GameState& s, std::vector<std::vector<int>>& menu) const override;
    // DRYAD ARBOR on the land drop's fetch (USER 2026-12-24: "considering Dryad Arbor when there is no opponent target
    // make sense. Naturally, that is only if our current line allows this. Dryad Arbor has summoning sickness, so we
    // must be able to handle not having its mana in this turn."): an EXTRA fan target while no opponent creature is a
    // legal Last Stand target and a Last Stand (or a converge tutor that can free-cast it) is in hand. Widening only;
    // the search decides whether the line works (CanTap already refuses a summoning-sick creature land's {T}).
    std::string OnPlayFetchExtraTarget(const GameState& s, const CardDefinition& fetch) const override;
    // BRING TO LIGHT TARGETS (group C; USER 2026-12-24, autonomous only -- human play and MTG_UNPRUNED=tutor keep every
    // legal target): a RESTRICTION + ORDER of the converge tutor's candidates (TutorCandidates for a
    // tutor_max_mv_is_converge search):
    //   "Castable effectively" (USER Q9, 2026-12-24: "Yes, or if we can play a creature or fetch Dryad Arbor in the line
    //   while still paying the necessary costs."): Last Stand's five colours payable from the board now AND either a
    //   legal creature target now OR a creature line (LastStandCreatureLine: a land creature played from hand, a hand
    //   creature, or a fetch / land search that the search really offers Dryad Arbor from) payable ON TOP of those five
    //   colours. An ESTIMATE, conservative by construction: a route it cannot prove reads "not castable" (case 3, the
    //   superset), never "castable".
    //   1. Last Stand would KILL (castable with a creature target NOW, and the opponent's life <= 2 x our Swamps now):
    //      Last Stand alone. (A target that only the line makes keeps case 2's wider list.)
    //   2. Last Stand castable: Last Stand, Global Ruin / Mind Sludge only where they can lock (MTG_LS_LOCK_ONLY), and
    //      the creatures (Dryad of the Ilysian Grove) while there is no creature target now or we control no land-type
    //      grantor (Prismatic Omen / Dryad / Urborg). Nothing else ("we don't want anything but Last Stand once it can
    //      be cast effectively").
    //   3. Otherwise: every candidate except Bring to Light (converge 0: finds only Dryad Arbor), Dryad Arbor (cannot
    //      be cast; "too painful") and the lock pieces that cannot lock. Last Stand first (the order).
    // MTG_LS_BTL_POLICY (DEFAULT ON, lossy, A/B owed; =0 -> Generic's full list).
    // SIDEBOARD REMOVAL (USER Q8, 2026-12-24: "I wouldn't make a complex prune for Decimate, but I would consider pruning
    // searching it in goldfishing. Same with other removal or sweepers in the sideboard ... I think I would probably
    // rather just prune them."): every tutor (Glittering Wish, Treasured Find, a nested pick) drops Decimate, Maelstrom
    // Pulse, Abrupt Decay and Merciless Eviction (LastStandSideRemoval), and CollectedActionAllowed drops their casts
    // and Qasali Pridemage's sacrifice-destroy activation (Qasali itself stays a wishable creature -- a Last Stand
    // target). MTG_LS_PRUNE_SIDE_REMOVAL (heurarm slot, DEFAULT ON per the USER, lossy, A/B owed); human play and
    // MTG_UNPRUNED keep every option.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // TAKE-DOMINANCE of Bring to Light's free cast: casting the found card never does worse than leaving it exiled,
    // except Global Ruin (it sacrifices our own lands too), whose take / decline stays branched.
    bool FreeCastTakeDominated(const GameState& s, int controller, const CardDefinition& hit) const override;
    // THE DISCARD KEEP-BUCKETS (USER, approved 2026-12-24; ledger "DRAFT -- Last Stand discard keep-buckets" and the
    // USER's replies under it). Last Stand draws N then discards N: autonomous play keeps ONE set, the bucket answer
    // (DiscardSetPick, read by DiscardSetCandidates with Last Stand as host), and the searched discard fan is pruned to
    // it (PutBackSingleCandidate -- this 75 holds no other put-back host). Keep slots = the cards left after the
    // discard, filled in priority K1 next Last Stand (else one finder: Bring to Light > Glittering Wish > Grim Tutor),
    // K2 land-type grantor while we control none, K3 creature target while neither side has a creature AFTER Last
    // Stand's own effects (its Saprolings count; a lethally damaged target does not), K4 mana (five colours present:
    // the next land drop(s), Swamp-adding and untapped first; else lands + ramp for the missing colours, then toward
    // 5 mana), K5 spare slots to further Last Stands / finders, K6 ramp, K7 lock pieces that can lock; the rest is
    // fodder. A bucket is a role with a cap judged against the battlefield, never a flat order. MTG_LS_DISCARD_KEEP
    // (heurarm slot, DEFAULT ON); human play and MTG_UNPRUNED keep every set.
    std::vector<int> DiscardSetPick(const GameState& s, int controller, int n, const CardDefinition& host) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
};

// GREEN STOMPY (mono-green stompy: Arbor Elf / Utopia Sprawl / Wild Growth ramp into Gigantosaurus, Primalcrux,
// Primordial Hydra, Rancor, Lightning Greaves, Overwhelming Stampede; onboarding 2026-12-20). Its own provider per the
// always-own-a-provider rule: by its shared cards alone the deck would ride HydrasProvider (Primordial Hydra's
// upkeep_double_self_counters sets `hydras`, which routes above `stompy` -- Arbor Elf's mana_requires_land_subtype --
// and `melira_pod` -- Kitchen Finks' persist), whose USER-owned Hydras cast order, max-X Hydra rule and discard buckets
// belong to another deck. A DeckProvider derivation, so every hook it does not override inherits Generic byte-for-
// byte. Signature: the deck's own new params (Primalcrux's pt_equals_devotion_color, Overwhelming Stampede's
// resolve_team_pump_greatest_power, Indrik Stomphowler's etb_destroy_artifact_enchantment), OR-ed across three cards
// so no single deckbuilding swap loses it; carried by no other deck, so it routes FIRST.
class GreenStompyProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage is combat only (Gigantosaurus 10/10, Primalcrux at the "
               "board's green pips, Primordial Hydra's doubling counters, Rancor +2, Overwhelming Stampede's +X/+X "
               "where X is the greatest power), against a passive opponent that never blocks. A winless-this-turn "
               "bound must cap the turn's mana including Utopia Sprawl / Wild Growth and Arbor Elf's untap, the "
               "Stampede pump on every ready attacker, the chroma growth from this turn's green casts, and the "
               "haste source (Lightning Greaves) for bodies cast this turn." }; }
    const char* Name() const override { return "GreenStompy"; }
    // The drafted keep lines (DiscardKeepLines.cpp): MTG_GREEN_STOMPY_BUCKET_DISCARD = the cleanup discard,
    // MTG_GREEN_STOMPY_BUCKET_BOTTOM = London bottoming before a keep table. Both DEFAULT OFF: USER review pending.
    static bool BucketDiscardOn();
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
        const std::vector<std::string>* required_pieces = nullptr) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
    // The USER-approved full order (2026-12-30) places the mana engine, Greaves, Garruk and bodies before Rancor,
    // then Overwhelming Stampede. The trial is DEFAULT OFF; its off arm keeps the earlier Stampede-last tier.
    int         CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool        CastOrderTotalByName() const override;
    const char* CastOrderTierName(int rank) const override;
    // Indrik Stomphowler's own-side destroy (the target classes of its searched DA<n> axis, and the unpinned leaf pick
    // through EtbDestroyArtEnchTargetPick): ORDER ONLY, never a drop -- every class stays a searched variant. USER
    // ruling 2026-12-20 (verbatim in DecisionProviders.cpp). After the base rule (the opponent's permanents, then an
    // indestructible one of ours, a legal no-op):
    //   1. Exploration, always.
    //   2. A land Aura (tapped host first) when we are NEAR WINNING (next attack's CombatPowerOf sum, less the Aura's
    //      pips on our chroma bodies, >= the opponent's life) or have SIGNIFICANT EXCESS MANA (next turn's mana less
    //      the Aura's still casts the highest-MV castable hand card; 0 if none).
    //   3. Rancor (returns to hand, recast for {G}).
    //   4. Lightning Greaves and the remaining land Auras by computed cost, the cheaper first: Greaves = the haste
    //      damage lost (most live power of hand creatures castable next turn within next turn's mana; 0 with a second
    //      haste Equipment out); a land Aura = (top castable MV at next turn's mana - at that mana less its yield) x
    //      that card's impact (its power, or a constant for a non-creature). Ties: a land Aura on a tapped host, then
    //      the Equipment, then a land Aura on an untapped host.
    //   5. The rest.
    // A pure function of board and hand (no phase read: executor and rollout rank identically). The Indrik being cast
    // counts the same at emission (in hand) and at resolution (entered this turn). USER-owned ordering.
    void CastTriggerTargetOrder(const GameState& s, int controller, bool destroy,
                                std::vector<int>& class_reps) const override;
    // An Indrik cast whose searched pin names a card still in HAND ("DA<n>": cast that card, then destroy it -- the
    // Rancor sponge) is sequenced right AFTER that card's rank, so both apply worlds cast the named card first and the
    // pin finds it on the battlefield. Every other cast keeps its rank (identity).
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    // Garruk, Caller of Beasts' emblem search (the GarrukEmblemTutorSpec, identified by address): ORDER ONLY -- every
    // library creature name stays (the emblem's pin fans every rank). Highest projected power first (printed power plus
    // the CDA a creature would have on entering -- Primalcrux's chroma counts the board's green pips and its own six),
    // so the unpinned default (beyond the horizon, the d0 runner, the human prompt's preselection) is the biggest body
    // (Gigantosaurus / Primalcrux), not the library's first creature. Ties keep Generic's order. Every other search:
    // Generic. PROVISIONAL, USER-owned ordering.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // Mosswort Bridge's free play trails every other activation of the pass (rank 1; everything else 0 = the
    // enumeration order, as before): a Garruk -3 put or any other trailing activation that raises the creatures' total
    // power runs first, so the condition reads it. The free card's own follow-ups (an equip onto a free creature, a land
    // drop after a free Exploration) are the site-9 continuation's. Order only. PROVISIONAL.
    int ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // Utopia Sprawl's colour (the ETB choice axis): GREEN ONLY, a SOUND fold (default ON, no flag). Every coloured pip
    // in the 60 is {G} or a {G/W} hybrid (Kitchen Finks), and Mosswort Bridge's play cost is {G}, so a green mana pays
    // everything any other colour's mana can pay: green weakly dominates, nothing is unfindable at any budget. The
    // proof is re-checked at runtime over the controller's cards in every zone (GreenStompyListSpendsNonGreen); a
    // broken proof (a screening arm) returns the full fan. MTG_UNPRUNE=etbcolor opens it too. Human play never asks.
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller, const CardDefinition& def) const override;
};

// Panglacial Ramp (WBG; decks/Panglacial Ramp, 2026-12-24): Exploration / Burgeoning and land searches into Mirari's Wake,
// a lethal Debt to the Deathless, and Panglacial Wurms cast from the library during a search. Every USER-owned default
// here is PROVISIONAL (docs/design/analysis-Panglacial Ramp.md lists what the user still has to approve).
class PanglacialRampProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. A winless-turn bound must price every land tap at 1 + the Wakes "
               "(a Wake cast this turn included), every land drop and search this turn, the largest Debt to the "
               "Deathless that mana funds (2X per opponent), and the Wurms' combat with the Wake anthem." }; }
    const char* Name() const override { return "PanglacialRamp"; }
    // The deck's TOTAL cast order (MTG_PANGLACIAL_ORDER, DEFAULT ON; =0 restores the generic tiers). See the definition.
    int         CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    bool        OrderOpaqueCastsByRank() const override;
    // Farewell / Merciless Eviction are never cast autonomously: SOUND here. The passive opponent's permanents never
    // attack, block or act, nothing in the list reads a graveyard, and each mode can only exile our own Wakes, land
    // enchantments and Wurms. Human play and MTG_UNPRUNE=uacast still see every mode.
    bool OffersExileAllModesCast(const GameState&, const CardDefinition&) const override { return false; }
    // Debt to the Deathless at X = 0 is dropped: it spends {W}{W}{B}{B} and the card for no effect (no cast trigger, no
    // graveyard reader, and a spare card can be discarded at cleanup). SOUND. Every X >= 1 stays searched.
    std::vector<int> XCandidates(const GameState& s, const CardDefinition& def, int max_affordable) const override;
    // A shock land Burgeoning puts onto the battlefield during the opponent's turn enters TAPPED, 2 life saved: it
    // untaps in our untap step, and this list has one use for its mana before that: a land search that casts a
    // Panglacial Wurm on the opponent's turn. For that case the untapped entry is a searched option of the put itself
    // (OffMainShockUntapOffered, SpellEffects.h); this is the default beside it.
    // Per deck, not a general rule: another list may want the untapped land then (an instant, an off-turn activation).
    // On our own turn it also enters tapped when its mana can pay for nothing this turn (LandManaIdleThisTurn, .cpp).
    bool LandEntersUntapped(const GameState& s, const CardDefinition& def, bool heuristic) const override;
    // The hand's payoffs a payment before a breakpoint cannot see (Cultivate's basic, an Exploration drop): see the .cpp.
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override;
    // Identity folds, each with its argument at the definition. None removes a line.
    bool FoldsDuplicateSearchPlans() const override { return true; }
    int  LandEntryOrderClass(const GameState& s, int controller, const CardDefinition& def) const override;
    bool PlanIdentityFoldLive(const GameState& s) const override;
    void PlanIdentityFold(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    // CLEANUP DISCARD: the USER's buckets (MTG_PANGLACIAL_BUCKET_DISCARD, DEFAULT ON; 2026-12-27, verbatim at the
    // definition): four mana cards (two of them acceleration), one Debt, one Wake, one Exploration.
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
                                              const std::vector<std::string>* required_pieces) const override;
    // Pre-game safe: the buckets read the board only as counts (lands, a Wake, an extra land drop), so on an empty board
    // they rank the hand alone. The USER wrote the ladder with the mulligan bottom in mind (2026-12-27).
    bool HasCleanupDiscardPolicy(const GameState& s) const override;
    bool ShipsBucketBottoming(const GameState& s) const override;
    // THE LAND SEARCHES (MTG_PANGLACIAL_LAND_PRUNE, DEFAULT ON; the USER's rule, verbatim at the definition): two green
    // sources, then a colour the hand needs and we lack, then two white and two black, then more green. Every search
    // keeps the best pick; Cultivate / Kodama's Reach keep the best pair both ways round (which one enters); a fetchland
    // whose best pick enters tapped (the Triome) also keeps the best untapped one. Human play and MTG_UNPRUNE=landpick
    // see everything. The per-line fetch ranking is off with it: that route enumerates every target and picks one.
    bool FetchLineRankEnabled(const GameState& s) const override;
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             const std::vector<std::vector<std::string>>& picks) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    int  OnPlayFetchWidth(const GameState& s, const CardDefinition& fetch) const override;
};

// WILD PAIR (W/B/G creature-toolbox: Wild Pair fetches a creature of the same total power + toughness off every
// creature cast from hand -- Phyrexian Dreadnought 24, Hunted Horror / Griselbrand / Iona / Serra's Emissary /
// Elderscale Wurm 14, Rhonas / Gisela / Ashen Rider / Arbiter 10 -- fed by Enlightened Tutor, Sterling Grove, Lotus
// Bloom, depletion and storage lands; onboarding 2026-12-25, docs/design/analysis-Wild Pair.md). Its own provider per
// the always-own-a-provider rule: by its shared cards alone the deck would ride StorageLandsProvider (Rushwood Grove
// and Hollow Trees, GREEN storage lands, set `storage_lands`, which routes above `enchanted_evening` -- Sterling
// Grove's shroud grant -- and `gift` -- Hunted Horror's etb_opp_creates_tokens), whose Drop of Honey prune, cleanup
// buckets and storage-name ranking belong to another deck. A DeckProvider derivation, so every hook it does not
// override inherits Generic byte-for-byte. Signature: the deck's own new params, OR-ed across two cards so one
// deckbuilding swap cannot lose it -- Wild Pair's cast_creature_enter_tutor_same_total_pt and Phyrexian Dreadnought's
// etb_sacrifice_unless_sac_total_power (never a land, never a colourless staple); carried by no other deck, so it routes
// FIRST, above `storage_lands`.
//
// HOOKS OWNED BY LATER BATCHES (named so an integrator knows where each lands; none is declared yet, so each
// inherits Generic): B2 -- RestrictedSecondMainLive / MayOpenRestrictedSecondMain / RestrictedSecondMainAdmits for
// Griselbrand's post-combat activation (the Speaker of the Heavens shape; main 1 vs main 2 is USER-owned, PROVISIONAL
// default ON); B3 -- the Wild Pair fetch ORDER (TutorCandidates for the Wild Pair spec, ordering only) and the
// Dreadnought sacrifice-set ORDER; B4 -- Ashen Rider's target ORDER (opponent permanents first, ordering only) and
// Serra's Emissary's card-type menu (Land weakly dominates the folded inert type in this list). ClassifiesMainPhases
// must stay OFF (the Generic default) unless the main-phase classifier learns that a power-4+ creature cast pre-combat
// enables Rhonas's attack (ClassifyMainPhase sends a non-haste body to main 2).
class WildPairProvider : public DeckProvider
{
public:
    const char* Name() const override { return "WildPair"; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-this-turn proof must bound, over the Wild Pair pairing graph, every creature "
               "a cast from hand can put this turn (one fetch per Wild Pair in play or cast earlier, a fetched "
               "creature never retriggers), the Phyrexian Dreadnought keep-or-sacrifice outcome, Rhonas's attack "
               "gate (another creature with power 4+) and its repeatable {2}{G} +2/+0 pump, Gisela's doubling, "
               "Griselbrand's pay-7-draw-7 (a mid-turn hand refill), Lotus Bloom / storage-land / depletion-land "
               "bursts and Enlightened Tutor / Sterling Grove putting Wild Pair or a Dreadnought on top. Haste: none "
               "in the list, so this turn's attackers are the CanAttackFull set -- the one bound that is easy." }; }
    // Storage activation amount -- PROVISIONAL default (a per-deck USER rule; USER to confirm for this deck). The USER's
    // Storage Lands ruling (2026-12-04), VERBATIM: "You need to choose the amount and that should just be based on what
    // you need to cast". Adopted here because its reason ("not how it works in real games") is general: each storage
    // activation removes exactly what the line's casts need, so unspent counters stay banked for the 8-9 mana
    // hard-casts (Griselbrand, Ashen Rider, Iona). The base default (StorageAmount::All) is the alternative.
    StorageAmount StorageActivationAmount(const GameState&) const override { return StorageAmount::PlanExact; }
    // STORAGE SELECTION (USER 2026-12-25, VERBATIM: "Yes, but we should try to prevent the need to tap other storage lands
    // or Lotus Blooms etc. even if that costs us additional counters. We should not pick a few counters from here a few
    // from there."): the per-cast storage refit counts every banked source tapped (storage, depletion, charge) as its first
    // term (DecisionProvider::StorageFitCountsEveryBankedSource). MTG_WILDPAIR_STORAGE_FEWEST_BANKED, DEFAULT ON
    // (USER-directed); =0 -> the shared storage-only key. Lotus Bloom is already last (an on-demand crack, ManaPayment.cpp).
    bool StorageFitCountsEveryBankedSource() const override;
    // THE RESTRICTED POST-COMBAT MAIN (Wild Pair B2, narrowed 2026-12-25 on the USER's "figure out a way to make it
    // cheaper"; DecisionProviders.cpp WildPairSecondMainLive). Main 1 vs main 2 is the USER's call per deck: DEFAULT OFF
    // (USER 2026-12-27; MTG_WILDPAIR_M2=1 opens it). Opens ONLY when combat created a NEW Griselbrand pay-7 activation (his
    // lifelink, doubled by Gisela, raised floor((life - 1) / 7) above its value at combat start, GameState::life_at_combat).
    // 2026-12-26 USABLE-THIS-TURN FOLD (MTG_WILDPAIR_M2_USABLE, DEFAULT ON, sound): it also needs a drawn card to be
    // usable THIS turn (among the library's top 7k: a land with the drop open, a suspend card, a spell the available mana
    // pays; or mana up + an affordable tutor-to-top / Wild Pair shuffle / life setter); otherwise drawing in the next
    // main 1 weakly dominates (proof at WildPairSecondMainLive).
    // The Dreadnought clause is deleted (ruling (c) made it dead). The menu admits EVERYTHING (the base
    // RestrictedSecondMainAdmits): the drawn seven include lands and spells the untapped mana pays. NOT
    // DeckUsesSecondMain (a main 2 every turn, 1.6-4x).
    bool RestrictedSecondMainLive(const GameState& s) const override;
    // Deck-level: follows MTG_WILDPAIR_M2 (DEFAULT OFF), so with the phase off Wild Pair is a no-main-2 deck everywhere
    // that asks (TurnSolver's kill-only leaf, LeafKillOnlyNoM2), not just at RestrictedSecondMainLive.
    bool MayOpenRestrictedSecondMain() const override;
    // CAST ORDER -- a FULL, tie-free order over every nonland card of the list (USER 2026-12-25: "Yes, Wild Pair should go
    // first, but you should create a full order for review."). DRAFT, USER to review: the table and the per-rank reasons
    // are in DecisionProviders.cpp (WildPairProvider::CastOrderRank) and docs/design/analysis-Wild Pair.md ("Cast order --
    // DRAFT"). Lotus Bloom 0, Wild Pair 10, Phyrexian Dreadnought 20, Gisela 30, Serra's Emissary 40, Elderscale Wurm 50,
    // Hunted Horror 60, Rhonas 70, Ashen Rider 80, Griselbrand 90, Iona 100, Arbiter of Knollridge 110, Enlightened Tutor
    // 120, Sterling Grove 130; an off-list card (a screening arm) lands by its generic tier (accelerant 5, creature 105,
    // anything else 200 + generic). No CastOrderRankLatest ranges: the deck does not opt into breakpoint condemnation,
    // the ranges' only consumer, so a range would be inert. CastOrderTotalByName: an off-list tie falls to the name.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override { return true; }
    const char* CastOrderTierName(int rank) const override;
    // ACTIVATION ORDER (USER 2026-12-26, VERBATIM: "That sounds fine, though we should also add activated abilities like
    // Griselbrand's to the list as well."): the trailing activation pass (after every cast; TurnSolver::
    // OrderTrailingActivations, executor and rollout alike) runs Sterling Grove's sacrifice 1010, then Rhonas's pump 1020,
    // then Griselbrand's pay-7 draw 1030 LAST; an off-list activation 1025 (before the draw). Every rank distinct (USER
    // 2026-12-26: "we should make the order full with one item per line"). ORDERING ONLY. MTG_WILDPAIR_ACT_ORDER,
    // DEFAULT ON; =0 -> no opinion (battlefield-index order). Reasons in DecisionProviders.cpp.
    int ActivationOrderRank(const GameState& s, const CardDefinition& def) const override;
    static bool ActOrderOn();
    // Wild Pair's fetch (a WildPairTutorSpec, marked by tutor_exact_total_pt >= 0): ORDER ONLY -- every distinct library
    // name with the entrant's total stays (the champion-stream probe-and-fan branches every rank plus the decline, B6a). The front is the unpinned
    // default (beyond the horizon, the d0 runner, the human prompt's preselection): a legend we already control last (it
    // dies to the legend rule), then the clauses that cost us (Arbiter of Knollridge raises the opponent's life too;
    // Hunted Horror gifts the opponent two Centaurs, which also end any free-turn lock), then what the body adds (Gisela
    // doubles our damage, Griselbrand draws seven), then printed power. Ties keep Generic's (library) order. Every other
    // search: Generic. PROVISIONAL, USER-owned ordering.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // Phyrexian Dreadnought's sacrifice-set menu: ORDER ONLY (see DecisionProvider::OrderSacPowerMenu). Front = keep the
    // Dreadnought; then lose the least power that could still ATTACK this turn (an untapped creature that is not summoning
    // sick, and a Rhonas only while another power-4 creature would remain), then the least total power, then the fewest
    // bodies; sets that include an Ashen Rider for its exile follow their plain twin. PROVISIONAL, USER-owned ordering.
    void OrderSacPowerMenu(const GameState& s, int controller, int entrant_number,
                           std::vector<std::vector<int>>& options) const override;
    // THE DREADNOUGHT PRUNES (USER 2026-12-25, VERBATIM: "Dreadnoughts should only sacrifice other Dreadnoughts off Wild
    // Pair. It should be pruned in casting because it is literally strictly worse in Goldfish. (the creatures you sacrifice
    // are at least 12 power)"). MTG_WILDPAIR_DREADNOUGHT_PRUNE, DEFAULT ON (USER-directed); =0 restores the full menu and
    // the unrestricted cast. Autonomous play only (human play keeps both). See DecisionProviders.cpp for the argument.
    //   * PruneSacPowerMenu: the menu is the ONE option "sacrifice the other Dreadnought that entered this turn" (the Wild
    //     Pair partner) with no "sacrifice it" decline; with no such partner, no set at all (the Dreadnought sacrifices
    //     itself).
    //   * CollectedActionAllowed: a Dreadnought cast from hand is offered only when its Wild Pair trigger can fetch another
    //     Dreadnought -- one in our library AND a Wild Pair on our battlefield or in our hand (cast in the same plan; it
    //     ranks first). The idle pass and every other action are untouched.
    bool PruneSacPowerMenu(const GameState& s, int controller, int entrant_number,
                           std::vector<std::vector<int>>& options) const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // THE ASHEN RIDER PRUNE (USER 2026-12-25, VERBATIM: "We should actually prune Ashen Rider's trigger to one of the
    // opponent's permanents as long as they have some. I suppose we should prioritize creatures, largest first, and then
    // lands."). MTG_WILDPAIR_RIDER_PRUNE, DEFAULT ON (USER-directed); =0 restores the base order and the full fan.
    //   * CastTriggerTargetOrder: the opponent's creatures largest first (power, then toughness), its lands (any: the lock
    //     reads land presence), its other permanents, then our side in the base order.
    //   * ExileTargetTriggerOneOpponentPick: the Rider's trigger keeps only that front option while it is an opponent
    //     permanent; with no legal opponent target our side stays searched. Autonomous play only (the viewer keeps all).
    void CastTriggerTargetOrder(const GameState& s, int controller, bool destroy,
                                std::vector<int>& class_reps) const override;
    bool ExileTargetTriggerOneOpponentPick(const GameState& s, int controller) const override;
    // Serra's Emissary's card type (B4): LAND first, then the other observed types in engine order (Creature for this
    // list); the folded inert representative is DROPPED when Land is a separate option AND every land-typed observer is
    // a pure damage-to-us source (computed, TypeProtectionLandObserversOnlyHurtUs; B6a) -- a SOUND weak dominance, see
    // the definition (DecisionProviders.cpp) for the argument and when it stops holding. Creature is KEPT (dropping
    // it would be lossy -- a USER decision).
    void CardTypeProtectionOrder(const GameState& s, int controller, int inert_rep,
                                 std::vector<int>& menu) const override;
    // THE CLEANUP-DISCARD BUCKETS (USER ruling 2026-12-25 + three addenda, VERBATIM in DecisionProviders.cpp above
    // WildPairProvider::BucketDiscardOn; supersedes the ledger's 5i proposal). Quota-first, board netted first: ONE Wild
    // Pair counting hand + battlefield (extra copies shed first), else ONE tutor that finds it as the stand-in; TWO
    // entrants in hand (Dreadnought > Hunted Horror > Rhonas, distinct names first); mana aimed at 6 in one turn, picked
    // by missing colour pip of the kept spells (green before black; black only when Hunted Horror is kept), then yield
    // (multi-mana sources over single), and it yields to the two entrants; the expensive Wild Pair targets are the usual
    // discards (one castable next turn is kept over the mana overflow). ONE index through CleanupDiscardRankingWithOrder.
    // MTG_WILDPAIR_BUCKET_DISCARD (heurarm WILDPAIR_BUCKET_DISCARD), DEFAULT ON (USER-directed); =0 -> the generic
    // max-MV ranking. Not prefix-stable while on (the quotas read the hand).
    static bool BucketDiscardOn();
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // London bottoming by the buckets (docs/design/bucket-bottoming-test-lever.md): the quotas count hand + OUR
    // battlefield, so on the empty pre-game board they measure the hand alone (checked 2026-12-27 against 2506636f8).
    // A policy switched off (MTG_WILDPAIR_BUCKET_DISCARD=0) has no policy to bottom by.
    bool HasCleanupDiscardPolicy(const GameState&) const override { return BucketDiscardOn(); }
    // SHIPPED pre-keep-table bucket bottoming (MTG_WILDPAIR_BUCKET_BOTTOM && the buckets on); see the definition.
    bool ShipsBucketBottoming(const GameState& s) const override;
    // The full shed order (most expendable first; staged cards omitted), before the engine's protections. Exposed for
    // the unit tests.
    static std::vector<int> BucketShedOrder(const GameState& s);
    // THE 2026-12-26 AMENDMENTS (USER Q4 ruling, VERBATIM in DecisionProviders.cpp), exposed for the unit tests:
    //   SourceYieldAt  -- the mana a HAND source contributes to ONE turn's spending `t` turns after it is played (t = 0:
    //                     the turn it is played). Delays: an enters-tapped land 0 at t = 0; a storage land (enters
    //                     tapped, banks one counter per idle turn) max(0, t - 1); a Lotus Bloom suspended from hand
    //                     its 3 only at t >= 3; an untapped land its amount at once. 0 for a non-source.
    //   ManaHorizon    -- the DISTANCE (turns after next turn, 0..kWpHorizonMax) at which board + hand first reach the
    //                     6-mana turn, one land drop per turn from next turn, slow lands dropped first; kWpHorizonMax
    //                     when never within it.
    //   HorrorManaProblem -- Hunted Horror's {B}{B} is a problem for this hand: the black the board + hand can make by
    //                     turn next+2 is < 2 (any-colour sources count).
    //   ManaSourceKeepRank -- the FIXED per-card keep order of the mana sources (the last tie-break, never hand order).
    static int  SourceYieldAt(const CardDefinition* d, int t);
    static int  ManaHorizon(const GameState& s);
    static bool HorrorManaProblem(const GameState& s);
    static int  ManaSourceKeepRank(const CardDefinition* d);
};

// SHRINES (onboarding 2026-12-27; docs/design/analysis-Shrines.md). Fifteen enchantments, no instant or creature card:
// damage arrives at our upkeep (Honden of Infinite Rage), our first main (Sanctum of Stone Fangs) and from Life's Web's
// Spirits, each counted in Shrines, doubled by Sanctum of All at six and repeated by Paradox Haze.
// Every prune here is a HEURISTIC DEFAULT that is the USER's to change; each has its flag and leaves the idle pass alone.
class ShrinesProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage arrives at the upkeep and the first main phase, before any "
               "cast of the turn, and from Spirits in combat; it is doubled at six Shrines and repeated per Paradox Haze. "
               "A winless-turn bound must price Sanctum of All's puts (each adds a Shrine before the Hondens resolve)." }; }
    const char* Name() const override { return "Shrines"; }
    // The USER's reviewed cast order (2026-12-29). See the definition for the Aura payment fallback.
    int         CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override { return true; }
    bool        OrderOpaqueCastsByRank() const override { return true; }
    // Every spell of the list is an enchantment whose triggers wait for an upkeep, a draw step or a first main phase.
    // What the order does change, Serra's Sanctum's yield and a land Aura's mana, is payment.
    bool        CastOrderOnlyPays() const override { return true; }
    // Main-phase board abilities run after casts. Grove's tutor runs last; its separate upkeep window remains available.
    int         ActivationOrderRankForAction(const GameState& s, const CardDefinition& d,
                                             const Action& a) const override;
    // Sterling Grove: no legend we already control or hold (a second copy is worth nothing in play). Every other name stays.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool TutorNeedsCandidate(const GameState& s, int controller, const CardParams& pp) const override;
    // Nothing in this list draws in a main phase after a cast (Calm Waters resolves before the first action), so a Grove
    // sacrificed before the casts reaches nothing the trailing one does not, and leaves Serra's Sanctum one smaller. SOUND.
    bool SacTutorTopLeadOffered(const GameState& s, int controller) const override;
    // A second copy of a legendary enchantment we control goes straight to the graveyard (or sends the first one there):
    // no trigger is ahead of it this turn and the count is unchanged. Held, it is discard fodder. SOUND for this list.
    // (Serra's Sanctum is a land drop, not a cast: a second one is still offered, and it is a real mana play.)
    bool OfferDuplicateLegendCast(const GameState& s, int controller, const CardDefinition& def) const override;
    bool OfferSecondHandLegendCast(const GameState& s, int controller, const CardDefinition& def) const override;
    // Sanctum of Shattered Heights: only a Shrine Sanctum of All can put back (one we do not control, with Sanctum of All
    // in play, in hand, or a Sterling Grove away). Its damage alone changes nothing against a passive opponent.
    std::vector<std::string> ActivationDiscardCandidates(const GameState& s, const CardDefinition& src_def,
                                                         const std::vector<std::string>& names) const override;
    // Shattered Heights AFTER COMBAT: with no creature on the other side its only target is ours, so discarding a Shrine
    // for Sanctum of All costs an attacker if it must happen in main 1. The restricted second main opens when one of our
    // creatures has attacked and such an activation is payable, and offers that activation only (every cast was as good
    // in main 1). No lever: without it the line is unfindable at any budget.
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // THE TRIGGER PRUNES (MTG_SHRINES_TRIGGER_PRUNE, DEFAULT ON).
    bool ShrineDamageFaceOnly(const GameState& s) const override;
    void ShrineTutorOrder(const GameState& s, int controller, std::vector<ShrineTutorOption>& menu) const override;
    bool ShrineLootDeclineOffered(const GameState& s, int controller) const override;
    void ShrineLootRestrict(const GameState& s, int controller, const std::vector<const Card*>& cards,
                            std::vector<InternedName>& names) const override;
    // CAST WHAT YOU CAN (MTG_SHRINES_CAST_DOMINANCE, DEFAULT ON): every enchantment of the list is worth having in play, so
    // a line that could also have cast one more is dropped for the line that does. Never drops the idle pass.
    bool CastDominanceLive(const GameState& s) const override;
    int  CastDominanceClass(const GameState& s, const CardDefinition& d) const override;
    int  CastDominanceKeep(const GameState& s, const PlanView& v) const override;
    bool CastDominanceNeutral(const GameState& s, const Action& a) const override;
    bool PostEntryActivationLive(const GameState& s, const CardDefinition& d) const override;
    bool CastDominancePayChecked(const GameState&) const override { return true; }
    // A PROOF (MTG_SHRINES_EDGE_BOUND, DEFAULT ON; checked by MTG_EDGE_BOUND_VERIFY). See the definition.
    bool ProvenNoWinThrough(const GameState& s, int through) const override;
    bool EdgeBoundLive() const override { return true; }
    bool NestedRoundWinStop() const override { return true; }   // a nested solve is read for its win turn alone
    // The ladder's passes start at the win already in hand (MTG_SHRINES_LADDER_ASPIRATION, DEFAULT ON). Sound; see the hook.
    bool LadderAspiration() const override;
    // A PROOF: this turn's damage is the Spirits', whatever the mains do. See the definition.
    bool MainInertThisRound(const GameState& s) const override;
    bool HorizonPlanClass(const GameState& s, const PlanView& v, std::string& key) const override;
    // Beyond the horizon: enchantments only, no haste, burn or combat trick, so a selection is worth the sum of its casts.
    bool GreedyValueIsSum(const GameState&) const override { return true; }
    // The beyond-horizon land drop: a Forest-type land first while we control none (Utopia Sprawl's host).
    int  GreedyLandFirst(const GameState& s, int controller) const override;
    // CLEANUP DISCARD (MTG_SHRINES_BUCKET_DISCARD, DEFAULT ON): the bucket ladder at the definition. Calm Waters' discard
    // menu is ordered by it too. PROVISIONAL, the USER's to settle. Pre-game safe: the board is read as counts and colours.
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
                                              const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;   // false while the ladder is on: a shed land can change the engine kept
    bool HasCleanupDiscardPolicy(const GameState& s) const override;
    bool ShipsBucketBottoming(const GameState& s) const override;   // MTG_SHRINES_BUCKET_BOTTOM && the ladder on
};

// PLANESWALKERS (onboarding 2026-12-24, batch A). The deck the engine would otherwise mis-route: Garruk, Primal Hunter's
// draw_greatest_power trips the Hydras signature, Oko's params FiveColour's. Derives from DeckProvider (== Generic
// behaviour) -- every judgement hook it does not override is the generic one byte-for-byte. Routed FIRST (see
// DetectDecisionProvider) on params carried by no other card: the two Oaths' walker_spells_any_color_mana /
// etb_each_opponent_sacrifices_creature / endstep_walker_entered_zombie and Interplanar Beacon's
// cast_planeswalker_gain_life, and Nicol Bolas, Dragon-God's borrowed-abilities static (has_other_walkers_loyalty_abilities,
// batch D). Every loyalty hook it overrides receives the LENDER's definition and ability index for a borrowed ability
// (OffersLoyaltyTargetPlayer is consulted by C1LoyaltyOptions / the generic emission with the printed-on definition).
class PlaneswalkersProvider : public DeckProvider
{
public:
    bool CompactMainPlanActions() const override;
    bool FreeTurnImpossibleThisTurn(const GameState& s) const override;
    static bool BucketDiscardOn();
    static std::vector<int> BucketShedOrder(const GameState& s);
    static int BucketCardRank(const GameState& s, const CardDefinition& d);
    std::vector<int> CleanupDiscardCandidates(const GameState&, const std::vector<std::string>*) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState&, const std::vector<std::string>*) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override { return BucketDiscardOn(); }
    bool ShipsBucketBottoming(const GameState&) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-this-turn proof must bound every planeswalker that can enter AND activate this "
               "turn (SearchesWalkerCastActivation: a walker activates the turn it lands), Doubling Season's doubled "
               "entry loyalty (Nicol Bolas, Dragon-God enters at 8 under one Season and -8s on the spot: each opponent "
               "without a legendary creature or planeswalker LOSES THE GAME), the borrowed abilities Bolas gains from "
               "every other walker, the direct-damage abilities (Ajani / Chandra / Ral / Kaya), Vraska's Assassins, "
               "token makers with haste-free attacks, and the Oath of Nissa / Teferi / Narset / Jace digs that can find "
               "any of them within the turn. Until each of those is priced, no line can be certified winless." }; }
    const char* Name() const override { return "Planeswalkers"; }
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): Oath of Nissa's dig ranking is this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::EtbDigPick; }
    // Oath of Nissa's "creature, land, or planeswalker card": an ORDER over every legal match (name-deduplicated -- two
    // copies of one card are one choice: the same card enters hand and the same names go to the bottom), never a
    // restriction: planeswalker > land while we are short of lands > creature > land. The pick stays SEARCHED (the
    // ETB-dig axis scores every entry: at most three cards are looked at, and EtbDigSearchWidth is 3). Batch C2: Narset,
    // Parter of Veils -2's "noncreature, nonland card" dig reads the same ORDER (planeswalker first, then the
    // enchantments in look order); its axis is NOT width-capped (every legal pick, the Recruitment Officer rule).
    std::vector<int> EtbDigCandidates(const GameState& s, int controller, const std::vector<Card>& examined,
                                      const std::vector<int>& legal) const override;
    int EtbDigSearchWidth() const override { return 3; }
    // Cast a walker AND activate it the turn it lands (cast variants, ApplyCastLoyaltyActivation). This deck's whole
    // plan is walkers that act on arrival (Bolas -8 under Doubling Season, Elspeth +1 tokens, Sorin +1, Nissa +1) --
    // without it the autonomous search can only activate a walker from the NEXT turn on (the CritterLifegain 5d
    // finding). Not a narrowing: the plain cast stays a variant beside every cast+activate one.
    bool SearchesWalkerCastActivation() const override { return true; }
    // TARGET-PLAYER loyalty abilities (LoyaltyAbilityParam::target_player): a per-EFFECT prune of the SELF target
    // (batch B1: the damage and land-destruction abilities -> the opponent only; batch C1: Karn +4, Kaya -5, Jace -12,
    // Liliana -2 / -6 -> the opponent only), plus ONE opponent prune (batch C1: Jace +2 at the opponent only while the
    // free-turn rule is armed), each with, at the prune, the condition under which it stops being sound. Every other
    // target_player ability is searched at both players.
    bool OffersLoyaltyTargetPlayer(const GameState& s, const CardDefinition& walker, int ability_index,
                                   int player_target) const override;
    // COST FOLDS (2026-12-25, analyze-deck 5f; MTG_PW_LOYALTY_FOLDS, DEFAULT ON): SOUND identity / dominance folds of the
    // loyalty options -- a borrowed loyalty-only +1 beside an identical one, a borrowed Vraska -3 at a creature beside
    // Bolas's own -3, a borrowed Ral -2 beside a borrowed Ajani -2, and a sub-lethal Chandra -X with no finisher present.
    // Each fold's soundness argument and the condition under which it stops being sound: DecisionProviders.cpp.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // THE LOCK-CLOSE WINDOW (batch F, USER ruling 5; MTG_PW_LOCK_CLOSE_WINDOW, DEFAULT 1): 1 = the gated abilities need the
    // lock reachable THIS turn, 2 = by our NEXT turn. LockCloseWindowOf parses a flag value (unset / <= 1 -> 1, >= 2 -> 2);
    // SetLockCloseWindowForTest overrides the flag for unit tests (0 = back to the flag).
    static int LockCloseWindow();
    static int LockCloseWindowOf(const char* value);
    static void SetLockCloseWindowForTest(int window);
    // BOLAS, PLANESWALKER +3 AT OUR OWN PERMANENT (batch F, USER ruling 6 + refinement): only when no opponent target
    // exists AND this +3 makes the ultimate payable next turn (loyalty below the ultimate's cost, loyalty + 3 at or above
    // it); the own classes are ORDERED (a permanent we don't need first, then fewer colours) and lightly PRUNED (the best
    // two; never a source whose loss strands a colour a held walker needs, unless every candidate does). DecisionProviders.cpp.
    std::vector<int> OwnPermanentLoyaltyTargets(const GameState& s, const CardDefinition& walker, int ability_index,
                                                int loyalty, const std::vector<int>& reps) const override;
    // F7, THE FOOD POWERSET (Stage 4 memory): admits our Food tokens to the engine's interchangeable-source fold (k of n
    // identical Foods, the oldest k) unless a Nicol Bolas, Planeswalker of ours (battlefield or hand) could name our
    // oldest Food. MTG_PW_FOOD_SOURCE_FOLD, DEFAULT ON. Soundness argument at the definition (DecisionProviders.cpp).
    bool TokenActivationSourceFoldAllowed(const GameState& s, const Permanent& src) const override;
    // ...and F7's other half: the canonical-prefix fold runs on the SEARCH's own subset walk only for a deck that opts in
    // (DecisionProvider::FoldSearchOdometerOptIn; the greedy walk always applies it), so without this the admitted Foods
    // would fold in rollouts but not in the searched main whose list is the memory. Also folds the list's other exact
    // classes there (identical hand copies, plain identical activation sources). Same lever (MTG_PW_FOOD_SOURCE_FOLD);
    // MTG_FOLD_SEARCH_ODO=0 still hard-disables the walk fold alone. DecisionProviders.cpp.
    bool FoldSearchOdometerOptIn() const override;
    // THE EXTRA OATH OF NISSA GOES AFTER BOLAS' ABILITY (USER 2026-12-26, a fixed within-plan order, not a branch): with
    // an Oath of Nissa already on our battlefield, the plan's Oath of Nissa cast from hand runs right after its Nicol
    // Bolas, Planeswalker loyalty activation; with none on board the cast stays in the cast section. DEFAULT ON;
    // MTG_PW_EXTRA_OATH_LATE=0 restores the old order (the measurement arm). DecisionProviders.cpp.
    bool DefersCastsPastActivations() const override;
    bool CastFollowsActivation(const GameState& s, const CardDefinition& cast, const Action& act) const override;
};

// CURSES (Jund "Enchant player" Curses + land wipes: Curse of Thirst / the Pierced Heart / Death's Hold / Misfortunes /
// Bloodletting, Brainspoil, Kodama's Reach, Jokulhaups, Wildfire; onboarding 2026-12-24, docs/design/analysis-Curses.md).
// Its own provider per the always-own-a-provider rule: by its shared cards alone the deck would ride Generic (Utopia
// Sprawl, Birds, Toxic Deluge, Diabolic Tutor and the fetches carry no archetype signature of their own), so this is a
// DeckProvider derivation -- every hook it does not override inherits Generic byte-for-byte. SIGNATURE
// (DetectDecisionProvider's `curses`): the deck's own new params, carried by no other card -- enchant_player (five
// Curses) and Brainspoil's destroy_target_unenchanted -- OR-ed across six cards so no deckbuilding swap loses it
// OR-ed with the land-wipe params (CursesWipeSignature: Jokulhaups / Wildfire). Routed FIRST: the signature is carried by no other deck,
// so the position is free.
//
// THE PRUNES (each a provider RESTRICTION; human play and MTG_UNPRUNED see every option; MTG_CURSES_PRUNE=0 turns all
// of them off for a measurement arm -- DEFAULT ON, sound dominance folds per "collapse wasted search"):
//   * OffersCurseTarget: never ourselves (proof at the definition).
//   * OffersDestroyOwnTarget: Brainspoil never on our own creature (proof at the definition).
//   * CastsModelledInertCard + OffersCastNow: Toxic Deluge is cast (opt-in) ONLY while an opponent creature is on the
//     battlefield -- PROVISIONAL (orchestrator decision 6): killing a spawn can keep the FREE-TURN lock
//     (core/FreeTurns.h), while with no opposing creature the sweep only costs life and our Birds.
//   * OffersCastNow, THE CURSES-WORKING GATE (W5; a LOSSY narrowing, USER-ruled DEFAULT ON 2026-12-25; own switches
//     MTG_CURSES_JOKULHAUPS_GATE / MTG_CURSES_WILDFIRE_GATE, also off under MTG_CURSES_PRUNE=0): Jokulhaups only while a
//     Curse of Thirst / the Pierced Heart / Misfortunes enchants an opposing head; Wildfire only then AND when it fully
//     wipes the opponent (CursesWipeGateRefuses).
//   * OffersCastNow, BRAINSPOIL'S CAST (a LOSSY narrowing, USER-ruled DEFAULT ON 2026-12-26; own switch
//     MTG_CURSES_BRAINSPOIL_CAST_PRUNE, also off under MTG_CURSES_PRUNE=0): never cast; its transmute stays offered.
class CursesProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. A winless-this-turn proof must bound this turn's burn (Lightning "
               "Bolt x3, doubled per Curse of Bloodletting on the damaged head) AND the coming opponent-upkeep Curse "
               "damage, which a kill credits to THIS turn (SimulateEndAndStartNextTurn's opponent_lost_in_own_turn): "
               "per head, Curse of Thirst = the Curses attached to that head (Misfortunes' puts and this turn's casts "
               "included), Curse of the Pierced Heart 1, each multiplied by that head's Bloodletting doublings. It must "
               "also see free turns after a Jokulhaups / Wildfire lock (more of our turns inside the same round)." }; }
    const char* Name() const override { return "Curses"; }
    // Enchant player: never ourselves (see the definition for the proof). Every opposing head stays searched.
    bool OffersCurseTarget(const GameState& s, const CardDefinition& def, int who) const override;
    // Brainspoil (any targeted destroy) on OUR creature: never offered (proof at the definition).
    bool OffersDestroyOwnTarget(const GameState& s, const CardDefinition& spell, const Permanent& victim) const override;
    // Toxic Deluge: opted in (CastsModelledInertCard), offered only while an opponent creature exists (PROVISIONAL).
    bool CastsModelledInertCard(const CardDefinition& def) const override
    { return def.params.pay_x_life_all_creatures_minus_x; }
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    // A Curse's greedy value (EvalCard -> the d0 / beyond-horizon runner's ORDERING only): the next-upkeep damage it
    // adds in DMG units, plus half a unit per opponent spawn Death's Hold kills. Every other card: Generic's.
    bool ArchetypeCardValue(const GameState& s, const CardDefinition& def, int dmg_unit, int& out) const override;
    // THE USER'S CAST ORDER (USER 2026-12-26), FULL: every nonland card of the list has its own rank (definition):
    // Jokulhaups 1, Wildfire 2, [the land drop: searched position], Utopia Sprawl 3, Brainspoil's TRANSMUTE 4
    // (CastOrderActionRank; it rides the cast sequence -- TransmuteInCastSequence, MTG_CURSES_TRANSMUTE_IN_ORDER),
    // Bloodletting 10, Thirst 11, Cruel Reality 12, Fool's Wisdom 13, Misfortunes 14, Bolt 20, Brainspoil (cast, pruned
    // by default) 21, Toxic Deluge 22, Kodama's Reach 45, Birds 55. A card outside the list falls back to
    // CursesWipeCastOrderRank / Generic, ties by name.
    int         CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    int         CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool        TransmuteInCastSequence(const GameState& s) const override;
    // LAND WIPES (int-b's rules, bodies in DecisionProviders.cpp "CURSES LAND WIPES"): Wildfire's keep-dominance fold
    // (W2, a RESTRICTION) and its victim ORDER (W3); W1 (a wipe removing nothing of the opponent's is not offered) is in
    // OffersCastNow.
    void SpellLandSacrificeRestrict(const GameState& s, int controller, int need,
                                    std::vector<std::vector<int>>& picks) const override;
    std::vector<int> SpellLandSacrificeRanking(const GameState& s, int controller,
                                               const std::vector<int>& land_indices) const override;
    // LIGHTNING BOLT'S TARGET is searched (the USER's "allow either target, prune in the provider"): every legal target
    // in both worlds through ResolveFixedBurnPin (so Bloodletting's doubling reaches it at the shared choke); own face
    // and own Birds pruned (proof at the definition). PrunesPassiveBurnTargets is NOT overridden: Bolting a spawn can
    // complete a free-turn lock after a land wipe (core/FreeTurns.h), so the opponent-creature targets stay.
    bool SearchesFixedBurnTargets() const override { return true; }
    bool PrunesOwnFixedBurnTargets() const override;
    // 2HG: Bolt only at the head with more Bloodlettings (proof at the definition).
    bool FoldsBurnHeadsByDamageMultiplier(const GameState& s) const override;
    // Curse of Misfortunes: the menu's front order and the order fold's proof (definitions).
    // BRAINSPOIL'S TRANSMUTE TARGET ORDER (USER 2026-12-27): Curse of Misfortunes first unless we already have one (on
    // the battlefield or in hand), then Curse of Thirst. ORDER only (every name stays a searched variant).
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    std::vector<std::string> CurseTutorOrder(const GameState& s, int controller, int player,
                                             const std::vector<std::string>& legal) const override;
    bool CurseTutorFoldProven(const GameState& s, const std::vector<std::string>& names) const override;
    // ...and the USER-ruled decline prune (2026-12-26; definition): never decline while a Curse can be added.
    bool CurseTutorPrunesDecline(const GameState& s, int controller, int player) const override;
    bool CurseTutorExcludes(const GameState& s, int controller, int player, const std::string& name) const override;
    // A 0-power creature with no attack value stays home (MTG_CURSES_HOLD_ZERO_POWER, DEFAULT ON; a sound dominance --
    // proof at the definition). Birds of Paradise otherwise swings for 0 and its mana is gone for main 2.
    bool ShouldAttackWith(const GameState& s, const Permanent& attacker) const override;
    // Provisional 5i buckets: board-netted mana, one Misfortunes/tutor, damage clock, one wipe; full draft in ledger.
    int DiscardKeepRank(const CardDefinition& def) const;
    std::vector<int> CleanupDiscardCandidates(const GameState&, const std::vector<std::string>*) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState&, const std::vector<std::string>*) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
};

class CycloneProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage is combat only (Emrakul 15 flying + "
               "annihilator 6, the Ulamogs 10, Curator of Mysteries 4 flying, Street Wraith 3), but the "
               "bodies arrive mid-turn as FREE casts off Unpredictable Cyclone's walk (the library is "
               "known to the search), and Emrakul's cast grants an EXTRA TURN. A winless-this-turn bound "
               "must count every cycler in hand times the creature each walk can reach, and must say "
               "whether 'this turn' is the turn or the ROUND (the USER's rounds win-turn metric: an extra "
               "turn untaps and attacks before the opponent's next turn)." }; }
    const char* Name() const override { return "Cyclone"; }

    // ---- Phase 3 (2026-10-27): the searched cycle, Cyclone's free cast, Remand ------------------------
    // THE SEARCHED CYCLE. Every distinct cycler in hand whose life half is payable is a seed the search
    // branches over (no restriction; ORDER only: nonland cyclers before lands, creatures first, cheaper
    // first) -- "which card do I cycle" is this deck's main decision, so nothing is pruned here. The
    // engine then runs no in-window legacy cycle for this deck (CyclesAreSearched); ShouldConsiderDig /
    // SelectDigSource below are only its PLAYOUT policy (the horizon leaf, the d0 runner).
    bool CyclesAreSearched() const override;
    std::vector<std::string> SearchedCycleSources(const GameState& s) const override;
    // No dig twins / dig-while-affordable variants: the seeds ARE the searched dig.
    DigOffer DigOfferAt(const GameState& s) const override { (void)s; return DigOffer{}; }
    // The playout gate: the generic empty-of-gas rule, OR a replacer is out and a nonland cycler is held
    // (cycling is the combo, not a dig of last resort). The playout pick: with a replacer out, the first
    // payable creature cycler (Street Wraith before Curator: no mana), else the generic first-affordable.
    // The chain continues after a re-solve (the loop's DigContinueAfterResolve).
    bool ShouldConsiderDig(const GameState& s) const override;
    std::string SelectDigSource(const GameState& s, const ManaPool& pool, bool& out_is_sac) const override;
    bool DigContinueAfterResolve() const override { return true; }
    // THE TAKE-DOMINANCE FOLD (stated): taking the walk's hit is no worse than bottoming it when the hit is
    // a vanilla-template creature (Street Wraith, Curator of Mysteries, Emrakul, the Ulamogs -- their
    // printed abilities are all upside for us or attack-time) or another replacer (a second Cyclone: one
    // replacement applies, CR 616.1), AND it collides with no legendary permanent we control (an Emrakul
    // hit beside an Emrakul dies to the legend rule and shuffles the graveyard back), AND every TARGET its
    // mandatory cast trigger needs can be the opponent's (the Ulamogs: with fewer opposing permanents the
    // trigger must take ours). Everything else is branched.
    bool FreeCastTakeDominated(const GameState& s, int controller, const CardDefinition& hit) const override;
    // The playout's take: the fold above, else take (the generic default) unless the hit's targeted cast
    // trigger would be forced onto our own permanents.
    bool TakeFreeCast(const GameState& s, int controller, const CardDefinition& found) const override;
    // USER 2026-10-27 (ledger Q6): "I would probably heuristically prune remanding either Ulamog". Keyed on
    // the card's PROPERTIES, not its name: a counterable spell with a TARGETED cast trigger (Remand would
    // bounce the threat whose trigger already resolved). Emrakul (can't be countered: Remand is a cantrip)
    // and the cyclers (back to hand, cycle again) stay admitted.
    bool AdmitRemandOnFreeCast(const GameState& s, int controller, const CardDefinition& hit) const override;
    // HAND-CAST self-Remand (ledger Q6, USER 2026-10-27: "maybe allowing remands on other cheaper spells
    // (say on something MV 1)"): admitted only when the target's mana value is at most
    // MTG_CYCLONE_REMAND_MAX_MV (int, DEFAULT 1; -1 = never). Per-job via the numeric arm
    // (valuearm::Arm::cyclone_remand_max_mv, manifest "cyclone_remand_max_mv") so the Stage 5 A/B arms
    // pool in one batch.
    bool AdmitRemandRider(const GameState& s, int controller, const CardDefinition& target) const override;
    // Remand-on-Remand: admitted when the ceiling reaches the targeted Remand's own MV (2) -- USER 2026-10-28,
    // "we should allow casting Remand to be Remanded if MV 2 is supported".
    bool AdmitRemandOnRemand(const GameState& s, int controller, const CardDefinition& remand) const override;
    // A goldfish_inert card (Toxic Deluge) as a Remand-ONLY target: the ceiling reaches its MV AND the
    // per-job / env switch MTG_CYCLONE_REMAND_INERT is on (default off). Keyed on properties, never a name.
    bool AdmitRemandOnlyCast(const GameState& s, int controller, const CardDefinition& inert) const override;

    // ---- Phase 5 (2026-10-27): the USER's search heuristics (ledger "Optimization plan") ---------------
    // Each is a RESTRICTION / ORDER behind its own default-ON lever (heurarm); human play and MTG_UNPRUNED
    // keep every legal option (engine-side bypasses). See the .cpp for the USER's words.
    // SCALDING TARN (MTG_CYCLONE_FETCH_RULE): Steam Vents while one is left; then by red NEED (the shared
    // red count): short -> Blood Crypt, Mountain; else Watery Grave, Island. The top pick is the one-option
    // fetch; Xander's Lounge is searched beside it.
    std::vector<std::string> FetchCandidates(const GameState& s, int controller, const CardParams& fetch_pp) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    // The land drop keeps the provider's OWN width (the rule pick + Xander's Lounge): no extra top-1 cap from the
    // base OnPlayFetchWidth (2026-11-14), which would cut the triome the USER asked to have searched.
    int OnPlayFetchWidth(const GameState&, const CardDefinition&) const override { return 0; }
    // MYRIAD LANDSCAPE (MTG_CYCLONE_MYRIAD_RULE): two Islands, the one-option pick; two Mountains searched
    // beside them only while short on red.
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    // The fetch-shaped spec reads this provider's own LandSearchPickOrder, never the base fetch ranking
    // (MTG_FETCH_RANK_PIPS); DecisionProviders.cpp, MTG_FETCH_PICKS_PLAIN.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             const std::vector<std::vector<std::string>>& picks) const override;
    // LONG-TERM PLANS (MTG_CYCLONE_LTP_RULE): a missing Cyclone, or Emrakul when there is no other way to
    // top one; neither -> the cast is held (CollectedActionAllowed). MTG_CYCLONE_LTP_ULAMOG (OFF): an
    // Ulamog once no Emrakul is left in the library.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool RestrictsCollectedActions() const override { return true; }
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // THE SCORED CANTRIP ORDER (MTG_CYCLONE_CANTRIP_ORDER, DEFAULT ON; an ORDER, inert at unlimited budget):
    // the go-off estimate {k, c} (CycloneGoOff) and the USER's put-back / Ponder rules (2026-10-27) score every
    // Brainstorm / Brainsurge put-back and every Ponder order; the engine stable-sorts the fan by it.
    bool CantripReadinessOf(const GameState& s, int controller, CantripReadiness& out) const override;
    bool ScoreTopDisposition(const GameState& s, int controller, const CantripReadiness& r,
                             const TopDispositionView& view, int& score_out) const override;
    // The per-fan ranking cache's key (design item 8): everything CycloneGoOff / CycloneShortOnRed / the scorer
    // read -- our permanents (name, tapped, def_absent), the hand (name, P/T), life, the land drop, the flags.
    bool CantripOrderKey(const GameState& s, int controller, std::vector<std::uint64_t>& key) const override;
    bool CantripPlanOf(const GameState& s, int controller, const CantripReadiness& r,
                       const TopDispositionView& view, int& plan_out) const override;
    int  CantripFanCap(const GameState& s, bool putback) const override;
    bool CantripPlansActive(const GameState& s, bool putback) const override;
    // MTG_CYCLONE_SEED_PLANS (DEFAULT ON): the cycle seeds' Curator scry pin -> the walk-aware scry below.
    bool CycleScryPinHeuristic(const GameState& s) const override;
    // MTG_CYCLONE_CYCLER_RULE (DEFAULT ON since 2026-10-29): which creature cycler a plan's cycle seed uses (CycloneCyclerRuleApply).
    bool CycleSeedAdmissionSets(const GameState& s, std::vector<std::string>& if_replacer_out,
                                std::vector<std::string>& if_not) const override;
    bool CycleSeedAdmitOut(const GameState& s, const std::string& cycler, int plan_mana, int plan_blue,
                           bool* decided) const override;
    bool ScryKeepOnTop(const GameState& s, const Card& top_card) const override;
    // CANTRIP PROPOSALS (DEFAULT OFF pending the USER, Q33): MTG_CYCLONE_PUTBACK_RULE = rank 0 of the scored
    // order is the put-back rule (it turns the scorer on for the put-back by itself); MTG_CYCLONE_PUTBACK_SINGLE
    // prunes the put-back fan to that pick; MTG_CYCLONE_PONDER_KEEPSHUFFLE narrows Ponder to keep-vs-shuffle.
    bool PutBackSingleCandidate(const GameState& s) const override;
    bool ReorderKeepShuffleOnly(const GameState& s) const override;
    // THE BUCKETED CLEANUP DISCARD (MTG_CYCLONE_BUCKET_DISCARD, DEFAULT ON with the second Eldrazi over Remand -- the EL2 arm;
    // docs/design/cyclone-discard-buckets.md). The shed is the last card of the bucket keep order
    // (CycloneBucketRankOf below), routed through CleanupDiscardRankingWithOrder so the staged-card and
    // required-piece protections stay engine-enforced, returned as ONE index (two under
    // MTG_CYCLONE_DISCARD_SHUFFLE_PLAN with a known top). The quotas move after every shed, so the rule is
    // asked again per shed (ShedStable false). The SHED ORDER is the whole ranking, which is what the put-back
    // tie-break (PutBackRanking) reads. Lever off -> the generic rule, byte-identical.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;

    // ---- THE DRAFTED CAST ORDER (MTG_CYCLONE_CAST_ORDER, DEFAULT OFF; docs/design/cyclone-cast-order.md) ----
    // Long-Term Plans < Ponder < Brainstorm < Brainsurge < Remand < Seething Song < Unpredictable Cyclone <
    // Curator < Street Wraith < Ulamog CH < Ulamog IG < Emrakul, read from PARAMS (CycloneCastOrderRankOf);
    // TOTAL by name; the land drop and cycling keep their structural positions. The draft's FUNDING ranges
    // ride CastOrderFallbackRanks (walked by the range ladder only). MTG_CYCLONE_ORDER_DRAW_TURNS (DEFAULT
    // OFF, needs the order): OrderOpaqueCastsByRank, so draw turns follow the rank and the ladder runs.
    int              CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char*      CastOrderTierName(int rank) const override;
    bool             CastOrderTotalByName() const override;
    bool             OrderOpaqueCastsByRank() const override;
    std::vector<int> CastOrderFallbackRanks(const GameState& s, const CardDefinition& def) const override;
    // DRAW searches the independent information slots; canonical order first.
    bool WantsCastOrderingSearch() const override;
    bool CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                 const std::vector<Action>& reorder,
                                 std::vector<std::vector<int>>& out) const override;
    // PONDER FIRST EARLY (MTG_CYCLONE_PONDER_FIRST_T1 / _T2, default OFF): a move-order tier, nothing removed.
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                            const std::vector<int>& sel, bool projected_lethal) const override;
};

// ---- THE CYCLONE BUCKET MODEL, the USER's expendability rank (shared by the cleanup discard and, under
// MTG_CYCLONE_BUCKET_KEEPNEED, the scored put-back's keep needs: "one model, two consumers",
// docs/design/cyclone-discard-buckets.md). A pure function of the hand, our battlefield, life and the LEGITIMATELY
// known top (never the library order). Exposed (not file-static) so the cantrip scorer, the put-back plans and the
// unit tests read the same ranking. MERGE NOTE: the put-back plans' own keep-need rank (the cyclone-prunes branch's
// CycloneExpendability(readiness, def, hand index), the kCyc tiers) is the other half of "one model"; when both land,
// CycloneBucketKeepNeed(CycloneBucketRankOf(...).tier[i]) is the bucket reading of the same per-card need.
//
// Bucket TIERS, in shed order (lower = shed first). The overflow tiers come first; the quota ("crucial") tiers
// follow, shed only when the hand holds nothing else, and the engine (the last Cyclone, or Long-Term Plans
// standing in for it) is shed last of all.
enum CycShedTier : int
{
    kCycTierDead           = 10,    // Toxic Deluge (goldfish_inert), a surplus Cyclone, a second Song (every Song once Cyclone is out), an uncyclable Wraith
    kCycTierEldraziBeyond  = 20,    // the third Eldrazi and beyond (and, under MTG_CYCLONE_DISCARD_ELDRAZI2_SHUFFLE_EARLY, a shuffling second)
    kCycTierLandFar        = 30,    // lands beyond the quota + 2
    kCycTierEldrazi2       = 40,    // the second Eldrazi (default: below Remand in keep priority)
    kCycTierShuffleSetup   = 45,    // known SETUP top: a shuffling Eldrazi from the tiers above, after every non-shuffle card in them
    kCycTierRemand         = 50,    // Remand (and any card the model does not name)
    kCycTierEldrazi2Over   = 55,    // the second Eldrazi under MTG_CYCLONE_DISCARD_ELDRAZI2_OVER_REMAND
    kCycTierExtraLand      = 60,    // the 2 extra lands
    kCycTierCyclerSurplus  = 70,    // creature cyclers beyond three (Curator before Wraith)
    kCycTierDigSurplus     = 80,    // dig beyond its quota of 2 (the reverse of the fill order)
    kCycTierEldrazi1       = 90,    // the first Eldrazi (Emrakul when held): the last non-crucial card
    kCycTierDigSlot2       = 100,   // ---- quota from here on ----
    kCycTierLandQuota      = 110,   // lands within the go-off need, beyond the minimum
    kCycTierSong           = 120,   // the one Seething Song before Cyclone is out
    kCycTierCycler         = 130,   // creature cyclers within three
    kCycTierDigSlot1       = 140,   // the put-back slot
    kCycTierLandMin        = 150,   // the minimum land (the next drop)
    kCycTierEngine         = 200,   // the last Cyclone, or Long-Term Plans standing in while none is found
};
enum class CycloneKnownTop : std::uint8_t { Unknown, Setup, Junk };
struct CycloneBucketOpts
{
    bool dig_putback_first_after_cyclone = false;   // MTG_CYCLONE_DISCARD_DIG_PUTBACK_FIRST
    bool eldrazi2_over_remand            = false;   // MTG_CYCLONE_DISCARD_ELDRAZI2_OVER_REMAND
    bool eldrazi2_shuffle_early          = false;   // MTG_CYCLONE_DISCARD_ELDRAZI2_SHUFFLE_EARLY
    CycloneKnownTop top                  = CycloneKnownTop::Unknown;
};
struct CycloneBucketRank
{
    std::vector<int>  shed_order;   // every hand index, most expendable first
    std::vector<int>  tier;         // per hand index: its CycShedTier
    std::vector<char> shuffles;     // per hand index: discarding it shuffles the graveyard into the library
};
CycloneBucketRank CycloneBucketRankOf(const GameState& s, int me, const CycloneBucketOpts& o);
// What we LEGITIMATELY know about the top. Today's proxy (until the known-top tracking lands): a deliberate top
// stack THIS turn (top_stacked_turn == TurnSeq) whose card is still on top -- a creature there is a SETUP, any
// other card JUNK. Unknown otherwise.
CycloneKnownTop CycloneKnownTopOf(const GameState& s, int me);
// The bucket model's options as the per-job flags set them (the discard's and the scorer's shared reading).
CycloneBucketOpts CycloneBucketOptsNow(const GameState& s, int me);
bool CycloneBucketDiscardOn();
bool CycloneBucketKeepNeedOn();

// The drafted Cyclone cast/cycle orders, exposed for the unit tests (test_cyclone_cast_order.cpp).
// CycloneCastOrderRankOf: the param rank (-1 = a card the order does not name). CycloneCycleOrderKey: the
// cycle order's key for cycler `d` (lower = cycled first) under `mode` (1 = draft 2, 2 = cheapest first).
int CycloneCastOrderRankOf(const CardDefinition& def);
int CycloneCycleOrderKey(const GameState& s, int me, const CardDefinition& d, int mode);
int CycloneCycleOrderMode();

class LandfallProvider : public DeckProvider
{
public:
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Damage reaches the opponent through combat AND "
               "off the battlefield: Omnath, Locus of Rage deals 3 when an Elemental we control dies "
               "(the legend rule bins a second Phylath / Omnath mid-main), and Primeval Titan's ATTACK "
               "trigger puts lands mid-combat, so landfall pumps already-attacking Plants (Avenger) "
               "and fills a Khalni Heart Expedition that can be cracked before damage. A "
               "winless-this-turn bound must price those, plus the land drop played AFTER a payoff "
               "(Plan::land_slot) and from the library top (Courser of Kruphix)." }; }
    const char* Name() const override { return "Landfall"; }
    // A late token payoff outranks cracking Myriad alone when the generic
    // creature evaluator has no attack left in its six-turn estimate.
    bool ComboCardValue(const GameState& s, const CardDefinition& def,
                        int dmg_unit, int& out) const override;
    // THE COLOUR-SEQUENCE FETCH RULE (USER 2026-10-16): every basic land search fetches by the
    // sequence green, green, red, green, red (Myriad Landscape: the red pair once two green are out;
    // the reds left for an on-board Myriad when it is the only search left), and is PRUNED to that one
    // pick -- "make the searches cheap here by pruning". Order + width hooks; human play keeps the full
    // list. PRIMEVAL TITAN (USER, same day): its any-land pick is narrowed to Gruul Turf (no land in
    // hand, or short of green / red) beside Evolving Wilds or Myriad Landscape, else to the Wilds /
    // Myriad pairs, and with no basic left to a fixed order (Turf, Myriad, Radiant Fountain, Haunted
    // Fengraf, Wilds). See the .cpp for the user's words.
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    // The fetch-shaped spec reads this provider's own LandSearchPickOrder, never the base fetch ranking
    // (MTG_FETCH_RANK_PIPS); DecisionProviders.cpp, MTG_FETCH_PICKS_PLAIN.
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    // "Primeval Titan must never search for a basic" (USER 2026-10-16): an any-land search admits no
    // basic, so Titan takes one nonbasic, or none, when fewer than two are left.
    bool LandSearchAdmitsLand(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                              bool share_land_type, std::uint16_t subtype,
                              const CardDefinition& land) const override;
    // THE KAROO BOUNCE (USER 2026-10-16): Gruul Turf returns a land that re-enters untapped "in reverse
    // order from colour requirements" -- colourless first, then the colour with the most to spare over
    // what the deck's costs need -- with no search.
    int BounceUserRulePick(const GameState& s, int controller, const std::vector<int>& legal,
                           const std::vector<int>& order, int* qualifying_names = nullptr) const override;
    // THE CAST ORDER (USER 2026-10-16): landfall sources first, then the mana-making land entries
    // (Search for Tomorrow cast, Cultivate; the land drop by Plan::land_slot), then the other spells,
    // then the abilities. The mana-making entries are also SEARCHED in a second spot, before the sources
    // ("we test them in two spots and we prefer the one after the landfall sources").
    int         CastOrderRank(const GameState&, const CardDefinition&) const override;
    const char* CastOrderTierName(int rank) const override;
    bool        CastOrderTotalByName() const override;
    bool        WantsCastOrderingSearch() const override;
    bool        CastOrderingCandidates(const GameState& s, const std::vector<Action>& plan_actions,
                                       const std::vector<Action>& reorder,
                                       std::vector<std::vector<int>>& out) const override;
    // The land drop's two spots and the abilities at the END (USER 2026-10-16; MTG_LANDFALL_SPOTS).
    bool        LandEntrySpotsRule(const GameState& s) const override;
    // Gruul Turf's earlier positions (MTG_KAROO_POSITION) only before a reader of the land-entry CONDITION:
    // no cast in this list reads a landfall PAYLOAD, so the base rule's "every cast" is a provable waste
    // here -- see the .cpp for the card-by-card argument.
    bool        KarooEntryObserver(const GameState& s, const CardDefinition& def) const override;
    // Phylath's Plant is the provider's pick, not a searched axis (USER 2026-10-20; MTG_LANDFALL_TARGET_PICK).
    bool        LandfallCounterTargetIsPick(const GameState& s) const override;
    // The analyze-deck 5i BUCKET discard (PROVISIONAL, MTG_LANDFALL_BUCKET_DISCARD): dead legends, lands over
    // a 2/1 quota, ramp at 6+ lands, threats over a floor of 2 -- see the .cpp.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool        CleanupDiscardShedStable() const override;
    // KESSIG WOLF RUN (2026-10-22): the pump's two searched choices, narrowed only by SOUND folds the
    // .cpp states (power is read by nothing but combat damage in this pool; the leftover mana of the
    // turn's last activation buys nothing) -- every attack-eligible target is one outcome, and X is the
    // most the turn pays. MTG_UNPRUNE=xspell opens both.
    std::vector<int> TapTargetPumpXCandidates(const GameState& s, const Permanent& source, int x_max,
                                              bool is_pre_combat) const override;
    void             TapTargetPumpTargets(const GameState& s, const Permanent& source, bool is_pre_combat,
                                          std::vector<int>& targets) const override;
    void             TapTargetPumpSamePlanTargets(const GameState& s, const Permanent& source, bool is_pre_combat,
                                                  std::vector<int>& hand_targets) const override;
};

// Melira Pod (persist combo / creature toolbox: Melira / Vizier of Remedies + Kitchen Finks /
// Murderous Redcap + free sac outlets, Birthing Pod + Chord of Calling as the tutors). Exists
// FIRST for routing correctness: Carrion Feeder / Bloodthrone Vampire carry sac_creature_outlet,
// which ALONE sets the Goblin signature -- the fifth occurrence of the recorded misroute class
// (Mirrorwing, StompySurprise, Minotaur, Dragons) -- and GoblinsProvider::DeferSacOutletPreCombat
// would then defer the outlets to a second main this deck does not have, silently DELETING the
// persist loop from the autonomous search (verified live before this fix: zero outlet activations
// across 8 probe games under provider=Goblins). It has since gained the deck-specific hooks
// declared below (flicker / revive / tutor / put targeting, fodder sacs, cleanup discard), each
// with its own provenance comment; every other hook inherits Generic, and further narrowings are
// added here only once measured (the Minotaur/Dragons rule).
class MeliraPodProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "MeliraPod"; }
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): Ranger of Eos's fetch (TutorHandPutList) and
    // Reveillark's return (ReviveCandidates) are this deck's policies.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::TutorHandPut || h == RequiredHeuristic::RevivePick; }
    // Felidar Guardian's ETB flicker on the PUT paths (Pod / Chord / a Reveillark return), where
    // no cast-time variant carries the target: tapped Birthing Pod (a second activation this
    // turn) > spent persist body (counter reset) > Reveillark (fire the LTB) > tapped plain land
    // > Kitchen Finks re-gain > ETB tutor re-fire > decline. Resolution heuristic, disclosed 6a.
    int FlickerTarget(const GameState& s, int controller, int self_num) const override;
    // Reveillark's LTB return: missing loop pieces first (a counter-prevention enabler when none
    // is on the battlefield, a free sac outlet when none, the Redcap damage payload), then
    // printed MV descending. Resolution heuristic, disclosed 6a.
    std::vector<std::string> ReviveCandidates(const GameState& s, int controller, int max_power,
                                              int max_returns) const override;
    // Combo-aware tutor policy (USER 2026-09-05: "You only want missing combo pieces, tutors for
    // combo pieces and more rarely something that can be podded for more combo pieces ...
    // Recruiter should get a combo piece that you are missing"). Ranks the to-hand tutor list
    // (Recruiter of the Guard) missing-role-first: counter-prevention enabler > free sac outlet >
    // persist body, each only while absent from battlefield+hand, then cheaper-first, and offers
    // only those plus the USER's Pod/Chord whitelist (PutTargetOk) -- a merit rule, no count.
    // Pod and Chord do NOT route through this (their fan is PutTargetPolicy/PutTargetOk).
    // MTG_POD_TUTOR_RANK=0 reverts both this and TutorHandPutList to the generic base (A/B hatch).
    std::vector<std::string> TutorCandidates(const GameState& s, int controller,
                                             const CardParams& pp) const override;
    // Ranger of Eos' two-card put, picked ONCE at resolution (not searched), so this ranking IS
    // the decision (USER 2026-09-05: "Ranger always should get a sacrifice creature though the
    // second choice is less crucial and could be a dork"): first free-sac-outlet copy, then mana
    // dorks, then remaining outlet copies, then the rest.
    std::vector<std::string> TutorHandPutList(const GameState& s, int controller,
                                              const CardParams& pp, int max_puts) const override;
    // Pod/Chord fetch NARROWING to the user's whitelist tiers ("narrow them down to just the
    // useful options"). Two-step allocation-free contract -- see DecisionProvider::PutPolicy.
    // MTG_POD_PUT_NARROW=0 -> unnarrowed A/B arm.
    PutPolicy PutTargetPolicy(const GameState& s, int controller) const override;
    bool      PutTargetOk(const PutPolicy& pol, const CardDefinition& d) const override;
    // USER 2026-09-05: no fodder sacs to a self-payload outlet until the combo is active,
    // except toward lethal. See the base hook's doc.
    bool FodderSacUseful(const GameState& s, const Permanent& src,
                         const CardDefinition& sd) const override;
    // The USER-settled cleanup-discard buckets (2026-10-09, docs/design/melira-pod-discard-policy-
    // proposal.md): combo pieces on top (enabler 1 / outlet 1 / persist 2, net of board), a Chord
    // filling a MISSING piece's slot, Birthing Pod a 1-of keep until the combo is assembled and easily
    // castable, mana 4 (5 with a Chord kept), the USER's toolbox shed order. The generic max-MV rule
    // pitched the engine or a combo piece in 63% of real sheds. MTG_POD_BUCKET_DISCARD=0 -> generic.
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
    // false while the bucket rule is on (re-rank per shed): an extra Chord, a colour land's piece and
    // the Pod / tutor tests make a card's class depend on cards that shed ahead of it.
    bool CleanupDiscardShedStable() const override;
};

// Rakdos Minotaur tribal aggro. Like DragonsProvider it exists to hold ONE measured hook, the
// cleanup-discard bucket policy; everything else inherits Generic. The deck routed to
// GenericProvider from the 2026-08-21 misroute fix (Slaughter-Priest's sac_creature_outlet had it
// riding GoblinsProvider) until that policy was authored, user-amended and measured -- a deck earns
// its own provider only once it has a hook to hold.
class MinotaurProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life, and does nothing in the pool grant haste or untap? See SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Minotaur"; }
    // The USER-reviewed complete cast order (2026-12-31), MTG_MINOTAUR_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // The generic fallback is DESCENDING MANA VALUE, and 100% of this deck's rollout sheds happen
    // with fewer than four lands out -- the one state where "shed the most expensive card" reaches
    // straight past the 2-drops for Kragma Warcaller and Sethron, the cards the deck is climbing
    // toward. MTG_MINOTAUR_BUCKET_DISCARD=0 -> generic base (A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
};

// Pirates (U/R/b Aether Vial Pirate tribal: Corsair Captain / Metallic Mimic / Adaptive Automaton /
// Dire Fleet Captain / Forerunner of the Coalition). Onboarded 2026-09-26.
//
// DERIVES FROM DeckProvider, NOT from the provider the list happened to trip. Forerunner of the
// Coalition carries `tutor_to_top`, which ALONE sets the `anti` signature, so before this class
// existed the deck rode AntiLifegainProvider -- whose tutor width was 2 and whose discard
// buckets are keyed on another deck's cards. That is the archetype-neutral misroute class (the
// eighth occurrence, after Mirrorwing, StompySurprise, Minotaur, Dragons, Melira Pod, Fungus and
// Giants), not a routing anybody chose, so the deck is NOT play-neutral against its accidental
// provider -- it had never been measured there, and deriving from it would import unmeasured
// narrowing. It is NOT VialProvider either: the Aether Vial charge policy is the ROOT default
// (GenericProvider::WantVialCharge); VialProvider adds only the Knights-gated cast order.
//
// Hooks held (everything else inherits Generic byte-for-byte):
//   * Certificate -- NotAssessed (see the body for what a sound one must model).
//   * CleanupDiscardCandidates -- the authored bucket policy, MTG_PIRATES_BUCKET_DISCARD (default
//     ON; =0 restores the generic ranking). docs/design/pirates-discard-policy-proposal.md.
//   * CastOrderRank -- deliberately NOT overridden: cast order is a USER review per deck, and the
//     proposals (Malcolm vs Mimic, Buccaneer first, Forerunner first) sit in the ledger unadopted.
// SPIRITS (W/U(/b) Spirit tribal on Aether Vial: Drogskol Captain / Supreme Phantom / Patrician Geist
// lords, Geist of Saint Traft, Lingering Souls, Millicent; onboarding 2026-11-13,
// docs/design/analysis-Spirits.md). Stage 4a, decided BEFORE the deck's first measurement.
//
// ROUTING TODAY (probe 2026-11-13, only the nine already-implemented cards in cards.json): provider=Vial
// -- Aether Vial's upkeep_adds_charge. The incoming cards would each capture it elsewhere: Flooded
// Strand's fetch_land_types sets `anti` (AntiLifegainProvider: a one-pick 4-colour fetch ranking and
// ConsiderFetchHold hard-wired false), Millicent's affinity_for_subtype sets `slivers`, and a
// dies_watch_subtype / reduces_spell_subtype term would set `goblin`. So the deck gets its own
// signature (DetectDecisionProvider's `spirits`) routed ABOVE all three.
//
// WHY DeckProvider AND NOT VialProvider (the provider it routes to today). VialProvider holds exactly
// two non-root hooks: the Knights cast-order clauses (keyed on cast_trigger_creates_tokens with a
// subtype and on etb_dig_requires_subtypes -- no Spirits card carries either, so inert here) and
// slivers_vial's USER-settled cleanup-discard buckets, which the routing chain's own note says a NEW
// Vial deck must not inherit (they are authored for Slivers; discard buckets are a per-deck USER
// decision, analyze-deck 5i). The Aether Vial charge policy is the ROOT default
// (GenericProvider::WantVialCharge), so nothing Vial-specific is lost. Deriving from DeckProvider
// therefore differs from VialProvider ONLY by not importing another deck's discard rule -- the
// Kithkin / Merfolk / Pirates precedent. The deck had never been measured on either, so there is no
// ground truth to keep byte-identical.
//
// Hooks held (everything else inherits the root byte-for-byte):
//   * Certificate -- NotAssessed (see the body for what a sound one must model).
//   * FETCH TARGETS -- the USER's priority rule (2026-11-13), MTG_SPIRITS_FETCH_PRIORITY (default ON;
//     =0 restores the lossless every-target fan). FetchCandidates / LandSearchPickOrder ORDER every
//     legal Flooded Strand target with the rule's pick first; FetchSearchCandidates (crack on play) and
//     FetchLandSearchPickWidth (the held crack, d0, rollouts) keep that pick plus, for each of W/U/B the
//     pick does not make, the best target that does (a shockland, else a basic) -- "if the line requires
//     a different colour ... change it to another shockland preferably or a basic if not". The rule
//     itself is at SpiritsFetchRule (DecisionProviders.cpp). ConsiderFetchHold keeps the root default
//     (hold offered) pending the USER's call on the fetch-hold review.
class SpiritsProvider : public DeckProvider
{
public:
    bool ScarceColorLineHold(const GameState&) const override { return true; }
    // The reviewed W/U/B Strand priority owns both fetch routes; generic pip ranking
    // must not reorder its held-crack picks when the measurement flag is enabled.
    bool FetchLineRankEnabled(const GameState&) const override { return false; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Combat looks like the only route to the "
               "opponent's life (no burn, no drain), but a sound winless-this-turn bound must price: "
               "Aether Vial's instant-speed puts (bodies that the lords pump the same turn), the three "
               "Spirit lords' +1/+1 on every Spirit including Lingering Souls / Millicent tokens and a "
               "Metallic Mimic naming Spirit, Geist of Saint Traft's 4/4 attacking Angel (exiled only at "
               "end of combat), Mausoleum Wanderer's until-EOT pumps from Spirits entering, and Usher of "
               "the Fallen's post-combat boast token." }; }
    const char* Name() const override { return "Spirits"; }
    std::vector<std::string> FetchCandidates(const GameState& s, int controller,
                                             const CardParams& fetch_pp) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller,
                                                   const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                             bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    int  FetchLandSearchPickWidth(const GameState& s, int controller,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    // The reviewed Strand rule searches its preferred target plus a maker for each missing colour.
    // Preserve that width at the land drop; the generic top-one cap would strand a required Island.
    int OnPlayFetchWidth(const GameState&, const CardDefinition&) const override { return 0; }
    // White Orchid Phantom on OUR OWN nonbasic land: offered to the search only while a basic land
    // card remains in our library (a SOUND prune: with none, the trade loses a land and finds
    // nothing, and no card in the Spirits 60 reads a land in the graveyard or a land dying).
    bool OfferOwnNonbasicLandDestroy(const GameState& s, int controller) const override;
    // A Spirit LORD's value to the greedy chooser (the d0 runner, the playout beyond the horizon): its own body
    // as EvalCard prices it PLUS its +N on every other Spirit creature we control (MTG_SPIRITS_LORD_VALUE).
    bool ComboCardValue(const GameState& s, const CardDefinition& def, int dmg_unit, int& out) const override;
    // The USER's full cast order (2026-11-14, MTG_SPIRITS_CAST_ORDER): Vial -> Mimic -> Wanderer -> Patrician ->
    // Phantom -> Captain -> Usher -> Labyrinth -> Shacklegeist -> Geist of Saint Traft -> Skyclave -> Lingering
    // Souls -> White Orchid -> Millicent. One spot per card (no ranges).
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    const char* CastOrderTierName(int rank) const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    // The USER's cleanup-discard buckets (2026-11-14, MTG_SPIRITS_BUCKET_DISCARD; SpiritsShed in the .cpp). The
    // quotas move after every shed, so the order is re-asked per shed (ShedStable false while on).
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
                                              const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // Usher of the Fallen's BOAST: the narrow post-combat main (BoastSecondMainLive / IsBoastActivation,
    // DecisionProviders.cpp) -- opened only on a turn an attacked, un-boasted Usher can pay its {1}{W},
    // and its menu is the boast activations alone (soundness argument at the definition).
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool RestrictedSecondMainAdmits(const GameState& s, const Action& a) const override;
    // The battlefield fetch hold is DECLINED: Flooded Strand cracks on play. USER 2026-11-14 (Q4): "Yes, we
    // should drop the fetch hold. It isn't helpful here." Measured quality-neutral on 600 paired games (d3/d5,
    // 1 faster / 1 slower each) and ~10% fewer units. MTG_SPIRITS_NO_FETCH_HOLD=0 restores the root's hold
    // (A/B only; per-job via HeuristicArm). The 8 suite games this makes unrecoverable at d8 b0 (2026-11-14) are
    // CLAIRVOYANCE (the USER's one exception): the held line has one less usable land that turn, and wins only by
    // moving the post-fetch shuffle after a draw the search already knows (analysis-Spirits.md, 2026-11-14).
    bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const override
    {
        static const bool env = EnvOn("MTG_SPIRITS_NO_FETCH_HOLD", true);
        if (heurarm::Flag(heurarm::SPIRITS_NO_FETCH_HOLD, env)) { return false; }
        return DeckProvider::ConsiderFetchHold(s, fetch);
    }
};

// Merfolk owns a provider so its copy-target policy and routing are reviewable.
// The root provider already supplies the shared hand-aware Aether Vial charge policy;
// VialProvider also carries a Slivers-specific discard rule that Merfolk must not inherit.
class MerfolkProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Check the Image/lord attack clock and Vial timing before proving a winless turn." }; }
    const char* Name() const override { return "Merfolk"; }
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // The USER-reviewed complete cast order (2026-12-31), MTG_MERFOLK_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
    bool OffersSpellBounceTarget(const GameState& s, const CardDefinition& def) const override;
    std::vector<int> KickedIslandizeTargets(const GameState& s, int controller) const override;
    void CopyCreatureCandidates(const GameState& s, const CardDefinition& def,
                                std::vector<int>& targets) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};

// Merfolk Turns has its own routing and certificate. Its card-specific activated
// abilities must not inherit the unrelated Merfolk list's narrowing hooks.
class MerfolkTurnsProvider : public DeckProvider
{
public:
    bool ClassifiesMainPhases() const override;
    std::optional<MainPhase> MainPhaseOverride(const GameState& state,
                                               const CardDefinition& def) const override;
    bool ProphetsSacrificeHeuristicEnabled() const override;
    bool SeahunterCandidates(const GameState& state, std::vector<std::string>& names) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Check champion, top-library casts and extra-turn loops before proving a winless turn." }; }
    const char* Name() const override { return "MerfolkTurns"; }
    // The 60-card list has one Lightning Greaves and no other haste source.
    // A fresh Prophets needs a plan action attaching it to that Prophets.
    int ProphetsFreshCombatEventCap(const GameState&, const std::vector<Action>&,
                                    const std::vector<int>&) const override;
    int ProphetsMerfolkVictimWidth(const GameState&, const std::vector<Action>&,
                                   int board_merfolk, int added_merfolk) const override;
    void TapTargetPumpTargets(const GameState& state, const Permanent& source,
                              bool is_pre_combat, std::vector<int>& targets) const override;
    void TapTargetPumpSamePlanTargets(const GameState& state, const Permanent& source,
                                      bool is_pre_combat, std::vector<int>& hand_targets) const override;
    uint16_t ChosenCreatureSubtypeId(const GameState& state, int controller,
                                     const CardDefinition& entering) const override;
};

// WORLDFIRE (onboarding 2026-11-21, docs/design/analysis-Worldfire.md). DERIVES FROM DeckProvider (the
// archetype-neutral default). Its one hook (below) PRUNES the tutors to missing combo pieces.
// Without its own signature the deck rode AntiLifegainProvider (Scalding Tarn / Flooded Strand's
// fetch_land_types and the two tutors' tutor_to_top trip `anti`) -- the archetype-neutral misroute class.
// Routed at the TOP of DetectDecisionProvider by its own signature (`worldfire`: Worldfire's exile-all and
// life-becomes params, or a CREATURE with suspend -- Keldon Halberdier), carried by no other deck.
//
// One hook, TutorCandidates (USER 2026-11-21, quoted at the definition): Mystical / Personal Tutor keep only
// the MISSING combo pieces -- Worldfire, a suspend threat (Rift Bolt), acceleration (Seething Song, Irencrag
// Feat) -- each kept only while missing (no duplicates; acceleration only while mana is short; a suspended
// threat counts once it arrives by next turn). A restriction; the search branches over what is kept (<= 4
// names, inside the base width 6). Nothing missing -> the tutor is not cast. Replaced a width-32 hook.
// MTG_WORLDFIRE_TUTOR_PIECES=0 -> the base list.
// =============================================================================================
// EnchantedEveningProvider -- the Enchanted Evening deck (GW enchantress / lock; ledger
// docs/design/analysis-Enchanted Evening.md). Created at onboarding (2026-11-25) because every shipped
// deck owns a provider (analyze-deck Stage 4a). An EMPTY derivation of DeckProvider (the Generic
// surface), so it inherits every judgement hook byte-for-byte: play-neutral by construction. The lock
// cluster (Enchanted Evening, Opalescence, Calming Verse, Parallax Wave, Force of Vigor) extends it.
// WALLS (Bant defender / toughness-damage; onboarding 2026-12-01). Derives from DeckProvider (== Generic behaviour):
// the deck routed to AntiLifegainProvider only by accident (its fetchlands' fetch_land_types), so the honest base is
// the generic one. Routed at the TOP of SelectDecisionProvider by its own signature (the `walls` flag: Assault
// Formation's grant, Arcades' defender-attack static, Overgrown Battlement's keyword-scaled mana -- params carried by
// no other card). Its hooks:
//   * ActivationOrderRank: Assault Formation's {G} grant runs LAST in the trailing pass (the grant's dominance fold
//     needs every payment and {T} activation of the plan done first -- DefenderGrantUsefulTargets).
//   * OrderDefenderAttackGrantTargets: the base order (most combat damage, then no own {T} ability, then m_number),
//     named here as this deck's reviewable target rule. ORDER ONLY.
//   * ComboCardValue: the greedy chooser's (d0 runner / beyond-horizon playout) value of a creature that assigns
//     combat damage by TOUGHNESS or has DEFENDER, of Assault Formation and of Arcades (EvalCard prices a creature by
//     printed power, so every wall would score 0 and the playout would never cast one). The permitted greedy sites
//     only; the search itself is untouched.
//   * Certificate: NotAssessed.
class WallsProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-turn bound must price toughness-as-damage (Assault Formation / Arcades) "
               "including the {2}{G} +0/+1 team pump the combat converter spends leftover mana on, Overgrown "
               "Battlement's defender-scaled mana, the walls' ETB draws and Arcades' enter-draw, and Tree of "
               "Redemption's life/toughness exchange before claiming no line wins." }; }
    const char* Name() const override { return "Walls"; }
    // The USER-reviewed complete cast order (2026-12-31), MTG_WALLS_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderActionRank(const GameState& s, const Action& a, int rank) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    int  LandDropCastOrderRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    int  ActivationOrderRank(const GameState& s, const CardDefinition& def) const override;
    void OrderDefenderAttackGrantTargets(const GameState& s, int controller, std::vector<int>& idx) const override;
    bool ComboCardValue(const GameState& s, const CardDefinition& def, int dmg_unit, int& out) const override;
    // The pre-combat creature-band tap order (claude-play sweep 2026-12-01, g4 T5 / g15 T8): mana creatures are
    // ordered by the combat damage their tap gives up -- a granted or grantable Overgrown Battlement is a
    // 4-damage attacker under Assault Formation, Birds of Paradise a 1-damage one -- not by the generic
    // "one big scaled body pays" rank. Definitions in DecisionProviders.cpp ("WallsProvider: tap order").
    int  ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    int  ManaSourceHoldValue(const GameState& s, const Permanent& p, const CardDefinition& def) const override;
    // Attack vs. mana for an attack-capable mana creature (claude-play sweep g1 / g4): stay home when the attack
    // deals no damage, or when its mana funds an extra Assault Formation +0/+1 team pump worth more than its own
    // swing. The attack declaration's standing exemption; definitions in DecisionProviders.cpp.
    bool ShouldAttackWith(const GameState& s, const Permanent& p) const override;
    // Assault Formation is not cumulative: a plan casting a second copy (one already ours, or two in one plan) is
    // dominated by the same plan without it (sound fold; never in human play).
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    // The cleanup-discard BUCKET policy (analysis-Walls.md 5i, USER ruling 2026-12-02): dead Formation / duplicate
    // Arcades, surplus mana above a next-turn target of 4, threats by castability next turn then value (Omens =
    // Blossoms first), a 3-defender floor; Shield Sphere and the first GSZ protected. A PRUNE: the candidate set is
    // the top three distinct names (index 0 decides under MTG_DISCARD_NODE + search width 1); the shed order is the
    // full ranking.
    // MTG_WALLS_BUCKET_DISCARD (DEFAULT ON; =0 -> the generic max-MV ranking). Definitions in DecisionProviders.cpp.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // Green Sun's Zenith's FETCH decision (USER 2026-12-02, "Prune it, I was talking about the fetch decision"):
    // which library creature the Chord-class put axis offers (SEARCH ONLY; human play is unnarrowed by the site).
    // MTG_WALLS_GSZ_LEGEND (default ON): no Arcades while one is ours. MTG_WALLS_GSZ_RULES (default ON pending the
    // USER): the USER's situational target rules. MTG_WALLS_GSZ_NO_JADDI (default OFF, an A/B arm): never Jaddi.
    // A HARD restriction at every budget (the house PutTargetOk mechanism); MTG_UNPRUNED's Tutor gate opens it.
    PutPolicy PutTargetPolicy(const GameState& s, int controller) const override;
    bool      PutTargetOk(const PutPolicy& pol, const CardDefinition& d) const override;
    // Assault Formation's {2}{G}: +0/+1 paid from mana FLOATING in main 1 (the combat converter cannot reach a float:
    // it empties when the phase ends, CR 500.4). The counts the float can fund (1..ceil(float / 3), within the
    // affordable maximum); the search branches over them beside not activating. Definition in DecisionProviders.cpp.
    std::vector<int> MainPhaseTeamPumpCounts(const GameState& s, const Permanent& source,
                                             int max_affordable) const override;
};

// SHADES (mono-black Swamp-doubling Exsanguinate; onboarding 2026-12-14, docs/design/analysis-Shades.md).
// An EMPTY derivation of DeckProvider: every judgement hook is Generic's, byte-for-byte. Without its own routing the
// list rode HydrasProvider by accident (Gauntlet of Power's land_tap_bonus / chosen_color_pump set `hydras`; Crypt
// Ghast's and Nirkana Revenant's land_tap_bonus would too), importing that deck's Gauntlet colour restriction and
// its other green-ramp narrowings unmeasured; the deck starts on Generic behaviour instead. Routed FIRST by its own
// signature (SelectDecisionProvider's `shades`): params carried by no other card, OR'd across five cards.
class ShadesProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-turn bound must price the Swamp mana doubling (every Crypt Ghast / Nirkana "
               "Revenant on board or cast this turn adds {B} per Swamp tap, Gauntlet of Power on black adds one per "
               "basic, Liliana's -6 emblem makes each Swamp {B}{B}{B}{B}, Dark Ritual and Sol Ring), the largest "
               "Exsanguinate X that mana funds (each opponent loses X; 2HG doubles it), one extort drain per extort "
               "instance per spell cast (every spell, flashback included), Nirkana's {B}: +1/+1 into an attack, and "
               "the tutors (Diabolic Tutor, Increasing Ambition and its two-card flashback, Liliana's +1) that can "
               "find an Exsanguinate or a doubler within the round before claiming no line wins." }; }
    const char* Name() const override { return "Shades"; }
    // THE SELF-DISCARD FOLD (MTG_SHADES_DISCARD_PRUNE, DEFAULT ON; =0 offers every target and name; 2026-12-15). Thoughtseize
    // / Hymn to Tourach at OURSELVES is offered only while we hold a card with flashback (Increasing Ambition), and a
    // self-targeted Thoughtseize only discards such a card. SOUND for this list's card pool: nothing in it reads our hand
    // size or our graveyard except a flashback cast, and nothing reads the opponent's hand (no Tourach watcher), so the
    // same cast at the OPPONENT -- same mana, same 2 life, the same extort triggers, our card kept as a free option (a
    // cleanup discard can still bin it) -- is never worse than discarding a card that has no graveyard use. Restricts
    // only; never consulted in human play or under MTG_UNPRUNED (the engine's gates).
    // The NAME half is applied at emission (OffersSelfDiscardName), not in PlanListAdmit: the plan signature does not key
    // the self-discard name, so the dedup folds the name variants into the first emitted one (Exsanguinate), and the old
    // per-plan drop of that survivor lost the Ambition line too (test_shades_cards "self-target discard", 2026-12-15).
    bool OffersDiscardSpellTarget(const GameState& s, const CardDefinition& spell, bool at_opponent) const override;
    bool OffersSelfDiscardName(const GameState& s, const CardDefinition& spell, const std::string& name) const override;
    //   (W) MTG_SHADES_WIPE_FOLD (DEFAULT ON, a sound fold): In Garruk's Wake with no opposing creature / planeswalker is
    //       cast only for extort (the opponent-discard fold's shape; definition in DecisionProviders.cpp).
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    // THE EXTORT SPARE FOLD (MTG_SHADES_EXTORT_SPARE; see DecisionProvider::ExtortSpareFold and the definition).
    bool ExtortSpareFold(const GameState& s) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    // The single-Exsanguinate verdict reads only a plan's actions and fields, so it commutes with the axes: applied to the
    // base list too (a memory bound), and to lazy views.
    bool PlanListFilterBeforeAxes(const GameState& s) const override { return PlanListFilterLive(s); }
    bool PlanListAdmitReadsLazyViews(const GameState&) const override { return true; }
    // THE PLAN-LIST PRICE (MTG_SHADES_PLAN_PRICE, DEFAULT ON; =0 off; MTG_SHADES_PLAN_PRICE_PER plans per unit, default
    // 4): every m1 plan list bills the decision budget for the plans it materialised (DecisionProvider::
    // PlanListPricePer). A re-pricing only, inert at an unlimited budget.
    int PlanListPricePer() const override;
    // ---- THE USER's SEARCH PRUNES (2026-12-15; definitions in DecisionProviders.cpp, "ShadesProvider: the USER's
    // prunes"). RESTRICT / ORDER only, autonomous play only (human play and the unpruned gates see every option).
    //   (T) MTG_SHADES_TUTOR_PRUNE (DEFAULT ON): Diabolic Tutor and Increasing Ambition (hand: one card; flashback: the
    //       two-card package) fetch only Exsanguinate, Nirkana Revenant or Crypt Ghast, in that order. Fallback: the
    //       unrestricted list when the library holds fewer of them than the fetch needs.
    //   (L) MTG_SHADES_LILIANA_PLUS1 (DEFAULT ON): on the turn Liliana of the Dark Realms enters, her -3 is offered only
    //       where it could be lethal (sound upper bound: a combat step is still ahead and an own creature can attack).
    //   (N) MTG_SHADES_LILIANA_NOIDLE (DEFAULT ON): a turn never ends with an activatable Liliana unactivated -- the
    //       end of the last main phase applies her +1 (EndOfTurnLoyaltyFold). Every pass stays offered.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool OffersSwampsPumpShrink(const GameState& s, const Permanent& walker, bool is_pre_combat) const override;
    //   (F) MTG_SHADES_LILIANA_M3_FOLD (DEFAULT ON, a sound fold, any turn): the -3 only as +X/+X on an own creature that
    //       can attack this turn, before combat (or at an opposing creature); every other -3 is dominated by the +1.
    bool OffersPumpShrinkTarget(const GameState& s, const Permanent& victim, bool shrink) const override;
    int EndOfTurnLoyaltyFold(const GameState& s, const Permanent& walker) const override;
    bool EndOfTurnLoyaltyFoldLive() const override;
    //   (G) MTG_SHADES_GAUNTLET_BLACK (DEFAULT ON, a sound fold): Gauntlet of Power's colour axis restricted to BLACK while
    //       the list's own cards prove no other colour can matter (definition in DecisionProviders.cpp).
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller, const CardDefinition& def) const override;
    //   (D) MTG_SHADES_ALWAYS_LAND (DEFAULT ON, a sound fold): pre-combat with the drop open, the no-land plans are
    //       dropped unless a better land can still arrive this turn (Liliana's +1, a tutor that can reach a land).
    bool OffersLandDeferral(const GameState& s) const override;
    //   (M) MTG_SHADES_MYRIAD_MAX (DEFAULT ON, a prune): a Swamp-only land search keeps only its maximal picks.
    int LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                            bool share_land_type, std::uint16_t subtype,
                            const std::vector<std::vector<std::string>>& picks) const override;
    // ---- THE USER's RULES OF 2026-12-17 (definitions in DecisionProviders.cpp, "ShadesProvider: the USER's rules of
    // 2026-12-17", with the USER's words). Each is DEFAULT ON, restrict-only, autonomous play only (never in human play,
    // never under MTG_UNPRUNED). The four predicates are virtual only so a unit test can pin the pre-rule behaviour.
    //   (XM) MTG_SHADES_X_ALWAYS_MAX: a cast Exsanguinate always takes its largest affordable X (the max-X fold with no
    //        hand-entry exception).
    //   (EX) MTG_SHADES_EXTORT_EXCESS: one extort variant per plan, paying from mana the plan leaves unspent
    //        (DecisionProvider::ExtortExcessOnly).
    //   (LL) MTG_SHADES_LILIANA_LETHAL_ONLY: Liliana's -3 only where it could be lethal, EVERY turn (was: entry turn).
    //   (TL) MTG_SHADES_TUTOR_LETHAL: the tutors fetch Exsanguinate only when it is lethal this turn or next, otherwise
    //        Nirkana Revenant when next turn's mana casts it, otherwise {Nirkana, Ghast}.
    virtual bool XAlwaysMaxRuleOn() const;
    virtual bool ExtortExcessRuleOn() const;
    virtual bool LilianaLethalOnlyRuleOn() const;
    virtual bool TutorLethalRuleOn() const;
    // Which reading of the tutor rule's "could be played" is live (DecisionProviders.cpp, (TL) readings): 0 = win-turn
    // (MTG_SHADES_TUTOR_WINTURN, default), 1 = castable-now (WINTURN=0), 2 = next-turn Nirkana (WINTURN=0 +
    // MTG_SHADES_TUTOR_NEXTTURN_NIRKANA=1, the ac88b02c7 reading). Virtual so a test can pin one.
    virtual int TutorRuleReading() const;
    bool ExtortExcessOnly(const GameState& s, int* per_fetch, int* fetch_min = nullptr) const override;
    // ---- THE USER's CLEANUP DISCARD ORDER (2026-12-18 ruling 8 + amendments; DecisionProviders.cpp "ShadesProvider: the
    // USER's cleanup discard order"). MTG_SHADES_DISCARD_KEEP, DEFAULT ON (the USER's order); =0 -> the generic highest-MV
    // shed. Keep: Exsanguinate 1 > doublers 2 net of the board > mana > one tutor (a tutor fills an empty Exsanguinate /
    // doubler slot at that slot's priority) > extra space; Wake / Hymn / Thoughtseize, a 2nd Arena, extra Baubles and
    // lands above the quota shed first. Re-asked after every shed (not prefix-stable).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};

// =============================================================================================
// FlickerProvider -- the Flicker deck (Bant ETB / blink value: Soulherder, Panharmonicon, Teleportation Circle,
// Thassa, Venser, Reflector Mage, Acidic Slime, Aether Channeler, Thragtusk, walls; ledger
// docs/design/analysis-Flicker.md, "Stage 4a provider"). Created at Stage 4a (2026-12-21): until then the list rode
// AntiLifegainProvider BY ACCIDENT -- Windswept Heath's and Misty Rainforest's fetch_land_types set the `anti`
// signature alone (the Morph / Boars / Walls / Keep Mana precedent).
//
// DERIVES FROM DeckProvider (the generic base; USER ruling 2026-12-21: "we do want the generic base and with its own
// fetch ranking"). The AntiLifegainProvider base the list was measured under through perf 15 is gone: its fetch
// ranking was tuned to AL's 4-colour shell, its cleanup discard measured noise here (+2 turns / 220 games), and its
// attack hold and m1/m2 split package were byte-identical no-ops on this list (Stage 4a part 2, per-hook A/B).
// The one hook group Flicker OWNS is the FETCH (scoped the way BoarsProvider scopes its fetch ranking): the USER's
// ranking below, one target (FetchSearchCandidates top-1, the on-play width 1, the battlefield pick width 1), with the
// per-line pip rank (FetchLineRankEnabled) off. Definition and the "need this turn" rule: DecisionProviders.cpp
// FlickerFetchOrder. ORDER + RESTRICT of the fetch target menu only; the unpruned audit and human play see every
// legal target (NarrowOnPlayFetch / WidenHumanFetchTargets).
// The Flicker heuristics of perf passes 1-13 (end-step blink tiers and folds, Venser +2 tiers / timing / emblem,
// Aether Channeler's draw / Bird / bounce rules, the Acidic Slime fold, the tier order, the lock carve-out) are NOT
// here: they are DecisionProvider ROOT hooks keyed on card params, so every provider holding those cards runs them,
// and none of them reads the provider's class.
//
// SIGNATURE (DetectDecisionProvider's `flicker`): params carried by no other deck, OR'd across FOUR cards so one
// deckbuilding swap cannot lose the routing -- Soulherder's creature_exiled_self_counters, Aether Channeler's
// etb_choose_one, Venser, the Sojourner's blink_own_permanent_until_end_step loyalty ability, and Teleportation
// Circle's artifact-or-creature end-step blink on a NON-artifact card. EXCLUDED, with reasons: Thassa's end-step
// blink (Gods carries Thassa), Panharmonicon's enter_trigger_doubler_types and any artifact end-step blinker
// (Conjurer's Closet) -- colourless staples; Reflector Mage (a W/U tempo creature Spirits or any Azorius list may
// add); Acidic Slime (Prevent Damage); Thragtusk's LTB token (Beasts); the walls' etb_self_draw (Walls); the fetch /
// shock / bounce lands and Spara's Headquarters.
// =============================================================================================
class FlickerProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A sound winless-turn bound must price every attacker that can still swing (a blinked "
               "creature returns summoning sick; Venser's -1 makes the team unblockable), Thragtusk's 3/3 on every "
               "exile, Soulherder's counters per creature exiled, Aether Channeler's Bird under Panharmonicon, and "
               "the mana a turn can make (Birds, the bounce lands) before claiming no line wins." }; }
    const char* Name() const override { return "Flicker"; }

    void EndStepBlinkOptions(const GameState& s, int controller, int source_num,
                             std::vector<int>& opts, int later_triggers = 0) const override;

    // THE FLICKER FETCH RANKING (USER 2026-12-21; MTG_FLICKER_FETCH_RANK, per-job heurarm, DEFAULT ON; =0 = the
    // DeckProvider fetch hooks, i.e. the generic order -- the A/B's arm G with MTG_FETCH_RANK_PIPS=1).
    std::vector<std::string> FetchCandidates(const GameState&, int, const CardParams&) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState&, int, const CardParams&,
                                                   const std::vector<std::string>& ranked) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    bool FetchLineRankEnabled(const GameState& s) const override;
    // The HELD-DROP CAST FOLD (perf pass 14; the proof is at DecisionProviders.cpp FlickerHoldLandFoldArmed).
    bool HoldLandFoldArmed(const GameState& s, std::vector<std::string>& hand_lands) const override;
    bool HoldLandCastsFoldable(const GameState& s, const std::vector<Action>& casts) const override;
    // THE KEEP-LINE DISCARD POLICY (DiscardKeepLines.cpp; docs/design/discard-bucket-drafts-panglacial-flicker-
    // grozoth.md). MTG_FLICKER_BUCKET_DISCARD = the cleanup discard, MTG_FLICKER_BUCKET_BOTTOM = London bottoming
    // before a keep table. Both DEFAULT ON (the USER's order). The two statics are for the unit tests.
    static bool BucketDiscardOn();
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    bool ShipsBucketBottoming(const GameState&) const override;
};

// Test hook: FlickerProvider's "need this turn" predicate (DecisionProviders.cpp ReadFlickerFetchCtx).
bool FlickerFetchNeedForTest(const GameState& s, int controller);
// Test hook: the held-drop fold's fetch-target invariance test (DecisionProviders.cpp FlickerFetchTopInvariant).
bool FlickerFetchTopInvariantForTest(const GameState& s, int controller, const CardParams& fetch_pp);

// FlickerAlBaseProvider -- TEMPORARY A/B arm (MTG_FLICKER_AL_BASE=1, per job, DEFAULT OFF): the list on the
// AntiLifegainProvider base it was measured under through perf 15 (an empty derivation + the held-drop fold), so the
// USER-ranking A/B can run every arm in one pooled batch. Deleted once the A/B is in.
class FlickerAlBaseProvider : public AntiLifegainProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED (temporary A/B arm of FlickerProvider; same open bound -- see FlickerProvider)." }; }
    const char* Name() const override { return "FlickerAlBase"; }
    bool HoldLandFoldArmed(const GameState& s, std::vector<std::string>& hand_lands) const override;
    bool HoldLandCastsFoldable(const GameState& s, const std::vector<Action>& casts) const override;
};

// KEEP MANA (mono-G / Simic-splash mana-retention ramp; onboarding 2026-12-03, docs/design/analysis-Keep Mana.md).
// An EMPTY derivation of DeckProvider: every judgement hook is Generic's, byte-for-byte. Before its own routing the
// list rode AntiLifegainProvider by accident (Misty Rainforest's fetch_land_types / Nature's Lore's land search set
// `anti` alone), which would have imported that deck's one-target fetch prune and lifegain-enabler tutor ranking;
// that list had no measurement, so the deck starts on Generic behaviour. Routed FIRST: its signature is carried by
// no other card (SelectDecisionProvider's `keep_mana`), and it must beat `anti` (the fetches) and `goblin` (Eye of
// Ugin's reduces_spell_subtype, which a LAND carrier no longer sets).
class KeepManaProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-turn bound must price the retained pool (Kruphix / Horizon Stone / Omnath "
               "keep unspent mana across every step, phase and TURN), every banked untap before the next turn "
               "(Wilderness Reclamation's end step, Awakening at both upkeeps, the bank fold), Omnath's +1/+1 per "
               "unspent green, Eye of Ugin's {2} Eldrazi discount and its {7},{T} tutor-to-hand, Kozilek's cast-trigger "
               "draw four, and Emrakul's extra turns (a kill inside the same round) before claiming no line wins." }; }
    const char* Name() const override { return "KeepMana"; }

    // ---- THE USER's SEARCH PRUNES (2026-12-04; definitions in DecisionProviders.cpp, "KeepManaProvider: the USER's
    // search prunes"). RESTRICT / ORDER only, autonomous play only: human play and the unpruned gates see every legal
    // option (the land-search width is LandSearchPickPruned's, MTG_UNPRUNE=landpick; Misty's on-play fan
    // MTG_UNPRUNE=fetch; the Eye's menu MTG_UNPRUNE=tutor).
    //   (L) MTG_KEEPMANA_LAND_PRUNE (heurarm KEEPMANA_LAND_PRUNE, DEFAULT ON): every land search keeps ONE pick --
    //       Breeding Pool for a search that can find it (Nature's Lore, Misty Rainforest), Forest for every other
    //       (Search for Tomorrow, Myriad Landscape: the full count), the other one when the wanted land is gone.
    //   (E) MTG_KEEPMANA_EYE_PRUNE (heurarm KEEPMANA_EYE_PRUNE, DEFAULT ON): Eye of Ugin's tutor fetches Emrakul;
    //       with none in the library Kozilek, then Ulamog. One option, always (USER: "Sure, dropping for just
    //       Emrakul ..."). The fail-to-find is withheld (dominated: see the .cpp).
    void LandSearchPickOrder(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchPickWidth(const GameState& s, int controller, int count, int to_hand,
                             bool basic_only, bool share_land_type, std::uint16_t subtype,
                             const std::vector<std::vector<std::string>>& picks) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  std::vector<std::vector<std::string>>& picks) const override;
    int  LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand, bool basic_only,
                                  bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
                                  const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller, const CardParams& fetch_pp,
                                                   const std::vector<std::string>& ranked) const override;
    bool TapTutorPutCandidates(const GameState& s, const CardDefinition& source,
                               std::vector<std::string>& names) const override;

    // ---- THE USER's DISCARD KEEP BUCKETS (2026-12-04; DecisionProviders.cpp "KeepManaProvider: discard KEEP
    // buckets"). MTG_KEEPMANA_DISCARD_BUCKETS (heurarm KEEPMANA_DISCARD_BUCKETS, DEFAULT ON, USER-approved): Mana /
    // a threat or threat searcher / untappers / one mana keeper, quotas net of the board; only the overflow is shed
    // first. =0 -> the generic highest-MV shed.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;

    // ---- THE MAIN-2 ELDRAZI DEFERRAL (2026-12-04, reshaped 2026-12-05; DecisionProviders.cpp "KeepManaProvider: the
    // main-2 Eldrazi deferral", with the soundness argument). MTG_KEEPMANA_M2_DEFER_OMNATH (heurarm of the same name),
    // DEFAULT ON (the USER adopted it 2026-12-05): on turns an Omnath of ours can attack. A TIMING rule on the one
    // main-1 plan (DefersToPostCombat): main 1 is searched as single-main play searches it; the chosen / evaluated
    // plan's Eldrazi casts, Eye tutor and untappers execute after combat (TurnSolver::SplitPostCombatTail). The
    // executor's main 2 opens while that tail is pending.
    bool MayDeferToPostCombat() const override;
    bool DefersToPostCombat(const GameState& s, const Action& a) const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;

    // ---- THE ULAMOG FIXED TARGET PICK (USER 2026-12-05; DecisionProviders.cpp "KeepManaProvider: the Ulamog fixed
    // target pick"). MTG_KEEPMANA_ULAMOG_FIXED_TARGET (heurarm KEEPMANA_ULAMOG_FIXED_TARGET, DEFAULT ON): the cast
    // trigger's targets are the first legal ones of the generic CastTriggerTargetFixedOrder; no searched target fan.
    bool CastTriggerTargetFixedPick() const override;
};

// ==== DonateProvider (Donate / Illusions of Grandeur / Abyssal Persecutor; Stage 2 2026-12-09) ==========================
// docs/design/donate-control-exchange.md section 4.4; ledger docs/design/analysis-Donate.md. ROUTED by a signature no
// other deck carries: Abyssal Persecutor's cant_win_opponents_cant_lose, OR Donate's donate_own_permanent together
// with Illusions' ltb_controller_loses_life. Its own class (NOT CreatureGivingProvider, whose AgeCounters
// MoreDominates would be wrong here: Illusions' age counters price its upkeep). Every hook below either RESTRICTS /
// ORDERS options or adds a projection; nothing picks inside the search window.
//   * RestrictDonateTargets: lands are dropped from Donate's BATTLEFIELD targets -- giving a land only removes a mana
//     source and no card in the pool rewards it (a disclosed prune). Hand targets are kept.
//   * CastsModelledInertCard + OffersCastNow: Toxic Deluge (goldfish_inert by the 2026-10-27 Cyclone ruling) is CAST
//     here, offered only while we control a cant_win_opponents_cant_lose creature (PROVISIONAL, ledger Q5): its only
//     other goldfish effects kill the opponent's spawns (Puca's targets) or our own stolen bodies, never a gain.
//   * HasExtraLethalModel / ExtraLethalDamage: Donate on Illusions is a THIS-TURN kill (the opponent loses 20 at its
//     upkeep, credited to our turn), so 20 per Donate cast with an Illusions ours or cast this plan (optimistic:
//     execution arbitrates). The Persecutor lock's projection gate is the engine's (PersecutorLockBlocksProjectedWin).
//   * NOT implemented, deliberately (design section 2.5): ProvenWinlessThisTurn (a damage-only proof would delete the
//     Donate kill, which deals no damage) and PostCombatCannotKillOptIn (main 2 is where Persecutor lines kill).
//   * OpponentPaysCumulativeUpkeep: inherited FALSE (Q1). Cast order: the generic order (USER-owned, Q6).
// Buyback's Sprout Swarm may be recast repeatedly in one main phase. Its provider
// stops offering paid recasts once the existing board can win at the next attack.
// This is a payoff bound, not a cap on the printed spell or on human play.
// The USER's prunes (2026-12-12, DEFAULT ON since 2026-12-13): Pool-first fetches, the Sprawl blue rule, Anvil
// fodder, and the KEEP BUCKETS (buybackbuckets::KeepKeys, DecisionProviders.cpp) that drive the cleanup discard
// and Brainstorm's put-back fan. Human play and MTG_UNPRUNED keep every legal option.
class BuybackProvider : public DeckProvider
{
public:
    const char* Name() const override { return "Buyback"; }
    // USER-approved full cast order (2026-12-30), DEFAULT OFF pending paired validation. Exploration and Sprawl
    // exchange only when the available land drops give Exploration no additional land to play this turn.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    const char* CastOrderTierName(int rank) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Repeated Sprout Swarm can grow combat damage within a main phase." }; }
    // This 60-card pool can make the opponent lose only through combat. Sprout
    // tokens made after combat lack haste; Capsize, Spell Burst and Whispers
    // have no post-combat kill effect. Revisit if the deck list gains one.
    bool PostCombatCannotKillOptIn() const override;
    // The same vouch covers the horizon grade: opponent life is the whole Buyback no-win leaf (no own-life pricing,
    // no progress term), and nothing after combat moves it.
    bool HorizonM2GradeInertOptIn() const override { return PostCombatCannotKillOptIn(); }
    // Checked card by card against Buyback.cod (2026-12-13): no haste or pump, no damage / drain / life loss of any
    // kind, Sprout Swarm's Saprolings and Birds enter summoning-sick, Capsize bouncing a passive opponent's land changes
    // no combat, and convoke can only TAP a would-be attacker. So a horizon-turn main 1 cannot raise that turn's damage.
    bool HorizonM1GradeInertOptIn() const override { return PostCombatCannotKillOptIn(); }
    bool OffersPaidBuyback(const GameState& s, const CardDefinition& def) const override;
    bool FreeBuybackDominatesPlain(const GameState& s, const CardDefinition& def) const override;
    // USER prune 2026-12-13: the last Sprout Swarm in hand is never cast without buyback (MTG_BUYBACK_LAST_SPROUT_BUYBACK).
    bool DropsPlainBuybackCast(const GameState& s, const CardDefinition& def) const override;
    // Perf part 5 (USER proposal, DEFAULT ON per the USER 2026-12-14): MTG_BUYBACK_CONVOKE_FREE_FIRST.
    bool OffersConvokeArm(const GameState& s, const CardDefinition& def, const ManaCost& base_cost,
                          const ConvokeClasses& cc, int green, int other) const override;
    // Perf part 5 (DEFAULT ON per the USER 2026-12-14): MTG_BUYBACK_KAROO_RULE -- the Chamber's return is the bounce order's front.
    std::vector<int> BounceSearchCandidates(const GameState& s, int controller, int self_index,
                                            const std::vector<int>& legal, int* why = nullptr) const override;
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    // USER land rulings 2026-12-13 (MTG_BUYBACK_HEATH_FIRST, MTG_BUYBACK_LAND_TYPES, MTG_BUYBACK_HOLD_NEEDS_DRAW).
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    bool AdmitCounterRiderCard(const GameState& s, int controller,
                               const CardDefinition& rider) const override;
    bool OffersPermanentBounceTarget(const GameState& s, const CardDefinition& def,
                                     const Permanent& target) const override;
    std::vector<std::string> FetchSearchCandidates(const GameState& s, int controller,
        const CardParams& fetch_pp, const std::vector<std::string>& ranked) const override;
    int OnPlayFetchWidth(const GameState& s, const CardDefinition& fetch) const override;
    void LandSearchFetchPickOrder(const GameState& s, int controller, int count, int to_hand,
        bool basic_only, bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
        std::vector<std::vector<std::string>>& picks) const override;
    int LandSearchFetchPickWidth(const GameState& s, int controller, int count, int to_hand,
        bool basic_only, bool share_land_type, std::uint16_t subtype, std::uint16_t subtype_alt,
        const std::vector<std::vector<std::string>>& picks) const override;
    bool LandSearchPickOrderKey(const GameState& s, int controller, std::uint64_t& key) const override;
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller,
                                          const CardDefinition& def) const override;
    std::vector<int> AnvilImprintCandidates(const GameState& s, int controller,
        const CardDefinition& anvil, const std::vector<int>& eligible) const override;
    bool AnvilImprintDeclineSearched(const GameState& s) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState& s,
        const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
        const std::vector<std::string>* required_pieces) const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;   // MTG_BUYBACK_DISCARD_ORDER live
    bool ShipsBucketBottoming(const GameState&) const override;      // MTG_BUYBACK_BUCKET_BOTTOM && the buckets on
    bool CleanupDiscardShedStable() const override;
    bool PutBackRankingPerCard(const GameState& s) const override;
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
    bool CantripReadinessOf(const GameState& s, int controller, CantripReadiness& out) const override;
    bool ScoreTopDisposition(const GameState& s, int controller, const CantripReadiness& r,
                             const TopDispositionView& view, int& score_out) const override;
    bool CantripPlansActive(const GameState& s, bool putback) const override;
    int CantripFanCap(const GameState& s, bool putback) const override;
    bool CantripPlanOf(const GameState& s, int controller, const CantripReadiness& r,
                      const TopDispositionView& view, int& plan_out) const override;
};

class DonateProvider : public DeckProvider
{
public:
    // Preordain's scry is searched: +0.114 turns/game slower without it (560 pairs, se 0.016); 2HG agrees. 2027-01-01.
    bool SearchesNonBurnCastScry(const GameState&) const override { return true; }
    const char* Name() const override { return "Donate"; }
    // WIP cost probe: the 64k cap saves only 1-2% CPU in a pooled Donate A/B
    // and still fails the 3x Hinata gate, so keep the fleet 16k default.
    int SolveMemoEntryCapOptIn() const override
    {
        static const bool e = EnvOn("MTG_DONATE_SOLVE_MEMO_64K"); // DEFAULT OFF; =1 tries 64k
        return heurarm::Flag(heurarm::DONATE_SOLVE_MEMO_64K, e) ? 65536 : 0;
    }
    int BpEnumCacheEntryCapOptIn() const override { return 32768; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-this-turn proof must count the NON-damage kills: Donate (or a Puca's "
               "Mischief exchange) giving the opponent an Illusions of Grandeur that it sacrifices at its upkeep "
               "(20 life loss, credited to this turn), and Abyssal Persecutor's lock -- an opponent at <= 0 is alive "
               "until Donate / Innocent Blood / Toxic Deluge X>=6 / an exchange removes it, usually in main 2. A "
               "damage-only bound would delete both lines." }; }
    void RestrictDonateTargets(const GameState& s, const CardDefinition& spell, bool hand,
                               std::vector<int>& nums) const override;
    bool CastsModelledInertCard(const CardDefinition& def) const override
    { return def.params.pay_x_life_all_creatures_minus_x; }
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    bool ConsiderFetchHold(const GameState& s, const CardDefinition& fetch) const override;
    bool GreedyLandHonoursOffer() const override;
    bool HasExtraLethalModel() const override { return true; }
    int  ExtraLethalDamage(const GameState& s, const std::vector<const CardDefinition*>& casting) const override;
    // Puca's Mischief's options: a SOUND Pareto fold among the opponent's definition-less spawns (a bigger body we
    // receive is never worse in the goldfish: the opponent never blocks, and a body survives more of a Deluge), then
    // the FRONT (the playout policy beyond the horizon): Persecutor for the best spawn when the opponent is at <= 0
    // (an immediate win), else the oldest Illusions for the best partner, else decline. Everything else stays searched.
    void UpkeepExchangeOrder(const GameState& s, int controller,
                             std::vector<std::pair<int, int>>& opts) const override;
    // THE POST-COMBAT MAIN (MTG_DONATE_M2_ON_DAMAGE, DEFAULT OFF): =1 -> no full every-turn main 2; a FULL-menu one
    // opens only on a turn whose combat dealt the opponent damage (the Persecutor line: attack to <= 0, then a breaker).
    bool MayOpenRestrictedSecondMain() const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool RestrictsCollectedActions() const override;
    bool Main1LandDropFolded(const GameState& s) const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmitAt(const GameState& s, bool is_pre_combat,
                         const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    const char* CastOrderTierName(int rank) const override;

    // ---- THE KEEP BUCKETS AND THE CONTROL-SPELL PRUNE (USER 2026-12-09; docs/design/donate-keep-buckets.md). ONE
    // ranking (donatebuckets::DonateBucketRank, below), four consumers, each behind its own lever:
    //   * MTG_DONATE_CONTROL_PRUNE (OffersCastNow): Thoughtseize / Memory Lapse never offered; Innocent Blood only
    //     while we control a Persecutor. DEFAULT OFF until measured.
    //   * MTG_DONATE_KEEP_BUCKETS: the cleanup discard sheds fodder first, then the lowest bucket; Ponder's default
    //     keeps the three in bucket order iff one fills an open bucket, else shuffles; Preordain's default keeps on
    //     top the cards that fill an open bucket (bucket order) and bottoms the rest. DEFAULT OFF.
    //   * MTG_DONATE_BUCKET_RESTRICT (ON under the buckets): the buckets PRUNE -- one discard candidate, Ponder's fan
    //     is the bucket disposition alone (ReorderSingleCandidate), Preordain's per-card verdicts and kept order are
    //     firm (ScryVerdict / ScryKeptOrder). =0 -> ordering only (the bucket pick is candidate 0, all searched).
    //   * MTG_DONATE_PUTBACK_BUCKETS (proposed, pending the USER; DEFAULT OFF): Brainstorm's put-back ranking and Dig
    //     Through Time's take ranking follow the buckets. ORDER only.
    // Human play and the unpruned audit see every option (the rules are only their defaults).
    TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                      LookKind kind, int keep_decision) const override;
    // HUMAN PLAY's static cantrip defaults follow the keep buckets whatever MTG_DONATE_KEEP_BUCKETS says (USER
    // 2026-12-15, asked whether the viewer's tie fallback should be the generic rule or the keep buckets: "Is this
    // just for the viewer? If so, yes we should use the keep buckets."). Ponder / Preordain: the bucket disposition;
    // Brainstorm: a put-back slot whose default card the human already used falls back along the bucket ranking.
    // Read only by the human chooser, never by autonomous play.
    bool HumanLookDefault(const GameState& s, const std::vector<Card>& looked, LookKind kind,
                          TopDisposition& out) const override;
    bool HumanPutBackRankedFallback(const GameState& s) const override;
    bool KeepReorderTop(const GameState& s, const std::vector<Card>& top) const override;
    bool ReorderSingleCandidate(const GameState& s) const override;
    bool ReorderKeepShuffleOnly(const GameState& s) const override;
    int  ScryVerdict(const GameState& s, const Card& card) const override;
    bool ScryKeptOrder(const GameState& s, const std::vector<Card>& looked, std::vector<int>& kept) const override;
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;
    bool PutBackRankingPerCard(const GameState& s) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
    std::vector<int> LookTakeRanking(const GameState& s, const std::vector<Card>& looked) const override;
    int LookTakeSearchCap(const GameState& s) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    // MTG_BOTTOM_VIA_DISCARD opt-in (comparison only): follows MTG_DONATE_KEEP_BUCKETS, which is DEFAULT OFF, so an arm
    // that wants Donate's buckets as its bottom rule must set that lever too.
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // OUR OWN ILLUSIONS OF GRANDEUR'S CUMULATIVE UPKEEP (USER 2026-12-10; donate-keep-buckets.md section 6): the echo
    // axis offers PAY only (MTG_DONATE_ILLUSIONS_PAY, DEFAULT ON). Under MTG_DONATE_ILLUSIONS_DECLINE_FIRST (DEFAULT
    // OFF) decline stays offered at the first upkeep (one age counter) while another Illusions is still in hand.
    bool EchoInvertRestrictLive(const GameState& s) const override;
    bool EchoInvertOffered(const GameState& s, const CardDefinition& d, int age_at_upkeep,
                           int hand_copies_after) const override;
};

// Donate's keep buckets (DonateProvider above; docs/design/donate-keep-buckets.md section 2), exposed for the unit tests.
namespace donatebuckets
{
// Bucket ids in the spec's priority order (1 = highest). kFodder fills no bucket and is shed first.
enum Bucket : int { kWin = 1, kExchange = 2, kLandsFirst = 3, kCantrip = 4, kDelve = 5, kKill = 6, kLandsRest = 7,
                    kFodder = 8 };
struct Entry
{
    int hand_index = -1;   // >= 0: a hand card (non-staged); -1: a looked-at card (look_index)
    int look_index = -1;
    int bucket     = kFodder;
    int key        = 0;    // keep value: HIGHER keeps; the shed order is ascending key
};
struct Rank
{
    std::vector<Entry> entries;   // hand cards (non-staged) in hand order, then the looked cards in look order
    bool win_filled      = false; // bucket 1 (Illusions, or a Persecutor substitute) held -- battlefield included
    bool exchange_filled = false; // bucket 2 (Donate, or a Puca's Mischief substitute) held
    bool persecutor_win  = false; // a Persecutor holds bucket 1
    bool pieces          = false; // win_filled && exchange_filled: lands up to 5 rank ahead of the cantrips
};
// The pool is `me`'s hand plus `looked` (a dig spell's cards, may be null); caps count the battlefield.
Rank DonateBucketRank(const GameState& s, int me, const std::vector<Card>* looked = nullptr);
// Hand indices, most expendable first (ascending key; ties shed the later hand card first).
std::vector<int> ShedOrder(const Rank& r);
// Look indices best first (descending key; ties in look order); `fill_only` keeps only bucket-filling cards.
std::vector<int> LookedOrder(const Rank& r, bool fill_only);
// The control-spell prune's verdict for a cast of `def` when the prune is LIVE (the lever on, not human play, not
// unpruned); `prune_live` false -> always offered. Pure, so the unit tests can pin both branches.
bool ControlCastOffered(const GameState& s, int controller, const CardDefinition& def, bool prune_live);
bool ControlPruneOn();    // MTG_DONATE_CONTROL_PRUNE, DEFAULT OFF
bool KeepBucketsOn();     // MTG_DONATE_KEEP_BUCKETS, DEFAULT OFF
bool RestrictOn();        // MTG_DONATE_BUCKET_RESTRICT, ON under KeepBucketsOn
bool PutBackOn();         // MTG_DONATE_PUTBACK_BUCKETS, DEFAULT OFF
bool FetchFirstOn();      // MTG_DONATE_FETCH_FIRST, DEFAULT OFF
bool IllusionsPayOn();    // MTG_DONATE_ILLUSIONS_PAY, DEFAULT ON
bool IllusionsDeclineFirstOn();   // MTG_DONATE_ILLUSIONS_DECLINE_FIRST, DEFAULT OFF
// The Illusions pay prune's verdict for one obligation (EchoInvertOffered's body; pure for the unit tests).
bool IllusionsDeclineOffered(const CardDefinition& d, int age_at_upkeep, int hand_copies_after, bool decline_first);
}

// Keep Mana's search prunes (KeepManaProvider above), exposed for the unit tests.
namespace keepmanaprune
{
bool LandOn();            // MTG_KEEPMANA_LAND_PRUNE, DEFAULT ON
bool EyeOn();             // MTG_KEEPMANA_EYE_PRUNE, DEFAULT ON
// The USER's land preference: picks holding more lands first (the full count), then more Breeding Pools, then more
// Forests; stable otherwise. Applied to every land-search list of this deck while LandOn().
void OrderPicks(std::vector<std::vector<std::string>>& picks);
bool DiscardBucketsOn();  // MTG_KEEPMANA_DISCARD_BUCKETS, DEFAULT ON
bool UlamogFixedTargetOn(); // MTG_KEEPMANA_ULAMOG_FIXED_TARGET, DEFAULT ON (USER-approved)
bool M2DeferOn();         // MTG_KEEPMANA_M2_DEFER_OMNATH, DEFAULT ON (USER-adopted 2026-12-05)
bool IsUntapperDef(const CardDefinition& d);
// Is this turn a deferral turn (the lever on and an Omnath of ours that can attack this turn)? Stable
// from main 1 through the post-combat main: it reads only the lever and Omnath's summoning sickness.
bool M2DeferTurn(const GameState& s);
// Is `a` a deferred action: a hand cast of an Eldrazi creature or of an untapper, or Eye of Ugin's {7},{T} tutor?
bool IsDeferredAction(const Action& a);
}

class EnchantedEveningProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. A winless-turn bound must price Enchantress's Presence draws off every "
               "enchantment cast (each can find a castable card mid-turn), Sterling Grove's tutor-to-top "
               "feeding those draws, and the Opalescence attack (every non-Aura enchantment a P/T = MV "
               "creature, Enchanted Evening making every permanent one) before claiming no line wins." }; }
    const char* Name() const override { return "EnchantedEvening"; }

    // SOUND DOMINANCE FOLDS (lock steps 3 / 5, 2026-11-25; default ON, no flag -- CLAUDE.md "collapse wasted search").
    // Premise, true of this list: nothing in it rewards casting an instant or sorcery as such (Enchantress's
    // Presence draws on ENCHANTMENT spells only; no storm / prowess / graveyard count), so a cast that changes no
    // permanent only spends mana and a card, and NOT casting it (always offered) reaches a weakly better state.
    //   * Calming Verse KEEP with no enchantment we don't control: clause 1 destroys nothing, and KEEP's floated
    //     lands leave the board as it was (an untapped land is at least as good as the mana it floats), or -- a
    //     land it cannot float -- clause 2 fires, which is SWEEP-SELF's result (still offered). Withdrawn.
    //   * Force of Vigor with no target (the "up to" empty set): resolves to nothing. Withdrawn; with no legal
    //     target the cast is not offered at all.
    // A list that adds a cast-count payoff must drop both.
    void CalmingVerseVariants(const GameState& s, int controller, bool& keep, bool& sweep) const override
    {
        (void)sweep;
        bool opposing = false;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index != controller && p.card.IsEnchantment()) { opposing = true; break; } }
        if (!opposing) { keep = false; }
    }
    void DestroyUpToArtEnchTargetOptions(const GameState& s, int controller,
                                         std::vector<std::vector<int>>& options) const override
    {
        (void)s; (void)controller;
        options.erase(std::remove_if(options.begin(), options.end(),
                                     [](const std::vector<int>& o) { return o.empty(); }),
                      options.end());
    }
    // USER ruling 7 (2026-11-25): *"The default for Parallax Wave and Opalescence in this deck should be to exile all
    // opponent creatures."* -- the deck default, so this provider adopts PerformWaveOpalSweep (SpellEffects.h) at the
    // opponent's end step (lock cluster step 4).
    bool WaveOpalSweepRule() const override { return true; }

    // ---- USER rulings 15 / 16 (2026-11-25/26): the GROVE / TUTOR PRUNE, one lever MTG_EE_USER_PRUNE (heurarm
    // EE_USER_PRUNE, DEFAULT ON, USER-requested; =0 -> the unrestricted search, the A/B arm; adoption is the USER's).
    // Restrict / order only; the search branches over every option kept. Never consulted in human play or under the
    // unpruned gate (the human sees every legal name; the tutor menu puts this ranking first). Definitions in
    // DecisionProviders.cpp ("EnchantedEveningProvider: the USER's Grove / tutor prune").
    //   (A) PlanListAdmit: no plan puts a SECOND Sterling Grove onto the battlefield while one stays -- a plan that
    //       casts a Grove is kept only when (our Groves + Groves it casts - Grove sacrifice activations it holds) <= 1.
    //   (B) TutorCandidates (Grove's sacrifice tutor AND Idyllic Tutor): missing lock pieces (Enchanted Evening,
    //       Opalescence, Parallax Wave), then ONE mana Aura (Wild Growth / Utopia Sprawl) while mana is short, then
    //       Enchantress's Presence (only while no lock piece is fetchable or mana is short); nothing else, no copy of
    //       a piece already in hand or on our battlefield. Empty -> the tutor is not cast / the Grove not activated
    //       (TutorNeedsCandidate).
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool TutorNeedsCandidate(const GameState& s, int controller, const CardParams& pp) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
};

// The Enchanted Evening tutor prune's census and pick (USER rulings 15 / 16), exposed for the unit tests.
namespace eeprune
{
bool On();   // MTG_EE_USER_PRUNE (heurarm EE_USER_PRUNE), DEFAULT ON; false in human play / under the unpruned gate
struct Census
{
    int total = 0;      // our mana sources' units: each land 1 (an uncracked fetch 1), + each land Aura's extra
    int white = 0;      // ...of which can be white
    int forests = 0;    // our lands with the Forest subtype (Utopia Sprawl's host)
    bool fetch_forest = false;   // an uncracked fetch that can find a Forest (a Sprawl host next)
    bool have_ee = false, have_opal = false, have_wave = false, have_presence = false;   // hand or our battlefield
    bool lib_ee = false, lib_opal = false, lib_wave = false, lib_presence = false;
    bool lib_wild_growth = false, lib_sprawl = false;
};
Census CensusOf(const GameState& s, int controller);
bool LockPieceFetchable(const Census& c);
bool ManaNeeded(const Census& c);           // B4: < 4 or < 2 white; at exactly 4 only with no lock piece fetchable
bool PreferSprawl(const Census& c);         // B3: short of white (with a Forest host) or 2+ Forests
// The amendment arm MTG_EE_GROVE_PRELOCK (heurarm EE_GROVE_PRELOCK, DEFAULT OFF): the pre-lock Grove beater exception
// is live -- the amendment on, Enchanted Evening not on our battlefield, an Opalescence ours or in hand.
bool GrovePrelockException(const GameState& s, int controller);
// ...and its SECOND-OPALESCENCE extension: EE not ours, an Opalescence on our battlefield, none in hand -> the enchantment
// tutors may fetch a second Opalescence (after the missing lock pieces). Seed 10000 gi=50.
bool SecondOpalExtension(const GameState& s, int controller);
}

class WorldfireProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. Check the Worldfire reach (nine mana from rituals, Lotus Bloom, storage and depletion lands) and next-upkeep suspend arrivals (Rift Bolt, Halberdier) before proving a winless turn." }; }
    const char* Name() const override { return "Worldfire"; }
    // The USER-reviewed complete cast order, MTG_WORLDFIRE_FULL_ORDER; ReviewedCastOrders.cpp.
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    int  CastOrderRankLatest(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    // Storage activation amount (USER 2026-12-05): ALL counters on a turn that can go off, the plan's exact amount on
    // a turn that cannot. Definition and the ruling in DecisionProviders.cpp.
    StorageAmount StorageActivationAmount(const GameState& s) const override;
    // Mystical / Personal Tutor fetch ONLY a missing combo piece (USER 2026-11-21, below).
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    // An empty prune means nothing is missing: the tutor is not cast at all.
    bool TutorNeedsCandidate(const GameState& s, int controller, const CardParams& pp) const override;
    // Rift Bolt is held for the combo (USER 2026-11-21): cast only when lethal, suspended only on a turn
    // Worldfire can go off (or once the opponent is already within reach).
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    bool OffersSuspend(const GameState& s, int controller, const CardDefinition& def) const override;

    // THE BUCKETED KEEP ORDER (docs/design/worldfire-discard-buckets.md; every consumer DEFAULT ON since
    // 2026-11-22, each =0 to turn it off; MTG_WORLDFIRE_ORDER_DEADLINE, also ON, orders the Ponder/Preordain keeps). ONE ranking (WorldfireKeepRank in DecisionProviders.cpp:
    // quota-first buckets netted against the board, the suspended cards and the go-off projection T*), four
    // consumers, each its own lever:
    //   * MTG_WORLDFIRE_BUCKET_DISCARD    -- cleanup sheds the lowest-ranked card (one index, re-ranked per shed);
    //   * MTG_WORLDFIRE_BRAINSTORM_RULE   -- Brainstorm puts back the two lowest-ranked, the higher on top; the
    //                                        searched put-back fan is pruned to that pick (MTG_WORLDFIRE_BRAINSTORM_SINGLE,
    //                                        on under the rule; =0 keeps the rule as the fan's ORDER only);
    //   * MTG_WORLDFIRE_PONDER_RULE       -- the ranking fixes the ORDER of the three (best first); keep-in-that-order
    //                                        vs shuffle stays SEARCHED (ReorderKeepShuffleOnly). MTG_WORLDFIRE_PONDER_SINGLE
    //                                        (OFF) also lets the ranking decide the shuffle (keep iff a looked card fills
    //                                        an unfilled quota) and prunes the fan to that one disposition;
    //   * MTG_WORLDFIRE_PREORDAIN_RULE    -- scry 2: keep a card iff it fills a still-unfilled quota, best first;
    //                                        with a piece GENUINELY missing (MTG_WORLDFIRE_PREORDAIN_AGGRESSIVE, on under
    //                                        the rule) keep only that piece or a tutor for it, bottoming the rest --
    //                                        dig included (MTG_WORLDFIRE_PREORDAIN_AGGR_DIG=0 keeps a quota dig spell);
    //                                        a missing finisher triggers it too (MTG_WORLDFIRE_PREORDAIN_AGGR_FINISHER=0:
    //                                        only a missing Worldfire).
    // Human play and the unpruned audit see every option (the rules are only their defaults).
    TopDisposition TopDispositionPick(const GameState& s, const std::vector<Card>& looked,
                                      LookKind kind, int keep_decision) const override;
    bool KeepReorderTop(const GameState& s, const std::vector<Card>& top) const override;
    bool ReorderSingleCandidate(const GameState& s) const override;
    bool ReorderKeepShuffleOnly(const GameState& s) const override;
    std::vector<int> PutBackRanking(const GameState& s, int controller) const override;
    bool PutBackRankingPerCard(const GameState& s) const override;
    bool PutBackSingleCandidate(const GameState& s) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
};

// ---- STORAGE LANDS (R/G storage-land ramp into Emrakul / Crackle with Power / Fall of the Titans; onboarding
// 2026-11-28, docs/design/analysis-Storage Lands.md). Its OWN provider from day one (the always-own-a-provider rule).
// Before it the deck carried no archetype signature and rode Generic, so this is an EMPTY DeckProvider derivation --
// every judgement hook inherited byte-for-byte, play-neutral by construction; it exists as the deck's name in the
// audit and the place for its future proof / heuristics. SIGNATURE (DetectDecisionProvider's `storage_lands`): params
// no other card in cards.json carries, OR-ed across FOUR different cards so one deckbuilding swap cannot lose it --
// Drop of Honey's upkeep_destroy_least_power_creature / sacrifice_when_no_creatures, Fall of the Titans' surge_cost /
// x_damage_max_targets, Tinder Farm's multi-colour sac pin, and a GREEN storage land (Rushwood Grove / Hollow Trees;
// the red ones, Mercadian Bazaar / Dwarven Hold, are shared with Dragonstorm and Worldfire and are deliberately NOT
// terms). Routed first, above every other signature.
class StorageLandsProvider : public DeckProvider
{
public:
    // ---- Storage Lands policy (2026-11-29, docs/design/analysis-Storage Lands.md D3 / 5i; DecisionProviders.cpp has
    // the USER rulings verbatim and every threshold's reason).
    //   TASK 1, Drop of Honey -- MTG_STORAGELANDS_DROP_PRUNE (heurarm, DEFAULT ON, LOSSY BY USER RULING): a Drop cast is
    //     offered only in the USER's situation. OffersCastNow holds the STATE half (no creature of ours, 1..N opposing
    //     creatures, and they can all die to Drop's one-per-upkeep before Emrakul can land); PlanListAdmit the PLAN half
    //     ("the mana is not wanted elsewhere": no other paid spell in the plan, and an idle renewable {G} source).
    //     MTG_STORAGELANDS_DROP_LAST (DEFAULT OFF, read only with the prune off): the budget-staged form -- such plans are
    //     move-ordered LAST (PlanMoveOrderBack), nothing refused. Threshold arms _LOOSE / _STRICT.
    //   TASK 2, cleanup discard -- MTG_STORAGELANDS_BUCKET_DISCARD (heurarm, DEFAULT ON): the amended 5i buckets, ONE index
    //     per consultation through CleanupDiscardRankingWithOrder; re-ranked per shed (not prefix-stable).
    // Human play and the unpruned audit see every option.
    struct DropSituation { int max_opp = 2; int clear_by = 5; };
    static DropSituation DropThresholds();
    // The STATE half for a Drop cast on `turn` (the current turn; the discard rule asks it for next turn).
    static bool DropStateFits(const GameState& s, int controller, int turn);
    // The PLAN half: `actions` (+ the plan's land drop) spend nothing else and an idle renewable {G} source pays Drop.
    static bool DropPlanFits(const GameState& s, int controller, const std::vector<Action>& actions,
                             const std::string* land);
    static bool DropPruneOn();
    static bool DropLastOn();
    static bool BucketDiscardOn();
    // "Late" from the board (USER 2026-12-05): how many turns AFTER next turn until the projected mana reaches the
    // payoff's cost (0 = castable next turn; capped at kSlTurnsFar). The discard's late rules read it per card
    // (DecisionProviders.cpp, TurnsToPayoff).
    static int TurnsToPayoff(const GameState& s);
    bool OffersCastNow(const GameState& s, int controller, const CardDefinition& def) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    bool PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands,
                           const std::vector<int>& sel, bool projected_lethal) const override;
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    // The full keep-ladder shed order (most expendable first; staged cards omitted), before the engine's
    // protections. Exposed for the unit tests.
    static std::vector<int> BucketShedOrder(const GameState& s);
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "NOT ASSESSED. A winless-turn proof must bound the reach of the storage batteries (every counter bursts on one tap), Lotus Bloom's three on-demand mana, Gemstone Mine / depletion lands, Seething Song / Irencrag Feat floats and Exploration / Burgeoning extra land drops against Emrakul (15, extra turn), Crackle with Power (5X) and Fall of the Titans (X to two targets, surge after another spell)." }; }
    const char* Name() const override { return "StorageLands"; }
    // A MANA ABILITY OR RITUAL WITH NOTHING TO SPEND IT ON (MTG_SL_RITUAL_SPEND_PRUNE, DEFAULT ON; =0 disables) --
    // a SOUND dominance fold, not a heuristic (DecisionProvider::PrunesRitualWithoutSpend). See the definition.
    bool PrunesRitualWithoutSpend() const override;
    // A RITUAL THAT CAN NEVER BE CAST (MTG_SL_RITUAL_PHANTOM_PRUNE, DEFAULT ON) -- sound phantom fold.
    bool PrunesUnfundableRitual() const override;
    // HOLDING THE LAND DROP NEVER PAYS HERE (MTG_SL_NO_LAND_FOLD, DEFAULT ON) -- sound dominance fold; the idle pass
    // is still appended and scored (IdlePassMissing). See the definition.
    bool NoLandPlanDominated(const GameState& s) const override;
    // Fall of the Titans' target sets (USER 2026-11-29: "Realistically we always go face with it and can hit either
    // the other player (in 2HG) or an opponent creature otherwise."): the opponent first, plus the second head in 2HG
    // (the face alone is then dominated: the head is free damage to the shared team life), or, in a one-head game,
    // nothing or one opponent creature. A heuristic prune of the engine's complete set (DecisionProviders.cpp).
    void PruneXBurnTargetSets(const GameState& s, int caster, std::vector<std::pair<int, int>>& sets) const override;
    // Storage activation amount (USER 2026-12-04, VERBATIM): "Unspent storage mana: that is kind of weird and not how it
    // works in real games. You need to choose the amount and that should just be based on what you need to cast. In
    // this deck that is easy to do as part of one plan." So each activation removes exactly what the plan's casts need.
    StorageAmount StorageActivationAmount(const GameState&) const override { return StorageAmount::PlanExact; }
};

// The Worldfire keep order's result for one pool (the hand, plus the looked-at cards of a dig spell).
// Exposed for the unit tests (test_worldfire.cpp) -- the consumers above are its only engine readers.
struct WorldfireKeepRank
{
    struct Entry
    {
        int  hand_index  = -1;   // >= 0: a hand card; -1: a looked-at card (look_index)
        int  look_index  = -1;
        int  key         = 0;    // keep value: HIGHER keeps; the shed order is ascending key
        bool quota       = false;// fills a bucket quota (else overflow / BACKUP / DEAD)
        const char* bucket = "";
        // What the card IS (Preordain's aggressive mode reads it): Worldfire, a finisher (Rift Bolt / Halberdier),
        // a library tutor, a dig spell (Brainstorm / Ponder / Preordain / Overmaster).
        bool is_worldfire = false, is_finisher = false, is_tutor = false, is_dig = false;
        int  need_by = 99;       // a quota card: the turn offset by which the plan needs it in hand (the deadline order)
    };
    std::vector<Entry> entries;   // hand cards (non-staged) in hand order, then looked cards in look order
    int  t_star  = -1;            // the projected go-off turn OFFSET (0 = this turn); -1 = "far" (nothing by now+4)
    bool combo_filled = false, finisher_filled = false;
    // GENUINELY missing: neither the card (held, pending) nor a tutor in hand for it.
    bool combo_missing = false, finisher_missing = false;
    int  dig_quota = 0;
    static WorldfireKeepRank Of(const GameState& s, int controller, const std::vector<Card>* looked, bool turn_over);
};

// MAZE'S END (onboarding 2026-11-17, docs/design/analysis-Maze's End.md). DERIVES FROM DeckProvider (the
// archetype-neutral default). Routed at the TOP of the chain by its own signature (DetectDecisionProvider's
// `mazes_end`: Maze's End's distinct-names alternate win, Guild Summit's tap-Gates draw, Gates Ablaze's
// per-Gate X -- params no other card carries), so a later card's archetype-neutral param cannot capture it.
//
// Hooks held (everything else inherits DeckProvider byte-for-byte):
//   * Certificate -- NotAssessed (see the body).
//   * TutorCandidates -- the LAND tutors (Sylvan Scrying, Archdruid's Charm) see EVERY distinct legal name
//     (the tutor axis has no width; its old 64 was a coverage bound against the base 6's shuffle-order
//     cut), ORDERED: Maze's End first while we hold
//     none, then Gate names we do not control yet, then everything else, Gates we already control last.
//     Ordering only -- nothing is dropped.
//   * TapTutorPutCandidates -- Maze's End's fetch: when the activation WINS whatever it finds (ten distinct
//     Gate names already, or nine and the find is a new name), every winning target and the fail-to-find
//     reach the same terminal state, so the menu collapses to ONE winning target (a sound identity fold).
//     Otherwise new names first, duplicates last, every name kept, the fail-to-find kept.
//   * HasExtraLethalModel / ProjectsAlternateWin -- the projection sees a Maze's End activation that wins.
//   * NeverCast -- Gates Ablaze is outcome-inert in a goldfish (no creature of ours, the passive opponent's
//     never fight); dominated by not casting. Human play still offers it.
class MazesEndProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented, "ProvenWinlessThisTurn is overridden below (P7d: a bound on the distinct Gate names reachable this turn; gives up with Guild Summit's draws)" }; }
    // P7d: the winless certificate (MTG_MAZE_WINLESS_CERT); MazeWinlessBound is its census-visible verdict.
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;
    static int MazeWinlessBound(const GameState& s);
    const char* Name() const override { return "MazesEnd"; }
    // The USER-reviewed complete cast order, MTG_MAZES_END_FULL_ORDER; ReviewedCastOrders.cpp.
    bool LandEntrySpotsRule(const GameState& s) const override;
    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    bool CastOrderTotalByName() const override;
    bool OrderOpaqueCastsByRank() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    std::vector<std::string> TutorCandidates(const GameState& s, int controller, const CardParams& pp) const override;
    bool TapTutorPutCandidates(const GameState& s, const CardDefinition& source,
                               std::vector<std::string>& names) const override;
    bool HasExtraLethalModel() const override { return true; }
    int  ExtraLethalDamage(const GameState&, const std::vector<const CardDefinition*>&) const override { return 0; }
    bool ProjectsAlternateWin(const GameState& s, const std::vector<const CardDefinition*>& casting) const override;
    bool NeverCast(const CardDefinition& def) const override;
    bool OffersModalExileArtEnch(const GameState& s, const CardDefinition& def) const override;
    // I2: the land-entry colour menu restricted to colours the list can spend (sound), and the shock
    // land's (The Black Gate's) life declined under an Amulet of Vigor (sound dominance).
    std::vector<int> LandEntryPinCandidates(const GameState& s, int controller,
                                            const CardDefinition& def) const override;
    bool LandEntersUntapped(const GameState& s, const CardDefinition& def, bool heuristic) const override;
    // I3b: Manabond "yes" with no land in hand only discards the hand -- dominated by "no" in this list (sound
    // deck-scoped dominance, ledger decision 28): no card here reads the graveyard, rewards a discard or an
    // empty hand, and the cleanup discard is ours to choose, so a superset hand is never worse. PREMISE: re-check
    // if the list gains a madness / threshold / delirium / hellbent / "cards in hand" card.
    bool CrossingDumpWithoutLandDominated(const GameState&, int) const override { return true; }
    // P5b fold 2 (MTG_FOLD_LAND_ORDER): which of this list's lands commute on entry (see the definition).
    int LandEntryOrderClass(const GameState& s, int controller, const CardDefinition& def) const override;
    // I3b: Maze's End's win needs the activation; the projection must not label a plan that does not activate.
    bool AlternateWinNeedsAction() const override { return true; }
    // P1: ProjectsAlternateWin reads the board only (`casting` is ignored -- see its body), so the walks ask it
    // once per call (a pure per-node fix; byte-identical).
    bool AlternateWinProjectionIgnoresCasting() const override { return true; }
    // P1b: alternate-win progress (Gate names) in the no-win leaf, and a new-name fetch scored in the plan walk.
    long long NoWinLeafProgress(const GameState& s) const override;
    int TapTutorPutEval(const GameState& s, const CardDefinition& source, const std::string& target) const override;
    // F6: mana-source tap order -- Baldur's Gate (live fed mode) and an untapped Maze's End pay LAST (see the definition).
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;
    // Maze's End hold-up (MTG_MAZE_HOLD_UP, heurarm MAZE_HOLD_UP; DEFAULT ON since 2026-11-25, a payment PREFERENCE):
    // the costs of the hand's spells, cheapest first. See DecisionProvider::PaymentHoldUp.
    std::vector<ManaCost> PaymentHoldUp(const GameState& s, int controller) const override;
    // I4: the Gate tap ORDER (Guild Summit, Heap Gate's cost): pure-mana Gates first, Baldur's Gate next, a Gate
    // with a live non-mana {T} ability last; ManaSourceRank inside each tier (ledger decisions 10 / 30).
    void EtbTapSubtypeOrder(const GameState& s, int controller, std::vector<int>& idx) const override;
    // I4: the trailing-pass order -- Talon Gates' from-hand put runs FIRST (before Maze's End's activation,
    // the win check): a sound order, the put only adds resources (ledger decision 31).
    int ActivationOrderRankForAction(const GameState& s, const CardDefinition& d, const Action& a) const override;
    // P1d (USER B1): Guild Summit's count menu pruned to {rest-of-line, 0, all}; the rest-of-line count is the
    // unpinned cast, resolved by EtbTapSubtypeDrawDefault (also the beyond-horizon default). MTG_MAZE_SUMMIT_COUNT.
    std::vector<int> EtbChoiceCandidates(const GameState& s, int controller, const CardDefinition& def) const override;
    int EtbTapSubtypeDrawDefault(const GameState& s, int controller, const CardDefinition& def, int avail) const override;
    // USER 2026-11-22 (MTG_MAZE_SUMMIT_PAY_FIRST, default OFF until measured): pay the rest of the line, tap every Gate
    // that payment does not use; the menu becomes {all unneeded, none}.
    int EtbTapSubtypePayFirst(const GameState& s, int controller, const CardDefinition& def,
                              std::vector<int>& elig) const override;
    // P1d item 5 (USER A4): MTG_MAZE_ACTIVATE_FIRST (DEFAULT OFF) -- with no land left to play, a plan activating
    // Maze's End is tried first (a move-order tier; ORDER only).
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                            const std::vector<int>& sel, bool projected_lethal) const override;
    // P1d item 6 (USER A3, 2026-11-17: "Okay, I suppose 1 seems okay, but we can play with it more as needed."):
    // the greedy subset walk is CHARGED one unit per visit (W = 1; P1b's census sweep: d5 b10 8.3 s vs 12.8 s at
    // W = 0, win turn 6.600 vs 6.633; d3 b10 22.0 s vs 30.5 s, 6.550 vs 6.417). Levers kept: MTG_SOLVE_CHARGE_W
    // (=0 uncharged) and the heurarm slot MTG_SOLVE_CHARGE (false = the uncharged A/B control).
    int SolveChargeWeightOptIn() const override { return 1; }
    // P5 (USER 2026-11-18): Gateway Plaza is not played / put / fetched when its {1} cannot be paid on entry
    // (MTG_MAZE_PLAZA_PAY); Manabond's "no" is withheld for an all-land hand (MTG_MAZE_MANABOND_ALL_LANDS); Heap
    // Gate's Treasure only where its mana would otherwise go unused (MTG_MAZE_HEAP_TREASURE).
    bool LandPlayOffered(const GameState& s, int controller, const CardDefinition& def) const override;
    bool CrossingDumpAllLandsDominatesNo(const GameState& s, int controller) const override;
    bool PlanListFilterLive(const GameState& s) const override;
    bool MazeHeapFilterLive(const GameState& s) const;   // Heap Gate's half of the plan-list filter (P5)
    void PlanListAdmit(const GameState& s, const std::vector<PlanView>& plans, std::vector<char>& admit) const override;
    // P6 (USER 2026-11-18, ruling 6): the off-main Maze's End activation in response to Manabond / Burgeoning is
    // always taken and redeployed (the premises are at the definition).
    bool OffMainMazeRedeployForced(const GameState& s, int controller) const override;
    // P5d-6 (USER Q2): Manabond's yes/no under the discard-value rule (premises at the definition).
    int CrossingDumpYesOrder(const GameState& s, int controller, int lands_put) const override;
    // P7 (performance): the CAST / LAND DOMINANCE FOLD's premises (MTG_MAZE_CAST_DOMINANCE, MTG_MAZE_LAND_DOMINANCE).
    bool CastDominanceLive(const GameState& s) const override;
    int  CastDominanceClass(const GameState& s, const CardDefinition& d) const override;
    // P7 x P6: keep a plan whose unspent mana could pay an off-main Maze's End activation (premise at the definition).
    int  CastDominanceKeep(const GameState& s, const PlanView& v) const override;
    // P5d (USER 2026-11-18): the playout's fetch-then-replay turn -- one land drop held for Maze's End's replay, Maze's
    // End replayed first, and a fetch that leaves a drop for the replay ordered first among equal plans (premises at
    // TapTutorPutEval).
    int GreedyLandDropsHeld(const GameState& s, int controller, const std::vector<Action>* plan) const override;
    int GreedyLandFirst(const GameState& s, int controller) const override;
    int LandPlanTieKey(const GameState& s, const std::vector<Action>& acts, bool plays_land,
                       bool provider_hold) const override;
};

// SHADOWBORN APOSTLE (mono-B Apostle / ripple / Demon fetch; onboarding 2026-11-03,
// docs/design/analysis-Shadowborn Apostle.md). DERIVES FROM DeckProvider -- the archetype-neutral
// default -- NOT from a provider the list would trip by accident: Demonic Tutor's / Diabolic
// Intent's / Profane Tutor's tutor_to_hand alone set `anti` (AntiLifegainProvider, width 2), and
// later params of this onboarding would set others (a creature-sac outlet -> goblin, devotion
// tokens -> minotaur). Routed at the TOP of the chain (see DetectDecisionProvider's `shadowborn`).
//
// Hooks held (everything else inherits DeckProvider byte-for-byte):
//   * Certificate -- NotAssessed (see the body for what a sound one must model).
class ShadowbornProvider : public DeckProvider
{
public:
    bool SearchEarlySacLandPolicy(const GameState& s, const std::vector<Action>& acts) const override;
    bool ComboCardValue(const GameState& s, const CardDefinition& def,
                        int dmg_unit, int& out) const override;
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Damage is combat-only (Apostles 1/1; Demons: Reaper 6/6 flier, Abhorrent "
               "Overlord 6/6 flier + devotion-many 1/1 flying Harpies, Sire 6/4, Jetmir's team pump up "
               "to double strike), but Demons arrive mid-turn UNCAST through the Apostles' {B}, "
               "sacrifice-six activation, and Thrumming Stone's ripple casts Apostles free off a known "
               "library. A sound winless-this-turn bound must count the Apostles reachable through "
               "ripple (top-four reveals of a clairvoyant library, chained), every {B}+six-Apostle "
               "activation the turn's mana (Dark Ritual, Culling the Weak, Lake of the Dead, Lotus "
               "Bloom) can fund, and re-evaluate Jetmir's 3/6/9 thresholds after each." }; }
    const char* Name() const override { return "ShadowbornApostle"; }
    // RIPPLE TAKE (Shadowborn INT-3; USER-approved 2026-11-03 as a BUDGET-STAGED admission): a revealed
    // Shadowborn Apostle is cast; DECLINING one is PRUNED at every budget (USER 2026-11-03, INT-5: "We should
    // heuristically prune the decline of Apostles. I can't see an advantage."; the late wave no longer
    // admits it). The near-dominance argument (not a strict proof): an extra Apostle on the battlefield is a superset
    // resource -- sacrifice fodder (the six, Diabolic Intent, Culling the Weak), devotion for Abhorrent
    // Overlord, Jetmir's count, a spare Reaper target -- its own ripple trigger is optional (the reveal
    // budget), and under the stable shuffle the take-world library is the decline-world library minus one
    // Apostle with every other card's relative order kept. The rare exceptions: one card ahead of the
    // decline world once its bottom slot is reached (a cleanup discard, decking) and which COPY a later
    // keyed shuffle places where. Scope: a creature spell of a name with a "sacrifice N named ~" ability
    // and no other text the engine models on entry -- read off the card data, never the name.
    bool FreeCastTakeDominated(const GameState& s, int controller, const CardDefinition& hit) const override;
    // THE DECK'S CAST ORDER, one rank (PROVISIONAL -- cast order is the USER's call, surfaced in the
    // ledger): a ripple GRANTER (Thrumming Stone) is cast before every other spell of the same plan, so
    // each later cast in the plan has its ripple (an Apostle cast before the Stone resolves reveals
    // nothing). Weakly dominant given payability -- every ripple is optional (the reveal budget can be 0)
    // -- and when the Stone needs a ritual's mana first, the payable-order fallback (MTG_PAYABLE_ORDER)
    // re-sequences the plan. Every other card keeps the generic rank.
    int CastOrderRank(const GameState& s, const CardDefinition& def) const override;

    // ---- THE USER'S CAST ORDER AND MAIN-1 RULE (USER 2026-11-04; docs/design/shadowborn-main-phase-and-cast-
    // order-draft.md) -----------------------------------------------------------------------------------------
    // CAST ORDER (MTG_SB_CAST_ORDER). The USER: "It should be land -> Dark Ritual -> other spells." / "So it should
    // be Dark Ritual, <shadowborn sacrifice for culling if needed>, Culling, Thrumming stone..." / "If needed here
    // is pretty much just so that you can cast culling when no shadowborn is out. If you have a good sacrifice
    // already you can just use it and cast the apostle later." / (the Demons) Overlord last for devotion. Ranks,
    // read off CARD DATA (roles, never names):
    //   1 a plain ritual (Dark Ritual)            2 a creature-sacrifice ritual (Culling the Weak)
    //   3 the ripple granter (Thrumming Stone)   4 the sac-named creature (Shadowborn Apostle)
    //   5 a Demon with no other role (Reaper)    6 the hand-discarder (Sire of Insanity)
    //   7 the devotion-token maker (Overlord)    8 the count anthem (Jetmir, uncastable here)
    //   9 a tutor with no sacrifice (Demonic Tutor) 10 a creature-sacrificing tutor (Diabolic Intent)
    //  11 a suspend tutor (Profane Tutor)        12 a suspend mana artifact (Lotus Bloom)
    // Total by name (CastOrderTotalByName) for anything the table does not place. ArrangeCastOrder moves the
    // hand victim of a creature-sacrifice spell (Culling's same-plan Apostle, Action::trick_hand_target) to just
    // BEFORE that spell, so "Ritual, Apostle, Culling (eating it), Stone, Apostles" is the realised line, not
    // "Ritual, Stone, Apostle, Culling" (the generic dependency pass moves the spell after its victim instead).
    // The victim itself is unchanged (SacCostVictimVariant: a Harpy / Apostle on the battlefield, else a hand
    // Apostle -- the one-variant prune already never offers the hand victim when the board has one).
    // ACTIVATION ORDER within one main (USER: "Overlord should go before any activations Shadowborn activations
    // when it is cast." / "if we activate for Overlord and Jetmir they should remain in that order." / "in main
    // 2 we should still allow Overlord -> Jetmir." / 2026-11-05: "Overlord in Main-2 i worse in the case where we
    // drop Jetmir in Main-1."): once Jetmir has arrived THIS TURN (earlier in this main, or in main 1), neither an
    // Overlord fetch (SacNamedTimingFilter) nor an Overlord hard cast (CollectedActionAllowed) is offered; the
    // Overlord line is Overlord -> Jetmir inside one main.
    // RITUAL AFTER THE STONE IF MANA ALLOWS (MTG_SB_RITUAL_AFTER_STONE; USER 2026-11-11: "my recommendation would
    // be to cast it after if mana allows and before if not." / "there is no extra search for clairvoyance to
    // abuse. It has exactly one choice."). In a line casting both Dark Ritual and Thrumming Stone, ArrangeCastOrder
    // moves the Ritual(s) to just after the Stone -- the latest one first, one at a time -- while the exact
    // sequential walk (TurnSolver::OrderPaysSequentially) pays the moved order; otherwise Ritual keeps its rank-1
    // slot before the Stone. The walk resolves a ritual off its CARD (ApplyRitualFloat), never the ripple chain
    // credit an action carries (ripple_chain_float), so no mana from ripple-revealed cards -- hidden information --
    // enters the judgement. Deterministic: ONE arrangement per line; no plan is added or removed.
    bool CastOrderTotalByName() const override;
    // RITUAL WITHOUT A PAYOFF (MTG_SB_RITUAL_PAYOFF; USER 2026-11-05: "We might want to prune rituals with no payoff
    // like we have for other decks."): a plan subset that casts Dark Ritual / Culling the Weak and spends mana on
    // nothing else is dropped (DecisionProvider::PrunesRitualWithoutSpend). Searched and greedy play alike; the viewer
    // and the MTG_UNPRUNED audit arm keep it.
    bool PrunesRitualWithoutSpend() const override;
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // MAIN-1 RULE (MTG_SB_MAIN1_RULE). The USER: "What it really comes down to is that you don't need to do it main
    // 1 unless you are deploying Jetmir with current-turn attackers. If you aren't, then you do it main 2 instead."
    // / "(or I guess if Jetmir is already out)" / "Getting more Shadowborns to pump up his effect." / "Yes,
    // exactly, we need attackers as well." / "Land drop should happen main 1 unless we searched it up in main 2."
    // / scope: "With no search that is fine." A SOUND dominance fold (the proof is at Main1PlanAdmitted): a ROOT
    // main-1 plan beyond the land drop is admitted only on a JETMIR TURN -- an attack-ready creature of ours AND
    // (Jetmir on our battlefield, or the plan can still deploy him before combat). Every other plan's twin is the
    // same plan in main 2, after a land-only main 1.
    bool Main1PlanFoldLive(const GameState& s) const override;
    bool Main1PlanAdmitted(const GameState& s, const std::vector<Action>& actions,
                           const std::string& land_to_play) const override;

    // ---- INT-4: THE USER'S TUTOR AND DEMON RULES (USER 2026-11-03) -------------------------------------
    // AUTHORITY. The USER: "I recommend we make a heuristic for demon search and for tutoring. Demon search
    // is easy because you would go Abhorrent Overlord and Jetmir only, preferably in that order";
    // "Tutoring is also straightforward. You need 1 Thrumming stone, 6 mana and a shadowborn apostle. We
    // should get things in that order for the most part"; "We need to actually prune a bunch. Lake and
    // Culling are bad in multiples, whereas ritual is good"; and, on the late-wave alternative, "I would
    // remove the others outright". So these are RESTRICTIONS of the candidate lists (a USER override of
    // the completeness rule for these two lists only -- not a budget wave): a name left out is not
    // offered at any budget, --budget-ms 0 included. Everything that IS offered stays searched (the
    // engine branches every returned candidate; the order only sets the front / playout default).
    // Roles are read off CARD DATA, never names. Human play under MTG_UNPRUNED (the viewer) and the
    // UnprunedGate::Tutor audit arm get the generic lists.
    //
    // DEMON (SacNamedPutTargets; also the unpinned resolution through TutorCandidates for the same params):
    //   1. the devotion-token Demon (etb_tokens_per_devotion_color: Abhorrent Overlord),
    //   2. the count-anthem Demon (creature_count_anthem_tiers: Jetmir).
    //   Nothing else: no other Demon, no fail-to-find, and NO FALLBACK -- with neither in the library the
    //   activation is not offered at all. The USER: "sacrificing none may just be better or the same in
    //   goldfishing", "Because sacrificing 6 to get a 6/6 doesn't actually add power and their abilities
    //   aren't useful" (goldfish: six 1/1 Apostles already make 6 power and can attack now while the Demon
    //   arrives sick; Reaper from the Abyss's end-step destroy can only hit our own creatures, Sire of
    //   Insanity discards our hand).
    //   The {B} per activation (USER: "make sure you have enough black this or next turn if you want both")
    //   is the search's call -- no rule here.
    //
    // TUTOR (TutorCandidates, tutor_to_hand: Demonic Tutor, Diabolic Intent, Profane Tutor -- the cast,
    // the ripple free cast and Profane Tutor's upkeep pin all read this one list). The USER's table
    // (INT-4, amended INT-5, USER 2026-11-03: "Once thrumming stone is out we only need 3 or 4 mana maximum",
    // "the likely maximum you might want to play is 2 apostles + 2 activations ... that mana is less
    // important than having an apostle in hand", "Having a second apostle followed by extra mana is also
    // worth it if there is nothing else to get", "The extra Apostle is actually probably better than the
    // seventh mana, so we would put them both at 3 and combine 4 and 6", "We shouldn't search Lotus bloom").
    // Two orders, switched by a ripple granter ON OUR BATTLEFIELD (one in hand does not switch it):
    //
    //   | tier | no granter on our battlefield               | a granter on our battlefield                |
    //   |------|---------------------------------------------|---------------------------------------------|
    //   | 1    | the granter, if none on bf or in hand       | the Apostle, if none in hand                |
    //   | 2    | MANA, while SHORT of kManaGoal (6)          | MANA, while SHORT of kManaGoalRipple (3)    |
    //   | 3    | the Apostle (first or second: one tier)     | the Apostle, if one is in hand ("second")   |
    //   | 4    | EXTRA MANA (the mana tier when not short)   | EXTRA MANA (the 4th mana and beyond)        |
    //
    //   * the granter = grants_ripple (Thrumming Stone; a second is legend-rule dead); the Apostle = the
    //     sac-named creature (sac_named_count: Shadowborn Apostle); SHORT (INT-8, USER 2026-11-03: "look at when we
    //     can hit 6 mana instead"; PROVISIONAL reading) = the EARLIEST TURN TO THE BAR (ShadowbornEarliestTurnToBar)
    //     is later than next turn. (INT-4/5: "reachable this or next turn" < the bar.)
    //     The bar of 3 is the USER's final call: "Let's change 2 in the Stone on Battlefield case to be 3 mana.
    //     4 is the most we need, but not as crucial as having the second apostle."
    //   * MANA = the same names in tier 2 or tier 4 (never both). INT-8: ranked by the earliest turn to the bar WITH
    //     the candidate in hand, soonest first; the order below breaks ties (and Culling counts only with (i)).
    //     Order (USER 2026-11-03): a first; then c > b,
    //     EXCEPT b > c when BOTH (i) an EXPENDABLE sacrifice target is out or castable from hand this turn --
    //     after reserving one Apostle in hand for the granter (when one is on our battlefield or in hand;
    //     none in hand -> nothing is expendable) and ONE creature for a creature-sacrificing tutor in hand
    //     (Diabolic Intent) only while the granter is missing (none on our battlefield or in hand: that
    //     tutor fetches it) -- AND (ii) Culling's extra net mana reaches the tier's bar a turn earlier than
    //     the plain ritual's (this turn's reachable mana, then next turn's) -- "otherwise Dark Ritual which
    //     has no drawbacks". The names:
    //       a. a land that enters by sacrificing a land of a subtype (etb_replace_sacrifice_land_subtype:
    //          Lake of the Dead) -- only when NO copy of it is in hand or on our battlefield AND we control
    //          >= 2 lands of that subtype (one fed to its entry, one to its sacrifice-for-mana);
    //       b. a ritual with a creature-sacrifice additional cost (ritual_floating_mana +
    //          sac_additional_creature: Culling the Weak) -- only when NO copy is in hand AND we have spare
    //          Apostles (copies on our battlefield + in hand beyond the next activation's sac_named_count);
    //       c. a plain ritual (ritual_floating_mana, no additional cost: Dark Ritual) -- ALWAYS (good in
    //          multiples).
    //   * a suspended mana artifact (Lotus Bloom) is NEVER offered (too slow off a tutor).
    //   Everything else (Demons, other tutors, basic lands, Blood Crypt, a second Stone, a Lake / Culling
    //   already held) is not offered.
    //   FALLBACK (USER 2026-11-03: "There should always be a tutor fallback or we should not cast the spell
    //   at all. A swamp would be okay, so would Reaper or Sire which we don't search for"; "we prune it, not
    //   return a full list"; "Choose an order and return a small number of possibilities. Even better if
    //   that number is 1 and it should be when we don't find much useful"): when every tier above is empty,
    //   exactly ONE candidate -- the first in the library of (order PROVISIONAL): a BASIC land producing a
    //   colour of the sac-named creature's cost (a Swamp), then a creature of the activation's searched
    //   subtype that the activation does NOT fetch (not the devotion-token / count-anthem Demon) and does
    //   not discard our hand (Reaper from the Abyss), then such a creature that does (Sire of Insanity).
    //   None of those -> the list is EMPTY and the tutor is NOT CAST (TutorNeedsCandidate), from hand or
    //   for free off a ripple reveal.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller,
                                             const CardParams& pp) const override;
    bool SacNamedPutTargets(const GameState& s, int controller, const CardParams& pp,
                            std::vector<std::string>& out) const override;
    bool TutorNeedsCandidate(const GameState& s, int controller, const CardParams& pp) const override;

    // ---- INT-7: THE USER'S OVERLORD UPKEEP-SACRIFICE ORDER (USER 2026-11-03) ---------------------------
    // AUTHORITY. The USER: "Abhorrent Overlord can just sacrifice the first Harpy"; "The Overlord and Sire
    // attack for 5 and 6. They hit hard enough to be worth keeping over a harpy."; and, on the rest: "I don't
    // think we should fully search that. Maybe choose a Shadowborn next and finally the Overlord?"; "This
    // seems better than wasting search time." So the victim is NEVER searched: exactly ONE, in this order --
    //   1. a HARPY: a token creature with no CardDefinition matching the trigger source's devotion-token
    //      spec (etb_tokens_per_devotion_color + etb_created_token_power / _toughness / _subtypes);
    //   2. else a SAC-NAMED creature (sac_named_count > 0: Shadowborn Apostle);
    //      within 1 and 2 the weakest copy (tapped first, then summoning-sick, then the first -- at the
    //      upkeep every copy is untapped and none is sick, so they are equivalent) -- USER CONFIRMED 2026-11-03
    //      ("The Apostle rule is also good.");
    //   3. else the trigger's own SOURCE (the Overlord itself) -- USER CONFIRMED 2026-11-03 ("Didn't I approve the
    //      Overlord sacrificing itself first after the small critters are gone already? I actually suggested that.
    //      ... Jetmir is the only one that could do less than Abhorrent and it has a great pump when you have more
    //      critters out and is impossible to hardcast.");
    //   4. the source gone before resolution (a second Overlord's trigger ate it) and neither 1 nor 2: the
    //      deck's one sacrifice order's tail (INT-9, USER CONFIRMED 2026-11-03) -- another Overlord, then Sire of
    //      Insanity, Reaper from the Abyss, Jetmir last; UpkeepSacFoldReps' front only if none of those is out.
    // Sire, Reaper, Jetmir, another Overlord are never offered while any of 1-3 exists. A USER-ordered
    // provider RESTRICTION (not a proof, not a budget wave): no other victim at any budget, --budget-ms 0
    // included. It SUPERSEDES the INT-5 victim fold (SpellEffects.h UpkeepSacFoldReps), which stays as the
    // engine's sound default for MTG_UNPRUNED (the audit arm) and every other deck. Roles off CARD DATA.
    // Human play keeps the full `sacrifice` board click (this pick is its default).
    bool UpkeepSacrificeVictim(const GameState& s, int controller, int source, int& pick) const override;
    bool UpkeepSacrificeVictimFixed(const GameState& s) const override;

    // ---- INT-9: A PRUNE FOR EVERY SEARCH EFFECT (USER 2026-11-03) -----------------------------------------
    // AUTHORITY. The USER: "I can't see any tricky-enough decisions with this deck to cause us real performance
    // issues. If there are, we likely just need some stricter pruning. In particular, we should have prunes for
    // every search effect in the deck and for obvious decisions like whether to cast free spells off Thumming
    // Stone." / "Diabolic Intent is the only one you may not want to cast because of the sacrifice." / on the free
    // Intent: "honestly I'm considering whether we should just never cast it. Sacrificing an extra spare creature
    // when we already have a search happening seems kind of poor." / on the Demon timing: "if you have Jetmir in
    // the library and are looking for a creature on the turn the shadowborn army can attack it is the only option
    // to consider. The Overlord is solid, but only as a backup or when you are able to drop it while the
    // Shadowborns are summoning sick. Sacrificing creatures that can attack is too costly compared to the powerful
    // pump from Jetmir." / "sacrifice to search for Abhorrent Overlord on a turn where the Shadowborns can attack
    // should happen second main". USER-ordered RESTRICTIONS (one answer, never searched, every budget incl.
    // --budget-ms 0); the global MTG_UNPRUNED audit arm and human play keep the engine's searched menus. Roles off
    // CARD DATA.
    //
    //   | site                                   | the one answer                                              |
    //   |----------------------------------------|-------------------------------------------------------------|
    //   | Apostle activation: the six bodies     | the WEAKEST six at activation (kSacNamedWeakestCode)        |
    //   | Apostle activation: Demon x phase      | ATTACK TURN (an Apostle we control did not enter this turn):|
    //   |   (USER CONFIRMED 2026-11-03)          |  Jetmir ONLY, main 1 only, when fetching it raises THIS     |
    //   |                                        |  turn's attack over not activating (lethal first); else the |
    //   |                                        |  devotion-token Demon (Overlord), main 2 only. SICK TURN:   |
    //   |                                        |  the INT-4 list (Overlord, then Jetmir), main 1 only (USER) |
    //   |                                        |  A CHAIN CAN STILL ADD BODIES (fewer than six on the board, |
    //   |                                        |  or an Apostle in hand): Jetmir stays offered in main 1     |
    //   | ripple reveal (every trigger; USER      | reveal -- the engine offers it ("may"); MTG_UNPRUNED and   |
    //   |   CONFIRMED: "Always revealing is      |   the viewer keep the choice                                |
    //   |   probably okay")                      |                                                             |
    //   | ripple take: Apostle, plain ritual,    | TAKE                                                        |
    //   |   granter, tutor without a sac cost    |                                                             |
    //   | ripple take: a creature-sacrificing    | DECLINE (MTG_SHADOWBORN_FREE_INTENT_TAKE=1: take iff an     |
    //   |   spell (Diabolic Intent)              |   expendable victim + a non-fallback tutor pick)            |
    //   | a free tutor's pick                    | the FRONT of the USER table at its resolution               |
    //   | "sacrifice a creature" additional cost | THE DECK'S ONE SACRIFICE ORDER (USER CONFIRMED): a Harpy     |
    //   |   (Intent / Culling, hard or free) and |   token > the weakest Apostle > Abhorrent Overlord > Sire   |
    //   |   the Overlord upkeep's step 4         |   > Reaper > Jetmir (kept longest)                          |
    //   | a one-activation verified kill         | the frame's only plan (SacNamedKillShortCircuit)            |
    bool SacNamedBodiesFixed(const GameState& s) const override;
    void SacNamedTimingFilter(const GameState& s, int controller, const CardParams& pp, bool pre_combat,
                              std::vector<std::string>& targets) const override;
    bool SacNamedKillShortCircuit() const override;
    bool UseLethalShortCircuit() const override;
    bool SacCostVictimFixed(const GameState& s) const override;
    int  SacCostVictimLive(const GameState& s, int controller) const override;
    void SacCostVictimVariant(const GameState& s, int controller, int& bf_number, std::string& hand_name) const override;
    int SacCostFallbackVictim(const GameState& s, int controller,
                              const CardDefinition& spell) const override;
    bool SacCostFallbackPlans(const GameState& s) const override;
    bool SacCostFallbackPlanAdmitted(const GameState& s, const std::vector<Action>& actions,
                                     const std::string& land_to_play) const override;
    bool RippleFixed(const GameState& s) const override;
    int  RippleFreeCastAnswer(const GameState& s, int controller, const CardDefinition& hit) const override;
    // P1 (rc8 root cause; USER CONFIRMED 2026-11-03: "That makes sense. We don't have a good reason to hold lands."): the no-land pass
    // is dropped while a land playable WITHOUT a cost is in hand (Swamp, Blood Crypt -- not Lake of the Dead, whose
    // entry costs a Swamp). Sound for this deck: no landfall, no bounce lands, nothing counts lands in hand, and a
    // held land only adds a cleanup discard. ~22 such passes per 200 held-out games at d3 b10, ~0.7 turns each.
    // ONLY the no-land plans go -- every land PLAY stays (USER: "(beyond the Lake of the Dead case you mentioned. That
    // is held for the burst turn)"): with a Swamp and a Lake in hand, the Swamp plan (holding the Lake) and the Lake
    // plan are both offered (test_shadowborn_int9.cpp "Swamp + Lake in hand").
    bool NoLandPlanDominated(const GameState& s) const override;
    static constexpr int kManaGoal       = 6;   // no granter out: the Stone's 5 + an Apostle's 1
    static constexpr int kManaGoalRipple = 3;   // a granter out (USER: "change 2 ... to be 3 mana"; 4 is the most needed)
    // "Reachable this or next turn" -- the most mana one of our next two turns can make, read off the
    // board + hand (documented approximation, no search): every land we control (1 each; they all untap
    // next turn) + one land drop per remaining turn of the two (lands_played_this_turn == 0 ? 2 : 1),
    // capped by the mana-making lands in hand (a land that enters by sacrificing another counts 0) +
    // a Lake crack's surplus (sac_for_mana_amount - 1) when a Lake is out with another land of its victim
    // subtype + every non-land sacrifice-for-mana permanent on the battlefield (Lotus Bloom, one-shot) +
    // a suspended one arriving by next upkeep (arrive_turn <= TurnSeq() + 1) + each ritual in hand's NET gain (floating - mana value;
    // a creature-sacrifice ritual only when a creature is on the battlefield or in hand).
    // this_turn_only: the mana THIS turn can still make -- untapped lands, this turn's drop (if unused), the
    // floating pool, the same Lake / Bloom / ritual terms, no suspend arrival (the Culling ordering rule).
    // board_only: the hand terms are left out (no hand lands, no rituals) -- the board's own share, which
    // the INT-6 discard buckets add the KEPT hand cards to.
    static int ShadowbornReachableMana(const GameState& s, int controller, bool this_turn_only = false,
                                       bool board_only = false);

    // ---- INT-8: EARLIEST TURN TO THE BAR (USER 2026-11-03) ------------------------------------------------
    // AUTHORITY. The USER: "my recommendation is to look at when we can hit 6 mana instead. If that is soon, then
    // cards that cannot get online soon enough are removed from the equation. This means that if you had Lake of
    // the Dead, 2 swamps in hand and nothing on the field, you would have enough to go off in 3 turns. So, Lake
    // of the Dead would be kept as long as we didn't have a faster route. If we had 2 swamps and 2 dark ritual,
    // though, the lake would be an easy pitch." / "So essentially you look at each card in terms of when it can
    // be deployed. Same deal with Lotus Bloom."
    //
    // DEFINITION (a provider ESTIMATE off board + hand, never the library; no search). The EARLIEST turn t
    // (0 = this turn, 1 = next, ...; at most kManaRouteHorizon, else kManaRouteNever) at which the mana ONE turn
    // can make reaches `bar`, simulating one land drop per turn (this turn's only if unused; none this turn with
    // start_next_turn -- the cleanup-discard reading). Turn t's mana, maximised over which hand lands are dropped
    // by t (victim-subtype lands, other lands, Lakes; a Lake needs a victim-subtype land on the battlefield when it
    // enters and sacrifices it):
    //   * every land we control by t (this turn: only the untapped ones), 1 each; a Lake dropped ON turn t adds
    //     its own 1 (the sacrificed Swamp was tapped first, TAP-FIRST);
    //   * each Lake (this turn: untapped) cracked with a remaining victim-subtype land: + (sac_for_mana_amount - 1);
    //   * this turn's floating pool (t = 0 only);
    //   * every non-land sacrifice-for-mana permanent on our battlefield (Lotus Bloom) + a suspended one arriving
    //     by turn t (arrive_turn - TurnSeq()) + a suspend card IN HAND suspended at the first turn we can
    //     (this turn, or next with start_next_turn), arriving suspend_time_counters turns later;
    //   * each ritual in hand, its NET (ritual_floating_mana - mana value), once the turn has at least one mana; a
    //     creature-sacrifice ritual (Culling the Weak) only with fodder (`culling_fodder`: -1 = a creature on our
    //     battlefield or in hand).
    // THE ROUTE: the minimal set of hand mana cards with the same earliest turn -- from the full set, drop each card
    // (in the order: suspend mana, creature-sacrifice rituals, Lakes, non-victim lands, non-basic victim lands,
    // basic victim lands, plain rituals -- the least wanted first) whenever the earliest turn stays the same. A hand
    // mana card NOT on the route is "off the route": its earliest contribution is no sooner than what the rest
    // already reaches. With no route inside the horizon, every hand mana card is reported on it (nothing is
    // pitchable on this ground). `extra` adds one hypothetical card to the hand (the tutor tiers: the candidate's
    // earliest turn); it is reported as index hand.size().
    static constexpr int kManaRouteHorizon = 6;
    static constexpr int kManaRouteNever   = 99;
    struct ManaRoute
    {
        int turn = kManaRouteNever;   // earliest turn to the bar
        std::vector<int> route;       // hand indices (ascending) on the fastest route
        bool On(int i) const { return std::find(route.begin(), route.end(), i) != route.end(); }
    };
    static ManaRoute ShadowbornEarliestTurnToBar(const GameState& s, int controller, int bar,
                                                 bool start_next_turn = false, int culling_fodder = -1,
                                                 const CardDefinition* extra = nullptr, bool want_route = true);

    // ---- INT-6: THE USER'S CLEANUP-DISCARD BUCKETS (analyze-deck 5i; USER 2026-11-03) ------------------
    // AUTHORITY. The USER: "We should bucket as usual, 1 Thumming Stone (or tutor if missing) between hand and
    // battlefield, mana up to 6, 1-2 shadowborn. Tutors fill spots where something is missing including mana,
    // though we need to keep a space for Shadowborns to be sacrificed to Diabolic Intent and Culling. 1
    // Shadowborn at least should go before 6 slow mana. I don't want to see it keep Thumming Stone and 6
    // lands."; "Fast mana like Dark Ritual is pretty much always a keep. Same with culling and lake of the dead
    // in situations you mentioned. Naturally, we need to have fodder for the things that require it and at
    // least a couple of land between hand and battlefield."; "Maybe with stone out, you would want to keep all
    // Shadowborns and maybe even Reaper as a side threat to consider hardcasting."; with the Stone out "we only
    // need 3 or 4 mana maximum" (4 = "the most we need").
    //
    // The KEEP set is built quota-first, NET OF BOARD; the shed is the overflow's first card, else the last
    // card kept. Fill order (earlier = kept first):
    //
    //   | # | bucket          | keeps                                                                       |
    //   |---|-----------------|-----------------------------------------------------------------------------|
    //   | 1 | STONE           | 1 ripple granter (grants_ripple) between hand + battlefield; with none in   |
    //   |   |                 | either, 1 TUTOR holds the slot (Demonic > Intent w/ fodder > Profane > Intent)|
    //   | 2 | LANDS           | lands until 2 between hand + battlefield (a Lake -- a land entering by     |
    //   |   |                 | sacrificing a land -- does not count from hand; basics first)              |
    //   | 3 | APOSTLE #1      | 1 sac-named creature (Shadowborn Apostle); none in hand -> a tutor WITHOUT a  |
    //   |   |                 | creature-sacrifice cost fills it: Demonic > Profane, never Diabolic Intent   |
    //   |   |                 | (INT-8, USER 4a: "since the intent kills an Apostle")                       |
    //   | 4 | FAST MANA       | NOT capped by the quota: every plain ritual (Dark Ritual); the first Lake   |
    //   |   | + FODDER        | when fuelled (>= 2 lands of its subtype on our battlefield, no Lake there); |
    //   |   |                 | the first creature-sac ritual (Culling the Weak) when it has fodder. FODDER: |
    //   |   |                 | each kept creature-sac card (Culling, a kept Diabolic Intent) claims one of |
    //   |   |                 | our battlefield creatures, else keeps one more hand Apostle (never #1)      |
    //   | 5 | MANA to quota   | quota 6, or 4 with a granter ON OUR BATTLEFIELD; counted = the board's own   |
    //   |   |                 | (ShadowbornReachableMana board_only) + kept hand cards (land 1, ritual its   |
    //   |   |                 | net, Lake its crack surplus, tutor 1). Fills with lands, then a tutor.      |
    //   | 4-5 ROUTED (INT-8) | when the EARLIEST-TURN route to the quota exists (ShadowbornEarliestTurnToBar  |
    //   |   |                 | from next turn): steps 4-5 keep EXACTLY the route's hand mana cards (step 4  |
    //   |   |                 | its rituals / Lakes / Culling with fodder / suspend mana, step 5 its lands); |
    //   |   |                 | the quota is met by the route. An OFF-route mana card is overflow in its     |
    //   |   |                 | usual slot (USER: "2 swamps and 2 dark ritual ... the lake would be an easy  |
    //   |   |                 | pitch"); a Ritual is nearly always on it and an off-route one sheds last.    |
    //   |   |                 | No route inside the horizon: steps 4-5 as above, plus 4c -- a Lake fuelled  |
    //   |   |                 | only with HAND Swamps (bf + hand >= 2) is kept in step 5 as a land (+1).    |
    //   | 6 | APOSTLE #2      | no granter on bf: one more Apostle. A granter on bf: EVERY Apostle, then    |
    //   |   |                 | the first HARDCAST THREAT (a creature of the Apostle's searched subtype the  |
    //   |   |                 | activation does not fetch and that does not discard our hand: Reaper)       |
    //   | 7 | OVERFLOW (shed  | anything unclassified; a granter in hand while one is on bf; creatures      |
    //   |   | first, in this  | (Demons: colour-unreachable first, then hand-discarders, then higher mana   |
    //   |   | order)          | value); a second granter; slow mana (Lotus Bloom); Lake / Culling outside   |
    //   |   |                 | their conditions; surplus lands; extra tutors; extra Apostles; rituals      |
    //
    // After the overflow, the kept cards shed in REVERSE fill order. ONE index (5i rule 5) through
    // CleanupDiscardRankingWithOrder; re-asked after every shed (the fodder / Lake / quota conditions move as
    // the hand shrinks). MTG_SHADOWBORN_BUCKET_DISCARD (heurarm slot, DEFAULT ON; =0 -> DeckProvider's generic
    // max-MV ranking). MTG_SHADOWBORN_DISCARD_FAN=1 (TESTING ONLY, the 5i evidence run): the full shed order is
    // the candidate set, so the executor's searched pass trials every card and the trace grades the pick.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool CleanupDiscardShedStable() const override;
    static constexpr int kDiscardManaQuota       = 6;   // no granter on bf (the USER's "mana up to 6")
    static constexpr int kDiscardManaQuotaRipple = 4;   // a granter on bf ("3 or 4 mana maximum"; 4 = the most needed)
};

// Coin Flip: a zero-cost Efreet stack has arbitrarily many legal sizes. Keep
// the search on payoff milestones found from that card's deterministic flip tape.
class CoinFlipProvider : public DeckProvider
{
public:
    const char* Name() const override { return "CoinFlip"; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed, "Coin-flip combo search and deck-out bound not assessed." }; }
    std::vector<int> FreneticStackCounts(const GameState& s, const Permanent& source,
                                        int max_count) const override;
    std::vector<std::string> TutorCandidates(const GameState& s, int controller,
                                             const CardParams& pp) const override;
    int EnumGroupCap() const override;
    void TavernVictimCandidates(const GameState& s, const Permanent& source,
                                std::vector<int>& indices) const override;
    bool DrawXCopyOffered(const GameState& s, const CardDefinition& def, int hand_index,
                          bool target_opponent) const override;
    std::vector<int> DrawXCandidates(const GameState& s, const CardDefinition& def,
                                     bool target_opponent, int max_affordable) const override;
    // Cleanup discard (MTG_COIN_SMART_DISCARD, default ON since 2026-12-10): combo-aware keep buckets, see the .cpp.
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    bool HasCleanupDiscardPolicy(const GameState&) const override;
    std::vector<int> CleanupDiscardShedOrder(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CoinCleanupRanking(const GameState& s) const;
    // MTG_COIN_BUCKETS_V2 (DEFAULT ON, DiscardKeepLines.cpp): the repaired keep order, in place of CoinCleanupRanking.
    // MTG_COIN_BUCKET_BOTTOM (DEFAULT ON): it also chooses the bottoms before a keep table.
    bool ShipsBucketBottoming(const GameState&) const override;
    static bool BucketsV2On();
    static const std::vector<std::string>& BucketShedNames();        // first to go first; every mainboard card once
    static std::vector<int> BucketShedOrder(const GameState& s);     // hand indices, first to go first; staged omitted
    bool CleanupDiscardShedStable() const override;
    bool OfferDuplicateLegendCast(const GameState& s, int controller,
                                  const CardDefinition& def) const override;
    int YusriFlipCount(const GameState& s, const Permanent& source, int max_count) const override;
    std::vector<int> FieryStopCounts(const GameState& s, const Card& source,
                                    int max_count) const override;
    bool ShouldAttackWith(const GameState& s, const Permanent& attacker) const override;
    bool RestrictedSecondMainLive(const GameState& s) const override;
    bool MayOpenRestrictedSecondMain() const override { return true; }
    bool ComboCardValue(const GameState& s, const CardDefinition& def,
                        int dmg_unit, int& out) const override;
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                            const std::vector<int>& sel, bool projected_lethal) const override;
    // The Tavern + Efreet + Braingeyser go-off as one verified ComboRoute action (MTG_COIN_ROUTE).
    bool CoinRouteEnabled() const override;
};

class PiratesProvider : public DeckProvider
{
public:
    // STOP EMITTING THE BREAKPOINT CHAIN ARM on this deck (DecisionProvider::BpChainSlotOptIn).
    // The arm reserves a slot for the continuation that CONTINUES the chain; the fleet screen
    // found that case (`past_W`) is 0.29% of all chain applies across the whole suite, and the
    // rest land inside wave 0's own window or fall through to EMPTY.
    //
    // ADOPTED 2026-10-01 on held-out seeds, TWO cells, 800 games per arm per cell, arms
    // innermost with a null arm per cell: units 0.9751 at d3/b10 and 0.9666 at d5/b20, quality
    // 0 and -1 (BETTER) games of 800 in the two cells. ms 0.981 vs null 0.984, i.e. ms is a null here and only units are claimed.
    // Both cells had to hold -- the d3-only screen changed one deck's verdict when d5 ran
    // (mirrorwing flipped sign at exactly one quantum and is NOT adopted for that reason).
    // `MTG_BP_CHAIN_SLOT=1` restores the fleet default here, which is how the A/B control
    // survives adoption. Measurements: docs/design/snow-cost-2026-10-01.md 12.6 / 12.8.
    int BpChainSlotOptIn() const override { return 0; }
    CertStance Certificate() const override
    { return { CertState::NotAssessed,
               "NOT ASSESSED. Test: is combat the ONLY route to the opponent's life? It is NOT -- "
               "Forerunner of the Coalition drains 1 whenever another Pirate enters (including at "
               "INSTANT speed off an Aether Vial, and a chosen-Pirate Metallic Mimic / Adaptive "
               "Automaton), Lightning Bolt deals 3 to the face, and Malcolm (keyword) and Goblin "
               "Tomb Raider (with an artifact -- a Vial, a Treasure, a Mimic) have HASTE, so this "
               "turn's attackers are NOT exactly the CanAttackFull set at the start of the turn. A "
               "winless-this-turn proof must bound the drain count (Pirate entries reachable from "
               "hand + Vial + Treasures), the Bolt, and haste bodies before it can be sound. See "
               "SnowProvider/FungusProvider for the worked shape." }; }
    const char* Name() const override { return "Pirates"; }
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h): its Staunch Crewmate dig ranking (EtbDigCandidates name-dedup + ranking) is this deck's policy.
    bool ImplementsRequiredHeuristic(RequiredHeuristic h) const override
    { return h == RequiredHeuristic::EtbDigPick; }


    // Staunch Crewmate's dig ("look at the top four ... reveal an artifact or Pirate card"). Two
    // fixes to the searched pick's REACH, neither a ranking judgement (index 0 stays the base rule's
    // first legal match in look order, so the unsearched default is unchanged):
    //   * NAME-DEDUP. Two copies of one card are one choice -- the rest go to the bottom "in a random
    //     order", and taking copy A or copy B leaves the same NAMES in the same examined order -- but
    //     each copy used to occupy one of the axis's 3 slots. Pirates 5d sweep gi14: top four =
    //     Aether Vial, Aether Vial, Siren Stormtamer, Goblin Tomb Raider; the window held Vial, Vial,
    //     Stormtamer, so the second Tomb Raider (a hasty exact T4 kill) was unreachable at every budget
    //     (T5 invariant across b200..b20000).
    //   * WIDTH 4 = the dig's own look count, so every distinct legal name is scored (lossless).
    std::vector<int> EtbDigCandidates(const GameState&, int, const std::vector<Card>& examined,
                                      const std::vector<int>& legal) const override;
    int EtbDigSearchWidth() const override { return 4; }

    // CastOrderRank -- the USER's reviewed Pirates order (2026-09-27), MTG_PIRATES_CAST_ORDER
    // (ADOPTED default ON 2026-09-27 -- train 0 slower, held-out non-inferior at d0/d3/d5; =0 reverts). A FULL order,
    // param-keyed (no names):
    //   1  Metallic Mimic -- "Mimic should be before Buccaneer"; its counter hits every later Pirate.
    //   2  Malcolm -- "I would put malcolm after the mimic. The +1/+1 counter with haste is worth the
    //      cost" -- while the Buccaneer keeps a reveal without him ("malcolm, the eyes should also do
    //      the same things as Corsair Captain. We should give up on the extra clue if the Daring
    //      Buccaneer needs to reveal Malcolm."); else 5, right after the Buccaneer.
    //   3  Corsair Captain while the Buccaneer keeps a reveal once it (and an early Malcolm) have left
    //      hand -- "arguably it could even be best before Buccaneer if there is another pirate in
    //      hand"; else 5, still "before the rest as the treasure needs to be usable". Walked in rank
    //      order: with {Malcolm, Corsair, Buccaneer} Malcolm goes early and the Corsair waits.
    //   4  Daring Buccaneer while a reveal is available (12 when not).
    //   6  Forerunner of the Coalition -- drains only for Pirates entering after it.
    //   7  Staunch Crewmate -- "can go after all of those that care about the order".
    //   8  Adaptive Automaton, 9 Dire Fleet Captain, 10 Kitesail Larcenist, 11 Aether Vial,
    //   13 Goblin Tomb Raider (after the Vial so it enters hasty), 14 Siren Stormtamer / other bodies,
    //   20 Lightning Bolt. ("we should make a full order for the sake of it.")
    //  Which creature a Vial puts is NOT here -- every matching creature is its own searched
    //  ActivateVial action (proposal 2d had nothing to change).
    int CastOrderRank(const GameState&, const CardDefinition&) const override;

    // The authored BUCKET policy (two buckets -- MANA with a Vial sub-role, THREATS catch-all).
    // The generic fallback's tier B is DESCENDING MANA VALUE, which on this deck pitches the lords
    // (Corsair Captain, Adaptive Automaton -- the 3-drops) first and keeps Siren Stormtamer.
    // MTG_PIRATES_BUCKET_DISCARD=0 -> generic base (A/B hatch).
    std::vector<int> CleanupDiscardCandidates(
        const GameState&, const std::vector<std::string>*) const override;
};

// Eldrazi Displacer / Emiel flicker combo. An INFINITE-MANA deck, and the first one here whose
// enumeration is unbounded by construction rather than merely wide: blinking a Peregrine Drake
// ("untap up to five lands") refunds more mana than the outlet's activation costs, so "how many
// times" has no natural ceiling and neither does the mana the turn can spend.
//
// Measured, on the unnarrowed engine, one game at d3/b200: 1.38 BILLION odometer positions and 78
// SECONDS (Dragonstorm, the next-heaviest combo deck, is 553 units). MTG_ENUM_STATS pinned it on
// exactly two fan-outs, and this provider narrows exactly those two -- both in the one place the
// core invariant allows a narrowing to live:
//
//   * WHICH LAND a land Aura enchants -- one CastFromHand variant per legal land, so three auras in
//     hand over seven lands is 7^3 = 343 positions for a choice that is very nearly a no-op (the
//     bonus is the AURA's, in the aura's colour, and lands here neither die nor go untapped).
//   * WHICH CREATURE to blink and HOW MANY TIMES -- targets x counts, seen at 12 variants per
//     outlet and multiplying across outlets.
//
// Everything else is Generic, apart from the judgement hooks declared below (the go-off model, the
// cast order, the tutor ranking, the plan value and the USER's cleanup-discard buckets).
class EldraziFlickerProvider : public DeckProvider
{
public:
    CertStance Certificate() const override
    { return { CertState::Implemented, "ProvenWinlessThisTurn is overridden below" }; }
    const char* Name() const override { return "EldraziFlicker"; }

    std::vector<int> BlinkActivationCounts(const GameState& s, const Permanent& source,
                                           const Permanent& target,
                                           int max_affordable) const override;
    std::vector<HandGoOff> HandGoOffCandidates(const GameState& s, int controller) const override;
    std::vector<int> BlinkTargetCandidates(const GameState& s,
                                           const Permanent& source) const override;
    std::vector<int> LandAuraHostCandidates(const GameState& s, int controller) const override;
    std::vector<int> ManaSinkActivationCounts(const GameState& s, const Permanent& source,
                                              PermAbilityMode mode,
                                              int max_affordable) const override;

    // {C}-CONSERVATION TAP ORDER (MTG_EDF_C_CONSERVE, default ON). A {C} pip is the deck's scarcest
    // currency -- no coloured mana pays it (CR 107.4c) and the whole kill runs through {2}{C} blinks
    // and {1}{C} sinks -- but the generic scarcity-first ladder ranks a mono-{C} land (Shivan Gorge)
    // as LEAST flexible and therefore taps it FIRST for a plain generic pip. USER, seed 2 T4: the
    // Dimensional Infiltrator cast's {1} tapped the Gorge while a Conservatory sat untapped, both
    // {C} sources died, and neither the blink nor the exile could ever be activated again ("Can no
    // longer activate"). Once any {C}-pip battlefield ability exists, every {C}-capable source is
    // demoted to tap LAST: for a {C} pip the candidate set is all-demoted (no change), for anything
    // else the payer now spends the colours first. Inert until such an ability is on the board.
    int ManaSourceRank(const GameState& s, const CardDefinition& def) const override;

    // EMIEL'S {G/W} COUNTER: DECLINED (USER 2026-09-30: *"Emiel's counter, by the way, should almost
    // never be paid. That would explain some of my headaches with that deck."*; earlier, seed 11
    // 2026-09-09: *"realistically most of the time you shouldn't bother with that"*). Paying spends
    // one {G/W}-payable mana per creature entering -- out of the same pool the next {2}{C} blink or
    // a spell needs -- for a +1/+1 counter on a board whose bottleneck is mana, not power. A
    // one-option provider heuristic (decline). The blink combo's own payer scope is untouched: it
    // still pumps on the loop's last pass, which is the deck's counter kill.
    bool PaysOptionalEtbCounter(const GameState& s, int controller) const override
    {
        (void)s; (void)controller;
        return false;
    }

    // ...AND NEVER ON A FLICKER (USER 2026-10-21: *"not to use Emiel's come into play with a +1/+1
    // counter. At minimum anytime we flicker."*). A flickered creature is a new object (CR 400.7), so
    // the next blink wipes the counter the last one bought, and the {G/W} comes out of the bank the
    // loop runs on. Covers the searched pin and the blink loop's last-pass pump alike, which also
    // removes the pay variant of every flicker-only plan (the ETB-counter fold drops a variant whose
    // pin is never read). MTG_EDF_FLICKER_COUNTER=1 restores paying.
    bool PaysEtbCounterOnFlicker(const GameState& s, int controller) const override;
    // ...and not searched at all (USER 2026-10-21: *"I have never used the +1/+1 counter with this
    // deck ever"*, *"a very unusual case"*). The axis existed for two measured games (s71001 gi76,
    // s72001 gi124) that lost a turn under a bare decline; the user rules it out anyway.
    // MTG_EDF_SEARCH_ETB_COUNTER=1 restores the axis.
    bool SearchesOptionalEtbCounter(const GameState& s) const override;

    // The go-off recognizer: with the loop assembled and a SINK to cash the mana on (Shivan Gorge
    // damage, an {X} draw, or either of the two {T}-less Eldrazi sinks), the kill is arithmetic,
    // not search. ProjectsAlternateWin is the Infiltrator's half -- a DECK-OUT, which is a
    // different loss condition rather than more damage.
    bool HasExtraLethalModel() const override;
    int  ExtraLethalDamage(const GameState& s,
                           const std::vector<const CardDefinition*>& casting) const override;
    bool ProjectsAlternateWin(const GameState& s,
                              const std::vector<const CardDefinition*>& casting) const override;

    // THE COMBO OFF RULE TABLE (the viewer button's DISPLAY gate). Five named rules over board
    // inventory -- see the table in DecisionProviders.cpp. Two of them are the user's own words.
    bool ComboOffPossible(const GameState& s, int controller, std::string* rule) const override;
    // The mechanical COMBO OFF route is emitted for this deck only (EdfComboRouteTrial).
    bool ComboRouteEnabled() const override { return true; }

    // "STUCK -- PASS THE TURN" CERTIFICATE (USER, 2026-09-08: "we have the combo for infinite
    // mana, but no sink or sufficient sources of colourless. In those cases we need to be able to
    // identify that we are stuck and pass the turn like a human does. Rather than searching deep
    // uselessly."). Admissible: proves no line wins THIS turn, so the unbounded label/matrix
    // search can drop the whole turn node instead of enumerating its cast/blink/breakpoint space.
    // See the implementation's contract block in DecisionProviders.cpp.
    bool ProvenWinlessThisTurn(const GameState& s, int controller) const override;

    // (No tutor width. Its old 8 was a COVERAGE fix -- the wish pool is eight cards and the base 6 left
    // BOTH win conditions unreachable -- and its default-off MTG_EDF_TUTOR_NARROW (8 -> 3) was deleted
    // with the width on 2026-11-22: a narrowing belongs in TutorCandidates' rule, never a count.)
    // The board-aware ranking (MTG_EDF_TUTOR_RANK: 0 off = the old
    // zone-order list, 1 flat tiers, 2 tiers with the kill gated on an assemblable loop). ADOPTED
    // at 2. Ranks by card PARAMS, never by name, so it is correct for any wish pool.
    std::vector<std::string> TutorCandidates(const GameState& s, int controller,
                                             const CardParams& pp) const override;

    int  CastOrderRank(const GameState& s, const CardDefinition& def) const override;
    // THE USER-APPROVED CAST-ORDER PACKAGE (2026-10-14; docs/design/edf-cast-order-2026-10-14.md).
    // Part 1: the order is TOTAL -- a rank tie between two different cards goes to the card name,
    // never to hand order (MTG_EDF_CAST_ORDER).
    bool CastOrderTotalByName() const override;
    // Parts 2 and 3, the SET-level half no scalar rank can say (the rank sees neither the host nor
    // what the line can pay): a shroud land Aura goes behind every other land Aura sharing its HOST
    // (MTG_EDF_SHROUD_STACK), and a land Aura that costs mana net this turn moves behind the
    // untappers only when the order is otherwise unpayable (MTG_EDF_AURA_RANGE). Both apply worlds,
    // the enumeration's sequential walk and the canonical report all call this one hook.
    void ArrangeCastOrder(const GameState& s, const std::vector<Action>& actions,
                          std::vector<int>& order) const override;
    const char* CastOrderTierName(int rank) const override;

    // PLAN VALUE = MANA-EQUIVALENTS, NOT A COMBAT CLOCK (MTG_EDF_VAL_COMBO default ON since
    // 2026-09-15; MTG_EDF_VAL_RAMP default OFF, rejected -- measurements in the implementation's
    // ADOPTED block). This deck never wins by attacking, yet EvalCard prices its
    // creatures as attackers and its land Auras at the generic one-unit floor, so at a tied searched
    // tail `plan.value` picks the body over the ramp. Both halves are separately selectable so the
    // 2x2 attributes which one (if either) is load-bearing.
    bool ComboCardValue(const GameState& s, const CardDefinition& def,
                        int dmg_unit, int& out) const override;

    // Cleanup discard: the USER-settled buckets (2026-10-09,
    // docs/design/eldrazi-flicker-discard-policy-proposal.md "EldraziDisplacerFlicker: SETTLED") --
    // size-1 FLICKER / UNTAPPER / WIN CON slots (Living Wish fills a missing one), then 2 lands
    // covering {W}+{U}, land Auras up to the mana target, Training Grounds, an extra Living Wish and
    // the 3rd-4th land; every quota net of board, every hand card named. MTG_EDF_BUCKET_DISCARD
    // (default ON; =0 -> GenericProvider::CleanupDiscardCandidates, the max-MV fallback).
    std::vector<int> CleanupDiscardCandidates(
        const GameState& s, const std::vector<std::string>* required_pieces) const override;
};

// Process-lifetime default provider (stateless, shared across threads). Used as the
// nullptr fallback so any raw-GameState path stays valid.
const DecisionProvider& DefaultProvider();

// Pick the provider for a deck. Honors MTG_PROVIDER_DECK (pin to the provider detected for THAT
// decklist -- the screening driver's "an arm is a declared modification of the base deck, so its
// identity is the base's" route); unset, it is DetectDecisionProvider(deck). Every routing site
// goes through THIS one, so a pin cannot be missed by one path and honored by another.
const DecisionProvider& SelectDecisionProvider(const Decklist& deck);

// Raw archetype detection by card params, ignoring any pin. For REPORTING only (BatchRunner's
// [play] line prints detected-vs-pinned so a signature crossing is surfaced, not silently routed
// around); never use this to attach a provider to a state.
const DecisionProvider& DetectDecisionProvider(const Decklist& deck);

// Resolve the provider for a state: its attached provider, or the default fallback for
// any path that built a raw GameState. Cheap (a pointer test on the common path); the
// DefaultProvider() call only happens when m_provider is null.
// Is this card a "draw" for cast-ORDER purposes (resolves into information)? Shared by the
// ideal-order rank and the --cast-order-report so the report cannot drift from play.
bool IsIdealOrderDraw(const CardDefinition& def);

// Does this draw want the INFORMATION tier (rank 2)? A draw whose cost is the turn (Magma Opus,
// Apex of Power) does not -- see the definition. Max mv for a cantrip: MTG_IDEAL_CANTRIP_MV.
bool IsIdealOrderCantrip(const CardDefinition& def);
int  IdealOrderCantripMaxMv();

// The COST-EFFICIENT end of a card's cast-order RANGE is its rank WITHOUT the ideal-order
// promotion (docs/design/cast-order-ideal-with-ranges.md, step 2). Recovering it by duplicating
// the tier table would create exactly the twin this codebase keeps paying for, so CastOrderRangeOf
// asks the SAME provider twice, with this suppression set the second time -- the two ends of the
// range can then never drift from the one rank definition. Thread-local: one provider instance
// serves every worker thread. Set ONLY by IdealOrderSuppressScope, and only around a rank query
// (never around a cast), so nothing in play reads a suppressed rank.
extern thread_local bool g_suppress_ideal_order_tier;

class IdealOrderSuppressScope
{
public:
    IdealOrderSuppressScope() : m_prev(g_suppress_ideal_order_tier)
    { g_suppress_ideal_order_tier = true; }
    ~IdealOrderSuppressScope() { g_suppress_ideal_order_tier = m_prev; }
    IdealOrderSuppressScope(const IdealOrderSuppressScope&)            = delete;
    IdealOrderSuppressScope& operator=(const IdealOrderSuppressScope&) = delete;
private:
    bool m_prev;
};

// ---- MANLAND RESERVE RELEASE (human play, replicate-capable cast) ----------------------------
//
// A colourless-only manland (Mutavault) ranks 60 -- past even rainbow -- so the greedy spends it
// only when nothing else can pay. That reserve is MEASURED-BEST for autonomous play (slivers, 1800
// games, seeds 2002/3003/4004: rank 5 and rank 30 are both +0.05 turns WORSE than 60, and identical
// to each other, so the reserve is the whole effect). Keeping the manland untapped to attack is
// simply worth more on average than the colour it occasionally strands.
//
// It is not worth more when the human has a REPLICATE coming. Its {C} can only ever pay a GENERIC
// pip, so spending it there costs no colour at all -- while spending a colour land on that same
// generic pip strands the replicate's coloured pip outright. Repro (slivers seed 30 / game-index 29,
// turn 5): Cavern + Courtyard + 2x Mutavault, Sinew Sliver {1}{W} with replicate {1}{W} exactly
// payable, and the engine offered `replicate ... max_count: 0` because both white sources went to
// the cast. Releasing the reserve for that one payment makes the count reachable.
//
// Scoped to the payment, and to human play, so autonomous ground truth cannot move: the AI keeps the
// measured-better reserve, and the human keeps the option the reserve was silently costing them.
extern thread_local bool g_release_manland_reserve;

class ManlandReserveReleaseScope
{
public:
    ManlandReserveReleaseScope() : m_prev(g_release_manland_reserve)
    { g_release_manland_reserve = true; }
    ~ManlandReserveReleaseScope() { g_release_manland_reserve = m_prev; }
    ManlandReserveReleaseScope(const ManlandReserveReleaseScope&)            = delete;
    ManlandReserveReleaseScope& operator=(const ManlandReserveReleaseScope&) = delete;
private:
    bool m_prev;
};

inline const DecisionProvider& ResolveProvider(const GameState& s)
{
    return s.m_provider ? *s.m_provider : DefaultProvider();
}

// Is THIS turn's post-combat main live because the deck's provider opened a RESTRICTED one
// (DecisionProvider::RestrictedSecondMainLive -- Angels' vigilant Giada, MTG_ANGELS_GIADA_M2)? Read
// beside UntapSecondMainLive / DigSecondMainLive at every post-combat site. Never on a deck that
// already plays a full second main: its phase is open anyway, and the restricted menu must not
// narrow it. One virtual call that returns false for every other provider.
inline bool ProviderSecondMainLive(const GameState& s);   // below
// BOAST (Usher of the Fallen; CardParams::activate_only_if_attacked_this_turn on a pay_token_cost source): is a
// boast live and payable on THIS post-combat state, and is this collected action a boast? The phase test and
// the menu test of SpiritsProvider's restricted second main (DecisionProviders.cpp, with the soundness
// argument); shared so a future boast deck's provider reuses the same pure-state predicate.
bool BoastSecondMainLive(const GameState& s);
bool IsBoastActivation(const Action& a);
// Is an ADDITIONAL-COMBAT source (Moraug, Fury of Akoum: landfall_additional_combat) on OUR battlefield? Then
// THIS turn's post-combat main is live: a land that enters there queues a combat after it, which no main-1
// line can produce (a main-1 landfall's combat precedes the regular one, and the regular one does not untap
// -- so under Moraug a land held for main 2 is worth one more attack). Read off the post-combat state at
// every post-combat site of both worlds, beside the provider's restricted main 2 below (a pure function of
// the state: lockstep, nothing to fold). The phase's menu is the FULL one -- no restriction is applied for
// it -- and the held-land bar and the main-2 drop gate exempt it (TurnSolver ExtraCombatMain2Exempt).
// Deck constant first, so every other deck pays one bool test.
inline bool ExtraCombatSecondMainLive(const GameState& s)
{
    if (!s.deck_has_extra_combat) { return false; }
    const int me = s.active_player_index;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.landfall_additional_combat) { return true; }
    }
    return false;
}
bool M2TailPendingThisTurn(const GameState& s);   // TurnSolver.cpp (M2DeferredTail is complete there)
inline bool ProviderSecondMainLive(const GameState& s)
{
    if (s.uses_second_main) { return false; }
    // A pending POST-COMBAT TAIL (GameState::m2_tail) opens the executor's main 2, which executes it (AIEngine::TakeTurn).
    // KeepManaProvider's RestrictedSecondMainLive says the same for its deferral; this covers the engine's own tail user,
    // Venser's post-combat +2 (TurnSolver::DeferVenserPlus2ToPostCombat, Flicker item 17), on any provider. In the
    // search the tail is consumed at SimulateCombat's end, before any post-combat site asks, so no frame opens there.
    if (s.m2_tail != nullptr && M2TailPendingThisTurn(s)) { return true; }
    return ExtraCombatSecondMainLive(s) || ResolveProvider(s).RestrictedSecondMainLive(s);
}

// MTG_TOP_RESOLVE as THIS game's deck plays it: the global lever (EngineFlags.h TopResolveEnabled,
// default OFF) OR the provider's adopted opt-in (DecisionProvider::TopResolveOptIn --
// StompySurprise ships it with its USER order). The ONE reader of the tutor-to-top reset for every
// site in both worlds -- the rollout's arming, the executor's draw-engine / deferred classification,
// the d0 lethality model and the spell//land hold -- so the executor and the rollout cannot disagree.
bool TopResolveActive(const GameState& s);

// M2 fixpoint mode for THIS deck (the one reader every host shares -- executor, scored line,
// rollouts; see DecisionProvider::M2FixpointOptIn). Precedence: a per-job heurarm flag wins
// (pooled sweeps), then an EXPLICITLY SET env value (nonzero = that mode, "0" = hard off --
// the =0-means-off convention, and the A/B control over an opt-in), then the provider's
// adopted opt-in. Env unset + no heurarm + no opt-in = 0, byte-identical off.
bool ProviderMain2Only(const GameState& s);

inline int M2FixModeFor(const GameState& s)
{
    if (heurarm::Flag(heurarm::M2_FIX_RESOLVE, false)) { return 2; }
    if (heurarm::Flag(heurarm::M2_FIXPOINT, false))    { return 1; }
    static const char* e = std::getenv("MTG_M2_FIXPOINT");
    static const int env_mode = (e != nullptr && *e != '\0') ? std::atoi(e) : -1;   // -1 unset
    if (env_mode >= 0) { return env_mode; }
    return ResolveProvider(s).M2FixpointOptIn();
}

// Greedy-walk charge weight for THIS deck, in VISITS PER CHARGED UNIT; 0 = this deck does not
// charge (see DecisionProvider::SolveChargeWeightOptIn for why it is per deck). Precedence matches
// M2FixModeFor: an EXPLICITLY SET env value wins (the A/B control, and =0 hard-disables an opt-in),
// then the provider's adopted opt-in. The per-JOB numeric override lives one layer up, in
// TurnSolver.cpp's GreedyChargeWeight, because it reads valuearm::t_arm -- which this header does
// not see. Env unset + no opt-in = 0 = byte-identical off.
inline int SolveChargeWeightFor(const GameState& s)
{
    static const char* e = std::getenv("MTG_SOLVE_CHARGE_W");
    static const int env_w = (e != nullptr && *e != '\0') ? std::atoi(e) : -1;   // -1 unset
    if (env_w >= 0) { return env_w; }
    return ResolveProvider(s).SolveChargeWeightOptIn();
}

// Canonical-prefix fold on the SEARCH's own subset walk for THIS deck (see
// DecisionProvider::FoldSearchOdometerOptIn for the measurement and why it is per deck).
// Precedence matches the two resolvers above: an EXPLICITLY SET env value wins (the A/B control,
// and "=0" hard-disables an opt-in per the =0-means-off convention), then the provider's adopted
// opt-in. The per-JOB heurarm override lives one layer up in TurnSolver.cpp's
// FoldSearchOdometerOn, so a pooled A/B can pin either arm. Env unset + no opt-in = false.
inline bool FoldSearchOdometerFor(const GameState& s)
{
    static const char* e = std::getenv("MTG_FOLD_SEARCH_ODO");
    static const int env_v = (e != nullptr && *e != '\0') ? std::atoi(e) : -1;   // -1 unset
    if (env_v >= 0) { return env_v != 0; }
    return ResolveProvider(s).FoldSearchOdometerOptIn();
}

// Reserved chain-continuation slots for this deck (see DecisionProvider::BpChainSlotOptIn for why
// the count is per deck). Explicitly-set env wins, so MTG_BP_CHAIN_SLOT=1 restores the fleet default
// on an opted-out deck -- the A/B control has to survive the adoption. A negative env value means
// "off" exactly as the old reader did (`n < 0 ? 0 : n`), kept so the knob's documented behaviour is
// unchanged for anyone who set it.
inline int BpChainSlotFor(const GameState& s)
{
    static const char* e = std::getenv("MTG_BP_CHAIN_SLOT");
    static const bool env_set = (e != nullptr && *e != '\0');
    static const int env_v = env_set ? std::atoi(e) : -1;
    if (env_set) { return env_v < 0 ? 0 : env_v; }
    const int deck = ResolveProvider(s).BpChainSlotOptIn();
    return deck >= 0 ? deck : 1;   // -1 = no opinion = the shipped default
}

// Searched dork attack/hold contested test (MTG_DORK_ATK_SEARCH; DecisionProviders.cpp).
// True when the collapsed-main mana hold pins a dork whose released swing would deal damage --
// the FSLineWin branch then evaluates both combat variants. False whenever the flag is off.
// Searched dork attack/hold trigger. 0 = not contested; 1 = the greedy HOLDS a dork whose release
// would deal damage (search the RELEASE); 2 = the greedy ATTACKS with a non-vigilance mana dork
// whose mana the deferred main would spend (search the HOLD); 3 = an archetype ShouldAttackWith
// holds a damage-dealing mana dork (search its RELEASE, MTG_DORK_ATK_PROVIDER_HOLD). See EngineFlags.h.
int DorkAtkContestedKind(const GameState& s);
// Kind 4 (Incandescent Soulstoke's end-step HOLD) in the non-FSLineWin hosts: the pre-apply gate for the hold twin
// and its post-apply contested test (DecisionProviders.cpp; TurnSolver.cpp AppendEotHoldTwins).
bool EotHoldTwinGate(const GameState& s);
bool EotHoldContested(const GameState& s);
long long EotHoldShadowedCount();   // FSLineWin nodes where a dork kind shadowed the hold (census)

// MTG_EDF_TURN_TRACE (diagnostic, default off): one line per REAL main phase describing the
// EldraziDisplacerFlicker blink loop on the executor's own board -- pieces present, refund, cost,
// net, and which sink (if any) the loop could cash into. Called from AIEngine::TakeTurn because
// every call site inside the provider is already under a RevealLogPause, where the
// real-vs-hypothetical discriminator is cleared. No-op unless the env flag is set, and it never
// branches game logic.
void EdfTurnTrace(const GameState& s, int controller);

// Round-6 residual attribution (MTG_WINLESS_STATS only): called by the search when a horizon-edge
// node was resolved by NEITHER the winless certificate NOR a go-off seed. Attributes that node to
// the certificate's last decline reason and to where the loop it believed in came from, so the
// remaining full-search class can be read by CONJUNCT instead of guessed at. No-op without stats.
void EdfCertNoteResidual();

// GO-OFF DECLINE PROVENANCE. True when the LAST ProvenWinlessThisTurn call declined *because the
// bound had already concluded this turn's mana is unbounded* -- the combo/go-off class, and the
// only class the label search's dominance cut (MTG_LABEL_GOFF_DOM) is allowed to prune. Every
// other decline -- an unmodelled card/zone, an opponent permanent, a failure to settle, a bounded
// board whose damage routes already reach lethal -- reads FALSE, so "the analysis does not cover
// this" can never be mistaken for "this is a combo turn". Thread-local and valid only immediately
// after the call; the search clears it first (EdfCertClearGoOffFlag) so a provider that does not
// implement the certificate cannot leave a stale answer behind.
bool EdfCertLastDeclineWasGoOff();
void EdfCertClearGoOffFlag();
// The LAST ProvenWinlessThisTurn call's verdict CODE, for the last-ply fold's census (MTG_LASTPLY_NOWIN_CENSUS;
// diagnostic): > 0 proof, 0 no code, < 0 a provider's decline reason (Maze's End: -1 Guild Summit, -2 bound open,
// -3 a card outside the reviewed list). Cleared by the caller first; a provider that does not set it leaves 0.
int CertLastVerdictCode();
void CertClearVerdictCode();

// SAME-MAIN GO-OFF (MTG_EDF_AUTOGOFF, default ON; USER 2026-09-08 "no extra mains to search"):
// after a main's casts have been applied, if the board now holds a live self-funding blink loop
// whose go-off count prices to lethal, run the loop as part of realising the plan -- the fix for
// "cast the outlet, then go off, in ONE searched main" without a second main phase. Called at
// ApplyPlanDirect's tail and the autonomous executor's matching point (lockstep). Search only
// (no-op under human play); inert for decks without a blink outlet. Returns true if it blinked.
bool EdfAutoGoOffAfterCasts(GameState& s, int controller);

// THE MECHANICAL COMBO OFF ROUTE (Session 31, 2026-09-16; the user's own go-off procedure, see the
// header above the implementation). Three entry points:
//   PiecesInPlace -- the cheap inventory gate (outlet + untapper reachable, two lands);
//   Trial         -- run the route on a COPY: does it kill the opponent?  (the emission gate)
//   Apply         -- run it on a copy and commit ONLY on a kill (all-or-nothing) -- the apply half
//                    of Action::Kind::ComboRoute in ApplyPlanDirect and the executor.
bool EdfComboRoutePiecesInPlace(const GameState& s, int controller);
int  EdfComboRouteTrial(const GameState& s, int controller);   // 0 no, 1 WIN (kills), 2 DEVELOP (bank + cast)
int  EdfComboRouteApply(GameState& s, int controller);        // same codes; live run on `s`
// Drop the trial's board-keyed memo. Called once per game from TurnSolver::ClearPerGameCaches so a
// reused batch worker thread starts every game with an empty memo (see the memo's own comment).
void EdfComboRouteClearMemo();
// Empty Fluctuator's keep-needed payability memo (FluctKeepPayable), per game from ClearPerGameCaches.
void FluctKeepPayableClearMemo();
// The observer isolation scope (TurnSolver::ObserverIsolationScope): swap Fluctuator's keep-needed payability memo with
// an empty per-thread stash; restore=true swaps it back and drops what the observer stored.
void FluctKeepPayableObserverSwap(bool restore);
// Test seam (MTG_EDF_ROUTE_AURA_ORDER): the HAND INDEX of the land Aura the route's deploy step 2 casts
// first on this board, -1 when the hand holds none. Reads only; plays nothing.
int  EdfComboRouteFirstAuraPick(const GameState& s, int controller);

// THE MECHANICAL EQUIP-CHAIN GO-OFF (DecisionProvider::EquipRouteEnabled; the free-Equipment draw
// engine). Same three-part shape as the EDF route above and the same all-or-nothing discipline:
//   PiecesInPlace -- the cheap board gate, so a deck/frame without the engine never plays anything
//                    out. Consulted BEFORE the trial at the emission site.
//   Trial         -- play the turn out on a COPY; 1 iff that copy is lethal this turn, else 0.
//   Apply         -- the identical procedure on the live state, so the realised line IS the scored
//                    line (the lockstep law: a trial and an apply that can disagree is a win turn
//                    the replay does not reproduce).
bool EquipRoutePiecesInPlace(const GameState& s, int controller);
int  EquipRouteTrial(const GameState& s, int controller);     // 0 no, 1 WIN (lethal this turn)
int  EquipRouteApply(GameState& s, int controller);           // same codes; live run on `s`
bool EquipRouteTraceOn();                                     // MTG_EQUIP_ROUTE_TRACE (diagnostic)
bool EquipRouteInProgress();                                  // true inside a route playout (trial or apply)
// The verdict memo's board key (test seam): two boards whose route verdict can differ must not
// share it. Pinned by test_equip_route_key.cpp after a Jitte-counter collision replayed a proven
// kill on a counterless board (2026-10-05).
std::uint64_t EquipRouteStateKey(const GameState& s, int controller);
bool EquipRouteDfsActive();                                   // ...and inside its DFS specifically (not the certificate)
// The mana oracle's audit of one recorded route link (manaoracle::RouteLink) runs in the frame the link was
// applied in -- inside the route (no nested emission, the route's own plan-cache key) and, for a DFS link, with
// its empty breakpoint continuations -- so its applies replay the route's own apply of the link.
struct EquipRouteLinkFrame
{
    bool saved_in, saved_dfs;
    explicit EquipRouteLinkFrame(bool in_dfs);
    ~EquipRouteLinkFrame();
    EquipRouteLinkFrame(const EquipRouteLinkFrame&) = delete;
    EquipRouteLinkFrame& operator=(const EquipRouteLinkFrame&) = delete;
};

// THE MECHANICAL UNTAP-LOOP GO-OFF (DecisionProvider::UntapLoopRouteEnabled; AccomplishedAlchemist,
// 2026-10-20). The USER's three stages played out link by link through the engine's OWN plans:
// (1) LIFEGAIN cast(s) [+ the untapper's setup cast], (2) the closed-form untap/tap LOOP on the
// Alchemist (ActivateUntap chosen_x = kUntapLoopToNeed, which banks exactly the cheapest kill),
// (3) the FINISHER off the kill-fold list (Stroke of Genius at the opponent; Living Wish -> Scholar of
// Athreos -> drain; Ezuri's pump). A bounded DFS over those links on a COPY; the apply replays the
// winning path on the live state (same plans, same order -- the lockstep law).
//   Offer -- the emission gate: 0 nothing; 1 the route WINS this turn (a verified candidate);
//            3 human play only, the rule table fires and no route was proven (display AGGRESSIVE:
//            the button shows "not yet proven", and a click that does not win rolls back loudly).
//   Apply -- run the proven path on `s` (all-or-nothing: a board the trial did not prove is untouched).
int  AlchemistComboRouteOffer(const GameState& s, int controller);
int  AlchemistComboRouteApply(GameState& s, int controller);  // 1 WIN, 0 nothing played
void AlchemistComboRouteClearMemo();
// The mana oracle's isolation scope (TurnSolver::ObserverIsolationScope): swap this file's route memos with an
// empty per-thread stash; restore=true swaps them back and drops what the observer stored.
void RouteMemosObserverSwap(bool restore);
bool AlchemistComboRouteInProgress();
// Walks this THREAD has CUT for budget (MTG_AA_ROUTE_NODE_UNITS; monotonic; always 0 with the price off).
// A cache whose entry's content can include the route's verdict snapshots it around the work it stores
// and declines the store when it moved: a "no route" that only meant "no budget left" must never be
// served to a later decision that has budget (BpEnumEntryFor, BpCanonFront, the route's own memo).
std::uint64_t AlchemistComboRouteCuts();
bool AlchemistComboRouteOn();                                 // MTG_AA_COMBO_ROUTE (heurarm AA_COMBO_ROUTE)
bool AlchemistComboCombatOn();                                // MTG_AA_COMBO_COMBAT (heurarm AA_COMBO_COMBAT)
// Inside the route's walk: are the combat finishers live for THIS pass? (MTG_AA_COMBO_COMBAT, and not the walk's
// main-phase pass -- MTG_AA_ROUTE_MAIN_FIRST.) Read by the walk's own menu filter (g_untap_loop_route_menu).
bool AlchemistComboRouteCombatPass();
// The COMBO OFF button's "did it win": the opponent is dead, or -- on a deck whose go-off is the untap-loop route,
// with the combat finishers on -- the board is combat-lethal (CombatLethalNow; the attack after main 1 kills).
bool AlchemistComboOffWon(const GameState& s, int controller);

// The ONE dispatch of Action::Kind::ComboRoute (rollout, executor main plan, executor continuation):
// whichever route the provider owns. Three routes share the kind; they are mutually exclusive per deck.
// THE COIN FLIP GO-OFF (DecisionProvider::CoinRouteEnabled; Coin Flip, USER 2026-12-09). Same
// all-or-nothing shape as the equip route:
//   PiecesInPlace -- the cheap inventory + mana gate (a NECESSARY condition only).
//   Trial         -- play the go-off out on a COPY; 1 iff the opponent has lost.
//   Apply         -- the identical procedure on the live state (the lockstep law).
bool CoinRoutePiecesInPlace(const GameState& s, int controller);
int  CoinRouteTrial(const GameState& s, int controller);      // 0 no, 1 WIN (lethal this turn)
int  CoinRouteApply(GameState& s, int controller);            // same codes; live run on `s`
bool CoinRouteInProgress();                                   // true inside a route playout (trial or apply)
bool CoinRouteTraceOn();                                      // MTG_COIN_ROUTE_TRACE (diagnostic)
int  ComboRouteApplyFor(GameState& s, int controller);

// Abiding Grace's DOMINANCE FOLDS for a lifegain deck provider's GraceOptions override (USER-visible
// lever MTG_GRACE_RETURN_DOMINATES, default ON; a no-op when off). Restricts `opts` (kGraceGainOption /
// graveyard m_numbers, see DecisionProvider::GraceOptions) with two folds proven for a deck whose MV-1
// creatures carry no harmful ETB/static and whose graveyard is read only by Grace / Emeria:
//   B1  RETURN DOMINATES GAIN when at least one always-firing "another creature enters -> you gain
//       life" watcher we control is on the battlefield (any_creature_enters_lifegain /
//       own_creature_enters_lifegain: Soul Warden; Soul's Attendant and Auriok Champion, whose "may" is
//       always taken). The return then produces >= 1 life-gain event of the same size as the gain
//       mode's (CR 119.10) AFTER the body has entered (so every Heliod counter target set is a
//       superset) plus the body; the gain option is dropped. Never drops the last option.
//   B4  IDENTITY: two return options whose definitions are BEHAVIOURALLY IDENTICAL
//       (CardDefinition::behaviour_identity, nonzero and equal -- Soul Warden == Soul's Attendant) are
//       one option; the earlier in the list is kept.
// (B5, "two triggers never target the same card", needs no fold: options are built at each trigger's
// resolution from the cards still in the graveyard, so an earlier trigger's return is already gone.)
bool GraceReturnDominatesOn();
void LifegainGraceFolds(const GameState& s, int controller, std::vector<int>& opts);

// CURSES LAND WIPES (Curses 2026-12-24, int-b): the bodies of CursesProvider's land-wipe rules, as free functions until
// CursesProvider (int-a1's branch) wires them at merge. Definitions and proofs: DecisionProviders.cpp, "CURSES LAND
// WIPES: the provider rules".
bool CursesWipeFoldOn();
bool CursesWipeRemovesNothing(const GameState& s, int controller, const CardDefinition& def);   // OffersCastNow: true = drop
bool CursesWildfireKeepFoldOn();
void CursesWipeKeepDominance(const GameState& s, int controller, int need, std::vector<std::vector<int>>& picks);
std::vector<int> CursesWipeSacrificeRanking(const GameState& s, int controller, std::vector<int> base);
bool CursesWipeCastOrderRank(const CardDefinition& def, int& rank);   // PROVISIONAL, USER-owned cast order
bool CursesWipeSignature(const CardParams& p);
// (W5) THE CURSES-WORKING GATE (LOSSY, USER-ruled DEFAULT ON 2026-12-25; definitions and the rulings verbatim in
// DecisionProviders.cpp beside CursesProvider::OffersCastNow). MTG_CURSES_JOKULHAUPS_GATE / MTG_CURSES_WILDFIRE_GATE.
bool CursesJokulhaupsGateOn();
bool CursesWildfireGateOn();
// THE CURSE CLOCK (USER 2026-12-26; DecisionProviders.cpp beside CursesWipeGateRefuses): the first opposing upkeep at
// which the attached Curses (plus Misfortunes' future fetches) kill, 0 if not within max_k; the gate's N
// (MTG_CURSES_WIPE_KILL_TURNS, default 4, 0 = the old on-board gate); and the USER's situational Misfortunes order.
int CursesProjectedKillUpkeep(const GameState& s, int controller, int max_k);
int CursesWipeKillTurns();
int CursesWipeKillTurns(const GameState& s);   // 2HG: MTG_CURSES_WIPE_KILL_TURNS_2HG (default 5)
std::vector<std::string> CursesSituationalTutorOrder(const std::vector<std::string>& legal,
                                                     const std::vector<std::string>& on, int life, int head_creatures,
                                                     bool thirst_castable, bool bolt_castable, bool wipe_coming,
                                                     bool blood_promote = false, bool burn_castable = false);
bool CursesTutorBloodPromoteOn();   // MTG_CURSES_TUTOR_BLOOD_PROMOTE (USER 2026-12-27; beside CursesSituationalTutorOrder)
bool CursesBrainspoilCastPruneOn();   // MTG_CURSES_BRAINSPOIL_CAST_PRUNE (USER 2026-12-26; beside OffersCastNow)
bool CursesWorkingOnOpponent(const GameState& s, int controller);
bool CursesWildfireFullyWipesOpponent(const GameState& s, int controller, const CardDefinition& def);
bool CursesWildfireKillsEveryOpposingCreature(const GameState& s, int controller, const CardDefinition& def);
struct CursesTutorSituation { bool thirst_castable = false, bolt_castable = false, burn_castable = false, sweeper = false; int creatures = 0; };
CursesTutorSituation CursesTutorSituationOf(const GameState& s, int controller, int player);
bool CursesTutorCrNeedsSweeperOn();   // MTG_CURSES_TUTOR_CR_NEEDS_SWEEPER (USER 2026-12-26; beside CurseTutorExcludes)
bool CursesWipeGateRefuses(const GameState& s, int controller, const CardDefinition& def);   // OffersCastNow: true = drop

#endif // MTG_DECISION_PROVIDERS_H
