#pragma once
// DUEL hooks into the turn structure (docs/design/duel-s1-plan.md 6.1, the race-aware objective). The duel driver
// (src/duel/DuelRunner.cpp) installs a hook on a side's own helper thread; GameEngine's rollout opponent turn and
// TurnSolver's SimulateEndAndStartNextTurn call it at the passive opponent's notional combat. Null (one thread-local
// pointer compare) on every goldfish, control and mulligan thread, so nothing outside a duel side can reach it.
#include <utility>
#include <vector>
struct GameState;
struct Card;
struct CardDefinition;
struct StackEntry;
class DecisionProvider;

namespace duelhook
{
// PUBLIC CARD KNOWLEDGE (duel NC, docs/design/duel-nc.md 7.5): on a non-clairvoyant duel side's threads, EnterHand and a
// revealed tutor-to-top mark the card Card::m_public_known. False everywhere else (goldfish, control, unit tests): no mark.
inline thread_local bool t_track_public = false;
// REVEAL-TRACKING FIXES (duel-nc.md 7.9.1; MTG_DUEL_NC_REVEALFIX, DEFAULT ON, per job): t_track_public && the flag. A
// drawn or dug top card the other side saw stays known; Goblin Guide's nonland and Galadriel's nonland stay known on
// top; Silvergill Adept's revealed Merfolk is marked; a shuffle forgets the cards' public marks. =0 = the nc_known
// tracking as it was (an A/B arm).
inline thread_local bool t_reveal_fix = false;
// MULLIGAN-KEEP EVIDENCE BOOKKEEPING (duel-nc.md 7.9): t_track_public && (MTG_DUEL_NC_KEEPCOND || MTG_DUEL_NC_LANDMISS).
// While set, EnterHand stamps Card::m_priv_hand and counts Player::nc_priv_draws, the duel stamps the kept hand and
// GameEngine::RunDuelTurn notes a missed land drop. False everywhere else: nothing written.
inline thread_local bool t_track_keep = false;
// UNSPENT-MANA EVIDENCE BOOKKEEPING (idea-worlds A, docs/design/duel-idea-worlds.md): t_track_keep && MTG_DUEL_NC_UNSPENT
// (nckeep::Install). While set, GameEngine::RunDuelTurn records Player::nc_unspent at the end of each own turn. False
// everywhere else: nothing written.
inline thread_local bool t_track_unspent = false;
// The opponent's notional combat inside a LOOKAHEAD (never the real game: the real opponent attacks in its own state
// and its combat crosses the channel). Returns false iff player 0 (the searching side) lost in it.
using OppCombatFn = bool (*)(GameState& s);
inline thread_local OppCombatFn t_opp_combat = nullptr;

// LAND LIFE (USER 2026-12-04, ruling 2d: "Burn is a case where the 'always get shockland' heuristic is often wrong. In
// that situation you often fetch basics or have the land enter tapped if you don't need it this turn."; USER 2026-12-05,
// Q2: "No, we should not search that choice. Instead we should leave it untapped if we can afford to within the context
// of the current line."; the TIMING ruling: "The only issue is that you cannot make clairvoyant decisions like that.
// Better would be to play the land or crack the fetch at the earliest legal time prior to when we need it."). Set on a
// duel side thread after its mulligan (DuelRunner; manifest "land_life": "searched", the default). While set, the
// TIMING MODEL (DuelLandTimingFold, TurnSolver.cpp; the end-of-opponent's-turn crack, DuelRunner.cpp): a shock enters
// untapped (2 life) only for a line whose actions need it now, else tapped, as late as legal (the last main); a fetch is
// played and HELD, cracked in the line only where its land is needed now, else at the end of the opponent's turn
// (into a tapped land); its targets follow t_fetch_mode. False on every goldfish, control and mulligan thread.
inline thread_local bool t_land_life = false;
// FETCH TARGETS ON A DUEL SIDE (USER 2026-12-05, Q2: "The bigger question is whether we should get a basic instead when we
// use a fetchland."; the default is the USER's call). Read by NarrowOnPlayFetch only while t_land_life is set:
// 0 = SEARCHED, every target fanned (the default so far); 1 = TOP1, the goldfish's provider width (OnPlayFetchWidth);
// 2 = BASIC, a lossy provider prune to the basics that supply every colour the hand still lacks (DuelBasicFetchPrune,
// DecisionProviders.cpp), the full fan when no basic does; 3 = RULED (WP21, the USER's ruling 2026-12-06: "Fetch-land
// should be possible to prune in most cases. We only need to worry about life if we need the mana this turn, need more
// colours and are against a deck that threatens our life total in the early-mid game."), the duel provider's
// DuelFetchTargets (ai/duel/DuelProviders.h RuledFetchPrune) -- the manifest DEFAULT. Manifest duel "fetch" / "a_fetch"
// / "b_fetch". (The thread-local's own 0 is only the unit tests' starting value; DuelRunner always sets it.)
inline thread_local int t_fetch_mode = 0;
// Set (scoped) by DuelRunner's end-of-opponent's-turn crack around its target narrowing: the fetched land's mana is not
// needed this turn, so the ruled prune takes the most-colours land (it enters tapped). False everywhere else.
inline thread_local bool t_fetch_off_turn = false;
// ENCHANTED EVENING DUEL TUTOR ARMS (USER 2026-12-06, A5: "If there are no significant threats out I might not do it, but
// we can try both options. It is possible that sometimes preparing for a threat is the right move"; WP14a). The EE
// provider's enchantment-tutor list (Idyllic Tutor, Sterling Grove) never offers Oblivion Ring, and a Parallax Wave only
// while none is held. 0 = OFF (the goldfish list; DEFAULT, measurement only -- adoption is the USER's); 1 = AFTER:
// Oblivion Ring and a second Wave appended after the goldfish list; 2 = AHEAD: the same two ahead of it while a
// significant opposing threat is visible (EnchantedEveningProvider::TutorCandidates), else after. Manifest "ee_tutor":
// "off" | "after" | "ahead" (per side "a_ee_tutor" / "b_ee_tutor"). 0 on every goldfish, control and mulligan thread.
inline thread_local int t_ee_tutor = 0;
// ENCHANTED EVENING DUEL CAST ORDER DRAFT (USER 2026-12-06, A6: "We should make a better cast order for EE when we can
// ... I don't think we need much of a fancy order for EE, but the land enchantments do need to be first."; WP14a). The
// USER's full order (EnchantedEveningProvider::CastOrderRank), ADOPTED for EE duels by the USER 2026-12-22 (Q1: "My
// order is probably good, but we do have a bit of an issue right now evaluating such changes in 1v1."). Manifest
// "ee_cast": "draft" (DEFAULT, duel::SideConfig::ee_cast_draft = true) | "generic" (the A/B control arm). This thread
// flag itself stays false outside a duel side: false on every goldfish, control and mulligan thread.
inline thread_local bool t_ee_cast_draft = false;
// VEXING DEVIL'S CHOICE IS THE DEFENDER'S (USER 2026-12-04, ruling 2c: "we need to let Vexing Devil through as a
// creature in the mid to late game"). Set on a duel side thread after its mulligan (manifest "vexing": "defender",
// the default). While set, VexingDevilOpponentTakesDamage asks DuelDefenderLetsDevilThrough (SpellEffects.h) first:
// the opponent (the duel's other side, seen through its projections and life) declines the damage mid-to-late.
inline thread_local bool t_vexing_defender = false;
// THE DEFENDER'S OWN DEVIL REASONS (USER 2026-12-05; SpellEffects.h DuelDefenderLetsDevilThrough). Set on the Devil
// controller's thread for its REAL turn by DuelRunner, from the defender's state read on the defender's thread before
// that turn: `real` = the Devil controller's real state (copies -- its lookahead, its forecasts -- never match it, so
// they see the public part of the rule only), `removal` = Parallax Wave fade counters + castable exile-removal in hand,
// `soon` = the lock pieces are in place or castable next turn.
struct DevilDefender
{
    const GameState* real = nullptr;
    int removal = 0;
    bool soon = false;
    // The kill-blocker case is scored on both complete outcomes by the duel channel (WP14).
    bool (*kill_choice)(const GameState&, int defender, int amount, int devil_number) = nullptr;
    const DecisionProvider* defender_provider = nullptr;
    // A HUMAN defender (duel/DuelHuman.h, stage 1c) answers the real resolution itself: true = lets the Devil through.
    bool (*human_choice)(const GameState&, int defender, int amount, int devil_number) = nullptr;
};
inline thread_local DevilDefender t_devil{};

// W3-CC: THE NON-ACTIVE SIDE'S EXCHANGE CHOICE (Confusion in the Ranks: "its controller chooses target permanent another
// player controls"). An entrant can enter under the NON-active side's control inside the active side's state -- a token
// the active side's effect makes for it (Cityscape Leveler's Powerstone, a Gift), a card of the active side's library
// put under its control, the other side's Norin returning at our end step -- and then the CHOOSER is the other player.
// That is the opponent's decision, never one of the searching side's options, so it is decided by the other side's own
// model: duel::SearchExchangeChoice (DuelChannel.cpp, the SearchDevilKillChoice precedent: each legal target resolved on
// a copy and scored by DefenderLeaf with the chooser's provider), or a human chooser's own prompt. Installed by the duel
// driver on the active side's thread for its REAL turn only (`real` = that state; every search / rollout / forecast copy
// has another address and takes DecisionProvider::ExchangeTargetPick, the forecast of the choice, as before). Returns
// the battlefield index chosen out of `cands`, or -1 (not handled: the provider pick stands). Null on every goldfish,
// control and mulligan thread.
struct ExchangeChooser
{
    const GameState* real = nullptr;
    int (*choose)(const GameState& s, int chooser, int entrant_number, const std::vector<int>& cands) = nullptr;
    const DecisionProvider* chooser_provider = nullptr;
};
inline thread_local ExchangeChooser t_exchange_choice{};

// GIFTS ON A DUEL SIDE (WP20; USER 2026-12-06 Q4: "What widening is needed? Being careful about when to gift I suppose?
// If you are gaining life it is probably safe to always gift. As a side note, we probably should fix the Forbidden
// Orchard timing to actually match the card. One reason is that a typical play when you don't need the mana is to drop
// it on their turn."). Set on a duel side thread after its mulligan (DuelRunner; manifest "gifts": "searched", the
// default, for a deck holding a Forbidden Orchard or Varchild's War-Riders). False on every goldfish, control and
// mulligan thread, so the goldfish's every-turn Orchard model (SpawnForbiddenOrchardTokensTurnStart + the on-play
// spawn) is untouched there.
// While t_orchard_tap is set, Forbidden Orchard follows its card ("Whenever you tap this land for mana, target opponent
// creates a 1/1 colorless Spirit"): (a) a tap for MANA gifts -- after the outermost committed payment
// (TapForCostShared, the Deeproot Pilgrimage shape: the payer's trial taps roll back, so nothing fires inside them);
// (b) a GIFT-ONLY tap happens at the end of the opponent's turn: at our turn start, one Spirit per Orchard that was
// still UNTAPPED before our untap step (an Orchard tapped for mana in our last turn stayed tapped through theirs), as
// many as `t_gift_pin.orchard` says when the driver decided this turn (else every one: the model the search's own
// lookahead uses for future turns); (c) no on-play spawn (the land gifts when it is tapped, not when it is played).
inline thread_local bool t_orchard_tap = false;
// THE BOUNDARY DECISION for the REAL state's next turn (DuelRunner EndOfTurnGifts, searched; or always taken while
// the provider's DuelGiftAlwaysTaken prune holds). `real` = the state it applies to (a search / rollout copy never
// matches, so its future turns follow the model); `orchard` = how many eligible Orchards gift-tap at the opponent's end
// step (-1 = all, the model); `cu_pay` = Varchild's War-Riders' cumulative upkeep at that turn's upkeep: 1 pay,
// 0 sacrifice, -1 = the provider's PaysCumulativeUpkeep (the model). Consumed (cleared) by the turn it applies to.
struct GiftPin { const GameState* real = nullptr; int orchard = -1; int cu_pay = -1; };
inline thread_local GiftPin t_gift_pin{};
// ANNIHILATOR IS THE DEFENDER'S EDICT (duel-audit-round2.md R2-7 / R2-8, WP4; USER ruling 3: "Right, the opponent must
// choose for Annihilator."; CR 702.86a). Installed by DuelRunner on the ATTACKING side's thread for its real turn only;
// ApplyAnnihilator calls it with the trigger's total N already fixed (the trigger is on the stack, so exiling its source
// in response does not stop it). The hook first opens the defender's instant-speed window with the trigger on the stack
// (R2-8: its Parallax Wave may exile attackers before it sacrifices; atk_idx / declared_n are rewritten), then runs the
// defender's SEARCHED choice of the N permanents, and returns their card numbers in `victims` (true = chosen; false =
// not this state / not handled: the oldest-first rule applies, as in every lookahead and goldfish game, which is the
// attacker's prediction of the choice).
using AnnihilatorFn = bool (*)(GameState& s, int defender, int n, std::vector<int>& atk_idx, int& declared_n,
                               std::vector<int>& victims);
inline thread_local AnnihilatorFn t_annihilator = nullptr;
// W3-ZN: THE DEFENDER'S CHOICE OUTSIDE COMBAT (control decks batch 5, docs/design/control-decks-integration-plan-batch5.md
// W3-ZN; CR 701.17a "sacrifices ... of their choice"; Relic of Progenitus "target player exiles a card from their
// graveyard"). The annihilator hook's shape, made callable outside combat: a resolver of the ACTIVE side's REAL state
// whose clause makes the OTHER player choose calls it, and the defender's own process makes the choice -- its searched
// candidates (SearchAnnihilator over its identity classes) or, for a human defender, its own frames. Never the active
// side's pick. `kind` = DefenderPick; `n` = how many; `picks` receives card numbers in `s` (the defender's permanents /
// graveyard cards there). True = chosen; false = not this state (a lookahead, a rollout, a goldfish game, or no duel):
// the resolver's fixed rule then applies, as the attacker's PREDICTION of the choice (the annihilator doctrine).
// Installed by DuelRunner (in-process) and DuelSplit (the emulating peer and the split) on the active side's thread for
// its real turn; null everywhere else.
enum class DefenderPick : int
{
    EdictCreatures = 1,   // Portal to Phyrexia's ETB: sacrifice n creatures
    GraveyardExile = 2,   // Relic of Progenitus's {T}: exile n cards from your graveyard
};
using DefenderPickFn = bool (*)(GameState& s, int defender, int kind, int n, std::vector<int>& picks);
inline thread_local DefenderPickFn t_defender_pick = nullptr;
// W3-ZN: THE DUEL'S REAL-HAND SCOPE FOR A CORE RESOLVER (duel/DuelChannel.h RealHandScope). A resolver that searches or
// reveals the other player's hand (The Stone Brain) opens it around the hand part of its resolution; in a duel side's
// executor resolution on its REAL state with a real copy installed, players[1].hand is then the owner's REAL hand and
// every card that leaves it is recorded for the owner (a discard or, when it went to exile, a hand exile). Inactive
// everywhere else (the resolver acts on what the state holds, as the rollout does). Registered once by the duel module
// (DuelChannel.cpp); null in a build or a binary without it.
using RealHandOpenFn = void* (*)(GameState& s, bool revealed);
using RealHandCloseFn = void (*)(void* scope);
inline RealHandOpenFn g_real_hand_open = nullptr;
inline RealHandCloseFn g_real_hand_close = nullptr;
// DUEL HIDDEN HAND H6 (logs/duel/duel-hiddenhand.md): an OWNER-CHOICE discard (Syphon Mind's "each other player
// discards a card") resolved by a duel side's EXECUTOR on its real state: the owner discards `n` cards of its own choice
// in its own process (duel::RecordOwnerDiscard -> MsgKind::DiscardOwner). Registered by DuelChannel.cpp; a no-op on any
// state but the duel driver's real one (g_duel_life_real), so the rollout's twin call records nothing.
using RecordOwnerDiscardFn = void (*)(GameState& s, int n);
inline RecordOwnerDiscardFn g_record_owner_discard = nullptr;
class CoreRealHandScope
{
public:
    CoreRealHandScope(GameState& s, bool revealed)
    { if (g_real_hand_open != nullptr) { h_ = g_real_hand_open(s, revealed); } }
    ~CoreRealHandScope() { Close(); }
    bool Active() const { return h_ != nullptr; }
    // Close early (the owner's records must precede a later record of the same resolution).
    void Close()
    {
        if (h_ != nullptr && g_real_hand_close != nullptr) { g_real_hand_close(h_); }
        h_ = nullptr;
    }
    CoreRealHandScope(const CoreRealHandScope&) = delete;
    CoreRealHandScope& operator=(const CoreRealHandScope&) = delete;
private:
    void* h_ = nullptr;
};
// THE HUMAN SIDE'S ATTACK DECLARATION (duel Claude-play sweep 2: Cyclone N3, MBurn flag 3 -- "the engine attacks for
// the human"). Installed by DuelRunner on a HUMAN duel side's own thread (SideConfig::human), with that side's real state;
// called by AIEngine::DeclareAttackers for the real declaration only (never a rollout). `natural` is the engine's own
// declaration (card numbers), the frames' default. Returns true when it decided (`s` is the installed real state): `decl`
// then holds every chosen attacker as (attacker card number, the planeswalker it attacks or 0 = the defending player).
// False: not this state; the engine's declaration stands. Null on every engine side and outside a duel.
using HumanAttackFn = bool (*)(GameState& s, const std::vector<int>& natural, std::vector<std::pair<int, int>>& decl);
inline thread_local HumanAttackFn t_human_attack = nullptr;
// CHAIN LIGHTNING'S COPY, THE OTHER SIDE'S DECISION (docs/design/duel-small-set-cross-audit.md "Chain Lightning's missing
// copy"; CardParams::chain_lightning_copy). Called by SpellEffects.h ContinueChainLightning -- the executor's and the
// rollout's shared continuation -- when the resolving Chain Lightning (or a copy of it) damaged the NON-active player or
// a permanent that player controls. It opens the ChainCopy priority site (core/DuelResponseHooks.h) through
// duelhook::t_priority, which the duel driver installs for a side's REAL turn only and which declines every other state
// (a search, rollout or forecast copy); with no hook (every goldfish, control and mulligan thread) it returns -1 at once,
// so those games are untouched. Returns PrioritySite::chain_next: the player who may continue the chain (the responder
// again, after a copy that hit its own side), else -1. Defined in GameEngine.cpp, beside the other priority sites.
int ChainCopyPriority(GameState& s, const CardDefinition& def);

// ---- W3-HOLD: HOLD VS DEPLOY (docs/design/duel-hold-vs-deploy.md, WP-C6) ------------------------------------------------
// H1. THE FORECAST'S CAST RECORDER. Called by GameEngine::ResolveStack at the point where the active side's spell (not a
// copy) is about to resolve -- the AfterCast point, before any t_priority window -- only while set. Set ONLY on a
// development-forecast scratch thread for the duration of one PlayForecast (DuelRunner.cpp), and the callee records only
// for the forecast game's own top-level state (pointer match), so Y's own searches and rollouts inside the forecast, which
// run on the same thread, are never recorded. Read-only in a forecast as made: it never changes the state, so a forecast
// is byte-identical with or without it. Null on every other thread (goldfish, control, mulligan, a duel side's own thread).
// H5: in a COUNTER COUNTERFACTUAL (duel/DuelChannel.h ForecastCounterAlts, a replay of the forecast with some of its
// spells countered) it returns TRUE for a spell the replay counters, after moving the card to the zone the counter names
// (ctrlinject::MoveCounteredSpell): the engine then skips the spell's resolution exactly as for the control-injection
// counter below it (the cast triggers already fired, the mana stays spent). False in every other case.
using CastRecordFn = bool (*)(GameState& s, const StackEntry& e);
inline thread_local CastRecordFn t_fc_cast_record = nullptr;
// H3. THE NOTIONAL OPPONENT TURN'S REACTION AXIS (duel-hold-vs-deploy.md 4.3). Inside our own-turn lookahead each notional
// opponent turn (duel::LookaheadOpponentCombat) may now apply OUR instant-speed reactions -- a counter at a forecast cast,
// an instant draw / cycling / flash creature / burn at its end step -- built by our own duel provider's response menu (the
// SAME menu the real window searches). Each reaction point is a SEARCHED digit of the BoundaryFan at the crossing
// (TurnSolver.cpp, `react_`): "pass" is rank 0 at every point, so rank 0 everywhere is the line as before.
//   g_react_live   -- may the crossing from `s` (our state at our end of turn) meet a non-empty reaction menu? A cheap
//                     over-approximation (the hook re-checks every point). Registered once at static initialisation by
//                     duel/DuelChannel.cpp; it answers false unless the calling thread's t_opp_combat is the duel
//                     lookahead hook with a development forecast installed, so every goldfish / control / mulligan thread
//                     (and every duel thread without a forecast) reads false. Null in a build without the duel library.
//   t_react_probe  -- set by BoundaryFan::Cross around one crossing: the hook appends the WIDTH (1 + options, pass
//                     included) of every reaction point it met, in time order, so the fan learns its odometer's radices
//                     crossing by crossing (the crossing-land probe's shape). Null elsewhere.
// The pin itself is GameState::scripted_opp_reaction (stamped by the fan, consumed by the hook).
using ReactLiveFn = bool (*)(const GameState& s);
inline ReactLiveFn g_react_live = nullptr;
// SET7 tera-4: THE DEFENDER'S HAND AS THIS SAMPLE DEALT IT, for the active side's own-turn model of the defender's
// free instant answers (ai/DuelDefenderModel.h ApplyDefenderHandForce). Returns the current development forecast's dealt
// hand (duel::Forecast::det_hand: the joint sample's determinisation of the other side's hand, never its real hidden
// cards under nc) when `s` is the turn that forecast was made for, else null (a later turn of the search: the hand may
// have been spent; no forecast on this thread). Registered by the duel library (DuelChannel.cpp); null without it.
using DefenderHandFn = const std::vector<Card>* (*)(const GameState& s);
inline DefenderHandFn g_defender_hand = nullptr;
// What a reaction point decides (its WAVE weight, TurnSolver.cpp "THE REACTION WAVES"): a reaction at a forecast cast
// (a counter, or another after-cast action: H3b), at its after-attackers step (a flash blocker, burn at an attacker: H3b),
// at its end step (draw-go, cycling, a flash creature, end-step burn), or a SUB-CHOICE of a reaction already taken (a
// put-back, a pitch card, a resolution choice, a follow-up the reaction pushes: weight 0, it is part of that reaction).
enum class ReactPoint : unsigned char { Event = 0, Attack = 1, End = 2, Sub = 3 };
struct ReactProbe
{
    std::vector<int> sizes;             // per reaction point met, in time order: 1 + its options (pass included)
    std::vector<ReactPoint> kinds;      // W3-HOLD H3 budget: each point's kind, parallel to `sizes`
};
inline thread_local ReactProbe* t_react_probe = nullptr;
// THE RESPONDER'S OWN-STATE CAST ON THE OTHER SIDE'S TURN (W3-EOT review, 2026-12-25). Set (scoped, OffTurnOwnCastScope)
// by OpponentResponses' own-state cast closures (OwnActionOptions (b) CastOwnInstantPay and (d) the flash family) around
// the cast's triggers. The other side's permanents in that state are PROJECTIONS: an effect on them never reaches the
// active state. So a cast trigger's optional bounce there (Hullbreaker Horror's / Brinelin's "return target nonland
// permanent", SpellEffects.h FireBounceTriggerInstance) takes the engine's unpinned default -- DECLINE -- on EVERY thread:
// the human target prompt (the full legal set, both sides) is not opened there, because a projection bounced in the
// responder's state is a fictional effect, and the active side's thread (no human chooser) would reconstruct a different
// state (the WP-S2 divergence class). A named deferral (OpponentResponses.h NOT OFFERED): the off-turn bounce as a
// searched choice with the target in the active state needs R4's window_x_op. False on every other path and thread.
inline thread_local bool t_offturn_own_cast = false;
struct OffTurnOwnCastScope
{
    bool saved;
    OffTurnOwnCastScope() : saved(t_offturn_own_cast) { t_offturn_own_cast = true; }
    ~OffTurnOwnCastScope() { t_offturn_own_cast = saved; }
    OffTurnOwnCastScope(const OffTurnOwnCastScope&) = delete;
    OffTurnOwnCastScope& operator=(const OffTurnOwnCastScope&) = delete;
};
}  // namespace duelhook
