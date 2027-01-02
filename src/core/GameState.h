#pragma once
#include "Player.h"
#include "Permanent.h"
#include "ManaPool.h"
#include "MihailPayChoices.h"
#include "DiscardPolicy.h"
#include "ModalPlan.h"        // P4: StackEntry::modal
#include <array>
#include <map>
#include <string>
#include <vector>
#include <optional>
#include <cstdint>

// Shuffle-variance instrument: fold an independent `salt` into a base shuffle seed. salt==0 is the
// IDENTITY (returns base unchanged) so every default (un-instrumented) shuffle is byte-identical;
// a nonzero salt produces an independent, deterministic reshuffle of the same library. splitmix64
// finaliser over (base XOR salt*golden) so distinct salts decorrelate. Lives here (not SpellEffects)
// so the game-setup path (GoldFishRunner) and the mulligan reshuffle (AIEngine) can reach it too.
// See GameState::shuffle_salt.
inline uint64_t SaltSeed(uint64_t base, uint64_t salt)
{
    if (salt == 0) { return base; }
    uint64_t x = base ^ (salt * 0x9E3779B97F4A7C15ull);
    x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27; x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    return x;
}

// Clairvoyance-decoupling instrument (ANALYSIS ONLY): true while the engine is EVALUATING a line
// (inside SimulateToEnd / EnumerateEarliestWins / RolloutWinTurn), so ShuffleAfterSearch picks
// GameState::shuffle_salt_search; false during the one real committed application, which uses
// GameState::shuffle_salt. Thread-local (worker threads each play one game). Defaults false and the
// two salts default equal, so normal play is byte-identical. RAII guard restores on scope exit
// (nested guards keep it true through recursion). See GameState::shuffle_salt_search.
inline thread_local bool g_shuffle_eval = false;
struct ShuffleEvalGuard
{
    bool prev;
    explicit ShuffleEvalGuard(bool v) : prev(g_shuffle_eval) { g_shuffle_eval = v; }
    ~ShuffleEvalGuard() { g_shuffle_eval = prev; }
};

// Honest-teacher label instrument (ANALYSIS ONLY): true while generating a full-strength
// non-clairvoyant TEACHER label -- a depth>0 rollout continuation whose per-turn lookahead is
// DECOUPLED from the real draw order. g_shuffle_eval only decouples mid-game shuffle EVENTS
// (SearchShuffleSeed / Gamble); the BASE draw order (opening shuffle) has no such event, so a
// depth>0 rollout continuation would otherwise read the real future (clairvoyant). When this is
// set, SimulateToEndImpl reshuffles the unseen library into a random future BEFORE each turn's
// SolveWithLookahead (the plan is chosen against that random future, then RESOLVED against the true
// order) -- so the continuation is a genuine "mental sim under uncertainty", not a clairvoyant peek.
// Averaged over K by the outer dump loop (which varies GameState::shuffle_salt_search per k, folded
// into the per-turn reshuffle salt). Defaults false -> byte-identical to normal play. RAII guard.
inline thread_local bool g_honest_teacher = false;
struct HonestTeacherGuard
{
    bool prev;
    explicit HonestTeacherGuard(bool v) : prev(g_honest_teacher) { g_honest_teacher = v; }
    ~HonestTeacherGuard() { g_honest_teacher = prev; }
};

// A passive creature that enters the opponent's battlefield at a scheduled turn.
// Used to provide creature targets for spells like Searing Blood in goldfishing.
struct OpponentSpawn
{
    int turn;
    int power;
    int toughness;
};

// Per-deck heuristic provider (decision logic lives in ai/DecisionProvider.h); GameState
// carries a non-owning pointer so the search's deep copies all see it. Forward-declared
// here to avoid pulling the AI layer into this core header.
class DecisionProvider;

// Per-deck learned mid-game PLAY evaluator (defined in ai/KeepModel.h); GameState carries a
// non-owning pointer, threaded like m_provider. Forward-declared to keep the AI layer out of core.
struct MidGameEvaluator;

// What a deck is able to OBSERVE about a graveyard (GameState::deck_gy_readers). Each bit is a
// distinct reader in the engine, and dominance folds only the corresponding projection -- so a
// graveyard's irrelevant cards never block a comparison. SOUNDNESS-CRITICAL: a reader with no bit
// here is a reader dominance cannot see, so any new graveyard-reading path must add one.
enum GyReader : std::uint32_t
{
    GyR_None            = 0,
    GyR_AllNames        = 1u << 0,  // Regrowth / Garth: ANY card can return to hand -> full multiset
    GyR_RetraceNames    = 1u << 1,  // retrace / FLASHBACK cards are castable FROM the graveyard (Throes, Lingering Souls)
    GyR_SelfCopyNames   = 1u << 2,  // "per copy of THIS card in a graveyard" (Ancestral Anger, Rite of Flame)
    GyR_MulticolorNames = 1u << 3,  // Jared Carthalion -6: highest-MV MULTICOLORED card returns
    GyR_LandsEdgeNames  = 1u << 4,  // Land's Edge definition lookup falls through to the graveyard
    GyR_TypeCounts      = 1u << 5,  // Deathrite: COUNTS of land / instant-or-sorcery / creature cards
    GyR_ColorDemand     = 1u << 6,  // ChosenFloatColorCandidates: coloured pips over NONLAND gy cards
    // DESCEND (The Mycotyrant). The first reader here that observes the graveyard's SHAPE rather
    // than its contents: DescendedThisTurn() = the permanent cards in graveyard[gy_size_at_turn_start
    // .. end), i.e. how many permanent cards arrived THIS TURN. Without this bit two states that
    // differ only in whether a Peat Bog was sacrificed share a key -- and their end steps make a
    // different number of tokens, so they reach different boards. Correct for Fungus TODAY, because
    // it sets no bit at all and has no descend reader; wrong the moment one is on the battlefield.
    GyR_DescendCount    = 1u << 7,
    // GRAVEYARD-RETURN abilities (gy_return_cost: Haven of the Spirit Dragon -- "return target Dragon
    // creature card" -- and Haunted Fengraf -- "return a creature card AT RANDOM"). Both read WHICH
    // creature cards sit in the graveyard: Haven offers one activation per legal name, Fengraf's
    // draw is a function of the eligible creature multiset. Before 2026-10-15 these set NO bit, so
    // two end-of-turn states differing only in which creatures a Genesis Wave milled compared EQUAL
    // and the dominance prune could discard exactly the line the ability exists for. Folds the
    // CREATURE card names (a superset of Haven's Dragon targets -- coarser would be unsound, finer
    // only declines a fold).
    GyR_CreatureNames   = 1u << 8,
    // GRAVEYARD EQUIPMENT (Forge Anew, 2026-10-17: "return target Equipment card from your graveyard
    // to the battlefield"). The ETB's legal set and its searched per-name cast variants read WHICH
    // Equipment cards sit in our graveyard, so two states differing only there reach different
    // boards (a returned Colossus Hammer vs a Loxodon Warhammer). Folds the EQUIPMENT card names.
    GyR_EquipmentNames  = 1u << 9,
    // GRAVEYARD LANDFALL (Bloodghast, Vampires A2 2026-10-18: "Whenever a land you control enters, you
    // may return this card from your graveyard to the battlefield"). The landfall chokepoint reads
    // WHICH of our graveyard cards carry that ability, so "Bloodghast in the graveyard" and "Bloodghast
    // exiled / absent" reach different boards on the next land. Folds the gy-landfall card names.
    GyR_GyLandfallNames = 1u << 10,
    // GRAVEYARD CAST PERMISSION (Lurrus of the Dream-Den, 2026-11-10: "cast a permanent spell with mana
    // value 2 or less from your graveyard", CardParams::gy_cast_permanent_max_mv). Which permanent cards
    // sit in our graveyard decides which CastFromGraveyard actions exist this turn and every later one.
    // Folds the NONLAND PERMANENT card names (a superset of the legal targets -- finer only declines a
    // fold). ALSO the deck gate of every Lurrus site (enumeration, the site-9 key, the death-payoff
    // clause): the bit is clear exactly when no card in the deck carries the param (and set on an
    // unstamped state, deck_gy_readers' 0xFFFFFFFF default), so every other deck skips them all.
    GyR_GyCastNames     = 1u << 11,
    GyR_BothCreatureNames = 1u << 12, // Pharika can target either player's creature cards
    // E14 (P6): GRAVEYARD LAND PLAY (Crucible of Worlds / Icetill Explorer, CardParams::play_lands_from_graveyard).
    // Every playable land card in our graveyard is a land-drop option this turn and every later one, so two states
    // differing only in WHICH lands sit there (a Strip Mine vs a Forest to replay) reach different futures. Folds
    // every LAND card name, plus every MDFC with a land face (a superset of PlayableAsLand -- finer only declines a
    // fold). Without it the TT / dominance / enumeration-memo keys merged such states: an unsound fold.
    GyR_PlayableLandNames = 1u << 13,
    // E43 GOLDFISH SIDE (W1-8): EVERY card name in EITHER player's graveyard is observable. Relic of Progenitus ("target
    // player exiles a card from their graveyard": our searched pick names our cards, the opponent's fixed pick reads
    // theirs) and The Stone Brain (names a card in the opponent's graveyard). In the goldfish the passive opponent's
    // graveyard is real state (milled / discarded / sacrificed cards), so two states differing only in WHICH cards sit
    // in it reach different futures under these readers. Folds every name, both players (BuildSimKey; Dominance's
    // `named` test). Set only by those two cards (mainboard or sideboard), so every other deck keeps its exact keys.
    GyR_BothAllNames      = 1u << 14,
    // THRESHOLD (Rancid Earth, destroy_target_threshold_damage_each; Discard Land Destruction 2026-12-28): the SIZE of
    // the caster's graveyard decides what a spell does (7+ cards: the sweep). Folds the size only -- no names, no types
    // -- for both players (BuildSimKey, Dominance's projection), so two states at 6 and 7 cards never share a key. Set
    // only by that param, so every other deck keeps its exact keys.
    GyR_SelfSize          = 1u << 15,
};

enum class Phase { Beginning, PreCombatMain, Combat, PostCombatMain, Ending };
enum class Step  { Untap, Upkeep, Draw, MainPhase,
                   BeginCombat, DeclareAttackers, DeclareBlockers, CombatDamage, EndCombat,
                   End, Cleanup };

struct Target
{
    enum class Type { Player, Permanent, Spell };
    Type type;
    int  player_index    = -1;
    int  permanent_index = -1;
    int  stack_index = -1;
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const Target&) const = default;
};

struct StackEntry
{
    enum class EntryType { Spell, Triggered, Activated };
    EntryType           type;
    Card                source;
    int                 controller_index = 0;
    bool                cast_with_flashback = false; // exile if this cast leaves the stack
    bool                exile_if_to_graveyard = false; // P5 Torrential Gearhulk's recast: "if that spell would be
                                        // put into your graveyard, exile it instead" -- a replacement on the
                                        // GRAVEYARD event only (CR 614.1a): resolve / counter-to-graveyard / fizzle
                                        // exile it; a Remand (hand) or Memory Lapse (library top) does not. Read by
                                        // EffectHandler::MoveToGraveyard and ctrlinject::MoveCounteredSpell (dest 0);
                                        // rollout twin: CastRiders::exile_if_to_gy at apply_one's graveyard sites.
    std::vector<Target> targets;
    std::optional<int>  chosen_x;
    std::optional<int>  devour_count;          // Mycoloth (Devour 2): the SEARCHED number of creatures
                                               // this cast sacrifices as it enters. Stamped by the
                                               // executor's cast site from Action::devour_count and
                                               // read by EnterBattlefield in the PRE-PUSH window, so
                                               // the executor devours exactly what the scored line
                                               // did (the rollout twin uses apply_one's consume-once
                                               // cast rider, TurnSolver.h CastRiders). Unset for every other spell.
    std::optional<int>  soulfire_own_targets;  // Soulfire Eruption: searched # of own creatures
                                               // added as extra targets (deeper dig). EffectHandler
                                               // passes it to SoulfireDig so the executor's dig
                                               // matches the rollout's (lockstep). Unset elsewhere.
    std::optional<int>  crackle_targets;       // Crackle with Power: searched # of extra beneficial
                                               // targets beyond the opp face (creatures/self) whose
                                               // {1}-each Hinata discount was taken; the cast deals 5X
                                               // to each and kills the lethal ones (SBA). EffectHandler
                                               // + ApplyPlanDirect resolve it in lockstep. Unset else.
    std::optional<int>  ponder_keep;           // Ponder cast_reorder: searched keep(1)-vs-shuffle(0)
                                               // call. ResolveDrawSpell passes it to
                                               // ReorderTopOrShuffle so the executor matches the
                                               // rollout (lockstep). Unset for non-reorder spells.
    std::optional<int>  splice_count;          // Desperate Ritual "Splice onto Arcane": the searched #
                                               // of OTHER copies spliced onto this base cast. The
                                               // executor stamps it (CastSpellFromHand) so EffectHandler's
                                               // ApplyRitualFloat floats (splice_count+1)*{R}{R}{R},
                                               // matching the cost CastSpellFromHand already scaled by
                                               // (k+1) and the rollout's apply_one (lockstep). Unset
                                               // (== 0 splices) for every non-splice spell.
    InternedName        splice_pack;           // P19 cross-card SPLICE PACK (core/Splice.h encoding): the splice
                                               // cards revealed onto this Arcane host cast, with each part's target /
                                               // mode. Stamped by the executor's cast site from CastRiders::splice_pack;
                                               // EffectHandler::Resolve runs the CR 608.2b whole-spell test and then
                                               // ResolveSplicedParts after the host's own effect (rollout twin: apply_one).
                                               // Copied memberwise by a spell copy (CR 707.10: copies copy the splice).
                                               // Empty for every cast without a pack (every existing deck).
    std::string         tutor_target;   // for a tutor spell: the specific library card to fetch
                                        // (searched choice). Empty -> PerformTutor uses the
                                        // heuristic's top pick.
    std::string         chosen_float_color;        // Apex of Power (+ Lotus SacForMana on its own Action):
                                        // the searched single colour whose N mana is floated on resolution
                                        // (AddChosenColorFloat). Empty -> wild / no colour choice. Carried
                                        // from Action::chosen_float_color at the cast site (CastSpellFromHand).
    bool                cast_from_hand = true;      // Apex of Power gate: was this spell cast FROM HAND
                                        // (vs off another Apex's staged exile)? Stamped = !hand_card.m_is_staged
                                        // at the cast site; Apex adds its 10-of-one-colour float ONLY when
                                        // true. True/unused for every non-impulse spell.
    std::int16_t        scry_pin       = -1;        // a spell's own searched scry (Action::scry_pin via CastRiders;
                                        // Loran's Escape): EffectHandler installs a ScriptedTopChoice over the
                                        // solo-target trick's resolution. -1 = unpinned (the provider's pick).
                                        // W1-1 E: also the cast creature's own-ETB look, one digit per instance
                                        // (PER-INSTANCE ETB PINS, SpellEffects.h) -- hence int16, placed in the
                                        // padding after cast_from_hand so sizeof(StackEntry) is unchanged.
    int                 enchant_target = 0;         // Aura cast: the card.m_number of the creature this Aura
    bool                awaken = false; // cast for awaken alternative cost; enchant_target is its land.
                                        // enters attached to (a SEARCH decision -- one plan variant per legal
                                        // creature). Set at the cast site from Action::enchant_target; read at
                                        // resolution (EffectHandler default case) to set the aura permanent's
                                        // aura_attached_to. 0 => not an aura / heuristic fallback pick.
    int                 attach_equip_id = 0;        // Magnetic Theft (attach_target_equipment): the SEARCHED
                                        // Equipment target's card.m_number (the creature target rides
                                        // enchant_target). Stamped by the executor's cast site from
                                        // Action::attach_equip_id (a consume-once cast rider, AIEngine::m_cast_riders,
                                        // taken by cast_by_name); read by EffectHandler's resolution through the
                                        // shared ResolveAttachTargetEquipment. 0 for every other spell.
    bool                bestow         = false;     // BESTOW (Gnarled Scarhide): this cast is the AURA mode.
                                        // Stamped from Action::bestow at the cast site; the resolver then
                                        // enters the DB's synthesized "<name> (Bestowed)" aura face instead
                                        // of the creature. false => the ordinary creature cast.
    ManaPool            land_put_credit;            // LAND-PUT CREDIT (Search for Tomorrow hard-cast; core/
                                        // LandSearch.h LandSearchCreditGroups): the credit this cast's
                                        // variant was enumerated with (Action::rock_mana), stamped at the
                                        // cast site (CastSpellFromHand, m_cast_riders.land_put) and handed to
                                        // PerformLandSearch at resolution, which restricts the pick to the
                                        // picks earning it -- the rollout twin passes the same pool from
                                        // apply_one. Empty for every other spell.
    bool                evoke          = false;     // EVOKE (Reveillark): this cast paid evoke_cost; after
                                        // the enter cascade EnterBattlefield self-sacrifices the permanent
                                        // through the shared cascade (the LTB fires as on any leave).
                                        // Stamped from Action::evoke at the cast site.
    bool                face_up_on_resolve = false;  // MORPH: Action::face_down == 2 -- the face-down cast is turned
                                        // face up as its enter cascade completes (the morph cost was paid in
                                        // the cast's bill); tutor_target pins Den Protector's regrowth. The
                                        // evoke spot of EnterBattlefield, lockstep with apply_one's.
    int                 trick_redirect = 0;         // Spellskite redirect of a solo-target trick (the
                                        // Spellskite's m_number; Action::trick_redirect via CastRiders).
                                        // 0 = none. Read by EffectHandler's ResolveSoloTargetTrick call.
    std::int8_t         dies_tuck      = 0;         // Ilharg's death "may" (Action::dies_tuck via CastRiders):
                                        // 0 none, 1 tuck, 2 leave. Stamped by the executor's cast site;
                                        // EffectHandler::Resolve installs it (DiesTuckPinScope) for the
                                        // resolution, so a legend-rule loser reads it. The rollout twin is
                                        // apply_one's scope over the whole inline cast + resolution.
    std::int8_t         legend_keep    = 0;         // CR 704.5j keep (Action::legend_keep via CastRiders, Boars
                                        // I5b item 4): 0 unpinned, 1 keep the oldest copy, 2 keep the newest.
                                        // EffectHandler::Resolve installs it (LegendKeepPinScope) for the
                                        // resolution; the rollout twin is apply_one's scope.
    // (scry_pin moved up beside cast_from_hand by W1-1 E when it widened to int16: it fills the hole there, so
    // sizeof(StackEntry) stays 384 -- DuelWire.cpp's static_assert.)
    std::int8_t         browbeat_flip = 0;   // Browbeat's searched pre-ping sub-decision (Action::browbeat_flip via
                                        // the CastRiders rider), read by EffectHandler::ResolveDrawSpell.
    std::int8_t         untap_pin     = 0;   // P22: the searched untap set of this spell's untap_lands_on_resolve
                                        // (Action::untap_pin via CastRiders; Frantic Search / Snap), stamped by
                                        // the executor's cast site and read by EffectHandler's ResolveDrawSpell /
                                        // ResolveRemoval through ResolveUntapLandsOnResolve (the rollout twin is
                                        // apply_one's rider). 0 = the yield-order pick. Placed in the int8 run after
                                        // browbeat_flip, in the padding before `modal` (sizeof(StackEntry) expected
                                        // unchanged at 424 -- DuelWire.cpp's static_assert checks it).
    ModalPlan           modal;                      // P4: a modal_modes card's chosen modes + per-mode targets
                                        // (Action::modal via the CastRiders rider), stamped by the executor's cast
                                        // site and resolved by EffectHandler through ResolveModalSpell (the rollout
                                        // twin is apply_one's rider). Empty for every other spell.
    int                 modal_opp_draw_picks = 0;   // Unite the Coalition: how many of the split's "target
                                        // player draws a card" picks target the OPPONENT (Action::draw_target
                                        // via the CastRiders rider; 0 = all ours). Stamped by the executor's
                                        // cast site; read by EffectHandler's modal branch, whose rollout twin
                                        // is apply_one's. 0 for every other spell.
    int                 player_target  = 0;         // "TARGET PLAYER gains N life" (Heroes' Reunion, Rest
                                        // for the Weary): 0 = the caster, 1 = the opponent. Stamped by the
                                        // executor's cast site from the CastRiders rider (Action::
                                        // player_target); read by EffectHandler's ApplyCastLifegain call.
                                        // The rollout twin is apply_one's rider. 0 for every other spell.
    bool                haste_from_mana = false;    // GENERATOR SERVANT: this creature spell's payment
                                        // spent a haste-tagged {C} (GameState::floating_haste_c) -- "it
                                        // gains haste until end of turn". Stamped by the executor's cast
                                        // site (CastSpellFromHand) from TakeHasteFloatForCreatureSpell;
                                        // EnterBattlefield sets Permanent::temp_haste on the permanent it
                                        // becomes. The rollout twin is apply_one's local flag. A spell
                                        // that leaves the stack another way (Remand) takes it along.
    // ---- Real-stack trigger machinery (BreachingDragonstorm onboarding, 2026-09-03) ----
    // Cast/enter triggers are their own LIFO entries so nested chains (cascade -> free cast ->
    // cascade...) resolve in true stack order instead of ad-hoc inline special cases.
    enum class TriggerKind
    {
        None,              // not a trigger entry
        Cascade,           // one per cascade instance; pushed ABOVE the casting spell at cast
                           // time (CR 601.2i), so the exile walk + free cast resolve first
        EtbExileFreeCast,  // Breaching Dragonstorm's enter trigger (exile until nonland,
                           // may free-cast if MV <= etb_exile_free_cast_max_mv, else to hand)
        Demonstrate,       // Creative Technique's cast trigger (may copy the spell; the copy
                           // is pushed above the original and resolves first)
        ExtraTurn,         // Emrakul's "take an extra turn after this one" (one per instance)
        CastExileTargets,  // Ulamog CH's "exile two target permanents": targets chosen at PUSH
                           // (CR 603.3d), stored as m_numbers in targets[i].permanent_index
        CastDestroyTarget, // Ulamog IG's "destroy target permanent": same target storage
        Ripple,            // RIPPLE N (CR 702.60; Thrumming Stone grants 4): one per instance, pushed ABOVE
                           // the spell by PushCastTriggers; N rides `enchant_target`. Resolved by
                           // EffectHandler::ResolveRippleTrigger (SpellEffects.h "RIPPLE" decides).
        CastTeamPump,      // Decimator of the Provinces' "creatures you control get +P/+T [and trample] until
                           // end of turn" cast trigger (cast_trigger_team_pump_*), re-read off the source's
                           // definition at resolution; ResolveCastTriggerTeamPump (both worlds).
        EtbGyFreeCast      // P5 Torrential Gearhulk's enter trigger ("you may cast target instant card from your
                           // graveyard without paying its mana cost; exile it if it would go to a graveyard"): the
                           // searched recast pin (EncodeGyRecastPin) rides tutor_target. EffectHandler::
                           // ResolveEtbGyFreeCast; rollout twin = drain_etb_free_casts' kGyRecast branch.
    };
    TriggerKind         trigger_kind = TriggerKind::None;  // meaningful on EntryType::Triggered
    bool                is_copy     = false;  // demonstrate copy: resolves its payload but was
                                        // never CAST -- no cast triggers fired for it and it
                                        // ceases to exist on resolution (MoveToGraveyard skips).
                                        // (Sakashima's Protege's copy-SOURCE pick reuses
                                        // enchant_target above -- the aura/trick precedent:
                                        // m_number, -1 = searched decline, 0 = heuristic.)
    bool                cast_copy   = false;  // a CAST copy of a card (Isochron Scepter, P13 -- CR 707.12): unlike
                                        // is_copy it WAS cast (cast count, cast triggers, the duel AfterCast window
                                        // all see it), but it is still not a card, so it ceases to exist when it
                                        // leaves the stack (CR 704.5e): MoveToGraveyard and BounceTargetSpellAt skip
                                        // it. Set by EffectHandler::PushFreeCast(cast_copy = true).
    std::int16_t        storm_count = -1;     // STORM (CR 702.40a; Dragonstorm, duel-stage2-dragonstorm.md S1): the
                                        // spells cast this turn BY ANY PLAYER up to and including this one, fixed
                                        // at its cast (StormCount below, stamped by CastSpellFromHand / PushFreeCast
                                        // for a storm spell). A spell the other side casts in response to it does
                                        // not count (CR 702.40a: "spells cast before it"). -1 = not stamped (every
                                        // other spell): the resolver reads the live StormCount. In the 2 pad bytes
                                        // after the two bools (sizeof(StackEntry) unchanged -- DuelWire.cpp's assert;
                                        // carried on the wire as "storm").
    // Resolve dispatch is added in Phase 1.2 when CardDatabase provides ability implementations.
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const StackEntry&) const = default;
};

// MANA-PAYMENT ROLLBACK ledger (MTG_PAY_ROLLBACK; src/ai/PayRollback.h): this turn's committed
// payment taps, so a later same-turn line short of a colour can re-pay one earlier pip from another
// source. On the STATE rather than thread-local so every rollout branch and the executor carry their
// own copy in lockstep. Stamped by (turn, player); ~110 bytes; written only with the lever on except
// the untap-effect flag, which the untap effects always set (one store).
struct PayRollbackLedger
{
    struct Entry { int source_num = 0; signed char produced = -1; bool generic = false;
                   bool operator==(const Entry&) const = default; };
    static constexpr int kMax = 12;
    Entry       e[kMax];
    signed char n            = 0;
    signed char player       = -1;
    signed char rollbacks    = 0;       // rescues fired this turn (capped at one)
    bool        untap_effect = false;   // an untap EFFECT fired this turn: a retroactive re-pay is unsound
    int         turn         = -1;
    void Stamp(int t, int p)
    { if (t != turn || p != player) { n = 0; turn = t; player = static_cast<signed char>(p); rollbacks = 0; untap_effect = false; } }
    void Push(int t, int p, int num, int col, bool gen)
    { Stamp(t, p); if (n < kMax) { e[n].source_num = num; e[n].produced = static_cast<signed char>(col); e[n].generic = gen; ++n; } }
    void NoteUntapEffect(int t, int p) { Stamp(t, p); untap_effect = true; }
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const PayRollbackLedger&) const = default;
};

struct IncineratorDamageTrigger
{
    Card source;
    int controller = 0;
    int damaged_player = 1;
    int amount = 0;
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const IncineratorDamageTrigger&) const = default;
};

// ---- RIPPLE CHAIN SCRIPT (Thrumming Stone; Shadowborn INT-3, 2026-11-03) -----------------------------
// The searched answers to a ripple chain's choices, stamped by the HARD cast that starts the chain (its
// Action::ripple_* pins, carried by CastRiders into AIEngine::CastSpellFromHand and the rollout's
// apply_one) and read by the shared resolvers in SpellEffects.h ("RIPPLE") at every trigger of that
// chain, in BOTH worlds and in the same resolution order. Semantics and the soundness proofs of the two
// folds the encoding relies on are at RippleScript's readers (SpellEffects.h). Consumed within the turn;
// cleared at both untap sites. Never folded into a state key: every field is re-stamped by the next hard
// cast before anything reads it, EXCEPT the per-name budget an F1 name carries across its own adjacent
// copies (kRippleContinue) -- and a continue cast whose budget was not stamped this turn reads 0 reveals,
// never the playout policy, so two states differing only here differ only in a duplicate plan's play.
struct RippleScript
{
    InternedName  name;                 // the spell NAME the script belongs to (empty = none stamped)
    std::int8_t   reveals     = -1;     // F1 names: reveals left in the per-name budget
    std::int8_t   take_cap    = -1;     // take-dominated (Apostle-class) matches still allowed; -1 = all
    std::uint8_t  decline     = 0;      // searched-match DECLINE bits, by match ordinal
    std::uint8_t  match_ord   = 0;      // next searched-match ordinal
    std::uint8_t  mask        = 0;      // non-F1 names: DON'T-REVEAL bits over the fanned triggers
    std::uint8_t  fan_ord     = 0;      // next fanned-trigger ordinal
    std::uint8_t  tutor_ord   = 0;      // next free-tutor ordinal
    std::uint8_t  sac_ord     = 0;      // next free-sacrifice ordinal
    std::uint16_t free_tutor  = 0;      // packed 4-bit (rank+1) per free tutor ordinal; 0 = unpinned
    std::uint16_t free_victim = 0;      // packed 4-bit (rank+1) per free sacrifice ordinal; 0 = unpinned
    bool          pinned      = false;  // a plan pin drives this script (false = the playout policy)
    bool          per_name    = false;  // F1: the reveal budget/caps persist across same-name casts
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const RippleScript&) const = default;
};

// Plan::attack_put_choice / GameState::scripted_attack_put: the TUCK bit of a positive pin (Ilharg's death "may" for
// the legend-rule loser the put makes, Boars I5b item 3). Card numbers stay far below it (a deck is ~60-100 cards).
constexpr int kAttackPutTuckBit = 0x2000;
// ...and the KEEP-NEW bit (CR 704.5j, Boars I5b item 4): putting a legendary card beside a same-name permanent makes a
// legend-rule choice. Set = keep the PUT copy (the older one dies); a positive pin without it = keep the OLDER copy.
// Both explicit; the search fans the keep-new twin only where the put makes a same-name group. Still < INT16_MAX.
constexpr int kAttackPutKeepNewBit = 0x4000;

// True while the mana-payment BACKTRACKER is speculatively tapping sources (TapSpeculationScope, SpellEffects.h). Moved
// here from SpellEffects.h (WP7) so GameState's own duel life recorder below can skip phantom taps; same definition.
inline thread_local bool g_tap_speculating = false;

// DUEL STRUCTURED LIFE (WP7 / G9, docs/design/duel-audit-round2.md R2-25, R2-6). In a duel each side's REAL state holds
// the other side as player 1. Its life changes there used to cross as ONE raw delta, so the owner's lifegain chain
// (Tamanoa -> Rhox Faithmender -> Vito / Dina), its lifegain watchers (Pridemate, Archangel of Thune, Heliod) and its
// damage replacements (Purity, Elderscale Wurm's floor) never saw them. The real state now RECORDS each event that
// touches player 1 (a damage to it, a gain by it, damage dealt by one of ITS noncreature sources -- a Manabarbs or
// Spellshock projection hitting the active side), and duel::Diff carries the events, so duel::Apply replays them in the
// owner's state through the owner's own primitives (GainLife, the damage replacements, Tamanoa).
// Recorded ONLY into the state g_duel_life_real points at (the duel driver's real state, on its own thread): every
// search copy, rollout and goldfish / control game has a different address or a null pointer, so nothing is recorded
// there and their GameState::duel_life stays empty (no allocation, byte-identical play). Speculative payment taps
// (g_tap_speculating) are skipped. Whatever the events do not cover still crosses as the raw remainder.
struct GameState;
inline thread_local const GameState* g_duel_life_real = nullptr;
struct DuelLifeEv
{
    enum Kind : std::uint8_t { Damage = 1,      // damage dealt TO player 1 (the owner)
                               Gain = 2,        // player 1 gained life (lifelink of its blocker, an opponent-gain)
                               SourceDealt = 3, // a NONCREATURE source player 1 controls dealt damage (Tamanoa)
                               // S10FIX-RULES item 1 (event ORDER): ORDER MARKERS, never replayed and never sent (the
                               // duel Diff strips them, duel::LifeEventOrder). BfSnap (amount = n) heads the n BfNum
                               // entries after it (amount = a projection number): player 1's projections on this
                               // battlefield when the NEXT real event happened. Written by NoteDuelLife only when the
                               // set differs from the last snapshot, so the Diff can tell which of the owner's
                               // permanents left BEFORE a damage (an Image-Elderscale sacrificed in main 1 no longer
                               // floors the combat damage after it) and send that removal ahead of the damage.
                               BfSnap = 4,
                               BfNum = 5
    };
    static constexpr std::uint8_t kCombat = 1;         // Damage: combat damage (Purity prevents noncombat only)
    static constexpr std::uint8_t kUnpreventable = 2;  // Damage: "damage can't be prevented" this turn (Skullcrack)
    std::uint8_t kind = 0;
    std::uint8_t flags = 0;
    std::int32_t amount = 0;
    bool operator==(const DuelLifeEv&) const = default;
};

struct GameState
{
    bool deck_tracks_noncombat_damage = false;
    // ---- SHADOWBORN INT-2 deck constants (StampDeckTraits), in the 3-byte hole after the bool above
    // (gdb ptype /o, 2026-11-03). DEFAULT TRUE: an unstamped GameState (the scenario harness) keeps the
    // walks / folds; a stamped deck without the card gets false and stays byte-identical. Never folded.
    //   deck_has_morbid        -- a card READS GameState::creature_died_this_turn (Reaper from the
    //                             Abyss): gates that flag's fold into the state keys.
    //   deck_has_count_anthem  -- a tiered creature-count anthem (Jetmir): gates ComputeLordBonus'
    //                             count pass and the keyword-grant scans for callers without a prefilter.
    //   deck_has_demon_triggers-- Overlord's upkeep sacrifice / Reaper's end-step destroy / Sire's
    //                             end-step discard: gates the three shared trigger walks and the
    //                             Plan::demon_trigger_choice axis.
    bool deck_has_morbid         = true;
    bool deck_has_revolt         = true; // Fatal Push can read a permanent leaving under our control
    bool deck_has_count_anthem   = true;
    bool deck_has_demon_triggers = true;
    std::array<int, 2> noncombat_damage_received_this_turn{};
    std::vector<IncineratorDamageTrigger> pending_incinerator_damage;
    int noncombat_trigger_depth = 0;
    // CARDS4 Jaya, Fiery Negotiator -2: the card number of the opposing creature marked THIS TURN ("whenever you attack
    // this turn, Jaya deals damage equal to the number of attacking creatures to that creature"); 0 = none. Set by the
    // ability (ApplyLoyaltyAbility), read at each declare-attackers step (FireJayaAttackMark, both worlds), cleared at
    // every untap step (GameEngine::UntapStep + SimulateEndAndStartNextTurn). FUTURE-DETERMINING within the turn: folded
    // value-gated (nonzero only) in dominance::Build() and BuildSimKey. Fills the 4-byte hole before `players`
    // (-Wpadded, 2026-12-28): sizeof(GameState) does not move. One mark: a second -2 the same turn (only after the
    // first Jaya left, legend rule) replaces it -- disclosed.
    int jaya_attack_mark = 0;

    std::array<Player, 2>    players;
    // 2HG's SECOND opponent head (USER 2026-11-17: "there should technically be two and they should
    // both play"). players[1] is the head every opponent-zone effect addresses (mill, Surgical, forced
    // draws: "mill should just target one opponent, probably the one that has cheaper cards in deck");
    // this head only develops lands: one draw and one leftmost land per notional turn, cleanup to
    // seven, its lands entering under controller 1 beside head 1's (the team's board). Empty unless
    // opponent2_slot != kNoOpponentSlot (core/OpponentDeck.h). Nothing else reads these zones.
    std::vector<Card>        opponent2_hand;
    Library                  opponent2_library;
    PayRollbackLedger        pay_ledger;
    int                      active_player_index   = 0;
    int                      priority_player_index = 0;
    Phase                    phase                 = Phase::Beginning;
    Step                     step                  = Step::Untap;
    std::vector<StackEntry>  stack;
    std::vector<Permanent>   battlefield;
    std::vector<Card>        exile;
    // Per-copy id for TOKENS (Stage 6 directive, analysis-Mirrorwing Dragon.md): deck cards carry
    // 1..60 from deck setup; tokens draw unique ids from this counter (base 1000 keeps provenance
    // obvious) at every shared creation helper. Identity is what lets a token be a trick TARGET
    // (enchant_target rides m_number), a distinct sac source (multiple Treasures crackable in one
    // plan -- the old shared id 0 collapsed them to one), and an addressable viewer choice. The
    // counter lives on the state so search branches fork it: the same line assigns the same ids in
    // the rollout and the executor (lockstep by construction).
    // The base, NAMED, because it is also a PREDICATE: `m_number >= kFirstTokenNumber` is how a
    // bare Card (one that has left the battlefield and lost Permanent::is_token) is known to be a
    // token. Several sites already open-code `>= 1000` for exactly that; DescendedThisTurn needs it
    // because tokens DO reach the graveyard vector at the unguarded sacrifice sites -- see the note
    // on that function. Exact in both directions by construction: every creation helper draws from
    // this counter, and deck cards are numbered 1..N (N ~= 75 with a sideboard).
    static constexpr int     kFirstTokenNumber     = 1000;
    int                      next_token_number     = kFirstTokenNumber;
    // Per-copy id for the passive opponent's SCHEDULED SPAWNS (the "1/1 Creature" bodies made at
    // GameEngine's turn start and by the rollout's twin), from this base up (2026-09-16). They used
    // to share id 0 -- "never targeted" -- but a blink outlet targets ANY creature: with a shared id
    // every such plan applied to the FIRST spawn whatever it promised, and the viewer printed them
    // all as "#0". A base of their own so the token ids above are untouched; both spawn sites draw
    // from it in the same order (lockstep). Orchard Spirits are real tokens and use the counter above.
    static constexpr int     kFirstOppSpawnNumber  = 500000;   // a spawn is a TOKEN (is_token is not set on it)
    // DUEL PROJECTIONS (src/duel/DuelChannel.h kProjBase) are numbered from here: the other side's permanents, mirrored.
    // A projection is a token exactly when its owner's permanent is one (Permanent::is_token is copied), so it must NOT
    // read as a spawn: before 2026-12-04 the ">= kFirstOppSpawnNumber" token tests made every projection "cease to
    // exist" when exiled or bounced, and the duel channel then crossed a Parallax Wave exile / a bounce as a DESTROY
    // (dies triggers in the owner's state: Worldspine Wurm's three 5/5s). Goldfish and control states hold no number
    // this high (spawns stay far below it), so the narrowing is inert there.
    static constexpr int     kDuelProjectionBase   = 700000;
    static constexpr bool    IsSpawnNumber(int n) { return n >= kFirstOppSpawnNumber && n < kDuelProjectionBase; }
    int                      next_opp_spawn_number = kFirstOppSpawnNumber;
    int                      consecutive_passes           = 0;
    int                      turn_number                  = 0;
    bool                     player_lost_on_draw          = false;
    // PROVEN NO-WIN (USER 2026-10-02: "at that point we are done and can finish"). Set by
    // AIEngine::TakeTurn when a complete, untruncated full-line search covered every turn through
    // max_turns and found no win: nothing later in the game can be learned that the search has not
    // already refuted, so the game loop ends it as a no-win after this turn instead of re-searching
    // (and running the fallback lookahead) every remaining turn. See GameEngine::PlayOutFrom.
    bool                     proven_no_win                = false;
    bool                     opponent_lost_life_this_turn = false;
    // NEEDLE DROP ("any target that was dealt damage this turn"): was player i DEALT DAMAGE this turn --
    // combat or noncombat, never a bare life loss or a life payment (opponent_lost_life_this_turn above
    // counts both, so it cannot answer this). Index 1 is the opposing TEAM in 2HG: the heads share one
    // life pool, so a hit on either head is outcome-identical to a hit on the other. Written at every
    // damage-to-a-player site through MarkPlayerDealtDamage (unconditionally -- a bool store), cleared at
    // BOTH untap sites (GameEngine::UntapStep, TurnSolver::SimulateEndAndStartNextTurn; the
    // creature_died_this_turn pattern). FUTURE-DETERMINING within the turn for a deck holding a reader
    // (it decides Needle Drop's legal targets), so it is folded into dominance::Build and BuildSimKey
    // when TRUE and deck_reads_damage_dealt is set; every other deck keeps its exact key.
    //
    // TWO BITS per player (uint8, not bool, so every snapshot / restore that copies the array carries both):
    //   bit 0 (kDealtDamage)          -- dealt damage this turn, combat or noncombat (Needle Drop's target test;
    //                                    every reader tests the value as a bool, which is this bit or more);
    //   bit 1 (kDealtNoncombatDamage) -- dealt NONCOMBAT damage this turn. Written ONLY while
    //                                    deck_m2_tracks_noncombat is set (a provider's main-2 rule reads it:
    //                                    1 Drop Burn's "Needle Drop / Skewer go to main 2 only when combat is the
    //                                    only damage source", USER 2026-11-18), so every other deck never sets
    //                                    it and keeps its exact keys. The two combat-damage sites (Combat.cpp)
    //                                    and DamageEvents' combat path pass combat=true; every other site is a
    //                                    noncombat source (spells, ETBs, activations, triggers).
    static constexpr std::uint8_t kDealtDamage          = 1;
    static constexpr std::uint8_t kDealtNoncombatDamage = 2;
    std::array<std::uint8_t, 2> player_dealt_damage_this_turn{};
    // Deck constant (StampDeckTraits): the list holds a card with
    // CardParams::target_dealt_damage_this_turn. Gates the folds above. DEFAULT TRUE (an unstamped
    // GameState -- the scenario harness -- keeps the fold, the only-err-true rule). Never folded.
    bool                     deck_reads_damage_dealt = true;
    // Deck constant (StampDeckTraits, once the provider is attached): the deck's provider has a main-2 rule
    // that reads kDealtNoncombatDamage (DecisionProvider::Main2RuleReadsNoncombatDamage). DEFAULT FALSE: an
    // unstamped state never writes the bit, so such a rule reads "combat only" and ADMITS (the widening
    // direction). Never folded (a deck constant).
    bool                     deck_m2_tracks_noncombat = false;
    void MarkPlayerDealtDamage(int player, int amount, bool combat = false)
    {
        // A ChosenTarget's 2HG second head arrives as index 2: the same opposing team (index 1).
        if (amount > 0 && player >= 0)
        {
            std::uint8_t& b = player_dealt_damage_this_turn[player == 0 ? 0 : 1];
            b |= kDealtDamage;
            if (!combat && deck_m2_tracks_noncombat) { b |= kDealtNoncombatDamage; }
            // WP7: a damage to the duel's other side (player 1), recorded in the duel driver's real state only.
            if (player >= 1 && this == g_duel_life_real)
            {
                NoteDuelLife(DuelLifeEv::Damage, amount,
                             static_cast<std::uint8_t>((combat ? DuelLifeEv::kCombat : 0)
                                                       | (damage_cant_be_prevented_this_turn ? DuelLifeEv::kUnpreventable : 0)));
            }
        }
    }
    bool PlayerDealtNoncombatDamage(int player) const
    { return (player_dealt_damage_this_turn[player == 0 ? 0 : 1] & kDealtNoncombatDamage) != 0; }
    // Archive Trap: an opponent actually searched their own library this turn.
    // Searching the opponent's library ourselves (Surgical Extraction) does not qualify.
    bool                     opponent_searched_library_this_turn = false;
    // Hedron Crab target-player trigger ordinal modulo four this turn.
    // Selects the next bit of the searched periodic target policy.
    std::uint8_t             hedron_mill_trigger_ordinal = 0;
    bool                     permanent_left_under_control_this_turn = false; // Fatal Push revolt
    // MORBID: "if a creature died this turn" (Reaper from the Abyss). Set in OnCreatureDies for a
    // dying CREATURE of either side (sacrifice costs, destroy, SBA, tokens included -- CR 700.4);
    // cleared at BOTH untap sites (GameEngine::UntapStep, TurnSolver::SimulateEndAndStartNextTurn).
    // No reader yet (INT-2's Reaper adds one, and with it the state-key folds a reader needs);
    // until then it is write-only, so it changes no decision.
    bool                     creature_died_this_turn      = false;
    // Kami of False Hope: "Prevent all combat damage that would be dealt this turn." Set by the sac
    // payload (ApplySacCreatureOutlet, both worlds); cleared at BOTH untap sites (GameEngine::UntapStep,
    // TurnSolver::SimulateEndAndStartNextTurn), the creature_died_this_turn pattern. While set,
    // ResolveCombatDamage deals no combat damage and the search's attack projections read 0.
    // FUTURE-DETERMINING within the turn (it blanks this turn's combat), so it is folded into
    // dominance::Build and BuildSimKey when TRUE. Never set for any deck without the card.
    bool                     combat_damage_prevented_this_turn = false;
    // Was the opponent DEALT a library (and an opening hand)? See core/OpponentDeck.h. Stamped by
    // opponentdeck::Deal during setup, for a deck that touches the opponent's zones or observes
    // its land development -- every deck since 2026-11-17 except on a legacy replay.
    //
    // THIS FLAG IS THE DECK-OUT GATE, and it is not optional. `players[1].library` is EMPTY, not
    // absent, on an ungated deck -- so the obvious test `Opponent().library.empty()` is TRUE on turn
    // 0 and would hand out a spurious instant win in every game of every deck. Never test emptiness
    // without this flag; use OpponentHasLost() below, which does it for you.
    bool                     opponent_library_dealt       = false;
    // The passive opponent plays the first land in hand on its simplified turns. Every deck since
    // 2026-11-17 (USER); false only on a --legacy-passive-opponent-lands replay.
    bool                     opponent_plays_lands         = false;
    // The OPPONENT's own shuffle ordinal (ShuffleAfterSearch with controller 1), kept apart from
    // search_count so the opponent cracking a fetch cannot shift the ordinal of OUR later
    // reshuffles -- the same independence opponentdeck::Deal's salted seed buys for the opening.
    // Used only while opponent_plays_lands (a legacy replay keeps the shared ordinal it was
    // recorded under). Future-determining for the opponent's library order: folded in
    // dominance::Build() and RouteSig, value-gated (nonzero only after an opponent shuffle).
    std::uint8_t             opponent_search_count        = 0;
    // REPLAY ONLY (--legacy-shared-shuffle-ordinal / batch "legacy_shared_shuffle_ordinal"): the
    // opponent's shuffles use, and bump, the SHARED search_count -- the consumption every reference
    // recorded before the own-ordinal change was played under. A reference without the
    // `opponent_shuffle_ordinal` stamp is replayed with it. Per-game constant, set at setup, never
    // changed by play, so it needs no fold (two states of one game always agree on it).
    bool                     legacy_shared_shuffle_ordinal = false;
    // Pool slots (core/OpponentDeckPool.h) of the dealt opponent lists: players[1]'s, and 2HG's second
    // head's (kNoOpponentSlot when there is none). Set only by opponentdeck::Deal.
    std::uint8_t             opponent_slot                = 0;
    std::uint8_t             opponent2_slot               = 0xFF;
    std::uint8_t             opponent2_search_count       = 0;
    // Does any card of this deck read the opponent's LIBRARY or HAND contents (mill, exile-from-top,
    // forced draws, Surgical, Tasha)? Only then is players[1]'s library future-determining beyond its
    // size and shuffle ordinal (nothing else can change it), so only then does dominance::Build fold it
    // card by card. A deck constant (SetupGame / the scenario harness).
    bool                     opponent_library_read        = false;
    // The opponent was asked to draw from an empty library (CR 104.3c). Set by the simulated
    // opponent draw at the END of our turn -- which is also WHY the win turn for a deck-out is OUR
    // turn number and not the next one: their simplified turn has no player-controlled main phase,
    // so on the user's instruction (2026-09-02) the game is over as of our last turn.
    bool                     opponent_decked              = false;
    // ALTERNATE WIN BY EFFECT (CR 104.2b: "an effect may state that a player wins the game"):
    // Maze's End's "If you control ten or more Gates with different names, you win the game." Set
    // at the resolution that wins; folded into OpponentHasLost / dmgev::OpponentLostRaw (so the
    // executor, the plan loops and the rollout see the same win), into dominance::Build and
    // BuildSimKey (a won state never merges with an unwon one), and printed as "alt_win" in the
    // game JSON. Win turn = the turn it resolves (our turn). False for every deck without such a card.
    bool                     won_by_effect                = false;
    bool                     players_cant_gain_life_this_turn = false;
    bool                     damage_cant_be_prevented_this_turn = false;
    // RANGER-CAPTAIN OF EOS's sacrifice (WP10d, duel only): "Your opponents can't cast noncreature spells this turn",
    // set in the ACTIVE side's state by the other side's response (ai/duel OpponentResponses). Read where a spell's
    // cost is priced (ManaPayment.cpp CtrlInjectSpellTax: a noncreature spell becomes unpayable), so the search and the
    // executor see the lock alike; reset at the untap step with the two flags above (GameEngine::UntapStep and the
    // search's turn advance, lockstep). False in every goldfish, control and mulligan game.
    bool                     noncreature_cast_lock = false;
    // DUEL HEXCATCHER IN THE OWN-TURN SEARCH (docs/design/duel-handoff.md cand11-fix): stamped true on every duel side's
    // state by PrepareDuelState (the temporary lever MTG_DUEL_HEX_SEARCH is deleted: it gated a modelling capability, not
    // a narrowing -- "Delete, don't lever."). The search's cast (TurnSolver apply_one) models the other side's PUBLIC
    // Vodalian Hexcatcher ("Sacrifice a Merfolk: Counter target noncreature spell unless its controller pays {1}"): a
    // noncreature spell of ours resolves when we can still pay {1} after paying for it (the other side never counters
    // then: we would pay, and it would lose the Merfolk for nothing -- its response menu's own rule), and is countered
    // (graveyard; the other side sacrifices a Merfolk) when we cannot. Rules-correct: no extra cost, the {1} stays ours
    // to spend later in the turn. The executor never applies it (the real counter is the other side's after-cast
    // window). It removes no option -- every cast is still offered, only its predicted outcome is the real one, so a line
    // that keeps {1} up is findable -- and it reads only public information (a Hexcatcher on the other side's
    // battlefield, never its hand). False outside duels.
    bool                     duel_hex_search = false;
    // The Vodalian Hexcatchers the opponent's FORECAST added to this lookahead line (duel::DevelopTo, saturating): the
    // counter model above reads only a Hexcatcher that is really on the other side's battlefield, never one the
    // forecast predicts from its determinised hidden hand (cand11-fix HEX trace e143_g02: EE re-planned its T2 land
    // around a Hexcatcher that did not exist yet). 0 in every real state; never folded into a key.
    std::uint8_t             duel_fc_hex = 0;
    // SCREAMING NEMESIS (2026-11-17): "If a player is dealt damage this way, they can't gain life for
    // the rest of the game." A per-PLAYER, rest-of-game designation: bit p = players[p] can't gain
    // life. Set only by the damage-reflection pipeline (core/DamageReflection.h) when a
    // reflect_player_cant_gain_life trigger deals damage to that player; never reset (it outlives the
    // creature, rulings). Read by GainLife and OpponentGainsLife. Kept HERE rather than on Player (the
    // design's first sketch) because this 1-byte hole after the bool above holds it with no size
    // change for either struct (gdb ptype /o, 2026-11-17). GAME STATE, future-determining: folded into
    // the state keys only when nonzero, so it is 0 -- and byte-identical -- for every other deck.
    std::uint8_t             cant_gain_life_rest_of_game_mask = 0;
    // P3 (control decks, 2026-12-25): THIS TURN's per-player locks -- "can't lose life", "can't lose the game",
    // "can't win the game", "has hexproof" -- two bits each (bit p = players[p]; a 2HG second head is the team, index
    // 1). Everybody Lives! sets all eight ("Players can't lose life this turn and players can't lose the game or win
    // the game this turn"; "Players gain hexproof until end of turn"); the decomposition is per player so Angel's
    // Grace / Platinum Angel / Teferi's Protection-shaped cards can reuse it. Read through the helpers after
    // OpponentHasLost below (LoseLife, CanPayLifeNow, PlayerCantLoseGameNow, PlayerHexproofNow); reset at BOTH untap
    // sites (GameEngine::UntapStep, TurnSolver::SimulateEndAndStartNextTurn) with players_cant_gain_life_this_turn,
    // its template. FUTURE-DETERMINING within the turn: folded into dominance::Build and BuildSimKey when nonzero, so
    // it is 0 -- and every key byte-identical -- for every deck without such a card.
    static constexpr std::uint8_t kLockNoLifeLoss = 0x01;   // << player
    static constexpr std::uint8_t kLockNoLose     = 0x04;   // << player
    static constexpr std::uint8_t kLockNoWin      = 0x10;   // << player
    static constexpr std::uint8_t kLockHexproof   = 0x40;   // << player
    std::uint8_t             turn_player_locks            = 0;
    // P24 (control decks batch 5, Veil of Summer): THIS TURN's second per-player lock byte, beside turn_player_locks
    // (full). kLock2Uncounterable << LifeLockBit(p): "Spells you control can't be countered this turn" -- a
    // rule-modifying effect, so it covers p's spells already on the stack AND those cast later this turn; read only
    // through SpellUncounterableNow (core/Uncounterable.h). Reset with turn_player_locks at BOTH untap sites. In the
    // 1-byte hole after turn_player_locks (the int16 below is 2-aligned: COMPUTED from the member list, not measured --
    // sizeof(GameState) should not move for this byte; the integrator confirms with gdb ptype /o). FUTURE-DETERMINING
    // within the turn: folded into dominance::Build and BuildSimKey when nonzero -- 0, byte-identical, elsewhere.
    static constexpr std::uint8_t kLock2Uncounterable = 0x01;   // << player
    std::uint8_t             turn_player_locks2           = 0;
    // SEARCHED DEMON-TRIGGER PIN (Plan::demon_trigger_choice; Shadowborn INT-2), in the 2-byte hole
    // after this bool (gdb ptype /o, 2026-11-03). PACKED: bits 0-7 = Reaper from the Abyss's end-step
    // destroy TARGET (kDemonPinBits per trigger ordinal), bits 8-15 = Abhorrent Overlord's upkeep
    // sacrifice VICTIM; each a RANK into that trigger's resolution-time class list (clamped); -1 =
    // unpinned (every trigger takes its list's front). Written by the turn's plan apply
    // (WritePostApplyStatePins, both worlds). The END STEP consumes + clears the low byte; the NEXT
    // UPKEEP consumes + clears the whole field -- so the Overlord half SURVIVES the turn boundary.
    // FUTURE-DETERMINING: folded value-gated in dominance::Build(), BuildDedupKey's pending pins and
    // the sim key.
    std::int16_t             scripted_demon_trigger       = -1;
    // "Infinite life" marker (USER feature, 2026-09-04; redesigned on USER review 2026-09-05):
    // the TURN a demonstrated unbounded lifegain loop was first proven, -1 = never. NOT a win --
    // the game plays on to the actual kill (the metric counts kills only; the loop's outlet
    // bodies grow so large the kill usually lands the same turn or the next). Reported
    // separately by the runner, and used by the search as a TIEBREAK below the win turn
    // (leafeval::Quantity -- "if they can't find a win, prioritize lines that gain infinite
    // life"). EXECUTION-VERIFIED, never pattern-matched: stamped inside ApplySacCreatureOutlet
    // (both worlds, lockstep) the moment a FREE sac outlet sacrifices a persist creature with
    // an ETB lifegain and the body RETURNS CLEAN (no -1/-1 counter -- Melira/Vizier active).
    // That one iteration changed nothing but our life total, so it can repeat without bound.
    // Stays -1 for every deck without the loop -> byte-identical elsewhere (every reader gates
    // on >= 0).
    int                      inf_life_turn                = -1;
    // Can anything in this game ever stamp inf_life_turn? Its one setter (ApplySacCreatureOutlet)
    // needs a persist creature with an ETB lifegain, so a decklist (main + sideboard) without one
    // cannot. Stamped by GoldFishRunner's setup beside dmg_events_armed; the default is the
    // CONSERVATIVE answer (true), so an entry point that never stamps it loses nothing but the
    // MTG_LA_TIE_PRUNE shortcut that reads it.
    bool                     inf_life_possible            = true;
    // BLOODGHAST'S OPPONENT-LIFE CONDITIONAL HASTE (CardParams::haste_if_opp_life_at_most; Vampires A2
    // 2026-10-18): the deck_has_* presence-gate family -- RefreshOppLifeHaste's beginning-of-combat
    // battlefield walk (both worlds) runs only while this is set, so a clear bit PROVES the walk finds
    // no such permanent. DEFAULT TRUE == walk (an unstamped GameState keeps it), the only-err-true rule.
    // Placed HERE, in the padding after inf_life_possible (the deck_has_* run before m_provider has no
    // room left: a bool there cost sizeof(GameState) +8, measured), so sizeof(GameState) does not move.
    // A deck constant: never folded into any key.
    bool                     deck_has_cond_haste          = true;
    // MADNESS (Vampires A1, 2026-10-18): the deck (main + sideboard) carries a card with its own
    // madness_cost or a grants_madness_creature_subtype granter (Falkenrath Gorger). The deck_has_*
    // presence-gate family: DiscardCardFromHand's MadnessCostsFor lookup + battlefield walk runs only
    // while this is set, so a clear bit PROVES no discard can be a madness discard. DEFAULT TRUE (an
    // unstamped GameState keeps checking -- the only-err-true rule). In the same padding as the bit
    // above (sizeof(GameState) unchanged). A deck constant: never folded into any key.
    bool                     deck_has_madness             = true;
    // VAMPIRES B (2026-10-18), same padding, same deck_has_* contract (DEFAULT TRUE == scan; a clear bit
    // PROVES the scan finds nothing): deck_has_transform -- a card with an ACTIVATED transform
    // (CardParams::transform_back_name / transform_front_name: Bloodline Keeper // Lord of Lineage), gating
    // the in-combat transform window, its axis fan and its projection; deck_has_tap_steal -- a card with
    // Captivating Vampire's "tap N untapped X: gain control" (CardParams::steal_tap_count), gating the
    // hand-source steal scan. Deck constants: never folded into any key.
    bool                     deck_has_transform           = true;
    bool                     deck_has_tap_steal           = true;
    // MORAUG, FURY OF AKOUM (2026-10-23), in the same padding (sizeof(GameState) unchanged):
    //   deck_has_extra_combat -- DECK CONSTANT (StampDeckTraits): the list holds a landfall_additional_combat
    //     or attack_count_team_power card. Gates the rollout's faithful phase stamps (Combat / Ending /
    //     Beginning -- the intervening "if it's your main phase" reads GameState::phase) and the per-attack
    //     count (Permanent::NoteAttackDeclared). DEFAULT FALSE: an unstamped state behaves exactly as before
    //     (it neither counts attacks nor queues a combat -- the watcher's queue below is gated on it too).
    //   pending_extra_combats -- the ADDITIONAL COMBATS queued by this main phase's landfall triggers and not
    //     yet run. FUTURE-DETERMINING and flips mid-turn: folded value-gated into the sim key and the dominance
    //     key. Drained by the combat that follows the main phase (the main-1 queue before the regular combat,
    //     the main-2 queue before the end step), so it is 0 at every turn boundary. Saturates at 255.
    bool                     deck_has_extra_combat        = false;
    std::uint8_t             pending_extra_combats        = 0;
    // Deck stamp (StampDeckTraits): does anything in this deck read our LIFE TOTAL (not the gain
    // events)? Serra Ascendant's life_threshold_pump_life, a life-above-start anthem, a
    // life-above-start activation restriction, Ajani, Strength of the Pride's 0. Life persists across
    // turns, so a gain now feeds such a card cast LATER -- which is why this is a deck stamp and not a
    // board scan. Read only by SacOutletLifegainRead, to keep a self-only lifegain sac outlet (Martyr
    // of Sands, Brindle Boar) on the autonomous menu. DEFAULT TRUE, the safe direction for a gate that
    // only ever keeps an option open: a path that builds a GameState without stamping traits (the
    // scenario harness) keeps the outlet. Placed in the last byte of the padding after
    // pending_extra_combats (sizeof(GameState) unchanged, measured). A deck constant: never folded.
    bool                     deck_reads_life_total = true;
    // ON-DEMAND SAC-FOR-MANA (Lotus Bloom, Lake of the Dead; USER 2026-11-04: *"Lotus bloom should be
    // sacrificed on demand by the mana system. not a direct activation."*). DECK CONSTANT
    // (StampDeckTraits): the mainboard holds an IsOnDemandSacDef card, so the PAYER cracks it when a cost
    // cannot be paid without it and the plan enumerator emits no SacForMana action for it. DEFAULT TRUE
    // (an unstamped state -- the scenario harness -- runs the on-demand route, which every apply world
    // reads off the same state, so lockstep holds either way); a FALSE stamp is what keeps a deck with no
    // such card off the payer's extra board scan. A deck constant: never folded.
    bool                     deck_has_ondemand_sac = true;
    // A searched payment policy for the current main-phase line. When set, the next eligible
    // outermost payment may crack a Lake of the Dead before paying its own bill. The payer
    // consumes the pin only after a successful crack; it survives a draw breakpoint.
    bool                     scripted_early_ondemand_crack = false;
    // EXTRA TURNS (Emrakul, the Aeons Torn -- CardParams::cast_trigger_extra_turns; Unpredictable Cyclone
    // phase 2, 2026-10-27). USER RULING 2026-10-26: *"Importantly, extra turns do not count toward the
    // turn count."* So `turn_number` stays the ROUND (how many turns the opponent has been given; every
    // win-turn, cutoff, horizon and max_turns read is in rounds and needs no edit), and an extra turn
    // does NOT advance it. The fields:
    //   pending_extra_turns -- extra turns granted (a resolved cast trigger) and not yet taken. Consumed
    //     one per turn transition (GameEngine::RunTurnFrom / TurnSolver's SimulateEndAndStartNextTurn,
    //     lockstep). FUTURE-DETERMINING: folded value-gated into the sim key and the dominance key.
    //   extra_turns_taken -- extra turns begun so far this game. TurnSeq() below = turns taken.
    //   in_extra_turn -- the CURRENT turn is an extra turn (the opponent took no turn before it: no
    //     notional draw, no scheduled spawn). Display (viewer "Turn N (extra k)") + the spawn gate.
    //   deck_has_extra_turn -- DECK CONSTANT (StampDeckTraits): the mainboard holds a
    //     cast_trigger_extra_turns card. Gates the TurnSeq key fold and switches OFF the turn-edge prunes
    //     that assume "the next turn is round+1" (FslEdgeNoReach, the rollout kill-only turn, the winless
    //     certificate, the edge-tail elides). DEFAULT FALSE: every other deck keeps them.
    // Every other deck: pending == extra_turns_taken == 0 forever, so TurnSeq() == turn_number and every
    // site moved to TurnSeq() is byte-identical by construction.
    bool                     deck_has_extra_turn          = false;
    bool                     deck_has_miracle             = false;
    bool                     deck_has_empty_hand_draw_replacement = false;
    std::uint16_t            gy_self_cast_epoch = 0;
    bool                     deck_has_self_gy_cast = false;
    // -1 = unpinned playout; 0 = decline; 1 = cast if payable.
    std::int8_t              scripted_miracle_choice      = -1;
    bool                     in_extra_turn                = false;
    std::uint8_t             pending_extra_turns          = 0;
    std::uint8_t             extra_turns_taken            = 0;
    // FREE TURNS (see the block after pending_opponent_extra_turns). sizeof(GameState) +8 (Dominance.h).
    bool                     pending_free_turn            = false;
    bool                     in_free_turn                 = false;
    bool                     deck_has_free_turn           = false;
    // DECK CONSTANT (StampDeckTraits): deck_has_free_turn AND the deck's cards cannot touch the opponent's hand or
    // library (GoldFishRunner::DeckLockNeedsLandStrip) -- the precondition of the reachable-lock certificate
    // (freeturn::FreeTurnMayFollow, MTG_FREE_TURN_REACH). Never folded.
    bool                     deck_free_turn_hand_intact   = false;
    std::uint8_t             free_turns_taken             = 0;
    // MTG_FREE_TURN_SIRE_FAIR (core/FreeTurns.h NoteSireBeforeDiscard): the opponent's hand held, just before Sire's
    // discard at its end step, a nonland permanent it could have cast -- the lock check of that turn does not hold. Set and
    // consumed inside one opponent turn (like pending_free_turn): never live at a search node, never folded.
    bool                     sire_lock_veto               = false;
    // The passive opponent played a land on its current turn (either head in 2HG). Reassigned by every
    // ResolvePassiveOpponentLandTurn, including a no-play turn. The annihilator fairness veto only applies
    // on such a turn; without a land play, repeated attacks can complete the lock (USER 2026-11-22).
    bool                     opponent_played_land_this_turn = false;
    // MTG_FREE_TURN_ANNIHILATOR_FAIR (core/SpellEffects.h ApplyAnnihilator, opponentdeck::AnnihilatorWouldKeepPermanent):
    // an annihilator sacrifice of OUR turn took every opposing permanent, but the opponent could have cast enough
    // nonland permanents to keep one -- the next regular opponent turn's lock check does not hold IF that
    // opponent turn plays a land (cleared there,
    // NoteOpponentTurnEnd). LIVE at search nodes (our combat -> the opponent's turn end), so it IS folded, value-gated
    // (BuildSimKey, dominance::Build, the route signature). Never set unless the lever and the rule are armed.
    bool                     annihilator_lock_veto        = false;
    // P20 (control decks; USER Q6 default "veto ON"): one of OUR discards this turn (Hymn to Tourach, Mind Twist,
    // Thoughtseize, Inquisition of Kozilek, Syphon Mind -- oppdiscard::NoteDiscardLockVeto, core/OpponentDiscard.h) took
    // a nonland permanent the passive opponent could have cast with its lands: a real opponent would have deployed it,
    // so the lock check at the end of its next regular turn does not hold (freeturn::LockHolds; cleared by
    // NoteOpponentTurnEnd). The Sire of Insanity fairness rule, applied to our discard. LIVE at search nodes (our turn ->
    // the opponent's turn end), so it IS folded, value-gated (BuildSimKey, dominance::Build, the route signature), like
    // annihilator_lock_veto. Never set unless the free-turn rule is armed for the deck.
    bool                     discard_lock_veto            = false;
    // CONTROL-EFFECT INJECTION (core/ControlInject.h; docs/design/control-inject-harness.md), in the 3-byte hole
    // before extra_turn_order (sizeof(GameState) unchanged). All 0 for every game whose batch job carries no
    // ctrl_inject, so TurnSeq() and EffectiveSpellCost are byte-identical there.
    //   ctrl_skipped_turns -- rounds whose goldfisher turn a `skip` effect removed (an opponent's extra turn). The
    //     ROUND advanced but the goldfisher took no turn, so TurnSeq() subtracts it: an "until the end of your next
    //     turn" window (Light Up the Stage's staged cards) stays open through the skipped round.
    //   ctrl_tax_all / ctrl_tax_split -- a `tax` effect's generic surcharge on the goldfisher's spells, read where
    //     Thalia's tax is (ManaPayment.cpp EffectiveSpellCost): every spell pays ctrl_tax_all more, a noncreature
    //     spell also the low nibble of ctrl_tax_split, a creature spell its high nibble.
    // Written only between turns by the real game's injection hook, so they are constant inside every search tree
    // (and change only with turn_number); never folded into a state key.
    std::uint8_t             ctrl_skipped_turns           = 0;
    std::uint8_t             ctrl_tax_all                 = 0;
    std::uint8_t             ctrl_tax_split               = 0;
    //   ctrl_zt / ctrl_zt_mv -- a `zero_toughness` lock in force (Enchanted Evening + Opalescence): ctrl_zt is 0 when
    //     off, else (class + 1) | (goldfisher index << 4); ctrl_zt_mv is (mana value bound + 1), 0 = any mana value.
    //     A matching goldfisher permanent is a 0/0 creature: TypeStaticsSbaCheckpoint kills it (CtrlZeroToughnessSweep)
    //     and a fetchland so played is never cracked (LandPlay.cpp). Written between turns like the tax.
    std::uint8_t             ctrl_zt                      = 0;
    std::uint8_t             ctrl_zt_mv                   = 0;
    //   ctrl_block -- BLOCKING in a control-mode replay (design 5.6 / 5.6.1; ai/Blocking.h): 0 = off (every goldfish,
    //     2HG and viewer game: nothing ever blocks, Q11), else low nibble 1 + ctrlblock::Policy, bit 0x10 attack-all
    //     (ctrlblock::kAttackAll, the job's "ctrl_attack": "all"). Set once by ctrlinject::Install
    //     from the job's "ctrl_block" field and constant for the whole game (search and rollouts included, so the
    //     goldfisher's lookahead sees blocks): nothing to fold. Read once per combat by ResolveCombatDamage.
    std::uint8_t             ctrl_block                   = 0;
    //   ctrl_perms / ctrl_val_* / ctrl_zt_src -- OUR PERMANENTS AS OBJECTS (control-mode v5 Q5; harness doc section 13).
    //     ctrl_perms: 1 once the harness has put a `perm` or `body` of ours onto the battlefield (0 in every goldfish
    //     game, so every target pick that reads the tiers is byte-identical there). ctrl_val_num[i] / ctrl_val_tier[i]
    //     (i < ctrl_val_n): the harness's value tier of one of our permanents for the goldfisher's removal
    //     (ctrlperm::Value: 3 = a piece of a live lock / loop, 2 = a live Wave or "until it leaves" exile source,
    //     1 = the Sterling Grove shielding others or the Opalescence animating a body; an unlisted permanent is 0). ctrl_zt_src: card numbers of the
    //     `zero_toughness` lock's source permanents (0 = none); the lock holds only while each is on the battlefield
    //     (ctrlperm::ZtSourcesPresent), so destroying Enchanted Evening or Opalescence ends it AT ONCE, in the search
    //     too. Written only by the real game's injection hook points, like ctrl_zt; the derived liveness reads the
    //     battlefield, which every state key already folds.
    std::uint8_t             ctrl_perms                   = 0;
    std::uint8_t             ctrl_val_n                   = 0;
    std::uint8_t             ctrl_val_tier[6]             = {};
    std::int32_t             ctrl_val_num[6]              = {};
    std::int32_t             ctrl_zt_src[2]               = {};
    // DUEL E8 (src/duel/DuelChannel.h): "exile from the top until total mana value N" (Tasha's Hideous Laughter)
    // resolved against a DUEL PROJECTION library (a determinised copy of the other side's hidden cards). The duel
    // driver's Diff turns each run into an until-N message, so the OWNER applies it to its REAL library top at the real
    // resolution, while every search keeps acting on the determinised copy (non-clairvoyance). Written only when the
    // library top is a projection card (number >= kDuelProjectionBase), so 0 in every goldfish/control game; reset by
    // the duel Project. Not folded into dominance: it records history the duel driver reads off the REAL state only,
    // and physically equal states stay equivalent. Lives in the 4-byte hole before extra_turn_order (size unchanged).
    std::uint8_t             duel_until_mv_runs           = 0;   // runs resolved against the projection
    std::uint8_t             duel_until_mv_threshold      = 0;   // their N (one card carries the param: Tasha, 20)
    std::uint16_t            duel_until_mv_cards          = 0;   // projection cards those runs exiled
    // DUEL SEARCHED BIT (WP8, R2-16; docs/design/duel-audit-round2.md G10). Set by the duel Project when the other side
    // searched its library since this side's last turn (PublicView::searched); the untap step turns it into
    // opponent_searched_library_this_turn for this turn (Archive Trap's free cost), as the goldfish opponent's land turn
    // sets that flag inside our turn. False in every goldfish and control game. Not folded into dominance (consumed at
    // the untap step, before any search runs).
    bool                     duel_opp_searched            = false;
    // DUEL GOBLIN GUIDE REVEALS (WP-B item 3, duel review set 1): "defending player reveals the top card of their
    // library; if it's a land, that player puts it into their hand" resolved here against a library this state does not
    // own (absent, or a determinised copy). Counted by ApplyGoblinGuideAttackTriggers only in a duel side
    // (duel_hex_search); the duel Diff sends a RevealTopLand message per count, which the OWNER resolves on its real
    // top card. 0 in every goldfish and control game; reset by the duel Project. Not folded into dominance (history the
    // duel driver reads off the real state). Lives in the padding after duel_opp_searched (sizeof unchanged).
    std::uint8_t             duel_guide_reveals           = 0;
    // W3-LDF DUEL ZONE STAMP (duel/DuelChannel.h "OPPONENT ZONES ON THE WIRE", ZoneBits). Low bits: which of THIS side's
    // zones its turn view sends, stamped by ArmCrossSide from the OTHER side's open list (a deck constant). Bit 0x80: this
    // state's players[1].hand / library hold the other side's zone view (set and cleared by the duel Project). 0 in every
    // goldfish and control game and in every duel without a zone-reading card. Not folded into dominance: a deck constant
    // plus a marker of where players[1]'s cards came from (the cards themselves are state). In the padding after
    // duel_guide_reveals (sizeof unchanged).
    std::uint8_t             duel_send_zones              = 0;
    // Gorgons (Reaper of the Wilds, "Whenever another creature dies, scry 1."): the OTHER side's Reaper is a projection
    // here and cannot scry a library this state does not own, so each death it sees in this state -- a creature of THIS
    // side's dying, not one the duel channel is replaying (g_duel_quiet_dead) -- is COUNTED here (ResolveDeathScryWatchers;
    // one per projected Reaper per death, CR 603.10a look-back included). The duel Diff sends the count as MsgKind::
    // DeathScry, which the owner queues as Player::pending_death_scry and resolves on its real library at its next upkeep.
    // 0 in every goldfish and control game (no projections); reset by the duel Project. Not folded into dominance (history
    // the duel driver reads off the real state). The last pad byte after duel_send_zones (offset 943, MEASURED with an
    // offsetof probe; sizeof unchanged).
    std::uint8_t             duel_reaper_scries           = 0;
    // DUEL LEAVE CAUSES (R2-17, WP3; docs/design/duel-audit-round2.md G10 part 1). HOW a duel projection (number >=
    // kDuelProjectionBase) left this state's battlefield, when the zone it landed in cannot say: a SACRIFICE and a
    // toughness-SBA death (CR 704.5f) both put the card into the graveyard exactly as a destroy does, and an exiled or
    // bounced TOKEN ceases to exist (CR 111.7) and is found in no zone. The duel Diff reads it so the owner replays a
    // sacrifice as a sacrifice and an SBA death as a put-into-graveyard (neither can be stopped by indestructible or
    // umbra armor), and an exiled token as an exile (no dies trigger). Unrecorded departures keep the old reading
    // (graveyard or missing = destroy). Written only for projection numbers (NoteDuelLeave), so EMPTY in every
    // goldfish and control game; cleared by the duel Project at the start of each turn. Not folded into dominance:
    // history the duel driver reads, never the search.
    // DestroyedSearchBasic (WP8, R2-21): destroyed by White Orchid Phantom, whose "its controller may search their
    // library for a basic land card, put it onto the battlefield tapped, then shuffle" the OWNER performs in its state.
    // ControlEnter (W3-CC): NOT a leave -- this side's OWN card entered the battlefield from its library under the OTHER
    // side's control (Curse of Unbinding resolving in the enchanted player's process). Recorded under the card's own
    // number (NoteDuelControlEnter), so Diff sends it as a Steal ENTER (the taker's state runs its enter cascade and its
    // own ETB) rather than a Steal GIVE (a plain control change, no entering).
    enum class DuelLeave : std::uint8_t { Sacrifice = 1, Sba = 2, Exile = 3, Bounce = 4, DestroyedSearchBasic = 5,
                                          ControlEnter = 6 };
    std::vector<std::pair<int, DuelLeave>> duel_leaves;
    // W3-MODAL (C8, duel only): this side's OWN permanents the other side controls (a steal: Archmage's Charm, Kiora,
    // Captivating Vampire, Bolas). Held here, off the battlefield, with no leave event (a control change is not a zone
    // change); the other side's state holds the real permanent (projection number, controller 0) and its view shows it
    // back here as an opposing projection under this side's own number. When it leaves there, the other side's leave
    // message returns the card to its owner's zone (DuelChannel Apply). EMPTY in every goldfish, control and search
    // state, and in every duel without a steal. Not folded into dominance: the duel driver's bookkeeping.
    std::vector<Permanent> duel_lent;
    void NoteDuelLeave(int number, DuelLeave why)
    { if (number >= kDuelProjectionBase) { duel_leaves.emplace_back(number, why); } }
    // W3-CC: this side's own card `number` entered under the other side's control (see DuelLeave::ControlEnter). Any
    // number (an own card is below kDuelProjectionBase); written only on a duel side's real state (the caller's gate).
    void NoteDuelControlEnter(int number) { duel_leaves.emplace_back(number, DuelLeave::ControlEnter); }
    // The latest recorded cause for `number` (0 = none recorded).
    int DuelLeaveOf(int number) const
    {
        for (std::size_t i = duel_leaves.size(); i-- > 0; )
        { if (duel_leaves[i].first == number) { return static_cast<int>(duel_leaves[i].second); } }
        return 0;
    }
    // DUEL LIFE EVENTS (WP7, see DuelLifeEv above): this turn's life events that touch player 1, recorded only when
    // this is the duel driver's real state (g_duel_life_real); cleared by the duel Project at each turn start and read
    // by Diff. EMPTY in every goldfish, control and search state. Not folded into dominance: history the duel driver
    // reads off the real state, never the search.
    std::vector<DuelLifeEv> duel_life;
    void NoteDuelLife(DuelLifeEv::Kind kind, int amount, std::uint8_t flags = 0)
    {
        if (amount <= 0 || this != g_duel_life_real || g_tap_speculating) { return; }
        NoteDuelLifeOrder();
        DuelLifeEv e;
        e.kind = kind;
        e.flags = flags;
        e.amount = amount;
        duel_life.push_back(e);
    }
    // S10FIX-RULES item 1: the BfSnap / BfNum order marker before a real life event (DuelLifeEv::BfSnap), only when
    // player 1's projections on the battlefield differ from the last snapshot in duel_life (or there is none yet). Reads
    // only the vector itself, so a rolled-back probe (NoncombatStateSnapshot truncates duel_life) stays consistent.
    void NoteDuelLifeOrder()
    {
        std::vector<int> now;
        for (const Permanent& p : battlefield)
        {
            if (p.controller_index == 1 && p.card.m_number >= kDuelProjectionBase) { now.push_back(p.card.m_number); }
        }
        std::size_t h = duel_life.size();
        for (std::size_t i = duel_life.size(); i-- > 0; )
        { if (duel_life[i].kind == DuelLifeEv::BfSnap) { h = i; break; } }
        if (h < duel_life.size())
        {
            const std::size_t n = static_cast<std::size_t>(duel_life[h].amount);
            bool same = n == now.size() && h + n < duel_life.size();
            for (std::size_t k = 0; same && k < n; ++k) { same = duel_life[h + 1 + k].amount == now[k]; }
            if (same) { return; }
        }
        DuelLifeEv head;
        head.kind = DuelLifeEv::BfSnap;
        head.amount = static_cast<std::int32_t>(now.size());
        duel_life.push_back(head);
        for (const int num : now)
        {
            DuelLifeEv e;
            e.kind = DuelLifeEv::BfNum;
            e.amount = num;
            duel_life.push_back(e);
        }
    }
    // W3-LDF DUEL ZONE OPS: what an effect of THIS side did to the other side's REAL hand this turn (duel/DuelChannel.h
    // RealHandScope / RecordOwnerDiscard): (kind << 16) | value, kind 1 = discarded its card `value` (owner number),
    // 2 = it discards `value` cards of its own choice, 3 = its hand was revealed. Recorded only into the duel driver's
    // REAL state (g_duel_life_real, the same gate as duel_life) and read by the duel Diff; cleared by the duel Project.
    // History, not position; empty in every search, goldfish and control state. Not folded.
    std::vector<std::int32_t> duel_zone_ops;
    void NoteDuelZoneOp(int kind, int value)
    {
        if (this != g_duel_life_real || g_tap_speculating) { return; }
        duel_zone_ops.push_back(static_cast<std::int32_t>((kind << 16) | (value & 0xFFFF)));
    }
    // Extra turns are taken in reverse creation order (CR 500.7). Zero names our player;
    // one names the passive opponent. Keep the old own-turn count for the existing search
    // gates and for scenario states that install pending_extra_turns directly.
    std::vector<std::uint8_t> extra_turn_order;
    std::uint8_t             pending_opponent_extra_turns = 0;
    // FREE TURNS (opponent lockdown; USER proposal 2026-11-21, docs/design/opponent-lockdown-free-turns.md;
    // MTG_FREE_TURNS, DEFAULT ON since 2026-11-22). At the END of each passive-opponent turn the opponent is LOCKED when,
    // for every opposing head, (it controls no land OR its hand holds no nonland card) AND no creature is
    // on the opposing side (core/FreeTurns.h, freeturn::LockHolds). A locked opponent turn is a FREE TURN
    // for us: the ROUND (`turn_number`) does not advance into our next turn, exactly like an extra turn
    // (USER 2026-10-26), but the opponent DID take its turn (draw, land, spawns).
    //   pending_free_turn -- set by the lock check at the end of the opponent's regular turn (both worlds:
    //     GameEngine::RunTurnFrom / TurnSolver's SimulateEndAndStartNextTurn), consumed by the very next
    //     AdvanceTurnCounter. Never true at a search node (the rollout sets and consumes it in one call; the
    //     executor between two RunTurns), so it is never folded.
    //   free_turns_taken -- free turns begun so far. TurnSeq() counts them (turns TAKEN), RawRound() =
    //     turn_number + free_turns_taken is the uncredited round (what the turn would be without the rule).
    //   in_free_turn -- the CURRENT turn is a free turn. Depth counts ROUNDS (DepthAcrossTurn), as for an
    //     extra turn: a free turn costs no ply.
    //   deck_has_free_turn -- DECK CONSTANT (StampDeckTraits): MTG_FREE_TURNS is on AND the deck holds a
    //     card that can strip the opponent's lands or hand (GoldFishRunner::DeckMayLockOpponent). Switches OFF
    //     the turn-edge prunes that assume "the next turn is round+1", exactly as deck_has_extra_turn does
    //     (freeturn::NextTurnMayShareRound). FALSE for every deck while the flag is off.
    // All zero / false for every game while MTG_FREE_TURNS is off: TurnSeq(), RawRound() and every key are
    // byte-identical by construction.
    // (The four fields themselves sit after extra_turns_taken above.)
    // The turn-edge prunes' gate ("a following turn may share this turn's ROUND") is freeturn::NextTurnMayShareRound
    // (core/FreeTurns.h): an extra-turn deck, or a lock-trait deck where a free turn is reachable from the node.
    // The current turn is not a new ROUND (an extra turn or a free turn): the depth give-back's gate.
    bool InSameRoundTurn() const { return in_extra_turn || in_free_turn; }
    // The round WITHOUT the free-turn credit (== turn_number while MTG_FREE_TURNS is off). The opponent's
    // spawn schedule keys on it: the opponent's turns keep coming whether or not they were locked.
    int RawRound() const { return turn_number + static_cast<int>(free_turns_taken); }
    // GRAVEYARD-SHUFFLE TRIGGER (CardParams::put_into_graveyard_shuffles_graveyard: Emrakul, Ulamog the
    // Infinite Gyre). DECK CONSTANT (StampDeckTraits, main + sideboard): FireGraveyardEntryTriggers'
    // scan runs only while set, so every other deck pays one bool test per graveyard entry. DEFAULT
    // FALSE (only StampDeckTraits sets it; a unit test that wants the trigger sets it by hand).
    bool                     deck_has_gy_shuffle          = false;
    // ANNIHILATOR (CardParams::annihilator: Emrakul 6, Ulamog the Infinite Gyre 4). DECK CONSTANT
    // (StampDeckTraits, main + sideboard): the declare-attackers scan (both worlds) runs only while
    // set. DEFAULT FALSE.
    bool                     deck_has_annihilator         = false;
    // TARGETED CAST TRIGGERS (CardParams::cast_trigger_exile_target_permanents /
    // cast_trigger_destroy_target_permanents: the Ulamogs). DECK CONSTANT (StampDeckTraits, mainboard):
    // gates AppendSubdecisionAxes' cast-trigger-target axis scan (a per-plan action walk) so every other
    // deck pays one bool test per enumeration. DEFAULT FALSE.
    bool                     deck_has_cast_target_trigger = false;
    // UNPREDICTABLE CYCLONE (CardParams::cycle_draw_exile_shared_type_freecast; phase 3, 2026-10-27).
    // DECK CONSTANT (StampDeckTraits, MAINBOARD -- it replaces a draw, a behaviour): CycleDrawReplacer's
    // battlefield scan at the three cycle sites runs only while set, so every other deck pays one bool
    // test per cycle. DEFAULT FALSE (only StampDeckTraits sets it; a unit test sets it by hand).
    bool                     deck_has_cycle_draw_replacement = false;
    // CURATOR OF MYSTERIES (CardParams::cycle_or_discard_trigger_scry). DECK CONSTANT (StampDeckTraits,
    // main + sideboard -- it only gates a scan that would find nothing): DiscardScryTriggers' battlefield
    // scan at every discard and cycle runs only while set. DEFAULT FALSE.
    bool                     deck_has_discard_scry_watcher = false;
    // CAN THIS DECK SPEND {C} ON A {C} PIP (a cost carrying CardParams' blink_cost / drain_cost /
    // exile_opponent_top_cost / tap_damage_cost {C}, or a {C} in a mana cost: Eldrazi Displacer, Essence
    // Depleter, Dimensional Infiltrator -- EldraziDisplacerFlicker)? DECK CONSTANT (StampDeckTraits, main +
    // sideboard). A clear bit PROVES {C} can pay only generic pips, which is what licenses the shared payer
    // to spend floating {C} on a generic pip BEFORE `wild` (GenericCFirstScope, SpellEffects.h). DEFAULT
    // TRUE (an unstamped state keeps the historical wild-first order). Never folded into any key.
    bool                     deck_spends_c_pip = true;
    // THE PREPAY'S KEPT {C} (EDF only; 0 in every deck without deck_spends_c_pip). How many of the floating {C}
    // (floating_mana + floating_creature_mana) are generic funding the whole-turn prepay booked `colorless`
    // because their source could not make every colour (TurnSolver::BatchPrepayMainCasts, c_must_stay) --
    // units the historical booking put in `wild`, where the generic drain spent them FIRST. In a deck that can
    // spend {C} on a {C} pip the payer keeps the wild-first order for every OTHER {C} (a banked {C} may be a
    // Displacer's), but drains these first, exactly where they used to drain (GenericCFirstScope): Brushland /
    // Yavimaya Coast {C} stranded as `colorless` refused Emiel's {W}{W} (EDF smoke d0 gi316 / gi486).
    // Honoured only in the turn + phase stamped (floating mana empties between phases); a subset count, read
    // through min(colorless). FUTURE-DETERMINING: mixed value-gated into the main-phase key (TurnSolver).
    std::uint8_t             floating_prepay_c = 0;
    std::uint8_t             floating_prepay_c_stamp = 0xFF;   // (TurnSeq*5 + phase) & 0xFF; 0xFF = never
    // THE PREPAY'S CAVERN-CLASS `wild` (CR 106.6; Elves claude-play seed 9500008 T6). A SUBSET
    // COUNT of floating_mana.wild: units an all-creature whole-turn prepay tapped out of a colored_creature_only
    // source (Cavern of Souls: "{T}: Add {C}" / "{T}: Add one mana of any color. Spend this mana only to cast a
    // creature spell of the chosen type"). The prepay books such a unit `wild` (any colour -- right for the bill,
    // which is all creatures), but a spend OUTSIDE the bill (Leaf-Crowned Visionary's {G} trigger) then paid a
    // coloured pip with it. A noncreature payment sees these units as {C} only (TapForCostShared's CcoFloatScope);
    // a creature payment may spend them as any colour and is charged with them first. Honoured only in the turn +
    // phase stamped, read through CcoFloatWild (min with wild). FUTURE-DETERMINING within the phase: value-gated
    // into the main-phase key (TurnSolver, beside floating_prepay_c).
    std::uint8_t             floating_cco_wild = 0;
    std::uint8_t             floating_cco_wild_stamp = 0xFF;
    // THE PREPAY'S COLOUR-RESTRICTED `wild` (MTG_PREPAY_WILD_TRUE, CR 106.1b; 2026-11-13). The whole-turn prepay
    // books the bill's GENERIC requirement as `wild` (so the bill's generic pips drain it first and never eat a
    // later cast's pinned colour), funding it out of the solve's surplus colours. A unit funded from a source that
    // could make ANY colour (Cavern, Sliver Hive, Birds, a counter-paid Vivid land) really is any-colour mana; one
    // funded from a Forest / a dual / Vivid Creek's free {U} is NOT, yet `wild` pays any colour pip -- so a spend
    // OUTSIDE the bill (a replicate copy, a response cast, a flashback after a breakpoint draw) could pay {R} with
    // a {U} (Gods s30018016 / s30018089). gen[] / cre[] = the restricted units of floating_mana.wild /
    // floating_creature_mana.wild, one byte each: the MASK of colours (bit c = W,U,B,R,G) the unit's source could
    // have made -- {c} for a Forest / Vivid Creek's free {U}, {U,R} for a dual (committed at spend, USER), 0 = empty
    // slot; canonical order (fewest colours first), so equal records are byte-equal. Such a unit pays a generic pip
    // or a pip of a colour in its mask only (SpendFloatingTowardCost via t_wild_true). Honoured only in the turn +
    // phase stamped. A subset of the pool's wild, never larger. Units beyond kSlots are released (any colour:
    // counted, MTG_PREPAY_WILD_AUDIT). FUTURE-DETERMINING within the phase: value-gated into the main-phase key
    // (TurnSolver, beside floating_prepay_c).
    // LITERAL BOOKING (MTG_PREPAY_WILD_LITERAL, route (a); USER 2026-11-13 "Does this wild-mana fix avoid floating
    // wild mana? That shouldn't show up in anything."): a unit whose source could make only ONE colour is never
    // booked `wild` at all -- it floats as that colour (floating_mana.<c>), and gfund[c] / cfund[c] count how many of
    // the pool's colour-c units are the bill's GENERIC funding (a subset count, clamped to the pool's colour), so the
    // drain pays a generic pip from them before any pinned colour (SpendFloatingTowardCost). Only multi-colour masks
    // stay in gen[] / cre[], and a slot packs (mask, count): bits 0-4 the mask, bits 5-7 count-1 (so a slot holds up
    // to 8 units of one mask; the lever off writes one unit per slot, the historical encoding).
    // THE GENERIC PIP'S SOURCE STAYS RE-ASSIGNABLE (MTG_PREPAY_WILD_DEFER, item W; general pool only): gheld[c] counts
    // the generic pips paid out of this float, within this phase, by a colour-c unit -- each may give that unit back
    // to a later colour-c pip and take any other unit of the float instead (the float shows the CURRENT legal
    // assignment, in literal colours; the pip's choice is not final). gtot = the float's total when the record was
    // written: a float that has changed since (mana added or spent outside a recorded drain) drops the credits, since
    // a generic pip may only ever have been paid with a unit that existed when it was paid. 0xFF = no credits.
    struct PrepayWildTrue { static constexpr int kSlots = 8;
                            std::uint8_t gen[kSlots] = {}; std::uint8_t cre[kSlots] = {};
                            std::uint8_t gfund[5] = {}; std::uint8_t cfund[5] = {};
                            std::uint8_t gheld[5] = {}; std::uint8_t gtot = 0xFF;
        // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
        bool operator==(const PrepayWildTrue&) const = default;
                            std::uint8_t stamp = 0xFF; };
    PrepayWildTrue           prepay_wild_true;
    // Graveyard-shuffle trigger BATCHING (FireGraveyardEntryTriggers / GyShuffleBatch, SpellEffects.h):
    // a trigger fired inside one simultaneous event (the cleanup discard, a legend-rule SBA batch) waits
    // until the event completes, so its shuffle takes EVERY card that moved with it (CR 603.2 / 603.3:
    // triggers are put on the stack after the event). Open-batch depth + per-owner pending count. Both 0
    // at every point a key is built (a batch never spans a decision), so never folded.
    std::uint8_t             gy_shuffle_batch             = 0;
    std::uint8_t             pending_gy_shuffles[2]       = { 0, 0 };
    // TURNS TAKEN (regular + extra). The SAME-TURN identity reads ("is this stamp from THIS turn?":
    // m1_hand_turn, m2_stage_turn, combat_hand_turn, staged expiries, suspend arrivals, pay ledger,
    // search pins, shuffle salts, the T1 draw skip) use this, never turn_number, so a stamp written in
    // the regular turn of a round is stale inside that round's extra turn.
    int TurnSeq() const
    { return turn_number + static_cast<int>(extra_turns_taken) + static_cast<int>(free_turns_taken)
             - static_cast<int>(ctrl_skipped_turns); }
    // TERMINATION BACKSTOP for extra-turn chains (both worlds): a game / rollout / search node whose
    // turns taken exceed 4x the round horizon is ended as a no-win. A deck can
    // repeatedly cast turn spells, so depth counted in ROUNDS alone would not
    // bound an unlimited-budget search. This guard does not change scored rounds.
    // Value-gated on extra_turns_taken:
    // false for every deck that never takes an extra turn.
    bool TurnSeqCapped(int max_turns) const
    { return (extra_turns_taken != 0 || pending_opponent_extra_turns != 0 || free_turns_taken != 0)
             && TurnSeq() + pending_opponent_extra_turns > 4 * max_turns; }
    void QueueExtraTurn(int player_index)
    {
        const bool opponent = player_index != active_player_index;
        if (opponent)
        {
            if (pending_opponent_extra_turns == 255) { return; }
            ++pending_opponent_extra_turns;
        }
        else
        {
            if (pending_extra_turns == 255) { return; }
            ++pending_extra_turns;
        }
        extra_turn_order.push_back(opponent ? 1 : 0);
    }
    bool NextExtraTurnIsOpponent() const
    { return !extra_turn_order.empty() && extra_turn_order.back() == 1; }
    bool NextExtraTurnIsOurs() const
    { return !extra_turn_order.empty() ? extra_turn_order.back() == 0 : pending_extra_turns > 0; }
    void ConsumeOpponentExtraTurn()
    {
        if (!NextExtraTurnIsOpponent()) { return; }
        extra_turn_order.pop_back();
        --pending_opponent_extra_turns;
    }
    // THE TURN COUNTER STEP, shared by both worlds' turn transition (GameEngine::RunTurnFrom's NewTurn
    // entry, TurnSolver's SimulateEndAndStartNextTurn) so they cannot drift: a pending extra turn is
    // taken now and the ROUND does not advance; otherwise the next round begins.
    // `regular_first` (MTG_DUEL_GAINED_EXTRA_ROUND, ai/EngineFlags.h): the OPPONENT took its turn in this transition
    // and our extra turn was gained during it (an Unpredictable Cyclone walk into Emrakul at the duel opponent's end
    // step). The turn that follows is our ordinary next turn (a new round: the opponent has had a turn since our last
    // one), and the gained extra turn stays pending, so it is taken right after it with no opponent turn between
    // (CR 500.7). Always false outside a duel side's lookahead.
    void AdvanceTurnCounter(bool regular_first = false)
    {
        if (!regular_first && NextExtraTurnIsOurs())
        {
            if (!extra_turn_order.empty()) { extra_turn_order.pop_back(); }
            --pending_extra_turns;
            if (extra_turns_taken < 255) { ++extra_turns_taken; }
            in_extra_turn = true;
            in_free_turn = false;
        }
        else if (pending_free_turn)
        {
            // FREE TURN (MTG_FREE_TURNS): the opponent took its turn and ended it locked, so our next turn
            // stays in this round. pending_free_turn is only ever raised by the lock check.
            if (free_turns_taken < 255) { ++free_turns_taken; }
            in_extra_turn = false;
            in_free_turn = true;
        }
        else
        {
            ++turn_number;
            in_extra_turn = false;
            in_free_turn = false;
        }
        pending_free_turn = false;
    }
    // Turn the active player last STACKED the top of their library with a tutor-to-top
    // (Worldly Tutor). -1 = never. The USER's intentionality gate for top-consumer models
    // (MTG_TOP_RESOLVE, 2026-08-21): a consumer decision may read the top ONLY when the stack
    // was deliberate ("I'm not particularly interested in having it take advantage of
    // clairvoyance ... when it was not put there intentionally"). Turn-stamped rather than a
    // cleared bool so no draw/shuffle site needs bookkeeping -- readers verify the top card
    // still matches what they need, so a consumed/buried stack self-invalidates. Written
    // unconditionally at PerformTutor's to-top placement; every reader is lever-gated, so the
    // field is inert (byte-identical) with the lever off.
    int                      top_stacked_turn             = -1;
    // WHICH card the deliberate stack put on top (Card::m_number). Paired with top_stacked_turn so
    // a reader can verify the stack SURVIVED -- the turn stamp alone says "a tutor resolved", not
    // "its card is still there", and a stack consumed later that turn (a Call activation, a
    // Turntimber put) would otherwise let a coincidental creature on top re-qualify. That identity
    // check is what keeps the upkeep window (UpkeepRevealTopCandidate) on the right side of the
    // USER's intentionality gate rather than reading a known top. Same inertness property as the
    // turn stamp: written unconditionally at the to-top placement, read only under a lever.
    int                      top_stacked_card_number      = -1;
    // Turn-scoped RESERVE mana: mana produced by a ritual (Reality Spasm untap-retap, Irencrag
    // Feat) that has not yet been spent. Payment (TapForCost / TapForCostDirect) drains this
    // BEFORE tapping any permanent, so a ritual cast earlier in a turn funds a bigger X-spell
    // later the same turn (the Hinata combo). Empty for every non-ritual deck and reset at the
    // start of each turn's planning/execution -> byte-identical when nothing fills it. NEVER
    // folded into BuildSimKey (it is empty at every cross-turn decision point).
    ManaPool                 floating_mana;
    // CREATURE-ONLY reserve: unspent mana produced by a creature_mana_only source ("Spend this mana
    // only to cast creature spells" -- Somberwald Sage's three-of-one-colour tap, Ancient Ziggurat).
    // Before 2026-10-05 a payment's leftover went into floating_mana unconditionally, which was sound
    // only because every such source yielded ONE mana and was fully spent; the Sage yields three, so
    // Sage -> Mother of Runes would have floated {W}{W} that could pay Colossification. A creature
    // payment drains this FIRST (ManaPayment's TapForCostSharedOnce); a noncreature payment never
    // sees it; it is credited only to creature-side pools (AvailableManaPool, the creature colour
    // test), never to BuildNonCreaturePool. Reset at exactly the floating_mana reset sites (lockstep);
    // like floating_mana, never folded into BuildSimKey (empty at every cross-phase boundary).
    ManaPool                 floating_creature_mana;
    // BIG-SPELL-ONLY reserve: unspent mana produced by a big-spell-only source (Troyan, Gutsy
    // Explorer: "Spend this mana only to cast spells with mana value 5 or greater or spells with {X}
    // in their mana costs"). Before 2026-10-06 such a unit was DROPPED when a payment over-produced
    // it, so the legal line "Troyan's {G}{U} pays part of one big spell, the rest pays a second big
    // spell this phase" was inexpressible. A QUALIFYING spell payment drains this first
    // (BigFloatUsableNow); nothing else ever sees it (activations, small spells). Credited to the
    // enumerator's flat pools and subtracted again by BigOnlySubsetPayable for the non-qualifying
    // part of a subset, exactly like the source itself. floating_bigspell_pp is the restriction it
    // carries (the source's CardParams -- one shape exists, Troyan's). Reset at exactly the
    // floating_mana / floating_creature_mana reset sites (lockstep); like them, never folded into
    // BuildSimKey (empty at every cross-phase boundary -- asserted in Dominance's AtCleanBoundary).
    ManaPool                 floating_bigspell_mana;
    // HASTE-TAGGED colourless float (Generator Servant: "Add {C}{C}. If any of that mana is spent on
    // a creature spell, it gains haste until end of turn"). A SUBSET COUNT of floating_mana.colorless
    // -- the units still carry the rider -- never a separate pool: the mana is unrestricted, so every
    // flat pool, the payer and the viewer keep seeing plain {C} and are untouched. Read only through
    // HasteFloatUnits() (min with floating_mana.colorless), credited by ApplySacForMana, spent FIRST
    // by a creature spell's payment (TakeHasteFloatForCreatureSpell, both cast sites) and spent LAST
    // by everything else (the payer clamps it to the surviving {C} before booking any leftover --
    // ClampHasteFloat -- so a {C} a later tap over-produced can never inherit the tag). Zeroed at
    // exactly the floating_mana reset sites. Sits in the 4 bytes of padding before
    // floating_bigspell_pp (sizeof(GameState) unchanged). 0 for every deck without such a source ->
    // byte-identical. Folded into BuildSimKey / BuildBreakpointKey when non-zero (two mid-turn
    // states that differ only in which {C} is hasty play differently).
    int                      floating_haste_c = 0;
    // THE SEARCHED DEFENSE OF THE HEART PUT LIST (Plan::doth_put_choice, MTG_DOTH_AXIS, 2026-10-29). Defense of
    // the Heart's upkeep trigger ("search your library for up to two creature cards, put those cards onto the
    // battlefield") resolves at the NEXT upkeep, after this turn's plan apply and the turn boundary, so the
    // search's answer rides the STATE (the scripted_echo / scripted_upkeep_gy_reanimate shape): -1 = unpinned
    // (every trigger takes the provider's SacTutorPutList); else a RANK per trigger ordinal (kDothPinRankBits
    // each, ordinal 0 lowest) into that trigger's resolution-time option list (DecisionProvider::
    // SacTutorPutOptions -- the provider's own pick is rank 0), plus how many ordinals the pin COVERS (bits
    // kDothPinCoverShift..): an ordinal past the cover takes the provider's pick (SpellEffects.h, DothPin*).
    // Written by the plan apply (TurnSolver::WritePostApplyStatePins, both worlds, write-when-set) and
    // consumed + cleared by the NEXT upkeep in both worlds (PerformUpkeepSacTutor, called from
    // GameEngine::UpkeepTail and the rollout's SimulateEndAndStartNextTurn) -- so it SURVIVES the turn
    // boundary and is never cleared with the per-turn pins. FUTURE-DETERMINING: folded value-gated in
    // dominance::Build(), BuildDedupKey's pending pins and BuildBreakpointKey. An int32 in the 4-byte hole
    // before floating_bigspell_pp (gdb ptype /o: 772; sizeof(GameState) unchanged).
    std::int32_t             scripted_doth_put = -1;
    // THE SEARCHED THUNDERKIN AWAKENER RETURN (Plan::attack_reanimate_choice, Red Elementals 2026-11-14):
    // PACKED per attack-trigger ordinal (kAttackReanimatePinBits each, ordinal 0 lowest; -1 = unpinned =
    // every trigger takes its option list's front), each a RANK into that trigger's resolution-time list
    // (AttackReanimateOptions, SpellEffects.h). Decided in a main phase, consumed + cleared at THIS turn's
    // declare-attackers by the shared FireAttackReanimate (both worlds), cleared at both turn starts.
    // FUTURE-DETERMINING: folded value-gated in dominance::Build(), BuildDedupKey's combat pins and the
    // sim keys. Placed in the 4-byte hole after scripted_doth_put (sizeof(GameState) unchanged).
    std::int32_t             scripted_attack_reanimate = -1;
    const struct CardParams* floating_bigspell_pp = nullptr;
    // STORM counter: number of spells cast THIS TURN (by the active player -- the only caster in
    // the goldfish). Incremented by exactly 1 at every shared cast site (AIEngine::CastSpellFromHand,
    // TurnSolver::apply_one, and the off-suspend CastOffSuspend -- a Lotus Bloom arrival IS a cast),
    // reset to 0 at the start of each turn (GameEngine::UntapStep + the rollout's
    // SimulateEndAndStartNextTurn) in lockstep. Read ONLY by Dragonstorm's tutor_to_battlefield
    // resolution (put min(spells_cast_this_turn, Dragons-left) Dragons -- the counter already counts
    // Dragonstorm's own cast, so it equals storm copies + the original). Turn-scoped and consumed
    // WITHIN a single first-main plan application (rituals -> Dragonstorm), exactly like floating_mana
    // above; therefore -- like floating_mana -- it is NEVER folded into BuildSimKey (it is 0 at every
    // first-main dedup boundary and the combo never spans one). Byte-identical for every deck without
    // a tutor_to_battlefield card: the field is written but read by nothing else and folded nowhere.
    int                      spells_cast_this_turn = 0;
    // Summed MANA VALUE of the spells behind spells_cast_this_turn (Call Forth the Tempest's
    // damage clause: "equal to the total mana value of other spells you've cast this turn" --
    // the reader subtracts its own MV once). Incremented at EXACTLY the five sites that ++ the
    // storm counter (CastSpellFromHand, apply_one, PushFreeCast, the Garth copy-cast, and
    // CastOffSuspend) and reset at the same two turn starts, so the pair can never desync.
    // Folded into state keys ONLY when deck_reads_mv_cast (below) -- an unconditional fold
    // would shift every storm-deck key and give up byte-identity to record a field that is
    // read by nothing in those decks (same guard rationale as opponent_library_dealt).
    int                      mv_cast_this_turn = 0;
    // P5 SNAPCASTER MAGE'S GRANT ("target instant or sorcery card in your graveyard gains flashback until end of
    // turn"): the granted graveyard CARDS, each encoded FlashbackGrantKey(controller, card m_number) (0 = empty slot).
    // The grant belongs to the TARGET card (it survives Snapcaster leaving) and ends at cleanup: cleared by
    // GameEngine::CleanupStep / UntapStep and TurnSolver::SimulateEndAndStartNextTurn (lockstep). Read by
    // GyCastOptionsNow / GyCastPermissionLegal (kGyFlashbackGrantSourceId) and folded into BuildSimKey (two states
    // differing only in a live grant are different states). A FIXED array, not a vector: GameState is deep-copied at
    // every search node, and six live grants in one turn need six Snapcaster enters (four copies plus Sublime
    // Epiphany token copies) -- AddFlashbackGrant evicts stale entries first and reports a seventh live one. All
    // zero for every deck without etb_grant_flashback_instant_sorcery -> byte-identical keys there.
    // Placed right after an int (4-aligned end) so it adds exactly 24 bytes with no padding on any compiler.
    std::array<int, 6>       flashback_grants{};
    // Deck-level stamp (GoldFishRunner::SetupGame): true iff some card in the deck carries
    // damage_opp_creatures_mv_cast, i.e. something actually READS mv_cast_this_turn. Gates the
    // key folds only; the accumulator itself always runs (cheap, and lockstep is simpler than
    // a conditional increment at five sites).
    bool                     deck_reads_mv_cast = false;
    // Prevent Damage (2026-09-27) -- DECK CONSTANTS stamped by GoldFishRunner::StampDeckTraits.
    //   dmg_events_armed: the deck (main + sideboard) carries a damage-event / lifegain-replacement
    //     card (Tamanoa, Manabarbs, Purity, Rhox Faithmender, Bilbo). Arms the EVENT MODEL in
    //     core/DamageEvents.h: our pain and Manabarbs taps become damage EVENTS whose triggers
    //     resolve at a flush, lifegain goes through the replacement chain, and our own death is a
    //     state-based action. False for every other deck, which keeps its raw `life -=` pain
    //     byte-for-byte (every armed branch is `if (dmg_events_armed)`).
    //   own_death_live: our own life total can LOSE the game (CR 704.5a). True when armed, or for
    //     every deck under the measurement-only MTG_OWN_DEATH_ALL=1 (default OFF) -- the basis for a
    //     later decision to un-gate own death globally. Read by OpponentHasLost below, the
    //     rollout's own-death exit and the executor's main-phase break.
    bool                     dmg_events_armed = false;
    bool                     own_death_live   = false;
    // Does this deck run a card that reads Player::life_gained_this_turn FROM THE BATTLEFIELD,
    // mid-turn? Deck-level stamp (GoldFishRunner::StampDeckTraits), same shape and same rationale as
    // the end-step threshold just below, and it exists for the same reason: the counter is
    // future-determining for such a deck and must join the sim key, but ONLY for such a deck, or
    // every lifegain deck's keys would shift for a value none of them reads.
    //
    // It is a SEPARATE gate from the hand scan and the end-step threshold because the readers are a
    // different KIND. The Fortifying Draught fold scans the HAND (the reader is a spell about to be
    // cast); the Ocelot Pride fold is an END-STEP trigger; this one covers readers that sit on the
    // BATTLEFIELD and convert the counter into something spendable THIS turn:
    //   * Accomplished Alchemist (mana_per_life_gained) -- "{T}: Add X mana of any one color, where
    //     X is the amount of life you gained this turn", i.e. two states with the same life total
    //     but different life_gained_this_turn have DIFFERENT MANA AVAILABLE. A live divergence
    //     source for exactly that is ordinary (Brushland: "{T}: Add {G} or {W}. This land deals 1
    //     damage to you" -- gain one and pain-tap four, or gain none and pain-tap three, and both
    //     land on the same life total with a different X).
    //   * (to come) Blossoming Bogbeast's attack trigger, "+X/+X ... where X is the amount of life
    //     you gained this turn" -- the same counter read off the battlefield, at combat.
    // THIS IS A LIST, and it is meant to grow: a new battlefield reader adds a term to the stamp's
    // scan in StampDeckTraits AND to the reader list in BuildSimKey's fold, and nothing else.
    //
    // DEFAULT FALSE is correct (unlike the ETB-cascade gates below, whose safe direction is true): a
    // false stamp only costs memo HITS for a deck that has no such card, and cannot drop a trigger
    // or change any outcome -- the counter itself always runs.
    //
    // Placed HERE, in the two bools' padding, deliberately: it keeps sizeof(GameState) at 832 (see
    // the size ledger above Dominance.h's static_assert) so the search's per-node copy does not grow
    // by 8 bytes for a deck constant.
    bool                     deck_reads_lifegain_in_play = false;
    // DAMAGE REFLECTION (Stuffy Doll, 2026-11-17) -- DECK CONSTANT stamped by
    // GoldFishRunner::StampDeckTraits: the deck (main + sideboard) carries a damage-reflection param
    // (CardParams::reflect_dealt_damage). Arms the shared creature-damage pipeline in
    // core/DamageReflection.h (dmgrx::): a symmetric sweep (PerformDamageAllCreatures) becomes ONE
    // damage event with per-creature aggregation, an inline SBA pass, and a LIFO of the "is dealt
    // damage" triggers it raised. False for every other deck, which keeps the legacy bodies
    // byte-for-byte (every routed site tests this bool first). Never folded into any key: identical
    // across every pair of states a key could compare. Placed in the padding after the bool above
    // (sizeof(GameState) unchanged).
    bool                     reflect_armed = false;
    // Deck-level stamp (GoldFishRunner::SetupGame), same shape and same rationale as
    // The LARGEST CardParams::endstep_lifegain_threshold over the cards in this deck that carry
    // endstep_lifegain_tokens, i.e. over everything that actually READS
    // Player::life_gained_this_turn at the end step; 0 = no such card. (Was a bare bool
    // `deck_reads_endstep_lifegain` until 2026-09-17, when Resplendent Angel introduced the first
    // threshold above 1.) Ocelot Pride's trigger makes that counter future-determining in a way it
    // was not before (a turn that gained life ends with more permanents than one that did not), so
    // it must join the sim key -- but ONLY for a deck that runs such a card, or every lifegain
    // deck's keys would shift for a value none of them reads. Gates the key fold only; the counter
    // itself always runs.
    //
    // WHY THE MAXIMUM AND NOT A FLAG: at threshold 1 the trigger reads ">0" and never the amount,
    // so a bare marker is the right fold -- a 1-life turn and a 40-life turn are the same position.
    // At threshold 5 (Resplendent Angel) that is FALSE: a 3-life turn and a 7-life turn have
    // genuinely different futures and must not share a memo key. See the fold in TurnSolver's
    // BuildSimKey, which clamps the counter to this maximum.
    int                      deck_endstep_lifegain_max_threshold = 0;
    // ---- ETB-cascade presence gates (GoldFishRunner::StampDeckTraits) -----------------------
    // THEY DEFAULT TRUE, AND THAT DIRECTION IS THE WHOLE SAFETY ARGUMENT. `true` means "do the
    // scan", i.e. the behaviour that existed before these flags, so any path that builds a
    // GameState WITHOUT stamping traits -- the scenario harness is the documented one, see the
    // note at the end of StampDeckTraits -- keeps the old semantics rather than silently skipping
    // a trigger. A flag that is wrongly true costs time; one that is wrongly false drops a
    // trigger. Only ever err true.
    //
    // WHY THEY EXIST: FireEtbWatchers runs on EVERY permanent that enters and walks the whole
    // battlefield several times -- once for devotion, once per player for ascend, once to count
    // Dragons -- each with a LookupCached per permanent, for mechanics most decks do not contain.
    // The cost is O(enters x battlefield), which is quadratic for a deck that makes tokens in
    // bulk. Measured with perf on Fungus (2026-09-17): the cascade was 89.9% of a slow game and
    // CountControlledDragons alone 45.1%, in a deck with no Dragon in it.
    //
    // WHY NOT CardDatabase::Has*(): those predicates already exist (HasQuestAnthem,
    // HasTokenDoubler, HasCounterDoubler) and they DO NOT WORK -- they are computed over m_cards,
    // which is the whole 387-card cards.json, not the deck being played, so they are
    // unconditionally true in every run and gate nothing. The gate has to be per-GAME, stamped
    // from the decklist, which is exactly what deck_reads_mv_cast above already does.
    bool                     deck_has_ascend            = true;   // RefreshCityBlessing
    bool                     deck_has_storied           = true;   // RefreshStoriedLatch
    bool                     deck_has_devotion_creature = true;   // RefreshDevotionCreatures
    bool                     deck_has_dragon_ping       = true;   // Scourge of Valkas' enter ping
    // Same shape, different consumer: LiveSacPayOutlet's board scan (§2b, Utopia Mycon / Skirk
    // Prospector as a last-ranked PAYMENT source). It would otherwise run once per payment on
    // every deck. Defaults true for the reason above -- an unstamped state keeps the scan, and the
    // real gate is the board (no outlet on the battlefield -> no fodder) plus MTG_SAC_OUTLET_PAY.
    bool                     deck_has_sac_mana_outlet   = true;   // IsSacManaOutlet in the list
    // Same shape again, for Brightcap Badger's "each Fungus and Saproling you control has
    // '{T}: Add {G}'". The grant has to be resolved inside the mana-source predicate, which is the
    // single hottest question this engine asks -- so without a per-GAME gate every deck in the
    // suite would pay a board scan per payment for a card only one list plays. Stamped false when
    // no card in the list carries granted_tap_mana_subtypes, which is every deck but this one, and
    // that makes them byte-identical by construction rather than by measurement.
    //
    // Defaults TRUE for the reason above: an unstamped state (a unit test, a --scenario board, a
    // partially built GameState) keeps the scan and stays correct, it just does not skip work.
    // Erring the other way would silently drop mana the board really has.
    bool                     deck_has_mana_grant        = true;   // granted_tap_mana_subtypes in the list
    // Paradise Mantle's equip-borne grant (CardParams::equip_grants_tap_mana_any). Kept apart from
    // deck_has_mana_grant only so LiveManaGrant's early `break` stays valid for the Badger decks:
    // an equip grant can sit anywhere on the board, so its walk cannot stop at the first Badger.
    // Defaults TRUE for the same reason as deck_has_mana_grant (an unstamped state stays correct).
    bool                     deck_has_equip_mana_grant  = true;   // equip_grants_tap_mana_any in the list
    // Same shape once more, for the SPELL-COST REDUCERS: Ruby Medallion (reduces_spell_color),
    // Goblin Warchief / Dragonspeaker Shaman / Stinkdrinker Daredevil / Cid (reduces_spell_subtype),
    // Urza's Incubator (chooses_creature_type) and Ragemonger (reduces_subtype_colored_*).
    //
    // EffectiveSpellCost (ai/ManaPayment.cpp) walks the WHOLE battlefield THREE separate times for
    // these -- a LookupCached per permanent each time -- and two of the three are gated only on the
    // SPELL having any subtype at all, which every creature and every Equipment does. Measured
    // (callgrind, KittyEquipment v2, 2026-10-03): EffectiveSpellCost is 2.16% of the program's
    // instructions in its own right and the single largest caller of LookupCached (33M of 130M
    // calls), on a deck whose only reducer-shaped card is Cid -- and `cards.json` holds all 486
    // cards for every run, so CardDatabase's DB-wide presence bits (HasQuestAnthem and friends)
    // cannot express "this DECK has none". A per-GAME stamp can.
    //
    // THE SET SCANNED is mainboard + sideboard (a wish reaches the sideboard) + the passive
    // opponent's seed-selected 60 (core/OpponentDeck.h). The opponent never casts, so EffectiveSpellCost is
    // only ever asked about OUR spells -- but scanning their list anyway makes the gate sound by
    // construction rather than by that argument, and it costs 60 lookups once per game. Garth
    // One-Eye holds it open, like every other gate here. Tokens have no definition, so they cannot
    // be a reducer.
    //
    // Defaults TRUE for the same reason as the two above: an unstamped state keeps the walks and
    // stays correct. Erring the other way would UNDERCHARGE a spell, which changes play.
    bool                     deck_has_cost_reducer      = true;   // see EffectiveSpellCost
    // Brightcap Badger again, for its OTHER half. PerformEndStepLifegainTokens opens with a hoisted
    // `if (life_gained_this_turn <= 0) return;`, added 2026-09-19 and justified in its own comment
    // as byte-identical because "EVERY one of these triggers is worded 'if you gained life this
    // turn'". The Badger, authored afterwards, falsified that premise: its trigger reads no
    // condition at all (endstep_tokens_unconditional), so the early-out swallowed it outright and
    // on candidate-B Fungus -- a deck that gains no life -- the end-step Saproling NEVER arrived.
    // USER-REPORTED in the play viewer, 2026-09-25: "It doesn't even produce saprolings at the end
    // of turn."
    //
    // The early-out is still worth keeping for the conditional family (it turns the common no-life
    // turn into one integer test instead of a board walk with a LookupCached per permanent), so it
    // is gated on this stamp rather than deleted. Stamped false when no card in the list carries
    // endstep_tokens_unconditional -- every deck but this one -- which keeps their fast path
    // byte-identical by construction.
    //
    // DEFAULTS TRUE, the same safety direction as its siblings above: an unstamped state (a unit
    // test, a --scenario board) does the scan and stays CORRECT, it merely skips no work. Erring
    // the other way is precisely the bug this field exists to fix.
    bool                     deck_has_unconditional_endstep_tokens = true;
    // TWO MORE OF THE SAME, found 2026-09-19 by re-reading the cascade after the three above were
    // added. Those three closed the walks whose guard sat OUTSIDE the loop; these two are the ones
    // whose guard sits INSIDE it, which is the same defect wearing a param check:
    //
    //   FireEtbWatchers         -- the "each other Angel you control" scan (Giada, param
    //                              other_subtype_enters_counters_per_each). Entered for ANY
    //                              entering creature, and only then does it test the param, once
    //                              per permanent, each behind a LookupCached.
    //   FireCreatureEnterWatchers -- the optional-cost counter scan (Emiel, param
    //                              other_creature_etb_counter_cost). Same shape, same per-enter
    //                              cost, no entrant-side gate at all.
    //
    // Both therefore cost O(battlefield) per CREATURE ENTERING on every deck in the repo, to find
    // a param almost none of them have. That is the exact shape of the Dragon count (45% of a slow
    // game) and it matters for the same reason: a token deck routes CreateToken through this
    // cascade, so the cost is O(tokens x board) -- quadratic -- and Fungus reaches 364 permanents
    // in rollouts against a real board of 15. The other three watcher scans in the same function
    // (graveyard-enter team counters, Dragon Tempest's haste, Puresteel's equipment draw) are
    // already cheap for this shape: each is gated on the ENTRANT first (entered from a graveyard /
    // has flying / is an Equipment), so a vanilla token never reaches their walks and they are
    // deliberately left alone rather than given a flag they do not need.
    //
    // Same safety rule as the block above: DEFAULT TRUE == do the scan == the old behaviour, so an
    // unstamped GameState (the scenario harness) keeps every trigger. Only ever err true.
    bool                     deck_has_subtype_enter_counters = true;  // Giada-style "each other X"
    bool                     deck_has_etb_counter_payer      = true;  // Emiel-style optional cost
    // A THIRD OF THE SAME SHAPE, found 2026-09-24. The paragraph above claims the remaining three
    // watcher scans in FireEtbWatchers are "already cheap ... each is gated on the ENTRANT first".
    // That inventory was INCOMPLETE: it missed a FOURTH, the SELF-BOUNCE scan (Breaching
    // Dragonstorm clause 2, param self_bounce_on_etb_subtype), which has no entrant gate at all --
    // not "has flying", not "is an Equipment", nothing. It runs a full battlefield walk with a
    // LookupCached per permanent for EVERY permanent that enters, on every deck, and it does not
    // even take the Permanent::def_absent short-circuit, so a Saproling board pays ~200 lookups per
    // token created. That is the same O(tokens x board) quadratic the two flags above were added to
    // remove, sitting one block further down the same function.
    //
    // Same safety rule as the two above, for the same reason: DEFAULT TRUE == do the scan == the
    // old behaviour, so an unstamped GameState (the scenario harness) keeps every trigger. Only
    // ever err true. Stamped false only when no card in the decklist carries the param at all.
    bool                     deck_has_self_bounce_etb        = true;  // Breaching Dragonstorm cl. 2
    // AND A FIFTH, found 2026-10-03 -- and it is the LARGEST of the family by a wide margin, which
    // is why the two inventories above both missed it: it DOES have an entrant gate, so it reads as
    // one of the "already cheap" ones. The gate is `newcomer.card.IsCreature() || is_animated`, and
    // on a Saproling deck EVERY entrant is a creature, so the gate never fires and the scan runs in
    // full on every token. Worse, the scan IS the soulbond presence test -- it walks the whole
    // battlefield looking for a soulbond permanent, so with no soulbond card in the deck it never
    // takes its early `break` and always pays the complete O(board) walk.
    //
    // MEASURED on the candidate-b floor pass (perf, 24 threads, Profile build, 150 s):
    // FireEtbWatchers is 15.07% of ALL runtime -- 7.4x the next symbol -- and `perf annotate` puts
    // 50.39%+24.15%+12.26% of it on the two field reads of this one loop, striding 0x128 (296 B =
    // sizeof(Permanent)) so every permanent costs a fresh cache line to read one byte.
    //
    // Same safety rule as the four above: DEFAULT TRUE == do the scan == the old behaviour. A CLEAR
    // bit is what proves the fold sound -- no soulbond card in the deck means the loop provably
    // cannot find one, so skipping it is byte-identical rather than an approximation.
    bool                     deck_has_soulbond               = true;  // Silverblade Paladin & co.
    // AND A FOURTH, same day, same shape -- but this one is a DEAD GUARD rather than a missing one.
    // DoublerShift (Doubling Season) already opens with
    //     if (for_tokens ? !db.HasTokenDoubler() : !db.HasCounterDoubler()) { return 0; }
    // and its comment calls that "the MaxHandSizeAnthemMax idiom". IT IS NOT. MaxHandSizeAnthemMax
    // works because it compares a DB constant against a live GAME value (the controller's hand
    // size), so it can actually be false. HasTokenDoubler is a bare DB predicate over all 387 cards
    // in cards.json -- exactly the failure this block's own header documents -- so it is TRUE in
    // every run of every deck and gates nothing. DoublerShift therefore walks the whole battlefield
    // on every token-creation event on every deck in the repo.
    //
    // These two stamps make that guard live: per GAME, off the decklist. Fungus is unaffected (it
    // really does play Doubling Season) -- the beneficiaries are every other token deck, which pays
    // an O(battlefield) walk per token today to discover it owns no doubler.
    bool                     deck_has_token_doubler          = true;  // Doubling Season, token half
    bool                     deck_has_counter_doubler        = true;  // ... and its counter half
    // AND A FIFTH, 2026-09-24 -- the BIGGEST of the family, and the one every previous pass walked
    // straight past because it does not look like the others. This is not a guard buried inside a
    // walk: it is FireCreatureEnterWatchers' OWN top-level loop, the "whenever another creature
    // enters" cascade (Soul Warden / Suture Priest / Youthful Valkyrie / Hamletback Goliath).
    //
    // It was already tightened as far as a PER-PERMANENT test can go -- Permanent::def_absent skips
    // tokens without a lookup, and CardDefinition::enter_watcher folds six CardParams probes into
    // one byte -- and its own comment records the result: *"Fungus walks 2.9 BILLION permanents
    // through here in a 150-game run and all but a handful of them answer no."* That is the tell.
    // When a loop is already this tight and still tops the profile, the remaining cost is the
    // ITERATION COUNT, and no per-permanent predicate can remove it. Only a per-GAME answer can.
    //
    // MEASURED (perf, Profile build, candidate-B Fungus gi=242, the worst game in a 300-game arm):
    // FireCreatureEnterWatchers is 12.20% SELF, the single hottest symbol in the profile -- ahead of
    // ComputeLordBonus (5.70% + 4.50% in its lambda) and CreateToken (4.60%). Same O(enters x board)
    // quadratic as the rest of this family, reached because CreateToken routes through the cascade.
    //
    // WHY THE STAMP IS BYTE-IDENTICAL BY CONSTRUCTION, not by measurement: the flag is stamped from
    // DefHasCreatureEnterWatcher -- the SAME six-term disjunction that computes the per-definition
    // `enter_watcher` byte the loop tests. So "no card in the decklist satisfies it" and "every
    // permanent in the loop answers no" are the same statement, and skipping the loop cannot change
    // a trigger. Keep the two in lockstep: a new watcher clause needs a term in that one function
    // and nothing here.
    //
    // 19 of the 25 committed decklists carry NO creature-enter watcher at all. Fungus's SHIPPED list
    // is not among them (4 Essence Warden), which is exactly why this never surfaced on the deck it
    // costs the most -- candidate B, which cut them, pays a full board walk per token for nothing.
    //
    // Gates ONLY that first loop. The Emiel optional-cost scan below it has its own flag
    // (deck_has_etb_counter_payer) and its param is NOT one of the six terms, so an early return
    // from the whole function would have silently dropped it; the self-inclusive tail reads only the
    // ENTRANT's own definition and is O(1). Same safety rule as the four above: DEFAULT TRUE == do
    // the walk == the old behaviour, so an unstamped GameState (the scenario harness) keeps every
    // trigger. Only ever err true.
    bool                     deck_has_creature_enter_watcher = true;  // Soul Warden-style cascade
    // AND A SIXTH, 2026-10-06 -- the land-Aura walkers (Wild Growth / Fertile Ground / Overgrowth /
    // Trace of Abundance). LandAuraBonus, LandAuraAddToPool, LandAuraColorMask and AnyColorLandAuras
    // (SpellEffects.h) each walk the WHOLE battlefield for an Aura attached to ONE land, and the mana
    // layer asks them per land per payment question, so the cost is O(lands x battlefield) on every
    // deck. A deck with no land Aura gets 0 from every one of them; the walk was 1.2% of a
    // SelesnyaLifegain keep-gen rollout's instructions just to learn that (callgrind,
    // docs/design/selesnya-keepgen-bulk-cost.md). Stamped from the SAME predicate the walkers test
    // (`is_land_aura`), mainboard + sideboard, held open by Garth -- so a clear bit proves every walk
    // would have found nothing. DEFAULT TRUE == walk == the old behaviour for an unstamped state.
    bool                     deck_has_land_aura              = true;  // Wild Growth & co.
    // AND A SEVENTH, 2026-10-15 -- the LANDFALL dispatch (OnLandEntered, SpellEffects.h). Unlike the
    // six above this one gates a walk that did not exist before: the dispatch is new, and the stamp
    // is what lets it be added at every land-entry site of every deck for the cost of one bool test.
    // Stamped from DefHasLandfallTrigger -- the SAME disjunction the per-definition
    // `landfall_watcher` byte is computed from -- so a clear bit PROVES the walk would find no
    // watcher (byte-identical by construction, the deck_has_creature_enter_watcher argument). Garth
    // holds it open. DEFAULT TRUE == walk, so an unstamped GameState (the scenario harness, a unit
    // test) keeps every trigger. Only ever err true.
    bool                     deck_has_landfall               = true;  // Avenger / Baloths / Omnath & co.
    // AND AN EIGHTH, 2026-10-15 -- "you may play lands from the top of your library" (Courser of
    // Kruphix, CardParams::play_lands_from_library_top). Gates TopLandPlayStaticSource's battlefield
    // walk, which every land enumeration, breakpoint arming site and greedy land drop now asks. Stamped
    // from the param itself, mainboard + sideboard, Garth holding it open, so a clear bit PROVES the
    // walk finds nothing (dead-code elimination, no lever). DEFAULT TRUE == walk, so an unstamped
    // GameState (the scenario harness, a unit test) can never silently lose a Courser. Only ever err true.
    bool                     deck_has_top_land_play          = true;  // Courser of Kruphix
    // P6 -- "you may play lands from your graveyard" (Crucible of Worlds, Icetill Explorer;
    // CardParams::play_lands_from_graveyard). The graveyard twin of deck_has_top_land_play: gates
    // GyLandPlayStaticSource's battlefield walk (every land enumeration, breakpoint arming site, greedy drop and
    // the extra-drop re-arm ask it). Stamped from the param, mainboard + sideboard, Garth holding it open, so a
    // clear bit PROVES the walk finds nothing. DEFAULT TRUE == walk (an unstamped scenario / unit state keeps the
    // permission). A DECK CONSTANT: never folded. Only ever err true.
    bool                     deck_has_gy_land_play           = true;  // Crucible of Worlds / Icetill Explorer
    // Maze's End I3 -- Exploration's static extra land drops (CardParams::static_extra_land_drops). Gates the
    // untap-step walk (StaticExtraLandDrops) and the site-10 "drop still open after a land" route
    // (TurnSolver::LandDropNewlyOpen). DEFAULT TRUE == walk (an unstamped scenario/unit state keeps the drops);
    // StampDeckTraits clears it for every deck without the param, so no other deck's play moves.
    bool                     deck_has_static_land_drops      = true;
    // ...and the crossing land puts (Burgeoning's opponent-land-play put, Manabond's end-step dump): gates their
    // battlefield walks and the BoundaryFan digit. Same convention.
    bool                     deck_has_crossing_land_put      = true;
    // Deeproot Pilgrimage's tap-event watcher. Default true keeps hand-built scenario
    // states faithful; StampDeckTraits clears it only when the deck cannot contain one.
    bool                     deck_has_deeproot_pilgrimage   = true;
    // ...and the LAND-SEARCH cluster (core/LandSearch.h; Rampant Growth, Cultivate, Search for
    // Tomorrow, Evolving Wilds, Myriad Landscape, Khalni Heart Expedition, Primeval Titan): stamped
    // from `land_search_count > 0`, the master gate every land-search param hangs off, so a clear bit
    // PROVES no land-search source exists -- the per-node axis fan, the attack-trigger walk and its
    // projection are skipped (dead-code elimination, byte-identical). Garth holds it open. DEFAULT
    // TRUE == walk, the same only-err-true rule as above.
    bool                     deck_has_land_search            = true;
    // ...and a NINTH, 2026-10-15 (Landfall perf) -- "whenever another <subtype> you control enters, draw"
    // (CardParams::draw_on_other_subtype_enter). FireEtbWatchers walked the whole battlefield with a
    // LookupCached per permanent for EVERY entrant to find such a watcher, so a token-making deck paid
    // O(entrants x board) to learn there is none (~1% of a heavy Landfall game: Avenger's Plants,
    // Baloths' Beasts). Stamped from the param itself, mainboard + sideboard, Garth holding it open, so
    // a clear bit PROVES the walk finds nothing (dead-code elimination, no lever). The opponent's
    // entrants keep the walk (OpponentDeck.h's list is not described by the stamp). DEFAULT TRUE ==
    // walk, the only-err-true rule.
    bool                     deck_has_other_subtype_enter_draw = true;
    // AND 2026-10-17 -- a SCRY WATCHER (Galadriel of Lothlorien, CardParams::
    // scry_reveal_land_to_battlefield): gates FireScryWatchers' battlefield walk at the tail of every
    // ScryTop, and (with deck_has_landfall) the land-drop POSITION axis -- a land played after
    // Galadriel is cast starts a reveal chain, one played before it does not (LandOrderMatters).
    // Stamped from the param, mainboard + sideboard, Garth holding it open. DEFAULT TRUE == walk.
    bool                     deck_has_scry_watcher           = true;  // Galadriel of Lothlorien
    // AND 2026-10-18 -- a LOOK-TOP enter watcher (Risen Reef, CardParams::enters_look_top_land_or_hand):
    // gates the look-top pending queue's record walk in FireCreatureEnterWatchers' caller, the search's
    // look-top pin axis (AppendSubdecisionAxes) and its PlanOpensBreakpoint site-10 clause. Stamped
    // from the param, mainboard + sideboard, Garth holding it open, so a clear bit PROVES no look-top
    // trigger can be recorded (dead-code elimination, no lever). DEFAULT TRUE == walk.
    bool                     deck_has_look_top_watcher       = true;  // Risen Reef
    // AND 2026-10-28 -- a SAME-PHASE MANA UNTAPPER: a card that can untap a tapped mana source while
    // its float still stands (Cloud of Faeries / Peregrine Drake etb_untap_lands, Reality Spasm
    // untap_x_mana_sources, Arbor Elf's Forest untap, Wirewood Lodge, Staff of Domination's creature
    // untap, Galvanic Alchemist's soulbond untap, Seedcradle Witch). Read by the payment refine
    // (MTG_PAY_REFINE, ManaOracle.cpp): with such a card in the deck, an untapped source does NOT
    // dominate the same source tapped plus the mana it floated -- the untap refunds the tapped one
    // and the float stays -- so the refine may not trade a floated unit for a released source.
    // Stamped from the params, mainboard + sideboard (Garth's six fixed copies untap nothing, so he does
    // not hold it open). DEFAULT TRUE == no trade, so an unstamped GameState (the scenario harness, a
    // unit test) only ever errs safe.
    bool                     deck_has_mana_untapper          = true;
    // AND 2026-10-17 -- the NIV-MIZZET DRAW/DAMAGE LOOP (CardParams::draw_trigger_damage,
    // cast_trigger_instant_sorcery_draw, aura_damage_trigger_draw, soulbond_damage_trigger_draw).
    // Gates ResolveDrawTriggers' flush (called after every draw-producing resolution in both worlds)
    // and OnCreatureDealtDamageToOpponent's combat hook, so every deck without such a card pays one
    // bool test per flush point. Stamped from the four params, mainboard + sideboard, Garth holding it
    // open, so a clear bit PROVES no permanent can carry either trigger (dead-code elimination, no
    // lever). DEFAULT TRUE == run the flush (an unstamped GameState -- the scenario harness, a unit
    // test -- keeps every trigger), the only-err-true rule.
    bool                     deck_has_draw_ping : 1          = true;
    // A mainboard or reachable sideboard card has dredge. Default true keeps
    // unstamped scenario states conservative; stamped ordinary decks skip the
    // graveyard eligibility scan at every draw.
    bool                     deck_has_dredge : 1             = true;
    bool                     deck_has_turn_gods : 1          = true;
    // deck_has_land_aura's sub-gate, 2026-11-10 (Hydras), a BITFIELD beside the three above (their byte had
    // room; sizeof(GameState) unchanged): a GLOBAL land-tap bonus source (Vernal Bloom, Gauntlet
    // of Power, Nissa's static -- CardParams::land_tap_bonus). Those ride the land-Aura readers, so a deck
    // with one also stamps deck_has_land_aura; THIS bit lets every land-Aura deck WITHOUT one skip the
    // extra battlefield walk for global sources (a clear bit proves the walk finds none). Same stamp
    // discipline: mainboard + sideboard, Garth holds it open, DEFAULT TRUE for an unstamped state.
    bool                     deck_has_land_tap_bonus : 1     = true;  // Vernal Bloom & co.
    // Can any land on the battlefield become an Island (LandTypeChangedToIsland)? Only a land Aura with
    // land_aura_sets_island or a kicked Tide Shaper (kicked_etb_target_land_island, whose kicked face copies
    // the printed card's params) can do it, so a clear bit PROVES the per-land battlefield walk finds nothing:
    // dead-code elimination, no lever (P13 2026-11-12: the walk ran once per land per mana query, ~2% of
    // Hydras' d5 wall). Same stamp discipline: mainboard + sideboard, Garth holds it open, DEFAULT TRUE.
    bool                     deck_has_islandize : 1          = true;
    // BLOOD SUN (2026-11-20, docs/design/blood-sun-pipeline.md 2.2): the mainboard or sideboard holds a card with
    // CardParams::lands_lose_nonmana_abilities. DECK CONSTANT (StampDeckTraits), never folded; gates
    // LandNonManaAbilitiesSuppressed's battlefield walk (core/LandAbilityLoss.h), so a clear bit PROVES no land has
    // lost an ability and every other deck pays one bool test per land-entry / tap-pain chokepoint. Garth holds it
    // open like the rest. DEFAULT TRUE: an unstamped state (a unit test, the scenario harness before its stamp)
    // walks, which finds a Blood Sun only where one is.
    bool                     deck_has_land_ability_loss : 1  = true;
    // Gauntlet of Power's chosen-colour anthem (CardParams::chosen_color_pump_*): gates ComputeLordBonus's
    // battlefield walk when the caller passes no prefiltered anthem list. cards.json holds every deck's
    // cards, so a DB-wide constant would always be true; this per-game stamp is the real gate. Same
    // discipline: mainboard + sideboard, Garth holds it open, DEFAULT TRUE for an unstamped state.
    bool                     deck_has_chosen_color_pump : 1  = true;  // Gauntlet of Power
    // CONTROL-MODE BLOCKING (2026-12-02; ai/Blocking.h ctrlblock::BlockerPossibleThisTurn), a BITFIELD in the same
    // byte: the mainboard or sideboard holds a card that can put a creature onto the OPPONENT's side
    // (CardParams::taps_spawn_opp_token Forbidden Orchard, etb_opp_creates_tokens Hunted Phantasm,
    // cumulative_upkeep_opp_token Varchild's War-Riders, ltb_exiled_owner_illusion_token Skyclave Apparition,
    // pharika_exile_cost Pharika). DECK CONSTANT (StampDeckTraits), never folded; read ONLY under a blocking policy
    // (CtrlBlockerPossible), so every goldfish game is byte-identical. A clear bit PROVES no defender creature can
    // arrive mid-turn from the goldfisher's own cards. Garth holds it open. DEFAULT TRUE (an unstamped state keeps
    // every "the opponent may block" premise live).
    bool                     deck_may_gift_creature : 1      = true;
    // 2026-11-13 (Spirits), a BITFIELD in the same byte (sizeof(GameState) unchanged): the deck holds a card
    // with each_player_draw_cap_per_turn (Spirit of the Labyrinth). DECK CONSTANT (StampDeckTraits, mainboard
    // + sideboard); arms the per-turn draw cap (core/DrawCap.h: drawcap::CapPerTurn returns 0 at once when it is
    // false), so every other deck is byte-identical. Never folded itself (deck constant); for a cap deck
    // BuildSimKeyBase folds cards_drawn_this_turn. DEFAULT FALSE: an unstamped unit-test state has no cap (a
    // test sets it).
    bool                     deck_has_draw_cap : 1           = false;
    // 2026-11-13 (Spirits, Usher of the Fallen's BOAST), a BITFIELD in the same byte (sizeof(GameState)
    // unchanged): the mainboard holds a card with CardParams::activate_only_if_attacked_this_turn. DECK CONSTANT
    // (StampDeckTraits); arms NoteAttacksDeclared's per-attacker count for such an attacker ONLY (no other
    // creature's count is ever set, so no key fragments), deliberately NOT deck_has_extra_combat, which also
    // switches on the rollout's phase stamps and switches off kill-only shortcuts. DEFAULT FALSE: an
    // unstamped state counts nothing (a unit test sets it). Never folded (deck constant); the count it arms
    // is folded wherever Moraug's already is (BuildSimKey, dominance::Build, the fungibility keys).
    bool                     deck_has_attack_count : 1       = false;
    // NABAN, DEAN OF ITERATION (W1-1 E, 2026-12-24), a BITFIELD in the same byte (sizeof(GameState) unchanged): the
    // mainboard or sideboard holds a card with CardParams::etb_trigger_doubler_subtype. DECK CONSTANT (StampDeckTraits,
    // Garth holds it open), never folded; gates EtbTriggerReps' battlefield walk (SpellEffects.h), so a clear bit PROVES
    // every enter fires its triggers once and every other deck pays one bool test per enter. DEFAULT TRUE: an unstamped
    // state (a unit test, the scenario harness) walks, which finds a doubler only where one is.
    bool                     deck_has_etb_doubler : 1        = true;
    // P14 (control decks, 2026-12-24), a BITFIELD in the same byte (sizeof(GameState) unchanged): an "Enchant player"
    // Aura (CardParams::enchant_player: Curse of Death's Hold, Curse of Misfortunes, Overwhelming Splendor, Paradox
    // Haze) can be on the battlefield -- the mainboard or sideboard holds one, or (duel) the OTHER side's does
    // (duel::ArmCrossSide). DECK CONSTANT (StampDeckTraits, Garth holds it open), never folded; gates the per-player
    // static walk in ComputeLordBonus (PlayerCursePT), the toughness SBA's negative-static read and the curse SBA
    // checkpoint, so a clear bit PROVES no creature carries a player-Aura modifier and every other deck pays one bool
    // test. DEFAULT TRUE: an unstamped state (a unit test, the scenario harness) walks, finding a Curse only where one is.
    bool                     deck_has_player_auras : 1       = true;
    // 8 Rack R8-E (2026-12-28), a BITFIELD in the same byte (sizeof(GameState) unchanged): a static ATTACK RESTRICTION
    // (CardParams::static_attack_max_power_hand_size: Ensnaring Bridge) can be on the battlefield -- the mainboard or
    // sideboard holds one, or (duel) the OTHER side's does (duel::ArmCrossSide). DECK CONSTANT (StampDeckTraits, Garth
    // holds it open), never folded; gates BridgeForbidsAttack's battlefield walk, so every other deck pays one bool test
    // per attacker. DEFAULT TRUE: an unstamped state (a unit test) walks, finding a Bridge only where one is.
    bool                     deck_has_attack_statics : 1     = true;
    // Does the deck hold an upkeep SAC-TUTOR (CardParams::upkeep_sac_tutor_creatures: Defense of the Heart)?
    // DECK CONSTANT, stamped by StampDeckTraits (mainboard + sideboard, Garth holding it open); gates the
    // searched put-list fan (MTG_DOTH_AXIS) so every deck without one never walks its battlefield for a
    // trigger at a turn boundary. DEFAULT TRUE (an unstamped state -- a unit test -- keeps the walk). In the
    // 1-byte hole before draw_trigger_mark (gdb ptype /o: 825; sizeof(GameState) unchanged).
    bool                     deck_has_sac_tutor              = true;
    // The draw-trigger WATERMARK: how many of the ACTIVE player's cards_drawn_this_turn have already
    // had their "whenever you draw" triggers resolved. ResolveDrawTriggers processes exactly the
    // draws in (draw_trigger_mark, cards_drawn_this_turn] and advances it, which makes every flush
    // IDEMPOTENT -- a nested flush (an activation inside a resolution, a cascade apply inside an
    // apply) can never double-ping, and a flush site that was missed only DELAYS the triggers to the
    // next flush, it cannot drop them. Reset with cards_drawn_this_turn at BOTH untap sites (lockstep).
    // TRANSIENT: it equals cards_drawn_this_turn at every point a state key is built (every apply /
    // resolution boundary flushes), and cards_drawn_this_turn is already folded, so it needs no fold of
    // its own; it stays 0 forever on a deck that is stamped false. int16_t in the bool padding before
    // casts_remaining_this_turn, so sizeof(GameState) does not move (measured).
    std::int16_t             draw_trigger_mark               = 0;
    // SUMMON: LEVIATHAN II / III (Sea Creatures I3): "Until end of turn, whenever a Kraken, Leviathan, Merfolk,
    // Octopus, or Serpent attacks, draw a card." The number of live until-end-of-turn INSTANCES (one per resolved
    // chapter carrying CardParams::saga_eot_attack_draw_chapter_mask; two Leviathans give two, and each declared
    // attacker of a listed subtype draws once per instance). The subtype filter is NOT stored: it is the one
    // definition in the card pool carrying the param (EotAttackDrawFilterDef, SpellEffects.h, which aborts if a
    // second definition with a different list ever appears). Set by FireSagaChapter at the draw step (AdvanceSagas,
    // both worlds), read at declare-attackers (ApplyAttackDrawTriggers, both worlds), cleared at the next untap in
    // BOTH worlds (GameEngine::UntapStep / SimulateEndAndStartNextTurn -- equivalent to "until end of turn" here,
    // the passive opponent's turn has no attackers). FUTURE-DETERMINING within the turn: folded value-gated (only
    // when nonzero) into the dominance key, the sim key and the plan-cache scalar key, so every other deck's keys are
    // byte-identical. Also opens this turn's post-combat main (SeaCreaturesProvider::RestrictedSecondMainLive). In the
    // 2-byte hole after draw_trigger_mark (sizeof(GameState) unchanged).
    std::uint8_t             eot_attack_draw_n = 0;
    // The COLOURS this deck's SPELLS can spend (bit c = Color c, W..G): every nonland card's coloured pips --
    // mainboard + sideboard, hybrid halves included; Garth holds every bit (the deck_creature_pip_colors shape, all
    // nonland cards instead of creatures). DECK CONSTANT, stamped by StampDeckTraits; default all five (= every
    // colour may matter) for a state not built through it. Read ONLY by MazesEndProvider::ManaSourceRank
    // (MTG_MAZE_RANK_SPENDABLE): a colour no spell in the list carries is no flexibility, so an Azorius Guildgate
    // in this list ranks as the mono-blue source it is. In the 3-byte hole after eot_attack_draw_n (sizeof unchanged).
    std::uint8_t             deck_spell_pip_colors = 0x1F;
    // The list's MAJOR spell colour (0..4 = Color W..G; 0xFF = none): the colour carried by STRICTLY more nonland
    // card copies (mainboard, hybrid halves included) than any other. Maze's End: G (Exploration, Burgeoning, Sylvan
    // Scrying, Manabond, Archdruid's Charm -- 15 copies) over U (Guild Summit, 4) and R (Gates Ablaze, 1). DECK
    // CONSTANT, stamped by StampDeckTraits beside deck_spell_pip_colors (0xFF with Garth); 0xFF for a state not
    // built through it. Read ONLY by MazesEndProvider::ManaSourceRank (MTG_MAZE_RANK_SPENDABLE): within one rung of
    // the spend ladder a source that makes this colour pays LAST. In the hole after deck_spell_pip_colors.
    std::uint8_t             deck_spell_major_color = 0xFF;
    // "You can cast only one more spell this turn" (Irencrag Feat, CardParams::max_casts_after) enforced
    // at EXECUTION time: -1 = no restrictor active (unlimited); otherwise the number of ADDITIONAL spells
    // still castable this turn. Installed when a max_casts_after spell is cast, decremented at every later
    // cast (hand OR staged, e.g. an Apex-of-Power-exiled Dragonstorm), and blocks a cast at 0. The static
    // subset checks in EnumeratePlans/consider only APPROXIMATE this (rank-based + blind to staged casts),
    // so this is the authoritative enforcement. Turn-scoped: reset to -1 at every turn start alongside
    // spells_cast_this_turn. Read by nothing else and folded into NO state key -> byte-identical for every
    // deck without a max_casts_after card (stays -1, so the guard and update below are inert).
    int                      casts_remaining_this_turn = -1;
    // POST-COMBAT PRODUCTIVITY markers (USER 2026-08-19: "limit the search to productive options
    // and skip it for unproductive ones"). Stamped by SimulateCombat / the executor's combat phase
    // with the active player's hand and battlefield sizes as combat BEGINS, so the post-combat main
    // can ask the one question that decides whether it has anything to do that main 1 could not:
    // did combat CREATE a resource? A card drawn mid-combat (Armored Skyhunter's put firing
    // Puresteel Paladin) grows the hand; an Equipment put onto the battlefield mid-combat grows the
    // battlefield. Two ints rather than a hand snapshot on purpose -- GameState is copied on every
    // plan application (12.5% of one profile), so this must not allocate. -1 = not stamped (no
    // combat yet this turn), which every consumer treats as "assume productive".
    int                      hand_size_at_combat       = -1;
    int                      battlefield_at_combat     = -1;
    // MAIN-1 START HAND (the main-2 land drop offers only lands NOT in it -- TurnSolver's
    // HeldLandBarredFromMain2; distinct from the condemnation m1_hand): which deck cards (m_number 0..127)
    // were in the active player's hand when this turn's pre-combat main began. Stamped at
    // GameEngine::MainPhase(pre) and at the end of TurnSolver's SimulateEndAndStartNextTurn.
    // m1start_hand_turn != turn_number => not stamped this turn (every card reads as NEW). No allocation:
    // GameState is copied on every plan application.
    uint64_t                 m1start_hand_mask[2]      = { 0, 0 };
    int                      m1start_hand_turn         = -1;
    // MAIN-2 STAGER marker (a provider's main-2 rule -- burn's MTG_BURN_M2_RULE, DecisionProvider::
    // RestrictsMain2Casts): the TURN a stages_cards spell (Light Up the Stage) was CAST in this turn's
    // post-combat main, and which deck cards (m_number 0..127) were ALREADY staged at that moment, so
    // "played off a main-2 Light Up" can be read as either everything after it (the broad reading) or
    // only the cards it exiled (MTG_BURN_M2_NARROW). Stamped by NoteMain2StagerCast (ManaPayment.h) at
    // the cast in both worlds (TurnSolver's apply_one, AIEngine::CastSpellFromHand) and ONLY when the
    // provider restricts main 2 -- so every other deck never writes it. m2_stage_turn != turn_number =>
    // no main-2 stager this turn. Folded into BuildSimKey only when live (value-gated). No allocation.
    int                      m2_stage_turn             = -1;
    uint64_t                 m2_prestaged_mask[2]      = { 0, 0 };
    uint64_t                 game_seed             = 0;   // seed used to set up this game; used for mulligan reshuffles
    uint64_t                 search_count          = 0;   // # library SEARCHES (fetch/tutor) this game; seeds the
                                                          // deterministic mid-game shuffle (ShuffleAfterSearch).
                                                          // Copied with state so the search rollout reproduces the
                                                          // same shuffle the executor will -> lockstep. LIVE by
                                                          // default; MTG_NO_SEARCH_SHUFFLE opts out.
    // Shuffle-variance instrument (SaltSeed): an INDEPENDENT salt folded into the deterministic
    // shuffle seeds so the SAME game (fixed game_seed / decisions) can be replayed with different
    // shuffle REALISATIONS. shuffle_salt salts MID-GAME shuffles only (SearchShuffleSeed / Gamble),
    // holding the opening fixed; shuffle_salt_opening additionally salts the initial deck shuffle +
    // mulligan reshuffles (vary the opening too). Both DEFAULT 0 -> SaltSeed is the identity ->
    // byte-identical to the un-instrumented engine. Copied with state so rollout+executor use the
    // same salt -> lockstep/commit-the-line preserved WITHIN each realisation (each salt is an
    // ordinary deterministic-seeded game). Set once per game from MTG_SHUFFLE_SALT[_OPENING].
    uint64_t                 shuffle_salt          = 0;
    uint64_t                 shuffle_salt_opening  = 0;
    // Clairvoyance-decoupling instrument (ANALYSIS ONLY, opt-in MTG_SHUFFLE_SALT_SEARCH): the salt
    // the SEARCH/rollout evaluation uses for its mid-game shuffles, which may DIFFER from shuffle_salt
    // (the salt the real executor resolves). When they differ, the clairvoyant search plans against a
    // reshuffle the real game will NOT deal -- so a decision that only wins because the search foresaw
    // a specific reshuffle (a clairvoyance artifact) collapses, while a decision good on its features
    // (a sound heuristic) survives. Which salt is used is selected per-shuffle by the thread-local
    // g_shuffle_eval flag (true inside SimulateToEnd / EnumerateEarliestWins / RolloutWinTurn). Defaults
    // EQUAL to shuffle_salt (set at game setup) -> byte-identical / lockstep intact for normal play.
    uint64_t                 shuffle_salt_search   = 0;
    // Non-owning pointer to this game's passive opponent-spawn schedule (creatures to place on
    // the opp side at scheduled turns). Read-only after setup but copied into every search node;
    // a pointer (like m_provider) drops the per-node vector copy. Owner is the program-lifetime
    // PATTERNS table in GoldFishRunner (PopulateOpponentSpawns). nullptr -> no spawns.
    const std::vector<OpponentSpawn>* opponent_spawns = nullptr;
    int                      vial_target_mv        = 0;   // most common creature MV in the deck; Aether Vial stops here
    // Deck-level input to the main-phase classifier (GoldFishRunner::DeckFeedsCombat, stamped by
    // SetupGame): does ANY card in the deck feed the attack when cast pre-combat? False collapses
    // the classifier's BOTH classes and Main1-by-doubt default to Main2 (USER rule: a deck with no
    // main-1 effects casts EVERYTHING second main, draws included). Default TRUE = the wide/safe
    // reading for any state not built through SetupGame.
    bool                     deck_feeds_combat     = true;
    // Does this game PLAY a post-combat main at all (GoldFishRunner::DeckUsesSecondMain, stamped
    // by SetupGame)? The main-phase classifier is gated on it STRUCTURALLY: deferring a cast to
    // main 2 on a game with no main 2 would DELETE the cast (the "never suite-wide" hazard the
    // battery manifest used to warn about -- now impossible by construction). Default FALSE =
    // classifier inactive for any state not built through SetupGame (conservative: a filter that
    // silently narrows nothing beats one that silently deletes casts).
    bool                     uses_second_main      = false;
    // Does the deck run an attack-untap card (Jorn, God of Winter: attack_untap_snow_permanents)?
    // (Also stamped for a COMBAT-KEPT-MANA card -- End-Raze Forerunners' team vigilance grant, Boars I3a --
    // whose clause lives in the same predicate; the name is historical.)
    // DECK CONSTANT, stamped by StampDeckTraits. Short-circuits UntapSecondMainLive -- read at every
    // post-combat site of every deck -- so a deck without one never pays its battlefield scan.
    // Lives in the padding after the two bools above, so sizeof(GameState) does not move.
    bool                     deck_has_attack_untap = false;
    // Does the deck run an attack-triggered dig that puts a card into HAND (Adaptive Omnitool:
    // CardParams::attack_dig_hand_count)? DECK CONSTANT, stamped by StampDeckTraits. Short-circuits
    // DigSecondMainLive -- which is read at every post-combat site of every deck, exactly like
    // UntapSecondMainLive above -- so a deck without such a card never pays for the restricted
    // second main, not even the turn-guard comparison. Lives in the bool padding, so
    // sizeof(GameState) does not move. Default FALSE: an unstamped state opens no second main,
    // which is the conservative direction (the pre-existing behaviour).
    bool                     deck_has_attack_dig_hand = false;
    // Raggadragga's cast trigger (Boars I3b) untapped a TAPPED creature with a mana ability that can tap now, or
    // Helldozer's ability untapped it after destroying a nonbasic land (Discard Land Destruction 2026-12-28):
    // a MONOTONIC count (wraps at 256; never reset), bumped only by ResolveUntapPumpTarget and ResolveActivatedDestroy.
    // Its ONLY reader is breakpoint site 9's activation-key delta (CollectActivationKeys' kActUntapRefund on the
    // Raggadragga, kActTapDestroyLand on the Helldozer), which
    // compares it against the snapshot taken when the phase's plan started -- so only a CHANGE within one apply
    // matters, never the absolute value: two states that differ only here have identical futures (Dominance.h
    // classification: nothing to fold). 0 for every deck without the card. In the bool padding (sizeof unchanged).
    std::uint8_t             cast_untap_refunds = 0;
    // The per-instance TARGETED-TRIGGER ordinal (Boars I4c for Raggadragga's untap-pump; renamed and shared by Sea
    // Creatures I4): a MONOTONIC count (wraps at 256; never reset), bumped once per Raggadragga untap-pump instance
    // (FireOnCastTriggers) AND once per SEARCHED Hullbreaker / Brinelin bounce instance (the cast trigger, and
    // Brinelin's ETB at DrainPendingEtbBounces; a provider-declined instance takes no digit and does not bump), in
    // firing order, in both worlds. Its ONLY reader is CastTargetTriggerRankFor,
    // which takes it relative to the ordinal saved when the live cast-trigger target pin was installed -- so only the
    // CHANGE since an install matters, never the absolute value (Dominance.h: nothing to fold). 0 for every deck
    // without the card. In the bool padding (sizeof unchanged).
    std::uint8_t             cast_target_trigger_ordinal = 0;
    // THE COMBAT LANDFALL-TARGET RANK (Plan::combat_landfall_target_choice, 2026-10-17) -- a per-turn
    // COMBAT PIN like scripted_combat_land_search_crack, placed HERE (int8_t, in this bool padding) because
    // an int beside the other combat pins costs sizeof(GameState) +8 (measured). The rank into
    // DecisionProvider::LandfallCounterTargetOrder that every TARGETED landfall trigger (Phylath) takes for
    // the lands THIS turn's combat puts: Primeval Titan's attack fetch and the in-combat Khalni crack
    // (core/LandSearch.h, CombatLandfallTargetScope). Plan::landfall_target_choice is a main-phase policy,
    // installed for the apply only, so before this pin every combat landfall took the provider's front for
    // every plan. -1 = the front. Written by the main-1 plan (TurnSolver::WritePostApplyStatePins), cleared
    // with the combat pins at both turn starts, folded value-gated into the dominance key and the post-apply
    // dedup key; read only by the combat land entries (which bump combatpin::t_reads). The axis width is
    // capped at 4, so int8_t holds every value.
    std::int8_t              scripted_combat_landfall_target = -1;
    // BLOODLINE KEEPER'S IN-COMBAT TRANSFORM (Plan::combat_transform_choice, Vampires B 2026-10-18) -- a
    // per-turn COMBAT PIN of the same class, also int8_t in this padding: a BITMASK over the untransformed
    // transform sources we control in battlefield order at the declare-attackers window (after Mavren
    // Fein's attack token), consumed by ApplyCombatTransforms (SpellEffects.h) in both combat worlds and
    // the projection twin. -1 / 0 = hold. Written by the main-1 plan (WritePostApplyStatePins), cleared
    // with the combat pins at both turn starts, folded value-gated into the dominance key and the
    // post-apply dedup key. At most 7 sources are addressable (the list runs two Keepers).
    std::int8_t              scripted_combat_transform = -1;
    // Ilharg, the Raze-Boar's searched death "may" (CardParams::dies_to_library_position, Boars I5b item 3): the
    // TRANSIENT pin a death reads -- 0 = unpinned (the provider's DiesTuckDefault: the playout beyond the horizon,
    // the d0 runner), 1 = put it into the library, 2 = leave it in the graveyard. Set ONLY inside a
    // DiesTuckPinScope (SpellEffects.h): the cast that causes the death (both cast paths, from Action::dies_tuck),
    // the spell's resolution (StackEntry::dies_tuck, EffectHandler::Resolve) and the attack put's legend rule
    // (Plan::attack_put_choice's tuck bit). Back to 0 at every node boundary, so nothing folds it.
    std::int8_t              dies_tuck_pin = 0;
    // THE TURN'S SEARCHED LEGEND-RULE KEEP (CR 704.5j; Boars LK, 2026-11-13): Plan::legend_keep_turn, the keep for
    // every legend rule of THIS turn that no name-scoped rider pins (LegendKeepPinScope: the cast / attack-put twins of
    // I5b item 4) -- a legendary LAND drop (legend-ruled at the beginning-of-combat SBA), a put onto the battlefield
    // (Goblin Lackey, the tutor-puts, Genesis Wave, Pod, Vial, Stoneforge), a free cast nested in another card's
    // resolution (Unpredictable Cyclone, cascade, Breaching Dragonstorm), a token or copy entrant, a reanimation.
    // 0 = unpinned (the provider's LegendKeepIndex -- the playout policy beyond the horizon), 1 = keep the OLDEST
    // copy, 2 = keep the NEWEST. Written write-when-set by WritePostApplyStatePins (before the plan's actions, both
    // worlds), cleared with the combat pins at both turn starts, folded value-gated into the dominance / dedup keys.
    // Read by LegendKeepPick for the active player's groups only. Placed in the 1-byte hole after dies_tuck_pin
    // (sizeof(GameState) unchanged, measured).
    std::int8_t              scripted_legend_keep = 0;
    // Militia's Pride payment count, installed by the pre-combat plan and consumed at attack triggers.
    std::int16_t             scripted_militia_pride_pay = -1;
    MihailPayChoices        scripted_mihail_pay_choice; // one entry per trigger in resolution order
    std::size_t             scripted_mihail_trigger_ordinal = 0;
    // Ilharg, the Raze-Boar's attack put (Plan::attack_put_choice, Boars I5a): a per-turn COMBAT PIN.
    // -1 = unpinned (the provider's AttackPutDefault -- the playout policy), -2 = decline, > 0 = the CARD NUMBER
    // of the hand card to put. Consumed by the FIRST attack-put trigger (FireAttackPutFromHand); written by
    // WritePostApplyStatePins, cleared with the combat pins at both turn starts, folded value-gated into the
    // dominance and dedup keys.
    // ...and Ilharg's death "may" for a LEGEND-RULE loser the put makes (Boars I5b item 3): a positive pin with
    // kAttackPutTuckBit set means "put that card, and TUCK the copy the legend rule kills"; a positive pin without it
    // means "put it, and LEAVE the dead copy in the graveyard". Both are explicit (the search fans the tuck twin only
    // where the put dooms a copy with CardParams::dies_to_library_position); -1 leaves both to the defaults.
    std::int16_t             scripted_attack_put = -1;
    // Does the deck (or the passive opponent's list) run a SYMMETRIC noncreature-spell tax
    // (Thalia, Guardian of Thraben: CardParams::noncreature_spell_tax)? DECK CONSTANT, stamped by
    // StampDeckTraits; gates EffectiveSpellCost's tax walk so a deck without a taxer never pays it.
    // Defaults TRUE (an unstamped state keeps the walk -- erring the other way UNDERCHARGES a spell).
    // Lives in the padding after the bools above.
    bool                     deck_has_spell_tax    = true;
    // Does the deck run a LAND'S EDGE (CardParams::discard_land_damage)? DECK CONSTANT, stamped by
    // StampDeckTraits. Gates AppendSubdecisionAxes' `le_reachable` LIBRARY walk -- a whole-library
    // scan, run per node, which for every deck in the suite but Treasure Hunt is guaranteed to
    // examine all 50+ cards and find nothing. Two reasons it is worth a trait rather than a comment:
    //   * it is wasted search work, and a prune of provably-empty work is adopted unconditionally
    //     (USER 2026-10-01: *"Wasted work is wasted work regardless of the situation"*);
    //   * it is the LAST site that saturates the index-carry accessibility mask
    //     (src/core/IndexCarry.h). Library ITERATION is recorded as a whole-library read, because a
    //     test over library composition really does make an UNDRAWN card outcome-relevant -- and
    //     this one does: an undrawn Land's Edge widens the plan fan. So it must NOT be exempted via
    //     RawAt; the honest fix is to not run it when the decklist proves it cannot match. A deck
    //     that DOES play Land's Edge keeps the walk and keeps saturating, which is correct.
    // Defaults TRUE so an unstamped state keeps the walk (today's behaviour). Lives in the bool
    // padding after the bools above, so sizeof(GameState) does not move.
    bool                     deck_has_discard_land_damage = true;
    // THE SEARCHED BANKED-HOLD RANK (Plan::fb_hold_choice, MTG_FB_HOLD_SEARCHED, 2026-10-20) -- a per-turn
    // COMBAT PIN, the scripted_combat_landfall_target class, placed HERE (int8_t, the last byte of this bool
    // padding). The combat pump's banked hold (MTG_FB_HOLD_BANKED: keep a depletion / storage land out of a
    // non-lethal Scourge / Lathliss pump) is a real decision -- spend the bank now or keep it for a later
    // turn -- and the engine's verdict (FbHoldBankedThisCombat, Combat.cpp) used to be taken at EVERY node,
    // in the search window too. The verdict now only ORDERS the two options: -1 / 0 = the verdict, 1 = the
    // other side of it. Read only where the hold is CONTESTED (a banked source up, the full pump not lethal),
    // consumed (reset to -1) by both pump sites whether or not a pump happens (AIEngine::Firebreathe, the
    // rollout's SimulateCombat), written by the main-1 plan (TurnSolver::WritePostApplyStatePins), cleared
    // with the combat pins at both turn starts, folded value-gated into the dominance key and the post-apply
    // dedup key.
    std::int8_t              scripted_fb_hold = -1;
    // Does the deck hold an ECHO card (CardParams::echo_cost: Mogg War Marshal, Stingscourger)? DECK
    // CONSTANT, stamped by StampDeckTraits; gates the searched-echo axis (AppendSubdecisionAxes) so a deck
    // without one never walks its plans for echo casts. Defaults TRUE (an unstamped state keeps the walk).
    // In the 3-byte hole after scripted_fb_hold, with the pin below (sizeof(GameState) unchanged).
    bool                     deck_has_echo = true;
    // THE SEARCHED ECHO PIN (Plan::echo_choice, MTG_ECHO_AXIS, 2026-10-29). Echo's pay-vs-decline is decided
    // at the NEXT upkeep, after this turn's plan apply and the turn boundary, so it rides the STATE (the
    // scripted_upkeep_gy_reanimate shape): -1 = unpinned (every obligation takes the provider's
    // PayEchoToKeep); else bits 0..7 are an INVERT mask over that upkeep's echo obligations by ordinal
    // (battlefield order) and bits 8..11 how many ordinals the pin COVERS -- an ordinal it covers whose bit is
    // set does the opposite of the provider, every other one follows it (EchoPinInverts, SpellEffects.h).
    // Written by the plan apply (TurnSolver::WritePostApplyStatePins, both worlds, write-when-set: a main-2
    // plan with nothing new to decide leaves main 1's pin standing) and consumed + cleared by the NEXT upkeep
    // in both worlds (AIEngine::ResolveEchoUpkeep via GameEngine::UpkeepTail; the rollout's echo block) -- so
    // it must SURVIVE the turn boundary and is never cleared with the per-turn pins. FUTURE-DETERMINING:
    // folded value-gated in dominance::Build(), BuildDedupKey's pending pins and BuildBreakpointKey (the axis
    // reads the inherited coverage).
    std::int16_t             scripted_echo = -1;
    // Index into GameEngine::UpkeepTutorOptions at the NEXT upkeep: 0 holds, positive
    // choices pay for an instant tutor-to-top before the draw. Cleared at that upkeep.
    std::int16_t             scripted_upkeep_tutor = -1;
    // HERALD'S HORN's searched upkeep "may" (Boars I1; Plan::upkeep_horn_choice, a BoundaryFan digit): bit k = 1
    // means LEAVE the k-th RESIDUAL take/leave decision of the NEXT upkeep (one whose take is not provably
    // dominant, HornTakeFoldHolds), 0 = take; -1 = unpinned (every residual takes -- the playout default).
    // Written at the turn's apply / the crossing's Stamp and consumed + cleared by that upkeep
    // (PerformUpkeepHornReveal, both worlds). FUTURE-DETERMINING: folded value-gated in dominance::Build(),
    // BuildDedupKey's pending pins and the boundary keys.
    std::int16_t             scripted_upkeep_horn = -1;
    // PROFANE TUTOR's off-suspend FETCH (MTG_PROFANE_RESOLVE_FAN, default ON): a suspended tutor_to_hand card
    // arriving at the NEXT upkeep. PACKED kLandSearchPinBits per tutor-search ordinal at that upkeep, in
    // resolution order (a ripple free copy's own search first, then the arrival's), each a rank into the
    // resolution-state candidate list. Decided where the search CROSSES into that upkeep (TurnSolver
    // BoundaryFan, the Defense of the Heart route), never staged in a main-phase plan. -1 = unpinned = the
    // provider's front (beyond the horizon only: the permitted playout). Consumed in CastOffSuspend; whatever is
    // left expires with the upkeep (ProcessSuspendArrivals). FUTURE-DETERMINING: folded value-gated.
    std::int16_t             scripted_suspend_tutor = -1;
    // One cast-time target rank per suspended fixed-burn spell arriving this upkeep. The
    // BoundaryFan learns each legal menu after earlier upkeep effects, then replays the ranks
    // through CastOffSuspend in resolution order. Empty = provider's front beyond the horizon.
    std::vector<int>         scripted_suspend_burn_targets;
    std::size_t              scripted_suspend_burn_cursor = 0;
    // THE DEFENSE OF THE HEART PIN'S EXTENSION (P17, 2026-12-25): the ranks of the upkeep-axis ordinals PAST the
    // packed pin's kDothPinMaxOrd (ordinal kDothPinMaxOrd is element 0), so the axis covers ANY number of upkeep
    // decisions instead of falling back to the provider's pick past the fourth (an in-window greedy pick that was
    // a representation cap, not a budget). Meaningful only beside a scripted_doth_put that covers all
    // kDothPinMaxOrd ordinals; empty for every pin of four or fewer ordinals -- i.e. for every existing deck, whose
    // states and keys are therefore unchanged. Written and consumed exactly with scripted_doth_put (the plan
    // apply, the boundary fan's Stamp, PerformUpkeepSacTutor). FUTURE-DETERMINING: folded value-gated (non-empty
    // only) beside scripted_doth_put in dominance::Build(), BuildDedupKey's pending pins and BuildBreakpointKey.
    std::vector<std::uint8_t> scripted_doth_put_ext;
    // P21 THE OWN-UPKEEP WINDOW'S PLAN PIN (ai/UpkeepWindow.h): the ranks of the NEXT upkeep window's ordinals 1.. (element
    // k-1 = ordinal k; ordinal 0 is scripted_upkeep_tutor), one rank per decision whose menu offered more than "hold".
    // Only a WIDENED window (this step's cumulative upkeep floated mana -- Braid of Fire) takes more than one decision,
    // so it is empty for every existing deck, whose states and keys are therefore unchanged. Non-empty implies
    // scripted_upkeep_tutor >= 0 (ordinal 1 exists only after ordinal 0 was decided; a Hold ends only that STEP's window,
    // and a Paradox Haze step's window continues the stream). Written beside scripted_upkeep_tutor
    // (the plan apply, the boundary fan's Stamp, the executor's crossing node) and consumed with it by the upkeep in both
    // worlds. FUTURE-DETERMINING: folded value-gated (non-empty only) beside scripted_upkeep_tutor in dominance::Build(),
    // BuildDedupKey's pending pins and the boundary keys.
    std::vector<std::uint16_t> scripted_upkeep_plan;   // uint16: a widened menu can exceed 255 entries
    // P26 CURSE OF SURVEILLANCE: how many ordinals of the Defense of the Heart upkeep axis (scripted_doth_put + its
    // extension) the passive opponent's notional upkeep of THIS crossing already consumed -- our searched "draw N or
    // decline" for each Surveillance we control on the opponent (PerformEnchantedPlayerUpkeepCurses). The pin itself is
    // left in place there; the NEXT upkeep (PerformUpkeepSacTutor, both worlds) starts its ordinal stream here and
    // resets this to 0, so the opponent-upkeep choices and our own upkeep's decisions share ONE pin and ONE probe
    // without colliding. 0 for every deck without a Surveillance (and at every search root: it is nonzero only between
    // the opponent's upkeep and our next upkeep). FUTURE-DETERMINING: folded value-gated (nonzero only) beside
    // scripted_doth_put in dominance::Build(), BuildDedupKey's pending pins and the sim key. A uint8 placed after
    // scripted_doth_put_ext (sizeof(GameState): NOT MEASURED -- the write-ahead branch was not compiled; see Dominance.h).
    std::uint8_t             doth_opp_upkeep_ord = 0;
    // Physical graveyard card number for the next draw step's dredge replacement.
    // 0 means draw normally; -1 means no searched answer is pending.
    std::int16_t             scripted_draw_dredge = -1;
    // P25 ARCANE DENIAL's searched "may draw up to N" at the next upkeep (Plan::upkeep_may_draw_choice, a BoundaryFan
    // digit): the RANK r into the menu min(N, library), min(N, library) - 1, ..., 0 -- r = 0 draws the most (the
    // provider's horizon default, so it is the fan's "follow" branch); a rank past the menu clamps to its last entry.
    // -1 = unpinned (beyond the horizon: the provider's UpkeepMayDrawDefault; human play: asked). Written by the plan
    // apply (WritePostApplyStatePins), the crossing's Stamp and the executor's crossing node; consumed AND cleared by
    // ResolvePendingUpkeepDraws for the upkeep's active player whatever it finds. FUTURE-DETERMINING: folded
    // value-gated (>= 0 only) in dominance::Build(), BuildDedupKey's pending pins and BuildBreakpointKey.
    // LAYOUT: the 6-byte hole between scripted_draw_dredge (int16) and the 8-aligned vector below, so sizeof(GameState)
    // is unchanged (COMPUTED, not measured).
    std::int8_t              scripted_upkeep_may_draw = -1;
    // Physical dredger IDs for each eligible draw between this turn's end step
    // and the next main phase. Zero selects the ordinary draw. The searched
    // boundary may include opponent-upkeep and own-upkeep draws before DrawStep.
    std::vector<int>         scripted_boundary_dredge;
    std::size_t              scripted_boundary_dredge_cursor = 0;
    int                      scripted_boundary_klothys = -1;
    int                      scripted_boundary_keranos = -1;
    bool                     boundary_dredge_active = false;
    bool                     compressed_opponent_upkeep = false;
    bool                     keranos_first_own_draw_seen = false;
    // MORPH -- THE SEARCHED OPPONENT-END-STEP FLIP (Plan::eot_face_up_choice; the BoundaryFan's face-up axis):
    // a RANK into the opponent-end-step flip menu (EotFaceUpMenu, SpellEffects.h: rank 0 = the provider's
    // EotFaceUpOrder front), consumed -- whatever it finds -- by PerformOpponentEndStepFaceUp in BOTH
    // opponent_turn lambdas; -1 = unpinned (beyond the horizon the front, the permitted playout greedy).
    // FUTURE-DETERMINING: folded value-gated. An int16 in the hole after the turn-god bools (sizeof unchanged).
    std::int16_t             scripted_eot_face_up = -1;
    // Maze's End I3: the CROSSING LAND PUTS pin -- Manabond's end-step yes/no and Burgeoning's which-land, one
    // ordinal per trigger in event order (Manabonds at our end step, then each Burgeoning on the opponent's land
    // play), kCrossingLandPinBits each (core/SpellEffects.h CrossingLandRank). -1 = unpinned (the provider's
    // front: rank 0). Chosen where the line crosses the boundary (BoundaryFan), consumed by that crossing,
    // expired at the turn boundary like scripted_eot_face_up.
    std::int64_t             scripted_crossing_lands = -1;
    // Physical IDs with Athreos coin counters. Kept until a marked permanent
    // leaves, so the death/exile event can read its last-known counter state.
    std::vector<int>         athreos_coin_ids;
    // P7 REANIMATION AURAS (Animate Dead, Dance of the Dead; CardParams::aura_ltb_sacrifice_host): FLAT PAIRS
    // [aura number, host number, ...], one pair per Aura that returned a creature and attached to it. "When this Aura
    // leaves the battlefield, that creature's controller sacrifices it": the pair is what remembers the host once the
    // Aura is gone. Written by ResolveReanimationAuraEntered, read and pruned by SweepReanimationAuraLinks (run first
    // in every SweepOrphanedAuras checkpoint, both worlds). NOT FOLDED: while both are on the battlefield a pair is a
    // function of the board (the Aura is attached to its host and can never move: AuraCouldEnchant is false for it),
    // and the sweep removes it at the first checkpoint after either leaves -- so two boards that agree agree on it.
    // Empty for every deck without the param (one empty() test per sweep). Sits after a vector: exactly +24 bytes.
    std::vector<int>         aura_host_links;
    // W1-7 S5 (control batch 5): DELAYED BATTLEFIELD RETURNS -- Norin the Wary's "Return it to the battlefield under its
    // owner's control at the beginning of the next end step". One entry per exiled card awaiting its return, encoded
    // m_number * 2 + owner (DelayedBfReturnCode in SpellEffects.h). Armed by ExileWithDelayedBattlefieldReturn and drained
    // by PerformEndStepDelayedBattlefieldReturns at the beginning of EVERY end step (all four end-step sites): an entry
    // armed before an end step's sweep returns at that end step, one armed after it (during the end step) waits for the
    // next -- exactly "the next end step to begin". FUTURE-DETERMINING (it puts a creature onto the battlefield later):
    // folded value-gated (non-empty only) in dominance::Build() and the sim key, so every deck without the card keeps its
    // exact key. Sits right after a vector: exactly +24 bytes (2000 -> 2024; computed, not built).
    std::vector<int>         delayed_bf_returns;
    int                      keranos_pending_land_draws = 0;
    int                      keranos_pending_nonland_hits = 0;
    bool                     ephara_creature_entered_this_turn = false;
    bool                     ephara_creature_entered_last_turn = false;
    // ORDER-CONDEMNATION snapshot (USER model, 2026-08-19: the search decides what to cast,
    // "limited to what our order allows" -- a Main1-classified card the pre-combat decision
    // passed on is CONDEMNED for the rest of the turn; "main 2 should not re-litigate the whole
    // hand ... it should continue with the same condemnation list"; newly drawn/acquired cards
    // exempt). Card numbers in hand at THIS turn's pre-combat main decision, stamped by BOTH
    // worlds at the same logical point (AIEngine::TakeTurn pre-combat entry + ApplyPlanDirect
    // pre-combat entry -- lockstep pair, TurnSolver::StampM1Hand). Consumed by the post-combat
    // CollectActions condemnation filter (provider opt-in, CondemnsPassedMainPhase).
    // m1_hand_turn guards staleness: a consumer only honours a snapshot stamped THIS turn, so no
    // clearing pass is needed. POD array, not a vector: GameState deep-copy is a measured
    // hotspot and this must stay allocation-free; a hand longer than the cap leaves the
    // overflow un-condemnable (a missed prune -- the safe direction).
    static constexpr int          kM1HandCap = 16;
    std::array<int, kM1HandCap>   m1_hand{};
    std::uint8_t                  m1_hand_n    = 0;
    // The COLOURS this deck's CREATURE SPELLS can spend (bit c = Color c, W..G), from every creature
    // card's coloured pips -- mainboard + sideboard (a wish reaches it), hybrid halves included;
    // Garth holds every bit. DECK CONSTANT, stamped by StampDeckTraits. Read by the mana-source
    // ladder (ManaSourceRankBase, MTG_RESTRICTED_MANA_RANK): a colored_creature_only source's
    // restricted colours can pay ONLY a creature spell, so a restricted colour no creature in the
    // list carries is no flexibility at all (Haven of the Spirit Dragon's W/U/B/G in mono-red
    // Dragons). Defaults to all five = "every restricted colour may matter" = the historical
    // ladder, for any state not built through StampDeckTraits. Sits in the padding after
    // m1_hand_n, so sizeof(GameState) does not move.
    std::uint8_t                  deck_creature_pip_colors = 0x1F;
    // A MODAL ATTACK TRIGGER in the deck (CardParams::attack_trigger_modal, Tectonic Giant; StampDeckTraits): the
    // deck_has_* presence gate of the Tectonic axis's CAST route (AppendSubdecisionAxes: the hand / library
    // scan for a modal creature a plan could bring into combat), so a clear bit PROVES that scan finds
    // nothing. DEFAULT TRUE == scan (an unstamped GameState keeps it), the only-err-true rule. In the two bytes
    // of padding before m1_hand_turn (a bool beside the deck_has_* run before m_provider cost
    // sizeof(GameState) +8, measured). A deck constant: never folded into any key.
    bool                          deck_has_attack_modal = true;
    // ...and a COMBAT-DAMAGE PUT trigger (CardParams::combat_damage_puts_subtype_from_hand, Goblin Lackey), the
    // last byte of the same hole: gates the Lackey axis's cast route's library scan (a Lackey a breakpoint
    // continuation could draw and cast). Same DEFAULT TRUE rule; a deck constant, never folded.
    bool                          deck_has_combat_put = true;
    int                           m1_hand_turn = -1;
    // COMBAT HAND ARRIVALS -- card numbers that entered the active player's hand DURING COMBAT this
    // turn (today: Adaptive Omnitool's attack_dig_hand_count, fired at declare-attackers). These are
    // the only cards a goldfish's post-combat main can legitimately consider, and that is the whole
    // justification for the restricted second main: USER 2026-10-08, "to consider just the new card
    // in the second main and only when it matters" -- "if it's an equipment, and a bit more
    // complexity if we have not played our land drop and get an Ancient Den".
    //
    // WHY A FIELD AND NOT A DERIVATION. Two existing mechanisms look like they already answer
    // "which card is new" and neither does:
    //   * m1_hand (above) answers it by SUBTRACTION -- anything in hand post-combat that was not in
    //     the m1 snapshot arrived since. Correct, but StampM1Hand walks the hand pool on every
    //     rollout turn and measured +14-16% compute on AntiLifegain (DecisionProviders.cpp, the
    //     CondemnsPassedMainPhase note). This deck is the branchiest in the suite; that is the wrong
    //     trade for a phase that fires on a minority of turns.
    //   * g_hand_entry_seq (HandEntry.h) is a thread_local monotone COUNTER, deliberately off-state
    //     so it is "immune to speculation" -- it can say something arrived, never which card.
    // So the arrival is recorded where it happens, at the dig itself: written ONLY when a dig puts a
    // card in hand, which is zero cost on every other turn and in every other deck.
    //
    // Same economy as m1_hand and for the same reason (GameState deep-copy is a measured hotspot):
    // POD array, allocation-free, and combat_hand_turn guards staleness so NO clearing pass is
    // needed anywhere -- a reader honours the record only when it was stamped THIS turn. Overflow
    // past the cap is dropped, which narrows the admitted set rather than widening it (the safe
    // direction: a missed second-main option costs one deferred turn, an unsound one costs a line
    // the search never evaluated). The cap is 4 because the record only ever holds one entry per
    // attacking Equipment carrying the param.
    //
    // FOLDED INTO THE SIM / PLAN KEY ONLY WHEN NONZERO (the day_night and hone_counters precedent):
    // two states differing in what arrived in combat have different legal option sets in the second
    // main, so they must not transpose onto each other -- but a deck that never digs must stay
    // byte-identical, which a nonzero gate gives for free.
    // SIZED TO FIT, because sizeof(GameState) is guarded (Dominance.h) and deep-copy is a measured
    // hotspot: card numbers are 1-60 (Card::m_number, "per-copy stable ID"), so uint8 holds one with
    // room to spare, and 0 is a free EMPTY SENTINEL that removes the need for a separate count.
    // The turn stamp is int16 -- turn numbers never approach 32k and max_turns is 8 on every screen
    // and suite cell. MEASURED COST: sizeof(GameState) 864 -> 872, i.e. +8 including this struct's
    // deck-constant bool above. The first version used int[4] plus a separate uint8 count and cost
    // +24; the sentinel plus the narrow turn stamp is what removed two thirds of that. Wedging the
    // four bytes into the padding gap after m1_hand_n was TRIED AND MEASURED AT THE SAME 872, so the
    // declaration stays here with its comment rather than being scattered for a saving that does not
    // exist. Cap 2: one entry per attacking Equipment carrying the param, and the arms that run this
    // card run one copy; a third simultaneous arrival is dropped, which NARROWS the admitted set
    // (safe direction -- a missed second-main option costs one deferred turn, an unsound one costs a
    // line the search never evaluated).
    static constexpr int             kCombatHandCap = 2;
    std::array<std::uint8_t, kCombatHandCap> combat_hand{};   // card numbers; 0 = empty slot
    std::int16_t                     combat_hand_turn = -1;
    // THE OPT-PING RECORD (Cinder Pyromancer, Creature Burn 2026-11-20; BrowbeatFlipPrePings): how many of THIS
    // turn's tap pings at the opponent were OPTIONAL in the sense the Browbeat flip can withdraw -- the
    // "ping in response to the red-cast untap trigger" free pings (TapPingCastUntap), each of which leaves the
    // board EXACTLY as not pinging would (the creature untaps either way) and differs only in the opponent's
    // life. Browbeat's opponent policy is the ONE reader of that life before the end step, so the flip variant
    // may withdraw up to this many to make the opponent TAKE (the "did not ping" world). Turn-gated by
    // opt_pings_turn (== TurnSeq() while live; no clearing pass). FUTURE-DETERMINING within the turn: folded
    // value- and turn-gated into the mid-turn sim key; dead at every turn boundary (Dominance compares only
    // end-of-turn states). Written only when deck_has_tap_ping, so every other deck keeps its exact keys.
    std::uint8_t                     opt_pings = 0;
    std::int16_t                     opt_pings_turn = -1;
    int  OptPingsLive() const { return opt_pings_turn == static_cast<std::int16_t>(TurnSeq()) ? opt_pings : 0; }
    // Beasts' restricted main 2 opens after combat created a usable resource: a dig/draw
    // into hand or a selected proliferate that advanced Garruk/Herald. Shared combat
    // resolution stamps this in both executor and rollout; the turn guard needs no reset.
    std::int16_t                     combat_resource_turn = -1;
    // CARD-DEPENDENCY-MAP pulls (GoldFishRunner::DeriveDependencyPulls, stamped by SetupGame; see
    // docs/design/card-dependency-map.md). Closure over the deck's dependency edges: an ENABLER
    // (lifegain_to_loss) must be considerable in the phase of its opponent-lifegain payloads, and a
    // CAST-PAYOFF card (verse_damage) wants to resolve before the instant/sorcery casts that feed
    // it -- when the feeding side classifies Main1, these pull to Main1 too. Default FALSE = no
    // pull = prior classifier behaviour for any state not built through SetupGame.
    bool                     dep_enabler_main1     = false;
    bool                     dep_castpayoff_main1  = false;
    // Harbin, Vanguard Aviator ("whenever you attack with five or more Soldiers"): does the deck run a
    // controller-level attack-threshold pump (CardParams::attack_with_n_threshold)? DECK CONSTANT,
    // stamped by StampDeckTraits; gates the per-combat board scan in ApplyAttackThresholdTeamPump /
    // CountAttackThresholdTeamPump so no other deck pays it. Defaults TRUE (unstamped keeps the scan).
    bool                     deck_has_attack_threshold = true;
    // DAY / NIGHT (CR 726): 0 = neither, 1 = day, 2 = night. GAME STATE -- once set it persists for
    // the rest of the game; it only ever leaves 0 when a daybound/nightbound permanent enters
    // (Brutal Cathar // Moonrage Brute), so every deck without one stays at 0 and is byte-identical.
    // Folded into the sim key / dominance only when nonzero.
    std::uint8_t             day_night = 0;
    // Deck-level input to EOT DOMINANCE: WHICH PROJECTION of a graveyard this deck can observe
    // (GoldFishRunner::DeckGraveyardReaders, stamped by SetupGame; bits from GyReader below).
    // Conditional like the storm counter -- on for the cards/decks that can read it, ignored
    // otherwise (USER, 2026-08-15) -- but a MASK rather than a bool, because what matters is the
    // TYPE of cards in the graveyard, not the whole zone (USER, 2026-08-15: "is there Throes of
    // Chaos (retrace) in TH, or fetchlands (for DRS) in fivecolour?"). Dominance folds only the
    // projection these bits select, so two graveyards differing only in cards nothing can read
    // still compare equal. Default = every bit set = fail closed (fold everything) for any state
    // not built through SetupGame.
    std::uint32_t            deck_gy_readers       = 0xFFFFFFFFu;

    // SEARCHED Goblin Lackey put (Plan::lackey_choice): an index into the provider's ranked
    // CombatCheatCandidates list, or -1 for the provider's top pick. Unlike the scry/ETB-dig pins
    // this lives on the STATE rather than a scoped thread_local, because the decision is made in the
    // main phase but consumed in the COMBAT-DAMAGE step -- a scoped guard around the plan apply
    // would be destroyed before the trigger ever fires. Living on the state also means it rides
    // every rollout deep-copy for free, so each plan variant carries its own pick.
    // Consumed by the first cheat trigger and reset at the start of each turn, so it cannot leak
    // into a later combat. PACKED PER DAMAGING-LACKEY TRIGGER under MTG_LACKEY_ORDINALS (SpellEffects.h
    // LackeyRankAt; ordinal 0 keeps the historical rank, so a single-trigger value reads exactly as before):
    // each trigger reads ordinal 0 and shifts the rest down; MTG_LACKEY_PIN_FOLD spends whatever is left at
    // the end of combat damage.
    int                      scripted_cheat_choice = -1;
    // Wanderwine Prophets: one resolution-time sacrifice rank per combat-damage
    // trigger this turn. -2 declines, -1 uses the front legal Merfolk; nonnegative
    // ranks select a legal permanent after earlier triggers have resolved.
    std::vector<int>          scripted_prophets_sac;
    int                       scripted_prophets_sac_cursor = 0;
    // Damage reflection (Stuffy Doll step 5b): the plan's COMBAT-TIME reflection-target pins (the suffix of
    // Plan::reflect_targets after dmgrx::kCombatPinMark), one stable target id per choice a Guilty
    // Conscience trigger raises in this turn's combat, in resolution order. Written by
    // WritePostApplyStatePins, consumed (erased from the front) by dmgrx::CombatDamageDealt in both worlds.
    // Empty on every deck without reflect_armed. Per-turn; FOLDED wherever scripted_prophets_sac is.
    std::vector<int>          scripted_combat_reflect;
    // W3-HOLD (docs/design/duel-hold-vs-deploy.md 4.3, core/DuelHooks.h): THE OPPONENT-TURN REACTION PIN. Stamped by the
    // BoundaryFan's `react_` axis on a crossing copy just before the crossing, consumed (cleared) by the duel lookahead hook
    // at the notional opponent turn it covers, and expired at that crossing's end (SimulateEndAndStartNextTurn, lockstep
    // twin in GameEngine::RunTurnFrom). Empty = unpinned (the hook plays its playout policy: every point passes). Else
    // [0] = kOppReactionPinTag, then one rank per reaction point in time order (0 = pass; a point past the end = 0).
    // FUTURE-DETERMINING while present, so FOLDED (value-gated: only when non-empty) wherever scripted_combat_reflect is.
    // Empty on every goldfish, control and mulligan state, and on every duel state without an instant-speed reaction.
    std::vector<int>          scripted_opp_reaction;
    static constexpr int      kOppReactionPinTag = -7;
    // W3-HOLD H5 (duel/DuelChannel.h ForecastCounterAlts): THE LINE'S COUNTER COUNTERFACTUAL. Empty = the lookahead reads
    // the development forecast as made. Else this line countered a forecast spell with a counter that RETURNS it (Remand,
    // Memory Lapse), and every later notional opponent turn of the line reads the forecast REPLAYED with those strikes:
    // [0] = the forecast it was replayed from (-1 = the main forecast, i >= 0 = removal alternative i), then one
    // duel::PackStrike code per strike in line order. Written only by the duel lookahead hook (duel/DuelHold.cpp) on a
    // search / rollout copy, so it is empty in every real state and on every goldfish, control and mulligan state.
    // GAME STATE of the line (it decides what the opponent model does next), so FOLDED (value-gated: only when
    // non-empty) wherever scripted_opp_reaction is. Not cleared at a crossing: it holds for the rest of the line.
    std::vector<int>          duel_fc_ctr;
    // S10FIX FORECAST item 4 (duel/DuelChannel.cpp LaSwitchPrevOn; logs/duel/s10fix-forecast.md): THE FORECAST SOURCE THE
    // LINE'S LAST NOTIONAL OPPONENT TURN READ. -1 (kFcSrcMain) = the forecast as made; i >= 0 = removal alternative i
    // (Forecast::alt); -2 (kFcSrcRemovalCf) = the land / removal counterfactual (RemovalCounterfactual). The next notional
    // turn's "what its board already had" is that source's previous turn, not the previous turn of the source it switches
    // to (a line that removed a starting permanent after the first notional turn read the alternative's turn 2 with the
    // alternative's turn-1 board treated as already there -- and so never added). Written only by the duel lookahead hook
    // on a search / rollout copy, so -1 in every real state and on every goldfish, control and mulligan state. GAME STATE
    // of the line, so FOLDED (value-gated: only when not -1) wherever duel_fc_ctr is.
    std::int16_t              duel_fc_src = -1;
    // STORM ACROSS PLAYERS (CR 702.40a: storm counts every spell cast this turn, by ANY player; duel-stage2-dragonstorm.md
    // S1). The spells cast this turn through the duel EXCHANGE (duel/DuelExchange.cpp Exchange::Act: the other side's
    // response spells, and the active side's answer spells), which the shared cast sites behind spells_cast_this_turn
    // never see. Written only on a duel state (MTG_DUEL_STORM_ANY_CASTER, DEFAULT ON), reset at both turn starts with
    // spells_cast_this_turn, so 0 on every goldfish, control and mulligan state. Read only through StormCount (below) by
    // the storm resolution (Dragonstorm). GAME STATE while nonzero, so FOLDED value-gated wherever duel_fc_src is. In
    // the padding after duel_fc_src (sizeof(GameState) unchanged; Dominance.h's assert).
    std::int16_t              duel_exch_casts_this_turn = 0;
    // XDECK-2 (docs/design/duel-idea-xdeck-rules.md item 2): LIBRARY SEARCHES per player (index = controller index, 0 or
    // 1), a cumulative count mod 256 of ACTUAL library searches (CR 701.19: a fetch cracked, a tutor, Natural Order, a
    // search that finds nothing) -- never a shuffle that is not a search (Ponder's "you may shuffle", an Eldrazi's or
    // Worldspine Wurm's graveyard reshuffle, a card shuffled into a library, the owner's shuffle after ANOTHER player
    // searched its library). Bumped by ShuffleAfterSearch (SpellEffects.h); the non-search shuffles call
    // ShuffleNotSearch. search_count counts both (it is the shuffle ORDINAL, which seeds the reshuffles). Read only by the
    // duel driver, between turns, off a side's REAL state (duel::LibrarySearchMark: "an opponent searched their library
    // this turn", Archive Trap). History, never game state a search reads: NOT folded into dominance (physically equal
    // states stay equivalent). In the padding after duel_fc_src (sizeof(GameState) unchanged; Dominance.h's assert).
    std::array<std::uint8_t, 2> lib_searches{};
    static constexpr std::int16_t kFcSrcMain = -1;
    static constexpr std::int16_t kFcSrcRemovalCf = -2;
    // P27-X gap 1 (core/SpellEffects.h, "THE ENTRY TAIL"): Confusion in the Ranks' exchange choices for the entries AFTER
    // the main-phase apply (this turn's combat; or this turn's end step through our next upkeep / draw), searched on the
    // plan (the tail of Plan::exchange_entry_pins) and carried here: [kExchangeTailMark, window, owner, age, 0] then one
    // [entrant, slot0..slot3] element per entry. Written by WritePostApplyStatePins (write-when-set, both worlds),
    // consumed (erased through the matched element) by ExchangeEntryStreamTake, expired by ExchangeTailTurnStart at both
    // worlds' turn-start clear. Empty on every game without a stamped exchange watcher. FUTURE-DETERMINING while present,
    // so FOLDED (value-gated: only when non-empty) wherever scripted_combat_reflect is. Placed after a vector so it adds
    // exactly 24 bytes on GCC and MSVC.
    std::vector<std::int32_t> scripted_exchange_tail;
    bool                      deck_has_prophets = false;
    // Searched SURTLAND FLINGER victim (Plan::fling_victim_choice): the CARD NUMBER of the
    // creature this turn's first fling sacrifices, -2 = DECLINE ("you may sacrifice"), -1 = the
    // ranked default (FlingVictimCandidates' front). Same state-pin shape as
    // scripted_cheat_choice and for the same reason -- the decision belongs to the turn's plan
    // but fires in the DECLARE-ATTACKERS step, after the plan apply has returned, so a scoped
    // guard would already be gone. A card number rather than a rank so the pin cannot be
    // mis-resolved if the candidate ORDER shifts between plan-time and combat (a lord entering
    // re-ranks the list). Consumed and cleared by the first fling, so it cannot leak.
    int                      scripted_fling_victim = -1;
    // Searched TECTONIC GIANT attack-trigger MODE (Plan::tectonic_mode_choice): 0 = "3 damage to
    // each opponent", 1 = "exile the top two, play one", -1 = the provider default. Same
    // state-pin shape and lifetime as scripted_fling_victim -- decided in the main phase,
    // consumed at declare-attackers. PACKED PER TRIGGER ORDINAL (MTG_TECTONIC_ORDINALS, 2026-10-29; the
    // encoding is SpellEffects.h TectonicModePinAt -- ordinal 0 keeps the historical 0 / 1, so a
    // single-trigger value reads exactly as before): the k-th modal trigger of the combat reads ordinal k,
    // and the combat spends the whole pin (MTG_TECTONIC_PIN_FOLD: whether or not a trigger fired). With
    // MTG_TECTONIC_ORDINALS=0, the historical convention: consumed and cleared by the FIRST modal trigger,
    // a second attacking copy on the default.
    int                      scripted_tectonic_mode = -1;
    // Searched TECTONIC GIANT mode-B KEEP (Plan::tectonic_keep_choice): the index into the two
    // exiled cards that gets staged into hand. -1 = the ranked default (highest mana value).
    // Same state-pin shape, lifetime and per-ordinal packing as the mode above (TectonicKeepPinAt;
    // ordinal 0 keeps the historical index); out of range for the cards actually exiled (a short
    // library) falls back to the default.
    int                      scripted_tectonic_keep = -1;
    // Searched BRUNA, LIGHT OF ALABASTER gather subset (Plan::bruna_gather_choice): which entry of
    // the provider's ranked BrunaGatherCandidates subset list the attack trigger takes. -1 = the
    // provider's front (byte-identical). Same state-pin shape and lifetime as the Tectonic pins --
    // decided in the main phase, consumed (and cleared) by the first gather at declare-attackers;
    // an index out of range at resolution falls back to the front.
    int                      scripted_bruna_gather = -1;
    // Searched ARCANUM WINGS in-combat aura swap (Plan::combat_aura_swap_choice): the CARD NUMBER of
    // the Aura-swap permanent to activate after attackers are declared (and every attack trigger,
    // Bruna's included, has resolved), -1 = no combat swap. Which hand Aura it brings in is the
    // provider's damage-max pick at that moment (USER ruling 2026-10-05). Same pin lifetime as above.
    int                      scripted_combat_aura_swap = -1;
    // ...and the Aura it brings in, when that is FIXED rather than the damage-max pick: the CARD
    // NUMBER of a hand Aura, -1 = the damage-max pick at the window (every autonomous pin). Set only
    // by human play's deferred main-phase swap (TurnSolver::DeferHumanAuraSwapToCombat): the human
    // named the Aura when they committed the line, so the combat window applies THAT Aura without
    // re-asking. Same lifetime as the pin above; consumed with it.
    int                      scripted_combat_aura_swap_in = -1;
    // DOUBLER AFTER EXALTED (MTG_DOUBLER_AFTER_EXALTED, USER 2026-11-13: "we need to be able to berserk
    // and Legion Leadership in the attack phase, if there is exalted ... Anything doubler cast at the end
    // will be assumed to be in the attack phase"). The trailing run of power-doubler casts
    // (CardParams::trick_double_power) of a pre-combat main is treated as cast in the declare-attackers
    // step, after exalted resolves -- SpellEffects.h DoublerDeferExaltedExtra is the model and the one
    // reader. The doublers resolve in main exactly as before (same payment, same targets, same Wild
    // Defiance triggers); these fields remember the run so combat can credit what the combat-time cast
    // adds: doubling AFTER exalted's +E gives E * (2^n - 1) more power to a lone attacker carrying n
    // run doublers (each doubling is p -> 2(p + watcher pump), affine with slope 2, so the gap doubles
    // per doubler). A run is valid only in the turn (dbl_defer_turn == TurnSeq) and while no other spell
    // has been cast since its last doubler (dbl_defer_spells == spells_cast_this_turn), and per target
    // only while its combat power still equals dbl_defer_pw (an unmorph, equip or pump after the run
    // would reorder past a power change). CR 500.4 (mana empties between steps): a run is marked only
    // when the plan-start probe (TurnSolver::NoteDoublerDeferPayable -> dbl_pay_*) found the run payable
    // in combat from the sources the rest of the plan leaves untapped, with main's floating mana gone.
    // Turn-stamped, so nothing ever needs clearing; folded (DoublerDeferKey) into the dedup key, the
    // dominance key and the route signature only while live, so every deck without exalted AND a
    // doubler keeps its exact keys.
    std::int16_t             dbl_defer_turn   = -1;
    std::int16_t             dbl_defer_spells = -1;
    std::int16_t             dbl_pay_turn     = -1;   // TurnSeq() of the probe below; -1 = never
    std::int16_t             dbl_pay_max_spells = -1; // spells_cast_this_turn the probed plan reaches
    std::int32_t             dbl_defer_num[2] = { 0, 0 };   // target card numbers (0 = empty slot)
    std::int16_t             dbl_defer_pw[2]  = { 0, 0 };   // its combat power after its last run doubler
    std::int8_t              dbl_defer_n[2]   = { 0, 0 };   // run doublers resolved on it
    std::int8_t              dbl_pay_ok       = 0;    // the probe's verdict for this turn's plan
    // EXACT COMBAT PAYMENT (MTG_DOUBLER_COMBAT_PAY, default ON; Morph INT-16; USER 2026-11-13: "If we are
    // approximating and this might fail on us we might want to address it."). Under it a run doubler is
    // credited ONLY when its mana really came from a combat-step payment: sources still untapped after the
    // rest of main, main's floating mana set aside, the leftover kept in the combat step's own pool. So
    // the turn's taps ARE the combat schedule's (nothing is optimistic after combat), and two decisions'
    // doublers can never share one source. dbl_defer_ndef counts the slot's run doublers that were paid
    // that way (the credit's exponent); a run doubler paid in main stays in the run (doublings commute,
    // so it is simply cast at the end of main) and adds nothing. dbl_cp holds the turn's combat-payment
    // ledger (empty on every board without exalted AND a doubler plan): SpellEffects.h DoublerCastPay
    // and TurnSolver::NoteDoublerDeferPayable are its readers and writers.
    std::int8_t              dbl_defer_ndef[2] = { 0, 0 };
    struct DblCombatRec
    {
        std::string  name;              // the doubler's card name (armed by name: the applier picks the copy)
        std::int32_t num      = 0;      // the card number it was paid for (0 until paid)
        std::int32_t srcs[4]  = { 0, 0, 0, 0 };   // permanents its combat payment tapped (a revert untaps them)
        std::int8_t  nsrc     = 0;
        // 0 armed (pays combat-style at its cast), 1 prepaid at plan start, 2 paid, 3 resolved into the run
        // (deferred: counted in dbl_defer_ndef[slot]), 4 dead (its run was voided -- the mana is spent).
        std::int8_t  st       = 0;
        std::int8_t  slot     = -1;
        std::int8_t  revisable = 0;     // its payment only tapped permanents (so untapping restores it)
        ManaPool     pool_before;       // the combat pool before its payment (LIFO revert)
        ManaCost     cost;              // its bill (re-paid in main when reverted)
        // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
        bool operator==(const DblCombatRec&) const = default;
    };
    struct DblCombatPay
    {
        std::int16_t turn       = -1;   // TurnSeq() it belongs to
        std::int16_t trail_from = 0;    // an armed doubler pays combat-style only when cast at
                                        // spells_cast_this_turn >= this (it trails the plan as realised)
        std::int16_t last_spells = -1;  // spells_cast_this_turn the latest doubler resolves at...
        std::int8_t  last_combat = 0;   // ...and whether its payment was combat-style
        std::int32_t last_num    = 0;
        ManaPool     pool;              // the declare-attackers step's own mana (leftover of combat payments)
        std::vector<DblCombatRec> recs; // in payment order (a revert is LIFO)
        // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
        bool operator==(const DblCombatPay&) const = default;
    };
    std::vector<DblCombatPay> dbl_cp;   // 0 or 1 element
    // Key fold for the live run (-1 = none): two states that differ only in which doublers trail the plan
    // deal different combat damage. Value-gated by every caller (-1 folds nothing).
    long long DoublerDeferKey() const
    {
        long long k = 0;
        if (dbl_defer_turn == TurnSeq() && dbl_defer_spells == spells_cast_this_turn)
        {
            for (int i = 0; i < 2; ++i)
            {
                if (dbl_defer_n[i] <= 0) { continue; }
                k = k * 1000003LL + static_cast<long long>(dbl_defer_num[i]) * 64 + dbl_defer_n[i];
                k = k * 131 + dbl_defer_pw[i];
                if (dbl_defer_ndef[i] != 0) { k = k * 37 + dbl_defer_ndef[i]; }   // 0 under =0: old keys
            }
        }
        // The combat-payment ledger decides how this turn's later doublers pay (and what combat can still
        // buy), so two boards differing in it are different futures.
        if (!dbl_cp.empty() && dbl_cp[0].turn == TurnSeq() && !dbl_cp[0].recs.empty())
        {
            const DblCombatPay& cp = dbl_cp[0];
            k = k * 1000003LL + cp.trail_from * 7 + cp.pool.Total();
            for (const DblCombatRec& r : cp.recs) { k = k * 1009LL + r.num * 8 + r.st + static_cast<long long>(r.name.size()) * 131; }
        }
        return k == 0 ? -1 : (k & 0x7fffffffffffLL);
    }
    // (Raubahn's searched attack-attach pin, scripted_attack_attach, lives further down -- beside
    // free_casts_available, in existing padding -- see its note there.)
    // Searched CLEANUP DISCARD (Plan::discard_choice): which candidate of the provider's ranked
    // CleanupDiscardCandidates this turn's FIRST cleanup shed takes. Same state-pin shape as
    // scripted_cheat_choice and for the same reason -- the decision belongs to the turn's plan but
    // fires at END of turn, after the plan apply has returned, so a scoped guard would be gone.
    // MULTI-DIGIT since 2026-12-25 (DiscardPinPack, SpellEffects.h): digit 0 the first shed, up to three
    // later sheds after it (a shed past the pinned digits takes the ranked default). Consumed by the
    // cleanup that sheds and cleared there, so it cannot leak into a later turn. -1 == the provider's
    // top pick.
    int                      scripted_discard_choice = -1;
    // Searched AETHER VIAL UPKEEP CHARGE (Plan::vial_charge_choice): 0 = hold, 1 = charge, -1 = the
    // provider heuristic (WantVialCharge). Same state-pin shape as scripted_discard_choice and for
    // the same reason, one turn further out: the charge fires at the NEXT turn's upkeep, long after
    // the plan apply has returned, so a scoped guard would be gone. Consumed by the FIRST vial of
    // that upkeep (later vials of the same upkeep use the heuristic) and cleared there, so it cannot
    // leak into a later turn. NOTE it must survive the turn boundary -- do NOT clear it alongside
    // scripted_cheat_choice in SimulateEndAndStartNextTurn, which runs BEFORE the upkeep that reads it.
    int                      scripted_vial_charge    = -1;
    // Searched SAGA CHAPTER TARGET (Plan::saga_target_choice): a RANK into
    // SagaChapterTargetCandidates, resolved at the chapter's own resolution; -1 = the heuristic
    // (that list's front). Exactly scripted_vial_charge's shape and lifetime -- written during a
    // turn's apply, read at the NEXT turn's draw step by AdvanceSagas, in both worlds -- so the
    // same two rules apply: it must survive the turn boundary (do NOT clear it alongside
    // scripted_cheat_choice in SimulateEndAndStartNextTurn, which runs BEFORE the draw that reads
    // it), and it is consumed + cleared by the FIRST targeting chapter so it cannot leak into a
    // later turn. A rank rather than a permanent identity because a turn elapses in between: see
    // FireSagaChapter for why naming a permanent a turn early goes stale.
    int                      scripted_saga_target    = -1;
    // LAND SEARCH state pins (core/LandSearch.h), PACKED per trigger ordinal (kLandSearchPinBits bits
    // each, low first; -1 = unpinned = every trigger takes the provider's front pick). Both are decided
    // in a main phase and consumed after the plan apply has returned, so they ride the STATE:
    //   * scripted_attack_land_search -- Primeval Titan's ATTACK trigger (Plan::
    //     attack_land_search_choice), consumed at THIS turn's declare-attackers, one ordinal per
    //     attacking Titan. Per-turn: cleared with the other combat pins at both turn starts.
    //   * scripted_upkeep_land_search -- Search for Tomorrow cast off suspend (Plan::
    //     upkeep_land_search_choice), consumed at the NEXT upkeep, one ordinal per arrival. The
    //     scripted_vial_charge lifetime: it must SURVIVE the turn boundary (never cleared with the
    //     combat pins -- SimulateEndAndStartNextTurn's reset runs BEFORE the upkeep that reads it), and
    //     its consumer clears it as the ordinals run out.
    // Both are FUTURE-DETERMINING and folded value-gated into the dominance key and the sim keys.
    int                      scripted_attack_land_search = -1;
    int                      scripted_upkeep_land_search = -1;
    // P27: CONFUSION IN THE RANKS' SEARCHED EXCHANGE TARGETS (SpellEffects.h, "THE CONTROL EXCHANGE CORE"). Armed by
    // BOTH worlds' cast paths from Action::exchange_pin (CastRiders; ArmExchangePins): the per-copy number of the
    // ENTRANT whose exchange triggers read the pins, and the target each successive trigger of that entry takes (the
    // opposing permanent's m_number; 0 = an unpinned slot -> DecisionProvider::ExchangeTargetPick). KEYED ON THE
    // ENTRANT, so a nested entry inside its cascade (a token, a Myr) can never consume them; cleared by the entrant's
    // exchange batch (FireExchangeWatchers), so they never outlive the entry. Both 0 in every game without an
    // exchange watcher. FUTURE-DETERMINING while set: folded value-gated (nonzero) into the dominance key and the sim
    // keys. INTEGRATOR: +20 bytes here -- confirm sizeof(GameState) at the first compile (Dominance.h).
    std::int32_t                scripted_exchange_entrant = 0;
    std::array<std::int32_t, 4> scripted_exchange_targets{};
    // ...and the IN-COMBAT KHALNI CRACK (Plan::combat_crack_choice; core/LandSearch.h
    // FireCombatLandSearchCracks): a BITMASK over the Expeditions eligible at the crack point (quest
    // counters at the activation's count, battlefield order) to crack after Primeval Titan's attack
    // trigger and before damage; -1 / 0 = no crack. Their land picks continue the packed attack
    // stream above (after the Titans' ordinals). Per-turn, cleared with the combat pins; folded
    // value-gated like the two above.
    int                      scripted_combat_land_search_crack = -1;
    // (The COMBAT LANDFALL-TARGET RANK, scripted_combat_landfall_target, is the same class of pin -- it lives
    // in the bool padding near uses_second_main because an int here costs sizeof(GameState) +8.)
    // Maelstrom Archangel free-cast BANK (user-approved 2026-08-06): each copy that deals combat
    // damage to the player increments this (Combat.cpp ResolveCombatDamage, the shared combat
    // core), and the post-combat main may cast that many hand spells without paying mana (a
    // free_cast plan variant per hand card; spent in apply_one via the cascade_free mechanism /
    // the executor's CastSpellFromHand skip). Reset at the start of every turn in BOTH worlds.
    // CAUTION (user): banking is only safe because the free cast carries nothing across a phase
    // boundary -- a future card producing MANA mid-combat must NOT reuse this pattern blindly.
    int                      free_casts_available = 0;
    // NOTE (World War Hulk, Saga chapter I): a Saga's "the next red or green creature spell you
    // cast this turn can be cast without paying its mana cost" deliberately does NOT ride this
    // bank. The bank is a PHASE-BOUNDARY mechanism -- it is filled by combat damage and spent in
    // the post-combat main, and AIEngine's own comment warns it "must NOT behave like a standing
    // menu option". Chapter I instead resolves INSIDE the Saga's own resolution (see
    // PerformSagaFreeCast in SpellEffects.h), which is where the card's permission first exists.
    // Searched RAUBAHN, BULL OF ALA MHIGO attack attach (Plan::attack_attach_choice): which entry of
    // the attach list FireAttackAttachEquipment builds at declare-attackers -- every rules-legal
    // (Equipment, attacking creature) pair plus "attach nothing", identity-folded, ordered by the
    // provider's AttackAttachCandidates -- the trigger takes. -1 = the provider's front. The Bruna
    // gather pin's shape and lifetime exactly (scripted_bruna_gather above): decided in the main
    // phase, consumed (and cleared) by the first trigger at declare-attackers, cleared even when no
    // Raubahn attacked; an index out of range at resolution falls back to the front. Per-turn (cleared
    // at both turn starts), FUTURE-DETERMINING, folded value-gated into the dedup key and the dominance
    // key. Placed HERE, not beside the other combat pins, and NARROW (int16_t: the axis width is capped
    // at kAttackAttachMaxRank in AppendSubdecisionAxes), because that is what fits the padding before
    // m_provider -- sizeof(GameState) unchanged (measured: an int here or beside the pins costs +8).
    std::int16_t             scripted_attack_attach = -1;
    bool                     on_the_play           = false; // if true, skip the turn-1 draw step (player is on the play)
    // Two ETB-cascade-style presence gates (see the deck_has_* family above), 2026-10-17 (Lizard Blades),
    // placed HERE because this is the padding before m_provider (sizeof(GameState) unchanged). RECONFIGURE: RefreshReconfigureCreatures
    // (SpellEffects.h) runs at the end of every ApplyEquip and at the battlefield-membership
    // chokepoints; stamped from CardParams::reconfigure_cost, mainboard + sideboard, Garth holding it
    // open, so a clear bit PROVES its walk finds no reconfigure piece. EQUIPMENT DOUBLE-STRIKE GRANT:
    // HasDoubleStrikeFromEquipment's board walk for an attached equip_grants_double_strike piece, on
    // the combat / projection hot path; stamped from that param. Both DEFAULT TRUE == walk (an
    // unstamped GameState -- the scenario harness, a unit test -- keeps both), the only-err-true rule.
    bool                     deck_has_reconfigure              = true;
    bool                     deck_has_equip_ds_grant           = true;
    // Forge Anew (2026-10-17), same padding: the deck holds a card whose ETB returns an Equipment card
    // from the graveyard to the battlefield (CardParams::etb_return_equipment_from_gy), so the site-10
    // graveyard-Equipment window (TurnSolver::GraveyardEquipmentNumbers / EquipmentReturnedFromGraveyard)
    // must snapshot. DEFAULT TRUE == snapshot (an unstamped GameState keeps it), the only-err-true rule.
    bool                     deck_has_gy_equipment_return      = true;
    // ...and the FIRST-EQUIP WAIVER (Forge Anew's first_equip_free, Kili's storied_first_equip_free):
    // FirstEquipWaiverOnBattlefield's board walk runs at every trailing pass, every enumeration frame
    // and every greedy-leaf Solve, so a clear bit PROVES the walk finds nothing and skips it. Same
    // DEFAULT TRUE rule.
    bool                     deck_has_first_equip_waiver       = true;
    // ...and RAUBAHN'S ATTACK ATTACH (CardParams::attack_attach_equipment), same padding: the axis
    // fan-out (AppendSubdecisionAxes) and the attack projection's CountAttackAttachPump scan for a
    // Raubahn at every enumeration node / every projection, so a clear bit PROVES both scans find
    // nothing. Same DEFAULT TRUE rule.
    bool                     deck_has_attack_attach            = true;
    // ...and a COUNTER PINGER (CardParams::remove_counter_ping_damage, Walking Ballista), same padding:
    // gates CounterPingFinish (the post-combat-damage lethal finish, both worlds), the projection's
    // CounterPingReach term and the Heliod bump rule's board scan, so a clear bit PROVES all three find
    // nothing. Same DEFAULT TRUE rule (an unstamped GameState -- the scenario harness -- keeps them).
    // A deck constant: never folded.
    bool                     deck_has_counter_ping             = true;
    // ...and a TAP PINGER (CardParams::tap_ping_damage: Goblin Fireslinger, Vulshok Sorcerer, Cinder Pyromancer;
    // Creature Burn 2026-11-20), same padding if it fits: gates the Browbeat pre-ping variant's emission
    // (Action::browbeat_flip, CollectActions) and the OPT-PING record below. DEFAULT FALSE -- unlike its
    // neighbours -- because a clear bit only withholds a variant: an unstamped state (the scenario harness)
    // plays exactly as before. A deck constant: never folded.
    bool                     deck_has_tap_ping                 = false;
    // ...and an ATTACKS-ALONE creature (CardParams::attacks_alone_only: Master of Cruelties; W1-2 2026-12-24), same padding
    // if it fits (else Dominance.h's sizeof(GameState) tripwire moves: a deck constant, never folded). Gates the CR 508.1c
    // attack-alone rule in DecisionProvider::AttackWith, the searched attack-set fan (TurnSolver, the Master-alone
    // variants on hold codes -- dmgrx::AttackHeld admits them), and the unblocked set-life trigger (Combat.cpp). DEFAULT
    // FALSE: an unstamped state plays exactly as before.
    bool                     deck_has_attack_alone             = false;
    // ...and a LAND WITH A TARGETED ETB PUMP (CardParams::etb_target_creature_pump_power: Teetering Peaks; Creature
    // Burn batch 3, 2026-11-20), same padding: gates the Peaks target axis (Plan::landfall_target_choice reused,
    // AppendSubdecisionAxes) and the land-POSITION emission for such a land (Plan::land_slot 1, after the first
    // haste-creature cast). DEFAULT FALSE: a clear bit only withholds variants (the trigger itself resolves
    // regardless), so an unstamped state (a unit test) plays exactly as before. A deck constant: never folded.
    bool                     deck_has_land_etb_target          = false;
    // ...and an END-STEP REANIMATOR (CardParams::endstep_modal_reanimate_mv, Abiding Grace), same
    // padding: gates PerformEndStepAbidingGrace's walk at both end-step sites and the plan axis's
    // consumer scan, so a clear bit PROVES both find nothing. Same DEFAULT TRUE rule. A deck constant:
    // never folded.
    bool                     deck_has_endstep_reanimate        = true;
    // Searched ABIDING GRACE END-STEP PIN (Plan::grace_choice): PACKED per trigger ordinal
    // (kGracePinBits bits each, low first), each a RANK into that trigger's GraceOptions; -1 = unpinned
    // (every trigger takes its list's front). Written during a turn's apply (WritePostApplyStatePins,
    // both worlds) and consumed + cleared by THIS turn's end step (PerformEndStepAbidingGrace), and
    // also cleared at both turn starts so it cannot leak. FUTURE-DETERMINING: folded value-gated in
    // dominance::Build() and BuildDedupKey's pending pins. An int16_t in the padding before m_provider
    // (an int here would cost +8).
    std::int16_t             scripted_grace_choice             = -1;
    std::int16_t             scripted_athreos_coin              = -1;
    // THE SEARCHED COMBAT-TIME DIG PICK (Plan::combat_dig_choice): PACKED 4 bits per combat-time dig-trigger ordinal
    // (CombatDigPackRanks, SpellEffects.h; ordinal 0 lowest; a field of 0 = that ordinal unpinned, r + 1 = RANK r
    // into the provider's EtbDigCandidates list at resolution, clamped); -1 = nothing pinned (every trigger takes the
    // provider's front -- legal only beyond the horizon, at the depth-0 runner, or with no searching apply). Ordinal
    // k is the k-th combat-time dig of THIS combat in resolution order (CombatDigPinShift after each), so a later
    // attack-step dig (Adaptive Omnitool, docs/design/omnitool-combat-dig-greedy.md) can share it. Decided in a main
    // phase, spent at the end of THIS combat's damage (Combat.cpp), cleared at both turn starts. FUTURE-DETERMINING:
    // folded value-gated in dominance::Build(), BuildDedupKey's combat pins and the plan-cache scalar key.
    // int32 since Beasts G: bits 16-30 carry the PROLIFERATE half (Bloated Contaminator, ProlifRankAt in SpellEffects.h).
    std::int32_t             scripted_combat_dig          = -1;
    // Non-owning pointer to the deck's decision heuristics (set in GoldFishRunner::SetupGame,
    // propagated through every deep copy). Never folded into BuildSimKey. nullptr -> callers
    // use DefaultProvider() (see DecisionProviders.h), so a raw GameState stays valid.
    const DecisionProvider*  m_provider            = nullptr;
    // Non-owning pointer to the deck's required combo pieces (MulliganProfile::required_pieces),
    // set in AIEngine::HandleMulligan and propagated through every deep copy. Used by the shared
    // cleanup-discard selector (SelectCleanupDiscardIndex) so the search rollout protects the same
    // pieces the real engine's ChooseDiscard does -- without it the rollout shed high-MV spells and
    // hoarded lands, over-counting a Land's Edge flood the real game never accumulates (gi=220).
    // nullptr -> no protection (matches a raw GameState with no profile attached).
    const std::vector<std::string>* m_required_pieces = nullptr;
    // Non-owning pointer to the deck's LEARNED per-card marginals (MulliganProfile::card_scores),
    // stamped beside m_required_pieces in AIEngine::HandleMulligan and by every analyzer rollout
    // harness, and propagated through every deep copy. card_scores[name][k] is the measured win-turn
    // improvement of the (k+1)-th copy IN THE OPENING HAND -- see AnalyzerEngine::ComputeCardScores.
    //
    // READ THE UNITS BEFORE USING THIS. It is an unadjusted group-mean difference over opening
    // hands, so it is (a) an opening-hand quantity, not a "value of playing this card on turn 5",
    // and (b) confounded with castability -- a hand holding a five-drop holds one fewer cheap card,
    // which is why AIEngine's own consumer clamps the negative half to zero and calls it selection
    // bias. It is a keep/bottom feature. Any use as a mid-game VALUE term is a hypothesis to be
    // measured, not a free upgrade; docs/design/minotaur-discard-policy-proposal.md records one
    // such measurement. nullptr -> the consumer's own fallback (matches a raw GameState).
    const std::map<std::string, std::vector<double>>* m_card_scores = nullptr;
    // How widely m_required_pieces is protected from the cleanup discard (profile field
    // mulligan.discard_protect). A plain value member, so every deep copy / rollout trial carries
    // it exactly like m_required_pieces. Default All = the established behaviour, so a raw
    // GameState and every deck that does not set the field are unchanged. See DiscardPolicy.h.
    DiscardProtectScope m_discard_protect = DiscardProtectScope::All;
    // Searched EMERIA UPKEEP PIN (Plan::upkeep_gy_reanimate_choice): PACKED per trigger ordinal
    // (kUpkeepReanimatePinBits bits each, low first), each a RANK into that trigger's resolution-time
    // option list (GyReanimateCandidateNames) or kUpkeepReanimateDecline; -1 = unpinned (every trigger
    // returns its list's front). Written during a turn's apply (WritePostApplyStatePins, both worlds)
    // and consumed + cleared by the NEXT turn's upkeep (PerformUpkeepGyReanimate) -- so, like
    // scripted_upkeep_land_search, it must SURVIVE the turn boundary and is never cleared with the
    // per-turn pins. FUTURE-DETERMINING: folded value-gated in dominance::Build() and BuildDedupKey's
    // pending pins. An int16_t in the 4-byte hole after m_discard_protect (gdb ptype /o, 2026-10-27).
    std::int16_t             scripted_upkeep_gy_reanimate = -1;
    // ...and an UPKEEP GRAVEYARD REANIMATOR in the deck (CardParams::upkeep_gy_reanimate, Emeria), same
    // hole: gates PerformUpkeepGyReanimate's walk at both upkeep sites and the plan axis's consumer
    // scan, so a clear bit PROVES both find nothing. DEFAULT TRUE (an unstamped GameState -- the
    // scenario harness -- keeps the walks). A deck constant: never folded.
    bool                     deck_has_upkeep_reanimate    = true;
    // Shadowborn INT-2: a "Sacrifice N creatures named ~" activation in the deck (CardParams::
    // sac_named_count; Shadowborn Apostle), the 1-byte hole after the bool above (gdb ptype /o). Gates
    // CollectActions' board + hand walk (EmitSacNamedVariants). DEFAULT TRUE (unstamped = walk). A deck
    // constant: never folded.
    bool                     deck_has_sac_named           = true;
    // Shadowborn INT-3: a ripple source in the deck (CardParams::grants_ripple / ripple; Thrumming Stone).
    // Gates every ripple scan (RippleInstances, the CollectActions pin pass, the upkeep pin fan). DEFAULT
    // TRUE (unstamped = scan). A deck constant: never folded.
    bool                     deck_has_ripple              = true;
    // MORPH INT-1 (2026-11-11), in the 7-byte hole after deck_has_ripple (sizeof unchanged, measured with
    // gdb ptype /o). DECK CONSTANTS (StampDeckTraits, MAINBOARD), never folded:
    //   deck_has_spell_target_watch -- the list holds a spell_target_watch_pump_* card (Wild Defiance), so
    //     ApplyTrickPayload's per-recipient watcher scan runs. DEFAULT TRUE, the safe direction (it only
    //     skips a scan that would find nothing): an unstamped state (the scenario harness) still fires it.
    //   deck_tracks_attacks -- the list holds a trick_destroy_at_end_if_attacked card (Berserk), so
    //     NoteAttacksDeclared counts declared attacks (Permanent::AttacksThisTurn) as it does for
    //     deck_has_extra_combat. DEFAULT FALSE (counting moves fold keys; a unit test sets it by hand).
    bool                     deck_has_spell_target_watch  = true;
    bool                     deck_tracks_attacks          = false;
    // MORPH INT-2 (2026-11-11), the same hole (sizeof unchanged). DECK CONSTANTS, never folded:
    //   deck_has_morph -- the list holds a morph_cost / megamorph_cost card, so a face-down permanent can
    //     exist: gates the face-down zone backstop (NormalizeFaceDownZoneCards), the face-up emission walk
    //     and the end-of-turn face-up window. DEFAULT FALSE -- exact for an unstamped state too, which can
    //     hold no face-down permanent unless a test builds one (and then sets this by hand).
    //   deck_has_endstep_self_sac -- the list holds an endstep_sacrifice_self card (Blistering Firecat):
    //     gates PerformEndStepSelfSacrifices' walk. DEFAULT TRUE, the safe direction (it only skips a walk
    //     that would find nothing).
    bool                     deck_has_morph               = false;
    bool                     deck_has_endstep_self_sac    = true;
    // SUNSPINE LYNX (Red Elementals, 2026-11-14), the same hole. A DECK CONSTANT, never folded: the list
    // holds a static_players_cant_gain_life / static_damage_cant_be_prevented card, so PlayersCantGainLifeNow
    // and DamageCantBePreventedNow walk the battlefield for one. DEFAULT TRUE, the safe direction (it only
    // skips a walk that would find nothing).
    bool                     deck_has_static_life_locks   = true;
    // THUNDERKIN AWAKENER, the same hole: the list holds an attack_trigger_reanimate card, so the combat
    // trigger, its projection twin and the main-phase axis walk the board for one. DEFAULT TRUE, the safe
    // direction (it only skips a walk that would find nothing). A deck constant, never folded.
    bool                     deck_has_attack_reanimate    = true;
    // INCANDESCENT SOULSTOKE AT THE OPPONENT'S END STEP (Red Elementals agent F, 2026-11-14), the same hole (the
    // last byte of it). A DECK CONSTANT, never folded: the list holds a tap_put_from_hand_cost card whose put is
    // a CREATURE put (tap_put_from_hand_creature_only -- Soulstoke; never Stoneforge Mystic, whose Equipment put
    // is sorcery-timed in the engine), so the opponent-end-step window (EotFaceUpMenu's put half) walks the board
    // for an untapped source. DEFAULT FALSE -- exact for an unstamped state too unless a test sets it by hand.
    bool                     deck_has_eot_tap_put         = false;
    // ELDER GARGAROTH (Beasts C, 2026-11-21). DECK CONSTANTS (StampDeckTraits), never folded:
    //   deck_has_attack_choose_one -- the MAINBOARD holds an attack_choose_one card, so the shared combat
    //     trigger (ApplyAttackChooseOneTriggers) and the main-phase mode axis walk the board for one.
    //     DEFAULT TRUE, the safe direction (it only skips a walk that would find nothing).
    //   deck_life_inert -- NOTHING this deck can play reads OUR life total or a life-gain event (no life-total
    //     reader, no battlefield / end-step life-gain reader, no "whenever you gain life" payoff; see
    //     StampDeckTraits for the exact list). With own death not live (own_death_live) a gain of life is then
    //     unobservable, which makes a "gain N life" mode a SOUND dominance fold for the provider
    //     (DecisionProvider::AttackChooseOneModes). DEFAULT FALSE, the safe direction (keeps the mode).
    bool                     deck_has_attack_choose_one   = true;
    bool                     deck_life_inert              = false;
    // STERLING GROVE (Enchanted Evening, 2026-11-25): an ENCHANTMENT SHROUD GRANT on the mainboard
    // (CardParams::grants_other_enchantments_shroud), gating EnchantmentShroudFromGrant's board walk inside every
    // shroud predicate, so a clear bit PROVES it finds nothing. DEFAULT TRUE (an unstamped state -- a unit test --
    // still sees the grant). A DECK CONSTANT, never folded (+8 bytes: see the Dominance.h size note).
    bool                     deck_has_enchantment_shroud  = true;
    // ENCHANTED EVENING / OPALESCENCE (lock cluster step 1, 2026-11-26): the deck holds a TYPE STATIC
    // (CardParams::static_all_permanents_enchantments / static_animate_other_nonaura_enchantments_mv), gating
    // RefreshTypeStatics' board walk and TypeStaticsSbaCheckpoint, so a clear bit PROVES neither finds anything.
    // DEFAULT TRUE (an unstamped state -- a unit test, a scenario -- still sees the statics; the walk only changes
    // a board that holds one, so other decks' unstamped states are unchanged too). A DECK CONSTANT, never folded.
    // In the pad byte before scripted_attack_choose_mode: sizeof(GameState) unchanged.
    bool                     deck_has_type_statics        = true;
    // THE LOCK PRE-FLOAT'S DUAL-LAND COLOUR (lock cluster step 2, 2026-11-26; PrefloatLandsAtTypeStaticsLock in
    // SpellEffects.h). True when floating a multi-colour land of this deck as `wild` is EXACT: for every land in the
    // list that makes two or more colours, every coloured pip of every card of the list (main + sideboard) is a
    // colour that land makes (a hybrid pip: either half). Then `wild` pays nothing the land could not have paid.
    // DEFAULT FALSE, the safe direction: an unstamped state (a unit test, a scenario) floats single-colour lands only
    // and leaves a dual to die untapped, as before step 2. A DECK CONSTANT, never folded. In the same pad as the bit
    // above (sizeof(GameState) unchanged).
    bool                     deck_float_wild_exact        = false;
    // THE PARALLAX WAVE + OPALESCENCE SWEEP (lock cluster step 4, USER ruling 7; PerformWaveOpalSweep in SpellEffects.h).
    // True when the deck's PROVIDER adopts the sweep as its rule (DecisionProvider::WaveOpalSweepRule) AND the list
    // holds both a fade_exile_target_creature card and an Opalescence-param card. Stamped after the provider is
    // attached (GameSetup). DEFAULT FALSE: an unstamped state (a unit test, a scenario) never sweeps. A DECK CONSTANT,
    // never folded. In the same pad as the two bits above (sizeof(GameState) unchanged; Dominance.h's assert).
    bool                     deck_has_wave_opal_sweep     = false;
    // P15 LAYERS 4 / 6 / 7b (control decks; RefreshTypeStatics, LandTapSick, EffectiveProducesFor): which of the new
    // statics a game can meet, stamped from both lists (main + sideboard; the duel's other list through ArmCrossSide).
    // Bits kCtlLayer*. DEFAULT 0xFF (an unstamped state -- a unit test, a scenario -- sees all of them; each walk only
    // changes a board holding such a card). A DECK CONSTANT, never folded. INTEGRATOR: one byte beside the bools above
    // -- confirm sizeof(GameState) against the Dominance.h static_assert (update it with a DECK CONSTANT note if it moved).
    std::uint8_t             deck_ctl_layers              = 0xFF;
    static constexpr std::uint8_t kCtlLayerAbilityLoss  = 1;    // Humility (layer 6 + 7b 1/1)
    static constexpr std::uint8_t kCtlLayerLandCreature = 2;    // Living Plane (lands are 1/1 creatures; land sickness)
    static constexpr std::uint8_t kCtlLayerArtifact     = 4;    // Mycosynth Lattice, Liquimetal Coating / Torque, Karn +1
    static constexpr std::uint8_t kCtlLayerLandTypes    = 8;    // Urborg / Yavimaya
    static constexpr std::uint8_t kCtlLayerAnyColor     = 16;   // Mycosynth Lattice's spend-as-any-colour / colourless
    // P27: an ANY-SIDE exchange watcher (CardParams::enters_exchange_control_shared_type, Confusion in the Ranks) can
    // appear. Not a layer, but the same per-game stamp (CtlLayerBits): a clear bit PROVES FireExchangeWatchers finds
    // nothing, so every deck without the card pays one bit test at each enter route.
    static constexpr std::uint8_t kCtlExchangeWatcher   = 32;
    // W1-7 (not a layer; a free bit of this deck constant): Norin the Wary's any-cast / any-attack exile watcher can exist
    // (CardParams::exile_self_on_any_cast_or_attack_return_next_end_step). Gates both walks (FireNorinWatchers). Stamped
    // in GoldFishRunner beside the P15 bits WITHOUT arming the type-statics refresh. 64, not 32: P27 (written in parallel)
    // takes 32 for kCtlExchangeWatcher (Confusion in the Ranks).
    static constexpr std::uint8_t kCtlNorinWatch        = 64;
    // W1-7: Cityscape Leveler's ATTACK trigger can exist (CardParams::attack_trigger_destroy_nonland_up_to_one, main OR
    // side: a Karn wish). Gates FireLevelerAttackTriggers and its AppendSubdecisionAxes fan. Not a layer either.
    static constexpr std::uint8_t kCtlLevelerAttack     = 128;
    // P16 ACTIVATION PROHIBITIONS (control decks; SpellEffects.h ActivationBlocked, read at every activation site and
    // the mana chokepoints): which prohibition statics a game can meet, stamped from both lists (main + sideboard: a
    // Karn wish brings a sideboard Pithing Needle; the duel's other list through ArmCrossSide). Bits kActStatic*.
    // DEFAULT 0xFF (an unstamped state -- a unit test, a scenario -- sees all of them; the predicate is still false on a
    // board holding no such permanent, so the default costs a walk, never a different answer). A DECK CONSTANT, never
    // folded. INTEGRATOR: one more byte beside deck_ctl_layers -- confirm sizeof(GameState) against the Dominance.h
    // static_assert (update it with a DECK CONSTANT note if it moved).
    std::uint8_t             deck_act_statics             = 0xFF;
    static constexpr std::uint8_t kActStaticName         = 1;   // Pithing Needle (a chosen name, non-mana abilities)
    static constexpr std::uint8_t kActStaticOppArtifacts = 2;   // Karn, the Great Creator (opponents' artifacts, mana incl.)
    static constexpr std::uint8_t kActStaticPlayer       = 4;   // Overwhelming Splendor (P14; the enchanted player)
    static constexpr std::uint8_t kActStaticPetrify      = 8;   // Gorgons: Xathrid Gorgon's petrified objects (mana incl.)
    // THE SEARCHED ELDER GARGAROTH MODE (Plan::attack_choose_mode_choice): PACKED 2 bits per attack-trigger
    // ordinal (ordinal 0 lowest; a field of 0 = that ordinal unpinned, m + 1 = mode m: 0 token / 1 life /
    // 2 draw); -1 = nothing pinned (every trigger takes DecisionProvider::AttackChooseOneModes' front).
    // Decided in a main phase, consumed + cleared at THIS turn's declare-attackers by the shared
    // ApplyAttackChooseOneTriggers (both worlds), cleared at both turn starts. FUTURE-DETERMINING: folded
    // value-gated in dominance::Build(), BuildDedupKey's combat pins and the plan-cache scalar key.
    std::int16_t             scripted_attack_choose_mode  = -1;
    // W1-7: THE SEARCHED CITYSCAPE LEVELER ATTACK TARGET (Plan::attack_destroy_choice): PACKED kAttackDestroyPinBits per
    // attack-trigger ordinal, each a RANK into FireLevelerAttackTriggers' resolution-time list; -1 = every trigger takes
    // rank 0 (decline under the base order). Decided in a main phase, consumed + cleared at THIS turn's declare-attackers
    // (both worlds), cleared at both turn starts and by the duel reset. FUTURE-DETERMINING: folded value-gated in
    // dominance::Build(), BuildDedupKey's combat pins, the sim key and the plan-cache scalar key.
    // INTEGRATOR: +4 bytes (or 0 if it lands in padding) -- MEASURE sizeof(GameState) and update Dominance.h.
    std::int32_t             scripted_attack_destroy      = -1;
    // GARRUK'S HARBINGER (Beasts D, 2026-11-21). DECK CONSTANT (StampDeckTraits), never folded: the MAINBOARD holds
    // a combat_damage_dig_per_damage card, so the shared combat core's FireCombatDamageDig and the main-phase dig
    // axis walk the board for one. DEFAULT TRUE, the safe direction (it only skips a walk that would find nothing).
    bool                     deck_has_combat_damage_dig   = true;
    // BLOATED CONTAMINATOR (Beasts G). DECK CONSTANTS (StampDeckTraits, MAINBOARD), never folded. DEFAULT TRUE, the
    // safe direction (each only skips a walk that would find nothing):
    //   deck_has_combat_proliferate -- a combat_damage_self_proliferate card: gates FireCombatDamageProliferate's walk
    //                                  and the proliferate axis in AppendSubdecisionAxes;
    bool                     deck_has_combat_proliferate  = true;
    //   deck_poison_hit_bound -- NOT a bool: the sum over the MAINBOARD's copies of (toxic + 1 if it proliferates),
    //                            i.e. the most poison one combat-damage step of every poison source we own could add
    //                            (PoisonWinReachableThisTurn, SpellEffects.h). 0 = the deck cannot poison (every other
    //                            deck: the poison terms cost one byte test). kPoisonBoundUnstamped (the default, an
    //                            unstamped scenario state) = count the sources on the board / in hand / in the library
    //                            live -- the safe direction without inventing a poison source a scenario lacks.
    static constexpr std::uint8_t kPoisonBoundUnstamped = 0xFF;
    std::uint8_t             deck_poison_hit_bound        = kPoisonBoundUnstamped;
    // (scripted_combat_dig -- the combat-time trigger pin -- lives after scripted_athreos_coin: an int32 since Beasts G,
    //  placed in the padding hole before m_provider so sizeof(GameState) is unchanged.)
    // THE RIPPLE CHAIN SCRIPT (see RippleScript above). Turn-scoped, consumed within a chain.
    RippleScript             ripple_script;
    // Non-owning pointer to the deck's learned mid-game PLAY evaluator (MulliganProfile::eval_model),
    // stamped in AIEngine::HandleMulligan and propagated through every deep copy. Ranks NON-lethal
    // turn-plans in TurnSolver::Solve (the d0 decision + every rollout leaf) when MTG_EVAL_MODEL is
    // set; nullptr / empty / flag-off -> the heuristic EvalCard ranking (byte-identical). NEVER folded
    // into BuildSimKey (a per-deck constant, like m_provider). Mid-game play only -- not mulligan.
    const MidGameEvaluator* m_evaluator = nullptr;
    // Non-owning pointer to the deck's learned leaf VALUE model (MulliganProfile::value_model), stamped
    // in AIEngine::HandleMulligan and propagated through every deep copy. When set + MTG_VALUE_MODEL is
    // on, it REPLACES the search's horizon rollout (FSLineWin's SimulateToEnd) with a direct predicted
    // win turn -- distilling the deep search into an O(1) leaf estimate (the rollout is the weak link:
    // greedy, not searched). Its Score() is read as a WIN TURN (lower = better), unlike m_evaluator
    // whose Score is higher=better. nullptr / empty / flag-off -> the exact rollout (byte-identical).
    // NEVER folded into BuildSimKey (a per-deck constant). See docs/design/learned-d0-policy.md.
    const MidGameEvaluator* m_value_model = nullptr;
    // Which MidGameFeature indices the attached models can BRANCH on, as a bitmask -- stamped
    // beside the two pointers above and carried through every deep copy. EOT dominance needs it to
    // decide whether the graveyard / exile zones are observable (ai/Dominance.h), and it must be a
    // stamped VALUE rather than something derived on demand from the pointers: a thread_local memo
    // keyed on pointer identity is an ABA hazard -- a freed profile and a newly-allocated one can
    // land on the same address, return a STALE mask, and make the search nondeterministic (measured
    // 2026-08-15: prune-arm smoke gave 3/4/5 failures across identical runs). 0 = no model attached.
    std::uint64_t m_model_feat_mask = 0;

    // ---- P11 THE CAST LOCK (core/CastLock.h; Orim's Chant, Oriss's grandeur, and -- W3 -- Teferi) ----
    // Per-PLAYER, turn-scoped, bit p = players[p] of THIS state. all_cast_lock_mask: "can't cast spells this turn"
    // (CastLocked, read at every cast route of both worlds and the duel windows). cant_attack_mask: that player's
    // creatures declare no attackers this turn (DeclareAttackerIndices / AIEngine::DeclareAttackers + the attack-damage
    // projections). Reset at both untap sites (GameEngine::UntapStep, TurnSolver's turn advance -- lockstep). GAME STATE,
    // future-determining within the turn: folded into dominance::Build, BuildSimKeyBase and BuildBreakpointKey when
    // nonzero, so every game without a lock card keeps its exact keys. Carried by the duel window patch (FcDiagMembers).
    // Placed at the END so the size change is exactly +8 (the tail above is an 8-aligned uint64_t).
    std::uint8_t  all_cast_lock_mask = 0;
    std::uint8_t  cant_attack_mask   = 0;
    // ---- THE TRIGGER-PIN EXTENSION (Plan::trigger_ext_choice; P1b + P18 no-greedy closures, 2026-12-25) ----
    // One packed int, two halves with DISJOINT bits and their own lifetimes (helpers in SpellEffects.h beside the
    // combat destroy pin); -1 = nothing pinned.
    //   bits  0-15  P1b: combat destroy-trigger ORDINALS 1..4 (ordinal 0 is bits 12-15 of scripted_combat_dig), 4 bits
    //               each, rank + 1 into CombatDestroyMenu at resolution (0 = unpinned). Spent one ordinal per trigger
    //               after ordinal 0 (CombatDestroyTakeRank) and cleared with the combat pin at the end of combat damage.
    //   bits 16-30  P18: MONUMENT TO ENDURANCE's modes at the CLEANUP discard, 3 bits per Monument slot (the j-th
    //               Monument we control at the cleanup, battlefield order), 0 = unpinned, else 1 + 2*r0 + r1 = the
    //               RANKS of its first / second trigger among the modes still unchosen at resolution (the third is
    //               forced). Installed by both cleanup sites (MonumentCleanupPinScope) and cleared there.
    // Decided in a main phase (WritePostApplyStatePins), cleared at both turn starts. FUTURE-DETERMINING: folded
    // value-gated in dominance::Build(), BuildDedupKey, the plan-cache scalar key and the solver state hash.
    // Placed in the tail pad after the two masks above (offset +4 of the 8-byte tail word the masks open), so
    // sizeof(GameState) is unchanged. PREMERGE-SIZE: computed, not compiled -- 2000 expected.
    std::int32_t  scripted_trigger_ext = -1;

    Player&       ActivePlayer()       { return players[active_player_index]; }
    const Player& ActivePlayer() const { return players[active_player_index]; }
    Player&       Opponent()           { return players[1 - active_player_index]; }
    const Player& Opponent()     const { return players[1 - active_player_index]; }

    // See m1start_hand_mask. StampMain1Hand records the active hand as main 1 begins; HeldSinceMain1 is
    // true only for a deck card that was in that hand (tokens / unnumbered cards read as NEW).
    // `top_land_number` (Courser of Kruphix): the library TOP's number when it was a PLAYABLE land as
    // main 1 began (PlayableTopLandNumber, which the callers pass -- this header cannot reach the card
    // database), 0 otherwise. Main 1 could play it exactly like a held hand land, so it is "held" too:
    // offering it again in main 2 would re-derive a main-1 line (the same rule, the same reason). 0
    // for every deck without a play-from-top permanent -> the mask is what it always was.
    void StampMain1Hand(int top_land_number = 0)
    {
        m1start_hand_mask[0] = m1start_hand_mask[1] = 0;
        for (const Card& c : ActivePlayer().hand)
        {
            if (c.m_number >= 0 && c.m_number < 128)
            { m1start_hand_mask[c.m_number >> 6] |= (1ULL << (c.m_number & 63)); }
        }
        if (top_land_number > 0 && top_land_number < 128)
        { m1start_hand_mask[top_land_number >> 6] |= (1ULL << (top_land_number & 63)); }
        m1start_hand_turn = TurnSeq();
    }
    // P6 (Crucible of Worlds): mark one more deck card as "held since main 1" -- a graveyard land that was already
    // PLAYABLE as main 1 began (StampMain1LandSources, SpellEffects.h, passes each one; this header cannot reach the
    // card database). Call right after StampMain1Hand. Main 1 could play it exactly like a held hand land, so main 2
    // re-offering it would re-derive a main-1 line (the Courser top rule, the same reason).
    void MarkHeldSinceMain1(int number)
    {
        if (number >= 0 && number < 128) { m1start_hand_mask[number >> 6] |= (1ULL << (number & 63)); }
    }
    bool HeldSinceMain1(const Card& c) const
    {
        if (m1start_hand_turn != TurnSeq() || c.m_number < 0 || c.m_number >= 128) { return false; }
        return (m1start_hand_mask[c.m_number >> 6] >> (c.m_number & 63)) & 1ULL;
    }
    bool operator==(const GameState&) const = default;
};

// THE STORM COUNT NOW (CR 702.40a; duel-stage2-dragonstorm.md S1): every spell cast this turn, by either player --
// the shared cast sites' count (spells_cast_this_turn) plus the spells cast through the duel exchange
// (duel_exch_casts_this_turn, 0 outside a duel). A storm spell reads it at its cast (StackEntry::storm_count; the
// rollout's apply_one keeps a local), so a spell cast in response to it is not counted.
inline int StormCount(const GameState& s)
{
    return s.spells_cast_this_turn + static_cast<int>(s.duel_exch_casts_this_turn);
}

// Can WHERE in a plan the land drop happens change the outcome? When a cast can put a permanent
// that watches the land's entry (landfall), its play (Horn of Greed), or a scry watcher whose
// trigger the land's own ETB scry fires (deck_has_scry_watcher -- Galadriel). Gates the land-POSITION
// axis (Plan::land_slot) in the enumeration; every other deck keeps the land-first order only.
// BLOOD SUN (deck_has_land_ability_loss): a land played after Blood Sun resolves enters as its mana-only projection
// (untapped, no bounce, no Lotus sacrifice), so the land before / after that cast is a real choice too
// (TurnSolver::PutsLandfallWatcher counts the Blood Sun cast as the position's watcher).
inline bool LandOrderMatters(const GameState& s)
{
    return s.deck_has_landfall || s.deck_has_scry_watcher || s.deck_has_land_ability_loss;
}

// PROLIFERATE CANDIDATE (Bloated Contaminator, Beasts G): a permanent (`bf` = battlefield index) or a player (`player`
// = 0 / 1) that has at least one counter, CR 701.34a. Exactly one of the two is >= 0. Built by ProliferateCandidates
// (SpellEffects.h); the provider's dominance collapse reads it (DecisionProvider::ProliferateCollapse).
struct ProliferateCand
{
    int bf     = -1;
    int player = -1;
};
// True iff giving `c` one more of EACH counter kind it has is weakly beneficial to `controller` (the proliferating
// player) in this goldfish: an OWN permanent whose every kind is +1/+1, loyalty or oil; the controller's own energy
// (and no other player counter); the OPPONENT's poison (and no other player counter). Body in SpellEffects.cpp.
bool ProliferateCandBeneficial(const GameState& s, int controller, const ProliferateCand& c);

// THE win predicate. Every "have we won?" test in BOTH worlds goes through here.
//
// It exists because the check was scattered: the executor asked GameEngine::CheckWinCondition
// (== Opponent().HasLost()) while the rollout open-coded `Opponent().life <= 0` at ~40 sites. Add a
// non-damage win condition to only one of those and you get the worst possible failure -- an
// executor that RECOGNISES the win and a search that never PURSUES it, so the line is played only
// by accident. That is the exact shape of the Dragonstorm go-off that executed as a kill zero times
// (docs/design/, dragonstorm-goff-lethal-bug), and deck-out would have repeated it.
//
// `opponent_decked` is false unless the deck was stamped opponent_library_dealt, so this is
// byte-identical to the old `life <= 0` for every deck that cannot mill.
inline bool OpponentHasLost(const GameState& s)
{
    // inf_life_turn is deliberately NOT folded here (USER 2026-09-05): going infinite is not a
    // win, only a separately-reported marker + search tiebreak (see the field's comment), so the
    // game plays on until the actual kill. Because every consumer -- search projection, executor,
    // fd-oracle -- reads this one predicate, removing it here reverts all of them at once.
    const bool raw = s.Opponent().HasLost() || s.opponent_decked || s.won_by_effect;
    // OWN DEATH (Prevent Damage, 2026-09-27; see own_death_live). A game in which we have ALREADY
    // lost, or in which both players lost at the same state-based-action check (CR 104.4a, a
    // DRAW), is not a win. Why reading OUR life here is exact rather than a guess about ordering:
    // the armed damage model never lets our life drop after the opponent has lost (the won-lock in
    // core/DamageEvents.h makes every later hit on us a no-op), and a loss is made sticky by
    // parking our life at dmgev::kLostLife, so `our life <= 0 && opponent dead` can only mean
    // "we died first" or "we died together". Unarmed decks read `raw` -- byte-identical.
    // P3: "can't lose the game / can't win the game this turn" (Everybody Lives!): nobody's loss and nobody's win
    // counts while the lock holds; a condition that persists (poison >= 10) is seen again by the first check after
    // the lock resets at the next untap. turn_player_locks is 0 for every other deck: byte-identical.
    if (s.turn_player_locks != 0
        && ((((s.turn_player_locks >> (1 - s.active_player_index)) & GameState::kLockNoLose) != 0)
            || (((s.turn_player_locks >> s.active_player_index) & GameState::kLockNoWin) != 0)))
    { return false; }
    if (s.own_death_live) { return raw && s.ActivePlayer().life > 0; }
    return raw;
}

// ==== P3: THE CENTRAL LIFE-LOSS PRIMITIVES (control decks; docs/design/control-decks-integration-plan.md P3) ====
// Every DECREMENT of a player's life total is one of two things (CR 119.3 / 119.4):
//   * LOSS -- damage dealt to a player, or an effect that says "loses N life". LoseLife below. Under a "can't lose
//     life" lock the total does not drop, and NOTHING ELSE about the event changes: damage is still DEALT (the
//     caller's MarkPlayerDealtDamage / lifelink / "deals combat damage to a player" triggers / infect all happen),
//     which is why the primitive only owns the subtraction and every caller keeps its own riders.
//   * PAYMENT -- a cost ("Pay N life", a fetchland's 1 life, a Phyrexian symbol, a shock land's 2). PayLife below.
//     A player who can't lose life can't PAY life > 0 at all (CR 119.8): the LEGALITY sites ask CanPayLifeNow
//     before offering the payment, and PayLife itself subtracts unconditionally (a payment the lock would silently
//     make free is the bug CR 119.8 rules out).
// Both are byte-identical to the raw `life -= n` they replace whenever turn_player_locks == 0 (every deck without a
// lock card): LoseLife subtracts exactly `amount`, negative included (no raw site relies on it, but a refactor does
// not get to change it). A 2HG second head (index 2 in a ChosenTarget) never reaches here: every caller indexes
// players[] directly, as the raw sites did.
inline int LifeLockBit(int player) { return player == 0 ? 0 : 1; }
inline bool PlayerCantLoseLifeNow(const GameState& s, int player)
{ return ((s.turn_player_locks >> LifeLockBit(player)) & GameState::kLockNoLifeLoss) != 0; }
// The life actually lost (0 under the lock; `amount` otherwise).
inline int LoseLife(GameState& s, int player, int amount)
{
    if (amount > 0 && s.turn_player_locks != 0 && PlayerCantLoseLifeNow(s, player)) { return 0; }
    s.players[static_cast<std::size_t>(player)].life -= amount;
    return amount;
}
// CR 119.8: may `player` pay `amount` life now? ONLY the lock part -- every caller keeps its own "has enough life"
// test (CR 119.4), which differs by card (a fetch at 1 life, a Phyrexian symbol at exactly 2, ...).
inline bool CanPayLifeNow(const GameState& s, int player, int amount)
{ return amount <= 0 || s.turn_player_locks == 0 || !PlayerCantLoseLifeNow(s, player); }
inline void PayLife(GameState& s, int player, int amount)
{ s.players[static_cast<std::size_t>(player)].life -= amount; }
// "Can't lose the game" for `player` (its own lock, or its opponent's "can't win"): the own-death checks
// (SelfHasLost, dmgev::SbaCheckpoint, the duel's side-lost tests) ask this.
inline bool PlayerCantLoseGameNow(const GameState& s, int player)
{
    if (s.turn_player_locks == 0) { return false; }
    const int me = LifeLockBit(player);
    return ((s.turn_player_locks >> me) & GameState::kLockNoLose) != 0
        || ((s.turn_player_locks >> (1 - me)) & GameState::kLockNoWin) != 0;
}
// CR 704.5b under the lock: a draw from an empty library while the drawer can't lose the game is consumed by that
// SBA check and never loses later. EVERY "the active player drew from an empty library" site goes through here
// (25 sites, byte-identical with no lock).
inline void MarkLostOnDraw(GameState& s)
{ if (!PlayerCantLoseGameNow(s, s.active_player_index)) { s.player_lost_on_draw = true; } }
// "Players gain hexproof" (CR 702.11d): an OPPONENT's spell or ability can't target `player`; its own still can.
inline bool PlayerHexproofNow(const GameState& s, int player)
{ return ((s.turn_player_locks >> LifeLockBit(player)) & GameState::kLockHexproof) != 0; }
inline bool PlayerTargetableBy(const GameState& s, int player, int caster)
{ return LifeLockBit(player) == LifeLockBit(caster) || !PlayerHexproofNow(s, player); }
// P24: "Spells you control can't be countered this turn" (Veil of Summer) on `player`. The ONE reader is
// SpellUncounterableNow (core/Uncounterable.h); the rider emission asks it to know whether a lock card could still set it.
inline bool SpellsUncounterableLockNow(const GameState& s, int player)
{ return ((s.turn_player_locks2 >> LifeLockBit(player)) & GameState::kLock2Uncounterable) != 0; }
// P24: "You ... gain hexproof from blue and from black until end of turn" (Veil of Summer; CR 702.11d / 702.11e): may a
// spell or ability of colours `src_colors` (a Card::Bit(Color) mask) controlled by `src_controller` target `player`?
// Only an OPPONENT's source is stopped. Player::hexproof_from_colors_this_turn, 0 for every player of every other deck.
inline bool PlayerHexproofFromBlocks(const GameState& s, int player, int src_controller, std::uint32_t src_colors)
{
    if (LifeLockBit(player) == LifeLockBit(src_controller)) { return false; }
    return (static_cast<std::uint32_t>(s.players[static_cast<std::size_t>(LifeLockBit(player))].hexproof_from_colors_this_turn)
            & src_colors) != 0;
}

// COMBAT-PIN READ WITNESS (perf, 2026-10-15). Bumped by EVERY reader of the two combat-resolved
// land-search pins -- GameState::scripted_attack_land_search and scripted_combat_land_search_crack:
// FireAttackLandSearch / FireCombatLandSearchCracks (core/LandSearch.h, the consumers; the attack
// projection's CountAttackLandSearchPump reaches the pins only through FireAttackLandSearch),
// BuildSimKey and dominance::Build (the two state keys that fold them), and the turn-start reset.
// A main-phase apply across which this did not move cannot have depended on the pins' values, which
// is what lets SolveWithLookahead share one such apply between a base plan and its combat-pin
// variants (see the COMBAT-PIN MAIN-PHASE SHARE there). Over-counting is safe (it only declines a
// share); a reader that does NOT bump it would be a soundness hole -- grep the two field names.
namespace combatpin
{
inline thread_local unsigned long long t_reads = 0;
}
