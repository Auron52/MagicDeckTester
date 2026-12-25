#pragma once
// ---- DAMAGE EVENTS: own death, damage-event triggers, lifegain replacement (Prevent Damage) ----
//
// WHY THIS EXISTS. Until 2026-09-27 our own life was bookkeeping: a painland tap was a raw
// `life -= 1` at five separate sites, nothing could trigger on it, and nothing ever checked it --
// our life could go to -40 with no consequence. The Prevent Damage deck makes all three load-bearing
// at once:
//   * Tamanoa ("Whenever a noncreature source you control deals damage, you gain that much life")
//     turns every painland / City of Brass / Ancient Tomb tap and every Manabarbs trigger into a
//     lifegain EVENT, so a tap must be a damage event with a source and an amount.
//   * Rhox Faithmender (x2) and Bilbo (+1) REPLACE lifegain, and Vito ("target opponent loses that
//     much") and Dina ("each opponent loses 1", per EVENT) turn it into the win -- so lifegain must
//     go through one replacement chain, and the EVENT granularity is observable.
//   * The Tamanoa ruling: "if a noncreature source you control deals damage to you that drops your
//     life total to 0 or less, you'll lose the game before Tamanoa's ability can resolve." So own
//     death is a state-based action (CR 704.5a), checked BEFORE the triggers resolve.
//
// THE MODEL.
//   1. A mana tap during a payment never fires anything in place: the payment backtracks and the
//      mana cache replays, so side effects there must be restorable. Instead the tap (a) takes its
//      pain off our life at once -- a mana ability's damage is immediate -- and (b) RECORDS the tap
//      on the permanent (Permanent::mana_tap_mark): "a land was tapped for mana" and "this much
//      pain was dealt (or prevented)". Every snapshot/restore the payment code already has carries
//      the mark (PermPaySnap, whole-battlefield copies), so a rolled-back attempt leaves none.
//   2. Once the payment COMMITS (the outermost TapForCostShared success, the batch prepay commit,
//      the end-of-main sweeps), FlushDamageEvents turns the marks into triggers and resolves them,
//      in this order, which is the order we would put them on the stack (we control every one of
//      these triggers and CR 603.3b lets us choose; gains first is weakly dominant for survival):
//        a. SbaCheckpoint -- a payment whose pain took us to 0 loses the game HERE, before any
//           Tamanoa trigger resolves (the ruling above).
//        b. every lifegain event: one Tamanoa trigger per Tamanoa per pain event, and one Purity
//           gain per prevented pain event. Each goes through GainLife -> replacement chain ->
//           Vito / Dina watchers, with an SBA check after each (the drain can kill the opponent).
//        c. every Manabarbs trigger (one per land tap per Manabarbs), each its OWN damage event
//           (DealDamageEvent), which in turn triggers Tamanoa, resolved before the next barb.
//   3. OWN DEATH is sticky by parking our life at kLostLife -- a value no later gain can lift back
//      above 0. That is deliberately NOT a new sticky flag on GameState: every snapshot/restore in
//      the engine already restores life, so a speculative line that died restores cleanly for free,
//      where a new flag would have needed every one of those ~25 sites to learn about it.
//   4. The WON-LOCK: once the opponent has lost and we have not, the game is over, so later damage
//      to us is a no-op. That is what makes OpponentHasLost's `our life > 0` conjunct exact (see
//      GameState.h): our life can only be <= 0 alongside a dead opponent if we died first or in the
//      same event (CR 104.4a: a DRAW, which is not a win).
//
// GATING. Every entry point returns immediately (or takes its byte-identical legacy branch) unless
// GameState::dmg_events_armed, which StampDeckTraits sets only for a deck carrying one of the card
// params below. So every other deck keeps its raw `life -=` pain and its un-replaced GainLife.
//
// NOT ROUTED HERE YET (bracket-noted on the cards, ledger `docs/design/analysis-Prevent Damage.md`):
// generic noncreature burn (EffectHandler::ResolveDirectDamage + the rollout twins) and the
// Crackle / Soulfire self-hits -- no card in this deck deals damage that way, and each is a
// separate executor/rollout pair to convert when a deck needs it. ROUTED (phase I2): Spellshock's
// cast trigger (FireOnCastTriggers) and each Pyrohemia activation / Rolling Earthquake
// (PerformDamageEachCreatureAndPlayer, SpellEffects.h -- creature pass first, then DealDamageEvent
// with the pre-damage Tamanoa count as `tamanoa_lki`).
#include "EnvFlags.h"
#include "GameSetup.h"
#include "GameState.h"
#include "LifeChanges.h"
#include "LandAbilityLoss.h"   // Blood Sun: EffectiveTapSelfDamage (City of Brass's triggered ping)
#include "GameLogger.h"
#include "../cards/CardDatabase.h"
#include "../ai/DecisionProviders.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

// INCLUDED ONLY FROM SpellEffects.h, after g_tap_speculating / TapSpeculatingNow() are defined and
// before the first pain site. GainLife is defined further down SpellEffects.h (identical declaration).
inline void GainLife(GameState& state, int player, int amount,
                     const lifechange::LockSnapshot* simultaneous_life = nullptr);
// Exquisite Blood's life-loss hook (defined beside GainLife in SpellEffects.h; see its comment there).
// Declared here, the earliest point every life-loss site can see, so the sites above SpellEffects.h's
// own forward declarations (the damage-event model below, Tainted Remedy's flip, the passive opponent's
// fetch payment) call the same function.
inline void FireOppLifeLossWatchers(GameState& state, int loser, int amount);
// "Each opponent" loses / is dealt `per_head` (2HG: once per opposing head into the shared pool): one
// life-loss EVENT per head, i.e. one Exquisite Blood trigger per head, as the wired Dina / Gray Merchant
// sites do. The deck-stamp test first, so every deck without the card pays one bool test.
inline void FireOppLifeLossWatchersEachHead(GameState& state, int loser, int per_head)
{
    if (!state.deck_has_opp_loss_lifegain || per_head <= 0) { return; }
    const int heads = gamesetup::OpponentHeads();
    for (int h = 0; h < heads; ++h) { FireOppLifeLossWatchers(state, loser, per_head); }
}

namespace dmgev
{

// Our life once we have LOST (see point 3 above). Far below any reachable total and far above
// INT_MIN, so neither further damage nor any realistic gain can move it across 0.
constexpr int kLostLife = -(1 << 28);

constexpr std::uint8_t kMarkLand      = 1;   // a LAND was tapped for mana (Manabarbs)
constexpr std::uint8_t kMarkPrevented = 2;   // the pain was prevented (Purity)
constexpr int          kMarkPainShift = 2;   // bits 2..7 = pain amount
constexpr int          kMarkPainMax   = 63;

// MTG_DMG_EVENT_VERIFY=1 (diagnostic, default OFF): assert that no mark survives to a decision
// boundary (the backstop flushes in ApplyPlanDirect / AIEngine::TakeTurn / GameEngine::MainPhase
// must find nothing to do -- if one does, a flush site is MISSING and the trigger resolved late).
inline bool VerifyOn() { static const bool v = EnvOn("MTG_DMG_EVENT_VERIFY"); return v; }

inline const CardDefinition* Def(const Permanent& p)
{ return p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card); }

// ---- DAMAGE-TO-A-PLAYER REPLACEMENTS (Wild Pair B2, 2026-12-25: Gisela, Blade of Goldnight; Elderscale Wurm) ----
// THE ONE FUNNEL for "a source would deal N damage to player V": what is DEALT after the replacement effects, and the
// LIFE CHANGE that damage makes. Read at every routed site, in both worlds (they share each site):
//   * both combat-damage loops of the shared combat core (Combat.cpp), BEFORE the life change, so lifelink, the
//     dealt-damage mark and every "that much" consumer see the replaced amount (CR 702.15b: lifelink gains the damage
//     DEALT -- Griselbrand doubled by Gisela deals 14 and gains 14);
//   * the search's attack projection (TurnSolver PendingAttackDamageImpl, CollectAttackingManaSources), so the search
//     predicts the doubled damage it will deal;
//   * every own-damage pain site: TapSourceIntoFloat and the batch prepay (Ancient Tomb, painlands), ArmedManaTap,
//     DealDamageEvent's to_self share, the Grove drip and the Karoo painland float.
// NOT ROUTED (disclosed on Gisela's card, PROVISIONAL): noncombat damage to an OPPONENT (EffectHandler direct damage,
// Crackle, the attack-trigger damage addends, the rollout burn twins, DealDamageEvent's to_opp share) and damage to
// PERMANENTS -- no deck holding Gisela deals either (no burn, no blockers, no fights vs the passive opponent). Route
// them here when a deck does.
//
// THE RULES. Gisela doubles damage a source would deal to an OPPONENT of her controller (one doubling per such
// permanent; the legend rule keeps one per controller), and prevents half (rounded up) of damage that would be dealt
// to her CONTROLLER (skipped while damage can't be prevented). Elderscale: "As long as you have 7 or more life, damage
// that would reduce your life total to less than 7 reduces it to 7 instead" -- the damage is still dealt (lifelink,
// the dealt-damage mark), only the life change is capped. ORDER (CR 616.1): the AFFECTED player orders replacement
// and prevention effects. Prevention first is weakly dominant for the victim: halving before doubling gives
// 2*floor(N/2) <= N, and the floor after prevention reads the smaller damage. In every goldfish game doubling and
// halving never meet (the doubler hits the opponent, the halver protects us, and the opponent controls neither), so
// the order is moot here -- a fold, nothing surfaced.
// Paying life is NOT damage (Griselbrand's cost, fetchlands, tap_is_life_payment lands): never routed here.
struct PlayerDamage
{
    int dealt      = 0;   // damage actually dealt after replacement / prevention (>= 0)
    int life_delta = 0;   // the life change it makes (<= 0), after Elderscale's floor
};
// The replacement effects that apply to damage dealt to `victim`, as counts (one board walk). The replacement
// arithmetic below reads only these, so a caller that needs them once for several amounts (the mana cache's
// self-damage context, Wild Pair B5) walks once. All zero when the deck stamp is clear.
struct DamageReplacementProfile
{
    int doublers = 0;   // Giselas controlled by someone other than the victim
    int halvers  = 0;   // Giselas controlled by the victim (counted even while damage can't be prevented: the caller skips them)
    int floor_at = 0;   // the highest Elderscale floor the victim controls (0 = none)
};
inline DamageReplacementProfile DamageReplacementProfileFor(const GameState& s, int victim)
{
    DamageReplacementProfile pr;
    if (!s.deck_has_damage_replacement) { return pr; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d == nullptr) { continue; }
        const CardParams& pp = d->params;
        if (pp.damage_to_opponents_doubled && p.controller_index != victim) { ++pr.doublers; }
        if (p.controller_index != victim) { continue; }
        if (pp.damage_to_self_prevent_half) { ++pr.halvers; }
        if (pp.damage_life_floor > pr.floor_at) { pr.floor_at = pp.damage_life_floor; }
    }
    return pr;
}
// The funnel at an explicit life total (the floor reads it). `ReplacePlayerDamage` below passes the victim's current
// life; a payer that prices a tap AHEAD of the taps before it (Wild Pair B5) passes the running total.
inline PlayerDamage ReplacePlayerDamageAtLife(const GameState& s, int victim, int amt, int life)
{
    PlayerDamage r;
    if (amt <= 0) { return r; }
    r.dealt = amt;
    r.life_delta = -amt;
    if (!s.deck_has_damage_replacement) { return r; }
    const DamageReplacementProfile pr = DamageReplacementProfileFor(s, victim);
    long long a = amt;
    if (pr.halvers > 0 && !DamageCantBePreventedNow(s))
    { for (int k = 0; k < pr.halvers && a > 0; ++k) { a -= (a + 1) / 2; } }
    for (int k = 0; k < pr.doublers && a > 0; ++k) { a = std::min<long long>(a * 2, 1 << 24); }
    r.dealt = static_cast<int>(a);
    r.life_delta = -r.dealt;
    if (pr.floor_at > 0 && r.dealt > 0 && life >= pr.floor_at && life - r.dealt < pr.floor_at)
    { r.life_delta = pr.floor_at - life; }
    return r;
}
inline PlayerDamage ReplacePlayerDamage(const GameState& s, int victim, int amt)
{ return ReplacePlayerDamageAtLife(s, victim, amt, s.players[static_cast<std::size_t>(victim)].life); }
// The plain own-damage site's whole job (no events): replace, then change life. Returns the damage DEALT. Identical
// to `ChangeNoEvents(state, victim, -amt)` on every deck without a replacement (the stamp short-circuits).
inline int DamagePlayerNoEvents(GameState& s, int victim, int amt,
                                const lifechange::LockSnapshot* simultaneous = nullptr)
{
    if (amt <= 0) { return 0; }
    const PlayerDamage r = ReplacePlayerDamage(s, victim, amt);
    lifechange::ChangeNoEvents(s, victim, r.life_delta, simultaneous);
    return r.dealt;
}

inline int CountTamanoa(const GameState& s, int ctrl)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d && d->params.noncreature_damage_lifegain) { ++n; }
    }
    return n;
}

// Purity protects its CONTROLLER ("If noncombat damage would be dealt to you").
inline bool PurityProtects(const GameState& s, int player)
{
    if (DamageCantBePreventedNow(s)) { return false; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != player || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d && d->params.prevent_noncombat_to_self_gain) { return true; }
    }
    return false;
}

// Every Manabarbs on the battlefield (any controller -- "Whenever a player taps a land"), as the
// per-instance damage amounts. Each instance is its own trigger and its own damage event.
inline int ManabarbsAmounts(const GameState& s, int* out, int cap)
{
    int n = 0;
    for (const Permanent& p : s.battlefield)
    {
        const CardDefinition* d = Def(p);
        if (d && d->params.land_tap_damage_each_player > 0 && n < cap)
        { out[n++] = d->params.land_tap_damage_each_player; }
    }
    return n;
}

// Gated through the Persecutor lock exactly as OpponentHasLost is (core/GameState.h), so the two copies of the raw
// predicate cannot drift apart: while we control a cant_win_opponents_cant_lose permanent nothing is "lost".
inline bool OpponentLostRaw(const GameState& s)
{
    if (PlayerCantWin(s, s.active_player_index)) { return false; }
    return s.Opponent().HasLost() || s.opponent_decked || s.won_by_effect;
}

// The won-lock (point 4): the opponent has lost and we have not -> the game is over.
inline bool WonLocked(const GameState& s)
{ return OpponentLostRaw(s) && (s.ActivePlayer().life > 0 || PlayerCantLose(s, s.active_player_index)); }

inline void Log(const GameState& s, const char* kind, const std::string& text)
{
    if (g_play_event_sink != nullptr && !TapSpeculatingNow()) { EmitPlayEvent(s.turn_number, kind, text); }
}

// CR 704.5a / 704.5b / 104.4a. Returns true when the game is OVER (we lost, the opponent lost, or
// both -- a draw). Our loss is made sticky by parking our life at kLostLife. Called only on armed
// paths; an unarmed deck never reaches it.
inline bool SbaCheckpoint(GameState& s)
{
    Player& me = s.ActivePlayer();
    if (me.life <= 0)
    {
        if (me.life > kLostLife)
        {
            Log(s, "lifeloss", OpponentLostRaw(s)
                ? std::string("☠ both players at 0 or less life -- the game is a DRAW (CR 104.4a)")
                : std::string("☠ you are at ") + std::to_string(me.life)
                      + " life -- you LOSE (state-based action, CR 704.5a)");
            me.life = kLostLife;
        }
        return true;
    }
    return OpponentLostRaw(s) || s.player_lost_on_draw;
}

// Record one mana tap on an armed board, in place of the legacy `life -= pain`. `pain` is what this
// tap's MODE deals (0 for a painland's separate {C} ability, or a painless land). Pain is dealt now
// (a mana ability's damage is immediate; City of Brass's is technically a trigger, but it too
// resolves before the spell being paid for, which is all the engine can observe) unless Purity
// prevents it; the triggers it causes are only RECORDED, for FlushDamageEvents.
// Life may be paid down to zero (CR 119.4); insufficient life cannot pay an activation cost.
inline bool CanPayManaTapLife(const GameState& s, int ctrl, const CardDefinition& d)
{
    return !d.params.tap_is_life_payment || lifechange::CanPay(s, ctrl, d.params.tap_self_damage);
}

inline void ArmedManaTap(GameState& s, int ctrl, Permanent& p, int pain)
{
    std::uint8_t m = p.mana_tap_mark;
    if (p.card.IsLand()) { m |= kMarkLand; }
    const CardDefinition* d = Def(p);
    if (pain > 0 && d && d->params.tap_is_life_payment)
    {
        // The cost was checked before activation. It cannot be prevented and records NO pain;
        // the land mark remains, so Manabarbs still observes this mana tap.
        if (!lifechange::PayNoEvents(s, ctrl, pain)) { return; }
        p.mana_tap_mark = m;
        return;
    }
    if (pain > 0 && !WonLocked(s))
    {
        if (PurityProtects(s, ctrl)) { m |= kMarkPrevented; }
        else
        {
            // Gisela's half prevention / Elderscale's floor (ReplacePlayerDamage; identity on every other deck). Purity
            // first: it prevents ALL of it and gains that much, which the affected player prefers (CR 616.1). The mark
            // records the damage actually DEALT (Tamanoa's "that much").
            const PlayerDamage r = ReplacePlayerDamage(s, ctrl, pain);
            pain = r.dealt;
            p.mana_tap_life_loss -= lifechange::ChangeNoEvents(s, ctrl, r.life_delta);
        }
        const int tot = std::min(kMarkPainMax, (m >> kMarkPainShift) + pain);
        m = static_cast<std::uint8_t>((m & 3u) | (tot << kMarkPainShift));
    }
    p.mana_tap_mark = m;
}

// A land tapped for mana outside the pain helpers (a filter land's {T}: Add {C}) -- Manabarbs only.
inline void MarkLandTap(GameState& s, Permanent& p)
{
    if (!s.dmg_events_armed || !p.card.IsLand()) { return; }
    p.mana_tap_mark |= kMarkLand;
}

// Would this tap deal pain? The ONE predicate for "which mode hurts" on an armed board:
// tap_self_damage_any_mode (Ancient Tomb) always hurts; otherwise a {C} tap of a land that has a
// real {C} mode is the painland's separate painless ability.
inline int PainForTap(const CardDefinition& def, Color col, bool has_c_mode)
{
    if (def.params.tap_self_damage <= 0) { return 0; }
    if (def.params.tap_self_damage_any_mode) { return def.params.tap_self_damage; }
    return (col == Color::Colorless && has_c_mode) ? 0 : def.params.tap_self_damage;
}
// The same in a game state: 0 for a tap whose damage Blood Sun removed (City of Brass's trigger, G5).
inline int PainForTap(const GameState& s, const CardDefinition& def, Color col, bool has_c_mode)
{
    return EffectiveTapSelfDamage(s, def) <= 0 ? 0 : PainForTap(def, col, has_c_mode);
}

// ---- EFFECTIVE SELF-DAMAGE OF A MANA TAP, AND THE LETHAL TAP (Wild Pair B5, 2026-12-25) ----
// WHY. Every unarmed payment path realises a damaging tap through ONE chain: EffectiveTapSelfDamage (Serra's Emissary
// on Land prevents it, Blood Sun removes City of Brass's trigger) -> PainForTap (a painland's painless {C}) ->
// DamagePlayerNoEvents = ReplacePlayerDamage (Gisela's half prevention, Elderscale's floor) -> the life lock. The
// payer's own PRICING read the printed tap_self_damage instead, so under Gisela it priced Ancient Tomb at 2 where the
// tap takes 1, and nothing in the unarmed payer knew our own death is live: in Wild Pair (Griselbrand arms
// own_death_live) a Tomb tap at 2 life is a game loss, and the payer could take it with another source untapped.
// These helpers are that same chain, so estimate == realised damage by construction.
//
// TapSelfDamageNow: the life a tap of `def` in its DAMAGING mode costs `ctrl` now -- the pricing estimate (the
// greedy's pain band, the backtracker's painless-first pass). A life PAYMENT is a cost, never replaced. With neither
// deck stamp set (every deck but Wild Pair / Stompy Surprise) it is EffectiveTapSelfDamage exactly, so those decks'
// pricing is byte-identical.
// AT THE CURRENT LIFE (2d round-2 NIT 8, B6c; kept, disclosed): a payment that has not yet tapped is priced on today's
// life, so under Elderscale two Tombs at 9 price 2 + 2 where the second realises 0. The read is ORDER ONLY (the pain
// band, the painless-first pass) and errs toward "hurts" (the floor only lowers the realised damage); the realised
// damage is exact through the funnel at each tap, which lowers the state's life before the next read. A running-life
// price (ReplacePlayerDamageAtLife over the taps already planned) would have to thread through the greedy's one-shot
// sort and the backtracker's node loop.
inline int TapSelfDamageNow(const GameState& s, int ctrl, const CardDefinition& def)
{
    const int dmg = EffectiveTapSelfDamage(s, def);
    if (dmg <= 0 || def.params.tap_is_life_payment || !s.deck_has_damage_replacement) { return dmg; }
    if (lifechange::LockedNow(s, ctrl)) { return 0; }   // ChangeNoEvents: a locked total does not move
    return -ReplacePlayerDamage(s, ctrl, dmg).life_delta;
}
// Does the pricing band treat this source's damaging mode as costing life? The printed test (tap_self_damage > 0) on
// every deck without a damage-replacement / type-protection stamp -- the historical key, byte-identical -- and the
// effective one on a deck with either (Gisela halves a 1-damage painland to 0; an Emissary on Land makes the Tomb free).
inline bool TapHurtsForPricing(const GameState& s, int ctrl, const CardDefinition& def)
{
    if (def.params.tap_self_damage <= 0) { return false; }
    if (!s.deck_has_damage_replacement && !s.deck_has_type_protection) { return true; }
    return TapSelfDamageNow(s, ctrl, def) > 0;
}

// ManaTapKillsUs: would tapping `def` for mana NOW, in ANY of its modes, take `ctrl` to 0 or less life on a deck where
// that loses the game (own_death_live)? Then the payer treats the source as unusable for this payment -- exactly how a
// tap_is_life_payment land we cannot afford is unusable (CanPayManaTapLife) -- so a payment that can avoid it does,
// and a cost whose ONLY payments kill us is unpayable: the cast is not made, the line plays on without it, and the
// search never scores a line that pays with our own death.
// SOUND (a dominance fold, not a heuristic): the damage is dealt during casting and the state-based check that
// follows (CR 704.5a, before the spell resolves and before anything it enables) ends the game in a loss -- the worst
// outcome -- so a payment that kills us is never better than not making it, and "do nothing" stays offered at every
// root. Refusing on the CURRENT life is valid at every later point of the same payment: an unarmed payment only lowers
// our life, and lethality is monotone in life (the floor stops applying below it, halving is life-independent).
// SCOPE. own_death_live && !dmg_events_armed: every deck without own death keeps life as bookkeeping (a tap cannot
// lose), and an armed deck (Prevent Damage) has its own rules-safety policy (PaymentPainSafe / PainAwarePay) -- both
// return false at the first test, byte-identical. Unarmed own-death decks that run a refusable damaging source, and so
// MOVE (a correctness fix, only at life <= the source's damage): Wild Pair (Ancient Tomb), Landfall Elementals
// (Waterlogged Grove), Vampires (Voldaren Estate's coloured mode -- see the next line).
// NOT refused: a source with a painless mode (a painland's separate {C}, Voldaren Estate's {C}) -- refusing the
// source would drop its free mode; its lethal COLOURED mode is not refused (a per-mode refusal is not built: the
// greedy's colour pick and the backtracker's mode branch would each need it; PROVISIONAL, disclosed). A life PAYMENT
// (Fiery Islet, Horizon lands modelled as tap_is_life_payment) is a cost, legal down to 0 (CR 119.4), and is left to
// CanPayManaTapLife, unchanged. The human pre-tap may still tap such a source (rules-legal; the human's choice).
// NOT refused either: a TRIGGERED pain source (City of Brass, tap_self_damage_is_trigger; Wild Pair 2d round-2 RISK 5,
// B6c). Its damage is a triggered ability that goes on the stack beside the spell's own cast triggers, in the order we
// choose (CR 603.3b), so a cast trigger that wins (lethal damage to the opponent) can resolve first: the tap is not
// provably a loss, and refusing it could make a winning line unfindable. Only a damage that is PART of the mana
// ability (Ancient Tomb, a painland, Grand Coliseum) is dealt during casting and checked by the state-based actions
// before any trigger is put on the stack (CR 117.5, 704.5a). So Blood Sun (City of Brass) no longer moves.
inline bool ManaTapRefusable(const CardParams& q)
{
    if (q.tap_self_damage <= 0 || q.tap_is_life_payment || q.tap_self_damage_is_trigger) { return false; }
    if (!q.tap_self_damage_any_mode)
    { for (Color c : q.produces) { if (c == Color::Colorless) { return false; } } }   // a painless {C} mode exists
    return true;
}
inline bool ManaTapKillsUs(const GameState& s, int ctrl, const CardDefinition& def)
{
    if (!s.own_death_live || s.dmg_events_armed) { return false; }
    const CardParams& q = def.params;
    if (!ManaTapRefusable(q)) { return false; }
    const int life = s.players[static_cast<std::size_t>(ctrl)].life;
    // Without a replacement stamp the funnel is the identity: lethal iff the printed damage reaches our life.
    if (!s.deck_has_damage_replacement && life > q.tap_self_damage) { return false; }
    const int dmg = EffectiveTapSelfDamage(s, def);   // Serra's Emissary on Land / Blood Sun -> 0
    if (dmg <= 0) { return false; }
    if (life + ReplacePlayerDamage(s, ctrl, dmg).life_delta > 0) { return false; }
    return !lifechange::LockedNow(s, ctrl);   // a locked total does not move, so nothing is lethal
}

// The most damage our untapped damaging (non-payment) sources can still deal us in this payment, doublers applied
// (an opposing Gisela; none in a goldfish) -- an upper bound, since halving and the floor only shrink it. Each source
// counts its EFFECTIVE damage (EffectiveTapSelfDamage: City of Brass under Blood Sun, a Tomb under an Emissary on Land
// deal 0; 2d round-2 NIT 6, B6c -- the printed sum opened the lethal zone where nothing could be refused). When
// `any_refusable` is given it reports whether one of those sources can be refused as lethal (ManaTapRefusable).
inline int UntappedTapDamagePotential(const GameState& s, int ctrl, bool* any_refusable = nullptr)
{
    int sum = 0;
    bool refusable = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl || p.tapped || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d == nullptr || d->params.tap_self_damage <= 0 || d->params.tap_is_life_payment) { continue; }
        const int dmg = EffectiveTapSelfDamage(s, *d);
        if (dmg <= 0) { continue; }
        sum += dmg;
        refusable = refusable || ManaTapRefusable(d->params);
    }
    if (sum > 0 && s.deck_has_damage_replacement)
    { sum <<= std::min(DamageReplacementProfileFor(s, ctrl).doublers, 8); }
    if (any_refusable != nullptr) { *any_refusable = refusable; }
    return sum;
}
// Can a tap still to come in this payment be refused as lethal (ManaTapKillsUs)? Only on an own-death unarmed deck
// with an untapped REFUSABLE damaging source, whose life is within reach of its untapped damaging sources (every one
// of them lowers the life the refusal reads). The backtracker's fail memo and the provider hold gate's supply proof
// read it: both assume a source's usability is a function of WHICH sources are tapped, and a lethal refusal reads
// life, which two tap orders can leave different (a painland's coloured vs {C} mode).
inline bool PaymentLethalTapPossible(const GameState& s, int ctrl)
{
    if (!s.own_death_live || s.dmg_events_armed) { return false; }
    bool refusable = false;
    const int pot = UntappedTapDamagePotential(s, ctrl, &refusable);
    return refusable && pot > 0 && s.players[static_cast<std::size_t>(ctrl)].life <= pot;
}
// THE MANA CACHE'S SELF-DAMAGE CONTEXT. A cached solve replays its OBSERVED self-damage (ManaCacheEntry::self_life) and,
// on an own-death deck, its payability depends on our life (ManaTapKillsUs). What both read beyond the source list:
// the replacement profile (Gisela halving, Elderscale's floor) and -- when the floor or own death makes it matter --
// the life total, clamped where it stops mattering: at life >= floor + potential + 1 no tap of this payment can hit
// the floor or kill us, so every such life solves identically (and the key partition at ordinary life totals is
// the historical one, relabelled). 0 -- nothing folded, keys unchanged -- on an armed board, on a deck with neither
// own death nor a replacement stamp, and on a board with no untapped damaging source. Own death reads life only through
// a REFUSABLE source (ManaTapKillsUs), so a board whose damaging sources are all triggered (City of Brass, B6c RISK 5)
// folds nothing for it: Blood Sun's keys are the historical ones again.
inline std::uint64_t PaymentSelfDamageContext(const GameState& s, int ctrl)
{
    if (s.dmg_events_armed || !(s.own_death_live || s.deck_has_damage_replacement)) { return 0; }
    bool refusable = false;
    const int pot = UntappedTapDamagePotential(s, ctrl, &refusable);
    if (pot <= 0) { return 0; }
    const bool death = s.own_death_live && refusable;
    if (!death && !s.deck_has_damage_replacement) { return 0; }
    const DamageReplacementProfile pr = DamageReplacementProfileFor(s, ctrl);
    const int halvers = DamageCantBePreventedNow(s) ? 0 : pr.halvers;
    std::uint64_t lw = 0;
    if (death || pr.floor_at > 0)
    {
        const int clamp = pr.floor_at + pot + 1;
        lw = static_cast<std::uint64_t>(std::clamp(s.players[static_cast<std::size_t>(ctrl)].life, -1, clamp) + 2);
    }
    return (0xB5ull << 56) | (static_cast<std::uint64_t>(std::min(pr.doublers, 15)) << 52)
         | (static_cast<std::uint64_t>(std::min(halvers, 15)) << 48)
         | (static_cast<std::uint64_t>(std::min(pr.floor_at, 255)) << 40) | (lw & 0xFFFFFFFFFFull);
}

// ApplyLifegainReplacements -- CR 616.1: the affected player orders the replacement effects, and
// taking Bilbo's +1 BEFORE Faithmender's doubling is always at least as good ((a+1)*2 > a*2+1).
// Several Faithmenders multiply (x4 for two). Armed-only; identity otherwise.
inline int ApplyLifegainReplacements(const GameState& s, int player, int amt)
{
    if (!s.dmg_events_armed || amt <= 0) { return amt; }
    long long plus = 0, mult = 1;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != player || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (!d) { continue; }
        plus += d->params.lifegain_plus;
        if (d->params.lifegain_multiplier > 1)
        { mult = std::min<long long>(mult * d->params.lifegain_multiplier, 1 << 20); }
    }
    const long long r = (static_cast<long long>(amt) + plus) * mult;
    return static_cast<int>(std::min<long long>(r, 1 << 24));
}

// Resolve queued lifegain events, then queued Manabarbs damage events, with an SBA check before
// anything and after every event. `ctrl` is the gaining / tapping player.
inline int DealDamageEvent(GameState& s, int src_ctrl, bool src_is_creature, bool combat,
                           int to_self, int to_opp, int to_creatures_total, const char* src,
                           int tamanoa_lki = -1,
                           const lifechange::LockSnapshot* simultaneous_life = nullptr,
                           int opponent_events = 1);

inline void ResolveQueued(GameState& s, int ctrl, const std::vector<int>& gains,
                          const std::vector<int>& barbs)
{
    if (SbaCheckpoint(s)) { return; }
    for (int g : gains)
    {
        GainLife(s, ctrl, g);
        if (SbaCheckpoint(s)) { return; }
    }
    for (int b : barbs)
    {
        DealDamageEvent(s, ctrl, /*src_is_creature=*/false, /*combat=*/false,
                        /*to_self=*/b, 0, 0, "Manabarbs");
        if (SbaCheckpoint(s)) { return; }
    }
}

// An ordinary gain trigger owns the source/controller that triggered. This
// local queue is also useful when an immediate replacement gain invokes a Well
// callback before the event's Tamanoa triggers are resolved.
struct GainTrigger
{
    Card source_lki;
    int controller = 0;
    int amount = 0;
};
inline std::vector<GainTrigger> CaptureTamanoaTriggers(const GameState& s, int controller, int amount)
{
    std::vector<GainTrigger> triggers;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != controller || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d && d->params.noncreature_damage_lifegain)
        { triggers.push_back({p.card, p.controller_index, amount}); }
    }
    return triggers;
}
inline void ResolveGainTriggers(GameState& s, const std::vector<GainTrigger>& triggers)
{
    if (SbaCheckpoint(s)) { return; }
    for (const GainTrigger& trigger : triggers)
    {
        // Do not require this source to remain on the battlefield, or use its
        // later controller. Replacements and prohibitions are live at resolution.
        GainLife(s, trigger.controller, trigger.amount);
        if (SbaCheckpoint(s)) { return; }
    }
}

// ONE damage EVENT from one source (CR 120): `to_self` to the source's controller, `to_opp` to the
// opponent, `to_creatures_total` summed over every creature it hit (the caller applied that part
// and ran its own creature SBAs). Purity prevents the controller's own NONCOMBAT share and gains
// that much instead (a replacement: it happens now, before the SBA check); the prevented share is
// NOT dealt, so it does not count toward Tamanoa. A NONCREATURE source then triggers every Tamanoa
// its controller controls ONCE for the event's TOTAL -- `tamanoa_lki` lets a sweeper pass the count
// from before its own creature damage (a Tamanoa killed by the event still triggers: leaves-the-
// battlefield look-back, CR 603.10a). Returns the damage actually dealt.
inline int DealDamageEvent(GameState& s, int src_ctrl, bool src_is_creature, bool combat,
                           int to_self, int to_opp, int to_creatures_total, const char* src,
                           int tamanoa_lki, const lifechange::LockSnapshot* simultaneous_life, int opponent_events)
{
    if (!s.dmg_events_armed) { return 0; }
    if (WonLocked(s) || s.ActivePlayer().life <= 0) { return 0; }   // the game is already over
    const int opp = 1 - src_ctrl;
    int dealt = to_creatures_total;
    int opponent_life_lost = 0;
    // Capture before Purity's immediate gain can invoke a callback. The old
    // integer sweeper look-back supplies only multiplicity; it cannot supply
    // departed-source LKI and remains a separately documented legacy boundary.
    std::vector<GainTrigger> gains;
    if (!src_is_creature)
    {
        if (tamanoa_lki >= 0)
        { for (int k = 0; k < tamanoa_lki; ++k) { gains.push_back({Card{}, src_ctrl, 0}); } }
        else { gains = CaptureTamanoaTriggers(s, src_ctrl, 0); }
    }
    if (to_self > 0)
    {
        if (!combat && !DamageCantBePreventedNow(s) && PurityProtects(s, src_ctrl))
        {
            GainLife(s, src_ctrl, to_self, simultaneous_life); // replacement in the same damage event
            Log(s, "lifegain", std::string("✚ Purity prevents ") + std::to_string(to_self)
                               + " damage from " + src);
        }
        else
        {
            // Gisela's half prevention / Elderscale's floor (identity on every other deck).
            const PlayerDamage r = ReplacePlayerDamage(s, src_ctrl, to_self);
            to_self = r.dealt;
            lifechange::ChangeNoEvents(s, src_ctrl, r.life_delta, simultaneous_life);
            if (to_self > 0)   // all of it prevented (Gisela halving 1): nothing was dealt
            {
                s.MarkPlayerDealtDamage(src_ctrl, to_self, combat);
                dealt += to_self;
                Log(s, "lifeloss", std::string("🩸 ") + src + " deals " + std::to_string(to_self)
                                   + " damage to you");
            }
        }
    }
    if (to_opp > 0)
    {
        opponent_life_lost = -lifechange::ChangeNoEvents(s, opp, -to_opp, simultaneous_life);
        if (opponent_life_lost > 0) { s.opponent_lost_life_this_turn = true; }
        s.MarkPlayerDealtDamage(opp, to_opp, combat);
        dealt += to_opp;
    }
    if (!src_is_creature && dealt > 0)
    {
        const int t = static_cast<int>(gains.size());
        for (GainTrigger& trigger : gains) { trigger.amount = dealt; }
        // Logged only if the controller survived the event's own damage (the SBA below runs before
        // the triggers resolve; a trigger that never resolves is not a gain to report).
        if (t > 0 && s.players[src_ctrl].life > 0)
        {
            Log(s, "lifegain", std::string("✚ Tamanoa: ") + src + " dealt " + std::to_string(dealt)
                               + (t > 1 ? " -- " + std::to_string(t) + " triggers" : std::string()));
        }
    }
    if (dealt > 0) { ResolveGainTriggers(s, gains); }
    else { (void)SbaCheckpoint(s); }
    // Exquisite Blood observes actual life lost. A life lock does not prevent the damage above.
    // Its trigger resolves
    // after the SBA check that follows the event (we may have died to the event's own `to_self` share),
    // so it waits for ResolveQueued's checkpoints; an over game (either side) resolves nothing.
    if (opponent_life_lost > 0 && s.deck_has_opp_loss_lifegain && !SbaCheckpoint(s))
    {
        const int events = std::max(1, opponent_events);
        for (int event = 0; event < events; ++event)
        { FireOppLifeLossWatchers(s, opp, opponent_life_lost / events); }
    }
    return dealt;
}

// Turn every mana_tap_mark on the board into its triggers and resolve them (see THE MODEL, step 2).
// Idempotent: a board with no marks is a no-op, so a redundant flush (the backstops) costs one scan.
// FLOATED PAIN (MTG_PD_FLOAT_FLUSH, default ON; =0 = a payment's pain is ONE batch). Mana-clean gate,
// Prevent Damage, seed 30026406 T5: life 5, Tamanoa + Vito out, plan {Beseech the Queen, Rolling
// Earthquake X=1}. The only Beseech payment that leaves {1}{R} for the Quake is Tarnished Citadel:B (3)
// + Reflecting Pool:B + Ancient Tomb:CC (2): 5 pain, which the batch model reads as LETHAL (the SBA
// runs before any Tamanoa gain). But a mana ability can be activated whenever we hold priority
// (CR 605.3a) and its mana stays in the pool until the step ends (CR 500.4), so a player taps the Tomb
// (5 -> 3), lets the Tamanoa trigger resolve (-> 5, Vito drains 2), taps the Citadel (-> 2), lets that
// one resolve (-> 5), and only then casts with the floating mana. With a Tamanoa out every tap is paid
// back before the next, so only the largest SINGLE tap has to fit under our life (the same per-event
// rule CastTriggerBill already applies to cast triggers). The engine pays every armed payment while
// holding priority (casts and activations; no resolution-time mana payment in an armed deck).
// The realisation is only ever DIFFERENT where the batch would kill us: otherwise the same gains,
// drains and barbs resolve with the same totals (an opponent dying earlier is the same win).
inline bool FloatFlushEnabled()
{
    static const bool v = EnvOn("MTG_PD_FLOAT_FLUSH", true);   // DEFAULT ON; =0 = one batch
    return heurarm::Flag(heurarm::PD_FLOAT_FLUSH, v);
}

inline void FlushDamageEvents(GameState& s)
{
    if (!s.dmg_events_armed) { return; }
    const int ctrl = s.active_player_index;
    int barb_amt[16];
    const int nbarb = ManabarbsAmounts(s, barb_amt, 16);
    const int tam   = CountTamanoa(s, ctrl);
    // FLOATED PAIN (above): the batch would kill us, a Tamanoa pays each tap back, and the taps can be
    // re-sequenced one at a time, smallest first (life never falls between taps, so smallest-first is
    // as good as any order). Undo the recorded pain, then resolve tap by tap: pain, SBA, its gains,
    // its barbs.
    if (tam > 0 && s.players[ctrl].life <= 0 && s.players[ctrl].life > kLostLife && !WonLocked(s)
        && FloatFlushEnabled())
    {
        struct Ev { int pain; int life_loss; bool prevented; bool land; };
        std::vector<Ev> evs;
        int undo = 0;
        bool ok = true;
        for (const Permanent& p : s.battlefield)
        {
            if (p.mana_tap_mark == 0) { continue; }
            const CardDefinition* d = Def(p);
            if (d && d->params.tap_is_life_payment) { ok = false; break; }   // a cost, not a damage event
            const std::uint8_t m = p.mana_tap_mark;
            const int pain = m >> kMarkPainShift;
            const bool prev = (m & kMarkPrevented) != 0;
            // Reordering taps on only the final board cannot reproduce a lock
            // changing during payment. Keep the ordinary post-cost batch there.
            if (prev || p.mana_tap_life_loss != pain) { ok = false; break; }
            undo += p.mana_tap_life_loss;
            evs.push_back({ pain, p.mana_tap_life_loss, prev,
                            (m & kMarkLand) && p.controller_index == ctrl });
        }
        if (ok && s.players[ctrl].life + undo > 0)
        {
            for (Permanent& p : s.battlefield) { p.mana_tap_mark = 0; p.mana_tap_life_loss = 0; }
            std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b)
                             { return (a.prevented ? 0 : a.pain) < (b.prevented ? 0 : b.pain); });
            s.players[ctrl].life += undo;
            if (g_play_event_sink != nullptr && !TapSpeculatingNow())
            {
                EmitPlayEvent(s.turn_number, "trigger", "⚡ Tamanoa x" + std::to_string(tam)
                              + ": mana floated one tap at a time, each trigger resolved before the next (CR 605.3a)");
            }
            std::vector<int> g, b;
            for (const Ev& e : evs)
            {
                g.clear(); b.clear();
                if (e.pain > 0)
                {
                    if (e.prevented) { g.push_back(e.pain); }
                    else
                    {
                        // Historical rollback/replay, not a new life-change event.
                        s.players[ctrl].life -= e.life_loss;
                        for (int k = 0; k < tam; ++k) { g.push_back(e.pain); }
                    }
                }
                if (e.land) { for (int k = 0; k < nbarb; ++k) { b.push_back(barb_amt[k]); } }
                ResolveQueued(s, ctrl, g, b);   // SBA first, then the gains, then the barbs
                if (SbaCheckpoint(s)) { return; }
            }
            return;
        }
    }
    std::vector<int> gains, barbs;
    bool any = false;
    int prevented = 0, pain_events = 0, land_taps = 0;
    for (Permanent& p : s.battlefield)
    {
        if (p.mana_tap_mark == 0) { continue; }
        any = true;
        const std::uint8_t m = p.mana_tap_mark;
        p.mana_tap_mark = 0;
        p.mana_tap_life_loss = 0;
        const int pain = m >> kMarkPainShift;
        if (pain > 0)
        {
            if (m & kMarkPrevented) { gains.push_back(pain); ++prevented; }
            else { for (int k = 0; k < tam; ++k) { gains.push_back(pain); } ++pain_events; }
        }
        if ((m & kMarkLand) && p.controller_index == ctrl)
        {
            ++land_taps;
            for (int k = 0; k < nbarb; ++k) { barbs.push_back(barb_amt[k]); }
        }
    }
    if (!any) { return; }
    // The payment's own pain is checked FIRST (the Tamanoa ruling): a payment that took us to 0 loses
    // here, and its triggers never resolve -- so they must not be LOGGED either (sweep gi9's event log
    // printed the Tamanoa line above the LOSE line although no gain was applied). ResolveQueued would
    // make the same check first; hoisting it only changes what is written.
    if (SbaCheckpoint(s)) { return; }
    if (g_play_event_sink != nullptr && !TapSpeculatingNow() && (!gains.empty() || !barbs.empty()))
    {
        std::string t;
        if (pain_events > 0 && tam > 0)
        { t += "Tamanoa x" + std::to_string(tam) + " on " + std::to_string(pain_events) + " pain tap(s)"; }
        if (prevented > 0) { t += (t.empty() ? "" : "; ") + std::string("Purity prevented ") + std::to_string(prevented) + " pain tap(s)"; }
        if (!barbs.empty()) { t += (t.empty() ? "" : "; ") + std::string("Manabarbs x") + std::to_string(nbarb) + " on " + std::to_string(land_taps) + " land tap(s)"; }
        EmitPlayEvent(s.turn_number, "trigger", "⚡ " + t);
    }
    ResolveQueued(s, ctrl, gains, barbs);
}

// A decision-boundary BACKSTOP: flush anything a flush site missed. Under MTG_DMG_EVENT_VERIFY a
// backstop that finds work reports it -- that is a missing flush site (the triggers resolved late).
inline void BackstopFlush(GameState& s, const char* site)
{
    if (!s.dmg_events_armed) { return; }
    if (VerifyOn())
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.mana_tap_mark != 0 || p.mana_tap_life_loss != 0)
            {
                std::fprintf(stderr, "[dmg-event-verify] UNFLUSHED mark on %s at %s (turn %d)\n",
                             p.card.m_name.str().c_str(), site, s.turn_number);
                std::abort();
            }
        }
    }
    FlushDamageEvents(s);
}

// Does this deck have a GAIN ENGINE for our own damage right now: Purity (the damage becomes
// lifegain outright) or a Tamanoa (it is paid back, and more with a Faithmender)? The default the
// PreventDamageProvider answers DecisionProvider::SelfDamageUseful with.
inline bool SelfDamageGainEngine(const GameState& s, int ctrl)
{
    if (!s.dmg_events_armed) { return false; }
    return PurityProtects(s, ctrl) || CountTamanoa(s, ctrl) > 0;
}

// The subset enumerators' "a plan that kills us via its own cast triggers cannot win" bill
// (Eidolon / Spellshock). Unarmed: the plain SUM (byte-identical to the historical test). Armed, it
// is exact per EVENT: each trigger is its own damage event with an SBA check before its gain, so
// with Purity out nothing lands at all, and with a Tamanoa out every hit is paid back before the
// next one -- only the largest SINGLE hit has to fit under our life. (Optimistic only if the plan
// itself kills the Tamanoa mid-line; the own-death machinery still scores that line correctly.)
inline int CastTriggerBill(const GameState& s, int sum, int max_single)
{
    const int ctrl = s.active_player_index;
    if (lifechange::LockedNow(s, ctrl)) { return 0; }
    if (!s.dmg_events_armed) { return sum; }
    if (PurityProtects(s, ctrl)) { return 0; }
    return CountTamanoa(s, ctrl) > 0 ? max_single : sum;
}

// Does the FIRST land we tap for mana this payment kill us? Manabarbs ("whenever a player taps a
// land for mana, deals 1 damage to that player", ANY controller's copy) resolves each instance as its
// own damage event with an SBA check before its Tamanoa gain -- so with a Tamanoa out the first 1-point
// hit must fit under our life, and without one every instance of that one tap lands first. The land's
// own pain is ignored (a painless {C} mode may exist), so this is a LOWER bound on the bill: true
// means certain death on the first tap, never a guess. Purity prevents it all. A non-land mana source
// we control (a dork, a rock) could pay without tapping a land, so any untapped one voids the claim.
// Floating mana is the caller's to net out. Armed boards only.
inline bool FirstLandTapKills(const GameState& s, int ctrl)
{
    if (!s.dmg_events_armed || PurityProtects(s, ctrl)
        || lifechange::LockedNow(s, ctrl)) { return false; }
    int amts[16];
    const int n = ManabarbsAmounts(s, amts, 16);
    if (n == 0) { return false; }
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl || p.tapped || p.card.IsLand()) { continue; }
        const CardDefinition* d = Def(p);
        if (d && !d->params.produces.empty()) { return false; }
    }
    int bill = 0, first = 0;
    for (int i = 0; i < n; ++i) { bill += amts[i]; first = std::max(first, amts[i]); }
    return (CountTamanoa(s, ctrl) > 0 ? first : bill) >= s.players[ctrl].life;
}

// RULES SAFETY of paying with pain, for a whole payment: even if EVERY pain land we can still tap in
// this payment were tapped in its damaging mode, the pain alone must not take us to 0 before the
// Tamanoa triggers resolve (the SBA runs first). Purity makes it always safe. Evaluated on the
// START-OF-PAYMENT state reconstructed from the marks (life + pain already recorded; lands untapped
// or tapped by this payment), so the answer cannot flip mid-payment -- which is what lets the mana
// cache key it (SpellEffects.cpp) and keeps the greedy and the backtracker agreeing tap by tap.
inline bool PaymentPainSafe(const GameState& s, int ctrl)
{
    if (PurityProtects(s, ctrl)) { return true; }
    if (lifechange::LockedNow(s, ctrl)) { return s.players[ctrl].life > 0; }
    int life0 = s.players[ctrl].life;
    int potential = 0, largest = 0;
    bool float_history_ok = true;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl) { continue; }
        life0 += p.mana_tap_life_loss;
        // Past taps contribute their historical life result; only an untapped
        // source can still add a future damage event in this payment.
        potential += p.mana_tap_life_loss;
        largest = std::max(largest, p.mana_tap_life_loss);
        if ((p.mana_tap_mark & kMarkPrevented)
            || p.mana_tap_life_loss != (p.mana_tap_mark >> kMarkPainShift))
        { float_history_ok = false; }
        if (p.tapped) { continue; }
        const CardDefinition* d = Def(p);
        const int sd = d ? EffectiveTapSelfDamage(s, *d) : 0;   // G5: City of Brass's ping is gone under Blood Sun
        if (sd > 0)
        {
            potential += sd;
            largest = std::max(largest, sd);
        }
    }
    // FLOATED PAIN (FloatFlushEnabled): with a Tamanoa out each tap is its own event, paid back before
    // the next, so only the largest single tap has to fit (FlushDamageEvents realises it that way).
    if (float_history_ok && FloatFlushEnabled() && CountTamanoa(s, ctrl) > 0)
    { return life0 - largest > 0; }
    return life0 - potential > 0;
}

// ---- PAIN-AWARE PAYMENT (MTG_PD_PAIN_PAY, default ON; claude-play sweep 2026-09-27) ----
//
// WHY. Both payers (the per-pip greedy in TapForCostSharedOnce and the backtracker) choose WHICH
// source pays WHICH pip without looking at pain: the greedy picks by ManaSourceRank and the DFS
// returns its FIRST solution. The historical {C}-mode hoist / PayWithPain only ever decided the
// MODE of a painland on a GENERIC pip. A COLOURED pip went to whatever source came first, so:
//   * sweep gi9 (SEVERE): at 5 life with Tamanoa + Vito out, Dina {B}{G} was paid by two Tarnished
//     Citadels in their coloured mode (3 + 3 = 6 >= 5) -- the SBA killed us before the Tamanoa
//     gains, with a painless Reflecting Pool untapped;
//   * sweep gi2: with no gain engine, the {W} pip went on Battlefield Forge (1) and the generic on
//     City of Brass (1) where City-for-{W} + Forge {C} costs 1 -- a life wasted per payment.
// THE POLICY (the engine owns the rules-safety half, the provider the judgement half):
//   (a) SAFETY: a payment never kills us by its own pain (and, without a Tamanoa to pay each barb
//       back, its Manabarbs hits) when a survivable assignment exists. If EVERY assignment is
//       lethal the payment is still made -- the plan is a suicide, which the self-lethal guard and
//       leafeval::kOwnDeath already own -- except in the whole-turn BATCH prepay, which declines
//       instead so the per-cast path (a flush, i.e. the Tamanoa gains, between casts) can try.
//   (b) pain HARMFUL (SelfDamageUseful false): the MINIMUM-damage assignment, damage = pain + the
//       Manabarbs hits of the lands tapped (no Tamanoa, so every barb lands).
//   (c) pain USEFUL (a gain engine): the damaging mode first (the old PayWithPain order), bounded
//       by (a) -- previously PayWithPain refused pain outright whenever the WHOLE board's potential
//       pain could reach 0, and even then left coloured pips unguarded.
// MECHANISM. A thread_local damage CAP that both payers honour: the greedy's success is rejected
// when over it (it then falls to the backtracker, exactly like a greedy that strands), and the
// backtracker's activate() prunes a tap that crosses it (its fail memo keys the damage so far, so
// a prune can never be replayed onto a state that had room). The policy runs the payment under a
// cap: once for (c); for (b) a descending sequence -- pay, then demand strictly less damage until
// that fails, keep the last success (usually ONE extra, failing attempt: the greedy is often already
// minimal). Manabarbs timing needs nothing special: the marks are flushed when the payment COMMITS,
// before the spell resolves, so lands tapped to PAY for Manabarbs never see it on the battlefield.
// GATED to dmg_events_armed (every other deck byte-identical). The same cap would help any painland
// deck (EDF, Angels...) -- a follow-up question for the user, deliberately not extended here.
inline bool PainPayEnabled()
{
    static const bool v = EnvOn("MTG_PD_PAIN_PAY", true);
    return heurarm::Flag(heurarm::PD_PAIN_PAY, v);
}

// EXACT rest-of-line check (TapForCostSharedOnce's `line_ok`, read by PainAwarePay's harmful mode
// below). DEFAULT ON; =0 restores the legacy check: the plan-total estimate of what is owed, tested
// for per-colour PRESENCE. claude-play sweep s61001 T5 (2026-10-08), plan "Rolling Earthquake X=2,
// Tamanoa": the X spell keeps the batch prepay out (PP_XSPELL), the Quake's minimum-damage payment
// took Pool / Coliseum / Forge and left Ancient Tomb ({C}{C}) + City of Brass, and the presence test
// read Tamanoa's {R}{G}{W} as payable -- it credits an any-colour source's yield to EVERY colour (and
// counts every untapped permanent, a Vito or a Spellshock, as a generic mana) -- so the historical
// assignment (Tomb + Forge {R}, which pays both) was never tried and Tamanoa was silently dropped.
// ON, two halves (both in the lambda):
//   SUPPLY -- the remaining mana sources must cover the line's mana value and be ASSIGNABLE to its
//     coloured pips (ColorFeasibility::PayablePips, the adopted MTG_COLOR_EXACT matcher), on top of
//     the presence test: it can only turn "payable" into "strands".
//   DEMAND -- what is owed is the line's live unpaid hold (g_line_unpaid_cost) minus this cast,
//     capped by the old estimate, which still counted the casts already paid: on a line's last cast
//     it demanded them again. With an exact supply test that phantom was 966 of the 1,020 payments
//     flagged in 60 PD games, 366 of which then took the more painful historical assignment for
//     nothing. It can only lower the demand.
// Only Prevent Damage reaches it (dmg_events_armed; the harmful-mode exact-floor branch with a
// multi-cast plan in scope).
inline bool LineOkExactEnabled()
{
    static const bool v = EnvOn("MTG_PD_LINE_OK_EXACT", true);
    return heurarm::Flag(heurarm::PD_LINE_OK_EXACT, v);
}

// BATCH TIMING (TurnSolver::BatchPrepayMainCasts, PdBatchTimingDominated). DEFAULT ON; =0 restores
// the whole-turn prepay on every multi-cast plan. The batch taps for the WHOLE plan before its first
// cast resolves, so the pain of a later cast's share is dealt while an earlier cast that grows the
// damage -> lifegain -> drain chain (a Tamanoa, a Vito / Dina once a Tamanoa is out, a Faithmender...)
// is still on the stack. Legal (mana abilities may be activated in advance) but strictly dominated by
// the plan's own sequential realisation -- each spell paid during its casting (CR 601.2g-h), i.e.
// after the ones before it resolved: claude-play sweep s61005 T5 "Tamanoa, Vito" (Dina out) lost every
// trigger, 11 -> 6 / opp 18 against 9 / 16; s61013 T4 "Vito, Dina" (Tamanoa out) opp 20 against 19,
// and the autonomous search's own T5 kill there landed at exactly 0. ON, the batch DECLINES such a
// plan (PP_PD_TIMING) and its casts pay one at a time -- the per-cast pain-aware payer, whose
// rest-of-line check is exact (LineOkExactEnabled). Decided by the chain alone and independent of the
// apply's cast order (PdBatchTimingDominated, TurnSolver.cpp): every cast that stays must be MONOTONE
// for the chain (anything but a Purity or a Manabarbs, which can make a later tap worth less), one of
// them must make a pain event worth strictly more by itself, and two casts must pay mana -- then paying
// one at a time is never worse in any realised order, and better unless that cast is realised last.
// Shared by the executor and the rollout (one function), so lockstep holds by construction.
inline bool BatchTimingEnabled()
{
    static const bool v = EnvOn("MTG_PD_BATCH_TIMING", true);
    return heurarm::Flag(heurarm::PD_BATCH_TIMING, v);
}
// ...and a Manabarbs in the batch is MONOTONE once a gain engine is on the board (PdBatchTimingDominated): a barb
// hit is then worth >= 0 to both life totals, so it no longer keeps the batch. Mana-clean item 10 (Prevent Damage
// {Manabarbs + Dina} ORACLE-GAP). DEFAULT ON; =0 restores "a Manabarbs keeps the batch".
inline bool BatchBarbsEnabled()
{
    static const bool v = EnvOn("MTG_PD_BATCH_BARBS", true);
    return heurarm::Flag(heurarm::PD_BATCH_BARBS, v);
}

// PAIN DEFERRAL'S PAYABILITY TEST treats {C} as generic (CapabilityCovers, via PainDeferQuery).
// DEFAULT ON; =0 restores the WUBRG + C superset test. A source's {C} mode can pay only a {C} PIP
// or a generic one, and generic is already compared by yield -- so while nothing this turn carries a
// {C} pip, demanding that a deferred payment's leftovers can still make {C} rejects deferrals for a
// colour no cost asks for. Claude-play sweep s61013 T4 (also s61008 T4, s61011 T5): Vito {2}{B} with
// Tamanoa out, the deferral's Reflecting Pool {B} + Ancient Tomb (City of Brass held for after Vito
// resolves) was refused because the Pool -- reflecting Tomb / Brushland -- can make {C} and City
// cannot; the pain-first payment spent City before Vito existed, one drain lost. The bit is dropped
// only when no {C} pip is live: none in hand, none in the wishable sideboard, none in the line's
// unpaid hold, no {C}-pip activation on our battlefield (CardHasColorlessPipActivation).
inline bool DeferCGenericEnabled()
{
    static const bool v = EnvOn("MTG_PD_DEFER_C_GENERIC", true);
    return heurarm::Flag(heurarm::PD_DEFER_C_GENERIC, v);
}

struct PayDmgCap
{
    bool live       = false;     // a policy is running this payment (nested payers just enforce)
    int  cap        = 1 << 30;   // absolute PaymentDamage bound (kNoCap = unbounded)
    bool barbs      = false;     // count Manabarbs hits (no Tamanoa to pay each back)
    bool pain_first = false;     // the damaging mode first (PayWithPain while live)
    int  barb_total = 0;         // sum of every Manabarbs instance (constant within a payment)
};
constexpr int kNoCap = 1 << 30;
inline thread_local PayDmgCap t_pay_cap;
// A proven damage FLOOR for a payment (SpellEffects.h PaymentDamageFloor): `exact` on a simple
// board, where `hold` also names every modelled source OUTSIDE the chosen minimum assignment.
struct PayFloor { int floor = 0; bool exact = false; std::uint64_t hold = 0; };
// The sources the payer's CURRENT attempt must leave untapped (OR'ed into its reservation mask by
// the attempt callbacks) -- how the policy realises the floor's chosen assignment. 0 otherwise.
inline thread_local std::uint64_t t_pay_hold = 0;
// The backtracker's RUNNING PaymentDamage while a cap is live: seeded once per top-level solve and
// moved by each tap's mark delta (TapDamageDelta), so the per-node cap test and the fail-memo key
// are O(1) instead of a board scan per DFS node (measured: the scan was 15% of a payment-bound
// game's self-time on the first cut).
inline thread_local int t_bt_dmg = 0;
// What one tap added to PaymentDamage, from its mark before and after (Purity never reaches here:
// the policy passes a Purity board straight through, so no live-cap mark is ever `prevented`).
inline int TapDamageDelta(std::uint8_t before, std::uint8_t after)
{
    int d = (after >> kMarkPainShift) - (before >> kMarkPainShift);
    if (t_pay_cap.barbs && (after & kMarkLand) && !(before & kMarkLand)) { d += t_pay_cap.barb_total; }
    return d;
}

// Damage THIS payment has dealt us so far, read off the marks it recorded (so it rides every
// payment rollback for free): unprevented pain, plus -- when `barbs` -- every Manabarbs hit each of
// our marked land taps will take at the flush.
inline int PaymentDamage(const GameState& s, int ctrl, bool barbs)
{
    int barb = 0;
    if (barbs)
    {
        int amts[16];
        const int n = ManabarbsAmounts(s, amts, 16);
        for (int i = 0; i < n; ++i) { barb += amts[i]; }
    }
    int d = 0;
    for (const Permanent& p : s.battlefield)
    {
        const std::uint8_t m = p.mana_tap_mark;
        if (m == 0 || p.controller_index != ctrl) { continue; }
        if (!(m & kMarkPrevented)) { d += m >> kMarkPainShift; }
        if (m & kMarkLand) { d += barb; }
    }
    return d;
}

// Is the running payment over its cap? One scan; false (free) whenever no cap is set.
inline bool PaymentOverCap(const GameState& s, int ctrl)
{
    if (!t_pay_cap.live || t_pay_cap.cap >= kNoCap) { return false; }
    return PaymentDamage(s, ctrl, t_pay_cap.barbs) > t_pay_cap.cap;
}

// The cap as a KEY component (mana cache, fail memo): what the rest of this solve may still spend,
// clamped; 0xFF = unbounded. A solve is a function of this, never of the absolute cap.
inline std::uint64_t PaymentCapKey(const GameState& s, int ctrl, const int* dmg_now = nullptr)
{
    if (!t_pay_cap.live) { return 0; }
    std::uint64_t k = 0x100 | (t_pay_cap.barbs ? 0x200 : 0) | (t_pay_cap.pain_first ? 0x400 : 0);
    if (t_pay_cap.cap >= kNoCap) { return k | 0xFF; }
    const int room = t_pay_cap.cap - (dmg_now ? *dmg_now : PaymentDamage(s, ctrl, t_pay_cap.barbs));
    return k | static_cast<std::uint64_t>(std::clamp(room, -1, 254) + 1);
}

// THE payment-mode question: should a generic pip on a painland take the DAMAGING coloured mode?
// The provider decides whether our damage is useful (a judgement, provider-owned); the engine adds
// the rules-safety bound. Armed-only; false for every other deck without asking anything. While a
// pain-aware policy runs the payment, the policy's cap IS the safety bound, so its own choice is
// returned (the whole-board PaymentPainSafe test would forbid pain that the cap proves survivable).
inline bool PayWithPain(const GameState& s, int ctrl)
{
    if (!s.dmg_events_armed) { return false; }
    if (t_pay_cap.live) { return t_pay_cap.pain_first; }
    return ResolveProvider(s).SelfDamageUseful(s, ctrl) && PaymentPainSafe(s, ctrl);
}

// Everything a payment attempt can change, for the policy's retries. A full battlefield copy (not
// PermPaySnap) because a SUCCESSFUL attempt may have sacrificed a pay-sac source; armed boards only.
struct PayAttemptSnap
{
    std::vector<Permanent> bf;
    std::vector<Card>      gy;
    ManaPool fm, fcm, fbm, av;   // general, creature-only and big-spell-only floats
    int  fhc = 0;                // Generator Servant's haste tag (a subset count of fm.colorless)
    GameState::PrepayWildTrue pwt;   // MTG_PREPAY_WILD_TRUE record (restored with the float)
    int  life_a = 0, life_o = 0, energy = 0;
    bool oll = false;
    decltype(GameState::player_dealt_damage_this_turn) pdd{};   // Needle Drop's damaged-this-turn bits ride with oll
    void Take(const GameState& s, const ManaPool* available)
    {
        const int a = s.active_player_index;
        bf = s.battlefield; gy = s.players[a].graveyard; fm = s.floating_mana;
        fcm = s.floating_creature_mana; fbm = s.floating_bigspell_mana; fhc = s.floating_haste_c;
        pwt = s.prepay_wild_true;
        if (available) { av = *available; }
        life_a = s.players[a].life; life_o = s.players[1 - a].life;
        energy = s.players[a].energy_counters; oll = s.opponent_lost_life_this_turn;
        pdd = s.player_dealt_damage_this_turn;
    }
    void Restore(GameState& s, ManaPool* available) const
    {
        const int a = s.active_player_index;
        s.battlefield = bf; s.players[a].graveyard = gy; s.floating_mana = fm;
        s.floating_creature_mana = fcm; s.floating_bigspell_mana = fbm; s.floating_haste_c = fhc;
        s.prepay_wild_true = pwt;
        if (available) { *available = av; }
        s.players[a].life = life_a; s.players[1 - a].life = life_o;
        s.players[a].energy_counters = energy; s.opponent_lost_life_this_turn = oll;
        s.player_dealt_damage_this_turn = pdd;
    }
};

// Run `attempt` (a whole payment: returns payable, leaves the paid state) under the policy above.
// `allow_lethal`: may the policy fall back to a LETHAL assignment when no survivable one exists?
// Only the LAST resort may -- the per-cast payer's unrestricted attempt. The whole-turn prepay and a
// per-cast HELD attempt (a reservation mask) decline instead, so the caller's next rung (per-cast
// payment / the unrestricted attempt) can still find a survivable one. Pass-through
// -- byte-identical, one branch -- when unarmed, lever off, already inside a policy, won-locked, or
// under Purity (no damage can land, so every assignment is equally safe and the order is kept).
// `lower_bound` (harmful mode only): a proven floor on any assignment's damage for this cost
// (PaymentDamageLowerBound, SpellEffects.h). The descending search stops the moment it reaches it,
// so the common case -- the first assignment is already at the floor -- costs no extra attempt, and
// only a payment whose minimum sits ABOVE the floor pays for a failing (exhaustive) attempt.
// MTG_PD_PAY_STATS=1 (diagnostic, default OFF): how often each branch of the policy runs, printed
// at exit -- the instrument for its cost (every extra attempt is a payment solve).
namespace paystats
{
inline bool On() { static const bool v = EnvOn("MTG_PD_PAY_STATS"); return v; }
enum { kPolicy, kUseful, kUsefulSkip, kUsefulFail, kHarm, kHarmFirstOk, kHarmAtFloor, kExactRetry,
       kExactRetryFail, kDescRetry, kDescFail, kDeferLive, kDeferSame, kDeferTried, kDeferKept,
       kDeferRejected, kLineStrand, kLineRepaired, kQOffGate, kQOffHazard, kQSame, kQNotExact, kDeferNoPred,
       kDeferNoCover, kN };
inline std::atomic<std::uint64_t>* C()
{
    static std::atomic<std::uint64_t> c[kN];
    static struct Dump
    {
        ~Dump()
        {
            if (!On()) { return; }
            static const char* names[kN] = { "policy", "useful", "useful_skip(lethal floor)",
                "useful_capped_fail", "harmful", "harm_first_ok", "harm_at_floor", "exact_retry",
                "exact_retry_fail", "desc_retry", "desc_fail", "defer_live", "defer_same",
                "defer_tried", "defer_kept", "defer_rejected", "useful_line_strand", "useful_line_repaired", "q_off_gate", "q_off_hazard", "q_same_chain",
                "q_not_exact", "defer_no_pred", "defer_no_cover" };
            std::fprintf(stderr, "[pd-pay-stats]");
            for (int i = 0; i < kN; ++i)
            { std::fprintf(stderr, " %s=%llu", names[i], (unsigned long long)C()[i].load()); }
            std::fprintf(stderr, "\n");
        }
    } dump;
    return c;
}
inline void Inc(int k) { if (On()) { C()[k].fetch_add(1, std::memory_order_relaxed); } }
}   // namespace paystats

// ---- PAIN DEFERRAL (MTG_PD_PAIN_DEFER, default ON; USER report 2026-10-08) ------------------------
//
// THE DEFECT. references/Prevent_Damage/claude_s11_gi10.json, T5: Tamanoa + Vito out, Rhox Faithmender
// ({3}{W}) cast off Brushland x2, Grand Coliseum, Tarnished Citadel and Reflecting Pool. The useful-mode
// payer (damaging mode first, above) tapped Brushland {W} + Brushland {G} + Coliseum {W} + Citadel {W}
// (1+1+1+3 = 6 pain, Vito drains 6) and left the painless Reflecting Pool -- which the end-of-main-1
// sweep (TapPainSourcesIfUseful) can do nothing with. The user tapped Pool + Coliseum + both Brushlands
// (3 pain, drains 3) and kept the Citadel, which the sweep then tapped AFTER Rhox had resolved: 3 damage
// -> Tamanoa gains 3, doubled to 6 -> Vito drains 6. 9 against 6. The payer was not avoiding pain; it
// spent the biggest pain BEFORE the lifegain doubler it was paying for could double it.
//
// THE RULE. Every land we control is tapped exactly once this main phase -- by a payment, or by the
// sweep at the end of main 1 (which taps every untapped land whose tap is worth anything) -- so the
// payment does not decide WHETHER a land's pain (and its Manabarbs hits) happens, only WHEN. Everything
// a damage event is worth is monotone in the damage->lifegain->drain chain on the board (Tamanoa count,
// Purity, Faithmender doubling, Bilbo's +1, Vito's "that much", Dina's per-event drain, Manabarbs
// instances: GainChain below). So when the spell(s) a payment funds will ADD to that chain on
// resolution, a land's events are worth at least as much after it as before, and the best payment is
// the one that spends least of that future value now: minimise, over the sources it taps,
// Later(source) - Now(source, mode), where Later is the sweep tap's value on the post-resolution chain
// and Now the tap's value on the current one. An exact DP on a simple board (PaymentDeferralDP,
// SpellEffects.h) proposes that assignment; the payer realises it by holding every other source.
//
// WHY IT IS SAFE TO TAKE (and when it is not taken). It is adopted only if it is no worse than the
// pain-first payment in EVERY respect we can measure, checked on the REALISED taps of both:
//   * VALUE: the opponent's total life loss AND our own life total, each summed over this payment's
//     taps (Now) plus the sweep of what it leaves (Later), are both >= the pain-first payment's, one
//     strictly. Nothing is traded: a strictly worse opponent total, or less life, keeps the old payment.
//   * PAYABILITY: what the deferred payment leaves untapped can produce everything the pain-first
//     payment's leftovers could (a colour-superset matching, CapabilityCovers) -- so no later cast of
//     the line, and no payability probe of the enumerator, loses a payment it had.
//   * SAFETY: only when the whole board's pain potential cannot take us to 0 (PaymentPainSafe -- the
//     branch this lives in), so every later payment and every sweep tap of a held land is survivable.
//   * TIMING (PainDeferQuery's gates): the sweep that realises Later must follow -- the PRE-combat main of
//     a deck with no second main (PD's default; a searched second main has no sweep after it) -- and the
//     plan must not damage, destroy or sacrifice our own permanents before it (PlanTraits::
//     own_board_hazard: a Pyrohemia ping, a Rolling Earthquake, a sac outlet could shrink the chain
//     between the payment and the sweep, and then Later is not guaranteed).
// A pending amplifier comes from the spell being paid for (PayingSpellCard, the per-cast payer) or
// from the whole-turn batch's casts (PendingCastsScope, BatchPrepayMainCasts). Nothing pending, or a
// board the DP cannot solve exactly, is the historical payment, byte-identical.
// SCOPE: the USEFUL branch only (a gain engine already out). Casting the FIRST Tamanoa (harmful mode,
// minimum damage) has the same timing question for its generic pips, but there the old payment's
// lower pain is a real trade against later value, not a dominance -- not extended.
// MANABARBS: "tap a land rather than a non-land source" is NOT a preference this rule (or any) should
// add while a sweep follows: the sweep taps every untapped land for its Manabarbs hits anyway, so
// which source pays changes nothing -- except under a PENDING Manabarbs, where the post-resolution hits
// make every held land worth more, and the DP then pays with the fewest land taps (an Ancient Tomb's
// {C}{C} over two lands, a non-land source over a land). That falls out of the same Later - Now.
// REPLAY: references recorded before this rule carry no `pain_defer` stamp and replay with
// --legacy-pain-pay (g_play_legacy_pain_pay, GameLogger.h).
inline bool PainDeferEnabled()
{
    static const bool v = EnvOn("MTG_PD_PAIN_DEFER", true);   // DEFAULT ON; =0 = the pain-first payer
    return heurarm::Flag(heurarm::PD_PAIN_DEFER, v) && !g_play_legacy_pain_pay;
}

// THE WHOLE LINE'S AFTER-CHAIN (MTG_PD_DEFER_LINE, default ON; =0 = the paying spell / the batch only,
// and every own-board hazard keeps the deferral off). Mana-clean gate, Prevent Damage, 2026-11-04:
// the deferral read only the spell being paid for (and the whole-turn batch), so on the per-cast path
// the LINE's later casts were invisible -- "Green Sun's Zenith X=3 for Tamanoa, then the sweep"
// (seed 30000065 T6) paid Zenith with the Citadel the sweep would have fired at two Tamanoas -- and a
// plan with a sac outlet was refused outright, so "{1}, sacrifice a Tamanoa" paid with City of Brass
// (1 pain at two Tamanoas) and left Tarnished Citadel (3) for a sweep at one (seed 30000020 T6). The
// after-chain is the chain AT THE SWEEP, so it is computed from the plan (PainDeferQuery, the plan's
// PlanTraits::pd_* inputs): every permanent cast the line still owes joins it, and a sac-outlet victim still on the battlefield leaves it. A plan with any OTHER own-board
// hazard (a Pyrohemia ping, a Rolling Earthquake: which creatures die is not a plan fact) stays off.
// Nothing else changes: DeferredPainPay still keeps the deferred payment only when its REALISED value
// is no worse in both terms and its leftovers cover the pain-first payment's (CapabilityCovers).
inline bool DeferLineEnabled()
{
    static const bool v = EnvOn("MTG_PD_DEFER_LINE", true);   // DEFAULT ON; =0 = the paying spell only
    return heurarm::Flag(heurarm::PD_DEFER_LINE, v);
}

// REST OF LINE IN THE USEFUL MODE (MTG_PD_USEFUL_LINE_OK, default ON; =0 = the unchecked payment).
// Mana-clean gate, Prevent Damage, seed 30006387 T4: plan {Ancient Tomb, Dina {B}{G}, Rolling Earthquake
// X=2 {2}{R}} on City of Brass, Karplusan Forest, Brushland, Tomb, one Tamanoa out. The pain-useful
// payment is the plain pain-first attempt, and only the HARMFUL mode carried the rest-of-line check
// (`line_ok`); Dina's {G} took Karplusan -- with City on {B}, the board's only other {R} -- and the
// Earthquake was dropped, while City {B} + Brushland {G} pays both. Now the useful mode asks the same
// exact question after its payment; on "strands" it re-pays holding each source the payment tapped,
// one at a time (at most one retry per tapped source, only on a stranding payment), and keeps the
// first payment that leaves the line payable. None does -> the original payment, exactly as before.
// It can only turn a payment that drops a cast of the line into one that does not.
inline bool UsefulLineOkEnabled()
{
    static const bool v = EnvOn("MTG_PD_USEFUL_LINE_OK", true);   // DEFAULT ON; =0 = unchecked
    return heurarm::Flag(heurarm::PD_USEFUL_LINE_OK, v);
}

// REST OF LINE REPAIR IN THE HARMFUL MODE (MTG_PD_HARM_LINE_REPAIR, default ON; =0 = the stranding
// minimum stands). Mana-clean gate, Prevent Damage, seed 30024638 T3: plan {Brushland, Living Wish {1}{G},
// Rolling Earthquake X=1 {1}{R}} on Karplusan Forest, Ancient Tomb, Brushland, no gain engine. Both
// one-damage assignments of Living Wish tap Karplusan -- the board's only {R} -- and so does the
// historical assignment the exact path falls back to, so the Earthquake was dropped, while Tomb {C} +
// Brushland {G} (three damage) pays both. Now, when the minimum AND the historical payment both strand
// the line, the harmful mode re-pays holding each source either of them tapped (one at a time, at most
// one retry per such source, capped at the survivable room) and keeps the least-damage payment that
// leaves the line payable. None does -> the minimum, exactly as before. Like the useful mode's repair
// it can only turn a payment that drops a cast of the line into one that does not.
inline bool HarmLineRepairEnabled()
{
    static const bool v = EnvOn("MTG_PD_HARM_LINE_REPAIR", true);   // DEFAULT ON; =0 = no repair
    return heurarm::Flag(heurarm::PD_HARM_LINE_REPAIR, v);
}

// DEEPER HOLDS IN BOTH LINE REPAIRS (MTG_PD_LINE_HOLD_SEARCH, default ON; =0 = single holds only).
// Mana-clean gate, Prevent Damage 27000-31999. Holding ONE tapped source at a time is not always enough,
// because the payer replaces it with another source the rest of the line needs just as much:
//  * useful mode, s30029561 T6, plan {land, Tamanoa {R}{G}{W}, Beseech {B}{B}{B}}: pain-first takes the
//    {R} from a Citadel (3 pain) and the {W} from Battlefield Forge; held, the Citadel is replaced by the
//    Reflecting Pool, then by the other Citadel. Only Forge {R} + Brushland {G} + Brushland {W} (all three
//    {B} sources held) leaves Beseech payable.
// When every single hold still strands the line, the repair searches hold SETS breadth-first: a child of
// a stranding attempt holds one more of the sources IT tapped (each set tried once, depth <= 4 sources,
// <= 48 retries per payment, only on a payment that strands). Acceptance is the single pass's (useful:
// the first that leaves the line payable; harmful: the least damage that does and survives, within the
// first layer that has one). Layer 1 is the single pass, unchanged. It can only turn a payment that drops
// a cast into one that does not; where a single hold or nothing repairs, the result is unchanged.
// The harmful mode runs the same search for symmetry; no gate repro exercises it yet (s30027719 T6, the
// harmful-looking {Dina, Beseech BBB, Pyrohemia} drop, is the activation hold reserving Karplusan for
// Pyrohemia's {R} -- ActLineHoldMask, ManaPayment.cpp -- which no hold search can release).
inline bool LineHoldSearchEnabled()
{
    static const bool v = EnvOn("MTG_PD_LINE_HOLD_SEARCH", true);   // DEFAULT ON; =0 = single holds only
    return heurarm::Flag(heurarm::PD_LINE_HOLD_SEARCH, v);
}

// A useful-pain line may need more total damage than its current life room, while
// each tap is survivable after Tamanoa's intervening gain. The ordinary capped
// repair still runs first; this fallback accepts only a payment whose exact
// damage-event flush on a copy survives and leaves the next cast payable.
inline bool FloatLineRepairEnabled()
{
    static const bool v = EnvOn("MTG_PD_FLOAT_LINE_REPAIR", true);   // DEFAULT ON; =0 = capped repair only
    return heurarm::Flag(heurarm::PD_FLOAT_LINE_REPAIR, v);
}

// The breadth-first part of the hold search (LineHoldSearchEnabled). `layer` = the single pass's
// stranding attempts as (hold, taps). `try_hold(hold, taps)` re-pays holding `hold` (on top of the
// caller's t_pay_hold): 1 = accepted, 0 = paid but strands (`taps` = what it tapped), -1 = unpayable.
// `first_wins`: return on the first acceptance (the state is that attempt's); else finish the layer.
struct HoldTry { std::uint64_t hold, taps; };
template <class Try>
inline bool LineHoldSearch(std::vector<HoldTry> layer, bool first_wins, Try&& try_hold)
{
    constexpr int kMaxDepth = 4, kMaxTries = 48;
    std::vector<std::uint64_t> tried;
    for (const HoldTry& h : layer) { tried.push_back(h.hold); }
    int tries = 0;
    for (int depth = 2; depth <= kMaxDepth && !layer.empty(); ++depth)
    {
        std::vector<HoldTry> next;
        bool any = false;
        for (const HoldTry& h : layer)
        {
            for (std::uint64_t m = h.taps & ~h.hold; m != 0; m &= m - 1)
            {
                const std::uint64_t h2 = h.hold | (m & (~m + 1));
                if (std::find(tried.begin(), tried.end(), h2) != tried.end()) { continue; }
                tried.push_back(h2);
                if (++tries > kMaxTries) { return any; }
                std::uint64_t t2 = 0;
                const int r = try_hold(h2, t2);
                if (r == 1) { any = true; if (first_wins) { return true; } }
                else if (r == 0) { next.push_back({ h2, t2 }); }
            }
        }
        if (any) { return true; }
        layer.swap(next);
    }
    return false;
}

// Battlefield-index bits of the permanents tapped since `pre` (0 when the board changed shape).
inline std::uint64_t TappedSince(const GameState& s, const std::vector<Permanent>& pre)
{
    std::uint64_t m = 0;
    if (s.battlefield.size() != pre.size()) { return 0; }
    for (std::size_t i = 0; i < s.battlefield.size() && i < 64; ++i)
    {
        if (s.battlefield[i].tapped && !pre[i].tapped && s.battlefield[i].card.m_number == pre[i].card.m_number)
        { m |= (1ull << i); }
    }
    return m;
}

// The board's damage -> lifegain -> drain chain, read off card params (never names).
struct GainChain
{
    bool      life_locked = false, opp_life_locked = false;
    int       tam    = 0;      // noncreature_damage_lifegain (Tamanoa): one gain trigger per damage event each
    bool      purity = false;  // prevent_noncombat_to_self_gain: our noncombat damage is prevented and gained
    long long plus   = 0;      // lifegain_plus (Bilbo), applied before the doubling (CR 616.1, see above)
    long long mult   = 1;      // lifegain_multiplier product (Rhox Faithmender)
    int       vito   = 0;      // lifegain_target_opp_loses_that_much watchers ("that much", per gain event)
    int       dina   = 0;      // lifegain_each_opp_loses x opponent heads (per gain event)
    int       nbarb  = 0;      // land_tap_damage_each_player instances (Manabarbs; ANY controller)
    int       barb[8] = {};
    int       blood  = 0;      // opp_loses_life_gain_that_much watchers (Exquisite Blood: the loop's other half)
    bool operator==(const GainChain& o) const
    {
        if (life_locked != o.life_locked || opp_life_locked != o.opp_life_locked
            || tam != o.tam || purity != o.purity || plus != o.plus || mult != o.mult || vito != o.vito
            || dina != o.dina || nbarb != o.nbarb || blood != o.blood) { return false; }
        for (int i = 0; i < nbarb; ++i) { if (barb[i] != o.barb[i]) { return false; } }
        return true;
    }
};

// Fold one permanent's params into the chain (`ours`: controlled by the gaining player).
inline void ChainAdd(GainChain& c, const CardParams& p, bool ours)
{
    if (p.controller_life_cant_change)
    { if (ours) { c.life_locked = true; } else { c.opp_life_locked = true; } }
    if (ours)
    {
        if (p.noncreature_damage_lifegain)    { ++c.tam; }
        if (p.prevent_noncombat_to_self_gain) { c.purity = true; }
        c.plus += p.lifegain_plus;
        if (p.lifegain_multiplier > 1) { c.mult = std::min<long long>(c.mult * p.lifegain_multiplier, 1 << 20); }
        if (p.lifegain_target_opp_loses_that_much) { ++c.vito; }
        if (p.lifegain_each_opp_loses > 0)
        { c.dina += p.lifegain_each_opp_loses * std::max(1, gamesetup::OpponentHeads()); }
        if (p.opp_loses_life_gain_that_much) { ++c.blood; }
    }
    if (p.land_tap_damage_each_player > 0 && c.nbarb < 8) { c.barb[c.nbarb++] = p.land_tap_damage_each_player; }
}

inline GainChain ReadGainChain(const GameState& s, int ctrl)
{
    GainChain c;
    for (const Permanent& p : s.battlefield)
    {
        if (p.def_absent || p.pay_sac_eaten) { continue; }
        const CardDefinition* d = Def(p);
        if (d) { ChainAdd(c, d->params, p.controller_index == ctrl); }
    }
    return c;
}

// What a damage EVENT dealing `a` to us from a noncreature source we control is worth, on chain `c`:
// the opponent's life loss and our NET life change once every trigger it causes has resolved. Mirrors
// FlushDamageEvents / DealDamageEvent -> GainLife -> ApplyLifegainReplacements -> FireLifegainWatchers.
struct ChainV
{
    long long opp = 0, life = 0;
    ChainV& operator+=(const ChainV& o) { opp += o.opp; life += o.life; return *this; }
};
inline ChainV DamageEventValue(const GainChain& c, int a)
{
    ChainV v;
    if (a <= 0 || c.life_locked) { return v; }
    const long long g = std::min<long long>((a + c.plus) * c.mult, 1 << 24);   // one gain event, replaced
    if (c.purity) { v.life = g; v.opp = c.vito * g + c.dina; }               // prevented, gained once
    else
    {
        v.life = c.tam * g - a;
        v.opp  = c.tam * (c.vito * g + c.dina);
    }
    if (c.opp_life_locked) { v.opp = 0; }
    // Exquisite Blood: any opponent loss feeds a gain, which (vito / dina being what made v.opp > 0) feeds
    // another loss -- the mandatory loop FireOppLifeLossWatchers / DrainOppLossGains resolve until the
    // opponent is at 0 or less. Projected as lethal, the closed form of that iteration.
    if (c.blood > 0 && v.opp > 0) { v.opp = 1 << 24; v.life += 1 << 24; }
    return v;
}
// One mana tap: its own pain event, plus one Manabarbs event per instance when it is a LAND.
inline ChainV TapEventsValue(const GainChain& c, int pain, bool land)
{
    ChainV v = DamageEventValue(c, pain);
    if (land) { for (int k = 0; k < c.nbarb; ++k) { v += DamageEventValue(c, c.barb[k]); } }
    return v;
}

// The whole-turn batch's casts (BatchPrepayMainCasts): every one resolves after the batch payment and
// before the end-of-main sweep, so any of them can be the pending amplifier. Null outside the batch.
struct PendingCasts { const CardDefinition* d[8] = {}; int n = 0; };
inline thread_local const PendingCasts* t_pending_casts = nullptr;
struct PendingCastsScope
{
    const PendingCasts* prev;
    explicit PendingCastsScope(const PendingCasts* p) : prev(t_pending_casts) { t_pending_casts = p; }
    ~PendingCastsScope() { t_pending_casts = prev; }
    PendingCastsScope(const PendingCastsScope&) = delete;
    PendingCastsScope& operator=(const PendingCastsScope&) = delete;
};

// What the call site's `defer` callback (PainDeferQuery, SpellEffects.h) hands the policy.
struct DeferPlan
{
    bool          live  = false;   // a pending amplifier, and every timing gate holds
    bool          exact = false;   // the DP solved this board exactly
    std::uint64_t hold  = 0;       // the DP assignment: every modelled source it does NOT tap
    ChainV        pred;            // that assignment's predicted value (Now of its taps + Later of the rest)
    GainChain     now, after;      // the chain at this payment's flush / after the pending casts resolve
    // Per battlefield slot (< 64), read on the PRE-payment board: which slots are our modelled mana
    // sources, what each can make (a WUBRG + C bitmask), its yield, whether it is a land, and the pain
    // the sweep's tap of it would deal.
    std::uint64_t src  = 0;
    std::uint8_t  cols[64] = {};
    std::int8_t   yield[64] = {};
    std::int8_t   sweep_pain[64] = {};
    std::uint64_t land = 0;
};

// The value of a REALISED payment: Now of every source it tapped (its recorded pain, read off the mark
// delta against the pre-payment board) plus Later of every modelled source it left untapped (lands
// only -- the sweep never taps a non-land). False when the board does not line up slot for slot with
// the pre-payment copy (nothing is compared then; the caller keeps the pain-first payment).
inline bool RealisedPaymentValue(const GameState& s, const std::vector<Permanent>& pre_bf,
                                 const DeferPlan& q, ChainV& out, std::uint64_t& untapped)
{
    out = ChainV{}; untapped = 0;
    if (s.battlefield.size() != pre_bf.size()) { return false; }
    for (int i = 0; i < 64 && i < static_cast<int>(pre_bf.size()); ++i)
    {
        if (!(q.src & (1ull << i))) { continue; }
        const Permanent& a = pre_bf[static_cast<std::size_t>(i)];
        const Permanent& b = s.battlefield[static_cast<std::size_t>(i)];
        if (a.card.m_number != b.card.m_number) { return false; }
        const bool land = (q.land >> i) & 1ull;
        if (b.tapped)
        {
            const int pain = (b.mana_tap_mark >> kMarkPainShift) - (a.mana_tap_mark >> kMarkPainShift);
            out += TapEventsValue(q.now, std::max(0, pain), land);
        }
        else
        {
            untapped |= (1ull << i);
            if (land) { out += TapEventsValue(q.after, q.sweep_pain[i], true); }
        }
    }
    return true;
}

// Can the sources in `have` make everything the sources in `need` could? A source in both covers itself;
// each remaining `need` source must be matched to a DISTINCT remaining `have` source that makes a
// superset of its colours with at least its yield (Kuhn's augmenting paths; both sides are tiny).
inline bool CapabilityCovers(std::uint64_t have, std::uint64_t need, const DeferPlan& q)
{
    const std::uint64_t common = have & need;
    have &= ~common; need &= ~common;
    int hv[64], nd[64], nh = 0, nn = 0;
    for (int i = 0; i < 64; ++i)
    {
        if (have & (1ull << i)) { hv[nh++] = i; }
        if (need & (1ull << i)) { nd[nn++] = i; }
    }
    if (nn > nh) { return false; }
    int match_of_have[64];
    for (int k = 0; k < nh; ++k) { match_of_have[k] = -1; }
    auto ok = [&](int ni, int hi) -> bool
    {
        const int a = nd[ni], b = hv[hi];
        return (q.cols[a] & ~q.cols[b]) == 0 && q.yield[b] >= q.yield[a];
    };
    for (int ni = 0; ni < nn; ++ni)
    {
        bool seen[64] = {};
        auto augment = [&](auto&& self, int x) -> bool
        {
            for (int hi = 0; hi < nh; ++hi)
            {
                if (seen[hi] || !ok(x, hi)) { continue; }
                seen[hi] = true;
                if (match_of_have[hi] < 0 || self(self, match_of_have[hi])) { match_of_have[hi] = x; return true; }
            }
            return false;
        };
        if (!augment(augment, ni)) { return false; }
    }
    return true;
}

struct PayHoldScope
{
    std::uint64_t prev;
    explicit PayHoldScope(std::uint64_t h) : prev(t_pay_hold) { t_pay_hold = h; }
    ~PayHoldScope() { t_pay_hold = prev; }
    PayHoldScope(const PayHoldScope&) = delete;
    PayHoldScope& operator=(const PayHoldScope&) = delete;
};

// The deferral itself (see the block comment). `attempt` is the policy's payment attempt with the
// useful-mode cap already installed; `q` the call site's answer. Leaves the state of the LAST
// successful attempt (the batch caller's outputs are captured per success), returns payable.
template <class Attempt>
inline bool DeferredPainPay(GameState& s, ManaPool* available, Attempt&& attempt, const DeferPlan& q)
{
    paystats::Inc(paystats::kDeferLive);
    PayAttemptSnap pre;
    pre.Take(s, available);
    if (!attempt()) { return false; }                        // unpayable either way
    ChainV base; std::uint64_t base_up = 0;
    if (!RealisedPaymentValue(s, pre.bf, q, base, base_up)) { return true; }
    const std::uint64_t dp_up = q.hold & q.src;
    if (dp_up == base_up) { paystats::Inc(paystats::kDeferSame); return true; }   // same sources: nothing to gain
    // Predicted no better in either term, or it would strand a later payment: keep the pain-first payment.
    if (!(q.pred.opp >= base.opp && q.pred.life >= base.life
          && (q.pred.opp > base.opp || q.pred.life > base.life)))
    { paystats::Inc(paystats::kDeferNoPred); return true; }
    if (!CapabilityCovers(dp_up, base_up, q)) { paystats::Inc(paystats::kDeferNoCover); return true; }
    const ManaPool base_float = s.floating_mana;
    paystats::Inc(paystats::kDeferTried);
    pre.Restore(s, available);
    bool ok;
    { PayHoldScope hs(t_pay_hold | q.hold); ok = attempt(); }
    if (ok)
    {
        ChainV got; std::uint64_t up = 0;
        const ManaPool& f = s.floating_mana;
        if (RealisedPaymentValue(s, pre.bf, q, got, up)
            && got.opp >= base.opp && got.life >= base.life && (got.opp > base.opp || got.life > base.life)
            && CapabilityCovers(up, base_up, q)
            && f.white >= base_float.white && f.blue >= base_float.blue && f.black >= base_float.black
            && f.red >= base_float.red && f.green >= base_float.green
            && f.colorless >= base_float.colorless && f.wild >= base_float.wild)
        { paystats::Inc(paystats::kDeferKept); return true; }
    }
    // Not realised as predicted: the pain-first payment, run again so it is the last success.
    paystats::Inc(paystats::kDeferRejected);
    pre.Restore(s, available);
    return attempt();
}

// `line_ok` (harmful mode, per-cast only): after a minimum-damage payment, can the REST of the
// line being applied still be paid? nullopt-style contract: returns 1 = yes, 0 = no, -1 = no line
// is being applied (never asked twice). A minimum-damage assignment is chosen per cast, blind to the
// casts after it, and can tap exactly the source a later cast of the same line needs -- measured on
// the claude-play replay of s31016 gi15 (Green Sun's Zenith paid with Citadel {C} + Coliseum {C},
// leaving only Ancient Tomb for the Rolling Earthquake's {R}). When it does, the historical
// assignment is taken instead if IT keeps the line payable and survives; otherwise the minimum
// stands. So the line-aware check can only move a payment back toward the old payer's choice.
// `defer` (useful mode only): fills a DeferPlan for this payment (PainDeferQuery, SpellEffects.h) --
// see PAIN DEFERRAL above. Asked only when the deferral is enabled and the payment is pain-safe.
template <class Attempt, class LowerBound, class LineOk, class Defer>
inline bool PainAwarePay(GameState& s, ManaPool* available, bool allow_lethal, Attempt&& attempt,
                         LowerBound&& lower_bound, LineOk&& line_ok, Defer&& defer)
{
    if (!s.dmg_events_armed || t_pay_cap.live || !PainPayEnabled()) { return attempt(); }
    const int ctrl = s.active_player_index;
    // This damage-only assignment optimiser cannot price a non-damage life cost.
    // Keep the ordinary rules-complete payer on boards containing such a source.
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != ctrl || p.tapped) { continue; }
        const CardDefinition* d = Def(p);
        if (d && d->params.tap_is_life_payment) { return attempt(); }
    }
    if (WonLocked(s) || PurityProtects(s, ctrl)
        || lifechange::LockedNow(s, ctrl)) { return attempt(); }
    struct Scope
    {
        PayDmgCap prev;
        Scope() : prev(t_pay_cap) {}
        ~Scope() { t_pay_cap = prev; }
    } scope;
    paystats::Inc(paystats::kPolicy);
    const bool tam    = CountTamanoa(s, ctrl) > 0;
    const bool useful = ResolveProvider(s).SelfDamageUseful(s, ctrl);
    const bool barbs  = !tam;
    const int  base   = PaymentDamage(s, ctrl, barbs);
    int barb_total = 0;
    {
        int amts[16];
        const int n = ManabarbsAmounts(s, amts, 16);
        for (int i = 0; i < n; ++i) { barb_total += amts[i]; }
    }
    if (useful)
    {
        // A FAILED payment attempt restores the board itself (every payer's contract) -- except the
        // executor's `available` accounting pool, deliberately left charged (ManaPayment.h) -- so
        // only that pool needs saving before the bounded attempt.
        paystats::Inc(paystats::kUseful);
        // REST OF LINE (UsefulLineOkEnabled): snapshot only when a line is being applied.
        const bool line_chk = UsefulLineOkEnabled() && line_ok(/*probe=*/true) != -1;
        PayAttemptSnap pre_line;
        if (line_chk) { pre_line.Take(s, available); }
        auto repair = [&](bool ok) -> bool
        {
            if (!ok || !line_chk || line_ok(false) != 0) { return ok; }
            paystats::Inc(paystats::kLineStrand);
            if (s.battlefield.size() != pre_line.bf.size()) { return true; }
            std::uint64_t tapped = 0;
            for (std::size_t i = 0; i < s.battlefield.size() && i < 64; ++i)
            {
                if (s.battlefield[i].tapped && !pre_line.bf[i].tapped
                    && s.battlefield[i].card.m_number == pre_line.bf[i].card.m_number)
                { tapped |= (1ull << i); }
            }
            PayAttemptSnap strand_post;
            strand_post.Take(s, available);
            const PayDmgCap cap = t_pay_cap;
            std::vector<HoldTry> layer;   // the stranding single holds (the deeper search's layer 1)
            for (std::uint64_t m = tapped; m != 0; m &= m - 1)
            {
                pre_line.Restore(s, available);
                t_pay_cap = cap;
                bool r;
                { PayHoldScope hs(t_pay_hold | (m & (~m + 1))); r = attempt(); }
                if (r && line_ok(false) == 1) { paystats::Inc(paystats::kLineRepaired); return true; }
                if (r) { layer.push_back({ m & (~m + 1), TappedSince(s, pre_line.bf) }); }
            }
            // DEEPER HOLDS (LineHoldSearchEnabled): no single hold repairs -> hold sets, breadth-first.
            if (LineHoldSearchEnabled()
                && LineHoldSearch(layer, /*first_wins=*/true, [&](std::uint64_t h, std::uint64_t& taps) -> int
                   {
                       pre_line.Restore(s, available);
                       t_pay_cap = cap;
                       bool r;
                       { PayHoldScope hs(t_pay_hold | h); r = attempt(); }
                       if (!r) { return -1; }
                       if (line_ok(false) == 1) { return 1; }
                       taps = TappedSince(s, pre_line.bf);
                       return 0;
                   }))
            { paystats::Inc(paystats::kLineRepaired); return true; }
            if (FloatLineRepairEnabled() && FloatFlushEnabled() && tam > 0 && tapped != 0)
            {
                auto try_float_hold = [&](std::uint64_t hold, std::uint64_t& taps) -> int
                {
                    pre_line.Restore(s, available);
                    t_pay_cap = { true, kNoCap, barbs, /*pain_first=*/true, barb_total };
                    bool r;
                    { PayHoldScope hs(t_pay_hold | hold); r = attempt(); }
                    taps = r ? TappedSince(s, pre_line.bf) : tapped;
                    if (!r) { return 0; }
                    if (line_ok(false) != 1) { return 0; }
                    GameState checked = s;
                    { TapSpeculationScope quiet; FlushDamageEvents(checked); }
                    return checked.players[ctrl].life > 0 ? 1 : 0;
                };
                std::vector<HoldTry> float_layer;
                for (std::uint64_t m = tapped; m != 0; m &= m - 1)
                {
                    const std::uint64_t hold = m & (~m + 1);
                    std::uint64_t taps = 0;
                    const int r = try_float_hold(hold, taps);
                    if (r == 1) { paystats::Inc(paystats::kLineRepaired); return true; }
                    float_layer.push_back({ hold, taps });
                }
                if (LineHoldSearchEnabled() && LineHoldSearch(float_layer, /*first_wins=*/true, try_float_hold))
                { paystats::Inc(paystats::kLineRepaired); return true; }
            }
            strand_post.Restore(s, available);
            t_pay_cap = cap;
            return true;
        };
        // Nothing to bound: even every pain source this payment could tap cannot reach 0 (the old
        // whole-board test) -> the plain attempt, damaging mode first, no per-tap cap checks.
        if (PaymentPainSafe(s, ctrl))
        {
            t_pay_cap = { true, kNoCap, barbs, /*pain_first=*/true, barb_total };
            // PAIN DEFERRAL: when what this payment funds will grow the chain, keep the painful lands
            // for the sweep (see the block above DeferredPainPay). Not live -> the historical attempt.
            if (PainDeferEnabled())
            {
                DeferPlan q;
                defer(q);
                if (q.live && q.exact) { return repair(DeferredPainPay(s, available, attempt, q)); }
            }
            return repair(attempt());
        }
        const ManaPool av0 = available ? *available : ManaPool{};
        const int room = s.players[ctrl].life - 1;
        // An EXACT floor above the room proves every assignment lethal: skip the bounded attempt,
        // whose failure would otherwise be an exhaustive search of the whole tap space.
        const PayFloor fl = lower_bound(barbs, barb_total);
        if (!(fl.floor > room))
        {
            t_pay_cap = { true, base + room, barbs, /*pain_first=*/true, barb_total };
            if (attempt()) { return repair(true); }
            paystats::Inc(paystats::kUsefulFail);
            if (available) { *available = av0; }
        }
        else { paystats::Inc(paystats::kUsefulSkip); }
        if (!allow_lethal) { return false; }
        // Every assignment is lethal (or none exists): the historical payment, unbounded.
        t_pay_cap = { true, kNoCap, barbs, PaymentPainSafe(s, ctrl), barb_total };
        return attempt();
    }
    // The floor is read on the PRE-payment board (a scan, no copy). EXACT on a simple board (the
    // DP in PaymentDamageFloor): then ONE retry capped at it -- which cannot fail short of a model
    // gap -- replaces the descending search and its exhaustive failing attempt, which on a
    // six-colour board (Citadel / Coliseum / Pool: no colour collapse for a per-cast payment) is an
    // explosive proof. Measured 3.1x CPU for the deck before this, on the descending search alone.
    paystats::Inc(paystats::kHarm);
    const PayFloor fl = lower_bound(barbs, barb_total);
    const int floor_lb = fl.floor;
    if (fl.exact)
    {
        // EXACT floor (a simple board): ONE attempt capped at it -- the greedy's pick survives when
        // it already sits there, else the backtracker finds one that does. No snapshot, no second
        // payment. A failure means the model and the payer disagree (a gap): the plain attempt.
        const ManaPool av0 = available ? *available : ManaPool{};
        const int life0 = s.players[ctrl].life;
        PayAttemptSnap pre_line;   // taken only when a line is being applied (see line_ok)
        int line_state = -2;       // -2 = not asked yet
        auto line_active = [&]() -> bool
        {
            if (line_state == -2) { line_state = line_ok(/*probe=*/true); }
            return line_state != -1;
        };
        if (line_active()) { pre_line.Take(s, available); }
        t_pay_cap = { true, base + floor_lb, barbs, /*pain_first=*/false, barb_total };
        paystats::Inc(paystats::kExactRetry);
        // First the floor's OWN assignment (everything else held): the widest sources stay up.
        // A miss (a model gap) retries the cap without the hold.
        struct HoldScope
        {
            std::uint64_t prev;
            explicit HoldScope(std::uint64_t h) : prev(t_pay_hold) { t_pay_hold = h; }
            ~HoldScope() { t_pay_hold = prev; }
        };
        bool ok = false;
        if (fl.hold != 0)
        {
            HoldScope hs(fl.hold);
            ok = attempt();
            if (!ok && available) { *available = av0; }
        }
        if (!ok) { ok = attempt(); }
        if (ok)
        {
            paystats::Inc(paystats::kHarmAtFloor);
            if (line_state == -1 || line_ok(false) == 1) { return true; }
            // The minimum strands the rest of the line: try the historical assignment.
            // Sources a payment tapped (battlefield index bits; the board must not have changed shape).
            auto tapped_by = [&]() -> std::uint64_t
            {
                std::uint64_t m = 0;
                if (s.battlefield.size() != pre_line.bf.size()) { return 0; }
                for (std::size_t i = 0; i < s.battlefield.size() && i < 64; ++i)
                {
                    if (s.battlefield[i].tapped && !pre_line.bf[i].tapped
                        && s.battlefield[i].card.m_number == pre_line.bf[i].card.m_number)
                    { m |= (1ull << i); }
                }
                return m;
            };
            const bool repair = HarmLineRepairEnabled();
            std::uint64_t strand_taps = repair ? tapped_by() : 0;
            PayAttemptSnap capped_post;
            capped_post.Take(s, available);
            pre_line.Restore(s, available);
            t_pay_cap = { true, kNoCap, barbs, /*pain_first=*/false, barb_total };
            if (attempt())
            {
                if (line_ok(false) == 1 && life0 - (PaymentDamage(s, ctrl, barbs) - base) > 0) { return true; }
                if (repair) { strand_taps |= tapped_by(); }
            }
            // HARMFUL-MODE LINE REPAIR (HarmLineRepairEnabled): both strand -> hold each such source.
            if (strand_taps != 0)
            {
                paystats::Inc(paystats::kLineStrand);
                PayAttemptSnap best_post;
                int best = -1;
                // One retry holding `hold`: 1 = repaired (kept if the least damage so far), 0 = paid but
                // strands (`taps` = its taps), -1 = unpayable.
                auto try_hold = [&](std::uint64_t hold, std::uint64_t& taps) -> int
                {
                    pre_line.Restore(s, available);
                    t_pay_cap = { true, base + (life0 - 1), barbs, /*pain_first=*/false, barb_total };
                    bool r;
                    { HoldScope hs(t_pay_hold | hold); r = attempt(); }
                    if (!r) { return -1; }
                    if (line_ok(false) != 1) { taps = TappedSince(s, pre_line.bf); return 0; }
                    const int dmg = PaymentDamage(s, ctrl, barbs) - base;
                    if (life0 - dmg <= 0) { return -1; }
                    if (best < 0 || dmg < best) { best = dmg; best_post.Take(s, available); }
                    return 1;
                };
                std::vector<HoldTry> layer;   // the stranding single holds (the deeper search's layer 1)
                for (std::uint64_t m = strand_taps; m != 0; m &= m - 1)
                {
                    std::uint64_t taps = 0;
                    if (try_hold(m & (~m + 1), taps) == 0) { layer.push_back({ m & (~m + 1), taps }); }
                }
                // DEEPER HOLDS (LineHoldSearchEnabled): no single hold repairs -> hold sets, breadth-first.
                if (best < 0 && LineHoldSearchEnabled()) { LineHoldSearch(layer, /*first_wins=*/false, try_hold); }
                if (best >= 0)
                {
                    paystats::Inc(paystats::kLineRepaired);
                    best_post.Restore(s, available);
                    return true;
                }
            }
            capped_post.Restore(s, available);
            return true;
        }
        paystats::Inc(paystats::kExactRetryFail);
        if (available) { *available = av0; }
        t_pay_cap = { true, kNoCap, barbs, /*pain_first=*/false, barb_total };
        return attempt();
    }
    PayAttemptSnap pre;
    pre.Take(s, available);   // every retry restores to it
    t_pay_cap = { true, kNoCap, barbs, /*pain_first=*/false, barb_total };
    if (!attempt()) { return false; }
    int best = PaymentDamage(s, ctrl, barbs) - base;
    paystats::Inc(paystats::kHarmFirstOk);
    if (best <= floor_lb) { paystats::Inc(paystats::kHarmAtFloor); return true; }
    const int first_damage = best;
    // DEFAULT ON; =0 disables. This nonexact-floor path previously returned its
    // least-damage payment without checking whether it stranded a named line.
    // Keep the initial unrestricted payment as a fallback only when the
    // minimum strands and that initial payment leaves the line payable.
    static const bool s_nonexact_line = EnvOn("MTG_PD_NONEXACT_LINE_FALLBACK", true);
    const bool line_chk = s_nonexact_line && line_ok(/*probe=*/true) != -1;
    PayAttemptSnap first_post;
    if (line_chk) { first_post.Take(s, available); }
    PayAttemptSnap best_post;
    best_post.Take(s, available);
    while (best > floor_lb)
    {
        pre.Restore(s, available);
        t_pay_cap.cap = base + best - 1;
        paystats::Inc(paystats::kDescRetry);
        if (!attempt()) { paystats::Inc(paystats::kDescFail); break; }
        best = PaymentDamage(s, ctrl, barbs) - base;
        best_post.Take(s, available);
    }
    best_post.Restore(s, available);
    if (line_chk && best < first_damage && line_ok(false) == 0)
    {
        first_post.Restore(s, available);
        if (line_ok(false) == 1 && pre.life_a - first_damage > 0) { return true; }
        best_post.Restore(s, available);
    }
    return true;
}
}   // namespace dmgev

// The own-death predicate (CR 704.5a + a draw from an empty library).
// An opponent-controlled Abyssal Persecutor ("your opponents can't lose") stops it (PlayerCantLose; byte-identical
// for every deck without the lock).
inline bool SelfHasLost(const GameState& s)
{
    return (s.ActivePlayer().life <= 0 || s.player_lost_on_draw) && !PlayerCantLose(s, s.active_player_index);
}

// The life-loss model is armed only for decks that can hurt themselves, but
// drawing from an empty library loses regardless of that deck-level gate.
inline bool SelfHasLostUnderModel(const GameState& s)
{ return (s.player_lost_on_draw || (s.own_death_live && s.ActivePlayer().life <= 0))
         && !PlayerCantLose(s, s.active_player_index); }
