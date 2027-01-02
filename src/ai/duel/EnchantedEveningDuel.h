#pragma once
// Enchanted Evening: the DUEL provider (docs/design/duel-provider.md B.1; duel-audit-round2.md WP11). It inherits
// EnchantedEveningProvider unchanged: at WP11 it overrides nothing that plays, so a duel plays exactly as under the goldfish
// provider. This deck's duel overrides land here and in EnchantedEveningDuel.cpp. Planned: WP14 (DefenderPermanentValue, lock-piece valuation), WP10b (response menu), duel-provider.md B.2 items 2/4/5 (tutor list, answer-first order, bottoming).
#include "DuelBase.h"

class EnchantedEveningDuel final : public DuelBase<EnchantedEveningProvider>
{
public:
    using DuelBase<EnchantedEveningProvider>::DuelBase;
    const char* DuelName() const override;
    // s11fix-vote item 3b / s12fix-manaland: the early land-drop prune's thresholds, in MANA (DuelBase.h duelland::StandingMana).
    // PLACEHOLDER values (s12fix-manaland, 2027-01-02) AWAITING THE USER'S NUMBERS:
    // always make the drop below 3 mana, below 5 unless a land-drop punisher, hold freely from 5.
    // Utopia Sprawl / Wild Growth count; Enchantress's Presence 3, Opalescence / Parallax Wave / Calming Verse 4, Enchanted
    // Evening 5.
    duelland::Thresholds EarlyLandThresholds(const GameState&) const override { return { 3, 5 }; }
    // COLOUR NEED (MTG_DUEL_COLOUR_NEED, default off; ColourNeed.h): EE's fetch targets stay as the ruled prune leaves
    // them (they are searched); NEED only ORDERS them (the parent brief, 2026-12-22: "EE already searches its fetch
    // targets; for EE, NEED/DANGER may only order them").
    bool ColourNeedOrderOnly() const override { return true; }
    bool IsLockOrComboPiece(const CardDefinition& def) const override;
    int DefenderPermanentValue(const GameState& s, int owner, int perm_index) const override;
    // E1 (docs/design/duel-threat-tiers-draft.md section 1, with the USER's Q-B amendment: the lone Sterling Grove is a
    // T0 target): this deck's OWN threat tiers, read by the opponent (DuelBase, MTG_DUEL_THREAT_ORDER).
    // USER Q4 (2026-12-22) amendments behind MTG_DUEL_THREAT_E1A (default ON): the combo rule (Opalescence always first
    // while the Wave + Opalescence combo is live), the Parallax Wave VALUE against the remover, and the temporary-answer
    // order. Definitions: EnchantedEveningDuel.cpp "THE USER's Q4 AMENDMENTS".
    int ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const override;
    // The Parallax Wave at `perm_index`'s value to the remover, in T1 points [0, kThreatTierStep) (Q4 (a)).
    static int WaveThreatValue(const GameState& s, int perm_index, const ThreatCtx& ctx);
    // E1 consumer: Force of Vigor's target SETS in the opponent's declared tier order (MTG_DUEL_THREAT_ORDER; ORDER only,
    // after the goldfish provider's own-target restriction). Off: the provider's answer unchanged.
    void DestroyUpToArtEnchTargetOptions(const GameState& s, int controller,
                                         std::vector<std::vector<int>>& options) const override;
    // USER 2026-12-11 Q2 ("Always sweep makes sense for any opponent creatures."): the loop sweep is never held while
    // the opponent controls a creature our Wave can target (DecisionProvider.h; the creature check is at each site).
    bool DuelAlwaysSweepsCreatures() const override { return true; }

    // WP10b (duel-audit-round2.md R2-13; WP10 sub-package b): EE's instant-speed RESPONSE MENU on the opponent's turn
    // (the generalised windows of WP10a, ai/duel/DuelResponse.h). The menu only RESTRICTS and ORDERS; the driver
    // searches {pass} + the menu (GenericWindow's exchange; pass always offered and wins every tie). Definitions and the
    // rule each option follows: EnchantedEveningDuel.cpp, "WP10b".
    unsigned DuelResponseWindows(const GameState& own) const override;
    void DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const override;

    // F4b (ee-census-losses D4, EE__Merfolk__07): THE WAVE FIRST UNDER LETHAL. A plan-trial ORDER tier (DecisionProvider
    // PlanMoveOrderFront: tried first among its peers; nothing removed, a strictly better plan still wins, the idle pass
    // still offered). Live when the opponent's creatures on board could attack for our life next turn (public facts
    // only). Then a plan casting Parallax Wave is tried first; with no Wave in hand or on our battlefield, a plan whose
    // Sterling Grove tutor names Parallax Wave (the sorcery-speed tutor, so next turn's full mana casts it) is. MTG_EE_
    // LETHAL_WAVE_FIRST (DEFAULT ON: a pure ORDER); not in human play or under the unpruned gate. Definition in the .cpp.
    bool PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                            bool projected_lethal) const override;
    // THE BUCKET HAND POLICY (ai/duel/EeHandEval.h; USER 2026-12-26: "To start I would fix the discard heuristic for EE
    // and have it take over from the default keep and bottoming"; curves and quotas PENDING USER REVIEW). One
    // opponent-aware bucket assignment drives the cleanup shed order and the London bottom; the keep (a STOPGAP until the
    // learned duel keep model, BucketKeep.h) compares how well the hand fills the buckets with a mulligan's expectation. MTG_DUEL_EE_HANDEVAL (heurarm
    // DUEL_EE_HANDEVAL), DEFAULT ON (the USER's decision); =0 -> the goldfish provider's answers (the A/B control arm).
    std::vector<int> CleanupDiscardCandidates(const GameState& s,
                                              const std::vector<std::string>* required_pieces) const override;
    std::vector<int> CleanupDiscardShedOrder(const GameState& s,
                                             const std::vector<std::string>* required_pieces) const override;
    KeepGuard KeepFloorState(const GameState& s, const std::vector<Card>& hand, int mulligan_count,
                             bool on_the_play) const override;
    bool BottomByProvider(const GameState& s, int count, std::vector<int>& bottom) const override;
    // s12fix-ee item 8: the pitch (Force of Vigor's exiled green card) is the card the bucket hand policy loses least by
    // exiling (eehand::RemovalLoss; exact ties stay for the searched pitch). MTG_DUEL_EE_PITCH_BUCKET, default ON.
    void DuelPitchRestrict(const GameState& s, int controller, std::vector<int>& cands) const override;
    // s12fix-ee item 3: land Auras SPREAD over our lands (hosts holding fewer of our land Auras first). An ORDER only.
    // MTG_DUEL_EE_AURA_SPREAD, default ON.
    void LandAuraHostOrder(const GameState& s, int controller, const CardDefinition& aura,
                           std::vector<int>& land_numbers) const override;
    // The keep depends on the opponent (its answers' targets): the opponent terms join the shared-mulligan key.
    std::string DuelMulliganKey() const override;

    // THE LAND-DROP PRUNE (USER suggestion 2026-12-19; measurement arms P1 / P2, both DEFAULT OFF; EnchantedEveningDuel.cpp).
    bool NoLandPlanDominated(const GameState& s) const override;
    bool LandDropBeforeIdlePass(const GameState& s) const override;
    int LandDropPruneReason(const GameState& s) const override;

    // SELF-HARM LAST (set6 review C, 2026-12-26; MTG_EE_SELF_HARM_BACK, DEFAULT ON; EnchantedEveningDuel.cpp). A plan that
    // exiles one of our own blink-inert permanents with Parallax Wave, or casts Oblivion Ring with no opposing nonland
    // permanent to take, is tried after its peers AND after "do nothing more". ORDER only.
    bool PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel,
                           bool projected_lethal) const override;
    bool IdlePassBeforeBackTier(const GameState& s) const override;
    // The predicate itself (exposed for the unit test).
    static bool SelfHarmPlan(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel);
    // s8fix-eefov item 4 (MTG_EE_WAVE_ATTACK_BACK, DEFAULT ON, ORDER only): a Wave that could attack this turn exiling itself
    // or our own Sterling Grove (the self-blink reset) is ordered last and behind the pass. The predicate (unit test).
    static bool WaveAttackForfeitPlan(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel);

    // OBLIVION RING HOLD (set6 review C2 follow-up, 2026-12-27; MTG_EE_ORING_HOLD, DEFAULT OFF -- a lossy prune, adoption
    // needs data + the USER): an Oblivion Ring cast whose every legal enters-trigger target is one of our OWN blink-inert
    // permanents (no opposing nonland permanent, no Wave / O-Ring / Opalescence of ours to reset) is not collected.
    bool RestrictsCollectedActions() const override;
    bool CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const override;
    // The predicate itself (exposed for the unit test).
    static bool ORingOnlyHitsOwnInert(const GameState& s, int me);

    // PARALLAX WAVE WINDOWS (prunes-ee task B; USER 2026-12-31 item 3; MTG_EE_WAVE_WINDOWS, heurarm EE_WAVE_WINDOWS,
    // DEFAULT OFF -- a lossy prune: adoption needs a held-out A/B, a large-budget check and the USER). On OUR OWN turn's
    // main phases an OPPOSING Wave target is admitted only when (a) it benefits other creatures (a lord, a cost reducer,
    // team mana, an others-ETB watcher: duelroles::BenefitsOtherCreatures, or IsLordPermanent for a copy) -- the USER's
    // early-removal exception; or (a2) it is a mana creature (mana denial for their next turn); or (b) in MAIN 1 it could block an attacker of ours that can attack this turn (the Wave's
    // own attack); or (c) the duel card-roles table does not classify it (fail safe). Our own targets (blinks, resets),
    // the whole-loop sweep action, every opponent-turn window (the WP10b menu: their combat, removal of the Wave, the end
    // step's sweep) and "do nothing more" are untouched. Never in human play or under the unpruned gate. Definition in
    // the .cpp.
    std::vector<int> FadeExileCreatureTargets(const GameState& s, int controller, const Permanent& src,
                                              const std::vector<int>& legal) const override;
    // The predicate (exposed for the unit test): is the OPPOSING creature `q` admitted on `controller`'s own main phase?
    static bool WaveOwnTurnTargetAdmitted(const GameState& s, int controller, const Permanent& q);
    static bool WaveWindowsOn();
    // spd-prunecyc P3 (docs/design/duel-spd-prunecyc.md): MTG_EE_FCAST_WAVE_WINDOWS (heurarm EE_FCAST_WAVE_WINDOWS, DEFAULT OFF,
    // lossy): the rule above applied ONLY inside forecast games (bindlog::t_in_forecast), i.e. to EE as the opponent model.
    static bool FcastWaveWindowsOn();
};
