// Unified combat core -- see Combat.h for what is shared and what deliberately is not.
#include "../core/EnvFlags.h"
#include "Combat.h"
#include "../cards/CardDatabase.h"
#include "../core/GameLogger.h"
#include "../core/SpellEffects.h"
#include "../core/OpponentDiscard.h"   // Hypnotic Specter (oppdiscard::FireDamageTriggerRandomDiscard)
#include "../core/DamageEvents.h"   // dmgev::t_pay_hold (MTG_FB_HOLD_BANKED)
#include "EngineFlags.h"
#include "ManaPayment.h"           // AvailableManaPool
#include "Blocking.h"              // control-mode replays only (GameState::ctrl_block)
#include "../core/DuelResponseHooks.h"   // the duel after-blockers window (WP10a; null outside a duel side's real turn)
#include "../core/DuelCensus.h"          // WP-S0: the duel priority-point census (logging only)
#include "../core/LifeFloor.h"           // set8 floor: combat damage to a player meets a damage life floor
#include <atomic>
#include <cstdio>
#include <limits>

// LOWER BOUND on the combat damage `p` would deal if it attacked right now, mirroring the base_pw
// build in ResolveCombatDamage below. Two terms are deliberately omitted, BOTH of which only ever
// ADD: the exalted bonus (it depends on the final attacker count, which is what we are still
// deciding) and the Jitte rider. So `== 0` here is the conservative reading "this creature would
// deal no damage"; it can never claim 0 for a creature that would actually connect.
//
// Its one caller is the reference-replay attacker pin. Nothing in autonomous play or the rollouts
// reaches it.
static int AttackerDamageLowerBound(const GameState& state, const Permanent& p, int active)
{
    const bool animated = p.is_animated;
    auto [lord_pb, lord_tb] = ComputeLordBonus(p.card, state, active, p.AnimatedAllTypes(), &p);
    (void)lord_tb;
    int base_pw = p.EffectivePower() + lord_pb;
    if (const CardDefinition* adef = CardDatabase::Instance().LookupCached(p.card))
    {
        if (animated) { base_pw += adef->params.animate_power; }
        base_pw += DynamicBasePower(*adef, state, active);
    }
    base_pw += AuraBonusFor(p, state).first;
    base_pw += EquipBonusFor(p, state).first;
    return base_pw;
}

int AskHumanAttackHolds(GameState& state)
{
    if (g_play_dig_chooser == nullptr || (!state.reflect_armed && !state.deck_has_attack_alone)) { return 0; }   // W1-2: Master
    const int active = state.active_player_index;
    if (active != 0) { return 0; }   // the human's deck is player 0 under --claude-play
    const DecisionProvider& provider = ResolveProvider(state);
    // The pin's default, read exactly as DeclareAttackerIndices consumes it (battlefield order, eligible only).
    const std::vector<std::string>* pin =
        g_play_attackers_chooser != nullptr ? (*g_play_attackers_chooser)(state.TurnSeq()) : nullptr;
    std::vector<std::string> want = pin != nullptr ? *pin : std::vector<std::string>{};
    std::vector<int> holds;
    int asked = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != active) { continue; }
        if (!CanAttackFull(p, state.battlefield, active)) { continue; }
        bool named = false;
        if (pin != nullptr)
        {
            auto it = std::find(want.begin(), want.end(), p.card.m_name.str());
            if (it != want.end()) { want.erase(it); named = true; }
        }
        if (!provider.MayDeclineAttack(state, p)) { continue; }
        if (!named && !provider.AttackWith(state, p)) { continue; }   // it would not attack: nothing to decline
        const int def = (pin != nullptr && !named) ? -1 : 0;
        const std::vector<Card> examined{ p.card };
        const std::vector<int> legal{ 0 };
        const std::string source = p.card.m_name.str() + " (may attack) -- attack with " + p.card.m_name.str()
            + " this combat, or keep it home";
        ++asked;
        if ((*g_play_dig_chooser)(state, active, source, examined, legal, def) != 0) { holds.push_back(p.card.m_number); }
    }
    if (!holds.empty())
    {
        std::vector<int> codes;
        for (int n : holds) { codes.push_back(dmgrx::AttackHoldCode(n)); }
        state.scripted_combat_reflect.insert(state.scripted_combat_reflect.begin(), codes.begin(), codes.end());
    }
    return asked;
}

static std::vector<int> DeclareAttackerIndicesRaw(const GameState& state);
// 8 Rack R8-E (Ensnaring Bridge): the declaration minus every attacker the static forbids -- after every pin and the
// heuristic (a "can't" beats them all, CR 101.2). One bool test for every deck without a Bridge.
std::vector<int> DeclareAttackerIndices(const GameState& state)
{
    std::vector<int> atk_idx = DeclareAttackerIndicesRaw(state);
    if (state.deck_has_attack_statics && !atk_idx.empty())
    {
        atk_idx.erase(std::remove_if(atk_idx.begin(), atk_idx.end(), [&](int i)
        { return BridgeForbidsAttack(state, state.battlefield[static_cast<std::size_t>(i)]); }), atk_idx.end());
    }
    return atk_idx;
}
static std::vector<int> DeclareAttackerIndicesRaw(const GameState& state)
{
    std::vector<int> atk_idx;
    const DecisionProvider& provider = ResolveProvider(state);
    const int active = state.active_player_index;
    // P11 (core/CastLock.h): "creatures can't attack this turn" (kicked Orim's Chant) / "creatures that player controls
    // can't attack this turn" (Oriss). A "can't" beats "attacks each combat if able" and every pin (CR 101.2), so no
    // attacker is declared -- the ONE declaration both worlds share (the executor's AIEngine::DeclareAttackers, the
    // rollout's SimulateOneCombat, every projection that re-runs the declaration). 0 for every game without the card.
    if (CantAttackThisTurn(state, active)) { return atk_idx; }
    // Reference-replay attacker pin (--force-attackers; nulled by RevealLogPause -> real
    // declaration only). The recorded game's attack set overrides the willingness heuristic
    // (AttackWith) but never legality (CanAttackFull): declare exactly the eligible recorded
    // names, consuming the multiset so duplicate names pin the right number of copies. Player 0
    // only -- the human's deck is always player 0 under --claude-play, and the recording says
    // nothing about opponent combats.
    //
    // THE PIN IS A SUBSET, NOT THE SET, and treating it as the set is a bug that cost two Fungus
    // references (fixed 2026-09-20). test/viewer_protocol_check.py builds the pin by parsing the
    // play-viewer's combat text ("attacked: A (2), B (3) - 5 to opponent"), and that text is
    // assembled from attacker_descs, which is guarded on `power > 0` further down this very
    // function. A 0-POWER ATTACKER THEREFORE LEAVES NO TRACE IN THE RECORDING -- so its absence
    // from the pin carries no information at all, and forbidding its attack turns a display
    // filter into a play decision.
    //
    // It bit exactly where you would predict: Fungus runs Beastmaster Ascension
    // (quest_counter_per_attacker 1, +5/+5 at 7 counters) alongside Utopia Mycon, a 0/2 whose mana
    // ability costs a sacrifice rather than a tap -- so attacking with it is free, and each swing
    // is a counter. The recording's turn-4 text listed only the two Thallids that dealt damage,
    // the pin declared only those two, the Ascension banked 2 counters instead of 4, and the
    // anthem came online a turn late (claude_s1_gi0 win_turn 5 -> 6, claude_s2_gi1 6 -> 7). The
    // recordings were right -- their own boards show quest4 -- and so was the engine: replaying
    // either game with the pin removed reproduces the recorded win turn exactly.
    //
    // So: pinned names are declared as before, and a creature the pin does NOT name falls through
    // to the live willingness heuristic ONLY IF it would deal no damage, which is precisely the
    // class the recording cannot express. A creature that would connect is still governed by the
    // pin, which is what keeps the case the pin was built for intact (FiveColour s9_gi8: a changed
    // tap order sent a 1/2 Deathrite Shaman in on T4 and tapped a source the recorded post-combat
    // line needed -- power 1, so the rule below does not reach it and it stays pinned out).
    if (g_play_attackers_chooser && active == 0)
    {
        if (const std::vector<std::string>* pin = (*g_play_attackers_chooser)(state.TurnSeq()))
        {
            std::vector<std::string> want = *pin;
            for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
            {
                const Permanent& p = state.battlefield[i];
                if (p.controller_index != active) { continue; }
                if (!CanAttackFull(p, state.battlefield, active)) { continue; }
                auto it = std::find(want.begin(), want.end(), p.card.m_name.str());
                // A human HOLD answered at this declaration (AskHumanAttackHolds, step 9e) outranks the pin:
                // the prompt's default on a pinned turn IS the recorded set, so the two only disagree when the
                // replay's --choices stream says the recorded game held it. Consumed either way (the multiset
                // stays aligned with the recording's copies).
                if (it != want.end())
                {
                    want.erase(it);
                    if (!dmgrx::AttackHeld(state, p.card.m_number)) { atk_idx.push_back(i); }
                    continue;
                }
                // Invisible to the recording (see above): let the heuristic decide, exactly as it
                // would on an unpinned turn. The bound is conservative -- it never reports 0 for a
                // creature that would actually connect -- so this can only ever re-admit an
                // attacker the recorded text had no way to mention.
                if (AttackerDamageLowerBound(state, p, active) <= 0 && provider.AttackWith(state, p))
                { atk_idx.push_back(i); }
            }
            return atk_idx;
        }
    }
    // Gather the board's haste sources ONCE (usually none) instead of letting each creature's
    // CanAttackFull re-walk the whole battlefield for them. Same prefilter ResolveCombatDamage
    // applies to its lord scans below; byte-identical, and it takes this loop from O(N^2) to O(N)
    // in board size. That matters because the creatures which reach the haste scans at all are
    // exactly the ones that ENTERED THIS TURN, and a token deck enters them in bulk -- a Mycoloth
    // devour under Doubling Season can add dozens at once, and this function is re-run for every
    // subset the solver scores.
    const HasteSources hs = GatherHasteSources(state.battlefield, active);
    for (int i = 0; i < static_cast<int>(state.battlefield.size()); ++i)
    {
        const Permanent& p = state.battlefield[i];
        if (p.controller_index != active) { continue; }
        if (!CanAttackFull(p, state.battlefield, active, &hs)) { continue; }
        if (!provider.AttackWith(state, p)) { continue; }
        atk_idx.push_back(i);
    }
    return atk_idx;
}


// Neheb, the Worthy: "Whenever Neheb deals combat damage to a player, each player discards a card." Once
// per connecting copy in `damaging_idx`. Only OUR half is modelled: the passive opponent never casts and
// no decision reads their hand (disclosed deferral D10). The shed card is the provider's non-cleanup
// discard pick (surfaced as `discard`), and the discard is what can switch Neheb's own hand-size anthem
// ON. Shared by both damage-step shapes below (it was inline in the single-step loop's tail).
static void FireNehebCombatDamageDiscards(GameState& state, int active, const std::vector<int>& damaging_idx)
{
    for (int idx : damaging_idx)
    {
        if (idx < 0 || idx >= static_cast<int>(state.battlefield.size())) { continue; }
        const CardDefinition* nd = CardDatabase::Instance().LookupCached(state.battlefield[idx].card);
        if (!nd || nd->params.combat_damage_each_discards <= 0) { continue; }
        Player& ap = state.players[active];
        const std::string src_nm = state.battlefield[idx].card.m_name.str();
        std::vector<MadnessPending> mq;   // the shared discard hook (Vampires A1)
        for (int k = 0; k < nd->params.combat_damage_each_discards && !ap.hand.empty(); ++k)
        {
            const int hi = ChooseNonCleanupDiscardIndex(state, active, src_nm);   // surfaced as `discard`
            if (hi < 0) { break; }
            DiscardCardFromHand(state, active, hi, &mq, src_nm);
        }
        // A madness card discarded by a RESOLVING trigger: its trigger resolves after this one completes.
        ResolveEffectMadness(state, mq, src_nm);
    }
}

// Curiosity ("whenever enchanted creature deals damage to an opponent, you may draw a card") and
// Tandem Lookout's pair grant ("...draw a card"): once per combat-damage EVENT per connecting
// creature, then the Niv ping loop those draws start (OnCreatureDealtDamageToOpponent, the shared
// hook the ping itself also feeds). Last among the combat-damage triggers -- the controller orders
// them, and drawing after Neheb's discard is the order that keeps the drawn card. Nothing fires if
// combat damage already killed (the hook's OpponentHasLost guard). Executor + rollout share this.
// Re-found by m_number rather than trusting the recorded index: the hooks above only append today,
// but a creature that left (or a shifted index) must not hand its draws to a different body.
// `damaging_events` is filled iff the deck-constant gate (GameState::deck_has_draw_ping) is on, so it
// is aligned with `damaging_idx`; an unnumbered permanent -- m_number 0, a hand-built test board --
// keeps its recorded index. Shared by both damage-step shapes below.
static void FireCombatDamageDrawGrants(GameState& state, const std::vector<int>& damaging_idx,
                                       const std::vector<int>& damaging_num,
                                       const std::vector<int>& damaging_events)
{
    for (std::size_t k = 0; k < damaging_events.size(); ++k)
    {
        int src = -1;
        if (damaging_num[k] == 0)
        {
            src = damaging_idx[k];
            if (src < 0) { continue; }   // MTG_COMBAT_STABLE_SOURCES: an unnumbered source that left (never under =0)
        }
        for (int i = 0; src < 0 && i < static_cast<int>(state.battlefield.size()); ++i)
        { if (state.battlefield[i].card.m_number == damaging_num[k]) { src = i; } }
        if (src >= 0) { OnCreatureDealtDamageToOpponent(state, src, damaging_events[k]); }
    }
}

// W1-4 ATEMSIS, ALL-SEEING: "Whenever this creature deals damage to an opponent, you may reveal your hand ..." -- once
// per connecting source per step (the damage EVENT; a double striker's second step is its own event, reached by the
// two-step path's second call). Resolved LAST among the combat-damage triggers: the controller orders them, and the
// draws before it can only add a mana-value class. The shared resolution is SpellEffects.h ResolveHandMvAltWin
// (both worlds reach this function). One param test per connector when no Atemsis is on the board.
static void FireCombatDamageHandMvAltWin(GameState& state, const std::vector<int>& damaging_idx)
{
    for (int src : damaging_idx)
    {
        if (OpponentHasLost(state)) { return; }
        if (src < 0 || src >= static_cast<int>(state.battlefield.size())) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(state.battlefield[static_cast<std::size_t>(src)].card);
        if (d == nullptr || d->params.damage_to_opp_hand_distinct_mv_lose <= 0) { continue; }
        (void)ResolveHandMvAltWin(state, src);
    }
}

// HYPNOTIC SPECTER: "Whenever this creature deals damage to an opponent, that player discards a card at random." Once
// per connector per damage step (the damage EVENT: a double striker's second step is its own event, reached by the
// two-step path's second call). After Neheb's discard (the controller orders this combat's triggers, and neither
// reads the other's result), before the Curiosity draws and Atemsis. `damaging_idx` holds only creatures that dealt
// damage to the defending PLAYER (a walker hit, a blocked creature's damage and prevented damage never enter it).
// Executor + rollout share it. One param test per connector when no Specter is on the board.
static void FireCombatDamageOppDiscardRandom(GameState& state, int opp_idx, const std::vector<int>& damaging_idx)
{
    // Bounds, the "game already over" guard (state-based actions first, CR 704.3) and the param test are inside.
    for (int src : damaging_idx) { (void)oppdiscard::FireDamageTriggerRandomDiscard(state, src, opp_idx); }
}

// Gorgons (Vraska the Unseen's -7 Assassin tokens): "Whenever this token deals combat damage to a player, that player
// loses the game." For each connector of this step (a creature that dealt combat damage to the defending PLAYER --
// damage redirected to a planeswalker never makes a connector) carrying combat_damage_to_player_loses_game and
// controlled by the active player: GameState::won_by_effect (the engine's "the opponent lost": OpponentHasLost,
// dmgev::OpponentLostRaw, the duel's SideLost). Fired before Atemsis's alt-win (either ends the game). One param test
// per connector; nothing for every deck without the token.
static void FireCombatDamageLoseGame(GameState& state, const std::vector<int>& damaging_idx)
{
    for (int src : damaging_idx)
    {
        if (state.won_by_effect) { return; }
        if (src < 0 || src >= static_cast<int>(state.battlefield.size())) { continue; }
        const Permanent& p = state.battlefield[static_cast<std::size_t>(src)];
        if (p.controller_index != state.active_player_index || p.def_absent) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !d->params.combat_damage_to_player_loses_game) { continue; }
        state.won_by_effect = true;
        if (g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(state.turn_number, "win", "\xF0\x9F\x8F\x86 " + p.card.m_name.str()
                          + " dealt combat damage to the opponent -- the opponent loses the game");
        }
    }
}

// MTG_COMBAT_STABLE_SOURCES (SpellEffects.h CombatStableSourcesOn): re-find each recorded battlefield position by the
// permanent's card number (`ids`, aligned with `idx`) after a hook that can REMOVE a permanent. A Goblin Lackey put
// fires its permanent's enter cascade -- Goblin Chainwhirler's ETB kills an opposing creature, the legend rule bins a
// copy -- and every later position shifts down, so a hook reading the old position reads a different permanent. A
// source that has left becomes -1, which every hook skips (the hooks' bounds checks already did so for an index past
// the end). One cheap check per entry when nothing moved.
static void RefindCombatSources(const GameState& state, int controller, std::vector<int>& idx,
                                const std::vector<int>& ids)
{
    const std::size_t n = std::min(idx.size(), ids.size());
    for (std::size_t k = 0; k < n; ++k) { idx[k] = RefindPermanentByNumber(state, controller, ids[k], idx[k]); }
}

// ---- BLOCKING (control-mode replays only; ai/Blocking.h, design 5.6.1) ---------------------------------------
//
// Reached only when GameState::ctrl_block is set (a control-mode batch job) AND the defender declared at least one
// block; every other combat leaves `on` false and runs the code below exactly as before. With blocks, each attacker's
// damage of a step splits into a player part (life loss, the combat-damage-to-a-player triggers, the viewer line) and
// creature parts; lifelink reads the total dealt. The blockers deal their damage to the attacker each blocks. A step's
// creature damage is ONE simultaneous event applied after the step's player damage and lifelink and BEFORE the step's
// combat-damage triggers (state-based actions come before triggers are put on the stack, CR 704.3); positions are then
// re-found by identity, so the identity tracking (MTG_COMBAT_STABLE_SOURCES) is forced on for such a combat.
struct BlockCtx
{
    bool on = false;
    ctrlblock::Plan plan;
    std::vector<int>  atk_num;               // the attackers' card numbers, atk_idx order
    std::vector<int>  blk_num, blk_atk;      // every blocker: its card number and the attacker k it blocks
    std::vector<char> blk_fs, blk_ds;        // first / double strike as the first damage step begins (CR 510.4)
    std::vector<ctrlblock::CreatureHit> hits;   // this step's creature damage, applied together
};

// ---- ATTACKING A PLANESWALKER (CR 506.3, 508.1b, 510.1c; R2-33) ---------------------------------------------------
// The searched attack assignment (dmgrx::AttackPwTarget, the combat suffix's walker groups) sends an attacker at a
// planeswalker the defending player controls: the damage it would deal to that player (unblocked, or a trampler's
// excess) is dealt to the walker instead and removes that much loyalty (CR 120.3c, 306.8); none of it is damage to the
// player (no life loss, no "deals combat damage to a player" trigger, no spectacle). Lifelink still gains (702.15b).
// A walker gone before damage takes nothing and the attacker deals none (CR 506.4). The walkers this combat hit are
// checked for 0 loyalty when the combat ends (704.5i; KillHitWalkers), never mid-loop, so no battlefield index the
// damage loops hold moves. In a duel the walker is the OTHER side's projection: its loyalty loss crosses as a Loyalty
// message, its death as Dies (DuelChannel Diff).
static thread_local std::vector<int> t_walkers_hit;
// Gorgons (Vraska the Unseen +1, Permanent::walker_dmg_destroys): the creatures that dealt combat damage this step to a
// walker carrying the deterrent, as (attacker card number, the walker's controller = the trigger's controller). The
// trigger is put on the stack after the step's state-based actions and resolves even if the damage killed the walker
// (it triggered; nothing reads the walker at resolution), so it is recorded BEFORE the loyalty loss. Flushed by
// FlushWalkerDeterrent right after KillHitWalkers (CR 704.3 then 603.3) -- the inter-step flush and WalkerHitScope.
// Empty for every deck without Vraska (the bit is never set).
static thread_local std::vector<std::pair<int, int>> t_walker_deterrent_hits;
static bool RouteAttackerToWalker(GameState& s, int attacker_number, int opp_idx, int amount)
{
    const int w = dmgrx::AttackPwTarget(s, attacker_number);
    if (w == 0) { return false; }
    if (amount <= 0) { return true; }
    for (Permanent& q : s.battlefield)
    {
        if (q.card.m_number != w) { continue; }
        if (q.controller_index != opp_idx || !q.card.HasType(CardType::Planeswalker)) { return true; }
        if (q.walker_dmg_destroys) { t_walker_deterrent_hits.emplace_back(attacker_number, q.controller_index); }   // Gorgons
        q.loyalty -= amount;
        for (Counter& c : q.counters) { if (c.type == Counter::Type::Loyalty) { c.count = std::max(0, q.loyalty); } }
        t_walkers_hit.push_back(w);
        return true;
    }
    return true;
}
static void KillHitWalkers(GameState& s, const std::vector<int>& hit)
{
    bool any = false;
    for (int w : hit)
    {
        for (std::size_t i = 0; i < s.battlefield.size(); ++i)
        {
            const Permanent& q = s.battlefield[i];
            if (q.card.m_number != w) { continue; }
            if (q.loyalty > 0 || !q.card.HasType(CardType::Planeswalker)) { break; }
            s.NoteDuelLeave(w, GameState::DuelLeave::Sba);   // DUEL (R2-17): a state-based death, not a destroy
            s.players[static_cast<std::size_t>(q.owner_index)].graveyard.push_back(RevealedCard(q.card));
            s.battlefield.erase(s.battlefield.begin() + static_cast<std::ptrdiff_t>(i));
            any = true;
            break;
        }
    }
    if (any) { RefreshDevotionCreatures(s); RefreshTypeStatics(s); RefreshReconfigureCreatures(s); }
}
// Gorgons (Vraska the Unseen +1): resolve the recorded deterrent triggers -- destroy each creature that dealt combat
// damage to a deterrent walker (one simultaneous destroy per trigger controller; a creature already gone is skipped by
// the destroy; indestructible stays; regeneration allowed). Runs after KillHitWalkers (state-based actions first).
static void FlushWalkerDeterrent(GameState& s)
{
    if (t_walker_deterrent_hits.empty()) { return; }
    std::vector<std::pair<int, int>> hits;
    hits.swap(t_walker_deterrent_hits);
    for (int ctrl = 0; ctrl < 2; ++ctrl)
    {
        std::vector<int> nums;
        for (const auto& h : hits)
        {
            if (h.second == ctrl && std::find(nums.begin(), nums.end(), h.first) == nums.end()) { nums.push_back(h.first); }
        }
        if (nums.empty()) { continue; }
        if (g_play_event_sink && !g_tap_speculating)
        {
            EmitPlayEvent(s.turn_number, "trigger",
                          "Vraska the Unseen +1: destroy " + std::to_string(nums.size())
                          + " creature(s) that dealt combat damage to her");
        }
        DestroyNumbersTogether(s, ctrl, nums, "Vraska the Unseen +1", /*may_regenerate=*/true);
    }
}
// Scoped per ResolveCombatDamage call: a nested combat (the defender's block probes, a window's forecast) keeps its own
// list, and the walkers this combat hit die on every return path.
struct WalkerHitScope
{
    GameState& s;
    std::vector<int> saved;
    std::vector<std::pair<int, int>> saved_deterrent;   // Gorgons: Vraska +1's pending triggers (nested probes keep theirs)
    explicit WalkerHitScope(GameState& st) : s(st) { saved.swap(t_walkers_hit); saved_deterrent.swap(t_walker_deterrent_hits); }
    void Flush()
    {
        if (!t_walkers_hit.empty()) { KillHitWalkers(s, t_walkers_hit); t_walkers_hit.clear(); }
        FlushWalkerDeterrent(s);   // Gorgons: after the state-based actions (CR 704.3, 603.3)
    }
    ~WalkerHitScope() { Flush(); t_walkers_hit.swap(saved); t_walker_deterrent_hits.swap(saved_deterrent); }
};

static int FindPermNumber(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}

static void InitBlocks(const GameState& s, const std::vector<int>& atk_idx, BlockCtx& bc)
{
    bc.plan = ctrlblock::DeclareBlocks(s, atk_idx);
    bc.on = bc.plan.Any();
    if (!bc.on) { return; }
    for (int i : atk_idx) { bc.atk_num.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    for (std::size_t k = 0; k < bc.plan.by_atk.size(); ++k)
    {
        for (int num : bc.plan.by_atk[k])
        {
            // A blocker can be gone only on a declaration forced as already made (ctrlblock::ForceDeclaredPlan): it
            // stays declared, deals and takes no damage.
            const int bi = FindPermNumber(s, num);
            const Permanent* b = bi >= 0 ? &s.battlefield[static_cast<std::size_t>(bi)] : nullptr;
            bc.blk_num.push_back(num);
            bc.blk_atk.push_back(static_cast<int>(k));
            bc.blk_fs.push_back(b != nullptr && CreatureHasFirstStrike(*b, s) ? 1 : 0);
            bc.blk_ds.push_back(b != nullptr && CreatureHasDoubleStrike(*b, s) ? 1 : 0);
        }
    }
}

// RAMPAGE N (CR 702.23): "whenever this creature becomes blocked, it gets +N/+N until end of turn for each creature
// blocking it beyond the first". The trigger resolves in the declare-blockers step, before any combat damage, so the
// pump lands on the attacker right after the declaration (until end of turn: the temp bonus cleanup resets). Reached
// only with blocks declared (ctrl_block), so it is inert in every goldfish game. Before 2026-12-04 rampage was an
// inert keyword tag ("provably inert vs the passive opponent"), which stopped being true once the opponent could block
// with several creatures: the gang rule killed Varchild's War-Riders with 1/1 Survivor tokens it cannot kill.
static void ApplyRampage(GameState& s, const std::vector<int>& atk_idx, const BlockCtx& bc)
{
    for (std::size_t k = 0; k < bc.plan.by_atk.size() && k < atk_idx.size(); ++k)
    {
        const int extra = static_cast<int>(bc.plan.by_atk[k].size()) - 1;
        if (extra <= 0) { continue; }
        Permanent& a = s.battlefield[static_cast<std::size_t>(atk_idx[k])];
        const int r = ctrlblock::RampageOf(a);
        if (r <= 0) { continue; }
        a.temp_power_bonus += r * extra;
        a.temp_tough_bonus += r * extra;
    }
}

static void RebuildAfterBlockers(GameState& s, const std::vector<int>& nums, const std::vector<std::vector<int>>& rows,
                                 int& declared_n, BlockCtx& bc, std::vector<int>& atk_out);

// DUEL WINDOW, AFTER BLOCKERS (core/DuelResponseHooks.h, WP10a). The blocks are declared (and their triggers, rampage,
// resolved); the other side may act before combat damage (CR 509.6). Returns false (nothing changed) on every state but
// a duel side's real one. After a change: the attackers still on the battlefield are re-found by card number into
// `atk_out` (declared_n recounted), and the block context rebuilt on the live board: an attacker's row goes with it, a
// blocker that left STAYS in its attacker's row (the attacker remains blocked, CR 509.1h / 506.4: the damage code
// already re-finds blockers by number and skips the departed), and first / double strike is re-read for the blockers
// still there (CR 510.4: as the first damage step begins).
static bool AfterBlockersWindow(GameState& s, const std::vector<int>& atk_in, int& declared_n, int exalted_bonus,
                                BlockCtx& bc, std::vector<int>& atk_out)
{
    const std::vector<std::vector<int>> rows = bc.on ? bc.plan.by_atk : std::vector<std::vector<int>>(atk_in.size());
    duelhook::PrioritySite site;
    site.window = duelhook::Window::AfterBlockers;
    site.atk_idx = &atk_in;
    site.declared_n = declared_n;
    site.exalted_bonus = exalted_bonus;
    site.blocks = &rows;
    std::vector<int> nums;
    for (int i : atk_in) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    if (!duelhook::t_priority(s, site)) { return false; }
    RebuildAfterBlockers(s, nums, rows, declared_n, bc, atk_out);
    return true;
}

// THE ATTACKER'S OWN ANSWER IN THE LOOKAHEAD COMBAT (ctrlblock::AttackerBlockAnswer, Blocking.h; USER 2026-12-24): on a
// duel side's state inside TurnSolver's SimulateCombat (AttackerAnswerModelScope), after the blocks, the attacker's
// fade-exile sources exile the blockers that policy picks (one counter each, linked to the paying source, CR 602.2b /
// 607.2a). The attackers stay blocked (their rows keep the departed blockers). The real game never comes here: its
// active side answers in the searched after-blockers window (DuelRunner ActiveAfterBlockersPut). Returns true iff
// something was exiled (then `atk_out` / `bc` / `declared_n` are rebuilt as after a window).
// The policy is FIXED (exile the fewest targetable blockers that save each attacker the blocks kill, most valuable
// attacker first), not searched: it is part of the standing attack / combat exemption for the lookahead's simulated
// combat (parent ruling 2026-12-24), like the lookahead's blocks themselves. The real game's answer is searched.
// Gorgons (Sisters of Stone Death; implementer i4): the same standing model for Sisters' "{B}{G}: Exile target creature
// blocking or blocked by Sisters" (ctrlblock::SistersBlockAnswer's FIXED policy: every targetable blocker of an attacking
// Sisters, most valuable first, while the {B}{G}s stay payable). Each exile pays its mana (TapForCostShared on the
// lookahead state, the SaveFromCombatDeath regeneration precedent) and links the card to the paying Sisters
// (SistersExileLinked). The Sisters stays blocked (its row keeps the departed blockers). Search and rollout only.
static bool SistersAnswerModel(GameState& s, const std::vector<int>& atk_in, int& declared_n, BlockCtx& bc,
                               std::vector<int>& atk_out)
{
    const std::vector<ctrlblock::OwnExile> ex = ctrlblock::SistersBlockAnswer(s, atk_in, bc.plan);
    if (ex.empty()) { return false; }
    const int me = s.battlefield[static_cast<std::size_t>(atk_in[0])].controller_index;
    const std::vector<std::vector<int>> rows = bc.plan.by_atk;
    std::vector<int> nums;
    for (int i : atk_in) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;   // the lookahead's model of our answer: no play events, ever
    bool any = false;
    for (const ctrlblock::OwnExile& e : ex)
    {
        const int si = FindPermNumber(s, e.source);
        if (si < 0) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(s.battlefield[static_cast<std::size_t>(si)].card);
        if (d == nullptr || !d->params.exile_combat_partner_cost.has_value()) { continue; }
        const ManaCost cost = EffectiveActivationCost(s, me, s.battlefield[static_cast<std::size_t>(si)].card,
                                                      *d->params.exile_combat_partner_cost);
        ManaPool avail = AvailableManaPool(s);
        if (!avail.CanPay(cost) || !TapForCostShared(s, cost, false, &avail, false)) { break; }
        const int sj = FindPermNumber(s, e.source);   // re-found (a sacrificed mana source shifts the board)
        if (sj < 0) { continue; }
        const std::string name = s.battlefield[static_cast<std::size_t>(sj)].card.m_name.str();
        if (SistersExileLinked(s, me, e.source, name, e.target)) { any = true; }
    }
    g_tap_speculating = spec;
    if (!any) { return false; }
    RebuildAfterBlockers(s, nums, rows, declared_n, bc, atk_out);
    return true;
}

static bool AttackerAnswerModel(GameState& s, const std::vector<int>& atk_in, int& declared_n, BlockCtx& bc,
                                std::vector<int>& atk_out)
{
    if (!bc.on || atk_in.empty() || !s.duel_hex_search || !ctrlblock::AttackerAnswerModelled()) { return false; }
    const int me = s.battlefield[static_cast<std::size_t>(atk_in[0])].controller_index;
    // Gorgons: no fade-exile source -> Sisters' exile answer (inert without an attacking, blocked Sisters). No list holds
    // both a Parallax Wave and a Sisters, so the two answers are never combined (stated).
    if (ctrlblock::OwnFadeExileCapacity(s, me) <= 0) { return SistersAnswerModel(s, atk_in, declared_n, bc, atk_out); }
    const ctrlblock::BlockAnswer ans = ctrlblock::AttackerBlockAnswer(s, atk_in, bc.plan);
    if (ans.exiles.empty()) { return SistersAnswerModel(s, atk_in, declared_n, bc, atk_out); }
    const std::vector<std::vector<int>> rows = bc.plan.by_atk;
    std::vector<int> nums;
    for (int i : atk_in) { nums.push_back(s.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const bool spec = g_tap_speculating;
    g_tap_speculating = true;   // the lookahead's model of our answer: no play events, ever
    auto apply = [&](GameState& g)
    {
        bool did = false;
        for (const ctrlblock::OwnExile& e : ans.exiles)
        {
            const int si = FindPermNumber(g, e.source);
            if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].fade_counters < 1) { continue; }
            Permanent& w = g.battlefield[static_cast<std::size_t>(si)];
            --w.fade_counters;   // the cost (CR 602.2b)
            const std::string name = w.card.m_name.str();
            if (FadeExilePermanent(g, me, e.source, name, e.target, /*linked=*/true)) { did = true; }
        }
        return did;
    };
    // EE fix F4 (Blocking.h "THE LOOP AS THE ATTACKER'S ANSWER"): the single exiles would leave a legal Wave +
    // Opalescence loop illegal -> the loop is the answer (every targetable opposing creature exiled for good, the Wave
    // back with fresh counters), unless it would blink an unblocked attacker. Same choice in the rollout and the
    // executor's searched lines (both run SimulateCombat under AttackerAnswerModelScope).
    if (me == s.active_player_index && ctrlblock::AnswerLoopOn() && ctrlblock::OwnWaveLoopLegal(s, me)
        && !ctrlblock::LoopWouldBlinkUnblockedAttacker(s, atk_in, rows))
    {
        GameState probe = s;
        (void)apply(probe);
        if (!ctrlblock::OwnWaveLoopLegal(probe, me) && PerformWaveOpalSweep(s, "after blockers (the attacker's loop)") > 0)
        {
            g_tap_speculating = spec;
            RebuildAfterBlockers(s, nums, rows, declared_n, bc, atk_out);
            return true;
        }
    }
    const bool any = apply(s);
    g_tap_speculating = spec;
    if (!any) { return false; }
    RebuildAfterBlockers(s, nums, rows, declared_n, bc, atk_out);
    return true;
}

// After a window or answer changed the board: the attackers still there re-found by card number (`atk_out`, declared_n
// recounted) and the block context rebuilt on the live board (see AfterBlockersWindow).
static void RebuildAfterBlockers(GameState& s, const std::vector<int>& nums, const std::vector<std::vector<int>>& rows,
                                 int& declared_n, BlockCtx& bc, std::vector<int>& atk_out)
{
    duelhook::RefindAttackers(s, nums, declared_n, atk_out, declared_n);
    if (!bc.on) { return; }
    BlockCtx nb;
    for (std::size_t k = 0; k < nums.size(); ++k)
    {
        bool still = false;   // still attacking (RefindAttackers' predicate); else its row goes (its blockers stay blocking)
        for (int i : atk_out) { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == nums[k]) { still = true; break; } }
        if (!still) { continue; }
        nb.plan.by_atk.push_back(rows[k]);
        nb.atk_num.push_back(nums[k]);
        const int kk = static_cast<int>(nb.plan.by_atk.size()) - 1;
        for (int num : rows[k])
        {
            const int bi = FindPermNumber(s, num);
            nb.blk_num.push_back(num);
            nb.blk_atk.push_back(kk);
            const Permanent* b = bi >= 0 ? &s.battlefield[static_cast<std::size_t>(bi)] : nullptr;
            nb.blk_fs.push_back(b != nullptr && CreatureHasFirstStrike(*b, s) ? 1 : 0);
            nb.blk_ds.push_back(b != nullptr && CreatureHasDoubleStrike(*b, s) ? 1 : 0);
        }
    }
    nb.on = nb.plan.Any();
    bc = std::move(nb);
}

// Attacker k (battlefield index idx) deals `power` this step: returns its damage to the player and queues its
// damage to its blockers; `dealt_total` = everything it dealt (lifelink).
static int SplitAttackerDamage(const GameState& s, BlockCtx& bc, std::size_t k, int idx, int power, int& dealt_total)
{
    const Permanent& a = s.battlefield[static_cast<std::size_t>(idx)];
    std::vector<int> live;
    // P9: a blocker removed from combat by a regeneration (CR 701.15b) is dealt nothing more; the attacker stays blocked
    // (CR 506.4) -- `blocked` below still reads the declaration.
    for (int num : bc.plan.by_atk[k])
    { if (FindPermNumber(s, num) >= 0 && !RegenLeftCombat(num)) { live.push_back(num); } }
    const ctrlblock::Split sp = ctrlblock::AssignAttackerDamage(s, a, power, !bc.plan.by_atk[k].empty(), live);
    const bool dt = !sp.to_blockers.empty() && ctrlblock::KillsByDamage(s, a);   // deathtouch, Stinkweed Imp, Coatl
    int prevented = 0;
    for (const auto& [num, amt] : sp.to_blockers)
    {
        // PROTECTION (CR 702.16e): a blocker protected from the attacker's colours is dealt none of it (the assignment
        // above still gave it lethal first, CR 702.19b), so it counts toward neither the hit nor lifelink.
        const int bi = FindPermNumber(s, num);
        if (bi >= 0 && ProtectedFromSource(s.battlefield[static_cast<std::size_t>(bi)], a.card.m_color_mask, /*is_spell=*/false))
        { prevented += amt; continue; }
        bc.hits.push_back(ctrlblock::CreatureHit{ a.card, a.controller_index, num, amt, dt });
    }
    dealt_total = sp.Total() - prevented;
    return sp.to_player;
}

// The blockers' damage of this step (two_step: the first step takes the first / double strikers, the regular step
// the others and the double strikers), each to its attacker if both are still on the battlefield; then the whole
// step's creature damage, the deaths, and the blockers' lifelink (the defender gains, CR 702.15b).
static void FinishBlockStep(GameState& s, BlockCtx& bc, bool two_step, bool first_step)
{
    std::vector<int> lifelink;
    if (!CombatDamagePreventedNow(s))   // Kami of False Hope prevents the blockers' damage too (E17: unless unpreventable)
    {
        for (std::size_t j = 0; j < bc.blk_num.size(); ++j)
        {
            if (two_step)
            {
                const bool in_step = first_step ? (bc.blk_fs[j] || bc.blk_ds[j]) : (!bc.blk_fs[j] || bc.blk_ds[j]);
                if (!in_step) { continue; }
            }
            const int bi = FindPermNumber(s, bc.blk_num[j]);
            const int target = bc.atk_num[static_cast<std::size_t>(bc.blk_atk[j])];
            if (bi < 0 || FindPermNumber(s, target) < 0) { continue; }
            // P9: a blocker or its attacker removed from combat by a regeneration (CR 701.15b): no damage between them.
            if (RegenLeftCombat(bc.blk_num[j]) || RegenLeftCombat(target)) { continue; }
            const Permanent& b = s.battlefield[static_cast<std::size_t>(bi)];
            const int pw = std::max(0, CombatPowerOf(b, s));
            if (pw <= 0) { continue; }
            // Iroas, God of Victory: "Prevent all damage that would be dealt to attacking creatures you control" (the
            // keyword audit, 2026-12-04: iroas_combat_guard had no reader). Prevented: no damage, no deathtouch, no
            // lifelink for the blocker.
            if (ctrlblock::CombatDamageToItPrevented(s, s.battlefield[static_cast<std::size_t>(FindPermNumber(s, target))]))
            { continue; }
            bc.hits.push_back(ctrlblock::CreatureHit{ b.card, b.controller_index, target, pw,
                                                      ctrlblock::KillsByDamage(s, b) });
            if (CreatureHasLifelink(b, s)) { lifelink.push_back(pw); }
        }
    }
    ctrlblock::ApplyCombatCreatureDamage(s, bc.hits);
    bc.hits.clear();
    for (int amt : lifelink) { OpponentGainsLife(s, s.active_player_index, amt, "lifelink"); }
}

// Drop the connectors a block step's deaths removed (re-found to -1), keeping the aligned lists aligned. Their
// combat-damage-to-a-player triggers are dropped with them (a disclosed simplification: the rules would still
// trigger them from last-known information).
static void DropGoneConnectors(std::vector<int>& idx, std::vector<int>& pw, std::vector<int>& id,
                               std::vector<int>& ev, std::vector<int>& num)
{
    std::size_t w = 0;
    const bool aligned_ev = ev.size() == idx.size();
    for (std::size_t r = 0; r < idx.size(); ++r)
    {
        if (idx[r] < 0) { continue; }
        idx[w] = idx[r];
        if (r < pw.size()) { pw[w] = pw[r]; }
        if (r < id.size()) { id[w] = id[r]; }
        if (aligned_ev) { ev[w] = ev[r]; num[w] = num[r]; }
        ++w;
    }
    idx.resize(w);
    if (pw.size() > w) { pw.resize(w); }
    if (id.size() > w) { id.resize(w); }
    if (aligned_ev) { ev.resize(w); num.resize(w); }
}

// ---- CR 510.4: the TWO combat damage steps -----------------------------------------------------------
//
// "If at least one attacking or blocking creature has first strike or double strike as the combat
// damage step begins, the only creatures that assign combat damage in that step are those with first
// strike or double strike. After that step, instead of proceeding to the end of combat step, the phase
// gets a second combat damage step. The only creatures that assign combat damage in that step are the
// remaining attackers and blockers that had neither first strike nor double strike as the first combat
// damage step began, as well as the remaining attackers and blockers that currently have double strike."
//
// Until 2026-10-18 the engine collapsed this into ONE step (double strike as power x2, first strike with
// no reader). Against a passive, never-blocking opponent the collapse is exact EXCEPT for whatever happens
// between the steps -- and that is not empty: Drana, Liberator of Malakir's counters land on every
// attacker after the first-strike step (the Vampires card this was built for); a first-striker's lifelink
// gain resolves Archangel of Thune / Ajani's Pridemate / Voice of the Blessed counters and can cross a
// life-threshold anthem (Righteous Valkyrie, Serra Ascendant) before the regular step (Lyra Dawnbringer,
// Ocelot Pride); a first-step combat-damage trigger (Neheb's discard) resolves before it. So the split is
// applied wherever it is VALID -- every combat with a first/double striker, in every deck -- not gated to
// one card (CLAUDE.md: scope a change by where it is valid). A combat with no first/double striker takes
// the original single-step loop below, untouched.
//
// SHAPE, step by step (each step is one simultaneous damage event, CR 510.2):
//   * membership is snapshotted ONCE, before the first step (CR 510.4 / 702.7c: a creature that gains or
//     loses first strike between the steps does not change step; no between-step effect in this engine
//     grants double strike, so "currently has double strike" equals the snapshot);
//   * each step recomputes every member's power with the SAME assembly as the single-step loop
//     (multiplier 1 -- a double striker simply appears in both steps), so counters / anthems that landed
//     between the steps are read;
//   * per step: life loss, the lost-life flag, Maelstrom's free-cast bank (one trigger per connecting
//     step), lifelink (ONE GainLife event per lifelinking member per step, applied after the step's
//     damage -- CR 510.2 / 702.15b / 119.10), then the step's combat-damage triggers in the single-step
//     order (Drana's counters, Goblin Lackey, Shroofus, Neheb), each over the step's own connectors;
//   * the ATTACK-trigger hooks the single-step path fires after damage (Leeching Sliver's life loss,
//     Utvara's tokens) fire once, after the regular step's lifelink -- the same relative order as before.
// Umezawa's Jitte keeps its closed form (JitteDamageMath, which already prices the DS mid-step spend):
// applied ONCE, in the bearer's first step, with the original ds flag, and the bearer deals nothing more
// in the regular step -- a disclosed approximation that only differs from the faithful split if a
// between-step effect pumps a double-striking Jitte bearer (no deck holds Jitte with any such effect).
// SBA between the steps: nothing blocks, so nothing dies; an opponent at <= 0 after the first step has
// lost either way, and dealing the regular step changes no outcome (the win turn is the same).
// The play-viewer description keeps ONE "<name> (<damage>)" per attacker, its total over both steps, in
// attack order: test/viewer_protocol_check.py parses that line into the reference-replay attacker pin.
// In a duel Jorn already untapped these attackers when its trigger resolved. The legacy
// damage core applies the declaration tap late, so preserve an attacker that has remained
// untapped through the last response. A later tap action is deliberately not undone.
// W3-OFF: MAZE OF ITH's "Untap target attacking creature" is the same shape: it resolves in a duel window (after
// attackers / after blockers) that may come BEFORE this late declaration tap, so an attacker Maze untapped
// (Permanent::maze_shield_eot, set only by ResolveMazeOfIth) and still untapped stays untapped -- it may block on the
// other side's turn. A later tap is not undone (p.tapped). Simplification, stated: a second combat this turn would also
// leave it untapped (Maze + an extra combat: no deck holds both). The flag is never set outside a duel window.
static bool JornKeepsUntapped(const Permanent& p, const std::vector<int>* nums)
{
    if (p.maze_shield_eot && !p.tapped) { return true; }
    return nums != nullptr && !p.tapped
        && std::find(nums->begin(), nums->end(), p.card.m_number) != nums->end();
}

// W1-2 MASTER OF CRUELTIES -- "Whenever this creature attacks a player and isn't blocked, that player's life total
// becomes N. This creature assigns no combat damage this combat." (CardParams::unblocked_attack_sets_life.) Resolved once
// the blocks are declared (the declare-blockers step: every goldfish combat has none, so it is always unblocked there),
// before any damage step: the defending player's life (the team pool in 2HG) becomes N if above it -- life LOSS, not
// damage (no lifelink, no Spitfire pump, no Curiosity draw) -- and the creature leaves the damage list (it is tapped
// here as declared, CR 508.1f, unless vigilant). An attacker sent at a planeswalker (dmgrx::AttackPwTarget) does not
// trigger. Returns true and fills `out` (atk minus the triggered creatures; `bc`'s rows and `declared_n` re-aligned)
// when one fired; otherwise false and nothing changes. Shared by the executor and the rollout (one combat module).
static bool ResolveUnblockedSetLife(GameState& state, const std::vector<int>& atk, BlockCtx& bc, int& declared_n,
                                    std::vector<int>& out)
{
    const int opp_idx = 1 - state.active_player_index;
    std::vector<std::size_t> fired;
    for (std::size_t k = 0; k < atk.size(); ++k)
    {
        if (atk[k] < 0) { continue; }
        Permanent& p = state.battlefield[static_cast<std::size_t>(atk[k])];
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || d->params.unblocked_attack_sets_life <= 0) { continue; }
        const bool blocked = bc.on && k < bc.plan.by_atk.size() && !bc.plan.by_atk[k].empty();
        if (blocked || dmgrx::AttackPwTarget(state, p.card.m_number) != 0) { continue; }
        fired.push_back(k);
        if (!CreatureHasVigilance(p, state, nullptr)) { p.tapped = true; }
        const int n = d->params.unblocked_attack_sets_life;
        Player& def = state.players[static_cast<std::size_t>(opp_idx)];
        if (def.life > n)
        {
            const int lost = def.life - n;
            def.life = n;
            state.opponent_lost_life_this_turn = true;
            if (g_play_event_sink && !g_tap_speculating)
            {
                EmitPlayEvent(state.turn_number, "lifeloss", p.card.m_name.str() + " is unblocked: the opponent's life becomes "
                              + std::to_string(n) + " (loses " + std::to_string(lost) + ")");
            }
        }
    }
    if (fired.empty()) { return false; }
    out.clear();
    for (std::size_t k = 0; k < atk.size(); ++k)
    {
        if (std::find(fired.begin(), fired.end(), k) != fired.end()) { continue; }
        out.push_back(atk[k]);
    }
    if (declared_n >= 0)   // < 0 = every attacker was declared (DeclaredSpan)
    {
        int removed_declared = 0;
        for (std::size_t k : fired) { if (static_cast<int>(k) < declared_n) { ++removed_declared; } }
        declared_n -= removed_declared;
    }
    if (bc.on)
    {
        // The fired attackers are unblocked: their rows are empty, so no blocker points at them; re-index the others.
        for (std::size_t j = 0; j < bc.blk_atk.size(); ++j)
        {
            int shift = 0;
            for (std::size_t k : fired) { if (static_cast<int>(k) < bc.blk_atk[j]) { ++shift; } }
            bc.blk_atk[j] -= shift;
        }
        for (std::size_t r = fired.size(); r-- > 0; )
        {
            const std::size_t k = fired[r];
            if (k < bc.plan.by_atk.size()) { bc.plan.by_atk.erase(bc.plan.by_atk.begin() + static_cast<std::ptrdiff_t>(k)); }
            if (k < bc.atk_num.size()) { bc.atk_num.erase(bc.atk_num.begin() + static_cast<std::ptrdiff_t>(k)); }
        }
    }
    return true;
}

static CombatDamageResult ResolveCombatDamageTwoStep(GameState& state, const std::vector<int>& atk_idx,
                                                     int exalted_bonus, bool collect_descs, int declared_n,
                                                     const BoardSources& bs_in,
                                                     const std::vector<char>& fs_of,
                                                     const std::vector<char>& ds_of,
                                                     BlockCtx* bc,
                                                     const std::vector<int>* jorn_untapped)
{
    CombatDamageResult out;
    const int active  = state.active_player_index;
    const int opp_idx = 1 - active;
    const std::size_t n = atk_idx.size();
    std::vector<int>  dealt(n, 0);
    std::vector<char> jitte_done(n, 0);
    // MTG_COMBAT_STABLE_SOURCES: the attackers' positions are re-found by identity for the regular step (`atk`, a
    // copy of atk_idx), since a first-step combat-damage hook can remove a permanent (a Lackey put's enter cascade);
    // their names are kept for the viewer line, which reads an attacker that may since have left. Forced on for a
    // combat with blocks, whose deaths remove permanents between the steps.
    // A walker can die after first-strike damage, before the regular step. Its removal shifts battlefield indices,
    // so capture attacker identities even when no block or priority hook requested stable sources.
    bool stable = CombatStableSourcesOn() || bc != nullptr
               || dmgrx::HasAttackPwCodes(state.scripted_combat_reflect);
    // Capture identities for a possible new priority action, but preserve the old no-op path. If the
    // action changes the board, the regular step switches to identity-based re-finding below.
    const bool track_for_priority = stable || duelhook::t_priority != nullptr;
    std::vector<int> atk(atk_idx);
    std::vector<int> atk_id;
    std::vector<InternedName> atk_name;
    std::vector<int> bf_ids_at_gather;   // the battlefield's identity sequence when the board sources were gathered
    if (track_for_priority)
    {
        atk_id.reserve(n);
        for (int i : atk_idx) { atk_id.push_back(state.battlefield[static_cast<std::size_t>(i)].card.m_number); }
        if (collect_descs)
        {
            atk_name.reserve(n);
            for (int i : atk_idx) { atk_name.push_back(state.battlefield[static_cast<std::size_t>(i)].card.m_name); }
        }
        bf_ids_at_gather.reserve(state.battlefield.size());
        for (const Permanent& q : state.battlefield) { bf_ids_at_gather.push_back(q.card.m_number); }
    }

    // Attackers are TAPPED as they are declared (CR 508.1f), i.e. before ANY damage step -- so
    // vigilance is read on the pre-damage board. Reading it lazily at a creature's first damage step
    // would let a regular-step attacker dodge the tap by GAINING vigilance between the steps (Voice of
    // the Blessed reaching four counters off a first striker's lifelink). The single-step loop taps as
    // it goes, which is equivalent there: nothing between its iterations can grant vigilance, and no
    // power read looks at `tapped`.
    bool merfolk_tapped = false;
    for (std::size_t k = 0; k < n; ++k)
    {
        Permanent& p = state.battlefield[atk_idx[k]];
        if (!CreatureHasVigilance(p, state, &bs_in.vigilance))
        {
            const bool keep_untapped = JornKeepsUntapped(p, jorn_untapped);
            merfolk_tapped |= PilgrimageTapSource(p, active);
            p.tapped = !keep_untapped;
        }
    }
    if (merfolk_tapped) { ResolveDeeprootPilgrimageTap(state, active); }

    // The board-source lists are battlefield INDICES gathered before the first step. A first-step
    // combat-damage hook can APPEND a permanent (a Lackey put, a Shroofus token) -- which may itself be
    // a lord or an attachment the regular step must read -- so the lists are re-gathered for the second
    // step whenever the battlefield grew. Appends never shift existing indices; a REMOVAL does (a put's
    // enter cascade killing an earlier opposing creature), and a put plus a removal leaves the size unchanged,
    // so under MTG_COMBAT_STABLE_SOURCES the lists are also re-gathered when the identity sequence moved, and the
    // attackers are re-found (`atk`, below the first step).
    BoardSources bs_re;
    const BoardSources* bsp = &bs_in;
    std::size_t bf_at_gather = state.battlefield.size();
    auto bf_shifted = [&]() -> bool
    {
        if (!stable) { return false; }
        const std::size_t m = std::min(bf_ids_at_gather.size(), state.battlefield.size());
        for (std::size_t i = 0; i < m; ++i)
        { if (state.battlefield[i].card.m_number != bf_ids_at_gather[i]) { return true; } }
        return state.battlefield.size() < bf_ids_at_gather.size();
    };

    auto deal_step = [&](bool first_step)
    {
        if (!first_step && (state.battlefield.size() != bf_at_gather || bf_shifted()))
        {
            bs_re = GatherBoardSources(state.battlefield, active);
            bsp = &bs_re;
            bf_at_gather = state.battlefield.size();
        }
        const BoardSources& bs = *bsp;
        std::vector<int> step_idx;    // this step's connectors, in attack order
        std::vector<int> step_pw;     // ... and what each dealt (Shroofus: "that many")
        std::vector<int> step_lifelink;
        std::vector<int> step_events; // Curiosity / Tandem Lookout: ONE event per connector per step,
        std::vector<int> step_num;    // ... keyed by m_number (filled only under deck_has_draw_ping)
        std::vector<int> step_id;     // MTG_COMBAT_STABLE_SOURCES: each connector's card number (re-found after Lackey)
        std::vector<int> prophets;
        std::vector<int> rfx_num, rfx_pw;   // reflect_armed only: Guilty Conscience hosts (dmgrx::CombatDamageDealt)
        for (std::size_t k = 0; k < n; ++k)
        {
            const bool in_step = first_step ? (fs_of[k] || ds_of[k]) : (!fs_of[k] || ds_of[k]);
            if (!in_step) { continue; }
            const int idx = atk[k];
            if (idx < 0) { continue; }   // left the battlefield after the first step: deals no damage (CR 510.4)
            Permanent& p = state.battlefield[idx];
            const bool animated = p.is_animated;
            // The SAME power assembly as the single-step loop (keep the two in lockstep), multiplier 1.
            auto [lord_pb, lord_tb] = ComputeLordBonus(p.card, state, active, p.AnimatedAllTypes(), &p,
                                                       &bs.lords, &bs.anthems, bs.own_creatures);
            (void)lord_tb;
            int base_pw = p.EffectivePower() + lord_pb + exalted_bonus;
            const CardDefinition* adef = CardDatabase::Instance().LookupCached(p.card);
            if (adef)
            {
                if (animated) { base_pw += adef->params.animate_power; }
                base_pw += DynamicBasePower(*adef, state, active);
            }
            base_pw += AuraBonusFor(p, state, &bs.attached).first;
            base_pw += EquipBonusFor(p, state, &bs.attached).first;
            int power = base_pw;
            // Kami of False Hope: all combat damage this turn is prevented -- nothing is dealt, so
            // Jitte neither spends nor earns, and the power>0 consequences below (life loss, lifelink,
            // combat-damage triggers) do not happen. Attacking (and its tap) still did.
            // P9: an attacker a regeneration removed from combat (CR 701.15b; e.g. in the first damage step) deals
            // nothing in this step, exactly as if its damage were prevented. W3-OFF: Maze of Ith prevents this one
            // creature's combat damage (MazeShielded: not when damage can't be prevented this turn).
            const bool prevented = CombatDamagePreventedNow(state) || RegenLeftCombat(p.card.m_number)   // E17 / P9
                                || MazeShielded(state, p);   // W3-OFF
            const int jitte_bf = prevented ? -1 : FindAttachedChargeEquip(state, p, &bs.attached);
            if (prevented) { power = 0; }
            if (jitte_bf >= 0)
            {
                if (jitte_done[k]) { power = 0; }   // the closed form already dealt both halves
                else
                {
                    Permanent& je = state.battlefield[jitte_bf];
                    const CardDefinition* jd = CardDatabase::Instance().LookupCached(je.card);
                    int req = ResolveProvider(state).JitteSpendCount(state, je.charge_counters);
                    if (g_play_jitte_chooser)
                    {
                        int r = (*g_play_jitte_chooser)(state, active, atk, je.charge_counters);
                        if (r >= 0) { req = r; }
                    }
                    else if (HumanPlayActive()) { req = 0; }
                    if (ActivationBlockedPerm(state, je)) { req = 0; }   // P16: a prohibition stops the counter spend
                    const auto [jdmg, jafter] = JitteDamageMath(
                        base_pw, ds_of[k] != 0, je.charge_counters, jd->params.charge_pump_power, req);
                    power              = jdmg;
                    je.charge_counters = jafter;
                    jitte_done[k]      = 1;
                }
            }
            // Blocks (control-mode replays): `power` is what the attacker deals; only `to_player` reaches the player.
            int dealt_total = power;
            const int to_player = bc != nullptr ? SplitAttackerDamage(state, *bc, k, idx, power, dealt_total) : power;
            if (bc != nullptr && to_player <= 0 && dealt_total > 0 && CreatureHasLifelink(p, state, &bs.lifelink))
            { step_lifelink.push_back(dealt_total); }
            power = to_player;
            if (power > 0 && RouteAttackerToWalker(state, p.card.m_number, opp_idx, power))   // R2-33: at a walker
            {
                if (CreatureHasLifelink(p, state, &bs.lifelink)) { step_lifelink.push_back(dealt_total); }
                power = 0;
            }
            lifefloor::LoseLifeToDamage(state, opp_idx, power);   // set8 floor: Elderscale's damage floor (core/LifeFloor.h)
            out.total_damage += power;
            dealt[k] += power;
            if (power > 0)
            {
                state.opponent_lost_life_this_turn = true; state.MarkPlayerDealtDamage(opp_idx, power, /*combat=*/true);
                ApplyToxicPoison(state, opp_idx, adef);   // toxic: part of THIS damage event (CR 120.3g), both shapes
                step_idx.push_back(idx);
                step_pw.push_back(power);
                if (state.reflect_armed) { rfx_num.push_back(p.card.m_number); rfx_pw.push_back(power); }
                if (stable) { step_id.push_back(p.card.m_number); }
                if (state.deck_has_draw_ping)
                {
                    step_events.push_back(1);
                    step_num.push_back(p.card.m_number);
                }
                // Maelstrom Archangel: one free cast banked per connecting STEP (one trigger per
                // combat-damage event).
                if (adef && adef->params.combat_damage_free_cast) { ++state.free_casts_available; }
                if (adef && adef->params.combat_damage_sac_merfolk_extra_turn)
                { prophets.push_back(p.card.m_number); }
                if (CreatureHasLifelink(p, state, &bs.lifelink)) { step_lifelink.push_back(dealt_total); }
            }
        }
        // Lifelink: one life-gain EVENT per lifelinking member of THIS step (CR 510.2, 702.15b,
        // 119.10). After a first step, its watchers (Thune / Pridemate counters, a threshold anthem)
        // are what the regular step reads.
        for (int amt : step_lifelink) { GainLife(state, active, amt); }
        if (!first_step)
        {
            // The attack-trigger hooks the single-step path fires after its damage loop -- once, after
            // the last damage, in the same order relative to lifelink and the combat-damage hooks.
            std::vector<const Permanent*> attackers;   // the hooks' SOURCES: the declared prefix (CR 508.4)
            attackers.reserve(n);
            const int nd = DeclaredSpan(atk, declared_n);
            for (int k = 0; k < nd; ++k)
            { const int idx = atk[static_cast<std::size_t>(k)]; if (idx >= 0) { attackers.push_back(&state.battlefield[idx]); } }
            out.trigger_life_loss = CountAttackTriggerLifeLoss(state.battlefield, active, attackers);
            if (out.trigger_life_loss > 0)
            {
                LoseLife(state, opp_idx, out.trigger_life_loss);
                out.total_damage += out.trigger_life_loss;
                state.opponent_lost_life_this_turn = true;
            }
        }
        // Blocks: this step's creature damage and its deaths, before the step's triggers (see BlockCtx).
        if (bc != nullptr)
        {
            FinishBlockStep(state, *bc, /*two_step=*/true, first_step);
            RefindCombatSources(state, active, step_idx, step_id);
            DropGoneConnectors(step_idx, step_pw, step_id, step_events, step_num);
            RefindCombatSources(state, active, atk, atk_id);
        }
        // This step's combat-damage triggers (CR 603.2), in the single-step path's order. Drana first:
        // her counters commute with every hook below (none of them reads power), and they must be on
        // the attackers before the regular step.
        FireCombatDamageTeamCounters(state, active, atk, step_idx);
        FireCombatDamageCheatIntoPlay(state, active, step_idx);
        if (stable) { RefindCombatSources(state, active, step_idx, step_id); }   // the put's cascade can remove
        FireCombatDamageTokens(state, active, step_idx, step_pw);
        // Garruk's Harbinger's dig (deck-gated inert): this step's own connectors and the damage each dealt.
        FireCombatDamageDig(state, active, step_idx, step_pw);
        // Bloated Contaminator's proliferate (deck-gated inert): LAST of this step's counter-putting triggers.
        FireCombatDamageProliferate(state, active, step_idx);
        // P1b: Trygon Predator / Deus of Calamity / Sword of Sinew and Steel (the searched combat-time destroy pin). A
        // destroy can remove a permanent, so the connectors are re-found after it.
        FireCombatDamageDestroy(state, active, step_idx, step_pw);
        if (stable) { RefindCombatSources(state, active, step_idx, step_id); }
        FireNehebCombatDamageDiscards(state, active, step_idx);
        if (stable) { RefindCombatSources(state, active, step_idx, step_id); }   // a madness cast can remove
        FireCombatDamageOppDiscardRandom(state, opp_idx, step_idx);   // Hypnotic Specter (this step's connectors)
        if (stable) { RefindCombatSources(state, active, step_idx, step_id); }   // a discard watcher can remove
        // A double striker connects in BOTH steps, so it draws once per step -- the two events the
        // single-step loop used to count as `ds ? 2 : 1` -- and a first step's draws (and the pings
        // they start) resolve before the regular step.
        FireCombatDamageDrawGrants(state, step_idx, step_num, step_events);
        FireCombatDamageLoseGame(state, step_idx);       // Gorgons: Vraska's Assassin tokens
        FireCombatDamageHandMvAltWin(state, step_idx);   // W1-4 Atemsis (last; see the helper)
        // State-based actions end a lethal combat before its damage triggers resolve. In
        // human play, asking for Prophets' sacrifice after the opponent is dead also
        // exposes a decision that cannot affect the game.
        if (state.players[opp_idx].life > 0 && state.players[active].life > 0)
        { ResolveProphetsCombatDamage(state, active, prophets); }
        // Guilty Conscience on a connector (armed decks only; last, so no hook above reads a position its
        // trigger's deaths could shift -- the inter-step re-find below re-reads `atk` by identity).
        if (state.reflect_armed) { dmgrx::CombatDamageDealt(state, rfx_num, rfx_pw); }
    };
    deal_step(/*first_step=*/true);
    // State-based actions happen before either player gets priority between the damage steps (CR 704.3, 510.4).
    // Keeping a walker at zero loyalty through that window would offer illegal responses and let the regular step
    // read a permanent that has already left. The outer scope flushes any walker hit in the regular step.
    if (!t_walkers_hit.empty()) { KillHitWalkers(state, t_walkers_hit); t_walkers_hit.clear(); }
    // Gorgons (Vraska +1): a first striker that damaged a deterrent walker is destroyed before the regular step (its
    // trigger resolves in the priority window between the steps); `atk` is re-found by identity below (stable is forced
    // on whenever an attacker is assigned to a walker).
    FlushWalkerDeterrent(state);
    // S1: after first-strike damage and its inline triggers, both sides receive priority before
    // the regular damage step. The new point has an empty menu until the priority exchange lands.
    if (duelhook::t_priority != nullptr)
    {
        duelhook::PrioritySite site;
        site.kind = duelhook::PrioritySite::Kind::CombatDamage;
        site.first_strike_step = true;
        const bool changed = duelhook::t_priority(state, site);
        out.priority_changed |= changed;
        if (changed) { stable = true; }
        if (duelhook::TurnOver()) { return out; }
    }
    if (stable) { RefindCombatSources(state, active, atk, atk_id); }   // the first step's hooks can remove
    deal_step(/*first_step=*/false);
    if (duelhook::t_priority != nullptr)
    {
        duelhook::PrioritySite site;
        site.kind = duelhook::PrioritySite::Kind::CombatDamage;
        out.priority_changed |= duelhook::t_priority(state, site);
    }

    if (collect_descs)
    {
        for (std::size_t k = 0; k < n; ++k)
        {
            if (dealt[k] <= 0) { continue; }
            const InternedName nm = stable ? atk_name[k] : state.battlefield[atk_idx[k]].card.m_name;
            out.attacker_descs.push_back(nm.str() + " (" + std::to_string(dealt[k]) + ")");
        }
    }
    return out;
}

CombatDamageResult ResolveCombatDamage(GameState& state, const std::vector<int>& atk_idx_in,
                                       int exalted_bonus, bool collect_descs, int declared_n,
                                       const std::vector<int>* jorn_untapped)
{
    // MTG_LACKEY_PIN_FOLD: Goblin Lackey's put pin is THIS combat's -- spent once combat damage is over, whether or
    // not a put fired (no Lackey connected, nothing matching in hand), on every return path including the
    // two-step one. A pinned variant whose put never fired then leaves combat in its base plan's state, which is
    // what MTG_COMBAT_PIN_FOLD compares. =0: it rides on to the turn start, as before.
    struct SpendLackeyPin
    {
        GameState& s;
        ~SpendLackeyPin() { if (LackeyPinFoldOn()) { s.scripted_cheat_choice = -1; } }
    } spend_lackey_pin{ state };
    // The searched combat-time dig pin (Garruk's Harbinger, GameState::scripted_combat_dig) is THIS combat's too:
    // spent once combat damage is over on every return path, whether or not a dig fired, so a pinned variant whose
    // Harbinger never connected leaves combat in its base plan's state (the MTG_COMBAT_PIN_FOLD comparison).
    struct SpendCombatDigPin
    {
        GameState& s;
        // ...and the DESTROY half of the trigger-pin extension (P1b destroy ordinals 1..4): this combat's as well.
        // The Monument half (P18, read at the cleanup discard) is kept.
        ~SpendCombatDigPin() { s.scripted_combat_dig = -1; s.scripted_trigger_ext = DestroyExtClear(s.scripted_trigger_ext); }
    } spend_combat_dig_pin{ state };
    WalkerHitScope walker_hits(state);   // R2-33: the walkers this combat damaged die (704.5i) before it returns
    // P9: the creatures a regeneration removes from THIS combat (CR 701.15b), from the after-blockers window to the last
    // damage step. A nested combat (a block probe, a window's forecast) installs its own. Empty in every game that
    // never regenerates, so nothing below changes.
    RegenCombatScope regen_combat;
    CombatDamageResult out;
    const int active  = state.active_player_index;
    const int opp_idx = 1 - active;

    std::vector<const Permanent*> attackers;
    attackers.reserve(atk_idx_in.size());
    std::vector<int> damaging_idx;   // attackers that dealt >0 damage (Goblin Lackey cheat)
    // ...and HOW MUCH each of them dealt, aligned index-for-index with damaging_idx. Shroofus
    // Sproutsire's trigger creates "that many" tokens, so the amount is the payload, not just the
    // fact of connecting -- and it must be the post-lord / post-anthem / post-Jitte `power` below,
    // which is what actually left the opponent's life total.
    std::vector<int> damaging_pw;
    // ...and how many combat-damage EVENTS each dealt (always 1 here: a double striker, two damage
    // steps under CR 510.4, takes the two-step path, which fires the grants per step), for the
    // Curiosity / Tandem Lookout damage->draw grants. Filled only for a deck that
    // runs the Niv loop (GameState::deck_has_draw_ping), so every other deck allocates nothing.
    std::vector<int> damaging_events;
    std::vector<int> damaging_num;   // ...keyed by per-copy m_number, re-found at the hook (see there)
    std::vector<int> prophets;
    std::vector<int> rfx_num, rfx_pw;   // reflect_armed only: Guilty Conscience hosts (dmgrx::CombatDamageDealt)
    // BLOCKING (control-mode replays only, GameState::ctrl_block; see BlockCtx): the defender's declaration. With no
    // block (every goldfish game: ctrl_block is 0) `bc.on` is false and nothing below changes.
    BlockCtx bc;
    if (state.ctrl_block != 0)
    {
        InitBlocks(state, atk_idx_in, bc);
        if (bc.on && !ctrlblock::ForcedPlanDeclared()) { ApplyRampage(state, atk_idx_in, bc); }
    }
    // DUEL WINDOW, AFTER BLOCKERS (AfterBlockersWindow; one thread-local compare everywhere else): the rest of the
    // combat reads the attackers it re-found when the other side's action changed the board.
    std::vector<int> atk_after;
    if (duelcensus::On() && !atk_idx_in.empty()) { duelcensus::Note(state, duelcensus::Ev::Blockers); }   // WP-S0 census
    // DUEL, the lookahead's model of the ATTACKER's own answer to the blocks (it has priority first, CR 509.6 / 117.3b):
    // inert outside TurnSolver's SimulateCombat on a duel side's state (AttackerAnswerModel).
    std::vector<int> atk_answered;
    const bool answered = bc.on && AttackerAnswerModel(state, atk_idx_in, declared_n, bc, atk_answered);
    const std::vector<int>& atk_pre = answered ? atk_answered : atk_idx_in;
    const bool atk_refound = duelhook::t_priority != nullptr && !atk_pre.empty()
                          && AfterBlockersWindow(state, atk_pre, declared_n, exalted_bonus, bc, atk_after);
    // ...and a response that ended the game (CR 704.5a: duelhook::TurnOver) leaves no combat damage to deal.
    if (atk_refound && duelhook::TurnOver()) { return out; }
    const std::vector<int>& atk_idx_b = atk_refound ? atk_after : atk_pre;
    // W1-2 Master of Cruelties: its unblocked trigger resolves here, after the blocks (and the after-blockers window),
    // before any damage step; a fired attacker leaves the damage list (ResolveUnblockedSetLife). Deck-gated.
    std::vector<int> atk_mc;
    const bool mc_fired = state.deck_has_attack_alone && !atk_idx_b.empty()
                       && ResolveUnblockedSetLife(state, atk_idx_b, bc, declared_n, atk_mc);
    const std::vector<int>& atk_idx = mc_fired ? atk_mc : atk_idx_b;
    // MTG_COMBAT_STABLE_SOURCES: each connector's card number, aligned with damaging_idx, so the hooks after the Lackey
    // put re-find their sources by identity (RefindCombatSources) -- a put's enter cascade can remove a permanent.
    // Forced on for a combat with blocks, whose deaths remove permanents.
    const bool stable = CombatStableSourcesOn() || bc.on;
    std::vector<int> damaging_id;
    // Lifelink gains, ONE ENTRY PER LIFELINKING ATTACKER, applied AFTER the damage loop. Combat
    // damage is simultaneous (CR 510.2) and lifelink's gain is part of that damage event
    // (CR 702.15b), so nothing it causes -- Serra Ascendant's 30-life +5/+5 switching on, an
    // Archangel of Thune team counter -- may change THIS step's damage; applying the gain inside
    // the loop let a later attacker's ComputeLordBonus read the post-gain life (attacker-order
    // dependent, and the search's projection never modelled it). Each attacker's gain stays its
    // own life-gain EVENT (CR 119.10: two lifelink attackers = two Pridemate triggers).
    std::vector<int> pending_lifelink;

    // Pre-filter the active player's board-level sources ONCE (usually none of each), so the
    // per-attacker ComputeLordBonus / HasDoubleStrikeFromLords / AuraBonusFor / EquipBonusFor /
    // FindAttachedChargeEquip / CreatureHasLifelink below iterate those tiny lists instead of each
    // re-scanning the whole battlefield. Byte-identical: same permanents, same per-creature logic
    // (see BoardSources in SpellEffects.h). This block used to gather the lord and double-strike
    // halves only; the other four asked the same board-level question once per attacker and were
    // the larger cost on a wide token board.
    const BoardSources      bs       = GatherBoardSources(state.battlefield, active);
    const std::vector<int>& lord_idx = bs.lords;
    const std::vector<int>& ds_idx   = bs.ds;

    // CR 510.4 step membership, snapshotted before any damage. The double-strike answer is computed
    // here ONCE and reused by the single-step loop below (it reads only static board facts -- keyword,
    // lords, attachments, soulbond, Valiant Knight's flag -- none of which that loop changes). Any
    // first or double striker -> the two-step resolution above; otherwise the single-step loop runs
    // exactly as before.
    std::vector<char> fs_of(atk_idx.size(), 0), ds_of(atk_idx.size(), 0);
    bool any_first_step = false;
    for (std::size_t k = 0; k < atk_idx.size(); ++k)
    {
        const Permanent& p = state.battlefield[atk_idx[k]];
        ds_of[k] = CreatureHasDoubleStrike(p, state, &ds_idx) ? 1 : 0;
        fs_of[k] = CreatureHasFirstStrike(p, state, &bs.fs) ? 1 : 0;
        if (ds_of[k] || fs_of[k]) { any_first_step = true; }
    }
    // A first or double striking BLOCKER makes the first-strike step too (CR 510.4).
    for (std::size_t j = 0; j < bc.blk_num.size(); ++j) { if (bc.blk_fs[j] || bc.blk_ds[j]) { any_first_step = true; } }
    if (duelcensus::On() && !atk_idx.empty())   // WP-S0 census (logging only): one point per combat damage step
    {
        duelcensus::Note(state, duelcensus::Ev::Damage,
                         duelcensus::EvArgs{ nullptr, 0, (any_first_step && CombatDamageStepsOn()) ? 2 : 1, nullptr });
    }
    // TEZZERET, BETRAYER OF FLESH -6 emblem: each artifact attacker the declaration taps (CR 508.1f: not vigilant, not
    // kept untapped) "becomes tapped" -- one draw per artifact per emblem. Read before either damage shape taps them,
    // so both shapes (and both worlds: one combat module) draw alike. DISCLOSED: the draws land here, after blocks,
    // rather than in the declare-attackers step. A byte test for every player without the emblem.
    if (const int per = state.players[static_cast<std::size_t>(active)].emblem_artifact_tap_draw; per > 0)
    {
        int n = 0;
        for (int idx : atk_idx)
        {
            const Permanent& p = state.battlefield[static_cast<std::size_t>(idx)];
            if (p.controller_index != active || p.tapped || !p.card.HasType(CardType::Artifact)) { continue; }
            if (CreatureHasVigilance(p, state, &bs.vigilance) || JornKeepsUntapped(p, jorn_untapped)) { continue; }
            ++n;
        }
        if (n > 0) { TrickDraw(state, active, n * per); }
    }
    if (any_first_step && CombatDamageStepsOn())   // =false only when replaying a pre-rule reference
    { return ResolveCombatDamageTwoStep(state, atk_idx, exalted_bonus, collect_descs, declared_n, bs, fs_of, ds_of,
                                        bc.on ? &bc : nullptr, jorn_untapped); }

    // The ordinary one-step path historically tapped each attacker inside the
    // damage loop. For a Pilgrimage board, resolve the simultaneous declare-
    // attackers tap event before damage so its token is present for the combat
    // damage trigger (notably Prophets' sacrifice). Other decks retain that path.
    if (DeeprootPilgrimageCount(state, active) > 0)
    {
        bool merfolk_tapped = false;
        for (int idx : atk_idx)
        {
            Permanent& p = state.battlefield[idx];
            if (CreatureHasVigilance(p, state, &bs.vigilance)) { continue; }
            const bool keep_untapped = JornKeepsUntapped(p, jorn_untapped);
            merfolk_tapped |= PilgrimageTapSource(p, active);
            p.tapped = !keep_untapped;
        }
        if (merfolk_tapped) { ResolveDeeprootPilgrimageTap(state, active); }
    }

    std::size_t atk_k = 0;
    for (int idx : atk_idx)
    {
        Permanent& p = state.battlefield[idx];
        const bool animated = p.is_animated;
        auto [lord_pb, lord_tb] = ComputeLordBonus(p.card, state, active, p.AnimatedAllTypes(), &p, &lord_idx,
                                                   &bs.anthems);
        (void)lord_tb;
        // The single shared oracle (SpellEffects.h) -- printed keyword, subtype lords, Equipment
        // grants, Valiant Knight's until-EOT activation and Silverblade Paladin's soulbond pair, in
        // one place, so this site and TurnSolver's two projections cannot drift apart. Precomputed in
        // the membership pass above (always false here: a double striker takes the two-step path).
        const bool ds = ds_of[atk_k++] != 0;
        int base_pw = p.EffectivePower() + lord_pb + exalted_bonus;
        const CardDefinition* adef = CardDatabase::Instance().LookupCached(p.card);
        if (adef)
        {
            if (animated) { base_pw += adef->params.animate_power; }
            base_pw += DynamicBasePower(*adef, state, active);   // Adeline: power = creature count
        }
        base_pw += AuraBonusFor(p, state, &bs.attached).first;   // Bogles: attached auras + Kor self-buff
        base_pw += EquipBonusFor(p, state, &bs.attached).first;  // KittyEquipment: attached equipment
        // Umezawa's Jitte: spend charge counters on +2/+2 (greedy default / provider / human
        // side-channel), earn 2 per damage event -- the shared closed form (JitteDamageMath) the
        // two TurnSolver projections also use, so search and execution stay lockstep.
        int power = base_pw * (ds ? 2 : 1);
        // Kami of False Hope: all combat damage this turn is prevented (CR 615) -- no damage is dealt,
        // so Jitte neither spends nor earns, and every power>0 consequence below (life loss,
        // lifelink, Lackey / Shroofus / draw grants, the free-cast bank) is skipped. The attack
        // itself (tap, attack triggers' life loss, Utvara tokens) still happens.
        // P9: an attacker a regeneration removed from combat (CR 701.15b; in the after-blockers window) deals nothing.
        const bool prevented = CombatDamagePreventedNow(state) || RegenLeftCombat(p.card.m_number)   // E17 / P9
                            || MazeShielded(state, p);   // W3-OFF: Maze of Ith, this creature only
        if (prevented) { power = 0; }
        const int jitte_bf = prevented ? -1 : FindAttachedChargeEquip(state, p, &bs.attached);
        if (jitte_bf >= 0)
        {
            Permanent& je = state.battlefield[jitte_bf];
            const CardDefinition* jd = CardDatabase::Instance().LookupCached(je.card);
            int req = ResolveProvider(state).JitteSpendCount(state, je.charge_counters);
            if (g_play_jitte_chooser)   // nulled by RevealLogPause -> real combat only
            {
                int r = (*g_play_jitte_chooser)(state, active, atk_idx, je.charge_counters);
                if (r >= 0) { req = r; }
            }
            // HUMAN play with no recorded answer: BANK the counters (spend 0). USER 2026-08-27:
            // no dialog on attack -- the human's pumps are explicit main-phase JitteModeAbility
            // activations (until-EOT, so they carry through combat), and an auto-greedy here
            // would spend the very counters a main-phase-banking line is saving. Replays with a
            // recorded --jitte answer take the chooser branch above; autonomous play (env unset)
            // and search rollouts (HumanPlaySuppress) keep the greedy default -- byte-identical.
            else if (HumanPlayActive()) { req = 0; }
            if (ActivationBlockedPerm(state, je)) { req = 0; }   // P16: a prohibition stops the counter spend
            const auto [jdmg, jafter] = JitteDamageMath(
                base_pw, ds, je.charge_counters, jd->params.charge_pump_power, req);
            power             = jdmg;
            je.charge_counters = jafter;
        }
        // Blocks (control-mode replays): `power` is what the attacker deals; only `to_player` reaches the player.
        int dealt_total = power;
        if (bc.on)
        {
            power = SplitAttackerDamage(state, bc, atk_k - 1, idx, power, dealt_total);
            if (power <= 0 && dealt_total > 0 && CreatureHasLifelink(p, state, &bs.lifelink))
            { pending_lifelink.push_back(dealt_total); }
        }
        if (power > 0 && RouteAttackerToWalker(state, p.card.m_number, opp_idx, power))   // R2-33: at a walker
        {
            if (CreatureHasLifelink(p, state, &bs.lifelink)) { pending_lifelink.push_back(dealt_total); }
            power = 0;
        }
        lifefloor::LoseLifeToDamage(state, opp_idx, power);   // set8 floor: Elderscale's damage floor (core/LifeFloor.h)
        out.total_damage += power;
        if (power > 0)
        {
            state.opponent_lost_life_this_turn = true; state.MarkPlayerDealtDamage(opp_idx, power, /*combat=*/true);
            ApplyToxicPoison(state, opp_idx, adef);   // toxic: part of THIS damage event (CR 120.3g), both shapes
            damaging_idx.push_back(idx);   // Goblin Lackey: dealt combat damage to a player
            damaging_pw.push_back(power);  // Shroofus Sproutsire: "create THAT MANY" tokens
            if (state.reflect_armed) { rfx_num.push_back(p.card.m_number); rfx_pw.push_back(power); }
            if (stable) { damaging_id.push_back(p.card.m_number); }
            if (state.deck_has_draw_ping)
            {
                damaging_events.push_back(ds ? 2 : 1);
                damaging_num.push_back(p.card.m_number);
            }
            // Maelstrom Archangel: connecting banks one free cast for the post-combat main
            // (user-approved banking model; see GameState::free_casts_available). Shared combat
            // core -> executor and rollout bank identically.
            if (adef && adef->params.combat_damage_free_cast) { ++state.free_casts_available; }
            if (adef && adef->params.combat_damage_sac_merfolk_extra_turn)
            { prophets.push_back(p.card.m_number); }
            // Lifelink (modeled): combat damage also gains the controller that much life. Inert vs
            // the passive opponent's clock, tracked for life-total decks.
            if (CreatureHasLifelink(p, state, &bs.lifelink)) { pending_lifelink.push_back(dealt_total); }
        }
        if (collect_descs && power > 0)
        { out.attacker_descs.push_back(p.card.m_name.str() + " (" + std::to_string(power) + ")"); }
        // Vigilance: own printed keyword OR an attached Equipment that grants it (the shields).
        // This is the single site in the engine that reads vigilance for anything, and it is
        // shared executor+rollout, so the grant stays lockstep by construction.
        if (!CreatureHasVigilance(p, state, &bs.vigilance))
        { p.tapped = !JornKeepsUntapped(p, jorn_untapped); }
        attackers.push_back(&p);
    }

    // Lifelink (deferred, see pending_lifelink): one GainLife per lifelinking attacker, in attack
    // order. GainLife's watchers only add counters -- they never add or remove a permanent -- so
    // the `attackers` pointers consumed below stay valid.
    for (int amt : pending_lifelink) { GainLife(state, active, amt); }

    // Attack triggers (e.g. Leeching Sliver: each attacking Sliver costs the opponent 1 life).
    // Life LOSS, not combat damage: it still marks the lost-life flag (which drives spectacle), and
    // is folded into the total only for the attack log. SOURCES = the declared prefix (CR 508.4; `attackers` is 1:1
    // with atk_idx); the whole list when nothing undeclared joined it, so every such board reads `attackers` itself.
    std::vector<const Permanent*> declared_src;
    const std::size_t nd = static_cast<std::size_t>(DeclaredSpan(atk_idx, declared_n));
    if (nd < attackers.size()) { declared_src.assign(attackers.begin(), attackers.begin() + static_cast<std::ptrdiff_t>(nd)); }
    const std::vector<const Permanent*>& trig_src = nd < attackers.size() ? declared_src : attackers;
    out.trigger_life_loss = CountAttackTriggerLifeLoss(state.battlefield, active, trig_src);
    if (out.trigger_life_loss > 0)
    {
        LoseLife(state, opp_idx, out.trigger_life_loss);
        out.total_damage += out.trigger_life_loss;
        state.opponent_lost_life_this_turn = true;
    }

    // Blocks: the creature damage and its deaths, before the combat-damage triggers below (see BlockCtx). The
    // `attackers` pointers are not read after this point.
    std::vector<int> atk_live(atk_idx);
    if (bc.on)
    {
        FinishBlockStep(state, bc, /*two_step=*/false, /*first_step=*/false);
        RefindCombatSources(state, active, damaging_idx, damaging_id);
        DropGoneConnectors(damaging_idx, damaging_pw, damaging_id, damaging_events, damaging_num);
        RefindCombatSources(state, active, atk_live, bc.atk_num);
    }

    // Drana-style team counters (combat_damage_counters_each_attacker) from a source that dealt
    // damage in this single step. Only reachable by a source WITHOUT first strike (Drana's own
    // printed first strike sends her combat to the two-step path), and then its counters land after
    // the last damage -- future turns only. Empty list (every other deck) -> skipped.
    if (!bs.cd_counters.empty()) { FireCombatDamageTeamCounters(state, active, bc.on ? atk_live : atk_idx, damaging_idx); }

    // Goblin Lackey: each attacker that dealt combat damage to the player may put a matching Goblin
    // permanent from hand onto the battlefield (shared enter cascade). Fired AFTER Utvara so the
    // pre-token attacker pointers above are already consumed.
    FireCombatDamageCheatIntoPlay(state, active, damaging_idx);
    // The Lackey put is NOT append-only: its enter cascade can remove a permanent (Goblin Chainwhirler's ETB kills an
    // earlier opposing 1/1; the legend rule bins a copy), shifting every later position. Re-find the connectors.
    if (stable) { RefindCombatSources(state, active, damaging_idx, damaging_id); }

    // Shroofus Sproutsire: per connecting Saproling, create that many 1/1 green Saprolings. Fired
    // after Utvara and Lackey for the same reason they are ordered as they are -- the pre-token
    // attacker pointers above are already consumed, and this helper re-reads the battlefield by
    // INDEX (bounds-checked) rather than holding references across CreateToken. The Lackey put
    // can remove a permanent (re-found just above); token creation only appends.
    FireCombatDamageTokens(state, active, damaging_idx, damaging_pw);

    // Garruk's Harbinger: "Whenever this creature deals combat damage to a player ..., look at that many cards" --
    // the same aligned (connector, damage dealt) lists Shroofus reads, so the count is the post-lord / post-anthem /
    // post-counter damage that actually left the opponent's life. Deck-gated inert; touches only library + hand, so
    // no re-find is needed after it. Shared core: executor and rollout fire it at the same point.
    FireCombatDamageDig(state, active, damaging_idx, damaging_pw);

    // Bloated Contaminator: "Whenever this creature deals combat damage to a player, proliferate" -- after every other
    // counter-putting combat-damage trigger (Drana, Lackey's put, Shroofus, the dig), so the proliferate sees them. The
    // toxic poison is already on (above, in the damage loop). Deck-gated inert; adds counters only, no re-find needed.
    FireCombatDamageProliferate(state, active, damaging_idx);

    // P1b: Trygon Predator / Deus of Calamity / Sword of Sinew and Steel -- the typed destroy-target combat triggers
    // (FireCombatDamageDestroy, SpellEffects.h; the searched combat-time destroy pin). Every other deck: one lookup per
    // connector. A destroy can remove a permanent, so the connectors are re-found after it.
    FireCombatDamageDestroy(state, active, damaging_idx, damaging_pw);
    if (stable) { RefindCombatSources(state, active, damaging_idx, damaging_id); }

    // Neheb, the Worthy: "Whenever Neheb deals combat damage to a player, each player discards a
    // card." Fired here, after damage, off the same damaging_idx list Goblin Lackey uses -- so it
    // is once per connecting copy, in the shared combat core (executor + rollout lockstep). Only
    // OUR half is modelled: the passive opponent never casts and no decision reads their hand
    // (disclosed deferral D10). The shed card is the provider's cleanup-discard pick, and the
    // discard is what can switch Neheb's own hand-size anthem ON -- but only for a LATER turn's
    // combat, since this fires after damage has already been dealt.
    FireNehebCombatDamageDiscards(state, active, damaging_idx);
    if (stable) { RefindCombatSources(state, active, damaging_idx, damaging_id); }   // a madness cast can remove
    // Hypnotic Specter's random discard (see the helper).
    FireCombatDamageOppDiscardRandom(state, opp_idx, damaging_idx);
    if (stable) { RefindCombatSources(state, active, damaging_idx, damaging_id); }   // a discard watcher can remove
    // Curiosity / Tandem Lookout's damage->draw grants and the Niv ping loop (see the helper). In this
    // single-step path every connector dealt ONE combat-damage event: a double striker takes the
    // two-step path, which fires the grants once per step.
    FireCombatDamageDrawGrants(state, damaging_idx, damaging_num, damaging_events);
    FireCombatDamageLoseGame(state, damaging_idx);       // Gorgons: Vraska's Assassin tokens
    FireCombatDamageHandMvAltWin(state, damaging_idx);   // W1-4 Atemsis (last; see the helper)
    if (state.players[opp_idx].life > 0 && state.players[active].life > 0)
    { ResolveProphetsCombatDamage(state, active, prophets); }
    // Guilty Conscience on a connector (armed decks only; last, after every positional hook).
    if (state.reflect_armed) { dmgrx::CombatDamageDealt(state, rfx_num, rfx_pw); }
    walker_hits.Flush();   // R2-33: state-based actions before the damage step's priority (CR 704.3)
    if (duelhook::t_priority != nullptr)
    {
        duelhook::PrioritySite site;
        site.kind = duelhook::PrioritySite::Kind::CombatDamage;
        out.priority_changed |= duelhook::t_priority(state, site);
    }
    return out;
}

// ---- MTG_FB_HOLD_BANKED (see Combat.h) -------------------------------------------------------------

static thread_local bool t_fb_hold_banked = false;

std::uint64_t FbBankedSourceMask(const GameState& state)
{
    std::uint64_t m = 0;
    const int n = static_cast<int>(state.battlefield.size());
    for (int i = 0; i < n && i < 64; ++i)
    {
        const Permanent& p = state.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != state.active_player_index || p.tapped) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr) { continue; }
        bool banked = d->params.storage_land || d->params.enters_tapped_with_depletion > 0;
        if (!banked)
        { for (const Counter& c : p.counters) { if (c.type == Counter::Type::Depletion) { banked = true; break; } } }
        if (banked) { m |= (1ull << i); }
    }
    return m;
}

void RefindAttackersAfterCombat(const GameState& state, std::vector<int>& idx, const std::vector<int>& ids)
{
    const int n = static_cast<int>(state.battlefield.size());
    std::size_t w = 0;
    for (std::size_t k = 0; k < idx.size() && k < ids.size(); ++k)
    {
        int at = idx[k];
        if (at < 0 || at >= n || state.battlefield[static_cast<std::size_t>(at)].card.m_number != ids[k])
        {
            at = -1;
            for (int bi = 0; bi < n; ++bi)
            { if (state.battlefield[static_cast<std::size_t>(bi)].card.m_number == ids[k]) { at = bi; break; } }
        }
        if (at >= 0) { idx[w++] = at; }
    }
    idx.resize(w);
}

// One combat on `probe` (a copy): the pump -- with the banked sources held when `hold` -- then the shared
// damage resolution. `idx` is repaired in place if a payment erased a battlefield entry, and again after the
// damage: a BLOCKED combat (control-mode replays, GameState::ctrl_block) kills creatures inside
// ResolveCombatDamage, which shifts every later battlefield index and removes a dead attacker -- and
// FbNextTurnLethal swings `idx` again. (Unrepaired, the stale indices read past the battlefield: the v2 angels
// gi 6 segfault, 2026-12-02.) True = lethal.
static bool FbProbeCombat(GameState& probe, std::vector<int>& idx, FbPayer payer, bool hold)
{
    FbBankedHoldScope _hold(hold);
    const int active = probe.active_player_index;
    ApplyFirebreathing(probe, active, idx, AvailableManaPool(probe), std::numeric_limits<int>::max(), payer);
    int exalted = (static_cast<int>(idx.size()) == 1) ? CountExalted(probe.battlefield, active) : 0;
    if (exalted > 0)   // the trailing doublers cast after exalted (MTG_DOUBLER_AFTER_EXALTED), as the combat sites
    { exalted += DoublerDeferExaltedExtra(probe, probe.battlefield[static_cast<std::size_t>(idx[0])], exalted); }
    std::vector<int> ids;
    ids.reserve(idx.size());
    for (int i : idx) { ids.push_back(probe.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    ResolveCombatDamage(probe, idx, exalted, /*collect_descs=*/false);
    RefindAttackersAfterCombat(probe, idx, ids);
    return probe.Opponent().life <= 0 || dmgev::OpponentLostRaw(probe);
}

// MTG_FB_HOLD_BANKED_NEXT_TURN: `probe` (a copy, after this turn's combat) one turn on -- an idle storage
// land banks its +1 (the end-of-turn rule in GameEngine), the active player's board untaps, the "until end
// of turn" pumps expire -- and the SAME attackers swing again with the full pump. A projection, not the
// game: no draw, no main phase, no new attacker; both worlds are projected alike, so the comparison is
// what matters.
static bool FbNextTurnLethal(GameState& probe, std::vector<int>& idx, FbPayer payer)
{
    if (idx.empty()) { return false; }   // every attacker died in this turn's (blocked) combat
    const int active = probe.active_player_index;
    // A Needle whose LAST counter the pump spent is sacrificed (the SBA the executor runs after every event
    // and the rollout runs after combat, MTG_FB_SBA) -- without it the emptied land untaps and pays again,
    // the phantom that made the spend world look lethal on dragonstorm d0 s1191687 T5 (its only land).
    // The sweep can erase battlefield entries, so the attackers are re-found by per-copy id.
    std::vector<int> ids;
    ids.reserve(idx.size());
    for (int i : idx) { ids.push_back(probe.battlefield[static_cast<std::size_t>(i)].card.m_number); }
    const std::size_t bf_pre = probe.battlefield.size();
    SacrificeDepletedLands(probe);
    if (probe.battlefield.size() != bf_pre)
    {
        idx.clear();
        for (int id : ids)
        {
            for (int bi = 0; bi < static_cast<int>(probe.battlefield.size()); ++bi)
            { if (probe.battlefield[static_cast<std::size_t>(bi)].card.m_number == id) { idx.push_back(bi); break; } }
        }
        if (idx.empty()) { return false; }
    }
    for (Permanent& p : probe.battlefield)
    {
        if (p.controller_index != active) { continue; }
        if (!p.tapped)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d && d->params.storage_land) { ++p.storage_counters; }
        }
        p.tapped = false;
        p.temp_power_bonus = 0;
        p.temp_tough_bonus = 0;
        p.temp_base_set = false;
        p.SetRegenShields(0);   // P9: shields end at cleanup
        p.maze_shield_eot = false;   // W3-OFF
        p.temp_deathtouch = false;   // Gorgons: Reaper of the Wilds' until-EOT deathtouch
        p.must_block_source = 0;     // Gorgons: Sisters' "this turn" blocking requirement
        p.cant_regen_this_turn = false;   // P9: Jaya's "this turn" ends with them
    }
    probe.floating_mana = ManaPool{};
    probe.floating_haste_c = 0;
    // Next turn's draw (the search is clairvoyant: the real top card) and land drop -- the first hand land
    // that enters untapped. Without it the projection is a land short: dragonstorm shipped gi 70 T4, where
    // the T5 Mountain makes the full pump exactly lethal.
    Player& ap = probe.players[static_cast<std::size_t>(active)];
    if (!ap.library.empty()) { ap.hand.push_back(ap.library.DrawTop()); }
    for (std::size_t h = 0; h < ap.hand.size(); ++h)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(ap.hand[h]);
        if (d == nullptr || !d->card.IsLand() || LandWouldEnterTapped(probe, *d, /*allow_pay_life=*/false)) { continue; }
        Permanent land;
        land.card             = d->card;
        land.card.m_number    = ap.hand[h].m_number;
        land.card.m_priv_hand = ap.hand[h].m_priv_hand;   // nckeep: the same physical card (duel-nc.md 7.9.2)
        land.controller_index = active;
        land.owner_index      = active;
        ap.hand.erase(ap.hand.begin() + static_cast<std::ptrdiff_t>(h));
        probe.battlefield.push_back(std::move(land));
        break;
    }
    // This projection skips the normal declare-attackers path. Fire the new turn's Utvara trigger
    // here so its token and ETB effects are included exactly once in the next-turn lethal check.
    FireUtvaraAttackTokens(probe, active, idx);
    return FbProbeCombat(probe, idx, payer, /*hold=*/false);
}

// ---- MTG_FB_HOLD_STATS (see Combat.h) -----------------------------------------------------------------
namespace fbholdstats
{
static std::atomic<unsigned long long> g_n[kCount];
bool On() { static const bool v = EnvOn("MTG_FB_HOLD_STATS"); return v; }
void Bump(Slot s) { if (On()) { g_n[s].fetch_add(1, std::memory_order_relaxed); } }
struct Dumper
{
    ~Dumper()
    {
        if (!On()) { return; }
        std::fprintf(stderr, "[fb-hold-stats] fan lists=%llu variants=%llu | flip pin unread=%llu read=%llu"
                             " (no-bank %llu, lethal %llu, dominated %llu, FLIPPED %llu) | unpinned contested=%llu"
                             " | frontier variants folded=%llu scored=%llu\n",
                     g_n[kFanLists].load(), g_n[kFanVariants].load(), g_n[kPinUnread].load(),
                     g_n[kPinRead].load(), g_n[kPinNoBank].load(), g_n[kPinLethal].load(),
                     g_n[kPinDominated].load(), g_n[kPinFlipped].load(), g_n[kBaseContested].load(),
                     g_n[kVariantFolded].load(), g_n[kVariantScored].load());
    }
};
static Dumper g_dumper;
}   // namespace fbholdstats

// MTG_FB_HOLD_FLIP_DOMINANCE (see EngineFlags.h): can the searched other side of a CONTESTED hold be
// strictly better than the verdict's? With no post-combat main this turn the bank cannot be spent after
// combat, and the full pump is not lethal, so NEITHER side wins this turn: the earliest either can win is
// next turn. When either world is projected lethal next turn (FbNextTurnLethal: the depletion sweep, the
// storage +1, the untap, the clairvoyant draw and its land drop, the same attackers with the full pump --
// a line the next turn really offers, against a passive opponent), that world wins next turn, the other
// can at best tie it, and ties go to the base plan -- so the flip is dominated and the pin reads as the
// verdict (its variant folds after combat). A restricted or full second main (Angels' Giada, Jorn,
// Omnitool, a main-2 deck) could spend the held bank this turn, so there the flip is always searched.
static bool FbFlipDominatedByNextTurn(const GameState& state, GameState& spend_after, std::vector<int>& sidx,
                                      const std::vector<int>& atk_idx, FbPayer payer, bool* spend_lethal_out)
{
    const bool spend_lethal = FbNextTurnLethal(spend_after, sidx, payer);
    if (spend_lethal_out) { *spend_lethal_out = spend_lethal; }
    if (spend_lethal) { return true; }
    GameState hold = state;
    std::vector<int> hidx = atk_idx;
    FbProbeCombat(hold, hidx, payer, /*hold=*/true);
    return FbNextTurnLethal(hold, hidx, payer);
}

bool FbHoldBankedThisCombat(const GameState& state, const std::vector<int>& atk_idx, FbPayer payer, int pin)
{
    if (payer == nullptr || atk_idx.empty() || !FbHoldBankedOn()) { return false; }
    const bool flip_req = (pin == 1 && FbHoldSearchedOn());
    if (flip_req) { fbholdstats::Bump(fbholdstats::kPinRead); }
    if (FbBankedSourceMask(state) == 0) { if (flip_req) { fbholdstats::Bump(fbholdstats::kPinNoBank); } return false; }
    // Lethal with EVERYTHING? The full pump on a copy, the caller's own payer (no hold is live yet),
    // then the shared damage resolution. Speculative: no play-viewer events from the probe.
    TapSpeculationScope _spec;
    GameState spend = state;
    std::vector<int> sidx = atk_idx;
    if (FbProbeCombat(spend, sidx, payer, /*hold=*/false))
    { if (flip_req) { fbholdstats::Bump(fbholdstats::kPinLethal); } return false; }
    if (!flip_req) { fbholdstats::Bump(fbholdstats::kBaseContested); }
    // CONTESTED from here: a banked source is up and the full pump does not end the game, so holding the
    // bank and spending it are both real lines. The verdict below is the ORDER (the heuristic's side);
    // MTG_FB_HOLD_SEARCHED lets the searched pin take the other side.
    if (flip_req && FbHoldFlipDominanceOn() && !state.uses_second_main && !state.deck_has_attack_untap
        && !state.deck_has_attack_dig_hand && !ResolveProvider(state).RestrictedSecondMainLive(state))
    {
        // The flip pin on a contested hold: read as the verdict when the flip cannot be strictly better
        // (FbFlipDominatedByNextTurn). The two projections it runs are the verdict's own, so the verdict
        // is computed from them below -- byte-identical to the unpinned verdict.
        bool spend_lethal = false;
        GameState spend_after = spend;
        std::vector<int> sidx2 = sidx;
        if (FbFlipDominatedByNextTurn(state, spend_after, sidx2, atk_idx, payer, &spend_lethal))
        {
            fbholdstats::Bump(fbholdstats::kPinDominated);
            if (!FbHoldBankedNextTurnOn() || !spend_lethal) { return true; }
            GameState hold = state;
            std::vector<int> hidx = atk_idx;
            FbProbeCombat(hold, hidx, payer, /*hold=*/true);
            return FbNextTurnLethal(hold, hidx, payer);
        }
    }
    const auto verdict = [&]() -> bool
    {
        if (!FbHoldBankedNextTurnOn()) { return true; }
        // MTG_FB_HOLD_BANKED_NEXT_TURN: the hold costs a turn when spending now makes NEXT turn's attack
        // lethal and holding does not (the Scourge race: Needle pumped T3 -> kill T4; held -> T5). Only
        // then is the bank spent; when both worlds kill next turn, or neither does, it is kept for the
        // storm turn.
        if (!FbNextTurnLethal(spend, sidx, payer)) { return true; }
        GameState hold = state;
        std::vector<int> hidx = atk_idx;
        FbProbeCombat(hold, hidx, payer, /*hold=*/true);
        return FbNextTurnLethal(hold, hidx, payer);
    };
    const bool v = verdict();
    if (flip_req) { fbholdstats::Bump(fbholdstats::kPinFlipped); }
    return flip_req ? !v : v;
}

FbBankedHoldScope::FbBankedHoldScope(bool on) : prev(t_fb_hold_banked) { t_fb_hold_banked = on; }
FbBankedHoldScope::~FbBankedHoldScope() { t_fb_hold_banked = prev; }

FbPumpPayHold::FbPumpPayHold(const GameState& s) : prev(dmgev::t_pay_hold)
{
    if (t_fb_hold_banked) { dmgev::t_pay_hold = prev | FbBankedSourceMask(s); }
}
FbPumpPayHold::~FbPumpPayHold() { dmgev::t_pay_hold = prev; }
